# Afbeeldingen toevoegen en aanpassen
<!-- keywords: afbeeldingseffecten, schaduw, weerspiegeling, gloed, zachte randen, schuine rand, 3D-draaiing, oorspronkelijke afbeelding en grootte herstellen, foto, beeld, afbeelding invoegen, bijsnijden, clipart, pdf-pagina, jpg, png, svg, opnieuw kleuren, alternatieve tekst, bijschrift, tijdelijke aanduiding, afbeeldingenbeheer, onlineafbeeldingen, koppelen aan bestand, gekoppelde afbeelding, invoegen en koppelen, insluiten, ontbrekende afbeelding, opnieuw koppelen, afbeelding, foto's, plaatje, afbeeldingsbestand, koppeling -->

Een afbeelding zit in een kader. U kunt de afbeelding bijsnijden en het kader verplaatsen of het formaat ervan wijzigen.

## Een afbeelding uit een bestand invoegen

1. Klik op **Invoegen > Illustraties > Afbeeldingen**.
2. Kies in het venster **Afbeelding invoegen** een bestand. JeffPub opent PNG-, JPEG-, GIF-, BMP-, TIFF-, WebP-, SVG-, WMF-, EMF-, ICO- en PDF-bestanden.
3. Kies in het vak **Invoegen als**, dat naast de bestandenlijst staat en met de Tab-toets bereikbaar is, **Invoegen**, **Koppelen aan bestand** of **Invoegen en koppelen**. **Invoegen** is elke keer standaard gekozen wanneer het venster opent. Zie "Een afbeelding aan het bestand koppelen" hieronder.
4. Klik op **Openen**.

De afbeelding komt in het midden van de pagina terecht. U kunt een afbeeldingsbestand ook naar de pagina slepen; dat gebruikt altijd **Invoegen**.

JeffPub leest afbeeldingsbestanden tot 256 MB. Een groter bestand wordt geweigerd, en ook een leeg bestand of iets dat geen gewoon bestand op de schijf is, zoals een apparaat of een pijp. De melding zegt dat JeffPub het niet als afbeelding kan lezen.

Als u meerdere afbeeldingen tegelijk kiest, worden ze als miniaturen naast de pagina gezet, op het kladgebied: de grijze ruimte naast de pagina. Sleep de afbeeldingen die u wilt op de pagina.

Heeft een pdf meer dan één pagina, dan toont het venster **PDF-pagina invoegen** elke pagina. Kies er een en klik op **OK**.

Een tekening (SVG) of pdf-pagina die JeffPub meer dan enkele seconden nodig heeft om te tekenen, bijvoorbeeld een met heel veel zachte schaduwen of doorzichtige lagen, wordt niet getekend. In de plaats ervan verschijnt een grijs vak met de tekst "Deze afbeelding is te complex om te tekenen." Dat geldt ook voor afdrukken en geëxporteerde bestanden, en JeffPub meldt dit één keer in de statusbalk. De afbeelding gaat niet verloren: ze blijft in de publicatie en opslaan bewaart haar precies zoals ze was. Tekeningen die lang duren maar wel worden getekend, blijven na het tekenen bewaard, zodat ze de volgende keer snel verschijnen. De Ontwerpcontrole vermeldt elke zo'n afbeelding ("Een afbeelding is te complex om te tekenen en wordt als grijs vak afgedrukt."). Voordat u afdrukt of exporteert, vraagt JeffPub één keer hoeveel het er zijn, zodat u kunt annuleren of doorgaan. In een kader dat te klein is voor de tekst, toont het alleen het afbeeldingssymbool. Een JPEG-foto die veel langer duurt om te openen dan een echte foto, omdat hij in zoveel doorgangen (scans) is opgeslagen of grotendeels een zeer groot bestand is, wordt op dezelfde manier behandeld: hij blijft zoals hij is, toont hetzelfde grijze vak en wordt niet geopend. Een echte foto zit ruim onder de grens: een foto van 100 megapixel, opgeslagen in 10 doorgangen in een bestand van 40 MB, opent, net als foto's van 24 en 50 megapixel. Het langzaamste bestand dat wordt toegelaten, opent in ongeveer 3 seconden. Een foto in een pdf-pagina telt op dezelfde manier: een pagina met een foto met zoveel doorgangen wordt niet getekend en toont het grijze vak. Een volkleurenfoto van meer dan ongeveer 100 megapixel die in meerdere doorgangen is opgeslagen, zou meer dan 1 GB geheugen nodig hebben om te openen, dus die wordt ook niet geopend. De meeste foto's die we hebben getest gebruikten het hoogst 14 doorgangen, en geen ervan werd geweigerd.

## Een afbeelding aan het bestand koppelen

**Invoegen** zet een kopie van de afbeelding in de publicatie. Die kopie gaat overal mee naar toe, maar een publicatie met veel grote foto's wordt daardoor ook groot. Een koppeling houdt de foto's in hun eigen bestanden.

- **Invoegen** zet een kopie van de afbeelding in de publicatie. Dit is de gebruikelijke keuze.
- **Koppelen aan bestand** bewaart alleen de locatie van het bestand en een klein voorbeeld van hooguit 512 pixels op de langste zijde. De afbeelding op de pagina, en in een afdruk, een pdf of een e-book, komt uit het bestand in volledige kwaliteit. Als het bestand is verplaatst of verwijderd, toont de pagina het kleine voorbeeld.
- **Invoegen en koppelen** doet beide. De publicatie bewaart de volledige afbeelding en de koppeling. Wanneer u de publicatie opent en het bestand is gewijzigd, leest JeffPub het opnieuw in en vervangt het zijn kopie.

JeffPub onthoudt de volledige locatie van het bestand, en ook waar het zich bevindt ten opzichte van de publicatie, zoals "de map Foto's ernaast". Als u de publicatie en de afbeeldingen samen verplaatst, wordt de tweede locatie gebruikt en worden de afbeeldingen opnieuw gevonden. Houd de mappen zoals ze waren.

JeffPub opent een gekoppelde afbeelding alleen zelf wanneer het bestand in de map van de publicatie staat of in een map daarbinnen. Een afbeelding die aan een bestand ergens anders is gekoppeld, toont het bewaarde voorbeeld, wazig, en wordt als **Niet bijgewerkt** gemarkeerd, totdat u de afbeelding selecteert en in het **Afbeeldingenbeheer** op **Koppeling bijwerken** klikt. Zo kan een publicatie die iemand u stuurt niet in uw computer grijpen. Wilt u dat afbeeldingen vanzelf laden, bewaar ze dan in de map van de publicatie.

Het deelvenster **Afbeeldingenbeheer** laat zien of elke afbeelding **Ingesloten**, **Gekoppeld**, **Ontbrekend**, **Gewijzigd** of **Niet bijgewerkt** is. Het heeft knoppen om een koppeling bij te werken, naar een ander bestand te laten verwijzen of er een kopie van te maken. Zie [Afbeeldingenbeheer](graphics-manager).

Wanneer u een publicatie opslaat als `.pub`-bestand, een Pack and Go-bestand maakt of per e-mail verstuurt, zet JeffPub elke gekoppelde afbeelding volledig in het bestand, zodat het niet afhankelijk is van bestanden die achterblijven. Ontbreekt een gekoppeld bestand dan, of is de afbeelding **Niet bijgewerkt**, dan wordt het kleine voorbeeld ingevoegd. Een `.pub`-bestand dat u opent bevat nooit koppelingen: de afbeeldingen komen als kopieën binnen.

## Een tijdelijke aanduiding voor een afbeelding toevoegen

Een tijdelijke aanduiding is een leeg kader dat een plek reserveert voor een afbeelding. Klik op **Invoegen > Illustraties > Tijdelijke aanduiding voor afbeelding** en dubbelklik daarna op het kader om een bestand te kiezen. De afbeelding vult het kader, en de randen die eroverheen steken, worden verborgen. Een lege tijdelijke aanduiding wordt niet afgedrukt.

## Gratis afbeeldingen online zoeken

Klik op **Invoegen > Illustraties > Onlineafbeeldingen**. Het deelvenster **Onlineafbeeldingen** zoekt in twee gratis bibliotheken met afbeeldingen die openlijk gelicentieerd zijn: Openverse, dat veel collecties omvat, en Wikimedia Commons, de bibliotheek met de afbeeldingen van Wikipedia.

1. Kies een bibliotheek, typ waarnaar u zoekt, zoals "rode schuur", en druk op Enter.
2. Klik op een afbeelding om te zien wie haar heeft gemaakt en onder welke licentie ze valt. Een licentie is de set regels voor het gebruik van de afbeelding. De meeste vragen u de maker te vermelden.
3. Klik op **Invoegen**. JeffPub zet de afbeelding op de pagina en gebruikt de titel als alternatieve tekst. Met het vinkje **Een bronvermelding onder de afbeelding toevoegen** aan komt er onder de afbeelding een regel te staan, zoals "Rode schuur" van Pat Lee, CC BY 2.0.

Uw zoekwoorden gaan naar de bibliotheek die u hebt gekozen. Controleer of de licentie van elke afbeelding past bij hoe u haar gaat gebruiken.

Een zoekopdracht toont maximaal 24 afbeeldingen. JeffPub gebruikt alleen beveiligde (https) webadressen van een bibliotheek en laat een afbeelding weg waarvan het adres dat niet is. Van Wikimedia Commons komt een afbeelding die breder is dan 1.920 pixels als kopie van die breedte, niet als het oorspronkelijke bestand. Een download van meer dan 50 MB, of een download die te lang duurt, wordt gestopt, en het deelvenster meldt dat de afbeelding niet kon worden gedownload of geladen.

## Een afbeelding bijsnijden

Bijsnijden verbergt de randen van een afbeelding.

1. Klik op de afbeelding en klik daarna op **Afbeeldingsopmaak > Bijsnijden > Bijsnijden**.
2. Sleep een greep om een deel van de afbeelding te verbergen. Sleep de afbeelding om haar binnen het kader te verschuiven.
3. Klik nogmaals op **Bijsnijden** of druk op Esc.

Ook in de groep **Bijsnijden** vindt u: **Beeldverhouding** snijdt het kader bij tot een vorm, zoals een vierkant, 4 breed bij 3 hoog, of 16 bij 9, rond het midden (de afbeelding blijft op haar plek op de pagina). **Passend** toont de hele afbeelding in haar kader, **Vullen** vult het kader, **Bijsnijden tot vorm** snijdt bij tot een vorm zoals een ovaal, en **Bijsnijden wissen** toont de hele afbeelding weer.

## De weergave van een afbeelding wijzigen

Gebruik op het tabblad **Afbeeldingsopmaak** de groep **Aanpassen**:

- **Achtergrond verwijderen**: haalt de achtergrond van een afbeelding weg, zoals de egale muur achter een persoon of het witte om een logo. Klik op de afbeelding en daarna op **Achtergrond verwijderen**. JeffPub zoekt de kleuren langs de randen van de afbeelding en kleurt roze wat achtergrond lijkt. Heeft het te veel of te weinig weggehaald, klik dan op **Gebieden om te behouden markeren** of **Gebieden om te verwijderen markeren** op het tabblad **Achtergrond verwijderen** en sleep over de afbeelding; waar twee markeringen elkaar raken, wint de markering die u het laatst hebt getekend. **Wijzigingen behouden** (of Enter) beëindigt het en bewaart het resultaat, en **Alle wijzigingen weggooien** (of Esc) zet alles terug. De hele sessie is één stap die u ongedaan kunt maken. De afbeelding wordt nooit afgesneden: klik nogmaals op **Achtergrond verwijderen** om verder te markeren, of op **Oorspronkelijke afbeelding** om de hele afbeelding terug te zetten. Bij een zeer grote afbeelding verschijnt een vak met **Annuleren** terwijl JeffPub werkt. Tekeningen die uit lijnen en vormen bestaan (SVG) en geanimeerde afbeeldingen kunnen geen achtergrond verliezen. Een .jpub-bestand bewaart het verwijderen, zodat u het later opnieuw kunt bewerken. **Oorspronkelijke afbeelding** neemt het hier gemaakte verwijderen weg; **Afbeelding wijzigen** is niet beschikbaar terwijl u markeert. Naar een andere pagina gaan, de afbeelding verwijderen of opslaan beëindigt Achtergrond verwijderen en bewaart wat u hebt gemarkeerd. Een .pub-bestand, een pdf, een webpagina en een e-book bevatten alleen de afgewerkte afbeelding, en Compatibiliteit controleren meldt dat voor .pub. De afgewerkte afbeelding wordt bewaard op het formaat waarin ze wordt getoond, dus ze kan er zacht uitzien als een ander programma haar vergroot. JeffPub bouwt haar elke keer dat u hier opslaat opnieuw op uit het origineel.
- **Correcties**: kies een combinatie van helderheid en contrast, van min 40 tot plus 40 procent, of **Verscherpen** of **Verzachten** (elk 25% en 50% in beide richtingen). **Object opmaken…**, onderaan het menu, heeft schuifregelaars.
- **Opnieuw kleuren** heeft ook vijf keuzes voor **Kleurtemperatuur**: negatief is koeler en blauwer, positief is warmer en roder.
- **Artistieke effecten**: toont een klein voorbeeld van uw afbeelding bij elk effect (**Vervagen**, **Potlood grijswaarden**, **Gloeiende randen** en **Mozaïek**). Kies er een om het te gebruiken, of **Geen artistiek effect** om het weg te halen. Elke keuze is één stap om ongedaan te maken, en **Oorspronkelijke afbeelding** haalt het weg. De afbeelding zelf wordt nooit veranderd. In een .pub-bestand wordt de afgewerkte afbeelding bewaard, en Compatibiliteit controleren meldt dat het effect daar niet meer kan worden gewijzigd. Een effect haalt het origineel niet uit het bestand: **Vervagen** en **Mozaïek** verbergen niets voor iemand die het bestand krijgt, omdat het origineel er nog in zit. Om het origineel te verwijderen kiest u **Bestand**, daarna **Info**, daarna **Publicatie controleren**, en klikt u naast **Oorspronkelijke afbeeldingen onder afbeeldingseffecten bewaard** op **Originelen verwijderen**. De afbeelding bewaart dan alleen haar afgewerkte uiterlijk, en **Oorspronkelijke afbeelding** kan het origineel niet meer terughalen. In dezelfde lijst staat **Weggesneden delen van afbeeldingen**: een bijgesneden afbeelding bewaart de delen die u uit beeld hebt gesneden. **Bijgesneden delen verwijderen** knipt elke afbeelding terug tot wat zichtbaar is, zodat de pagina precies hetzelfde blijft (een afbeelding met een effect wordt eerst een afgewerkte afbeelding, en een afbeelding die kleiner wordt getekend dan ze is opgeslagen, blijft zoals ze is; de lijst meldt dat). Zolang een effect nog wordt berekend, toont een afbeelding met **Vervagen** of **Mozaïek** een egale vlek van de gemiddelde kleur, nooit de afbeelding die erachter zit, en wachten diavoorstelling, afdrukken en opslaan tot het klaar is.
- **Opnieuw kleuren**: maak de afbeelding Grijswaarden, Sepia, Uitgespoeld, Zwart-wit of een accenttint. **Transparante kleur instellen** maakt de kleur in de linkerbovenhoek van de afbeelding doorzichtig.
- **Transparantie…**: laat de hele afbeelding vervagen.
- **Oorspronkelijke afbeelding**: haalt elke wijziging uit deze lijst weg, en ook de rand, de vorm en de effecten van de afbeelding. Het bijsnijden gaat er ook af, zodat het kader de hele afbeelding toont. Klik op de pijl ernaast voor **Oorspronkelijke afbeelding en grootte herstellen**, dat de afbeelding ook terugzet op de grootte die ze in haar bestand heeft.
- **Afbeeldingen comprimeren…**: verkleint het bestand door de detail te verlagen tot 300, 220 of 96 ppi (pixels per inch). Standaard past dit elke afbeelding aan en verwijdert het bijgesneden gedeelten.
- **Naar vormen converteren**: zet een SVG-afbeelding (een tekening die uit lijnen en vormen bestaat) om in vormen die u kunt bewerken, bijgesneden waar de tekening ze afsnijdt. Tekst en afbeeldingen erin blijven weg.

## Afbeeldingsstijlen, randen en effecten

Gebruik de groep **Afbeeldingsstijlen** op het tabblad **Afbeeldingsopmaak**:

- De **galerie** toont ongeveer twee dozijn kant-en-klare looks: kaders, schaduwen, weerspiegelingen, zachte randen, afgeronde en ovale vormen, een draai in de ruimte, een gloed en schuine randen. Een schuine rand is een afgeschuinde rand die de afbeelding verheven laat lijken. Elk tegeltje toont uw kleuren. Klik op een tegel om de afbeelding die look te geven. Een stijl bepaalt de vorm, de rand en de effecten tegelijk, en vervangt die welke de afbeelding had. Het bijsnijden, het formaat en de kleuren blijven.
- **Afbeeldingsrand** stelt de kleur, de **Dikte** (hoe dik de lijn is) en de **Streepjes** (een doorgetrokken, gestippelde of gestreepte lijn) in. **Geen omtrek** haalt de rand weg.
- **Afbeeldingseffecten** opent **Schaduw**, **Weerspiegeling**, **Gloed**, **Zachte randen**, **Schuine rand** en **3D-draaiing**. Elk heeft kant-en-klare keuzes. Kies er een om die toe te voegen. De andere effecten blijven staan. Kies de eerste vermelding, zoals **Geen schaduw**, om er een weg te halen. **Meer effectopties…** opent **Object opmaken**.

Elk is één stap om ongedaan te maken.

## Bijschrift, alternatieve tekst en wisselen

- **Afbeeldingsopmaak > Afbeeldingsstijlen > Bijschrift** voegt een tekstvak onder de afbeelding toe.
- Alternatieve tekst is een korte beschrijving voor mensen die de afbeelding niet kunnen zien, zoals gebruikers van een schermlezer. Klik met de rechtermuisknop op de afbeelding, kies **Object opmaken…**, open het tabblad **Alternatieve tekst** en typ bij **Alternatieve tekst**.
- **Afbeeldingsopmaak > Invoegen > Afbeelding wijzigen** zet een ander bestand in hetzelfde kader. Het kader behoudt zijn grootte, plaats en uiterlijk: de rand, de vorm, de effecten en de kleurwijzigingen. Heeft de nieuwe afbeelding dezelfde vorm als de oude, dan blijft ook het bijsnijden staan. Heeft ze een andere vorm, dan vult ze het kader. Klik op de pijl naast **Afbeelding wijzigen** en kies **Vanaf klembord** om de afbeelding die u hebt gekopieerd te gebruiken in plaats van een bestand; dat werkt op dezelfde manier en is niet beschikbaar wanneer het klembord geen afbeelding bevat.
- Om twee afbeeldingen te verwisselen, sleept u de ene op de andere. Wanneer de tip **Loslaten om de afbeeldingen te wisselen** zegt, laat u los: de afbeeldingen wisselen van kader, en het kader dat u sleepte, gaat terug naar zijn plaats. Of houd Shift ingedrukt, klik op beide en klik op **Wisselen**. Houd Ctrl ingedrukt terwijl u sleept om een afbeelding te kopiëren. Een kopie die u loslaat over een andere afbeelding blijft waar u haar neerzet, en er wordt niets gewisseld.

## Een werkblad invoegen

Een werkblad is een klein raster van cellen, met getallen, tekst en formules, dat op een pagina staat. Om er een toe te voegen, klikt u op **Invoegen > Tabellen > Werkblad**, wijst u daarna naar het raster om te kiezen hoeveel kolommen en rijen het toont, en klikt u. U kunt ook de pijltoetsen gebruiken om te kiezen en daarna op **Enter** drukken. Het werkblad komt in het midden van de pagina en opent meteen, zodat u kunt beginnen met typen. Het raster biedt maximaal 10 kolommen bij 8 rijen; u kunt daarbuiten typen zodra het werkblad er staat.

De andere keuzes in het menu **Werkblad** zijn **Leeg werkblad**, dat er een maakt van 7 kolommen bij 10 rijen, en **Vanaf klembord**, dat een werkblad invoegt dat u in JeffWrite, JeffDeck of JeffCrunch hebt gekopieerd. JeffPub bewaart een werkblad in zijn eigen bestand. Een .pub-bestand bewaart alleen de afbeelding ervan. Het invoegen en het typen dat daarna komt, zijn twee stappen in de lijst om ongedaan te maken: u maakt het typen één keer ongedaan en het werkblad een tweede keer.

Wilt u de look van een werkblad behouden, kopieer dan een bereik in JeffCrunch en gebruik **Vanaf klembord**: lettertypen, kleuren, randen, getalnotaties, kolombreedten, rijhoogten en samengevoegde cellen komen mee. Formules worden geplakt als hun waarden. Een werkblad bewaart wat u typt en de opmaak die u erop toepast wanneer u het bestand opslaat. Een bestandstype dat geen werkblad kan bewaren, bewaart alleen de afbeelding ervan, en Compatibiliteit controleren meldt dat.

## Een werkblad op de pagina bewerken

Een werkblad dat als object op de pagina is geplakt (uit JeffDeck of JeffWrite), opent op de plek waar het staat. Dubbelklik erop, of selecteer het en druk op **Enter**, en de cellen verschijnen over de pagina, met het naamvak en de formulebalk erboven. Klik op een cel en typ. Om af te ronden, drukt u op **Esc**, klikt u ergens buiten het werkblad, of kiest u een opdracht van de pagina (Opslaan, Afdrukken en de andere bestandsopdrachten beëindigen het eerst): de pagina bewaart wat u hebt gedaan, als één stap die u ongedaan kunt maken. Terwijl het werkblad open is, toont het lint het eigen tabblad **Start** van het werkblad, met de groepen **Lettertype**, **Uitlijning**, **Getal**, **Cellen** en **Bewerken**, in plaats van de gebruikelijke tabbladen; die komen terug zoals ze waren wanneer u klaar bent. Knippen, Kopiëren en Plakken van het venster zijn ondertussen uitgeschakeld, omdat die op de pagina werken; druk eerst op **Esc** om ze daar te gebruiken. Terwijl u in een cel typt, geeft **Esc** die invoer op en blijft het werkblad open; elke andere manier om af te ronden bewaart de invoer. Kunnen de wijzigingen niet worden bewaard (het bestand zou te groot worden), dan zegt JeffPub dat en laat u doorgaan met bewerken of afronden zonder die wijzigingen. Een werkblad dat gedraaid, gespiegeld of bijgesneden is, een werkblad op een basispagina, en een werkblad in een groep kunnen op deze manier niet worden bewerkt, en JeffPub zegt welke. JeffPub heeft nog geen opdracht Object invoegen voor werkbladen, en een .pub-bestand bewaart alleen de afbeelding van het werkblad.

## Alle afbeeldingen bekijken

Klik op **Beeld > Weergeven > Afbeeldingenbeheer** om elke afbeelding in het deelvenster **Afbeeldingenbeheer** te tonen. Selecteer er een en klik daarna op **Ga naar** om er naartoe te springen, op **Opslaan als…** om een kopie op te slaan, of op **Vervangen…** om een ander bestand te kiezen. Voor gekoppelde afbeeldingen heeft het ook **Koppeling bijwerken**, **Koppeling wijzigen…** en **Afbeelding insluiten**. Zie [Afbeeldingenbeheer](graphics-manager).

## Zie ook

- [Afbeeldingenbeheer](graphics-manager)
- [Vormen en lijnen tekenen](shapes)
- [Objecten verplaatsen, uitlijnen, groeperen en lagen](arrange)
- [Het tabblad Afbeeldingsopmaak](tab-picture-format)
