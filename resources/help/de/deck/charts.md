# Diagramme
<!-- keywords: Diagramm, Diagramme, Grafik, Säulendiagramm, Balkendiagramm, Liniendiagramm, Kreisdiagramm, Ringdiagramm, Flächendiagramm, Punktdiagramm, Blasendiagramm, Diagramm einfügen, Diagrammdaten, Daten bearbeiten, Diagrammtitel, Legende, Datenbeschriftungen, Diagrammtyp, Diagrammformat, Achsen, Achsentitel, Gitternetzlinien, Diagrammformatvorlage, Diagrammelemente, Layouts, Farben, Looks, Diagrammdaten, Zeilen und Spalten tauschen, Diagrammart, Achse formatieren, Fehlerindikatoren, Trendlinie, Diagrammfilter, Diagrammteile, Diagrammlayout, Säulen, Balken, Linie, Kreis, Ring, Fläche, Punkt, Blase, Netz, Börsendiagramm, Kurs, Kurse, Schwankung</span>

Ein **Diagramm** macht aus Zahlen ein Bild, etwa Säulen, eine Linie oder Stücke eines Kreises. Dieses Thema zeigt, wie Sie ein Diagramm auf eine Folie setzen, wie Sie Ihre Zahlen eingeben und wie Sie das Aussehen ändern.

## Ein Diagramm auf eine Folie setzen

1. Gehen Sie zu der Folie, auf die das Diagramm soll.
2. Klicken Sie auf **Einfügen > Diagramm** und wählen Sie eine Art: Säule, gestapelte Säule, 100-%-gestapelte Säule, Balken, gestapelter Balken, Linie, Linie mit Markierungen, Kreis, Ring, Fläche, gestapelte Fläche, Punkt (XY), Netz, Netz mit Markierungen, gefülltes Netz, Hoch-Tief-Schluss, Eröffnung-Hoch-Tief-Schluss, Volumen-Hoch-Tief-Schluss, Volumen-Eröffnung-Hoch-Tief-Schluss, Blase oder Blase mit 3D-Effekt.

Ein **Börsendiagramm** zeigt Kurse: Für jede Kategorie gibt es eine Linie vom höchsten bis zum niedrigsten Kurs, mit einem kleinen Punkt für den Schlusskurs. Gibt es einen Eröffnungskurs, zeigt ein Balken die Spanne zwischen Eröffnung und Schluss (hell bei einem Anstieg, dunkel bei einem Rückgang). Das Diagramm entsteht aus Ihren Spalten genau in der Reihenfolge, in der sie stehen, von links nach rechts. Das Programm prüft nicht, ob die Zahlen zu ihrer Position passen. Ordnen Sie die Spalten deshalb so an: Hoch, Tief und Schluss; Eröffnung, Hoch, Tief und Schluss; Volumen, Hoch, Tief und Schluss; oder Volumen, Eröffnung, Hoch, Tief und Schluss. Stehen die Spalten in einer anderen Reihenfolge, wird das Diagramm trotzdem gezeichnet, die Markierungen bedeuten dann aber etwas anderes (der Punkt für den Schluss liegt auf der dritten Kursspalte, und der Kasten reicht von der ersten bis zur letzten Kursspalte). Bei Volumen werden die Volumenspalten an der linken Achse abgelesen, die Kurse an einer zweiten Achse rechts. Passt die Anzahl der Spalten nicht zur Art, nennt JeffOffice die benötigte Anzahl und erstellt kein Diagramm.

Ein **Blasendiagramm** zeigt für jeden Punkt drei Zahlen: wie weit er waagerecht liegt (x), wie hoch er liegt (y) und wie groß seine Blase ist (Größe). Wählen Sie in JeffCrunch die Zellen mit den x-Werten in der ersten Spalte aus und danach für jede Datenreihe eine Spalte mit y-Werten und eine Spalte mit Größen. Die Spalten nach der ersten kommen also paarweise. Bleibt eine letzte Spalte übrig, ist sie eine Datenreihe, deren Blasen alle gleich groß sind (dasselbe funktioniert, um 90 Grad gedreht, auch zeilenweise). Mit nur zwei Spalten sind alle Blasen gleich groß. Eine einzelne Spalte oder Zeile wird mit einer Meldung abgelehnt, und es entsteht kein Diagramm. In Write, Deck und Pub listet **Daten bearbeiten** zuerst die x-Zahlen auf und danach nebeneinander die y-Zahlen und die Größen jeder Datenreihe.

Die größte Blase ist etwa ein Viertel so hoch wie die Zeichnungsfläche des Diagramms. Jede andere Blase wird so gezeichnet, dass ihre Fläche, nicht ihre Breite, im Verhältnis zu ihrer Größe steht. Eine Blase der Größe 0, ohne Größe oder mit einer Größe, die keine Zahl ist, wird nicht gezeichnet. Eine negative Blase wird ebenfalls nicht gezeichnet, es sei denn, Sie blenden negative Blasen ein. Eine angezeigte negative Blase ist weiß mit einem dünnen schwarzen Rand und so groß wie ihre Größe ohne Minuszeichen. Die Achsen werden so breit angelegt, dass keine Blase abgeschnitten wird, außer Sie legen die Achsen selbst fest. Dann werden die Blasen am Rand der Zeichnungsfläche abgeschnitten. Der **3D-Effekt** schattiert jede Blase wie eine Kugel. Die Blasen bleiben aber flache Kreise. Um die Darstellung der Blasen zu ändern, klicken Sie auf die Schaltfläche **Diagrammelemente** (+) und wählen Sie **Blasen**. Mit **Blasengrößenskala** legen Sie fest, wie groß die größte Blase ist, von 0 bis 300 Prozent (100 ist die übliche Größe; die Blasen wachsen langsamer als die Zahl). **Negative Blasen anzeigen** zeichnet die Blasen mit negativer Größe, und **Größe ist die Fläche** oder **Größe ist die Breite** legt fest, was die Größe bedeutet. **Zeilen und Spalten tauschen** wird bei einem Blasendiagramm nicht angeboten, weil seine x-Zahlen, y-Zahlen und Größen nicht dieselbe Art von Zahlen sind. Wenn Sie ein Diagramm in ein Blasendiagramm umwandeln, werden seine Punkte nach ihren Kategoriezahlen eingeordnet (oder nach 1, 2, 3 bei Wörtern), und sie erhalten eine gemeinsame Größe. Beim Zurückwandeln bleiben die Größen erhalten. Blasendiagramme werden mit einem Teil ihrer Blasen gezeichnet, wenn es mehr sind, als ein Bild zeigen kann. Die größten bleiben immer erhalten.

Ein **gestapeltes** Diagramm legt die Datenreihen übereinander. Ein **100-%-gestapeltes** Diagramm macht jeden Stapel gleich hoch, sodass Sie Anteile sehen. Ein **Punktdiagramm** setzt jeden Punkt dorthin, wo seine beiden Zahlen es angeben.

Das Diagramm erscheint mit Beispielzahlen in der Mitte der Folie, und die Registerkarte **Diagrammformat** öffnet sich. Ein Diagramm ist ein Objekt wie ein Bild oder eine Form: Ziehen Sie es, um es zu verschieben, oder ziehen Sie an einem Griff, um seine Größe zu ändern. Das Diagramm wird dann neu gezeichnet, damit es passt, und seine Schrift bleibt richtig geformt. Mit **Drehen** in der Gruppe **Zeichnen** auf der Registerkarte **Start** drehen Sie es.

## Eigene Zahlen eingeben

Wählen Sie das Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Eine Tabelle öffnet sich.

- Die erste Spalte enthält die Wörter unter den Punkten (die **Kategorien**), etwa die Monate.
- Die erste Zeile enthält den Namen jeder **Datenreihe**. Eine Datenreihe ist ein Satz Zahlen, etwa für ein Produkt.
- Die übrigen Zellen enthalten die Zahlen.

Klicken Sie auf **Zeile hinzufügen** oder **Spalte hinzufügen**, um mehr zu erhalten, oder auf **Letzte Zeile entfernen** oder **Letzte Spalte entfernen**, um weniger zu haben. Klicken Sie auf **OK**. Ist eine Zelle keine Zahl, bleibt das Diagramm unverändert, und die Statusleiste zeigt Ihnen die Zeile an. Ein Diagramm kann bis zu 200 Kategorien und 24 Datenreihen haben.

Bei einem Punktdiagramm enthält die erste Spalte die Zahlen, die die Punkte von links nach rechts einordnen.

## Diagramme aus anderen Programmen

Manche Diagramme, die andere Programme gespeichert haben, halten ihre Zahlen in einer kleinen **Arbeitsmappe** (einer Tabellenkalkulationsdatei), die in Ihrer Datei gespeichert ist. Wählen Sie ein solches Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Die Tabelle zeigt die Zellen dieser Arbeitsmappe, die das Diagramm liest. Ändern Sie eine Zahl, einen Namen unter einem Punkt oder den Namen einer Datenreihe und klicken Sie auf **OK**. Die Änderung geht gleichzeitig in die Arbeitsmappe und in das Diagramm, als ein Schritt, den Sie rückgängig machen können. So zeigen auch andere Programme die neuen Zahlen.

Bei einem solchen Diagramm können Sie keine Zeile und keine Spalte hinzufügen oder entfernen. **Diagrammdaten** und **Zeilen und Spalten tauschen** sind abgeblendet, weil das Diagramm an diese Zellen gebunden ist. Das gilt ebenso, wenn das Diagramm Zellen in einer anderen Datei liest, in einem Bereich, der nicht aus einer Spalte oder einer Zeile besteht, oder in Zellen, die eine Formel, ein Datum oder Wörter enthalten, wo eine Zahl stehen sollte. Der Befehl ist dann abgeblendet, und sein QuickInfo sagt, warum.

## Das Aussehen ändern

Diese Befehle finden Sie auf der Registerkarte **Diagrammformat**. Jeder ist ein einzelner Schritt, den Sie rückgängig machen können. Das Diagramm behält seine Farben und den übrigen Look.

- **Diagrammtyp ändern** wandelt das Diagramm in eine andere Art mit denselben Zahlen um. Beim Wechsel zu einer Börsenart müssen die Datenreihen in der von dieser Art verlangten Reihenfolge stehen. Ist das nicht der Fall, nennt das Programm die Reihenfolge und lässt das Diagramm unverändert.
- **Diagrammtitel** blendet den Titel ein oder aus. **Diagrammtitel bearbeiten** ändert seinen Text.
- **Legende** ist der Schlüssel, der sagt, welche Farbe zu welcher Datenreihe gehört. Setzen Sie ihn rechts, oben, links oder unten, oder entfernen Sie ihn.
- **Achsen** blendet die Wortzeile unter dem Diagramm (die **Kategorien**) und die Zahlenzeile daneben (die **Werte**) ein oder aus und legt für jede einen Titel fest. Ein Kreisdiagramm hat keine Achsen.
- **Gitternetzlinien** zeichnet blasse Linien quer durch das Diagramm, die Ihrem Auge beim Verfolgen der Zahlen helfen. Die **Haupt**linien liegen bei den Hauptzahlen an der Seite, die **Hilfs**linien dazwischen.
- **Diagrammformatvorlagen** wählt eine von acht Gesamtformatvorlagen.
- **Datenbeschriftungen** schreibt jede Zahl an ihre Säule, ihren Punkt oder ihr Stück.

## Die Registerkarte „Diagramm“

Wählen Sie ein Diagramm aus, öffnet sich neben der Registerkarte **Diagrammformat** die Registerkarte **Diagramm**. Alles darauf ändert das Diagramm in einem Schritt, den Sie rückgängig machen können.

- **Diagrammelemente** fügt einen Teil des Diagramms hinzu, entfernt ihn oder setzt ihn an eine Stelle: **Achsen**, **Achsentitel**, **Diagrammtitel**, **Datenbeschriftungen** (was sie enthalten, wo sie stehen und welches Zeichen dazwischen steht), **Gitternetzlinien**, **Legende**, **Fehlerindikatoren** (kurze Balken, die zeigen, wie weit eine Zahl abweichen kann), **Linien** (Tropflinien, Hoch-Tief-Linien und Auf- und Abbalken), **Datentabelle** (ein Raster der Zahlen unter dem Diagramm mit einer Spalte für jede Kategorie; über ihre Liste schalten Sie die Tabelle ein und aus und legen die Linien zwischen den Zeilen, die Linien zwischen den Spalten, den Rahmen und die Legendenschlüssel fest. Die Legendenschlüssel zeigen die Farbe jeder Datenreihe neben ihrem Namen. Die Datentabelle wird für Säulen-, Linien- und Flächendiagramme angeboten) und **Trendlinie** (eine Linie, die zeigt, wohin die Zahlen tendieren, auf Wunsch mit ihrer Gleichung).
- **Layouts** setzt mehrere Teile gleichzeitig, etwa Titel, Legende, Beschriftungen und Gitternetzlinien.
- **Farben** gibt den Datenreihen einen neuen Satz Farben. **Looks** gibt dem ganzen Diagramm ein Aussehen, etwa schlicht, klar, dunkel oder weich.
- **Zeilen und Spalten tauschen** dreht die Zahlen um: Die Datenreihen werden zu den Wörtern unter den Punkten, und diese Wörter werden zu Datenreihen.
- **Diagrammdaten** listet die Datenreihen auf. Markieren Sie die, die gezeichnet werden sollen, ändern Sie ihre Namen und verschieben Sie sie nach oben oder unten.
- **Daten bearbeiten** öffnet die Tabelle der Zahlen.
- **Diagrammart** zeigt ein Bild jeder Art. Wählen Sie eine Art für das ganze Diagramm oder eine Art für jede Datenreihe, etwa Säulen mit einer Linie darüber.
- **Diagrammteil formatieren** legt Füllung und Linie der Diagrammfläche, des Diagrammbereichs (des Kastens, in dem die Markierungen stehen) oder einer Datenreihe fest. Bei einer Linie legen Sie außerdem fest, ob sie geglättet ist und welche Markierung an jedem Punkt steht.
- **Aktuelle Auswahl** listet die Teile des Diagramms auf: die Diagrammfläche, den Diagrammbereich und jede Datenreihe. Wählen Sie einen aus, öffnet **Auswahl formatieren** das Formatierungsfenster für diesen Teil. **Auf Formatvorlage zurücksetzen** entfernt, was am gewählten Teil eingestellt wurde, und gibt ihm zurück, was die Diagrammformatvorlage ihm gibt. Für die Diagrammfläche sind das Füllung, Linie und die Textfarbe, die ein Look gesetzt hat (die helle Schrift des dunklen Looks wird wieder zur Textfarbe des Designs). Für den Diagrammbereich sind das Füllung und Linie. Für eine Datenreihe sind es ihre Farbe (die ihr die Auswahl bei Farben oder die Formatvorlage gibt), ihr Rand, ihre Markierungen in der Form, die die Diagrammart vorsieht, und die Farben ihrer Punkte. Eine geglättete Linie bleibt erhalten, wenn die Diagrammart eine geglättete ist. Titel, Legende, Beschriftungen, Achsen, Gitternetzlinien und Daten bleiben unverändert, und ein Teil, der schon zur Formatvorlage passt, bleibt ebenfalls unverändert. Der Vorgang ist ein Schritt für **Rückgängig**.
- **Horizontale Achse formatieren** und **Vertikale Achse formatieren** legen den kleinsten und größten Wert, die Größe jedes Schritts, die Reihenfolge, die Stelle, an der die andere Achse sie schneidet, das Aussehen der Zahlen und die Teilstriche fest.

## Die Schaltflächen neben einem Diagramm

Drei kleine Schaltflächen stehen rechts neben einem ausgewählten Diagramm.

- **Diagrammelemente** (das Pluszeichen) öffnet dasselbe Menü wie **Diagrammelemente** auf der Registerkarte **Diagramm**.
- **Diagrammfarben und -formatvorlagen** (der Pinsel) listet die Farbsätze und Looks auf.
- **Diagrammfilter** (der Trichter) listet die Datenreihen auf. Entfernen Sie den Haken bei einer Datenreihe, um sie aus dem Bild zu nehmen. Die Datei behält sie, sodass sie wieder erscheint, wenn Sie den Haken erneut setzen. Ein Diagramm zeigt immer mindestens eine Datenreihe.

## Diagramme in anderen Präsentationen

Ein Diagramm in einer **.pptx**-Datei öffnet sich als veränderbares Diagramm, wenn es seine Zahlen im Diagramm selbst enthält. Liest es seine Zahlen aus einer mit ihm gespeicherten Tabelle, können Sie alles außer den Zahlen ändern. Ein Diagramm mit Teilen, die JeffDeck nicht ändert, etwa Spezialeffekte, bleibt unverändert erhalten.

## Speichern, Drucken und PDF

- Eine **.pptx**-Datei speichert das Diagramm als Diagramm, sodass es hier und in anderen Programmen als Diagramm geöffnet wird.
- Eine **.odp**-Datei hat keinen Platz für ein Diagramm, das hier als Diagramm geöffnet wird. JeffDeck speichert das Diagramm als Bild, und die Meldung nach dem Speichern weist darauf hin.
- **PDF** und Drucken zeichnen das Diagramm als Linien, Formen und echten Text, nicht als Bild. So bleibt es in jeder Größe scharf.
