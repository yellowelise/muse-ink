// Drawing helpers use the same keyboard geometry as Editor::type.
static void button(int x, int y, int w, int h, const string &label, bool solid = false) {
    if (solid)
        canvas.fillRoundRect(x, y, w, h, 10, TFT_BLACK);
    else
        canvas.drawRoundRect(x, y, w, h, 10, TFT_BLACK);
    canvas.setTextColor(solid ? TFT_WHITE : TFT_BLACK);
    text(x + (w - canvas.textWidth(label.c_str())) / 2, y + (h - canvas.fontHeight()) / 2, label);
    canvas.setTextColor(TFT_BLACK);
}

static void compose(const Desk &state, bool partial) {
    const auto &editor = state.editor;
    auto &draft = editor.draft();
    bool note = editor.screen == Screen::Note;
    bool enabled = !trimmed(draft).empty() && (note || (!state.turn.busy() && noise_ctrl_is_connected()));
    canvas.fillRect(0, 0, 960, ink::keyTop, TFT_WHITE);
    font(&fonts::DejaVu24);
    button(10, 4, 162, 58, "Indietro");
    button(726, 4, 224, 58, note ? "Salva sul Paper" : "Invia a Muse", enabled);
    font(&fonts::DejaVu18);
    string title = note                                 ? "Nota  /  sostituisce la pagina"
                   : !noise_ctrl_is_connected()         ? "Muse offline  /  bozza in memoria"
                   : state.turn.state != Delivery::Idle ? state.turn.status()
                                                        : "Messaggio per Muse";
    text(188, 24, title);
    text(623, 24, std::to_string(letters(draft)) + "/108");
    font(&fonts::efontCN_24);
    int i = 0;
    for (size_t pos = 0; pos < draft.size(); ++i) {
        size_t next = pos + 1;
        while (next < draft.size() && (draft[next] & 0xc0) == 0x80)
            ++next;
        text(30 + (i % 36) * 25, 70 + (i / 36) * 32, draft.substr(pos, next - pos));
        pos = next;
    }
    if (i < ink::limit)
        canvas.fillRect(30 + (i % 36) * 25, 71 + (i / 36) * 32, 2, 24, TFT_BLACK);
    if (partial)
        return;
    font(&fonts::efontCN_24, 1.35f);
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 10; ++col)
            button(96 * col + 4, ink::keyTop + row * ink::keyHeight + 4, 88, 83, editor.key(row, col));
    font(&fonts::DejaVu24);
    int y = ink::keyTop + 3 * ink::keyHeight + 4;
    button(4, y, 184, 83, editor.symbols ? "ABC" : "123 +");
    button(196, y, 184, 83, "Maiusc", editor.caps && !editor.symbols);
    button(388, y, 184, 83, "Spazio");
    button(580, y, 184, 83, draft.empty() && !editor.cleared.empty() ? "Ripristina" : "Svuota");
    button(772, y, 184, 83, "Cancella");
}

static void actions(const Desk &state, cJSON *p) {
    bool timer = state.editor.screen == Screen::Timer;
    bool choice = str(p, "mode") == "ask" && num(p, "answer") > 0;
    font(&fonts::DejaVu24);
    if (timer) {
        text(36, 85,
             time(nullptr) > 1735689600 ? "Avvia il timer sulla pagina del Paper"
                                        : "Attendi la sincronizzazione dell'orologio");
        for (int i = 0; i < 4; i++)
            button(30 + 460 * (i % 2), 145 + 150 * (i / 2), 440, 134,
                   std::to_string(ink::durations[i]) + " min");
    } else {
        text(36, 83, state.turn.state == Delivery::Idle ? "Cosa facciamo?" : state.turn.status());
        const char *labels[] = {state.editor.message.empty() ? "Scrivi a Muse" : "Riprendi messaggio",
                                state.editor.note.empty() ? "Nuova nota" : "Riprendi nota",
                                "Due idee per una pausa",
                                choice ? "Invia la mia scelta" : "Prossimo passo",
                                "Organizza la giornata",
                                "Timer rapido"};
        for (int i = 0; i < 6; i++)
            button(30 + 460 * (i % 2), 133 + 105 * (i / 2), 440, 94, labels[i], i == 0 || (i == 3 && choice));
    }
    button(30, 468, 280, 64, timer ? "Indietro" : "Pagina");
    if (!timer) {
        button(340, 468, 280, 64, "Aggiorna");
        button(650, 468, 280, 64, "Collega");
    }
}
static void beginPair() {
    char code[10];
    snprintf(code, sizeof code, "%08lu", (unsigned long)(esp_random() % 100000000));
    desk.code = code;
    desk.pair = digest(mac + ":" + desk.code);
    desk.expires = seconds() + 180;
    desk.editor.open(Screen::Page);
    wake();
}

static void actionTap(int x, int y) {
    auto &ed = desk.editor;
    desk.redraw = true;
    if (ed.editing()) {
        if (y >= ink::keyTop) {
            ed.type(x, y);
        } else if (y <= 65 && x <= 175) {
            ed.open(Screen::Menu);
        } else if (y <= 65 && x >= 725 && !trimmed(ed.draft()).empty()) {
            if (ed.screen != Screen::Note) {
                if (!desk.turn.queue(ed.draft(), messenger && noise_ctrl_is_connected(), seconds()))
                    return;
                ed.draft().clear();
                ed.open(Screen::Page);
                desk.room = false;
                xTaskNotifyGive(messenger);
            } else {
                auto args = parse(R"({"title":"Appunti"})");
                cJSON_AddStringToObject(args.get(), "text", ed.note.c_str());
                auto next = inputPage("display.note", args.get(), time(nullptr));
                if (!next.empty()) {
                    ed.note.clear();
                    ed.open(Screen::Page);
                    change(next);
                }
            }
        }
        return;
    }
    if (ed.screen == Screen::Timer) {
        if (y >= 465 && x < 320)
            ed.open(Screen::Menu);
        else if (y >= 145 && y < 445) {
            int index = (y - 145) / 150 * 2 + (x >= 480);
            auto args = parse("{}");
            cJSON_AddNumberToObject(args.get(), "minutes", ink::durations[index]);
            auto next = inputPage("display.timer", args.get(), time(nullptr));
            if (!next.empty()) {
                ed.open(Screen::Page);
                change(next);
            }
        }
        return;
    }
    if (y >= 465) {
        if (x >= 640)
            beginPair();
        else {
            ed.open(Screen::Page);
            desk.room = false;
            wake();
        }
    } else if (y >= 133 && y < 448) {
        int index = (y - 133) / 105 * 2 + (x >= 480);
        if (index == 5)
            ed.open(Screen::Timer);
        else if (index == 1)
            ed.open(Screen::Note);
        else {
            if (index != 0)
                ed.suggest(ink::suggestion(index, parse(desk.page).get()));
            else
                ed.open(Screen::Message);
        }
    }
}
