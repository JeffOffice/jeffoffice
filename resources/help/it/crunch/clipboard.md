# Taglia, copia e incolla

<!-- keywords: taglia, copia, incolla, appunti, sposta, duplica, speciale, valori, formule, formati, trasponi, salta celle vuote, somma, sottrai, moltiplica, dividi, operazione, unite, testo, tabulazione, html, pagina web, altro programma, Esc, bordo tratteggiato, bordo, larghezze colonne, note, commenti, formati numero, tutto tranne i bordi, immagine, bitmap, copia come immagine, immagine stampata, come stampato, incolla collegamento, collegamento ipertestuale, importazione testo, testo delimitato, trascina testo, virgola, punto e virgola, csv, separatore, imposta incolla predefinito, incolla predefinito, larghezza fissa -->

**Copia** (**{key:Copy}**) inserisce negli Appunti una copia delle celle selezionate, un'area in cui il computer conserva un elemento alla volta. **Incolla** (**{key:Paste}**) inserisce il contenuto degli Appunti nelle celle, a partire dalla cella selezionata. **Taglia** (**{key:Cut}**) funziona come copia, ma al momento dell'incollaggio le celle vengono spostate e la posizione originaria viene svuotata.

Un bordo tratteggiato animato indica le celle copiate o tagliate. Premi **Esc** per eliminare il bordo: le celle non sono più pronte per essere incollate. Le celle tagliate vengono inoltre rilasciate se, prima dell'incollaggio, esegui un'altra modifica (digitazione, inserimento, annullamento): se vuoi ancora spostarle, tagliale di nuovo.

## Incollare all'interno di JeffCrunch

Vengono incollati tutti gli elementi: valori, formule, formati e celle unite. Una formula mantiene il riferimento alle stesse celle *relativamente alla propria posizione*. Esempio: copia **=A1*2** da B1 e incollala in B5: diventa **=A5*2**. Un riferimento con il segno del dollaro, come **$A$1**, resta invariato. Se selezioni un intervallo che è un multiplo esatto delle dimensioni di ciò che hai copiato, la copia viene ripetuta per riempirlo: copia una cella, seleziona venti celle, incolla, e tutte e venti riceveranno il contenuto.

Un numero incollato troppo largo per una colonna che conserva ancora la larghezza iniziale fa allargare la colonna.

## Taglia sposta le celle

Quando tagli le celle e le incolli, le celle vengono davvero spostate. Ogni formula che puntava a esse viene aggiornata e punta alla nuova posizione. Esempio: B1 contiene **=A1+A2**. Tagli A1:A2 e incolli in E4: B1 diventa **=E4+E5**. Il contenuto delle celle sovrascritte va perso (**Annulla** lo ripristina), e una formula che leggeva una di quelle celle mostra **#RIF!**, perché la cella che leggeva non esiste più. Se le celle tagliate sono solo una parte di una cella unita, oppure incolli sopra solo una parte di una cella unita, non viene spostato nulla: seleziona l'intera cella unita. Quando tagli celle e le incolli in un altro foglio, le formule continuano a leggere le celle che leggevano prima (indicando il foglio). Dopo un taglia e incolla gli Appunti vengono svuotati.

## Incolla speciale

**Ctrl+Alt+V**, oppure la freccia sotto **Incolla** nella scheda Home, consente di scegliere cosa incollare:

- **Tutto**, **Formule**, **Valori** o **Formati**. *Valori* trasforma una formula nel numero o nel testo che mostra. Le celle copiate da un'altra cartella di lavoro portano con sé il loro aspetto (caratteri, colori, riempimenti, bordi, allineamento e formati numero), così come apparivano lì, quindi una tabella copiata tra due cartelle di lavoro appare uguale in entrambe. Vengono incluse anche le celle unite e le formattazioni condizionali che si trovano all'interno delle celle copiate (una formattazione condizionale copre solo le celle copiate e sostituisce quelle delle celle in cui incolli). Quelle che leggono un altro foglio o un'altra cartella di lavoro vengono escluse, e JeffCrunch te lo segnala. Con **Tutto** vengono incluse anche le note e i collegamenti delle celle copiate (i collegamenti delle celle in cui incolli vengono sostituiti). Un collegamento a una posizione di una cartella di lavoro da cui hai copiato viene escluso se questa cartella non contiene tale foglio, e JeffCrunch te lo segnala. Incollando **Valori** o **Formule** non viene incluso nulla di tutto questo.
- **Corrispondi al tema di destinazione**: tutto, ma i colori e i caratteri che provengono dal tema della cartella di lavoro (come *Colore 1* o il carattere del corpo del testo) seguono la cartella di lavoro in cui incolli, invece di mantenere i colori e i caratteri che avevano nella cartella di lavoro di origine. Esempio: una cella riempita con *Colore 1*, che è blu nella prima cartella di lavoro e verde nella seconda, risulta verde. Se le due cartelle di lavoro hanno lo stesso tema, non cambia nulla.
- **Tutto tranne i bordi**: tutto, ma le celle mantengono i bordi che avevano.
- **Formule e formati numero** oppure **Valori e formati numero**: le formule (o i valori) vengono incollati insieme al modo in cui sono visualizzati i numeri, come percentuale o data, ma non i colori, i caratteri o i bordi. Le celle mantengono l'aspetto che avevano.
- **Larghezze colonne**: le colonne in cui incolli ricevono le larghezze delle colonne copiate.
- **Commenti e note**: le note delle celle copiate vengono inserite nelle celle in cui incolli. Nessun valore di cella cambia.
- Un'**operazione**: **Somma**, **Sottrai**, **Moltiplica** oppure **Dividi**. I numeri copiati vengono combinati con quelli già presenti nelle celle. Esempio: le celle contengono 10 e 20, hai copiato 5 e hai scelto *Moltiplica*: diventano 50 e 100.
- **Salta celle vuote**: le celle vuote della copia lasciano invariate le celle su cui cadono.
- **Trasponi**: le righe diventano colonne e le colonne diventano righe.

## Il pulsante Opzioni di incolla

Subito dopo aver incollato celle copiate in JeffCrunch compare un piccolo pulsante **Opzioni di incolla** accanto all'ultima cella incollata. Fai clic per scegliere un altro modo di inserire le stesse celle: **Mantieni formattazione di origine** (tutto), **Valori**, **Formule**, **Formattazione**, **Senza bordi**, **Corrispondi al tema di destinazione**, **Formule e formattazione numeri**, **Valori e formattazione numeri**, **Mantieni larghezze colonne di origine** oppure **Trasponi**. JeffCrunch annulla l'incollaggio e lo esegue di nuovo con l'opzione scelta. La modifica costituisce un unico passaggio: un solo **Annulla** elimina l'intero incollaggio, per quante volte tu abbia cambiato idea. Esempio: copia A1:B2, dove B1 contiene **=A1*2**, e incolla in F5. Scegli **Valori** e G5 contiene il numero 2 invece di **=F5*2**; scegli **Mantieni formattazione di origine** e la formula torna al suo posto.

Da tastiera, dopo un incollaggio premi il tasto **Ctrl** (il tasto **Control** su un Mac) per aprire il menu del pulsante, quindi usa i tasti freccia e **Invio** per scegliere. Il pulsante scompare quando modifichi una cella o un altro elemento della cartella di lavoro, copi un altro elemento, premi **Esc** oppure fai scorrere fuori dalla vista l'ultima cella incollata (ricompare quando torni a scorrere). Non viene proposto dopo un taglia e incolla, né per il testo proveniente da un altro programma.

## Incolla collegamento, Incolla come collegamento ipertestuale e Importa testo

Altre tre scelte si trovano nella freccia sotto **Incolla**. Funzionano sulle celle copiate nella stessa cartella di lavoro, tranne l'ultima.

- **Incolla collegamento** inserisce in ogni cella una formula che punta alla cella copiata. Esempio: copia A1:B2, seleziona D4 e usa **Incolla collegamento**: D4 diventa **=Foglio1!$A$1**. Quando A1 cambia, anche D4 cambia. Una cella copiata vuota mostra 0.
- **Incolla come collegamento ipertestuale** inserisce in ogni cella le stesse parole che mostra la cella copiata, rendendo ciascuna un collegamento alla cella copiata. Tieni premuto **Ctrl** e fai clic su una di esse per andare a quella cella. Funziona su un massimo di 2.000 celle alla volta.
- **Importa testo** serve per il testo proveniente da un altro programma. Apre la stessa finestra che si usa per aprire un file di testo: indichi cosa separa i campi (una virgola, una tabulazione, uno spazio, un punto e virgola, una barra verticale o altro), con quale carattere sono delimitati, la prima riga da usare e come leggere ogni colonna (così come è digitata, come testo, come data oppure esclusa). Alcuni testi allineano i campi in colonne della stessa larghezza, con spazi tra di esse. Seleziona **Le colonne hanno una larghezza fissa** e indica dove inizia ogni colonna: ogni riga viene tagliata in quei punti e gli spazi attorno a ciascun campo vengono eliminati. Scegli *testo* per una colonna di codici come 007, così gli zeri restano. I campi vengono inseriti nelle celle, a partire dalla cella selezionata, come un unico passaggio annullabile.

## Testo con virgole, punti e virgola o colonne

Quando il testo che incolli da un altro programma è chiaramente una tabella, JeffCrunch apre la stessa finestra usata per aprire un file di testo, così puoi verificare come viene suddiviso prima che qualcosa finisca nelle celle. Questo accade solo con **Incolla** semplice (**{key:Paste}**), mai con **Incolla speciale** o con una delle sue scelte. Accade quando il testo ha almeno due righe e nessuna tabulazione, e alternativamente: ogni riga ha lo stesso numero di campi, almeno tre, separati da virgole, punti e virgola o barre verticali, con un contenuto in ogni colonna (un campo tra virgolette può contenere una virgola); oppure i campi sono allineati in colonne della stessa larghezza, con gli stessi intervalli di spazi su ogni riga (almeno tre righe e almeno due intervalli). I numeri con separatore delle migliaia, come 1,234, e le righe di codice o gli elenchi che terminano con una virgola o un punto e virgola non vengono interpretati come tabella. La finestra si apre con la suddivisione che è stata rilevata nel testo. Se i numeri contengono virgole e i campi sono separati da punti e virgola, la virgola è il separatore decimale. Fai clic su **OK** per inserire i campi, oppure su **Annulla** per non inserire nulla.

Esempio: copia queste righe da un messaggio di posta elettronica.

    nome,qtà,prezzo
    Mela,12,1.50
    Pera,3,0.25

Incollandole con una terza colonna, come un prezzo, la finestra mostra tre colonne, con **Virgola** selezionata. Una frase su una riga, righe con un numero diverso di virgole o con solo due campi per riga vengono incollate come parole, senza finestra. Il testo con tabulazioni va direttamente nelle celle, come sempre. Per aprire la finestra con un testo qualsiasi, scegli **Importa testo** (vedi sopra).

Lo stesso accade quando trascini del testo da un altro programma e lo rilasci sulla griglia: viene inserito a partire dalla cella selezionata. Un rilascio in qualsiasi altro punto della finestra non fa nulla.

## Imposta incolla predefinito

**Imposta incolla predefinito** è l'ultima scelta nella freccia sotto **Incolla**. Stabilisce cosa inseriscono il pulsante **Incolla** e **{key:Paste}** quando hai copiato delle celle: tutto (all'inizio), oppure solo i valori, solo le formule, solo la formattazione, e così via. Esempio: scegli *Valori* e una formula copiata viene inserita come il numero che mostra. La scelta viene mantenuta per la volta successiva. Non modifica **Incolla speciale** né le scelte del menu, e il testo proveniente da altri programmi viene incollato così com'è. Scegli *Tutto* per tornare all'impostazione iniziale.

La stessa scelta si trova nella pagina **Modifica** di **Opzioni**, in due caselle: una per le celle copiate in questa cartella di lavoro e una per le celle copiate in un'altra cartella di lavoro. Finché non ne scegli una per le altre cartelle di lavoro, questa segue la prima.

## Il menu Incolla e le immagini

La freccia sotto **Incolla** elenca le scelte abituali e inoltre **Senza bordi**, **Corrispondi al tema di destinazione**, **Formule e formattazione numeri**, **Valori e formattazione numeri**, **Mantieni larghezze colonne di origine** e **Commenti e note**. Sono le stesse scelte di Incolla speciale, con un solo clic ciascuna.

La freccia accanto a **Copia** contiene **Copia come immagine** e **Copia come bitmap**. Ciascuna inserisce negli Appunti un'immagine delle celle selezionate, disegnata come le vedi, con la griglia. Una bitmap ha le dimensioni dello schermo. Un'immagine ha il doppio dei punti, quindi resta nitida quando viene ingrandita. **Copia come immagine stampata** disegna le celle come le mostrerebbe la carta: la griglia compare solo se l'impostazione di pagina prevede di stamparla. Incollala in JeffWrite o JeffDeck come immagine. Se le celle non entrano in un'unica immagine, seleziona un intervallo più piccolo.

## Tra programmi

Quando copi, JeffCrunch inserisce le celle negli Appunti anche come testo (celle separate da tabulazioni, una riga per ogni riga di celle) e come tabella per le pagine web, in modo che altri programmi possano utilizzarle. Quando incolli qualcosa che non proviene da JeffCrunch, come testo con tabulazioni o una tabella da una pagina web o da un altro foglio di calcolo, ogni campo viene inserito nella propria cella e interpretato come se lo avessi digitato: numeri, date e formule che iniziano con il segno di uguale. Copiando da un'altra cartella di lavoro aperta in JeffCrunch vengono portati valori, formule e l'aspetto delle celle (formati numero, caratteri, riempimenti, bordi e allineamento). Incollandole in JeffDeck o JeffPub, finiscono in una tabella che mantiene i caratteri, le sfumature, i bordi e i numeri così come appaiono (vedi **Incollare celle come tabella** nella Guida di quei programmi).

## Cosa non si può incollare

JeffCrunch ti avvisa e non modifica nulla quando l'incollaggio interesserebbe una parte di una **formula matrice**, la riga dei nomi di colonna di una **tabella**, celle bloccate di un **foglio protetto**, una posizione oltre la fine del foglio, oppure più di 100.000 celle. Una **formula matrice** completa può essere tagliata e spostata (seleziona tutte le sue celle); una sua parte, una tabella dati o la riga dei nomi di una tabella non possono esserlo.

## Il riquadro Appunti

Il riquadro Appunti conserva gli ultimi 24 elementi copiati o tagliati in questa finestra del programma, così puoi incollare un elemento più vecchio senza doverlo copiare di nuovo. Fai clic sulla piccola freccia nell'angolo del gruppo **Appunti** nella scheda **Home** (oppure premi **Alt**, poi **H**, poi **FO**) per aprirlo. Un pannello compare accanto alla pagina.

Ogni elemento mostra una piccola anteprima e il tipo di contenuto: testo, testo formattato, celle, un'immagine, forme o diapositive. Il più recente è in cima. Fai clic su un elemento per incollarlo dove si trovano il cursore o la selezione. Viene incollato come qualsiasi altro incollaggio: un passaggio di **Annulla** lo elimina e il pulsante Opzioni di incolla compare come di consueto.

- **Incolla tutto** incolla ogni elemento, dal più vecchio, in modo che siano nell'ordine in cui li hai copiati.
- **Elimina** rimuove l'elemento selezionato. **Cancella tutto** li rimuove tutti.
- Il riquadro raccoglie elementi solo mentre è aperto. Per continuare a raccoglierli dopo averlo chiuso, seleziona **Continua a raccogliere elementi quando questo riquadro è chiuso**. La scelta viene ricordata e la raccolta parte all'avvio del programma, prima che tu apra il riquadro.
- Per raccogliere anche ciò che copi in altri programmi, seleziona **Raccogli anche ciò che viene copiato in altri programmi**. Vengono conservati solo testo semplice e immagini, e l'opzione si disattiva di nuovo ogni volta che apri il programma. Con questa opzione attiva, una copia fatta in un altro programma viene letta per intero prima che JeffCrunch decida se conservarla, quindi una copia molto grande può far pausare il programma per un momento e occupare tanta memoria quanta ne occupa la copia. Viene letta solo una forma: il suo testo, se ne ha, altrimenti un'immagine. Con l'opzione disattivata, nulla copiato in altri programmi viene letto.

Gli elementi sono conservati solo nella memoria del programma. Nulla viene salvato in un file, e l'elenco viene svuotato quando chiudi l'ultima finestra del programma. Un elemento resta nell'elenco anche dopo la chiusura del documento da cui proviene. Un elemento più grande di 8 MB non viene conservato, e il riquadro te lo segnala; un'immagine conta 4 byte per ogni punto (pixel), quindi un'immagine di più di circa 2 milioni di pixel è troppo grande. Tutti gli elementi insieme sono limitati a 64 MB, e quelli più vecchi vengono eliminati per primi. Ciò che un gestore di password contrassegna come segreto non viene mai conservato.
