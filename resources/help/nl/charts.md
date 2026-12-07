# Grafieken

<!-- keywords: grafiek, grafieken, diagram, kolomgrafiek, staafgrafiek, lijngrafiek, cirkeldiagram, donut, gebied, spreidingsdiagram, grafiek invoegen, grafiek uit bestand, grafiek importeren, grafiekgegevens, gegevens bewerken, grafiektitel, legenda, gegevenslabels, grafiektype, grafiekopmaak, assen, astitel, rasterlijnen, grafiekstijl, trendlijn, foutbalken, grafiekkleuren, snelle indeling, grafiekonderdeel opmaken -->

Een **grafiek** zet getallen om in een beeld, zoals kolommen, een lijn of stukken van een cirkel. Dit onderwerp laat zien hoe u een grafiek op een pagina plaatst, hoe u de getallen invoert en hoe u het uiterlijk wijzigt.

## Een grafiek op een pagina plaatsen

1. Ga naar de pagina waar de grafiek moet komen.
2. Klik op **Invoegen > Grafiek** en kies een soort: kolom, gestapelde kolom, 100% gestapelde kolom, staaf, gestapelde staaf, lijn, lijn met markeringen, cirkel, donut, gebied, gestapeld gebied, spreiding, radar, radar met markeringen, gevulde radar, hoog-laag-slot, open-hoog-laag-slot, volume-hoog-laag-slot, volume-open-hoog-laag-slot, bel of bel met 3D-effect.

Een **koersgrafiek** toont prijzen: voor elke categorie een lijn van de hoogste tot de laagste prijs, met een klein bolletje voor de slotkoers, of, wanneer er een openingskoers is, een balk tussen de opening en de slotkoers (licht bij een stijging, donker bij een daling). De grafiek wordt gemaakt van uw kolommen precies zoals ze staan, van links naar rechts, en er wordt niet gecontroleerd of de getallen op hun plek passen. Zet ze daarom in deze volgorde: hoog, laag en slot; open, hoog, laag en slot; volume, hoog, laag en slot; of volume, open, hoog, laag en slot. Staan de kolommen in een andere volgorde, dan wordt de grafiek toch getekend, maar betekenen de markeringen iets anders (het bolletje voor de slotkoers komt op de derde prijskolom, en de balk loopt van de eerste tot de laatste prijskolom). Bij een volume worden de volumes als kolommen op de linker-as afgelezen en de prijzen op een tweede as rechts. Past het aantal kolommen niet bij de soort, dan zegt JeffOffice hoeveel er nodig zijn en wordt er geen grafiek gemaakt.

Een **bellengrafiek** toont drie getallen per punt: hoe ver het naar rechts ligt (x), hoe hoog het ligt (y) en hoe groot de bel is (grootte). In JeffCrunch selecteert u de cellen met de x-waarden in de eerste kolom en daarna, voor elke reeks, een kolom met y-waarden en een kolom met groottes, zodat de kolommen na de eerste per twee komen. Een laatste losse kolom is een reeks waarvan alle bellen even groot zijn (hetzelfde werkt, gedraaid, ook in rijen). Met alleen twee kolommen is elke bel even groot. Een enkele kolom of rij wordt geweigerd met een melding, en er wordt geen grafiek gemaakt. In Write, Deck en Pub toont **Gegevens bewerken** eerst de x-getallen en daarna, naast elkaar, de y-getallen en de groottes van elke reeks. De grootste bel is ongeveer een kwart van de hoogte van het diagramvlak, en elke andere bel wordt zo getekend dat haar oppervlak, niet haar breedte, evenredig is aan de grootte. Een bel met grootte 0, zonder grootte of met een grootte die geen getal is, wordt niet getekend, en een negatieve bel ook niet, tenzij u negatieve bellen laat zien. Een negatieve bel die wel wordt getoond, is wit met een dunne zwarte omtrek en even groot als zijn grootte zonder het minteken. De assen worden zo breed gemaakt dat geen enkele bel wordt afgesneden, tenzij u ze vastzet; dan worden de bellen aan de rand van het diagramvlak afgesneden. Het **3D-effect** schaduwt elke bel als een bal; de bellen blijven platte cirkels. Om te wijzigen hoe de bellen worden getekend, klikt u op de knop **Grafiekelementen** (+) en kiest u **Bellen**: **Schaal belgrootte** bepaalt hoe groot de grootste bel is, van 0 tot 300 procent (100 is de gebruikelijke grootte; de bellen groeien langzamer dan het getal), **Negatieve bellen tonen** tekent de bellen met een negatieve grootte, en **Grootte is het oppervlak** of **Grootte is de breedte** bepaalt wat de grootte betekent. **Rijen en kolommen wisselen** wordt bij een bellengrafiek niet aangeboden, omdat de x-getallen, y-getallen en groottes niet dezelfde soort getallen zijn. Verandert u een grafiek in een bellengrafiek, dan krijgen de punten hun categorienummers (of 1, 2, 3 bij woorden) en één grootte; als u terugschakelt, blijven de groottes behouden. Bellengrafieken worden getekend met een deel van hun bellen wanneer er meer zijn dan een afbeelding kan tonen; de grootste worden altijd behouden.

Een **gestapelde** grafiek stapelt de reeksen op elkaar. Een **100% gestapelde** grafiek maakt elke stapel even hoog, zodat u aandelen ziet. Een **spreidingsdiagram** zet elk punt waar de twee getallen het aangeven.

De grafiek verschijnt met voorbeeldgetallen in het midden van de pagina en het tabblad **Grafiekopmaak** wordt geopend. Een grafiek is een object, zoals een afbeelding of een vorm: sleep hem om hem te verplaatsen, sleep een greep om het formaat te wijzigen (de grafiek wordt opnieuw getekend zodat de woorden in de juiste vorm blijven), en draai hem met **Draaien** in de groep **Schikken**.

## Een grafiek uit een bestand halen

Klik op **Invoegen > Grafiek > Uit bestand** en kies een presentatie (.pptx), een document (.docx) of een werkmap (.xlsx). Bevat het bestand één grafiek, dan wordt die ingevoegd. Bevat het er meer, dan toont een lijst waar elke grafiek staat (de dia, het blad of de alinea waarop hij volgt). Kies er een en klik op **OK**. Er worden ten hoogste de eerste 200 grafieken getoond; de lijst zegt wanneer er meer zijn.

- De grafiek wordt in het midden van de pagina ingevoegd als één stap die ongedaan kan worden gemaakt.
- Een grafiek uit een presentatie of document komt met zijn werkmap mee. Als het raster zijn getallen kan bevatten, wijzigt **Gegevens bewerken** de cellen, net als bij elke grafiek met een werkmap.
- Een grafiek uit een werkmap komt met de getallen die hij toont, niet met de cellen van de werkmap, en de statusbalk meldt dat. Als het raster die getallen kan bevatten, wijzigt **Gegevens bewerken** ze hier, en nooit de werkmap.
- De grafiek is een kopie. Er wordt geen koppeling met het bestand bewaard en een latere wijziging in het bestand komt er niet in terecht. Een werkmap die de grafiek met een bestandsnaam of webadres noemt, wordt nooit geopend: de grafiek behoudt de getallen die hij toont en de statusbalk meldt dat zijn werkmap niet kon worden bewaard.
- Sommige grafieken komen alleen-lezen binnen: de grafiek wordt getoond zoals hij is, zijn getallen kunnen hier niet worden gewijzigd, en de statusbalk zegt waarom (bijvoorbeeld omdat de grafiek onderdelen heeft die ongewijzigd worden bewaard, of omdat hij cellen leest die het raster niet kan volgen). De opdrachten voor zijn getallen zijn dan grijs, en hun info zegt hetzelfde.
- Een grafiek van een soort die nog niet kan worden getekend, wordt in de lijst getoond, maar kiezen ervan voegt niets toe, en er verschijnt een melding.

## Uw eigen getallen invoeren

Selecteer de grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. Er opent een tabel.

- De eerste kolom bevat de woorden onder de punten (de **categorieën**), zoals de maanden.
- De eerste rij bevat de naam van elke **reeks**, dat is één reeks getallen, zoals één product.
- De overige cellen bevatten de getallen.

Klik op **Rij toevoegen** of **Kolom toevoegen** voor meer, of op **Laatste rij verwijderen** of **Laatste kolom verwijderen** voor minder. Klik op **OK**. Is een cel geen getal, dan wordt de grafiek niet gewijzigd en de statusbalk vertelt u in welke rij. Een grafiek kan tot 200 categorieën en 24 reeksen hebben.

Bij een spreidingsdiagram bevat de eerste kolom de getallen die de punten van links naar rechts plaatsen.

## Grafieken met een werkmap: formules toegestaan

Een grafiek die een werkmap achter zich heeft (een hier gemaakte, of een die met zijn werkmap is meegekomen), opent die werkmap als blad wanneer u op **Grafiekopmaak > Gegevens bewerken** klikt. Typ in elke cel, gebruik de formulebalk boven de cellen, en gebruik de tabbladen als de werkmap meer dan één blad heeft. Een getal dat de grafiek leest, mag een formule zijn, zoals `=SOM(B2:B5)`, of een verwijzing naar een cel op een ander blad van dezelfde werkmap. Klik op **Gereed** en de grafiek toont wat de cellen nu bevatten. De werkmap, met zijn formules, en de getallen van de grafiek gaan samen als één stap die ongedaan kan worden gemaakt. **Annuleren** of **Esc** wijzigt niets.

Het blad opent nooit een ander bestand en haalt nooit iets van het web. Een zeer grote werkmap wordt niet als blad geopend. Voegt u een rij of kolom toe boven of binnen de cellen die de grafiek leest, dan volgt de grafiek ze. Als u een blad toevoegt, verwijdert, hernoemt of verplaatst, of de cellen die de grafiek leest wegneemt, meldt het blad dat, en **Gereed** wacht tot u dat ongedaan maakt.

De cellen die de grafiek leest, zijn in kleur gemarkeerd, en een lijn over de cellen noemt ze. Wilt u een reeks aan een hier gemaakte grafiek toevoegen, vul dan de kolom direct rechts van de laatste reeks, met de naam bovenaan en een getal eronder. Wilt u een punt toevoegen, vul dan de rij direct onder het laatste punt. Kies **Gereed** en de grafiek neemt het over. Wilt u de laatste reeks of het laatste punt verwijderen, maak dan de kolom of rij leeg. Een lege kolom of rij tussen andere in wordt niet overgenomen, en een lege cel of een fout zoals #DEEL/0! is een gat in de grafiek.

**Gegevens selecteren** en **Rijen en kolommen wisselen** blijven beschikbaar voor een hier gemaakte grafiek zolang de cellen zo naast elkaar staan. Ze maken de werkmap opnieuw op basis van de getallen die de grafiek bevat, zodat een formule wordt vervangen door zijn resultaat (Ongedaan maken herstelt de formule). Haalt u de cellen uit elkaar, bijvoorbeeld door een kolom tussen twee reeksen te zetten, dan zegt **Gereed** dat eerst en laat u terugkeren. Een reeks die u met het grafiekfilter hebt verborgen, blijft verborgen wanneer u de gegevens bewerkt, en het blad toont al zijn cellen.

Een hier gemaakte grafiek bewaart ook een kleine werkmap (een spreadsheetbestand) in uw bestand, met dezelfde woorden en getallen, zodat een ander programma de gegevens van de grafiek kan openen. De woorden in een grafiek bewaren ten hoogste 256 tekens, en een regeleinde of een ander besturingsteken wordt een spatie. Kiest u **Gereed** in het blad van de gegevens van een grafiek en is een naam of woord dat de grafiek leest langer dan dat of heeft het een regeleinde, dan meldt een notitie dat en dat de grafiek het als één regel toont; de cellen behouden wat u typte, en opnieuw kiezen van **Gereed** gaat door. Een reeks zonder naam heet **Reeks1**, **Reeks2**, enzovoort. Heeft het document al het maximale aantal werkmappen dat het bewaart, dan zegt de statusbalk dat een grafiek zijn werkmap niet kon bewaren, en houdt de grafiek zijn getallen in zichzelf.

## Het uiterlijk wijzigen

Deze opdrachten staan op het tabblad **Grafiekopmaak**. Elk is een enkele stap die ongedaan kan worden gemaakt, en de grafiek behoudt zijn kleuren en de rest van zijn uiterlijk.

- **Grafiektype wijzigen** zet de grafiek om in een andere soort met dezelfde getallen. Bij omzetting naar een koersgrafiek moeten de reeksen in de volgorde staan die die soort vraagt; is dat niet zo, dan zegt de grafiek welke volgorde nodig is en blijft de grafiek ongewijzigd.
- **Grafiektitel** toont of verbergt de titel. **Grafiektitel bewerken** wijzigt de woorden.
- **Legenda** is de sleutel die zegt welke kleur bij welke reeks hoort. Zet hem rechts, boven, links of onder, of verwijder hem.
- **Assen** toont of verbergt de regel met woorden onder de grafiek (de **categorieën**) en de regel met getallen ernaast (de **waarden**), en stelt een titel voor elk in. Een cirkeldiagram heeft geen assen.
- **Rasterlijnen** trekt lichte lijnen over de grafiek, zodat u de getallen makkelijker volgt. De **hoofd**lijnen staan bij de hoofdgetallen aan de zijkant, de **hulp**lijnen daartussen.
- **Grafiekstijlen** kiest een van acht algemene stijlen.
- **Gegevenslabels** schrijft elk getal bij zijn kolom, punt of stuk.

## Trendlijnen, foutbalken en kleuren toevoegen

Selecteer de grafiek. Naast hem staan drie kleine knoppen, en dezelfde opdrachten staan op het tabblad **Grafiekopmaak**.

- **Grafiekonderdelen** (de plusknop) voegt een onderdeel van de grafiek toe of verwijdert het: de titel, labels, een tabel met de getallen en meer. Het item **Trendlijn** tekent een lijn door de punten die aangeeft waar ze naartoe gaan (lineair, exponentieel en andere soorten) en kan de vergelijking van de lijn op de grafiek schrijven. Het item **Foutbalken** tekent bij elk punt een kleine balk voor hoeveel het ware getal van het weergegeven getal kan afwijken: een vast bedrag, een percentage of een spreiding van de getallen.
- **Indelingen** kiest een van verschillende kant-en-klare plaatsingen van titel, legenda en labels.
- **Kleuren** wijzigt de kleuren waarin de reeksen worden getekend. **Stijlen** (de kwastknop) kiest een algemene uitstraling.
- **Grafiekfilters** (de trechterknop) verbergt een reeks zonder zijn getallen te verwijderen.
- **Grafiek opmaken** opent een venster voor het uiterlijk van één onderdeel: de hele grafiek, het diagramvlak of één reeks. **Horizontale as opmaken** en **Verticale as opmaken** stellen het bereik, de stappen en de getalnotatie van een as in.
- **Huidige selectie** toont de onderdelen van de grafiek: het grafiekgebied, het diagramvlak en elke reeks. Kies er een, dan opent **Selectie opmaken** het venster voor dat onderdeel. **Terugzetten naar stijl** haalt weg wat op het gekozen onderdeel was ingesteld en geeft terug wat de stijl van de grafiek het geeft. Voor het grafiekgebied gaat het om de opvulling, de lijn en de tekstkleur die een uitstraling heeft gezet (de lichte tekst van de donkere uitstraling krijgt weer de tekstkleur van het thema). Voor het diagramvlak gaat het om de opvulling en de lijn. Voor een reeks gaat het om de kleur (die de keuze in Kleuren of de stijl hem geeft), de omtrek, de markeringen zoals de soort grafiek ze heeft, en de kleuren van zijn punten; een vloeiende lijn blijft vloeiend als de soort grafiek dat is. Titels, de legenda, labels, assen, rasterlijnen en de getallen blijven ongewijzigd, en er gebeurt niets bij een onderdeel dat al past. Het is één stap van Ongedaan maken.
- **Grafiekgegevens** en **Rijen en kolommen wisselen** wijzigen welke getallen de reeksen zijn en welke de categorieën.

Elk van deze is één stap die ongedaan kan worden gemaakt.

## Opslaan, afdrukken en pdf

- Een **.jpub**-bestand bewaart de grafiek als grafiek, zodat u hem later kunt openen en zijn getallen kunt wijzigen.
- Een **.pub**-bestand kan geen grafiek bevatten die andere programma's als grafiek openen. JeffPub bewaart de grafiek als afbeelding ervan en meldt hoeveel grafieken zo zijn opgeslagen. Bewaar een **.jpub**-kopie als u de getallen later wilt wijzigen.
- **pdf** en afdrukken tekenen de grafiek als lijnen, vormen en echte tekst, geen afbeelding, zodat hij op elk formaat scherp blijft.
