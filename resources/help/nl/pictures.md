# Afbeeldingen toevoegen en aanpassen
<!-- keywords: afbeeldingseffecten, schaduw, weerspiegeling, gloed, zachte randen, schuine rand, 3D-draaiing, afbeelding en grootte herstellen, foto, beeld, afbeelding invoegen, bijsnijden, clipart, pdf-pagina, jpg, png, svg, opnieuw kleuren, alternatieve tekst, bijschrift, tijdelijke aanduiding, afbeeldingenbeheer, onlineafbeeldingen, koppelen aan bestand, gekoppelde afbeelding, invoegen en koppelen, insluiten, ontbrekende afbeelding, opnieuw koppelen, afbeelding, foto's, plaatje, bestand koppelen, achtergrond verwijderen, transparantie -->

Een afbeelding zit in een kader. U kunt de afbeelding bijsnijden en het kader verplaatsen of van formaat veranderen.

## Een afbeelding uit een bestand invoegen

1. Klik op **Invoegen > Illustraties > Afbeeldingen**.
2. Kies in het venster **Afbeelding invoegen** een bestand. JeffPub opent PNG-, JPEG-, GIF-, BMP-, TIFF-, WebP-, SVG-, WMF-, EMF-, ICO- en PDF-bestanden.
3. Kies in het vak **Invoegen als**, dat naast de bestandslijst staat en met de Tab-toets te bereiken is, **Invoegen**, **Koppelen aan bestand** of **Invoegen en koppelen**. Bij elke keer dat het venster opent, is **Invoegen** gekozen. Zie "Een afbeelding aan het bestand koppelen" hieronder.
4. Klik op **Openen**.

De afbeelding komt midden op de pagina terecht. U kunt ook een afbeeldingsbestand naar de pagina slepen; dat gebruikt altijd **Invoegen**.

JeffPub leest afbeeldingsbestanden tot 256 MB. Een groter bestand wordt geweigerd, net als een leeg bestand of iets dat geen gewoon bestand op de schijf is, zoals een apparaat of een pijp. De melding zegt dat JeffPub het niet als afbeelding kan lezen.

Als u meerdere afbeeldingen tegelijk kiest, komen ze als miniaturen op het kladgebied te staan, de grijze ruimte naast de pagina. Sleep de gewenste afbeeldingen naar de pagina.

Heeft een pdf meer dan één pagina, dan toont het venster **Pdf-pagina invoegen** elke pagina. Kies er een en klik op **OK**.

Een tekening (SVG) of pdf-pagina die JeffPub meer dan een paar seconden kost om te tekenen, bijvoorbeeld omdat er heel veel zachte schaduwen of transparante lagen in zitten, wordt niet getekend. In plaats daarvan verschijnt een grijs vak met de woorden "Deze afbeelding is te complex om te tekenen." JeffPub meldt dit één keer in de statusbalk. Dat geldt ook bij afdrukken en bij geëxporteerde bestanden. De afbeelding zelf gaat niet verloren: ze blijft in de publicatie en opslaan bewaart haar precies zoals ze was. Tekeningen die even duren maar wel getekend worden, blijven na het tekenen bewaard, zodat ze de volgende keer snel verschijnen. De Ontwerpcontrole vermeldt elk van deze afbeeldingen ("Een afbeelding is te complex om te tekenen en wordt als grijs vak afgedrukt."). Voordat u afdrukt of exporteert, vraagt JeffPub één keer hoeveel er zijn, zodat u kunt annuleren of doorgaan. In een kader dat te klein is voor de woorden, is alleen het afbeeldingssymbool zichtbaar. Een JPEG-foto die veel langer zou duren om te openen dan een gewone foto, omdat hij in zoveel doorgangen (scans) is opgeslagen of omdat hij grotendeels een zeer groot bestand is, wordt op dezelfde manier behandeld: hij wordt bewaard zoals hij is, toont hetzelfde grijze vak en wordt niet geopend. Een gewone foto zit er ruim onder de grens: een foto van 100 megapixel, opgeslagen in 10 doorgangen in een bestand van 40 MB, wordt geopend, net als foto's van 24 en 50 megapixel vergelijkbaar. (Het traagste bestand dat wordt toegelaten, opent in ongeveer 3 seconden.) Een foto op een pdf-pagina telt op dezelfde manier: een pagina met zo'n foto wordt niet getekend en toont het grijze vak. Een volkleurenfoto van meer dan ongeveer 100 megapixel die in meerdere doorgangen is opgeslagen, zou meer dan 1 GB geheugen nodig hebben om te openen, en wordt daarom ook niet geopend. Het meeste geheugen dat een van de geteste foto's nodig had, kwam neer op 14 doorgangen, en geen daarvan werd geweigerd.

## Een afbeelding aan het bestand koppelen

**Invoegen** kopieert de afbeelding in de publicatie. Die kopie gaat mee waar de publicatie heen gaat, maar een publicatie met veel grote foto's wordt daardoor ook groot. Een koppeling bewaart de foto's juist in hun eigen bestanden.

- **Invoegen** kopieert de afbeelding in de publicatie. Dit is de gebruikelijke keuze.
- **Koppelen aan bestand** bewaart alleen de locatie van het bestand en een klein voorbeeld van hooguit 512 pixels op de langste zijde. De afbeelding op de pagina, en in een afdruk, een pdf of een e-book, komt uit het bestand in volledige kwaliteit. Is het bestand verplaatst of verwijderd, dan toont de pagina het kleine voorbeeld.
- **Invoegen en koppelen** doet beide. De publicatie bewaart de hele afbeelding én de koppeling. Opent u de publicatie en is het bestand gewijzigd, dan leest JeffPub het bestand opnieuw en vervangt de kopie.

JeffPub onthoudt de volledige locatie van het bestand, en ook waar het bestand staat ten opzichte van de publicatie, zoals "de map Foto's ernaast". Verplaatst u de publicatie samen met de afbeeldingen, dan worden de afbeeldingen weer gevonden. Houd de mappen zoals ze waren.

JeffPub opent het bestand van een gekoppelde afbeelding alleen zelf als het bestand in de map van de publicatie staat of in een map daarbinnen. Een afbeelding die aan een bestand elders is gekoppeld, toont het bewaarde voorbeeld, wazig, en is gemarkeerd als **Niet bijgewerkt**. Dat blijft zo totdat u de afbeelding selecteert en in het Afbeeldingenbeheer op **Koppeling bijwerken** klikt. Zo kan een publicatie die iemand u stuurt niet zomaar aan uw computer komen. Wilt u dat afbeeldingen vanzelf laden, bewaar ze dan in de map van de publicatie.

Het **Afbeeldingenbeheer** laat zien of elke afbeelding **Ingesloten**, **Gekoppeld**, **Ontbreekt**, **Gewijzigd** of **Niet bijgewerkt** is. Er zijn knoppen om een koppeling bij te werken, naar een ander bestand te laten verwijzen, of er een kopie van te maken. Zie [Afbeeldingenbeheer](graphics-manager).

Slaat u een publicatie op als `.pub`-bestand, maakt u een Pack and Go-bestand of verstuurt u haar per e-mail, dan neemt JeffPub elke gekoppelde afbeelding volledig in het bestand op, zodat het niet afhankelijk is van bestanden die achterblijven. Ontbreekt een gekoppeld bestand dan, of is de afbeelding **Niet bijgewerkt**, dan wordt het kleine voorbeeld opgenomen. Een `.pub`-bestand dat u opent, heeft nooit koppelingen: de afbeeldingen komen erin als kopieën.

## Een tijdelijke aanduiding voor een afbeelding toevoegen

Een tijdelijke aanduiding is een leeg kader dat een plaats reserveert voor een afbeelding. Klik op **Invoegen > Illustraties > Tijdelijke aanduiding voor afbeelding**, dubbelklik daarna op het kader en kies een bestand. De afbeelding vult het kader, en de randen die eroverheen steken, worden verborgen. Een lege tijdelijke aanduiding wordt niet afgedrukt.

## Gratis afbeeldingen online zoeken

Klik op **Invoegen > Illustraties > Onlineafbeeldingen**. Het deelvenster **Onlineafbeeldingen** zoekt in twee gratis bibliotheken met afbeeldingen die openlijk gelicentieerd zijn: Openverse, dat veel collecties omvat, en Wikimedia Commons, de bibliotheek met afbeeldingen van Wikipedia.

1. Kies een bibliotheek, typ waar u naar zoekt, bijvoorbeeld "rode schuur", en druk op Enter.
2. Klik op een afbeelding om te zien wie hem heeft gemaakt en onder welke licentie hij valt. Een licentie is de set regels voor het gebruik van de afbeelding. De meeste vragen dat u de maker vermeldt.
3. Klik op **Invoegen**. JeffPub plaatst de afbeelding op de pagina en gebruikt de titel als alternatieve tekst. Staat het vinkje bij **Bronvermelding onder de afbeelding toevoegen** aan, dan komt er onder de afbeelding een regel te staan zoals "Rode schuur" door Pat Lee, CC BY 2.0.

Uw zoekwoorden gaan naar de bibliotheek die u hebt gekozen. Controleer voor elke afbeelding of de licentie past bij hoe u haar gaat gebruiken.

Een zoekopdracht toont maximaal 24 afbeeldingen. JeffPub gebruikt uit een bibliotheek alleen beveiligde (https) webadressen, en laat een afbeelding weg waarvan het adres dat niet is. Van Wikimedia Commons komt een afbeelding die breder is dan 1.920 pixels als kopie van die breedte, niet als het oorspronkelijke bestand. Een download van meer dan 50 MB, of een download die te lang duurt, wordt gestopt. Het deelvenster meldt dan dat de afbeelding niet kon worden gedownload of geladen.

## Een afbeelding bijsnijden

Bijsnijden verbergt de randen van een afbeelding.

1. Klik op de afbeelding en klik daarna op **Afbeeldingsopmaak > Bijsnijden > Bijsnijden**.
2. Sleep een greep om een deel van de afbeelding te verbergen. Sleep de afbeelding om haar in het kader te verschuiven.
3. Klik nogmaals op **Bijsnijden** of druk op **Esc**.

Ook in de groep **Bijsnijden** vindt u: **Beeldverhouding** snijdt het kader bij tot een vorm zoals een vierkant, 4 breed op 3 hoog, of 16 op 9, rond het midden (de afbeelding blijft op dezelfde plaats op de pagina). **Passend maken** toont de hele afbeelding in het kader, **Vullen** vult het kader, **Bijsnijden tot vorm** snijdt bij tot een vorm zoals een ovaal, en **Bijsnijden wissen** toont de hele afbeelding weer.

## Het uiterlijk van een afbeelding wijzigen

Gebruik op het tabblad **Afbeeldingsopmaak** de groep **Aanpassen**:

- **Achtergrond verwijderen**: haalt de achtergrond van een afbeelding weg, zoals de effen muur achter een persoon of het witte om een logo. Klik op de afbeelding en klik daarna op **Achtergrond verwijderen**. JeffPub zoekt de kleuren langs de randen van de afbeelding en kleurt roze wat eruitziet als achtergrond. Heeft het te veel of te weinig weggehaald, klik dan op **Gebieden om te behouden markeren** of **Gebieden om te verwijderen markeren** op het tabblad **Achtergrond verwijderen** en sleep over de afbeelding. Waar twee markeringen elkaar raken, wint de markering die u het laatst hebt getekend. **Wijzigingen behouden** (of Enter) beëindigt het en behoudt het resultaat, en **Alle wijzigingen weggooien** (of Esc) zet alles terug. De hele sessie is één stap die u ongedaan kunt maken. De afbeelding wordt nooit afgesneden: klik nogmaals op **Achtergrond verwijderen** om verder te markeren, of op **Oorspronkelijke afbeelding** om de hele afbeelding terug te halen. Een zeer grote afbeelding toont een vak met **Annuleren** terwijl JeffPub werkt. Tekeningen van lijnen en vormen (SVG) en geanimeerde afbeeldingen kunnen geen achtergrond verliezen. Een .jpub-bestand bewaart de verwijdering, zodat u haar later weer kunt bewerken. **Oorspronkelijke afbeelding** haalt de verwijdering die hier is gemaakt weg. **Afbeelding wijzigen** is niet beschikbaar terwijl u markeert. Naar een andere pagina gaan, de afbeelding verwijderen of opslaan beëindigt Achtergrond verwijderen en behoudt wat u hebt gemarkeerd. Een .pub-bestand, een pdf, een webpagina of een e-book bevat alleen de afgewerkte afbeelding, en de Compatibiliteitscontrole meldt dat voor .pub. De afgewerkte afbeelding wordt opgeslagen op de grootte waarin ze wordt getoond, dus ze kan er zacht uitzien als een ander programma haar vergroot. JeffPub bouwt haar bij elke keer opslaan opnieuw op uit het origineel.
- **Correcties**: kies een combinatie van helderheid en contrast, van min 40 tot plus 40 procent, of kies **Verscherpen** of **Verzachten** (elk 25% en 50% in beide richtingen). **Object opmaken…**, onderaan het menu, heeft schuifregelaars.
- **Opnieuw kleuren** heeft ook vijf keuzes voor **Kleurtemperatuur**: negatief is koeler en blauwer, positief is warmer en roder.
- **Artistieke effecten**: toont een klein voorbeeld van uw afbeelding bij elk effect (**Vervagen**, **Potlood grijswaarden**, **Randen gloeien** en **Mozaïek**). Kies er een om te gebruiken, of **Geen artistiek effect** om het weg te halen. Elke keuze is één stap om ongedaan te maken, en **Oorspronkelijke afbeelding** haalt het weg. De afbeelding zelf verandert nooit. In een .pub-bestand wordt de afgewerkte afbeelding opgeslagen, en de Compatibiliteitscontrole meldt dat het effect daar niet meer kan worden gewijzigd. Een effect haalt het oorspronkelijke bestand niet uit de publicatie: **Vervagen** en **Mozaïek** verbergen niets voor iemand die het bestand krijgt, omdat het origineel er nog in zit. Om het origineel te verwijderen kiest u **Bestand**, daarna **Info**, daarna **Publicatie controleren**, en klikt u naast **Oorspronkelijke afbeeldingen bewaard onder afbeeldingseffecten** op **Originelen verwijderen**. De afbeelding houdt dan alleen haar afgewerkte uiterlijk, en **Oorspronkelijke afbeelding** kan het origineel niet meer terughalen. Dezelfde lijst heeft **Weggesneden delen van afbeeldingen**: een bijgesneden afbeelding bewaart de delen die u buiten beeld hebt gesneden. **Bijgesneden delen verwijderen** knipt elke afbeelding terug tot wat zichtbaar is, zodat de pagina precies hetzelfde blijft (een afbeelding met een effect wordt eerst een afgewerkte afbeelding, en een afbeelding die kleiner wordt getekend dan ze is opgeslagen, blijft zoals ze is; de lijst zegt dat ook). Terwijl een effect nog wordt uitgerekend, toont een afbeelding met **Vervagen** of **Mozaïek** een egale vlek in haar gemiddelde kleur, nooit de afbeelding die erachter zit, en wachten diavoorstelling, afdrukken en opslaan tot het klaar is.
- **Opnieuw kleuren**: maak de afbeelding Grijswaarden, Sepia, Vervaagd, Zwart-wit of een accenttint. **Transparante kleur instellen** maakt de kleur in de linkerbovenhoek van de afbeelding doorzichtig.
- **Transparantie…**: laat de hele afbeelding vervagen.
- **Oorspronkelijke afbeelding**: haalt elke wijziging in deze lijst weg, en ook de rand, de vorm en de effecten van de afbeelding. Het bijsnijden gaat ook weg, zodat het kader de hele afbeelding toont. Klik op de pijl ernaast voor **Afbeelding en grootte herstellen**, dat de afbeelding ook terugzet op de grootte die ze in haar bestand heeft.
- **Afbeeldingen comprimeren…**: verkleint het bestand door de detail te verlagen naar 300, 220 of 96 ppi (pixels per inch). Standaard wijzigt dit elke afbeelding en verwijdert het bijgesneden gedeelten.
- **Naar vormen omzetten**: zet een SVG-afbeelding (een tekening van lijnen en vormen) om in vormen die u kunt bewerken, en knipt ze bij waar de tekening ze afsnijdt. Tekst en afbeeldingen die erin zitten, worden weggelaten.

## Afbeeldingsstijlen, randen en effecten

Gebruik de groep **Afbeeldingsstijlen** op het tabblad **Afbeeldingsopmaak**:

- De **galerie** toont ongeveer twee dozijn kant-en-klare uitstraling: kaders, schaduwen, weerspiegelingen, zachte randen, afgeronde en ovale vormen, een draai in de ruimte, een gloed en schuine randen. Een schuine rand is een schuin afgesneden rand die de afbeelding verhoogd laat lijken. Elk tegeltje toont uw kleuren. Klik op een tegel om de afbeelding die uitstraling te geven. Een stijl bepaalt tegelijk de vorm, de rand en de effecten, en vervangt die welke de afbeelding al had. Het bijsnijden, het formaat en de kleuren blijven behouden.
- **Afbeeldingsrand** stelt de kleur, de **Dikte** (hoe dik de lijn is) en de **Streepjes** (een doorgetrokken, gestippelde of gestreepte lijn) in. **Geen omtrek** haalt de rand weg.
- **Afbeeldingseffecten** opent **Schaduw**, **Weerspiegeling**, **Gloed**, **Zachte randen**, **Schuine rand** en **3D-draaiing**. Elk heeft kant-en-klare keuzes. Kies er een om hem toe te voegen. De andere effecten blijven behouden. Kies het eerste item, zoals **Geen schaduw**, om een effect weg te halen. **Meer effectopties…** opent **Object opmaken**.

Elke wijziging is één stap om ongedaan te maken.

## Bijschrift, alternatieve tekst en wisselen

- **Afbeeldingsopmaak > Afbeeldingsstijlen > Bijschrift** voegt een tekstvak onder de afbeelding toe.
- Alternatieve tekst is een korte beschrijving voor mensen die de afbeelding niet kunnen zien, zoals gebruikers van een schermlezer. Klik met de rechtermuisknop op de afbeelding, kies **Object opmaken…**, open het tabblad **Alternatieve tekst** en typ in **Alternatieve tekst**.
- **Afbeeldingsopmaak > Invoegen > Afbeelding wijzigen** zet een ander bestand in hetzelfde kader. Het kader behoudt zijn grootte, zijn plaats en zijn uiterlijk: de rand, de vorm, de effecten en de kleurwijzigingen. Heeft de nieuwe afbeelding dezelfde vorm als de oude, dan blijft het bijsnijden ook behouden. Heeft ze een andere vorm, dan vult ze het kader.
- Om twee afbeeldingen te ruilen, sleept u de ene op de andere. Zodra de tip **Loslaten om de afbeeldingen te wisselen** toont, laat u los: de afbeeldingen wisselen van kader, en het kader dat u sleepte, gaat terug naar zijn plaats. Of u houdt Shift ingedrukt, klikt op beide en klikt op **Wisselen**. Houd Ctrl ingedrukt tijdens het slepen om een afbeelding te kopiëren. Een kopie die u loslaat over een andere afbeelding blijft waar u haar neerzet, en er wordt niets gewisseld.

## Alle afbeeldingen bekijken

Klik op **Beeld > Weergeven > Afbeeldingenbeheer** om elke afbeelding in het deelvenster **Afbeeldingenbeheer** te zien. Selecteer er een en klik op **Ga naar** om er naartoe te gaan, op **Opslaan als…** om een kopie op te slaan, of op **Vervangen…** om een ander bestand te kiezen. Voor gekoppelde afbeeldingen zijn er ook **Koppeling bijwerken**, **Koppeling wijzigen…** en **Afbeelding insluiten**. Zie [Afbeeldingenbeheer](graphics-manager).

## Zie ook

- [Afbeeldingenbeheer](graphics-manager)
- [Vormen en lijnen tekenen](shapes)
- [Objecten verplaatsen, uitlijnen, groeperen en lagen ordenen](arrange)
- [Het tabblad Afbeeldingsopmaak](tab-picture-format)
