# Note, commenti e collegamenti
<!-- keywords: rimuovi collegamenti ipertestuali, rimuovi aspetto collegamento, sposta nota, ridimensiona nota, dimensioni nota, casella nota, ripristina dimensione nota, tastiera, lingua, lingua di correzione, imposta lingua, non controllare ortografia, traduci, traduzione, libretranslate, riquadro commenti, nuovo commento, rispondi, risolvi, riapri, discussione, commento precedente, commento successivo, mostra commenti, converti note in commenti, converti commenti in note, ortografia, controllo ortografia, errore di ortografia, F7, ignora tutto, cambia tutto, aggiungi al dizionario, thesaurus, sinonimi, elenco di parole, nota, note, commento, commenti, passaggio del puntatore, segno rosso, angolo, nuova nota, modifica nota, elimina nota, mostra nota, nascondi nota, mostra tutte le note, collegamento, collegamenti, collegamento ipertestuale, indirizzo, pagina web, e-mail, posizione in questa cartella di lavoro, Ctrl+K, Ctrl+clic, descrizione comando, apri collegamento, rimuovi collegamento, conversazione, statistiche cartella di lavoro, conta, celle, formule, grafici, tabelle pivot, accessibilità, testo alternativo, celle unite, file recenti -->

## Note

Una **nota** è poche parole associate a una cella. Una cella che ne ha una mostra un piccolo segno rosso nell'angolo in alto a destra. Posizionando il puntatore sulla cella, la nota compare accanto a essa; quando si sposta il puntatore, la nota scompare.

Per inserire una nota su una cella, selezionarla e usare **Revisione > Nuova nota** (oppure premere **Maiusc+F2**). Digitare le parole e fare clic su **OK**. Su una cella che ha già una nota, lo stesso comando riporta **Modifica nota**. Svuotare il testo elimina la nota.

- **Elimina nota** rimuove le note delle celle selezionate.
- **Mostra o nascondi nota** mantiene sempre visibile la nota delle celle selezionate sul foglio, in una casella accanto a ciascuna cella, oppure la rimette via.
- **Mostra tutte le note** fa lo stesso per ogni nota del foglio; lo stesso pulsante riporta poi **Nascondi tutte le note**.
- **Nota precedente** e **Nota successiva** passano da una cella con nota alla successiva.
- **Sposta o ridimensiona nota** sposta o ridimensiona con la tastiera la casella di una nota visualizzata. Selezionare la cella e usare il comando (**Revisione > Note**, oppure fare clic destro sulla cella). Poi i **tasti freccia** spostano la casella di 10 pixel, **Maiusc con una freccia** la rende più larga, più stretta, più alta o più bassa di 10 pixel, e **Ctrl** (**Opzione** su un Mac) riduce il passo a 1 pixel; le combinazioni con Alt o Meta (o Comando su un Mac) non fanno nulla in questo frattempo, e qualsiasi altro comando, un cambio di foglio, un Annulla o un Ripeti fanno perdere la casella. **Invio** mantiene la casella dove si trova, come un unico passaggio annullabile, e **Esc** annulla l'operazione. Un lettore di schermo comunica la posizione della casella dopo ogni tasto, in pixel con zoom al 100% (quanto si trova a destra e in basso rispetto all'angolo superiore sinistro della cella, e quanto è larga e alta la casella), e lo comunica quando si rilascia un tasto tenuto premuto, non a ogni ripetizione; annuncia anche quando la casella viene mantenuta o abbandonata. Una casella è al massimo larga 640 pixel e alta 480, e inizia entro 1.000 pixel dalla sua cella, come quando la si trascina. Trascinare la casella e i suoi otto quadratini con il puntatore produce lo stesso risultato.
- **Ripristina dimensione nota** riporta la casella della nota alle impostazioni predefinite: accanto alla cella, con la dimensione necessaria al testo.

Ognuno di questi comandi è un unico passaggio annullabile. Una nota segue la propria cella quando si inseriscono o eliminano righe o colonne, e quando le celle vengono ordinate. **Cancella tutto** elimina le note e i commenti dalle celle che cancella.

Una cella può anche contenere una conversazione di **commenti**, con risposte. Vedere la parte successiva.

Le note possono essere salvate in una cartella di lavoro .xlsx, in una cartella di lavoro .ods e in una cartella di lavoro .xls. Una cartella di lavoro aperta da un file .ods o .xls mostra le sue note, e si possono aggiungere, modificare, spostare ed eliminare come in una cartella .xlsx. La data di una nota .ods non viene conservata al salvataggio di JeffCrunch. Una conversazione di commenti salvata come file .ods o .xls diventa una nota semplice con le sue parole, e resta una nota semplice quando quel file viene aperto. Un file .xls conserva la distanza di una casella dalla cella in una dimensione fissa, quindi una casella collocata molto a destra in una cella larga può spostarsi leggermente. Una cartella di lavoro aperta da un file di testo non riceve note.

## Commenti

Un **commento** è come una nota, ma avvia una **discussione**: le persone possono rispondere, e una di esse può contrassegnare la discussione come **risolta** quando la domanda ha ricevuto risposta. Ogni commento mostra chi lo ha scritto e quando. Una cella con una discussione ha lo stesso segno rosso di una cella con una nota. Posizionando il puntatore sulla cella si legge l'intera discussione, con ogni risposta rientrata sotto il commento a cui risponde. Una discussione risolta inizia con la parola **Risolto**.

Nella scheda **Revisione**, nel gruppo **Commenti**:

- **Nuovo commento** (**Ctrl+Maiusc+F2**) avvia una discussione sulla cella selezionata. Digitare le parole e fare clic su **OK**. Funziona su una cella che non ha note né commenti.
- **Rispondi** aggiunge il proprio testo alla discussione sulla cella selezionata.
- **Risolvi discussione** contrassegna la discussione come conclusa. Lo stesso pulsante riporta poi **Riapri discussione**, che la riapre.
- **Elimina commento** rimuove le discussioni delle celle selezionate.
- **Commento precedente** e **Commento successivo** passano da una cella con discussione alla successiva.
- **Mostra commenti** apre il riquadro **Commenti** accanto al foglio. Elenca ogni discussione del foglio come scheda: la cella, ogni commento con autore e ora, e i pulsanti **Rispondi**, **Risolvi** o **Riapri**, ed **Elimina**. **Vai a** porta alla cella. Il riquadro segue ogni modifica, anche quella annullata.
- **Converti note in commenti** trasforma ogni nota semplice del foglio in una discussione di un solo commento. **Converti commenti in note** riporta ogni discussione a una nota. Una nota non ha risposte, quindi i commenti di una discussione diventano un'unica nota con tutte le loro parole, e JeffCrunch chiede conferma prima di farlo per una discussione che ha risposte.

Ognuno di questi comandi è un unico passaggio annullabile.

I programmi che non sanno mostrare le discussioni visualizzano al loro posto una nota semplice. JeffCrunch conserva quella nota, con le parole della discussione, a ogni salvataggio. Discussioni, risposte e autori restano com'erano quando si salva e si riapre la cartella di lavoro. Una discussione con più di 500 commenti viene mostrata e conservata, ma JeffCrunch non vi aggiunge nulla e non la modifica.

I commenti vengono salvati in una cartella di lavoro .xlsx. Una cartella di lavoro aperta da un tipo di file più vecchio, o da un file di testo, conserva i propri commenti solo dopo averla salvata come cartella di lavoro .xlsx.

## Collegamenti

Un **collegamento** porta da qualche parte quando lo si segue: a una pagina web, a un file, a un indirizzo e-mail, oppure a una posizione in questa cartella di lavoro (una cella, più celle o un nome).

Per inserire un collegamento su una cella, selezionarla e usare **Inserisci > Collegamento** (oppure premere **Ctrl+K**). Scegliere dove porta, digitare l'indirizzo o la posizione (oppure scegliere uno dei file aperti di recente da **Oppure un file recente**) e, se si desidera, il testo che la cella deve mostrare e una **descrizione comando**. Su una cella che ha già un collegamento, lo stesso comando riporta **Modifica collegamento**. **Rimuovi collegamento** elimina i collegamenti delle celle selezionate. **Rimuovi collegamenti ipertestuali** (nel menu **Cancella** della scheda Home, e nel menu di scelta rapida di una cella con collegamento) elimina i collegamenti e anche l'aspetto che un collegamento dà alla cella, il colore blu e la sottolineatura, così che non appaia più come collegamento. Tutto il resto della cella resta com'era: il riempimento, il formato numero, i bordi, l'allineamento e il carattere proprio. Una cella colorata di blu e sottolineata a mano, senza lo stile Collegamento ipertestuale, conserva quell'aspetto. Entrambi sono un unico passaggio annullabile, e un foglio protetto che non consente i collegamenti li rifiuta. I collegamenti e il loro aspetto vengono salvati con la cartella di lavoro, in ogni formato che supporta i collegamenti.

Posizionando il puntatore su una cella con collegamento si vede dove porta. Per seguirlo, tenere premuto **Ctrl** e fare clic sulla cella, oppure selezionare la cella e usare **Apri collegamento** dal menu di scelta rapida. Un semplice clic seleziona soltanto la cella.

JeffCrunch non apre mai nulla da solo. Una pagina web o un indirizzo e-mail si aprono nel programma abituale quando si segue il collegamento. Un collegamento a un file, o a un altro tipo di indirizzo, chiede prima conferma. Un collegamento che avvierebbe uno script non viene mai aperto.

Un collegamento segue la propria cella quando si inseriscono o eliminano righe o colonne, e quando le celle vengono ordinate, e viene salvato con la cartella di lavoro.

## Statistiche cartella di lavoro

**Statistiche cartella di lavoro** (scheda **Revisione**) conta ciò che la cartella di lavoro contiene: quanti **Fogli** ha, quante **Celle con dati** (celle che contengono un numero, un testo o una formula), quante **Formule**, quanti **Grafici** e quante **Tabelle pivot**. I fogli eliminati non vengono conteggiati. Gli stessi numeri si trovano nella pagina **Info** della scheda **File**.

## Ortografia

**Ortografia** (scheda **Revisione**, oppure **F7**) controlla le parole nelle celle di testo, una parola sbagliata alla volta. Se sono selezionate più celle, controlla solo quelle. Altrimenti controlla l'intero foglio. Non esamina formule, numeri o date.

La finestra mostra la parola che non è nel dizionario, una casella **Cambia in** con la proposta migliore e un elenco di altri suggerimenti. Scegliere un suggerimento oppure digitare la propria parola, poi scegliere:

- **Cambia** sostituisce la parola sbagliata con la nuova in quella cella. Ogni modifica è un unico passaggio annullabile.
- **Cambia tutto** sostituisce la stessa parola con la nuova in ogni cella controllata, come un unico passaggio annullabile.
- **Ignora** lascia la parola com'è questa volta. **Ignora tutto** la lascia com'è ovunque fino alla chiusura di JeffCrunch.
- **Aggiungi** inserisce la parola nel proprio dizionario, così non viene più segnalata. Il dizionario è condiviso con le altre app di JeffOffice.

**File > Opzioni > Strumenti di correzione** stabilisce se vengono controllate le parole scritte in maiuscolo e quelle che contengono numeri. JeffCrunch controlla nella lingua in cui viene visualizzato, se ha un dizionario per quella lingua, e altrimenti in inglese americano.

Mentre si digita in una cella, una parola che non è nel dizionario viene sottolineata con una linea rossa ondulata. Fare clic destro sulla parola per scegliere una correzione, oppure **Ignora tutto** o **Aggiungi al dizionario**. Le celle della griglia non sono sottolineate, e una voce che inizia con il segno di uguale non viene mai controllata. Per vedere, modificare, importare o esportare l'elenco delle parole aggiunte, e per elencare le parole che vengono sempre segnalate come errate, fare clic su **File > Opzioni > Strumenti di correzione > Dizionario personalizzato**. Gli elenchi sono gli stessi in ogni app di JeffOffice.

## Impostare la lingua di alcune celle

Il controllo ortografia verifica ogni cella nella propria lingua. Per cambiarla, selezionare le celle e fare clic su **Imposta lingua di correzione** nel gruppo **Lingua** della scheda **Revisione**. Scegliere la lingua nell'elenco, poi fare clic su **OK**. Una cella non contrassegnata viene controllata nella lingua dell'intera cartella di lavoro, se ne è stata impostata una, e altrimenti nella lingua impostata in **File > Opzioni**.

Per impostare in una volta la lingua dell'intera cartella di lavoro, selezionare **Usa per l'intera cartella di lavoro** in quella casella prima di fare clic su **OK**. Una cella che ha una lingua propria la conserva. **Annulla** riporta indietro la scelta. **Non controllare ortografia** non è offerto insieme a questa opzione, perché quel contrassegno serve per le celle selezionate.

Un foglio di calcolo OpenDocument (.ods) conserva la lingua di ogni cella e dell'intera cartella di lavoro. Anche una cartella di lavoro .xlsx le conserva, in una parte che gli altri programmi ignorano. Un file .xls non ha uno spazio per queste informazioni, e un file .csv non contiene formati, quindi una copia in uno di questi formati non conserva la lingua. Il messaggio di salvataggio e **Verifica compatibilità** lo segnalano.

## Escludere alcune celle dal controllo

Alcuni testi non devono essere controllati: un codice, un nome o una riga in una lingua inventata. Selezionare le celle e fare clic su **Non controllare ortografia** nel gruppo **Lingua**. **Ortografia** e le linee rosse ondulate nella cella le saltano. Fare di nuovo clic sul pulsante per controllare nuovamente le celle. Un file .ods e una cartella di lavoro .xlsx conservano questo contrassegno. Un file .xls no.

## Traduci testo

1. Selezionare le celle, oppure alcune delle parole che si stanno digitando in una cella. Il testo delle celle selezionate viene inviato una riga alla volta.
2. Fare clic su **Traduci** nel gruppo **Lingua**.
3. Scegliere la lingua in cui tradurre.
4. Fare clic su **OK**.

Il browser web si apre quindi su un servizio di traduzione chiamato LibreTranslate, con il testo già inserito. Non viene inviato nulla finché non si fa clic su **OK**. È possibile cambiare l'indirizzo del servizio nella casella, per esempio con uno che si gestisce da sé. Vengono usati solo indirizzi web sicuri (https), e indirizzi http per questo computer. Vengono inviati al massimo 5.000 caratteri.

## Thesaurus

**Thesaurus** (scheda **Revisione**, oppure **Maiusc+F7**) trova parole che hanno quasi lo stesso significato di una parola in una cella. Cerca la prima parola del testo nella cella in cui ci si trova. Digitare un'altra parola in **Cerca** e premere **Invio** per cercare quella. Scegliere una parola nell'elenco e fare clic su **Sostituisci**, oppure fare doppio clic su di essa. La parola nella cella viene sostituita, e una prima lettera maiuscola resta maiuscola. **Cerca** cerca la parola scelta, per seguire una catena di significati. L'elenco di parole funziona in inglese.

## Verifica accessibilità

**Verifica accessibilità** (scheda **Revisione**) apre una piccola finestra che elenca ciò che nella cartella di lavoro è difficile da usare per alcuni lettori, oppure difficile da far leggere a un lettore di schermo (un programma che legge ad alta voce lo schermo). Ogni riga inizia con **Errore**, **Avviso** o **Suggerimento**. Fare clic su una riga per andare alla cella.

Cerca:

- Un grafico o un'immagine senza **testo alternativo** (le parole che dicono che cosa mostra). Questo è un errore.
- Una tabella senza riga di intestazione, quindi con colonne senza nome. Questo è un errore.
- **Celle unite**, difficili da attraversare con la tastiera. Questo è un avviso.
- Testo difficile da leggere sul colore di sfondo, come il testo grigio chiaro su bianco. JeffCrunch misura quanto il testo risalta sul riempimento. Il testo piccolo richiede un rapporto di almeno 4,5 a 1, e il testo grande (18 punti, oppure 14 punti in grassetto) richiede 3 a 1. Indica la prima cella di ogni combinazione di carattere e riempimento. Questo è un avviso.
- Un foglio che conserva ancora il nome assegnato, come Foglio1. Questo è un suggerimento.

Premere **Verifica di nuovo** dopo aver apportato modifiche.
