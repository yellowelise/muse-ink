"""Install the M5Paper hooks in the pinned Muse Gadget SDK build copy."""
from pathlib import Path


def edit(name, old, new):
    path = Path("main") / name
    src = path.read_text()
    if new in src:
        return
    if src.count(old) != 1:
        raise RuntimeError(f"Unexpected SDK source in {name}: {old}")
    path.write_text(src.replace(old, new))


edit("CMakeLists.txt", '"app.c"', '"app.c" "ink.cpp"')
edit("CMakeLists.txt", 'set(GADGET_REQUIRES', 'set(GADGET_REQUIRES M5GFX esp_driver_gpio nvs_flash esp_netif')
edit("main.c", 'void app_main(void) {', '''#include "ink.h"
void app_main(void) {
    ink_hold();''')
edit("app.c", '#define WIFI_WITHOUT_PAIRING 0', '#define WIFI_WITHOUT_PAIRING 1 // Muse Ink also uses its own cloud before pairing')
edit("app.c", 'static cJSON *on_ws_command(', '#include "ink.h"\nstatic cJSON *on_ws_command(')
edit("app.c", '    if (strcmp(command, "device.list_vms") == 0) {', '''    if (!strcmp(command, "paper.show") || !strcmp(command, "paper.read")) {
        cJSON *reply = ink_command(command, params);
        return reply ? reply : command_error("invalid_page", "Check the page JSON or wait until the display is ready.");
    }
    if (strcmp(command, "device.list_vms") == 0) {''')
edit("app.c", '    // Restore endpoints only after saved setup has been validated or repaired.', '''    // Restore endpoints only after saved setup has been validated or repaired.
    ink_start();''')
edit("noise_control.cpp", '    add_command(commands, "device.health",', '''    cJSON *fields = cJSON_CreateObject();
    cJSON_AddItemToObject(fields, "page", string_param(
        "JSON string: {mode: home|note|list|ask|focus, title: up to 36 characters, "
        "text: up to 240 characters for a note, items: array of 1-5 labels up to 36 characters for list/ask, "
        "minutes: 1-120 for focus, mood: calm|busy|sleep|happy}. Use short Italian labels."));
    add_command(commands, "paper.show",
        "Put a note, checklist, multiple choice question, focus timer or companion on Muse Ink. "
        "The page is also saved to the owner's Muse Ink cloud archive.", fields, nullptr);
    add_command(commands, "paper.read",
        "Read current Muse Ink page, checked items (done bit mask), answer (one-based, 0 pending), "
        "temperature and humidity. Read again to see later touch input.", nullptr, nullptr);
    add_command(commands, "device.health",''')
edit("sdk_token_console.c", '    if (proxy_command(line)) return true;', '''    if (!strncmp(line, "ink_wifi=", 9)) {
        cJSON *args = cJSON_Parse(line + 9);
        cJSON *id = cJSON_GetObjectItem(args, "ssid");
        cJSON *pw = cJSON_GetObjectItem(args, "password");
        bool ok = cJSON_IsString(id) && cJSON_IsString(pw) && id->valuestring[0]
            && strlen(id->valuestring) <= 32 && strlen(pw->valuestring) <= 63
            && wifi_known_remember(id->valuestring, pw->valuestring,
                pw->valuestring[0] ? WIFI_KNOWN_AUTH_PSK : WIFI_KNOWN_AUTH_OPEN, 0);
        cJSON_Delete(args);
        puts(ok ? "@ink_wifi ok" : "@ink_wifi error");
        fflush(stdout);
        if (ok) muse_restart_soon(MUSE_RESTART_SETUP);
        return true;
    }
    if (proxy_command(line)) return true;''')

# GPIO38 has an external pull-up on the Paper and no internal pull-up.
edit("button.c", ".pull_up_en = GPIO_PULLUP_ENABLE,", ".pull_up_en = GPIO_PULLUP_DISABLE, // M5Paper GPIO38")
