# Datentools
<!-- keywords: Prognoseblatt, Prognose, zukünftige Werte, Konfidenzintervall, Saisonalität, Trend, Glättung, Formular, Datenmaske, Dateneingabe, Datensatz, neuer Datensatz, weitersuchen, zurücksuchen, Kriterien, Szenario-Manager, Szenarien, Was-wäre-wenn, Szenarioübersicht, Daten, Registerkarte Daten, Text in Spalten, aufteilen, Trennzeichen, Komma, Tabstopp, feste Breite, Duplikate entfernen, Zielwertsuche, Teilergebnis, Summen, erweiterter Filter, Bedingungen, Datenüberprüfung, ungültige Daten einkreisen, rote Ellipse, Überprüfungskreise entfernen, konsolidieren, Bereiche zusammenführen, zulassen, Liste, Dropdown, Eingabemeldung, Fehlermeldung, wiederholte Zeilen, eindeutig, Textdatei, CSV, aus Text, Spalten, Trennzeichen, Anführungszeichen, Verknüpfungen bearbeiten, Werte aktualisieren, Quelle ändern, Verknüpfungen, extern, Quelle, Verknüpfung aufheben, Status prüfen, Quelle öffnen -->

Die Registerkarte **Daten** enthält die Werkzeuge, die mit einer Liste von Werten arbeiten: Text aus einer Datei holen, eine Liste sortieren, Text in Spalten aufteilen und wiederholte Zeilen entfernen.

## Aus Text/CSV

**Aus Text/CSV** öffnet eine Textdatei (.csv, .tsv oder .txt). Der Befehl entspricht **Textdatei öffnen** auf der Registerkarte Datei. JeffCrunch fragt, wie die Datei in Spalten aufgeteilt ist und was jede Spalte enthält, und zeigt sie dann als neue Arbeitsmappe an. Dasselbe Fenster erscheint, wenn Sie eine Textdatei öffnen oder **Textimport einfügen** verwenden.

Das Fenster errät anhand der ersten 200 Zeilen der Datei, was jede Spalte enthält, und zeigt die Vermutung im Kasten über der Spalte an. Ändern Sie jede Spalte, bevor Sie die Datei öffnen. Eine Art, die Sie ändern, wird durch eine spätere Vermutung nie ersetzt, auch wenn Sie danach das Trennzeichen ändern. Eine Vermutung wirkt nur auf drei Arten auf eine Spalte: Die Spalte bleibt **Wie eingegeben**, wenn dort nichts vermutet wird; sie wird **Text**, um sie zu schützen; oder sie wird zu Datumswerten in einer Reihenfolge, die die Werte belegen. Dafür gelten diese Regeln:

- Eine Spalte bleibt **Wie eingegeben**, wenn „Wie eingegeben“ ihre Werte richtig liest: Zahlen, WAHR und FALSCH, Uhrzeiten, Datumsangaben mit Monatsnamen, Zahlen mit Vorzeichen wie -5 und +3, Wörter und Versionsnummern wie 1.13.2. Eine Änderung würde sie nur verschlechtern.
- Eine Spalte ist nur dann ein **Datum**, wenn jeder Wert eine vierstellige Jahreszahl hat (oder ein vollständiges Datum wie 2024-05-13 ist) und in genau einer Reihenfolge als Datum gelesen wird (Monat, Tag, Jahr; Tag, Monat, Jahr; oder Jahr, Monat, Tag). Ihre Datumswerte werden so angezeigt, wie Sie Datumswerte eingeben. Passen mehrere Reihenfolgen zu jedem Wert, etwa bei 05/06/2024, bleibt die Spalte als **Text** erhalten, das Fenster führt sie auf, und Sie wählen die Reihenfolge in ihrem Kasten.
- Werte mit drei Zahlen und ohne vierstellige Jahreszahl, etwa 1.13.2 oder 13.05.24, macht die Vermutung nie zu Datumswerten. Würde „Wie eingegeben“ sie als Text belassen, bleibt die Spalte **Wie eingegeben**. Würde „Wie eingegeben“ sie in Datumswerte umwandeln, wird die Spalte **Text**. In beiden Fällen führt das Fenster eine Spalte auf, die Datumswerte mit zweistelligen Jahreszahlen sein könnten, damit Sie eine Reihenfolge wählen können.
- Eine Spalte ist **Text**, wenn ein Wert eine führende Null vor weiteren Ziffern hat oder mehr als 15 Ziffern enthält, wenn ein Pluszeichen vor sieben oder mehr Ziffern steht (eine Telefonnummer) oder wenn neben anderen Werten ein Exponent wie 1E5 steht.
- Ein Wert, der mit einem Gleichheitszeichen beginnt, wird dem Kästchen **Formeln lesen** überlassen. Ist das Kästchen aktiviert, bleibt die Spalte **Wie eingegeben**, damit der Wert als Formel gelesen wird. Ist es nicht aktiviert, ist die Spalte **Text**.
- Aktivieren Sie **Die erste Zeile enthält Spaltennamen**, dann wird die erste Zeile bei der Vermutung nicht berücksichtigt. Das Fenster aktiviert es, wenn die erste Zeile Text über Zahlen oder Datumswerten ist.
- Die Spalten nach den ersten 100 werden als Text übernommen.

Es werden nur die ersten 200 Zeilen untersucht, daher kann ein Wert weiter unten eine Überraschung sein. In einer Datumsspalte kommt ein weiter unten stehender Wert, der in der gewählten Reihenfolge kein Datum ist, als Text und nie als falsches Datum. In einer Textspalte wird jeder Wert so übernommen, wie er geschrieben ist. In einer Spalte **Wie eingegeben** wird ein weiter unten stehender Wert so gelesen, wie „Wie eingegeben“ ihn an anderer Stelle liest.

**Textimport einfügen** fügt den Text so ein, als hätten Sie ihn eingetippt, mit Ihren eigenen Dezimal- und Tausendertrennzeichen. Deshalb hat sein Fenster keine Felder für diese Zeichen, und die Vermutung liest den Text genauso, wie es das Einfügen tut. Das Fenster für eine Datei hat diese Felder.

## Aus Datei

**Aus Datei** in der Gruppe **Daten abrufen** lädt die Zeilen einer JSON-Datei, einer XML-Datei oder einer anderen Arbeitsmappe als Tabelle. Es kann nur eine Datei auf diesem Computer geladen werden. Eine Webadresse oder eine Datei auf einem anderen Computer wird abgelehnt.

1. Klicken Sie auf **Aus Datei**, dann auf **Durchsuchen** und wählen Sie die Datei aus. Die ersten Zeilen werden sofort angezeigt, mit der Art, die JeffCrunch für jede Spalte aus diesen ersten Zeilen erkannt hat: Zahl, Datum, WAHR oder FALSCH, oder Text. Die ganze Datei wird beim Laden geprüft, daher kann eine Spalte als Text enden. Auf dem Blatt ändert sich nichts, bis Sie auf **Laden** klicken.
2. Enthält die Datei mehr als eine Liste, wählen Sie die zu ladende aus. In einer JSON-Datei ist es eine Liste von Elementen mit benannten Werten, etwa `$.items`. In einer XML-Datei ist es ein Element, das sich wiederholt, etwa `/feed/entry`. In einer Arbeitsmappe ist es ein Blatt, eine Tabelle oder ein benannter Bereich.
3. Ein JSON-Element innerhalb eines Elements wird zu einer Spalte namens `äußer.innen`, bis zu vier Ebenen tief. Eine Liste einfacher Werte wird in eine Zelle zusammengeführt (die ersten 10.000 Werte) oder auf Spalten verteilt (die ersten 16), je nachdem, was Sie wählen. In XML werden die Attribute und die untergeordneten Elemente zu Spalten. Zwei verschiedene Werte teilen sich nie eine Spalte: Wenn zwei denselben Namen bekämen, wird dem zweiten eine Nummer angehängt oder in XML sein Präfix vorangestellt, und eine Notiz sagt es. Ein Name, der sich innerhalb eines JSON-Elements wiederholt, behält seinen letzten Wert, und eine Notiz sagt es. Eine Zahl, die für eine Zelle zu groß oder zu klein ist, bleibt als Text, wie geschrieben, und ein Zeichen, das nicht gelesen werden kann, wird als Ersatzzeichen angezeigt; beides wird vermerkt.
4. Aktivieren Sie **Alle Spalten als Text laden**, um jeden Wert so zu behalten, wie er geschrieben ist. Eine Zahlenspalte mit führender Null, etwa 007, wird immer als Text behalten.
5. Geben Sie die Zelle ein, in die die Tabelle kommt, und klicken Sie auf **Laden**. Würde die Tabelle Zellen überdecken, in denen etwas steht, fragt JeffCrunch, bevor es sie ersetzt. Ist kein Platz vorhanden oder das Blatt geschützt, erhalten Sie eine Meldung, und nichts ändert sich.

Die Tabelle ist ein Schritt von **Rückgängig**. Sie merkt sich die Datei und Ihre Auswahl. Um die Datei erneut zu lesen, klicken Sie in der Tabelle auf eine Zelle und klicken Sie auf der Registerkarte Daten auf **Aktualisieren**. **Alle aktualisieren** ist die große Schaltfläche daneben: Sie liest jede Tabelle, die mit Aus Datei erstellt wurde, und aktualisiert dann jede Pivot-Tabelle, alles als ein Schritt von Rückgängig. Die Tabelle wächst oder schrumpft auf die Zeilen der Datei. Spalten, die Sie neben der Tabelle hinzugefügt haben, bleiben erhalten: Eine Formel, die Sie nach unten ausgefüllt haben, wird in neue Zeilen übernommen, und Zeilen, die aus der Datei verschwunden sind, werden auch aus der Tabelle entfernt. Ist die Datei verschwunden oder kann sie nicht gelesen werden, erhalten Sie eine Meldung, und nichts ändert sich. Haben sich die Spalten der Datei geändert, erfahren Sie, welche fehlen oder neu sind, und nichts ändert sich. Erstellen Sie die Tabelle dann mit Aus Datei neu oder stellen Sie die Spalten in der Datei wieder her.

Die Verknüpfung zur Datei wird in der Tabelle in einer gespeicherten `.xlsx`-Arbeitsmappe gehalten, in einem Teil, den andere Programme ignorieren. Die Verknüpfung enthält den vollständigen Pfad der Datei auf diesem Computer, daher kann jeder, der die Arbeitsmappe erhält, diesen Pfad lesen. Um ihn zu entfernen, bevor Sie die Arbeitsmappe weitergeben, verwenden Sie **Prüfen**, dann **Links zu Datendateien**, dann **Entfernen**. Eine Kopie, die als anderer Dateityp gespeichert wird, behält sie nicht, und **Kompatibilität prüfen** sagt es. **Prüfen** listet die Verknüpfungen unter **Links zu Datendateien** und kann sie entfernen. Die Tabellen und ihre Zellen bleiben erhalten.

Dateien werden mit Grenzen gelesen: eine Datei bis 64 MB, 200.000 Zeilen, 256 Spalten und 32.767 Zeichen in einer Zelle. XML mit einem Dokumenttyp oder Entitäten wird abgelehnt. Alles, was durch eine Grenze abgeschnitten wird, wird genannt.

## Abfragen und Verbindungen

**Abfragen und Verbindungen** in der Gruppe **Daten abrufen** listet jede Tabelle auf, die mit Aus Datei erstellt wurde. Jede Zeile zeigt den Namen der Abfrage, die Datei, die sie liest, wann sie zuletzt ausgeführt wurde, die gelieferten Zeilen und ob sie ausgeführt werden kann. Wählen Sie eine Zeile und klicken Sie auf **Aktualisieren**, um ihre Datei erneut zu lesen, oder auf **Alle aktualisieren** für jede Abfrage, die ausgeführt werden kann. Eine Abfrage kann Schritte enthalten, etwa das Auswählen von Spalten, das Filtern von Zeilen, das Sortieren oder das Umwandeln einer Spalte in eine Zahl oder ein Datum. Aktualisieren führt sie erneut auf der Datei in ihrem aktuellen Stand aus. Kann ein Schritt nicht ausgeführt werden, erfahren Sie, welcher Schritt es ist und warum, und die Tabelle behält ihre alten Daten. Eine Abfrage, die von einer neueren Version des Programms gespeichert wurde, wird aufgelistet, kann nicht ausgeführt werden und wird genau so belassen, wie sie war. Eine Abfrage, die nicht gelesen werden kann, wird ebenfalls aufgelistet, und es wird gesagt.

Wählen Sie eine Zeile und klicken Sie auf **Bearbeiten** (oder klicken Sie in der Tabelle auf eine Zelle und verwenden Sie **Abfrage bearbeiten** unter **Tabellentools**), um die Schritte anzusehen und zu ändern. Das Fenster listet die Schritte in ihrer Reihenfolge auf und zeigt die ersten 1.000 Zeilen der Datei nach dem gewählten Schritt. Klicken Sie auf die Überschrift einer Spalte oder drücken Sie auf einer Zelle die Menütaste, um einen Schritt für diese Spalte hinzuzufügen: entfernen, Spalten auswählen, umbenennen, Zeilen filtern, sortieren oder ihren Typ ändern. **Schritt umbenennen**, **Schritteinstellungen bearbeiten**, **Schritt löschen**, **Nach oben verschieben** und **Nach unten verschieben** ändern die Liste; ein Schritt, der nicht ausgeführt werden kann, nennt darunter den Grund, die folgenden Schritte sind abgeblendet, und angezeigt werden die Zeilen nach dem letzten Schritt, der ausgeführt wurde. **Fertig stellen & schließen** liest die Datei erneut durch die Schritte und legt die Zeilen als einen Schritt von **Rückgängig** in die Tabelle; **Abbrechen** ändert nichts. Das Fenster fragt, bevor es eine Datei aus einer geöffneten Arbeitsmappe liest, so wie **Aktualisieren** es tut.

Eine Formel, ein Diagramm oder ein anderer Bereich neben oder unter der Tabelle einer Abfrage liest die Zellen dort, wo sie stehen, nicht die Zeilen, die er zuerst gesehen hat. Ändern ein Schritt oder **Aktualisieren** die Anzahl der Zeilen oder welche Zeilen es sind, liest er daher, was dann in diesen Zellen steht.

Wenn Sie eine Arbeitsmappe öffnen, die jemand anderes erstellt hat, werden ihre Abfragen erst gelesen, wenn Sie es bestätigen. Beim ersten Klick auf **Aktualisieren** oder **Alle aktualisieren** für eine Abfrage aus einer geöffneten Arbeitsmappe zeigt ein Kasten den vollständigen Pfad der Datei, die die Arbeitsmappe zu lesen versucht. Klicken Sie nur dann auf **Datei lesen**, wenn Sie der Herkunft der Arbeitsmappe vertrauen. **Nicht lesen** lässt alles, wie es war. Nachdem Sie auf **Datei lesen** geklickt haben, fragt das Fenster für dieselbe Datei nicht erneut, bis Sie es schließen. Die Antwort wird nie in der Arbeitsmappe gespeichert. Haben Sie unter **Optionen > Sicherheit** die Option **Aktualisieren** gewählt, merkt sich JeffCrunch außerdem das Paar (diese Arbeitsmappe und diese Datei) in Ihren eigenen Einstellungen, und **Alle vergessen** dort löscht es. Eine Abfrage, die Sie selbst mit **Aus Datei** erstellt haben, wird ohne Nachfrage gelesen.

**Typ ändern** wandelt eine Spalte in Text, eine Zahl oder ein Datum um. Eine Zahl darf ein Dezimaltrennzeichen und ein Tausendertrennzeichen haben, etwa 1.234,5 oder 1,234.5. Ein Tausendertrennzeichen zählt nur zwischen Dreiergruppen von Ziffern, daher wird 12,34 nicht als 1234 gelesen. Ein Datum wird in der von Ihnen gewählten Reihenfolge gelesen, mit vierstelliger Jahreszahl. Zweistellige Jahreszahlen, eine negative Zahl in Klammern wie (5) und ein Prozentwert wie 5 % werden nicht gelesen. Der Schritt bricht ab, nennt den Wert und seine Zeile, und die Tabelle behält ihre alten Daten. Filter und Sortierungen ordnen Zahlen zuerst, dann Datumswerte im Format Jahr-Monat-Tag, dann Text und Leerzellen zuletzt. Ein Filter, der eine Zahl mit Text oder einem Datum vergleicht, lässt nichts übrig.

## Verknüpfungen bearbeiten

Enthält eine Arbeitsmappe Formeln, die eine andere Arbeitsmappe lesen (etwa ='[Preise.xlsx]Tabelle1'!A1), listet **Verknüpfungen bearbeiten** in der Gruppe **Daten abrufen** diese anderen Arbeitsmappen auf, die Quellen heißen. Jede Zeile zeigt, wo die Quelle liegt, und ihren Status. Bis die Arbeitsmappe mit ihren Quellen erneut geöffnet wird, zeigt sie die Zahlen, die ihre Datei aus ihnen gespeichert hat.

- **Status prüfen** sucht jede Quelle auf diesem Computer und meldet **Gefunden** oder dass sie nicht gefunden wurde. Eine Quelle im Web wird nicht abgerufen, daher heißt es in ihrem Status, dass sie nicht geprüft wurde.
- **Werte aktualisieren** liest die gewählte Quelle von diesem Computer und gibt jeder Zelle, die nur ein Verweis auf eine ihrer Zellen ist, den Wert, den diese Zelle jetzt hat. Eine Zelle, die mehr mit dem Wert macht, etwa `=[1]Preise!A1*2`, behält die Zahl, die ihre Datei gespeichert hat, und die Meldung unter der Liste sagt, wie viele Zellen aktualisiert und wie viele nicht aktualisiert wurden. Werte aktualisieren ist ein Schritt, daher bringt **Rückgängig** die alten Werte zurück. Die neuen Werte werden beim Speichern auch in den eigenen Teil der Verknüpfung in der Datei geschrieben, damit die Arbeitsmappe sie beim nächsten Öffnen zeigt, auch wenn die Quelle nicht vorhanden ist.
- **Quelle ändern** lässt Sie für die gewählte Verknüpfung eine andere Datei auswählen, etwa wenn die Arbeitsmappe verschoben wurde. Die Formeln bleiben, wie sie sind. Der neue Ort wird beim Speichern in die Datei geschrieben, und **Rückgängig** nimmt die Änderung zurück.
- **Quelle öffnen** öffnet die gewählte Quelle in einem neuen Fenster, wenn sie gefunden werden kann.
- **Verknüpfung aufheben** wandelt jede Zelle, die die gewählte Quelle liest, in den Wert um, den sie jetzt zeigt, und einen Namen, der in ihr für eine Stelle stand, in **#BEZUG!**. JeffCrunch fragt zuerst. Verknüpfung aufheben ist ein Schritt, daher bringt **Rückgängig** die Formeln, die Namen und die Verknüpfungen zurück, bis Sie die Arbeitsmappe speichern. Ist keine Verknüpfung mehr übrig, wird die Datei ohne die Teile gespeichert, die sie enthielten.

## Formular

**Formular** (in der Gruppe **Datentools** und im Suchfeld) zeigt jeweils eine Zeile einer Liste als kleines Formular. Eine Liste ist eine Tabelle oder ein Zellbereich mit einer Zeile mit Namen oben und einer Datenzeile unter jedem Namen. Klicken Sie zuerst auf eine beliebige Zelle der Liste.

- Jedes Feld ist eine Spalte und trägt den Namen aus der obersten Zeile. Geben Sie in einem Feld einen Wert ein, um ihn zu ändern. Ein Feld, das abgeblendet ist, enthält eine Formel: Das Formular zeigt, was sie ergibt, und Sie ändern die Formel im Blatt.
- **Weitersuchen** und **Zurücksuchen** gehen zur nächsten und zur vorherigen Zeile. Wenn Sie zu einer anderen Zeile wechseln oder **Eingabe** drücken, wird das, was Sie in dieser Zeile eingegeben haben, gespeichert.
- **Neu** zeigt ein leeres Formular. Füllen Sie es aus, dann drücken Sie erneut **Neu**, **Weitersuchen** oder **Schließen**. Die Zeile wird unter der letzten Zeile der Liste angefügt. Eine Tabelle wächst um eine Zeile. Ist eine Zelle unter der Liste nicht leer, meldet das Formular es und fügt nichts hinzu.
- **Löschen** entfernt die Zeile, die Sie gerade ansehen, nachdem es nachgefragt hat. Die Zeilen darunter rücken nach oben. Eine Tabelle behält immer mindestens eine Datenzeile. Eine Zeile, die ausgeblendet ist oder die ein Filter ausblendet, wird im Formular nicht angezeigt, nicht gezählt und durch es nie gelöscht. Ist die Liste zu lang, um ganz gefunden zu werden, sagt das Formular, dass nur die ersten Zeilen angezeigt werden.
- **Wiederherstellen** nimmt zurück, was Sie in dieser Zeile eingegeben haben, bevor Sie sie verlassen.
- **Kriterien** lässt Sie nach Zeilen suchen. Geben Sie eine Bedingung in ein oder mehrere Felder ein, dann drücken Sie **Weitersuchen** oder **Zurücksuchen**. Eine Bedingung ist ein Wert, etwa **Ann** (Text stimmt mit dem Anfang des Wortes überein, und **?** und ***** stehen für Buchstaben), oder ein Wert nach einem Vergleichszeichen: **>100**, **<=5**, **<>0**, **=Oslo**. Eine Zeile muss jede Bedingung erfüllen, die Sie eingeben. Drücken Sie **Formular**, um zurückzukehren, oder **Löschen**, um neu zu beginnen. Solange Kriterien gesetzt sind, überspringen **Weitersuchen** und **Zurücksuchen** die Zeilen, die sie nicht erfüllen.
- **Schließen** speichert die Zeile und schließt das Formular.

Jede Zeile, die Sie ändern, hinzufügen oder löschen, ist ein Schritt, daher nimmt **Rückgängig** im Blatt sie in einem Zug zurück.

## Sortieren und Filtern

Die Gruppe **Sortieren und Filtern** hat dieselben Befehle wie das Menü **Sortieren und Filtern** auf der Registerkarte Start. Siehe [Sortieren und Filtern](sort-filter).

## Text in Spalten

Verwenden Sie dies, wenn eine Spalte mehrere Textteile enthält, die Sie in getrennten Spalten haben möchten, etwa „Schmidt, Anna, 31“.

1. Markieren Sie die Zellen von **einer** Spalte.
2. Wählen Sie auf der Registerkarte **Daten** die Option **Text in Spalten**.
3. Wählen Sie, wie der Text geteilt wird:
   - **An einem Trennzeichen aufteilen**: Aktivieren Sie die Zeichen, die zwischen den Teilen stehen: **Tabstopp**, **Semikolon**, **Komma**, **Leerzeichen** oder **Andere**, wo Sie Ihr eigenes Zeichen eingeben. **Aufeinanderfolgende Trennzeichen als eines behandeln** verhindert, dass zwei Kommas hintereinander einen leeren Teil ergeben. **Text in Anführungszeichen** nennt das Zeichen, das einen Teil umschließt, der nicht geteilt werden darf, etwa „Lee, Bo“. Innerhalb der Anführungszeichen steht ein Zeichenpaar für eines.
   - **An festen Positionen aufteilen**: Geben Sie die Stellen ein, an denen eine neue Spalte beginnt, wobei Zeichen ab 1 gezählt werden. Beispielsweise beginnt bei 5, 12 eine neue Spalte beim fünften und beim zwölften Zeichen.
4. Wählen Sie, was jeder Teil ist: **Allgemein** liest Zahlen und Datumswerte so, als hätten Sie sie eingegeben, und **Text** behält jeden Teil, wie er ist, sodass „007“ als „007“ bleibt.
   Um einen Teil anders zu behandeln, geben Sie seine Nummer unter **Teil** ein und wählen Sie, wie er gelesen wird: **Wie oben**, **Wie eingegeben**, **Text**, ein Datum im Format **Monat, Tag, Jahr**, **Tag, Monat, Jahr** oder **Jahr, Monat, Tag**, oder **Auslassen**, wodurch dieser Teil nirgends hingelangt. Der erste Teil ist 1. Ein Datumsteil darf den Monat als Namen haben (**5. März 2024**, **März 5, 2024**) auf Englisch oder in Ihrer Sprache, kann durch /, -, einen Punkt, ein Komma oder Leerzeichen getrennt sein und darf von einer Uhrzeit gefolgt werden (**10:30**, **10:30:45** oder **10:30 PM**). Ein Teil, der in der gewählten Reihenfolge kein Datum ist (ein Monat 13, ein Tag, den es nicht gibt, eine Jahreszahl mit nicht zwei oder vier Ziffern oder eine Uhrzeit, die keinen Sinn ergibt), bleibt als Text, genau wie er geschrieben wurde; er wird nie in einer anderen Reihenfolge gelesen.
5. Geben Sie unter **Teile einfügen ab** die erste Zelle für die Teile ein. Sie beginnt mit der ersten Zelle, die Sie markiert haben.
6. Der Kasten unter den Optionen zeigt die ersten Zeilen so geteilt, wie Sie es gewählt haben. Drücken Sie **OK**.

Die Teile kommen in die Zellen rechts neben der ersten Zelle und ersetzen, was dort stand. Text in Spalten ist ein Schritt, den Sie rückgängig machen können.

## Duplikate entfernen

Verwenden Sie dies, um nur die erste von jeder Gruppe sich wiederholender Zeilen zu behalten.

1. Markieren Sie die Zellen der Liste oder eine Zelle darin. JeffCrunch nimmt den ganzen Datenbereich um eine einzelne Zelle.
2. Wählen Sie **Duplikate entfernen**.
3. Aktivieren Sie **Meine Daten haben eine Kopfzeile**, wenn die erste Zeile Namen enthält. Diese Zeile bleibt stehen und wird nicht verglichen.
4. Aktivieren Sie die Spalten, die übereinstimmen müssen, damit zwei Zeilen als Wiederholungen gelten. Zwei Zeilen gelten nur dann als Wiederholung, wenn jede aktivierte Spalte gleich ist. Groß- und Kleinschreibung gelten als gleich, und eine Formel zählt als der Wert, den sie ergibt.
5. Drücken Sie **OK**. Das Dialogfeld teilt Ihnen mit, wie viele Zeilen entfernt wurden und wie viele übrig sind.

Die Zeilen unter einer entfernten Zeile rücken innerhalb der markierten Zellen nach oben, mit ihren Formaten und Formeln. Die Zellen unter der Markierung bewegen sich nicht. Die leeren Zeilen, die unten in der Markierung übrig bleiben, werden gelöscht. Duplikate entfernen ist ein Schritt, den Sie rückgängig machen können.

## Zielwertsuche

Verwenden Sie dies, wenn Sie die Antwort kennen, die Sie wollen, aber nicht die Zahl, die sie ergibt. Beispielsweise enthält eine Zelle für eine Zahlung eine Formel mit einem Zinssatz, und Sie möchten, dass die Zahlung 500 beträgt. Die Zielwertsuche probiert Zahlen in der Zinszelle aus, bis die Zahlung 500 ist.

1. Wählen Sie auf der Registerkarte **Daten** die Option **Zielwertsuche**.
2. Geben Sie unter **Zelle mit der Formel** die Zelle ein, die die Formel enthält, etwa B3. Sie beginnt mit der Zelle, die Sie markiert haben.
3. Geben Sie unter **Gewünschter Wert** die Antwort ein, die die Formel ergeben soll.
4. Geben Sie unter **Veränderbare Zelle** die Zelle ein, die die Zielwertsuche ändern darf, etwa B1. Sie muss eine Zahl enthalten, keine Formel.
5. Drücken Sie **OK**.

Findet die Zielwertsuche eine Zahl, bleibt sie in der veränderbaren Zelle, und die Statusleiste nennt sie. Kann sie keine finden, ändert sich nichts, und Sie erhalten eine Meldung. Versuchen Sie einen anderen Startwert in der veränderbaren Zelle und prüfen Sie, ob die Formel tatsächlich diese Zelle verwendet. Die Zielwertsuche ist ein Schritt, den Sie rückgängig machen können.

## Szenario-Manager

Ein Szenario ist eine benannte Gruppe von Werten für einige Zellen. Verwenden Sie Szenarien, um „Was wäre wenn“ auf einem Blatt durchzuspielen. Beispielsweise können Sie ein Szenario „Niedrige Umsätze“ und ein Szenario „Hohe Umsätze“ für dieselben Eingabezellen behalten und das anzeigen, das Sie ansehen möchten.

1. Wählen Sie auf der Registerkarte **Daten** den **Szenario-Manager**.
2. Drücken Sie **Hinzufügen**. Geben Sie einen Namen ein, etwa Hohe Umsätze. Unter **Veränderbare Zellen** geben Sie die Zellen ein, die das Szenario setzt, etwa B1:B3 oder D5. Ein Szenario kann bis zu 32 Zellen ändern. Die Zellen, die Sie markiert haben, werden für Sie eingetragen. Jede Zelle beginnt mit dem Wert, den sie jetzt enthält. Geben Sie in der Tabelle den Wert ein, den dieses Szenario verwenden soll, und drücken Sie **OK**.
3. Wählen Sie ein Szenario in der Liste und drücken Sie **Anzeigen**, um seine Werte in die Zellen zu setzen. Ein Doppelklick auf einen Namen tut dasselbe. Drücken Sie **Bearbeiten**, um seinen Namen, seinen Kommentar oder seine Werte zu ändern. Drücken Sie **Löschen**, um es zu entfernen.

Anzeigen, Hinzufügen, Bearbeiten und Löschen sind jeweils ein Schritt, den Sie rückgängig machen können.

**Übersicht** stellt alle Szenarien nebeneinander auf einem neuen Blatt namens Szenarioübersicht dar. Es fragt nach den Ergebniszellen, also den Zellen, die Sie vergleichen möchten, etwa die Summe in B10. Für jedes Szenario zeigt die Übersicht die Werte der veränderbaren Zellen und was die Ergebniszellen ergeben, berechnet mit den Werten dieses Szenarios. Eine Spalte namens Aktuelle Werte zeigt, wie die Zellen waren, als Sie die Übersicht erstellt haben. Ihre eigenen Zellen bleiben unverändert.

Die Szenarien werden in der Arbeitsmappe gespeichert. Eine Arbeitsmappe, die mit einem anderen Programm erstellt wurde, behält ihre Szenarien, und Sie sehen sie hier. Eine Kopie, die als älteres .xls-Format oder als .ods gespeichert wird, enthält sie nicht, und das Speichern weist darauf hin.

## Teilergebnis

Verwenden Sie dies, um unter jeder Gruppe von Zeilen, die in einer Spalte denselben Eintrag haben, eine Reihe von Summen und unten eine Gesamtsumme einzufügen. Die Liste braucht eine Kopfzeile und sollte nach der Spalte sortiert sein, nach der Sie gruppieren, damit gleiche Einträge nebeneinander stehen.

1. Wählen Sie eine Zelle in der Liste.
2. Wählen Sie **Teilergebnis** in der Gruppe **Gliederung** auf der Registerkarte **Daten**.
3. Wählen Sie unter **Bei jeder Änderung in** die Spalte, die die Zeilen gruppiert, etwa Region.
4. Wählen Sie unter **Funktion verwenden** aus, was berechnet werden soll: **Summe**, **Anzahl**, **Mittelwert**, **Max**, **Min** und weitere.
5. Aktivieren Sie unter **Teilergebnis hinzufügen zu** jede Spalte, die summiert werden soll.
6. Lassen Sie **Aktuelle Teilergebnisse ersetzen** aktiviert, um bereits vorhandene Teilergebnisse zu ersetzen.
7. **Zusammenfassung unter Daten** übernimmt die Einstellung der Blattgliederung. Lassen Sie sie aktiviert, damit jede Summenzeile unter ihrer Gruppe steht, oder deaktivieren Sie sie, damit jede Summenzeile über ihrer Gruppe steht, mit der Gesamtsumme oben. Drücken Sie **OK**.

Jede Summenzeile heißt „Ost Gesamt“ (oder den Eintrag, zu dem sie gehört) und enthält eine TEILERGEBNIS-Formel, die die anderen Summenzeilen ausschließt. Die Zeilen jeder Gruppe sind gruppiert, sodass Sie mit den Schaltflächen 1, 2 und 3 neben den Zeilen nur die Summen anzeigen können. Um die Teilergebnisse zu entfernen, öffnen Sie **Teilergebnis** erneut und drücken Sie **Alle entfernen**. Hat das Blatt schon eigene Gruppen und liegen die Teilergebnisse auf der anderen Seite, nennt die Statusleiste, dass diese Gruppen ihre Zusammenfassungszeilen nun auf dieser Seite haben, und **Alle entfernen** stellt die Seite so wieder her, wie sie vor dem ersten Teilergebnis war, sofern Sie sie seitdem nicht selbst geändert haben. Liegen die Summen oben, sitzen die Gliederungsschaltflächen an den Summenzeilen, daher zeigt oder verbirgt eine Plus- oder Minus-Schaltfläche neben „Ost Gesamt“ die Ost-Zeilen darunter. Deaktivieren Sie **Aktuelle Teilergebnisse ersetzen**, müssen die neuen Summen auf derselben Seite stehen wie die bereits vorhandenen. Andernfalls ändert sich nichts, und eine Meldung sagt es. Das Hinzufügen oder Entfernen von Teilergebnissen ist ein Schritt, den Sie rückgängig machen können.

## Erweiterter Filter

Die Filterschaltflächen wählen Zeilen jeweils nach einer Spalte aus. **Erweitert** (in der Gruppe **Sortieren und Filtern**) lässt Sie die Bedingungen auf dem Blatt schreiben, sodass sie so lang sein können, wie Sie brauchen.

1. Kopieren Sie neben der Liste die Überschriften der Spalten, die Sie prüfen möchten, in eine Zeile leerer Zellen.
2. Schreiben Sie unter jede Überschrift eine Bedingung. Bedingungen in **derselben Zeile** müssen alle zutreffen (das ist „und“). Bedingungen in **verschiedenen Zeilen** sind Alternativen: Eine Zeile der Liste muss nur eine dieser Zeilen erfüllen (das ist „oder“).
3. Wählen Sie **Erweitert**. Prüfen Sie, dass **Listenbereich** die Liste mit ihrer Kopfzeile ist, und geben Sie die Zellen Ihrer Überschriften und Bedingungen unter **Bedingungsbereich** ein.
4. Wählen Sie **Die übrigen Zeilen in der Liste ausblenden** oder **Zeilen an eine andere Stelle kopieren** und geben Sie die erste Zelle der Stelle ein, etwa H1. Aktivieren Sie **Zeilen auslassen, die einer früheren Zeile entsprechen**, um nur je eine zu kopieren.
5. Drücken Sie **OK**.

So schreiben Sie eine Bedingung:

- Ein Wort, etwa **An**, wählt Text, der damit beginnt. Groß- und Kleinschreibung gelten als gleich. **?** steht für ein beliebiges Zeichen und ***** für eine beliebige Folge von Zeichen.
- Eine Zahl wählt Zellen, die ihr entsprechen.
- **=Ann** wählt Text, der genau Ann ist. **=** allein wählt leere Zellen.
- **>**, **>=**, **<**, **<=** und **<>** (ungleich) vor einer Zahl oder einem Wort vergleichen damit, etwa **>25**. **<>** allein wählt Zellen, die nicht leer sind.

Eine Zeile mit Bedingungen ohne Inhalt wählt jede Zeile. Um die ausgeblendeten Zeilen wieder anzuzeigen, wählen Sie **Löschen**. Eine Kopie wird sofort erstellt und ändert sich nicht, wenn sich die Liste ändert. Erweiterter Filter ist ein Schritt, den Sie rückgängig machen können.

## Datenüberprüfung

Verwenden Sie dies, um festzulegen, was in bestimmte Zellen eingegeben werden darf, damit eine falsche Eingabe gestoppt oder hinterfragt wird.

1. Markieren Sie die Zellen.
2. Wählen Sie **Datenüberprüfung** in der Gruppe **Datentools** der Registerkarte **Daten**.
3. Wählen Sie auf der Registerkarte **Einstellungen** unter **Zulassen**: **Beliebiger Wert** (keine Regel), **Ganze Zahl**, **Dezimalzahl**, **Liste**, **Datum**, **Uhrzeit**, **Textlänge** oder **Benutzerdefiniert**.
4. Bei einer Zahl, einem Datum, einer Uhrzeit oder einer Textlänge wählen Sie unter **Daten** (**zwischen**, **nicht zwischen**, **gleich**, und so weiter) und geben die Grenzen ein. Eine Grenze kann ein Wert oder eine Formel sein, die mit = beginnt.
5. Bei einer **Liste** geben Sie die Auswahlmöglichkeiten mit Kommas dazwischen ein, etwa Rot,Grün,Blau, oder einen Zellbereich nach =, etwa =$A$1:$A$5. Die Zelle zeigt dann einen Pfeil mit den Auswahlmöglichkeiten. Deaktivieren Sie **Dropdown-Liste in Zelle**, um den Pfeil zu verbergen.
6. Bei **Benutzerdefiniert** geben Sie eine Formel ein, die mit = beginnt. Die Eingabe ist zulässig, wenn die Formel wahr ist.
7. **Leere Zellen ignorieren** lässt eine leere Zelle durch.

Auf der Registerkarte **Eingabemeldung** aktivieren Sie das Kästchen und schreiben einen Titel und eine Meldung. Sie erscheinen neben der Zelle, sobald sie markiert ist.

Auf der Registerkarte **Fehlermeldung** wählen Sie, was mit einer unzulässigen Eingabe geschieht. **Beenden** lehnt sie ab. **Warnung** fragt, ob sie behalten werden soll. **Information** teilt es der Person mit und behält die Eingabe. Schreiben Sie einen Titel und eine Meldung für die Fehlermeldung.

**Ungültige Daten einkreisen** (neben **Datenüberprüfung**) setzt eine rote Ellipse um jede Zelle im Blatt, deren Wert ihre Regel nicht zulässt, etwa eine Zahl, die schon vor der Regel dort stand, oder das Ergebnis einer Formel. Eine Meldung sagt Ihnen, wenn alle Zellen in Ordnung sind. Eine Zelle, die Sie korrigieren, verliert ihre Ellipse. **Überprüfungskreise entfernen** nimmt alle Ellipsen weg.

**Alle löschen** nimmt die Regeln von den markierten Zellen. Die neue Regel ersetzt jede Regel, die die markierten Zellen hatten; andere Zellen behalten ihre. Das Ändern von Regeln ist ein Schritt, den Sie rückgängig machen können, und die Regeln werden in der Datei gespeichert.

## Konsolidieren

Verwenden Sie dies, um ähnliche Bereiche, etwa dieselbe Tabelle aus mehreren Blättern, zu einer Tabelle zusammenzufassen.

1. Wählen Sie **Konsolidieren** in der Gruppe **Datentools** der Registerkarte **Daten**.
2. Wählen Sie die **Funktion**, mit der kombiniert werden soll, etwa **Summe** oder **Mittelwert**.
3. Geben Sie einen Bereich in das Feld ein und drücken Sie **Hinzufügen**. Verwenden Sie **Tabelle2!A1:C10** für einen Bereich auf einem anderen Blatt. Fügen Sie jeden Bereich hinzu, den Sie kombinieren möchten. Wählen Sie einen Bereich in der Liste und drücken Sie **Löschen**, um ihn zu entfernen.
4. Haben die Bereiche Namen in ihrer ersten Zeile, aktivieren Sie **Die obere Zeile enthält die Spaltennamen**. Haben sie Namen in ihrer ersten Spalte, aktivieren Sie **Die linke Spalte enthält die Zeilennamen**.
5. Geben Sie unter **Ergebnis ausgeben in** die erste Zelle für das Ergebnis ein.
6. Aktivieren Sie **Verknüpfungen zu den Quelldaten erstellen**, wenn jedes Ergebnis eine Formel sein soll, die seine Quellzellen liest, sodass es sich ändert, wenn sie sich ändern. Ohne dies sind die Ergebnisse einfache Zahlen.
7. Drücken Sie **OK**.

Sind keine Namen aktiviert, wird die Zelle an derselben Stelle in jedem Bereich kombiniert (zuerst die erste Zelle jedes Bereichs, dann die zweite und so weiter). Sind Namen aktiviert, werden Zellen mit denselben Namen kombiniert, unabhängig davon, wo sie in jedem Bereich stehen, und ein Name, den nur einige Bereiche haben, erhält trotzdem eine Zeile oder Spalte. Konsolidieren ist ein Schritt, den Sie rückgängig machen können.

## Prognoseblatt

Das Prognoseblatt erstellt ein neues Blatt mit einer Tabelle und einem Diagramm zukünftiger Werte, berechnet aus einer Zeitachse und einer Reihe von Werten. Es ermittelt den Trend und die sich wiederholende Saison der Werte und fügt ein Band hinzu, innerhalb dessen die zukünftigen Werte voraussichtlich bleiben.

1. Markieren Sie die Zeitachse und die Werte, zwei nebeneinanderliegende Spalten (die Zeitachse zuerst). Die Zeitachse besteht aus Datumswerten oder Zahlen mit gleichen Abständen, etwa jeden Monat oder alle 5 Einheiten. Eine erste Zeile mit Namen wird ausgelassen.
2. Wählen Sie **Prognoseblatt** in der Gruppe **Prognose** der Registerkarte **Daten**.
3. Ein Bild zeigt die Prognose und ändert sich, wenn Sie die Auswahl ändern. Wählen Sie **Liniendiagramm** oder **Säulendiagramm**.
4. Stellen Sie die Optionen ein:
   - **Zeitachsenbereich** und **Wertebereich** sind die Zellen, die gelesen werden. Schreiben Sie hier andere Zellen, falls die Auswahl falsch war.
   - **Prognosebeginn** ist leer, um nach dem letzten Punkt zu beginnen. Ein Datum oder eine Zahl vor dem letzten Punkt beginnt dort und verwendet nur die Punkte davor, sodass Sie die Prognose mit dem vergleichen können, was tatsächlich eingetreten ist.
   - **Prognoseende** ist der letzte Zeitpunkt, für den prognostiziert wird. Es werden höchstens 10.000 Punkte prognostiziert.
   - **Konfidenzintervall** gibt an, wie sicher das Band ist, zu Beginn 95 %.
   - **Saisonalität** wird aus den Werten ermittelt, oder Sie können die Länge der Saison in Punkten festlegen oder keine wählen. Die Werte müssen zwei volle Saisons umfassen.
   - **Fehlende Punkte auffüllen mit** legt fest, was ein Zeitpunkt ohne Wert erhält: eine gerade Linie zwischen seinen Nachbarn oder null.
   - **Doppelte Werte zusammenfassen mit** legt fest, wie Werte zum selben Zeitpunkt kombiniert werden: Mittelwert, Anzahl, Anzahl (Text), Max, Median, Min oder Summe.
   - **Prognosestatistik einbeziehen** fügt eine Tabelle mit Alpha, Beta, Gamma, MASE, SMAPE, MAE und RMSE hinzu, die zeigt, wie gut die Prognose zu den Werten passt.
5. Ist etwas falsch, nennt das Dialogfeld es in einfachen Worten (Schritte, die nicht gleich sind, zu wenige Punkte, Text in den Werten), und **Erstellen** wartet.
6. Drücken Sie **Erstellen**.

Das neue Blatt wird vor das Blatt gesetzt, auf dem Sie waren. Seine Tabelle hat die Spalten Zeitachse, Werte, Prognose, Untere Konfidenzgrenze und Obere Konfidenzgrenze. Die Prognose und die Grenzen sind Formeln, die `PROGNOSE.ETS` und `PROGNOSE.ETS.KONFINT` auf den eigenen Spalten Zeitachse und Werte der Tabelle verwenden, daher werden sie neu berechnet, wenn Sie einen Wert ändern. Das Diagramm zeigt die Werte, die Prognose und das Band. Das Prognoseblatt ist ein Schritt, den Sie rückgängig machen können.

Die Zahlen können sich um einige Prozent von denen anderer Tabellenkalkulationsprogramme unterscheiden, die ihre eigene Art verwenden, die Glättung anzupassen. Eine Prognose, die eine Datei bereits enthält, behält die Werte, die die Datei gespeichert hat, bis sich die Daten ändern, die sie liest.

Eine Datei mit mehr als 1.000.000 Punkten wird nicht verwendet.
