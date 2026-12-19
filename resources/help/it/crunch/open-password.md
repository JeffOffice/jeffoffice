# Aprire cartelle di lavoro protette da password

<!-- keywords: password, protetto, protetta, cifrato, cifratura, apri, bloccato, password errata, annulla, xlsx, xls, ods, protezione file, password predefinita, privato, riservato -->

Alcune cartelle di lavoro vengono protette da una password al momento del salvataggio: senza di essa nessun programma può leggere ciò che si trova nel file. Questo è diverso da **Proteggi foglio** e **Proteggi cartella di lavoro** (vedi [Proteggere un foglio o la cartella di lavoro](protect)), che impediscono soltanto le modifiche. Una cartella di lavoro protetta da password non può essere aperta affatto finché la password non viene digitata. Questa pagina spiega come aprirne una e come crearne una.

## Aprire una cartella protetta

Apri il file come qualsiasi altro: premi **{key:Apri}**, scegli il file oppure trascinalo nella finestra. JeffCrunch riconosce che il file è protetto e chiede la password prima di leggere qualsiasi cosa:

1. Digita la password nella casella con la scritta **Questo file è protetto da password.** I caratteri appaiono come puntini.
2. Fai clic su **Apri**.

Se la password non è quella giusta, JeffCrunch lo segnala e chiede di nuovo, quante volte vuoi. Fai clic su **Annulla** per interrompere: non viene aperto nulla e le cartelle di lavoro già aperte restano come sono. Le password sono esatte: le lettere maiuscole, gli spazi e gli accenti contano.

JeffCrunch non scrive la password da nessuna parte. La conserva in memoria mentre la cartella di lavoro è aperta, così che **Salva** possa proteggere di nuovo il file, e la cancella quando chiudi la cartella di lavoro. La volta successiva che apri il file, ti chiede di nuovo la password.

## Che cosa si può aprire

- **Cartelle di lavoro .xlsx e .xlsm** protette in uno dei due modi usati dal programma originale a partire dal 2007: il più recente (chiave a 128, 192 o 256 bit; JeffCrunch verifica anche che il file non sia stato modificato dopo la protezione) e il precedente (AES con chiave a 128, 192 o 256 bit).
- **Cartelle di lavoro .xls** protette in uno dei tre modi previsti da quel formato: la semplice offuscazione dei file più vecchi, quella a 40 bit e quella più robusta che usa il servizio di chiavi del computer.
- **Fogli di calcolo .ods** protetti da password, in tutti e tre i modi con cui altri programmi li scrivono: il più recente (le versioni recenti bloccano l'intero file con una chiave a 256 bit e ricavano la chiave dalla password con un metodo volutamente lento e che usa molta memoria, quindi l'apertura di questi file richiede qualche istante in più), quello a 256 bit delle versioni precedenti e il più vecchio.

I file .xls più vecchi hanno limiti sulla password stessa. La semplice offuscazione dei file più vecchi usa solo i primi 15 caratteri di una password e può contenere solo lettere, cifre e segni del set di caratteri occidentale (Latin-1): una password con altre lettere (come greche o cinesi) non viene mai riconosciuta come corretta. Il tipo a 40 bit accetta qualsiasi lettera, ma usa solo i primi 16 caratteri. Quando JeffCrunch scrive una copia .xls con password, usa il modo più robusto (quello che impiega il servizio di chiavi del computer, con chiave a 128 bit), perché gli altri due sono più deboli. Questo modo usa i primi 255 caratteri della password, che possono essere lettere di qualsiasi tipo.

Alcuni file sono bloccati con una password che tutti conoscono, in modo che possano essere aperti da chiunque ma non modificati per errore. JeffCrunch li apre senza chiedere nulla.

## Quando un file non si apre

- **"La password non è corretta."** La password digitata non è quella con cui il file è stato protetto. Riprova prestando attenzione alle maiuscole e agli spazi; JeffCrunch non può recuperare una password smarrita.
- **"Questo file è protetto in un modo che questo programma non può aprire."** Il file è bloccato da qualcosa di diverso da una password (per esempio una chiave contenuta in un certificato), oppure in una forma che JeffCrunch non legge.
- **"La protezione con password di questo file richiede più memoria o tempo di quanto questo programma consenta, quindi non viene aperto."** Un file creato da una versione recente del programma stabilisce quanta memoria e quanto tempo servono per verificare la password. JeffCrunch accetta fino a dieci volte quanto impostato dal programma che lo ha creato (640 MiB di memoria), così che un file costruito per occupare il computer non possa farlo. Un file creato dal programma stesso rientra ampiamente in questo limite.
- **"Il file è danneggiato, oppure è stato modificato dopo la protezione."** La password era giusta, ma il contenuto del file non è quello che era stato protetto: è stato troncato, danneggiato o modificato da un altro programma. Copialo di nuovo dall'originale.

## Salvare con una password

Fai clic su **File**, poi su **Proteggi con password** (oppure **Revisione > Proteggi con password**), digita la password due volte e fai clic su **Proteggi**. La cartella di lavoro viene scritta protetta al prossimo salvataggio: chiunque apra il file deve digitare la password. Per cambiare la password, scegli di nuovo lo stesso comando e digitane una nuova; per toglierla, fai clic su **Rimuovi password** e salva.

Una cartella di lavoro aperta con una password la mantiene mentre è aperta, quindi **Salva** scrive di nuovo il file protetto con la stessa password. JeffCrunch conserva la password in memoria solo finché chiudi la cartella di lavoro, poi la cancella. Il file aperto con la password non rimane senza protezione per errore: una copia salvata come file .xls è protetta con la stessa password nel modo più robusto di .xls, mentre una copia salvata come .ods o .ots è protetta con la password secondo lo standard OpenDocument, così altri programmi che seguono quegli standard possono aprire la copia con la password. Una copia in testo non può essere protetta, quindi JeffCrunch ti avvisa prima che la copia non sarà protetta, e puoi annullare.

Usa una password lunga e conservala in un posto sicuro: nessuno, nemmeno noi, può aprire il file senza di essa.
