# Imposta le pagine
<!-- keywords: tema, temi, colori tema, caratteri tema, colori, caratteri, colore di accento, carattere titoli, carattere corpo, sfondo, immagine dietro le celle, riquadro, carta da parati, layout di pagina, margini, orientamento, verticale, orizzontale, carta, dimensioni, area di stampa, interruzione di pagina, interruzioni, titoli di stampa, ripeti righe, titoli, adatta alla pagina, adatta, linee della griglia, intestazioni, opzioni foglio, da destra a sinistra, speculare, scala, proporzioni -->

La scheda **Layout di pagina** decide come un foglio viene suddiviso in pagine quando viene stampato o convertito in PDF. Ogni foglio conserva le proprie scelte, salvate nella cartella di lavoro. Ogni modifica è un passaggio che puoi annullare.

## Temi, colori e caratteri

Una cartella di lavoro ha un **tema**: dodici colori e due caratteri (uno per i titoli e uno per il testo normale) che le celle, gli stili di cella, gli stili di tabella, le forme e i grafici possono usare senza copiarli. Quando cambi il tema, cambia tutto ciò che lo usa: una cella riempita con "Colore 1, più chiaro 40%" passa al nuovo Colore 1, più chiaro della stessa quantità.

- **Temi** elenca temi predefiniti che impostano insieme colori e caratteri. **Cerca temi** prende il tema da un file di tema, da una cartella di lavoro, da un documento o da una presentazione. **Salva tema corrente** conserva il tema di questa cartella di lavoro in un file, e **Reimposta sul tema della cartella di lavoro** ripristina il tema che la cartella aveva quando l'hai aperta.
- **Colori** cambia solo i dodici colori. **Crea nuovi colori del tema** ti permette di definirne di propri e di dar loro un nome; tutte le app di JeffOffice li elencheranno.
- **Caratteri** cambia solo i caratteri dei titoli e del testo. Le celle che usano i caratteri del tema seguono la modifica; quelle impostate su un carattere con nome lo conservano.

Ogni scelta è un passaggio che puoi annullare. I pulsanti dei colori (Colore riempimento, Colore carattere, Bordi e Colore scheda) mostrano i colori del tema in una riga, con versioni più chiare e più scure sotto ciascuno; un colore scelto da qui resta un colore del tema, quindi cambia con il tema. Un colore scelto da **Colori standard** o da **Altri colori** resta come l'hai scelto.

Una nuova cartella di lavoro parte con il tema di JeffOffice. Una forma o un grafico creato qui conserva i colori che gli sono stati assegnati; uno arrivato dal file e che usa un colore del tema segue il tema. Una cartella di lavoro aperta da un file binario meno recente o da un file OpenDocument non ha un tema da modificare, quindi questi pulsanti non offrono nulla. Quando salvi una cartella di lavoro come file OpenDocument, che non ha temi, i colori vengono scritti così come appaiono.

## Margini, orientamento e formato

- **Margini** imposta lo spazio vuoto intorno alle celle. **Standard**, **Ampi** e **Stretti** sono insiemi predefiniti. **Margini personalizzati** apre la finestra di dialogo Imposta pagina, dove puoi digitare ciascun margine e indicare a quale distanza dal bordo della carta si trovano intestazione e piè di pagina.
- **Orientamento** è **Verticale** (la carta è più alta che larga) oppure **Orizzontale** (più larga che alta).
- **Dimensioni** è il formato della carta: A4, Letter, Legal e altri. **Altre dimensioni carta** li elenca tutti.
  Se il computer ha una stampante, il menu **Dimensioni** e l'elenco **Carta** della finestra Imposta pagina includono anche i formati che quella stampante offre e che l'elenco standard non ha, ciascuno con le proprie misure, sotto quelli standard. Scegliendone uno, la pagina assume quelle dimensioni, arrotondate a un quarto di punto. Il formato viene salvato nel file come un qualsiasi formato personalizzato, quindi il file si apre allo stesso modo su un computer senza stampante. Non vengono elencati i formati più grandi della pagina più grande che questa app può creare.

## Area di stampa

Per impostazione predefinita un foglio stampa tutto ciò che contiene qualcosa: valori, formule, celle con un bordo o un riempimento visibile, e qualsiasi grafico, immagine o forma. Per stampare solo una parte:

1. Seleziona le celle che ti interessano.
2. Scegli **Area di stampa > Imposta area di stampa**.

**Aggiungi selezione all'area di stampa** inserisce nell'area di stampa un secondo blocco di celle. Ogni blocco viene stampato su pagine proprie. **Cancella area di stampa** torna a stampare tutto. Le righe o le colonne che inserisci o elimini all'interno dell'area di stampa la modificano insieme alle celle.

## Interruzioni di pagina

Il punto in cui una pagina finisce e ne inizia un'altra dipende dalla carta, dai margini e dalle dimensioni di righe e colonne: una riga o una colonna non viene mai tagliata a metà. Per terminare una pagina prima, seleziona la cella sotto e a destra del punto in cui deve cadere l'interruzione, e scegli **Interruzioni > Inserisci interruzione di pagina**. Se è selezionata un'intera riga, l'interruzione va sopra di essa; se è selezionata un'intera colonna, va a sinistra. **Rimuovi interruzione di pagina** elimina l'interruzione sopra o a sinistra della cella selezionata, e **Reimposta tutte le interruzioni di pagina** elimina tutte quelle che hai impostato. Le interruzioni impostate vengono ignorate mentre un foglio viene ridotto per adattarsi alla pagina.

## La visualizzazione Anteprima interruzioni di pagina

**Visualizza > Interruzioni di pagina** (oppure il pulsante in basso a destra della finestra) mostra il foglio suddiviso nelle pagine su cui viene stampato. Le celle che vengono stampate restano com'erano, il resto è ombreggiato, e ogni pagina ha il proprio numero sopra le sue celle. Una linea tratteggiata è un'interruzione calcolata da JeffCrunch, una linea continua è un'interruzione impostata da te.

- **Spostare un'interruzione.** Trascina una linea su un'altra riga o colonna. Diventa un'interruzione impostata in quel punto, e le pagine successive vengono suddivise di nuovo.
- **Eliminare un'interruzione.** Trascina una linea fuori dalle celle stampate, sui numeri di riga o sulle lettere di colonna.
- **Modificare l'area di stampa.** Trascina il bordo blu delle celle stampate. Se non hai impostato un'area di stampa, le celle che si stampano da sole diventano un'area di stampa, con quel bordo spostato.

Ogni trascinamento è un passaggio di Annulla. Mentre un foglio viene ridotto per adattarsi alla pagina, le sue interruzioni vengono ignorate, quindi le linee non possono essere trascinate. **Normale** riporta le celle com'erano. La visualizzazione in cui si trova ciascun foglio viene salvata con la cartella di lavoro.

## La visualizzazione Layout di pagina

**Visualizza > Layout di pagina** (oppure il pulsante centrale in basso a destra della finestra) mostra il foglio come le pagine su cui viene stampato, una sotto l'altra, ciascuna come un foglio di carta con i suoi margini e uno spazio tra una pagina e l'altra. Lungo la parte superiore e a sinistra corrono i righelli. Intestazione e piè di pagina sono disegnati nel punto in cui verranno stampati, così come le immagini che contengono.

- **Lavorare nelle celle.** Fai clic su una cella per selezionarla, trascina per selezionarne più d'una, e usa i tasti freccia, la digitazione, F2 e il doppio clic come nella visualizzazione Normale. Quello che digiti va in una striscia sopra la cella, nella sua pagina.
- **Partire dalla scheda Inserisci.** **Inserisci > Intestazione e piè di pagina** mostra le pagine (se non sono già visibili) e apre la parte centrale dell'intestazione della prima pagina, pronta per scrivere. Fai clic su un'altra parte dell'intestazione o del piè di pagina per scrivere lì.
- **Scrivere un'intestazione o un piè di pagina.** Porta il puntatore sul margine superiore o inferiore di una pagina: le sue parti sinistra, centrale e destra si illuminano. Fai clic su una di esse e scrivi. Compare la scheda **Intestazione e piè di pagina**, con pulsanti che inseriscono il numero di pagina, il numero totale di pagine, la data, l'ora, la cartella e il nome del file, il nome del foglio e un'immagine; le sue opzioni definiscono la prima pagina, le pagine pari e dispari con intestazioni e piè di pagina propri, e indicano se l'intestazione si ingrandisce con le celle e si allinea ai margini. **Intestazione** e **Piè di pagina** in quella scheda sono raccolte di modelli pronti, come **Pagina 1**, **Pagina 1 di ?**, il nome del foglio, il nome del file e la data. Scegliendone uno si sostituisce l'intera intestazione o l'intero piè di pagina delle pagine in cui stai scrivendo (le parole che stavi ancora digitando non vengono conservate). **(nessuna)** lo svuota. **Vai a intestazione** e **Vai a piè di pagina** aprono la parte centrale di quel margine per scrivere. Premi **Ctrl+Invio**, oppure fai clic in un altro punto, per terminare; **Esc** annulla. Ogni intestazione o piè di pagina completato è un passaggio di Annulla.
- **Zoom** con il cursore, oppure tieni premuto **Ctrl** e usa la rotella del mouse.

Vengono disegnate solo le pagine visibili, quindi un foglio di migliaia di pagine si apre subito. La visualizzazione in cui si trova ciascun foglio viene salvata con la cartella di lavoro.

## Titoli di stampa

**Titoli di stampa** ripete le righe in alto, e le colonne a sinistra, in ogni pagina successiva a quella in cui si trovano, così che una riga di intestazione compaia su ogni pagina. Digita le righe (ad esempio **1:3**) e le colonne (ad esempio **A:B**) nella scheda Foglio della finestra Imposta pagina.

## Adatta alla pagina

**Larghezza** e **Altezza** riducono le celle finché il foglio non è più largo, o più alto, di quel numero di pagine. **Automatica** lascia che quella direzione occupi tante pagine quante ne servono. **Scala** stampa a una percentuale della dimensione reale, da 10 a 400, e funziona quando Larghezza e Altezza sono entrambe Automatica. Se la riduzione per adattare il foglio rendesse le lettere molto piccole, la schermata di stampa lo segnala.

## Opzioni del foglio

**Mostra linee della griglia** e **Mostra intestazioni** modificano solo lo schermo. **Stampa linee della griglia** riporta sulla carta le linee tra le celle, e **Stampa intestazioni** riporta sulla carta i numeri di riga e le lettere di colonna.

**Foglio da destra a sinistra** fa leggere il foglio da destra. La colonna A passa sul bordo destro, e le colonne si contano verso sinistra. Anche i numeri di riga passano sul bordo destro. Usala per le lingue che si scrivono da destra a sinistra, come l'arabo e l'ebraico. Cambia solo l'aspetto del foglio sullo schermo, e la scelta viene salvata con il foglio, quindi ritorna quando apri la cartella di lavoro. Non è un passaggio che puoi annullare: fai clic di nuovo per disattivarla.

## Sfondo

**Sfondo** (nel gruppo **Imposta pagina**) mette un'immagine dietro le celle del foglio. Scegli un'immagine PNG, JPEG, GIF o BMP. L'immagine viene ripetuta come piastrelle per riempire il foglio e si sposta con le celle quando scorri. Una cella con un colore di riempimento nasconde l'immagine, quindi dai un riempimento alle celle che vuoi leggere facilmente. L'immagine compare solo sullo schermo: non viene stampata e non entra in un PDF.

**Elimina sfondo** rimuove l'immagine. Entrambi sono passaggi che puoi annullare. L'immagine viene salvata con il foglio e ritorna quando apri la cartella di lavoro. In una copia .ods viene salvata come immagine di sfondo della pagina, che altri programmi potrebbero stampare. Un file immagine più grande di 8 MB, o con troppi punti, viene rifiutato; viene rifiutata anche un'immagine che porterebbe tutte le immagini della cartella di lavoro (sfondi, intestazioni e piè di pagina) a superare insieme i 64 MB. Un'immagine con più di 2.400 punti su un lato viene comunque affiancata alla sua dimensione reale.

## Altre opzioni

La piccola freccia nell'angolo del gruppo **Imposta pagina** apre la finestra di dialogo Imposta pagina, che contiene tutte queste opzioni e altre ancora: [La finestra di dialogo Imposta pagina](page-setup).
