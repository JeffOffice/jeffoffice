# Gegevenshulpmiddelen

<!-- keywords: prognoseblad, prognose, toekomstige waarden, betrouwbaarheidsinterval, seizoensinvloed, trend, voortschrijdend gemiddelde, formulier, gegevensformulier, gegevens invoeren, record, records, nieuw record, volgende zoeken, vorige zoeken, criteria, scenariobeheer, scenario's, wat-als, wat als, scenariosamenvatting, gegevens, tabblad gegevens, tekst naar kolommen, splitsen, scheidingsteken, komma, tabulator, vaste breedte, dubbele waarden verwijderen, doelzoeken, subtotaal, totalen, geavanceerd filter, voorwaarden, gegevensvalidatie, ongeldige gegevens markeren, rode ovaal, validatiemarkeringen wissen, consolideren, bereiken combineren, toestaan, lijst, keuzelijst, invoerbericht, foutmelding, herhaalde rijen, uniek, tekstbestand, csv, uit tekst, kolommen, scheidingsteken, aanhalingstekens, koppelingen bewerken, waarden bijwerken, bron wijzigen, koppelingen, extern, bron, koppeling verbreken, status controleren, bron openen -->

Op het tabblad **Gegevens** staan de hulpmiddelen die werken op een lijst met waarden: tekst uit een bestand halen, een lijst sorteren, tekst in kolommen splitsen en herhaalde rijen verwijderen.

## Uit Tekst/CSV

**Uit Tekst/CSV** opent een tekstbestand (.csv, .tsv of .txt). Het is hetzelfde als **Tekstbestand openen** op het tabblad Bestand. JeffCrunch vraagt hoe het bestand in kolommen is verdeeld en wat elke kolom bevat, en toont het daarna als nieuwe werkmap. Hetzelfde venster verschijnt wanneer u een tekstbestand opent of **Tekstimport plakken** gebruikt.

Het venster raadt wat elke kolom bevat op basis van de eerste 200 rijen van het bestand, en toont de raadjes in het vak boven de kolom. Wijzig elke kolom die niet klopt voordat u het bestand opent. Een soort die u zelf wijzigt, wordt niet vervangen door een latere raadpoging, ook niet als u daarna het scheidingsteken wijzigt. Een raadpoging doet bij een kolom maar drie dingen: ze laat de kolom **Zoals getypt**, wat betekent dat het bestand wordt gelezen zonder iets te raden; ze maakt de kolom **Tekst** om haar te beschermen; of ze maakt de kolom datums in één volgorde die de waarden bewijzen. Dit zijn de regels:

- Een kolom blijft **Zoals getypt** wanneer Zoals getypt de waarden goed leest: getallen, waar en onwaar, tijden, datums met maandnamen, getallen met teken zoals -5 en +3, woorden en versienummers zoals 1.13.2. Wijzigen zou het alleen erger maken.
- Een kolom is een **datum** alleen wanneer elke waarde een jaartal met vier cijfers heeft (of een volledige datum is, zoals 2024-05-13) en in één volgorde en geen andere als datum leest (maand, dag, jaar; dag, maand, jaar; of jaar, maand, dag). De datums worden getoond zoals u datums typt. Wanneer meer dan één volgorde op alle waarden past, zoals 05/06/2024, blijft de kolom **Tekst**, het venster noemt de kolom, en u kiest de volgorde in het vak.
- Waarden met drie getallen en geen jaartal met vier cijfers, zoals 1.13.2 of 13.05.24, worden door de raadpoging nooit tot datums gemaakt. Als Zoals getypt ze als tekst zou houden, blijft de kolom Zoals getypt; als Zoals getypt er datums van zou maken, is de kolom **Tekst**. In beide gevallen toont het venster een kolom die datums met tweecijferige jaartallen kan zijn, zodat u een volgorde kunt kiezen.
- Een kolom is **Tekst** wanneer een waarde een nul vooraan heeft voordat er meer cijfers volgen, of meer dan 15 cijfers heeft, wanneer een pluteken voor zeven of meer cijfers staat (een telefoonnummer), of wanneer een exponent zoals 1E5 naast andere waarden staat.
- Een waarde die met een gelijkteken begint, wordt overgelaten aan het vak **Formules lezen**. Wanneer het vak is aangevinkt, blijft de kolom Zoals getypt zodat de waarde als formule wordt gelezen. Wanneer het niet is aangevinkt, is de kolom **Tekst**.
- Vink **De eerste rij bevat kolomnamen** aan. De eerste rij wordt dan niet voor de raadpoging gebruikt. Het venster vinkt dit aan wanneer de eerste rij tekst boven getallen of datums is.
- De kolommen na de eerste 100 worden als tekst ingelezen.

Alleen de eerste 200 rijen worden bekeken, dus een waarde verderop kan verrassen. In een datumkolom wordt een waarde verderop die geen datum is in de gekozen volgorde als tekst ingelezen, nooit als verkeerde datum. In een kolom Tekst wordt elke waarde ingelezen zoals ze is geschreven. In een kolom Zoals getypt wordt een waarde verderop gelezen zoals Zoals getypt die overal anders leest.

**Tekstimport plakken** voegt de tekst in alsof u die had getypt, met uw eigen decimaal- en duizendtalteken. Daarom heeft het venster geen vakken voor die tekens, en leest de raadpoging de tekst op dezelfde manier als het plakken. Het venster voor een bestand heeft die vakken wel.

## Uit bestand

**Uit bestand** in de groep **Gegevens ophalen** laadt de rijen van een JSON-bestand, een XML-bestand of een andere werkmap als tabel. Alleen een bestand op deze computer kan worden geladen. Een webadres of een bestand op een andere computer wordt geweigerd.

1. Klik op **Uit bestand**, dan op **Bladeren** en kies het bestand. De eerste rijen worden meteen getoond, met per kolom het soort dat JeffCrunch uit die eerste rijen herkent: getal, datum, waar of onwaar, of tekst. Het hele bestand wordt bij het laden gecontroleerd, dus een kolom kan alsnog tekst worden. Er verandert niets op het blad totdat u op **Laden** klikt.
2. Wanneer het bestand meer dan één lijst bevat, kies dan de lijst die u wilt laden. In een JSON-bestand is dat een lijst met items met benoemde waarden, zoals `$.items`. In een XML-bestand is dat een item dat zich herhaalt, zoals `/feed/entry`. In een werkmap is dat een blad, een tabel of een benoemd bereik.
3. Een JSON-item binnen een item wordt een kolom met de naam `buiten.binnen`, tot vier niveaus diep. Een lijst met losse waarden wordt, naar keuze, samengevoegd in één cel (de eerste 10.000 waarden) of verdeeld over kolommen (de eerste 16). In XML worden de kenmerken en de onderliggende items kolommen. Twee verschillende waarden delen nooit een kolom: wanneer twee dezelfde naam zouden krijgen, krijgt de tweede een getal erachter of, in XML, zijn voorvoegsel, en een opmerking zegt dat. Een naam die binnen één JSON-item herhaald wordt, behoudt de laatste waarde, en een opmerking zegt dat. Een getal dat te groot of te klein is voor een cel, wordt als tekst behouden zoals het is geschreven, en een teken dat niet kan worden gelezen, wordt getoond als vervangingsteken; beide worden genoteerd.
4. Vink **Alle kolommen als tekst laden** aan om elke waarde te behouden zoals ze is geschreven. Een kolom met getallen met een nul vooraan, zoals 007, blijft altijd tekst.
5. Typ de cel waar de tabel moet komen en klik op **Laden**. Als de tabel cellen zou overlappen die iets bevatten, vraagt JeffCrunch voordat die worden vervangen. Als er geen ruimte is, of het blad is beveiligd, krijgt u een melding en verandert er niets.

De tabel is één stap van **Ongedaan maken**. Ze onthoudt het bestand en uw keuzes. Om het bestand opnieuw in te lezen, klikt u in de tabel en klikt u op **Vernieuwen** op het tabblad Gegevens. **Alles vernieuwen** is de grote knop ernaast: die leest elke tabel die met Gegevens ophalen is gemaakt en vernieuwt daarna elke draaitabel, alles als één stap van Ongedaan maken. De tabel groeit of krimpt mee met de rijen van het bestand. Kolommen die u naast de tabel hebt toegevoegd, blijven staan: een formule die u omlaag hebt doorgevoerd, wordt in nieuwe rijen ingevuld, en de rijen die uit het bestand zijn verdwenen, verdwijnen ook uit de tabel. Als het bestand weg is of niet kan worden gelezen, krijgt u een melding en verandert er niets. Als de kolommen van het bestand zelf zijn veranderd, krijgt u te horen welke ontbreken of nieuw zijn, en verandert er niets. Maak de tabel opnieuw met Gegevens ophalen, of zet de kolommen terug in het bestand.

De koppeling naar het bestand wordt in de tabel bewaard, in een opgeslagen `.xlsx`-werkmap, in een onderdeel dat andere programma's negeren. De koppeling bevat het volledige pad van het bestand op deze computer, dus iedereen die de werkmap krijgt, kan dat pad zien. Om het weg te halen voordat u de werkmap deelt, gebruikt u **Controleren**, dan **Koppelingen naar gegevensbestanden**, en dan **Verwijderen**. Een kopie die als ander bestandstype is opgeslagen, bewaart de koppeling niet, en **Compatibiliteit controleren** meldt dat. **Controleren** toont de koppelingen onder **Koppelingen naar gegevensbestanden** en kan ze verwijderen. De tabellen en hun cellen blijven staan.

Bestanden worden met grenzen ingelezen: een bestand tot 64 MB, 200.000 rijen, 256 kolommen en 32.767 tekens in een cel. XML met een documenttype of entiteiten wordt geweigerd. Alles wat door een grens wordt afgekapt, wordt gemeld.

## Query's en verbindingen

**Query's en verbindingen** in de groep **Gegevens ophalen** toont elke tabel die met Gegevens ophalen is gemaakt. Elke rij toont de naam van de query, het bestand dat erin wordt gelezen, het moment waarop die voor het laatst is uitgevoerd, het aantal rijen dat die gaf, en of die kan worden uitgevoerd. Kies een rij en klik op **Vernieuwen** om het bestand opnieuw te lezen, of klik op **Alles vernieuwen** voor elke query die kan worden uitgevoerd. Een query kan stappen bevatten, zoals kolommen kiezen, rijen filteren, sorteren, of een kolom omzetten naar een getal of een datum. Vernieuwen voert ze opnieuw uit op het bestand zoals het nu is. Als een stap niet kan worden uitgevoerd, krijgt u te horen welke stap het is en waarom, en de tabel behoudt zijn oude gegevens. Een query die door een nieuwere versie van het programma is opgeslagen, wordt getoond, kan niet worden uitgevoerd en wordt precies zo bewaard als ze was. Een query die niet kan worden gelezen, wordt ook getoond, met een melding daarover.

Kies een rij en klik op **Bewerken** (of klik op een cel in de tabel en gebruik **Query bewerken** onder **Tabelhulpmiddelen**) om de stappen te bekijken en te wijzigen. Het venster toont de stappen in volgorde en de eerste 1.000 rijen van het bestand na de stap die u kiest. Klik op de kop van een kolom, of druk op de toets Menu in een cel, om een stap voor die kolom toe te voegen: verwijderen, kolommen kiezen, een andere naam geven, rijen filteren, sorteren of het type wijzigen. **Stap hernoemen**, **Stapinstellingen bewerken**, **Stap verwijderen**, **Omhoog verplaatsen** en **Omlaag verplaatsen** wijzigen de lijst. Een stap die niet kan worden uitgevoerd, zegt dat eronder, en de stappen erna worden grijs weergegeven. De getoonde rijen zijn die na de laatste stap die is uitgevoerd. **Sluiten en laden** leest het bestand opnieuw door de stappen en zet de rijen in de tabel, als één stap van **Ongedaan maken**. **Annuleren** wijzigt niets. Het venster vraagt om bevestiging voordat het een bestand leest vanuit een geopende werkmap, zoals **Vernieuwen** dat ook doet.

Een formule, grafiek of ander bereik naast of onder de tabel van een query leest de cellen waar ze staan, niet de rijen die het eerst waren. Als een stap of **Vernieuwen** het aantal rijen of welke rijen het zijn verandert, leest het dus wat er dan in die cellen staat.

Wanneer u een werkmap opent die iemand anders heeft gemaakt, worden de query's ervan pas gelezen als u dat aangeeft. De eerste keer dat u op **Vernieuwen** of **Alles vernieuwen** klikt voor een query uit een geopende werkmap, toont een vak het volledige pad van het bestand dat de werkmap wil lezen. Klik alleen op **Bestand lezen** als u de herkomst van de werkmap vertrouwt. **Niet lezen** laat alles zoals het was. Nadat u op **Bestand lezen** hebt geklikt, vraagt dat venster niet opnieuw naar hetzelfde bestand totdat u het sluit. Het antwoord wordt nooit in de werkmap opgeslagen. Als u in **Opties > Beveiliging** **Bijwerken** hebt gekozen, onthoudt JeffCrunch ook het paar (deze werkmap en dat bestand) in uw eigen instellingen, en **Alles vergeten** daar wist dat. Een query die u zelf met **Uit bestand** hebt gemaakt, wordt zonder vraag gelezen.

**Type wijzigen** zet een kolom om in tekst, een getal of een datum. Een getal kan een decimaalteken en een duizendtalteken hebben, zoals 1.234,5 of 1,234.5. Een duizendtalteken telt alleen tussen groepen van drie cijfers, dus 12,34 wordt niet als 1234 gelezen. Een datum wordt gelezen in de volgorde die u kiest, met vier cijfers voor het jaar. Jaartallen met twee cijfers, een negatief getal tussen haakjes zoals (5), en een percentage zoals 5% worden niet gelezen. De stap stopt, noemt de waarde en de rij, en de tabel behoudt zijn oude gegevens. Filters en sorteringen zetten getallen eerst, daarna datums in de vorm jaar-maand-dag, daarna tekst, en lege cellen als laatste. Een filter dat een getal met tekst of een datum vergelijkt, behoudt niets.

## Koppelingen bewerken

Als een werkmap formules heeft die naar een andere werkmap verwijzen (zoals ='[Prijzen.xlsx]Blad1'!A1), toont **Koppelingen bewerken** in de groep **Gegevens ophalen** die andere werkmappen, die bronnen worden genoemd. Elke rij toont waar de bron staat, en haar status. Totdat de werkmap opnieuw met zijn bronnen wordt geopend, toont die de getallen die zijn bestand ervan heeft opgeslagen.

- **Status controleren** zoekt voor elke bron op deze computer en meldt **Gevonden**, of meldt dat hij niet is gevonden. Een bron op het web wordt niet opgehaald, dus de status zegt dat hij niet is gecontroleerd.
- **Waarden bijwerken** leest de gekozen bron van deze computer en geeft elke cel die alleen een verwijzing is naar een van zijn cellen de waarde die die cel nu heeft. Een cel die meer met de waarde doet, zoals `=[1]Prijzen!A1*2`, behoudt het getal dat zijn bestand heeft opgeslagen, en het bericht onder de lijst zegt hoeveel cellen zijn bijgewerkt en hoeveel niet. Waarden bijwerken is één stap, dus **Ongedaan maken** zet de oude waarden terug. De nieuwe waarden worden ook in het eigen onderdeel van de koppeling in het bestand geschreven wanneer u opslaat, zodat de werkmap ze de volgende keer dat hij wordt geopend toont, ook als de bron er niet is.
- **Bron wijzigen** laat u een ander bestand kiezen voor de gekozen koppeling, bijvoorbeeld wanneer de werkmap is verplaatst. De formules blijven zoals ze zijn. De nieuwe plaats wordt bij het opslaan in het bestand geschreven, en **Ongedaan maken** neemt de wijziging terug.
- **Bron openen** opent de gekozen bron in een nieuw venster, wanneer die kan worden gevonden.
- **Koppeling verbreken** zet elke cel die naar de gekozen bron verwijst om in de waarde die die nu toont, en een naam die in de koppeling voor een plek stond, in **#VERW!**. JeffCrunch vraagt eerst om bevestiging. Koppeling verbreken is één stap, dus **Ongedaan maken** brengt de formules, de namen en de koppelingen terug, totdat u de werkmap opslaat. Wanneer geen koppeling meer over is, wordt het bestand opgeslagen zonder de onderdelen die ze bevatten.

## Formulier

**Formulier** (in de groep **Gegevenshulpmiddelen** en in het zoekvak) toont één rij van een lijst tegelijk, als klein formulier. Een lijst is een tabel, of een celbereik met een rij namen bovenaan en onder elke naam een rij gegevens. Klik eerst op een cel van de lijst.

- Elk vak is een kolom, met als label de naam uit de bovenste rij. Typ in een vak om de waarde te wijzigen. Een vak dat grijs is, bevat een formule: het formulier toont wat die oplevert, en u wijzigt de formule in het blad.
- **Volgende zoeken** en **Vorige zoeken** gaan naar de volgende en de vorige rij. Naar een andere rij gaan, of op **Enter** drukken, schrijft wat u in deze rij hebt getypt.
- **Nieuw** toont een leeg formulier. Vul het in en druk daarna opnieuw op **Nieuw**, op **Volgende zoeken** of op **Sluiten**. De rij wordt toegevoegd onder de laatste rij van de lijst. Een tabel groeit met één rij. Als een cel onder de lijst niet leeg is, zegt het formulier dat en voegt het niets toe.
- **Verwijderen** haalt de rij weg die u bekijkt, nadat het daarom vraagt. De rijen eronder schuiven omhoog. Een tabel houdt altijd minstens één rij gegevens. Een rij die verborgen is, of die door een filter wordt verborgen, wordt niet in het formulier getoond, niet geteld en nooit door het formulier verwijderd. Als de lijst te lang is om in zijn geheel te worden gevonden, zegt het formulier dat het alleen de eerste rijen toont.
- **Herstellen** neemt terug wat u in deze rij hebt getypt, voordat u er weggaat.
- **Criteria** laat u naar rijen zoeken. Typ een voorwaarde in een of meer vakken en druk daarna op **Volgende zoeken** of **Vorige zoeken**. Een voorwaarde is een waarde, zoals **Ann** (tekst die begint met het woord; **?** en ***** staan voor letters), of een waarde na een teken: **>100**, **<=5**, **<>0**, **=Oslo**. Een rij moet aan elke voorwaarde voldoen die u typt. Druk op **Formulier** om terug te gaan, of op **Wissen** om opnieuw te beginnen. Terwijl criteria zijn ingesteld, slaan **Volgende zoeken** en **Vorige zoeken** de rijen over die er niet aan voldoen.
- **Sluiten** schrijft de rij weg en sluit het formulier.

Elke rij die u wijzigt, toevoegt of verwijdert, is één stap, dus **Ongedaan maken** in het blad neemt die in één keer terug.

## Sorteren en filteren

De groep **Sorteren en filteren** heeft dezelfde opdrachten als het menu **Sorteren en rijen selecteren** op het tabblad Start. Zie [Sorteren en filteren](sort-filter).

## Tekst naar kolommen

Gebruik dit wanneer één kolom meerdere stukken tekst bevat die u in aparte kolommen wilt, zoals "Smith, Ann, 31".

1. Selecteer de cellen van **één** kolom.
2. Kies **Tekst naar kolommen** op het tabblad **Gegevens**.
3. Kies hoe de tekst wordt gesplitst:
   - **Splitsen bij een scheidingsteken**: vink de tekens aan die tussen de stukken staan: **Tab**, **Puntkomma**, **Komma**, **Spatie** of **Andere**, waar u zelf een teken typt. **Scheidingstekens achter elkaar als één behandelen** voorkomt dat twee komma's achter elkaar een leeg stuk maken. **Tekst tussen aanhalingstekens** noemt het teken dat een stuk omsluit dat niet mag worden gesplitst, zoals "Lee, Bo". Binnen de aanhalingstekens staan twee tekens achter elkaar voor één teken.
   - **Splitsen op vaste posities**: typ de posities waar een nieuwe kolom begint, waarbij tekens vanaf 1 worden geteld. Bijvoorbeeld 5, 12 begint een nieuwe kolom bij het vijfde en bij het twaalfde teken.
4. Kies wat elk stuk is: **Algemeen** leest getallen en datums zoals u ze typt, en **Tekst** behoudt elk stuk zoals het is, zodat "007" "007" blijft.
   Om één stuk anders te behandelen, typt u het nummer ervan bij **Stuk** en kiest u hoe het wordt gelezen: **Zoals hierboven**, **Zoals getypt**, **Tekst**, een datum geschreven als **maand, dag, jaar**, **dag, maand, jaar** of **jaar, maand, dag**, of **Overslaan**, wat dat stuk nergens neerzet. Het eerste stuk is 1. Een datumstuk mag de maand als naam hebben (**5 mrt 2024**, **5 maart 2024**) in het Engels of in uw eigen taal, mag gescheiden zijn door /, -, een punt, een komma of spaties, en mag worden gevolgd door een tijd (**10:30**, **10:30:45** of **10:30 PM**). Een stuk dat in de volgorde die u koos geen datum is (een maand 13, een dag die niet bestaat, een jaar dat geen twee of vier cijfers is, of een tijd die niet klopt), blijft als tekst staan, precies zoals het is getypt; het wordt nooit in een andere volgorde gelezen.
5. Typ bij **Stukken zetten vanaf** de eerste cel voor de stukken. Die begint als de eerste cel die u hebt geselecteerd.
6. Het vak onder de keuzes toont de eerste rijen gesplitst zoals u hebt gekozen. Klik op **OK**.

De stukken komen in de cellen rechts van de eerste cel, en vervangen wat erin stond. Tekst naar kolommen is één stap die u ongedaan kunt maken.

## Dubbele waarden verwijderen

Gebruik dit om van elke groep herhaalde rijen alleen de eerste te bewaren.

1. Selecteer de cellen van de lijst, of één cel erin. JeffCrunch neemt het hele blok gegevens rond een enkele cel.
2. Kies **Dubbele waarden verwijderen**.
3. Vink **Mijn gegevens hebben een kopregel** aan als de eerste rij namen bevat. Die rij blijft staan en wordt niet vergeleken.
4. Vink de kolommen aan die moeten overeenkomen, wil twee rijen als herhaling gelden. Twee rijen zijn alleen herhalingen wanneer elke aangevinkte kolom gelijk is. Hoofdletters en kleine letters tellen als gelijk, en een formule telt als de waarde die die oplevert.
5. Klik op **OK**. Het dialoogvenster meldt hoeveel rijen zijn verwijderd en hoeveel er over zijn.

De rijen onder een verwijderde rij schuiven omhoog binnen de geselecteerde cellen, met hun opmaak en formules. De cellen onder de selectie verschuiven niet. De lege rijen die onderaan de selectie overblijven, worden gewist. Dubbele waarden verwijderen is één stap die u ongedaan kunt maken.

## Doelzoeken

Gebruik dit wanneer u het antwoord kent dat u wilt, maar niet het getal dat het oplevert. Een betalingscel bevat bijvoorbeeld een formule met een rentepercentage, en u wilt dat de betaling 500 is. Doelzoeken probeert getallen in de rentecel tot de betaling 500 is.

1. Kies **Doelzoeken** op het tabblad **Gegevens**.
2. Typ bij **Cel met de formule** de cel met de formule, zoals B3. Die begint als de cel die u hebt geselecteerd.
3. Typ bij **Gewenste waarde** het antwoord dat de formule moet geven.
4. Typ bij **Cel om te wijzigen** de cel die Doelzoeken mag wijzigen, zoals B1. Die moet een getal bevatten, geen formule.
5. Klik op **OK**.

Als Doelzoeken een getal vindt, blijft dat in de cel om te wijzigen staan, en de statusbalk zegt wat het is. Als het niets vindt, verandert er niets en krijgt u een melding. Probeer een ander startgetal in de cel om te wijzigen, en controleer of de formule echt die cel gebruikt. Doelzoeken is één stap die u ongedaan kunt maken.

## Scenariobeheer

Een scenario is een benoemde set waarden voor een aantal cellen. Gebruik scenario's om "wat als" op één blad te proberen. Bewaar bijvoorbeeld een scenario "Lage verkoop" en een scenario "Hoge verkoop" voor dezelfde invoercellen, en toon het scenario dat u wilt bekijken.

1. Kies **Scenariobeheer** op het tabblad **Gegevens**.
2. Klik op **Toevoegen**. Typ een naam, zoals Hoge verkoop. Typ bij **Te wijzigen cellen** de cellen die het scenario instelt, zoals B1:B3 of D5. Een scenario kan maximaal 32 cellen wijzigen. De cellen die u hebt geselecteerd, worden alvast ingevuld voor u. Elke cel begint met de waarde die hij nu heeft. Typ in de tabel de waarde die dit scenario moet gebruiken, en klik op **OK**.
3. Kies een scenario in de lijst en klik op **Tonen** om de waarden ervan in de cellen te zetten. Dubbelklikken op een naam doet hetzelfde. Klik op **Bewerken** om de naam, de opmerking of de waarden te wijzigen. Klik op **Verwijderen** om het weg te halen.

Tonen, Toevoegen, Bewerken en Verwijderen zijn elk één stap die u ongedaan kunt maken.

**Samenvatting** zet alle scenario's naast elkaar op een nieuw blad met de naam Scenariosamenvatting. Het vraagt om de resultaatcellen, dat zijn de cellen die u wilt vergelijken, zoals het totaal in B10. Voor elk scenario toont de samenvatting de waarden van de wijzigende cellen en wat de resultaatcellen opleveren, berekend met de waarden van dat scenario. Een kolom met de naam Huidige waarden toont hoe de cellen waren toen u de samenvatting maakte. Uw eigen cellen blijven zoals ze waren.

De scenario's worden in de werkmap opgeslagen. Een werkmap die door een ander programma is gemaakt, behoudt zijn scenario's, en u ziet ze hier. Een kopie die als oudere .xls-bestand of als .ods is opgeslagen, bevat ze niet, en het opslaan meldt dat.

## Subtotaal

Gebruik dit om onder elke groep rijen die dezelfde waarde in één kolom hebben een rij met totalen te zetten, en onderaan een eindtotaal. De lijst heeft een kopregel nodig, en moet gesorteerd zijn op de kolom waarop u groepeert, zodat gelijke waarden naast elkaar staan.

1. Selecteer een cel in de lijst.
2. Kies **Subtotaal** in de groep **Overzicht** op het tabblad **Gegevens**.
3. Kies bij **Bij elke wijziging in** de kolom die de rijen groepeert, zoals Regio.
4. Kies bij **Gebruik functie** wat moet worden berekend: **Som**, **Aantal**, **Gemiddelde**, **Max**, **Min**, en andere.
5. Vink bij **Subtotaal toevoegen aan** elke kolom aan die moet worden opgeteld.
6. Laat **Huidige subtotalen vervangen** aangevinkt om subtotalen die er al zijn te vervangen.
7. **Samenvatting onder gegevens** begint zoals het overzicht van het blad die heeft. Laat het aangevinkt om elke totaalrij onder zijn groep te zetten, of vink het uit om elke totaalrij boven zijn groep te zetten, met het eindtotaal bovenaan. Klik op **OK**.

Elke totaalrij zegt "Oost totaal" (of de waarde waarvoor hij is) en bevat een SUBTOTAAL-formule, zodat hij de andere totaalrijen overslaat. De rijen van elke groep worden gegroepeerd, zodat u met de knoppen 1, 2 en 3 naast de rijen alleen de totalen kunt tonen. Om de totalen weg te halen, opent u **Subtotaal** opnieuw en klikt u op **Alles verwijderen**. Als de totalen naar de andere kant van een blad zijn gegaan dat al eigen groepen had, meldt de statusbalk dat die groepen nu hun samenvattingsrijen aan die kant hebben, en zet Alles verwijderen de kant terug zoals die was voor het eerste subtotaal, tenzij u die sindsdien zelf hebt gewijzigd. Wanneer de totalen boven staan, zitten de overzichtsknoppen bij de totaalrijen, zodat een plus- of minknop naast "Oost totaal" de Oost-rijen eronder toont of verbergt. Als u **Huidige subtotalen vervangen** uitzet, moeten de nieuwe totalen aan dezelfde kant komen als de bestaande. Anders verandert er niets en meldt een bericht dat. Subtotalen toevoegen of verwijderen is één stap die u ongedaan kunt maken.

## Geavanceerd filter

De filterknoppen kiezen rijen per keer op één kolom. **Geavanceerd** (in de groep **Sorteren en filteren**) laat u de voorwaarden op het blad schrijven, zodat ze zo lang kunnen zijn als nodig.

1. Kopieer naast de lijst de koppen van de kolommen die u wilt testen naar een rij lege cellen.
2. Schrijf onder elke kop een voorwaarde. Voorwaarden in **dezelfde rij** moeten allemaal waar zijn (dit is "en"). Voorwaarden in **verschillende rijen** zijn alternatieven: een rij van de lijst hoeft aan maar één van die rijen te voldoen (dit is "of").
3. Kies **Geavanceerd**. Controleer dat **Lijstbereik** de lijst met de kopregel is, en typ de cellen van uw koppen en voorwaarden bij **Voorwaardenbereik**.
4. Kies **De overige rijen verbergen, in de lijst**, of **De rijen naar een andere plaats kopiëren** en typ de eerste cel van de plaats, zoals H1. Vink **Rijen overslaan die een eerdere rij herhalen** aan om er maar één van elk te kopiëren.
5. Klik op **OK**.

Zo schrijft u een voorwaarde:

- Een woord, zoals **An**, selecteert tekst die ermee begint. Hoofdletters en kleine letters tellen als gelijk. **?** staat voor elk teken en ***** voor elke reeks tekens.
- Een getal selecteert cellen die er gelijk aan zijn.
- **=Ann** selecteert tekst die precies Ann is. **=** alleen selecteert lege cellen.
- **>**, **>=**, **<**, **<=** en **<>** (niet gelijk) voor een getal of woord vergelijken ermee, zoals **>25**. **<>** alleen selecteert cellen die niet leeg zijn.

Een rij voorwaarden zonder inhoud selecteert elke rij. Om de verborgen rijen weer te tonen, kiest u **Wissen**. Een kopie wordt meteen gemaakt en verandert niet wanneer de lijst verandert. Geavanceerd filter is één stap die u ongedaan kunt maken.

## Gegevensvalidatie

Gebruik dit om vast te leggen wat in sommige cellen mag worden getypt, zodat een verkeerde invoer wordt tegengehouden of in twijfel getrokken.

1. Selecteer de cellen.
2. Kies **Gegevensvalidatie** in de groep **Gegevenshulpmiddelen** op het tabblad **Gegevens**.
3. Kies op het tabblad **Instellingen** wat u wilt **Toestaan**: **Elke waarde** (geen regel), **Geheel getal**, **Decimaal getal**, **Lijst**, **Datum**, **Tijd**, **Tekstlengte** of **Aangepast**.
4. Kies bij een getal, datum, tijd of tekstlengte **Gegevens** (**tussen**, **niet tussen**, **gelijk aan**, enzovoort) en typ de grenzen. Een grens kan een waarde zijn of een formule die met = begint.
5. Voor een **Lijst** typt u de keuzes met komma's ertussen, zoals Rood,Groen,Blauw, of typt u na = een celbereik, zoals =$A$1:$A$5. De cel toont dan een pijltje met de keuzes. Schakel **Keuzelijst in cel** uit om het pijltje te verbergen.
6. Voor **Aangepast** typt u een formule die met = begint. De invoer is toegestaan wanneer de formule waar is.
7. **Lege cellen negeren** laat een lege cel door.

Vink op het tabblad **Invoerbericht** het vak aan en schrijf een titel en een bericht. Ze worden naast de cel getoond zodra die is geselecteerd.

Kies op het tabblad **Foutmelding** wat er gebeurt met een invoer die niet is toegestaan. **Stop** weigert ze. **Waarschuwing** vraagt of u haar wilt houden. **Informatie** laat de persoon weten en houdt ze. Schrijf een titel en een bericht voor de melding.

**Ongeldige gegevens markeren** (naast **Gegevensvalidatie**) zet een rode ovaal om elke cel op het blad waarvan de waarde de regel niet toestaat, zoals een getal dat er was voordat de regel bestond, of het resultaat van een formule. Een bericht zegt u als elke cel in orde is. Een cel die u corrigeert, verliest haar ovaal. **Validatiemarkeringen wissen** haalt alle ovalen weg.

**Alles wissen** neemt de regels van de geselecteerde cellen af. De nieuwe regel vervangt elke regel die de geselecteerde cellen hadden; andere cellen houden de hunne. Regels wijzigen is één stap die u ongedaan kunt maken, en de regels worden in het bestand opgeslagen.

## Consolideren

Gebruik dit om bereiken die op elkaar lijken, zoals dezelfde tabel uit meerdere bladen, samen te voegen tot één tabel.

1. Kies **Consolideren** in de groep **Gegevenshulpmiddelen** op het tabblad **Gegevens**.
2. Kies de **Functie** waarmee moet worden gecombineerd, zoals **Som** of **Gemiddelde**.
3. Typ een bereik in het vak en klik op **Toevoegen**. Gebruik **Blad2!A1:C10** voor een bereik op een ander blad. Voeg elk bereik toe dat u wilt combineren. Selecteer een bereik in de lijst en druk op **Verwijderen** om het weg te halen.
4. Als de bereiken namen in hun eerste rij hebben, vink dan **Bovenste rij bevat kolomnamen** aan. Als ze namen in hun eerste kolom hebben, vink dan **Linker kolom bevat rijnamen** aan.
5. Typ bij **Resultaat plaatsen op** de eerste cel voor het resultaat.
6. Vink **Koppelingen naar de brongegevens maken** aan als elk resultaat een formule moet zijn die zijn bronnen leest, zodat het verandert wanneer die veranderen. Zonder dit zijn de resultaten gewone getallen.
7. Klik op **OK**.

Met geen namen aangevinkt wordt de cel op dezelfde plek in elk bereik gecombineerd (eerst de eerste cel van elk bereik, dan de tweede, enzovoort). Met namen aangevinkt worden cellen met dezelfde namen gecombineerd, waar ze ook in elk bereik staan, en een naam die maar in sommige bereiken voorkomt, krijgt toch een rij of kolom. Consolideren is één stap die u ongedaan kunt maken.

## Prognoseblad

Prognoseblad maakt een nieuw blad met een tabel en een grafiek van toekomstige waarden, berekend uit een tijdlijn en een reeks waarden. Het vindt de trend en het zich herhalende seizoen van de waarden, en voegt een band toe waarbinnen de toekomstige waarden waarschijnlijk blijven.

1. Selecteer de tijdlijn en de waarden, twee kolommen naast elkaar (de tijdlijn eerst). De tijdlijn bestaat uit datums of getallen die even ver uit elkaar liggen, zoals elke maand of elke 5 eenheden. Een eerste rij met namen wordt niet meegerekend.
2. Kies **Prognoseblad** in de groep **Prognose** op het tabblad **Gegevens**.
3. Een afbeelding toont de prognose en verandert wanneer u de keuzes wijzigt. Kies **Lijndiagram** of **Kolomdiagram**.
4. Stel de keuzes in:
   - **Tijdlijnbereik** en **Waardenbereik** zijn de cellen die worden gelezen. Typ hier andere cellen als de selectie verkeerd was.
   - **Begin prognose** is leeg om na het laatste punt te beginnen. Een datum of getal vóór het laatste punt begint daar en gebruikt alleen de punten ervoor, zodat u de prognose kunt vergelijken met wat er is gebeurd.
   - **Einde prognose** is het laatste tijdstip waarvoor u een prognose maakt. Er worden hoogstens 10.000 punten voorspeld.
   - **Betrouwbaarheidsinterval** is hoe zeker de band is, in eerste instantie 95%.
   - **Seizoensinvloed** wordt gevonden door naar de waarden te kijken, of u kunt de lengte van het seizoen in punten instellen, of geen kiezen. De waarden moeten twee volledige seizoenen bevatten.
   - **Ontbrekende punten aanvullen met** bepaalt wat een tijdstip zonder waarde krijgt: een rechte lijn tussen de buren, of nul.
   - **Dubbele waarden samenvoegen met** bepaalt hoe waarden op hetzelfde tijdstip worden gecombineerd: Gemiddelde, Aantal, AantalA, Max, Mediaan, Min of Som.
   - **Prognosestatistieken opnemen** voegt een tabel toe met Alfa, Bèta, Gamma, MASE, SMAPE, MAE en RMSE, die aangeven hoe goed de prognose bij de waarden past.
5. Als er iets niet klopt, zegt het dialoogvenster in gewone woorden wat (stappen die niet gelijk zijn, te weinig punten, tekst in de waarden), en wacht **Maken** af.
6. Klik op **Maken**.

Het nieuwe blad komt vóór het blad waarop u stond. De tabel heeft de kolommen Tijdlijn, Waarden, Prognose, Ondergrens betrouwbaarheidsinterval en Bovengrens betrouwbaarheidsinterval. De prognose en de grenzen zijn formules die `PROGNOSE.ETS` en `PROGNOSE.ETS.BETROUWBAARHEIDSINTERVAL` gebruiken op de eigen kolommen Tijdlijn en Waarden van de tabel, zodat ze opnieuw worden berekend wanneer u een waarde wijzigt. De grafiek toont de waarden, de prognose en de band. Prognoseblad is één stap die u ongedaan kunt maken.

De getallen kunnen een paar procent afwijken van die van andere spreadsheetprogramma's, die hun eigen manier gebruiken om het gladstrijken te passen. Een prognose die een bestand al bevat, behoudt de waarden die het bestand heeft opgeslagen, totdat de gegevens die ze lezen worden gewijzigd.

Een bestand met meer dan 1.000.000 punten wordt niet gebruikt.
