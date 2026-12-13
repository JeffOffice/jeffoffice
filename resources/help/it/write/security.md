# Sicurezza: a cosa può collegarsi un file

<!-- keywords: centro protezione, sicurezza, macro, file collegati, collegamenti, immagini collegate, contenuti multimediali collegati, internet, scaricato, sola lettura, protetto, collegamenti esterni, programmi, sicuro -->

Un file può puntare ad altre cose: file, pagine web, filmati, perfino programmi. La pagina **Sicurezza** è dove decidi che cosa fa JeffWrite in questi casi. Fai clic su **File > Opzioni**, quindi sulla scheda **Sicurezza**. Fai clic su **OK** per confermare le modifiche, oppure su **Annulla** per scartarle.

Queste scelte valgono per tutte le app di JeffOffice: se ne cambi una in un'app, cambia in tutte. Una riga relativa a una funzione che l'app non possiede riporta **Non applicabile** ed è in grigio.

## Macro

Le macro sono piccoli programmi contenuti in un file. JeffWrite le conserva nel file, quindi restano presenti quando salvi, e **non le esegue mai**. Non esiste alcuna impostazione che le esegua.

## File collegati e collegamenti a cartelle di lavoro

Questa voce non si applica in JeffWrite: non ha file collegati da aggiornare. La riga è in grigio.

## Filmati e suoni collegati

Questa voce non si applica in JeffWrite: non ha filmati o suoni collegati da riprodurre. La riga è in grigio.

## File da Internet o da altri computer

Un file che hai scaricato, oppure che si trova su un altro computer della tua rete, potrebbe non essere sicuro. Questa scelta stabilisce come JeffWrite lo apre.

- **Apri prima in sola lettura** è la scelta abituale. Il file si apre per poterlo leggere, ma non può essere modificato. Una barra sotto il file lo segnala. Fai clic su **Abilita modifica** nella barra per modificare solo quel file (fino alla chiusura del programma). Quando lo salvi sul posto, il contrassegno di download viene rimosso dal file. Oppure usa **Salva con nome** per creare una copia, oppure cambia questa impostazione con la scelta successiva. Un file di testo semplice (un file **.txt** che contiene solo testo) fa eccezione: si apre pronto per la modifica, perché nulla al suo interno può collegarsi all'esterno del file. Un documento che ha solo questo nome viene comunque aperto in lettura.
- **Apri normalmente** apre ogni file allo stesso modo.

Un file aperto con **Apri come copia**, **Apri e ripara** o **Apri in sola lettura** dalla schermata **File** si apre in quel modo, qualunque cosa sia impostato qui.

## Collegamenti che avviano un programma

Un collegamento che avvierebbe un programma o uno script (un file con estensione .exe, .bat, .sh e simili) viene **sempre rifiutato**. JeffWrite te lo segnala e nulla viene eseguito. Un collegamento a un file su un altro computer non viene mai seguito senza prima chiederti conferma. Nessuna impostazione cambia questo comportamento.

## Vedi anche

- [Modificare le impostazioni di JeffWrite](options)
- [Collegamenti](links)
