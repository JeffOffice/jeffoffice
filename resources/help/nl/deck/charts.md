# Grafieken
<!-- keywords: grafiek, grafieken, diagram, kolomgrafiek, staafgrafiek, lijngrafiek, cirkeldiagram, donut, vlak, spreiding, grafiek invoegen, grafiek uit bestand, grafiek ophalen, grafiekgegevens, gegevens bewerken, grafiektitel, legenda, gegevenslabels, grafiektype, grafiekopmaak, assen, astitel, rasterlijnen, grafiekstijl, grafiekonderdelen, indelingen, kleuren, stijlen, reeksen omwisselen, rijen en kolommen omwisselen, as opmaken, foutbalken, trendlijn, grafiekfilters, grafiekelementen -->

Een **grafiek** zet getallen om in een beeld, zoals kolommen, een lijn of stukken van een cirkel. Dit onderwerp laat zien hoe u een grafiek op een dia plaatst, hoe u de getallen invoert en hoe u de weergave wijzigt.

## Een grafiek op een dia plaatsen

1. Ga naar de dia waarop de grafiek moet komen.
2. Klik op **Invoegen > Grafiek** en kies een soort: kolom, gestapelde kolom, 100% gestapelde kolom, staaf, gestapelde staaf, lijn, lijn met markeringen, cirkel, donut, vlak, gestapeld vlak, spreiding, radar, radar met markeringen, gevulde radar, hoog-laag-slot, open-hoog-laag-slot, volume-hoog-laag-slot, volume-open-hoog-laag-slot, bel of bel met 3D-effect.

Een **voorraadgrafiek** toont koersen: voor elke categorie een lijn van de hoogste tot de laagste koers, met een klein bolletje voor de slotkoers, of, als er een openingskoers is, een balk tussen de opening en de slotkoers (licht bij een stijging, donker bij een daling). De grafiek wordt gemaakt van uw kolommen precies zoals ze staan, van links naar rechts, en niets controleert of de getallen bij hun plaats passen. Zet ze dus in deze volgorde: hoog, laag en slot; opening, hoog, laag en slot; volume, hoog, laag en slot; of volume, opening, hoog, laag en slot. Staan de kolommen in een andere volgorde, dan wordt de grafiek wel getekend, maar betekenen de markeringen iets anders (het bolletje voor de slotkoers komt op de derde prijskolom, en de doos loopt van de eerste tot de laatste prijskolom). Bij een volume worden de volumes op de linkeras afgelezen en de koersen op een tweede as aan de rechterkant. Past het aantal kolommen niet bij de soort, dan zegt JeffOffice hoeveel er nodig zijn en wordt er geen grafiek gemaakt.

Een **bellendiagram** toont drie getallen per punt: hoe ver het naar rechts staat (x), hoe hoog het staat (y) en hoe groot de bel is (grootte). Selecteer in JeffCrunch de cellen met de x-waarden in de eerste kolom en daarna, voor elke reeks, een kolom y-waarden en een kolom groottes, zodat de kolommen na de eerste steeds in paren komen. Een laatste kolom die overblijft, is een reeks waarvan alle bellen even groot zijn (hetzelfde werkt, gedraaid, ook met rijen). Met alleen twee kolommen zijn alle bellen even groot. Een enkele kolom of rij wordt geweigerd met een melding, en er wordt geen grafiek gemaakt. In Write, Deck en Pub toont **Gegevens bewerken** eerst de x-getallen en daarnaast, naast elkaar, de y-getallen en de groottes van elke reeks. De grootste bel is ongeveer een kwart van de hoogte van het vlak van de grafiek, en elke andere bel wordt zo getekend dat haar oppervlak, niet haar breedte, in verhouding staat tot haar grootte. Een bel met grootte 0, zonder grootte of met een grootte die geen getal is, wordt niet getekend, en een negatieve bel ook niet, tenzij u negatieve bellen laat zien. Een negatieve bel die wel zichtbaar is, is wit met een dunne zwarte omtrek en net zo groot als haar grootte zonder het minteken. De assen worden zo breed gemaakt dat geen enkele bel wordt afgesneden, tenzij u ze vastzet; dan worden de bellen afgesneden aan de rand van het vlak. Het **3D-effect** geeft elke bel schaduw als een bal; de bellen blijven platte cirkels. Om te wijzigen hoe de bellen worden getekend, klikt u op de knop **Grafiekelementen** (+) en kiest u **Bellen**: **Schaal belgrootte** stelt in hoe groot de grootste bel is, van 0 tot 300 procent (100 is de gebruikelijke grootte, en de bellen groeien langzamer dan het getal), **Negatieve bellen tonen** tekent de bellen met een negatieve grootte, en **Grootte is het oppervlak** of **Grootte is de breedte** bepaalt wat de grootte betekent. **Rijen en kolommen omwisselen** wordt niet aangeboden voor een bellendiagram, omdat de x-getallen, y-getallen en groottes niet dezelfde soort getallen zijn. Als u een grafiek in een bellendiagram verandert, worden de punten gepositioneerd op hun categorienummers (of 1, 2, 3 bij woorden) en krijgen ze één grootte. Als u terugschakelt, blijven de groottes bewaard. Bellendiagrammen worden getekend met een deel van de bellen als er meer zijn dan een afbeelding kan tonen; de grootste worden altijd bewaard.

Een **gestapelde** grafiek stapelt de reeksen op elkaar. Een **100% gestapelde** grafiek maakt elke stapel even hoog, zodat u de aandelen ziet. Een **spreidingsgrafiek** zet elk punt waar de twee getallen het aangeven.

De grafiek verschijnt met voorbeeldgetallen, in het midden van de dia, en het tabblad **Grafiekopmaak** wordt geopend. Een grafiek is een object zoals een afbeelding of een vorm: sleep hem om hem te verplaatsen, sleep een greep om de grootte te wijzigen (de grafiek wordt opnieuw getekend zodat de woorden goed blijven passen) en draai hem met **Draaien** in de groep **Tekenen** op het tabblad **Start**.

## Een grafiek uit een bestand ophalen

Klik op **Invoegen > Grafiek > Uit bestand** en kies een presentatie (.pptx), een document (.docx) of een werkmap (.xlsx). Bevat het bestand één grafiek, dan wordt die ingevoegd. Bevat het er meer, dan toont een lijst waar elke grafiek staat (de dia, het blad of de alinea waarop hij volgt). Kies er één en klik op **OK**. Er worden ten hoogste de eerste 200 grafieken in de lijst getoond, en de lijst laat zien wanneer er meer zijn.

- De grafiek wordt in het midden van de dia ingevoegd als één stap die ongedaan kan worden gemaakt.
- Een grafiek uit een presentatie of document komt met zijn werkmap mee. Als het raster die getallen kan bevatten, wijzigt **Gegevens bewerken** de cellen, net als bij elke grafiek die een werkmap heeft.
- Een grafiek uit een werkmap komt met de getallen die hij toont, niet met de cellen van de werkmap, en de statusbalk meldt dat. Als het raster die getallen kan bevatten, wijzigt **Gegevens bewerken** ze hier, en nooit de werkmap.
- De grafiek is een kopie. Er blijft geen koppeling met het bestand bestaan, en een latere wijziging in het bestand komt niet in de grafiek terecht. Een werkmap waarnaar de grafiek verwijst met een bestandsnaam of webadres wordt nooit geopend: de grafiek behoudt de getallen die hij toont, en de statusbalk meldt dat de werkmap niet kon worden bewaard.
- Sommige grafieken komen alleen-lezen binnen: de grafiek wordt getoond zoals hij is, de getallen kunnen hier niet worden gewijzigd, en de statusbalk zegt waarom (bijvoorbeeld omdat de grafiek onderdelen heeft die ongewijzigd blijven, of omdat hij cellen leest die het raster niet kan volgen). De opdrachten voor de getallen zijn grijs, en hun infoteksten zeggen hetzelfde.
- Een grafiek van een soort die nog niet kan worden getekend, wordt in de lijst getoond, maar als u hem kiest, wordt er niets ingevoegd en verschijnt er een melding.

## Uw eigen getallen invoeren

Selecteer de grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. Er opent een tabel.

- De eerste kolom bevat de woorden onder de punten (de **categorieën**), zoals de maanden.
- De eerste rij bevat de naam van elke **reeks**, dat is één reeks getallen, zoals één product.
- De overige cellen bevatten de getallen.

Klik op **Rij toevoegen** of **Kolom toevoegen** voor meer, of op **Laatste rij verwijderen** of **Laatste kolom verwijderen** voor minder. Klik op **OK**. Is een cel geen getal, dan wordt de grafiek niet gewijzigd en de statusbalk vertelt u in welke rij. Een grafiek kan maximaal 200 categorieën en 24 reeksen hebben.

Bij een spreidingsgrafiek bevat de eerste kolom de getallen die de punten van links naar rechts plaatsen.

## Grafieken met een werkmap: formules toegestaan

Een grafiek die een werkmap achter zich heeft (een die hier is gemaakt, of een die met zijn werkmap is meegekomen), opent die werkmap als blad wanneer u op **Gegevens bewerken** klikt op het tabblad **Grafiek** of **Grafiekopmaak**. Typ in elke cel, gebruik de formulebalk boven de cellen en gebruik de tabbladen als de werkmap meer dan één blad heeft. Een getal dat de grafiek leest, mag een formule zijn, zoals `=SOM(B2:B5)`, of een verwijzing naar een cel op een ander blad van dezelfde werkmap. Klik op **Gereed** en de grafiek toont wat de cellen nu bevatten. De werkmap met zijn formules en de getallen van de grafiek gaan samen als één stap die ongedaan kan worden gemaakt. **Annuleren** of **Esc** wijzigt niets.

Het blad opent nooit een ander bestand en haalt nooit iets van het web. Een zeer grote werkmap wordt niet als blad geopend. Als u een rij of kolom toevoegt boven of binnen de cellen die de grafiek leest, volgt de grafiek ze. Als u een blad toevoegt, verwijdert, hernoemt of verplaatst, of de cellen wegneemt die de grafiek leest, dan meldt het blad dat, en wacht **Gereed** tot u dat ongedaan maakt.

De cellen die de grafiek leest, zijn in kleur gemarkeerd, en een lijn over de cellen noemt ze. Om een reeks aan een grafiek die hier is gemaakt toe te voegen, vult u de kolom direct rechts van de laatste reeks, met de naam bovenaan en een getal eronder. Om een punt toe te voegen, vult u de rij direct onder de laatste. Kies **Gereed** en de grafiek neemt het over. Om de laatste reeks of het laatste punt weg te halen, maakt u de kolom of rij leeg. Een opening, een lege kolom of rij ertussen, wordt niet overgenomen, en een lege cel of een fout zoals #DEEL/0! is een gat in de grafiek.

**Gegevensselectie** en **Rijen en kolommen omwisselen** blijven beschikbaar voor een grafiek die hier is gemaakt zolang de cellen op deze manier naast elkaar staan. Ze maken de werkmap opnieuw op basis van de getallen die de grafiek bevat, zodat een formule wordt vervangen door het resultaat (Ongedaan maken herstelt de formule). Als u de cellen uit elkaar haalt, bijvoorbeeld door een kolom tussen twee reeksen te zetten, meldt **Gereed** dat eerst, en kunt u teruggaan. Een reeks die u met het grafiekfilter hebt verborgen, blijft verborgen wanneer u de gegevens bewerkt, en het blad toont al haar cellen.

## Grafieken die door een ander programma zijn opgeslagen

Sommige grafieken die andere programma's hebben opgeslagen, bewaren hun getallen in een kleine **werkmap** (een spreadsheetbestand) die in uw bestand is opgeslagen. Selecteer zo'n grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. De tabel toont de cellen van die werkmap die de grafiek leest. Wijzig een getal, een naam onder een punt of de naam van een reeks, en klik op **OK**. De wijziging gaat tegelijk naar de werkmap en de grafiek, als één stap die ongedaan kan worden gemaakt, zodat ook andere programma's de nieuwe getallen tonen.

U kunt geen rij of kolom van zo'n grafiek toevoegen of verwijderen, en **Grafiekgegevens** en **Rijen en kolommen omwisselen** zijn grijs, omdat de grafiek aan die cellen is gebonden. Hetzelfde geldt wanneer de grafiek cellen in een ander bestand leest, in een blok dat niet één kolom of één rij is, of in cellen die een formule, een datum of woorden bevatten waar een getal hoort. De opdracht is grijs, en de infotekst zegt waarom.

## De weergave wijzigen

Deze opdrachten staan op het tabblad **Grafiekopmaak**. Elke opdracht is één stap die ongedaan kan worden gemaakt, en de grafiek behoudt zijn kleuren en de rest van zijn uiterlijk.

- **Grafiektype wijzigen** zet de grafiek om in een andere soort met dezelfde getallen. Omzetten naar een voorraadsoort vraagt dat de reeksen van de grafiek in de volgorde staan die die soort vraagt; is dat niet zo, dan zegt de melding welke volgorde nodig is en blijft de grafiek zoals hij is.
- **Grafiektitel** toont of verbergt de titel. **Grafiektitel bewerken** wijzigt de woorden ervan.
- **Legenda** is de sleutel die aangeeft welke kleur bij welke reeks hoort. Zet hem rechts, boven, links of onder, of haal hem weg.
- **Assen** toont of verbergt de lijn met woorden onder de grafiek (de **categorieën**) en de lijn met getallen ernaast (de **waarden**), en stelt voor elk een titel in. Een cirkeldiagram heeft geen assen.
- **Rasterlijnen** trekt lichte lijnen door de grafiek om uw oog te helpen de getallen te volgen. De **hoofdlijnen** staan bij de hoofdgetallen aan de zijkant, en de **hulplijnen** staan daartussen.
- **Grafiekstijlen** kiest een van acht algemene stijlen.
- **Gegevenslabels** schrijft elk getal bij zijn kolom, punt of stuk.

## Het tabblad Grafiek

Selecteer een grafiek en het tabblad **Grafiek** opent naast het tabblad **Grafiekopmaak**. Alles erop wijzigt de grafiek in één stap die u ongedaan kunt maken.

- **Grafiekonderdelen** voegt een onderdeel van de grafiek toe, verwijdert het of plaatst het: **Assen**, **Astitels**, **Grafiektitel**, **Gegevenslabels** (wat ze tonen, waar ze staan en het teken ertussen), **Rasterlijnen**, **Legenda**, **Foutbalken** (korte balken die aangeven hoeveel een getal af kan wijken), **Lijnen** (druppellijnen, hoog-laag-lijnen en op- en neerstaven), **Gegevenstabel** (een raster met de getallen onder de grafiek, met een kolom voor elke categorie; de lijst schakelt de tabel aan en uit en stelt de lijnen tussen de rijen, de lijnen tussen de kolommen, de omtrek en de legendasleutels in, die de kleur van elke reeks naast haar naam tonen; hij wordt aangeboden bij kolom-, lijn- en vlakgrafieken) en **Trendlijn** (een lijn die laat zien waar de getallen naartoe gaan, eventueel met de vergelijking erbij).
- **Indelingen** stelt meerdere onderdelen tegelijk in, zoals de titel, legenda, labels en rasterlijnen.
- **Kleuren** geeft de reeksen een nieuwe set kleuren. **Looks** geeft de hele grafiek een uitstraling, zoals gewoon, strak, donker of zacht.
- **Rijen en kolommen omwisselen** draait de getallen om: de reeksen worden de woorden onder de punten, en die woorden worden de reeksen.
- **Grafiekgegevens** toont de reeksen. Vink de reeksen aan die getekend moeten worden, wijzig hun namen en verplaats ze omhoog of omlaag.
- **Gegevens bewerken** opent de tabel met getallen.
- **Grafiektype** toont een voorbeeld van elke soort. Kies één soort voor de hele grafiek, of een soort per reeks, zoals kolommen met een lijn erover.
- **Grafiekonderdeel opmaken** stelt de vulling en de lijn in van de pagina van de grafiek, van het vlak (de kader waarin de markeringen staan) of van één reeks. Bij een lijn stelt het ook in of hij glad is en welke markering op elk punt staat.
- **Huidige selectie** toont de onderdelen van de grafiek: het grafiekgebied, het vlak en elke reeks. Kies er één, en **Selectie opmaken** opent het opmaakvenster bij dat onderdeel. **Terugzetten op stijl** haalt weg wat op het gekozen onderdeel was ingesteld en geeft terug wat de stijl van de grafiek het geeft. Voor het grafiekgebied is dat de vulling, de lijn en de tekstkleur die een look instelde (de lichte tekst van de donkere look gaat terug naar de tekstkleur van het thema). Voor het vlak zijn dat de vulling en de lijn. Voor een reeks is dat de kleur (die de keuze Kleuren of de stijl van de grafiek haar geeft), de omtrek, de markeringen zoals de soort grafiek ze heeft, en de kleuren van de punten; een gladde lijn blijft glad als de soort grafiek dat is. Titels, de legenda, labels, assen, rasterlijnen en de gegevens veranderen niet, en een onderdeel dat al past, blijft ongewijzigd. Het is één stap van Ongedaan maken.
- **Horizontale as opmaken** en **Verticale as opmaken** stellen de laagste en hoogste getallen in, de grootte van elke stap, de volgorde, waar de andere as de as kruist, de weergave van de getallen en de schaalstreepjes.

## De knoppen naast een grafiek

Drie kleine knoppen staan rechts van een geselecteerde grafiek.

- **Grafiekelementen** (het plusteken) opent hetzelfde menu als **Grafiekonderdelen**.
- **Grafiekkleuren en -stijlen** (het penseel) toont de kleursets en de weergaven.
- **Grafiekfilters** (de trechter) toont de reeksen. Haal het vinkje bij een reeks weg om haar uit het beeld te laten. Het bestand bewaart haar wel, dus ze komt terug als u het vinkje weer zet. Een grafiek houdt altijd minstens één reeks zichtbaar.

## Grafieken in andere presentaties

Een grafiek in een **.pptx**-bestand opent als een grafiek die u kunt wijzigen, wanneer hij zijn getallen in de grafiek zelf bevat. Leest een grafiek zijn getallen uit een werkblad dat erbij is opgeslagen, dan kunt u alles wijzigen behalve de getallen. Een grafiek met onderdelen die JeffDeck niet wijzigt, zoals speciale effecten, blijft zoals hij is.

## Opslaan, afdrukken en pdf

- Een **.pptx**-bestand bewaart de grafiek als grafiek, zodat hij hier en in andere programma's als grafiek opent.
- Een **.odp**-bestand heeft geen plaats voor een grafiek die hier als grafiek opent. JeffDeck slaat de grafiek op als afbeelding, en de melding na het opslaan zegt dat.
- **pdf** en afdrukken tekenen de grafiek als lijnen, vormen en echte tekst, niet als afbeelding, zodat hij op elk formaat scherp blijft.
