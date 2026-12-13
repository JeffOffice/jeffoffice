# Zellen bearbeiten

<!-- keywords: erweiterte Bearbeitungsleiste, große Bearbeitungsleiste, mehrere Zeilen, Strg+Umschalt+U, Symbol, Symbolschriftart, Sonderzeichen, Tastenkürzel für ein Symbol, AutoKorrektur, typografische Anführungszeichen, Gedankenstrich, Bruch, Link, Adresse, fetter Text, Teil einer Zelle, Rich Text, Teil eines Textes formatieren, Wort färben, Eingabe, eingeben, Zelle, Eingabe, Bearbeitungsleiste, F2, Doppelklick, Tab, Esc, abbrechen, rückgängig, wiederholen, löschen, leeren, Prozent, Währung, Geld, Datum, Uhrzeit, Zahl, Text, Apostroph, Formel, Gleichheitszeichen, ersetzen, Grenze, Zeichen -->

Um einen Inhalt in eine Zelle einzugeben, markieren Sie die Zelle und beginnen Sie zu tippen. Was Sie eingeben, ersetzt den bisherigen Inhalt der Zelle. Drücken Sie **Eingabe**, um die Eingabe zu übernehmen, oder **Esc**, um sie zu verwerfen. Die Zelle bleibt dann so, wie sie vorher war.

## Drei Möglichkeiten, die Eingabe zu beginnen

- **Direkt in die Zelle tippen.** Markieren Sie eine Zelle und tippen Sie los. Das erste Zeichen beginnt die Eingabe, und die Zelle zeigt den Text an, während Sie ihn schreiben.
- **Den Inhalt der Zelle bearbeiten.** Drücken Sie **F2** oder doppelklicken Sie auf die Zelle. Die Zelle öffnet sich mit ihrem Inhalt, und die Einfügemarke steht am Ende. Mit den Pfeiltasten bewegen Sie sich im Text.
- **In der Bearbeitungsleiste schreiben.** Klicken Sie in die Bearbeitungsleiste neben dem Namenfeld und geben Sie dort ein. Auch dann zeigt die Zelle an, was Sie eingeben.

Die Bearbeitungsleiste hat eine Zeile. Für eine lange Formel oder eine Zelle mit mehreren Textzeilen vergrößern Sie sie: Drücken Sie **Strg+Umschalt+U**, klicken Sie auf den Pfeil am rechten Ende der Leiste oder wählen Sie auf der Registerkarte **Ansicht** in der Gruppe **Anzeigen** den Befehl **Bearbeitungsleiste erweitern**. Anstelle der Leiste erscheint dann ein Feld mit vier Zeilen. Es zeigt dieselbe Eingabe, Sie können also in beiden schreiben, und es folgt der Zelle, die Sie markieren. Im Feld übernimmt **Eingabe** die Eingabe, **Alt+Eingabe** beginnt eine neue Zeile, und **Esc** verwirft die Eingabe, wie in der Leiste. Drücken Sie **Strg+Umschalt+U** erneut oder klicken Sie auf den Pfeil, um wieder zu einer Zeile zurückzukehren. JeffCrunch merkt sich Ihre Wahl für den nächsten Start. Das Feld färbt die Zellbezüge in einer Formel nicht ein, wie es die einzeilige Leiste tut.

Wenn Sie direkt in eine Zelle tippen, beendet eine Pfeiltaste die Eingabe und verschiebt die Markierung. Wenn Sie den Inhalt der Zelle bearbeiten, bewegen die Pfeiltasten die Einfügemarke im Text. Mit **F2** wechseln Sie zwischen beiden Verhalten.

## Eingabe abschließen

| Tasten | Wirkung |
| --- | --- |
| Eingabe | Eingabe übernehmen und nach unten wechseln (oder wohin **Datei > Optionen > Bearbeiten** es festlegt) |
| Umschalt+Eingabe | Eingabe übernehmen und in die andere Richtung wechseln |
| Strg+Eingabe | Eingabe in alle markierten Zellen schreiben und an der Stelle bleiben |
| Tab | Eingabe übernehmen und nach rechts wechseln |
| Umschalt+Tab | Eingabe übernehmen und nach links wechseln |
| Pfeiltasten | Eingabe übernehmen und eine Zelle weiterwechseln (nur, wenn Sie direkt in die Zelle getippt haben) |
| Esc | Eingabe verwerfen |
| Alt+Eingabe | Eine neue Zeile innerhalb der Zelle beginnen |
| Strg+; | Heutiges Datum einfügen (in der Eingabe, wenn Sie gerade eine schreiben) |
| Strg+Umschalt+; | Aktuelle Uhrzeit einfügen |
| Alt+Pfeil nach unten | Wörter auflisten, die schon in der Spalte stehen, und eines auswählen |

**Strg+Eingabe** schreibt bei mehreren markierten Zellen Ihre Eingabe in alle. Eine Formel wird für die Zelle geschrieben, in der Sie tippen; in den übrigen Zellen verhält sie sich so, als wäre sie dorthin kopiert worden: Wenn Sie **=A1** eingeben, während der Bereich E6:F7 markiert ist, steht in F7 **=B2**. Dieser Vorgang ist ein Schritt für **Rückgängig**.

**Alt+Pfeil nach unten** listet in einer Zelle die Wörter der Zellen darüber und darunter auf, jedes einmal und in der Reihenfolge, in der sie stehen. Dabei zählen nur Zellen, die nicht durch eine leere Zelle getrennt sind. Wenn Sie eines auswählen, wird es eingetippt. Hat eine Zelle eine eigene Liste, zeigt **Alt+Pfeil nach unten** diese Liste.

Unter **Datei > Optionen > Bearbeiten** legen Sie fest, ob **Eingabe** nach unten, nach rechts, nach oben oder nach links wechselt oder die Markierung stehen lässt.

Wenn Sie mit **Tab** nacheinander mehrere Zellen in einer Zeile füllen und dann **Eingabe** drücken, springt die Markierung in die nächste Zeile, und zwar in die Spalte, in der Sie begonnen haben. Wenn Sie vorher einen Zellbereich markieren, bewegen sich **Eingabe** und **Tab** innerhalb dieses Bereichs.

## AutoKorrektur während der Eingabe

Wenn Sie nach einem Wort ein Leerzeichen oder ein Satzzeichen wie einen Punkt eingeben, kann JeffCrunch das Wort während der Eingabe korrigieren. Die Korrektur betrifft typische Tippfehler (etwa „teh“ statt „the“), zwei große Anfangsbuchstaben am Wortanfang, einen kleinen Anfangsbuchstaben am Satzanfang oder bei einem Wochentag sowie gerade Anführungszeichen (sie werden zu typografischen). Außerdem werden zwei Bindestriche zwischen Wörtern zu einem Gedankenstrich, und 1/2, 1/4 und 3/4 werden zu ½, ¼ und ¾, wenn die Eingabe Wörter enthält. Eine Zahl wie 1/2, die allein eingegeben wird, bleibt wie gewohnt ein Datum oder ein Bruch.

Jede Korrektur ist ein eigener Schritt. Drücken Sie direkt nach einer Korrektur **Strg+Z**, um nur diese Korrektur zurückzunehmen und Ihre Eingabe zu behalten. In einer Formel wird nichts verändert: Eine Eingabe, die mit einem Gleichheitszeichen beginnt oder mit einem Plus- oder Minuszeichen gefolgt von einer Formel, bleibt so, wie Sie sie eingegeben haben. Eine Webadresse (etwa https://example.org) oder eine E-Mail-Adresse, die die ganze Eingabe bildet, wird beim Abschluss der Eingabe zu einem Link in der Zelle, sofern **Webadressen beim Eingeben automatisch in Links umwandeln** aktiviert ist.

Diese Optionen schalten Sie unter **Datei > Optionen > Dokumentprüfung** ein oder aus. Ein falsch geschriebenes Wort wird schon während der Eingabe markiert: siehe [Rechtschreibung](notes-links).

## Einen Teil des Textes formatieren

Einzelne Wörter in einer Zelle können anders aussehen als der Rest, zum Beispiel fett oder rot.

1. Drücken Sie F2, um die Zelle zu bearbeiten (oder doppelklicken Sie darauf).
2. Markieren Sie die Wörter, die Sie ändern möchten, mit Umschalt und den Pfeiltasten oder mit der Maus.
3. Verwenden Sie auf der Registerkarte **Start** die Befehle **Fett**, **Kursiv**, **Unterstreichen**, **Durchgestrichen**, **Schriftart**, **Schriftgrad** oder **Schriftfarbe** oder die Tasten Strg+B, Strg+I und Strg+U.
4. Drücken Sie die Eingabetaste.

Nur die markierten Wörter ändern sich. Der übrige Teil der Zelle behält das eigene Aussehen der Zelle. Während Sie bearbeiten, zeigen die Zelle, die Bearbeitungsleiste und die erweiterte Bearbeitungsleiste jeden Teil in seinem eigenen Aussehen. Eine Formel und eine Eingabe mit mehr als 20.000 Zeichen zeigen ihr Aussehen erst, wenn Sie **Eingabe** drücken. Wenn Sie später Wörter ergänzen oder löschen, wandert die Formatierung mit den Wörtern mit. Wählen Sie eine Schriftart oder einen Schriftgrad, ohne dass Wörter markiert sind, so ändert sich wie immer die ganze Zelle.

## Die Minisymbolleiste

Eine kleine Leiste mit den am häufigsten gebrauchten Formatierungen erscheint dort, wo Sie arbeiten, sodass Sie nicht zum Menüband hinaufgehen müssen. Sie nimmt Ihnen nie die Tastatur weg: Was Sie gerade eingegeben haben, bleibt an seiner Stelle.

- **Markierter Text in einer Zelle:** Markieren Sie beim Bearbeiten einer Zelle mit der Maus Wörter, und die Leiste erscheint darüber. Sie enthält die Felder **Schriftart** und **Schriftgrad** sowie **Fett**, **Kursiv**, **Unterstreichen**, **Schriftgrad vergrößern**, **Schriftgrad verkleinern** und **Schriftfarbe**. Sie ändern nur die markierten Wörter, wie auf dem Menüband.
- **Markierte Zellen:** Klicken Sie mit der rechten Maustaste auf die Zellen, dann steht die Leiste oben im Kontextmenü. Sie enthält außerdem **Füllfarbe**, **Rahmen**, **Währung**, **Prozentformat**, **Tausendertrennzeichen**, **Dezimalstelle hinzufügen**, **Dezimalstelle entfernen**, **Verbinden und zentrieren** und **Formatierung übertragen**. Es sind die Befehle des Menübands, und jeder davon ist ein einzelner Schritt, den Sie rückgängig machen können.

Die Leiste über markiertem Text verblasst, wenn Sie den Zeiger davon wegbewegen, und verschwindet, wenn er weit entfernt ist. Sie verschwindet auch, wenn Sie tippen, Esc drücken oder scrollen. Um die Leiste abzuschalten, deaktivieren Sie unter **Datei > Optionen** auf der Seite **Allgemein** die Option **Minisymbolleiste bei Auswahl anzeigen**; die übrigen JeffOffice-Apps übernehmen diese Einstellung ebenfalls. Die Schaltfläche Schnellanalyse, die unter einem markierten Bereich erscheint, gibt es in dieser Version nicht.

Zellen, die Formatierungen innerhalb des Textes aus einem anderen Programm enthalten, zeigen sie an, behalten sie und speichern sie wieder. Eine Zelle, die Sie ändern, behält ihre Formatierung. Eine Formatierung innerhalb eines Textes gilt für den Text, nicht für Zahlen oder Formeln. Eine Kopie, die als ältere .xls-Datei oder als .ods gespeichert wird, behält die Wörter, und beim Speichern erscheint ein Hinweis, dass die Formatierung innerhalb der Wörter nicht erhalten bleibt.

## Was Sie eingeben, wird zu

JeffCrunch liest Ihre Eingabe so, wie es die Einstellungen Ihres Computers vorgeben. Das Dezimaltrennzeichen, das Tausendertrennzeichen, das Währungszeichen und die Reihenfolge von Tag und Monat in einem Datum stammen aus diesen Einstellungen. Eine Zahl, die Sie in eine Zelle ohne eigenes Format eingeben, erhält ein Format, das sie so anzeigt, wie Sie sie eingegeben haben.

| Sie geben ein | Die Zelle enthält | Und zeigt |
| --- | --- | --- |
| 1234,5 | die Zahl 1234,5 | 1234,5 |
| 5% | die Zahl 0,05 | 5% |
| 12,50 € | die Zahl 12,5 | 12,50 € |
| 1 1/2 | die Zahl 1,5 | 1 1/2 |
| 4.3.2025 | das Datum als Anzahl der Tage | 04.03.2025 |
| 22:30 | die Uhrzeit als Teil eines Tages | 22:30 |
| WAHR | der logische Wert „wahr“ | WAHR |
| #NV | der Fehler #NV | #NV |
| =B2*2 | eine Formel | das Ergebnis der Formel |
| alles andere | Text | der Text |

Eine Zelle, die bereits ein eigenes Format hat, etwa Prozent oder Datum, behält es. Eine Zelle mit dem Format **Text** speichert alles, was Sie eingeben, als Text, außer einer Formel.

Wenn Sie etwas, das wie eine Zahl aussieht, als Text speichern möchten, etwa einen Code **007**, geben Sie zuerst einen Apostroph ein: **'007**. Der Apostroph gehört nicht zum Text. Beim Bearbeiten der Zelle sehen Sie ihn wieder.

## Formeln

Eine Formel beginnt mit einem Gleichheitszeichen. Zum Beispiel verdoppelt **=B2*2** die Zahl in B2. Namen von Funktionen können Sie groß oder klein schreiben; JeffCrunch schreibt sie groß.

Die Namen der Funktionen sind immer die englischen, in jeder Sprache: Geben Sie **SUM** ein, nicht den Namen, den Ihre Sprache dafür verwendet. Die Zeichen dazwischen richten sich nach den Einstellungen Ihres Computers. Ist das Dezimaltrennzeichen ein Komma, wie im Deutschen und Französischen, trennen Sie die Argumente einer Funktion durch ein Semikolon und schreiben in einer Zahl ein Komma: **=SUM(A1;A2)*0,5**. Die Bearbeitungsleiste und **F2** zeigen Formeln ebenso an. Ist das Dezimaltrennzeichen ein Punkt, trennen Sie die Argumente durch ein Komma: **=SUM(A1,A2)*0.5**. Die Datei speichert die Form, die jedes Programm liest, mit Kommas zwischen den Argumenten und Punkten in Zahlen, damit sie überall gleich aussieht.

Wenn eine Formel einen Fehler hat, etwa eine Klammer, die nie geschlossen wird, nennt JeffCrunch den Fehler. Die Eingabe bleibt, wie Sie sie geschrieben haben, und die Einfügemarke steht nahe der Stelle, damit Sie den Fehler beheben können. Erst wenn die Formel stimmt, wird etwas verändert.

Eine Zelle enthält bis zu 32.767 Zeichen, eine Formel bis zu 8.192. Ist eine Eingabe länger, teilt JeffCrunch Ihnen das mit.

## Zellen leeren

Markieren Sie die Zellen und drücken Sie **Entf**. Das leert ihren Inhalt und behält ihre Formate; es ist ein Schritt, den Sie rückgängig machen können. JeffCrunch leert höchstens 100.000 Zellen auf einmal.

Auf der Registerkarte **Start** hat die Schaltfläche **Löschen** ein Menü. **Alles löschen** leert die Zellen samt Formaten, Notizen, Kommentaren (den Verläufen mit Antworten) und Links. Ein Kommentarverlauf mit mehr als 500 Kommentaren bleibt erhalten, und JeffCrunch sagt Ihnen das, weil ein Rückgängig Kommentare, die es nicht gelesen hat, nicht wiederherstellen könnte. **Formate löschen** behält den Inhalt der Zellen und setzt das Standardformat zurück. **Inhalte löschen** entspricht **Entf**. **Kommentare und Notizen löschen** entfernt nur die Notizen und Kommentare aus den markierten Zellen. **Hyperlinks löschen** entfernt nur die Links, und die Zellen behalten ihren Text. Ein Befehl ist abgeblendet, wenn die markierten Zellen nichts enthalten, was er entfernen könnte.

## Rückgängig und Wiederholen

**Strg+Z** macht die letzte Änderung rückgängig, und **Strg+Y** holt sie wieder zurück. Beide Befehle finden Sie auch in der Schnellsymbolleiste oben. Jede Eingabe in eine Zelle ist ein Schritt, ebenso jedes Leeren. Rückgängig setzt die Zelle zurück, wie sie war: ihren Wert, ihre Formel, ihr Format und die Formeln, die von ihr abhängen. JeffCrunch merkt sich bis zu 1.000 Schritte, bei Änderungen an sehr vielen Zellen weniger, damit der Arbeitsspeicher nie stark belastet wird.

**Mehrere Schritte auf einmal zurücknehmen.** In der Schnellsymbolleiste hat **Rückgängig** und **Wiederholen** jeweils einen Pfeil daneben. Klicken Sie auf den Pfeil, um die Schritte zu sehen, die neuesten zuerst (bis zu 100 werden aufgelistet). Bewegen Sie den Zeiger in der Liste nach unten, um zu markieren, wie viele Schritte Sie meinen (die Zeile unter der Liste sagt etwa „3 Aktionen rückgängig machen“), und klicken Sie, um sie auszuführen. Wenn Sie den dritten Schritt wählen, werden die ersten drei rückgängig gemacht. Die Schritte bleiben in ihrer Reihenfolge, daher bringt **Wiederholen** sie ebenso in derselben Weise zurück.

## Wiederholen

**F4** wiederholt Ihren letzten Befehl auf den jetzt markierten Zellen. Beispiel: Machen Sie **A1** fett, markieren Sie **C4:C9** und drücken Sie **F4**. Die Zellen in C4:C9 werden fett, in einem Schritt, den Sie rückgängig machen können. Wiederholen funktioniert für Formatierungen, Zellformatvorlagen, das Leeren sowie das Einfügen und Löschen von Zeilen und Spalten. Der Hinweis auf der Schaltfläche oder der Befehl **Wiederholen** nennt, was er tun würde („Fett wiederholen“). **Strg+Y** wiederholt ebenfalls, aber nur, wenn kein Schritt zum Wiederholen vorhanden ist (solange einer vorhanden ist, ist **Strg+Y** Wiederholen). Beim Schreiben einer Formel ändert **F4** weiterhin einen Bezug zwischen relativ und fest, wie bisher. Befehle, die ein Dialogfeld öffnen, und das Schreiben in eine Zelle werden nicht wiederholt.

## Während JeffCrunch die Formeln berechnet

Wenn Sie eine Zelle ändern, berechnet JeffCrunch die Formeln, die davon abhängen, im Hintergrund. Die geänderte Zelle zeigt sofort ihren neuen Inhalt, die übrigen Zellen werden einen Moment später aktualisiert; die Statusleiste zeigt **Berechnung** an, bis sie fertig sind. In der Zwischenzeit können Sie weiter eingeben.

## Was nicht geändert werden kann

- Eine Zelle, die Teil einer **Matrixformel** oder einer Datentabelle ist, lässt sich nicht allein ändern. Um eine Matrixformel zu erstellen, markieren Sie die Zellen, die sie füllen soll, geben die Formel ein und drücken **Strg+Umschalt+Eingabe**. Eine einzige Formel füllt dann alle Zellen, und die Bearbeitungsleiste zeigt sie in geschweiften Klammern, etwa **{=A1:A3*2}**. Zum Ändern markieren Sie eine beliebige Zelle der Matrix, drücken **F2**, ändern die Formel und drücken erneut **Strg+Umschalt+Eingabe**. Zum Löschen markieren Sie alle ihre Zellen und drücken **Entf**. Beides wirkt auf die ganze Matrix und ist ein Schritt für **Rückgängig**. **F2** auf einer beliebigen Zelle einer Matrix öffnet die Formel der Matrix, und ein geschütztes Blatt oder ein Bereich mit Kennwort verweigert den Zugriff oder fragt nach, wie bei jeder anderen Zelle. Das Kopieren einer Matrix oder eines Teils davon und das Ausfüllen aus einer ihrer Zellen liefern die Werte, die sie anzeigt, nicht eine Formel.
- Auf einem **geschützten Blatt** lässt sich eine gesperrte Zelle nicht ändern. Jede Zelle ist gesperrt, sofern die Arbeitsmappe nichts anderes festlegt. JeffCrunch teilt Ihnen mit, wenn Sie es versuchen. Um die Zelle zu ändern, wählen Sie auf der Registerkarte **Überprüfen** den Befehl **Blattschutz aufheben**.
- Die erste Zeile einer **Tabelle** enthält die Namen ihrer Spalten. Geben Sie in einer dieser Zellen einen neuen Namen ein, um die Spalte umzubenennen: Die Formeln, die den alten Namen verwenden, werden angepasst, und die Tabelle in der Datei bleibt gültig. Einen Namen, den bereits eine andere Spalte hat, erhält eine Zahl hinter dem Namen, ein Name darf nicht leer sein, und **Entf** leert diese Zeile nicht.
- Eine Arbeitsmappe, die nicht vollständig gelesen werden konnte, lässt sich nur ansehen, nicht ändern oder speichern.
- Eine Funktion, die JeffCrunch noch nicht kennt, lässt eine neue Formel ohne Wert in der Zelle; die Arbeitsmappe bittet das Programm, das sie öffnet, die Formel zu berechnen.
- Formatieren, Sortieren sowie Suchen und Ersetzen folgen in einer späteren Version. Einfügen und Löschen, Ausschneiden und Einfügen, Ausfüllen sowie die Größe von Zeilen und Spalten finden Sie unter [Zeilen, Spalten und Zellen einfügen und löschen](insert-delete), [Ausschneiden, Kopieren und Einfügen](clipboard), [Zellen ausfüllen und summieren](fill-sum) und [Spaltenbreite und Zeilenhöhe ändern](sizes).

## Ein Symbol einfügen

Klicken Sie auf **Einfügen > Symbole > Symbol**, um das Dialogfeld Symbol zu öffnen. Wählen Sie ein Zeichen und klicken Sie auf **Einfügen**, oder doppelklicken Sie darauf. Es wird an der Einfügemarke der Eingabe eingefügt, die Sie gerade schreiben. Wenn Sie nichts eingeben, öffnet sich die Eingabe der Zelle, und das Symbol wird an deren Ende ergänzt; **Eingabe** setzt es dann in die Zelle. Beispiel: Enthält eine Zelle das Wort *Gesamt*, macht das Eurozeichen daraus *Gesamt€*. Die zuletzt verwendeten Symbole stehen vorne in der Liste.

**Das Zeichen aus einer Schriftart nehmen.** Wählen Sie im Feld **Schriftart** eine Schrift und dann das Zeichen. Das Zeichen wird in einen eigenen Abschnitt in dieser Schrift eingefügt, und der übrige Text der Zelle behält die Schriftart der Zelle. Beispiel: In einer Zelle mit *Gesamt* ergibt ein Häkchen aus einer Symbolschrift *Gesamt✓*, wobei nur das Häkchen in dieser Schrift steht. Mit **(normaler Text)** zeichnet die Schriftart der Zelle das Symbol; fehlt es dort, erscheint ein Kästchen. In einer Formel wird nur das Zeichen eingefügt.

**Sonderzeichen.** Die Registerkarte **Sonderzeichen** listet den geschützten Bindestrich und das geschützte Leerzeichen, den bedingten Trennstrich, den Halbgeviertstrich und den Geviertstrich, den Halbgeviertabstand und den Geviertabstand, die Anführungszeichen sowie den bedingten Zeilenumbruch ohne Breite auf, jeweils mit Namen. Doppelklicken Sie auf eines, um es einzufügen.

**Einem Symbol ein Tastenkürzel geben.** Wählen Sie ein Symbol oder ein Sonderzeichen, klicken Sie auf **Tastenkürzel**, drücken Sie die gewünschten Tasten, etwa **Strg+Alt+Umschalt+J**, und klicken Sie auf **OK**. Diese Tasten fügen dann das Symbol ein, genauso wie das Dialogfeld. Lassen Sie das Feld leer und klicken Sie auf **OK**, um die Tasten zu entfernen. JeffCrunch meldet, wenn ein anderer Befehl diese Tasten bereits hat. Das Symbol wird zu einem Befehl und ist daher auch unter **Datei > Optionen > Anpassen > Tastatur** aufgeführt, wo Sie seine Tasten ändern können (siehe [Tastenkombinationen](keyboard)).

## Neue Arbeitsmappen

Unter **Datei > Optionen > Neue Arbeitsmappen** legen Sie Schriftart, Schriftgrad und Anzahl der Blätter fest, mit denen jede neue Arbeitsmappe beginnt. Bereits vorhandene Arbeitsmappen werden dadurch nicht verändert.
