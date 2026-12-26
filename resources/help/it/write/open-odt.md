# Apri e salva file OpenDocument
<!-- keywords: odt, fodt, ott, opendocument, open document, apri, salva, salva con nome, formato, tipo di file, altri programmi, documenti di lavoro, condividi, compatibilità, revisioni, esclusi, modello -->

JeffWrite apre e salva il testo OpenDocument, il tipo di file il cui nome termina con **.odt**. Molti programmi gratuiti leggono e scrivono questo formato, quindi è un buon modo per scambiare un documento con chi non usa JeffWrite.

## Aprire un file OpenDocument

Premi **Ctrl+O**, oppure fai clic su **File > Apri**, e scegli un file:

- **.odt** è un documento.
- **.ott** è un modello. Si apre come nuovo documento creato a partire da esso, così il modello resta invariato.
- **.fodt** è lo stesso tipo di documento, salvato in un unico file XML di testo semplice. JeffWrite non scrive file .fodt: **Salva** su uno di questi file chiede un nuovo nome e lo salva come file .odt.

JeffWrite riconosce il tipo di un file dal suo contenuto, non dal nome, quindi si apre anche un file con l'estensione sbagliata. Puoi anche indicare il nome del file all'avvio di JeffWrite, oppure trascinarlo sul programma dal gestore dei file, come con un file .docx.

JeffWrite legge il testo e il suo aspetto, i titoli, gli stili e gli stili da cui derivano, gli elenchi puntati e numerati, le tabelle (con celle unite, larghezze di colonna, bordi, sfondi e tabelle dentro altre tabelle), le sezioni e le colonne, le dimensioni, i margini e la direzione della pagina, le intestazioni e i piè di pagina (prima pagina, sinistra e destra), le note a piè di pagina e le note di chiusura, i campi (numeri di pagina, conteggio pagine, titolo, autore, nome file, riferimenti incrociati e numeri contati), i segnalibri, i collegamenti, un sommario, le immagini, le caselle di testo, le tabulazioni, i commenti e le revisioni, che appaiono come segni che puoi accettare o rifiutare.

Alcune cose JeffWrite non le mostra ancora: forme disegnate senza testo, formule, grafici e altri oggetti inseriti nel testo. Se un file ne contiene, JeffWrite te lo indica quando lo apri. In tal caso non sovrascrive quel file: **Salva** chiede un nuovo nome, così l'originale conserva ciò che la copia ha perso. Un documento protetto da password non viene aperto. Aprilo nel programma che lo ha creato e salva una copia senza password.

## Salvare un file OpenDocument

Fai clic su **File > Salva con nome**, e scegli **Testo OpenDocument (*.odt)** nell'elenco dei tipi di file. Dopo, **Ctrl+S** salva di nuovo nello stesso formato.

Il file contiene quanto elencato sopra, con i suoi commenti e le sue revisioni: testo aggiunto ed eliminato, modifiche all'aspetto e interruzioni di paragrafo aggiunte o eliminate. Per alcune cose il formato non ha un posto previsto, e JeffWrite te le indica dopo il salvataggio: vengono salvate così come sono ora oppure escluse. Si tratta di revisioni a tabelle, celle unite o divise, colonne e impostazioni di pagina, e di revisioni in intestazioni, piè di pagina e note (salvate così come sono ora); campi modulo (salvati come il testo che mostrano); equazioni (salvate come testo semplice); e disegni, forme, grafici e oggetti incorporati che non è possibile conservare. Se salvi di nuovo dopo una modifica che fa omettere qualcosa di nuovo, JeffWrite te lo segnala, e non ripete ciò che ti ha già detto.

Gli altri programmi che leggono OpenDocument aprono il file senza chiedere di ripararlo.

## Vedi anche

- [Apri, salva, stampa ed esporta](open-save)
- [Tieni traccia delle modifiche, e accettale o rifiutale](track-changes)
- [Benvenuto in JeffWrite](start)
