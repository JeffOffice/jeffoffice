# Lavorare con i file .pub

<!-- keywords: pub, .pub, file pub, apri pub, salva pub, converti, compatibilità, importa, vecchie pubblicazioni, altri programmi, jpub, formato, font mancanti, backup originale, formato file, file pub, carattere mancante, copia di sicurezza -->

Un file .pub è una pubblicazione creata con altri programmi di desktop publishing. JeffPub apre i file .pub creati dal 1998. Può anche salvare il tuo lavoro come file .pub. Il formato proprio di JeffPub è .jpub.

## Aprire un file .pub

1. Premi Ctrl+O, oppure fai clic su **File > Apri**.
2. Fai clic su **Sfoglia**, scegli il file .pub e fai clic su **Apri**.

Puoi anche trascinare il file nella pagina. Vengono importati testo, immagini, forme e tabelle, insieme alle caselle di testo collegate. La maggior parte delle pagine appare simile all'originale, ma non tutti i dettagli corrispondono ancora. Alcune caselle di testo possono terminare una o due parole prima o dopo rispetto a prima.

Un file .pub può contenere i caratteri con cui è impostato il testo. JeffPub li legge quando apre il file e li usa per disegnare il testo, quindi un carattere che non è installato sul tuo computer viene mostrato come l'autore lo aveva impostato. Questi caratteri sono usati solo per quella pubblicazione, mentre è aperta. Non vengono mai installati sul computer e scompaiono quando chiudi la pubblicazione. JeffPub conserva i caratteri incorporati e li scrive di nuovo quando salvi la pubblicazione come file .pub o .jpub. Se un carattere è presente sul tuo computer, JeffPub usa la tua copia. JeffPub non usa un carattere incorporato la cui licenza del produttore vieta l'incorporamento, un carattere danneggiato o un carattere troppo grande o oltre il limite consentito per un file. Per questi caratteri, e per un carattere che non è incorporato nel file né presente sul computer, JeffPub usa un carattere aperto simile. Se JeffPub ha qualcosa da segnalarti dopo l'apertura, un messaggio compare nella barra di stato in fondo alla finestra.

Se il file non si apre, JeffPub ti avvisa che potrebbe essere danneggiato oppure usare funzioni che non sa ancora leggere. Lo stesso vale per un file che contiene testo o forme, ma nessuno di questi elementi può essere posizionato da JeffPub su una pagina: il file non viene aperto come pagine vuote, così non rischi di sovrascriverlo per errore, e resta com'era.

## Controllare il risultato

L'apertura è una conversione, quindi controlla ogni pagina. Verifica le interruzioni di riga, i caratteri e le immagini. Usa [Verifica struttura](design-checker) per trovare il testo che non entra.

## Salvare come file .pub

- Fai clic su **File > Esporta**, quindi su **Salva come file .pub**.
- Oppure fai clic su **File > Salva con nome** e scegli **File di pubblicazione .pub (*.pub)** in **Salva come tipo**.

Quando JeffPub salva un file .pub, può scrivere pagine, caselle di testo e caselle di testo collegate, formattazione del testo, forme, linee, immagini, tabelle, riempimenti, ombreggiature, Testo artistico, stili, opuscoli, biglietti piegati, buste, numeri di pagina e collegamenti. Se un elemento non ha una forma in formato .pub, JeffPub ti indica quanti oggetti ha escluso. Questi oggetti restano nella pubblicazione e vengono conservati quando salvi come file .jpub. Anche i commenti non hanno una forma in formato .pub: JeffPub ti segnala che li ha esclusi, e vengono conservati solo nei file .jpub. Per saperne di più, consulta l'argomento Commenti di questa Guida.

## Proteggere l'originale

Quando apri un file .pub e premi Ctrl+S, JeffPub scrive le modifiche nello stesso file .pub. Per conservare al sicuro l'originale:

- Attiva **Crea sempre una copia di backup** in **File > Opzioni**, nella scheda **Salvataggio**. JeffPub conserverà così il file precedente con il nome "Backup di" seguito dal nome originale.
- Oppure inizia con **File > Salva con nome** e salva un file .jpub. Un file .jpub conserva tutto.

Conserva i file originali finché non sei sicuro che quelli nuovi siano corretti.

## Argomenti correlati

- [Aprire e salvare pubblicazioni](open-save)
- [Salvare come immagine, pagina Web o e-book](export)
- [Modificare le impostazioni di JeffPub](options)
