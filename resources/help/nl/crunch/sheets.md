# Werken met bladen
<!-- keywords: blad, bladen, tabblad, tabbladen, toevoegen, invoegen, nieuw blad, verwijderen, wissen, hernoemen, naam wijzigen, naam, verplaatsen, kopiëren, dupliceren, volgorde, slepen, verbergen, zichtbaar maken, tabbladkleur, kleur, meerdere bladen selecteren, Shift+F11, #REF!, 3D-verwijzing, Verplaatsen of kopiëren -->

Een werkmap bestaat uit **bladen**, en de **tabbladen** onder aan het venster zijn hun namen. Klik op een tabblad om dat blad te tonen. Elke wijziging hieronder is één stap die u ongedaan kunt maken en wordt opgeslagen in de werkmap.

## Een blad toevoegen

- Klik op de knop **+** na het laatste tabblad om een blad aan het eind toe te voegen.
- Druk op **Shift+F11**, of gebruik **Start > Invoegen > Blad invoegen**, om een blad vóór het blad te voegen waar u naar kijkt.

Het nieuwe blad is leeg, krijgt de eerstvolgende vrije naam (Blad4, Blad5, enzovoort) en wordt meteen geopend. Een werkmap kan maximaal 1.000 bladen hebben. Daarboven meldt JeffCrunch dat en voegt het geen blad meer toe, omdat een bestand met meer bladen niet door JeffCrunch wordt geopend.

## Een blad hernoemen

**Dubbelklik** op het tabblad, typ de nieuwe naam en druk op **Enter** (**Esc** annuleert). U kunt ook **Start > Opmaak > Blad hernoemen** gebruiken.

Een naam mag maximaal 31 tekens bevatten. Hij mag niet leeg zijn, niet een van de tekens **: \ / ? * [ ]** bevatten, niet beginnen of eindigen met een apostrof, en niet gelijk zijn aan de naam van een ander blad (hoofdletters maken geen verschil). De naam "Geschiedenis" is voor het programma gereserveerd. Als de naam wordt geweigerd, meldt JeffCrunch waarom en behoudt het blad zijn naam.

Elke formule die het blad noemt, volgt de nieuwe naam. Voorbeeld: **=Budget!B2** wordt **='Q1 Budget'!B2** wanneer u Budget hernoemt naar Q1 Budget. Namen die naar het blad verwijzen, de regels van voorwaardelijke opmaak en gegevensvalidatie, en grafieken volgen het eveneens.

## Een blad verwijderen

Klik met de rechtermuisknop op het tabblad en kies **Blad verwijderen**, of gebruik **Start > Verwijderen > Blad verwijderen**. Als het blad iets bevat, vraagt JeffCrunch dat eerst. Formules op andere bladen die het verwijderde blad lezen, tonen **#REF!**, wat betekent dat wat ze lezen er niet meer is. **Ongedaan maken** brengt het blad en die formules terug.

Een werkmap houdt altijd minstens één blad over dat zichtbaar is.

## Een blad verplaatsen of kopiëren

- **Sleep** een tabblad naar een nieuwe plek om het blad te verplaatsen.
- Of gebruik **Start > Opmaak > Blad verplaatsen of kopiëren**. Kies het blad waarvoor het gekozen blad moet komen (of **(na het laatste blad)**), en vink **Kopiëren, en de originelen op hun plaats laten** aan om het te kopiëren in plaats van te verplaatsen. Een kopie krijgt een naam zoals **Budget (2)** en wordt geopend.

Formules blijven lezen wat ze lezen, waar de bladen ook staan. Een kopie heeft dezelfde cellen, formules, opmaak en afmetingen als het blad waarvan hij is gemaakt. Een verwijzing zonder bladnaam (zoals **A1**) leest de eigen cel van de kopie; een verwijzing die een blad noemt (zoals **Blad1!A1**) noemt nog steeds dat blad, zelfs als dat het blad is waarvan de kopie is gemaakt.

Een kopie heeft ook de beveiliging, het filter, de koppelingen, de pagina-instelling en paginaeinden van het origineel, de groepen rijen en kolommen, en de weergave van de databalken; koppelingen volgen de rijen die u invoegt of verwijdert, in het origineel vóór de kopie en in de kopie erna. Ze heeft niet de afbeeldingen, grafieken, notities, draaitabellen, sparklines of namen die alleen bij het origineel horen, omdat JeffCrunch die nog niet kopieert; het meldt welke dat zijn wanneer dit gebeurt. Een blad met tabellen wordt gekopieerd met kopieën daarvan (elk met een naam, een id en een eigen onderdeel, en de formules van de kopie noemen de eigen tabellen). Een verwijderd blad neemt zijn tabellen mee; een formule op een ander blad die er een noemde, toont daarna #REF!, en **Ongedaan maken** brengt die terug.

Om een blad naar een **andere werkmap** te sturen, kiest u in hetzelfde vak bij **Naar werkmap**: een van de werkmappen die open zijn, of **(nieuwe werkmap)**, die wordt gemaakt met het blad als enige blad. Met dat vakje aangevinkt wordt het blad gekopieerd; met het vakje uit wordt het blad verplaatst, wat betekent dat het eerst wordt gekopieerd en daarna uit de eerste werkmap wordt gehaald. Elke werkmap krijgt één stap Ongedaan maken: **Ongedaan maken** in de andere werkmap haalt het blad daar weg, en **Ongedaan maken** in de eerste werkmap brengt het daar terug. Formules in andere bladen van de eerste werkmap die een blad lezen dat u hebt verplaatst, tonen een fout totdat u ongedaan maakt, en het vak meldt dat voordat er iets gebeurt. Bij een verplaatsing wordt het blad pas uit de eerste werkmap gehaald als alles in de andere werkmap staat; wat de andere werkmap niet kan bevatten, staat in het vak vermeld als verloren, en **Annuleren** laat alles zoals het was. Een werkmap moet minstens één blad behouden dat zichtbaar is, en een werkmap die alleen-lezen is geopend of is tegengehouden, kan niet worden gewijzigd; JeffCrunch meldt dat en doet niets.

Het blad komt mee met zijn cellen, opmaak, afmetingen, samengevoegde cellen, voorwaardelijke opmaak, regels voor wat er getypt mag worden, notities, koppelingen naar webpagina's, afdrukinstellingen, tabbladkleur, filter, de opmaak binnen de tekst van cellen, sparklines, de cellen die zijn uitgesloten van foutcontrole, scenario's en de namen die alleen bij het blad horen. De opmaak, lettertypen en kleuren worden toegevoegd aan de andere werkmap (een kleur uit het thema van de eerste werkmap blijft behouden als de kleur die hij nu toont, wanneer de twee thema's verschillen). Hoe het blad wordt weergegeven (vastgezette rijen en kolommen, zoom, rasterlijnen en de leesrichting) en de standaardrijhoogte en -kolombreedte komen ook mee. Formules die het gekopieerde blad zelf lezen, blijven op de kopie staan, en hetzelfde geldt voor formules die een ander blad lezen dat met het blad wordt meegestuurd. Een kopie waarvan de naam al bestaat, krijgt een naam zoals **Budget (2)**.

Wat niet mee kan, staat vóór de bewerking in het vak vermeld, één regel per onderdeel: onder "Deze gaan verloren" bij verplaatsen en onder "Deze worden niet gekopieerd" bij kopiëren. Dat zijn de afbeeldingen, grafieken, vormen, afbeeldingen in koptekst en voettekst, draaitabellen, sparklines die andere bladen lezen, beveiliging, notities die gesprekken van opmerkingen zijn, en de notities voorbij de eerste 20.000 van een blad; een regel, naam of koppeling die een ander blad, een naam of een tabel van de eerste werkmap leest; een filter op kleur; en elk onderdeel dat de andere werkmap niet kan bevatten. Een blad met een tabel, of een formule over een reeks bladen zoals **Blad1:Blad3**, wordt nog niet naar een andere werkmap gekopieerd, en JeffCrunch meldt dat.

De formules die andere bladen van de eerste werkmap lezen, worden koppelingen naar het bestand ervan, dus de eerste werkmap moet minstens één keer zijn opgeslagen als .xlsx-bestand. De kopie toont de waarden die de eerste werkmap nu heeft. Die veranderen wanneer de koppelingen worden bijgewerkt (**Waarden bijwerken** onder **Gegevens > Koppelingen bewerken**). Als de eerste werkmap wijzigingen heeft die niet zijn opgeslagen, lezen de koppelingen zijn opgeslagen bestand zodra ze worden bijgewerkt; sla hem dus op om deze waarden te behouden. Cellen die namen, tabellen, een matrix of een overloop gebruiken, of die een derde werkmap lezen, komen mee als de waarden die ze tonen, en het vak zegt hoeveel dat er zijn. Beide werkmappen moeten datums tellen vanaf hetzelfde jaar (1900 of 1904).

## Een blad verbergen en zichtbaar maken

Klik met de rechtermuisknop op het tabblad en kies **Blad verbergen** (of gebruik **Start > Opmaak > Blad verbergen**). Het blad wordt niet getoond, maar het staat nog in de werkmap en formules lezen het nog steeds. Om het weer te tonen, klikt u met de rechtermuisknop op een willekeurig tabblad, kiest u **Blad zichtbaar maken** en klikt u daarna op de naam in de lijst. De lijst is leeg wanneer geen blad verborgen is.

## Een tabblad kleuren

Klik met de rechtermuisknop op het tabblad en kies **Tabbladkleur**, kies dan een kleur, of kies **Geen kleur**. De kleur verschijnt als een lijn onder de naam. Een kleur die u kiest uit het themapalet, wordt opgeslagen als de gewone kleur die hij nu is.

## Meerdere bladen tegelijk

**Ctrl+klik** op tabbladen om er meer dan één te kiezen, of klik op één tabblad en **Shift+klik** op een ander om alle tabbladen daartussen te kiezen. De gekozen tabbladen worden gearceerd. **Verwijderen**, **Verbergen**, **Tabbladkleur** en **Verplaatsen of kopiëren** werken dan op alle gekozen bladen in één stap. Klik op een tabblad dat niet is gekozen om alleen dat blad te kiezen.

Wat u typt of opmaakt terwijl meerdere bladen zijn gekozen, wijzigt alleen het blad waar u naar kijkt.

## Wat niet kan

- Een werkmap met een formule over een reeks bladen, zoals **=SOM(Blad1:Blad3!A1)**, kan nog geen bladen krijgen, verwijderd, hernoemd of verplaatst worden, omdat dat zou veranderen welke bladen de formule omvat.
- Na het opslaan kunt u met **Ongedaan maken** niet verder terug dan een blad dat u vóór het opslaan hebt toegevoegd, gekopieerd, verwijderd, hernoemd of verplaatst. Het opgeslagen bestand bevat ze zoals ze zijn. Verbergen, zichtbaar maken en de tabbladkleur kunnen nog steeds ongedaan worden gemaakt.
