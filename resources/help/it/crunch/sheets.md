# Lavorare con i fogli
<!-- keywords: foglio, fogli, scheda, schede, aggiungi, inserisci, nuovo foglio, elimina, rimuovi, rinomina, nome, sposta, copia, duplica, riordina, trascina, nascondi, scopri, mostra, colore scheda, colore, seleziona più fogli, Maiusc+F11, #RIF!, riferimento 3D, Sposta o copia -->

Una cartella di lavoro è composta da **fogli**, e le **schede** in fondo alla finestra ne indicano i nomi. Fai clic su una scheda per visualizzare quel foglio. Ogni modifica descritta qui è un singolo passaggio che puoi annullare e viene salvata nella cartella di lavoro.

## Aggiungere un foglio

- Fai clic sul pulsante **+** dopo l'ultima scheda per aggiungere un foglio alla fine.
- Premi **Maiusc+F11**, oppure usa **Home > Inserisci > Inserisci foglio**, per aggiungere un foglio prima di quello che stai visualizzando.

Il nuovo foglio è vuoto, ha il primo nome libero (Foglio4, Foglio5 e così via) e si apre subito. Una cartella di lavoro può contenere fino a 1.000 fogli; oltre questo limite JeffCrunch lo segnala e non ne aggiunge altri, perché un file con un numero superiore non è uno che JeffCrunch apre.

## Rinominare un foglio

**Fai doppio clic** sulla scheda, digita il nuovo nome e premi **Invio** (**Esc** annulla l'operazione). Puoi anche usare **Home > Formato > Rinomina foglio**.

Un nome può contenere fino a 31 caratteri. Non può essere vuoto, non può contenere nessuno dei caratteri **: \ / ? * [ ]**, non può iniziare o terminare con un apostrofo e non può coincidere con il nome di un altro foglio (le maiuscole non fanno differenza). Il nome "History" è riservato al programma. Se il nome viene rifiutato, JeffCrunch ne indica il motivo e il foglio conserva il nome precedente.

Ogni formula che cita il foglio segue il nuovo nome. Esempio: **=Budget!B2** diventa **='Q1 Budget'!B2** quando rinomini Budget in Q1 Budget. Anche i nomi che puntano al foglio, le regole della formattazione condizionale e della convalida e i grafici seguono il nuovo nome.

## Eliminare un foglio

Fai clic con il pulsante destro sulla scheda e scegli **Elimina foglio**, oppure usa **Home > Elimina > Elimina foglio**. Se il foglio contiene dei dati, JeffCrunch chiede prima conferma. Le formule presenti in altri fogli che leggono il foglio eliminato mostrano **#RIF!**, che indica che i dati letti non esistono più. **Annulla** riporta il foglio e quelle formule.

Una cartella di lavoro conserva sempre almeno un foglio visibile.

## Spostare o copiare un foglio

- **Trascina** una scheda in una nuova posizione per spostare il foglio.
- Oppure usa **Home > Formato > Sposta o copia foglio**. Scegli il foglio davanti al quale collocare quello selezionato (oppure **(dopo l'ultimo foglio)**) e spunta **Copia questi fogli, lasciando gli originali dove sono** per copiarlo invece di spostarlo. Una copia viene chiamata come **Budget (2)** e si apre.

Le formule continuano a leggere i fogli che leggevano, ovunque si trovino. Una copia ha le stesse celle, formule, formati e dimensioni del foglio di origine. Un riferimento senza nome di foglio (ad esempio **A1**) legge la cella della copia; un riferimento che cita un foglio (ad esempio **Foglio1!A1**) continua a citare quel foglio, anche se è il foglio da cui è stata creata la copia.

Una copia mantiene anche la protezione, il filtro, i collegamenti, l'impostazione di pagina e le interruzioni di pagina, i gruppi di righe e colonne e l'aspetto delle barre dati dell'originale; i collegamenti seguono le righe inserite o eliminate, nell'originale prima della copia e nella copia dopo di essa. Non vengono copiati immagini, grafici, note, tabelle pivot, sparkline e nomi che appartengono solo all'originale, perché JeffCrunch non li copia ancora; in questo caso lo indica. Un foglio che contiene tabelle viene copiato insieme a copie di esse (ciascuna con un nome, un identificativo e una parte propria, e le formule della copia citano le proprie tabelle). Eliminare un foglio elimina anche le sue tabelle; una formula in un altro foglio che ne citava una mostra quindi **#RIF!**, e **Annulla** la ripristina.

Per inviare un foglio a **un'altra cartella di lavoro**, scegli la destinazione in **Alla cartella di lavoro** nella stessa finestra: una delle cartelle di lavoro aperte oppure **(nuova cartella di lavoro)**, che viene creata con il foglio come unico foglio. Con questa casella spuntata il foglio viene copiato; con la casella non spuntata il foglio viene spostato, cioè copiato e poi rimosso dalla prima cartella di lavoro. Ogni cartella di lavoro ottiene un passaggio di Annulla: **Annulla** nell'altra cartella di lavoro elimina il foglio da lì, e **Annulla** nella prima cartella di lavoro lo riporta lì. Le formule presenti in altri fogli della prima cartella di lavoro che leggono un foglio spostato mostrano un errore finché non annulli l'operazione, e la finestra lo indica prima che venga eseguito qualsiasi passaggio. Uno spostamento non rimuove il foglio dalla prima cartella finché non è stato copiato interamente nell'altra; ciò che l'altra cartella di lavoro non può contenere è elencato nella finestra come perso, e **Annulla** lascia tutto come era.

Il foglio viene inviato con le sue celle, i formati, le dimensioni, le celle unite, la formattazione condizionale, le regole per il contenuto digitabile, le note, i collegamenti a pagine web, l'impostazione di stampa, il colore della scheda, il filtro, la formattazione all'interno del testo delle celle, gli sparkline, le celle escluse dal controllo errori, gli scenari e i nomi che appartengono solo al foglio. I formati, i tipi di carattere e i colori vengono aggiunti all'altra cartella di lavoro (un colore del tema della prima cartella viene mantenuto come il colore che mostra quando i due temi sono diversi). Vengono trasferite anche le modalità di visualizzazione del foglio (righe e colonne bloccate, zoom, griglia, direzione di lettura) e l'altezza di riga e la larghezza di colonna predefinite. Le formule che leggono il foglio copiato stesso restano nella copia, così come le formule che leggono un altro foglio inviato insieme; una copia il cui nome è già in uso viene chiamata **Budget (2)**.

Ciò che non può essere trasferito è elencato nella finestra prima che venga eseguita qualsiasi operazione, una riga per ciascun elemento, sotto "Questi andranno persi" per uno spostamento e "Questi non verranno copiati" per una copia. Si tratta di immagini, grafici, forme, immagini nelle intestazioni e nei piè di pagina, tabelle pivot, sparkline che leggono altri fogli, protezione, note che sono conversazioni di commenti, e le note oltre le prime 20.000 di un foglio; una regola, un nome o un collegamento che legge un altro foglio, un nome o una tabella della prima cartella di lavoro; un filtro per colore; e qualsiasi parte che l'altra cartella di lavoro non può contenere. Un foglio che contiene una tabella, oppure una formula su un intervallo di fogli come **Foglio1:Foglio3**, non può ancora essere copiato in un'altra cartella di lavoro, e JeffCrunch lo indica.

Le formule che leggono altri fogli della prima cartella di lavoro diventano collegamenti al suo file, quindi la prima cartella di lavoro deve essere stata salvata almeno una volta come file .xlsx. La copia mostra i valori che la prima cartella di lavoro ha ora. Cambiano quando i collegamenti vengono aggiornati (**Aggiorna valori** in **Dati > Modifica collegamenti**). Se la prima cartella di lavoro contiene modifiche non salvate, i collegamenti leggono il suo file salvato una volta aggiornati, quindi salvala per conservare questi valori. Le celle che usano nomi, tabelle, una matrice o un intervallo a overflow, oppure che leggono una terza cartella di lavoro, arrivano come valori che mostrano, e la finestra indica quante sono. Entrambe le cartelle di lavoro devono contare le date dallo stesso anno (1900 o 1904).

## Nascondere e mostrare un foglio

Fai clic con il pulsante destro sulla scheda e scegli **Nascondi foglio** (oppure usa **Home > Formato > Nascondi foglio**). Il foglio non viene più mostrato, ma resta nella cartella di lavoro e le formule continuano a leggerlo. Per mostrarlo di nuovo, fai clic con il pulsante destro su una scheda qualsiasi e scegli **Scopri foglio**, poi fai clic sul suo nome nell'elenco. L'elenco è vuoto quando nessun foglio è nascosto.

## Colorare una scheda

Fai clic con il pulsante destro sulla scheda e scegli **Colore scheda**, poi seleziona un colore, oppure scegli **Nessun colore**. Il colore appare come una linea sotto il nome. Un colore scelto dalla tavolozza del tema viene salvato come colore semplice che ha in quel momento.

## Più fogli contemporaneamente

Fai **Ctrl+clic** sulle schede per selezionarne più di una, oppure fai clic su una scheda e poi **Maiusc+clic** su un'altra per selezionare tutte le schede comprese tra le due. Le schede selezionate sono evidenziate. **Elimina**, **Nascondi**, **Colore scheda** e **Sposta o copia** agiscono poi su tutte come un unico passaggio. Fai clic su una scheda non selezionata per selezionare solo quella.

Ciò che digiti o formatti mentre più fogli sono selezionati modifica solo il foglio che stai visualizzando.

## Operazioni non disponibili

- In una cartella di lavoro che contiene una formula su un intervallo di fogli, come **=SOMMA(Foglio1:Foglio3!A1)**, non è ancora possibile aggiungere, eliminare, rinominare o spostare fogli, perché ciò cambierebbe i fogli coperti dalla formula.
- Dopo il salvataggio, **Annulla** non può tornare indietro oltre un foglio aggiunto, copiato, eliminato, rinominato o spostato prima del salvataggio. Il file salvato contiene questi fogli come sono. Nascondere, mostrare e il colore della scheda possono ancora essere annullati.
