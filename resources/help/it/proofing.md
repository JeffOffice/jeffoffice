# Controllo ortografia, sinonimi, ricerca e sillabazione

<!-- keywords: controllo ortografia, ortografia, correzione ortografica, sinonimi, thesaurus, ricerca, dizionario, lingua di correzione, sillabazione, sillabare, traduci, correzione automatica, parola errata, sottolineatura rossa ondulata, lingua, grammatica, controllo grammaticale, stile, sottolineatura blu, linea puntinata, verifica grammatica durante la digitazione -->

La scheda **Revisione** contiene gli strumenti che ti aiutano a scrivere le parole giuste.

## Controllare l'ortografia durante la digitazione

JeffPub mette una sottolineatura rossa ondulata sotto una parola che non riconosce. Fai clic con il pulsante destro del mouse sulla parola per scegliere un suggerimento, selezionare **Ignora tutto** (per questa sessione) oppure **Aggiungi al dizionario**.

Per disattivare questa funzione, fai clic sulla freccia accanto a **Revisione > Strumenti di correzione > Controllo ortografia** e fai clic su **Controlla ortografia durante la digitazione**. La stessa opzione si trova in **File > Opzioni > Strumenti di correzione**. È un'unica impostazione per tutte le app di JeffOffice e per tutte le finestre, e JeffPub la ricorda alla prossima apertura del programma.

## Le tue parole

Fai clic su **File > Opzioni > Strumenti di correzione > Dizionario personalizzato** per vedere le parole che hai aggiunto e per aggiungerle, rimuoverle, cercarle, importarle o esportarle. La stessa finestra contiene un elenco di **Parole escluse**: parole che vengono sempre segnalate come errate, anche se un dizionario le accetta, e che non vengono mai proposte come suggerimenti. Un'parola esclusa vale solo nella forma esatta, non nelle sue altre forme; aggiungere una parola al dizionario la toglie dall'elenco delle parole escluse. Importazione ed esportazione usano un file di testo semplice con una parola per riga (UTF-8). Gli elenchi sono gli stessi in tutte le app di JeffOffice e non vengono mai salvati in un documento.

## Controllare la grammatica durante la digitazione

JeffPub cerca anche chiari errori di grammatica e di stile nel testo, nelle caselle di testo, nelle forme e nelle tabelle. Un problema viene evidenziato con una linea blu puntinata, mentre una parola errata mantiene la sottolineatura rossa ondulata. Fai clic con il pulsante destro del mouse sul problema per vedere che cosa non va e scegliere un suggerimento, oppure seleziona **Ignora questo problema** o **Ignora tutto**. Il testo in una lingua non controllata e il testo contrassegnato come "non controllare" viene saltato. Per disattivare la funzione, fai clic su **File > Opzioni > Strumenti di correzione** e deseleziona **Verifica grammatica durante la digitazione**. È un'unica impostazione per tutte le app di JeffOffice.

**Quali lingue vengono controllate.** La grammatica viene controllata solo in inglese, in tutte le varianti regionali (americano, britannico, canadese, australiano e le altre). Il testo in qualsiasi altra lingua viene controllato solo per l'ortografia e non riceve segni grammaticali. Un paragrafo viene controllato nella lingua con cui è contrassegnato; il testo senza lingua viene controllato come inglese, a meno che la maggior parte delle sue parole non sia inglese, come in un brano in un'altra lingua che nessuno ha contrassegnato. Gli spazi multipli e gli spazi prima dei segni di punteggiatura vengono cercati solo nelle frasi, non in titoli, didascalie, elenchi di nomi, celle di tabella che non sono frasi complete o citazioni. In un paragrafo con più lingue viene controllato solo l'inglese, mentre il resto viene saltato. Anche il testo che un file contrassegna come "non controllare" viene saltato.

**Scegliere che cosa cercare.** Fai clic su **File > Opzioni > Strumenti di correzione > Impostazioni grammatica** per scegliere i tipi di problemi: **Grammatica** (verbi non concordati, forma errata di un verbo, "un" e "una"), **Punteggiatura** (spazi in più o mancanti, virgole e trattini), **Maiuscole**, **Parole confuse** (parole che suonano simili), **Ripetizioni** e **Stile**. **Stile** è disattivato finché non lo attivi. Non segnala errori veri e propri, ma suggerisce: frasi di più di 40 parole, la forma passiva, tre frasi di seguito che iniziano con la stessa parola e locuzioni prolisse ("al fine di", "a causa del fatto che"). La scelta resta valida quando fai clic su **OK** nelle Opzioni. Si applica subito alle linee blu e al riquadro Controllo ortografia (F7) nelle finestre aperte di questa app, e alle altre app di JeffOffice alla loro prossima apertura.

**Che cosa individua.** Errori con un'unica correzione evidente, ciascuno con la correzione tra i suggerimenti che puoi accettare con un clic. Una parola che richiede un apostrofo ("dont", "isnt", "Im", "I cant"). Parole confuse ("it's" e "its" prima o dopo un sostantivo o un verbo, "your" e "you're", "their" e "they're", "It is to hot" per "too hot", "apart of" per "a part of"). Un verbo non concordato o in forma errata ("He do not know", "There was two cars", "I seen it", "could of" e "couldn't of" per "could have", "suppose to"). Un numero prima di un sostantivo al singolare ("two book"). Un modo di dire con una parola sbagliata ("bare with me", "wreck havoc"). Parole unite ("eventhough", "infront"). Una frase che fa una domanda ma termina con un punto ("What do you want."), una lettera minuscola dopo un punto interrogativo o esclamativo, e una parola ripetuta a cavallo di un'interruzione di riga. Con **Stile** attivo, suggerisce anche "anyway" al posto di "anyways" e "regarding" al posto di "in regards to". Segnala solo i casi chiari, quindi ne perde molti e può sbagliare: quando un suggerimento non è adatto alla tua frase, scegli Ignora questo problema. Non controlla i casi più complessi, come un verbo lontano dal suo soggetto.

## Controllare tutta la pubblicazione

1. Fai clic su **Revisione > Strumenti di correzione > Controllo ortografia**, oppure premi F7.
2. La finestra **Controllo ortografia** mostra la prima parola problematica sotto **Non presente nel dizionario**, con i **Suggerimenti** sotto.
3. Scegli un suggerimento oppure digita la tua correzione in **Cambia in**.
4. Fai clic su **Cambia** per questa parola oppure su **Cambia tutto** per ogni corrispondenza. Fai clic su **Ignora** per saltarla, su **Ignora tutto** per saltarla per questa sessione, oppure su **Aggiungi** per salvarla nel tuo elenco di parole.

JeffPub controlla ogni casella di testo, forma e tabella, partendo dalla prima pagina. Con **Verifica grammatica durante la digitazione** attiva, il controllo prosegue con i problemi grammaticali dopo quelli ortografici e mostra che cosa non va al posto di **Non presente nel dizionario**. Al termine lo comunica. Vengono saltate le parole in MAIUSCOLO e quelle con numeri. Puoi modificare questo comportamento nella scheda **Strumenti di correzione** di **File > Opzioni** (la finestra **Opzioni di JeffPub**).

## Impostare la lingua

Il controllo ortografico e la sillabazione automatica seguono la lingua del testo. Il testo senza lingua impostata viene controllato come inglese (Stati Uniti). JeffPub ha dizionari per inglese (Stati Uniti, Regno Unito, Canada e Australia), spagnolo (21 varianti regionali, dall'Argentina al Venezuela, incluse Messico e Spagna), francese, tedesco, italiano, olandese e portoghese (Brasile e Portogallo).

1. Seleziona il testo.
2. Fai clic su **Revisione > Lingua > Imposta lingua di correzione…**
3. Scegli una lingua, poi fai clic su **OK**. Per trovarla, digita parte del suo nome in **Cerca per nome**. Seleziona **Non controllare ortografia** per testi come nomi o codici.

L'elenco contiene tutte le lingue, in ordine alfabetico. Quelle con un dizionario riportano **controllata per l'ortografia**. Il testo in un'altra lingua non viene controllato, ma mantiene la sua lingua quando lo salvi come pubblicazione JeffPub.

## Trovare una parola migliore

- **Thesaurus:** fai clic in una parola, poi fai clic su **Revisione > Strumenti di correzione > Thesaurus** (MAIUSC+F7). Scegli un sinonimo, cioè una parola di significato simile. Fai clic su **Inserisci** per sostituire la tua parola. **Cerca** cerca il sinonimo che hai scelto.
- **Ricerca:** fai clic su **Revisione > Strumenti di correzione > Ricerca** (ALT+F7) per aprire il riquadro **Ricerca**. Digita una parola in **Cerca** e fai clic su **Cerca**.

Entrambi usano un thesaurus integrato in JeffPub, solo in inglese. Nulla di ciò che digiti viene inviato online.

## Sillabazione

La sillabazione divide le parole lunghe con un trattino alla fine di una riga, così le righe risultano più uniformi. Le nuove caselle di testo sono sillabate per impostazione predefinita. Per cambiare questa impostazione per le nuove caselle, vedi **Sillaba automaticamente nelle nuove caselle di testo** nella scheda **Avanzate** di **File > Opzioni** (la finestra **Opzioni di JeffPub**).

Per modificare un singolo testo, fai clic nella sua casella di testo e fai clic su **Revisione > Controlla > Sillabazione…** (CTRL+MAIUSC+H). Puoi anche usare **Casella di testo > Testo > Sillabazione**. Nella finestra **Sillabazione**:

- **Sillaba automaticamente questo testo** attiva o disattiva la funzione.
- **Area di sillabazione** indica quanto spazio vuoto può restare alla fine di una riga prima che JeffPub spezzi una parola.
- **Inserisci trattino di sillabazione facoltativo** aggiunge un trattino nella posizione del cursore. Appare solo se la parola si spezza in quel punto.
- **Aggiungi trattini facoltativi** ne aggiunge uno in ogni punto in cui una parola lunga può spezzarsi.

## Tradurre il testo

Seleziona del testo e fai clic su **Revisione > Lingua > Traduci**. Il riquadro Traduci lo traduce sul tuo computer e può sostituire il testo oppure aggiungere la traduzione sotto di esso. Vedi [Traduci il testo](translate).

## Argomenti correlati

- [Trovare e sostituire testo](find-replace)
- [La scheda Revisione](tab-review)
- [Aggiungere e formattare caselle di testo](text-boxes)
