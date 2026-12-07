# Grafieken

<!-- keywords: grafiek, grafieken, diagram, kolomgrafiek, staafgrafiek, lijngrafiek, cirkeldiagram, donut, gebied, spreidingsdiagram, grafiek invoegen, grafiekgegevens, gegevens bewerken, grafiektitel, legenda, gegevenslabels, grafiektype, grafiekopmaak, assen, astitel, rasterlijnen, grafiekstijl, grafiekonderdelen, indelingen, kleuren, stijlen, grafiekgegevens, rijen en kolommen omwisselen, grafiektype wijzigen, as opmaken, foutbalken, trendlijn, grafiekfilters, grafiekelementen -->

Een **grafiek** zet getallen om in een beeld, zoals kolommen, een lijn of stukken van een cirkel. Dit onderwerp laat zien hoe u een grafiek in een document plaatst, hoe u de getallen intypt en hoe u het uiterlijk aanpast.

## Een grafiek plaatsen

1. Zet de invoegpositie op de plek waar de grafiek moet komen.
2. Klik op **Invoegen > Grafiek** en kies een soort: kolom, gestapelde kolom, 100% gestapelde kolom, staaf, gestapelde staaf, lijn, lijn met markeringen, cirkel, donut, gebied, gestapeld gebied, spreiding, radar, radar met markeringen, gevulde radar, hoog-laag-slot, open-hoog-laag-slot, volume-hoog-laag-slot, volume-open-hoog-laag-slot, bel, of bel met 3D-effect.

Een **koersgrafiek** toont prijzen: voor elke categorie een lijn van de hoogste tot de laagste prijs, met een klein bolletje voor de slotkoers, of, als er een openingskoers is, een staaf tussen de opening en de slotkoers (licht bij een stijging, donker bij een daling). De grafiek wordt gemaakt van uw kolommen precies zoals ze staan, van links naar rechts, en er wordt niet gecontroleerd of de getallen op hun plek staan. Zet ze dus in deze volgorde: hoog, laag en slot; open, hoog, laag en slot; volume, hoog, laag en slot; of volume, open, hoog, laag en slot. Staan de kolommen in een andere volgorde, dan wordt de grafiek wel getekend, maar betekenen de markeringen iets anders (het bolletje voor de slotkoers komt op de derde prijskolom, en de doos loopt van de eerste tot de laatste prijskolom). Bij een volume worden de volumes als kolommen op de linkeras afgelezen en de prijzen op een tweede as aan de rechterkant. Past het aantal kolommen niet bij de soort, dan zegt JeffOffice hoeveel er nodig zijn en wordt er geen grafiek gemaakt.

Een **bellengrafiek** toont drie getallen per punt: hoe ver het naar rechts staat (x), hoe hoog het staat (y) en hoe groot de bel is (grootte). Selecteer in JeffCrunch de cellen met de x-waarden in de eerste kolom en vervolgens, voor elke reeks, een kolom met y-waarden en een kolom met groottes, zodat de kolommen na de eerste per twee komen. Een laatste kolom die overblijft, is een reeks waarvan alle bellen even groot zijn (hetzelfde werkt, op zijn kant gelegd, bij rijen). Met alleen twee kolommen is elke bel even groot. Een enkele kolom of rij wordt geweigerd met een melding, en er wordt geen grafiek gemaakt. In Write, Deck en Pub zet **Gegevens bewerken** eerst de x-getallen, en daarnaast per reeks de y-getallen en de groottes. De grootste bel is ongeveer een kwart van de hoogte van het diagramvlak, en elke andere bel wordt zo getekend dat zijn oppervlak, en niet zijn breedte, in verhouding staat tot zijn grootte. Een bel met grootte 0, zonder grootte of met een grootte die geen getal is, wordt niet getekend, en een negatieve evenmin, tenzij u negatieve bellen laat zien. Een negatieve bel die wel wordt getoond, is wit met een dunne zwarte omtrek en zo groot als zijn grootte zonder het minteken. De assen worden zo breed gemaakt dat geen enkele bel wordt afgesneden, tenzij u ze vastzet; dan worden de bellen aan de rand van het diagramvlak afgesneden. Het **3D-effect** schaduwt elke bel als een bal; de bellen blijven platte cirkels. Om te wijzigen hoe de bellen worden getekend, klikt u op de knop **Grafiekelementen** (+) en kiest u **Bellen**: **Schaal belgrootte** bepaalt hoe groot de grootste bel is, van 0 tot 300 procent (100 is de gebruikelijke grootte, en de bellen groeien langzamer dan het getal), **Negatieve bellen tonen** tekent de bellen met een negatieve grootte, en **Grootte is het oppervlak** of **Grootte is de breedte** bepaalt wat de grootte is. **Rijen en kolommen omwisselen** wordt bij een bellengrafiek niet aangeboden, omdat de x-getallen, y-getallen en groottes niet dezelfde soort getallen zijn. Verandert u een grafiek in een bellengrafiek, dan worden de punten geplaatst op hun categorienummers (of 1, 2, 3 bij woorden) en krijgen ze één grootte; verandert u hem terug, dan blijven de groottes behouden. Bellengrafieken worden getekend met een deel van hun bellen als er meer zijn dan een afbeelding kan tonen; de grootste blijven altijd behouden.

Een **gestapelde** grafiek stapelt de reeksen op elkaar. Een **100% gestapelde** grafiek maakt elke stapel even hoog, zodat u aandelen ziet. Een **spreidingsdiagram** zet elk punt waar zijn twee getallen aangeven.

De grafiek verschijnt met voorbeeldgetallen, op de regel van de tekst, als een grote letter. Het tabblad **Grafiekopmaak** wordt geopend.

## Een grafiek uit een bestand halen

Zet de invoegpositie op de plek waar de grafiek moet komen, klik op **Invoegen > Grafiek > Uit bestand** en kies een presentatie (.pptx), een document (.docx) of een werkmap (.xlsx). Bevat het bestand één grafiek, dan wordt die ingevoegd. Bevat het er meer, dan toont een lijst waar elke grafiek staat (de dia, het blad of de alinea waarop hij volgt). Kies er één en klik op **OK**. Er worden maximaal de eerste 200 grafieken getoond, en de lijst laat zien wanneer er meer zijn.

- De grafiek komt op de regel van de tekst, als één stap die ongedaan kan worden gemaakt.
- Een grafiek uit een presentatie of document komt met zijn werkmap mee. Past het rooster de getallen, dan wijzigt **Gegevens bewerken** de cellen, net als bij elke grafiek die een werkmap heeft.
- Een grafiek uit een werkmap komt met de getallen die hij toont, niet met de cellen van de werkmap, en de statusbalk laat dat zien. Past het rooster die getallen, dan wijzigt **Gegevens bewerken** ze hier, en nooit de werkmap.
- De grafiek is een kopie. Er wordt geen koppeling naar het bestand bewaard, en een latere wijziging in het bestand komt niet in de grafiek terecht. Een werkmap die de grafiek met een bestandsnaam of webadres aanduidt, wordt nooit geopend: de grafiek houdt de getallen die hij toont.
- Een document bewaart maximaal 300 grafiekwerkmappen en 64 MB aan alle onderdelen ervan samen. Een grafiek die daarboven valt, komt met de getallen die hij toont, en de statusbalk zegt dat.
- Sommige grafieken komen alleen-lezen binnen: de grafiek wordt getoond zoals hij is, de getallen kunnen hier niet worden gewijzigd, en de statusbalk zegt waarom. De opdrachten voor de getallen zijn grijs, en hun infoteksten zeggen hetzelfde.
- Een grafiek van een soort die nog niet kan worden getekend, wordt vermeld, maar als u hem kiest, wordt er niets ingevoegd en verschijnt er een melding.

## Uw eigen getallen intypen

Selecteer de grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. Er opent een tabel.

- De eerste kolom bevat de woorden onder de punten (de **categorieën**), zoals de maanden.
- De eerste rij bevat de naam van elke **reeks**, dat is één set getallen, zoals één product.
- De overige cellen bevatten de getallen.

Klik op **Rij toevoegen** of **Kolom toevoegen** voor meer, of op **Laatste rij verwijderen** of **Laatste kolom verwijderen** voor minder. Klik op **OK**. Is een cel geen getal, dan wordt de grafiek niet gewijzigd, en de statusbalk zegt in welke rij. Een grafiek kan maximaal 200 categorieën en 24 reeksen hebben.

Bij een spreidingsdiagram bevat de eerste kolom de getallen die de punten van links naar rechts plaatsen.

Een grafiek die u hier maakt, bewaart ook een kleine werkmap (een spreadsheetbestand) in uw bestand, met dezelfde woorden en getallen, zodat een ander programma de gegevens van de grafiek kan openen. De woorden in een grafiek bewaren maximaal 256 tekens, en een regeleinde of een ander besturingsteken wordt een spatie. Klikt u in het blad met de gegevens van een grafiek op **Gereed**, en is een naam of woord die de grafiek leest langer dan dat of bevat het een regeleinde, dan verschijnt een melding die dat zegt en vertelt dat de grafiek het als één regel toont; de cellen bewaren wat u hebt getypt, en opnieuw op **Gereed** klikken gaat door. Een reeks zonder naam heet **Series1**, **Series2**, enzovoort. Heeft het document al het maximale aantal werkmappen, dan zegt de statusbalk dat een grafiek zijn werkmap niet kon bewaren, en houdt de grafiek zijn getallen in zichzelf.

Staat **Wijzigingen bijhouden** aan, dan is een grafiek die u invoegt met **Invoegen > Grafiek** of **Uit bestand** één ingevoegde wijziging, net als een afbeelding die u plakt: er verschijnt een balk in de kantlijn, **Afwijzen** haalt de grafiek weg en **Accepteren** houdt hem. Was er tekst geselecteerd, dan is die tekst naast de grafiek een verwijderde wijziging, en elk van beide wordt afzonderlijk geaccepteerd of afgewezen.

## Grafieken met een werkmap: formules toegestaan

Een grafiek die een werkmap achter zich heeft (een die hier is gemaakt, of een die met zijn werkmap is meegekomen), opent die werkmap als blad wanneer u op het tabblad **Grafiek** of **Grafiekopmaak** op **Gegevens bewerken** klikt. Typ in elke cel, gebruik de formulebalk boven de cellen en gebruik de tabbladen als de werkmap meer dan één blad heeft. Een getal dat de grafiek leest, mag een formule zijn, zoals `=SOM(B2:B5)`, of een verwijzing naar een cel op een ander blad van dezelfde werkmap. Klik op **Gereed**, dan toont de grafiek wat de cellen nu bevatten. De werkmap, met zijn formules, en de getallen van de grafiek gaan samen als één stap die ongedaan kan worden gemaakt. **Annuleren** of **Esc** wijzigt niets.

Het blad opent nooit een ander bestand en haalt nooit iets van het web. Een zeer grote werkmap wordt niet als blad geopend. Voegt u een rij of kolom toe boven of binnen de cellen die de grafiek leest, dan volgt de grafiek ze. Voegt u een blad toe, verwijdert, hernoemt of verplaatst u het, of verwijdert u de cellen die de grafiek leest, dan zegt het blad dat, en wacht **Gereed** tot u dat ongedaan maakt.

De cellen die de grafiek leest, zijn in kleur aangegeven, en een lijn over de cellen noemt ze. Om een reeks aan een grafiek te maken die hier is gemaakt, vult u de kolom net rechts van de laatste reeks, met de naam bovenaan en een getal eronder. Om een punt toe te voegen, vult u de rij net onder het laatste punt. Klik op **Gereed**, dan neemt de grafiek die op. Om de laatste reeks of het laatste punt weg te halen, leegt u de kolom of rij. Een open plek, een lege kolom of rij ertussen, wordt niet opgenomen, en een lege cel of een fout, zoals #DEEL/0!, is een gat in de grafiek.

**Selecteer gegevens** en **Rijen en kolommen omwisselen** blijven beschikbaar voor een grafiek die hier is gemaakt zolang de cellen zo naast elkaar staan. Ze maken de werkmap opnieuw op basis van de getallen die de grafiek bevat, zodat een formule zijn resultaat wordt (Ongedaan maken geeft hem terug). Haalt u de cellen uit elkaar, bijvoorbeeld door een kolom tussen twee reeksen te zetten, dan zegt **Gereed** dat eerst, en kunt u teruggaan. Een reeks die u met het grafiekfilter hebt verborgen, blijft verborgen wanneer u de gegevens bewerkt, en het blad toont al zijn cellen.

## Grafieken die een ander programma heeft opgeslagen

Sommige grafieken die andere programma's hebben opgeslagen, bewaren hun getallen in een kleine **werkmap** (een spreadsheetbestand) die in uw bestand is opgeslagen. Selecteer zo'n grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. De tabel toont de cellen van die werkmap die de grafiek leest. Wijzig een getal, een naam onder een punt of de naam van een reeks, en klik op **OK**. De wijziging gaat tegelijk in de werkmap en in de grafiek, als één stap die ongedaan kan worden gemaakt, zodat andere programma's de nieuwe getallen ook tonen.

U kunt bij zo'n grafiek geen rij of kolom toevoegen of verwijderen, en **Grafiekgegevens** en **Rijen en kolommen omwisselen** zijn grijs, omdat de grafiek aan die cellen is gekoppeld. Hetzelfde geldt wanneer de grafiek cellen leest in een ander bestand, in een blok dat geen enkele kolom of rij is, of in cellen die een formule, een datum of woorden bevatten waar een getal hoort. De opdracht is grijs, en de infotekst zegt waarom.

## Het uiterlijk wijzigen

Deze opdrachten staan op het tabblad **Grafiekopmaak**. Elk is één stap die ongedaan kan worden gemaakt, en de grafiek behoudt zijn kleuren en de rest van zijn uiterlijk.

- **Grafiektype wijzigen** zet de grafiek om in een andere soort met dezelfde getallen. Bij omzetten naar een koersgrafiek moeten de reeksen in de volgorde staan die die soort vraagt; is dat niet zo, dan zegt de grafiek welke volgorde nodig is en blijft hij zoals hij was.
- **Grafiektitel** toont of verbergt de titel. **Grafiektitel bewerken** wijzigt de woorden ervan.
- **Legenda** is de sleutel die zegt welke kleur bij welke reeks hoort. Zet hem rechts, boven, links of onder, of haal hem weg.
- **Assen** toont of verbergt de regel met woorden onder de grafiek (de **categorieën**) en de regel met getallen ernaast (de **waarden**), en stelt voor elk een titel in. Een cirkeldiagram heeft geen assen.
- **Rasterlijnen** tekent zwakke lijnen over de grafiek om het oog te helpen de getallen te volgen. De **hoofd**lijnen staan bij de hoofdgetallen aan de zijkant, en de **hulp**lijnen staan ertussen.
- **Grafiekstijlen** kiest een van acht algemene stijlen.
- **Gegevenslabels** schrijft elk getal bij de kolom, het punt of het stuk.
- **Terugloop tekst**, **Alternatieve tekst**, en **Hoogte** en **Breedte** werken zoals bij afbeeldingen. Zie [Afbeeldingen toevoegen en wijzigen](pictures).

## Het tabblad Grafiek

Selecteer een grafiek, dan opent het tabblad **Grafiek** naast het tabblad **Grafiekopmaak**. Alles erop wijzigt de grafiek in één stap die ongedaan kan worden gemaakt.

- **Grafiekonderdelen** voegt een onderdeel van de grafiek toe, verwijdert het of plaatst het: **Assen**, **Astitels**, **Grafiektitel**, **Gegevenslabels** (wat ze tonen, waar ze staan en het teken ertussen), **Rasterlijnen**, **Legenda**, **Foutbalken** (korte balken die aangeven hoeveel een getal af kan wijken), **Lijnen** (druppellijnen, hoog-laag-lijnen en op- en neerstaven), **Gegevenstabel** (een raster van de getallen onder de grafiek, met een kolom voor elke categorie; de lijst schakelt de tabel in en uit en stelt de lijnen tussen rijen, de lijnen tussen kolommen, de omtrek en de legendasleutels in, die de kleur van elke reeks naast zijn naam tonen; het wordt aangeboden voor kolom-, lijn- en gebiedsgrafieken), en **Trendlijn** (een lijn die laat zien waar de getallen naartoe gaan, eventueel met de vergelijking).
- **Indelingen** stelt meerdere onderdelen in één keer in, zoals de titel, legenda, labels en rasterlijnen.
- **Kleuren** geeft de reeksen een nieuwe set kleuren. **Stijlen** geeft de hele grafiek een uiterlijk, zoals effen, strak, donker of zacht.
- **Rijen en kolommen omwisselen** draait de getallen om: de reeksen worden de woorden onder de punten, en die woorden worden de reeksen.
- **Grafiekgegevens** toont de reeksen. Vink de reeksen aan die u wilt tekenen, wijzig hun namen en verplaats ze omhoog of omlaag.
- **Gegevens bewerken** opent de tabel met getallen.
- **Grafiektype** toont een beeld van elke soort. Kies één soort voor de hele grafiek, of kies een soort per reeks, zoals kolommen met een lijn erover.
- **Grafiekonderdeel opmaken** stelt de vulling en de lijn in van de pagina van de grafiek, van het diagramvlak (het vak waarin de markeringen staan), of van één reeks. Bij een lijn stelt het ook in of hij vloeiend is en welke markering bij elk punt staat.
- **Huidige selectie** toont de onderdelen van de grafiek: het grafiekgebied, het diagramvlak en elke reeks. Kies er een, dan opent **Selectie opmaken** het opmaakvenster bij dat onderdeel. **Terugzetten naar stijl** haalt weg wat op het gekozen onderdeel was ingesteld en geeft terug wat de stijl van de grafiek het geeft. Voor het grafiekgebied is dat de vulling, de lijn en de tekstkleur die een uiterlijk heeft ingesteld (de lichte tekst van het donkere uiterlijk gaat terug naar de tekstkleur van het thema). Voor het diagramvlak zijn dat de vulling en de lijn. Voor een reeks is dat de kleur (die de keuze in Kleuren of de stijl van de grafiek geeft), de omtrek, de markeringen zoals de soort grafiek ze heeft, en de kleuren van de punten; een vloeiende lijn blijft vloeiend als de soort grafiek dat is. Titels, de legenda, labels, assen, rasterlijnen en de gegevens worden niet gewijzigd, en een onderdeel dat al past, blijft ongewijzigd. Het is één stap van Ongedaan maken.
- **Horizontale as opmaken** en **Verticale as opmaken** stellen de laagste en hoogste getallen in, de grootte van elke stap, de volgorde, waar de andere as de as snijdt, het uiterlijk van de getallen en de streepjes.

## De knoppen naast een grafiek

Drie kleine knoppen staan rechts van een geselecteerde grafiek.

- **Grafiekelementen** (het plusteken) opent hetzelfde menu als **Grafiekonderdelen**.
- **Grafiekkleuren en -stijlen** (het kwastje) toont de kleursets en uiterlijken.
- **Grafiekfilters** (de trechter) toont de reeksen. Vink een reeks uit om hem uit het beeld te laten. Het bestand bewaart hem nog, dus hij komt terug wanneer u hem weer aanvinkt. Een grafiek houdt altijd minstens één reeks in beeld.

## Een grafiek opslaan in een OpenDocument-bestand

Slaat u het document op als **OpenDocument-tekst** (`.odt`), dan wordt elke grafiek als een eigen object opgeslagen, en opent die weer als een grafiek die u kunt wijzigen. De soort, getallen, titel, legenda, labels, kleuren, assen, rasterlijnen, tot vier trendlijnen per reeks en foutbalken blijven behouden. Een paar onderdelen passen niet in dat formaat, zoals een gegevenstabel, druppellijnen, hoog-laag-lijnen, op- en neerstaven en foutbalken waarvan u de bedragen hebt getypt. JeffWrite toont bij het opslaan wat er is weggelaten.

## Grafieken in andere documenten

JeffWrite toont de grafieken die een document bevat en bewaart ze zoals ze waren. Het kan de soort, titel, legenda en labels wijzigen van een grafiek die het volledig kan schrijven. Heeft een grafiek onderdelen die JeffWrite niet wijzigt, zoals speciale effecten, dan zegt het dat en laat het de grafiek met rust. Leest een grafiek zijn getallen uit een werkblad dat erbij is bewaard, dan kunt u alles wijzigen behalve de getallen.
