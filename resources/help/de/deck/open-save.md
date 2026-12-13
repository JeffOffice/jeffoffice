# Präsentationen öffnen und speichern
<!-- keywords: Makros, makrofähig, pptm, potm, ppsm, öffnen, speichern, speichern unter, otp, LibreOffice, nicht übernommen, schließen, neu, zuletzt verwendet, angeheftet, Dateitypen, pptx, potx, ppsx, ppt, odp, Vorlage, Bildschirmpräsentation, umbenennen, Strg+S, Sicherung, Sicherungskopie, Dateiformate, alte Dateien, OpenDocument-Präsentation, behalten, nicht angezeigt, Schriftarten, Schriftarten einbetten, eingebettete Schriftarten, fehlende Schriftart, Kopie speichern, schreibgeschützt, nur lesen, als Kopie öffnen, neues Fenster, Sicherungskopie erstellen, Meine Vorlagen, als Vorlage speichern, reparieren, öffnen und reparieren, beschädigt -->

JeffDeck speichert Ihre Arbeit in .pptx-Dateien und in .odp-Dateien und öffnet mehrere Arten von Präsentationsdateien.

## Neue Präsentation beginnen

Drücken Sie Strg+N. Ein neues Fenster mit einer leeren Präsentation öffnet sich. Oder klicken Sie auf **Datei > Neu** und dann auf **Leere Präsentation**. Wenn das aktuelle Fenster eine neue, noch unbearbeitete Präsentation enthält, ersetzt die leere Präsentation sie. Andernfalls öffnet sie sich in einem eigenen Fenster.

## Speichern

Drücken Sie Strg+S, oder klicken Sie auf **Datei > Speichern**. Beim ersten Mal fragt JeffDeck nach einem Namen und einem Speicherort. Danach ersetzt **Speichern** die Datei durch Ihre neueste Fassung. Eine Meldung unten zeigt „Gespeichert“ und den Namen der Datei.

Ein Stern (*) nach dem Namen in der Titelleiste bedeutet, dass Sie nicht gespeicherte Änderungen haben. Speichern Sie oft. Wenn JeffDeck unerwartet abbricht, lesen Sie [Nicht gespeicherte Arbeit wiederherstellen](recover).

Wenn eine Meldung besagt, dass einige Objekte „in dieser Dateiart noch nicht gespeichert werden können“, wurde die Datei gespeichert, JeffDeck konnte diese Objekte aber nicht schreiben. Bewahren Sie auch die ursprüngliche Datei auf. Beim Speichern einer .odp-Datei listet die Meldung auf, was diese Dateiart nicht enthalten kann. Der Abschnitt „Als .odp-Datei speichern“ weiter unten erklärt, was sie nicht enthalten kann.

## Mit neuem Namen oder anderer Art speichern

Klicken Sie auf **Datei > Speichern unter**, oder drücken Sie F12. Geben Sie einen Namen ein, wählen Sie die Art, und klicken Sie auf **Speichern**. Zur Auswahl stehen:

- **Präsentation (*.pptx)** ist die übliche Wahl.
- **Vorlage (*.potx)** speichert die Folien als Muster, aus dem neue Präsentationen erstellt werden.
- **Bildschirmpräsentation (*.ppsx)** speichert eine Präsentation zum Abspielen.
- **Präsentation mit Makros (*.pptm)**, **Vorlage mit Makros (*.potm)** und **Bildschirmpräsentation mit Makros (*.ppsm)** sind dieselben drei Arten für eine Präsentation mit **Makros**. Ein Makro ist ein kleines Programm, das einer Datei beiliegt. JeffDeck führt Makros nie aus und liest oder zeigt sie auch nicht an. Wenn Sie eine dieser Dateien öffnen und in derselben Art speichern, bleiben die Makros unverändert erhalten. Speichern Sie sie als .pptx, .potx oder .ppsx, werden die Makros nicht übernommen, und JeffDeck weist Sie darauf hin. Eine Präsentation ohne Makros kann ebenfalls in diesen Arten gespeichert werden, enthält dann aber keine Makros, die erhalten bleiben könnten. Sind die Makros einer Datei zu groß, um sie zu behalten (mehr als 32 MB in einem Teil oder 64 MB insgesamt), lässt JeffDeck sie weg und meldet dies beim Öffnen.
- **OpenDocument-Präsentation (*.odp)** speichert die Folien in dem Dateityp, den LibreOffice und andere freie Programme verwenden.
- **OpenDocument-Präsentationsvorlage (*.otp)** ist die Vorlagenform dieses Typs.

Wenn Sie die Endung weglassen, ergänzt JeffDeck die passende Endung. Nach dem Speichern zeigt die Titelleiste den neuen Namen, und Sie arbeiten in der neuen Datei weiter.

Eine Präsentation, die Sie aus einer Vorlage geöffnet haben, wird als neue Präsentation gespeichert: **Speichern** fragt nach einem Namen, damit die Vorlage unverändert bleibt. Dasselbe gilt für eine Präsentation aus einer älteren Datei mit der Endung .ppt, .pps oder .pot. Eine Präsentation, die Sie aus einer .odp-Datei geöffnet haben, wird wieder als .odp-Datei an derselben Stelle gespeichert.

## Kopie speichern

Klicken Sie auf **Datei > Kopie speichern** und wählen Sie einen Namen. JeffDeck schreibt die Präsentation in diese Datei, und Sie arbeiten in der bisherigen weiter. Ihr Name und Ihre nicht gespeicherten Änderungen bleiben unverändert.

## Sicherungskopie erstellen

Klicken Sie auf **Datei > Optionen** und aktivieren Sie auf der Registerkarte **Allgemein** die Option **Immer Sicherungskopie erstellen**. Bei jedem Speichern kopiert JeffDeck zuerst die alte Datei in eine Datei mit dem Namen „Sicherung von“ plus dem bisherigen Namen, im selben Ordner. Lässt sich die Kopie nicht erstellen, fragt das Programm, ob ohne Kopie gespeichert werden soll. Die Antwort ist Nein, es sei denn, Sie sagen Ja, und die Datei bleibt unverändert.

## Als Vorlage speichern

Eine Vorlage ist eine Präsentation, die Sie als Ausgangspunkt verwenden. Klicken Sie auf **Datei > Als Vorlage speichern** und geben Sie einen Namen ein. Die Vorlage (eine **.potx**-Datei) wird unter **Meine Vorlagen** abgelegt, Ihre Präsentation bleibt unverändert. Um eine neue Präsentation aus der Vorlage zu beginnen, klicken Sie auf **Datei > Neu** und dann auf die Vorlage unter **Meine Vorlagen**. Die neue Präsentation hat noch keine eigene Datei, daher bleibt die Vorlage unverändert. Um eine Vorlage aus der Liste zu entfernen, klicken Sie sie mit der rechten Maustaste an und wählen **Aus Meine Vorlagen entfernen**.

## Öffnen

Drücken Sie Strg+O, um sofort eine Datei auszuwählen. Oder klicken Sie auf **Datei > Öffnen** und dann auf **Durchsuchen** oder auf einen Namen unter **Angeheftet** oder **Zuletzt verwendete Präsentationen**.

Die Datei öffnet sich in diesem Fenster, wenn es eine neue, noch unbearbeitete Präsentation enthält. Andernfalls öffnet sie sich in einem eigenen Fenster.

Klicken Sie einen Namen in der Liste mit der rechten Maustaste an, um ihn **An Liste anheften** (er bleibt oben), **Von Liste lösen** oder **Aus Liste entfernen**. Ein grau dargestellter Name bedeutet, dass JeffDeck diese Datei jetzt nicht finden kann.

## Weitere Möglichkeiten zum Öffnen

Klicken Sie auf der Seite **Öffnen** auf **Weitere Möglichkeiten zum Öffnen**. Sie können auch einen Namen in der Liste der zuletzt verwendeten Dateien mit der rechten Maustaste anklicken.

- **Schreibgeschützt öffnen** öffnet die Präsentation nur zum Lesen. Sie können sie ansehen, durch die Folien blättern und kopieren, aber nichts ändern. Die Titelleiste zeigt „Schreibgeschützt“. Wenn Sie **Speichern** drücken, fragt JeffDeck nach einem neuen Namen, damit die geöffnete Datei unverändert bleibt.
- **Die Leiste oben in einer nur zum Lesen geöffneten Datei** nennt in einem Satz den Grund und das nächste Vorgehen. Sie beginnt mit **Schreibgeschützt** und hat die Schaltfläche **Kopie speichern**. Der Satz lautet einer der folgenden:
  - „Sie haben diese Datei mit „Schreibgeschützt öffnen“ geöffnet. Um Änderungen vorzunehmen, verwenden Sie „Kopie speichern“.“
  - „Diese Datei stammt aus dem Internet oder von einem anderen Computer. Wenn Sie ihr vertrauen, wählen Sie „Bearbeitung aktivieren“.“ Die Leiste hat außerdem die Schaltfläche **Bearbeitung aktivieren**.
  - „Der Autor hat diese Datei als final markiert. Um Änderungen vorzunehmen, gehen Sie zu Datei, Info, und wählen Sie „Als final markiert“.“
  - „Diese Datei wird immer schreibgeschützt geöffnet. Um Änderungen vorzunehmen, gehen Sie zu Datei, Info, und wählen Sie „Wird immer schreibgeschützt geöffnet“.“
  - „Diese Datei kann hier nicht geändert werden. Um Änderungen vorzunehmen, verwenden Sie „Kopie speichern“.“
- **Als Kopie öffnen** öffnet die Folien als neue Präsentation ohne eigene Datei. **Speichern** fragt, wohin sie gelegt werden soll.
- **In neuem Fenster öffnen** öffnet die Datei in einem eigenen Fenster, selbst wenn das aktuelle Fenster leer ist.
- **Öffnen und reparieren** ist für eine beschädigte .pptx- oder .ppt-Datei gedacht, zum Beispiel eine, die beim Kopieren abgebrochen wurde. JeffDeck rettet, so viel es kann: Es liest jeden Teil, den es lesen kann, behält einen abgebrochenen Teil bis zu der Stelle, an der er abbricht, und lässt einen Teil weg, den es nicht lesen kann. Bei einer alten .ppt-Datei findet das Programm die Folien anhand ihres Inhalts, wenn die Listen, die ihre Lage angeben, beschädigt oder verloren sind. Sind die Listen beschädigt, die angeben, wie die Teile der Datei zusammenpassen, nimmt das Programm jedes Teil als Fortsetzung des vorherigen und zeigt an, was es dort findet. Dieser Teil stammt möglicherweise aus einer älteren Fassung der Präsentation oder aus einem anderen Teil der Datei. Die Meldung nennt deshalb die Folie, an der er beginnt, und bittet Sie, ihn mit einer Sicherungskopie zu vergleichen, falls Sie eine haben. Liegt die Vermutung vor der ersten Folie, meldet die Meldung, dass die gesamte Präsentation zusammengesetzt wurde. Konnten Bilder nicht vollständig wiederhergestellt werden, sagt die Meldung das ebenfalls. Ist die Liste verloren, die die Reihenfolge der Folien angibt, erscheinen die Folien in der Reihenfolge, in der sie gespeichert wurden, was nicht unbedingt ihrer ursprünglichen Reihenfolge entspricht. Eine Datei mit Kennwort kann nicht repariert werden. Die reparierten Folien öffnen sich als Kopie mit dem Namen „Repariert“ plus dem ursprünglichen Namen, und eine Meldung beschreibt, was getan wurde. Die beschädigte Datei bleibt unverändert.

## Dateien mit Kennwort

Eine **.pptx**- oder **.odp**-Datei, die ein Kennwort verlangt, öffnet sich wie gewohnt: JeffDeck fragt nach dem Kennwort, Sie können es erneut versuchen, wenn es nicht stimmt, oder auf **Abbrechen** klicken. Die Datei bleibt beim Speichern geschützt. Um das Kennwort zu ändern oder zu entfernen, verwenden Sie **Datei > Info > Mit Kennwort verschlüsseln** (siehe Der Bereich „Datei“). Eine als .odp-Datei gespeicherte Kopie behält das Kennwort ebenfalls.

## Schriftarten in der Datei

Eine Schriftart ist die Form der Buchstaben. Nicht jeder Computer hat jede Schriftart. Fehlt einem Computer eine Schriftart, die Ihre Folien verwenden, zeichnet er die Buchstaben in einer anderen Schriftart. Dann können die Folien anders aussehen.

JeffDeck kann die Schriftarten, die Ihre Folien verwenden, in der Datei speichern. Dann sehen die Folien auf jedem Computer gleich aus. Das nennt man Einbetten. JeffDeck tut dies bei jedem Speichern. Zum Abschalten klicken Sie auf **Datei > Optionen**, öffnen die Registerkarte **Speichern** und deaktivieren **Schriftarten in der Datei einbetten**.

- JeffDeck bettet nur die Schriftarten ein, die mit JeffDeck mitgeliefert werden, zum Beispiel Fraunces, Lato und Open Sans. Diese haben andere Computer nicht. Es bettet nie eine Schriftart ein, die jeder Computer hat, etwa Calibri oder Arial. Eine Schriftart, deren Lizenz das Kopieren in eine Datei untersagt, lässt es weg.
- JeffDeck bettet jede Schnittart ein, die die Folien verwenden: normal, fett, kursiv und fett kursiv. Verwenden die Folien nur die normale Schnittart, wird nur diese eingebettet.
- JeffDeck bettet jeden Buchstaben jeder Schriftart ein, nicht nur die, die Sie verwendet haben. So kann eine Person, die die Datei öffnet, die Wörter weiterhin ändern.
- Die Datei wird größer. Jede Schnittart einer Schriftart fügt etwa 40 bis 700 KB hinzu (ein KB ist tausend Byte). Beim Speichern wird die Datei komprimiert, sodass sie um etwa die Hälfte davon wächst.

Beim Öffnen einer Datei mit eingebetteten Schriftarten verwendet JeffDeck diese, solange die Präsentation geöffnet ist. Die Folien sehen so aus, wie sie erstellt wurden. JeffDeck installiert die Schriftarten nicht auf Ihrem Computer und kopiert sie nirgendwohin. Sie gehören nur zu dieser Präsentation: Sie erscheinen nicht in Ihren Schriftartenlisten, und keine andere Präsentation verwendet sie. Beim Schließen der Präsentation verschwinden sie. Hat Ihr Computer bereits eine Schriftart, verwendet JeffDeck Ihre eigene Kopie.

JeffDeck liest Schriftarten aus .pptx-Dateien anderer Präsentationsprogramme, auch wenn das Programm sie komprimiert hat. Es liest auch Schriftarten aus .odp-Dateien.

Eine Datei kann eine Schriftart mitführen, die JeffDeck nicht besitzt. Beim Speichern schreibt JeffDeck diese Schriftart zurück in die Datei, solange die Folien sie noch verwenden. Das geschieht unabhängig davon, ob **Schriftarten in der Datei einbetten** aktiviert ist. Ist eine Schriftart in einer Datei beschädigt oder nicht lesbar, sagt die Meldung beim Öffnen der Datei das.

## Dateiarten, die JeffDeck liest

- **.pptx, .potx und .ppsx** sind ein Format in drei Formen: Präsentation, Vorlage und Bildschirmpräsentation. JeffDeck liest und schreibt alle drei.
- **.ppt, .pps und .pot** sind die älteren Formate. JeffDeck kann sie lesen, aber nicht schreiben. **Speichern** fragt daher nach einem neuen Namen und speichert eine .pptx-Datei (bei einer .pps-Datei eine .ppsx-Datei). Die Originaldatei wird nie überschrieben.
- **.odp und .otp** sind OpenDocument-Präsentationen und ihre Vorlagen. JeffDeck liest und schreibt beide. Eine hier geöffnete .odp-Datei wird wieder als .odp gespeichert. Eine .otp-Datei ist eine Vorlage, daher fragt **Speichern** nach einem neuen Namen und schlägt eine .odp-Datei vor.

Kann ein Teil einer Datei nicht gelesen werden, öffnet JeffDeck den Rest und listet auf, was es weggelassen hat. Kann die ganze Datei nicht gelesen werden, sagt es, warum.

## Als .odp-Datei speichern

Eine .odp-Datei öffnet sich in LibreOffice Impress mit Ihren Folien, Mastern, Bildern, Notizen und Kommentaren sowie mit dem Erscheinungsbild, das JeffDeck anzeigt. Sie enthält Animationen, Folienübergänge, benutzerdefinierte Bildschirmpräsentationen und die Einstellungen für die Bildschirmpräsentation. Die Schriftart jedes Wortes wird mit ihrem Namen gespeichert, sodass ein Computer ohne diese Schriftart eine andere anzeigt.

Wenn Sie eine von JeffDeck gespeicherte .odp-Datei öffnen, kommen die Kommentare mit ihren Antworten, die Animationen mit einer Standardart (Eingangs-, Ausgangs- und Hervorhebungseffekte mit Start, Verzögerung, Dauer, Werten und Ausblenden nach dem Effekt), Bewegungspfade (ein gezeichneter Pfad bleibt auf vier Nachkommastellen der Folie genau erhalten), Effekte, die beim Klicken auf ein Objekt starten, Effekte auf einzelne Absätze, die benutzerdefinierten Bildschirmpräsentationen und die Art der Wiedergabe wie gehabt zurück: Redner, Fenster oder Kiosk, Endlosschleife, Animationen und Anzeigedauern ein- oder ausgeschaltet, die erste anzuzeigende Folie und eine abzuspielende benutzerdefinierte Präsentation. Einige Dinge kommen nicht zurück, und JeffDeck nennt sie beim Speichern: Effekte, die keine Standardart sind, ein Bewegungspfad, der sich außerdem dreht, vergrößert oder ausblendet, Töne sowie wort- oder buchstabenweise Aufbauten von Effekten, die Farben von Stift und Laserpointer, die Auswahl bei Kommentierung und Bildlaufleiste, die letzte Folie eines Bereichs und die Markierung „erledigt“ bei einem Kommentar. Beim Öffnen einer Datei aus einem anderen Programm behält JeffDeck die Animationen, zu denen es eine Entsprechung hat, und die Meldung nach dem Öffnen zählt die weggelassenen.

Eine .odp-Datei bietet keinen Platz für einige Dinge. JeffDeck listet sie nach dem Speichern in der Meldung unten im Fenster auf:

- **Diagramme, Schaubilder und Gleichungen** werden als Bilder gespeichert. Sie können sie sehen, aber in der .odp-Datei nicht die Zahlen oder Teile bearbeiten.
- **Abschnitte** werden nicht gespeichert.
- **Facetten und innere Schatten** werden weggelassen, ebenso Leuchten und Spiegelungen auf Wörtern. Ein Schatten auf Wörtern bleibt erhalten. Eine Spiegelung auf einer Form, eine Linie mit Farbverlauf, eine Linie aus zwei oder drei Strichen und die Größe eines Schattens bleiben in einer Form erhalten, die nur JeffDeck liest. Ein anderes Programm zeigt die Form ohne Spiegelung, die Linie in ihrer ersten Farbe, als einzelnen Strich und den Schatten in der Größe des Objekts.
- **Animationseffekte**, die beim Klicken auf ein Objekt starten, und Effekte, die eine Farbe ändern, werden weggelassen. Ebenso die Farbe, auf die ein Objekt nach seinem Effekt abgedunkelt wird: Der Effekt bleibt, und das Objekt behält seine eigene Farbe. Text, der wort- oder buchstabenweise animiert wird, wird als eine Animation des gesamten Textes gespeichert. Ein Klick auf einen Film zum Anhalten oder erneuten Abspielen bleibt erhalten.
- **Ein verknüpfter Film oder Ton** aus einer anderen Datei, der nicht in der Präsentation gespeichert ist, behält seine Adresse und sein Vorschaubild in der .odp-Datei. LibreOffice spielt ihn ab, wenn es die Datei findet. Filme und Töne, die in der Präsentation enthalten sind, werden in der .odp-Datei gespeichert und abgespielt.

Bewahren Sie Ihre .pptx-Datei auf, wenn Sie diese Dinge zurückbrauchen.

## Was erhalten, aber nicht angezeigt wird

Manche Teile einer Datei kann JeffDeck noch nicht anzeigen oder ändern. Es behält sie mit ihren Folien und schreibt sie beim Speichern zurück, damit sie nicht verloren gehen. Dazu gehören Animationen, die in der Bildschirmpräsentation ablaufen, Filme und Töne, die noch nicht abgespielt werden, und ein Übergangseffekt, für den JeffDeck keine Entsprechung hat und der als Verblassen abläuft. Diagramme und Schaubilder werden so angezeigt, wie sie gespeichert wurden. Siehe [Willkommen bei JeffDeck](start).

## Siehe auch

- [Nicht gespeicherte Arbeit wiederherstellen](recover)
- [Der Bereich „Datei“](file-screen)
- [Folien aus einer anderen Präsentation wiederverwenden](reuse)
- [Drucken, PDF und Folienbilder](printing)
