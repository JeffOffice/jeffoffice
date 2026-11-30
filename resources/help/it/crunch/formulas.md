# Come vengono mostrate e calcolate le formule

<!-- keywords: spill, spilled, #SPILL!, matrice dinamica, intervallo di riversamento, A1#, errore successivo, errore precedente, scorri gli errori, traccia errore, calcola prima del salvataggio, formula, formule, calcola, calcolo, ricalcola, funzione, funzioni, valore, risultato, memorizzato, F9, circolare, mostra formule, barra della formula, errore, punta, puntamento, clic su una cella, riferimento, F4, controllo errori, ignora errore, valuta formula, passo, finestra di controllo, controllo, LET, dare un nome a un valore, funzione cella, funzione info, filterxml, xml, xpath, precisione come visualizzata, imposta precisione come visualizzata, arrotonda, arrotondamento, decimali, cifre, calcolo, sommario -->

Una **formula** è una cella che ricava il proprio valore da altre celle, ad esempio =SOMMA(B3:B8). La cella mostra il valore e la **barra della formula** mostra la formula.

## Che cosa fa JeffCrunch con le formule

Quando apri una cartella di lavoro, il file contiene l'ultimo valore di ogni formula, così il foglio può essere mostrato subito. Poi JeffCrunch ricalcola ogni formula, alcune alla volta, perché la finestra resti rapida. La barra di stato mostra **Calcolo in corso** con una percentuale mentre lavora. Al termine, le celle contengono i risultati di JeffCrunch. Per ricalcolare tutto, fai clic su **Ricalcola tutto** nella scheda **Formule**, oppure premi **F9**.

## Quando JeffCrunch non può calcolare una formula

JeffCrunch dispone di più di 400 funzioni e il loro numero continua a crescere. Una formula che usa una funzione non ancora disponibile in JeffCrunch conserva il valore che il file aveva memorizzato. Lo stesso vale per una formula che fa riferimento a un'altra cartella di lavoro. Le celle che dipendono da queste vengono calcolate a partire dai valori memorizzati.

## Funzioni che richiedono alcune note

- **Obbligazioni e prestiti.** PREZZO, REND, DURATA, PREZZO.PRIMO.IRR e le altre funzioni sulle obbligazioni contano i giorni secondo la **base** indicata (0 significa 30 giorni per mese in un anno di 360 giorni, 1 significa i giorni effettivi, e così via). REND, REND.PRIMO.IRR, REND.ULTIMO.IRR e TASSO trovano il risultato provando dei valori, finché il prezzo o il pagamento corrispondono. Si fermano quando il risultato è esatto fino a circa 15 cifre, quindi le ultime cifre possono differire da quelle di un altro programma.
- **Distribuzioni e test.** Le funzioni che terminano con .DISTRIB, .INV, .TEST e i nomi più vecchi come DISTRIB.NORM e DISTRIB.T danno le stesse risposte: un nome precedente viene mantenuto perché i file vecchi continuino a funzionare. Anche le funzioni *.INV trovano il risultato provando dei valori.
- **Elenchi che riempiono più celle.** ORDINA, ORDINA.PER, FILTRO, UNICI, SEQUENZA, MATR.CASUALE, CERCA.X, MATR.PRODOTTO, MATR.INVERSA e REGR.LIN restituiscono un blocco di valori. Scrivine una in una sola cella e il blocco si riversa nelle celle sotto e accanto (vedi **Formule che riempiono le celle accanto**), oppure inseriscila come formula matriciale (**Ctrl+Maiusc+Invio**) sulle celle che deve riempire.
- **Testi in altri sistemi di scrittura.** LUNGHEZZAB, SINISTRAB, STRINGAB, DESTRAB, TROVAB, RICERCAB e SOSTITUISCIB contano ogni carattere come uno, come accade su un computer non configurato per il testo a doppio byte. FONETICO restituisce il testo della cella, perché JeffCrunch non conserva le letture del testo giapponese.
- **CONVERTI.** Le unità si scrivono come testo, con maiuscole e minuscole come mostrato nell'elenco della funzione: "kg", "lbm", "mi", "F". Un prefisso metrico può precedere un'unità che lo accetta, come "km" o "mL".

## MOD: il resto

**MOD(n; d)** restituisce ciò che resta di **n** dopo aver tolto il numero intero più grande possibile di copie di **d**: è n - d * INT(n / d). Esempio: **=MOD(10; 3)** dà 1, e **=MOD(-10; 3)** dà 2, perché INT(-10 / 3) è -4 e -10 - 3 * -4 fa 2. Il risultato ha il segno di **d**. Se **d** è 0, il risultato è #DIV/0!.

## Mostrare le formule

Fai clic su **Mostra formule** nella scheda **Formule**, oppure premi **Ctrl+`** (su un Mac, il tasto Control e non il tasto Command), per vedere la formula di ogni cella al posto del suo valore. Le colonne che contengono formule vengono allargate, fino a un certo limite, perché le formule si vedano per intero; tornano alla larghezza originale quando disattivi la funzione, e le larghezze nel file non vengono modificate.

## Modificare le formule

Per modificare una formula, seleziona la sua cella, premi **F2**, correggila e premi **Invio**. Puoi anche modificarla nella barra della formula. Quando cambi una cella, le formule che dipendono da essa vengono ricalcolate in background. Vedi [Digitare nelle celle](edit-cells).

## Scrivere una formula

Digita **=** e le prime lettere di una funzione: compare un breve elenco di funzioni e [nomi](names) che iniziano in quel modo, con una frase di descrizione per ciascuno. Premi **Tab** per scegliere quello evidenziato. Usa le frecce **Giù** e **Su** per evidenziarne un altro, quindi **Tab** o **Invio**. **Esc** chiude l'elenco. Quando sei dentro le parentesi di una funzione, i suoi argomenti compaiono sotto la cella, con quello che stai scrivendo in grassetto. L'elenco e gli argomenti sono gli stessi che mostra **Scegli una funzione**. Gli argomenti si separano con il punto e virgola, oppure con il punto e virgola dove le impostazioni regionali usano la virgola come separatore decimale.

## Nomi delle funzioni nella tua lingua

Quando JeffCrunch è mostrato in tedesco, francese, spagnolo, italiano, olandese, portoghese o russo, puoi scrivere una formula con i nomi delle funzioni della tua lingua, ad esempio `=SOMMA(A1;A2)` in italiano o `=SUMME(A1;A2)` in tedesco. Funzionano anche i nomi inglesi, quindi una formula copiata dal web non deve essere modificata. La barra della formula, la cella, l'elenco delle funzioni e **Scegli una funzione** mostrano i nomi della tua lingua.

La cartella di lavoro non cambia quando cambi lingua. Un file mantiene sempre i nomi inglesi, quindi una cartella creata in una lingua si apre e si legge correttamente in un'altra, e in qualsiasi altro programma. I nomi locali sono disponibili in tedesco, francese, spagnolo, italiano, olandese, portoghese (Brasile e Portogallo) e russo; i nomi inglesi funzionano sempre in ogni lingua. I programmi in ucraino e indonesiano mantengono i nomi inglesi per quasi tutte le funzioni. Quando una lingua ha due nomi comuni per una funzione, vengono letti entrambi e viene mostrato quello più diffuso. Una funzione che non ha un nome usuale nella tua lingua mantiene quello inglese. VERO e FALSO seguono anch'essi la tua lingua. I valori di errore della tua lingua, ad esempio `#N/D` in italiano, vengono letti quando digiti una formula e sono mostrati nella barra della formula, ma una cella con un errore mostra sempre la forma standard, come `#N/A`.

Quando le impostazioni regionali del computer usano la virgola come separatore decimale, gli argomenti di una funzione sono distinti da un punto e virgola. Una matrice tra parentesi graffe con più di una riga viene mostrata con un punto e virgola tra i valori di una riga e una barra rovesciata tra le righe, come `{1;2\3;4}`, e puoi digitarla in questa forma. Una matrice digitata senza barra rovesciata viene letta nel modo in cui un file la scrive: virgole tra i valori di una riga, punti e virgola tra le righe, e un punto come separatore decimale.

Per digitare solo nomi inglesi, fai clic su **File > Opzioni > Formule** e seleziona **Usa nomi di funzione in inglese**.

## Puntare alle celle

Invece di digitare l'indirizzo di una cella, puoi puntarla. Mentre scrivi una formula, posiziona il cursore dove può andare una cella (subito dopo **=**, un operatore come **+**, una parentesi aperta o una virgola) e fai clic sulla cella. Il suo indirizzo viene scritto per te. Trascina sulle celle per scrivere un intervallo come B2:D5. Fai di nuovo clic prima di digitare altro, e la nuova cella sostituisce quella appena scritta. Tieni premuto **Ctrl** e fai clic per aggiungere un altro indirizzo dopo una virgola. Fai clic su una lettera di colonna per scrivere un'intera colonna, come A:A, o su un numero di riga per scrivere un'intera riga, come 3:3, e trascina lungo le lettere o i numeri per B:D o 2:5.

Anche i tasti freccia funzionano. Premi una freccia e un puntatore si sposta lontano dalla cella in cui stai scrivendo, scrivendo il suo indirizzo; premi altre frecce per proseguire, oppure tieni premuto **Maiusc** per estendere il puntatore su un intervallo. La barra di stato mostra **Punta** mentre le frecce puntano, **Invio** mentre digiti e **Modifica** mentre le frecce spostano il cursore nel testo. Premi **F2** per passare dal puntamento alla modifica del testo.

Per puntare una cella di un altro foglio, fai clic sulla linguetta di quel foglio mentre il cursore è dove può andare una cella, quindi fai clic sulla cella. Il nome del foglio viene scritto insieme all'indirizzo, tra apici quando serve, come in 'Il mio foglio'!B3. **Invio** ti riporta al foglio di partenza e inserisce la formula nella sua cella. **Esc** annulla tutto, cambio di foglio compreso.

Puoi anche trascinare il bordo di un intervallo evidenziato sul foglio per spostare quell'indirizzo, oppure trascinare il suo quadratino d'angolo per allungarlo; la formula cambia mentre trascini.

Premi **F4** con il cursore dentro o subito dopo un indirizzo per bloccarne alcune parti con il segno del dollaro: A1 diventa $A$1, poi A$1, poi $A1, e poi di nuovo A1.

Ogni indirizzo nella formula è colorato nel testo, e le celle a cui si riferisce sono evidenziate sul foglio con lo stesso colore, così puoi vedere a colpo d'occhio che cosa legge la formula. Un clic dopo un indirizzo completo, come =A1, termina l'inserimento e seleziona la cella su cui hai fatto clic, come accade per qualsiasi altro testo.

## Tabelle dei dati

Una tabella dei dati (tabella di ipotesi) mostra il risultato di una formula per molti valori di una o due celle. Quando apri una cartella di lavoro che ne contiene una, JeffCrunch calcola le sue celle: per una tabella con due variabili, la formula si trova nella cella in alto a sinistra della tabella, i valori da provare sulla riga vanno nella cella di input di riga, e quelli nella colonna vanno nella cella di input di colonna. Per una tabella con una sola variabile, i valori stanno nella colonna a sinistra (e le formule nella riga sopra) oppure nella riga sopra (e le formule nella colonna a sinistra). Ogni cella della tabella è il risultato della formula, e di ogni formula che dipende dalla cella di input, con l'input impostato su quel valore; nient'altro nella cartella di lavoro viene modificato. In modalità **Automatica** le tabelle vengono calcolate insieme alle formule, e le formule che leggono le celle di una tabella ne seguono i valori. La creazione di una nuova tabella dei dati non è ancora disponibile. Una tabella che non può essere calcolata (una formula che dipende dall'input usa una funzione non disponibile in JeffCrunch, oppure cambia da sola, come CASUALE o ORA) mantiene i valori contenuti nel suo file.

## Calcolo manuale

Fai clic su **Modalità di calcolo** nella scheda **Formule** per scegliere come la cartella di lavoro calcola le sue formule:

- **Automatica** le calcola man mano che cambi le celle.
- **Automatica, tabelle manuali** fa lo stesso, ma lascia invariate le celle delle tabelle dei dati finché non premi **F9**.
- **Manuale** non calcola nulla, tabelle dei dati comprese, finché non lo chiedi. La barra di stato lo ricorda con **Calcolo manuale** (una cartella automatica non mostra nulla) e dopo una modifica mostra **Calcolo manuale: risultati in attesa**; fai clic su di essa per calcolare tutto. Premi **F9** (**Ricalcola tutto**) per calcolare tutto, oppure **Maiusc+F9** (**Ricalcola questo foglio**) per calcolare le formule del foglio in cui ti trovi, insieme a quanto era in attesa. Una cartella impostata su Manuale si apre con i risultati contenuti nel suo file. **Calcola prima del salvataggio**, anch'essa nel menu **Modalità di calcolo**, è attivo per impostazione predefinita: quando salvi una cartella Manuale non aggiornata, le formule vengono calcolate prima, così il file contiene numeri aggiornati. Disattivala per salvare i numeri così come sono.

La scelta viene salvata con la cartella di lavoro ed è un passaggio che puoi annullare.

## Formule che leggono se stesse

Una formula che legge il proprio risultato, direttamente o attraverso altre celle, non può essere calcolata nel modo usuale. JeffCrunch te lo segnala una volta, indica le celle ed evidenziale sul foglio; conservano i valori che avevano. Fai clic su **Riferimenti circolari** nella scheda **Formule** per l'elenco, e fai doppio clic su una cella dell'elenco per raggiungerla.

Alcuni modelli richiedono intenzionalmente un circolo di questo tipo. Scegli **Calcolo iterativo delle formule circolari** nel menu **Modalità di calcolo**: le formule vengono calcolate più volte, ciascuna leggendo gli ultimi valori delle altre, finché nessun valore cambia più della quantità indicata o non viene raggiunto il numero di cicli consentito.

## Mantenere i numeri come li mostrano le celle

Una cella può mostrare meno cifre di quante ne contenga. Se una cella contiene 2,675 e mostra 2,68, le formule che la leggono usano comunque 2,675. A volte vuoi che usino ciò che vedi. In tal caso scegli **Imposta precisione come visualizzata** nel menu **Opzioni di calcolo** della scheda **Formule**.

JeffCrunch ti avvisa prima, perché le cifre nascoste andranno perse. Scegli **Annulla** e non cambia nulla. Scegli **OK** e ogni numero della cartella di lavoro viene arrotondato a ciò che mostra la sua cella. Una cella che mostra due decimali ne conserva due. Una cella che mostra una percentuale mantiene la percentuale. Una cella con una data conserva il giorno, e una cella con un orario conserva la parte più piccola dell'orario che mostra, come il minuto. Una cella che mostra **Generale** conserva tutte le sue cifre. In una cartella grande, mentre l'operazione è in corso compare una nota con un pulsante **Annulla**. Se annulli mentre la nota è visibile, non viene modificato nulla.

Da quel momento, ogni numero che digiti o incolli, e ogni risultato di una formula, viene arrotondato allo stesso modo. Le formule non vengono modificate. La scelta viene salvata con la cartella di lavoro.

L'arrotondamento è un passaggio che puoi annullare, e **Annulla** riporta i numeri com'erano. Scegliere di nuovo **Imposta precisione come visualizzata** disattiva l'opzione. Questo impedisce solo che l'arrotondamento prosegua da quel momento in poi. I numeri già arrotondati restano arrotondati.

## Vedere che cosa legge una formula

Seleziona una cella e fai clic su **Mostra celle che alimentano questa cella** per tracciare frecce dalle celle che la sua formula legge. Fai di nuovo clic per andare un passo più indietro. **Mostra celle che usano questa cella** traccia frecce verso le formule che leggono la cella, e ogni clic avanza di un passo. Una piccola pagina rappresenta una cella di un altro foglio. Vengono disegnate al massimo 2.000 frecce, e la barra di stato lo segnala se ce ne sono di più. **Cancella frecce** le rimuove, e le rimuove anche qualsiasi modifica alla cartella di lavoro.

Quando una cella mostra un errore come #DIV/0!, selezionala e fai clic su **Traccia errore**. Vengono tracciate frecce verso le celle che legge e che mostrano anch'esse un errore. Fai di nuovo clic per andare un passo più indietro. Quando nessuna delle celle che legge mostra un errore, la barra di stato dice che questa cella genera l'errore, ed è quella da correggere.

Per scorrere tutti gli errori del foglio, fai clic su **Errore successivo** o **Errore precedente**. Le celle che mostrano un errore vengono visitate riga per riga, e dopo l'ultima si ricomincia dalla prima. Ogni cella viene selezionata e le frecce vengono tracciate fino alla cella che genera l'errore. La barra di stato indica quale errore stai visualizzando e quanti ce ne sono.

## Controllo errori

Scegli **Controllo errori** nel gruppo **Verifica** della scheda Formule per cercare nel foglio le celle che potrebbero essere sbagliate. Cerca una formula che restituisce un errore (come #DIV/0!), un numero memorizzato come testo (che le formule potrebbero ignorare), e altro ancora: una formula diversa da quelle vicine, una data memorizzata come testo con un anno a due cifre, una formula in una cella non bloccata, una formula che esclude un numero accanto alle celle che usa (solo per una funzione che somma un intervallo, come **SOMMA**, **MEDIA**, **CONTA.NUMERI**, **MIN** o **MAX**, quando l'intervallo compare da solo come argomento), e una formula che usa una cella vuota.

La finestra mostra una cella alla volta, va a quella cella nel foglio e spiega in una frase qual è il problema. **Successivo** e **Precedente** scorrono le celle. Un piccolo triangolo verde nell'angolo in alto a sinistra di una cella la segnala nel foglio. Fai clic sul triangolo per aprire un menu accanto alla cella: indica il problema, offre la correzione quando è disponibile, e contiene **Ignora errore** e **Controllo errori…**. Quando la cella può essere corretta, compare un pulsante con la correzione (per una formula che esclude un numero, **Includi la cella**); esso modifica la formula, e un passo di Annulla riporta la formula precedente. **Ignora errore** toglie la cella dall'elenco, rimuove il suo triangolo, ed è salvato nel file. Un passo di Annulla lo ripristina. Se non c'è nulla di sbagliato, te lo viene comunicato. Per scegliere quali di questi controlli vengano segnalati, apri **Opzioni** e la pagina **Formule**: c'è una casella per ciascuno, e deselezionarla impedisce di segnalare quel tipo di problema. La scelta vale per il programma, quindi è la stessa per tutte le finestre aperte. Una cella può avere più di un problema, e **Ignora errore** ignora soltanto quello visualizzato.

## Valuta formula

Usa questa funzione per vedere come una formula arriva al proprio valore. Seleziona una cella che contiene una formula e scegli **Valuta formula**. La formula viene mostrata con la parte successiva sottolineata. Premi **Valuta** per calcolare quella parte; il suo valore prende il suo posto. Le parti vengono prese in quest'ordine: prima ogni singola cella da sinistra, poi ogni funzione con le sue parentesi, a partire da quella più interna, e infine ciò che resta. **Ricomincia** riparte dall'inizio. Se una parte non può essere calcolata, la finestra spiega il motivo e lascia la formula com'era.

## Finestra di controllo

La **Finestra di controllo** è una piccola finestra che resta visibile mentre lavori. Elenca le celle che vuoi tenere sotto controllo, con il loro foglio, la cella, il valore e la formula, anche quando si trovano su un altro foglio. Seleziona delle celle e premi **Aggiungi controllo**. Seleziona delle righe nell'elenco e premi **Elimina controllo**. Fai doppio clic su una riga per andare alla cella. I valori cambiano quando il foglio viene ricalcolato. L'elenco resta disponibile finché la cartella di lavoro è aperta.

## Formule che riempiono le celle accanto

Quando una formula restituisce un blocco di valori, il blocco riempie le celle sotto e accanto alla cella in cui l'hai digitata. Questo si chiama riversamento. Prova =SEQUENZA(3) in A1: A1 mostra 1, mentre A2 e A3 mostrano 2 e 3. Una formula si riversa quando richiama una funzione che restituisce un blocco (ORDINA, ORDINA.PER, FILTRO, UNICI, SEQUENZA, MATR.CASUALE, MATR.TRASPOSTA, CERCA.X o MATR.PRODOTTO), scrive un blocco tra parentesi graffe, usa un intervallo di riversamento (vedi sotto), oppure esegue un'operazione aritmetica su un intervallo, come in =A1:A3*2.

- **Le celle che riempie non contengono una formula propria.** Mostrano i valori. Quando ne selezioni una, la barra della formula mostra in grigio la formula della cella che la riempie. Premere Invio su di essa così com'è non cambia nulla. Per modificare il blocco, modifica prima di tutto quella prima cella.
- **Il blocco segue il risultato.** Se la formula restituisce più o meno valori dopo una modifica di ciò che legge, il blocco cresce o si riduce, e le formule che leggono quelle celle vengono ricalcolate.
- **Una cella di ostacolo genera #SPILL!.** Se una qualsiasi cella in cui il blocco dovrebbe andare contiene un valore o una formula, la prima cella mostra **#SPILL!** e non viene riempito nulla. Svuota la cella di ostacolo e il blocco si riempie subito. Digitare in una cella che il blocco riempie produce lo stesso effetto: la prima cella mostra #SPILL!.
- **Un blocco ha un limite di dimensione.** Un blocco più grande del foglio, oppure di più di 200.000 celle, genera #SPILL!.
- **A1# è l'intero blocco.** Scrivi la cella che contiene la formula seguita da **#**, come in =SOMMA(A1#), per usare l'intero blocco così com'è ora, da questo foglio o da un altro (=SOMMA(Foglio1!A1#)). Se A1 non si riversa, A1# è #RIF!.

Un riversamento viene salvato con il file come matrice dinamica, quindi il programma in cui il file viene aperto lo mostra come riversamento. Salvando nei formati più vecchi .xls o .ods i valori vengono conservati, e la formula diventa una formula matriciale sul blocco, dove il formato più vecchio ha le funzioni che essa usa. Verifica compatibilità segnala queste formule.

## Dare nomi ai valori dentro una formula

**LET** assegna un nome a un valore nel mezzo di una formula, così lo scrivi una volta sola e lo riusi. Le coppie di nome e valore vengono prima, il calcolo per ultimo. Nella formula =LET(prezzo; B2; imposta; prezzo*0,08; prezzo+imposta) il nome **prezzo** rappresenta il valore in B2, **imposta** viene calcolata a partire da esso, e l'ultima parte le somma. Un nome può usare i nomi che lo precedono, e un LET può contenere fino a 126 coppie. Un nome funziona solo all'interno del suo LET, e un LET annidato in un altro può riusare un nome. Un nome può anche rappresentare un intervallo di celle, come in =LET(righe; B2:B9; SOMMA(righe)/CONTA.NUMERI(righe)).

## Chiedere informazioni su una cella o sulla cartella di lavoro

**CELLA** fornisce informazioni su una cella. Il suo primo argomento indica che cosa: "indirizzo", "riga", "col", "contenuto", "tipo", "formato" (come vengono mostrati i numeri, ad esempio "F2" per due decimali, "P0" per una percentuale, o "D1" per una data), "colore" (1 quando i numeri negativi sono mostrati in colore), "parentesi" (1 quando i numeri positivi sono mostrati tra parentesi), "prefisso" (il segno di un testo allineato a sinistra, a destra o al centro), "protetta" (1 quando la cella è bloccata), "larghezza" (la larghezza della colonna in caratteri), e "nomefile" (la cartella, il file e il foglio, come /home/io/[Budget.xlsx]Foglio1; vuoto finché la cartella di lavoro non viene salvata). **INFO** fornisce informazioni sul programma e sulla cartella di lavoro: "directory", "numfile" (quanti fogli sono visualizzati), "origine", "versionesO", "recalc" (Automatico o Manuale), "release" e "sistema".

## Estrarre valori da XML

**FILTRO.XML** prende un testo che contiene XML e un XPath, un modo breve per indicare quali parti vuoi, e restituisce i valori trovati. =FILTRO.XML(A1; "//articolo/prezzo") restituisce tutti i prezzi del testo in A1, uno sotto l'altro. Usa "/negozio/articolo[2]/nome" per il secondo articolo, "//articolo[@id='b']/nome" per l'articolo il cui id è b, oppure "conta(//articolo)" per sapere quanti sono. Se il testo non è XML valido, oppure il percorso non è valido, il risultato è #VALORE!. Se non c'è alcuna corrispondenza, è #N/D. XML che contiene una dichiarazione di tipo di documento viene rifiutato.
