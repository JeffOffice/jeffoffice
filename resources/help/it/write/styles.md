# Usare gli stili

<!-- keywords: stile elenco, salvare uno stile elenco, stile elenco multilivello, stili elenco, gestisci stili, stile bloccato, bloccare uno stile, limita formattazione, limita la formattazione, esporta stili, file modello, dotx, nascondere uno stile, stili consigliati, stili, stile, riquadro stili, titolo, normale, crea stile, nuovo stile, modifica stile, cambia stile, basato su, stile successivo, aggiorna automaticamente, raccolta, stile carattere, stile paragrafo, ctrl+alt+maiusc+s -->

Uno **stile** è un insieme salvato di caratteristiche: un carattere, una dimensione, la spaziatura e altro. Quando assegni uno stile a un paragrafo, il paragrafo acquisisce tutte le sue caratteristiche in una volta sola. Quando modifichi lo stile, cambiano anche tutti i paragrafi che lo usano. Per questo gli stili mantengono ordinati i documenti lunghi.

JeffWrite ha due tipi di stili:

- Uno **stile paragrafo** imposta l'aspetto di interi paragrafi. **Titolo 1** e **Normale** sono stili paragrafo.
- Uno **stile carattere** imposta l'aspetto delle parole selezionate. **Forte** è uno stile carattere.

## Assegnare uno stile al testo

1. Fai clic in un paragrafo, oppure seleziona le parole da modificare.
2. Fai clic su uno stile nella raccolta **Stili** della scheda **Home**. Oppure premi **Ctrl+Maiusc+N** per Normale, oppure **Ctrl+Alt+1**, **Ctrl+Alt+2** o **Ctrl+Alt+3** per Titolo 1, 2 o 3.

Uno stile paragrafo viene applicato a ogni paragrafo che tocchi. Uno stile carattere viene applicato alle parole selezionate.

## Aprire il riquadro Stili

Fai clic sulla piccola freccia nell'angolo del gruppo **Stili**, oppure premi **Ctrl+Alt+Maiusc+S**. Il riquadro **Stili** si apre a destra e mostra gli stili del documento, ciascuno con il proprio aspetto.

- Lo stile nella posizione del cursore è in grassetto, con una freccia prima del nome.
- Fai clic su uno stile per assegnarlo alla selezione.
- Usa l'elenco sotto gli stili per scegliere quali mostrare:
  - **In uso** mostra solo gli stili usati nel testo.
  - **Tutti gli stili** mostra ogni stile, anche quelli che il documento non ha ancora. Uno stile viene aggiunto al documento la prima volta che lo usi.
  - **Consigliati** mostra gli stili pensati per essere visti. Uno stile nascosto finché non viene usato compare qui non appena lo usi.
- Fai clic su **Gestisci…** sotto l'elenco per scegliere, per ogni stile, se è **Consigliato** (mostrato nella raccolta), se è **Nascosto** (escluso da tutti gli elenchi) e il suo **Ordine negli elenchi**. Un numero più basso viene prima. Fai clic su **OK**: tutte le modifiche avvengono in un unico passaggio, quindi un solo **Annulla** le ripristina.
- In **Gestisci…**, fai clic su **Elimina** per rimuovere uno stile creato da te. I paragrafi che lo avevano tornano a Normale, e gli stili basati su di esso si basano su ciò su cui lui era basato. Gli stili predefiniti di JeffWrite non possono essere eliminati. L'eliminazione è un unico passaggio, quindi **Annulla** ripristina lo stile.
- In **Gestisci…**, fai clic su **Importa da file…** per copiare stili da un altro documento. Scegli il file, seleziona gli stili che ti servono e fai clic su **OK**. Uno stile che ne richiede un altro porta con sé anche quello. Gli stili che hai già restano invariati, a meno che tu non selezioni **Sostituisci stili con lo stesso nome**. Anche l'importazione si annulla con un unico passaggio.
- In **Gestisci…**, fai clic su **Esporta in file…** per salvare alcuni stili in un file modello (un file **.dotx**). Seleziona gli stili che ti servono, fai clic su **OK** e scegli dove salvarlo. Un altro documento può prenderli da quel file con **Importa da file…**. Uno stile che ne richiede un altro porta con sé anche quello.
- Seleziona **Bloccato** per bloccare uno stile. Poi seleziona **Limita la formattazione agli stili non bloccati** per attivare il limite. Con il limite attivo, nessuno può formattare il testo a mano, con comandi come **Grassetto** o **Centra**, e nessuno può usare uno stile bloccato. Possono usare tutti gli altri stili. La barra di stato lo segnala quando un comando viene rifiutato. Deseleziona la casella per disattivare il limite. Se il documento è protetto con una password, interrompi prima quella protezione, in **Revisione > Limita modifiche**. Il limite e i blocchi vengono salvati nel file.
- Sotto l'elenco, la casella **Ordina** dispone gli stili in ordine. **Alfabetico** ordina per nome. **Come consigliato** mette per primi gli stili più utili. **Per tipo** elenca prima gli stili paragrafo, poi gli stili collegati, quindi gli stili carattere. **Basato su** raggruppa ogni stile con lo stile da cui deriva.

## Creare uno stile dal testo

1. Formatta un paragrafo come desideri. Ad esempio, rendilo in grassetto, centralo e imposta la dimensione.
2. Fai clic su **Nuovo stile** in fondo al riquadro, oppure fai clic su **Crea uno stile** nella scheda **Home**.
3. Digita un **Nome**. Un nome può contenere fino a 255 caratteri e non può essere il nome di un altro stile.
4. Controlla le altre opzioni e fai clic su **OK**.

Il **Tipo di stile** può essere **Paragrafo**, **Carattere** o **Collegato**. Uno stile collegato è uno stile paragrafo con accanto uno stile carattere dello stesso aspetto (con lo stesso nome dello stile paragrafo e la dicitura "Car" aggiunta), così l'aspetto può essere applicato a un intero paragrafo o solo ad alcune parole. Quando modifichi in seguito lo stile paragrafo, anche il suo stile carattere assume il nuovo aspetto.

Uno stile **Tabella** gestisce i bordi, la riga di intestazione e le righe alternate di una tabella, mentre uno stile **Elenco** gestisce i numeri o i punti elenco. Per questi due tipi, digita il **Nome** e fai clic su **OK**: la finestra del tipo scelto si apre con il nome già inserito. Un elenco creato in questo modo viene sempre salvato come stile elenco. Uno stile tabella o uno stile elenco non viene conservato quando salvi il documento come file .odt (stili tabella) o come file .rtf (entrambi); Verifica compatibilità (File > Informazioni) te lo segnala.

**Disponibile in** permette di scegliere **Solo in questo documento** oppure **Nuovi documenti basati su questo modello**. Con la seconda scelta lo stile viene salvato anche nel modello da cui partono i nuovi documenti.

Il nuovo stile viene salvato con il documento, e il paragrafo lo acquisisce. Un solo **Annulla** (Ctrl+Z) elimina lo stile.

## Modificare uno stile

1. Fai clic in un paragrafo che ha lo stile. Oppure fai clic sullo stile nel riquadro.
2. Fai clic su **Modifica** in fondo al riquadro, oppure su **Modifica stile** nella scheda **Home**.
3. Cambia ciò che ti serve, e fai clic su **OK**.

La finestra di dialogo offre queste opzioni:

- **Nome** è il nome dello stile. Uno stile predefinito di JeffWrite mantiene il proprio nome.
- **Basato su** è lo stile da cui parte questo. Il nuovo stile ha l'aspetto di quello, tranne per ciò che modifichi. Se in seguito cambi lo stile di base, anche questo lo seguirà.
- **Stile per il paragrafo successivo** è lo stile che riceve il paragrafo seguente quando premi **Invio** alla fine di questo. Di solito a un titolo segue Normale.
- **Carattere**, **dimensione**, **Grassetto**, **Corsivo**, **Sottolineato** e **colore** impostano l'aspetto delle parole.
- **Allineamento**, **rientro**, **spaziatura** e **interlinea** impostano l'aspetto dei paragrafi.
- **Aggiungi alla raccolta stili** inserisce lo stile nella raccolta della scheda **Home**.
- **Aggiorna automaticamente** fa seguire allo stile la tua formattazione. Quando modifichi un paragrafo che ha questo stile, lo stile cambia di conseguenza, e con esso tutti gli altri paragrafi che lo usano.

Quando modifichi uno stile, cambiano i paragrafi che lo usano. Se hai dato a un paragrafo un aspetto proprio, come una parola in rosso, quell'aspetto resta.

Se fai clic su **OK** senza cambiare nulla, il documento non viene modificato.

## Vedere da dove deriva l'aspetto del testo

Fai clic su **Ispettore stili** in fondo al riquadro Stili. Il riquadro segue il cursore, nel testo, in un'intestazione, in un piè di pagina o in una nota, e mostra tre elementi:

- Lo **Stile paragrafo** del paragrafo. Se il paragrafo si trova in una tabella, sotto il nome compare lo stile della tabella. Sotto il nome, la voce "Extra" elenca ciò che il paragrafo imposta da sé sopra al proprio stile, come allineamento, rientri, spaziatura, interlinea, tabulazioni, bordi, sfondo, interruzione di pagina prima, livello struttura, numerazione o punti elenco e direzione del testo. **Cancella formattazione paragrafo** li rimuove, così il paragrafo appare come dice il suo stile. Ciò che lo stile di una tabella assegna ai suoi paragrafi non viene elencato, perché non è proprio del paragrafo.
- Lo **Stile carattere** del testo, se ne ha uno. **Cancella stile carattere** lo rimuove.
- La **Formattazione carattere** che le lettere hanno da sole, come carattere, dimensione, grassetto, colore, testo nascosto o bordo. **Cancella formattazione carattere** la rimuove, così le lettere appaiono come dicono i loro stili. Restano invariate la lingua del testo e lo stile carattere.

Seleziona prima il testo per cancellare solo quello. Senza testo selezionato, il riquadro descrive la lettera prima del cursore, e **Cancella stile carattere** e **Cancella formattazione carattere** agiscono su tutta la sequenza di lettere intorno al cursore che hanno lo stesso aspetto di quella lettera. Se selezioni più paragrafi o lettere diversi tra loro, il riquadro indica "Più stili nella selezione" oppure "Più aspetti nella selezione", elenca ciò che la selezione contiene, e i pulsanti agiscono su tutto.

Ogni pulsante è un unico passaggio, quindi **Annulla** (Ctrl+Z) ripristina l'aspetto, e il cursore resta dov'era. Cambiare uno stile non fa mai sì che i suoi paragrafi impostino da soli l'aspetto, quindi un paragrafo che segue il proprio stile non mostra nulla sotto "Extra". Maiusc+F1 apre comunque Mostra formattazione, che mostra l'aspetto vero e proprio.

## Aggiornare uno stile in base al testo

Formatta un paragrafo come desideri. Poi fai clic su **Aggiorna stile in base alla selezione** nella scheda **Home**. Lo stile di quel paragrafo assume le modifiche che hai fatto, e ogni paragrafo con quello stile lo segue.

## Salvare un elenco come stile elenco

Uno **stile elenco** è un elenco numerato o puntato con un nome. Mantiene tutti e nove i livelli: il numero o il punto di ogni livello, il suo testo, il punto di partenza e la posizione del testo.

1. Fai clic su **Elenco multilivello** nella scheda **Home**, poi su **Definisci nuovo elenco multilivello…**.
2. Imposta i livelli come preferisci.
3. Seleziona **Salva come stile elenco** e digita un nome. Se il nome è vuoto o già usato, la finestra lo segnala e resta aperta.
4. Fai clic su **OK**. I paragrafi selezionati assumono lo stile elenco.

Lo stile elenco ora compare in due posti: sotto **Stili elenco** nella raccolta **Elenco multilivello** (i primi 100), e nel riquadro **Stili** (tutti). Seleziona dei paragrafi e fai clic sul suo nome per assegnare loro lo stile elenco.

- **Modificarlo.** Fai clic su **Elenco multilivello**, poi su **Modifica stile elenco** e sul nome, oppure scegli lo stile elenco nel riquadro **Stili** e fai clic su **Modifica…**. Ogni paragrafo che usa lo stile elenco cambia con esso, nel testo e in intestazioni, piè di pagina e note. Nel testo è un unico passaggio, quindi un solo **Annulla** lo ripristina.
- **Eliminarlo.** Fai clic su **Elenco multilivello**, **Elimina stile elenco** e sul nome. I paragrafi mantengono numeri e punti elenco esattamente come appaiono. Semplicemente non seguono più uno stile.
- **Salvarlo in un file.** Uno stile elenco viene conservato in un file `.docx` come stile di numerazione, e in un file `.odt` come stile elenco. Torna uno stile elenco quando riapri il file. Un file può contenere fino a 1.000 stili elenco; gli altri vengono usati come elenchi normali.

Un livello può comunque essere collegato a uno stile paragrafo, come in qualsiasi elenco multilivello. Lo stile paragrafo viene quindi numerato dallo stile elenco, e **Modifica stile elenco** mostra il collegamento così puoi cambiarlo.

Se la finestra non ha un elenco a cui assegnare lo stile (ad esempio perché il testo selezionato è bloccato), non viene salvato alcuno stile elenco e un messaggio lo segnala.

## Cambiare l'aspetto di numeri o punti elenco

Puoi dare ai numeri o ai punti di un elenco un carattere, una dimensione, un colore, il grassetto, il corsivo o la sottolineatura propri, senza cambiare le parole accanto.

1. Fai clic su un numero o un punto dell'elenco. Oppure posiziona il cursore in una voce e premi **Alt+Maiusc+N** (**Seleziona numeri**, presente anche nel menu di scelta rapida sotto **Elenchi puntati e numerazione**). I numeri di quel livello dell'elenco risultano selezionati, e la barra di stato lo segnala.
2. Scegli ciò che vuoi: un carattere o una dimensione nella scheda **Home**, **Grassetto**, **Corsivo**, **Sottolineato**, un colore, oppure la casella **Carattere** (**Ctrl+D**), che mostra allora il carattere proprio dei numeri.
3. Premi **Esc**, fai clic nel testo o sposta il cursore per tornare alle parole.

La modifica vale per ogni numero o punto di quel livello in quell'elenco, e ogni scelta è un unico passaggio, quindi un solo **Annulla** la ripristina. Qualsiasi altro comando e la digitazione, **Canc**, **Incolla** e **Taglia** prima rilasciano i numeri e poi operano sulle parole come di consueto. Questo funziona allo stesso modo per un elenco nel testo, in una cella di tabella, in un'intestazione o un piè di pagina che stai modificando, in una nota a piè di pagina o di chiusura che stai modificando, e in una casella di testo in cui stai scrivendo. L'aspetto viene conservato nei file .docx e .odt. Un file .rtf non lo conserva e mostra i numeri con l'aspetto del testo.

## Vedi anche

- [Cambiare l'aspetto del testo](font)
- [Copiare un aspetto con Copia formato](format-painter)
- [Usare JeffWrite con la tastiera](keyboard)
