# Grafieken

<!-- keywords: grafiek, grafieken, diagram, kolomgrafiek, staafgrafiek, lijngrafiek, cirkeldiagram, donut, vlak, spreiding, grafiek invoegen, grafiekgegevens, gegevens bewerken, grafiektitel, legenda, gegevenslabels, grafiektype, grafiekopmaak, assen, astitel, rasterlijnen, grafiekstijl, trendlijn, foutbalken, grafiekkleuren, snelle indeling, grafiekonderdeel opmaken, diagram maken, gegevens grafiek, reeksen, staven, kolommen -->

Een **grafiek** zet getallen om in een beeld, zoals kolommen, een lijn of plakken van een cirkel. Dit onderwerp laat zien hoe u een grafiek op een pagina zet, hoe u er uw eigen getallen in typt en hoe u het uiterlijk ervan verandert.

## Een grafiek op een pagina zetten

1. Ga naar de pagina waar de grafiek moet komen.
2. Klik op **Invoegen > Grafiek** en kies een soort: kolom, gestapelde kolom, 100% gestapelde kolom, staaf, gestapelde staaf, lijn, lijn met markeringen, cirkel, donut, vlak, gestapeld vlak, spreiding, radar, radar met markeringen, gevulde radar, hoog-laag-slot, open-hoog-laag-slot, volume-hoog-laag-slot, volume-open-hoog-laag-slot, bel of bel met 3D-effect.

Een **koersgrafiek** toont prijzen: voor elke categorie een lijn van de hoogste tot de laagste prijs, met een klein bolletje voor de slotkoers, of, als er een openingskoers is, een balk tussen de opening en de slotkoers (licht bij een stijging, donker bij een daling). De grafiek wordt gemaakt van uw kolommen precies in de volgorde waarin ze staan, van links naar rechts, en er wordt niet gecontroleerd of de getallen op hun plaats passen. Zet ze daarom in deze volgorde: hoog, laag en slot; opening, hoog, laag en slot; volume, hoog, laag en slot; of volume, opening, hoog, laag en slot. Staan de kolommen in een andere volgorde, dan wordt de grafiek toch getekend, maar betekenen de markeringen iets anders (het bolletje voor de slotkoers komt op de derde prijskolom te staan, en de doos loopt van de eerste tot de laatste prijskolom). Bij een volume worden de volumes als kolommen op de linkeras afgelezen en de prijzen op een tweede as rechts. Past het aantal kolommen niet bij de soort, dan zegt JeffOffice hoeveel er nodig zijn en wordt er geen grafiek gemaakt.

Een **bel**-grafiek toont drie getallen per punt: hoe ver het naar rechts staat (x), hoe hoog het staat (y) en hoe groot de bel is (grootte). Selecteer in JeffCrunch de cellen met de x-waarden in de eerste kolom en daarna, voor elke reeks, een kolom met y-waarden en een kolom met groottes, zodat de kolommen na de eerste per twee komen. Een laatste overgebleven kolom is een reeks waarvan alle bellen even groot zijn. (Hetzelfde werkt in rijen.) Met alleen twee kolommen zijn alle bellen even groot. Een enkele kolom of rij wordt geweigerd met een melding, en er wordt geen grafiek gemaakt. In Write, Deck en Pub toont **Gegevens bewerken** eerst de x-getallen en daarna, naast elkaar, per reeks de y-getallen en de groottes. De grootste bel is ongeveer een kwart van de hoogte van het vlak van de grafiek, en elke andere bel wordt zo getekend dat niet de breedte, maar het oppervlak ervan evenredig is met de grootte. Een bel met grootte 0, zonder grootte of met een grootte die geen getal is, wordt niet getekend, en een negatieve bel ook niet, tenzij u negatieve bellen laat zien. Een negatieve bel die wel getoond wordt, is wit met een dunne zwarte omtrek en even groot als de grootte zonder het minteken. De assen worden zo breed gemaakt dat geen enkele bel wordt afgesneden, tenzij u ze vastzet; dan worden de bellen aan de rand van het vlak afgesneden. Het **3D-effect** schaduwt elke bel als een bal; de bellen blijven platte cirkels. Om te wijzigen hoe de bellen worden getekend, klikt u op de knop **Grafiekonderdelen** (+) en kiest u **Bellen**: **Schaal belgrootte** bepaalt hoe groot de grootste bel is, van 0 tot 300 procent (100 is de gewone grootte, en de bellen groeien langzamer dan het getal); **Negatieve bellen tonen** tekent de bellen met een negatieve grootte, en **Grootte is het oppervlak** of **Grootte is de breedte** bepaalt wat de grootte is. **Rijen en kolommen wisselen** wordt niet aangeboden voor een bellengrafiek, omdat de x-getallen, y-getallen en groottes niet van dezelfde soort zijn. Als u een grafiek in een bellengrafiek verandert, komen de punten op hun categorienummers te staan (of op 1, 2, 3 bij woorden), en krijgen ze één grootte; verandert u hem terug, dan blijven de groottes behouden. Bellengrafieken worden getekend met een deel van hun bellen als er meer zijn dan een afbeelding kan tonen; de grootste worden altijd bewaard.

Een **gestapelde** grafiek zet de reeksen op elkaar. Een **100% gestapelde** grafiek maakt elke stapel even hoog, zodat u de aandelen ziet. Een **spreidingsgrafiek** zet elk punt waar de twee getallen het aangeven.

De grafiek verschijnt met voorbeeldgetallen in het midden van de pagina, en het tabblad **Grafiekopmaak** wordt geopend. Een grafiek is een object, net als een afbeelding of een vorm: sleep hem om hem te verplaatsen, sleep een greep om het formaat te wijzigen (de grafiek wordt opnieuw getekend zodat de woorden goed passen), en draai hem met **Draaien** in de groep **Schikken**.

## Uw eigen getallen typen

Selecteer de grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. Er opent een tabel.

- De eerste kolom bevat de woorden onder de punten (de **categorieën**), zoals de maanden.
- De eerste rij bevat de naam van elke **reeks**, dat is één set getallen, zoals één product.
- De overige cellen bevatten de getallen.

Klik op **Rij toevoegen** of **Kolom toevoegen** voor meer, of op **Laatste rij verwijderen** of **Laatste kolom verwijderen** voor minder. Klik op **OK**. Is een cel geen getal, dan verandert de grafiek niet en vertelt de statusbalk u om welke rij het gaat. Een grafiek kan maximaal 200 categorieën en 24 reeksen hebben.

Bij een spreidingsgrafiek bevat de eerste kolom de getallen die de punten van links naar rechts plaatsen.

## Het uiterlijk veranderen

Deze opdrachten staan op het tabblad **Grafiekopmaak**. Elk ervan is één stap die u ongedaan kunt maken, en de grafiek behoudt zijn kleuren en de rest van zijn uiterlijk.

- **Grafiektype wijzigen** zet de grafiek om in een andere soort met dezelfde getallen. Omzetten naar een koersgrafiek vereist dat de reeksen in de volgorde staan die die soort vraagt; is dat niet zo, dan wordt de gewenste volgorde gemeld en blijft de grafiek ongewijzigd.
- **Grafiektitel** toont of verbergt de titel. **Grafiektitel bewerken** wijzigt de tekst ervan.
- **Legenda** is de sleutel die aangeeft welke kleur bij welke reeks hoort. Zet hem rechts, boven, links of onder, of verwijder hem.
- **Assen** toont of verbergt de regel met woorden onder de grafiek (de **categorieën**) en de regel met getallen ernaast (de **waarden**), en stelt voor elk een titel in. Een cirkeldiagram heeft geen assen.
- **Rasterlijnen** tekent vage lijnen over de grafiek om het oog te helpen de getallen te volgen. De **hoofd**lijnen liggen bij de hoofdgetallen aan de zijkant, en de **hulp**lijnen liggen daartussen.
- **Grafiekstijlen** kiest een van acht algemene stijlen.
- **Gegevenslabels** schrijft elk getal bij zijn kolom, punt of plak.

## Trendlijnen, foutbalken en kleuren toevoegen

Selecteer de grafiek. Naast de grafiek staan drie kleine knoppen, en dezelfde opdrachten staan op het tabblad **Grafiekopmaak**.

- **Grafiekonderdelen** (de plusknop) voegt een onderdeel van de grafiek toe of verwijdert het: de titel, labels, een tabel met de getallen en meer. Met het item **Trendlijn** tekent u een lijn door de punten die laat zien waar ze naartoe gaan (lineair, exponentieel en andere soorten), en kunt u de vergelijking van de lijn op de grafiek laten schrijven. Met het item **Foutbalken** tekent u bij elk punt een kleine balk voor hoeveel het echte getal kan afwijken van het getoonde: een vast bedrag, een percentage of een spreiding van de getallen.
- **Indelingen** kiest een van verschillende kant-en-klare plaatsingen van de titel, legenda en labels.
- **Kleuren** verandert de kleuren waarin de reeksen worden getekend. **Stijlen** (de kwastknop) kiest een algemene look.
- **Grafiekfilters** (de trechterknop) verbergt een reeks zonder de getallen ervan te verwijderen.
- **Grafiek opmaken** opent een venster voor het uiterlijk van één onderdeel: de hele grafiek, het vlak van de grafiek of één reeks. **Horizontale as opmaken** en **Verticale as opmaken** stellen het bereik, de stappen en de getalnotatie van een as in.
- **Huidige selectie** toont de onderdelen van de grafiek: het grafiekgebied, het vlak van de grafiek en elke reeks. Kies er een, dan opent **Selectie opmaken** het venster voor dat onderdeel. **Terugzetten naar stijl** haalt weg wat op het gekozen onderdeel is ingesteld en geeft terug wat de stijl van de grafiek het geeft. Voor het grafiekgebied betekent dat de vulling, de lijn en de tekstkleur die een stijl heeft gezet (de lichte tekst van de donkere stijl gaat terug naar de tekstkleur van het thema). Voor het vlak van de grafiek zijn dat de vulling en de lijn. Voor een reeks is het de kleur (die de keuze onder Kleuren of de stijl van de grafiek haar geeft), de omtrek, de markeringen zoals de soort grafiek ze heeft, en de kleuren van de punten; een vloeiende lijn blijft behouden wanneer de soort grafiek een vloeiende is. Titels, legenda, labels, assen, rasterlijnen en gegevens worden niet gewijzigd, en een onderdeel dat al overeenkomt, blijft ongewijzigd. Het is één stap van Ongedaan maken.
- **Grafiekgegevens** en **Rijen en kolommen wisselen** wijzigen welke getallen de reeksen zijn en welke de categorieën.

Elk van deze opdrachten is één stap die u ongedaan kunt maken.

## Opslaan, afdrukken en pdf

- Een **.jpub**-bestand bewaart de grafiek als grafiek, zodat u hem later kunt openen en zijn getallen kunt wijzigen.
- Een **.pub**-bestand kan geen grafiek bewaren die andere programma's als grafiek openen. JeffPub slaat de grafiek op als afbeelding ervan en meldt hoeveel grafieken zo zijn opgeslagen. Bewaar een **.jpub**-kopie als u de getallen later wilt wijzigen.
- **pdf** en afdrukken tekenen de grafiek als lijnen, vormen en echte tekst, niet als afbeelding, zodat hij op elk formaat scherp blijft.
