# Grafieken

<!-- keywords: grafiek, grafieken, diagram, kolomdiagram, staafdiagram, lijndiagram, cirkeldiagram, donut, gebied, spreidingsdiagram, grafiek invoegen, grafiekgegevens, gegevens bewerken, grafiektitel, legenda, gegevenslabels, grafiektype, grafiekopmaak, assen, astitel, rasterlijnen, grafiekstijl, grafiekonderdelen, indelingen, kleuren, stijlen, rijen en kolommen omwisselen, reeksen, foutbalken, trendlijn, grafiekfilters, grafiekelementen, bellendiagram, bubbel -->

Een **grafiek** zet getallen om in een beeld, zoals kolommen, een lijn of stukken van een cirkel. Dit onderwerp laat zien hoe u een grafiek in een document plaatst, hoe u de getallen invoert en hoe u de weergave verandert.

## Een grafiek plaatsen

1. Zet de invoegpositie op de plek waar de grafiek moet komen.
2. Klik op **Invoegen > Grafiek** en kies een soort: kolom, gestapelde kolom, 100% gestapelde kolom, staaf, gestapelde staaf, lijn, lijn met markeringen, cirkel, donut, gebied, gestapeld gebied, spreiding, radar, radar met markeringen, gevulde radar, hoog-laag-slot, open-hoog-laag-slot, volume-hoog-laag-slot, volume-open-hoog-laag-slot, bel of bel met 3D-effect.

Een **beurskoers**-grafiek toont prijzen: voor elke categorie een lijn van de hoogste tot de laagste prijs, met een klein bolletje voor de slotkoers, of, als er een openingskoers is, een balk tussen de openingskoers en de slotkoers (licht bij een stijging, donker bij een daling). De grafiek wordt gemaakt van uw kolommen precies zoals ze staan, van links naar rechts, en er wordt niet gecontroleerd of de getallen op hun plaats staan. Zet ze daarom in deze volgorde: hoog, laag en slot; open, hoog, laag en slot; volume, hoog, laag en slot; of volume, open, hoog, laag en slot. Staan de kolommen in een andere volgorde, dan wordt de grafiek toch getekend, maar de markeringen betekenen iets anders (het bolletje voor de slotkoers komt op de derde prijskolom en de doos loopt van de eerste tot de laatste prijskolom). Bij een volume worden de volumes als kolommen op de linkeras gelezen en de prijzen op een tweede as rechts. Past het aantal kolommen niet bij de soort, dan zegt JeffOffice hoeveel er nodig zijn en wordt er geen grafiek gemaakt.

Een **bellendiagram** toont voor elk punt drie getallen: hoe ver het naar rechts staat (x), hoe hoog het staat (y) en hoe groot de bel is (grootte). Selecteer in JeffCrunch de cellen met de x-waarden in de eerste kolom en daarna, voor elke reeks, een kolom met y-waarden en een kolom met groottes, zodat de kolommen na de eerste per twee komen. Een laatste losse kolom is een reeks waarvan alle bellen even groot zijn (hetzelfde werkt, gedraaid, ook in rijen). Bij alleen twee kolommen is elke bel even groot. Een enkele kolom of rij wordt geweigerd met een melding en er wordt geen grafiek gemaakt. In Write, Deck en Pub toont **Gegevens bewerken** eerst de x-getallen en daarna, naast elkaar, de y-getallen en de groottes van elke reeks. De grootste bel is ongeveer een kwart van de hoogte van het diagramvlak, en elke andere bel wordt zo getekend dat het oppervlak, niet de breedte, in verhouding staat tot de grootte. Een bel met grootte 0, zonder grootte of met een grootte die geen getal is, wordt niet getekend. Een negatieve bel wordt ook niet getekend, tenzij u negatieve bellen laat zien. Een getoonde negatieve bel is wit met een dunne zwarte omtrek en even groot als zijn grootte zonder het minteken. De assen worden zo breed gemaakt dat geen bel wordt afgesneden, tenzij u ze vastzet; dan worden de bellen afgesneden aan de rand van het diagramvlak. Het **3D-effect** geeft elke bel schaduw als een bal; de bellen blijven platte cirkels. Om te veranderen hoe de bellen worden getekend, klikt u op de knop **Grafiekelementen** (+) en kiest u **Bellen**: met **Schaal grootte bel** stelt u in hoe groot de grootste bel is, van 0 tot 300 procent (100 is de gebruikelijke grootte; de bellen groeien langzamer dan het getal), **Negatieve bellen tonen** tekent de bellen met een negatieve grootte en met **Grootte is het oppervlak** of **Grootte is de breedte** bepaalt u wat de grootte betekent. **Rijen en kolommen omwisselen** wordt bij een bellendiagram niet aangeboden, omdat de x-getallen, de y-getallen en de groottes niet dezelfde soort getallen zijn. Verandert u een grafiek in een bellendiagram, dan krijgen de punten hun categorienummers (of 1, 2, 3 bij woorden) en één gelijke grootte. Verandert u hem terug, dan blijven de groottes behouden. Bellendiagrammen worden van een deel van hun bellen getekend als er meer zijn dan een afbeelding kan tonen; de grootste blijven altijd behouden.

Een **gestapelde** grafiek stapelt de reeksen op elkaar. Een **100% gestapelde** grafiek maakt elke stapel even hoog, zodat u aandelen ziet. Een **spreidingsdiagram** zet elk punt daar waar de twee getallen het aangeven.

De grafiek verschijnt met voorbeeldgetallen, op de regel van de tekst, als een grote letter. Het tabblad **Grafiekopmaak** wordt geopend.

## Een grafiek uit een bestand halen

Zet de invoegpositie op de plek waar de grafiek moet komen en klik op **Invoegen > Grafiek > Uit bestand**. Kies een presentatie (.pptx), een document (.docx) of een werkmap (.xlsx). Bevat het bestand één grafiek, dan wordt die ingevoegd. Bevat het er meer, dan toont een lijst waar elk ervan staat (de dia, het blad of de alinea waarna hij volgt). Kies er een en klik op **OK**. Er worden maximaal de eerste 200 grafieken in de lijst getoond; de lijst meldt wanneer er meer zijn.

- De grafiek komt op de regel van de tekst, als één stap die u ongedaan kunt maken.
- Een grafiek uit een presentatie of een document komt met zijn werkmap. Kan het raster zijn getallen bevatten, dan past **Gegevens bewerken** de cellen aan, zoals bij elke grafiek die een werkmap heeft.
- Een grafiek uit een werkmap komt met de getallen die hij toont, niet met de cellen van de werkmap. De statusbalk meldt dat. Kan het raster die getallen bevatten, dan wijzigt **Gegevens bewerken** ze hier, en nooit de werkmap.
- De grafiek is een kopie. Er blijft geen koppeling met het bestand bestaan, en een latere wijziging in het bestand komt niet in de grafiek terecht. Een werkmap waarnaar de grafiek verwijst met een bestandsnaam of webadres wordt nooit geopend: de grafiek behoudt de getallen die hij toont.
- Een document bewaart maximaal 300 grafiekwerkmappen en 64 MB aan onderdelen daarvan. Een grafiek daarboven komt met de getallen die hij toont, en de statusbalk meldt dat.
- Sommige grafieken komen alleen-lezen binnen: de grafiek wordt getoond zoals hij is, zijn getallen kunnen hier niet worden gewijzigd en de statusbalk zegt waarom. De opdrachten voor de getallen zijn grijs, en hun infoteksten zeggen hetzelfde.
- Een grafiek van een soort die nog niet kan worden getekend, wordt in de lijst getoond, maar als u hem kiest, wordt er niets ingevoegd en verschijnt er een melding.

## Uw eigen getallen invoeren

Selecteer de grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. Er opent een tabel.

- De eerste kolom bevat de woorden onder de punten (de **categorieën**), zoals de maanden.
- De eerste rij bevat de naam van elke **reeks**, dat is één set getallen, zoals één product.
- De overige cellen bevatten de getallen.

Klik op **Rij toevoegen** of **Kolom toevoegen** voor meer, of op **Laatste rij verwijderen** of **Laatste kolom verwijderen** voor minder. Klik op **OK**. Is een cel geen getal, dan wordt de grafiek niet gewijzigd en de statusbalk zegt om welke rij het gaat. Een grafiek kan maximaal 200 categorieën en 24 reeksen hebben.

Bij een spreidingsdiagram bevat de eerste kolom de getallen die de punten van links naar rechts plaatsen.

Een grafiek die u hier maakt, bewaart ook een kleine werkmap (een spreadsheetbestand) in uw bestand, met dezelfde woorden en getallen, zodat een ander programma de gegevens van de grafiek kan openen. De woorden in een grafiek bewaren maximaal 256 tekens; een regeleinde of een ander besturingsteken wordt een spatie. Een reeks zonder naam heet **Reeks1**, **Reeks2**, enzovoort. Heeft het document al het maximale aantal werkmappen, dan zegt de statusbalk dat een grafiek zijn werkmap niet kon bewaren, en bewaart de grafiek zijn getallen in zichzelf.

## Grafieken met een werkmap: formules toegestaan

Een grafiek met een werkmap erachter (een die hier is gemaakt, of een die met zijn werkmap is meegekomen) opent die werkmap als blad wanneer u op **Gegevens bewerken** klikt op het tabblad **Grafiek** of **Grafiekopmaak**. Typ in elke cel, gebruik de formulebalk boven de cellen en gebruik de tabbladen als de werkmap meer dan één blad heeft. Een getal dat de grafiek leest, mag een formule zijn, zoals `=SOM(B2:B5)`, of een verwijzing naar een cel op een ander blad van dezelfde werkmap. Klik op **Gereed** en de grafiek toont wat de cellen nu bevatten. De werkmap met zijn formules en de getallen van de grafiek gaan samen als één stap die u ongedaan kunt maken. **Annuleren** of **Esc** wijzigt niets.

Het blad opent nooit een ander bestand en haalt nooit iets van het web. Een zeer grote werkmap wordt niet als blad geopend. Voegt u een rij of kolom toe boven of binnen de cellen die de grafiek leest, dan volgt de grafiek die. Voegt u een blad toe, verwijdert, hernoemt of verplaatst u het, of verwijdert u de cellen die de grafiek leest, dan meldt het blad dat, en wacht **Gereed** tot u dat ongedaan maakt.

De cellen die de grafiek leest, zijn in kleur aangegeven, en een lijn boven de cellen noemt ze. Om een reeks aan een hier gemaakte grafiek toe te voegen, vult u de kolom direct rechts van de laatste reeks, met de naam bovenaan en een getal eronder. Om een punt toe te voegen, vult u de rij direct onder de laatste. Kies **Gereed** en de grafiek neemt het over. Om de laatste reeks of het laatste punt weg te halen, maakt u de kolom of rij leeg. Een lege ruimte, een lege kolom of rij tussen andere, wordt niet overgenomen; een lege cel, of een fout zoals #DEEL/0!, is een gat in de grafiek.

**Gegevensbron selecteren** en **Rijen en kolommen omwisselen** blijven beschikbaar voor een hier gemaakte grafiek zolang de cellen zo naast elkaar staan. Ze maken de werkmap opnieuw aan uit de getallen die de grafiek heeft, zodat een formule zijn resultaat wordt (Ongedaan maken herstelt de formule). Haalt u de cellen uit elkaar, bijvoorbeeld door een kolom tussen twee reeksen te zetten, dan zegt **Gereed** dat eerst, en kunt u teruggaan. Een reeks die u met het grafiekfilter hebt verborgen, blijft verborgen wanneer u de gegevens bewerkt, en het blad toont al haar cellen.

## Grafieken die door een ander programma zijn opgeslagen

Sommige grafieken die andere programma's hebben opgeslagen, bewaren hun getallen in een kleine **werkmap** (een spreadsheetbestand) die in uw bestand is opgeslagen. Selecteer zo'n grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. De tabel toont de cellen van die werkmap die de grafiek leest. Wijzig een getal, een naam onder een punt of de naam van een reeks, en klik op **OK**. De wijziging gaat tegelijk in de werkmap en in de grafiek, als één stap die u ongedaan kunt maken, zodat andere programma's de nieuwe getallen ook tonen.

U kunt bij zo'n grafiek geen rij of kolom toevoegen of verwijderen, en **Grafiekgegevens** en **Rijen en kolommen omwisselen** zijn grijs, omdat de grafiek aan die cellen vastzit. Hetzelfde geldt wanneer de grafiek cellen in een ander bestand leest, in een blok dat geen enkele kolom of rij is, of in cellen die een formule, een datum of woorden bevatten waar een getal hoort. De opdracht is dan grijs, en de infotekst zegt waarom.

## De weergave veranderen

Deze opdrachten staan op het tabblad **Grafiekopmaak**. Elk is één stap die u ongedaan kunt maken, en de grafiek behoudt zijn kleuren en de rest van zijn weergave.

- **Grafiektype wijzigen** zet de grafiek om in een andere soort met dezelfde getallen. Bij een overstap naar een beurskoersgrafiek moeten de reeksen in de volgorde staan die die soort vraagt; is dat niet zo, dan zegt de grafiek welke volgorde nodig is en blijft hij zoals hij is.
- **Grafiektitel** toont of verbergt de titel. **Grafiektitel bewerken** wijzigt de tekst ervan.
- **Legenda** is de sleutel die zegt welke kleur bij welke reeks hoort. Zet hem rechts, boven, links of onder, of haal hem weg.
- **Assen** toont of verbergt de regel met woorden onder de grafiek (de **categorieën**) en de regel met getallen ernaast (de **waarden**), en stelt voor elk een titel in. Een cirkeldiagram heeft geen assen.
- **Rasterlijnen** tekent zwakke lijnen dwars over de grafiek, zodat het oog de getallen beter volgt. De **hoofd**lijnen staan bij de hoofdgetallen aan de zijkant, en de **hulp**lijnen staan ertussen.
- **Grafiekstijlen** kiest een van acht algemene stijlen.
- **Gegevenslabels** schrijft elk getal bij zijn kolom, punt of stuk.
- **Terugloop tekst**, **Alternatieve tekst** en **Hoogte** en **Breedte** werken zoals bij afbeeldingen. Zie [Afbeeldingen toevoegen en wijzigen](pictures).

## Het tabblad Grafiek

Selecteer een grafiek, dan opent het tabblad **Grafiek** naast het tabblad **Grafiekopmaak**. Alles erop wijzigt de grafiek in één stap die u ongedaan kunt maken.

- **Grafiekonderdelen** voegt een onderdeel van de grafiek toe, haalt het weg of plaatst het: **Assen**, **Astitels**, **Grafiektitel**, **Gegevenslabels** (wat ze tonen, waar ze staan en het teken ertussen), **Rasterlijnen**, **Legenda**, **Foutbalken** (korte balken die laten zien hoeveel een getal kan afwijken), **Lijnen** (druppellijnen, hoog-laag-lijnen en op- en neerstaven) en **Gegevenstabel** (een raster met de getallen onder de grafiek, met een kolom voor elke categorie; de lijst zet de tabel aan en uit en stelt de lijnen tussen de rijen, de lijnen tussen de kolommen, de omtrek en de legendasleutels in, die de kleur van elke reeks naast haar naam tonen; het wordt aangeboden bij kolom-, lijn- en gebiedsgrafieken) en **Trendlijn** (een lijn die laat zien waar de getallen naartoe gaan, met de vergelijking erbij als u die wilt).
- **Indelingen** stelt verschillende onderdelen in één keer in, zoals de titel, de legenda, de labels en de rasterlijnen.
- **Kleuren** geeft de reeksen een nieuwe set kleuren. **Stijlen** geeft de hele grafiek een uiterlijk, zoals eenvoudig, strak, donker of zacht.
- **Rijen en kolommen omwisselen** draait de getallen om: de reeksen worden de woorden onder de punten, en die woorden worden de reeksen.
- **Grafiekgegevens** geeft een lijst van de reeksen. Vink de reeksen aan die getekend moeten worden, wijzig hun namen en verplaats ze omhoog of omlaag.
- **Gegevens bewerken** opent de tabel met getallen.
- **Grafiektype** toont een beeld van elke soort. Kies één soort voor de hele grafiek, of een soort per reeks, zoals kolommen met een lijn erover.
- **Grafiekonderdeel opmaken** stelt de vulling en de lijn in van de pagina van de grafiek, van het diagramvlak (het vak waarin de markeringen staan) of van één reeks. Bij een lijn stelt het ook in of die vloeiend is en welke markering bij elk punt staat.
- **Huidige selectie** toont de onderdelen van de grafiek: het grafiekgebied, het diagramvlak en elke reeks. Kies er een, dan opent **Selectie opmaken** het opmaakvenster bij dat onderdeel. **Opnieuw instellen op stijl** haalt weg wat op het gekozen onderdeel is ingesteld en geeft terug wat de stijl van de grafiek het geeft. Voor het grafiekgebied is dat de vulling, de lijn en de tekstkleur die een look instelde (de lichte tekst van de donkere look gaat terug naar de tekstkleur van het thema). Voor het diagramvlak zijn dat de vulling en de lijn. Voor een reeks is dat de kleur (die de keuze Kleuren of de stijl van de grafiek haar geeft), de omtrek, de markeringen zoals de soort grafiek ze heeft, en de kleuren van haar punten; een vloeiende lijn blijft vloeiend als de soort grafiek dat is. Titels, de legenda, labels, assen, rasterlijnen en de gegevens veranderen niet, en een onderdeel dat al past, blijft ongewijzigd. Het is één stap van Ongedaan maken.
- **Horizontale as opmaken** en **Verticale as opmaken** stellen de laagste en hoogste getallen in, de grootte van elke stap, de volgorde, waar de andere as de as kruist, het uiterlijk van de getallen en de streepjes.

## De knoppen naast een grafiek

Drie kleine knoppen staan rechts van een geselecteerde grafiek.

- **Grafiekelementen** (het plusteken) opent hetzelfde menu als **Grafiekonderdelen**.
- **Grafiekkleuren en -stijlen** (het kwastje) toont de kleursets en de looks.
- **Grafiekfilters** (de trechter) toont de reeksen. Haal het vinkje weg bij een reeks om haar uit de afbeelding te laten. Het bestand bewaart haar wel, dus ze komt terug wanneer u het vinkje weer zet. Een grafiek houdt altijd minstens één reeks in beeld.

## Een grafiek opslaan in een OpenDocument-bestand

Slaat u het document op als **OpenDocument-tekst** (`.odt`), dan wordt elke grafiek een eigen object, en bij het openen weer een grafiek die u kunt wijzigen. De soort, de getallen, de titel, de legenda, de labels, de kleuren, de assen, de rasterlijnen, tot vier trendlijnen per reeks en de foutbalken blijven behouden. Enkele onderdelen passen niet in dat formaat, zoals een gegevenstabel, druppellijnen, hoog-laag-lijnen, op- en neerstaven en foutbalken waarvan u de bedragen intypte. JeffWrite somt bij het opslaan op wat is weggelaten.

## Grafieken in andere documenten

JeffWrite toont de grafieken die een document bevat en bewaart ze zoals ze waren. Het kan de soort, de titel, de legenda en de labels wijzigen van een grafiek die het volledig kan schrijven. Heeft een grafiek onderdelen die JeffWrite niet wijzigt, zoals speciale effecten, dan zegt het dat en laat het de grafiek met rust. Leest een grafiek zijn getallen uit een werkblad dat erbij is bewaard, dan kunt u alles wijzigen behalve de getallen.
