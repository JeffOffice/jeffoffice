# Sicherheit: worauf eine Datei zugreifen darf
<!-- keywords: Vertrauensstellen, Sicherheit, Makros, verknüpfte Dateien, Verknüpfungen, verknüpfte Bilder, verknüpfte Medien, Internet, heruntergeladen, schreibgeschützt, geschützt, externe Verknüpfungen, Programme, sicher -->

Eine Datei kann auf andere Dinge verweisen: auf Dateien, Webseiten, Filme, sogar auf Programme. Auf der Seite **Sicherheit** legen Sie fest, wie JeffWrite damit umgeht. Klicken Sie auf **Datei > Optionen** und dann auf die Registerkarte **Sicherheit**. Klicken Sie auf **OK**, um Ihre Änderungen zu übernehmen, oder auf **Abbrechen**, um sie zu verwerfen.

Diese Einstellungen gelten für alle JeffOffice-Apps: Ändern Sie eine in einer App, ändert sie sich in allen. Eine Zeile für etwas, das eine App nicht bietet, zeigt **Trifft nicht zu** und ist ausgegraut.

## Makros

Makros sind kleine Programme, die in einer Datei gespeichert sind. JeffWrite behält sie in der Datei, sodass sie beim Speichern erhalten bleiben, und **führt sie nie aus**. Es gibt keine Einstellung, die sie ausführt.

## Verknüpfte Dateien und Arbeitsmappenverknüpfungen

Dies trifft in JeffWrite nicht zu: Es gibt keine verknüpften Dateien, die aktualisiert werden könnten. Die Zeile ist ausgegraut.

## Verknüpfte Filme und Töne

Dies trifft in JeffWrite nicht zu: Es gibt keine verknüpften Filme oder Töne, die wiedergegeben werden könnten. Die Zeile ist ausgegraut.

## Dateien aus dem Internet oder von anderen Computern

Eine Datei, die Sie heruntergeladen haben oder die auf einem anderen Computer in Ihrem Netzwerk liegt, ist möglicherweise nicht sicher. Diese Auswahl legt fest, wie JeffWrite sie öffnet.

- **Zuerst schreibgeschützt öffnen** ist die übliche Wahl. Die Datei öffnet sich zum Lesen, aber Sie können sie nicht ändern. Eine Leiste unter der Datei weist darauf hin. Klicken Sie auf der Leiste auf **Bearbeitung aktivieren**, um diese eine Datei zu bearbeiten (bis Sie das Programm schließen). Wenn Sie sie danach an derselben Stelle speichern, wird die Kennzeichnung als heruntergeladene Datei von der Datei entfernt. Alternativ verwenden Sie **Speichern unter**, um eine Kopie zu erstellen, oder wechseln Sie in dieser Einstellung zur nächsten Option. Eine reine Textdatei (eine **.txt**-Datei, die Text enthält) bildet eine Ausnahme: Sie wird zum Bearbeiten geöffnet, weil darin nichts enthalten sein kann, das über die Datei hinaus wirkt. Ein Dokument, das nur einen solchen Namen trägt, wird weiterhin zum Lesen geöffnet.
- **Normal öffnen** öffnet jede Datei auf die gleiche Weise.

Eine Datei, die Sie über **Als Kopie öffnen**, **Öffnen und reparieren** oder **Schreibgeschützt öffnen** auf der Seite **Datei** öffnen, wird immer auf diese Weise geöffnet, unabhängig von dieser Einstellung.

## Verknüpfungen, die ein Programm starten

Eine Verknüpfung, die ein Programm oder ein Skript starten würde (eine Datei mit der Endung .exe, .bat, .sh und so weiter), wird **immer abgelehnt**. JeffWrite zeigt einen Hinweis an, und nichts wird ausgeführt. Eine Verknüpfung zu einer Datei auf einem anderen Computer wird nie ohne Rückfrage verfolgt. Keine Einstellung ändert das.

## Siehe auch

- [JeffWrite-Einstellungen ändern](options)
- [Verknüpfungen](links)
