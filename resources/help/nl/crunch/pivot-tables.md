# Draaitabellen

<!-- keywords: ander bestand, andere werkmap, externe bron, formules weergeven, berekend veld, berekend item, berekeningsvolgorde, formuleveld, rapportfilterpagina's, draaitabel, omlaag doorklikken, omhoog doorklikken, draaitabel invoegen, maken, selecteren, draaitabel verplaatsen, getpivotdata, getpivotdata genereren, vernieuwen, alles vernieuwen, gegevensbron wijzigen, veldenlijst, velden, rijen, kolommen, waarden, filters, rapportfilter, totaalsom, subtotaal, indeling, compact, overzicht, tabelvorm, wissen, waardeveldinstellingen, som, aantal, gemiddelde, waarden weergeven als, percentage van totaal, verschil, lopend totaal, getalnotatie, veldinstellingen, sorteren, filteren, top, groeperen, datums, maanden, jaren, uitvouwen, samenvouwen, opties, stijl, gestreepte rijen, lege rijen, labels herhalen, vernieuwen bij openen van bestand, draaigrafiek, segmentering, tijdlijn, details weergeven, omlaag doorklikken, omhoog doorklikken, rijen achter een waarde, draaitabelgegevens -->

Een draaitabel is een klein rapport dat is gemaakt van een lange lijst. De lijst heeft bijvoorbeeld één rij voor elke verkoop; het rapport telt de verkopen op per regio en per maand. U hoeft geen formules te schrijven. U geeft aan welke kolommen van de lijst aan de zijkant komen, welke boven aan de bovenkant komen en welke wordt opgeteld, en het rapport vult zichzelf in.

## Een voorbeeld

Hier is een lijst in de cellen A1 tot en met C7. Elke rij is één verkoop.

| Regio | Maand | Bedrag |
|---|---|---|
| Oost | Jan | 10 |
| Oost | Jan | 5 |
| Oost | Feb | 20 |
| West | Jan | 7 |
| West | Feb | 3 |
| West | Feb | 4 |

Een draaitabel met **Regio** aan de zijkant, **Maand** boven aan en de som van **Bedrag** in het midden ziet er zo uit.

| Som van Bedrag | Maand | | |
|---|---|---|---|
| Regio | Jan | Feb | Eindtotaal |
| Oost | 15 | 20 | 35 |
| West | 7 | 7 | 14 |
| Eindtotaal | 22 | 27 | 49 |

Oost in januari is 15, omdat de twee rijen van Oost voor januari, 10 en 5, worden opgeteld. De kolom Eindtotaal telt elke rij op, de rij Eindtotaal telt elke kolom op, en de cel in de hoek telt alles op.

De gebruikte begrippen:

- **Veld** is een kolom van de lijst. Regio, Maand en Bedrag zijn velden.
- **Rijen**, **Kolommen** en **Waarden** zijn de drie plaatsen waar een veld kan staan. Een veld in Rijen geeft één regel voor elk van zijn verschillende items; een veld in Kolommen geeft één kolom voor elk item; een veld in Waarden is het veld dat wordt opgeteld. Een vierde plaats, **Filters**, bevat een veld dat de rijen weglaat die u niet kiest.
- Een **cache** (de draaitabelcache) is een kopie van uw lijst die de draaitabel in het bestand bewaart, zodat de totalen kunnen worden getoond zonder naar de cellen te kijken. Het rapport wordt berekend op basis van de cache, niet op basis van de cellen, en verandert dus niet wanneer de cellen veranderen. **Vernieuwen** kopieert de cellen opnieuw naar de cache.

## Een draaitabel maken

1. Klik op een cel in de lijst, of selecteer de cellen die u wilt gebruiken. De lijst heeft een rij met namen boven de gegevens nodig.
2. Kies **Invoegen** en daarna **Draaitabel**.
3. Het vak toont de cellen waarin de gegevens staan. Wijzig ze als ze niet kloppen. U kunt ook de naam van een tabel typen. Om een lijst te gebruiken die in een ander bestand staat, kiest u **Een bereik in een ander bestand**, selecteert u het bestand met **Bladeren** en typt u het bereik, of de naam van een tabel of een naam die u in dat bestand hebt gemaakt, zoals `Blad1!A1:D100`. JeffCrunch leest werkmappen (`.xlsx`, `.xlsm`, `.xls` en `.ods`) en `.csv`-bestanden.
4. Kies waar de draaitabel komt: **Een nieuw blad** (de standaard), of een cel op dit blad of een ander blad. Kies een plek waar niets anders staat, want de lege tabel beslaat ongeveer achttien rijen en drie kolommen.
5. Kies **OK**. De tabel begint leeg en het deelvenster **Draaitabelvelden** wordt geopend. Vink de velden aan die u wilt hebben: een veld met getallen wordt opgeteld, en elk ander veld wordt een rij. Verplaats daarna de velden naar de vakken zoals in de volgende secties wordt beschreven.

Wanneer de gegevens in een ander bestand staan, bewaart de draaitabel een kopie ervan, zodat de tabel werkt en wordt opgeslagen zonder dat bestand. Zie Gegevens in een ander bestand hieronder.

Een nieuw blad is een eigen stap van Ongedaan maken, en de tabel ook. Wanneer u opslaat als .xlsx, wordt de tabel geschreven zoals het oorspronkelijke programma er een schrijft, zodat hij daar als draaitabel opent. Een kopie die als .xls of .ods is opgeslagen, bewaart de getallen die de tabel toont in de cellen, maar niet de tabel zelf, en het opslaan meldt dat.

## GETPIVOTDATA: één getal uit een draaitabel lezen

`GETPIVOTDATA` geeft het getal dat een draaitabel toont voor de waarden en de rijen en kolommen die u opgeeft. Voor het voorbeeld hierboven:

`=GETPIVOTDATA("Som van Bedrag"; $E$3; "Regio"; "Oost"; "Maand"; "Jan")` geeft 15.

- Het eerste argument is de naam van de waarde, zoals de tabel die toont (bijvoorbeeld Som van Bedrag). De naam van het veld dat wordt opgeteld (Bedrag) werkt ook.
- Het tweede argument is elke cel van de draaitabel.
- Daarna volgen paren van een veld en een van zijn items. Geeft u alleen Regio en Oost op, dan krijgt u het totaal van Oost, 35. Geeft u niets op, dan krijgt u het eindtotaal, 49. De velden die u opgeeft moeten de eerste velden in de rijen zijn, of de eerste velden in de kolommen, in die volgorde.
- Als de tabel het getal niet toont, toont de cel `#VERW!`.

Wanneer u tijdens het typen van een formule op een waarde van een draaitabel klikt, schrijft JeffCrunch deze formule voor u, zodat die nog steeds het juiste getal leest nadat de tabel is herschikt. Om dit uit te schakelen, kiest u **Opties** op het tabblad **Draaitabel** en haalt u het vinkje weg bij het selectievakje over GETPIVOTDATA.

## Wat JeffCrunch doet met een draaitabel

Een draaitabel in een werkmap wordt getoond zoals hij is opgeslagen. Als u er niets aan verandert, wordt het bestand opgeslagen met de draaitabel precies zoals hij was. Wanneer u de tabel vernieuwt of wijzigt, berekent JeffCrunch het rapport opnieuw, zet de nieuwe getallen in de cellen en schrijft de draaitabel terug, zodat het programma dat hem heeft gemaakt hem zonder problemen opent.

JeffCrunch berekent draaitabellen die optellen, tellen, gemiddelden berekenen enzovoort, die datums en getallen groeperen, en die waarden tonen als een aandeel, een verschil of een lopend totaal. Een draaitabel die een waarde als rang of als aandeel van een bovenliggend item toont, groepen items bevat die iemand met de hand heeft gemaakt, of een gegevensmodel gebruikt, wordt getoond en bewaard zoals hij is opgeslagen, en de opdrachten melden dat ze hem niet kunnen wijzigen.

Klik op een willekeurige cel van een draaitabel. Het tabblad **Draaitabel** verschijnt.

## Vernieuwen

**Vernieuwen** leest de cellen waaruit de draaitabel is gemaakt en berekent het rapport opnieuw. Nieuwe items komen na de items die er al zijn; items die zijn verdwenen, vallen weg. Kolombreedten en de indeling die u hebt gekozen, blijven behouden. **Alles vernieuwen**, op het tabblad **Gegevens** en op het tabblad **Draaitabel**, doet hetzelfde voor elke draaitabel in de werkmap.

Als het rapport zou groeien over cellen die iets bevatten, vernieuwt JeffCrunch niet. Het meldt welke cellen in de weg staan. Maak ze leeg of verplaats de draaitabel, en vernieuw opnieuw.

**Ongedaan maken** neemt een vernieuwing in één stap terug.

## Gegevensbron wijzigen

**Gegevensbron wijzigen** vraagt om de cellen waarin de lijst staat, inclusief de eerste rij met namen. Typ ze zoals `Blad1!A1:D100`, of typ de naam van een tabel of een naam die u hebt gemaakt. JeffCrunch leest ze en berekent het rapport opnieuw. Als een veld van de lijst in de nieuwe cellen dezelfde naam heeft, blijft zijn plaats in het rapport behouden.

U kunt de tabel ook op een bereik in een ander bestand laten wijzen. Kies in het vak **Een bereik in een ander bestand**, selecteer het bestand en typ het bereik daarin. Met **Een bereik in deze werkmap** wijst de tabel weer naar cellen hier. Beide wijzigingen zijn één stap van Ongedaan maken.

## Gegevens in een ander bestand

Een draaitabel die is gemaakt van een ander bestand, bewaart de gegevens waarop hij is gebaseerd in deze werkmap, zodat u de werkmap kunt openen, wijzigen en opslaan wanneer het andere bestand er niet meer is. **Vernieuwen** leest het andere bestand opnieuw. Als het bestand is verplaatst, ontbreekt, te groot is, geen werkmap is of het bereik niet meer heeft, behoudt de tabel de gegevens die hij had, en een melding zegt dat het bestand niet kon worden gelezen. Een bestand dat op een andere computer in uw netwerk staat, wordt pas gelezen wanneer u het zelf kiest in **Gegevensbron wijzigen**. Eén vernieuwing leest elk bestand één keer, en in totaal maximaal 32 bestanden, 1 GB en 30 seconden; een tabel die daarboven uitkomt, behoudt zijn gegevens.

Als een werkmap aangeeft dat de draaitabel opnieuw moet worden gelezen wanneer de werkmap wordt geopend, en de gegevens van de tabel staan in een ander bestand, vraagt JeffCrunch eerst om toestemming, op dezelfde manier als bij de koppelingen naar andere werkmappen. Totdat u ja zegt, wordt geen enkel bestand gelezen.

Een werkmap die als .xlsx is opgeslagen, bewaart waar het bestand staat. Wanneer u het bestand in het vak kiest, wordt het volledige adres opgeslagen. Een werkmap die door een ander programma is gemaakt, waarvan de tabel naar een bestand verwijst met een korte padnaam zoals `Prijzen.xlsx`, behoudt dat pad, en JeffCrunch zoekt het bestand in dezelfde map als de werkmap. Wanneer u met **Opslaan als** de werkmap in een andere map opslaat, wordt zo'n pad herschreven zodat het nog steeds naar hetzelfde bestand verwijst. Vernieuwen volgt geen koppelingen die het andere bestand naar nog andere bestanden heeft.

## Wissen

**Wissen** heeft twee keuzes. **Filters wissen** verwijdert elk filter en toont alle items weer. **Alles wissen** haalt elk veld uit het rapport en laat het leeg, klaar om opnieuw op te bouwen.

## Omlaag en omhoog doorklikken

## Rapportfilterpagina's

Een filter staat boven een draaitabel en laat u één item tegelijk bekijken, zoals één maand. **Rapportfilterpagina's weergeven** op het tabblad **Draaitabel** maakt voor elk item tegelijk een pagina. Elke pagina is een nieuw blad, genoemd naar het item, met een eigen kopie van de tabel. Het filter van elke kopie is ingesteld op dat item. Heeft de tabel meer dan één filter, dan kiest u het filter dat u wilt gebruiken. Eén **Ongedaan maken** verwijdert alle pagina's.

Wanneer een rapport meer dan één veld in de rijen heeft, kan een item van het eerste veld worden opengeklapt of dichtgeklapt. Klik op de cel met de naam van het item en kies **Omhoog doorklikken** om het dicht te klappen: de regels van het volgende veld eronder worden verborgen en alleen het totaal blijft staan. **Omlaag doorklikken** opent het weer. Een item van het laatste veld heeft niets eronder. Elk is één **Ongedaan maken**.

## Sorteren en filteren vanuit het rapport

Klik op de naam van een item in het rapport (een naam aan de zijkant of boven aan de bovenkant, of het bijschrift van een veld aan de zijkant) en kies **Sorteren van A naar Z** of **Sorteren van Z naar A** om de items van dat veld te ordenen. Klik op een getal in een kolom **Eindtotaal** om de regels in plaats daarvan te ordenen op die waarde. De cellen worden nooit één voor één gesorteerd: het rapport wordt opnieuw berekend in de nieuwe volgorde, als één stap van **Ongedaan maken**. Om te sorteren op een waarde in een andere kolom, opent u **Veldinstellingen**. Klikt u ergens waar geen item staat, dan meldt JeffCrunch wat u moet aanklikken.

**Filteren** op het tabblad Gegevens, met de cursor op een item, opent **Veldinstellingen** voor dat veld, waar de filters staan. Het zet geen filter op de cellen van het blad.

## Selecteren en verplaatsen

**Selecteren** op het tabblad **Draaitabel** selecteert een deel van het rapport: **Hele draaitabel**, **Waarden** (de getallen), of **Labels** (de namen aan de zijkant; heeft het rapport geen namen aan de zijkant, dan de namen boven aan de bovenkant). **Draaitabel verplaatsen…** vraagt om een cel op hetzelfde blad en tekent het rapport opnieuw met de eerste cel daar. De cellen die het achterlaat, worden leeggemaakt. Formules die naar de cellen van het rapport verwijzen, volgen ze, zoals bij knippen en plakken. Als de nieuwe plek iets bevat, verplaatst JeffCrunch het rapport niet en meldt het dat. Eén **Ongedaan maken** brengt het terug.

## Het deelvenster met velden

**Veldenlijst** op het tabblad **Draaitabel** opent het deelvenster **Draaitabelvelden**. Het toont de velden van de lijst met een vakje ernaast, en daaronder de vier plaatsen: **Filters**, **Kolommen**, **Rijen** en **Waarden**.

- Vink een veld aan om het toe te voegen. Een veld dat alleen getallen bevat, gaat naar **Waarden** en wordt opgeteld; elk ander veld gaat naar **Rijen**.
- Haal het vinkje weg om een veld overal te verwijderen.
- Klik op een veld in een van de vier plaatsen en kies **Verplaatsen naar** om het naar een andere plaats te brengen. De opdrachten **Omhoog verplaatsen** en **Omlaag verplaatsen** wijzigen de volgorde op zijn plaats, en **Veld verwijderen** haalt het weg.
- Bij meer dan één waarde verschijnt een regel met de naam **Waarden** in **Kolommen**. Verplaats hem naar **Rijen** om de waarden aan de zijkant te zetten.
- **Waardeveldinstellingen** (dubbelklik op een waarde, of gebruik de knop) stelt de naam in die het rapport voor de waarde toont en hoe ze wordt opgeteld: **Som**, **Aantal**, **Aantal getallen**, **Gemiddelde**, **Max**, **Min**, **Product**, **StDev** en **StDevp** (de standaarddeviatie van een steekproef, of van alle waarden), en **Var** en **Varp** (de variantie van hetzelfde). Het stelt ook in hoe de waarde wordt getoond en de getalnotatie ervan. Zie de volgende sectie.
- **Veldinstellingen** (dubbelklik op een veld in Filters, Kolommen of Rijen, of gebruik de knop) stelt één veld in. Zie "Veldinstellingen".

Elke wijziging is één stap van **Ongedaan maken**.

## Waarden weergeven als, en de getalnotatie van een waarde

In **Waardeveldinstellingen** verandert **Waarden weergeven als** wat een cel van het rapport toont.

- **% van eindtotaal**: de cel gedeeld door het totaal van het hele rapport. In het voorbeeld is Oost in januari 15 van 49, dat is 30,6%.
- **% van kolomtotaal** en **% van rijtotaal**: de cel gedeeld door het totaal van zijn kolom, of van zijn rij.
- **Index**: hoe de cel zich verhoudt tot wat zijn rij en kolom zouden geven als de gegevens gelijkmatig verdeeld waren. Een getal boven 1 betekent meer dan het gelijke aandeel.
- **Verschil van**, **% van** en **% verschil van**: de cel vergeleken met een ander item van een veld. Kies het **Basisveld** (een veld in Rijen of Kolommen) en het **Basisitem** (een van zijn items, of het vorige of volgende). Met Maand als basisveld en Jan als basisitem laat februari zien hoeveel meer of minder het is dan januari. Het basisitem zelf blijft leeg bij een verschil, en is 100% bij **% van**.
- **Lopend totaal in**: elke cel telt de cellen ervoor op langs het basisveld.
- **Rang van klein naar groot** en **Rang van groot naar klein**: elke cel toont zijn plaats, 1, 2, 3 enzovoort, onder de cellen van het basisveld in dezelfde rij of kolom. Rang 1 is het kleinste getal, of het grootste.
- **% van bovenliggend rijtotaal** en **% van bovenliggend kolomtotaal**: elke cel toont welk deel van zijn bovenliggende item hij is. Het bovenliggende item van een item is het item één niveau hoger, zoals het jaar dat een maand bevat. Een item zonder bovenliggend item wordt getoond als een deel van het eindtotaal.

**Getalnotatie** neemt een notatiecode, zoals `0,00`, `#.##0` of `0,0%`. Laat het leeg om de notatie van de cellen te behouden. Een waarde die als aandeel wordt getoond, krijgt `0,00%`, tenzij u een notatie kiest. De cellen van het rapport nemen de notatie meteen over. **Ongedaan maken** neemt die terug, samen met de getallen.

## Veldinstellingen

Selecteer een veld in het vak **Filters**, **Kolommen** of **Rijen** en kies **Veldinstellingen** op het tabblad **Draaitabel** (of dubbelklik erop).

- **Aangepaste naam** wijzigt de naam die het rapport voor het veld toont.
- **Subtotalen**: **Automatisch** toont een totaal voor elke groep van het veld, **Geen** toont er geen.
- **Itemlabels weergeven in**: compacte, overzichts- of tabelvorm, zoals bij Rapportindeling.
- **Een lege regel invoegen na elk item** zet een lege regel na elke groep.
- **Itemlabels herhalen** toont de naam van een buitenste item op elke regel van zijn groep (overzichts- en tabelvorm).
- **Sorteren**: houd de volgorde van de items aan (handmatig), of sorteer A tot Z of Z tot A op de labels. **Kleinste tot grootste op een waarde** en **Grootste tot kleinste op een waarde** sorteren de items op de getallen in een waardeveld. Het rapport behoudt de sortering wanneer de gegevens veranderen.
- **Filter** laat items weg op hun labels (begint met, eindigt op, bevat, is gelijk aan) of op een waarde (groter dan, kleiner dan, tussen, enzovoort), of houdt alleen de bovenste of onderste paar items over op basis van een waarde. Het filter wordt berekend wanneer u op OK kiest. Het verbergt de items die het weglaat; de vinkjes hieronder laten zien welke dat zijn, en u kunt een item weer zichtbaar maken door het aan te vinken.
- **Deze items weergeven** is een lijst van de items van het veld met een vinkje bij elk. Haal een vinkje weg om het item te verbergen; de totalen laten het dan weg.

## Datums en getallen groeperen

Selecteer een veld met datums of getallen in **Rijen** of **Kolommen** en kies **Veld groeperen** op het tabblad **Draaitabel**. Groepen worden gemaakt op basis van de gegevens, dus de kolom moet alleen getallen of alleen datums bevatten, zonder tekst en zonder lege cellen.

- **Datums**: vink aan waarop u wilt groeperen: **Seconden**, **Minuten**, **Uren**, **Dagen**, **Maanden**, **Kwartalen** of **Jaren**. Het fijnste onderdeel dat u aanvinkt, blijft op het veld staan. Voor elk grover onderdeel voegt JeffCrunch een veld toe, genoemd naar dat onderdeel (bijvoorbeeld **Jaren**), en zet het vóór het datumveld op dezelfde plaats. **Beginnen bij** en **Eindigen bij** zijn de eerste en laatste datum; laat ze staan om de vroegste en laatste datum uit de gegevens te gebruiken. Datums vóór het begin of na het einde gaan in twee extra groepen, die beginnen met `<` en `>`.
- **Getallen**: **Beginnen bij**, **Eindigen bij** en **Met stappen van** maken groepen zoals 1-10, 11-20, enzovoort.

**Groep opheffen** verwijdert de groepen en de velden die daarvoor zijn toegevoegd. Vernieuwen maakt de groepen opnieuw op basis van de nieuwe gegevens. Wanneer twee draaitabellen zijn gemaakt van dezelfde gegevens, kunnen er geen groepen worden gemaakt, omdat een groep een deel is van de gegevens die ze delen.

## Berekende velden

Een berekend veld is een veld dat u maakt met een formule. Het gebruikt andere velden van de lijst. Een bonus van een tiende van het bedrag is bijvoorbeeld `=Bedrag*0,1`.

Kies **Berekend veld** op het tabblad **Draaitabel**. Typ een naam en een formule. Schrijf de naam van een veld in de formule, of dubbelklik erop in de lijst **Velden** om het erin te zetten. Zet een naam met spaties tussen enkele aanhalingstekens, zoals `='Prijs per stuk'*Aantal`. U kunt getallen gebruiken, `+ - * / ^ %`, vergelijkingen en enkele functies zoals `ALS`, `AFRONDEN`, `SOM`, `MIN`, `MAX`, `GEMIDDELDE` en `ABS`.

Kies **Toevoegen**. Het nieuwe veld wordt in het vak **Waarden** gezet. Het verschijnt ook in de veldenlijst, waar u het net als elk ander veld kunt aan- of uitvinken. Het kan niet in de rijen, kolommen of filters komen.

Een berekend veld wordt in elke cel van het rapport berekend. De naam van een veld staat voor het totaal van dat veld in de cel, dus `=Bedrag*Bedrag` kwadrateert het totaal van de cel. Het kwadrateert niet elke rij en telt die dan op. Een eindtotaal gebruikt de totalen van de hele lijst.

**Lijstformules** (naast **Berekend veld**) maakt een nieuw blad dat elk berekend veld en zijn formule noemt, en elk berekend item met zijn formule, zijn veld en zijn berekeningsvolgorde. **Ongedaan maken** verwijdert de cellen, en nog een **Ongedaan maken** verwijdert het blad.

Om een veld te wijzigen, kiest u de naam ervan in het vak **Naam**. De formule wordt getoond. Wijzig hem en kies **Wijzigen**. **Verwijderen** haalt het veld en zijn waarde weg. Elk is één stap van **Ongedaan maken**. Een berekend veld wordt met het bestand opgeslagen en blijft behouden wanneer het rapport wordt vernieuwd. Twee draaitabellen die van dezelfde gegevens zijn gemaakt, kunnen er geen hebben, omdat een berekend veld een deel is van de gegevens die ze delen.

## Berekende items

Een berekend item is een item dat u maakt van andere items van hetzelfde veld. Het veld Regio heeft bijvoorbeeld de items Oost en West. Een nieuw item met de naam Beide kan `=Oost+West` zijn.

Klik op een cel in de draaitabel en kies **Berekend item** op het tabblad **Draaitabel**. Kies het **Veld**. Dat moet in de rijen of de kolommen staan. Typ een **Naam** en een **Formule**. Schrijf de naam van een item in de formule, of dubbelklik erop in de lijst **Items** om het erin te zetten. Zet een naam met spaties tussen enkele aanhalingstekens, zoals `='Groot Oost'+West`. U kunt getallen gebruiken, `+ - * / ^ %`, en haakjes.

Het nieuwe item krijgt een regel in het rapport. In elke kolom toont het de formule, berekend uit de regels van de items die erin worden genoemd. Het nieuwe item telt mee in de totalen. Een totaal van sommen, zoals een eindtotaal of een subtotaal, telt de regel van het nieuwe item op bij de regels van de andere items. Dus met Oost op 35, West op 14 en Beide (Oost plus West) op 49, is het eindtotaal 98. Als een item dat de formule noemt verborgen is, toont de cel **#VERW!**. Als de formule een item noemt dat er niet is, toont de cel **#NAAM?**.

Om een item te wijzigen, kiest u de naam ervan in het vak **Naam**. De formule wordt getoond. Wijzig hem en kies **Wijzigen**. **Verwijderen** haalt het item en zijn regel weg. Elk is één stap van **Ongedaan maken**. Een berekend item wordt met het bestand opgeslagen en blijft behouden wanneer het rapport wordt vernieuwd. Twee draaitabellen die van dezelfde gegevens zijn gemaakt, kunnen er geen hebben, omdat een berekend item een deel is van de gegevens die ze delen.

### Berekeningsvolgorde

Soms heeft één cel twee berekende items. Het ene staat in de rij en het andere in de kolom. De volgorde waarin ze worden berekend, kan het antwoord veranderen. Stel dat het rijitem `=Oost-West` is en het kolomitem `=Jan+1`. Berekend in de ene volgorde is de cel (Oost - West) + 1. In de andere volgorde is het (Oost + 1) - (West + 1), wat een ander getal is.

**Berekeningsvolgorde** op het tabblad **Draaitabel** toont de berekende items in de volgorde waarin ze worden berekend. Het item lager in de lijst wordt als laatste berekend. Kies een item en klik op **Omhoog verplaatsen** of **Omlaag verplaatsen**. De volgorde wordt met het bestand opgeslagen als de volgorde van de items, en andere programma's lezen die op dezelfde manier. **Lijstformules** toont de plaats van elk item erin.

## De rijen achter een waarde tonen

Dubbelklik op een waarde van een draaitabel, of kies **Details weergeven** op het tabblad **Draaitabel**. JeffCrunch maakt een nieuw blad, genaamd Detail 1, 2 enzovoort, met de rijen van de lijst die het getal vormen. De namen van de velden staan in de eerste rij. F2 bewerkt de cel nog steeds, als de cel kan worden bewerkt. **Ongedaan maken** verwijdert de rijen, en nog een **Ongedaan maken** verwijdert het blad.

## Uitvouwen en samenvouwen

Een veld waarvan de items andere items eronder hebben, kan de regels onder zijn items tonen of verbergen. **Hele veld uitvouwen** en **Hele veld samenvouwen** doen dat voor elk item van het veld dat u in het deelvenster selecteert.

## Opties voor draaitabel

**Opties** op het tabblad **Draaitabel** opent een vak met de keuzes van de tabel.

- **Naam** is de naam van de draaitabel. Geen andere draaitabel in de werkmap mag die naam hebben.
- **Voor foutwaarden tonen** en **Voor lege cellen tonen** zetten een eigen tekst in die cellen.
- **Cellen met labels samenvoegen en centreren**, **Kolombreedten aanpassen wanneer de tabel wordt bijgewerkt** en **Opmaak van cellen behouden wanneer de tabel wordt bijgewerkt** worden met de tabel opgeslagen.
- **Eindtotalen weergeven voor rijen** en **voor kolommen** zijn hetzelfde als de keuzes voor Eindtotalen.
- **De gegevens vernieuwen wanneer het bestand wordt geopend** leest de cellen elke keer opnieuw wanneer de werkmap wordt geopend. Het is één stap van Ongedaan maken, zoals elke vernieuwing.

## Stijl: koppen, banden en de galerie

De **Stijlopties** op het tabblad **Draaitabel** zetten de kopregel, de eerste kolom (rijkoppen) en de banden van rijen en kolommen aan of uit. **Stijlen** heeft een galerie met uitstralingen, en **Stijl wissen** haalt de uitstraling weg. Deze uitstralingen worden op dezelfde manier getekend als die van tabellen. **Lege rijen** en **Labels herhalen** stellen de lege regel en de herhaalde labels in voor elk veld van de rijen tegelijk.

## Ontwerp: subtotalen, eindtotalen en indeling

- **Subtotalen** toont of verbergt het totaal van elke groep, boven of onder de groep. Bij meer dan één veld in Rijen is het totaal van elk buitenste veld een subtotaal.
- **Eindtotalen** heeft vier keuzes: uit voor rijen en kolommen, aan voor beide, alleen aan voor rijen (een kolom met totalen rechts, één per rij), en alleen aan voor kolommen (een rij met totalen onderaan).
- **Rapportindeling** is de vorm van de labels. In **compacte** vorm delen alle velden van Rijen één kolom, en een nieuwe groep wordt iets naar rechts getoond. In **overzichtsvorm** heeft elk veld zijn eigen kolom, en heeft elke groep een eigen regel boven zijn items. In **tabelvorm** heeft elk veld zijn eigen kolom en staat de naam van de groep op de eerste regel, met het subtotaal onder de groep.

## Dezelfde lijst, een filter

Verplaats **Maand** van **Kolommen** naar **Filters**. Het rapport verliest zijn kolommen, en er verschijnt een regel erboven met **Maand** en **(Alle)**. De getallen zijn nu het totaal per regio over alle maanden.

## Draaigrafiek

Klik op een cel in een draaitabel en kies **Invoegen** en daarna **Draaigrafiek**. JeffCrunch maakt een kolomgrafiek van de waarden van de tabel. Het laat de eindtotalen weg. De grafiek is in het bestand gemarkeerd als de grafiek van de draaitabel. Hij leest de cellen van de tabel, dus de getallen veranderen wanneer u de tabel vernieuwt of de indeling ervan wijzigt. Als de tabel meer rijen of kolommen krijgt, maak de grafiek dan opnieuw, want de grafiek bewaart de cellen waaruit hij is gemaakt. Een draaigrafiek uit een bestand wordt getoond zoals hij is opgeslagen.

## Segmenteringen en tijdlijnen

Een segmentering is een reeks knoppen die een draaitabel filtert, en een tijdlijn is een schuifregelaar die hetzelfde voor datums doet.

Klik op een cel in een draaitabel en klik daarna op **Segmenteringen** op het tabblad Draaitabel. Het deelvenster Segmenteringen wordt geopend en toont de segmenteringen en tijdlijnen in de werkmap. Een segmentering heeft één knop voor elk item van zijn veld. De knoppen die blauw zijn, zijn de items die de tabel toont.

Klik op een knop om alleen dat item te tonen. Klik er nog eens op om alle items weer te tonen. Houd **Ctrl** ingedrukt en klik om een item toe te voegen aan de getoonde items, of om er een weg te halen. Elke klik is één stap van Ongedaan maken, en Ongedaan maken zet de tabel terug. Wanneer u opslaat, bewaart het bestand de keuze van de segmentering.

Een segmentering die bij het bestand hoort, wordt ook over de cellen getekend, op de plek die het bestand aangeeft. Ze toont haar titel en één knop voor elk item. De knoppen die blauw zijn, zijn de items die de tabel toont. Klik op een knop om alleen dat item te tonen, houd **Ctrl** ingedrukt en klik om een item toe te voegen of weg te halen, en klik op de trechter rechtsboven om weer alle items te tonen. Een klik is één stap van Ongedaan maken. Wanneer de tabel op een andere manier is gefilterd, of u klikt op Ongedaan maken, volgen de knoppen dat. Wanneer een segmentering te klein is om al haar knoppen te tonen, verschijnt er rechts een schuifbalk: draai het muiswiel boven de segmentering, klik boven of onder de schuifknop, of sleep de schuifknop om de rest te bereiken. Houd **Shift** ingedrukt en klik op een tweede knop om het hele bereik van items te kiezen, van de eerste knop die u hebt aangeklikt tot deze; houd **Shift** en **Ctrl** ingedrukt om het bereik toe te voegen aan de items die al gekozen zijn. Een afgedrukte segmentering kan niet scrollen, dus er worden alleen de knoppen afgedrukt die passen, en de laatste regel zegt hoeveel items er nog meer zijn. Een segmentering die een tabel filtert in plaats van een draaitabel, of waarvan de draaitabel niet in het bestand staat, wordt getekend met haar titel en een zin dat JeffCrunch haar nog niet kan gebruiken; ze wordt zoals ze was in het bestand bewaard. In een werkmap die alleen-lezen is geopend, en op een blad dat is beveiligd tegen wijzigen van draaitabellen, filtert een klik de tabel niet. Een segmentering wordt met het blad afgedrukt, tenzij het bestand aangeeft dat dit niet moet. Klikken op een knop van een segmentering filtert, en klikken op de titel of de rand ervan kiest de segmentering als object, zoals een afbeelding. Een gekozen segmentering heeft handvatten: sleep haar om haar te verplaatsen, sleep een handvat om het formaat te wijzigen, of druk op een pijltoets om haar te verplaatsen. Houd **Ctrl** of **Shift** ingedrukt en klik op de titel om haar samen met andere objecten te kiezen. Klik met de rechtermuisknop op een segmentering voor een menu met **Verwijderen** en het deelvenster **Segmenteringen**. Druk op **Delete** om een gekozen segmentering te verwijderen: het bestand heeft dan geen segmentering meer, en het filter dat ze op de draaitabel zette, blijft staan totdat u dat wijzigt. Verplaatsen, het formaat wijzigen en verwijderen zijn elk één stap van Ongedaan maken, en in een werkmap die alleen-lezen is geopend, of op een blad dat is beveiligd tegen wijzigen van objecten, is dat niet mogelijk.

Om een segmentering met het toetsenbord te bedienen, drukt u op **F6** om naar de eerste segmentering op het blad te gaan (**Shift+F6** gaat naar de laatste). Gebruik daarna de pijltoetsen, **Home**, **Eind**, **Page Up** en **Page Down** om tussen de knoppen te bewegen, **Spatie** of **Enter** om de knop te kiezen, **Ctrl+Spatie** om hem aan de gekozen items toe te voegen of weg te halen, **Shift+Spatie** om het bereik te kiezen vanaf de laatst gekozen knop, en **Ctrl+Alt+C** om weer alle items te tonen. Druk op **Esc** om de knoppen los te laten (de pijltoetsen verplaatsen dan de segmentering, en **Delete** verwijdert haar; terwijl u tussen de knoppen bent, doet **Delete** niets), en nog eens op **Esc** om terug te gaan naar de cellen. **F6** gaat naar de volgende segmentering, en na de laatste weer naar de cellen.

**Rapportverbindingen** zegt welke draaitabellen een segmentering filtert. Een tijdlijn toont de periode van datums die ze heeft gekozen. JeffCrunch tekent nog geen tijdlijn over de cellen en wijzigt er ook nog geen. Beide worden in het bestand bewaard zoals ze zijn opgeslagen.

## Grenzen

Een draaitabel kan maximaal 2.000 velden hebben, een lijst van maximaal vijf miljoen rijen, en een rapport van maximaal vier miljoen cellen. Een bestand dat hierboven uitkomt, wordt getoond zoals het is opgeslagen en kan niet worden gewijzigd. Het opnieuw inlezen van honderdduizend rijen met twintig kolommen en het berekenen van het rapport duurde ongeveer een halve seconde op de computer waarop dit is gemeten; een langzamere computer heeft er langer over.
