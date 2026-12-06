# Rechtschreibung prüfen
<!-- keywords: Rechtschreibung, Rechtschreibprüfung, Rechtschreibprüfung, falsch geschrieben, rote Linie, rote Wellenlinie, Wellenlinie, Vorschläge, ignorieren, alle ignorieren, zum Wörterbuch hinzufügen, Benutzerwörterbuch, Wörterbuch, Sprache, Dokumentprüfung, F7, Überprüfen, Rechtschreibung während der Eingabe prüfen, Großbuchstaben, Zahlen, Grammatik, Grammatikprüfung, Stil, blaue Linie, gepunktete Linie, Grammatik während der Eingabe prüfen -->

JeffWrite prüft Ihre Rechtschreibung während der Eingabe. Ein Wort, das nicht im Wörterbuch steht, erhält eine rote Wellenlinie. Die Prüfung läuft auf Ihrem eigenen Computer ohne Internetverbindung und kennt 31 Sprachen und regionale Varianten.

## Während der Eingabe

- Eine rote Wellenlinie bedeutet, dass das Wörterbuch das Wort nicht kennt. Das Wort kann trotzdem richtig sein. Namen und neue Wörter fehlen oft im Wörterbuch. Die Namen der JeffOffice-Apps (JeffWrite, JeffPub, JeffDeck, JeffOffice, JeffCrunch, JeffDrive, JeffMail und JeffBase) sowie „LLC“ werden in jeder Sprache nie markiert, mit oder ohne „s“.
- Das Wort, das Sie gerade eingeben, bleibt unmarkiert, bis Sie weitergehen. So flackert ein halb geschriebenes Wort nicht.
- Die Linien werden nur auf dem Bildschirm angezeigt. Sie werden nie gedruckt und nie in eine PDF-Datei übernommen.

Um ein Wort zu korrigieren, **klicken Sie es mit der rechten Maustaste** an. Das Menü zeigt diese Optionen über den üblichen Befehlen:

- Bis zu sechs **Vorschläge**, der beste zuerst, fett gedruckt. Klicken Sie auf einen Vorschlag, um das Wort zu ersetzen. Das ist ein einzelner Schritt, daher nimmt **Strg+Z** die Änderung zurück.
- **Alle ignorieren** lässt dieses Wort überall unverändert, bis Sie JeffWrite schließen.
- **Zum Wörterbuch hinzufügen** lernt das Wort dauerhaft. Es wird in einer kleinen Datei in Ihrem JeffOffice-Ordner gespeichert, und alle JeffOffice-Apps verwenden sie. Informationen zum Anzeigen und Ändern Ihrer Wortliste finden Sie unten unter „Eigene Wörter“.

Hat das Wörterbuch keinen Vorschlag, meldet das Menü das.

## Rechtschreibfehler nacheinander durchgehen

Drücken Sie **F7** oder klicken Sie auf **Überprüfen > Rechtschreibung**. Rechts öffnet sich der Bereich „Rechtschreibung“. Er zeigt das erste falsch geschriebene Wort nach der Einfügemarke, in Ihrem Text markiert, mit der Zeile, in der es steht, und einer Liste mit Vorschlägen.

- **Ändern** ersetzt das Wort durch den gewählten Vorschlag. Ein Doppelklick auf einen Vorschlag hat dieselbe Wirkung.
- **Alle ändern** tut dies für jedes Vorkommen des Wortes an den Stellen, die der Bereich durchläuft (siehe unten). Das ist ein einzelner Schritt, daher nimmt **Strg+Z** alle Änderungen zurück, egal wo sie waren. Am Ende nennt der Bereich die Anzahl der geänderten Wörter und die Anzahl der betroffenen Stellen. Der Text, jedes Textfeld, jede Notiz sowie jede Kopf- und Fußzeile zählen je als eine Stelle.
- **Ignorieren** überspringt dieses Wort. Seine rote Linie bleibt erhalten.
- **Alle ignorieren** und **Zum Wörterbuch hinzufügen** funktionieren wie im Kontextmenü.

Der Bereich beginnt an der Einfügemarke: im Text oder im Textfeld, in der Fußnote, Kopf- oder Fußzeile, die Sie gerade bearbeiten. Er geht zuerst durch den Text des Dokuments, einschließlich Tabellen, dann durch die Textfelder, dann durch die Fußnoten und zuletzt durch die Kopf- und Fußzeilen. Steht ein Wort in einem Textfeld, einer Fußnote, Kopf- oder Fußzeile, öffnet JeffWrite diese Stelle zum Bearbeiten, wie bei „Suchen“, damit Sie das Wort dort sehen. Eine Kopf- oder Fußzeile, die auf keiner Seite angezeigt wird, wird übersprungen, und auch **Alle ändern** lässt sie unverändert. Ab der Einfügemarke geht der Bereich bis zum Ende dieser Stelle, dann weiter durch die übrigen Stellen in dieser Reihenfolge und beginnt danach wieder am Anfang, bis zu der Stelle, an der er begonnen hat. **Ändern** ist ein einzelner Schritt, der sich rückgängig machen lässt, und **Alle ändern** durchsucht alle Stellen, die der Bereich durchläuft, ebenfalls als ein einzelner Schritt. Ein Wort in einer Endnote können Sie ignorieren oder hinzufügen, aber nicht ändern. Sind keine weiteren Fehler vorhanden, meldet der Bereich, dass die Rechtschreibprüfung abgeschlossen ist. Danach geht er, falls aktiviert, zu den Grammatik- und Stilproblemen über (siehe unten, „Grammatik während der Eingabe prüfen“).

## Fehler in der Statusleiste zählen

Die Statusleiste zeigt, wie viele Rechtschreib- und Grammatikfehler das Dokument hat, zum Beispiel **3 Korrekturfehler**. Klicken Sie darauf, um den nächsten Fehler nach der Einfügemarke auszuwählen. Beim letzten Fehler springt ein Klick zurück zum ersten.

JeffWrite zählt während der Arbeit, nach und nach, und prüft nur die Absätze erneut, die Sie ändern. In einem langen Dokument zeigt die Zählung ein Plus, etwa **120+ Korrekturfehler**, bis jeder Absatz geprüft wurde. Ein Wort, das sowohl die Rechtschreibprüfung als auch die Grammatikprüfung markiert, wird doppelt gezählt. Grammatikfehler werden für die Absätze gezählt, die die Grammatikprüfung bereits durchgesehen hat. Deshalb kann diese Zahl beim Scrollen steigen. Die Zählung ist ausgeblendet, wenn Rechtschreib- und Grammatikprüfung beide ausgeschaltet sind.

## Eigene Wörter

Klicken Sie auf **Datei > Optionen > Dokumentprüfung > Benutzerwörterbuch**, um Ihre Wörter anzuzeigen und zu ändern. Der Dialog hat zwei Listen, jede mit einem Feld **Suchen**, um die Liste einzugrenzen:

- **Hinzugefügte Wörter** sind Wörter, die Sie JeffWrite beigebracht haben. Sie werden in jeder Sprache akzeptiert.
- **Ausgeschlossene Wörter** sind Wörter, die als falsch geschrieben markiert werden sollen, obwohl ein Wörterbuch sie akzeptiert, etwa ein Wort, das Sie immer falsch tippen. Sie werden überall markiert, in jeder Großschreibung, und werden nie als Vorschlag angeboten. Ein ausgeschlossenes Wort betrifft genau dieses Wort, nicht seine anderen Formen: Wenn Sie „Haus“ ausschließen, wird „Häuser“ nicht markiert. Wenn Sie ein Wort aus dem Bereich, dem Kontextmenü oder dem Dialog zum Wörterbuch hinzufügen, wird es aus der Liste der ausgeschlossenen Wörter entfernt. **Alle ignorieren** wirkt bei einem ausgeschlossenen Wort weiterhin, bis Sie das Programm schließen.

Geben Sie ein Wort ein und klicken Sie auf **Hinzufügen**, oder markieren Sie Wörter und klicken Sie auf **Entfernen**. Ein Wort steht immer nur in einer Liste: Wenn Sie es in eine Liste aufnehmen, wird es aus der anderen entfernt. Mit **Importieren** übernehmen Sie die Wörter aus einer einfachen Textdatei mit einem Wort pro Zeile, mit **Exportieren** speichern Sie die Liste als solche Datei (UTF-8). Eine Zeile mit einem Leerzeichen oder einem Steuerzeichen oder mit mehr als 100 Buchstaben wird ausgelassen, und der Dialog nennt Ihnen die Anzahl. Eine Liste darf bis zu 1 MB Text umfassen. Erst wenn Sie auf **OK** klicken, werden Änderungen übernommen. Die Listen gehören Ihnen, sind in allen JeffOffice-Apps gleich und werden nie in einem Dokument gespeichert.

## Wenn die AutoKorrektur ein Wort ändert

Ändert die AutoKorrektur beim Schreiben ein Wort, erscheint unterhalb der Einfügemarke eine kleine Schaltfläche **AutoKorrektur-Optionen** mit drei Auswahlmöglichkeiten. Ein Bildschirmleser meldet beim Erscheinen der Schaltfläche, dass es Auswahlmöglichkeiten gibt, und die Beschreibung der Schaltfläche sagt, wie Sie sie öffnen. Sie können auch **Alt+Umschalt+F10** drücken, um sie zu öffnen. Dieser Befehl heißt **Menü der AutoKorrektur-Optionen**. Er steht auf der Seite „Tastatur“ der Optionen zusammen mit den anderen Befehlen, und dort können Sie ihm eine andere Taste zuweisen.

- **Automatische Korrektur rückgängig machen** stellt das Wort so wieder her, wie Sie es eingegeben haben. Das ist ein einzelner Schritt, daher stellt **Wiederholen** die Änderung wieder her.
- Eine Auswahl, die die Änderung unterbindet. Was sie anbietet, hängt davon ab, was das Wort geändert hat: **Ersetzung beenden** entfernt den Eintrag aus Ihrer Ersetzungsliste, **Wie eingegeben beibehalten** fügt ein Wort mit zwei Großbuchstaben („THursday“) zu den Wörtern hinzu, die diese behalten, und **Großschreibung beenden** schaltet die Großschreibung für Wochentage, den ersten Buchstaben von Sätzen oder den ersten Buchstaben von Tabellenzellen überall aus, nicht nur für dieses Wort, und das meldet JeffWrite auch. Es ist derselbe Schalter wie im Dialogfeld „AutoKorrektur“. Außerdem wird das Wort so wiederhergestellt, wie Sie es eingegeben haben.
- **AutoKorrektur-Optionen...** öffnet das Dialogfeld „AutoKorrektur“.

Auf der Registerkarte **Mathematische Symbole** des Dialogfelds „AutoKorrektur“ gibt es den Schalter **Namen mathematischer Symbole beim Eingeben ersetzen**. Er ist ausgeschaltet, bis Sie ihn einschalten. Ist er eingeschaltet, wird ein Backslash mit einem Namen, etwa \alpha, zum Symbol (α), sobald Sie danach ein Leerzeichen oder ein Satzzeichen eingeben. Der Name muss am Wortanfang stehen, daher bleibt ein Ordnerpfad wie C:\temp\pi so, wie Sie ihn eingegeben haben. Die Registerkarte listet alle Namen auf. Wurde ein Name ersetzt, lautet die Auswahl der Schaltfläche **Ersetzung mathematischer Namen beenden**, und sie schaltet den Schalter aus. JeffDeck und JeffPub ändern sie ebenfalls. JeffCrunch ändert nichts in einer Zelle.

Die Schaltfläche verschwindet, sobald Sie etwas eingeben, bearbeiten oder die Einfügemarke bewegen.

## Rote Linien ein- oder ausschalten

Klicken Sie auf **Überprüfen > Rechtschreibung während der Eingabe prüfen**. Dieselbe Option finden Sie unter **Datei > Optionen > Dokumentprüfung**. Sie gilt für alle JeffOffice-Apps. Dort können Sie außerdem festlegen, dass Wörter in GROSSBUCHSTABEN und Wörter mit Zahlen, etwa 3rd, übersprungen werden. Beides ist zunächst übersprungen.

## Grammatik während der Eingabe prüfen

JeffWrite sucht außerdem nach eindeutigen Grammatik- und Stilfehlern im Text. Ein Problem erhält eine blaue gepunktete Linie. Die Rechtschreibung behält ihre rote Wellenlinie, und ein falsch geschriebenes Wort wird nie als Grammatikproblem markiert. Diese Fehler sucht JeffWrite:

- ein doppeltes Wort („the the“)
- „a“ und „an“ vor dem falschen Laut („an test“, „a hour“)
- ein Satz, der nach einem Punkt mit einem Kleinbuchstaben beginnt
- „its“ und „it's“, „their“ und „there“, „your“ und „you're“, „then“ und „than“ sowie „lose“ und „loose“, wenn die umgebenden Wörter den Fehler eindeutig machen
- „could of“ statt „could have“
- zwei Leerzeichen hintereinander innerhalb eines Satzes
- ein Leerzeichen vor einem Komma, einem Punkt oder einem anderen Zeichen, das zum Wort davor gehört
- kein Leerzeichen nach dem Satzende
- „alot“ sowie „everyday“ statt „every day“ („almost everyday“)
- Verben, die in eindeutigen Fällen nicht zum Subjekt passen („she don't“, „they was“, „it have“, „everyone are“, „there is many reasons“)
- die falsche Verbform („did went“, „has went“, „can't hardly“, „don't have no“)
- verwechselte Wörter („who's car“, „an affect on“, „less people“, „irregardless“, „can't breath“, „weather“ statt „whether“, „chose“ statt „choose“, „advise“ statt „advice“)
- „between you and I“, „Me and him went“, „more better“ und „these thing“
- ein Komma nach der Jahreszahl eines Datums („On June 5, 2020, we left“), ein Komma nach Ort und Bundesstaat („in Austin, Texas, the heat“) und ein Bindestrich in einer Zusammensetzung vor einem Substantiv („a well-known author“)
- ein kleines „i“ für das Wort „I“ sowie Wochentage und Monate in Kleinbuchstaben

Die Prüfung verzichtet lieber auf einen Fund, als richtigen Text zu markieren. Ein Satz ohne blaue Linie ist daher kein Beleg dafür, dass er korrekt ist.

Klicken Sie das Problem mit der rechten Maustaste an. Das Menü nennt, was falsch ist, dann einen oder mehrere Vorschläge. Klicken Sie auf einen Vorschlag, um ihn in den Text zu übernehmen, und drücken Sie Strg+Z, um ihn zurückzunehmen. **Dieses Problem ignorieren** entfernt die Linie nur an dieser einen Stelle, bis Sie JeffWrite schließen. Dieselben Wörter an anderer Stelle behalten ihre Linie, und Änderungen an anderer Stelle im Absatz bringen sie nicht zurück. **Alle ignorieren** entfernt die Linie aus allen Problemen mit dieser Meldung zu diesen Wörtern.

Die Prüfung läuft im Hintergrund auf Ihrem eigenen Computer ohne Internetverbindung. Das Schreiben wird nie unterbrochen, und ein Absatz wird kurz nach dem Ende Ihrer Eingabe darin geprüft. Ein Absatz wird bis zu seinen ersten 100.000 Zeichen geprüft. Übersteigt ein Dokument das Prüfungslimit, wird es nicht weiter geprüft, und die Statusleiste meldet das einmalig. Die Rechtschreibprüfung arbeitet weiter.

**Welche Sprachen geprüft werden.** Grammatik wird nur für Englisch geprüft, in allen regionalen Varianten (amerikanisch, britisch, kanadisch, australisch und die übrigen). Text in anderen Sprachen wird nur auf Rechtschreibung geprüft und erhält keine Grammatikmarkierungen. Ein Absatz wird in der Sprache geprüft, als die er markiert ist, und Text ohne Sprachangabe wird als Englisch geprüft. In einem Absatz mit mehreren Sprachen wird nur das Englische geprüft, der Rest wird übersprungen. Text, den eine Datei als „nicht prüfen“ kennzeichnet, wird ebenfalls übersprungen, ebenso Wörter, die eine nachverfolgte Änderung gelöscht hat, ausgeblendeter Text und die Ergebnisse von Feldern (etwa Seitenzahlen). Die Grammatik wird im Text des Dokuments geprüft, noch nicht in Tabellen, Kopf- und Fußzeilen sowie Fußnoten.

Zum Ausschalten klicken Sie auf **Überprüfen > Grammatik während der Eingabe prüfen**. Dieselbe Option finden Sie unter **Datei > Optionen > Dokumentprüfung**. Sie gilt für alle JeffOffice-Apps und ist in jedem Fenster gleich. Ist sie eingeschaltet, geht der Bereich „Rechtschreibung“ (F7) nach der Rechtschreibung auch die Grammatikprobleme durch.

**Auswählen, wonach gesucht wird.** Klicken Sie auf **Datei > Optionen > Dokumentprüfung > Grammatikeinstellungen**, um die Arten von Problemen auszuwählen: **Grammatik** (nicht übereinstimmende Verben, falsche Verbformen, „a“ und „an“), **Zeichensetzung** (überflüssige oder fehlende Leerzeichen, Kommas und Bindestriche), **Groß- und Kleinschreibung**, **Verwechselbare Wörter**, **Wiederholungen** und **Stil**. **Stil** ist ausgeschaltet, bis Sie es einschalten. Diese Option macht Vorschläge und betrifft keine Fehler: Sätze mit mehr als 40 Wörtern, das Passiv, drei Sätze hintereinander, die mit demselben Wort beginnen, und umständliche Wendungen („in order to“, „due to the fact that“). Ihre Auswahl bleibt erhalten, wenn Sie in den Optionen auf **OK** klicken. Sie wirkt sofort auf die blauen Linien und den Bereich „Rechtschreibung“ (F7) in den geöffneten Fenstern dieser App und bei den anderen JeffOffice-Apps beim nächsten Start.

**Was erkannt wird.** Fehler mit einer eindeutigen Korrektur, wobei die Korrektur als Vorschlag mit einem Klick übernommen werden kann. Ein Wort, dem ein Apostroph fehlt („dont“, „isnt“, „Im“, „I cant“). Verwechselte Wörter („it's“ und „its“ vor oder nach einem Substantiv oder Verb, „your“ und „you're“, „their“ und „they're“, „It is to hot“ statt „too hot“, „apart of“ statt „a part of“). Ein Verb, das nicht übereinstimmt oder in der falschen Form steht („He do not know“, „There was two cars“, „I seen it“, „could of“ und „couldn't of“ statt „could have“, „suppose to“). Eine Zahl vor einem Substantiv im Singular („two book“). Eine Redensart mit einem falschen Wort („bare with me“, „wreck havoc“). Zusammengeschriebene Wörter („eventhough“, „infront“). Ein Satz, der eine Frage stellt, aber mit einem Punkt endet („What do you want.“), ein Kleinbuchstabe nach einem Fragezeichen oder Ausrufezeichen und ein Wort, das über einen Zeilenumbruch hinweg doppelt steht. Ist **Stil** eingeschaltet, schlägt die Prüfung außerdem „anyway“ statt „anyways“ und „regarding“ statt „in regards to“ vor. Es werden nur eindeutige Fälle markiert. Dadurch werden viele Fehler übersehen, und die Prüfung kann sich irren. Passt ein Vorschlag nicht zu Ihrem Satz, wählen Sie **Dieses Problem ignorieren**. Schwierigere Fälle, etwa ein Verb weit entfernt von seinem Subjekt, prüft sie nicht.

## Sprachen

JeffWrite prüft jeden Textabschnitt in seiner eigenen Sprache. Eine Datei kann angeben, in welcher Sprache ihr Text steht, bis hinunter zu einem einzelnen Wort, und JeffWrite liest das aus. Text ohne Angabe wird in der Sprache des Dokuments geprüft. Die Datei legt diese Sprache für das ganze Dokument fest. Ein neues Dokument verwendet amerikanisches Englisch.

Text in einer Sprache, für die JeffWrite kein Wörterbuch hat, wird nicht geprüft. Ebenso wenig Text, den eine Datei als „Rechtschreibung nicht prüfen“ kennzeichnet. Sie können die Sprache von Text in JeffWrite noch nicht ändern, behalten aber, was die Datei angibt.

Die 31 Wörterbücher umfassen Englisch (amerikanisch, britisch, kanadisch und australisch), Spanisch (21 Regionen, darunter Mexiko und Spanien), Französisch, Deutsch, Italienisch, Niederländisch sowie Portugiesisch (Brasilien und Portugal).

## Was noch nicht geprüft wird

Rote Linien erscheinen im Text, in Tabellenzellen sowie in einer Kopf-, Fußzeile oder Fußnote, während Sie sie bearbeiten. In Textfeldern werden sie noch nicht angezeigt, der Bereich „Rechtschreibung“ durchläuft sie aber.

## Siehe auch

- [Willkommen bei JeffWrite](start)
- [Drucken](print)
