# Afbeeldingen toevoegen en aanpassen
<!-- keywords: afbeeldingseffecten, schaduw, weerspiegeling, gloed, zachte randen, schuine rand, 3D-draaiing, afbeelding en grootte herstellen, foto, beeld, afbeelding invoegen, bijsnijden, clipart, pdf-pagina, jpg, png, svg, opnieuw kleuren, alternatieve tekst, bijschrift, tijdelijke aanduiding, afbeeldingenbeheer, online afbeeldingen, koppelen aan bestand, gekoppelde afbeelding, invoegen en koppelen, insluiten, ontbrekende afbeelding, opnieuw koppelen, foto's, plaatje, afbeelding koppelen, bestand koppelen -->

Een afbeelding zit in een kader. U kunt de afbeelding bijsnijden en het kader verplaatsen of het formaat ervan wijzigen.

## Een afbeelding uit een bestand invoegen

1. Klik op **Invoegen > Illustraties > Afbeeldingen**.
2. Kies in het venster **Afbeelding invoegen** een bestand. JeffPub opent PNG-, JPEG-, GIF-, BMP-, TIFF-, WebP-, SVG-, WMF-, EMF-, ICO- en PDF-bestanden.
3. Kies in het vak **Invoegen als**, dat naast de bestandslijst staat en met de Tab-toets bereikbaar is, **Invoegen**, **Koppelen aan bestand** of **Invoegen en koppelen**. **Invoegen** is elke keer standaard gekozen wanneer het venster opent. Zie "Een afbeelding aan haar bestand koppelen" hieronder.
4. Klik op **Openen**.

De afbeelding komt in het midden van de pagina terecht. U kunt een afbeeldingsbestand ook naar de pagina slepen; dat gebruikt altijd **Invoegen**.

JeffPub leest afbeeldingsbestanden tot 256 MB. Een groter bestand wordt geweigerd, net als een leeg bestand of iets anders dat geen gewoon bestand op de schijf is, zoals een apparaat of een pijp. De melding zegt dat JeffPub het niet als afbeelding kan lezen.

Als u meerdere afbeeldingen tegelijk kiest, verschijnen ze als miniaturen op het kladgebied, de grijze ruimte naast de pagina. Sleep de gewenste afbeeldingen naar de pagina.

Heeft een pdf meer dan één pagina, dan toont het venster **PDF-pagina invoegen** elke pagina. Kies een pagina en klik op **OK**.

Een tekening (SVG) of pdf-pagina die JeffPub meer dan een paar seconden zou kosten om te tekenen, zoals een tekening met heel veel zachte schaduwen of doorzichtige lagen, wordt niet getekend. In plaats daarvan staat een grijs vak met de tekst "Deze afbeelding is te complex om te tekenen." op die plek, ook bij afdrukken en in geëxporteerde bestanden. JeffPub meldt dit één keer in de statusbalk. De afbeelding zelf gaat niet verloren: ze blijft in de publicatie en opslaan bewaart haar precies zoals ze was. Tekeningen die lang duren maar wel getekend worden, worden na het tekenen bewaard, zodat ze de volgende keer snel verschijnen. De Ontwerpcontrole vermeldt elk van deze afbeeldingen ("Een afbeelding is te complex om te tekenen en wordt als grijs vak afgedrukt."). Vóór het afdrukken of exporteren vraagt JeffPub één keer, met het aantal, of u wilt annuleren of doorgaan. In een kader dat te klein is voor de tekst, wordt alleen het afbeeldingssymbool getoond. Een JPEG-foto die veel langer zou duren om te openen dan een echte foto, omdat hij in zo veel doorgangen (scans) is opgeslagen of omdat het grotendeels een zeer groot bestand is, wordt op dezelfde manier behandeld: hij wordt bewaard zoals hij is, toont hetzelfde grijze vak en wordt niet geopend. Een echte foto zit ruim onder die grens: een foto van 100 megapixel, in 10 doorgangen opgeslagen in een bestand van 40 MB, wordt geopend, net als foto's van 24 en 50 megapixel die daarop lijken (het traagste bestand dat wordt toegelaten, opent in ongeveer 3 seconden). Een foto op een pdf-pagina telt op dezelfde manier: een pagina met een foto met zoveel doorgangen wordt niet getekend en toont het grijze vak. Een volkleurenfoto van meer dan ongeveer 100 megapixel die in meerdere doorgangen is opgeslagen, zou meer dan 1 GB geheugen nodig hebben om te openen, en wordt daarom ook niet geopend. De meeste foto's die we hebben geprobeerd gebruikten maximaal 14 doorgangen, en geen daarvan werd geweigerd.

## Een afbeelding aan haar bestand koppelen

**Invoegen** zet een kopie van de afbeelding in de publicatie. Die kopie gaat mee waar de publicatie heen gaat, maar een publicatie met veel grote foto's wordt daardoor ook groot. Met een koppeling blijven de foto's in hun eigen bestanden.

- **Invoegen** zet een kopie van de afbeelding in de publicatie. Dit is de gebruikelijke keuze.
- **Koppelen aan bestand** bewaart alleen de locatie van het bestand en een klein voorbeeld van hooguit 512 pixels op de langste zijde. De afbeelding op de pagina, en in een afdruk, een pdf of een e-book, komt in volledige kwaliteit uit het bestand. Wordt het bestand verplaatst of verwijderd, dan toont de pagina het kleine voorbeeld.
- **Invoegen en koppelen** doet beide. De publicatie bewaart de hele afbeelding en de koppeling. Wanneer u de publicatie opent en het bestand is gewijzigd, leest JeffPub het opnieuw in en vervangt de eigen kopie.

JeffPub onthoudt de volledige locatie van het bestand, en ook waar het zich bevindt ten opzichte van de publicatie, zoals "de map Foto's ernaast". Als u de publicatie en haar afbeeldingen samen verplaatst, wordt de tweede locatie gebruikt, zodat de afbeeldingen weer worden gevonden. Laat de mappen zoals ze waren.

JeffPub opent het bestand van een gekoppelde afbeelding alleen zelf wanneer het bestand in de map van de publicatie staat of in een map daarbinnen. Een afbeelding die aan een bestand elders is gekoppeld, toont het opgeslagen voorbeeld, wazig, en is gemarkeerd als **Niet bijgewerkt**, totdat u de afbeelding selecteert en in het Afbeeldingenbeheer op **Koppeling bijwerken** klikt. Zo kan een publicatie die iemand u stuurt niet in uw computer grijpen. Wilt u dat afbeeldingen vanzelf worden geladen, bewaar ze dan in de map van de publicatie.

Het **Afbeeldingenbeheer** laat zien of elke afbeelding **Ingesloten**, **Gekoppeld**, **Ontbrekend**, **Gewijzigd** of **Niet bijgewerkt** is, en heeft knoppen om een koppeling bij te werken, naar een ander bestand te laten verwijzen of er een kopie van te maken. Zie [Afbeeldingenbeheer](graphics-manager).

Wanneer u een publicatie opslaat als `.pub`-bestand, als Pack and Go-bestand maakt of per e-mail verstuurt, zet JeffPub elke gekoppelde afbeelding volledig in het bestand, zodat het niet afhangt van bestanden die achterblijven. Ontbreekt een gekoppeld bestand op dat moment, of is de afbeelding **Niet bijgewerkt**, dan wordt het kleine voorbeeld erin gezet. Een `.pub`-bestand dat u opent, heeft nooit koppelingen: de afbeeldingen komen als kopieën binnen.

## Een tijdelijke aanduiding voor een afbeelding toevoegen

Een tijdelijke aanduiding is een leeg kader dat een plek reserveert voor een afbeelding. Klik op **Invoegen > Illustraties > Tijdelijke aanduiding voor afbeelding**, dubbelklik daarna op het kader en kies een bestand. De afbeelding vult het kader, en de randen die uitsteken worden verborgen. Een lege tijdelijke aanduiding wordt niet afgedrukt.

## Gratis afbeeldingen online zoeken

Klik op **Invoegen > Illustraties > Online-afbeeldingen**. Het deelvenster **Online-afbeeldingen** zoekt in twee gratis bibliotheken met afbeeldingen onder een open licentie: Openverse, dat veel collecties omvat, en Wikimedia Commons, de bibliotheek met de afbeeldingen van Wikipedia.

1. Kies een bibliotheek, typ waarnaar u zoekt, zoals "rode schuur", en druk op Enter.
2. Klik op een afbeelding om te zien wie haar heeft gemaakt en onder welke licentie ze valt. Een licentie is de set regels voor het gebruik van de afbeelding. De meeste vragen u de maker te noemen.
3. Klik op **Invoegen**. JeffPub zet de afbeelding op de pagina en gebruikt de titel als alternatieve tekst. Staat het vinkje bij **Een bronvermelding onder de afbeelding toevoegen** aan, dan komt er onder de afbeelding een regel te staan zoals "Rode schuur" door Pat Lee, CC BY 2.0.

Uw zoekwoorden gaan naar de bibliotheek die u hebt gekozen. Controleer voor elke afbeelding of de licentie past bij hoe u haar gaat gebruiken.

Een zoekopdracht toont maximaal 24 afbeeldingen. JeffPub gebruikt alleen beveiligde (https) webadressen van een bibliotheek en laat een afbeelding weg waarvan het adres dat niet is. Van Wikimedia Commons komt een afbeelding die breder is dan 1.920 pixels als kopie van die breedte, niet als het oorspronkelijke bestand. Een download van meer dan 50 MB, of een die te lang duurt, wordt gestopt, en het deelvenster meldt dat de afbeelding niet kon worden gedownload of geladen.

## Een afbeelding bijsnijden

Bijsnijden verbergt de randen van een afbeelding.

1. Klik op de afbeelding en klik daarna op **Afbeeldingsopmaak > Bijsnijden > Bijsnijden**.
2. Sleep een greep om een deel van de afbeelding te verbergen. Sleep de afbeelding om haar binnen het kader te verschuiven.
3. Klik nogmaals op **Bijsnijden** of druk op Esc.

Ook in de groep **Bijsnijden**: **Verhoudingen** snijdt het kader bij tot een vorm zoals een vierkant, 4 breed bij 3 hoog, of 16 bij 9, rond het midden (de afbeelding blijft op de pagina staan waar ze staat). **Passend maken** toont de hele afbeelding in haar kader, **Vullen** vult het kader, **Bijsnijden tot vorm** snijdt bij tot een vorm zoals een ovaal, en **Bijsnijding wissen** toont de hele afbeelding weer.

## Het uiterlijk van een afbeelding wijzigen

Gebruik op het tabblad **Afbeeldingsopmaak** de groep **Aanpassen**:

- **Achtergrond verwijderen**: haalt de achtergrond van een afbeelding weg, zoals de effen muur achter een persoon of het witte om een logo. Klik op de afbeelding en klik daarna op **Achtergrond verwijderen**. JeffPub zoekt de kleuren langs de randen van de afbeelding en kleurt roze wat eruitziet als achtergrond. Heeft het te veel of te weinig weggehaald, klik dan op **Gebieden om te behouden markeren** of **Gebieden om te verwijderen markeren** op het tabblad **Achtergrond verwijderen** en sleep over de afbeelding; waar twee markeringen elkaar raken, wint de markering die u als laatste tekende. **Wijzigingen behouden** (of Enter) beëindigt het proces en behoudt het resultaat, en **Alle wijzigingen verwerpen** (of Esc) zet alles terug. De hele sessie is één stap die u ongedaan kunt maken. De afbeelding wordt nooit afgesneden: klik nogmaals op **Achtergrond verwijderen** om verder te markeren, of op **Afbeelding herstellen** om de hele afbeelding terug te brengen. Bij een zeer grote afbeelding verschijnt een vak met **Annuleren** terwijl JeffPub werkt. Tekeningen van lijnen en vormen (SVG) en geanimeerde afbeeldingen kunnen geen achtergrond verwijderd krijgen. Een .jpub-bestand bewaart de verwijdering, zodat u die later opnieuw kunt bewerken. **Afbeelding herstellen** neemt de verwijdering weg die hier is gemaakt; **Afbeelding wijzigen** is niet beschikbaar terwijl u markeert. Naar een andere pagina gaan, de afbeelding verwijderen of opslaan beëindigt Achtergrond verwijderen en behoudt wat u hebt gemarkeerd. Een .pub-bestand, een pdf, een webpagina of een e-book bevat alleen de afgewerkte afbeelding, en Compatibiliteit controleren meldt dat voor .pub. De afgewerkte afbeelding wordt opgeslagen op het formaat waarin ze wordt getoond, zodat ze wazig kan worden als een ander programma haar vergroot, en JeffPub bouwt haar bij elke keer opslaan opnieuw op uit het origineel.
- **Correcties**: kies een combinatie van helderheid en contrast, van min 40 tot plus 40 procent, of **Verscherpen** of **Verzachten** (elk 25% en 50% in beide richtingen). **Afbeelding opmaken…**, onderaan het menu, heeft schuifregelaars.
- **Opnieuw kleuren** heeft ook vijf keuzes voor **Temperatuur**: negatief is koeler en blauwer, positief is warmer en roder.
- **Artistieke effecten**: toont een klein voorbeeld van uw afbeelding bij elk effect (**Vervagen**, **Potlood grijswaarden**, **Randen gloeien** en **Mozaïek**). Kies er een om hem te gebruiken, of **Geen artistiek effect** om hem weg te halen. Elke keuze is één stap om ongedaan te maken, en **Afbeelding herstellen** haalt het effect weg. De afbeelding zelf wordt nooit gewijzigd. In een .pub-bestand wordt de afgewerkte afbeelding opgeslagen, en **Compatibiliteit controleren** meldt dat het effect daar niet meer kan worden gewijzigd. Een effect haalt het oorspronkelijke beeld niet uit het bestand: **Vervagen** en **Mozaïek** verbergen niets voor iemand die het bestand krijgt, omdat het origineel er nog in zit. Om het origineel te verwijderen, kiest u **Bestand**, daarna **Info**, daarna **Publicatie controleren**, en klikt u naast **Oorspronkelijke afbeeldingen bewaard onder afbeeldingseffecten** op **Originelen verwijderen**. De afbeelding houdt dan alleen haar afgewerkte uiterlijk, en **Afbeelding herstellen** kan het origineel niet meer terugbrengen. Dezelfde lijst heeft **Weggesneden delen van afbeeldingen**: een bijgesneden afbeelding bevat nog de delen die u buiten beeld heeft gesneden, en **Bijgesneden delen verwijderen** snijdt elke afbeelding terug tot wat zichtbaar is, zodat de pagina er precies hetzelfde uitziet (een afbeelding met een effect wordt eerst omgezet in haar afgewerkte afbeelding, en een afbeelding die kleiner wordt getoond dan ze is opgeslagen, blijft zoals ze is, wat de lijst ook zegt). Terwijl een effect nog wordt berekend, toont een afbeelding met **Vervagen** of **Mozaïek** een vlak vlak in de gemiddelde kleur, nooit de afbeelding die erachter zit, en wachten de diavoorstelling, het afdrukken en het opslaan tot het klaar is.
- **Opnieuw kleuren**: maak de afbeelding **Grijswaarden**, **Sepia**, **Vervaagd**, **Zwart-wit** of een accenttint. **Transparante kleur instellen** maakt de kleur in de linkerbovenhoek van de afbeelding doorzichtig.
- **Transparantie…**: laat de hele afbeelding vervagen.
- **Afbeelding herstellen**: haalt elke wijziging uit deze lijst weg, en ook de rand, de vorm en de effecten van de afbeelding. De bijsnijding gaat ook weg, zodat het kader de hele afbeelding toont. Klik op de pijl ernaast voor **Oorspronkelijke afbeelding en grootte herstellen**, die de afbeelding ook terugzet op het formaat dat ze in haar bestand heeft.
- **Afbeeldingen comprimeren…**: verkleint het bestand door de detailweergave te verlagen naar 300, 220 of 96 ppi (pixels per inch). Standaard wijzigt dit elke afbeelding en verwijdert het bijgesneden gebieden.
- **Naar vormen converteren**: zet een SVG-afbeelding (een tekening van lijnen en vormen) om in vormen die u kunt bewerken, waarbij de tekening ze afsnijdt waar ze buiten beeld vallen. Tekst en afbeeldingen erin worden weggelaten.

## Afbeeldingsstijlen, randen en effecten

Gebruik de groep **Afbeeldingsstijlen** op het tabblad **Afbeeldingsopmaak**:

- De **galerie** toont ongeveer twee dozijn kant-en-klare looks: kaders, schaduwen, weerspiegelingen, zachte randen, afgeronde en ovale vormen, een draai in de ruimte, een gloed en schuine randen. Elk tegeltje toont uw kleuren. Klik op een tegeltje om de afbeelding die look te geven. Een stijl stelt de vorm, de rand en de effecten tegelijk in, en vervangt de bestaande. De bijsnijding, het formaat en de kleuren blijven.
- **Afbeeldingsrand** stelt de kleur, de **Dikte** (hoe dik de lijn is) en de **Streepjes** (een doorgetrokken, gestippelde of gestreepte lijn) in. **Geen omtrek** haalt de rand weg.
- **Afbeeldingseffecten** opent **Schaduw**, **Weerspiegeling**, **Gloed**, **Zachte randen**, **Schuine rand** en **3D-draaiing**. Elk heeft kant-en-klare keuzes. Kies er een om die toe te voegen. De andere effecten blijven staan. Kies de eerste vermelding, zoals **Geen schaduw**, om er een weg te halen. **Meer effectopties…** opent **Object opmaken**.

Elke stap kunt u ongedaan maken.

## Bijschrift, alternatieve tekst en wisselen

- **Afbeeldingsopmaak > Afbeeldingsstijlen > Bijschrift** voegt een tekstvak onder de afbeelding toe.
- Alternatieve tekst is een korte beschrijving voor mensen die de afbeelding niet kunnen zien, zoals gebruikers van een schermlezer. Klik met de rechtermuisknop op de afbeelding, kies **Object opmaken…**, open het tabblad **Alternatieve tekst** en typ in **Alternatieve tekst**.
- **Afbeeldingsopmaak > Invoegen > Afbeelding wijzigen** zet een ander bestand in hetzelfde kader. Het kader behoudt zijn formaat, zijn plaats en zijn uiterlijk: de rand, de vorm, de effecten en de kleurwijzigingen. Als de nieuwe afbeelding dezelfde vorm heeft als de oude, blijft ook de bijsnijding behouden. Heeft ze een andere vorm, dan vult ze het kader. Klik op de pijl naast **Afbeelding wijzigen** en kies **Van klembord** om de afbeelding die u hebt gekopieerd te gebruiken in plaats van een bestand; dat werkt op dezelfde manier en is uitgeschakeld als het klembord geen afbeelding bevat.
- Om twee afbeeldingen te ruilen, sleept u de ene op de andere. Wanneer de tip **Loslaten om de afbeeldingen te wisselen** verschijnt, laat u los: de afbeeldingen wisselen van kader, en het kader dat u sleepte gaat terug naar zijn plaats. Of houd Shift ingedrukt, klik op beide en klik op **Wisselen**. Houd Ctrl ingedrukt terwijl u sleept om een afbeelding te kopiëren. Een kopie die u loslaat over een andere afbeelding blijft staan waar u haar neerzet, en er wordt niets gewisseld.

## Een werkblad invoegen

Een werkblad is een klein raster van cellen, met getallen, tekst en formules, dat op een pagina staat. Om er een toe te voegen, klikt u op **Invoegen > Tabellen > Werkblad**, wijst u daarna op het raster om te kiezen hoeveel kolommen en rijen het toont, en klikt u. U kunt ook de pijltoetsen gebruiken om te kiezen en daarna op **Enter** drukken. Het werkblad komt in het midden van de pagina en wordt meteen geopend, zodat u direct kunt beginnen met typen. Het raster biedt maximaal 10 kolommen bij 8 rijen; u kunt verder typen zodra het werkblad er staat.

De andere keuzes in het menu **Werkblad** zijn **Leeg werkblad**, dat er een maakt van 7 kolommen bij 10 rijen, en **Van klembord**, dat een werkblad invoegt dat u vanuit JeffWrite, JeffDeck of JeffCrunch hebt gekopieerd. JeffPub bewaart een werkblad in zijn eigen bestand. Een .pub-bestand bewaart alleen de afbeelding ervan. Het invoegen en het typen dat erop volgt, zijn twee stappen in de lijst van ongedaan maken: maak één keer ongedaan om het typen terug te nemen, en nog een keer om het werkblad te verwijderen.

Wilt u de opmaak van een werkblad behouden, kopieer dan een bereik in JeffCrunch en gebruik **Van klembord**: lettertypen, kleuren, randen, getalnotaties, kolombreedten, rijhoogten en samengevoegde cellen komen mee. Formules worden geplakt als hun waarden. Een werkblad bewaart wat u typt en de opmaak die u erop toepast wanneer u het bestand opslaat. Een bestandstype dat geen werkblad kan bewaren, bewaart alleen de afbeelding, en **Compatibiliteit controleren** meldt dat.

## Een werkblad op de pagina bewerken

Een werkblad dat als object op de pagina is geplakt (uit JeffDeck of JeffWrite), opent op de plek waar het staat. Dubbelklik erop, of selecteer het en druk op **Enter**. De cellen verschijnen over de pagina, met het naamvak en de formulebalk erboven. Klik op een cel en typ. Om af te ronden, drukt u op **Esc**, klikt u ergens buiten het werkblad, of kiest u een opdracht van de pagina (Opslaan, Afdrukken en de andere bestandsopdrachten beëindigen het eerst): de pagina behoudt wat u hebt gedaan, als één stap die u ongedaan kunt maken. Terwijl het werkblad open is, toont het lint het eigen tabblad **Start** van het werkblad, met de groepen **Lettertype**, **Uitlijning**, **Getal**, **Cellen** en **Bewerken**, in plaats van de gebruikelijke tabbladen, en de gebruikelijke tabbladen komen terug zoals ze waren wanneer u klaar bent. Knippen, Kopiëren en Plakken van het venster zijn in de tussentijd uitgeschakeld, omdat die op de pagina werken; druk eerst op **Esc** om ze daar te gebruiken. Terwijl u in een cel typt, geeft **Esc** die invoer op en blijft het werkblad open; elke andere manier van afronden behoudt de invoer. Kunnen de wijzigingen niet worden bewaard (het bestand zou te groot worden), dan meldt JeffPub dat en laat u verder bewerken of afronden zonder die wijzigingen. Een werkblad dat gedraaid, gespiegeld of bijgesneden is, een werkblad op een basispagina en een werkblad in een groep kunnen op deze manier niet worden bewerkt, en JeffPub zegt welke. JeffPub heeft nog geen opdracht Object invoegen voor werkbladen, en een .pub-bestand bewaart alleen de afbeelding van het werkblad.

## Alle afbeeldingen bekijken

Klik op **Beeld > Weergeven > Afbeeldingenbeheer** om elke afbeelding in het deelvenster **Afbeeldingenbeheer** te tonen. Selecteer er een en klik daarna op **Ga naar** om er naartoe te gaan, op **Opslaan als…** om een kopie op te slaan, of op **Vervangen…** om een ander bestand te kiezen. Voor gekoppelde afbeeldingen zijn er ook **Koppeling bijwerken**, **Koppeling wijzigen…** en **Afbeelding insluiten**. Zie [Afbeeldingenbeheer](graphics-manager).

## Zie ook

- [Afbeeldingenbeheer](graphics-manager)
- [Vormen en lijnen tekenen](shapes)
- [Objecten verplaatsen, uitlijnen, groeperen en lagen](arrange)
- [Het tabblad Afbeeldingsopmaak](tab-picture-format)
