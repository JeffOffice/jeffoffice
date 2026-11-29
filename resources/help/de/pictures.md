# Bilder einfügen und anpassen
<!-- keywords: Bildeffekte, Schatten, Spiegelung, Leuchten, weiche Kanten, Abschrägung, 3D-Drehung, Bild und Größe zurücksetzen, Foto, Grafik, Bild einfügen, zuschneiden, Clipart, PDF-Seite, jpg, png, svg, neu einfärben, Alternativtext, Beschriftung, Platzhalter, Grafik-Manager, Onlinebilder, mit Datei verknüpfen, verknüpftes Bild, einfügen und verknüpfen, eingebettet, fehlendes Bild, neu verknüpfen, Bilder, Foto einfügen, Bild aus Datei, Hintergrund entfernen, komprimieren, Bildgröße -->

Ein Bild sitzt in einem Rahmen. Sie können das Bild zuschneiden sowie den Rahmen verschieben und in der Größe ändern.

## Ein Bild aus einer Datei einfügen

1. Klicken Sie auf **Einfügen > Illustrationen > Bilder**.
2. Wählen Sie im Fenster **Bild einfügen** eine Datei aus. JeffPub öffnet PNG-, JPEG-, GIF-, BMP-, TIFF-, WebP-, SVG-, WMF-, EMF-, ICO- und PDF-Dateien.
3. Wählen Sie im Feld **Einfügen als**, das neben der Dateiliste steht und mit der Tabulatortaste erreicht wird, **Einfügen**, **Mit Datei verknüpfen** oder **Einfügen und verknüpfen**. **Einfügen** ist jedes Mal vorausgewählt, wenn das Fenster geöffnet wird. Siehe „Ein Bild mit seiner Datei verknüpfen“ weiter unten.
4. Klicken Sie auf **Öffnen**.

Das Bild erscheint in der Mitte der Seite. Sie können auch eine Bilddatei auf die Seite ziehen; dabei wird immer **Einfügen** verwendet.

JeffPub liest Bilddateien mit bis zu 256 MB. Eine größere Datei wird abgelehnt, ebenso eine leere Datei oder etwas, das keine gewöhnliche Datei auf dem Datenträger ist, etwa ein Gerät oder eine Pipe. Die Meldung besagt, dass JeffPub die Datei nicht als Bild lesen kann.

Wenn Sie mehrere Bilder auf einmal auswählen, werden sie als Miniaturansichten auf dem Arbeitsbereich angeordnet, dem grauen Bereich neben der Seite. Ziehen Sie die gewünschten Bilder auf die Seite.

Hat eine PDF-Datei mehr als eine Seite, zeigt das Fenster **PDF-Seite einfügen** jede Seite an. Wählen Sie eine aus und klicken Sie auf **OK**.

Eine Zeichnung (SVG) oder PDF-Seite, deren Darstellung JeffPub mehr als einige Sekunden kosten würde, etwa weil sie sehr viele weiche Schatten oder transparente Ebenen enthält, wird nicht gezeichnet. An ihrer Stelle erscheint ein graues Feld mit dem Text „Dieses Bild ist zu komplex zum Zeichnen.“. Das gilt auch für den Druck und für exportierte Dateien. JeffPub weist einmal in der Statusleiste darauf hin. Das Bild selbst geht nicht verloren: Es bleibt in der Publikation, und beim Speichern bleibt es genau so erhalten, wie es war. Zeichnungen, deren Darstellung länger dauert, aber gelingt, werden nach dem Zeichnen gespeichert, sodass sie beim nächsten Anzeigen schnell erscheinen. Die Entwurfsprüfung führt jedes dieser Bilder auf („Ein Bild ist zu komplex zum Zeichnen und wird als graues Feld gedruckt.“). Vor dem Drucken oder Exportieren fragt JeffPub einmal nach und nennt die Anzahl, sodass Sie abbrechen oder fortfahren können. In einem Rahmen, der für den Text zu klein ist, wird nur das Bildsymbol angezeigt.

## Ein Bild mit seiner Datei verknüpfen

**Einfügen** legt eine Kopie des Bildes in die Publikation. Diese Kopie wandert mit der Publikation mit, doch eine Publikation mit vielen großen Fotos wird dadurch ebenfalls groß. Eine Verknüpfung behält die Fotos stattdessen in ihren eigenen Dateien.

- **Einfügen** kopiert das Bild in die Publikation. Das ist die übliche Wahl.
- **Mit Datei verknüpfen** speichert nur den Speicherort der Datei und eine kleine Vorschau mit höchstens 512 Pixeln auf der längsten Seite. Das Bild auf der Seite sowie im Druck, in einer PDF-Datei oder einem E-Book stammt aus der Datei in voller Qualität. Wird die Datei verschoben oder gelöscht, zeigt die Seite stattdessen die kleine Vorschau.
- **Einfügen und verknüpfen** tut beides. Die Publikation enthält das vollständige Bild und die Verknüpfung. Wenn Sie die Publikation öffnen und die Datei sich geändert hat, liest JeffPub sie erneut ein und ersetzt die Kopie.

JeffPub merkt sich den vollständigen Speicherort der Datei sowie die Lage relativ zur Publikation, etwa „der Ordner Fotos neben ihr“. Verschieben Sie die Publikation zusammen mit den Bildern, wird die zweite Angabe verwendet, sodass die Bilder wiedergefunden werden. Belassen Sie die Ordner so, wie sie waren.

JeffPub öffnet die Datei eines verknüpften Bildes nur dann selbstständig, wenn sie im Ordner der Publikation oder in einem Unterordner liegt. Ein Bild, das mit einer Datei an einem anderen Ort verknüpft ist, zeigt seine gespeicherte, unscharfe Vorschau und ist mit **Nicht aktualisiert** markiert, bis Sie es auswählen und im Grafik-Manager auf **Verknüpfung aktualisieren** klicken. So kann eine Publikation, die Ihnen jemand schickt, nicht auf Ihren Computer zugreifen. Damit Bilder automatisch geladen werden, legen Sie sie in den Ordner der Publikation.

Der **Grafik-Manager** zeigt für jedes Bild an, ob es **Eingebettet**, **Verknüpft**, **Fehlt**, **Geändert** oder **Nicht aktualisiert** ist. Er bietet Schaltflächen, um eine Verknüpfung zu aktualisieren, auf eine andere Datei zu zeigen oder in eine Kopie umzuwandeln. Siehe [Grafik-Manager](graphics-manager).

Wenn Sie eine Publikation als `.pub`-Datei speichern, eine Pack-and-Go-Datei erstellen oder per E-Mail senden, legt JeffPub jedes verknüpfte Bild vollständig in die Datei, sodass sie nicht von Dateien abhängt, die zurückbleiben. Fehlt dann eine verknüpfte Datei oder ist das Bild **Nicht aktualisiert**, wird stattdessen seine kleine Vorschau übernommen. Eine geöffnete `.pub`-Datei enthält nie Verknüpfungen: Ihre Bilder werden als Kopien eingelesen.

## Einen Bildplatzhalter hinzufügen

Ein Platzhalter ist ein leerer Rahmen, der für ein Bild einen Platz freihält. Klicken Sie auf **Einfügen > Illustrationen > Bildplatzhalter**, doppelklicken Sie dann auf den Rahmen und wählen Sie eine Datei aus. Das Bild füllt den Rahmen aus, und die überstehenden Ränder werden ausgeblendet. Ein leerer Platzhalter wird nicht gedruckt.

## Kostenlose Bilder im Internet finden

Klicken Sie auf **Einfügen > Illustrationen > Onlinebilder**. Der Bereich **Onlinebilder** durchsucht zwei kostenlose Bibliotheken mit frei lizenzierten Bildern: Openverse, das viele Sammlungen umfasst, und Wikimedia Commons, die Bildbibliothek von Wikipedia.

1. Wählen Sie eine Bibliothek, geben Sie ein, wonach Sie suchen, etwa „roter Stall“, und drücken Sie die Eingabetaste.
2. Klicken Sie auf ein Bild, um zu sehen, wer es erstellt hat und unter welcher Lizenz es steht. Eine Lizenz ist die Gesamtheit der Regeln für die Nutzung des Bildes. Die meisten verlangen, dass Sie den Urheber nennen.
3. Klicken Sie auf **Einfügen**. JeffPub setzt das Bild auf die Seite und verwendet seinen Titel als Alternativtext. Ist **Quellenangabe unter dem Bild hinzufügen** aktiviert, erscheint darunter eine Zeile wie „Roter Stall“ von Pat Lee, CC BY 2.0.

Ihre Suchbegriffe werden an die gewählte Bibliothek gesendet. Prüfen Sie, dass die Lizenz jedes Bildes zu Ihrer Verwendung passt.

Eine Suche zeigt bis zu 24 Bilder an. JeffPub verwendet nur sichere (https-)Webadressen einer Bibliothek und lässt jedes Bild weg, dessen Adresse keine solche ist. Von Wikimedia Commons kommt ein Bild, das breiter als 1.920 Pixel ist, als Kopie dieser Breite und nicht als Originaldatei. Ein Download über 50 MB oder einer, der zu lange dauert, wird abgebrochen; der Bereich meldet dann, dass das Bild nicht heruntergeladen oder geladen werden konnte.

## Ein Bild zuschneiden

Beim Zuschneiden werden die Ränder eines Bildes ausgeblendet.

1. Klicken Sie auf das Bild und dann auf **Bildformat > Zuschneiden > Zuschneiden**.
2. Ziehen Sie an einem Griff, um einen Teil des Bildes auszublenden. Ziehen Sie am Bild, um es im Rahmen zu verschieben.
3. Klicken Sie erneut auf **Zuschneiden** oder drücken Sie **Esc**.

Weitere Befehle in der Gruppe **Zuschneiden**: **Seitenverhältnis** schneidet den Rahmen um seine Mitte auf eine Form wie Quadrat, 4 breit mal 3 hoch oder 16 mal 9 zu (das Bild bleibt an seiner Stelle auf der Seite). **Einpassen** zeigt das ganze Bild im Rahmen, **Ausfüllen** füllt den Rahmen aus, **Auf Form zuschneiden** schneidet auf eine Form wie eine Ellipse zu, und **Zuschnitt entfernen** zeigt das ganze Bild wieder an.

## Das Aussehen eines Bildes ändern

Verwenden Sie auf der Registerkarte **Bildformat** die Gruppe **Anpassen**:

- **Hintergrund entfernen**: entfernt den Hintergrund eines Bildes, etwa die einfarbige Wand hinter einer Person oder das Weiß um ein Logo. Klicken Sie auf das Bild und dann auf **Hintergrund entfernen**. JeffPub ermittelt die Farben entlang der Ränder des Bildes und färbt alles, was nach Hintergrund aussieht, rosa ein. Wurde zu viel oder zu wenig entfernt, klicken Sie auf der Registerkarte **Hintergrund entfernen** auf **Bereiche zum Behalten markieren** oder **Bereiche zum Entfernen markieren** und ziehen Sie über das Bild. Überschneiden sich zwei Markierungen, gilt die zuletzt gezeichnete. **Änderungen übernehmen** (oder Eingabetaste) beendet den Vorgang und behält das Ergebnis; **Alle Änderungen verwerfen** (oder Esc) stellt alles wieder her. Die ganze Sitzung ist ein einziger Rückgängig-Schritt. Das Bild wird nie abgeschnitten: Klicken Sie erneut auf **Hintergrund entfernen**, um weiter zu markieren, oder auf **Bild zurücksetzen**, um das ganze Bild wiederherzustellen. Bei einem sehr großen Bild erscheint während der Berechnung ein Feld mit **Abbrechen**. Zeichnungen aus Linien und Formen (SVG) sowie animierte Bilder können keinen Hintergrund verlieren. Eine .jpub-Datei behält das Entfernen, sodass Sie es erneut bearbeiten können. **Bild zurücksetzen** hebt das hier vorgenommene Entfernen auf; **Bild ändern** ist während des Markierens nicht verfügbar. Wechseln Sie die Seite, löschen Sie das Bild oder speichern Sie, wird **Hintergrund entfernen** beendet und das Markierte beibehalten. Eine .pub-Datei sowie eine PDF-Datei, Webseite oder ein E-Book enthalten nur das fertige Bild; die Funktion **Kompatibilität prüfen** weist bei .pub darauf hin. Das fertige Bild wird in der Größe gespeichert, in der es angezeigt wird. Deshalb kann es unscharf wirken, wenn ein anderes Programm es vergrößert. JeffPub erstellt es bei jedem Speichern hier aus dem Original neu.
- **Korrekturen**: wählen Sie eine Kombination aus Helligkeit und Kontrast zwischen minus 40 und plus 40 Prozent oder **Schärfen** bzw. **Weichzeichnen** (jeweils 25 % und 50 %). **Bild formatieren…** am Ende des Menüs bietet Schieberegler.
- **Neu einfärben** bietet außerdem fünf Stufen der **Farbtemperatur**: Negative Werte sind kühler und blauer, positive wärmer und röter.
- **Künstlerische Effekte**: zeigt in jedem Effekt eine kleine Vorschau Ihres Bildes (**Weichzeichnen**, **Bleistiftgraustufen**, **Kantenleuchten** und **Mosaik**). Wählen Sie einen aus, um ihn zu verwenden, oder **Kein künstlerischer Effekt**, um ihn zu entfernen. Jede Auswahl ist ein Rückgängig-Schritt, und **Bild zurücksetzen** entfernt den Effekt. Das Bild selbst wird nie verändert. In einer .pub-Datei wird das fertige Bild gespeichert, und **Kompatibilität prüfen** meldet, dass der Effekt dort nicht mehr geändert werden kann. Ein Effekt entfernt das Originalbild nicht aus der Datei: **Weichzeichnen** und **Mosaik** verbergen nichts vor einer Person, die die Datei erhält, denn das Original ist weiterhin darin enthalten. Um das Original zu entfernen, wählen Sie **Datei**, dann **Info**, dann **Publikation prüfen** und klicken neben **Originalbilder unter Bildeffekten gespeichert** auf **Originale entfernen**. Das Bild behält dann nur sein fertiges Aussehen, und **Bild zurücksetzen** kann das Original nicht mehr wiederherstellen. In derselben Liste steht **Abgeschnittene Bildteile**: Ein zugeschnittenes Bild enthält weiterhin die Teile, die Sie außer Sicht geschnitten haben. **Abgeschnittene Teile entfernen** kürzt jedes Bild auf das, was sichtbar ist, sodass die Seite genau so aussieht wie zuvor. (Ein Bild mit Effekt wird dabei zuerst zu seinem fertigen Bild, und ein Bild, das kleiner dargestellt wird, als es gespeichert ist, bleibt unverändert; die Liste weist darauf hin.) Während ein Effekt noch berechnet wird, erscheint ein **Weichzeichnen**- oder **Mosaik**-Bild als einfarbige Fläche in seiner Durchschnittsfarbe, nie als das verborgene Bild. Diashow, Druck und Speichern warten, bis die Berechnung fertig ist.
- **Neu einfärben**: macht das Bild zu Graustufen, Sepia, Ausgewaschen, Schwarzweiß oder einem Akzentton. **Transparente Farbe festlegen** macht die Farbe in der linken oberen Ecke des Bildes durchsichtig.
- **Transparenz…**: blendet das ganze Bild aus.
- **Bild zurücksetzen**: entfernt alle Änderungen dieser Liste sowie Rahmen, Form und Effekte des Bildes. Auch der Zuschnitt geht verloren, sodass der Rahmen das ganze Bild zeigt. Klicken Sie auf den Pfeil daneben für **Bild und Größe zurücksetzen**, das außerdem die Größe wiederherstellt, die das Bild in seiner Datei hat.
- **Bilder komprimieren…**: verkleinert die Datei, indem die Auflösung auf 300, 220 oder 96 ppi (Pixel pro Zoll) gesenkt wird. Standardmäßig betrifft das jedes Bild, und abgeschnittene Bereiche werden gelöscht.
- **In Formen konvertieren**: wandelt ein SVG-Bild (eine Zeichnung aus Linien und Formen) in bearbeitbare Formen um, die dort beschnitten werden, wo die Zeichnung sie abschneidet. Text und Bilder darin bleiben unberücksichtigt.

## Bildformatvorlagen, Rahmen und Effekte

Verwenden Sie die Gruppe **Bildformatvorlagen** auf der Registerkarte **Bildformat**:

- Die **Galerie** zeigt etwa zwei Dutzend fertige Looks: Rahmen, Schatten, Spiegelungen, weiche Kanten, abgerundete und ovale Formen, eine Drehung im Raum, ein Leuchten und Abschrägungen. Eine Abschrägung ist eine schräge Kante, die das Bild erhaben wirken lässt. Jede Kachel zeigt Ihre Farben. Klicken Sie auf eine, um dem Bild diesen Look zu geben. Eine Vorlage legt Form, Rahmen und Effekte gemeinsam fest und ersetzt die vorhandenen. Der Zuschnitt, die Größe und die Farben bleiben erhalten.
- **Bildrahmen** legt Farbe, **Stärke** (wie dick die Linie ist) und **Striche** (eine durchgezogene, gepunktete oder gestrichelte Linie) fest. **Keine Kontur** entfernt den Rahmen.
- **Bildeffekte** öffnet **Schatten**, **Spiegelung**, **Leuchten**, **Weiche Kanten**, **Abschrägung** und **3D-Drehung**. Jeder hat fertige Auswahlmöglichkeiten. Wählen Sie eine aus, um sie hinzuzufügen. Die übrigen Effekte bleiben erhalten. Wählen Sie den ersten Eintrag, etwa **Kein Schatten**, um einen Effekt zu entfernen. **Weitere Effektoptionen…** öffnet **Objekt formatieren**.

Jeder dieser Schritte lässt sich mit Rückgängig zurücknehmen.

## Beschriftung, Alternativtext und Tauschen

- **Bildformat > Bildformatvorlagen > Beschriftung** fügt ein Textfeld unter dem Bild hinzu.
- Alternativtext ist eine kurze Beschreibung für Menschen, die das Bild nicht sehen können, etwa für Nutzer von Vorlesesoftware. Klicken Sie mit der rechten Maustaste auf das Bild, wählen Sie **Bild formatieren…**, öffnen Sie die Registerkarte **Alternativtext** und tippen Sie in **Alternativer Text** Ihren Text ein.
- **Bildformat > Einfügen > Bild ändern** setzt eine andere Datei in denselben Rahmen. Der Rahmen behält seine Größe, seine Position und sein Aussehen: den Rahmen, die Form, die Effekte und die Farbänderungen. Hat das neue Bild dieselbe Form wie das alte, bleibt auch der Zuschnitt erhalten. Hat es eine andere Form, füllt es den Rahmen aus.
- Um zwei Bilder zu tauschen, ziehen Sie eines auf das andere. Erscheint der Hinweis **Loslassen, um die Bilder zu tauschen**, lassen Sie los: Die Bilder wechseln die Rahmen, und der Rahmen, den Sie gezogen haben, kehrt an seinen Platz zurück. Alternativ halten Sie die Umschalttaste gedrückt, klicken beide Bilder an und klicken auf **Tauschen**. Halten Sie beim Ziehen die Strg-Taste gedrückt, um stattdessen ein Bild zu kopieren. Eine Kopie, die Sie über einem anderen Bild loslassen, bleibt dort, wo Sie sie abgelegt haben, und nichts wird getauscht.

## Alle Bilder anzeigen

Klicken Sie auf **Ansicht > Anzeigen > Grafik-Manager**, um alle Bilder im Bereich **Grafik-Manager** aufzulisten. Wählen Sie ein Bild aus und klicken Sie auf **Gehe zu**, um dorthin zu springen, auf **Speichern unter…**, um eine Kopie zu sichern, oder auf **Ersetzen…**, um eine andere Datei auszuwählen. Bei verknüpften Bildern gibt es außerdem **Verknüpfung aktualisieren**, **Verknüpfung ändern…** und **Bild einbetten**. Siehe [Grafik-Manager](graphics-manager).

## Siehe auch

- [Grafik-Manager](graphics-manager)
- [Formen und Linien zeichnen](shapes)
- [Objekte verschieben, ausrichten, gruppieren und in Ebenen ordnen](arrange)
- [Die Registerkarte Bildformat](tab-picture-format)
