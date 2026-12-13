# Salvare e aprire pubblicazioni
<!-- keywords: apri, salva, salva con nome, salva una copia, chiudi, file recenti, aggiunti, tipi di file, jpub, rinomina, backup, proprietà, informazioni, contrassegna come finale, ispeziona, cronologia versioni, nuovo nome, copia, Ctrl+S, sola lettura, apri in sola lettura, apri come copia, nuova finestra, i miei modelli, salva come modello, ripara, apri e ripara, danneggiato, verifica compatibilità, salva comunque, non chiedere più -->

JeffPub salva il lavoro in file .jpub. Apre e salva anche i file .pub. Vedi [Lavorare con i file .pub](pub-files).

## Salvare

Premi Ctrl+S, fai clic sul pulsante **Salva** nella barra degli strumenti rapida oppure fai clic su **File > Salva**. La prima volta, JeffPub chiede un nome e una posizione. Dopo, Salva sostituisce il file con il lavoro più recente.

Un asterisco (*) dopo il nome nella barra del titolo indica che ci sono modifiche non salvate. Salva spesso. Se JeffPub si chiude all'improvviso, vedi [Recuperare il lavoro non salvato](recover).

Per conservare l'ultima copia salvata di un file, attiva **Crea sempre una copia di backup**. Ogni volta che salvi, JeffPub copia prima il file precedente in un file chiamato "Backup di" seguito dal nome, nella stessa cartella. Se la copia non può essere creata, l'app chiede se salvare comunque. La risposta predefinita è No: se rispondi No, il file resta com'era, e lo stesso accade se non scegli Sì. Questa opzione si trova in **File > Opzioni**, nella scheda **Generale**. Ogni app di JeffOffice la include.

## Salvare con un nuovo nome

Fai clic su **File > Salva con nome**, oppure premi F12. Digita un nome, scegli **Salva come tipo** e fai clic su **Salva**. Le scelte sono:

- **Pubblicazione JeffPub (*.jpub)** è la scelta normale.
- **File di pubblicazione .pub (*.pub)** crea un file .pub.
- **PDF (*.pdf)** crea un PDF e lascia la pubblicazione com'era.
- **Modello JeffPub (*.jpub)** aggiunge la pubblicazione a **I miei modelli**.

Dopo un salvataggio in .jpub o .pub, la barra del titolo mostra il nuovo nome e continui a lavorare nel nuovo file.

## Salvare una copia

Fai clic su **File > Salva una copia** e scegli un nome. JeffPub scrive la pubblicazione in quel file, e tu continui a lavorare in quello che avevi aperto. Il suo nome e le sue modifiche non salvate restano invariati.

## Aprire

1. Premi Ctrl+O, oppure fai clic su **File > Apri**.
2. Fai clic su **Sfoglia** per scegliere un file. Oppure fai clic su un nome in **Aggiunti** o in **Pubblicazioni recenti**.

Puoi anche trascinare un file .jpub o .pub sulla pagina. Se la pubblicazione attuale ha modifiche non salvate, JeffPub chiede prima cosa farne.

Fai clic con il pulsante destro su un nome nell'elenco per **Aggiungi all'elenco** (resta in cima) oppure **Rimuovi dall'elenco**. Un nome in grigio indica che JeffPub non riesce a trovare quel file. Per cambiare quanti nomi recenti vengono mostrati, vedi [Modificare le impostazioni di JeffPub](options).

## Altri modi per aprire un file

Nella pagina **Apri**, fai clic su **Altri modi per aprire**. Puoi anche fare clic con il pulsante destro su un nome nell'elenco dei recenti.

- **Apri in sola lettura** apre la pubblicazione solo per la lettura. Puoi guardarla e scorrerla, ma non modificarla. La barra del titolo indica "Sola lettura". Se premi **Salva**, JeffPub chiede un nuovo nome, così il file aperto non viene modificato.
- **La barra in alto di un file aperto in sola lettura** spiega in una frase il motivo e cosa fare. Inizia con **Sola lettura** e ha il pulsante **Salva una copia**. La frase è una di queste:
  - "Hai aperto questo file con Apri in sola lettura. Per apportare modifiche, usa Salva una copia."
  - "Questo file proviene da Internet o da un altro computer. Se ti fidi, scegli Abilita modifica." La barra ha anche il pulsante **Abilita modifica**.
  - "L'autore ha contrassegnato questo file come definitivo. Per apportare modifiche, vai su File, Informazioni e scegli Contrassegnato come finale."
  - "Questo file è impostato per aprirsi sempre in sola lettura. Per apportare modifiche, vai su File, Informazioni e scegli Si apre sempre in sola lettura."
  - "Questo file non può essere modificato qui. Per apportare modifiche, usa Salva una copia."
- **Apri come copia** apre la pubblicazione senza un file proprio. **Salva** chiede dove metterla.
- **Apri in nuova finestra** apre il file in una finestra propria.
- **Apri e ripara** serve per un file .jpub danneggiato, ad esempio uno troncato durante la copia. JeffPub legge tutte le parti del file che riesce a leggere e tralascia quelle che non riesce a leggere. La pubblicazione si apre come copia chiamata "Riparato" seguito dal nome, e un messaggio ti dice che cosa è stato tralasciato. Il file danneggiato non viene modificato.

## Chiudere

Fai clic su **File > Chiudi**, oppure premi Ctrl+F4. JeffPub chiede se salvare le modifiche, poi ti mostra una pagina vuota.

## Informazioni: proprietà, Contrassegna come finale, Ispeziona e versioni

**File > Informazioni** mostra dove si trova il file, con **Mostra nella cartella** e **Copia percorso**. Mostra dati sulla pubblicazione: pagine, dimensioni della pagina, immagini, parole e date. Scrivi nelle caselle per impostare **Titolo**, **Autore**, **Oggetto**, **Parole chiave**, **Categorie**, **Commenti**, **Azienda** e **Responsabile**, e fai clic su **Proprietà personalizzate** per proprietà tue. La modifica viene salvata con la pubblicazione, e **Ctrl+Z** la annulla. La pagina apre anche le tue informazioni aziendali, le **Impostazioni di stampa commerciale** (vedi [File PDF e tipografie](pdf)) e la [Verifica struttura](design-checker).

- **Verifica compatibilità** elenca ciò che un file .pub non può contenere della tua pubblicazione, senza salvare nulla: oggetti nascosti, alcuni stili di elenco e tutto ciò che il writer .pub tralascia. Quando salvi come file .pub, JeffPub mostra lo stesso elenco **prima** di scrivere qualsiasi cosa. Scegli **Salva comunque**, **Salva come .jpub** (il file .jpub viene messo accanto, e non si perde nulla) oppure **Annulla**. Seleziona **Non chiedere più per questo file** e JeffPub smette di chiedere per quel file fino alla chiusura del programma.
- **Si apre sempre in sola lettura** fa sì che la pubblicazione si apra in sola lettura ogni volta. La scelta viene salvata con un file .jpub, e la barra di stato lo indica quando qualcuno apre il file. Per modificarla, scegli **Si apre sempre in sola lettura** nella stessa pagina. È un promemoria e non un blocco. Un file .pub non può contenerla (il writer .pub non conserva proprietà di questo tipo, e JeffPub non ne legge una da un file .pub), quindi salva prima come file .jpub. Verifica compatibilità la elenca per un file .pub.
- **Contrassegna come finale** salva la pubblicazione e la rende poi di sola lettura. Quando qualcuno la apre, la barra del titolo indica che è di sola lettura, e una nota gli comunica che è stata contrassegnata come finale. Non è un blocco: scegli di nuovo **Contrassegnato come finale** per modificarla. Un file .pub non può contenere il contrassegno, quindi salva prima come file .jpub.
- **Ispeziona pubblicazione** elenca ciò che il file contiene e che potresti non voler condividere, e lo rimuove: i commenti e i nomi di chi li ha scritti, l'autore e gli altri nomi nelle proprietà, le informazioni aziendali, l'elenco della stampa unione e gli oggetti collocati nell'area di lavoro accanto alle pagine.
- **Rimuovi le informazioni personali da questo file al salvataggio**, sotto le schede, toglie autore, chi ha salvato l'ultima volta il file, azienda e responsabile dal file a ogni salvataggio, per un file .jpub o .pub. È la stessa casella che si trova in **Opzioni**, ed è uguale in ogni app di JeffOffice.
- **Cronologia versioni** conserva copie con nome della pubblicazione sul tuo computer. Salva prima la pubblicazione. Fai clic su **Conserva una versione…**, poi più tardi scegli una versione per **Apri una copia**, **Torna a questa versione** (la pubblicazione così com'è ora viene prima conservata come versione) oppure **Elimina**.

Un file .jpub non prevede una password, quindi JeffPub non ha una scheda per la password. JeffPub non ha ancora un controllo di accessibilità, quindi la pagina non ha una scheda per questo.

## Se Windows non consente a JeffPub di salvare

Windows Sicurezza può impedire ai programmi di salvare in cartelle come Documenti. JeffPub mostra allora un messaggio con i passaggi per consentirlo. In alternativa, salva in un'altra cartella.

## Vedi anche

- [Recuperare il lavoro non salvato](recover)
- [Lavorare con i file .pub](pub-files)
- [Iniziare una nuova pubblicazione](create)
- [Modificare le impostazioni di JeffPub](options)
