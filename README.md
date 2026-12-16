<p align="center">
  <img src="docs/images/muse-ink.png" width="100%" alt="Muse Ink · M5Paper × Meta Muse · ESP32 + M5GFX + e-ink">
</p>

<p align="center">
  <strong>Italiano</strong> · <a href="README.en.md">English</a> &nbsp; / &nbsp;
  <a href="https://museink.pubblica.app">Apri la scrivania ↗</a> ·
  <a href="#installazione">Installazione</a> ·
  <a href="#per-chi-sviluppa">API e server</a>
</p>

# Muse Ink · Il tuo Muse, su carta

**Scrivi a Meta Muse dal tuo M5Paper e rispondi direttamente sull’e-ink.** Chiedi due idee per una pausa, scegli una passeggiata e fai preparare a Muse una lista di cose da portare. Le spunte restano sul Paper e puoi riprendere la stessa lista dal browser.

Il progetto riunisce [firmware ESP32](firmware/ink.cpp), [scrivania web](public/) e [server multiutente](server.mjs). Ink, il gatto in [pixel art](public/room.svg), ti fa compagnia tra una pagina e l’altra.

## Un giro sul Paper

| 01 · La stanza di Ink | 02 · Sei azioni |
| :--- | :--- |
| [![Tocca il gatto per aprire il menu](docs/images/home.png)](docs/images/home.png) | [![Scegli una domanda, una nota o un timer](docs/images/menu.png)](docs/images/menu.png) |

| 03 · Scrivi a Muse | 04 · Rispondi con un tocco |
| :--- | :--- |
| [![Rivedi il testo e conferma l’invio](docs/images/keyboard.png)](docs/images/keyboard.png) | [![Scegli la passeggiata e invia la scelta](docs/images/choice.png)](docs/images/choice.png) |

| 05 · Una mattina in bici | 06 · Tempo per scrivere |
| :--- | :--- |
| [![Le prime due cose sono già fatte](docs/images/checklist.png)](docs/images/checklist.png) | [![Mancano 17 minuti alla fine della sessione](docs/images/timer.png)](docs/images/timer.png) |

<sub>Schermate a 960 × 540 generate su computer con il codice di disegno M5GFX del firmware e dati di esempio. Apri ogni immagine per vederla a dimensione intera.</sub>

### La prima conversazione

1. Tocca **Chiedi a Muse → Due idee per una pausa**. Modifica il suggerimento oppure usa **Scrivi** per partire da zero.
2. Tocca **Invia a Muse**. Il Paper conferma quando riceve l’ID del messaggio e aspetta una nuova pagina.
3. Scegli una risposta sullo schermo. **Invia scelta** apre il testo modificabile. Per spedirlo, tocca ancora **Invia a Muse**.

Spuntare una voce o selezionare un’opzione aggiorna la pagina sincronizzata. Solo **Invia a Muse** scrive in chat. Per provare una checklist, scegli **Organizza la giornata**, spunta le attività completate e usa **Prossimo passo** per chiedere a Muse da dove ripartire.

<details>
<summary><strong>Tastiera, rotellina e funzioni senza Muse</strong></summary>

- La tastiera accetta 108 caratteri. **123 +** apre cifre e accenti. **Maiusc** cambia le maiuscole. Subito dopo **Svuota** puoi usare **Ripristina**. Le bozze di note e messaggi restano in RAM fino al salvataggio, all’invio o al riavvio. I suggerimenti hanno un campo separato.
- **Nuova nota** e **Timer rapido** sostituiscono la pagina anche senza Muse. Dopo la prima sincronizzazione dell’orologio puoi avviare un timer visivo da 5, 15, 25 o 45 minuti. Il display si aggiorna al cambio di minuto. Il timer è silenzioso.
- Le due direzioni della rotellina aprono la stanza e il menu. Nel menu e sulla tastiera tornano indietro. Dopo cinque minuti senza interazioni, la stanza prende il posto di note, domande e liste. Tocca **Pagina** per tornare.
- **MUSE** e **CLOUD** mostrano connessioni indipendenti. **Aggiorna** richiede la sincronizzazione con la scrivania, che di norma avviene ogni 15 secondi.

</details>

## La scrivania web

[![Editor web con la stessa checklist del Paper, due voci completate e archivio](docs/images/desk.png)](https://museink.pubblica.app)

Dal browser puoi inviare note, checklist, domande, timer e pagine con Ink. **Sul Paper** indica che il dispositivo ha mostrato la revisione corrente. L’archivio conserva le ultime 40 revisioni per dispositivo. Scegline una per riaprirla nell’editor.

<details>
<summary><strong>Collega il browser al tuo Paper</strong> · Mostra la schermata di abbinamento</summary>

1. Sul Paper tocca **Chiedi a Muse → Collega** e attendi la conferma del server.
2. Apri [museink.pubblica.app](https://museink.pubblica.app) e inserisci il MAC e il codice monouso di otto cifre entro tre minuti.
3. Un nuovo abbinamento web sostituisce la sessione precedente. Puoi usare la scrivania anche prima di abbinare Meta Muse.

![Pagina di abbinamento con i campi MAC e codice vuoti](docs/images/pairing.png)

Entrambe le schermate web sono catture di Chromium con dati dimostrativi.

</details>

## Installazione

> [!IMPORTANT]
> Usa l’**M5Paper originale** con ESP32 classico rev. 3 o successiva, flash da 16 MB, PSRAM, IT8951, GT911 e SHT30. Il PaperS3 è escluso. Questa build di sviluppo tiene attivo il Wi-Fi a 2,4 GHz. Consigliamo l’alimentazione USB. La microSD è facoltativa. L’interfaccia è in italiano e l’orologio usa il fuso di Roma.

### 1 · Compila e verifica

Su Linux o WSL prepara ESP-IDF **v6.0.3** per `esp32`, Python 3, Ninja, curl, un compilatore C/C++ per i test e `rsvg-convert` (`librsvg2-bin` su Debian). Attiva l’ambiente ESP-IDF con il suo `export.sh`.

```bash
git clone https://github.com/yellowelise/muse-ink.git
cd muse-ink
bash firmware/build.sh
bash tests/commands.sh
```

[Lo script](firmware/build.sh) scarica versioni precise di [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk/tree/8e5cc117f2132e8d81041e47249c882fbface90d/esp32) e [M5GFX](https://github.com/m5stack/M5GFX/tree/504242a08f9f0518455596316cd83e92c66aeb10) in `~/.cache/muse-ink/v2`. Per una build pulita imposta `INK_BUILD` su una cartella vuota con percorso assoluto. L’avviso sul token mancante è previsto. Configuralo via USB dopo l’installazione.

### 2 · Installa sul dispositivo

**Verifica scheda e porta e salva una copia privata dei 16 MB di flash fuori dal progetto.** La [tabella delle partizioni](firmware/ink.csv) è specifica di Muse Ink. Per la prima installazione, con il dispositivo accessibile da Linux, sostituisci `/dev/ttyUSB0` con la tua porta.

```bash
(
  cd "${INK_BUILD:-$HOME/.cache/muse-ink}/v2/sdk/esp32"
  idf.py -B build-ink -p /dev/ttyUSB0 flash
)
```

In alternativa usa `esptool` con gli indirizzi in `build-ink/flash_args`. Per aggiornamenti con lo stesso layout puoi scrivere solo l’app nello slot attivo. **Preserva la partizione `ink_data`**, che contiene l’identità cloud del Paper.

### 3 · Configura USB e Muse

Consulta i [termini SDK](https://gadgets.muse.ai/sdk-terms) e genera un [token personale](https://gadgets.muse.ai/settings/sdk-tokens). Dalla radice del progetto, usa la porta del tuo dispositivo al posto di `COM3`. Attendi il riavvio tra i due comandi di configurazione.

```bash
python -m pip install pyserial
python firmware/setup_usb.py COM3 muse
python firmware/setup_usb.py COM3 wifi
```

[Lo script](firmware/setup_usb.py) richiede i dati nel terminale. Tieni token e password fuori dal repository. Puoi configurare il Wi-Fi anche via Web Serial dalla scrivania in Chrome o Edge su computer. Il Paper attende la sincronizzazione SNTP prima della prima richiesta HTTPS.

Nell’app Muse abilita **Settings → Devices → Developer mode → Allow community devices**. Scegli **Add Device**, seleziona `MuseGadget-Ink-XXXXXX` e premi brevemente il centro della rotellina quando richiesto. Segui la procedura di rete proposta dal telefono. La pressione lunga è riservata alla gestione dell’abbinamento.

## Per chi sviluppa

<details>
<summary><strong>Comandi del gadget e formato delle pagine</strong></summary>

| Comando | Esempio o risultato |
| --- | --- |
| `display.timer` | `{"minutes":25}` avvia il conto alla rovescia. |
| `display.note` | `{"text":"Chiama Luca"}` mostra una nota. |
| `display.checklist` | `{"items":"Caffè;Chiavi;Telefono"}` crea una lista. |
| `paper.show` | Riceve `page` come stringa JSON e accoda la sincronizzazione. |
| `paper.read` | Legge pagina, spunte o risposta, tempo residuo, stato di sincronizzazione, temperatura e umidità. Richiamalo per vedere le modifiche successive. |

Esempio del contenuto di `page` prima della serializzazione.

```json
{"mode":"ask","title":"Cosa preparo?","items":["Briefing","Checklist","Timer"]}
```

- `title` accetta da 1 a 36 caratteri. `mood` può essere `calm`, `sleep`, `busy` o `happy`.
- `home` e `note` accettano `text` fino a 240 caratteri. Per la stanza scegli testi brevi.
- `list` e `ask` usano `items` con 1–5 voci da massimo 36 caratteri. Nella pagina restituita, `done` usa un bit per voce a partire dal meno significativo. `answer` vale 0 in attesa, poi parte da 1.
- `focus` accetta `minutes` da 1 a 120.

[Guida del dispositivo](firmware/guide.md) · [Registrazione dei comandi](firmware/ink_register.inc) · [Validazione delle pagine](firmware/ink_commands.hpp)

</details>

<details>
<summary><strong>Se Muse cerca un connettore o la risposta tarda ad arrivare</strong></summary>

Verifica che **MUSE** sia **ON**. Se Muse cerca un connettore, prova a scrivere in chat questo messaggio.

> Usa il mio gadget abbinato Muse Ink M5Paper. Leggi la guida con device.guide e avvia un timer di 25 minuti con display.timer. Se i comandi del gadget non sono disponibili, segui la guida https://github.com/yellowelise/muse-ink/blob/main/skills/gadget-muse-ink/SKILL.md

Il Paper aggiunge al messaggio istruzioni per ricevere la risposta sul display e usa `POST /chat/stream` nella sessione SDK. Se l’invio risulta incerto o dopo 90 secondi manca ancora una nuova pagina, controlla la chat prima di riprovare. Il firmware non reinvia automaticamente i messaggi e non legge la cronologia.

Per le chat con accesso ai file della VM abbinata, il Paper controlla ogni 7 secondi circa `~/MuseInk/<ID>/page.json`. L’ID è il suffisso di sei caratteri del nome Bluetooth. Invia una pagina alla volta, entro 3072 byte, con campo `id` contenente l’ora Unix in secondi come stringa di 10 cifre. Il Paper ignora gli ID già elaborati, le richieste vecchie di almeno cinque minuti e quelle anticipate di oltre 30 secondi. Attendi lo stesso ID e lo stato `displayed` in `status.json`. La ricevuta omette appunti e credenziali. [Esempio per la VM](skills/gadget-muse-ink/SKILL.md)

</details>

<details>
<summary><strong>Server multiutente, Docker e Coolify</strong></summary>

Usa Node.js 24 con SQLite integrato. Non ci sono dipendenze npm. Dalla radice del progetto esegui i test e avvia il server.

```bash
node --test tests/server.test.mjs
node server.mjs
```

In Coolify usa il [Dockerfile](Dockerfile), una replica, porta `3000`, HTTPS e un volume persistente su `/data`. Il controllo di salute è `GET /health`. Per cambiare dominio aggiorna URL ed etichetta in [ink.cpp](firmware/ink.cpp) e ricompila il firmware. In locale puoi impostare `PORT` e `INK_DB` per scegliere porta e file SQLite.

</details>

### Dati e limiti della build

Il backend riceve le pagine sincronizzate, incluse le risposte di Muse. Le bozze restano sul dispositivo. Database e memoria NVS sono in chiaro. Proteggi scheda, backup e volume del server.

Il primo accesso associa il MAC Wi-Fi normalizzato a una chiave casuale da 256 bit. Il server conserva l’hash della chiave. La prima registrazione si basa sulla fiducia, senza attestazione hardware. Il browser usa un cookie `Secure` e `HttpOnly` valido 30 giorni. In caso di conflitto prevale la revisione già accettata dal server. Il Paper conserva l’ultima pagina sincronizzata. Un riavvio può perdere modifiche offline ancora in RAM.

La build usa la firma di sviluppo dell’SDK, senza attivare Secure Boot o scrivere eFuse. Prima della distribuzione a terzi servono chiavi di produzione e procedure per recuperare l’identità del dispositivo o trasferirne la proprietà.

---

[English](README.en.md) · [Scrivania](https://museink.pubblica.app) · [Firmware](firmware/) · [Test](tests/)
