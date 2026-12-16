#pragma once
#include "ink_commands.hpp"

namespace ink {
enum class Screen { Page, Menu, Timer, Message, Suggestion, Note };
enum class Delivery { Idle, Queued, Sending, Waiting, Unknown, Offline, Timeout };
constexpr int limit = 108;
constexpr int durations[] = {5, 15, 25, 45};
constexpr int keyTop = 168, keyHeight = 91;

struct Editor {
    Screen screen = Screen::Page;
    string message, note, preset, cleared;
    bool caps = false, symbols = false;
    bool editing() const {
        return screen == Screen::Message || screen == Screen::Suggestion || screen == Screen::Note;
    }
    string &draft() {
        return screen == Screen::Note ? note : screen == Screen::Suggestion ? preset : message;
    }
    const string &draft() const {
        return screen == Screen::Note ? note : screen == Screen::Suggestion ? preset : message;
    }
    void open(Screen next) {
        screen = next;
        cleared.clear();
        caps = symbols = false;
    }
    void suggest(const string &prompt) {
        open(Screen::Suggestion);
        preset = prompt;
    }
    string key(int row, int col) const {
        static constexpr const char *alpha[] = {"qwertyuiop", "asdfghjkl'", "zxcvbnm,.?"};
        static constexpr const char *upper[] = {"QWERTYUIOP", "ASDFGHJKL\"", "ZXCVBNM:;!"};
        static constexpr const char *extra[] = {"1234567890", "+-*/=()#@%", ":;!_"};
        static constexpr const char *vowels[] = {"à", "è", "é", "ì", "ò", "ù"};
        if (symbols && row == 2 && col < 6)
            return vowels[col];
        if (symbols && row == 2)
            return string(1, extra[2][col - 6]);
        return string(1, (symbols ? extra : caps ? upper : alpha)[row][col]);
    }
    void type(int x, int y) {
        if (x < 0 || x >= 960 || y < keyTop || y >= keyTop + 4 * keyHeight)
            return;
        int row = (y - keyTop) / keyHeight, col = x / 96;
        if (row < 3) {
            if (letters(draft()) < limit)
                draft() += key(row, col);
        } else if (col < 2) {
            symbols = !symbols;
        } else if (col < 4) {
            caps = !caps;
            symbols = false;
        } else if (col < 6) {
            if (letters(draft()) < limit)
                draft() += " ";
        } else if (col < 8) {
            if (!draft().empty())
                cleared.clear();
            draft().swap(cleared);
        } else if (!draft().empty()) {
            size_t pos = draft().size() - 1;
            while (pos && (draft()[pos] & 0xc0) == 0x80)
                --pos;
            draft().erase(pos);
        }
    }
};

inline string suggestion(int index, cJSON *p) {
    if (index == 2)
        return "Proponimi due idee per una pausa. Mostra una domanda con due scelte sul Paper con paper.show "
               "in modo ask.";
    if (index == 4)
        return "Preparami una checklist di tre cose da fare oggi. Mostrala sul Paper con display.checklist.";
    auto mode = str(p, "mode");
    if (mode == "ask" && num(p, "answer") > 0) {
        auto label = cJSON_GetStringValue(cJSON_GetArrayItem(get(p, "items"), num(p, "answer") - 1));
        if (label)
            return "Per \"" + str(p, "title") + "\" scelgo \"" + label + "\". Come proseguo?";
    }
    if (mode == "list")
        return "Leggi la mia lista con paper.read, considera le spunte e consigliami il prossimo passo.";
    return "Leggi la pagina con paper.read e suggeriscimi un piccolo passo concreto da fare adesso.";
}

inline string chatBody(const string &node, const string &message) {
    if (node.empty() || trimmed(message).empty() || !goodText(message, limit))
        return "";
    auto body = parse("{}");
    cJSON_AddStringToObject(body.get(), "node_id", node.c_str());
    cJSON_AddStringToObject(body.get(), "output_modality", "text");
    string request = message +
                     "\n[Rispondi in italiano sul mio gadget Muse Ink M5Paper usando i suoi comandi. "
                     "Per il testo usa display.note (max 240 caratteri), per una domanda paper.show "
                     "con page stringa JSON, mode ask, title e items. Titolo e voci entro 36 caratteri.]";
    cJSON_AddStringToObject(body.get(), "message", request.c_str());
    return encode(body.get());
}

struct Turn {
    Delivery state = Delivery::Idle;
    string message;
    int64_t since = 0;
    bool busy() const {
        return state == Delivery::Queued || state == Delivery::Sending || state == Delivery::Waiting;
    }
    bool queue(const string &draft, bool connected, int64_t now) {
        string input = trimmed(draft);
        if (busy() || input.empty() || !goodText(input, limit))
            return false;
        if (!connected) {
            state = Delivery::Offline;
            since = now;
            return false;
        }
        message = input;
        state = Delivery::Queued;
        return true;
    }
    void finish(int status, const string &ack, int64_t now) {
        if (state != Delivery::Sending)
            return;
        auto root = parse(ack);
        auto result = get(root.get(), "result");
        bool accepted = status >= 200 && status < 300 &&
                        !str(cJSON_IsObject(result) ? result : root.get(), "message_id").empty();
        state = accepted ? Delivery::Waiting : status == 0 ? Delivery::Offline : Delivery::Unknown;
        since = now;
    }
    bool tick(int64_t now) {
        if (state == Delivery::Waiting && now - since >= 90) {
            state = Delivery::Timeout;
            since = now;
            return true;
        }
        if (!busy() && state != Delivery::Idle && now - since >= 30) {
            state = Delivery::Idle;
            message.clear();
            return true;
        }
        return false;
    }
    const char *status() const {
        switch (state) {
        case Delivery::Queued:
        case Delivery::Sending:
            return "Invio a Muse...";
        case Delivery::Waiting:
            return "Inviato. Attendo la pagina di Muse...";
        case Delivery::Unknown:
            return "Invio incerto. Controlla la chat Muse.";
        case Delivery::Timeout:
            return "Nessuna nuova pagina. Controlla la chat.";
        case Delivery::Offline:
            return "Invio non riuscito. Riprova con Muse ON.";
        default:
            return "";
        }
    }
};
} // namespace ink
