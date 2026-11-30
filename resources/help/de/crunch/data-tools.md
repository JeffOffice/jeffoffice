# Datentools

<!-- keywords: Prognoseblatt, Prognose, zukünftige Werte, Konfidenzintervall, Saisonalität, Trend, Glättung, Formular, Datenmaske, Dateneingabe, Datensatz, neuer Datensatz, weitersuchen, zurücksuchen, Kriterien, Szenario-Manager, Szenarien, Was-wäre-wenn, Szenarienübersicht, Daten, Registerkarte Daten, Text in Spalten, Aufteilen, Trennzeichen, Komma, Tabstopp, feste Breite, Duplikate entfernen, Zielwertsuche, Teilergebnis, Summen, Spezialfilter, Bedingungen, Datenüberprüfung, ungültige Daten einkreisen, rote Ellipse, Überprüfungskreise entfernen, Konsolidieren, Bereiche zusammenfassen, zulassen, Liste, Dropdown, Eingabemeldung, Fehlermeldung, wiederholte Zeilen, eindeutig, Textdatei, CSV, aus Text, Spalten, Trennzeichen, Anführungszeichen, Verknüpfungen bearbeiten, Werte aktualisieren, Quelle ändern, Verknüpfungen, extern, Quelle, Verknüpfung aufheben, Status prüfen, Quelle öffnen -->

Die Registerkarte **Daten** enthält die Werkzeuge, die mit einer Liste von Werten arbeiten: Text aus einer Datei holen, eine Liste sortieren, Text in Spalten aufteilen und wiederholte Zeilen entfernen.

## Aus Text/CSV

**Aus Text/CSV** öffnet eine Textdatei (.csv, .tsv oder .txt). Der Befehl entspricht **Textdatei öffnen** auf der Registerkarte **Datei**. JeffCrunch fragt, wie die Datei in Spalten aufgeteilt ist und was jede Spalte enthält, und zeigt sie dann als neue Arbeitsmappe an. Dasselbe Fenster erscheint, wenn Sie eine Textdatei öffnen oder **Textimport einfügen** verwenden.

Das Fenster errät den Inhalt jeder Spalte anhand der ersten 200 Zeilen der Datei und zeigt die Vermutung im Feld über der Spalte an. Ändern Sie eine Spalte, bevor Sie die Datei öffnen. Eine von Ihnen geänderte Art wird nicht durch eine spätere Vermutung ersetzt, auch dann nicht, wenn Sie danach das Trennzeichen ändern. Eine Vermutung bewirkt nur drei Dinge bei einer Spalte: Sie lässt die Spalte **Wie eingegeben**, also so, wie eine Datei gelesen wird, wenn nichts vermutet wird; sie macht die Spalte zu **Text**, um sie zu schützen; oder sie macht die Spalte zu Datumswerten in einer Reihenfolge, die die Werte belegen. Dafür gelten diese Regeln:

- Eine Spalte bleibt **Wie eingegeben**, wenn „Wie eingegeben“ ihre Werte richtig liest: Zahlen, Wahr und Falsch, Uhrzeiten, Datumsangaben mit Monatsnamen, Zahlen mit Vorzeichen wie -5 und +3, Wörter und Versionsnummern wie 1.13.2. Eine Änderung würde sie nur verschlechtern.
- Eine Spalte ist ein **Datum** nur dann, wenn jeder Wert eine vierstellige Jahreszahl hat (oder ein vollständiges Datum wie 2024-05-13 ist) und in genau einer Reihenfolge als Datum gelesen wird (Monat, Tag, Jahr; Tag, Monat, Jahr; oder Jahr, Monat, Tag). Ihre Datumswerte werden so angezeigt, wie Sie Datumsangaben eingeben. Passen mehrere Reihenfolgen zu jedem Wert, etwa bei 05.06.2024, bleibt die Spalte als **Text** erhalten, das Fenster führt sie auf, und Sie wählen die Reihenfolge in ihrem Feld.
- Werte mit drei Zahlen und ohne vierstellige Jahreszahl, etwa 1.13.2 oder 13.05.24, werden bei der Vermutung nie zu Datumswerten. Würde „Wie eingegeben“ sie als Text belassen, bleibt die Spalte „Wie eingegeben“. Würde „Wie eingegeben“ sie in Datumswerte umwandeln, ist die Spalte **Text**. In beiden Fällen führt das Fenster eine Spalte auf, die Datumswerte mit zweistelligen Jahreszahlen sein könnten, damit Sie eine Reihenfolge wählen können.
- Eine Spalte ist **Text**, wenn ein Wert eine führende Null vor weiteren Ziffern hat oder mehr als 15 Ziffern enthält, wenn vor sieben oder mehr Ziffern ein Pluszeichen steht (eine Telefonnummer) oder wenn eine Exponentschreibweise wie 1E5 neben anderen Werten steht.
- Ein Wert, der mit einem Gleichheitszeichen beginnt, wird dem Feld **Formeln lesen** überlassen. Ist das Feld aktiviert, bleibt die Spalte „Wie eingegeben“, damit der Wert als Formel gelesen wird. Ist es nicht aktiviert, ist die Spalte **Text**.
- Aktivieren Sie **Die erste Zeile enthält Spaltennamen**, dann wird die erste Zeile bei der Vermutung nicht berücksichtigt. Das Fenster aktiviert dieses Kästchen, wenn die erste Zeile Text über Zahlen oder Datumswerten ist.
- Die Spalten nach den ersten 100 werden als Text übernommen.

Es werden nur die ersten 200 Zeilen untersucht, daher kann ein Wert weiter unten überraschen. In einer Datumsspalte kommt ein weiter unten stehender Wert, der in der gewählten Reihenfolge kein Datum ist, als Text und nie als falsches Datum. In einer Textspalte wird jeder Wert genau so übernommen, wie er geschrieben ist. In einer Spalte „Wie eingegeben“ wird ein weiter unten stehender Wert so gelesen, wie „Wie eingegeben“ ihn überall sonst liest.

**Textimport einfügen** fügt den Text so ein, als hätten Sie ihn eingegeben, mit Ihrem eigenen Dezimal- und Tausendertrennzeichen. Deshalb hat sein Fenster keine Felder für diese Zeichen, und die Vermutung liest den Text genauso, wie das Einfügen ihn liest. Das Fenster für eine Datei hat diese Felder.

## Aus Datei

**Aus Datei** in der Gruppe **Daten abrufen** lädt die Zeilen einer JSON-Datei, einer XML-Datei oder einer anderen Arbeitsmappe als Tabelle. Es können nur Dateien auf diesem Computer geladen werden. Eine Webadresse oder eine Datei auf einem anderen Computer wird abgewiesen.

1. Klicken Sie auf **Aus Datei**, dann auf **Durchsuchen** und wählen Sie die Datei aus. Die ersten Zeilen werden sofort angezeigt, mit der Art, die JeffCrunch für jede Spalte aus diesen ersten Zeilen erkannt hat: Zahl, Datum, Wahr oder Falsch, oder Text. Die ganze Datei wird beim Laden geprüft, daher kann eine Spalte am Ende als Text erscheinen. Auf dem Tabellenblatt ändert sich nichts, bis Sie auf **Laden** klicken.
2. Enthält die Datei mehr als eine Liste, wählen Sie die zu ladende aus. In einer JSON-Datei ist das eine Liste von Elementen mit benannten Werten, etwa `$.items`. In einer XML-Datei ist es ein Element, das sich wiederholt, etwa `/feed/entry`. In einer Arbeitsmappe ist es ein Blatt, eine Tabelle oder ein benannter Bereich.
3. Ein JSON-Element innerhalb eines Elements wird zu einer Spalte namens `äußer.innen`, bis zu vier Ebenen tief. Eine Liste einfacher Werte wird entweder in einer Zelle zusammengefügt (die ersten 10.000 Werte) oder auf Spalten verteilt (die ersten 16), je nachdem, was Sie wählen. In XML werden die Attribute und die untergeordneten Elemente zu Spalten. Zwei verschiedene Werte teilen sich nie eine Spalte: Würden zwei denselben Namen erhalten, bekommt der zweite eine Nummer angehängt oder in XML sein Präfix, und eine Notiz weist darauf hin. Ein Name, der sich innerhalb eines JSON-Elements wiederholt, behält seinen letzten Wert, und auch dazu gibt es eine Notiz. Eine Zahl, die für eine Zelle zu groß oder zu klein ist, bleibt als Text erhalten, so wie sie geschrieben ist, und ein nicht lesbares Zeichen wird durch ein Ersatzzeichen dargestellt; beides wird vermerkt.
4. Aktivieren Sie **Alle Spalten als Text laden**, um jeden Wert so zu behalten, wie er geschrieben ist. Eine Spalte mit Zahlen und einer führenden Null, etwa 007, bleibt immer als Text erhalten.
5. Geben Sie die Zelle ein, in der die Tabelle beginnen soll, und klicken Sie dann auf **Laden**. Würde die Tabelle Zellen belegen, die etwas enthalten, fragt JeffCrunch, bevor es sie ersetzt. Ist kein Platz vorhanden oder ist das Blatt geschützt, erhalten Sie eine Meldung, und nichts ändert sich.

Die Tabelle ist ein Schritt von **Rückgängig**. Sie merkt sich die Datei und Ihre Auswahl. Um die Datei erneut zu lesen, klicken Sie in der Tabelle auf eine Zelle und dann auf der Registerkarte **Daten** auf **Aktualisieren**. **Alle aktualisieren** ist die große Schaltfläche daneben: Sie liest jede Tabelle, die mit Aus Datei erstellt wurde, und aktualisiert danach jede Pivot-Tabelle, alles als ein Schritt von Rückgängig. Die Tabelle wächst oder schrumpft entsprechend den Zeilen der Datei. Spalten, die Sie neben der Tabelle hinzugefügt haben, bleiben erhalten: Eine Formel, die Sie nach unten kopiert haben, wird in neue Zeilen übernommen, und Zeilen, die aus der Datei verschwunden sind, werden auch aus der Tabelle entfernt. Ist die Datei verschwunden oder kann sie nicht gelesen werden, erhalten Sie eine Meldung, und nichts ändert sich. Haben sich die Spalten der Datei selbst geändert, erfahren Sie, welche fehlen oder neu sind, und nichts ändert sich. Erstellen Sie die Tabelle dann mit Aus Datei neu oder stellen Sie die Spalten in der Datei wieder her.

Die Verknüpfung zur Datei wird in der Tabelle in einer gespeicherten `.xlsx`-Arbeitsmappe gehalten, und zwar in einem Teil, den andere Programme ignorieren. Die Verknüpfung enthält den vollständigen Pfad der Datei auf diesem Computer, daher kann jeder, der die Arbeitsmappe erhält, diesen Pfad lesen. Um ihn vor der Weitergabe zu entfernen, verwenden Sie **Prüfen**, dann **Verknüpfungen zu Datendateien** und dann **Entfernen**. Eine Kopie, die als anderer Dateityp gespeichert wird, behält sie nicht, und **Kompatibilität prüfen** weist darauf hin. **Prüfen** listet die Verknüpfungen unter **Verknüpfungen zu Datendateien** auf und kann sie entfernen. Die Tabellen und ihre Zellen bleiben erhalten.

Dateien werden mit Grenzen gelesen: eine Datei bis 64 MB, 200.000 Zeilen, 256 Spalten und 32.767 Zeichen in einer Zelle. XML mit einem Dokumenttyp oder mit Entitäten wird abgewiesen. Alles, was durch eine Grenze gekürzt wird, wird angegeben.

## Abfragen und Verbindungen

**Abfragen und Verbindungen** in der Gruppe **Daten abrufen** listet jede Tabelle auf, die mit Aus Datei erstellt wurde. Jede Zeile zeigt den Namen der Abfrage, die Datei, die sie liest, wann sie zuletzt ausgeführt wurde, die Anzahl der gelieferten Zeilen und ob sie ausgeführt werden kann. Wählen Sie eine Zeile und klicken Sie auf **Aktualisieren**, um ihre Datei erneut zu lesen, oder auf **Alle aktualisieren** für alle Abfragen, die ausgeführt werden können. Eine Abfrage kann Schritte enthalten, etwa das Auswählen von Spalten, das Filtern von Zeilen, das Sortieren oder das Umwandeln einer Spalte in eine Zahl oder ein Datum. Aktualisieren führt sie mit der Datei in ihrem jetzigen Zustand erneut aus. Kann ein Schritt nicht ausgeführt werden, erfahren Sie, welcher Schritt es ist und warum, und die Tabelle behält ihre alten Daten. Eine Abfrage, die von einer neueren Programmversion gespeichert wurde, wird aufgeführt, kann nicht ausgeführt werden und bleibt unverändert erhalten. Eine Abfrage, die nicht gelesen werden kann, wird ebenfalls aufgeführt, und das wird angezeigt.

Wählen Sie eine Zeile und klicken Sie auf **Bearbeiten** (oder klicken Sie in der Tabelle auf eine Zelle und verwenden Sie **Abfrage bearbeiten** unter **Tabellentools**), um die Schritte zu sehen und zu ändern. Das Fenster listet die Schritte in ihrer Reihenfolge auf und zeigt die ersten 1.000 Zeilen der Datei nach dem gewählten Schritt. Klicken Sie auf die Überschrift einer Spalte oder drücken Sie auf einer Zelle die Menütaste, um einen Schritt für diese Spalte hinzuzufügen: entfernen, Spalten auswählen, umbenennen, Zeilen filtern, sortieren oder ihren Typ ändern. **Schritt umbenennen**, **Schritteinstellungen bearbeiten**, **Schritt löschen**, **Nach oben verschieben** und **Nach unten verschieben** ändern die Liste. Ein Schritt, der nicht ausgeführt werden kann, nennt darunter den Grund, die folgenden Schritte sind abgeblendet, und angezeigt werden die Zeilen nach dem letzten Schritt, der ausgeführt wurde. **Schließen und laden** liest die Datei erneut durch die Schritte und setzt die Zeilen als einen Schritt von **Rückgängig** in die Tabelle; **Abbrechen** ändert nichts. Das Fenster fragt, bevor es eine Datei aus einer geöffneten Arbeitsmappe liest, so wie **Aktualisieren** es tut.

Eine Formel, ein Diagramm oder ein anderer Bereich neben oder unter der Tabelle einer Abfrage liest die Zellen an ihrer Stelle, nicht die Zeilen, die sie zuerst gesehen hat. Ändert ein Schritt oder **Aktualisieren** die Anzahl der Zeilen oder welche Zeilen es sind, liest sie daher, was dann in diesen Zellen steht.

Wenn Sie eine Arbeitsmappe öffnen, die jemand anderes erstellt hat, werden ihre Abfragen erst gelesen, wenn Sie es bestätigen. Beim ersten Klick auf **Aktualisieren** oder **Alle aktualisieren** für eine Abfrage aus einer geöffneten Arbeitsmappe zeigt ein Kästchen den vollständigen Pfad der Datei, die die Arbeitsmappe lesen möchte. Klicken Sie nur dann auf **Datei lesen**, wenn Sie der Herkunft der Arbeitsmappe vertrauen. **Nicht lesen** lässt alles, wie es war. Nachdem Sie auf **Datei lesen** geklickt haben, fragt das Fenster für dieselbe Datei nicht erneut, bis Sie es schließen. Die Antwort wird nie in der Arbeitsmappe gespeichert. Haben Sie unter **Optionen > Sicherheit** die Option **Aktualisieren** gewählt, merkt sich JeffCrunch zusätzlich das Paar (diese Arbeitsmappe und diese Datei) in Ihren eigenen Einstellungen, und **Alle vergessen** dort löscht es. Eine Abfrage, die Sie selbst mit **Aus Datei** erstellt haben, wird ohne Nachfrage gelesen.

**Typ ändern** wandelt eine Spalte in Text, eine Zahl oder ein Datum um. Eine Zahl darf ein Dezimal- und ein Tausendertrennzeichen haben, etwa 1.234,5 oder 1,234.5. Ein Tausendertrennzeichen zählt nur zwischen Dreiergruppen von Ziffern, daher wird 12,34 nicht als 1234 gelesen. Ein Datum wird in der von Ihnen gewählten Reihenfolge gelesen, mit vierstelliger Jahreszahl. Zweistellige Jahreszahlen, eine negative Zahl in Klammern wie (5) und ein Prozentwert wie 5 % werden nicht gelesen. Der Schritt bricht ab, nennt den Wert und seine Zeile, und die Tabelle behält ihre alten Daten. Filter und Sortierungen setzen Zahlen zuerst, dann Datumsangaben im Format Jahr-Monat-Tag, dann Text und leere Zellen ans Ende. Ein Filter, der eine Zahl mit Text oder einem Datum vergleicht, lässt nichts übrig.

## Verknüpfungen bearbeiten

Enthält eine Arbeitsmappe Formeln, die eine andere Arbeitsmappe lesen (etwa ='[Preise.xlsx]Tabelle1'!A1), listet **Verknüpfungen bearbeiten** in der Gruppe **Daten abrufen** diese anderen Arbeitsmappen auf, die Quellen heißen. Jede Zeile zeigt, wo die Quelle liegt, und ihren Status. Bis die Arbeitsmappe mit ihren Quellen erneut geöffnet wird, zeigt sie die Zahlen, die ihre Datei von ihnen gespeichert hat.

- **Status prüfen** sucht jede Quelle auf diesem Computer und meldet **Gefunden** oder dass sie nicht gefunden wurde. Eine Quelle im Web wird nie abgerufen: Ihr Status lautet **Nicht aktualisiert**, und **Werte aktualisieren** und **Quelle ändern** auf eine Webadresse ändern nichts; die in der Datei gespeicherten Werte werden angezeigt. Die Verknüpfung bleibt beim Speichern so, wie sie war.
- **Werte aktualisieren** liest die gewählte Quelle von diesem Computer und gibt jeder Zelle, die nur ein Verweis auf eine ihrer Zellen ist, den Wert, den diese Zelle jetzt hat. Eine Zelle, die mehr mit dem Wert macht, etwa `=[1]Preise!A1*2`, behält die Zahl, die ihre Datei gespeichert hat, und die Meldung unter der Liste sagt, wie viele Zellen aktualisiert wurden und wie viele nicht. Werte aktualisieren ist ein einziger Schritt, daher bringt **Rückgängig** die alten Werte zurück. Die neuen Werte werden beim Speichern außerdem in den eigenen Teil der Verknüpfung in der Datei geschrieben, sodass die Arbeitsmappe sie beim nächsten Öffnen zeigt, auch wenn die Quelle nicht vorhanden ist.
- **Quelle ändern** lässt Sie für die gewählte Verknüpfung eine andere Datei auswählen, etwa wenn die Arbeitsmappe verschoben wurde. Die Formeln bleiben, wie sie sind. Der neue Ort wird beim Speichern in die Datei geschrieben, und **Rückgängig** nimmt die Änderung zurück.
- **Quelle öffnen** öffnet die gewählte Quelle in einem neuen Fenster, wenn sie gefunden werden kann.
- **Verknüpfung aufheben** wandelt jede Zelle, die die gewählte Quelle liest, in den Wert um, den sie jetzt anzeigt, und einen Namen, der darin für eine Stelle stand, in **#BEZUG!**. JeffCrunch fragt zuerst nach. Verknüpfung aufheben ist ein Schritt, daher bringt **Rückgängig** die Formeln, die Namen und die Verknüpfungen zurück, bis Sie die Arbeitsmappe speichern. Ist keine Verknüpfung mehr vorhanden, wird die Datei ohne die Teile gespeichert, die sie enthielten.

## Maske

**Maske** (in der Gruppe **Datentools** und im Suchfeld) zeigt jeweils eine Zeile einer Liste als kleines Formular. Eine Liste ist eine Tabelle oder ein Zellbereich mit einer Zeile mit Namen oben und einer Datenzeile unter jedem Namen. Klicken Sie zuerst auf eine beliebige Zelle der Liste.

- Jedes Feld entspricht einer Spalte und trägt den Namen aus der obersten Zeile als Beschriftung. Geben Sie in einem Feld ein, um den Wert zu ändern. Ein Feld, das abgeblendet ist, enthält eine Formel: Die Maske zeigt das Ergebnis, und Sie ändern die Formel im Tabellenblatt.
- **Weitersuchen** und **Zurücksuchen** gehen zur nächsten bzw. vorherigen Zeile. Wenn Sie zu einer anderen Zeile wechseln oder die **Eingabetaste** drücken, wird das, was Sie in dieser Zeile eingegeben haben, geschrieben.
- **Neu** zeigt ein leeres Formular. Füllen Sie es aus und drücken Sie dann erneut **Neu**, **Weitersuchen** oder **Schließen**. Die Zeile wird unter die letzte Zeile der Liste gesetzt. Eine Tabelle wächst um eine Zeile. Ist eine Zelle unter der Liste nicht leer, meldet das Formular das und fügt nichts hinzu.
- **Löschen** entfernt die Zeile, die Sie gerade ansehen, nach einer Rückfrage. Die Zeilen darunter rücken nach oben. Eine Tabelle behält immer mindestens eine Datenzeile. Eine Zeile, die ausgeblendet ist oder die ein Filter ausblendet, wird im Formular nicht angezeigt, nicht gezählt und von ihm nie gelöscht. Ist die Liste zu lang, um vollständig gefunden zu werden, sagt das Formular, dass nur die ersten Zeilen angezeigt werden.
- **Wiederherstellen** nimmt zurück, was Sie in dieser Zeile eingegeben haben, bevor Sie sie verlassen.
- **Kriterien** hilft beim Suchen von Zeilen. Geben Sie eine Bedingung in einem oder mehreren Feldern ein und drücken Sie dann **Weitersuchen** oder **Zurücksuchen**. Eine Bedingung ist ein Wert, etwa **Ann** (Text, der mit dem Wort beginnt; **?** und ***** stehen für Buchstaben), oder ein Wert nach einem Zeichen: **>100**, **<=5**, **<>0**, **=Oslo**. Eine Zeile muss jede Bedingung erfüllen, die Sie eingeben. Drücken Sie **Maske**, um zurückzukehren, oder **Leeren**, um neu zu beginnen. Solange Kriterien gesetzt sind, überspringen **Weitersuchen** und **Zurücksuchen** die Zeilen, die sie nicht erfüllen.
- **Schließen** schreibt die Zeile und schließt das Formular.

Jede Zeile, die Sie ändern, hinzufügen oder löschen, ist ein Schritt, daher nimmt **Rückgängig** im Tabellenblatt sie in einem Zug zurück.

## Sortieren und Filtern

Die Gruppe **Sortieren und Filtern** enthält dieselben Befehle wie das Menü **Sortieren und Filtern** auf der Registerkarte **Start**. Siehe [Sortieren und Filtern](sort-filter).

## Text in Spalten

Verwenden Sie dies, wenn eine Spalte mehrere Textteile enthält, die Sie in getrennten Spalten haben möchten, etwa „Schmidt, Anna, 31“.

1. Markieren Sie die Zellen **einer** Spalte.
2. Wählen Sie auf der Registerkarte **Daten** den Befehl **Text in Spalten**.
3. Wählen Sie, wie der Text aufgeteilt werden soll:
   - **An einem Trennzeichen aufteilen**: Aktivieren Sie die Zeichen, die zwischen den Teilen stehen: **Tabstopp**, **Semikolon**, **Komma**, **Leerzeichen** oder **Andere**, wobei Sie ein eigenes Zeichen eintippen. **Aufeinanderfolgende Trennzeichen als eines behandeln** verhindert, dass zwei Kommas hintereinander ein leeres Teil erzeugen. **Text in Anführungszeichen** nennt das Zeichen, das einen Teil umschließt, der nicht geteilt werden darf, etwa „Lee, Bo“. Innerhalb der Anführungszeichen steht für zwei Zeichen hintereinander eines.
   - **An festen Positionen aufteilen**: Geben Sie die Stellen ein, an denen eine neue Spalte beginnt, wobei Zeichen ab 1 gezählt werden. Zum Beispiel beginnt bei 5, 12 eine neue Spalte beim fünften und beim zwölften Zeichen.
4. Wählen Sie, was jedes Teil ist: **Standard** liest Zahlen und Datumsangaben so, als hätten Sie sie eingegeben, und **Text** behält jedes Teil so, wie es ist, sodass „007“ als „007“ erhalten bleibt.
   Um ein Teil anders zu behandeln, geben Sie seine Nummer unter **Teil** ein und wählen Sie, wie es gelesen wird: **Wie oben**, **Wie eingegeben**, **Text**, ein Datum im Format **Monat, Tag, Jahr**, **Tag, Monat, Jahr** oder **Jahr, Monat, Tag**, oder **Auslassen**, wodurch das Teil nirgends hinkommt. Das erste Teil ist 1. Ein Datumsteil darf den Monat als Namen enthalten (**5. März 2024**, **March 5, 2024**), in Englisch oder in Ihrer Sprache, darf durch /, -, einen Punkt, ein Komma oder Leerzeichen getrennt sein und darf von einer Uhrzeit gefolgt werden (**10:30**, **10:30:45** oder **10:30 PM**). Ein Teil, das in der gewählten Reihenfolge kein Datum ist (ein Monat 13, ein Tag, den es nicht gibt, eine Jahreszahl mit anderer Stellenzahl als zwei oder vier, oder eine unsinnige Uhrzeit), bleibt als Text erhalten, so wie es geschrieben wurde; es wird nie in einer anderen Reihenfolge gelesen.
5. Geben Sie unter **Teile einfügen ab** die erste Zelle für die Teile ein. Sie beginnt mit der ersten markierten Zelle.
6. Das Feld unter den Auswahlmöglichkeiten zeigt die ersten Zeilen so geteilt, wie Sie es gewählt haben. Klicken Sie auf **OK**.

Die Teile kommen in die Zellen rechts neben der ersten Zelle und ersetzen, was dort stand. Text in Spalten ist ein Schritt, den Sie rückgängig machen können.

## Duplikate entfernen

Verwenden Sie dies, um von jeder Gruppe sich wiederholender Zeilen nur die erste zu behalten.

1. Markieren Sie die Zellen der Liste oder eine Zelle darin. JeffCrunch nimmt den ganzen Datenbereich um eine einzelne Zelle.
2. Wählen Sie **Duplikate entfernen**.
3. Aktivieren Sie **Meine Daten haben eine Kopfzeile**, wenn die erste Zeile Namen enthält. Diese Zeile bleibt erhalten und wird nicht verglichen.
4. Aktivieren Sie die Spalten, die übereinstimmen müssen, damit zwei Zeilen als Wiederholungen gelten. Zwei Zeilen wiederholen sich nur, wenn jede aktivierte Spalte gleich ist. Groß- und Kleinschreibung gelten als gleich, und eine Formel zählt als der Wert, den sie ergibt.
5. Klicken Sie auf **OK**. Das Dialogfeld meldet, wie viele Zeilen entfernt wurden und wie viele übrig sind.

Die Zeilen unter einer entfernten Zeile rücken innerhalb der markierten Zellen nach oben, mit ihren Formaten und Formeln. Die Zellen unter der Auswahl bewegen sich nicht. Die leeren Zeilen, die am Ende der Auswahl übrig bleiben, werden gelöscht. Duplikate entfernen ist ein Schritt, den Sie rückgängig machen können.

## Zielwertsuche

Verwenden Sie dies, wenn Sie das gewünschte Ergebnis kennen, aber nicht die Zahl, die es erzeugt. Zum Beispiel enthält eine Zelle für eine Zahlung eine Formel, die einen Zinssatz verwendet, und Sie möchten, dass die Zahlung 500 beträgt. Die Zielwertsuche probiert Zahlen in der Zinszelle aus, bis die Zahlung 500 ist.

1. Wählen Sie auf der Registerkarte **Daten** den Befehl **Zielwertsuche**.
2. Geben Sie unter **Zelle mit der Formel** die Zelle ein, die die Formel enthält, etwa B3. Sie beginnt mit der Zelle, die Sie markiert haben.
3. Geben Sie unter **Gewünschter Wert** das Ergebnis ein, das die Formel liefern soll.
4. Geben Sie unter **Zu ändernde Zelle** die Zelle ein, die die Zielwertsuche ändern darf, etwa B1. Sie muss eine Zahl enthalten, keine Formel.
5. Klicken Sie auf **OK**.

Findet die Zielwertsuche eine Zahl, bleibt sie in der zu ändernden Zelle, und die Statusleiste zeigt an, welche es ist. Findet sie keine, ändert sich nichts, und Sie erhalten eine Meldung. Versuchen Sie eine andere Startzahl in der zu ändernden Zelle und prüfen Sie, ob die Formel diese Zelle tatsächlich verwendet. Die Zielwertsuche ist ein Schritt, den Sie rückgängig machen können.

## Szenario-Manager

Ein Szenario ist eine benannte Reihe von Werten für einige Zellen. Verwenden Sie Szenarien, um auf einem Blatt „Was wäre wenn“ durchzuspielen. Zum Beispiel legen Sie für dieselben Eingabezellen ein Szenario „Geringe Umsätze“ und ein Szenario „Hohe Umsätze“ an und zeigen das an, das Sie sich ansehen möchten.

1. Wählen Sie auf der Registerkarte **Daten** den Befehl **Szenario-Manager**.
2. Klicken Sie auf **Hinzufügen**. Geben Sie einen Namen ein, etwa Hohe Umsätze. Geben Sie unter **Veränderbare Zellen** die Zellen ein, die das Szenario festlegt, etwa B1:B3 oder D5. Ein Szenario kann bis zu 32 Zellen ändern. Die von Ihnen markierten Zellen werden für Sie eingetragen. Jede Zelle beginnt mit dem Wert, den sie jetzt enthält. Geben Sie in der Tabelle den Wert ein, den dieses Szenario verwenden soll, und klicken Sie auf **OK**.
3. Wählen Sie ein Szenario in der Liste und klicken Sie auf **Anzeigen**, um seine Werte in die Zellen zu setzen. Ein Doppelklick auf den Namen bewirkt dasselbe. Klicken Sie auf **Bearbeiten**, um Namen, Kommentar oder Werte zu ändern. Klicken Sie auf **Löschen**, um es zu entfernen.

Anzeigen, Hinzufügen, Bearbeiten und Löschen sind jeweils ein Schritt, den Sie rückgängig machen können.

**Übersicht** stellt alle Szenarien nebeneinander auf einem neuen Blatt namens Szenario-Übersicht dar. Es fragt nach den Ergebniszellen, also den Zellen, die Sie vergleichen möchten, etwa der Summe in B10. Für jedes Szenario zeigt die Übersicht die Werte der veränderbaren Zellen und das, was die Ergebniszellen mit den Werten dieses Szenarios ergeben. Eine Spalte namens Aktuelle Werte zeigt, wie die Zellen beim Erstellen der Übersicht waren. Ihre eigenen Zellen bleiben unverändert.

Die Szenarien werden in der Arbeitsmappe gespeichert. Eine Arbeitsmappe, die von einem anderen Programm erstellt wurde, behält ihre Szenarien, und Sie sehen sie hier. Eine Kopie, die als älteres .xls-Format oder als .ods gespeichert wird, enthält sie nicht, und das Speichern weist Sie darauf hin.

## Teilergebnis

Verwenden Sie dies, um unter jede Gruppe von Zeilen mit demselben Eintrag in einer Spalte eine Zeile mit Summen zu setzen und unten eine Gesamtsumme. Die Liste braucht eine Kopfzeile und sollte nach der Spalte sortiert sein, nach der Sie gruppieren, damit gleiche Einträge nebeneinanderstehen.

1. Wählen Sie eine Zelle in der Liste.
2. Wählen Sie **Teilergebnis** in der Gruppe **Gliederung** auf der Registerkarte **Daten**.
3. Wählen Sie unter **Bei jeder Änderung in** die Spalte, die die Zeilen gruppiert, etwa Region.
4. Wählen Sie unter **Funktion verwenden** aus, was berechnet werden soll: **Summe**, **Anzahl**, **Mittelwert**, **Max**, **Min** und weitere.
5. Aktivieren Sie unter **Teilergebnis hinzufügen zu** jede Spalte, die summiert werden soll.
6. Lassen Sie **Aktuelle Teilergebnisse ersetzen** aktiviert, um bereits vorhandene Teilergebnisse auszutauschen.
7. **Zusammenfassung unter Daten** übernimmt, was die Gliederung des Blatts vorgibt. Lassen Sie es aktiviert, damit jede Summenzeile unter ihrer Gruppe steht, oder deaktivieren Sie es, damit jede Summenzeile über ihrer Gruppe steht und die Gesamtsumme oben. Klicken Sie auf **OK**.

Jede Summenzeile heißt „Ost Gesamt“ (oder wie der Eintrag heißt, zu dem sie gehört) und enthält eine TEILERGEBNIS-Formel, sodass die anderen Summenzeilen ausgelassen werden. Die Zeilen jeder Gruppe werden gruppiert, sodass Sie mit den Schaltflächen 1, 2 und 3 neben den Zeilen nur die Summen anzeigen können. Um die Summen zu entfernen, öffnen Sie **Teilergebnis** erneut und klicken Sie auf **Alle entfernen**. Liegen die Summen auf der anderen Seite eines Blatts, das bereits eigene Gruppen hatte, meldet die Statusleiste, dass diese Gruppen ihre Zusammenfassungszeilen nun auf dieser Seite haben. Alle entfernen stellt die Seite dann wieder so her, wie sie vor dem ersten Teilergebnis war, sofern Sie sie seitdem nicht selbst geändert haben. Liegen die Summen oben, sitzen die Gliederungsschaltflächen an den Summenzeilen, sodass eine Plus- oder Minusschaltfläche neben „Ost Gesamt“ die darunterliegenden Ost-Zeilen ein- oder ausblendet. Deaktivieren Sie **Aktuelle Teilergebnisse ersetzen**, müssen die neuen Summen auf derselben Seite stehen wie die bereits vorhandenen. Andernfalls ändert sich nichts, und eine Meldung sagt das. Teilergebnisse hinzuzufügen oder zu entfernen ist ein Schritt, den Sie rückgängig machen können.

## Spezialfilter

Die Filterschaltflächen wählen Zeilen jeweils nach einer Spalte aus. **Erweitert** (in der Gruppe **Sortieren und Filtern**) lässt Sie die Bedingungen auf dem Blatt schreiben, sodass sie so lang sein können, wie Sie brauchen.

1. Kopieren Sie neben die Liste die Überschriften der Spalten, die Sie prüfen möchten, in eine Zeile leerer Zellen.
2. Schreiben Sie unter jede Überschrift eine Bedingung. Bedingungen in **derselben Zeile** müssen alle zutreffen (das ist „und“). Bedingungen in **verschiedenen Zeilen** sind Alternativen: Eine Zeile der Liste muss nur eine dieser Zeilen erfüllen (das ist „oder“).
3. Wählen Sie **Erweitert**. Prüfen Sie, dass **Listenbereich** die Liste mit ihrer Kopfzeile ist, und geben Sie die Zellen Ihrer Überschriften und Bedingungen unter **Bedingungsbereich** ein.
4. Wählen Sie **Die übrigen Zeilen in der Liste ausblenden** oder **Zeilen an eine andere Stelle kopieren** und geben Sie die erste Zelle des Ziels ein, etwa H1. Aktivieren Sie **Zeilen auslassen, die einer früheren Zeile entsprechen**, um nur je eine Zeile zu kopieren.
5. Klicken Sie auf **OK**.

So schreiben Sie eine Bedingung:

- Ein Wort, etwa **An**, wählt Text, der damit beginnt. Groß- und Kleinschreibung gelten als gleich. **?** steht für ein beliebiges Zeichen und ***** für eine beliebige Folge von Zeichen.
- Eine Zahl wählt Zellen aus, die ihr gleich sind.
- **=Ann** wählt Text, der genau Ann ist. **=** allein wählt leere Zellen aus.
- **>**, **>=**, **<**, **<=** und **<>** (ungleich) vor einer Zahl oder einem Wort vergleichen damit, etwa **>25**. **<>** allein wählt Zellen aus, die nicht leer sind.

Eine Bedingungszeile ohne Inhalt wählt jede Zeile aus. Um die ausgeblendeten Zeilen wieder einzublenden, wählen Sie **Löschen**. Eine Kopie wird sofort erstellt und ändert sich nicht, wenn sich die Liste ändert. Spezialfilter ist ein Schritt, den Sie rückgängig machen können.

## Datenüberprüfung

Verwenden Sie dies, um festzulegen, was in bestimmte Zellen eingegeben werden darf, sodass eine falsche Eingabe gestoppt oder hinterfragt wird.

1. Markieren Sie die Zellen.
2. Wählen Sie **Datenüberprüfung** in der Gruppe **Datentools** auf der Registerkarte **Daten**.
3. Wählen Sie auf der Registerkarte **Einstellungen** unter **Zulassen**: **Beliebiger Wert** (keine Regel), **Ganze Zahl**, **Dezimalzahl**, **Liste**, **Datum**, **Uhrzeit**, **Textlänge** oder **Benutzerdefiniert**.
4. Für eine Zahl, ein Datum, eine Uhrzeit oder eine Textlänge wählen Sie unter **Daten** (**zwischen**, **nicht zwischen**, **gleich** und so weiter) und geben die Grenzen ein. Eine Grenze kann ein Wert oder eine Formel sein, die mit = beginnt.
5. Bei einer **Liste** geben Sie die Auswahlmöglichkeiten mit Kommas dazwischen ein, etwa Rot,Grün,Blau, oder einen Zellbereich nach =, etwa =$A$1:$A$5. Die Zelle zeigt dann einen Pfeil mit den Auswahlmöglichkeiten. Deaktivieren Sie **Dropdown-Liste in Zelle**, um den Pfeil auszublenden.
6. Bei **Benutzerdefiniert** geben Sie eine Formel ein, die mit = beginnt. Die Eingabe ist erlaubt, wenn die Formel wahr ist.
7. **Leere Zellen ignorieren** lässt eine leere Zelle durch.

Aktivieren Sie auf der Registerkarte **Eingabemeldung** das Kästchen und schreiben Sie einen Titel und eine Meldung. Sie werden neben der Zelle angezeigt, sobald sie ausgewählt ist.

Auf der Registerkarte **Fehlermeldung** wählen Sie, was mit einer nicht erlaubten Eingabe geschieht. **Beenden** lehnt sie ab. **Warnung** fragt, ob sie beibehalten werden soll. **Information** teilt es der Person mit und behält die Eingabe. Schreiben Sie einen Titel und eine Meldung für die Fehlermeldung.

**Ungültige Daten einkreisen** (neben **Datenüberprüfung**) zieht eine rote Ellipse um jede Zelle des Blatts, deren Wert ihre Regel nicht zulässt, etwa eine Zahl, die vor der Regel dort stand, oder das Ergebnis einer Formel. Eine Meldung sagt Ihnen, wenn alle Zellen in Ordnung sind. Eine Zelle, die Sie korrigieren, verliert ihre Ellipse. **Überprüfungskreise entfernen** nimmt alle Ellipsen weg.

**Alle löschen** entfernt die Regeln von den markierten Zellen. Die neue Regel ersetzt jede Regel, die die markierten Zellen hatten; andere Zellen behalten ihre Regeln. Das Ändern von Regeln ist ein Schritt, den Sie rückgängig machen können, und die Regeln werden in der Datei gespeichert.

## Konsolidieren

Verwenden Sie dies, um Bereiche, die einander ähneln, etwa dieselbe Tabelle aus mehreren Blättern, zu einer einzigen Tabelle zusammenzufassen.

1. Wählen Sie **Konsolidieren** in der Gruppe **Datentools** auf der Registerkarte **Daten**.
2. Wählen Sie unter **Funktion** die Berechnung, etwa **Summe** oder **Mittelwert**.
3. Geben Sie einen Bereich in das Feld ein und klicken Sie auf **Hinzufügen**. Verwenden Sie **Tabelle2!A1:C10** für einen Bereich auf einem anderen Blatt. Fügen Sie jeden Bereich hinzu, den Sie zusammenfassen möchten. Wählen Sie einen Bereich in der Liste und klicken Sie auf **Löschen**, um ihn zu entfernen.
4. Haben die Bereiche Namen in ihrer ersten Zeile, aktivieren Sie **Obere Zeile enthält die Spaltennamen**. Haben sie Namen in ihrer ersten Spalte, aktivieren Sie **Linke Spalte enthält die Zeilennamen**.
5. Geben Sie unter **Ergebnis ausgeben in** die erste Zelle für das Ergebnis ein.
6. Aktivieren Sie **Verknüpfungen zu den Quelldaten erstellen**, wenn jedes Ergebnis eine Formel sein soll, die seine Quellzellen liest, sodass es sich ändert, wenn sie sich ändern. Ohne dieses Kästchen sind die Ergebnisse einfache Zahlen.
7. Klicken Sie auf **OK**.

Sind keine Namen aktiviert, wird die Zelle an derselben Stelle in jedem Bereich zusammengefasst (zuerst die erste Zelle jedes Bereichs, dann die zweite und so weiter). Sind Namen aktiviert, werden Zellen mit denselben Namen zusammengefasst, egal wo sie in jedem Bereich stehen, und ein Name, den nur einige Bereiche haben, bekommt trotzdem eine Zeile oder Spalte. Konsolidieren ist ein Schritt, den Sie rückgängig machen können.

## Prognoseblatt

Das Prognoseblatt erstellt ein neues Blatt mit einer Tabelle und einem Diagramm künftiger Werte, die aus einer Zeitleiste und einer Reihe von Werten berechnet werden. Es ermittelt den Trend und die sich wiederholende Saison der Werte und fügt ein Band hinzu, in dem die künftigen Werte wahrscheinlich liegen.

1. Wählen Sie die Zeitleiste und die Werte, zwei Spalten nebeneinander (zuerst die Zeitleiste). Die Zeitleiste besteht aus Datumsangaben oder Zahlen mit gleichem Abstand, etwa jeden Monat oder alle 5 Einheiten. Eine erste Zeile mit Namen wird ausgelassen.
2. Wählen Sie **Prognoseblatt** in der Gruppe **Prognose** auf der Registerkarte **Daten**.
3. Ein Bild zeigt die Prognose und ändert sich, wenn Sie die Optionen ändern. Wählen Sie **Liniendiagramm** oder **Säulendiagramm**.
4. Stellen Sie die Optionen ein:
   - **Zeitleistenbereich** und **Wertebereich** sind die Zellen, die gelesen werden. Schreiben Sie hier andere Zellen hinein, wenn die Auswahl falsch war.
   - **Prognosebeginn** bleibt leer, um nach dem letzten Punkt zu beginnen. Ein Datum oder eine Zahl vor dem letzten Punkt beginnt dort und verwendet nur die Punkte davor, sodass Sie die Prognose mit dem vergleichen können, was tatsächlich geschah.
   - **Prognoseende** ist der letzte Zeitpunkt, für den prognostiziert wird. Es werden höchstens 10.000 Punkte prognostiziert.
   - **Konfidenzintervall** gibt an, wie sicher das Band ist, anfangs 95 %.
   - **Saisonalität** wird aus den Werten ermittelt, oder Sie legen die Länge der Saison in Punkten fest oder wählen **Keine**. Die Werte müssen zwei vollständige Saisons umfassen.
   - **Fehlende Punkte auffüllen mit** legt fest, was ein Zeitpunkt ohne Wert erhält: eine gerade Linie zwischen seinen Nachbarn oder null.
   - **Duplikate zusammenfassen mit** legt fest, wie Werte zum selben Zeitpunkt kombiniert werden: Mittelwert, Anzahl, AnzahlN, Max, Median, Min oder Summe.
   - **Prognosestatistik einbeziehen** fügt eine Tabelle mit Alpha, Beta, Gamma, MASE, SMAPE, MAE und RMSE hinzu, die angeben, wie gut die Prognose zu den Werten passt.
5. Ist etwas falsch, nennt das Dialogfeld in einfachen Worten, was (Schritte, die nicht gleich sind, zu wenige Punkte, Text in den Werten), und **Erstellen** wartet.
6. Klicken Sie auf **Erstellen**.

Das neue Blatt wird vor das Blatt gesetzt, auf dem Sie sich befanden. Seine Tabelle hat die Spalten Zeitleiste, Werte, Prognose, Untere Konfidenzgrenze und Obere Konfidenzgrenze. Die Prognose und die Grenzen sind Formeln, die `PROGNOSE.ETS` und `PROGNOSE.ETS.KONFINT` auf den eigenen Spalten Zeitleiste und Werte der Tabelle verwenden, sodass sie neu berechnet werden, wenn Sie einen Wert ändern. Das Diagramm zeigt die Werte, die Prognose und das Band. Das Prognoseblatt ist ein Schritt, den Sie rückgängig machen können.

Die Zahlen können sich um einige Prozent von denen anderer Tabellenkalkulationsprogramme unterscheiden, die ihre eigene Methode zur Anpassung der Glättung verwenden. Eine Prognose, die eine Datei bereits enthält, behält die Werte, die die Datei gespeichert hat, bis sich die Daten ändern, die sie liest.

Eine Datei mit mehr als 1.000.000 Punkten wird nicht verwendet.
