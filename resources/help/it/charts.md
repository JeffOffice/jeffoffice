# Grafici
<!-- keywords: grafico, grafici, diagramma, istogramma, grafico a colonne, grafico a barre, grafico a linee, grafico a torta, ciambella, area, dispersione, inserisci grafico, grafico da file, importa grafico, dati grafico, modifica dati, titolo grafico, legenda, etichette dati, tipo di grafico, formato grafico, assi, titolo asse, linee della griglia, stile grafico, linea di tendenza, barre di errore, colori grafico, layout rapido, formato elemento grafico -->

Un **grafico** trasforma i numeri in un'immagine, come colonne, una linea o fette di una torta. Questo argomento spiega come inserire un grafico in una pagina, come digitarne i numeri e come cambiarne l'aspetto.

## Inserire un grafico in una pagina

1. Vai alla pagina in cui deve trovarsi il grafico.
2. Fai clic su **Inserisci > Grafico** e scegli un tipo: colonne, colonne impilate, colonne impilate al 100%, barre, barre impilate, linee, linee con indicatori, torta, ciambella, area, area impilata, dispersione, radar, radar con indicatori, radar riempito, massimo-minimo-chiusura, apertura-massimo-minimo-chiusura, volume-massimo-minimo-chiusura, volume-apertura-massimo-minimo-chiusura, a bolle o a bolle con effetto 3-D.

Un grafico **azionario** mostra i prezzi: per ogni categoria una linea va dal prezzo più alto a quello più basso, con un piccolo punto per la chiusura oppure, quando c'è anche l'apertura, una barra tra apertura e chiusura (chiara per un rialzo, scura per un ribasso). Il grafico viene creato dalle colonne esattamente come sono, da sinistra a destra, e nessuno verifica che i numeri corrispondano alla loro posizione; perciò inseriscili in quest'ordine: massimo, minimo e chiusura; apertura, massimo, minimo e chiusura; volume, massimo, minimo e chiusura; oppure volume, apertura, massimo, minimo e chiusura. Se le colonne sono in un altro ordine il grafico viene comunque disegnato, ma i segni hanno un altro significato (il punto di chiusura va sulla terza colonna dei prezzi e la scatola va dalla prima alla ultima colonna dei prezzi). Con il volume, il volume è rappresentato dalle colonne lette sull'asse di sinistra e i prezzi sono letti su un secondo asse a destra. Se il numero di colonne non corrisponde al tipo, JeffOffice indica quante ne servono e non crea alcun grafico.

Un grafico **a bolle** mostra tre numeri per ogni punto: quanto si trova lontano in orizzontale (x), quanto è alto (y) e quanto è grande la sua bolla (dimensione). In JeffCrunch seleziona le celle con i valori x nella prima colonna e poi, per ogni serie, una colonna di valori y e una colonna di dimensioni, in modo che le colonne dopo la prima siano a coppie; un'ultima colonna rimasta è una serie le cui bolle hanno tutte la stessa dimensione (la stessa regola vale per le righe). Con solo due colonne, tutte le bolle hanno la stessa dimensione. Una singola colonna o riga viene rifiutata con un messaggio e non viene creato alcun grafico. In Write, Deck e Pub, **Modifica dati** elenca per prima i numeri x e poi, affiancati, i numeri y di ogni serie e le sue dimensioni. La bolla più grande occupa circa un quarto dell'altezza dell'area di tracciamento del grafico, e ogni altra bolla è disegnata in modo che sia la sua area, non la sua larghezza, a essere proporzionale alla dimensione. Una bolla di dimensione 0, senza dimensione o con una dimensione che non è un numero non viene disegnata; non viene disegnata neppure una bolla negativa, a meno che tu non scelga di mostrare le bolle negative. Una bolla negativa mostrata è bianca con un sottile contorno nero e ha la dimensione del suo valore senza il segno meno. Gli assi vengono resi abbastanza ampi perché nessuna bolla venga tagliata, a meno che tu non li fissi; in quel caso le bolle vengono tagliate al bordo dell'area di tracciamento. L'**effetto 3-D** ombreggia ogni bolla come una sfera; le bolle restano cerchi piatti. Per cambiare il modo in cui sono disegnate le bolle, fai clic sul pulsante **Elementi grafico** (+) e scegli **Bolle**: **Scala dimensioni bolle** imposta la dimensione della bolla più grande, da 0 a 300 per cento (100 è la dimensione usuale, e le bolle crescono più lentamente del numero); **Mostra bolle negative** disegna le bolle di dimensione negativa; **La dimensione è l'area** o **La dimensione è la larghezza** indica che cosa rappresenta la dimensione. **Scambia righe e colonne** non è offerto per un grafico a bolle, perché i suoi numeri x, y e le dimensioni non sono dello stesso tipo. Cambiando un grafico in un grafico a bolle, i suoi punti vengono collocati in base ai numeri delle categorie (oppure 1, 2, 3 per le parole) e ricevono una sola dimensione; tornando indietro, le dimensioni vengono mantenute. I grafici a bolle vengono disegnati a partire da una parte delle bolle quando sono più di quante un'immagine possa mostrarne, e quelle più grandi vengono sempre conservate.

Un grafico **impilato** sovrappone le serie una sull'altra. Un grafico **impilato al 100%** rende ogni pila della stessa altezza, così vedi le proporzioni. Un grafico **a dispersione** colloca ogni punto dove indicano i suoi due numeri.

Il grafico viene inserito con numeri di esempio, al centro della pagina, e si apre la scheda **Formato grafico**. Un grafico è un oggetto come un'immagine o una forma: trascinalo per spostarlo, trascina una maniglia per cambiarne le dimensioni (il grafico viene ridisegnato per adattarsi, così le sue parole mantengono la forma corretta) e ruotalo con **Ruota** nel gruppo **Disponi**.

## Importare un grafico da un file

Fai clic su **Inserisci > Grafico > Da file** e scegli una presentazione (.pptx), un documento (.docx) o una cartella di lavoro (.xlsx). Se il file contiene un solo grafico, questo viene inserito. Se ne contiene di più, un elenco mostra dove si trova ognuno (la diapositiva, il foglio o il paragrafo che lo precede): scegline uno e fai clic su **OK**. Vengono elencati al massimo i primi 200 grafici, e l'elenco indica quando ce ne sono di più.

- Il grafico viene inserito al centro della pagina come un'unica operazione annullabile.
- Un grafico proveniente da una presentazione o da un documento porta con sé la sua cartella di lavoro. Quando la griglia può contenere i suoi numeri, **Modifica dati** modifica le celle, come per qualsiasi grafico che abbia una cartella di lavoro.
- Un grafico proveniente da una cartella di lavoro porta con sé i numeri che mostra, non le celle della cartella di lavoro, e la barra di stato lo segnala. Quando la griglia può contenere questi numeri, **Modifica dati** li modifica qui, mai nella cartella di lavoro.
- Il grafico è una copia. Non viene conservato alcun collegamento al file, e una modifica successiva del file non lo raggiunge. Una cartella di lavoro a cui il grafico fa riferimento con un nome di file o un indirizzo web non viene mai aperta: il grafico conserva i numeri che mostra e la barra di stato indica che non ha potuto conservare la propria cartella di lavoro.
- Alcuni grafici vengono inseriti in sola lettura: il grafico viene mostrato così com'è, i suoi numeri non possono essere modificati qui, e la barra di stato spiega il motivo (ad esempio, il grafico contiene parti conservate così come sono, oppure legge celle che la griglia non può seguire). I comandi per i suoi numeri sono disattivati, e le loro descrizioni lo dicono.
- Un grafico di un tipo che non può ancora essere disegnato viene elencato, ma sceglierlo non inserisce nulla, e un messaggio lo indica.

## Digitare i propri numeri

Seleziona il grafico e fai clic su **Formato grafico > Modifica dati**. Si apre una tabella.

- La prima colonna contiene le parole sotto i punti (le **categorie**), come i mesi.
- La prima riga contiene il nome di ogni **serie**, cioè di un insieme di numeri, come un prodotto.
- Le altre celle contengono i numeri.

Fai clic su **Aggiungi riga** o **Aggiungi colonna** per aggiungerne, oppure su **Rimuovi ultima riga** o **Rimuovi ultima colonna** per toglierne. Fai clic su **OK**. Se una cella non contiene un numero, il grafico non viene modificato e la barra di stato indica la riga. Un grafico può avere fino a 200 categorie e 24 serie.

Per un grafico a dispersione, la prima colonna contiene i numeri che collocano i punti da sinistra a destra.

Un grafico creato qui conserva anche una piccola cartella di lavoro (un file di foglio di calcolo) all'interno del file, con le stesse parole e gli stessi numeri, così un altro programma può aprire i dati del grafico. Le parole in un grafico possono contenere al massimo 256 caratteri, e un a capo o un altro carattere di controllo diventa uno spazio. Una serie senza nome viene chiamata **Serie1**, **Serie2** e così via. Quando il documento contiene già il numero massimo di cartelle di lavoro che può conservare, la barra di stato indica che il grafico non ha potuto conservare la propria cartella di lavoro, e il grafico conserva i suoi numeri al proprio interno.

## Cambiare l'aspetto

Questi comandi si trovano nella scheda **Formato grafico**. Ciascuno è un'unica operazione annullabile, e il grafico mantiene i suoi colori e il resto del suo aspetto.

- **Cambia tipo di grafico** trasforma il grafico in un altro tipo con gli stessi numeri. Per passare a un tipo azionario, le serie del grafico devono essere nell'ordine che quel tipo richiede; se non lo sono, il programma te lo indica e lascia il grafico com'è.
- **Titolo grafico** mostra o nasconde il titolo. **Modifica titolo grafico** ne cambia il testo.
- **Legenda** è la chiave che indica quale colore corrisponde a quale serie. Mettila a destra, in alto, a sinistra o in basso, oppure rimuovila.
- **Assi** mostra o nasconde la linea di parole sotto il grafico (le **categorie**) e la linea di numeri accanto (i **valori**), e imposta un titolo per ciascuna. Un grafico a torta non ha assi.
- **Linee della griglia** traccia linee leggere sul grafico per aiutare l'occhio a seguire i numeri. Le linee **principali** si trovano in corrispondenza dei numeri principali sul lato, mentre le linee **secondarie** si trovano tra di esse.
- **Stili grafico** sceglie uno degli otto stili generali.
- **Etichette dati** scrive ogni numero sulla sua colonna, sul suo punto o sulla sua fetta.

## Aggiungere linee di tendenza, barre di errore e colori

Seleziona il grafico. Accanto ad esso compaiono tre piccoli pulsanti, e gli stessi comandi si trovano nella scheda **Formato grafico**.

- **Elementi grafico** (il pulsante più) aggiunge o toglie una parte del grafico: il titolo, le etichette, una tabella dei numeri e altro. La voce **Linea di tendenza** traccia una linea attraverso i punti che indica dove sono diretti (lineare, esponenziale e altri tipi), e può scrivere sul grafico l'equazione della linea. La voce **Barre di errore** traccia una piccola barra su ogni punto per indicare di quanto il numero reale potrebbe differire da quello mostrato: un valore fisso, una percentuale oppure una dispersione dei numeri.
- **Layout rapido** sceglie una delle diverse disposizioni predefinite di titolo, legenda ed etichette.
- **Colori** cambia i colori in cui sono disegnate le serie. **Stili** (il pulsante a pennello) sceglie un aspetto generale.
- **Filtri grafico** (il pulsante a imbuto) nasconde una serie senza eliminarne i numeri.
- **Formato grafico** apre una finestra per l'aspetto di una parte: l'intero grafico, l'area di tracciamento o una serie. **Formato asse orizzontale** e **Formato asse verticale** impostano l'intervallo, i passi e il formato dei numeri di un asse.
- **Selezione corrente** elenca le parti del grafico: l'area del grafico, l'area di tracciamento e ogni serie. Scegline una e **Formatta selezione** apre la finestra di formato su quella parte. **Ripristina per corrispondere allo stile** elimina ciò che era stato impostato sulla parte scelta e riporta quello che le assegna lo stile del grafico. Per l'area del grafico si tratta del riempimento, della linea e del colore del testo impostato da uno stile (il testo chiaro dell'aspetto scuro torna al colore del testo del tema). Per l'area di tracciamento si tratta del riempimento e della linea. Per una serie si tratta del colore (quello assegnato dalla scelta Colori o dallo stile del grafico), del contorno, dei suoi indicatori come li prevede il tipo di grafico e dei colori dei suoi punti; una linea smussata resta tale se il tipo di grafico è smussato. Non modifica titoli, legenda, etichette, assi, linee della griglia né i dati, e non fa nulla su una parte che già corrisponde. È un'unica operazione annullabile.
- **Modifica dati** e **Scambia righe e colonne** cambiano quali numeri sono le serie e quali sono le categorie.

Ciascuno di questi comandi è un'unica operazione annullabile.

## Salvataggio, stampa e PDF

- Un file **.jpub** conserva il grafico come grafico, così puoi aprirlo più tardi e modificarne i numeri.
- Un file **.pub** non può contenere un grafico che altri programmi aprono come grafico. JeffPub salva il grafico come immagine di esso e ti indica quanti grafici ha salvato in questo modo. Conserva una copia **.jpub** se in seguito vuoi modificare i numeri.
- Il **PDF** e la stampa disegnano il grafico come linee, forme e testo reale, non come immagine, così resta nitido a qualsiasi dimensione.
