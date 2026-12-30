# Proteggere un documento e bloccare le revisioni
<!-- keywords: proteggi, protezione, limita modifiche, sola lettura, password, blocca revisioni, opzioni revisioni, nome utente, iniziali, solo modifiche registrate, solo commenti, interrompi protezione -->

La protezione limita ciò che gli utenti possono fare in un documento. Questi strumenti si trovano nella scheda **Revisione**.

## Limitare le modifiche

1. Fai clic su **Limita modifiche** nel gruppo **Proteggi**.
2. Scegli cosa possono fare gli utenti:
   - **Nessuna modifica (sola lettura)**: il testo non può essere modificato.
   - **Revisioni**: gli utenti possono modificare, ma ogni modifica viene registrata, e il controllo modifiche non può essere disattivato.
   - **Commenti**: gli utenti possono aggiungere commenti, ma non modificare il testo.
   - **Compilazione di moduli**: il testo è di sola lettura, ma gli utenti possono compilare i campi modulo che contiene.
3. Digita una password due volte. Puoi lasciare vuoto il campo della password. In tal caso chiunque può interrompere la protezione.
4. Fai clic su **Avvia applicazione restrizioni**.

La barra del titolo riporta quindi "Protetto". Per interrompere la protezione, fai di nuovo clic su **Limita modifiche**, quindi su **Interrompi protezione**. Se è stata impostata una password, digitala.

### Lasciare aperta una parte a tutti

Con **Nessuna modifica (sola lettura)** o **Commenti** selezionato, puoi lasciare aperta una parte del testo. Seleziona il testo, fai clic su **Limita modifiche**, quindi su **Lascia selezione aperta**. La parte viene evidenziata in verde finché non avvii la protezione. Una volta attiva la protezione, chiunque può modificare quella parte, e solo quella. Per chiudere una parte, posiziona il cursore al suo interno, fai clic su **Limita modifiche**, quindi su **Chiudi questa parte**. Una parte deve trovarsi nel testo principale e non può estendersi da una cella di tabella all'altra né sovrapporsi a un'altra parte.

Una password impedisce alle persone in buona fede di modificare il documento per errore. Non è una protezione sicura. Non usare la protezione per nascondere informazioni riservate.

La password è salvata nel file come numero codificato, detto hash. La password stessa non viene mai salvata. Se la dimentichi, JeffWrite non può recuperarla.

## Compilare un modulo

Un documento può contenere campi modulo: caselle in cui digitare, caselle di controllo ed elenchi da cui scegliere. JeffWrite li compila, ma non ne aggiunge di nuovi.

- **Digitare in un campo.** Fai clic sul campo e digita. Un campo può accettare solo un certo numero di lettere, oppure convertire ciò che digiti in maiuscole, o in un numero o in una data. JeffWrite lo applica mentre digiti, incolli o inserisci testo con un metodo di immissione. Il testo incollato che viene troncato per entrare nel campo conserva i primi caratteri. Un'interruzione di riga nel testo incollato diventa uno spazio. Un'interruzione di riga già presente nel campo resta, a meno che tu non la selezioni e la sovrascriva; digitare non ne aggiunge mai una. Un numero o una data viene riportato nel formato impostato quando esci dal campo: premi Tab, premi Invio, fai clic altrove, esci con i tasti freccia, salva o stampa.
- **Selezionare una casella di controllo.** Fai clic sulla casella, oppure spostati su di essa e premi la Barra spaziatrice.
- **Scegliere da un elenco.** Fai clic sull'elenco, oppure spostati su di esso e premi Invio. Quindi scegli una voce. Premendo una lettera si seleziona la voce successiva che inizia con quella lettera.
- **Spostarsi tra i campi.** Quando il documento è protetto per la compilazione di moduli, premi Tab o Invio per passare al campo successivo, e Maiusc+Tab per tornare indietro. In qualsiasi documento, Invio all'interno di un campo non crea un nuovo paragrafo. Possono essere modificati solo i campi. Anche una parte del documento che chi ha creato il modulo ha escluso dalla protezione può essere modificata; in quella parte Tab è il tasto normale, e Sostituisci tutto modifica solo le corrispondenze in quella parte, indica quante ne ha lasciate e segnala che il testo in intestazioni, piè di pagina, note e caselle di testo è rimasto invariato. Ciò che digiti, incolli, trascini o correggi viene verificato in base al punto in cui finirebbe, non in base alla posizione del cursore. Immagini, forme e tabelle possono essere aggiunte e modificate in una parte esclusa dalla protezione, come in qualsiasi documento, e non vengono modificate altrove.
- **Annullare.** Premi Annulla. Le lettere digitate in un campo costituiscono un unico passaggio. Annulla ripristina i passaggi compiuti dall'inizio della protezione, cioè i dati inseriti e le modifiche in una parte esclusa dalla protezione, e nient'altro di precedente.

Un campo disattivato nel modulo, o un campo che il modulo calcola da solo, non può essere compilato. In qualsiasi documento, i contrassegni di inizio, fine e gli altri contrassegni di un campo non vengono mai eliminati pezzo per pezzo: per eliminare un campo, seleziona l'intero campo. Un campo in un documento di sola lettura, o aperto solo per i commenti, non può essere compilato. Con il controllo modifiche attivo in un documento non protetto, ciò che digiti in un campo di testo costituisce una modifica registrata, e la lunghezza massima del testo e le maiuscole del campo non vengono applicate.

## Bloccare le revisioni

Fai clic su **Opzioni revisioni**, quindi su **Blocca revisioni**. Da quel momento ogni modifica viene registrata. Nessuno può disattivare il controllo modifiche, né accettare o rifiutare una modifica, senza la password. È come proteggere il documento per le revisioni.

## Cambiare il nome nelle revisioni

Fai clic su **Opzioni revisioni**, quindi su **Modifica opzioni controllo modifiche**. Digita il tuo nome e le tue iniziali. Firmeranno le modifiche e i commenti che farai da quel momento in poi.
