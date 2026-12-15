# Publikationen öffnen und speichern
<!-- keywords: öffnen, speichern, speichern unter, Kopie speichern, schließen, zuletzt verwendete Dateien, angeheftet, Dateitypen, jpub, umbenennen, Sicherungskopie, Backup, Eigenschaften, Info, als final markieren, Publikation prüfen, Versionsverlauf, neuer Name, kopieren, Strg+S, schreibgeschützt, nur lesen, als Kopie öffnen, neues Fenster, meine Vorlagen, als Vorlage speichern, reparieren, öffnen und reparieren, beschädigt, Kompatibilität prüfen, trotzdem speichern, nicht erneut fragen -->

JeffPub speichert Ihre Arbeit in .jpub-Dateien. Außerdem öffnet und speichert JeffPub .pub-Dateien. Siehe [Mit .pub-Dateien arbeiten](pub-files).

## Speichern

Drücken Sie Strg+S, klicken Sie in der Schnellsymbolleiste auf die Schaltfläche **Speichern**, oder klicken Sie auf **Datei > Speichern**. Beim ersten Mal fragt JeffPub nach einem Namen und einem Speicherort. Danach ersetzt **Speichern** die Datei durch Ihre neueste Fassung.

Ein Stern (*) hinter dem Namen in der Titelleiste bedeutet, dass Sie Änderungen haben, die nicht gespeichert sind. Speichern Sie häufig. Wenn JeffPub unerwartet abbricht, lesen Sie [Nicht gespeicherte Arbeit wiederherstellen](recover).

Um die zuletzt gespeicherte Fassung einer Datei zu behalten, aktivieren Sie **Immer Sicherungskopie erstellen**. Bei jedem Speichern kopiert JeffPub zuerst die alte Datei in eine Datei mit dem Präfix „Sicherungskopie von“ plus dem Namen, im selben Ordner. Lässt sich die Kopie nicht erstellen, fragt das Programm, ob ohne Kopie gespeichert werden soll. Die Antwort ist Nein, es sei denn, Sie sagen Ja, und die Datei bleibt dann unverändert. Diese Option finden Sie unter **Datei > Optionen** auf der Registerkarte **Allgemein**. Alle JeffOffice-Apps haben sie.

## Mit neuem Namen speichern

Klicken Sie auf **Datei > Speichern unter** oder drücken Sie F12. Geben Sie einen Namen ein, wählen Sie unter **Dateityp** einen Typ aus, und klicken Sie auf **Speichern**. Zur Auswahl stehen:

- **JeffPub-Publikation (*.jpub)** ist die übliche Wahl.
- **.pub-Publikationsdateien (*.pub)** erstellt eine .pub-Datei.
- **PDF (*.pdf)** erstellt eine PDF-Datei und lässt Ihre Publikation unverändert.
- **JeffPub-Vorlage (*.jpub)** fügt die Publikation zu **Meine Vorlagen** hinzu.

Eine Vorlage aus **Meine Vorlagen** öffnet sich als neue Publikation ohne eigene Datei. Beim **Speichern** fragt JeffPub nach einem Namen, damit die Vorlage unverändert bleibt. Um eine Vorlage zu ändern, öffnen Sie sie, nehmen Sie Ihre Änderungen vor, klicken Sie auf **Datei > Speichern unter**, wählen **JeffPub-Vorlage (*.jpub)** und geben den eigenen Namen der Vorlage ein. JeffPub fragt, bevor die Vorlage ersetzt wird.

Eine Vorlage aus **Meine Vorlagen** öffnet sich als neue Publikation ohne eigene Datei. **Speichern** fragt nach einem Namen, sodass die Vorlage unverändert bleibt. Um eine Vorlage zu ändern, öffnen Sie sie, nehmen Sie Ihre Änderungen vor, klicken Sie auf **Datei > Speichern unter**, wählen Sie **JeffPub-Vorlage (*.jpub)**, und geben Sie den eigenen Namen der Vorlage ein. JeffPub fragt, bevor die Vorlage ersetzt wird.

Nach dem Speichern als .jpub- oder .pub-Datei zeigt die Titelleiste den neuen Namen, und Sie arbeiten in der neuen Datei weiter.

## Kopie speichern

Klicken Sie auf **Datei > Kopie speichern** und wählen Sie einen Namen. JeffPub schreibt die Publikation in diese Datei, und Sie arbeiten weiter in der bisherigen. Dessen Name und nicht gespeicherte Änderungen bleiben unverändert.

## Öffnen

1. Drücken Sie Strg+O, oder klicken Sie auf **Datei > Öffnen**.
2. Klicken Sie auf **Durchsuchen**, um eine Datei auszuwählen. Oder klicken Sie auf einen Namen unter **Angeheftet** oder **Zuletzt verwendete Publikationen**.

Sie können eine .jpub- oder .pub-Datei auch auf die Seite ziehen. Enthält Ihre aktuelle Publikation nicht gespeicherte Änderungen, fragt JeffPub zuerst danach.

Klicken Sie mit der rechten Maustaste auf einen Namen in der Liste, um ihn **An Liste anheften** (er bleibt dann oben) oder **Aus Liste entfernen**. Ein grau dargestellter Name bedeutet, dass JeffPub diese Datei jetzt nicht finden kann. Wie Sie die Anzahl der angezeigten zuletzt verwendeten Namen ändern, lesen Sie unter [JeffPub-Einstellungen ändern](options).

## Weitere Möglichkeiten zum Öffnen

Klicken Sie auf der Seite **Öffnen** auf **Weitere Möglichkeiten zum Öffnen**. Sie können auch mit der rechten Maustaste auf einen Namen in der Liste der zuletzt verwendeten Dateien klicken.

- **Schreibgeschützt öffnen** öffnet die Publikation nur zum Lesen. Sie können sie ansehen und blättern, aber nichts ändern. Die Titelleiste zeigt „Schreibgeschützt“. Wenn Sie auf **Speichern** klicken, fragt JeffPub nach einem neuen Namen, sodass die geöffnete Datei nicht verändert wird.
- **Die Leiste oben in einer nur zum Lesen geöffneten Datei** nennt in einem Satz den Grund und den nächsten Schritt. Sie beginnt mit **Schreibgeschützt** und enthält die Schaltfläche **Kopie speichern**. Der Satz lautet einer der folgenden:
  - „Sie haben diese Datei mit „Schreibgeschützt öffnen“ geöffnet. Um Änderungen vorzunehmen, verwenden Sie „Kopie speichern“.“
  - „Diese Datei stammt aus dem Internet oder von einem anderen Computer. Wenn Sie ihr vertrauen, wählen Sie „Bearbeitung aktivieren“.“ Die Leiste enthält außerdem die Schaltfläche **Bearbeitung aktivieren**.
  - „Der Autor hat diese Datei als final markiert. Um Änderungen vorzunehmen, gehen Sie zu Datei, Info, und wählen Sie „Als final markiert“.“
  - „Diese Datei ist so eingestellt, dass sie immer schreibgeschützt geöffnet wird. Um Änderungen vorzunehmen, gehen Sie zu Datei, Info, und wählen Sie „Immer schreibgeschützt öffnen“.“
  - „Diese Datei kann hier nicht geändert werden. Um Änderungen vorzunehmen, verwenden Sie „Kopie speichern“.“
- **Als Kopie öffnen** öffnet die Publikation ohne eigene Datei. Beim **Speichern** fragt JeffPub, wo sie abgelegt werden soll.
- **In neuem Fenster öffnen** öffnet die Datei in einem eigenen Fenster.
- **Öffnen und reparieren** ist für eine beschädigte .jpub-Datei gedacht, etwa eine, die beim Kopieren abgeschnitten wurde. JeffPub liest jeden Teil der Datei, den es lesen kann, und lässt einen Teil weg, den es nicht lesen kann. Die Publikation öffnet sich als Kopie mit dem Namen „Repariert“ plus Dateiname, und eine Meldung nennt, was weggelassen wurde. Die beschädigte Datei bleibt unverändert.

## Schließen

Klicken Sie auf **Datei > Schließen** oder drücken Sie Strg+F4. JeffPub fragt, ob die Änderungen gespeichert werden sollen, und zeigt danach eine leere Seite an.

## Info: Eigenschaften, als final markieren, Publikation prüfen und Versionen

**Datei > Info** zeigt, wo sich die Datei befindet, mit **Im Ordner anzeigen** und **Pfad kopieren**. Außerdem zeigt die Seite Angaben zu Ihrer Publikation: Seiten, Seitengröße, Bilder, Wörter und Datumsangaben. Tragen Sie in die Felder **Titel**, **Autor**, **Thema**, **Stichwörter**, **Kategorien**, **Kommentare**, **Firma** und **Manager** ein, und klicken Sie auf **Benutzerdefinierte Eigenschaften** für eigene Eigenschaften. Die Änderung wird mit der Publikation gespeichert, und mit **Strg+Z** machen Sie sie rückgängig. Die Seite öffnet außerdem Ihre Unternehmensinformationen, die **Einstellungen für professionellen Druck** (siehe [PDF-Dateien und Druckereien](pdf)) und die [Entwurfsprüfung](design-checker).

- **Kompatibilität prüfen** listet auf, was eine .pub-Datei von Ihrer Publikation nicht enthalten kann, ohne etwas zu speichern: ausgeblendete Objekte, bestimmte Listenformate und alles andere, was der .pub-Schreiber weglässt. Wenn Sie als .pub-Datei speichern, zeigt JeffPub dieselbe Liste **vor** dem Schreiben an. Wählen Sie **Trotzdem speichern**, **Als .jpub speichern** (die .jpub-Datei wird daneben abgelegt, und nichts geht verloren) oder **Abbrechen**. Aktivieren Sie **Für diese Datei nicht erneut fragen**, dann fragt JeffPub bei dieser Datei nicht mehr nach, bis Sie das Programm schließen.
- **Immer schreibgeschützt öffnen** sorgt dafür, dass die Publikation jedes Mal nur zum Lesen geöffnet wird. Die Einstellung wird mit einer .jpub-Datei gespeichert, und die Statusleiste zeigt es an, wenn jemand die Datei öffnet. Zum Bearbeiten wählen Sie auf derselben Seite **Wird immer schreibgeschützt geöffnet** ab. Es ist eine Erinnerung und keine Sperre. Eine .pub-Datei kann diese Einstellung nicht speichern (der .pub-Schreiber behält keine Eigenschaften dieser Art, und JeffPub liest sie aus einer .pub-Datei auch nicht). Speichern Sie daher zuerst als .jpub-Datei. Bei einer .pub-Datei führt **Kompatibilität prüfen** diese Einstellung auf.
- **Als final markieren** speichert die Publikation und hält sie danach nur zum Lesen bereit. Beim Öffnen zeigt die Titelleiste, dass sie schreibgeschützt ist, und ein Hinweis teilt mit, dass sie als final markiert wurde. Es ist keine Sperre: Wählen Sie **Als final markiert** erneut, um sie zu bearbeiten. Eine .pub-Datei kann die Markierung nicht speichern. Speichern Sie daher zuerst als .jpub-Datei.
- **Publikation prüfen** listet auf, was die Datei enthält und was Sie vielleicht nicht weitergeben möchten, und entfernt es: die Kommentare und die Namen ihrer Verfasser, den Autor und andere Namen in den Eigenschaften, die Unternehmensinformationen, die Seriendruckliste und die Objekte auf dem Arbeitsbereich neben den Seiten.
- **Persönliche Informationen beim Speichern aus dieser Datei entfernen** unter den Karten entfernt bei jedem Speichern den Autor, die Person, die die Datei zuletzt gespeichert hat, die Firma und den Manager aus der Datei, und zwar für eine .jpub- oder eine .pub-Datei. Es ist dasselbe Kontrollkästchen wie in **Optionen** und in allen JeffOffice-Apps.
- **Versionsverlauf** bewahrt benannte Kopien der Publikation auf Ihrem Computer auf. Speichern Sie die Publikation zuerst. Klicken Sie auf **Version speichern…**, und wählen Sie später eine Version aus, um **Kopie öffnen**, **Zu dieser Version zurückkehren** (die Publikation in ihrem aktuellen Stand wird vorher als Version gespeichert) oder **Löschen** auszuwählen.

Eine .jpub-Datei hat keine Form für ein Kennwort, daher gibt es in JeffPub keine Kennwortkarte. JeffPub hat noch keine Prüfung der Barrierefreiheit, deshalb gibt es auf der Seite dafür keine Karte.

## Wenn Windows JeffPub das Speichern verweigert

Die Windows-Sicherheit kann Programmen das Speichern in Ordnern wie Dokumente sperren. JeffPub zeigt dann eine Meldung mit Schritten, wie Sie das Speichern erlauben. Sie können auch in einem anderen Ordner speichern.

## Siehe auch

- [Nicht gespeicherte Arbeit wiederherstellen](recover)
- [Mit .pub-Dateien arbeiten](pub-files)
- [Neue Publikation beginnen](create)
- [JeffPub-Einstellungen ändern](options)
