// Host tests use the same cJSON source as ESP-IDF and the production parser.
#include "ink_commands.hpp"
#include "ink_actions.hpp"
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
    ink::Editor ed;
    ed.open(ink::Screen::Message);
    ed.type(240, 480);
    ed.type(20, 200);
    ed.type(40, 480);
    ed.type(112, 370);
    assert(ed.message == "Qè");
    ed.type(900, 480);
    assert(ed.message == "Q");
    ed.suggest("Un suggerimento");
    ed.type(650, 480);
    assert(ed.draft().empty());
    ed.type(650, 480);
    assert(ed.draft() == "Un suggerimento" && ed.message == "Q");
    ed.open(ink::Screen::Note);
    for (int i = 0; i < 130; ++i)
        ed.type(50, 200);
    assert(ed.note.size() == ink::limit && ed.message == "Q");
    ed.type(960, 250);
    ed.type(-1, 245);
    assert(ed.note.size() == ink::limit);
    auto question = parse(R"({"mode":"ask","title":"Caffè?","items":["Sì","No"],"answer":1})");
    assert(ink::suggestion(3, question.get()).find("Sì") != string::npos);
    for (int i : {2, 3, 4}) {
        string message = ink::suggestion(i, question.get());
        auto body = parse(ink::chatBody("gadget-test", message));
        assert(str(body.get(), "node_id") == "gadget-test" && str(body.get(), "message").find(message) == 0);
    }
    assert(ink::chatBody("", "Ciao").empty());
    assert(ink::chatBody("node", "   ").empty());
    assert(ink::chatBody("node", string(109, 'a')).empty());
    ink::Turn turn;
    assert(!turn.queue("Domanda", false, 10) && turn.state == ink::Delivery::Offline);
    assert(turn.tick(40) && turn.state == ink::Delivery::Idle);
    assert(turn.queue("Domanda", true, 90) && !turn.queue("Duplicato", true, 91));
    turn.state = ink::Delivery::Sending;
    turn.finish(200, R"({"result":{"message_id":"one"}})", 100);
    assert(turn.state == ink::Delivery::Waiting && !turn.tick(189));
    assert(turn.tick(190) && !turn.busy());
    turn.state = ink::Delivery::Sending;
    turn.finish(200, "{}", 300);
    assert(turn.state == ink::Delivery::Unknown);
    puts("Muse Ink commands and interactions OK");
}
