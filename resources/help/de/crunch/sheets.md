# Mit Blättern arbeiten
<!-- keywords: Blatt, Blätter, Registerkarte, Registerkarten, hinzufügen, einfügen, neues Blatt, löschen, entfernen, umbenennen, Name, verschieben, kopieren, duplizieren, neu anordnen, ziehen, ausblenden, einblenden, anzeigen, Registerfarbe, Farbe, mehrere Blätter auswählen, Umschalt+F11, #BEZUG!, 3D-Bezug, Verschieben oder Kopieren -->

Eine Arbeitsmappe besteht aus **Blättern**, und die **Registerkarten** am unteren Rand des Fensters zeigen deren Namen. Klicken Sie auf eine Registerkarte, um dieses Blatt anzuzeigen. Jede der folgenden Änderungen ist ein Schritt, den Sie rückgängig machen können, und sie wird in der Arbeitsmappe gespeichert.

## Blatt hinzufügen

- Klicken Sie auf die Schaltfläche **+** hinter der letzten Registerkarte, um ein Blatt am Ende hinzuzufügen.
- Drücken Sie **Umschalt+F11** oder verwenden Sie **Start > Einfügen > Blatt einfügen**, um ein Blatt vor dem aktuell angezeigten Blatt hinzuzufügen.

Das neue Blatt ist leer, erhält den nächsten freien Namen (Blatt4, Blatt5 und so weiter) und wird sofort geöffnet. Eine Arbeitsmappe kann bis zu 1.000 Blätter haben; darüber hinaus meldet JeffCrunch das und fügt keines hinzu, weil eine Datei mit mehr Blättern von JeffCrunch nicht geöffnet werden kann.

## Blatt umbenennen

**Doppelklicken** Sie auf die Registerkarte, geben Sie den neuen Namen ein und drücken Sie **Eingabe** (mit **Esc** verwerfen Sie die Eingabe). Sie können auch **Start > Format > Blatt umbenennen** verwenden.

Ein Name darf bis zu 31 Zeichen lang sein. Er darf nicht leer sein, darf keines der Zeichen **: \ / ? * [ ]** enthalten, darf nicht mit einem Apostroph beginnen oder enden und darf nicht mit dem Namen eines anderen Blatts übereinstimmen (Groß- und Kleinschreibung spielt dabei keine Rolle). Der Name „Verlauf“ ist für das Programm reserviert. Wird der Name abgelehnt, nennt JeffCrunch den Grund, und das Blatt behält seinen Namen.

Jede Formel, die das Blatt beim Namen nennt, übernimmt den neuen Namen. Beispiel: **=Budget!B2** wird zu **='1. Quartal'!B2**, wenn Sie Budget in 1. Quartal umbenennen. Auch Namen, die auf das Blatt zeigen, die Regeln bedingter Formatierungen und der Gültigkeitsprüfung sowie Diagramme werden angepasst.

## Blatt löschen

Klicken Sie mit der rechten Maustaste auf die Registerkarte und wählen Sie **Blatt löschen**, oder verwenden Sie **Start > Löschen > Blatt löschen**. Enthält das Blatt Inhalte, fragt JeffCrunch vorher nach. Formeln auf anderen Blättern, die das gelöschte Blatt lesen, zeigen **#BEZUG!** an, denn was sie lesen, ist nicht mehr vorhanden. Mit **Rückgängig** werden das Blatt und diese Formeln wiederhergestellt.

Eine Arbeitsmappe behält immer mindestens ein angezeigtes Blatt.

## Blatt verschieben oder kopieren

- **Ziehen** Sie eine Registerkarte an eine neue Stelle, um das Blatt zu verschieben.
- Oder verwenden Sie **Start > Format > Blatt verschieben oder kopieren**. Wählen Sie das Blatt, vor dem das gewählte Blatt eingefügt werden soll (oder **(nach dem letzten Blatt)**), und aktivieren Sie **Kopieren, und Originale an ihrem Platz belassen**, um es zu kopieren statt zu verschieben. Eine Kopie erhält einen Namen wie **Budget (2)** und wird geöffnet.

Formeln lesen weiterhin die Blätter, die sie lesen, unabhängig davon, wo diese Blätter liegen. Eine Kopie hat dieselben Zellen, Formeln, Formate und Größen wie das Blatt, von dem sie stammt. Ein Bezug ohne Blattnamen (etwa **A1**) liest die eigene Zelle der Kopie; ein Bezug, der ein Blatt nennt (etwa **Tabelle1!A1**), nennt weiterhin dieses Blatt, auch wenn es das Blatt ist, von dem die Kopie stammt.

Eine Kopie übernimmt außerdem den Schutz, den Filter, die Verknüpfungen, die Seitengestaltung und die Seitenumbrüche, die Gruppen von Zeilen und Spalten sowie das Aussehen der Datenbalken. Verknüpfungen folgen den eingefügten oder gelöschten Zeilen: im Original vor der Kopie und in der Kopie danach. Nicht übernommen werden Bilder, Diagramme, Notizen, Pivot-Tabellen, Sparklines und Namen, die nur zum Original gehören, da JeffCrunch diese noch nicht kopiert; in diesem Fall wird angezeigt, welche Elemente betroffen sind. Ein Blatt mit Tabellen wird mit Kopien dieser Tabellen kopiert (jede mit eigenem Namen, eigener ID und eigenem Teil), und die Formeln der Kopie verweisen auf die eigenen Tabellen. Beim Löschen eines Blatts werden auch seine Tabellen entfernt; eine Formel auf einem anderen Blatt, die eine davon nannte, zeigt danach **#BEZUG!** an, und **Rückgängig** stellt sie wieder her.

Um ein Blatt in **eine andere Arbeitsmappe** zu senden, wählen Sie im selben Feld unter **In Arbeitsmappe** eine der geöffneten Arbeitsmappen oder **(neue Arbeitsmappe)**; dann besteht die neue Arbeitsmappe nur aus diesem Blatt. Ist das Kästchen aktiviert, wird das Blatt kopiert; ist es nicht aktiviert, wird das Blatt verschoben, das heißt, es wird kopiert und danach aus der ersten Arbeitsmappe entfernt. Jede Arbeitsmappe erhält einen Schritt für Rückgängig: **Rückgängig** in der anderen Arbeitsmappe entfernt das Blatt dort, und **Rückgängig** in der ersten Arbeitsmappe bringt es dort zurück. Formeln in anderen Blättern der ersten Arbeitsmappe, die ein verschobenes Blatt lesen, zeigen bis zum Rückgängigmachen einen Fehler an; das Feld weist darauf hin, bevor etwas geschieht. Ein Verschieben entfernt das Blatt erst, wenn es vollständig in der anderen Arbeitsmappe liegt. Was die andere Arbeitsmappe nicht aufnehmen kann, wird im Feld als verloren aufgeführt, und **Abbrechen** lässt alles unverändert. Eine Arbeitsmappe muss mindestens ein angezeigtes Blatt behalten. Eine Arbeitsmappe, die nur zum Lesen geöffnet oder zurückgehalten ist, kann nicht geändert werden; JeffCrunch meldet das und tut nichts.

Das Blatt wird mit seinen Zellen, Formaten, Größen, verbundenen Zellen, bedingten Formaten, Regeln für Eingaben, Notizen, Links zu Webseiten, Seitenkonfiguration, Registerfarbe, Filter, der Formatierung innerhalb des Zelltexts, Sparklines, den von der Fehlerprüfung ausgenommenen Zellen, Szenarien und den Namen übertragen, die nur zu diesem Blatt gehören. Die Formate, Schriftarten und Farben werden der anderen Arbeitsmappe hinzugefügt; eine Farbe aus dem Design der ersten Arbeitsmappe bleibt als die Farbe erhalten, die sie anzeigt, wenn sich die beiden Designs unterscheiden. Die Anzeige des Blatts (fixierte Zeilen und Spalten, Zoom, Gitternetzlinien und die Leserichtung) sowie die Standardzeilenhöhe und Standardspaltenbreite werden ebenfalls übernommen. Formeln, die das kopierte Blatt selbst lesen, bleiben in der Kopie, ebenso Formeln, die ein anderes mitgesendetes Blatt lesen; eine Kopie mit einem bereits vergebenen Namen erhält den Namen wie **Budget (2)**.

Was nicht übertragen werden kann, wird im Feld vor dem Vorgang aufgeführt, je eine Zeile pro Eintrag: beim Verschieben unter „Diese gehen verloren“, beim Kopieren unter „Diese werden nicht kopiert“. Dazu gehören Bilder, Diagramme, Formen, Bilder in Kopf- und Fußzeilen, Pivot-Tabellen, Sparklines, die andere Blätter lesen, Schutz, Notizen, die Unterhaltungen von Kommentaren sind, sowie Notizen über die ersten 20.000 eines Blatts hinaus. Ebenso betroffen sind eine Regel, ein Name oder ein Link, der ein anderes Blatt, einen Namen oder eine Tabelle der ersten Arbeitsmappe liest, ein Filter nach Farbe und alle Teile, die die andere Arbeitsmappe nicht speichern kann. Ein Blatt mit einer Tabelle oder eine Formel über einen Blattbereich wie **Tabelle1:Tabelle3** wird noch nicht in eine andere Arbeitsmappe kopiert; JeffCrunch weist darauf hin.

Die Formeln, die andere Blätter der ersten Arbeitsmappe lesen, werden zu Verknüpfungen mit deren Datei. Deshalb muss die erste Arbeitsmappe mindestens einmal als .xlsx-Datei gespeichert worden sein. Die Kopie zeigt die Werte, die die erste Arbeitsmappe jetzt hat. Sie ändern sich, wenn die Verknüpfungen aktualisiert werden (**Werte aktualisieren** unter **Daten > Verknüpfungen bearbeiten**). Hat die erste Arbeitsmappe ungespeicherte Änderungen, lesen die Verknüpfungen beim Aktualisieren ihre gespeicherte Datei; speichern Sie sie deshalb, um diese Werte zu behalten. Zellen, die Namen, Tabellen, eine Matrix oder einen Überlaufbereich verwenden oder eine dritte Arbeitsmappe lesen, kommen als die Werte, die sie anzeigen; das Feld nennt, wie viele es sind. Beide Arbeitsmappen müssen das Datum ab demselben Jahr zählen (1900 oder 1904).

## Blatt ausblenden und einblenden

Klicken Sie mit der rechten Maustaste auf die Registerkarte und wählen Sie **Blatt ausblenden** (oder verwenden Sie **Start > Format > Blatt ausblenden**). Das Blatt wird nicht angezeigt, bleibt aber in der Arbeitsmappe, und Formeln lesen es weiterhin. Um es wieder anzuzeigen, klicken Sie mit der rechten Maustaste auf eine beliebige Registerkarte, wählen Sie **Blatt einblenden** und klicken Sie dann in der Liste auf seinen Namen. Die Liste ist leer, wenn kein Blatt ausgeblendet ist.

## Registerkarte färben

Klicken Sie mit der rechten Maustaste auf die Registerkarte und wählen Sie **Registerfarbe**. Wählen Sie dann eine Farbe oder **Ohne Farbe**. Die Farbe erscheint als Linie unter dem Namen. Eine Farbe aus der Designpalette wird als einfache Farbe gespeichert, die sie gerade hat.

## Mehrere Blätter gleichzeitig

Halten Sie **Strg** gedrückt und klicken Sie auf Registerkarten, um mehrere auszuwählen, oder klicken Sie auf eine Registerkarte und dann mit **Umschalt** auf eine andere, um alle dazwischenliegenden auszuwählen. Die ausgewählten Registerkarten sind hinterlegt. **Entf**, **Ausblenden**, **Registerfarbe** und **Verschieben oder Kopieren** wirken dann auf alle als ein Schritt. Klicken Sie auf eine nicht ausgewählte Registerkarte, um nur diese zu wählen.

Was Sie bei ausgewählten Blättern eingeben oder formatieren, ändert nur das Blatt, das Sie gerade ansehen.

## Was nicht möglich ist

- Eine Arbeitsmappe mit einer Formel über einen Blattbereich, etwa **=SUMME(Tabelle1:Tabelle3!A1)**, kann noch nicht um Blätter ergänzt, gelöscht, umbenannt oder verschoben werden, denn dadurch würde sich ändern, welche Blätter die Formel umfasst.
- Nach dem Speichern kann **Rückgängig** nicht über ein Blatt hinaus zurückgehen, das Sie vor dem Speichern hinzugefügt, kopiert, gelöscht, umbenannt oder verschoben haben. Die gespeicherte Datei enthält sie so, wie sie sind. Ausblenden, Einblenden und die Registerfarbe lassen sich weiterhin rückgängig machen.
