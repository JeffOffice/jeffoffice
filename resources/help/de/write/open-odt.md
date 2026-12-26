# Öffnen und Speichern von OpenDocument-Dateien
<!-- keywords: odt, fodt, ott, opendocument, open document, öffnen, speichern, speichern unter, Format, Dateityp, andere Programme, Geschäftsdokumente, teilen, Kompatibilität, Änderungen nachverfolgen, ausgelassen, Vorlage -->

JeffWrite öffnet und speichert OpenDocument-Text, also Dateien, deren Name auf **.odt** endet. Viele kostenlose Programme lesen und schreiben dieses Format. Es eignet sich daher gut, um ein Dokument mit jemandem auszutauschen, der JeffWrite nicht verwendet.

## OpenDocument-Datei öffnen

Drücken Sie **Strg+O**, oder klicken Sie auf **Datei > Öffnen**, und wählen Sie eine Datei aus:

- **.odt** ist ein Dokument.
- **.ott** ist eine Vorlage. Sie wird als neues Dokument geöffnet, das auf ihr basiert, sodass die Vorlage unverändert bleibt.
- **.fodt** ist derselbe Dokumenttyp, der jedoch in einer einzelnen einfachen XML-Datei gespeichert ist. JeffWrite schreibt keine .fodt-Dateien: Bei **Speichern** fragt das Programm nach einem neuen Namen und speichert die Datei als .odt-Datei.

JeffWrite erkennt den Typ einer Datei anhand ihres Inhalts und nicht anhand ihres Namens. Eine Datei mit einer falschen Endung lässt sich daher ebenfalls öffnen. Sie können den Dateinamen auch beim Start von JeffWrite angeben oder die Datei aus dem Dateimanager auf das Programm ziehen, so wie bei einer .docx-Datei.

JeffWrite liest den Text und seine Gestaltung, Überschriften, Formatvorlagen und die Formatvorlagen, auf denen sie basieren, Aufzählungs- und nummerierte Listen, Tabellen (mit verbundenen Zellen, Spaltenbreiten, Rahmen, Schattierungen und Tabellen in Tabellen), Abschnitte und Spalten, die Seitengröße, die Seitenränder und die Schreibrichtung, Kopf- und Fußzeilen (erste Seite, links und rechts), Fußnoten und Endnoten, Felder (Seitenzahlen, Seitenanzahl, Titel, Autor, Dateiname, Querverweise und gezählte Nummern), Textmarken, Links, ein Inhaltsverzeichnis, Bilder, Textfelder, Tabstopps, Kommentare und nachverfolgte Änderungen, die als Markierungen angezeigt werden, die Sie annehmen oder ablehnen können.

Einige Dinge kann JeffWrite noch nicht anzeigen: gezeichnete Formen ohne Text, Formeln, Diagramme und andere Objekte im Text. Enthält eine Datei solche Elemente, teilt JeffWrite beim Öffnen mit, welche es sind. Dann überschreibt das Programm diese Datei nicht: **Speichern** fragt nach einem neuen Namen, damit das Original erhalten bleibt, was die Kopie verloren hat. Ein Dokument, das mit einem Kennwort geschützt ist, wird nicht geöffnet. Öffnen Sie es in dem Programm, mit dem es erstellt wurde, und speichern Sie eine Kopie ohne Kennwort.

## OpenDocument-Datei speichern

Klicken Sie auf **Datei > Speichern unter**, und wählen Sie in der Liste der Dateitypen **OpenDocument-Text (*.odt)** aus. Danach speichert **Strg+S** wieder in diesem Format.

Die Datei enthält alles, was oben aufgeführt ist, außerdem Kommentare und nachverfolgte Änderungen: eingefügte und gelöschte Texte, geänderte Formatierungen sowie Absatzumbrüche, die eingefügt oder gelöscht wurden. Für einige Dinge sieht das Format keinen Platz vor. JeffWrite nennt sie nach dem Speichern: Sie werden so gespeichert, wie sie jetzt sind, oder fallen weg. Dazu gehören nachverfolgte Änderungen an Tabellen, verbundene und geteilte Zellen, Spalten und Seiteneinrichtung sowie nachverfolgte Änderungen in Kopf- und Fußzeilen und Notizen (werden so gespeichert, wie sie jetzt sind), Formularfelder (werden als der angezeigte Text gespeichert), Gleichungen (werden als einfacher Text gespeichert) sowie Zeichnungen, Formen, Diagramme und eingebettete Objekte, die nicht erhalten werden können. Wenn Sie nach einer Änderung erneut speichern, die etwas Neues auslässt, teilt JeffWrite auch das mit, und es wiederholt nicht, was es bereits mitgeteilt hat.

Andere Programme, die OpenDocument lesen, öffnen die Datei, ohne zur Reparatur aufzufordern.

## Siehe auch

- [Öffnen, speichern, drucken und exportieren](open-save)
- [Änderungen nachverfolgen, annehmen und ablehnen](track-changes)
- [Willkommen bei JeffWrite](start)
