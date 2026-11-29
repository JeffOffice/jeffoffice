# Grafieken

<!-- keywords: grafiek, grafieken, diagram, kolomgrafiek, staafgrafiek, lijngrafiek, cirkeldiagram, donut, gebied, spreidingsdiagram, grafiek invoegen, grafiekgegevens, gegevens bewerken, grafiektitel, legenda, gegevenslabels, grafiektype, grafiekopmaak, assen, astitel, rasterlijnen, grafiekstijl, grafiekonderdelen, indelingen, kleuren, uiterlijken, grafiekgegevens, rijen en kolommen omwisselen, grafiektype, as opmaken, foutbalken, trendlijn, grafiekfilters, grafiekelementen -->

Een **grafiek** zet getallen om in een beeld, zoals kolommen, een lijn of stukken van een cirkel. Dit onderwerp laat zien hoe u een grafiek op een dia plaatst, hoe u de getallen intypt en hoe u het uiterlijk ervan wijzigt.

## Een grafiek op een dia plaatsen

1. Ga naar de dia waarop de grafiek moet komen.
2. Klik op **Invoegen > Grafiek** en kies een soort: kolom, gestapelde kolom, 100% gestapelde kolom, staaf, gestapelde staaf, lijn, lijn met markeringen, cirkel, donut, gebied, gestapeld gebied, spreiding, radar, radar met markeringen, gevulde radar, hoog-laag-slot, open-hoog-laag-slot, volume-hoog-laag-slot, volume-open-hoog-laag-slot, bel of bel met 3D-effect.

Een **koersgrafiek** toont prijzen: voor elke categorie een lijn van de hoogste tot de laagste prijs, met een klein bolletje voor de slotkoers, of, als er een openingskoers is, een staaf tussen de opening en de slotkoers (licht bij een stijging, donker bij een daling). De grafiek wordt gemaakt van uw kolommen precies zoals ze staan, van links naar rechts, en er wordt niet gecontroleerd of de getallen bij hun plek passen. Zet ze daarom in deze volgorde: hoog, laag en slot; open, hoog, laag en slot; volume, hoog, laag en slot; of volume, open, hoog, laag en slot. Staan de kolommen in een andere volgorde, dan wordt de grafiek toch getekend, maar betekenen de markeringen iets anders (het bolletje voor de slotkoers komt op de derde prijskolom, en de staaf loopt van de eerste tot de laatste prijskolom). Bij een volume worden de volumes op de linker-as afgelezen en de prijzen op een tweede as rechts. Past het aantal kolommen niet bij de soort, dan meldt JeffOffice hoeveel er nodig zijn en wordt er geen grafiek gemaakt.

Een **bellengrafiek** toont bij elk punt drie getallen: hoe ver het horizontaal ligt (x), hoe hoog het ligt (y) en hoe groot de bel is (grootte). In JeffCrunch selecteert u de cellen met de x-waarden in de eerste kolom en daarna, voor elke reeks, een kolom met y-waarden en een kolom met groottes, zodat de kolommen na de eerste steeds in paren komen. Een laatste kolom die overblijft, is een reeks waarvan alle bellen even groot zijn (hetzelfde werkt, gedraaid, ook in rijen). Met alleen twee kolommen is elke bel even groot. Een enkele kolom of rij wordt geweigerd met een melding en er wordt geen grafiek gemaakt. In Write, Deck en Pub toont **Gegevens bewerken** eerst de x-getallen en daarna, naast elkaar, de y-getallen van elke reeks en de groottes ervan. De grootste bel is ongeveer een kwart van de hoogte van het vlak van de grafiek, en elke andere bel wordt zo getekend dat haar oppervlak, niet haar breedte, in verhouding staat tot de grootte. Een bel met grootte 0, zonder grootte of met een grootte die geen getal is, wordt niet getekend, en een negatieve evenmin, tenzij u negatieve bellen laat zien. Een negatieve bel die wel wordt getoond, is wit met een dunne zwarte omtrek en even groot als de grootte zonder het minteken. De assen worden zo breed gemaakt dat geen bel wordt afgesneden, tenzij u ze vastzet; dan worden de bellen afgesneden aan de rand van het vlak. Het **3D-effect** schaduwt elke bel als een bol; de bellen blijven platte cirkels. Om te wijzigen hoe de bellen worden getekend, klikt u op de knop **Grafiekelementen** (+) en kiest u **Bellen**: **Schaal belgrootte** bepaalt hoe groot de grootste bel is, van 0 tot 300 procent (100 is de gebruikelijke grootte, en de bellen groeien langzamer dan het getal), **Negatieve bellen tonen** tekent de bellen met een negatieve grootte, en **Oppervlak is de grootte** of **Breedte is de grootte** bepaalt wat de grootte is. **Rijen en kolommen omwisselen** wordt niet aangeboden bij een bellengrafiek, omdat de x-getallen, y-getallen en groottes niet van dezelfde soort zijn. Als u een grafiek in een bellengrafiek verandert, krijgen de punten hun categorienummer als x-waarde (of 1, 2, 3 bij woorden) en één gelijke grootte. Verandert u hem weer terug, dan blijven de groottes behouden. Bellengrafieken worden getekend met een deel van de bellen wanneer er meer zijn dan een afbeelding kan tonen; de grootste blijven altijd behouden.

Een **gestapelde** grafiek stapelt de reeksen op elkaar. Een **100% gestapelde** grafiek maakt elke stapel even hoog, zodat u aandelen ziet. Een **spreidingsdiagram** zet elk punt waar de twee getallen het aangeven.

De grafiek verschijnt met voorbeeldgetallen in het midden van de dia en het tabblad **Grafiekopmaak** wordt geopend. Een grafiek is een object, zoals een afbeelding of vorm: sleep hem om hem te verplaatsen, sleep een greep om het formaat te wijzigen (de grafiek wordt opnieuw getekend zodat de tekst de juiste vorm houdt) en draai hem met **Draaien** in de groep **Tekenen** op het tabblad **Start**.

## Uw eigen getallen intypen

Selecteer de grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. Er wordt een tabel geopend.

- De eerste kolom bevat de woorden onder de punten (de **categorieën**), zoals de maanden.
- De eerste rij bevat de naam van elke **reeks**, dat is één set getallen, zoals één product.
- De overige cellen bevatten de getallen.

Klik op **Rij toevoegen** of **Kolom toevoegen** voor meer, of op **Laatste rij verwijderen** of **Laatste kolom verwijderen** voor minder. Klik op **OK**. Als een cel geen getal is, wordt de grafiek niet gewijzigd en de statusbalk vertelt in welke rij het probleem zit. Een grafiek kan tot 200 categorieën en 24 reeksen hebben.

Bij een spreidingsdiagram bevat de eerste kolom de getallen die de punten van links naar rechts plaatsen.

## Grafieken die door een ander programma zijn opgeslagen

Sommige grafieken die andere programma's hebben opgeslagen, bewaren hun getallen in een kleine **werkmap** (een spreadsheetbestand) die in uw bestand is opgeslagen. Selecteer zo'n grafiek en klik op **Grafiekopmaak > Gegevens bewerken**. De tabel toont de cellen van die werkmap die de grafiek leest. Wijzig een getal, een naam onder een punt of de naam van een reeks en klik op **OK**. De wijziging gaat tegelijk naar de werkmap en naar de grafiek, als één stap die ongedaan kan worden gemaakt, zodat andere programma's de nieuwe getallen ook tonen.

U kunt bij zo'n grafiek geen rij of kolom toevoegen of verwijderen, en **Grafiekgegevens** en **Rijen en kolommen omwisselen** zijn grijs, omdat de grafiek aan die cellen is gekoppeld. Hetzelfde geldt wanneer de grafiek cellen in een ander bestand leest, in een blok dat geen enkele kolom of rij is, of in cellen die een formule, een datum of woorden bevatten waar een getal hoort. De opdracht is grijs en de tip erbij zegt waarom.

## Het uiterlijk wijzigen

Deze opdrachten staan op het tabblad **Grafiekopmaak**. Elke opdracht is één stap die ongedaan kan worden gemaakt, en de grafiek behoudt zijn kleuren en de rest van het uiterlijk.

- **Grafiektype wijzigen** zet de grafiek om in een andere soort met dezelfde getallen. Bij een wisseling naar een koersgrafiek moeten de reeksen in de volgorde staan die die soort vraagt; is dat niet zo, dan vertelt de melding die volgorde en blijft de grafiek ongewijzigd.
- **Grafiektitel** toont of verbergt de titel. **Grafiektitel bewerken** wijzigt de tekst ervan.
- **Legenda** is de sleutel die aangeeft welke kleur bij welke reeks hoort. Zet hem rechts, boven, links of onder, of haal hem weg.
- **Assen** toont of verbergt de lijn met woorden onder de grafiek (de **categorieën**) en de lijn met getallen ernaast (de **waarden**), en stelt voor elk een titel in. Een cirkeldiagram heeft geen assen.
- **Rasterlijnen** trekt lichte lijnen over de grafiek om het volgen van de getallen te vergemakkelijken. De **hoofdlijnen** staan bij de hoofdgetallen aan de zijkant, de **hulplijnen** staan daartussen.
- **Grafiekstijlen** kiest een van acht algemene stijlen.
- **Gegevenslabels** schrijft elk getal bij zijn kolom, punt of plak.

## Het tabblad Grafiek

Selecteer een grafiek en het tabblad **Grafiek** wordt geopend naast het tabblad **Grafiekopmaak**. Alles wat hier staat, wijzigt de grafiek in één stap die u ongedaan kunt maken.

- **Grafiekonderdelen** voegt een onderdeel van de grafiek toe, neemt het weg of plaatst het: **Assen**, **Astitels**, **Grafiektitel**, **Gegevenslabels** (wat ze tonen, waar ze staan en het teken ertussen), **Rasterlijnen**, **Legenda**, **Foutbalken** (korte balken die aangeven hoeveel een getal mogelijk afwijkt), **Lijnen** (druppellijnen, hoog-laag-lijnen en op- en neerstaven), **Gegevenstabel** (een raster met de getallen onder de grafiek, met een kolom voor elke categorie; met de lijst schakelt u de tabel in en uit en stelt u de lijnen tussen rijen, de lijnen tussen kolommen, de omtrek en de legendasleutels in, die de kleur van elke reeks naast de naam tonen; deze wordt aangeboden bij kolom-, lijn- en gebiedsgrafieken) en **Trendlijn** (een lijn die laat zien waar de getallen naartoe gaan, desgewenst met de vergelijking ervan).
- **Indelingen** stelt meerdere onderdelen tegelijk in, zoals de titel, de legenda, de labels en de rasterlijnen.
- **Kleuren** geeft de reeksen een nieuwe set kleuren. **Uiterlijken** geeft de hele grafiek een uiterlijk, zoals effen, strak, donker of zacht.
- **Rijen en kolommen omwisselen** draait de getallen om: de reeksen worden de woorden onder de punten, en die woorden worden de reeksen.
- **Grafiekgegevens** toont de reeksen. Vink de reeksen aan die getekend moeten worden, wijzig hun namen en verplaats ze omhoog of omlaag.
- **Gegevens bewerken** opent de tabel met getallen.
- **Grafiektype** toont een beeld van elke soort. Kies één soort voor de hele grafiek, of kies per reeks een soort, zoals kolommen met een lijn erover.
- **Grafiekonderdeel opmaken** stelt de vulling en de lijn in van de pagina van de grafiek, van het vlak (het kader waarin de markeringen staan) of van één reeks. Bij een lijn stelt het ook in of de lijn glad is en welke markering bij elk punt staat.
- **Huidige selectie** toont de onderdelen van de grafiek: het grafiekgebied, het vlak en elke reeks. Kies er één, dan opent **Selectie opmaken** het opmaakvenster bij dat onderdeel. **Terugzetten naar stijl** haalt weg wat op het gekozen onderdeel is ingesteld en geeft wat de stijl van de grafiek het geeft. Voor het grafiekgebied is dat de vulling, de lijn en de tekstkleur die een uiterlijk heeft ingesteld (de lichte tekst van het donkere uiterlijk gaat terug naar de tekstkleur van het thema). Voor het vlak zijn dat de vulling en de lijn. Voor een reeks is dat de kleur (die de keuze Kleuren of de stijl van de grafiek geeft), de omtrek, de markeringen zoals de soort grafiek die heeft, en de kleuren van de punten; een gladde lijn blijft glad als de soort grafiek dat is. Titels, de legenda, labels, assen, rasterlijnen en de gegevens veranderen niet, en een onderdeel dat al overeenkomt, wordt niet gewijzigd. Het is één stap van Ongedaan maken.
- **Horizontale as opmaken** en **Verticale as opmaken** stellen de laagste en hoogste getallen in, de grootte van elke stap, de volgorde, waar de andere as de as snijdt, het uiterlijk van de getallen en de schaalstreepjes.

## De knoppen naast een grafiek

Naast een geselecteerde grafiek staan rechts drie kleine knoppen.

- **Grafiekelementen** (het plusteken) opent hetzelfde menu als **Grafiekonderdelen**.
- **Grafiekkleuren en -stijlen** (het penseel) toont de kleursets en uiterlijken.
- **Grafiekfilters** (de trechter) toont de reeksen. Haal het vinkje bij een reeks weg om die uit de afbeelding te laten. Het bestand bewaart de reeks wel, zodat ze terugkomt wanneer u het vinkje weer zet. Een grafiek houdt altijd minstens één reeks in beeld.

## Grafieken in andere presentaties

Een grafiek in een **.pptx**-bestand opent als grafiek die u kunt wijzigen, wanneer hij zijn getallen in de grafiek zelf bewaart. Leest een grafiek zijn getallen uit een werkblad dat erbij is opgeslagen, dan kunt u alles wijzigen behalve de getallen. Een grafiek met onderdelen die JeffDeck niet wijzigt, zoals speciale effecten, wordt ongewijzigd bewaard.

## Opslaan, afdrukken en pdf

- Een **.pptx**-bestand bewaart de grafiek als grafiek, zodat hij hier en in andere programma's als grafiek opent.
- Een **.odp**-bestand biedt geen plaats voor een grafiek die hier als grafiek opent. JeffDeck slaat de grafiek op als afbeelding, en de melding na het opslaan zegt dat.
- **pdf** en afdrukken tekenen de grafiek als lijnen, vormen en echte tekst, niet als afbeelding, zodat hij op elk formaat scherp blijft.
