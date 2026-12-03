# Grafieken

<!-- keywords: grafiek, grafieken, diagram, kolomgrafiek, staafdiagram, lijngrafiek, cirkeldiagram, donutdiagram, vlakdiagram, spreidingsdiagram, grafiek invoegen, grafiek uit bestand, grafiek binnenhalen, grafiekgegevens, gegevens bewerken, grafiektitel, legenda, gegevenslabels, grafiektype, grafiekopmaak, assen, astitel, rasterlijnen, grafiekstijl, grafiekonderdelen, indelingen, kleuren, stijlen, grafiekgegevens, rijen en kolommen omwisselen, grafiektype wijzigen, as opmaken, foutbalken, trendlijn, grafiekfilters, grafiekelementen, bellengrafiek, bellen -->

Een **grafiek** maakt van getallen een beeld, zoals kolommen, een lijn of stukken van een cirkel. Dit onderwerp laat zien hoe u een grafiek op een dia zet, hoe u de getallen invoert en hoe u het uiterlijk aanpast.

## Een grafiek op een dia zetten

1. Ga naar de dia waarop de grafiek moet komen.
2. Klik op **Invoegen > Grafiek** en kies een soort: kolom, gestapelde kolom, 100% gestapelde kolom, staaf, gestapelde staaf, lijn, lijn met markeringen, cirkel, donut, vlak, gestapeld vlak, spreiding, radar, radar met markeringen, gevulde radar, hoog-laag-slot, open-hoog-laag-slot, volume-hoog-laag-slot, volume-open-hoog-laag-slot, bel of bel met 3D-effect.

Een **aandelengrafiek** toont koersen: voor elke categorie een lijn van de hoogste tot de laagste koers, met een klein bolletje voor de slotkoers, of, als er een openingskoers is, een balk tussen de opening en de slotkoers (licht bij een stijging, donker bij een daling). De grafiek wordt gemaakt van uw kolommen precies zoals ze staan, van links naar rechts, en er wordt niet gecontroleerd of de getallen bij hun plaats passen. Zet ze daarom in deze volgorde: hoog, laag en slot; open, hoog, laag en slot; volume, hoog, laag en slot; of volume, open, hoog, laag en slot. Staan de kolommen in een andere volgorde, dan wordt de grafiek toch getekend, maar betekenen de markeringen iets anders (het bolletje voor de slotkoers komt op de derde koerskolom, en de doos loopt van de eerste tot de laatste koerskolom). Bij een volume worden de volumes op de linkeras afgelezen en de koersen op een tweede as rechts. Past het aantal kolommen niet bij de soort, dan zegt JeffOffice hoeveel er nodig zijn en wordt er geen grafiek gemaakt.

Een **bellengrafiek** toont drie getallen per punt: hoe ver het naar rechts staat (x), hoe hoog het staat (y) en hoe groot de bel is (grootte). Selecteer in JeffCrunch de cellen met de x-waarden in de eerste kolom en daarna, voor elke reeks, een kolom met y-waarden en een kolom met groottes, zodat de kolommen na de eerste per twee komen. Een laatste losse kolom is een reeks waarvan alle bellen even groot zijn (hetzelfde werkt, gedraaid, ook in rijen). Met alleen twee kolommen zijn alle bellen even groot. Eén kolom of één rij wordt geweigerd met een melding, en er wordt geen grafiek gemaakt. In Write, Deck en Pub staan bij **Gegevens bewerken** eerst de x-getallen en daarnaast, naast elkaar, de y-getallen en de groottes van elke reeks. De grootste bel is ongeveer een vierde van de hoogte van het diagramvlak, en elke andere bel wordt zo getekend dat niet de breedte, maar het oppervlak evenredig is aan de grootte. Een bel met grootte 0, zonder grootte of met een grootte die geen getal is, wordt niet getekend, en een negatieve bel ook niet, tenzij u negatieve bellen laat zien. Een getoonde negatieve bel is wit met een dunne zwarte omtrek en even groot als de grootte zonder minteken. De assen worden zo breed gemaakt dat geen bel wordt afgesneden, tenzij u ze vastzet; dan worden de bellen aan de rand van het diagramvlak afgesneden. Het **3D-effect** geeft elke bel schaduw als een bal; de bellen blijven platte cirkels. Om te wijzigen hoe de bellen worden getekend, klikt u op de knop **Grafiekelementen** (+) en kiest u **Bellen**: **Schaal belgrootte** bepaalt hoe groot de grootste bel is, van 0 tot 300 procent (100 is de gebruikelijke grootte, en de bellen groeien langzamer dan het getal), **Negatieve bellen tonen** tekent de bellen met een negatieve grootte, en **Grootte is het oppervlak** of **Grootte is de breedte** zegt wat de grootte is. **Rijen en kolommen omwisselen** wordt voor een bellengrafiek niet aangeboden, omdat de x-getallen, de y-getallen en de groottes niet dezelfde soort getallen zijn. Als u een grafiek in een bellengrafiek verandert, worden de punten gezet op hun categorienummers (of 1, 2, 3 bij woorden) en krijgen ze één grootte; als u terugschakelt, blijven de groottes behouden. Bellengrafieken worden getekend met een deel van hun bellen als er meer zijn dan een afbeelding kan tonen; de grootste blijven altijd behouden.

Een **gestapelde** grafiek stapelt de reeksen op elkaar. Een **100% gestapelde** grafiek maakt elke stapel even hoog, zodat u aandelen ziet. Een **spreidingsdiagram** zet elk punt waar zijn twee getallen dat aangeven.

De grafiek verschijnt met voorbeeldgetallen, midden op de dia, en het tabblad **Grafiekopmaak** wordt geopend. Een grafiek is een object zoals een afbeelding of een vorm: sleep hem om hem te verplaatsen, sleep een greep om het formaat te wijzigen (de grafiek wordt opnieuw getekend zodat de tekst goed blijft passen) en draai hem met **Draaien** in de groep **Tekenen** op het tabblad **Start**.

## Een grafiek uit een bestand binnenhalen

Klik op **Invoegen > Grafiek > Uit bestand** en kies een presentatie (.pptx), een document (.docx) of een werkmap (.xlsx). Bevat het bestand één grafiek, dan wordt die ingevoegd. Bevat het er meer, dan toont een lijst waar elke grafiek staat (de dia, het blad of de alinea waarna hij volgt). Kies er een en klik op **OK**. Er worden maximaal de eerste 200 grafieken getoond; de lijst meldt als er meer zijn.

- De grafiek komt midden op de dia als één stap die u ongedaan kunt maken.
- Een grafiek uit een presentatie of een document komt met zijn werkmap. Past het raster bij zijn getallen, dan wijzigt **Gegevens bewerken** de cellen, net als bij elke grafiek met een werkmap.
- Een grafiek uit een werkmap komt met de getallen die hij toont, niet met de cellen van de werkmap, en de statusbalk laat dat zien. Past het raster bij die getallen, dan wijzigt **Gegevens bewerken** ze hier, en nooit de werkmap.
- De grafiek is een kopie. Er wordt geen koppeling met het bestand bewaard, en een latere wijziging in het bestand bereikt hem niet. Een werkmap die de grafiek met een bestandsnaam of webadres noemt, wordt nooit geopend: de grafiek houdt de getallen die hij toont, en de statusbalk meldt dat de werkmap niet kon worden bewaard.
- Sommige grafieken komen alleen-lezen binnen: de grafiek wordt getoond zoals hij is, de getallen kunnen hier niet worden gewijzigd, en de statusbalk zegt waarom (bijvoorbeeld omdat de grafiek onderdelen heeft die zoals ze zijn blijven, of omdat hij cellen leest die het raster niet kan volgen). De opdrachten voor de getallen zijn dan grijs, en hun infoteksten zeggen hetzelfde.
- Een grafiek van een soort die nog niet kan worden getekend, wordt wel in de lijst getoond, maar het kiezen ervan voegt niets in, en er verschijnt een melding.

## Uw eigen getallen invoeren

Selecteer de grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. Er opent een tabel.

- De eerste kolom bevat de woorden onder de punten (de **categorieën**), zoals de maanden.
- De eerste rij bevat de naam van elke **reeks**, dat is één reeks getallen, zoals één product.
- De andere cellen bevatten de getallen.

Klik op **Rij toevoegen** of **Kolom toevoegen** voor meer, of op **Laatste rij verwijderen** of **Laatste kolom verwijderen** voor minder. Klik op **OK**. Is een cel geen getal, dan wordt de grafiek niet gewijzigd en zegt de statusbalk om welke rij het gaat. Een grafiek kan tot 200 categorieën en 24 reeksen hebben.

Bij een spreidingsdiagram bevat de eerste kolom de getallen die de punten van links naar rechts plaatsen.

## Grafieken die door een ander programma zijn opgeslagen

Sommige grafieken die andere programma's hebben opgeslagen, bewaren hun getallen in een kleine **werkmap** (een spreadsheetbestand) die in uw bestand is opgeslagen. Selecteer zo'n grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. De tabel toont de cellen van die werkmap die de grafiek leest. Wijzig een getal, een naam onder een punt of de naam van een reeks, en klik op **OK**. De wijziging gaat tegelijk naar de werkmap en de grafiek, als één stap die u ongedaan kunt maken, zodat andere programma's de nieuwe getallen ook tonen.

Bij zo'n grafiek kunt u geen rij of kolom toevoegen of verwijderen, en **Grafiekgegevens** en **Rijen en kolommen omwisselen** zijn grijs, omdat de grafiek aan die cellen is gekoppeld. Hetzelfde geldt wanneer de grafiek cellen in een ander bestand leest, in een blok dat geen enkele kolom of rij is, of in cellen die een formule, een datum of woorden bevatten waar een getal hoort. De opdracht is dan grijs, en de infotekst zegt waarom.

## Het uiterlijk aanpassen

Deze opdrachten staan op het tabblad **Grafiekopmaak**. Elk is één stap die u ongedaan kunt maken, en de grafiek behoudt zijn kleuren en de rest van zijn uiterlijk.

- **Grafiektype wijzigen** zet de grafiek om in een andere soort met dezelfde getallen. Bij overschakelen naar een aandelensoort moeten de reeksen van de grafiek in de volgorde staan die die soort vraagt; is dat niet zo, dan wordt de volgorde gemeld en blijft de grafiek ongewijzigd.
- **Grafiektitel** toont of verbergt de titel. **Grafiektitel bewerken** wijzigt de tekst ervan.
- **Legenda** is de sleutel die zegt welke kleur bij welke reeks hoort. Zet hem rechts, boven, links of onder, of verwijder hem.
- **Assen** toont of verbergt de regel met woorden onder de grafiek (de **categorieën**) en de regel met getallen ernaast (de **waarden**), en geeft elk een titel. Een cirkeldiagram heeft geen assen.
- **Rasterlijnen** tekent flauwe lijnen over de grafiek, zodat het oog de getallen makkelijker volgt. De **hoofdlijnen** staan bij de hoofdgetallen aan de zijkant, en de **hulplijnen** staan daartussen.
- **Grafiekstijlen** kiest een van acht algemene stijlen.
- **Gegevenslabels** schrijft elk getal bij zijn kolom, punt of stuk.

## Het tabblad Grafiek

Selecteer een grafiek en het tabblad **Grafiek** opent naast het tabblad **Grafiekopmaak**. Alles erop wijzigt de grafiek in één stap die u ongedaan kunt maken.

- **Grafiekonderdelen** voegt een onderdeel van de grafiek toe, verwijdert het of plaatst het: **Assen**, **Astitels**, **Grafiektitel**, **Gegevenslabels** (wat ze tonen, waar ze staan en het teken ertussen), **Rasterlijnen**, **Legenda**, **Foutbalken** (korte balken die laten zien hoeveel een getal er ongeveer naast kan zitten), **Lijnen** (druppellijnen, hoog-laag-lijnen en op- en neerstaven), **Gegevenstabel** (een raster met de getallen onder de grafiek, met een kolom per categorie; in de lijst zet u de tabel aan of uit en stelt u de lijnen tussen rijen, de lijnen tussen kolommen, de omtrek en de legenda-sleutels in, die de kleur van elke reeks naast de naam tonen; de optie wordt aangeboden bij kolom-, lijn- en vlakgrafieken) en **Trendlijn** (een lijn die laat zien waar de getallen naartoe gaan, eventueel met de vergelijking erbij).
- **Indelingen** stelt meerdere onderdelen tegelijk in, zoals de titel, de legenda, de labels en de rasterlijnen.
- **Kleuren** geeft de reeksen een nieuwe set kleuren. **Stijlen** geeft de hele grafiek een uiterlijk, zoals eenvoudig, strak, donker of zacht.
- **Rijen en kolommen omwisselen** draait de getallen om: de reeksen worden de woorden onder de punten, en die woorden worden de reeksen.
- **Grafiekgegevens** toont de reeksen. Vink aan welke u wilt tekenen, wijzig hun namen en verplaats ze omhoog of omlaag.
- **Gegevens bewerken** opent de tabel met getallen.
- **Grafiektype** toont een voorbeeld van elke soort. Kies één soort voor de hele grafiek, of kies per reeks een soort, zoals kolommen met een lijn erover.
- **Grafiekonderdeel opmaken** stelt de opvulling en de lijn in van de pagina van de grafiek, van het diagramvlak (het vak waarin de markeringen staan) of van één reeks. Bij een lijn stelt het ook in of hij glad is en welke markering bij elk punt staat.
- **Huidige selectie** toont de onderdelen van de grafiek: het grafiekgebied, het diagramvlak en elke reeks. Kies er een, en **Selectie opmaken** opent het opmaakvenster bij dat onderdeel. **Terugzetten naar stijl** haalt weg wat op het gekozen onderdeel is ingesteld en zet terug wat de stijl van de grafiek het geeft. Voor het grafiekgebied is dat de opvulling, de lijn en de tekstkleur die een uiterlijk heeft gezet (de lichte tekst van het donkere uiterlijk gaat terug naar de tekstkleur van het thema). Voor het diagramvlak zijn dat de opvulling en de lijn. Voor een reeks is dat de kleur (die de keuze bij Kleuren of de stijl van de grafiek geeft), de omtrek, de markeringen zoals de soort grafiek ze heeft, en de kleuren van de punten; een gladde lijn blijft gladd als de soort grafiek dat is. Titels, de legenda, labels, assen, rasterlijnen en de gegevens veranderen niet, en een onderdeel dat al past, blijft ongewijzigd. Het is één stap van Ongedaan maken.
- **Horizontale as opmaken** en **Verticale as opmaken** stellen de laagste en hoogste getallen in, de grootte van elke stap, de volgorde, waar de andere as kruist, het uiterlijk van de getallen en de schaalstreepjes.

## De knoppen naast een grafiek

Drie kleine knoppen staan rechts van een geselecteerde grafiek.

- **Grafiekelementen** (het plusteken) opent hetzelfde menu als **Grafiekonderdelen**.
- **Grafiekkleuren en -stijlen** (het kwastje) toont de kleursets en uiterlijken.
- **Grafiekfilters** (de trechter) toont de reeksen. Vink een reeks uit om hem uit het beeld te laten. Het bestand bewaart hem nog, dus hij komt terug als u hem weer aanvinkt. Een grafiek houdt altijd minstens één reeks in beeld.

## Grafieken in andere presentaties

Een grafiek in een **.pptx**-bestand opent als grafiek die u kunt wijzigen, als hij zijn getallen in de grafiek zelf bewaart. Leest een grafiek zijn getallen uit een werkblad dat erbij is opgeslagen, dan kunt u alles wijzigen behalve de getallen. Een grafiek met onderdelen die JeffDeck niet wijzigt, zoals speciale effecten, blijft zoals hij is.

## Opslaan, afdrukken en pdf

- Een **.pptx**-bestand bewaart de grafiek als grafiek, zodat hij hier en in andere programma's als grafiek opent.
- Een **.odp**-bestand heeft geen plek voor een grafiek die hier als grafiek opent. JeffDeck slaat de grafiek dan op als afbeelding, en het bericht na het opslaan zegt dat.
- **pdf** en afdrukken tekenen de grafiek als lijnen, vormen en echte tekst, niet als afbeelding, zodat hij op elk formaat scherp blijft.
