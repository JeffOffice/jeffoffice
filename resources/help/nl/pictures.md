# Afbeeldingen toevoegen en aanpassen
<!-- keywords: afbeeldingseffecten, schaduw, weerspiegeling, gloed, zachte randen, schuine rand, 3D-draaiing, afbeelding en grootte herstellen, foto, beeld, afbeelding invoegen, bijsnijden, clipart, pdf-pagina, jpg, png, svg, opnieuw kleuren, alternatieve tekst, bijschrift, tijdelijke aanduiding, afbeeldingenbeheer, onlineafbeeldingen, koppelen aan bestand, gekoppelde afbeelding, invoegen en koppelen, insluiten, ontbrekende afbeelding, opnieuw koppelen, foto invoegen, afbeelding bijsnijden, bestand koppelen -->

Een afbeelding staat in een kader. U kunt de afbeelding bijsnijden en het kader verplaatsen of van formaat veranderen.

## Een afbeelding uit een bestand invoegen

1. Klik op **Invoegen > Illustraties > Afbeeldingen**.
2. Kies in het venster **Afbeelding invoegen** een bestand. JeffPub opent PNG-, JPEG-, GIF-, BMP-, TIFF-, WebP-, SVG-, WMF-, EMF-, ICO- en PDF-bestanden.
3. Kies **Invoegen**, **Koppelen aan bestand** of **Invoegen en koppelen** in het vak **Invoegen als**. Dat vak staat naast de bestandslijst en is met de Tab-toets te bereiken. **Invoegen** is elke keer standaard gekozen wanneer het venster opent. Zie "Een afbeelding aan het bestand koppelen" hieronder.
4. Klik op **Openen**.

De afbeelding komt in het midden van de pagina terecht. U kunt ook een afbeeldingsbestand naar de pagina slepen; dat gebruikt altijd **Invoegen**.

JeffPub leest afbeeldingsbestanden tot 256 MB. Een groter bestand wordt geweigerd, net als een leeg bestand of iets dat geen gewoon bestand op de schijf is, zoals een apparaat of een pijp. De melding zegt dan dat JeffPub het niet als afbeelding kan lezen.

Als u meerdere afbeeldingen tegelijk kiest, verschijnen ze als miniaturen op het kladgebied, de grijze ruimte naast de pagina. Sleep de gewenste afbeeldingen naar de pagina.

Heeft een pdf meer dan één pagina, dan toont het venster **PDF-pagina invoegen** elke pagina. Kies er een en klik op **OK**.

Een tekening (SVG) of pdf-pagina die JeffPub meer dan enkele seconden zou kosten om te tekenen, zoals een met zeer veel zachte schaduwen of doorzichtige lagen, wordt niet getekend. In plaats daarvan verschijnt een grijs vak met de tekst "Deze afbeelding is te complex om te tekenen." Dat geldt ook voor de afdruk en geëxporteerde bestanden. JeffPub meldt dit één keer in de statusbalk. De afbeelding zelf gaat niet verloren: ze blijft in de publicatie en het opslaan bewaart haar precies zoals ze was. Tekeningen die lang duren maar wel worden getekend, blijven na het tekenen bewaard, zodat ze de volgende keer snel verschijnen. In het ontwerpcontrolevenster staat elk van deze afbeeldingen vermeld ("Een afbeelding is te complex om te tekenen en wordt als grijs vak afgedrukt."). Voordat u afdrukt of exporteert, vraagt JeffPub één keer hoeveel het er zijn, zodat u kunt annuleren of doorgaan. In een kader dat te klein is voor de tekst, is alleen het afbeeldingspictogram zichtbaar.

Een jpeg-foto die veel langer zou duren om te openen dan een echte foto, omdat hij in zoveel doorgangen (scans) is opgeslagen of omdat het bestand erg groot is, wordt op dezelfde manier behandeld. Hij blijft zoals hij is, toont hetzelfde grijze vak en wordt niet geopend. Een echte foto zit ver onder die grens: een foto van 100 megapixel, in 10 doorgangen opgeslagen in een bestand van 40 MB, wordt geopend, en dat geldt ook voor foto's van 24 en 50 megapixel die er zo uitzien. (Het traagste bestand dat wordt doorgelaten, opent in ongeveer 3 seconden.) Voor een foto in een pdf-pagina geldt hetzelfde: een pagina met zo'n foto wordt niet getekend en toont het grijze vak. Een volkleurenfoto van meer dan ongeveer 100 megapixel die in meerdere doorgangen is opgeslagen, zou meer dan 1 GB geheugen nodig hebben om te openen. Daarom wordt ook die niet geopend. De meeste foto's die we hebben getest, gebruikten maximaal 14 doorgangen, en geen daarvan werd geweigerd.

## Een afbeelding aan het bestand koppelen

**Invoegen** zet een kopie van de afbeelding in de publicatie. Die kopie gaat mee waar de publicatie naartoe gaat, maar een publicatie met veel grote foto's wordt ook groot. Met een koppeling blijven de foto's in hun eigen bestanden.

- **Invoegen** kopieert de afbeelding in de publicatie. Dit is de gebruikelijke keuze.
- **Koppelen aan bestand** bewaart alleen de locatie van het bestand en een kleine voorvertoning van ten hoogste 512 pixels aan de langste zijde. De afbeelding op de pagina, en in een afdruk, een pdf of een e-book, komt uit het bestand in volledige kwaliteit. Als het bestand wordt verplaatst of verwijderd, toont de pagina de kleine voorvertoning.
- **Invoegen en koppelen** doet beide. De publicatie bewaart de volledige afbeelding en de koppeling. Wanneer u de publicatie opent en het bestand is gewijzigd, leest JeffPub het opnieuw in en vervangt de kopie.

JeffPub onthoudt de volledige locatie van het bestand, en ook waar het zich bevindt ten opzichte van de publicatie, bijvoorbeeld "de map Foto's ernaast". Als u de publicatie en haar afbeeldingen samen verplaatst, wordt de tweede locatie gebruikt en worden de afbeeldingen weer gevonden. Laat de mappen zoals ze waren.

JeffPub opent een gekoppeld bestand alleen automatisch als het bestand in de map van de publicatie of in een map daarbinnen staat. Een afbeelding die is gekoppeld aan een bestand ergens anders, toont haar opgeslagen voorvertoning, wazig, en is gemarkeerd als **Niet bijgewerkt**. Dat blijft zo tot u haar selecteert en in het Afbeeldingenbeheer op **Koppeling bijwerken** klikt. Zo kan een publicatie die iemand u stuurt niet in uw computer grijpen. Wilt u dat afbeeldingen vanzelf worden geladen, bewaar ze dan in de map van de publicatie.

Het **Afbeeldingenbeheer** laat zien of elke afbeelding **Ingesloten**, **Gekoppeld**, **Ontbrekend**, **Gewijzigd** of **Niet bijgewerkt** is. Er zijn knoppen om een koppeling bij te werken, naar een ander bestand te verwijzen of er een kopie van te maken. Zie [Afbeeldingenbeheer](graphics-manager).

Wanneer u een publicatie opslaat als `.pub`-bestand, maakt een Pack and Go-bestand of verstuurt u haar per e-mail, zet JeffPub elke gekoppelde afbeelding volledig in het bestand. Zo hangt het niet af van bestanden die achterblijven. Ontbreekt een gekoppeld bestand dan, of is de afbeelding **Niet bijgewerkt**, dan wordt de kleine voorvertoning opgenomen. Een `.pub`-bestand dat u opent, heeft nooit koppelingen: de afbeeldingen komen erin als kopieën.

## Een tijdelijke aanduiding voor een afbeelding toevoegen

Een tijdelijke aanduiding is een leeg kader dat een plek reserveert voor een afbeelding. Klik op **Invoegen > Illustraties > Tijdelijke aanduiding voor afbeelding**, dubbelklik daarna op het kader en kies een bestand. De afbeelding vult het kader, en de randen die uitsteken, worden verborgen. Een lege tijdelijke aanduiding wordt niet afgedrukt.

## Gratis afbeeldingen online zoeken

Klik op **Invoegen > Illustraties > Onlineafbeeldingen**. Het deelvenster **Onlineafbeeldingen** zoekt in twee gratis bibliotheken met openlijk gelicentieerde afbeeldingen: Openverse, dat veel verzamelingen omvat, en Wikimedia Commons, de bibliotheek met de afbeeldingen van Wikipedia.

1. Kies een bibliotheek, typ waarnaar u zoekt, zoals "rode schuur", en druk op Enter.
2. Klik op een afbeelding om te zien wie haar heeft gemaakt en welke licentie erbij hoort. Een licentie is de set regels voor het gebruik van de afbeelding. De meeste vragen u de maker te noemen.
3. Klik op **Invoegen**. JeffPub plaatst de afbeelding op de pagina en gebruikt de titel als alternatieve tekst. Staat het vinkje bij **Een bronvermelding onder de afbeelding toevoegen** aan, dan komt er onder de afbeelding een regel te staan zoals "Rode schuur" door Pat Lee, CC BY 2.0.

Uw zoekwoorden gaan naar de bibliotheek die u hebt gekozen. Controleer voor elke afbeelding of de licentie past bij hoe u haar gaat gebruiken.

Een zoekopdracht toont maximaal 24 afbeeldingen. JeffPub gebruikt alleen beveiligde (https) webadressen van een bibliotheek en laat een afbeelding weg waarvan het adres dat niet is. Uit Wikimedia Commons komt een afbeelding die breder is dan 1.920 pixels als kopie van die breedte, niet als het originele bestand. Een download van meer dan 50 MB, of een die te lang duurt, wordt gestopt, en het deelvenster meldt dat de afbeelding niet kon worden gedownload of geladen.

## Een afbeelding bijsnijden

Bijsnijden verbergt de randen van een afbeelding.

1. Klik op de afbeelding en klik daarna op **Afbeeldingsopmaak > Bijsnijden > Bijsnijden**.
2. Sleep een greep om een deel van de afbeelding te verbergen. Sleep de afbeelding om haar binnen het kader te verschuiven.
3. Klik nogmaals op **Bijsnijden** of druk op **Esc**.

Ook in de groep **Bijsnijden**: **Verhouding** snijdt het kader bij tot een vorm zoals een vierkant, 4 breed bij 3 hoog, of 16 bij 9, rond het midden (de afbeelding blijft op de pagina staan waar ze stond). **Aanpassen** toont de hele afbeelding in het kader, **Vullen** vult het kader, **Bijsnijden tot vorm** snijdt bij tot een vorm zoals een ovaal, en **Bijsnijden wissen** toont de hele afbeelding weer.

## Het uiterlijk van een afbeelding wijzigen

Gebruik op het tabblad **Afbeeldingsopmaak** de groep **Aanpassen**:

- **Achtergrond verwijderen**: haalt de achtergrond van een afbeelding weg, zoals de effen muur achter een persoon of het witte om een logo. Klik op de afbeelding en daarna op **Achtergrond verwijderen**. JeffPub zoekt de kleuren langs de randen van de afbeelding en kleurt wat er als achtergrond uitziet roze. Als dat te veel of te weinig heeft weggehaald, klikt u op **Gebieden om te behouden markeren** of **Gebieden om te verwijderen markeren** op het tabblad **Achtergrond verwijderen** en sleept u over de afbeelding. Waar twee markeringen elkaar raken, wint de markering die u het laatst hebt getekend. **Wijzigingen behouden** (of Enter) beëindigt het en bewaart het resultaat, en **Alle wijzigingen weggooien** (of Esc) zet alles terug. De hele sessie is één stap die u ongedaan kunt maken. De afbeelding wordt nooit afgesneden: klik nogmaals op **Achtergrond verwijderen** om verder te markeren, of op **Afbeelding herstellen** om de hele afbeelding terug te halen. Een zeer grote afbeelding toont een vak met **Annuleren** terwijl JeffPub werkt. Tekeningen van lijnen en vormen (SVG) en geanimeerde afbeeldingen kunnen geen achtergrond verliezen. Een .jpub-bestand bewaart de verwijderde achtergrond, zodat u haar later weer kunt bewerken. **Afbeelding herstellen** haalt de verwijdering weg die hier is gemaakt; **Afbeelding wijzigen** is niet beschikbaar terwijl u markeert. Naar een andere pagina gaan, de afbeelding verwijderen of opslaan beëindigt Achtergrond verwijderen en behoudt wat u hebt gemarkeerd. Een .pub-bestand, een pdf, een webpagina of een e-book bevat alleen de definitieve afbeelding, en Compatibiliteit controleren meldt dat voor een .pub-bestand. De definitieve afbeelding wordt opgeslagen op het formaat waarin ze wordt getoond, dus ze kan wazig lijken als een ander programma haar vergroot. JeffPub bouwt haar bij elk opslaan opnieuw op uit het origineel.
- **Correcties**: kies een combinatie van helderheid en contrast, van min 40 tot plus 40 procent, of **Verscherpen** of **Verzachten** (elk 25% en 50% in beide richtingen). **Object opmaken…**, onderaan het menu, heeft schuifregelaars.
- **Opnieuw kleuren** heeft ook vijf keuzes voor **Temperatuur**: negatief is koeler en blauwer, positief is warmer en roder.
- **Artistieke effecten**: toont een klein voorbeeld van uw afbeelding bij elk effect (**Vervagen**, **Potlood grijswaarden**, **Gloedranden** en **Mozaïek**). Kies er een om hem te gebruiken, of **Geen artistiek effect** om hem weg te halen. Elke keuze is één stap die u ongedaan kunt maken, en **Afbeelding herstellen** haalt het effect weg. De afbeelding zelf wordt nooit gewijzigd. In een .pub-bestand wordt de definitieve afbeelding opgeslagen, en Compatibiliteit controleren meldt dat het effect daar niet meer kan worden gewijzigd. Een effect haalt het origineel niet uit het bestand: **Vervagen** en **Mozaïek** verbergen niets voor iemand die het bestand krijgt, omdat het origineel er nog in zit. Om het origineel te verwijderen, kiest u **Bestand**, dan **Info**, dan **Publicatie controleren**, en klikt u naast **Oorspronkelijke afbeeldingen bewaard onder afbeeldingseffecten** op **Originelen verwijderen**. De afbeelding houdt dan alleen haar definitieve uiterlijk, en **Afbeelding herstellen** kan het origineel niet meer terugbrengen. In dezelfde lijst staat **Bijgesneden delen van afbeeldingen**: een bijgesneden afbeelding bewaart nog de delen die u uit het zicht hebt gesneden. **Bijgesneden delen verwijderen** snijdt elke afbeelding terug tot wat zichtbaar is, zodat de pagina er precies hetzelfde uitziet (een afbeelding met een effect wordt eerst omgezet in haar definitieve afbeelding, en een afbeelding die kleiner is getekend dan ze is opgeslagen, blijft zoals ze is; de lijst zegt dat ook). Terwijl een effect nog wordt berekend, toont een **Vervagen**- of **Mozaïek**-afbeelding een effen vlak in haar gemiddelde kleur, nooit de afbeelding die erachter zit. De diavoorstelling, het afdrukken en het opslaan wachten tot het klaar is.
- **Opnieuw kleuren**: maak de afbeelding Grijswaarden, Sepia, Vervaagd, Zwart-wit of een accenttint. **Transparante kleur instellen** maakt de kleur in de linkerbovenhoek van de afbeelding doorzichtig.
- **Transparantie…**: laat de hele afbeelding vervagen.
- **Afbeelding herstellen**: haalt elke wijziging uit deze lijst weg, en ook de rand, de vorm en de effecten van de afbeelding. Het bijsnijden gaat ook weg, zodat het kader de hele afbeelding toont. Klik op de pijl ernaast voor **Oorspronkelijke afbeelding en grootte herstellen**, dat de afbeelding ook terugzet op het formaat dat ze in haar bestand heeft.
- **Afbeeldingen comprimeren…**: verkleint het bestand door de detailweergave terug te brengen naar 300, 220 of 96 ppi (pixels per inch, oftewel pixels per 2,54 cm). Standaard past dit elke afbeelding aan en verwijdert het bijgesneden gebieden.
- **Naar vormen omzetten**: zet een SVG-afbeelding (een tekening van lijnen en vormen) om in vormen die u kunt bewerken. Waar de tekening randen afsnijdt, worden de vormen ook afgesneden. Tekst en afbeeldingen die erin zitten, worden weggelaten.

## Afbeeldingsstijlen, randen en effecten

Gebruik de groep **Afbeeldingsstijlen** op het tabblad **Afbeeldingsopmaak**:

- De **galerie** toont ongeveer twee dozijn kant-en-klare looks: kaders, schaduwen, weerspiegelingen, zachte randen, afgeronde en ovale vormen, een draai in de ruimte, een gloed en schuine randen. Een schuine rand is een afgeschuinde rand die de afbeelding laat opstaan. Elk tegeltje toont uw kleuren. Klik op een tegeltje om de afbeelding die look te geven. Een stijl zet de vorm, de rand en de effecten tegelijk, en vervangt wat de afbeelding eerder had. Het bijsnijden, het formaat en de kleuren blijven behouden.
- **Afbeeldingsrand** stelt de kleur, de **Dikte** (hoe dik de lijn is) en de **Streepjes** (een doorgetrokken, gestippelde of gestreepte lijn) in. **Geen omtrek** haalt de rand weg.
- **Afbeeldingseffecten** opent **Schaduw**, **Weerspiegeling**, **Gloed**, **Zachte randen**, **Schuine rand** en **3D-draaiing**. Elk heeft kant-en-klare keuzes. Kies er een om hem toe te voegen. De andere effecten blijven staan. Kies het eerste item, zoals **Geen schaduw**, om er een weg te halen. **Meer effectopties…** opent **Object opmaken**.

Elke stap kunt u ongedaan maken.

## Bijschrift, alternatieve tekst en wisselen

- **Afbeeldingsopmaak > Afbeeldingsstijlen > Bijschrift** voegt een tekstvak toe onder de afbeelding.
- Alternatieve tekst is een korte beschrijving voor mensen die de afbeelding niet kunnen zien, zoals gebruikers van een schermlezer. Klik met de rechtermuisknop op de afbeelding, kies **Object opmaken…**, open het tabblad **Alternatieve tekst** en typ in **Alternatieve tekst**.
- **Afbeeldingsopmaak > Invoegen > Afbeelding wijzigen** zet een ander bestand in hetzelfde kader. Het kader behoudt zijn formaat, zijn plek en zijn uiterlijk: de rand, de vorm, de effecten en de kleurwijzigingen. Heeft de nieuwe afbeelding dezelfde vorm als de oude, dan blijft het bijsnijden ook behouden. Heeft ze een andere vorm, dan vult ze het kader.
- Om twee afbeeldingen te ruilen, sleept u de ene op de andere. Wanneer de tip **Loslaten om de afbeeldingen te wisselen** toont, laat u los: de afbeeldingen wisselen van kader, en het kader dat u sleepte, gaat terug naar waar het was. Of houd Shift ingedrukt, klik op beide en klik op **Wisselen**. Houd Ctrl ingedrukt terwijl u sleept om een afbeelding te kopiëren. Een kopie die u loslaat over een andere afbeelding blijft staan waar u haar neerzet, en er wordt niets gewisseld.

## Een werkblad op de pagina bewerken

Een werkblad dat als object op de pagina is geplakt (uit JeffDeck of JeffWrite), opent op de plek waar het staat. Dubbelklik erop, of selecteer het en druk op **Enter**. Dan verschijnen de cellen over de pagina, met het naamvak en de formulebalk erboven. Klik op een cel en typ. Om af te ronden, drukt u op **Esc**, klikt u ergens buiten het werkblad, of kiest u een opdracht van de pagina (Opslaan, Afdrukken en de andere bestandsopdrachten beëindigen het eerst): de pagina bewaart wat u hebt gedaan, als één stap die u ongedaan kunt maken. Terwijl het werkblad open is, toont het lint het eigen tabblad **Start** van het werkblad, met de groepen **Lettertype**, **Uitlijning**, **Getal**, **Cellen** en **Bewerken**, in plaats van de gebruikelijke tabbladen. Als u klaar bent, komen de gewone tabbladen terug zoals ze waren. Knippen, Kopiëren en Plakken van het venster zijn ondertussen uitgeschakeld, omdat die op de pagina werken. Druk eerst op **Esc** om ze daar te gebruiken. Terwijl u in een cel typt, geeft **Esc** die invoer op en blijft het werkblad open. Elke andere manier om af te ronden, bewaart de invoer. Kunnen de wijzigingen niet worden bewaard (het bestand zou te groot worden), dan meldt JeffPub dat en kunt u verder bewerken of afronden zonder die wijzigingen. Een werkblad dat gedraaid, gespiegeld of bijgesneden is, een werkblad op een basispagina en een werkblad in een groep kunnen zo niet worden bewerkt. JeffPub zegt welk het is. JeffPub heeft nog geen opdracht Object invoegen voor werkbladen, en een .pub-bestand bewaart alleen de afbeelding van het werkblad.

## Alle afbeeldingen zien

Klik op **Beeld > Weergeven > Afbeeldingenbeheer** om elke afbeelding in het deelvenster **Afbeeldingenbeheer** te zien. Selecteer er een en klik op **Ga naar** om er naartoe te springen, op **Opslaan als…** om een kopie op te slaan, of op **Vervangen…** om een ander bestand te kiezen. Voor gekoppelde afbeeldingen zijn er ook **Koppeling bijwerken**, **Koppeling wijzigen…** en **Afbeelding insluiten**. Zie [Afbeeldingenbeheer](graphics-manager).

## Zie ook

- [Afbeeldingenbeheer](graphics-manager)
- [Vormen en lijnen tekenen](shapes)
- [Objecten verplaatsen, uitlijnen, groeperen en lagen](arrange)
- [Het tabblad Afbeeldingsopmaak](tab-picture-format)
