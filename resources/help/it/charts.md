# Grafici
<!-- keywords: grafico, grafici, diagramma, grafico a colonne, grafico a barre, grafico a linee, grafico a torta, grafico a ciambella, grafico ad area, grafico a dispersione, inserisci grafico, dati grafico, modifica dati, titolo grafico, legenda, etichette dati, tipo di grafico, formato grafico, assi, titolo asse, linee della griglia, stile grafico, linea di tendenza, barre di errore, colori grafico, layout rapido, formato parte grafico -->

Un **grafico** trasforma i numeri in un'immagine, come colonne, una linea o fette di una torta. Questo argomento spiega come inserire un grafico in una pagina, come digitare i suoi numeri e come cambiarne l'aspetto.

## Inserire un grafico in una pagina

1. Vai alla pagina in cui deve trovarsi il grafico.
2. Fai clic su **Inserisci > Grafico** e scegli un tipo: colonne, colonne impilate, colonne impilate al 100%, barre, barre impilate, linee, linee con indicatori, torta, ciambella, area, area impilata, dispersione, radar, radar con indicatori, radar riempito, massimo-minimo-chiusura, apertura-massimo-minimo-chiusura, volume-massimo-minimo-chiusura, volume-apertura-massimo-minimo-chiusura, bolle o bolle con effetto 3-D.

Un grafico **azionario** mostra i prezzi: per ogni categoria una linea che va dal prezzo più alto a quello più basso, con un piccolo punto per la chiusura oppure, se è presente l'apertura, una barra tra apertura e chiusura (chiara in caso di rialzo, scura in caso di ribasso). Il grafico viene creato dalle colonne esattamente nell'ordine in cui si trovano, da sinistra a destra, e nessuna verifica controlla che i numeri siano adatti alla loro posizione; quindi inseriscili in quest'ordine: massimo, minimo e chiusura; apertura, massimo, minimo e chiusura; volume, massimo, minimo e chiusura; oppure volume, apertura, massimo, minimo e chiusura. Se le colonne sono in un altro ordine, il grafico viene comunque disegnato, ma i segni hanno un altro significato (il punto della chiusura va sulla terza colonna dei prezzi, e la scatola va dalla prima colonna dei prezzi all'ultima). Con il volume, questo è letto sull'asse sinistro come colonne, mentre i prezzi sono letti su un secondo asse a destra. Se il numero di colonne non corrisponde al tipo, JeffPub indica quante ne servono e non crea alcun grafico.

Un grafico **a bolle** mostra tre numeri per ogni punto: la posizione orizzontale (x), la posizione verticale (y) e la dimensione della bolla. In JeffCrunch, seleziona le celle con i valori x nella prima colonna e poi, per ogni serie, una colonna di valori y e una colonna di dimensioni, in modo che le colonne dopo la prima siano a coppie; un'ultima colonna rimasta libera è una serie le cui bolle hanno tutte la stessa dimensione (lo stesso vale, ruotato, per le righe). Con due sole colonne, ogni bolla ha la stessa dimensione. Una sola colonna o riga viene rifiutata con un messaggio e non viene creato alcun grafico. In Write, Deck e Pub, **Modifica dati** elenca per primi i numeri x e poi, affiancati, i numeri y di ogni serie e le sue dimensioni. La bolla più grande occupa circa un quarto dell'altezza dell'area del grafico, e ogni altra bolla è disegnata in modo che sia la sua area, non la sua larghezza, a essere proporzionale alla dimensione. Una bolla di grandezza 0, senza grandezza o con una grandezza che non è un numero non viene disegnata; non viene disegnata nemmeno una bolla negativa, a meno che tu non scelga di mostrare le bolle negative. Una bolla negativa mostrata è bianca con un contorno nero sottile e ha la dimensione del suo valore senza il segno meno. Gli assi vengono resi abbastanza ampi perché nessuna bolla venga tagliata, a meno che tu non li fissi; in quel caso le bolle vengono tagliate al bordo dell'area del grafico. L'**effetto 3-D** ombreggia ogni bolla come una sfera; le bolle restano cerchi piatti. Per cambiare il modo in cui le bolle sono disegnate, fai clic sul pulsante **Elementi grafico** (+) e scegli **Bolle**: **Scala dimensioni bolle** imposta la dimensione della bolla più grande, da 0 a 300 percento (100 è la dimensione usuale, e le bolle crescono più lentamente del numero); **Mostra bolle negative** disegna le bolle di dimensione negativa; **La dimensione è l'area** oppure **La dimensione è la larghezza** indica che cosa rappresenta la dimensione. **Scambia righe e colonne** non è proposto per un grafico a bolle, perché i suoi numeri x, y e le dimensioni non sono dello stesso tipo. Trasformare un grafico in un grafico a bolle colloca i punti in base ai numeri delle categorie (oppure 1, 2, 3 se le categorie sono parole) e assegna loro un'unica dimensione; tornando al tipo precedente, le dimensioni vengono mantenute. I grafici a bolle vengono disegnati solo in parte quando le bolle sono più di quante un'immagine possa mostrare, e le più grandi vengono sempre conservate.

Un grafico **a barre impilate** sovrappone le serie una sull'altra. Un grafico **impilato al 100%** rende ogni colonna della stessa altezza, così vedi le quote. Un grafico **a dispersione** pone ogni punto dove indicano i suoi due numeri.

Il grafico viene inserito con dei numeri di esempio, al centro della pagina, e si apre la scheda **Formato grafico**. Un grafico è un oggetto come un'immagine o una forma: trascinalo per spostarlo, trascina una maniglia per cambiarne le dimensioni (il grafico viene ridisegnato per adattarsi, così le sue parole mantengono la forma corretta) e ruotalo con **Ruota** nel gruppo **Disponi**.

## Digitare i propri numeri

Seleziona il grafico e fai clic su **Formato grafico > Modifica dati**. Si apre una tabella.

- La prima colonna contiene le parole sotto i punti (le **categorie**), ad esempio i mesi.
- La prima riga contiene il nome di ogni **serie**, cioè un insieme di numeri, ad esempio un prodotto.
- Le altre celle contengono i numeri.

Fai clic su **Aggiungi riga** o **Aggiungi colonna** per aggiungerne altre, oppure su **Elimina ultima riga** o **Elimina ultima colonna** per rimuoverne. Fai clic su **OK**. Se una cella non contiene un numero, il grafico non viene modificato e la barra di stato indica la riga. Un grafico può avere fino a 200 categorie e 24 serie.

In un grafico a dispersione, la prima colonna contiene i numeri che collocano i punti da sinistra a destra.

## Cambiare l'aspetto

Questi comandi si trovano nella scheda **Formato grafico**. Ognuno è un solo passaggio annullabile, e il grafico mantiene i suoi colori e il resto dell'aspetto.

- **Cambia tipo di grafico** trasforma il grafico in un altro tipo con gli stessi numeri. Per passare a un tipo azionario, le serie del grafico devono trovarsi nell'ordine richiesto da quel tipo; se non è così, il programma te lo indica e lascia il grafico com'è.
- **Titolo grafico** mostra o nasconde il titolo. **Modifica titolo grafico** ne cambia il testo.
- **Legenda** è la chiave che indica quale colore corrisponde a quale serie. Mettila a destra, in alto, a sinistra o in basso, oppure eliminala.
- **Assi** mostra o nasconde la linea di parole sotto il grafico (le **categorie**) e la linea di numeri accanto a essa (i **valori**), e imposta un titolo per ciascuna. Un grafico a torta non ha assi.
- **Linee della griglia** disegna linee sottili attraverso il grafico per aiutarti a seguire i numeri. Le linee **principali** si trovano in corrispondenza dei numeri principali sul lato, e le linee **secondarie** si trovano tra di esse.
- **Stili grafico** sceglie uno degli otto stili complessivi.
- **Etichette dati** scrive ogni numero sulla sua colonna, sul suo punto o sulla sua fetta.

## Aggiungere linee di tendenza, barre di errore e colori

Seleziona il grafico. Accanto ad esso compaiono tre piccoli pulsanti, e gli stessi comandi si trovano nella scheda **Formato grafico**.

- **Elementi grafico** (il pulsante con il segno più) aggiunge o toglie una parte del grafico: il titolo, le etichette, una tabella dei numeri e altro. La voce **Linea di tendenza** disegna una linea che attraversa i punti e mostra la direzione in cui si stanno muovendo (lineare, esponenziale e altri tipi), e può scrivere sul grafico l'equazione della linea. La voce **Barre di errore** disegna una piccola barra in ogni punto per indicare quanto il numero vero possa discostarsi da quello mostrato: una quantità fissa, una percentuale oppure una dispersione dei numeri.
- **Layout** sceglie uno dei diversi schemi pronti di posizione di titolo, legenda ed etichette.
- **Colori** cambia i colori con cui sono disegnate le serie. **Stili** (il pulsante a pennello) sceglie un aspetto complessivo.
- **Filtri grafico** (il pulsante a imbuto) nasconde una serie senza eliminarne i numeri.
- **Formato grafico** apre una finestra per l'aspetto di una parte: l'intero grafico, l'area di tracciamento o una serie. **Formato asse orizzontale** e **Formato asse verticale** impostano l'intervallo, i passi e il formato dei numeri di un asse.
- **Selezione corrente** elenca le parti del grafico: l'area del grafico, l'area di tracciamento e ciascuna serie. Scegline una e **Formato selezione** apre la finestra di formato su quella parte. **Ripristina per corrispondere allo stile** annulla ciò che era stato impostato sulla parte scelta e le riassegna ciò che lo stile del grafico le attribuisce. Per l'area del grafico si tratta di riempimento, linea e colore del testo impostati da uno stile (il testo chiaro dello stile scuro torna al colore del testo del tema). Per l'area di tracciamento si tratta di riempimento e linea. Per una serie si tratta del colore (quello che le assegna la scelta Colori o lo stile del grafico), del contorno, dei suoi indicatori come li prevede il tipo di grafico e dei colori dei suoi punti; una linea smussata resta tale se il tipo di grafico è smussato. Non modifica titoli, legenda, etichette, assi, linee della griglia né i dati, e non fa nulla su una parte che già corrisponde allo stile. È un passaggio annullabile.
- **Modifica dati** e **Scambia righe e colonne** cambiano quali numeri sono le serie e quali le categorie.

Ognuno di questi è un passaggio annullabile.

## Salvataggio, stampa e PDF

- Un file **.jpub** conserva il grafico come grafico, così puoi aprirlo più tardi e cambiarne i numeri.
- Un file **.pub** non può contenere un grafico che altri programmi aprano come grafico. JeffPub salva il grafico come immagine e ti indica quanti grafici ha salvato in questo modo. Conserva una copia **.jpub** se vuoi cambiare i numeri in seguito.
- **PDF** e la stampa disegnano il grafico come linee, forme e testo reale, non come immagine, così resta nitido a qualsiasi dimensione.
