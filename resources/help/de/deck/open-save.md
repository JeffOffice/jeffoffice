# Präsentationen öffnen und speichern
<!-- keywords: Makros, makrofähig, pptm, potm, ppsm, öffnen, speichern, speichern unter, otp, LibreOffice, nicht übernommen, schließen, neu, zuletzt verwendete Dateien, angeheftet, Dateitypen, pptx, potx, ppsx, ppt, odp, Vorlage, Bildschirmpräsentation, umbenennen, Strg+S, Sicherung, Sicherungskopie, Dateiformate, alte Dateien, OpenDocument-Präsentation, behalten, nicht angezeigt, Schriftarten, Schriftarten einbetten, eingebettete Schriftarten, fehlende Schriftart, Kopie speichern, schreibgeschützt, nur lesen, als Kopie öffnen, neues Fenster, Sicherungskopie erstellen, Meine Vorlagen, als Vorlage speichern, reparieren, öffnen und reparieren, beschädigt, Dateiversion -->

JeffDeck speichert Ihre Arbeit in .pptx-Dateien und in .odp-Dateien und öffnet mehrere Arten von Präsentationsdateien.

## Neue Präsentation beginnen

Drücken Sie Strg+N. Ein neues Fenster öffnet sich mit einer leeren Präsentation. Oder klicken Sie auf **Datei > Neu** und dann auf **Leere Präsentation**. Wenn das Fenster, in dem Sie gerade arbeiten, eine neue Präsentation enthält, die noch nicht bearbeitet wurde, ersetzt die leere Präsentation sie. Andernfalls öffnet sie sich in einem eigenen Fenster.

## Speichern

Drücken Sie Strg+S oder klicken Sie auf **Datei > Speichern**. Beim ersten Mal fragt JeffDeck nach einem Namen und einem Speicherort. Danach ersetzt Speichern die Datei durch Ihren neuesten Stand. Eine Meldung unten zeigt „Gespeichert“ und den Dateinamen an.

Ein Stern (*) nach dem Namen in der Titelleiste bedeutet, dass Sie ungespeicherte Änderungen haben. Speichern Sie oft. Wenn JeffDeck unerwartet beendet wird, lesen Sie [Nicht gespeicherte Arbeit wiederherstellen](recover).

Wenn eine Meldung besagt, dass einige Objekte „in dieser Dateiart noch nicht gespeichert werden können“, wird die Datei gespeichert, JeffDeck konnte diese Objekte aber nicht schreiben. Bewahren Sie auch die ursprüngliche Datei auf. Wenn Sie eine .odp-Datei speichern, nennt die Meldung, was diese Dateiart nicht enthalten kann. Der Abschnitt „Als .odp-Datei speichern“ weiter unten beschreibt, was sie nicht enthalten kann.

## Mit neuem Namen oder anderer Art speichern

Klicken Sie auf **Datei > Speichern unter** oder drücken Sie F12. Geben Sie einen Namen ein, wählen Sie die Art und klicken Sie auf **Speichern**. Zur Auswahl stehen:

- **Präsentation (*.pptx)** ist die übliche Wahl.
- **Vorlage (*.potx)** speichert die Folien als Muster, aus dem neue Präsentationen begonnen werden.
- **Bildschirmpräsentation (*.ppsx)** speichert eine Präsentation zum Abspielen.
- **Präsentation mit Makros (*.pptm)**, **Vorlage mit Makros (*.potm)** und **Bildschirmpräsentation mit Makros (*.ppsm)** sind dieselben drei Arten für eine Präsentation, die **Makros** enthält. Ein Makro ist ein kleines Programm, das zu einer Datei gehört. JeffDeck führt Makros nie aus und liest oder zeigt sie auch nicht an. Wenn Sie eine dieser Dateien öffnen und in derselben Art speichern, bleiben die Makros unverändert erhalten. Speichern Sie sie als .pptx, .potx oder .ppsx, werden die Makros nicht übernommen, und JeffDeck teilt Ihnen das mit. Eine Präsentation ohne Makros kann ebenfalls in diesen Arten gespeichert werden, sie hat aber keine Makros, die erhalten bleiben könnten. Sind die Makros in einer Datei zu groß, um sie zu behalten (mehr als 32 MB in einem Teil oder 64 MB insgesamt), lässt JeffDeck sie weg und meldet dies beim Öffnen.
- **OpenDocument-Präsentation (*.odp)** speichert die Folien in dem Dateityp, den LibreOffice und andere kostenlose Programme verwenden.
- **OpenDocument-Präsentationsvorlage (*.otp)** ist die Vorlagenform dieser Art.

Wenn Sie die Endung weglassen, fügt JeffDeck die passende Endung hinzu. Nach dem Speichern zeigt die Titelleiste den neuen Namen, und Sie arbeiten in der neuen Datei weiter.

Eine Präsentation, die Sie aus einer Vorlage geöffnet haben, wird als neue Präsentation gespeichert: **Speichern** fragt nach einem Namen, damit die Vorlage unverändert bleibt. Dasselbe gilt für eine Präsentation, die Sie aus einer älteren .ppt-, .pps- oder .pot-Datei geöffnet haben. Eine Präsentation, die Sie aus einer .odp-Datei geöffnet haben, wird wieder als .odp-Datei gespeichert, und zwar über dieselbe Datei.

## Kopie speichern

Klicken Sie auf **Datei > Kopie speichern** und wählen Sie einen Namen. JeffDeck schreibt die Präsentation in diese Datei, und Sie arbeiten in der bisherigen weiter. Ihr Name und die ungespeicherten Änderungen bleiben wie zuvor.

## Sicherungskopie behalten

Klicken Sie auf **Datei > Optionen** und aktivieren Sie auf der Registerkarte **Allgemein** die Option **Immer Sicherungskopie erstellen**. Bei jedem Speichern kopiert JeffDeck zuerst die alte Datei in eine Datei mit dem Namen „Sicherung von“ plus dem Namen der Datei, im selben Ordner. Kann die Kopie nicht erstellt werden, fragt das Programm, ob ohne sie gespeichert werden soll. Die Antwort ist Nein, außer Sie sagen Ja, und die Datei bleibt unverändert.

## Als Vorlage speichern

Eine Vorlage ist eine Präsentation, die Sie als Ausgangspunkt verwenden. Klicken Sie auf **Datei > Als Vorlage speichern** und geben Sie einen Namen ein. Die Vorlage (eine **.potx**-Datei) landet unter **Meine Vorlagen**, Ihre Präsentation bleibt unverändert. Um eine neue Präsentation aus der Vorlage zu beginnen, klicken Sie auf **Datei > Neu** und dann auf die Vorlage unter **Meine Vorlagen**. Die neue Präsentation hat noch keine eigene Datei, daher bleibt die Vorlage unverändert. Um eine Vorlage aus der Liste zu entfernen, klicken Sie sie mit der rechten Maustaste an und wählen **Aus Meine Vorlagen entfernen**.

## Öffnen

Drücken Sie Strg+O, um sofort eine Datei auszuwählen. Oder klicken Sie auf **Datei > Öffnen** und dann auf **Durchsuchen** oder auf einen Namen unter **Angeheftet** oder **Zuletzt verwendete Präsentationen**.

Die Datei öffnet sich in diesem Fenster, wenn es eine neue Präsentation enthält, die noch nicht bearbeitet wurde. Andernfalls öffnet sie sich in einem eigenen Fenster.

Klicken Sie einen Namen in der Liste mit der rechten Maustaste an, um ihn **An Liste anheften** (er bleibt oben), **Von Liste lösen** oder **Aus Liste entfernen**. Ein grau dargestellter Name bedeutet, dass JeffDeck die Datei derzeit nicht finden kann.

## Weitere Möglichkeiten zum Öffnen

Auf der Seite **Öffnen** klicken Sie auf **Weitere Möglichkeiten zum Öffnen**. Sie können auch einen Namen in der Liste „Zuletzt verwendet“ mit der rechten Maustaste anklicken.

- **Schreibgeschützt öffnen** öffnet die Präsentation nur zum Lesen. Sie können sie ansehen, durch die Folien blättern und kopieren, aber nichts ändern. Die Titelleiste zeigt „Schreibgeschützt“. Wenn Sie **Speichern** drücken, fragt JeffDeck nach einem neuen Namen, damit die geöffnete Datei unverändert bleibt.
- **Als Kopie öffnen** öffnet die Folien als neue Präsentation ohne eigene Datei. **Speichern** fragt, wo sie abgelegt werden soll.
- **In neuem Fenster öffnen** öffnet die Datei in einem eigenen Fenster, auch wenn das Fenster, in dem Sie gerade arbeiten, leer ist.
- **Öffnen und reparieren** dient für eine beschädigte .pptx- oder .ppt-Datei, etwa eine, die beim Kopieren abgeschnitten wurde. JeffDeck stellt so viel wie möglich wieder her: Es liest jeden Teil, den es lesen kann, behält einen Teil, der mitten im Vorgang abbrach, bis zu der Stelle, an der er abbrach, und lässt einen Teil weg, den es nicht lesen kann. Bei einer alten .ppt-Datei findet es die Folien anhand ihres Inhalts, wenn die Listen, die ihren Ort angeben, beschädigt oder verloren sind. Sind die Listen beschädigt, die angeben, wie die Teile der Datei zusammengehören, nimmt das Programm jeden Teil als Fortsetzung des vorherigen und zeigt an, was es dort findet. Dieser Teil stammt möglicherweise aus einer älteren Kopie der Präsentation oder aus einem anderen Teil der Datei. Deshalb nennt die Meldung die Folie, bei der er beginnt, und bittet Sie, ihn mit einer Sicherungskopie zu vergleichen, falls Sie eine haben. Liegt die Vermutung vor der ersten Folie, meldet die Meldung, dass die ganze Präsentation zusammengesetzt wurde. Konnten Bilder nicht vollständig wiederhergestellt werden, sagt die Meldung das ebenfalls. Ist die Liste verloren, die die Reihenfolge der Folien angibt, erscheinen die Folien in der Reihenfolge, in der sie gespeichert wurden, was nicht unbedingt ihre frühere Reihenfolge ist. Eine Datei mit Kennwort lässt sich nicht reparieren. Die reparierten Folien öffnen sich als Kopie mit dem Namen „Repariert“ plus dem Dateinamen, und eine Meldung teilt mit, was getan wurde. Die beschädigte Datei wird nicht verändert.

## Dateien mit Kennwort

Eine **.pptx**- oder **.odp**-Datei, die ein Kennwort verlangt, öffnet sich wie gewohnt: JeffDeck fragt nach dem Kennwort, und Sie können es erneut versuchen, wenn es nicht stimmt, oder auf **Abbrechen** klicken. Die Datei bleibt beim Speichern geschützt. Um das Kennwort zu ändern oder zu entfernen, verwenden Sie **Datei > Info > Mit Kennwort verschlüsseln** (siehe Die Seite „Datei“). Eine als .odp-Datei gespeicherte Kopie behält das Kennwort ebenfalls.

## Schriftarten in der Datei

Eine Schriftart ist die Form der Buchstaben. Nicht jeder Computer hat jede Schriftart. Fehlt einem Computer eine Schriftart, die Ihre Folien verwenden, zeichnet er die Buchstaben in einer anderen Schriftart. Dann können die Folien anders aussehen.

JeffDeck kann die Schriftarten, die Ihre Folien verwenden, in die Datei einbetten. Dann sehen die Folien auf jedem Computer gleich aus. Das nennt man Einbetten. JeffDeck tut dies bei jedem Speichern. Um es auszuschalten, klicken Sie auf **Datei > Optionen**, öffnen die Registerkarte **Speichern** und deaktivieren **Schriftarten in der Datei einbetten**.

- JeffDeck bettet nur die Schriftarten ein, die mit ihm mitgeliefert werden, etwa Fraunces, Lato und Open Sans. Diese hat nicht jeder Computer. Schriftarten, die jeder Computer hat, etwa Calibri oder Arial, bettet es nie ein. Eine Schriftart, deren Lizenz das Kopieren in eine Datei untersagt, lässt es weg.
- JeffDeck bettet jeden Schnitt ein, den die Folien verwenden: normal, fett, kursiv und fett kursiv. Verwenden die Folien nur den normalen Schnitt, wird nur dieser eingebettet.
- JeffDeck bettet jeden Buchstaben jeder Schriftart ein, nicht nur die verwendeten. So kann eine Person, die die Datei öffnet, die Wörter trotzdem ändern.
- Die Datei wird größer. Jeder Schnitt einer Schriftart fügt etwa 40 bis 700 KB hinzu (ein KB ist tausend Byte). Beim Speichern wird die Datei komprimiert, daher wächst sie um etwa die Hälfte davon.

Öffnen Sie eine Datei mit eingebetteten Schriftarten, verwendet JeffDeck diese, solange die Präsentation geöffnet ist. Die Folien sehen so aus, wie sie erstellt wurden. JeffDeck installiert die Schriftarten nicht auf Ihrem Computer und kopiert sie nirgendwohin. Sie gehören nur zu dieser Präsentation: Sie erscheinen nicht in Ihren Schriftartenlisten, und keine andere Präsentation verwendet sie. Sie verschwinden, wenn Sie die Präsentation schließen. Hat Ihr Computer eine Schriftart bereits, verwendet JeffDeck Ihre eigene Kopie.

JeffDeck liest Schriftarten aus .pptx-Dateien, die mit anderen Präsentationsprogrammen erstellt wurden, auch wenn das Programm sie komprimiert hat. Auch aus .odp-Dateien liest es Schriftarten.

Eine Datei kann eine Schriftart enthalten, die JeffDeck nicht hat. Beim Speichern schreibt JeffDeck diese Schriftart wieder in die Datei, solange die Folien sie noch verwenden. Das geschieht unabhängig davon, ob **Schriftarten in der Datei einbetten** aktiviert ist. Ist eine Schriftart in einer Datei beschädigt oder nicht lesbar, sagt die Meldung beim Öffnen der Datei das.

## Dateiarten, die JeffDeck liest

- **.pptx, .potx und .ppsx** sind ein Format in drei Formen: Präsentation, Vorlage und Bildschirmpräsentation. JeffDeck liest und schreibt alle drei.
- **.ppt, .pps und .pot** sind die älteren Arten. JeffDeck liest sie, kann sie aber nicht schreiben. **Speichern** fragt deshalb nach einem neuen Namen und speichert eine .pptx-Datei (bei .pps eine .ppsx-Datei). Die Originaldatei wird nie überschrieben.
- **.odp und .otp** sind OpenDocument-Präsentationen und ihre Vorlagen. JeffDeck liest und schreibt beide. Eine hier geöffnete .odp-Datei wird als .odp gespeichert. Eine .otp-Datei ist eine Vorlage, daher fragt **Speichern** nach einem neuen Namen und schlägt eine .odp-Datei vor.

Kann ein Teil einer Datei nicht gelesen werden, öffnet JeffDeck den Rest und listet auf, was es ausgelassen hat. Kann die ganze Datei nicht gelesen werden, nennt es den Grund.

## Als .odp-Datei speichern

Eine .odp-Datei öffnet sich in LibreOffice Impress mit Ihren Folien, Mastern, Bildern, Notizen und Kommentaren sowie mit dem Erscheinungsbild, das JeffDeck anzeigt. Sie enthält Animationen, Folienübergänge, zielgruppenorientierte Präsentationen und die Einstellungen für die Bildschirmpräsentation. Die Schriftart jedes Wortes wird mit ihrem Namen gespeichert, daher zeigt ein Computer ohne diese Schriftart eine andere an.

Beim Öffnen einer von JeffDeck gespeicherten .odp-Datei kehren die Kommentare mit ihren Antworten zurück, ebenso die Animationen mit einer Standardart (Eingangs-, Ausgangs- und Hervorhebungseffekte mit Start, Verzögerung, Dauer, Werten und Ausblenden nach dem Effekt), Bewegungspfade (ein gezeichneter Pfad bleibt auf vier Nachkommastellen der Folie erhalten), Effekte, die beim Klick auf ein Objekt starten, Effekte auf einzelne Absätze, die zielgruppenorientierten Präsentationen und die Art der Wiedergabe: als Vortragender, in einem Fenster oder als Kiosk, mit Endlosschleife, Animationen und Anzeigedauern ein oder aus, die erste anzuzeigende Folie und eine abzuspielende zielgruppenorientierte Präsentation. Einige Dinge kehren nicht zurück, und JeffDeck nennt sie beim Speichern: Effekte, die keine Standardart sind, ein Bewegungspfad, der sich außerdem dreht, vergrößert oder ausgeblendet wird, Töne sowie Effekte, die Wort für Wort oder Buchstabe für Buchstabe aufgebaut werden, die Stiftfarben und die Farbe des Laserpointers, die Auswahl für Erzählung und Bildlaufleiste, die letzte Folie eines Bereichs und die Markierung „erledigt“ bei einem Kommentar. Öffnen Sie eine Datei aus einem anderen Programm, behält JeffDeck die Animationen, für die es eine Entsprechung hat, und die Meldung nach dem Öffnen zählt die ausgelassenen.

Eine .odp-Datei bietet keinen Platz für einige Dinge. JeffDeck listet sie nach dem Speichern in der Meldung unten im Fenster auf:

- **Diagramme, Schaubilder und Formeln** werden als Bilder gespeichert. Sie können sie sehen, aber in der .odp-Datei nicht ihre Zahlen oder Teile bearbeiten.
- **Abschnitte** werden nicht gespeichert.
- **Abschrägungen und innere Schatten** werden weggelassen, ebenso Leuchten und Spiegelungen bei Wörtern. Ein Schatten auf Wörtern bleibt erhalten. Eine Spiegelung bei einer Form, eine Linie mit Farbverlauf, eine Linie aus zwei oder drei Strichen und die Größe eines Schattens bleiben in einer Form erhalten, die nur JeffDeck liest. Andere Programme zeigen die Form ohne Spiegelung, die Linie in ihrer ersten Farbe, als einzelnen Strich und den Schatten in der Größe des Objekts.
- **Animationseffekte**, die beim Klick auf ein Objekt starten, und Effekte, die eine Farbe ändern, werden weggelassen. Ebenso die Farbe, auf die ein Objekt nach seinem Effekt abgedunkelt wird: Der Effekt bleibt, und das Objekt behält seine eigene Farbe. Text, der Wort für Wort oder Buchstabe für Buchstabe animiert ist, wird als eine Animation des ganzen Textes gespeichert. Ein Klick auf einen Film, um ihn anzuhalten oder erneut abzuspielen, bleibt erhalten.
- **Ein Film oder Ton, der aus einer anderen Datei verknüpft ist**, nicht in der Präsentation gespeichert, behält seine Adresse und sein Vorschaubild in der .odp-Datei. LibreOffice spielt ihn ab, wenn es die Datei findet. Filme und Töne, die in der Präsentation enthalten sind, werden in der .odp-Datei gespeichert und spielen ab.

Bewahren Sie Ihre .pptx-Datei auf, falls Sie diese Dinge zurückbenötigen.

## Was behalten, aber nicht angezeigt wird

Manche Teile einer Datei kann JeffDeck noch nicht anzeigen oder ändern. Es behält sie zusammen mit ihren Folien und schreibt sie beim Speichern zurück, damit sie nicht verloren gehen. Dazu gehören Animationen, die in der Bildschirmpräsentation abgespielt werden, Filme und Töne, die noch nicht abgespielt werden, sowie ein Übergangseffekt, für den JeffDeck keine Entsprechung hat und der als Einblenden abgespielt wird. Diagramme und Schaubilder werden so angezeigt, wie sie gespeichert wurden. Siehe [Willkommen bei JeffDeck](start).

## Siehe auch

- [Nicht gespeicherte Arbeit wiederherstellen](recover)
- [Die Seite „Datei“](file-screen)
- [Folien aus einer anderen Präsentation wiederverwenden](reuse)
- [Drucken, PDF und Folienbilder](printing)
