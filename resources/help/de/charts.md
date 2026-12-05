# Diagramme
<!-- keywords: Diagramm, Diagramme, Grafik, Säulendiagramm, Balkendiagramm, Liniendiagramm, Kreisdiagramm, Ringdiagramm, Flächendiagramm, Punktdiagramm, XY-Diagramm, Blasendiagramm, Diagramm einfügen, Diagramm aus Datei, Diagrammdaten, Daten bearbeiten, Diagrammtitel, Legende, Datenbeschriftungen, Diagrammtyp, Diagrammformat, Achsen, Achsentitel, Gitternetzlinien, Diagrammformatvorlage, Trendlinie, Fehlerindikatoren, Diagrammfarben, Schnelllayout, Diagrammelement formatieren -->

Ein **Diagramm** macht aus Zahlen ein Bild, etwa Säulen, eine Linie oder Stücke eines Kreises. Dieses Thema zeigt, wie Sie ein Diagramm auf eine Seite setzen, wie Sie Ihre Zahlen eingeben und wie Sie das Aussehen ändern.

## Diagramm auf eine Seite setzen

1. Gehen Sie zu der Seite, auf der das Diagramm stehen soll.
2. Klicken Sie auf **Einfügen > Diagramm** und wählen Sie eine Art: Säule, gestapelte Säule, 100%-gestapelte Säule, Balken, gestapelter Balken, Linie, Linie mit Markierungen, Kreis, Ring, Fläche, gestapelte Fläche, Punkt, Netz, Netz mit Markierungen, gefülltes Netz, Hoch-Tief-Schluss, Eröffnung-Hoch-Tief-Schluss, Volumen-Hoch-Tief-Schluss, Volumen-Eröffnung-Hoch-Tief-Schluss, Blase oder Blase mit 3D-Effekt.

Ein **Börsendiagramm** zeigt Kurse: Für jede Kategorie gibt es eine Linie vom höchsten bis zum niedrigsten Kurs, mit einem kleinen Punkt für den Schlusskurs. Gibt es einen Eröffnungskurs, zeigt ein Balken die Spanne zwischen Eröffnung und Schluss (hell bei einem Anstieg, dunkel bei einem Rückgang). Das Diagramm entsteht aus Ihren Spalten genau in der Reihenfolge, in der sie stehen, von links nach rechts, und niemand prüft, ob die Zahlen zu ihrem Platz passen. Ordnen Sie die Zahlen deshalb so an: Hoch, Tief und Schluss; Eröffnung, Hoch, Tief und Schluss; Volumen, Hoch, Tief und Schluss; oder Volumen, Eröffnung, Hoch, Tief und Schluss. Stehen die Spalten in einer anderen Reihenfolge, wird das Diagramm trotzdem gezeichnet, aber die Markierungen bedeuten etwas anderes (der Punkt für den Schlusskurs steht dann auf der dritten Kursspalte, und der Kasten reicht von der ersten bis zur letzten Kursspalte). Bei einem Volumen werden die Volumenspalten an der linken Achse abgelesen, die Kurse an einer zweiten Achse rechts. Passt die Anzahl der Spalten nicht zur Art, nennt JeffOffice die benötigte Anzahl und legt kein Diagramm an.

Ein **Blasendiagramm** zeigt drei Zahlen für jeden Punkt: wie weit er waagerecht liegt (x), wie hoch er liegt (y) und wie groß seine Blase ist (Größe). Wählen Sie in JeffCrunch die Zellen mit den x-Werten in der ersten Spalte aus und danach für jede Datenreihe eine Spalte mit y-Werten und eine Spalte mit Größen, sodass die Spalten nach der ersten paarweise kommen. Eine übrig gebliebene letzte Spalte ist eine Datenreihe, deren Blasen alle gleich groß sind (dasselbe funktioniert, um 90 Grad gedreht, auch in Zeilen). Mit nur zwei Spalten sind alle Blasen gleich groß. Eine einzelne Spalte oder Zeile wird mit einer Meldung abgelehnt, und es entsteht kein Diagramm. In Write, Deck und Pub listet **Daten bearbeiten** zuerst die x-Zahlen auf und danach nebeneinander die y-Zahlen jeder Datenreihe und deren Größen. Die größte Blase ist etwa ein Viertel so hoch wie der Diagrammbereich, und jede andere Blase wird so gezeichnet, dass ihre Fläche, nicht ihre Breite, im Verhältnis zu ihrer Größe steht. Eine Blase der Größe 0, ohne Größe oder mit einer Größe, die keine Zahl ist, wird nicht gezeichnet. Auch eine negative Blase wird nicht gezeichnet, es sei denn, Sie blenden negative Blasen ein. Eine eingeblendete negative Blase ist weiß mit einem dünnen schwarzen Rand und so groß wie ihre Größe ohne Minuszeichen. Die Achsen werden so breit angelegt, dass keine Blase abgeschnitten wird, sofern Sie die Achsen nicht festlegen; dann werden die Blasen am Rand des Diagrammbereichs abgeschnitten. Der **3D-Effekt** schattiert jede Blase wie eine Kugel; die Blasen bleiben flache Kreise. Um zu ändern, wie die Blasen gezeichnet werden, klicken Sie auf die Schaltfläche **Diagrammelemente** (+) und wählen Sie **Blasen**: **Blasengrößenskala** legt fest, wie groß die größte Blase ist, von 0 bis 300 Prozent (100 ist die übliche Größe; die Blasen wachsen langsamer als die Zahl). **Negative Blasen anzeigen** zeichnet die Blasen mit negativer Größe, und **Größe ist die Fläche** oder **Größe ist die Breite** legt fest, was die Größe bedeutet. **Zeilen und Spalten tauschen** wird für ein Blasendiagramm nicht angeboten, weil seine x-Zahlen, y-Zahlen und Größen nicht von derselben Art sind. Wenn Sie ein Diagramm in ein Blasendiagramm umwandeln, werden seine Punkte nach ihren Kategorienummern angeordnet (bei Wörtern nach 1, 2, 3) und erhalten eine einheitliche Größe; wandeln Sie es zurück, bleiben die Größen erhalten. Bei zu vielen Blasen zum Anzeigen wird nur ein Teil gezeichnet, wobei die größten immer erhalten bleiben.

Ein **gestapeltes** Diagramm legt die Datenreihen übereinander. Ein **100%-gestapeltes** Diagramm macht jeden Stapel gleich hoch, sodass Sie Anteile sehen. Ein **Punktdiagramm** setzt jeden Punkt dorthin, wo seine beiden Zahlen es angeben.

Das Diagramm erscheint mit Beispielzahlen in der Mitte der Seite, und die Registerkarte **Diagrammformat** öffnet sich. Ein Diagramm ist ein Objekt wie ein Bild oder eine Form: Ziehen Sie es, um es zu verschieben, und ziehen Sie an einem Anfasser, um die Größe zu ändern (das Diagramm wird passend neu gezeichnet, sodass seine Schrift die richtige Form behält). Mit **Drehen** in der Gruppe **Anordnen** drehen Sie es.

## Diagramm aus einer Datei übernehmen

Klicken Sie auf **Einfügen > Diagramm > Aus Datei** und wählen Sie eine Präsentation (.pptx), ein Dokument (.docx) oder eine Arbeitsmappe (.xlsx). Enthält die Datei ein Diagramm, wird es eingefügt. Enthält sie mehrere, zeigt eine Liste, wo jedes steht (die Folie, das Blatt oder den Absatz, auf den es folgt). Wählen Sie eines aus und klicken Sie auf **OK**. Es werden höchstens die ersten 200 Diagramme aufgelistet; die Liste weist darauf hin, wenn es mehr gibt.

- Das Diagramm wird mitten auf die Seite gesetzt, als ein Schritt zum Rückgängigmachen.
- Ein Diagramm aus einer Präsentation oder einem Dokument kommt mit seiner Arbeitsmappe. Passt das Raster für seine Zahlen, ändert **Daten bearbeiten** die Zellen, wie bei jedem Diagramm mit Arbeitsmappe.
- Ein Diagramm aus einer Arbeitsmappe kommt mit den Zahlen, die es zeigt, nicht mit den Zellen der Arbeitsmappe; die Statusleiste sagt das. Passt das Raster für diese Zahlen, ändert **Daten bearbeiten** sie hier, niemals die Arbeitsmappe.
- Das Diagramm ist eine Kopie. Es bleibt keine Verknüpfung mit der Datei bestehen, und spätere Änderungen an der Datei erreichen es nicht. Eine Arbeitsmappe, die das Diagramm über einen Dateinamen oder eine Webadresse angibt, wird nie geöffnet: Das Diagramm behält die Zahlen, die es zeigt, und die Statusleiste meldet, dass seine Arbeitsmappe nicht übernommen werden konnte.
- Manche Diagramme kommen schreibgeschützt herein: Das Diagramm wird so gezeigt, wie es ist, seine Zahlen können hier nicht geändert werden, und die Statusleiste nennt den Grund (zum Beispiel, weil das Diagramm Teile enthält, die unverändert bleiben, oder weil es Zellen liest, denen das Raster nicht folgen kann). Die Befehle für seine Zahlen sind ausgegraut, und ihre QuickInfos sagen dasselbe.
- Ein Diagramm einer Art, die noch nicht gezeichnet werden kann, wird aufgelistet; wenn Sie es wählen, wird nichts eingefügt, und eine Meldung sagt das.

## Eigene Zahlen eingeben

Wählen Sie das Diagramm aus und klicken Sie auf **Diagrammformat > Daten bearbeiten**. Eine Tabelle öffnet sich.

- Die erste Spalte enthält die Wörter unter den Punkten (die **Kategorien**), etwa die Monate.
- Die erste Zeile enthält den Namen jeder **Datenreihe**, also jeder Zahlenfolge, etwa eines Produkts.
- Die übrigen Zellen enthalten die Zahlen.

Mit **Zeile hinzufügen** oder **Spalte hinzufügen** kommen weitere hinzu; mit **Letzte Zeile entfernen** oder **Letzte Spalte entfernen** werden welche entfernt. Klicken Sie auf **OK**. Ist eine Zelle keine Zahl, bleibt das Diagramm unverändert, und die Statusleiste nennt die betroffene Zeile. Ein Diagramm kann bis zu 200 Kategorien und 24 Datenreihen haben.

Bei einem Punktdiagramm enthält die erste Spalte die Zahlen, die die Punkte von links nach rechts einordnen.

## Diagramme mit Arbeitsmappe: Formeln erlaubt

Ein Diagramm, das eine Arbeitsmappe im Hintergrund hat (entweder hier angelegt oder mit seiner Arbeitsmappe übernommen), öffnet diese Arbeitsmappe als Blatt, wenn Sie auf **Diagrammformat > Daten bearbeiten** klicken. Schreiben Sie in eine beliebige Zelle, nutzen Sie die Bearbeitungsleiste über den Zellen und die Registerkarten, wenn die Arbeitsmappe mehrere Blätter hat. Eine Zahl, die das Diagramm liest, darf eine Formel sein, etwa `=SUMME(B2:B5)`, oder ein Verweis auf eine Zelle eines anderen Blatts derselben Arbeitsmappe. Klicken Sie auf **Fertig**, dann zeigt das Diagramm, was die Zellen jetzt enthalten. Die Arbeitsmappe mit ihren Formeln und die Zahlen des Diagramms werden zusammen als ein Schritt zum Rückgängigmachen gespeichert. Mit **Abbrechen** oder **Esc** ändert sich nichts.

Das Blatt öffnet nie eine andere Datei und holt nichts aus dem Web. Eine sehr große Arbeitsmappe wird nicht als Blatt geöffnet. Fügen Sie eine Zeile oder Spalte über oder innerhalb der Zellen ein, die das Diagramm liest, folgt das Diagramm ihnen. Fügen Sie ein Blatt hinzu, entfernen, benennen oder verschieben Sie es oder entfernen Sie die Zellen, die das Diagramm liest, zeigt das Blatt das an, und **Fertig** wartet, bis Sie das rückgängig machen.

Die Zellen, die das Diagramm liest, sind farbig markiert, und eine Linie über den Zellen benennt sie. Um einer hier angelegten Arbeitsmappe eine Datenreihe hinzuzufügen, füllen Sie die Spalte direkt rechts neben der letzten Reihe aus, mit dem Namen oben und einer Zahl darunter. Um einen Punkt hinzuzufügen, füllen Sie die Zeile direkt unter der letzten aus. Wählen Sie **Fertig**, dann übernimmt das Diagramm sie. Um die letzte Datenreihe oder den letzten Punkt zu entfernen, leeren Sie ihre Spalte oder Zeile. Eine Lücke, also eine leere Spalte oder Zeile dazwischen, wird nicht übernommen. Eine leere Zelle oder ein Fehler wie #DIV/0! ist im Diagramm eine Lücke.

**Auswahl bearbeiten** und **Zeilen und Spalten tauschen** bleiben für ein hier angelegtes Diagramm verfügbar, solange seine Zellen so nebeneinanderstehen. Sie bauen die Arbeitsmappe aus den Zahlen des Diagramms neu auf, sodass eine Formel zu ihrem Ergebnis wird (mit Rückgängig erhalten Sie die Formel zurück). Verschieben Sie die Zellen auseinander, etwa indem Sie eine Spalte zwischen zwei Datenreihen einfügen, sagt **Fertig** das zuerst und lässt Sie zurückgehen. Eine Datenreihe, die Sie mit dem Diagrammfilter ausgeblendet haben, bleibt beim Bearbeiten der Daten ausgeblendet, und das Blatt zeigt alle ihre Zellen.

Ein Diagramm, das Sie hier anlegen, behält außerdem eine kleine Arbeitsmappe (eine Tabellenkalkulationsdatei) in Ihrer Datei, mit denselben Wörtern und Zahlen, damit ein anderes Programm die Daten des Diagramms öffnen kann. Die Wörter eines Diagramms dürfen höchstens 256 Zeichen lang sein. Ein Zeilenumbruch oder ein anderes Steuerzeichen wird durch ein Leerzeichen ersetzt. Eine Datenreihe ohne Namen heißt **Datenreihe1**, **Datenreihe2** und so weiter. Hat das Dokument bereits die höchste Anzahl an Arbeitsmappen, die es speichert, meldet die Statusleiste, dass ein Diagramm seine Arbeitsmappe nicht speichern konnte; das Diagramm behält dann seine Zahlen in sich selbst.

## Aussehen ändern

Diese Befehle finden Sie auf der Registerkarte **Diagrammformat**. Jeder ist ein einzelner Schritt zum Rückgängigmachen, und das Diagramm behält seine Farben und das übrige Aussehen.

- **Diagrammtyp ändern** wandelt das Diagramm in eine andere Art mit denselben Zahlen um. Für eine Börsenart müssen die Datenreihen in der Reihenfolge stehen, die diese Art verlangt; ist das nicht so, nennt das Programm die Reihenfolge und lässt das Diagramm, wie es ist.
- **Diagrammtitel** blendet den Titel ein oder aus. **Diagrammtitel bearbeiten** ändert seinen Text.
- **Legende** ist der Schlüssel, der sagt, welche Farbe zu welcher Datenreihe gehört. Setzen Sie ihn rechts, oben, links oder unten oder entfernen Sie ihn.
- **Achsen** blendet die Wortzeile unter dem Diagramm (die **Kategorien**) und die Zahlenzeile daneben (die **Werte**) ein oder aus und legt für jede einen Titel fest. Ein Kreisdiagramm hat keine Achsen.
- **Gitternetzlinien** zieht blasse Linien quer durch das Diagramm, die Ihrem Auge beim Verfolgen der Zahlen helfen. Die **Haupt**linien liegen bei den Hauptzahlen an der Seite, die **Hilfs**linien dazwischen.
- **Diagrammformatvorlagen** wählt einen von acht Gesamtstilen.
- **Datenbeschriftungen** schreibt jede Zahl an ihre Säule, ihren Punkt oder ihr Stück.

## Trendlinien, Fehlerindikatoren und Farben hinzufügen

Wählen Sie das Diagramm aus. Neben ihm stehen drei kleine Schaltflächen, und dieselben Befehle finden Sie auf der Registerkarte **Diagrammformat**.

- **Diagrammelemente** (die Plus-Schaltfläche) fügt einen Teil des Diagramms hinzu oder entfernt ihn: den Titel, die Beschriftungen, eine Tabelle der Zahlen und mehr. Der Eintrag **Trendlinie** zieht eine Linie durch die Punkte, die zeigt, wohin sie sich bewegen (linear, exponentiell und andere Arten), und sie kann die Gleichung der Linie im Diagramm anzeigen. Der Eintrag **Fehlerindikatoren** zeichnet an jedem Punkt einen kleinen Balken für die Abweichung, die der wahre Wert von dem angezeigten haben kann: ein fester Betrag, ein Prozentsatz oder eine Streuung der Zahlen.
- **Schnelllayouts** wählt eine von mehreren fertigen Anordnungen von Titel, Legende und Beschriftungen.
- **Farben** ändert die Farben, in denen die Datenreihen gezeichnet werden. **Stile** (die Pinsel-Schaltfläche) wählt ein Gesamterscheinungsbild.
- **Diagrammfilter** (die Trichter-Schaltfläche) blendet eine Datenreihe aus, ohne ihre Zahlen zu löschen.
- **Diagrammelement formatieren** öffnet ein Fenster für das Aussehen eines Teils: des ganzen Diagramms, des Diagrammbereichs oder einer Datenreihe. **Horizontale Achse formatieren** und **Vertikale Achse formatieren** legen Bereich, Schritte und Zahlenformat einer Achse fest.
- **Aktuelle Auswahl** listet die Teile des Diagramms auf: den Diagrammbereich, den Zeichnungsbereich und jede Datenreihe. Wählen Sie einen Teil, öffnet **Auswahl formatieren** das Formatfenster für diesen Teil. **Auf Formatvorlage zurücksetzen** entfernt, was am gewählten Teil festgelegt wurde, und gibt zurück, was die Diagrammformatvorlage ihm gibt. Für den Diagrammbereich sind das seine Füllung, seine Linie und die Textfarbe, die eine Gestaltung festgelegt hat (die helle Schrift des dunklen Looks wird wieder zur Textfarbe des Designs). Für den Zeichnungsbereich sind es seine Füllung und seine Linie. Für eine Datenreihe sind es ihre Farbe (die ihr die Auswahl Farben oder die Formatvorlage des Diagramms gibt), ihre Umrandung, ihre Markierungen, wie die Diagrammart sie vorsieht, und die Farben ihrer Punkte; eine geglättete Linie bleibt, wenn die Diagrammart eine geglättete ist. Titel, Legende, Beschriftungen, Achsen, Gitternetzlinien und die Daten bleiben unverändert, und ein Teil, der bereits passt, bleibt ebenfalls unverändert. Es ist ein Schritt zum Rückgängigmachen.
- **Diagrammdaten** und **Zeilen und Spalten tauschen** ändern, welche Zahlen die Datenreihen und welche die Kategorien sind.

Jeder dieser Befehle ist ein Schritt zum Rückgängigmachen.

## Speichern, Drucken und PDF

- Eine **.jpub**-Datei speichert das Diagramm als Diagramm, sodass Sie es später öffnen und seine Zahlen ändern können.
- Eine **.pub**-Datei kann kein Diagramm speichern, das andere Programme als Diagramm öffnen. JeffPub speichert das Diagramm dann als Bild davon und teilt mit, wie viele Diagramme so gespeichert wurden. Behalten Sie eine **.jpub**-Kopie, wenn Sie die Zahlen später ändern möchten.
- **PDF** und Drucken zeichnen das Diagramm als Linien, Formen und echten Text, nicht als Bild, sodass es bei jeder Größe scharf bleibt.
