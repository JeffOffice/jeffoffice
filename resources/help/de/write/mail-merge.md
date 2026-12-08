# Seriendruck, Umschläge und Etiketten
<!-- keywords: seriendruck, zusammenführen, sendungen, empfänger, adressliste, serienbrief, etiketten, umschläge, seriendruckfeld, adressblock, grußzeile, regeln, wenn dann sonst, datensatz überspringen, nächster datensatz, vorschau ergebnisse, fertig stellen und zusammenführen, verzeichnis, e-mail-nachrichten, csv, xlsx, ods, vcard, serienbrief erstellen, kontakte, adressen -->

Ein **Seriendruck** erstellt viele Kopien eines Briefs, und jede enthält die Angaben einer anderen Person. Sie schreiben den Brief nur einmal. Die Angaben der Personen bewahren Sie in einer **Liste** auf. JeffWrite setzt Name und Adresse der ersten Person in die erste Kopie, die der zweiten Person in die zweite Kopie und so weiter.

Die Werkzeuge finden Sie auf der Registerkarte **Sendungen**. Für eine geführte Vorgehensweise klicken Sie auf **Sendungen > Seriendruck starten > Seriendruck-Assistent mit Schritt-für-Schritt-Anweisungen**.

## Festlegen, was Sie erstellen

Klicken Sie auf **Sendungen > Seriendruck starten** und wählen Sie eine Art:

- **Briefe**: eine Kopie der Seite für jede Person. Jede Kopie beginnt auf einer neuen Seite.
- **E-Mail-Nachrichten**: eine Nachricht für jede Person. Siehe „E-Mail-Nachrichten senden“ weiter unten.
- **Umschläge** und **Etiketten**: eine Seite, die dafür angelegt wird. Siehe die Abschnitte unten.
- **Verzeichnis**: eine Liste aller Personen, ohne Seitenumbruch zwischen den Personen. Verwenden Sie sie für eine Telefonliste oder einen Katalog.
- Mit **Seriendrucktyp entfernen** wird das Dokument wieder zu einem gewöhnlichen Dokument.

JeffWrite speichert die Art des Seriendrucks und den Namen der Liste in der Datei, wenn Sie sie speichern. Wenn Sie die Datei erneut öffnen, ist der Seriendruck weiterhin vorhanden.

## Empfänger auswählen

Ein **Empfänger** ist eine Person, die eine Kopie erhält. Klicken Sie auf **Sendungen > Empfänger auswählen**:

- **Neue Liste eingeben**: Geben Sie die Personen in das Fenster ein, das sich öffnet. Klicken Sie für jede Person auf **Neuer Eintrag**. JeffWrite bietet dann an, die Liste als .csv-Datei zu speichern.
- **Vorhandene Liste verwenden**: Wählen Sie eine Datei, die bereits eine Liste ist. Das kann eine .csv-Datei oder eine Textdatei mit Tabstopps sein (eine Zeile für jede Person, und die erste Zeile enthält die Spaltennamen), eine Tabellenkalkulation (.xlsx, .xls oder .ods, aus JeffCrunch oder einem anderen Programm) oder eine Kontaktdatei (.vcf).
- **Aus Kontakten auswählen**: Wählen Sie eine Kontaktdatei (.vcf). Die meisten Adressbücher und Telefone können ihre Kontakte als eine solche Datei speichern.

Klicken Sie danach auf **Sendungen > Empfängerliste bearbeiten**, um die Liste zu prüfen:

- Entfernen Sie das Häkchen bei einer Zeile, um diese Person auszulassen.
- Klicken Sie auf eine Spaltenüberschrift, um zu sortieren.
- Geben Sie im Feld **Empfänger filtern** Ihre Wörter ein, um nur die Zeilen anzuzeigen, die diese Wörter enthalten.
- **Empfänger unterscheiden anhand von** wählt die Spalte aus, die eine Person von einer anderen unterscheidet, zum Beispiel eine E-Mail-Adresse. Wenn Sie das Dokument erneut öffnen und die Liste gelesen wird, werden die Personen, bei denen Sie das Häkchen entfernt haben, wieder ausgelassen, auch wenn die Liste eine andere Reihenfolge hat oder neue Personen enthält. Mit **Ort in der Liste** werden sie anhand ihrer Zeilennummer in der Listendatei gemerkt, auch wenn Sie die Zeilen in diesem Fenster sortiert oder gefiltert haben. Wenn die Liste sich so verändert hat, dass dies nicht mehr passt, teilt Ihnen JeffWrite das mit und nimmt alle Personen auf, die es nicht zuordnen konnte. Das Dokument speichert eine verschlüsselte Form jeder Adresse, nicht die Adresse selbst; eine Person, die das Dokument hat und eine Adresse errät, kann diese Vermutung aber trotzdem prüfen. **Dokument prüfen** (Datei > Info) entfernt die Angaben darüber, wer ausgelassen wird.
- **Duplikate suchen** entfernt das Häkchen bei Wiederholungen.
- **Adressen überprüfen** färbt die Zeilen ein, die keine Adresse oder eine ungültig wirkende Postleitzahl haben.

## Angaben in den Brief einfügen

Ein **Seriendruckfeld** ist ein Platzhalter. Es zeigt den Namen einer Spalte in doppelten spitzen Klammern, zum Beispiel «Vorname». In jeder Kopie wird es durch die Angabe der jeweiligen Person ersetzt.

Klicken Sie an die Stelle, an der die Angabe stehen soll, und verwenden Sie dann **Sendungen > Felder schreiben und einfügen**:

- **Seriendruckfeld einfügen** listet die Spalten Ihrer Liste auf. Wählen Sie eine aus.
  - **Barcode aus Feld** steht in derselben Liste und fügt einen Barcode ein, dessen Wert eine Spalte ist, etwa eine Artikelnummer oder die 13-stellige ISBN eines Buches. Wählen Sie die Spalte, dann den Typ, und sehen Sie sich das Fenster **Barcode einfügen** an (was Sie dort eingeben, ist nur ein Beispiel). Das Fenster bietet nur, was ein Feld enthalten kann: den Typ, die Größe, die Balkenhöhe, die Ziffern und die QR-Stufe. Es lässt den Buchpreis, einen Zusatzcode, eine Prüfziffer und den hellen Randbereich weg, was ein Feld nicht angeben kann; eine ISBN eines Buches ist ein EAN-13. Im Dokument wird das Feld als Barcode dargestellt, bis zum Seriendruck als Muster des Typs. Um den Typ oder die Darstellung zu ändern, doppelklicken Sie darauf oder klicken Sie mit der rechten Maustaste und wählen **Barcode bearbeiten**. Beim Seriendruck erhält die Kopie jeder Person einen Barcode mit deren eigenem Wert, als Bild in der Zeile gezeichnet, sodass er wie jedes Bild gedruckt und in PDF gespeichert wird. Der Wert ist nur Daten: Anführungszeichen oder ein Backslash darin ändern nichts. Ist ein Wert leer, entsteht kein Barcode. Kann ein Code einen Wert nicht aufnehmen (ein Buchstabe in einem EAN-13 oder mehr als 500 Zeichen in Code 128), zeigt die Kopie an dieser Stelle eine kurze Meldung in eckigen Klammern, und die anderen Kopien bleiben unberührt. Ein Seriendruck erstellt höchstens 2.000 Barcodes, wobei jeder Wert zählt, der nicht dargestellt werden kann; wenn es zu viele sind, nehmen Sie weniger Personen auf. In einer gespeicherten .docx-Datei ist das Feld ein DISPLAYBARCODE-Feld mit der Spalte darin, sodass es beim erneuten Öffnen erhalten bleibt. Ein Feld mit einem eingegebenen Wert oder einem Typ, den JeffWrite nicht zeichnet (zum Beispiel UPC-E), bleibt unverändert. Bei E-Mail-Seriendrucken wird der Wert als Text eingefügt.
- **Adressblock** fügt eine vollständige Postanschrift ein: Name, Firma, Straße und Ort. Wählen Sie die gewünschten Zeilen aus. Eine Zeile ohne Inhalt wird weggelassen. Sie können außerdem ein Land angeben, das weggelassen werden soll, etwa Ihr eigenes. Die **Vorschau** zeigt die Adresse der ersten Person.
- **Grußzeile** fügt eine Zeile wie „Sehr geehrte Frau Dr. Fenwick,“ ein. Die Formulierung wählen Sie selbst. Die erste Auswahl, „Sehr geehrte Frau Dr. Fenwick,“, verwendet die Anrede der Person. Hat eine Person keine Anrede, verwendet sie stattdessen Vor- und Nachnamen, wie in „Sehr geehrte Nora Pell,“. Hat eine Person keinen Namen, lautet die Grußzeile etwas anderes, etwa „Sehr geehrte Damen und Herren,“, was Sie ändern können.
- **Felder zuordnen** teilt dem Adressblock und der Grußzeile mit, welche Spalte welchen Teil enthält, wenn Ihre Spaltennamen ungewöhnlich sind.

## Regeln

Eine **Regel** macht eine Kopie für einige Personen anders. Klicken Sie auf **Regeln** und wählen Sie eine aus:

- **Wenn…Dann…Sonst**: Zeigt einen Text, wenn eine Spalte einen Wert hat, und einen anderen Text, wenn sie leer ist. Wenn zum Beispiel das Bundesland „NRW“ lautet, schreiben Sie „Willkommen zu Hause“.
- **Datensatz überspringen, wenn**: Lässt eine Person aus, wenn eine Spalte eine Bedingung erfüllt, die Sie festlegen, etwa wenn der Nachname leer ist.
- **Nächster Datensatz** und **Nächsten Datensatz wenn**: Verwenden an derselben Stelle die Angaben der nächsten Person. Bei Etiketten wird so auf jedem Etikett eine andere Person eingesetzt.
- **Datensatz-Nr.** fügt die Nummer der Zeile der Person in der Liste ein. **Seriendrucknummer** zählt die bisher erstellten Kopien.
- **Abfragen** und **Ausfüllfeld**: Fragen Sie Sie etwas, wenn Sie den Seriendruck abschließen. Abfragen behält die Antwort unter einem Namen. Ausfüllfeld setzt die Antwort in den Text ein.
- **Textmarke setzen**: Gibt einem Namen einen Wert. Ein Querverweis auf den Namen zeigt den Wert.

## Ergebnisse in der Vorschau prüfen

Klicken Sie auf **Sendungen > Vorschau Ergebnisse**. Es öffnet sich ein Bereich, der die Seite für eine Person zeigt. Mit **Erster Datensatz**, **Vorheriger Datensatz**, **Nächster Datensatz** und **Letzter Datensatz** blättern Sie durch die Personen, oder Sie geben eine Nummer ein. Mit **Empfänger suchen** springen Sie zur nächsten Person, deren Angaben Ihre Wörter enthalten.

**Seriendruckfelder hervorheben** unterlegt die Seriendruckfelder auf Ihrer Seite grau, damit Sie sehen, wo sie stehen. Andere Felder, etwa Seitenzahlen, werden nicht unterlegt. Die Unterlegung erscheint auf dem Bildschirm und wird nie gedruckt.

Ihr eigenes Dokument wird nicht verändert. **Auf Fehler prüfen** teilt Ihnen mit, wenn die Liste für ein Feld keine Spalte hat oder wenn keine Person aufgenommen wird.

## Seriendruck abschließen

Klicken Sie auf **Sendungen > Fertig stellen und zusammenführen**:

- **Einzelne Dokumente bearbeiten** erstellt ein neues Dokument mit der Kopie jeder Person. Sie können es vor dem Drucken ändern.
- **Dokumente drucken** erstellt dieses Dokument und öffnet die Seite **Drucken**.
- **Als PDF speichern** speichert alle Kopien in einer PDF-Datei.
- **E-Mail-Nachrichten senden** erstellt für jede Person eine .eml-Nachrichtendatei in einem Ordner Ihrer Wahl. Wählen Sie die Spalte mit den E-Mail-Adressen und geben Sie einen Betreff ein. JeffWrite sendet sie nicht. Öffnen Sie die Dateien in Ihrem E-Mail-Programm.
- **Jede als Datei speichern** erstellt für jede Person eine Datei in einem Ordner Ihrer Wahl, als .docx-Datei oder als PDF. Benennen Sie die Dateien mit Spalten in geschweiften Klammern, etwa {Nachname}, {Vorname}; ein doppelt verwendeter Name erhält eine Nummer. Ein Feld zeigt die Vornamen und die Anzahl der Dateien, die erstellt werden. Sie werden vor mehr als 200 Dateien gefragt und einmal, wenn Dateien mit denselben Namen bereits im Ordner liegen. Klicken Sie auf **Abbrechen**, um zwischen zwei Dateien anzuhalten: Bereits erstellte Dateien bleiben erhalten; das Schließen des Fensters bewirkt dasselbe. Eine Datei, die ein Link auf eine andere Datei ist, wird durch eine neue Datei ersetzt, und die Datei, auf die sie verwies, wird nicht berührt. Die Dateien enthalten nur den Brief einer Person: Sie enthalten nicht die Liste, deren Speicherort oder wer ausgelassen wurde. Ein Seriendruck erstellt höchstens 100.000 Dateien.

Die Personen, bei denen Sie in der Liste das Häkchen entfernt haben, werden ausgelassen.

Eine Nachrichtendatei wird nur für eine Person erstellt, deren Adresse genau eine E-Mail-Adresse enthält. Enthält eine Adresse zwei (mit einem Komma oder Semikolon dazwischen), hat sie einen Namen davor oder keine Domäne, erhält diese Person keine Nachricht, und JeffWrite teilt Ihnen mit, wie viele es sind. Ein langer Betreff wird in Teilen gespeichert, die E-Mail-Programme wieder zusammensetzen.

Ein Seriendruck zeigt ein Fortschrittsfenster, und **Abbrechen** beendet ihn. Wenn eine Regel eine Frage stellt (Abfragen oder Ausfüllfeld), werden Sie für jede verschiedene Frage einmal gefragt, höchstens 20-mal. Danach verwenden die übrigen Fragen ihre Standardantworten. Wenn Sie eine Frage abbrechen, wird der gesamte Seriendruck beendet. Ein Seriendruck wird beendet und meldet dies, wenn er mehr als 10.000 Seiten erzeugen würde, damit ein sehr langes Dokument mit einer sehr langen Liste nicht stundenlang läuft. Führen Sie in diesem Fall einen Teil der Liste nach dem anderen zusammen.

## Umschläge

Klicken Sie auf **Sendungen > Umschläge**. Geben Sie die Empfängeradresse und Ihre Absenderadresse ein, und wählen Sie die Größe des Umschlags aus der Liste. Die Größen sind nach Breite und Höhe benannt. Klicken Sie auf **Zum Dokument hinzufügen**, um den Umschlag am Anfang Ihres Dokuments auf eine eigene Seite zu setzen, oder auf **Drucken**, um ihn zu drucken. Die Seite ist so breit wie die lange Seite des Umschlags, wie es die meisten Drucker für Umschläge verlangen.

Unter den Größen legen Sie fest, wie der Umschlag in Ihren Drucker eingezogen wird. **Einzugskante** ist die Kante, die zuerst eingezogen wird, **Position im Fach** ist die Lage (links anliegend, zentriert oder rechts anliegend), und **Seite** bestimmt, welche Seite nach oben zeigt. Bei zuerst eingezogener kurzer Kante legt **Seite im Uhrzeigersinn drehen** fest, in welche Richtung die Seite gedreht wird. Das Bild neben den Auswahlmöglichkeiten zeigt das Fach von oben, den Umschlag darin und einen Pfeil für die Einzugsrichtung. Beim Drucken wird die Seite passend gedreht: Bei zuerst eingezogener langer Kante wird die Seite so gedruckt, wie sie gelegt wird (auf dem Kopf, wenn sie mit der Vorderseite nach unten eingezogen wird), und bei zuerst eingezogener kurzer Kante wird sie seitlich gedruckt. Die Lage des Umschlags im Fach ändert nur das Bild als Erinnerung: Stellen Sie die Papierführungen des Druckers selbst von Hand ein. Mit **Seite nach unten** wird die Seite eine halbe Drehung mehr gedreht, deshalb drucken Sie zuerst einen Probeumschlag und prüfen Sie, wie die Adresse herauskommt. Ihre Auswahl wird für den nächsten Umschlag gespeichert, und ein zum Dokument hinzugefügter Umschlag behält sie in den .docx- und .odt-Dateien. Eine .rtf-Datei kann sie nicht speichern: JeffWrite teilt Ihnen beim Speichern einer solchen Datei mit, dass dies nicht geht. Die Seite **Drucken** zeigt den gedrehten Umschlag so, wie er herauskommt, und sagt, wenn die Drehung entfällt, weil Seiten sich ein Blatt teilen, auf eine Papiergröße skaliert werden, gedreht sind oder im Buchfalz liegen. Der Export als PDF dreht den Umschlag nicht, da ein PDF zum Lesen am Bildschirm gedacht ist; verwenden Sie zum Drucken **Drucken** und wählen Sie eine Datei, um die gedrehte Seite zu erhalten. Jeder Umschlag wird nach der für ihn getroffenen Auswahl gedreht, sodass ein Dokument Umschläge enthalten kann, die unterschiedlich eingezogen werden.

Um Umschläge für einen Seriendruck zu erstellen, klicken Sie auf **Seriendruck starten > Umschläge**. Jeder Umschlag erhält einen Adressblock.

## Etiketten

Klicken Sie auf **Sendungen > Etiketten**. Geben Sie die Adresse ein und wählen Sie den Bogen aus der Liste. Ein Bogen wird nach der Anzahl seiner Etiketten und deren Größe benannt. Ist Ihr Bogen nicht in der Liste, wählen Sie **Eigener Bogen** und geben Sie die Maße ein: wie viele Etiketten nebeneinander und untereinander liegen, wie groß ein Etikett ist, der Abstand oben und seitlich des ersten Etiketts und wie weit die Etiketten voneinander entfernt sind.

- **Vollständige Seite mit demselben Etikett** setzt auf jedes Etikett des Bogens dieselbe Adresse.
- **Einzelnes Etikett** setzt die Adresse auf ein einziges Etikett, damit Sie einen teilweise benutzten Bogen aufbrauchen können. Geben Sie Zeile und Spalte an.

Klicken Sie auf **Neues Dokument**, um ein Dokument zu erstellen, das Sie ansehen und ändern können, oder auf **Drucken**, um es zu drucken.

Um Etiketten für einen Seriendruck zu erstellen, klicken Sie auf **Seriendruck starten > Etiketten**. Das erste Etikett enthält einen Adressblock, und jedes weitere Etikett beginnt mit einer Regel **Nächster Datensatz**. Wenn Sie das erste Etikett ändern, klicken Sie auf **Etiketten aktualisieren**, um die Änderung auf alle anderen zu übertragen.

## Was die Datei enthält

Die Art des Seriendrucks, der Name und der Speicherort der Liste, der Betreff und die E-Mail-Spalte werden in Ihrer .docx-Datei gespeichert. Ebenso gespeichert werden, welche Personen Sie ausgelassen haben, als kurze Codes der von Ihnen gewählten Spalte, nicht als deren Namen oder Adressen (nur eine .docx-Datei behält sie; die Kompatibilitätsprüfung weist bei den anderen Formaten darauf hin). Ihre Auswahlen unter „Felder zuordnen“ werden ebenfalls gespeichert. Eine Liste wird bei jedem Öffnen aus ihrer Datei neu gelesen. Liegt die Datei nicht mehr am ursprünglichen Ort, sucht JeffWrite neben Ihrem Dokument und fordert Sie danach auf, sie auszuwählen.

Eine Liste kann insgesamt bis zu 1.000 Spalten und 4.000.000 Zellen haben, und ein Seriendruck verwendet die ersten 100.000 Personen. Hat eine Datei mehr, verwendet JeffWrite, was hineinpasst, und teilt Ihnen das mit. Zeilen ohne Inhalt werden aus der Liste ausgelassen.

## Siehe auch

- [Felder verwenden](fields)
- [Drucken](print)
- [Tabellen erstellen und ändern](tables)
