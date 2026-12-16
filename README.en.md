<p align="center">
  <img src="docs/images/muse-ink.png" width="100%" alt="Muse Ink · M5Paper × Meta Muse · ESP32 + M5GFX + e-ink">
</p>

<p align="center">
  <a href="README.md">Italiano</a> · <strong>English</strong> &nbsp; / &nbsp;
  <a href="https://museink.pubblica.app">Open the dashboard ↗</a> ·
  <a href="#installation">Installation</a> ·
  <a href="#developer-guide">API and server</a>
</p>

# Muse Ink · Meta Muse on your desk

**Start a conversation with Meta Muse on your M5Paper and reply right on the e-ink screen.** Ask for two ways to spend a break, pick a walk in the sun, then ask Muse what to take with you. Check things off on the Paper and pick up the same list in your browser.

This repository includes the [ESP32 firmware](firmware/ink.cpp), [web dashboard](public/) and [multi-user server](server.mjs). Between pages, Ink the [pixel art cat](public/room.svg) keeps you company.

## A tour of the Paper

| 01 · Ink’s room | 02 · Six actions |
| :--- | :--- |
| [![Tap the cat to open the menu](docs/images/home.png)](docs/images/home.png) | [![Pick a prompt, start a note or set a timer](docs/images/menu.png)](docs/images/menu.png) |

| 03 · Write to Muse | 04 · Pick a reply |
| :--- | :--- |
| [![Review your message before sending](docs/images/keyboard.png)](docs/images/keyboard.png) | [![Choose a walk in the sun and send your answer](docs/images/choice.png)](docs/images/choice.png) |

| 05 · A morning bike ride | 06 · Time to write |
| :--- | :--- |
| [![The first two items are already checked off](docs/images/checklist.png)](docs/images/checklist.png) | [![17 minutes left in this session](docs/images/timer.png)](docs/images/timer.png) |

<sub>These 960 × 540 screens were rendered on a computer using the firmware’s M5GFX drawing code and sample data. Open any image at full size. The interface is in Italian, so this guide uses the labels you’ll see on screen.</sub>

### Your first conversation

1. Tap **Chiedi a Muse → Due idee per una pausa** to ask for two break ideas. Edit the prompt or choose **Scrivi** to start from scratch.
2. Tap **Invia a Muse** to send. The Paper confirms delivery when it receives a message ID, then waits for a new page.
3. Pick an option on the screen. **Invia scelta** opens an editable reply. Tap **Invia a Muse** again to send it.

Checking off an item or selecting an answer updates the synced page. Only **Invia a Muse** sends a chat message. For a checklist, choose **Organizza la giornata**, check off completed tasks, then use **Prossimo passo** to ask Muse what to do next.

<details>
<summary><strong>Keyboard, side wheel and features you can use without Muse</strong></summary>

- The keyboard takes 108 characters. **123 +** opens numbers and accents. **Maiusc** toggles caps. Immediately after **Svuota** clears the field, **Ripristina** restores it. Free-form messages and note drafts stay in RAM until you send, save or restart. Suggested prompts use a separate field.
- **Nuova nota** and **Timer rapido** replace the current page even without Muse. Once the clock has synced, you can start a silent countdown for 5, 15, 25 or 45 minutes. The screen updates at the turn of each minute.
- Move the wheel in either direction to open the room or the menu. Both directions take you back from the menu or keyboard. After five idle minutes, the room takes over from notes, questions and lists. Tap **Pagina** to return.
- **MUSE** and **CLOUD** report independent connections. **Aggiorna** requests a dashboard sync. The Paper normally syncs every 15 seconds.

</details>

## The web dashboard

[![Web editor showing the same cycling checklist with two items checked off and the page archive](docs/images/desk.png)](https://museink.pubblica.app)

Send a note, checklist, question, timer or companion page from your browser. **Sul Paper** means the device has displayed the current revision. **Archivio** keeps the last 40 revisions per device. Pick one to reopen it in the editor.

<details>
<summary><strong>Connect your browser to the Paper</strong> · View the pairing screen</summary>

1. Tap **Chiedi a Muse → Collega** on the Paper and wait for the server to confirm.
2. Open [museink.pubblica.app](https://museink.pubblica.app) and enter the MAC address and eight-digit single-use code within three minutes.
3. Pairing again replaces the previous browser session. You can use the dashboard before pairing with Meta Muse.

![Browser pairing screen with empty MAC address and code fields](docs/images/pairing.png)

Both web screenshots were captured in Chromium with sample data.

</details>

## Installation

> [!IMPORTANT]
> Use the **original M5Paper** with a classic ESP32 rev. 3 or later, 16 MB flash, PSRAM, IT8951, GT911 and SHT30. PaperS3 is unsupported. This development build keeps 2.4 GHz Wi-Fi active. USB power is recommended. The microSD card is optional. The interface is in Italian and the clock uses Rome time.

### 1 · Build and test

On Linux or WSL, set up ESP-IDF **v6.0.3** for `esp32`, Python 3, Ninja, curl, a host C/C++ compiler for tests and `rsvg-convert` (`librsvg2-bin` on Debian). Activate the ESP-IDF environment with its `export.sh`.

```bash
git clone https://github.com/yellowelise/muse-ink.git
cd muse-ink
bash firmware/build.sh
bash tests/commands.sh
```

[The build script](firmware/build.sh) downloads pinned revisions of the [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk/tree/8e5cc117f2132e8d81041e47249c882fbface90d/esp32) and [M5GFX](https://github.com/m5stack/M5GFX/tree/504242a08f9f0518455596316cd83e92c66aeb10) into `~/.cache/muse-ink/v2`. For a clean build, set `INK_BUILD` to an absolute path pointing to an empty directory. The missing-token build warning is expected. You’ll configure the token over USB after installation.

### 2 · Flash your device

**Check your board and serial port and keep a private backup of the entire 16 MB flash outside the project.** The [partition table](firmware/ink.csv) is specific to Muse Ink. For a first installation with the device accessible from Linux, replace `/dev/ttyUSB0` with your port.

```bash
(
  cd "${INK_BUILD:-$HOME/.cache/muse-ink}/v2/sdk/esp32"
  idf.py -B build-ink -p /dev/ttyUSB0 flash
)
```

You can also use `esptool` with the addresses in `build-ink/flash_args`. For updates with the same partition layout, you can write just the app to the active slot. **Preserve the `ink_data` partition.** It holds the Paper’s cloud identity.

### 3 · Set up USB and Muse

Review the [SDK terms](https://gadgets.muse.ai/sdk-terms) and generate a [personal SDK token](https://gadgets.muse.ai/settings/sdk-tokens). Run these commands from the repository root, replacing `COM3` with your port. Wait for the device to restart between setup commands.

```bash
python -m pip install pyserial
python firmware/setup_usb.py COM3 muse
python firmware/setup_usb.py COM3 wifi
```

[The setup script](firmware/setup_usb.py) prompts for credentials in the terminal. Keep tokens and passwords out of the repository. You can also configure Wi-Fi over Web Serial from the dashboard in desktop Chrome or Edge. The Paper waits for SNTP clock sync before its first HTTPS request.

In the Muse app, enable **Settings → Devices → Developer mode → Allow community devices**. Choose **Add Device**, select `MuseGadget-Ink-XXXXXX` and briefly press the center of the wheel when prompted. Follow the network setup on your phone. The SDK reserves a long press for pairing management.

## Developer guide

<details>
<summary><strong>Gadget commands and page format</strong></summary>

| Command | Example or result |
| --- | --- |
| `display.timer` | `{"minutes":25}` starts a countdown. |
| `display.note` | `{"text":"Call Luca"}` displays a note. |
| `display.checklist` | `{"items":"Coffee;Keys;Phone"}` creates a checklist. |
| `paper.show` | Takes `page` as a JSON string and queues the page for sync. |
| `paper.read` | Reads the current page, checked items or selected answer, time remaining, sync status, temperature and humidity. Call again to see later changes. |

Sample `page` content before serialization.

```json
{"mode":"ask","title":"What should I prepare?","items":["Briefing","Checklist","Timer"]}
```

- `title` takes 1–36 characters. Optional `mood` values are `calm`, `sleep`, `busy` and `happy`.
- `home` and `note` accept up to 240 characters in `text`. Keep room messages short.
- `list` and `ask` take 1–5 entries in `items`, each up to 36 characters. In a returned page, `done` uses one bit per item starting at the least significant bit. `answer` is 0 until the user picks a one-based option.
- `focus` accepts `minutes` from 1 to 120.

[Device guide](firmware/guide.md) · [Command registration](firmware/ink_register.inc) · [Page validation](firmware/ink_commands.hpp)

</details>

<details>
<summary><strong>If Muse asks for a connector or a reply is taking a while</strong></summary>

Check that **MUSE** is **ON**. If Muse looks for a connector, try sending this in chat.

> Use my paired Muse Ink M5Paper gadget. Read its guide with device.guide and start a 25-minute timer with display.timer. If gadget commands are unavailable, follow https://github.com/yellowelise/muse-ink/blob/main/skills/gadget-muse-ink/SKILL.md

The Paper appends instructions for displaying a reply in Italian and sends the message via `POST /chat/stream` in the SDK session. If delivery is uncertain or no new page appears after 90 seconds, check your Muse chat before trying again. The firmware does not automatically retry messages or read chat history.

For chats with file access to the paired VM, the Paper checks `~/MuseInk/<ID>/page.json` about every 7 seconds. The ID is the six-character suffix of the device’s Bluetooth name. Write one page at a time, up to 3072 bytes. Include `id` as a 10-digit string containing the current Unix time in seconds. The Paper ignores previously processed IDs, requests at least five minutes old and timestamps over 30 seconds in the future. Wait for a matching ID and `displayed` in `status.json`. This receipt omits note contents and credentials. [VM example](skills/gadget-muse-ink/SKILL.md)

</details>

<details>
<summary><strong>Multi-user server, Docker and Coolify</strong></summary>

Use Node.js 24 with built-in SQLite. There are no npm dependencies. Run the tests and start the server from the repository root.

```bash
node --test tests/server.test.mjs
node server.mjs
```

In Coolify, select the [Dockerfile](Dockerfile), one replica, port `3000`, HTTPS and a persistent volume mounted at `/data`. The health check is `GET /health`. To use another domain, change the URL and display label in [ink.cpp](firmware/ink.cpp) and rebuild the firmware. Locally, set `PORT` and `INK_DB` to override the port and SQLite file.

</details>

### Data and development limits

The server receives synced pages, including replies from Muse. Drafts stay on the device. Both the database and device NVS store data unencrypted. Protect the device, backups and server volume.

First contact associates the normalized Wi-Fi MAC address with a random 256-bit key. The server stores its hash. First registration relies on trust without hardware attestation. The browser uses a 30-day `Secure`, `HttpOnly` cookie. When edits conflict, the revision already accepted by the server wins. The device caches the last synced page. Restarting can discard offline changes still in RAM.

The firmware uses the SDK’s development signature and leaves Secure Boot and eFuses unchanged. Distribution to others requires production keys and procedures for identity recovery and ownership transfer.

---

[Italiano](README.md) · [Dashboard](https://museink.pubblica.app) · [Firmware](firmware/) · [Tests](tests/)
