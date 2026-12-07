# Controllare l'ortografia
<!-- keywords: ortografia, controllo ortografia, correttore ortografico, parola errata, sottolineatura rossa, linea ondulata, linea ondulata rossa, suggerimenti, ignora, ignora tutto, aggiungi al dizionario, dizionario personalizzato, dizionario, lingua, correzione, F7, revisione, controlla ortografia durante la digitazione, maiuscole, numeri, grammatica, controllo grammaticale, stile, linea blu, linea punteggiata, controlla grammatica durante la digitazione -->

JeffWrite controlla l'ortografia mentre digiti. Una parola che non è presente nel dizionario viene sottolineata con una linea rossa ondulata. Il controllo viene eseguito sul tuo computer, senza connessione a internet, e riconosce 31 lingue e varianti regionali.

## Mentre scrivi

- Una linea rossa ondulata indica che il dizionario non contiene la parola. La parola potrebbe comunque essere corretta. Nomi e termini nuovi spesso mancano nel dizionario. I nomi delle app di JeffOffice (JeffWrite, JeffPub, JeffDeck, JeffOffice, JeffCrunch, JeffDrive, JeffMail e JeffBase) e LLC non vengono mai segnalati, in nessuna lingua, con o senza la "s" finale.
- La parola che stai scrivendo non viene segnalata finché non ti sposti, così una parola non ancora completata non lampeggia.
- Le linee compaiono solo sullo schermo. Non vengono mai stampate e non finiscono mai in un PDF.

Per correggere una parola, fai **clic destro** su di essa. Il menu mostra queste scelte sopra quelle abituali:

- Fino a sei **suggerimenti**, il migliore per primo, in grassetto. Fai clic su uno di essi per sostituirlo alla parola. È un solo passaggio, quindi **Ctrl+Z** lo annulla.
- **Ignora tutto** lascia invariata quella parola, ovunque compaia, finché non chiudi JeffWrite.
- **Aggiungi al dizionario** insegna a JeffWrite la parola in modo permanente. La parola viene salvata in un piccolo file nella tua cartella di JeffOffice, e tutte le app di JeffOffice la usano. Per vedere o modificare il tuo elenco di parole, consulta Le tue parole, più avanti.

Se il dizionario non ha alcun suggerimento, il menu lo indica.

## Scorrere gli errori di ortografia

Premi **F7**, oppure fai clic su **Revisione > Ortografia**. Sulla destra si apre il riquadro Ortografia. Mostra la prima parola errata dopo il cursore, selezionata nel testo, con la riga in cui si trova e un elenco di suggerimenti.

- **Cambia** sostituisce la parola con il suggerimento scelto. Fai doppio clic su un suggerimento per ottenere lo stesso risultato.
- **Cambia tutto** lo fa per ogni copia della parola nei punti in cui il riquadro passa, elencati più sotto. È un solo passaggio, quindi **Ctrl+Z** annulla tutte le modifiche, ovunque si trovassero. Al termine, il riquadro indica quante parole ha cambiato e in quanti punti. Il testo, ogni casella di testo, ogni nota e ogni intestazione o piè di pagina contano come un punto ciascuno.
- **Ignora** salta questa parola. La sua linea rossa resta.
- **Ignora tutto** e **Aggiungi al dizionario** funzionano come nel menu del clic destro.

Il riquadro parte dalla posizione del cursore: nel testo, o nella casella di testo, nella nota a piè di pagina, nell'intestazione o nel piè di pagina che stai modificando. Scorre prima il testo del documento, tabelle comprese, poi le caselle di testo, poi le note a piè di pagina, infine le intestazioni e i piè di pagina. Quando una parola si trova in una casella di testo, in una nota a piè di pagina, in un'intestazione o in un piè di pagina, JeffWrite lo apre per la modifica, come fa Trova, così vedi la parola nel punto in cui si trova. Un'intestazione o un piè di pagina che non compare su nessuna pagina viene saltato, e **Cambia tutto** non lo modifica. Dal cursore il riquadro arriva alla fine di quel punto, poi prosegue con gli altri nell'ordine indicato, quindi ricomincia dall'inizio fino al punto da cui era partito. **Cambia** è un solo passaggio annullabile, e anche **Cambia tutto** è un solo passaggio, che controlla ogni punto attraversato dal riquadro. Una parola in una nota di chiusura può essere ignorata o aggiunta, ma non cambiata. Quando non ne restano altre, il riquadro indica che il controllo ortografico è completo. Quando l'ortografia è terminata, passa agli errori di grammatica e di stile (vedi Controllare la grammatica, più avanti).

## Contare gli errori nella barra di stato

La barra di stato mostra quanti errori di ortografia e di grammatica contiene il documento, ad esempio **3 errori di correzione**. Fai clic su di essa per selezionare l'errore successivo dopo il cursore. Quando arrivi all'ultimo, un clic riporta al primo.

JeffWrite conta mentre lavori, a poco a poco, e ricontrolla solo i paragrafi che modifichi. In un documento lungo il conteggio mostra un segno più, ad esempio **120+ errori di correzione**, finché ogni paragrafo non è stato controllato. Una parola segnalata sia dal controllo ortografico sia da quello grammaticale viene contata due volte. Gli errori di grammatica vengono contati per i paragrafi che il controllo grammaticale ha già esaminato, quindi questo numero può aumentare man mano che scorri il testo. Il conteggio è nascosto quando il controllo ortografico e quello grammaticale sono entrambi disattivati.

## Le tue parole

Fai clic su **File > Opzioni > Correzione > Dizionario personalizzato** per vedere e modificare le tue parole. La finestra di dialogo ha due elenchi, ciascuno con una casella **Trova** per restringerlo:

- **Parole aggiunte** sono le parole che hai insegnato a JeffWrite. Vengono accettate in tutte le lingue.
- **Parole escluse** sono le parole che vuoi far segnalare come errate, anche se un dizionario le accetta, ad esempio una parola che sbagli sempre. Vengono segnalate ovunque compaiano, con qualsiasi maiuscola, e non vengono mai proposte come suggerimento. Un'esclusione riguarda solo quella parola esatta, non le sue altre forme: escludere "casa" non segnala "case". Aggiungere una parola al dizionario, dal riquadro, dal menu del clic destro o dalla finestra di dialogo, la toglie dall'elenco delle esclusioni. **Ignora tutto** funziona ancora su una parola esclusa, finché non chiudi il programma.

Digita una parola e fai clic su **Aggiungi**, oppure seleziona delle parole e fai clic su **Rimuovi**. Una parola può stare in un solo elenco alla volta: aggiungerla a uno la toglie dall'altro. **Importa** prende le parole da un file di testo semplice con una parola per riga, e **Esporta** scrive l'elenco nello stesso tipo di file (UTF-8). Una riga che contiene uno spazio o un carattere di controllo, o che è più lunga di 100 lettere, viene esclusa, e la finestra di dialogo ti dice quante ne ha escluse. Un elenco può arrivare a 1 MB di testo. Nulla cambia finché non fai clic su **OK**. Gli elenchi sono tuoi, sono gli stessi in tutte le app di JeffOffice e non vengono mai salvati in un documento.

## Quando la correzione automatica cambia una parola

Quando la Correzione automatica cambia una parola mentre digiti, sotto il cursore compare un piccolo pulsante **Opzioni di correzione automatica**. Offre tre scelte. Quando il pulsante compare, un lettore di schermo annuncia che ci sono delle scelte, e la descrizione del pulsante indica come aprirle. Puoi anche premere **Alt+Maiusc+F10** per aprirle. È il comando **Menu Opzioni correzione automatica**, quindi si trova nella pagina Tastiera delle opzioni insieme agli altri comandi, e lì puoi assegnargli un altro tasto.

- **Annulla correzione automatica** rimette la parola come l'hai scritta. È un solo passaggio, quindi **Ripeti** applica di nuovo la modifica.
- Una scelta che interrompe la modifica. Dipende da che cosa ha cambiato la parola: **Interrompi sostituzione** toglie la voce dal tuo elenco di sostituzioni, **Mantieni come digitato** aggiunge una parola con due maiuscole ("THursday") alle parole che le conservano, e **Interrompi maiuscola** disattiva l'iniziale maiuscola per i nomi dei giorni, per la prima lettera delle frasi o per la prima lettera delle celle di tabella in tutto il documento, non solo per questa parola, e lo segnala (è lo stesso interruttore della finestra di dialogo Correzione automatica). Inoltre rimette la parola come l'hai scritta.
- **Opzioni di correzione automatica...** apre la finestra di dialogo Correzione automatica.

La scheda **Simboli matematici** della finestra di dialogo Correzione automatica ha un'opzione, **Sostituisci i nomi dei simboli matematici mentre digiti**, disattivata finché non la attivi. Quando è attiva, una barra rovesciata seguita da un nome, come \alpha, diventa il simbolo (α) quando digiti uno spazio o un segno di punteggiatura dopo di esso. Il nome deve iniziare una parola, quindi un percorso di cartella come C:\temp\pi resta come l'hai digitato. La scheda elenca tutti i nomi. Quando un nome è stato sostituito, la scelta del pulsante è **Interrompi sostituzione nomi matematici**, che disattiva l'opzione. Anche JeffDeck e JeffPub li modificano; JeffCrunch non cambia nulla in una cella.

Il pulsante scompare quando digiti, modifichi o sposti il cursore.

## Attivare o disattivare le linee rosse

Fai clic su **Revisione > Controlla ortografia durante la digitazione**. La stessa scelta si trova in **File > Opzioni > Correzione**, ed è l'unica scelta che usano tutte le app di JeffOffice. Lì puoi anche scegliere di saltare le parole in MAIUSCOLO e le parole con numeri, come 3ª. Inizialmente entrambe vengono saltate.

## Controllare la grammatica durante la digitazione

JeffWrite cerca anche errori di grammatica e di stile chiari nel testo. Un problema viene sottolineato con una linea blu punteggiata. L'ortografia mantiene la sua linea rossa ondulata, e una parola errata non viene mai segnalata come problema di grammatica. Questi sono gli errori che cerca:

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
- una virgola dopo l'anno di una data ("On June 5, 2020, we left"), una virgola dopo una città e uno stato ("in Austin, Texas, the heat"), e un trattino in un composto davanti a un sostantivo ("a well-known author")
- una "i" minuscola al posto di "I", e i giorni e i mesi in minuscolo

Preferisce perdere un errore piuttosto che segnalare un testo corretto, quindi una frase senza linea blu non è la garanzia che sia corretta.

Fai clic destro sul problema. Il menu indica che cosa non va, poi uno o più suggerimenti. Fai clic su un suggerimento per inserirlo nel testo, e premi Ctrl+Z per annullarlo. **Ignora questo problema** rimuove la linea solo da questo punto, fino a quando non chiudi JeffWrite. Le stesse parole in un altro punto mantengono la loro linea, e modificare altrove nel paragrafo non la fa ricomparire. **Ignora tutto** rimuove la linea da tutti i problemi con questo messaggio su queste parole.

Il controllo viene eseguito sul tuo computer, senza connessione a internet, in background: la digitazione non viene mai rallentata, e un paragrafo viene controllato poco dopo che smetti di scrivere al suo interno. Un paragrafo viene controllato fino ai suoi primi 100.000 caratteri. Un documento che richiede più controlli del limite smette di essere controllato, e la barra di stato lo segnala una volta; l'ortografia continua a funzionare.

**Quali lingue vengono controllate.** La grammatica viene controllata solo in inglese, in tutte le varianti regionali (americana, britannica, canadese, australiana e le altre). Il testo in qualsiasi altra lingua viene controllato solo per l'ortografia e non riceve segni grammaticali. Un paragrafo viene controllato nella lingua con cui è contrassegnato, e il testo senza lingua viene controllato come inglese. In un paragrafo con più lingue, viene controllato solo l'inglese e il resto viene saltato. Anche il testo che un file contrassegna come "da non controllare" viene saltato, così come le parole eliminate con le revisioni, il testo nascosto e i risultati dei campi (come i numeri di pagina). La grammatica viene controllata nel testo del documento, e non ancora nelle tabelle, nelle intestazioni, nei piè di pagina e nelle note.

Per disattivarla, fai clic su **Revisione > Controlla grammatica durante la digitazione**. La stessa scelta si trova in **File > Opzioni > Correzione**. È un'unica scelta per tutte le app di JeffOffice, e vale in ogni finestra. Quando è attiva, il riquadro Ortografia (F7) passa anche agli errori di grammatica dopo quelli di ortografia.

**Scegliere che cosa cercare.** Fai clic su **File > Opzioni > Correzione > Impostazioni grammatica** per scegliere i tipi di problemi: **Grammatica** (verbi che non concordano, forma sbagliata di un verbo, "a" e "an"), **Punteggiatura** (spazi, virgole e trattini in eccesso o mancanti), **Maiuscole**, **Parole confuse** (parole che suonano simili), **Ripetizioni** e **Stile**. **Stile** è disattivato finché non lo attivi. Non riguarda errori veri e propri, ma suggerisce: frasi di più di 40 parole, la forma passiva, tre frasi di seguito che iniziano con la stessa parola, e le locuzioni ridondanti ("in order to", "due to the fact that"). La scelta viene mantenuta quando fai clic su **OK** nelle Opzioni. Si applica subito alle linee blu e al riquadro Ortografia (F7) nelle finestre aperte di questa app, e alle altre app di JeffOffice al loro prossimo avvio.

**Che cosa rileva.** Errori con un'unica correzione chiara, ciascuno con la correzione come suggerimento che puoi accettare con un clic. Una parola che richiede un apostrofo ("dont", "isnt", "Im", "I cant"). Parole confuse ("it's" e "its" prima o dopo un sostantivo o un verbo, "your" e "you're", "their" e "they're", "It is to hot" al posto di "too hot", "apart of" al posto di "a part of"). Un verbo che non concorda o ha la forma sbagliata ("He do not know", "There was two cars", "I seen it", "could of" e "couldn't of" al posto di "could have", "suppose to"). Un numero davanti a un sostantivo al singolare ("two book"). Un modo di dire con una parola sbagliata ("bare with me", "wreck havoc"). Parole unite per errore ("eventhough", "infront"). Una frase che fa una domanda ma termina con un punto ("What do you want."), una lettera minuscola dopo un punto interrogativo o esclamativo, e una parola ripetuta a cavallo di un a capo. Con **Stile** attivo, suggerisce anche "anyway" al posto di "anyways" e "regarding" al posto di "in regards to". Segnala solo i casi chiari, quindi ne lascia sfuggire molti, e può sbagliare: se un suggerimento non è adatto alla tua frase, scegli Ignora questo problema. Non controlla i casi più complessi, come un verbo lontano dal suo soggetto.

## Lingue

JeffWrite controlla ogni porzione di testo nella sua lingua. Un file può indicare in quale lingua è scritto il testo, fino alla singola parola, e JeffWrite lo legge. Il testo che non indica nulla viene controllato nella lingua del documento. Il file indica questa lingua per l'intero documento, e un nuovo documento usa l'inglese americano.

Il testo in una lingua per cui JeffWrite non ha un dizionario non viene controllato. Non viene controllato neppure il testo contrassegnato come "non controllare ortografia".

**Impostare la lingua manualmente.** Seleziona il testo e fai clic su **Revisione > Lingua > Imposta lingua di correzione…** (oppure fai clic sulla lingua nella barra di stato). Scegli una lingua, poi fai clic su **OK**. Seleziona **Non controllare ortografia** per lasciare non controllati nomi o codici. Un file .docx conserva la lingua e il contrassegno insieme al testo.

**Lasciare che JeffWrite la rilevi mentre digiti.** Quando, dopo aver scritto frasi in una lingua diversa da quella del documento, ad esempio frasi in francese in un documento in inglese, fai una pausa, JeffWrite contrassegna quelle frasi con la lingua corrispondente, e la barra di stato lo indica per qualche secondo, poi mostra la lingua in corrispondenza del cursore. Le frasi che hai scritto prima nella lingua del documento non vengono modificate. Fai clic su **Annulla** se ha indovinato male: il paragrafo viene poi lasciato in pace finché il documento resta aperto. Controlla solo il testo che non ha una lingua propria, quindi il testo che hai contrassegnato, o quello contrassegnato "non controllare ortografia", non viene mai modificato. Un nuovo paragrafo che inizi con Invio è nella lingua del documento, e se torni alla lingua del documento dopo le frasi contrassegnate, il contrassegno viene tolto da ciò che digiti. Non fa nulla mentre Revisioni è attivo, e non cambia mai l'inglese (Stati Uniti) in inglese (Regno Unito) né viceversa. Usa solo i dizionari forniti con JeffWrite, e nulla viene inviato da nessuna parte. Servono circa sei parole diverse per decidere. La lingua non viene salvata in un file .rtf, e salvando in questo formato viene segnalato. Per disattivarla, deseleziona **Rileva la lingua mentre digiti** in **File > Opzioni > Avanzate**.

I 31 dizionari sono: inglese (americano, britannico, canadese e australiano), spagnolo (21 regioni, tra cui Messico e Spagna), francese, tedesco, italiano, olandese e portoghese (Brasile e Portogallo).

## Che cosa non viene ancora controllato

Le sottolineature rosse compaiono nel testo, nelle celle delle tabelle e in un'intestazione, un piè di pagina o una nota mentre la modifichi. Non compaiono ancora nelle caselle di testo, ma il riquadro Ortografia le attraversa.

## Vedi anche

- [Benvenuto in JeffWrite](start)
- [Stampa](print)
