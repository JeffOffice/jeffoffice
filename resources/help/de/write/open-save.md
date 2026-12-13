# Öffnen, Speichern, Drucken und Exportieren
<!-- keywords: Schriftarten in der Datei, eingebettete Schriftarten, fehlende Schriftart, E-Book, Ebook, EPUB, E-Reader, Kapitel, Inhalt, Webseite, HTML, als Webseite speichern, gefilterte Webseite, E-Mail, EML, Textmarken, PDF-Lesezeichen, Umschalt+F5, letzte Bearbeitung, wo Sie aufgehört haben, integrierte Vorlagen, Katalog, Brief, Anschreiben, Geschäftsbrief, Lebenslauf, Rechnung, Besprechungsagenda, Besprechungsnotizen, Flyer, Bericht, Kurzinformation, Manuskript, Newsletter, öffnen, speichern, speichern unter, docx, doc, dot, odt, OpenDocument, RTF, ältere Dateien, Vorlage, dotx, zuletzt verwendet, anheften, neu, schließen, drucken, PDF, exportieren, wiederherstellen, automatische Wiederherstellung, nicht gespeichert, Absturz, Dateiansicht, Dateiformate, Kopie speichern, schreibgeschützt, nur lesen, als Kopie öffnen, neues Fenster, Sicherungskopie, Meine Vorlagen, als Vorlage speichern, ott, reparieren, Öffnen und reparieren, beschädigt, Kennwort, verschlüsseln, mit Kennwort schützen -->

Klicken Sie oben links auf **Datei**, um die Dateiansicht zu öffnen. Sie hat die Seiten Neu, Öffnen, Drucken und Exportieren sowie die Befehle Speichern und Speichern unter. Drücken Sie **Esc**, um zu Ihrem Dokument zurückzukehren.

## Ein neues Dokument beginnen

Drücken Sie **Strg+N**, oder klicken Sie auf **Datei > Neu** und dann auf **Leeres Dokument**. Ein neues Dokument öffnet sich in einem eigenen Fenster. Ist das Fenster, in dem Sie sich befinden, leer und wurde nie gespeichert, nimmt das neue Dokument dessen Platz ein.

## Ein Dokument öffnen

Drücken Sie **Strg+O**, oder klicken Sie auf **Datei > Öffnen**. Klicken Sie auf **Durchsuchen**, um eine Datei auszuwählen. JeffWrite öffnet diese Dateiarten:

- **.docx** ist ein Dokument.
- **.dotx** ist eine Vorlage. Eine Vorlage öffnet sich als neues Dokument, das auf ihr basiert, sodass die Vorlage unverändert bleibt.
- **.docm** und **.dotm** sind ein Dokument und eine Vorlage, die **Makros** enthalten können, kleine Programme, die zu einer Datei gehören. JeffWrite führt sie nie aus. Beim Speichern als .docm oder .dotm bleiben sie erhalten. Wenn Sie als .docx oder .odt speichern, werden die Makros weggelassen, und JeffWrite weist Sie darauf hin.
- **.txt** ist Nur-Text, also nur die Wörter. Ist die Datei reines ASCII oder Unicode, liest JeffWrite sie sofort. Ist sie es nicht, fragt JeffWrite, mit welcher **Codierung** sie gelesen werden soll, und zeigt die ersten Zeilen, damit Sie sehen, ob die Buchstaben stimmen. Eine **Codierung** legt fest, wie eine Datei Buchstaben speichert, etwa UTF-8 oder Windows 1252. Beim Speichern als .txt wählen Sie die Codierung und die Zeilenenden. Die Datei enthält nur die Wörter, also keine Schriftarten, Bilder oder Tabellenlinien.
- **.html** und **.htm** sind Webseiten. JeffWrite liest die Wörter, Überschriften, fette, kursive und unterstrichene Schrift, Farben, Listen und Tabellen. Aufzählungszeichen und Nummern von Listen werden als eingegebene Zeichen übernommen, Bilder und Links werden weggelassen. JeffWrite lädt nie etwas aus dem Internet und ignoriert Skripte. Eine Webseite wird nie überschrieben: **Speichern** fragt nach einem neuen Namen und speichert eine .docx-Datei. Eine Webseite erstellen Sie unter **Als Webseite speichern** weiter unten.
- **.doc** und **.dot** sind die älteren Dokument- und Vorlagenformate. JeffWrite liest sie und speichert Ihre Änderungen als neue .docx-Datei.
- **.odt**, **.ott** und **.fodt** sind OpenDocument-Dateien. JeffWrite liest alle drei. Es speichert .odt-Dateien, und Änderungen an einer .ott- oder .fodt-Datei speichert es als neue .odt-Datei. Siehe [OpenDocument-Dateien öffnen und speichern](open-odt).
- **.rtf** ist Rich Text Format. JeffWrite liest und speichert es. Siehe [RTF-Dateien öffnen](open-rtf).

Die Seite **Öffnen** listet außerdem die Dokumente auf, die Sie zuletzt geöffnet oder gespeichert haben. Klicken Sie auf eines, um es zu öffnen. Mit einem Rechtsklick heften Sie es oben in der Liste an oder entfernen es aus der Liste.

Enthält eine Datei Teile, die JeffWrite noch nicht bearbeiten kann, etwa das Layout einer Tabelle oder eine Kopfzeile, bleiben diese erhalten. Siehe [Willkommen bei JeffWrite](start). Kann ein Teil einer Datei gar nicht gelesen werden, teilt JeffWrite mit, was es weggelassen hat. Dann überschreibt es diese Datei nicht: Speichern fragt nach einem neuen Namen, damit das Original behält, was die Kopie verloren hat.

## Ein Dokument speichern

Drücken Sie **Strg+S**, um zu speichern. Beim ersten Mal fragt JeffWrite nach einem Namen. **Speichern unter** (F12) speichert eine Kopie unter einem neuen Namen. Wählen Sie **Vorlage (*.dotx)**, um eine Vorlage zu speichern, **Dokument mit Makros (*.docm)**, um Makros zu behalten, **Nur-Text (*.txt)** für nur die Wörter oder **Rich Text Format (*.rtf)** für eine Datei, die andere Programme lesen können. Eine Datei, die aus einem älteren Format stammt, wird immer unter einem neuen Namen gespeichert, damit die alte Datei nie überschrieben wird.

## Eine Kopie speichern

Klicken Sie auf **Datei > Kopie speichern**. Wählen Sie einen Namen. JeffWrite schreibt das Dokument in diese Datei, und Sie arbeiten in dem Dokument weiter, das Sie geöffnet hatten. Sein Name und seine nicht gespeicherten Änderungen bleiben unverändert. Das ist praktisch, wenn Sie jemandem eine Fassung schicken und weiterschreiben möchten.

## Eine Sicherungskopie behalten

Klicken Sie auf **Datei > Optionen**, und schalten Sie auf der Seite **Allgemein** die Option **Immer Sicherungskopie erstellen** ein. Bei jedem Speichern kopiert JeffWrite zuerst die alte Datei in eine Datei mit dem Namen „Sicherung von“ plus dem bisherigen Namen, im selben Ordner. Kann die Kopie nicht erstellt werden, fragt JeffWrite, ob ohne sie gespeichert werden soll. Die Antwort ist Nein, es sei denn, Sie sagen Ja, und die Datei bleibt unverändert. So können Sie zur letzten gespeicherten Fassung zurückkehren.

## Als Vorlage speichern

Eine Vorlage ist ein Dokument, das Sie als Ausgangspunkt verwenden. Klicken Sie auf **Datei > Als Vorlage speichern**, und geben Sie einen Namen ein. Die Vorlage landet unter **Meine Vorlagen**, und das Dokument, an dem Sie schreiben, wird nicht verändert. Unter **Speichern unter** können Sie auch **Vorlage (*.dotx)** oder **OpenDocument-Textvorlage (*.ott)** wählen, um eine Vorlagendatei an einem Ort Ihrer Wahl zu speichern.

Um ein neues Dokument aus Ihrer Vorlage zu beginnen, klicken Sie auf **Datei > Neu**. Ihre Vorlagen stehen unter **Meine Vorlagen**. Klicken Sie auf eine, und ein neues Dokument öffnet sich mit dem Text und den Formatvorlagen der Vorlage. Um eine Vorlage aus der Liste zu entfernen, klicken Sie sie mit der rechten Maustaste an und wählen **Aus Meine Vorlagen entfernen**.

## Andere Möglichkeiten zum Öffnen einer Datei

Klicken Sie auf der Seite **Öffnen** auf **Weitere Möglichkeiten zum Öffnen**. Außerdem können Sie mit der rechten Maustaste auf einen Namen in der Liste der zuletzt verwendeten Dateien klicken. Jede Möglichkeit fragt nach einer Datei oder verwendet die, die Sie angeklickt haben:

- **Schreibgeschützt öffnen** öffnet die Datei nur zum Lesen. Sie können sie ansehen, scrollen, suchen und kopieren, aber nichts ändern. Die Titelleiste zeigt „Schreibgeschützt“. Wenn Sie auf **Speichern** klicken, fragt JeffWrite nach einem neuen Namen, sodass die geöffnete Datei unverändert bleibt.
- **Die Leiste oben in einer nur zum Lesen geöffneten Datei** sagt in einem Satz, warum das so ist, und was Sie als Nächstes tun können. Sie beginnt mit **Schreibgeschützt** und hat eine Schaltfläche **Kopie speichern**. Der Satz ist einer der folgenden:
  - „Sie haben diese Datei mit „Schreibgeschützt öffnen“ geöffnet. Um Änderungen vorzunehmen, verwenden Sie „Kopie speichern“.“
  - „Diese Datei stammt aus dem Internet oder von einem anderen Computer. Wenn Sie ihr vertrauen, wählen Sie „Bearbeitung aktivieren“.“ Die Leiste hat außerdem eine Schaltfläche **Bearbeitung aktivieren**.
  - „Der Autor hat diese Datei als final markiert. Um Änderungen vorzunehmen, gehen Sie zu Datei, Info, und wählen Sie „Als final markiert“.“
  - „Diese Datei ist so eingestellt, dass sie immer schreibgeschützt geöffnet wird. Um Änderungen vorzunehmen, gehen Sie zu Datei, Info, und wählen Sie „Wird immer schreibgeschützt geöffnet“.“
  - „Diese Datei ist gegen Änderungen geschützt. Um Änderungen vorzunehmen, gehen Sie zu Überprüfen, Bearbeitung einschränken, und wählen Sie „Schutz beenden“.“ Dafür benötigen Sie unter Umständen das Kennwort.
  - „Diese Datei kann hier nicht geändert werden. Um Änderungen vorzunehmen, verwenden Sie „Kopie speichern“.“
- **Als Kopie öffnen** öffnet ein neues Dokument mit dem Text der Datei. Es hat keine eigene Datei, daher fragt **Speichern**, wo es abgelegt werden soll. Die geöffnete Datei wird nie verändert.
- **In neuem Fenster öffnen** öffnet die Datei in einem eigenen Fenster, auch wenn das Fenster, in dem Sie sich gerade befinden, leer ist.
- **Öffnen und reparieren** dient für eine beschädigte .docx- oder .doc-Datei, etwa eine, die beim Kopieren abgebrochen wurde. Siehe unten.

## Öffnen und reparieren

Manchmal ist eine .docx- oder .doc-Datei beschädigt. Ein Kopiervorgang wurde auf halbem Weg abgebrochen, oder eine Festplatte hat Fehler gemacht. Eine .docx-Datei ist ein Bündel aus kleineren Teilen, etwa dem Text, den Formatvorlagen und den Bildern. **Öffnen und reparieren** liest jeden Teil, der sich lesen lässt. Ein Teil, der mitten abbricht, wird bis zu der Stelle übernommen, an der er abbricht. Ein Teil, der sich nicht lesen lässt, wird weggelassen. Fehlen die Liste der Teile oder die Verknüpfungen zwischen ihnen, erstellt JeffWrite sie neu.

Eine alte .doc-Datei ist ein großer Container mit einigen Datenströmen darin. Ein Strom enthält den Text, ein anderer die Tabelle, die festlegt, wo jedes Textstück steht und wie es aussieht. Ist der Container abgeschnitten oder sind seine Listen beschädigt, sucht **Öffnen und reparieren** die Ströme anhand ihres Inhalts und holt so viel wie möglich heraus. Sind die Listen beschädigt, die festlegen, wie die Teile zusammenpassen, nimmt das Programm jedes Teil als Fortsetzung des vorherigen und zeigt an, was es dort findet. Dieser Text könnte zu einer älteren Fassung des Dokuments oder zu einem anderen Teil der Datei gehören. Deshalb nennt die Meldung den Absatz, an dem er beginnt, und bittet Sie, ihn mit einer Sicherungskopie zu vergleichen, falls Sie eine haben. Liegt die Vermutung vor dem Text, meldet die Meldung, dass das ganze Dokument neu zusammengesetzt wurde. Liegt sie nach dem Text, meldet sie, dass die Formatierung neu zusammengesetzt wurde. Konnten Bilder nicht vollständig wiederhergestellt werden, sagt die Meldung das ebenfalls. Ist die Tabelle verloren, bleibt der Text als einfache Absätze erhalten, ohne Formatvorlagen, Listen, Tabellen oder Bilder. Eine .doc-Datei mit Kennwort kann nicht repariert werden.

Das reparierte Dokument öffnet sich als Kopie mit einem Namen wie „Repariert Brief“. Eine Meldung sagt Ihnen, was bis zu einem Bruch erhalten blieb und was weggelassen wurde. Die beschädigte Datei wird nicht verändert. Speichern Sie die reparierte Kopie unter einem eigenen Namen, und prüfen Sie sie, bevor Sie ihr vertrauen.

## Nicht gespeicherte Arbeit wiederherstellen

JeffWrite speichert alle paar Minuten eine Ersatzkopie nicht gespeicherter Arbeit als Datei in einem eigenen Ordner. Schließt das Programm unerwartet, bietet es diese Kopien beim nächsten Start an. Klicken Sie später auf **Datei > Öffnen > Nicht gespeicherte Arbeit wiederherstellen**, um sie zu sehen. Sie können auswählen, welche Kopien Sie öffnen, und jede an einem Ort Ihrer Wahl speichern.

## Mit einer Vorlage beginnen

**Datei > Neu** zeigt das **Leere Dokument** und eine Reihe von Vorlagen, die mit JeffWrite geliefert werden, nach Art geordnet: Briefe (ein persönlicher Brief, ein Anschreiben und ein Geschäftsbrief), Berichte (ein Bericht, ein Bericht mit Deckblatt und Inhaltsverzeichnis sowie eine Kurzinformation), ein Manuskript, Publikationen (ein Newsletter und ein Flyer), Lebensläufe (ein klassischer und einer mit Seitenspalte) sowie Geschäftsunterlagen (eine Rechnung, eine Besprechungsagenda und Besprechungsnotizen). Zeigen Sie mit der Maus auf ein Vorschaubild, um zu sehen, wofür die Vorlage gedacht ist. Jedes Bild zeigt die erste Seite des Dokuments, das Sie erhalten. Eine **Vorlage** ist ein bereits eingerichtetes Dokument mit Formatvorlagen, Seitenrändern und Beispieltext. Klicken Sie eine an, und ersetzen Sie den Beispieltext durch Ihren eigenen. Selbst gespeicherte Vorlagen sind unter **Meine Vorlagen** aufgelistet.

## Dort weitermachen, wo Sie aufgehört haben

JeffWrite merkt sich, wo die Einfügemarke war, als Sie eine Datei gespeichert oder geschlossen haben. Beim nächsten Öffnen der Datei steht die Einfügemarke dort. Drücken Sie **Umschalt+F5**, um zu den zuletzt bearbeiteten Stellen zu springen. Jeder Tastendruck springt zur davor liegenden Stelle: die letzten drei Stellen, dann wieder zur ersten.

## Als .odt speichern

Eine .odt-Datei kann nicht alles enthalten, was eine .docx-Datei enthalten kann. Beim Speichern als .odt listet JeffWrite zuerst auf, was verloren ginge, und lässt Sie stattdessen eine .docx-Datei speichern. Siehe [Info](info).

## Drucken

Drücken Sie **Strg+P**, oder klicken Sie auf **Datei > Drucken**. Wählen Sie einen Drucker, die Anzahl der Kopien und die Seiten, sehen Sie sich jede Seite in der Vorschau an, und klicken Sie auf **Drucken**. Siehe [Drucken](print).

## Ein PDF erstellen

Klicken Sie auf **Datei > Exportieren > Als PDF exportieren**. Das PDF übernimmt Titel, Autor, Thema und Stichwörter des Dokuments aus **Datei > Info** (wenn **Dokumenteigenschaften einschließen** aktiviert ist), außerdem das Erstellungsdatum und JeffWrite als erzeugendes Programm. Autor und ein aus dem Dateinamen gebildeter Titel bleiben weg, wenn persönliche Informationen entfernt werden. Jeder dieser Werte wird bis zu 4.000 Zeichen vollständig übernommen. Aktivieren Sie **PDF nach dem Speichern öffnen**, damit die Datei beim Speichern im PDF-Programm Ihres Computers geöffnet wird. Die Option ist zunächst ausgeschaltet. Lässt sich die Datei auf Ihrem Computer nicht öffnen, zeigt die Statusleiste das an; die Datei ist dann trotzdem gespeichert. Wählen Sie, welche Seiten aufgenommen werden: alle, die aktuelle Seite oder einen Bereich wie 1-3, 5 (auch p2s3 und s3 funktionieren hier). Wählen Sie dann die Erstellungsart:

- **Optimieren für** hat **Standard**, das Ihre Bilder unverändert lässt, und **Minimale Größe**, das jedes Bild auf höchstens 150 Pixel pro Zoll reduziert, damit die Datei kleiner wird. Verwenden Sie die minimale Größe für ein PDF, das Sie auf eine Webseite stellen oder per E-Mail versenden.
- **Dokumenteigenschaften einschließen** übernimmt Titel, Autor, Thema und Stichwörter des Dokuments in das PDF.
- **Textmarken aus Überschriften erstellen** macht jede Überschrift zu einer **Textmarke**, einem Eintrag in der Liste, die ein PDF-Leser neben den Seiten anzeigt. Klicken Sie auf eine Textmarke, um zu ihrer Seite zu springen.
- **Dokumentstrukturtags für Barrierefreiheit** kennzeichnet Überschriften, Absätze, Listen, Tabellen (mit ihren Kopfzeilen) und Bilder (mit ihrem Alternativtext) und legt die Sprache fest, damit ein Screenreader das PDF in der richtigen Reihenfolge vorliest.

Wählen Sie dann einen Namen. Das PDF sieht auf jedem Computer gleich aus, weil die Schriftarten in der Datei enthalten sind. Das PDF, das **Drucken** erstellt, wenn Sie eine PDF-Datei wählen, enthält ebenfalls die Textmarken und die Tags. Werden mehrere Seiten auf einem Blatt zusammengefasst, führt jede Textmarke und jeder Link zu dem Blatt, auf dem ihre Seite liegt, und die Seiten eines Blatts werden in der Reihenfolge gelesen, in der sie darauf liegen: von links nach rechts, dann von oben nach unten.

## Als Webseite speichern

Klicken Sie auf **Datei > Exportieren**, und wählen Sie eine von zwei Arten von Webseiten. Eine **Webseite** ist eine Datei, die Sie in jedem Webbrowser öffnen können.

- **Als Webseite speichern** erstellt eine einzelne .html-Datei mit Ihren Wörtern, ihrem Erscheinungsbild und Ihren Bildern. Diese eine Datei können Sie allein verschicken. Erhalten bleiben Schriftart, Schriftgrad, Farbe, Markierung, fett, kursiv, unterstrichen, Ausrichtung und der Abstand zwischen Absätzen.
- **Als gefilterte Webseite speichern** erstellt eine kleine .html-Datei mit nur der Struktur: Überschriften, fett und kursiv, Listen, Tabellen, Links und Bilder. Sie enthält keine Schriftarten, Schriftgrade oder Farben, sodass Sie ihr später eigene Gestaltung geben können.

Beide Varianten behalten Überschriften, Aufzählungs- und nummerierte Listen, Tabellen mit verbundenen Zellen, Links und Bilder. Ausgeblendeter Text, Wörter, die eine nachverfolgte Änderung gelöscht hat, Kommentare, Kopf- und Fußzeilen sowie Notizen werden weggelassen. Ein Link, der ein Programm starten oder ein Skript ausführen würde, wird als reiner Text gespeichert.

## Als E-Book speichern

Ein **E-Book** ist ein Buch, das Sie auf einem E-Reader, einem Smartphone oder einem Tablet lesen. Die Datei ist ein **EPUB**. Der Text passt sich jeder Bildschirmgröße an, sodass der Leser die Schrift vergrößern oder verkleinern kann.

1. Klicken Sie auf **Datei > Exportieren > Als E-Book (EPUB) speichern**.
2. Prüfen Sie **Titel** und **Autor**. Sie stammen zunächst aus den Eigenschaften des Dokuments (**Datei > Info**). Sie können sie nur für dieses Buch ändern.
3. Aktivieren Sie **Erstes Bild als Titelbild verwenden**, wenn das erste Bild im Dokument das Titelbild sein soll. Ohne diese Option hat das Buch kein Titelbild.
4. Klicken Sie auf **OK**, und wählen Sie dann den Speicherort der Datei.

So entsteht das Buch:

- Jede **Überschrift 1** beginnt ein neues Kapitel. Der Text vor der ersten Überschrift 1 bildet ein eigenes Kapitel.
- Das **Inhaltsverzeichnis** zeigt jede Überschrift 1, 2 und 3, und der Leser kann zu jeder springen. Kleinere Überschriften stehen im Buch, aber nicht im Inhaltsverzeichnis.
- Bilder und Tabellen bleiben dort, wo Sie sie platziert haben. Der Alternativtext eines Bildes bleibt bei ihm, sodass ein Screenreader beschreiben kann, was es zeigt.
- Fuß- und Endnoten stehen am Ende des Kapitels, in dem sie sich befinden. Jede Notiz hat einen Link zurück zur Stelle im Text, und jede Nummer im Text ist ein Link zu ihrer Notiz.

Ein Buch unterliegt Grenzen, damit eine beschädigte Datei kein riesiges Buch erzeugen kann: bis zu 500 Kapitel, 4.000 Zeilen im Inhaltsverzeichnis, 1.000 Bilder (keines größer als 32 MB) und 20.000 Notizen. Alles, was über eine Grenze hinausgeht, bleibt im letzten Kapitel oder wird zu reinem Text, und Ihre Wörter gehen nie verloren: Ein Bild jenseits der Grenze wird durch seinen Alternativtext ersetzt, und eine Notiz jenseits der Grenze behält kein Erscheinungsbild. Ein Bild, das ein Lesegerät nicht anzeigen kann (eine Metadatei, eine Bitmap oder ein TIFF), wird in ein PNG umgewandelt. Wird dasselbe gespeicherte Dokument erneut exportiert, entsteht dasselbe Buch, sodass ein Leser seine Stelle behält.

## Ein PDF mit Kennwort schützen

Klicken Sie im Feld **Als PDF exportieren** auf **Mit Kennwort verschlüsseln…**. Geben Sie das Kennwort zweimal ein. Wer das PDF öffnet, muss dann das Kennwort eingeben. Das Kennwort schützt die Datei wirklich: Die Seiten werden mit starker Verschlüsselung (AES-256) unlesbar gemacht, und niemand kann sie ohne Kennwort lesen.

Sie können außerdem **Drucken, Kopieren und Bearbeiten einschränken** aktivieren, ein zweites Kennwort vergeben und festlegen, was erlaubt ist. Diese Einschränkungen sind nur eine Bitte. Die meisten PDF-Leser halten sich daran, sie hindern aber niemanden, der sie umgehen will. Verlassen Sie sich deshalb nicht darauf, eine Datei vertraulich zu halten.

Ein vergessenes Kennwort lässt sich nicht wiederherstellen, bewahren Sie es daher sicher auf. Das Kennwort gilt nur für dieses eine PDF und wird nie gespeichert. Solange ein Kennwort gesetzt ist, ist **PDF/A** im Feld ausgeschaltet, weil eine PDF/A-Datei kein Kennwort haben kann.

## Ein PDF/A erstellen

Aktivieren Sie im Feld **Als PDF exportieren** die Option **PDF/A, zur langfristigen Aufbewahrung**. Eine PDF/A-Datei (PDF/A-1b) enthält jede Schriftart, die sie verwendet, benennt ihre Farben und folgt einem Standard für die Aufbewahrung über viele Jahre. Sie kann für Screenreader gekennzeichnet sein, darf aber kein Kennwort haben.

## Eine E-Mail erstellen

Klicken Sie auf **Datei > Exportieren > E-Mail erstellen**, um eine Nachrichtendatei (.eml) zu erstellen. Es wird nichts gesendet. Sie wählen, was in die Nachricht kommt: das Dokument, das Dokument als PDF oder die angezeigten Seiten als Bilder in der Nachricht (die ersten 30 Seiten). Öffnen Sie die Datei in Ihrem E-Mail-Programm, tragen Sie den Empfänger ein, und senden Sie sie. Für ein PDF können Sie im Feld auf **Mit Kennwort verschlüsseln…** klicken. Teilen Sie das Kennwort auf einem anderen Weg mit als in der Nachricht.

## Schriftarten in der Datei

Eine .docx-Datei kann die Schriftarten enthalten, in denen ihr Text gesetzt ist. So sieht das Dokument so aus, wie sein Autor es gestaltet hat, selbst auf einem Computer, auf dem diese Schriftarten fehlen. JeffWrite liest sie, wenn es die Datei öffnet. Sie werden nur für dieses Dokument verwendet, solange es geöffnet ist. Sie werden nie auf Ihrem Computer installiert, kein anderes Dokument und kein anderes Programm sieht sie, und sie sind weg, sobald Sie das Dokument schließen. Eine Schriftart, die die Datei mitbringt, gilt nicht als fehlende Schriftart.

JeffWrite verwendet keine Schriftart, deren Lizenz das Einbetten verbietet, keine beschädigte Schriftart und keine Schriftart über den ersten 64 in einer Datei. Tritt das ein, sagt die Meldung beim Öffnen der Datei das, und der Text wird in einer ähnlichen Schriftart angezeigt. Die Datei behält ihre Schriftarten so, wie sie beim Speichern waren.

Um die Schriftarten, die Ihr Text verwendet, in den gespeicherten .docx-Dateien mitzuspeichern, klicken Sie auf **Datei > Optionen**, öffnen die Seite **Speichern** und aktivieren **Schriftarten in der Datei speichern**. Die Option ist zunächst ausgeschaltet. JeffWrite fügt dann beim Speichern einer .docx-Datei die mitgelieferten Schriftarten hinzu, die der Text verwendet, in jedem Schnitt, den das Dokument nutzt. Es fügt nie eine Schriftart hinzu, deren Lizenz das nicht erlaubt, und wenn es eine auslässt, nennt die Meldung nach dem Speichern deren Namen. Die Datei wird dadurch größer, und höchstens 64 Schriftarten und 256 MB passen in eine Datei.

## Siehe auch

- [Willkommen bei JeffWrite](start)
- [Drucken](print)
- [JeffWrite mit der Tastatur verwenden](keyboard)
