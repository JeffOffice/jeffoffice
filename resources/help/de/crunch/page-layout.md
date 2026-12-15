# Seite einrichten
<!-- keywords: Design, Designs, Designfarben, Designschriftarten, Farben, Schriftarten, Akzent, Überschriftenschriftart, Textschriftart, Hintergrund, Bild hinter Zellen, kacheln, Hintergrundbild, Seitenlayout, Seitenränder, Ausrichtung, Hochformat, Querformat, Papier, Größe, Druckbereich, Seitenumbruch, Umbrüche, Drucktitel, Titel, Zeilen wiederholen, An Format anpassen, auf Seite anpassen, Gitternetzlinien, Überschriften, Blattoptionen, von rechts nach links, spiegeln -->

Auf der Registerkarte **Seitenlayout** wird festgelegt, wie ein Blatt beim Drucken oder bei der Umwandlung in eine PDF-Datei auf Seiten aufgeteilt wird. Jedes Blatt behält seine eigenen Einstellungen, und sie werden in der Arbeitsmappe gespeichert. Jede Änderung ist ein Schritt, den Sie rückgängig machen können.

## Designs, Farben und Schriftarten

Eine Arbeitsmappe hat ein **Design** mit zwölf Farben und zwei Schriftarten (eine für Überschriften und eine für Fließtext). Zellen, Zellenformatvorlagen, Tabellenformatvorlagen, Formen und Diagramme können darauf verweisen, statt die Werte zu kopieren. Wenn Sie das Design ändern, ändert sich alles, was darauf verweist: Eine Zelle, die mit „Akzent 1, heller 40 %“ gefüllt ist, erhält die neue Akzentfarbe 1, ebenfalls um denselben Wert aufgehellt.

- **Designs** listet fertige Designs auf, die Farben und Schriftarten gemeinsam festlegen. **Nach Designs suchen** übernimmt das Design aus einer Designdatei, einer Arbeitsmappe, einem Dokument oder einer Präsentation. Mit **Aktuelles Design speichern** sichern Sie das Design dieser Arbeitsmappe in einer Datei, und mit **Auf das Design der Arbeitsmappe zurücksetzen** stellen Sie das Design wieder her, das die Arbeitsmappe beim Öffnen hatte.
- **Farben** ändert nur die zwölf Farben. Mit **Neue Designfarben erstellen** legen Sie eigene Farben fest und benennen sie; alle JeffOffice-Apps zeigen sie danach an.
- **Schriftarten** ändert nur die Schriftarten für Überschriften und Fließtext. Zellen, die die Designschriftarten verwenden, folgen der Änderung; Zellen mit einer Schriftart, die namentlich festgelegt wurde, behalten sie.

Jede Auswahl ist ein Schritt, den Sie rückgängig machen können. Die Farbschaltflächen (**Füllfarbe**, **Schriftfarbe**, **Rahmen** und **Registerfarbe**) zeigen die Farben des Designs in einer Reihe, darunter jeweils hellere und dunklere Varianten. Eine Farbe, die Sie dort auswählen, bleibt eine Designfarbe und ändert sich mit dem Design. Eine Farbe aus **Standardfarben** oder **Weitere Farben** bleibt so, wie Sie sie gewählt haben.

Eine neue Arbeitsmappe beginnt mit dem eigenen Design von JeffOffice. Eine Form oder ein Diagramm, das Sie hier erstellen, behält die Farben, die ihm zugewiesen wurden; eine Form oder ein Diagramm aus der Datei, die auf eine Designfarbe verweist, folgt dem Design. Eine Arbeitsmappe, die aus einer älteren Binärdatei oder einer OpenDocument-Datei geöffnet wurde, hat kein Design, das sich ändern ließe; deshalb bieten diese Schaltflächen dafür nichts an. Wenn Sie eine Arbeitsmappe als OpenDocument-Datei speichern, die keine Designs kennt, werden die Farben so geschrieben, wie sie aussehen.

## Seitenränder, Ausrichtung und Größe

- **Seitenränder** legt den freien Raum um die Zellen fest. **Standard**, **Breit** und **Schmal** sind fertige Sätze. **Benutzerdefinierte Seitenränder** öffnet das Dialogfeld „Seite einrichten“, in dem Sie jeden Rand eingeben und festlegen können, wie weit Kopf- und Fußzeile vom Papierrand entfernt stehen.
- **Ausrichtung** ist **Hochformat** (das Papier ist höher als breit) oder **Querformat** (breiter als hoch).
- **Größe** ist das Papierformat: Letter, Legal, A4 und andere. **Weitere Papierformate** listet alle auf.
  Wenn auf Ihrem Computer ein Drucker eingerichtet ist, enthalten das Menü **Größe** und die Liste **Papier** im Dialogfeld „Seite einrichten“ außerdem die Papierformate, die dieser Drucker anbietet und die in der Standardliste fehlen; sie stehen mit ihrer Größe unterhalb der Standardformate. Wenn Sie eines wählen, erhält die Seite genau dieses Format, auf eine Viertel-Punkt-Genauigkeit gerundet. Das Format wird wie jedes benutzerdefinierte Format in der Datei gespeichert, sodass die Datei auch auf einem Computer ohne Drucker gleich aussieht. Formate, die größer sind als die größte Seite, die diese App erstellt, werden nicht aufgeführt.

## Druckbereich

Standardmäßig wird ein Blatt mit allem gedruckt, was Inhalt hat: Werte, Formeln sowie Zellen mit sichtbarem Rahmen oder sichtbarer Füllung, außerdem Diagramme, Bilder und Formen. So drucken Sie nur einen Teil:

1. Markieren Sie die gewünschten Zellen.
2. Wählen Sie **Druckbereich > Druckbereich festlegen**.

Mit **Auswahl zum Druckbereich hinzufügen** nehmen Sie einen zweiten Zellbereich in den Druckbereich auf. Jeder Bereich wird auf eigenen Seiten gedruckt. Mit **Druckbereich aufheben** wird wieder alles gedruckt. Zeilen oder Spalten, die Sie innerhalb des Druckbereichs einfügen oder löschen, verändern ihn zusammen mit den Zellen.

## Seitenumbrüche

Wo eine Seite endet und die nächste beginnt, ergibt sich aus dem Papier, den Seitenrändern und den Größen Ihrer Zeilen und Spalten: Eine Zeile oder Spalte wird nie in der Mitte geteilt. Um eine Seite früher zu beenden, markieren Sie die Zelle unterhalb und rechts von der gewünschten Stelle des Umbruchs und wählen **Umbrüche > Seitenumbruch einfügen**. Ist eine ganze Zeile markiert, steht der Umbruch oberhalb davon; ist eine ganze Spalte markiert, steht er links davon. Mit **Seitenumbruch entfernen** entfernen Sie den Umbruch oberhalb oder links von der markierten Zelle, und mit **Alle Seitenumbrüche zurücksetzen** entfernen Sie alle Umbrüche, die Sie gesetzt haben. Die von Ihnen gesetzten Umbrüche werden ignoriert, solange ein Blatt auf die Seitengröße verkleinert wird.

## Die Ansicht „Seitenumbruch“

**Ansicht > Seitenumbruchvorschau** (oder die Schaltfläche unten rechts im Fenster) zeigt das Blatt in die Seiten zerteilt, auf denen es gedruckt wird. Die Zellen, die gedruckt werden, bleiben unverändert, alles andere ist abgedunkelt, und auf jeder Seite steht ihre Nummer über den Zellen. Eine gestrichelte Linie ist ein Umbruch, den JeffCrunch ermittelt hat, eine durchgezogene Linie einer, den Sie gesetzt haben.

- **Einen Umbruch verschieben.** Ziehen Sie eine Linie zu einer anderen Zeile oder Spalte. Sie wird zu einem dort gesetzten Umbruch, und die Seiten danach werden neu geteilt.
- **Einen Umbruch entfernen.** Ziehen Sie eine Linie von den gedruckten Zellen weg auf die Zeilennummern oder Spaltenbuchstaben.
- **Den Druckbereich ändern.** Ziehen Sie die blaue Kante der gedruckten Zellen. Wenn Sie keinen Druckbereich festgelegt haben, werden die Zellen, die ohnehin gedruckt werden, zu einem Druckbereich, dessen Kante Sie verschieben.

Jedes Ziehen ist ein Schritt für **Rückgängig**. Solange ein Blatt auf die Seitengröße verkleinert wird, werden seine Umbrüche ignoriert, daher lassen sich die Linien dann nicht ziehen. Mit **Normal** stellen Sie die Zellen wieder so dar, wie sie vorher waren. Die Ansicht, in der Sie ein Blatt verlassen haben, wird mit der Arbeitsmappe gespeichert.

## Die Seitenlayout-Ansicht

**Ansicht > Seitenlayout** (oder die mittlere Schaltfläche unten rechts im Fenster) zeigt das Blatt als die Seiten, auf denen es gedruckt wird, untereinander, jede als Blatt Papier mit seinen Seitenrändern und mit einem Abstand zwischen den Seiten. Lineale verlaufen oben und links. Kopf- und Fußzeilen werden dort gezeichnet, wo sie gedruckt werden, ebenso Bilder darin.

- **In den Zellen arbeiten.** Klicken Sie auf eine Zelle, um sie auszuwählen, ziehen Sie, um mehrere auszuwählen, und verwenden Sie die Pfeiltasten, Eingaben, F2 und den Doppelklick wie in der Normalansicht. Was Sie eingeben, erscheint in einem Streifen über der Zelle auf ihrer Seite.
- **Über die Registerkarte „Einfügen“ beginnen.** **Einfügen > Kopf- und Fußzeile** zeigt die Seiten an (falls sie nicht sichtbar sind) und öffnet den mittleren Teil der Kopfzeile der ersten Seite, damit Sie sofort schreiben können. Klicken Sie auf einen anderen Teil der Kopf- oder Fußzeile, um dort zu schreiben.
- **Eine Kopf- oder Fußzeile eingeben.** Bewegen Sie den Zeiger über den oberen oder unteren Seitenrand einer Seite: Ihr linker, mittlerer und rechter Teil werden hervorgehoben. Klicken Sie auf einen Teil und schreiben Sie. Die Registerkarte **Kopf- und Fußzeile** erscheint mit Schaltflächen, die die Seitenzahl, die Anzahl der Seiten, das Datum, die Uhrzeit, den Ordner und den Namen der Datei, den Namen des Blatts und ein Bild einfügen. Ihre Optionen legen fest, ob die erste Seite sowie die geraden und ungeraden Seiten eigene Kopf- und Fußzeilen haben, und ob die Kopfzeile mit den Zellen wächst und sich an den Seitenrändern ausrichtet. **Kopfzeile** und **Fußzeile** auf dieser Registerkarte sind Galerien fertiger Vorlagen, etwa **Seite 1**, **Seite 1 von ?**, der Name des Blatts, der Name der Datei und das Datum. Wenn Sie eine davon wählen, ersetzt sie die gesamte Kopf- oder Fußzeile der Seiten, die Sie gerade bearbeiten (Wörter, die Sie dort gerade noch eingegeben haben, bleiben nicht erhalten). **(keine)** leert sie. Mit **Zu Kopfzeile wechseln** und **Zu Fußzeile wechseln** öffnen Sie den mittleren Teil des jeweiligen Seitenrands zum Schreiben. Drücken Sie **Strg+Eingabe** oder klicken Sie irgendwo anders, um abzuschließen; mit **Esc** verwerfen Sie die Eingabe. Jede fertige Kopf- oder Fußzeile ist ein Schritt für **Rückgängig**.
- **Zoomen** Sie mit dem Schieberegler oder halten Sie **Strg** gedrückt und drehen Sie das Mausrad.

Es werden nur die Seiten gezeichnet, die gerade zu sehen sind, sodass ein Blatt mit Tausenden Seiten sofort geöffnet wird. Die Ansicht, in der Sie ein Blatt verlassen haben, wird mit der Arbeitsmappe gespeichert.

## Drucktitel

Mit **Drucktitel** werden Zeilen oben und Spalten links auf jeder Seite nach der Seite wiederholt, auf der sie erstmals stehen, damit eine Überschriftenzeile auf jeder Seite erscheint. Geben Sie die Zeilen (etwa **1:3**) und die Spalten (etwa **A:B**) auf der Registerkarte „Blatt“ im Dialogfeld „Seite einrichten“ ein.

## An Format anpassen

**Breite** und **Höhe** verkleinern die Zellen, bis das Blatt nicht breiter bzw. nicht höher ist als so viele Seiten. **Automatisch** lässt diese Richtung so viele Seiten benötigen, wie nötig sind. Mit **Skalierung** drucken Sie in Prozent der Originalgröße, von 10 bis 400. Sie funktioniert, solange Breite und Höhe beide auf **Automatisch** stehen. Würde das Verkleinern die Schrift sehr klein machen, weist der Bereich „Drucken“ darauf hin.

## Blattoptionen

**Gitternetzlinien anzeigen** und **Überschriften anzeigen** ändern nur den Bildschirm. **Gitternetzlinien drucken** druckt die Linien zwischen den Zellen auf Papier, **Überschriften drucken** druckt die Zeilennummern und Spaltenbuchstaben auf Papier.

**Blatt von rechts nach links** lässt das Blatt von rechts lesbar werden. Spalte A wandert an den rechten Rand, und die Spalten zählen nach links. Auch die Zeilennummern wandern an den rechten Rand. Verwenden Sie es für Sprachen, die von rechts nach links geschrieben werden, etwa Arabisch und Hebräisch. Es ändert nur, wie das Blatt auf dem Bildschirm aussieht; die Einstellung wird mit dem Blatt gespeichert und ist beim Öffnen der Arbeitsmappe wieder da. Es ist kein Schritt, den Sie rückgängig machen können: Klicken Sie erneut darauf, um es auszuschalten.

## Hintergrund

Mit **Hintergrund** (in der Gruppe **Seite einrichten**) legen Sie ein Bild hinter die Zellen des Blatts. Wählen Sie ein Bild im Format PNG, JPEG, GIF oder BMP. Das Bild wird wie Kacheln wiederholt, bis das Blatt gefüllt ist, und es wandert mit den Zellen, wenn Sie scrollen. Eine Zelle mit Füllfarbe verdeckt das Bild, daher sollten Sie den Zellen, die gut lesbar sein sollen, eine Füllung geben. Das Bild wird nur auf dem Bildschirm angezeigt: Es wird nicht gedruckt und nicht in eine PDF-Datei übernommen.

Mit **Hintergrund löschen** entfernen Sie das Bild. Beide Schritte können Sie rückgängig machen. Das Bild wird mit dem Blatt gespeichert und ist beim Öffnen der Arbeitsmappe wieder da. In einer .ods-Kopie wird es als Seitenhintergrundbild gespeichert, das andere Programme möglicherweise drucken. Eine Bilddatei, die größer als 8 MB ist oder zu viele Punkte hat, wird abgelehnt, ebenso ein Bild, das alle Bilder der Arbeitsmappe (Hintergründe, Kopf- und Fußzeilen) zusammen auf mehr als 64 MB bringen würde. Ein Bild mit mehr als 2.400 Punkten pro Seite wird trotzdem in seiner tatsächlichen Größe gekachelt.

## Weitere Optionen

Der kleine Pfeil in der Ecke der Gruppe **Seite einrichten** öffnet das Dialogfeld „Seite einrichten“, das all diese Einstellungen und noch mehr enthält: [Das Dialogfeld „Seite einrichten“](page-setup).
