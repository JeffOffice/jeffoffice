# Aggiungere e regolare le immagini
<!-- keywords: effetti immagine, ombreggiatura, riflesso, alone, bordi sfumati, smussatura, rotazione 3D, reimposta immagine e dimensioni, foto, immagine, inserisci immagine, ritaglia, clip art, pagina PDF, jpg, png, svg, ricolora, testo alternativo, didascalia, segnaposto, gestione grafica, immagini online, collega a file, immagine collegata, inserisci e collega, incorpora, immagine mancante, ricollega -->

Un'immagine si trova dentro una cornice. Puoi ritagliare l'immagine e spostare o ridimensionare la cornice.

## Inserire un'immagine da un file

1. Fai clic su **Inserisci > Illustrazioni > Immagini**.
2. Nella finestra **Inserisci immagine** scegli un file. JeffPub apre file PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO e PDF.
3. Scegli **Inserisci**, **Collega al file** oppure **Inserisci e collega** nella casella **Inserisci come**, che si trova accanto all'elenco dei file e si raggiunge con il tasto Tab. Ogni volta che la finestra si apre è selezionato **Inserisci**. Vedi "Collegare un'immagine al suo file" più avanti.
4. Fai clic su **Apri**.

L'immagine viene inserita al centro della pagina. Puoi anche trascinare un file immagine sulla pagina: in questo caso si usa sempre **Inserisci**.

JeffPub legge file immagine fino a 256 MB. Un file più grande viene rifiutato, così come un file vuoto o qualsiasi elemento che non sia un file normale sul disco, come un dispositivo o una pipe. Il messaggio indica che JeffPub non può leggerlo come immagine.

Se scegli più immagini insieme, vengono disposte come miniature nell'area di lavoro, lo spazio grigio accanto alla pagina. Trascina sulla pagina quelle che ti servono.

Se un PDF ha più pagine, la finestra **Inserisci pagina PDF** mostra ogni pagina. Scegline una e fai clic su **OK**.

Un disegno (SVG) o una pagina PDF che richiederebbe a JeffPub più di qualche secondo per essere disegnata, come una con moltissime ombre sfumate o livelli trasparenti, non viene disegnata. Al suo posto compare un riquadro grigio con le parole "Questa immagine è troppo complessa da disegnare.", anche in stampa e nei file esportati, e JeffPub lo segnala una volta nella barra di stato. L'immagine non va persa: resta nella pubblicazione e il salvataggio la conserva esattamente com'era. I disegni che richiedono un po' di tempo ma vengono disegnati restano memorizzati una volta disegnati, quindi mostrarli di nuovo è rapido. La Verifica struttura elenca ciascuno di essi ("Un'immagine è troppo complessa da disegnare e verrà stampata come riquadro grigio."). Prima di stampare o esportare, JeffPub chiede una sola volta, indicando quanti sono, così puoi annullare o continuare. In una cornice troppo piccola per contenere la scritta, compare solo il contrassegno dell'immagine. Una foto JPEG che richiederebbe molto più tempo per l'apertura di una foto reale, perché è salvata in così tanti passaggi (scansioni) o perché è un file molto grande, viene trattata allo stesso modo: viene conservata così com'è, appare come lo stesso riquadro grigio e non viene aperta. Una foto reale è ben lontana da questo limite: una foto da 100 megapixel salvata in 10 passaggi in un file da 40 MB si apre, e così anche foto da 24 e da 50 megapixel simili. La foto più lenta ammessa si apre in circa 3 secondi. Anche una foto in una pagina PDF viene valutata allo stesso modo: una pagina con una foto con così tanti passaggi non viene disegnata e appare come riquadro grigio. Una foto a colori a piena tonalità di oltre circa 100 megapixel salvata in più passaggi richiederebbe più di 1 GB di memoria per essere aperta, quindi non viene aperta. Il numero massimo di passaggi usato dalle foto che abbiamo provato è stato 14, e nessuna è stata rifiutata.

## Collegare un'immagine al suo file

**Inserisci** copia l'immagine nella pubblicazione. È la scelta usuale. Quella copia segue la pubblicazione ovunque vada, ma una pubblicazione con molte foto grandi diventa a sua volta grande. Un collegamento mantiene invece le foto nei loro file.

- **Inserisci** copia l'immagine nella pubblicazione.
- **Collega al file** mantiene solo la posizione del file e un'anteprima piccola, al massimo di 512 pixel sul lato più lungo. L'immagine sulla pagina, e in una stampa, un PDF o un e-book, viene letta dal file a piena qualità. Se il file viene spostato o eliminato, la pagina mostra l'anteprima piccola.
- **Inserisci e collega** fa entrambe le cose. La pubblicazione conserva l'intera immagine e il collegamento. Quando apri la pubblicazione e il file è cambiato, JeffPub lo legge di nuovo e sostituisce la sua copia.

JeffPub ricorda la posizione completa del file e anche la sua posizione rispetto alla pubblicazione, come "la cartella Foto accanto ad essa". Se sposti la pubblicazione e le sue immagini insieme, vale la seconda posizione, così le immagini vengono ritrovate. Mantieni le cartelle come sono.

JeffPub apre da solo il file di un'immagine collegata solo se il file si trova nella cartella della pubblicazione o in una cartella al suo interno. Un'immagine collegata a un file in un'altra posizione mostra la sua anteprima salvata, sfocata, ed è contrassegnata come **Non aggiornato**, finché non la selezioni e fai clic su **Aggiorna collegamento** in Gestione grafica. Questo impedisce che una pubblicazione ricevuta da altri acceda al tuo computer. Per caricare le immagini automaticamente, tienile nella cartella della pubblicazione.

**Gestione grafica** indica se ciascuna immagine è **Incorporata**, **Collegata**, **Mancante**, **Modificata** o **Non aggiornato**, e ha pulsanti per aggiornare un collegamento, puntarlo a un altro file o trasformarlo in una copia. Vedi [Gestione grafica](graphics-manager).

Quando salvi una pubblicazione come file `.pub`, crei un file Pack and Go o la invii per posta elettronica, JeffPub inserisce ogni immagine collegata nel file per intero, così non dipende dai file che restano indietro. Se in quel momento un file collegato manca, oppure l'immagine è **Non aggiornato**, viene inserita la sua piccola anteprima. Un file `.pub` che apri non contiene mai collegamenti: le sue immagini vengono caricate come copie.

## Aggiungere un segnaposto per immagine

Un segnaposto è una cornice vuota che riserva lo spazio per un'immagine. Fai clic su **Inserisci > Illustrazioni > Segnaposto immagine**, poi fai doppio clic sulla cornice e scegli un file. L'immagine riempie la cornice e i bordi che sporgono vengono nascosti. Un segnaposto vuoto non viene stampato.

## Trovare immagini gratuite online

Fai clic su **Inserisci > Illustrazioni > Immagini online**. Il riquadro **Immagini online** cerca in due librerie gratuite di immagini con licenza aperta: Openverse, che comprende molte raccolte, e Wikimedia Commons, la libreria delle immagini di Wikipedia.

1. Scegli una libreria, digita ciò che cerchi, ad esempio "fienile rosso", e premi Invio.
2. Fai clic su un'immagine per vedere chi l'ha realizzata e la sua licenza. La licenza è l'insieme delle regole per usare l'immagine. La maggior parte richiede di citare l'autore.
3. Fai clic su **Inserisci**. JeffPub posiziona l'immagine sulla pagina e usa il suo titolo come testo alternativo. Con **Aggiungi i crediti sotto l'immagine** selezionato, sotto l'immagine compare una riga come "Fienile rosso" di Pat Lee, CC BY 2.0.

Le parole della ricerca vengono inviate alla libreria scelta. Verifica che la licenza di ogni immagine sia compatibile con l'uso che ne farai.

Una ricerca mostra fino a 24 immagini. JeffPub usa solo indirizzi web sicuri (https) di una libreria e lascia fuori un'immagine il cui indirizzo non lo è. Da Wikimedia Commons, un'immagine più larga di 1.920 pixel viene scaricata con quella larghezza, non nell'originale caricato. Un download di oltre 50 MB, oppure uno che richiede troppo tempo, viene interrotto, e il riquadro segnala che l'immagine non è stata scaricata o caricata.

## Ritagliare un'immagine

Ritagliare nasconde i bordi di un'immagine.

1. Fai clic sull'immagine, poi fai clic su **Formato immagine > Ritaglia > Ritaglia**.
2. Trascina un quadratino per nascondere una parte dell'immagine. Trascina l'immagine per spostarla dentro la cornice.
3. Fai di nuovo clic su **Ritaglia**, oppure premi **Esc**.

Sempre nel gruppo **Ritaglia**: **Proporzioni** riduce la cornice a una forma come un quadrato, 4 per 3 o 16 per 9, intorno al suo centro (l'immagine resta dov'è sulla pagina); **Adatta** mostra l'intera immagine nella sua cornice; **Riempi** riempie la cornice; **Ritaglia nella forma** la rifila in una forma come un ovale; **Cancella ritaglio** mostra di nuovo l'intera immagine.

## Modificare l'aspetto di un'immagine

Nella scheda **Formato immagine**, usa il gruppo **Regola**:

- **Rimuovi sfondo**: toglie lo sfondo di un'immagine, come il muro semplice dietro una persona o il bianco intorno a un logo. Fai clic sull'immagine, poi fai clic su **Rimuovi sfondo**. JeffPub individua i colori lungo i bordi dell'immagine e colora di rosa ciò che sembra sfondo. Se ne ha tolto troppo o troppo poco, fai clic su **Contrassegna aree da mantenere** o **Contrassegna aree da rimuovere** nella scheda **Rimozione sfondo** e trascina sull'immagine; dove due contrassegni si incontrano, vince quello tracciato per ultimo. **Mantieni modifiche** (oppure Invio) termina l'operazione e conserva il risultato, mentre **Scarta tutte le modifiche** (oppure Esc) riporta tutto com'era. L'intera sessione è un solo passaggio da annullare. L'immagine non viene mai tagliata: fai di nuovo clic su **Rimuovi sfondo** per continuare a contrassegnare, oppure su **Reimposta immagine** per riportare l'intera immagine. Un'immagine molto grande mostra una casella con **Annulla** mentre JeffPub lavora. I disegni fatti di linee e forme (SVG) e le immagini animate non possono perdere lo sfondo. Un file `.jpub` conserva la rimozione, così puoi modificarla di nuovo. **Reimposta immagine** annulla la rimozione fatta qui; **Cambia immagine** non è disponibile mentre contrassegni. Passare a un'altra pagina, eliminare l'immagine o salvare termina **Rimuovi sfondo** e conserva ciò che hai contrassegnato. Un file `.pub`, un PDF, una pagina web o un e-book contengono solo l'immagine finita, e Verifica compatibilità lo segnala per i file `.pub`. L'immagine finita viene salvata alla dimensione con cui è mostrata, quindi può apparire sfocata se un altro programma la ingrandisce; JeffPub la ricostruisce dall'originale ogni volta che salvi qui.
- **Correzioni**: scegli una coppia di luminosità e contrasto, da meno 40 a più 40 per cento, oppure **Aumenta nitidezza** o **Sfoca** (25% e 50% in ciascuna direzione). **Formato oggetto…**, in fondo al menu, offre i cursori.
- **Ricolora** offre anche cinque valori di **Temperatura colore**: i valori negativi rendono l'immagine più fredda e blu, quelli positivi più calda e rossa.
- **Effetti artistici**: mostra un piccolo esempio della tua immagine per ciascun effetto (**Sfocatura**, **Matita in scala di grigi**, **Bordi luminosi** e **Mosaico**). Scegline uno per usarlo, oppure **Nessun effetto artistico** per toglierlo. Ogni scelta è un passaggio da annullare e **Reimposta immagine** lo toglie. L'immagine in sé non viene mai modificata. In un file `.pub` viene salvata l'immagine finita, e **Verifica compatibilità** indica che lì l'effetto non può essere modificato. Un effetto non toglie l'immagine originale dal file: **Sfocatura** e **Mosaico** non nascondono nulla a chi riceve il file, perché l'originale è ancora presente. Per toglierlo, scegli **File**, poi **Informazioni**, poi **Ispeziona pubblicazione**, e fai clic su **Rimuovi originali** accanto a **Immagini originali conservate sotto gli effetti immagine**. L'immagine conserva allora solo l'aspetto finale, e **Reimposta immagine** non può più riportare l'originale. Nello stesso elenco c'è **Parti ritagliate delle immagini**: un'immagine ritagliata conserva ancora le parti tagliate fuori vista, e **Rimuovi parti ritagliate** riduce ogni immagine a ciò che si vede, così la pagina appare esattamente come prima (un'immagine con un effetto viene prima trasformata nella sua immagine finita, e un'immagine disegnata più piccola di quanto è memorizzata viene lasciata com'è; l'elenco lo segnala). Mentre un effetto è ancora in elaborazione, un'immagine con **Sfocatura** o **Mosaico** appare come una macchia piatta del colore medio, mai come l'immagine che nasconde, e la presentazione, la stampa e il salvataggio attendono che sia terminata.
- **Ricolora**: rendi l'immagine in **Scala di grigi**, **Seppia**, **Sbiadito**, **Bianco e nero** oppure in una tinta di colore di enfasi. **Imposta colore trasparente** rende trasparente il colore nell'angolo superiore sinistro dell'immagine.
- **Trasparenza…**: rende sbiadita l'intera immagine.
- **Reimposta immagine**: annulla tutte le modifiche di questo elenco, insieme al bordo, alla forma e agli effetti dell'immagine. Anche il ritaglio viene annullato, quindi la cornice mostra l'intera immagine. Fai clic sulla freccia accanto per **Reimposta immagine e dimensioni**, che riporta inoltre l'immagine alla dimensione che ha nel suo file.
- **Comprimi immagini…**: riduce il file abbassando il dettaglio a 300, 220 o 96 ppi (pixel per pollice). Per impostazione predefinita modifica tutte le immagini ed elimina le aree ritagliate.
- **Converti in forme**: trasforma un'immagine SVG (un disegno fatto di linee e forme) in forme modificabili, ritagliate dove il disegno le taglia. Testo e immagini al suo interno non vengono inclusi.

## Stili, bordi ed effetti dell'immagine

Usa il gruppo **Stili immagine** nella scheda **Formato immagine**:

- La **raccolta** mostra circa due dozzine di aspetti già pronti: cornici, ombre, riflessi, bordi sfumati, forme arrotondate e ovali, una rotazione nello spazio, un alone e smussature. Una smussatura è un bordo inclinato che fa apparire l'immagine in rilievo. Ogni riquadro mostra i tuoi colori. Fai clic su uno per dare all'immagine quell'aspetto. Uno stile imposta insieme forma, bordo ed effetti e sostituisce quelli che l'immagine aveva già. Il ritaglio, la dimensione e i colori restano invariati.
- **Bordo immagine** imposta il colore, lo **Spessore** (quanto è spessa la linea) e i **Tratteggi** (una linea continua, punteggiata o tratteggiata). **Nessun contorno** toglie il bordo.
- **Effetti immagine** apre **Ombreggiatura**, **Riflesso**, **Alone**, **Bordi sfumati**, **Smussatura** e **Rotazione 3D**. Ciascuno ha scelte già pronte. Sceglierne una la aggiunge, mentre gli altri effetti restano. Scegli la prima voce, come **Nessuna ombreggiatura**, per toglierne uno. **Altre opzioni effetti…** apre **Formato oggetto**.

Ogni operazione è un passaggio da annullare.

## Didascalia, testo alternativo e scambio

- **Formato immagine > Stili immagine > Didascalia** aggiunge una casella di testo sotto l'immagine.
- Il testo alternativo è una breve descrizione per chi non può vedere l'immagine, come chi usa uno screen reader. Fai clic destro sull'immagine, scegli **Formato oggetto…**, apri la scheda **Testo alternativo** e scrivi in **Testo alternativo**.
- **Formato immagine > Inserisci > Cambia immagine** mette un altro file nella stessa cornice. La cornice mantiene la sua dimensione, la sua posizione e il suo aspetto: il bordo, la forma, gli effetti e le modifiche di colore. Se la nuova immagine ha la stessa forma della precedente, anche il ritaglio resta. Se ha una forma diversa, riempie la cornice.
- Per scambiare due immagini, trascina l'una sull'altra. Quando il suggerimento indica **Rilascia per scambiare le immagini**, lascia andare: le immagini cambiano cornice e la cornice che hai trascinato torna al suo posto. Oppure tieni premuto Maiusc, fai clic su entrambe e fai clic su **Scambia**. Tieni premuto Ctrl mentre trascini per copiare un'immagine. Una copia rilasciata sopra un'altra immagine resta dove l'hai messa e non avviene nessuno scambio.

## Vedere tutte le immagini

Fai clic su **Visualizza > Mostra > Gestione grafica** per elencare tutte le immagini nel riquadro **Gestione grafica**. Seleziona un'immagine, poi fai clic su **Vai a** per raggiungerla, su **Salva con nome…** per salvare una copia, oppure su **Sostituisci…** per scegliere un altro file. Per le immagini collegate ci sono anche **Aggiorna collegamento**, **Cambia collegamento…** e **Incorpora immagine**. Vedi [Gestione grafica](graphics-manager).

## Vedi anche

- [Gestione grafica](graphics-manager)
- [Disegnare forme e linee](shapes)
- [Spostare, allineare, raggruppare e disporre gli oggetti](arrange)
- [La scheda Formato immagine](tab-picture-format)
