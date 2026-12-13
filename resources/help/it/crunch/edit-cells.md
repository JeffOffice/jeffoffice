# Inserire il testo nelle celle
<!-- keywords: barra della formula espansa, barra della formula alta, più righe, Ctrl+Maiusc+U, simbolo, carattere simbolo, caratteri speciali, tasto di scelta rapida per un simbolo, correzione automatica, virgolette curve, trattino, frazione, collegamento, indirizzo, parola in grassetto, parte di una cella, testo formattato, formatta parte del testo, colora una parola, esecuzione, digitare, digitazione, invio, modifica, cambia, cella, voce, barra della formula, F2, doppio clic, Tab, Esc, annulla operazione, annulla, ripeti, elimina, cancella, percentuale, valuta, denaro, data, ora, numero, testo, apostrofo, formula, uguale, sostituisci, limite, caratteri -->

Per inserire un contenuto in una cella, seleziona la cella e inizia a digitare. Quello che digiti sostituisce il contenuto precedente della cella. Premi **Invio** per confermarlo oppure **Esc** per annullarlo e lasciare la cella com'era.

## Tre modi per iniziare

- **Digita direttamente nella cella.** Seleziona una cella e digita. Il primo carattere avvia l'inserimento e la cella mostra man mano quello che digiti.
- **Modifica il contenuto della cella.** Premi **F2** oppure fai doppio clic sulla cella. La cella si apre con il suo contenuto e il cursore si trova alla fine. Usa i tasti freccia per spostarti nel testo.
- **Usa la barra della formula.** Fai clic nella barra della formula, accanto alla casella Nome, e digita lì. Anche la cella mostra quello che digiti.

La barra della formula ha una sola riga. Per una formula lunga o una cella con più righe di testo, rendila più alta: premi **Ctrl+Maiusc+U**, fai clic sulla freccia all'estremità destra della barra oppure scegli **Espandi barra della formula** nel gruppo **Mostra** della scheda **Visualizza**. Al posto della barra compare allora una casella di quattro righe. Mostra la stessa voce, quindi puoi digitare in entrambe, e segue la cella selezionata. Nella casella, **Invio** conferma la voce, **Alt+Invio** inserisce una nuova riga ed **Esc** annulla la voce, come nella barra. Premi di nuovo **Ctrl+Maiusc+U**, o fai clic sulla freccia, per tornare a una sola riga. JeffCrunch ricorda la scelta per la volta successiva in cui lo avvii. La casella non colora gli indirizzi di cella in una formula, a differenza della barra a una riga.

Quando digiti direttamente nella cella, un tasto freccia conferma la voce e sposta la selezione. Quando modifichi il contenuto della cella, i tasti freccia si muovono nel testo. Premi **F2** per passare dall'uno all'altro.

## Confermare la voce

| Tasti | Cosa fanno |
| --- | --- |
| Invio | Conferma la voce e scende (oppure dove indicato in **File > Opzioni > Modifica**) |
| Maiusc+Invio | Conferma la voce e va nella direzione opposta |
| Ctrl+Invio | Inserisce la voce in tutte le celle selezionate e resta dove si trova |
| Tab | Conferma la voce e va a destra |
| Maiusc+Tab | Conferma la voce e va a sinistra |
| Tasti freccia | Conferma la voce e sposta di una cella (solo quando hai digitato direttamente nella cella) |
| Esc | Annulla la voce |
| Alt+Invio | Inserisce una nuova riga all'interno della cella |
| Ctrl+; | Inserisce la data odierna (nella voce, quando la stai digitando) |
| Ctrl+Maiusc+; | Inserisce l'ora attuale |
| Alt+Freccia giù | Elenca le parole già presenti nella colonna e ne fa scegliere una |

**Ctrl+Invio** con più celle selezionate inserisce quello che hai digitato in tutte. Una formula è scritta per la cella in cui l'hai digitata, e nelle altre si comporta come una sua copia: digitando **=A1** con il blocco E6:F7 selezionato si ottiene **=B2** in F7. È un solo passo di Annulla.

**Alt+Freccia giù** su una cella elenca, in ordine e una sola volta, le parole presenti nelle celle sopra e sotto di essa che non sono separate da una cella vuota. Scegliendone una, la si digita. Una cella con un elenco proprio mostra invece quell'elenco.

In **File > Opzioni > Modifica** scegli se **Invio** deve scendere, andare a destra, salire, andare a sinistra oppure non spostarsi.

Se digiti in più celle di una riga con **Tab** e poi premi **Invio**, la selezione scende alla riga successiva, nella colonna da cui hai iniziato. Se prima selezioni un blocco di celle, **Invio** e **Tab** si muovono all'interno del blocco.

## Correzione automatica durante la digitazione

Quando digiti uno spazio o un segno di punteggiatura, come il punto, dopo una parola, JeffCrunch può correggerla mentre la completi. Corregge i comuni errori di battitura (ad esempio "teh" al posto di "the"), due lettere maiuscole all'inizio di una parola, una lettera minuscola che inizia una frase o un giorno della settimana, e le virgolette dritte, che diventano curve. Sostituisce anche due trattini tra parole con un trattino lungo, e 1/2, 1/4 e 3/4 con ½, ¼ e ¾ quando la voce contiene delle parole. Un numero come 1/2 digitato da solo resta una data o una frazione, come sempre.

Ogni correzione è un passo a sé. Premi **Annulla** subito dopo una correzione per annullare solo quella correzione e mantenere quello che hai digitato. Nelle formule non viene cambiato nulla: una voce che inizia con il segno di uguale, oppure con un segno più o meno seguito da una formula, resta come l'hai digitata. Un indirizzo web (ad esempio https://example.org) o un indirizzo e-mail che costituisce l'intera voce diventa un collegamento nella sua cella quando confermi la voce, se è attiva l'opzione **Trasforma gli indirizzi web in collegamenti ipertestuali durante la digitazione**.

Puoi attivare o disattivare queste opzioni in **File > Opzioni > Strumenti di correzione**. Una parola errata viene segnalata mentre digiti: vedi [Ortografia](notes-links).

## Formattare una parte del testo

Alcune parole in una cella possono avere un aspetto diverso dal resto. Ad esempio, una parola può essere in grassetto o rossa.

1. Premi F2 per modificare la cella (oppure fai doppio clic su di essa).
2. Seleziona le parole da modificare, con Maiusc e i tasti freccia oppure con il mouse.
3. Usa **Grassetto**, **Corsivo**, **Sottolineato**, **Barrato**, **Carattere**, **Dimensione carattere** oppure **Colore carattere** nella scheda **Home**, oppure Ctrl+B, Ctrl+I e Ctrl+U.
4. Premi Invio.

Cambiano solo le parole selezionate. Il resto della cella mantiene l'aspetto proprio della cella. Durante la modifica, la cella, la barra della formula e la barra della formula espansa mostrano ogni parte con il proprio aspetto. Una formula, e una voce più lunga di 20.000 caratteri, mostrano un unico aspetto finché non premi Invio. Se in seguito digiti o elimini parole, la formattazione si sposta insieme alle parole. Scegliere un carattere o una dimensione senza parole selezionate cambia l'intera cella, come sempre.

## La mini barra degli strumenti

Una piccola barra con la formattazione che usi più spesso compare vicino al punto in cui lavori, così non devi salire alla barra multifunzione. Non sottrae mai la tastiera alla cella: quello che stavi digitando resta dov'era.

- **Testo selezionato in una cella:** seleziona parole con il mouse mentre modifichi una cella, e la barra compare sopra di esse. Contiene le caselle **carattere** e **dimensione**, **Grassetto**, **Corsivo**, **Sottolineato**, **Aumenta dimensione carattere**, **Riduci dimensione carattere** e **Colore carattere**. Modificano solo le parole selezionate, come sulla barra multifunzione.
- **Celle selezionate:** fai clic con il pulsante destro sulle celle, e la barra si trova in cima al menu di scelta rapida. Contiene anche **Riempimento colore**, **Bordi**, **Valuta**, **Stile percentuale**, **Stile separatore migliaia**, **Aumenta decimali**, **Riduci decimali**, **Unisci e allinea al centro** e **Copia formato**. Sono i comandi della barra multifunzione, e ciascuno è un singolo passo che puoi annullare.

La barra sopra il testo selezionato sfuma quando allontani il puntatore e scompare quando è lontano. Scompare anche quando digiti, premi Esc o scorri. Per disattivarla, deseleziona **Mostra la Mini barra degli strumenti alla selezione** nella pagina **Generale** di **File > Opzioni**; anche le altre app di JeffOffice seguono questa scelta. Il pulsante Analisi rapida che compare sotto un intervallo selezionato non è presente in questa versione.

Le celle che contengono formattazione interna al testo, provenienti da un altro programma, la mostrano, la mantengono e la salvano di nuovo. Una cella che modifichi mantiene la propria formattazione. La formattazione interna al testo si applica al testo, non ai numeri o alle formule. Una copia salvata come file .xls meno recente o come .ods mantiene le parole, e il salvataggio ti avvisa che la formattazione interna non viene conservata.

## Che cosa diventa quello che digiti

JeffCrunch interpreta quello che digiti in base alle impostazioni del computer. Il separatore decimale, il separatore delle migliaia, il simbolo della valuta e l'ordine di giorno e mese in una data derivano da queste impostazioni. Un numero digitato in una cella che non ha un formato proprio riceve il formato che lo mostra come l'hai digitato.

| Digiti | La cella contiene | E mostra |
| --- | --- | --- |
| 1234,5 | il numero 1234,5 | 1234,5 |
| 5% | il numero 0,05 | 5% |
| 12,50 € | il numero 12,5 | 12,50 € |
| 1 1/2 | il numero 1,5 | 1 1/2 |
| 4/3/2025 | la data, come numero di giorni | 4/3/2025 |
| 22:30 | l'ora, come frazione di giorno | 22:30 |
| VERO | il valore logico vero | VERO |
| #N/D | l'errore #N/D | #N/D |
| =B2*2 | una formula | il risultato della formula |
| qualsiasi altro testo | testo | il testo |

Una cella che ha già un formato proprio, come una percentuale o una data, lo mantiene. Una cella con formato **Testo** mantiene come testo tutto quello che digiti, tranne una formula.

Per conservare come testo qualcosa che sembra un numero, come il codice **007**, digita prima un apostrofo: **'007**. L'apostrofo non fa parte del testo. Quando modifichi la cella, lo vedi di nuovo.

## Formule

Una formula inizia con il segno di uguale. Ad esempio, **=B2*2** raddoppia il numero in B2. Puoi digitare i nomi delle funzioni in maiuscolo o minuscolo: JeffCrunch li scrive in maiuscolo.

I nomi delle funzioni sono sempre quelli inglesi, in ogni lingua: digita **SUM** e non il nome che la tua lingua gli dà. I segni tra un elemento e l'altro seguono le impostazioni del computer. Dove il separatore decimale è la virgola, come in italiano, separi gli argomenti di una funzione con il punto e virgola e scrivi la virgola in un numero: **=SOMMA(A1;A2)*0,5**. La barra della formula e **F2** mostrano le formule nello stesso modo. Dove il separatore decimale è il punto, gli argomenti si separano con la virgola: **=SUM(A1,A2)*0.5**. Il file conserva sempre la forma che ogni programma legge, con virgole tra gli argomenti e punti nei numeri, così si apre allo stesso modo ovunque.

Se una formula contiene un errore, ad esempio una parentesi che non viene mai chiusa, JeffCrunch ti dice che cosa non va. La voce resta come l'hai digitata, con il cursore vicino all'errore, così puoi correggerla. Non viene cambiato nulla finché la formula non è corretta.

Una cella contiene fino a 32.767 caratteri e una formula fino a 8.192. JeffCrunch ti avvisa quando una voce è più lunga.

## Cancellare il contenuto delle celle

Seleziona le celle e premi **Canc**. Viene cancellato ciò che le celle contengono e vengono mantenuti i loro formati; è un passo che puoi annullare. JeffCrunch cancella fino a 100.000 celle alla volta.

Nella scheda **Home**, il pulsante **Cancella** ha un menu. **Cancella tutto** svuota le celle, i loro formati, le loro note, i loro commenti (le discussioni con risposte) e i loro collegamenti. Una discussione con più di 500 commenti viene mantenuta, e JeffCrunch lo segnala, perché un Annulla non potrebbe ripristinare i commenti che non ha letto. **Cancella formati** mantiene il contenuto delle celle e ripristina il formato normale. **Cancella contenuto** equivale a **Canc**. **Cancella commenti e note** elimina solo le note e i commenti dalle celle selezionate. **Cancella collegamenti ipertestuali** elimina solo i collegamenti, e le celle mantengono il loro testo. Una scelta è disattivata quando le celle selezionate non hanno nulla da cancellare.

## Annulla e Ripeti

**Annulla** annulla l'ultima modifica e **Ripeti** la rifà. Sono presenti anche nella barra di accesso rapido, in alto. Ogni cella in cui digiti è un passo, così come ogni cancellazione. Annulla rimette la cella com'era: il suo valore, la sua formula, il suo formato e le formule che ne dipendono. JeffCrunch ricorda fino a 1.000 passi, meno quando i passi hanno modificato moltissime celle, in modo da non occupare mai molta memoria.

**Torna indietro di più passi in una volta.** Nella barra di accesso rapido, **Annulla** e **Ripeti** hanno ciascuno una freccia accanto. Fai clic sulla freccia per vedere i passi, dal più recente (ne vengono elencati fino a 100). Sposta il puntatore lungo l'elenco per indicare quanti passi intendi, e la riga sotto l'elenco ti dice, ad esempio, "Annulla 3 azioni"; fai clic per eseguirli. Scegliendo il terzo passo si annullano i primi tre. I passi restano in ordine, quindi Ripeti li riporta indietro allo stesso modo.

## Ripeti

**F4** esegue di nuovo l'ultimo comando sulle celle selezionate in questo momento. Esempio: rendi in grassetto **A1**, seleziona **C4:C9** e premi **F4**; le celle di C4:C9 diventano in grassetto, in un solo passo che puoi annullare. Ripeti funziona per la formattazione, gli stili di cella, la cancellazione e l'inserimento o l'eliminazione di righe e colonne. La descrizione del pulsante, oppure il comando **Ripeti**, indica che cosa farebbe ("Ripeti Grassetto"). Anche **Ctrl+Y** ripete, ma solo quando non c'è un passo da ripristinare (quando c'è, **Ctrl+Y** è Ripeti). Mentre digiti una formula, **F4** continua a cambiare un riferimento tra relativo e fisso, come prima. Non vengono ripetuti i comandi che aprono una finestra né la digitazione nelle celle.

## Mentre JeffCrunch calcola le formule

Quando modifichi una cella, JeffCrunch calcola in background le formule che ne dipendono. La cella modificata mostra subito il nuovo contenuto e le altre celle si aggiornano poco dopo; la barra di stato indica **Calcolo in corso** finché non hanno finito. Nel frattempo puoi continuare a digitare.

## Che cosa non si può modificare

- Una cella che fa parte di una **formula matrice** o di una tabella dati non si può modificare da sola. Per creare una formula matrice, seleziona le celle che deve riempire, digita la formula e premi **Ctrl+Maiusc+Invio**. Una sola formula riempie così tutte le celle, e la barra della formula la mostra tra parentesi graffe, ad esempio **{=A1:A3*2}**. Per modificarla, seleziona una qualsiasi cella della matrice, premi **F2**, cambia la formula e premi di nuovo **Ctrl+Maiusc+Invio**. Per eliminarla, seleziona tutte le sue celle e premi **Canc**. Entrambe le operazioni agiscono sull'intera matrice, in un solo passo di Annulla. Con F2 su una qualsiasi cella di una matrice si apre la formula della matrice, e un foglio protetto o un intervallo con password rifiuta l'operazione o la chiede, come per qualsiasi cella. Copiare una matrice, o una sua parte, e riempire a partire da una delle sue celle, restituisce i valori che mostra, non una formula.
- In un **foglio protetto**, una cella bloccata non si può modificare. Ogni cella è bloccata, salvo che la cartella di lavoro indichi il contrario. JeffCrunch ti avvisa quando ci provi. Per modificare la cella, scegli Rimuovi protezione foglio nella scheda Revisione.
- La prima riga di una **tabella** contiene i nomi delle sue colonne. Digita un nuovo nome in una di quelle celle per rinominare la colonna: le formule che usano il vecchio nome lo seguono, e la tabella nel file resta valida. Un nome già usato da un'altra colonna riceve un numero alla fine, un nome non può essere vuoto e **Canc** non cancella quella riga.
- Una cartella di lavoro che non è stato possibile leggere per intero si può consultare, ma non modificare né salvare.
- Una funzione che JeffCrunch non ha ancora lascia nella cella una nuova formula senza valore; la cartella di lavoro chiede al programma che la apre successivamente di calcolare la formula.
- La formattazione, l'ordinamento e trova e sostituisci saranno disponibili in una versione successiva. Inserire ed eliminare, tagliare e incollare, riempire e le dimensioni di righe e colonne sono trattati in [Inserire ed eliminare righe, colonne e celle](insert-delete), [Tagliare, copiare e incollare](clipboard), [Riempire le celle e sommarle](fill-sum) e [Cambiare la larghezza delle colonne e l'altezza delle righe](sizes).

## Inserire un simbolo

Fai clic su **Inserisci > Simboli > Simbolo** per aprire la finestra Simbolo. Scegli un carattere e fai clic su **Inserisci**, oppure fai doppio clic su di esso. Il simbolo viene inserito nel punto del cursore della voce che stai digitando. Se non stai digitando, si apre la voce della cella con il simbolo aggiunto alla fine, e **Invio** lo inserisce nella cella. Esempio: con la parola *Totale* nella cella, scegliendo il simbolo dell'euro la voce diventa *Totale€*. I simboli usati per ultimi sono elencati per primi.

**Prendere il carattere da un tipo di carattere.** Scegli un carattere nella casella **Carattere**, poi scegli il simbolo. Il carattere viene inserito in un tratto a sé, impostato in quel tipo di carattere, mentre il resto del testo della cella mantiene il proprio carattere. Esempio: in una cella con *Totale*, un segno di spunta scelto da un tipo di carattere di simboli produce *Totale✓*, con solo il segno di spunta in quel carattere. Con **(testo normale)** selezionato, è il carattere della cella a disegnare il simbolo, quindi un simbolo che il carattere non possiede appare come un riquadro. In una formula viene inserito solo il carattere.

**Caratteri speciali.** La scheda **Caratteri speciali** elenca lo spazio unificatore e il trattino unificatore, il trattino facoltativo, il trattino medio e lungo, lo spazio medio e quello largo, le virgolette e l'interruzione facoltativa senza larghezza, ciascuno con il proprio nome. Fai doppio clic su uno di essi per inserirlo.

**Assegnare a un simbolo un tasto di scelta rapida.** Scegli un simbolo o un carattere speciale, fai clic su **Tasto di scelta rapida**, premi i tasti desiderati, ad esempio **Ctrl+Alt+Maiusc+J**, e fai clic su **OK**. Quei tasti inseriscono poi quel simbolo, come fa la finestra. Lascia vuoti i tasti e fai clic su **OK** per rimuoverli. JeffCrunch ti avvisa quando un altro comando usa già quei tasti. Il simbolo diventa un comando, quindi compare anche in **File > Opzioni > Personalizza > Tastiera**, dove puoi cambiarne i tasti (vedi [Scorciatoie da tastiera](keyboard)).

## Nuove cartelle di lavoro

In **File > Opzioni > Nuove cartelle di lavoro** scegli il carattere, la dimensione del carattere e il numero di fogli con cui inizia ogni nuova cartella di lavoro. Le cartelle di lavoro già esistenti non vengono modificate.
