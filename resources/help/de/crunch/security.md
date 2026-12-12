# Sicherheit: worauf eine Datei zugreifen darf

<!-- keywords: Vertrauensstelle, Sicherheit, Makros, verknüpfte Dateien, Verknüpfungen, verknüpfte Bilder, verknüpfte Medien, Internet, heruntergeladen, schreibgeschützt, geschützt, externe Verknüpfungen, Programme, sicher, Datenschutz, Freigabe -->

Eine Datei kann auf andere Dinge verweisen: auf Dateien, Webseiten, Videos und sogar auf Programme. Auf der Seite **Sicherheit** legen Sie fest, wie JeffCrunch damit umgeht. Klicken Sie auf **Datei > Optionen** und dann auf die Registerkarte **Sicherheit**. Klicken Sie auf **OK**, um Ihre Änderungen zu übernehmen, oder auf **Abbrechen**, um sie zu verwerfen.

Diese Einstellungen gelten für alle JeffOffice-Apps: Ändern Sie eine in einer App, wird sie in allen geändert. Eine Zeile für etwas, das eine App nicht hat, zeigt **Trifft nicht zu** und ist ausgegraut.

## Makros

Makros sind kleine Programme, die in einer Datei gespeichert sind. JeffCrunch bewahrt sie in der Datei auf, sodass sie beim Speichern erhalten bleiben, und **führt sie nie aus**. Es gibt keine Einstellung, die sie ausführt.

## Verknüpfte Dateien und Arbeitsmappenverknüpfungen

Hier geht es um die anderen Dateien, die eine Arbeitsmappe liest, etwa Arbeitsmappen, von denen sie Zahlen bezieht (**Verknüpfungen**), Dateien, die ihre Abfragen lesen, und Dateien, aus denen ihre Pivot-Tabellen erstellt werden. Die Auswahl bestimmt, was JeffCrunch tut, wenn es eine Arbeitsmappe öffnet, die solche Dateien liest, und wenn Sie bei ihren Abfragen und Pivot-Tabellen **Aktualisieren** oder **Alle aktualisieren** verwenden.

- **Vorher fragen** ist die übliche Auswahl. Bevor JeffCrunch eine dieser Dateien liest, zeigt es den vollständigen Pfad der Datei und fragt nach. Klicken Sie nur dann auf **Datei lesen**, wenn Sie der Herkunft der Arbeitsmappe vertrauen. **Nicht lesen** ist die Standardschaltfläche; sie liest nichts und lässt die Arbeitsmappe unverändert. Diese Auswahl fragt bei jedem Öffnen einer Arbeitsmappe nach, danach einmal für jede Datei. Nachdem Sie für eine Datei auf **Datei lesen** geklickt haben, fragt JeffCrunch in diesem Fenster nicht erneut nach derselben Datei, bis Sie das Fenster schließen.
- **Immer aktualisieren** liest eine Datei ohne Nachfrage nur, wenn Sie bereits zugestimmt haben, dass genau diese Arbeitsmappe genau diese Datei liest. Für alle anderen Dateien, auch für solche, die in einer Arbeitsmappe genannt sind, die Ihnen jemand gerade geschickt hat, fragt JeffCrunch weiterhin vorher nach.
- **Nie aktualisieren** liest beim Öffnen einer Arbeitsmappe nichts und zeigt keine Frage. Die Zahlen, die die Datei gespeichert hat, bleiben unverändert. Wenn Sie selbst auf **Aktualisieren** klicken, ist das eine Aufforderung, daher zeigt JeffCrunch dann die Frage an. Nachdem Sie auf **Datei lesen** geklickt haben, fragt es in diesem Fenster nicht erneut nach derselben Datei.

## Was gemerkt wird

Wenn Sie auf **Datei lesen** oder **Dateien lesen** klicken, merkt sich JeffCrunch dieses Paar: diese Arbeitsmappe und diese Datei, jeweils mit ihrem vollständigen Pfad. Nur das Paar wird gemerkt. Wird die Arbeitsmappe verschoben oder umbenannt, so bearbeitet, dass sie eine andere Datei liest, oder wird die Datei durch eine Verknüpfung auf eine andere Datei ersetzt, fragt JeffCrunch erneut. Eine Arbeitsmappe, die Sie nie gespeichert haben, hat keinen Pfad, daher wird nach dem Schließen nichts über sie gemerkt. JeffCrunch liest genau die Datei, die im Feld angezeigt wurde: Wird diese Datei während das Feld offen ist durch eine Verknüpfung oder einen anderen Speicherort ersetzt, liest es nichts und teilt Ihnen mit, dass sich die Datei geändert hat.

Die Paare werden nur in Ihren eigenen Einstellungen auf diesem Computer gespeichert, nie in einer Arbeitsmappe. Eine Arbeitsmappe kann also kein Paar hinzufügen, und niemand, der eine Arbeitsmappe von Ihnen erhält, bekommt diese Paare. Die Einstellungen speichern eine verschlüsselte Form jedes Pfads, nicht den Pfad selbst. Es werden bis zu 2.000 Paare gespeichert; sind es mehr, wird das zuletzt vor längerer Zeit verwendete Paar zuerst vergessen.

**Optionen > Sicherheit** zeigt an, wie viele Paare gemerkt sind (**Gemerkte Zustimmungen**). Klicken Sie auf **Alle vergessen**, um alle auf einmal zu vergessen. Keine Arbeitsmappe wird dabei geändert, und jede fragt beim nächsten Mal erneut nach.

Eine Arbeitsmappe, die in ihrer eigenen **Startaufforderung** (**Daten > Verknüpfungen bearbeiten**) „nie“ festlegt, bleibt immer unberührt. Eine Arbeitsmappe auf einem anderen Computer wird beim Öffnen einer Datei nie gelesen, unabhängig von Ihrer Auswahl. Sie können **Werte aktualisieren** in **Verknüpfungen bearbeiten** jederzeit selbst verwenden. Eine Arbeitsmappe, die aus einer Kopie geöffnet wird, die JeffCrunch nach einem Absturz gesichert hat, wird genauso behandelt: Sie fragt nach keiner Datei und liest beim Öffnen keine.

## Verknüpfte Videos und Töne

Dies trifft in JeffCrunch nicht zu: Das Programm hat keine verknüpften Videos oder Töne abzuspielen. Die Zeile ist ausgegraut.

## Dateien aus dem Internet oder von anderen Computern

Eine Datei, die Sie heruntergeladen haben oder die auf einem anderen Computer in Ihrem Netzwerk liegt, ist unter Umständen nicht sicher. Diese Auswahl legt fest, wie JeffCrunch sie öffnet.

- **Zuerst schreibgeschützt öffnen** ist die übliche Auswahl. Die Datei wird geöffnet, damit Sie sie lesen können, aber Sie können sie nicht ändern. Eine Leiste unter der Datei weist darauf hin. Klicken Sie auf der Leiste auf **Bearbeitung aktivieren**, um diese eine Datei zu bearbeiten (bis Sie das Programm schließen). Wenn Sie sie danach am selben Ort speichern, wird die Kennzeichnung als Download von der Datei entfernt. Oder verwenden Sie **Speichern unter**, um eine Kopie anzulegen, oder wechseln Sie in dieser Einstellung zur nächsten Auswahl.
- **Normal öffnen** öffnet jede Datei auf dieselbe Weise.

Eine Datei, die Sie über **Kopie öffnen**, **Öffnen und reparieren** oder **Schreibgeschützt öffnen** im Bereich **Datei** öffnen, wird unabhängig von dieser Einstellung auf diese Weise geöffnet.

## Verknüpfungen, die ein Programm starten

Eine Verknüpfung, die ein Programm oder ein Skript starten würde (eine Datei mit der Endung .exe, .bat, .sh und so weiter), wird **immer abgelehnt**. JeffCrunch informiert Sie, und nichts wird ausgeführt. Eine Verknüpfung auf eine Datei auf einem anderen Computer wird nie ohne vorherige Nachfrage geöffnet. Keine Einstellung ändert das.

## Siehe auch

- [JeffCrunch-Einstellungen ändern](options)
- [Notizen und Links](notes-links)
