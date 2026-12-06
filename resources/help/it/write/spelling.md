# Verifica ortografia

<!-- keywords: ortografia, controllo ortografia, correttore ortografico, parola errata, sottolineatura rossa, linea ondulata, suggerimenti, ignora, ignora tutto, aggiungi al dizionario, dizionario personalizzato, dizionario, lingua, correzione, revisione, F7, verifica ortografia durante la digitazione, maiuscole, numeri, grammatica, controllo grammaticale, stile, linea blu, linea punteggiata, verifica grammatica durante la digitazione -->

JeffWrite controlla l'ortografia mentre scrivi. Una parola che non è nel dizionario viene sottolineata con una linea rossa ondulata. Il controllo viene eseguito sul tuo computer, senza connessione a internet, e conosce 31 lingue e varianti regionali.

## Mentre scrivi

- Una linea rossa ondulata indica che il dizionario non contiene la parola. La parola potrebbe comunque essere corretta. Nomi e parole nuove spesso mancano. I nomi delle app di JeffOffice (JeffWrite, JeffPub, JeffDeck, JeffOffice, JeffCrunch, JeffDrive, JeffMail e JeffBase) e LLC non vengono mai segnati, in nessuna lingua, con o senza la "s" finale.
- La parola che stai scrivendo non viene segnalata finché non passi oltre, così una parola a metà non lampeggia.
- Le linee compaiono solo sullo schermo. Non vengono mai stampate e non finiscono in un PDF.

Per correggere una parola, fai **clic destro** su di essa. Il menu mostra queste scelte sopra quelle abituali:

- Fino a sei **suggerimenti**, il migliore per primo, in grassetto. Fai clic su uno di essi per sostituire la parola. È un'unica operazione, quindi **Ctrl+Z** la annulla.
- **Ignora tutto** lascia invariata quella parola, ovunque compaia, finché non chiudi JeffWrite.
- **Aggiungi al dizionario** insegna a JeffWrite la parola in modo permanente. La parola viene salvata in un piccolo file nella cartella di JeffOffice dell'utente, e tutte le app di JeffOffice la usano. Per vedere o modificare l'elenco delle parole, vedi Le tue parole, più avanti.

Se il dizionario non ha alcun suggerimento, il menu lo indica.

## Scorrere gli errori di ortografia

Premi **F7** oppure fai clic su **Revisione > Ortografia**. Si apre il riquadro Ortografia a destra. Mostra la prima parola errata dopo il cursore, selezionata nel testo, con la riga in cui si trova e un elenco di suggerimenti.

- **Cambia** sostituisce la parola con il suggerimento scelto. Fai doppio clic su un suggerimento per ottenere lo stesso risultato.
- **Cambia tutto** applica la modifica a ogni copia della parola nei punti che il riquadro attraversa, elencati più sotto. È un'unica operazione, quindi **Ctrl+Z** annulla tutte le modifiche, ovunque si trovassero. Al termine, il riquadro indica quante parole ha cambiato e in quanti punti. Il testo, ogni casella di testo, ogni nota e ogni intestazione o piè di pagina contano come un punto ciascuno.
- **Ignora** salta questa parola. La sua linea rossa resta.
- **Ignora tutto** e **Aggiungi al dizionario** funzionano come nel menu del clic destro.

Il riquadro parte dalla posizione del cursore: nel testo, oppure nella casella di testo, nella nota o nell'intestazione o piè di pagina che stai modificando. Prosegue prima attraverso il testo del documento, tabelle comprese, poi attraverso le caselle di testo, poi le note a piè di pagina, infine le intestazioni e i piè di pagina. Quando una parola si trova in una casella di testo, in una nota o in un'intestazione o piè di pagina, JeffWrite apre quel punto per la modifica, come fa Trova, così vedi la parola dove si trova. Un'intestazione o un piè di pagina che non compare su nessuna pagina viene saltato, e **Cambia tutto** lo lascia invariato. Dal cursore il riquadro arriva alla fine di quel punto, poi continua negli altri nell'ordine indicato, e poi ricomincia dall'inizio, fino al punto in cui era partito. **Cambia** è un'unica operazione annullabile, e anche **Cambia tutto** è un'unica operazione, che agisce su ogni punto attraversato dal riquadro. Una parola in una nota di chiusura può essere ignorata o aggiunta al dizionario, ma non può essere cambiata. Quando non ne restano altre, il riquadro indica che il controllo ortografico è completato. Quando l'ortografia è finita, prosegue con i problemi di grammatica e stile (vedi Verifica grammatica, più sotto).

## Conta gli errori nella barra di stato

La barra di stato mostra quanti errori di ortografia e grammatica contiene il documento, ad esempio **3 errori di correzione**. Fai clic su di essa per selezionare l'errore successivo dopo il cursore. Quando arrivi all'ultimo, un clic riporta al primo.

JeffWrite conta mentre lavori, un po' alla volta, e ricontrolla solo i paragrafi che modifichi. In un documento lungo il conteggio mostra un segno più, ad esempio **120+ errori di correzione**, finché ogni paragrafo non è stato controllato. Una parola segnata sia dal controllo ortografico sia da quello grammaticale viene contata due volte. Gli errori grammaticali vengono contati per i paragrafi già esaminati dal controllo grammaticale, quindi quel numero può aumentare man mano che scorri. Il conteggio è nascosto quando il controllo ortografico e quello grammaticale sono entrambi disattivati.

## Le tue parole

Fai clic su **File > Opzioni > Correzione > Dizionario personalizzato** per vedere e modificare le tue parole. La finestra contiene due elenchi, ciascuno con una casella **Trova** per restringerlo:

- **Parole aggiunte** sono le parole che hai insegnato a JeffWrite. Sono accettate in ogni lingua.
- **Parole escluse** sono parole che vuoi far segnalare come errate, anche se un dizionario le accetta, ad esempio una parola che sbagli sempre. Vengono segnate ovunque compaiano, con qualsiasi uso di maiuscole, e non vengono mai proposte come suggerimento. Un'escluded parola è esattamente quella parola, non le sue altre forme: escludere "casa" non segna "case". Aggiungere una parola al dizionario, dal riquadro, dal menu del clic destro o dalla finestra, la toglie dall'elenco delle escluse. **Ignora tutto** funziona ancora su una parola esclusa fino alla chiusura del programma.

Digita una parola e fai clic su **Aggiungi**, oppure seleziona delle parole e fai clic su **Rimuovi**. Una parola sta in un solo elenco alla volta: aggiungerla a uno la toglie dall'altro. **Importa** prende le parole da un file di testo semplice con una parola per riga, ed **Esporta** scrive l'elenco nello stesso tipo di file (UTF-8). Una riga con uno spazio o un carattere di controllo, o più lunga di 100 lettere, viene esclusa, e la finestra ti dice quante ne ha escluse. Un elenco può arrivare a 1 MB di testo. Nulla cambia finché non fai clic su **OK**. Gli elenchi sono tuoi, sono gli stessi in ogni app di JeffOffice e non vengono mai salvati in un documento.

## Quando la correzione automatica modifica una parola

Quando la correzione automatica modifica una parola mentre scrivi, sotto il cursore compare un piccolo pulsante **Opzioni correzione automatica**. Offre tre scelte. Quando il pulsante compare, uno screen reader annuncia che ci sono delle scelte, e la descrizione del pulsante indica come aprirle. Puoi anche premere **Alt+Maiusc+F10** per aprirle. È il comando **Menu Opzioni correzione automatica**, quindi si trova nella pagina Tastiera delle opzioni insieme agli altri comandi, e lì puoi assegnargli un altro tasto.

- **Annulla correzione automatica** ripristina la parola come l'hai scritta. È un'unica operazione, quindi **Ripeti** applica di nuovo la modifica.
- Una scelta che blocca la modifica. Dipende da cosa ha cambiato la parola: **Interrompi sostituzione** toglie la voce dal tuo elenco di sostituzioni, **Mantieni come digitato** aggiunge alle parole che mantengono le maiuscole una parola con due maiuscole iniziali ("THursday"), e **Interrompi maiuscole** disattiva la maiuscola per i nomi dei giorni, per la prima lettera delle frasi o per la prima lettera delle celle di tabella in tutto il documento, non solo per questa parola, e lo segnala (è lo stesso interruttore della finestra Correzione automatica). Anche in questi casi la parola viene ripristinata come l'hai scritta.
- **Opzioni correzione automatica...** apre la finestra Correzione automatica.

La scheda **Simboli matematici** della finestra Correzione automatica contiene un'opzione, **Sostituisci i nomi dei simboli matematici durante la digitazione**, disattivata finché non la attivi. Con l'opzione attiva, una barra rovesciata seguita da un nome, come \alpha, diventa il simbolo (α) quando digiti uno spazio o un segno dopo di essa. Il nome deve iniziare una parola, quindi un percorso di cartella come C:\temp\pi resta come l'hai digitato. La scheda elenca tutti i nomi. Quando un nome è stato sostituito, la scelta del pulsante è **Interrompi sostituzione nomi matematici**, che disattiva l'opzione. JeffDeck e JeffPub li modificano allo stesso modo; JeffCrunch non modifica nulla in una cella.

Il pulsante scompare quando digiti, modifichi o sposti il cursore.

## Attivare o disattivare le linee rosse

Fai clic su **Revisione > Verifica ortografia durante la digitazione**. La stessa scelta si trova in **File > Opzioni > Correzione**, ed è una scelta unica per tutte le app di JeffOffice. Lì puoi anche scegliere di saltare le parole in MAIUSCOLO e le parole con numeri, come 3º. Inizialmente entrambe vengono saltate.

## Verifica grammatica durante la digitazione

JeffWrite cerca anche errori grammaticali e di stile evidenti nel testo. Un problema viene sottolineato con una linea blu punteggiata. L'ortografia mantiene la sua linea rossa ondulata, e una parola errata non viene mai segnata come problema grammaticale. Ecco gli errori che cerca:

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
- una virgola dopo l'anno di una data ("On June 5, 2020, we left"), una virgola dopo città e stato ("in Austin, Texas, the heat"), e un trattino in un composto prima di un sostantivo ("a well-known author")
- una "i" minuscola al posto di "I", e i giorni e i mesi in minuscolo

Preferisce non segnalare un errore piuttosto che segnare un testo corretto, quindi una frase senza linea blu non è una garanzia che sia corretta.

Fai clic destro sul problema. Il menu indica che cosa non va, poi uno o più suggerimenti. Fai clic su un suggerimento per inserirlo nel testo, e premi Ctrl+Z per annullarlo. **Ignora questo problema** rimuove la linea solo da questo punto, fino alla chiusura di JeffWrite. Le stesse parole in un altro punto mantengono la loro linea, e modificare altro nello stesso paragrafo non la fa riapparire. **Ignora tutto** rimuove la linea da ogni problema con questo messaggio su queste parole.

Il controllo viene eseguito sul tuo computer, senza connessione a internet, in background: la digitazione non viene mai rallentata, e un paragrafo viene controllato poco dopo che smetti di scriverci. Un paragrafo viene controllato fino ai suoi primi 100.000 caratteri. Un documento che richiede più controlli del limite smette di essere controllato, e la barra di stato lo segnala una volta; l'ortografia continua a funzionare.

**Quali lingue vengono controllate.** La grammatica viene controllata solo in inglese, in ogni variante regionale (americana, britannica, canadese, australiana e le altre). Il testo in qualsiasi altra lingua viene controllato solo per l'ortografia e non riceve segnalazioni grammaticali. Un paragrafo viene controllato nella lingua con cui è contrassegnato, e il testo senza lingua viene controllato come inglese. In un paragrafo con più lingue, viene controllato solo l'inglese e il resto viene saltato. Anche il testo che un file contrassegna come "non controllare" viene saltato, così come le parole eliminate da una modifica registrata, il testo nascosto e i risultati dei campi (come i numeri di pagina). La grammatica viene controllata nel testo del documento, e non ancora nelle tabelle, nelle intestazioni, nei piè di pagina e nelle note.

Per disattivarla, fai clic su **Revisione > Verifica grammatica durante la digitazione**. La stessa scelta si trova in **File > Opzioni > Correzione**. È una scelta unica per tutte le app di JeffOffice, ed è uguale in ogni finestra. Il riquadro Ortografia (F7), quando è attiva, esamina i problemi grammaticali dopo quelli ortografici.

**Scegliere che cosa cercare.** Fai clic su **File > Opzioni > Correzione > Impostazioni grammatica** per scegliere i tipi di problemi: **Grammatica** (verbi che non concordano, forma sbagliata di un verbo, "a" e "an"), **Punteggiatura** (spazi, virgole e trattini in eccesso o mancanti), **Maiuscole**, **Parole confuse** (parole che suonano simili), **Ripetizioni** e **Stile**. **Stile** è disattivato finché non lo attivi. Non segnala errori, ma propone miglioramenti: frasi di più di 40 parole, la forma passiva, tre frasi di seguito che iniziano con la stessa parola, e locuzioni prolisse ("in order to", "due to the fact that"). La scelta viene mantenuta quando fai clic su **OK** nelle Opzioni. Si applica subito alle linee blu e al riquadro Ortografia (F7) nelle finestre aperte di questa app, e alle altre app di JeffOffice al loro prossimo avvio.

**Che cosa rileva.** Errori con un'unica correzione evidente, ciascuno con la correzione come suggerimento che puoi accettare con un solo clic. Una parola che richiede un apostrofo ("dont", "isnt", "Im", "I cant"). Parole confuse ("it's" e "its" prima o dopo un sostantivo o un verbo, "your" e "you're", "their" e "they're", "It is to hot" al posto di "too hot", "apart of" al posto di "a part of"). Un verbo che non concorda o ha la forma sbagliata ("He do not know", "There was two cars", "I seen it", "could of" e "couldn't of" al posto di "could have", "suppose to"). Un numero prima di un sostantivo al singolare ("two book"). Un modo di dire con una parola sbagliata ("bare with me", "wreck havoc"). Parole unite per errore ("eventhough", "infront"). Una frase che fa una domanda ma termina con un punto ("What do you want."), una lettera minuscola dopo un punto interrogativo o esclamativo, e una parola ripetuta a cavallo di un a capo. Con **Stile** attivo, suggerisce anche "anyway" al posto di "anyways" e "regarding" al posto di "in regards to". Segnala solo i casi più chiari, quindi ne perde molti e può sbagliare: quando un suggerimento non è adatto alla tua frase, scegli Ignora questo problema. Non controlla i casi più difficili, come un verbo lontano dal suo soggetto.

## Lingue

JeffWrite controlla ogni porzione di testo nella propria lingua. Un file può indicare la lingua del testo fino a una singola parola, e JeffWrite la legge. Il testo che non indica nulla viene controllato nella lingua del documento. Il file fornisce la lingua per l'intero documento, e un documento nuovo usa l'inglese americano.

Il testo in una lingua per cui JeffWrite non ha un dizionario non viene controllato. Non viene controllato neanche il testo che un file contrassegna "non controllare ortografia". Non puoi ancora cambiare la lingua del testo in JeffWrite, ma il programma mantiene ciò che indica il file.

I 31 dizionari sono quelli di inglese (americano, britannico, canadese e australiano), spagnolo (21 varianti regionali, tra cui Messico e Spagna), francese, tedesco, italiano, olandese e portoghese (Brasile e Portogallo).

## Che cosa non è ancora controllato

Le linee rosse compaiono nel testo, nelle celle delle tabelle e in un'intestazione, in un piè di pagina o in una nota mentre la modifichi. Non compaiono ancora nelle caselle di testo, ma il riquadro Ortografia le esamina.

## Vedi anche

- [Benvenuto in JeffWrite](start)
- [Stampa](print)
