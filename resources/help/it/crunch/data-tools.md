# Strumenti dati

<!-- keywords: previsione, foglio di previsione, valori futuri, intervallo di confidenza, stagionalità, tendenza, lisciamento, modulo, modulo dati, inserimento dati, record, nuovo record, trova successivo, trova precedente, criteri, gestione scenari, scenari, ipotesi, cosa succede se, riepilogo scenari, dati, scheda dati, testo in colonne, dividi, separatore, virgola, tabulazione, larghezza fissa, rimuovi duplicati, cerca obiettivo, subtotale, totali, filtro avanzato, condizioni, convalida dati, cerchia dati non validi, ovale rosso, cancella cerchi di convalida, consolida, unisci intervalli, consenti, elenco, elenco a discesa, messaggio di input, avviso di errore, righe ripetute, univoci, file di testo, csv, da testo, colonne, delimitatore, virgolette, modifica collegamenti, aggiorna valori, cambia origine, collegamenti, esterno, origine, interrompi collegamento, verifica stato, apri origine -->

La scheda **Dati** contiene gli strumenti che lavorano su un elenco di valori: recuperare testo da un file, ordinare un elenco, dividere il testo in colonne e togliere le righe ripetute.

## Importa testo nel foglio

**Importa testo nel foglio** si trova nel gruppo **Recupera dati**, accanto a **Da testo/CSV**. Da testo/CSV apre un file come nuova cartella di lavoro. Questo comando, invece, inserisce i valori del file nel foglio in cui stai lavorando, a partire dalla cella selezionata. Scegli un file e si apre la stessa finestra che imposta come il file viene diviso in colonne e che cosa contiene ciascuna colonna (vedi sotto). I valori vengono inseriti come un'unica operazione di **Annulla** e sostituiscono il contenuto precedente di quelle celle.

Alcuni limiti, e ti viene segnalato quando ne viene raggiunto uno:

- Viene letto solo un file di testo con valori (.csv, .tsv o .txt). Una cartella di lavoro o qualsiasi altro tipo di file viene rifiutato, anche se il nome termina con .csv. Per vederlo, usa **Apri**.
- Un campo resta testo, a meno che non sia un semplice numero, quindi un codice come 007 conserva gli zeri iniziali. Un campo che inizia con il segno di uguale diventa una formula solo se è selezionata la casella **Leggi formule** e il file non proviene dall'esterno, ad esempio da un download. Un file proveniente dall'esterno mantiene questi campi come testo e l'utente viene avvisato.
- Un'operazione inserisce al massimo 100.000 celle. Le righe che non entrano vengono escluse.
- Il foglio finisce con l'ultima riga e l'ultima colonna. Le colonne e le righe oltre quel limite vengono escluse. Se la cella selezionata è così lontana che nulla entra, non viene inserito niente e ti viene chiesto di selezionare una cella più vicina all'inizio.
- Vengono letti solo i primi 32 megabyte di un file, e ti viene segnalato quando il resto è stato escluso.

Quando qualcosa viene escluso, il messaggio indica quante righe e quante colonne sono state escluse e ricorda che **Apri file di testo** nella scheda File apre l'intero file come cartella di lavoro a sé.

## Da testo/CSV

**Da testo/CSV** apre un file di testo (.csv, .tsv o .txt). È lo stesso comando di **Apri file di testo** nella scheda File. JeffCrunch chiede come il file è diviso in colonne e che cosa contiene ciascuna colonna, quindi lo mostra come nuova cartella di lavoro. La stessa finestra si apre quando apri un file di testo o usi **Incolla importazione testo**.

La finestra indovina che cosa contiene ciascuna colonna dalle prime 200 righe del file e mostra l'ipotesi nella casella sopra la colonna. Cambia le colonne che ti interessano prima di aprire il file. Un tipo che hai cambiato non viene mai sostituito da un'ipotesi successiva, anche se poi modifichi il separatore. Un'ipotesi fa solo tre cose a una colonna: lascia la colonna **Come digitato**, che è il modo in cui si legge un file quando non si indovina nulla; la rende **Testo** per proteggerla; oppure la rende date in un ordine che i valori confermano. Queste sono le regole:

- Una colonna resta **Come digitato** quando Come digitato legge correttamente i suoi valori: numeri, vero e falso, orari, date scritte con i nomi dei mesi, numeri con segno come -5 e +3, parole e numeri di versione come 1.13.2. Cambiarli peggiorerebbe le cose.
- Una colonna è una **data** solo quando ogni valore ha un anno di quattro cifre (oppure è una data completa come 2024-05-13) e si legge come data in un solo ordine (mese, giorno, anno; giorno, mese, anno; oppure anno, mese, giorno). Le sue date vengono mostrate come vengono mostrate le date che digiti. Quando più di un ordine va bene per tutti i valori, come 05/06/2024, la colonna resta **Testo**, la finestra la elenca e puoi scegliere l'ordine dalla sua casella.
- I valori con tre numeri e senza anno di quattro cifre, come 1.13.2 o 13.05.24, non vengono mai trasformati in date dall'ipotesi. Se Come digitato li lascerebbe come testo, la colonna resta Come digitato; se Come digitato li trasformerebbe in date, la colonna diventa **Testo**. In entrambi i casi la finestra elenca una colonna che potrebbe contenere date con anno a due cifre, così puoi scegliere un ordine.
- Una colonna è **Testo** quando un valore ha uno zero davanti a più cifre o ha più di 15 cifre, quando un segno più precede sette o più cifre (un numero di telefono), oppure quando un esponente come 1E5 si trova accanto ad altri valori.
- Un valore che inizia con il segno di uguale è lasciato alla casella **Leggi formule**. Quando la casella è selezionata, la colonna resta Come digitato, così il valore viene letto come formula. Quando non è selezionata, la colonna diventa **Testo**.
- Seleziona **La prima riga contiene i nomi delle colonne** e la prima riga non viene usata per l'ipotesi. La finestra la seleziona quando la prima riga è testo sopra numeri o date.
- Le colonne dopo la centesima vengono importate come testo.

Vengono esaminate solo le prime 200 righe, quindi un valore più in basso può risultare inatteso. In una colonna di date, un valore più in basso che non è una data nell'ordine scelto viene importato come testo, mai come data sbagliata. In una colonna Testo, ogni valore viene importato come è scritto. In una colonna Come digitato, un valore più in basso viene letto come Come digitato lo legge in qualsiasi altro punto.

**Incolla importazione testo** inserisce il testo come se lo avessi digitato, con i separatori decimali e delle migliaia del tuo sistema, quindi la sua finestra non ha caselle per questi separatori e l'ipotesi legge il testo nello stesso modo dell'incolla. La finestra di un file li ha.

## Da file

**Da file**, nel gruppo **Recupera dati**, carica le righe di un file JSON, di un file XML o di un'altra cartella di lavoro come tabella. Si può caricare solo un file di questo computer. Un indirizzo web o un file di un altro computer viene rifiutato.

1. Fai clic su **Da file**, poi su **Sfoglia** e scegli il file. Subito compaiono le prime righe, con il tipo che JeffCrunch ha riconosciuto per ciascuna colonna da quelle prime righe: numero, data, vero o falso, oppure testo. Il file viene controllato per intero al caricamento, quindi una colonna può finire come testo. Non cambia nulla nel foglio finché non fai clic su **Carica**.
2. Quando il file contiene più di un elenco, scegli quello da caricare. In un file JSON è un elenco di elementi con valori denominati, come `$.items`. In un file XML è un elemento che si ripete, come `/feed/entry`. In una cartella di lavoro è un foglio, una tabella o un intervallo con nome.
3. Un elemento JSON dentro un altro elemento diventa una colonna chiamata `esterno.interno`, fino a quattro livelli. Un elenco di valori semplici viene unito in una sola cella (i primi 10.000 valori), oppure distribuito su più colonne (le prime 16), come preferisci. In XML, gli attributi e gli elementi figli diventano colonne. Due valori diversi non condividono mai una colonna: quando due finirebbero con lo stesso nome, al secondo viene aggiunto un numero oppure, in XML, il suo prefisso, e una nota lo segnala. Un nome ripetuto dentro un elemento JSON mantiene l'ultimo valore, e una nota lo segnala. Un numero troppo grande o troppo piccolo per una cella viene mantenuto come testo, così come è scritto, e un carattere che non può essere letto viene mostrato con un segno sostitutivo; entrambi i casi vengono annotati.
4. Seleziona **Carica tutte le colonne come testo** per mantenere ogni valore come è scritto. Una colonna di numeri con uno zero iniziale, come 007, resta sempre testo.
5. Digita la cella in cui va la tabella, poi fai clic su **Carica**. Se la tabella coprirebbe celle che contengono dati, JeffCrunch chiede conferma prima di sostituirle. Se non c'è spazio, oppure il foglio è protetto, l'utente viene avvisato e non cambia nulla.

La tabella è un'unica operazione di **Annulla**. Ricorda il file e le tue scelte. Per leggere di nuovo il file, fai clic su una cella della tabella e fai clic su **Aggiorna** nella scheda Dati. **Aggiorna tutto** è il pulsante grande accanto: legge ogni tabella creata con Recupera dati, quindi aggiorna ogni tabella pivot, il tutto come un'unica operazione di Annulla. La tabella cresce o si riduce secondo le righe del file. Le colonne che aggiungi accanto alla tabella restano: una formula riempita verso il basso viene riportata nelle nuove righe, e le righe che non ci sono più nel file vengono tolte anche da lì. Se il file è stato eliminato o non può essere letto, ti viene segnalato e non cambia nulla. Se le colonne del file sono cambiate, ti viene detto quali mancano o sono nuove, e non cambia nulla. Crea di nuovo la tabella con Recupera dati, oppure ripristina le colonne nel file.

Il collegamento al file viene conservato nella tabella, in una cartella di lavoro .xlsx salvata, in una parte che gli altri programmi ignorano. Il collegamento contiene il percorso completo del file su questo computer, quindi chiunque riceva la cartella di lavoro può leggere quel percorso. Per eliminarlo prima di condividere la cartella di lavoro, usa **Ispeziona**, poi **Collegamenti ai file di dati**, quindi **Rimuovi**. Una copia salvata con un altro tipo di file non lo conserva, e **Verifica compatibilità** lo segnala. **Ispeziona** elenca i collegamenti in **Collegamenti ai file di dati** e può rimuoverli. Le tabelle e le loro celle restano.

Il file viene letto con dei limiti: un file fino a 64 MB, 200.000 righe, 256 colonne e 32.767 caratteri in una cella. Un file XML con una dichiarazione di tipo o con entità viene rifiutato. Ogni elemento tagliato da un limite viene segnalato.

## Query e connessioni

**Query e connessioni**, nel gruppo **Recupera dati**, elenca ogni tabella creata con Recupera dati. Ogni riga mostra il nome della query, il file che legge, l'ultima esecuzione, le righe che ha prodotto e se può essere eseguita. Seleziona una riga e fai clic su **Aggiorna** per leggere di nuovo il suo file, oppure fai clic su **Aggiorna tutto** per tutte le query eseguibili. Una query può contenere dei passaggi, come scegliere colonne, filtrare righe, ordinare o cambiare il tipo di una colonna in numero o data. Aggiorna li esegue di nuovo sul file così com'è ora. Se un passaggio non può essere eseguito, ti viene indicato quale passaggio e perché, e la tabella mantiene i suoi vecchi dati. Una query salvata da una versione più recente del programma viene elencata, non può essere eseguita e viene conservata così com'è. Anche una query che non può essere letta viene elencata, e viene segnalato il problema.

Seleziona una riga e fai clic su **Modifica** (oppure fai clic su una cella della tabella e usa **Modifica query** in **Strumenti tabella**) per vedere e cambiare i passaggi. La finestra elenca i passaggi in ordine e mostra le prime 1.000 righe del file dopo il passaggio scelto. Fai clic sull'intestazione di una colonna, oppure premi il tasto Menu su una cella, per aggiungere un passaggio per quella colonna: rimuoverla, scegliere colonne, rinominarla, filtrare righe, ordinare o cambiarne il tipo. **Rinomina passaggio**, **Modifica impostazioni passaggio**, **Elimina passaggio**, **Sposta su** e **Sposta giù** modificano l'elenco; un passaggio che non può essere eseguito spiega il motivo sotto di sé, e i passaggi successivi sono attenuati; le righe mostrate sono quelle dopo l'ultimo passaggio eseguito. **Chiudi e carica** legge di nuovo il file attraverso i passaggi e inserisce le righe nella tabella come un'unica operazione di **Annulla**; **Annulla** non modifica nulla. La finestra chiede conferma prima di leggere un file da una cartella di lavoro aperta, come fa **Aggiorna**.

Una formula, un grafico o un altro intervallo accanto o sotto la tabella di una query legge le celle nella loro posizione, non le righe che la query aveva inizialmente. Quindi, quando un passaggio o un **Aggiorna** cambia il numero delle righe o quali righe sono, la formula legge ciò che si trova in quelle celle in quel momento.

Quando apri una cartella di lavoro creata da qualcun altro, le sue query non vengono lette finché non lo confermi. La prima volta che fai clic su **Aggiorna** o **Aggiorna tutto** per una query di una cartella aperta, una finestra mostra il percorso completo del file che la cartella chiede di leggere. Fai clic su **Leggi il file** solo se ti fidi della provenienza della cartella di lavoro. **Non leggere** lascia tutto come era. Dopo che hai fatto clic su **Leggi il file**, la finestra non chiede più dello stesso file finché non chiudi la cartella. La risposta non viene mai salvata nella cartella di lavoro. Se in **Opzioni > Protezione** hai scelto **Aggiorna**, JeffCrunch ricorda anche la coppia (questa cartella di lavoro e quel file) nelle tue impostazioni, e **Dimentica tutto** lì la cancella. Una query che hai creato tu stesso con **Da file** viene letta senza chiedere.

**Cambia tipo** trasforma una colonna in testo, numero o data. Un numero può avere un separatore decimale e un separatore delle migliaia, come 1.234,5 oppure 1,234.5. Un separatore delle migliaia conta solo tra gruppi di tre cifre, quindi 12,34 non viene letto come 1234. Una data viene letta nell'ordine che scegli, con quattro cifre per l'anno. Anni a due cifre, un numero negativo tra parentesi come (5) e una percentuale come 5% non vengono letti. Il passaggio si ferma, indica il valore e la sua riga, e la tabella mantiene i suoi vecchi dati. I filtri e gli ordinamenti mettono prima i numeri, poi le date scritte come anno-mese-giorno, poi il testo, e le celle vuote alla fine. Un filtro che confronta un numero con un testo o una data non restituisce nulla.

## Modifica collegamenti

Se una cartella di lavoro contiene formule che leggono un'altra cartella di lavoro (come ='[Prezzi.xlsx]Foglio1'!A1), **Modifica collegamenti**, nel gruppo **Recupera dati**, elenca quelle altre cartelle di lavoro, che si chiamano origini. Ogni riga mostra dove si trova l'origine e il suo stato. Finché la cartella di lavoro non viene riaperta con le sue origini, mostra i numeri che il suo file ha memorizzato da esse.

- **Verifica stato** cerca ogni origine su questo computer e indica **Trovata**, oppure indica che non è stata trovata. Un'origine sul web non viene mai scaricata: il suo stato indica **Non aggiornata**; **Aggiorna valori** e **Cambia origine** verso un indirizzo web non cambiano nulla, e vengono mostrati i valori memorizzati nel file. Il collegamento viene mantenuto come era quando salvi.
- **Aggiorna valori** legge l'origine scelta da questo computer e assegna a ogni cella che è solo un riferimento a una delle sue celle il valore che quella cella ha ora. Una cella che fa di più con il valore, come `=[1]Prezzi!A1*2`, mantiene il numero memorizzato nel file, e il messaggio sotto l'elenco indica quante celle sono state aggiornate e quante no. Aggiorna valori è un'unica operazione, quindi **Annulla** ripristina i vecchi valori. I nuovi valori vengono scritti anche nella parte del file dedicata al collegamento quando salvi, così la cartella di lavoro li mostra la volta successiva che viene aperta, anche quando l'origine non è presente.
- **Cambia origine** ti permette di scegliere un altro file per il collegamento selezionato, ad esempio quando la cartella di lavoro è stata spostata. Le formule restano come sono. Il nuovo percorso viene scritto nel file quando salvi, e **Annulla** annulla la modifica.
- **Apri origine** apre l'origine scelta in una nuova finestra, quando può essere trovata.
- **Interrompi collegamento** trasforma ogni cella che legge l'origine scelta nel valore che mostra ora, e un nome che rappresentava una posizione in essa in **#RIF!**. JeffCrunch chiede prima conferma. Interrompi collegamento è un'unica operazione, quindi **Annulla** ripristina formule, nomi e collegamenti finché non salvi la cartella di lavoro. Quando non resta alcun collegamento, il file viene salvato senza le parti che li contenevano.

### Digitare un collegamento a un'altra cartella di lavoro

Puoi digitare il nome di una cartella di lavoro in una formula, come `=[Prezzi.xlsx]Foglio1!A1*10`, oppure con una cartella, come `='Budget/[Prezzi.xlsx]Foglio1'!A1` o `='/home/io/Budget/[Prezzi.xlsx]Foglio1'!A1`. Se quella cartella di lavoro è aperta, la formula la legge. Se non è aperta, JeffCrunch cerca nella cartella di questa cartella di lavoro (o in quella che hai digitato), e non legge nulla finché una finestra non mostra il percorso completo del file e non fai clic su **Leggi il file**. Se fai clic su **Non leggere**, oppure il file non c'è, la formula non viene inserita e un messaggio spiega il motivo. Una cartella di lavoro che non hai ancora salvato non ha una cartella, quindi salvala prima. La risposta viene ricordata nello stesso modo dei collegamenti di una cartella di lavoro aperta (vedi Protezione). Un indirizzo web non viene mai letto, e una cartella di lavoro di un altro computer non viene letta da una formula: per quella usa **Modifica collegamenti**. Una cartella di lavoro aperta da una copia salvata da JeffCrunch dopo un arresto anomalo non legge mai i suoi collegamenti quando si apre; vengono mostrati i valori memorizzati, e **Aggiorna valori** lo fai tu quando vuoi. Solo ciò che digiti tu stesso, in una cella o nel modulo dati, può porre questa domanda: un valore memorizzato in uno scenario, in un controllo modulo o in un elenco non crea mai un collegamento a una cartella di lavoro non aperta, e per questi non viene chiesto né letto nulla. Un indirizzo web, un file di un altro computer e un nome che questo programma non legge (come `CON` oppure un nome che inizia con `\\?\`) non vengono mai letti da una formula, e il messaggio mostra solo l'inizio e la fine di un nome molto lungo.

## Modulo

**Modulo** (nel gruppo **Strumenti dati** e nella casella di ricerca) mostra una riga di un elenco alla volta, come un piccolo modulo. Un elenco è una tabella, oppure un blocco di celle con una riga di nomi in alto e una riga di dati sotto ogni nome. Fai prima clic su una cella qualsiasi dell'elenco.

- Ogni casella corrisponde a una colonna, con l'etichetta del nome nella riga superiore. Digita in una casella per cambiare il valore. Una casella attenuata contiene una formula: il modulo mostra il risultato, e la formula si cambia nel foglio.
- **Trova successivo** e **Trova precedente** vanno alla riga successiva e a quella precedente. Passare a un'altra riga, oppure premere **Invio**, scrive in questa riga quello che hai digitato.
- **Nuovo** mostra un modulo vuoto. Compilalo, poi premi di nuovo **Nuovo**, **Trova successivo** oppure **Chiudi**. La riga viene aggiunta sotto l'ultima riga dell'elenco. Una tabella cresce di una riga. Se una cella sotto l'elenco non è vuota, il modulo lo segnala e non aggiunge nulla.
- **Elimina** rimuove la riga che stai visualizzando, dopo aver chiesto conferma. Le righe sotto salgono. Una tabella mantiene sempre almeno una riga di dati. Una riga nascosta, oppure nascosta da un filtro, non viene mostrata nel modulo, non viene conteggiata e non viene mai eliminata da esso. Se l'elenco è troppo lungo per essere letto per intero, il modulo indica che mostra solo le prime righe.
- **Ripristina** annulla ciò che hai digitato in questa riga, prima di lasciarla.
- **Criteri** ti permette di cercare righe. Digita una condizione in una o più caselle, poi premi **Trova successivo** oppure **Trova precedente**. Una condizione è un valore, come **Ann** (il testo corrisponde all'inizio della parola, e **?** e ***** stanno per lettere), oppure un valore preceduto da un segno: **>100**, **<=5**, **<>0**, **=Oslo**. Una riga deve soddisfare tutte le condizioni digitate. Premi **Modulo** per tornare indietro, oppure **Cancella** per ricominciare. Mentre sono impostati dei criteri, **Trova successivo** e **Trova precedente** saltano le righe che non li soddisfano.
- **Chiudi** scrive la riga e chiude il modulo.

Ogni riga che cambi, aggiungi o elimini è un'operazione, quindi **Annulla** nel foglio la ripristina in un solo passaggio.

## Ordina e filtra

Il gruppo **Ordina e filtra** contiene gli stessi comandi del menu **Ordina e filtra righe** nella scheda Home. Vedi [Ordinare e filtrare](sort-filter).

## Testo in colonne

Usalo quando una colonna contiene più parti di testo che vuoi mettere in colonne separate, come "Rossi, Anna, 31".

1. Seleziona le celle di **una** colonna.
2. Scegli **Testo in colonne** nella scheda **Dati**.
3. Scegli come dividere il testo:
   - **Dividi in corrispondenza di un separatore**: seleziona i segni che si trovano tra le parti: **Tabulazione**, **Punto e virgola**, **Virgola**, **Spazio** oppure **Altro**, dove digiti il tuo segno. **Considera i separatori consecutivi come uno solo** evita che due virgole di seguito creino un pezzo vuoto. **Testo tra virgolette** indica il segno che racchiude un pezzo che non deve essere diviso, come "Lee, Bo". Dentro le virgolette, due segni di seguito valgono per uno.
   - **Dividi in posizioni fisse**: digita le posizioni in cui inizia una nuova colonna, contando i caratteri da 1. Ad esempio, 5, 12 inizia una nuova colonna al quinto e al dodicesimo carattere.
4. Scegli come leggere ogni pezzo: **Generale** legge numeri e date come se li avessi digitati, mentre **Testo** mantiene ogni pezzo così com'è, quindi "007" resta "007".
   Per trattare un pezzo in modo diverso, digita il suo numero in **Pezzo** e scegli come leggerlo: **Come sopra**, **Come digitato**, **Testo**, una data scritta come **mese, giorno, anno**, **giorno, mese, anno** oppure **anno, mese, giorno**, oppure **Escludi**, che non mette quel pezzo da nessuna parte. Il primo pezzo è il numero 1. Un pezzo data può avere il mese come nome (**5 mar 2024**, **5 marzo 2024**), in inglese o nella tua lingua, può essere separato da /, -, un punto, una virgola o spazi, e può essere seguito da un orario (**10:30**, **10:30:45** oppure **10:30 PM**). Un pezzo che non è una data nell'ordine scelto (un mese 13, un giorno che non esiste, un anno che non ha due o quattro cifre, oppure un orario senza senso) viene mantenuto come testo, così come è stato digitato; non viene mai letto in un altro ordine.
5. In **Inserisci le parti a partire da** digita la prima cella per i pezzi. Inizia dalla prima cella selezionata.
6. La casella sotto le scelte mostra le prime righe divise come hai scelto. Premi **OK**.

I pezzi vanno nelle celle a destra della prima cella e sostituiscono ciò che vi si trovava. Testo in colonne è un'operazione che puoi annullare.

## Rimuovi duplicati

Usalo per conservare solo la prima di ogni gruppo di righe ripetute.

1. Seleziona le celle dell'elenco, oppure una cella al suo interno. JeffCrunch prende l'intero blocco di dati attorno a una singola cella.
2. Scegli **Rimuovi duplicati**.
3. Seleziona **I miei dati hanno una riga di intestazione** se la prima riga contiene i nomi. Quella riga resta e non viene confrontata.
4. Seleziona le colonne che devono coincidere perché due righe siano considerate ripetute. Due righe sono ripetute solo quando ogni colonna selezionata è uguale. Lettere maiuscole e minuscole sono considerate uguali, e una formula conta come il valore che restituisce.
5. Premi **OK**. La finestra indica quante righe sono state rimosse e quante ne restano.

Le righe sotto una riga rimossa salgono all'interno delle celle selezionate, con i loro formati e le loro formule. Le celle sotto la selezione non si spostano. Le righe vuote lasciate in fondo alla selezione vengono svuotate. Rimuovi duplicati è un'operazione che puoi annullare.

## Cerca obiettivo

Usalo quando conosci il risultato che vuoi, ma non il numero che lo produce. Ad esempio, una cella di pagamento contiene una formula che usa un tasso di interesse, e vuoi che il pagamento sia 500. Cerca obiettivo prova dei numeri nella cella del tasso finché il pagamento non è 500.

1. Scegli **Cerca obiettivo** nella scheda **Dati**.
2. In **Cella con la formula**, digita la cella che contiene la formula, come B3. Inizia dalla cella selezionata.
3. In **Valore desiderato** digita il risultato che vuoi che la formula dia.
4. In **Cella da modificare** digita la cella che Cerca obiettivo può cambiare, come B1. Deve contenere un numero, non una formula.
5. Premi **OK**.

Se Cerca obiettivo trova un numero, questo resta nella cella da modificare, e la barra di stato indica quale sia. Se non lo trova, non cambia nulla e ti viene segnalato. Prova un numero di partenza diverso nella cella da modificare, e verifica che la formula usi davvero quella cella. Cerca obiettivo è un'operazione che puoi annullare.

## Gestione scenari

Uno scenario è un insieme di valori con un nome per alcune celle. Usa gli scenari per provare ipotesi del tipo "cosa succede se" su un solo foglio. Ad esempio, conserva uno scenario "Vendite basse" e uno "Vendite alte" per le stesse celle di input, e mostra quello che vuoi esaminare.

1. Scegli **Gestione scenari** nella scheda **Dati**.
2. Premi **Aggiungi**. Digita un nome, come Vendite alte. In **Celle da modificare** digita le celle che lo scenario imposta, come B1:B3 oppure D5. Uno scenario può cambiare fino a 32 celle. Le celle che hai selezionato vengono compilate per te. Ogni cella parte dal valore che ha ora. Digita nella tabella il valore che questo scenario deve usare, poi premi **OK**.
3. Scegli uno scenario nell'elenco e premi **Mostra** per mettere i suoi valori nelle celle. Un doppio clic sul nome fa lo stesso. Premi **Modifica** per cambiarne il nome, il commento o i valori. Premi **Elimina** per rimuoverlo.

Mostra, Aggiungi, Modifica ed Elimina sono ciascuno un'operazione che puoi annullare.

**Riepilogo** affianca tutti gli scenari in un nuovo foglio chiamato Riepilogo scenari. Chiede le celle del risultato, cioè le celle che vuoi confrontare, come il totale in B10. Per ogni scenario, il riepilogo mostra i valori delle celle modificate e ciò che restituiscono le celle del risultato, calcolate con i valori di quello scenario. Una colonna chiamata Valori correnti mostra come erano le celle quando hai creato il riepilogo. Le tue celle restano come erano.

Gli scenari sono salvati nella cartella di lavoro. Una cartella creata da un altro programma mantiene i suoi scenari, e qui li vedi. Una copia salvata come file .xls meno recente oppure come .ods non li conserva, e il salvataggio te lo segnala.

## Subtotale

Usalo per inserire una riga di totali sotto ogni gruppo di righe che hanno la stessa voce in una colonna, e un totale generale in fondo. L'elenco deve avere una riga di intestazione e dovrebbe essere ordinato secondo la colonna per cui raggruppi, in modo che le voci uguali siano vicine.

1. Seleziona una cella dell'elenco.
2. Scegli **Subtotale** nel gruppo **Struttura** della scheda **Dati**.
3. In **A ogni variazione di** scegli la colonna che raggruppa le righe, ad esempio Regione.
4. In **Usa la funzione** scegli cosa calcolare: **Somma**, **Conteggio**, **Media**, **Max**, **Min** e altre.
5. In **Aggiungi subtotale a** seleziona ogni colonna da totalizzare.
6. Lascia selezionato **Sostituisci i subtotali correnti** per sostituire i subtotali già presenti.
7. **Riepilogo sotto i dati** parte da come la struttura del foglio lo prevede. Lascialo selezionato per mettere ogni riga di totale sotto il suo gruppo, oppure deseleziona per mettere ogni riga di totale sopra il suo gruppo, con il totale generale in alto. Premi **OK**.

Ogni riga di totale riporta "Totale Est" (o la voce a cui si riferisce) e contiene una formula SUBTOTALE, quindi non conteggia le altre righe di totale. Le righe di ogni gruppo sono raggruppate, quindi puoi usare i pulsanti 1, 2 e 3 accanto alle righe per mostrare solo i totali. Per eliminare i totali, apri di nuovo **Subtotale** e premi **Rimuovi tutto**. Se i totali sono finiti dall'altro lato di un foglio che aveva già i suoi gruppi, la barra di stato indica che quei gruppi ora hanno le righe di riepilogo su quel lato, e Rimuovi tutto riporta il lato com'era prima del primo subtotale, a meno che tu non l'abbia cambiato da solo in seguito. Quando i totali sono sopra, i pulsanti della struttura si trovano sulle righe di totale, quindi un pulsante più o meno accanto a "Totale Est" mostra o nasconde le righe di Est sotto di esso. Se deselezioni **Sostituisci i subtotali correnti**, i nuovi totali devono stare sullo stesso lato di quelli già presenti. Altrimenti non cambia nulla, e un messaggio lo indica. Aggiungere o rimuovere subtotali è un'operazione che puoi annullare.

## Filtro avanzato

I pulsanti del filtro scelgono le righe una colonna alla volta. **Avanzato** (nel gruppo **Ordina e filtra**) ti permette di scrivere le condizioni nel foglio, così possono essere lunghe quanto serve.

1. Accanto all'elenco, copia le intestazioni delle colonne che vuoi verificare in una riga di celle vuote.
2. Sotto ogni intestazione scrivi una condizione. Le condizioni nella **stessa riga** devono essere tutte vere (questo è "e"). Le condizioni in **righe diverse** sono alternative: una riga dell'elenco deve soddisfare solo una di quelle righe (questo è "o").
3. Scegli **Avanzato**. Verifica che **Intervallo elenco** sia l'elenco con la sua riga di intestazione, e digita nelle **Intervallo condizioni** le celle delle tue intestazioni e condizioni.
4. Scegli **Nascondi le altre righe nell'elenco**, oppure **Copia le righe in un'altra posizione** e digita la prima cella del punto di destinazione, come H1. Seleziona **Escludi le righe che ripetono una precedente** per copiarne solo una per ciascuna.
5. Premi **OK**.

Come scrivere una condizione:

- Una parola, come **An**, sceglie il testo che inizia con quella parola. Lettere maiuscole e minuscole sono considerate uguali. **?** sta per un carattere qualsiasi e ***** per una sequenza di caratteri qualsiasi.
- Un numero sceglie le celle uguali ad esso.
- **=Ann** sceglie il testo esattamente uguale a Ann. **=** da solo sceglie le celle vuote.
- **>**, **>=**, **<**, **<=** e **<>** (diverso) prima di un numero o di una parola fanno un confronto, come **>25**. **<>** da solo sceglie le celle non vuote.

Una riga di condizioni senza nulla dentro sceglie tutte le righe. Per mostrare di nuovo le righe nascoste, scegli **Cancella**. La copia viene creata subito e non cambia quando cambia l'elenco. Filtro avanzato è un'operazione che puoi annullare.

## Convalida dati

Usala per stabilire che cosa si può digitare in alcune celle, così un inserimento errato viene bloccato o messo in discussione.

1. Seleziona le celle.
2. Scegli **Convalida dati** nel gruppo **Strumenti dati** della scheda **Dati**.
3. Nella scheda **Impostazioni**, scegli cosa **Consentire**: **Qualsiasi valore** (nessuna regola), **Numero intero**, **Decimale**, **Elenco**, **Data**, **Ora**, **Lunghezza testo** oppure **Personalizzata**.
4. Per un numero, una data, un orario o una lunghezza del testo, scegli **Dati** (**compreso tra**, **non compreso tra**, **uguale a** e così via) e digita i limiti. Un limite può essere un valore oppure una formula che inizia con =.
5. Per un **Elenco**, digita le scelte separate da virgole, come Rosso,Verde,Blu, oppure digita un intervallo di celle dopo =, come =$A$1:$A$5. La cella mostra poi una freccia con le scelte. Deseleziona **Elenco a discesa nella cella** per nascondere la freccia.
6. Per **Personalizzata**, digita una formula che inizia con =. L'inserimento è consentito quando la formula è vera.
7. **Ignora spazi vuoti** lascia passare una cella vuota.

Nella scheda **Messaggio di input**, seleziona la casella e scrivi un titolo e un messaggio. Compaiono accanto alla cella ogni volta che è selezionata.

Nella scheda **Avviso di errore** scegli cosa succede a un inserimento non consentito. **Arresta** lo rifiuta. **Avviso** chiede se mantenerlo. **Informazioni** lo segnala all'utente e lo mantiene. Scrivi un titolo e un messaggio per l'avviso.

**Cerchia dati non validi** (accanto a **Convalida dati**) disegna un ovale rosso intorno a ogni cella del foglio il cui valore non è consentito dalla sua regola, come un numero che c'era prima della regola, oppure il risultato di una formula. Un messaggio indica se ogni cella è corretta. Una cella che correggi perde il suo ovale. **Cancella cerchi di convalida** elimina tutti gli ovali.

**Cancella tutto** rimuove le regole dalle celle selezionate. La nuova regola sostituisce eventuali regole già presenti nelle celle selezionate; le altre celle conservano le loro. Modificare le regole è un'operazione che puoi annullare, e le regole vengono salvate nel file.

## Consolida

Usalo per unire intervalli simili, come la stessa tabella di più fogli, in un'unica tabella.

1. Scegli **Consolida** nel gruppo **Strumenti dati** della scheda **Dati**.
2. Scegli la **Funzione** con cui combinare, come **Somma** o **Media**.
3. Digita un intervallo nella casella e premi **Aggiungi**. Usa **Foglio2!A1:C10** per un intervallo su un altro foglio. Aggiungi ogni intervallo che vuoi combinare. Seleziona un intervallo nell'elenco e premi **Elimina** per toglierlo.
4. Se gli intervalli hanno dei nomi nella prima riga, seleziona **La riga superiore contiene i nomi delle colonne**. Se hanno dei nomi nella prima colonna, seleziona **La colonna sinistra contiene i nomi delle righe**.
5. In **Inserisci il risultato in** digita la prima cella del risultato.
6. Seleziona **Crea collegamenti ai dati di origine** se ogni risultato deve essere una formula che legge le sue celle di origine, così cambia quando cambiano quelle. Senza questa opzione, i risultati sono semplici numeri.
7. Premi **OK**.

Se non selezioni alcun nome, viene combinata la cella nella stessa posizione in ogni intervallo (la prima cella di ogni intervallo, poi la seconda, e così via). Se selezioni i nomi, vengono combinate le celle con gli stessi nomi, ovunque si trovino in ogni intervallo, e un nome presente solo in alcuni intervalli ottiene comunque una riga o una colonna. Consolida è un'operazione che puoi annullare.

## Foglio di previsione

Foglio di previsione crea un nuovo foglio con una tabella e un grafico di valori futuri, calcolati a partire da una sequenza temporale e da una serie di valori. Individua la tendenza e la stagionalità ripetitiva dei valori, e aggiunge una fascia entro cui i valori futuri probabilmente rimarranno.

1. Seleziona la sequenza temporale e i valori, due colonne affiancate (la sequenza temporale per prima). La sequenza temporale è composta da date o numeri a distanza uniforme, come ogni mese o ogni 5 unità. Una prima riga di nomi viene esclusa.
2. Scegli **Foglio di previsione** nel gruppo **Previsione** della scheda **Dati**.
3. Un'immagine mostra la previsione e cambia quando modifichi le scelte. Scegli **Grafico a linee** o **Grafico a colonne**.
4. Imposta le scelte:
   - **Intervallo sequenza temporale** e **Intervallo valori** sono le celle da leggere. Scrivi qui altre celle se la selezione era sbagliata.
   - **Inizio previsione** è vuoto per iniziare dopo l'ultimo punto. Una data o un numero prima dell'ultimo punto fa iniziare la previsione da lì e usa solo i punti precedenti, così puoi confrontare la previsione con ciò che è accaduto.
   - **Fine previsione** è l'ultimo momento da prevedere. Si possono prevedere al massimo 10.000 punti.
   - **Intervallo di confidenza** indica quanto è sicura la fascia, inizialmente 95%.
   - **Stagionalità** viene trovata osservando i valori, oppure puoi impostare la lunghezza della stagione in punti, o scegliere nessuna. I valori devono contenere due stagioni complete.
   - **Riempi i punti mancanti con** indica che cosa riceve un momento senza valore: una retta tra i vicini, oppure zero.
   - **Aggrega i duplicati usando** indica come vengono combinati i valori allo stesso momento: Media, Conteggio, CountA, Max, Mediana, Min o Somma.
   - **Includi statistiche di previsione** aggiunge una tabella con Alfa, Beta, Gamma, MASE, SMAPE, MAE e RMSE, che indicano quanto bene la previsione si adatta ai valori.
5. Se qualcosa non va, la finestra lo spiega con parole semplici (passaggi non uguali, pochi punti, testo nei valori), e **Crea** resta disattivato.
6. Premi **Crea**.

Il nuovo foglio viene inserito prima di quello su cui ti trovavi. La sua tabella ha le colonne Sequenza temporale, Valori, Previsione, Limite di confidenza inferiore e Limite di confidenza superiore. La Previsione e i limiti sono formule che usano `PREVISIONE.ETS` e `PREVISIONE.ETS.CONFINT` sulle colonne Sequenza temporale e Valori della tabella stessa, quindi vengono ricalcolate quando cambi un valore. Il grafico mostra i valori, la previsione e la fascia. Foglio di previsione è un'operazione che puoi annullare.

I numeri possono differire di qualche punto percentuale da quelli di altri programmi di fogli di calcolo, che usano un proprio metodo per adattare il lisciamento; una previsione che un file contiene già mantiene i valori memorizzati nel file finché non cambiano i dati da cui legge.

Un file con più di 1.000.000 di punti non viene elaborato.
