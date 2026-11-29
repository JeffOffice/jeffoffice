# Strumenti dati

<!-- keywords: previsione, foglio di previsione, valori futuri, intervallo di confidenza, stagionalità, tendenza, lisciamento, modulo, maschera, inserimento dati, record, nuovo record, trova successivo, trova precedente, criteri, gestione scenari, scenari, analisi di simulazione, cosa succede se, riepilogo scenario, dati, scheda dati, testo in colonne, dividi, separatore, virgola, tabulazione, larghezza fissa, rimuovi duplicati, ricerca obiettivo, subtotale, totali, filtro avanzato, condizioni, convalida dati, cerchia dati non validi, ovale rosso, cancella cerchi di convalida, consolida, unisci intervalli, consenti, elenco, discesa, messaggio di input, avviso di errore, righe ripetute, unico, file di testo, csv, da testo, colonne, delimitatore, virgolette, modifica collegamenti, aggiorna valori, cambia origine, collegamenti, esterno, origine, interrompi collegamento, verifica stato, apri origine -->

La scheda **Dati** contiene gli strumenti che lavorano su un elenco di valori: recuperare testo da un file, ordinare un elenco, suddividere il testo in colonne ed eliminare le righe ripetute.

## Da testo/CSV

**Da testo/CSV** apre un file di testo (.csv, .tsv o .txt). Funziona come **Apri file di testo** nella scheda File. JeffCrunch chiede come il file è suddiviso in colonne e che cosa contiene ciascuna colonna, quindi lo mostra come nuova cartella di lavoro. La stessa finestra si apre quando apri un file di testo o usi **Incolla importazione testo**.

La finestra stima il contenuto di ciascuna colonna dalle prime 200 righe del file e mostra la stima nella casella sopra la colonna. Modifica le colonne che ti interessano prima di aprire il file. Un tipo che hai modificato non viene mai sostituito da una stima successiva, anche se in seguito cambi il separatore. La stima fa solo tre cose a una colonna: la lascia **Come digitato**, cioè il modo in cui viene letto un file quando non si fa alcuna stima; la rende **Testo** per proteggerla; oppure ordina le date nell'ordine che i valori confermano. Valgono queste regole:

- Una colonna resta **Come digitato** quando questa modalità legge correttamente i suoi valori: numeri, valori vero e falso, orari, date scritte con i nomi dei mesi, numeri con segno come -5 e +3, parole e numeri di versione come 1.13.2. Cambiarli peggiorerebbe la lettura.
- Una colonna è una **data** solo quando ogni valore ha un anno di quattro cifre (o è una data completa come 2024-05-13) e si legge come data in un solo ordine (mese, giorno, anno; giorno, mese, anno; oppure anno, mese, giorno). Le sue date vengono mostrate come le date che digiti. Quando più di un ordine va bene per tutti i valori, come 05/06/2024, la colonna resta **Testo**, la finestra la segnala e puoi scegliere l'ordine dalla sua casella.
- I valori con tre numeri e senza anno di quattro cifre, come 1.13.2 o 13.05.24, non vengono mai trasformati in date dalla stima. Se *Come digitato* li manterrebbe come testo, la colonna resta *Come digitato*; se li trasformerebbe in date, la colonna diventa **Testo**. In entrambi i casi la finestra segnala una colonna che potrebbe contenere date con anno a due cifre, così puoi scegliere l'ordine.
- Una colonna è **Testo** quando un valore inizia con uno zero seguito da altre cifre, ha più di 15 cifre, contiene un segno più davanti a sette o più cifre (un numero di telefono), oppure quando un esponente come 1E5 si trova accanto ad altri valori.
- Un valore che inizia con il segno uguale viene lasciato alla casella **Leggi formule**. Quando la casella è selezionata, la colonna resta *Come digitato* in modo che il valore venga letto come formula. Quando non è selezionata, la colonna diventa **Testo**.
- Seleziona **La prima riga contiene i nomi delle colonne** e la prima riga non viene usata per la stima. La finestra la seleziona quando la prima riga è testo sopra numeri o date.
- Le colonne dopo la centesima vengono importate come testo.

Vengono esaminate solo le prime 200 righe, quindi un valore più in basso può essere una sorpresa. In una colonna di date, un valore più in basso che non è una data nell'ordine scelto viene importato come testo, mai come data errata. In una colonna **Testo** ogni valore viene importato così come è scritto. In una colonna **Come digitato** un valore più in basso viene letto come lo leggerebbe *Come digitato* in qualsiasi altro punto.

**Incolla importazione testo** inserisce il testo come se lo avessi digitato, con i separatori decimali e delle migliaia impostati nelle tue preferenze. Per questo la sua finestra non ha caselle per questi separatori, e la stima legge il testo nello stesso modo in cui lo fa l'incolla. La finestra di un file invece li ha.

## Da file

**Da file**, nel gruppo **Recupera dati**, carica le righe di un file JSON, di un file XML o di un'altra cartella di lavoro come tabella. È possibile caricare solo un file presente su questo computer. Un indirizzo web o un file su un altro computer vengono rifiutati.

1. Fai clic su **Da file**, poi su **Sfoglia** e scegli il file. Le prime righe compaiono subito, con il tipo che JeffCrunch ha riconosciuto per ogni colonna a partire da quelle righe: numero, data, vero o falso, oppure testo. Il file viene controllato per intero al caricamento, quindi una colonna può diventare testo. Non cambia nulla nel foglio finché non fai clic su **Carica**.
2. Quando il file contiene più di un elenco, scegli quale caricare. In un file JSON è un elenco di elementi con valori denominati, come `$.items`. In un file XML è un elemento che si ripete, come `/feed/entry`. In una cartella di lavoro è un foglio, una tabella o un intervallo denominato.
3. Un elemento JSON contenuto in un altro elemento diventa una colonna chiamata `esterno.interno`, fino a quattro livelli. Un elenco di valori semplici viene unito in una sola cella (i primi 10.000 valori) oppure distribuito su più colonne (le prime 16), a tua scelta. In XML, gli attributi e gli elementi figli diventano colonne. Due valori diversi non condividono mai una colonna: quando due avrebbero lo stesso nome, al secondo viene aggiunto un numero oppure, in XML, il suo prefisso, e una nota lo segnala. Un nome ripetuto all'interno di un singolo elemento JSON mantiene l'ultimo valore, e una nota lo segnala. Un numero troppo grande o troppo piccolo per una cella viene mantenuto come testo, così come è scritto, e un carattere che non può essere letto viene mostrato come segno sostitutivo; entrambi i casi sono annotati.
4. Seleziona **Carica ogni colonna come testo** per mantenere ogni valore così come è scritto. Una colonna di numeri con uno zero iniziale, come 007, resta sempre testo.
5. Digita la cella in cui va la tabella, poi fai clic su **Carica**. Se la tabella copre celle che contengono dati, JeffCrunch chiede conferma prima di sostituirli. Se non c'è spazio, oppure il foglio è protetto, viene segnalato e non cambia nulla.

La tabella è un solo passaggio di **Annulla**. Ricorda il file e le tue scelte. Per rileggere il file, fai clic su una cella della tabella e poi su **Aggiorna** nella scheda Dati. **Aggiorna tutto** è il grande pulsante accanto: legge tutte le tabelle create con Recupera dati, poi aggiorna tutte le tabelle pivot, il tutto come un solo passaggio di Annulla. La tabella cresce o si riduce in base alle righe del file. Le colonne che aggiungi accanto alla tabella restano: una formula trascinata verso il basso viene estesa alle nuove righe, e le righe eliminate dal file vengono rimosse anche da esse. Se il file non esiste più o non può essere letto, viene segnalato e non cambia nulla. Se sono cambiate le colonne del file, viene segnalato quali mancano o sono nuove, e non cambia nulla. Crea di nuovo la tabella con Recupera dati, oppure ripristina le colonne nel file.

Il collegamento al file viene conservato nella tabella, dentro una cartella di lavoro `.xlsx` salvata, in una parte che gli altri programmi ignorano. Il collegamento contiene il percorso completo del file su questo computer, quindi chiunque riceva la cartella di lavoro può leggere quel percorso. Per eliminarlo prima di condividere la cartella di lavoro, usa **Ispeziona**, poi **Collegamenti a file di dati**, quindi **Rimuovi**. Una copia salvata come altro tipo di file non lo conserva, e **Verifica compatibilità** lo segnala. **Ispeziona** elenca i collegamenti in **Collegamenti a file di dati** e può rimuoverli. Le tabelle e le relative celle restano.

I file vengono letti con dei limiti: un file fino a 64 MB, 200.000 righe, 256 colonne e 32.767 caratteri in una cella. Un XML con una dichiarazione di tipo documento o con entità viene rifiutato. Qualsiasi dato troncato per effetto di un limite viene segnalato.

## Query e connessioni

**Query e connessioni**, nel gruppo **Recupera dati**, elenca ogni tabella creata con Recupera dati. Ogni riga mostra il nome della query, il file che legge, quando è stata eseguita l'ultima volta, le righe che ha prodotto e se può essere eseguita. Seleziona una riga e fai clic su **Aggiorna** per rileggere il suo file, oppure su **Aggiorna tutto** per tutte le query eseguibili. Una query può contenere dei passaggi, come la scelta di colonne, il filtro delle righe, l'ordinamento o la conversione di una colonna in numero o data. Aggiorna li esegue di nuovo sul file così com'è ora. Se un passaggio non può essere eseguito, viene indicato quale passaggio e perché, e la tabella mantiene i dati precedenti. Una query salvata da una versione più recente del programma viene elencata, non può essere eseguita e viene conservata così com'è. Anche una query che non può essere letta viene elencata, con l'indicazione del problema.

Seleziona una riga e fai clic su **Modifica** (oppure fai clic su una cella della tabella e usa **Modifica query** in **Strumenti tabella**) per vedere e modificare i passaggi. La finestra elenca i passaggi in ordine e mostra le prime 1.000 righe del file dopo il passaggio selezionato. Fai clic sull'intestazione di una colonna, oppure premi il tasto Menu su una cella, per aggiungere un passaggio relativo a quella colonna: eliminarla, scegliere colonne, rinominarla, filtrare le righe, ordinare o cambiarne il tipo. **Rinomina passaggio**, **Modifica impostazioni passaggio**, **Elimina passaggio**, **Sposta su** e **Sposta giù** modificano l'elenco; un passaggio che non può essere eseguito lo indica sotto di sé, e i passaggi successivi vengono attenuati; le righe mostrate sono quelle dopo l'ultimo passaggio eseguito. **Chiudi e carica** rilegge il file attraverso i passaggi e inserisce le righe nella tabella come un solo passaggio di **Annulla**; **Annulla** non modifica nulla. La finestra chiede conferma prima di leggere un file da una cartella di lavoro aperta, come fa **Aggiorna**.

Una formula, un grafico o un altro intervallo accanto o sotto la tabella di una query legge le celle nella posizione in cui si trovano, non le righe che aveva visto in origine. Quindi, dopo che un passaggio o **Aggiorna** cambia il numero di righe o le righe stesse, legge il contenuto che quelle celle hanno in quel momento.

Quando apri una cartella di lavoro creata da un altro utente, le sue query non vengono lette finché non lo confermi. La prima volta che fai clic su **Aggiorna** o **Aggiorna tutto** per una query di una cartella di lavoro aperta, una finestra mostra il percorso completo del file che la cartella chiede di leggere. Fai clic su **Leggi il file** solo se ti fidi della provenienza della cartella di lavoro. **Non leggere** lascia tutto com'era. Dopo che hai fatto clic su **Leggi il file**, la finestra non chiede di nuovo per lo stesso file finché non chiudi la cartella. La risposta non viene mai salvata nella cartella di lavoro. Se in **Opzioni > Sicurezza** hai scelto **Aggiornali**, JeffCrunch ricorda anche la coppia (questa cartella di lavoro e quel file) nelle tue impostazioni personali, e **Dimentica tutto** in quella finestra la cancella. Una query che hai creato tu con **Da file** viene letta senza chiedere.

**Cambia tipo** trasforma una colonna in testo, numero o data. Un numero può avere un separatore decimale e un separatore delle migliaia, come 1.234,5 oppure 1,234.5. Il separatore delle migliaia viene riconosciuto solo tra gruppi di tre cifre, quindi 12,34 non viene letto come 1234. Una data viene letta nell'ordine che scegli, con l'anno a quattro cifre. Gli anni a due cifre, un numero negativo tra parentesi come (5) e una percentuale come 5% non vengono letti. Il passaggio si ferma, indica il valore e la sua riga, e la tabella mantiene i dati precedenti. I filtri e gli ordinamenti mettono prima i numeri, poi le date scritte come anno-mese-giorno, poi il testo, e le celle vuote per ultime. Un filtro che confronta un numero con un testo o una data non restituisce nulla.

## Modifica collegamenti

Se una cartella di lavoro contiene formule che leggono un'altra cartella di lavoro (come ='[Prezzi.xlsx]Foglio1'!A1), **Modifica collegamenti**, nel gruppo **Recupera dati**, elenca queste altre cartelle di lavoro, chiamate origini. Ogni riga mostra dove si trova l'origine e il suo stato. Finché la cartella di lavoro non viene riaperta con le sue origini, mostra i numeri che il suo file ha memorizzato da esse.

- **Verifica stato** cerca ciascuna origine su questo computer e indica **Trovata**, oppure che non è stata trovata. Un'origine sul web non viene scaricata, quindi il suo stato indica che non è stata verificata.
- **Aggiorna valori** legge l'origine scelta da questo computer e assegna a ogni cella che è solo un riferimento a una delle sue celle il valore che quella cella ha ora. Una cella che fa altri calcoli con il valore, come `=[1]Prezzi!A1*2`, mantiene il numero memorizzato nel suo file, e il messaggio sotto l'elenco indica quante celle sono state aggiornate e quante no. Aggiorna valori è un solo passaggio, quindi **Annulla** ripristina i valori precedenti. I nuovi valori vengono scritti anche nella parte del file dedicata al collegamento quando salvi, così la cartella di lavoro li mostra alla prossima apertura, anche quando l'origine non è disponibile.
- **Cambia origine** consente di scegliere un altro file per il collegamento selezionato, ad esempio quando la cartella di lavoro è stata spostata. Le formule restano invariate. Il nuovo percorso viene scritto nel file quando salvi, e **Annulla** annulla la modifica.
- **Apri origine** apre l'origine scelta in una nuova finestra, quando può essere trovata.
- **Interrompi collegamento** trasforma ogni cella che legge l'origine scelta nel valore che mostra adesso, e un nome che rappresentava un percorso nella cartella diventa **#RIF!**. JeffCrunch chiede prima conferma. Interrompi collegamento è un solo passaggio, quindi **Annulla** ripristina formule, nomi e collegamenti, fino a quando non salvi la cartella di lavoro. Quando non resta nessun collegamento, il file viene salvato senza le parti che li contenevano.

## Modulo

**Modulo** (nel gruppo **Strumenti dati** e nella casella di ricerca) mostra una riga alla volta di un elenco, come un piccolo modulo. Un elenco è una tabella, oppure un intervallo di celle con una riga di nomi in alto e una riga di dati sotto ciascun nome. Fai prima clic su una cella qualsiasi dell'elenco.

- Ogni casella corrisponde a una colonna ed è identificata dal nome nella riga superiore. Digita in una casella per modificare il valore. Una casella in grigio contiene una formula: il modulo mostra il risultato, ma la formula va modificata nel foglio.
- **Trova successivo** e **Trova precedente** passano alla riga successiva e a quella precedente. Passare a un'altra riga, oppure premere **Invio**, scrive in questa riga ciò che hai digitato.
- **Nuovo** mostra un modulo vuoto. Compila i campi, poi premi di nuovo **Nuovo**, **Trova successivo** oppure **Chiudi**. La riga viene aggiunta sotto l'ultima riga dell'elenco. Una tabella cresce di una riga. Se una cella sotto l'elenco non è vuota, il modulo lo segnala e non aggiunge nulla.
- **Elimina** rimuove la riga che stai visualizzando, dopo averti chiesto conferma. Le righe sotto di essa salgono. Una tabella mantiene sempre almeno una riga di dati. Una riga nascosta, oppure nascosta da un filtro, non viene mostrata nel modulo, non viene conteggiata e non viene mai eliminata da esso. Se l'elenco è troppo lungo per essere letto per intero, il modulo lo segnala e mostra solo le prime righe.
- **Ripristina** annulla ciò che hai digitato in questa riga, prima di lasciarla.
- **Criteri** consente di cercare righe. Digita una condizione in una o più caselle, poi premi **Trova successivo** oppure **Trova precedente**. Una condizione è un valore, come **Ann** (il testo corrisponde all'inizio della parola, e **?** e ***** rappresentano lettere), oppure un valore preceduto da un segno: **>100**, **<=5**, **<>0**, **=Oslo**. Una riga deve soddisfare tutte le condizioni che digiti. Premi **Modulo** per tornare indietro, oppure **Cancella** per ricominciare. Mentre sono impostati dei criteri, **Trova successivo** e **Trova precedente** saltano le righe che non li soddisfano.
- **Chiudi** scrive la riga e chiude il modulo.

Ogni riga che modifichi, aggiungi o elimini è un passaggio, quindi **Annulla** nel foglio la ripristina in un solo gesto.

## Ordina e filtra

Il gruppo **Ordina e filtra** contiene gli stessi comandi del menu **Ordina e filtra** nella scheda Home. Vedi [Ordinare e filtrare](sort-filter).

## Testo in colonne

Usa questa funzione quando una colonna contiene più parti di testo che vuoi inserire in colonne separate, come "Rossi, Anna, 31".

1. Seleziona le celle di **una sola** colonna.
2. Scegli **Testo in colonne** nella scheda **Dati**.
3. Scegli come dividere il testo:
   - **Dividi in corrispondenza di un separatore**: seleziona i caratteri che separano le parti: **Tabulazione**, **Punto e virgola**, **Virgola**, **Spazio** oppure **Altro**, dove digiti il carattere che preferisci. **Considera separatori consecutivi come uno solo** evita che due virgole di seguito creino una parte vuota. **Virgolette di testo** indica il carattere che racchiude una parte da non dividere, come "Lee, Bo". Dentro le virgolette, due caratteri uguali di seguito rappresentano un solo carattere.
   - **Dividi in posizioni fisse**: digita le posizioni in cui inizia una nuova colonna, contando i caratteri dal numero 1. Ad esempio, 5, 12 inizia una nuova colonna al quinto e al dodicesimo carattere.
4. Scegli come leggere ogni parte: **Generale** legge numeri e date come se li avessi digitati, mentre **Testo** mantiene ogni parte così com'è, quindi "007" resta "007".
   Per trattare diversamente una singola parte, digita il suo numero in **Parte** e scegli come leggerla: **Come sopra**, **Come digitato**, **Testo**, una data scritta come **mese, giorno, anno**, **giorno, mese, anno** oppure **anno, mese, giorno**, oppure **Escludi**, che non inserisce quella parte da nessuna parte. La prima parte è la 1. Una parte di data può avere il mese scritto per esteso (**5 mar 2024**, **5 marzo 2024**) in italiano o in inglese, può essere separata da /, -, un punto, una virgola o spazi, e può essere seguita da un orario (**10:30**, **10:30:45** oppure **10:30 PM**). Una parte che non è una data nell'ordine scelto (un mese 13, un giorno che non esiste, un anno che non ha due o quattro cifre, oppure un orario non valido) viene mantenuta come testo, così come è stata digitata; non viene mai letta in un altro ordine.
5. In **Inserisci le parti a partire da**, digita la prima cella per le parti. Inizialmente è la prima cella che hai selezionato.
6. La casella sotto le opzioni mostra le prime righe suddivise nel modo scelto. Premi **OK**.

Le parti vanno nelle celle a destra della prima cella e sostituiscono il contenuto che vi si trovava. Testo in colonne è un solo passaggio, che puoi annullare.

## Rimuovi duplicati

Usalo per mantenere solo la prima riga di ogni gruppo di righe ripetute.

1. Seleziona le celle dell'elenco, oppure una cella al suo interno. JeffCrunch prende l'intero blocco di dati intorno a una singola cella.
2. Scegli **Rimuovi duplicati**.
3. Seleziona **I miei dati hanno una riga di intestazione** se la prima riga contiene dei nomi. Quella riga resta e non viene confrontata.
4. Seleziona le colonne che devono coincidere perché due righe siano considerate ripetute. Due righe sono ripetute solo quando tutte le colonne selezionate sono uguali. Lettere maiuscole e minuscole sono considerate uguali, e una formula conta come il valore che restituisce.
5. Premi **OK**. La finestra indica quante righe sono state rimosse e quante ne restano.

Le righe sotto una riga rimossa salgono all'interno delle celle selezionate, con i loro formati e le loro formule. Le celle sotto la selezione non si spostano. Le righe vuote rimaste in fondo alla selezione vengono cancellate. Rimuovi duplicati è un solo passaggio, che puoi annullare.

## Ricerca obiettivo

Usala quando conosci il risultato che vuoi ma non il numero che lo produce. Ad esempio, una cella di pagamento contiene una formula che usa un tasso di interesse, e vuoi che il pagamento sia 500. Ricerca obiettivo prova dei valori nella cella del tasso finché il pagamento non risulta 500.

1. Scegli **Ricerca obiettivo** nella scheda **Dati**.
2. In **Cella con la formula**, digita la cella che contiene la formula, ad esempio B3. Inizialmente è la cella selezionata.
3. In **Valore desiderato**, digita il risultato che vuoi che la formula restituisca.
4. In **Cella da modificare**, digita la cella che Ricerca obiettivo può cambiare, ad esempio B1. Deve contenere un numero, non una formula.
5. Premi **OK**.

Se Ricerca obiettivo trova un numero, questo resta nella cella da modificare e la barra di stato indica quale sia. Se non ci riesce, non cambia nulla e viene segnalato. Prova un altro valore iniziale nella cella da modificare, e verifica che la formula usi davvero quella cella. Ricerca obiettivo è un solo passaggio, che puoi annullare.

## Gestione scenari

Uno scenario è un insieme con nome di valori per alcune celle. Usa gli scenari per provare ipotesi "what if" su un solo foglio. Ad esempio, conserva uno scenario "Vendite basse" e uno "Vendite alte" per le stesse celle di input, e mostra quello che vuoi esaminare.

1. Scegli **Gestione scenari** nella scheda **Dati**.
2. Premi **Aggiungi**. Digita un nome, ad esempio Vendite alte. In **Celle modificate**, digita le celle che lo scenario imposta, ad esempio B1:B3 oppure D5. Uno scenario può modificare fino a 32 celle. Le celle che hai selezionato vengono compilate automaticamente. Ogni cella parte dal valore che contiene ora. Digita nella tabella il valore che questo scenario deve usare, poi premi **OK**.
3. Scegli uno scenario nell'elenco e premi **Mostra** per inserire i suoi valori nelle celle. Anche il doppio clic su un nome ha lo stesso effetto. Premi **Modifica** per cambiarne il nome, il commento o i valori. Premi **Elimina** per rimuoverlo.

Mostra, Aggiungi, Modifica ed Elimina sono ciascuno un passaggio che puoi annullare.

**Riepilogo** affianca tutti gli scenari in un nuovo foglio chiamato Riepilogo scenario. Chiede le celle del risultato, cioè le celle che vuoi confrontare, ad esempio il totale in B10. Per ogni scenario, il riepilogo mostra i valori delle celle modificate e il risultato delle celle del risultato, calcolato con i valori di quello scenario. Una colonna chiamata Valori correnti mostra com'erano le celle quando hai creato il riepilogo. Le tue celle restano come erano.

Gli scenari sono salvati nella cartella di lavoro. Una cartella di lavoro creata da un altro programma conserva i suoi scenari, che qui vedi. Una copia salvata come file .xls meno recente o come .ods non li conserva, e il salvataggio lo indica.

## Subtotale

Usalo per inserire una riga di totali sotto ogni gruppo di righe che hanno la stessa voce in una colonna, e un totale generale in fondo. L'elenco deve avere una riga di intestazione e dovrebbe essere ordinato per la colonna in base a cui raggruppi, così che le voci uguali siano vicine.

1. Seleziona una cella dell'elenco.
2. Scegli **Subtotale** nel gruppo **Struttura** della scheda **Dati**.
3. In **A ogni variazione di**, scegli la colonna che raggruppa le righe, ad esempio Regione.
4. In **Usa la funzione**, scegli cosa calcolare: **Somma**, **Conteggio**, **Media**, **Max**, **Min** e altre.
5. In **Aggiungi subtotale a**, seleziona ogni colonna da totalizzare.
6. Lascia selezionato **Sostituisci subtotali correnti** per sostituire i subtotali già presenti.
7. **Riepilogo sotto i dati** riprende l'impostazione della struttura del foglio. Lasciala selezionata per mettere ogni riga di totale sotto il suo gruppo, oppure deselezionala per metterla sopra il suo gruppo, con il totale generale in alto. Premi **OK**.

Ogni riga di totale riporta "Totale Est" (o la voce a cui si riferisce) e contiene una formula SUBTOTALE, quindi ignora le altre righe di totale. Le righe di ogni gruppo vengono raggruppate, così puoi usare i pulsanti 1, 2 e 3 accanto alle righe per mostrare solo i totali. Per eliminare i totali, apri di nuovo **Subtotale** e premi **Rimuovi tutto**. Se i totali sono finiti dall'altro lato di un foglio che aveva già gruppi propri, la barra di stato segnala che questi gruppi ora hanno le righe di riepilogo da quel lato, e Rimuovi tutto riporta il lato com'era prima del primo subtotale, a meno che tu non l'abbia cambiato in seguito. Quando i totali sono sopra, i pulsanti della struttura si trovano sulle righe di totale, quindi un pulsante più o meno accanto a "Totale Est" mostra o nasconde le righe Est sottostanti. Se deselezioni **Sostituisci subtotali correnti**, i nuovi totali devono stare dallo stesso lato di quelli già presenti. Altrimenti non viene cambiato nulla e un messaggio lo indica. Aggiungere o rimuovere subtotali è un solo passaggio, che puoi annullare.

## Filtro avanzato

I pulsanti di filtro scelgono le righe in base a una colonna alla volta. **Avanzato** (nel gruppo **Ordina e filtra**) ti permette di scrivere le condizioni nel foglio, così possono essere lunghe quanto necessario.

1. Accanto all'elenco, copia le intestazioni delle colonne che vuoi verificare in una riga di celle vuote.
2. Sotto ciascuna intestazione, scrivi una condizione. Le condizioni nella **stessa riga** devono essere tutte vere (questo è "e"). Le condizioni in **righe diverse** sono alternative: una riga dell'elenco deve soddisfarne solo una (questo è "oppure").
3. Scegli **Avanzato**. Verifica che **Intervallo elenco** sia l'elenco con la sua riga di intestazione, e digita nelle **Intervallo condizioni** le celle con le intestazioni e le condizioni.
4. Scegli **Nascondi le altre righe nell'elenco**, oppure **Copia le righe in un'altra posizione** e digita la prima cella della posizione, ad esempio H1. Seleziona **Escludi le righe che ripetono una precedente** per copiarne solo una per ogni gruppo.
5. Premi **OK**.

Come scrivere una condizione:

- Una parola, come **An**, seleziona il testo che inizia con essa. Lettere maiuscole e minuscole sono considerate uguali. **?** rappresenta un carattere qualsiasi e ***** una sequenza qualsiasi di caratteri.
- Un numero seleziona le celle che gli sono uguali.
- **=Ann** seleziona il testo esattamente uguale a Ann. **=** da solo seleziona le celle vuote.
- **>**, **>=**, **<**, **<=** e **<>** (diverso) prima di un numero o di una parola fanno il confronto, come **>25**. **<>** da solo seleziona le celle non vuote.

Una riga di condizioni vuota seleziona tutte le righe. Per mostrare di nuovo le righe nascoste, scegli **Cancella**. Una copia viene creata subito e non cambia quando cambia l'elenco. Filtro avanzato è un solo passaggio, che puoi annullare.

## Convalida dati

Usalo per stabilire che cosa si può digitare in alcune celle, in modo che un inserimento errato venga bloccato o messo in discussione.

1. Seleziona le celle.
2. Scegli **Convalida dati** nel gruppo **Strumenti dati** della scheda **Dati**.
3. Nella scheda **Impostazioni**, scegli cosa **Consenti**: **Qualsiasi valore** (nessuna regola), **Numero intero**, **Decimale**, **Elenco**, **Data**, **Ora**, **Lunghezza testo** o **Personalizzata**.
4. Per un numero, una data, un orario o una lunghezza del testo, scegli **Dati** (**compreso tra**, **non compreso tra**, **uguale a** e così via) e digita i limiti. Un limite può essere un valore oppure una formula che inizia con =.
5. Per un **Elenco**, digita le scelte separate da virgole, ad esempio Rosso,Verde,Blu, oppure digita un intervallo di celle dopo =, ad esempio =$A$1:$A$5. La cella mostra allora una freccia con le scelte. Disattiva **Elenco a discesa nella cella** per nascondere la freccia.
6. Per **Personalizzata**, digita una formula che inizia con =. L'inserimento è consentito quando la formula è vera.
7. **Ignora spazi vuoti** consente il passaggio di una cella vuota.

Nella scheda **Messaggio di input**, seleziona la casella e scrivi un titolo e un messaggio. Compaiono accanto alla cella ogni volta che è selezionata.

Nella scheda **Avviso di errore**, scegli che cosa succede a un inserimento non consentito. **Arresta** lo respinge. **Avviso** chiede se mantenerlo. **Informazioni** informa chi sta inserendo il dato e lo mantiene. Scrivi un titolo e un messaggio per l'avviso.

**Cerchia dati non validi** (accanto a **Convalida dati**) disegna un ovale rosso intorno a ogni cella del foglio il cui valore la regola non consente, ad esempio un numero già presente prima della regola, oppure il risultato di una formula. Un messaggio indica se tutte le celle sono a posto. Una cella che correggi perde il suo ovale. **Cancella cerchi di convalida** li elimina tutti.

**Cancella tutto** rimuove le regole dalle celle selezionate. La nuova regola sostituisce quelle già presenti nelle celle selezionate; le altre celle mantengono le loro. La modifica delle regole è un solo passaggio, che puoi annullare, e le regole vengono salvate nel file.

## Consolida

Usalo per combinare intervalli simili, come la stessa tabella presente in più fogli, in un'unica tabella.

1. Scegli **Consolida** nel gruppo **Strumenti dati** della scheda **Dati**.
2. Scegli la **Funzione** con cui combinare, ad esempio **Somma** o **Media**.
3. Digita un intervallo nella casella e premi **Aggiungi**. Usa **Foglio2!A1:C10** per un intervallo in un altro foglio. Aggiungi ogni intervallo che vuoi combinare. Seleziona un intervallo nell'elenco e premi **Elimina** per rimuoverlo.
4. Se gli intervalli hanno dei nomi nella prima riga, seleziona **La riga superiore contiene i nomi delle colonne**. Se hanno dei nomi nella prima colonna, seleziona **La colonna sinistra contiene i nomi delle righe**.
5. In **Inserisci il risultato in**, digita la prima cella del risultato.
6. Seleziona **Crea collegamenti ai dati di origine** se ogni risultato deve essere una formula che legge le celle di origine, così cambia quando cambiano quelle. Senza questa opzione, i risultati sono semplici numeri.
7. Premi **OK**.

Senza nomi selezionati, vengono combinate le celle nella stessa posizione in ogni intervallo (la prima cella di ogni intervallo, poi la seconda, e così via). Con i nomi selezionati, vengono combinate le celle con gli stessi nomi, ovunque si trovino in ogni intervallo, e un nome presente solo in alcuni intervalli ottiene comunque una riga o una colonna. Consolida è un solo passaggio, che puoi annullare.

## Foglio di previsione

Foglio di previsione crea un nuovo foglio con una tabella e un grafico di valori futuri, calcolati a partire da una sequenza temporale e da una serie di valori. Individua la tendenza e la stagionalità ricorrente dei valori, e aggiunge una fascia entro cui è probabile che i valori futuri restino.

1. Seleziona la sequenza temporale e i valori, due colonne affiancate (prima la sequenza temporale). La sequenza temporale è composta da date o numeri distanziati in modo uniforme, come ogni mese oppure ogni 5 unità. Una prima riga di nomi viene esclusa.
2. Scegli **Foglio di previsione** nel gruppo **Previsione** della scheda **Dati**.
3. Un'immagine mostra la previsione e cambia quando modifichi le opzioni. Scegli **Grafico a linee** oppure **Grafico a colonne**.
4. Imposta le opzioni:
   - **Intervallo sequenza temporale** e **Intervallo valori** sono le celle da leggere. Scrivi qui altre celle se la selezione era sbagliata.
   - **Inizio previsione** è vuoto per iniziare dopo l'ultimo punto. Una data o un numero precedente all'ultimo punto inizia da lì e usa solo i punti precedenti, così puoi confrontare la previsione con quanto è accaduto.
   - **Fine previsione** è l'ultimo momento da prevedere. Si possono prevedere al massimo 10.000 punti.
   - **Intervallo di confidenza** indica quanto è affidabile la fascia, inizialmente 95%.
   - **Stagionalità** viene individuata osservando i valori, oppure puoi impostare la durata della stagione in punti, oppure scegliere nessuna. I valori devono contenere due stagioni complete.
   - **Riempi i punti mancanti con** stabilisce che cosa ottiene un momento che non ha un valore: una linea retta tra i suoi vicini, oppure zero.
   - **Aggrega i duplicati usando** stabilisce come vengono combinati i valori allo stesso momento: Media, Conteggio, CountA, Max, Mediana, Min oppure Somma.
   - **Includi statistiche di previsione** aggiunge una tabella con Alfa, Beta, Gamma, MASE, SMAPE, MAE e RMSE, che indicano quanto bene la previsione si adatta ai valori.
5. Se qualcosa non va, la finestra lo spiega con parole semplici (passaggi non uguali, pochi punti, testo nei valori), e **Crea** resta disattivato.
6. Premi **Crea**.

Il nuovo foglio viene inserito prima di quello su cui ti trovavi. La sua tabella ha le colonne Sequenza temporale, Valori, Previsione, Limite di confidenza inferiore e Limite di confidenza superiore. La Previsione e i limiti sono formule che usano `PREVISIONE.ETS` e `PREVISIONE.ETS.CONFINT` sulle colonne Sequenza temporale e Valori della tabella stessa, quindi vengono ricalcolate quando cambi un valore. Il grafico mostra i valori, la previsione e la fascia. Foglio di previsione è un solo passaggio, che puoi annullare.

I numeri possono differire di alcuni punti percentuali rispetto a quelli di altri programmi di fogli di calcolo, che usano un proprio metodo per adattare il lisciamento; una previsione già presente in un file mantiene i valori memorizzati nel file finché non cambiano i dati che legge.

Un file con più di 1.000.000 di punti non viene utilizzato.
