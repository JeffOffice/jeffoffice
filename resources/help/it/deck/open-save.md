# Aprire e salvare le presentazioni
<!-- keywords: macro, macro abilitate, pptm, potm, ppsm, apri, salva, salva con nome, otp, esclusi, chiudi, nuovo, file recenti, aggiunti, tipi di file, pptx, potx, ppsx, ppt, odp, modello, presentazione, rinomina, Ctrl+S, backup, formati di file, file vecchi, documento aperto, conservato, non mostrato, caratteri, incorpora caratteri, incorporati, carattere mancante, salva una copia, sola lettura, apri come copia, nuova finestra, copia di backup, i miei modelli, salva come modello, ripara, apri e ripara, danneggiato -->

JeffDeck salva il tuo lavoro in file .pptx e in file .odp, e apre diversi tipi di file di presentazione.

## Crea una nuova presentazione

Premi Ctrl+N. Si apre una nuova finestra con una presentazione vuota. Oppure fai clic su **File > Nuovo** e poi su **Presentazione vuota**. Se la finestra in cui ti trovi contiene una presentazione nuova che nessuno ha modificato, quella vuota ne prende il posto. Altrimenti si apre in una finestra propria.

## Salvare

Premi Ctrl+S, oppure fai clic su **File > Salva**. La prima volta, JeffDeck chiede un nome e una posizione. Dopo, Salva sostituisce il file con il tuo lavoro più recente. In basso compare un messaggio con la scritta "Salvato" e il nome del file.

Un asterisco (*) dopo il nome nella barra del titolo indica che ci sono modifiche non salvate. Salva spesso. Se JeffDeck si chiude all'improvviso, consulta [Recuperare il lavoro non salvato](recover).

Se un messaggio dice che alcuni oggetti "non possono essere salvati in questo tipo di file", il file viene salvato, ma JeffDeck non aveva modo di scrivere quegli oggetti. Conserva anche il file originale. Quando salvi un file .odp, il messaggio elenca ciò che quel tipo di file non può contenere. La sezione "Salvare come file .odp" qui sotto spiega che cosa non può contenere.

## Salvare con un nuovo nome o un nuovo tipo

Fai clic su **File > Salva con nome**, oppure premi F12. Digita un nome, scegli il tipo e fai clic su **Salva**. Le scelte sono:

- **Presentazione (*.pptx)** è la scelta normale.
- **Modello (*.potx)** salva le diapositive come schema da cui iniziare nuove presentazioni.
- **Presentazione automatica (*.ppsx)** salva una presentazione da riprodurre.
- **Presentazione con macro (*.pptm)**, **Modello con macro (*.potm)** e **Presentazione slide show con macro (*.ppsm)** sono i tre tipi equivalenti per una presentazione che contiene **macro**. Una macro è un piccolo programma che accompagna un file. JeffDeck non esegue mai le macro, e non le legge né le mostra. Se apri uno di questi file e lo salvi con lo stesso tipo, le macro vengono conservate così come sono. Se lo salvi come .pptx, .potx o .ppsx, le macro vengono escluse, e JeffDeck te lo segnala. Una presentazione senza macro può essere salvata anche con questi tipi, ma non ha macro da conservare. Se le macro di un file sono troppo grandi per essere conservate (più di 32 MB in una sola parte, o 64 MB in totale), JeffDeck le esclude e te lo dice quando apri il file.
- **Presentazione OpenDocument (*.odp)** salva le diapositive nel tipo di file che usano molti programmi gratuiti.
- **Modello di presentazione OpenDocument (*.otp)** è la forma di modello di questo tipo.

Se ometti l'estensione, JeffDeck aggiunge quella giusta per il tipo scelto. Dopo il salvataggio, la barra del titolo mostra il nuovo nome e tu continui a lavorare nel nuovo file.

Una presentazione aperta da un modello viene salvata come nuova presentazione: **Salva** chiede un nome, così il modello resta com'era. Lo stesso vale per una presentazione aperta da un file .ppt, .pps o .pot più vecchio. Una presentazione aperta da un file .odp viene salvata di nuovo come file .odp, nello stesso file.

## Salvare una copia

Fai clic su **File > Salva una copia** e scegli un nome. JeffDeck scrive la presentazione in quel file, e tu continui a lavorare in quella che avevi aperto. Il suo nome e le sue modifiche non salvate restano come erano.

## Conservare una copia di backup

Fai clic su **File > Opzioni**, e nella scheda **Generale** attiva **Crea sempre una copia di backup**. Ogni volta che salvi, JeffDeck copia prima il file vecchio in un file chiamato "Backup di" seguito dal suo nome, nella stessa cartella. Se la copia non può essere creata, l'app chiede se salvare senza di essa. La risposta è No, a meno che tu non dica Sì, e il file resta com'era.

## Salvare come modello

Un modello è una presentazione che usi come punto di partenza. Fai clic su **File > Salva come modello** e digita un nome. Il modello (un file **.potx**) finisce in **I miei modelli**, e la tua presentazione non cambia. Per iniziare una nuova presentazione da questo modello, fai clic su **File > Nuovo**, quindi sul modello sotto **I miei modelli**. La nuova presentazione non ha ancora un file proprio, quindi il modello non viene modificato. Per togliere un modello dall'elenco, fai clic con il pulsante destro su di esso e scegli **Rimuovi da I miei modelli**.

## Aprire

Premi Ctrl+O per scegliere subito un file. Oppure fai clic su **File > Apri**, e poi su **Sfoglia**, oppure su un nome sotto **Aggiunti** o **Presentazioni recenti**.

Il file si apre in questa finestra se contiene una presentazione nuova che nessuno ha modificato. Altrimenti si apre in una finestra propria.

Fai clic con il pulsante destro su un nome nell'elenco per **Aggiungi all'elenco** (resta in cima), **Rimuovi dagli elementi aggiunti** oppure **Rimuovi dall'elenco**. Un nome in grigio significa che JeffDeck non riesce più a trovare quel file.

## Altri modi per aprire un file

Nella pagina **Apri**, fai clic su **Altri modi per aprire**. Puoi anche fare clic con il pulsante destro su un nome nell'elenco dei recenti.

- **Apri in sola lettura** apre la presentazione solo per la lettura. Puoi guardarla, spostarti tra le diapositive e copiare, ma non puoi modificare nulla. La barra del titolo indica "Sola lettura". Se premi **Salva**, JeffDeck chiede un nuovo nome, così il file aperto non viene modificato.
- **La barra in alto di un file aperto solo per la lettura** indica il motivo, in una frase, e che cosa fare. Inizia con **Sola lettura** e ha un pulsante **Salva una copia**. La frase è una di queste:
  - "Hai aperto questo file con Apri in sola lettura. Per apportare modifiche, usa Salva una copia."
  - "Questo file proviene da Internet o da un altro computer. Se ti fidi, scegli Abilita modifica." La barra ha anche un pulsante **Abilita modifica**.
  - "L'autore ha contrassegnato questo file come finale. Per apportare modifiche, vai su File, Informazioni e scegli Contrassegnato come finale."
  - "Questo file è impostato per aprirsi sempre in sola lettura. Per apportare modifiche, vai su File, Informazioni e scegli Si apre sempre in sola lettura."
  - "Questo file non può essere modificato qui. Per apportare modifiche, usa Salva una copia."
- **Apri come copia** apre le diapositive come nuova presentazione senza un file proprio. **Salva** chiede dove metterla.
- **Apri in una nuova finestra** apre il file in una finestra propria, anche quando la finestra in cui ti trovi è vuota.
- **Apri e ripara** serve per un file .pptx o .ppt danneggiato, per esempio uno che è stato troncato durante una copia. JeffDeck recupera il più possibile: legge ogni parte che riesce a leggere, conserva una parte interrotta fino al punto in cui si è fermata ed esclude una parte che non riesce a leggere. Per un vecchio file .ppt, trova le diapositive in base al loro contenuto quando gli elenchi che indicano dove sono conservate sono danneggiati o persi. Quando gli elenchi che indicano come si incastrano le parti del file sono danneggiati, il programma prende ogni parte come seguito della precedente e mostra ciò che trova. Quella parte potrebbe appartenere a una copia più vecchia della presentazione o a un'altra parte del file, quindi il messaggio indica la diapositiva in cui inizia e ti invita a confrontarla con un backup, se ne hai uno. Se la supposizione cade prima della prima diapositiva, il messaggio dice che l'intera presentazione è stata ricomposta. Se non è stato possibile recuperare completamente le immagini, il messaggio lo segnala. Se l'elenco che stabilisce l'ordine delle diapositive è andato perso, le diapositive compaiono nell'ordine in cui erano memorizzate, che potrebbe non essere quello originale. Un file protetto da password non può essere riparato. Le diapositive riparate si aprono come copia chiamata "Riparata" seguito dal nome, e un messaggio ti dice che cosa è stato fatto. Il file danneggiato non viene modificato.

## File protetti da password

Un file **.pptx** o **.odp** che richiede una password si apre normalmente: JeffDeck chiede la password, e puoi riprovare se non è corretta, oppure fare clic su **Annulla**. Il file resta protetto quando lo salvi. Per cambiare o rimuovere la password, usa **File > Informazioni > Cifra con password** (vedi La schermata File). Una copia salvata come file .odp mantiene anche la password.

## Caratteri nel file

Un carattere è la forma delle lettere. Non tutti i computer hanno tutti i caratteri. Se a un computer manca un carattere usato dalle diapositive, disegna le lettere con un altro carattere. In quel caso le diapositive possono avere un aspetto diverso.

JeffDeck può inserire nel file i caratteri usati dalle diapositive. Così le diapositive hanno lo stesso aspetto su qualsiasi computer. Questa operazione si chiama incorporamento. JeffDeck la esegue a ogni salvataggio. Per disattivarla, fai clic su **File > Opzioni**, apri la scheda **Salva** e deseleziona **Incorpora tipi di carattere nel file**.

- JeffDeck inserisce solo i caratteri che arrivano con il programma, come Fraunces, Lato e Open Sans. Gli altri computer non li hanno. Non inserisce mai un carattere che tutti i computer hanno, come Calibri o Arial. Esclude un carattere la cui licenza dice che non può essere copiato in un file.
- JeffDeck inserisce ogni stile usato dalle diapositive: normale, grassetto, corsivo e grassetto corsivo. Se le diapositive usano solo lo stile normale, viene inserito solo quello.
- JeffDeck inserisce ogni lettera di ciascun carattere, non solo quelle che hai usato. Così chi apre il file può ancora modificare le parole.
- Il file diventa più grande. Ogni stile di un carattere aggiunge circa da 40 a 700 KB (un KB è mille byte). Il file viene compresso al salvataggio, quindi cresce di circa la metà di questo valore.

Quando apri un file che contiene caratteri incorporati, JeffDeck li usa mentre la presentazione è aperta. Le diapositive hanno lo stesso aspetto che avevano dove sono state create. JeffDeck non installa i caratteri sul tuo computer e non li copia da nessuna parte. Appartengono solo a quella presentazione: non compaiono nei tuoi elenchi di caratteri, e nessun'altra presentazione li usa. Spariscono quando chiudi la presentazione. Se il tuo computer ha già un carattere, JeffDeck usa la tua copia.

JeffDeck legge i caratteri dai file .pptx creati da altri programmi di presentazione, anche quando il programma li ha compressi. Legge anche i caratteri dai file .odp.

Un file può contenere un carattere che JeffDeck non ha. Quando salvi, JeffDeck rimette quel carattere nel file, finché le diapositive lo usano ancora. Lo fa che sia attiva o no l'opzione **Incorpora tipi di carattere nel file**. Se un carattere del file è danneggiato o non può essere letto, il messaggio che vedi quando apri il file lo indica.

## Tipi di file che JeffDeck legge

- **.pptx, .potx e .ppsx** sono un unico formato in tre forme: presentazione, modello e presentazione automatica. JeffDeck legge e scrive tutte e tre.
- **.ppt, .pps e .pot** sono il tipo più vecchio. JeffDeck li legge ma non può scriverli, quindi **Salva** chiede un nuovo nome e salva un .pptx (un .ppsx per un .pps). Non sovrascrive mai l'originale. Un file più vecchio può contenere animazioni, suoni, filmati, grafici e altri oggetti incorporati che JeffDeck non legge ancora. Quando ne apri uno che ne contiene, JeffDeck indica quali tipi ha trovato, così sai che cosa mostreranno le diapositive senza di essi.
- **.odp e .otp** sono presentazioni OpenDocument e i loro modelli. JeffDeck legge e scrive entrambi. Un .odp aperto qui viene salvato come .odp. Un .otp è un modello, quindi **Salva** chiede un nuovo nome e propone un .odp.

Se una parte di un file non può essere letta, JeffDeck apre il resto ed elenca ciò che ha escluso. Se l'intero file non può essere letto, indica il motivo.

## Salvare come file .odp

Un file .odp si apre in un altro programma di presentazione con le tue diapositive, i master, le immagini, le note e i commenti, e con l'aspetto che JeffDeck mostra. Contiene animazioni, transizioni tra diapositive, presentazioni personalizzate e le impostazioni della presentazione a schermo. Il carattere di ogni parola viene salvato con il suo nome, quindi un computer che non ha quel carattere mostra un altro carattere.

Quando apri un file .odp salvato da JeffDeck, tornano come erano: i commenti con le relative risposte; le animazioni che hanno un tipo standard (effetti di entrata, uscita ed enfasi, con inizio, ritardo, durata, valori e nascondimento dopo l'effetto); gli effetti personalizzati che non sono di un tipo standard (conservati con i tempi, così riproducono allo stesso modo); i suoni riprodotti dagli effetti; le animazioni di testo parola per parola o lettera per lettera; i percorsi di movimento (un percorso disegnato viene conservato con quattro decimali rispetto alla diapositiva, e un percorso che anche ruota o ingrandisce viene conservato); gli effetti che iniziano al clic su un oggetto; gli effetti su singoli paragrafi; le presentazioni personalizzate; e il modo in cui la presentazione viene riprodotta: con relatore, in una finestra o in un chiosco, in ciclo, con animazioni e intervalli attivi o disattivati, i colori della penna e del puntatore laser, le scelte di narrazione e barra di scorrimento, la prima diapositiva da mostrare e la presentazione personalizzata da riprodurre. Alcune cose non tornano, e JeffDeck te lo indica al salvataggio: gli effetti che cambiano un colore, l'ultima diapositiva di un intervallo e il segno "completato" di un commento. Quando apri un file di un altro programma, JeffDeck mantiene le animazioni per cui ha una corrispondenza, e il messaggio dopo l'apertura conta quelle che ha escluso.

Un file .odp non ha spazio per alcune cose. JeffDeck le elenca dopo il salvataggio, nel messaggio in basso nella finestra:

- **Grafici, diagrammi ed equazioni** vengono salvati come immagini. Puoi vederli, ma non puoi modificarne i numeri o le parti nel file .odp.
- **Le sezioni** non vengono salvate.
- **Smussature e ombreggiature interne** vengono escluse, così come bagliori e riflessi sul testo. Un'ombra sul testo viene mantenuta. Un riflesso su una forma, una linea con sfumatura, una linea di due o tre tratti e la dimensione di un'ombra vengono mantenuti in un modo che solo JeffDeck legge. Un altro programma mostra la forma senza riflesso, la linea nel suo primo colore, un unico tratto e l'ombra alla dimensione dell'oggetto.
- **Gli effetti di animazione** che cambiano un colore vengono esclusi. Anche il colore a cui un oggetto viene attenuato dopo il suo effetto viene escluso: l'effetto resta, e l'oggetto mantiene il suo colore. Un clic su un filmato, per metterlo in pausa o riprodurlo di nuovo, viene mantenuto. Così come i suoni riprodotti dagli effetti e il testo animato per parola o per lettera.
- **Un filmato o un suono collegato** da un altro file, non incorporato nella presentazione, mantiene il suo indirizzo e la sua immagine nel file .odp. Un altro programma di presentazione lo riproduce se riesce a trovare il file. I filmati e i suoni incorporati nella presentazione vengono conservati nel file .odp e vengono riprodotti.

Conserva anche il file .pptx, se ti servono di nuovo queste cose.

## Che cosa viene conservato ma non mostrato

Alcune parti di un file sono cose che JeffDeck non sa ancora mostrare o modificare. Le conserva insieme alle loro diapositive e le riscrive quando salvi, così non vanno perse. Tra queste ci sono le animazioni, che vengono riprodotte nella presentazione, i filmati e i suoni, che non vengono ancora riprodotti, e un effetto di transizione per cui JeffDeck non ha una forma, che viene riprodotto come dissolvenza. Grafici e diagrammi vengono mostrati come erano stati salvati. Vedi [Benvenuto in JeffDeck](start).

## Argomenti correlati

- [Recuperare il lavoro non salvato](recover)
- [La schermata File](file-screen)
- [Riutilizzare diapositive da un'altra presentazione](reuse)
- [Stampa, PDF e immagini delle diapositive](printing)
