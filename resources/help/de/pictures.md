# Bilder einfügen und anpassen
<!-- keywords: Bildeffekte, Schatten, Spiegelung, Leuchten, weiche Kanten, Abschrägung, 3D-Drehung, Bild und Größe zurücksetzen, Foto, Bild, Bild einfügen, zuschneiden, Clipart, PDF-Seite, jpg, png, svg, neu einfärben, Alternativtext, Beschriftung, Platzhalter, Grafik-Manager, Onlinebilder, mit Datei verknüpfen, verknüpftes Bild, einfügen und verknüpfen, einbetten, fehlendes Bild, neu verknüpfen -->

Ein Bild sitzt in einem Rahmen. Sie können das Bild zuschneiden sowie den Rahmen verschieben und in der Größe ändern.

## Ein Bild aus einer Datei einfügen

1. Klicken Sie auf **Einfügen > Illustrationen > Bilder**.
2. Wählen Sie im Fenster **Bild einfügen** eine Datei aus. JeffPub öffnet PNG-, JPEG-, GIF-, BMP-, TIFF-, WebP-, SVG-, WMF-, EMF-, ICO- und PDF-Dateien.
3. Wählen Sie unter **Einfügen als**, das neben der Dateiliste steht und mit der Tabulatortaste erreichbar ist, **Einfügen**, **Mit Datei verknüpfen** oder **Einfügen und verknüpfen**. **Einfügen** ist jedes Mal vorausgewählt, wenn sich das Fenster öffnet. Siehe „Ein Bild mit seiner Datei verknüpfen“ weiter unten.
4. Klicken Sie auf **Öffnen**.

Das Bild wird in der Mitte der Seite eingefügt. Sie können auch eine Bilddatei auf die Seite ziehen; dabei wird immer **Einfügen** verwendet.

JeffPub liest Bilddateien bis zu 256 MB. Eine größere Datei wird abgelehnt, ebenso eine leere Datei oder etwas, das keine gewöhnliche Datei auf dem Datenträger ist, etwa ein Gerät oder eine Pipe. Die Meldung besagt, dass JeffPub die Datei nicht als Bild lesen kann.

Wenn Sie mehrere Bilder auf einmal auswählen, werden sie als Miniaturansichten im Arbeitsbereich angeordnet, dem grauen Bereich neben der Seite. Ziehen Sie die gewünschten auf die Seite.

Hat eine PDF-Datei mehr als eine Seite, zeigt das Fenster **PDF-Seite einfügen** jede Seite. Wählen Sie eine aus und klicken Sie auf **OK**.

Eine Zeichnung (SVG) oder PDF-Seite, deren Zeichnen JeffPub mehr als einige Sekunden kosten würde, etwa weil sie sehr viele weiche Schatten oder transparente Ebenen enthält, wird nicht gezeichnet. An ihrer Stelle erscheint ein graues Feld mit dem Text „Dieses Bild ist zu komplex zum Zeichnen.“, auch beim Drucken und in exportierten Dateien. JeffPub weist in der Statusleiste einmal darauf hin. Das Bild selbst geht dabei nicht verloren: Es bleibt in der Publikation, und beim Speichern bleibt es genau so erhalten, wie es war. Zeichnungen, die länger brauchen, aber gezeichnet werden, bleiben nach dem Zeichnen gespeichert, sodass sie beim erneuten Anzeigen schnell erscheinen. Der Designprüfung wird jedes dieser Bilder aufgeführt („Ein Bild ist zu komplex zum Zeichnen und wird als graues Feld gedruckt.“). Vor dem Drucken oder Exportieren fragt JeffPub einmal nach und nennt die Anzahl, damit Sie abbrechen oder fortfahren können. In einem Rahmen, der für den Text zu klein ist, wird nur das Bildsymbol angezeigt. Ein JPEG-Foto, dessen Öffnen weit länger dauern würde als bei einem echten Foto, weil es in so vielen Durchgängen (Scans) gespeichert ist oder überwiegend aus einer sehr großen Datei besteht, wird genauso behandelt: Es bleibt unverändert, wird als dasselbe graue Feld angezeigt und nicht geöffnet. Ein echtes Foto liegt weit unter dieser Grenze: Ein 100-Megapixel-Foto mit 10 Durchgängen in einer 40-MB-Datei wird geöffnet, ebenso 24- und 50-Megapixel-Fotos dieser Art (die langsamste durchgelassene Datei öffnet sich in etwa 3 Sekunden). Ein Foto auf einer PDF-Seite wird genauso gezählt: Eine Seite mit einem Foto dieser Durchgangszahl wird nicht gezeichnet und erscheint als graues Feld. Ein vollfarbiges Foto mit mehr als etwa 100 Megapixeln, das in mehreren Durchgängen gespeichert ist, bräuchte zum Öffnen mehr als 1 GB Arbeitsspeicher und wird deshalb ebenfalls nicht geöffnet. Die meisten der getesteten Fotos verwendeten höchstens 14 Durchgänge; keines wurde abgelehnt.

## Ein Bild mit seiner Datei verknüpfen

**Einfügen** legt eine Kopie des Bildes in der Publikation ab. Diese Kopie wandert mit der Publikation, doch eine Publikation mit vielen großen Fotos wird dadurch ebenfalls groß. Eine Verknüpfung behält die Fotos stattdessen in ihren eigenen Dateien.

- **Einfügen** kopiert das Bild in die Publikation. Das ist die übliche Wahl.
- **Mit Datei verknüpfen** speichert nur den Ort der Datei und eine kleine Vorschau mit höchstens 512 Pixeln an der längsten Seite. Das Bild auf der Seite sowie im Ausdruck, in einer PDF-Datei oder einem E-Book stammt in voller Qualität aus der Datei. Wird die Datei verschoben oder gelöscht, zeigt die Seite stattdessen die kleine Vorschau.
- **Einfügen und verknüpfen** tut beides. Die Publikation behält das vollständige Bild und die Verknüpfung. Wenn Sie die Publikation öffnen und sich die Datei geändert hat, liest JeffPub sie erneut ein und ersetzt die Kopie.

JeffPub merkt sich den vollständigen Speicherort der Datei und zusätzlich, wo sie relativ zur Publikation liegt, etwa „der Ordner Fotos neben ihr“. Verschieben Sie die Publikation zusammen mit ihren Bildern, werden die Bilder über den relativen Ort wiedergefunden. Lassen Sie die Ordner so, wie sie sind.

JeffPub öffnet die Datei eines verknüpften Bildes nur dann von selbst, wenn sie im Ordner der Publikation oder in einem Unterordner liegt. Ein Bild, das mit einer Datei irgendwo anders verknüpft ist, zeigt seine gespeicherte Vorschau, unscharf, und wird als **Nicht aktualisiert** markiert, bis Sie es auswählen und im Grafik-Manager auf **Verknüpfung aktualisieren** klicken. So kann eine Publikation, die Ihnen jemand schickt, nicht auf Ihren Computer zugreifen. Damit Bilder von selbst geladen werden, legen Sie sie in den Ordner der Publikation.

Der **Grafik-Manager** zeigt für jedes Bild an, ob es **Eingebettet**, **Verknüpft**, **Fehlt**, **Geändert** oder **Nicht aktualisiert** ist, und bietet Schaltflächen, um eine Verknüpfung zu aktualisieren, auf eine andere Datei zu zeigen oder in eine Kopie umzuwandeln. Siehe [Grafik-Manager](graphics-manager).

Wenn Sie eine Publikation als `.pub`-Datei speichern, eine Pack-and-Go-Datei erstellen oder per E-Mail versenden, legt JeffPub jedes verknüpfte Bild vollständig in die Datei, sodass sie nicht von Dateien abhängt, die zurückbleiben. Fehlt eine verknüpfte Datei dann oder ist das Bild **Nicht aktualisiert**, wird stattdessen seine kleine Vorschau übernommen. Eine geöffnete `.pub`-Datei enthält nie Verknüpfungen: Ihre Bilder werden als Kopien übernommen.

## Einen Bildplatzhalter hinzufügen

Ein Platzhalter ist ein leerer Rahmen, der einen Platz für ein Bild freihält. Klicken Sie auf **Einfügen > Illustrationen > Bildplatzhalter**, doppelklicken Sie dann auf den Rahmen und wählen Sie eine Datei aus. Das Bild füllt den Rahmen aus, und überstehende Ränder werden ausgeblendet. Ein leerer Platzhalter wird nicht gedruckt.

## Kostenlose Bilder online finden

Klicken Sie auf **Einfügen > Illustrationen > Onlinebilder**. Der Bereich **Onlinebilder** durchsucht zwei kostenlose Bibliotheken mit Bildern unter offenen Lizenzen: Openverse, das viele Sammlungen umfasst, und Wikimedia Commons, die Bildbibliothek von Wikipedia.

1. Wählen Sie eine Bibliothek, geben Sie ein, wonach Sie suchen, etwa „roter Stall“, und drücken Sie die Eingabetaste.
2. Klicken Sie auf ein Bild, um zu sehen, wer es gemacht hat und unter welcher Lizenz es steht. Eine Lizenz ist die Gesamtheit der Regeln für die Nutzung des Bildes. Die meisten verlangen, dass Sie den Urheber nennen.
3. Klicken Sie auf **Einfügen**. JeffPub setzt das Bild auf die Seite und verwendet seinen Titel als Alternativtext. Ist **Quellenangabe unter dem Bild hinzufügen** aktiviert, erscheint darunter eine Zeile wie „Roter Stall“ von Pat Lee, CC BY 2.0.

Ihre Suchbegriffe werden an die gewählte Bibliothek gesendet. Prüfen Sie, ob die Lizenz jedes Bildes zu Ihrer Verwendung passt.

Eine Suche zeigt bis zu 24 Bilder an. JeffPub verwendet nur sichere (https-)Webadressen einer Bibliothek und lässt Bilder weg, deren Adresse keine ist. Von Wikimedia Commons kommt ein Bild, das breiter als 1.920 Pixel ist, als Kopie in dieser Breite und nicht als Originalupload. Ein Download über 50 MB oder einer, der zu lange dauert, wird abgebrochen; der Bereich meldet dann, dass das Bild nicht heruntergeladen oder geladen werden konnte.

## Ein Bild zuschneiden

Beim Zuschneiden werden die Ränder eines Bildes ausgeblendet.

1. Klicken Sie auf das Bild und dann auf **Bildformat > Zuschneiden > Zuschneiden**.
2. Ziehen Sie an einem Ziehpunkt, um einen Teil des Bildes auszublenden. Ziehen Sie am Bild, um es im Rahmen zu verschieben.
3. Klicken Sie erneut auf **Zuschneiden** oder drücken Sie **Esc**.

Ebenfalls in der Gruppe **Zuschneiden**: **Seitenverhältnis** schneidet den Rahmen um seine Mitte auf eine Form wie Quadrat, 4 breit mal 3 hoch oder 16 mal 9 zu (das Bild bleibt auf der Seite an seiner Stelle), **Einpassen** zeigt das ganze Bild im Rahmen, **Füllen** füllt den Rahmen aus, **Auf Form zuschneiden** schneidet auf eine Form wie einen Kreis zu, und **Zuschnitt entfernen** zeigt das ganze Bild wieder an.

## Aussehen eines Bildes ändern

Verwenden Sie auf der Registerkarte **Bildformat** die Gruppe **Anpassen**:

- **Hintergrund entfernen**: Entfernt den Hintergrund eines Bildes, etwa die einfarbige Wand hinter einer Person oder das Weiß um ein Logo. Klicken Sie auf das Bild und dann auf **Hintergrund entfernen**. JeffPub erkennt die Farben entlang der Ränder des Bildes und färbt alles, was nach Hintergrund aussieht, rosa ein. Ist zu viel oder zu wenig entfernt, klicken Sie auf der Registerkarte **Hintergrund entfernen** auf **Bereiche zum Behalten markieren** oder **Bereiche zum Entfernen markieren** und ziehen Sie über das Bild; wo sich zwei Markierungen treffen, gewinnt die zuletzt gezeichnete. **Änderungen übernehmen** (oder Eingabetaste) beendet den Vorgang und behält das Ergebnis, **Alle Änderungen verwerfen** (oder Esc) stellt alles wieder her. Die ganze Sitzung ist ein Schritt für **Rückgängig**. Das Bild wird nie abgeschnitten: Klicken Sie erneut auf **Hintergrund entfernen**, um weiter zu markieren, oder auf **Bild zurücksetzen**, um das ganze Bild wiederherzustellen. Ein sehr großes Bild zeigt während der Berechnung ein Feld mit **Abbrechen**. Zeichnungen aus Linien und Formen (SVG) sowie animierte Bilder können keinen Hintergrund entfernt bekommen. Eine .jpub-Datei behält das Entfernen, damit Sie es später erneut bearbeiten können. **Bild zurücksetzen** nimmt das hier vorgenommene Entfernen zurück; **Bild ändern** ist während des Markierens nicht verfügbar. Wenn Sie zu einer anderen Seite wechseln, das Bild löschen oder speichern, endet **Hintergrund entfernen**, und das Markierte bleibt erhalten. Eine .pub-Datei sowie eine PDF-, Webseiten- oder E-Book-Datei enthalten nur das fertige Bild; **Kompatibilität prüfen** weist bei .pub darauf hin. Das fertige Bild wird in der Größe gespeichert, in der es angezeigt wird, und kann daher weich wirken, wenn ein anderes Programm es vergrößert. JeffPub erstellt es bei jedem Speichern aus dem Original neu.
- **Korrekturen**: Wählen Sie ein Paar aus Helligkeit und Kontrast von minus 40 bis plus 40 Prozent oder **Schärfen** bzw. **Weichzeichnen** (jeweils 25 % und 50 % in beide Richtungen). **Bildformat formatieren…** am Ende des Menüs bietet Schieberegler.
- **Neu einfärben** bietet außerdem fünf Stufen der **Farbtemperatur**: Negative Werte sind kühler und blauer, positive wärmer und röter.
- **Künstlerische Effekte**: zeigt eine kleine Vorschau Ihres Bildes mit jedem Effekt (**Unschärfe**, **Bleistift-Graustufen**, **Kantenleuchten** und **Mosaik**). Wählen Sie einen aus, um ihn zu verwenden, oder **Kein künstlerischer Effekt**, um ihn zu entfernen. Jede Wahl ist ein Schritt für **Rückgängig**, und **Bild zurücksetzen** entfernt sie. Das Bild selbst wird nie verändert. In einer .pub-Datei wird das fertige Bild gespeichert, und **Kompatibilität prüfen** meldet, dass der Effekt dort nicht mehr geändert werden kann. Ein Effekt entfernt das Originalbild nicht aus der Datei: **Unschärfe** und **Mosaik** verbergen nichts vor jemandem, der die Datei bekommt, denn das Original ist weiterhin enthalten. Um das Original zu entfernen, wählen Sie **Datei**, dann **Info**, dann **Publikation prüfen** und klicken neben **Originalbilder unter Bildeffekten gespeichert** auf **Originale entfernen**. Das Bild behält dann nur sein fertiges Aussehen, und **Bild zurücksetzen** kann das Original nicht mehr zurückbringen. In derselben Liste steht **Abgeschnittene Bildteile**: Ein zugeschnittenes Bild enthält weiterhin die Teile, die Sie aus dem Blickfeld geschnitten haben. **Abgeschnittene Teile entfernen** kürzt jedes Bild auf das, was sichtbar ist, sodass die Seite genau so aussieht wie vorher. (Ein Bild mit Effekt wird zuerst zu seinem fertigen Bild, und ein Bild, das kleiner dargestellt wird, als es gespeichert ist, bleibt unverändert; die Liste weist darauf hin.) Während ein Effekt noch berechnet wird, zeigt ein **Unschärfe**- oder **Mosaik**-Bild eine einfarbige Fläche aus seiner Durchschnittsfarbe, nie das Bild, das es verbirgt, und Diashow, Druck und Speichern warten, bis die Berechnung fertig ist.
- **Neu einfärben**: Machen Sie das Bild zu Graustufen, Sepia, Ausgewaschen, Schwarzweiß oder einem Akzentton. **Transparente Farbe festlegen** macht die Farbe in der oberen linken Ecke des Bildes durchsichtig.
- **Transparenz…**: Blendet das ganze Bild aus.
- **Bild zurücksetzen**: Nimmt jede Änderung in dieser Liste zurück sowie Rahmen, Form und Effekte des Bildes. Auch der Zuschnitt geht verloren, sodass der Rahmen das ganze Bild zeigt. Klicken Sie auf den Pfeil daneben für **Bild und Größe zurücksetzen**, das das Bild außerdem auf die Größe bringt, die es in seiner Datei hat.
- **Bilder komprimieren…**: verkleinert die Datei, indem der Detailgrad auf 300, 220 oder 96 ppi (Pixel pro Zoll) gesenkt wird. Standardmäßig ändert das alle Bilder und löscht zugeschnittene Bereiche.
- **In Formen umwandeln**: Macht aus einem SVG-Bild (einer Zeichnung aus Linien und Formen) bearbeitbare Formen, die dort abgeschnitten werden, wo die Zeichnung sie beschneidet. Text und Bilder darin bleiben unberücksichtigt.

## Bildformatvorlagen, Rahmen und Effekte

Verwenden Sie die Gruppe **Bildformatvorlagen** auf der Registerkarte **Bildformat**:

- Die **Galerie** zeigt etwa zwei Dutzend fertige Looks: Rahmen, Schatten, Spiegelungen, weiche Kanten, abgerundete und ovale Formen, eine Drehung im Raum, ein Leuchten und Abschrägungen. Eine Abschrägung ist eine schräge Kante, die das Bild erhaben wirken lässt. Jede Kachel zeigt Ihre Farben. Klicken Sie auf eine, um dem Bild diesen Look zu geben. Eine Formatvorlage legt Form, Rahmen und Effekte gemeinsam fest und ersetzt die vorhandenen. Zuschnitt, Größe und Farben bleiben erhalten.
- **Bildrahmen** legt die Farbe, die **Stärke** (wie dick die Linie ist) und die **Striche** (eine durchgezogene, gepunktete oder gestrichelte Linie) fest. **Keine Kontur** entfernt den Rahmen.
- **Bildeffekte** öffnet **Schatten**, **Spiegelung**, **Leuchten**, **Weiche Kanten**, **Abschrägung** und **3D-Drehung**. Jeder hat fertige Auswahlmöglichkeiten. Wählen Sie eine aus, um sie hinzuzufügen. Die übrigen Effekte bleiben erhalten. Wählen Sie den ersten Eintrag, etwa **Kein Schatten**, um einen Effekt zu entfernen. **Weitere Effektoptionen…** öffnet **Objekt formatieren**.

Jede dieser Änderungen ist ein Schritt für Rückgängig.

## Beschriftung, Alternativtext und Tauschen

- **Bildformat > Bildformatvorlagen > Beschriftung** fügt ein Textfeld unter dem Bild hinzu.
- Alternativtext ist eine kurze Beschreibung für Menschen, die das Bild nicht sehen können, etwa für Nutzer von Screenreadern. Klicken Sie mit der rechten Maustaste auf das Bild, wählen Sie **Objekt formatieren…**, öffnen Sie die Registerkarte **Alternativtext** und geben Sie unter **Alternativtext** ihn ein.
- **Bildformat > Einfügen > Bild ändern** setzt eine andere Datei in denselben Rahmen. Der Rahmen behält seine Größe, seine Position und sein Aussehen: Rahmen, Form, Effekte und Farbänderungen. Hat das neue Bild dieselbe Form wie das alte, bleibt auch der Zuschnitt erhalten. Hat es eine andere Form, füllt es den Rahmen aus. Klicken Sie auf den Pfeil neben **Bild ändern** und wählen Sie **Aus Zwischenablage**, um das kopierte Bild statt einer Datei zu verwenden; das Verhalten ist dasselbe, und die Option ist deaktiviert, wenn die Zwischenablage kein Bild enthält.
- Um zwei Bilder zu tauschen, ziehen Sie eines auf das andere. Erscheint der Hinweis **Loslassen, um die Bilder zu tauschen**, lassen Sie los: Die Bilder wechseln ihre Rahmen, und der gezogene Rahmen kehrt an seine Stelle zurück. Oder halten Sie Umschalt, klicken Sie beide an und klicken Sie auf **Tauschen**. Halten Sie beim Ziehen Strg gedrückt, um stattdessen ein Bild zu kopieren. Eine Kopie, die Sie über einem anderen Bild loslassen, bleibt dort, wo Sie sie abgelegt haben, und es wird nichts getauscht.

## Ein Arbeitsblatt einfügen

Ein Arbeitsblatt ist ein kleines Raster aus Zellen mit Zahlen, Text und Formeln, das auf einer Seite liegt. Klicken Sie zum Hinzufügen auf **Einfügen > Tabellen > Arbeitsblatt** und zeigen Sie dann auf das Raster, um festzulegen, wie viele Spalten und Zeilen es zeigt, und klicken Sie. Sie können auch die Pfeiltasten verwenden und **Eingabe** drücken. Das Arbeitsblatt wird in der Mitte der Seite eingefügt und sofort geöffnet, sodass Sie direkt schreiben können. Das Raster bietet höchstens 10 Spalten mal 8 Zeilen; nach dem Einfügen können Sie darüber hinaus eingeben.

Die weiteren Befehle im Menü **Arbeitsblatt** sind **Leeres Arbeitsblatt**, das eines mit 7 Spalten mal 10 Zeilen erstellt, und **Aus Zwischenablage**, das ein aus JeffWrite, JeffDeck oder JeffCrunch kopiertes Arbeitsblatt einfügt. JeffPub speichert ein Arbeitsblatt in seiner eigenen Datei. Eine .pub-Datei behält nur das Bild davon. Das Einfügen und die anschließende Eingabe sind zwei Schritte in der Liste für **Rückgängig**: Ein Schritt nimmt die Eingabe zurück, ein weiterer entfernt das Arbeitsblatt.

Um das Aussehen eines Arbeitsblatts zu behalten, kopieren Sie in JeffCrunch einen Bereich und verwenden Sie **Aus Zwischenablage**: Schriftarten, Farben, Rahmen, Zahlenformate, Spaltenbreiten, Zeilenhöhen und verbundene Zellen werden übernommen. Formeln werden als ihre Werte eingefügt. Ein Arbeitsblatt behält beim Speichern der Datei, was Sie eingeben und welche Formate Sie darauf anwenden. Ein Dateityp, der ein Arbeitsblatt nicht speichern kann, behält nur das Bild, und **Kompatibilität prüfen** weist darauf hin.

## Ein Arbeitsblatt auf der Seite bearbeiten

Ein Arbeitsblatt, das als Objekt aus JeffDeck oder JeffWrite auf die Seite eingefügt wurde, öffnet sich genau an seiner Stelle. Doppelklicken Sie darauf oder markieren Sie es und drücken Sie **Eingabe**. Seine Zellen erscheinen über der Seite, darüber das Namenfeld und die Bearbeitungsleiste. Klicken Sie auf eine Zelle und tippen Sie. Zum Beenden drücken Sie **Esc**, klicken Sie irgendwo außerhalb des Arbeitsblatts oder wählen Sie einen Befehl der Seite (Speichern, Drucken und die anderen Dateibefehle beenden es zuerst). Die Seite behält, was Sie getan haben, als einen Schritt, den Sie rückgängig machen können. Während das Arbeitsblatt geöffnet ist, zeigt das Menüband die eigene Registerkarte **Start** des Arbeitsblatts mit den Gruppen **Schriftart**, **Ausrichtung**, **Zahl**, **Zellen** und **Bearbeiten** anstelle der üblichen Registerkarten; die üblichen kehren zurück, sobald Sie fertig sind. Ausschneiden, Kopieren und Einfügen des Fensters sind in der Zwischenzeit deaktiviert, da sie auf der Seite arbeiten; drücken Sie zuerst **Esc**, um sie dort zu verwenden. Während Sie in einer Zelle schreiben, verwirft **Esc** diesen Eintrag und lässt das Arbeitsblatt geöffnet; jede andere Art zu beenden behält den Eintrag. Können die Änderungen nicht gespeichert werden (die Datei würde zu groß), meldet JeffPub das und lässt Sie weiterbearbeiten oder ohne sie beenden. Ein Arbeitsblatt, das gedreht, gespiegelt oder zugeschnitten ist, eines auf einer Masterseite und eines in einer Gruppe lassen sich so nicht bearbeiten; JeffPub nennt jeweils den Grund. JeffPub hat noch keinen Befehl „Objekt einfügen“ für Arbeitsblätter, und eine .pub-Datei behält nur das Bild des Arbeitsblatts.

## Alle Bilder anzeigen

Klicken Sie auf **Ansicht > Anzeigen > Grafik-Manager**, um jedes Bild im Bereich **Grafik-Manager** aufzulisten. Wählen Sie eines aus und klicken Sie dann auf **Gehe zu**, um dorthin zu springen, auf **Speichern unter…**, um eine Kopie zu sichern, oder auf **Ersetzen…**, um eine andere Datei zu wählen. Für verknüpfte Bilder gibt es außerdem **Verknüpfung aktualisieren**, **Verknüpfung ändern…** und **Bild einbetten**. Siehe [Grafik-Manager](graphics-manager).

## Siehe auch

- [Grafik-Manager](graphics-manager)
- [Formen und Linien zeichnen](shapes)
- [Objekte verschieben, ausrichten, gruppieren und in Ebenen anordnen](arrange)
- [Die Registerkarte Bildformat](tab-picture-format)
