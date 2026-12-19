# Mit .pub-Dateien arbeiten
<!-- keywords: pub, .pub, pub-Datei, pub öffnen, pub speichern, konvertieren, Kompatibilität, importieren, alte Publikationen, andere Programme, jpub, Format, fehlende Schriftarten, Original sichern, Dateiformat, Sicherungskopie, Schriftart, Datei öffnen, Datei speichern, Kompatibilitätsmodus -->

Eine .pub-Datei ist eine Publikation, die mit anderen Programmen für Desktop-Publishing erstellt wurde. JeffPub öffnet .pub-Dateien, die seit 1998 erstellt wurden. Ihre Arbeit können Sie auch als .pub-Datei speichern. Das eigene Format von JeffPub ist .jpub.

## Eine .pub-Datei öffnen

1. Drücken Sie Strg+O, oder klicken Sie auf **Datei > Öffnen**.
2. Klicken Sie auf **Durchsuchen**, wählen Sie die .pub-Datei aus, und klicken Sie auf **Öffnen**.

Sie können die Datei auch auf die Seite ziehen. Text, Bilder, Formen und Tabellen werden übernommen, ebenso verknüpfte Textfelder. Die meisten Seiten sehen dem Original nahe, aber nicht jede Einzelheit stimmt bereits überein. Bei einigen Textfeldern endet ein Wort oder zwei früher oder später als vorher.

Eine .pub-Datei kann die Schriftarten speichern, mit denen ihr Text gesetzt ist. JeffPub liest sie beim Öffnen der Datei ein und verwendet sie, um den Text darzustellen. Daher wird eine Schriftart, die auf Ihrem Computer fehlt, so angezeigt, wie der Autor sie gestaltet hat. Sie werden nur für diese Publikation verwendet, solange sie geöffnet ist. Sie werden nie auf Ihrem Computer installiert, und sie sind verschwunden, sobald Sie die Publikation schließen. JeffPub behält die gespeicherten Schriftarten und schreibt sie beim Speichern als .pub-Datei oder .jpub-Datei wieder in die Datei. Ist eine Schriftart auf Ihrem Computer vorhanden, verwendet JeffPub Ihre eigene Kopie. JeffPub verwendet keine gespeicherte Schriftart, deren Lizenz des Herstellers das Einbetten nicht erlaubt, keine beschädigte Schriftart und keine Schriftart, die zu groß ist oder die Grenze für eine Datei überschreitet. Für diese Schriftarten sowie für eine Schriftart, die weder in der Datei gespeichert noch auf Ihrem Computer vorhanden ist, verwendet JeffPub stattdessen eine ähnliche, frei verfügbare Schriftart. Hat JeffPub nach dem Öffnen etwas mitzuteilen, erscheint ein Hinweis in der Statusleiste am unteren Rand des Fensters.

Lässt sich die Datei nicht öffnen, meldet JeffPub, dass sie möglicherweise beschädigt ist oder Funktionen verwendet, die JeffPub noch nicht lesen kann. Dasselbe gilt für eine Datei, die zwar Text oder Formen enthält, von denen JeffPub aber keines auf einer Seite platzieren kann. Sie wird nicht als leere Seiten geöffnet, damit Sie sie nicht versehentlich überschreiben, und die Datei bleibt unverändert.

## Das Ergebnis prüfen

Da das Öffnen eine Konvertierung ist, sehen Sie sich jede Seite an. Prüfen Sie Zeilenumbrüche, Schriftarten und Bilder. Verwenden Sie die [Entwurfsprüfung](design-checker), um Text zu finden, der nicht passt.

## Als .pub-Datei speichern

- Klicken Sie auf **Datei > Exportieren** und dann auf **Als .pub-Datei speichern**.
- Oder klicken Sie auf **Datei > Speichern unter**, und wählen Sie bei **Dateityp** die Option **.pub-Publikationsdateien (*.pub)**.

Beim Speichern als .pub-Datei kann JeffPub Seiten, Textfelder und verknüpfte Textfelder, Textformatierungen, Formen, Linien, Bilder, Tabellen, Füllungen, Schatten, Textkunst, Formatvorlagen, Broschüren, gefaltete Karten, Umschläge, Seitenzahlen und Links schreiben. Hat ein Element keine Entsprechung im .pub-Format, teilt JeffPub Ihnen mit, wie viele Objekte es weggelassen hat. Diese Objekte bleiben in Ihrer Publikation erhalten und werden beim Speichern als .jpub-Datei übernommen. Kommentare haben ebenfalls keine Entsprechung im .pub-Format: JeffPub meldet, dass sie weggelassen wurden, und sie bleiben nur in .jpub-Dateien erhalten. Mehr dazu finden Sie im Hilfethema Kommentare.

## Das Original schützen

Wenn Sie eine .pub-Datei öffnen und Strg+S drücken, schreibt JeffPub die Änderungen in diese .pub-Datei zurück. Um das Original zu sichern:

- Aktivieren Sie unter **Datei > Optionen** auf der Registerkarte **Speichern** die Option **Immer Sicherungskopie erstellen**. JeffPub behält dann die ältere Datei unter dem Namen „Sicherungskopie von“ und dem ursprünglichen Dateinamen.
- Oder beginnen Sie mit **Datei > Speichern unter**, und speichern Sie als .jpub-Datei. Eine .jpub-Datei bewahrt alles.

Bewahren Sie Ihre Originaldateien auf, bis Sie sicher sind, dass die neuen richtig sind.

## Siehe auch

- [Publikationen öffnen und speichern](open-save)
- [Als Bild, Webseite oder E-Book speichern](export)
- [Einstellungen von JeffPub ändern](options)
