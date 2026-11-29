# Sicurezza: a cosa può accedere un file

<!-- keywords: centro protezione, sicurezza, macro, file collegati, collegamenti, immagini collegate, contenuti multimediali collegati, internet, scaricato, sola lettura, protetto, collegamenti esterni, programmi, sicuro, approvazioni, fidarsi -->

Un file può puntare ad altre cose: altri file, pagine web, filmati, perfino programmi. La pagina **Sicurezza** è dove decidi come JeffCrunch si comporta in questi casi. Fai clic su **File > Opzioni**, quindi sulla scheda **Sicurezza**. Fai clic su **OK** per mantenere le modifiche, oppure su **Annulla** per scartarle.

Queste scelte valgono per tutte le app di JeffOffice: se ne cambi una in un'app, cambia in tutte. Una riga relativa a una funzione che un'app non possiede riporta **Non si applica** ed è in grigio.

## Macro

Le macro sono piccoli programmi conservati all'interno di un file. JeffCrunch le mantiene nel file, quindi restano presenti quando salvi, e **non le esegue mai**. Non esiste alcuna impostazione che le esegua.

## File collegati e collegamenti a cartelle di lavoro

Riguarda gli altri file che una cartella di lavoro legge, come le cartelle di lavoro da cui prende dei numeri, detti **collegamenti**, i file letti dalle sue query e i file da cui sono create le sue tabelle pivot. La scelta determina cosa fa JeffCrunch quando apri una cartella di lavoro che ne legge alcuni, e quando usi **Aggiorna** o **Aggiorna tutto** sulle sue query e sulle tabelle pivot.

- **Chiedi prima** è la scelta abituale. Prima che JeffCrunch legga uno di questi file, mostra il percorso completo del file e chiede conferma. Fai clic su **Leggi il file** solo se ti fidi della provenienza della cartella di lavoro. **Non leggere**, il pulsante predefinito, non legge nulla e lascia la cartella di lavoro com'era. Questa scelta chiede ogni volta che apri una cartella di lavoro, e poi una volta per ciascun file. Dopo aver fatto clic su **Leggi il file** per un file, JeffCrunch non chiede più di quello stesso file in quella finestra, finché non chiudi la finestra.
- **Aggiornali** legge un file senza chiedere solo se hai già confermato che quella stessa cartella di lavoro legga quello stesso file. Per ogni altro file, compreso un file citato in una cartella di lavoro che qualcuno ti ha appena inviato, chiede comunque prima, nello stesso modo.
- **Non aggiornarli mai** non legge nulla all'apertura di una cartella di lavoro e non mostra alcuna domanda. I numeri memorizzati nel file restano così come sono. Quando fai clic tu stesso su **Aggiorna**, si tratta di una richiesta esplicita, quindi in quel caso JeffCrunch mostra la domanda. Dopo aver fatto clic su **Leggi il file**, non chiede più di quello stesso file in quella finestra.

## Cosa viene ricordato

Quando fai clic su **Leggi il file** o **Leggi i file**, JeffCrunch ricorda quella coppia: questa cartella di lavoro e quel file, ciascuno con il proprio percorso completo. Viene ricordata solo la coppia. Se la cartella di lavoro viene spostata o rinominata, modificata per leggere un altro file, oppure il file viene sostituito con un collegamento a un altro file, JeffCrunch chiede di nuovo. Una cartella di lavoro che non hai mai salvato non ha un percorso, quindi nulla che la riguarda viene ricordato dopo che l'hai chiusa. JeffCrunch legge esattamente il file mostrato nella finestra: se, mentre la finestra è aperta, quel file viene sostituito con un collegamento o con un altro percorso, non legge nulla e ti avvisa che il file è cambiato.

Le coppie sono conservate solo nelle impostazioni personali su questo computer, mai in una cartella di lavoro: quindi una cartella di lavoro non può aggiungerne, e chi riceve una cartella di lavoro da te non ottiene le tue. Le impostazioni conservano una forma offuscata di ogni percorso, non il percorso stesso. Vengono conservate fino a 2.000 coppie; quando ce ne sono di più, viene dimenticata per prima la coppia usata da più tempo.

**Opzioni > Sicurezza** mostra quante coppie sono ricordate (**Approvazioni memorizzate**). Fai clic su **Dimentica tutto** per dimenticarle tutte in una volta. Nessuna cartella di lavoro viene modificata, e ciascuna chiederà di nuovo la volta successiva.

Una cartella di lavoro che nel proprio **Messaggio di avvio** (**Dati > Modifica collegamenti**) indica "mai" viene sempre lasciata inalterata. Una cartella di lavoro di un altro computer non viene mai letta all'apertura di un file, qualunque sia la tua scelta. Puoi comunque usare in qualsiasi momento **Aggiorna valori** in **Modifica collegamenti**.

## Filmati e suoni collegati

Questo non si applica in JeffCrunch: il programma non ha filmati o suoni collegati da riprodurre. La riga è in grigio.

## File da internet o da altri computer

Un file scaricato, oppure presente su un altro computer della rete, potrebbe non essere sicuro. Questa scelta stabilisce come JeffCrunch lo apre.

- **Apri prima in sola lettura** è la scelta abituale. Il file si apre per poterlo leggere, ma non puoi modificarlo. Una barra sotto il file lo indica. Fai clic su **Abilita modifica** sulla barra per modificare quel solo file (fino alla chiusura del programma). Quando poi lo salvi sul posto, il contrassegno di download viene rimosso dal file. In alternativa, usa **Salva con nome** per creare una copia, oppure passa all'altra scelta di questa impostazione.
- **Apri normalmente** apre ogni file allo stesso modo.

Un file aperto con **Apri come copia**, **Apri e ripara** o **Apri in sola lettura** dalla schermata **File** si apre in quel modo, qualunque sia la scelta impostata qui.

## Collegamenti che avviano un programma

Un collegamento che avvierebbe un programma o uno script (un file con estensione .exe, .bat, .sh e simili) viene **sempre rifiutato**. JeffCrunch te lo segnala e non esegue nulla. Un collegamento a un file su un altro computer non viene mai seguito senza prima chiedere la tua conferma. Nessuna impostazione modifica questo comportamento.

## Vedi anche

- [Modificare le impostazioni di JeffCrunch](options)
- [Note e collegamenti](notes-links)
