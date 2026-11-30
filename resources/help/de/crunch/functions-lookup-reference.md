# Nachschlage- und Verweisfunktionen
<!-- keywords: Funktionen, ADRESSE, BEREICHE, SPALTE, SPALTEN, FILTER, FORMELTEXT, PIVOTDATENZUORDNEN, WVERWEIS, VERWEIS, HYPERLINK, INDEX, INDIREKT, VERGLEICH, VERSCHIEBEN, ZEILE, ZEILEN, SORTIEREN, SORTIERENNACH, TRANSPONIEREN, EINDEUTIG, SVERWEIS, XVERWEIS, XVERGLEICH -->

Dies sind die Nachschlage- und Verweisfunktionen, die JeffCrunch berechnen kann. Jede zeigt, wie sie geschrieben wird, was sie tut und was jedes ihrer Argumente bedeutet. Ein Argument in eckigen Klammern ist optional, und „...“ bedeutet, dass Sie beliebig viele weitere des letzten Arguments angeben können. Um eine Funktion auszuprobieren, lesen Sie [Funktion auswählen](insert-function). Während Sie in einer Zelle eine Funktion eingeben, zeigt ein kleiner Tipp unter der Zelle ihre Argumente an. Ein Klick auf den Namen der Funktion im Tipp öffnet ihren Eintrag hier.

## ADRESSE

`ADRESSE(zeilennr; spaltennr; [abs_nr]; [a1]; [tabelle_text])`

Schreibt die Adresse einer Zelle als Text, aus ihrer Zeilen- und Spaltennummer.

- `zeilennr`: Die Nummer der Zeile im Bereich, wobei die erste Zeile als 1 zählt.
- `spaltennr`: Die Nummer der Spalte im Bereich, wobei die erste Spalte als 1 zählt.
- `abs_nr` (optional): Wie viel der Adresse festgelegt ist: 1 alles, 2 nur die Zeile, 3 nur die Spalte, 4 nichts davon.
- `a1` (optional): WAHR oder weggelassen, um die Adresse als Spaltenbuchstabe und Zeilennummer zu lesen; FALSCH, um sie als Zeilen- und Spaltennummern zu lesen.
- `tabelle_text` (optional): Der Name des Blatts, das vor die Adresse gesetzt wird.

## BEREICHE

`BEREICHE(bezug)`

Gibt die Anzahl der getrennten Zellbereiche in einem Bezug an.

- `bezug`: Eine Zelle oder ein Zellbereich.

## SPALTE

`SPALTE([bezug])`

Gibt die Spaltennummer einer Zelle an.

- `bezug` (optional): Eine Zelle oder ein Zellbereich.

## SPALTEN

`SPALTEN(matrix)`

Zählt die Spalten in einem Zellbereich.

- `matrix`: Ein Zellbereich oder eine Liste von Werten, die in geschweiften Klammern geschrieben ist.

## FILTER

`FILTER(matrix; einschluss; [wenn_leer])`

Gibt die Zeilen oder Spalten eines Bereichs zurück, die einen Test bestehen.

- `matrix`: Ein Zellbereich oder eine Liste von Werten, die in geschweiften Klammern geschrieben ist.
- `einschluss`: Eine Spalte oder Zeile mit WAHR- und FALSCH-Werten, einer für jede Zeile oder Spalte des Bereichs: WAHR behält sie bei.
- `wenn_leer` (optional): Was ausgegeben werden soll, wenn keine Zeile oder Spalte den Test besteht (ohne Angabe der Fehler #CALC!).

## FORMELTEXT

`FORMELTEXT(bezug)`

Gibt die Formel einer Zelle als Text zurück.

- `bezug`: Eine Zelle oder ein Zellbereich.

## PIVOTDATENZUORDNEN

`PIVOTDATENZUORDNEN(datenfeld; pivot_tabelle; [feld1]; [element1]; ...)`

Gibt den Wert an, den eine Pivot-Tabelle für einen Wert und die Elemente ihrer Zeilen und Spalten anzeigt. Eine Zelle der Tabelle ist das zweite Argument; die genannten Felder müssen die ersten der Zeilen oder der Spalten sein.

- `datenfeld`: Der Name des Werts, der ausgegeben werden soll, in Anführungszeichen, so wie die Pivot-Tabelle ihn anzeigt („Summe von Betrag“).
- `pivot_tabelle`: Eine beliebige Zelle der Pivot-Tabelle.
- `feld1` (optional): Der Name eines Feldes der Zeilen oder der Spalten, in Anführungszeichen (kann zusammen mit seinem Element weggelassen werden).
- `element1` (optional): Das Element dieses Feldes, für das der Wert ausgegeben werden soll, in Anführungszeichen.
- `...`: Beliebig viele weitere derselben Art wie das vorherige Paar.

## WVERWEIS

`WVERWEIS(suchkriterium; matrix; zeilenindex; [bereich_verweis])`

Sucht einen Wert in der ersten Zeile einer Tabelle und gibt einen Wert aus derselben Spalte zurück.

- `suchkriterium`: Der Wert, nach dem gesucht wird.
- `matrix`: Der Zellbereich, in dem gesucht wird; der gesuchte Wert muss in seiner ersten Zeile stehen.
- `zeilenindex`: Die Nummer der Zeile der Tabelle, aus der ein Wert ausgegeben wird, wobei die erste Zeile als 1 zählt.
- `bereich_verweis` (optional): FALSCH findet eine genaue Übereinstimmung; WAHR oder weggelassen findet den nächstkleineren Wert (die erste Zeile muss aufsteigend sortiert sein).

## HYPERLINK

`HYPERLINK(linkziel; [freundlicher_name])`

Erstellt eine Zelle, die beim Anklicken einen Link öffnet.

Halten Sie **Strg** gedrückt und klicken Sie auf die Zelle, um dem Link zu folgen, oder markieren Sie die Zelle und verwenden Sie **Link öffnen**. Dies funktioniert, wenn die Adresse in der Formel in Anführungszeichen eingegeben ist, wie in `HYPERLINK("https://example.org"; "Weiter")`. Eine Adresse, die aus anderen Zellen berechnet wird, wird angezeigt, aber nicht geöffnet.

- `linkziel`: Wohin der Link führt: eine Webadresse, eine Datei oder eine Stelle in dieser Arbeitsmappe.
- `freundlicher_name` (optional): Der Text, der in der Zelle angezeigt wird (ohne Angabe der Link selbst).

## INDEX

`INDEX(matrix; zeile; [spalte]; [bereichsnr])`

Gibt den Wert an einer Zeile und Spalte eines Zellbereichs zurück.

- `matrix`: Ein Zellbereich oder eine Liste von Werten, die in geschweiften Klammern geschrieben ist.
- `zeile`: Die Nummer der Zeile im Bereich, wobei die erste Zeile als 1 zählt.
- `spalte` (optional): Die Nummer der Spalte im Bereich, wobei die erste Spalte als 1 zählt.
- `bereichsnr` (optional): Welcher Bereich verwendet wird, wenn das erste Argument mehrere nennt (1 für den ersten).

## INDIREKT

`INDIREKT(bezug_text; [a1])`

Gibt die Zelle zurück, auf die eine als Text geschriebene Adresse verweist.

- `bezug_text`: Eine als Text geschriebene Adresse, z. B. „B5“.
- `a1` (optional): WAHR oder weggelassen, um die Adresse als Spaltenbuchstabe und Zeilennummer zu lesen; FALSCH, um sie als Zeilen- und Spaltennummern zu lesen.

## VERWEIS

`VERWEIS(suchkriterium; suchvektor; [ergebnisvektor])`

Sucht einen Wert in einer Zeile oder Spalte und gibt den Wert an derselben Stelle in einer anderen zurück.

- `suchkriterium`: Der Wert, nach dem gesucht wird.
- `suchvektor`: Die eine Zeile oder die eine Spalte mit Zellen, in der gesucht wird.
- `ergebnisvektor` (optional): Die eine Zeile oder die eine Spalte mit Zellen, aus der das Ergebnis ausgegeben wird.

## VERGLEICH

`VERGLEICH(suchkriterium; suchmatrix; [vergleichstyp])`

Gibt die Position eines Werts in einer Liste an.

- `suchkriterium`: Der Wert, nach dem gesucht wird.
- `suchmatrix`: Der Zellbereich, eine Zeile oder eine Spalte, in dem gesucht wird.
- `vergleichstyp` (optional): 1 oder weggelassen findet den größten Wert, der nicht über dem Suchkriterium liegt (die Liste muss aufsteigend sortiert sein); 0 findet eine genaue Übereinstimmung; -1 findet den kleinsten Wert, der nicht unter dem Suchkriterium liegt (die Liste muss absteigend sortiert sein).

## VERSCHIEBEN

`VERSCHIEBEN(bezug; zeilen; spalten; [höhe]; [breite])`

Gibt die Zellen zurück, die eine bestimmte Anzahl von Zeilen und Spalten von einer Startzelle entfernt liegen.

- `bezug`: Eine Zelle oder ein Zellbereich.
- `zeilen`: Um wie viele Zeilen verschoben wird: positiv nach unten, negativ nach oben.
- `spalten`: Um wie viele Spalten verschoben wird: positiv nach rechts, negativ nach links.
- `höhe` (optional): Wie viele Zeilen hoch das Ergebnis ist.
- `breite` (optional): Wie viele Spalten breit das Ergebnis ist.

## ZEILE

`ZEILE([bezug])`

Gibt die Zeilennummer einer Zelle an.

- `bezug` (optional): Eine Zelle oder ein Zellbereich.

## ZEILEN

`ZEILEN(matrix)`

Zählt die Zeilen in einem Zellbereich.

- `matrix`: Ein Zellbereich oder eine Liste von Werten, die in geschweiften Klammern geschrieben ist.

## SORTIEREN

`SORTIEREN(matrix; [sortierindex]; [sortierreihenfolge]; [nach_spalte])`

Gibt einen Bereich zurück, dessen Zeilen oder Spalten sortiert sind.

- `matrix`: Ein Zellbereich oder eine Liste von Werten, die in geschweiften Klammern geschrieben ist.
- `sortierindex` (optional): Die Nummer der Spalte (oder Zeile), nach der sortiert wird (ohne Angabe 1).
- `sortierreihenfolge` (optional): 1 oder weggelassen für aufsteigend; -1 für absteigend.
- `nach_spalte` (optional): WAHR, um nach Spalten zu sortieren; FALSCH oder weggelassen, um nach Zeilen zu sortieren.

## SORTIERENNACH

`SORTIERENNACH(matrix; sortierung1; [sortierreihenfolge1]; ...)`

Gibt einen Bereich zurück, der in der Reihenfolge eines oder mehrerer anderer Bereiche sortiert ist.

- `matrix`: Ein Zellbereich oder eine Liste von Werten, die in geschweiften Klammern geschrieben ist.
- `sortierung1`: Der Zellbereich, nach dessen Reihenfolge der erste Bereich sortiert wird; er hat dieselbe Länge wie der erste Bereich.
- `sortierreihenfolge1` (optional): 1 oder weggelassen für aufsteigend; -1 für absteigend.
- `...`: Beliebig viele weitere derselben Art wie das vorherige Paar.

## TRANSPONIEREN

`TRANSPONIEREN(matrix)`

Macht aus Zeilen Spalten und aus Spalten Zeilen.

- `matrix`: Ein Zellbereich oder eine Liste von Werten, die in geschweiften Klammern geschrieben ist.

## EINDEUTIG

`EINDEUTIG(matrix; [nach_spalte]; [genau_einmal])`

Gibt die verschiedenen Zeilen oder Spalten eines Bereichs zurück.

- `matrix`: Ein Zellbereich oder eine Liste von Werten, die in geschweiften Klammern geschrieben ist.
- `nach_spalte` (optional): WAHR, um nach Spalten zu arbeiten; FALSCH oder weggelassen, um nach Zeilen zu arbeiten.
- `genau_einmal` (optional): WAHR, um nur die Einträge auszugeben, die genau einmal vorkommen; FALSCH oder weggelassen, um jeden verschiedenen Eintrag auszugeben.

## SVERWEIS

`SVERWEIS(suchkriterium; matrix; spaltenindex; [bereich_verweis])`

Sucht einen Wert in der ersten Spalte einer Tabelle und gibt einen Wert aus derselben Zeile zurück.

- `suchkriterium`: Der Wert, nach dem gesucht wird.
- `matrix`: Der Zellbereich, in dem gesucht wird; der gesuchte Wert muss in seiner ersten Spalte stehen.
- `spaltenindex`: Die Nummer der Spalte der Tabelle, aus der ein Wert ausgegeben wird, wobei die erste Spalte als 1 zählt.
- `bereich_verweis` (optional): FALSCH findet eine genaue Übereinstimmung; WAHR oder weggelassen findet den nächstkleineren Wert (die erste Spalte muss aufsteigend sortiert sein).

## XVERWEIS

`XVERWEIS(suchkriterium; suchmatrix; rückgabematrix; [wenn_nicht_gefunden]; [übereinstimmungsmodus]; [suchmodus])`

Sucht einen Wert in einer Liste und gibt den passenden Eintrag einer anderen Liste zurück.

- `suchkriterium`: Der Wert, nach dem gesucht wird.
- `suchmatrix`: Der Zellbereich, eine Zeile oder eine Spalte, in dem gesucht wird.
- `rückgabematrix`: Der Zellbereich, aus dem die Übereinstimmung zurückgegeben wird.
- `wenn_nicht_gefunden` (optional): Was ausgegeben werden soll, wenn es keine Übereinstimmung gibt (ohne Angabe der Fehler #NV).
- `übereinstimmungsmodus` (optional): 0 oder weggelassen für eine genaue Übereinstimmung, -1 für den nächstkleineren Wert, 1 für den nächstgrößeren Wert, 2 für Platzhalter.
- `suchmodus` (optional): 1 oder weggelassen, um vom ersten Eintrag an zu suchen, -1 vom letzten an, 2 oder -2 für eine binäre Suche in einer sortierten Liste.

## XVERGLEICH

`XVERGLEICH(suchkriterium; suchmatrix; [übereinstimmungsmodus]; [suchmodus])`

Gibt die Position eines Werts in einer Liste an, mit Auswahlmöglichkeiten dafür, wie verglichen und in welcher Richtung gesucht wird.

- `suchkriterium`: Der Wert, nach dem gesucht wird.
- `suchmatrix`: Der Zellbereich, eine Zeile oder eine Spalte, in dem gesucht wird.
- `übereinstimmungsmodus` (optional): 0 oder weggelassen für eine genaue Übereinstimmung, -1 für den nächstkleineren Wert, 1 für den nächstgrößeren Wert, 2 für Platzhalter.
- `suchmodus` (optional): 1 oder weggelassen, um vom ersten Eintrag an zu suchen, -1 vom letzten an, 2 oder -2 für eine binäre Suche in einer sortierten Liste.
