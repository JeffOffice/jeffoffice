# Lettori di schermo, contrasto elevato e testo alternativo
<!-- keywords: accessibilità, lettore di schermo, narratore, non vedenti, ipovisione, contrasto elevato, modalità scura, tema scuro, contorno di messa a fuoco, testo alternativo, descrizione immagine, zoom, ingrandisci, solo tastiera, accessibility, screen reader -->

JeffPub è progettato in modo che anche chi usa lettori di schermo, la tastiera o colori ad alto contrasto possa usarlo.

## Lettori di schermo

Un **lettore di schermo** è un programma che legge ad alta voce ciò che appare sullo schermo. JeffPub funziona con lettori di schermo come Narratore su Windows. Ogni controllo ha un nome e una descrizione. Questo vale per le schede, i pulsanti, le raccolte e i pulsanti colore della barra multifunzione, per l'elenco delle pagine, la pagina, i riquadri attività e la barra di stato.

In ogni finestra di dialogo, ogni casella, elenco e pulsante ha un nome: una casella con un'etichetta accanto o sopra è identificata da quell'etichetta, e un pulsante con solo un'immagine è identificato dalla sua descrizione comando. JeffWrite, JeffCrunch e JeffDeck assegnano ai loro controlli nomi nello stesso modo. Un elenco a discesa che mostra solo un simbolo, come un segno di confronto, viene letto con il suo simbolo.

Anche gli oggetti nella pagina vengono letti. Nella pagina, premi **Tab** per selezionare l'oggetto successivo: il lettore di schermo dice di che tipo è e che cosa contiene, ad esempio "Casella di testo: Saldi di primavera" oppure "Immagine: un fienile rosso", poi dove si trova e quanto è grande. Un'immagine senza testo alternativo viene letta come "Immagine, senza testo alternativo", così sai quali ne hanno ancora bisogno. Premi **Invio** per scrivere in una casella di testo; il lettore di schermo può poi leggerne il testo, la riga o la parola su cui si trova il cursore e ciò che selezioni.

- L'elenco delle pagine legge ogni pagina come "Pagina 1", "Pagina 2" e così via. Se hai dato un nome a una pagina, il nome segue, come in "Pagina 3, Copertina".
- L'area della pagina si chiama "Pagina". La sua descrizione indica i tasti da usare: Tab seleziona l'oggetto successivo, i tasti freccia lo spostano, Invio modifica il suo testo e Canc lo elimina.
- Le schede vengono lette come schede della barra multifunzione. Le schede che compaiono quando selezioni qualcosa indicano anche il gruppo a cui appartengono, come Strumenti immagine.

## Usare la tastiera

Puoi raggiungere la barra multifunzione, l'elenco delle pagine e gli oggetti nella pagina usando solo la tastiera. Premi F6 per spostarti tra barra multifunzione, elenco delle pagine e pagina. Premi Alt per vedere i suggerimenti tasti. Un contorno colorato indica quale controllo ha il fuoco. Vedi [Usare JeffPub con la tastiera](keyboard).

## Cambiare i colori

- **Chiaro o scuro**: fai clic su **File > Opzioni** e, nella scheda **Generale**, imposta **Tema** su **Chiaro**, **Scuro** oppure **Usa impostazione di sistema**. La modifica avviene subito.
- **Contrasto elevato**: su Windows, quando attivi un tema ad alto contrasto, JeffPub lo segue. Usa i colori scelti da Windows e cambia quando attivi o disattivi il tema.

## Rendere le immagini più comprensibili

Il **testo alternativo** è una breve descrizione di un'immagine o di un altro oggetto. I lettori di schermo lo leggono ad alta voce. JeffPub lo include anche nelle pagine web e negli e-book che salvi.

1. Fai clic con il pulsante destro sull'immagine o sull'oggetto.
2. Fai clic su **Formato oggetto…**.
3. Fai clic sulla scheda **Testo alternativo**.
4. Digita una descrizione nella casella **Testo alternativo**.
5. Fai clic su **OK**.

Descrivi in poche parole ciò che l'immagine mostra, ad esempio "Due bambini che piantano un albero". Le icone e i codici a barre che inserisci ricevono da soli un testo alternativo.

## Verificare la pagina

Fai clic su **Revisione > Verifica accessibilità** per elencare ciò che potrebbe essere difficile da usare per alcune persone. Oltre alle immagini e alle forme senza testo alternativo, il controllo individua altri cinque problemi.

- **Testo difficile da leggere.** Il testo deve avere un **contrasto** sufficiente con ciò che ha dietro: il riempimento della sua casella oppure il colore della pagina, se la casella non ha riempimento. Il controllo calcola il contrasto come rapporto. Un rapporto di 4,5 a 1 basta per il testo normale, e 3 a 1 basta per il testo grande (18 punti o più, oppure 14 punti o più in grassetto). Ad esempio, il grigio #777777 su bianco dà 4,48 a 1, appena sotto il limite, mentre #767676 dà 4,54 a 1. Scegli un colore del testo più scuro oppure uno sfondo più chiaro. Quando il testo si trova sopra un'immagine, il controllo non può valutarlo, quindi aggiunge un suggerimento a controllare il contrasto a occhio.
- **Oggetti letti in un ordine diverso.** Un lettore di schermo e un PDF con tag leggono gli oggetti di una pagina dal fondo della pila verso l'alto. Se quell'ordine non va dall'alto in basso e poi da sinistra a destra, il controllo elenca come suggerimenti gli oggetti fuori posto. Fai clic su **Ordine di lettura** per vedere gli oggetti nell'ordine in cui vengono letti. Selezionane uno e fai clic su **Letto prima** o **Letto dopo**, oppure trascinalo. Ogni spostamento è un passaggio di Annulla, e cambia anche l'oggetto che si trova davanti.
- **Tabella senza riga di intestazione.** Un lettore di schermo usa la prima riga di una tabella per dare un nome alle colonne. Una tabella la cui prima riga non è contrassegnata come riga di intestazione viene elencata come avviso. Fai clic sul problema, poi fai clic su **Usa la prima riga come intestazione** per attivare la riga di intestazione. È un passaggio di Annulla.
- **Tabella con celle unite.** Un lettore di schermo può perdere la posizione in una tabella quando le celle sono unite, quindi una tabella con una cella unita viene elencata come avviso. Mantieni intere le celle della tabella: dividi le celle unite oppure usa due tabelle.
- **Collegamento che non dice dove porta.** Un lettore di schermo può leggere i collegamenti di una pagina come elenco, quindi le parole di ogni collegamento devono indicare la pagina che si apre. Un collegamento le cui parole sono il suo indirizzo, sono solo "qui", "clicca qui", "leggi di più" o una parola simile, oppure sono vuote, viene elencato come avviso. Cambia le parole, ad esempio "Relazione annuale" invece di "clicca qui". Vengono elencati uno per uno i primi 50, mentre gli altri vengono contati in una sola riga.

## Ingrandire la pagina

Ingrandisci per leggere testo piccolo. Usa i comandi **Zoom** nella barra di stato, tieni premuto Ctrl e ruota la rotellina del mouse, oppure scegli una dimensione nella casella **Zoom** della scheda **Visualizza**. Il cursore dello zoom va da circa il 10% a circa il 1600%.

## Vedi anche

- [Usare JeffPub con la tastiera](keyboard)
- [Aggiungere e regolare le immagini](pictures)
- [Modificare le impostazioni di JeffPub](options)
- [Salvare come immagine, pagina web o e-book](export)
