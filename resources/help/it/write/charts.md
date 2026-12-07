# Grafici
<!-- keywords: grafico, grafici, diagramma, grafico a colonne, grafico a barre, grafico a linee, grafico a torta, ciambella, area, dispersione, inserisci grafico, dati grafico, modifica dati, titolo grafico, legenda, etichette dati, tipo di grafico, formato grafico, assi, titolo asse, linee della griglia, stile grafico, elementi grafico, layout, colori, aspetti, scambia righe e colonne, tipo di grafico, formatta asse, barre di errore, linea di tendenza, filtri grafico, elementi grafico, torta, istogramma, bolle, grafico azionario -->

Un **grafico** trasforma i numeri in un'immagine, come colonne, una linea o fette di una torta. Questo argomento spiega come inserire un grafico in un documento, come digitarne i numeri e come cambiarne l'aspetto.

## Inserire un grafico

1. Posiziona il cursore dove deve comparire il grafico.
2. Fai clic su **Inserisci > Grafico** e scegli un tipo: colonne, colonne impilate, colonne impilate al 100%, barre, barre impilate, linee, linee con indicatori, torta, ciambella, area, area impilata, dispersione, radar, radar con indicatori, radar riempito, massimo-minimo-chiusura, apertura-massimo-minimo-chiusura, volume-massimo-minimo-chiusura, volume-apertura-massimo-minimo-chiusura, bolle o bolle con effetto 3-D.

Un grafico **azionario** mostra i prezzi: una linea per ogni categoria, dal prezzo più alto a quello più basso, con un piccolo punto per la chiusura oppure, dove c'è l'apertura, una barra tra apertura e chiusura (chiara per un rialzo, scura per un ribasso). Il grafico viene costruito dalle colonne così come sono, da sinistra a destra, e nulla verifica che i numeri siano adatti alla loro posizione; perciò inseriscili in quest'ordine: massimo, minimo e chiusura; apertura, massimo, minimo e chiusura; volume, massimo, minimo e chiusura; oppure volume, apertura, massimo, minimo e chiusura. Se le colonne sono in un altro ordine il grafico viene comunque disegnato, ma i segni hanno un altro significato (il punto della chiusura va sulla terza colonna dei prezzi, e il riquadro va dalla prima colonna dei prezzi all'ultima). Con il volume, il volume è rappresentato da colonne lette sull'asse di sinistra e i prezzi sono letti su un secondo asse a destra. Se il numero di colonne non corrisponde al tipo, JeffOffice indica quante ne servono e non crea alcun grafico.

Un grafico a **bolle** mostra tre numeri per ogni punto: la sua posizione orizzontale (x), la sua altezza (y) e la dimensione della sua bolla (grandezza). In JeffCrunch, seleziona le celle con i valori x nella prima colonna e poi, per ogni serie, una colonna di valori y e una colonna di grandezze, in modo che le colonne dopo la prima siano a coppie; un'ultima colonna rimasta libera è una serie le cui bolle hanno tutte la stessa grandezza (lo stesso vale, ruotato, per le righe). Con solo due colonne, ogni bolla ha la stessa grandezza. Una sola colonna o una sola riga viene rifiutata con un messaggio e non viene creato alcun grafico. In Write, Deck e Pub, **Modifica dati** elenca prima i numeri x e poi, affiancati, i numeri y di ogni serie e le sue grandezze. La bolla più grande è alta circa un quarto dell'area di tracciamento del grafico, e ogni altra bolla è disegnata in modo che sia la sua superficie, non la sua larghezza, a essere proporzionale alla grandezza. Una bolla di grandezza 0, senza grandezza o con una grandezza che non è un numero non viene disegnata; non viene disegnata nemmeno una bolla negativa, a meno che tu non scelga di mostrare le bolle negative. Una bolla negativa mostrata è bianca con un contorno nero sottile e ha la dimensione della sua grandezza senza il segno meno. Gli assi vengono resi abbastanza ampi perché nessuna bolla venga tagliata, a meno che tu non li fissi; in quel caso le bolle vengono tagliate al bordo dell'area di tracciamento. L'**effetto 3-D** ombreggia ogni bolla come una sfera; le bolle restano cerchi piatti. Per cambiare il modo in cui vengono disegnate le bolle, fai clic sul pulsante **Elementi grafico** (+) e scegli **Bolle**: **Scala dimensioni bolle** imposta la dimensione della bolla più grande, da 0 a 300 per cento (100 è la dimensione normale, e le bolle crescono più lentamente del numero), **Mostra bolle negative** disegna le bolle di grandezza negativa, e **La dimensione è l'area** o **La dimensione è la larghezza** stabilisce che cosa rappresenta la grandezza. **Scambia righe e colonne** non è offerto per un grafico a bolle, perché i suoi numeri x, y e le sue grandezze non sono dello stesso tipo. Cambiando un grafico in un grafico a bolle, i suoi punti vengono posizionati in base ai numeri delle categorie (oppure 1, 2, 3 se le categorie sono parole) e ricevono tutti una stessa dimensione; tornando indietro, le dimensioni vengono mantenute. Quando le bolle sono più di quante ne possa mostrare un'immagine, il grafico ne disegna solo una parte, ma quelle più grandi vengono sempre mantenute.

Un grafico **impilato** sovrappone le serie una sopra l'altra. Un grafico **impilato al 100%** fa sì che ogni pila abbia la stessa altezza, così vedi le quote. Un grafico a **dispersione** mette ogni punto dove indicano i suoi due numeri.

Il grafico viene inserito con dati di esempio, allineato al testo, come una lettera grande. Si apre la scheda **Formato grafico**.

## Portare un grafico da un file

Posiziona il cursore dove deve comparire il grafico, fai clic su **Inserisci > Grafico > Da file** e scegli una presentazione (.pptx), un documento (.docx) o una cartella di lavoro (.xlsx). Se il file contiene un solo grafico, questo viene inserito. Se ne contiene più di uno, appare un elenco che indica dove si trova ciascuno (la diapositiva, il foglio o il paragrafo che lo precede); scegline uno e fai clic su **OK**. Vengono elencati al massimo i primi 200 grafici, e l'elenco indica quando ce ne sono di più.

- Il grafico viene inserito allineato al testo, come un'unica operazione da annullare.
- Un grafico proveniente da una presentazione o da un documento arriva con la sua cartella di lavoro. Quando la griglia può contenere i suoi numeri, **Modifica dati** modifica le celle, come per qualsiasi grafico che abbia una cartella di lavoro.
- Un grafico proveniente da una cartella di lavoro arriva con i numeri che mostra, non con le celle della cartella di lavoro, e la barra di stato lo indica. Quando la griglia può contenere quei numeri, **Modifica dati** li modifica qui, e mai la cartella di lavoro.
- Il grafico è una copia. Non viene mantenun collegamento al file, e una modifica successiva al file non lo raggiunge. Una cartella di lavoro che il grafico indica con un nome di file o un indirizzo web non viene mai aperta: il grafico mantiene i numeri che mostra.
- Un documento conserva al massimo 300 cartelle di lavoro di grafici, per un totale di 64 MB di tutte le loro parti. Un grafico oltre questo limite arriva con i numeri che mostra, e la barra di stato lo indica.
- Alcuni grafici vengono inseriti in sola lettura: il grafico viene mostrato così com'è, i suoi numeri non possono essere modificati qui, e la barra di stato spiega il motivo. I comandi per i suoi numeri sono disattivati, e le relative descrizioni lo indicano.
- Un grafico di un tipo che non può ancora essere disegnato compare nell'elenco, ma sceglierlo non inserisce nulla e appare un messaggio che lo spiega.

## Digitare i propri numeri

Seleziona il grafico e fai clic su **Formato grafico > Modifica dati**. Si apre una tabella.

- La prima colonna contiene le parole sotto i punti (le **categorie**), come i mesi.
- La prima riga contiene il nome di ogni **serie**, cioè un insieme di numeri, come un prodotto.
- Le altre celle contengono i numeri.

Fai clic su **Aggiungi riga** o **Aggiungi colonna** per aggiungerne, oppure su **Elimina ultima riga** o **Elimina ultima colonna** per toglierne. Fai clic su **OK**. Se una cella non è un numero, il grafico non viene modificato e la barra di stato indica la riga. Un grafico può avere fino a 200 categorie e 24 serie.

Per un grafico a dispersione, la prima colonna contiene i numeri che collocano i punti da sinistra a destra.

Un grafico creato qui conserva anche una piccola cartella di lavoro (un file di foglio di calcolo) all'interno del file, con le stesse parole e gli stessi numeri, così un altro programma può aprire i dati del grafico. Le parole di un grafico possono contenere al massimo 256 caratteri, e un'interruzione di riga o un altro carattere di controllo diventa uno spazio. Quando scegli **Fine** nel foglio dei dati di un grafico e un nome o una parola che il grafico legge è più lungo di questo limite o contiene un'interruzione di riga, una nota lo segnala e indica che il grafico lo mostrerà su una sola riga; le celle mantengono ciò che hai digitato, e scegliendo di nuovo **Fine** si prosegue. Una serie senza nome viene chiamata **Serie1**, **Serie2** e così via. Quando il documento contiene già il numero massimo di cartelle di lavoro che conserva, la barra di stato indica che un grafico non ha potuto conservare la sua cartella di lavoro, e il grafico mantiene i suoi numeri al proprio interno.

Con **Revisioni** attivate, un grafico inserito con **Inserisci > Grafico** o **Da file** è una modifica inserita, come un'immagine incollata: nel margine compare una barra, **Rifiuta** rimuove il grafico e **Accetta** lo mantiene. Se avevi del testo selezionato, quel testo è una modifica eliminata accanto al grafico, e ciascuna delle due viene accettata o rifiutata separatamente.

## Grafici con cartella di lavoro: formule ammesse

Un grafico che ha una cartella di lavoro alle spalle (creato qui oppure arrivato con la sua cartella di lavoro) apre quella cartella di lavoro come foglio quando fai clic su **Modifica dati** nella scheda **Grafico** o nella scheda **Formato grafico**. Digita in una cella qualsiasi, usa la barra della formula sopra le celle e usa le schede se la cartella di lavoro ha più fogli. Un numero che il grafico legge può essere una formula, come `=SOMMA(B2:B5)`, oppure un riferimento a una cella di un altro foglio della stessa cartella di lavoro. Fai clic su **Fine** e il grafico mostra ciò che le celle contengono ora. La cartella di lavoro, con le sue formule, e i numeri del grafico vengono salvati insieme come un'unica operazione da annullare. **Annulla** o **Esc** non modifica nulla.

Il foglio non apre mai un altro file e non recupera nulla dal web. Una cartella di lavoro molto grande non viene aperta come foglio. Se aggiungi una riga o una colonna sopra o all'interno delle celle che il grafico legge, il grafico le segue. Se aggiungi, elimini, rinomini o sposti un foglio, oppure elimini le celle che il grafico legge, il foglio lo indica e **Fine** resta disponibile solo dopo che hai annullato l'operazione.

Le celle che il grafico legge sono evidenziate con un colore, e una linea sopra le celle le indica. Per aggiungere una serie a un grafico creato qui, riempi la colonna subito a destra dell'ultima serie, con il nome in cima e un numero sotto. Per aggiungere un punto, riempi la riga subito sotto l'ultima. Scegli **Fine** e il grafico lo acquisisce. Per togliere l'ultima serie o l'ultimo punto, svuota la sua colonna o riga. Uno spazio vuoto, cioè una colonna o una riga vuota in mezzo, non viene acquisito, e una cella vuota oppure un errore come #DIV/0! lascia una lacuna nel grafico.

**Seleziona dati** e **Scambia righe e colonne** restano disponibili per un grafico creato qui finché le sue celle sono affiancate in questo modo. Ricreano la cartella di lavoro a partire dai numeri che il grafico contiene, quindi una formula diventa il suo risultato (Annulla lo ripristina). Se sposti le celle separandole, per esempio inserendo una colonna tra due serie, **Fine** te lo segnala prima e ti permette di tornare indietro. Una serie che hai nascosto con il filtro del grafico resta nascosta quando modifichi i dati, e il foglio mostra tutte le sue celle.

## Grafici salvati da altri programmi

Alcuni grafici salvati da altri programmi conservano i loro numeri in una piccola **cartella di lavoro** (un file di foglio di calcolo) memorizzata all'interno del file. Seleziona un grafico del genere e fai clic su **Formato grafico > Modifica dati**. La tabella mostra le celle di quella cartella di lavoro che il grafico legge. Modifica un numero, un nome sotto un punto o il nome di una serie, e fai clic su **OK**. La modifica va nella cartella di lavoro e nel grafico insieme, come un'unica operazione da annullare, così anche gli altri programmi mostrano i nuovi numeri.

Non puoi aggiungere o eliminare una riga o una colonna di un grafico di questo tipo, e **Dati grafico** e **Scambia righe e colonne** sono disattivati, perché il grafico è legato a quelle celle. Lo stesso vale quando il grafico legge celle di un altro file, in un blocco che non è una sola colonna o una sola riga, oppure in celle che contengono una formula, una data o parole dove dovrebbe esserci un numero. Il comando è disattivato, e la sua descrizione spiega perché.

## Cambiare l'aspetto

Questi comandi si trovano nella scheda **Formato grafico**. Ciascuno è un'unica operazione da annullare, e il grafico mantiene i suoi colori e il resto del suo aspetto.

- **Cambia tipo di grafico** trasforma il grafico in un altro tipo con gli stessi numeri. Per passare a un tipo azionario, le serie del grafico devono essere nell'ordine richiesto da quel tipo; se non lo sono, il programma ti indica l'ordine e lascia il grafico com'è.
- **Titolo grafico** mostra o nasconde il titolo. **Modifica titolo grafico** cambia le sue parole.
- **Legenda** è la chiave che indica quale colore corrisponde a quale serie. Mettila a destra, in alto, a sinistra o in basso, oppure toglila.
- **Assi** mostra o nasconde la linea delle parole sotto il grafico (le **categorie**) e la linea dei numeri accanto (i **valori**), e imposta un titolo per ciascuna. Un grafico a torta non ha assi.
- **Linee della griglia** traccia linee sottili attraverso il grafico per aiutare a seguire i numeri. Le linee **principali** si trovano in corrispondenza dei numeri principali sul lato, e le linee **secondarie** si trovano tra di esse.
- **Stili grafico** sceglie uno tra otto stili complessivi.
- **Etichette dati** scrive ogni numero sulla sua colonna, punto o fetta.
- **Disposizione testo**, **Testo alternativo** e **Altezza** e **Larghezza** funzionano come per le immagini. Vedi [Aggiungere e modificare le immagini](pictures).

## La scheda Grafico

Seleziona un grafico e si apre la scheda **Grafico** accanto alla scheda **Formato grafico**. Tutto ciò che si trova qui modifica il grafico in un'unica operazione che puoi annullare.

- **Elementi grafico** aggiunge, elimina o colloca una parte del grafico: **Assi**, **Titoli assi**, **Titolo grafico**, **Etichette dati** (cosa contengono, dove si collocano e il segno tra di esse), **Linee della griglia**, **Legenda**, **Barre di errore** (barre corte che mostrano di quanto un numero può discostarsi), **Linee** (linee di caduta, linee massimo-minimo e barre di salita e discesa), **Tabella dati** (una griglia dei numeri sotto il grafico, con una colonna per ogni categoria; il suo elenco attiva e disattiva la tabella e imposta le linee tra le righe, le linee tra le colonne, il contorno e le chiavi della legenda, che mostrano accanto al nome il colore di ciascuna serie; è offerta per i grafici a colonne, a linee e ad area) e **Linea di tendenza** (una linea che mostra la direzione verso cui si dirigono i numeri, con la sua equazione se lo desideri).
- **Layout** imposta più parti insieme, come il titolo, la legenda, le etichette e le linee della griglia.
- **Colori** assegna alle serie un nuovo insieme di colori. **Aspetti** conferisce all'intero grafico un aspetto, come semplice, pulito, scuro o morbido.
- **Scambia righe e colonne** inverte i numeri: le serie diventano le parole sotto i punti, e quelle parole diventano le serie.
- **Dati grafico** elenca le serie. Seleziona quelle da disegnare, cambia i loro nomi e spostale in alto o in basso.
- **Modifica dati** apre la tabella dei numeri.
- **Tipo di grafico** mostra un'immagine di ciascun tipo. Scegli un tipo per l'intero grafico oppure un tipo per ciascuna serie, come colonne con una linea sopra.
- **Formatta elemento grafico** imposta il riempimento e la linea dell'area del grafico, dell'area di tracciamento (il riquadro in cui stanno i segni) o di una singola serie. Per una linea, imposta anche se è morbida e quale segno si trova in ogni punto.
- **Selezione corrente** elenca le parti del grafico: l'area del grafico, l'area di tracciamento e ogni serie. Scegline una e **Formatta selezione** apre la finestra di formato su quella parte. **Ripristina per corrispondere allo stile** elimina ciò che era stato impostato sulla parte scelta e ripristina ciò che lo stile del grafico le assegna. Per l'area del grafico significa il suo riempimento, la sua linea e il colore del testo impostato da un aspetto (il testo chiaro dell'aspetto scuro torna al colore del testo del tema). Per l'area di tracciamento significa il suo riempimento e la sua linea. Per una serie significa il suo colore (quello assegnato dalla scelta Colori o dallo stile del grafico), il suo contorno, i suoi segni come li prevede il tipo di grafico, e i colori dei suoi punti; una linea morbida resta tale quando il tipo di grafico è morbido. Non modifica titoli, legenda, etichette, assi, linee della griglia o dati, e non fa nulla su una parte che già corrisponde. È un'unica operazione di Annulla.
- **Formatta asse orizzontale** e **Formatta asse verticale** impostano i numeri minimo e massimo, la dimensione di ciascun passo, l'ordine, il punto in cui l'altro asse lo interseca, l'aspetto dei numeri e i segni di graduazione.

## I pulsanti accanto a un grafico

Tre piccoli pulsanti si trovano a destra di un grafico selezionato.

- **Elementi grafico** (il segno più) apre lo stesso menu di **Elementi grafico** della scheda Grafico.
- **Colori e stili grafico** (il pennello) elenca i set di colori e gli aspetti.
- **Filtri grafico** (l'imbuto) elenca le serie. Deseleziona una serie per escluderla dall'immagine. Il file la conserva comunque, quindi ricompare quando la selezioni di nuovo. Un grafico mantiene sempre almeno una serie visibile.

## Salvare un grafico in un file OpenDocument

Se salvi il documento come file **testo OpenDocument** (`.odt`), ogni grafico viene salvato come oggetto a sé e, riaperto, resta un grafico modificabile. Il tipo, i numeri, il titolo, la legenda, le etichette, i colori, gli assi, le linee della griglia, fino a quattro linee di tendenza per ogni serie e le barre di errore vengono tutti conservati. Alcune parti non si adattano a questo formato, come la tabella dati, le linee di caduta, le linee massimo-minimo, le barre di salita e discesa e le barre di errore i cui valori sono stati digitati. JeffWrite elenca ciò che è stato escluso quando salvi.

## Grafici in altri documenti

JeffWrite mostra i grafici contenuti in un documento e li conserva come erano. Può modificare il tipo, il titolo, la legenda e le etichette di un grafico che sa scrivere per intero. Se un grafico ha parti che JeffWrite non modifica, come effetti speciali, lo segnala e lascia il grafico intatto. Se un grafico legge i suoi numeri da un foglio di lavoro conservato con esso, puoi modificare tutto tranne i numeri.
