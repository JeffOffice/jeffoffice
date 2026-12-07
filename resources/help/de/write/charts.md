# Diagramme
<!-- keywords: Diagramm, Diagramme, Grafik, Säulendiagramm, Balkendiagramm, Liniendiagramm, Kreisdiagramm, Ringdiagramm, Fläche, Punktdiagramm, Diagramm einfügen, Diagrammdaten, Daten bearbeiten, Diagrammtitel, Legende, Datenbeschriftungen, Diagrammtyp, Diagrammformat, Achsen, Achsentitel, Gitternetzlinien, Diagrammformatvorlage, Diagrammelemente, Layouts, Farben, Looks, Diagrammdaten, Zeilen und Spalten tauschen, Diagrammart, Achse formatieren, Fehlerindikatoren, Trendlinie, Diagrammfilter, Diagrammelemente, Blasendiagramm, Blase, Kurs, Aktie, Reihe -->

Ein **Diagramm** macht aus Zahlen ein Bild, etwa Säulen, eine Linie oder Stücke eines Kreises. Dieses Thema zeigt, wie Sie ein Diagramm in ein Dokument einfügen, seine Zahlen eingeben und sein Aussehen ändern.

## Diagramm einfügen

1. Setzen Sie die Einfügemarke an die Stelle, an der das Diagramm stehen soll.
2. Klicken Sie auf **Einfügen > Diagramm** und wählen Sie eine Art: Säule, gestapelte Säule, 100 % gestapelte Säule, Balken, gestapelter Balken, Linie, Linie mit Markierungen, Kreis, Ring, Fläche, gestapelte Fläche, Punkt, Netz, Netz mit Markierungen, gefülltes Netz, Hoch-Tief-Schluss, Eröffnung-Hoch-Tief-Schluss, Volumen-Hoch-Tief-Schluss, Volumen-Eröffnung-Hoch-Tief-Schluss, Blase oder Blase mit 3D-Effekt.

Ein **Kursdiagramm** zeigt Preise: Für jede Kategorie gibt es eine Linie vom höchsten bis zum niedrigsten Preis, mit einem kleinen Punkt für den Schlusskurs; gibt es einen Eröffnungskurs, zeigt ein Balken zwischen Eröffnung und Schluss an (hell bei einem Anstieg, dunkel bei einem Rückgang). Das Diagramm wird genau aus Ihren Spalten gezeichnet, von links nach rechts, und niemand prüft, ob die Zahlen zu ihrer Stelle passen. Ordnen Sie sie deshalb so an: Hoch, Tief und Schluss; Eröffnung, Hoch, Tief und Schluss; Volumen, Hoch, Tief und Schluss; oder Volumen, Eröffnung, Hoch, Tief und Schluss. Stehen die Spalten in einer anderen Reihenfolge, wird das Diagramm trotzdem gezeichnet, die Markierungen bedeuten dann aber etwas anderes (der Punkt für den Schlusskurs steht auf der dritten Kursspalte, und der Kasten reicht von der ersten bis zur letzten Kursspalte). Bei einem Volumen werden die Volumenzahlen auf der linken Achse abgelesen und die Kurse auf einer zweiten Achse rechts. Passt die Anzahl der Spalten nicht zur Art, nennt JeffOffice die benötigte Anzahl und erstellt kein Diagramm.

Ein **Blasendiagramm** zeigt für jeden Punkt drei Zahlen: wie weit er waagerecht liegt (x), wie hoch er liegt (y) und wie groß seine Blase ist (Größe). Wählen Sie in JeffCrunch die Zellen mit den x-Werten in der ersten Spalte aus und dann für jede Reihe eine Spalte mit y-Werten und eine Spalte mit Größen, sodass die Spalten ab der zweiten paarweise kommen. Eine übrig gebliebene letzte Spalte ist eine Reihe, deren Blasen alle gleich groß sind (dasselbe gilt, um 90 Grad gedreht, für Zeilen). Bei nur zwei Spalten sind alle Blasen gleich groß. Eine einzelne Spalte oder Zeile wird mit einer Meldung abgelehnt, und es entsteht kein Diagramm. In Write, Deck und Pub listet **Daten bearbeiten** zuerst die x-Zahlen auf und daneben die y-Zahlen und Größen jeder Reihe. Die größte Blase ist etwa ein Viertel so hoch wie die Zeichnungsfläche des Diagramms; jede andere Blase wird so gezeichnet, dass ihre Fläche, nicht ihre Breite, im Verhältnis zu ihrer Größe steht. Eine Blase der Größe 0, ohne Größe oder mit einer Größe, die keine Zahl ist, wird nicht gezeichnet. Eine negative Blase wird ebenfalls nicht gezeichnet, es sei denn, Sie lassen negative Blasen anzeigen. Eine angezeigte negative Blase ist weiß mit einer dünnen schwarzen Umrandung und so groß wie ihre Größe ohne Minuszeichen. Die Achsen werden so breit angelegt, dass keine Blase abgeschnitten wird, sofern Sie sie nicht festlegen; dann werden die Blasen am Rand der Zeichnungsfläche abgeschnitten. Der **3D-Effekt** schattiert jede Blase wie eine Kugel; die Blasen bleiben aber flache Kreise. Um die Darstellung der Blasen zu ändern, klicken Sie auf die Schaltfläche **Diagrammelemente** (+) und wählen Sie **Blasen**: **Blasengrößenskala** legt fest, wie groß die größte Blase ist, von 0 bis 300 % (100 ist die übliche Größe; die Blasen wachsen langsamer als die Zahl). **Negative Blasen anzeigen** zeichnet die Blasen mit negativer Größe, und **Größe ist die Fläche** oder **Größe ist die Breite** legt fest, was die Größe bedeutet. **Zeilen und Spalten tauschen** wird bei einem Blasendiagramm nicht angeboten, weil seine x-Zahlen, y-Zahlen und Größen nicht von derselben Art sind. Wenn Sie ein Diagramm in ein Blasendiagramm umwandeln, werden die Punkte nach ihren Kategoriezahlen platziert (bei Wörtern nach 1, 2, 3) und erhalten eine gemeinsame Größe; beim Zurückwandeln bleiben die Größen erhalten. Bei sehr vielen Blasen wird nur ein Teil gezeichnet, die größten Blasen bleiben aber immer erhalten.

Ein **gestapeltes** Diagramm legt die Reihen übereinander. Ein **100 % gestapeltes** Diagramm macht jeden Stapel gleich hoch, sodass Sie Anteile sehen. Ein **Punktdiagramm** setzt jeden Punkt dorthin, wo seine beiden Zahlen es angeben.

Das Diagramm wird mit Beispielzahlen eingefügt, in Zeile mit dem Text, wie ein großer Buchstabe. Die Registerkarte **Diagrammformat** wird geöffnet.

## Diagramm aus einer Datei übernehmen

Setzen Sie die Einfügemarke an die Stelle, an der das Diagramm stehen soll, und klicken Sie auf **Einfügen > Diagramm > Aus Datei**. Wählen Sie eine Präsentation (.pptx), ein Dokument (.docx) oder eine Arbeitsmappe (.xlsx). Enthält die Datei ein Diagramm, wird es eingefügt. Enthält sie mehrere, zeigt eine Liste, wo jedes steht (die Folie, das Blatt oder den Absatz, auf den es folgt). Wählen Sie eines aus und klicken Sie auf **OK**. Es werden höchstens die ersten 200 Diagramme aufgelistet; die Liste sagt Ihnen, wenn es mehr gibt.

- Das Diagramm wird in Zeile mit dem Text eingefügt, als ein Schritt, den Sie rückgängig machen können.
- Ein Diagramm aus einer Präsentation oder einem Dokument kommt mit seiner Arbeitsmappe. Wenn das Raster seine Zahlen aufnehmen kann, ändert **Daten bearbeiten** die Zellen, wie bei jedem Diagramm mit Arbeitsmappe.
- Ein Diagramm aus einer Arbeitsmappe kommt mit den Zahlen, die es anzeigt, nicht mit den Zellen der Arbeitsmappe. Die Statusleiste zeigt Ihnen das an. Wenn das Raster diese Zahlen aufnehmen kann, ändert **Daten bearbeiten** sie hier und nie die Arbeitsmappe.
- Das Diagramm ist eine Kopie. Es bleibt keine Verknüpfung zur Datei erhalten, und eine spätere Änderung der Datei wirkt sich nicht darauf aus. Eine Arbeitsmappe, die das Diagramm über einen Dateinamen oder eine Webadresse angibt, wird nie geöffnet; das Diagramm behält die Zahlen, die es anzeigt.
- Ein Dokument behält höchstens 300 Diagrammarbeitsmappen und insgesamt 64 MB ihrer Bestandteile. Ein Diagramm darüber hinaus kommt mit den Zahlen, die es anzeigt, und die Statusleiste sagt es Ihnen.
- Manche Diagramme werden schreibgeschützt eingefügt: Das Diagramm wird so angezeigt, wie es ist, seine Zahlen lassen sich hier nicht ändern, und die Statusleiste nennt den Grund. Die Befehle für seine Zahlen sind abgeblendet, und ihre QuickInfos sagen dasselbe.
- Ein Diagramm einer Art, die noch nicht gezeichnet werden kann, wird aufgelistet; wenn Sie es auswählen, wird aber nichts eingefügt, und eine Meldung sagt es Ihnen.

## Eigene Zahlen eingeben

Wählen Sie das Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Eine Tabelle öffnet sich.

- Die erste Spalte enthält die Wörter unter den Punkten (die **Kategorien**), etwa die Monate.
- Die erste Zeile enthält den Namen jeder **Reihe**, also eines Zahlensatzes, etwa eines Produkts.
- Die übrigen Zellen enthalten die Zahlen.

Klicken Sie auf **Zeile hinzufügen** oder **Spalte hinzufügen**, um mehr zu erhalten, oder auf **Letzte Zeile entfernen** oder **Letzte Spalte entfernen**, um weniger zu haben. Klicken Sie auf **OK**. Ist eine Zelle keine Zahl, bleibt das Diagramm unverändert, und die Statusleiste nennt Ihnen die Zeile. Ein Diagramm kann bis zu 200 Kategorien und 24 Reihen haben.

Bei einem Punktdiagramm enthält die erste Spalte die Zahlen, die die Punkte von links nach rechts platzieren.

Ein hier erstelltes Diagramm behält außerdem eine kleine Arbeitsmappe (eine Tabellendatei) in Ihrer Datei, mit denselben Wörtern und Zahlen, damit andere Programme die Daten des Diagramms öffnen können. Die Wörter in einem Diagramm dürfen höchstens 256 Zeichen lang sein; ein Zeilenumbruch oder ein anderes Steuerzeichen wird zu einem Leerzeichen. Wählen Sie im Blatt mit den Daten eines Diagramms **Fertig**, und ist ein Name oder Wort, das das Diagramm liest, länger oder enthält einen Zeilenumbruch, weist ein Hinweis darauf hin und sagt, dass das Diagramm es als eine Zeile zeigt. Die Zellen behalten, was Sie eingegeben haben, und ein erneutes Wählen von **Fertig** setzt die Arbeit fort. Eine Reihe ohne Namen heißt **Reihe1**, **Reihe2** usw. Ist in dem Dokument bereits die höchstmögliche Anzahl an Arbeitsmappen gespeichert, zeigt die Statusleiste an, dass das Diagramm seine Arbeitsmappe nicht speichern konnte; das Diagramm behält dann seine Zahlen in sich selbst.

Ist **Änderungen nachverfolgen** aktiviert, ist ein Diagramm, das Sie mit **Einfügen > Diagramm** oder **Aus Datei** eingefügt haben, eine eingefügte Änderung, wie ein eingefügtes Bild. Eine Leiste erscheint am Rand, **Ablehnen** entfernt das Diagramm, und **Annehmen** behält es. War Text markiert, ist dieser Text als gelöschte Änderung daneben vermerkt, und jede Änderung wird einzeln angenommen oder abgelehnt.

## Diagramme mit Arbeitsmappe: Formeln erlaubt

Ein Diagramm, hinter dem eine Arbeitsmappe steht (eines, das hier erstellt wurde oder das mit seiner Arbeitsmappe kam), öffnet diese Arbeitsmappe als Blatt, wenn Sie auf der Registerkarte **Diagramm** oder **Diagrammformat** auf **Daten bearbeiten** klicken. Geben Sie in eine beliebige Zelle ein, nutzen Sie die Bearbeitungsleiste über den Zellen und die Registerkarten, falls die Arbeitsmappe mehrere Blätter hat. Eine Zahl, die das Diagramm liest, darf eine Formel sein, etwa `=SUMME(B2:B5)`, oder ein Verweis auf eine Zelle eines anderen Blatts derselben Arbeitsmappe. Klicken Sie auf **Fertig**, dann zeigt das Diagramm, was die Zellen jetzt enthalten. Die Arbeitsmappe mit ihren Formeln und die Zahlen des Diagramms werden gemeinsam als ein Schritt übernommen, den Sie rückgängig machen können. Mit **Abbrechen** oder **Esc** wird nichts geändert.

Das Blatt öffnet nie eine andere Datei und holt nie etwas aus dem Web. Eine sehr große Arbeitsmappe wird nicht als Blatt geöffnet. Fügen Sie eine Zeile oder Spalte oberhalb oder innerhalb der Zellen ein, die das Diagramm liest, folgt das Diagramm ihnen. Fügen Sie ein Blatt hinzu, entfernen, benennen oder verschieben Sie es, oder entfernen Sie die Zellen, die das Diagramm liest, dann sagt das Blatt es Ihnen, und **Fertig** wartet, bis Sie es rückgängig machen.

Die Zellen, die das Diagramm liest, sind farbig markiert, und eine Linie über den Zellen benennt sie. Um einem hier erstellten Diagramm eine Reihe hinzuzufügen, füllen Sie die Spalte direkt rechts neben der letzten Reihe, mit dem Namen oben und einer Zahl darunter. Um einen Punkt hinzuzufügen, füllen Sie die Zeile direkt unter dem letzten Punkt. Wählen Sie **Fertig**, und das Diagramm übernimmt sie. Um die letzte Reihe oder den letzten Punkt zu entfernen, leeren Sie ihre Spalte oder Zeile. Eine Lücke, also eine leere Spalte oder Zeile dazwischen, wird nicht übernommen; eine leere Zelle oder ein Fehler wie #DIV/0! ist im Diagramm eine Lücke.

**Daten auswählen** und **Zeilen und Spalten tauschen** bleiben für ein hier erstelltes Diagramm verfügbar, solange seine Zellen so nebeneinander liegen. Sie erstellen die Arbeitsmappe dann aus den Zahlen des Diagramms neu, sodass eine Formel zu ihrem Ergebnis wird (mit Rückgängig bekommen Sie sie zurück). Verschieben Sie die Zellen auseinander, etwa indem Sie eine Spalte zwischen zwei Reihen einfügen, sagt **Fertig** es zuerst und lässt Sie zurückgehen. Eine Reihe, die Sie mit dem Diagrammfilter ausgeblendet haben, bleibt beim Bearbeiten der Daten ausgeblendet, und das Blatt zeigt alle ihre Zellen.

## Diagramme, die ein anderes Programm gespeichert hat

Manche Diagramme, die andere Programme gespeichert haben, halten ihre Zahlen in einer kleinen **Arbeitsmappe** (einer Tabellendatei), die in Ihrer Datei gespeichert ist. Wählen Sie ein solches Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Die Tabelle zeigt die Zellen dieser Arbeitsmappe, die das Diagramm liest. Ändern Sie eine Zahl, ein Wort unter einem Punkt oder den Namen einer Reihe und klicken Sie auf **OK**. Die Änderung geht gemeinsam in die Arbeitsmappe und ins Diagramm, als ein Schritt, den Sie rückgängig machen können, sodass andere Programme die neuen Zahlen ebenfalls zeigen.

Sie können bei einem solchen Diagramm keine Zeile oder Spalte hinzufügen oder entfernen, und **Diagrammdaten** sowie **Zeilen und Spalten tauschen** sind abgeblendet, weil das Diagramm an diese Zellen gebunden ist. Dasselbe gilt, wenn das Diagramm Zellen in einer anderen Datei liest, in einem Block, der nicht eine Spalte oder eine Zeile ist, oder in Zellen, die eine Formel, ein Datum oder Wörter enthalten, wo eine Zahl stehen sollte. Der Befehl ist abgeblendet, und seine QuickInfo sagt, warum.

## Aussehen ändern

Diese Befehle stehen auf der Registerkarte **Diagrammformat**. Jeder ist ein einzelner Schritt, den Sie rückgängig machen können, und das Diagramm behält seine Farben und das übrige Aussehen.

- **Diagrammtyp ändern** wandelt das Diagramm in eine andere Art mit denselben Zahlen um. Beim Wechsel zu einer Kursart müssen die Reihen des Diagramms in der Reihenfolge stehen, die diese Art verlangt; ist das nicht der Fall, nennt das Programm Ihnen die Reihenfolge und lässt das Diagramm unverändert.
- **Diagrammtitel** blendet den Titel ein oder aus. **Diagrammtitel bearbeiten** ändert seinen Text.
- **Legende** ist der Schlüssel, der sagt, welche Farbe zu welcher Reihe gehört. Setzen Sie ihn rechts, oben, links oder unten, oder blenden Sie ihn aus.
- **Achsen** blendet die Wortzeile unter dem Diagramm (die **Kategorien**) und die Zahlenzeile daneben (die **Werte**) ein oder aus und legt für jede einen Titel fest. Ein Kreisdiagramm hat keine Achsen.
- **Gitternetzlinien** zeichnet blasse Linien quer durch das Diagramm, damit das Auge den Zahlen leichter folgt. Die **Haupt**linien liegen bei den Hauptzahlen an der Seite, die **Hilfs**linien dazwischen.
- **Diagrammformatvorlagen** wählt eine von acht Gesamtformatvorlagen.
- **Datenbeschriftungen** schreibt jede Zahl an ihre Säule, ihren Punkt oder ihr Stück.
- **Textumbruch**, **Alternativtext** sowie **Höhe** und **Breite** funktionieren wie bei Bildern. Siehe [Bilder hinzufügen und ändern](pictures).

## Die Registerkarte Diagramm

Wählen Sie ein Diagramm aus, öffnet sich neben der Registerkarte **Diagrammformat** die Registerkarte **Diagramm**. Alles darauf ändert das Diagramm in einem Schritt, den Sie rückgängig machen können.

- **Diagrammelemente** fügt einen Teil des Diagramms hinzu, entfernt ihn oder setzt ihn an eine andere Stelle: **Achsen**, **Achsentitel**, **Diagrammtitel**, **Datenbeschriftungen** (was sie enthalten, wo sie stehen und welches Zeichen zwischen ihnen steht), **Gitternetzlinien**, **Legende**, **Fehlerindikatoren** (kurze Balken, die zeigen, wie weit eine Zahl abweichen kann), **Linien** (Tropflinien, Hoch-Tief-Linien sowie Auf- und Abwärtsbalken), **Datentabelle** (ein Raster mit den Zahlen unter dem Diagramm, mit einer Spalte für jede Kategorie; über die Liste schalten Sie die Tabelle ein und aus und legen die Linien zwischen den Zeilen, die Linien zwischen den Spalten, die Umrandung und die Legendenschlüssel fest, die neben jedem Reihennamen die Farbe der Reihe zeigen; sie wird für Säulen-, Linien- und Flächendiagramme angeboten) und **Trendlinie** (eine Linie, die zeigt, wohin die Zahlen tendieren, auf Wunsch mit ihrer Gleichung).
- **Layouts** setzt mehrere Teile auf einmal, etwa Titel, Legende, Beschriftungen und Gitternetzlinien.
- **Farben** gibt den Reihen einen neuen Farbsatz. **Looks** gibt dem ganzen Diagramm ein Aussehen, etwa schlicht, klar, dunkel oder weich.
- **Zeilen und Spalten tauschen** dreht die Zahlen um: Die Reihen werden zu den Wörtern unter den Punkten, und diese Wörter werden zu Reihen.
- **Diagrammdaten** listet die Reihen auf. Markieren Sie die zu zeichnenden, ändern Sie ihre Namen und verschieben Sie sie nach oben oder unten.
- **Daten bearbeiten** öffnet die Tabelle mit den Zahlen.
- **Diagrammtyp** zeigt ein Bild jeder Art. Wählen Sie eine Art für das ganze Diagramm oder eine Art für jede Reihe, etwa Säulen mit einer Linie darüber.
- **Diagrammelement formatieren** legt Füllung und Linie der Diagrammfläche, der Zeichnungsfläche (des Felds, in dem die Markierungen stehen) oder einer Reihe fest. Bei einer Linie legen Sie außerdem fest, ob sie geglättet ist und welche Markierung an jedem Punkt steht.
- **Aktuelle Auswahl** listet die Teile des Diagramms auf: die Diagrammfläche, die Zeichnungsfläche und jede Reihe. Wählen Sie eines aus, dann öffnet **Auswahl formatieren** das Formatierungsfenster für diesen Teil. **Auf Formatvorlage zurücksetzen** entfernt, was am gewählten Teil festgelegt wurde, und gibt ihm zurück, was die Formatvorlage des Diagramms ihm gibt. Bei der Diagrammfläche sind das Füllung, Linie und die Textfarbe, die ein Look gesetzt hat (die helle Schrift des dunklen Looks kehrt zur Textfarbe des Designs zurück). Bei der Zeichnungsfläche sind es Füllung und Linie. Bei einer Reihe sind es ihre Farbe (die ihr die Auswahl unter Farben oder die Formatvorlage gibt), ihre Umrandung, ihre Markierungen in der Form, die diese Diagrammart vorsieht, und die Farben ihrer Punkte; eine geglättete Linie bleibt erhalten, wenn die Diagrammart eine geglättete ist. Titel, Legende, Beschriftungen, Achsen, Gitternetzlinien und Daten bleiben unverändert, und ein Teil, der bereits passt, bleibt ebenfalls unverändert. Es ist ein Schritt von Rückgängig.
- **Horizontale Achse formatieren** und **Vertikale Achse formatieren** legen den kleinsten und größten Wert, die Schrittweite, die Reihenfolge, die Stelle, an der die andere Achse schneidet, das Aussehen der Zahlen und die Teilstriche fest.

## Die Schaltflächen neben einem Diagramm

Drei kleine Schaltflächen stehen rechts neben einem ausgewählten Diagramm.

- **Diagrammelemente** (das Pluszeichen) öffnet dasselbe Menü wie **Diagrammelemente** auf der Registerkarte **Diagramm**.
- **Diagrammfarben und -formatvorlagen** (der Pinsel) listet die Farbsätze und Looks auf.
- **Diagrammfilter** (der Trichter) listet die Reihen auf. Entfernen Sie den Haken einer Reihe, um sie aus dem Bild zu lassen. Die Datei behält sie trotzdem, sodass sie zurückkommt, wenn Sie den Haken wieder setzen. Ein Diagramm behält immer mindestens eine Reihe im Blick.

## Ein Diagramm im OpenDocument-Format speichern

Speichern Sie das Dokument als **OpenDocument-Text** (`.odt`), wird jedes Diagramm als eigenes Objekt gespeichert und beim Öffnen wieder als Diagramm, das Sie ändern können. Die Art, die Zahlen, der Titel, die Legende, die Beschriftungen, die Farben, die Achsen, die Gitternetzlinien, bis zu vier Trendlinien je Reihe und die Fehlerindikatoren bleiben erhalten. Einige Teile passen nicht in dieses Format, etwa eine Datentabelle, Tropflinien, Hoch-Tief-Linien, Auf- und Abwärtsbalken sowie Fehlerindikatoren mit eingegebenen Beträgen. JeffWrite nennt beim Speichern, was ausgelassen wurde.

## Diagramme in anderen Dokumenten

JeffWrite zeigt die Diagramme, die ein Dokument enthält, und behält sie so, wie sie waren. Es kann die Art, den Titel, die Legende und die Beschriftungen eines Diagramms ändern, das es vollständig schreiben kann. Hat ein Diagramm Teile, die JeffWrite nicht ändert, etwa Spezialeffekte, sagt es das und lässt das Diagramm unberührt. Liest ein Diagramm seine Zahlen aus einem mit ihm gespeicherten Tabellenblatt, können Sie alles außer den Zahlen ändern.
