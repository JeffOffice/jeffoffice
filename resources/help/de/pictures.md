# Bilder einfügen und anpassen
<!-- keywords: Bildeffekte, Schatten, Spiegelung, Leuchten, weiche Kanten, Abschrägung, 3D-Drehung, Bild und Größe zurücksetzen, Foto, Abbildung, Bild einfügen, zuschneiden, Clipart, PDF-Seite, jpg, png, svg, neu einfärben, Alternativtext, Beschriftung, Platzhalter, Grafik-Manager, Onlinebilder, mit Datei verknüpfen, verknüpftes Bild, einfügen und verknüpfen, einbetten, fehlendes Bild, erneut verknüpfen -->

Ein Bild sitzt in einem Rahmen. Sie können das Bild zuschneiden und den Rahmen verschieben oder in der Größe ändern.

## Ein Bild aus einer Datei einfügen

1. Klicken Sie auf **Einfügen > Illustrationen > Bilder**.
2. Wählen Sie im Fenster **Bild einfügen** eine Datei aus. JeffPub öffnet PNG-, JPEG-, GIF-, BMP-, TIFF-, WebP-, SVG-, WMF-, EMF-, ICO- und PDF-Dateien.
3. Wählen Sie unter **Einfügen als**, das sich bei der Dateiliste befindet und mit der Tab-Taste erreichbar ist, entweder **Einfügen**, **Mit Datei verknüpfen** oder **Einfügen und verknüpfen**. Bei jedem Öffnen des Fensters ist **Einfügen** vorgewählt. Siehe „Ein Bild mit seiner Datei verknüpfen“ weiter unten.
4. Klicken Sie auf **Öffnen**.

Das Bild landet in der Mitte der Seite. Sie können eine Bilddatei auch auf die Seite ziehen; dabei wird immer **Einfügen** verwendet.

JeffPub liest Bilddateien bis zu 256 MB. Eine größere Datei wird abgelehnt, ebenso eine leere Datei oder alles, was keine gewöhnliche Datei auf der Festplatte ist, etwa ein Gerät oder eine Pipe. Die Meldung besagt, dass JeffPub die Datei nicht als Bild lesen kann.

Wenn Sie mehrere Bilder auf einmal auswählen, werden sie als Miniaturansichten auf dem Arbeitsbereich angeordnet, dem grauen Bereich neben der Seite. Ziehen Sie die gewünschten Bilder auf die Seite.

Hat eine PDF-Datei mehr als eine Seite, zeigt das Fenster **PDF-Seite einfügen** jede Seite. Wählen Sie eine aus und klicken Sie auf **OK**.

Eine Zeichnung (SVG) oder eine PDF-Seite, deren Zeichnung JeffPub mehr als ein paar Sekunden kosten würde, etwa wegen sehr vieler weicher Schatten oder transparenter Ebenen, wird nicht gezeichnet. An ihrer Stelle erscheint ein graues Feld mit dem Text „Dieses Bild ist zu komplex zum Zeichnen.“, auch im Druck und in exportierten Dateien. JeffPub meldet dies einmal in der Statusleiste. Das Bild selbst geht nicht verloren: Es bleibt in der Publikation, und beim Speichern bleibt es genau so erhalten, wie es war. Zeichnungen, die etwas dauern, aber gezeichnet werden, bleiben nach dem Zeichnen erhalten, sodass sie beim nächsten Anzeigen schnell erscheinen. Die Entwurfsprüfung führt jedes dieser Bilder auf („Ein Bild ist zu komplex zum Zeichnen und wird als graues Feld gedruckt.“). Vor dem Drucken oder Exportieren fragt JeffPub einmal und nennt die Anzahl, sodass Sie abbrechen oder fortfahren können. In einem Rahmen, der zu klein für den Text ist, erscheint nur das Bildsymbol. Ein JPEG-Foto, das sich viel länger öffnen ließe als ein echtes Foto, weil es in sehr vielen Durchgängen (Scans) gespeichert oder überwiegend eine sehr große Datei ist, wird genauso behandelt: Es bleibt unverändert, erscheint als dasselbe graue Feld und wird nicht geöffnet. Ein echtes Foto liegt weit unter dieser Grenze: Ein 100-Megapixel-Foto, in 10 Durchgängen in einer 40-MB-Datei gespeichert, wird geöffnet, ebenso 24- und 50-Megapixel-Fotos dieser Art (die langsamste durchgelassene Datei öffnet sich in etwa 3 Sekunden). Auch ein Foto auf einer PDF-Seite wird so gezählt: Eine Seite mit einem Foto mit so vielen Durchgängen wird nicht gezeichnet und erscheint als graues Feld. Ein farbiges Foto mit mehr als etwa 100 Megapixeln, das in mehreren Durchgängen gespeichert ist, bräuchte mehr als 1 GB Arbeitsspeicher und wird daher ebenfalls nicht geöffnet. Die höchste Durchgangszahl unter den getesteten Fotos lag bei 14; keines davon wurde abgelehnt.

## Ein Bild mit seiner Datei verknüpfen

**Einfügen** legt eine Kopie des Bildes in die Publikation. Diese Kopie wandert mit der Publikation, doch eine Publikation mit vielen großen Fotos wird dadurch ebenfalls groß. Eine Verknüpfung behält die Fotos stattdessen in ihren eigenen Dateien.

- **Einfügen** kopiert das Bild in die Publikation. Das ist die übliche Wahl.
- **Mit Datei verknüpfen** speichert nur den Ort der Datei und eine kleine Vorschau mit höchstens 512 Pixeln an der längsten Seite. Das Bild auf der Seite sowie im Druck, in einer PDF- oder einer E-Book-Datei stammt in voller Qualität aus der Datei. Wird die Datei verschoben oder gelöscht, zeigt die Seite stattdessen die kleine Vorschau.
- **Einfügen und verknüpfen** tut beides. Die Publikation behält das vollständige Bild und die Verknüpfung. Öffnen Sie die Publikation und hat sich die Datei geändert, liest JeffPub sie erneut und ersetzt die Kopie.

JeffPub merkt sich den vollständigen Speicherort der Datei sowie, wo sie im Verhältnis zur Publikation liegt, etwa „der Ordner Fotos neben ihr“. Verschieben Sie die Publikation zusammen mit ihren Bildern, werden diese über die zweite Angabe wiedergefunden. Lassen Sie die Ordner so, wie sie sind.

JeffPub öffnet die Datei eines verknüpften Bildes nur dann von selbst, wenn sie im Ordner der Publikation oder in einem Unterordner liegt. Ein Bild, das mit einer Datei an einem anderen Ort verknüpft ist, zeigt seine gespeicherte, unscharfe Vorschau und wird als **Nicht aktualisiert** markiert, bis Sie es auswählen und im Grafik-Manager auf **Verknüpfung aktualisieren** klicken. So kann eine Publikation, die man Ihnen schickt, nicht auf Ihren Computer zugreifen. Damit Bilder von selbst geladen werden, legen Sie sie in den Ordner der Publikation.

Der **Grafik-Manager** zeigt für jedes Bild, ob es **Eingebettet**, **Verknüpft**, **Fehlt**, **Geändert** oder **Nicht aktualisiert** ist, und bietet Schaltflächen, um eine Verknüpfung zu aktualisieren, auf eine andere Datei zu zeigen oder das Bild in eine Kopie umzuwandeln. Siehe [Grafik-Manager](graphics-manager).

Wenn Sie eine Publikation als `.pub`-Datei speichern, eine Pack-and-Go-Datei erstellen oder per E-Mail versenden, legt JeffPub jedes verknüpfte Bild vollständig in die Datei, sodass sie nicht von Dateien abhängt, die zurückbleiben. Fehlt eine verknüpfte Datei dann oder ist das Bild **Nicht aktualisiert**, wird stattdessen seine kleine Vorschau eingefügt. Eine geöffnete `.pub`-Datei enthält nie Verknüpfungen: Ihre Bilder werden als Kopien übernommen.

## Einen Bildplatzhalter hinzufügen

Ein Platzhalter ist ein leerer Rahmen, der eine Stelle für ein Bild freihält. Klicken Sie auf **Einfügen > Illustrationen > Bildplatzhalter**, doppelklicken Sie dann auf den Rahmen und wählen Sie eine Datei aus. Das Bild füllt den Rahmen aus, und überstehende Ränder werden verborgen. Ein leerer Platzhalter wird nicht gedruckt.

## Kostenlose Bilder online finden

Klicken Sie auf **Einfügen > Illustrationen > Onlinebilder**. Der Bereich **Onlinebilder** durchsucht zwei kostenlose Bibliotheken mit Bildern unter offenen Lizenzen: Openverse, das viele Sammlungen umfasst, und Wikimedia Commons, die Bildbibliothek von Wikipedia.

1. Wählen Sie eine Bibliothek, geben Sie ein, wonach Sie suchen, etwa „roter Stall“, und drücken Sie die Eingabetaste.
2. Klicken Sie auf ein Bild, um zu sehen, von wem es stammt und unter welcher Lizenz es steht. Eine Lizenz ist die Gesamtheit der Regeln für die Nutzung des Bildes. Die meisten verlangen, dass Sie den Urheber nennen.
3. Klicken Sie auf **Einfügen**. JeffPub setzt das Bild auf die Seite und verwendet seinen Titel als Alternativtext. Ist **Quellenangabe unter dem Bild hinzufügen** aktiviert, erscheint darunter eine Zeile wie „Roter Stall“ von Pat Lee, CC BY 2.0.

Ihre Suchbegriffe werden an die gewählte Bibliothek gesendet. Prüfen Sie, ob die Lizenz jedes Bildes zu Ihrer Verwendung passt.

Eine Suche zeigt bis zu 24 Bilder. JeffPub verwendet nur sichere Webadressen (https) einer Bibliothek und lässt ein Bild weg, dessen Adresse keine solche ist. Von Wikimedia Commons kommt ein Bild, das breiter als 1.920 Pixel ist, als Kopie in dieser Breite und nicht als Originaldatei. Ein Download über 50 MB oder einer, der zu lange dauert, wird abgebrochen; der Bereich meldet dann, dass das Bild nicht heruntergeladen oder geladen werden konnte.

## Ein Bild zuschneiden

Beim Zuschneiden werden die Ränder eines Bildes ausgeblendet.

1. Klicken Sie auf das Bild und dann auf **Bildformat > Zuschneiden > Zuschneiden**.
2. Ziehen Sie einen Ziehpunkt, um einen Teil des Bildes auszublenden. Ziehen Sie das Bild, um es im Rahmen zu verschieben.
3. Klicken Sie erneut auf **Zuschneiden** oder drücken Sie **Esc**.

Ebenfalls in der Gruppe **Zuschneiden**: **Seitenverhältnis** schneidet den Rahmen um seine Mitte auf eine Form wie Quadrat, 4 breit zu 3 hoch oder 16 zu 9 zu (das Bild bleibt an seiner Stelle auf der Seite). **Anpassen** zeigt das ganze Bild im Rahmen, **Füllen** füllt den Rahmen aus, **Auf Form zuschneiden** schneidet auf eine Form wie einen Kreis zu, und **Zuschnitt entfernen** zeigt das ganze Bild wieder an.

## Das Aussehen eines Bildes ändern

Verwenden Sie auf der Registerkarte **Bildformat** die Gruppe **Anpassen**:

- **Hintergrund entfernen**: entfernt den Hintergrund eines Bildes, etwa die einfarbige Wand hinter einer Person oder das Weiß um ein Logo. Klicken Sie auf das Bild und dann auf **Hintergrund entfernen**. JeffPub findet die Farben entlang der Ränder des Bildes und färbt alles, was nach Hintergrund aussieht, rosa ein. Ist zu viel oder zu wenig entfernt, klicken Sie auf der Registerkarte **Hintergrund entfernen** auf **Bereiche zum Behalten markieren** oder **Bereiche zum Entfernen markieren** und ziehen Sie über das Bild; wo sich zwei Markierungen treffen, gewinnt die zuletzt gezeichnete. **Änderungen übernehmen** (oder Eingabetaste) beendet den Vorgang und behält das Ergebnis, **Alle Änderungen verwerfen** (oder Esc) stellt alles wieder her. Die ganze Sitzung ist ein einziger Schritt für Rückgängig. Das Bild wird nie zerschnitten: Klicken Sie erneut auf **Hintergrund entfernen**, um weiter zu markieren, oder auf **Bild zurücksetzen**, um das ganze Bild wiederherzustellen. Ein sehr großes Bild zeigt ein Feld mit **Abbrechen**, während JeffPub arbeitet. Zeichnungen aus Linien und Formen (SVG) sowie animierte Bilder können keinen Hintergrund verlieren. Eine .jpub-Datei behält die Entfernung, damit Sie sie später erneut bearbeiten können. **Bild zurücksetzen** nimmt die hier vorgenommene Entfernung zurück; **Bild ändern** ist während des Markierens nicht verfügbar. Wechseln Sie auf eine andere Seite, löschen Sie das Bild oder speichern Sie, beendet das **Hintergrund entfernen** und behält, was Sie markiert haben. Eine .pub-Datei sowie eine PDF-, Webseiten- oder E-Book-Datei enthalten nur das fertige Bild; **Kompatibilität prüfen** weist bei .pub darauf hin. Das fertige Bild wird in der Größe gespeichert, in der es angezeigt wird, und kann daher weich wirken, wenn ein anderes Programm es vergrößert. JeffPub berechnet es bei jedem Speichern hier neu aus dem Original.
- **Korrekturen**: wählen Sie ein Paar aus Helligkeit und Kontrast zwischen minus 40 und plus 40 Prozent oder **Schärfen** bzw. **Weichzeichnen** (jeweils 25 % und 50 %). **Objekt formatieren…** ganz unten im Menü bietet Schieberegler.
- **Neu einfärben** bietet außerdem fünf Stufen der **Farbtemperatur**: negative Werte sind kühler und blauer, positive wärmer und röter.
- **Künstlerische Effekte**: zeigt in jedem Effekt eine kleine Vorschau Ihres Bildes (**Unschärfe**, **Bleistift-Graustufen**, **Kantenleuchten** und **Mosaik**). Wählen Sie einen aus, um ihn zu verwenden, oder **Kein künstlerischer Effekt**, um ihn zu entfernen. Jede Wahl ist ein Schritt für Rückgängig, und **Bild zurücksetzen** nimmt sie zurück. Das Bild selbst wird nie verändert. In einer .pub-Datei wird das fertige Bild gespeichert, und **Kompatibilität prüfen** meldet, dass der Effekt dort nicht mehr geändert werden kann. Ein Effekt entfernt das Originalbild nicht aus der Datei: **Unschärfe** und **Mosaik** verbergen nichts vor jemandem, der die Datei bekommt, weil das Original darin noch enthalten ist. Um das Original zu entfernen, wählen Sie **Datei**, dann **Info**, dann **Publikation prüfen** und klicken neben **Originalbilder unter Bildeffekten gespeichert** auf **Originale entfernen**. Das Bild behält dann nur sein fertiges Aussehen, und **Bild zurücksetzen** kann das Original nicht mehr wiederherstellen. In derselben Liste steht **Abgeschnittene Bildteile**: Ein zugeschnittenes Bild enthält noch die Teile, die Sie außer Sicht geschnitten haben. **Abgeschnittene Teile entfernen** schneidet jedes Bild auf das zurück, was sichtbar ist, sodass die Seite genau gleich aussieht (ein Bild mit Effekt wird zuerst zu seinem fertigen Bild, und ein Bild, das kleiner dargestellt wird, als es gespeichert ist, bleibt unverändert; die Liste sagt dies). Solange ein Effekt noch berechnet wird, erscheint ein **Unschärfe**- oder **Mosaik**-Bild als einfarbige Fläche seiner durchschnittlichen Farbe, nie als das Bild, das es verbirgt, und Diashow, Druck und Speichern warten, bis die Berechnung fertig ist.
- **Neu einfärben**: macht das Bild zu Graustufen, Sepia, Ausgewaschen, Schwarzweiß oder einem Akzentfarbton. **Transparente Farbe festlegen** macht die Farbe in der oberen linken Ecke des Bildes durchsichtig.
- **Transparenz…**: blendet das ganze Bild aus.
- **Bild zurücksetzen**: nimmt jede Änderung in dieser Liste zurück sowie Rahmen, Form und Effekte des Bildes. Auch der Zuschnitt geht verloren, sodass der Rahmen das ganze Bild zeigt. Klicken Sie auf den Pfeil daneben für **Bild und Größe zurücksetzen**, das zusätzlich die Größe wiederherstellt, die das Bild in seiner Datei hat.
- **Bilder komprimieren…**: verkleinert die Datei, indem die Auflösung auf 300, 220 oder 96 ppi (Pixel pro Zoll) gesenkt wird. Standardmäßig betrifft das jedes Bild, und abgeschnittene Bereiche werden gelöscht.
- **In Formen umwandeln**: wandelt ein SVG-Bild (eine Zeichnung aus Linien und Formen) in bearbeitbare Formen um, die dort beschnitten werden, wo die Zeichnung sie abschneidet. Text und Bilder darin bleiben weg.

## Bildformatvorlagen, Rahmen und Effekte

Verwenden Sie die Gruppe **Bildformatvorlagen** auf der Registerkarte **Bildformat**:

- Die **Galerie** zeigt rund zwei Dutzend fertige Looks: Rahmen, Schatten, Spiegelungen, weiche Kanten, abgerundete und ovale Formen, eine Drehung im Raum, ein Leuchten und Abschrägungen. Eine Abschrägung ist eine schräge Kante, die das Bild erhaben wirken lässt. Jede Kachel zeigt Ihre Farben. Klicken Sie auf eine, um dem Bild diesen Look zu geben. Eine Formatvorlage legt Form, Rahmen und Effekte gemeinsam fest und ersetzt die vorhandenen. Der Zuschnitt, die Größe und die Farben bleiben erhalten.
- **Bildrahmen** legt die Farbe, die **Stärke** (wie dick die Linie ist) und die **Striche** (eine durchgezogene, gepunktete oder gestrichelte Linie) fest. **Keine Kontur** entfernt den Rahmen.
- **Bildeffekte** öffnet **Schatten**, **Spiegelung**, **Leuchten**, **Weiche Kanten**, **Abschrägung** und **3D-Drehung**. Jeder hat fertige Auswahlmöglichkeiten. Wählen Sie eine aus, um sie hinzuzufügen. Die anderen Effekte bleiben bestehen. Wählen Sie den ersten Eintrag, etwa **Kein Schatten**, um einen Effekt zu entfernen. **Weitere Effektoptionen…** öffnet **Objekt formatieren**.

Jede dieser Änderungen ist ein Schritt für Rückgängig.

## Beschriftung, Alternativtext und Tauschen

- **Bildformat > Bildformatvorlagen > Beschriftung** fügt unter dem Bild ein Textfeld hinzu.
- Alternativtext ist eine kurze Beschreibung für Menschen, die das Bild nicht sehen können, etwa für Nutzer von Vorlesesoftware. Klicken Sie mit der rechten Maustaste auf das Bild, wählen Sie **Objekt formatieren…**, öffnen Sie die Registerkarte **Alternativtext** und geben Sie unter **Alternativtext** etwas ein.
- **Bildformat > Einfügen > Bild ändern** setzt eine andere Datei in denselben Rahmen. Der Rahmen behält seine Größe, seine Position und sein Aussehen: den Rahmen, die Form, die Effekte und die Farbänderungen. Hat das neue Bild dieselbe Form wie das alte, bleibt auch der Zuschnitt erhalten. Hat es eine andere Form, füllt es den Rahmen aus. Klicken Sie auf den Pfeil neben **Bild ändern** und wählen Sie **Aus Zwischenablage**, um das kopierte Bild statt einer Datei zu verwenden; das funktioniert genauso und ist nicht verfügbar, wenn die Zwischenablage kein Bild enthält.
- Um zwei Bilder zu tauschen, ziehen Sie eines auf das andere. Wenn der Hinweis **Loslassen, um die Bilder zu tauschen** erscheint, lassen Sie los: Die Bilder wechseln ihre Rahmen, und der Rahmen, den Sie gezogen haben, kehrt an seine alte Position zurück. Oder halten Sie Umschalt gedrückt, klicken Sie beide an und klicken Sie auf **Tauschen**. Halten Sie beim Ziehen Strg gedrückt, um stattdessen ein Bild zu kopieren. Eine Kopie, die Sie über einem anderen Bild loslassen, bleibt dort, wo Sie sie abgelegt haben, und es wird nichts getauscht.

## Ein Arbeitsblatt einfügen

Ein Arbeitsblatt ist ein kleines Raster aus Zellen mit Zahlen, Text und Formeln, das auf einer Seite liegt. Um eines hinzuzufügen, klicken Sie auf **Einfügen > Tabellen > Arbeitsblatt** und zeigen dann auf das Raster, um festzulegen, wie viele Spalten und Zeilen es zeigt, und klicken Sie. Sie können auch die Pfeiltasten verwenden und mit der **Eingabetaste** bestätigen. Das Arbeitsblatt wird in der Mitte der Seite eingefügt und sofort geöffnet, sodass Sie gleich schreiben können. Das Raster bietet höchstens 10 Spalten mal 8 Zeilen; Sie können darüber hinaus schreiben, sobald das Arbeitsblatt eingefügt ist.

Die anderen Befehle im Menü **Arbeitsblatt** sind **Leeres Arbeitsblatt**, das ein Arbeitsblatt mit 7 Spalten und 10 Zeilen erstellt, und **Aus Zwischenablage**, das ein in JeffWrite, JeffDeck oder JeffCrunch kopiertes Arbeitsblatt einfügt. JeffPub speichert ein Arbeitsblatt in seiner eigenen Datei. Eine .pub-Datei behält nur sein Bild. Das Einfügen und die anschließende Eingabe sind zwei Schritte in der Rückgängig-Liste: Ein Schritt nimmt die Eingabe zurück, ein weiterer entfernt das Arbeitsblatt.

Um das Aussehen eines Arbeitsblatts zu übernehmen, kopieren Sie einen Bereich in JeffCrunch und verwenden Sie **Aus Zwischenablage**. Schriftarten, Farben, Rahmen, Zahlenformate, Spaltenbreiten, Zeilenhöhen und verbundene Zellen werden übernommen. Formeln werden als ihre Werte eingefügt. Ein Arbeitsblatt behält beim Speichern der Datei, was Sie eingeben und welche Formate Sie darauf anwenden. Ein Dateityp, der kein Arbeitsblatt speichern kann, behält nur sein Bild; **Kompatibilität prüfen** weist darauf hin.

## Ein Arbeitsblatt auf der Seite bearbeiten

Ein Arbeitsblatt, das als Objekt aus JeffDeck oder JeffWrite auf die Seite eingefügt wurde, öffnet sich genau dort, wo es steht. Doppelklicken Sie darauf oder wählen Sie es aus und drücken Sie **Eingabe**. Seine Zellen erscheinen über der Seite, mit dem Namenfeld und der Bearbeitungsleiste darüber. Klicken Sie auf eine Zelle und schreiben Sie. Zum Beenden drücken Sie **Esc**, klicken Sie irgendwo außerhalb des Arbeitsblatts oder wählen Sie einen Befehl der Seite (Speichern, Drucken und die anderen Dateibefehle beenden es zuerst): Die Seite behält, was Sie getan haben, als einen Schritt, den Sie rückgängig machen können. Solange das Arbeitsblatt geöffnet ist, zeigt das Menüband die eigene Registerkarte **Start** des Arbeitsblatts mit den Gruppen **Schriftart**, **Ausrichtung**, **Zahl**, **Zellen** und **Bearbeiten** anstelle der üblichen Registerkarten; die üblichen kehren nach dem Beenden so zurück, wie sie waren. Ausschneiden, Kopieren und Einfügen des Fensters sind in dieser Zeit deaktiviert, weil sie auf der Seite wirken; drücken Sie zuerst **Esc**, um sie dort zu verwenden. Während Sie in einer Zelle schreiben, verwirft **Esc** diesen Eintrag und lässt das Arbeitsblatt geöffnet; jede andere Art zu beenden behält den Eintrag. Können die Änderungen nicht gespeichert werden (die Datei würde zu groß), meldet JeffPub dies und lässt Sie weiter bearbeiten oder ohne diese Änderungen beenden. Ein Arbeitsblatt, das gedreht, gespiegelt oder zugeschnitten ist, eines auf einer Masterseite und eines in einer Gruppe lassen sich so nicht bearbeiten; JeffPub sagt, welches davon zutrifft. JeffPub hat noch keinen Befehl „Objekt einfügen“ für Arbeitsblätter, und eine .pub-Datei behält nur das Bild des Arbeitsblatts.

## Alle Bilder anzeigen

Klicken Sie auf **Ansicht > Anzeigen > Grafik-Manager**, um jedes Bild im Bereich **Grafik-Manager** aufzulisten. Wählen Sie eines aus und klicken Sie dann auf **Gehe zu**, um dorthin zu springen, auf **Speichern unter…**, um eine Kopie zu sichern, oder auf **Ersetzen…**, um eine andere Datei auszuwählen. Für verknüpfte Bilder gibt es außerdem **Verknüpfung aktualisieren**, **Verknüpfung ändern…** und **Bild einbetten**. Siehe [Grafik-Manager](graphics-manager).

## Siehe auch

- [Grafik-Manager](graphics-manager)
- [Formen und Linien zeichnen](shapes)
- [Objekte verschieben, ausrichten, gruppieren und überlagern](arrange)
- [Die Registerkarte Bildformat](tab-picture-format)
