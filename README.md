# Muse Ink

Un compagno da scrivania per **M5Paper originale**, con comandi nativi per Meta Muse, touch e un pannello web multiutente. Interfaccia in italiano, modalità orizzontale 960 × 540. Il gatto Ink è disegnato in SVG e viene rasterizzato durante la compilazione.

![La stanza di Ink](public/room.svg)

[Apri la scrivania](https://museink.pubblica.app) · [SDK Muse](https://github.com/facebookincubator/muse-gadget-sdk/tree/main/esp32) · [M5GFX](https://github.com/m5stack/M5GFX)

## Sul Paper

- **Chiedi a Muse** apre il menu. Prova **Due idee per una pausa**, verifica il testo e tocca **Invia a Muse**. Quando appare la domanda, tocca una risposta e poi **Invia scelta**. Puoi cambiare il messaggio prima di confermare con **Invia a Muse**.
- **Scrivi** apre la tastiera. Hai 108 caratteri, **123 +** per cifre e accenti, **Maiusc**, **Cancella** e **Svuota**. Subito dopo aver svuotato il campo puoi recuperare il testo con **Ripristina**. Le bozze di messaggio libero e nota rimangono in RAM fino all'invio, al salvataggio o al riavvio. I suggerimenti modificabili hanno un campo separato.
- **Organizza la giornata** propone a Muse di creare una checklist. Tocca le voci per spuntarle. Con **Prossimo passo** puoi chiedere a Muse di leggere la pagina e tener conto delle spunte.
- Nel menu, **Nuova nota** e **Timer rapido** sostituiscono la pagina e si sincronizzano con la scrivania web. Funzionano anche senza Muse. Scegli 5, 15, 25 o 45 minuti per avviare subito il timer, dopo la sincronizzazione iniziale dell'orologio.
- **Stanza** mostra Ink. Tocca il gatto per aprire il menu o **Pagina** per tornare agli appunti. Dopo cinque minuti di inattività una nota, lista o domanda lascia spazio alla stanza. Le due direzioni della rotellina richiamano stanza e menu. Nel menu e sulla tastiera tornano indietro.
- Nel menu, **Aggiorna** richiede la sincronizzazione e **Collega** mostra MAC e codice monouso. Inseriscili sul pannello entro tre minuti. Un nuovo abbinamento web sostituisce la sessione precedente.
- Le indicazioni **MUSE** e **CLOUD** mostrano due connessioni indipendenti. Il pannello web funziona anche prima dell'abbinamento a Muse.

### Quando parte un messaggio

Solo **Invia a Muse** spedisce il testo alla chat dell'account Muse abbinato. La selezione di una risposta e le spunte aggiornano la pagina sincronizzata, leggibile da Muse con `paper.read`. Il firmware aggiunge al messaggio istruzioni per mostrare la risposta sul Paper e usa `POST /chat/stream` nella sessione SDK del dispositivo. Il testo della bozza resta fuori dal backend Muse Ink. Le pagine mostrate, comprese le risposte di Muse, seguono la normale sincronizzazione.

Il Paper segnala l'invio quando riceve un identificativo del messaggio e aspetta una nuova pagina dal gadget. Se dopo 90 secondi non arriva una pagina o l'invio risulta incerto, controlla la chat Muse prima di riprovare. Non ci sono reinvii automatici né lettura della cronologia della chat.

## Abbinamento a Muse

Con il token già caricato, nell'app Muse abilita *Settings → Devices → Developer mode → Allow community devices*. Usa **Add Device**, seleziona il dispositivo che inizia per `MuseGadget-Ink-` e premi brevemente il centro della rotellina quando l'app lo richiede. Segui la procedura di rete proposta dal telefono. La pressione lunga è riservata alla gestione dell'abbinamento dall'SDK.

Chiedi a Muse «Avvia sul mio M5Paper un timer concentrazione di 25 minuti» oppure «Mostra sul Paper la checklist per il viaggio». Spunta una voce e chiedi «Leggi il Paper e dimmi cosa manca».

Se Muse cerca un connettore, incolla nella sua chat questo messaggio.

> Usa il mio gadget abbinato Muse Ink M5Paper. Leggi la sua guida con device.guide e avvia un timer di 25 minuti con display.timer. Se i comandi del gadget non sono disponibili, segui la guida https://github.com/yellowelise/muse-ink/blob/main/skills/gadget-muse-ink/SKILL.md

| Comando | Comportamento |
| --- | --- |
| `display.timer` | Avvia il timer visivo con `{"minutes":25}`. |
| `display.note` | Mostra un messaggio con `{"text":"Chiama Luca"}`. |
| `display.checklist` | Crea una lista con `{"items":"Caffè;Chiavi;Telefono"}`. |
| `paper.show` | Accetta il parametro `page`, una stringa JSON. Visualizza la pagina e ne accoda la sincronizzazione. |
| `paper.read` | Restituisce la pagina corrente, lo stato della sincronizzazione, la temperatura e l'umidità. Le interazioni successive si leggono con una nuova richiesta. |

Contenuto di esempio del parametro `page` prima della serializzazione:

```json
{"mode":"ask","title":"Cosa preparo?","items":["Briefing","Checklist","Timer"]}
```

Campi comuni: `title` (1–36 caratteri), `mode` e, facoltativamente, `mood` (`calm`, `sleep`, `busy`, `happy`). Per `note` e `home` usa `text` (fino a 240 caratteri, preferibilmente più breve nel companion). Per `list` e `ask` usa `items` (1–5 stringhe di massimo 36 caratteri). Per `focus` indica `minutes` da 1 a 120. Il campo `done` usa un bit per voce, partendo dal bit meno significativo. `answer` vale zero in attesa, poi parte da uno.

## File nella VM abbinata

Per le chat che possono scrivere file sulla VM ma non invocare un gadget, il firmware controlla ogni 7 secondi `~/MuseInk/<ID>/page.json`. ID è il suffisso di sei caratteri del nome Bluetooth. Il Paper crea e aggiorna `status.json` nella stessa directory. Il file di stato contiene la ricevuta e le istruzioni per la richiesta, senza testo degli appunti né credenziali. Il dispositivo verifica la ricevuta alla prima scrittura.

Il file di ingresso accetta una sola pagina JSON alla volta, massimo 3072 byte, con campo `id` contenente l'ora Unix in secondi come stringa di 10 cifre. Il dispositivo ignora ID già elaborati, richieste vecchie di almeno cinque minuti e richieste anticipate di oltre 30 secondi. Attendi lo stesso ID e lo stato `displayed` nella ricevuta. Le pagine seguono la stessa sincronizzazione cloud dei comandi nativi. La [guida per Muse](skills/gadget-muse-ink/SKILL.md) contiene un esempio.

## Firmware

La configurazione è per ESP32 classico revisione 3 o successiva, flash da 16 MB, PSRAM, IT8951, GT911 e SHT30. Esclude PaperS3. È una build di sviluppo per uso da scrivania, con Wi-Fi attivo, alimentazione USB consigliata e fuso Europa/Roma. La microSD non è necessaria.

1. Prepara Linux o WSL con ESP-IDF **v6.0.3**, target `esp32`, Python 3, Ninja, curl e `rsvg-convert` (pacchetto Debian `librsvg2-bin`). Attiva l'ambiente ESP-IDF con il suo `export.sh`.
2. Esegui `bash firmware/build.sh`. Lo script scarica le revisioni fissate di Muse Gadget SDK e M5GFX in `~/.cache/muse-ink/v2`. Dopo la build, esegui `bash tests/commands.sh` per provare il parser e le risposte con lo stesso cJSON del firmware. Per una build pulita usa un percorso assoluto vuoto in `INK_BUILD`. Non inserire token in sdkconfig. L'avviso di build relativo al token mancante è previsto per la configurazione USB.
3. Prima di installare, verifica modello e porta. Salva una copia privata della flash da 16 MB fuori dal repository. La tabella partizioni in `firmware/ink.csv` è specifica di Muse Ink. Per una prima installazione usa `idf.py -B build-ink -p /dev/ttyUSB0 flash` dalla cartella `~/.cache/muse-ink/v2/sdk/esp32` con il dispositivo accessibile a Linux, oppure usa `esptool` con gli indirizzi in `build-ink/flash_args`. Sostituisci la porta con quella della tua scheda. Un aggiornamento dello stesso layout può scrivere solo l'app nello slot attivo. **Evita di cancellare ink_data** perché contiene l'identità cloud del Paper.
4. Genera un [token SDK](https://gadgets.muse.ai/settings/sdk-tokens) e consulta i [termini](https://gadgets.muse.ai/sdk-terms). Installa pyserial sul computer collegato via USB e usa questi comandi, attendendo il riavvio tra i due.

```sh
python -m pip install pyserial
python firmware/setup_usb.py COM3 muse
python firmware/setup_usb.py COM3 wifi
```

Lo script chiede i dati nel terminale. In alternativa la rete si configura dal pannello con Web Serial in Chrome o Edge. Il firmware aspetta la sincronizzazione dell'ora via SNTP prima della prima richiesta HTTPS. Il codice web appare dopo la conferma del server.

## Backend

Node.js 24 con SQLite integrato. Nessuna dipendenza npm. Avvia `node server.mjs` ed esegui `node --test tests/server.test.mjs`. In Coolify seleziona il Dockerfile, porta 3000, volume persistente su `/data`, HTTPS e una sola replica. Il controllo di salute è `GET /health`. Per ospitare il servizio su un dominio diverso modifica l'URL e il testo in `firmware/ink.cpp` e ricompila.

Il dispositivo si registra al primo contatto con il MAC Wi-Fi normalizzato e una chiave casuale a 256 bit. Il server conserva l'hash della chiave. Il primo accesso è fiduciario, senza attestazione hardware. Un MAC già registrato richiede la stessa chiave. Non eliminare la partizione del Paper o il volume del server senza un piano di recupero. Il pannello usa un cookie di sessione Secure e HttpOnly valido 30 giorni. L'archivio conserva le ultime 40 revisioni per MAC, incluse le spunte. In un conflitto vince la versione già accettata dal server. L'ultima pagina sincronizzata è memorizzata sulla scheda. Modifiche offline ancora in RAM possono perdersi al riavvio.

Le pagine inviate da Muse sono copiate anche nel backend. Il database contiene pagine e telemetria in chiaro e la memoria NVS del dispositivo non è cifrata. Proteggi scheda, backup, accesso al server e volume. Il firmware usa la firma di sviluppo dell'SDK, senza attivare Secure Boot o scrivere eFuse. Prima della distribuzione a terzi servono chiavi di produzione, gestione del cambio proprietario e una procedura di recupero dell'identità.
