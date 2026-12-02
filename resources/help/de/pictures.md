# Bilder einfügen und anpassen
<!-- keywords: Bildeffekte, Schatten, Spiegelung, Leuchten, weiche Kanten, Abschrägung, 3D-Drehung, Bild und Größe zurücksetzen, Foto, Abbildung, Bild einfügen, zuschneiden, Clipart, PDF-Seite, jpg, png, svg, neu einfärben, Alternativtext, Beschriftung, Platzhalter, Grafik-Manager, Onlinebilder, mit Datei verknüpfen, verknüpftes Bild, einfügen und verknüpfen, einbetten, fehlendes Bild, neu verknüpfen -->

Ein Bild sitzt in einem Rahmen. Sie können das Bild zuschneiden und den Rahmen verschieben oder in der Größe ändern.

## Ein Bild aus einer Datei einfügen

1. Klicken Sie auf **Einfügen > Illustrationen > Bilder**.
2. Wählen Sie im Fenster **Bild einfügen** eine Datei aus. JeffPub öffnet PNG-, JPEG-, GIF-, BMP-, TIFF-, WebP-, SVG-, WMF-, EMF-, ICO- und PDF-Dateien.
3. Wählen Sie im Feld **Einfügen als**, das neben der Dateiliste steht und mit der Tabulatortaste erreicht werden kann, **Einfügen**, **Mit Datei verknüpfen** oder **Einfügen und verknüpfen**. Bei jedem Öffnen des Fensters ist **Einfügen** vorausgewählt. Siehe „Ein Bild mit seiner Datei verknüpfen“ weiter unten.
4. Klicken Sie auf **Öffnen**.

Das Bild erscheint in der Mitte der Seite. Sie können eine Bilddatei auch auf die Seite ziehen; dabei wird immer **Einfügen** verwendet.

JeffPub kann Bilddateien mit bis zu 256 MB lesen. Eine größere Datei wird abgelehnt, ebenso eine leere Datei oder alles, was keine gewöhnliche Datei auf dem Datenträger ist, etwa ein Gerät oder eine Pipe. Die Meldung besagt, dass JeffPub die Datei nicht als Bild lesen kann.

Wenn Sie mehrere Bilder auf einmal auswählen, werden sie als Miniaturansichten auf dem Arbeitsbereich angeordnet, dem grauen Bereich neben der Seite. Ziehen Sie die gewünschten Bilder auf die Seite.

Wenn eine PDF-Datei mehr als eine Seite hat, zeigt das Fenster **PDF-Seite einfügen** jede Seite an. Wählen Sie eine Seite aus, und klicken Sie auf **OK**.

Eine Zeichnung (SVG) oder eine PDF-Seite, deren Zeichnung JeffPub mehr als einige Sekunden kosten würde, etwa weil sie sehr viele weiche Schatten oder transparente Ebenen enthält, wird nicht gezeichnet. An ihrer Stelle erscheint ein graues Kästchen mit dem Text „Dieses Bild ist zu komplex zum Zeichnen.“; es wird auch beim Drucken und in exportierten Dateien so ausgegeben. JeffPub meldet das einmal in der Statusleiste. Das Bild selbst geht nicht verloren: Es bleibt in der Publikation, und beim Speichern bleibt es genau so erhalten, wie es war. Zeichnungen, die länger brauchen, aber gezeichnet werden, bleiben nach dem Zeichnen erhalten, sodass sie beim nächsten Anzeigen schnell erscheinen. Die Entwurfsprüfung listet jede davon auf („Ein Bild ist zu komplex zum Zeichnen und wird als graues Kästchen gedruckt.“). Vor dem Drucken oder Exportieren fragt JeffPub einmal und nennt die Anzahl, sodass Sie abbrechen oder fortfahren können. In einem Rahmen, der für den Text zu klein ist, wird nur das Bildsymbol angezeigt. Ein JPEG-Foto, dessen Öffnen weit länger dauern würde als das eines echten Fotos, weil es in so vielen Durchgängen (Scans) gespeichert ist oder überwiegend aus einer sehr großen Datei besteht, wird genauso behandelt: Es bleibt unverändert, erscheint als dasselbe graue Kästchen und wird nicht geöffnet. Ein echtes Foto liegt weit unter dieser Grenze: Ein 100-Megapixel-Foto, das in 10 Durchgängen in einer 40-MB-Datei gespeichert ist, wird geöffnet, ebenso 24- und 50-Megapixel-Fotos dieser Art (die langsamste Datei, die durchgelassen wird, öffnet sich in etwa 3 Sekunden). Ein Foto auf einer PDF-Seite wird nach demselben Maßstab beurteilt: Eine Seite mit einem Foto mit so vielen Durchgängen wird nicht gezeichnet und erscheint als graues Kästchen. Ein farbiges Foto mit mehr als etwa 100 Megapixeln, das in mehreren Durchgängen gespeichert ist, bbräuchte mehr als 1 GB Speicher zum Öffnen und wird deshalb ebenfalls nicht geöffnet. Die meisten der getesteten Fotos benötigten höchstens 14 Durchgänge, und keines davon wurde abgelehnt.

## Ein Bild mit seiner Datei verknüpfen

**Einfügen** legt eine Kopie des Bildes in die Publikation. Diese Kopie wandert mit der Publikation mit, doch eine Publikation mit vielen großen Fotos wird dadurch ebenfalls groß. Eine Verknüpfung hält die Fotos stattdessen in ihren eigenen Dateien.

- **Einfügen** kopiert das Bild in die Publikation. Das ist die übliche Wahl.
- **Mit Datei verknüpfen** speichert nur den Speicherort der Datei und eine kleine Vorschau mit höchstens 512 Pixeln an der längsten Seite. Das Bild auf der Seite sowie im Druck, in einer PDF-Datei oder einem E-Book stammt in voller Qualität aus der Datei. Wird die Datei verschoben oder gelöscht, zeigt die Seite stattdessen die kleine Vorschau.
- **Einfügen und verknüpfen** tut beides. Die Publikation enthält das gesamte Bild und die Verknüpfung. Öffnen Sie die Publikation und hat sich die Datei geändert, liest JeffPub sie erneut ein und ersetzt die Kopie.

JeffPub merkt sich den vollständigen Speicherort der Datei sowie ihre Lage relativ zur Publikation, etwa „der Ordner Fotos neben ihr“. Verschieben Sie die Publikation zusammen mit ihren Bildern, werden die Bilder anhand der zweiten Angabe wiedergefunden. Lassen Sie die Ordner so, wie sie sind.

JeffPub öffnet die Datei eines verknüpften Bildes nur dann automatisch, wenn sich die Datei im Ordner der Publikation oder in einem Ordner darin befindet. Ein Bild, das mit einer Datei an einem anderen Ort verknüpft ist, zeigt seine gespeicherte Vorschau unscharf an und ist mit **Nicht aktualisiert** markiert. Erst wenn Sie es auswählen und im Grafik-Manager auf **Verknüpfung aktualisieren** klicken, wird es geladen. So greift eine Publikation, die man Ihnen schickt, nicht auf Ihren Computer zu. Damit Bilder von selbst geladen werden, legen Sie sie in den Ordner der Publikation.

Der **Grafik-Manager** zeigt für jedes Bild, ob es **Eingebettet**, **Verknüpft**, **Fehlend**, **Geändert** oder **Nicht aktualisiert** ist, und hat Schaltflächen, um eine Verknüpfung zu aktualisieren, auf eine andere Datei zu zeigen oder in eine Kopie umzuwandeln. Siehe [Grafik-Manager](graphics-manager).

Wenn Sie eine Publikation als `.pub`-Datei speichern, eine Pack-and-Go-Datei erstellen oder per E-Mail senden, legt JeffPub jedes verknüpfte Bild vollständig in die Datei, damit sie nicht von Dateien abhängt, die zurückbleiben. Fehlt dann eine verknüpfte Datei oder ist das Bild **Nicht aktualisiert**, wird stattdessen die kleine Vorschau eingefügt. Eine `.pub`-Datei, die Sie öffnen, enthält nie Verknüpfungen: Ihre Bilder werden als Kopien übernommen.

## Einen Bildplatzhalter hinzufügen

Ein Platzhalter ist ein leerer Rahmen, der einen Platz für ein Bild freihält. Klicken Sie auf **Einfügen > Illustrationen > Bildplatzhalter**, doppelklicken Sie dann auf den Rahmen und wählen Sie eine Datei. Das Bild füllt den Rahmen aus, und überstehende Ränder werden verborgen. Ein leerer Platzhalter wird nicht gedruckt.

## Kostenlose Bilder im Internet finden

Klicken Sie auf **Einfügen > Illustrationen > Onlinebilder**. Der Bereich **Onlinebilder** durchsucht zwei kostenlose Bibliotheken mit frei lizenzierten Bildern: Openverse, das viele Sammlungen umfasst, und Wikimedia Commons, die Bildbibliothek von Wikipedia.

1. Wählen Sie eine Bibliothek, geben Sie ein, wonach Sie suchen, etwa „roter Stall“, und drücken Sie die Eingabetaste.
2. Klicken Sie auf ein Bild, um zu sehen, wer es gemacht hat und unter welcher Lizenz es steht. Eine Lizenz ist die Gesamtheit der Regeln für die Nutzung des Bildes. Die meisten verlangen, dass Sie den Urheber nennen.
3. Klicken Sie auf **Einfügen**. JeffPub setzt das Bild auf die Seite und verwendet seinen Titel als Alternativtext. Ist **Quellenangabe unter dem Bild hinzufügen** aktiviert, erscheint darunter eine Zeile wie „Roter Stall“ von Pat Lee, CC BY 2.0.

Ihre Suchbegriffe gehen an die von Ihnen gewählte Bibliothek. Prüfen Sie, ob die Lizenz jedes Bildes zu Ihrer Verwendung passt.

Eine Suche zeigt bis zu 24 Bilder an. JeffPub verwendet nur sichere Webadressen (https) aus einer Bibliothek und lässt ein Bild weg, dessen Adresse keine solche ist. Von Wikimedia Commons kommt ein Bild, das breiter als 1.920 Pixel ist, als Kopie in dieser Breite und nicht als Originalupload. Ein Download über 50 MB oder einer, der zu lange dauert, wird abgebrochen. Der Bereich meldet dann, dass das Bild nicht heruntergeladen oder geladen werden konnte.

## Ein Bild zuschneiden

Beim Zuschneiden werden die Ränder eines Bildes ausgeblendet.

1. Klicken Sie auf das Bild, und klicken Sie dann auf **Bildformat > Zuschneiden > Zuschneiden**.
2. Ziehen Sie an einem Anfasser, um einen Teil des Bildes auszublenden. Ziehen Sie am Bild, um es im Rahmen zu verschieben.
3. Klicken Sie erneut auf **Zuschneiden**, oder drücken Sie **Esc**.

Ebenfalls in der Gruppe **Zuschneiden**: **Seitenverhältnis** schneidet den Rahmen um seine Mitte auf eine Form zu, etwa ein Quadrat, 4 breit und 3 hoch oder 16 zu 9 (das Bild bleibt dabei auf der Seite, wo es ist). **Einpassen** zeigt das ganze Bild im Rahmen, **Ausfüllen** füllt den Rahmen aus, **In Form zuschneiden** schneidet auf eine Form wie einen Kreis zu, und **Zuschneiden aufheben** zeigt das ganze Bild wieder an.

## Das Aussehen eines Bildes ändern

Auf der Registerkarte **Bildformat** verwenden Sie die Gruppe **Anpassen**:

- **Hintergrund entfernen**: Entfernt den Hintergrund eines Bildes, etwa die einfarbige Wand hinter einer Person oder das Weiß um ein Logo. Klicken Sie auf das Bild und dann auf **Hintergrund entfernen**. JeffPub findet die Farben entlang der Ränder des Bildes und färbt alles, was nach Hintergrund aussieht, rosa ein. Hat es zu viel oder zu wenig entfernt, klicken Sie auf der Registerkarte **Hintergrund entfernen** auf **Bereiche zum Behalten markieren** oder **Bereiche zum Entfernen markieren** und ziehen Sie über das Bild. Wo sich zwei Markierungen überschneiden, gilt die zuletzt gezeichnete. **Änderungen behalten** (oder Eingabetaste) beendet den Vorgang und behält das Ergebnis, **Alle Änderungen verwerfen** (oder Esc) setzt alles zurück. Die ganze Sitzung ist ein einziger Schritt für **Rückgängig**. Das Bild wird nie abgeschnitten: Klicken Sie erneut auf **Hintergrund entfernen**, um weiter zu markieren, oder auf **Bild zurücksetzen**, um das ganze Bild wiederherzustellen. Ein sehr großes Bild zeigt beim Arbeiten ein Feld mit **Abbrechen**. Zeichnungen aus Linien und Formen (SVG) sowie animierte Bilder können keinen Hintergrund verlieren. Eine .jpub-Datei behält das Entfernen, sodass Sie es später wieder bearbeiten können. **Bild zurücksetzen** hebt das hier vorgenommene Entfernen auf; **Bild ändern** ist beim Markieren nicht verfügbar. Ein Seitenwechsel, das Löschen des Bildes oder Speichern beendet **Hintergrund entfernen** und behält das Markierte. Eine .pub-Datei sowie eine PDF-Datei, Webseite oder ein E-Book enthalten nur das fertige Bild, und **Kompatibilität prüfen** weist bei .pub darauf hin. Das fertige Bild wird in der Größe gespeichert, in der es angezeigt wird. Es kann daher weich wirken, wenn ein anderes Programm es vergrößert. JeffPub baut es beim Speichern jedes Mal neu aus dem Original auf.
- **Korrekturen**: Wählen Sie eine Kombination aus Helligkeit und Kontrast zwischen minus 40 und plus 40 Prozent oder **Schärfen** bzw. **Weichzeichnen** (jeweils 25 % und 50 %). **Objekt formatieren…** am Ende des Menüs bietet Schieberegler.
- **Neu einfärben** bietet außerdem fünf Stufen für die **Farbtemperatur**: Negative Werte sind kühler und blauer, positive wärmer und rötlicher.
- **Künstlerische Effekte**: Zeigt in jedem Effekt eine kleine Vorschau Ihres Bildes (**Weichzeichnen**, **Bleistift-Graustufen**, **Kantenleuchten** und **Mosaik**). Wählen Sie einen aus, um ihn anzuwenden, oder **Kein künstlerischer Effekt**, um ihn zu entfernen. Jede Auswahl ist ein Schritt für **Rückgängig**, und **Bild zurücksetzen** entfernt sie. Das Bild selbst wird nie verändert. In einer .pub-Datei wird das fertige Bild gespeichert, und **Kompatibilität prüfen** weist darauf hin, dass der Effekt dort nicht mehr geändert werden kann. Ein Effekt entfernt das Originalbild nicht aus der Datei: **Weichzeichnen** und **Mosaik** verbergen nichts vor einer Person, die die Datei erhält, denn das Original ist weiterhin darin enthalten. Um das Original zu entfernen, wählen Sie **Datei**, dann **Info**, dann **Publikation prüfen** und klicken neben **Originalbilder unter Bildeffekten gespeichert** auf **Originale entfernen**. Das Bild behält dann nur sein fertiges Aussehen, und **Bild zurücksetzen** kann das Original nicht mehr wiederherstellen. Dieselbe Liste enthält **Abgeschnittene Bildteile**: Ein zugeschnittenes Bild enthält weiterhin die Teile, die Sie außer Sicht geschnitten haben. **Abgeschnittene Teile entfernen** schneidet jedes Bild auf das zurück, was sichtbar ist, sodass die Seite genau so aussieht wie zuvor. (Ein Bild mit Effekt wird zuerst in sein fertiges Bild umgewandelt. Ein Bild, das kleiner dargestellt wird, als es gespeichert ist, bleibt unverändert, und die Liste weist darauf hin.) Während ein Effekt noch berechnet wird, erscheint ein **Weichzeichnen**- oder **Mosaik**-Bild als einfarbige Fläche seiner durchschnittlichen Farbe, niemals als das Bild, das es verbirgt. Diashow, Druck und Speichern warten, bis die Berechnung abgeschlossen ist.
- **Neu einfärben**: Machen Sie das Bild zu Graustufen, Sepia, Ausgewaschen, Schwarzweiß oder einem Akzentfarbton. **Transparente Farbe festlegen** macht die Farbe in der oberen linken Ecke des Bildes durchsichtig.
- **Transparenz…**: Blendet das ganze Bild aus.
- **Bild zurücksetzen**: Hebt jede Änderung dieser Liste auf, außerdem Rahmen, Form und Effekte des Bildes. Auch der Zuschnitt wird aufgehoben, sodass der Rahmen das ganze Bild zeigt. Klicken Sie auf den Pfeil daneben für **Bild und Größe zurücksetzen**. Das setzt das Bild zusätzlich auf die Größe zurück, die es in seiner Datei hat.
- **Bilder komprimieren…**: verkleinert die Datei, indem die Auflösung auf 300, 220 oder 96 ppi (Pixel pro Zoll) gesenkt wird. Standardmäßig ändert dies jedes Bild und löscht zugeschnittene Bereiche.
- **In Formen umwandeln**: Wandelt ein SVG-Bild (eine Zeichnung aus Linien und Formen) in bearbeitbare Formen um, die dort abgeschnitten werden, wo die Zeichnung sie beschneidet. Text und Bilder darin bleiben weg.

## Bildformatvorlagen, Rahmen und Effekte

Verwenden Sie die Gruppe **Bildformatvorlagen** auf der Registerkarte **Bildformat**:

- Die **Galerie** zeigt etwa zwei Dutzend fertige Looks: Rahmen, Schatten, Spiegelungen, weiche Kanten, abgerundete und ovale Formen, eine Drehung im Raum, ein Leuchten und Abschrägungen. Eine Abschrägung ist eine schräge Kante, die das Bild erhaben wirken lässt. Jede Kachel zeigt Ihre Farben. Klicken Sie auf eine, um dem Bild diesen Look zu geben. Eine Formatvorlage legt Form, Rahmen und Effekte gemeinsam fest und ersetzt die, die das Bild hatte. Der Zuschnitt, die Größe und die Farben bleiben erhalten.
- **Bildrahmen** legt Farbe, **Stärke** (wie dick die Linie ist) und **Striche** (eine durchgezogene, gepunktete oder gestrichelte Linie) fest. **Keine Kontur** entfernt den Rahmen.
- **Bildeffekte** öffnet **Schatten**, **Spiegelung**, **Leuchten**, **Weiche Kanten**, **Abschrägung** und **3D-Drehung**. Jeder hat fertige Auswahlmöglichkeiten. Wählen Sie eine, um sie hinzuzufügen. Die anderen Effekte bleiben erhalten. Wählen Sie den ersten Eintrag, etwa **Kein Schatten**, um einen zu entfernen. **Weitere Effektoptionen…** öffnet **Objekt formatieren**.

Jede dieser Änderungen ist ein Schritt für **Rückgängig**.

## Beschriftung, Alternativtext und Tauschen

- **Bildformat > Bildformatvorlagen > Beschriftung** fügt ein Textfeld unter dem Bild hinzu.
- Alternativtext ist eine kurze Beschreibung für Menschen, die das Bild nicht sehen können, etwa für Nutzer von Vorlesesoftware. Klicken Sie mit der rechten Maustaste auf das Bild, wählen Sie **Objekt formatieren…**, öffnen Sie die Registerkarte **Alternativtext** und geben Sie unter **Alternativtext** eine Beschreibung ein.
- **Bildformat > Einfügen > Bild ändern** setzt eine andere Datei in denselben Rahmen. Der Rahmen behält seine Größe, seine Position und sein Aussehen: den Rahmen, die Form, die Effekte und die Farbänderungen. Ist das neue Bild gleich geformt wie das alte, bleibt auch der Zuschnitt erhalten. Hat es eine andere Form, füllt es den Rahmen aus.
- Um zwei Bilder zu tauschen, ziehen Sie das eine auf das andere. Wenn der Hinweis **Loslassen, um die Bilder zu tauschen** erscheint, lassen Sie los: Die Bilder wechseln die Rahmen, und der Rahmen, den Sie gezogen haben, kehrt an seinen alten Platz zurück. Oder Sie halten die Umschalttaste gedrückt, klicken beide Bilder an und klicken auf **Tauschen**. Beim Ziehen mit gedrückter Strg-Taste kopieren Sie ein Bild stattdessen. Eine Kopie, die Sie über einem anderen Bild loslassen, bleibt dort, wo Sie sie abgelegt haben, und es wird nichts getauscht.

## Alle Bilder anzeigen

Klicken Sie auf **Ansicht > Anzeigen > Grafik-Manager**, um jedes Bild im Bereich **Grafik-Manager** aufzulisten. Wählen Sie eines aus und klicken Sie dann auf **Gehe zu**, um dorthin zu springen, auf **Speichern unter…**, um eine Kopie zu sichern, oder auf **Ersetzen…**, um eine andere Datei auszuwählen. Bei verknüpften Bildern gibt es außerdem **Verknüpfung aktualisieren**, **Verknüpfung ändern…** und **Bild einbetten**. Siehe [Grafik-Manager](graphics-manager).

## Siehe auch

- [Grafik-Manager](graphics-manager)
- [Formen und Linien zeichnen](shapes)
- [Objekte verschieben, ausrichten, gruppieren und schichten](arrange)
- [Die Registerkarte Bildformat](tab-picture-format)
