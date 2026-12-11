# Pivot-Tabellen

<!-- keywords: andere Datei, andere Arbeitsmappe, externe Quelle, Formeln auflisten, berechnetes Feld, berechnetes Element, Berechnungsreihenfolge, Formelfeld, Berichtsfilterseiten, Pivot-Tabelle, Details einblenden, Details ausblenden, Pivot-Tabelle einfügen, erstellen, machen, auswählen, Pivot-Tabelle verschieben, GETPIVOTDATA, GETPIVOTDATENZUORDNEN generieren, aktualisieren, alle aktualisieren, Datenquelle ändern, Feldliste, Felder, Zeilen, Spalten, Werte, Filter, Berichtsfilter, Gesamtergebnis, Teilergebnis, Layout, kompakt, Gliederung, tabellarisch, löschen, Wertfeldeinstellungen, Summe, Anzahl, Mittelwert, Werte anzeigen als, Prozent der Gesamtsumme, Differenz, laufende Summe, Zahlenformat, Feldeinstellungen, sortieren, filtern, Top, gruppieren, Gruppierung aufheben, Datumsangaben, Monate, Jahre, erweitern, reduzieren, Optionen, Formatvorlage, gebänderte Zeilen, Leerzeilen, Beschriftungen wiederholen, beim Öffnen der Datei aktualisieren, Pivot-Diagramm, Datenschnitt, Zeitachse, Details anzeigen, Details einblenden, Zeilen hinter einem Wert -->

Eine Pivot-Tabelle ist ein kleiner Bericht, der aus einer langen Liste erstellt wird. Die Liste hat zum Beispiel für jeden Verkauf eine Zeile; der Bericht addiert die Verkäufe nach Region und Monat. Sie schreiben keine Formeln. Sie legen fest, welche Spalten der Liste links untereinander stehen, welche oben nebeneinander und welche addiert werden. Den Bericht füllt das Programm dann selbst aus.

## Ein Beispiel

Hier steht eine Liste in den Zellen A1 bis C7. Jede Zeile ist ein Verkauf.

| Region | Monat | Betrag |
|---|---|---|
| Ost | Jan | 10 |
| Ost | Jan | 5 |
| Ost | Feb | 20 |
| West | Jan | 7 |
| West | Feb | 3 |
| West | Feb | 4 |

Eine Pivot-Tabelle mit **Region** links, **Monat** oben und der Summe von **Betrag** im Inneren sieht so aus.

| Summe von Betrag | Monat | | |
|---|---|---|---|
| Region | Jan | Feb | Gesamtergebnis |
| Ost | 15 | 20 | 35 |
| West | 7 | 7 | 14 |
| Gesamtergebnis | 22 | 27 | 49 |

Ost im Januar ergibt 15, weil die beiden Zeilen von Ost im Januar, 10 und 5, addiert werden. Die Spalte „Gesamtergebnis“ addiert jede Zeile, die Zeile „Gesamtergebnis“ addiert jede Spalte, und die Zelle in der Ecke addiert alles.

Die Begriffe im Einzelnen:

- **Feld** ist eine Spalte der Liste. Region, Monat und Betrag sind Felder.
- **Zeilen**, **Spalten** und **Werte** sind die drei Bereiche, in die ein Feld gelegt werden kann. Ein Feld unter „Zeilen“ ergibt für jeden seiner verschiedenen Einträge eine Zeile; ein Feld unter „Spalten“ ergibt für jeden eine Spalte; ein Feld unter „Werte“ wird addiert. Ein vierter Bereich, **Filter**, enthält ein Feld, mit dem Sie die Zeilen ausblenden, die Sie nicht wählen.
- Ein **Cache** (der Pivot-Cache) ist eine Kopie Ihrer Liste, die die Pivot-Tabelle in der Datei speichert, damit sie Summen anzeigen kann, ohne auf die Zellen zu schauen. Der Bericht wird aus dem Cache berechnet, nicht aus den Zellen, daher ändert er sich nicht, wenn sich die Zellen ändern. **Aktualisieren** kopiert die Zellen erneut in den Cache.

## Eine Pivot-Tabelle erstellen

1. Klicken Sie in der Liste auf eine Zelle, oder markieren Sie die Zellen, die Sie verwenden möchten. Die Liste braucht über ihren Daten eine Zeile mit Namen.
2. Wählen Sie **Einfügen** und dann **Pivot-Tabelle**.
3. Das Feld zeigt die Zellen, in denen die Daten stehen. Ändern Sie sie, wenn sie nicht stimmen. Sie können auch den Namen einer Tabelle eingeben. Um eine Liste aus einer anderen Datei zu verwenden, wählen Sie **Bereich in einer anderen Datei**, suchen die Datei mit **Durchsuchen** und geben den Bereich ein, etwa `Tabelle1!A1:D100`, oder den Namen einer Tabelle oder eines Namens, den Sie in dieser Datei angelegt haben. JeffCrunch liest Arbeitsmappen (`.xlsx`, `.xlsm`, `.xls` und `.ods`) und `.csv`-Dateien.
4. Legen Sie fest, wohin die Pivot-Tabelle kommt: **Neues Blatt** (die Vorgabe) oder eine Zelle auf diesem oder einem anderen Blatt. Wählen Sie eine Stelle, an der nichts anderes steht, denn die leere Tabelle belegt etwa achtzehn Zeilen und drei Spalten.
5. Wählen Sie **OK**. Die Tabelle beginnt leer, und der Bereich **Pivot-Tabellen-Felder** öffnet sich. Aktivieren Sie die gewünschten Felder: Ein Feld mit Zahlen wird addiert, jedes andere wird zu einer Zeile. Verschieben Sie die Felder dann, wie die folgenden Abschnitte beschreiben, in die Bereiche.

Liegen die Daten in einer anderen Datei, speichert die Pivot-Tabelle eine Kopie davon, sodass die Tabelle auch ohne diese Datei funktioniert und sich speichern lässt. Siehe unten: Daten in einer anderen Datei.

Ein neues Blatt ist ein eigener Schritt von **Rückgängig**, die Tabelle ebenso. Speichern Sie als .xlsx, wird die Tabelle so geschrieben, wie das ursprüngliche Programm sie schreibt, sodass sie dort als Pivot-Tabelle geöffnet wird. Eine als .xls oder .ods gespeicherte Kopie behält die Zahlen, die die Tabelle zeigt, in ihren Zellen, aber nicht die Tabelle selbst; das Speichern weist Sie darauf hin.

## GETPIVOTDATA: eine Zahl aus einer Pivot-Tabelle lesen

`GETPIVOTDATA` liefert die Zahl, die eine Pivot-Tabelle für die Werte und die Zeilen und Spalten zeigt, die Sie angeben. Für das Beispiel oben gilt:

`=GETPIVOTDATENZUORDNEN("Summe von Betrag"; $E$3; "Region"; "Ost"; "Monat"; "Jan")` ergibt 15.

- Das erste Argument ist der Name des Werts, so wie die Tabelle ihn zeigt (zum Beispiel Summe von Betrag). Der Name des Feldes, das addiert wird (Betrag), funktioniert ebenfalls.
- Das zweite Argument ist eine beliebige Zelle der Pivot-Tabelle.
- Danach folgen Paare aus einem Feld und einem seiner Elemente. Nennen Sie nur Region und Ost, erhalten Sie die Summe für Ost, 35. Nennen Sie nichts, erhalten Sie das Gesamtergebnis, 49. Die Felder, die Sie nennen, müssen die ersten Felder in den Zeilen oder die ersten Felder in den Spalten sein, und zwar in dieser Reihenfolge.
- Zeigt die Tabelle die Zahl nicht, zeigt die Zelle `#BEZUG!`.

Klicken Sie beim Eingeben einer Formel auf einen Wert einer Pivot-Tabelle, schreibt JeffCrunch diese Formel für Sie, damit sie auch nach dem Umordnen der Tabelle die richtige Zahl liest. Um das auszuschalten, wählen Sie **Optionen** auf der Registerkarte **Pivot-Tabelle** und deaktivieren das Kontrollkästchen zu GETPIVOTDATENZUORDNEN.

## Was JeffCrunch mit einer Pivot-Tabelle macht

Eine Pivot-Tabelle in einer Arbeitsmappe wird so angezeigt, wie sie gespeichert wurde. Ändern Sie nichts daran, wird die Datei mit genau dieser Pivot-Tabelle gespeichert. Wenn Sie sie aktualisieren oder ändern, berechnet JeffCrunch den Bericht neu, schreibt die neuen Zahlen in die Zellen und speichert die Pivot-Tabelle so, dass das Programm, das sie erstellt hat, sie ohne Meldung öffnet.

JeffCrunch berechnet Pivot-Tabellen, die addieren, zählen, Mittelwerte bilden und Ähnliches, die Datums- und Zahlenwerte gruppieren und Werte als Anteil, als Differenz oder als laufende Summe anzeigen. Eine Pivot-Tabelle, die einen Wert als Rang oder als Anteil an einem übergeordneten Element anzeigt, von Hand erstellte Gruppen von Elementen enthält oder ein Datenmodell verwendet, wird so angezeigt und beibehalten, wie sie gespeichert wurde; die Befehle weisen Sie darauf hin, dass sie sie nicht ändern können.

Klicken Sie auf eine beliebige Zelle einer Pivot-Tabelle. Die Registerkarte **Pivot-Tabelle** erscheint.

## Aktualisieren

**Aktualisieren** liest die Zellen, aus denen die Pivot-Tabelle erstellt ist, und berechnet den Bericht neu. Neue Einträge kommen nach den vorhandenen; Einträge, die verschwunden sind, fallen weg. Spaltenbreiten und das gewählte Layout bleiben erhalten. **Alle aktualisieren** auf der Registerkarte **Daten** und auf der Registerkarte **Pivot-Tabelle** macht dasselbe für alle Pivot-Tabellen der Arbeitsmappe.

Würde der Bericht über Zellen wachsen, in denen etwas steht, aktualisiert JeffCrunch nicht. Es sagt Ihnen, welche Zellen im Weg sind. Leeren Sie sie oder verschieben Sie die Pivot-Tabelle, und aktualisieren Sie dann erneut.

**Rückgängig** nimmt eine Aktualisierung mit einem Schritt zurück.

## Datenquelle ändern

**Datenquelle ändern** fragt nach den Zellen, in denen die Liste steht, einschließlich ihrer ersten Zeile mit Namen. Geben Sie sie ein, etwa `Tabelle1!A1:D100`, oder den Namen einer Tabelle oder eines selbst angelegten Namens. JeffCrunch liest sie und berechnet den Bericht neu. Hat ein Feld der Liste in den neuen Zellen denselben Namen, bleibt sein Platz im Bericht erhalten.

Sie können die Tabelle auch auf einen Bereich in einer anderen Datei richten. Wählen Sie im Feld **Bereich in einer anderen Datei**, suchen Sie die Datei aus und geben Sie den Bereich darin ein. Mit **Bereich in dieser Arbeitsmappe** richten Sie die Tabelle wieder auf Zellen hier. Jede dieser Änderungen ist ein Schritt von Rückgängig.

## Daten in einer anderen Datei

Eine Pivot-Tabelle aus einer anderen Datei behält die Daten, aus denen sie erstellt wurde, in dieser Arbeitsmappe. Sie können die Arbeitsmappe also öffnen, ändern und speichern, auch wenn die andere Datei nicht mehr da ist. **Aktualisieren** liest die andere Datei erneut. Wurde die Datei verschoben, fehlt sie, ist sie zu groß, ist sie keine Arbeitsmappe oder enthält sie den Bereich nicht mehr, behält die Tabelle die Daten, die sie hatte, und eine Meldung sagt, dass die Datei nicht gelesen werden konnte. Eine Datei, die auf einem anderen Computer in Ihrem Netzwerk liegt, wird erst gelesen, wenn Sie sie selbst unter **Datenquelle ändern** wählen. Eine Aktualisierung liest jede Datei einmal, und zwar insgesamt höchstens 32 Dateien, 1 GB und 30 Sekunden; eine Tabelle, die darüber hinausgeht, behält ihre Daten.

Sagt eine Arbeitsmappe, ihre Tabelle solle beim Öffnen erneut gelesen werden, und liegen die Daten der Tabelle in einer anderen Datei, fragt JeffCrunch zuerst nach, so wie es das bei Verknüpfungen zu anderen Arbeitsmappen tut. Bis Sie zustimmen, wird keine Datei gelesen.

Eine als .xlsx gespeicherte Arbeitsmappe speichert, wo die Datei liegt. Wählen Sie die Datei im Feld, wird ihr vollständiger Pfad gespeichert. Eine Arbeitsmappe, die ein anderes Programm erstellt hat und deren Tabelle mit einem kurzen Pfad wie `Preise.xlsx` auf eine Datei verweist, behält diesen Pfad, und JeffCrunch sucht die Datei im selben Ordner wie die Arbeitsmappe. Speichern Sie die Arbeitsmappe mit **Speichern unter** in einem anderen Ordner, wird ein solcher Pfad so umgeschrieben, dass er weiterhin dieselbe Datei nennt. Aktualisieren folgt keinen Verknüpfungen, die die andere Datei ihrerseits zu weiteren Dateien hat.

## Löschen

**Löschen** hat zwei Möglichkeiten. **Filter löschen** entfernt alle Filter und zeigt wieder alle Einträge an. **Alles löschen** nimmt alle Felder aus dem Bericht heraus und lässt ihn leer, bereit für einen neuen Aufbau.

## Details einblenden und ausblenden

## Berichtsfilterseiten

Ein Filter steht über einer Pivot-Tabelle und lässt Sie jeweils ein Element betrachten, etwa einen Monat. **Berichtsfilterseiten anzeigen** auf der Registerkarte **Pivot-Tabelle** erstellt für jedes Element gleichzeitig eine Seite. Jede Seite ist ein neues Blatt, nach dem Element benannt, mit einer eigenen Kopie der Tabelle. Der Filter jeder Kopie ist auf dieses Element eingestellt. Hat die Tabelle mehr als einen Filter, wählen Sie den aus, der verwendet werden soll. Ein einziges **Rückgängig** entfernt alle Seiten.

Hat ein Bericht mehr als ein Feld in den Zeilen, lässt sich ein Element des ersten Feldes öffnen oder schließen. Klicken Sie auf die Zelle mit dem Namen des Elements und wählen Sie **Details ausblenden**, um es zu schließen: Die Zeilen des nächsten Feldes darunter werden ausgeblendet, und nur die Summe bleibt. **Details einblenden** öffnet es wieder. Ein Element des letzten Feldes hat nichts darunter. Jeder Schritt ist ein **Rückgängig**.

## Aus dem Bericht sortieren und filtern

Klicken Sie auf den Namen eines Elements im Bericht (ein Name links oder oben oder die Beschriftung eines Feldes links) und wählen Sie **A bis Z sortieren** oder **Z bis A sortieren**, um die Elemente dieses Feldes zu ordnen. Klicken Sie auf eine Zahl in einer Spalte „Gesamtergebnis“, werden stattdessen die Zeilen nach diesem Wert sortiert. Die Zellen werden nie einzeln sortiert: Der Bericht wird in der neuen Reihenfolge neu berechnet, als ein Schritt von **Rückgängig**. Um nach einem Wert in einer anderen Spalte zu sortieren, öffnen Sie **Feldeinstellungen**. Klicken Sie irgendwo, das kein Element ist, sagt JeffCrunch Ihnen, worauf Sie klicken müssen.

**Filtern** auf der Registerkarte Daten öffnet bei gesetztem Cursor auf einem Element die **Feldeinstellungen** für dieses Feld, wo die Filter stehen. Dabei werden keine Filter auf die Zellen des Blatts gelegt.

## Auswählen und verschieben

**Auswählen** auf der Registerkarte **Pivot-Tabelle** wählt einen Teil des Berichts aus: **Gesamte Pivot-Tabelle**, **Werte** (die Zahlen) oder **Beschriftungen** (die Namen links; hat der Bericht links keine, die Namen oben). **Pivot-Tabelle verschieben…** fragt nach einer Zelle auf demselben Blatt und zeichnet den Bericht mit seiner ersten Zelle dort neu. Die Zellen, die er verlässt, werden geleert. Formeln, die auf die Zellen des Berichts zeigen, folgen ihnen, wie beim Ausschneiden und Einfügen. Steht am neuen Ort etwas, verschiebt JeffCrunch den Bericht nicht und sagt es Ihnen. Ein **Rückgängig** verschiebt ihn zurück.

## Der Bereich Feldliste

**Feldliste** auf der Registerkarte **Pivot-Tabelle** öffnet den Bereich **Pivot-Tabellen-Felder**. Er listet die Felder der Liste mit einem Kästchen daneben auf und darunter die vier Bereiche: **Filter**, **Spalten**, **Zeilen** und **Werte**.

- Aktivieren Sie ein Feld, um es hinzuzufügen. Ein Feld, das nur Zahlen enthält, kommt zu **Werte** und wird addiert; jedes andere kommt zu **Zeilen**.
- Deaktivieren Sie ein Feld, um es überall zu entfernen.
- Klicken Sie auf ein Feld in einem der vier Bereiche und wählen Sie **Verschieben nach**, um es in einen anderen zu legen. Mit **Nach oben verschieben** und **Nach unten verschieben** ändert sich seine Reihenfolge an seinem Platz, und **Feld entfernen** nimmt es heraus.
- Bei mehr als einem Wert erscheint unter **Spalten** eine Zeile mit dem Namen **Werte**. Verschieben Sie sie nach **Zeilen**, um die Werte links untereinander zu zeigen.
- **Wertfeldeinstellungen** (ein Doppelklick auf einen Wert oder die Schaltfläche) legt den Namen fest, den der Bericht für den Wert zeigt, und wie er summiert wird: **Summe**, **Anzahl**, **Anzahl (Zahlen)**, **Mittelwert**, **Max**, **Min**, **Produkt**, **StdAbw** und **StdAbwN** (die Standardabweichung einer Stichprobe bzw. aller Werte), sowie **Var** und **VarN** (die Varianz derselben Werte). Außerdem legt es fest, wie der Wert angezeigt wird, und sein Zahlenformat. Siehe den nächsten Abschnitt.
- **Feldeinstellungen** (ein Doppelklick auf ein Feld unter Filter, Spalten oder Zeilen oder die Schaltfläche) legt ein einzelnes Feld fest. Siehe „Feldeinstellungen“.

Jede Änderung ist ein Schritt von **Rückgängig**.

## Werte anzeigen als und das Zahlenformat eines Werts

In den **Wertfeldeinstellungen** ändert **Werte anzeigen als**, was eine Zelle des Berichts zeigt.

- **% der Gesamtsumme**: die Zelle geteilt durch die Summe des ganzen Berichts. Im Beispiel ist Ost im Januar 15 von 49, also 30,6 %.
- **% der Spaltensumme** und **% der Zeilensumme**: die Zelle geteilt durch die Summe ihrer Spalte bzw. ihrer Zeile.
- **Index**: wie die Zelle im Vergleich zu dem liegt, was ihre Zeile und Spalte ergäben, wenn die Daten gleichmäßig verteilt wären. Eine Zahl über 1 bedeutet mehr als der gleichmäßige Anteil.
- **Differenz zu**, **% von** und **% Differenz zu**: die Zelle im Vergleich zu einem anderen Element eines Feldes. Wählen Sie das **Basisfeld** (ein Feld unter Zeilen oder Spalten) und das **Basiselement** (eines seiner Elemente oder das vorherige bzw. nächste). Wählen Sie etwa Monat als Basisfeld und Jan als Basiselement, zeigt Februar, um wie viel er über oder unter Januar liegt. Das Basiselement selbst bleibt bei einer Differenz leer und ist bei **% von** 100 %.
- **Laufende Summe in**: Jede Zelle addiert die Zellen davor entlang des Basisfeldes.
- **Rang vom Kleinsten zum Größten** und **Rang vom Größten zum Kleinsten**: Jede Zelle zeigt ihren Platz, 1, 2, 3 und so weiter, unter den Zellen des Basisfeldes in derselben Zeile oder Spalte. Rang 1 ist die kleinste bzw. die größte Zahl.
- **% der übergeordneten Zeilensumme** und **% der übergeordneten Spaltensumme**: Jede Zelle zeigt, welchen Teil ihres übergeordneten Elements sie bildet. Das übergeordnete Element eines Elements ist das Element eine Ebene darüber, etwa das Jahr, das einen Monat enthält. Ein Element ohne übergeordnetes Element wird als Teil des Gesamtergebnisses angezeigt.

**Zahlenformat** nimmt einen Formatcode, etwa `0,00`, `#.##0` oder `0,0%`. Lassen Sie das Feld leer, bleibt das Format der Zellen erhalten. Ein als Anteil angezeigter Wert erhält `0,00%`, sofern Sie kein Format wählen. Die Zellen des Berichts übernehmen das Format sofort. **Rückgängig** nimmt es mit den Zahlen zurück.

## Feldeinstellungen

Wählen Sie ein Feld im Bereich **Filter**, **Spalten** oder **Zeilen** und wählen Sie auf der Registerkarte **Pivot-Tabelle** **Feldeinstellungen** (oder machen Sie einen Doppelklick darauf).

- **Benutzerdefinierter Name** ändert den Namen, den der Bericht für das Feld zeigt.
- **Teilergebnisse**: **Automatisch** zeigt eine Summe für jede Gruppe des Feldes, **Keine** zeigt keine.
- **Elementbeschriftungen anzeigen in**: Kompaktform, Gliederungsform oder tabellarische Form, wie beim Berichtslayout.
- **Nach jedem Element eine Leerzeile einfügen** setzt nach jeder Gruppe eine leere Zeile.
- **Elementbeschriftungen wiederholen** zeigt den Namen eines äußeren Elements in jeder Zeile seiner Gruppe (Gliederungs- und tabellarische Form).
- **Sortieren**: Die Reihenfolge der Elemente beibehalten (manuell) oder nach den Beschriftungen von A bis Z bzw. von Z bis A sortieren. **Vom Kleinsten zum Größten nach einem Wert** und **Vom Größten zum Kleinsten nach einem Wert** sortieren die Elemente nach den Zahlen eines Wertfeldes. Der Bericht behält die Sortierung bei, wenn sich die Daten ändern.
- **Filtern** blendet Elemente anhand ihrer Beschriftungen (beginnt mit, endet mit, enthält, ist gleich) oder anhand eines Werts (größer als, kleiner als, zwischen und so weiter) aus oder zeigt nur die obersten oder untersten Elemente nach einem Wert. Der Filter wird berechnet, wenn Sie OK wählen. Er blendet die Elemente aus, die er ausschließt; die Kontrollkästchen darunter zeigen, welche das sind, und Sie können ein Element wieder einblenden, indem Sie es aktivieren.
- **Diese Elemente anzeigen** ist eine Liste der Elemente des Feldes mit je einem Kontrollkästchen. Deaktivieren Sie ein Kästchen, wird das Element ausgeblendet, und die Summen lassen es aus.

## Datumsangaben und Zahlen gruppieren

Wählen Sie ein Feld mit Datumsangaben oder Zahlen unter **Zeilen** oder **Spalten** und wählen Sie auf der Registerkarte **Pivot-Tabelle** **Feld gruppieren**. Gruppen werden aus den Daten gebildet; die Spalte darf daher nur Zahlen oder Datumsangaben enthalten, ohne Text und ohne leere Zellen.

- **Datumsangaben**: Aktivieren Sie, wonach gruppiert werden soll: **Sekunden**, **Minuten**, **Stunden**, **Tage**, **Monate**, **Quartale** oder **Jahre**. Der feinste aktivierte Teil bleibt im Feld. Für jeden gröberen Teil fügt JeffCrunch ein Feld hinzu, nach ihm benannt (etwa **Jahre**), und setzt es vor das Datumsfeld an dieselbe Stelle. **Beginnend bei** und **Endend bei** sind das erste und das letzte Datum; lassen Sie sie unverändert, um das früheste und späteste Datum der Daten zu verwenden. Datumsangaben vor dem Beginn oder nach dem Ende kommen in zwei zusätzliche Gruppen, die mit `<` und `>` beginnen.
- **Zahlen**: **Beginnend bei**, **Endend bei** und **Schrittweite** bilden Gruppen wie 1–10, 11–20 und so weiter.

**Gruppierung aufheben** entfernt die Gruppen und die Felder, die für sie hinzugefügt wurden. Aktualisieren bildet die Gruppen mit den neuen Daten erneut. Sind zwei Pivot-Tabellen aus denselben Daten erstellt, lassen sich keine Gruppen bilden, weil eine Gruppe ein Teil der gemeinsamen Daten ist.

## Berechnete Felder

Ein berechnetes Feld ist ein Feld, das Sie aus einer Formel erstellen. Es verwendet andere Felder der Liste. Ein Bonus von einem Zehntel des Betrags ist zum Beispiel `=Betrag*0,1`.

Wählen Sie auf der Registerkarte **Pivot-Tabelle** **Berechnetes Feld**. Geben Sie einen Namen und eine Formel ein. Schreiben Sie den Namen eines Feldes in die Formel oder doppelklicken Sie ihn in der Liste **Felder**, um ihn dort einzufügen. Setzen Sie einen Namen mit Leerzeichen in einfache Anführungszeichen, wie in `='Stückpreis'*Menge`. Sie können Zahlen, `+ - * / ^ %`, Vergleiche und einige Funktionen verwenden, etwa `WENN`, `RUNDEN`, `SUMME`, `MIN`, `MAX`, `MITTELWERT` und `ABS`.

Wählen Sie **Hinzufügen**. Das neue Feld wird in den Bereich **Werte** gelegt. Es erscheint auch in der Feldliste, wo Sie es wie jedes andere Feld aktivieren oder deaktivieren können. Es kann nicht in Zeilen, Spalten oder Filter gelegt werden.

Ein berechnetes Feld wird in jeder Zelle des Berichts berechnet. Der Name eines Feldes steht für die Summe dieses Feldes in der Zelle, daher quadriert `=Betrag*Betrag` die Summe der Zelle. Es quadriert nicht jede Zeile und addiert die Ergebnisse. Ein Gesamtergebnis verwendet die Summen der ganzen Liste.

**Formeln auflisten** (neben **Berechnetes Feld**) erstellt ein neues Blatt, das jedes berechnete Feld und seine Formel nennt sowie jedes berechnete Element mit seiner Formel, seinem Feld und seiner Berechnungsreihenfolge. **Rückgängig** entfernt die Zellen, ein weiteres **Rückgängig** entfernt das Blatt.

Um ein Feld zu ändern, wählen Sie seinen Namen im Feld **Name**. Seine Formel wird angezeigt. Ändern Sie sie und wählen Sie **Ändern**. **Löschen** entfernt das Feld und seinen Wert. Jeder Schritt ist ein Schritt von **Rückgängig**. Ein berechnetes Feld wird mit der Datei gespeichert und bleibt beim Aktualisieren des Berichts erhalten. Zwei Pivot-Tabellen aus denselben Daten können kein gemeinsames berechnetes Feld haben, weil es ein Teil der gemeinsamen Daten ist.

## Berechnete Elemente

Ein berechnetes Element ist ein Element, das Sie aus anderen Elementen desselben Feldes bilden. Das Feld Region hat zum Beispiel die Elemente Ost und West. Ein neues Element mit dem Namen Beide kann `=Ost+West` sein.

Klicken Sie auf eine Zelle der Pivot-Tabelle und wählen Sie auf der Registerkarte **Pivot-Tabelle** **Berechnetes Element**. Wählen Sie das **Feld**. Es muss in den Zeilen oder den Spalten stehen. Geben Sie einen **Namen** und eine **Formel** ein. Schreiben Sie den Namen eines Elements in die Formel oder doppelklicken Sie ihn in der Liste **Elemente**, um ihn dort einzufügen. Setzen Sie einen Namen mit Leerzeichen in einfache Anführungszeichen, wie in `='Großer Ost'+West`. Sie können Zahlen, `+ - * / ^ %` und Klammern verwenden.

Das neue Element erhält eine Zeile im Bericht. In jeder Spalte zeigt es die Formel, berechnet aus den Zeilen der Elemente, die sie nennt. Das neue Element zählt in den Summen mit. Eine Summe wie das Gesamtergebnis oder ein Teilergebnis addiert die Zeile des neuen Elements zu den Zeilen der anderen Elemente. Bei Ost mit 35, West mit 14 und Beide (Ost plus West) mit 49 ist das Gesamtergebnis also 98. Ist ein Element, das die Formel nennt, ausgeblendet, zeigt die Zelle **#BEZUG!**. Nennt die Formel ein Element, das nicht vorhanden ist, zeigt die Zelle **#NAME?**.

Um ein Element zu ändern, wählen Sie seinen Namen im Feld **Name**. Seine Formel wird angezeigt. Ändern Sie sie und wählen Sie **Ändern**. **Löschen** entfernt das Element und seine Zeile. Jeder Schritt ist ein Schritt von **Rückgängig**. Ein berechnetes Element wird mit der Datei gespeichert und bleibt beim Aktualisieren des Berichts erhalten. Zwei Pivot-Tabellen aus denselben Daten können kein gemeinsames berechnetes Element haben, weil es ein Teil der gemeinsamen Daten ist.

### Berechnungsreihenfolge

Manchmal hat eine Zelle zwei berechnete Elemente. Eines steht in ihrer Zeile, das andere in ihrer Spalte. Die Reihenfolge, in der sie berechnet werden, kann das Ergebnis verändern. Angenommen, das Zeilenelement ist `=Ost-West` und das Spaltenelement `=Jan+1`. In einer Reihenfolge ergibt die Zelle (Ost - West) + 1. In der anderen ergibt sie (Ost + 1) - (West + 1), also eine andere Zahl.

**Berechnungsreihenfolge** auf der Registerkarte **Pivot-Tabelle** listet die berechneten Elemente in der Reihenfolge auf, in der sie berechnet werden. Das Element weiter unten in der Liste wird zuletzt berechnet. Wählen Sie ein Element und klicken Sie auf **Nach oben verschieben** oder **Nach unten verschieben**. Die Reihenfolge wird mit der Datei als Reihenfolge der Elemente gespeichert, und andere Programme lesen sie genauso. **Formeln auflisten** zeigt den Platz jedes Elements darin.

## Die Zeilen hinter einem Wert anzeigen

Machen Sie einen Doppelklick auf einen Wert der Pivot-Tabelle oder wählen Sie auf der Registerkarte **Pivot-Tabelle** **Details anzeigen**. JeffCrunch erstellt ein neues Blatt, benannt Detail 1, 2 und so weiter, mit den Zeilen der Liste, aus denen die Zahl besteht. Die Feldnamen stehen in der ersten Zeile. F2 bearbeitet die Zelle weiterhin, sofern sie sich bearbeiten lässt. **Rückgängig** entfernt die Zeilen, ein weiteres **Rückgängig** entfernt das Blatt.

## Erweitern und reduzieren

Ein Feld, dessen Elemente andere darunter haben, kann die Zeilen unter seinen Elementen ein- oder ausblenden. **Gesamtes Feld erweitern** und **Gesamtes Feld reduzieren** tun das für jedes Element des Feldes, das Sie im Bereich ausgewählt haben.

## Pivot-Tabellen-Optionen

**Optionen** auf der Registerkarte **Pivot-Tabelle** öffnet ein Feld mit den Einstellungen der Tabelle.

- **Name** ist der Name der Pivot-Tabelle. Keine andere Pivot-Tabelle der Arbeitsmappe darf ihn tragen.
- **Für Fehlerwerte anzeigen** und **Für leere Zellen anzeigen** setzen einen eigenen Text in diese Zellen.
- **Zellen mit Beschriftungen verbinden und zentrieren**, **Spaltenbreiten beim Aktualisieren der Tabelle anpassen** und **Formatierung der Zellen beim Aktualisieren der Tabelle beibehalten** werden mit der Tabelle gespeichert.
- **Gesamtergebnisse für Zeilen anzeigen** und **für Spalten anzeigen** entsprechen den Optionen für Gesamtergebnisse.
- **Daten beim Öffnen der Datei aktualisieren** liest die Zellen bei jedem Öffnen der Arbeitsmappe erneut. Es ist wie jede Aktualisierung ein Schritt von Rückgängig.

## Format: Kopfzeilen, Bänder und Galerie

Die **Formatoptionen** auf der Registerkarte **Pivot-Tabelle** schalten die Kopfzeile, die erste Spalte (Zeilenköpfe) und die Bänder für Zeilen und Spalten ein oder aus. **Formate** enthält eine Galerie mit Looks, und **Format löschen** nimmt das Aussehen wieder weg. Diese Looks werden genauso gezeichnet wie die Looks von Tabellen. **Leerzeilen** und **Beschriftungen wiederholen** legen die Leerzeile und die wiederholten Beschriftungen für alle Felder der Zeilen auf einmal fest.

## Gestaltung: Teilergebnisse, Gesamtergebnisse und Layout

- **Teilergebnisse** blendet die Summe jeder Gruppe ein oder aus, oben oder unten in der Gruppe. Stehen mehrere Felder unter Zeilen, ist die Summe jedes äußeren Feldes ein Teilergebnis.
- **Gesamtergebnisse** hat vier Möglichkeiten: aus für Zeilen und Spalten, ein für beide, nur für Zeilen (eine Spalte mit Summen rechts, eine für jede Zeile) und nur für Spalten (eine Zeile mit Summen unten).
- **Berichtslayout** ist die Form der Beschriftungen. In der **Kompaktform** teilen sich alle Felder der Zeilen eine Spalte, und eine neue Gruppe wird ein Stück weiter rechts angezeigt. In der **Gliederungsform** hat jedes Feld seine eigene Spalte, und jede Gruppe hat eine eigene Zeile über ihren Elementen. In der **tabellarischen Form** hat jedes Feld seine eigene Spalte, der Name der Gruppe steht in ihrer ersten Zeile, und das Teilergebnis steht unter der Gruppe.

## Dieselbe Liste, ein Filter

Verschieben Sie **Monat** von **Spalten** nach **Filter**. Der Bericht verliert seine Spalten, und über ihm erscheint eine Zeile mit **Monat** und **(Alle)**. Die Zahlen sind nun die Summe jeder Region über alle Monate.

## Pivot-Diagramm

Klicken Sie auf eine Zelle einer Pivot-Tabelle und wählen Sie **Einfügen** und dann **Pivot-Diagramm**. JeffCrunch erstellt ein Säulendiagramm der Werte der Tabelle. Die Gesamtergebnisse bleiben weg. Das Diagramm ist in der Datei als Diagramm der Pivot-Tabelle gekennzeichnet. Es liest die Zellen der Tabelle, daher ändern sich seine Zahlen, wenn Sie die Tabelle aktualisieren oder ihr Layout ändern. Bekommt die Tabelle mehr Zeilen oder Spalten, erstellen Sie das Diagramm neu, denn es behält die Zellen, aus denen es entstanden ist. Ein Pivot-Diagramm aus einer Datei wird so angezeigt, wie es gespeichert wurde.

## Datenschnitte und Zeitachsen

Ein Datenschnitt ist eine Gruppe von Schaltflächen, die eine Pivot-Tabelle filtert, und eine Zeitachse ist ein Schieberegler, der dasselbe für Datumsangaben tut.

Klicken Sie auf eine Zelle einer Pivot-Tabelle und dann auf der Registerkarte Pivot-Tabelle auf **Datenschnitte**. Der Bereich Datenschnitte öffnet sich und listet die Datenschnitte und Zeitachsen der Arbeitsmappe auf. Ein Datenschnitt hat eine Schaltfläche für jedes Element seines Feldes. Die blauen Schaltflächen sind die Elemente, die die Tabelle zeigt.

Klicken Sie auf eine Schaltfläche, um nur dieses Element anzuzeigen. Klicken Sie noch einmal, um alle Elemente anzuzeigen. Halten Sie **Strg** gedrückt und klicken Sie, um ein Element zu den angezeigten hinzuzufügen oder eines wegzunehmen. Jeder Klick ist ein Schritt von Rückgängig, und Rückgängig stellt die Tabelle wieder her. Beim Speichern behält die Datei die Auswahl des Datenschnitts.

Ein Datenschnitt, der mit der Datei kam, wird außerdem über den Zellen gezeichnet, dort wo die Datei ihn platziert. Er zeigt seine Beschriftung und für jedes Element eine Schaltfläche. Die blauen Schaltflächen sind die Elemente, die die Tabelle zeigt. Klicken Sie auf eine Schaltfläche, um nur dieses Element anzuzeigen; halten Sie **Strg** gedrückt und klicken Sie, um ein Element hinzuzufügen oder wegzunehmen; klicken Sie auf den Trichter oben rechts, um wieder alle Elemente anzuzeigen. Ein Klick ist ein Schritt von Rückgängig. Wird die Tabelle auf andere Weise gefiltert oder nehmen Sie Rückgängig, folgen die Schaltflächen dem. Ist ein Datenschnitt zu klein, um alle Schaltflächen zu zeigen, erscheint an seiner rechten Seite eine Bildlaufleiste: Drehen Sie das Mausrad über dem Datenschnitt, klicken Sie oberhalb oder unterhalb des Schiebers oder ziehen Sie ihn, um den Rest zu erreichen. Halten Sie **Umschalt** gedrückt und klicken Sie auf eine zweite Schaltfläche, um den ganzen Bereich von der ersten angeklickten bis zu dieser zu wählen; halten Sie **Umschalt** und **Strg** gedrückt, um den Bereich zu den bereits gewählten Elementen hinzuzufügen. Ein gedruckter Datenschnitt kann nicht scrollen; er druckt die Schaltflächen, die hineinpassen, und seine letzte Zeile sagt, wie viele weitere Elemente es gibt. Ein Datenschnitt, der eine Tabelle statt einer Pivot-Tabelle filtert, oder dessen Pivot-Tabelle nicht in der Datei liegt, wird mit seiner Beschriftung und einem Satz gezeichnet, der sagt, dass JeffCrunch ihn noch nicht verwenden kann; er bleibt in der Datei, wie er war. Eine Arbeitsmappe, die nur zum Lesen geöffnet ist, und ein Blatt, das gegen Änderungen an Pivot-Tabellen geschützt ist, lassen einen Klick die Tabelle nicht filtern. Ein Datenschnitt wird mit dem Blatt gedruckt, sofern die Datei nichts anderes sagt. Ein Klick auf eine Schaltfläche filtert; ein Klick auf seine Beschriftung oder seinen Rand wählt den Datenschnitt als Objekt aus, wie ein Bild. Ein ausgewählter Datenschnitt hat Griffe: Ziehen Sie ihn, um ihn zu verschieben, ziehen Sie an einem Griff, um seine Größe zu ändern, oder drücken Sie eine Pfeiltaste, um ihn zu verschieben. Halten Sie **Strg** oder **Umschalt** gedrückt und klicken Sie auf die Beschriftung, um ihn zusammen mit anderen Objekten auszuwählen. Klicken Sie mit der rechten Maustaste auf einen Datenschnitt, um ein Menü mit **Löschen** und dem Bereich **Datenschnitte** zu öffnen. Drücken Sie **Entf**, um einen ausgewählten Datenschnitt zu entfernen: Die Datei hat dann keinen Datenschnitt mehr, und der Filter, den er auf die Pivot-Tabelle gelegt hat, bleibt, bis Sie ihn ändern. Verschieben, Größe ändern und Löschen sind jeweils ein Schritt von Rückgängig; eine Arbeitsmappe, die nur zum Lesen geöffnet ist, oder ein Blatt, das gegen Änderungen an Objekten geschützt ist, erlaubt sie nicht.

Um einen Datenschnitt mit der Tastatur zu bedienen, drücken Sie **F6**, um zum ersten Datenschnitt des Blatts zu gelangen (**Umschalt+F6** zum letzten). Dann bewegen Sie sich mit den Pfeiltasten, **Pos1**, **Ende**, **Bild auf** und **Bild ab** zwischen seinen Schaltflächen; **Leertaste** oder **Eingabe** wählt die Schaltfläche, **Strg+Leertaste** nimmt sie zu den gewählten Elementen hinzu oder wieder weg, **Umschalt+Leertaste** wählt den Bereich ab der zuletzt gewählten Schaltfläche, und **Strg+Alt+C** zeigt wieder alle Elemente. Drücken Sie **Esc**, um die Schaltflächen loszulassen (dann bewegen die Pfeiltasten den Datenschnitt, und **Entf** entfernt ihn; solange Sie sich zwischen den Schaltflächen befinden, tut **Entf** nichts), und **Esc** noch einmal, um zu den Zellen zurückzukehren. **F6** geht zum nächsten Datenschnitt, und nach dem letzten zurück zu den Zellen.

**Berichtsverbindungen** zeigt, welche Pivot-Tabellen ein Datenschnitt filtert. Eine Zeitachse zeigt den Zeitraum, den sie gewählt hat. JeffCrunch zeichnet eine Zeitachse derzeit weder über die Zellen noch ändert sie sie. Beide bleiben in der Datei so, wie sie gespeichert wurden.

## Grenzen

Eine Pivot-Tabelle kann bis zu 2.000 Felder haben, eine Liste bis zu fünf Millionen Zeilen und ein Bericht bis zu vier Millionen Zellen. Eine Datei, die darüber hinausgeht, wird so angezeigt, wie sie gespeichert wurde, und lässt sich nicht ändern. Das erneute Lesen von hunderttausend Zeilen mit zwanzig Spalten und das Berechnen des Berichts dauerte auf dem Computer, auf dem dies gemessen wurde, etwa eine halbe Sekunde; ein langsamerer Computer braucht länger.
