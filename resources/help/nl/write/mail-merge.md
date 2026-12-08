# Samenvoegen, enveloppen en etiketten
<!-- keywords: samenvoegen, afdruk samenvoegen, verzendlijsten, ontvangers, adressenlijst, standaardbrief, etiketten, enveloppen, samenvoegveld, adresblok, begroetingsregel, regels, als dan anders, record overslaan, volgend record, voorbeeld van resultaten, voltooien en samenvoegen, directory, e-mailberichten, csv, xlsx, ods, vcard, streepjescode, postcode, contactpersonen -->

Met **afdruk samenvoegen** maakt u veel kopieën van één brief, elk met de gegevens van een andere persoon. U schrijft de brief één keer. U bewaart de gegevens van de personen in een **lijst**. JeffWrite zet de naam en het adres van de eerste persoon in de eerste kopie, die van de tweede persoon in de tweede kopie, enzovoort.

De hulpmiddelen staan op het tabblad **Verzendlijsten**. Voor een begeleide route klikt u op **Verzendlijsten > Afdrukvoorbereiding starten > Stapsgewijze wizard Afdruk samenvoegen**.

## Kies wat u maakt

Klik op **Verzendlijsten > Afdrukvoorbereiding starten** en kies één van de volgende:

- **Brieven**: één kopie van de pagina voor elke persoon. Elke kopie begint op een nieuwe pagina.
- **E-mailberichten**: één bericht voor elke persoon. Zie "E-mailberichten verzenden" hieronder.
- **Enveloppen** en **Etiketten**: een pagina die daarvoor is gemaakt. Zie de onderdelen hieronder.
- **Directory**: één lijst van iedereen, zonder paginawisseling tussen de personen. Gebruik dit voor een telefoonlijst of een catalogus.
- **Samenvoegtype wissen** maakt het document weer een gewoon document.

JeffWrite bewaart de soort samenvoeging en de naam van de lijst in het bestand wanneer u het opslaat. Wanneer u het bestand opnieuw opent, is de samenvoeging er nog.

## Kies uw ontvangers

Een **ontvanger** is een persoon die een kopie krijgt. Klik op **Verzendlijsten > Ontvangers selecteren**:

- **Nieuwe lijst typen**: typ de personen in het venster dat opent. Klik voor elke persoon op **Nieuw item**. JeffWrite biedt daarna aan de lijst op te slaan als csv-bestand.
- **Bestaande lijst gebruiken**: kies een bestand dat al een lijst is. Dat kan een csv-bestand zijn of een tekstbestand met tabs (één rij per persoon, en de eerste rij bevat de kolomnamen), een spreadsheet (.xlsx, .xls of .ods, van JeffCrunch of een ander programma), of een contactenbestand (.vcf).
- **Selecteren uit contactpersonen**: kies een contactenbestand (.vcf). De meeste adresboeken en telefoons kunnen hun contactpersonen als zodanig bewaren.

Klik daarna op **Verzendlijsten > Adressenlijst bewerken** om de lijst te controleren:

- Schakel het vinkje van een rij uit om die persoon weg te laten.
- Klik op een kolomkop om te sorteren.
- Typ bij **Geadresseerden filteren** om alleen de rijen te tonen waarin uw woorden voorkomen.
- **Ontvangers onderscheiden op basis van** kiest de kolom die personen van elkaar onderscheidt, zoals een e-mailadres. Wanneer u het document weer opent en de lijst wordt gelezen, worden de personen die u hebt uitgeschakeld weer weggelaten, ook als de lijst een andere volgorde heeft of nieuwe personen bevat. Met **Plaats in de lijst** worden ze onthouden aan de hand van hun rijnummer in het lijstbestand, ook als u de rijen in dit venster hebt gesorteerd of gefilterd. Als de lijst zo is veranderd dat dit niet meer past, meldt JeffWrite dat en neemt iedereen op die het niet kon koppelen. Het document bewaart een gecodeerde vorm van elk adres, niet het adres zelf, maar iemand die het document heeft en een adres raadt, kan die gok nog steeds controleren. **Document controleren** (Bestand > Info) verwijdert de registratie van wie is weggelaten.
- **Dubbele vermeldingen zoeken** schakelt herhalingen uit.
- **Adressen valideren** kleurt de rijen die geen adres hebben of een postcode die onjuist lijkt.

## Zet de gegevens in de brief

Een **samenvoegveld** is een tijdelijke aanduiding. Het toont de naam van een kolom tussen dubbele punthaken, zoals «Voornaam». In elke kopie wordt het vervangen door het gegeven van die persoon.

Klik waar het gegeven moet komen en gebruik daarna **Verzendlijsten > Velden schrijven en invoegen**:

- **Samenvoegveld invoegen** toont de kolommen van uw lijst. Kies er één.
  - **Streepjescode uit veld** staat in dezelfde lijst en zet een streepjescode in waarvan de waarde een kolom is, zoals een artikelnummer of het 13-cijferige ISBN van een boek. Kies de kolom, kies daarna het type en bekijk het venster **Streepjescode invoegen** (wat u daar typt is alleen een voorbeeld). Het venster biedt alleen wat een veld kan bevatten: het type, de grootte, de hoogte van de balken, de cijfers en het QR-niveau. Het laat de prijs van een boek, een toevoeging, een controleteken en de heldere achtergrond weg, omdat een veld die niet kan aangeven; het ISBN van een boek is een EAN-13. In het document wordt het veld als streepjescode getekend, als voorbeeld van het type tot u samenvoegt; om het type of de weergave te wijzigen, dubbelklikt u erop of klikt u er met de rechtermuisknop op en kiest u **Streepjescode bewerken**. Bij het samenvoegen krijgt de kopie van elke persoon een streepjescode met de eigen waarde van die persoon, als afbeelding in de regel, zodat die net als elke afbeelding wordt afgedrukt en naar pdf wordt opgeslagen. De waarde is alleen gegevens: aanhalingstekens of een backslash erin veranderen niets. Is een waarde leeg, dan is er geen streepjescode. Kan een code de waarde niet bevatten (een letter in een EAN-13, of meer dan 500 tekens in Code 128), dan toont de kopie in plaats daarvan een korte melding tussen vierkante haken; de andere kopieën worden daardoor niet beïnvloed. Eén samenvoeging maakt maximaal 2.000 streepjescodes, waarbij elke waarde die niet past meetelt. Als er te veel zijn, voegt u minder personen samen. In een opgeslagen `.docx`-bestand is het veld een DISPLAYBARCODE-veld met de kolom erin, zodat het bewaard blijft wanneer u het bestand opslaat en weer opent. Een veld met een ingetypte waarde, of van een type dat JeffWrite niet tekent (UPC-E, bijvoorbeeld), blijft zoals het is. Bij e-mailsamenvoegingen wordt de waarde als tekst ingevoegd.
- **Adresblok** zet een volledig postadres in: de naam, het bedrijf, de straat en de plaats. Kies de regels die u wilt. Een regel die leeg is, wordt weggelaten. U kunt ook een land opgeven dat moet worden weggelaten, zoals uw eigen land. Met **Voorbeeld** ziet u het adres van de eerste persoon.
- **Begroetingsregel** zet een regel in zoals "Geachte dr. Fenwick,". U kiest de woorden. De eerste keuze, "Geachte dr. Fenwick,", gebruikt de aanspreektitel van de persoon. Heeft een persoon geen titel, dan gebruikt de begroeting de voor- en achternaam, zoals in "Beste Nora Pell,". Heeft een persoon geen naam, dan zegt de begroeting iets anders, zoals "Geachte heer/mevrouw,", wat u kunt wijzigen.
- **Velden koppelen** vertelt het adresblok en de begroetingsregel welke kolom welk onderdeel bevat, wanneer uw kolomnamen ongebruikelijk zijn.

## Regels

Een **regel** maakt een kopie anders voor sommige personen. Klik op **Regels** en kies er één:

- **Als…Dan…Anders**: toon de ene tekst wanneer een kolom een waarde heeft, en een andere tekst wanneer dat niet zo is. Bijvoorbeeld: als Provincie "Utrecht" is, schrijf dan "Welkom terug".
- **Record overslaan als**: laat een persoon weg wanneer een kolom voldoet aan een test die u instelt, zoals wanneer de achternaam leeg is.
- **Volgend record** en **Volgend record als**: gebruik de gegevens van de volgende persoon op dezelfde plaats. Etiketten gebruiken dit om op elk etiket een andere persoon te zetten.
- **Samenvoegrecord nr.** zet het nummer van de rij van de persoon in de lijst. **Samenvoegvolgnummer** telt de tot dan toe gemaakte kopieën.
- **Vragen** en **Invulveld**: stellen u een vraag wanneer u het samenvoegen afrondt. Vragen bewaart het antwoord onder een naam. Invulveld zet het antwoord in de tekst.
- **Bladwijzer instellen**: geeft een naam een waarde. Een kruisverwijzing naar de naam toont de waarde.

## Bekijk het resultaat

Klik op **Verzendlijsten > Voorbeeld van resultaten**. Er opent een deelvenster dat de pagina voor één persoon toont. Gebruik **Eerste record**, **Vorige record**, **Volgend record** en **Laatste record** om door de personen te gaan, of typ een nummer. **Geadresseerde zoeken** springt naar de volgende persoon die uw woorden in een gegeven bevat.

**Samenvoegvelden markeren** arceert de samenvoegvelden in uw pagina grijs, zodat u ziet waar ze staan. Andere velden, zoals paginanummers, worden niet gearceerd. De arcering is op het scherm zichtbaar en wordt nooit afgedrukt.

Uw eigen document wordt niet gewijzigd. **Op fouten controleren** meldt wanneer de lijst geen kolom heeft voor een veld, of wanneer niemand is opgenomen.

## De samenvoeging afronden

Klik op **Verzendlijsten > Voltooien en samenvoegen**:

- **Afzonderlijke documenten bewerken** maakt een nieuw document met de kopie van elke persoon. U kunt het wijzigen voordat u afdrukt.
- **Documenten afdrukken** maakt dat document en opent de pagina **Afdrukken**.
- **Opslaan als pdf** slaat alle kopieën op in één pdf-bestand.
- **E-mailberichten verzenden** maakt voor elke persoon één berichtbestand (.eml) in een map die u kiest. Kies de kolom met de e-mailadressen en typ een onderwerp. JeffWrite verstuurt ze niet. Open de bestanden in uw e-mailprogramma.
- **Elk opslaan als bestand** maakt voor elke persoon één bestand in een map die u kiest, als .docx-bestand of als pdf. Geef de bestanden een naam met kolommen tussen accolades, zoals {Achternaam}, {Voornaam}; een naam die twee keer voorkomt, krijgt een nummer. Een vak toont de voornamen en hoeveel bestanden er worden gemaakt. U wordt gevraagd voordat er meer dan 200 bestanden komen, en eenmaal als er al bestanden met dezelfde namen in de map staan. Klik op **Annuleren** om tussen de bestanden te stoppen: de bestanden die al zijn gemaakt, blijven bewaard; het venster sluiten doet hetzelfde. Een bestand dat een koppeling naar een ander bestand is, wordt vervangen door een nieuw bestand, en het bestand waar het naar verwees, wordt niet aangeraakt. De bestanden bevatten de brief van één persoon alleen: ze bevatten niet de lijst, de locatie ervan, of wie er is weggelaten. Een samenvoeging maakt maximaal 100.000 bestanden.

De personen die u in de lijst hebt uitgeschakeld, worden weggelaten.

Een berichtbestand wordt alleen gemaakt voor een persoon wiens adres één e-mailadres bevat. Bevat een adres er twee (met een komma of puntkomma ertussen), staat er een naam bij, of ontbreekt het domein, dan krijgt die persoon geen bericht, en JeffWrite meldt hoeveel dat er zijn. Een lang onderwerp wordt in stukken opgeslagen die e-mailprogramma's weer samenvoegen.

Een samenvoeging toont een voortgangsvenster, en **Annuleren** stopt het. Als een regel een vraag stelt (Vragen of Invulveld), wordt u elke verschillende vraag één keer gesteld, tot maximaal 20 vragen. Daarna gebruiken de rest de standaardantwoorden. Als u een vraag annuleert, stopt de hele samenvoeging. Een samenvoeging stopt en meldt dat, als er meer dan 10.000 pagina's zouden ontstaan, zodat een heel lang document met een heel lange lijst niet uren duurt. Voeg dan een deel van de lijst tegelijk samen.

## Enveloppen

Klik op **Verzendlijsten > Enveloppen**. Typ het bezorgadres en uw retouradres, en kies het formaat van de envelop uit de lijst. De formaten staan vermeld met hun breedte en hoogte. Klik op **Aan document toevoegen** om de envelop op een eigen pagina aan het begin van uw document te zetten, of op **Afdrukken** om hem af te drukken. De pagina is zo breed als de lange zijde van de envelop, zoals de meeste printers een envelop aannemen.

Onder de formaten geeft u aan hoe de envelop in uw printer gaat. **Invoerrand** is de rand die als eerste naar binnen gaat, **In lade plaatsen** is waar hij ligt (tegen de linkerkant, gecentreerd of tegen de rechterkant), en **Zijde** is welke kant omhoog ligt. Bij de korte rand eerst draait **Pagina rechtsom draaien** de pagina. De afbeelding naast de keuzes toont de lade van bovenaf, de envelop erin, en een pijl voor de richting waarin hij gaat. Bij het afdrukken wordt de pagina gedraaid zodat hij past: met de lange rand eerst wordt de pagina afgedrukt zoals hij ligt (op zijn kop wanneer hij met de voorkant naar beneden gaat), en met de korte rand eerst wordt hij op zijn zij afgedrukt. Waar de envelop in de lade ligt, verandert alleen de afbeelding, als herinnering: stel de geleiders van de lade zelf in. Met de voorkant naar beneden draait de pagina een halve slag extra, dus druk eerst een proefenvelop af en controleer hoe het adres eruitkomt. Uw keuze wordt onthouden voor de volgende envelop, en een envelop die aan een document is toegevoegd, behoudt die keuze in de .docx- en .odt-bestanden. Een .rtf-bestand kan dit niet bewaren: JeffWrite meldt het wanneer u er een opslaat. Het scherm Afdrukken toont de gedraaide envelop zoals hij eruit komt, en meldt wanneer de draai achterwege blijft omdat pagina's op één vel staan, op een papierformaat zijn geschaald, zijn gedraaid, of in een boekvouw staan. Exporteren naar pdf draait de envelop niet, omdat een pdf is bedoeld om op het scherm te lezen; gebruik **Afdrukken** en kies een bestand om de gedraaide pagina te krijgen. Elke envelop wordt gedraaid volgens de keuze die ervoor is gemaakt, zodat één document envelop kan bevatten die verschillend worden ingevoerd.

Om enveloppen voor een samenvoeging te maken, klikt u op **Afdrukken samenvoegen > Enveloppen**. Elke envelop heeft een adresblok.

## Etiketten

Klik op **Verzendlijsten > Etiketten**. Typ het adres en kies het vel uit de lijst. Een vel wordt benoemd naar het aantal etiketten dat het bevat en de grootte van elk etiket. Staat uw vel niet in de lijst, kies dan **Eigen vel** en typ de maten: hoeveel etiketten er naast elkaar en onder elkaar staan, hoe groot een etiket is, de ruimte boven en naast het eerste etiket, en hoe ver de etiketten van elkaar af staan.

- **Volledige pagina met hetzelfde etiket** zet hetzelfde adres op elk etiket van het vel.
- **Enkel etiket** zet het adres op één etiket, zodat u een vel dat al deels is gebruikt, kunt opmaken. Geef de rij en kolom op.

Klik op **Nieuw document** om een document te maken dat u kunt bekijken en wijzigen, of op **Afdrukken** om het af te drukken.

Om etiketten voor een samenvoeging te maken, klikt u op **Afdrukken samenvoegen > Etiketten**. Het eerste etiket heeft een adresblok, en elk ander etiket begint met een regel **Volgend record**. Wijzigt u het eerste etiket, klik dan op **Etiketten bijwerken** om de wijziging naar alle andere te kopiëren.

## Wat het bestand bewaart

De soort samenvoeging, de naam en plaats van de lijst, het onderwerp en de e-mailkolom worden bewaard in uw .docx-bestand. Welke personen u hebt uitgeschakeld, wordt ook bewaard, als korte codes van de kolom die u koos, niet als hun namen of adressen (alleen een .docx-bestand bewaart dit; **Compatibiliteit controleren** meldt dat voor de andere soorten). Uw keuzes bij Velden koppelen worden ook bewaard. Een lijst wordt elke keer opnieuw gelezen uit zijn bestand. Staat het bestand niet meer waar het stond, dan zoekt JeffWrite naast uw document en vraagt daarna dat u het kiest.

Een lijst kan in totaal tot 1.000 kolommen en 4.000.000 cellen hebben, en een samenvoeging gebruikt de eerste 100.000 personen. Heeft een bestand meer, dan gebruikt JeffWrite wat erin past en meldt dat. Rijen die leeg zijn, worden uit de lijst weggelaten.

## Zie ook

- [Velden gebruiken](fields)
- [Afdrukken](print)
- [Tabellen maken en wijzigen](tables)
