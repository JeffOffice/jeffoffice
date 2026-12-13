# Apri, salva, stampa ed esporta

<!-- keywords: caratteri nel file, caratteri incorporati, carattere mancante, e-book, ebook, epub, lettore e-book, capitoli, sommario, pagina web, html, salva come pagina web, pagina web filtrata, email, eml, segnalibri, segnalibri pdf, maiusc+f5, ultima modifica, dove ti eri fermato, modelli predefiniti, galleria, lettera, lettera di presentazione, lettera commerciale, curriculum, fattura, ordine del giorno, verbale riunione, volantino, rapporto, briefing, manoscritto, notiziario, apri, salva, salva con nome, docx, doc, dot, odt, opendocument, rtf, file meno recenti, modello, dotx, recenti, fissa, nuovo, chiudi, stampa, pdf, esporta, recupera, recupero automatico, non salvato, arresto anomalo, schermata file, formati file, salva una copia, sola lettura, apri in sola lettura, apri come copia, nuova finestra, copia di backup, miei modelli, salva come modello, ott, ripara, apri e ripara, danneggiato, password, cifra, proteggi con password -->

Fai clic su **File** in alto a sinistra per visualizzare la schermata File. Contiene le pagine Nuovo, Apri, Stampa ed Esporta, oltre ai comandi Salva e Salva con nome. Premi **Esc** per tornare al documento.

## Creare un nuovo documento

Premi **Ctrl+N**, oppure fai clic su **File > Nuovo**, quindi su **Documento vuoto**. Il nuovo documento si apre in una finestra propria. Se la finestra in cui ti trovi è vuota e non è mai stata salvata, il nuovo documento la sostituisce.

## Aprire un documento

Premi **Ctrl+O**, oppure fai clic su **File > Apri**. Fai clic su **Sfoglia** per scegliere un file. JeffWrite apre questi tipi di file:

- **.docx** è un documento.
- **.dotx** è un modello. Un modello si apre come nuovo documento creato a partire da esso, così il modello resta invariato.
- **.docm** e **.dotm** sono un documento e un modello che possono contenere **macro**, piccoli programmi allegati a un file. JeffWrite non le esegue mai. Le conserva come erano quando salvi come .docm o .dotm. Se salvi come .docx o .odt, le macro vengono omesse e JeffWrite te lo segnala.
- **.txt** è testo semplice, solo le parole. Quando lo apri, JeffWrite lo legge subito se è ASCII o Unicode semplice. In caso contrario chiede con quale **codifica** leggerlo e mostra le prime righe, così puoi verificare che le lettere siano corrette. La **codifica** è il modo in cui un file memorizza le lettere, come UTF-8 o Windows 1252. Quando salvi come .txt, scegli la codifica e i terminatori di riga; il file conserva solo le parole: niente caratteri, immagini o linee di tabella.
- **.html** e **.htm** sono pagine web. JeffWrite legge le parole, i titoli, il grassetto, il corsivo, la sottolineatura, i colori, gli elenchi e le tabelle. I punti e i numeri degli elenchi vengono importati come segni digitati, mentre immagini e collegamenti vengono omessi. Non scarica mai nulla da internet e ignora gli script. Una pagina web non viene mai sovrascritta: **Salva** chiede un nuovo nome e salva un file .docx. Per creare una pagina web, vedi **Salva come pagina web** più avanti.
- **.doc** e **.dot** sono i tipi precedenti di documento e modello. JeffWrite li legge e salva le modifiche come nuovo file .docx.
- **.odt**, **.ott** e **.fodt** sono file OpenDocument. JeffWrite li legge tutti e tre. Salva i file .odt e salva le modifiche a un file .ott o .fodt come nuovo file .odt. Vedi [Aprire e salvare file OpenDocument](open-odt).
- **.rtf** è Rich Text Format. JeffWrite lo legge e lo salva. Vedi [Aprire file RTF](open-rtf).

La pagina **Apri** elenca anche i documenti aperti o salvati di recente. Fai clic su uno per aprirlo. Fai clic con il pulsante destro su un documento per fissarlo in cima all'elenco o per rimuoverlo dall'elenco.

Se un file contiene parti che JeffWrite non può ancora modificare, come il layout di una tabella o un'intestazione, le conserva. Vedi [Benvenuti in JeffWrite](start). Se una parte del file non può essere letta affatto, JeffWrite ti dice cosa ha omesso. In quel caso non sovrascrive il file: **Salva** chiede un nuovo nome, così l'originale conserva ciò che la copia ha perso.

## Salvare un documento

Premi **Ctrl+S** per salvare. La prima volta JeffWrite chiede un nome. **Salva con nome** (F12) salva una copia con un nuovo nome. Scegli **Modello (*.dotx)** per salvare un modello, **Documento con macro (*.docm)** per conservare le macro, **Testo normale (*.txt)** per le sole parole, oppure **Rich Text Format (*.rtf)** per un file leggibile da altri programmi. Un file proveniente da un tipo precedente viene sempre salvato con un nuovo nome, così il vecchio file non viene mai sovrascritto.

## Salvare una copia

Fai clic su **File > Salva una copia**. Scegli un nome. JeffWrite scrive il documento in quel file e tu continui a lavorare sul documento che avevi aperto. Il suo nome e le modifiche non salvate restano invariati. È utile quando vuoi inviare una versione a qualcuno e continuare a scrivere.

## Conservare una copia di backup

Fai clic su **File > Opzioni** e, nella pagina **Generale**, attiva **Crea sempre una copia di backup**. Ogni volta che salvi, JeffWrite copia prima il vecchio file in uno chiamato "Backup di" seguito dal nome del file, nella stessa cartella. Se la copia non può essere creata, JeffWrite chiede se salvare comunque senza di essa. La risposta predefinita è No, a meno che tu non risponda Sì, e in quel caso il file resta com'era. Così puoi tornare all'ultima versione salvata.

## Salvare come modello

Un modello è un documento che usi come punto di partenza. Fai clic su **File > Salva come modello** e digita un nome. Il modello finisce in **I miei modelli**, e il documento su cui stai lavorando non viene modificato. In **Salva con nome** puoi anche scegliere **Modello (*.dotx)** oppure **Modello di testo OpenDocument (*.ott)** per salvare un file modello dove preferisci.

Per iniziare un nuovo documento dal tuo modello, fai clic su **File > Nuovo**. I tuoi modelli sono elencati in **I miei modelli**. Fai clic su uno di essi: si apre un nuovo documento con il testo e gli stili del modello. Per rimuovere un modello dall'elenco, fai clic con il pulsante destro su di esso e scegli **Rimuovi da I miei modelli**.

## Altri modi per aprire un file

Nella pagina **Apri**, fai clic su **Altri modi per aprire**. Puoi anche fare clic con il pulsante destro su un nome nell'elenco dei recenti. Ogni modo richiede un file oppure usa quello su cui hai fatto clic:

- **Apri in sola lettura** apre il file solo per la lettura. Puoi leggere, scorrere, cercare e copiare, ma non modificare nulla. La barra del titolo riporta "Sola lettura". Se premi **Salva**, JeffWrite chiede un nuovo nome, così il file aperto non viene modificato.
- **La barra in alto in un file aperto in sola lettura** indica il motivo, in una frase, e cosa fare dopo. Inizia con **Sola lettura** e include un pulsante **Salva una copia**. La frase è una delle seguenti:
  - "Hai aperto questo file con Apri in sola lettura. Per apportare modifiche, usa Salva una copia."
  - "Questo file proviene da internet o da un altro computer. Se ti fidi, scegli Abilita modifica." La barra include anche un pulsante **Abilita modifica**.
  - "L'autore ha contrassegnato questo file come definitivo. Per apportare modifiche, vai su File, Informazioni e scegli Contrassegna come definitiva."
  - "Questo file è impostato per aprirsi sempre in sola lettura. Per apportare modifiche, vai su File, Informazioni e scegli Si apre sempre in sola lettura."
  - "Questo file è protetto da modifiche. Per apportare modifiche, vai su Revisione, Limita modifiche e scegli Interrompi protezione." Potresti avere bisogno della password.
  - "Questo file non può essere modificato qui. Per apportare modifiche, usa Salva una copia."
- **Apri come copia** apre un nuovo documento con il testo del file. Non ha un file proprio, quindi **Salva** chiede dove collocarlo. Il file aperto non viene mai modificato.
- **Apri in nuova finestra** apre il file in una finestra propria, anche quando la finestra in cui ti trovi è vuota.
- **Apri e ripara** serve per un file .docx o .doc danneggiato, ad esempio uno interrotto durante la copia. Vedi sotto.

## Apri e ripara

A volte un file .docx o .doc è danneggiato: una copia si interrompe a metà, oppure un disco commette errori. Un file .docx è un insieme di parti più piccole, come il testo, gli stili e le immagini. **Apri e ripara** legge ogni parte che riesce a leggere. Una parte interrotta a metà viene conservata fino al punto in cui si è fermata. Una parte che non può essere letta viene omessa. Se l'elenco delle parti o i collegamenti tra di esse sono andati persi, JeffWrite li ricostruisce.

Un file .doc vecchio è un unico contenitore con alcuni flussi di dati al suo interno. Un flusso contiene il testo, un altro la tabella che indica dove si trova ogni porzione di testo e come appare. Se il contenitore è interrotto o le sue liste sono danneggiate, **Apri e ripara** individua quei flussi in base al contenuto e recupera quanto più possibile. Quando gli elenchi che indicano come si susseguono i frammenti sono danneggiati, il programma prende ogni frammento seguendo quello precedente e mostra ciò che trova. Quel testo potrebbe appartenere a una copia più vecchia del documento o a un'altra parte del file, quindi il messaggio indica il paragrafo da cui inizia e ti invita a confrontarlo con un backup, se ne hai uno. Se la supposizione precede il testo, il messaggio dice che l'intero documento è stato ricomposto; se la segue, dice che è stata ricomposta la formattazione. Se le immagini non sono state recuperate completamente, il messaggio lo dice. Se la tabella è andata persa, il testo viene conservato come paragrafi semplici, senza stili, elenchi, tabelle o immagini. Un file .doc protetto da password non può essere riparato.

Il documento riparato si apre come copia con un nome del tipo "Lettera riparata". Un messaggio ti indica cosa è stato conservato fino a un'interruzione e cosa è stato omesso. Il file danneggiato non viene modificato. Salva la copia riparata con un nome proprio e verificala prima di fidarti di essa.

## Recuperare il lavoro non salvato

JeffWrite salva una copia di riserva del lavoro non salvato ogni pochi minuti, come file nella propria cartella. Se il programma si chiude in modo imprevisto, alla riapertura successiva le propone. Fai clic su **File > Apri > Recupera lavoro non salvato** per vederle in seguito. Puoi scegliere quali aprire e salvare ciascuna dove preferisci.

## Iniziare da un modello

**File > Nuovo** mostra il **Documento vuoto** e una serie di modelli inclusi in JeffWrite, raggruppati per tipo: lettere (una lettera personale, una lettera di presentazione e una lettera commerciale), rapporti (un rapporto, un rapporto con pagina di copertina e sommario, e un briefing), un manoscritto, pubblicazioni (un notiziario e un volantino), curricula (uno classico e uno con colonna laterale) e documenti aziendali (una fattura, un ordine del giorno e un verbale di riunione). Passa con il puntatore su un'immagine per vedere a cosa serve il modello. Ogni immagine è la prima pagina del documento che ottieni. Un **modello** è un documento già predisposto, con stili, margini ed esempi di testo. Fai clic su uno e sostituisci gli esempi con il tuo testo. I modelli che hai salvato tu sono elencati in **I miei modelli**.

## Riprendere da dove ti eri fermato

JeffWrite ricorda dove si trovava il cursore quando hai salvato o chiuso un file. La volta successiva che lo apri, il cursore è lì. Premi **Maiusc+F5** per passare ai punti che hai modificato per ultimi. Ogni pressione porta al precedente: gli ultimi tre punti, poi di nuovo il primo.

## Salvare come .odt

Un file .odt non può contenere tutto ciò che può contenere un file .docx. Quando salvi come .odt, JeffWrite elenca prima ciò che andrebbe perso e ti consente di salvare invece un file .docx. Vedi [Informazioni](info).

## Stampare

Premi **Ctrl+P**, oppure fai clic su **File > Stampa**. Scegli una stampante, il numero di copie e le pagine, controlla ciascuna pagina nell'anteprima, quindi fai clic su **Stampa**. Vedi [Stampa](print).

## Creare un PDF

Fai clic su **File > Esporta > Esporta in PDF**. Il PDF riporta titolo, autore, oggetto e parole chiave del documento presi da **File > Informazioni** (con **Includi proprietà documento** attivo), la data di creazione e JeffWrite come programma che l'ha creato; l'autore e un titolo ricavato dal nome del file restano esclusi quando le informazioni personali vengono rimosse. Ciascuno di questi valori viene conservato per intero fino a 4.000 caratteri. Seleziona **Apri il PDF dopo il salvataggio** per aprire il file nel programma PDF del computer al momento del salvataggio. L'opzione è disattivata finché non la selezioni. Se il computer non riesce ad aprire il file, la barra di stato lo segnala (il file viene comunque salvato). Scegli quali pagine includere: tutte, la pagina corrente oppure un intervallo come 1-3, 5 (anche p2s3 e s3 funzionano). Poi scegli come crearlo:

- **Ottimizza per** offre **Standard**, che mantiene le immagini così come sono, e **Dimensione minima**, che riduce ogni immagine a non più di 150 pixel per pollice, così il file è più piccolo. Usa Dimensione minima per un PDF da pubblicare in una pagina web o da inviare via email.
- **Includi proprietà documento** inserisce nel PDF titolo, autore, oggetto e parole chiave del documento.
- **Crea segnalibri dai titoli** trasforma ogni titolo in un **segnalibro**, una voce dell'elenco che un lettore PDF mostra accanto alle pagine. Fai clic su un segnalibro per passare alla sua pagina.
- **Tag della struttura del documento per l'accessibilità** etichetta titoli, paragrafi, elenchi, tabelle (con le relative righe di intestazione) e immagini (con il testo alternativo), e indica la lingua, così uno screen reader legge il PDF nell'ordine corretto.

Infine scegli un nome. Il PDF appare uguale su qualsiasi computer, perché i caratteri vengono incorporati al suo interno. Anche il PDF creato da **Stampa**, quando scegli un file PDF, contiene segnalibri e tag. Quando vengono stampate più pagine su un foglio, ogni segnalibro e ogni collegamento porta al foglio che contiene la sua pagina, e le pagine su un foglio vengono lette nell'ordine in cui sono disposte: da sinistra a destra, poi dall'alto in basso.

## Salvare come pagina web

Fai clic su **File > Esporta** e scegli uno dei due tipi di pagina web. Una **pagina web** è un file che puoi aprire in qualsiasi browser.

- **Salva come pagina web** crea un unico file .html che contiene le parole, il loro aspetto e le immagini. Puoi inviare quel solo file. Vengono conservati il tipo di carattere, la dimensione, il colore, l'evidenziazione, il grassetto, il corsivo, la sottolineatura, l'allineamento e lo spazio intorno ai paragrafi.
- **Salva come pagina web filtrata** crea un piccolo file .html con la sola struttura: titoli, grassetto e corsivo, elenchi, tabelle, collegamenti e immagini. Non contiene caratteri, dimensioni o colori, così potrai assegnarvi in seguito un aspetto tuo.

Entrambi conservano titoli, elenchi puntati e numerati, tabelle con celle unite, collegamenti e immagini. Il testo nascosto, le parole eliminate da una revisione, i commenti, le intestazioni, i piè di pagina e le note vengono omessi. Un collegamento che avvierebbe un programma o eseguirebbe uno script viene salvato come semplice testo.

## Salvare come e-book

Un **e-book** è un libro che leggi su un lettore di e-book, su un telefono o su un tablet. Il file è un **EPUB**. Il testo si adatta a qualsiasi schermo, quindi il lettore può ingrandire o ridurre le lettere.

1. Fai clic su **File > Esporta > Salva come e-book (EPUB)**.
2. Controlla il **Titolo** e l'**Autore**. Inizialmente corrispondono al titolo e all'autore nelle proprietà del documento (**File > Informazioni**). Puoi modificarli solo per questo libro.
3. Attiva **Usa la prima immagine come copertina** se vuoi che la prima immagine del documento sia la copertina. Senza questa opzione, il libro non ha copertina.
4. Fai clic su **OK**, quindi scegli dove salvare il file.

Come viene creato il libro:

- Ogni **Titolo 1** inizia un nuovo capitolo. Il testo prima del primo Titolo 1 costituisce un capitolo a sé.
- Il **sommario** mostra ogni Titolo 1, Titolo 2 e Titolo 3, e il lettore può saltare a ciascuno di essi. I titoli più piccoli sono nel libro ma non nel sommario.
- Immagini e tabelle restano dove le hai collocate. Il testo alternativo di un'immagine la accompagna, così uno screen reader può descrivere ciò che mostra.
- Le note a piè di pagina e le note di chiusura vengono collocate alla fine del capitolo in cui si trovano. Ogni nota contiene un collegamento al punto del testo, e ogni numero nel testo è un collegamento alla sua nota.

Un libro è soggetto a limiti, così che un file danneggiato non possa generarne uno enorme: fino a 500 capitoli, 4.000 righe nel sommario, 1.000 immagini (nessuna oltre 32 MB) e 20.000 note. Ciò che supera un limite resta nell'ultimo capitolo oppure diventa semplice testo, e le tue parole non vengono mai eliminate: un'immagine oltre il limite diventa il suo testo alternativo, e una nota oltre il limite non ha formattazione. Un'immagine che il lettore non può mostrare (un metafile, una bitmap o un TIFF) viene convertita in PNG. Esportare di nuovo lo stesso documento salvato produce lo stesso libro, così il lettore ritrova il punto in cui era arrivato.

## Proteggere un PDF con una password

Nella casella **Esporta in PDF**, fai clic su **Cifra con una password…**. Digita due volte la password. Chiunque apra il PDF dovrà digitarla. La password protegge davvero il file: le pagine sono cifrate con una crittografia robusta (AES-256), e nessuno può leggerle senza di essa.

Puoi anche selezionare **Limita stampa, copia e modifica**, indicare una seconda password e scegliere cosa è consentito. Queste limitazioni sono solo una richiesta. La maggior parte dei lettori PDF le rispetta, ma non impediscono a chi vuole aggirarle di farlo, quindi non contarci per mantenere un file riservato.

Una password dimenticata non può essere recuperata, quindi conservala in un luogo sicuro. La password vale solo per quel PDF e non viene mai salvata. Quando è impostata una password, la casella disattiva **PDF/A**, perché un file PDF/A non può averne una.

## Creare un PDF/A

Nella casella **Esporta in PDF**, seleziona **PDF/A, per la conservazione a lungo termine**. Un file PDF/A (PDF/A-1b) contiene tutti i caratteri che utilizza, indica i suoi colori e segue uno standard pensato per conservare i file per molti anni. Può essere etichettato per gli screen reader, ma non può avere una password.

## Creare un messaggio email

Fai clic su **File > Esporta > Crea un messaggio e-mail** per creare un file di messaggio (.eml). Non viene inviato nulla. Scegli cosa inserire nel messaggio: il documento, il documento come PDF oppure le pagine mostrate come immagini nel messaggio (le prime 30 pagine). Apri il file nel tuo programma di posta, aggiungi il destinatario e invialo. Per un PDF, puoi fare clic su **Cifra con una password…** nella casella; comunica la password alla persona in un altro modo, non nel messaggio.

## Caratteri nel file

Un file .docx può contenere i caratteri con cui è scritto il testo, così il documento appare come lo ha creato il suo autore anche su un computer che non ha quei caratteri. JeffWrite li legge quando apre il file. Vengono usati solo per quel documento, mentre è aperto. Non vengono mai installati sul computer, nessun altro documento o programma li vede, e scompaiono quando chiudi il documento. Un carattere contenuto nel file non viene considerato un carattere mancante.

JeffWrite non usa un carattere la cui licenza del produttore vieta l'incorporamento, un carattere danneggiato, né alcun carattere oltre i primi 64 di un file. In questi casi, il messaggio che vedi all'apertura del file lo indica, e il testo viene mostrato con un carattere simile. Il file conserva i suoi caratteri come erano al momento del salvataggio.

Per inserire nei file che salvi i caratteri usati dal testo, fai clic su **File > Opzioni**, apri la pagina **Salva** e attiva **Salva i caratteri nel file**. All'inizio è disattivata. JeffWrite inserisce quindi i caratteri che lo accompagnano e che il testo utilizza, in ciascuno stile usato dal documento, quando salva un file .docx. Non inserisce mai un carattere la cui licenza non lo consente, e quando ne omette uno, il messaggio dopo il salvataggio ne indica il nome. Il file diventa più grande, e in un file possono entrare al massimo 64 caratteri e 256 MB.

## Vedi anche

- [Benvenuti in JeffWrite](start)
- [Stampa](print)
- [Usare JeffWrite con la tastiera](keyboard)
