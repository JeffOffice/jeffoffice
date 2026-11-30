# Strumenti dati

<!-- keywords: previsione foglio, previsione, valori futuri, intervallo di confidenza, stagionalità, tendenza, livellamento, maschera, modulo dati, inserimento dati, record, nuovo record, trova successivo, trova precedente, criteri, gestione scenari, scenari, analisi what-if, e se, riepilogo scenari, dati, scheda dati, testo in colonne, dividi, separatore, virgola, tabulazione, larghezza fissa, rimuovi duplicati, ricerca obiettivo, subtotale, totali, filtro avanzato, condizioni, convalida dati, cerchia dati non validi, ovale rosso, cancella cerchi di convalida, consolida, unisci intervalli, consenti, elenco, discesa, messaggio di input, avviso di errore, righe ripetute, univoci, file di testo, csv, da testo, colonne, delimitatore, virgolette, modifica collegamenti, aggiorna valori, cambia origine, collegamenti, esterni, origine, interrompi collegamento, verifica stato, apri origine -->

La scheda **Dati** contiene gli strumenti che lavorano su un elenco di valori: recuperare testo da un file, ordinare un elenco, dividere il testo in colonne ed eliminare le righe ripetute.

## Da testo/CSV

**Da testo/CSV** apre un file di testo (.csv, .tsv o .txt). È lo stesso comando **Apri file di testo** della scheda **File**. JeffCrunch chiede come il file è suddiviso in colonne e che cosa contiene ciascuna colonna, poi lo mostra come nuova cartella di lavoro. La stessa finestra si apre quando apri un file di testo o usi **Incolla importazione testo**.

La finestra stima il contenuto di ciascuna colonna dalle prime 200 righe del file e mostra la stima nella casella sopra la colonna. Puoi modificare qualsiasi colonna prima di aprire il file. Un tipo che modifichi non viene mai sostituito da un'ipotesi successiva, anche se in seguito cambi il separatore. La stima fa solo tre cose a una colonna: lascia la colonna **Come digitato**, che è il modo in cui viene letto un file quando non si fa alcuna ipotesi; la rende **Testo** per proteggerla; oppure la rende una data, nell'ordine che i valori confermano. Valgono queste regole:

- Una colonna resta **Come digitato** quando Come digitato legge correttamente i suoi valori: numeri, vero e falso, orari, date scritte con i nomi dei mesi, numeri con segno come -5 e +3, parole e numeri di versione come 1.13.2. Modificarli peggiorerebbe la lettura.
- Una colonna è una **data** solo quando ogni valore contiene un anno di quattro cifre (oppure è una data completa come 2024-05-13) e viene letto come data in un solo ordine (mese, giorno, anno; giorno, mese, anno; oppure anno, mese, giorno). Le sue date vengono mostrate come vengono mostrate le date digitate. Quando più di un ordine va bene per tutti i valori, come 05/06/2024, la colonna resta **Testo**, la finestra la elenca e puoi scegliere l'ordine dalla sua casella.
- I valori con tre numeri e senza anno di quattro cifre, come 1.13.2 o 13.05.24, non vengono mai trasformati in date dalla stima. Se Come digitato li lascerebbe come testo, la colonna resta Come digitato; se Come digitato li trasformerebbe in date, la colonna diventa **Testo**. In entrambi i casi la finestra elenca una colonna che potrebbe contenere date con anni a due cifre, così puoi scegliere l'ordine.
- Una colonna è **Testo** quando un valore inizia con uno zero seguito da altre cifre, ha più di 15 cifre, contiene un segno più prima di sette o più cifre (un numero di telefono), oppure quando un esponente come 1E5 si trova accanto ad altri valori.
- Un valore che inizia con il segno uguale è affidato alla casella **Leggi formule**. Quando la casella è selezionata, la colonna resta Come digitato, così il valore viene letto come formula. Quando non è selezionata, la colonna è **Testo**.
- Seleziona **La prima riga contiene i nomi delle colonne** e la prima riga non viene usata per la stima. La finestra la seleziona quando la prima riga è testo sopra numeri o date.
- Le colonne dopo le prime 100 vengono importate come testo.

Vengono esaminate solo le prime 200 righe, quindi un valore più in basso può essere una sorpresa. In una colonna di date, un valore più in basso che non è una data nell'ordine scelto viene importato come testo, mai come data sbagliata. In una colonna Testo, ogni valore viene importato come scritto. In una colonna Come digitato, un valore più in basso viene letto come Come digitato lo legge in qualunque altro punto.

**Incolla importazione testo** inserisce il testo come se lo avessi digitato, usando i separatori decimali e delle migliaia impostati nelle tue opzioni. Per questo la sua finestra non ha caselle per tali separatori, e la stima legge il testo allo stesso modo dell'incollatura. La finestra di un file li ha.

## Da file

**Da file**, nel gruppo **Recupera dati**, carica le righe di un file JSON, di un file XML o di un'altra cartella di lavoro come tabella. È possibile caricare solo un file presente su questo computer. Un indirizzo web o un file su un altro computer vengono rifiutati.

1. Fai clic su **Da file**, poi su **Sfoglia** e scegli il file. Subito compaiono le prime righe, con il tipo che JeffCrunch ha riconosciuto per ciascuna colonna dalle prime righe: numero, data, vero o falso, oppure testo. Il file viene controllato per intero al caricamento, quindi una colonna può diventare testo. Nel foglio non cambia nulla finché non fai clic su **Carica**.
2. Quando il file contiene più di un elenco, scegli quello da caricare. In un file JSON è un elenco di elementi con valori con nome, come `$.items`. In un file XML è un elemento che si ripete, come `/feed/entry`. In una cartella di lavoro è un foglio, una tabella o un intervallo con nome.
3. Un elemento JSON dentro un altro elemento diventa una colonna chiamata `esterno.interno`, fino a quattro livelli. Un elenco di valori semplici viene unito in una sola cella (i primi 10.000 valori), oppure distribuito su più colonne (le prime 16), a tua scelta. In XML, gli attributi e gli elementi figli diventano colonne. Due valori diversi non condividono mai una colonna: quando due avrebbero lo stesso nome, al secondo viene aggiunto un numero oppure, in XML, il suo prefisso, e una nota lo segnala. Un nome ripetuto all'interno di un elemento JSON mantiene l'ultimo valore, e una nota lo segnala. Un numero troppo grande o troppo piccolo per una cella viene mantenuto come testo, così come scritto, e un carattere che non può essere letto viene mostrato con un segno sostitutivo; entrambi i casi sono segnalati nelle note.
4. Seleziona **Carica ogni colonna come testo** per mantenere ogni valore come è scritto. Una colonna di numeri con uno zero iniziale, come 007, viene sempre mantenuta come testo.
5. Digita la cella in cui inserire la tabella, poi fai clic su **Carica**. Se la tabella occuperebbe celle che contengono dati, JeffCrunch chiede conferma prima di sostituirli. Se non c'è spazio, oppure il foglio è protetto, viene segnalato e non cambia nulla.

La tabella è un passaggio di **Annulla**. Ricorda il file e le tue scelte. Per leggere di nuovo il file, fai clic su una cella della tabella e fai clic su **Aggiorna** nella scheda **Dati**. **Aggiorna tutto** è il pulsante grande accanto: legge ogni tabella creata con Da file, poi aggiorna ogni tabella pivot, il tutto come un unico passaggio di **Annulla**. La tabella cresce o si riduce secondo le righe del file. Le colonne che hai aggiunto accanto alla tabella restano: una formula riempita verso il basso viene riportata nelle nuove righe, e le righe che non esistono più nel file vengono eliminate anche da esse. Se il file non esiste più o non può essere letto, viene segnalato e non cambia nulla. Se le colonne del file sono cambiate, viene indicato quali mancano o sono nuove, e non cambia nulla. Crea di nuovo la tabella con Da file, oppure ripristina le colonne nel file.

Il collegamento al file viene conservato nella tabella, in una cartella di lavoro `.xlsx` salvata, in una parte che gli altri programmi ignorano. Il collegamento contiene il percorso completo del file su questo computer, quindi chiunque riceva la cartella di lavoro può leggere quel percorso. Per eliminarlo prima di condividere la cartella di lavoro, usa **Ispeziona**, poi **Collegamenti a file di dati**, quindi **Rimuovi**. Una copia salvata come un altro tipo di file non lo conserva, e **Verifica compatibilità** lo segnala. **Ispeziona** elenca i collegamenti in **Collegamenti a file di dati** e può rimuoverli. Le tabelle e le loro celle restano.

## Query e connessioni

**Query e connessioni**, nel gruppo **Recupera dati**, elenca ogni tabella creata con Da file. Ogni riga mostra il nome della query, il file che legge, quando è stata eseguita l'ultima volta, le righe che ha prodotto e se può essere eseguita. Seleziona una riga e fai clic su **Aggiorna** per leggere di nuovo il suo file, oppure fai clic su **Aggiorna tutto** per tutte le query che possono essere eseguite. Una query può contenere passaggi, come la scelta delle colonne, il filtro delle righe, l'ordinamento o la conversione di una colonna in numero o data. Aggiorna li esegue di nuovo sul file così com'è ora. Se un passaggio non può essere eseguito, viene indicato quale passaggio e perché, e la tabella mantiene i dati precedenti. Una query salvata da una versione più recente del programma viene elencata, non può essere eseguita e viene salvata così com'è. Anche una query che non può essere letta viene elencata, con l'indicazione del problema.

Seleziona una riga e fai clic su **Modifica** (oppure fai clic su una cella della tabella e usa **Modifica query** in **Strumenti tabella**) per vedere e cambiare i passaggi. La finestra elenca i passaggi in ordine e mostra le prime 1.000 righe del file dopo il passaggio selezionato. Fai clic sull'intestazione di una colonna, oppure premi il tasto Menu su una cella, per aggiungere un passaggio per quella colonna: rimuoverla, scegliere le colonne, rinominarla, filtrare le righe, ordinarle o cambiarne il tipo. **Rinomina passaggio**, **Modifica impostazioni passaggio**, **Elimina passaggio**, **Sposta su** e **Sposta giù** modificano l'elenco; un passaggio che non può essere eseguito indica il motivo sotto di sé, e i passaggi successivi vengono attenuati; le righe mostrate sono quelle dopo l'ultimo passaggio eseguito. **Chiudi e carica** legge di nuovo il file attraverso i passaggi e inserisce le righe nella tabella come un unico passaggio di **Annulla**; **Annulla** non cambia nulla. La finestra chiede conferma prima di leggere un file da una cartella di lavoro aperta, come fa **Aggiorna**.

Una formula, un grafico o un altro intervallo accanto o sotto la tabella di una query legge le celle nella loro posizione, non le righe che la query aveva inizialmente. Quindi, dopo un passaggio o un **Aggiorna** che cambiano il numero di righe o quali righe sono, legge ciò che si trova in quelle celle in quel momento.

Quando apri una cartella di lavoro creata da qualcun altro, le sue query non vengono lette finché non lo dici tu. La prima volta che fai clic su **Aggiorna** o **Aggiorna tutto** per una query di una cartella di lavoro aperta, una casella mostra il percorso completo del file che la cartella chiede di leggere. Fai clic su **Leggi il file** solo se ti fidi della provenienza della cartella di lavoro. **Non leggere** lascia tutto com'era. Dopo aver fatto clic su **Leggi il file**, la finestra non chiede di nuovo informazioni sullo stesso file finché non chiudi la cartella di lavoro. La risposta non viene mai salvata nella cartella di lavoro. Se in **Opzioni > Protezione** hai scelto **Aggiornali**, JeffCrunch ricorda anche la coppia (questa cartella di lavoro e quel file) nelle tue impostazioni, e **Dimentica tutto** le cancella. Una query creata da te con **Da file** viene letta senza chiedere.

**Cambia tipo** trasforma una colonna in testo, numero o data. Un numero può avere il separatore decimale e il separatore delle migliaia, come 1.234,5 oppure 1,234.5. Il separatore delle migliaia viene riconosciuto solo tra gruppi di tre cifre, quindi 12,34 non viene letto come 1234. Una data viene letta nell'ordine che scegli, con anno a quattro cifre. Anni a due cifre, numeri negativi tra parentesi come (5) e percentuali come 5% non vengono letti. Il passaggio si interrompe, indica il valore e la sua riga, e la tabella mantiene i dati precedenti. Filtri e ordinamenti mettono prima i numeri, poi le date scritte come anno-mese-giorno, poi il testo, e le celle vuote alla fine. Un filtro che confronta un numero con un testo o una data non restituisce nulla.

## Modifica collegamenti

Se una cartella di lavoro contiene formule che leggono un'altra cartella di lavoro (come ='[Prezzi.xlsx]Foglio1'!A1), **Modifica collegamenti**, nel gruppo **Recupera dati**, elenca le altre cartelle di lavoro, chiamate origini. Ogni riga mostra dove si trova l'origine e il suo stato. Finché la cartella di lavoro non viene riaperta con le sue origini, mostra i numeri che il suo file ha memorizzato da esse.

- **Verifica stato** cerca ogni origine su questo computer e indica **Trovata**, oppure che non è stata trovata. Un'origine sul web non viene mai recuperata: il suo stato è **Non aggiornata**, **Aggiorna valori** e **Cambia origine** verso un indirizzo web non cambiano nulla, e vengono mostrati i valori memorizzati nel file. Il collegamento viene mantenuto così com'era al salvataggio.
- **Aggiorna valori** legge l'origine scelta da questo computer e assegna a ogni cella che è solo un riferimento a una delle sue celle il valore che quella cella ha ora. Una cella che fa altro con il valore, come `=[1]Prezzi!A1*2`, mantiene il numero memorizzato nel suo file, e il messaggio sotto l'elenco indica quante celle sono state aggiornate e quante no. Aggiorna valori è un unico passaggio, quindi **Annulla** ripristina i valori precedenti. I nuovi valori vengono anche scritti nella parte del collegamento all'interno del file al salvataggio, così la cartella di lavoro li mostra la volta successiva che viene aperta, anche se l'origine non è presente.
- **Cambia origine** ti permette di scegliere un altro file per il collegamento selezionato, ad esempio quando la cartella di lavoro è stata spostata. Le formule restano come sono. Il nuovo percorso viene scritto nel file al salvataggio, e **Annulla** annulla la modifica.
- **Apri origine** apre l'origine scelta in una nuova finestra, quando può essere trovata.
- **Interrompi collegamento** trasforma ogni cella che legge l'origine scelta nel valore che mostra ora, e un nome che indicava un punto al suo interno in **#RIF!**. JeffCrunch chiede prima conferma. Interrompi collegamento è un unico passaggio, quindi **Annulla** ripristina formule, nomi e collegamenti, fino al salvataggio della cartella di lavoro. Quando non rimane alcun collegamento, il file viene salvato senza le parti che li contenevano.

## Maschera

**Maschera** (nel gruppo **Strumenti dati** e nella casella di ricerca) mostra una riga alla volta di un elenco, come una piccola maschera. Un elenco è una tabella, oppure un intervallo di celle con una riga di nomi in alto e una riga di dati sotto ogni nome. Fai prima clic su una cella qualsiasi dell'elenco.

- Ogni casella corrisponde a una colonna ed è etichettata con il nome della riga superiore. Digita in una casella per cambiare il valore. Una casella in grigio contiene una formula: la maschera mostra il risultato, e la formula si modifica nel foglio.
- **Trova successivo** e **Trova precedente** vanno alla riga successiva e a quella precedente. Passare a un'altra riga, oppure premere **Invio**, scrive ciò che hai digitato in questa riga.
- **Nuovo** mostra una maschera vuota. Compilala, poi premi di nuovo **Nuovo**, **Trova successivo** o **Chiudi**. La riga viene aggiunta sotto l'ultima riga dell'elenco. Una tabella cresce di una riga. Se una cella sotto l'elenco non è vuota, la maschera lo segnala e non aggiunge nulla.
- **Elimina** rimuove la riga che stai visualizzando, dopo aver chiesto conferma. Le righe sotto di essa salgono. Una tabella mantiene sempre almeno una riga di dati. Una riga nascosta, oppure nascosta da un filtro, non viene mostrata nella maschera, non viene conteggiata e non viene mai eliminata da essa. Se l'elenco è troppo lungo per essere letto per intero, la maschera indica che mostra solo le prime righe.
- **Ripristina** annulla ciò che hai digitato in questa riga, prima di lasciarla.
- **Criteri** ti permette di cercare righe. Digita una condizione in una o più caselle, poi premi **Trova successivo** o **Trova precedente**. Una condizione è un valore, come **Ann** (il testo corrisponde all'inizio della parola, e **?** e ***** indicano lettere), oppure un valore preceduto da un segno: **>100**, **<=5**, **<>0**, **=Oslo**. Una riga deve soddisfare tutte le condizioni che digiti. Premi **Maschera** per tornare indietro, oppure **Cancella** per ricominciare. Mentre i criteri sono impostati, **Trova successivo** e **Trova precedente** saltano le righe che non li soddisfano.
- **Chiudi** scrive la riga e chiude la maschera.

Ogni riga che modifichi, aggiungi o elimini è un passaggio, quindi **Annulla** nel foglio la ripristina in una sola volta.

## Ordina e filtra

Il gruppo **Ordina e filtra** contiene gli stessi comandi del menu **Ordina e filtra** nella scheda Home. Vedi [Ordinamento e filtro](sort-filter).

## Testo in colonne

Usa questo comando quando una colonna contiene più parti di testo che vuoi in colonne separate, come "Rossi, Anna, 31".

1. Seleziona le celle di **una** colonna.
2. Scegli **Testo in colonne** nella scheda **Dati**.
3. Scegli come dividere il testo:
   - **Dividi in corrispondenza di un separatore**: seleziona i segni che si trovano tra le parti: **Tabulazione**, **Punto e virgola**, **Virgola**, **Spazio** oppure **Altro**, dove digiti il segno che preferisci. **Considera separatori consecutivi come uno solo** evita che due virgole di seguito creino una parte vuota. **Virgolette di testo** indica il segno che racchiude una parte che non deve essere divisa, come "Lee, Bo". Dentro le virgolette, due segni di seguito indicano un solo segno.
   - **Dividi in posizioni fisse**: digita le posizioni in cui inizia una nuova colonna, contando i caratteri da 1. Ad esempio, 5, 12 inizia una nuova colonna al quinto e al dodicesimo carattere.
4. Scegli che cosa è ogni parte: **Generale** legge numeri e date come se li avessi digitati, e **Testo** mantiene ogni parte così com'è, quindi "007" resta "007".
   Per trattare diversamente una parte, digita il suo numero in **Parte** e scegli come leggerla: **Uguale a quella sopra**, **Come digitato**, **Testo**, una data scritta come **mese, giorno, anno**, **giorno, mese, anno**, oppure **anno, mese, giorno**, oppure **Escludi**, che non colloca quella parte da nessuna parte. La prima parte è la 1. Una parte data può avere il mese come nome (**5 mar 2024**, **5 marzo 2024**) in inglese o nella tua lingua, può essere separata da /, -, un punto, una virgola o spazi, e può essere seguita da un orario (**10:30**, **10:30:45**, oppure **10:30 PM**). Una parte che non è una data nell'ordine scelto (un mese 13, un giorno che non esiste, un anno che non ha due o quattro cifre, oppure un orario senza senso) viene mantenuta come testo, così come è stata digitata; non viene mai letta in un altro ordine.
5. In **Inserisci le parti a partire da**, digita la prima cella per le parti. Inizialmente è la prima cella selezionata.
6. La casella sotto le opzioni mostra le prime righe divise nel modo scelto. Premi **OK**.

Le parti vanno nelle celle a destra della prima cella, e sostituiscono ciò che vi si trovava. Testo in colonne è un passaggio che puoi annullare.

## Rimuovi duplicati

Usalo per conservare solo la prima di ogni gruppo di righe ripetute.

1. Seleziona le celle dell'elenco, oppure una cella al suo interno. JeffCrunch prende l'intero blocco di dati intorno a una singola cella.
2. Scegli **Rimuovi duplicati**.
3. Seleziona **I miei dati hanno una riga di intestazione** se la prima riga contiene i nomi. Quella riga resta e non viene confrontata.
4. Seleziona le colonne che devono coincidere perché due righe siano considerate ripetute. Due righe sono ripetute solo quando tutte le colonne selezionate sono uguali. Lettere maiuscole e minuscole sono considerate uguali, e una formula conta come il valore che restituisce.
5. Premi **OK**. La finestra indica quante righe sono state rimosse e quante ne restano.

Le righe sotto una riga rimossa salgono all'interno delle celle selezionate, con i loro formati e le loro formule. Le celle sotto la selezione non si spostano. Le righe vuote lasciate in fondo alla selezione vengono svuotate. Rimuovi duplicati è un passaggio che puoi annullare.

## Ricerca obiettivo

Usalo quando conosci il risultato che vuoi ma non il numero che lo produce. Ad esempio, una cella con il pagamento contiene una formula che usa un tasso di interesse, e vuoi che il pagamento sia 500. Ricerca obiettivo prova dei numeri nella cella del tasso finché il pagamento non è 500.

1. Scegli **Ricerca obiettivo** nella scheda **Dati**.
2. In **Cella con la formula**, digita la cella che contiene la formula, ad esempio B3. Inizialmente è la cella selezionata.
3. In **Valore desiderato**, digita il risultato che vuoi che la formula produca.
4. In **Cella da modificare**, digita la cella che Ricerca obiettivo può cambiare, ad esempio B1. Deve contenere un numero, non una formula.
5. Premi **OK**.

Se Ricerca obiettivo trova un numero, questo resta nella cella da modificare, e la barra di stato indica quale sia. Se non riesce, non cambia nulla e viene segnalato. Prova un numero iniziale diverso nella cella da modificare, e controlla che la formula usi davvero quella cella. Ricerca obiettivo è un passaggio che puoi annullare.

## Gestione scenari

Uno scenario è un insieme con nome di valori per alcune celle. Usa gli scenari per provare ipotesi "what if" su un foglio. Ad esempio, conserva uno scenario "Vendite basse" e uno "Vendite alte" per le stesse celle di input, e mostra quello che vuoi esaminare.

1. Scegli **Gestione scenari** nella scheda **Dati**.
2. Premi **Aggiungi**. Digita un nome, ad esempio Vendite alte. In **Celle da modificare**, digita le celle che lo scenario imposta, ad esempio B1:B3 oppure D5. Uno scenario può modificare fino a 32 celle. Le celle selezionate vengono compilate per te. Ogni cella inizia con il valore che contiene ora. Digita nella tabella il valore che questo scenario deve usare, e premi **OK**.
3. Scegli uno scenario nell'elenco e premi **Mostra** per mettere i suoi valori nelle celle. Fare doppio clic su un nome produce lo stesso effetto. Premi **Modifica** per cambiare il nome, il commento o i valori. Premi **Elimina** per rimuoverlo.

Mostra, Aggiungi, Modifica ed Elimina sono ciascuno un passaggio che puoi annullare.

**Riepilogo** mette tutti gli scenari affiancati in un nuovo foglio chiamato Riepilogo scenari. Chiede le celle risultato, cioè le celle che vuoi confrontare, ad esempio il totale in B10. Per ogni scenario, il riepilogo mostra i valori delle celle modificate e il risultato delle celle risultato, calcolato con i valori di quello scenario. Una colonna chiamata Valori correnti mostra com'erano le celle quando hai creato il riepilogo. Le tue celle restano come erano.

Gli scenari vengono salvati nella cartella di lavoro. Una cartella di lavoro creata da un altro programma conserva i suoi scenari, e qui li vedi. Una copia salvata come file .xls meno recente, oppure come .ods, non li conserva, e il salvataggio te lo segnala.

## Subtotale

Usalo per inserire una riga di totali sotto ogni gruppo di righe che hanno la stessa voce in una colonna, e un totale generale in fondo. L'elenco deve avere una riga di intestazione e dovrebbe essere ordinato in base alla colonna che raggruppi, così che le voci uguali siano vicine.

1. Seleziona una cella dell'elenco.
2. Scegli **Subtotale** nel gruppo **Struttura** della scheda **Dati**.
3. In **Ad ogni variazione di**, scegli la colonna che raggruppa le righe, ad esempio Regione.
4. In **Usa la funzione**, scegli cosa calcolare: **Somma**, **Conteggio**, **Media**, **Max**, **Min** e altre.
5. In **Aggiungi subtotale a**, seleziona ogni colonna da totalizzare.
6. Lascia selezionato **Sostituisci i subtotali correnti** per sostituire i subtotali già presenti.
7. **Riepilogo sotto i dati** è impostato come lo ha la struttura del foglio. Lascialo selezionato per mettere ogni riga di totale sotto il suo gruppo, oppure deselezionalo per mettere ogni riga di totale sopra il suo gruppo, con il totale generale in alto. Premi **OK**.

Ogni riga di totale riporta "Totale Est" (o la voce a cui si riferisce) e contiene una formula SUBTOTALE, quindi ignora le altre righe di totale. Le righe di ogni gruppo vengono raggruppate, così puoi usare i pulsanti 1, 2 e 3 accanto alle righe per mostrare solo i totali. Per eliminare i totali, apri di nuovo **Subtotale** e premi **Rimuovi tutto**. Se i totali sono finiti dall'altra parte di un foglio che aveva già i suoi gruppi, la barra di stato lo segnala: quei gruppi ora hanno le righe di riepilogo da quel lato, e Rimuovi tutto riporta il lato com'era prima del primo subtotale, a meno che tu non l'abbia cambiato nel frattempo. Quando i totali sono sopra, i pulsanti della struttura si trovano sulle righe di totale, quindi un pulsante più o meno accanto a "Totale Est" mostra o nasconde le righe Est sotto di esso. Se disattivi **Sostituisci i subtotali correnti**, i nuovi totali devono stare dallo stesso lato di quelli già presenti. Altrimenti non cambia nulla e un messaggio lo indica. Aggiungere o rimuovere subtotali è un passaggio che puoi annullare.

## Filtro avanzato

I pulsanti del filtro scelgono le righe una colonna alla volta. **Avanzato** (nel gruppo **Ordina e filtra**) ti permette di scrivere le condizioni nel foglio, quindi possono essere lunghe quanto serve.

1. Accanto all'elenco, copia le intestazioni delle colonne che vuoi verificare in una riga di celle vuote.
2. Sotto ogni intestazione, scrivi una condizione. Le condizioni nella **stessa riga** devono essere tutte vere (è un "e"). Le condizioni in **righe diverse** sono alternative: una riga dell'elenco deve soddisfare solo una di quelle righe (è un "oppure").
3. Scegli **Avanzato**. Controlla che **Intervallo elenco** sia l'elenco con la sua riga di intestazione, e digita nella casella **Intervallo condizioni** le celle delle intestazioni e delle condizioni.
4. Scegli **Nascondi le altre righe nell'elenco**, oppure **Copia le righe in un'altra posizione** e digita la prima cella della nuova posizione, ad esempio H1. Seleziona **Escludi le righe che ripetono una precedente** per copiarne solo una per ciascun gruppo.
5. Premi **OK**.

Come scrivere una condizione:

- Una parola, come **An**, sceglie il testo che inizia con quella parola. Lettere maiuscole e minuscole sono considerate uguali. **?** indica un carattere qualsiasi e ***** una sequenza qualsiasi di caratteri.
- Un numero sceglie le celle uguali ad esso.
- **=Ann** sceglie il testo esattamente uguale a Ann. **=** da solo sceglie le celle vuote.
- **>**, **>=**, **<**, **<=** e **<>** (diverso) prima di un numero o di una parola fanno il confronto, come **>25**. **<>** da solo sceglie le celle non vuote.

Una riga di condizioni vuota sceglie tutte le righe. Per mostrare di nuovo le righe nascoste, scegli **Cancella**. Una copia viene creata subito e non cambia quando cambia l'elenco. Filtro avanzato è un passaggio che puoi annullare.

## Convalida dati

Usalo per stabilire che cosa si può digitare in alcune celle, in modo che un inserimento errato venga bloccato o messo in discussione.

1. Seleziona le celle.
2. Scegli **Convalida dati** nel gruppo **Strumenti dati** della scheda **Dati**.
3. Nella scheda **Impostazioni**, scegli che cosa **Consentire**: **Qualsiasi valore** (nessuna regola), **Numero intero**, **Decimale**, **Elenco**, **Data**, **Ora**, **Lunghezza testo** oppure **Personalizzata**.
4. Per un numero, una data, un'ora o una lunghezza del testo, scegli **Dati** (**compreso tra**, **non compreso tra**, **uguale a** e così via) e digita i limiti. Un limite può essere un valore oppure una formula che inizia con =.
5. Per un **Elenco**, digita le scelte separate da punti e virgola, ad esempio Rosso;Verde;Blu, oppure digita un intervallo di celle dopo =, ad esempio =$A$1:$A$5. La cella mostra poi una freccia con le scelte. Disattiva **Elenco a discesa nella cella** per nascondere la freccia.
6. Per **Personalizzata**, digita una formula che inizia con =. L'inserimento è consentito quando la formula è vera.
7. **Ignora spazi vuoti** lascia passare una cella vuota.

Nella scheda **Messaggio di input**, seleziona la casella e scrivi un titolo e un messaggio. Compaiono accanto alla cella ogni volta che è selezionata.

Nella scheda **Avviso di errore**, scegli che cosa succede a un inserimento non consentito. **Arresta** lo rifiuta. **Avviso** chiede se mantenerlo. **Informazioni** avvisa la persona e lo mantiene. Scrivi un titolo e un messaggio per l'avviso.

**Cerchia dati non validi** (accanto a **Convalida dati**) disegna un ovale rosso intorno a ogni cella del foglio il cui valore non è consentito dalla sua regola, come un numero inserito prima che esistesse la regola, oppure il risultato di una formula. Un messaggio ti dice se tutte le celle sono a posto. Una cella che correggi perde il suo ovale. **Cancella cerchi di convalida** elimina tutti gli ovali.

**Cancella tutto** rimuove le regole dalle celle selezionate. La nuova regola sostituisce quelle che le celle selezionate avevano; le altre celle mantengono le proprie. Modificare le regole è un passaggio che puoi annullare, e le regole vengono salvate nel file.

## Consolida

Usalo per unire intervalli simili, come la stessa tabella presente in più fogli, in un'unica tabella.

1. Scegli **Consolida** nel gruppo **Strumenti dati** della scheda **Dati**.
2. Scegli la **Funzione** con cui combinare, ad esempio **Somma** o **Media**.
3. Digita un intervallo nella casella e premi **Aggiungi**. Usa **Foglio2!A1:C10** per un intervallo su un altro foglio. Aggiungi ogni intervallo che vuoi combinare. Seleziona un intervallo nell'elenco e premi **Elimina** per toglierlo.
4. Se gli intervalli hanno nomi nella prima riga, seleziona **La riga superiore contiene i nomi delle colonne**. Se hanno nomi nella prima colonna, seleziona **La colonna sinistra contiene i nomi delle righe**.
5. In **Inserisci il risultato in**, digita la prima cella per il risultato.
6. Seleziona **Crea collegamenti ai dati di origine** se ogni risultato deve essere una formula che legge le celle di origine, così da cambiare quando cambiano quelle. Senza questa opzione, i risultati sono semplici numeri.
7. Premi **OK**.

Se non è selezionato nessun nome, viene combinata la cella nella stessa posizione in ogni intervallo (la prima cella di ogni intervallo, poi la seconda, e così via). Con i nomi selezionati, vengono combinate le celle con gli stessi nomi, ovunque si trovino in ogni intervallo, e un nome presente solo in alcuni intervalli ottiene comunque una riga o una colonna. Consolida è un passaggio che puoi annullare.

## Foglio di previsione

Foglio di previsione crea un nuovo foglio con una tabella e un grafico di valori futuri, calcolati da una sequenza temporale e da una serie di valori. Individua la tendenza e la stagionalità ripetitiva dei valori, e aggiunge una fascia entro cui i valori futuri probabilmente resteranno.

1. Seleziona la sequenza temporale e i valori, due colonne affiancate (prima la sequenza temporale). La sequenza temporale è costituita da date o numeri a intervalli uguali, ad esempio ogni mese oppure ogni 5 unità. Una prima riga di nomi viene esclusa.
2. Scegli **Foglio di previsione** nel gruppo **Previsione** della scheda **Dati**.
3. Un'immagine mostra la previsione, e cambia quando cambi le opzioni. Scegli **Grafico a linee** oppure **Grafico a colonne**.
4. Imposta le opzioni:
   - **Intervallo sequenza temporale** e **Intervallo valori** sono le celle da leggere. Scrivi qui altre celle se la selezione era sbagliata.
   - **Inizio previsione** è vuoto per iniziare dopo l'ultimo punto. Una data o un numero prima dell'ultimo punto inizia da lì e usa solo i punti precedenti, così puoi confrontare la previsione con ciò che è accaduto.
   - **Fine previsione** è l'ultimo momento da prevedere. Si possono prevedere al massimo 10.000 punti.
   - **Intervallo di confidenza** indica quanto sicura è la fascia, inizialmente 95%.
   - **Stagionalità** viene trovata osservando i valori, oppure puoi impostare la lunghezza della stagione in punti, o scegliere nessuna. I valori devono contenere due stagioni complete.
   - **Riempi i punti mancanti con** indica che cosa riceve un momento senza valore: una linea retta tra i suoi vicini, oppure zero.
   - **Aggrega i duplicati usando** indica come vengono combinati i valori con lo stesso momento: Media, Conteggio, CountA, Max, Mediana, Min o Somma.
   - **Includi statistiche di previsione** aggiunge una tabella con Alfa, Beta, Gamma, MASE, SMAPE, MAE e RMSE, che indicano quanto bene la previsione si adatta ai valori.
5. Se qualcosa non va, la finestra lo spiega con parole semplici (passi non uguali, troppi pochi punti, testo nei valori), e **Crea** resta in attesa.
6. Premi **Crea**.

Il nuovo foglio viene inserito prima di quello su cui ti trovavi. La sua tabella ha le colonne Sequenza temporale, Valori, Previsione, Limite di confidenza inferiore e Limite di confidenza superiore. La Previsione e i limiti sono formule che usano `PREVISIONE.ETS` e `PREVISIONE.ETS.CONFINT` sulle colonne Sequenza temporale e Valori della stessa tabella, quindi vengono ricalcolate quando cambi un valore. Il grafico mostra i valori, la previsione e la fascia. Foglio di previsione è un passaggio che puoi annullare.

I numeri possono differire di alcuni punti percentuali da quelli di altri programmi di fogli di calcolo, che usano un proprio metodo per adattare il livellamento, e una previsione già presente in un file mantiene i valori memorizzati nel file finché non cambiano i dati che legge.

Un file con più di 1.000.000 di punti non viene elaborato.
