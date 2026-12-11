# Ausschneiden, Kopieren und Einfügen
<!-- keywords: ausschneiden, kopieren, einfügen, Zwischenablage, verschieben, duplizieren, inhalte einfügen, Werte, Formeln, Formate, transponieren, leere Zellen überspringen, addieren, subtrahieren, multiplizieren, dividieren, Vorgang, verbunden, Text, Tabstopp, HTML, Webseite, anderes Programm, Esc, laufende Ameisen, Rahmen, Spaltenbreiten, Notizen, Kommentare, Zahlenformate, außer Rahmen, Bild, Bitmap, als Bild kopieren, gedrucktes Bild, als gedruckt, Verknüpfung einfügen, Hyperlink, Textimport, getrennter Text, Text ablegen, Komma, Semikolon, csv, Trennzeichen, Standardeinfügen festlegen, Standard einfügen, feste Breite -->

**Kopieren** (**{key:Copy}**) legt eine Kopie der markierten Zellen in der Zwischenablage ab, einem Speicher, den der Computer für jeweils einen Inhalt vorhält. **Einfügen** (**{key:Paste}**) fügt den Inhalt der Zwischenablage ab der markierten Zelle in die Zellen ein. **Ausschneiden** (**{key:Cut}**) funktioniert wie Kopieren, doch beim Einfügen werden die Zellen verschoben, und der alte Ort wird geleert.

Ein wanderndes gestricheltes Rahmenlinie zeigt die kopierten oder ausgeschnittenen Zellen an. Drücken Sie **Esc**, um den Rahmen zu entfernen; die Zellen sind dann nicht mehr zum Einfügen bereit. Ausgeschnittene Zellen werden außerdem freigegeben, wenn Sie vor dem Einfügen eine andere Änderung vornehmen (Eingeben, Einfügen, Rückgängig). Schneiden Sie sie in diesem Fall erneut aus, wenn Sie sie noch verschieben möchten.

## Einfügen innerhalb von JeffCrunch

Es wird alles übernommen: die Werte, die Formeln, die Formate und die verbundenen Zellen. Eine Formel verweist weiterhin auf dieselben Stellen, und zwar *relativ zu ihrem Ort*. Beispiel: Kopieren Sie **=A1*2** aus B1 und fügen Sie es in B5 ein, wird daraus **=A5*2**. Ein Teil mit einem Dollarzeichen, etwa **$A$1**, bleibt unverändert. Markieren Sie einen Bereich, der ein ganzzahliges Vielfaches der Größe des Kopierten ist, wird die Kopie wiederholt, um ihn zu füllen: Kopieren Sie eine Zelle, markieren Sie zwanzig Zellen, fügen Sie ein, und alle zwanzig erhalten den Inhalt.

Eine eingefügte Zahl, die für eine Spalte mit noch ihrer ursprünglichen Breite zu breit ist, verbreitert die Spalte.

## Ausschneiden verschiebt Zellen

Wenn Sie Zellen ausschneiden und einfügen, werden die Zellen tatsächlich verschoben. Jede Formel, die auf sie verwiesen hat, verweist nun auf ihren neuen Ort. Beispiel: B1 enthält **=A1+A2**. Schneiden Sie A1:A2 aus und fügen Sie sie in E4 ein, wird B1 zu **=E4+E5**. Was in den überschriebenen Zellen stand, ist weg (**Rückgängig** holt es zurück), und eine Formel, die eine dieser Zellen gelesen hat, zeigt **#BEZUG!**, weil die gelesene Zelle nicht mehr da ist. Wenn die ausgeschnittenen Zellen nur einen Teil einer verbundenen Zelle umfassen oder Sie nur einen Teil einer solchen überschreiben, wird nichts verschoben: Markieren Sie die ganze verbundene Zelle. Schneiden Sie Zellen auf ein anderes Blatt aus, lesen die Formeln weiterhin die Zellen, die sie vorher gelesen haben (dabei wird das Blatt angegeben). Nach einem Ausschneiden und Einfügen wird die Zwischenablage geleert.

## Inhalte einfügen

**Strg+Alt+V** oder der Pfeil unter **Einfügen** auf der Registerkarte **Start** lässt Sie wählen, was eingefügt wird:

- **Alles**, **Formeln**, **Werte** oder **Formate**. *Werte* macht aus einer Formel die Zahl oder den Text, den sie anzeigt. Zellen, die Sie in einer anderen Arbeitsmappe kopiert haben, bringen ihr Aussehen mit (Schriftarten, Farben, Füllungen, Rahmen, Ausrichtung und Zahlenformate), so wie es dort angezeigt wurde. Eine Tabelle, die Sie zwischen zwei Arbeitsmappen kopieren, sieht daher in beiden gleich aus. Verbundene Zellen und bedingte Formatierungen, die innerhalb der kopierten Zellen liegen, werden ebenfalls übernommen (eine bedingte Formatierung gilt nur für die kopierten Zellen und ersetzt die vorhandenen Formatierungen der Zielzellen). Eine bedingte Formatierung, die auf ein anderes Blatt oder eine andere Arbeitsmappe verweist, wird weggelassen, und JeffCrunch teilt Ihnen das mit. Die Verknüpfungen und Notizen der kopierten Zellen werden bei **Alles** ebenfalls übernommen (Verknüpfungen der Zielzellen werden ersetzt). Eine Verknüpfung auf eine Stelle in einer Arbeitsmappe, aus der Sie kopiert haben, wird weggelassen, wenn diese Arbeitsmappe kein solches Blatt hat, und JeffCrunch teilt Ihnen das mit. Beim Einfügen von **Werten** oder **Formeln** wird davon nichts übernommen.
- **Designfarben der Zielarbeitsmappe verwenden**: alles, aber die Farben und Schriftarten, die aus dem Design der Arbeitsmappe stammen (etwa *Akzent 1* oder die Textschriftart), richten sich nach der Arbeitsmappe, in die Sie einfügen, statt die Farben und Schriftarten beizubehalten, die sie in der kopierten Arbeitsmappe hatten. Beispiel: Eine mit *Akzent 1* gefüllte Zelle, die in der ersten Arbeitsmappe blau und in der zweiten grün ist, landet grün. Haben beide Arbeitsmappen dasselbe Design, ist der Unterschied null.
- **Alle außer Rahmen**: alles, aber die Zellen behalten ihre Rahmen.
- **Formeln und Zahlenformate** oder **Werte und Zahlenformate**: Die Formeln (oder die Werte) kommen mit der Anzeigeform der Zahlen, etwa Prozent oder Datum, aber ohne Farben, Schriftarten oder Rahmen. Die Zellen behalten ihr bisheriges Aussehen.
- **Spaltenbreiten**: Die Spalten, in die Sie einfügen, erhalten die Breiten der kopierten Spalten.
- **Kommentare und Notizen**: Die Notizen der kopierten Zellen werden auf die Zellen gesetzt, in die Sie einfügen. Kein Zellwert ändert sich.
- Ein **Vorgang**: **Addieren**, **Subtrahieren**, **Multiplizieren** oder **Dividieren**. Die kopierten Zahlen werden mit den Zahlen verrechnet, die bereits in den Zellen stehen. Beispiel: Die Zellen enthalten 10 und 20, Sie haben 5 kopiert und *Multiplizieren* gewählt: Daraus werden 50 und 100.
- **Leere Zellen überspringen**: Leere Zellen in der Kopie lassen die Zellen, auf die sie fallen, unverändert.
- **Transponieren**: Zeilen werden zu Spalten, und Spalten werden zu Zeilen.

## Die Schaltfläche „Einfügeoptionen“

Direkt nach dem Einfügen von Zellen, die Sie in JeffCrunch kopiert haben, erscheint neben der zuletzt eingefügten Zelle eine kleine Schaltfläche **Einfügeoptionen**. Klicken Sie darauf, um eine andere Art zu wählen, dieselben Zellen einzufügen: **Quellformatierung beibehalten** (alles), **Werte**, **Formeln**, **Formatierung**, **Ohne Rahmen**, **Designfarben der Zielarbeitsmappe verwenden**, **Formeln und Zahlenformatierung**, **Werte und Zahlenformatierung**, **Quellspaltenbreiten beibehalten** oder **Transponieren**. JeffCrunch nimmt das Einfügen zurück und führt es erneut auf diese Weise aus. Die Änderung ist ein einziger Schritt: Ein einziges **Rückgängig** nimmt das gesamte Einfügen zurück, egal wie oft Sie Ihre Wahl geändert haben. Beispiel: Kopieren Sie A1:B2, wobei B1 **=A1*2** ist, und fügen Sie in F5 ein. Wählen Sie **Werte**, enthält G5 die Zahl 2 statt **=F5*2**; wählen Sie **Quellformatierung beibehalten**, ist die Formel wieder da.

Über die Tastatur tippen Sie nach dem Einfügen auf die Taste **Strg** (auf dem Mac die Taste Control), um das Menü der Schaltfläche zu öffnen, und wählen dann mit den Pfeiltasten und **Eingabe**. Die Schaltfläche verschwindet, wenn Sie eine Zelle oder etwas anderes in der Arbeitsmappe ändern, etwas anderes kopieren, **Esc** drücken oder die zuletzt eingefügte Zelle aus dem Blick scrollen (sie kommt zurück, wenn Sie zurückscrollen). Nach Ausschneiden und Einfügen oder bei Text aus einem anderen Programm wird sie nicht angeboten.

## Verknüpfung einfügen, Als Hyperlink einfügen und Textimport einfügen

Drei weitere Möglichkeiten finden Sie im Pfeil unter **Einfügen**. Sie funktionieren mit Zellen, die Sie in derselben Arbeitsmappe kopiert haben, außer der letzten.

- **Verknüpfung einfügen** setzt in jede Zelle eine Formel, die auf die kopierte Zelle verweist. Beispiel: Kopieren Sie A1:B2, markieren Sie D4 und verwenden Sie **Verknüpfung einfügen**: D4 wird zu **=Tabelle1!$A$1**. Ändert sich A1, ändert sich D4 mit. Eine leere kopierte Zelle zeigt 0 an.
- **Als Hyperlink einfügen** setzt in jede Zelle dieselben Wörter, die die kopierte Zelle anzeigt, und macht jede davon zu einem Link auf die kopierte Zelle. Halten Sie **Strg** gedrückt und klicken Sie darauf, um zu dieser Zelle zu gelangen. Es funktioniert für bis zu 2.000 Zellen auf einmal.
- **Textimport einfügen** ist für Text aus einem anderen Programm gedacht. Es öffnet dasselbe Fenster wie das Öffnen einer Textdatei: Sie legen fest, was die Teile trennt (ein Komma, ein Tabstopp, ein Leerzeichen, ein Semikolon, ein Strich oder etwas anderes), womit ein Teil in Anführungszeichen steht, welche Zeile als erste verwendet wird und wie jede Spalte gelesen wird (wie eingegeben, als Text, als Datum oder ausgelassen). Manche Texte richten ihre Teile in gleich breiten Spalten aus, mit Leerzeichen dazwischen. Aktivieren Sie in diesem Fall **Die Spalten haben eine feste Breite** und legen Sie fest, wo jede Spalte beginnt: Jede Zeile wird an diesen Stellen geteilt, und die Leerzeichen um jeden Teil werden entfernt. Wählen Sie *Text* für eine Spalte mit Codes wie 007, damit die Nullen erhalten bleiben. Die Teile werden ab der markierten Zelle in Zellen eingefügt, als ein Schritt, den Sie rückgängig machen können.

## Text mit Kommas, Semikolons oder Spalten

Ist der Text, den Sie aus einem anderen Programm einfügen, eindeutig eine Tabelle, öffnet JeffCrunch dasselbe Fenster wie beim Öffnen einer Textdatei, damit Sie prüfen können, wie der Text geteilt wird, bevor etwas in die Zellen gelangt. Das geschieht nur beim einfachen **Einfügen** (**{key:Paste}**), nie bei **Inhalte einfügen** oder einer seiner Optionen. Es geschieht, wenn der Text mindestens zwei Zeilen und keinen Tabstopp hat und entweder jede Zeile dieselbe Anzahl Teile hat, mindestens drei, getrennt durch Kommas, Semikolons oder Striche, wobei in jeder Spalte etwas steht (ein Teil in Anführungszeichen darf ein Komma enthalten); oder die Teile richten sich in gleich breiten Spalten aus, mit denselben Leerzeichenlücken in jeder Zeile (mindestens drei Zeilen und mindestens zwei Lücken). Zahlen mit Tausenderkommas, etwa 1,234, sowie Codezeilen oder Listen, die auf ein Komma oder Semikolon enden, werden nicht als Tabelle gewertet. Das Fenster beginnt mit der Trennung, die erkannt wurde. Enthalten die Zahlen Kommas und sind die Teile durch Semikolons getrennt, ist das Komma das Dezimalzeichen. Klicken Sie auf **OK**, um die Teile einzufügen, oder auf **Abbrechen**, um nichts einzufügen.

Beispiel: Kopieren Sie diese Zeilen aus einer E-Mail.

    name,qty,price
    Apple,12,1.50
    Pear,3,0.25

Fügen Sie sie mit einer dritten Spalte, etwa einem Preis, ein, zeigt das Fenster drei Spalten, mit aktiviertem **Komma**. Ein einzelner Satz in einer Zeile oder Zeilen mit unterschiedlich vielen Kommas oder nur zwei Teilen pro Zeile werden als Wörter eingefügt, ohne Fenster. Text mit Tabstopps geht direkt in die Zellen, wie bisher. Um das Fenster für beliebigen Text zu öffnen, wählen Sie **Textimport einfügen** (siehe oben).

Dasselbe geschieht, wenn Sie Text aus einem anderen Programm ziehen und auf dem Raster ablegen: Er wird ab der markierten Zelle eingefügt. Ein Ablegen an einer anderen Stelle des Fensters bewirkt nichts.

## Standardeinfügen festlegen

**Standardeinfügen festlegen** ist die letzte Möglichkeit im Pfeil unter **Einfügen**. Sie bestimmt, was die Schaltfläche **Einfügen** und **{key:Paste}** bei kopierten Zellen einfügen: zunächst alles, oder nur die Werte, nur die Formeln, nur die Formatierung usw. Beispiel: Wählen Sie *Werte*, wird eine kopierte Formel als die Zahl eingefügt, die sie anzeigt. Die Auswahl wird für das nächste Mal gespeichert. Sie ändert weder **Inhalte einfügen** noch die Auswahl im Menü, und Text aus anderen Programmen wird unverändert eingefügt. Wählen Sie *Alles*, um zurückzukehren.

Dieselbe Auswahl finden Sie auf der Seite **Bearbeiten** unter **Optionen** in zwei Feldern: eines für Zellen, die Sie in dieser Arbeitsmappe kopiert haben, und eines für Zellen, die Sie in einer anderen Arbeitsmappe kopiert haben. Solange Sie für eine andere Arbeitsmappe keine Auswahl treffen, gilt die erste.

## Das Einfügemenü und Bilder

Der Pfeil unter **Einfügen** enthält die üblichen Möglichkeiten sowie **Ohne Rahmen**, **Designfarben der Zielarbeitsmappe verwenden**, **Formeln und Zahlenformatierung**, **Werte und Zahlenformatierung**, **Quellspaltenbreiten beibehalten** und **Kommentare und Notizen**. Sie entsprechen den Möglichkeiten in Inhalte einfügen, je ein Klick.

Der Pfeil neben **Kopieren** enthält **Als Bild kopieren** und **Als Bitmap kopieren**. Beide legen ein Bild der markierten Zellen in der Zwischenablage ab, so gezeichnet, wie Sie sie sehen, mit den Gitternetzlinien. Eine Bitmap hat die Größe des Bildschirms. Ein Bild hat doppelt so viele Punkte, bleibt daher beim Vergrößern scharf. **Als gedrucktes Bild kopieren** zeichnet die Zellen so, wie das Papier sie zeigen würde: Die Gitternetzlinien erscheinen nur, wenn die Seiteneinrichtung sie druckt. Fügen Sie es in JeffWrite oder JeffDeck als Bild ein. Passen die Zellen nicht in ein Bild, markieren Sie weniger.

## Zwischen Programmen

Beim Kopieren legt JeffCrunch die Zellen auch als Text (Zellen durch Tabstopps getrennt, eine Zeile pro Zeile) und als Tabelle für Webseiten in die Zwischenablage, damit andere Programme sie übernehmen können. Wenn Sie etwas einfügen, das nicht aus JeffCrunch stammt, etwa Text mit Tabstopps oder eine Tabelle aus einer Webseite oder einer anderen Tabellenkalkulation, kommt jeder Teil in eine eigene Zelle und wird so gelesen, als hätten Sie ihn eingegeben: Zahlen, Datumsangaben und Formeln, die mit einem Gleichheitszeichen beginnen. Beim Kopieren aus einer anderen, in JeffCrunch geöffneten Arbeitsmappe übernehmen Sie Werte, Formeln und das Aussehen der Zellen (Zahlenformate, Schriftarten, Füllungen, Rahmen und Ausrichtung). Fügen Sie sie in JeffDeck oder JeffPub ein, erscheinen sie als Tabelle, die Schriftarten, Schattierungen, Rahmen und Zahlen so beibehält, wie sie angezeigt werden (siehe **Zellen als Tabelle einfügen** in deren Hilfe).

## Was nicht eingefügt werden kann

JeffCrunch weist Sie darauf hin und ändert nichts, wenn das Einfügen in einen Teil einer **Matrixformel** reichen würde, über die Zeile mit den Spaltennamen einer **Tabelle**, in gesperrte Zellen eines **geschützten Blatts**, über das Ende des Blatts hinaus oder in mehr als 100.000 Zellen. Eine ganze **Matrixformel** kann ausgeschnitten und verschoben werden (markieren Sie alle ihre Zellen); einen Teil davon, eine Datentabelle oder die Zeile mit den Namen einer Tabelle kann man nicht verschieben.

## Der Bereich „Zwischenablage“

Der Bereich **Zwischenablage** merkt sich die letzten 24 Dinge, die Sie in diesem Programmfenster kopiert oder ausgeschnitten haben, damit Sie ein älteres ohne erneutes Kopieren einfügen können. Klicken Sie auf das kleine Pfeilsymbol in der Ecke der Gruppe **Zwischenablage** auf der Registerkarte **Start** (oder drücken Sie **Alt**, dann **H**, dann **FO**), um ihn zu öffnen. Neben der Seite erscheint ein Feld.

Jeder Eintrag zeigt eine kleine Vorschau und die Art des Inhalts: Text, formatierter Text, Zellen, ein Bild, Formen oder Folien. Der neueste steht oben. Klicken Sie auf einen Eintrag, um ihn dort einzufügen, wo sich die Einfügemarke oder die Auswahl befindet. Er wird wie jedes andere Einfügen eingefügt: Ein Schritt von **Rückgängig** nimmt ihn zurück, und die Schaltfläche Einfügeoptionen erscheint wie gewohnt.

- **Alle einfügen** fügt alle Einträge ein, den ältesten zuerst, sodass sie in der Reihenfolge stehen, in der Sie sie kopiert haben.
- **Löschen** entfernt den gewählten Eintrag. **Alle löschen** entfernt alle.
- Der Bereich sammelt nur, solange er geöffnet ist. Damit auch nach dem Schließen gesammelt wird, aktivieren Sie **Auch nach dem Schließen dieses Bereichs weiter sammeln**. Die Auswahl wird gespeichert, und das Sammeln beginnt mit dem Programmstart, noch bevor Sie den Bereich öffnen.
- Um auch zu sammeln, was Sie in anderen Programmen kopieren, aktivieren Sie **Auch Inhalte sammeln, die in anderen Programmen kopiert werden**. Nur einfacher Text und Bilder werden behalten; die Option ist bei jedem Programmstart wieder aus. Ist sie aktiv, wird eine Kopie aus einem anderen Programm vollständig gelesen, bevor dieses Programm entscheidet, ob es sie behält. Eine sehr große Kopie kann dieses Programm daher kurz anhalten und so viel Speicher belegen, wie die Kopie groß ist. Gelesen wird nur eine Form der Kopie: ihr Text, wenn sie Text enthält, andernfalls ein Bild. Ist die Option aus, wird nichts aus anderen Programmen gelesen.

Die Einträge werden nur im Speicher des Programms gehalten. Nichts wird in einer Datei gespeichert, und die Liste wird geleert, wenn Sie das letzte Fenster des Programms schließen. Ein Eintrag bleibt in der Liste, auch wenn das Dokument, aus dem er stammt, geschlossen wird. Ein Eintrag, der größer als 8 MB ist, wird nicht behalten, und der Bereich teilt Ihnen das mit. Ein Bild zählt 4 Byte pro Punkt (Pixel), daher ist ein Bild mit mehr als etwa 2 Millionen Pixeln zu groß. Alle Einträge zusammen dürfen 64 MB nicht überschreiten; die ältesten fallen zuerst weg. Was ein Kennwortmanager als geheim markiert, wird nie behalten.
