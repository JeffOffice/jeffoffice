# Datentools
<!-- keywords: Prognoseblatt, Prognose, zukünftige Werte, Konfidenzintervall, Saisonalität, Trend, Glättung, Formular, Datenmaske, Dateneingabe, Datensatz, neuer Datensatz, Weitersuchen, Vorheriges suchen, Kriterien, Szenario-Manager, Szenarien, Was-wäre-wenn, Szenarioübersicht, Daten, Datenregisterkarte, Text in Spalten, Aufteilen, Trennzeichen, Komma, Tabstopp, feste Breite, Duplikate entfernen, Zielwertsuche, Teilergebnis, Summen, erweiterter Filter, Bedingungen, Datenüberprüfung, ungültige Daten einkreisen, rote Ovale, Überprüfungskreise entfernen, Konsolidieren, Bereiche zusammenfassen, zulassen, Liste, Dropdown, Eingabemeldung, Fehlermeldung, wiederholte Zeilen, eindeutig, Textdatei, CSV, aus Text, Spalten, Trennzeichen, Anführungszeichen, Verknüpfungen bearbeiten, Werte aktualisieren, Quelle ändern, Verknüpfungen, extern, Quelle, Verknüpfung aufheben, Status prüfen, Quelle öffnen -->

Die Registerkarte **Daten** enthält die Werkzeuge, die mit Wertelisten arbeiten: Text aus einer Datei holen, eine Liste sortieren, Text in Spalten aufteilen und wiederholte Zeilen entfernen.

## Text in Blatt importieren

**Text in Blatt importieren** befindet sich in der Gruppe **Daten abrufen**, neben **Aus Text/CSV**. Aus Text/CSV öffnet eine Datei als neue Arbeitsmappe. Dieser Befehl fügt die Werte der Datei in das Blatt ein, mit dem Sie gerade arbeiten, und zwar beginnend mit dem ersten Wert in der ausgewählten Zelle. Wählen Sie eine Datei aus, dann öffnet sich dasselbe Fenster, in dem Sie festlegen, wie die Datei in Spalten aufgeteilt wird und was jede Spalte enthält (siehe unten). Die Werte werden als ein Schritt von **Rückgängig** eingefügt und ersetzen den bisherigen Inhalt dieser Zellen.

Es gibt einige Grenzen, und Sie werden informiert, wenn eine davon erreicht wird:

- Es werden nur Textdateien mit Werten gelesen (.csv, .tsv oder .txt). Eine Arbeitsmappe oder eine andere Dateiart wird abgelehnt, auch wenn der Name auf .csv endet. Zum Ansehen verwenden Sie **Öffnen**.
- Ein Feld bleibt Text, sofern es keine einfache Zahl ist, sodass ein Code wie 007 seine Nullen behält. Ein Feld, das mit einem Gleichheitszeichen beginnt, wird nur dann zur Formel, wenn **Formeln lesen** aktiviert ist und die Datei nicht von außen stammt, etwa aus einem Download. Bei einer Datei von außen bleiben solche Felder Text, und Sie werden darüber informiert.
- Ein Schritt übernimmt höchstens 100.000 Zellen. Zeilen, die nicht hineinpassen, werden ausgelassen.
- Das Blatt endet bei seiner letzten Zeile und Spalte. Spalten und Zeilen jenseits dieser Kante werden ausgelassen. Liegt die ausgewählte Zelle so weit hinten, dass nichts hineinpasst, wird nichts importiert, und Sie werden aufgefordert, eine Zelle weiter vorn auszuwählen.
- Es werden nur die ersten 32 Megabyte einer Datei gelesen. Wenn der Rest ausgelassen wurde, werden Sie darüber informiert.

Wenn etwas ausgelassen wird, nennt die Meldung die Anzahl der Zeilen und Spalten und erinnert daran, dass **Textdatei öffnen** auf der Registerkarte Datei die ganze Datei als eigene Arbeitsmappe öffnet.

## Aus Text/CSV

**Aus Text/CSV** öffnet eine Textdatei (.csv, .tsv oder .txt). Der Befehl entspricht **Textdatei öffnen** auf der Registerkarte Datei. JeffCrunch fragt, wie die Datei in Spalten aufgeteilt wird und was jede Spalte enthält, und zeigt sie dann als neue Arbeitsmappe an. Dasselbe Fenster erscheint, wenn Sie eine Textdatei öffnen oder **Textimport einfügen** verwenden.

Das Fenster schätzt anhand der ersten 200 Zeilen der Datei, was jede Spalte enthält, und zeigt die Schätzung im Feld über der Spalte an. Ändern Sie jede Spalte, die nicht stimmt, bevor Sie die Datei öffnen. Eine von Ihnen geänderte Art wird durch eine spätere Schätzung nie ersetzt, auch wenn Sie danach das Trennzeichen ändern. Eine Schätzung wirkt auf eine Spalte nur auf drei Arten: Sie lässt die Spalte **Wie eingegeben**, was bei einer Datei ohne jede Schätzung geschieht; sie macht die Spalte zu **Text**, um sie zu schützen; oder sie macht die Spalte zu Datumsangaben in einer Reihenfolge, die die Werte belegen. Dafür gelten folgende Regeln:

- Eine Spalte bleibt **Wie eingegeben**, wenn „Wie eingegeben“ ihre Werte richtig liest: Zahlen, WAHR und FALSCH, Uhrzeiten, Datumsangaben mit Monatsnamen, Zahlen mit Vorzeichen wie -5 und +3, Wörter und Versionsnummern wie 1.13.2. Eine Änderung würde sie nur verschlechtern.
- Eine Spalte ist nur dann ein **Datum**, wenn jeder Wert eine vierstellige Jahreszahl hat (oder ein vollständiges Datum wie 2024-05-13 ist) und in genau einer Reihenfolge als Datum gelesen wird (Monat, Tag, Jahr; Tag, Monat, Jahr; oder Jahr, Monat, Tag). Ihre Datumsangaben werden so angezeigt, wie Sie Datumsangaben eingeben würden. Passen mehrere Reihenfolgen zu allen Werten, etwa bei 05/06/2024, bleibt die Spalte als **Text** erhalten, das Fenster listet sie auf, und Sie wählen die Reihenfolge in ihrem Feld aus.
- Werte mit drei Zahlen und ohne vierstellige Jahreszahl, etwa 1.13.2 oder 13.05.24, werden durch die Schätzung nie zu Datumsangaben. Würde „Wie eingegeben“ sie als Text belassen, bleibt die Spalte „Wie eingegeben“. Würde „Wie eingegeben“ sie in Datumsangaben umwandeln, wird die Spalte **Text**. In beiden Fällen listet das Fenster eine Spalte auf, die Datumsangaben mit zweistelligen Jahreszahlen sein könnte, damit Sie eine Reihenfolge wählen können.
- Eine Spalte ist **Text**, wenn ein Wert eine führende Null vor weiteren Ziffern hat oder mehr als 15 Ziffern besitzt, wenn ein Pluszeichen vor sieben oder mehr Ziffern steht (eine Telefonnummer) oder wenn eine Exponentenschreibweise wie 1E5 neben anderen Werten steht.
- Ein Wert, der mit einem Gleichheitszeichen beginnt, wird dem Feld **Formeln lesen** überlassen. Ist es aktiviert, bleibt die Spalte „Wie eingegeben“, damit der Wert als Formel gelesen wird. Ist es nicht aktiviert, ist die Spalte **Text**.
- Aktivieren Sie **Die erste Zeile enthält Spaltennamen**, dann wird die erste Zeile bei der Schätzung nicht berücksichtigt. Das Fenster aktiviert es, wenn die erste Zeile Text über Zahlen oder Datumsangaben ist.
- Die Spalten nach der hundertsten werden als Text importiert.

Nur die ersten 200 Zeilen werden angesehen, daher kann ein Wert weiter unten eine Überraschung sein. In einer Datumsspalte kommt ein Wert weiter unten, der in der gewählten Reihenfolge kein Datum ist, als Text herein, niemals als falsches Datum. In einer Textspalte wird jeder Wert genau so übernommen, wie er geschrieben ist. In einer Spalte „Wie eingegeben“ wird ein Wert weiter unten so gelesen, wie „Wie eingegeben“ ihn an jeder anderen Stelle liest.

**Textimport einfügen** fügt den Text so ein, als hätten Sie ihn eingetippt, mit Ihren eigenen Dezimal- und Tausendertrennzeichen. Deshalb hat sein Fenster keine Felder für diese Trennzeichen, und die Schätzung liest den Text genauso, wie das Einfügen es tut. Das Fenster für eine Datei hat diese Felder.

## Aus Datei

**Aus Datei** in der Gruppe **Daten abrufen** lädt die Zeilen einer JSON-Datei, einer XML-Datei oder einer anderen Arbeitsmappe als Tabelle. Es können nur Dateien auf diesem Computer geladen werden. Eine Webadresse oder eine Datei auf einem anderen Computer wird abgelehnt.

1. Klicken Sie auf **Aus Datei**, dann auf **Durchsuchen** und wählen Sie die Datei aus. Die ersten Zeilen werden sofort angezeigt, mit der Art, die JeffCrunch für jede Spalte anhand dieser ersten Zeilen erkannt hat: Zahl, Datum, WAHR oder FALSCH, oder Text. Die ganze Datei wird beim Laden geprüft, daher kann eine Spalte am Ende Text sein. Auf dem Blatt ändert sich nichts, bis Sie auf **Laden** klicken.
2. Enthält die Datei mehrere Listen, wählen Sie die zu ladende aus. In einer JSON-Datei ist es eine Liste von Elementen mit benannten Werten, etwa `$.items`. In einer XML-Datei ist es ein Element, das sich wiederholt, etwa `/feed/entry`. In einer Arbeitsmappe ist es ein Blatt, eine Tabelle oder ein benannter Bereich.
3. Ein JSON-Element innerhalb eines Elements wird zu einer Spalte namens `outer.inner`, bis zu vier Ebenen tief. Eine Liste einfacher Werte wird entweder in einer Zelle zusammengefasst (die ersten 10.000 Werte) oder auf Spalten verteilt (die ersten 16), je nach Wahl. In XML werden die Attribute und die untergeordneten Elemente zu Spalten. Zwei verschiedene Werte teilen sich nie eine Spalte: Würden zwei denselben Namen bekommen, erhält der zweite eine angehängte Nummer oder in XML sein Präfix, und ein Hinweis sagt es. Ein Name, der innerhalb eines JSON-Elements wiederholt wird, behält seinen letzten Wert, und ein Hinweis sagt es. Eine Zahl, die zu groß oder zu klein für eine Zelle ist, bleibt als Text, wie geschrieben, und ein Zeichen, das nicht gelesen werden kann, wird als Ersatzzeichen angezeigt; beides wird vermerkt.
4. Aktivieren Sie **Alle Spalten als Text laden**, um jeden Wert so zu behalten, wie er geschrieben ist. Eine Spalte mit Zahlen und einer führenden Null, etwa 007, bleibt immer Text.
5. Geben Sie die Zelle ein, an der die Tabelle beginnt, und klicken Sie dann auf **Laden**. Würde die Tabelle Zellen mit Inhalt überdecken, fragt JeffCrunch, bevor es sie ersetzt. Ist kein Platz vorhanden oder ist das Blatt geschützt, werden Sie informiert, und nichts ändert sich.

Die Tabelle ist ein Schritt von **Rückgängig**. Sie merkt sich die Datei und Ihre Auswahl. Um die Datei erneut zu lesen, klicken Sie in der Tabelle auf eine Zelle und dann auf der Registerkarte Daten auf **Aktualisieren**. **Alle aktualisieren** daneben ist die große Schaltfläche: Sie liest alle Tabellen, die mit Daten abrufen erstellt wurden, und aktualisiert danach alle Pivot-Tabellen, alles als ein Schritt von Rückgängig. Die Tabelle wächst oder schrumpft mit den Zeilen der Datei. Spalten, die Sie neben der Tabelle hinzugefügt haben, bleiben erhalten: Eine Formel, die Sie nach unten kopiert haben, wird in neue Zeilen übernommen, und die Zeilen, die aus der Datei verschwunden sind, werden auch aus ihnen entfernt. Ist die Datei verschwunden oder kann sie nicht gelesen werden, werden Sie informiert, und nichts ändert sich. Haben sich die Spalten der Datei selbst geändert, werden Sie informiert, welche fehlen oder neu sind, und nichts ändert sich. Erstellen Sie die Tabelle dann mit Daten abrufen neu, oder stellen Sie die Spalten in der Datei wieder her.

Die Verknüpfung zur Datei wird in der Tabelle in einer gespeicherten `.xlsx`-Arbeitsmappe gehalten, in einem Teil, den andere Programme ignorieren. Die Verknüpfung enthält den vollständigen Pfad der Datei auf diesem Computer, daher kann jeder, der die Arbeitsmappe erhält, diesen Pfad lesen. Um ihn vor dem Weitergeben zu entfernen, verwenden Sie **Prüfen**, dann **Links zu Datendateien** und dann **Entfernen**. Eine Kopie, die als andere Dateiart gespeichert wird, behält sie nicht, und **Kompatibilität prüfen** sagt das. **Prüfen** listet die Verknüpfungen unter **Links zu Datendateien** auf und kann sie entfernen. Die Tabellen und ihre Zellen bleiben erhalten.

Dateien werden mit Grenzen gelesen: eine Datei bis 64 MB, 200.000 Zeilen, 256 Spalten und 32.767 Zeichen in einer Zelle. XML mit einem Dokumenttyp oder mit Entitäten wird abgelehnt. Alles, was durch eine Grenze abgeschnitten wird, wird genannt.

## Abfragen und Verbindungen

**Abfragen und Verbindungen** in der Gruppe **Daten abrufen** listet jede Tabelle auf, die mit Daten abrufen erstellt wurde. Jede Zeile zeigt den Namen der Abfrage, die Datei, die sie liest, wann sie zuletzt lief, die Zeilen, die sie ergab, und ob sie ausgeführt werden kann. Wählen Sie eine Zeile und klicken Sie auf **Aktualisieren**, um die Datei erneut zu lesen, oder auf **Alle aktualisieren** für jede Abfrage, die ausgeführt werden kann. Eine Abfrage kann Schritte enthalten, etwa Spaltenauswahl, Zeilenfilterung, Sortierung oder das Umwandeln einer Spalte in eine Zahl oder ein Datum. Aktualisieren führt sie mit der Datei in ihrem jetzigen Zustand erneut aus. Kann ein Schritt nicht ausgeführt werden, werden Sie informiert, welcher Schritt es ist und warum, und die Tabelle behält ihre alten Daten. Eine Abfrage, die von einer neueren Version des Programms gespeichert wurde, wird aufgelistet, kann nicht ausgeführt werden und wird unverändert gespeichert. Eine Abfrage, die nicht gelesen werden kann, wird ebenfalls aufgelistet, und dies wird angezeigt.

Wählen Sie eine Zeile und klicken Sie auf **Bearbeiten** (oder klicken Sie in der Tabelle auf eine Zelle und verwenden Sie **Abfrage bearbeiten** unter **Tabellentools**), um die Schritte zu sehen und zu ändern. Das Fenster listet die Schritte in der Reihenfolge auf und zeigt die ersten 1.000 Zeilen der Datei nach dem gewählten Schritt. Klicken Sie auf die Überschrift einer Spalte oder drücken Sie auf einer Zelle die Menütaste, um einen Schritt für diese Spalte hinzuzufügen: entfernen, Spalten auswählen, umbenennen, Zeilen filtern, sortieren oder den Typ ändern. **Schritt umbenennen**, **Schritteinstellungen bearbeiten**, **Schritt löschen**, **Nach oben verschieben** und **Nach unten verschieben** ändern die Liste; ein Schritt, der nicht ausgeführt werden kann, sagt darunter, warum, und die Schritte danach sind abgeblendet; angezeigt werden die Zeilen nach dem letzten Schritt, der ausgeführt wurde. **Schließen & Laden** liest die Datei erneut durch die Schritte und legt die Zeilen als einen Schritt von **Rückgängig** in die Tabelle; **Abbrechen** ändert nichts. Das Fenster fragt nach, bevor es eine Datei aus einer geöffneten Arbeitsmappe liest, so wie **Aktualisieren** es tut.

Eine Formel, ein Diagramm oder ein anderer Bereich neben oder unter der Tabelle einer Abfrage liest die Zellen an ihrer Stelle, nicht die Zeilen, die sie zuerst gesehen hat. Ändert ein Schritt oder **Aktualisieren** die Anzahl oder die Auswahl der Zeilen, liest sie daher, was dann in diesen Zellen steht.

Wenn Sie eine Arbeitsmappe öffnen, die jemand anderes erstellt hat, werden ihre Abfragen erst gelesen, wenn Sie es bestätigen. Wenn Sie zum ersten Mal für eine Abfrage aus einer geöffneten Arbeitsmappe auf **Aktualisieren** oder **Alle aktualisieren** klicken, zeigt ein Feld den vollständigen Pfad der Datei, die die Arbeitsmappe lesen möchte. Klicken Sie nur dann auf **Datei lesen**, wenn Sie der Herkunft der Arbeitsmappe vertrauen. **Nicht lesen** lässt alles, wie es war. Nachdem Sie auf **Datei lesen** geklickt haben, fragt dieses Fenster nicht erneut nach derselben Datei, bis Sie es schließen. Die Antwort wird nie in der Arbeitsmappe gespeichert. Haben Sie unter **Optionen > Sicherheit** **Aktualisieren** gewählt, merkt sich JeffCrunch außerdem das Paar aus dieser Arbeitsmappe und dieser Datei in Ihren eigenen Einstellungen, und **Alle vergessen** dort löscht es. Eine Abfrage, die Sie selbst mit **Aus Datei** erstellt haben, wird ohne Nachfrage gelesen.

**Typ ändern** wandelt eine Spalte in Text, eine Zahl oder ein Datum um. Eine Zahl kann ein Dezimal- und ein Gruppierungszeichen haben, etwa 1.234,5 oder 1,234.5. Ein Gruppierungszeichen zählt nur zwischen Dreiergruppen von Ziffern, daher wird 12,34 nicht als 1234 gelesen. Ein Datum wird in der von Ihnen gewählten Reihenfolge gelesen, mit vierstelligem Jahr. Zweistellige Jahreszahlen, eine negative Zahl in Klammern wie (5) und ein Prozentwert wie 5 % werden nicht gelesen. Der Schritt hält an, nennt den Wert und seine Zeile, und die Tabelle behält ihre alten Daten. Filter und Sortierungen ordnen Zahlen zuerst, dann Datumsangaben im Format Jahr-Monat-Tag, dann Text und leere Zellen zuletzt. Ein Filter, der eine Zahl mit Text oder einem Datum vergleicht, behält nichts.

## Verknüpfungen bearbeiten

Enthält eine Arbeitsmappe Formeln, die eine andere Arbeitsmappe lesen (etwa ='[Preise.xlsx]Tabelle1'!A1), listet **Verknüpfungen bearbeiten** in der Gruppe **Daten abrufen** diese anderen Arbeitsmappen auf, die Quellen heißen. Jede Zeile zeigt, wo die Quelle liegt, und ihren Status. Bis die Arbeitsmappe mit ihren Quellen erneut geöffnet wird, zeigt sie die Zahlen, die ihre Datei aus ihnen gespeichert hat.

- **Status prüfen** sucht jede Quelle auf diesem Computer und meldet **Gefunden** oder dass sie nicht gefunden wurde. Eine Quelle im Web wird nie abgerufen: Ihr Status lautet **Nicht aktualisiert**, und **Werte aktualisieren** sowie **Quelle ändern** auf eine Webadresse ändern nichts; die in der Datei gespeicherten Werte werden angezeigt. Die Verknüpfung bleibt beim Speichern so, wie sie war.
- **Werte aktualisieren** liest die gewählte Quelle von diesem Computer und gibt jeder Zelle, die nur ein Verweis auf eine ihrer Zellen ist, den Wert, den diese Zelle jetzt hat. Eine Zelle, die mit dem Wert mehr macht, etwa `=[1]Preise!A1*2`, behält die Zahl, die ihre Datei gespeichert hat, und die Meldung unter der Liste sagt, wie viele Zellen aktualisiert wurden und wie viele nicht. Werte aktualisieren ist ein Schritt, sodass **Rückgängig** die alten Werte zurückbringt. Die neuen Werte werden beim Speichern außerdem in den eigenen Teil der Verknüpfung in der Datei geschrieben, sodass die Arbeitsmappe sie beim nächsten Öffnen zeigt, auch wenn die Quelle nicht vorhanden ist.
- **Quelle ändern** lässt Sie für die gewählte Verknüpfung eine andere Datei auswählen, etwa wenn die Arbeitsmappe verschoben wurde. Die Formeln bleiben, wie sie sind. Der neue Ort wird beim Speichern in die Datei geschrieben, und **Rückgängig** nimmt die Änderung zurück.
- **Quelle öffnen** öffnet die gewählte Quelle in einem neuen Fenster, wenn sie gefunden werden kann.
- **Verknüpfung aufheben** wandelt jede Zelle, die die gewählte Quelle liest, in den Wert, den sie jetzt anzeigt, und einen Namen, der für einen Ort darin stand, in **#BEZUG!**. JeffCrunch fragt vorher nach. Verknüpfung aufheben ist ein Schritt, sodass **Rückgängig** die Formeln, die Namen und die Verknüpfungen zurückbringt, bis Sie die Arbeitsmappe speichern. Ist keine Verknüpfung mehr übrig, wird die Datei ohne die Teile gespeichert, die sie enthalten haben.

### Eine Verknüpfung zu einer anderen Arbeitsmappe eingeben

Sie können den Namen einer Arbeitsmappe in eine Formel eingeben, etwa `=[Preise.xlsx]Tabelle1!A1*10`, oder mit einem Ordner, etwa `='Budgets/[Preise.xlsx]Tabelle1'!A1` oder `='/home/ich/Budgets/[Preise.xlsx]Tabelle1'!A1`. Ist diese Arbeitsmappe geöffnet, liest die Formel sie. Ist sie nicht geöffnet, sucht JeffCrunch im Ordner dieser Arbeitsmappe (oder dem Ordner, den Sie eingegeben haben), und nichts wird gelesen, bis ein Feld Ihnen den vollständigen Pfad der Datei zeigt und Sie auf **Datei lesen** klicken. Klicken Sie auf **Nicht lesen**, oder ist die Datei nicht vorhanden, wird die Formel nicht eingegeben, und eine Meldung sagt, warum. Eine Arbeitsmappe, die Sie noch nicht gespeichert haben, hat keinen Ordner, speichern Sie sie daher zuerst. Die Antwort wird genauso gemerkt wie bei den Verknüpfungen einer geöffneten Arbeitsmappe (siehe Sicherheit). Eine Webadresse wird nie gelesen, und eine Arbeitsmappe auf einem anderen Computer wird aus einer Formel nicht gelesen: Verwenden Sie dafür **Verknüpfungen bearbeiten**. Eine Arbeitsmappe, die aus einer nach einem Absturz von JeffCrunch aufbewahrten Kopie geöffnet wird, liest ihre Verknüpfungen beim Öffnen nie; die in ihr gespeicherten Werte werden angezeigt, und **Werte aktualisieren** klicken Sie selbst. Nur was Sie selbst in eine Zelle oder in das Datenformular eingeben, kann diese Frage stellen: Ein Wert, der in einem Szenario, einem Formularsteuerelement oder einer Liste gespeichert ist, erzeugt nie eine Verknüpfung zu einer Arbeitsmappe, die nicht geöffnet ist, und dafür wird nichts gefragt oder gelesen. Eine Webadresse, eine Datei auf einem anderen Computer und ein Name, den dieses Programm nicht lesen kann (etwa `CON` oder ein Name, der mit `\\?\` beginnt), werden aus einer Formel nie gelesen, und die Meldung zeigt bei einem sehr langen Namen nur den Anfang und das Ende.

## Formular

**Formular** (in der Gruppe **Datentools** und im Suchfeld) zeigt jeweils eine Zeile einer Liste als kleines Formular. Eine Liste ist eine Tabelle oder ein Zellbereich mit einer Zeile mit Namen oben und einer Datenzeile unter jedem Namen. Klicken Sie zuerst auf eine beliebige Zelle der Liste.

- Jedes Feld ist eine Spalte, beschriftet mit dem Namen in der obersten Zeile. Geben Sie in einem Feld ein, um den Wert zu ändern. Ein Feld, das ausgegraut ist, enthält eine Formel: Das Formular zeigt an, was sie ergibt, und Sie ändern die Formel im Blatt.
- **Weitersuchen** und **Vorheriges suchen** gehen zur nächsten und zur vorherigen Zeile. Wechseln Sie zu einer anderen Zeile oder drücken Sie **Eingabe**, dann wird das, was Sie in dieser Zeile eingegeben haben, geschrieben.
- **Neu** zeigt ein leeres Formular. Füllen Sie es aus und drücken Sie dann erneut **Neu**, **Weitersuchen** oder **Schließen**. Die Zeile wird unter die letzte Zeile der Liste gesetzt. Eine Tabelle wächst um eine Zeile. Ist eine Zelle unter der Liste nicht leer, teilt das Formular es mit und fügt nichts hinzu.
- **Löschen** entfernt die Zeile, die Sie gerade ansehen, nachdem Sie bestätigt haben. Die Zeilen darunter rücken nach oben. Eine Tabelle behält immer mindestens eine Datenzeile. Eine Zeile, die ausgeblendet ist oder die ein Filter ausblendet, wird im Formular nicht angezeigt, nicht gezählt und durch es nie gelöscht. Ist die Liste zu lang, um ganz gefunden zu werden, sagt das Formular, dass nur die ersten Zeilen angezeigt werden.
- **Wiederherstellen** nimmt zurück, was Sie in dieser Zeile eingegeben haben, bevor Sie sie verlassen.
- **Kriterien** erlaubt es Ihnen, nach Zeilen zu suchen. Geben Sie eine Bedingung in ein oder mehrere Felder ein und drücken Sie dann **Weitersuchen** oder **Vorheriges suchen**. Eine Bedingung ist ein Wert, etwa **Ann** (Text passt zum Anfang des Wortes, und **?** und ***** stehen für Buchstaben), oder ein Wert nach einem Zeichen: **>100**, **<=5**, **<>0**, **=Oslo**. Eine Zeile muss jede Bedingung erfüllen, die Sie eingeben. Drücken Sie **Formular**, um zurückzukehren, oder **Löschen**, um neu zu beginnen. Solange Kriterien gesetzt sind, überspringen **Weitersuchen** und **Vorheriges suchen** die Zeilen, die sie nicht erfüllen.
- **Schließen** schreibt die Zeile und schließt das Formular.

Jede Zeile, die Sie ändern, hinzufügen oder löschen, ist ein Schritt, sodass **Rückgängig** im Blatt sie mit einem Mal zurücknimmt.

## Sortieren und Filtern

Die Gruppe **Sortieren und Filtern** hat dieselben Befehle wie das Menü **Sortieren und Filtern** auf der Registerkarte Start. Siehe [Sortieren und Filtern](sort-filter).

## Text in Spalten

Verwenden Sie dies, wenn eine Spalte mehrere Textteile enthält, die Sie in getrennten Spalten haben möchten, etwa „Meier, Ann, 31“.

1. Wählen Sie die Zellen **einer** Spalte aus.
2. Wählen Sie auf der Registerkarte **Daten** die Option **Text in Spalten**.
3. Wählen Sie, wie der Text aufgeteilt werden soll:
   - **An einem Trennzeichen aufteilen**: Aktivieren Sie die Zeichen, die zwischen den Teilen stehen: **Tabstopp**, **Semikolon**, **Komma**, **Leerzeichen** oder **Anderes**, wobei Sie Ihr eigenes Zeichen eintippen. **Aufeinanderfolgende Trennzeichen als eines behandeln** verhindert, dass zwei Kommas hintereinander einen leeren Teil erzeugen. **Text in Anführungszeichen** nennt das Zeichen, das einen Teil umschließt, der nicht geteilt werden darf, etwa „Lee, Bo“. Innerhalb der Anführungszeichen stehen zwei Zeichen hintereinander für eines.
   - **An festen Positionen aufteilen**: Geben Sie die Positionen ein, an denen eine neue Spalte beginnt, wobei Zeichen ab 1 gezählt werden. Zum Beispiel beginnt 5, 12 eine neue Spalte beim fünften und beim zwölften Zeichen.
4. Wählen Sie, was jeder Teil ist: **Allgemein** liest Zahlen und Datumsangaben so, als hätten Sie sie eingegeben, und **Text** behält jeden Teil so, wie er ist, sodass „007“ „007“ bleibt.
   Um einen Teil anders zu behandeln, tragen Sie seine Nummer unter **Teil** ein und wählen Sie, wie er gelesen wird: **Wie oben**, **Wie eingegeben**, **Text**, eine Datumsangabe in der Form **Monat, Tag, Jahr**, **Tag, Monat, Jahr** oder **Jahr, Monat, Tag**, oder **Auslassen**, das diesen Teil nirgendwohin setzt. Der erste Teil ist 1. Ein Datumsteil darf den Monat als Namen enthalten (**5. März 2024**, **March 5, 2024**), auf Englisch oder in Ihrer Sprache, darf durch /, -, einen Punkt, ein Komma oder Leerzeichen getrennt sein und darf von einer Uhrzeit gefolgt werden (**10:30**, **10:30:45** oder **10:30 PM**). Ein Teil, der in der gewählten Reihenfolge kein Datum ist (ein Monat 13, ein Tag, den es nicht gibt, eine Jahreszahl, die nicht zwei oder vier Ziffern hat, oder eine Uhrzeit, die keinen Sinn ergibt), bleibt als Text, so wie er eingegeben wurde; er wird nie in einer anderen Reihenfolge gelesen.
5. Tragen Sie unter **Teile einfügen ab** die erste Zelle für die Teile ein. Sie beginnt mit der ersten Zelle, die Sie ausgewählt haben.
6. Das Feld unter den Auswahlmöglichkeiten zeigt die ersten Zeilen so aufgeteilt, wie Sie es gewählt haben. Klicken Sie auf **OK**.

Die Teile kommen in die Zellen rechts neben der ersten Zelle und ersetzen, was dort stand. Text in Spalten ist ein Schritt, den Sie rückgängig machen können.

## Duplikate entfernen

Verwenden Sie dies, um von jeder Gruppe sich wiederholender Zeilen nur die erste zu behalten.

1. Wählen Sie die Zellen der Liste aus oder eine Zelle darin. JeffCrunch nimmt den ganzen Datenbereich um eine einzelne Zelle.
2. Wählen Sie **Duplikate entfernen**.
3. Aktivieren Sie **Meine Daten haben eine Kopfzeile**, wenn die erste Zeile Namen enthält. Diese Zeile bleibt stehen und wird nicht verglichen.
4. Aktivieren Sie die Spalten, die übereinstimmen müssen, damit zwei Zeilen als Wiederholungen gelten. Zwei Zeilen wiederholen sich nur, wenn jede aktivierte Spalte gleich ist. Groß- und Kleinbuchstaben gelten als gleich, und eine Formel zählt als der Wert, den sie ergibt.
5. Klicken Sie auf **OK**. Das Dialogfeld sagt Ihnen, wie viele Zeilen entfernt wurden und wie viele übrig sind.

Die Zeilen unter einer entfernten Zeile rücken innerhalb der ausgewählten Zellen nach oben, mit ihren Formaten und Formeln. Die Zellen unter der Auswahl bewegen sich nicht. Die leeren Zeilen, die am Ende der Auswahl übrig bleiben, werden geleert. Duplikate entfernen ist ein Schritt, den Sie rückgängig machen können.

## Zielwertsuche

Verwenden Sie dies, wenn Sie die gewünschte Antwort kennen, aber nicht die Zahl, die sie ergibt. Zum Beispiel enthält eine Zelle für eine Zahlung eine Formel, die einen Zinssatz verwendet, und Sie möchten, dass die Zahlung 500 beträgt. Die Zielwertsuche probiert Zahlen in der Zinszelle aus, bis die Zahlung 500 ist.

1. Wählen Sie auf der Registerkarte **Daten** die Option **Zielwertsuche**.
2. Tragen Sie unter **Zelle mit der Formel** die Zelle ein, die die Formel enthält, etwa B3. Sie beginnt mit der Zelle, die Sie ausgewählt haben.
3. Tragen Sie unter **Gewünschter Wert** die Antwort ein, die die Formel ergeben soll.
4. Tragen Sie unter **Zu ändernde Zelle** die Zelle ein, die die Zielwertsuche ändern darf, etwa B1. Sie muss eine Zahl enthalten, keine Formel.
5. Klicken Sie auf **OK**.

Findet die Zielwertsuche eine Zahl, bleibt sie in der zu ändernden Zelle, und die Statusleiste sagt, welche es ist. Kann sie keine finden, ändert sich nichts, und Sie werden informiert. Versuchen Sie eine andere Startzahl in der zu ändernden Zelle, und prüfen Sie, ob die Formel diese Zelle tatsächlich verwendet. Die Zielwertsuche ist ein Schritt, den Sie rückgängig machen können.

## Szenario-Manager

Ein Szenario ist eine benannte Gruppe von Werten für einige Zellen. Verwenden Sie Szenarien, um „Was wäre wenn“ auf einem Blatt durchzuspielen. Behalten Sie zum Beispiel ein Szenario „Niedrige Umsätze“ und ein Szenario „Hohe Umsätze“ für dieselben Eingabezellen und zeigen Sie das an, das Sie sich ansehen möchten.

1. Wählen Sie auf der Registerkarte **Daten** die Option **Szenario-Manager**.
2. Klicken Sie auf **Hinzufügen**. Geben Sie einen Namen ein, etwa Hohe Umsätze. Tragen Sie unter **Veränderbare Zellen** die Zellen ein, die das Szenario setzt, etwa B1:B3 oder D5. Ein Szenario kann bis zu 32 Zellen ändern. Die Zellen, die Sie ausgewählt haben, werden für Sie eingetragen. Jede Zelle beginnt mit dem Wert, den sie jetzt hat. Tragen Sie in der Tabelle den Wert ein, den dieses Szenario verwenden soll, und klicken Sie auf **OK**.
3. Wählen Sie ein Szenario in der Liste und klicken Sie auf **Anzeigen**, um seine Werte in die Zellen zu setzen. Ein Doppelklick auf einen Namen tut dasselbe. Klicken Sie auf **Bearbeiten**, um Namen, Kommentar oder Werte zu ändern. Klicken Sie auf **Löschen**, um es zu entfernen.

Anzeigen, Hinzufügen, Bearbeiten und Löschen sind jeweils ein Schritt, den Sie rückgängig machen können.

**Übersicht** legt alle Szenarien nebeneinander auf einem neuen Blatt namens Szenarioübersicht ab. Es fragt nach den Ergebniszellen, also den Zellen, die Sie vergleichen möchten, etwa der Summe in B10. Für jedes Szenario zeigt die Übersicht die Werte der veränderbaren Zellen und was die Ergebniszellen ergeben, berechnet mit den Werten dieses Szenarios. Eine Spalte namens Aktuelle Werte zeigt, wie die Zellen waren, als Sie die Übersicht erstellt haben. Ihre eigenen Zellen bleiben, wie sie waren.

Die Szenarien werden in der Arbeitsmappe gespeichert. Eine Arbeitsmappe, die von einem anderen Programm erstellt wurde, behält ihre Szenarien, und Sie sehen sie hier. Eine Kopie, die als ältere .xls-Datei oder als .ods gespeichert wird, enthält sie nicht, und beim Speichern wird Sie darauf hingewiesen.

## Teilergebnis

Verwenden Sie dies, um unter jeder Gruppe von Zeilen mit demselben Eintrag in einer Spalte eine Reihe von Summen einzufügen und am Ende eine Gesamtsumme. Die Liste braucht eine Kopfzeile und sollte nach der Spalte sortiert sein, nach der Sie gruppieren, damit gleiche Einträge nebeneinander stehen.

1. Wählen Sie eine Zelle in der Liste aus.
2. Wählen Sie **Teilergebnis** in der Gruppe **Gliederung** der Registerkarte **Daten**.
3. Wählen Sie unter **Bei jeder Änderung in** die Spalte, die die Zeilen gruppiert, etwa Region.
4. Wählen Sie unter **Funktion verwenden** aus, was berechnet werden soll: **Summe**, **Anzahl**, **Mittelwert**, **Max**, **Min** und weitere.
5. Aktivieren Sie unter **Teilergebnis hinzufügen zu** jede Spalte, die summiert werden soll.
6. Lassen Sie **Aktuelle Teilergebnisse ersetzen** aktiviert, um vorhandene Teilergebnisse zu ersetzen.
7. **Zusammenfassung unter Daten** übernimmt die Einstellung der Gliederung des Blatts. Lassen Sie es aktiviert, damit jede Summenzeile unter ihrer Gruppe steht, oder deaktivieren Sie es, damit jede Summenzeile über ihrer Gruppe steht, mit der Gesamtsumme oben. Klicken Sie auf **OK**.

Jede Summenzeile heißt „Ost Gesamt“ (oder der Eintrag, für den sie gilt) und enthält eine TEILERGEBNIS-Formel, sodass sie die anderen Summenzeilen ausklammert. Die Zeilen jeder Gruppe werden gruppiert, sodass Sie mit den Schaltflächen 1, 2 und 3 neben den Zeilen nur die Summen anzeigen lassen können. Um die Summen zu entfernen, öffnen Sie **Teilergebnis** erneut und klicken Sie auf **Alle entfernen**. Wurden die Summen auf die andere Seite eines Blatts gesetzt, das bereits eigene Gruppen hatte, sagt die Statusleiste, dass diese Gruppen ihre Zusammenfassungszeilen nun auf dieser Seite haben, und **Alle entfernen** stellt die Seite so wieder her, wie sie vor dem ersten Teilergebnis war, sofern Sie sie seitdem nicht selbst geändert haben. Stehen die Summen oben, sitzen die Gliederungsschaltflächen an den Summenzeilen, sodass eine Plus- oder Minusschaltfläche neben „Ost Gesamt“ die Ost-Zeilen darunter ein- oder ausblendet. Deaktivieren Sie **Aktuelle Teilergebnisse ersetzen**, müssen die neuen Summen auf derselben Seite stehen wie die vorhandenen. Andernfalls wird nichts geändert, und eine Meldung sagt es. Das Hinzufügen oder Entfernen von Teilergebnissen ist ein Schritt, den Sie rückgängig machen können.

## Erweiterter Filter

Mit den Filterschaltflächen wählen Sie Zeilen jeweils nach einer Spalte aus. **Erweitert** (in der Gruppe **Sortieren und Filtern**) lässt Sie die Bedingungen auf dem Blatt schreiben, sodass sie so lang sein können, wie Sie es brauchen.

1. Kopieren Sie neben der Liste die Überschriften der Spalten, die Sie prüfen möchten, in eine Zeile leerer Zellen.
2. Schreiben Sie unter jede Überschrift eine Bedingung. Bedingungen in **derselben Zeile** müssen alle zutreffen (das ist „und“). Bedingungen in **verschiedenen Zeilen** sind Alternativen: Eine Zeile der Liste muss nur eine dieser Zeilen erfüllen (das ist „oder“).
3. Wählen Sie **Erweitert**. Prüfen Sie, dass **Listenbereich** die Liste mit ihrer Kopfzeile ist, und tragen Sie unter **Bedingungsbereich** die Zellen Ihrer Überschriften und Bedingungen ein.
4. Wählen Sie **Die übrigen Zeilen in der Liste ausblenden** oder **Ergebnisse an eine andere Stelle kopieren** und tragen Sie die erste Zelle des Ziels ein, etwa H1. Aktivieren Sie **Zeilen auslassen, die einer früheren Zeile entsprechen**, um nur eine von jeder zu kopieren.
5. Klicken Sie auf **OK**.

So schreiben Sie eine Bedingung:

- Ein Wort, etwa **An**, wählt Text, der damit beginnt. Groß- und Kleinbuchstaben gelten als gleich. **?** steht für ein beliebiges Zeichen und ***** für eine beliebige Zeichenfolge.
- Eine Zahl wählt Zellen aus, die ihr gleich sind.
- **=Ann** wählt Text, der genau Ann ist. **=** allein wählt leere Zellen.
- **>**, **>=**, **<**, **<=** und **<>** (ungleich) vor einer Zahl oder einem Wort vergleichen damit, etwa **>25**. **<>** allein wählt Zellen, die nicht leer sind.

Eine Bedingungszeile ohne Inhalt wählt jede Zeile aus. Um die ausgeblendeten Zeilen wieder anzuzeigen, wählen Sie **Löschen**. Eine Kopie wird sofort erstellt und ändert sich nicht, wenn sich die Liste ändert. Der erweiterte Filter ist ein Schritt, den Sie rückgängig machen können.

## Datenüberprüfung

Verwenden Sie dies, um festzulegen, was in manche Zellen eingegeben werden darf, sodass eine falsche Eingabe verhindert oder hinterfragt wird.

1. Wählen Sie die Zellen aus.
2. Wählen Sie **Datenüberprüfung** in der Gruppe **Datentools** der Registerkarte **Daten**.
3. Wählen Sie auf der Registerkarte **Einstellungen** unter **Zulassen**: **Beliebiger Wert** (keine Regel), **Ganze Zahl**, **Dezimalzahl**, **Liste**, **Datum**, **Uhrzeit**, **Textlänge** oder **Benutzerdefiniert**.
4. Wählen Sie für eine Zahl, ein Datum, eine Uhrzeit oder eine Textlänge unter **Daten** (**zwischen**, **nicht zwischen**, **gleich** und so weiter) und tragen Sie die Grenzen ein. Eine Grenze kann ein Wert oder eine Formel sein, die mit = beginnt.
5. Bei einer **Liste** tragen Sie die Auswahlmöglichkeiten durch Kommas getrennt ein, etwa Rot,Grün,Blau, oder tragen Sie nach = einen Zellbereich ein, etwa =$A$1:$A$5. Die Zelle zeigt dann einen Pfeil mit den Auswahlmöglichkeiten. Deaktivieren Sie **Dropdown in Zelle**, um den Pfeil auszublenden.
6. Bei **Benutzerdefiniert** tragen Sie eine Formel ein, die mit = beginnt. Die Eingabe ist zulässig, wenn die Formel wahr ist.
7. **Leere Zellen ignorieren** lässt eine leere Zelle durch.

Aktivieren Sie auf der Registerkarte **Eingabemeldung** das Kästchen und schreiben Sie einen Titel und eine Meldung. Sie werden neben der Zelle angezeigt, wann immer sie ausgewählt ist.

Auf der Registerkarte **Fehlermeldung** legen Sie fest, was mit einer unzulässigen Eingabe geschieht. **Beenden** lehnt sie ab. **Warnung** fragt, ob sie behalten werden soll. **Information** teilt es der Person mit und behält die Eingabe. Schreiben Sie einen Titel und eine Meldung für die Warnung.

**Ungültige Daten einkreisen** (neben **Datenüberprüfung**) zeichnet einen roten Kreis um jede Zelle im Blatt, deren Wert ihre Regel nicht zulässt, etwa eine Zahl, die schon vor der Regel dort stand, oder das Ergebnis einer Formel. Eine Meldung sagt Ihnen, wenn alle Zellen in Ordnung sind. Eine Zelle, die Sie korrigieren, verliert ihren Kreis. **Überprüfungskreise entfernen** nimmt alle Kreise weg.

**Alle löschen** entfernt die Regeln von den ausgewählten Zellen. Die neue Regel ersetzt alle Regeln, die die ausgewählten Zellen hatten; andere Zellen behalten ihre. Das Ändern von Regeln ist ein Schritt, den Sie rückgängig machen können, und die Regeln werden in der Datei gespeichert.

## Konsolidieren

Verwenden Sie dies, um Bereiche, die einander ähneln, etwa dieselbe Tabelle aus mehreren Blättern, zu einer Tabelle zusammenzufassen.

1. Wählen Sie auf der Registerkarte **Daten** in der Gruppe **Datentools** die Option **Konsolidieren**.
2. Wählen Sie die **Funktion**, mit der kombiniert werden soll, etwa **Summe** oder **Mittelwert**.
3. Tragen Sie einen Bereich in das Feld ein und klicken Sie auf **Hinzufügen**. Verwenden Sie **Tabelle2!A1:C10** für einen Bereich auf einem anderen Blatt. Fügen Sie jeden Bereich hinzu, den Sie kombinieren möchten. Wählen Sie einen Bereich in der Liste aus und klicken Sie auf **Löschen**, um ihn zu entfernen.
4. Haben die Bereiche Namen in ihrer ersten Zeile, aktivieren Sie **Oberste Zeile enthält Spaltennamen**. Haben sie Namen in ihrer ersten Spalte, aktivieren Sie **Linke Spalte enthält Zeilennamen**.
5. Tragen Sie unter **Ergebnis ausgeben in** die erste Zelle für das Ergebnis ein.
6. Aktivieren Sie **Verknüpfungen zu den Quelldaten erstellen**, wenn jedes Ergebnis eine Formel sein soll, die seine Quellzellen liest, sodass es sich ändert, wenn diese sich ändern. Ohne dies sind die Ergebnisse einfache Zahlen.
7. Klicken Sie auf **OK**.

Ohne aktivierte Namen wird die Zelle an derselben Stelle in jedem Bereich kombiniert (die erste Zelle jedes Bereichs, dann die zweite und so weiter). Mit aktivierten Namen werden Zellen mit denselben Namen kombiniert, egal wo sie in jedem Bereich stehen, und ein Name, den nur manche Bereiche haben, erhält trotzdem eine Zeile oder Spalte. Konsolidieren ist ein Schritt, den Sie rückgängig machen können.

## Prognoseblatt

Das Prognoseblatt erstellt ein neues Blatt mit einer Tabelle und einem Diagramm zukünftiger Werte, berechnet aus einer Zeitreihe und einer Folge von Werten. Es ermittelt den Trend und die sich wiederholende Saison der Werte und fügt ein Band hinzu, in dem die künftigen Werte voraussichtlich bleiben.

1. Wählen Sie die Zeitreihe und die Werte, zwei Spalten nebeneinander (die Zeitreihe zuerst). Die Zeitreihe besteht aus Datumsangaben oder Zahlen mit gleichen Abständen, etwa jeden Monat oder alle 5 Einheiten. Eine erste Zeile mit Namen wird ausgelassen.
2. Wählen Sie **Prognoseblatt** in der Gruppe **Prognose** der Registerkarte **Daten**.
3. Ein Bild zeigt die Prognose und ändert sich, wenn Sie die Einstellungen ändern. Wählen Sie **Liniendiagramm** oder **Säulendiagramm**.
4. Legen Sie die Einstellungen fest:
   - **Zeitachsenbereich** und **Wertebereich** sind die Zellen, die gelesen werden. Tragen Sie hier andere Zellen ein, wenn die Auswahl falsch war.
   - **Prognosebeginn** ist leer, um nach dem letzten Punkt zu beginnen. Ein Datum oder eine Zahl vor dem letzten Punkt beginnt dort und verwendet nur die Punkte davor, sodass Sie die Prognose mit dem vergleichen können, was tatsächlich geschah.
   - **Prognoseende** ist der letzte Zeitpunkt, für den prognostiziert wird. Es werden höchstens 10.000 Punkte prognostiziert.
   - **Konfidenzintervall** gibt an, wie sicher das Band ist, zu Beginn 95 %.
   - **Saisonalität** wird durch Betrachten der Werte ermittelt, oder Sie legen die Länge der Saison in Punkten fest oder wählen keine. Die Werte müssen zwei volle Saisons umfassen.
   - **Fehlende Punkte auffüllen mit** legt fest, was ein Zeitpunkt ohne Wert erhält: eine gerade Linie zwischen seinen Nachbarn oder null.
   - **Doppelte Werte zusammenfassen mit** legt fest, wie Werte zum selben Zeitpunkt kombiniert werden: Mittelwert, Anzahl, Anzahl (Werte), Max, Median, Min oder Summe.
   - **Prognosestatistik einbeziehen** fügt eine Tabelle mit Alpha, Beta, Gamma, MASE, SMAPE, MAE und RMSE hinzu, die angeben, wie gut die Prognose zu den Werten passt.
5. Ist etwas falsch, sagt das Dialogfeld in einfachen Worten, was (Schritte, die nicht gleich sind, zu wenige Punkte, Text in den Werten), und **Erstellen** wartet.
6. Klicken Sie auf **Erstellen**.

Das neue Blatt wird vor das Blatt gesetzt, auf dem Sie waren. Seine Tabelle hat die Spalten Zeitreihe, Werte, Prognose, Untere Konfidenzgrenze und Obere Konfidenzgrenze. Die Prognose und die Grenzen sind Formeln, die `FORECAST.ETS` und `FORECAST.ETS.CONFINT` auf den eigenen Spalten Zeitreihe und Werte der Tabelle verwenden, sodass sie neu berechnet werden, wenn Sie einen Wert ändern. Das Diagramm zeigt die Werte, die Prognose und das Band. Das Prognoseblatt ist ein Schritt, den Sie rückgängig machen können.

Die Zahlen können sich um einige Prozent von denen anderer Tabellenkalkulationsprogramme unterscheiden, da diese ihre eigene Methode zur Anpassung der Glättung verwenden. Eine Prognose, die eine Datei bereits enthält, behält die Werte, die die Datei gespeichert hat, bis sich die Daten, die sie liest, ändern.

Eine Datei mit mehr als 1.000.000 Punkten wird nicht verwendet.
