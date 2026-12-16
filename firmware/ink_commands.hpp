#pragma once
#include "ink.h"
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <string>
using std::string;
using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;
static Json parse(const string &s) { return Json(cJSON_Parse(s.c_str()), cJSON_Delete); }
static string encode(cJSON *obj) {
    char *raw = cJSON_PrintUnformatted(obj);
    string result = raw ? raw : "";
    cJSON_free(raw);
    return result;
}
static cJSON *get(cJSON *obj, const char *key) { return cJSON_GetObjectItemCaseSensitive(obj, key); }
static string str(cJSON *obj, const char *key) {
    auto s = cJSON_GetStringValue(get(obj, key));
    return s ? s : "";
}
static int num(cJSON *obj, const char *key) {
    auto n = get(obj, key);
    return cJSON_IsNumber(n) ? n->valueint : 0;
}
static int letters(const string &s) {
    int n = 0;
    for (unsigned char ch : s)
        if ((ch & 0xc0) != 0x80)
            ++n;
    return n;
}
static bool validPage(cJSON *p) {
    string m = str(p, "mode"), title = str(p, "title"), mood = str(p, "mood");
    if (title.empty() || letters(title) > 36 || letters(str(p, "text")) > 240)
        return false;
    if (get(p, "mood") && mood != "busy" && mood != "happy" && mood != "sleep" && mood != "calm")
        return false;
    if (m == "list" || m == "ask") {
        auto items = get(p, "items");
        int n = cJSON_GetArraySize(items);
        if (!cJSON_IsArray(items) || n < 1 || n > 5)
            return false;
        for (int i = 0; i < n; ++i) {
            auto item = cJSON_GetStringValue(cJSON_GetArrayItem(items, i));
            if (!item || !*item || letters(item) > 36)
                return false;
        }
        return true;
    }
    if (m == "focus")
        return num(p, "minutes") >= 1 && num(p, "minutes") <= 120;
    return m == "home" || m == "note";
}

static string trimmed(const string &s) {
    auto start = s.find_first_not_of(" \t\r\n");
    if (start == string::npos)
        return "";
    return s.substr(start, s.find_last_not_of(" \t\r\n") - start + 1);
}
static bool goodText(const string &s, int max) {
    if (letters(s) > max)
        return false;
    for (unsigned char c : s)
        if (c < 32 && c != '\n' && c != '\t')
            return false;
    return true;
}

static string inputPage(const string &cmd, cJSON *args, time_t now) {
    Json nested(nullptr, cJSON_Delete);
    if (auto page = get(args, "page"); cmd == "paper.show" && page) {
        if (cJSON_IsString(page)) {
            const char *s = page->valuestring;
            if (strlen(s) > 3000)
                return "";
            nested.reset(cJSON_ParseWithOpts(s, nullptr, true));
            args = nested.get();
        } else
            args = page;
    }
    if (!cJSON_IsObject(args))
        return "";
    string m = str(args, "mode");
    if (cmd == "display.timer" || m == "timer")
        m = "focus";
    if (cmd == "display.note")
        m = "note";
    if (cmd == "display.checklist" || m == "checklist")
        m = "list";
    if (m.empty()) {
        if (get(args, "minutes"))
            m = "focus";
        else if (get(args, "items"))
            m = "list";
        else if (get(args, "text"))
            m = "note";
    }
    auto output = parse("{}");
    auto p = output.get();
    cJSON_AddStringToObject(p, "mode", m.c_str());
    string title = trimmed(str(args, "title"));
    if (title.empty())
        title = m == "focus"  ? "Concentrazione"
                : m == "list" ? "Checklist"
                : m == "ask"  ? "Scegli"
                              : "Muse Ink";
    if (!goodText(title, 36))
        return "";
    cJSON_AddStringToObject(p, "title", title.c_str());
    if (m == "focus") {
        int minutes = num(args, "minutes");
        if (auto item = get(args, "minutes"); cJSON_IsString(item)) {
            string value = trimmed(item->valuestring);
            if (value.size() > 3 || value.find_first_not_of("0123456789") != string::npos)
                return "";
            minutes = atoi(value.c_str());
        } else if (!cJSON_IsNumber(item) || item->valuedouble != minutes)
            return "";
        if (minutes < 1 || minutes > 120 || now < 1735689600)
            return "";
        cJSON_AddNumberToObject(p, "minutes", minutes);
        cJSON_AddNumberToObject(p, "until", now + minutes * 60);
    } else if (m == "list" || m == "ask") {
        auto items = get(args, "items");
        auto out = cJSON_AddArrayToObject(p, "items");
        auto append = [&](string item) {
            item = trimmed(item);
            return !item.empty() && goodText(item, 36) && cJSON_GetArraySize(out) < 5 &&
                   cJSON_AddItemToArray(out, cJSON_CreateString(item.c_str()));
        };
        if (cJSON_IsArray(items)) {
            cJSON *item;
            cJSON_ArrayForEach(item,
                               items) if (!cJSON_IsString(item) || !append(item->valuestring)) return "";
        } else if (cJSON_IsString(items)) {
            string input = trimmed(items->valuestring);
            for (size_t start = 0; start < input.size();) {
                auto end = input.find_first_of(";\n", start);
                if (!append(input.substr(start, end - start)))
                    return "";
                if (end == string::npos)
                    break;
                start = end + 1;
            }
        }
        cJSON_AddNumberToObject(p, m == "list" ? "done" : "answer", 0);
    } else {
        const string text = trimmed(str(args, "text"));
        if (!goodText(text, 240) || (cmd == "display.note" && text.empty()))
            return "";
        cJSON_AddStringToObject(p, "text", text.c_str());
        if (get(args, "mood"))
            cJSON_AddStringToObject(p, "mood", str(args, "mood").c_str());
    }
    return validPage(p) ? encode(p) : "";
}

// The SDK forwards only payload, ok and the error message in link.result.
static cJSON *commandReply(const string &page, bool synced, float temperature, float humidity, time_t now) {
    auto result = cJSON_CreateObject();
    cJSON_AddBoolToObject(result, "ok", true);
    auto payload = cJSON_AddObjectToObject(result, "payload");
    auto p = parse(page).release();
    cJSON_AddItemToObject(payload, "page", p);
    cJSON_AddBoolToObject(payload, "synced", synced);
    cJSON_AddNumberToObject(payload, "temperature_c", temperature);
    cJSON_AddNumberToObject(payload, "humidity", humidity);
    auto mode = str(p, "mode");
    if (mode == "focus")
        cJSON_AddNumberToObject(payload, "remaining_minutes",
                                std::max<int64_t>(0, (num(p, "until") - now + 59) / 60));
    if (mode == "list") {
        auto checked = cJSON_AddArrayToObject(payload, "checked");
        auto items = get(p, "items");
        for (int i = 0; i < cJSON_GetArraySize(items); ++i)
            if (num(p, "done") & (1 << i))
                cJSON_AddItemToArray(checked, cJSON_Duplicate(cJSON_GetArrayItem(items, i), true));
    }
    if (mode == "ask" && num(p, "answer") > 0) {
        auto item = cJSON_GetArrayItem(get(p, "items"), num(p, "answer") - 1);
        if (cJSON_IsString(item))
            cJSON_AddStringToObject(payload, "selected", item->valuestring);
    }
    return result;
}
