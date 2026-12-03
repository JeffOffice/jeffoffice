# Grafici

<!-- keywords: grafico, grafici, diagramma, grafico a colonne, grafico a barre, grafico a linee, grafico a torta, grafico a ciambella, area, dispersione, inserisci grafico, grafico da file, porta un grafico, dati grafico, modifica dati, titolo grafico, legenda, etichette dati, tipo di grafico, formato grafico, assi, titolo asse, linee della griglia, stile grafico, elementi grafico, layout, colori, aspetti, scambia righe e colonne, tipo grafico, formato asse, barre di errore, linea di tendenza, filtri grafico, elementi del grafico, grafico a bolle, azionario, serie -->

Un **grafico** trasforma i numeri in un'immagine, come colonne, una linea o fette di una torta. Questo argomento spiega come inserire un grafico in una diapositiva, come digitarne i numeri e come cambiarne l'aspetto.

## Inserire un grafico in una diapositiva

1. Vai alla diapositiva in cui deve comparire il grafico.
2. Fai clic su **Inserisci > Grafico** e scegli un tipo: colonne, colonne impilate, colonne impilate al 100%, barre, barre impilate, linee, linee con indicatori, torta, ciambella, area, area impilata, dispersione, radar, radar con indicatori, radar riempito, massimo-minimo-chiusura, apertura-massimo-minimo-chiusura, volume-massimo-minimo-chiusura, volume-apertura-massimo-minimo-chiusura, bolle o bolle con effetto 3-D.

Un grafico **azionario** mostra i prezzi: una linea per ogni categoria dal prezzo più alto a quello più basso, con un piccolo punto per la chiusura oppure, dove c'è l'apertura, una barra tra apertura e chiusura (chiara per un rialzo, scura per un ribasso). Il grafico viene creato dalle colonne esattamente nell'ordine in cui sono, da sinistra a destra, e nessuna verifica controlla che i numeri siano adatti alla loro posizione; perciò mettili in questo ordine: massimo, minimo e chiusura; apertura, massimo, minimo e chiusura; volume, massimo, minimo e chiusura; oppure volume, apertura, massimo, minimo e chiusura. Se le colonne sono in un altro ordine il grafico viene comunque disegnato, ma i segni hanno un significato diverso (il punto della chiusura va sulla terza colonna dei prezzi, e la scatola va dalla prima colonna dei prezzi all'ultima). Con il volume, questo è letto come colonne sull'asse sinistro, mentre i prezzi sono letti su un secondo asse a destra. Se il numero di colonne non corrisponde al tipo, JeffOffice indica quante ne servono e non crea alcun grafico.

Un grafico **a bolle** mostra tre numeri per ogni punto: quanto è lontano in orizzontale (x), quanto è alto (y) e quanto è grande la sua bolla (dimensione). In JeffCrunch, seleziona le celle con i valori x nella prima colonna e poi, per ogni serie, una colonna di valori y e una colonna di dimensioni, in modo che le colonne dopo la prima siano a coppie; un'ultima colonna rimasta libera è una serie le cui bolle hanno tutte la stessa dimensione (lo stesso vale, disposto in righe). Con solo due colonne, ogni bolla ha la stessa dimensione. Una singola colonna o riga viene rifiutata con un messaggio e non viene creato alcun grafico. In Write, Deck e Pub, **Modifica dati** elenca prima i numeri x e poi, affiancati, i numeri y di ogni serie e le sue dimensioni. La bolla più grande occupa circa un quarto dell'altezza dell'area di tracciamento del grafico, e ogni altra bolla è disegnata in modo che sia la sua area, non la sua larghezza, a essere proporzionale alla dimensione. Una bolla di dimensione 0, senza dimensione o con una dimensione che non è un numero non viene disegnata, e non lo è nemmeno una bolla negativa, a meno che tu non scelga di mostrare le bolle negative; una bolla negativa mostrata è bianca con un sottile contorno nero e ha la dimensione del suo valore senza il segno meno. Gli assi vengono allargati abbastanza da non tagliare alcuna bolla, a meno che tu non li fissi; in quel caso le bolle vengono tagliate al bordo dell'area di tracciamento. L'**effetto 3-D** ombreggia ogni bolla come una sfera; le bolle restano cerchi piatti. Per cambiare il modo in cui le bolle vengono disegnate, fai clic sul pulsante **Elementi grafico** (+) e scegli **Bolle**: **Scala dimensioni bolle** imposta la dimensione della bolla più grande, da 0 a 300 per cento (100 è la dimensione usuale, e le bolle crescono più lentamente del numero), **Mostra bolle negative** disegna le bolle di dimensione negativa, e **La dimensione è l'area** oppure **La dimensione è la larghezza** indica che cosa rappresenta la dimensione. **Scambia righe e colonne** non è offerto per un grafico a bolle, perché i suoi numeri x, y e le dimensioni non sono dello stesso tipo. Passare a un grafico a bolle colloca i punti in base ai numeri di categoria (oppure 1, 2, 3 per le parole) e assegna loro un'unica dimensione; tornare indietro mantiene le dimensioni. I grafici a bolle vengono disegnati a partire da una parte delle bolle quando sono più di quante un'immagine possa mostrare, e le più grandi vengono sempre mantenute.

Un grafico **impilato** sovrappone le serie una sull'altra. Un grafico **impilato al 100%** rende ogni pila della stessa altezza, così vedi le quote. Un grafico a **dispersione** colloca ogni punto dove indicano i suoi due numeri.

Il grafico compare con numeri di esempio, al centro della diapositiva, e si apre la scheda **Formato grafico**. Un grafico è un oggetto come un'immagine o una forma: trascinalo per spostarlo, trascina un quadratino per cambiarne le dimensioni (il grafico viene disegnato di nuovo per adattarsi, così le sue parole mantengono la forma giusta) e ruotalo con **Ruota** nel gruppo **Disegno** della scheda **Home**.

## Portare un grafico da un file

Fai clic su **Inserisci > Grafico > Da file**, e scegli una presentazione (.pptx), un documento (.docx) o una cartella di lavoro (.xlsx). Se il file contiene un solo grafico, questo viene inserito. Se ne contiene di più, compare un elenco che indica dove si trova ciascuno (la diapositiva, il foglio o il paragrafo a cui segue); scegline uno e fai clic su **OK**. Vengono elencati al massimo i primi 200 grafici, e l'elenco indica quando ce ne sono di più.

- Il grafico viene inserito al centro della diapositiva come un'unica operazione annullabile.
- Un grafico proveniente da una presentazione o da un documento arriva con la sua cartella di lavoro. Quando la griglia può contenere i suoi numeri, **Modifica dati** modifica le celle, come per qualsiasi grafico che abbia una cartella di lavoro.
- Un grafico proveniente da una cartella di lavoro arriva con i numeri che mostra, non con le celle della cartella di lavoro, e la barra di stato lo indica. Quando la griglia può contenere quei numeri, **Modifica dati** li modifica qui, e mai la cartella di lavoro.
- Il grafico è una copia. Non viene mantenuto alcun collegamento al file, e una modifica successiva al file non lo raggiunge. Una cartella di lavoro che il grafico indica con un nome di file o un indirizzo web non viene mai aperta: il grafico mantiene i numeri che mostra e la barra di stato indica che non è stato possibile mantenere la sua cartella di lavoro.
- Alcuni grafici vengono inseriti in sola lettura: il grafico viene mostrato così com'è, i suoi numeri non possono essere modificati qui, e la barra di stato spiega il motivo (per esempio, il grafico ha parti che vengono mantenute come sono, oppure legge celle che la griglia non può seguire). I comandi per i suoi numeri sono disattivati, e le loro descrizioni lo indicano.
- Un grafico di un tipo che non può ancora essere disegnato viene elencato, ma sceglierlo non inserisce nulla, e un messaggio lo indica.

## Digitare i propri numeri

Seleziona il grafico e fai clic su **Formato grafico > Modifica dati**. Si apre una tabella.

- La prima colonna contiene le parole sotto i punti (le **categorie**), come i mesi.
- La prima riga contiene il nome di ogni **serie**, cioè un insieme di numeri, come un prodotto.
- Le altre celle contengono i numeri.

Fai clic su **Aggiungi riga** o **Aggiungi colonna** per aggiungerne, oppure su **Elimina ultima riga** o **Elimina ultima colonna** per toglierne. Fai clic su **OK**. Se una cella non contiene un numero, il grafico non viene modificato e la barra di stato indica la riga. Un grafico può avere fino a 200 categorie e 24 serie.

Per un grafico a dispersione, la prima colonna contiene i numeri che collocano i punti da sinistra a destra.

## Grafici salvati da un altro programma

Alcuni grafici salvati da altri programmi conservano i loro numeri in una piccola **cartella di lavoro** (un file di foglio di calcolo) memorizzata all'interno del file. Seleziona un grafico di questo tipo e fai clic su **Formato grafico > Modifica dati**. La tabella mostra le celle di quella cartella di lavoro che il grafico legge. Modifica un numero, un nome sotto un punto o il nome di una serie, e fai clic su **OK**. La modifica viene scritta nella cartella di lavoro e nel grafico insieme, come un'unica operazione annullabile, così anche gli altri programmi mostrano i nuovi numeri.

Non puoi aggiungere o eliminare una riga o una colonna di questo tipo di grafico, e **Dati grafico** e **Scambia righe e colonne** sono disattivati, perché il grafico è legato a quelle celle. Lo stesso vale quando il grafico legge celle di un altro file, un blocco che non è una sola colonna o una sola riga, oppure celle che contengono una formula, una data o parole dove dovrebbe esserci un numero. Il comando è disattivato e la sua descrizione spiega il motivo.

## Cambiare l'aspetto

Questi comandi si trovano nella scheda **Formato grafico**. Ciascuno è un'unica operazione annullabile, e il grafico mantiene i suoi colori e il resto del suo aspetto.

- **Cambia tipo di grafico** trasforma il grafico in un altro tipo con gli stessi numeri. Passando a un tipo azionario, le serie del grafico devono essere nell'ordine richiesto da quel tipo; se non lo sono, il programma te lo indica e lascia il grafico com'è.
- **Titolo grafico** mostra o nasconde il titolo. **Modifica titolo grafico** ne cambia il testo.
- **Legenda** è la chiave che indica quale colore corrisponde a quale serie. Mettila a destra, in alto, a sinistra o in basso, oppure eliminala.
- **Assi** mostra o nasconde la riga di parole sotto il grafico (le **categorie**) e la riga di numeri accanto a essa (i **valori**), e imposta un titolo per ciascuna. Un grafico a torta non ha assi.
- **Linee della griglia** traccia linee leggere attraverso il grafico per aiutare a seguire i numeri. Le linee **principali** si trovano in corrispondenza dei numeri principali sul lato, e le linee **secondarie** si trovano tra di esse.
- **Stili grafico** sceglie uno dei due stili generali.

Hmm, wait: the original says "eight overall styles". Corrected:

- **Stili grafico** sceglie uno degli otto stili generali.
- **Etichette dati** scrive ogni numero sulla sua colonna, sul suo punto o sulla sua fetta.

## La scheda Grafico

Seleziona un grafico e accanto alla scheda **Formato grafico** si apre la scheda **Grafico**. Tutto ciò che si trova lì modifica il grafico in un'unica operazione annullabile.

- **Elementi grafico** aggiunge, toglie o colloca una parte del grafico: **Assi**, **Titoli degli assi**, **Titolo grafico**, **Etichette dati** (che cosa contengono, dove vanno e il segno tra di esse), **Linee della griglia**, **Legenda**, **Barre di errore** (barre corte che mostrano di quanto un numero può essere impreciso), **Linee** (linee di caduta, linee massimo-minimo e barre di salita e discesa), **Tabella dati** (una griglia dei numeri sotto il grafico, con una colonna per ciascuna categoria; il suo elenco attiva e disattiva la tabella e imposta le linee tra le righe, le linee tra le colonne, il contorno e le chiavi della legenda, che mostrano accanto al nome il colore di ciascuna serie; è disponibile per i grafici a colonne, a linee e ad area) e **Linea di tendenza** (una linea che mostra dove stanno andando i numeri, con la sua equazione se la vuoi).
- **Layout** imposta più parti in una volta, come titolo, legenda, etichette e linee della griglia.
- **Colori** assegna alle serie un nuovo insieme di colori. **Aspetti** dà all'intero grafico un aspetto, come semplice, pulito, scuro o morbido.
- **Scambia righe e colonne** inverte i numeri: le serie diventano le parole sotto i punti, e quelle parole diventano le serie.
- **Dati grafico** elenca le serie. Seleziona quelle da disegnare, cambia i loro nomi e spostale su o giù.
- **Modifica dati** apre la tabella dei numeri.
- **Tipo di grafico** mostra un'immagine di ciascun tipo. Scegli un tipo per l'intero grafico, oppure un tipo per ogni serie, come colonne con una linea sopra.
- **Formato elemento grafico** imposta il riempimento e il contorno della pagina del grafico, dell'area di tracciamento (la casella in cui stanno i segni) o di una serie. Per una linea, imposta anche se è morbida e quale segno si trova in ogni punto.
- **Elemento corrente** elenca le parti del grafico: l'area del grafico, l'area di tracciamento e ciascuna serie. Scegline una e **Formato selezione** apre la finestra di formato su quella parte. **Ripristina in base allo stile** elimina ciò che era stato impostato sulla parte scelta e riporta ciò che lo stile del grafico le assegna. Per l'area del grafico si tratta del riempimento, del contorno e del colore del testo impostato da un aspetto (il testo chiaro dell'aspetto scuro torna al colore del testo del tema). Per l'area di tracciamento sono il riempimento e il contorno. Per una serie sono il colore (quello assegnato dalla scelta Colori o dallo stile del grafico), il contorno, i segni come li prevede il tipo di grafico e i colori dei suoi punti; una linea morbida resta tale quando il tipo di grafico è morbido. Non modifica titoli, legenda, etichette, assi, linee della griglia o dati, e non fa nulla su una parte che già corrisponde allo stile. È un'unica operazione di Annulla.
- **Formato asse orizzontale** e **Formato asse verticale** impostano i valori minimo e massimo, la dimensione di ciascun passo, l'ordine, il punto in cui l'altro asse interseca, l'aspetto dei numeri e le tacche.

## I pulsanti accanto a un grafico

Tre piccoli pulsanti si trovano a destra di un grafico selezionato.

- **Elementi grafico** (il più) apre lo stesso menu di **Elementi grafico** nella scheda Grafico.
- **Colori e stili grafico** (il pennello) elenca i set di colori e gli aspetti.
- **Filtri grafico** (l'imbuto) elenca le serie. Deseleziona una serie per escluderla dal disegno. Il file la conserva comunque, quindi ricompare quando la selezioni di nuovo. Un grafico mantiene sempre visibile almeno una serie.

## Grafici in altre presentazioni

Un grafico in un file **.pptx** si apre come grafico modificabile quando contiene i suoi numeri all'interno del grafico. Se un grafico legge i suoi numeri da un foglio di lavoro conservato insieme ad esso, puoi modificare tutto tranne i numeri. Un grafico con parti che JeffDeck non modifica, come effetti speciali, viene mantenuto così com'è.

## Salvataggio, stampa e PDF

- Un file **.pptx** mantiene il grafico come grafico, così si apre come grafico qui e in altri programmi.
- Un file **.odp** non prevede un modo per conservare un grafico che qui si apra come grafico. JeffDeck salva il grafico come immagine, e il messaggio che compare dopo il salvataggio lo indica.
- **PDF** e la stampa disegnano il grafico come linee, forme e testo reale, non come immagine, quindi resta nitido a qualsiasi dimensione.
