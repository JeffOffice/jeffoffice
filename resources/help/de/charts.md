# Diagramme

<!-- keywords: Diagramm, Diagramme, Grafik, Säulendiagramm, Balkendiagramm, Liniendiagramm, Kreisdiagramm, Ringdiagramm, Fläche, Punkt, XY-Diagramm, Diagramm einfügen, Diagrammdaten, Daten bearbeiten, Diagrammtitel, Legende, Datenbeschriftungen, Diagrammart, Diagrammformat, Achsen, Achsentitel, Gitternetzlinien, Diagrammformatvorlage, Trendlinie, Fehlerindikatoren, Diagrammfarben, Schnelllayout, Diagrammelement formatieren, Diagrammteil formatieren -->

Ein **Diagramm** stellt Zahlen als Bild dar, etwa als Säulen, als Linie oder als Stücke eines Kreises. Dieses Thema zeigt, wie Sie ein Diagramm auf eine Seite setzen, wie Sie Ihre Zahlen eingeben und wie Sie das Aussehen ändern.

## Ein Diagramm auf eine Seite setzen

1. Gehen Sie zu der Seite, auf die das Diagramm soll.
2. Klicken Sie auf **Einfügen > Diagramm**, und wählen Sie eine Art: Säule, gestapelte Säule, 100 % gestapelte Säule, Balken, gestapelter Balken, Linie, Linie mit Datenpunkten, Kreisdiagramm, Ringdiagramm, Fläche, gestapelte Fläche, Punkt, Netz, Netz mit Datenpunkten, gefülltes Netz, Hoch-Tief-Schluss, Eröffnung-Hoch-Tief-Schluss, Volumen-Hoch-Tief-Schluss, Volumen-Eröffnung-Hoch-Tief-Schluss, Blase oder Blase mit 3D-Effekt.

Ein **Kursdiagramm** zeigt Preise: Für jede Kategorie gibt es eine Linie vom höchsten bis zum niedrigsten Preis, mit einem kleinen Punkt für den Schlusskurs. Wenn ein Eröffnungskurs vorhanden ist, zeigt ein Balken zwischen Eröffnungs- und Schlusskurs an, ob der Kurs gestiegen (helle Farbe) oder gefallen ist (dunkle Farbe). Das Diagramm entsteht aus Ihren Spalten genau in der Reihenfolge, in der sie stehen, von links nach rechts. Es wird nicht geprüft, ob die Zahlen zu ihrem Platz passen. Ordnen Sie die Spalten deshalb so an: Hoch, Tief und Schluss; Eröffnung, Hoch, Tief und Schluss; Volumen, Hoch, Tief und Schluss; oder Volumen, Eröffnung, Hoch, Tief und Schluss. Stehen die Spalten in einer anderen Reihenfolge, wird das Diagramm trotzdem gezeichnet, aber die Markierungen bedeuten etwas anderes. Der Punkt für den Schlusskurs liegt dann auf der dritten Kursspalte, und der Kasten reicht von der ersten bis zur letzten Kursspalte. Bei einem Volumen werden die Volumenspalten an der linken Achse abgelesen, die Kurse an einer zweiten Achse rechts. Passt die Anzahl der Spalten nicht zur Art, nennt JeffOffice, wie viele Spalten nötig sind, und erstellt kein Diagramm.

Ein **Blasendiagramm** zeigt für jeden Punkt drei Zahlen: wie weit er waagerecht liegt (x), wie hoch er liegt (y) und wie groß seine Blase ist (Größe). Wählen Sie in JeffCrunch die Zellen mit den x-Werten in der ersten Spalte aus und dann für jede Datenreihe eine Spalte mit y-Werten und eine Spalte mit Größen, sodass die Spalten nach der ersten paarweise kommen. Eine übrig gebliebene letzte Spalte ist eine Datenreihe, deren Blasen alle gleich groß sind. Dasselbe gilt, um 90 Grad gedreht, für Zeilen. Bei nur zwei Spalten sind alle Blasen gleich groß. Eine einzelne Spalte oder Zeile wird mit einer Meldung abgelehnt, und es entsteht kein Diagramm. In Write, Deck und Pub listet **Daten bearbeiten** zuerst die x-Zahlen auf und danach nebeneinander die y-Zahlen jeder Datenreihe und ihre Größen. Die größte Blase ist etwa ein Viertel so hoch wie der Zeichnungsbereich des Diagramms. Jede andere Blase wird so gezeichnet, dass ihre Fläche, nicht ihre Breite, im Verhältnis zu ihrer Größe steht. Eine Blase mit der Größe 0, ohne Größe oder mit einer Größe, die keine Zahl ist, wird nicht gezeichnet. Eine negative Blase wird ebenfalls nicht gezeichnet, es sei denn, Sie zeigen negative Blasen an. Eine angezeigte negative Blase ist weiß mit einer dünnen schwarzen Kontur und so groß wie ihre Größe ohne Minuszeichen. Die Achsen werden so breit gemacht, dass keine Blase abgeschnitten wird, außer Sie legen die Achsen selbst fest. Dann werden die Blasen am Rand des Zeichnungsbereichs abgeschnitten. Der **3D-Effekt** schattiert jede Blase wie eine Kugel. Die Blasen bleiben aber flache Kreise. Um die Darstellung der Blasen zu ändern, klicken Sie auf die Schaltfläche **Diagrammelemente** (+) und wählen Sie **Blasen**: **Blasengrößenskala** legt fest, wie groß die größte Blase ist, von 0 bis 300 Prozent. 100 ist die übliche Größe, und die Blasen wachsen langsamer als die Zahl. **Negative Blasen anzeigen** zeichnet die Blasen mit negativer Größe, und **Größe ist die Fläche** oder **Größe ist die Breite** legt fest, was die Größe bedeutet. **Zeilen und Spalten tauschen** wird für ein Blasendiagramm nicht angeboten, weil seine x-Zahlen, y-Zahlen und Größen nicht dieselbe Art von Zahlen sind. Wenn Sie ein Diagramm in ein Blasendiagramm umwandeln, werden seine Punkte nach ihren Kategorienummern eingeordnet (oder nach 1, 2, 3 bei Wörtern), und sie erhalten eine einheitliche Größe. Wenn Sie zurückwandeln, bleiben die Größen erhalten. Enthält ein Blasendiagramm mehr Blasen, als ein Bild zeigen kann, wird es nur teilweise gezeichnet. Die größten Blasen bleiben immer erhalten.

Ein **gestapeltes** Diagramm legt die Datenreihen übereinander. Ein **100 % gestapeltes** Diagramm macht jeden Stapel gleich hoch, sodass Sie Anteile sehen. Ein **Punkt**-Diagramm (XY) setzt jeden Punkt dorthin, wo seine beiden Zahlen es angeben.

Das Diagramm erscheint mit Beispielzahlen in der Mitte der Seite, und die Registerkarte **Diagrammformat** wird geöffnet. Ein Diagramm ist ein Objekt wie ein Bild oder eine Form: Ziehen Sie daran, um es zu verschieben. Ziehen Sie an einem Anfasser, um die Größe zu ändern. Das Diagramm wird dann neu gezeichnet, damit es passt und seine Schrift richtig bleibt. Drehen Sie es mit **Drehen** in der Gruppe **Anordnen**.

## Ihre eigenen Zahlen eingeben

Wählen Sie das Diagramm aus, und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Eine Tabelle wird geöffnet.

- Die erste Spalte enthält die Wörter unter den Datenpunkten (die **Kategorien**), etwa die Monate.
- Die erste Zeile enthält den Namen jeder **Datenreihe**, also einer Gruppe von Zahlen, etwa eines Produkts.
- Die übrigen Zellen enthalten die Zahlen.

Klicken Sie auf **Zeile hinzufügen** oder **Spalte hinzufügen**, um mehr zu haben, oder auf **Letzte Zeile entfernen** oder **Letzte Spalte entfernen**, um weniger zu haben. Klicken Sie auf **OK**. Ist eine Zelle keine Zahl, wird das Diagramm nicht geändert, und die Statusleiste nennt Ihnen die Zeile. Ein Diagramm kann bis zu 200 Kategorien und 24 Datenreihen haben.

Bei einem Punkt-Diagramm enthält die erste Spalte die Zahlen, die die Punkte von links nach rechts einordnen.

## Das Aussehen ändern

Diese Befehle finden Sie auf der Registerkarte **Diagrammformat**. Jeder Befehl ist ein einzelner Schritt, den Sie rückgängig machen können. Das Diagramm behält seine Farben und das übrige Aussehen.

- **Diagrammart ändern** wandelt das Diagramm in eine andere Art mit denselben Zahlen um. Für eine Kursart müssen die Datenreihen in der von dieser Art verlangten Reihenfolge stehen. Sind sie es nicht, nennt Ihnen das Programm die Reihenfolge und lässt das Diagramm unverändert.
- **Diagrammtitel** blendet den Titel ein oder aus. **Diagrammtitel bearbeiten** ändert seinen Text.
- **Legende** ist der Schlüssel, der zeigt, welche Farbe zu welcher Datenreihe gehört. Setzen Sie ihn rechts, oben, links oder unten, oder entfernen Sie ihn.
- **Achsen** blendet die Zeile mit Wörtern unter dem Diagramm (die **Kategorien**) und die Zeile mit Zahlen daneben (die **Werte**) ein oder aus und legt für jede einen Titel fest. Ein Kreisdiagramm hat keine Achsen.
- **Gitternetzlinien** zeichnet blasse Linien quer durch das Diagramm, die Ihr Auge bei den Zahlen unterstützen. Die **Haupt**linien stehen bei den wichtigsten Werten an der Seite, die **Hilfs**linien dazwischen.
- **Diagrammformatvorlagen** wählt eine von acht Gesamtformatierungen.
- **Datenbeschriftungen** schreibt jede Zahl an ihre Säule, ihren Punkt oder ihr Stück.

## Trendlinien, Fehlerindikatoren und Farben hinzufügen

Wählen Sie das Diagramm aus. Neben ihm stehen drei kleine Schaltflächen, und dieselben Befehle finden Sie auf der Registerkarte **Diagrammformat**.

- **Diagrammelemente** (die Plus-Schaltfläche) fügt einen Teil des Diagramms hinzu oder entfernt ihn: den Titel, die Beschriftungen, eine Tabelle mit den Zahlen und mehr. Der Eintrag **Trendlinie** zeichnet eine Linie durch die Punkte, die zeigt, wohin sie tendieren (linear, exponentiell und andere Arten). Sie kann die Gleichung der Linie im Diagramm anzeigen. Der Eintrag **Fehlerindikatoren** zeichnet bei jedem Punkt einen kleinen Balken, der angibt, wie weit der wahre Wert vom angezeigten abweichen kann: um einen festen Betrag, um einen Prozentsatz oder entsprechend der Streuung der Zahlen.
- **Layouts** wählt eine von mehreren fertigen Anordnungen von Titel, Legende und Beschriftungen.
- **Farben** ändert die Farben, in denen die Datenreihen gezeichnet werden. **Looks** (die Pinsel-Schaltfläche) wählt ein Gesamtaussehen.
- **Diagrammfilter** (die Trichter-Schaltfläche) blendet eine Datenreihe aus, ohne ihre Zahlen zu löschen.
- **Diagramm formatieren** öffnet ein Fenster für das Aussehen eines Teils: des ganzen Diagramms, des Zeichnungsbereichs oder einer Datenreihe. **Horizontale Achse formatieren** und **Vertikale Achse formatieren** legen Bereich, Schritte und Zahlenformat einer Achse fest.
- **Aktuelle Auswahl** listet die Teile des Diagramms auf: den Diagrammbereich, den Zeichnungsbereich und jede Datenreihe. Wählen Sie einen aus, und **Auswahl formatieren** öffnet das Formatierungsfenster für diesen Teil. **Auf Formatvorlage zurücksetzen** entfernt, was am gewählten Teil eingestellt wurde, und setzt ihn auf das zurück, was die Formatvorlage des Diagramms ihm gibt. Beim Diagrammbereich sind das Füllung, Linie und die Textfarbe, die ein Look festgelegt hat (die helle Schrift des dunklen Looks wird wieder zur Textfarbe des Designs). Beim Zeichnungsbereich sind es Füllung und Linie. Bei einer Datenreihe sind es ihre Farbe (die ihr die Auswahl Farben oder die Formatvorlage des Diagramms gibt), ihre Kontur, ihre Markierungen in der Form, die diese Diagrammart vorsieht, und die Farben ihrer Punkte. Eine glatte Linie bleibt erhalten, wenn die Diagrammart eine glatte ist. Titel, Legende, Beschriftungen, Achsen, Gitternetzlinien und Daten bleiben unverändert, und ein Teil, der schon der Formatvorlage entspricht, wird nicht verändert. Es ist ein Schritt zum Rückgängigmachen.
- **Diagrammdaten** und **Zeilen und Spalten tauschen** ändern, welche Zahlen die Datenreihen und welche die Kategorien sind.

Jeder dieser Befehle kann rückgängig gemacht werden.

## Speichern, Drucken und PDF

- Eine **.jpub**-Datei speichert das Diagramm als Diagramm, sodass Sie es später öffnen und seine Zahlen ändern können.
- Eine **.pub**-Datei kann kein Diagramm speichern, das andere Programme als Diagramm öffnen. JeffPub speichert das Diagramm dann als Bild davon und nennt Ihnen, wie viele Diagramme auf diese Weise gespeichert wurden. Behalten Sie eine **.jpub**-Kopie, wenn Sie die Zahlen später ändern möchten.
- **PDF** und Drucken zeichnen das Diagramm als Linien, Formen und echten Text, nicht als Bild. Dadurch bleibt es bei jeder Größe scharf.
