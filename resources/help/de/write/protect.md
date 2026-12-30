# Dokument schützen und Änderungsnachverfolgung sperren
<!-- keywords: schützen, Schutz, Bearbeitung einschränken, nur lesen, Kennwort, Passwort, Änderungsnachverfolgung sperren, Optionen für Änderungsnachverfolgung, Benutzername, Initialen, nur nachverfolgte Änderungen, nur Kommentare, Schutz aufheben, Formular ausfüllen, Formularfelder -->

Mit dem Schutz legen Sie fest, was andere in einem Dokument tun dürfen. Diese Werkzeuge finden Sie auf der Registerkarte **Überprüfen**.

## Bearbeitung einschränken

1. Klicken Sie in der Gruppe **Schützen** auf **Bearbeitung einschränken**.
2. Wählen Sie, was andere tun dürfen:
   - **Keine Änderungen (nur lesen)**: Der Text kann nicht geändert werden.
   - **Nachverfolgte Änderungen**: Andere können bearbeiten, aber jede Bearbeitung wird nachverfolgt, und „Änderungen nachverfolgen“ kann nicht ausgeschaltet werden.
   - **Kommentare**: Andere können Kommentare hinzufügen, aber den Text nicht ändern.
   - **Formularfelder ausfüllen**: Der Text ist schreibgeschützt, aber die Formularfelder darin können ausgefüllt werden.
3. Geben Sie zweimal ein Kennwort ein. Sie können das Kennwort leer lassen. Dann kann jeder den Schutz aufheben.
4. Klicken Sie auf **Schutz aktivieren**.

Die Titelleiste zeigt dann „Geschützt“ an. Um den Schutz aufzuheben, klicken Sie erneut auf **Bearbeitung einschränken** und dann auf **Schutz aufheben**. Geben Sie das Kennwort ein, falls eines vergeben ist.

### Einen Teil für alle offen lassen

Bei **Keine Änderungen (nur lesen)** oder **Kommentare** können Sie einzelne Textteile offen lassen. Markieren Sie den Text, klicken Sie auf **Bearbeitung einschränken** und dann auf **Auswahl offen lassen**. Der Teil ist grün unterlegt, bis Sie den Schutz aktivieren. Sobald der Schutz aktiv ist, kann jeder diesen Teil ändern, sonst nichts. Um einen Teil wieder zu schließen, setzen Sie die Einfügemarke hinein, klicken auf **Bearbeitung einschränken** und dann auf **Diesen Teil schließen**. Ein Teil muss im Haupttext liegen. Er darf nicht von einer Tabellenzelle in die nächste reichen und sich nicht mit einem anderen Teil überschneiden.

Ein Kennwort hält ehrliche Personen davon ab, das Dokument versehentlich zu ändern. Es ist keine starke Sicherheit. Verwenden Sie den Schutz nicht, um vertrauliche Informationen zu verbergen.

Das Kennwort wird in der Datei als verschlüsselte Zahl gespeichert, dem sogenannten Hashwert. Das Kennwort selbst wird nie gespeichert. Wenn Sie es vergessen, kann JeffWrite es nicht wiederherstellen.

## Formular ausfüllen

Ein Dokument kann Formularfelder enthalten: Felder zum Eintippen, Kontrollkästchen und Listen zur Auswahl. JeffWrite füllt sie aus, fügt aber keine neuen hinzu.

- **In einem Feld eingeben.** Klicken Sie in das Feld und tippen Sie. Ein Feld kann nur eine begrenzte Anzahl von Buchstaben zulassen, Ihre Eingabe in Großbuchstaben umwandeln oder nur eine Zahl oder ein Datum annehmen. JeffWrite hält sich beim Eingeben, Einfügen und bei der Eingabe über eine Eingabemethode daran. Eingefügter Text, der nicht passt, wird abgeschnitten und behält seine ersten Buchstaben. Ein Zeilenumbruch im eingefügten Text wird zu einem Leerzeichen. Ein Zeilenumbruch, der bereits im Feld steht, bleibt erhalten, außer Sie markieren ihn und überschreiben ihn; Eingeben fügt nie einen hinzu. Eine Zahl oder ein Datum wird beim Verlassen des Feldes in das festgelegte Format gebracht: mit der Tabulatortaste, der Eingabetaste, einem Klick an eine andere Stelle, den Pfeiltasten, beim Speichern oder beim Drucken.
- **Ein Kontrollkästchen aktivieren.** Klicken Sie darauf, oder gehen Sie mit der Tastatur dorthin und drücken Sie die Leertaste.
- **Aus einer Liste wählen.** Klicken Sie darauf, oder gehen Sie mit der Tastatur dorthin und drücken Sie die Eingabetaste. Wählen Sie dann einen Eintrag. Wenn Sie einen Buchstaben drücken, wird der nächste Eintrag gewählt, der mit diesem Buchstaben beginnt.
- **Zwischen Feldern wechseln.** Wenn das Dokument für das Ausfüllen von Formularen geschützt ist, gelangen Sie mit der Tabulatortaste oder der Eingabetaste zum nächsten Feld und mit Umschalt+Tab zurück. In jedem Dokument startet die Eingabetaste innerhalb eines Feldes keinen neuen Absatz. Nur die Felder können geändert werden. Ein Teil des Dokuments, den die Person, die das Formular erstellt hat, vom Schutz ausgenommen hat, kann ebenfalls geändert werden; dort ist die Tabulatortaste die übliche Taste, und **Alle ersetzen** ändert nur die Treffer in diesem Teil, nennt Ihnen die Anzahl der nicht ersetzten Treffer und weist darauf hin, dass Text in Kopfzeilen, Fußzeilen, Notizen und Textfeldern unverändert blieb. Was Sie eingeben, einfügen, ablegen oder korrigieren, wird danach geprüft, wo es landen würde, und nicht danach, wo sich die Einfügemarke befindet. Bilder, Formen und Tabellen lassen sich in einem vom Schutz ausgenommenen Teil wie in jedem Dokument hinzufügen und ändern und werden an keiner anderen Stelle verändert.
- **Rückgängig machen.** Drücken Sie **Rückgängig**. Die Buchstaben, die Sie in einem Feld eingeben, bilden einen Schritt. Mit **Rückgängig** werden die Schritte seit Beginn des Schutzes zurückgenommen, also Ihre Eingaben und Änderungen in einem vom Schutz ausgenommenen Teil, aber nichts von davor.

Ein Feld, das im Formular ausgeschaltet ist oder das das Formular selbst berechnet, lässt sich nicht ausfüllen. In jedem Dokument werden Anfang, Ende und andere Markierungen eines Feldes nie einzeln gelöscht: Markieren Sie das ganze Feld, um es zu löschen. Ein Feld in einem Dokument, das nur lesbar oder nur für Kommentare geöffnet ist, lässt sich ebenfalls nicht ausfüllen. Wenn in einem nicht geschützten Dokument **Änderungen nachverfolgen** eingeschaltet ist, wird Ihre Eingabe in einem Textfeld als nachverfolgte Änderung gespeichert, und die Höchstlänge und Großschreibung des Feldes werden nicht erzwungen.

## Änderungsnachverfolgung sperren

Klicken Sie auf **Optionen für Änderungsnachverfolgung** und dann auf **Änderungsnachverfolgung sperren**. Ab dann wird jede Änderung nachverfolgt. Ohne Kennwort kann niemand die Nachverfolgung ausschalten oder Änderungen annehmen oder ablehnen. Das entspricht dem Schutz des Dokuments für nachverfolgte Änderungen.

## Ihren Namen bei Änderungen angeben

Klicken Sie auf **Optionen für Änderungsnachverfolgung** und dann auf **Optionen für Änderungsnachverfolgung**. Geben Sie Ihren Namen und Ihre Initialen ein. Sie kennzeichnen die Änderungen und Kommentare, die Sie ab dann vornehmen.
