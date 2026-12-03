# Grafieken

<!-- keywords: grafiek, grafieken, diagram, kolomgrafiek, staafdiagram, lijngrafiek, cirkeldiagram, donut, gebied, spreidingsdiagram, grafiek invoegen, grafiekgegevens, gegevens bewerken, grafiektitel, legenda, gegevenslabels, grafiektype, diagramopmaak, assen, astitel, rasterlijnen, grafiekstijl, grafiekonderdelen, indelingen, kleuren, stijlen, rijen en kolommen omwisselen, type grafiek, as opmaken, foutbalken, trendlijn, grafiekfilters, grafiekelementen -->

Een **grafiek** maakt van getallen een beeld, zoals kolommen, een lijn of stukken van een cirkel. Dit onderwerp laat zien hoe u een grafiek in een document plaatst, hoe u de getallen invoert en hoe u de weergave wijzigt.

## Een grafiek invoegen

1. Plaats de invoegmarkering op de plek waar de grafiek moet komen.
2. Klik op **Invoegen > Grafiek** en kies een soort: kolom, gestapelde kolom, 100% gestapelde kolom, staaf, gestapelde staaf, lijn, lijn met markeringen, cirkel, donut, gebied, gestapeld gebied, spreiding, radar, radar met markeringen, gevulde radar, hoog-laag-slot, open-hoog-laag-slot, volume-hoog-laag-slot, volume-open-hoog-laag-slot, bel of bel met 3D-effect.

Een **voorraadgrafiek** toont koersen: per categorie een lijn van de hoogste tot de laagste koers, met een klein bolletje voor de slotkoers, of, als er een openingskoers is, een balk tussen de openings- en de slotkoers (licht bij een stijging, donker bij een daling). De grafiek wordt gemaakt uit uw kolommen precies zoals ze staan, van links naar rechts, en er wordt niet gecontroleerd of de getallen op hun plaats passen. Zet ze daarom in deze volgorde: hoog, laag en slot; opening, hoog, laag en slot; volume, hoog, laag en slot; of volume, opening, hoog, laag en slot. Staan de kolommen in een andere volgorde, dan wordt de grafiek toch getekend, maar betekenen de markeringen iets anders (het bolletje voor de slotkoers komt op de derde koloms kolom te staan, en de doos loopt van de eerste tot de laatste koerskolom). Bij een volume worden de volumes als kolommen op de linkeras afgelezen en de koersen op een tweede as rechts. Past het aantal kolommen niet bij de soort, dan zegt JeffOffice hoeveel er nodig zijn en wordt geen grafiek gemaakt.

Een **belgrafiek** toont drie getallen per punt: hoe ver het punt horizontaal staat (x), hoe hoog het staat (y) en hoe groot de bel is (grootte). Selecteer in JeffCrunch de cellen met de x-waarden in de eerste kolom en daarna voor elke reeks een kolom met y-waarden en een kolom met groottes, zodat de kolommen na de eerste per twee komen. Een laatste losse kolom is een reeks waarvan alle bellen even groot zijn (hetzelfde werkt, op zijn kant gelegd, ook met rijen). Met alleen twee kolommen zijn alle bellen even groot. Een enkele kolom of rij wordt geweigerd met een melding, en er wordt geen grafiek gemaakt. In Write, Deck en Pub zet **Gegevens bewerken** eerst de x-getallen, en daarnaast per reeks de y-getallen en de groottes. De grootste bel is ongeveer een kwart van de hoogte van het plotgebied, en elke andere bel wordt zo getekend dat haar oppervlak, en niet haar breedte, evenredig is met haar grootte. Een bel met grootte 0, zonder grootte of met een grootte die geen getal is, wordt niet getekend, en een negatieve bel ook niet, tenzij u negatieve bellen laat zien. Een negatieve bel die wel wordt getoond, is wit met een dunne zwarte omtrek en zo groot als haar grootte zonder het minteken. De assen worden zo breed gemaakt dat geen bel wordt afgesneden, tenzij u ze vastzet; dan worden de bellen afgesneden aan de rand van het plotgebied. Het **3D-effect** schaduwt elke bel als een bol; de bellen blijven platte cirkels. Om te wijzigen hoe de bellen worden getekend, klikt u op de knop **Grafiekelementen** (+) en kiest u **Bellen**: **Schaal belgrootte** bepaalt hoe groot de grootste bel is, van 0 tot 300 procent (100 is de gewone grootte, en de bellen groeien langzamer dan het getal), **Negatieve bellen tonen** tekent de bellen met een negatieve grootte, en **Oppervlak is de grootte** of **Breedte is de grootte** bepaalt wat de grootte is. **Rijen en kolommen omwisselen** wordt niet aangeboden voor een belgrafiek, omdat haar x-getallen, y-getallen en groottes niet van dezelfde soort zijn. Als u een grafiek in een belgrafiek verandert, komen de punten op hun categorienummers te staan (of 1, 2, 3 bij woorden) en krijgen ze één grootte; verandert u terug, dan blijven de groottes behouden. Belgrafieken worden getekend met een deel van hun bellen als er meer zijn dan een afbeelding kan tonen; de grootste worden altijd behouden.

Een **gestapelde** grafiek stapelt de reeksen op elkaar. Een **100% gestapelde** grafiek maakt elke stapel even hoog, zodat u aandelen ziet. Een **spreidingsdiagram** zet elk punt waar de twee getallen aangeven.

De grafiek komt met voorbeeldgetallen, op de tekstregel, als een grote letter. Het tabblad **Diagramopmaak** wordt geopend.

## Een grafiek uit een bestand halen

Plaats de invoegmarkering op de plek waar de grafiek moet komen en klik op **Invoegen > Grafiek > Uit bestand**. Kies een presentatie (.pptx), een document (.docx) of een werkmap (.xlsx). Bevat het bestand één grafiek, dan wordt die ingevoegd. Bevat het er meer, dan toont een lijst waar elke grafiek staat (de dia, het blad of de alinea waarna hij volgt). Kies er één en klik op **OK**. Er worden ten hoogste de eerste 200 grafieken getoond; de lijst meldt wanneer er meer zijn.

- De grafiek komt op de tekstregel, als één stap die ongedaan kan worden gemaakt.
- Een grafiek uit een presentatie of een document komt met zijn werkmap. Kan het raster de getallen bevatten, dan wijzigt **Gegevens bewerken** de cellen, zoals bij elke grafiek die een werkmap heeft.
- Een grafiek uit een werkmap komt met de getallen die hij toont, niet met de cellen van de werkmap, en de statusbalk zegt dat. Kan het raster die getallen bevatten, dan wijzigt **Gegevens bewerken** ze hier, en nooit de werkmap.
- De grafiek is een kopie. Er blijft geen koppeling met het bestand bestaan, en een latere wijziging in het bestand bereikt de grafiek niet. Een werkmap die de grafiek met een bestandsnaam of webadres aanduidt, wordt nooit geopend: de grafiek houdt de getallen die hij toont.
- Een document bewaart ten hoogste 300 grafiekwerkmappen en 64 MB aan alle onderdelen daarvan. Een grafiek daarboven komt met de getallen die hij toont, en de statusbalk zegt dat.
- Sommige grafieken komen alleen-lezen binnen: de grafiek wordt getoond zoals hij is, de getallen kunnen hier niet worden gewijzigd, en de statusbalk zegt waarom. De opdrachten voor de getallen zijn grijs, en hun infoteksten zeggen hetzelfde.
- Een grafiek van een soort die nog niet kan worden getekend, wordt weergegeven in de lijst, maar het kiezen ervan voegt niets in, en er verschijnt een melding.

## Uw eigen getallen invoeren

Selecteer de grafiek en klik op **Diagramopmaak > Gegevens bewerken**. Er opent een tabel.

- De eerste kolom bevat de woorden onder de punten (de **categorieën**), zoals de maanden.
- De eerste rij bevat de naam van elke **reeks**, dat is één set getallen, zoals één product.
- De overige cellen bevatten de getallen.

Klik op **Rij toevoegen** of **Kolom toevoegen** voor meer, of op **Laatste rij verwijderen** of **Laatste kolom verwijderen** voor minder. Klik op **OK**. Is een cel geen getal, dan wordt de grafiek niet gewijzigd en vertelt de statusbalk u om welke rij het gaat. Een grafiek kan tot 200 categorieën en 24 reeksen hebben.

Bij een spreidingsdiagram bevat de eerste kolom de getallen die de punten van links naar rechts plaatsen.

Een grafiek die u hier maakt, bewaart ook een kleine werkmap (een spreadsheetbestand) in uw bestand, met dezelfde woorden en getallen, zodat een ander programma de gegevens van de grafiek kan openen. De woorden in een grafiek bewaren ten hoogste 256 tekens, en een regeleinde of ander besturingsteken wordt een spatie. Een reeks zonder naam heet **Reeks1**, **Reeks2**, enzovoort. Heeft het document al het maximale aantal werkmappen, dan zegt de statusbalk dat een grafiek zijn werkmap niet kon bewaren, en houdt de grafiek zijn getallen in zichzelf.

## Grafieken die door een ander programma zijn opgeslagen

Sommige grafieken die andere programma's hebben opgeslagen, bewaren hun getallen in een kleine **werkmap** (een spreadsheetbestand) die in uw bestand is opgenomen. Selecteer zo'n grafiek en klik op **Diagramopmaak > Gegevens bewerken**. De tabel toont de cellen van die werkmap die de grafiek gebruikt. Wijzig een getal, een naam onder een punt of de naam van een reeks en klik op **OK**. De wijziging gaat tegelijk in de werkmap en in de grafiek, als één stap die ongedaan kan worden gemaakt, zodat andere programma's de nieuwe getallen ook tonen.

U kunt bij zo'n grafiek geen rij of kolom toevoegen of verwijderen, en **Grafiekgegevens** en **Rijen en kolommen omwisselen** zijn grijs, omdat de grafiek aan die cellen is gekoppeld. Hetzelfde geldt wanneer de grafiek cellen in een ander bestand leest, in een blok dat geen enkele kolom of rij is, of in cellen die een formule, een datum of woorden bevatten waar een getal hoort. De opdracht is dan grijs, en de infotekst zegt waarom.

## De weergave wijzigen

Deze opdrachten staan op het tabblad **Diagramopmaak**. Elk is één stap die ongedaan kan worden gemaakt, en de grafiek behoudt zijn kleuren en de rest van zijn weergave.

- **Grafiektype wijzigen** zet de grafiek om in een andere soort met dezelfde getallen. Bij omzetten naar een voorraadsoort moeten de reeksen in de volgorde staan die die soort vraagt; staan ze niet zo, dan vertelt de opdracht de volgorde en blijft de grafiek ongewijzigd.
- **Grafiektitel** toont of verbergt de titel. **Grafiektitel bewerken** wijzigt de woorden.
- **Legenda** is de sleutel die aangeeft welke kleur bij welke reeks hoort. Plaats hem rechts, boven, links of onder, of verwijder hem.
- **Assen** toont of verbergt de regel met woorden onder de grafiek (de **categorieën**) en de regel met getallen ernaast (de **waarden**), en stelt voor elk een titel in. Een cirkeldiagram heeft geen assen.
- **Rasterlijnen** trekt lichte lijnen over de grafiek om het volgen van de getallen te vergemakkelijken. De **hoofd**lijnen staan bij de hoofdgetallen aan de zijkant, en de **hulp**lijnen staan daartussen.
- **Grafiekstijlen** kiest een van acht algemene stijlen.
- **Gegevenslabels** schrijft elk getal bij zijn kolom, punt of stuk.
- **Terugloop tekst**, **Alternatieve tekst** en **Hoogte** en **Breedte** werken zoals bij afbeeldingen. Zie [Afbeeldingen toevoegen en wijzigen](pictures).

## Het tabblad Grafiek

Selecteer een grafiek en het tabblad **Grafiek** opent naast het tabblad **Diagramopmaak**. Alles erop wijzigt de grafiek in één stap die ongedaan kan worden gemaakt.

- **Grafiekonderdelen** voegt een onderdeel van de grafiek toe, verwijdert het of plaatst het: **Assen**, **Astitels**, **Grafiektitel**, **Gegevenslabels** (wat ze tonen, waar ze staan en het teken ertussen), **Rasterlijnen**, **Legenda**, **Foutbalken** (korte balken die aangeven hoeveel een getal er naast kan zitten), **Lijnen** (druppellijnen, hoog-laag-lijnen en op- en neerstaven) , **Gegevenstabel** (een raster met de getallen onder de grafiek, met een kolom per categorie; de lijst schakelt de tabel in en uit en stelt de lijnen tussen rijen, de lijnen tussen kolommen, de omtrek en de legenda-sleutels in, die de kleur van elke reeks naast de naam tonen; het wordt aangeboden bij kolom-, lijn- en gebiedsgrafieken) en **Trendlijn** (een lijn die laat zien waar de getallen naartoe gaan, desgewenst met de vergelijking).
- **Indelingen** stelt meerdere onderdelen tegelijk in, zoals de titel, legenda, labels en rasterlijnen.
- **Kleuren** geeft de reeksen een nieuwe set kleuren. **Stijlen** geeft de hele grafiek een uitstraling, zoals eenvoudig, strak, donker of zacht.
- **Rijen en kolommen omwisselen** draait de getallen om: de reeksen worden de woorden onder de punten, en die woorden worden de reeksen.
- **Grafiekgegevens** toont de reeksen. Vink de reeksen aan die getekend moeten worden, wijzig hun namen en verplaats ze omhoog of omlaag.
- **Grafiektype** toont een voorbeeld van elke soort. Kies één soort voor de hele grafiek, of kies per reeks een soort, zoals kolommen met een lijn erover.
- **Gegevensreeks opmaken** stelt de vulling en de lijn van de pagina van de grafiek in, van het plotgebied (het vak waarin de markeringen staan) of van één reeks. Bij een lijn stelt het ook in of de lijn glad is en welke markering op elk punt staat.
- **Huidige selectie** toont de onderdelen van de grafiek: het grafiekgebied, het plotgebied en elke reeks. Kies er een, dan opent **Selectie opmaken** het opmaakvenster bij dat onderdeel. **Terugzetten naar stijl** haalt weg wat op het gekozen onderdeel is ingesteld en geeft wat de stijl van de grafiek het geeft. Voor het grafiekgebied is dat de vulling, de lijn en de tekstkleur die een stijl heeft ingesteld (de lichte tekst van de donkere stijl gaat terug naar de tekstkleur van het thema). Voor het plotgebied zijn dat de vulling en de lijn. Voor een reeks is dat de kleur (die de keuze Kleuren of de stijl van de grafiek geeft), de omtrek, de markeringen zoals die bij de soort grafiek horen, en de kleuren van de punten; een gladde lijn blijft gelijk als de soort grafiek een gladde is. Titels, legenda, labels, assen, rasterlijnen en gegevens worden niet gewijzigd, en een onderdeel dat al overeenkomt, wordt niet aangeraakt. Het is één stap van Ongedaan maken.
- **As horizontaal opmaken** en **As verticaal opmaken** stellen de laagste en hoogste getallen in, de grootte van elke stap, de volgorde, waar de andere as de as snijdt, het uiterlijk van de getallen en de streepjes.

## De knoppen naast een grafiek

Drie kleine knoppen staan rechts van een geselecteerde grafiek.

- **Grafiekelementen** (het plusteken) opent hetzelfde menu als **Grafiekonderdelen**.
- **Grafiekkleuren en -stijlen** (het kwastje) toont de kleurensets en stijlen.
- **Grafiekfilters** (de trechter) toont de reeksen. Haal het vinkje weg bij een reeks om haar uit de afbeelding te laten. Het bestand bewaart haar wel, dus ze komt terug als u het vinkje weer zet. Een grafiek houdt altijd ten minste één reeks in beeld.

## Een grafiek opslaan in een OpenDocument-bestand

Slaat u het document op als **OpenDocument-tekst** (`.odt`), dan wordt elke grafiek als eigen object opgeslagen en opent weer als een grafiek die u kunt wijzigen. De soort, getallen, titel, legenda, labels, kleuren, assen, rasterlijnen, tot vier trendlijnen per reeks en foutbalken blijven behouden. Een paar onderdelen passen niet in dat formaat, zoals een gegevenstabel, druppellijnen, hoog-laag-lijnen, op- en neerstaven en foutbalken waarvan u de bedragen zelf hebt getypt. JeffWrite toont bij het opslaan wat er is weggelaten.

## Grafieken in andere documenten

JeffWrite toont de grafieken die een document bevat en bewaart ze zoals ze waren. Het kan de soort, titel, legenda en labels van een grafiek wijzigen die het geheel kan schrijven. Heeft een grafiek onderdelen die JeffWrite niet wijzigt, zoals speciale effecten, dan zegt het dat en laat de grafiek met rust. Leest een grafiek zijn getallen uit een werkblad dat erbij is bewaard, dan kunt u alles wijzigen behalve de getallen.
