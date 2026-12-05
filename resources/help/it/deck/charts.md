# Grafici

<!-- keywords: grafico, grafici, diagramma, grafico a colonne, grafico a barre, grafico a linee, grafico a torta, ciambella, area, dispersione, inserisci grafico, grafico da file, importa un grafico, dati grafico, modifica dati, titolo grafico, legenda, etichette dati, tipo di grafico, formato grafico, assi, titolo asse, linee della griglia, stile grafico, elementi grafico, layout, colori, aspetto, dati del grafico, scambia righe e colonne, tipo di grafico, formato asse, barre di errore, linea di tendenza, filtri grafico, elementi del grafico -->

Un **grafico** trasforma i numeri in un'immagine, come colonne, una linea o fette di una torta. Questo argomento spiega come inserire un grafico in una diapositiva, come digitarne i numeri e come cambiarne l'aspetto.

## Inserire un grafico in una diapositiva

1. Vai alla diapositiva in cui deve comparire il grafico.
2. Fai clic su **Inserisci > Grafico** e scegli un tipo: colonne, colonne impilate, colonne impilate al 100%, barre, barre impilate, linee, linee con indicatori, torta, ciambella, aree, aree impilate, dispersione, radar, radar con indicatori, radar riempito, massimo-minimo-chiusura, apertura-massimo-minimo-chiusura, volume-massimo-minimo-chiusura, volume-apertura-massimo-minimo-chiusura, bolle, o bolle con effetto 3-D.

Un grafico **azionario** mostra i prezzi: una linea per ogni categoria dal prezzo più alto a quello più basso, con un piccolo punto per la chiusura oppure, quando c'è anche l'apertura, una barra tra apertura e chiusura (chiara per un rialzo, scura per un ribasso). Il grafico viene creato dalle colonne esattamente nell'ordine in cui si trovano, da sinistra a destra, e nessun controllo verifica che i numeri corrispondano alla loro posizione; perciò disponili in questo ordine: massimo, minimo e chiusura; apertura, massimo, minimo e chiusura; volume, massimo, minimo e chiusura; oppure volume, apertura, massimo, minimo e chiusura. Se le colonne sono in un altro ordine il grafico viene comunque disegnato, ma i segni hanno un altro significato (il punto della chiusura va sulla terza colonna dei prezzi, e la scatola va dalla prima colonna dei prezzi all'ultima). Con il volume, questo viene letto come colonne sull'asse sinistro, mentre i prezzi sono letti su un secondo asse a destra. Se il numero di colonne non corrisponde al tipo, JeffDeck indica quante ne servono e non crea alcun grafico.

Un grafico a **bolle** mostra tre numeri per ogni punto: quanto è lontano in orizzontale (x), quanto è alto (y) e quanto è grande la sua bolla (dimensione). In JeffCrunch, seleziona le celle con i valori x nella prima colonna e poi, per ogni serie, una colonna di valori y e una colonna di dimensioni, in modo che le colonne dopo la prima siano a coppie; un'ultima colonna rimasta libera è una serie le cui bolle hanno tutte la stessa dimensione (lo stesso vale, disposto in orizzontale, con le righe). Con sole due colonne, ogni bolla ha la stessa dimensione. Una singola colonna o riga viene rifiutata con un messaggio e non viene creato alcun grafico. In Scrittura, Presentazioni e Pubblicazioni, **Modifica dati** elenca prima i numeri x e poi, affiancati, i numeri y di ogni serie e le sue dimensioni. La bolla più grande occupa circa un quarto dell'altezza dell'area del grafico, e ciascuna delle altre viene disegnata in modo che sia la sua area, non la sua larghezza, a essere proporzionale alla dimensione. Una bolla di dimensione 0, senza dimensione, o con una dimensione che non è un numero non viene disegnata; così come non lo è una bolla negativa, a meno che tu non scelga di mostrare le bolle negative. Una bolla negativa mostrata è bianca con un sottile contorno nero e ha la dimensione che avrebbe senza il segno meno. Gli assi vengono resi abbastanza ampi perché nessuna bolla venga tagliata, a meno che tu non li fissi; in quel caso le bolle vengono tagliate sul bordo dell'area del grafico. L'**effetto 3-D** ombreggia ogni bolla come una sfera; le bolle restano cerchi piatti. Per cambiare il modo in cui le bolle vengono disegnate, fai clic sul pulsante **Elementi grafico** (+) e scegli **Bolle**: **Scala dimensioni bolle** imposta quanto è grande la bolla più grande, da 0 a 300 percento (100 è la dimensione usuale, e le bolle crescono più lentamente del numero); **Mostra bolle negative** disegna le bolle di dimensione negativa; **La dimensione è l'area** o **La dimensione è la larghezza** indica che cosa rappresenta la dimensione. **Scambia righe e colonne** non è disponibile per un grafico a bolle, perché i suoi numeri x, y e le dimensioni non sono dello stesso tipo. Trasformare un grafico in un grafico a bolle colloca i punti in base ai numeri di categoria (o 1, 2, 3 se sono parole) e assegna loro una sola dimensione; tornare indietro mantiene le dimensioni. I grafici a bolle vengono disegnati con una parte delle bolle quando ce ne sono più di quante un'immagine possa mostrare, e le più grandi vengono sempre mantenute.

Un grafico **impilato** sovrappone le serie una sull'altra. Un grafico **impilato al 100%** rende ogni pila della stessa altezza, così vedi le quote. Un grafico a **dispersione** mette ogni punto dove indicano i suoi due numeri.

Il grafico compare con numeri di esempio, al centro della diapositiva, e si apre la scheda **Formato grafico**. Un grafico è un oggetto come un'immagine o una forma: trascinalo per spostarlo, trascina una maniglia per cambiarne le dimensioni (il grafico viene ridisegnato per adattarsi, così le sue parole mantengono la forma corretta) e ruotalo con **Ruota** nel gruppo **Disegno** della scheda **Home**.

## Importare un grafico da un file

Fai clic su **Inserisci > Grafico > Da file** e scegli una presentazione (.pptx), un documento (.docx) o una cartella di lavoro (.xlsx). Se il file contiene un solo grafico, viene inserito. Se ne contiene più di uno, compare un elenco che indica dove si trova ciascuno (la diapositiva, il foglio o il paragrafo a cui è collegato); scegline uno e fai clic su **OK**. Vengono elencati al massimo i primi 200 grafici, e l'elenco indica quando ce ne sono di più.

- Il grafico viene inserito al centro della diapositiva come un'unica operazione annullabile.
- Un grafico proveniente da una presentazione o da un documento arriva con la sua cartella di lavoro. Quando la griglia può contenere i suoi numeri, **Modifica dati** cambia le celle, come per qualsiasi grafico che abbia una cartella di lavoro.
- Un grafico proveniente da una cartella di lavoro arriva con i numeri che mostra, non con le celle della cartella di lavoro, e la barra di stato lo indica. Quando la griglia può contenere quei numeri, **Modifica dati** li cambia qui, mai nella cartella di lavoro.
- Il grafico è una copia. Non viene mantenuto alcun collegamento al file, e una modifica successiva al file non lo raggiunge. Una cartella di lavoro che il grafico indica con un nome di file o un indirizzo web non viene mai aperta: il grafico mantiene i numeri che mostra, e la barra di stato indica che non è stato possibile conservare la sua cartella di lavoro.
- Alcuni grafici vengono importati in sola lettura: il grafico viene mostrato così com'è, i suoi numeri non possono essere modificati qui, e la barra di stato spiega il motivo (per esempio, il grafico ha parti che vengono mantenute come sono, oppure legge celle che la griglia non può seguire). I comandi per i suoi numeri sono disattivati e le relative descrizioni lo indicano.
- Un grafico di un tipo che non può ancora essere disegnato compare nell'elenco, ma sceglierlo non inserisce nulla e un messaggio lo segnala.

## Digitare i propri numeri

Seleziona il grafico e fai clic su **Formato grafico > Modifica dati**. Si apre una tabella.

- La prima colonna contiene le parole sotto i punti (le **categorie**), come i mesi.
- La prima riga contiene il nome di ciascuna **serie**, cioè un insieme di numeri, come un prodotto.
- Le altre celle contengono i numeri.

Fai clic su **Aggiungi riga** o **Aggiungi colonna** per aggiungerne, oppure su **Elimina ultima riga** o **Elimina ultima colonna** per toglierne. Fai clic su **OK**. Se una cella non è un numero, il grafico non viene modificato e la barra di stato indica la riga. Un grafico può avere fino a 200 categorie e 24 serie.

In un grafico a dispersione, la prima colonna contiene i numeri che collocano i punti da sinistra a destra.

## Grafici con una cartella di lavoro: formule consentite

Un grafico che ha una cartella di lavoro associata (creata qui, oppure arrivata con la sua cartella di lavoro) apre quella cartella di lavoro come foglio quando fai clic su **Modifica dati** nella scheda **Grafico** o nella scheda **Formato grafico**. Scrivi in qualsiasi cella, usa la barra della formula sopra le celle e usa le schede se la cartella di lavoro ha più fogli. Un numero letto dal grafico può essere una formula, come `=SOMMA(B2:B5)`, oppure un riferimento a una cella di un altro foglio della stessa cartella di lavoro. Fai clic su **Fine** e il grafico mostra il contenuto attuale delle celle. La cartella di lavoro, con le sue formule, e i numeri del grafico vengono salvati insieme come un'unica operazione annullabile. **Annulla** o **Esc** non modifica nulla.

Il foglio non apre mai un altro file e non scarica nulla dal web. Una cartella di lavoro molto grande non viene aperta come foglio. Se aggiungi una riga o una colonna sopra o all'interno delle celle che il grafico legge, il grafico le segue. Se aggiungi, elimini, rinomini o sposti un foglio, oppure elimini le celle che il grafico legge, il foglio lo segnala e **Fine** resta disattivato finché non annulli l'operazione.

Le celle che il grafico legge sono evidenziate a colori, e una linea sopra le celle le indica. Per aggiungere una serie a un grafico creato qui, riempi la colonna subito a destra dell'ultima serie, con il nome in alto e un numero sotto. Per aggiungere un punto, riempi la riga subito sotto l'ultima. Scegli **Fine** e il grafico lo acquisisce. Per togliere l'ultima serie o l'ultimo punto, svuota la sua colonna o riga. Uno spazio vuoto, cioè una colonna o riga vuota in mezzo, non viene acquisito, e una cella vuota oppure un errore come #DIV/0! lascia una interruzione nel grafico.

**Seleziona dati** e **Scambia righe e colonne** restano disponibili per un grafico creato qui finché le sue celle sono affiancate in questo modo. Ricreano la cartella di lavoro a partire dai numeri che il grafico contiene, quindi una formula diventa il suo risultato (Annulla lo riporta indietro). Se sposti le celle a distanza, per esempio inserendo una colonna tra due serie, **Fine** lo segnala prima e ti permette di tornare indietro. Una serie che hai nascosto con il filtro del grafico resta nascosta quando modifichi i dati, e il foglio mostra tutte le sue celle.

## Grafici salvati da altri programmi

Alcuni grafici salvati da altri programmi conservano i propri numeri in una piccola **cartella di lavoro** (un file di fogli di calcolo) memorizzata all'interno del tuo file. Seleziona un grafico di questo tipo e fai clic su **Formato grafico > Modifica dati**. La tabella mostra le celle di quella cartella di lavoro che il grafico legge. Cambia un numero, un nome sotto un punto o il nome di una serie, e fai clic su **OK**. La modifica viene scritta insieme nella cartella di lavoro e nel grafico, come un'unica operazione annullabile, così anche gli altri programmi mostrano i nuovi numeri.

Non puoi aggiungere o rimuovere una riga o una colonna di questo tipo di grafico, e **Dati grafico** e **Scambia righe e colonne** sono disattivati, perché il grafico è legato a quelle celle. Lo stesso vale quando il grafico legge celle di un altro file, in un blocco che non è una sola colonna o una sola riga, oppure in celle che contengono una formula, una data o parole dove dovrebbe esserci un numero. Il comando è disattivato e la sua descrizione spiega il motivo.

## Cambiare l'aspetto

Questi comandi si trovano nella scheda **Formato grafico**. Ciascuno è un'unica operazione annullabile, e il grafico mantiene i propri colori e il resto del suo aspetto.

- **Cambia tipo di grafico** trasforma il grafico in un altro tipo con gli stessi numeri. Per passare a un tipo azionario, le serie del grafico devono essere nell'ordine richiesto da quel tipo; se non lo sono, il programma ti indica l'ordine e lascia il grafico com'è.
- **Titolo grafico** mostra o nasconde il titolo. **Modifica titolo grafico** cambia le sue parole.
- **Legenda** è la chiave che indica quale colore corrisponde a quale serie. Mettila a destra, in alto, a sinistra o in basso, oppure eliminala.
- **Assi** mostra o nasconde la linea delle parole sotto il grafico (le **categorie**) e la linea dei numeri accanto a essa (i **valori**), e imposta un titolo per ciascuna. Un grafico a torta non ha assi.
- **Linee della griglia** disegna linee sottili attraverso il grafico per aiutare a seguire i numeri. Le linee **principali** si trovano in corrispondenza dei numeri principali sul lato, e le linee **secondarie** si trovano tra di esse.
- **Stile grafico** sceglie uno degli otto stili complessivi.
- **Etichette dati** scrive ogni numero sulla sua colonna, sul suo punto o sulla sua fetta.

## La scheda Grafico

Seleziona un grafico e si apre la scheda **Grafico** accanto alla scheda **Formato grafico**. Tutto ciò che si trova lì modifica il grafico in un'unica operazione annullabile.

- **Elementi grafico** aggiunge, toglie o colloca una parte del grafico: **Assi**, **Titoli assi**, **Titolo grafico**, **Etichette dati** (che cosa mostrano, dove si trovano e il segno tra di esse), **Linee della griglia**, **Legenda**, **Barre di errore** (barre brevi che mostrano di quanto un numero può discostarsi), **Linee** (linee di caduta, linee massimo-minimo e barre di salita e discesa), **Tabella dati** (una griglia dei numeri sotto il grafico, con una colonna per ogni categoria; il suo elenco attiva e disattiva la tabella e imposta le linee tra le righe, le linee tra le colonne, il contorno e le chiavi della legenda, che mostrano accanto al nome il colore di ciascuna serie; è offerta per i grafici a colonne, a linee e ad area) e **Linea di tendenza** (una linea che mostra la direzione verso cui si dirigono i numeri, con la sua equazione se la vuoi).
- **Layout** imposta più parti insieme, come il titolo, la legenda, le etichette e le linee della griglia.
- **Colori** assegna alle serie un nuovo insieme di colori. **Aspetto** dà all'intero grafico un aspetto, come semplice, pulito, scuro o morbido.
- **Scambia righe e colonne** inverte i numeri: le serie diventano le parole sotto i punti, e quelle parole diventano le serie.
- **Dati grafico** elenca le serie. Seleziona quelle da disegnare, cambia i loro nomi e spostale su o giù.
- **Modifica dati** apre la tabella dei numeri.
- **Tipo di grafico** mostra un'immagine di ciascun tipo. Scegli un tipo per l'intero grafico, oppure scegline uno per ogni serie, per esempio colonne con una linea sopra.
- **Formato parte del grafico** imposta il riempimento e la linea dell'area del grafico, dell'area di tracciamento (il riquadro in cui si trovano i segni) o di una singola serie. Per una linea, imposta anche se è smussata e quale segno si trova in ciascun punto.
- **Elemento corrente** elenca le parti del grafico: l'area del grafico, l'area di tracciamento e ciascuna serie. Sceglierne una e **Formato selezione** apre la finestra di formato su quella parte. **Ripristina in base allo stile** elimina ciò che è stato impostato sulla parte scelta e riassegna ciò che le dà lo stile del grafico. Per l'area del grafico, si tratta del suo riempimento, della sua linea e del colore del testo impostato da un aspetto (il testo chiaro dell'aspetto scuro torna al colore del testo del tema). Per l'area di tracciamento, sono il suo riempimento e la sua linea. Per una serie, è il suo colore (quello assegnato dalla scelta Colori o dallo stile del grafico), il suo contorno, i suoi segni come li prevede il tipo di grafico, e i colori dei suoi punti; una linea smussata resta tale quando il tipo di grafico è smussato. Non modifica titoli, legenda, etichette, assi, linee della griglia o dati, e non fa nulla su una parte già conforme. È un passaggio di Annulla.
- **Formato asse orizzontale** e **Formato asse verticale** impostano i numeri minimo e massimo, la dimensione di ogni intervallo, l'ordine, il punto in cui l'altro asse lo interseca, l'aspetto dei numeri e i segni di graduazione.

## I pulsanti accanto a un grafico

Tre piccoli pulsanti si trovano a destra di un grafico selezionato.

- **Elementi grafico** (il più) apre lo stesso menu di **Elementi grafico** nella scheda Grafico.
- **Colori e stili del grafico** (il pennello) elenca i set di colori e gli aspetti.
- **Filtri grafico** (l'imbuto) elenca le serie. Deseleziona una serie per escluderla dall'immagine. Il file la conserva comunque, quindi ricompare quando la selezioni di nuovo. Un grafico mantiene sempre visibile almeno una serie.

## Grafici in altre presentazioni

Un grafico in un file **.pptx** si apre come grafico modificabile quando contiene i propri numeri al suo interno. Se un grafico legge i suoi numeri da un foglio di calcolo conservato insieme a esso, puoi modificare tutto tranne i numeri. Un grafico con parti che JeffDeck non modifica, come effetti speciali, viene mantenuto così com'è.

## Salvataggio, stampa e PDF

- Un file **.pptx** conserva il grafico come grafico, quindi si apre come grafico qui e negli altri programmi.
- Un file **.odp** non ha un modo per conservare un grafico che si apra come tale qui. JeffDeck salva il grafico come immagine, e il messaggio che compare dopo il salvataggio lo indica.
- Il **PDF** e la stampa disegnano il grafico come linee, forme e testo reale, non come immagine, quindi resta nitido a qualsiasi dimensione.
