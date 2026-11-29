# Grafieken
<!-- keywords: grafiek, grafieken, diagram, kolomgrafiek, staafdiagram, lijngrafiek, cirkeldiagram, donut, gebied, spreidingsdiagram, grafiek invoegen, grafiekgegevens, gegevens bewerken, grafiektitel, legenda, gegevenslabels, grafiektype, grafiekopmaak, assen, astitel, rasterlijnen, grafiekstijl, grafiekonderdelen, indelingen, kleuren, stijlen, grafiekgegevens, rijen en kolommen wisselen, type grafiek, as opmaken, foutbalken, trendlijn, grafiekfilters, grafiekelementen -->

Een **grafiek** maakt van getallen een afbeelding, zoals kolommen, een lijn of stukken van een cirkel. In dit onderwerp leest u hoe u een grafiek in een document plaatst, hoe u er uw eigen getallen in typt en hoe u de vormgeving aanpast.

## Een grafiek invoegen

1. Plaats de invoegmarkering waar de grafiek moet komen.
2. Klik op **Invoegen > Grafiek** en kies een soort: kolom, gestapelde kolom, 100% gestapelde kolom, staaf, gestapelde staaf, lijn, lijn met markeringen, cirkel, donut, gebied, gestapeld gebied, spreiding, radar, radar met markeringen, gevulde radar, hoog-laag-slot, open-hoog-laag-slot, volume-hoog-laag-slot, volume-open-hoog-laag-slot, bel of bel met 3D-effect.

Een **voorraadgrafiek** toont koersen: per categorie een lijn van de hoogste tot de laagste koers, met een kleine stip voor de slotkoers, of, waar een openingskoers is, een balk tussen de opening en de slotkoers (licht bij een stijging, donker bij een daling). De grafiek wordt gemaakt van uw kolommen precies zoals ze zijn, van links naar rechts, en er wordt niet gecontroleerd of de getallen bij hun plaats passen. Zet ze daarom in deze volgorde: hoog, laag en slot; open, hoog, laag en slot; volume, hoog, laag en slot; of volume, open, hoog, laag en slot. Staan de kolommen in een andere volgorde, dan wordt de grafiek toch getekend, maar betekenen de markeringen iets anders (de stip voor de slotkoers komt dan op de derde koloms, en de balk loopt van de eerste tot de laatste koloms). Bij een volume worden de volumes op de linker as afgelezen en de koersen op een tweede as rechts. Past het aantal kolommen niet bij de soort, dan geeft JeffOffice aan hoeveel er nodig zijn en wordt er geen grafiek gemaakt.

Een **bellengrafiek** toont bij elk punt drie getallen: hoe ver het naar rechts staat (x), hoe hoog het staat (y) en hoe groot de bel is (grootte). Selecteer in JeffCrunch de cellen met de x-waarden in de eerste kolom en daarna, voor elke reeks, een kolom met y-waarden en een kolom met groottes, zodat de kolommen na de eerste in paren komen. Een laatste losse kolom is een reeks waarvan alle bellen even groot zijn (hetzelfde werkt, gedraaid, ook in rijen). Met alleen twee kolommen is elke bel even groot. Een enkele kolom of rij wordt geweigerd met een melding en er wordt geen grafiek gemaakt. In Write, Deck en Pub toont **Gegevens bewerken** eerst de x-getallen en daarna, naast elkaar, per reeks de y-getallen en de groottes. De grootste bel is ongeveer een kwart van de hoogte van het vlak van de grafiek, en elke andere bel wordt zo getekend dat haar oppervlak, en niet haar breedte, evenredig is aan de grootte. Een bel met grootte 0, zonder grootte of met een grootte die geen getal is, wordt niet getekend, en een negatieve bel ook niet, tenzij u negatieve bellen laat tonen. Een getoonde negatieve bel is wit met een dunne zwarte omtrek en even groot als haar grootte zonder het minteken. De assen worden zo breed gemaakt dat geen enkele bel wordt afgesneden, tenzij u ze vastzet; dan worden de bellen afgesneden aan de rand van het vlak. Het **3D-effect** schaduwt elke bel als een bal; de bellen blijven platte cirkels. Om de bellen anders te laten tekenen, klikt u op de knop **Grafiekelementen** (+) en kiest u **Bellen**: **Schaal belgrootte** bepaalt hoe groot de grootste bel is, van 0 tot 300 procent (100 is de gebruikelijke grootte, en de bellen groeien langzamer dan het getal), **Negatieve bellen tonen** tekent de bellen met een negatieve grootte, en **Grootte is het oppervlak** of **Grootte is de breedte** bepaalt wat de grootte betekent. **Rijen en kolommen wisselen** wordt bij een bellengrafiek niet aangeboden, omdat de x-getallen, y-getallen en groottes niet van dezelfde soort zijn. Als u een grafiek in een bellengrafiek verandert, worden de punten gezet op hun categorienummers (of 1, 2, 3 bij woorden) en krijgen ze één grootte; bij terugzetten blijven de groottes behouden. Bellengrafieken worden getekend met een deel van hun bellen als er meer zijn dan een afbeelding kan tonen; de grootste blijven altijd behouden.

Een **gestapelde** grafiek stapelt de reeksen op elkaar. Een **100% gestapelde** grafiek maakt elke stapel even hoog, zodat u aandelen ziet. Een **spreidingsdiagram** zet elk punt waar de twee getallen het aangeven.

De grafiek komt met voorbeeldgetallen, op de tekstregel, als een grote letter. Het tabblad **Grafiekopmaak** wordt geopend.

## Uw eigen getallen typen

Selecteer de grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. Er wordt een tabel geopend.

- De eerste kolom bevat de woorden onder de punten (de **categorieën**), zoals de maanden.
- De eerste rij bevat de naam van elke **reeks**, dat is een set getallen, zoals één product.
- De overige cellen bevatten de getallen.

Klik op **Rij toevoegen** of **Kolom toevoegen** voor meer, of op **Laatste rij verwijderen** of **Laatste kolom verwijderen** voor minder. Klik op **OK**. Is een cel geen getal, dan wordt de grafiek niet gewijzigd en vertelt de statusbalk u om welke rij het gaat. Een grafiek kan maximaal 200 categorieën en 24 reeksen hebben.

Bij een spreidingsdiagram bevat de eerste kolom de getallen die de punten van links naar rechts plaatsen.

## Grafieken die door een ander programma zijn opgeslagen

Sommige grafieken die andere programma's hebben opgeslagen, bewaren hun getallen in een kleine **werkmap** (een spreadsheetbestand) in uw bestand. Selecteer zo'n grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. De tabel toont de cellen van die werkmap die de grafiek leest. Wijzig een getal, een naam onder een punt of de naam van een reeks en klik op **OK**. De wijziging gaat tegelijk naar de werkmap en naar de grafiek, als één stap die u ongedaan kunt maken, zodat andere programma's de nieuwe getallen ook tonen.

U kunt bij zo'n grafiek geen rij of kolom toevoegen of verwijderen, en **Grafiekgegevens** en **Rijen en kolommen wisselen** zijn grijs, omdat de grafiek aan die cellen is gekoppeld. Hetzelfde geldt wanneer de grafiek cellen in een ander bestand leest, in een blok dat niet één kolom of één rij is, of in cellen die een formule, een datum of woorden bevatten waar een getal hoort. De opdracht is grijs, en de tip zegt waarom.

## De vormgeving aanpassen

Deze opdrachten staan op het tabblad **Grafiekopmaak**. Elke opdracht is één stap die u ongedaan kunt maken, en de grafiek behoudt zijn kleuren en de rest van zijn uiterlijk.

- **Grafiektype wijzigen** zet de grafiek om in een andere soort met dezelfde getallen. Bij een wijziging naar een voorraadsoort moeten de reeksen van de grafiek in de volgorde staan die die soort vraagt; is dat niet zo, dan wordt de volgorde gemeld en blijft de grafiek ongewijzigd.
- **Grafiektitel** toont of verbergt de titel. **Grafiektitel bewerken** wijzigt de tekst ervan.
- **Legenda** is de sleutel die aangeeft welke kleur bij welke reeks hoort. Zet hem rechts, boven, links of onder, of verwijder hem.
- **Assen** toont of verbergt de regel met woorden onder de grafiek (de **categorieën**) en de regel met getallen ernaast (de **waarden**), en stelt een titel voor elk in. Een cirkeldiagram heeft geen assen.
- **Rasterlijnen** tekent flauwe lijnen over de grafiek om het volgen van de getallen te vergemakkelijken. De **hoofdlijnen** staan bij de hoofdgetallen aan de zijkant, en de **hulplijnen** staan daartussen.
- **Grafiekstijlen** kiest een van acht algemene stijlen.
- **Gegevenslabels** schrijft elk getal op zijn kolom, punt of stuk.
- **Tekstterugloop**, **Alternatieve tekst** en **Hoogte** en **Breedte** werken zoals bij afbeeldingen. Zie [Afbeeldingen toevoegen en wijzigen](pictures).

## Het tabblad Grafiek

Selecteer een grafiek en het tabblad **Grafiek** wordt naast het tabblad **Grafiekopmaak** geopend. Alles op dit tabblad wijzigt de grafiek in één stap die u ongedaan kunt maken.

- **Grafiekonderdelen** voegt een onderdeel van de grafiek toe, neemt het weg of plaatst het: **Assen**, **Astitels**, **Grafiektitel**, **Gegevenslabels** (wat ze bevatten, waar ze staan en het teken ertussen), **Rasterlijnen**, **Legenda**, **Foutbalken** (korte balken die aangeven hoeveel een getal af kan wijken), **Lijnen** (druppellijnen, hoog-laag-lijnen en op- en neerstaven) en **Gegevenstabel** (een raster met de getallen onder de grafiek, met een kolom voor elke categorie; de lijst schakelt de tabel in en uit en stelt de lijnen tussen rijen, de lijnen tussen kolommen, de omtrek en de legendasleutels in, die de kleur van elke reeks naast de naam tonen; deze wordt aangeboden bij kolom-, lijn- en gebiedsgrafieken) en **Trendlijn** (een lijn die aangeeft waar de getallen naartoe gaan, eventueel met de vergelijking erbij).
- **Indelingen** stelt meerdere onderdelen tegelijk in, zoals de titel, de legenda, de labels en de rasterlijnen.
- **Kleuren** geeft de reeksen een nieuwe set kleuren. **Stijlen** geeft de hele grafiek een uiterlijk, zoals eenvoudig, strak, donker of zacht.
- **Rijen en kolommen wisselen** draait de getallen om: de reeksen worden de woorden onder de punten, en die woorden worden de reeksen.
- **Grafiekgegevens** toont de reeksen. Vink aan welke u wilt tekenen, wijzig hun namen en verplaats ze omhoog of omlaag.
- **Gegevens bewerken** opent de tabel met getallen.
- **Grafiektype** toont een voorbeeld van elke soort. Kies één soort voor de hele grafiek, of kies een soort per reeks, zoals kolommen met een lijn erboven.
- **Grafiekonderdeel opmaken** stelt de opvulling en de lijn in van de pagina van de grafiek, van het vlak (het kader waarin de markeringen staan) of van één reeks. Bij een lijn bepaalt het ook of de lijn glad is en welke markering bij elk punt staat.
- **Huidige selectie** toont de onderdelen van de grafiek: het grafiekgebied, het vlak en elke reeks. Kies er een, dan opent **Selectie opmaken** het opmaakvenster bij dat onderdeel. **Terugzetten naar stijl** haalt weg wat op het gekozen onderdeel was ingesteld en geeft terug wat de stijl van de grafiek het geeft. Voor het grafiekgebied is dat de opvulling, de lijn en de tekstkleur die een uiterlijk heeft ingesteld (de lichte tekst van het donkere uiterlijk gaat terug naar de tekstkleur van het thema). Voor het vlak zijn dat de opvulling en de lijn. Voor een reeks is dat de kleur (die de keuze Kleuren of de stijl van de grafiek geeft), de omtrek, de markeringen zoals de soort grafiek ze heeft, en de kleuren van de punten; een gladde lijn blijft glad als de soort grafiek dat is. Titels, de legenda, labels, assen, rasterlijnen en de gegevens blijven ongewijzigd, en een onderdeel dat al past, verandert niet. Het is één stap van Ongedaan maken.
- **Horizontale as opmaken** en **Verticale as opmaken** stellen de laagste en hoogste getallen in, de grootte van elke stap, de volgorde, het punt waarop de andere as de as kruist, het uiterlijk van de getallen en de streepjes.

## De knoppen naast een grafiek

Drie kleine knoppen staan rechts van een geselecteerde grafiek.

- **Grafiekelementen** (het plusteken) opent hetzelfde menu als **Grafiekonderdelen**.
- **Grafiekkleuren en -stijlen** (het kwastje) toont de kleursets en uiterlijken.
- **Grafiekfilters** (de trechter) toont de reeksen. Haal het vinkje weg bij een reeks om die uit de afbeelding te laten. Het bestand bewaart de reeks wel, dus die keert terug als u het vinkje weer zet. Een grafiek houdt altijd minstens één reeks zichtbaar.

## Een grafiek opslaan in een OpenDocument-bestand

Als u het document opslaat als **OpenDocument-tekst** (`.odt`), wordt elke grafiek als eigen object opgeslagen en opent die weer als grafiek die u kunt wijzigen. De soort, getallen, titel, legenda, labels, kleuren, assen, rasterlijnen, tot vier trendlijnen per reeks en foutbalken blijven behouden. Een paar onderdelen passen niet in dat formaat, zoals een gegevenstabel, druppellijnen, hoog-laag-lijnen, op- en neerstaven en foutbalken waarvan u de bedragen zelf hebt getypt. JeffWrite somt bij het opslaan op wat is weggelaten.

## Grafieken in andere documenten

JeffWrite toont de grafieken die een document bevat en bewaart ze zoals ze waren. Het kan de soort, titel, legenda en labels wijzigen van een grafiek die het volledig kan schrijven. Heeft een grafiek onderdelen die JeffWrite niet wijzigt, zoals speciale effecten, dan meldt het dat en laat het de grafiek ongemoeid. Leest een grafiek zijn getallen uit een werkblad dat erbij is opgeslagen, dan kunt u alles wijzigen behalve de getallen.
