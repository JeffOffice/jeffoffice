# Passwortgeschützte Arbeitsmappen öffnen
<!-- keywords: Kennwort, Passwort, geschützt, verschlüsselt, Verschlüsselung, öffnen, gesperrt, falsches Kennwort, Abbrechen, xlsx, xls, ods, Dateischutz, Standardkennwort, privat -->

Manche Arbeitsmappen werden beim Speichern mit einem Kennwort geschützt: Ohne dieses Kennwort kann kein Programm lesen, was in der Datei steht. Das ist etwas anderes als **Blatt schützen** und **Arbeitsmappe schützen** (siehe [Blatt oder Arbeitsmappe schützen](protect)), die nur Änderungen verhindern. Eine mit Kennwort geschützte Arbeitsmappe lässt sich erst öffnen, wenn das Kennwort eingegeben wurde. Diese Seite beschreibt, wie Sie eine solche Arbeitsmappe öffnen und wie Sie selbst eine erstellen.

## Eine Arbeitsmappe öffnen

Öffnen Sie die Datei wie jede andere: Drücken Sie **{key:Strg+O}**, wählen Sie die Datei aus, oder ziehen Sie sie in das Fenster. JeffCrunch erkennt, dass die Datei geschützt ist, und fragt nach dem Kennwort, bevor etwas gelesen wird:

1. Geben Sie das Kennwort in das Feld ein, das den Hinweis **Diese Datei ist mit einem Kennwort geschützt.** trägt. Die Zeichen werden als Punkte angezeigt.
2. Klicken Sie auf **Öffnen**.

Ist das Kennwort nicht richtig, meldet JeffCrunch das und fragt erneut nach, so oft Sie möchten. Klicken Sie auf **Abbrechen**, um aufzuhören: Es wird nichts geöffnet, und die bereits geöffneten Arbeitsmappen bleiben unverändert. Kennwörter müssen genau stimmen: Groß- und Kleinschreibung, Leerzeichen und Akzente zählen.

JeffCrunch speichert das Kennwort nirgends. Solange die Arbeitsmappe geöffnet ist, hält das Programm es im Arbeitsspeicher, damit **Speichern** die Datei wieder schützen kann, und löscht es, wenn Sie die Arbeitsmappe schließen. Beim nächsten Öffnen der Datei wird erneut nach dem Kennwort gefragt.

## Welche Dateien geöffnet werden können

- **.xlsx- und .xlsm-Arbeitsmappen**, die auf eine der beiden Arten geschützt sind, die das Originalprogramm seit 2007 verwendet: die neuere (der Schlüssel hat 128, 192 oder 256 Bit, und JeffCrunch prüft außerdem, ob die Datei nach dem Schützen unverändert blieb) und die ältere (AES mit einem Schlüssel von 128, 192 oder 256 Bit).
- **.xls-Arbeitsmappen**, die auf eine der drei Arten dieses Formats geschützt sind: die einfache Verschleierung der ältesten Dateien, die Art mit 40-Bit-Schlüssel und die stärkere Art, die den Schlüsseldienst des Computers nutzt.
- **.ods-Tabellen**, die mit einem Kennwort geschützt sind, in allen drei Arten, in denen andere Programme sie speichern: der neuesten (aktuelle Versionen sperren die gesamte Datei mit einem 256-Bit-Schlüssel und erzeugen den Schlüssel aus dem Kennwort mit einem Verfahren, das absichtlich langsam ist und viel Arbeitsspeicher benötigt; daher dauert das Öffnen einer solchen Datei etwas länger), der 256-Bit-Art der Versionen davor und der ältesten Art.

Bei älteren .xls-Dateien gibt es Grenzen für das Kennwort selbst. Die einfache Verschleierung der ältesten Dateien berücksichtigt nur die ersten 15 Zeichen eines Kennworts und kann nur Buchstaben, Ziffern und Zeichen des westeuropäischen (Latin-1) Zeichensatzes speichern: Ein Kennwort mit anderen Buchstaben (etwa griechischen oder chinesischen) wird dort nie als richtig erkannt. Die Art mit 40-Bit-Schlüssel nimmt beliebige Buchstaben, berücksichtigt aber nur die ersten 16 Zeichen. JeffCrunch speichert eine .xls-Kopie mit Kennwort in der stärkeren Art (die den Schlüsseldienst des Computers nutzt, mit einem 128-Bit-Schlüssel), weil die beiden anderen schwächer sind. Diese Art berücksichtigt die ersten 255 Zeichen des Kennworts, die beliebige Buchstaben sein können.

Manche Dateien sind mit einem Kennwort gesperrt, das alle kennen, damit sie von jedem geöffnet, aber nicht versehentlich geändert werden können. JeffCrunch öffnet diese ohne Nachfrage.

## Wenn eine Datei nicht geöffnet werden kann

- **„Das Kennwort ist nicht korrekt.“** Das eingegebene Kennwort ist nicht das, mit dem die Datei geschützt wurde. Versuchen Sie es erneut und achten Sie auf Groß- und Kleinschreibung und Leerzeichen. JeffCrunch kann ein verlorenes Kennwort nicht wiederherstellen.
- **„Diese Datei ist auf eine Weise geschützt, die dieses Programm nicht öffnen kann.“** Die Datei ist durch etwas anderes als ein Kennwort gesperrt (zum Beispiel durch einen Schlüssel aus einem Zertifikat) oder in einer Form, die JeffCrunch nicht liest.
- **„Der Kennwortschutz dieser Datei verlangt mehr Arbeitsspeicher oder Zeit, als dieses Programm zulässt, daher wird sie nicht geöffnet.“** Eine Datei aus einer neueren Version des Programms, das sie erstellt hat, legt fest, wie viel Arbeitsspeicher und Zeit die Prüfung des Kennworts benötigt. JeffCrunch akzeptiert höchstens das Zehnfache dessen, was das erstellende Programm vorgibt (640 MiB Arbeitsspeicher), damit eine Datei Ihren Computer nicht lahmlegen kann. Eine Datei, die dieses Programm selbst geschrieben hat, liegt deutlich darunter.
- **„Die Datei ist beschädigt oder wurde nach dem Schützen verändert.“** Das Kennwort war richtig, aber der Inhalt der Datei ist nicht mehr das, was geschützt wurde: Sie wurde abgeschnitten, beschädigt oder von einem anderen Programm verändert. Kopieren Sie die Datei erneut aus dem Original.

## Mit Kennwort speichern

Klicken Sie auf **Datei** und dann auf **Mit Kennwort schützen** (oder **Überprüfen > Mit Kennwort schützen**), geben Sie das Kennwort zweimal ein und klicken Sie auf **Schützen**. Die Arbeitsmappe wird beim nächsten Speichern geschützt geschrieben: Wer die Datei öffnet, muss das Kennwort eingeben. Um das Kennwort zu ändern, wählen Sie denselben Befehl und geben ein neues ein. Um es zu entfernen, klicken Sie auf **Kennwort entfernen** und speichern Sie.

Eine Arbeitsmappe, die Sie mit Kennwort geöffnet haben, behält es, solange sie geöffnet ist. **Speichern** schreibt die Datei daher mit demselben Kennwort wieder geschützt. JeffCrunch hält das Kennwort nur so lange im Arbeitsspeicher, bis Sie die Arbeitsmappe schließen, und löscht es dann. Die Datei geht also nicht versehentlich ungeschützt verloren: Eine als .xls-Datei gespeicherte Kopie wird mit demselben Kennwort in der stärkeren .xls-Art geschützt, und eine als .ods- oder .ots-Datei gespeicherte Kopie in der Art, die der OpenDocument-Standard beschreibt. So können andere Programme, die diese Standards unterstützen, die Kopie mit dem Kennwort öffnen. Eine Textkopie lässt sich nicht schützen. JeffCrunch weist Sie deshalb vorher darauf hin, dass die Kopie nicht geschützt wird, und Sie können abbrechen.

Verwenden Sie ein langes Kennwort, und bewahren Sie es sicher auf: Ohne dieses Kennwort kann niemand die Datei öffnen, auch wir nicht.
