# Zeilen, Spalten und Zellen einfügen und löschen

<!-- keywords: zellen einfügen ausgeschnittene, zellen einfügen kopierte, nach rechts verschieben, nach unten verschieben, einfügen, löschen, entfernen, zeile, spalte, zelle, verschieben, hinzufügen, leer, Strg+Plus, Strg+Minus, Rechtsklick, Kopfzeile, rückgängig, Bezug, #BEZUG!, formel, name, verbundene zellen, tabelle, matrix, rand -->

Sie können leere Zeilen, Spalten oder Zellen mitten in Ihre Daten einfügen und Zeilen, Spalten oder Zellen entfernen. Alles darunter oder daneben rückt nach, um Platz zu schaffen oder die Lücke zu schließen. Formeln, die auf Zellen verweisen, die verschoben wurden, zeigen weiterhin auf diese Zellen.

## Einfügen

1. Markieren Sie die Zeilennummern, die Spaltenbuchstaben oder die Zellen, an deren Stelle die neuen eingefügt werden sollen. Um drei Zeilen hinzuzufügen, markieren Sie drei Zeilen.
2. Drücken Sie **Strg und die Plustaste** (**Strg und die Minustaste** löscht), oder verwenden Sie **Start > Einfügen**, oder klicken Sie die Markierung mit der rechten Maustaste an und wählen Sie **Einfügen**.

Bei markierten ganzen Zeilen oder Spalten werden die neuen auf einmal eingefügt, und zwar oberhalb der Zeilen bzw. links von den Spalten. Bei markierten Zellen fragt ein kleines Fenster, wie die nachfolgenden Zellen verschoben werden sollen:

- **Zellen nach rechts verschieben** oder **Zellen nach unten verschieben** verschiebt nur die Zellen in den Spalten (bzw. Zeilen) Ihrer Markierung und lässt den Rest des Blatts, wo er ist.
- **Ganze Zeile** oder **Ganze Spalte** fügt ganze Zeilen bzw. Spalten ein.

## Ausgeschnittene oder kopierte Zellen einfügen

Um ausgeschnittene oder kopierte Zellen zwischen andere Zellen einzufügen, statt sie darüberzuschreiben, schneiden Sie diese zuerst aus oder kopieren Sie sie (**Strg+X** oder **Strg+C**). Markieren Sie dann die Zelle, an die sie kommen sollen, und wählen Sie **Start > Einfügen > Ausgeschnittene oder kopierte Zellen einfügen** (der Befehl heißt **Ausgeschnittene Zellen einfügen** oder **Kopierte Zellen einfügen**, sobald etwas zum Einfügen bereitliegt), oder klicken Sie die Zelle mit der rechten Maustaste an und wählen Sie den Befehl. Ein kleines Fenster fragt, ob die vorhandenen Zellen **nach rechts** oder **nach unten verschoben** werden sollen, um Platz zu schaffen.

Die Schaltfläche **Einfügen** und **Strg und die Plustaste** (auch **Strg+Umschalt und die Plustaste**) tun dasselbe, aber nur, wenn eindeutig ist, was Sie meinen:

- wenn Zellen **ausgeschnitten** wurden und der Ausschnitt noch wartet (sein gestrichelter Rahmen ist sichtbar) auf dem Blatt, von dem sie stammen, und
- wenn Zellen **kopiert** wurden und Sie seitdem nichts geändert haben (keine Eingabe, keine andere Bearbeitung, kein Rückgängig oder Wiederholen).

In allen anderen Fällen fügen die Schaltfläche und die Tasten wie bisher leere Zellen ein. Nach einer Änderung bleibt eine Kopie für **Einfügen** und für den Befehl im Menü verfügbar. **Esc** beendet einen Ausschnitt oder eine Kopie: Der Rahmen verschwindet, und die Schaltfläche und die Tasten fügen wieder leere Zellen ein. Wenn Zellen auf einem Blatt ausgeschnitten wurden und Sie auf einem anderen Blatt die Tasten drücken, werden leere Zellen eingefügt; der Befehl im Menü zeigt an, dass ausgeschnittene Zellen nur auf ihrem eigenen Blatt zwischen andere Zellen eingefügt werden können. Bei markierten ganzen Zeilen oder Spalten ist der Befehl nicht verfügbar, und **Einfügen** fügt Zeilen oder Spalten wie bisher ein.

- Ausgeschnittene Zellen werden **verschoben**: Sie verlassen ihren alten Platz, und was auf sie verweist, folgt ihnen. Das entspricht dem Halten der **Umschalttaste** beim Ziehen am Rand der Markierung. Es gilt alles oder nichts: Wird ein Teil abgelehnt, ändert sich nichts.
- Kopierte Zellen werden als Kopie **eingefügt**, so wie es **Einfügen** täte (gemäß **Standardeinfügen festlegen**, mit an die neue Stelle angepassten Formeln). Die Kopie bleibt bereit, sodass Sie sie an anderer Stelle erneut einfügen können.
- Die Zellen werden einmal eingefügt, und zwar in der oberen linken Zelle Ihrer Markierung, auch wenn Sie mehr Zellen markiert haben, als Sie kopiert haben.
- Ist die Liste gefiltert, werden die Zellen in die sichtbaren Zeilen eingefügt, wie beim Einfügen, und der dafür geschaffene Platz umfasst auch die dazwischenliegenden Zeilen, die der Filter ausblendet. Eine von Hand ausgeblendete Zeile zählt wie jede andere Zeile.
- Jeder dieser Vorgänge ist ein Schritt, den Sie rückgängig machen können. Ausgeschnittene Zellen können nur auf dem Blatt zwischen andere Zellen eingefügt werden, von dem sie stammen. Um sie auf ein anderes Blatt zu verschieben, verwenden Sie **Einfügen**.
- Eine Zelle kann nicht in sich selbst eingefügt werden (aus A3:A4 ausgeschnittene Zellen können nicht zwischen A3 und A4 eingefügt werden), und ein geschütztes Blatt lehnt den Vorgang ab. JeffCrunch nennt den Grund und ändert nichts.

## Löschen

Markieren Sie, was entfernt werden soll, und drücken Sie **Strg und die Minustaste**, oder verwenden Sie **Start > Löschen**. Bei markierten Zellen fragt das Fenster, ob **Zellen nach links verschoben**, **Zellen nach oben verschoben** oder die **ganze Zeile** bzw. **ganze Spalte** gelöscht werden soll. Löschen ist ein Schritt, und mit **Rückgängig** kehren Sie alles zurück, was dabei entfernt wurde, einschließlich der Formeln.

## Was danach geschieht

Eine Formel, die auf Zellen verweist, die verschoben werden, verweist danach auf sie an ihren neuen Stellen. Beispiel: In B1 steht **=SUMME(A1:A5)**. Fügen Sie eine Zeile über Zeile 3 ein, dann wird die Formel zu **=SUMME(A1:A6)**, weil der Bereich die neue Zeile umfasst. Löschen Sie Zeile 3, wird daraus **=SUMME(A1:A4)**. Eine Formel, die auf eine gelöschte Zelle verwiesen hat, zeigt **#BEZUG!** an, was bedeutet, dass die benötigte Zelle nicht mehr vorhanden ist. Mit **Rückgängig** holen Sie die Zelle und die Formel zurück.

Auch folgende Elemente folgen den Zellen: Formeln auf allen Blättern, Namen (etwa Druckbereiche und Drucktitel), verbundene Zellen, die Zellen, für die Gültigkeitsregeln und bedingte Formate gelten, Tabellen, Diagramme, Bilder, Notizen, Hyperlinks und Seitenumbrüche.

## Was nicht möglich ist

- In einen Teil einer **Matrixformel** oder einer Datentabelle können keine Zellen eingefügt oder daraus gelöscht werden. Verschieben Sie sie vollständig, oder lassen Sie sie unverändert. Eine Zelle, die eine Datentabelle als Eingabewert liest, kann ebenfalls nicht gelöscht werden.
- Eine **Pivot-Tabelle** wird mit den Zellen um sie herum verschoben: Zeilen, Spalten oder Zellen, die oberhalb oder links davon eingefügt oder gelöscht werden, schieben sie mit, samt den Filtern darüber; die Daten, aus denen sie erstellt wurde, folgen ebenfalls. Eine Pivot-Tabelle kann nicht stückweise geändert werden. Deshalb lehnt JeffCrunch ab und teilt Ihnen mit, wenn ein Einfügen oder Löschen sie durchschneiden, einen Teil von ihr entfernen oder sie vom Blatt schieben würde, und wenn Zellen aus ihr oder in sie hinein ausgeschnitten werden. Verwenden Sie Zeilen oder Spalten neben ihr, oder wählen Sie zuerst **Pivot-Tabelle verschieben…**. Eine Pivot-Tabelle ändern Sie mit den Befehlen der Registerkarte **Pivot-Tabellenanalyse** (aktualisieren, Datenquelle ändern, Felder und Layout), nicht durch Eingaben in ihre Zellen.
- Eine **Tabelle** kann nicht quer geteilt werden: Sie können keine Spalte in sie einfügen und ihre Kopfzeile oder alle ihre Zeilen nicht löschen. Fügen Sie Zeilen innerhalb von ihr ein oder löschen Sie sie dort, oder ändern Sie die Zellen um sie herum.
- Ein **geschütztes Blatt** lässt kein Einfügen oder Löschen von Zeilen, Spalten oder Zellen zu. Wählen Sie dazu auf der Registerkarte **Überprüfen** den Befehl **Blattschutz aufheben**.
- Zellen am Ende des Blatts, die etwas enthalten, können nicht über den Rand hinausgeschoben werden. Löschen Sie sie zuerst.
- Nach dem Speichern reicht **Rückgängig** weiterhin bis zu dem zurück, was Sie vorher getan haben, einschließlich eingefügter Zeilen und Spalten (beim nächsten Speichern werden sie wieder entfernt). Das Einzige, was nicht zurückgeholt werden kann, sind Zeilen, Spalten oder Zellen, die Sie **gelöscht** haben: Die gespeicherte Datei hat deren Inhalt verloren. Deshalb reicht **Rückgängig** nur bis zum letzten gespeicherten Löschen zurück, und die Zeile am unteren Rand des Fensters weist beim Speichern darauf hin.
- Ein Schritt, der so viele Zellen verschiebt oder löscht, dass **Rückgängig** ihn nicht speichern kann (mehr als etwa 128 MB), fragt zuerst nach, wie es auch bekannte Tabellenkalkulationsprogramme tun: „Dies kann nicht rückgängig gemacht werden.“ Wenn Sie fortfahren, wird der Schritt ausgeführt, und **Rückgängig** geht weder über ihn noch über das davor Liegende zurück.
