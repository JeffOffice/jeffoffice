# Rechtschreibung, Thesaurus, Recherche und Silbentrennung
<!-- keywords: Rechtschreibprüfung, Rechtschreibung, Schreibprüfung, Thesaurus, Synonyme, Synonymwörterbuch, Recherche, Wörterbuch, Dokumentprüfung, Dokumentprüfungssprache, Sprache, Silbentrennung, trennen, übersetzen, AutoKorrektur, falsch geschrieben, rote Wellenlinie, Grammatik, Grammatikprüfung, Stil, blaue Linie, gepunktete Linie, Grammatik während der Eingabe prüfen -->

Auf der Registerkarte **Überprüfen** finden Sie Werkzeuge, mit denen Sie Ihre Wörter richtig schreiben.

## Rechtschreibung während der Eingabe prüfen

JeffPub setzt eine rote Wellenlinie unter jedes Wort, das es nicht kennt. Klicken Sie mit der rechten Maustaste auf das Wort, um einen Vorschlag auszuwählen, **Alle ignorieren** (für diese Sitzung) oder **Zum Wörterbuch hinzufügen** zu wählen.

Um dies abzuschalten, klicken Sie auf den Pfeil neben **Überprüfen > Dokumentprüfung > Rechtschreibung** und anschließend auf **Rechtschreibung während der Eingabe prüfen**. Dieselbe Einstellung finden Sie unter **Datei > Optionen > Dokumentprüfung**. Sie gilt einheitlich für alle JeffOffice-Apps und alle Fenster, und JeffPub merkt sie sich für den nächsten Start.

## Eigene Wörter

Klicken Sie auf **Datei > Optionen > Dokumentprüfung > Benutzerwörterbuch**, um die von Ihnen hinzugefügten Wörter anzuzeigen und sie hinzuzufügen, zu entfernen, zu suchen, zu importieren oder zu exportieren. Im selben Dialogfeld finden Sie die Liste **Ausgeschlossene Wörter**: Wörter, die immer als falsch geschrieben markiert werden, auch wenn ein Wörterbuch sie akzeptiert, und nie als Vorschlag angeboten werden. Ein ausgeschlossenes Wort gilt nur in genau dieser Schreibweise, nicht für seine anderen Formen. Wenn Sie ein Wort zum Wörterbuch hinzufügen, wird es von der Liste der ausgeschlossenen Wörter entfernt. Import und Export verwenden eine Textdatei im Klartext mit einem Wort pro Zeile (UTF-8). Ihre Listen sind in allen JeffOffice-Apps gleich und werden nie in einem Dokument gespeichert.

## Grammatik während der Eingabe prüfen

JeffPub sucht auch nach eindeutigen Grammatik- und Stilfehlern in Text, in Textfeldern, Formen und Tabellen. Ein Problem erhält eine blaue gepunktete Linie, ein falsch geschriebenes Wort behält seine rote Wellenlinie. Klicken Sie mit der rechten Maustaste auf das Problem, um zu sehen, was falsch ist, und einen Vorschlag auszuwählen, oder wählen Sie **Dieses Problem ignorieren** oder **Alle ignorieren**. Text in einer nicht geprüften Sprache und Text, der als „nicht prüfen“ markiert ist, wird übersprungen. Zum Abschalten klicken Sie auf **Datei > Optionen > Dokumentprüfung** und deaktivieren **Grammatik während der Eingabe prüfen**. Diese Einstellung gilt einheitlich für alle JeffOffice-Apps.

**Welche Sprachen geprüft werden.** Grammatik wird nur für Englisch geprüft, und zwar in allen regionalen Varianten (amerikanisch, britisch, kanadisch, australisch und die übrigen). Text in jeder anderen Sprache wird nur auf Rechtschreibung geprüft und erhält keine Grammatikmarkierungen. Ein Absatz wird in der Sprache geprüft, als die er markiert ist. Text ohne Sprachangabe wird als Englisch geprüft, es sei denn, die meisten seiner Wörter sind keine englischen Wörter, wie bei einer nicht gekennzeichneten Passage in einer anderen Sprache. Zusätzliche Leerzeichen und Leerzeichen vor Satzzeichen werden nur in Sätzen gesucht, nicht in Überschriften, Beschriftungen, Namenslisten, Tabellenzellen, die keine ganzen Sätze enthalten, oder Zitaten. In einem Absatz mit mehr als einer Sprache wird nur das Englische geprüft, der Rest wird übersprungen. Text, den eine Datei als „nicht prüfen“ markiert, wird ebenfalls übersprungen.

**Auswählen, wonach gesucht wird.** Klicken Sie auf **Datei > Optionen > Dokumentprüfung > Grammatikeinstellungen**, um die Problemarten festzulegen: **Grammatik** (nicht übereinstimmende Verben, falsche Verbform, „a“ und „an“), **Satzzeichen** (zusätzliche oder fehlende Leerzeichen, Kommas und Bindestriche), **Groß- und Kleinschreibung**, **Verwechselte Wörter** (gleich klingende Wörter), **Wiederholung** und **Stil**. **Stil** ist ausgeschaltet, bis Sie es einschalten. Es macht Vorschläge und betrifft keine Fehler: Sätze mit mehr als 40 Wörtern, das Passiv, drei aufeinanderfolgende Sätze, die mit demselben Wort beginnen, und umständliche Wendungen („in order to“, „due to the fact that“). Die Auswahl bleibt erhalten, wenn Sie in den Optionen auf **OK** klicken. Sie wirkt sofort auf die blauen Linien und den Bereich Rechtschreibung (F7) in den geöffneten Fenstern dieser App und bei den anderen JeffOffice-Apps beim nächsten Start.

**Was erkannt wird.** Fehler mit einer eindeutigen Korrektur, wobei die Korrektur als Vorschlag mit einem Klick übernommen werden kann. Ein Wort, dem ein Apostroph fehlt („dont“, „isnt“, „Im“, „I cant“). Verwechselte Wörter („it's“ und „its“ vor oder nach einem Substantiv oder Verb, „your“ und „you're“, „their“ und „they're“, „It is to hot“ statt „too hot“, „apart of“ statt „a part of“). Ein Verb, das nicht übereinstimmt oder in der falschen Form steht („He do not know“, „There was two cars“, „I seen it“, „could of“ und „couldn't of“ statt „could have“, „suppose to“). Eine Zahl vor einem Substantiv im Singular („two book“). Eine Redewendung mit einem falschen Wort („bare with me“, „wreck havoc“). Zusammengeschriebene Wörter („eventhough“, „infront“). Ein Satz, der eine Frage stellt, aber mit einem Punkt endet („What do you want.“), ein Kleinbuchstabe nach einem Fragezeichen oder Ausrufezeichen sowie ein Wort, das über einen Zeilenumbruch hinweg doppelt vorkommt. Mit eingeschaltetem **Stil** werden außerdem „anyway“ statt „anyways“ und „regarding“ statt „in regards to“ vorgeschlagen. Es werden nur eindeutige Fälle markiert. Deshalb werden viele Fehler übersehen, und es kann auch falsch liegen: Passt ein Vorschlag nicht zu Ihrem Satz, wählen Sie **Dieses Problem ignorieren**. Schwierigere Fälle, etwa ein Verb weit entfernt von seinem Subjekt, werden nicht geprüft.

## Die gesamte Publikation prüfen

1. Klicken Sie auf **Überprüfen > Dokumentprüfung > Rechtschreibung** oder drücken Sie F7.
2. Das Dialogfeld **Rechtschreibung** zeigt das erste problematische Wort unter **Nicht im Wörterbuch**, darunter die **Vorschläge**.
3. Wählen Sie einen Vorschlag aus oder geben Sie Ihre eigene Schreibweise unter **Ändern in** ein.
4. Klicken Sie auf **Ändern**, um dieses Wort zu korrigieren, oder auf **Alle ändern** für alle Treffer. Mit **Ignorieren** überspringen Sie das Wort, mit **Alle ignorieren** für diese Sitzung, und mit **Hinzufügen** speichern Sie es in Ihrer eigenen Wortliste.

JeffPub prüft jedes Textfeld, jede Form und jede Tabelle, beginnend auf der ersten Seite. Ist **Grammatik während der Eingabe prüfen** eingeschaltet, folgt nach der Rechtschreibung die Prüfung der Grammatikprobleme, und statt **Nicht im Wörterbuch** wird angezeigt, was falsch ist. JeffPub meldet, wenn die Prüfung abgeschlossen ist. Wörter in GROSSBUCHSTABEN und Wörter mit Zahlen werden übersprungen. Das können Sie auf der Registerkarte **Dokumentprüfung** unter **Datei > Optionen** im Fenster **JeffPub-Optionen** ändern.

## Sprache festlegen

Rechtschreibung und automatische Silbentrennung richten sich nach der Sprache des Textes. Text ohne eingestellte Sprache wird als Englisch (USA) geprüft. JeffPub hat Wörterbücher für Englisch (USA, Vereinigtes Königreich, Kanada und Australien), Spanisch (21 Regionen, von Argentinien bis Venezuela, einschließlich Mexiko und Spanien), Französisch, Deutsch, Italienisch, Niederländisch und Portugiesisch (Brasilien und Portugal).

1. Markieren Sie den Text.
2. Klicken Sie auf **Überprüfen > Sprache > Dokumentprüfungssprache festlegen…**
3. Wählen Sie eine Sprache und klicken Sie auf **OK**. Um eine Sprache zu finden, geben Sie einen Teil ihres Namens unter **Nach Name suchen** ein. Aktivieren Sie **Rechtschreibung nicht prüfen** für Text wie Namen oder Codes.

Die Liste enthält alle Sprachen, sortiert nach ihren Namen. Sprachen mit Wörterbuch sind mit **auf Rechtschreibung geprüft** gekennzeichnet. Text in anderen Sprachen wird nicht geprüft, behält beim Speichern als JeffPub-Publikation aber seine Sprache.

## Ein besseres Wort finden

- **Thesaurus:** Klicken Sie in ein Wort und dann auf **Überprüfen > Dokumentprüfung > Thesaurus** (Umschalt+F7). Wählen Sie ein Synonym, also ein Wort mit ähnlicher Bedeutung. Klicken Sie auf **Einfügen**, um Ihr Wort zu ersetzen. **Nachschlagen** sucht nach dem ausgewählten Synonym.
- **Recherche:** Klicken Sie auf **Überprüfen > Dokumentprüfung > Recherche** (Alt+F7), um den Bereich **Recherche** zu öffnen. Geben Sie ein Wort unter **Suchen nach** ein und klicken Sie auf **Nachschlagen**.

Beide nutzen einen in JeffPub eingebauten Thesaurus, nur für Englisch. Nichts, was Sie eingeben, wird online gesendet.

## Silbentrennung

Die Silbentrennung teilt lange Wörter am Zeilenende mit einem Bindestrich, sodass die Zeilen gleichmäßiger aussehen. Neue Textfelder trennen standardmäßig Silben. Um dies für neue Felder zu ändern, siehe **Neue Textfelder automatisch silbentrennen** auf der Registerkarte **Erweitert** unter **Datei > Optionen** (Fenster **JeffPub-Optionen**).

Um einen einzelnen Textabschnitt zu ändern, klicken Sie in sein Textfeld und dann auf **Überprüfen > Prüfen > Silbentrennung…** (Strg+Umschalt+H). Sie können auch **Textfeld > Text > Silbentrennung** verwenden. Im Dialogfeld **Silbentrennung**:

- **Diesen Textabschnitt automatisch silbentrennen** schaltet die Silbentrennung ein oder aus.
- Der **Silbentrennungsbereich** legt fest, wie viel leerer Raum am Zeilenende höchstens bleiben darf, bevor JeffPub stattdessen ein Wort trennt. Standardmäßig sind es 0,6 cm.
- **Bedingten Trennstrich einfügen** setzt einen Trennstrich an die Einfügemarke. Er wird nur angezeigt, wenn das Wort dort getrennt wird.
- **Bedingte Trennstriche hinzufügen** setzt einen an jede Stelle, an der ein langes Wort getrennt werden kann.

## Text übersetzen

Markieren Sie einen Text und klicken Sie auf **Überprüfen > Sprache > Übersetzen**. Der Bereich Übersetzen übersetzt ihn auf Ihrem Computer und kann den Text ersetzen oder die Übersetzung darunter einfügen. Siehe [Text übersetzen](translate).

## Siehe auch

- [Text suchen und ersetzen](find-replace)
- [Die Registerkarte Überprüfen](tab-review)
- [Textfelder hinzufügen und formatieren](text-boxes)
