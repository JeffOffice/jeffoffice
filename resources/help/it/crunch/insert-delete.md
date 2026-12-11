# Inserire ed eliminare righe, colonne e celle
<!-- keywords: inserisci celle tagliate, inserisci celle copiate, sposta a destra, sposta in basso, inserisci, elimina, rimuovi, riga, colonna, cella, sposta, aggiungi, vuoto, Ctrl+più, Ctrl+meno, clic destro, intestazione, annulla, riferimento, #RIF!, formula, nome, unita, tabella, matrice, bordo, inserimento, eliminazione -->

Puoi aggiungere righe, colonne o celle vuote in mezzo ai tuoi dati, e toglierne. Tutto ciò che si trova sotto o accanto si sposta per fare spazio o per chiudere il vuoto, e le formule che puntano alle celle spostate continuano a puntare alle stesse celle.

## Inserire

1. Seleziona le intestazioni delle righe, le lettere delle colonne o le celle in cui vuoi inserire le nuove. Per aggiungere tre righe, seleziona tre righe.
2. Premi **Ctrl e il tasto più** (**Ctrl e il tasto meno** elimina), oppure usa **Home > Inserisci**, oppure fai clic destro sulla selezione e scegli **Inserisci**.

Se hai selezionato righe o colonne intere, le nuove vengono inserite tutte insieme, sopra le righe o a sinistra delle colonne. Se hai selezionato delle celle, una piccola finestra chiede come devono spostarsi le celle che si trovano dopo di esse:

- **Sposta celle a destra** o **Sposta celle in basso** sposta solo le celle delle colonne (o delle righe) della selezione e lascia il resto del foglio dov'è.
- **Riga intera** o **Colonna intera** inserisce intere righe o colonne.

## Inserire celle tagliate o copiate

Per inserire celle che hai tagliato o copiato tra altre celle, invece di sovrascriverle, tagliale o copiale prima (**Ctrl+X** o **Ctrl+C**). Poi seleziona la cella in cui devono andare e usa **Home > Inserisci > Inserisci celle tagliate o copiate** (il comando diventa **Inserisci celle tagliate** o **Inserisci celle copiate** quando c'è qualcosa da inserire), oppure fai clic destro sulla cella e scegli la voce. Una piccola finestra chiede se le celle presenti devono spostarsi **a destra** o **in basso** per fare spazio.

Il pulsante **Inserisci** e **Ctrl e il tasto più** (anche **Ctrl+Maiusc e il tasto più**) fanno lo stesso, ma solo quando è chiaro che cosa intendi:

- quando le celle sono **tagliate** e il taglio è ancora in attesa (lo indica il bordo tratteggiato) sul foglio da cui provengono, e
- quando le celle sono **copiate** e da allora non hai modificato nulla (niente digitazione, nessun'altra modifica, nessun Annulla o Ripeti).

In ogni altro caso, il pulsante e i tasti inseriscono celle vuote, come sempre. Dopo una modifica, la copia resta disponibile per **Incolla** e per il comando del menu. **Esc** annulla il taglio o la copia: il bordo scompare e il pulsante e i tasti tornano a inserire celle vuote. Se tagli celle su un foglio e premi i tasti su un altro, vengono inserite celle vuote; il comando del menu indica che le celle tagliate possono essere inserite tra altre celle solo sul proprio foglio. Con righe o colonne intere selezionate, il comando non è disponibile, e Inserisci aggiunge righe o colonne come prima.

- Le celle tagliate **si spostano**: lasciano il loro posto di origine, e ciò che vi fa riferimento le segue. È lo stesso che tenere premuto Maiusc mentre trascini il bordo della selezione, e vale il tutto o niente: se una parte viene rifiutata, non cambia nulla.
- Le celle copiate vengono inserite come copia, come le inserirebbe Incolla (secondo quanto indicato da Imposta incolla predefinito, e con le formule adattate alla nuova posizione), e la copia resta pronta, così puoi inserirla di nuovo altrove.
- Le celle vengono inserite una sola volta, a partire dalla cella in alto a sinistra di ciò che hai selezionato, anche se hai selezionato più celle di quante ne hai copiate.
- Se l'elenco è filtrato, le celle vanno nelle righe visibili, come accade con un incolla, e lo spazio creato comprende anche le righe nascoste dal filtro che si trovano in mezzo. Una riga nascosta a mano conta come qualsiasi altra riga.
- Ogni operazione è un passaggio che puoi annullare. Le celle tagliate possono essere inserite tra altre celle solo sul foglio di provenienza; per spostarle in un altro foglio, usa **Incolla**.
- Una cella non può essere inserita nel proprio percorso (celle tagliate da A3:A4 non possono andare tra A3 e A4), e un foglio protetto lo impedisce. JeffCrunch indica il motivo e non cambia nulla.

## Eliminare

Seleziona ciò che vuoi togliere e premi **Ctrl e il tasto meno**, oppure usa **Home > Elimina**. Con delle celle selezionate, la finestra chiede se **spostare le celle a sinistra**, **spostare le celle in alto** oppure eliminare la **riga intera** o la **colonna intera**. L'eliminazione è un solo passaggio, e **Annulla** ripristina tutto ciò che è stato rimosso, comprese le formule.

## Che cosa succede

Una formula che punta a celle spostate punta a esse nella loro nuova posizione. Esempio: in B1 hai **=SOMMA(A1:A5)**. Se inserisci una riga sopra la riga 3, la formula diventa **=SOMMA(A1:A6)**, perché l'intervallo si allarga per contenere la nuova riga. Se elimini la riga 3, diventa **=SOMMA(A1:A4)**. Una formula che puntava a una cella eliminata mostra **#RIF!**, cioè la cella di cui ha bisogno non esiste più. **Annulla** ripristina la cella e la formula.

Seguono le celle anche: le formule di tutti i fogli, i nomi (come le aree di stampa e i titoli di stampa), le celle unite, le celle a cui si applicano le regole di convalida e le formattazioni condizionali, le tabelle, i grafici, le immagini, le note, i collegamenti ipertestuali e le interruzioni di pagina.

## Operazioni non possibili

- Non si possono inserire o eliminare celle attraverso una parte di una **formula matriciale** o di una tabella dati. Spostale per intero, oppure non modificarle. Non si può eliminare nemmeno una cella che una tabella dati legge come valore di input.
- Una **tabella pivot** si sposta insieme alle celle che la circondano: righe, colonne o celle inserite o eliminate sopra o a sinistra la spingono, insieme ai filtri che si trovano sopra, e anche i dati da cui è costruita la seguono. Una tabella pivot non può essere modificata a pezzi, quindi JeffCrunch rifiuta e lo segnala quando un inserimento o un'eliminazione la attraversa, ne porta via una parte o la spinge fuori dal foglio, e quando celle vengono tagliate da essa o al suo interno. Usa righe o colonne accanto a essa, oppure scegli prima **Sposta tabella pivot…**. Una tabella pivot si modifica con i comandi della scheda **Tabella pivot** (aggiorna, cambia origine dati, campi e layout), non digitando nelle sue celle.
- Una **tabella** non può essere tagliata nel mezzo: non puoi inserire una colonna al suo interno, né eliminarne la riga di intestazione o tutte le righe. Inserisci o elimina righe al suo interno, oppure modifica le celle che la circondano.
- Un **foglio protetto** non consente di inserire o eliminare righe, colonne o celle. Per farlo, scegli **Rimuovi protezione foglio** nella scheda **Revisione**.
- Le celle alla fine del foglio che contengono dati non possono essere spinte oltre il bordo. Eliminale prima.
- Dopo il salvataggio, **Annulla** continua a tornare indietro su ciò che hai fatto prima, comprese le righe e le colonne inserite (al salvataggio successivo verranno di nuovo rimosse). L'unica cosa che non può restituire sono le righe, le colonne o le celle **eliminate**: il file salvato ha perso ciò che c'era dentro, quindi **Annulla** si ferma all'ultima eliminazione salvata, e la riga in fondo alla finestra lo indica al salvataggio.
- Un passaggio che sposta o elimina così tante celle da non poter essere contenuto da **Annulla** (oltre circa 128 MB) chiede prima conferma, come fanno i programmi per fogli di calcolo più diffusi: "Questa operazione non può essere annullata." Se prosegui, viene eseguita e **Annulla** non torna indietro né su di essa né su ciò che la precede.
