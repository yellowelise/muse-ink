---
name: gadget-muse-ink
description: Mostra note, checklist, domande e timer sul display fisico Muse Ink M5Paper tramite il gadget abbinato o il file page.json nella home della VM Muse.
---

# Muse Ink per M5Paper

Per una richiesta come «Avvia un timer di concentrazione sul Paper» usa il dispositivo abbinato. Il Paper è un display e-ink con refresh al minuto. L'operazione sostituisce la pagina visibile e la sincronizza anche con la scrivania web Muse Ink. Un timer è visivo, senza suoneria.

## Tramite il gadget

Se la chat dispone dei comandi dei dispositivi, individua il gadget Muse Ink M5Paper (nome Bluetooth MuseGadget-Ink- seguito da sei caratteri). Leggi la sua guida con `device.guide`. I nomi seguenti sono comandi del gadget esposti tramite Muse Link. Invia un solo comando per operazione.

- Timer di 25 minuti → `display.timer` con `{"minutes":25}`. Accetta 1–120 minuti e titolo facoltativo.
- Nota → `display.note` con `{"text":"Chiama Luca"}`. Fino a 240 caratteri.
- Checklist → `display.checklist` con `{"items":"Caffè;Chiavi;Telefono"}`. Da 1 a 5 voci.
- Domanda → `paper.show` con parametro `page` contenente la serializzazione JSON di `{"mode":"ask","title":"Cosa preparo?","items":["Tè","Caffè"]}`.
- Lettura → `paper.read` senza parametri. Leggi `page`, `remaining_minutes`, `checked`, `selected` quando presenti. Se arriva una conferma evita di inviare la stessa pagina una seconda volta.

## Tramite i file della VM

Se la chat non espone i comandi del gadget, puoi usare la home della VM Muse. Il Paper crea e gestisce `~/MuseInk/<ID>/status.json`. ID è il suffisso di sei caratteri maiuscoli. Verifica che il file esista nella home e che l'ID corrisponda al Paper desiderato. Se ci sono più dispositivi senza un'indicazione chiara, chiedi quale usare. Non servono password, token o endpoint HTTP.

Scrivi solo `page.json` accanto a `status.json`, con un nuovo campo `id` contenente l'ora Unix corrente in secondi come stringa di 10 cifre. Il Paper controlla il file ogni 7 secondi circa e rifiuta richieste vecchie di 5 minuti o già elaborate. Una pagina per volta. Per il timer usa questo esempio Python nella VM, adattando la durata alla richiesta.

```python
import json, time
from pathlib import Path

folders = list((Path.home() / "MuseInk").glob("??????/status.json"))
if len(folders) != 1:
    raise RuntimeError("Verificare il dispositivo Muse Ink da usare")
status = folders[0]
request_id = str(int(time.time()))
page = dict(id=request_id, mode="focus", title="Concentrazione", minutes=25)
tmp = status.with_name("page.tmp")
tmp.write_text(json.dumps(page), encoding="utf-8")
tmp.replace(status.with_name("page.json"))
for _ in range(25):
    time.sleep(2)
    result = json.loads(status.read_text(encoding="utf-8"))
    if result.get("id") == request_id and result.get("state") in ("displayed", "invalid", "superseded"):
        print(result["state"])
        break
else:
    print("In attesa di conferma dal Paper")
```

Per una nota usa `mode="note"` con `title` e `text`. Per `mode="list"` o `mode="ask"` usa `title` e `items` come lista di stringhe. Titoli e voci ammettono al massimo 36 caratteri. Usa `mode="home"` per il companion.

Riferisci che il Paper ha mostrato la pagina solo dopo `displayed` con lo stesso ID. `accepted` indica che la richiesta è in coda, `invalid` un formato non valido, `superseded` una richiesta sostituita. Se mancano sia i comandi sia l'accesso alla home della VM, segnala il limite e proponi la [scrivania web](https://museink.pubblica.app).

[Sorgenti e manuale](https://github.com/yellowelise/muse-ink)
