# Rechtschreibung, Thesaurus, Recherche und Silbentrennung
<!-- keywords: Rechtschreibung, Rechtschreibprüfung, Schreibweise, Thesaurus, Synonyme, Recherche, Wörterbuch, Dokumentprüfungssprache, Silbentrennung, trennen, übersetzen, AutoKorrektur, falsch geschrieben, rote Wellenlinie, Sprache, Grammatik, Grammatikprüfung, Stil, blaue Linie, gepunktete Linie, Grammatik während der Eingabe prüfen -->

Die Registerkarte **Überprüfen** enthält Werkzeuge, mit denen Sie Ihre Wörter richtig schreiben und passend auswählen.

## Rechtschreibung während der Eingabe prüfen

JeffPub setzt eine rote Wellenlinie unter ein Wort, das es nicht kennt. Klicken Sie mit der rechten Maustaste auf das Wort, um einen Vorschlag auszuwählen, **Alle ignorieren** (für diese Sitzung) zu wählen oder **Zum Wörterbuch hinzufügen** zu wählen.

Um dies auszuschalten, klicken Sie auf den Pfeil neben **Überprüfen > Dokumentprüfung > Rechtschreibung** und klicken Sie auf **Rechtschreibung während der Eingabe prüfen**. Dieselbe Einstellung finden Sie unter **Datei > Optionen > Dokumentprüfung**. Sie gilt einheitlich für alle JeffOffice-Apps und alle Fenster, und JeffPub merkt sie sich für den nächsten Start.

## Eigene Wörter

Klicken Sie auf **Datei > Optionen > Dokumentprüfung > Benutzerwörterbuch**, um die von Ihnen hinzugefügten Wörter einzusehen sowie hinzuzufügen, zu entfernen, zu suchen, zu importieren oder zu exportieren. Im selben Dialogfeld gibt es eine Liste **Ausgeschlossene Wörter**: Wörter, die immer als falsch geschrieben markiert werden, selbst wenn ein Wörterbuch sie akzeptiert, und nie als Vorschlag angeboten werden. Ein ausgeschlossenes Wort gilt nur in genau dieser Schreibweise, nicht für seine anderen Formen. Wenn Sie ein Wort zum Wörterbuch hinzufügen, wird es von der Liste der ausgeschlossenen Wörter entfernt. Import und Export verwenden eine einfache Textdatei mit einem Wort pro Zeile (UTF-8). Ihre Listen gelten in allen JeffOffice-Apps und werden nie in einem Dokument gespeichert.

## Grammatik während der Eingabe prüfen

JeffPub sucht außerdem nach eindeutigen Grammatik- und Stilfehlern in Text, in Textfeldern, Formen und Tabellen. Ein Problem erhält eine blaue gepunktete Linie, und ein falsch geschriebenes Wort behält seine rote Wellenlinie. Klicken Sie mit der rechten Maustaste auf das Problem, um zu sehen, was falsch ist, und einen Vorschlag auszuwählen, oder wählen Sie **Dieses Problem ignorieren** oder **Alle ignorieren**. Text in einer nicht geprüften Sprache und Text, der als „Nicht prüfen“ markiert ist, wird übersprungen. Zum Ausschalten klicken Sie auf **Datei > Optionen > Dokumentprüfung** und deaktivieren **Grammatik während der Eingabe prüfen**. Diese Einstellung gilt für alle JeffOffice-Apps.

**Welche Sprachen geprüft werden.** Grammatik wird nur für Englisch geprüft, und zwar in allen regionalen Varianten (amerikanisch, britisch, kanadisch, australisch und weitere). Text in anderen Sprachen wird nur auf Rechtschreibung geprüft und erhält keine Grammatikmarkierungen. Ein Absatz wird in der Sprache geprüft, als die er markiert ist. Text ohne Sprachangabe wird als Englisch geprüft, außer wenn die meisten Wörter keine englischen Wörter sind, etwa bei einer nicht gekennzeichneten Passage in einer anderen Sprache. Zusätzliche Leerzeichen und Leerzeichen vor Satzzeichen werden nur in Sätzen gesucht, nicht in Überschriften, Beschriftungen, Namenslisten, Tabellenzellen, die keine ganzen Sätze enthalten, oder Quellenangaben. In einem Absatz mit mehreren Sprachen wird nur das Englische geprüft, der Rest wird übersprungen. Text, den eine Datei als „Nicht prüfen“ kennzeichnet, wird ebenfalls übersprungen.

**Auswählen, wonach gesucht wird.** Klicken Sie auf **Datei > Optionen > Dokumentprüfung > Grammatikeinstellungen**, um die Arten von Problemen auszuwählen: **Grammatik** (nicht übereinstimmende Verben, falsche Verbform, „a“ und „an“), **Satzzeichen** (zusätzliche oder fehlende Leerzeichen, Kommas und Bindestriche), **Groß- und Kleinschreibung**, **Verwechselte Wörter** (gleich klingende Wörter), **Wiederholung** und **Stil**. **Stil** ist ausgeschaltet, bis Sie es einschalten. Es macht Vorschläge und weist nicht auf Fehler hin: Sätze mit mehr als 40 Wörtern, das Passiv, drei aufeinanderfolgende Sätze, die mit demselben Wort beginnen, sowie umständliche Wendungen („in order to“, „due to the fact that“). Ihre Auswahl bleibt erhalten, wenn Sie in den Optionen auf **OK** klicken. Sie wirkt sofort auf die blauen Linien und auf den Bereich Rechtschreibung (F7) in den geöffneten Fenstern dieser App, bei den anderen JeffOffice-Apps beim nächsten Start.

**Was erkannt wird.** Fehler mit einer eindeutigen Korrektur, wobei die Korrektur als Vorschlag mit einem Klick übernommen werden kann. Ein Wort, dem ein Apostroph fehlt („dont“, „isnt“, „Im“, „I cant“). Verwechselte Wörter („it's“ und „its“ vor oder nach einem Substantiv oder Verb, „your“ und „you're“, „their“ und „they're“, „It is to hot“ statt „too hot“, „apart of“ statt „a part of“). Ein Verb, das nicht übereinstimmt oder in der falschen Form steht („He do not know“, „There was two cars“, „I seen it“, „could of“ und „couldn't of“ statt „could have“, „suppose to“). Eine Zahl vor einem Substantiv im Singular („two book“). Eine Redewendung mit einem falschen Wort („bare with me“, „wreck havoc“). Zusammengeschriebene Wörter („eventhough“, „infront“). Ein Satz, der eine Frage stellt, aber mit einem Punkt endet („What do you want.“), ein Kleinbuchstabe nach einem Fragezeichen oder Ausrufezeichen sowie ein Wort, das über einen Zeilenumbruch hinweg doppelt steht. Mit eingeschaltetem **Stil** werden außerdem „anyway“ statt „anyways“ und „regarding“ statt „in regards to“ vorgeschlagen. Es werden nur eindeutige Fälle markiert. Dadurch werden viele Fehler übersehen, und es kann auch falsch liegen: Passt ein Vorschlag nicht zu Ihrem Satz, wählen Sie **Dieses Problem ignorieren**. Schwierigere Fälle, etwa ein Verb weit entfernt von seinem Subjekt, werden nicht geprüft.

## Das gesamte Dokument prüfen

1. Klicken Sie auf **Überprüfen > Dokumentprüfung > Rechtschreibung** oder drücken Sie F7.
2. Das Dialogfeld **Rechtschreibung prüfen** zeigt das erste Problemwort unter **Nicht im Wörterbuch** und darunter die **Vorschläge**.
3. Wählen Sie einen Vorschlag aus oder geben Sie unter **Ändern in** Ihre eigene Schreibweise ein.
4. Klicken Sie auf **Ändern** für dieses Wort oder auf **Alle ändern** für alle Treffer. Mit **Ignorieren** überspringen Sie das Wort, mit **Alle ignorieren** überspringen Sie es für diese Sitzung, und mit **Hinzufügen** speichern Sie es in Ihrer eigenen Wortliste.

JeffPub prüft jedes Textfeld, jede Form und jede Tabelle, beginnend auf der ersten Seite. Ist **Grammatik während der Eingabe prüfen** eingeschaltet, geht die Prüfung nach der Rechtschreibung weiter zu den Grammatikproblemen und zeigt statt **Nicht im Wörterbuch** an, was falsch ist. Am Ende wird eine Meldung angezeigt. Wörter in GROSSBUCHSTABEN und Wörter mit Zahlen werden übersprungen. Das können Sie auf der Registerkarte **Dokumentprüfung** unter **Datei > Optionen** (Fenster **JeffPub-Optionen**) ändern.

## Sprache festlegen

Rechtschreibung und automatische Silbentrennung richten sich nach der Sprache des Textes. Text ohne eingestellte Sprache wird als Englisch (USA) geprüft. JeffPub hat Wörterbücher für Englisch (USA, Vereinigtes Königreich, Kanada und Australien), Spanisch (21 Regionen, von Argentinien bis Venezuela, darunter Mexiko und Spanien), Französisch, Deutsch, Italienisch, Niederländisch und Portugiesisch (Brasilien und Portugal).

1. Markieren Sie den Text.
2. Klicken Sie auf **Überprüfen > Sprache > Sprache für die Dokumentprüfung festlegen…**
3. Wählen Sie eine Sprache. Für Text wie Namen oder Codes wählen Sie **Rechtschreibung nicht prüfen**.

## Ein passenderes Wort finden

- **Thesaurus:** Klicken Sie in ein Wort und dann auf **Überprüfen > Dokumentprüfung > Thesaurus** (Umschalt+F7). Wählen Sie ein Synonym, also ein Wort mit ähnlicher Bedeutung. Klicken Sie auf **Einfügen**, um Ihr Wort zu ersetzen. **Nachschlagen** sucht nach dem ausgewählten Synonym.
- **Recherche:** Klicken Sie auf **Überprüfen > Dokumentprüfung > Recherche** (Alt+F7), um den Bereich **Recherche** zu öffnen. Geben Sie ein Wort unter **Suchen nach** ein und klicken Sie auf **Nachschlagen**.

Beides nutzt einen in JeffPub eingebauten Thesaurus, nur für Englisch. Nichts, was Sie eingeben, wird online übertragen.

## Silbentrennung

Die Silbentrennung teilt lange Wörter am Zeilenende mit einem Bindestrich, damit die Zeilen gleichmäßig aussehen. Neue Textfelder trennen standardmäßig. Um das für neue Felder zu ändern, siehe **Automatisch trennen in neuen Textfeldern** auf der Registerkarte **Erweitert** unter **Datei > Optionen** (Fenster **JeffPub-Optionen**).

Um einen einzelnen Textabschnitt zu ändern, klicken Sie in sein Textfeld und dann auf **Überprüfen > Prüfen > Silbentrennung…** (Strg+Umschalt+H). Sie können auch **Textfeld > Text > Silbentrennung** verwenden. Im Dialogfeld **Silbentrennung**:

- **Diesen Textabschnitt automatisch trennen** schaltet die Silbentrennung ein oder aus.
- **Trennzone** legt fest, wie viel leerer Platz am Zeilenende höchstens bleiben darf, bevor JeffPub stattdessen ein Wort trennt.
- **Bedingten Trennstrich einfügen** fügt an der Einfügemarke einen Trennstrich ein. Er wird nur angezeigt, wenn das Wort dort umbricht.
- **Bedingte Trennstriche hinzufügen** fügt an jeder Stelle, an der ein langes Wort umbrechen kann, einen ein.

## Text übersetzen

Markieren Sie einen Text und klicken Sie auf **Überprüfen > Sprache > Übersetzen**. Der Bereich Übersetzen übersetzt ihn auf Ihrem Computer und kann den Text ersetzen oder die Übersetzung darunter einfügen. Siehe [Text übersetzen](translate).

## Siehe auch

- [Text suchen und ersetzen](find-replace)
- [Die Registerkarte Überprüfen](tab-review)
- [Textfelder hinzufügen und formatieren](text-boxes)
