# Strumenti dati
<!-- keywords: previsione, foglio di previsione, valori futuri, intervallo di confidenza, stagionalità, tendenza, smoothing, maschera, modulo, inserimento dati, record, nuovo record, trova successivo, trova precedente, criteri, gestione scenari, scenari, analisi what-if, e se, riepilogo scenari, dati, scheda dati, testo in colonne, dividi, separatore, virgola, tabulazione, larghezza fissa, rimuovi duplicati, ricerca obiettivo, subtotale, totali, filtro avanzato, condizioni, convalida dati, cerchia dati non validi, ovale rosso, cancella cerchi di convalida, consolida, unisci intervalli, consenti, elenco, discesa, messaggio di input, avviso di errore, righe ripetute, univoci, file di testo, csv, da testo, colonne, delimitatore, virgolette, modifica collegamenti, aggiorna valori, cambia origine, collegamenti, esterno, origine, interrompi collegamento, verifica stato, apri origine -->

La scheda **Dati** contiene gli strumenti che lavorano su un elenco di valori: recuperare testo da un file, ordinare un elenco, dividere il testo in colonne ed eliminare le righe ripetute.

## Da testo/CSV

**Da testo/CSV** apre un file di testo (.csv, .tsv o .txt). Funziona come **Apri file di testo** nella scheda File. JeffCrunch chiede come il file è suddiviso in colonne e che cosa contiene ciascuna colonna, quindi lo mostra come nuova cartella di lavoro. La stessa finestra si apre quando apri un file di testo o usi **Incolla importazione testo**.

La finestra stima il contenuto di ciascuna colonna dalle prime 200 righe del file e mostra la stima nella casella sopra la colonna. Puoi modificare qualsiasi colonna prima di aprire il file. Un tipo che hai modificato non viene mai sostituito da una stima successiva, anche se in seguito cambi il separatore. La stima fa solo tre cose a una colonna: la lascia **Come digitato**, cioè il modo in cui viene letto un file dove non si indovina nulla; la rende **Testo** per proteggerla; oppure ne interpreta le date in un ordine che i valori confermano. Valgono queste regole:

- Una colonna resta **Come digitato** quando questa modalità legge correttamente i valori: numeri, valori vero e falso, orari, date scritte con i nomi dei mesi, numeri con segno come -5 e +3, parole e numeri di versione come 1.13.2. Cambiarli peggiorerebbe le cose.
- Una colonna è una **data** solo quando ogni valore ha un anno di quattro cifre (oppure è una data completa come 2024-05-13) e può essere letto come data in un solo ordine (mese, giorno, anno; giorno, mese, anno; oppure anno, mese, giorno). Le sue date vengono mostrate come vengono mostrate le date digitate. Quando più di un ordine va bene per tutti i valori, come per 05/06/2024, la colonna resta **Testo**, la finestra la elenca e puoi scegliere l'ordine dalla sua casella.
- I valori con tre numeri e senza anno di quattro cifre, come 1.13.2 o 13.05.24, non vengono mai trasformati in date dalla stima. Se la modalità Come digitato li lascerebbe come testo, la colonna resta Come digitato; se li trasformerebbe in date, la colonna diventa **Testo**. In entrambi i casi la finestra elenca una colonna che potrebbe contenere date con anno a due cifre, così puoi scegliere un ordine.
- Una colonna è **Testo** quando un valore ha uno zero iniziale seguito da altre cifre o ha più di 15 cifre, quando un segno più precede sette o più cifre (un numero di telefono), oppure quando un esponente come 1E5 compare accanto ad altri valori.
- Un valore che inizia con il segno di uguale viene lasciato alla casella **Leggi formule**. Quando la casella è selezionata, la colonna resta Come digitato, così il valore viene letto come formula. Quando non è selezionata, la colonna diventa **Testo**.
- Seleziona **La prima riga contiene i nomi delle colonne** e la prima riga non viene usata per la stima. La finestra la seleziona quando la prima riga è testo sopra numeri o date.
- Le colonne oltre la centesima vengono importate come testo.

Vengono esaminate solo le prime 200 righe, quindi un valore più in basso può risultare inatteso. In una colonna di date, un valore più in basso che non è una data nell'ordine scelto viene importato come testo, mai come data sbagliata. In una colonna Testo, ogni valore viene importato come è scritto. In una colonna Come digitato, un valore più in basso viene letto come lo leggerebbe Come digitato in qualsiasi altro punto.

**Incolla importazione testo** inserisce il testo come se fosse stato digitato, con i separatori decimali e delle migliaia impostati nel proprio sistema; per questo la sua finestra non ha caselle per tali separatori, e la stima legge il testo allo stesso modo dell'incolla. La finestra di un file li ha.

## Da file

**Da file**, nel gruppo **Recupera dati**, carica le righe di un file JSON, di un file XML o di un'altra cartella di lavoro come tabella. È possibile caricare solo un file presente su questo computer. Non vengono accettati un indirizzo web o un file su un altro computer.

1. Fai clic su **Da file**, quindi su **Sfoglia** e scegli il file. Subito compaiono le prime righe, con il tipo che JeffCrunch ha riconosciuto per ogni colonna in base a quelle righe: numero, data, vero o falso, oppure testo. Il file viene controllato per intero al caricamento, quindi una colonna può risultare di testo. Nel foglio non cambia nulla finché non fai clic su **Carica**.
2. Quando il file contiene più di un elenco, scegli quale caricare. In un file JSON è un elenco di elementi con valori nominati, come `$.items`. In un file XML è un elemento che si ripete, come `/feed/entry`. In una cartella di lavoro è un foglio, una tabella o un intervallo denominato.
3. Un elemento JSON contenuto in un altro elemento diventa una colonna chiamata `esterno.interno`, fino a quattro livelli. Un elenco di valori semplici viene unito in una sola cella (i primi 10.000 valori), oppure distribuito su più colonne (le prime 16), a tua scelta. In XML, gli attributi e gli elementi figli diventano colonne. Due valori diversi non condividono mai una colonna: quando due avrebbero lo stesso nome, al secondo viene aggiunto un numero oppure, in XML, il suo prefisso, e una nota lo segnala. Un nome ripetuto all'interno di un elemento JSON conserva l'ultimo valore, e una nota lo segnala. Un numero troppo grande o troppo piccolo per una cella viene mantenuto come testo, così come è scritto, e un carattere che non può essere letto viene mostrato come carattere sostitutivo; entrambi i casi vengono annotati.
4. Seleziona **Carica tutte le colonne come testo** per conservare ogni valore come è scritto. Una colonna di numeri con uno zero iniziale, come 007, resta sempre come testo.
5. Digita la cella in cui inserire la tabella, quindi fai clic su **Carica**. Se la tabella coprirebbe celle che contengono dati, JeffCrunch chiede conferma prima di sostituirle. Se non c'è spazio, o se il foglio è protetto, viene segnalato e non cambia nulla.

La tabella costituisce un passaggio di **Annulla**. Ricorda il file e le tue scelte. Per rileggere il file, fai clic su una cella della tabella e poi su **Aggiorna** nella scheda Dati. **Aggiorna tutto** è il pulsante grande accanto: legge tutte le tabelle create con Da file, quindi aggiorna tutte le tabelle pivot, il tutto come un unico passaggio di Annulla. La tabella si allarga o si restringe in base alle righe del file. Le colonne aggiunte accanto alla tabella restano: una formula trascinata in basso viene copiata nelle nuove righe, e le righe che non esistono più nel file vengono eliminate anche da lì. Se il file non esiste più o non può essere letto, viene segnalato e non cambia nulla. Se sono cambiate le colonne del file, viene indicato quali mancano o sono nuove, e non cambia nulla. Crea di nuovo la tabella con Da file, oppure rimetti le colonne nel file.

Il collegamento al file viene conservato nella tabella, all'interno di una cartella di lavoro `.xlsx` salvata, in una parte che gli altri programmi ignorano. Il collegamento contiene il percorso completo del file su questo computer, quindi chiunque riceva la cartella di lavoro può leggere tale percorso. Per eliminarlo prima di condividere la cartella di lavoro, usa **Ispeziona**, poi **Collegamenti ai file di dati**, quindi **Rimuovi**. Una copia salvata in un altro tipo di file non lo conserva, e **Verifica compatibilità** lo segnala. **Ispeziona** elenca i collegamenti in **Collegamenti ai file di dati** e può rimuoverli. Le tabelle e le loro celle restano.

I file vengono letti entro dei limiti: un file fino a 64 MB, 200.000 righe, 256 colonne e 32.767 caratteri per cella. I file XML con una dichiarazione di tipo o con entità vengono rifiutati. Qualsiasi dato tagliato da un limite viene segnalato.

## Query e connessioni

**Query e connessioni**, nel gruppo **Recupera dati**, elenca tutte le tabelle create con Da file. Ogni riga mostra il nome della query, il file che legge, il momento in cui è stata eseguita l'ultima volta, le righe che ha prodotto e se può essere eseguita. Seleziona una riga e fai clic su **Aggiorna** per rileggere il suo file, oppure fai clic su **Aggiorna tutto** per tutte le query eseguibili. Una query può contenere passaggi, come la scelta di colonne, il filtro delle righe, l'ordinamento o la conversione di una colonna in numero o in data. Aggiorna li esegue di nuovo sul file così com'è ora. Se un passaggio non può essere eseguito, viene indicato quale passaggio e il motivo, e la tabella conserva i dati precedenti. Una query salvata da una versione più recente del programma compare nell'elenco, non può essere eseguita e viene conservata così com'è. Anche una query che non può essere letta compare nell'elenco, con l'indicazione del problema.

Seleziona una riga e fai clic su **Modifica** (oppure fai clic su una cella della tabella e usa **Modifica query** in **Strumenti tabella**) per vedere e cambiare i passaggi. La finestra elenca i passaggi in ordine e mostra le prime 1.000 righe del file dopo il passaggio selezionato. Fai clic sull'intestazione di una colonna, oppure premi il tasto Menu su una cella, per aggiungere un passaggio relativo a quella colonna: rimuoverla, scegliere le colonne, rinominarla, filtrare le righe, ordinare o cambiarne il tipo. **Rinomina passaggio**, **Modifica impostazioni passaggio**, **Elimina passaggio**, **Sposta su** e **Sposta giù** modificano l'elenco; un passaggio che non può essere eseguito spiega il motivo sotto di sé, e i passaggi successivi vengono attenuati; le righe mostrate sono quelle successive all'ultimo passaggio eseguito. **Chiudi e carica** rilegge il file attraverso i passaggi e inserisce le righe nella tabella come un unico passaggio di **Annulla**; **Annulla** non modifica nulla. La finestra chiede conferma prima di leggere un file da una cartella di lavoro aperta, come fa **Aggiorna**.

Una formula, un grafico o un altro intervallo accanto o sotto la tabella di una query legge le celle nella loro posizione, non le righe che la query aveva inizialmente. Quindi, dopo un passaggio o un **Aggiorna** che cambia il numero di righe o quali righe sono, legge ciò che si trova in quelle celle in quel momento.

Quando apri una cartella di lavoro creata da un'altra persona, le sue query non vengono lette finché non lo confermi. La prima volta che fai clic su **Aggiorna** o **Aggiorna tutto** per una query di una cartella di lavoro aperta, una finestra mostra il percorso completo del file che la cartella chiede di leggere. Fai clic su **Leggi il file** solo se ti fidi della provenienza della cartella di lavoro. **Non leggere** lascia tutto com'era. Dopo aver fatto clic su **Leggi il file**, la finestra non chiede di nuovo informazioni sullo stesso file finché non chiudi la cartella di lavoro. La risposta non viene mai salvata nella cartella di lavoro. Se in **Opzioni > Protezione** hai scelto **Aggiornali**, JeffCrunch ricorda anche la coppia (questa cartella di lavoro e quel file) nelle tue impostazioni personali, e **Dimentica tutto** in quella sezione la cancella. Una query che hai creato tu stesso con **Da file** viene letta senza chiedere.

**Cambia tipo** converte una colonna in testo, numero o data. Un numero può avere un separatore decimale e un separatore delle migliaia, come 1.234,5 o 1,234.5. Il separatore delle migliaia viene riconosciuto solo tra gruppi di tre cifre, quindi 12,34 non viene letto come 1234. Una data viene letta nell'ordine che scegli, con l'anno di quattro cifre. Non vengono letti gli anni a due cifre, i numeri negativi tra parentesi come (5) e le percentuali come 5%. Il passaggio si interrompe, indica il valore e la sua riga, e la tabella conserva i dati precedenti. Filtri e ordinamenti collocano prima i numeri, poi le date scritte come anno-mese-giorno, poi il testo, e infine le celle vuote. Un filtro che confronta un numero con un testo o con una data non restituisce alcuna riga.

## Modifica collegamenti

Se una cartella di lavoro contiene formule che leggono un'altra cartella di lavoro (come ='[Prezzi.xlsx]Foglio1'!A1), **Modifica collegamenti**, nel gruppo **Recupera dati**, elenca le altre cartelle di lavoro, dette origini. Ogni riga mostra dove si trova l'origine e il suo stato. Finché la cartella di lavoro non viene riaperta con le sue origini, mostra i numeri che il file aveva memorizzato da esse.

- **Verifica stato** cerca ogni origine su questo computer e indica **Trovata**, oppure che non è stata trovata. Un'origine sul web non viene mai scaricata: il suo stato indica **Non aggiornata**; **Aggiorna valori** e **Cambia origine** verso un indirizzo web non modificano nulla, e vengono mostrati i valori memorizzati nel file. Il collegamento viene mantenuto com'era al salvataggio.
- **Aggiorna valori** legge l'origine selezionata da questo computer e assegna a ogni cella che è solo un riferimento a una sua cella il valore che tale cella ha ora. Una cella che fa altri calcoli con il valore, come `=[1]Prezzi!A1*2`, mantiene il numero memorizzato nel file; il messaggio sotto l'elenco indica quante celle sono state aggiornate e quante no. Aggiorna valori è un unico passaggio, quindi **Annulla** ripristina i valori precedenti. I nuovi valori vengono anche scritti nella parte del file dedicata al collegamento al salvataggio, così la cartella di lavoro li mostra alla successiva apertura, anche se l'origine non è presente.
- **Cambia origine** consente di scegliere un altro file per il collegamento selezionato, ad esempio quando la cartella di lavoro è stata spostata. Le formule restano invariate. Il nuovo percorso viene scritto nel file al salvataggio, e **Annulla** annulla la modifica.
- **Apri origine** apre l'origine selezionata in una nuova finestra, quando può essere trovata.
- **Interrompi collegamento** trasforma ogni cella che legge l'origine selezionata nel valore che mostra ora, e un nome che indicava una posizione in essa in **#RIF!**. JeffCrunch chiede prima conferma. Interrompi collegamento è un unico passaggio, quindi **Annulla** ripristina formule, nomi e collegamenti, fino al salvataggio della cartella di lavoro. Quando non rimane alcun collegamento, il file viene salvato senza le parti che li contenevano.

### Digitare un collegamento a un'altra cartella di lavoro

Puoi digitare in una formula il nome di una cartella di lavoro, come `=[Prezzi.xlsx]Foglio1!A1*10`, oppure con una cartella, come `='Budget/[Prezzi.xlsx]Foglio1'!A1` o `='/home/io/Budget/[Prezzi.xlsx]Foglio1'!A1`. Se quella cartella di lavoro è aperta, la formula la legge. Se non è aperta, JeffCrunch cerca nella cartella di questa cartella di lavoro (o nella cartella che hai digitato), e nulla viene letto finché una finestra non mostra il percorso completo del file e non fai clic su **Leggi il file**. Se fai clic su **Non leggere**, oppure se il file non c'è, la formula non viene inserita e un messaggio spiega il motivo. Una cartella di lavoro non ancora salvata non ha una cartella, quindi salvala prima. La risposta viene ricordata allo stesso modo dei collegamenti di una cartella di lavoro aperta (vedi Protezione). Un indirizzo web non viene mai letto; una cartella di lavoro su un altro computer non viene letta da una formula: per quella usa **Modifica collegamenti**. Una cartella di lavoro aperta da una copia salvata da JeffCrunch dopo un arresto anomalo non legge mai i propri collegamenti all'apertura; vengono mostrati i valori memorizzati, e **Aggiorna valori** lo fai tu quando vuoi. Solo ciò che digiti tu stesso, in una cella o nel modulo dati, può porre questa domanda: un valore memorizzato in uno scenario, in un controllo modulo o in un elenco non crea mai un collegamento a una cartella di lavoro non aperta, e per esso non viene chiesto né letto nulla. Un indirizzo web, un file su un altro computer e un nome che questo programma non legge (come `CON` oppure un nome che inizia con `\\?\`) non vengono mai letti da una formula, e il messaggio mostra solo l'inizio e la fine di un nome molto lungo.

## Modulo

**Modulo** (nel gruppo **Strumenti dati** e nella casella di ricerca) mostra una riga alla volta di un elenco, sotto forma di piccolo modulo. Un elenco è una tabella, oppure un intervallo di celle con una riga di nomi in alto e una riga di dati sotto ciascun nome. Fai prima clic su una cella qualsiasi dell'elenco.

- Ogni casella corrisponde a una colonna ed è etichettata con il nome della riga superiore. Digita in una casella per cambiare il valore. Una casella in grigio contiene una formula: il modulo mostra il risultato, e la formula si modifica nel foglio.
- **Trova successivo** e **Trova precedente** vanno alla riga successiva e a quella precedente. Passare a un'altra riga, oppure premere **Invio**, scrive in questa riga quanto hai digitato.
- **Nuovo** mostra un modulo vuoto. Compilalo, quindi premi di nuovo **Nuovo**, **Trova successivo** oppure **Chiudi**. La riga viene aggiunta sotto l'ultima riga dell'elenco. Una tabella cresce di una riga. Se una cella sotto l'elenco non è vuota, il modulo lo segnala e non aggiunge nulla.
- **Elimina** rimuove la riga che stai visualizzando, dopo averti chiesto conferma. Le righe sotto di essa salgono. Una tabella conserva sempre almeno una riga di dati. Una riga nascosta, o nascosta da un filtro, non viene mostrata nel modulo, non viene conteggiata e non viene mai eliminata da esso. Se l'elenco è troppo lungo per essere letto per intero, il modulo indica che mostra solo le prime righe.
- **Ripristina** annulla ciò che hai digitato in questa riga, prima di lasciarla.
- **Criteri** consente di cercare righe. Digita una condizione in una o più caselle, quindi premi **Trova successivo** oppure **Trova precedente**. Una condizione è un valore, come **Ann** (il testo corrisponde all'inizio della parola, e **?** e ***** rappresentano lettere), oppure un valore preceduto da un segno: **>100**, **<=5**, **<>0**, **=Oslo**. Una riga deve soddisfare tutte le condizioni digitate. Premi **Modulo** per tornare, oppure **Cancella** per ricominciare. Mentre sono impostati dei criteri, **Trova successivo** e **Trova precedente** saltano le righe che non li soddisfano.
- **Chiudi** scrive la riga e chiude il modulo.

Ogni riga che modifichi, aggiungi o elimini costituisce un passaggio, quindi **Annulla** nel foglio la ripristina in un solo colpo.

## Ordina e filtra

Il gruppo **Ordina e filtra** contiene gli stessi comandi del menu **Ordina e filtra** nella scheda Home. Vedi [Ordinare e filtrare](sort-filter).

## Testo in colonne

Usalo quando una colonna contiene più parti di testo che vuoi separare in colonne diverse, come "Rossi, Anna, 31".

1. Seleziona le celle di **una sola** colonna.
2. Scegli **Testo in colonne** nella scheda **Dati**.
3. Scegli come dividere il testo:
   - **Dividi in corrispondenza di un separatore**: seleziona i caratteri che separano le parti: **Tabulazione**, **Punto e virgola**, **Virgola**, **Spazio** oppure **Altro**, in cui digiti il carattere desiderato. **Considera separatori consecutivi come uno solo** evita che due virgole di seguito creino una parte vuota. **Delimitatore di testo** indica il carattere che racchiude una parte da non dividere, come "Lee, Bo". All'interno delle virgolette, due caratteri uguali in fila rappresentano un solo carattere.
   - **Dividi in posizioni fisse**: digita le posizioni in cui inizia una nuova colonna, contando i caratteri dal numero 1. Per esempio, 5, 12 fa iniziare una nuova colonna al quinto e al dodicesimo carattere.
4. Scegli il contenuto di ciascuna parte: **Generale** legge numeri e date come se li avessi digitati, mentre **Testo** conserva ogni parte così com'è, quindi "007" resta "007".
   Per trattare diversamente una parte, digita il suo numero in **Parte** e scegli come leggerla: **Come sopra**, **Come digitato**, **Testo**, una data scritta come **mese, giorno, anno**, **giorno, mese, anno** oppure **anno, mese, giorno**, oppure **Ometti**, che non inserisce quella parte da nessuna parte. La prima parte è la 1. Una parte che è una data può avere il mese scritto per esteso (**5 mar 2024**, **5 marzo 2024**) nella lingua di sistema o in inglese, può essere separata da /, -, un punto, una virgola o spazi, e può essere seguita da un orario (**10:30**, **10:30:45** oppure **10:30 PM**). Una parte che non è una data nell'ordine scelto (un mese 13, un giorno inesistente, un anno che non ha due o quattro cifre, oppure un orario non valido) viene mantenuta come testo, così come è stata digitata; non viene mai letta in un altro ordine.
5. In **Inserisci le parti a partire da**, digita la prima cella per le parti. Inizialmente è la prima cella selezionata.
6. La casella sotto le opzioni mostra le prime righe divise come hai scelto. Premi **OK**.

Le parti vanno nelle celle a destra della prima cella e sostituiscono il contenuto che c'era. Testo in colonne è un unico passaggio che puoi annullare.

## Rimuovi duplicati

Usalo per conservare solo la prima di ogni gruppo di righe ripetute.

1. Seleziona le celle dell'elenco, oppure una cella al suo interno. JeffCrunch prende l'intero blocco di dati attorno a una singola cella.
2. Scegli **Rimuovi duplicati**.
3. Seleziona **I miei dati hanno intestazioni** se la prima riga contiene i nomi. Quella riga resta e non viene confrontata.
4. Seleziona le colonne che devono coincidere perché due righe siano considerate ripetute. Due righe sono ripetute solo quando tutte le colonne selezionate sono uguali. Maiuscole e minuscole sono considerate uguali, e una formula viene considerata per il valore che restituisce.
5. Premi **OK**. La finestra indica quante righe sono state rimosse e quante ne restano.

Le righe sotto una riga rimossa salgono all'interno delle celle selezionate, con i rispettivi formati e formule. Le celle sotto la selezione non si spostano. Le righe vuote rimaste in fondo alla selezione vengono svuotate. Rimuovi duplicati è un unico passaggio che puoi annullare.

## Ricerca obiettivo

Usala quando conosci il risultato che vuoi ma non il numero che lo produce. Per esempio, una cella di pagamento contiene una formula che usa un tasso di interesse, e vuoi che il pagamento sia 500. Ricerca obiettivo prova dei numeri nella cella del tasso finché il pagamento non risulta 500.

1. Scegli **Ricerca obiettivo** nella scheda **Dati**.
2. In **Cella con la formula**, digita la cella che contiene la formula, come B3. Inizialmente è la cella selezionata.
3. In **Valore desiderato**, digita il risultato che vuoi che la formula restituisca.
4. In **Cella da modificare**, digita la cella che Ricerca obiettivo può cambiare, come B1. Deve contenere un numero, non una formula.
5. Premi **OK**.

Se Ricerca obiettivo trova un numero, questo resta nella cella da modificare e la barra di stato indica il valore. Se non riesce, nulla cambia e viene segnalato. Prova con un numero iniziale diverso nella cella da modificare, e verifica che la formula usi davvero quella cella. Ricerca obiettivo è un unico passaggio che puoi annullare.

## Gestione scenari

Uno scenario è un insieme di valori con nome per alcune celle. Usa gli scenari per provare ipotesi "what-if" su un solo foglio. Per esempio, conserva uno scenario "Vendite basse" e uno "Vendite alte" per le stesse celle di input, e mostra quello che vuoi esaminare.

1. Scegli **Gestione scenari** nella scheda **Dati**.
2. Premi **Aggiungi**. Digita un nome, come Vendite alte. In **Celle modificate** digita le celle che lo scenario imposta, come B1:B3 oppure D5. Uno scenario può modificare fino a 32 celle. Le celle selezionate vengono inserite automaticamente. Ogni cella parte dal valore che contiene ora. Digita nella tabella il valore che questo scenario deve usare, quindi premi **OK**.
3. Seleziona uno scenario nell'elenco e premi **Mostra** per inserire i suoi valori nelle celle. Fare doppio clic sul nome ha lo stesso effetto. Premi **Modifica** per cambiarne il nome, il commento o i valori. Premi **Elimina** per rimuoverlo.

Mostra, Aggiungi, Modifica ed Elimina sono ciascuno un passaggio che puoi annullare.

**Riepilogo** affianca tutti gli scenari in un nuovo foglio chiamato Riepilogo scenari. Chiede le celle del risultato, cioè le celle che vuoi confrontare, come il totale in B10. Per ogni scenario, il riepilogo mostra i valori delle celle modificate e il risultato delle celle del risultato, calcolato con i valori di quello scenario. Una colonna chiamata Valori correnti mostra come erano le celle quando hai creato il riepilogo. Le tue celle restano come erano.

Gli scenari sono salvati nella cartella di lavoro. Una cartella creata da un altro programma conserva i suoi scenari, che qui vedi. Una copia salvata in un file .xls meno recente o in .ods non li conserva, e il salvataggio te lo segnala.

## Subtotale

Usalo per inserire una riga di totali sotto ogni gruppo di righe che hanno lo stesso valore in una colonna, e un totale generale in fondo. L'elenco deve avere una riga di intestazione e dovrebbe essere ordinato secondo la colonna per cui raggruppi, così che i valori uguali siano vicini.

1. Seleziona una cella dell'elenco.
2. Scegli **Subtotale** nel gruppo **Struttura** della scheda **Dati**.
3. In **A ogni variazione di**, scegli la colonna che raggruppa le righe, come Regione.
4. In **Usa funzione**, scegli il calcolo da eseguire: **Somma**, **Conteggio**, **Media**, **Max**, **Min** e altre.
5. In **Aggiungi subtotale a**, seleziona ogni colonna da totalizzare.
6. Lascia selezionato **Sostituisci subtotali correnti** per sostituire i subtotali già presenti.
7. **Riepilogo sotto i dati** viene impostato in base alla struttura del foglio. Lascialo selezionato per inserire ogni riga di totale sotto il suo gruppo, oppure deselezionalo per inserirla sopra il suo gruppo, con il totale generale in alto. Premi **OK**.

Ogni riga di totale riporta "Totale Est" (o il valore a cui si riferisce) e contiene una formula SUBTOTALE, che quindi esclude le altre righe di totale. Le righe di ciascun gruppo vengono raggruppate, così puoi usare i pulsanti 1, 2 e 3 accanto alle righe per mostrare solo i totali. Per eliminare i totali, apri di nuovo **Subtotale** e premi **Rimuovi tutto**. Se i totali sono finiti dall'altro lato di un foglio che aveva già gruppi propri, la barra di stato indica che quei gruppi ora hanno le righe di riepilogo da quel lato; Rimuovi tutto riporta il lato com'era prima del primo subtotale, a meno che tu non l'abbia cambiato manualmente in seguito. Quando i totali sono sopra, i pulsanti della struttura si trovano sulle righe di totale, quindi un pulsante più o meno accanto a "Totale Est" mostra o nasconde le righe Est sottostanti. Se disattivi **Sostituisci subtotali correnti**, i nuovi totali devono trovarsi dallo stesso lato di quelli già presenti. In caso contrario non viene modificato nulla e un messaggio lo indica. Aggiungere o rimuovere subtotali è un unico passaggio che puoi annullare.

## Filtro avanzato

I pulsanti di filtro scelgono le righe una colonna alla volta. **Avanzato** (nel gruppo **Ordina e filtra**) consente di scrivere le condizioni nel foglio, così possono essere quante ne servono.

1. Accanto all'elenco, copia le intestazioni delle colonne che vuoi verificare in una riga di celle vuote.
2. Sotto ogni intestazione, scrivi una condizione. Le condizioni nella **stessa riga** devono essere tutte vere (questo è "e"). Le condizioni in **righe diverse** sono alternative: una riga dell'elenco deve soddisfare solo una di esse (questo è "o").
3. Scegli **Avanzato**. Verifica che **Intervallo elenco** sia l'elenco con la sua riga di intestazione, e digita nelle celle **Intervallo condizioni** le celle delle intestazioni e delle condizioni.
4. Scegli **Nascondi le altre righe nell'elenco**, oppure **Copia le righe in un'altra posizione** e digita la prima cella della destinazione, come H1. Seleziona **Escludi le righe che ripetono una precedente** per copiarne una sola per ogni tipo.
5. Premi **OK**.

Come scrivere una condizione:

- Una parola, come **An**, seleziona il testo che inizia con quella parola. Maiuscole e minuscole sono considerate uguali. **?** rappresenta un carattere qualsiasi e ***** una sequenza di caratteri qualsiasi.
- Un numero seleziona le celle uguali ad esso.
- **=Ann** seleziona il testo esattamente uguale a Ann. **=** da solo seleziona le celle vuote.
- **>**, **>=**, **<**, **<=** e **<>** (diverso) davanti a un numero o a una parola fanno il confronto, come **>25**. **<>** da solo seleziona le celle non vuote.

Una riga di condizioni vuota seleziona tutte le righe. Per mostrare di nuovo le righe nascoste, scegli **Cancella**. La copia viene creata subito e non cambia quando cambia l'elenco. Filtro avanzato è un unico passaggio che puoi annullare.

## Convalida dati

Usala per stabilire che cosa può essere digitato in alcune celle, così che un inserimento errato venga bloccato o messo in discussione.

1. Seleziona le celle.
2. Scegli **Convalida dati** nel gruppo **Strumenti dati** della scheda **Dati**.
3. Nella scheda **Impostazioni**, scegli cosa **Consenti**: **Qualsiasi valore** (nessuna regola), **Numero intero**, **Decimale**, **Elenco**, **Data**, **Ora**, **Lunghezza testo** oppure **Personalizzata**.
4. Per un numero, una data, un orario o una lunghezza del testo, scegli **Dati** (**compreso tra**, **non compreso tra**, **uguale a** e così via) e digita i limiti. Un limite può essere un valore oppure una formula che inizia con =.
5. Per un **Elenco**, digita le scelte separate da virgole, come Rosso,Verde,Blu, oppure digita un intervallo di celle dopo =, come =$A$1:$A$5. La cella mostra allora una freccia con le scelte. Deseleziona **Elenco a discesa nella cella** per nascondere la freccia.
6. Per **Personalizzata**, digita una formula che inizia con =. L'inserimento è consentito quando la formula è vera.
7. **Ignora spazi vuoti** consente il passaggio di una cella vuota.

Nella scheda **Messaggio di input**, seleziona la casella e scrivi un titolo e un messaggio. Compaiono accanto alla cella ogni volta che questa è selezionata.

Nella scheda **Avviso di errore**, scegli che cosa accade a un inserimento non consentito. **Arresta** lo respinge. **Avviso** chiede se mantenerlo. **Informazioni** avvisa chi inserisce il dato e lo mantiene. Scrivi un titolo e un messaggio per l'avviso.

**Cerchia dati non validi** (accanto a **Convalida dati**) disegna un ovale rosso attorno a ogni cella del foglio il cui valore non è consentito dalla sua regola, come un numero inserito prima della regola o il risultato di una formula. Un messaggio ti avvisa se tutte le celle sono corrette. Una cella che correggi perde il suo ovale. **Cancella cerchi di convalida** elimina tutti gli ovali.

**Cancella tutto** rimuove le regole dalle celle selezionate. La nuova regola sostituisce quella che le celle selezionate avevano; le altre celle mantengono le loro. Modificare le regole è un passaggio che puoi annullare, e le regole vengono salvate nel file.

## Consolida

Usalo per unire in un'unica tabella intervalli simili, come la stessa tabella presente in più fogli.

1. Scegli **Consolida** nel gruppo **Strumenti dati** della scheda **Dati**.
2. Scegli la **Funzione** con cui combinare, come **Somma** oppure **Media**.
3. Digita un intervallo nella casella e premi **Aggiungi**. Usa **Foglio2!A1:C10** per un intervallo in un altro foglio. Aggiungi ogni intervallo che vuoi combinare. Seleziona un intervallo nell'elenco e premi **Elimina** per rimuoverlo.
4. Se gli intervalli hanno dei nomi nella prima riga, seleziona **La riga superiore contiene i nomi delle colonne**. Se hanno dei nomi nella prima colonna, seleziona **La colonna sinistra contiene i nomi delle righe**.
5. In **Inserisci il risultato in**, digita la prima cella del risultato.
6. Seleziona **Crea collegamenti ai dati di origine** se ogni risultato deve essere una formula che legge le sue celle di origine, così da cambiare quando cambiano quelle. Senza questa opzione, i risultati sono semplici numeri.
7. Premi **OK**.

Senza nomi selezionati, viene combinata la cella nella stessa posizione di ciascun intervallo (la prima cella di ogni intervallo, poi la seconda, e così via). Con i nomi selezionati, vengono combinate le celle con gli stessi nomi, ovunque si trovino in ciascun intervallo, e un nome presente solo in alcuni intervalli riceve comunque una riga o una colonna. Consolida è un unico passaggio che puoi annullare.

## Foglio di previsione

Foglio di previsione crea un nuovo foglio con una tabella e un grafico di valori futuri, calcolati a partire da una sequenza temporale e da una serie di valori. Trova la tendenza e la stagionalità ripetitiva dei valori, e aggiunge una fascia entro la quale i valori futuri probabilmente rimarranno.

1. Seleziona la sequenza temporale e i valori, due colonne affiancate (prima la sequenza temporale). La sequenza temporale è costituita da date o numeri a intervalli regolari, come ogni mese oppure ogni 5 unità. Una prima riga di nomi viene esclusa.
2. Scegli **Foglio di previsione** nel gruppo **Previsione** della scheda **Dati**.
3. Un'anteprima mostra la previsione e cambia quando cambi le opzioni. Scegli **Grafico a linee** oppure **Grafico a colonne**.
4. Imposta le opzioni:
   - **Intervallo sequenza temporale** e **Intervallo valori** sono le celle da leggere. Scrivi qui altre celle se la selezione era sbagliata.
   - **Inizio previsione** è vuoto per iniziare dopo l'ultimo punto. Una data o un numero precedente all'ultimo punto inizia da lì e usa solo i punti precedenti, così puoi confrontare la previsione con ciò che è accaduto.
   - **Fine previsione** è l'ultimo momento da prevedere. Vengono previsti al massimo 10.000 punti.
   - **Intervallo di confidenza** indica quanto è sicura la fascia, inizialmente 95%.
   - **Stagionalità** viene rilevata osservando i valori, oppure puoi impostare la lunghezza della stagione in punti, oppure scegliere nessuna. I valori devono contenere due stagioni complete.
   - **Riempi i punti mancanti con** indica che cosa ottiene un momento privo di valore: una linea retta tra i suoi vicini, oppure zero.
   - **Aggrega i duplicati usando** indica come vengono combinati i valori dello stesso momento: Media, Conteggio, CountA, Max, Mediana, Min o Somma.
   - **Includi statistiche di previsione** aggiunge una tabella con Alfa, Beta, Gamma, MASE, SMAPE, MAE e RMSE, che indicano quanto bene la previsione si adatta ai valori.
5. Se qualcosa non va, la finestra lo spiega con parole semplici (passaggi non uguali, troppi pochi punti, testo nei valori), e **Crea** resta disattivato.
6. Premi **Crea**.

Il nuovo foglio viene inserito prima di quello su cui ti trovavi. La sua tabella ha le colonne Sequenza temporale, Valori, Previsione, Limite di confidenza inferiore e Limite di confidenza superiore. La previsione e i limiti sono formule che usano `FORECAST.ETS` e `FORECAST.ETS.CONFINT` sulle colonne Sequenza temporale e Valori della tabella stessa, quindi vengono ricalcolati quando cambi un valore. Il grafico mostra i valori, la previsione e la fascia. Foglio di previsione è un unico passaggio che puoi annullare.

I risultati possono differire di qualche punto percentuale da quelli di altri programmi di fogli di calcolo, che usano un proprio metodo per adattare il livellamento; una previsione già presente in un file mantiene i valori memorizzati nel file finché non cambiano i dati da cui è letta.

Un file con più di 1.000.000 di punti non viene utilizzato.
