# Grafici
<!-- keywords: grafico, grafici, diagramma, grafico a colonne, grafico a barre, grafico a linee, grafico a torta, ciambella, area, dispersione, inserisci grafico, dati grafico, modifica dati, titolo grafico, legenda, etichette dati, tipo di grafico, formato grafico, assi, titolo asse, linee griglia, stili grafico, elementi grafico, layout, colori, stili, scambia righe e colonne, cambia tipo grafico, formato asse, barre di errore, linea di tendenza, filtri grafico -->

Un **grafico** trasforma i numeri in un'immagine, come colonne, una linea o fette di torta. Questo argomento spiega come inserire un grafico in una diapositiva, come digitare i suoi numeri e come cambiarne l'aspetto.

## Inserire un grafico in una diapositiva

1. Vai alla diapositiva in cui deve comparire il grafico.
2. Fai clic su **Inserisci > Grafico**, quindi scegli un tipo: colonne, colonne impilate, colonne 100% impilate, barre, barre impilate, linee, linee con indicatori, torta, ciambella, area, area impilata, dispersione, radar, radar con indicatori, radar riempito, massimo-minimo-chiusura, apertura-massimo-minimo-chiusura, volume-massimo-minimo-chiusura, volume-apertura-massimo-minimo-chiusura, bolle o bolle con effetto 3-D.

Un grafico **azionario** mostra i prezzi: per ogni categoria c'è una linea dal prezzo più alto a quello più basso, con un piccolo punto per la chiusura oppure, quando c'è l'apertura, una barra tra apertura e chiusura (chiara se il prezzo sale, scura se scende). Il grafico viene creato con le colonne così come sono, da sinistra a destra, e nulla verifica che i numeri corrispondano alla loro posizione; per questo inseriscili in quest'ordine: massimo, minimo e chiusura; apertura, massimo, minimo e chiusura; volume, massimo, minimo e chiusura; oppure volume, apertura, massimo, minimo e chiusura. Se le colonne sono in un altro ordine, il grafico viene comunque disegnato, ma i segni hanno un altro significato (il punto di chiusura va sulla terza colonna dei prezzi, e la scatola va dalla prima colonna dei prezzi all'ultima). Con il volume, il volume è rappresentato da colonne lette sull'asse sinistro e i prezzi sono letti su un secondo asse a destra. Se il numero di colonne non corrisponde al tipo, JeffPresentazione indica quante ne servono e non crea il grafico.

Un grafico a **bolle** mostra tre numeri per ogni punto: la posizione orizzontale (x), la posizione verticale (y) e la dimensione della bolla (grandezza). In JeffCrunch seleziona le celle con i valori x nella prima colonna, quindi, per ogni serie, una colonna di valori y e una colonna di grandezze, in modo che le colonne dopo la prima siano a coppie; un'ultima colonna rimasta libera è una serie le cui bolle hanno tutte la stessa dimensione (lo stesso vale per le righe, se le disponi in orizzontale). Con due sole colonne, tutte le bolle hanno la stessa dimensione. Una singola colonna o riga viene rifiutata con un messaggio e non viene creato alcun grafico. In JeffWrite, JeffDeck e JeffPub, **Modifica dati** elenca per prima i numeri x e poi, affiancati, i numeri y di ogni serie e le sue grandezze. La bolla più grande occupa circa un quarto dell'altezza dell'area di tracciamento del grafico, e ogni altra bolla viene disegnata in modo che sia la sua area, non la sua larghezza, a essere proporzionale alla grandezza. Una bolla di grandezza 0, senza grandezza o con una grandezza che non è un numero non viene disegnata, così come una bolla negativa, a meno che tu non scelga di mostrare le bolle negative; una bolla negativa visualizzata è bianca con un sottile contorno nero e ha le dimensioni che avrebbe senza il segno meno. Gli assi vengono allargati in modo che nessuna bolla venga tagliata, a meno che tu non li fissi; in quel caso le bolle vengono tagliate al bordo dell'area di tracciamento. L'**effetto 3-D** ombreggia ogni bolla come una sfera; le bolle restano cerchi piatti. Per cambiare il modo in cui sono disegnate le bolle, fai clic sul pulsante **Elementi grafico** (+) e scegli **Bolle**: **Scala dimensioni bolle** imposta la dimensione della bolla più grande, da 0 a 300 per cento (100 è la dimensione usuale, e le bolle crescono più lentamente del numero); **Mostra bolle negative** disegna le bolle di grandezza negativa; **La dimensione è l'area** oppure **La dimensione è la larghezza** indica che cosa rappresenta la grandezza. **Scambia righe e colonne** non è disponibile per un grafico a bolle, perché i suoi numeri x, y e le grandezze non sono dello stesso tipo. Se cambi un grafico in grafico a bolle, i suoi punti vengono collocati in base ai numeri delle categorie (oppure 1, 2, 3 se le categorie sono parole) e ricevono un'unica dimensione; se lo riporti al tipo precedente, le dimensioni vengono conservate. I grafici a bolle vengono disegnati solo con una parte delle bolle quando sono più di quante un'immagine possa mostrarne, e le più grandi vengono sempre conservate.

Un grafico **impilato** sovrappone le serie una sull'altra. Un grafico **100% impilato** fa sì che ogni pila abbia la stessa altezza, così vedi le proporzioni. Un grafico a **dispersione** colloca ogni punto dove indicano i suoi due numeri.

Il grafico viene inserito con numeri di esempio, al centro della diapositiva, e si apre la scheda **Formato grafico**. Un grafico è un oggetto come un'immagine o una forma: trascinalo per spostarlo, trascina un quadratino per cambiarne le dimensioni (il grafico viene ridisegnato per adattarsi, così il testo mantiene la forma giusta) e ruotalo con **Ruota** nel gruppo **Disegno** della scheda **Home**.

## Digitare i propri numeri

Seleziona il grafico e fai clic su **Formato grafico > Modifica dati**. Si apre una tabella.

- La prima colonna contiene le parole sotto i punti (le **categorie**), ad esempio i mesi.
- La prima riga contiene il nome di ogni **serie**, cioè un gruppo di numeri, ad esempio un prodotto.
- Le altre celle contengono i numeri.

Fai clic su **Aggiungi riga** o **Aggiungi colonna** per aggiungerne, oppure su **Rimuovi ultima riga** o **Rimuovi ultima colonna** per toglierne. Fai clic su **OK**. Se una cella non contiene un numero, il grafico non viene modificato e la barra di stato indica la riga interessata. Un grafico può avere fino a 200 categorie e 24 serie.

Per un grafico a dispersione, la prima colonna contiene i numeri che collocano i punti da sinistra a destra.

## Grafici salvati da un altro programma

Alcuni grafici salvati da altri programmi conservano i loro numeri in una piccola **cartella di lavoro** (un file di foglio di calcolo) memorizzata all'interno del file. Seleziona un grafico di questo tipo e fai clic su **Formato grafico > Modifica dati**. La tabella mostra le celle della cartella di lavoro che il grafico legge. Modifica un numero, un nome sotto un punto o il nome di una serie, quindi fai clic su **OK**. La modifica entra nella cartella di lavoro e nel grafico insieme, come un'unica operazione annullabile, così anche gli altri programmi mostrano i nuovi numeri.

Non puoi aggiungere o rimuovere righe o colonne di questo tipo di grafico, e **Dati grafico** e **Scambia righe e colonne** sono disattivati, perché il grafico è legato a quelle celle. Lo stesso accade quando il grafico legge celle di un altro file, un intervallo che non è una sola colonna o una sola riga, oppure celle che contengono una formula, una data o parole dove dovrebbe esserci un numero. Il comando è disattivato e la sua descrizione comandi spiega il motivo.

## Cambiare l'aspetto

Questi comandi si trovano nella scheda **Formato grafico**. Ognuno è una singola operazione annullabile, e il grafico conserva i suoi colori e il resto dell'aspetto.

- **Cambia tipo di grafico** trasforma il grafico in un altro tipo con gli stessi numeri. Per passare a un tipo azionario, le serie del grafico devono essere nell'ordine richiesto da quel tipo; se non lo sono, il programma indica l'ordine necessario e lascia il grafico invariato.
- **Titolo grafico** mostra o nasconde il titolo. **Modifica titolo grafico** ne cambia il testo.
- **Legenda** è la chiave che indica quale colore corrisponde a quale serie. Puoi collocarla a destra, in alto, a sinistra o in basso, oppure eliminarla.
- **Assi** mostra o nasconde la linea di parole sotto il grafico (le **categorie**) e la linea di numeri accanto a esso (i **valori**), e imposta un titolo per ciascuna. Un grafico a torta non ha assi.
- **Linee griglia** disegna linee leggere attraverso il grafico per aiutarti a seguire i numeri. Le linee **principali** si trovano in corrispondenza dei numeri principali sul lato, mentre le linee **secondarie** si trovano tra di esse.
- **Stili grafico** sceglie uno degli otto stili generali.
- **Etichette dati** scrive ogni numero sulla sua colonna, sul suo punto o sulla sua fetta.

## La scheda Grafico

Seleziona un grafico e accanto alla scheda **Formato grafico** si apre la scheda **Grafico**. Tutto ciò che si trova lì modifica il grafico in un'unica operazione annullabile.

- **Elementi grafico** aggiunge, toglie o colloca una parte del grafico: **Assi**, **Titoli asse**, **Titolo grafico**, **Etichette dati** (cosa contengono, dove si trovano e il segno tra di esse), **Linee griglia**, **Legenda**, **Barre di errore** (barre brevi che mostrano quanto un numero può differire), **Linee** (linee di caduta, linee massimo-minimo e barre di salita e discesa), **Tabella dati** (una griglia dei numeri sotto il grafico, con una colonna per ogni categoria; il suo elenco attiva e disattiva la tabella e imposta le linee tra le righe, quelle tra le colonne, il contorno e le chiavi della legenda, che mostrano accanto al nome il colore di ogni serie; è offerta per i grafici a colonne, a linee e ad area) e **Linea di tendenza** (una linea che mostra la direzione verso cui tendono i numeri, con la sua equazione se la desideri).
- **Layout** imposta più parti insieme, come il titolo, la legenda, le etichette e le linee griglia.
- **Colori** assegna alle serie un nuovo insieme di colori. **Stili** dà all'intero grafico un aspetto, come semplice, pulito, scuro o morbido.
- **Scambia righe e colonne** inverte i numeri: le serie diventano le parole sotto i punti, e quelle parole diventano le serie.
- **Dati grafico** elenca le serie. Seleziona quelle da disegnare, cambia i loro nomi e spostale in alto o in basso.
- **Modifica dati** apre la tabella dei numeri.
- **Tipo di grafico** mostra un'immagine di ogni tipo. Scegli un tipo per tutto il grafico, oppure un tipo per ogni serie, ad esempio colonne con una linea sopra.
- **Formatta elemento grafico** imposta il riempimento e il contorno dell'area del grafico, dell'area di tracciamento (il riquadro in cui stanno i segni) oppure di una singola serie. Per una linea, imposta anche se è curva e quale segno si trova su ogni punto.
- **Selezione corrente** elenca le parti del grafico: l'area del grafico, l'area di tracciamento e ogni serie. Scegline una, e si apre la finestra di formattazione su quella parte con **Formatta selezione**. **Ripristina per corrispondere allo stile** elimina ciò che era stato impostato sulla parte scelta e riassegna ciò che le dà lo stile del grafico. Per l'area del grafico si tratta del riempimento, del contorno e del colore del testo impostato da uno stile (il testo chiaro dello stile scuro torna al colore del testo del tema). Per l'area di tracciamento si tratta del riempimento e del contorno. Per una serie si tratta del colore (quello che le assegna la scelta Colori o lo stile del grafico), del contorno, dei segni come li prevede il tipo di grafico e dei colori dei suoi punti; una linea curva resta tale quando il tipo di grafico è curvo. Non modifica titoli, legenda, etichette, assi, linee griglia o dati, e non fa nulla su una parte già conforme. È un'operazione annullabile con Annulla.
- **Formato asse orizzontale** e **Formato asse verticale** impostano i numeri minimo e massimo, la dimensione di ogni passo, l'ordine, il punto in cui l'altro asse interseca, l'aspetto dei numeri e i segni di graduazione.

## I pulsanti accanto a un grafico

Tre piccoli pulsanti si trovano a destra di un grafico selezionato.

- **Elementi grafico** (il segno più) apre lo stesso menu di **Elementi grafico** nella scheda Grafico.
- **Stili e colori grafico** (il pennello) elenca gli insiemi di colori e gli stili.
- **Filtri grafico** (l'imbuto) elenca le serie. Deseleziona una serie per escluderla dall'immagine. Il file la conserva comunque, quindi torna visibile quando la selezioni di nuovo. Un grafico mantiene sempre almeno una serie visibile.

## Grafici in altre presentazioni

Un grafico in un file **.pptx** si apre come grafico modificabile quando contiene i propri numeri al suo interno. Se un grafico legge i numeri da un foglio di calcolo conservato con esso, puoi modificare tutto tranne i numeri. Un grafico con parti che JeffDeck non modifica, come gli effetti speciali, viene conservato così com'è.

## Salvataggio, stampa e PDF

- Un file **.pptx** conserva il grafico come grafico, quindi si apre come grafico qui e in altri programmi.
- Un file **.odp** non prevede un modo per conservare un grafico che si apra come grafico qui. JeffDeck salva il grafico come immagine, e il messaggio visualizzato dopo il salvataggio lo indica.
- **PDF** e la stampa disegnano il grafico come linee, forme e testo reale, non come immagine, quindi resta nitido a qualsiasi dimensione.
