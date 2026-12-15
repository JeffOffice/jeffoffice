# Aprire e salvare presentazioni
<!-- keywords: macro, macro abilitate, pptm, potm, ppsm, apri, apertura, salva, salva con nome, otp, libreoffice, esclusi, chiudi, nuovo, file recenti, aggiunti, tipi di file, pptx, potx, ppsx, ppt, odp, modello, presentazione, rinomina, Ctrl+S, backup, copia di backup, formati di file, file vecchi, documento OpenDocument, conservati, non mostrati, caratteri, incorpora caratteri, caratteri incorporati, carattere mancante, salva una copia, sola lettura, apri in sola lettura, apri come copia, nuova finestra, backup copia, i miei modelli, salva come modello, ripara, apri e ripara, danneggiato -->

JeffDeck salva il lavoro in file .pptx e in file .odp, e apre diversi tipi di file di presentazione.

## Creare una nuova presentazione

Premi CTRL+N. Si apre una nuova finestra con una presentazione vuota. Oppure fai clic su **File > Nuovo** e poi su **Presentazione vuota**. Se la finestra in cui ti trovi contiene una nuova presentazione che nessuno ha ancora modificato, quella vuota prende il suo posto. Altrimenti si apre in una finestra propria.

## Salva

Premi CTRL+S, oppure fai clic su **File > Salva**. La prima volta, JeffDeck chiede un nome e una posizione. Dopo, Salva sostituisce il file con il tuo lavoro più recente. Un messaggio in basso dice "Salvato" e il nome del file.

Un asterisco (*) dopo il nome nella barra del titolo indica che ci sono modifiche non salvate. Salva spesso. Se JeffDeck si interrompe all'improvviso, vedi [Recuperare il lavoro non salvato](recover).

Se un messaggio dice che alcuni oggetti "non possono ancora essere salvati in questo tipo di file", il file viene salvato, ma JeffDeck non aveva modo di scrivere quegli oggetti. Conserva anche il file originale. Quando salvi un file .odp, il messaggio elenca ciò che questo tipo di file non può contenere. La sezione "Salvare come file .odp" qui sotto spiega che cosa non può contenere.

## Salvare con un nuovo nome o tipo

Fai clic su **File > Salva con nome**, oppure premi F12. Digita un nome, scegli il tipo e fai clic su **Salva**. Le scelte sono:

- **Presentazione (*.pptx)** è la scelta normale.
- **Modello (*.potx)** salva le diapositive come modello da cui iniziare nuove presentazioni.
- **Presentazione automatica (*.ppsx)** salva una presentazione da riprodurre.
- **Presentazione con macro (*.pptm)**, **Modello con macro (*.potm)** e **Presentazione slide show con macro (*.ppsm)** sono gli stessi tre tipi per una presentazione che contiene **macro**. Una macro è un piccolo programma che accompagna un file. JeffDeck non esegue mai le macro, e non le legge né le mostra mai. Se apri uno di questi file e lo salvi con lo stesso tipo, le macro vengono conservate esattamente come erano. Se lo salvi come .pptx, .potx o .ppsx, le macro vengono escluse e JeffDeck te lo segnala. Una presentazione senza macro può essere salvata anche con questi tipi, ma non ha macro da conservare. Se le macro di un file sono troppo grandi per essere conservate (più di 32 MB in una parte, o 64 MB in totale), JeffDeck le esclude e te lo segnala quando apri il file.
- **Presentazione OpenDocument (*.odp)** salva le diapositive nel tipo di file usato da LibreOffice e da altri programmi gratuiti.
- **Modello di presentazione OpenDocument (*.otp)** è la forma di modello di questo tipo.

Se ometti l'estensione, JeffDeck aggiunge quella corrispondente al tipo. Dopo un salvataggio, la barra del titolo mostra il nuovo nome e tu continui a lavorare nel nuovo file.

Una presentazione aperta da un modello viene salvata come nuova presentazione: **Salva** chiede un nome, così il modello resta com'era. Lo stesso vale per una presentazione aperta da un vecchio file .ppt, .pps o .pot. Una presentazione aperta da un file .odp viene salvata di nuovo come file .odp, sullo stesso file.

## Salva una copia

Fai clic su **File > Salva una copia** e scegli un nome. JeffDeck scrive la presentazione in quel file, e tu continui a lavorare in quella che avevi aperta. Il suo nome e le modifiche non salvate restano come erano.

## Conserva una copia di backup

Fai clic su **File > Opzioni**, e nella scheda **Generale** attiva **Crea sempre una copia di backup**. Ogni volta che salvi, JeffDeck copia prima il vecchio file in uno chiamato "Backup di" più il suo nome, nella stessa cartella. Se la copia non può essere creata, l'app chiede se salvare senza di essa. La risposta predefinita è No, a meno che tu non risponda Sì, e il file resta com'era.

## Salva come modello

Un modello è una presentazione che usi come punto di partenza. Fai clic su **File > Salva come modello** e digita un nome. Il modello (un file **.potx**) viene messo in **I miei modelli**, e la tua presentazione non viene modificata. Per iniziare una nuova presentazione da questo modello, fai clic su **File > Nuovo**, e poi fai clic sul modello in **I miei modelli**. La nuova presentazione non ha ancora un file proprio, quindi il modello non viene modificato. Per rimuovere un modello dall'elenco, fai clic con il pulsante destro su di esso e scegli **Rimuovi da I miei modelli**.

## Apri

Premi CTRL+O per scegliere subito un file. Oppure fai clic su **File > Apri**, e poi su **Sfoglia**, o su un nome sotto **Aggiunti** o **Presentazioni recenti**.

Il file si apre in questa finestra se contiene una nuova presentazione che nessuno ha ancora modificato. Altrimenti si apre in una finestra propria.

Fai clic con il pulsante destro su un nome nell'elenco per **Aggiungi all'elenco** (resta in cima), **Rimuovi dagli elementi aggiunti** o **Rimuovi dall'elenco**. Un nome in grigio indica che JeffDeck non riesce più a trovare quel file.

## Altri modi per aprire un file

Nella pagina **Apri**, fai clic su **Altri modi per aprire**. Puoi anche fare clic destro su un nome nell'elenco dei recenti.

- **Apri in sola lettura** apre la presentazione solo per la lettura. Puoi guardarla, scorrere le diapositive e copiare, ma non puoi modificare nulla. La barra del titolo indica "Sola lettura". Se premi **Salva**, JeffDeck chiede un nuovo nome, così il file aperto non viene modificato.
- **La barra in alto di un file aperto solo in lettura** spiega in una frase il motivo e che cosa fare. Inizia con **Sola lettura** e ha un pulsante **Salva una copia**. La frase è una di queste:
  - "Hai aperto questo file con Apri in sola lettura. Per apportare modifiche, usa Salva una copia."
  - "Questo file proviene da Internet o da un altro computer. Se ti fidi, scegli Abilita modifica." La barra ha anche un pulsante **Abilita modifica**.
  - "L'autore ha contrassegnato questo file come definitivo. Per apportare modifiche, vai su File, Informazioni e scegli Contrassegna come finale."
  - "Questo file è impostato per aprirsi sempre in sola lettura. Per apportare modifiche, vai su File, Informazioni e scegli Si apre sempre in sola lettura."
  - "Questo file non può essere modificato qui. Per apportare modifiche, usa Salva una copia."
- **Apri come copia** apre le diapositive come nuova presentazione senza un file proprio. **Salva** chiede dove metterla.
- **Apri in una nuova finestra** apre il file in una finestra propria, anche quando la finestra in cui ti trovi è vuota.
- **Apri e ripara** serve per un file .pptx o .ppt danneggiato, per esempio uno che è stato troncato durante una copia. JeffDeck recupera il più possibile: legge ogni parte che riesce a leggere, conserva una parte interrotta fino al punto in cui si è fermata e lascia fuori una parte che non riesce a leggere. Per un vecchio file .ppt, trova le diapositive in base al loro contenuto quando gli elenchi che indicano dove sono conservate sono danneggiati o persi. Quando gli elenchi che indicano come si incastrano le parti del file sono danneggiati, il programma prende ogni parte come seguito di quella precedente e mostra ciò che trova. Quella parte potrebbe appartenere a una copia più vecchia della presentazione o a un'altra parte del file, quindi il messaggio indica la diapositiva da cui inizia e ti chiede di confrontarla con un backup, se ne hai uno. Se la supposizione precede la prima diapositiva, il messaggio dice che l'intera presentazione è stata ricostruita. Se le immagini non sono state recuperate completamente, il messaggio lo dice. Se l'elenco che stabilisce l'ordine delle diapositive è perso, le diapositive compaiono nell'ordine in cui erano memorizzate, che potrebbe non essere quello originale. Un file protetto da password non può essere riparato. Le diapositive riparate si aprono come copia chiamata "Riparata" seguito dal nome, e un messaggio ti dice che cosa è stato fatto. Il file danneggiato non viene modificato.

## File protetti da password

Un file **.pptx** o **.odp** che richiede una password si apre normalmente: JeffDeck chiede la password, e puoi riprovare se non è corretta, oppure fare clic su **Annulla**. Il file resta protetto quando lo salvi. Per modificare o rimuovere la password, usa **File > Informazioni > Cifra con password** (vedi La schermata File). Una copia salvata come file .odp mantiene anche la password.

## Tipi di carattere nel file

Un carattere è la forma delle lettere. Non tutti i computer hanno tutti i caratteri. Se un computer non ha un carattere usato dalle diapositive, disegna le lettere con un altro carattere. In quel caso le diapositive possono avere un aspetto diverso.

JeffDeck può inserire i caratteri usati dalle diapositive all'interno del file. Così le diapositive hanno lo stesso aspetto su qualsiasi computer. Questa operazione si chiama incorporamento. JeffDeck la esegue a ogni salvataggio. Per disattivarla, fai clic su **File > Opzioni**, apri la scheda **Salva** e deseleziona **Incorpora caratteri nel file**.

- JeffDeck incorpora solo i caratteri che arrivano con il programma, come Fraunces, Lato e Open Sans. Altri computer non li hanno. Non incorpora mai un carattere che ogni computer possiede, come Calibri o Arial. Esclude un carattere la cui licenza non ne consente la copia in un file.
- JeffDeck incorpora ogni stile usato dalle diapositive: normale, grassetto, corsivo e grassetto corsivo. Se le diapositive usano solo lo stile normale, viene incorporato solo quello.
- JeffDeck incorpora tutte le lettere di ogni carattere, non solo quelle che hai usato. Così chi apre il file può ancora modificare le parole.
- Il file diventa più grande. Ogni stile di un carattere aggiunge circa da 40 a 700 KB (un KB è mille byte). Il file viene compresso al salvataggio, quindi cresce di circa la metà di questa quantità.

Quando apri un file con caratteri incorporati, JeffDeck li usa mentre la presentazione è aperta. Le diapositive hanno lo stesso aspetto che avevano dove sono state create. JeffDeck non installa i caratteri sul tuo computer e non li copia da nessuna parte. Appartengono solo a quella presentazione: non compaiono nei tuoi elenchi di caratteri, e nessun'altra presentazione li usa. Scompaiono quando chiudi la presentazione. Se il tuo computer ha già un carattere, JeffDeck usa la tua copia.

JeffDeck legge i caratteri dai file .pptx creati da altri programmi di presentazione, anche quando il programma li ha compressi. Legge anche i caratteri dai file .odp.

Un file può contenere un carattere che JeffDeck non possiede. Quando salvi, JeffDeck rimette quel carattere nel file, purché le diapositive lo usino ancora. Lo fa indipendentemente dal fatto che Incorpora caratteri nel file sia attivo o meno. Se un carattere del file è danneggiato o non può essere letto, il messaggio che vedi aprendo il file lo segnala.

## Tipi di file letti da JeffDeck

- **.pptx, .potx e .ppsx** sono un unico formato in tre forme: presentazione, modello e presentazione automatica. JeffDeck legge e scrive tutte e tre.
- **.ppt, .pps e .pot** sono il tipo più vecchio. JeffDeck li legge ma non può scriverli, quindi **Salva** chiede un nuovo nome e salva un .pptx (un .ppsx per un .pps). Non sovrascrive mai l'originale. Un file più vecchio può contenere animazioni, suoni, filmati, grafici e altri oggetti incorporati che JeffDeck non legge ancora. Quando ne apri uno che ne contiene, JeffDeck indica quali tipi ha trovato, così sai che cosa le diapositive mostreranno senza di essi.
- **.odp e .otp** sono presentazioni OpenDocument e i loro modelli. JeffDeck legge e scrive entrambi. Un .odp aperto qui viene salvato come .odp. Un .otp è un modello, quindi **Salva** chiede un nuovo nome e propone un .odp.

Se una parte del file non può essere letta, JeffDeck apre il resto ed elenca ciò che ha lasciato fuori. Se l'intero file non può essere letto, indica il motivo.

## Salvare come file .odp

Un file .odp si apre in LibreOffice Impress con le diapositive, i master, le immagini, le note e i commenti, e con l'aspetto che JeffDeck mostra. Contiene anche animazioni, transizioni tra diapositive, presentazioni personalizzate e le impostazioni della presentazione. Il carattere di ogni parola viene salvato con il suo nome, quindi un computer che non ha il carattere mostra un altro carattere.

Quando apri un file .odp salvato da JeffDeck, tornano come erano: i commenti con le risposte; le animazioni che hanno un tipo standard (effetti di entrata, di uscita e di enfasi, con avvio, ritardo, durata, valori e nascondimento al termine dell'effetto); gli effetti personalizzati che non sono di un tipo standard (conservati con la loro temporizzazione, così riproducono allo stesso modo); i suoni riprodotti dagli effetti; le animazioni per parola e per lettera; i percorsi di movimento (un percorso disegnato viene conservato con quattro decimali rispetto alla diapositiva, e vengono conservati anche i percorsi che ruotano o ingrandiscono); gli effetti che iniziano con un clic su un oggetto; gli effetti sui singoli paragrafi; le presentazioni personalizzate; e il modo di riproduzione della presentazione: relatore, finestra o chiosco, ciclo continuo, animazioni e intervalli attivati o disattivati, la prima diapositiva da mostrare e una presentazione personalizzata da riprodurre. Alcune cose non tornano, e JeffDeck te le segnala al salvataggio: gli effetti che cambiano un colore, i colori della penna e del puntatore laser, le scelte di narrazione e di barra di scorrimento, l'ultima diapositiva di un intervallo e il segno di "completato" su un commento. Quando apri un file di un altro programma, JeffDeck conserva le animazioni per cui ha una corrispondenza, e il messaggio dopo l'apertura conta quelle che ha lasciato fuori.

Un file .odp non prevede posto per alcune cose. JeffDeck le elenca dopo il salvataggio, nel messaggio in basso nella finestra:

- **Grafici, diagrammi ed equazioni** vengono salvati come immagini. Li vedi, ma non puoi modificarne i numeri o le parti nel file .odp.
- **Le sezioni** non vengono salvate.
- **Smussature e ombreggiature interne** vengono escluse, così come bagliori e riflessi sul testo. L'ombreggiatura del testo viene conservata. Un riflesso su una forma, una linea con sfumatura, una linea a due o tre tratti e la dimensione di un'ombra vengono conservati in un modo che solo JeffDeck legge. Un altro programma mostra la forma senza riflesso, la linea nel suo primo colore, un tratto singolo e l'ombra alla dimensione dell'oggetto.
- **Gli effetti di animazione** che cambiano un colore vengono esclusi. Anche il colore a cui un oggetto viene attenuato dopo il suo effetto viene escluso: l'effetto resta, e l'oggetto mantiene il suo colore. Un clic su un filmato, per metterlo in pausa o riprodurlo di nuovo, viene conservato. Così come i suoni riprodotti dagli effetti e il testo animato per parola o per lettera.
- **Un filmato o un suono collegato** da un altro file, non incorporato nella presentazione, conserva il suo indirizzo e la sua immagine nel file .odp. LibreOffice lo riproduce se riesce a trovare il file. I filmati e i suoni incorporati nella presentazione vengono conservati nel file .odp e vengono riprodotti.

Conserva anche il file .pptx, se ti servono di nuovo queste cose.

## Ciò che viene conservato ma non mostrato

Alcune parti di un file sono cose che JeffDeck non può ancora mostrare o modificare. Le conserva insieme alle diapositive e le riscrive quando salvi, così non vanno perse. Tra queste: le animazioni, che vengono riprodotte nella presentazione; i filmati e i suoni, che per ora non vengono riprodotti; e un effetto di transizione per cui JeffDeck non ha una forma, che viene riprodotto come dissolvenza. Grafici e diagrammi vengono mostrati come erano stati salvati. Vedi [Benvenuto in JeffDeck](start).

## Argomenti correlati

- [Recupera il lavoro non salvato](recover)
- [La schermata File](file-screen)
- [Riutilizza diapositive da un'altra presentazione](reuse)
- [Stampa, PDF e immagini delle diapositive](printing)
