# Rijen, kolommen en cellen invoegen en verwijderen
<!-- keywords: geknipte cellen invoegen, gekopieerde cellen invoegen, naar rechts verschuiven, naar beneden verschuiven, invoegen, verwijderen, wissen, rij, kolom, cel, verschuiven, verplaatsen, toevoegen, leeg, Ctrl+plus, Ctrl+min, klikken met rechtermuisknop, koptekst, ongedaan maken, verwijzing, #REF!, formule, naam, samengevoegd, tabel, matrix, rand -->

U kunt lege rijen, kolommen of cellen midden in uw gegevens invoegen, en rijen, kolommen of cellen verwijderen. Alles eronder schuift op om ruimte te maken of om de opening te sluiten, en formules die verwijzen naar cellen die zijn verschoven, blijven naar diezelfde cellen verwijzen.

## Invoegen

1. Selecteer de rijnummers, de kolomletters of de cellen waar u de nieuwe wilt hebben. Wilt u drie rijen toevoegen, selecteer dan drie rijen.
2. Druk op **Ctrl en de plustoets** (**Ctrl en de mintoets** verwijdert), of gebruik **Start > Invoegen**, of klik met de rechtermuisknop op de selectie en kies **Invoegen**.

Als u hele rijen of kolommen hebt geselecteerd, worden de nieuwe in één keer ingevoegd: boven de rijen of links van de kolommen. Als u cellen hebt geselecteerd, verschijnt een klein venster waarin u kiest hoe de cellen daarna moeten verschuiven:

- **Cellen naar rechts verschuiven** of **Cellen naar beneden verschuiven** verplaatst alleen de cellen in de kolommen (of rijen) van uw selectie, en laat de rest van het blad staan waar het staat.
- **Hele rij** of **Hele kolom** voegt hele rijen of kolommen toe.

## Geknipte of gekopieerde cellen invoegen

Wilt u cellen die u hebt geknipt of gekopieerd tussen andere cellen invoegen, in plaats van erover heen te zetten, knip of kopieer ze dan eerst (**Ctrl+X** of **Ctrl+C**). Selecteer vervolgens de cel waar ze moeten komen en gebruik **Start > Invoegen > Geknipte of gekopieerde cellen invoegen** (de opdracht heet **Geknipte cellen invoegen** of **Gekopieerde cellen invoegen** zodra er iets is om in te voegen), of klik met de rechtermuisknop op de cel en kies die opdracht. Er verschijnt een klein venster waarin u kiest of de cellen die er al staan **naar rechts** of **naar beneden** moeten schuiven om ruimte te maken.

De knop **Invoegen** en **Ctrl en de plustoets** (ook **Ctrl+Shift en de plustoets**) doen dit ook, maar alleen als duidelijk is wat u bedoelt:

- wanneer cellen zijn **geknipt** en de knipbewerking nog wacht (de stippellijn om de cellen is zichtbaar) op het blad waar ze vandaan komen, en
- wanneer cellen zijn **gekopieerd** en u sindsdien niets hebt gewijzigd (geen typen, geen andere bewerking, geen **Ongedaan maken** of **Opnieuw**).

In alle andere gevallen voegen de knop en de toetsen, zoals altijd, lege cellen in. Nadat u iets hebt gewijzigd, blijft een kopie beschikbaar voor **Plakken** en voor de opdracht in het menu. **Esc** beëindigt een knip- of kopieerbewerking: de stippellijn verdwijnt, en de knop en de toetsen voegen weer lege cellen in. Als cellen op het ene blad zijn geknipt en u drukt op een ander blad op de toetsen, worden er lege cellen ingevoegd; de opdracht in het menu laat zien dat geknipte cellen alleen op hun eigen blad tussen andere cellen kunnen worden ingevoegd. Als u hele rijen of kolommen hebt geselecteerd, is de opdracht uitgeschakeld en voegt Invoegen rijen of kolommen toe zoals voorheen.

- Geknipte cellen **worden verplaatst**: ze verlaten hun oude plek, en wat ernaar verwijst, volgt hen. Het is hetzelfde als **Shift** ingedrukt houden terwijl u de rand van de selectie sleept, en het gebeurt allemaal of niets: als een deel wordt geweigerd, verandert er niets.
- Gekopieerde cellen worden **als kopie ingevoegd**, zoals **Plakken** ze zou invoegen (zoals **Standaard plakken instellen** aangeeft, en met formules die zijn aangepast aan hun nieuwe plek), en de kopie blijft beschikbaar, zodat u ze elders opnieuw kunt invoegen.
- De cellen worden één keer ingevoegd, bij de linkerbovencel van wat u hebt geselecteerd, ook als u meer cellen hebt geselecteerd dan u hebt gekopieerd.
- Als de lijst is gefilterd, worden de cellen ingevoegd in de rijen die zichtbaar zijn, zoals bij plakken, en de ruimte die ervoor wordt gemaakt, omvat de rijen die het filter ertussen verbergt. Een rij die u met de hand hebt verborgen, telt als elke andere rij.
- Elke handeling is één stap die u ongedaan kunt maken. Geknipte cellen kunnen alleen tussen andere cellen worden ingevoegd op het blad waar ze vandaan komen; wilt u ze naar een ander blad verplaatsen, gebruik dan **Plakken**.
- Een cel kan niet op zijn eigen pad worden ingevoegd (cellen die zijn geknipt uit A3:A4 kunnen niet tussen A3 en A4 worden ingevoegd), en een beveiligd blad weigert het. JeffCrunch zegt waarom en verandert niets.

## Verwijderen

Selecteer wat u wilt verwijderen en druk op **Ctrl en de mintoets**, of gebruik **Start > Verwijderen**. Bij geselecteerde cellen vraagt het venster of u de cellen **naar links**, **naar boven** wilt verschuiven, of de **hele rij** of **hele kolom** wilt verwijderen. Verwijderen is één stap, en met **Ongedaan maken** komt alles terug wat is weggehaald, inclusief de formules.

## Wat er daarna gebeurt

Een formule die verwijst naar cellen die verschuiven, verwijst naar die cellen op hun nieuwe plek. Voorbeeld: in B1 staat **=SOM(A1:A5)**. Voegt u een rij in boven rij 3, dan wordt de formule **=SOM(A1:A6)**, omdat het bereik is uitgebreid om de nieuwe rij op te nemen. Verwijdert u rij 3, dan wordt het **=SOM(A1:A4)**. Een formule die naar een cel verwees die u hebt verwijderd, toont **#REF!**, wat betekent dat de cel die hij nodig heeft, weg is. Met **Ongedaan maken** komen de cel en de formule terug.

Deze volgen de cellen ook: formules op elk blad, namen (zoals afdrukbereiken en afdruktitels), samengevoegde cellen, de cellen waarvoor regels voor gegevensvalidatie en voorwaardelijke opmaak gelden, tabellen, grafieken, afbeeldingen, notities, hyperlinks en pagina-einden.

## Wat niet kan

- Cellen kunnen niet worden ingevoegd of verwijderd in een deel van een **matrixformule** of een gegevenstabel. Verplaats ze in hun geheel, of laat ze staan. Een cel die een gegevenstabel als invoer gebruikt, kan ook niet worden verwijderd.
- Een **draaitabel** verschuift mee met de cellen eromheen: rijen, kolommen of cellen die boven of links ervan worden ingevoegd of verwijderd, schuiven hem mee, samen met de filters erboven, en de gegevens waarop hij is gebaseerd, volgen ook. Een draaitabel kan niet in delen worden gewijzigd, dus JeffCrunch weigert, en zegt dat ook, wanneer een invoeging of verwijdering er doorheen zou snijden, er een deel van wegneemt, of hem van het blad duwt, en wanneer er cellen uit of op de draaitabel worden geknipt. Gebruik rijen of kolommen ernaast, of kies eerst **Draaitabel verplaatsen…**. Een draaitabel wijzigt u met de opdrachten op het tabblad **Draaitabel** (vernieuwen, gegevensbron wijzigen, velden en indeling), niet door in de cellen te typen.
- Een **tabel** kan niet worden doorsneden: u kunt er geen kolom midden in invoegen, en u kunt de kopregel of alle rijen niet verwijderen. Voeg rijen in of verwijder ze binnen de tabel, of wijzig de cellen eromheen.
- Een **beveiligd blad** kan geen rijen, kolommen of cellen laten invoegen of verwijderen. Kies daarvoor op het tabblad **Controleren** de opdracht Beveiliging blad opheffen.
- Cellen aan het einde van het blad die iets bevatten, kunnen niet van de rand worden weggeduwd. Verwijder ze eerst.
- Na het opslaan kunt u met **Ongedaan maken** nog terug naar wat u daarvoor deed, ook de rijen en kolommen die u hebt ingevoegd (bij de volgende keer opslaan worden die weer verwijderd). Wat **Ongedaan maken** niet terug kan halen, zijn rijen, kolommen of cellen die u hebt **verwijderd**: het opgeslagen bestand heeft wat erin stond verloren, dus **Ongedaan maken** stopt bij de laatste verwijdering die u hebt opgeslagen, en de regel onderaan het venster zegt dat wanneer u opslaat.
- Een stap die zoveel cellen verplaatst of verwijdert dat **Ongedaan maken** hem niet kan bewaren (meer dan ongeveer 128 MB), vraagt eerst om bevestiging, zoals de spreadsheetprogramma's die u kent. Als u doorgaat, wordt de stap uitgevoerd, en **Ongedaan maken** gaat dan niet terug over deze stap of wat eraan voorafging.
