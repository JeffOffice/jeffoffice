# Sicherheit: worauf eine Datei zugreifen darf
<!-- keywords: Vertrauensstelle, Sicherheit, Makros, verknüpfte Dateien, Verknüpfungen, verknüpfte Bilder, verknüpfte Medien, Internet, heruntergeladen, schreibgeschützt, geschützt, externe Verknüpfungen, Programme, sicher -->

Eine Datei kann auf andere Dinge verweisen: auf Dateien, Webseiten, Filme und sogar Programme. Auf der Seite **Sicherheit** legen Sie fest, was JeffCrunch dagegen unternimmt. Klicken Sie auf **Datei > Optionen** und dann auf die Registerkarte **Sicherheit**. Klicken Sie auf **OK**, um Ihre Änderungen zu übernehmen, oder auf **Abbrechen**, um sie zu verwerfen.

Diese Einstellungen gelten für alle JeffOffice-Apps: Ändern Sie eine in einer App, ändert sie sich in allen. Eine Zeile für etwas, das eine App nicht bietet, zeigt **Trifft nicht zu** und ist ausgegraut.

## Makros

Makros sind kleine Programme, die in einer Datei gespeichert sind. JeffCrunch bewahrt sie in der Datei auf, sodass sie beim Speichern erhalten bleiben, und **führt sie nie aus**. Es gibt keine Einstellung, die sie ausführt.

## Verknüpfte Dateien und Arbeitsmappenverknüpfungen

Hier geht es um die anderen Dateien, die eine Arbeitsmappe liest, etwa die Arbeitsmappen, von denen sie Zahlen bezieht (**Verknüpfungen** genannt), die Dateien, die ihre Abfragen lesen, und die Dateien, aus denen ihre Pivot-Tabellen erstellt werden. Die Wahl legt fest, was JeffCrunch tut, wenn es eine Arbeitsmappe öffnet, die solche Dateien liest, und wenn Sie bei ihren Abfragen und Pivot-Tabellen **Aktualisieren** oder **Alle aktualisieren** verwenden.

- **Vorher fragen** ist die übliche Wahl. Bevor JeffCrunch eine dieser Dateien liest, zeigt es den vollständigen Pfad der Datei an und fragt nach. Klicken Sie nur dann auf **Datei lesen**, wenn Sie der Herkunft der Arbeitsmappe vertrauen. **Nicht lesen**, die Standardschaltfläche, liest nichts und lässt die Arbeitsmappe unverändert. Diese Einstellung fragt jedes Mal, wenn Sie eine Arbeitsmappe öffnen, und danach einmal für jede Datei. Nachdem Sie für eine Datei auf **Datei lesen** geklickt haben, fragt JeffCrunch in diesem Fenster nicht erneut nach derselben Datei, bis Sie das Fenster schließen.
- **Aktualisieren** liest eine Datei ohne Nachfrage nur dann, wenn Sie bereits zugestimmt haben, dass genau diese Arbeitsmappe genau diese Datei liest. Bei allen anderen Dateien, auch bei einer Datei, die in einer Arbeitsmappe genannt ist, die Ihnen gerade jemand geschickt hat, wird weiterhin zuerst nachgefragt, auf dieselbe Weise.
- **Nie aktualisieren** liest beim Öffnen einer Arbeitsmappe nichts und zeigt keine Frage an. Die Zahlen, die die Datei gespeichert hat, bleiben unverändert. Wenn Sie selbst auf **Aktualisieren** klicken, ist das eine Aufforderung, daher zeigt JeffCrunch dann die Frage an. Nachdem Sie auf **Datei lesen** geklickt haben, fragt es in diesem Fenster nicht erneut nach derselben Datei.

## Was gemerkt wird

Wenn Sie auf **Datei lesen** oder **Dateien lesen** klicken, merkt sich JeffCrunch dieses Paar: diese Arbeitsmappe und jene Datei, jeweils mit vollständigem Pfad. Nur das Paar wird gemerkt. Wird die Arbeitsmappe verschoben oder umbenannt, so bearbeitet, dass sie eine andere Datei liest, oder wird die Datei durch eine Verknüpfung auf eine andere Datei ersetzt, fragt JeffCrunch erneut nach. Eine Arbeitsmappe, die Sie nie gespeichert haben, hat keinen Pfad; daher wird nach dem Schließen nichts über sie gemerkt.

JeffCrunch liest genau die Datei, die im Feld angezeigt wurde. Wird diese Datei, während das Feld geöffnet ist, gegen eine Verknüpfung oder einen anderen Speicherort ausgetauscht, liest es nichts und meldet, dass sich die Datei geändert hat.

Die Paare werden nur in Ihren eigenen Einstellungen auf diesem Computer gespeichert, nie in einer Arbeitsmappe. Deshalb kann eine Arbeitsmappe kein Paar hinzufügen, und niemand, der eine Arbeitsmappe von Ihnen erhält, bekommt diese Paare. Die Einstellungen speichern eine verschlüsselte Form jedes Pfads, nicht den Pfad selbst. Es werden höchstens 2.000 Paare gespeichert; gibt es mehr, wird zuerst das Paar vergessen, das am längsten zurückliegend verwendet wurde.

**Optionen > Sicherheit** zeigt an, wie viele Paare gemerkt sind (**Gemerkte Freigaben**). Klicken Sie auf **Alle vergessen**, um alle auf einmal zu vergessen. Keine Arbeitsmappe wird dabei geändert, und jede fragt beim nächsten Mal erneut nach.

Eine Arbeitsmappe, die in ihrer eigenen **Startaufforderung** (**Daten > Verknüpfungen bearbeiten**) „nie“ angibt, bleibt immer unberührt. Eine Arbeitsmappe auf einem anderen Computer wird beim Öffnen einer Datei nie gelesen, egal welche Wahl Sie treffen. Sie können jederzeit selbst **Werte aktualisieren** in **Verknüpfungen bearbeiten** verwenden. Eine Arbeitsmappe, die aus einer Sicherungskopie geöffnet wird, die JeffCrunch nach einem Absturz angelegt hat, wird genauso behandelt: Sie fragt nach keiner Datei und liest beim Öffnen keine.

## Verknüpfte Filme und Töne

Dies trifft in JeffCrunch nicht zu, denn es hat keine verknüpften Filme oder Töne zum Abspielen. Die Zeile ist ausgegraut.

## Dateien aus dem Internet oder von anderen Computern

Eine heruntergeladene Datei oder eine Datei, die sich in Ihrem Netzwerk auf einem anderen Computer befindet, ist möglicherweise nicht sicher. Diese Einstellung legt fest, wie JeffCrunch sie öffnet.

- **Zuerst schreibgeschützt öffnen** ist die übliche Wahl. Die Datei öffnet sich zum Lesen, aber Sie können sie nicht ändern. Eine Leiste unter der Datei weist darauf hin. Klicken Sie auf der Leiste auf **Bearbeitung aktivieren**, um diese eine Datei zu ändern (bis Sie das Programm schließen). Speichern Sie sie danach unter demselben Namen, wird die Download-Markierung von der Datei entfernt. Oder verwenden Sie **Speichern unter**, um eine Kopie zu erstellen, oder ändern Sie diese Einstellung auf die nächste Wahl. Eine einfache Textdatei (eine **.csv-**, **.tsv**- oder **.txt-**Datei, die Text enthält) bildet eine Ausnahme: Sie öffnet sich bearbeitbar, weil darin nichts auf Dinge außerhalb der Datei verweisen kann. Ihre Zellen bleiben Text, es sei denn, Sie aktivieren beim Öffnen **Formeln lesen**; ist es aktiviert, kann eine Formel eine Verknüpfung erzeugen, die sich erst beim Anklicken öffnet, daher wird die Datei dann nur zum Lesen geöffnet. Eine Arbeitsmappe, die nur einen solchen Namen trägt, und jede Datei, die nicht als Text gelesen wird, wird weiterhin zum Lesen geöffnet.
- **Normal öffnen** öffnet jede Datei auf dieselbe Weise.

Eine Datei, die Sie über **Als Kopie öffnen**, **Öffnen und reparieren** oder **Schreibgeschützt öffnen** im Bereich **Datei** öffnen, wird unabhängig von dieser Einstellung auf diese Weise geöffnet.

## Verknüpfungen, die ein Programm starten

Eine Verknüpfung, die ein Programm oder ein Skript starten würde (eine Datei mit der Endung .exe, .bat, .sh und so weiter), wird **immer abgelehnt**. JeffCrunch teilt Ihnen das mit, und nichts wird ausgeführt. Eine Verknüpfung auf eine Datei auf einem anderen Computer wird nie ohne vorherige Nachfrage verfolgt. Keine Einstellung ändert das.

## Siehe auch

- [JeffCrunch-Einstellungen ändern](options)
- [Notizen und Links](notes-links)
