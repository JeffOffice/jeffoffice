# Bilder hinzufügen und anpassen
<!-- keywords: Bildeffekte, Schatten, Spiegelung, Leuchten, weiche Kanten, Abschrägung, 3D-Drehung, Bild und Größe zurücksetzen, Foto, Grafik, Bild einfügen, zuschneiden, Clipart, PDF-Seite, JPG, PNG, SVG, neu einfärben, Alternativtext, Beschriftung, Platzhalter, Grafik-Manager, Onlinebilder, mit Datei verknüpfen, verknüpftes Bild, einfügen und verknüpfen, einbetten, fehlendes Bild, erneut verknüpfen, Bilddatei, Bildbearbeitung, Bild austauschen, Hintergrund entfernen -->

Ein Bild sitzt in einem Rahmen. Sie können das Bild zuschneiden sowie den Rahmen verschieben und in der Größe ändern.

## Ein Bild aus einer Datei einfügen

1. Klicken Sie auf **Einfügen > Illustrationen > Bilder**.
2. Wählen Sie im Fenster **Bild einfügen** eine Datei aus. JeffPub öffnet PNG-, JPEG-, GIF-, BMP-, TIFF-, WebP-, SVG-, WMF-, EMF-, ICO- und PDF-Dateien.
3. Wählen Sie im Feld **Einfügen als**, das neben der Dateiliste steht und mit der Tabulatortaste erreichbar ist, **Einfügen**, **Mit Datei verknüpfen** oder **Einfügen und verknüpfen**. Bei jedem Öffnen des Fensters ist **Einfügen** vorausgewählt. Siehe „Ein Bild mit seiner Datei verknüpfen“ weiter unten.
4. Klicken Sie auf **Öffnen**.

Das Bild landet in der Mitte der Seite. Sie können eine Bilddatei auch auf die Seite ziehen; dabei wird immer **Einfügen** verwendet.

JeffPub liest Bilddateien bis zu 256 MB. Eine größere Datei wird abgelehnt, ebenso eine leere Datei oder etwas, das keine gewöhnliche Datei auf dem Datenträger ist, etwa ein Gerät oder eine Pipe. Die Meldung besagt, dass JeffPub es nicht als Bild lesen kann.

Wenn Sie mehrere Bilder auf einmal wählen, werden sie als Miniaturansichten im Arbeitsbereich angeordnet, dem grauen Bereich neben der Seite. Ziehen Sie die gewünschten Bilder auf die Seite.

Hat eine PDF-Datei mehr als eine Seite, zeigt das Fenster **PDF-Seite einfügen** jede Seite an. Wählen Sie eine aus und klicken Sie auf **OK**.

Eine Zeichnung (SVG) oder eine PDF-Seite, die JeffPub mehr als einige Sekunden zum Zeichnen bräuchte, etwa weil sie sehr viele weiche Schatten oder transparente Ebenen enthält, wird nicht gezeichnet. An ihrer Stelle erscheint ein graues Feld mit den Worten „Dieses Bild ist zu komplex zum Zeichnen.“, auch beim Drucken und in exportierten Dateien. JeffPub weist einmal in der Statusleiste darauf hin. Das Bild selbst geht nicht verloren: Es bleibt in der Publikation, und beim Speichern bleibt es genau so erhalten, wie es war. Zeichnungen, die länger brauchen, aber gezeichnet werden, bleiben nach dem Zeichnen erhalten, sodass sie beim erneuten Anzeigen schnell erscheinen. Die Entwurfsprüfung führt jede davon auf („Ein Bild ist zu komplex zum Zeichnen und wird als graues Feld gedruckt.“). Vor dem Drucken oder Exportieren fragt JeffPub einmal und nennt die Anzahl, damit Sie abbrechen oder fortfahren können. In einem Rahmen, der für die Worte zu klein ist, erscheint nur das Bildsymbol. Ein JPEG-Foto, dessen Öffnen weit länger dauern würde als das eines normalen Fotos, weil es in so vielen Durchgängen (Scans) gespeichert ist oder überwiegend aus einer sehr großen Datei besteht, wird genauso behandelt: Es bleibt unverändert, erscheint als dasselbe graue Feld und wird nicht geöffnet. Ein echtes Foto liegt weit unter der Grenze: Ein 100-Megapixel-Foto, das in 10 Durchgängen in einer 40-MB-Datei gespeichert ist, wird geöffnet, ebenso 24- und 50-Megapixel-Fotos dieser Art (die langsamste Datei, die durchgelassen wird, öffnet sich in etwa 3 Sekunden). Ein Foto auf einer PDF-Seite wird genauso gezählt: Eine Seite mit einem Foto, das so viele Durchgänge hat, wird nicht gezeichnet und erscheint als graues Feld. Ein vollfarbiges Foto mit mehr als etwa 100 Megapixeln, das in mehreren Durchgängen gespeichert ist, bräuchte mehr als 1 GB Speicher zum Öffnen und wird daher ebenfalls nicht geöffnet. Die meisten getesteten Fotos benötigten höchstens 14 Durchgänge; keines davon wurde abgelehnt.

## Ein Bild mit seiner Datei verknüpfen

**Einfügen** legt eine Kopie des Bildes in die Publikation. Diese Kopie wandert mit der Publikation, aber eine Publikation mit vielen großen Fotos wird dadurch ebenfalls groß. Eine Verknüpfung belässt die Fotos stattdessen in ihren eigenen Dateien.

- **Einfügen** legt eine Kopie des Bildes in die Publikation. Das ist die übliche Wahl.
- **Mit Datei verknüpfen** speichert nur den Speicherort der Datei und eine kleine Vorschau mit höchstens 512 Pixeln auf der längeren Seite. Das Bild auf der Seite sowie im Druck, in einer PDF- oder E-Book-Datei stammt in voller Qualität aus der Datei. Wird die Datei verschoben oder gelöscht, zeigt die Seite stattdessen die kleine Vorschau.
- **Einfügen und verknüpfen** tut beides. Die Publikation enthält das vollständige Bild und die Verknüpfung. Öffnen Sie die Publikation, und hat sich die Datei geändert, liest JeffPub sie erneut ein und ersetzt die Kopie.

JeffPub merkt sich den vollständigen Speicherort der Datei sowie die Angabe, wo sie im Verhältnis zur Publikation liegt, etwa „der Ordner Fotos neben ihr“. Wenn Sie die Publikation und ihre Bilder gemeinsam verschieben, findet JeffPub die Bilder über die zweite Angabe wieder. Behalten Sie die Ordnerstruktur bei.

JeffPub öffnet die Datei eines verknüpften Bildes nur dann selbstständig, wenn sie im Ordner der Publikation oder in einem Unterordner liegt. Ein Bild, das mit einer Datei an einem anderen Ort verknüpft ist, zeigt seine gespeicherte, unscharfe Vorschau und ist als **Nicht aktualisiert** markiert, bis Sie es auswählen und im **Grafik-Manager** auf **Verknüpfung aktualisieren** klicken. So kann eine Publikation, die Ihnen jemand schickt, nicht auf Ihren Computer zugreifen. Wenn Bilder von selbst geladen werden sollen, legen Sie sie in den Ordner der Publikation.

Der **Grafik-Manager** zeigt für jedes Bild an, ob es **Eingebettet**, **Verknüpft**, **Fehlt**, **Geändert** oder **Nicht aktualisiert** ist, und bietet Schaltflächen, um eine Verknüpfung zu aktualisieren, auf eine andere Datei zu richten oder in eine Kopie umzuwandeln. Siehe [Grafik-Manager](graphics-manager).

Wenn Sie eine Publikation als `.pub`-Datei speichern, eine Pack-and-Go-Datei erstellen oder per E-Mail verschicken, legt JeffPub jedes verknüpfte Bild vollständig in die Datei, damit sie nicht von Dateien abhängt, die zurückbleiben. Fehlt eine verknüpfte Datei dann oder ist das Bild **Nicht aktualisiert**, wird stattdessen seine kleine Vorschau übernommen. Eine geöffnete `.pub`-Datei enthält nie Verknüpfungen: Ihre Bilder werden als Kopien übernommen.

## Einen Bildplatzhalter hinzufügen

Ein Platzhalter ist ein leerer Rahmen, der einen Platz für ein Bild freihält. Klicken Sie auf **Einfügen > Illustrationen > Bildplatzhalter**, doppelklicken Sie dann auf den Rahmen und wählen Sie eine Datei aus. Das Bild füllt den Rahmen aus, und überstehende Kanten werden verborgen. Ein leerer Platzhalter wird nicht gedruckt.

## Kostenlose Bilder online finden

Klicken Sie auf **Einfügen > Illustrationen > Onlinebilder**. Der Bereich **Onlinebilder** durchsucht zwei kostenlose Bibliotheken mit offen lizenzierten Bildern: Openverse, das viele Sammlungen umfasst, und Wikimedia Commons, die Bildbibliothek von Wikipedia.

1. Wählen Sie eine Bibliothek, geben Sie ein, wonach Sie suchen, etwa „roter Stall“, und drücken Sie die Eingabetaste.
2. Klicken Sie auf ein Bild, um den Urheber und die Lizenz zu sehen. Eine Lizenz ist die Gesamtheit der Regeln für die Nutzung des Bildes. Die meisten verlangen, dass Sie den Urheber nennen.
3. Klicken Sie auf **Einfügen**. JeffPub setzt das Bild auf die Seite und verwendet seinen Titel als Alternativtext. Ist **Quellenangabe unter dem Bild hinzufügen** aktiviert, erscheint darunter eine Zeile wie „Roter Stall“ von Pat Lee, CC BY 2.0.

Ihre Suchbegriffe werden an die gewählte Bibliothek gesendet. Prüfen Sie, ob die Lizenz jedes Bildes zu Ihrer Verwendung passt.

Eine Suche zeigt bis zu 24 Bilder an. JeffPub verwendet nur sichere (https-)Webadressen einer Bibliothek und lässt ein Bild weg, dessen Adresse keine solche ist. Bei Wikimedia Commons wird ein Bild, das breiter als 1.920 Pixel ist, in dieser Breite als Kopie übernommen, nicht als Originalupload. Ein Download über 50 MB oder einer, der zu lange dauert, wird abgebrochen, und der Bereich meldet, dass das Bild nicht heruntergeladen oder geladen werden konnte.

## Ein Bild zuschneiden

Beim Zuschneiden werden die Ränder eines Bildes verborgen.

1. Klicken Sie auf das Bild und dann auf **Bildformat > Zuschneiden > Zuschneiden**.
2. Ziehen Sie an einem Griff, um einen Teil des Bildes zu verbergen. Ziehen Sie am Bild, um es im Rahmen zu verschieben.
3. Klicken Sie erneut auf **Zuschneiden** oder drücken Sie **Esc**.

Ebenfalls in der Gruppe **Zuschneiden**: **Seitenverhältnis** schneidet den Rahmen um seine Mitte auf eine Form wie Quadrat, 4 breit zu 3 hoch oder 16 zu 9 zu (das Bild bleibt dabei an seiner Stelle auf der Seite). **Anpassen** zeigt das ganze Bild im Rahmen, **Ausfüllen** füllt den Rahmen aus, **Auf Form zuschneiden** schneidet auf eine Form wie eine Ellipse zu, und **Zuschnitt entfernen** zeigt das ganze Bild wieder an.

## Das Aussehen eines Bildes ändern

Verwenden Sie auf der Registerkarte **Bildformat** die Gruppe **Anpassen**:

- **Hintergrund entfernen**: Entfernt den Hintergrund eines Bildes, etwa die einfarbige Wand hinter einer Person oder den weißen Rand um ein Logo. Klicken Sie auf das Bild und dann auf **Hintergrund entfernen**. JeffPub ermittelt die Farben entlang der Bildränder und färbt, was wie Hintergrund aussieht, rosa ein. Wurde zu viel oder zu wenig entfernt, klicken Sie auf der Registerkarte **Hintergrund entfernen** auf **Bereiche zum Behalten markieren** oder **Bereiche zum Entfernen markieren** und ziehen Sie über das Bild; wo sich zwei Markierungen überschneiden, gilt die zuletzt gezeichnete. **Änderungen behalten** (oder Eingabetaste) beendet den Vorgang und behält das Ergebnis, **Alle Änderungen verwerfen** (oder Esc) stellt alles wieder her. Der gesamte Vorgang ist ein einziger Schritt zum Rückgängigmachen. Das Bild wird nie abgeschnitten: Klicken Sie erneut auf **Hintergrund entfernen**, um weiter zu markieren, oder auf **Bild zurücksetzen**, um das ganze Bild wiederherzustellen. Bei einem sehr großen Bild erscheint ein Feld mit **Abbrechen**, solange JeffPub arbeitet. Zeichnungen aus Linien und Formen (SVG) sowie animierte Bilder können keinen Hintergrund entfernen lassen. Eine .jpub-Datei behält das Entfernen, damit Sie es später erneut bearbeiten können. **Bild zurücksetzen** hebt das hier vorgenommene Entfernen auf; **Bild ändern** ist während des Markierens nicht verfügbar. Ein Wechsel auf eine andere Seite, das Löschen des Bildes oder das Speichern beendet **Hintergrund entfernen** und behält die Markierungen. Eine .pub-Datei sowie eine PDF-, Webseiten- oder E-Book-Datei enthalten nur das fertige Bild; **Kompatibilität prüfen** weist bei .pub darauf hin. Das fertige Bild wird in der Größe gespeichert, in der es angezeigt wird, und kann daher weich wirken, wenn ein anderes Programm es vergrößert. JeffPub erstellt es bei jedem Speichern aus dem Original neu.
- **Korrekturen**: Wählen Sie ein Paar aus Helligkeit und Kontrast zwischen minus 40 und plus 40 Prozent oder **Schärfen** bzw. **Weichzeichnen** (jeweils 25 % und 50 %). **Bild formatieren…** am Ende des Menüs bietet Schieberegler.
- **Neu einfärben** bietet außerdem fünf Stufen der **Farbtemperatur**: Negative Werte sind kühler und blauer, positive wärmer und röter.
- **Künstlerische Effekte**: Zeigt eine kleine Vorschau Ihres Bildes mit jedem Effekt (**Weichzeichnen**, **Bleistift-Graustufen**, **Kantenleuchten** und **Mosaik**). Wählen Sie einen aus, um ihn zu verwenden, oder **Kein künstlerischer Effekt**, um ihn zu entfernen. Jede Wahl ist ein Schritt zum Rückgängigmachen, und **Bild zurücksetzen** entfernt sie. Das Bild selbst wird nie verändert. In einer .pub-Datei wird das fertige Bild gespeichert, und **Kompatibilität prüfen** weist darauf hin, dass der Effekt dort nicht geändert werden kann. Ein Effekt entfernt das Originalbild nicht aus der Datei: **Weichzeichnen** und **Mosaik** verbergen nichts vor einer Person, die die Datei erhält, da das Original noch darin steckt. Um das Original zu entfernen, wählen Sie **Datei**, dann **Info**, dann **Publikation prüfen** und klicken neben **Originalbilder unter Bildeffekten gespeichert** auf **Originale entfernen**. Das Bild behält dann nur sein fertiges Aussehen, und **Bild zurücksetzen** kann das Original nicht mehr wiederherstellen. Dieselbe Liste enthält **Abgeschnittene Bildteile**: Ein zugeschnittenes Bild enthält noch die Teile, die Sie außer Sicht geschnitten haben, und **Abgeschnittene Teile entfernen** kürzt jedes Bild auf das, was sichtbar ist, sodass die Seite genau gleich aussieht. (Ein Bild mit Effekt wird zuerst zu seinem fertigen Bild, und ein Bild, das kleiner dargestellt wird, als es gespeichert ist, bleibt unverändert; die Liste weist darauf hin.) Solange ein Effekt noch berechnet wird, erscheint ein **Weichzeichnen**- oder **Mosaik**-Bild als einfarbige Fläche seiner Durchschnittsfarbe, nie als das Bild, das es verbirgt, und Diashow, Druck und Speichern warten, bis die Berechnung fertig ist.
- **Neu einfärben**: Machen Sie das Bild zu Graustufen, Sepia, Ausgewaschen, Schwarzweiß oder einem Akzentfarbton. **Transparente Farbe festlegen** macht die Farbe in der oberen linken Ecke des Bildes durchsichtig.
- **Transparenz…**: Blendet das ganze Bild aus.
- **Bild zurücksetzen**: Hebt alle Änderungen dieser Liste auf sowie den Rahmen, die Form und die Effekte des Bildes. Auch der Zuschnitt wird entfernt, sodass der Rahmen das ganze Bild zeigt. Klicken Sie auf den Pfeil daneben für **Bild und Größe zurücksetzen**, das zusätzlich die Größe wiederherstellt, die das Bild in seiner Datei hat.
- **Bilder komprimieren…**: Verkleinert die Datei, indem die Auflösung auf 300, 220 oder 96 ppi (Pixel pro Zoll) reduziert wird. Standardmäßig werden alle Bilder geändert und zugeschnittene Bereiche gelöscht.
- **In Formen konvertieren**: Wandelt ein SVG-Bild (eine Zeichnung aus Linien und Formen) in Formen um, die Sie bearbeiten können, und schneidet sie dort ab, wo die Zeichnung sie beschneidet. Text und Bilder darin bleiben unberücksichtigt.

## Bildformatvorlagen, Rahmen und Effekte

Verwenden Sie die Gruppe **Bildformatvorlagen** auf der Registerkarte **Bildformat**:

- Die **Galerie** zeigt rund zwei Dutzend fertige Looks: Rahmen, Schatten, Spiegelungen, weiche Kanten, abgerundete und ovale Formen, eine Drehung im Raum, ein Leuchten und Abschrägungen. Eine Abschrägung ist eine schräge Kante, die das Bild erhaben wirken lässt. Jede Kachel zeigt Ihre Farben. Klicken Sie auf eine, um dem Bild diesen Look zu geben. Eine Formatvorlage legt Form, Rahmen und Effekte gemeinsam fest und ersetzt die vorhandenen. Der Zuschnitt, die Größe und die Farben bleiben erhalten.
- **Bildrahmen** legt die Farbe, die **Stärke** (wie dick die Linie ist) und die **Striche** (eine durchgezogene, gepunktete oder gestrichelte Linie) fest. **Keine Kontur** entfernt den Rahmen.
- **Bildeffekte** öffnet **Schatten**, **Spiegelung**, **Leuchten**, **Weiche Kanten**, **Abschrägung** und **3D-Drehung**. Jeder bietet fertige Auswahlmöglichkeiten. Wählen Sie eine aus, um sie hinzuzufügen. Die übrigen Effekte bleiben erhalten. Wählen Sie den ersten Eintrag, etwa **Kein Schatten**, um einen Effekt zu entfernen. **Weitere Effektoptionen…** öffnet **Objekt formatieren**.

Jeder Schritt lässt sich rückgängig machen.

## Beschriftung, Alternativtext und Austauschen

- **Bildformat > Bildformatvorlagen > Beschriftung** fügt ein Textfeld unter dem Bild hinzu.
- Alternativtext ist eine kurze Beschreibung für Menschen, die das Bild nicht sehen können, etwa für Nutzer von Vorlesesoftware. Klicken Sie mit der rechten Maustaste auf das Bild, wählen Sie **Objekt formatieren…**, öffnen Sie die Registerkarte **Alternativtext** und geben Sie bei **Alternativtext** Ihren Text ein.
- **Bildformat > Einfügen > Bild ändern** setzt eine andere Datei in denselben Rahmen. Der Rahmen behält seine Größe, seine Position und sein Aussehen: den Rahmen, die Form, die Effekte und die Farbänderungen. Hat das neue Bild dieselbe Form wie das alte, bleibt auch der Zuschnitt erhalten. Hat es eine andere Form, füllt es den Rahmen aus.
- Um zwei Bilder zu tauschen, ziehen Sie eines auf das andere. Erscheint der Hinweis **Loslassen, um die Bilder zu tauschen**, lassen Sie los: Die Bilder wechseln die Rahmen, und der gezogene Rahmen kehrt an seine ursprüngliche Stelle zurück. Oder halten Sie die Umschalttaste gedrückt, klicken Sie beide Bilder an und klicken Sie auf **Tauschen**. Halten Sie beim Ziehen die Strg-Taste gedrückt, um stattdessen ein Bild zu kopieren. Eine Kopie, die Sie über einem anderen Bild loslassen, bleibt dort, wo Sie sie abgelegt haben, und es wird nichts getauscht.

## Ein Arbeitsblatt auf der Seite bearbeiten

Ein Arbeitsblatt, das als Objekt von JeffDeck oder JeffWrite auf die Seite eingefügt wurde, öffnet sich an seiner Stelle. Doppelklicken Sie darauf oder wählen Sie es aus und drücken Sie die **Eingabetaste**. Seine Zellen erscheinen über der Seite, mit dem Namenfeld und der Bearbeitungsleiste darüber. Klicken Sie auf eine Zelle und geben Sie etwas ein. Um den Vorgang abzuschließen, drücken Sie **Esc**, klicken Sie irgendwo außerhalb des Arbeitsblatts oder wählen Sie einen Befehl der Seite (Speichern, Drucken und die anderen Dateibefehle beenden es zuvor): Die Seite behält, was Sie getan haben, als einen Schritt, den Sie rückgängig machen können. Solange das Arbeitsblatt geöffnet ist, zeigt das Menüband die eigene Registerkarte **Start** des Arbeitsblatts mit den Gruppen **Schriftart**, **Ausrichtung**, **Zahl**, **Zellen** und **Bearbeiten** anstelle der üblichen Registerkarten; die üblichen kehren zurück, wie sie beim Beenden waren. Ausschneiden, Kopieren und Einfügen des Fensters sind in dieser Zeit deaktiviert, weil sie sich auf die Seite beziehen; drücken Sie zuerst **Esc**, um sie dort zu verwenden. Während Sie in einer Zelle tippen, verwirft **Esc** nur diesen Eintrag und lässt das Arbeitsblatt geöffnet; jede andere Art, den Vorgang abzuschließen, behält den Eintrag. Können die Änderungen nicht übernommen werden (etwa weil die Datei zu groß würde), teilt JeffPub dies mit und lässt Sie weiter bearbeiten oder ohne diese Änderungen abschließen. Ein Arbeitsblatt, das gedreht, gespiegelt oder zugeschnitten ist, eines auf einer Masterseite und eines in einer Gruppe lassen sich so nicht bearbeiten; JeffPub nennt jeweils den Grund. Für Arbeitsblätter gibt es in JeffPub noch keinen Befehl **Objekt einfügen**, und eine .pub-Datei enthält nur das Bild des Arbeitsblatts.

## Alle Bilder anzeigen

Klicken Sie auf **Ansicht > Anzeigen > Grafik-Manager**, um alle Bilder im Bereich **Grafik-Manager** aufzulisten. Wählen Sie ein Bild aus und klicken Sie dann auf **Gehe zu**, um dorthin zu springen, auf **Speichern unter…**, um eine Kopie zu sichern, oder auf **Ersetzen…**, um eine andere Datei zu wählen. Für verknüpfte Bilder gibt es zusätzlich **Verknüpfung aktualisieren**, **Verknüpfung ändern…** und **Bild einbetten**. Siehe [Grafik-Manager](graphics-manager).

## Siehe auch

- [Grafik-Manager](graphics-manager)
- [Formen und Linien zeichnen](shapes)
- [Objekte verschieben, ausrichten, gruppieren und stapeln](arrange)
- [Die Registerkarte Bildformat](tab-picture-format)
