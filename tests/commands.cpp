// Host tests use the same cJSON source as ESP-IDF and the production parser.
#include "ink_commands.hpp"
#include <cassert>
#include <cstdio>

int main() {
    constexpr time_t now = 1800000000;
    auto page = [&](const char *name, const char *json) {
        auto args = parse(json);
        return parse(inputPage(name, args.get(), now));
    };
    auto timer = page("display.timer", R"({"minutes":25})");
    assert(str(timer.get(), "mode") == "focus" && num(timer.get(), "until") == now + 1500);
    for (auto raw : {R"({"minutes":25})", R"({"page":{"mode":"timer","minutes":"25"}})",
                     R"({"page":"{\"mode\":\"focus\",\"minutes\":25}"})"})
        assert(encode(page("paper.show", raw).get()) == encode(timer.get()));
    Json reply(commandReply(encode(timer.get()), true, 22, 44, now + 61), cJSON_Delete);
    assert(cJSON_IsTrue(get(reply.get(), "ok")));
    assert(num(get(reply.get(), "payload"), "remaining_minutes") == 24);
    for (auto invalid :
         {R"({"minutes":0})", R"({"minutes":121})", R"({"minutes":2.5})", R"({"minutes":"1.0"})", "{}"})
        assert(!page("display.timer", invalid));
    auto list = page("display.checklist", R"({"items":"Caffè; Chiavi; Telefono"})");
    assert(cJSON_GetArraySize(get(list.get(), "items")) == 3);
    auto note = page("display.note", R"({"text":"Ciao!"})");
    assert(str(note.get(), "text") == "Ciao!");
    assert(!page("display.checklist", R"({"items":"a;b;c;d;e;f"})"));
    assert(!page("display.checklist", R"({"items":["a",null]})"));
    assert(!page("paper.show", R"({"page":"not JSON"})"));
    assert(!page("display.note", R"({"text":"   "})"));
    assert(!page("paper.show", R"({"page":{"mode":"other"}})"));
    reply.reset(commandReply(R"({"mode":"list","items":["a","b","c"],"done":5})", true, 22, 44, now));
    assert(encode(get(get(reply.get(), "payload"), "checked")) == R"(["a","c"])");
    reply.reset(commandReply(R"({"mode":"ask","items":["sì","no"],"answer":1})", false, 22, 44, now));
    assert(str(get(reply.get(), "payload"), "selected") == "sì");
    puts("Muse Ink commands OK");
}
