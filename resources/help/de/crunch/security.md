# Sicherheit: worauf eine Datei zugreifen darf
<!-- keywords: Vertrauensstellungscenter, Sicherheit, Makros, verknüpfte Dateien, Verknüpfungen, verknüpfte Bilder, verknüpfte Medien, Internet, heruntergeladen, schreibgeschützt, geschützt, externe Verknüpfungen, Programme, sicher, Vertrauensstellung, Links, Datei öffnen, Freigabe -->

Eine Datei kann auf andere Dinge verweisen: auf Dateien, Webseiten, Videos, sogar auf Programme. Auf der Seite **Sicherheit** legen Sie fest, was JeffCrunch in solchen Fällen tut. Klicken Sie auf **Datei > Optionen** und dann auf die Registerkarte **Sicherheit**. Klicken Sie auf **OK**, um Ihre Änderungen zu übernehmen, oder auf **Abbrechen**, um sie zu verwerfen.

Diese Einstellungen gelten für alle JeffOffice-Apps: Ändern Sie eine davon in einer App, ändert sie sich in allen. Eine Zeile für etwas, das eine App nicht unterstützt, zeigt **Trifft nicht zu** und ist ausgegraut.

## Makros

Makros sind kleine Programme, die in einer Datei gespeichert sind. JeffCrunch behält sie in der Datei, sodass sie beim Speichern erhalten bleiben, und es **führt sie nie aus**. Es gibt keine Einstellung, die sie ausführt.

## Verknüpfte Dateien und Arbeitsmappenverknüpfungen

Hier geht es um die anderen Dateien, die eine Arbeitsmappe liest, etwa die Arbeitsmappen, von denen sie Zahlen bezieht, die sogenannten **Verknüpfungen**, die Dateien, die ihre Abfragen lesen, sowie die Dateien, aus denen ihre Pivot-Tabellen erstellt werden. Die Auswahl bestimmt, was JeffCrunch tut, wenn es eine Arbeitsmappe öffnet, die solche Dateien liest, und wenn Sie bei ihren Abfragen und Pivot-Tabellen **Aktualisieren** oder **Alle aktualisieren** verwenden.

- **Vor dem Lesen fragen** ist die übliche Wahl. Bevor JeffCrunch eine dieser Dateien liest, zeigt es den vollständigen Pfad der Datei an und fragt nach. Klicken Sie nur dann auf **Datei lesen**, wenn Sie dem Ursprung der Arbeitsmappe vertrauen. **Nicht lesen**, die Standardschaltfläche, liest nichts und lässt die Arbeitsmappe unverändert. Diese Option fragt bei jedem Öffnen einer Arbeitsmappe, danach einmal für jede Datei. Nachdem Sie für eine Datei auf **Datei lesen** geklickt haben, fragt JeffCrunch in diesem Fenster nicht erneut nach derselben Datei, bis Sie das Fenster schließen.
- **Werte aktualisieren** liest eine Datei ohne Nachfrage nur dann, wenn Sie bereits zugestimmt haben, dass genau diese Arbeitsmappe genau diese Datei liest. Für jede andere Datei, auch für eine Datei, die in einer Arbeitsmappe genannt ist, die Ihnen gerade jemand geschickt hat, wird weiterhin zuerst nachgefragt, auf dieselbe Weise.
- **Nie aktualisieren** liest beim Öffnen einer Arbeitsmappe nichts und zeigt keine Frage an. Die Zahlen, die die Datei gespeichert hat, bleiben erhalten. Wenn Sie selbst auf **Aktualisieren** klicken, ist das eine ausdrückliche Anforderung, daher zeigt JeffCrunch dann die Frage an. Nachdem Sie auf **Datei lesen** geklickt haben, fragt es in diesem Fenster nicht erneut nach derselben Datei.

## Was gemerkt wird

Wenn Sie auf **Datei lesen** oder **Dateien lesen** klicken, merkt sich JeffCrunch dieses Paar: diese Arbeitsmappe und diese Datei, jeweils mit vollständigem Pfad. Nur das Paar wird gemerkt. Wird die Arbeitsmappe verschoben oder umbenannt, so bearbeitet, dass sie eine andere Datei liest, oder wird die Datei durch eine Verknüpfung auf eine andere Datei ersetzt, fragt JeffCrunch erneut nach. Eine Arbeitsmappe, die Sie noch nie gespeichert haben, hat keinen Pfad, daher wird nach dem Schließen nichts über sie gemerkt. JeffCrunch liest genau die Datei, die das Feld angezeigt hat: Wird diese Datei während das Feld geöffnet ist durch eine Verknüpfung oder einen anderen Speicherort ersetzt, liest es nichts und teilt Ihnen mit, dass sich die Datei geändert hat.

Die Paare werden nur in Ihren eigenen Einstellungen auf diesem Computer gespeichert, nie in einer Arbeitsmappe. Daher kann eine Arbeitsmappe kein Paar hinzufügen, und niemand, der eine Arbeitsmappe von Ihnen erhält, bekommt diese Paare. Die Einstellungen speichern von jedem Pfad eine verschlüsselte Form, nicht den Pfad selbst. Es werden bis zu 2.000 Paare gespeichert; gibt es mehr, wird zuerst das Paar vergessen, das am längsten nicht verwendet wurde.

Unter **Optionen > Sicherheit** sehen Sie, wie viele Paare gemerkt sind (**Gespeicherte Freigaben**). Klicken Sie auf **Alle vergessen**, um sie alle auf einmal zu vergessen. Keine Arbeitsmappe wird dabei verändert, und bei jeder wird beim nächsten Mal wieder nachgefragt.

Eine Arbeitsmappe, die in ihrer eigenen **Startaufforderung** (**Daten > Verknüpfungen bearbeiten**) „nie“ festlegt, wird immer in Ruhe gelassen. Eine Arbeitsmappe auf einem anderen Computer wird beim Öffnen einer Datei nie gelesen, egal, was Sie wählen. Sie können **Werte aktualisieren** in **Verknüpfungen bearbeiten** jederzeit selbst verwenden.

## Verknüpfte Videos und Töne

Dies trifft in JeffCrunch nicht zu: Das Programm hat keine verknüpften Videos oder Töne abzuspielen. Die Zeile ist ausgegraut.

## Dateien aus dem Internet oder von anderen Computern

Eine Datei, die Sie heruntergeladen haben oder die auf einem anderen Computer in Ihrem Netzwerk liegt, ist möglicherweise nicht sicher. Diese Auswahl legt fest, wie JeffCrunch sie öffnet.

- **Zuerst schreibgeschützt öffnen** ist die übliche Wahl. Die Datei wird zum Lesen geöffnet, lässt sich aber nicht ändern. Eine Leiste unter der Datei weist darauf hin. Klicken Sie auf der Leiste auf **Bearbeitung aktivieren**, um nur diese Datei zu ändern (bis Sie das Programm schließen). Wenn Sie sie danach am selben Ort speichern, wird die Download-Markierung von der Datei entfernt. Oder verwenden Sie **Speichern unter**, um eine Kopie zu erstellen, oder wechseln Sie zur nächsten Option.
- **Normal öffnen** öffnet jede Datei auf die gleiche Weise.

Eine Datei, die Sie über **Als Kopie öffnen**, **Öffnen und reparieren** oder **Schreibgeschützt öffnen** im Menü **Datei** öffnen, wird immer so geöffnet, egal was hier eingestellt ist.

## Verknüpfungen, die ein Programm starten

Eine Verknüpfung, die ein Programm oder ein Skript starten würde (eine Datei mit der Endung .exe, .bat, .sh und so weiter), wird **immer abgelehnt**. JeffCrunch teilt Ihnen das mit, und nichts wird ausgeführt. Eine Verknüpfung auf eine Datei auf einem anderen Computer wird nie ohne Rückfrage verfolgt. Keine Einstellung ändert das.

## Siehe auch

- [JeffCrunch-Einstellungen ändern](options)
- [Notizen und Links](notes-links)
