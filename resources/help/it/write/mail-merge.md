# Stampa unione, buste ed etichette
<!-- keywords: stampa unione, unione, mailings, destinatari, elenco indirizzi, lettera tipo, etichette, buste, campo unione, blocco di indirizzi, formula di apertura, regole, se allora altrimenti, salta record, record successivo, anteprima risultati, avvia stampa unione, directory, messaggi di posta elettronica, csv, xlsx, ods, vcard, lettere, lettera, indirizzi, elenco, stampa unione, busta, unione, campi di unione, rubrica, cella -->

Una **stampa unione** crea molte copie di una stessa lettera, ciascuna con i dati di una persona diversa. Si scrive la lettera una sola volta. I dati delle persone si conservano in un **elenco**. JeffWrite inserisce nome e indirizzo della prima persona nella prima copia, quelli della seconda nella seconda copia, e così via.

Gli strumenti si trovano nella scheda **Lettere**. Per una procedura guidata, fare clic su **Lettere > Avvia stampa unione > Procedura guidata passo passo per stampa unione**.

## Scegliere che cosa creare

Fare clic su **Lettere > Avvia stampa unione** e scegliere una voce:

- **Lettere**: una copia della pagina per ogni persona. Ogni copia inizia su una nuova pagina.
- **Messaggi di posta elettronica**: un messaggio per ogni persona. Vedere "Inviare i messaggi di posta elettronica" più avanti.
- **Buste** ed **Etichette**: una pagina preparata per questi formati. Vedere le sezioni seguenti.
- **Directory**: un unico elenco di tutte le persone, senza interruzioni di pagina tra una persona e l'altra. Utile per un elenco telefonico o un catalogo.
- **Rimuovi tipo di unione** riporta il documento a un normale documento.

JeffWrite conserva nel file, al salvataggio, il tipo di unione e il nome dell'elenco. Riaprendo il file, l'unione è ancora presente.

## Scegliere i destinatari

Un **destinatario** è una persona che riceve una copia. Fare clic su **Lettere > Seleziona destinatari**:

- **Digita un nuovo elenco**: digitare le persone nella finestra che si apre. Fare clic su **Nuova voce** per ciascuna. JeffWrite propone poi di salvare l'elenco come file .csv.
- **Usa un elenco esistente**: scegliere un file che è già un elenco. Può essere un file .csv o un file di testo con tabulazioni (una riga per ogni persona, e la prima riga contiene i nomi delle colonne), un foglio di calcolo (.xlsx, .xls o .ods, da JeffCrunch o da un altro programma) o un file di contatti (.vcf).
- **Seleziona dai contatti**: scegliere un file di contatti (.vcf). La maggior parte delle rubriche e dei telefoni può salvare i contatti in questo formato.

Quindi fare clic su **Lettere > Modifica elenco destinatari** per controllare l'elenco:

- Deselezionare una riga per escludere quella persona.
- Fare clic su un'intestazione di colonna per ordinare.
- Digitare in **Filtra destinatari** per mostrare solo le righe che contengono le parole indicate.
- **Distingui i destinatari in base a** sceglie la colonna che distingue una persona dall'altra, come un indirizzo e-mail. Quando si riapre il documento e l'elenco viene letto di nuovo, le persone deselezionate restano escluse, anche se l'elenco ha un ordine diverso o nuove persone. Con **Posizione nell'elenco**, le persone sono ricordate dal numero della loro riga nel file dell'elenco, anche se in questa finestra le righe sono state ordinate o filtrate. Se l'elenco è cambiato al punto che questo non è più valido, JeffWrite lo segnala e include tutti quelli che non è riuscito ad associare. Il documento conserva una forma codificata di ogni indirizzo, non l'indirizzo stesso, ma chi possiede il documento e indovina un indirizzo può comunque verificare la propria ipotesi. **Ispeziona documento** (File > Informazioni) elimina la registrazione di chi è stato escluso.
- **Trova duplicati** deseleziona le ripetizioni.
- **Convalida indirizzi** colora le righe senza indirizzo o con un codice di avviamento postale che sembra errato.

## Inserire i dati nella lettera

Un **campo unione** è un segnaposto. Mostra il nome di una colonna tra doppie virgolette a sinistra e a destra, come «Nome». In ogni copia viene sostituito con il dato di quella persona.

Fare clic nel punto in cui deve comparire il dato, quindi usare **Lettere > Scrivi e inserisci campi**:

- **Inserisci campo unione** elenca le colonne dell'elenco. Sceglierne una.
  - **Codice a barre da campo**, nello stesso elenco, inserisce un codice a barre il cui valore è una colonna, come un numero di articolo o l'ISBN a 13 cifre di un libro. Scegliere la colonna, quindi il tipo e l'aspetto nella finestra **Inserisci codice a barre** (ciò che si digita lì è solo un esempio). La finestra offre solo ciò che un campo può contenere: il tipo, le dimensioni, l'altezza delle barre, le cifre e il livello QR. Non propone il prezzo di un libro, un codice aggiuntivo, una cifra di controllo né lo sfondo chiaro, che un campo non può indicare; l'ISBN di un libro è un EAN-13. Nel documento il campo appare come codice a barre, con un esempio del tipo finché non si esegue l'unione; per cambiare tipo o aspetto, fare doppio clic oppure fare clic destro e scegliere **Modifica codice a barre**. Durante l'unione, la copia di ogni persona riceve un codice a barre con il valore di quella persona, disegnato come immagine nella riga, quindi viene stampato e salvato in PDF come qualsiasi immagine. Il valore è solo un dato: virgolette o barre rovesciate al suo interno non cambiano nulla. Se un valore è vuoto, non viene creato alcun codice a barre. Se un codice non può contenere il valore (una lettera in un EAN-13, o più di 500 caratteri in Code 128), la copia mostra al suo posto un breve messaggio tra parentesi quadre, e le altre copie non vengono interessate. Una stampa unione crea al massimo 2.000 codici a barre, contando anche i valori che non possono essere rappresentati; se viene segnalato che sono troppi, unire meno persone. In un file `.docx` salvato, il campo è un campo DISPLAYBARCODE con la colonna al suo interno, quindi viene conservato al salvataggio e alla riapertura del file. Un campo con un valore digitato direttamente, o di un tipo che JeffWrite non disegna (UPC-E, per esempio), resta invariato. Nelle unioni per posta elettronica il valore viene inserito come testo.
- **Blocco di indirizzi** inserisce un intero indirizzo postale: nome, azienda, via e città. Scegliere le righe desiderate. Una riga senza contenuto viene omessa. È anche possibile indicare un paese da omettere, ad esempio il proprio. **Anteprima** mostra l'indirizzo della prima persona.
- **Formula di apertura** inserisce una riga come "Gentile Dott. Fenwick,". Si scelgono le parole. La prima scelta, "Gentile Dott. Fenwick,", usa il titolo della persona. Se una persona non ha un titolo, usa nome e cognome, come in "Gentile Nora Pell,". Se una persona non ha un nome, la formula dice altro, come "Gentile Signore o Signora,", che è possibile modificare.
- **Associa campi** indica al blocco di indirizzi e alla formula di apertura quale colonna contiene ciascuna parte, quando i nomi delle colonne non sono quelli usuali.

## Regole

Una **regola** rende diversa una copia per alcune persone. Fare clic su **Regole** e scegliere:

- **Se…Allora…Altrimenti**: mostra un testo quando una colonna ha un valore, e un altro testo quando non ce l'ha. Ad esempio, se Provincia è "MI", scrivere "Benvenuti a casa".
- **Salta record se**: esclude una persona quando una colonna soddisfa una condizione impostata, ad esempio quando il cognome è vuoto.
- **Record successivo** e **Record successivo se**: usano i dati della persona successiva nello stesso punto. Le etichette usano questa regola per mettere una persona diversa su ogni etichetta.
- **Numero record unione** inserisce il numero della riga della persona nell'elenco. **Numero sequenza unione** conta le copie create finora.
- **Chiedi** e **Campo da compilare**: chiedono una risposta alla fine dell'unione. Chiedi conserva la risposta con un nome. Campo da compilare inserisce la risposta nel testo.
- **Imposta segnalibro**: assegna a un nome un valore. Un riferimento incrociato al nome mostra il valore.

## Visualizzare l'anteprima dei risultati

Fare clic su **Lettere > Anteprima risultati**. Si apre un riquadro che mostra la pagina per una persona. Usare **Primo record**, **Record precedente**, **Record successivo** e **Ultimo record** per scorrere le persone, oppure digitare un numero. **Trova destinatario** salta alla persona successiva che ha le parole indicate in un dato.

**Evidenzia campi unione** ombreggia in grigio i campi unione nella pagina, per vedere dove si trovano. Gli altri campi, come i numeri di pagina, non vengono ombreggiati. L'ombreggiatura è visibile sullo schermo e non viene mai stampata.

Il documento originale non viene modificato. **Verifica errori** segnala quando l'elenco non ha una colonna per un campo, oppure quando nessuno è incluso.

## Completare l'unione

Fare clic su **Lettere > Completa e unisci**:

- **Modifica documenti singoli** crea un nuovo documento con la copia di ogni persona. Si può modificarlo prima di stampare.
- **Stampa documenti** crea tale documento e apre la pagina **Stampa**.
- **Salva come PDF** salva tutte le copie in un unico file PDF.
- **Invia messaggi di posta elettronica** crea un file di messaggio .eml per ogni persona, in una cartella scelta. Scegliere la colonna che contiene gli indirizzi e-mail, quindi digitare un oggetto. JeffWrite non invia i messaggi: aprire i file con il proprio programma di posta.
- **Salva ciascuno come file** crea un file per ogni persona, in una cartella scelta, in formato .docx o PDF. Assegnare ai file nomi con colonne tra parentesi graffe, ad esempio {Cognome}, {Nome}; un nome usato due volte riceve un numero. Una finestra mostra i primi nomi e quanti file verranno creati. Viene chiesta conferma oltre 200 file, e una volta se nella cartella esistono già file con gli stessi nomi. Fare clic su **Annulla** per interrompere tra un file e l'altro: i file già creati restano; chiudere la finestra produce lo stesso effetto. Un file che è un collegamento a un altro file viene sostituito da un nuovo file, mentre il file a cui puntava non viene toccato. I file contengono la lettera di una sola persona: non contengono l'elenco, la sua posizione né chi è stato escluso. Una stampa unione crea al massimo 100.000 file.

Le persone deselezionate nell'elenco vengono escluse.

Un file di messaggio viene creato solo per una persona il cui indirizzo è un unico indirizzo e-mail. Se un indirizzo ne contiene due (separati da virgola o punto e virgola), include un nome oppure non ha un dominio, quella persona non riceve alcun messaggio e JeffWrite indica quante sono. Un oggetto lungo viene salvato in più parti, che i programmi di posta ricompongono.

Durante l'unione compare una finestra di avanzamento, e **Annulla** la interrompe. Se una regola pone una domanda (Chiedi o Campo da compilare), viene chiesta ciascuna domanda diversa una sola volta, fino a 20. Dopo di che, le altre usano le risposte predefinite. Se si annulla una domanda, l'intera unione si interrompe. L'unione si ferma, segnalandolo, se dovesse produrre più di 10.000 pagine, così un documento molto lungo con un elenco molto lungo non richiede ore. In questo caso unire una parte dell'elenco alla volta.

## Buste

Fare clic su **Lettere > Buste**. Digitare l'indirizzo del destinatario e il proprio indirizzo di mittente, quindi scegliere il formato della busta dall'elenco. I formati sono indicati con la larghezza e l'altezza. Fare clic su **Aggiungi al documento** per inserire la busta in una pagina propria all'inizio del documento, oppure su **Stampa** per stamparla. La pagina è larga quanto il lato lungo della busta, che è il modo in cui la maggior parte delle stampanti accetta le buste.

Sotto i formati, indicare come la busta entra nella stampante. **Bordo di alimentazione** è il bordo che entra per primo, **Posizione nel vassoio** è dove si appoggia (contro il lato sinistro, al centro o contro il lato destro), e **Faccia** è il lato rivolto verso l'alto. Per il lato corto che entra per primo, **Ruota la pagina in senso orario** sceglie il verso di rotazione della pagina. L'immagine accanto alle scelte mostra il vassoio dall'alto, la busta al suo interno e una freccia per il verso di ingresso. Alla stampa la pagina viene ruotata di conseguenza: con il lato lungo che entra per primo, la pagina viene stampata come è disposta (capovolta se entra a faccia in giù); con il lato corto che entra per primo, viene stampata di lato. La posizione della busta nel vassoio modifica solo l'immagine, come promemoria: regolare a mano le guide del vassoio della stampante. A faccia in giù la pagina ruota di mezzo giro in più, quindi stampare una busta di prova per verificare da che parte esce l'indirizzo. La scelta viene conservata per la busta successiva, e una busta aggiunta a un documento la mantiene nei file .docx e .odt. Un file .rtf non può contenerla: JeffWrite lo segnala al salvataggio. La schermata di stampa mostra la busta ruotata come uscirà, e indica quando la rotazione non viene applicata perché le pagine condividono un foglio, sono scalate su un formato carta, sono ruotate o sono in un formato a libretto. L'esportazione in PDF non ruota la busta, perché un PDF serve per la lettura a schermo: per ottenere la pagina ruotata usare **Stampa** e scegliere un file. Ogni busta viene ruotata secondo la scelta fatta per essa, quindi un documento può contenere buste alimentate in modi diversi.

Per creare buste per un'unione, fare clic su **Avvia stampa unione > Buste**. Ogni busta contiene un blocco di indirizzi.

## Etichette

Fare clic su **Lettere > Etichette**. Digitare l'indirizzo e scegliere il foglio dall'elenco. Un foglio è identificato dal numero di etichette che contiene e dalle dimensioni di ciascuna. Se il foglio non è nell'elenco, scegliere **Foglio personalizzato** e digitare le misure: quante etichette ci sono in larghezza e in altezza, le dimensioni di una singola etichetta, lo spazio sopra e a lato della prima etichetta, e la distanza tra un'etichetta e l'altra.

- **Pagina intera della stessa etichetta** inserisce lo stesso indirizzo su ogni etichetta del foglio.
- **Singola etichetta** inserisce l'indirizzo su una sola etichetta, così è possibile usare un foglio già parzialmente utilizzato. Indicare la riga e la colonna.

Fare clic su **Nuovo documento** per creare un documento che si può visualizzare e modificare, oppure su **Stampa** per stamparlo.

Per creare etichette per un'unione, fare clic su **Avvia stampa unione > Etichette**. La prima etichetta contiene un blocco di indirizzi, e ogni altra etichetta inizia con una regola **Record successivo**. Se si modifica la prima etichetta, fare clic su **Aggiorna etichette** per copiare la modifica su tutte le altre.

## Che cosa contiene il file

Il tipo di unione, il nome e la posizione dell'elenco, l'oggetto e la colonna degli indirizzi e-mail vengono salvati nel file .docx. Viene salvato anche l'elenco delle persone deselezionate, sotto forma di brevi codici della colonna scelta, non come nomi o indirizzi (solo un file .docx conserva questa informazione; **Verifica compatibilità** lo segnala per gli altri formati). Anche le scelte di Associa campi vengono salvate. Un elenco viene riletto ogni volta dal proprio file. Se il file non si trova più nella posizione originale, JeffWrite cerca accanto al documento e, se non lo trova, chiede di sceglierlo.

Un elenco può avere fino a 1.000 colonne e 4.000.000 di celle in totale, e una stampa unione usa le prime 100.000 persone. Se un file ne contiene di più, JeffWrite usa ciò che rientra nel limite e lo segnala. Le righe vuote vengono escluse dall'elenco.

## Vedi anche

- [Usare i campi](fields)
- [Stampare](print)
- [Creare e modificare tabelle](tables)
