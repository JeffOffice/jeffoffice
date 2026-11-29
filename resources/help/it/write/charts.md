# Grafici
<!-- keywords: grafico, grafici, diagramma, istogramma, grafico a colonne, grafico a barre, grafico a linee, grafico a torta, grafico a ciambella, area, dispersione, inserisci grafico, dati grafico, modifica dati, titolo grafico, legenda, etichette dati, tipo di grafico, formato grafico, assi, titolo asse, linee della griglia, stile grafico, elementi grafico, layout, colori, aspetto, scambia righe e colonne, tipo grafico, formato asse, barre di errore, linea di tendenza, filtri grafico, elementi del grafico -->

Un **grafico** trasforma i numeri in un'immagine, come colonne, una linea o fette di una torta. Questo argomento spiega come inserire un grafico in un documento, come digitarne i numeri e come cambiarne l'aspetto.

## Inserire un grafico

1. Posiziona il cursore nel punto in cui deve comparire il grafico.
2. Fai clic su **Inserisci > Grafico** e scegli un tipo: colonne, colonne impilate, colonne impilate al 100%, barre, barre impilate, linee, linee con indicatori, torta, ciambella, aree, aree impilate, dispersione, radar, radar con indicatori, radar riempito, massimo-minimo-chiusura, apertura-massimo-minimo-chiusura, volume-massimo-minimo-chiusura, volume-apertura-massimo-minimo-chiusura, bolle o bolle con effetto 3-D.

Un grafico **azioni** mostra i prezzi: una linea per ogni categoria dal prezzo più alto a quello più basso, con un piccolo punto per la chiusura oppure, quando c'è l'apertura, una barra tra apertura e chiusura (chiara per un aumento, scura per un calo). Il grafico viene creato con le colonne così come sono, da sinistra a destra, e nessun controllo verifica che i numeri siano adatti alla loro posizione; perciò disponili in questo ordine: massimo, minimo e chiusura; apertura, massimo, minimo e chiusura; volume, massimo, minimo e chiusura; oppure volume, apertura, massimo, minimo e chiusura. Se le colonne sono in un altro ordine il grafico viene comunque disegnato, ma i segni hanno un significato diverso (il punto della chiusura va sulla terza colonna dei prezzi e la scatola va dalla prima colonna dei prezzi all'ultima). Con il volume, il volume è rappresentato dalle colonne lette sull'asse di sinistra e i prezzi sono letti su un secondo asse a destra. Se il numero di colonne non corrisponde al tipo, JeffOffice indica quante ne servono e non crea alcun grafico.

Un grafico a **bolle** mostra tre numeri per ogni punto: quanto è distante in orizzontale (x), quanto è alto (y) e quanto è grande la sua bolla (dimensione). In JeffCrunch, seleziona le celle con i valori x nella prima colonna e poi, per ogni serie, una colonna di valori y e una colonna di dimensioni, in modo che le colonne dopo la prima siano a coppie; un'ultima colonna rimasta libera è una serie le cui bolle hanno tutte la stessa dimensione (lo stesso vale, ruotato, per le righe). Con due sole colonne, ogni bolla ha la stessa dimensione. Una sola colonna o una sola riga viene rifiutata con un messaggio e non viene creato alcun grafico. In Write, Deck e Pub, **Modifica dati** elenca per prima i numeri x e poi, affiancati, i numeri y di ogni serie e le sue dimensioni. La bolla più grande occupa circa un quarto dell'altezza dell'area di tracciamento del grafico, e ogni altra bolla viene disegnata in modo che sia la sua area, non la sua larghezza, a essere proporzionale alla dimensione. Una bolla di dimensione 0, senza dimensione o con una dimensione che non è un numero non viene disegnata, e neanche una bolla negativa, a meno che tu non scelga di mostrare le bolle negative; una bolla negativa mostrata è bianca con un sottile contorno nero e ha la dimensione che avrebbe senza il segno meno. Gli assi vengono resi abbastanza ampi perché nessuna bolla venga tagliata, a meno che tu non li fissi; in quel caso le bolle vengono tagliate al bordo dell'area di tracciamento. L'**effetto 3-D** ombreggia ogni bolla come una sfera; le bolle restano cerchi piatti. Per cambiare il modo in cui le bolle vengono disegnate, fai clic sul pulsante **Elementi grafico** (+) e scegli **Bolle**: **Scala dimensioni bolle** imposta quanto è grande la bolla più grande, da 0 a 300 percento (100 è la dimensione abituale, e le bolle crescono più lentamente del numero); **Mostra bolle negative** disegna le bolle di dimensione negativa; **La dimensione è l'area** oppure **La dimensione è la larghezza** stabilisce che cosa rappresenta la dimensione. **Scambia righe e colonne** non è disponibile per un grafico a bolle, perché i suoi numeri x, y e le dimensioni non sono dello stesso tipo. Trasformando un grafico in un grafico a bolle, i suoi punti vengono posizionati in base ai numeri delle categorie (oppure 1, 2, 3 se le categorie sono parole) e ricevono tutti una sola dimensione; riportandolo al tipo precedente, le dimensioni vengono conservate. I grafici a bolle vengono disegnati a partire da una parte delle bolle quando sono più di quante un'immagine possa mostrare, e le più grandi vengono sempre conservate.

Un grafico **impilato** sovrappone le serie una sull'altra. Un grafico **impilato al 100%** fa sì che ogni pila abbia la stessa altezza, così vedi le quote. Un grafico a **dispersione** mette ogni punto dove indicano i suoi due numeri.

Il grafico viene inserito con numeri di esempio, allineato al testo, come una lettera grande. Si apre la scheda **Formato grafico**.

## Digitare i propri numeri

Seleziona il grafico e fai clic su **Formato grafico > Modifica dati**. Si apre una tabella.

- La prima colonna contiene le parole sotto i punti (le **categorie**), ad esempio i mesi.
- La prima riga contiene il nome di ogni **serie**, cioè un insieme di numeri, ad esempio un prodotto.
- Le altre celle contengono i numeri.

Fai clic su **Aggiungi riga** o **Aggiungi colonna** per aggiungerne, oppure su **Elimina ultima riga** o **Elimina ultima colonna** per toglierne. Fai clic su **OK**. Se una cella non contiene un numero, il grafico non viene modificato e la barra di stato indica la riga interessata. Un grafico può avere fino a 200 categorie e 24 serie.

Per un grafico a dispersione, la prima colonna contiene i numeri che posizionano i punti da sinistra a destra.

## Grafici salvati da un altro programma

Alcuni grafici salvati da altri programmi conservano i loro numeri in una piccola **cartella di lavoro** (un file di foglio di calcolo) memorizzata all'interno del file. Seleziona questo tipo di grafico e fai clic su **Formato grafico > Modifica dati**. La tabella mostra le celle di quella cartella di lavoro che il grafico legge. Modifica un numero, un nome sotto un punto o il nome di una serie, quindi fai clic su **OK**. La modifica viene applicata insieme alla cartella di lavoro e al grafico, come un'unica operazione da annullare, così anche gli altri programmi mostrano i nuovi numeri.

Non puoi aggiungere o eliminare una riga o una colonna di questo tipo di grafico, e **Dati grafico** e **Scambia righe e colonne** sono disattivati, perché il grafico è legato a quelle celle. Lo stesso accade quando il grafico legge celle di un altro file, in un intervallo che non è una sola colonna o una sola riga, o in celle che contengono una formula, una data o parole dove dovrebbe esserci un numero. Il comando è disattivato e la sua descrizione comandi spiega il motivo.

## Cambiare l'aspetto

Questi comandi si trovano nella scheda **Formato grafico**. Ognuno è un'unica operazione da annullare, e il grafico conserva i suoi colori e il resto del suo aspetto.

- **Cambia tipo di grafico** trasforma il grafico in un altro tipo con gli stessi numeri. Se passi a un tipo azioni, le serie del grafico devono essere nell'ordine richiesto da quel tipo; se non lo sono, il programma ti indica l'ordine e lascia il grafico com'è.
- **Titolo grafico** mostra o nasconde il titolo. **Modifica titolo grafico** ne cambia il testo.
- **Legenda** è la chiave che indica quale colore corrisponde a quale serie. Puoi collocarla a destra, in alto, a sinistra o in basso, oppure eliminarla.
- **Assi** mostra o nasconde la linea di parole sotto il grafico (le **categorie**) e la linea di numeri accanto a essa (i **valori**), e imposta un titolo per ciascuna. Un grafico a torta non ha assi.
- **Linee della griglia** disegna linee leggere attraverso il grafico per aiutare a seguire i numeri. Le linee **principali** si trovano in corrispondenza dei numeri principali sul lato, e le linee **secondarie** si trovano tra di esse.
- **Stili grafico** sceglie uno tra otto stili complessivi.
- **Etichette dati** scrive ogni numero sulla sua colonna, sul suo punto o sulla sua fetta.
- **A capo automatico**, **Testo alternativo** e **Altezza** e **Larghezza** funzionano come per le immagini. Vedi [Aggiungere e modificare le immagini](pictures).

## La scheda Grafico

Seleziona un grafico e accanto alla scheda **Formato grafico** si apre la scheda **Grafico**. Tutto ciò che contiene modifica il grafico in un'unica operazione annullabile.

- **Elementi grafico** aggiunge, toglie o posiziona una parte del grafico: **Assi**, **Titoli degli assi**, **Titolo grafico**, **Etichette dati** (cosa contengono, dove si trovano e il separatore tra di esse), **Linee della griglia**, **Legenda**, **Barre di errore** (barre brevi che mostrano di quanto un numero può essere impreciso), **Linee** (linee di caduta, linee massimo-minimo e barre di salita e discesa), **Tabella dati** (una griglia dei numeri sotto il grafico, con una colonna per ogni categoria; il suo elenco attiva e disattiva la tabella e imposta le linee tra le righe, le linee tra le colonne, il contorno e le chiavi della legenda, che mostrano accanto al nome di ogni serie il suo colore; è disponibile per i grafici a colonne, a linee e ad aree) e **Linea di tendenza** (una linea che mostra la direzione verso cui si dirigono i numeri, con la sua equazione, se la vuoi).
- **Layout** imposta più parti insieme, come titolo, legenda, etichette e linee della griglia.
- **Colori** assegna alle serie un nuovo insieme di colori. **Aspetto** dà all'intero grafico un aspetto, come semplice, pulito, scuro o morbido.
- **Scambia righe e colonne** inverte i numeri: le serie diventano le parole sotto i punti, e queste parole diventano le serie.
- **Dati grafico** elenca le serie. Seleziona quelle da disegnare, cambiane i nomi e spostale in alto o in basso.
- **Modifica dati** apre la tabella dei numeri.
- **Tipo di grafico** mostra un'immagine di ciascun tipo. Scegli un tipo per l'intero grafico oppure un tipo per ogni serie, ad esempio colonne con una linea sopra.
- **Formato elemento grafico** imposta il riempimento e il contorno dell'area del grafico, dell'area di tracciamento (il riquadro in cui stanno i segni) o di una singola serie. Per una linea, imposta anche se è smussata e quale indicatore si trova in corrispondenza di ogni punto.
- **Selezione corrente** elenca le parti del grafico: l'area del grafico, l'area di tracciamento e ogni serie. Scegline una e **Formato selezione** apre la finestra di formato su quella parte. **Ripristina per corrispondere allo stile** elimina ciò che è stato impostato sulla parte scelta e riassegna ciò che le dà lo stile del grafico. Per l'area del grafico si tratta del riempimento, del contorno e del colore del testo impostato da un aspetto (il testo chiaro dell'aspetto scuro torna al colore del testo del tema). Per l'area di tracciamento, sono il riempimento e il contorno. Per una serie, è il suo colore (quello assegnato dalla scelta Colori o dallo stile del grafico), il suo contorno, i suoi indicatori come li prevede il tipo di grafico e i colori dei suoi punti; una linea smussata resta tale se il tipo di grafico è smussato. Non modifica titoli, legenda, etichette, assi, linee della griglia né i dati, e non fa nulla su una parte che già corrisponde. È un'unica operazione di Annulla.
- **Formato asse orizzontale** e **Formato asse verticale** impostano il numero più basso e quello più alto, la dimensione di ogni passo, l'ordine, il punto in cui l'altro asse interseca, l'aspetto dei numeri e i segni di graduazione.

## I pulsanti accanto a un grafico

Tre piccoli pulsanti si trovano a destra di un grafico selezionato.

- **Elementi grafico** (il più) apre lo stesso menu di **Elementi grafico** della scheda Grafico.
- **Colori e stili grafico** (il pennello) elenca gli insiemi di colori e gli aspetti.
- **Filtri grafico** (l'imbuto) elenca le serie. Deseleziona una serie per escluderla dall'immagine. Il file la conserva comunque, quindi ricompare quando la selezioni di nuovo. Un grafico mantiene sempre visibile almeno una serie.

## Salvare un grafico in un file OpenDocument

Se salvi il documento come file **Testo OpenDocument** (`.odt`), ogni grafico viene salvato come oggetto a sé e, riaperto, resta un grafico modificabile. Restano il tipo, i numeri, il titolo, la legenda, le etichette, i colori, gli assi, le linee della griglia, fino a quattro linee di tendenza per ogni serie e le barre di errore. Alcune parti non si adattano a quel formato, come la tabella dati, le linee di caduta, le linee massimo-minimo, le barre di salita e discesa e le barre di errore i cui valori sono stati digitati. JeffWrite elenca ciò che è stato escluso quando salvi.

## Grafici in altri documenti

JeffWrite mostra i grafici contenuti in un documento e li conserva così come sono. Può cambiare il tipo, il titolo, la legenda e le etichette di un grafico che è in grado di scrivere per intero. Se un grafico ha parti che JeffWrite non modifica, come effetti speciali, lo segnala e lascia il grafico intatto. Se un grafico legge i propri numeri da un foglio di calcolo conservato insieme a esso, puoi modificare tutto tranne i numeri.
