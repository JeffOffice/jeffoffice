# Wörter suchen und ersetzen
<!-- keywords: erweiterte suche, klingt ähnlich, soundex, wortformen, alle formen eines wortes, satzzeichen ignorieren, leerzeichen ignorieren, sonderzeichen, absatzmarke, tabstopp, nach format suchen, format, fett, schriftart, formatvorlage, platzhalter, joker, muster, regulärer ausdruck, gruppen, trefferanzahl, alle treffer markieren, ersetzen, alle ersetzen, suchen, finden, wörter ändern, groß-/kleinschreibung, nur ganze wörter, weitersuchen, strg+f, strg+h, bearbeiten, bereich, ausgeblendeter text, rückgängig -->

Mit **Suchen** springen Sie zu Wörtern in Ihrem Dokument. Mit **Ersetzen** ändern Sie sie. Beide Funktionen arbeiten in einem Bereich rechts im Fenster.

## Wörter suchen

1. Drücken Sie **Strg+F**, oder klicken Sie auf **Start > Bearbeiten > Suchen**. Der Bereich **Suchen und Ersetzen** öffnet sich, und die Einfügemarke steht im Feld **Suchen nach**.
2. Geben Sie die gewünschten Wörter ein. Drücken Sie dann **Eingabe**, oder klicken Sie auf **Weitersuchen**.

JeffWrite beginnt an der Stelle, an der Ihre Einfügemarke steht. Es markiert die nächste Stelle, an der Ihre Wörter gefunden werden, und blättert die Seiten, damit Sie sie sehen. Diese Stelle heißt **Treffer**. Klicken Sie erneut auf **Weitersuchen**, um zum nächsten Treffer zu gelangen. Nach dem letzten Treffer springt die Suche zurück zum Anfang des Dokuments.

Während Sie tippen, zählt der Bereich die Treffer, etwa „9 Treffer“, und jeder Treffer erhält auf den Seiten einen gelben Balken. Die Balken werden auch in Tabellenzellen, Kopfzeilen, Fußzeilen und Fußnoten angezeigt. Nach **Weitersuchen** zeigt der Bereich an, bei welchem Treffer Sie sich befinden, etwa „Treffer 2 von 4“. Die Anzahl und die Balken ändern sich, wenn Sie **Groß-/Kleinschreibung beachten** oder **Nur ganze Wörter suchen** anklicken oder den Text ändern. Die Balken bleiben auf den Seiten, wenn Sie den Bereich schließen und wenn Sie **Lesemodus** anklicken, damit Sie mit allen Treffern im Blick lesen können. Am Dokument wird nichts verändert, und die Balken werden weder gedruckt noch gespeichert. Sie verschwinden, wenn Sie das Dokument ändern, wenn Sie den Bereich erneut öffnen oder wenn Sie **Start > Bearbeiten > Suchmarkierungen löschen** anklicken.

## Mit Platzhaltern suchen

Aktivieren Sie **Platzhalter verwenden**, um nach einem Muster zu suchen und nicht nur nach Wörtern. Ein **Platzhalter** ist ein Zeichen, das für andere Buchstaben steht. Dies sind die Zeichen:

- **?** steht für einen beliebigen Buchstaben. **K?t** findet „Kat“ und „Kot“.
- **\*** steht für eine beliebige Folge von Buchstaben. **K\*t** findet „Kat“ und „Kart“.
- **<** ist der Wortanfang, und **>** ist das Wortende. **<der>** findet „der“, aber nicht „aber“.
- **[abc]** steht für einen dieser Buchstaben, **[a-c]** für einen beliebigen Buchstaben von a bis c und **[!abc]** für einen beliebigen Buchstaben außer diesen.
- **{2}** wiederholt den davor stehenden Buchstaben zweimal. **{1,3}** wiederholt ihn ein- bis dreimal.
- **@** steht für eine oder mehrere Wiederholungen des davor stehenden Buchstabens.
- **\\** vor einem Zeichen sucht das Zeichen selbst. **\\?** findet ein Fragezeichen.
- **^p** ist eine Absatzmarke, **^t** ein Tabstopp, **^#** eine Ziffer, **^$** ein Buchstabe und **^w** ein Leerraum.

Setzen Sie einen Teil des Musters in **( )**, um eine **Gruppe** zu bilden. Im Feld **Ersetzen durch** steht **\1** für die erste Gruppe, **\2** für die zweite und so weiter bis **\9**. **^&** steht für alles, was gefunden wurde. Wenn Sie zum Beispiel **(<[A-Z]@>), (<[A-Z]@>)** suchen und durch **\2 \1** ersetzen, wird „Müller, Anna“ zu „Anna Müller“. **Nur ganze Wörter suchen** ist abgeblendet, solange Platzhalter aktiv sind, weil **<** und **>** diese Aufgabe übernehmen.

Wenn das Muster einen Fehler enthält, nennt der Bereich die Ursache.

Wenn Ihre Wörter nicht im Dokument vorkommen, zeigt der Bereich das an, und nichts wird verschoben.

Sie können im Dokument weiterarbeiten, während der Bereich geöffnet ist. Klicken Sie auf die Seite, um zu schreiben. Mit einem Klick auf das **X** oben im Bereich schließen Sie ihn.

## Mit regulären Ausdrücken suchen

Aktivieren Sie **Reguläre Ausdrücke verwenden** für Muster, die über Platzhalter hinausgehen. Ein **regulärer Ausdruck** ist ein kurzes Muster aus Buchstaben und Zeichen. Er wird anstelle von **Platzhalter verwenden** eingeschaltet, denn nur eine der beiden Optionen kann aktiv sein. Dies sind die gebräuchlichen Zeichen:

- **.** steht für ein beliebiges Zeichen, **\d** für eine Ziffer, **\w** für einen Buchstaben, eine Ziffer oder einen Unterstrich, und **\s** für ein Leerzeichen oder einen Tabstopp. **[a-c]** steht für einen beliebigen Buchstaben von a bis c, und **[^abc]** für ein beliebiges Zeichen außer diesen.
- **^** ist der Absatzanfang, **$** ist das Absatzende, und **\b** ist der Wortrand. **\bKatze\b** findet „Katze“, aber nicht „Katzen“.
- **\*** bedeutet keine oder beliebig viele Wiederholungen des davor stehenden Musters, **+** bedeutet eine oder mehrere, und **?** bedeutet keine oder eine. **{2}** bedeutet genau zweimal, und **{2,5}** bedeutet zwei- bis fünfmal; eine Anzahl kann bis zu 200 betragen. Fügen Sie nach einer Wiederholung **?** an, wie in **.+?**, um die kürzeste passende Folge zu finden.
- **|** bedeutet „oder“: **Katze|Hund** findet eines der beiden Wörter.
- **( )** bildet eine **Gruppe**. Verwenden Sie **(?: )** für eine Gruppe, die Sie im Feld **Ersetzen durch** nicht brauchen.
- **\\** vor einem Zeichen sucht das Zeichen selbst: **\.** findet einen Punkt. **\t** ist ein Tabstopp.

**Groß-/Kleinschreibung beachten** wirkt wie bei Wörtern. Buchstaben mit Akzent und Buchstaben anderer Alphabete zählen als Buchstaben.

Ein Muster wird jeweils absatzweise durchsucht, daher bedeuten **^** und **$** den Anfang und das Ende jedes Absatzes. Um über ein Absatzende hinweg zu suchen, setzen Sie **\n** (eine Absatzmarke) in das Muster: **Heim\.\nMüller** findet „Heim.“ am Ende eines Absatzes und „Müller“ am Anfang des nächsten.

Im Feld **Ersetzen durch** steht **$1** oder **\1** für die erste Gruppe, **$2** oder **\2** für die zweite und so weiter bis neun Gruppen. **$0** oder **\0** steht für alles, was gefunden wurde. **$$** ist ein Dollarzeichen, **\\** ein umgekehrter Schrägstrich und **\t** ein Tabstopp. Wenn Sie zum Beispiel **(\w+), (\w+)** suchen und durch **$2 $1** ersetzen, wird „Müller, Anna“ zu „Anna Müller“.

**Alle ersetzen** ändert jeden Treffer im Text, in Kopf- und Fußzeilen, Notizen und Textfeldern in einem einzigen Schritt, sodass ein **Rückgängig** alle zurücknimmt. Ist **Änderungen nachverfolgen** aktiv, wird jede Änderung nachverfolgt, wie bei Wörtern. Ausgeblendeter Text bleibt unberührt.

Wenn das Muster einen Fehler enthält, nennt der Bereich die Stelle, an der der Fehler liegt. Ein Muster kann auch gar keine Zeichen treffen, etwa **^** (der Absatzanfang) oder **$** (das Absatzende). **Ersetzen durch** fügt dann seinen Text an dieser Stelle ein. So fügt **^** mit **> ** diese Zeichen am Anfang jedes Absatzes ein. Ein Muster, dessen Suche auf Ihrem Text viel zu lange dauern würde, etwa **(a+)+$** in einer langen Zeile aus a-Buchstaben, wird von JeffWrite angehalten, und JeffWrite meldet das; nichts wird geändert. Eine lange Suche zeigt ein Fenster **Suche läuft** mit einer Schaltfläche **Abbrechen**. Wenn Sie abbrechen, bleibt Ihr Dokument unverändert, und Sie können im Dokument erst schreiben, wenn die Suche beendet ist. Muster mit Vorausschau oder Rückschau, die nicht verbrauchen, was sie prüfen, etwa **x(?=\d)**, und Muster im erweiterten Modus, etwa **(?x)**, werden nicht unterstützt; JeffWrite weist darauf hin. Ein sehr langer Absatz wird stückweise durchsucht, und jeder Treffer ist derselbe, den eine Suche im gesamten Absatz finden würde. Ein Muster, das über einen sehr langen Abschnitt eines sehr langen Absatzes (zehntausende Zeichen) passt, kann mit der Meldung „Es wurde zu viel Aufwand benötigt“ angehalten werden. Ein einzelner Treffer von mehr als 200.000 Zeichen wird nicht ersetzt: JeffWrite hält an, meldet das und ändert nichts.

## Erweiterte Suche

Diese Optionen finden Sie im Bereich unter **Reguläre Ausdrücke verwenden**. Jede davon ändert, wie JeffWrite die Wörter im Feld **Suchen nach** liest.

- **Klingt ähnlich** findet Wörter, die so ausgesprochen werden wie Ihr Wort. Jedes Wort erhält einen Code aus seinen Lauten, und gefunden werden die Wörter mit demselben Code. Geben Sie **Schmidt** ein, dann findet die Suche auch „Schmitt“.
- **Alle Wortformen suchen** findet jede Form des Wortes. Geben Sie **laufen** ein, dann findet die Suche auch „läuft“, „lief“ und „gelaufen“. Die Option arbeitet mit ganzen Wörtern. Wenn Sie zwei Wörter eingeben, etwa **großer Hund**, werden sie nebeneinander gefunden, in beliebigen ihrer Formen.
- **Satzzeichen ignorieren** überspringt Zeichen wie Bindestriche und Punkte zwischen den Buchstaben. Geben Sie **E-Mail** ein, dann findet die Suche auch „Email“.
- **Leerzeichen ignorieren** überspringt Leerzeichen und Tabstopps zwischen den Buchstaben. Geben Sie **E Mail** ein, dann findet die Suche auch „EMail“.

Von **Klingt ähnlich**, **Alle Wortformen suchen**, **Platzhalter verwenden** und **Reguläre Ausdrücke verwenden** kann jeweils nur eine Option gleichzeitig aktiv sein. **Klingt ähnlich** und **Alle Wortformen suchen** finden immer ganze Wörter; deshalb sind **Nur ganze Wörter suchen** und **Groß-/Kleinschreibung beachten** dann abgeblendet.

### Sonderzeichen

Klicken Sie auf **Sonderzeichen**, um einen Code in das Feld **Suchen nach** einzufügen: **Absatzmarke** (^p), **Tabstoppzeichen** (^t), **Beliebige Ziffer** (^#), **Beliebiger Buchstabe** (^$), **Leerraum** (^w), **Abschnittswechsel** (^b), **Feld** (^d), **Fußnotenzeichen** (^f), **Endnotenzeichen** (^e) oder **Zirkumflex-Zeichen** (^^). Die Codes funktionieren auch ohne **Platzhalter verwenden**. Ein **Abschnittswechsel** ist die Markierung, die einen Abschnitt beendet. Ein **Feld** ist ein Textstück, das das Programm berechnet, etwa eine Seitenzahl oder ein Datum, und **^d** findet die Stelle, an der jedes Feld beginnt. Die Notenzeichen sind die kleinen Zahlen im Text, die auf eine Fußnote oder Endnote verweisen. Diese vier Zeichen werden gefunden, aber **Ersetzen** und **Alle ersetzen** lassen sie unberührt, weil eine Änderung ihre Bedeutung zerstören würde. Die übrigen Zeichen im Feld, etwa **?** und **\***, sind dann nur noch diese Zeichen.

### Format

Klicken Sie auf **Format**, um nur Text mit einer bestimmten Gestaltung zu finden: **Fett**, **Kursiv**, **Unterstrichen**, **Durchgestrichen**, **Hervorgehoben**, eine **Schriftart** oder eine **Absatzformatvorlage**. Der Bereich listet die gewählten Formate unter den Schaltflächen auf. Wählen Sie **Keine Formatierung**, um sie zu entfernen.

Sie können das Feld **Suchen nach** leer lassen. Dann ist jeder Textabschnitt mit dieser Gestaltung ein Treffer. Mit Wörtern im Feld **Suchen nach** werden nur die Wörter mit dieser Gestaltung gefunden. **Alle ersetzen** ändert nur diese Wörter.

## Suche eingrenzen

- **Groß-/Kleinschreibung beachten** findet nur Wörter mit denselben Großbuchstaben. Ist die Option aktiv, findet „Plan“ nicht „plan“.
- **Nur ganze Wörter suchen** überspringt längere Wörter, die Ihr Wort enthalten. Ist die Option aktiv, findet „Plan“ nicht „Planet“.
- **Suchen** legt fest, in welche Richtung **Weitersuchen** von der Einfügemarke aus geht. **Abwärts** geht bis zum Ende des Dokuments, und **Aufwärts** geht bis zum Anfang. Die Suche hält dort an und sagt das. **Alle** sucht bis zum anderen Ende weiter und ist die übliche Wahl. **Alle ersetzen** ändert immer das gesamte Dokument.

## Wörter ersetzen

1. Drücken Sie **Strg+H**, oder klicken Sie auf **Start > Bearbeiten > Ersetzen**. Die Einfügemarke springt zu **Ersetzen durch**.
2. Geben Sie die neuen Wörter in **Ersetzen durch** ein. Um die gefundenen Wörter zu entfernen, lassen Sie das Feld leer.
3. Geben Sie die alten Wörter in **Suchen nach** ein.
4. Klicken Sie auf **Ersetzen**, um den ersten Treffer zu sehen. Klicken Sie erneut auf **Ersetzen**, um ihn zu ändern. JeffWrite springt dann zum nächsten Treffer. Jede Änderung ist ein Schritt, sodass **Rückgängig** (Strg+Z) jeweils einen Schritt zurücknimmt.
5. Klicken Sie auf **Alle ersetzen**, um alle Treffer auf einmal zu ändern. Der Bereich teilt Ihnen mit, wie viele geändert wurden. **Alle ersetzen** ändert auch die Wörter in Textfeldern und Formen und ist ein einziger Schritt, sodass ein **Rückgängig** alle Wörter zurückholt. Ist **Änderungen nachverfolgen** aktiv, wird jede Ersetzung als nachverfolgte Änderung festgehalten, im Text und in den Feldern. Ein Feld, das zu groß zum Ändern ist, wird in der Meldung mitgezählt. **Alle ersetzen** ändert außerdem die Textfelder in Kopf- und Fußzeilen, aber nicht gruppierte Formen, miteinander verknüpfte Felder oder die Wörter einer Tabelle in einem Feld. **Weitersuchen**, **Vorheriges suchen** (eine Suche nach **Aufwärts**) und **Ersetzen** bleiben ebenfalls an einem Treffer in einem Textfeld oder einer Form stehen: Die Seite blättert dorthin, das Feld wird zum Schreiben geöffnet, und die Wörter sind markiert. Die Suche geht zuerst durch den Text, dann durch jede Kopfzeile, Fußzeile und Notiz (die eigenen Felder einer Kopf- oder Fußzeile folgen direkt auf deren Wörter, und das Feld wird auf der Seite markiert, da seine Wörter dort nicht zum Schreiben geöffnet werden können), dann durch die Felder in der Reihenfolge, in der sie im Text stehen; die Anzahl im Bereich schließt die Felder ein. Wörter, die Sie in einem geöffneten Feld eingeben, werden sofort gefunden. Gruppierte Formen, miteinander verknüpfte Felder und die Wörter einer Tabelle in einem Feld werden nicht durchsucht, und der Bereich weist unter der Anzahl darauf hin. Ein Dokument, das nur zum Lesen geöffnet ist, markiert das Feld, ohne es zu öffnen, und **Ersetzen** sowie **Alle ersetzen** teilen Ihnen mit, warum nichts geändert wurde. Es werden höchstens 5.000 Felder durchsucht, und der Bereich meldet das, wenn es mehr gibt.

Die neuen Wörter übernehmen den Anfangsbuchstaben der ersetzten Wörter. Wenn Sie ein fettes Wort ersetzen, ist das neue Wort ebenfalls fett.

Um zum Beispiel überall „Farbe“ durch „Färbung“ zu ersetzen: Geben Sie **Farbe** in **Suchen nach** ein, geben Sie **Färbung** in **Ersetzen durch** ein, und klicken Sie auf **Alle ersetzen**.

## Was die Suche durchsucht

- Sie durchsucht den Text des Dokuments, einschließlich des Textes in Tabellen. Eine Textmarke mitten in einigen Wörtern, wie sie manche Dateien haben, verhindert nicht, dass diese Wörter gefunden werden. **Ersetzen** und **Alle ersetzen** behalten die Textmarke bei.
- **Weitersuchen** durchsucht zuerst den Text. Danach geht es weiter zu den Kopfzeilen, dann zu den Fußzeilen, dann zu den Fußnoten und schließlich zurück zum Anfang des Textes. Liegt ein Treffer in einem dieser Bereiche, öffnet JeffWrite ihn zum Bearbeiten und markiert den Treffer. Der Bereich zeigt an, wo er sich befindet, etwa „Gefunden in der Kopfzeile von Seite 3.“ **Ersetzen** tauscht den Treffer aus, auf dem Sie stehen, im Text oder in einer Kopf-, Fußzeile oder Fußnote. **Alle ersetzen** ändert jeden Treffer in all diesen Bereichen, und ein **Rückgängig** bringt sie alle zurück. Die Endnoten gehören zum Text und werden deshalb mit ihm durchsucht. Siehe [Kopf- und Fußzeilen](headers-footers).
- Sie überspringt Text, der auf **Ausgeblendet** gesetzt ist, weil dieser Text nicht angezeigt wird. Siehe [Textdarstellung ändern](font).

## Siehe auch

- [Textdarstellung ändern](font)
- [JeffWrite mit der Tastatur verwenden](keyboard)
