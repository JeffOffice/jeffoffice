# Diagramme

<!-- keywords: Diagramm, Diagramme, Grafik, Säulendiagramm, Balkendiagramm, Liniendiagramm, Kreisdiagramm, Ringdiagramm, Flächendiagramm, Streudiagramm, Diagramm einfügen, Diagramm aus Datei, Diagramm übernehmen, Diagrammdaten, Daten bearbeiten, Diagrammtitel, Legende, Datenbeschriftungen, Diagrammtyp, Diagrammformat, Achsen, Achsentitel, Gitternetzlinien, Diagrammformatvorlage, Diagrammteile, Layouts, Farben, Looks, Diagrammdaten, Zeilen und Spalten tauschen, Diagrammart, Achse formatieren, Fehlerindikatoren, Trendlinie, Diagrammfilter, Diagrammelemente -->

Ein **Diagramm** stellt Zahlen als Bild dar, etwa als Säulen, als Linie oder als Stücke eines Kreises. Dieses Thema zeigt, wie Sie ein Diagramm auf eine Folie setzen, wie Sie seine Zahlen eingeben und wie Sie sein Aussehen ändern.

## Ein Diagramm auf eine Folie setzen

1. Wechseln Sie zu der Folie, auf die das Diagramm soll.
2. Klicken Sie auf **Einfügen > Diagramm** und wählen Sie eine Art: Säule, gestapelte Säule, 100%-gestapelte Säule, Balken, gestapelter Balken, Linie, Linie mit Markierungen, Kreis, Ring, Fläche, gestapelte Fläche, Punkt, Netz, Netz mit Markierungen, gefülltes Netz, Hoch-Tief-Schluss, Eröffnung-Hoch-Tief-Schluss, Volumen-Hoch-Tief-Schluss, Volumen-Eröffnung-Hoch-Tief-Schluss, Blase oder Blase mit 3D-Effekt.

Ein **Kursdiagramm** zeigt Preise: Für jede Kategorie gibt es eine Linie vom höchsten bis zum niedrigsten Preis, mit einem kleinen Punkt für den Schlusskurs, oder, wenn ein Eröffnungskurs vorhanden ist, einen Balken zwischen Eröffnung und Schluss (hell bei einem Anstieg, dunkel bei einem Rückgang). Das Diagramm wird genau aus Ihren Spalten gebildet, von links nach rechts, und niemand prüft, ob die Zahlen zu ihrer Position passen. Ordnen Sie sie deshalb so an: Hoch, Tief und Schluss; Eröffnung, Hoch, Tief und Schluss; Volumen, Hoch, Tief und Schluss; oder Volumen, Eröffnung, Hoch, Tief und Schluss. Stehen die Spalten in einer anderen Reihenfolge, wird das Diagramm trotzdem gezeichnet, aber die Markierungen bedeuten etwas anderes (der Punkt für den Schlusskurs steht dann auf der dritten Kurs-Spalte, und der Kasten reicht von der ersten bis zur letzten Kurs-Spalte). Bei einem Volumen werden die Volumen als Spalten an der linken Achse abgelesen und die Kurse an einer zweiten Achse rechts. Passt die Anzahl der Spalten nicht zur Art, nennt JeffDeck die benötigte Anzahl und erstellt kein Diagramm.

Ein **Blasendiagramm** zeigt drei Zahlen für jeden Punkt: wie weit er waagerecht liegt (x), wie hoch er liegt (y) und wie groß seine Blase ist (Größe). Wählen Sie in JeffCrunch die Zellen mit den x-Werten in der ersten Spalte aus und dann für jede Datenreihe eine Spalte mit y-Werten und eine Spalte mit Größen, sodass die Spalten nach der ersten paarweise kommen. Eine übrig gebliebene letzte Spalte ist eine Datenreihe, deren Blasen alle gleich groß sind (dasselbe gilt, um 90 Grad gedreht, bei Zeilen). Mit nur zwei Spalten sind alle Blasen gleich groß. Eine einzelne Spalte oder Zeile wird mit einer Meldung abgelehnt, und es entsteht kein Diagramm. In Write, Deck und Pub listet **Daten bearbeiten** zuerst die x-Zahlen auf und daneben, jeweils nebeneinander, die y-Zahlen jeder Datenreihe und ihre Größen. Die größte Blase ist etwa ein Viertel so hoch wie der Diagrammbereich, und jede andere Blase wird so gezeichnet, dass ihre Fläche, nicht ihre Breite, im Verhältnis zu ihrer Größe steht. Eine Blase der Größe 0, ohne Größe oder mit einer Größe, die keine Zahl ist, wird nicht gezeichnet, ebenso eine negative Blase, außer Sie zeigen negative Blasen an. Eine angezeigte negative Blase ist weiß mit einem dünnen schwarzen Rand und so groß wie ihre Größe ohne Minuszeichen. Die Achsen werden so breit gemacht, dass keine Blase abgeschnitten wird, sofern Sie sie nicht festlegen; dann werden die Blasen am Rand des Diagrammbereichs abgeschnitten. Der **3D-Effekt** schattiert jede Blase wie eine Kugel; die Blasen bleiben flache Kreise. Um die Darstellung der Blasen zu ändern, klicken Sie auf die Schaltfläche **Diagrammelemente** (+) und wählen Sie **Blasen**: **Blasengrößenskala** legt fest, wie groß die größte Blase ist, von 0 bis 300 Prozent (100 ist die übliche Größe, und die Blasen wachsen langsamer als die Zahl). **Negative Blasen anzeigen** zeichnet die Blasen mit negativer Größe, und **Größe ist die Fläche** oder **Größe ist die Breite** legt fest, was die Größe bedeutet. **Zeilen und Spalten tauschen** wird bei einem Blasendiagramm nicht angeboten, weil seine x-Zahlen, y-Zahlen und Größen nicht dieselbe Art von Zahlen sind. Wenn Sie ein Diagramm in ein Blasendiagramm umwandeln, werden seine Punkte nach ihren Kategoriezahlen angeordnet (oder nach 1, 2, 3 bei Wörtern), und sie bekommen eine gemeinsame Größe; wandeln Sie es zurück, bleiben die Größen erhalten. Blasendiagramme werden aus einem Teil ihrer Blasen gezeichnet, wenn es mehr gibt, als ein Bild zeigen kann; die größten bleiben immer erhalten.

Ein **gestapeltes** Diagramm legt die Datenreihen übereinander. Ein **100%-gestapeltes** Diagramm macht jeden Stapel gleich hoch, sodass Sie Anteile sehen. Ein **Streudiagramm** setzt jeden Punkt dorthin, wo seine beiden Zahlen es angeben.

Das Diagramm erscheint mit Beispielzahlen in der Mitte der Folie, und die Registerkarte **Diagrammformat** wird geöffnet. Ein Diagramm ist ein Objekt wie ein Bild oder eine Form: Ziehen Sie daran, um es zu verschieben, und ziehen Sie an einem Anfasser, um seine Größe zu ändern (das Diagramm wird dann neu an die Größe angepasst, damit seine Schrift richtig aussieht). Drehen Sie es mit **Drehen** in der Gruppe **Zeichnen** auf der Registerkarte **Start**.

## Ein Diagramm aus einer Datei übernehmen

Klicken Sie auf **Einfügen > Diagramm > Aus Datei** und wählen Sie eine Präsentation (.pptx), ein Dokument (.docx) oder eine Arbeitsmappe (.xlsx). Enthält die Datei ein einziges Diagramm, wird es eingefügt. Enthält sie mehrere, zeigt eine Liste, wo jedes steht (die Folie, das Blatt oder den Absatz, auf den es folgt). Wählen Sie eines aus und klicken Sie auf **OK**. Es werden höchstens die ersten 200 Diagramme aufgelistet; die Liste zeigt an, wenn es mehr gibt.

- Das Diagramm wird in der Mitte der Folie eingefügt, als ein Schritt, den Sie rückgängig machen können.
- Ein Diagramm aus einer Präsentation oder einem Dokument kommt mit seiner Arbeitsmappe. Wenn das Raster seine Zahlen aufnehmen kann, ändert **Daten bearbeiten** die Zellen, wie bei jedem Diagramm mit einer Arbeitsmappe.
- Ein Diagramm aus einer Arbeitsmappe kommt mit den Zahlen, die es anzeigt, nicht mit den Zellen der Arbeitsmappe; die Statusleiste weist darauf hin. Kann das Raster diese Zahlen aufnehmen, ändert **Daten bearbeiten** sie hier, niemals die Arbeitsmappe.
- Das Diagramm ist eine Kopie. Es wird keine Verknüpfung zur Datei behalten, und spätere Änderungen an der Datei erreichen es nicht. Eine Arbeitsmappe, auf die das Diagramm über einen Dateinamen oder eine Webadresse verweist, wird nie geöffnet: Das Diagramm behält die Zahlen, die es anzeigt, und die Statusleiste sagt, dass seine Arbeitsmappe nicht übernommen werden konnte.
- Manche Diagramme kommen schreibgeschützt herein: Das Diagramm wird so angezeigt, wie es ist, seine Zahlen lassen sich hier nicht ändern, und die Statusleiste nennt den Grund (zum Beispiel, weil das Diagramm Teile enthält, die unverändert bleiben, oder weil es Zellen liest, denen das Raster nicht folgen kann). Die Befehle für seine Zahlen sind abgeblendet, und ihre QuickInfos sagen dasselbe.
- Ein Diagramm einer Art, die noch nicht gezeichnet werden kann, wird aufgelistet; wenn Sie es auswählen, wird nichts eingefügt, und eine Meldung weist darauf hin.

## Eigene Zahlen eingeben

Wählen Sie das Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Eine Tabelle öffnet sich.

- Die erste Spalte enthält die Wörter unter den Punkten (die **Kategorien**), etwa die Monate.
- Die erste Zeile enthält den Namen jeder **Datenreihe**, also einer Gruppe von Zahlen, etwa eines Produkts.
- Die übrigen Zellen enthalten die Zahlen.

Klicken Sie auf **Zeile hinzufügen** oder **Spalte hinzufügen**, um mehr einzufügen, oder auf **Letzte Zeile entfernen** bzw. **Letzte Spalte entfernen**, um weniger zu haben. Klicken Sie auf **OK**. Ist eine Zelle keine Zahl, bleibt das Diagramm unverändert, und die Statusleiste nennt die betreffende Zeile. Ein Diagramm kann bis zu 200 Kategorien und 24 Datenreihen haben.

Bei einem Streudiagramm enthält die erste Spalte die Zahlen, die die Punkte von links nach rechts setzen.

## Diagramme, die von einem anderen Programm gespeichert wurden

Manche Diagramme, die andere Programme gespeichert haben, bewahren ihre Zahlen in einer kleinen **Arbeitsmappe** (einer Tabellenkalkulationsdatei), die in Ihrer Datei steckt. Wählen Sie ein solches Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Die Tabelle zeigt die Zellen dieser Arbeitsmappe, die das Diagramm liest. Ändern Sie eine Zahl, einen Namen unter einem Punkt oder den Namen einer Datenreihe und klicken Sie auf **OK**. Die Änderung wird gemeinsam in die Arbeitsmappe und in das Diagramm übernommen, als ein Schritt, den Sie rückgängig machen können, sodass andere Programme die neuen Zahlen ebenfalls anzeigen.

Bei einem solchen Diagramm können Sie keine Zeile und keine Spalte hinzufügen oder entfernen, und **Diagrammdaten** sowie **Zeilen und Spalten tauschen** sind abgeblendet, weil das Diagramm an diese Zellen gebunden ist. Dasselbe gilt, wenn das Diagramm Zellen in einer anderen Datei liest, in einem Bereich, der nicht eine Spalte oder eine Zeile ist, oder in Zellen, die eine Formel, ein Datum oder Wörter enthalten, wo eine Zahl stehen sollte. Der Befehl ist abgeblendet, und seine QuickInfo sagt, warum.

## Das Aussehen ändern

Diese Befehle finden Sie auf der Registerkarte **Diagrammformat**. Jeder ist ein einzelner Schritt, den Sie rückgängig machen können, und das Diagramm behält seine Farben und das übrige Aussehen.

- **Diagrammtyp ändern** wandelt das Diagramm in eine andere Art mit denselben Zahlen um. Beim Wechsel zu einer Kursdiagrammart müssen die Datenreihen in der Reihenfolge stehen, die diese Art verlangt. Ist das nicht der Fall, nennt die Meldung die Reihenfolge, und das Diagramm bleibt unverändert.
- **Diagrammtitel** blendet den Titel ein oder aus. **Diagrammtitel bearbeiten** ändert seine Wörter.
- **Legende** ist der Schlüssel, der sagt, welche Farbe zu welcher Datenreihe gehört. Setzen Sie sie rechts, oben, links oder unten oder entfernen Sie sie.
- **Achsen** blendet die Zeile mit den Wörtern unter dem Diagramm (die **Kategorien**) und die Zeile mit den Zahlen daneben (die **Werte**) ein oder aus und legt für jede einen Titel fest. Ein Kreisdiagramm hat keine Achsen.
- **Gitternetzlinien** zieht blasse Linien quer durch das Diagramm, damit das Auge den Zahlen leichter folgen kann. Die **Haupt**linien stehen bei den großen Zahlen an der Seite, die **Hilfs**linien dazwischen.
- **Diagrammformatvorlagen** wählt eine von acht Gesamtformatvorlagen.
- **Datenbeschriftungen** schreibt jede Zahl auf ihre Säule, ihren Punkt oder ihr Stück.

## Die Registerkarte „Diagramm“

Wählen Sie ein Diagramm aus, öffnet sich neben der Registerkarte **Diagrammformat** die Registerkarte **Diagramm**. Alles darauf ändert das Diagramm in einem Schritt, den Sie rückgängig machen können.

- **Diagrammteile** fügt einen Teil des Diagramms hinzu, entfernt ihn oder setzt ihn: **Achsen**, **Achsentitel**, **Diagrammtitel**, **Datenbeschriftungen** (was sie enthalten, wo sie stehen und welches Zeichen dazwischen steht), **Gitternetzlinien**, **Legende**, **Fehlerindikatoren** (kurze Balken, die zeigen, wie weit eine Zahl abweichen kann), **Linien** (Tropflinien, Hoch-Tief-Linien und Auf- und Abwärtsbalken), **Datentabelle** (ein Raster mit den Zahlen unter dem Diagramm, mit einer Spalte für jede Kategorie; die Liste schaltet die Tabelle ein und aus und legt die Linien zwischen den Zeilen, die Linien zwischen den Spalten, den Rahmen und die Legendenschlüssel fest, die die Farbe jeder Datenreihe neben ihrem Namen zeigen; sie wird für Säulen-, Linien- und Flächendiagramme angeboten) und **Trendlinie** (eine Linie, die zeigt, wohin die Zahlen streben, auf Wunsch mit ihrer Gleichung).
- **Layouts** setzt mehrere Teile auf einmal, etwa Titel, Legende, Beschriftungen und Gitternetzlinien.
- **Farben** gibt den Datenreihen einen neuen Farbsatz. **Looks** gibt dem ganzen Diagramm ein Aussehen, etwa schlicht, klar, dunkel oder weich.
- **Zeilen und Spalten tauschen** dreht die Zahlen um: Die Datenreihen werden zu den Wörtern unter den Punkten, und diese Wörter werden zu Datenreihen.
- **Diagrammdaten** listet die Datenreihen auf. Markieren Sie die, die gezeichnet werden sollen, ändern Sie ihre Namen und verschieben Sie sie nach oben oder unten.
- **Daten bearbeiten** öffnet die Tabelle mit den Zahlen.
- **Diagrammtyp** zeigt ein Bild jeder Art. Wählen Sie eine Art für das ganze Diagramm oder eine Art für jede Datenreihe, etwa Säulen mit einer Linie darüber.
- **Diagrammelement formatieren** legt Füllung und Linie der Diagrammfläche, des Diagrammbereichs (des Kastens, in dem die Markierungen stehen) oder einer Datenreihe fest. Bei einer Linie legen Sie außerdem fest, ob sie geglättet ist und welche Markierung an jedem Punkt steht.
- **Aktuelle Auswahl** listet die Teile des Diagramms auf: die Diagrammfläche, den Diagrammbereich und jede Datenreihe. Wählen Sie einen aus, und **Auswahl formatieren** öffnet das Formatierungsfenster für diesen Teil. **Auf Formatvorlage zurücksetzen** entfernt, was am gewählten Teil festgelegt wurde, und gibt ihm zurück, was die Formatvorlage des Diagramms ihm gibt. Bei der Diagrammfläche sind das Füllung, Linie und die Textfarbe, die ein Look festgelegt hat (die helle Schrift des dunklen Looks wird wieder zur Textfarbe des Designs). Beim Diagrammbereich sind es Füllung und Linie. Bei einer Datenreihe sind es ihre Farbe (die ihr die Auswahl bei Farben oder die Formatvorlage gibt), ihre Kontur, ihre Markierungen in der Form, die diese Diagrammart vorsieht, und die Farben ihrer Punkte; eine geglättete Linie bleibt erhalten, wenn die Diagrammart eine geglättete ist. Titel, Legende, Beschriftungen, Achsen, Gitternetzlinien und Daten bleiben unberührt, und ein Teil, der bereits passt, wird nicht verändert. Es ist ein Schritt des Befehls Rückgängig.
- **Horizontale Achse formatieren** und **Vertikale Achse formatieren** legen die kleinsten und größten Zahlen fest, die Größe jedes Schritts, die Reihenfolge, die Stelle, an der die andere Achse kreuzt, das Aussehen der Zahlen und die Teilstriche.

## Die Schaltflächen neben einem Diagramm

Drei kleine Schaltflächen stehen rechts neben einem ausgewählten Diagramm.

- **Diagrammelemente** (das Pluszeichen) öffnet dasselbe Menü wie **Diagrammteile** auf der Registerkarte **Diagramm**.
- **Diagrammfarben und -formatvorlagen** (der Pinsel) listet die Farbsätze und Looks auf.
- **Diagrammfilter** (der Trichter) listet die Datenreihen auf. Entfernen Sie den Haken bei einer Datenreihe, damit sie nicht im Bild erscheint. Die Datei behält sie trotzdem, sodass sie wieder erscheint, wenn Sie den Haken erneut setzen. Ein Diagramm zeigt immer mindestens eine Datenreihe an.

## Diagramme in anderen Präsentationen

Ein Diagramm in einer **.pptx**-Datei öffnet sich als Diagramm, das Sie ändern können, wenn es seine Zahlen im Diagramm selbst enthält. Liest ein Diagramm seine Zahlen aus einem zusammen mit ihm gespeicherten Tabellenblatt, können Sie alles außer den Zahlen ändern. Ein Diagramm mit Teilen, die JeffDeck nicht ändert, etwa Spezialeffekten, bleibt unverändert erhalten.

## Speichern, Drucken und PDF

- Eine **.pptx**-Datei behält das Diagramm als Diagramm, sodass es hier und in anderen Programmen wieder als Diagramm geöffnet wird.
- Eine **.odp**-Datei bietet keinen Platz für ein Diagramm, das hier als Diagramm geöffnet wird. JeffDeck speichert das Diagramm als Bild, und die Meldung nach dem Speichern sagt es.
- **PDF** und Drucken zeichnen das Diagramm als Linien, Formen und echten Text, nicht als Bild, sodass es bei jeder Größe scharf bleibt.
