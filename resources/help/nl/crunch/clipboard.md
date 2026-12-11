# Knippen, kopiëren en plakken

<!-- keywords: knippen, kopiëren, plakken, klembord, verplaatsen, dupliceren, speciaal, waarden, formules, opmaak, transponeren, lege cellen overslaan, optellen, aftrekken, vermenigvuldigen, delen, bewerking, samengevoegd, tekst, tabblad, html, webpagina, ander programma, Escape, lopende mieren, rand, kolombreedten, notities, opmerkingen, getalnotaties, alles behalve randen, afbeelding, bitmap, kopiëren als afbeelding, afgedrukte afbeelding, zoals afgedrukt, plakken als koppeling, hyperlink, tekstimport, tekst met scheidingstekens, tekst neerzetten, komma, puntkomma, csv, scheidingsteken, standaard plakken instellen, standaard plakken, vaste breedte -->

**Kopiëren** (**{key:Copy}**) zet een kopie van de geselecteerde cellen op het klembord, een plek waar de computer één ding tegelijk bewaart. **Plakken** (**{key:Paste}**) zet wat op het klembord staat in de cellen, beginnend bij de geselecteerde cel. **Knippen** (**{key:Cut}**) werkt als kopiëren, maar bij het plakken worden de cellen verplaatst en wordt de oude plek leeggemaakt.

Een bewegende gestippelde rand toont de cellen die zijn gekopieerd of geknipt. Druk op **Esc** om de rand weg te halen; de cellen kunnen dan niet meer worden geplakt. Geknipte cellen worden ook losgelaten wanneer u vóór het plakken iets anders wijzigt (typen, invoegen, ongedaan maken): knip ze opnieuw als u ze nog wilt verplaatsen.

## Plakken binnen JeffCrunch

Alles komt mee: de waarden, de formules, de opmaak en de samengevoegde cellen. Een formule blijft verwijzen naar dezelfde plaatsen *ten opzichte van de plek waar ze staat*. Voorbeeld: kopieer **=A1*2** uit B1 en plak die in B5, dan wordt het **=A5*2**. Een deel met een dollarteken, zoals **$A$1**, blijft zoals het is. Als u een blok selecteert dat een geheel aantal keren zo groot is als wat u hebt gekopieerd, wordt de kopie herhaald om het te vullen: kopieer één cel, selecteer twintig cellen, plak, en alle twintig krijgen de waarde.

Een geplakt getal dat te breed is voor een kolom die nog zijn oorspronkelijke breedte heeft, maakt de kolom breder.

## Knippen verplaatst cellen

Wanneer u cellen knipt en plakt, worden de cellen echt verplaatst. Elke formule die naar die cellen verwees, verwijst nu naar hun nieuwe plek. Voorbeeld: B1 bevat **=A1+A2**. Knip A1:A2 en plak in E4, dan wordt B1 **=E4+E5**. Wat er stond in de cellen waarop u plakt, is weg (**Ongedaan maken** haalt het terug), en een formule die een van die cellen las, toont **#VERW!**, omdat de cel die hij las er niet meer is. Als de geknipte cellen maar een deel van een samengevoegde cel zijn, of u plakt maar over een deel ervan, wordt niets verplaatst: selecteer de hele samengevoegde cel. Wanneer u cellen naar een ander blad knipt, blijven de formules lezen uit de cellen die ze vroeger lazen (ze vermelden het blad erbij). Het klembord wordt na een knip- en plakactie leeggemaakt.

## Plakken speciaal

**Ctrl+Alt+V**, of de pijl onder **Plakken** op het tabblad Start, laat u kiezen wat u plakt:

- **Alles**, **Formules**, **Waarden** of **Opmaak**. *Waarden* zet een formule om in het getal of de tekst die hij toont. Cellen die u in een andere werkmap hebt gekopieerd, komen mee met hun uiterlijk (lettertypen, kleuren, vullingen, randen, uitlijning en getalnotaties), zoals ze daar werden getoond, zodat een tabel die u tussen twee werkmappen kopieert er in beide hetzelfde uitziet. Samengevoegde cellen en voorwaardelijke opmaak die binnen de gekopieerde cellen vallen, komen ook mee (voorwaardelijke opmaak geldt alleen voor de cellen die u hebt gekopieerd en vervangt die van de cellen waarop u plakt). Opmaak die naar een ander blad of een andere werkmap verwijst, wordt weggelaten, en JeffCrunch laat dat weten. De koppelingen en notities van de gekopieerde cellen komen mee, met **Alles** (de koppelingen die de cellen waarop u plakt hadden, worden vervangen). Een koppeling naar een plek in een werkmap waaruit u kopieerde, wordt weggelaten wanneer deze werkmap dat blad niet heeft, en JeffCrunch laat dat weten. Bij het plakken van **Waarden** of **Formules** komt hiervan niets mee.
- **Doelthema gebruiken**: alles, maar de kleuren en lettertypen die uit het thema van de werkmap komen (zoals *Accent 1* of het lettertype van de hoofdtekst) volgen de werkmap waarin u plakt, in plaats van de kleuren en lettertypen te behouden die ze in de werkmap van de bron hadden. Voorbeeld: een cel met *Accent 1*, die in de eerste werkmap blauw is en in de tweede groen, wordt groen. Als beide werkmappen hetzelfde thema hebben, maakt dit geen verschil.
- **Alles behalve randen**: alles, maar de cellen houden de randen die ze hadden.
- **Formules en getalnotaties** of **Waarden en getalnotaties**: de formules (of de waarden) komen mee met de manier waarop de getallen worden getoond, zoals procent of datum, maar niet de kleuren, lettertypen of randen. De cellen houden het uiterlijk dat ze hadden.
- **Kolombreedten**: de kolommen waarin u plakt, krijgen de breedten van de gekopieerde kolommen.
- **Opmerkingen en notities**: de notities van de gekopieerde cellen worden op de cellen gezet waarin u plakt. Geen celwaarde verandert.
- Een **bewerking**: **Optellen**, **Aftrekken**, **Vermenigvuldigen** of **Delen**. De gekopieerde getallen worden gecombineerd met de getallen die al in de cellen staan. Voorbeeld: de cellen bevatten 10 en 20, u kopieerde 5, en u koos *Vermenigvuldigen*: ze worden 50 en 100.
- **Lege cellen overslaan**: lege cellen in de kopie laten de cellen waarop ze terechtkomen zoals ze waren.
- **Transponeren**: rijen worden kolommen en kolommen worden rijen.

## De knop Plakopties

Direct nadat u cellen hebt geplakt die u in JeffCrunch hebt gekopieerd, verschijnt een kleine knop **Plakopties** bij de laatste cel die u hebt geplakt. Klik erop om een andere manier te kiezen waarop dezelfde cellen worden geplakt: **Brontekst-opmaak behouden** (alles), **Waarden**, **Formules**, **Opmaak**, **Zonder randen**, **Doelthema gebruiken**, **Formules en getalnotatie**, **Waarden en getalnotatie**, **Bronkolombreedten behouden** of **Transponeren**. JeffCrunch neemt het plakken terug en voert het opnieuw uit op die manier. De wijziging is één stap: één keer **Ongedaan maken** haalt het hele plakken terug, hoe vaak u ook van gedachten bent veranderd. Voorbeeld: kopieer A1:B2, waarbij B1 **=A1*2** is, en plak in F5. Kies **Waarden** en G5 bevat het getal 2 in plaats van **=F5*2**; kies **Brontekst-opmaak behouden** en de formule is er weer.

Met het toetsenbord tikt u na het plakken op de **Ctrl**-toets (de **Control**-toets op een Mac) om het menu van de knop te openen, en kiest u met de pijltjestoetsen en **Enter**. De knop verdwijnt wanneer u een cel of iets anders in de werkmap wijzigt, iets anders kopieert, op **Esc** drukt, of de laatst geplakte cel uit beeld scrolt (hij komt terug wanneer u terugscrolt). Hij wordt niet aangeboden na knippen en plakken, of bij tekst uit een ander programma.

## Plakken als koppeling, Plakken als hyperlink en Tekstimport plakken

Er zijn nog drie keuzes in de pijl onder **Plakken**. Ze werken op cellen die u in dezelfde werkmap hebt gekopieerd, behalve de laatste.

- **Plakken als koppeling** zet in elke cel een formule die naar de gekopieerde cel verwijst. Voorbeeld: kopieer A1:B2, selecteer D4 en gebruik **Plakken als koppeling**: D4 wordt **=Blad1!$A$1**. Wanneer A1 verandert, verandert D4 mee. Een gekopieerde lege cel toont 0.
- **Plakken als hyperlink** zet in elke cel dezelfde woorden die de gekopieerde cel toont, en maakt elk ervan een koppeling naar de gekopieerde cel. Houd **Ctrl** ingedrukt en klik erop om naar die cel te gaan. Dit werkt op maximaal 2.000 cellen tegelijk.
- **Tekstimport plakken** is voor tekst uit een ander programma. Het opent hetzelfde venster als het openen van een tekstbestand: u geeft aan wat de stukken scheidt (een komma, een tab, een spatie, een puntkomma, een verticale streep of iets anders), wat een stuk tussen aanhalingstekens zet, welke rij als eerste wordt gebruikt en hoe elke kolom wordt gelezen (zoals getypt, als tekst, als datum, of weggelaten). Sommige tekst zet de stukken in kolommen van dezelfde breedte, met spaties ertussen. Vink **De kolommen hebben een vaste breedte** aan en geef aan waar elke kolom begint: elke regel wordt op die plaatsen geknipt, en de spaties rond elk stuk worden verwijderd. Kies *Tekst* voor een kolom met codes zoals 007, zodat de nullen blijven staan. De stukken gaan in cellen, beginnend bij de geselecteerde cel, als één stap die u ongedaan kunt maken.

## Tekst met komma's, puntkomma's of kolommen

Wanneer de tekst die u uit een ander programma plakt duidelijk een tabel is, opent JeffCrunch hetzelfde venster als het openen van een tekstbestand, zodat u kunt controleren hoe de tekst wordt gesplitst voordat er iets in de cellen komt. Dit gebeurt alleen bij een gewone **Plakken** (**{key:Paste}**), nooit bij **Plakken speciaal** of een van de keuzes ervan. Het gebeurt wanneer de tekst minstens twee regels heeft en geen tab, en ofwel elke regel hetzelfde aantal stukken heeft, minstens drie, gescheiden door komma's, puntkomma's of verticale streepjes, met in elke kolom iets; (een stuk tussen aanhalingstekens mag een komma bevatten); ofwel de stukken in kolommen van dezelfde breedte staan, met op elke regel dezelfde spaties ertussen (minstens drie regels, en minstens twee tussenruimten). Getallen met duizendtalkomma's, zoals 1,234, en regels code of lijsten die eindigen op een komma of puntkomma worden niet als tabel gezien. Het venster begint met de manier waarop de tekst volgens de vaststelling is gesplitst. Als de getallen komma's als decimaalteken hebben en de stukken door puntkomma's worden gescheiden, is de komma het decimaalteken. Klik op **OK** om de stukken te plaatsen, of op **Annuleren** om niets te plaatsen.

Voorbeeld: kopieer deze regels uit een e-mail.

    name,qty,price
    Apple,12,1.50
    Pear,3,0.25

Plak ze met een derde kolom, zoals een prijs, en het venster toont drie kolommen, met **Komma** aangevinkt. Eén zin op één regel, of regels met een verschillend aantal komma's, of slechts twee stukken per regel, worden als woorden geplakt, zonder venster. Tekst met tabs gaat rechtstreeks in de cellen, zoals altijd. Om het venster voor elke tekst te openen, kiest u **Tekstimport plakken** (hierboven).

Hetzelfde gebeurt wanneer u tekst uit een ander programma naar het raster sleept en daar neerzet: ze gaat in de geselecteerde cel. Een neerzetting op een andere plek in het venster doet niets.

## Standaard plakken instellen

**Standaard plakken instellen** is de laatste keuze in de pijl onder **Plakken**. Het bepaalt wat de knop **Plakken** en **{key:Paste}** plaatsen wanneer u cellen hebt gekopieerd: alles (in het begin), of alleen de waarden, alleen de formules, alleen de opmaak, enzovoort. Voorbeeld: kies *Waarden*, en een gekopieerde formule komt als het getal dat hij toont. De keuze blijft bewaard voor de volgende keer. Ze verandert niets aan **Plakken speciaal** of aan de keuzes in het menu, en tekst uit andere programma's wordt zoals die is geplakt. Kies *Alles* om terug te gaan.

Dezelfde keuze staat op de pagina **Bewerken** van **Opties**, in twee vakken: één voor cellen die u in deze werkmap hebt gekopieerd, en één voor cellen die u in een andere werkmap hebt gekopieerd. Totdat u voor een andere werkmap een keuze maakt, volgt die de eerste.

## Het menu Plakken en afbeeldingen

De pijl onder **Plakken** toont de gebruikelijke keuzes, en ook **Zonder randen**, **Doelthema gebruiken**, **Formules en getalnotatie**, **Waarden en getalnotatie**, **Bronkolombreedten behouden** en **Opmerkingen en notities**. Ze zijn gelijk aan de keuzes in Plakken speciaal, één klik per keuze.

De pijl naast **Kopiëren** heeft **Kopiëren als afbeelding** en **Kopiëren als bitmap**. Elk zet een afbeelding van de geselecteerde cellen op het klembord, getekend zoals u ze ziet, met de rasterlijnen. Een bitmap heeft de grootte van het scherm. Een afbeelding heeft twee keer zoveel punten, dus blijft scherp wanneer ze groter wordt gemaakt. **Kopiëren als afgedrukte afbeelding** tekent de cellen zoals het papier ze zou tonen: de rasterlijnen staan er alleen op als de paginainstelling ze afdrukt. Plak die in JeffWrite of JeffDeck als afbeelding. Passen de cellen niet in één afbeelding, selecteer dan minder cellen.

## Tussen programma's

Wanneer u kopieert, zet JeffCrunch de cellen ook als tekst op het klembord (cellen gescheiden door tabs, één rij per regel) en als tabel voor webpagina's, zodat andere programma's ze kunnen gebruiken. Wanneer u iets plakt dat niet uit JeffCrunch komt, tekst met tabs of een tabel van een webpagina of een andere spreadsheet, gaat elk stuk in een eigen cel en wordt het gelezen alsof u het had getypt: getallen, datums en formules die met een is-gelijkteken beginnen. Kopiëren uit een andere werkmap die in JeffCrunch open is, brengt waarden, formules en de manier waarop de cellen eruitzien mee (getalnotaties, lettertypen, vullingen, randen en uitlijning). Plak ze in JeffDeck of JeffPub, en ze komen als tabel die de lettertypen, tinten, randen en de getallen behoudt zoals ze worden getoond (zie **Cellen als tabel plakken** in hun Help).

## Wat niet kan worden geplakt

JeffCrunch laat u weten en wijzigt niets wanneer het plakken in een deel van een **matrixformule** zou komen, over de rij met kolomnamen van een **tabel**, in vergrendelde cellen van een **beveiligd blad**, voorbij het einde van het blad, of in meer dan 100.000 cellen. Een hele **matrixformule** kan worden geknipt en verplaatst (selecteer al zijn cellen); een deel ervan, een gegevenstabel, of de rij met namen van een tabel kan niet.

## Het deelvenster Klembord

Het deelvenster Klembord onthoudt de laatste 24 dingen die u in het programma van dit venster hebt gekopieerd of geknipt, zodat u een oudere kunt plakken zonder ze opnieuw te kopiëren. Klik op het kleine pijltje in de hoek van de groep **Klembord** op het tabblad **Start** (of druk op **Alt**, daarna **H**, daarna **FO**) om het te openen. Er verschijnt een paneel naast de pagina.

Elk item toont een kleine voorvertoning en wat voor soort ding het is: tekst, opgemaakte tekst, cellen, een afbeelding, vormen of dia's. Het nieuwste staat bovenaan. Klik op een item om het te plakken waar de cursor of de selectie staat. Het wordt geplakt zoals elke andere plakactie: één stap van **Ongedaan maken** haalt het terug, en de knop Plakopties verschijnt zoals gewoonlijk.

- **Alles plakken** plakt elk item, het oudste eerst, zodat ze in de volgorde staan waarin u ze kopieerde.
- **Verwijderen** haalt het gekozen item weg. **Alles wissen** haalt ze alle weg.
- Het deelvenster verzamelt alleen zolang het open is. Om ook na het sluiten te blijven verzamelen, vinkt u **Blijven verzamelen wanneer dit deelvenster is gesloten** aan. De keuze wordt onthouden, en het verzamelen begint wanneer het programma start, al voordat u het deelvenster opent.
- Om ook te verzamelen wat u in andere programma's kopieert, vinkt u **Ook verzamelen wat in andere programma's wordt gekopieerd** aan. Alleen platte tekst en afbeeldingen worden bewaard, en de instelling staat elke keer uit wanneer u het programma opent. Met deze optie aan wordt een kopie uit een ander programma helemaal gelezen voordat dit programma beslist of het wordt bewaard, dus een zeer grote kopie kan dit programma even laten pauzeren en evenveel geheugen gebruiken als de kopie groot is. Er wordt maar één vorm gelezen: de tekst als die er is, anders één afbeelding. Met deze optie uit wordt niets gelezen dat in andere programma's is gekopieerd.

De items worden alleen in het geheugen van het programma bewaard. Er wordt niets naar een bestand opgeslagen, en de lijst wordt leeggemaakt wanneer u het laatste venster van het programma sluit. Een item blijft in de lijst nadat het document waaruit het komt, is gesloten. Een item van meer dan 8 MB wordt niet bewaard, en het deelvenster laat u weten wanneer dat gebeurt; een afbeelding telt 4 bytes per punt (pixel), dus een afbeelding van meer dan ongeveer 2 miljoen pixels is te groot. Alle items samen worden beperkt tot 64 MB, en de oudste gaan eerst. Alles wat een wachtwoordbeheerder als geheim markeert, wordt nooit bewaard.
