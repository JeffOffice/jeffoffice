# Grafici
<!-- keywords: grafico, grafici, diagramma, istogramma, grafico a colonne, grafico a barre, grafico a linee, grafico a torta, grafico a ciambella, grafico ad area, dispersione, inserisci grafico, dati grafico, modifica dati, titolo grafico, legenda, etichette dati, tipo di grafico, formato grafico, assi, titolo asse, linee della griglia, stile grafico, elementi grafico, layout, colori, aspetto, scambia righe e colonne, cambia tipo, formatta asse, barre di errore, linea di tendenza, filtri grafico, elementi del grafico, grafico a bolle, grafico azionario -->

Un **grafico** trasforma i numeri in un'immagine, come colonne, una linea o fette di una torta. Questo argomento spiega come inserire un grafico in un documento, come digitarne i numeri e come cambiarne l'aspetto.

## Inserire un grafico

1. Posiziona il cursore dove deve comparire il grafico.
2. Fai clic su **Inserisci > Grafico** e scegli un tipo: colonne, colonne impilate, colonne impilate al 100%, barre, barre impilate, linee, linee con indicatori, torta, ciambella, aree, aree impilate, dispersione, radar, radar con indicatori, radar riempito, massimo-minimo-chiusura, apertura-massimo-minimo-chiusura, volume-massimo-minimo-chiusura, volume-apertura-massimo-minimo-chiusura, bolle o bolle con effetto 3D.

Un grafico **azionario** mostra i prezzi: una linea per ogni categoria dal prezzo più alto a quello più basso, con un piccolo punto per la chiusura oppure, dove c'è l'apertura, una barra tra apertura e chiusura (chiara per un rialzo, scura per un ribasso). Il grafico viene costruito con le colonne esattamente nell'ordine in cui si trovano, da sinistra a destra, e nulla verifica che i numeri corrispondano alla loro posizione; perciò inseriscili in quest'ordine: massimo, minimo e chiusura; apertura, massimo, minimo e chiusura; volume, massimo, minimo e chiusura; oppure volume, apertura, massimo, minimo e chiusura. Se le colonne sono in un altro ordine, il grafico viene comunque disegnato, ma i segni hanno un significato diverso (il punto della chiusura va sulla terza colonna dei prezzi, e la scatola va dalla prima colonna dei prezzi all'ultima). Con il volume, il volume è rappresentato da colonne lette sull'asse di sinistra, mentre i prezzi sono letti su un secondo asse a destra. Se il numero di colonne non corrisponde al tipo, JeffOffice indica quante ne servono e non crea alcun grafico.

Un grafico a **bolle** mostra tre numeri per ogni punto: la distanza orizzontale (x), l'altezza (y) e la dimensione della bolla (dimensione). In JeffCrunch, seleziona le celle con i valori x nella prima colonna e poi, per ogni serie, una colonna di valori y e una colonna di dimensioni, in modo che le colonne dopo la prima siano a coppie; un'ultima colonna rimasta libera è una serie le cui bolle hanno tutte la stessa dimensione (lo stesso vale, disponendo i dati in righe). Con due sole colonne, ogni bolla ha la stessa dimensione. Una sola colonna o una sola riga viene rifiutata con un messaggio e non viene creato alcun grafico. In Write, Deck e Pub, **Modifica dati** elenca per primi i numeri x e, affiancati, i numeri y di ogni serie con le relative dimensioni. La bolla più grande occupa circa un quarto dell'altezza dell'area di tracciamento del grafico, e ogni altra bolla viene disegnata in modo che sia la sua area, non la sua larghezza, a essere proporzionale alla dimensione. Una bolla di dimensione 0, senza dimensione o con una dimensione che non è un numero non viene disegnata; non viene disegnata nemmeno una bolla negativa, a meno che tu non scelga di mostrare le bolle negative. Una bolla negativa mostrata è bianca con un sottile contorno nero e ha la dimensione del suo valore senza il segno meno. Gli assi vengono resi abbastanza ampi da non tagliare alcuna bolla, a meno che tu non li fissi; in quel caso le bolle vengono tagliate al bordo dell'area di tracciamento. L'**effetto 3-D** ombreggia ogni bolla come una sfera; le bolle restano cerchi piatti. Per cambiare il modo in cui le bolle vengono disegnate, fai clic sul pulsante **Elementi grafico** (+) e scegli **Bolle**: **Scala dimensioni bolle** imposta la grandezza della bolla più grande, da 0 a 300 per cento (100 è la dimensione usuale, e le bolle crescono più lentamente del numero); **Mostra bolle negative** disegna le bolle di dimensione negativa; **La dimensione è l'area** o **La dimensione è la larghezza** indica che cosa rappresenta la dimensione. **Scambia righe e colonne** non è offerto per un grafico a bolle, perché i suoi numeri x, y e le dimensioni non sono dello stesso tipo. Cambiando un grafico in un grafico a bolle, i punti vengono collocati secondo i numeri delle categorie (oppure 1, 2, 3 per le parole) e ricevono un'unica dimensione; tornando al tipo precedente, le dimensioni vengono conservate. I grafici a bolle vengono disegnati solo in parte quando le bolle sono più di quante un'immagine può mostrare, e le più grandi vengono sempre conservate.

Un grafico **impilato** sovrappone le serie una sull'altra. Un grafico **impilato al 100%** rende ogni pila della stessa altezza, così vedi le quote. Un grafico a **dispersione** colloca ogni punto dove indicano i suoi due numeri.

Il grafico viene inserito con dati di esempio, allineato al testo, come una grande lettera iniziale. Si apre la scheda **Formato grafico**.

## Importare un grafico da un file

Posiziona il cursore dove deve comparire il grafico, fai clic su **Inserisci > Grafico > Da file** e scegli una presentazione (.pptx), un documento (.docx) o una cartella di lavoro (.xlsx). Se il file contiene un solo grafico, questo viene inserito. Se ne contiene di più, un elenco indica dove si trova ciascuno (la diapositiva, il foglio o il paragrafo a cui segue); scegline uno e fai clic su **OK**. Vengono elencati al massimo i primi 200 grafici, e l'elenco segnala quando ce ne sono di più.

- Il grafico viene inserito allineato al testo, come un'unica azione da annullare.
- Un grafico proveniente da una presentazione o da un documento arriva con la sua cartella di lavoro. Quando la griglia può contenere i suoi numeri, **Modifica dati** modifica le celle, come per qualsiasi grafico che abbia una cartella di lavoro.
- Un grafico proveniente da una cartella di lavoro arriva con i numeri che mostra, non con le celle della cartella di lavoro, e la barra di stato lo segnala. Quando la griglia può contenere questi numeri, **Modifica dati** li modifica qui, mai nella cartella di lavoro.
- Il grafico è una copia. Non viene mantenuto alcun collegamento al file, e una modifica successiva al file non lo raggiunge. Una cartella di lavoro che il grafico indica con un nome di file o un indirizzo web non viene mai aperta: il grafico conserva i numeri che mostra.
- Un documento conserva al massimo 300 cartelle di lavoro dei grafici e 64 MB in totale per tutte le loro parti. Un grafico oltre questo limite arriva con i numeri che mostra, e la barra di stato lo segnala.
- Alcuni grafici arrivano in sola lettura: il grafico viene mostrato così com'è, i suoi numeri non possono essere modificati qui, e la barra di stato spiega il motivo. I comandi per i suoi numeri sono disattivati e le loro descrizioni lo indicano.
- Un grafico di un tipo che non può ancora essere disegnato compare nell'elenco, ma sceglierlo non inserisce nulla e appare un messaggio che lo indica.

## Digitare i propri numeri

Seleziona il grafico e fai clic su **Formato grafico > Modifica dati**. Si apre una tabella.

- La prima colonna contiene le parole sotto i punti (le **categorie**), come i mesi.
- La prima riga contiene il nome di ciascuna **serie**, cioè un insieme di numeri, come un prodotto.
- Le altre celle contengono i numeri.

Fai clic su **Aggiungi riga** o **Aggiungi colonna** per aggiungerne, oppure su **Elimina ultima riga** o **Elimina ultima colonna** per toglierne. Fai clic su **OK**. Se una cella non è un numero, il grafico non viene modificato e la barra di stato indica la riga. Un grafico può avere fino a 200 categorie e 24 serie.

Per un grafico a dispersione, la prima colonna contiene i numeri che collocano i punti da sinistra a destra.

Un grafico creato qui conserva anche una piccola cartella di lavoro (un file di foglio di calcolo) all'interno del file, con le stesse parole e gli stessi numeri, in modo che un altro programma possa aprire i dati del grafico. Le parole di un grafico conservano al massimo 256 caratteri, e un a capo o un altro carattere di controllo diventa uno spazio. Una serie senza nome viene chiamata **Serie1**, **Serie2** e così via. Quando il documento contiene già il massimo numero di cartelle di lavoro che può conservare, la barra di stato segnala che un grafico non ha potuto conservare la propria cartella di lavoro, e il grafico conserva i suoi numeri al proprio interno.

## Grafici salvati da un altro programma

Alcuni grafici salvati da altri programmi conservano i propri numeri in una piccola **cartella di lavoro** (un file di foglio di calcolo) memorizzata all'interno del file. Seleziona un grafico di questo tipo e fai clic su **Formato grafico > Modifica dati**. La tabella mostra le celle di quella cartella di lavoro che il grafico legge. Modifica un numero, un nome sotto un punto o il nome di una serie, e fai clic su **OK**. La modifica viene scritta nella cartella di lavoro e nel grafico insieme, come un'unica azione da annullare, così anche gli altri programmi mostrano i nuovi numeri.

Non puoi aggiungere né eliminare una riga o una colonna di un grafico di questo tipo, e **Dati grafico** e **Scambia righe e colonne** sono disattivati, perché il grafico è legato a quelle celle. Lo stesso vale quando il grafico legge celle di un altro file, un intervallo che non è una sola colonna o una sola riga, oppure celle che contengono una formula, una data o parole dove dovrebbe esserci un numero. Il comando è disattivato e la sua descrizione spiega il motivo.

## Cambiare l'aspetto

Questi comandi si trovano nella scheda **Formato grafico**. Ciascuno è un'unica azione da annullare, e il grafico conserva i propri colori e il resto del suo aspetto.

- **Cambia tipo di grafico** trasforma il grafico in un altro tipo con gli stessi numeri. Passando a un tipo azionario, le serie del grafico devono essere nell'ordine richiesto da quel tipo; se non lo sono, il programma ne indica l'ordine e lascia il grafico com'è.
- **Titolo grafico** mostra o nasconde il titolo. **Modifica titolo grafico** ne cambia le parole.
- **Legenda** è la chiave che indica quale colore corrisponde a quale serie. Collocala a destra, in alto, a sinistra o in basso, oppure eliminala.
- **Assi** mostra o nasconde la linea delle parole sotto il grafico (le **categorie**) e la linea dei numeri accanto a essa (i **valori**), e imposta un titolo per ciascuna. Un grafico a torta non ha assi.
- **Linee della griglia** traccia linee leggere attraverso il grafico per aiutare a seguire i numeri. Le linee **principali** si trovano in corrispondenza dei numeri principali sul lato, e le linee **secondarie** tra di esse.
- **Stili grafico** sceglie uno degli otto stili generali.
- **Etichette dati** scrive ogni numero sulla sua colonna, sul suo punto o sulla sua fetta.
- **A capo automatico**, **Testo alternativo** e **Altezza** e **Larghezza** funzionano come per le immagini. Vedi [Inserire e modificare le immagini](pictures).

## La scheda Grafico

Seleziona un grafico e si apre la scheda **Grafico** accanto alla scheda **Formato grafico**. Tutto ciò che contiene modifica il grafico con un'unica azione che puoi annullare.

- **Elementi grafico** aggiunge, toglie o colloca una parte del grafico: **Assi**, **Titoli assi**, **Titolo grafico**, **Etichette dati** (che cosa contengono, dove si trovano e il segno che le separa), **Linee della griglia**, **Legenda**, **Barre di errore** (barre corte che indicano di quanto un numero può differire), **Linee** (linee di caduta, linee massimo-minimo e barre di salita e discesa), **Tabella dati** (una griglia dei numeri sotto il grafico, con una colonna per ogni categoria; il suo elenco attiva e disattiva la tabella e imposta le linee tra le righe, le linee tra le colonne, il contorno e le chiavi della legenda, che mostrano accanto al nome il colore di ciascuna serie; è offerta per i grafici a colonne, a linee e ad aree) e **Linea di tendenza** (una linea che mostra la direzione verso cui vanno i numeri, con la sua equazione, se la vuoi).
- **Layout** imposta più parti contemporaneamente, come titolo, legenda, etichette e linee della griglia.
- **Colori** assegna alle serie un nuovo insieme di colori. **Aspetto** dà all'intero grafico un aspetto, come semplice, pulito, scuro o morbido.
- **Scambia righe e colonne** inverte i numeri: le serie diventano le parole sotto i punti, e queste parole diventano le serie.
- **Dati grafico** elenca le serie. Seleziona quelle da disegnare, cambia i loro nomi e spostale in alto o in basso.
- **Modifica dati** apre la tabella dei numeri.
- **Tipo di grafico** mostra un'immagine di ciascun tipo. Scegli un tipo per l'intero grafico, oppure un tipo per ciascuna serie, come colonne con una linea sopra.
- **Formatta elemento grafico** imposta il riempimento e il contorno dell'area del grafico, dell'area di tracciamento (il riquadro in cui si trovano i segni) o di una singola serie. Per una linea, imposta anche se è morbida e quale segno sta in corrispondenza di ciascun punto.
- **Selezione corrente** elenca le parti del grafico: l'area del grafico, l'area di tracciamento e ciascuna serie. Scegline una e **Formatta selezione** apre la finestra di formato su quella parte. **Ripristina in base allo stile** elimina ciò che era stato impostato sulla parte scelta e ripristina quello che lo stile del grafico le assegna. Per l'area del grafico si tratta del riempimento, del contorno e del colore del testo impostato da un aspetto (il testo chiaro dell'aspetto scuro torna al colore del testo del tema). Per l'area di tracciamento sono il riempimento e il contorno. Per una serie sono il colore (quello assegnato dalla scelta Colori o dallo stile del grafico), il contorno, i segni come li prevede il tipo di grafico e i colori dei suoi punti; una linea morbida resta tale quando il tipo di grafico è morbido. Non modifica titoli, legenda, etichette, assi, linee della griglia o dati, e non fa nulla su una parte che già corrisponde allo stile. È un'azione da annullare.
- **Formatta asse orizzontale** e **Formatta asse verticale** impostano il numero più basso e quello più alto, l'ampiezza di ogni intervallo, l'ordine, il punto in cui l'altro asse interseca, l'aspetto dei numeri e i segni di graduazione.

## I pulsanti accanto a un grafico

Tre piccoli pulsanti si trovano a destra di un grafico selezionato.

- **Elementi grafico** (il più) apre lo stesso menu di **Elementi grafico** della scheda Grafico.
- **Colori e stili grafico** (il pennello) elenca gli insiemi di colori e gli aspetti.
- **Filtri grafico** (l'imbuto) elenca le serie. Deseleziona una serie per escluderla dal grafico. Il file la conserva comunque, quindi ricompare quando la selezioni di nuovo. Un grafico mantiene sempre visibile almeno una serie.

## Salvare un grafico in un file OpenDocument

Se salvi il documento come file **testo OpenDocument** (`.odt`), ogni grafico viene salvato come oggetto a sé e, riaperto, torna a essere un grafico modificabile. Restano il tipo, i numeri, il titolo, la legenda, le etichette, i colori, gli assi, le linee della griglia, fino a quattro linee di tendenza per ogni serie e le barre di errore. Alcune parti non sono compatibili con quel formato, come la tabella dati, le linee di caduta, le linee massimo-minimo, le barre di salita e discesa e le barre di errore i cui valori sono stati digitati. JeffWrite elenca ciò che è stato omesso quando salvi.

## Grafici in altri documenti

JeffWrite mostra i grafici contenuti in un documento e li conserva così come sono. Può modificare il tipo, il titolo, la legenda e le etichette di un grafico che è in grado di scrivere per intero. Se un grafico contiene parti che JeffWrite non modifica, come effetti speciali, lo segnala e lascia il grafico invariato. Se un grafico legge i propri numeri da un foglio di calcolo conservato con esso, puoi modificare tutto tranne i numeri.
