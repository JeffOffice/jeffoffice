# Imposta le pagine
<!-- keywords: tema, temi, colori del tema, caratteri del tema, colori, tipi di carattere, caratteri, accento, carattere titoli, carattere corpo, sfondo, immagine dietro le celle, piastrella, carta da parati, layout di pagina, margini, orientamento, verticale, orizzontale, carta, formato, dimensioni, area di stampa, interruzione di pagina, interruzioni, titoli di stampa, titoli, ripeti righe, scala per adattare, adatta alla pagina, linee di griglia, intestazioni, opzioni foglio, da destra a sinistra, specchio -->

La scheda **Layout di pagina** decide come un foglio viene suddiviso in pagine quando viene stampato o convertito in PDF. Ogni foglio conserva le proprie scelte, salvate nella cartella di lavoro. Ogni modifica è un'azione che si può annullare.

## Temi, colori e caratteri

Una cartella di lavoro ha un **tema**: dodici colori e due tipi di carattere (uno per i titoli e uno per il testo), che le sue celle, gli stili di cella, gli stili di tabella, le forme e i grafici possono usare senza copiarli. Quando cambi il tema, cambia tutto ciò che lo usa: una cella riempita con "Colore 1, più chiaro 40%" passa al nuovo Colore 1, più chiaro della stessa quantità.

- **Temi** elenca temi predefiniti che impostano colori e caratteri insieme. **Cerca temi** prende il tema da un file di tema, da una cartella di lavoro, da un documento o da una presentazione. **Salva tema corrente** conserva il tema di questa cartella di lavoro in un file, e **Reimposta sul tema della cartella di lavoro** ripristina il tema che la cartella aveva quando è stata aperta.
- **Colori** modifica solo i dodici colori. **Crea nuovi colori del tema** consente di impostarne di propri e di assegnare loro un nome; tutte le app di JeffOffice li elencheranno.
- **Caratteri** modifica solo i caratteri dei titoli e del testo. Le celle che usano i caratteri del tema li seguono; le celle impostate su un carattere con nome lo mantengono.

Ogni scelta è un'azione che si può annullare. I pulsanti dei colori (Colore riempimento, Colore carattere, Bordi e Colore scheda) mostrano i colori del tema in una riga, con versioni più chiare e più scure sotto ciascuno; un colore scelto da lì resta un colore del tema, quindi cambia con il tema. Un colore preso da **Colori standard** o da **Altri colori** resta quello che hai scelto.

Una nuova cartella di lavoro parte con il tema di JeffOffice. Una forma o un grafico che crei qui mantiene i colori che ha ricevuto; uno che arriva dal file e usa un colore del tema segue il tema. Una cartella di lavoro aperta da un file binario meno recente o da un file OpenDocument non ha un tema da modificare, quindi questi pulsanti non offrono nulla. Quando salvi una cartella di lavoro come file OpenDocument, che non prevede temi, i colori vengono scritti così come appaiono.

## Margini, orientamento e formato

- **Margini** imposta lo spazio vuoto intorno alle celle. **Standard**, **Ampi** e **Stretti** sono insiemi predefiniti. **Margini personalizzati** apre la finestra di dialogo Imposta pagina, dove si possono digitare i singoli valori e indicare la distanza di intestazione e piè di pagina dal bordo della carta.
- **Orientamento** è **Verticale** (la carta è più alta che larga) oppure **Orizzontale** (più larga che alta).
- **Formato** è la carta: Letter, Legal, A4 e altri. **Altri formati carta** elenca tutti i formati.
  Se il computer ha una stampante, il menu **Formato** e l'elenco **Carta** della finestra Imposta pagina contengono anche i formati che la stampante offre e l'elenco standard non prevede, ciascuno con le sue dimensioni, sotto quelli standard. Sceglierne uno imposta la pagina a quel formato, arrotondato al quarto di punto. Il formato viene salvato nel file come un formato personalizzato, quindi il file si apre allo stesso modo su un computer senza stampante. Non vengono elencati i formati più grandi della pagina più grande che questa app può creare.

## Area di stampa

Per impostazione predefinita un foglio stampa tutto ciò che contiene qualcosa: valori, formule, celle con un bordo o un riempimento visibile, e qualsiasi grafico, immagine o forma. Per stampare solo una parte:

1. Seleziona le celle che vuoi.
2. Scegli **Area di stampa > Imposta area di stampa**.

**Aggiungi selezione all'area di stampa** inserisce un secondo blocco di celle nell'area di stampa. Ogni blocco viene stampato su pagine proprie. **Cancella area di stampa** torna a stampare tutto. Le righe o le colonne inserite o eliminate all'interno dell'area di stampa la modificano insieme alle celle.

## Interruzioni di pagina

Il punto in cui una pagina finisce e ne inizia un'altra dipende dalla carta, dai margini e dalle dimensioni di righe e colonne: una riga o una colonna non viene mai tagliata a metà. Per terminare una pagina prima, seleziona la cella sotto e a destra di dove deve cadere l'interruzione, poi scegli **Interruzioni > Inserisci interruzione di pagina**. Con una riga intera selezionata, l'interruzione va sopra di essa; con una colonna intera, va a sinistra. **Rimuovi interruzione di pagina** elimina l'interruzione sopra o a sinistra della cella selezionata, e **Reimposta tutte le interruzioni di pagina** elimina tutte quelle che hai impostato. Le interruzioni impostate vengono ignorate mentre il foglio è ridotto per adattarsi alla pagina.

## La visualizzazione Anteprima interruzioni di pagina

**Visualizza > Anteprima interruzioni di pagina** (oppure il pulsante in basso a destra della finestra) mostra il foglio suddiviso nelle pagine su cui viene stampato. Le celle che si stampano restano come sono, tutto il resto è ombreggiato, e il numero di ciascuna pagina compare sopra le sue celle. Una linea tratteggiata indica un'interruzione calcolata da JeffCrunch, una linea continua un'interruzione impostata da te.

- **Spostare un'interruzione.** Trascina una linea su un'altra riga o colonna. Diventa un'interruzione impostata in quel punto, e le pagine successive vengono ricalcolate.
- **Rimuovere un'interruzione.** Trascina una linea fuori dalle celle stampate, sui numeri di riga o sulle lettere di colonna.
- **Modificare l'area di stampa.** Trascina il bordo blu delle celle stampate. Se non è stata impostata un'area di stampa, le celle che si stampano da sole diventano un'area, con quel bordo spostato.

Ogni trascinamento è un'azione di Annulla. Mentre il foglio è ridotto per adattarsi alla pagina, le sue interruzioni vengono ignorate, quindi le linee non possono essere trascinate. **Normale** ripristina le celle come erano. La visualizzazione in cui è stato lasciato ogni foglio viene salvata con la cartella di lavoro.

## La visualizzazione Layout di pagina

**Visualizza > Layout di pagina** (oppure il pulsante centrale in basso a destra della finestra) mostra il foglio come le pagine su cui viene stampato, una sotto l'altra, ciascuna come un foglio di carta con i suoi margini e uno spazio tra le pagine. Righelli corrono lungo la parte superiore e lungo il lato sinistro. Intestazione e piè di pagina sono disegnati dove verranno stampati, così come le immagini che contengono.

- **Lavorare nelle celle.** Fai clic su una cella per selezionarla, trascina per selezionarne più d'una e usa i tasti freccia, la digitazione, F2 e il doppio clic come nella visualizzazione Normale. Quello che digiti va in una striscia sopra la cella, nella sua pagina.
- **Partire dalla scheda Inserisci.** **Inserisci > Intestazione e piè di pagina** mostra le pagine (se non sono già visibili) e apre la parte centrale dell'intestazione della prima pagina, pronta per scrivere. Fai clic su un'altra parte dell'intestazione o del piè di pagina per scrivere lì.
- **Scrivere un'intestazione o un piè di pagina.** Sposta il puntatore sul margine superiore o inferiore di una pagina: le sue parti sinistra, centrale e destra si illuminano. Fai clic su una di esse e scrivi. Compare la scheda **Intestazione e piè di pagina**, con pulsanti che inseriscono il numero di pagina, il numero di pagine, la data, l'ora, la cartella e il nome del file, il nome del foglio e un'immagine; le sue opzioni permettono di definire una prima pagina diversa, pagine pari e dispari con intestazioni e piè di pagina propri, e di stabilire se l'intestazione si allarga con le celle e si allinea ai margini. **Intestazione** e **Piè di pagina** su quella scheda sono raccolte di moduli già pronti, come **Pagina 1**, **Pagina 1 di ?**, il nome del foglio, il nome del file e la data. Sceglierne uno sostituisce l'intera intestazione o il piè di pagina delle pagine in cui stai scrivendo; le parole che stavi ancora scrivendo non vengono conservate. **(nessuna)** lo svuota. **Vai a intestazione** e **Vai a piè di pagina** aprono la parte centrale di quel margine per scrivere. Premi **Ctrl+Invio**, oppure fai clic in un punto qualsiasi, per terminare; **Esc** annulla. Ogni intestazione o piè di pagina completato è un'azione di Annulla.
- **Zoom** con il cursore, oppure tieni premuto **Ctrl** e ruota la rotellina del mouse.

Vengono disegnate solo le pagine visibili, quindi un foglio di migliaia di pagine si apre subito. La visualizzazione in cui è stato lasciato ogni foglio viene salvata con la cartella di lavoro.

## Titoli di stampa

**Titoli di stampa** ripete le righe in alto e le colonne a sinistra in ogni pagina successiva a quella in cui si trovano, così che una riga di intestazione compaia su ogni pagina. Scrivi le righe (ad esempio **1:3**) e le colonne (ad esempio **A:B**) nella scheda Foglio della finestra Imposta pagina.

## Adatta alla pagina

**Larghezza** e **Altezza** riducono le celle finché il foglio non è più largo, o più alto, di quel numero di pagine. **Automatica** lascia che quella direzione usi quante pagine servono. **Scala** stampa a una percentuale della dimensione reale, da 10 a 400, e funziona quando Larghezza e Altezza sono entrambe **Automatica**. Se la riduzione renderebbe le lettere molto piccole, la schermata di stampa lo segnala.

## Opzioni del foglio

**Mostra linee di griglia** e **Mostra intestazioni** cambiano solo lo schermo. **Stampa linee di griglia** riporta sulla carta le linee tra le celle, e **Stampa intestazioni** riporta sulla carta i numeri di riga e le lettere di colonna.

**Foglio da destra a sinistra** fa leggere il foglio da destra. La colonna A passa sul bordo destro, e le colonne si contano verso sinistra. Anche i numeri di riga passano sul bordo destro. Usalo per le lingue che si scrivono da destra a sinistra, come l'arabo e l'ebraico. Cambia solo l'aspetto del foglio sullo schermo, e la scelta viene salvata con il foglio, quindi ritorna quando apri la cartella di lavoro. Non è un'azione che si può annullare: per disattivarla basta farle clic di nuovo.

## Sfondo

**Sfondo** (nel gruppo **Imposta pagina**) inserisce un'immagine dietro le celle del foglio. Scegli un'immagine PNG, JPEG, GIF o BMP. L'immagine viene ripetuta come piastrelle per riempire il foglio e si sposta con le celle quando scorri. Una cella con un colore di riempimento nasconde l'immagine, quindi dai un riempimento alle celle che vuoi leggere facilmente. L'immagine si vede solo sullo schermo: non viene stampata e non entra in un PDF.

**Elimina sfondo** rimuove l'immagine. Entrambe sono azioni che si possono annullare. L'immagine viene salvata con il foglio e ritorna quando apri la cartella di lavoro. In una copia .ods viene salvata come immagine di sfondo della pagina, che altri programmi potrebbero stampare. Un file immagine più grande di 8 MB, o con troppi punti, viene rifiutato, così come un'immagine che porterebbe tutte le immagini della cartella di lavoro (sfondi, intestazioni e piè di pagina) a superare insieme i 64 MB. Un'immagine di più di 2.400 punti per lato viene comunque affiancata alla sua dimensione reale.

## Altre opzioni

La piccola freccia nell'angolo del gruppo **Imposta pagina** apre la finestra di dialogo Imposta pagina, che contiene tutte queste opzioni e altre ancora: [La finestra di dialogo Imposta pagina](page-setup).
