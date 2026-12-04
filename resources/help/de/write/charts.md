# Diagramme

<!-- keywords: Diagramm, Diagramme, Grafik, Säulendiagramm, Balkendiagramm, Liniendiagramm, Kreisdiagramm, Ring, Fläche, Punkt, Streudiagramm, Diagramm einfügen, Diagrammdaten, Daten bearbeiten, Diagrammtitel, Legende, Datenbeschriftungen, Diagrammtyp, Diagrammformat, Achsen, Achsentitel, Gitternetzlinien, Diagrammformatvorlage, Diagrammelemente, Layouts, Farben, Erscheinungsbild, Diagrammdaten, Zeilen und Spalten tauschen, Diagrammart, Achse formatieren, Fehlerindikatoren, Trendlinie, Diagrammfilter, Diagrammelemente -->

Ein **Diagramm** macht aus Zahlen ein Bild, etwa Säulen, eine Linie oder Stücke eines Kreises. Dieses Thema zeigt, wie Sie ein Diagramm in ein Dokument einfügen, seine Zahlen eingeben und sein Aussehen ändern.

## Diagramm einfügen

1. Setzen Sie die Einfügemarke an die Stelle, an der das Diagramm stehen soll.
2. Klicken Sie auf **Einfügen > Diagramm** und wählen Sie eine Art: Säule, gestapelte Säule, 100-%-gestapelte Säule, Balken, gestapelter Balken, Linie, Linie mit Markierungen, Kreis, Ring, Fläche, gestapelte Fläche, Punkt, Netz, Netz mit Markierungen, gefülltes Netz, Hoch-Tief-Schluss, Eröffnung-Hoch-Tief-Schluss, Volumen-Hoch-Tief-Schluss, Volumen-Eröffnung-Hoch-Tief-Schluss, Blase oder Blase mit 3D-Effekt.

Ein **Kursdiagramm** zeigt Preise: Für jede Kategorie eine Linie vom höchsten bis zum niedrigsten Preis, mit einem kleinen Punkt für den Schlusskurs, oder, wenn ein Eröffnungskurs vorhanden ist, einen Balken zwischen Eröffnung und Schluss (hell bei einem Anstieg, dunkel bei einem Rückgang). Das Diagramm wird genau aus Ihren Spalten in der Reihenfolge von links nach rechts erstellt, und niemand prüft, ob die Zahlen zu ihrer Position passen. Ordnen Sie die Zahlen deshalb so an: Hoch, Tief und Schluss; Eröffnung, Hoch, Tief und Schluss; Volumen, Hoch, Tief und Schluss; oder Volumen, Eröffnung, Hoch, Tief und Schluss. Stehen die Spalten in einer anderen Reihenfolge, wird das Diagramm trotzdem gezeichnet, die Markierungen bedeuten dann aber etwas anderes (der Punkt für den Schluss liegt dann auf der dritten Kurs-Spalte, und der Kasten läuft von der ersten bis zur letzten Kurs-Spalte). Bei einem Volumen werden die Volumenspalten an der linken Achse abgelesen, die Kurse an einer zweiten Achse rechts. Passt die Anzahl der Spalten nicht zur Art, nennt JeffOffice die benötigte Anzahl und erstellt kein Diagramm.

Ein **Blasendiagramm** zeigt für jeden Punkt drei Zahlen: wie weit er waagerecht liegt (x), wie hoch er liegt (y) und wie groß seine Blase ist (Größe). Wählen Sie in JeffCrunch die Zellen mit den x-Werten in der ersten Spalte aus und danach für jede Datenreihe eine Spalte mit y-Werten und eine Spalte mit Größen, sodass die Spalten ab der zweiten paarweise kommen. Eine letzte übrige Spalte ist eine Datenreihe, deren Blasen alle gleich groß sind (dasselbe funktioniert, um eine Seite gedreht, auch in Zeilen). Bei nur zwei Spalten sind alle Blasen gleich groß. Eine einzelne Spalte oder Zeile wird mit einer Meldung abgelehnt, und es entsteht kein Diagramm. In Write, Deck und Pub listet **Daten bearbeiten** zuerst die x-Zahlen auf und danach nebeneinander die y-Zahlen jeder Datenreihe und ihre Größen. Die größte Blase ist etwa ein Viertel so hoch wie der Diagrammbereich, und jede andere Blase wird so gezeichnet, dass ihre Fläche, nicht ihre Breite, im Verhältnis zu ihrer Größe steht. Eine Blase mit der Größe 0, ohne Größe oder mit einer Größe, die keine Zahl ist, wird nicht gezeichnet, ebenso wenig eine negative Blase, außer Sie zeigen negative Blasen an. Eine angezeigte negative Blase ist weiß mit dünnem schwarzem Rand und so groß wie ihr Betrag ohne Minuszeichen. Die Achsen werden so breit gemacht, dass keine Blase abgeschnitten wird, es sei denn, Sie legen sie fest; dann werden die Blasen am Rand des Diagrammbereichs abgeschnitten. Der **3D-Effekt** schattiert jede Blase wie eine Kugel; die Blasen bleiben flache Kreise. Um die Darstellung der Blasen zu ändern, klicken Sie auf die Schaltfläche **Diagrammelemente** (Pluszeichen) und wählen Sie **Blasen**: **Blasengrößenskala** legt fest, wie groß die größte Blase ist, von 0 bis 300 Prozent (100 ist die übliche Größe; die Blasen wachsen langsamer als die Zahl). **Negative Blasen anzeigen** zeichnet die Blasen mit negativer Größe, und **Größe ist die Fläche** oder **Größe ist die Breite** legt fest, was die Größe bedeutet. **Zeilen und Spalten tauschen** wird bei einem Blasendiagramm nicht angeboten, weil seine x-Zahlen, y-Zahlen und Größen nicht dieselbe Art von Zahlen sind. Wenn Sie ein Diagramm in ein Blasendiagramm umwandeln, werden die Punkte nach ihren Kategoriezahlen eingeordnet (bei Wörtern nach 1, 2, 3) und erhalten eine gemeinsame Größe; beim Zurückwandeln bleiben die Größen erhalten. Bei sehr vielen Blasen wird ein Teil davon gezeichnet, die größten bleiben aber immer erhalten.

Ein **gestapeltes** Diagramm legt die Datenreihen übereinander. Ein **100-%-gestapeltes** Diagramm macht jeden Stapel gleich hoch, sodass Sie Anteile sehen. Ein **Punktdiagramm** setzt jeden Punkt dorthin, wo seine beiden Zahlen es angeben.

Das Diagramm wird mit Beispielzahlen eingefügt, in der Textzeile, wie ein großer Anfangsbuchstabe. Die Registerkarte **Diagrammformat** öffnet sich.

## Diagramm aus einer Datei übernehmen

Setzen Sie die Einfügemarke an die Stelle, an der das Diagramm stehen soll, und klicken Sie auf **Einfügen > Diagramm > Aus Datei**. Wählen Sie eine Präsentation (.pptx), ein Dokument (.docx) oder eine Arbeitsmappe (.xlsx). Enthält die Datei ein Diagramm, wird es eingefügt. Enthält sie mehrere, zeigt eine Liste, wo jedes steht (die Folie, das Blatt oder den Absatz, auf den es folgt). Wählen Sie eines und klicken Sie auf **OK**. Es werden höchstens die ersten 200 Diagramme aufgelistet; die Liste meldet, wenn es mehr gibt.

- Das Diagramm wird in die Textzeile eingefügt, als ein Schritt zum Rückgängigmachen.
- Ein Diagramm aus einer Präsentation oder einem Dokument kommt mit seiner Arbeitsmappe. Passt das Raster für seine Zahlen, ändert **Daten bearbeiten** die Zellen, wie bei jedem Diagramm mit einer Arbeitsmappe.
- Ein Diagramm aus einer Arbeitsmappe kommt mit den Zahlen, die es anzeigt, nicht mit den Zellen der Arbeitsmappe; die Statusleiste weist darauf hin. Passt das Raster für diese Zahlen, ändert **Daten bearbeiten** sie hier, nie aber die Arbeitsmappe.
- Das Diagramm ist eine Kopie. Es bleibt keine Verknüpfung zur Datei erhalten, und spätere Änderungen an der Datei erreichen es nicht. Eine Arbeitsmappe, die das Diagramm über einen Dateinamen oder eine Webadresse angibt, wird nie geöffnet; das Diagramm behält die Zahlen, die es anzeigt.
- Ein Dokument enthält höchstens 300 Arbeitsmappen für Diagramme und insgesamt 64 MB aller ihrer Teile. Ein Diagramm darüber hinaus kommt mit den Zahlen, die es anzeigt, und die Statusleiste meldet das.
- Manche Diagramme sind nur lesbar: Das Diagramm wird so angezeigt, wie es ist, seine Zahlen lassen sich hier nicht ändern, und die Statusleiste nennt den Grund. Die Befehle für seine Zahlen sind abgeblendet, und ihre QuickInfos sagen dasselbe.
- Ein Diagramm einer Art, die noch nicht gezeichnet werden kann, wird aufgelistet, aber seine Auswahl fügt nichts ein; eine Meldung sagt das.

## Eigene Zahlen eingeben

Wählen Sie das Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Eine Tabelle öffnet sich.

- Die erste Spalte enthält die Wörter unter den Punkten (die **Kategorien**), etwa die Monate.
- Die erste Zeile enthält den Namen jeder **Datenreihe**, also einer Gruppe von Zahlen, etwa eines Produkts.
- Die übrigen Zellen enthalten die Zahlen.

Klicken Sie auf **Zeile hinzufügen** oder **Spalte hinzufügen**, um mehr zu erhalten, oder auf **Letzte Zeile entfernen** bzw. **Letzte Spalte entfernen**, um weniger zu haben. Klicken Sie auf **OK**. Ist eine Zelle keine Zahl, bleibt das Diagramm unverändert, und die Statusleiste nennt die Zeile. Ein Diagramm kann bis zu 200 Kategorien und 24 Datenreihen haben.

Bei einem Punktdiagramm enthält die erste Spalte die Zahlen, die die Punkte von links nach rechts einordnen.

Ein hier erstelltes Diagramm enthält außerdem eine kleine Arbeitsmappe (eine Tabellenkalkulationsdatei) in Ihrer Datei, mit denselben Wörtern und Zahlen, damit ein anderes Programm die Daten des Diagramms öffnen kann. Die Wörter eines Diagramms dürfen höchstens 256 Zeichen lang sein; ein Zeilenumbruch oder ein anderes Steuerzeichen wird zu einem Leerzeichen. Eine Datenreihe ohne Namen heißt **Reihe1**, **Reihe2** usw. Hat das Dokument bereits die höchstmögliche Anzahl an Arbeitsmappen, meldet die Statusleiste, dass das Diagramm seine Arbeitsmappe nicht speichern konnte; das Diagramm behält dann seine Zahlen in sich selbst.

## Diagramme, die von einem anderen Programm gespeichert wurden

Manche Diagramme, die andere Programme gespeichert haben, halten ihre Zahlen in einer kleinen **Arbeitsmappe** (einer Tabellenkalkulationsdatei), die in Ihrer Datei gespeichert ist. Wählen Sie ein solches Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Die Tabelle zeigt die Zellen dieser Arbeitsmappe, die das Diagramm liest. Ändern Sie eine Zahl, einen Namen unter einem Punkt oder den Namen einer Datenreihe und klicken Sie auf **OK**. Die Änderung geht gleichzeitig in die Arbeitsmappe und in das Diagramm, als ein Schritt zum Rückgängigmachen, sodass andere Programme die neuen Zahlen ebenfalls anzeigen.

Bei einem solchen Diagramm können Sie keine Zeile und keine Spalte hinzufügen oder entfernen, und **Diagrammdaten** sowie **Zeilen und Spalten tauschen** sind abgeblendet, weil das Diagramm an diese Zellen gebunden ist. Das Gleiche gilt, wenn das Diagramm Zellen in einer anderen Datei liest, in einem Bereich, der weder eine Spalte noch eine Zeile ist, oder in Zellen, die dort eine Formel, ein Datum oder Wörter enthalten, wo eine Zahl stehen sollte. Der Befehl ist abgeblendet, und seine QuickInfo nennt den Grund.

## Aussehen ändern

Diese Befehle stehen auf der Registerkarte **Diagrammformat**. Jeder ist ein Schritt zum Rückgängigmachen, und das Diagramm behält seine Farben und das übrige Erscheinungsbild.

- **Diagrammtyp ändern** macht aus dem Diagramm eine andere Art mit denselben Zahlen. Beim Wechsel zu einer Kursart müssen die Datenreihen in der von dieser Art verlangten Reihenfolge stehen; ist das nicht der Fall, nennt JeffWrite die Reihenfolge und lässt das Diagramm unverändert.
- **Diagrammtitel** blendet den Titel ein oder aus. **Diagrammtitel bearbeiten** ändert seinen Wortlaut.
- **Legende** ist der Schlüssel, der sagt, welche Farbe zu welcher Datenreihe gehört. Setzen Sie ihn rechts, oben, links oder unten, oder entfernen Sie ihn.
- **Achsen** blendet die Wortzeile unter dem Diagramm (die **Kategorien**) und die Zahlenzeile daneben (die **Werte**) ein oder aus und legt für jede einen Titel fest. Ein Kreisdiagramm hat keine Achsen.
- **Gitternetzlinien** zieht blasse Linien quer durch das Diagramm, damit das Auge den Zahlen leichter folgt. Die **Haupt**linien liegen bei den Hauptzahlen an der Seite, die **Hilfs**linien dazwischen.
- **Diagrammformatvorlagen** wählt eine von acht Gesamtformatvorlagen.
- **Datenbeschriftungen** schreibt jede Zahl auf ihre Säule, ihren Punkt oder ihr Stück.
- **Textumbruch**, **Alternativtext** sowie **Höhe** und **Breite** funktionieren wie bei Bildern. Siehe [Bilder hinzufügen und ändern](pictures).

## Die Registerkarte „Diagramm“

Wählen Sie ein Diagramm aus, dann öffnet sich die Registerkarte **Diagramm** neben der Registerkarte **Diagrammformat**. Alles darauf ändert das Diagramm in einem Schritt, den Sie rückgängig machen können.

- **Diagrammelemente** fügt einen Teil des Diagramms hinzu, entfernt ihn oder setzt ihn: **Achsen**, **Achsentitel**, **Diagrammtitel**, **Datenbeschriftungen** (was sie enthalten, wohin sie gehören und das Trennzeichen dazwischen), **Gitternetzlinien**, **Legende**, **Fehlerindikatoren** (kurze Balken, die zeigen, wie weit eine Zahl abweichen kann), **Linien** (Tropflinien, Hoch-Tief-Linien und Auf-Ab-Balken), **Datentabelle** (ein Raster mit den Zahlen unter dem Diagramm und einer Spalte für jede Kategorie; ihre Liste schaltet die Tabelle ein und aus und legt die Linien zwischen Zeilen, die Linien zwischen Spalten, den Rahmen und die Legendenschlüssel fest, die die Farbe jeder Datenreihe neben ihrem Namen zeigen; sie wird für Säulen-, Linien- und Flächendiagramme angeboten) und **Trendlinie** (eine Linie, die zeigt, wohin die Zahlen streben, auf Wunsch mit ihrer Gleichung).
- **Layouts** setzt mehrere Teile auf einmal, etwa Titel, Legende, Beschriftungen und Gitternetzlinien.
- **Farben** gibt den Datenreihen einen neuen Farbsatz. **Designs** gibt dem ganzen Diagramm ein Erscheinungsbild, etwa schlicht, klar, dunkel oder weich.
- **Zeilen und Spalten tauschen** dreht die Zahlen um: Die Datenreihen werden zu den Wörtern unter den Punkten, und diese Wörter werden zu Datenreihen.
- **Diagrammdaten** listet die Datenreihen auf. Markieren Sie die zu zeichnenden, ändern Sie ihre Namen und verschieben Sie sie nach oben oder unten.
- **Daten bearbeiten** öffnet die Tabelle mit den Zahlen.
- **Diagrammtyp** zeigt ein Bild jeder Art. Wählen Sie eine Art für das ganze Diagramm oder eine Art für jede Datenreihe, etwa Säulen mit einer Linie darüber.
- **Diagrammelement formatieren** legt Füllung und Linie der Diagrammfläche, der Zeichnungsfläche (des Felds, in dem die Markierungen stehen) oder einer einzelnen Datenreihe fest. Bei einer Linie legen Sie außerdem fest, ob sie geglättet ist und welche Markierung an jedem Punkt steht.
- **Aktuelle Auswahl** listet die Teile des Diagramms auf: die Diagrammfläche, die Zeichnungsfläche und jede Datenreihe. Wählen Sie einen Teil, dann öffnet **Auswahl formatieren** das Formatierungsfenster für diesen Teil. **Auf Formatvorlage zurücksetzen** entfernt, was für den gewählten Teil festgelegt wurde, und stellt das wieder her, was die Formatvorlage des Diagramms ihm gibt. Bei der Diagrammfläche sind das Füllung, Linie und die Textfarbe, die ein Erscheinungsbild gesetzt hat (die helle Schrift des dunklen Erscheinungsbilds geht auf die Textfarbe des Designs zurück). Bei der Zeichnungsfläche sind es Füllung und Linie. Bei einer Datenreihe sind es ihre Farbe (die die Auswahl unter Farben oder die Formatvorlage ihr gibt), ihre Kontur, ihre Markierungen wie die Diagrammart sie vorsieht, und die Farben ihrer Punkte; eine geglättete Linie bleibt geglättet, wenn die Diagrammart geglättet ist. Titel, Legende, Beschriftungen, Achsen, Gitternetzlinien und Daten bleiben unverändert, und ein Teil, der schon passt, bleibt ebenfalls unverändert. Es ist ein Schritt zum Rückgängigmachen.
- **Horizontale Achse formatieren** und **Vertikale Achse formatieren** legen den kleinsten und größten Wert fest, die Größe der Schritte, die Reihenfolge, die Stelle, an der die andere Achse kreuzt, das Aussehen der Zahlen und die Teilstriche.

## Die Schaltflächen neben einem Diagramm

Drei kleine Schaltflächen stehen rechts neben einem ausgewählten Diagramm.

- **Diagrammelemente** (das Pluszeichen) öffnet dasselbe Menü wie **Diagrammelemente** auf der Registerkarte.
- **Diagrammfarben und -formatvorlagen** (der Pinsel) listet die Farbsätze und Erscheinungsbilder auf.
- **Diagrammfilter** (der Trichter) listet die Datenreihen auf. Entfernen Sie den Haken bei einer Datenreihe, um sie aus dem Bild zu nehmen. Die Datei behält sie trotzdem, sodass sie zurückkommt, wenn Sie den Haken wieder setzen. Ein Diagramm zeigt immer mindestens eine Datenreihe an.

## Ein Diagramm in einer OpenDocument-Datei speichern

Wenn Sie das Dokument als **OpenDocument-Text** (`.odt`) speichern, wird jedes Diagramm als eigenes Objekt gespeichert und lässt sich beim erneuten Öffnen als Diagramm bearbeiten. Art, Zahlen, Titel, Legende, Beschriftungen, Farben, Achsen, Gitternetzlinien, bis zu vier Trendlinien je Datenreihe und Fehlerindikatoren bleiben erhalten. Einige Teile passen nicht in dieses Format, etwa eine Datentabelle, Tropflinien, Hoch-Tief-Linien, Auf-Ab-Balken sowie Fehlerindikatoren mit eingegebenen Beträgen. JeffWrite listet beim Speichern auf, was weggelassen wurde.

## Diagramme in anderen Dokumenten

JeffWrite zeigt die Diagramme, die ein Dokument enthält, und behält sie so, wie sie waren. Es kann Art, Titel, Legende und Beschriftungen eines Diagramms ändern, das es ganz schreiben kann. Hat ein Diagramm Teile, die JeffWrite nicht ändert, etwa Spezialeffekte, meldet es das und lässt das Diagramm unverändert. Liest ein Diagramm seine Zahlen aus einem Tabellenblatt, das bei ihm gespeichert ist, lässt sich alles außer den Zahlen ändern.
