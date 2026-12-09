# Schermlezers, hoog contrast en alternatieve tekst
<!-- keywords: toegankelijkheid, schermlezer, voorleesfunctie, blind, slechtziend, hoog contrast, donkere modus, donker thema, focusomlijning, alternatieve tekst, alt-tekst, afbeeldingsbeschrijving, zoomen, vergroten, alleen toetsenbord -->

JeffPub is zo gemaakt dat mensen die een schermlezer, het toetsenbord of hoog contrast gebruiken, het ook kunnen gebruiken.

## Schermlezers

Een **schermlezer** is een programma dat het scherm hardop voorleest. JeffPub werkt met schermlezers zoals Verteller in Windows. Elk besturingselement heeft een naam en een beschrijving. Dit geldt voor de tabbladen, knoppen, galerijen en kleurknoppen van het lint, de lijst met pagina's, de pagina, de taakvensters en de statusbalk.

In elk dialoogvenster heeft elk vak, elke lijst en elke knop ook een naam: een vak met een label ernaast of erboven krijgt die label als naam, en een knop met alleen een afbeelding krijgt de tooltip als naam. JeffWrite, JeffCrunch en JeffDeck geven hun besturingselementen op dezelfde manier een naam. Een vervolgkeuzelijst die alleen een symbool toont, zoals een vergelijkingsteken, wordt voorgelezen met dat symbool.

De objecten op de pagina worden ook voorgelezen. Druk op de pagina op **Tab** om het volgende object te selecteren: de schermlezer zegt wat het voor soort object is en wat het bevat, zoals "Tekstvak: Voorjaarsuitverkoop" of "Afbeelding: een rode schuur", daarna waar het staat en hoe groot het is. Een afbeelding zonder alternatieve tekst wordt voorgelezen als "Afbeelding, geen alternatieve tekst", zodat u weet welke nog een beschrijving nodig hebben. Druk op **Enter** om in een tekstvak te typen; de schermlezer kan dan de tekst, de regel of het woord waar de cursor staat, en wat u selecteert, voorlezen.

- De lijst met pagina's leest elke pagina voor als "Pagina 1", "Pagina 2", enzovoort. Als u een pagina een naam hebt gegeven, volgt die naam, zoals in "Pagina 3, Omslag".
- Het paginagebied heet "Pagina". De beschrijving vertelt welke toetsen u kunt gebruiken: Tab selecteert het volgende object, de pijltoetsen verplaatsen het, Enter bewerkt de tekst en Delete verwijdert het.
- Tabbladen worden voorgelezen als lintlabbladen. Tabbladen die verschijnen wanneer u iets selecteert, noemen ook hun groep, zoals Afbeeldingshulpmiddelen.

## Het toetsenbord gebruiken

U kunt het lint, de lijst met pagina's en de objecten op de pagina alleen met het toetsenbord bereiken. Druk op F6 om te wisselen tussen het lint, de lijst met pagina's en de pagina. Druk op Alt om toetsenblokjes te zien. Een gekleurde omlijning laat zien welk besturingselement de focus heeft. Zie [JeffPub met het toetsenbord gebruiken](keyboard).

## De kleuren wijzigen

- **Licht of donker**: klik op **Bestand > Opties** en stel op het tabblad **Algemeen** **Thema** in op **Licht**, **Donker** of **Systeeminstelling gebruiken**. De wijziging wordt meteen doorgevoerd.
- **Hoog contrast**: als u in Windows een thema met hoog contrast inschakelt, volgt JeffPub dat. Het gebruikt de kleuren die Windows heeft gekozen, en het past zich aan wanneer u het thema aan- of uitzet.

## Afbeeldingen beter te begrijpen maken

**Alternatieve tekst** (alt-tekst) is een korte beschrijving van een afbeelding of ander object. Schermlezers lezen die hardop voor. JeffPub neemt die ook op in webpagina's en e-books die u opslaat.

1. Klik met de rechtermuisknop op de afbeelding of het object.
2. Klik op **Object opmaken…**.
3. Klik op het tabblad **Alternatieve tekst**.
4. Typ een beschrijving in het vak **Alternatieve tekst**.
5. Klik op **OK**.

Beschrijf in een paar woorden wat de afbeelding laat zien, bijvoorbeeld "Twee kinderen die een boom planten". Pictogrammen en streepjescodes die u invoegt, krijgen zelf alternatieve tekst.

## De pagina controleren

Klik op **Controleren > Toegankelijkheid controleren** om een lijst te zien van wat sommige mensen moeilijk kunnen gebruiken. Naast afbeeldingen en vormen zonder alternatieve tekst vindt de controle nog vijf andere dingen.

- **Tekst die moeilijk te lezen is.** Tekst moet voldoende **contrast** hebben met wat erachter staat: de opvulling van het vak, of de paginakleur als het vak geen opvulling heeft. De controle berekent het contrast als verhouding. Een verhouding van 4,5 tot 1 is genoeg voor gewone tekst, en 3 tot 1 is genoeg voor grote tekst (18 punten of meer, of 14 punten of meer vetgedrukt). Grijs #777777 op wit is bijvoorbeeld 4,48 tot 1, net te weinig, en #767676 is 4,54 tot 1. Kies een donkere tekstkleur of een lichtere achtergrond. Waar tekst over een afbeelding staat, kan de controle het niet bepalen, dus voegt ze een tip toe om het contrast met het oog te controleren.
- **Objecten die in een andere volgorde worden gelezen.** Een schermlezer en een getagde pdf lezen de objecten van een pagina van de achterkant van de stapel naar voren. Als die volgorde niet van boven naar beneden en dan van links naar rechts loopt, vermeldt de controle de objecten die niet op hun plaats staan als tips. Klik op **Leesvolgorde** om de objecten in de volgorde te zien waarin ze worden gelezen. Selecteer een object en klik op **Eerder lezen** of **Later lezen**, of sleep het. Elke verplaatsing is één stap van Ongedaan maken, en ze verandert ook welk object vooraan staat.
- **Een tabel zonder kopregel.** Een schermlezer gebruikt de eerste rij van een tabel om de kolommen te benoemen. Een tabel waarvan de eerste rij niet als kopregel is aangemerkt, wordt als waarschuwing vermeld. Klik op het probleem en klik dan op **De eerste rij als koptekst gebruiken** om de kopregel in te schakelen. Dat is één stap van Ongedaan maken.
- **Een tabel met samengevoegde cellen.** Een schermlezer kan de weg in een tabel kwijtraken wanneer cellen zijn samengevoegd, daarom wordt een tabel met een samengevoegde cel als waarschuwing vermeld. Houd elke cel van een tabel heel: splits de samengevoegde cellen, of gebruik twee tabellen.
- **Een koppeling die niet zegt waar ze naartoe gaat.** Een schermlezer kan de koppelingen van een pagina als lijst voorlezen, dus de woorden van elke koppeling moeten zeggen welke pagina ze openen. Een koppeling waarvan de tekst het eigen adres is, alleen "hier", "klik hier", "lees meer" of een vergelijkbaar woord, of die leeg is, wordt als waarschuwing vermeld. Pas de woorden aan, bijvoorbeeld "Ons jaarverslag" in plaats van "klik hier". De eerste 50 worden één voor één vermeld, de rest wordt in één regel geteld.

## De pagina groter maken

Zoom in om kleine tekst beter te lezen. Gebruik de bedieningselementen voor **Zoomen** in de statusbalk, houd Ctrl ingedrukt en draai aan het muiswiel, of kies een grootte in het vak **Zoomen** op het tabblad **Beeld**. De zoomschuif loopt van ongeveer 10% tot 1600%.

## Zie ook

- [JeffPub met het toetsenbord gebruiken](keyboard)
- [Afbeeldingen toevoegen en aanpassen](pictures)
- [De instellingen van JeffPub wijzigen](options)
- [Opslaan als afbeelding, webpagina of e-book](export)
