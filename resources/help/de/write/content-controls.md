# Formulare mit Inhaltssteuerelementen erstellen
<!-- keywords: Inhaltssteuerelement, Inhaltssteuerelemente, Steuerelement, Formular, Formulare, ausfüllen, Formatierter Text, Bildsteuerelement, Kombinationsfeld, Wiederholungsabschnitt, Element hinzufügen, Nur-Text, Dropdown-Liste, Datumsauswahl, Kalender, Kontrollkästchen, Checkbox, Titel, Tag, Platzhalter, sperren, nicht löschen, Eigenschaften -->

Ein **Inhaltssteuerelement** ist ein Feld in Ihrem Text, das eine Person ausfüllt: eine Textzeile, formatierte Absätze, ein Bild, eine Auswahl aus einer Liste, ein Datum aus einem Kalender, ein Kontrollkästchen oder ein Abschnitt, der wiederholt werden kann. Damit erstellen Sie ein Formular, das andere ausfüllen können, ohne den übrigen Teil des Dokuments zu verändern.

## Ein Steuerelement einfügen

1. Setzen Sie die Einfügemarke an die Stelle, an der das Steuerelement stehen soll.
2. Wählen Sie **Einfügen > Inhaltssteuerelement** und dann die gewünschte Art:
   - **Formatierter Text:** ein Feld für formatierte Wörter. Wenn Absätze markiert sind oder ein Absatz leer ist, enthält das Steuerelement ganze Absätze, einschließlich Listen und Tabellen, und die Eingabetaste erzeugt darin einen neuen Absatz. Wird es in einem Absatz mit anderem Text eingefügt, enthält es Wörter dieses Absatzes, und die Eingabetaste teilt es dort in zwei Steuerelemente.
   - **Nur-Text:** ein Feld für Wörter. Es zeigt den Platzhalter „Text eingeben“, bis jemand etwas schreibt. Sind Wörter markiert, wird das Steuerelement um sie herum erstellt.
   - **Bild:** eine Stelle für ein Bild. Es zeigt „Bild hinzufügen“, bis ein Bild eingefügt ist.
   - **Kombinationsfeld:** eine Liste mit Auswahlmöglichkeiten, in die Sie auch selbst etwas eingeben können. Es zeigt „Element auswählen oder eingeben“, bis eine Auswahl getroffen oder etwas eingegeben wurde.
   - **Dropdown-Liste:** eine Liste mit Auswahlmöglichkeiten. Sie zeigt „Element auswählen“, bis eines ausgewählt wurde.
   - **Datumsauswahl:** ein Datum aus einem Kalender. Sie zeigt „Datum auswählen“, bis ein Datum gewählt wurde.
   - **Kontrollkästchen:** ein kleines Kästchen, das angekreuzt oder leer sein kann.
   - **Wiederholungsabschnitt:** Der Absatz, in dem die Einfügemarke steht (oder die markierten Absätze), wird zum ersten Element eines Abschnitts, der weitere Elemente haben kann.

Ein Steuerelement erhält eine helle Hinterlegung, damit Sie sehen, wo es beginnt und endet. Steht die Einfügemarke darin, erscheint ein Rahmen, und sein Titel steht auf einer Registerkarte darüber. Das Einfügen eines Steuerelements lässt sich mit einem einzigen Schritt rückgängig machen.

## Ein Steuerelement ausfüllen

- **Formatierter Text:** Klicken Sie auf den Platzhalter, und geben Sie Text ein. Alles, was im Text möglich ist, etwa Fettschrift, Listen und Tabellen, funktioniert auch in einem Steuerelement, das Absätze enthält.
- **Bild:** Klicken Sie auf das Steuerelement, oder drücken Sie die Eingabetaste, wenn die Einfügemarke darin steht, und wählen Sie eine Bilddatei aus. Sie können eine Bilddatei auch auf das Steuerelement ziehen. Ein Bild, das ein anderes ersetzt, übernimmt dessen Größe, wobei das Seitenverhältnis erhalten bleibt. Ein Bildsteuerelement ist anfangs 5 cm × 5 cm groß. **Bild zurücksetzen** (im Menü des Inhaltssteuerelements) stellt den Platzhalter wieder her.
- **Kombinationsfeld:** Klicken Sie auf den Platzhalter, und geben Sie etwas ein, oder doppelklicken Sie auf das Steuerelement (bzw. drücken Sie Alt+Pfeil nach unten, wenn die Einfügemarke darin steht), und klicken Sie dann auf ein Element.
- **Wiederholungsabschnitt:** Klicken Sie auf die Schaltfläche **+** am Ende des Abschnitts, oder wählen Sie **Element hinzufügen**, um nach dem letzten Element ein weiteres anzufügen. Jedes neue Element ist eine Kopie des letzten, wobei alle Steuerelemente darin wieder leer sind. **Element entfernen** löscht das Element, in dem sich die Einfügemarke befindet. Ein Abschnitt behält mindestens ein Element und enthält höchstens 1.000. Ist die Änderungsverfolgung eingeschaltet, gilt ein hinzugefügtes Element als nachverfolgte Einfügung und ein entferntes Element als nachverfolgte Löschung, sodass ein Prüfer sie sehen kann; mit **Alle Änderungen ablehnen** wird alles wiederhergestellt. Bei eingeschalteter Änderungsverfolgung lassen sich Elemente in einem Abschnitt, der das Dokumentende bildet, nicht hinzufügen oder entfernen. Schalten Sie in diesem Fall die Änderungsverfolgung aus, oder setzen Sie hinter den Abschnitt einen Absatz.
- **Nur-Text:** Klicken Sie auf den Platzhalter, und geben Sie Text ein. Ihre Eingabe ersetzt den Platzhalter. Drücken Sie Umschalt+Eingabe für einen Zeilenumbruch; die Eingabetaste erzeugt in einem Steuerelement keinen neuen Absatz.
- **Dropdown-Liste:** Klicken Sie auf das Steuerelement (oder drücken Sie die Eingabetaste bzw. Alt+Pfeil nach unten, wenn die Einfügemarke darin steht), und klicken Sie dann auf ein Element. Das gewählte Element ist beim nächsten Öffnen mit einem Häkchen markiert.
- **Datumsauswahl:** Klicken Sie auf das Steuerelement, und klicken Sie dann im Kalender auf einen Tag. **Heute** fügt das heutige Datum ein. **Leeren** stellt den Platzhalter wieder her.
- **Kontrollkästchen:** Klicken Sie darauf, oder drücken Sie die Leertaste, wenn die Einfügemarke darin steht, um es anzukreuzen oder zu leeren.

Eine Dropdown-Liste, eine Datumsauswahl, ein Kontrollkästchen und ein Bildsteuerelement enthalten nur das, was dafür ausgewählt wird: Sie können darin nichts eintippen.

## Eigenschaften eines Steuerelements ändern

Setzen Sie die Einfügemarke in das Steuerelement, und wählen Sie **Einfügen > Inhaltssteuerelement > Eigenschaften**. Sie können folgendes festlegen:

- **Titel** und **Tag:** Der Titel erscheint auf der Registerkarte über dem Steuerelement. Der Tag ist ein kurzer Name, mit dem andere Programme das Steuerelement finden können.
- **Elemente in der Liste** (Dropdown-Liste und Kombinationsfeld): Hinzufügen, umbenennen (doppelklicken Sie auf ein Element), Entfernen, Nach oben und Nach unten. Eine Liste enthält bis zu 1.000 Elemente.
- **Datumsformat** (Datumsauswahl): Wählen Sie ein Format, oder geben Sie ein eigenes ein, etwa TT.MM.JJJJ. Das Feld zeigt, wie das heutige Datum in diesem Format aussieht.
- **Das Steuerelement kann nicht gelöscht werden:** Das Steuerelement bleibt bestehen, der Inhalt darin kann jedoch geändert werden.
- **Der Inhalt kann nicht bearbeitet werden:** Das Steuerelement kann gelöscht werden, der Inhalt darin lässt sich aber nicht ändern. Dazu gehören Eingeben, Einfügen, Ziehen, Suchen und Ersetzen, eine Rechtschreibkorrektur, eine neue Gestaltung der Wörter, Formatierung übertragen, Tabellenbefehle sowie das Annehmen oder Ablehnen einer nachverfolgten Änderung darin. Eine Änderung im Inhalt, die vor der Sperre nachverfolgt wurde, wird später aufgelöst.
- **Elemente können nicht hinzugefügt oder entfernt werden** (Wiederholungsabschnitt): Element hinzufügen und Element entfernen tun nichts und teilen den Grund mit. Setzen Sie die Einfügemarke in ein beliebiges Element, um dieses Feld für den gesamten Abschnitt zu sehen.

Wählen Sie **OK**, um die Änderungen anzuwenden. Sie lassen sich mit einem einzigen Schritt rückgängig machen.

## Gut zu wissen

- Ein Steuerelement, das ganze Absätze enthält, hält seinen Text von den umgebenden Absätzen getrennt. Ist es nicht löschbar oder sein Inhalt nicht bearbeitbar, tun Rückschritt und Entf am Rand nichts, weil sie Wörter hinein- oder herausschieben würden. Ist es nicht gesperrt, führt das Zusammenfügen eines Absatzes über seinen Rand dazu, dass der zusammengefügte Absatz auf der Seite der Einfügemarke landet, und das Steuerelement behält seine übrigen Absätze. Ein Steuerelement mit nur einem Absatz bleibt nie leer, daher bleibt der zusammengefügte Absatz darin.
- Eine Sperre um ganze Tabellenzeilen oder -zellen bleibt in der Datei erhalten, JeffWrite kann sie jedoch nicht umsetzen. Dasselbe gilt für ein Steuerelement, das mit einer Tabelle beginnt.
- In einem Dokument, das zum Ausfüllen von Formularen geschützt ist, ist der Text nur lesbar, Sie können aber die nicht gesperrten Steuerelemente ausfüllen. Geben Sie in einem Textsteuerelement etwas ein, setzen Sie ein Häkchen in einem Kontrollkästchen, oder wählen Sie in einem Kombinationsfeld, einer Dropdown-Liste oder einer Datumsauswahl. Mit **Tab** gelangen Sie zum nächsten Steuerelement, mit **Umschalt+Tab** zurück. Steuerelemente, die ganze Absätze enthalten, Bildsteuerelemente, Wiederholungsabschnitte und Steuerelemente mit gesperrtem Inhalt bleiben unverändert.
- Ein Dokument enthält bis zu 10.000 Steuerelemente, und Steuerelemente können bis zu 8 Ebenen tief ineinander verschachtelt sein. Ein Wiederholungsabschnitt und seine Elemente zählen als Steuerelemente.
- Steuerelemente in Dateien aus anderen Programmen werden so angezeigt und beibehalten, wie sie waren. Eine Art, die JeffWrite nicht erstellen kann (etwa eine Bausteinergalerie, eine Gleichung oder eine Gruppe), bleibt an ihrer Stelle erhalten; Sie können ihren Titel, Tag und ihre Sperren ändern, nicht aber ihren Inhalt.
- Steuerelemente werden in `.docx`-Dateien gespeichert. In anderen Dateitypen bleiben die Wörter erhalten, das Steuerelement jedoch nicht. Die Kompatibilitätsprüfung weist darauf hin und nennt die Arten ohne Entsprechung: Wiederholungsabschnitte, Bildsteuerelemente und Kombinationsfelder.
