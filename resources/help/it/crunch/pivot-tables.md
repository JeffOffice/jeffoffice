# Tabelle pivot

<!-- keywords: altro file, altra cartella di lavoro, origine esterna, formule elenco, campo calcolato, elemento calcolato, ordine di calcolo, campo formula, pagine filtro report, tabella pivot, analisi dettagliata, analisi di sintesi, inserisci tabella pivot, crea, realizza, seleziona, sposta tabella pivot, GETPIVOTDATA, genera GETPIVOTDATA, aggiorna, aggiorna tutto, cambia origine dati, elenco campi, campi, righe, colonne, valori, filtri, filtro report, totale generale, subtotale, layout, compatto, struttura, tabulare, cancella, impostazioni campo valore, somma, conteggio, media, mostra valori come, percentuale sul totale, differenza, totale parziale, formato numero, impostazioni campo, ordina, filtra, primi, raggruppa, separa, date, mesi, anni, espandi, comprimi, opzioni, stile, righe a bande, righe vuote, ripeti etichette, aggiorna all'apertura del file, grafico pivot, segmentazione dati, sequenza temporale, mostra dettagli, analisi dettagliata, righe dietro un valore, segmentatore, filtro dati -->

Una tabella pivot è un piccolo rapporto ricavato da un lungo elenco. L'elenco contiene una riga per ogni vendita, per esempio; il rapporto somma le vendite per area geografica e per mese. Non occorre scrivere alcuna formula. Si indica quali colonne dell'elenco vanno sul lato, quali in alto e quale va sommata, e il rapporto si compila da solo.

## Un esempio

Ecco un elenco nelle celle da A1 a C7. Ogni riga è una vendita.

| Area | Mese | Importo |
|---|---|---|
| Est | Gen | 10 |
| Est | Gen | 5 |
| Est | Feb | 20 |
| Ovest | Gen | 7 |
| Ovest | Feb | 3 |
| Ovest | Feb | 4 |

Una tabella pivot con **Area** sul lato, **Mese** in alto e la somma di **Importo** al centro appare così.

| Somma di Importo | Mese | | |
|---|---|---|---|
| Area | Gen | Feb | Totale generale |
| Est | 15 | 20 | 35 |
| Ovest | 7 | 7 | 14 |
| Totale generale | 22 | 27 | 49 |

Est a gennaio vale 15 perché si sommano le due righe di Est di gennaio, 10 e 5. La colonna Totale generale somma ogni riga, la riga Totale generale somma ogni colonna, e la cella nell'angolo somma tutto.

I termini usati qui:

- **Campo** è una colonna dell'elenco. Area, Mese e Importo sono campi.
- **Righe**, **Colonne** e **Valori** sono le tre posizioni in cui può finire un campo. Un campo in Righe produce una riga per ciascuno dei suoi valori diversi; un campo in Colonne produce una colonna per ciascuno; un campo in Valori è quello che viene sommato. Una quarta posizione, **Filtri**, contiene un campo che esclude le righe non scelte.
- Una **cache** (la cache pivot) è una copia dell'elenco che la tabella pivot conserva nel file, così da poter mostrare i totali senza leggere le celle. Il rapporto viene calcolato dalla cache, non dalle celle, quindi non cambia quando cambiano le celle. **Aggiorna** copia di nuovo le celle nella cache.

## Creare una tabella pivot

1. Fare clic su una cella dell'elenco, oppure selezionare le celle da usare. L'elenco richiede una riga di nomi sopra i dati.
2. Scegliere **Inserisci**, quindi **Tabella pivot**.
3. La finestra mostra le celle in cui si trovano i dati. Modificarle se non sono corrette. Si può anche digitare il nome di una tabella. Per usare un elenco contenuto in un altro file, scegliere **Un intervallo in un altro file**, selezionare il file con **Sfoglia** e digitare l'intervallo, oppure il nome di una tabella o di un nome definito in quel file, ad esempio `Foglio1!A1:D100`. JeffCrunch legge cartelle di lavoro (`.xlsx`, `.xlsm`, `.xls` e `.ods`) e file `.csv`.
4. Scegliere dove collocare la tabella pivot: **Un nuovo foglio** (impostazione predefinita), oppure una cella di questo foglio o di un altro. Scegliere un punto in cui non c'è nulla, perché la tabella vuota occupa circa diciotto righe e tre colonne.
5. Scegliere **OK**. La tabella inizia vuota e si apre il riquadro **Campi tabella pivot**. Selezionare i campi desiderati: un campo di numeri viene sommato, mentre ogni altro campo diventa una riga. Quindi spostare i campi nelle caselle come spiegano le sezioni seguenti.

Quando i dati si trovano in un altro file, la tabella pivot conserva una copia di tali dati, quindi la tabella funziona e si salva senza quel file. Vedere Dati in un altro file più avanti.

Un nuovo foglio costituisce un passaggio di Annulla a sé stante, come la tabella. Salvando come .xlsx, la tabella viene scritta nel modo in cui la scrive il programma originale, così si apre lì come tabella pivot. Una copia salvata come .xls o .ods conserva nelle celle i numeri mostrati dalla tabella, ma non la tabella stessa, e il salvataggio lo segnala.

## GETPIVOTDATA: leggere un solo numero da una tabella pivot

`GETPIVOTDATA` restituisce il numero che una tabella pivot mostra per i valori, le righe e le colonne indicati. Per l'esempio sopra:

`=INFORMAZIONI.TABELLA.PIVOT("Somma di Importo"; $E$3; "Area"; "Est"; "Mese"; "Gen")` restituisce 15.

- Il primo argomento è il nome del valore, così come lo mostra la tabella (ad esempio Somma di Importo). Funziona anche il nome del campo che viene sommato (Importo).
- Il secondo argomento è una qualsiasi cella della tabella pivot.
- Seguono coppie di un campo e uno dei suoi elementi. Indicando solo Area ed Est, si ottiene il totale di Est, 35. Senza indicare nulla, si ottiene il totale generale, 49. I campi indicati devono essere i primi campi delle righe, oppure i primi campi delle colonne, in ordine.
- Se la tabella non mostra il numero, la cella visualizza `#RIF!`.

Quando, mentre si digita una formula, si fa clic su un valore di una tabella pivot, JeffCrunch scrive questa formula al posto nostro, così che continui a leggere il numero corretto anche dopo che la tabella è stata riorganizzata. Per disattivare questa funzione, scegliere **Opzioni** nella scheda **Tabella pivot** e deselezionare la casella relativa a GETPIVOTDATA.

## Che cosa fa JeffCrunch con una tabella pivot

Una tabella pivot presente in una cartella di lavoro viene mostrata come è stata salvata. Se non si modifica nulla, il file viene salvato con la tabella pivot esattamente com'era. Quando la si aggiorna o la si modifica, JeffCrunch ricalcola il rapporto, inserisce i nuovi numeri nelle celle e riscrive la tabella pivot in modo che il programma che l'ha creata la apra senza segnalare problemi.

JeffCrunch elabora tabelle pivot che sommano, contano, calcolano medie e così via, che raggruppano date e numeri e che mostrano i valori come percentuale, differenza o totale parziale. Una tabella pivot che mostra un valore come classifica o come percentuale di un elemento padre, che contiene gruppi di elementi creati a mano oppure usa un modello di dati viene mostrata e conservata come salvata, e i comandi segnalano che non è possibile modificarla.

Fare clic su una qualsiasi cella di una tabella pivot. Compare la scheda **Tabella pivot**.

## Aggiorna

**Aggiorna** legge le celle da cui è costruita la tabella pivot e ricalcola il rapporto. I nuovi elementi si aggiungono a quelli già presenti; quelli non più presenti vengono eliminati. Larghezze di colonna e layout scelto restano invariati. **Aggiorna tutto**, nella scheda **Dati** e nella scheda **Tabella pivot**, esegue la stessa operazione per tutte le tabelle pivot della cartella di lavoro.

Se il rapporto dovesse estendersi su celle che contengono dati, JeffCrunch non lo aggiorna e segnala quali celle sono di ostacolo. Svuotarle o spostare la tabella pivot, poi aggiornare di nuovo.

**Annulla** annulla un aggiornamento in un solo passaggio.

## Cambia origine dati

**Cambia origine dati** chiede le celle in cui si trova l'elenco, compresa la prima riga dei nomi. Digitarle nel formato `Foglio1!A1:D100`, oppure digitare il nome di una tabella o di un nome definito. JeffCrunch le legge e ricalcola il rapporto. Se un campo dell'elenco ha lo stesso nome nelle nuove celle, la sua posizione nel rapporto resta invariata.

È anche possibile puntare la tabella a un intervallo di un altro file. Nella finestra scegliere **Un intervallo in un altro file**, selezionare il file e digitare l'intervallo al suo interno. Scegliendo **Un intervallo in questa cartella di lavoro**, la tabella torna a puntare alle celle di questa cartella. Ciascuna di queste modifiche è un passaggio di Annulla.

## Dati in un altro file

Una tabella pivot creata da un altro file conserva i dati da cui è nata all'interno di questa cartella di lavoro, così da poter aprire, modificare e salvare la cartella anche quando l'altro file non è più disponibile. **Aggiorna** legge di nuovo l'altro file. Se il file è stato spostato, manca, è troppo grande, non è una cartella di lavoro oppure non contiene più l'intervallo, la tabella conserva i dati che aveva e un messaggio segnala che il file non può essere letto. Un file che si trova su un altro computer della rete non viene letto finché non lo si sceglie personalmente in **Cambia origine dati**. Un aggiornamento legge ciascun file una sola volta, e al massimo 32 file, 1 GB e 30 secondi in tutto; una tabella che supera questi limiti conserva i propri dati.

Se una cartella di lavoro indica che la tabella deve essere letta di nuovo all'apertura, e i dati della tabella si trovano in un altro file, JeffCrunch chiede prima conferma, nello stesso modo in cui lo fa per i collegamenti ad altre cartelle di lavoro. Finché non si risponde sì, non viene letto alcun file.

Una cartella di lavoro salvata come .xlsx memorizza il percorso del file. Scegliendo il file nella finestra, ne viene memorizzato l'indirizzo completo. Una cartella di lavoro creata da un altro programma, la cui tabella punta a un file tramite un percorso breve come `Prezzi.xlsx`, conserva tale percorso, e JeffCrunch cerca il file nella stessa cartella della cartella di lavoro. Quando si usa **Salva con nome** per salvare la cartella di lavoro in un'altra cartella, un percorso di questo tipo viene riscritto in modo da indicare ancora lo stesso file. Aggiorna non segue eventuali collegamenti che l'altro file ha verso altri file.

## Cancella

**Cancella** offre due scelte. **Cancella filtri** rimuove tutti i filtri e mostra di nuovo tutti i valori. **Cancella tutto** toglie ogni campo dal rapporto e lo lascia vuoto, pronto per essere ricostruito.

## Analisi dettagliata e analisi di sintesi

## Pagine filtro report

Un filtro si trova sopra una tabella pivot e permette di esaminare un elemento alla volta, ad esempio un mese. **Mostra pagine filtro report**, nella scheda **Tabella pivot**, crea una pagina per ogni elemento contemporaneamente. Ogni pagina è un nuovo foglio, denominato con il nome dell'elemento, con una propria copia della tabella. Il filtro di ciascuna copia è impostato su quell'elemento. Se la tabella ha più filtri, si sceglie quale usare. Un solo **Annulla** elimina tutte le pagine.

Quando un rapporto ha più campi nelle righe, un elemento del primo campo può essere aperto o chiuso. Fare clic sulla cella con il nome dell'elemento e scegliere **Analisi di sintesi** per chiuderlo: le righe del campo successivo che stanno sotto di esso vengono nascoste e resta visibile solo il suo totale. **Analisi dettagliata** lo riapre. Un elemento dell'ultimo campo non ha nulla sotto di sé. Ciascuna operazione è un solo **Annulla**.

## Ordinare e filtrare dal rapporto

Fare clic sul nome di un elemento nel rapporto (un nome sul lato o in alto, oppure l'intestazione di un campo sul lato) e scegliere **Ordina dalla A alla Z** oppure **Ordina dalla Z alla A** per mettere in ordine gli elementi di quel campo. Fare clic su un numero di una colonna **Totale generale** per ordinare invece le righe in base a quel valore. Le celle non vengono mai ordinate una per una: il rapporto viene ricalcolato con il nuovo ordine, come un unico passaggio di **Annulla**. Per ordinare in base al valore di un'altra colonna, aprire **Impostazioni campo**. Se si fa clic in un punto che non è un elemento, JeffCrunch indica su che cosa fare clic.

**Filtra**, nella scheda Dati, con il cursore su un elemento, apre **Impostazioni campo** per quel campo, dove si trovano i filtri. Non applica alcun filtro alle celle del foglio.

## Selezionare e spostare

**Seleziona**, nella scheda **Tabella pivot**, seleziona una parte del rapporto: **Intera tabella pivot**, **Valori** (i numeri) oppure **Etichette** (i nomi sul lato; se il rapporto non ha nomi sul lato, i nomi in alto). **Sposta tabella pivot…** chiede una cella dello stesso foglio e ridisegna il rapporto con la sua prima cella in quel punto. Le celle lasciate libere vengono svuotate. Le formule che puntano alle celle del rapporto le seguono, come avviene quando si tagliano e incollano celle. Se il nuovo punto contiene dei dati, JeffCrunch non sposta il rapporto e lo segnala. Un solo **Annulla** lo riporta indietro.

## Il riquadro dei campi

**Elenco campi**, nella scheda **Tabella pivot**, apre il riquadro **Campi tabella pivot**. Mostra i campi dell'elenco, ciascuno con una casella accanto, e sotto di essi le quattro posizioni: **Filtri**, **Colonne**, **Righe** e **Valori**.

- Selezionare un campo per aggiungerlo. Un campo che contiene solo numeri va in **Valori** e viene sommato; ogni altro va in **Righe**.
- Deselezionare un campo per rimuoverlo da tutte le posizioni.
- Fare clic su un campo in una delle quattro posizioni e scegliere **Sposta in** per collocarlo in un'altra. I comandi **Sposta su** e **Sposta giù** cambiano l'ordine del campo nella sua posizione, e **Rimuovi campo** lo elimina.
- Con più di un valore, nella posizione **Colonne** compare una voce chiamata **Valori**. Spostarla in **Righe** per mettere i valori sul lato.
- **Impostazioni campo valore** (doppio clic su un valore, oppure il pulsante) imposta il nome che il rapporto mostra per il valore e il modo in cui viene totalizzato: **Somma**, **Conteggio**, **Conteggio numeri**, **Media**, **Max**, **Min**, **Prodotto**, **DevStd** e **DevStdp** (la deviazione standard di un campione o di tutti i valori), e **Var** e **Varp** (la varianza degli stessi). Imposta inoltre il modo in cui il valore viene mostrato e il suo formato numero. Vedere la sezione successiva.
- **Impostazioni campo** (doppio clic su un campo in Filtri, Colonne o Righe, oppure il pulsante) imposta un solo campo. Vedere "Impostazioni campo".

Ogni modifica è un passaggio di **Annulla**.

## Mostra valori come, e formato numero di un valore

In **Impostazioni campo valore**, **Mostra valori come** cambia ciò che mostra una cella del rapporto.

- **% del totale generale**: la cella divisa per il totale di tutto il rapporto. Nell'esempio, Est a gennaio è 15 su 49, cioè 30,6%.
- **% del totale di colonna** e **% del totale di riga**: la cella divisa per il totale della sua colonna o della sua riga.
- **Indice**: confronto tra la cella e ciò che la sua riga e la sua colonna darebbero se i dati fossero distribuiti in modo uniforme. Un numero superiore a 1 indica più della quota uniforme.
- **Differenza da**, **% di** e **% differenza da**: la cella confrontata con un altro elemento di un campo. Scegliere il **Campo base** (un campo in Righe o in Colonne) e l'**Elemento base** (uno dei suoi elementi, oppure quello precedente o successivo). Per esempio, con Mese come campo base e Gen come elemento base, febbraio mostra di quanto è maggiore o minore di gennaio. L'elemento base stesso resta vuoto nel caso di una differenza, e vale 100% nel caso di **% di**.
- **Totale parziale in**: ogni cella somma le celle che la precedono lungo il campo base.
- **Classifica dal più piccolo al più grande** e **Classifica dal più grande al più piccolo**: ogni cella mostra il suo posto, 1, 2, 3 e così via, tra le celle del campo base nella stessa riga o colonna. Il posto 1 è il numero più piccolo, oppure il più grande.
- **% del totale della riga padre** e **% del totale della colonna padre**: ogni cella mostra quale parte del suo elemento padre rappresenta. Il padre di un elemento è l'elemento di livello superiore, ad esempio l'anno che contiene un mese. Un elemento senza padre viene mostrato come parte del totale generale.

**Formato numero** accetta un codice di formato, come `0,00`, `#.##0` o `0,0%`. Lasciarlo vuoto per mantenere il formato che hanno le celle. Un valore mostrato come percentuale riceve `0,00%`, a meno che non si scelga un altro formato. Le celle del rapporto assumono subito il formato. **Annulla** lo annulla insieme ai numeri.

## Impostazioni campo

Selezionare un campo nella casella **Filtri**, **Colonne** o **Righe** e scegliere **Impostazioni campo** nella scheda **Tabella pivot** (oppure fare doppio clic su di esso).

- **Nome personalizzato** cambia il nome che il rapporto mostra per il campo.
- **Subtotali**: **Automatico** mostra un totale per ogni gruppo del campo, **Nessuno** non lo mostra.
- **Mostra etichette elementi in**: forma compatta, a struttura o tabulare, come in Layout rapporto.
- **Inserisci una riga vuota dopo ogni elemento** aggiunge una riga vuota dopo ogni gruppo.
- **Ripeti etichette elementi** mostra il nome di un elemento esterno su ogni riga del suo gruppo (forme a struttura e tabulare).
- **Ordina**: mantenere l'ordine degli elementi (manuale), oppure ordinare dalla A alla Z o dalla Z alla A in base alle etichette. **Dal più piccolo al più grande per valore** e **Dal più grande al più piccolo per valore** ordinano gli elementi in base ai numeri di un campo valore. Il rapporto mantiene l'ordinamento quando cambiano i dati.
- **Filtro** esclude elementi in base alle etichette (inizia con, termina con, contiene, uguale a) o in base a un valore (maggiore di, minore di, compreso tra e così via), oppure mantiene solo i primi o gli ultimi elementi in base a un valore. Il filtro viene applicato quando si sceglie OK. Nasconde gli elementi esclusi; le caselle di controllo sotto mostrano quali sono, e selezionando un elemento lo si mostra di nuovo.
- **Mostra questi elementi** è un elenco degli elementi del campo, ciascuno con una casella. Deselezionare una casella per nascondere l'elemento, e i totali non lo considerano più.

## Raggruppare date e numeri

Selezionare un campo di date o di numeri in **Righe** o in **Colonne** e scegliere **Raggruppa campo** nella scheda **Tabella pivot**. I gruppi si creano dai dati, quindi la colonna deve contenere solo numeri o solo date, senza testo e senza celle vuote.

- **Date**: selezionare il criterio di raggruppamento: **Secondi**, **Minuti**, **Ore**, **Giorni**, **Mesi**, **Trimestri** o **Anni**. La parte più fine selezionata resta nel campo. Per ogni parte più grossolana JeffCrunch aggiunge un campo, denominato di conseguenza (ad esempio **Anni**), e lo colloca prima del campo data nello stesso punto. **Inizia da** e **Termina a** sono la prima e l'ultima data; lasciarle così per usare la data minima e massima dei dati. Le date precedenti all'inizio o successive alla fine vanno in due gruppi aggiuntivi, che iniziano con `<` e `>`.
- **Numeri**: **Inizia da**, **Termina a** e **Per** creano gruppi come 1-10, 11-20 e così via.

**Separa** elimina i gruppi e i campi aggiunti per essi. Aggiorna ricrea i gruppi a partire dai nuovi dati. Quando due tabelle pivot sono create dagli stessi dati, non è possibile creare gruppi, perché un gruppo è una parte dei dati che esse condividono.

## Campi calcolati

Un campo calcolato è un campo costruito con una formula. Usa altri campi dell'elenco. Per esempio, un premio pari a un decimo dell'importo è `=Importo*0,1`.

Scegliere **Campo calcolato** nella scheda **Tabella pivot**. Digitare un nome e una formula. Scrivere nella formula il nome di un campo, oppure fare doppio clic su di esso nell'elenco **Campi** per inserirlo. Racchiudere tra apici singoli un nome che contiene spazi, come in `='Prezzo unitario'*Quantità`. Si possono usare numeri, `+ - * / ^ %`, confronti e alcune funzioni come `SE`, `ARROTONDA`, `SOMMA`, `MIN`, `MAX`, `MEDIA` e `ASS`.

Scegliere **Aggiungi**. Il nuovo campo viene inserito nella casella **Valori**. Compare anche nell'elenco dei campi, dove può essere selezionato o deselezionato come qualsiasi altro campo. Non può andare in righe, colonne o filtri.

Un campo calcolato viene elaborato in ogni cella del rapporto. Il nome di un campo rappresenta il totale di quel campo nella cella, quindi `=Importo*Importo` eleva al quadrato il totale della cella. Non eleva al quadrato ogni riga per poi sommarle. Un totale generale usa i totali dell'intero elenco.

**Elenca formule** (accanto a **Campo calcolato**) crea un nuovo foglio che elenca ogni campo calcolato con la sua formula, e ogni elemento calcolato con la sua formula, il suo campo e il suo ordine di calcolo. **Annulla** elimina le celle, e un altro **Annulla** elimina il foglio.

Per modificare un campo, selezionarne il nome nella casella **Nome**. Compare la sua formula. Modificarla e scegliere **Modifica**. **Elimina** rimuove il campo e il suo valore. Ciascuna operazione è un passaggio di **Annulla**. Un campo calcolato viene salvato con il file e viene conservato quando il rapporto viene aggiornato. Due tabelle pivot create dagli stessi dati non possono averne uno, perché un campo calcolato è una parte dei dati che esse condividono.

## Elementi calcolati

Un elemento calcolato è un elemento costruito a partire da altri elementi dello stesso campo. Per esempio, il campo Area ha gli elementi Est e Ovest. Un nuovo elemento chiamato Entrambi può essere `=Est+Ovest`.

Fare clic su una cella della tabella pivot e scegliere **Elemento calcolato** nella scheda **Tabella pivot**. Scegliere il **Campo**, che deve trovarsi in righe o colonne. Digitare un **Nome** e una **Formula**. Scrivere nella formula il nome di un elemento, oppure fare doppio clic su di esso nell'elenco **Elementi** per inserirlo. Racchiudere tra apici singoli un nome che contiene spazi, come in `='Est grande'+Ovest`. Si possono usare numeri, `+ - * / ^ %` e parentesi.

Il nuovo elemento occupa una riga nel rapporto. In ogni colonna mostra la formula calcolata a partire dalle righe degli elementi che nomina. L'elemento nuovo viene conteggiato nei totali. Un totale di somme, come il totale generale o un subtotale, aggiunge la riga del nuovo elemento alle righe degli altri elementi. Quindi, con Est a 35, Ovest a 14 e Entrambi (Est più Ovest) a 49, il totale generale è 98. Se un elemento nominato dalla formula è nascosto, la cella mostra **#RIF!**. Se la formula nomina un elemento che non esiste, la cella mostra **#NOME?**.

Per modificare un elemento, selezionarne il nome nella casella **Nome**. Compare la sua formula. Modificarla e scegliere **Modifica**. **Elimina** rimuove l'elemento e la sua riga. Ciascuna operazione è un passaggio di **Annulla**. Un elemento calcolato viene salvato con il file e viene conservato quando il rapporto viene aggiornato. Due tabelle pivot create dagli stessi dati non possono averne uno, perché un elemento calcolato è una parte dei dati che esse condividono.

### Ordine di calcolo

A volte una cella ha due elementi calcolati: uno nella sua riga e uno nella sua colonna. L'ordine in cui vengono calcolati può cambiare il risultato. Supponiamo che l'elemento di riga sia `=Est-Ovest` e quello di colonna sia `=Gen+1`. Calcolato in un ordine, il valore della cella è (Est - Ovest) + 1. Nell'altro ordine è (Est + 1) - (Ovest + 1), che è un numero diverso.

**Ordine di calcolo**, nella scheda **Tabella pivot**, elenca gli elementi calcolati nell'ordine in cui vengono elaborati. L'elemento più in basso nell'elenco viene calcolato per ultimo. Scegliere un elemento e fare clic su **Sposta su** o **Sposta giù**. L'ordine viene salvato con il file come ordine degli elementi, e gli altri programmi lo leggono allo stesso modo. **Elenca formule** mostra la posizione di ciascun elemento.

## Mostrare le righe dietro un valore

Fare doppio clic su un valore di una tabella pivot, oppure scegliere **Mostra dettagli** nella scheda **Tabella pivot**. JeffCrunch crea un nuovo foglio, denominato Dettaglio 1, 2 e così via, con le righe dell'elenco che compongono il numero. I nomi dei campi si trovano nella prima riga. F2 modifica ancora la cella, se la cella può essere modificata. **Annulla** elimina le righe, e un altro **Annulla** elimina il foglio.

## Espandere e comprimere

Un campo i cui elementi hanno altri elementi sotto di sé può mostrare o nascondere le righe sotto i suoi elementi. **Espandi intero campo** e **Comprimi intero campo** lo fanno per ogni elemento del campo selezionato nel riquadro.

## Opzioni tabella pivot

**Opzioni** nella scheda **Tabella pivot** apre una finestra con le impostazioni della tabella.

- **Nome** è il nome della tabella pivot. Nessun'altra tabella pivot della cartella di lavoro può avere lo stesso nome.
- **Per i valori di errore mostra** e **Per le celle vuote mostra** inseriscono in quelle celle un testo personalizzato.
- **Unisci e allinea al centro le celle con etichette**, **Adatta larghezza colonne quando la tabella viene aggiornata** e **Mantieni la formattazione delle celle quando la tabella viene aggiornata** vengono salvate con la tabella.
- **Mostra totali generali per le righe** e **per le colonne** equivalgono alle scelte di Totali generali.
- **Aggiorna i dati all'apertura del file** legge di nuovo le celle ogni volta che la cartella di lavoro viene aperta. È un passaggio di Annulla, come qualsiasi aggiornamento.

## Stile: intestazioni, bande e galleria

Le **Opzioni stile** nella scheda **Tabella pivot** attivano o disattivano la riga di intestazione, la prima colonna (intestazioni di riga) e le bande di righe e di colonne. **Stili** offre una galleria di aspetti, e **Cancella stile** elimina l'aspetto. Questi aspetti vengono disegnati nello stesso modo degli aspetti delle tabelle. **Righe vuote** e **Ripeti etichette** impostano in un colpo solo la riga vuota e le etichette ripetute per tutti i campi delle righe.

## Struttura: subtotali, totali generali e layout

- **Subtotali** mostra o nasconde il totale di ciascun gruppo, in alto o in basso nel gruppo. Quando ci sono più campi in Righe, il totale di ogni campo esterno è un subtotale.
- **Totali generali** offre quattro scelte: disattivati per righe e colonne, attivati per entrambe, attivati solo per le righe (una colonna di totali a destra, uno per ogni riga), e attivati solo per le colonne (una riga di totali in basso).
- **Layout rapporto** è la forma delle etichette. Nella forma **compatta**, tutti i campi delle Righe condividono una colonna, e un nuovo gruppo viene mostrato un po' più a destra. Nella forma a **struttura**, ogni campo ha una propria colonna, e ogni gruppo ha una riga propria sopra i suoi elementi. Nella forma **tabulare**, ogni campo ha una propria colonna e il nome del gruppo si trova sulla sua prima riga, con il subtotale sotto il gruppo.

## Lo stesso elenco, con un filtro

Spostare **Mese** da **Colonne** a **Filtri**. Il rapporto perde le sue colonne, e sopra di esso compare una riga che mostra **Mese** e **(Tutti)**. I numeri sono ora il totale di ciascuna area geografica su tutti i mesi.

## Grafico pivot

Fare clic su una cella di una tabella pivot e scegliere **Inserisci**, quindi **Grafico pivot**. JeffCrunch crea un grafico a colonne dei valori della tabella. Esclude i totali generali. Il grafico viene contrassegnato nel file come grafico della tabella pivot. Legge le celle della tabella, quindi i suoi numeri cambiano quando si aggiorna la tabella o si modifica il suo layout. Se la tabella acquisisce altre righe o colonne, creare di nuovo il grafico, perché il grafico conserva le celle da cui è stato creato. Un grafico pivot proveniente da un file viene mostrato come salvato.

## Segmentazioni e sequenze temporali

Una segmentazione dati è un insieme di pulsanti che filtra una tabella pivot, mentre una sequenza temporale è un cursore che fa lo stesso per le date.

Fare clic su una cella di una tabella pivot, quindi su **Segmentazioni** nella scheda Tabella pivot. Si apre il riquadro Segmentazioni, che elenca le segmentazioni e le sequenze temporali della cartella di lavoro. Una segmentazione ha un pulsante per ogni elemento del suo campo. I pulsanti blu sono gli elementi mostrati dalla tabella.

Fare clic su un pulsante per mostrare solo quell'elemento. Fare di nuovo clic per mostrare tutti gli elementi. Tenere premuto **Ctrl** e fare clic per aggiungere un elemento a quelli mostrati, oppure per toglierlo. Ogni clic è un passaggio di Annulla, e Annulla riporta la tabella allo stato precedente. Al salvataggio, il file conserva la scelta fatta nella segmentazione.

Una segmentazione presente nel file viene anche disegnata sopra le celle, nel punto in cui il file la colloca. Mostra il suo titolo e un pulsante per ogni elemento. I pulsanti blu sono gli elementi mostrati dalla tabella. Fare clic su un pulsante per mostrare solo quell'elemento, tenere premuto **Ctrl** e fare clic per aggiungere un elemento o toglierlo, e fare clic sull'imbuto in alto a destra per mostrare di nuovo tutti gli elementi. Ogni clic è un passaggio di Annulla. Quando la tabella viene filtrata in altro modo, oppure si usa Annulla, i pulsanti ne seguono lo stato. Quando una segmentazione è troppo piccola per mostrare tutti i pulsanti, compare una barra di scorrimento sul lato destro: far scorrere la rotellina del mouse sulla segmentazione, fare clic sopra o sotto il cursore della barra, oppure trascinarlo per raggiungere il resto. Tenere premuto **Maiusc** e fare clic su un secondo pulsante per scegliere l'intera serie di elementi dal primo pulsante cliccato fino a questo; tenere premuto **Maiusc** e **Ctrl** per aggiungere la serie a quelli già scelti. Una segmentazione stampata non può scorrere, quindi stampa i pulsanti che ci stanno, e la sua ultima riga indica quanti altri elementi ci sono. Una segmentazione che filtra una tabella diversa da una tabella pivot, oppure la cui tabella pivot non si trova nel file, viene disegnata con il suo titolo e una frase che dice che JeffCrunch non può ancora usarla; viene conservata nel file così com'era. Una cartella di lavoro aperta solo in lettura, e un foglio protetto contro la modifica delle tabelle pivot, non consentono a un clic di filtrare la tabella. Una segmentazione viene stampata con il foglio, a meno che il file non stabilisca diversamente. Fare clic su un pulsante della segmentazione la filtra; fare clic sul suo titolo o sul suo bordo la seleziona come oggetto, come un'immagine. Una segmentazione selezionata ha dei quadratini di ridimensionamento: trascinarla per spostarla, trascinare un quadratino per ridimensionarla, oppure premere un tasto freccia per spostarla. Tenere premuto **Ctrl** o **Maiusc** e fare clic sul titolo per selezionarla insieme ad altri oggetti. Fare clic con il pulsante destro su una segmentazione per aprire un menu con **Elimina** e il riquadro **Segmentazioni**. Premere **Canc** per eliminare una segmentazione selezionata: il file non conterrà più la segmentazione, e il filtro che essa aveva applicato alla tabella pivot resta finché non lo si modifica. Spostare, ridimensionare ed eliminare sono operazioni che si annullano ciascuna con un passaggio di Annulla, e una cartella di lavoro aperta solo in lettura, oppure un foglio protetto contro la modifica degli oggetti, non le consente.

Per usare la segmentazione da tastiera, premere **F6** per passare alla prima segmentazione del foglio (**Maiusc+F6** va all'ultima). Quindi usare i tasti freccia, **Home**, **Fine**, **Pagina su** e **Pagina giù** per muoversi tra i suoi pulsanti, **Spazio** o **Invio** per scegliere il pulsante, **Ctrl+Spazio** per aggiungerlo agli elementi scelti o per toglierlo, **Maiusc+Spazio** per scegliere la serie dall'ultimo pulsante scelto, e **Ctrl+Alt+C** per mostrare di nuovo tutti gli elementi. Premere **Esc** per lasciare i pulsanti (i tasti freccia spostano allora la segmentazione, e **Canc** la elimina; mentre si è tra i pulsanti, **Canc** non fa nulla), e **Esc** di nuovo per tornare alle celle. **F6** passa alla segmentazione successiva, e dopo l'ultima torna alle celle.

**Connessioni report** indica quali tabelle pivot filtra una segmentazione. Una sequenza temporale mostra l'intervallo di date scelto. JeffCrunch non disegna né modifica ancora le sequenze temporali sopra le celle. Entrambe vengono conservate nel file così come sono state salvate.

## Limiti

Una tabella pivot può avere fino a 2.000 campi, un elenco fino a cinque milioni di righe e un rapporto fino a quattro milioni di celle. Un file che supera questi limiti viene mostrato come salvato e non può essere modificato. La rilettura di centomila righe di venti colonne e il ricalcolo del rapporto hanno richiesto circa mezzo secondo sul computer su cui è stata misurata la prestazione; un computer più lento impiega più tempo.
