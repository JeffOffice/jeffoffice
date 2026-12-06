# Aggiungere e regolare le immagini
<!-- keywords: effetti immagine, ombreggiatura, riflesso, alone, bordi sfumati, smussatura, rotazione 3D, reimposta immagine e dimensioni, foto, immagine, inserisci immagine, ritaglia, clip art, pagina PDF, jpg, png, svg, ricolora, testo alternativo, didascalia, segnaposto, gestione grafica, immagini online, collega a file, immagine collegata, inserisci e collega, incorpora, immagine mancante, ricollega -->

Un'immagine si trova all'interno di una cornice. Puoi ritagliare l'immagine e spostare o ridimensionare la cornice.

## Inserire un'immagine da un file

1. Fai clic su **Inserisci > Illustrazioni > Immagini**.
2. Nella finestra **Inserisci immagine**, scegli un file. JeffPub apre i file PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO e PDF.
3. Scegli **Inserisci**, **Collega al file** o **Inserisci e collega** nella casella **Inserisci come**, che si trova accanto all'elenco dei file e si raggiunge con il tasto Tab. **Inserisci** è selezionato ogni volta che la finestra si apre. Vedi "Collegare un'immagine al suo file", più avanti.
4. Fai clic su **Apri**.

L'immagine viene inserita al centro della pagina. Puoi anche trascinare un file immagine sulla pagina; in questo caso si usa sempre **Inserisci**.

JeffPub legge i file immagine fino a 256 MB. Un file più grande viene rifiutato, così come un file vuoto o qualsiasi elemento che non sia un file normale su disco, come un dispositivo o una pipe. Il messaggio indica che JeffPub non può leggerlo come immagine.

Se scegli più immagini contemporaneamente, si dispongono come miniature nell'area di lavoro, lo spazio grigio accanto alla pagina. Trascina sulla pagina quelle che ti servono.

Se un PDF ha più pagine, la finestra **Inserisci pagina PDF** mostra ciascuna pagina. Scegli una pagina e fai clic su **OK**.

Un disegno (SVG) o una pagina PDF che richiederebbe a JeffPub più di qualche secondo per essere disegnata, come una con un numero molto elevato di ombre sfumate o di livelli trasparenti, non viene disegnata. Al suo posto compare un riquadro grigio con la scritta "Questa immagine è troppo complessa da disegnare.", anche in stampa e nei file esportati, e JeffPub lo segnala una volta nella barra di stato. L'immagine non va persa: resta nella pubblicazione e il salvataggio la conserva esattamente com'era. I disegni che richiedono tempo ma vengono disegnati vengono conservati una volta disegnati, quindi mostrarli di nuovo è rapido. La Verifica struttura elenca ciascuno di essi ("Un'immagine è troppo complessa da disegnare e verrà stampata come riquadro grigio."), e prima di stampare o esportare JeffPub chiede una sola volta, indicando quanti sono, se annullare o continuare. In una cornice troppo piccola per il testo viene mostrato solo il simbolo dell'immagine. Una foto JPEG che richiederebbe molto più tempo per aprirsi di una vera foto, perché è salvata con tanti passaggi (scansioni) o perché è in gran parte un file molto grande, viene trattata allo stesso modo: viene conservata così com'è, appare come lo stesso riquadro grigio e non viene aperta. Una foto reale è ben lontana dal limite: una foto da 100 megapixel salvata in 10 passaggi in un file da 40 MB si apre, così come le foto da 24 e 50 megapixel simili. (Il file più lento ammesso si apre in circa 3 secondi.) Una foto in una pagina PDF viene valutata allo stesso modo: una pagina con una foto con tanti passaggi non viene disegnata e appare come riquadro grigio. Una foto a colori di oltre circa 100 megapixel salvata in più passaggi richiederebbe più di 1 GB di memoria per aprirsi, quindi non viene aperta. La foto più complessa tra quelle provate ha usato 14 passate, e nessuna è stata rifiutata.

## Collegare un'immagine al suo file

**Inserisci** mette una copia dell'immagine dentro la pubblicazione. Questa copia segue la pubblicazione ovunque vada, ma una pubblicazione con molte foto grandi diventa a sua volta grande. Un collegamento mantiene invece le foto nei loro file.

- **Inserisci** copia l'immagine nella pubblicazione. È la scelta abituale.
- **Collega al file** conserva solo la posizione del file e un'anteprima ridotta, di non più di 512 pixel sul lato più lungo. L'immagine sulla pagina, e in una stampa, in un PDF o in un e-book, viene letta dal file a piena qualità. Se il file viene spostato o eliminato, la pagina mostra invece l'anteprima ridotta.
- **Inserisci e collega** fa entrambe le cose. La pubblicazione conserva l'immagine intera e il collegamento. Quando apri la pubblicazione e il file è cambiato, JeffPub lo legge di nuovo e sostituisce la propria copia.

JeffPub ricorda la posizione completa del file e anche la posizione relativa alla pubblicazione, come "la cartella Foto accanto a essa". Se sposti la pubblicazione e le sue immagini insieme, vince la seconda informazione, così le immagini vengono ritrovate. Mantieni le cartelle come sono.

JeffPub apre da solo il file di un'immagine collegata solo se il file si trova nella cartella della pubblicazione o in una cartella al suo interno. Un'immagine collegata a un file situato altrove mostra la sua anteprima salvata, sfocata, e viene contrassegnata come **Non aggiornato**, finché non la selezioni e fai clic su **Aggiorna collegamento** in Gestione grafica. Questo impedisce che una pubblicazione che ti viene inviata acceda al tuo computer. Per far caricare le immagini automaticamente, tienile nella cartella della pubblicazione.

**Gestione grafica** indica se ogni immagine è **Incorporata**, **Collegata**, **Mancante**, **Modificata** o **Non aggiornato», e ha pulsanti per aggiornare un collegamento, puntarlo a un altro file o trasformarlo in una copia. Vedi [Gestione grafica](graphics-manager).

Quando salvi una pubblicazione come file `.pub`, crei un file Pack and Go o la invii per posta elettronica, JeffPub inserisce ogni immagine collegata nel file per intero, così non dipende da file che restano altrove. Se un file collegato manca in quel momento, o l'immagine è **Non aggiornato**, viene inserita la sua anteprima ridotta. Un file `.pub` che apri non ha mai collegamenti: le sue immagini vengono importate come copie.

## Aggiungere un segnaposto per immagine

Un segnaposto è una cornice vuota che riserva lo spazio per un'immagine. Fai clic su **Inserisci > Illustrazioni > Segnaposto immagine**, poi fai doppio clic sulla cornice e scegli un file. L'immagine riempie la cornice e i bordi che sporgono vengono nascosti. Un segnaposto vuoto non viene stampato.

## Trovare immagini gratuite online

Fai clic su **Inserisci > Illustrazioni > Immagini online**. Il riquadro **Immagini online** cerca in due librerie gratuite di immagini con licenza aperta: Openverse, che comprende molte raccolte, e Wikimedia Commons, la libreria delle immagini di Wikipedia.

1. Scegli una libreria, digita ciò che cerchi, ad esempio "fienile rosso", e premi Invio.
2. Fai clic su un'immagine per vedere chi l'ha realizzata e la sua licenza. La licenza è l'insieme delle regole per usare l'immagine. La maggior parte richiede di citare l'autore.
3. Fai clic su **Inserisci**. JeffPub mette l'immagine sulla pagina e usa il suo titolo come testo alternativo. Con **Aggiungi i crediti sotto l'immagine** selezionato, sotto di essa compare una riga come "Fienile rosso" di Pat Lee, CC BY 2.0.

Le parole della ricerca vengono inviate alla libreria che hai scelto. Controlla che la licenza di ciascuna immagine sia compatibile con l'uso che ne farai.

Una ricerca mostra fino a 24 immagini. JeffPub usa solo indirizzi web sicuri (https) da una libreria ed esclude un'immagine il cui indirizzo non lo è. Da Wikimedia Commons, un'immagine più larga di 1.920 pixel viene scaricata con quella larghezza, non nell'originale caricato. Un download superiore a 50 MB, o che richiede troppo tempo, viene interrotto e il riquadro indica che l'immagine non può essere scaricata o caricata.

## Ritagliare un'immagine

Il ritaglio nasconde i bordi di un'immagine.

1. Fai clic sull'immagine, poi su **Formato immagine > Ritaglia > Ritaglia**.
2. Trascina una maniglia per nascondere una parte dell'immagine. Trascina l'immagine per farla scorrere dentro la cornice.
3. Fai di nuovo clic su **Ritaglia**, oppure premi **Esc**.

Sempre nel gruppo **Ritaglia**: **Proporzioni** ritaglia la cornice a una forma come quadrato, 4 di larghezza per 3 di altezza, o 16 per 9, attorno al suo centro (l'immagine resta dov'è sulla pagina); **Adatta** mostra l'intera immagine nella sua cornice; **Riempi** riempie la cornice; **Ritaglia nella forma** la ritaglia a una forma come un ovale; **Rimuovi ritaglio** mostra di nuovo l'intera immagine.

## Modificare l'aspetto di un'immagine

Nella scheda **Formato immagine**, usa il gruppo **Regola**:

- **Rimuovi sfondo**: elimina lo sfondo di un'immagine, come il muro semplice dietro una persona o il bianco attorno a un logo. Fai clic sull'immagine, poi su **Rimuovi sfondo**. JeffPub individua i colori lungo i bordi dell'immagine e colora di rosa ciò che sembra essere sfondo. Se ne ha tolto troppo o troppo poco, fai clic su **Contrassegna aree da mantenere** o **Contrassegna aree da rimuovere** nella scheda **Rimozione sfondo** e trascina sull'immagine; dove due contrassegni si incontrano, vince quello tracciato per ultimo. **Mantieni modifiche** (o Invio) termina l'operazione e conserva il risultato, mentre **Scarta tutte le modifiche** (o Esc) riporta tutto com'era. L'intera sessione è un solo passaggio da annullare. L'immagine non viene mai tagliata: fai di nuovo clic su **Rimuovi sfondo** per continuare a contrassegnare, oppure su **Reimposta immagine** per riportare l'immagine intera. Un'immagine molto grande mostra una casella con **Annulla** mentre JeffPub lavora. Non si può rimuovere lo sfondo da disegni fatti di linee e forme (SVG) né da immagini animate. Un file .jpub conserva la rimozione, così puoi modificarla di nuovo. **Reimposta immagine** annulla la rimozione fatta qui; **Cambia immagine** non è disponibile mentre contrassegni. Passare a un'altra pagina, eliminare l'immagine o salvare termina Rimuovi sfondo e mantiene ciò che hai contrassegnato. Un file .pub, un PDF, una pagina Web o un e-book contengono solo l'immagine finita, e Verifica compatibilità lo segnala per il .pub. L'immagine finita viene salvata alla dimensione con cui è mostrata, quindi può apparire sfocata se un altro programma la ingrandisce; JeffPub la ricostruisce dall'originale ogni volta che salvi qui.
- **Correzioni**: scegli una coppia di luminosità e contrasto, da meno 40 a più 40 per cento, oppure **Aumenta nitidezza** o **Riduci nitidezza** (25% e 50% in ciascuna direzione). **Formato oggetto…**, in fondo al menu, ha dei cursori.
- **Ricolora** offre anche cinque valori di **Temperatura**: quelli negativi sono più freddi e tendenti al blu, quelli positivi più caldi e tendenti al rosso.
- **Effetti artistici**: mostra un piccolo campione dell'immagine con ciascun effetto (**Sfocatura**, **Matita in scala di grigi**, **Bordi luminosi** e **Mosaico**). Scegline uno per usarlo, oppure **Nessun effetto artistico** per toglierlo. Ogni scelta è un passaggio da annullare, e **Reimposta immagine** lo toglie. L'immagine in sé non viene mai modificata. In un file .pub viene salvata l'immagine finita, e **Verifica compatibilità** segnala che l'effetto non può essere modificato lì. Un effetto non elimina l'immagine originale dal file: **Sfocatura** e **Mosaico** non nascondono nulla a chi riceve il file, perché l'originale è ancora presente. Per eliminarlo, scegli **File**, poi **Informazioni**, poi **Ispeziona pubblicazione**, e fai clic su **Rimuovi originali** accanto a **Immagini originali conservate sotto gli effetti immagine**. L'immagine conserva allora solo l'aspetto finale, e **Reimposta immagine** non può più riportare l'originale. Nello stesso elenco c'è **Parti ritagliate delle immagini**: un'immagine ritagliata conserva ancora le parti che hai nascosto con il ritaglio, e **Rimuovi parti ritagliate** riduce ogni immagine a ciò che si vede, così la pagina appare esattamente come prima (un'immagine con un effetto viene prima trasformata nella sua versione finale, e un'immagine disegnata più piccola di come è memorizzata viene lasciata com'è, e l'elenco lo indica). Mentre un effetto è ancora in elaborazione, un'immagine **Sfocatura** o **Mosaico** appare come una macchia piatta del colore medio, mai come l'immagine che nasconde, e la presentazione, la stampa e il salvataggio attendono che l'elaborazione sia terminata.
- **Ricolora**: rendi l'immagine **Scala di grigi**, **Seppia**, **Sbiadito**, **Bianco e nero** o con una tinta di accento. **Imposta colore trasparente** rende trasparente il colore nell'angolo in alto a sinistra dell'immagine.
- **Trasparenza…**: rende sbiadita l'intera immagine.
- **Reimposta immagine**: annulla tutte le modifiche di questo elenco, oltre al bordo, alla forma e agli effetti dell'immagine. Va via anche il ritaglio, così la cornice mostra l'intera immagine. Fai clic sulla freccia accanto per **Reimposta immagine e dimensioni**, che riporta anche l'immagine alla dimensione che ha nel suo file.
- **Comprimi immagini…**: riduce il file abbassando il dettaglio a 300, 220 o 96 ppi (pixel per pollice). Per impostazione predefinita modifica ogni immagine ed elimina le aree ritagliate.
- **Converti in forme**: trasforma un'immagine SVG (un disegno fatto di linee e forme) in forme modificabili, ritagliate dove il disegno le taglia. Testo e immagini al suo interno vengono esclusi.

## Stili, bordi ed effetti dell'immagine

Usa il gruppo **Stili immagine** nella scheda **Formato immagine**:

- La **galleria** mostra circa due dozzine di aspetti predefiniti: cornici, ombre, riflessi, bordi sfumati, forme arrotondate e ovali, una rotazione nello spazio, un alone e smussature. Una smussatura è un bordo inclinato che fa apparire l'immagine in rilievo. Ogni riquadro mostra i tuoi colori. Fai clic su uno per dare all'immagine quell'aspetto. Uno stile imposta insieme forma, bordo ed effetti, e sostituisce quelli che l'immagine aveva. Il ritaglio, le dimensioni e i colori restano.
- **Bordo immagine** imposta il colore, lo **Spessore** (quanto è spessa la linea) e i **Tratteggi** (una linea continua, punteggiata o tratteggiata). **Nessun contorno** elimina il bordo.
- **Effetti immagine** apre **Ombreggiatura**, **Riflesso**, **Alone**, **Bordi sfumati**, **Smussatura** e **Rotazione 3D**. Ciascuno ha scelte predefinite. Sceglierne una la aggiunge, mentre gli altri effetti restano. Scegli la prima voce, come **Nessuna ombreggiatura**, per toglierne uno. **Altre opzioni effetti…** apre **Formato oggetto**.

Ogni operazione è un passaggio da annullare.

## Didascalia, testo alternativo e scambio

- **Formato immagine > Stili immagine > Didascalia** aggiunge una casella di testo sotto l'immagine.
- Il testo alternativo è una breve descrizione per chi non può vedere l'immagine, come chi usa un lettore di schermo. Fai clic con il pulsante destro sull'immagine, scegli **Formato oggetto…**, apri la scheda **Testo alternativo** e scrivi in **Testo alternativo**.
- **Formato immagine > Inserisci > Cambia immagine** mette un altro file nella stessa cornice. La cornice mantiene le sue dimensioni, la sua posizione e il suo aspetto: il bordo, la forma, gli effetti e le modifiche di colore. Se la nuova immagine ha la stessa forma di quella vecchia, anche il ritaglio resta. Se ha una forma diversa, riempie la cornice.
- Per scambiare due immagini, trascinane una sull'altra. Quando la descrizione comando indica **Rilascia per scambiare le immagini**, rilascia: le immagini cambiano cornice, e la cornice che hai trascinato torna al suo posto. Oppure tieni premuto Maiusc, fai clic su entrambe e fai clic su **Scambia**. Tieni premuto Ctrl mentre trascini per copiare un'immagine. Una copia rilasciata sopra un'altra immagine resta dove l'hai messa, e non avviene alcuno scambio.

## Inserire un foglio di calcolo

Un foglio di calcolo è una piccola griglia di celle, con numeri, testo e formule, che si trova su una pagina. Per aggiungerne uno, fai clic su **Inserisci > Tabelle > Foglio di calcolo**, poi punta la griglia per scegliere quante colonne e righe mostrare, e fai clic. Puoi anche usare i tasti freccia per scegliere e premere **Invio**. Il foglio di calcolo viene inserito al centro della pagina e si apre subito, così puoi iniziare a digitare. La griglia offre al massimo 10 colonne per 8 righe; una volta inserito il foglio puoi digitare oltre questo limite.

Le altre scelte del menu **Foglio di calcolo** sono **Foglio di calcolo vuoto**, che ne crea uno di 7 colonne per 10 righe, e **Da Appunti**, che inserisce un foglio di calcolo copiato da JeffWrite, JeffDeck o JeffCrunch. JeffPub conserva un foglio di calcolo nel proprio file. Un file .pub conserva solo la sua immagine. L'inserimento e la digitazione che segue sono due passaggi nell'elenco di annullamento: annulla una volta per eliminare la digitazione, e di nuovo per togliere il foglio di calcolo.

Per mantenere l'aspetto di un foglio di calcolo, copia un intervallo in JeffCrunch e usa **Da Appunti**: caratteri, colori, bordi, formati numero, larghezze di colonna, altezze di riga e celle unite vengono mantenuti. Le formule vengono incollate come valori. Un foglio di calcolo conserva ciò che digiti e i formati che gli applichi quando salvi il file. Un tipo di file che non può conservare un foglio di calcolo mantiene solo la sua immagine, e **Verifica compatibilità** lo segnala.

## Modificare un foglio di calcolo sulla pagina

Un foglio di calcolo incollato sulla pagina come oggetto (da JeffDeck o JeffWrite) si apre nel punto in cui si trova. Fai doppio clic su di esso, oppure selezionalo e premi **Invio**: le sue celle compaiono sopra la pagina, con la casella del nome e la barra della formula sopra di esse. Fai clic su una cella e digita. Per terminare, premi **Esc**, fai clic in un punto qualsiasi fuori dal foglio di calcolo, oppure scegli un comando della pagina (Salva, Stampa e gli altri comandi del file la chiudono prima): la pagina conserva ciò che hai fatto, come un solo passaggio da annullare. Mentre il foglio di calcolo è aperto, la barra multifunzione mostra la scheda **Home** del foglio, con i gruppi **Carattere**, **Allineamento**, **Numero**, **Celle** e **Modifica**, al posto delle schede abituali; le schede abituali tornano come erano quando termini. Nel frattempo **Taglia**, **Copia** e **Incolla** della finestra sono disattivati, perché operano sulla pagina; premi prima **Esc** per usarli lì. Mentre digiti in una cella, **Esc** annulla quella voce e lascia aperto il foglio di calcolo; ogni altro modo di terminare conserva la voce. Se le modifiche non possono essere conservate (il file diventerebbe troppo grande), JeffPub lo indica e ti permette di continuare a modificare o di terminare senza di esse. Un foglio di calcolo ruotato, capovolto o ritagliato, uno su una pagina master e uno in un gruppo non possono essere modificati in questo modo, e JeffPub indica quale. JeffPub non ha ancora un comando Inserisci oggetto per i fogli di calcolo, e un file .pub conserva solo l'immagine del foglio di calcolo.

## Vedere tutte le immagini

Fai clic su **Visualizza > Mostra > Gestione grafica** per elencare ogni immagine nel riquadro **Gestione grafica**. Seleziona un'immagine, poi fai clic su **Vai a** per raggiungerla, **Salva con nome…** per salvarne una copia, oppure **Sostituisci…** per scegliere un altro file. Per le immagini collegate ci sono anche **Aggiorna collegamento**, **Cambia collegamento…** e **Incorpora immagine**. Vedi [Gestione grafica](graphics-manager).

## Argomenti correlati

- [Gestione grafica](graphics-manager)
- [Disegnare forme e linee](shapes)
- [Spostare, allineare, raggruppare e sovrapporre oggetti](arrange)
- [La scheda Formato immagine](tab-picture-format)
