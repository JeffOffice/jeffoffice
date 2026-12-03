# Grafieken

<!-- keywords: grafiek, grafieken, diagram, kolomgrafiek, staafgrafiek, lijngrafiek, cirkeldiagram, donut, gebied, spreiding, grafiek invoegen, grafiek uit bestand, grafiek importeren, grafiekgegevens, gegevens bewerken, grafiektitel, legenda, gegevenslabels, grafiektype, grafiekopmaak, assen, astitel, rasterlijnen, grafiekstijl, trendlijn, foutbalken, grafiekkleuren, snelle indeling, grafiekonderdeel opmaken -->

Een **grafiek** maakt van getallen een beeld, zoals kolommen, een lijn of plakken van een cirkel. Dit onderwerp laat zien hoe u een grafiek op een pagina zet, hoe u de getallen invoert en hoe u het uiterlijk wijzigt.

## Een grafiek op een pagina zetten

1. Ga naar de pagina waar de grafiek moet komen.
2. Klik op **Invoegen > Grafiek** en kies een soort: kolom, gestapelde kolom, 100% gestapelde kolom, staaf, gestapelde staaf, lijn, lijn met markeringen, cirkel, donut, gebied, gestapeld gebied, spreiding, radar, radar met markeringen, gevulde radar, hoog-laag-slot, open-hoog-laag-slot, volume-hoog-laag-slot, volume-open-hoog-laag-slot, bel of bel met 3D-effect.

Een **koersgrafiek** toont prijzen: voor elke categorie een lijn van de hoogste tot de laagste prijs, met een klein bolletje voor de slotkoers, of, als er een openingskoers is, een balk tussen de opening en de slotkoers (licht bij een stijging, donker bij een daling). De grafiek wordt gemaakt van uw kolommen precies in de volgorde waarin ze staan, van links naar rechts. Er wordt niet gecontroleerd of de getallen op hun plaats staan, dus zet ze in deze volgorde: hoog, laag en slot; open, hoog, laag en slot; volume, hoog, laag en slot; of volume, open, hoog, laag en slot. Staan de kolommen in een andere volgorde, dan wordt de grafiek toch getekend, maar betekenen de markeringen iets anders (het bolletje voor de slotkoers komt op de derde prijskolom, en de doos loopt van de eerste tot de laatste prijskolom). Bij een volume worden de volumes op de linkeras afgelezen en de prijzen op een tweede as aan de rechterkant. Past het aantal kolommen niet bij de soort, dan vertelt JeffOffice hoeveel er nodig zijn en wordt er geen grafiek gemaakt.

Een **bellengrafiek** toont voor elk punt drie getallen: hoe ver het naar rechts staat (x), hoe hoog het staat (y), en hoe groot de bel is (grootte). Selecteer in JeffCrunch de cellen met de x-waarden in de eerste kolom en vervolgens voor elke reeks een kolom met y-waarden en een kolom met groottes, zodat de kolommen na de eerste per twee komen; een laatste kolom die overblijft, is een reeks waarvan alle bellen even groot zijn (hetzelfde werkt, gedraaid, in rijen). Met alleen twee kolommen is elke bel even groot. Een enkele kolom of rij wordt geweigerd met een melding en er wordt geen grafiek gemaakt. In Write, Deck en Pub geeft **Gegevens bewerken** eerst de x-getallen weer en daarna, naast elkaar, per reeks de y-getallen en de groottes. De grootste bel is ongeveer een kwart van de hoogte van het diagramvlak, en elke andere bel wordt zo getekend dat haar oppervlak, en niet haar breedte, evenredig is aan haar grootte. Een bel met grootte 0, zonder grootte of met een grootte die geen getal is, wordt niet getekend, en een negatieve bel ook niet, tenzij u negatieve bellen laat tonen; een getoonde negatieve bel is wit met een dunne zwarte omtrek en even groot als haar grootte zonder het minteken. De assen worden zo breed gemaakt dat geen bel wordt afgesneden, tenzij u ze vastzet; dan worden de bellen aan de rand van het vlak afgesneden. Het **3D-effect** geeft elke bel schaduw als een bal; de bellen blijven platte cirkels. Om te wijzigen hoe de bellen worden getekend, klikt u op de knop **Grafiekelementen** (+) en kiest u **Bellen**: met **Schaal belgrootte** bepaalt u hoe groot de grootste bel is, van 0 tot 300 procent (100 is de gewone grootte, en de bellen groeien langzamer dan het getal), **Negatieve bellen tonen** tekent de bellen met een negatieve grootte, en **Grootte is het oppervlak** of **Grootte is de breedte** bepaalt wat de grootte is. **Rijen en kolommen wisselen** wordt bij een bellengrafiek niet aangeboden, omdat de x-getallen, y-getallen en groottes niet dezelfde soort getallen zijn. Als u een grafiek in een bellengrafiek verandert, worden de punten gezet op hun categorienummers (of 1, 2, 3 bij woorden) en krijgen ze één grootte; verandert u weer terug, dan blijven de groottes behouden. Bellengrafieken worden van een deel van hun bellen getekend als er meer zijn dan een afbeelding kan tonen; de grootste worden altijd bewaard.

Een **gestapelde** grafiek stapelt de reeksen op elkaar. Een **100% gestapelde** grafiek maakt elke stapel even hoog, zodat u aandelen ziet. Een **spreidingsdiagram** zet elk punt waar zijn twee getallen aangeven.

De grafiek komt in met voorbeeldgetallen, in het midden van de pagina, en het tabblad **Grafiekopmaak** wordt geopend. Een grafiek is een object, zoals een afbeelding of een vorm: sleep het om het te verplaatsen, sleep een greep om het formaat te wijzigen (de grafiek wordt opnieuw getekend zodat de woorden goed passen), en draai hem met **Draaien** in de groep **Schikken**.

## Een grafiek uit een bestand invoegen

Klik op **Invoegen > Grafiek > Uit bestand** en kies een presentatie (.pptx), een document (.docx) of een werkmap (.xlsx). Bevat het bestand één grafiek, dan wordt die ingevoegd. Bevat het er meer, dan toont een lijst waar elk staat (de dia, het blad of de alinea waarop het volgt); kies er een en klik op **OK**. Er worden ten hoogste de eerste 200 grafieken getoond; de lijst meldt als er meer zijn.

- De grafiek komt in het midden van de pagina als één stap die u ongedaan kunt maken.
- Een grafiek uit een presentatie of document komt met zijn werkmap. Kan het raster zijn getallen bevatten, dan wijzigt **Gegevens bewerken** de cellen, net als bij elke grafiek met een werkmap.
- Een grafiek uit een werkmap komt met de getallen die hij toont, niet met de cellen van de werkmap, en de statusbalk laat dat zien. Kan het raster die getallen bevatten, dan wijzigt **Gegevens bewerken** ze hier, en nooit de werkmap.
- De grafiek is een kopie. Er blijft geen koppeling met het bestand bestaan, en een latere wijziging in het bestand bereikt hem niet. Een werkmap waarnaar de grafiek verwijst met een bestandsnaam of webadres wordt nooit geopend: de grafiek behoudt de getallen die hij toont, en de statusbalk meldt dat zijn werkmap niet kon worden bewaard.
- Sommige grafieken worden alleen-lezen ingevoegd: de grafiek wordt getoond zoals hij is, zijn getallen kunnen hier niet worden gewijzigd, en de statusbalk zegt waarom (bijvoorbeeld omdat de grafiek onderdelen heeft die ongewijzigd worden bewaard, of omdat hij cellen leest die het raster niet kan volgen). De opdrachten voor de getallen zijn grijs en hun infoteksten zeggen hetzelfde.
- Een grafiek van een soort die nog niet kan worden getekend, wordt in de lijst getoond, maar als u hem kiest, komt er niets in en verschijnt er een melding.

## Uw eigen getallen invoeren

Selecteer de grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. Er opent een tabel.

- De eerste kolom bevat de woorden onder de punten (de **categorieën**), zoals de maanden.
- De eerste rij bevat de naam van elke **reeks**, dat is één reeks getallen, zoals één product.
- De overige cellen bevatten de getallen.

Klik op **Rij toevoegen** of **Kolom toevoegen** voor meer, of op **Laatste rij verwijderen** of **Laatste kolom verwijderen** voor minder. Klik op **OK**. Is een cel geen getal, dan wordt de grafiek niet gewijzigd en de statusbalk vertelt u welke rij. Een grafiek kan maximaal 200 categorieën en 24 reeksen hebben.

Bij een spreidingsdiagram bevat de eerste kolom de getallen die de punten van links naar rechts plaatsen.

Een grafiek die u hier maakt, bewaart ook een kleine werkmap (een spreadsheetbestand) in uw bestand, met dezelfde woorden en getallen, zodat een ander programma de gegevens van de grafiek kan openen. De woorden in een grafiek bevatten maximaal 256 tekens, en een regeleinde of een ander besturingsteken wordt een spatie. Een reeks zonder naam heet **Reeks1**, **Reeks2**, enzovoort. Heeft het document al het maximale aantal werkmappen dat het bewaart, dan meldt de statusbalk dat een grafiek zijn werkmap niet kon bewaren, en bewaart de grafiek zijn getallen in zichzelf.

## Het uiterlijk wijzigen

Deze opdrachten staan op het tabblad **Grafiekopmaak**. Elke opdracht is één stap die u ongedaan kunt maken, en de grafiek behoudt zijn kleuren en de rest van zijn uiterlijk.

- **Grafiektype wijzigen** zet de grafiek om in een andere soort met dezelfde getallen. Omzetten naar een koersgrafiek vraagt dat de reeksen van de grafiek in de volgorde staan die die soort vraagt; is dat niet zo, dan wordt de volgorde gemeld en blijft de grafiek ongewijzigd.
- **Grafiektitel** toont of verbergt de titel. **Grafiektitel bewerken** wijzigt de woorden ervan.
- **Legenda** is de sleutel die aangeeft welke kleur bij welke reeks hoort. Zet hem rechts, boven, links of onder, of verwijder hem.
- **Assen** toont of verbergt de regel met woorden onder de grafiek (de **categorieën**) en de regel met getallen ernaast (de **waarden**), en stelt voor elk een titel in. Een cirkeldiagram heeft geen assen.
- **Rasterlijnen** tekent lichte lijnen door de grafiek om het volgen van de getallen te vergemakkelijken. De **hoof**dlijnen staan bij de hoofdgetallen aan de zijkant, en de **hulp**lijnen staan ertussen.
- **Grafiekstijlen** kiest een van acht algemene stijlen.
- **Gegevenslabels** schrijft elk getal bij zijn kolom, punt of plak.

## Trendlijnen, foutbalken en kleuren toevoegen

Selecteer de grafiek. Naast de grafiek staan drie kleine knoppen, en dezelfde opdrachten staan op het tabblad **Grafiekopmaak**.

- **Grafiekonderdelen** (de plusknop) voegt een onderdeel van de grafiek toe of verwijdert het: de titel, labels, een tabel met de getallen, en meer. Het item **Trendlijn** tekent een lijn door de punten die laat zien waar ze naartoe gaan (lineair, exponentieel en andere soorten), en kan de vergelijking van de lijn op de grafiek schrijven. Het item **Foutbalken** tekent bij elk punt een kleine balk voor hoe ver het echte getal van het getoonde kan afwijken: een vast bedrag, een percentage, of een spreiding van de getallen.
- **Indelingen** kiest een van verschillende kant-en-klare plaatsingen van de titel, legenda en labels.
- **Kleuren** wijzigt de kleuren waarin de reeksen worden getekend. **Stijlen** (de kwastknop) kiest een algemene look.
- **Grafiekfilters** (de trechterknop) verbergt een reeks zonder zijn getallen te wissen.
- **Grafiek opmaken** opent een venster voor de look van één onderdeel: de hele grafiek, het tekengebied of één reeks. **Horizontale as opmaken** en **Verticale as opmaken** stellen het bereik, de stappen en de getalnotatie van een as in.
- **Huidige selectie** toont de onderdelen van de grafiek: het grafiekgebied, het tekengebied en elke reeks. Kies er een, en **Selectie opmaken** opent het opmaakvenster bij dat onderdeel. **Terugzetten naar stijl** haalt weg wat op het gekozen onderdeel is ingesteld en geeft terug wat de stijl van de grafiek het geeft. Voor het grafiekgebied is dat de vulling, de lijn en de tekstkleur die een look instelde (de lichte tekst van de donkere look gaat terug naar de tekstkleur van het thema). Voor het tekengebied zijn dat de vulling en de lijn. Voor een reeks is dat zijn kleur (die de keuze in Kleuren of de stijl van de grafiek hem geeft), zijn omtrek, zijn markeringen zoals de soort grafiek ze heeft, en de kleuren van zijn punten; een vloeiende lijn blijft behouden als de soort grafiek een vloeiende is. Titels, de legenda, labels, assen, rasterlijnen en de gegevens worden niet gewijzigd, en een onderdeel dat al past, verandert niet. Het is één stap die u ongedaan kunt maken.
- **Grafiekgegevens** en **Rijen en kolommen wisselen** wijzigen welke getallen de reeksen zijn en welke de categorieën.

Elke van deze opdrachten is één stap die u ongedaan kunt maken.

## Opslaan, afdrukken en pdf

- Een **.jpub**-bestand bewaart de grafiek als grafiek, zodat u hem later kunt openen en zijn getallen kunt wijzigen.
- Een **.pub**-bestand kan geen grafiek bevatten die andere programma's als grafiek openen. JeffPub slaat de grafiek op als afbeelding ervan en meldt hoeveel grafieken zo zijn opgeslagen. Bewaar een **.jpub**-kopie als u de getallen later wilt wijzigen.
- **pdf** en afdrukken tekenen de grafiek als lijnen, vormen en echte tekst, niet als afbeelding, dus hij blijft scherp op elk formaat.
