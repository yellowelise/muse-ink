// Inside build_register_json(), beside the standard Muse Gadget commands.
{
    auto title = [] {
        auto optional = cJSON_CreateObject();
        cJSON_AddItemToObject(optional, "title", string_param("Optional short title (36 characters max)."));
        return optional;
    };
    auto timer = cJSON_CreateObject();
    auto minutes = cJSON_AddObjectToObject(timer, "minutes");
    cJSON_AddStringToObject(minutes,"type","integer");
    cJSON_AddStringToObject(minutes,"description","Duration in minutes, from 1 to 120.");
    add_command(commands,"display.timer",
        "Start a visible focus countdown on Muse Ink / M5Paper. 'Avvia timer concentrazione 25 minuti' uses minutes=25. Returns the accepted page and end time.",
        timer,title());
    auto note = cJSON_CreateObject();
    cJSON_AddItemToObject(note,"text",string_param("Note body, 1-240 characters."));
    add_command(commands,"display.note","Show a note on Muse Ink / M5Paper and save to its archive. Returns the accepted page.",note,title());
    auto list = cJSON_CreateObject();
    cJSON_AddItemToObject(list,"items",string_param("1-5 labels of up to 36 characters each, separated by semicolons."));
    add_command(commands,"display.checklist","Show a touch checklist on Muse Ink / M5Paper. Returns the accepted page. Read checks later with paper.read.",list,title());
    auto show = cJSON_CreateObject();
    cJSON_AddItemToObject(show,"page",string_param(
        R"(JSON string, e.g. {"mode":"focus","minutes":25,"title":"Concentrazione"}. Modes: home, note, list, ask, focus. See device.guide.)"));
    add_command(commands,"paper.show","Send a page to Muse Ink / M5Paper and its cloud archive. Returns the accepted page. Prefer display.timer, display.note or display.checklist for those tasks.",show,nullptr);
    add_command(commands,"paper.read","Read the current Muse Ink / M5Paper page, remaining minutes, checked labels, answer, temperature and humidity. No arguments.",nullptr,nullptr);
}
