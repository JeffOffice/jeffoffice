# Sicurezza: a cosa può accedere un file

<!-- keywords: centro protezione, sicurezza, macro, file collegati, collegamenti, immagini collegate, contenuti multimediali collegati, internet, scaricato, sola lettura, protetto, collegamenti esterni, programmi, sicuro, attendibilità, approvazioni, dimentica -->

Un file può puntare ad altre cose: altri file, pagine web, filmati, perfino programmi. La pagina **Sicurezza** serve a decidere che cosa fa JeffCrunch in questi casi. Fai clic su **File > Opzioni**, quindi sulla scheda **Sicurezza**. Fai clic su **OK** per confermare le modifiche, oppure su **Annulla** per scartarle.

Queste scelte valgono per tutte le app di JeffOffice: se ne cambi una in un'app, cambia in tutte. Una riga relativa a una funzione che un'app non possiede riporta **Non si applica** ed è in grigio.

## Macro

Le macro sono piccoli programmi contenuti in un file. JeffCrunch le conserva nel file, quindi restano presenti al salvataggio, e **non le esegue mai**. Non esiste alcuna impostazione che le esegua.

## File collegati e collegamenti a cartelle di lavoro

Riguarda gli altri file che una cartella di lavoro legge, come le cartelle di lavoro da cui prende i numeri, detti **collegamenti**, i file letti dalle sue query e i file da cui sono costruite le sue tabelle pivot. La scelta determina che cosa fa JeffCrunch quando apre una cartella di lavoro che ne legge alcuni, e quando usi **Aggiorna** o **Aggiorna tutto** sulle sue query e tabelle pivot.

- **Chiedi prima** è la scelta abituale. Prima che JeffCrunch legga uno di questi file, ne mostra il percorso completo e chiede conferma. Fai clic su **Leggi il file** solo se consideri attendibile la provenienza della cartella di lavoro. **Non leggere**, il pulsante predefinito, non legge nulla e lascia la cartella di lavoro com'era. Questa scelta chiede ogni volta che apri una cartella di lavoro, e poi una volta per ogni file. Dopo aver fatto clic su **Leggi il file** per un file, JeffCrunch non chiede più per quello stesso file in quella finestra, finché non chiudi la finestra.
- **Aggiornali** legge un file senza chiedere solo se hai già confermato che quella stessa cartella di lavoro legge quello stesso file. Per ogni altro file, incluso un file citato in una cartella di lavoro che ti è appena stata inviata, chiede prima, allo stesso modo.
- **Non aggiornare mai** non legge nulla all'apertura di una cartella di lavoro e non mostra alcuna domanda. I numeri che il file ha memorizzato restano così come sono. Quando fai clic tu stesso su **Aggiorna**, è una richiesta esplicita, quindi JeffCrunch mostra la domanda in quel momento. Dopo che hai fatto clic su **Leggi il file**, non chiede più per quello stesso file in quella finestra.

## Che cosa viene ricordato

Quando fai clic su **Leggi il file** o **Leggi i file**, JeffCrunch ricorda la coppia: questa cartella di lavoro e quel file, ciascuno con il proprio percorso completo. Viene ricordata solo la coppia. Se la cartella di lavoro viene spostata o rinominata, modificata per leggere un file diverso, oppure il file viene sostituito con un collegamento a un altro file, JeffCrunch chiede di nuovo. Una cartella di lavoro che non hai mai salvato non ha un percorso, quindi nulla che la riguarda viene ricordato dopo la chiusura. JeffCrunch legge esattamente il file mostrato nella casella: se durante l'apertura della casella quel file viene sostituito con un collegamento o con un altro percorso, non legge nulla e ti avvisa che il file è cambiato.

Le coppie sono conservate soltanto nelle impostazioni personali su questo computer, mai in una cartella di lavoro: una cartella di lavoro non può aggiungerne, e chi riceve una cartella di lavoro da te non riceve le tue coppie. Le impostazioni conservano una forma cifrata di ciascun percorso, non il percorso stesso. Possono essere conservate fino a 2.000 coppie; quando ce ne sono di più, viene dimenticata per prima la coppia usata da più tempo.

In **Opzioni > Sicurezza** puoi vedere quante coppie sono ricordate (**Approvazioni memorizzate**). Fai clic su **Dimentica tutto** per dimenticarle tutte in una volta. Nessuna cartella di lavoro viene modificata, e ciascuna tornerà a chiedere la volta successiva.

Una cartella di lavoro che nella propria **Richiesta all'avvio** (**Dati > Modifica collegamenti**) indica "mai" viene sempre lasciata invariata. Una cartella di lavoro proveniente da un altro computer non viene mai letta all'apertura di un file, qualunque sia la scelta. Puoi comunque usare **Aggiorna valori** in **Modifica collegamenti** in qualsiasi momento. Una cartella di lavoro aperta da una copia salvata da JeffCrunch dopo un arresto anomalo viene trattata allo stesso modo: non chiede per nessun file e non ne legge alcuno all'apertura.

## Contenuti multimediali collegati

Questa voce non si applica a JeffCrunch, che non ha filmati o suoni collegati da riprodurre. La riga è in grigio.

## File scaricati da internet o da altri computer

Un file scaricato, oppure presente su un altro computer della rete, potrebbe non essere sicuro. Questa scelta stabilisce come JeffCrunch lo apre.

- **Apri prima in sola lettura** è la scelta abituale. Il file si apre per la lettura, ma non può essere modificato. Una barra sotto il file lo indica. Fai clic su **Abilita modifica** nella barra per modificare quel solo file (fino alla chiusura del programma). Quando lo salvi sul posto, il contrassegno di download viene rimosso dal file. In alternativa, usa **Salva con nome** per creare una copia, oppure cambia questa impostazione con la scelta successiva. Un file di testo semplice (un file **.csv**, **.tsv** o **.txt** che contiene testo) fa eccezione: si apre pronto per la modifica, perché nulla al suo interno può raggiungere l'esterno del file. Le sue celle restano testo, a meno che tu non selezioni **Leggi formule** all'apertura; con questa opzione attiva, una formula può creare un collegamento che si apre solo quando fai clic su di esso, quindi il file si apre solo per la lettura. Una cartella di lavoro che ha soltanto questo tipo di nome, e qualsiasi file che non viene letto come testo, viene comunque aperta per la sola lettura.
- **Apri normalmente** apre ogni file nello stesso modo.

Un file aperto con **Apri come copia**, **Apri e ripara** o **Apri in sola lettura** dalla schermata **File** viene aperto in quel modo, qualunque cosa sia impostato qui.

## Collegamenti che avviano un programma

Un collegamento che avvierebbe un programma o uno script (un file con estensione .exe, .bat, .sh e simili) viene **sempre rifiutato**. JeffCrunch te lo segnala e non esegue nulla. Un collegamento a un file su un altro computer non viene mai seguito senza prima chiedere conferma. Nessuna impostazione cambia questo comportamento.

## Vedi anche

- [Modificare le impostazioni di JeffCrunch](options)
- [Note e collegamenti](notes-links)
