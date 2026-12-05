# Grafici
<!-- keywords: grafico, grafici, diagramma, istogramma, colonne, barre, linee, torta, ciambella, area, dispersione, inserisci grafico, grafico da file, importa grafico, dati grafico, modifica dati, titolo grafico, legenda, etichette dati, tipo di grafico, formato grafico, assi, titolo asse, linee della griglia, stile grafico, linea di tendenza, barre di errore, colori grafico, layout rapido, formato parte grafico -->

Un **grafico** trasforma i numeri in un'immagine, come colonne, una linea o fette di una torta. Questo argomento spiega come inserire un grafico in una pagina, come digitarne i numeri e come cambiarne l'aspetto.

## Inserire un grafico in una pagina

1. Vai alla pagina in cui deve comparire il grafico.
2. Fai clic su **Inserisci > Grafico** e scegli un tipo: colonne, colonne impilate, colonne 100% impilate, barre, barre impilate, linee, linee con indicatori, torta, ciambella, area, area impilata, dispersione, radar, radar con indicatori, radar riempito, massimo-minimo-chiusura, apertura-massimo-minimo-chiusura, volume-massimo-minimo-chiusura, volume-apertura-massimo-minimo-chiusura, bolle o bolle con effetto 3-D.

Un grafico **azionario** mostra i prezzi: una linea per ogni categoria, dal prezzo più alto a quello più basso, con un piccolo punto per la chiusura oppure, quando c'è l'apertura, una barra tra apertura e chiusura (chiara in caso di rialzo, scura in caso di ribasso). Il grafico viene creato dalle colonne così come sono, da sinistra a destra, e nessun controllo verifica che i numeri siano coerenti con la loro posizione; perciò disponili in quest'ordine: massimo, minimo e chiusura; apertura, massimo, minimo e chiusura; volume, massimo, minimo e chiusura; oppure volume, apertura, massimo, minimo e chiusura. Se le colonne sono in un altro ordine, il grafico viene comunque disegnato, ma i segni hanno un significato diverso (il punto di chiusura va sulla terza colonna dei prezzi e la scatola va dalla prima alla ultima colonna dei prezzi). Con il volume, questo è letto sull'asse di sinistra e i prezzi sono letti su un secondo asse a destra. Se il numero di colonne non corrisponde al tipo, JeffPub indica quante ne servono e non crea alcun grafico.

Un grafico a **bolle** mostra tre numeri per ogni punto: quanto è distante in orizzontale (x), quanto è alto (y) e quanto è grande la sua bolla (dimensione). In JeffCrunch, seleziona le celle con i valori x nella prima colonna e poi, per ogni serie, una colonna di valori y e una colonna di dimensioni, in modo che le colonne dopo la prima siano a coppie; un'ultima colonna rimasta libera è una serie le cui bolle hanno tutte la stessa dimensione (lo stesso vale, ruotato, per le righe). Con solo due colonne, ogni bolla ha la stessa dimensione. Una singola colonna o riga viene rifiutata con un messaggio e non viene creato alcun grafico. In Write, Deck e Pub, **Modifica dati** elenca prima i numeri x e poi, affiancati, i numeri y di ogni serie e le sue dimensioni. La bolla più grande occupa circa un quarto dell'altezza dell'area del grafico, e ogni altra bolla viene disegnata in modo che sia la sua area, non la sua larghezza, a essere proporzionale alla dimensione. Una bolla di dimensione 0, senza dimensione o con una dimensione che non è un numero non viene disegnata, così come una bolla negativa, a meno che tu non scelga di mostrare le bolle negative; una bolla negativa mostrata è bianca con un contorno nero sottile e ha la dimensione del suo valore senza il segno meno. Gli assi vengono allargati in modo che nessuna bolla venga tagliata, a meno che tu non li fissi; in quel caso le bolle vengono tagliate al bordo dell'area del grafico. L'**effetto 3-D** dà a ogni bolla un ombreggiatura da sfera; le bolle restano cerchi piatti. Per cambiare il modo in cui le bolle vengono disegnate, fai clic sul pulsante **Elementi grafico** (+) e scegli **Bolle**: **Scala dimensioni bolle** imposta la grandezza della bolla più grande, da 0 a 300 percento (100 è la dimensione usuale, e le bolle crescono più lentamente del numero); **Mostra bolle negative** disegna le bolle di dimensione negativa; **La dimensione è l'area** oppure **La dimensione è la larghezza** stabilisce che cosa rappresenta la dimensione. **Scambia righe e colonne** non è offerto per un grafico a bolle, perché i suoi numeri x, y e dimensioni non sono dello stesso tipo. Trasformare un grafico in un grafico a bolle colloca i punti in base ai numeri delle categorie (oppure 1, 2, 3 per le parole) e assegna loro una sola dimensione; riportarlo al tipo precedente mantiene le dimensioni. I grafici a bolle vengono disegnati con una parte delle bolle quando ce ne sono più di quante un'immagine possa mostrare, ma quelle più grandi vengono sempre conservate.

Un grafico **impilato** sovrappone le serie una sopra l'altra. Un grafico **100% impilato** rende ogni pila della stessa altezza, così vedi le quote. Un grafico a **dispersione** colloca ogni punto dove indicano i suoi due numeri.

Il grafico compare al centro della pagina con numeri di esempio e si apre la scheda **Formato grafico**. Un grafico è un oggetto come un'immagine o una forma: trascinalo per spostarlo, trascina una maniglia per cambiarne le dimensioni (il grafico viene disegnato di nuovo per adattarsi, così le sue parole mantengono la forma corretta) e ruotalo con **Ruota** nel gruppo **Disponi**.

## Importare un grafico da un file

Fai clic su **Inserisci > Grafico > Da file**, poi scegli una presentazione (.pptx), un documento (.docx) o una cartella di lavoro (.xlsx). Se il file contiene un solo grafico, questo viene inserito. Se ne contiene più di uno, un elenco mostra dove si trova ciascuno (la diapositiva, il foglio o il paragrafo che lo precede); scegline uno e fai clic su **OK**. Vengono elencati al massimo i primi 200 grafici, e l'elenco segnala quando ce ne sono di più.

- Il grafico viene inserito al centro della pagina come un'unica operazione annullabile.
- Un grafico proveniente da una presentazione o da un documento arriva con la sua cartella di lavoro. Quando la griglia può contenere i suoi numeri, **Modifica dati** modifica le celle, come per qualsiasi grafico che abbia una cartella di lavoro.
- Un grafico proveniente da una cartella di lavoro arriva con i numeri che mostra, non con le celle della cartella di lavoro, e la barra di stato lo segnala. Quando la griglia può contenere questi numeri, **Modifica dati** li cambia qui, e mai nella cartella di lavoro.
- Il grafico è una copia. Non viene mantenuto alcun collegamento al file, e una modifica successiva al file non lo raggiunge. Una cartella di lavoro che il grafico indica con un nome di file o un indirizzo web non viene mai aperta: il grafico mantiene i numeri che mostra e la barra di stato indica che non ha potuto mantenere la sua cartella di lavoro.
- Alcuni grafici vengono inseriti in sola lettura: il grafico viene mostrato così com'è, i suoi numeri non possono essere modificati qui, e la barra di stato spiega il motivo (per esempio, il grafico ha parti conservate così come sono, oppure legge celle che la griglia non può seguire). I comandi per i suoi numeri sono attenuati e le loro descrizioni lo spiegano.
- Un grafico di un tipo che non può ancora essere disegnato compare nell'elenco, ma sceglierlo non inserisce nulla e viene mostrato un messaggio.

## Digitare i propri numeri

Seleziona il grafico e fai clic su **Formato grafico > Modifica dati**. Si apre una tabella.

- La prima colonna contiene le parole sotto i punti (le **categorie**), come i mesi.
- La prima riga contiene il nome di ogni **serie**, cioè un insieme di numeri, come un prodotto.
- Le altre celle contengono i numeri.

Fai clic su **Aggiungi riga** o **Aggiungi colonna** per aggiungerne, oppure su **Elimina ultima riga** o **Elimina ultima colonna** per toglierne. Fai clic su **OK**. Se una cella non contiene un numero, il grafico non viene modificato e la barra di stato indica la riga. Un grafico può avere fino a 200 categorie e 24 serie.

Per un grafico a dispersione, la prima colonna contiene i numeri che collocano i punti da sinistra a destra.

## Grafici con una cartella di lavoro: formule ammesse

Un grafico che ha una cartella di lavoro alle spalle (creata qui oppure arrivata insieme alla sua cartella di lavoro) apre quella cartella di lavoro come foglio quando fai clic su **Formato grafico > Modifica dati**. Scrivi in una cella qualsiasi, usa la barra della formula sopra le celle e usa le schede se la cartella di lavoro ha più fogli. Un numero letto dal grafico può essere una formula, come `=SOMMA(B2:B5)`, oppure un riferimento a una cella di un altro foglio della stessa cartella di lavoro. Fai clic su **Fine** e il grafico mostra il contenuto attuale delle celle. La cartella di lavoro, con le sue formule, e i numeri del grafico vengono salvati insieme come un'unica operazione annullabile. **Annulla** oppure **Esc** non modificano nulla.

Il foglio non apre mai un altro file e non recupera nulla dal web. Una cartella di lavoro molto grande non viene aperta come foglio. Se aggiungi una riga o una colonna sopra o all'interno delle celle che il grafico legge, il grafico le segue. Se aggiungi, elimini, rinomini o sposti un foglio, oppure elimini le celle che il grafico legge, il foglio lo segnala e **Fine** resta disattivato finché non annulli l'operazione.

Le celle che il grafico legge sono evidenziate a colori, e una linea sopra le celle le indica. Per aggiungere una serie a un grafico creato qui, riempi la colonna subito a destra dell'ultima serie, con il suo nome in cima e un numero sotto. Per aggiungere un punto, riempi la riga subito sotto l'ultima. Scegli **Fine** e il grafico lo acquisisce. Per togliere l'ultima serie o l'ultimo punto, svuota la sua colonna o riga. Uno spazio vuoto, cioè una colonna o riga vuota in mezzo, non viene acquisito, e una cella vuota oppure un errore come #DIV/0! lascia un vuoto nel grafico.

**Seleziona dati** e **Scambia righe e colonne** restano disponibili per un grafico creato qui finché le sue celle sono affiancate in questo modo. Questi comandi ricreano la cartella di lavoro a partire dai numeri che il grafico contiene, quindi una formula diventa il suo risultato (Annulla lo riporta indietro). Se sposti le celle lontano l'una dall'altra, per esempio inserendo una colonna tra due serie, **Fine** lo segnala prima e ti permette di tornare indietro. Una serie che hai nascosto con il filtro del grafico resta nascosta quando modifichi i dati, e il foglio mostra tutte le sue celle.

Un grafico creato qui conserva anche una piccola cartella di lavoro (un file di foglio di calcolo) all'interno del tuo file, con le stesse parole e gli stessi numeri, così un altro programma può aprire i dati del grafico. Le parole di un grafico non possono superare 256 caratteri, e un'interruzione di riga o un altro carattere di controllo diventa uno spazio. Una serie senza nome viene chiamata **Serie1**, **Serie2** e così via. Quando il documento contiene già il numero massimo di cartelle di lavoro che può conservare, la barra di stato segnala che un grafico non ha potuto conservare la sua cartella di lavoro, e il grafico mantiene i suoi numeri al proprio interno.

## Cambiare l'aspetto

Questi comandi si trovano nella scheda **Formato grafico**. Ciascuno è un'unica operazione annullabile, e il grafico mantiene i suoi colori e il resto del suo aspetto.

- **Cambia tipo di grafico** trasforma il grafico in un altro tipo con gli stessi numeri. Per passare a un tipo azionario, le serie del grafico devono essere nell'ordine richiesto da quel tipo; se non lo sono, il programma te lo indica e lascia il grafico com'è.
- **Titolo grafico** mostra o nasconde il titolo. **Modifica titolo grafico** ne cambia il testo.
- **Legenda** è la chiave che indica quale colore corrisponde a quale serie. Collocala a destra, in alto, a sinistra o in basso, oppure eliminala.
- **Assi** mostra o nasconde la linea di parole sotto il grafico (le **categorie**) e la linea di numeri accanto a essa (i **valori`), e imposta un titolo per ciascuna. Un grafico a torta non ha assi.
- **Linee della griglia** disegna linee leggere attraverso il grafico per aiutare a seguire i numeri. Le linee **principali** si trovano in corrispondenza dei numeri principali sul lato, e le linee **secondarie** si trovano tra di esse.
- **Stili grafico** sceglie uno tra otto stili complessivi.
- **Etichette dati** scrive ogni numero sulla sua colonna, sul suo punto o sulla sua fetta.

## Aggiungere linee di tendenza, barre di errore e colori

Seleziona il grafico. Accanto ad esso compaiono tre piccoli pulsanti, e gli stessi comandi si trovano nella scheda **Formato grafico**.

- **Elementi grafico** (il pulsante con il segno più) aggiunge o toglie una parte del grafico: il titolo, le etichette, una tabella dei numeri e altro. La voce **Linea di tendenza** disegna una linea attraverso i punti che indica dove stanno andando (lineare, esponenziale e altri tipi), e può scrivere sul grafico l'equazione della linea. La voce **Barre di errore** disegna una piccola barra per ogni punto che indica di quanto il numero reale può differire da quello mostrato: una quantità fissa, una percentuale o una dispersione dei numeri.
- **Layout** sceglie uno tra diversi schemi predefiniti di titolo, legenda ed etichette.
- **Colori** cambia i colori con cui sono disegnate le serie. **Stili** (il pulsante a pennello) sceglie un aspetto complessivo.
- **Filtri grafico** (il pulsante a imbuto) nasconde una serie senza eliminarne i numeri.
- **Formato grafico** apre una finestra per l'aspetto di una parte: l'intero grafico, l'area del grafico oppure una serie. **Formatta asse orizzontale** e **Formatta asse verticale** impostano l'intervallo, i passi e il formato dei numeri di un asse.
- **Selezione corrente** elenca le parti del grafico: l'area del grafico, l'area di tracciamento e ogni serie. Scegline una, e **Formato selezione** apre la finestra di formato su quella parte. **Ripristina per corrispondere allo stile** elimina ciò che era stato impostato sulla parte scelta e riporta quello che le assegna lo stile del grafico. Per l'area del grafico, significa il suo riempimento, la sua linea e il colore del testo impostato da uno stile (il testo chiaro dell'aspetto scuro torna al colore del testo del tema). Per l'area di tracciamento, significa il suo riempimento e la sua linea. Per una serie, significa il suo colore (quello assegnato dalla scelta Colori o dallo stile del grafico), il suo contorno, i suoi indicatori come li prevede quel tipo di grafico e i colori dei suoi punti; una linea smussata resta tale quando il tipo di grafico è smussato. Non modifica titoli, legenda, etichette, assi, linee della griglia o dati, e non fa nulla a una parte che già corrisponde allo stile. È un'unica operazione di Annulla.
- **Dati grafico** e **Scambia righe e colonne** cambiano quali numeri sono le serie e quali le categorie.

Ciascuno di questi comandi è un'unica operazione annullabile.

## Salvataggio, stampa e PDF

- Un file **.jpub** conserva il grafico come grafico, così puoi aprirlo più tardi e modificarne i numeri.
- Un file **.pub** non può contenere un grafico che altri programmi aprono come grafico. JeffPub salva il grafico come immagine e ti indica quanti grafici ha salvato in questo modo. Conserva una copia **.jpub** se vuoi modificare i numeri in seguito.
- **PDF** e la stampa disegnano il grafico come linee, forme e testo reale, non come immagine, così resta nitido a qualsiasi dimensione.
