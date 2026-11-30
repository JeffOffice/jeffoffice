# Verifica ortografia

<!-- keywords: ortografia, controllo ortografia, correttore ortografico, parola errata, sottolineatura rossa, linea ondulata, suggerimenti, ignora, ignora tutto, aggiungi al dizionario, dizionario personalizzato, dizionario, lingua, correzione, F7, revisione, verifica ortografia durante la digitazione, maiuscole, numeri, grammatica, controllo grammatica, stile, linea blu, linea tratteggiata, verifica grammatica durante la digitazione -->

JeffWrite controlla l'ortografia mentre scrivi. Una parola che non è nel dizionario viene sottolineata con una linea rossa ondulata. Il controllo viene eseguito sul tuo computer, senza bisogno di una connessione a internet, e conosce 31 lingue e forme regionali.

## Mentre scrivi

- Una linea rossa ondulata indica che la parola non è nel dizionario. La parola potrebbe comunque essere corretta. Nomi e parole nuove spesso mancano dal dizionario. I nomi delle app di JeffOffice (JeffWrite, JeffPub, JeffDeck, JeffOffice, JeffCrunch, JeffMail e JeffBase) e LLC non vengono mai segnalati, in nessuna lingua, con o senza la 's finale.
- La parola che stai scrivendo non viene controllata finché non passi oltre, così una parola non ancora completa non lampeggia.
- Le linee compaiono solo sullo schermo. Non vengono mai stampate e non finiscono mai in un PDF.

Per correggere una parola, fai **clic destro** su di essa. Il menu mostra queste scelte sopra quelle abituali:

- Fino a sei **suggerimenti**, il migliore per primo, in grassetto. Fai clic su uno per sostituire la parola. È un'unica operazione, quindi **Ctrl+Z** la annulla.
- **Ignora tutto** lascia invariata quella parola, ovunque compaia, fino alla chiusura di JeffWrite.
- **Aggiungi al dizionario** insegna a JeffWrite la parola in modo permanente. La parola viene salvata in un piccolo file nella tua cartella di JeffOffice, usata da tutte le app di JeffOffice. Per vedere o modificare l'elenco delle parole, vedi Le tue parole, più avanti.

Se il dizionario non ha alcun suggerimento, il menu lo indica.

## Scorri gli errori di ortografia

Premi **F7**, oppure fai clic su **Revisione > Controllo ortografia**. Sulla destra si apre il riquadro Controllo ortografia. Mostra la prima parola errata dopo il cursore, selezionata nel testo, con la riga in cui si trova e un elenco di suggerimenti.

- **Cambia** sostituisce la parola con il suggerimento scelto. Fai doppio clic su un suggerimento per ottenere lo stesso risultato.
- **Cambia tutto** fa lo stesso per ogni copia della parola nei punti in cui il riquadro passa, elencati più sotto. È un'unica operazione, quindi **Ctrl+Z** le annulla tutte, ovunque si trovino. Al termine, il riquadro indica quante parole ha cambiato e in quanti punti. Il testo, ogni casella di testo, ogni nota e ogni intestazione o piè di pagina contano come un punto ciascuno.
- **Ignora** salta questa parola. La sua linea rossa resta.
- **Ignora tutto** e **Aggiungi al dizionario** funzionano come nel menu del clic destro.

Il riquadro parte dal cursore: nel testo, oppure nella casella di testo, nella nota, nell'intestazione o nel piè di pagina che stai modificando. Scorre prima il testo del documento, tabelle comprese, poi le caselle di testo, poi le note a piè di pagina, poi le intestazioni e i piè di pagina. Quando una parola si trova in una casella di testo, in una nota, in un'intestazione o in un piè di pagina, JeffWrite lo apre per la modifica, come fa Trova, così vedi la parola dove si trova. Un'intestazione o un piè di pagina che nessuna pagina mostra viene saltata, e **Cambia tutto** la lascia invariata. Dal cursore il riquadro arriva alla fine di quel punto, poi prosegue con gli altri in quest'ordine, e infine ricomincia dall'inizio fino al punto da cui è partito. **Cambia** è un'unica operazione annullabile, e anche **Cambia tutto** è un'unica operazione: cerca in tutti i punti che il riquadro attraversa. Una parola in una nota di chiusura può essere ignorata o aggiunta al dizionario, ma non modificata. Quando non ne restano altre, il riquadro indica che il controllo ortografico è completato. Quando l'ortografia è finita, passa ai problemi di grammatica e stile (vedi Controlla la grammatica, più avanti).

## Conta gli errori nella barra di stato

La barra di stato mostra quanti errori di ortografia e grammatica ci sono nel documento, ad esempio **3 errori di correzione**. Fai clic su di essa per selezionare il prossimo errore dopo il cursore. Quando raggiungi l'ultimo, un clic torna al primo.

JeffWrite conta mentre lavori, un po' alla volta, e ricontrolla solo i paragrafi che modifichi. In un documento lungo il conteggio mostra un segno più, ad esempio **120+ errori di correzione**, finché non sono stati controllati tutti i paragrafi. Una parola segnalata sia dal controllo ortografico sia da quello grammaticale viene contata due volte. Gli errori di grammatica vengono contati per i paragrafi già esaminati dal controllo grammaticale, quindi il numero può aumentare mentre scorri il documento. Il conteggio è nascosto quando sia il controllo ortografico sia quello grammaticale sono disattivati.

## Le tue parole

Fai clic su **File > Opzioni > Correzione > Dizionario personalizzato** per vedere e modificare le tue parole. La finestra ha due elenchi, ognuno con una casella **Trova** per restringerlo:

- **Parole aggiunte** sono le parole che hai insegnato a JeffWrite. Vengono accettate in tutte le lingue.
- **Parole escluse** sono parole che vuoi vedere segnalate come errate anche se un dizionario le accetta, ad esempio una parola che sbagli sempre. Sono segnalate ovunque compaiano, con qualsiasi maiuscola, e non vengono mai proposte come suggerimento. Una parola esclusa è quella esatta, non le sue altre forme: escludere "casa" non segnala "case". Aggiungere una parola al dizionario, dal riquadro, dal menu del clic destro o dalla finestra, la toglie dall'elenco delle esclusioni. **Ignora tutto** continua a funzionare su una parola esclusa fino alla chiusura del programma.

Scrivi una parola e fai clic su **Aggiungi**, oppure seleziona delle parole e fai clic su **Rimuovi**. Una parola sta in un solo elenco alla volta: aggiungerla a uno la toglie dall'altro. **Importa** prende le parole da un file di testo semplice con una parola per riga, e **Esporta** scrive l'elenco nello stesso tipo di file (UTF-8). Una riga con uno spazio o un carattere di controllo, o più lunga di 100 lettere, viene esclusa, e la finestra ti dice quante ne sono state escluse. Un elenco può arrivare a 1 MB di testo. Nulla cambia finché non fai clic su **OK**. Gli elenchi sono tuoi, sono gli stessi in tutte le app di JeffOffice e non vengono mai salvati in un documento.

## Quando la correzione automatica cambia una parola

Quando la Correzione automatica cambia una parola mentre scrivi, sotto il cursore compare un piccolo pulsante **Opzioni correzione automatica**. Offre tre scelte. Un lettore di schermo annuncia che ci sono delle scelte quando il pulsante compare, e la descrizione del pulsante spiega come aprirle. Puoi anche premere **Alt+Maiusc+F10** per aprirle. È il comando **Menu Opzioni correzione automatica**, quindi si trova nella pagina Tastiera delle opzioni insieme agli altri comandi, e lì puoi assegnargli un altro tasto.

- **Annulla correzione automatica** rimette la parola come l'avevi scritta. È un'unica operazione, quindi **Ripeti** applica di nuovo la modifica.
- Una scelta che blocca la modifica. Dipende da cosa ha cambiato la parola: **Interrompi sostituzione** toglie la voce dal tuo elenco di sostituzioni, **Mantieni come digitato** aggiunge una parola con due maiuscole iniziali ("THursday") a quelle che le mantengono, e **Interrompi maiuscola** disattiva ovunque la maiuscola per i nomi dei giorni, la prima lettera delle frasi o la prima lettera delle celle di tabella, non solo per questa parola, e lo indica. È lo stesso interruttore della finestra Correzione automatica. Inoltre rimette la parola come l'avevi scritta.
- **Opzioni correzione automatica...** apre la finestra Correzione automatica.

La scheda **Simboli matematici** della finestra Correzione automatica ha un interruttore, **Sostituisci i nomi dei simboli matematici mentre digiti**, disattivato finché non lo attivi. Con l'interruttore attivo, una barra rovesciata seguita da un nome, come \alpha, diventa il simbolo (α) quando digiti uno spazio o un segno dopo di essa. Il nome deve iniziare una parola, così un percorso di cartella come C:\temp\pi resta come l'avevi scritto. La scheda elenca tutti i nomi. Quando un nome è stato sostituito, la scelta del pulsante è **Interrompi sostituzione nomi matematici**, che disattiva l'interruttore. Anche JeffDeck e JeffPub li sostituiscono; JeffCrunch non cambia nulla in una cella.

Il pulsante scompare quando scrivi, modifichi o sposti il cursore.

## Attiva o disattiva le linee rosse

Fai clic su **Revisione > Verifica ortografia durante la digitazione**. La stessa opzione si trova in **File > Opzioni > Correzione**, ed è l'unica scelta usata da tutte le app di JeffOffice. Lì puoi anche scegliere di saltare le parole in MAIUSCOLO e quelle con numeri, come 3rd. All'inizio entrambe sono saltate.

## Verifica la grammatica mentre scrivi

JeffWrite cerca anche errori di grammatica e di stile evidenti nel testo. Un problema viene sottolineato con una linea blu tratteggiata. L'ortografia mantiene la sua linea rossa ondulata, e una parola errata non viene mai segnalata come problema di grammatica. Ecco gli errori che cerca:

- una parola ripetuta ("the the")
- "a" e "an" davanti al suono sbagliato ("an test", "a hour")
- una frase che inizia con una lettera minuscola dopo un punto
- "its" e "it's", "their" e "there", "your" e "you're", "then" e "than", e "lose" e "loose", quando le parole intorno rendono chiaro l'errore
- "could of" al posto di "could have"
- due spazi di seguito all'interno di una frase
- uno spazio prima di una virgola, di un punto o di un altro segno che appartiene alla parola precedente
- nessuno spazio dopo la fine di una frase
- "alot", e "everyday" al posto di "every day" ("almost everyday")
- verbi che non concordano con il soggetto nei casi chiari ("she don't", "they was", "it have", "everyone are", "there is many reasons")
- la forma sbagliata di un verbo ("did went", "has went", "can't hardly", "don't have no")
- parole confuse ("who's car", "an affect on", "less people", "irregardless", "can't breath", "weather" al posto di "whether", "chose" al posto di "choose", "advise" al posto di "advice")
- "between you and I", "Me and him went", "more better" e "these thing"
- una virgola dopo l'anno di una data ("On June 5, 2020, we left"), una virgola dopo città e stato ("in Austin, Texas, the heat") e un trattino in un composto prima di un nome ("a well-known author")
- una "i" minuscola al posto di "I", e i giorni e i mesi in minuscolo

Preferisce perdere un errore piuttosto che segnalare un testo corretto, quindi una frase senza linea blu non è la garanzia che sia corretta.

Fai clic destro sul problema. Il menu indica che cosa non va, poi uno o più suggerimenti. Fai clic su un suggerimento per inserirlo nel testo, e premi Ctrl+Z per annullarlo. **Ignora questo problema** toglie la linea solo da questo punto, fino alla chiusura di JeffWrite. Le stesse parole in un altro punto mantengono la loro linea, e modificare altrove nel paragrafo non la fa riapparire. **Ignora tutto** toglie la linea da ogni problema con questo messaggio su queste parole.

Il controllo viene eseguito sul tuo computer, senza connessione a internet, in background: la digitazione non viene mai rallentata, e un paragrafo viene controllato poco dopo che smetti di scrivere in esso. Un paragrafo viene controllato fino ai primi 100.000 caratteri. Un documento che richiede più controlli del limite smette di essere controllato, e la barra di stato lo segnala una volta; il controllo ortografico continua a funzionare.

**Quali lingue vengono controllate.** La grammatica viene controllata solo in inglese, in tutte le varianti regionali (americano, britannico, canadese, australiano e le altre). Il testo in qualsiasi altra lingua viene controllato solo per l'ortografia e non riceve segni grammaticali. Un paragrafo viene controllato nella lingua con cui è contrassegnato, e il testo senza lingua viene controllato come inglese. In un paragrafo con più lingue, viene controllato solo l'inglese e il resto viene saltato. Anche il testo che un file contrassegna come "non controllare" viene saltato, così come le parole eliminate con le revisioni, il testo nascosto e i risultati dei campi (come i numeri di pagina). La grammatica viene controllata nel testo del documento, ma non ancora nelle tabelle, nelle intestazioni, nei piè di pagina e nelle note.

Per disattivarlo, fai clic su **Revisione > Verifica grammatica durante la digitazione**. La stessa opzione si trova in **File > Opzioni > Correzione**. È un'unica scelta per tutte le app di JeffOffice, ed è uguale in ogni finestra. Quando è attiva, il riquadro Controllo ortografia (F7) scorre i problemi di grammatica dopo quelli di ortografia.

**Scegli che cosa cercare.** Fai clic su **File > Opzioni > Correzione > Impostazioni grammatica** per scegliere i tipi di problemi: **Grammatica** (verbi che non concordano, forma sbagliata di un verbo, "a" e "an"), **Punteggiatura** (spazi, virgole e trattini in eccesso o mancanti), **Maiuscole**, **Parole confuse** (parole che suonano simili), **Ripetizioni** e **Stile**. **Stile** è disattivato finché non lo attivi. Non riguarda errori veri e propri, ma suggerimenti: frasi di più di 40 parole, la forma passiva, tre frasi di seguito che iniziano con la stessa parola e locuzioni prolisse ("in order to", "due to the fact that"). La scelta resta quando fai clic su **OK** nelle Opzioni. Si applica subito alle linee blu e al riquadro Controllo ortografia (F7) nelle finestre aperte di questa app, e alle altre app di JeffOffice al loro prossimo avvio.

**Che cosa individua.** Refusi con un'unica correzione evidente, ciascuno con la correzione come suggerimento che puoi accettare con un solo clic. Una parola che richiede un apostrofo ("dont", "isnt", "Im", "I cant"). Parole confuse ("it's" e "its" prima o dopo un nome o un verbo, "your" e "you're", "their" e "they're", "It is to hot" al posto di "too hot", "apart of" al posto di "a part of"). Un verbo che non concorda o ha una forma sbagliata ("He do not know", "There was two cars", "I seen it", "could of" e "couldn't of" al posto di "could have", "suppose to"). Un numero prima di un nome al singolare ("two book"). Un modo di dire con una parola sbagliata ("bare with me", "wreck havoc"). Parole unite per errore ("eventhough", "infront"). Una frase che fa una domanda ma termina con un punto ("What do you want."), una lettera minuscola dopo un punto interrogativo o esclamativo, e una parola ripetuta a cavallo di un a capo. Con **Stile** attivo, suggerisce anche "anyway" al posto di "anyways" e "regarding" al posto di "in regards to". Segnala solo i casi certi, quindi non individua molti errori, e può sbagliare: quando un suggerimento non va bene per la tua frase, scegli Ignora questo problema. Non controlla i casi più difficili, come un verbo lontano dal suo soggetto.

## Lingue

JeffWrite controlla ogni porzione di testo nella sua lingua. Un file può indicare in quale lingua è scritto il testo, fino a una singola parola, e JeffWrite lo legge. Il testo che non indica nulla viene controllato nella lingua del documento. Il file indica la lingua per l'intero documento, e un nuovo documento usa l'inglese americano.

Il testo in una lingua per cui JeffWrite non ha un dizionario non viene controllato. Non viene controllato neppure il testo che un file contrassegna "non controllare ortografia". Non puoi ancora cambiare la lingua del testo in JeffWrite, ma viene mantenuta quella indicata dal file.

I 31 dizionari sono: inglese (americano, britannico, canadese e australiano), spagnolo (21 regioni, tra cui Messico e Spagna), francese, tedesco, italiano, olandese e portoghese (Brasile e Portogallo).

## Cosa non è ancora controllato

Le linee rosse compaiono nel testo, nelle celle delle tabelle e in un'intestazione, un piè di pagina o una nota mentre la modifichi. Non compaiono ancora nelle caselle di testo, ma il riquadro Controllo ortografia le attraversa.

## Vedi anche

- [Benvenuto in JeffWrite](start)
- [Stampa](print)
