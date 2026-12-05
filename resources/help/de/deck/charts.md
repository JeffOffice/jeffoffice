# Diagramme

<!-- keywords: Diagramm, Diagramme, Grafik, Säulendiagramm, Balkendiagramm, Liniendiagramm, Kreisdiagramm, Ringdiagramm, Fläche, Punktdiagramm, Diagramm einfügen, Diagramm aus Datei, Diagramm übernehmen, Diagrammdaten, Daten bearbeiten, Diagrammtitel, Legende, Datenbeschriftungen, Diagrammtyp, Diagrammformat, Achsen, Achsentitel, Gitternetzlinien, Diagrammformatvorlage, Diagrammelemente, Layouts, Farben, Looks, Zeilen und Spalten tauschen, Diagrammart, Achse formatieren, Fehlerindikatoren, Trendlinie, Diagrammfilter, Diagrammteile -->

Ein **Diagramm** macht aus Zahlen ein Bild, etwa Säulen, eine Linie oder Stücke eines Kreises. Dieses Thema zeigt, wie Sie ein Diagramm auf eine Folie setzen, wie Sie seine Zahlen eingeben und wie Sie sein Aussehen ändern.

## Diagramm auf eine Folie setzen

1. Gehen Sie zu der Folie, auf der das Diagramm stehen soll.
2. Klicken Sie auf **Einfügen > Diagramm** und wählen Sie eine Art: Säule, gestapelte Säule, 100-%-gestapelte Säule, Balken, gestapelter Balken, Linie, Linie mit Markierungen, Kreis, Ring, Fläche, gestapelte Fläche, Punkt, Netz, Netz mit Markierungen, gefülltes Netz, Hoch-Tief-Schluss, Eröffnung-Hoch-Tief-Schluss, Volumen-Hoch-Tief-Schluss, Volumen-Eröffnung-Hoch-Tief-Schluss, Blase oder Blase mit 3D-Effekt.

Ein **Kursdiagramm** zeigt Preise: Für jede Kategorie gibt es eine Linie vom höchsten bis zum niedrigsten Preis, mit einem kleinen Punkt für den Schlusskurs, oder, wenn es einen Eröffnungskurs gibt, einen Balken zwischen Eröffnung und Schluss (hell bei einem Anstieg, dunkel bei einem Rückgang). Das Diagramm entsteht aus Ihren Spalten genau in der Reihenfolge, in der sie stehen, von links nach rechts, und niemand prüft, ob die Zahlen zu ihrem Platz passen. Ordnen Sie sie deshalb so an: Hoch, Tief und Schluss; Eröffnung, Hoch, Tief und Schluss; Volumen, Hoch, Tief und Schluss; oder Volumen, Eröffnung, Hoch, Tief und Schluss. Stehen die Spalten in einer anderen Reihenfolge, wird das Diagramm trotzdem gezeichnet, die Markierungen bedeuten aber etwas anderes (der Punkt für den Schluss liegt dann auf der dritten Kursspalte, und der Kasten reicht von der ersten bis zur letzten Kursspalte). Bei einem Volumen werden die Volumenwerte als Säulen an der linken Achse abgelesen, die Kurse an einer zweiten Achse rechts. Passt die Anzahl der Spalten nicht zur Art, nennt JeffOffice die benötigte Anzahl und erstellt kein Diagramm.

Ein **Blasendiagramm** zeigt für jeden Punkt drei Zahlen: wie weit er waagerecht liegt (x), wie hoch er liegt (y) und wie groß seine Blase ist (Größe). Wählen Sie in JeffCrunch die Zellen mit den x-Werten in der ersten Spalte aus und dann für jede Datenreihe eine Spalte mit y-Werten und eine Spalte mit Größen, sodass die Spalten ab der zweiten paarweise kommen. Eine übrig gebliebene letzte Spalte ist eine Datenreihe, deren Blasen alle gleich groß sind (dasselbe funktioniert, um 90 Grad gedreht, auch in Zeilen). Mit nur zwei Spalten sind alle Blasen gleich groß. Eine einzelne Spalte oder Zeile wird mit einer Meldung abgelehnt, und es entsteht kein Diagramm. In Write, Deck und Pub listet **Daten bearbeiten** zuerst die x-Zahlen auf und danach nebeneinander die y-Zahlen jeder Datenreihe und ihre Größen. Die größte Blase ist etwa ein Viertel der Höhe des Diagrammbereichs, jede andere wird so gezeichnet, dass ihre Fläche, nicht ihre Breite, im Verhältnis zur Größe steht. Eine Blase der Größe 0, ohne Größe oder mit einer Größe, die keine Zahl ist, wird nicht gezeichnet, eine negative ebenfalls, sofern Sie nicht negative Blasen anzeigen. Eine angezeigte negative Blase ist weiß mit dünnem schwarzem Rand und so groß wie ihre Größe ohne das Minuszeichen. Die Achsen werden so breit angelegt, dass keine Blase abgeschnitten wird, sofern Sie sie nicht festlegen; dann werden die Blasen am Rand des Bereichs abgeschnitten. Der **3D-Effekt** schattiert jede Blase wie eine Kugel, die Blasen bleiben aber flache Kreise. Um zu ändern, wie die Blasen gezeichnet werden, klicken Sie auf die Schaltfläche **Diagrammelemente** (+) und wählen Sie **Blasen**: **Blasengrößenskala** legt fest, wie groß die größte Blase ist, von 0 bis 300 Prozent (100 ist die übliche Größe; die Blasen wachsen langsamer als die Zahl). **Negative Blasen anzeigen** zeichnet die Blasen mit negativer Größe, und **Größe ist die Fläche** oder **Größe ist die Breite** legt fest, was die Größe bedeutet. **Zeilen und Spalten tauschen** wird für ein Blasendiagramm nicht angeboten, weil seine x-Zahlen, y-Zahlen und Größen nicht dieselbe Art von Zahlen sind. Wenn Sie ein Diagramm in ein Blasendiagramm umwandeln, werden seine Punkte nach ihren Kategorienummern angeordnet (bei Wörtern nach 1, 2, 3) und bekommen eine gemeinsame Größe; beim Zurückwandeln bleiben die Größen erhalten. Blasendiagramme werden nur aus einem Teil ihrer Blasen gezeichnet, wenn es mehr sind, als ein Bild zeigen kann; die größten bleiben immer erhalten.

Ein **gestapeltes** Diagramm stapelt die Datenreihen übereinander. Ein **100-%-gestapeltes** Diagramm macht jeden Stapel gleich hoch, sodass Sie Anteile sehen. Ein **Punktdiagramm** setzt jeden Punkt dorthin, wo seine beiden Zahlen es angeben.

Das Diagramm erscheint mit Beispielzahlen in der Mitte der Folie, und die Registerkarte **Diagrammformat** öffnet sich. Ein Diagramm ist ein Objekt wie ein Bild oder eine Form: Ziehen Sie es, um es zu verschieben, ziehen Sie an einem Anfasser, um die Größe zu ändern (das Diagramm wird dann neu gezeichnet, damit seine Schrift passt), und drehen Sie es mit **Drehen** in der Gruppe **Zeichnung** auf der Registerkarte **Start**.

## Diagramm aus einer Datei übernehmen

Klicken Sie auf **Einfügen > Diagramm > Aus Datei** und wählen Sie eine Präsentation (.pptx), ein Dokument (.docx) oder eine Arbeitsmappe (.xlsx). Enthält die Datei ein Diagramm, wird es eingefügt. Enthält sie mehrere, zeigt eine Liste, wo jedes steht (die Folie, das Blatt oder den Absatz, auf den es folgt). Wählen Sie eines aus und klicken Sie auf **OK**. Es werden höchstens die ersten 200 Diagramme aufgelistet, und die Liste sagt, wenn es mehr gibt.

- Das Diagramm wird in der Mitte der Folie eingefügt, als ein einziger Schritt zum Rückgängigmachen.
- Ein Diagramm aus einer Präsentation oder einem Dokument kommt mit seiner Arbeitsmappe. Wenn das Raster diese Zahlen aufnehmen kann, ändert **Daten bearbeiten** die Zellen, wie bei jedem Diagramm mit Arbeitsmappe.
- Ein Diagramm aus einer Arbeitsmappe kommt mit den Zahlen, die es zeigt, nicht mit den Zellen der Arbeitsmappe; die Statusleiste sagt das. Wenn das Raster diese Zahlen aufnehmen kann, ändert **Daten bearbeiten** sie hier, niemals die Arbeitsmappe.
- Das Diagramm ist eine Kopie. Es wird keine Verknüpfung zur Datei behalten, und eine spätere Änderung der Datei erreicht es nicht. Eine Arbeitsmappe, die das Diagramm über einen Dateinamen oder eine Webadresse angibt, wird nie geöffnet: Das Diagramm behält die Zahlen, die es zeigt, und die Statusleiste sagt, dass es seine Arbeitsmappe nicht behalten konnte.
- Manche Diagramme werden nur lesend eingefügt: Das Diagramm wird so gezeigt, wie es ist, seine Zahlen können hier nicht geändert werden, und die Statusleiste nennt den Grund (etwa weil es Teile enthält, die unverändert bleiben, oder weil es Zellen liest, denen das Raster nicht folgen kann). Die Befehle für seine Zahlen sind abgeblendet, und ihre Tipps sagen dasselbe.
- Ein Diagramm einer Art, die noch nicht gezeichnet werden kann, wird aufgelistet; wenn Sie es wählen, wird aber nichts eingefügt, und eine Meldung sagt das.

## Eigene Zahlen eingeben

Wählen Sie das Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Eine Tabelle öffnet sich.

- Die erste Spalte enthält die Wörter unter den Punkten (die **Kategorien**), etwa die Monate.
- Die erste Zeile enthält den Namen jeder **Datenreihe**, also eines Zahlensatzes, etwa eines Produkts.
- Die übrigen Zellen enthalten die Zahlen.

Klicken Sie auf **Zeile hinzufügen** oder **Spalte hinzufügen**, um mehr zu bekommen, oder auf **Letzte Zeile entfernen** oder **Letzte Spalte entfernen**, um weniger zu haben. Klicken Sie auf **OK**. Ist eine Zelle keine Zahl, wird das Diagramm nicht geändert, und die Statusleiste nennt die Zeile. Ein Diagramm kann bis zu 200 Kategorien und 24 Datenreihen haben.

Bei einem Punktdiagramm enthält die erste Spalte die Zahlen, die die Punkte von links nach rechts einordnen.

## Diagramme mit Arbeitsmappe: Formeln erlaubt

Ein Diagramm mit einer Arbeitsmappe im Hintergrund (eines, das hier erstellt wurde, oder eines, das mit seiner Arbeitsmappe kam) öffnet diese Arbeitsmappe als Blatt, wenn Sie auf der Registerkarte **Diagramm** oder **Diagrammformat** auf **Daten bearbeiten** klicken. Tippen Sie in eine beliebige Zelle, nutzen Sie die Bearbeitungsleiste über den Zellen und die Registerkarten, falls die Arbeitsmappe mehr als ein Blatt hat. Eine Zahl, die das Diagramm liest, darf eine Formel sein, etwa `=SUMME(B2:B5)`, oder ein Bezug auf eine Zelle eines anderen Blatts derselben Arbeitsmappe. Klicken Sie auf **Fertig**, dann zeigt das Diagramm, was die Zellen jetzt enthalten. Die Arbeitsmappe mit ihren Formeln und die Zahlen des Diagramms werden gemeinsam als ein Schritt zum Rückgängigmachen gespeichert. **Abbrechen** oder **Esc** ändert nichts.

Das Blatt öffnet nie eine andere Datei und ruft nie etwas aus dem Web ab. Eine sehr große Arbeitsmappe wird nicht als Blatt geöffnet. Fügen Sie eine Zeile oder Spalte über oder innerhalb der Zellen ein, die das Diagramm liest, folgt das Diagramm ihnen. Fügen Sie ein Blatt hinzu, entfernen, benennen oder verschieben Sie es oder entfernen Sie Zellen, die das Diagramm liest, zeigt das Blatt das an, und **Fertig** wartet, bis Sie es rückgängig machen.

Die Zellen, die das Diagramm liest, sind farbig markiert, und eine Linie über den Zellen nennt sie. Um einem hier erstellten Diagramm eine Datenreihe hinzuzufügen, füllen Sie die Spalte direkt rechts neben der letzten Reihe mit ihrem Namen oben und einer Zahl darunter. Um einen Punkt hinzuzufügen, füllen Sie die Zeile direkt unter der letzten. Wählen Sie **Fertig**, dann übernimmt das Diagramm sie. Um die letzte Datenreihe oder den letzten Punkt zu entfernen, leeren Sie ihre Spalte oder Zeile. Eine Lücke, also eine leere Spalte oder Zeile dazwischen, wird nicht übernommen; eine leere Zelle oder ein Fehler wie #DIV/0! ist im Diagramm eine Lücke.

**Datenauswahl** und **Zeilen und Spalten tauschen** bleiben für ein hier erstelltes Diagramm verfügbar, solange seine Zellen so nebeneinanderstehen. Sie erstellen die Arbeitsmappe dann aus den Zahlen des Diagramms neu, sodass eine Formel zu ihrem Ergebnis wird (Rückgängig stellt sie wieder her). Verschieben Sie die Zellen auseinander, etwa indem Sie zwischen zwei Datenreihen eine Spalte einfügen, sagt **Fertig** das zuerst und lässt Sie zurückgehen. Eine Datenreihe, die Sie mit dem Diagrammfilter ausgeblendet haben, bleibt beim Bearbeiten der Daten ausgeblendet, und das Blatt zeigt alle ihre Zellen.

## Diagramme, die andere Programme gespeichert haben

Manche Diagramme, die andere Programme gespeichert haben, bewahren ihre Zahlen in einer kleinen **Arbeitsmappe** (einer Tabellendatei), die in Ihrer Datei gespeichert ist. Wählen Sie ein solches Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Die Tabelle zeigt die Zellen dieser Arbeitsmappe, die das Diagramm liest. Ändern Sie eine Zahl, einen Namen unter einem Punkt oder den Namen einer Datenreihe und klicken Sie auf **OK**. Die Änderung geht gleichzeitig in die Arbeitsmappe und ins Diagramm, als ein Schritt zum Rückgängigmachen, sodass andere Programme die neuen Zahlen ebenfalls zeigen.

Sie können bei einem solchen Diagramm keine Zeile oder Spalte hinzufügen oder entfernen, und **Diagrammdaten** und **Zeilen und Spalten tauschen** sind abgeblendet, weil das Diagramm an diese Zellen gebunden ist. Das gilt ebenso, wenn das Diagramm Zellen in einer anderen Datei liest, in einem Block, der weder eine Spalte noch eine Zeile ist, oder in Zellen, die eine Formel, ein Datum oder Wörter enthalten, wo eine Zahl stehen sollte. Der Befehl ist abgeblendet, und sein Tipp sagt den Grund.

## Aussehen ändern

Diese Befehle stehen auf der Registerkarte **Diagrammformat**. Jeder ist ein einzelner Schritt zum Rückgängigmachen, und das Diagramm behält seine Farben und den übrigen Look.

- **Diagrammtyp ändern** verwandelt das Diagramm in eine andere Art mit denselben Zahlen. Beim Wechsel zu einer Kursart müssen die Datenreihen in der Reihenfolge stehen, die diese Art verlangt; ist das nicht so, nennt das Programm die Reihenfolge und lässt das Diagramm unverändert.
- **Diagrammtitel** blendet den Titel ein oder aus. **Diagrammtitel bearbeiten** ändert seinen Wortlaut.
- **Legende** ist der Schlüssel, der sagt, welche Farbe zu welcher Datenreihe gehört. Setzen Sie sie rechts, oben, links oder unten oder entfernen Sie sie.
- **Achsen** blendet die Wortzeile unter dem Diagramm (die **Kategorien**) und die Zahlenzeile daneben (die **Werte**) ein oder aus und legt für jede einen Titel fest. Ein Kreisdiagramm hat keine Achsen.
- **Gitternetzlinien** zieht blasse Linien quer durch das Diagramm, damit das Auge den Zahlen folgen kann. Die **Haupt**linien liegen bei den wichtigen Zahlen an der Seite, die **Hilfs**linien dazwischen.
- **Diagrammformatvorlagen** wählt eine von acht Gesamtformatvorlagen.
- **Datenbeschriftungen** schreibt jede Zahl an ihre Säule, ihren Punkt oder ihr Stück.

## Die Registerkarte Diagramm

Wählen Sie ein Diagramm aus, dann öffnet sich die Registerkarte **Diagramm** neben der Registerkarte **Diagrammformat**. Alles darauf ändert das Diagramm in einem Schritt, den Sie rückgängig machen können.

- **Diagrammelemente** fügt einen Teil des Diagramms hinzu, entfernt ihn oder setzt ihn: **Achsen**, **Achsentitel**, **Diagrammtitel**, **Datenbeschriftungen** (was sie enthalten, wohin sie gehören und das Trennzeichen dazwischen), **Gitternetzlinien**, **Legende**, **Fehlerindikatoren** (kurze Balken, die zeigen, wie weit eine Zahl abweichen kann), **Linien** (Tropflinien, Hoch-Tief-Linien und Aufwärts-/Abwärtsbalken), **Datentabelle** (ein Raster der Zahlen unter dem Diagramm mit einer Spalte für jede Kategorie; die Liste schaltet die Tabelle ein und aus und legt die Linien zwischen Zeilen, die Linien zwischen Spalten, den Rahmen und die Legendenschlüssel fest, die die Farbe jeder Datenreihe neben ihrem Namen zeigen; sie wird für Säulen-, Linien- und Flächendiagramme angeboten) und **Trendlinie** (eine Linie, die zeigt, wohin die Zahlen streben, auf Wunsch mit ihrer Gleichung).
- **Layouts** legt mehrere Teile auf einmal fest, etwa Titel, Legende, Beschriftungen und Gitternetzlinien.
- **Farben** gibt den Datenreihen einen neuen Farbsatz. **Looks** gibt dem ganzen Diagramm einen Look, etwa schlicht, klar, dunkel oder weich.
- **Zeilen und Spalten tauschen** dreht die Zahlen um: Die Datenreihen werden zu den Wörtern unter den Punkten, und diese Wörter werden zu Datenreihen.
- **Diagrammdaten** listet die Datenreihen auf. Markieren Sie die zu zeichnenden, ändern Sie ihre Namen und verschieben Sie sie nach oben oder unten.
- **Daten bearbeiten** öffnet die Tabelle der Zahlen.
- **Diagrammart** zeigt ein Bild jeder Art. Wählen Sie eine Art für das ganze Diagramm oder eine Art für jede Datenreihe, etwa Säulen mit einer Linie darüber.
- **Diagrammelement formatieren** legt Füllung und Linie der Diagrammfläche, des Diagrammbereichs (des Kastens, in dem die Markierungen stehen) oder einer Datenreihe fest. Bei einer Linie legt es außerdem fest, ob sie geglättet wird und welche Markierung an jedem Punkt steht.
- **Aktuelle Auswahl** listet die Teile des Diagramms auf: die Diagrammfläche, den Diagrammbereich und jede Datenreihe. Wählen Sie einen aus, dann öffnet **Auswahl formatieren** das Formatierungsfenster für diesen Teil. **Auf Formatvorlage zurücksetzen** entfernt, was am gewählten Teil festgelegt wurde, und gibt ihm zurück, was die Formatvorlage des Diagramms ihm gibt. Bei der Diagrammfläche sind das ihre Füllung, ihre Linie und die Textfarbe, die ein Look gesetzt hat (die helle Schrift des dunklen Looks geht auf die Textfarbe des Designs zurück). Beim Diagrammbereich sind es seine Füllung und seine Linie. Bei einer Datenreihe sind es ihre Farbe (die, die die Auswahl bei Farben oder die Formatvorlage des Diagramms ihr gibt), ihre Kontur, ihre Markierungen, wie die Diagrammart sie vorsieht, und die Farben ihrer Punkte; eine geglättete Linie bleibt erhalten, wenn die Diagrammart eine geglättete ist. Titel, Legende, Beschriftungen, Achsen, Gitternetzlinien und die Daten bleiben unverändert, und ein Teil, der schon passt, bleibt ebenfalls unberührt. Es ist ein Schritt zum Rückgängigmachen.
- **Horizontale Achse formatieren** und **Vertikale Achse formatieren** legen die kleinsten und größten Zahlen fest, die Größe jedes Schritts, die Reihenfolge, wo die andere Achse sie schneidet, das Aussehen der Zahlen und die Teilstriche.

## Die Schaltflächen neben einem Diagramm

Drei kleine Schaltflächen stehen rechts neben einem ausgewählten Diagramm.

- **Diagrammelemente** (das Pluszeichen) öffnet dasselbe Menü wie **Diagrammelemente** auf der Registerkarte **Diagramm**.
- **Diagrammfarben und -formatvorlagen** (der Pinsel) listet die Farbsätze und Looks auf.
- **Diagrammfilter** (der Trichter) listet die Datenreihen auf. Entfernen Sie den Haken bei einer Datenreihe, um sie aus dem Bild zu nehmen. Die Datei behält sie trotzdem, sodass sie zurückkommt, wenn Sie den Haken wieder setzen. Ein Diagramm behält immer mindestens eine Datenreihe im Bild.

## Diagramme in anderen Präsentationen

Ein Diagramm in einer **.pptx**-Datei öffnet sich als Diagramm, das Sie ändern können, wenn es seine Zahlen innerhalb des Diagramms enthält. Liest ein Diagramm seine Zahlen aus einem Tabellenblatt, das mit ihm gespeichert wurde, können Sie alles außer den Zahlen ändern. Ein Diagramm mit Teilen, die JeffDeck nicht ändert, etwa Sondereffekten, bleibt unverändert erhalten.

## Speichern, Drucken und PDF

- Eine **.pptx**-Datei behält das Diagramm als Diagramm, sodass es hier und in anderen Programmen als Diagramm geöffnet wird.
- Eine **.odp**-Datei hat keinen Platz für ein Diagramm, das hier als Diagramm geöffnet wird. JeffDeck speichert das Diagramm als Bild, und die Meldung nach dem Speichern sagt das.
- **PDF** und Drucken zeichnen das Diagramm als Linien, Formen und echten Text, nicht als Bild, sodass es bei jeder Größe scharf bleibt.
