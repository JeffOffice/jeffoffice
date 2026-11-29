# Diagramme

<!-- keywords: Diagramm, Diagramme, Grafik, Säulendiagramm, Balkendiagramm, Liniendiagramm, Kreisdiagramm, Ring, Fläche, Punkt, Diagramm einfügen, Diagrammdaten, Daten bearbeiten, Diagrammtitel, Legende, Datenbeschriftungen, Diagrammtyp, Diagrammformat, Achsen, Achsentitel, Gitternetzlinien, Diagrammformatvorlage, Diagrammelemente, Layouts, Farben, Looks, Diagrammdaten, Zeilen und Spalten tauschen, Diagrammart, Horizontale Achse formatieren, Fehlerindikatoren, Trendlinie, Diagrammfilter, Diagrammelemente, Blasendiagramm, Börsendiagramm, Kursdiagramm -->

Ein **Diagramm** stellt Zahlen als Bild dar, etwa als Säulen, als Linie oder als Segmente eines Kreises. Dieses Thema zeigt, wie Sie ein Diagramm in ein Dokument einfügen, wie Sie eigene Zahlen eingeben und wie Sie das Aussehen ändern.

## Diagramm einfügen

1. Setzen Sie die Einfügemarke an die Stelle, an der das Diagramm stehen soll.
2. Klicken Sie auf **Einfügen > Diagramm** und wählen Sie eine Art: Säule, gestapelte Säule, 100 % gestapelte Säule, Balken, gestapelter Balken, Linie, Linie mit Markierungen, Kreis, Ring, Fläche, gestapelte Fläche, Punkt, Netz, Netz mit Markierungen, gefülltes Netz, Hoch-Tief-Schluss, Eröffnung-Hoch-Tief-Schluss, Volumen-Hoch-Tief-Schluss, Volumen-Eröffnung-Hoch-Tief-Schluss, Blase oder Blase mit 3D-Effekt.

Ein **Kursdiagramm** zeigt Preise: Für jede Kategorie entsteht eine Linie vom höchsten bis zum niedrigsten Preis mit einem kleinen Punkt für den Schlusskurs. Gibt es zusätzlich einen Eröffnungskurs, wird zwischen Eröffnung und Schluss ein Balken gezeichnet (hell bei einem Anstieg, dunkel bei einem Rückgang). Das Diagramm entsteht aus Ihren Spalten genau in der Reihenfolge, in der sie stehen, von links nach rechts, und niemand prüft, ob die Zahlen zu ihrer Stelle passen. Ordnen Sie die Spalten daher so an: Hoch, Tief und Schluss; Eröffnung, Hoch, Tief und Schluss; Volumen, Hoch, Tief und Schluss; oder Volumen, Eröffnung, Hoch, Tief und Schluss. Stehen die Spalten in einer anderen Reihenfolge, wird das Diagramm trotzdem gezeichnet, die Markierungen bedeuten aber etwas anderes (der Punkt für den Schluss liegt dann auf der dritten Kurspalte, und der Kasten reicht von der ersten bis zur letzten Kurspalte). Bei einem Volumen werden die Volumenwerte auf der linken Achse abgelesen und die Kurse auf einer zweiten Achse rechts. Passt die Anzahl der Spalten nicht zur Art, nennt JeffOffice die benötigte Anzahl und erstellt kein Diagramm.

Ein **Blasendiagramm** zeigt für jeden Punkt drei Zahlen: wie weit er waagerecht liegt (x), wie hoch er liegt (y) und wie groß seine Blase ist (Größe). Wählen Sie in JeffCrunch die Zellen mit den x-Werten in der ersten Spalte aus und danach für jede Datenreihe eine Spalte mit y-Werten und eine Spalte mit Größen, sodass die Spalten ab der zweiten paarweise kommen. Eine übrig gebliebene letzte Spalte ergibt eine Reihe, deren Blasen alle gleich groß sind (dasselbe funktioniert, um 90 Grad gedreht, auch zeilenweise). Bei nur zwei Spalten sind alle Blasen gleich groß. Eine einzelne Spalte oder Zeile wird mit einer Meldung abgelehnt, und es entsteht kein Diagramm. In Write, Deck und Pub listet **Daten bearbeiten** zuerst die x-Zahlen auf und danach nebeneinander die y-Zahlen jeder Datenreihe und deren Größen. Die größte Blase ist etwa ein Viertel so hoch wie der Diagrammbereich, und jede andere Blase ist so gezeichnet, dass ihre Fläche, nicht ihre Breite, im Verhältnis zu ihrer Größe steht. Eine Blase der Größe 0, ohne Größe oder mit einer Größe, die keine Zahl ist, wird nicht gezeichnet, ebenso keine negative Blase, sofern Sie negative Blasen nicht anzeigen lassen. Eine angezeigte negative Blase ist weiß mit dünnem schwarzem Rand und so groß wie ihr Betrag ohne Minuszeichen. Die Achsen werden so breit gemacht, dass keine Blase abgeschnitten wird, außer Sie legen die Achsen fest; dann werden die Blasen am Rand des Diagrammbereichs abgeschnitten. Der **3D-Effekt** schattiert jede Blase wie eine Kugel; die Blasen bleiben flache Kreise. Um die Darstellung der Blasen zu ändern, klicken Sie auf die Schaltfläche **Diagrammelemente** (+) und wählen Sie **Blasen**: **Blasengrößenskala** legt fest, wie groß die größte Blase ist, von 0 bis 300 Prozent (100 ist die übliche Größe; die Blasen wachsen langsamer als die Zahl). **Negative Blasen anzeigen** zeichnet die Blasen mit negativer Größe, und **Größe ist die Fläche** oder **Größe ist die Breite** legt fest, was die Größe bedeutet. **Zeilen und Spalten tauschen** wird bei einem Blasendiagramm nicht angeboten, weil seine x-Zahlen, y-Zahlen und Größen nicht von derselben Art sind. Wenn Sie ein Diagramm in ein Blasendiagramm umwandeln, werden seine Punkte nach seinen Kategorienummern angeordnet (bzw. 1, 2, 3 bei Wörtern) und erhalten eine gemeinsame Größe; beim Zurückwandeln bleiben die Größen erhalten. Blasendiagramme werden aus einem Teil ihrer Blasen gezeichnet, wenn es mehr sind, als ein Bild zeigen kann; die größten bleiben immer erhalten.

Ein **gestapeltes** Diagramm legt die Datenreihen übereinander. Ein **100 % gestapeltes** Diagramm macht jeden Stapel gleich hoch, sodass Sie Anteile sehen. Ein **Punktdiagramm** setzt jeden Punkt dorthin, wo seine beiden Zahlen es angeben.

Das Diagramm wird mit Beispielzahlen eingefügt, im Textfluss wie ein großer Buchstabe. Die Registerkarte **Diagrammformat** öffnet sich.

## Eigene Zahlen eingeben

Markieren Sie das Diagramm und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Eine Tabelle öffnet sich.

- Die erste Spalte enthält die Wörter unter den Punkten (die **Kategorien**), etwa die Monate.
- Die erste Zeile enthält den Namen jeder **Datenreihe**, also einer Gruppe von Zahlen, etwa eines Produkts.
- Die übrigen Zellen enthalten die Zahlen.

Klicken Sie auf **Zeile hinzufügen** oder **Spalte hinzufügen**, um mehr Einträge zu erhalten, oder auf **Letzte Zeile entfernen** bzw. **Letzte Spalte entfernen**, um weniger zu haben. Klicken Sie auf **OK**. Ist eine Zelle keine Zahl, bleibt das Diagramm unverändert, und die Statusleiste zeigt an, in welcher Zeile das Problem liegt. Ein Diagramm kann bis zu 200 Kategorien und 24 Datenreihen haben.

Bei einem Punktdiagramm enthält die erste Spalte die Zahlen, die die Punkte von links nach rechts anordnen.

## Diagramme, die von einem anderen Programm gespeichert wurden

Manche Diagramme, die andere Programme gespeichert haben, halten ihre Zahlen in einer kleinen **Arbeitsmappe** (einer Tabellendatei), die in Ihrer Datei eingebettet ist. Markieren Sie ein solches Diagramm und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Die Tabelle zeigt die Zellen dieser Arbeitsmappe, die das Diagramm liest. Ändern Sie eine Zahl, einen Namen unter einem Punkt oder den Namen einer Datenreihe und klicken Sie auf **OK**. Die Änderung wird gleichzeitig in die Arbeitsmappe und in das Diagramm übernommen, als ein einziger Schritt zum Rückgängigmachen, sodass auch andere Programme die neuen Zahlen zeigen.

Sie können bei einem solchen Diagramm keine Zeile und keine Spalte hinzufügen oder entfernen. **Diagrammdaten** und **Zeilen und Spalten tauschen** sind abgeblendet, weil das Diagramm an diese Zellen gebunden ist. Dasselbe gilt, wenn das Diagramm Zellen in einer anderen Datei liest, in einem Bereich, der weder eine Spalte noch eine Zeile ist, oder in Zellen, die eine Formel, ein Datum oder Wörter enthalten, wo eine Zahl stehen müsste. Der Befehl ist dann abgeblendet, und sein QuickInfo-Text nennt den Grund.

## Aussehen ändern

Diese Befehle finden Sie auf der Registerkarte **Diagrammformat**. Jeder ist ein einzelner Schritt zum Rückgängigmachen, und das Diagramm behält seine Farben und das übrige Erscheinungsbild.

- **Diagrammtyp ändern** wandelt das Diagramm in eine andere Art mit denselben Zahlen um. Beim Wechsel zu einer Kursart müssen die Datenreihen in der Reihenfolge stehen, die diese Art verlangt; sind sie es nicht, wird Ihnen die Reihenfolge genannt, und das Diagramm bleibt unverändert.
- **Diagrammtitel** blendet den Titel ein oder aus. **Diagrammtitel bearbeiten** ändert seinen Wortlaut.
- **Legende** ist der Schlüssel, der zeigt, welche Farbe zu welcher Datenreihe gehört. Platzieren Sie sie rechts, oben, links oder unten, oder entfernen Sie sie.
- **Achsen** blendet die Zeile mit den Wörtern unter dem Diagramm (die **Kategorien**) und die Zeile mit den Zahlen daneben (die **Werte**) ein oder aus und legt für beide einen Titel fest. Ein Kreisdiagramm hat keine Achsen.
- **Gitternetzlinien** zieht blasse Linien quer durch das Diagramm, damit Ihr Auge den Zahlen leichter folgen kann. Die **Hauptlinien** liegen bei den wichtigsten Zahlen an der Seite, die **Hilfslinien** dazwischen.
- **Diagrammformatvorlagen** wählt einen von acht Gesamtstilen.
- **Datenbeschriftungen** schreibt jede Zahl an ihre Säule, ihren Punkt oder ihr Segment.
- **Textumbruch**, **Alternativtext** sowie **Höhe** und **Breite** funktionieren wie bei Bildern. Siehe [Bilder hinzufügen und ändern](pictures).

## Die Registerkarte „Diagramm“

Markieren Sie ein Diagramm, dann öffnet sich neben der Registerkarte **Diagrammformat** die Registerkarte **Diagramm**. Alles darauf ändert das Diagramm in einem Schritt, den Sie rückgängig machen können.

- **Diagrammelemente** fügt einen Teil des Diagramms hinzu, entfernt ihn oder setzt ihn an eine andere Stelle: **Achsen**, **Achsentitel**, **Diagrammtitel**, **Datenbeschriftungen** (Inhalt, Position und Trennzeichen dazwischen), **Gitternetzlinien**, **Legende**, **Fehlerindikatoren** (kurze Balken, die zeigen, wie weit eine Zahl abweichen kann), **Linien** (Tropflinien, Hoch-Tief-Linien sowie Auf- und Abwärtsbalken), **Datentabelle** (ein Raster mit den Zahlen unter dem Diagramm, mit einer Spalte für jede Kategorie; über seine Liste schalten Sie die Tabelle ein und aus und legen die Linien zwischen Zeilen, die Linien zwischen Spalten, die Umrandung und die Legendenschlüssel fest, die die Farbe jeder Datenreihe neben ihrem Namen zeigen; angeboten wird sie für Säulen-, Linien- und Flächendiagramme) und **Trendlinie** (eine Linie, die zeigt, wohin sich die Zahlen entwickeln, auf Wunsch mit ihrer Gleichung).
- **Layouts** legt mehrere Teile zugleich fest, etwa Titel, Legende, Beschriftungen und Gitternetzlinien.
- **Farben** gibt den Datenreihen einen neuen Farbsatz. **Looks** gibt dem ganzen Diagramm ein Erscheinungsbild, etwa schlicht, klar, dunkel oder weich.
- **Zeilen und Spalten tauschen** dreht die Zahlen um: Die Datenreihen werden zu den Wörtern unter den Punkten, und diese Wörter werden zu Datenreihen.
- **Diagrammdaten** listet die Datenreihen auf. Markieren Sie die zu zeichnenden, ändern Sie ihre Namen und verschieben Sie sie nach oben oder unten.
- **Daten bearbeiten** öffnet die Tabelle mit den Zahlen.
- **Diagrammart** zeigt ein Bild jeder Art. Wählen Sie eine Art für das ganze Diagramm oder eine Art für jede Datenreihe, etwa Säulen mit einer Linie darüber.
- **Diagrammelement formatieren** legt Füllung und Linie für die Seite des Diagramms, den Plot-Bereich (den Kasten, in dem die Markierungen stehen) oder eine Datenreihe fest. Bei einer Linie legen Sie außerdem fest, ob sie geglättet ist und welche Markierung an jedem Punkt steht.
- **Aktuelle Auswahl** listet die Teile des Diagramms auf: den Diagrammbereich, den Plot-Bereich und jede Datenreihe. Wählen Sie einen aus, dann öffnet **Auswahl formatieren** das Formatierungsfenster für diesen Teil. **Auf Formatvorlage zurücksetzen** entfernt, was für den gewählten Teil festgelegt wurde, und gibt ihm zurück, was die Formatvorlage des Diagramms vorsieht. Für den Diagrammbereich sind das Füllung, Linie und die Textfarbe, die ein Look gesetzt hat (die helle Schrift des dunklen Looks wird wieder zur Textfarbe des Designs). Für den Plot-Bereich sind es Füllung und Linie. Bei einer Datenreihe sind es ihre Farbe (die ihr die Auswahl unter Farben oder die Formatvorlage des Diagramms gibt), ihre Umrandung, ihre Markierungen in der Form, die die Diagrammart vorsieht, und die Farben ihrer Punkte. Eine geglättete Linie bleibt erhalten, wenn die Diagrammart eine geglättete ist. Titel, Legende, Beschriftungen, Achsen, Gitternetzlinien und Daten bleiben unverändert, und ein Teil, der bereits passt, bleibt ebenfalls unverändert. Der Vorgang ist ein Schritt für Rückgängig.
- **Horizontale Achse formatieren** und **Vertikale Achse formatieren** legen den kleinsten und größten Wert, die Schrittweite, die Reihenfolge, die Stelle, an der die andere Achse kreuzt, das Aussehen der Zahlen und die Teilstriche fest.

## Die Schaltflächen neben einem Diagramm

Drei kleine Schaltflächen stehen rechts neben einem markierten Diagramm.

- **Diagrammelemente** (das Pluszeichen) öffnet dasselbe Menü wie **Diagrammelemente** auf der Registerkarte **Diagramm**.
- **Diagrammfarben und -formatvorlagen** (der Pinsel) listet die Farbsätze und Looks auf.
- **Diagrammfilter** (der Trichter) listet die Datenreihen auf. Entfernen Sie das Häkchen bei einer Datenreihe, damit sie nicht im Bild erscheint. Die Datei behält sie trotzdem, sodass sie wieder erscheint, wenn Sie das Häkchen erneut setzen. Ein Diagramm zeigt immer mindestens eine Datenreihe.

## Diagramm in einer OpenDocument-Datei speichern

Wenn Sie das Dokument als **OpenDocument-Text** (`.odt`) speichern, wird jedes Diagramm als eigenes Objekt abgelegt und öffnet sich wieder als Diagramm, das Sie ändern können. Art, Zahlen, Titel, Legende, Beschriftungen, Farben, Achsen, Gitternetzlinien, bis zu vier Trendlinien je Datenreihe und Fehlerindikatoren bleiben erhalten. Einige Teile passen nicht in dieses Format, etwa eine Datentabelle, Tropflinien, Hoch-Tief-Linien, Auf- und Abwärtsbalken sowie Fehlerindikatoren, deren Beträge Sie eingegeben haben. JeffWrite listet beim Speichern auf, was weggelassen wurde.

## Diagramme in anderen Dokumenten

JeffWrite zeigt die Diagramme, die ein Dokument enthält, und bewahrt sie unverändert. Art, Titel, Legende und Beschriftungen eines Diagramms, das JeffWrite vollständig schreiben kann, lassen sich ändern. Hat ein Diagramm Teile, die JeffWrite nicht ändert, etwa Spezialeffekte, weist JeffWrite darauf hin und lässt das Diagramm unberührt. Liest ein Diagramm seine Zahlen aus einem zusammen mit ihm gespeicherten Tabellenblatt, können Sie alles außer den Zahlen ändern.
