# Diagramme
<!-- keywords: Diagramm, Diagramme, Grafik, Säulendiagramm, Balkendiagramm, Liniendiagramm, Kreisdiagramm, Ringdiagramm, Flächendiagramm, Punktdiagramm, Diagramm einfügen, Diagramm aus Datei, Diagramm übernehmen, Diagrammdaten, Daten bearbeiten, Diagrammtitel, Legende, Datenbeschriftungen, Diagrammtyp, Diagrammformat, Achsen, Achsentitel, Gitternetzlinien, Diagrammformatvorlage, Trendlinie, Fehlerindikatoren, Diagrammfarben, Schnelllayout, Diagrammelemente formatieren -->

Ein **Diagramm** stellt Zahlen als Bild dar, zum Beispiel als Säulen, als Linie oder als Stücke eines Kreises. Dieser Abschnitt zeigt, wie Sie ein Diagramm auf einer Seite einfügen, wie Sie Ihre Zahlen eingeben und wie Sie das Aussehen ändern.

## Ein Diagramm auf einer Seite einfügen

1. Gehen Sie zu der Seite, auf der das Diagramm stehen soll.
2. Klicken Sie auf **Einfügen > Diagramm** und wählen Sie eine Art: Säule, gestapelte Säule, 100 % gestapelte Säule, Balken, gestapelter Balken, Linie, Linie mit Markierungen, Kreis, Ring, Fläche, gestapelte Fläche, Punkt, Netz, Netz mit Markierungen, gefülltes Netz, Hoch-Tief-Schluss, Eröffnung-Hoch-Tief-Schluss, Volumen-Hoch-Tief-Schluss, Volumen-Eröffnung-Hoch-Tief-Schluss, Blase oder Blase mit 3D-Effekt.

Ein **Börsendiagramm** zeigt Kurse: Für jede Kategorie gibt es eine Linie vom höchsten bis zum niedrigsten Kurs mit einem kleinen Punkt für den Schlusskurs. Wenn ein Eröffnungskurs vorhanden ist, wird zwischen Eröffnung und Schluss ein Balken gezeichnet (hell bei einem Anstieg, dunkel bei einem Rückgang). Das Diagramm wird genau aus Ihren Spalten in der Reihenfolge von links nach rechts gezeichnet, und niemand prüft, ob die Zahlen zu ihrer Stelle passen. Ordnen Sie die Spalten daher so an: Hoch, Tief und Schluss; Eröffnung, Hoch, Tief und Schluss; Volumen, Hoch, Tief und Schluss; oder Volumen, Eröffnung, Hoch, Tief und Schluss. Stehen die Spalten in einer anderen Reihenfolge, wird das Diagramm trotzdem gezeichnet, aber die Markierungen bedeuten etwas anderes (der Punkt für den Schluss liegt dann auf der dritten Kursspalte, und der Kasten reicht von der ersten bis zur letzten Kursspalte). Bei einem Volumen werden die Volumenwerte auf der linken Achse abgelesen, die Kurse an einer zweiten Achse rechts. Passt die Anzahl der Spalten nicht zur Art, nennt JeffOffice die benötigte Anzahl und erstellt kein Diagramm.

Ein **Blasendiagramm** zeigt für jeden Punkt drei Zahlen: wie weit er waagerecht liegt (x), wie hoch er liegt (y) und wie groß seine Blase ist (Größe). Wählen Sie in JeffCrunch die Zellen mit den x-Werten in der ersten Spalte aus und danach für jede Datenreihe eine Spalte mit y-Werten und eine Spalte mit Größen, sodass die Spalten ab der zweiten paarweise erscheinen. Eine übrig gebliebene letzte Spalte ergibt eine Datenreihe, deren Blasen alle gleich groß sind (dasselbe funktioniert auch zeilenweise). Mit nur zwei Spalten sind alle Blasen gleich groß. Eine einzelne Spalte oder Zeile wird mit einer Meldung abgelehnt, und es wird kein Diagramm erstellt. In Write, Deck und Pub listet **Daten bearbeiten** zuerst die x-Zahlen auf und daneben nebeneinander die y-Zahlen jeder Datenreihe und deren Größen. Die größte Blase ist etwa ein Viertel so hoch wie die Zeichnungsfläche des Diagramms, und jede andere Blase wird so gezeichnet, dass ihre Fläche, nicht ihre Breite, im Verhältnis zu ihrer Größe steht. Eine Blase der Größe 0, ohne Größe oder mit einer Größe, die keine Zahl ist, wird nicht gezeichnet. Auch eine negative Blase wird nicht gezeichnet, es sei denn, Sie blenden negative Blasen ein. Eine eingeblendete negative Blase ist weiß mit einer dünnen schwarzen Kontur und so groß wie ihre Größe ohne Minuszeichen. Die Achsen werden so breit angelegt, dass keine Blase abgeschnitten wird, außer Sie legen die Achsen selbst fest. Dann werden die Blasen am Rand der Zeichnungsfläche abgeschnitten. Der **3D-Effekt** schattiert jede Blase wie eine Kugel, die Blasen bleiben aber flache Kreise. Um die Darstellung der Blasen zu ändern, klicken Sie auf die Schaltfläche **Diagrammelemente** (+) und wählen Sie **Blasen**: Mit **Blasengrößenskala** legen Sie fest, wie groß die größte Blase ist, von 0 bis 300 Prozent (100 ist die übliche Größe; die Blasen wachsen langsamer als die Zahl). **Negative Blasen anzeigen** zeichnet die Blasen mit negativer Größe, und mit **Größe ist die Fläche** oder **Größe ist die Breite** legen Sie fest, was die Größe bedeutet. Für ein Blasendiagramm wird **Zeilen und Spalten tauschen** nicht angeboten, weil seine x-Zahlen, y-Zahlen und Größen nicht von derselben Art sind. Wenn Sie ein Diagramm in ein Blasendiagramm umwandeln, werden die Punkte nach ihren Kategorienummern angeordnet (bei Wörtern nach 1, 2, 3) und erhalten eine einheitliche Größe. Beim Zurückwandeln bleiben die Größen erhalten. Enthält ein Blasendiagramm mehr Blasen, als ein Bild zeigen kann, wird ein Teil davon gezeichnet, wobei die größten Blasen immer erhalten bleiben.

Ein **gestapeltes** Diagramm legt die Datenreihen übereinander. Ein **100 % gestapeltes** Diagramm macht jeden Stapel gleich hoch, sodass Sie Anteile sehen. Ein **Punktdiagramm** setzt jeden Punkt dorthin, wo seine beiden Zahlen es angeben.

Das Diagramm erscheint mit Beispielzahlen in der Seitenmitte, und die Registerkarte **Diagrammformat** wird geöffnet. Ein Diagramm ist ein Objekt wie ein Bild oder eine Form: Ziehen Sie es, um es zu verschieben, und ziehen Sie an einem Anfasser, um die Größe zu ändern (das Diagramm wird neu gezeichnet, damit seine Schrift passt). Mit **Drehen** in der Gruppe **Anordnen** drehen Sie es.

## Ein Diagramm aus einer Datei übernehmen

Klicken Sie auf **Einfügen > Diagramm > Aus Datei** und wählen Sie eine Präsentation (.pptx), ein Dokument (.docx) oder eine Arbeitsmappe (.xlsx). Enthält die Datei ein einziges Diagramm, wird es eingefügt. Enthält sie mehrere, zeigt eine Liste, wo jedes steht (die Folie, das Blatt oder den Absatz, auf den es folgt). Wählen Sie eines aus und klicken Sie auf **OK**. Es werden höchstens die ersten 200 Diagramme aufgelistet, und die Liste sagt Ihnen, wenn es mehr gibt.

- Das Diagramm wird in der Seitenmitte eingefügt, und das Einfügen lässt sich mit einem Schritt rückgängig machen.
- Ein Diagramm aus einer Präsentation oder einem Dokument kommt mit seiner Arbeitsmappe. Wenn das Raster seine Zahlen aufnehmen kann, ändert **Daten bearbeiten** die Zellen, wie bei jedem Diagramm, das eine Arbeitsmappe hat.
- Ein Diagramm aus einer Arbeitsmappe kommt mit den Zahlen, die es zeigt, nicht mit den Zellen der Arbeitsmappe. Die Statusleiste weist darauf hin. Wenn das Raster diese Zahlen aufnehmen kann, ändert **Daten bearbeiten** sie hier, niemals aber die Arbeitsmappe.
- Das Diagramm ist eine Kopie. Es wird keine Verknüpfung mit der Datei behalten, und spätere Änderungen an der Datei wirken sich nicht darauf aus. Eine Arbeitsmappe, die das Diagramm über einen Dateinamen oder eine Webadresse angibt, wird nie geöffnet. Das Diagramm behält die Zahlen, die es zeigt, und die Statusleiste meldet, dass die Arbeitsmappe nicht übernommen werden konnte.
- Manche Diagramme werden schreibgeschützt eingefügt: Das Diagramm wird so angezeigt, wie es ist, seine Zahlen lassen sich hier nicht ändern, und die Statusleiste nennt den Grund (zum Beispiel, weil es Teile enthält, die unverändert bleiben, oder weil es Zellen liest, die das Raster nicht nachbilden kann). Die Befehle für die Zahlen sind dann ausgegraut, und ihre QuickInfos sagen dasselbe.
- Ein Diagramm einer Art, die noch nicht gezeichnet werden kann, wird aufgelistet. Wenn Sie es auswählen, wird jedoch nichts eingefügt, und eine Meldung sagt das.

## Eigene Zahlen eingeben

Wählen Sie das Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Eine Tabelle öffnet sich.

- Die erste Spalte enthält die Wörter unter den Punkten (die **Kategorien**), zum Beispiel die Monate.
- Die erste Zeile enthält den Namen jeder **Datenreihe**, also einer Gruppe von Zahlen, zum Beispiel eines Produkts.
- Die übrigen Zellen enthalten die Zahlen.

Klicken Sie auf **Zeile hinzufügen** oder **Spalte hinzufügen**, um mehr einzufügen, oder auf **Letzte Zeile entfernen** bzw. **Letzte Spalte entfernen**, um welche zu löschen. Klicken Sie auf **OK**. Ist eine Zelle keine Zahl, wird das Diagramm nicht geändert, und die Statusleiste nennt Ihnen die betreffende Zeile. Ein Diagramm kann bis zu 200 Kategorien und 24 Datenreihen haben.

Bei einem Punktdiagramm enthält die erste Spalte die Zahlen, die die Punkte von links nach rechts anordnen.

Ein Diagramm, das Sie hier erstellen, behält außerdem eine kleine Arbeitsmappe (eine Tabellenkalkulationsdatei) in Ihrer Datei, mit denselben Wörtern und Zahlen, sodass ein anderes Programm die Daten des Diagramms öffnen kann. Die Wörter eines Diagramms dürfen höchstens 256 Zeichen lang sein, und ein Zeilenumbruch oder ein anderes Steuerzeichen wird durch ein Leerzeichen ersetzt. Eine Datenreihe ohne Namen heißt **Reihe1**, **Reihe2** und so weiter. Enthält das Dokument bereits die höchstmögliche Anzahl an Arbeitsmappen, meldet die Statusleiste, dass ein Diagramm seine Arbeitsmappe nicht behalten konnte. Das Diagramm behält dann seine Zahlen in sich selbst.

## Das Aussehen ändern

Diese Befehle finden Sie auf der Registerkarte **Diagrammformat**. Jeder lässt sich mit einem Schritt rückgängig machen, und das Diagramm behält seine Farben und den übrigen Stil.

- **Diagrammtyp ändern** wandelt das Diagramm in eine andere Art mit denselben Zahlen um. Beim Wechsel zu einer Börsenart müssen die Datenreihen in der Reihenfolge stehen, die diese Art verlangt. Ist das nicht der Fall, wird Ihnen die Reihenfolge genannt, und das Diagramm bleibt unverändert.
- **Diagrammtitel** blendet den Titel ein oder aus. **Diagrammtitel bearbeiten** ändert seinen Text.
- **Legende** ist der Schlüssel, der zeigt, welche Farbe zu welcher Datenreihe gehört. Setzen Sie ihn rechts, oben, links oder unten oder entfernen Sie ihn.
- **Achsen** blendet die Beschriftungszeile unter dem Diagramm (die **Kategorien**) und die Zahlenleiste daneben (die **Werte**) ein oder aus und legt für jede einen Titel fest. Ein Kreisdiagramm hat keine Achsen.
- **Gitternetzlinien** zeichnet blasse Linien quer durch das Diagramm, damit Sie die Zahlen leichter verfolgen. Die **Hauptlinien** liegen bei den wichtigsten Zahlen an der Seite, die **Hilfslinien** dazwischen.
- **Diagrammformatvorlagen** wählt eine von acht Gesamtformatierungen.
- **Datenbeschriftungen** schreibt jede Zahl an ihre Säule, ihren Punkt oder ihr Stück.

## Trendlinien, Fehlerindikatoren und Farben hinzufügen

Wählen Sie das Diagramm aus. Neben ihm stehen drei kleine Schaltflächen, und dieselben Befehle finden Sie auf der Registerkarte **Diagrammformat**.

- **Diagrammelemente** (die Plus-Schaltfläche) fügt einen Teil des Diagramms hinzu oder entfernt ihn: den Titel, die Beschriftungen, eine Datentabelle und mehr. Der Eintrag **Trendlinie** zieht eine Linie durch die Punkte, die zeigt, in welche Richtung sie sich entwickeln (linear, exponentiell und andere Arten). Dabei kann die Gleichung der Linie im Diagramm stehen. Der Eintrag **Fehlerindikatoren** zeichnet an jedem Punkt einen kleinen Balken für die Abweichung, um die der wahre Wert vom angezeigten abweichen kann: ein fester Betrag, ein Prozentsatz oder eine Streuung der Zahlen.
- **Layouts** wählt eines von mehreren fertigen Anordnungen von Titel, Legende und Beschriftungen.
- **Farben** ändert die Farben, in denen die Datenreihen gezeichnet werden. **Looks** (die Pinsel-Schaltfläche) wählt ein Gesamterscheinungsbild.
- **Diagrammfilter** (die Trichter-Schaltfläche) blendet eine Datenreihe aus, ohne ihre Zahlen zu löschen.
- **Diagramm formatieren** öffnet ein Fenster für das Aussehen eines Teils: das ganze Diagramm, die Zeichnungsfläche oder eine Datenreihe. **Horizontale Achse formatieren** und **Vertikale Achse formatieren** legen Bereich, Schritte und Zahlenformat einer Achse fest.
- **Aktuelle Auswahl** listet die Teile des Diagramms auf: die Diagrammfläche, die Zeichnungsfläche und jede Datenreihe. Wählen Sie einen aus, und **Auswahl formatieren** öffnet das Formatierungsfenster für diesen Teil. **Auf Formatvorlage zurücksetzen** entfernt die Einstellungen des gewählten Teils und setzt ihn auf das zurück, was die Diagrammformatvorlage ihm gibt. Bei der Diagrammfläche sind das Füllung, Linie und die Textfarbe, die ein Look gesetzt hat (die helle Schrift des dunklen Looks wird auf die Textfarbe des Designs zurückgesetzt). Bei der Zeichnungsfläche sind es Füllung und Linie. Bei einer Datenreihe sind es ihre Farbe (die ihr die Auswahl unter **Farben** oder die Formatvorlage gibt), ihre Kontur, ihre Markierungen, wie die Diagrammart sie vorsieht, und die Farben ihrer Punkte. Eine geglättete Linie bleibt erhalten, wenn die Diagrammart eine geglättete ist. Titel, Legende, Beschriftungen, Achsen, Gitternetzlinien und Daten bleiben unverändert, und ein Teil, der schon passt, wird nicht geändert. Der Befehl lässt sich mit einem Schritt rückgängig machen.
- **Diagrammdaten** und **Zeilen und Spalten tauschen** ändern, welche Zahlen die Datenreihen und welche die Kategorien sind.

Jeder dieser Befehle lässt sich mit einem Schritt rückgängig machen.

## Speichern, Drucken und PDF

- Eine **.jpub**-Datei behält das Diagramm als Diagramm, sodass Sie es später öffnen und seine Zahlen ändern können.
- Eine **.pub**-Datei kann kein Diagramm enthalten, das andere Programme als Diagramm öffnen. JeffPub speichert das Diagramm als Bild davon und teilt mit, wie viele Diagramme auf diese Weise gespeichert wurden. Behalten Sie eine **.jpub**-Kopie, wenn Sie die Zahlen später ändern möchten.
- **PDF** und Drucken zeichnen das Diagramm als Linien, Formen und echten Text, nicht als Bild. So bleibt es in jeder Größe scharf.
