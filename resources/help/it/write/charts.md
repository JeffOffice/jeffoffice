# Grafici

<!-- keywords: grafico, grafici, diagramma, istogramma, grafico a colonne, grafico a barre, grafico a linee, grafico a torta, grafico a ciambella, area, dispersione, inserisci grafico, dati grafico, modifica dati, titolo grafico, legenda, etichette dati, tipo di grafico, formato grafico, assi, titolo asse, linee della griglia, stile grafico, elementi grafico, layout, colori, aspetto, dati del grafico, scambia righe e colonne, tipo grafico, formato asse, barre di errore, linea di tendenza, filtri grafico, elementi del grafico -->

Un **grafico** trasforma i numeri in un'immagine, come colonne, una linea o fette di una torta. Questo argomento spiega come inserire un grafico in un documento, come digitare i suoi numeri e come cambiarne l'aspetto.

## Inserire un grafico

1. Posiziona il cursore nel punto in cui deve comparire il grafico.
2. Fai clic su **Inserisci > Grafico** e scegli un tipo: colonne, colonne impilate, colonne impilate al 100%, barre, barre impilate, linee, linee con indicatori, torta, ciambella, aree, aree impilate, dispersione, radar, radar con indicatori, radar riempito, massimo-minimo-chiusura, apertura-massimo-minimo-chiusura, volume-massimo-minimo-chiusura, volume-apertura-massimo-minimo-chiusura, bolle o bolle con effetto 3-D.

Un grafico **azionario** mostra i prezzi: per ogni categoria una linea dal prezzo più alto al più basso, con un piccolo punto per la chiusura oppure, se c'è l'apertura, una barra tra apertura e chiusura (chiara se il prezzo sale, scura se scende). Il grafico è costruito con le colonne esattamente nell'ordine in cui si trovano, da sinistra a destra, e nessun controllo verifica che i numeri corrispondano alla loro posizione; perciò inseriscili in quest'ordine: massimo, minimo e chiusura; apertura, massimo, minimo e chiusura; volume, massimo, minimo e chiusura; oppure volume, apertura, massimo, minimo e chiusura. Se le colonne sono in un altro ordine il grafico viene comunque disegnato, ma i segni hanno un altro significato (il punto di chiusura va sulla terza colonna dei prezzi e la scatola va dalla prima colonna dei prezzi all'ultima). Con il volume, questo è rappresentato da colonne lette sull'asse di sinistra, mentre i prezzi sono letti su un secondo asse a destra. Se il numero di colonne non corrisponde al tipo, JeffOffice indica quante ne servono e non crea alcun grafico.

Un grafico a **bolle** mostra tre numeri per ogni punto: la posizione orizzontale (x), la posizione verticale (y) e la dimensione della bolla (grandezza). In JeffCrunch, seleziona le celle con i valori x nella prima colonna e poi, per ogni serie, una colonna di valori y e una colonna di grandezze, in modo che le colonne dopo la prima siano a coppie; un'ultima colonna rimasta libera è una serie le cui bolle hanno tutte la stessa dimensione (lo stesso vale disponendo i dati in righe). Con solo due colonne, ogni bolla ha la stessa dimensione. Una singola colonna o riga viene rifiutata con un messaggio e non viene creato alcun grafico. In Write, Deck e Pub, **Modifica dati** elenca per prima i numeri x e poi, affiancati, i numeri y di ogni serie e le relative grandezze. La bolla più grande occupa circa un quarto dell'altezza dell'area di tracciamento del grafico, e ogni altra bolla è disegnata in modo che sia la sua superficie, e non la sua larghezza, a essere proporzionale alla grandezza. Una bolla di grandezza 0, senza grandezza o con una grandezza che non è un numero non viene disegnata; non viene disegnata nemmeno una bolla negativa, a meno che tu non scelga di mostrare le bolle negative. Una bolla negativa mostrata è bianca, con un contorno nero sottile, e ha la dimensione corrispondente al suo valore senza il segno meno. Gli assi vengono resi abbastanza ampi perché nessuna bolla venga tagliata, a meno che tu non li fissi; in quel caso le bolle vengono tagliate al bordo dell'area di tracciamento. L'**effetto 3-D** ombreggia ogni bolla come una sfera; le bolle restano cerchi piatti. Per cambiare l'aspetto delle bolle, fai clic sul pulsante **Elementi grafico** (+) e scegli **Bolle**: **Scala dimensioni bolle** imposta la dimensione della bolla più grande, da 0 a 300 per cento (100 è la dimensione abituale, e le bolle crescono più lentamente del numero); **Mostra bolle negative** disegna le bolle di grandezza negativa; **La dimensione è l'area** oppure **La dimensione è la larghezza** stabilisce a che cosa corrisponde la grandezza. **Scambia righe e colonne** non è disponibile per un grafico a bolle, perché i numeri x, i numeri y e le grandezze non sono dello stesso tipo. Se cambi un grafico in grafico a bolle, i punti vengono posizionati secondo i numeri delle categorie (oppure 1, 2, 3 se le categorie sono parole) e ricevono un'unica dimensione; se lo riporti al tipo precedente, le dimensioni vengono mantenute. I grafici a bolle vengono disegnati solo parzialmente quando le bolle sono più di quante un'immagine può mostrarne, ma le più grandi vengono sempre conservate.

Un grafico **impilato** sovrappone le serie una sull'altra. Un grafico **impilato al 100%** fa sì che ogni pila abbia la stessa altezza, così vedi le percentuali. Un grafico a **dispersione** colloca ogni punto dove indicano i suoi due numeri.

Il grafico viene inserito con dati di esempio, allineato al testo, come una grande lettera. Si apre la scheda **Formato grafico**.

## Importare un grafico da un file

Posiziona il cursore nel punto in cui deve comparire il grafico, fai clic su **Inserisci > Grafico > Da file** e scegli una presentazione (.pptx), un documento (.docx) o una cartella di lavoro (.xlsx). Se il file contiene un solo grafico, questo viene inserito. Se ne contiene più di uno, compare un elenco che indica dove si trova ciascuno (la diapositiva, il foglio o il paragrafo a cui è collegato); scegline uno e fai clic su **OK**. Vengono elencati al massimo i primi 200 grafici, e l'elenco indica quando ce ne sono di più.

- Il grafico viene inserito allineato al testo, come un'unica operazione da annullare.
- Un grafico proveniente da una presentazione o da un documento viene importato insieme alla sua cartella di lavoro. Quando la griglia può contenere i suoi numeri, **Modifica dati** modifica le celle, come per qualsiasi grafico con una cartella di lavoro.
- Un grafico proveniente da una cartella di lavoro viene importato con i numeri che mostra, non con le celle della cartella di lavoro, e la barra di stato lo segnala. Quando la griglia può contenere questi numeri, **Modifica dati** li modifica qui, e mai la cartella di lavoro.
- Il grafico è una copia. Non viene mantenuto alcun collegamento al file, e una modifica successiva del file non lo raggiunge. Una cartella di lavoro che il grafico indica con un nome di file o un indirizzo web non viene mai aperta: il grafico conserva i numeri che mostra.
- Un documento conserva al massimo 300 cartelle di lavoro dei grafici, per un totale di 64 MB di tutte le loro parti. Un grafico oltre questo limite viene importato con i numeri che mostra, e la barra di stato lo segnala.
- Alcuni grafici vengono importati in sola lettura: il grafico viene mostrato così com'è, i suoi numeri non possono essere modificati qui, e la barra di stato spiega il motivo. I comandi per i suoi numeri sono disattivati, e le relative descrizioni dicono la stessa cosa.
- Un grafico di un tipo che non può ancora essere disegnato viene elencato, ma sceglierlo non inserisce nulla, e compare un messaggio che lo indica.

## Digitare i propri numeri

Seleziona il grafico e fai clic su **Formato grafico > Modifica dati**. Si apre una tabella.

- La prima colonna contiene le parole sotto i punti (le **categorie**), come i mesi.
- La prima riga contiene il nome di ogni **serie**, cioè di un insieme di numeri, come un prodotto.
- Le altre celle contengono i numeri.

Fai clic su **Aggiungi riga** o **Aggiungi colonna** per aggiungerne, oppure su **Rimuovi ultima riga** o **Rimuovi ultima colonna** per eliminarne. Fai clic su **OK**. Se una cella non contiene un numero, il grafico non viene modificato e la barra di stato indica quale riga. Un grafico può avere fino a 200 categorie e 24 serie.

Per un grafico a dispersione, la prima colonna contiene i numeri che collocano i punti da sinistra a destra.

Un grafico creato qui conserva anche una piccola cartella di lavoro (un file di foglio di calcolo) all'interno del file, con le stesse parole e gli stessi numeri, così un altro programma può aprire i dati del grafico. Le parole in un grafico sono limitate a 256 caratteri, e un a capo o un altro carattere di controllo diventa uno spazio. Una serie senza nome viene chiamata **Serie1**, **Serie2** e così via. Quando il documento contiene già il numero massimo di cartelle di lavoro consentito, la barra di stato indica che il grafico non ha potuto conservare la propria cartella di lavoro, e il grafico conserva i suoi numeri al proprio interno.

## Grafici con una cartella di lavoro: formule ammesse

Un grafico che ha una cartella di lavoro associata (creata qui, oppure importata con la sua cartella di lavoro) apre quella cartella di lavoro come foglio quando fai clic su **Modifica dati** nella scheda **Grafico** o nella scheda **Formato grafico**. Digita in qualsiasi cella, usa la barra della formula sopra le celle e usa le schede se la cartella di lavoro contiene più fogli. Un numero letto dal grafico può essere una formula, come `=SOMMA(B2:B5)`, oppure un riferimento a una cella di un altro foglio della stessa cartella di lavoro. Fai clic su **Fine** e il grafico mostra il contenuto attuale delle celle. La cartella di lavoro, con le sue formule, e i numeri del grafico vengono salvati insieme come un'unica operazione da annullare. **Annulla** oppure **Esc** non modifica nulla.

Il foglio non apre mai un altro file e non scarica nulla dal web. Una cartella di lavoro molto grande non viene aperta come foglio. Se aggiungi una riga o una colonna sopra o all'interno delle celle che il grafico legge, il grafico le segue. Se aggiungi, elimini, rinomini o sposti un foglio, oppure elimini le celle che il grafico legge, il foglio lo segnala e **Fine** resta disattivato finché non annulli l'operazione.

Le celle lette dal grafico sono evidenziate a colori, e una linea sopra le celle le indica. Per aggiungere una serie a un grafico creato qui, riempi la colonna subito a destra dell'ultima serie, con il nome in cima e un numero sotto. Per aggiungere un punto, riempi la riga subito sotto l'ultima. Scegli **Fine** e il grafico lo acquisisce. Per eliminare l'ultima serie o l'ultimo punto, svuota la sua colonna o riga. Uno spazio vuoto, cioè una colonna o una riga vuota in mezzo, non viene acquisito, e una cella vuota oppure un errore, come #DIV/0!, crea un vuoto nel grafico.

**Seleziona dati** e **Scambia righe e colonne** restano disponibili per un grafico creato qui finché le sue celle sono affiancate in questo modo. Questi comandi ricreano la cartella di lavoro a partire dai numeri che il grafico contiene, quindi una formula diventa il suo risultato (Annulla lo ripristina). Se sposti le celle distanti, per esempio inserendo una colonna tra due serie, **Fine** lo segnala prima e ti permette di tornare indietro. Una serie nascosta con il filtro del grafico resta nascosta quando modifichi i dati, e il foglio mostra tutte le sue celle.

## Grafici salvati da un altro programma

Alcuni grafici salvati da altri programmi conservano i propri numeri in una piccola **cartella di lavoro** (un file di foglio di calcolo) memorizzata all'interno del file. Seleziona questo tipo di grafico e fai clic su **Formato grafico > Modifica dati**. La tabella mostra le celle della cartella di lavoro che il grafico legge. Modifica un numero, un nome sotto un punto o il nome di una serie, poi fai clic su **OK**. La modifica viene salvata nella cartella di lavoro e nel grafico insieme, come un'unica operazione da annullare, così anche gli altri programmi mostrano i nuovi numeri.

Non puoi aggiungere o rimuovere una riga o una colonna di questo tipo di grafico, e **Dati grafico** e **Scambia righe e colonne** sono disattivati, perché il grafico è legato a quelle celle. Lo stesso vale quando il grafico legge celle di un altro file, in un blocco che non è una sola colonna o una sola riga, oppure in celle che contengono una formula, una data o parole dove dovrebbe esserci un numero. Il comando è disattivato e la sua descrizione spiega il motivo.

## Cambiare l'aspetto

Questi comandi si trovano nella scheda **Formato grafico**. Ognuno è un'unica operazione da annullare, e il grafico mantiene i propri colori e il resto del suo aspetto.

- **Cambia tipo di grafico** trasforma il grafico in un altro tipo con gli stessi numeri. Per passare a un tipo azionario, le serie del grafico devono essere nell'ordine richiesto da quel tipo; se non lo sono, il programma te lo indica e lascia il grafico com'è.
- **Titolo grafico** mostra o nasconde il titolo. **Modifica titolo grafico** cambia le sue parole.
- **Legenda** è la chiave che indica quale colore corrisponde a quale serie. Puoi collocarla a destra, in alto, a sinistra o in basso, oppure eliminarla.
- **Assi** mostra o nasconde la linea di parole sotto il grafico (le **categorie**) e la linea di numeri accanto ad essa (i **valori**), e imposta un titolo per ciascuna. Un grafico a torta non ha assi.
- **Linee della griglia** disegna linee sottili attraverso il grafico per aiutarti a seguire i numeri. Le linee **principali** si trovano in corrispondenza dei numeri principali sul lato, e le linee **secondarie** si trovano tra di esse.
- **Stili grafico** sceglie uno degli otto stili complessivi.
- **Etichette dati** scrive ogni numero sulla sua colonna, sul suo punto o sulla sua fetta.
- **A capo automatico del testo**, **Testo alternativo** e **Altezza** e **Larghezza** funzionano come per le immagini. Vedi [Aggiungere e modificare le immagini](pictures).

## La scheda Grafico

Seleziona un grafico e si apre la scheda **Grafico** accanto alla scheda **Formato grafico**. Tutto ciò che è presente in questa scheda modifica il grafico con un'unica operazione annullabile.

- **Elementi grafico** aggiunge, rimuove o posiziona una parte del grafico: **Assi**, **Titoli assi**, **Titolo grafico**, **Etichette dati** (cosa contengono, dove vanno e il separatore tra di esse), **Linee della griglia**, **Legenda**, **Barre di errore** (barre brevi che mostrano quanto un numero può essere impreciso), **Linee** (linee di caduta, linee massimo-minimo e barre di salita e discesa), **Tabella dati** (una griglia con i numeri sotto il grafico, con una colonna per ogni categoria; il suo elenco attiva e disattiva la tabella e imposta le linee tra le righe, le linee tra le colonne, il contorno e le chiavi della legenda, che mostrano accanto al nome il colore di ogni serie; è disponibile per i grafici a colonne, a linee e ad aree) e **Linea di tendenza** (una linea che mostra la direzione verso cui si dirigono i numeri, con la sua equazione se la vuoi).
- **Layout** imposta più parti contemporaneamente, come il titolo, la legenda, le etichette e le linee della griglia.
- **Colori** assegna alle serie un nuovo insieme di colori. **Aspetto** dà all'intero grafico un aspetto, come semplice, pulito, scuro o morbido.
- **Scambia righe e colonne** inverte i numeri: le serie diventano le parole sotto i punti, e quelle parole diventano le serie.
- **Dati grafico** elenca le serie. Seleziona quelle da disegnare, cambia i loro nomi e spostale in alto o in basso.
- **Modifica dati** apre la tabella dei numeri.
- **Tipo di grafico** mostra un'anteprima di ogni tipo. Scegline uno per l'intero grafico, oppure scegline uno per ogni serie, per esempio colonne con una linea sopra.
- **Formatta elemento grafico** imposta il riempimento e la linea della pagina del grafico, dell'area di tracciamento (il riquadro in cui si trovano i segni) oppure di una singola serie. Per una linea, imposta anche se è smussata e quale segno si trova su ogni punto.
- **Selezione corrente** elenca le parti del grafico: l'area del grafico, l'area di tracciamento e ogni serie. Scegline una e **Formato selezione** apre la finestra di formattazione su quella parte. **Ripristina per corrispondere allo stile** elimina ciò che era stato impostato sulla parte scelta e ripristina ciò che lo stile del grafico le assegna. Per l'area del grafico si tratta di riempimento, linea e colore del testo impostato da un aspetto (il testo chiaro dell'aspetto scuro torna al colore del testo del tema). Per l'area di tracciamento si tratta di riempimento e linea. Per una serie si tratta del colore (quello assegnato dalla scelta Colori o dallo stile del grafico), del contorno, dei segni come li prevede il tipo di grafico e dei colori dei suoi punti; una linea smussata resta tale quando il tipo di grafico è smussato. Non modifica titoli, legenda, etichette, assi, linee della griglia o dati, e non fa nulla su una parte già conforme. È un'unica operazione di Annulla.
- **Formato asse orizzontale** e **Formato asse verticale** impostano i numeri minimo e massimo, la dimensione di ogni intervallo, l'ordine, il punto in cui l'altro asse interseca, l'aspetto dei numeri e le tacche.

## I pulsanti accanto a un grafico

Tre piccoli pulsanti si trovano a destra di un grafico selezionato.

- **Elementi grafico** (il più) apre lo stesso menu di **Elementi grafico** nella scheda Grafico.
- **Colori e stili del grafico** (il pennello) elenca gli insiemi di colori e gli aspetti.
- **Filtri grafico** (l'imbuto) elenca le serie. Deseleziona una serie per escluderla dal grafico. Il file la conserva comunque, quindi torna visibile quando la selezioni di nuovo. Un grafico mantiene sempre visibile almeno una serie.

## Salvare un grafico in un file OpenDocument

Se salvi il documento come file **testo OpenDocument** (`.odt`), ogni grafico viene salvato come oggetto a sé stante e si riapre come grafico modificabile. Restano il tipo, i numeri, il titolo, la legenda, le etichette, i colori, gli assi, le linee della griglia, fino a quattro linee di tendenza per ogni serie e le barre di errore. Alcune parti non rientrano in quel formato, come la tabella dati, le linee di caduta, le linee massimo-minimo, le barre di salita e discesa e le barre di errore i cui valori sono stati digitati. JeffWrite elenca ciò che è stato omesso quando salvi.

## Grafici in altri documenti

JeffWrite mostra i grafici contenuti in un documento e li conserva così come sono. Può cambiare il tipo, il titolo, la legenda e le etichette di un grafico che sa scrivere per intero. Se un grafico ha parti che JeffWrite non modifica, come effetti speciali, lo segnala e lascia il grafico invariato. Se un grafico legge i propri numeri da un foglio di lavoro conservato con esso, puoi modificare tutto tranne i numeri.
