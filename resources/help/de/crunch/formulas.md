# Wie Formeln angezeigt und berechnet werden
<!-- keywords: Überlauf, überlaufend, #ÜBERLAUF!, dynamische Matrix, Überlaufbereich, Spill, A1#, nächster Fehler, vorheriger Fehler, Fehler durchgehen, Fehler nachverfolgen, vor dem Speichern berechnen, Formel, Formeln, berechnen, Berechnung, neu berechnen, Funktion, Funktionen, Wert, Ergebnis, gespeichert, F9, zirkulär, Zirkelbezug, Formeln anzeigen, Bearbeitungsleiste, Fehler, zeigen, Zelle anklicken, Bezug, F4, Fehlerüberprüfung, Fehler ignorieren, Formel auswerten, Schritt, Überwachungsfenster, überwachen, LET, Wert benennen, CELL-Funktion, INFO-Funktion, FILTERXML, XML, XPath, Genauigkeit wie angezeigt, runden, Rundung, Dezimalstellen, Stellen, Ziffern, Iteration, iterativ, Datentabelle, Was-wäre-wenn, Szenario, Prognose, Berechnungsart, manuell, Formelüberwachung, Vorgänger, Nachfolger, Pfeile, Zirkularität, Schutz, Summe, Matrix, Berechnungsoptionen, Zellbezug, Adresse, Bereich>

Eine **Formel** ist eine Zelle, die ihren Wert aus anderen Zellen berechnet, etwa =SUMME(B3:B8). Die Zelle zeigt den Wert, und die **Bearbeitungsleiste** zeigt die Formel.

## Was JeffCrunch mit Formeln macht

Beim Öffnen einer Arbeitsmappe enthält die Datei den letzten Wert jeder Formel, sodass das Blatt sofort angezeigt werden kann. Danach berechnet JeffCrunch alle Formeln erneut, einige auf einmal, damit das Fenster flüssig bleibt. Die Statusleiste zeigt dabei **Berechnung** mit einer Prozentangabe an. Ist sie fertig, enthalten die Zellen die eigenen Ergebnisse von JeffCrunch. Um alles erneut zu berechnen, klicken Sie auf der Registerkarte **Formeln** auf **Alles neu berechnen** oder drücken Sie **F9**.

## Wenn JeffCrunch eine Formel nicht berechnen kann

JeffCrunch hat mehr als 400 Funktionen, und es werden laufend mehr. Eine Formel, die eine Funktion verwendet, die JeffCrunch noch nicht kennt, behält den Wert, den die Datei dafür gespeichert hat. Das gilt auch für eine Formel, die auf eine andere Arbeitsmappe verweist. Zellen, die von diesen abhängen, werden aus den gespeicherten Werten berechnet.

## Funktionen, die einige Hinweise brauchen

- **Anleihen und Kredite.** PRICE, YIELD, DURATION, ODDFPRICE und die anderen Anleihefunktionen zählen die Tage so, wie es die **Basis** angibt, die Sie angeben (0 bedeutet 30 Tage pro Monat bei einem Jahr mit 360 Tagen, 1 bedeutet die tatsächlichen Tage usw.). YIELD, ODDFYIELD, ODDLYIELD und RATE ermitteln ihr Ergebnis, indem sie Werte ausprobieren, bis Kurs oder Zahlung passen. Sie brechen ab, wenn das Ergebnis auf etwa 15 Stellen genau ist, deshalb können die letzten Stellen von denen anderer Programme abweichen.
- **Verteilungen und Tests.** Die Funktionen, die auf .VERT, .INV, .TEST enden, sowie die älteren Namen wie NORMVERT und TVERT liefern dieselben Ergebnisse. Ein älterer Name bleibt erhalten, damit alte Dateien weiter funktionieren. Die Funktionen *.INV werden ebenfalls durch Ausprobieren von Werten ermittelt.
- **Listen, die mehrere Zellen füllen.** SORT, SORTIERENNACH, FILTER, EINDEUTIG, FOLGE, ZUFALLSMATRIX, XVERWEIS, MMULT, MINV und RGP liefern einen Block von Werten. Geben Sie eine davon in eine einzelne Zelle ein, füllt der Block die Zellen darunter und daneben (siehe **Formeln, die die Zellen daneben füllen**). Alternativ geben Sie sie als Matrixformel (**Strg+Umschalt+Eingabe**) über den Zellen ein, die sie füllen soll.
- **Texte in anderen Schriften.** LÄNGEB, LINKSB, TEILB, RECHTSB, FINDENB, SUCHENB und ERSETZENB zählen jedes Zeichen als eines, wie es auf einem Computer geschieht, der nicht für Doppelbyte-Text eingerichtet ist. PHONETIC gibt den Text der Zelle aus, weil JeffCrunch die Lesungen von japanischem Text nicht speichert.
- **UMRECHNEN.** Die Einheiten werden als Text geschrieben, mit Groß- und Kleinbuchstaben wie in der Liste der Funktion: "kg", "lbm", "mi", "F". Vor eine Einheit, die ein Präfix verträgt, kann ein metrisches Präfix gesetzt werden, etwa "km" oder "ml".

## MOD: der Rest

**REST(n; d)** liefert, was von **n** übrig bleibt, nachdem die größtmögliche Anzahl ganzer Vielfacher von **d** abgezogen wurde: Es ist n - d * GANZZAHL(n / d). Beispiel: **=REST(10; 3)** ergibt 1, und **=REST(-10; 3)** ergibt 2, denn GANZZAHL(-10 / 3) ist -4, und -10 - 3 * -4 ergibt 2. Das Ergebnis hat das Vorzeichen von **d**. Ist **d** gleich 0, ist das Ergebnis #DIV/0!.

## Formeln anzeigen

Klicken Sie auf der Registerkarte **Formeln** auf **Formeln anzeigen** oder drücken Sie **Strg+Akzent** (auf dem Mac die Ctrl-Taste, nicht die Befehlstaste), um statt des Wertes in jeder Zelle die Formel zu sehen. Die Spalten mit Formeln werden breiter, bis zu einer Grenze, damit die Formeln vollständig angezeigt werden. Beim Ausschalten erhalten sie wieder ihre ursprüngliche Breite, und die Spaltenbreiten in Ihrer Datei werden nicht geändert.

## Formeln ändern

Um eine Formel zu ändern, wählen Sie ihre Zelle aus, drücken **F2**, bearbeiten die Formel und drücken **Eingabe**. Sie können sie auch in der Bearbeitungsleiste ändern. Wenn Sie eine Zelle ändern, werden die Formeln, die von ihr abhängen, im Hintergrund neu berechnet. Siehe [Zellen beschreiben](edit-cells).

## Eine Formel schreiben

Geben Sie **=** und die ersten Buchstaben einer Funktion ein. Eine kurze Liste zeigt die Funktionen und [Namen](names), die so beginnen, jeweils mit einem Satz dazu. Drücken Sie **Tab**, um die markierte Funktion zu übernehmen. Mit den Pfeiltasten **Nach unten** und **Nach oben** markieren Sie eine andere und bestätigen mit **Tab** oder **Eingabe**. **Esc** schließt die Liste. Sobald Sie innerhalb der Klammern einer Funktion stehen, werden ihre Argumente unter der Zelle angezeigt, wobei das gerade eingegebene fett markiert ist. Die Liste und die Argumente sind dieselben, die **Funktion auswählen** zeigt. Argumente werden durch Kommas getrennt, bei Sprachen mit Komma als Dezimalzeichen durch Semikolons.

## Funktionsnamen in Ihrer Sprache

Wenn JeffCrunch auf Deutsch, Französisch, Spanisch, Italienisch, Niederländisch, Portugiesisch oder Russisch angezeigt wird, können Sie eine Formel mit den Funktionsnamen Ihrer Sprache eingeben, etwa `=SUMME(A1;A2)` auf Deutsch oder `=SOMME(A1;A2)` auf Französisch. Die englischen Namen funktionieren ebenfalls, daher muss eine Formel, die Sie aus dem Web kopieren, nicht geändert werden. Die Bearbeitungsleiste, die Zelle, die Liste der Funktionen und **Funktion auswählen** zeigen die Namen Ihrer Sprache an.

Die Arbeitsmappe ändert sich beim Umschalten nicht. Eine Datei speichert stets die englischen Namen, sodass eine in einer Sprache erstellte Arbeitsmappe in einer anderen und in jedem anderen Programm korrekt geöffnet und gelesen wird. Landessprachliche Namen gibt es für Deutsch, Französisch, Spanisch, Italienisch, Niederländisch, Portugiesisch (Brasilien und Portugal) und Russisch; die englischen Namen funktionieren in jeder Sprache. Programme auf Ukrainisch und Indonesisch behalten für fast alle Funktionen die englischen Namen. Hat eine Sprache für eine Funktion zwei gebräuchliche Namen, werden beide gelesen, und der gebräuchlichere wird angezeigt. Eine Funktion ohne üblichen Namen in Ihrer Sprache behält den englischen Namen. WAHR und FALSCH richten sich ebenfalls nach Ihrer Sprache. Die Fehlerwerte Ihrer Sprache, etwa `#NV` auf Deutsch, werden beim Eingeben einer Formel gelesen und in der Bearbeitungsleiste angezeigt. Eine Zelle mit einem Fehler zeigt jedoch immer die Standardform, etwa `#NV/A`.

Verwendet die Regionaleinstellung Ihres Computers das Komma als Dezimalzeichen, werden die Argumente einer Funktion durch ein Semikolon getrennt. Eine Matrix in geschweiften Klammern mit mehr als einer Zeile wird mit einem Semikolon zwischen den Werten einer Zeile und einem Backslash zwischen den Zeilen angezeigt, etwa `{1;2\3;4}`, und Sie können sie so eingeben. Eine Matrix ohne Backslash wird so gelesen, wie eine Datei sie schreibt: Kommas zwischen den Werten einer Zeile, Semikolons zwischen den Zeilen und ein Punkt als Dezimalzeichen.

Um nur englische Funktionsnamen einzugeben, klicken Sie auf **Datei > Optionen > Formeln** und aktivieren **Englische Funktionsnamen verwenden**.

## Auf Zellen zeigen

Statt die Adresse einer Zelle einzugeben, können Sie auf sie zeigen. Während Sie eine Formel eingeben, setzen Sie den Cursor dorthin, wo eine Zelle stehen kann (direkt nach **=**, hinter einen Operator wie **+**, nach eine öffnende Klammer oder ein Komma), und klicken auf die Zelle. Ihre Adresse wird für Sie geschrieben. Ziehen Sie über Zellen, um einen Bereich wie B2:D5 zu schreiben. Klicken Sie erneut, bevor Sie etwas anderes eingeben, und die neue Zelle ersetzt die gerade geschriebene. Halten Sie **Strg** gedrückt und klicken Sie, um nach einem Komma eine weitere Adresse hinzuzufügen. Klicken Sie auf einen Spaltenbuchstaben, um eine ganze Spalte wie A:A zu schreiben, oder auf eine Zeilennummer, um eine ganze Zeile wie 3:3 zu schreiben. Ziehen Sie über die Buchstaben oder Zahlen, um B:D oder 2:5 zu schreiben.

Auch die Pfeiltasten funktionieren. Drücken Sie einen Pfeil, bewegt sich ein Zeiger von der Zelle weg, in die Sie gerade schreiben, und seine Adresse wird geschrieben. Drücken Sie weitere Pfeile, um weiterzugehen, oder halten Sie **Umschalt** gedrückt, um den Zeiger über einen Bereich zu ziehen. Die Statusleiste zeigt **Zeigen**, solange die Pfeiltasten zeigen, **Eingabe** während Sie tippen, und **Bearbeiten**, wenn die Pfeiltasten die Einfügemarke im Text bewegen. Mit **F2** wechseln Sie zwischen Zeigen und Bearbeiten des Textes.

Um auf eine Zelle eines anderen Blatts zu zeigen, klicken Sie auf die Registerkarte dieses Blatts, während der Cursor dort steht, wo eine Zelle stehen kann, und klicken dann auf die Zelle. Der Name des Blatts wird mit geschrieben, bei Bedarf in Anführungszeichen, etwa als 'Mein Blatt'!B3. **Eingabe** bringt Sie zurück zu dem Blatt, auf dem Sie begonnen haben, und trägt die Formel in ihre Zelle ein. **Esc** verwirft alles, auch den Blattwechsel.

Sie können außerdem den Rand eines umrandeten Bereichs auf dem Blatt ziehen, um diese Adresse zu verschieben, oder an dem Eckquadrat ziehen, um sie zu vergrößern. Die Formel ändert sich beim Ziehen.

Drücken Sie **F4**, während der Cursor in einer Adresse oder direkt dahinter steht, um Teile davon mit einem Dollarzeichen zu fixieren: A1 wird zu $A$1, dann zu A$1, dann zu $A1 und dann wieder zu A1.

Jede Adresse in der Formel wird im Text farbig dargestellt, und die Zellen, auf die sie verweist, werden auf dem Blatt in derselben Farbe umrandet. So sehen Sie auf einen Blick, was die Formel liest. Ein Klick hinter einer vollständigen Adresse wie =A1 beendet die Eingabe und markiert die angeklickte Zelle, wie bei jedem anderen Text.

## Datentabellen

Eine Datentabelle (Was-wäre-wenn-Tabelle) zeigt, welches Ergebnis eine Formel für viele Werte einer oder zweier Zellen hat. Öffnen Sie eine Arbeitsmappe mit einer solchen Tabelle, berechnet JeffCrunch deren Zellen: Bei einer Tabelle mit zwei Eingaben steht die Formel in der Zelle oben links der Tabelle, die Werte, die waagerecht ausprobiert werden, kommen in die Zeileneingabezelle, und die senkrechten Werte in die Spalteneingabezelle. Bei einer Tabelle mit einer Eingabe stehen die Werte senkrecht in der Spalte links davon (und die Formeln in der Zeile darüber) oder waagerecht in der Zeile darüber (und die Formeln in der Spalte links davon). Jede Zelle der Tabelle ist das Ergebnis der Formel und jeder Formel, die von der Eingabezelle abhängt, wobei die Eingabe auf den jeweiligen Wert gesetzt ist; alles andere in der Arbeitsmappe bleibt unberührt. Im Modus **Automatisch** werden die Tabellen zusammen mit den Formeln berechnet, und die Formeln, die die Zellen einer Tabelle lesen, folgen. Eine neue Datentabelle lässt sich noch nicht erstellen. Eine Tabelle, die nicht berechnet werden kann (weil eine Formel, die von der Eingabe abhängt, eine Funktion verwendet, die JeffCrunch nicht kennt, oder sich selbst ändert, wie ZUFALLSZAHL oder JETZT), behält die Werte ihrer Datei.

## Von Hand berechnen

Klicken Sie auf der Registerkarte **Formeln** auf **Berechnungsart**, um festzulegen, wie die Arbeitsmappe ihre Formeln berechnet:

- **Automatisch** berechnet sie, während Sie Zellen ändern.
- **Automatisch, Tabellen manuell** tut dasselbe, lässt aber die Zellen der Datentabellen unverändert, bis Sie **F9** drücken.
- **Manuell** berechnet nichts, auch keine Datentabellen, bis Sie es verlangen. Die Statusleiste erinnert Sie mit **Manuelle Berechnung** (eine automatische Arbeitsmappe zeigt nichts an) und zeigt nach einer Änderung **Manuelle Berechnung: Ergebnisse ausstehend** an. Klicken Sie darauf, um alles zu berechnen. Drücken Sie **F9** (**Alles neu berechnen**), um alles zu berechnen, oder **Umschalt+F9** (**Blatt neu berechnen**), um die Formeln des aktuellen Blatts und alles andere Ausstehende zu berechnen. Eine auf Manuell eingestellte Arbeitsmappe öffnet sich mit den Ergebnissen aus ihrer Datei. **Vor dem Speichern berechnen** steht im Menü **Berechnungsart** zunächst aktiviert: Wird eine manuelle Arbeitsmappe mit veralteten Ergebnissen gespeichert, werden die Formeln vorher berechnet, damit die Datei aktuelle Zahlen enthält. Schalten Sie die Option aus, um die Zahlen so zu speichern, wie sie sind.

Die Wahl wird mit der Arbeitsmappe gespeichert und lässt sich als ein Schritt rückgängig machen.

## Formeln, die sich selbst lesen

Eine Formel, die direkt oder über andere Zellen ihr eigenes Ergebnis liest, lässt sich nicht auf die übliche Weise berechnen. JeffCrunch meldet dies einmal, nennt die Zellen und umrandet sie auf dem Blatt. Sie behalten die Werte, die sie hatten. Klicken Sie auf der Registerkarte **Formeln** auf **Zirkelbezüge**, um die Liste zu sehen, und doppelklicken Sie auf eine Zelle darin, um dorthin zu gelangen.

Manche Modelle brauchen einen solchen Zirkel absichtlich. Wählen Sie im Menü **Berechnungsart** die Option **Iterative Berechnung aktivieren**. Die Formeln werden dann immer wieder berechnet, wobei jede die neuesten Werte der anderen liest, bis sich kein Wert mehr um mehr als den angegebenen Betrag ändert oder die erlaubte Anzahl von Durchgängen erreicht ist.

## Zahlen so verwenden, wie die Zellen sie anzeigen

Eine Zelle kann weniger Stellen anzeigen, als sie enthält. Enthält eine Zelle 2,675 und zeigt 2,68 an, verwenden die Formeln, die sie lesen, weiterhin 2,675. Manchmal soll aber mit dem gerechnet werden, was Sie sehen. Wählen Sie dann die Option **Genauigkeit wie angezeigt festlegen** im Menü **Berechnungsoptionen** auf der Registerkarte **Formeln**.

JeffCrunch warnt Sie vorher, denn die verborgenen Stellen gehen verloren. Wählen Sie **Abbrechen**, ändert sich nichts. Wählen Sie **OK**, wird jede Zahl in der Arbeitsmappe auf das gerundet, was ihre Zelle anzeigt. Eine Zelle, die zwei Dezimalstellen anzeigt, behält zwei. Eine Zelle, die einen Prozentwert anzeigt, behält den Prozentwert. Eine Zelle mit einem Datum behält den Tag, und eine Zelle mit einer Uhrzeit behält den kleinsten angezeigten Zeitteil, etwa die Minute. Eine Zelle, die **Standard** anzeigt, behält alle ihre Stellen. Bei einer großen Arbeitsmappe zeigt ein Hinweis mit einer Schaltfläche **Abbrechen** an, während das geschieht. Brechen Sie ab, solange der Hinweis angezeigt wird, bleibt alles unverändert.

Danach wird jede Zahl, die Sie eingeben oder einfügen, und jedes Ergebnis einer Formel auf die gleiche Weise gerundet. Die Formeln selbst werden nicht geändert. Die Wahl wird mit der Arbeitsmappe gespeichert.

Die Rundung lässt sich als ein Schritt rückgängig machen, und **Rückgängig** stellt die Zahlen wieder her. Wenn Sie **Genauigkeit wie angezeigt festlegen** erneut wählen, wird sie ausgeschaltet. Das verhindert nur das Runden von diesem Zeitpunkt an. Die bereits gerundeten Zahlen bleiben gerundet.

## Sehen, was eine Formel liest

Wählen Sie eine Zelle aus und klicken Sie auf **Vorgänger dieser Zelle anzeigen**, um Pfeile zu den Zellen zu zeichnen, die ihre Formel liest. Ein weiterer Klick geht eine Stufe weiter zurück. **Nachfolger dieser Zelle anzeigen** zeichnet Pfeile zu den Formeln, die die Zelle lesen, und jeder Klick geht eine Stufe weiter. Eine kleine Seite steht für eine Zelle auf einem anderen Blatt. Es werden höchstens 2.000 Pfeile gezeichnet, und die Statusleiste zeigt an, wenn es mehr gab. **Pfeile entfernen** löscht sie, ebenso jede Änderung an der Arbeitsmappe.

Zeigt eine Zelle einen Fehler wie #DIV/0! an, wählen Sie sie aus und klicken auf **Fehler nachverfolgen**. Es werden Pfeile zu den Zellen gezeichnet, die sie liest und die ebenfalls einen Fehler zeigen. Ein weiterer Klick geht eine Stufe weiter zurück. Zeigt keine der gelesenen Zellen einen Fehler, meldet die Statusleiste, dass diese Zelle den Fehler verursacht und dass sie zu korrigieren ist.

Um alle Fehler des Blatts der Reihe nach durchzugehen, klicken Sie auf **Nächster Fehler** oder **Vorheriger Fehler**. Die Zellen mit einem Fehler werden zeilenweise besucht, und nach der letzten beginnt es wieder bei der ersten. Jede Zelle wird ausgewählt, und die Pfeile werden bis zu der Zelle gezeichnet, die den Fehler verursacht. Die Statusleiste zeigt an, welcher Fehler gerade gewählt ist und wie viele es gibt.

## Fehlerüberprüfung

Wählen Sie in der Gruppe **Überwachung** auf der Registerkarte Formeln die Option **Fehlerüberprüfung**, um das Blatt nach Zellen zu durchsuchen, die möglicherweise falsch sind. Sie sucht nach einer Formel, die einen Fehler ergibt (etwa #DIV/0!), nach einer Zahl, die als Text gespeichert ist (was Formeln möglicherweise überspringen), und nach mehr: einer Formel, die nicht wie die daneben aussieht, einem Datum als Text mit einer zweistelligen Jahreszahl, einer Formel in einer nicht gesperrten Zelle, einer Formel, die eine Zahl neben den Zellen auslässt, die sie verwendet (nur bei einer Funktion, die einen Bereich addiert oder summiert, etwa **SUMME**, **MITTELWERT**, **ANZAHL**, **MIN** oder **MAX**, wenn der Bereich allein als Argument steht), und einer Formel, die eine leere Zelle verwendet.

Das Dialogfeld zeigt jeweils eine Zelle, springt zu ihr auf dem Blatt und erklärt in einem Satz, was nicht stimmt. **Weiter** und **Zurück** wechseln zwischen den Zellen. Ein kleines grünes Dreieck in der oberen linken Ecke einer Zelle markiert sie auf dem Blatt. Klicken Sie auf das Dreieck selbst, öffnet sich neben der Zelle ein Menü: Es sagt, was nicht stimmt, bietet, wenn möglich, die Korrektur an und enthält **Fehler ignorieren** und **Fehlerüberprüfung…**. Lässt sich die Zelle korrigieren, erscheint eine Schaltfläche mit der Korrektur (bei einer Formel, die eine Zahl auslässt, **Zelle einbeziehen**). Sie ändert die Formel, und ein Schritt von Rückgängig stellt die alte Formel wieder her. **Fehler ignorieren** nimmt die Zelle von der Liste, entfernt ihr Dreieck und wird in der Datei gespeichert. Ein Schritt von Rückgängig macht dies rückgängig. Ist nichts falsch, wird Ihnen das mitgeteilt. Welche Fälle markiert werden, legen Sie unter **Optionen** auf der Seite **Formeln** fest: Dort gibt es für jeden Fall ein Kontrollkästchen, und ein deaktiviertes Kästchen verhindert, dass diese Art markiert wird. Die Einstellung gilt für das Programm und daher für alle geöffneten Fenster. Eine Zelle kann mehr als ein Problem haben, und **Fehler ignorieren** ignoriert nur das gerade angezeigte.

## Formel auswerten

Damit sehen Sie, wie eine Formel zu ihrem Wert kommt. Wählen Sie eine Zelle mit einer Formel aus und wählen Sie **Formel auswerten**. Die Formel wird angezeigt, wobei der nächste Teil unterstrichen ist. Drücken Sie **Auswerten**, um diesen Teil zu berechnen; sein Wert nimmt dessen Stelle ein. Die Teile werden in dieser Reihenfolge abgearbeitet: zuerst jede einzelne Zelle von links, dann jede Funktion mit ihren Klammern, beginnend mit der innersten, und danach der Rest. **Neu starten** beginnt von vorn. Lässt sich ein Teil nicht berechnen, nennt das Dialogfeld den Grund und lässt die Formel unverändert.

## Überwachungsfenster

Das **Überwachungsfenster** ist ein kleines Fenster, das beim Arbeiten sichtbar bleibt. Es listet Zellen auf, die Sie im Auge behalten möchten, mit ihrem Blatt, ihrer Zelle, ihrem Wert und ihrer Formel, auch wenn sie auf einem anderen Blatt liegen. Wählen Sie Zellen aus und drücken Sie **Überwachung hinzufügen**. Wählen Sie Zeilen in der Liste aus und drücken Sie **Überwachung löschen**. Ein Doppelklick auf eine Zeile springt zur Zelle. Die Werte ändern sich, wenn das Blatt neu berechnet wird. Die Liste bleibt erhalten, solange die Arbeitsmappe geöffnet ist.

## Formeln, die die Zellen daneben füllen

Liefert eine Formel einen Block von Werten, füllt der Block die Zellen unter und neben der Zelle, in die Sie die Formel eingegeben haben. Das nennt man Überlauf. Probieren Sie =FOLGE(3) in A1: A1 zeigt 1, und A2 und A3 zeigen 2 und 3. Eine Formel läuft über, wenn sie eine Funktion aufruft, die einen Block liefert (SORT, SORTIERENNACH, FILTER, EINDEUTIG, FOLGE, ZUFALLSMATRIX, TRANSPONIEREN, XVERWEIS oder MMULT), einen Block in geschweiften Klammern schreibt, einen Überlaufbereich (siehe unten) verwendet oder mit einem Bereich rechnet, wie in =A1:A3*2.

- **Die Zellen, die er füllt, enthalten keine eigene Formel.** Sie zeigen die Werte. Wenn Sie eine davon auswählen, zeigt die Bearbeitungsleiste die Formel der Zelle, die sie füllt, in Grau. Drücken Sie darin **Eingabe**, ohne etwas zu ändern, geschieht nichts. Um den Block zu ändern, ändern Sie zuerst diese erste Zelle.
- **Der Block folgt dem Ergebnis.** Liefert die Formel nach einer Änderung der Werte, die sie liest, mehr oder weniger Werte, wächst oder schrumpft der Block, und die Formeln, die diese Zellen lesen, werden neu berechnet.
- **Eine Zelle im Weg ergibt #ÜBERLAUF!.** Enthält eine Zelle, in die der Block käme, einen Wert oder eine Formel, zeigt die erste Zelle **#ÜBERLAUF!**, und nichts wird gefüllt. Leeren Sie die Zelle im Weg, und der Block füllt sich sofort. Ebenso wirkt eine Eingabe in einer Zelle, die der Block füllt: Die erste Zelle zeigt dann #ÜBERLAUF!.
- **Ein Block hat eine Größenbegrenzung.** Ein Block, der größer als das Blatt ist oder mehr als 200.000 Zellen umfasst, ergibt #ÜBERLAUF!.
- **A1# ist der ganze Block.** Schreiben Sie die Zelle, die die Formel enthält, gefolgt von einer **#**, etwa =SUMME(A1#), um den ganzen Block in seinem aktuellen Stand zu verwenden, auf diesem oder einem anderen Blatt (=SUMME(Tabelle1!A1#)). Läuft A1 nicht über, ist A1# gleich #BEZUG!.

Ein Überlauf wird mit der Datei als dynamische Matrix gespeichert, sodass das Programm, aus dem die Datei stammt, ihn ebenfalls als Überlauf zeigt. Beim Speichern im älteren .xls- oder .ods-Format bleiben die Werte erhalten, und die Formel wird dort als Matrixformel über dem Block geschrieben, sofern das ältere Format die verwendeten Funktionen kennt. Die Kompatibilitätsprüfung nennt diese Formeln.

## Werten Namen geben, innerhalb einer Formel

**LET** gibt einem Wert mitten in einer Formel einen Namen, sodass Sie ihn einmal schreiben und dann wiederverwenden. Die Paare aus Name und Wert kommen zuerst, die Berechnung zuletzt. In =LET(preis; B2; steuer; preis*0,08; preis+steuer) steht der Name **preis** für den Wert in B2, **steuer** wird daraus berechnet, und der letzte Teil addiert beides. Ein Name kann die Namen davor verwenden, und ein LET kann bis zu 126 Paare enthalten. Ein Name wirkt nur innerhalb seines eigenen LET, und ein LET innerhalb eines anderen darf denselben Namen wieder verwenden. Ein Name kann auch für einen Zellbereich stehen, etwa =LET(zeilen; B2:B9; SUMME(zeilen)/ANZAHL(zeilen)).

## Nach einer Zelle oder der Arbeitsmappe fragen

**ZELLE** liefert Angaben über eine Zelle. Das erste Argument legt fest, welche: "adresse", "zeile", "spalte", "inhalt", "typ", "format" (wie Zahlen angezeigt werden, etwa "F2" für zwei Dezimalstellen, "P0" für einen Prozentwert oder "D1" für ein Datum), "farbe" (1, wenn negative Zahlen farbig angezeigt werden), "klammern" (1, wenn positive Zahlen in Klammern angezeigt werden), "präfix" (das Zeichen eines Textes, der links, rechts oder zentriert ausgerichtet ist), "schutz" (1, wenn die Zelle gesperrt ist), "breite" (die Breite der Spalte in Zeichen) und "dateiname" (der Ordner, die Datei und das Blatt, etwa /home/ich/[Budget.xlsx]Tabelle1; leer, bis die Arbeitsmappe gespeichert ist). **INFO** liefert Angaben über das Programm und die Arbeitsmappe: "verzeichnis", "numdatei" (wie viele Blätter angezeigt werden), "herkunft", "osversion", "neuberechnung" (Automatisch oder Manuell), "release" und "system".

## Werte aus XML herauslesen

**FILTERXML** nimmt Text, der XML enthält, und einen XPath, eine kurze Angabe, welche Teile Sie möchten, und liefert die gefundenen Werte. =FILTERXML(A1; "//artikel/preis") liefert jeden Preis im Text in A1, untereinander. Verwenden Sie "/laden/artikel[2]/name" für den zweiten Artikel, "//artikel[@id='b']/name" für den Artikel mit der id b oder "anzahl(//artikel)" für die Anzahl. Ist der Text kein gültiges XML oder der Pfad keiner, ist das Ergebnis #WERT!. Findet sich nichts, ist es #NV. XML mit einer Dokumenttypdeklaration wird abgelehnt.
