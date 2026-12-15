# Aggiungere e regolare le immagini
<!-- keywords: effetti immagine, ombreggiatura, riflesso, alone, bordi sfumati, smussatura, rotazione 3D, reimposta immagine e dimensioni, foto, immagine, inserisci immagine, ritaglia, clip art, pagina PDF, jpg, png, svg, ricolora, testo alternativo, didascalia, segnaposto, gestione grafica, immagini online, collega a file, immagine collegata, inserisci e collega, incorpora, immagine mancante, ricollega, cornice, immagine in linea, file immagine, sostituisci immagine -->

Un'immagine si trova all'interno di una cornice. Puoi ritagliare l'immagine e spostare o ridimensionare la cornice.

## Inserire un'immagine da un file

1. Fai clic su **Inserisci > Illustrazioni > Immagini**.
2. Nella finestra **Inserisci immagine** scegli un file. JeffPub apre file PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO e PDF.
3. Scegli **Inserisci**, **Collega al file** oppure **Inserisci e collega** nella casella **Inserisci come**, che si trova accanto all'elenco dei file e si raggiunge con il tasto Tab. Ogni volta che la finestra si apre è selezionata l'opzione **Inserisci**. Vedi "Collegare un'immagine al suo file" più avanti.
4. Fai clic su **Apri**.

L'immagine viene collocata al centro della pagina. Puoi anche trascinare un file immagine sulla pagina; in questo caso si usa sempre **Inserisci**.

JeffPub legge file immagine fino a 256 MB. Un file più grande viene rifiutato, così come un file vuoto o un elemento che non è un normale file su disco, come un dispositivo o una pipe. Il messaggio indica che JeffPub non può leggerlo come immagine.

Se scegli più immagini insieme, appaiono come miniature nell'area di lavoro, lo spazio grigio accanto alla pagina. Trascina sulla pagina quelle che ti servono.

Se un PDF ha più di una pagina, la finestra **Inserisci pagina PDF** mostra ciascuna pagina. Scegline una e fai clic su **OK**.

Un disegno (SVG) o una pagina PDF la cui visualizzazione richiederebbe a JeffPub più di qualche secondo, ad esempio uno con un numero molto elevato di ombreggiature sfumate o di livelli trasparenti, non viene disegnato. Al suo posto appare un riquadro grigio con le parole "Questa immagine è troppo complessa da disegnare.", che compare anche nella stampa e nei file esportati; JeffPub lo segnala una volta nella barra di stato. L'immagine non va persa: resta nella pubblicazione e il salvataggio la conserva esattamente com'era. I disegni che richiedono un po' di tempo ma vengono disegnati, una volta disegnati restano memorizzati, quindi rivederli è rapido. La Verifica struttura elenca ciascuno di essi ("Un'immagine è troppo complessa da disegnare e verrà stampata come riquadro grigio."). Prima di stampare o esportare, JeffPub chiede una sola volta quante immagini sono interessate, così puoi annullare o proseguire. In una cornice troppo piccola per le parole, appare solo il segno dell'immagine. Una foto JPEG che richiederebbe molto più tempo di una foto reale per essere aperta, perché è salvata in così tante passate (scansioni) o perché è per la maggior parte un file molto grande, viene trattata allo stesso modo: viene mantenuta così com'è, appare come lo stesso riquadro grigio e non viene aperta. Una foto reale è ben lontana da questo limite: una foto da 100 megapixel salvata in 10 passate in un file da 40 MB si apre, così come le foto da 24 e 50 megapixel simili. Il file più lento ammesso si apre in circa 3 secondi. Anche una foto in una pagina PDF viene valutata allo stesso modo: una pagina con una foto con così tante passate non viene disegnata e appare come riquadro grigio. Una foto a colori a piena gamma di più di circa 100 megapixel salvata in più passate richiederebbe più di 1 GB di memoria per essere aperta, quindi non viene aperta. La foto più complessa tra quelle provate ha usato 14 passate, e nessuna è stata rifiutata.

## Collegare un'immagine al suo file

**Inserisci** copia l'immagine nella pubblicazione. Quella copia segue la pubblicazione ovunque vada, ma una pubblicazione con molte foto grandi diventa anch'essa grande. Un collegamento conserva invece le foto nei loro file originali.

- **Inserisci** copia l'immagine nella pubblicazione. È la scelta abituale.
- **Collega al file** conserva soltanto la posizione del file e un'anteprima ridotta, di non più di 512 pixel sul lato più lungo. L'immagine nella pagina, e nella stampa, in un PDF o in un e-book, viene presa dal file a piena qualità. Se il file viene spostato o eliminato, la pagina mostra invece l'anteprima ridotta.
- **Inserisci e collega** fa entrambe le cose. La pubblicazione conserva l'immagine intera e il collegamento. Quando apri la pubblicazione e il file è cambiato, JeffPub lo legge di nuovo e sostituisce la sua copia.

JeffPub ricorda la posizione completa del file e anche la sua posizione rispetto alla pubblicazione, ad esempio "la cartella Foto accanto ad essa". Se sposti la pubblicazione insieme alle sue immagini, vale la seconda indicazione, così le immagini vengono ritrovate. Mantieni le cartelle come sono.

JeffPub apre da solo il file di un'immagine collegata solo se il file si trova nella cartella della pubblicazione o in una cartella al suo interno. Un'immagine collegata a un file situato altrove mostra la sua anteprima salvata, sfocata, ed è contrassegnata come **Non aggiornata**, finché non la selezioni e fai clic su **Aggiorna collegamento** in Gestione grafica. Così una pubblicazione che qualcuno ti invia non può accedere ai file del tuo computer. Per caricare le immagini automaticamente, conservale nella cartella della pubblicazione.

**Gestione grafica** indica se ciascuna immagine è **Incorporata**, **Collegata**, **Mancante**, **Modificata** o **Non aggiornata**, e ha pulsanti per aggiornare un collegamento, indirizzarlo a un altro file o trasformarlo in una copia. Vedi [Gestione grafica](graphics-manager).

Quando salvi una pubblicazione come file `.pub`, crei un file Pack and Go o la invii per posta elettronica, JeffPub inserisce per intero ciascuna immagine collegata nel file, così non dipende da file che restano altrove. Se in quel momento un file collegato manca, o l'immagine è **Non aggiornata**, viene inserita la sua piccola anteprima. Un file `.pub` che apri non contiene mai collegamenti: le sue immagini vengono importate come copie.

## Aggiungere un segnaposto immagine

Un segnaposto è una cornice vuota che riserva lo spazio per un'immagine. Fai clic su **Inserisci > Illustrazioni > Segnaposto immagine**, poi fai doppio clic sulla cornice e scegli un file. L'immagine riempie la cornice e i bordi che sporgono vengono nascosti. Un segnaposto vuoto non viene stampato.

## Trovare immagini gratuite online

Fai clic su **Inserisci > Illustrazioni > Immagini online**. Il riquadro **Immagini online** cerca in due raccolte gratuite di immagini con licenza aperta: Openverse, che comprende molte collezioni, e Wikimedia Commons, la raccolta di immagini di Wikipedia.

1. Scegli una raccolta, digita ciò che cerchi, ad esempio "fienile rosso", e premi Invio.
2. Fai clic su un'immagine per vedere chi l'ha realizzata e la sua licenza. Una licenza è l'insieme di regole per usare l'immagine. La maggior parte richiede di citare l'autore.
3. Fai clic su **Inserisci**. JeffPub mette l'immagine nella pagina e usa il suo titolo come testo alternativo. Con l'opzione **Aggiungi un credito sotto l'immagine** selezionata, sotto di essa compare una riga del tipo "Fienile rosso" di Pat Lee, CC BY 2.0.

Le parole della ricerca vengono inviate alla raccolta scelta. Verifica che la licenza di ogni immagine sia compatibile con l'uso che ne farai.

Una ricerca mostra fino a 24 immagini. JeffPub usa solo indirizzi web sicuri (https) di una raccolta e tralascia le immagini il cui indirizzo non lo è. Da Wikimedia Commons, un'immagine più larga di 1.920 pixel arriva come copia di quella larghezza, non come file originale caricato. Un download di oltre 50 MB, o che richiede troppo tempo, viene interrotto e il riquadro indica che l'immagine non è stata scaricata o caricata.

## Ritagliare un'immagine

Il ritaglio nasconde i bordi di un'immagine.

1. Fai clic sull'immagine, poi su **Formato immagine > Ritaglia > Ritaglia**.
2. Trascina una maniglia per nascondere una parte dell'immagine. Trascina l'immagine per farla scorrere dentro la cornice.
3. Fai di nuovo clic su **Ritaglia**, oppure premi **Esc**.

Sempre nel gruppo **Ritaglia**: **Proporzioni** ritaglia la cornice in una forma come un quadrato, 4 di larghezza per 3 di altezza, o 16 per 9, intorno al suo centro (l'immagine resta dov'è sulla pagina); **Adatta** mostra l'intera immagine nella sua cornice; **Riempi** riempie la cornice; **Ritaglia nella forma** la rifila a una forma come un ovale; **Rimuovi ritaglio** mostra di nuovo l'intera immagine.

## Modificare l'aspetto di un'immagine

Nella scheda **Formato immagine**, usa il gruppo **Regola**:

- **Rimuovi sfondo**: toglie lo sfondo di un'immagine, come il muro semplice dietro una persona o il bianco intorno a un logo. Fai clic sull'immagine, poi su **Rimuovi sfondo**. JeffPub individua i colori lungo i bordi dell'immagine e colora di rosa ciò che sembra sfondo. Se ne ha tolto troppo o troppo poco, fai clic su **Contrassegna aree da mantenere** o **Contrassegna aree da rimuovere** nella scheda **Rimozione sfondo** e trascina sull'immagine; dove due contrassegni si incontrano vince quello tracciato per ultimo. **Mantieni modifiche** (o Invio) termina e conserva il risultato, e **Scarta tutte le modifiche** (o Esc) ripristina tutto. L'intera sessione è un solo passo annullabile. L'immagine non viene mai tagliata: fai di nuovo clic su **Rimuovi sfondo** per continuare a contrassegnare, oppure su **Reimposta immagine** per riportare l'immagine intera. Una immagine molto grande mostra un riquadro con **Annulla** mentre JeffPub lavora. Disegni fatti di linee e forme (SVG) e immagini animate non possono perdere lo sfondo. Un file .jpub conserva la rimozione, così puoi modificarla di nuovo. **Reimposta immagine** annulla la rimozione fatta qui; **Cambia immagine** non è disponibile durante la marcatura. Passare a un'altra pagina, eliminare l'immagine o salvare termina Rimuovi sfondo e conserva ciò che hai contrassegnato. Un file .pub, un PDF, una pagina web o un e-book contengono solo l'immagine finita, e Verifica compatibilità lo indica per i file .pub. L'immagine finita viene salvata alla dimensione con cui è mostrata, quindi può risultare sfocata se un altro programma la ingrandisce; JeffPub la ricostruisce dall'originale ogni volta che salvi qui.
- **Correzioni**: scegli una coppia di luminosità e contrasto, da meno 40 a più 40 per cento, oppure **Aumenta nitidezza** o **Riduci nitidezza** (25% e 50% in ciascun senso). **Formato oggetto…**, in fondo al menu, ha dei cursori.
- **Ricolora** offre anche cinque scelte di **Temperatura colore**: i valori negativi sono più freddi e tendenti al blu, quelli positivi più caldi e tendenti al rosso.
- **Effetti artistici**: mostra un piccolo campione dell'immagine per ciascun effetto (**Sfocatura**, **Matita in scala di grigi**, **Bordi luminosi** e **Mosaico**). Scegline uno per applicarlo, oppure **Nessun effetto artistico** per toglierlo. Ogni scelta è un solo passo annullabile, e **Reimposta immagine** lo elimina. L'immagine in sé non viene mai modificata. In un file .pub viene salvata l'immagine finita, e **Verifica compatibilità** segnala che l'effetto non può essere modificato lì. Un effetto non elimina l'immagine originale dal file: **Sfocatura** e **Mosaico** non nascondono nulla a chi riceve il file, perché l'originale è ancora presente. Per eliminare l'originale, scegli **File**, poi **Informazioni**, poi **Ispeziona pubblicazione**, e fai clic su **Rimuovi originali** accanto a **Immagini originali conservate sotto gli effetti immagine**. L'immagine conserva allora solo l'aspetto finito, e **Reimposta immagine** non può più riportare l'originale. Nello stesso elenco c'è **Parti ritagliate delle immagini**: un'immagine ritagliata conserva ancora le parti che hai tagliato fuori dalla vista, e **Rimuovi parti ritagliate** riduce ciascuna immagine a ciò che si vede, così la pagina appare esattamente come prima (un'immagine con un effetto viene prima resa immagine finita, mentre un'immagine visualizzata più piccola di come è memorizzata viene lasciata com'è, e l'elenco lo indica). Mentre un effetto è ancora in elaborazione, un'immagine **Sfocatura** o **Mosaico** appare come una macchia piatta del suo colore medio, mai come l'immagine che nasconde, e la presentazione, la stampa e il salvataggio attendono che sia completata.
- **Ricolora**: rendi l'immagine Scala di grigi, Seppia, Sbiadito, Bianco e nero, oppure una tinta di colore di enfasi. **Imposta colore trasparente** rende trasparente il colore nell'angolo in alto a sinistra dell'immagine.
- **Trasparenza…**: rende sbiadita l'intera immagine.
- **Reimposta immagine**: elimina ogni modifica di questo elenco, oltre al bordo, alla forma e agli effetti dell'immagine. Anche il ritaglio viene eliminato, così la cornice mostra l'intera immagine. Fai clic sulla freccia accanto per **Reimposta immagine e dimensioni**, che riporta inoltre l'immagine alle dimensioni che ha nel suo file.
- **Comprimi immagini…**: riduce il file abbassando il dettaglio a 300, 220 o 96 ppi (pixel per pollice). Per impostazione predefinita modifica tutte le immagini ed elimina le aree ritagliate.
- **Converti in forme**: trasforma un'immagine SVG (un disegno fatto di linee e forme) in forme modificabili, tagliate dove il disegno le ritaglia. Testo e immagini al suo interno non vengono inclusi.

## Stili, bordi ed effetti dell'immagine

Usa il gruppo **Stili immagine** nella scheda **Formato immagine**:

- La **raccolta** mostra circa due dozzine di aspetti predefiniti: cornici, ombreggiature, riflessi, bordi sfumati, angoli arrotondati e ovali, una rotazione nello spazio, un alone e smussature. Una smussatura è un bordo inclinato che fa apparire l'immagine in rilievo. Ogni riquadro mostra i tuoi colori. Fai clic su uno per dare quell'aspetto all'immagine. Uno stile imposta insieme forma, bordo ed effetti e sostituisce quelli che l'immagine aveva. Ritaglio, dimensioni e colori restano invariati.
- **Bordo immagine** imposta colore, **Spessore** (quanto è spessa la linea) e **Tratteggi** (linea continua, puntinata o tratteggiata). **Nessun contorno** elimina il bordo.
- **Effetti immagine** apre **Ombreggiatura**, **Riflesso**, **Alone**, **Bordi sfumati**, **Smussatura** e **Rotazione 3D**. Ciascuno ha scelte predefinite. Scegline una per aggiungerla. Gli altri effetti restano. Scegli la prima voce, come **Nessuna ombreggiatura**, per toglierne uno. **Altre opzioni effetti…** apre **Formato oggetto**.

Ogni operazione è un passo annullabile.

## Didascalia, testo alternativo e scambio

- **Formato immagine > Stili immagine > Didascalia** aggiunge una casella di testo sotto l'immagine.
- Il testo alternativo è una breve descrizione per chi non può vedere l'immagine, ad esempio per chi usa un lettore di schermo. Fai clic destro sull'immagine, scegli **Formato oggetto…**, apri la scheda **Testo alternativo** e digita in **Testo alternativo**.
- **Formato immagine > Inserisci > Cambia immagine** mette un altro file nella stessa cornice. La cornice mantiene dimensioni, posizione e aspetto: bordo, forma, effetti e modifiche dei colori. Se la nuova immagine ha la stessa forma della precedente, anche il ritaglio resta. Se ha una forma diversa, riempie la cornice. Fai clic sulla freccia accanto a **Cambia immagine** e scegli **Da Appunti** per usare l'immagine copiata invece di un file; l'operazione è la stessa ed è disattivata quando gli Appunti non contengono un'immagine.
- Per scambiare due immagini, trascinane una sull'altra. Quando la descrizione comando mostra **Rilascia per scambiare le immagini**, rilascia il mouse: le immagini cambiano cornice, e la cornice che hai trascinato torna al suo posto. Oppure tieni premuto Maiusc, fai clic su entrambe e fai clic su **Scambia**. Tieni premuto Ctrl mentre trascini per copiare un'immagine. Una copia rilasciata su un'altra immagine resta dove l'hai messa, e nulla viene scambiato.

## Inserire un foglio di lavoro

Un foglio di lavoro è una piccola griglia di celle, con numeri, testo e formule, che si trova su una pagina. Per aggiungerlo, fai clic su **Inserisci > Tabelle > Foglio di lavoro**, poi punta la griglia per scegliere quante colonne e righe mostrare, e fai clic. Puoi anche usare i tasti freccia per scegliere e premere **Invio**. Il foglio di lavoro viene collocato al centro della pagina e si apre subito, così puoi iniziare a digitare. La griglia arriva al massimo a 10 colonne per 8 righe; una volta inserito il foglio di lavoro, puoi digitare oltre questo limite.

Le altre scelte del menu **Foglio di lavoro** sono **Foglio di lavoro vuoto**, che ne crea uno di 7 colonne per 10 righe, e **Da Appunti**, che inserisce un foglio di lavoro copiato da JeffWrite, JeffDeck o JeffCrunch. JeffPub conserva un foglio di lavoro nel proprio file. Un file .pub conserva soltanto la sua immagine. L'inserimento e la digitazione che segue sono due passi nell'elenco di annullamento: annulla una volta per eliminare la digitazione, e di nuovo per rimuovere il foglio di lavoro.

Per mantenere l'aspetto di un foglio di lavoro, copia un intervallo in JeffCrunch e usa **Da Appunti**: caratteri, colori, bordi, formati dei numeri, larghezze delle colonne, altezze delle righe e celle unite vengono copiati insieme. Le formule vengono incollate come valori. Un foglio di lavoro conserva ciò che digiti e i formati che gli applichi quando salvi il file. Un tipo di file che non può contenere un foglio di lavoro conserva solo la sua immagine, e **Verifica compatibilità** lo segnala.

## Modificare un foglio di lavoro nella pagina

Un foglio di lavoro incollato nella pagina come oggetto (da JeffDeck o JeffWrite) si apre esattamente nel punto in cui si trova. Fai doppio clic su di esso, oppure selezionalo e premi **Invio**, e le sue celle compaiono sopra la pagina, con la casella del nome e la barra della formula sopra di esse. Fai clic su una cella e digita. Per terminare, premi **Esc**, fai clic in un punto qualsiasi fuori dal foglio di lavoro, oppure scegli un comando della pagina (Salva, Stampa e gli altri comandi di file lo chiudono prima): la pagina conserva ciò che hai fatto, come un solo passo annullabile. Mentre il foglio di lavoro è aperto, la barra multifunzione mostra la scheda **Home** del foglio di lavoro, con i gruppi **Carattere**, **Allineamento**, **Numeri**, **Celle** e **Modifica**, al posto delle schede usuali; le schede usuali tornano come erano quando termini. Nel frattempo **Taglia**, **Copia** e **Incolla** della finestra sono disattivati, perché agiscono sulla pagina; premi **Esc** prima di usarli lì. Mentre digiti in una cella, **Esc** annulla quella voce e lascia aperto il foglio di lavoro; tutti gli altri modi di terminare confermano la voce. Se le modifiche non possono essere conservate (il file diventerebbe troppo grande), JeffPub lo dice e ti permette di continuare a modificare oppure di terminare senza di esse. Un foglio di lavoro ruotato, capovolto o ritagliato, uno su una pagina master e uno in un gruppo non possono essere modificati in questo modo, e JeffPub indica quale è il caso. JeffPub non ha ancora un comando Inserisci oggetto per i fogli di lavoro, e un file .pub conserva solo l'immagine del foglio di lavoro.

## Vedere tutte le immagini

Fai clic su **Visualizza > Mostra > Gestione grafica** per elencare ogni immagine nel riquadro **Gestione grafica**. Seleziona un'immagine, poi fai clic su **Vai a** per raggiungerla, su **Salva con nome…** per salvarne una copia, oppure su **Sostituisci…** per scegliere un altro file. Per le immagini collegate ha anche **Aggiorna collegamento**, **Cambia collegamento…** e **Incorpora immagine**. Vedi [Gestione grafica](graphics-manager).

## Argomenti correlati

- [Gestione grafica](graphics-manager)
- [Disegnare forme e linee](shapes)
- [Spostare, allineare, raggruppare e sovrapporre oggetti](arrange)
- [La scheda Formato immagine](tab-picture-format)
