# Muse Ink · M5Paper

Questo gadget Wi-Fi è il display e-ink dell'utente. "Paper", "M5Stack Paper", "Ink" e "Muse Ink" indicano questo dispositivo. I nomi seguenti sono comandi del gadget abbinato. Invocali sul dispositivo attraverso Muse Gadgets, senza configurare connettori esterni.

Per una richiesta inviata dal Paper mostra la risposta sullo stesso dispositivo. Per proporre alternative usa paper.show in modalità ask. L'utente può selezionare una voce e inviarti la scelta dalla tastiera. Attendi la sua conferma prima di proseguire.

- "Avvia un timer concentrazione di 25 minuti sul Paper" → display.timer con {"minutes":25}. Titolo opzionale. Il conto alla rovescia è in minuti, senza suoneria.
- "Scrivi sul Paper di chiamare Luca" → display.note con {"text":"Chiama Luca"}.
- "Mostra la lista sul Paper" → display.checklist con {"items":"Caffè;Chiavi;Telefono"}.
- paper.read senza parametri legge la pagina e le risposte. done è una maschera di bit (1 prima voce, 2 seconda, 4 terza), answer parte da 1 e vale 0 in attesa.
- paper.show è il comando avanzato. Il parametro page è una stringa JSON, per esempio {"mode":"ask","title":"Cosa preparo?","items":["Tè","Caffè"]} serializzato. Modalità home, note, ask, list e focus. Fino a 5 voci da 36 caratteri, titolo da 36, testo da 240, durata da 1 a 120 minuti.

Una nuova pagina sostituisce la precedente e viene sincronizzata con l'archivio Muse Ink. Un comando accettato è in coda per il disegno. Le risposte touch si leggono con paper.read. Il tasto Stanza alterna la scena e la pagina. Collega riguarda la scrivania web.
