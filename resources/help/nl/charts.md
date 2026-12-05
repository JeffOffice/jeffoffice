# Grafieken
<!-- keywords: grafiek, grafieken, diagram, kolomgrafiek, staafdiagram, lijngrafiek, cirkeldiagram, donut, gebied, spreidingsdiagram, grafiek invoegen, grafiek uit bestand, grafiek binnenhalen, grafiekgegevens, gegevens bewerken, grafiektitel, legenda, gegevenslabels, grafiektype, grafiekopmaak, assen, astitel, rasterlijnen, grafiekstijl, trendlijn, foutbalken, grafiekkleuren, snelle indeling, onderdeel van grafiek opmaken -->

Een **grafiek** zet getallen om in een beeld, zoals kolommen, een lijn of plakken van een cirkel. Dit onderwerp laat zien hoe u een grafiek op een pagina zet, hoe u de getallen invoert en hoe u de weergave wijzigt.

## Een grafiek op een pagina zetten

1. Ga naar de pagina waar de grafiek moet komen.
2. Klik op **Invoegen > Grafiek** en kies een soort: kolom, gestapelde kolom, 100% gestapelde kolom, balk, gestapelde balk, lijn, lijn met markeringen, cirkel, donut, gebied, gestapeld gebied, spreiding, radar, radar met markeringen, gevulde radar, hoog-laag-slot, open-hoog-laag-slot, volume-hoog-laag-slot, volume-open-hoog-laag-slot, bel, of bel met 3D-effect.

Een **aandelengrafiek** toont koersen: voor elke categorie een lijn van de hoogste tot de laagste koers, met een klein bolletje voor de slotkoers, of, als er een openingskoers is, een balk tussen de openings- en de slotkoers (licht bij een stijging, donker bij een daling). De grafiek wordt gemaakt van uw kolommen precies zoals ze staan, van links naar rechts, en er wordt niet gecontroleerd of de getallen bij hun plaats passen. Zet ze daarom in deze volgorde: hoog, laag en slot; open, hoog, laag en slot; volume, hoog, laag en slot; of volume, open, hoog, laag en slot. Staan de kolommen in een andere volgorde, dan wordt de grafiek toch getekend, maar betekenen de markeringen iets anders (het bolletje voor de slotkoers komt op de derde prijskolom, en de balk loopt van de eerste tot de laatste prijskolom). Bij een volume worden de volumes op de linker-as afgelezen en de koersen op een tweede as rechts. Past het aantal kolommen niet bij de soort, dan zegt JeffOffice hoeveel er nodig zijn en wordt er geen grafiek gemaakt.

Een **bellengrafiek** toont drie getallen per punt: hoe ver het naar rechts staat (x), hoe hoog het staat (y) en hoe groot de bel is (grootte). Selecteer in JeffCrunch de cellen met de x-waarden in de eerste kolom en daarna, voor elke reeks, een kolom met y-waarden en een kolom met groottes, zodat de kolommen na de eerste per twee komen. Een laatste kolom die overblijft, is een reeks waarvan alle bellen even groot zijn (hetzelfde werkt, gedraaid, ook met rijen). Met alleen twee kolommen is elke bel even groot. Eén kolom of rij wordt geweigerd met een melding, en er wordt geen grafiek gemaakt. In Write, Deck en Pub staat onder **Gegevens bewerken** eerst de lijst met x-getallen en daarnaast, naast elkaar, de y-getallen en de groottes van elke reeks. De grootste bel is ongeveer een kwart van de hoogte van het vlak van de grafiek, en elke andere bel is zo getekend dat zijn oppervlak, niet zijn breedte, in verhouding staat tot zijn grootte. Een bel met grootte 0, zonder grootte, of met een grootte die geen getal is, wordt niet getekend, en een negatieve bel ook niet, tenzij u negatieve bellen laat zien; een negatieve bel die wel wordt getoond is wit met een dunne zwarte omtrek en even groot als zijn grootte zonder minteken. De assen worden zo breed gemaakt dat geen enkele bel wordt afgesneden, tenzij u ze vastzet; dan worden de bellen bij de rand van het vlak afgesneden. Het **3D-effect** geeft elke bel een schaduw als een bal; de bellen blijven platte cirkels. Om de weergave van de bellen te wijzigen, klikt u op de knop **Grafiekelementen** (+) en kiest u **Bellen**: **Schaal belgrootte** bepaalt hoe groot de grootste bel is, van 0 tot 300 procent (100 is de gebruikelijke grootte, en de bellen groeien langzamer dan het getal), **Negatieve bellen tonen** tekent de bellen met een negatieve grootte, en **Grootte is het oppervlak** of **Grootte is de breedte** bepaalt wat de grootte betekent. **Rijen en kolommen wisselen** wordt bij een bellengrafiek niet aangeboden, omdat de x-getallen, y-getallen en groottes niet van dezelfde soort zijn. Als u een grafiek in een bellengrafiek verandert, worden de punten gezet op hun categorienummers (of 1, 2, 3 bij woorden) en krijgen ze één grootte; als u terugwisselt, blijven de groottes behouden. Bellengrafieken worden getekend met een deel van de bellen als er meer zijn dan een afbeelding kan tonen; de grootste worden altijd bewaard.

Een **gestapelde** grafiek stapelt de reeksen op elkaar. Een **100% gestapelde** grafiek maakt elke stapel even hoog, zodat u aandelen ziet. Een **spreidingsdiagram** zet elk punt waar de twee getallen het aangeven.

De grafiek komt in met voorbeeldgetallen, in het midden van de pagina, en het tabblad **Grafiekopmaak** wordt geopend. Een grafiek is een object zoals een afbeelding of een vorm: sleep het om het te verplaatsen, sleep een greep om de grootte te wijzigen (de grafiek wordt opnieuw getekend zodat de woorden goed passen), en draai hem met **Draaien** in de groep **Schikken**.

## Een grafiek uit een bestand binnenhalen

Klik op **Invoegen > Grafiek > Uit bestand** en kies een presentatie (.pptx), een document (.docx) of een werkmap (.xlsx). Bevat het bestand één grafiek, dan wordt die ingevoegd. Bevat het er meer, dan toont een lijst waar elke grafiek staat (de dia, het blad of de alinea waarop hij volgt). Kies er één en klik op **OK**. Er worden ten hoogste de eerste 200 grafieken getoond, en de lijst zegt wanneer er meer zijn.

- De grafiek komt in het midden van de pagina als één stap die ongedaan kan worden gemaakt.
- Een grafiek uit een presentatie of een document komt met zijn werkmap. Als het raster zijn getallen kan bevatten, past **Gegevens bewerken** de cellen aan, net als bij elke grafiek die een werkmap heeft.
- Een grafiek uit een werkmap komt met de getallen die hij toont, niet met de cellen van de werkmap; de statusbalk laat dat zien. Als het raster die getallen kan bevatten, wijzigt **Gegevens bewerken** ze hier, en nooit de werkmap.
- De grafiek is een kopie. Er blijft geen koppeling met het bestand bestaan, en een latere wijziging in het bestand komt er niet in terecht. Een werkmap waarnaar de grafiek verwijst met een bestandsnaam of webadres wordt nooit geopend: de grafiek houdt de getallen die hij toont, en de statusbalk zegt dat de werkmap niet kon worden bewaard.
- Sommige grafieken komen alleen-lezen binnen: de grafiek wordt getoond zoals hij is, de getallen kunnen hier niet worden gewijzigd, en de statusbalk zegt waarom (bijvoorbeeld omdat de grafiek onderdelen heeft die ongewijzigd blijven, of omdat hij cellen leest die het raster niet kan volgen). De opdrachten voor de getallen zijn grijs, en hun infovensters zeggen hetzelfde.
- Een grafiek van een soort die nog niet kan worden getekend, wordt in de lijst getoond, maar als u hem kiest, wordt er niets ingevoegd, en een melding zegt dat.

## Uw eigen getallen invoeren

Selecteer de grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. Er opent een tabel.

- De eerste kolom bevat de woorden onder de punten (de **categorieën**), zoals de maanden.
- De eerste rij bevat de naam van elke **reeks**, dat is één set getallen, zoals één product.
- De overige cellen bevatten de getallen.

Klik op **Rij toevoegen** of **Kolom toevoegen** voor meer, of op **Laatste rij verwijderen** of **Laatste kolom verwijderen** voor minder. Klik op **OK**. Is een cel geen getal, dan wordt de grafiek niet gewijzigd en zegt de statusbalk in welke rij het probleem zit. Een grafiek kan maximaal 200 categorieën en 24 reeksen hebben.

Voor een spreidingsdiagram bevat de eerste kolom de getallen die de punten van links naar rechts plaatsen.

## Grafieken met een werkmap: formules toegestaan

Een grafiek die een werkmap achter zich heeft (een hier gemaakte, of een die met zijn werkmap kwam), opent die werkmap als blad wanneer u op **Grafiekopmaak > Gegevens bewerken** klikt. Typ in elke cel, gebruik de formulebalk boven de cellen, en gebruik de tabbladen als de werkmap meer dan één blad heeft. Een getal dat de grafiek leest, mag een formule zijn, zoals `=SOM(B2:B5)`, of een verwijzing naar een cel op een ander blad van dezelfde werkmap. Klik op **Gereed**, dan toont de grafiek wat de cellen nu bevatten. De werkmap met zijn formules en de getallen van de grafiek gaan samen als één stap die ongedaan kan worden gemaakt. **Annuleren** of **Esc** wijzigt niets.

Het blad opent nooit een ander bestand en haalt nooit iets van het web. Een zeer grote werkmap wordt niet als blad geopend. Als u een rij of kolom toevoegt boven of binnen de cellen die de grafiek leest, volgt de grafiek ze. Als u een blad toevoegt, verwijdert, hernoemt of verplaatst, of de cellen die de grafiek leest wegneemt, zegt het blad dat, en **Gereed** wacht tot u dat ongedaan maakt.

De cellen die de grafiek leest, zijn in kleur gemarkeerd, en een lijn over de cellen noemt ze. Om een reeks aan een hier gemaakte grafiek toe te voegen, vult u de kolom direct rechts van de laatste reeks, met de naam bovenaan en een getal eronder. Om een punt toe te voegen, vult u de rij direct onder het laatste punt. Kies **Gereed** en de grafiek neemt het over. Om de laatste reeks of het laatste punt weg te halen, maakt u de kolom of rij leeg. Een gat, een lege kolom of rij ertussen, wordt niet overgenomen, en een lege cel of een fout zoals #DEEL/0! is een gat in de grafiek.

**Gegevensbron selecteren** en **Rijen en kolommen wisselen** blijven beschikbaar voor een hier gemaakte grafiek zolang de cellen op deze manier naast elkaar staan. Ze maken de werkmap opnieuw op basis van de getallen die de grafiek bevat, zodat een formule zijn resultaat wordt (Ongedaan maken herstelt de formule). Haalt u de cellen uit elkaar, bijvoorbeeld door een kolom tussen twee reeksen te zetten, dan zegt **Gereed* dat eerst en laat u terugkeren. Een reeks die u met het grafiekfilter hebt verborgen, blijft verborgen wanneer u de gegevens bewerkt, en het blad toont al zijn cellen.

Een hier gemaakte grafiek bewaart ook een kleine werkmap (een spreadsheetbestand) binnen uw bestand, met dezelfde woorden en getallen, zodat een ander programma de gegevens van de grafiek kan openen. De woorden in een grafiek bewaren ten hoogste 256 tekens, en een regeleinde of een ander besturingsteken wordt een spatie. Een reeks zonder naam heet **Reeks1**, **Reeks2**, enzovoort. Heeft het document al het maximale aantal werkmappen dat het bewaart, dan zegt de statusbalk dat een grafiek zijn werkmap niet kon bewaren, en houdt de grafiek zijn getallen in zichzelf.

## De weergave wijzigen

Deze opdrachten staan op het tabblad **Grafiekopmaak**. Elk is één stap die ongedaan kan worden gemaakt, en de grafiek behoudt zijn kleuren en de rest van zijn weergave.

- **Grafiektype wijzigen** zet de grafiek om naar een andere soort met dezelfde getallen. Bij een wijziging naar een aandelensoort moeten de reeksen van de grafiek in de volgorde staan die die soort vraagt; is dat niet zo, dan zegt de grafiek welke volgorde nodig is en blijft hij ongewijzigd.
- **Grafiektitel** toont of verbergt de titel. **Grafiektitel bewerken** wijzigt de woorden.
- **Legenda** is de sleutel die aangeeft welke kleur bij welke reeks hoort. Zet hem rechts, boven, links of onder, of haal hem weg.
- **Assen** toont of verbergt de regel met woorden onder de grafiek (de **categorieën**) en de regel met getallen ernaast (de **waarden**), en stelt voor elk een titel in. Een cirkeldiagram heeft geen assen.
- **Rasterlijnen** tekent lichte lijnen over de grafiek om uw oog de getallen te laten volgen. De **hoofd**lijnen staan bij de hoofdgetallen aan de zijkant, en de **hulp**lijnen staan ertussen.
- **Grafiekstijlen** kiest een van acht algemene stijlen.
- **Gegevenslabels** schrijft elk getal bij zijn kolom, punt of plak.

## Trendlijnen, foutbalken en kleuren toevoegen

Selecteer de grafiek. Naast de grafiek staan drie kleine knoppen, en dezelfde opdrachten staan op het tabblad **Grafiekopmaak**.

- **Grafiekonderdelen** (de plusknop) voegt een deel van de grafiek toe of haalt het weg: de titel, labels, een tabel met de getallen, en meer. Het item **Trendlijn** tekent een lijn door de punten die laat zien waar ze naartoe gaan (lineair, exponentieel en andere soorten), en kan de vergelijking van de lijn op de grafiek schrijven. Het item **Foutbalken** tekent bij elk punt een kleine balk voor hoeveel het echte getal kan afwijken van het getal dat wordt getoond: een vast bedrag, een percentage, of een spreiding van de getallen.
- **Indelingen** kiest een van verschillende kant-en-klare plaatsingen van de titel, legenda en labels.
- **Kleuren** wijzigt de kleuren waarin de reeksen worden getekend. **Stijlen** (de kwastknop) kiest een algemene look.
- **Grafiekfilters** (de trechterknop) verbergt een reeks zonder zijn getallen te verwijderen.
- **Grafiek opmaken** opent een venster voor de look van één onderdeel: de hele grafiek, het tekengebied of één reeks. **Horizontale as opmaken** en **Verticale as opmaken** stellen het bereik, de stappen en de getalnotatie van een as in.
- **Huidige selectie** toont de onderdelen van de grafiek: het grafiekgebied, het tekengebied en elke reeks. Kies er één, en **Selectie opmaken** opent het opmaakvenster bij dat onderdeel. **Overnemen van stijl** haalt weg wat op het gekozen onderdeel is ingesteld en geeft terug wat de stijl van de grafiek het geeft. Voor het grafiekgebied is dat de vulling, de lijn en de tekstkleur die een look instelde (de lichte tekst van de donkere look gaat terug naar de tekstkleur van het thema). Voor het tekengebied zijn dat de vulling en de lijn. Voor een reeks is dat de kleur (die de keuze Kleuren of de stijl van de grafiek geeft), de omtrek, de markeringen zoals de soort grafiek die heeft, en de kleuren van de punten; een vloeiende lijn blijft vloeiend als de soort grafiek dat is. Titels, de legenda, labels, assen, rasterlijnen en de gegevens veranderen niet, en een onderdeel dat al past, blijft ongewijzigd. Het is één stap van Ongedaan maken.
- **Grafiekgegevens** en **Rijen en kolommen wisselen** wijzigen welke getallen de reeksen zijn en welke de categorieën.

Elk van deze is één stap die ongedaan kan worden gemaakt.

## Opslaan, afdrukken en pdf

- Een **.jpub**-bestand bewaart de grafiek als grafiek, zodat u hem later kunt openen en zijn getallen kunt wijzigen.
- Een **.pub**-bestand kan geen grafiek bewaren die andere programma's als grafiek openen. JeffPub slaat de grafiek op als afbeelding ervan, en laat u weten hoeveel grafieken zo zijn opgeslagen. Bewaar een **.jpub**-kopie als u de getallen later wilt wijzigen.
- **Pdf** en afdrukken tekenen de grafiek als lijnen, vormen en echte tekst, niet als afbeelding, zodat hij op elk formaat scherp blijft.
