# Afbeeldingen toevoegen en aanpassen
<!-- keywords: afbeeldingseffecten, schaduw, weerspiegeling, gloed, zachte randen, schuine rand, 3D-draaiing, oorspronkelijke afbeelding en grootte herstellen, foto, beeld, afbeelding invoegen, bijsnijden, clipart, pdf-pagina, jpg, png, svg, opnieuw kleuren, alternatieve tekst, bijschrift, tijdelijke aanduiding, afbeeldingenbeheer, online-afbeeldingen, koppelen aan bestand, gekoppelde afbeelding, invoegen en koppelen, insluiten, ontbrekende afbeelding, opnieuw koppelen, foto invoegen, afbeelding koppelen, bestand koppelen, plaatje, figuur, afbeelding vervangen, transparantie, achtergrond verwijderen, bijsnijden naar vorm, vorm, schuine rand -->

Een afbeelding zit in een kader. U kunt de afbeelding bijsnijden en het kader verplaatsen of van grootte veranderen.

## Een afbeelding uit een bestand invoegen

1. Klik op **Invoegen > Illustraties > Afbeeldingen**.
2. Kies in het venster **Afbeelding invoegen** een bestand. JeffPub opent PNG-, JPEG-, GIF-, BMP-, TIFF-, WebP-, SVG-, WMF-, EMF-, ICO- en PDF-bestanden.
3. Kies **Invoegen**, **Koppelen aan bestand** of **Invoegen en koppelen** in het vak **Invoegen als**. Dat vak staat naast de bestandslijst en is met de Tab-toets te bereiken. **Invoegen** is elke keer standaard gekozen wanneer het venster wordt geopend. Zie "Een afbeelding aan zijn bestand koppelen" hieronder.
4. Klik op **Openen**.

De afbeelding komt in het midden van de pagina terecht. U kunt een afbeeldingsbestand ook naar de pagina slepen; dan wordt altijd **Invoegen** gebruikt.

JeffPub leest afbeeldingsbestanden tot 256 MB. Een groter bestand wordt geweigerd, net als een leeg bestand of iets dat geen gewoon bestand op de schijf is, zoals een apparaat of een pijp. De melding zegt dat JeffPub het niet als afbeelding kan lezen.

Als u meerdere afbeeldingen tegelijk kiest, komen ze als miniaturen op het kladgebied te staan, de grijze ruimte naast de pagina. Sleep de gewenste afbeeldingen naar de pagina.

Als een pdf meer dan één pagina heeft, toont het venster **PDF-pagina invoegen** elke pagina. Kies een pagina en klik op **OK**.

Een tekening (SVG) of een pdf-pagina die JeffPub meer dan een paar seconden zou kosten om te tekenen, bijvoorbeeld omdat er heel veel zachte schaduwen of doorzichtige lagen in zitten, wordt niet getekend. In de plaats ervan verschijnt een grijs vak met de tekst "Deze afbeelding is te complex om te tekenen." Dit geldt ook voor afdrukken en geëxporteerde bestanden. JeffPub meldt dit één keer in de statusbalk. De afbeelding zelf gaat niet verloren: ze blijft in de publicatie en opslaan bewaart haar precies zoals ze was. Tekeningen die lang duren maar wel worden getekend, worden na het tekenen bewaard, zodat ze de volgende keer snel verschijnen. De Ontwerpcontrole vermeldt elk van deze afbeeldingen ("Een afbeelding is te complex om te tekenen en wordt als grijs vak afgedrukt."). Voordat u afdrukt of exporteert, vraagt JeffPub één keer hoeveel er zijn, zodat u kunt annuleren of doorgaan. Staat de afbeelding in een kader dat te klein is voor de tekst, dan verschijnt alleen het afbeeldingsteken. Een JPEG-foto die veel langer zou duren om te openen dan een gewone foto, omdat hij in zoveel doorgangen (scans) is opgeslagen of omdat het grotendeels een zeer groot bestand is, wordt op dezelfde manier behandeld: hij blijft zoals hij is, verschijnt als hetzelfde grijze vak en wordt niet geopend. Een echte foto zit ruim onder die grens: een foto van 100 megapixel, opgeslagen in 10 doorgangen in een bestand van 40 MB, wordt geopend, net als foto's van 24 en 50 megapixel die daarop lijken (het traagste bestand dat wordt toegelaten, opent in ongeveer 3 seconden). Ook een foto op een pdf-pagina telt zo: een pagina met een foto met zoveel doorgangen wordt niet getekend en verschijnt als grijs vak. Een kleurenfoto van meer dan ongeveer 100 megapixel die in meerdere doorgangen is opgeslagen, zou meer dan 1 GB geheugen nodig hebben om te openen, dus wordt ook die niet geopend. De meeste foto's die we hebben getest gebruikten maximaal 14 doorgangen, en geen daarvan werd geweigerd.

## Een afbeelding aan zijn bestand koppelen

**Invoegen** plaatst een kopie van de afbeelding in de publicatie. Die kopie gaat mee waar de publicatie naartoe gaat, maar een publicatie met veel grote foto's wordt ook groot. Met een koppeling blijven de foto's in hun eigen bestanden.

- **Invoegen** kopieert de afbeelding in de publicatie. Dit is de gebruikelijke keuze.
- **Koppelen aan bestand** houdt alleen de locatie van het bestand bij en een klein voorbeeld van hooguit 512 pixels op de langste zijde. De afbeelding op de pagina, en in een afdruk, een pdf of een e-book, komt in volledige kwaliteit uit het bestand. Als het bestand wordt verplaatst of verwijderd, toont de pagina het kleine voorbeeld.
- **Invoegen en koppelen** doet beide. De publicatie bewaart de hele afbeelding en de koppeling. Wanneer u de publicatie opent en het bestand is veranderd, leest JeffPub het opnieuw in en vervangt de kopie.

JeffPub onthoudt de volledige locatie van het bestand, en ook waar het zich bevindt ten opzichte van de publicatie, bijvoorbeeld "de map Foto's ernaast". Als u de publicatie en de afbeeldingen samen verplaatst, wint de tweede manier, zodat de afbeeldingen opnieuw worden gevonden. Laat de mappen zoals ze waren.

JeffPub opent een gekoppeld bestand van een afbeelding alleen zelf wanneer het bestand in de map van de publicatie staat of in een map daarbinnen. Een afbeelding die aan een bestand elders is gekoppeld, toont zijn opgeslagen voorbeeld, wazig, en is gemarkeerd als **Niet bijgewerkt**, totdat u haar selecteert en in het Afbeeldingenbeheer op **Koppeling bijwerken** klikt. Zo kan een publicatie die iemand u stuurt niet in uw computer grijpen. Wilt u dat afbeeldingen vanzelf laden, bewaar ze dan in de map van de publicatie.

Het **Afbeeldingenbeheer** toont of elke afbeelding **Ingesloten**, **Gekoppeld**, **Ontbreekt**, **Gewijzigd** of **Niet bijgewerkt** is, en heeft knoppen om een koppeling bij te werken, naar een ander bestand te laten verwijzen of om te zetten in een kopie. Zie [Afbeeldingenbeheer](graphics-manager).

Wanneer u een publicatie opslaat als `.pub`-bestand, een Pack and Go-bestand maakt of per e-mail verstuurt, zet JeffPub elke gekoppelde afbeelding volledig in het bestand, zodat het niet afhankelijk is van bestanden die achterblijven. Ontbreekt een gekoppeld bestand dan, of is de afbeelding **Niet bijgewerkt**, dan gaat het kleine voorbeeld erin. Een `.pub`-bestand dat u opent, heeft nooit koppelingen: de afbeeldingen komen als kopieën binnen.

## Een tijdelijke aanduiding voor een afbeelding toevoegen

Een tijdelijke aanduiding is een leeg kader dat een plek reserveert voor een afbeelding. Klik op **Invoegen > Illustraties > Tijdelijke aanduiding voor afbeelding**, dubbelklik daarna op het kader en kies een bestand. De afbeelding vult het kader en de randen die eroverheen steken, worden verborgen. Een lege tijdelijke aanduiding wordt niet afgedrukt.

## Gratis afbeeldingen online zoeken

Klik op **Invoegen > Illustraties > Online-afbeeldingen**. Het deelvenster **Online-afbeeldingen** zoekt in twee gratis bibliotheken met afbeeldingen onder een open licentie: Openverse, dat veel verzamelingen omvat, en Wikimedia Commons, de bibliotheek met afbeeldingen van Wikipedia.

1. Kies een bibliotheek, typ waar u naar zoekt, zoals "rode schuur", en druk op Enter.
2. Klik op een afbeelding om te zien wie hem heeft gemaakt en welke licentie erop rust. Een licentie is de set regels voor het gebruik van de afbeelding. De meeste vragen dat u de maker noemt.
3. Klik op **Invoegen**. JeffPub zet de afbeelding op de pagina en gebruikt de titel als alternatieve tekst. Met een vinkje bij **Bronvermelding onder de afbeelding toevoegen** komt er onder de afbeelding een regel te staan, zoals "Rode schuur" door Pat Lee, CC BY 2.0.

Uw zoektermen gaan naar de bibliotheek die u kiest. Controleer bij elke afbeelding of de licentie past bij hoe u haar gaat gebruiken.

Een zoekactie toont maximaal 24 afbeeldingen. JeffPub gebruikt alleen beveiligde (https-)webadressen van een bibliotheek en laat een afbeelding weg waarvan het adres dat niet is. Van Wikimedia Commons komt een afbeelding breder dan 1.920 pixels als kopie van die breedte, niet als het oorspronkelijke bestand. Een download van meer dan 50 MB, of een die te lang duurt, wordt gestopt, en het deelvenster meldt dat de afbeelding niet kon worden gedownload of geladen.

## Een afbeelding bijsnijden

Bijsnijden verbergt de randen van een afbeelding.

1. Klik op de afbeelding en daarna op **Afbeeldingsopmaak > Bijsnijden > Bijsnijden**.
2. Sleep een greep om een deel van de afbeelding te verbergen. Sleep de afbeelding om haar binnen het kader te verschuiven.
3. Klik nogmaals op **Bijsnijden** of druk op **Esc**.

Ook in de groep **Bijsnijden**: **Verhouding** snijdt het kader bij tot een vorm, zoals een vierkant, 4 breed bij 3 hoog of 16 bij 9, rond het midden (de afbeelding blijft op de pagina staan waar ze stond). **Passend maken** toont de hele afbeelding in het kader, **Vullen** vult het kader, **Bijsnijden naar vorm** snijdt bij tot een vorm, zoals een ovaal, en **Bijsnijden wissen** toont de hele afbeelding weer.

## De uitstraling van een afbeelding wijzigen

Gebruik op het tabblad **Afbeeldingsopmaak** de groep **Aanpassen**:

- **Achtergrond verwijderen**: haalt de achtergrond van een afbeelding weg, zoals de effen muur achter een persoon of het witte om een logo. Klik op de afbeelding en daarna op **Achtergrond verwijderen**. JeffPub zoekt de kleuren langs de randen van de afbeelding en kleurt roze wat achtergrond lijkt. Is er te veel of te weinig weggehaald, klik dan op **Gebieden om te behouden markeren** of **Gebieden om te verwijderen markeren** op het tabblad **Achtergrond verwijderen** en sleep over de afbeelding; waar twee markeringen elkaar raken, wint de markering die u het laatst hebt getekend. **Wijzigingen behouden** (of Enter) beëindigt het en bewaart het resultaat, en **Alle wijzigingen weggooien** (of Esc) zet alles terug. De hele sessie is één stap om ongedaan te maken. De afbeelding wordt nooit afgeknipt: klik nogmaals op **Achtergrond verwijderen** om verder te markeren, of op **Oorspronkelijke afbeelding** om de hele afbeelding terug te zetten. Een zeer grote afbeelding toont een vak met **Annuleren** terwijl JeffPub werkt. Tekeningen die uit lijnen en vormen bestaan (SVG) en geanimeerde afbeeldingen kunnen geen achtergrond verliezen. Een .jpub-bestand bewaart de verwijdering, zodat u hem later weer kunt bewerken. **Oorspronkelijke afbeelding** haalt de verwijdering die hier is gemaakt weg; **Afbeelding wijzigen** is niet beschikbaar terwijl u markeert. Naar een andere pagina gaan, de afbeelding verwijderen of opslaan beëindigt Achtergrond verwijderen en bewaart wat u hebt gemarkeerd. Een .pub-bestand, een pdf, een webpagina of een e-book bevat alleen de afgewerkte afbeelding, en Compatibiliteit controleren meldt dat voor .pub. De afgewerkte afbeelding wordt opgeslagen op de grootte waarop ze wordt getoond, dus ze kan zacht lijken als een ander programma haar vergroot. JeffPub bouwt haar elke keer dat u hier opslaat opnieuw op uit het origineel.
- **Correcties**: kies een combinatie van helderheid en contrast, van min 40 tot plus 40 procent, of kies **Scherper maken** of **Zachter maken** (elk 25% en 50% in beide richtingen). **Object opmaken…**, onderaan het menu, heeft schuifregelaars.
- **Opnieuw kleuren** heeft ook vijf keuzes voor **Temperatuur**: negatief is koeler en blauwer, positief is warmer en roder.
- **Artistieke effecten**: toont een klein voorbeeld van uw afbeelding bij elk effect (**Vervagen**, **Potlood grijswaarden**, **Gloedranden** en **Mozaïek**). Kies er een om hem te gebruiken, of **Geen artistiek effect** om hem weg te halen. Elke keuze is één stap om ongedaan te maken, en **Oorspronkelijke afbeelding** haalt het effect weg. De afbeelding zelf wordt nooit veranderd. In een .pub-bestand wordt de afgewerkte afbeelding opgeslagen, en Compatibiliteit controleren meldt dat het effect daar niet kan worden gewijzigd. Een effect haalt het oorspronkelijke beeld niet uit het bestand: **Vervagen** en **Mozaïek** verbergen niets voor iemand die het bestand krijgt, want het origineel zit er nog in. Om het origineel te verwijderen, kiest u **Bestand**, daarna **Info**, daarna **Publicatie controleren** en klikt u naast **Oorspronkelijke afbeeldingen onder afbeeldingseffecten bewaard** op **Originelen verwijderen**. De afbeelding houdt dan alleen haar afgewerkte uiterlijk, en **Oorspronkelijke afbeelding** kan het origineel niet meer terugbrengen. Dezelfde lijst heeft **Weggesneden delen van afbeeldingen**: een bijgesneden afbeelding bewaart de delen die u buiten beeld hebt gesneden. **Bijgesneden delen verwijderen** snijdt elke afbeelding terug tot wat zichtbaar is, zodat de pagina precies even eruitziet (een afbeelding met een effect wordt eerst een afgewerkte afbeelding, en een afbeelding die kleiner wordt getekend dan ze is opgeslagen, blijft zoals ze is; de lijst zegt dat ook). Terwijl een effect nog wordt berekend, toont een afbeelding met **Vervagen** of **Mozaïek** een egale vlek in haar gemiddelde kleur, nooit de afbeelding die erachter zit, en wachten diashow, afdrukken en opslaan tot het klaar is.
- **Opnieuw kleuren**: maak de afbeelding Grijswaarden, Sepia, Verbleekt, Zwart-wit of een accenttint. **Transparante kleur instellen** maakt de kleur in de linkerbovenhoek van de afbeelding doorzichtig.
- **Transparantie…**: laat de hele afbeelding vervagen.
- **Oorspronkelijke afbeelding**: haalt elke wijziging in deze lijst weg, en ook de rand, de vorm en de effecten van de afbeelding. Ook het bijsnijden gaat weg, zodat het kader de hele afbeelding toont. Klik op de pijl ernaast voor **Afbeelding en grootte herstellen**, dat de afbeelding ook terugzet naar de grootte die zij in haar bestand heeft.
- **Afbeeldingen comprimeren…**: verkleint het bestand door de detail te verlagen naar 300, 220 of 96 ppi (pixels per inch). Standaard past dit elke afbeelding aan en verwijdert het bijgesneden gebieden.
- **Naar vormen omzetten**: zet een SVG-afbeelding (een tekening die uit lijnen en vormen bestaat) om in vormen die u kunt bewerken, afgeknipt waar de tekening ze afsnijdt. Tekst en afbeeldingen erin worden weggelaten.

## Stijlen, randen en effecten van afbeeldingen

Gebruik de groep **Afbeeldingsstijlen** op het tabblad **Afbeeldingsopmaak**:

- De **galerie** toont ongeveer twee dozijn kant-en-klare uitstralingen: kaders, schaduwen, weerspiegelingen, zachte randen, afgeronde en ovale vormen, een draai in de ruimte, een gloed en schuine randen. Een schuine rand is een schuin oplopende kant waardoor de afbeelding verhoogd lijkt. Elke tegel toont uw kleuren. Klik op een tegel om de afbeelding die uitstraling te geven. Een stijl bepaalt vorm, rand en effecten tegelijk en vervangt de bestaande. Het bijsnijden, de grootte en de kleuren blijven behouden.
- **Afbeeldingsrand** stelt de kleur, de **Dikte** (hoe dik de lijn is) en de **Streepjes** (een doorgetrokken, gestippelde of gestreepte lijn) in. **Geen omtrek** haalt de rand weg.
- **Afbeeldingseffecten** opent **Schaduw**, **Weerspiegeling**, **Gloed**, **Zachte randen**, **Schuine rand** en **3D-draaiing**. Elk heeft kant-en-klare keuzes. Kies er een om hem toe te voegen. De andere effecten blijven staan. Kies het eerste item, zoals **Geen schaduw**, om er een weg te halen. **Meer effectopties…** opent **Object opmaken**.

Elke stap is één keer ongedaan te maken.

## Bijschrift, alternatieve tekst en verwisselen

- **Afbeeldingsopmaak > Afbeeldingsstijlen > Bijschrift** voegt een tekstvak onder de afbeelding toe.
- Alternatieve tekst is een korte beschrijving voor mensen die de afbeelding niet kunnen zien, zoals gebruikers van een schermlezer. Klik met de rechtermuisknop op de afbeelding, kies **Object opmaken…**, open het tabblad **Alternatieve tekst** en typ bij **Alternatieve tekst**.
- **Afbeeldingsopmaak > Invoegen > Afbeelding wijzigen** zet een ander bestand in hetzelfde kader. Het kader behoudt zijn grootte, plaats en uiterlijk: de rand, de vorm, de effecten en de kleurwijzigingen. Heeft de nieuwe afbeelding dezelfde vorm als de oude, dan blijft het bijsnijden ook behouden. Heeft ze een andere vorm, dan vult ze het kader.
- Om twee afbeeldingen te verwisselen, sleept u de ene op de andere. Wanneer de tip **Loslaten om de afbeeldingen te verwisselen** toont, laat u los: de afbeeldingen wisselen van kader, en het kader dat u sleepte, gaat terug naar waar het was. Of houd Shift ingedrukt, klik op beide en klik op **Verwisselen**. Houd Ctrl ingedrukt tijdens het slepen om een afbeelding te kopiëren. Een kopie die u over een andere afbeelding laat los, blijft staan waar u haar neerzette, en er wordt niets verwisseld.

## Een werkblad invoegen

Een werkblad is een klein raster van cellen, met getallen, tekst en formules, dat op een pagina staat. Om er een toe te voegen, klikt u op **Invoegen > Tabellen > Werkblad** en wijst u daarna in het raster om te kiezen hoeveel kolommen en rijen het toont, en klikt u. U kunt ook de pijltoetsen gebruiken om te kiezen en daarna op **Enter** drukken. Het werkblad komt in het midden van de pagina en wordt meteen geopend, zodat u kunt beginnen met typen. Het raster biedt maximaal 10 kolommen bij 8 rijen; u kunt daarna, als het werkblad er staat, verder typen.

De andere keuzes in het menu **Werkblad** zijn **Leeg werkblad**, dat er een van 7 kolommen bij 10 rijen maakt, en **Vanuit klembord**, dat een werkblad invoegt dat is gekopieerd uit JeffWrite, JeffDeck of JeffCrunch. JeffPub bewaart een werkblad in het eigen bestand. Een .pub-bestand bewaart alleen de afbeelding ervan. Het invoegen en het typen dat daarop volgt, zijn twee stappen in de lijst om ongedaan te maken: één keer ongedaan maken haalt het typen weg, nog een keer haalt het werkblad weg.

Wilt u de uitstraling van een werkblad behouden, kopieer dan een bereik in JeffCrunch en gebruik **Vanuit klembord**: lettertypen, kleuren, randen, getalnotaties, kolombreedten, rijhoogten en samengevoegde cellen komen mee. Formules worden als hun waarden geplakt. Een werkblad bewaart wat u typt en de opmaak die u erop toepast wanneer u het bestand opslaat. Een bestandstype dat geen werkblad kan bewaren, bewaart alleen de afbeelding, en Compatibiliteit controleren meldt dat.

## Een werkblad op de pagina bewerken

Een werkblad dat als object op de pagina is geplakt (uit JeffDeck of JeffWrite), opent op de plek waar het staat. Dubbelklik erop, of selecteer het en druk op **Enter**, en de cellen verschijnen over de pagina, met het naamvak en de formulebalk erboven. Klik op een cel en typ. Om af te ronden, drukt u op **Esc**, klikt u ergens buiten het werkblad, of kiest u een opdracht van de pagina (Opslaan, Afdrukken en de andere bestandsopdrachten beëindigen het eerst): de pagina bewaart wat u hebt gedaan, als één stap die u ongedaan kunt maken. Terwijl het werkblad open is, toont het lint het eigen tabblad **Start** van het werkblad, met de groepen **Lettertype**, **Uitlijning**, **Getal**, **Cellen** en **Bewerken**, in plaats van de gewone tabbladen. Die komen terug zoals ze waren wanneer u klaar bent. Knippen, Kopiëren en Plakken van het venster zijn ondertussen uitgeschakeld, omdat ze op de pagina werken; druk eerst op **Esc** om ze daar te gebruiken. Terwijl u in een cel typt, geeft **Esc** die invoer op en blijft het werkblad open; elke andere manier van afronden bewaart de invoer. Kunnen de wijzigingen niet worden bewaard (het bestand zou te groot worden), dan meldt JeffPub dat en laat u verder bewerken of afronden zonder die wijzigingen. Een werkblad dat is gedraaid, gespiegeld of bijgesneden, een werkblad op een basispagina en een werkblad in een groep kunnen zo niet worden bewerkt, en JeffPub zegt welke. JeffPub heeft nog geen opdracht Object invoegen voor werkbladen, en een .pub-bestand bewaart alleen de afbeelding van het werkblad.

## Alle afbeeldingen bekijken

Klik op **Beeld > Weergeven > Afbeeldingenbeheer** om elke afbeelding in het deelvenster **Afbeeldingenbeheer** te zien. Selecteer er een en klik op **Ga naar** om er naartoe te gaan, op **Opslaan als…** om een kopie op te slaan, of op **Vervangen…** om een ander bestand te kiezen. Voor gekoppelde afbeeldingen zijn er ook **Koppeling bijwerken**, **Koppeling wijzigen…** en **Afbeelding insluiten**. Zie [Afbeeldingenbeheer](graphics-manager).

## Zie ook

- [Afbeeldingenbeheer](graphics-manager)
- [Vormen en lijnen tekenen](shapes)
- [Objecten verplaatsen, uitlijnen, groeperen en stapelen](arrange)
- [Het tabblad Afbeeldingsopmaak](tab-picture-format)
