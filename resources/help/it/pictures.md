# Aggiungere e regolare le immagini
<!-- keywords: effetti immagine, ombreggiatura, riflesso, alone, bordi sfumati, smussatura, rotazione 3D, reimposta immagine e dimensioni, foto, immagine, inserisci immagine, ritaglia, clip art, pagina PDF, jpg, png, svg, ricolora, testo alternativo, didascalia, segnaposto, gestione grafica, immagini online, collega a file, immagine collegata, inserisci e collega, incorpora, immagine mancante, ricollega -->

Un'immagine si trova dentro una cornice. Puoi ritagliare l'immagine, oppure spostare e ridimensionare la cornice.

## Inserire un'immagine da un file

1. Fai clic su **Inserisci > Illustrazioni > Immagini**.
2. Nella finestra **Inserisci immagine** scegli un file. JeffPub apre file PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO e PDF.
3. Scegli **Inserisci**, **Collega al file** oppure **Inserisci e collega** nella casella **Inserisci come**, che si trova accanto all'elenco dei file e si raggiunge con il tasto Tab. Ogni volta che la finestra si apre è selezionato **Inserisci**. Vedi "Collegare un'immagine al suo file" più avanti.
4. Fai clic su **Apri**.

L'immagine viene inserita al centro della pagina. Puoi anche trascinare un file immagine nella pagina: in questo caso si usa sempre **Inserisci**.

JeffPub legge file immagine fino a 256 MB. Un file più grande viene rifiutato, così come un file vuoto o qualsiasi elemento che non sia un file normale su disco, come un dispositivo o una pipe. Il messaggio dice che JeffPub non può leggerlo come immagine.

Se scegli più immagini insieme, appaiono come miniature nell'area di lavoro, lo spazio grigio accanto alla pagina. Trascina sulla pagina quelle che ti servono.

Se un PDF ha più pagine, la finestra **Inserisci pagina PDF** mostra ciascuna pagina. Scegline una e fai clic su **OK**.

Un disegno (SVG) o una pagina PDF che richiederebbe a JeffPub più di qualche secondo per essere disegnata, come una con un numero molto grande di ombre morbide o di livelli trasparenti, non viene disegnata. Al suo posto appare un riquadro grigio con le parole "Questa immagine è troppo complessa da disegnare.", anche in stampa e nei file esportati, e JeffPub lo segnala una sola volta nella barra di stato. L'immagine non va persa: resta nella pubblicazione e il salvataggio la conserva esattamente com'era. I disegni che richiedono un po' di tempo ma vengono disegnati restano memorizzati una volta disegnati, quindi mostrarli di nuovo è rapido. La Verifica struttura elenca ciascuno di essi ("Un'immagine è troppo complessa da disegnare e verrà stampata come riquadro grigio."), e prima di stampare o esportare JeffPub chiede una sola volta, indicando quanti sono, così puoi annullare o continuare. In una cornice troppo piccola per le parole, appare solo il segno dell'immagine. Una foto JPEG che richiederebbe molto più tempo per essere aperta di una foto reale, perché è salvata in così tante passate (scansioni) o perché è un file molto grande, viene trattata allo stesso modo: viene conservata così com'è, appare come lo stesso riquadro grigio e non viene aperta. Una foto reale è ben lontana dal limite: una foto da 100 megapixel salvata in 10 passate in un file da 40 MB si apre, così come le foto da 24 e 50 megapixel simili. Il file più lento ammesso si apre in circa 3 secondi. Una foto in una pagina PDF viene valutata allo stesso modo: una pagina con una foto con così tante passate non viene disegnata e appare come riquadro grigio. Una foto a colori di oltre circa 100 megapixel salvata in più passate richiederebbe più di 1 GB di memoria per essere aperta, quindi non viene aperta. La foto più impegnativa tra quelle provate ha usato 14 passate, e nessuna è stata rifiutata.

## Collegare un'immagine al suo file

**Inserisci** mette una copia dell'immagine dentro la pubblicazione. Quella copia segue la pubblicazione ovunque vada, ma una pubblicazione con molte foto grandi diventa anch'essa grande. Un collegamento mantiene invece le foto nei loro file.

- **Inserisci** copia l'immagine nella pubblicazione. È la scelta usuale.
- **Collega al file** conserva solo la posizione del file e una piccola anteprima, di non più di 512 pixel sul lato più lungo. L'immagine sulla pagina, e in una stampa, in un PDF o in un e-book, viene presa dal file a piena qualità. Se il file viene spostato o eliminato, la pagina mostra invece la piccola anteprima.
- **Inserisci e collega** fa entrambe le cose. La pubblicazione conserva l'immagine intera e il collegamento. Quando apri la pubblicazione e il file è cambiato, JeffPub lo legge di nuovo e sostituisce la sua copia.

JeffPub ricorda la posizione completa del file e anche la sua posizione rispetto alla pubblicazione, ad esempio "la cartella Foto accanto a essa". Se sposti la pubblicazione e le sue immagini insieme, vale la seconda indicazione, così le immagini vengono ritrovate. Mantieni le cartelle come sono.

JeffPub apre da solo il file di un'immagine collegata solo se il file si trova nella cartella della pubblicazione o in una cartella al suo interno. Un'immagine collegata a un file situato altrove mostra la sua anteprima salvata, sfocata, ed è contrassegnata come **Non aggiornata**, finché non la selezioni e fai clic su **Aggiorna collegamento** in Gestione grafica. Così una pubblicazione che ti viene inviata non può accedere al tuo computer. Per caricare le immagini automaticamente, tienile nella cartella della pubblicazione.

**Gestione grafica** indica se ogni immagine è **Incorporata**, **Collegata**, **Mancante**, **Modificata** oppure **Non aggiornata», e ha pulsanti per aggiornare un collegamento, puntarlo a un altro file o trasformarlo in una copia. Vedi [Gestione grafica](graphics-manager).

Quando salvi una pubblicazione come file `.pub`, crei un file Pack and Go o la invii per e-mail, JeffPub inserisce ogni immagine collegata nel file per intero, così non dipende dai file che restano indietro. Se in quel momento un file collegato manca, o l'immagine è **Non aggiornata**, al suo posto viene inserita la piccola anteprima. Un file `.pub` che apri non contiene mai collegamenti: le sue immagini vengono importate come copie.

## Aggiungere un segnaposto per immagine

Un segnaposto è una cornice vuota che riserva lo spazio per un'immagine. Fai clic su **Inserisci > Illustrazioni > Segnaposto immagine**, poi fai doppio clic sulla cornice e scegli un file. L'immagine riempie la cornice e i bordi che sporgono vengono nascosti. Un segnaposto vuoto non viene stampato.

## Trovare immagini gratuite online

Fai clic su **Inserisci > Illustrazioni > Immagini online**. Il riquadro **Immagini online** cerca in due librerie gratuite di immagini con licenza aperta: Openverse, che comprende molte raccolte, e Wikimedia Commons, la libreria delle immagini di Wikipedia.

1. Scegli una libreria, digita ciò che cerchi, ad esempio "fienile rosso", e premi Invio.
2. Fai clic su un'immagine per vedere chi l'ha realizzata e la sua licenza. Una licenza è l'insieme delle regole per usare l'immagine. La maggior parte richiede di citare l'autore.
3. Fai clic su **Inserisci**. JeffPub posiziona l'immagine sulla pagina e usa il suo titolo come testo alternativo. Con **Aggiungi i crediti sotto l'immagine** selezionato, sotto di essa compare una riga come "Fienile rosso" di Pat Lee, CC BY 2.0.

Le parole che cerchi vengono inviate alla libreria che hai scelto. Verifica che la licenza di ogni immagine sia adatta all'uso che ne farai.

Una ricerca mostra fino a 24 immagini. JeffPub usa solo indirizzi web sicuri (https) provenienti da una libreria ed esclude le immagini il cui indirizzo non lo è. Da Wikimedia Commons, un'immagine più larga di 1.920 pixel viene scaricata in una copia di quella larghezza, non nell'originale caricato. Un download superiore a 50 MB, oppure che richiede troppo tempo, viene interrotto e il riquadro indica che non è stato possibile scaricare o caricare l'immagine.

## Ritagliare un'immagine

Ritagliare significa nascondere i bordi di un'immagine.

1. Fai clic sull'immagine, poi su **Formato immagine > Ritaglia > Ritaglia**.
2. Trascina una maniglia per nascondere parte dell'immagine. Trascina l'immagine per farla scorrere dentro la cornice.
3. Fai di nuovo clic su **Ritaglia** oppure premi **Esc**.

Sempre nel gruppo **Ritaglia**: **Proporzioni** riduce la cornice a una forma come un quadrato, 4 per 3 o 16 per 9, attorno al suo centro (l'immagine resta dove si trova nella pagina); **Adatta** mostra l'intera immagine nella sua cornice; **Riempi** riempie la cornice; **Ritaglia nella forma** la ritaglia secondo una forma come un ovale; **Rimuovi ritaglio** mostra di nuovo l'intera immagine.

## Cambiare l'aspetto di un'immagine

Nella scheda **Formato immagine**, usa il gruppo **Regola**:

- **Rimozione sfondo**: elimina lo sfondo di un'immagine, come il muro semplice dietro una persona o il bianco attorno a un logo. Fai clic sull'immagine, poi su **Rimozione sfondo**. JeffPub individua i colori lungo i bordi dell'immagine e colora in rosa ciò che sembra sfondo. Se ne ha tolto troppo o troppo poco, fai clic su **Contrassegna aree da mantenere** o **Contrassegna aree da rimuovere** nella scheda **Rimozione sfondo** e trascina sopra l'immagine; dove due contrassegni si incontrano, vince quello tracciato per ultimo. **Mantieni modifiche** (oppure Invio) termina l'operazione e conserva il risultato, e **Scarta tutte le modifiche** (oppure Esc) riporta tutto com'era. L'intera sessione è un solo passo da annullare. L'immagine non viene mai tagliata: fai di nuovo clic su **Rimozione sfondo** per continuare a contrassegnare, oppure su **Reimposta immagine** per riportare l'immagine intera. Un'immagine molto grande mostra un riquadro con **Annulla** mentre JeffPub lavora. I disegni fatti di linee e forme (SVG) e le immagini animate non possono perdere lo sfondo. Un file .jpub conserva la rimozione, così puoi modificarla di nuovo. **Reimposta immagine** annulla la rimozione fatta qui; **Cambia immagine** non è disponibile durante il contrassegno. Passare a un'altra pagina, eliminare l'immagine o salvare termina la Rimozione sfondo e mantiene ciò che hai contrassegnato. Un file .pub, un PDF, una pagina web o un e-book contengono solo l'immagine finita, e Verifica compatibilità lo segnala per i file .pub. L'immagine finita viene salvata alla dimensione con cui è mostrata, quindi può apparire sfocata se un altro programma la ingrandisce; JeffPub la ricostruisce dall'originale ogni volta che salvi qui.
- **Correzioni**: scegli una coppia di luminosità e contrasto, da meno 40 a più 40 per cento, oppure **Aumenta nitidezza** o **Sfoca** (25% e 50% in ciascun senso). **Formato oggetto…**, in fondo al menu, contiene i cursori.
- **Ricolora** offre anche cinque valori di **Temperatura**: i valori negativi danno un tono più freddo e blu, quelli positivi un tono più caldo e rosso.
- **Effetti artistici**: mostra una piccola anteprima della tua immagine per ciascun effetto (**Sfocatura**, **Matita in scala di grigi**, **Bordi luminosi** e **Mosaico**). Scegline uno per usarlo, oppure **Nessun effetto artistico** per toglierlo. Ogni scelta è un passo da annullare e **Reimposta immagine** lo elimina. L'immagine originale non viene modificata. In un file .pub viene salvata l'immagine finita, e Verifica compatibilità segnala che l'effetto non può essere modificato lì. Un effetto non elimina l'immagine originale dal file: **Sfocatura** e **Mosaico** non nascondono nulla a chi riceve il file, perché l'originale è ancora al suo interno. Per eliminare l'originale, scegli **File**, poi **Informazioni**, poi **Ispeziona pubblicazione**, e fai clic su **Rimuovi originali** accanto a **Immagini originali conservate sotto gli effetti immagine**. L'immagine conserva così solo l'aspetto finale, e **Reimposta immagine** non può più riportare l'originale. Nello stesso elenco c'è **Parti ritagliate delle immagini**: un'immagine ritagliata conserva ancora le parti che hai nascosto. **Rimuovi parti ritagliate** riduce ciascuna immagine a ciò che si vede, così la pagina appare esattamente come prima (un'immagine con un effetto viene prima trasformata nella sua versione finale, e un'immagine disegnata più piccola di come è memorizzata viene lasciata invariata, e l'elenco lo indica). Mentre un effetto è ancora in elaborazione, un'immagine con **Sfocatura** o **Mosaico** appare come una macchia piatta del suo colore medio, mai come l'immagine che nasconde, e la presentazione, la stampa e il salvataggio attendono che sia completata.
- **Ricolora**: rendi l'immagine in **Scala di grigi**, **Seppia**, **Sbiadito**, **Bianco e nero** oppure con una tinta di accento. **Imposta colore trasparente** rende trasparente il colore nell'angolo in alto a sinistra dell'immagine.
- **Trasparenza…**: rende sbiadita l'intera immagine.
- **Reimposta immagine**: annulla tutte le modifiche di questo elenco, oltre al bordo, alla forma e agli effetti dell'immagine. Va via anche il ritaglio, così la cornice mostra l'intera immagine. Fai clic sulla freccia accanto per **Reimposta immagine e dimensioni**, che riporta l'immagine anche alle dimensioni che ha nel suo file.
- **Comprimi immagini…**: riduce il file abbassando il dettaglio a 300, 220 o 96 ppi (pixel per pollice). Per impostazione predefinita modifica tutte le immagini ed elimina le aree ritagliate.
- **Converti in forme**: trasforma un'immagine SVG (un disegno fatto di linee e forme) in forme modificabili, tagliate dove il disegno le ritaglia. Il testo e le immagini al suo interno non vengono inclusi.

## Stili, bordi ed effetti dell'immagine

Usa il gruppo **Stili immagine** nella scheda **Formato immagine**:

- La **raccolta** mostra circa due dozzine di aspetti predefiniti: cornici, ombre, riflessi, bordi sfumati, forme arrotondate e ovali, una rotazione nello spazio, un alone e smussature. Una smussatura è un bordo inclinato che fa apparire l'immagine in rilievo. Ogni riquadro mostra i tuoi colori. Fai clic su uno per dare all'immagine quell'aspetto. Uno stile imposta insieme forma, bordo ed effetti, e sostituisce quelli che l'immagine aveva. Il ritaglio, le dimensioni e i colori restano.
- **Bordo immagine** imposta il colore, lo **Spessore** (quanto è spessa la linea) e i **Tratteggi** (linea continua, punteggiata o tratteggiata). **Nessun contorno** elimina il bordo.
- **Effetti immagine** apre **Ombreggiatura**, **Riflesso**, **Alone**, **Bordi sfumati**, **Smussatura** e **Rotazione 3D**. Ciascuno ha scelte predefinite. Scegline una per aggiungerla. Gli altri effetti restano. Scegli la prima voce, come **Nessuna ombreggiatura**, per eliminarne uno. **Altre opzioni effetti…** apre **Formato oggetto**.

Ciascuna operazione è un passo da annullare.

## Didascalia, testo alternativo e scambio

- **Formato immagine > Stili immagine > Didascalia** aggiunge una casella di testo sotto l'immagine.
- Il testo alternativo è una breve descrizione per chi non può vedere l'immagine, ad esempio per chi usa un lettore di schermo. Fai clic con il pulsante destro sull'immagine, scegli **Formato oggetto…**, apri la scheda **Testo alternativo** e digita in **Testo alternativo**.
- **Formato immagine > Inserisci > Cambia immagine** inserisce un altro file nella stessa cornice. La cornice mantiene le sue dimensioni, la sua posizione e il suo aspetto: il bordo, la forma, gli effetti e le modifiche al colore. Se la nuova immagine ha la stessa forma della vecchia, anche il ritaglio resta. Se ha una forma diversa, riempie la cornice.
- Per scambiare due immagini, trascinane una sull'altra. Quando il suggerimento dice **Rilascia per scambiare le immagini**, lascia andare: le immagini cambiano cornice, e la cornice che hai trascinato torna al suo posto. In alternativa, tieni premuto Maiusc, fai clic su entrambe e fai clic su **Scambia**. Tieni premuto Ctrl mentre trascini per copiare un'immagine. Una copia rilasciata sopra un'altra immagine resta dove l'hai messa, e non avviene alcuno scambio.

## Modificare un foglio di lavoro nella pagina

Un foglio di lavoro incollato sulla pagina come oggetto (da JeffDeck o JeffWrite) si apre nella sua posizione. Fai doppio clic su di esso, oppure selezionalo e premi **Invio**: le sue celle compaiono sopra la pagina, con la casella del nome e la barra della formula sopra di esse. Fai clic su una cella e digita. Per terminare, premi **Esc**, fai clic in un punto qualsiasi fuori dal foglio di lavoro, oppure scegli un comando della pagina (Salva, Stampa e gli altri comandi di file terminano prima il foglio di lavoro): la pagina conserva ciò che hai fatto, come un unico passo da annullare. Mentre il foglio di lavoro è aperto, la barra multifunzione mostra la scheda **Home** del foglio di lavoro, con i gruppi **Carattere**, **Allineamento**, **Numero**, **Celle** e **Modifica**, al posto delle schede consuete; le schede consuete tornano com'erano quando termini. Nel frattempo Taglia, Copia e Incolla della finestra sono disattivati, perché operano sulla pagina; premi **Esc** prima per usarli lì. Mentre digiti in una cella, **Esc** annulla quella voce e lascia aperto il foglio di lavoro; ogni altro modo di terminare conserva la voce. Se le modifiche non possono essere conservate (il file diventerebbe troppo grande), JeffPub lo segnala e ti permette di continuare a modificare o di terminare senza di esse. Un foglio di lavoro ruotato, capovolto o ritagliato, uno su una pagina master e uno in un gruppo non possono essere modificati in questo modo, e JeffPub indica quale. JeffPub non ha ancora un comando Inserisci oggetto per i fogli di lavoro, e un file .pub conserva solo l'immagine del foglio di lavoro.

## Vedere tutte le immagini

Fai clic su **Visualizza > Mostra > Gestione grafica** per elencare tutte le immagini nel riquadro **Gestione grafica**. Seleziona un'immagine, poi fai clic su **Vai a** per raggiungerla, su **Salva con nome…** per salvarne una copia oppure su **Sostituisci…** per scegliere un altro file. Per le immagini collegate ci sono anche **Aggiorna collegamento**, **Cambia collegamento…** e **Incorpora immagine**. Vedi [Gestione grafica](graphics-manager).

## Argomenti correlati

- [Gestione grafica](graphics-manager)
- [Disegnare forme e linee](shapes)
- [Spostare, allineare, raggruppare e disporre su livelli gli oggetti](arrange)
- [La scheda Formato immagine](tab-picture-format)
