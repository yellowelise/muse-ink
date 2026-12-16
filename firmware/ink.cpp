#include "ink.h"
#include "room.h"
#include "noise_control.h"
#include <M5GFX.h>
#include <algorithm>
#include <memory>
#include <string>
#include <mutex>
#include <ctime>
#include <cmath>
#include "driver/gpio.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_mac.h"
#include "esp_netif_sntp.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_random.h"
#include "nvs_flash.h"
#include "psa/crypto.h"

#include "ink_commands.hpp"
#include "ink_actions.hpp"
#include "ink_vm.hpp"
extern "C" {
#include "identity.h"
}
using ink::Delivery;
using ink::Screen;
static string hexOf(const uint8_t *bytes, int n) {
    const char *digits = "0123456789abcdef";
    string result;
    for (int i = 0; i < n; ++i) {
        result += digits[bytes[i] >> 4];
        result += digits[bytes[i] & 15];
    }
    return result;
}
static string nonce(int size) {
    uint8_t buf[32];
    esp_fill_random(buf, size);
    return hexOf(buf, size);
}
static string digest(const string &input) {
    uint8_t buf[32];
    size_t n = 0;
    if (psa_hash_compute(PSA_ALG_SHA_256, (const uint8_t *)input.data(), input.size(), buf, sizeof buf, &n) !=
        PSA_SUCCESS)
        return "";
    return hexOf(buf, n);
}
static int64_t seconds() { return esp_timer_get_time() / 1000000; }
static nvs_handle_t storage;
static string load(const char *key) {
    size_t n = 0;
    if (nvs_get_str(storage, key, nullptr, &n) != ESP_OK || n > 8192)
        return "";
    string s(n, '\0');
    if (nvs_get_str(storage, key, s.data(), &n) != ESP_OK)
        return "";
    s.resize(n - 1);
    return s;
}
static void save(const char *key, const string &value) {
    ESP_ERROR_CHECK(nvs_set_str(storage, key, value.c_str()));
    ESP_ERROR_CHECK(nvs_commit(storage));
}

static M5GFX lcd;
static M5Canvas canvas(&lcd);
static string mac, deviceKey;
static const string home =
    R"({"mode":"home","title":"Ciao, sono Ink.","mood":"happy","text":"Tocca Collega per aprire il tuo spazio."})";
struct Desk {
    ink::Editor editor;
    ink::Turn turn;
    string page = home, mutation, code, pair;
    string requested, painted;
    int64_t expires = 0, activity = 0;
    int rev = 0, shown = -1;
    float temp = NAN, humidity = NAN;
    bool wifi = false, online = false, redraw = true, room = false, pairReady = false, ready = false;
};
static Desk desk;
static std::mutex guard;
using Lock = std::lock_guard<std::mutex>;
static TaskHandle_t network, messenger;
static void wake() {
    if (network)
        xTaskNotifyGive(network);
}
static void change(const string &next) {
    desk.requested.clear();
    desk.page = next;
    desk.mutation = nonce(8);
    desk.activity = seconds();
    desk.room = false;
    desk.redraw = true;
    wake();
}
static void incoming(const string &next) {
    change(next);
    if (desk.turn.state == Delivery::Waiting || desk.turn.state == Delivery::Unknown ||
        desk.turn.state == Delivery::Timeout || desk.turn.state == Delivery::Sending) {
        desk.turn = {};
        if (desk.editor.screen == Screen::Menu)
            desk.editor.open(Screen::Page);
    }
}
bool ink_handles(const char *cmd) {
    return !strcmp(cmd, "paper.show") || !strcmp(cmd, "paper.read") || !strcmp(cmd, "display.timer") ||
           !strcmp(cmd, "display.note") || !strcmp(cmd, "display.checklist");
}
cJSON *ink_command(const char *command, cJSON *params) {
    Lock lock(guard);
    if (!desk.ready)
        return nullptr;
    if (strcmp(command, "paper.read")) {
        auto next = inputPage(command, params, time(nullptr));
        if (next.empty()) {
            printf("@ink rejected command=%s\n", command);
            return nullptr;
        }
        incoming(next);
    }
    printf("@ink accepted command=%s\n", command);
    return commandReply(desk.page, desk.mutation.empty() && desk.online, desk.temp, desk.humidity,
                        time(nullptr));
}
static esp_err_t receive(esp_http_client_event_t *ev) {
    if (ev->event_id == HTTP_EVENT_ON_DATA) {
        auto &buf = *static_cast<string *>(ev->user_data);
        if (buf.size() + ev->data_len > 6144)
            return ESP_FAIL;
        buf.append((const char *)ev->data, ev->data_len);
    }
    return ESP_OK;
}
static string syncPage(const Desk &snapshot, int rssi) {
    auto obj = parse("{}");
    cJSON_AddStringToObject(obj.get(), "mac", mac.c_str());
    cJSON_AddNumberToObject(obj.get(), "rev", snapshot.rev);
    cJSON_AddNumberToObject(obj.get(), "shown", snapshot.shown);
    cJSON_AddNumberToObject(obj.get(), "temp", snapshot.temp);
    cJSON_AddNumberToObject(obj.get(), "humidity", snapshot.humidity);
    cJSON_AddNumberToObject(obj.get(), "rssi", rssi);
    cJSON_AddBoolToObject(obj.get(), "muse", noise_ctrl_is_connected());
    if (!snapshot.mutation.empty()) {
        cJSON_AddStringToObject(obj.get(), "mutation", snapshot.mutation.c_str());
        cJSON_AddItemToObject(obj.get(), "page", parse(snapshot.page).release());
    }
    if (!snapshot.pair.empty())
        cJSON_AddStringToObject(obj.get(), "pair", snapshot.pair.c_str());
    string data = encode(obj.get()), reply, auth = "Bearer " + deviceKey;
    esp_http_client_config_t cfg = {};
    cfg.url = "https://museink.pubblica.app/api/sync";
    cfg.crt_bundle_attach = esp_crt_bundle_attach;
    cfg.timeout_ms = 9000;
    cfg.disable_auto_redirect = true;
    cfg.event_handler = receive;
    cfg.user_data = &reply;
    auto c = esp_http_client_init(&cfg);
    if (!c)
        return "";
    esp_http_client_set_method(c, HTTP_METHOD_POST);
    esp_http_client_set_header(c, "Content-Type", "application/json");
    esp_http_client_set_header(c, "Authorization", auth.c_str());
    esp_http_client_set_post_field(c, data.c_str(), data.size());
    auto err = esp_http_client_perform(c);
    int status = esp_http_client_get_status_code(c);
    esp_http_client_cleanup(c);
    printf("@ink sync=%d err=%s rev=%d rssi=%d muse=%d\n", status, esp_err_to_name(err), snapshot.rev, rssi,
           noise_ctrl_is_connected());
    if (err != ESP_OK || status != 200)
        return "";
    return reply;
}
static void closePair() {
    desk.code.clear();
    desk.pair.clear();
    desk.pairReady = false;
    desk.redraw = true;
}
// The mailbox worker owns all bounded SDK requests. The chat endpoint
// acknowledges the send. Muse delivers the page via the usual device commands.
static void sendMessage() {
    string message;
    {
        Lock lock(guard);
        if (desk.turn.state != Delivery::Queued)
            return;
        desk.turn.state = Delivery::Sending;
        message = desk.turn.message;
    }
    auto node = identity_paired_node_id();
    string ack, body = ink::chatBody(node ? node : "", message);
    int status = body.empty() ? 0 : inkvm::request("/chat/stream", ack, body, "application/json");
    Lock lock(guard);
    if (desk.turn.state != Delivery::Sending)
        return;
    desk.turn.finish(status, ack, seconds());
    if (desk.turn.state == Delivery::Waiting)
        desk.turn.message.clear();
    else if (desk.editor.message.empty())
        desk.editor.message = message;
    printf("@ink chat HTTP %d ack=%d\n", status, desk.turn.state == Delivery::Waiting);
    desk.redraw = true;
}
// Only an explicit fresh request is accepted. Never execute file contents.
static void mailbox(void *) {
    const string folder = "MuseInk/" + mac.substr(6) + "/";
    string last = load("vm_id"), state = "ready", sent;
    bool checked = false;
    int lastStatus = 0;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(7000));
        sendMessage();
        if (!noise_ctrl_is_connected() || time(nullptr) < 1735689600)
            continue;
        string body;
        int status = inkvm::request("/fs/raw/" + folder + "page.json", body);
        if (status != lastStatus)
            printf("@ink VM inbox HTTP %d\n", status);
        lastStatus = status;
        if (status == 200 || status == 206) {
            Json input(cJSON_ParseWithOpts(body.c_str(), nullptr, true), cJSON_Delete);
            auto id = str(input.get(), "id");
            if (id.size() == 10 && id.find_first_not_of("0123456789") == string::npos && id > last) {
                auto now = time(nullptr);
                auto age = now - strtoll(id.c_str(), nullptr, 10);
                auto next = inputPage("paper.show", input.get(), now);
                if (age >= -30 && age < 300) {
                    if (next.empty())
                        state = "invalid";
                    else {
                        Lock lock(guard);
                        incoming(next);
                        desk.requested = id;
                        state = "accepted";
                    }
                    last = id;
                    save("vm_id", last);
                    printf("@ink VM page %s\n", state.c_str());
                }
            }
        }
        if (state == "accepted") {
            Lock lock(guard);
            if (desk.painted == last)
                state = "displayed";
            else if (desk.requested != last)
                state = "superseded";
        }
        auto out = parse("{}");
        cJSON_AddStringToObject(out.get(), "id", last.c_str());
        cJSON_AddStringToObject(out.get(), "state", state.c_str());
        cJSON_AddStringToObject(out.get(), "instructions",
                                "Write page.json here with id as a fresh Unix seconds string, mode focus, "
                                "title and minutes. Wait for state displayed with matching id.");
        string receipt = encode(out.get());
        if (receipt != sent) {
            int code = inkvm::receipt(folder, receipt);
            printf("@ink VM receipt HTTP %d state=%s\n", code, state.c_str());
            if (code >= 200 && code < 300)
                sent = receipt;
        }
        if (!checked && !sent.empty()) {
            string verify;
            int code = inkvm::request("/fs/raw/" + folder + "status.json", verify);
            checked = (code == 200 || code == 206) && verify == sent;
            printf("@ink VM readback HTTP %d match=%d\n", code, checked);
        }
    }
}
static void cloud(void *) {
    for (;;) {
        wifi_ap_record_t ap = {};
        bool joined = esp_wifi_sta_get_ap_info(&ap) == ESP_OK;
        if (joined && !esp_sntp_enabled()) {
            esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG("time.google.com");
            esp_netif_sntp_init(&cfg);
        }
        Desk snapshot;
        {
            Lock lock(guard);
            snapshot = desk;
        }
        bool clock = time(nullptr) > 1735689600;
        auto result = parse(joined && clock ? syncPage(snapshot, ap.rssi) : "");
        auto page = get(result.get(), "page");
        bool ok = validPage(page);
        int wait = ok ? 15 : 5;
        {
            Lock lock(guard);
            if (desk.wifi != joined || desk.online != ok)
                desk.redraw = true;
            desk.wifi = joined;
            desk.online = ok;
            if (ok) {
                if (!desk.pair.empty() && snapshot.pair == desk.pair) {
                    if (cJSON_IsTrue(get(result.get(), "paired")))
                        closePair();
                    else if (!desk.pairReady) {
                        desk.pairReady = true;
                        desk.redraw = true;
                    }
                    wait = 4;
                }
                int rev = num(result.get(), "rev");
                if (desk.mutation == snapshot.mutation) {
                    if (desk.rev != rev || !desk.mutation.empty()) {
                        desk.page = encode(page);
                        desk.rev = rev;
                        desk.mutation.clear();
                        desk.room = false;
                        desk.redraw = true;
                        desk.activity = seconds();
                        save("cache", std::to_string(rev) + "\n" + desk.page);
                        wait = 2;
                    }
                } else if (!snapshot.mutation.empty() && !cJSON_IsTrue(get(result.get(), "conflict")))
                    desk.rev = rev;
            }
        }
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(wait * 1000));
    }
}

static void font(const lgfx::IFont *f, float scale = 1) {
    canvas.setFont(f);
    canvas.setTextSize(scale);
}
static void text(int x, int y, const string &s) { canvas.drawString(s.c_str(), x, y); }
static void lines(string s, int x, int y, int width, int count, int dy) {
    while (!s.empty() && count-- > 0) {
        size_t end = 0, space = 0;
        while (end < s.size() && s[end] != '\n') {
            auto next = end + 1;
            while (next < s.size() && (s[next] & 0xc0) == 0x80)
                ++next;
            if (canvas.textWidth(s.substr(0, next).c_str()) > width) {
                if (space)
                    end = space;
                break;
            }
            if (s[end] == ' ')
                space = end;
            end = next;
        }
        text(x, y, s.substr(0, end) + (count == 0 && end < s.size() ? "..." : ""));
        s.erase(0, end);
        if (!s.empty() && (s[0] == '\n' || s[0] == ' '))
            s.erase(0, 1);
        y += dy;
    }
}
#include "ink_ui.inc"
static void render(const Desk &state) {
    static int lastKeyboard = -1;
    const auto &ed = state.editor;
    if (ed.editing()) {
        int layout = (ed.symbols ? 2 : ed.caps ? 1 : 0) + (ed.draft().empty() && !ed.cleared.empty() ? 3 : 0);
        bool partial = lastKeyboard == layout;
        if (!partial)
            canvas.fillScreen(TFT_WHITE);
        compose(state, partial);
        lcd.setEpdMode(partial ? epd_fast : epd_text);
        if (partial)
            lcd.setClipRect(0, 0, 960, ink::keyTop);
        canvas.pushSprite(0, 0);
        lcd.clearClipRect();
        if (!partial)
            printf("@ink display=keyboard\n");
        lastKeyboard = layout;
        return;
    }
    lastKeyboard = -1;
    canvas.fillScreen(TFT_WHITE);
    canvas.setTextColor(TFT_BLACK);
    auto page = parse(state.page);
    auto p = page.get();
    auto mode = str(p, "mode");
    auto title = str(p, "title");
    bool pairing = !state.code.empty();
    font(&fonts::FreeSerifBold18pt7b);
    text(32, 13, "Muse Ink");
    font(&fonts::DejaVu18);
    text(252, 22, noise_ctrl_is_connected() ? "MUSE  /  ON" : "MUSE  /  OFF");
    text(461, 22, state.online ? "CLOUD  /  ON" : state.wifi ? "SYNC ..." : "NO WI-FI");
    char stamp[80] = {};
    if (std::isfinite(state.temp)) {
        snprintf(stamp, sizeof stamp, "%.1f C   %.0f%%", state.temp, state.humidity);
        text(644, 22, stamp);
    }
    time_t now = time(nullptr);
    tm date = {};
    localtime_r(&now, &date);
    if (now > 1735689600) {
        strftime(stamp, sizeof stamp, "%H:%M", &date);
        text(863, 22, stamp);
    }
    canvas.fillRect(30, 61, 900, 2, TFT_BLACK);
    bool menu = ed.screen != Screen::Page;
    if (menu) {
        actions(state, p);
    } else if (pairing) {
        font(&fonts::FreeSerifBold24pt7b);
        text(52, 97, "Collega il tuo Paper");
        font(&fonts::DejaVu24);
        text(54, 180, "museink.pubblica.app");
        text(54, 242, "MAC    " + mac);
        font(&fonts::DejaVu56);
        text(51, 314, state.pairReady ? state.code : "...");
        font(&fonts::DejaVu18);
        text(54, 405, state.pairReady ? "Codice monouso  /  3 minuti" : "Attendo la connessione al server");
        canvas.drawPng(room, sizeof room, 536, 151, 0, 0, 0, 0, 0.8f);
    } else if (state.room || mode == "home") {
        canvas.drawPng(room, sizeof room, 32, 116);
        string mood =
            state.room ? (date.tm_hour >= 22 || date.tm_hour < 7 ? "sleep" : "calm") : str(p, "mood");
        if (mood == "sleep" || mood == "happy") {
            for (int x : {216, 278}) {
                canvas.fillRect(x - 2, 274, 16, 24, TFT_WHITE);
                canvas.fillRect(x, 285, 13, 4, TFT_BLACK);
                if (mood == "happy")
                    canvas.fillRect(x + 3, 281, 7, 4, TFT_BLACK);
            }
        }
        font(&fonts::DejaVu18);
        text(550, 110,
             mood == "busy"    ? "IN STUDIO"
             : mood == "sleep" ? "Z Z Z"
             : mood == "happy" ? "BUONUMORE"
                               : "IN PAUSA");
        font(&fonts::efontCN_24, 1.6f);
        lines(state.room ? "La stanza di Ink" : title, 548, 156, 380, 2, 47);
        font(&fonts::efontCN_24, 1.05f);
        lines(state.room ? "Tocca Ink per scrivere a Muse o Pagina per tornare ai tuoi appunti."
                         : str(p, "text"),
              550, 275, 365, 5, 32);
    } else {
        font(&fonts::efontCN_24, 1.65f);
        lines(title, 32, 85, 890, 1, 44);
        if (mode == "list" || mode == "ask") {
            auto items = get(p, "items");
            font(&fonts::efontCN_24, 1.25f);
            for (int i = 0; i < cJSON_GetArraySize(items); ++i) {
                int y = 150 + i * 60;
                bool selected = mode == "list" ? (num(p, "done") & (1 << i)) : num(p, "answer") == i + 1;
                canvas.drawRoundRect(34, y + 5, 34, 34, mode == "list" ? 4 : 17, TFT_BLACK);
                if (selected)
                    canvas.fillRoundRect(39, y + 10, 24, 24, mode == "list" ? 2 : 12, TFT_BLACK);
                text(92, y + 4, cJSON_GetArrayItem(items, i)->valuestring);
                canvas.drawFastHLine(34, y + 52, 884, TFT_LIGHTGREY);
            }
        } else if (mode == "focus") {
            int left = std::max(0, (int)(num(p, "until") - now));
            font(&fonts::DejaVu72, 1.8f);
            text(120, 196, left ? std::to_string((left + 59) / 60) + " min" : "Fine!");
            canvas.drawRect(40, 400, 880, 19, TFT_BLACK);
            canvas.fillRect(40, 400, 880 - std::min(880, 880 * left / (60 * num(p, "minutes"))), 19,
                            TFT_BLACK);
        } else {
            font(&fonts::efontCN_24, 1.25f);
            lines(str(p, "text"), 36, 160, 874, 7, 40);
        }
    }
    if (!menu) {
        canvas.fillRect(30, 460, 900, 2, TFT_BLACK);
        font(&fonts::DejaVu24);
        text(45, 486, pairing ? "Indietro" : state.room ? "Pagina" : "Stanza");
        if (!pairing) {
            button(307, 468, 346, 64, "Chiedi a Muse", true);
            if (state.turn.state != Delivery::Idle) {
                font(&fonts::DejaVu18);
                canvas.fillRect(224, 10, 625, 46, TFT_WHITE);
                text(247, 23, state.turn.status());
            }
            font(&fonts::DejaVu24);
            text(717, 486, mode == "ask" && num(p, "answer") && !state.room ? "Invia scelta" : "Scrivi");
        }
    }
    lcd.setEpdMode(epd_quality);
    canvas.pushSprite(0, 0);
    lcd.waitDisplay();
    printf("@ink display=%s rev=%d stack=%u\n",
           menu         ? "menu"
           : pairing    ? "connect"
           : state.room ? "room"
                        : mode.c_str(),
           state.rev, (unsigned)uxTaskGetStackHighWaterMark(nullptr));
}
static void tap(int x, int y, bool wheel = false) {
    Lock lock(guard);
    desk.activity = seconds();
    if (!desk.code.empty()) {
        if (y >= 455) {
            closePair();
            wake();
        }
        return;
    }
    auto &ed = desk.editor;
    if (ed.screen != Screen::Page) {
        if (wheel) {
            ed.open(ed.screen == Screen::Menu ? Screen::Page : Screen::Menu);
            desk.redraw = true;
        } else
            actionTap(x, y);
        return;
    }
    auto page = parse(desk.page);
    auto p = page.get();
    auto mode = str(p, "mode");
    if (y >= 455) {
        if (x < 315)
            desk.room = !desk.room;
        else if (x > 655 && !wheel) {
            if (!desk.room && mode == "ask" && num(p, "answer"))
                ed.suggest(ink::suggestion(3, p));
            else
                ed.open(Screen::Message);
        } else
            ed.open(Screen::Menu);
        desk.redraw = true;
        wake();
        return;
    }
    if ((desk.room || mode == "home") && x < 520 && y > 95) {
        ed.open(Screen::Menu);
        desk.redraw = true;
        return;
    }
    if (desk.room) {
        desk.room = false;
        desk.redraw = true;
        return;
    }
    if ((mode != "list" && mode != "ask") || y < 145)
        return;
    int i = (y - 145) / 60;
    if (i >= cJSON_GetArraySize(get(p, "items")))
        return;
    const char *field = mode == "ask" ? "answer" : "done";
    int value = mode == "ask" ? i + 1 : (num(p, field) ^ (1 << i));
    cJSON_DeleteItemFromObject(p, field);
    cJSON_AddNumberToObject(p, field, value);
    change(encode(p));
}
static void sample() {
    uint8_t cmd[] = {0x24, 0x00}, buf[6] = {};
    if (!lgfx::i2c::transactionWrite(1, 0x44, cmd, 2, 100000))
        return;
    vTaskDelay(pdMS_TO_TICKS(24));
    if (!lgfx::i2c::transactionRead(1, 0x44, buf, 6, 100000))
        return;
    for (int k : {0, 3}) {
        uint8_t crc = 0xff;
        for (int j = k; j < k + 2; j++) {
            crc ^= buf[j];
            for (int b = 0; b < 8; ++b)
                crc = (crc & 128) ? (crc << 1) ^ 0x31 : crc << 1;
        }
        if (crc != buf[k + 2])
            return;
    }
    Lock lock(guard);
    desk.temp = -45 + 175.f * (buf[0] * 256 + buf[1]) / 65535;
    desk.humidity = 100.f * (buf[3] * 256 + buf[4]) / 65535;
    printf("@ink climate=ok\n");
}
static void displayTask(void *) {
    m5gfx::detect_config_t cfg;
    cfg.fixed_board = lgfx::board_M5Paper;
    lcd.setDetectConfig(cfg);
    if (!lcd.init()) {
        printf("@ink display init failed\n");
        vTaskDelete(nullptr);
        return;
    }
    lcd.setRotation(1);
    canvas.setPsram(true);
    canvas.setColorDepth(8);
    if (!canvas.createSprite(960, 540)) {
        printf("@ink canvas failed\n");
        vTaskDelete(nullptr);
        return;
    }
    printf("@ink LCD=%d x %d touch=%d\n", (int)lcd.width(), (int)lcd.height(), lcd.touch() != nullptr);
    int64_t lastMinute = -1;
    bool pressed = false, connected = false;
    for (;;) {
        int x = 0, y = 0;
        bool down = lcd.getTouch(&x, &y);
        bool wheel = !down;
        if (!down && gpio_get_level(GPIO_NUM_37) == 0) {
            down = true;
            x = 70;
            y = 490;
        }
        if (!down && gpio_get_level(GPIO_NUM_39) == 0) {
            down = true;
            x = 800;
            y = 490;
        }
        if (down && !pressed)
            tap(x, y, wheel);
        pressed = down;
        int64_t minute = time(nullptr) / 60;
        if (lastMinute != minute)
            sample();
        Desk view;
        bool repaint;
        {
            Lock lock(guard);
            if (!desk.code.empty() && seconds() >= desk.expires) {
                closePair();
                wake();
            }
            if (desk.turn.tick(seconds()))
                desk.redraw = true;
            if (desk.editor.screen == Screen::Page && !desk.room && desk.code.empty() &&
                seconds() - desk.activity >= 300) {
                auto p = parse(desk.page);
                auto m = str(p.get(), "mode");
                if (m != "home" && m != "focus") {
                    desk.room = true;
                    desk.redraw = true;
                }
                desk.activity = seconds();
            }
            repaint = desk.redraw || lastMinute != minute || connected != noise_ctrl_is_connected();
            connected = noise_ctrl_is_connected();
            if (repaint) {
                view = desk;
                desk.redraw = false;
            }
        }
        if (repaint) {
            lastMinute = minute;
            render(view);
            Lock lock(guard);
            bool visible = view.editor.screen == Screen::Page && !view.room && view.code.empty();
            if (!view.requested.empty() && visible)
                desk.painted = view.requested;
            if (view.mutation.empty() && visible)
                desk.shown = view.rev;
        }
        vTaskDelay(pdMS_TO_TICKS(25));
    }
}
void ink_hold() {
    gpio_set_direction(GPIO_NUM_2, GPIO_MODE_OUTPUT);
    gpio_set_level(GPIO_NUM_2, 1);
}
void ink_start() {
    gpio_set_direction(GPIO_NUM_37, GPIO_MODE_INPUT);
    gpio_set_direction(GPIO_NUM_39, GPIO_MODE_INPUT);
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();
    uint8_t bytes[6];
    ESP_ERROR_CHECK(esp_read_mac(bytes, ESP_MAC_WIFI_STA));
    mac = hexOf(bytes, 6);
    for (auto &c : mac)
        c = toupper(c);
    ESP_ERROR_CHECK(nvs_flash_init_partition("ink_data"));
    ESP_ERROR_CHECK(nvs_open_from_partition("ink_data", "ink", NVS_READWRITE, &storage));
    deviceKey = load("key");
    if (deviceKey.empty()) {
        deviceKey = nonce(32);
        save("key", deviceKey);
    }
    string saved = load("cache");
    auto split = saved.find('\n');
    if (split != string::npos && validPage(parse(saved.substr(split + 1)).get())) {
        desk.rev = atoi(saved.c_str());
        desk.page = saved.substr(split + 1);
    }
    desk.ready = true;
    xTaskCreate(displayTask, "ink_panel", 14336, nullptr, 3, nullptr);
    xTaskCreate(cloud, "ink_cloud", 12288, nullptr, 2, &network);
    xTaskCreate(mailbox, "ink_mail", 8192, nullptr, 2, &messenger);
}
