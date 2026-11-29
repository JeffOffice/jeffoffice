# Aggiungere e regolare le immagini
<!-- keywords: effetti immagine, ombreggiatura, riflesso, alone, bordi sfumati, smussatura, rotazione 3D, reimposta immagine e dimensioni, foto, immagine, inserisci immagine, ritaglia, clip art, pagina PDF, jpg, png, svg, ricolora, testo alternativo, didascalia, segnaposto, gestione grafica, immagini online, collega a file, immagine collegata, inserisci e collega, incorpora, immagine mancante, ricollega, inserisci immagine, cambia immagine, rimozione sfondo, ritaglio, filigrana -->

Un'immagine si trova all'interno di una cornice. Puoi ritagliare l'immagine e spostare o ridimensionare la cornice.

## Inserire un'immagine da un file

1. Fai clic su **Inserisci > Illustrazioni > Immagini**.
2. Nella finestra **Inserisci immagine**, scegli un file. JeffPub apre file PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO e PDF.
3. Scegli **Inserisci**, **Collega al file** o **Inserisci e collega** nella casella **Inserisci come**, che si trova accanto all'elenco dei file e si raggiunge con il tasto Tab. Ogni volta che si apre la finestra è selezionato **Inserisci**. Vedi "Collegare un'immagine al suo file", più avanti.
4. Fai clic su **Apri**.

L'immagine viene inserita al centro della pagina. Puoi anche trascinare un file immagine sulla pagina; in questo caso si usa sempre **Inserisci**.

JeffPub legge file immagine fino a 256 MB. Un file più grande viene rifiutato, così come un file vuoto o qualsiasi elemento che non sia un file normale su disco, come un dispositivo o una pipe. Il messaggio indica che JeffPub non può leggerlo come immagine.

Se scegli più immagini contemporaneamente, vengono disposte come miniature nell'area di lavoro, lo spazio grigio accanto alla pagina. Trascina sulla pagina quelle che ti servono.

Se un PDF ha più di una pagina, la finestra **Inserisci pagina PDF** mostra ciascuna pagina. Scegline una e fai clic su **OK**.

Un disegno (SVG) o una pagina PDF che richiederebbe a JeffPub più di qualche secondo per essere disegnata, ad esempio una con un numero molto elevato di ombre sfumate o di livelli trasparenti, non viene disegnata. Al suo posto compare un riquadro grigio con la scritta "Questa immagine è troppo complessa da disegnare.", anche in fase di stampa e nei file esportati, e JeffPub lo segnala una volta nella barra di stato. L'immagine non va persa: resta nella pubblicazione e il salvataggio la conserva esattamente com'è. I disegni che richiedono tempo ma vengono disegnati restano memorizzati una volta disegnati, quindi mostrarli di nuovo è rapido. La Verifica struttura elenca ciascuno di essi ("Un'immagine è troppo complessa da disegnare e verrà stampata come riquadro grigio."). Prima di stampare o esportare, JeffPub chiede una sola volta, indicando quanti sono, così puoi annullare oppure continuare. In una cornice troppo piccola per contenere la scritta, compare solo il simbolo dell'immagine.

## Collegare un'immagine al suo file

**Inserisci** copia l'immagine all'interno della pubblicazione. Questa copia segue la pubblicazione ovunque vada, ma una pubblicazione con molte foto grandi diventa a sua volta molto grande. Un collegamento mantiene invece le foto nei loro file originali.

- **Inserisci** copia l'immagine nella pubblicazione. È la scelta abituale.
- **Collega al file** conserva soltanto la posizione del file e una piccola anteprima, non più grande di 512 pixel sul lato più lungo. L'immagine nella pagina, così come in una stampa, in un PDF o in un e-book, proviene dal file alla massima qualità. Se il file viene spostato o eliminato, la pagina mostra la piccola anteprima.
- **Inserisci e collega** fa entrambe le cose. La pubblicazione conserva l'immagine completa e il collegamento. Quando apri la pubblicazione e il file è cambiato, JeffPub lo legge di nuovo e sostituisce la sua copia.

JeffPub ricorda la posizione completa del file e anche la sua posizione rispetto alla pubblicazione, ad esempio "la cartella Foto accanto a essa". Se sposti la pubblicazione insieme alle sue immagini, vale la seconda indicazione, così le immagini vengono ritrovate. Mantieni le cartelle come sono.

JeffPub apre da solo il file di un'immagine collegata solo se il file si trova nella cartella della pubblicazione o in una cartella al suo interno. Un'immagine collegata a un file situato altrove mostra la sua anteprima salvata, sfocata, ed è contrassegnata come **Non aggiornata**, finché non la selezioni e non fai clic su **Aggiorna collegamento** in Gestione grafica. Questo impedisce che una pubblicazione ricevuta da altri acceda al tuo computer. Per far caricare le immagini automaticamente, conservale nella cartella della pubblicazione.

**Gestione grafica** indica se ciascuna immagine è **Incorporata**, **Collegata**, **Mancante**, **Modificata** o **Non aggiornata**, e ha pulsanti per aggiornare un collegamento, indirizzarlo verso un altro file o trasformarlo in una copia. Vedi [Gestione grafica](graphics-manager).

Quando salvi una pubblicazione come file `.pub`, crei un file Pack and Go o la invii per posta elettronica, JeffPub inserisce per intero ciascuna immagine collegata nel file, così questo non dipende dai file che restano indietro. Se in quel momento un file collegato manca oppure l'immagine è **Non aggiornata**, viene inserita la sua piccola anteprima. Un file `.pub` che apri non contiene mai collegamenti: le sue immagini arrivano come copie.

## Aggiungere un segnaposto per immagine

Un segnaposto è una cornice vuota che riserva lo spazio per un'immagine. Fai clic su **Inserisci > Illustrazioni > Segnaposto immagine**, poi fai doppio clic sulla cornice e scegli un file. L'immagine riempie la cornice e i bordi che sporgono vengono nascosti. Un segnaposto vuoto non viene stampato.

## Trovare immagini gratuite online

Fai clic su **Inserisci > Illustrazioni > Immagini online**. Il riquadro **Immagini online** cerca in due librerie gratuite di immagini con licenza aperta: Openverse, che comprende molte raccolte, e Wikimedia Commons, la libreria delle immagini di Wikipedia.

1. Scegli una libreria, digita ciò che cerchi, ad esempio "fienile rosso", e premi Invio.
2. Fai clic su un'immagine per vedere chi l'ha realizzata e la sua licenza. Una licenza è l'insieme delle regole per usare l'immagine. La maggior parte richiede di citare l'autore.
3. Fai clic su **Inserisci**. JeffPub inserisce l'immagine nella pagina e usa il suo titolo come testo alternativo. Con **Aggiungi i crediti sotto l'immagine** selezionato, sotto di essa compare una riga come "Fienile rosso" di Pat Lee, CC BY 2.0.

Le parole della ricerca vengono inviate alla libreria scelta. Verifica che la licenza di ciascuna immagine sia compatibile con l'uso che ne farai.

Una ricerca mostra fino a 24 immagini. JeffPub usa solo indirizzi web sicuri (https) provenienti da una libreria e tralascia un'immagine il cui indirizzo non lo è. Da Wikimedia Commons, un'immagine più larga di 1.920 pixel viene scaricata in quella larghezza, non nella versione originale caricata. Uno scaricamento superiore a 50 MB, o che richiede troppo tempo, viene interrotto e il riquadro indica che non è stato possibile scaricare o caricare l'immagine.

## Ritagliare un'immagine

Il ritaglio nasconde i bordi di un'immagine.

1. Fai clic sull'immagine, poi su **Formato immagine > Ritaglia > Ritaglia**.
2. Trascina un quadratino per nascondere una parte dell'immagine. Trascina l'immagine per farla scorrere dentro la cornice.
3. Fai di nuovo clic su **Ritaglia**, oppure premi **Esc**.

Sempre nel gruppo **Ritaglia**: **Proporzioni** ritaglia la cornice in una forma come un quadrato, 4 di larghezza per 3 di altezza, oppure 16 per 9, attorno al suo centro (l'immagine resta dove si trova nella pagina); **Adatta** mostra l'intera immagine nella sua cornice; **Riempi** riempie la cornice; **Ritaglia nella forma** la rifila a una forma come un ovale; **Rimuovi ritaglio** mostra di nuovo l'intera immagine.

## Cambiare l'aspetto di un'immagine

Nella scheda **Formato immagine**, usa il gruppo **Regola**:

- **Rimozione sfondo**: elimina lo sfondo di un'immagine, come il muro liscio dietro una persona o il bianco attorno a un logo. Fai clic sull'immagine, poi su **Rimozione sfondo**. JeffPub individua i colori lungo i bordi dell'immagine e colora di rosa ciò che sembra essere lo sfondo. Se ne ha tolto troppo o troppo poco, fai clic su **Contrassegna aree da mantenere** o **Contrassegna aree da rimuovere** nella scheda **Rimozione sfondo** e trascina sull'immagine; dove due segni si incontrano, vince quello tracciato per ultimo. **Mantieni modifiche** (o Invio) conclude l'operazione e conserva il risultato; **Scarta tutte le modifiche** (o Esc) riporta tutto com'era. L'intera sessione è un solo passo da annullare. L'immagine non viene mai tagliata: fai di nuovo clic su **Rimozione sfondo** per continuare a contrassegnare, oppure su **Reimposta immagine** per ripristinare l'intera immagine. Un'immagine molto grande mostra una casella con **Annulla** mentre JeffPub lavora. I disegni composti da linee e forme (SVG) e le immagini animate non possono avere lo sfondo rimosso. Un file .jpub conserva la rimozione, così puoi modificarla di nuovo. **Reimposta immagine** elimina la rimozione fatta qui; **Cambia immagine** non è disponibile mentre si contrassegna. Passare a un'altra pagina, eliminare l'immagine o salvare termina la Rimozione sfondo e conserva ciò che hai contrassegnato. Un file .pub e un PDF, una pagina web o un e-book contengono solo l'immagine finita, e Verifica compatibilità lo segnala per i file .pub. L'immagine finita viene salvata alla dimensione con cui è mostrata, quindi può apparire sfocata se un altro programma la ingrandisce; JeffPub la ricostruisce dall'originale ogni volta che salvi qui.
- **Correzioni**: scegli una coppia di luminosità e contrasto, da meno 40 a più 40 per cento, oppure **Aumenta nitidezza** o **Riduci nitidezza** (25% e 50% in ciascun senso). **Formato oggetto…**, in fondo al menu, ha i cursori.
- **Ricolora** offre anche cinque valori di **Temperatura colore**: quelli negativi sono più freddi e tendenti al blu, quelli positivi più caldi e tendenti al rosso.
- **Effetti artistici**: mostra un piccolo esempio della tua immagine con ciascun effetto (**Sfocatura**, **Matita in scala di grigi**, **Bordi luminosi** e **Mosaico**). Scegline uno per usarlo, oppure **Nessun effetto artistico** per rimuoverlo. Ogni scelta è un passo da annullare, e **Reimposta immagine** lo elimina. L'immagine originale non viene mai modificata. In un file .pub viene salvata l'immagine finita, e **Verifica compatibilità** segnala che lì l'effetto non può essere modificato. Un effetto non elimina l'immagine originale dal file: **Sfocatura** e **Mosaico** non nascondono nulla a chi riceve il file, perché l'originale è ancora presente. Per eliminare l'originale, scegli **File**, poi **Informazioni**, poi **Ispeziona pubblicazione**, e fai clic su **Rimuovi originali** accanto a **Immagini originali conservate sotto gli effetti immagine**. L'immagine conserva così solo l'aspetto finale, e **Reimposta immagine** non può più ripristinare l'originale. Nello stesso elenco c'è **Parti ritagliate delle immagini**: un'immagine ritagliata conserva ancora le parti che hai tagliato fuori dalla vista, e **Rimuovi parti ritagliate** riduce ciascuna immagine a ciò che si vede, così la pagina appare esattamente come prima (un'immagine con un effetto viene prima trasformata nella sua versione finita, e un'immagine mostrata più piccola di come è memorizzata viene lasciata com'è; l'elenco lo indica). Mentre un effetto è ancora in elaborazione, un'immagine con **Sfocatura** o **Mosaico** appare come una macchia piatta del suo colore medio, mai come l'immagine che nasconde, e la presentazione, la stampa e il salvataggio attendono che sia terminata.
- **Ricolora**: rende l'immagine in **Scala di grigi**, **Seppia**, **Sbiadito**, **Bianco e nero** oppure in una tinta di colore di enfasi. **Imposta colore trasparente** rende trasparente il colore nell'angolo in alto a sinistra dell'immagine.
- **Trasparenza…**: rende sbiadita l'intera immagine.
- **Reimposta immagine**: elimina tutte le modifiche di questo elenco, insieme al bordo, alla forma e agli effetti dell'immagine. Va via anche il ritaglio, quindi la cornice mostra l'intera immagine. Fai clic sulla freccia accanto a questo pulsante per **Reimposta immagine e dimensioni**, che riporta anche l'immagine alla dimensione che ha nel suo file.
- **Comprimi immagini…**: riduce le dimensioni del file abbassando il dettaglio a 300, 220 o 96 ppi (pixel per pollice). Per impostazione predefinita modifica tutte le immagini ed elimina le aree ritagliate.
- **Converti in forme**: trasforma un'immagine SVG (un disegno composto da linee e forme) in forme modificabili, ritagliate dove il disegno le taglia. Testo e immagini al suo interno non vengono inclusi.

## Stili, bordi ed effetti dell'immagine

Usa il gruppo **Stili immagine** nella scheda **Formato immagine**:

- La **raccolta** mostra circa due dozzine di aspetti predefiniti: cornici, ombre, riflessi, bordi sfumati, forme arrotondate e ovali, una rotazione nello spazio, un alone e smussature. Ogni riquadro mostra i tuoi colori. Fai clic su uno per dare all'immagine quell'aspetto. Uno stile imposta insieme forma, bordo ed effetti, e sostituisce quelli che l'immagine aveva. Il ritaglio, le dimensioni e i colori restano invariati.
- **Bordo immagine** imposta il colore, lo **Spessore** (quanto è spessa la linea) e i **Tratteggi** (una linea continua, puntinata o tratteggiata). **Nessun contorno** elimina il bordo.
- **Effetti immagine** apre **Ombreggiatura**, **Riflesso**, **Alone**, **Bordi sfumati**, **Smussatura** e **Rotazione 3D**. Ciascuno ha scelte predefinite. Scegline una per aggiungerla. Gli altri effetti restano. Scegli la prima voce, come **Nessuna ombreggiatura**, per eliminarne uno. **Altre opzioni effetti…** apre **Formato oggetto**.

Ogni operazione è un passo da annullare.

## Didascalia, testo alternativo e scambio

- **Formato immagine > Stili immagine > Didascalia** aggiunge una casella di testo sotto l'immagine.
- Il testo alternativo è una breve descrizione per chi non può vedere l'immagine, come chi usa un lettore di schermo. Fai clic con il pulsante destro sull'immagine, scegli **Formato oggetto…**, apri la scheda **Testo alternativo** e digita in **Testo alternativo**.
- **Formato immagine > Inserisci > Cambia immagine** mette un altro file nella stessa cornice. La cornice mantiene le sue dimensioni, la sua posizione e il suo aspetto: bordo, forma, effetti e modifiche dei colori. Se la nuova immagine ha la stessa forma di quella precedente, anche il ritaglio resta. Se ha una forma diversa, riempie la cornice.
- Per scambiare due immagini, trascina una sull'altra. Quando la descrizione comando indica **Rilascia per scambiare le immagini**, lascia andare: le immagini cambiano cornice, e la cornice che hai trascinato torna al suo posto. Oppure tieni premuto Maiusc, fai clic su entrambe e fai clic su **Scambia**. Tieni premuto Ctrl mentre trascini per copiare un'immagine. Una copia rilasciata sopra un'altra immagine resta dove l'hai messa, e non avviene alcuno scambio.

## Vedere tutte le immagini

Fai clic su **Visualizza > Mostra > Gestione grafica** per elencare tutte le immagini nel riquadro **Gestione grafica**. Selezionane una, poi fai clic su **Vai a** per raggiungerla, su **Salva con nome…** per salvare una copia, oppure su **Sostituisci…** per scegliere un altro file. Per le immagini collegate ci sono anche **Aggiorna collegamento**, **Cambia collegamento…** e **Incorpora immagine**. Vedi [Gestione grafica](graphics-manager).

## Argomenti correlati

- [Gestione grafica](graphics-manager)
- [Disegnare forme e linee](shapes)
- [Spostare, allineare, raggruppare e sovrapporre oggetti](arrange)
- [La scheda Formato immagine](tab-picture-format)
