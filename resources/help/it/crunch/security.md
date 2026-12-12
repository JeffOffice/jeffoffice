# Sicurezza: a cosa può collegarsi un file

<!-- keywords: centro protezione, sicurezza, macro, file collegati, collegamenti, immagini collegate, contenuti multimediali collegati, internet, scaricato, sola lettura, protetto, collegamenti esterni, programmi, sicuro -->

Un file può puntare ad altre cose: altri file, pagine web, video, persino programmi. La pagina **Sicurezza** è dove decidi cosa fa JeffCrunch in questi casi. Fai clic su **File > Opzioni**, quindi sulla scheda **Sicurezza**. Fai clic su **OK** per confermare le modifiche, oppure su **Annulla** per scartarle.

Queste scelte valgono per tutte le app di JeffOffice: se ne cambi una in un'app, cambia in tutte. Una riga relativa a una funzione che l'app non possiede riporta **Non applicabile** ed è disattivata.

## Macro

Le macro sono piccoli programmi contenuti in un file. JeffCrunch le conserva nel file, quindi restano anche dopo il salvataggio, e **non le esegue mai**. Non esiste alcuna impostazione che le esegua.

## File collegati e collegamenti a cartelle di lavoro

Riguarda gli altri file che una cartella di lavoro legge, come le cartelle di lavoro da cui prende i numeri, detti **collegamenti**, i file letti dalle sue query e i file da cui sono create le sue tabelle pivot. La scelta determina cosa fa JeffCrunch quando apre una cartella di lavoro che ne legge alcuni, e quando usi **Aggiorna** o **Aggiorna tutto** sulle sue query e sulle sue tabelle pivot.

- **Chiedi prima** è la scelta abituale. Prima che JeffCrunch legga uno di questi file, mostra il percorso completo del file e chiede conferma. Fai clic su **Leggi file** solo se ti fidi della provenienza della cartella di lavoro. **Non leggere**, il pulsante predefinito, non legge nulla e lascia la cartella di lavoro com'era. Questa scelta chiede ogni volta che apri una cartella di lavoro, e poi una volta per ogni file. Dopo che hai fatto clic su **Leggi file** per un file, JeffCrunch non chiede più di quello stesso file in quella finestra, finché non chiudi la finestra.
- **Aggiorna i valori** legge un file senza chiedere solo se hai già acconsentito alla lettura di quello stesso file da parte di quella stessa cartella di lavoro. Per ogni altro file, compreso un file indicato in una cartella di lavoro che ti è appena stata inviata, chiede comunque prima, nello stesso modo.
- **Non aggiornare mai** non legge nulla quando si apre una cartella di lavoro e non mostra alcuna domanda. I numeri memorizzati nel file restano come sono. Quando fai clic su **Aggiorna** tu stesso, è una richiesta esplicita, quindi JeffCrunch mostra in quel momento la domanda. Dopo che hai fatto clic su **Leggi file**, non chiede più di quello stesso file in quella finestra.

## Cosa viene ricordato

Quando fai clic su **Leggi file** o **Leggi i file**, JeffCrunch ricorda quella coppia: questa cartella di lavoro e quel file, ciascuno con il percorso completo. Viene ricordata solo la coppia. Se la cartella di lavoro viene spostata o rinominata, modificata in modo da leggere un altro file, oppure il file viene sostituito con un collegamento a un altro file, JeffCrunch chiede di nuovo. Una cartella di lavoro che non hai mai salvato non ha un percorso, quindi nulla che la riguarda viene ricordato dopo che la chiudi. JeffCrunch legge esattamente il file mostrato nella casella: se quel file viene sostituito con un collegamento o con un altro percorso mentre la casella è aperta, non legge nulla e ti segnala che il file è cambiato.

Le coppie sono conservate solo nelle impostazioni personali su questo computer, mai in una cartella di lavoro, quindi una cartella di lavoro non può aggiungerne alcuna, e chi riceve una cartella di lavoro da te non ne riceve nessuna. Le impostazioni conservano una forma cifrata di ciascun percorso, non il percorso stesso. Vengono conservate fino a 2.000 coppie; quando sono di più, viene dimenticata per prima la coppia usata da più tempo.

**Opzioni > Sicurezza** mostra quante coppie sono ricordate (**Approvazioni memorizzate**). Fai clic su **Dimentica tutto** per dimenticarle tutte in una volta. Nessuna cartella di lavoro viene modificata, e ogni cartella chiederà di nuovo la volta successiva.

Una cartella di lavoro che indica "mai" nel proprio **Richiesta all'avvio** (**Dati > Modifica collegamenti**) viene sempre lasciata in pace. Una cartella di lavoro che si trova su un altro computer non viene mai letta all'apertura di un file, qualunque sia la scelta. Puoi comunque usare **Aggiorna valori** in **Modifica collegamenti** in qualsiasi momento. Anche una cartella di lavoro aperta da una copia salvata da JeffCrunch dopo un arresto anomalo viene trattata allo stesso modo: non chiede per nessun file e non ne legge alcuno all'apertura.

## Contenuti multimediali collegati

Questo non si applica in JeffCrunch: il programma non ha video o suoni collegati da riprodurre. La riga è disattivata.

## File da internet o da altri computer

Un file che hai scaricato, o che si trova su un altro computer della tua rete, potrebbe non essere sicuro. Questa scelta stabilisce come JeffCrunch lo apre.

- **Apri prima in sola lettura** è la scelta abituale. Il file si apre per poterlo leggere, ma non puoi modificarlo. Una barra sotto il file lo segnala. Fai clic su **Abilita modifica** nella barra per modificare solo quel file (fino alla chiusura del programma). Quando lo salvi sullo stesso percorso, il contrassegno di download viene rimosso dal file. Oppure usa **Salva con nome** per creare una copia, o cambia questa impostazione con la scelta successiva.
- **Apri normalmente** apre ogni file allo stesso modo.

Un file aperto con **Apri come copia**, **Apri e ripara** oppure **Apri in sola lettura** dalla schermata **File** si apre in quel modo, indipendentemente da questa impostazione.

## Collegamenti che avviano un programma

Un collegamento che avvierebbe un programma o uno script (un file con estensione .exe, .bat, .sh e simili) viene **sempre rifiutato**. JeffCrunch te lo segnala e non esegue nulla. Un collegamento a un file su un altro computer non viene mai seguito senza prima chiederti conferma. Nessuna impostazione modifica questo comportamento.

## Vedi anche

- [Modificare le impostazioni di JeffCrunch](options)
- [Note e collegamenti](notes-links)
