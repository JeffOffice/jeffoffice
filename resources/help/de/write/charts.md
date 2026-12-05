# Diagramme

<!-- keywords: Diagramm, Diagramme, Grafik, Säulendiagramm, Balkendiagramm, Liniendiagramm, Kreisdiagramm, Ring, Fläche, Punkt, Diagramm einfügen, Diagrammdaten, Daten bearbeiten, Diagrammtitel, Legende, Datenbeschriftungen, Diagrammtyp, Diagrammformat, Achsen, Achsentitel, Gitternetzlinien, Diagrammformatvorlage, Diagrammelemente, Layouts, Farben, Looks, Diagrammdaten, Reihen und Spalten tauschen, Diagrammart, Achse formatieren, Fehlerindikatoren, Trendlinie, Diagrammfilter, Diagrammelemente, Blasendiagramm, Datenreihe, Diagramm aus Datei, Diagramm bearbeiten, Kreisdiagramm, Säulen, Linien, Datenpunkte>

Ein **Diagramm** macht aus Zahlen ein Bild, etwa Säulen, eine Linie oder Stücke eines Kreises. Dieses Thema zeigt, wie Sie ein Diagramm in ein Dokument einfügen, wie Sie seine Zahlen eingeben und wie Sie sein Aussehen ändern.

## Diagramm einfügen

1. Setzen Sie die Einfügemarke an die Stelle, an der das Diagramm stehen soll.
2. Klicken Sie auf **Einfügen > Diagramm** und wählen Sie eine Art: Säule, gestapelte Säule, 100 % gestapelte Säule, Balken, gestapelter Balken, Linie, Linie mit Markierungen, Kreis, Ring, Fläche, gestapelte Fläche, Punkt, Netz, Netz mit Markierungen, gefülltes Netz, Hoch-Tief-Schluss, Eröffnung-Hoch-Tief-Schluss, Volumen-Hoch-Tief-Schluss, Volumen-Eröffnung-Hoch-Tief-Schluss, Blase oder Blase mit 3D-Effekt.

Ein **Kursdiagramm** zeigt Preise: Für jede Kategorie gibt es eine Linie vom höchsten bis zum niedrigsten Preis, mit einem kleinen Punkt für den Schlusskurs. Wenn ein Eröffnungskurs vorhanden ist, steht zwischen Eröffnungs- und Schlusskurs ein Balken (hell bei einem Anstieg, dunkel bei einem Rückgang). Das Diagramm entsteht aus Ihren Spalten genau in der Reihenfolge, in der sie stehen, von links nach rechts. Es wird nicht geprüft, ob die Zahlen zu ihrer Position passen. Ordnen Sie die Spalten deshalb so: Hoch, Tief und Schluss; Eröffnung, Hoch, Tief und Schluss; Volumen, Hoch, Tief und Schluss; oder Volumen, Eröffnung, Hoch, Tief und Schluss. Stehen die Spalten in einer anderen Reihenfolge, wird das Diagramm trotzdem gezeichnet, die Markierungen bedeuten aber etwas anderes (der Punkt für den Schluss liegt dann auf der dritten Kursspalte, und der Kasten reicht von der ersten bis zur letzten Kursspalte). Bei einem Volumen werden die Volumenwerte an der linken Achse abgelesen und die Kurse an einer zweiten Achse rechts. Passt die Anzahl der Spalten nicht zur Art, nennt JeffOffice die benötigte Anzahl und erstellt kein Diagramm.

Ein **Blasendiagramm** zeigt für jeden Punkt drei Zahlen: die Position waagerecht (x), die Position senkrecht (y) und die Größe der Blase. Wählen Sie in JeffCrunch die Zellen mit den x-Werten in der ersten Spalte aus. Wählen Sie danach für jede Datenreihe eine Spalte mit y-Werten und eine Spalte mit Größen, sodass die Spalten ab der zweiten paarweise kommen. Eine übrig gebliebene letzte Spalte ist eine Reihe, deren Blasen alle gleich groß sind (dasselbe funktioniert, um 90 Grad gedreht, auch in Zeilen). Bei nur zwei Spalten sind alle Blasen gleich groß. Eine einzelne Spalte oder Zeile wird mit einer Meldung abgelehnt, und es entsteht kein Diagramm. In Write, Deck und Pub listet **Daten bearbeiten** zuerst die x-Zahlen auf und dann nebeneinander die y-Zahlen jeder Reihe und deren Größen. Die größte Blase ist etwa ein Viertel so hoch wie der Diagrammbereich. Jede andere Blase wird so gezeichnet, dass ihre Fläche, nicht ihre Breite, im Verhältnis zur Größe steht. Eine Blase mit der Größe 0, ohne Größe oder mit einer Größe, die keine Zahl ist, wird nicht gezeichnet. Eine negative Blase wird ebenfalls nicht gezeichnet, außer Sie zeigen negative Blasen an. Eine angezeigte negative Blase ist weiß mit einem dünnen schwarzen Rand und so groß wie ihr Betrag ohne Minuszeichen. Die Achsen werden so breit gemacht, dass keine Blase abgeschnitten wird, sofern Sie sie nicht festlegen. In diesem Fall werden die Blasen am Rand des Diagrammbereichs abgeschnitten. Der **3D-Effekt** schattiert jede Blase wie eine Kugel, die Blasen bleiben aber flache Kreise. Um die Darstellung der Blasen zu ändern, klicken Sie auf die Schaltfläche **Diagrammelemente** (+) und wählen Sie **Blasen**: **Blasengrößenskala** legt fest, wie groß die größte Blase ist, von 0 bis 300 Prozent (100 ist die übliche Größe; die Blasen wachsen langsamer als die Zahl). **Negative Blasen anzeigen** zeichnet die Blasen mit negativer Größe, und **Größe ist die Fläche** oder **Größe ist die Breite** legt fest, was die Größe bedeutet. Für ein Blasendiagramm wird **Reihen und Spalten tauschen** nicht angeboten, weil x-Zahlen, y-Zahlen und Größen nicht dieselbe Art von Zahlen sind. Wenn Sie ein Diagramm in ein Blasendiagramm umwandeln, werden die Punkte nach ihren Kategorienummern angeordnet (bei Wörtern nach 1, 2, 3) und erhalten eine einheitliche Größe. Beim Zurückwandeln bleiben die Größen erhalten. Enthält ein Blasendiagramm mehr Blasen, als ein Bild zeigen kann, wird ein Teil gezeichnet; die größten Blasen bleiben immer erhalten.

Ein **gestapeltes** Diagramm legt die Datenreihen übereinander. Ein **100 % gestapeltes** Diagramm macht jeden Stapel gleich hoch, sodass Sie Anteile sehen. Ein **Punktdiagramm** setzt jeden Punkt dorthin, wo seine beiden Zahlen es angeben.

Das Diagramm wird mit Beispielzahlen eingefügt, im Textfluss wie ein großer Buchstabe. Die Registerkarte **Diagrammformat** wird geöffnet.

## Diagramm aus einer Datei übernehmen

Setzen Sie die Einfügemarke an die Stelle, an der das Diagramm stehen soll, und klicken Sie auf **Einfügen > Diagramm > Aus Datei**. Wählen Sie eine Präsentation (.pptx), ein Dokument (.docx) oder eine Arbeitsmappe (.xlsx). Enthält die Datei ein Diagramm, wird es eingefügt. Enthält sie mehrere, zeigt eine Liste, wo jedes steht (die Folie, das Blatt oder den Absatz, auf den es folgt). Wählen Sie eines aus und klicken Sie auf **OK**. In der Liste werden höchstens die ersten 200 Diagramme angezeigt; die Liste weist darauf hin, wenn es mehr gibt.

- Das Diagramm wird im Textfluss eingefügt, als ein Schritt, der rückgängig gemacht werden kann.
- Ein Diagramm aus einer Präsentation oder einem Dokument kommt mit seiner Arbeitsmappe. Kann das Raster seine Zahlen aufnehmen, ändert **Daten bearbeiten** die Zellen so wie bei jedem Diagramm mit Arbeitsmappe.
- Ein Diagramm aus einer Arbeitsmappe kommt mit den Zahlen, die es zeigt, nicht mit den Zellen der Arbeitsmappe. Die Statusleiste weist darauf hin. Kann das Raster diese Zahlen aufnehmen, ändert **Daten bearbeiten** sie hier, niemals aber in der Arbeitsmappe.
- Das Diagramm ist eine Kopie. Es bleibt keine Verknüpfung zur Datei erhalten, und spätere Änderungen an der Datei wirken sich nicht darauf aus. Eine Arbeitsmappe, die das Diagramm über einen Dateinamen oder eine Webadresse angibt, wird nie geöffnet; das Diagramm behält die Zahlen, die es zeigt.
- Ein Dokument speichert höchstens 300 Arbeitsmappen für Diagramme und insgesamt 64 MB aller ihrer Teile. Ein darüber hinausgehendes Diagramm kommt mit den Zahlen, die es zeigt, und die Statusleiste meldet das.
- Einige Diagramme werden nur zum Lesen eingefügt: Das Diagramm wird so angezeigt, wie es ist, seine Zahlen lassen sich hier nicht ändern, und die Statusleiste nennt den Grund. Die Befehle für seine Zahlen sind abgeblendet, und ihre QuickInfos sagen dasselbe.
- Ein Diagramm einer Art, die noch nicht gezeichnet werden kann, wird aufgelistet. Wählen Sie es aus, wird jedoch nichts eingefügt, und eine Meldung weist darauf hin.

## Eigene Zahlen eingeben

Wählen Sie das Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Eine Tabelle wird geöffnet.

- Die erste Spalte enthält die Wörter unter den Punkten (die **Kategorien**), etwa die Monate.
- Die erste Zeile enthält den Namen jeder **Datenreihe**, also einer Gruppe von Zahlen, etwa eines Produkts.
- Die übrigen Zellen enthalten die Zahlen.

Klicken Sie auf **Zeile hinzufügen** oder **Spalte hinzufügen**, um mehr zu erhalten, oder auf **Letzte Zeile entfernen** bzw. **Letzte Spalte entfernen**, um weniger zu haben. Klicken Sie auf **OK**. Ist eine Zelle keine Zahl, wird das Diagramm nicht geändert, und die Statusleiste nennt die betreffende Zeile. Ein Diagramm kann bis zu 200 Kategorien und 24 Datenreihen haben.

Bei einem Punktdiagramm enthält die erste Spalte die Zahlen, die die Punkte von links nach rechts anordnen.

Ein hier erstelltes Diagramm enthält außerdem eine kleine Arbeitsmappe (eine Tabellenkalkulationsdatei) in Ihrer Datei, mit denselben Wörtern und Zahlen, damit ein anderes Programm die Daten des Diagramms öffnen kann. Die Wörter in einem Diagramm dürfen höchstens 256 Zeichen lang sein; ein Zeilenumbruch oder ein anderes Steuerzeichen wird zu einem Leerzeichen. Eine Datenreihe ohne Namen heißt **Datenreihe1**, **Datenreihe2** usw. Hat das Dokument bereits die höchstmögliche Anzahl an Arbeitsmappen, meldet die Statusleiste, dass das Diagramm seine Arbeitsmappe nicht speichern konnte, und das Diagramm behält seine Zahlen in sich selbst.

## Diagramme mit Arbeitsmappe: Formeln erlaubt

Ein Diagramm mit einer Arbeitsmappe im Hintergrund (eine hier erstellte oder eine, die mit ihrer Arbeitsmappe kam) öffnet diese Arbeitsmappe als Blatt, wenn Sie auf der Registerkarte **Diagramm** oder **Diagrammformat** auf **Daten bearbeiten** klicken. Schreiben Sie in eine beliebige Zelle, nutzen Sie die Bearbeitungsleiste über den Zellen und die Registerkarten, falls die Arbeitsmappe mehrere Blätter hat. Eine Zahl, die das Diagramm liest, darf eine Formel sein, etwa `=SUMME(B2:B5)`, oder ein Verweis auf eine Zelle auf einem anderen Blatt derselben Arbeitsmappe. Klicken Sie auf **Fertig**, zeigt das Diagramm den aktuellen Inhalt der Zellen. Die Arbeitsmappe mit ihren Formeln und die Zahlen des Diagramms werden gemeinsam als ein Schritt gespeichert, der rückgängig gemacht werden kann. **Abbrechen** oder **Esc** ändert nichts.

Das Blatt öffnet nie eine andere Datei und holt nie etwas aus dem Web. Eine sehr große Arbeitsmappe wird nicht als Blatt geöffnet. Fügen Sie über oder innerhalb der Zellen, die das Diagramm liest, eine Zeile oder Spalte ein, folgt das Diagramm ihnen. Fügen Sie ein Blatt hinzu, entfernen, benennen oder verschieben Sie es, oder entfernen Sie Zellen, die das Diagramm liest, meldet das Blatt dies, und **Fertig** wartet, bis Sie es rückgängig machen.

Die Zellen, die das Diagramm liest, sind farbig markiert, und eine Linie über den Zellen nennt sie. Um einem hier erstellten Diagramm eine Datenreihe hinzuzufügen, füllen Sie die Spalte direkt rechts neben der letzten Reihe aus, mit dem Namen oben und einer Zahl darunter. Um einen Punkt hinzuzufügen, füllen Sie die Zeile direkt unter der letzten aus. Wählen Sie **Fertig**, übernimmt das Diagramm sie. Um die letzte Datenreihe oder den letzten Punkt zu entfernen, leeren Sie ihre Spalte oder Zeile. Eine Lücke, also eine leere Spalte oder Zeile dazwischen, wird nicht übernommen. Eine leere Zelle oder ein Fehler wie #DIV/0! ist im Diagramm eine Lücke.

**Datenreihen auswählen** und **Reihen und Spalten tauschen** bleiben für ein hier erstelltes Diagramm verfügbar, solange seine Zellen so nebeneinander stehen. Diese Befehle erstellen die Arbeitsmappe aus den Zahlen neu, die das Diagramm enthält. Dabei wird eine Formel durch ihr Ergebnis ersetzt (mit Rückgängig erhalten Sie sie zurück). Verschieben Sie die Zellen auseinander, etwa indem Sie eine Spalte zwischen zwei Datenreihen einfügen, sagt **Fertig** dies zuerst und lässt Sie zurückgehen. Eine Datenreihe, die Sie mit dem Diagrammfilter ausgeblendet haben, bleibt beim Bearbeiten der Daten ausgeblendet, und das Blatt zeigt alle ihre Zellen.

## Diagramme, die ein anderes Programm gespeichert hat

Manche Diagramme, die andere Programme gespeichert haben, halten ihre Zahlen in einer kleinen **Arbeitsmappe** (einer Tabellenkalkulationsdatei), die in Ihrer Datei gespeichert ist. Wählen Sie ein solches Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Die Tabelle zeigt die Zellen dieser Arbeitsmappe, die das Diagramm liest. Ändern Sie eine Zahl, eine Beschriftung unter einem Punkt oder den Namen einer Datenreihe und klicken Sie auf **OK**. Die Änderung wird gemeinsam in die Arbeitsmappe und in das Diagramm übernommen, als ein Schritt, der rückgängig gemacht werden kann, sodass auch andere Programme die neuen Zahlen zeigen.

Bei einem solchen Diagramm können Sie keine Zeile und keine Spalte hinzufügen oder entfernen. **Diagrammdaten** und **Reihen und Spalten tauschen** sind abgeblendet, weil das Diagramm an diese Zellen gebunden ist. Das Gleiche gilt, wenn das Diagramm Zellen in einer anderen Datei liest, in einem Block, der nicht aus einer Spalte oder einer Zeile besteht, oder in Zellen, die eine Formel, ein Datum oder Wörter enthalten, wo eine Zahl stehen sollte. Der Befehl ist abgeblendet, und seine QuickInfo nennt den Grund.

## Aussehen ändern

Diese Befehle finden Sie auf der Registerkarte **Diagrammformat**. Jeder ist ein einzelner Schritt, der rückgängig gemacht werden kann, und das Diagramm behält seine Farben und den übrigen Look.

- **Diagrammtyp ändern** macht aus dem Diagramm eine andere Art mit denselben Zahlen. Beim Wechsel zu einer Kursart müssen die Datenreihen in der von dieser Art verlangten Reihenfolge stehen. Sind sie es nicht, nennt das Programm die Reihenfolge und lässt das Diagramm unverändert.
- **Diagrammtitel** blendet den Titel ein oder aus. **Diagrammtitel bearbeiten** ändert seinen Wortlaut.
- **Legende** ist der Schlüssel, der sagt, welche Farbe zu welcher Datenreihe gehört. Stellen Sie sie rechts, oben, links oder unten ein, oder blenden Sie sie aus.
- **Achsen** blendet die Zeile mit den Wörtern unter dem Diagramm (die **Kategorien**) und die Zahlenzeile daneben (die **Werte**) ein oder aus und legt für jede einen Titel fest. Ein Kreisdiagramm hat keine Achsen.
- **Gitternetzlinien** zieht blasse Linien quer durch das Diagramm, damit das Auge den Zahlen leichter folgt. Die **Hauptlinien** liegen bei den Hauptzahlen an der Seite, die **Hilfslinien** dazwischen.
- **Diagrammformatvorlagen** wählt eine von acht Gesamtformatvorlagen.
- **Datenbeschriftungen** schreibt jede Zahl an ihre Säule, ihren Punkt oder ihr Stück.
- **Textumbruch**, **Alternativtext** sowie **Höhe** und **Breite** funktionieren wie bei Bildern. Siehe [Bilder hinzufügen und ändern](pictures).

## Die Registerkarte Diagramm

Wählen Sie ein Diagramm aus, öffnet sich neben der Registerkarte **Diagrammformat** die Registerkarte **Diagramm**. Alles darauf ändert das Diagramm in einem Schritt, den Sie rückgängig machen können.

- **Diagrammelemente** fügt einen Teil des Diagramms hinzu, entfernt ihn oder ordnet ihn an: **Achsen**, **Achsentitel**, **Diagrammtitel**, **Datenbeschriftungen** (was sie enthalten, wohin sie gehören und das Zeichen dazwischen), **Gitternetzlinien**, **Legende**, **Fehlerindikatoren** (kurze Balken, die zeigen, wie weit eine Zahl abweichen darf), **Linien** (Tropflinien, Hoch-Tief-Linien sowie Aufwärts- und Abwärtsbalken), **Datentabelle** (ein Raster mit den Zahlen unter dem Diagramm, mit einer Spalte für jede Kategorie; über die Liste schalten Sie die Tabelle ein und aus und legen die Linien zwischen den Zeilen, die Linien zwischen den Spalten, den Rahmen und die Legendenschlüssel fest, die neben jedem Namen die Farbe der Datenreihe zeigen; sie wird für Säulen-, Linien- und Flächendiagramme angeboten) und **Trendlinie** (eine Linie, die zeigt, wohin die Zahlen tendieren, auf Wunsch mit ihrer Gleichung).
- **Layouts** setzt mehrere Teile auf einmal, etwa Titel, Legende, Beschriftungen und Gitternetzlinien.
- **Farben** gibt den Datenreihen einen neuen Farbsatz. **Looks** gibt dem ganzen Diagramm ein Erscheinungsbild, etwa schlicht, klar, dunkel oder weich.
- **Reihen und Spalten tauschen** dreht die Zahlen um: Die Datenreihen werden zu den Wörtern unter den Punkten, und diese Wörter werden zu Datenreihen.
- **Diagrammdaten** listet die Datenreihen auf. Markieren Sie die darzustellenden, ändern Sie ihre Namen und verschieben Sie sie nach oben oder unten.
- **Daten bearbeiten** öffnet die Zahlentabelle.
- **Diagrammtyp** zeigt eine Abbildung jeder Art. Wählen Sie eine Art für das ganze Diagramm oder eine Art für jede Datenreihe, etwa Säulen mit einer Linie darüber.
- **Diagrammelement formatieren** legt Füllung und Linie der Diagrammfläche, des Diagrammbereichs (des Kastens, in dem die Markierungen stehen) oder einer Datenreihe fest. Bei einer Linie legen Sie außerdem fest, ob sie geglättet ist und welche Markierung an jedem Punkt steht.
- **Aktuelle Auswahl** listet die Teile des Diagramms auf: die Diagrammfläche, den Diagrammbereich und jede Datenreihe. Wählen Sie einen aus, und **Auswahl formatieren** öffnet das Formatfenster für diesen Teil. **Auf Formatvorlage zurücksetzen** entfernt, was am gewählten Teil festgelegt wurde, und stellt das wieder her, was die Diagrammformatvorlage ihm gibt. Bei der Diagrammfläche sind das Füllung, Linie und die Textfarbe, die ein Look gesetzt hat (die helle Schrift des dunklen Looks wird auf die Textfarbe des Designs zurückgesetzt). Beim Diagrammbereich sind es Füllung und Linie. Bei einer Datenreihe sind es ihre Farbe (die ihr die Farbwahl oder die Formatvorlage des Diagramms gibt), ihr Rand, ihre Markierungen, wie die Diagrammart sie vorsieht, und die Farben ihrer Punkte. Eine geglättete Linie bleibt erhalten, wenn die Diagrammart eine geglättete ist. Titel, Legende, Beschriftungen, Achsen, Gitternetzlinien und Daten bleiben unverändert, und ein Teil, der bereits passt, bleibt ebenfalls unverändert. Das Zurücksetzen ist ein Schritt von Rückgängig.
- **Horizontale Achse formatieren** und **Vertikale Achse formatieren** legen den kleinsten und größten Wert, die Größe der Schritte, die Reihenfolge, den Punkt, an dem die andere Achse schneidet, das Aussehen der Zahlen und die Teilstriche fest.

## Die Schaltflächen neben einem Diagramm

Drei kleine Schaltflächen stehen rechts neben einem ausgewählten Diagramm.

- **Diagrammelemente** (das Pluszeichen) öffnet dasselbe Menü wie **Diagrammelemente** auf der Registerkarte **Diagramm**.
- **Diagrammfarben und -formatvorlagen** (der Pinsel) listet die Farbsätze und Looks auf.
- **Diagrammfilter** (der Trichter) listet die Datenreihen auf. Entfernen Sie den Haken bei einer Datenreihe, damit sie nicht im Bild erscheint. Die Datei behält sie trotzdem, sodass sie wieder erscheint, wenn Sie den Haken erneut setzen. Ein Diagramm zeigt immer mindestens eine Datenreihe.

## Diagramm in einem OpenDocument-Textdokument speichern

Speichern Sie das Dokument als **OpenDocument-Text** (`.odt`), wird jedes Diagramm als eigenes Objekt gespeichert und beim Öffnen wieder als Diagramm angeboten, das Sie ändern können. Art, Zahlen, Titel, Legende, Beschriftungen, Farben, Achsen, Gitternetzlinien, bis zu vier Trendlinien je Datenreihe und Fehlerindikatoren bleiben erhalten. Einige Teile passen nicht in dieses Format, etwa eine Datentabelle, Tropflinien, Hoch-Tief-Linien, Aufwärts- und Abwärtsbalken sowie Fehlerindikatoren, deren Beträge Sie eingegeben haben. JeffWrite listet beim Speichern auf, was weggelassen wurde.

## Diagramme in anderen Dokumenten

JeffWrite zeigt die Diagramme, die ein Dokument enthält, und behält sie so, wie sie sind. Art, Titel, Legende und Beschriftungen eines Diagramms, das JeffWrite vollständig schreiben kann, lassen sich ändern. Hat ein Diagramm Teile, die JeffWrite nicht ändert, etwa Spezialeffekte, meldet es das und lässt das Diagramm unverändert. Liest ein Diagramm seine Zahlen aus einem Arbeitsblatt, das bei ihm gespeichert ist, können Sie alles außer den Zahlen ändern.
