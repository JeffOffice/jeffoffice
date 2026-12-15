# Apri e salva presentazioni
<!-- keywords: macro, macro abilitate, pptm, potm, ppsm, apri, salva, salva con nome, otp, libreoffice, esclusi, chiudi, nuovo, file recenti, aggiunti, tipi di file, pptx, potx, ppsx, ppt, odp, modello, presentazione, rinomina, CTRL+S, backup, formati di file, file vecchi, documento OpenDocument, conservati, non mostrati, tipi di carattere, incorpora caratteri, caratteri incorporati, carattere mancante, salva una copia, sola lettura, apri come copia, nuova finestra, copia di backup, i miei modelli, salva come modello, ripara, apri e ripara, danneggiato -->

JeffDeck salva il lavoro in file .pptx e in file .odp, e apre diversi tipi di file di presentazione.

## Crea una nuova presentazione

Premi CTRL+N. Si apre una nuova finestra con una presentazione vuota. In alternativa, fai clic su **File > Nuovo** e poi su **Presentazione vuota**. Se la finestra in cui ti trovi contiene una presentazione nuova che nessuno ha ancora toccato, la presentazione vuota la sostituisce. Altrimenti si apre in una finestra propria.

## Salva

Premi CTRL+S, oppure fai clic su **File > Salva**. La prima volta, JeffDeck chiede un nome e una posizione. Dopo, Salva sostituisce il file con il tuo lavoro più recente. Un messaggio in basso indica "Salvato" e il nome del file.

Un asterisco (*) dopo il nome nella barra del titolo indica che ci sono modifiche non salvate. Salva spesso. Se JeffDeck si blocca all'improvviso, vedi [Recupera il lavoro non salvato](recover).

Se un messaggio dice che alcuni oggetti "non possono essere salvati in questo tipo di file", il file viene salvato, ma JeffDeck non sa come scrivere quegli oggetti. Conserva anche il file originale. Quando salvi un file .odp, il messaggio elenca ciò che quel tipo di file non può contenere. La sezione "Salvare come file .odp" più avanti spiega che cosa non può contenere.

## Salva con un nuovo nome o tipo

Fai clic su **File > Salva con nome**, oppure premi F12. Digita un nome, scegli il tipo e fai clic su **Salva**. Le scelte sono:

- **Presentazione (*.pptx)** è la scelta normale.
- **Modello (*.potx)** salva le diapositive come schema da cui iniziare nuove presentazioni.
- **Presentazione automatica (*.ppsx)** salva una presentazione da riprodurre.
- **Presentazione con macro (*.pptm)**, **Modello con macro (*.potm)** e **Presentazione automatica con macro (*.ppsm)** sono gli stessi tre tipi per una presentazione che contiene **macro**. Una macro è un piccolo programma che accompagna un file. JeffDeck non esegue mai le macro, e non le legge né le mostra mai. Se apri uno di questi file e lo salvi con lo stesso tipo, le macro vengono conservate così come sono. Se lo salvi come .pptx, .potx o .ppsx, le macro vengono escluse, e JeffDeck te lo segnala. Una presentazione senza macro può essere salvata anche con questi tipi, ma non ha macro da conservare. Se le macro di un file sono troppo grandi per essere conservate (più di 32 MB in una parte, o 64 MB in tutto), JeffDeck le esclude e ti avvisa quando apri il file.
- **Presentazione OpenDocument (*.odp)** salva le diapositive nel tipo di file usato da LibreOffice e da altri programmi gratuiti.
- **Modello di presentazione OpenDocument (*.otp)** è la forma di modello di questo tipo.

Se ometti l'estensione, JeffDeck aggiunge quella corrispondente al tipo. Dopo un salvataggio, la barra del titolo mostra il nuovo nome e tu continui a lavorare nel nuovo file.

Una presentazione aperta da un modello viene salvata come nuova presentazione: **Salva** chiede un nome, così il modello resta com'era. Lo stesso vale per una presentazione aperta da un file .ppt, .pps o .pot più vecchio. Una presentazione aperta da un file .odp viene salvata di nuovo come file .odp, nello stesso file.

## Salva una copia

Fai clic su **File > Salva una copia** e scegli un nome. JeffDeck scrive la presentazione in quel file, e tu continui a lavorare in quella che avevi. Il suo nome e le modifiche non salvate restano come erano.

## Conserva una copia di backup

Fai clic su **File > Opzioni**, e nella scheda **Generale** attiva **Crea sempre una copia di backup**. Ogni volta che salvi, JeffDeck copia prima il file precedente in uno chiamato "Backup di" seguito dal nome del file, nella stessa cartella. Se la copia non può essere creata, l'app chiede se salvare senza di essa. La risposta predefinita è No, a meno che tu non risponda Sì, e il file resta come era.

## Salva come modello

Un modello è una presentazione che usi come punto di partenza. Fai clic su **File > Salva come modello** e digita un nome. Il modello (un file **.potx**) finisce in **I miei modelli**, e la tua presentazione non viene modificata. Per iniziare una nuova presentazione dal modello, fai clic su **File > Nuovo**, e poi sul modello sotto **I miei modelli**. La nuova presentazione non ha ancora un file proprio, quindi il modello non viene modificato. Per rimuovere un modello dall'elenco, fai clic destro su di esso e scegli **Rimuovi da I miei modelli**.

## Apri

Premi CTRL+O per scegliere subito un file. Oppure fai clic su **File > Apri**, e poi su **Sfoglia**, oppure su un nome in **Aggiunti** o **Presentazioni recenti**.

Il file si apre in questa finestra se contiene una presentazione nuova che nessuno ha ancora toccato. Altrimenti si apre in una finestra propria.

Fai clic destro su un nome nell'elenco per **Aggiungi all'elenco** (resta in cima), **Rimuovi dall'elenco degli elementi aggiunti**, oppure **Rimuovi dall'elenco**. Un nome in grigio indica che JeffDeck non trova più quel file.

## Altri modi per aprire un file

Nella pagina **Apri**, fai clic su **Altri modi per aprire**. Puoi anche fare clic destro su un nome nell'elenco dei recenti.

- **Apri in sola lettura** apre la presentazione solo per la lettura. Puoi guardarla, spostarti tra le diapositive e copiare, ma non puoi modificare nulla. La barra del titolo indica "Sola lettura". Se premi **Salva**, JeffDeck chiede un nuovo nome, così il file aperto non viene modificato.
- **La barra in cima a un file aperto solo per la lettura** indica il motivo, in una frase, e che cosa fare. Inizia con **Sola lettura** e ha un pulsante **Salva una copia**. La frase è una di queste:
  - "Hai aperto questo file con Apri in sola lettura. Per apportare modifiche, usa Salva una copia."
  - "Questo file proviene da Internet o da un altro computer. Se ti fidi, scegli Abilita modifica." La barra ha anche un pulsante **Abilita modifica**.
  - "L'autore ha contrassegnato questo file come definitivo. Per apportare modifiche, vai su File, Informazioni, e scegli Contrassegna come definitiva."
  - "Questo file è impostato per aprirsi sempre in sola lettura. Per apportare modifiche, vai su File, Informazioni, e scegli Si apre sempre in sola lettura."
  - "Questo file non può essere modificato qui. Per apportare modifiche, usa Salva una copia."
- **Apri come copia** apre le diapositive come nuova presentazione senza un file proprio. **Salva** chiede dove metterla.
- **Apri in una nuova finestra** apre il file in una finestra propria, anche quando la finestra in cui ti trovi è vuota.
- **Apri e ripara** serve per un file .pptx o .ppt danneggiato, ad esempio uno troncato durante la copia. JeffDeck recupera quanto più possibile: legge ogni parte che può, conserva una parte interrotta fino al punto in cui si è interrotta ed esclude una parte che non riesce a leggere. Per un file .ppt vecchio, trova le diapositive in base al loro contenuto quando gli elenchi che indicano dove sono conservate sono danneggiati o persi. Dove gli elenchi che indicano come si incastrano le parti del file sono danneggiati, il programma prende ogni parte per seguire quella precedente e mostra ciò che trova. Quella parte potrebbe appartenere a una copia più vecchia della presentazione o a un'altra parte del file, quindi il messaggio indica la diapositiva in cui inizia e ti chiede di confrontarla con un backup, se ne hai uno. Se la ricostruzione inizia prima della prima diapositiva, il messaggio indica che l'intera presentazione è stata ricomposta. Se alcune immagini non sono state recuperate completamente, il messaggio lo indica. Se l'elenco che stabilisce l'ordine delle diapositive è andato perso, le diapositive vengono nell'ordine in cui erano memorizzate, che potrebbe non essere quello originale. Un file protetto da password non può essere riparato. Le diapositive riparate si aprono come copia chiamata "Riparata" seguito dal nome, e un messaggio ti dice che cosa è stato fatto. Il file danneggiato non viene modificato.

## File protetti da password

Un file **.pptx** o **.odp** che chiede una password si apre normalmente: JeffDeck chiede la password, e puoi riprovare se non è quella giusta, oppure fare clic su **Annulla**. Il file resta protetto quando lo salvi. Per cambiare o rimuovere la password, usa **File > Informazioni > Cifra con password** (vedi La schermata File). Una copia salvata come file .odp conserva la password.

## Tipi di carattere nel file

Un tipo di carattere è la forma delle lettere. Non tutti i computer hanno tutti i tipi di carattere. Se un computer non ha un tipo di carattere usato dalle tue diapositive, disegna le lettere con un altro tipo. Così le diapositive possono apparire diverse.

JeffDeck può inserire nel file i tipi di carattere usati dalle diapositive. Così le diapositive appaiono uguali su qualsiasi computer. Questa operazione si chiama incorporamento. JeffDeck la esegue a ogni salvataggio. Per disattivarla, fai clic su **File > Opzioni**, apri la scheda **Salva** e deseleziona **Incorpora tipi di carattere nel file**.

- JeffDeck inserisce solo i caratteri che arrivano con il programma, come Fraunces, Lato e Open Sans. Gli altri computer non li hanno. Non inserisce mai un carattere che ogni computer possiede, come Calibri o Arial. Esclude un carattere la cui licenza non ne consente la copia nel file.
- JeffDeck inserisce ogni stile usato dalle diapositive: normale, grassetto, corsivo e grassetto corsivo. Se le diapositive usano solo lo stile normale, viene inserito solo quello.
- JeffDeck inserisce ogni lettera di ciascun carattere, non solo quelle che hai usato. Così chi apre il file può ancora modificare le parole.
- Il file diventa più grande. Ogni stile di un carattere aggiunge da circa 40 a 700 KB (un KB è mille byte). Il file viene compresso al salvataggio, quindi cresce di circa la metà di questa quantità.

Quando apri un file che contiene caratteri, JeffDeck li usa mentre la presentazione è aperta. Le diapositive appaiono come erano state create. JeffDeck non installa i caratteri sul tuo computer e non li copia da nessuna parte. Appartengono solo a quella presentazione: non compaiono nei tuoi elenchi di caratteri e nessun'altra presentazione li usa. Scompaiono quando chiudi la presentazione. Se il tuo computer ha già un carattere, JeffDeck usa la tua copia.

JeffDeck legge i caratteri dei file .pptx creati da altri programmi di presentazione, anche quando il programma li ha compressi. Legge anche i caratteri dei file .odp.

Un file può contenere un carattere che JeffDeck non possiede. Quando salvi, JeffDeck lo rimette nel file, finché le diapositive lo usano ancora. Lo fa che sia attiva o no l'opzione **Incorpora tipi di carattere nel file**. Se un carattere del file è danneggiato o non può essere letto, il messaggio che vedi all'apertura del file lo indica.

## Tipi di file che JeffDeck legge

- **.pptx, .potx e .ppsx** sono un unico formato in tre forme: presentazione, modello e presentazione automatica. JeffDeck legge e scrive tutte e tre.
- **.ppt, .pps e .pot** sono il tipo più vecchio. JeffDeck li legge ma non li può scrivere, quindi **Salva** chiede un nuovo nome e salva un .pptx (un .ppsx per un .pps). Non sovrascrive mai l'originale. Un file più vecchio può contenere animazioni, suoni, filmati, grafici e altri oggetti incorporati che JeffDeck non legge ancora. Quando ne apri uno che li contiene, JeffDeck indica quali tipi ha trovato, così sai che cosa mostreranno le diapositive senza di essi.
- **.odp e .otp** sono presentazioni OpenDocument e i relativi modelli. JeffDeck legge e scrive entrambi. Un .odp aperto qui viene salvato come .odp. Un .otp è un modello, quindi **Salva** chiede un nuovo nome e suggerisce un .odp.

Se una parte di un file non può essere letta, JeffDeck apre il resto ed elenca ciò che ha escluso. Se l'intero file non può essere letto, dice il motivo.

## Salvare come file .odp

Un file .odp si apre in LibreOffice Impress con le tue diapositive, i master, le immagini, le note e i commenti, e con l'aspetto che JeffDeck mostra. Contiene animazioni, transizioni tra diapositive, presentazioni personalizzate e le impostazioni della presentazione. Il carattere di ogni parola viene salvato con il nome, così un computer che non ha il carattere mostra un altro carattere.

Quando apri un file .odp salvato da JeffDeck, tornano come erano: i commenti con le loro risposte; le animazioni che hanno un tipo standard (effetti di entrata, uscita ed enfasi, con inizio, ritardo, durata, valori e nascondimento dopo l'effetto); gli effetti propri che non sono di un tipo standard (conservati con la loro temporizzazione, così riproducono allo stesso modo); i suoni riprodotti dagli effetti; le animazioni parola per parola e lettera per lettera; i percorsi di movimento (un percorso disegnato viene conservato con quattro decimali rispetto alla diapositiva, e vengono conservati anche i percorsi che ruotano o si ingrandiscono); gli effetti che iniziano al clic su un oggetto; gli effetti su singoli paragrafi; le presentazioni personalizzate; e il modo in cui la presentazione viene riprodotta: con relatore, in una finestra o in un chiosco, in ciclo, con animazioni e intervalli attivi o no, la prima diapositiva da mostrare e una presentazione personalizzata da riprodurre. Alcune cose non tornano, e JeffDeck te le indica al salvataggio: gli effetti che cambiano un colore, i colori della penna e del puntatore laser, le scelte di narrazione e di barra di scorrimento, l'ultima diapositiva di un intervallo e il contrassegno "fatto" su un commento. Quando apri un file da un altro programma, JeffDeck conserva le animazioni per cui ha una corrispondenza, e il messaggio dopo l'apertura conta quelle che ha escluso.

Un file .odp non prevede posto per alcune cose. JeffDeck le elenca dopo il salvataggio, nel messaggio in basso nella finestra:

- **Grafici, diagrammi ed equazioni** vengono salvati come immagini. Puoi vederli, ma non puoi modificare i loro numeri o le loro parti nel file .odp.
- **Le sezioni** non vengono salvate.
- **Smussature e ombreggiature interne** vengono escluse, così come gli aloni e i riflessi sul testo. L'ombreggiatura sul testo viene mantenuta. Un riflesso su una forma, una linea con sfumatura, una linea a due o tre tratti e la dimensione di un'ombreggiatura vengono mantenuti in un modo che solo JeffDeck legge. Un altro programma mostra la forma senza riflesso, la linea nel suo primo colore, un tratto singolo e l'ombreggiatura alla dimensione dell'oggetto.
- **Gli effetti di animazione** che cambiano un colore vengono esclusi. Viene esclusa anche l'attenuazione dell'oggetto a un colore dopo l'effetto: l'effetto resta, e l'oggetto mantiene il suo colore. Viene mantenuto il clic su un filmato per metterlo in pausa o riprodurlo di nuovo. Così come i suoni riprodotti dagli effetti e il testo animato per parola o per lettera.
- **Un filmato o un suono collegato** da un altro file, non conservato nella presentazione, mantiene il suo indirizzo e la sua immagine nel file .odp. LibreOffice lo riproduce se riesce a trovare il file. I filmati e i suoni che sono nella presentazione vengono conservati nel file .odp e vengono riprodotti.

Conserva anche il file .pptx, se ti servono di nuovo queste cose.

## Ciò che viene conservato ma non mostrato

Alcune parti di un file sono cose che JeffDeck non può ancora mostrare o modificare. Le conserva insieme alle loro diapositive e le riscrive al salvataggio, così non vanno perse. Tra queste: le animazioni, che nella presentazione vengono riprodotte; i filmati e i suoni, che per ora non vengono riprodotti; e un effetto di transizione per cui JeffDeck non ha una forma, che viene riprodotto come dissolvenza. Grafici e diagrammi appaiono come erano stati salvati. Vedi [Benvenuto in JeffDeck](start).

## Vedi anche

- [Recupera il lavoro non salvato](recover)
- [La schermata File](file-screen)
- [Riutilizza diapositive da un'altra presentazione](reuse)
- [Stampa, PDF e immagini delle diapositive](printing)
