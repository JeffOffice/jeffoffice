# Bilder einfügen und anpassen
<!-- keywords: Bildeffekte, Schatten, Spiegelung, Leuchten, weiche Kanten, Abschrägung, 3D-Drehung, Bild und Größe zurücksetzen, Foto, Bild, Bild einfügen, zuschneiden, Clipart, PDF-Seite, JPG, PNG, SVG, neu einfärben, Alternativtext, Beschriftung, Platzhalter, Grafik-Manager, Onlinebilder, mit Datei verknüpfen, verknüpftes Bild, einfügen und verknüpfen, einbetten, fehlendes Bild, neu verknüpfen, Bilddatei, Foto einfügen, Bild zuschneiden, Bildausschnitt, Bildlaufrahmen -->

Ein Bild liegt in einem Rahmen. Sie können das Bild zuschneiden sowie den Rahmen verschieben und in der Größe ändern.

## Ein Bild aus einer Datei einfügen

1. Klicken Sie auf **Einfügen > Illustrationen > Bilder**.
2. Wählen Sie im Fenster **Bild einfügen** eine Datei aus. JeffPub öffnet PNG-, JPEG-, GIF-, BMP-, TIFF-, WebP-, SVG-, WMF-, EMF-, ICO- und PDF-Dateien.
3. Wählen Sie unter **Einfügen als**, das neben der Dateiliste steht und mit der Tabulatortaste erreichbar ist, **Einfügen**, **Mit Datei verknüpfen** oder **Einfügen und verknüpfen**. **Einfügen** ist bei jedem Öffnen des Fensters vorausgewählt. Siehe „Ein Bild mit seiner Datei verknüpfen“ weiter unten.
4. Klicken Sie auf **Öffnen**.

Das Bild wird in der Mitte der Seite eingefügt. Sie können eine Bilddatei auch auf die Seite ziehen; dabei wird immer **Einfügen** verwendet.

JeffPub liest Bilddateien mit bis zu 256 MB. Eine größere Datei wird abgelehnt, ebenso eine leere Datei oder eine Datei, die keine gewöhnliche Datei auf dem Datenträger ist, etwa ein Gerät oder eine Pipe. Die Meldung besagt, dass JeffPub die Datei nicht als Bild lesen kann.

Wenn Sie mehrere Bilder auf einmal auswählen, werden sie als Miniaturen auf dem Arbeitsbereich angeordnet, dem grauen Bereich neben der Seite. Ziehen Sie die gewünschten Bilder auf die Seite.

Hat eine PDF-Datei mehr als eine Seite, zeigt das Fenster **PDF-Seite einfügen** jede Seite an. Wählen Sie eine aus und klicken Sie auf **OK**.

Eine Zeichnung (SVG) oder eine PDF-Seite, deren Darstellung JeffPub mehr als einige Sekunden kosten würde, etwa weil sie sehr viele weiche Schatten oder transparente Ebenen enthält, wird nicht gezeichnet. An ihrer Stelle erscheint ein graues Feld mit dem Text „Dieses Bild ist zu komplex zum Zeichnen.“, auch beim Drucken und in exportierten Dateien. JeffPub meldet dies einmal in der Statusleiste. Das Bild selbst geht dabei nicht verloren: Es bleibt in der Publikation, und beim Speichern bleibt es genau so erhalten, wie es war. Zeichnungen, deren Darstellung eine Weile dauert, aber gelingt, werden nach dem ersten Zeichnen gespeichert, sodass sie danach schnell angezeigt werden. Die Entwurfsprüfung führt jedes dieser Bilder auf („Ein Bild ist zu komplex zum Zeichnen und wird als graues Feld gedruckt.“). Bevor Sie drucken oder exportieren, fragt JeffPub einmal nach und nennt die Anzahl, sodass Sie abbrechen oder fortfahren können. In einem Rahmen, der zu klein für den Text ist, wird nur das Bildsymbol angezeigt. Ein JPEG-Foto, dessen Öffnen weit länger dauern würde als bei einem echten Foto, etwa weil es in sehr vielen Durchgängen (Scans) gespeichert ist oder überwiegend eine sehr große Datei ist, wird genauso behandelt: Es bleibt unverändert erhalten, erscheint als dasselbe graue Feld und wird nicht geöffnet. Ein echtes Foto liegt weit unter dieser Grenze: Ein 100-Megapixel-Foto, in 10 Durchgängen gespeichert und in einer 40-MB-Datei, wird geöffnet, ebenso 24- und 50-Megapixel-Fotos dieser Art (die langsamste Datei, die durchgelassen wird, öffnet sich in etwa 3 Sekunden). Ein Foto auf einer PDF-Seite wird genauso gewertet: Eine Seite mit einem Foto mit so vielen Durchgängen wird nicht gezeichnet und erscheint als graues Feld. Ein vollfarbiges Foto mit mehr als etwa 100 Megapixeln, das in mehreren Durchgängen gespeichert ist, würde mehr als 1 GB Arbeitsspeicher zum Öffnen benötigen und wird daher ebenfalls nicht geöffnet. Am meisten Speicher benötigte eines der getesteten Fotos bei 14 Durchgängen; keines wurde abgelehnt.

## Ein Bild mit seiner Datei verknüpfen

**Einfügen** legt eine Kopie des Bildes in die Publikation. Diese Kopie wandert mit der Publikation mit, doch eine Publikation mit vielen großen Fotos wird dadurch ebenfalls groß. Eine Verknüpfung behält die Fotos stattdessen in ihren eigenen Dateien.

- **Einfügen** legt eine Kopie des Bildes in die Publikation. Das ist die übliche Wahl.
- **Mit Datei verknüpfen** speichert nur den Speicherort der Datei und eine kleine Vorschau mit höchstens 512 Pixeln auf der längsten Seite. Das Bild auf der Seite sowie im Ausdruck, in einer PDF-Datei oder einem E-Book stammt in voller Qualität aus der Datei. Wird die Datei verschoben oder gelöscht, zeigt die Seite stattdessen die kleine Vorschau.
- **Einfügen und verknüpfen** tut beides. Die Publikation behält das ganze Bild und die Verknüpfung. Wenn Sie die Publikation öffnen und sich die Datei geändert hat, liest JeffPub sie erneut ein und ersetzt die Kopie.

JeffPub merkt sich den vollständigen Speicherort der Datei sowie seine Lage im Verhältnis zur Publikation, etwa „der Ordner Fotos neben ihr“. Verschieben Sie die Publikation und ihre Bilder gemeinsam, findet JeffPub die Bilder über die zweite Angabe wieder. Behalten Sie die Ordnerstruktur bei.

JeffPub öffnet die Datei eines verknüpften Bildes nur dann selbstständig, wenn die Datei im Ordner der Publikation oder in einem Unterordner liegt. Ein Bild, das mit einer Datei an einem anderen Ort verknüpft ist, zeigt seine gespeicherte Vorschau unscharf und ist mit **Nicht aktualisiert** markiert. Erst wenn Sie es im Grafik-Manager auswählen und auf **Verknüpfung aktualisieren** klicken, wird die Datei geladen. So kann eine Publikation, die Ihnen jemand schickt, nicht auf Ihren Computer zugreifen. Damit Bilder von selbst geladen werden, legen Sie sie in den Ordner der Publikation.

Der **Grafik-Manager** zeigt, ob jedes Bild **Eingebettet**, **Verknüpft**, **Fehlt**, **Geändert** oder **Nicht aktualisiert** ist, und hat Schaltflächen, um eine Verknüpfung zu aktualisieren, auf eine andere Datei zu richten oder in eine Kopie umzuwandeln. Siehe [Grafik-Manager](graphics-manager).

Wenn Sie eine Publikation als `.pub`-Datei speichern, eine Pack-and-Go-Datei erstellen oder per E-Mail senden, legt JeffPub jedes verknüpfte Bild vollständig in die Datei, sodass sie nicht von zurückbleibenden Dateien abhängt. Fehlt eine verknüpfte Datei dann oder ist das Bild **Nicht aktualisiert**, wird stattdessen seine kleine Vorschau übernommen. Eine geöffnete .pub-Datei enthält nie Verknüpfungen: Ihre Bilder werden als Kopien eingelesen.

## Einen Bildplatzhalter hinzufügen

Ein Platzhalter ist ein leerer Rahmen, der eine Stelle für ein Bild freihält. Klicken Sie auf **Einfügen > Illustrationen > Bildplatzhalter**, doppelklicken Sie dann auf den Rahmen und wählen Sie eine Datei aus. Das Bild füllt den Rahmen aus, und die überstehenden Ränder werden ausgeblendet. Ein leerer Platzhalter wird nicht gedruckt.

## Kostenlose Bilder online finden

Klicken Sie auf **Einfügen > Illustrationen > Onlinebilder**. Der Bereich **Onlinebilder** durchsucht zwei kostenlose Bibliotheken mit frei lizenzierten Bildern: Openverse, das viele Sammlungen umfasst, und Wikimedia Commons, die Bildbibliothek von Wikipedia.

1. Wählen Sie eine Bibliothek, geben Sie ein, was Sie suchen, etwa „roter Stall“, und drücken Sie die Eingabetaste.
2. Klicken Sie auf ein Bild, um zu sehen, wer es gemacht hat und unter welcher Lizenz es steht. Eine Lizenz legt die Regeln für die Nutzung des Bildes fest. Die meisten verlangen, dass Sie den Urheber nennen.
3. Klicken Sie auf **Einfügen**. JeffPub setzt das Bild auf die Seite und verwendet seinen Titel als Alternativtext. Ist **Quellenangabe unter dem Bild hinzufügen** aktiviert, erscheint darunter eine Zeile wie „Roter Stall“ von Pat Lee, CC BY 2.0.

Ihre Suchbegriffe gehen an die gewählte Bibliothek. Prüfen Sie, ob die Lizenz jedes Bildes zu Ihrer Verwendung passt.

Eine Suche zeigt bis zu 24 Bilder. JeffPub verwendet nur sichere (https-)Webadressen einer Bibliothek und lässt jedes Bild aus, dessen Adresse keine solche ist. Bei Wikimedia Commons wird ein Bild, das breiter als 1.920 Pixel ist, in dieser Breite als Kopie übernommen, nicht als Originalupload. Ein Download über 50 MB oder einer, der zu lange dauert, wird abgebrochen; der Bereich meldet dann, dass das Bild nicht heruntergeladen oder geladen werden konnte.

## Ein Bild zuschneiden

Beim Zuschneiden werden die Ränder eines Bildes ausgeblendet.

1. Klicken Sie auf das Bild und dann auf **Bildformat > Zuschneiden > Zuschneiden**.
2. Ziehen Sie an einem Griff, um einen Teil des Bildes auszublenden. Ziehen Sie am Bild, um es im Rahmen zu verschieben.
3. Klicken Sie erneut auf **Zuschneiden** oder drücken Sie **Esc**.

Ebenfalls in der Gruppe **Zuschneiden**: **Seitenverhältnis** schneidet den Rahmen um seine Mitte auf eine Form wie ein Quadrat, 4 Breite zu 3 Höhe oder 16 zu 9 zu (das Bild bleibt an seiner Stelle auf der Seite). **Anpassen** zeigt das ganze Bild im Rahmen, **Ausfüllen** füllt den Rahmen aus, **Auf Form zuschneiden** schneidet auf eine Form wie ein Oval zu, und **Zuschnitt entfernen** zeigt wieder das ganze Bild.

## Das Aussehen eines Bildes ändern

Verwenden Sie auf der Registerkarte **Bildformat** die Gruppe **Anpassen**:

- **Hintergrund entfernen**: nimmt den Hintergrund eines Bildes weg, etwa die einfarbige Wand hinter einer Person oder den weißen Rand um ein Logo. Klicken Sie auf das Bild und dann auf **Hintergrund entfernen**. JeffPub ermittelt die Farben entlang der Bildränder und färbt, was wie Hintergrund aussieht, rosa ein. Wurde zu viel oder zu wenig entfernt, klicken Sie auf der Registerkarte **Hintergrund entfernen** auf **Bereiche zum Behalten markieren** oder **Bereiche zum Entfernen markieren** und ziehen Sie über das Bild; wo sich zwei Markierungen überschneiden, gilt die zuletzt gezeichnete. **Änderungen übernehmen** (oder Eingabetaste) beendet den Vorgang und behält das Ergebnis, **Alle Änderungen verwerfen** (oder Esc) stellt alles wieder her. Der gesamte Vorgang ist ein einziger Schritt für **Rückgängig**. Das Bild wird nie zerschnitten: Klicken Sie erneut auf **Hintergrund entfernen**, um weiter zu markieren, oder auf **Bild zurücksetzen**, um das ganze Bild wiederherzustellen. Ein sehr großes Bild zeigt beim Verarbeiten ein Feld mit **Abbrechen**. Zeichnungen aus Linien und Formen (SVG) sowie animierte Bilder können ihren Hintergrund nicht verlieren. Eine .jpub-Datei behält das Entfernen, sodass Sie es später erneut bearbeiten können. **Bild zurücksetzen** hebt das hier vorgenommene Entfernen auf; **Bild ändern** ist beim Markieren nicht verfügbar. Ein Wechsel auf eine andere Seite, das Löschen des Bildes oder Speichern beendet Hintergrund entfernen und behält, was Sie markiert haben. Eine .pub-Datei, eine PDF-Datei, eine Webseite oder ein E-Book enthält nur das fertige Bild, und **Kompatibilität prüfen** weist bei .pub darauf hin. Das fertige Bild wird in der Größe gespeichert, in der es angezeigt wird; daher kann es weich wirken, wenn ein anderes Programm es vergrößert. JeffPub erstellt es beim Speichern jeweils neu aus dem Original.
- **Korrekturen**: wählen Sie eine Kombination aus Helligkeit und Kontrast zwischen minus 40 und plus 40 Prozent, oder **Schärfen** bzw. **Weichzeichnen** (jeweils 25 % und 50 %). **Objekt formatieren…** am Ende des Menüs bietet Schieberegler.
- **Neu einfärben** bietet außerdem fünf Stufen der **Farbtemperatur**: Negative Werte sind kühler und blauer, positive wärmer und röter.
- **Künstlerische Effekte**: zeigt in jedem Effekt eine kleine Vorschau Ihres Bildes (**Weichzeichnen**, **Bleistift-Graustufen**, **Kantenleuchten** und **Mosaik**). Wählen Sie einen aus, um ihn zu verwenden, oder **Kein künstlerischer Effekt**, um ihn zu entfernen. Jede Wahl ist ein Rückgängig-Schritt, und **Bild zurücksetzen** hebt sie auf. Das Bild selbst wird nicht verändert. In einer .pub-Datei wird das fertige Bild gespeichert, und **Kompatibilität prüfen** weist darauf hin, dass der Effekt dort nicht mehr geändert werden kann. Ein Effekt entfernt das Originalbild nicht aus der Datei: **Weichzeichnen** und **Mosaik** verbergen nichts vor jemandem, der die Datei erhält, weil das Original weiterhin darin enthalten ist. Um das Original zu entfernen, wählen Sie **Datei**, dann **Info**, dann **Publikation prüfen** und klicken neben **Originalbilder unter Bildeffekten gespeichert** auf **Originale entfernen**. Das Bild behält dann nur sein fertiges Aussehen, und **Bild zurücksetzen** kann das Original nicht mehr wiederherstellen. Dieselbe Liste enthält **Abgeschnittene Bildteile**: Ein zugeschnittenes Bild enthält noch die Teile, die Sie außer Sicht geschnitten haben. **Abgeschnittene Teile entfernen** kürzt jedes Bild auf das, was sichtbar ist, sodass die Seite genau gleich aussieht. Ein Bild mit Effekt wird dabei zuerst zu seinem fertigen Bild, und ein Bild, das kleiner dargestellt wird, als es gespeichert ist, bleibt unverändert; die Liste weist darauf hin. Während ein Effekt noch berechnet wird, erscheint ein **Weichzeichnen**- oder **Mosaik**-Bild als einfarbige Fläche seiner Durchschnittsfarbe, nie als das verborgene Bild, und Diashow, Druck und Speichern warten, bis die Berechnung fertig ist.
- **Neu einfärben**: macht das Bild zu **Graustufen**, **Sepia**, **Ausgewaschen**, **Schwarzweiß** oder einer Akzentfarbe. **Transparente Farbe festlegen** macht die Farbe in der oberen linken Ecke des Bildes durchsichtig.
- **Transparenz…**: blendet das ganze Bild aus.
- **Bild zurücksetzen**: nimmt jede Änderung in dieser Liste zurück sowie den Rahmen, die Form und die Effekte des Bildes. Auch der Zuschnitt geht verloren, sodass der Rahmen das ganze Bild zeigt. Klicken Sie auf den Pfeil daneben für **Bild und Größe zurücksetzen**, das außerdem die Größe wiederherstellt, die das Bild in seiner Datei hat.
- **Bilder komprimieren…**: verkleinert die Datei, indem die Auflösung auf 300, 220 oder 96 ppi (Pixel pro Zoll) gesenkt wird. Standardmäßig betrifft das jedes Bild, und zugeschnittene Bereiche werden gelöscht.
- **In Formen konvertieren**: wandelt ein SVG-Bild (eine Zeichnung aus Linien und Formen) in bearbeitbare Formen um, die dort abgeschnitten werden, wo die Zeichnung sie beschneidet. Text und Bilder darin fallen weg.

## Bildformatvorlagen, Rahmen und Effekte

Verwenden Sie die Gruppe **Bildformatvorlagen** auf der Registerkarte **Bildformat**:

- Die **Galerie** zeigt rund zwei Dutzend fertige Looks: Rahmen, Schatten, Spiegelungen, weiche Kanten, abgerundete und ovale Formen, eine Drehung im Raum, ein Leuchten und Abschrägungen. Eine Abschrägung ist eine schräge Kante, durch die das Bild erhaben wirkt. Jede Kachel zeigt Ihre Farben. Klicken Sie auf eine, um dem Bild diesen Look zu geben. Eine Formatvorlage legt Form, Rahmen und Effekte gemeinsam fest und ersetzt die vorhandenen. Der Zuschnitt, die Größe und die Farben bleiben erhalten.
- **Bildrahmen** legt Farbe, **Stärke** (wie dick die Linie ist) und **Striche** (eine durchgehende, gepunktete oder gestrichelte Linie) fest. **Kein Umriss** entfernt den Rahmen.
- **Bildeffekte** öffnet **Schatten**, **Spiegelung**, **Leuchten**, **Weiche Kanten**, **Abschrägung** und **3D-Drehung**. Jeder hat fertige Auswahlmöglichkeiten. Wählen Sie eine aus, um sie hinzuzufügen. Die übrigen Effekte bleiben erhalten. Wählen Sie den ersten Eintrag, etwa **Kein Schatten**, um einen Effekt zu entfernen. **Weitere Effektoptionen…** öffnet **Objekt formatieren**.

Jeder Schritt lässt sich mit **Rückgängig** zurücknehmen.

## Beschriftung, Alternativtext und Tauschen

- **Bildformat > Bildformatvorlagen > Beschriftung** fügt unter dem Bild ein Textfeld hinzu.
- Alternativtext ist eine kurze Beschreibung für Menschen, die das Bild nicht sehen können, etwa für Nutzer von Vorlesesoftware. Klicken Sie mit der rechten Maustaste auf das Bild, wählen Sie **Objekt formatieren…**, öffnen Sie die Registerkarte **Alternativtext** und geben Sie unter **Alternativtext** Ihren Text ein.
- **Bildformat > Einfügen > Bild ändern** setzt eine andere Datei in denselben Rahmen. Der Rahmen behält seine Größe, seine Position und sein Aussehen: den Rahmen, die Form, die Effekte und die Farbänderungen. Hat das neue Bild dieselbe Form wie das alte, bleibt auch der Zuschnitt erhalten. Hat es eine andere Form, füllt es den Rahmen aus.
- Um zwei Bilder zu tauschen, ziehen Sie eines auf das andere. Sobald der Hinweis **Loslassen, um die Bilder zu tauschen** erscheint, lassen Sie los: Die Bilder wechseln die Rahmen, und der Rahmen, den Sie gezogen haben, kehrt an seine ursprüngliche Stelle zurück. Oder halten Sie die Umschalttaste gedrückt, klicken beide Bilder an und klicken auf **Tauschen**. Halten Sie die Strg-Taste gedrückt, während Sie ziehen, um ein Bild stattdessen zu kopieren. Eine Kopie, die Sie über einem anderen Bild loslassen, bleibt dort, wo Sie sie abgelegt haben, und es wird nichts getauscht.

## Ein Arbeitsblatt einfügen

Ein Arbeitsblatt ist ein kleines Raster aus Zellen mit Zahlen, Text und Formeln, das auf einer Seite liegt. Um eines hinzuzufügen, klicken Sie auf **Einfügen > Tabellen > Arbeitsblatt**, zeigen dann auf das Raster, um festzulegen, wie viele Spalten und Zeilen es zeigt, und klicken. Sie können auch die Pfeiltasten zum Auswählen verwenden und dann **Eingabe** drücken. Das Arbeitsblatt wird in der Mitte der Seite eingefügt und sofort geöffnet, sodass Sie sofort schreiben können. Das Raster bietet höchstens 10 Spalten mal 8 Zeilen; Sie können darüber hinaus schreiben, sobald das Arbeitsblatt eingefügt ist.

Die anderen Befehle im Menü **Arbeitsblatt** sind **Leeres Arbeitsblatt**, das eines mit 7 Spalten und 10 Zeilen erstellt, und **Aus Zwischenablage**, das ein aus JeffWrite, JeffDeck oder JeffCrunch kopiertes Arbeitsblatt einfügt. JeffPub speichert ein Arbeitsblatt in der eigenen Datei. Eine .pub-Datei behält nur sein Bild. Das Einfügen und das anschließende Schreiben sind zwei Schritte in der Rückgängig-Liste: Ein Rückgängig nimmt die Eingabe zurück, ein weiteres entfernt das Arbeitsblatt.

Um das Aussehen eines Arbeitsblatts zu erhalten, kopieren Sie einen Bereich in JeffCrunch und verwenden **Aus Zwischenablage**: Schriftarten, Farben, Rahmen, Zahlenformate, Spaltenbreiten, Zeilenhöhen und verbundene Zellen werden übernommen. Formeln werden als ihre Werte eingefügt. Ein Arbeitsblatt speichert beim Speichern der Datei, was Sie eingeben und welche Formate Sie darauf anwenden. Ein Dateityp, der kein Arbeitsblatt speichern kann, behält nur sein Bild, und **Kompatibilität prüfen** weist darauf hin.

## Ein Arbeitsblatt auf der Seite bearbeiten

Ein Arbeitsblatt, das als Objekt auf die Seite eingefügt wurde (aus JeffDeck oder JeffWrite), öffnet sich direkt an seiner Stelle. Doppelklicken Sie darauf oder markieren Sie es und drücken Sie **Eingabe**. Seine Zellen erscheinen über der Seite, mit dem Namenfeld und der Bearbeitungsleiste darüber. Klicken Sie auf eine Zelle und schreiben Sie. Zum Beenden drücken Sie **Esc**, klicken irgendwo außerhalb des Arbeitsblatts oder wählen einen Befehl der Seite (Speichern, Drucken und die anderen Dateibefehle beenden es zuerst): Die Seite behält, was Sie getan haben, als einen Schritt, den Sie rückgängig machen können. Während das Arbeitsblatt geöffnet ist, zeigt das Menüband die eigene Registerkarte **Start** des Arbeitsblatts mit den Gruppen **Schriftart**, **Ausrichtung**, **Zahl**, **Zellen** und **Bearbeiten** anstelle der üblichen Registerkarten; nach dem Beenden kehren die üblichen Registerkarten wie zuvor zurück. Ausschneiden, Kopieren und Einfügen des Fensters sind in dieser Zeit deaktiviert; drücken Sie zuerst **Esc**, um sie auf der Seite zu verwenden. Während Sie in einer Zelle schreiben, verwirft **Esc** diese Eingabe und lässt das Arbeitsblatt geöffnet; alle anderen Arten, es zu beenden, behalten die Eingabe. Können die Änderungen nicht gespeichert werden (die Datei würde zu groß), meldet JeffPub dies und lässt Sie weiter bearbeiten oder ohne die Änderungen beenden. Ein Arbeitsblatt, das gedreht, gespiegelt oder zugeschnitten ist, eines auf einer Masterseite und eines in einer Gruppe lassen sich auf diese Weise nicht bearbeiten; JeffPub nennt jeweils den Grund. JeffPub hat für Arbeitsblätter noch keinen Befehl „Objekt einfügen“, und eine .pub-Datei behält nur das Bild des Arbeitsblatts.

## Alle Bilder anzeigen

Klicken Sie auf **Ansicht > Anzeigen > Grafik-Manager**, um jedes Bild im Bereich **Grafik-Manager** aufzulisten. Wählen Sie ein Bild aus und klicken Sie dann auf **Gehe zu**, um dorthin zu springen, auf **Speichern unter…**, um eine Kopie zu sichern, oder auf **Ersetzen…**, um eine andere Datei auszuwählen. Für verknüpfte Bilder gibt es außerdem **Verknüpfung aktualisieren**, **Verknüpfung ändern…** und **Bild einbetten**. Siehe [Grafik-Manager](graphics-manager).

## Siehe auch

- [Grafik-Manager](graphics-manager)
- [Formen und Linien zeichnen](shapes)
- [Objekte verschieben, ausrichten, gruppieren und stapeln](arrange)
- [Die Registerkarte Bildformat](tab-picture-format)
