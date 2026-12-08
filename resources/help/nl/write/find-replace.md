# Zoeken en vervangen van woorden
<!-- keywords: geavanceerd zoeken, klinkt als, soundex, woordvormen, alle vormen van een woord, leestekens negeren, spaties negeren, speciaal, alineamarkering, tab, zoeken op opmaak, opmaak, vet, lettertype, stijl, jokertekens, joker, patroon, reguliere expressie, groepen, aantal overeenkomsten, alle overeenkomsten markeren, vervangen, alles vervangen, zoeken, zoek naar, woorden wijzigen, hoofdlettergevoelig, alleen hele woorden zoeken, volgende zoeken, ctrl+f, ctrl+h, bewerken, deelvenster, verborgen tekst, ongedaan maken, zoeken en vervangen, zoekopdracht, tekst zoeken -->

Gebruik Zoeken om naar woorden in uw document te springen. Gebruik Vervangen om ze te wijzigen. Beide werken in één deelvenster aan de rechterkant van het venster.

## Woorden zoeken

1. Druk op **Ctrl+F**, of klik op **Start > Bewerken > Zoeken**. Het deelvenster **Zoeken en vervangen** wordt geopend, met de cursor in **Zoeken naar**.
2. Typ de woorden die u zoekt. Druk daarna op **Enter**, of klik op **Volgende zoeken**.

JeffWrite begint waar uw cursor staat. Het selecteert de volgende plek waar het uw woorden vindt, en scrolt de pagina's zodat u die kunt zien. Die plek heet een **overeenkomst**. Klik nogmaals op **Volgende zoeken** om naar de volgende overeenkomst te gaan. Na de laatste overeenkomst gaat het terug naar het begin van het document.

Terwijl u typt, telt het deelvenster de overeenkomsten, zoals "9 overeenkomsten", en krijgt elke overeenkomst een gele band op de pagina's. De banden verschijnen ook in tabelcellen, kop- en voetteksten en voetnoten. Na **Volgende zoeken** meldt het deelvenster op welke u zich bevindt, zoals "Overeenkomst 2 van 4". De telling en de banden veranderen wanneer u op **Hoofdlettergevoelig** of **Alleen hele woorden zoeken** klikt, of wanneer u de tekst wijzigt. De banden blijven op de pagina's staan wanneer u het deelvenster sluit, en wanneer u op **Leesweergave** klikt, zodat u kunt lezen met alle overeenkomsten in beeld. Er verandert niets in het document, en de banden worden nooit afgedrukt of opgeslagen. Ze verdwijnen wanneer u het document wijzigt, wanneer u het deelvenster weer opent, of wanneer u op **Start > Bewerken > Zoekmarkeringen wissen** klikt.

## Zoeken met jokertekens

Vink **Jokertekens gebruiken** aan om naar een patroon te zoeken, en niet alleen naar woorden. Een **jokerteken** is een teken dat voor andere letters staat. Dit zijn de tekens:

- **?** staat voor één willekeurige letter. **c?t** vindt "cat" en "cot".
- **\*** staat voor een reeks letters. **c\*t** vindt "cat" en "cart".
- **<** is het begin van een woord, en **>** is het einde ervan. **<the>** vindt "the" maar niet "other".
- **[abc]** is één van die letters, **[a-c]** is elke letter van a tot c, en **[!abc]** is elke letter behalve die.
- **{2}** herhaalt de letter ervoor twee keer. **{1,3}** herhaalt die één tot drie keer.
- **@** betekent één of meer keer de letter ervoor.
- **\\** voor een teken zoekt het teken zelf. **\\?** vindt een vraagteken.
- **^p** is een alineamarkering, **^t** is een tab, **^#** is een cijfer, **^$** is een letter, en **^w** is witruimte.

Zet een deel van het patroon tussen **( )** om een **groep** te maken. In **Vervangen door** staat **\1** voor de eerste groep, **\2** voor de tweede, enzovoort tot **\9**. **^&** is alles wat is gevonden. Zoek bijvoorbeeld naar **(<[A-Z]@>), (<[A-Z]@>)** en vervang door **\2 \1** om "Smith, John" te veranderen in "John Smith". **Alleen hele woorden zoeken** is grijs zolang jokertekens aan staan, omdat **<** en **>** dat werk al doen.

Als het patroon een fout bevat, meldt het deelvenster wat er mis is.

Als uw woorden niet in het document staan, meldt het deelvenster dat, en verplaatst er niets.

U kunt in het document blijven werken terwijl het deelvenster open is. Klik op de pagina om te typen. Klik op de **X** bovenaan het deelvenster om het te sluiten.

## Zoeken met reguliere expressies

Vink **Reguliere expressies gebruiken** aan voor patronen die verder gaan dan jokertekens. Een **reguliere expressie** is een kort patroon van letters en tekens. Het wordt ingeschakeld in plaats van **Jokertekens gebruiken**: slechts één van de twee kan aan staan. Dit zijn de veelgebruikte tekens:

- **.** is één willekeurig teken, **\d** is een cijfer, **\w** is een letter, cijfer of underscore, en **\s** is een spatie of tab. **[a-c]** is elke letter van a tot c, en **[^abc]** is elk teken behalve die.
- **^** is het begin van een alinea, **$** is het einde ervan, en **\b** is de grens van een woord. **\bcat\b** vindt "cat" maar niet "category."
- **\*** betekent nul of meer keer wat ervoor staat, **+** betekent één of meer keer, en **?** betekent nul of één keer. **{2}** betekent precies twee keer, en **{2,5}** betekent twee tot vijf keer; een aantal kan oplopen tot 200. Zet **?** achter een herhaling, zoals in **.+?**, om de kortst mogelijke reeks te vinden die past.
- **|** betekent "of": **cat|dog** vindt een van beide woorden.
- **( )** maakt een **groep**. Gebruik **(?: )** voor een groep die u niet nodig hebt in **Vervangen door**.
- **\\** voor een teken zoekt het teken zelf: **\.** vindt een punt. **\t** is een tab.

**Hoofdlettergevoelig** werkt zoals bij woorden. Letters met accenten en letters uit andere alfabetten tellen als letters.

Een patroon wordt per alinea doorzocht, zodat **^** en **$** het begin en het einde van elke alinea betekenen. Wilt u zoeken over het einde van een alinea heen, zet dan **\n** (een alineamarkering) in het patroon: **home\.\nLee** vindt "home." aan het einde van de ene alinea en "Lee" aan het begin van de volgende.

In **Vervangen door** staat **$1** of **\1** voor de eerste groep, **$2** of **\2** voor de tweede, enzovoort tot negen groepen. **$0** of **\0** is alles wat is gevonden. **$$** is een dollarteken, **\\** is een backslash, en **\t** is een tab. Zoek bijvoorbeeld naar **(\w+), (\w+)** en vervang door **$2 $1** om "Smith, John" te veranderen in "John Smith."

**Alles vervangen** wijzigt elke overeenkomst in de tekst, kopteksten, voetteksten, notities en tekstvakken in één stap, zodat één **Ongedaan maken** ze allemaal terugzet. Met **Wijzigingen bijhouden** aan wordt elke wijziging bijgehouden, net als bij woorden. Verborgen tekst blijft ongemoeid.

Als het patroon een fout bevat, meldt het deelvenster bij welk teken. Een patroon kan ook helemaal geen tekens vinden, zoals **^** (het begin van een alinea) of **$** (het einde): **Vervangen door** zet de woorden dan op die plek, zodat **^** met **> ** die tekens voor elke alinea plaatst. Een patroon dat op uw tekst veel te lang zou duren, zoals **(a+)+$** op een lange regel met a's, wordt door JeffWrite gestopt, en het meldt dat; er wordt niets gewijzigd. Een lange zoekactie toont een vak **Bezig met zoeken** met een knop **Annuleren**; annuleren laat uw document zoals het was, en u kunt pas in het document typen als het zoeken klaar is. Patronen die vooruit of achteruit kijken zonder op te gebruiken wat ze controleren, zoals **x(?=\d)**, en patronen in de uitgebreide modus, zoals **(?x)**, worden niet ondersteund; JeffWrite meldt dat. Een zeer lange alinea wordt in stukken doorzocht, en elke overeenkomst is dezelfde die een zoekactie over de hele alinea zou vinden. Een patroon dat een zeer lang stuk van een zeer lange alinea (tienduizenden tekens) overeenkomt, kan worden gestopt met de melding "Er is te veel werk nodig", en een enkele overeenkomst van meer dan 200.000 tekens wordt niet vervangen: JeffWrite stopt, zegt dat, en wijzigt niets.

## Geavanceerd zoeken

Deze keuzes staan in het deelvenster onder **Reguliere expressies gebruiken**. Elk van deze keuzes verandert hoe JeffWrite de woorden in **Zoeken naar** leest.

- **Klinkt als** vindt woorden die op dezelfde manier worden uitgesproken als uw woord. Het geeft elk woord een code op basis van de klanken, en vindt de woorden met dezelfde code. Typ **Smith**, dan vindt het ook "Smyth".
- **Alle woordvormen zoeken** vindt elke vorm van het woord. Typ **lopen**, dan vindt het ook "loop," "liep" en "gelopen". Het werkt op hele woorden. Als u twee woorden typt, zoals **grote hond**, vindt het ze naast elkaar, in elke van hun vormen.
- **Leestekens negeren** slaat tekens over zoals koppeltekens en punten tussen de letters. Typ **email**, dan vindt het ook "e-mail".
- **Witruimtetekens negeren** slaat spaties en tabs tussen de letters over. Typ **e mail**, dan vindt het "email".

Slechts één van **Klinkt als**, **Alle woordvormen zoeken**, **Jokertekens gebruiken** en **Reguliere expressies gebruiken** kan tegelijk aan staan. **Klinkt als** en **Alle woordvormen zoeken** vinden altijd hele woorden, dus **Alleen hele woorden zoeken** en **Hoofdlettergevoelig** zijn grijs.

### Speciaal

Klik op **Speciaal** om een code in **Zoeken naar** te zetten: **Alineamarkering** (^p), **Tabteken** (^t), **Willekeurig cijfer** (^#), **Willekeurige letter** (^$), **Witruimte** (^w), **Sectie-einde** (^b), **Veld** (^d), **Voetnootmarkering** (^f), **Eindnootmarkering** (^e) of **Invoegteken** (^^). De codes werken zonder **Jokertekens gebruiken**. Een **sectie-einde** is de markering die een sectie beëindigt. Een **veld** is een stuk tekst dat het programma berekent, zoals een paginanummer of een datum, en **^d** vindt waar elk veld begint. De notemarkeringen zijn de kleine cijfers in de tekst die naar een voetnoot of eindnoot verwijzen. Deze vier worden gevonden, maar **Vervangen** en **Alles vervangen** laten ze met rust, omdat het wijzigen ervan verliest waar ze voor staan. De overige tekens in de lijst, zoals **?** en **\***, zijn dan gewoon die tekens.

### Opmaak

Klik op **Opmaak** om alleen tekst te vinden die een bepaalde vorm heeft: **Vet**, **Cursief**, **Onderstrepen**, **Doorhalen**, **Gemarkeerd**, een **lettertype** of een alineastijl. Het deelvenster toont de opmaak die u onder de knoppen hebt gekozen. Kies **Geen opmaak** om die te wissen.

U kunt **Zoeken naar** leeg laten. Dan is elke reeks tekst met die opmaak een overeenkomst. Met woorden in **Zoeken naar** worden alleen de woorden met die opmaak gevonden. **Alles vervangen** wijzigt alleen die woorden.

## De zoekopdracht verfijnen

- **Hoofdlettergevoelig** vindt alleen woorden met dezelfde hoofdletters. Met deze optie aan vindt "Plan" niet "plan".
- **Alleen hele woorden zoeken** slaat langere woorden over die uw woord bevatten. Met deze optie aan vindt "plan" niet "planeet".
- **Zoeken** bepaalt welke kant **Volgende zoeken** op gaat vanaf de cursor. **Omlaag** gaat naar het einde van het document, en **Omhoog** gaat naar het begin. Elk stopt daar en meldt dat. **Alles** gaat door naar het andere eind en is de gebruikelijke keuze. **Alles vervangen** wijzigt altijd het hele document.

## Woorden vervangen

1. Druk op **Ctrl+H**, of klik op **Start > Bewerken > Vervangen**. De cursor gaat naar **Vervangen door**.
2. Typ de nieuwe woorden in **Vervangen door**. Om de gevonden woorden te verwijderen, laat u het veld leeg.
3. Typ de oude woorden in **Zoeken naar**.
4. Klik op **Vervangen** om de eerste overeenkomst te zien. Klik nogmaals op **Vervangen** om die te wijzigen. JeffWrite gaat dan naar de volgende overeenkomst. Elke wijziging is één stap, dus **Ongedaan maken** (Ctrl+Z) neemt er één tegelijk terug.
5. Klik op **Alles vervangen** om elke overeenkomst in één keer te wijzigen. Het deelvenster meldt hoeveel er zijn gewijzigd. **Alles vervangen** wijzigt ook de woorden in tekstvakken en vormen, en is één stap, dus één **Ongedaan maken** zet alle woorden terug. Wanneer **Wijzigingen bijhouden** aan staat, wordt elke vervanging als gewijzigd bijgehouden, in de tekst en in de vakken. Een vak dat te groot is om te wijzigen, wordt in het bericht meegeteld. **Alles vervangen** wijzigt ook de tekstvakken in kopteksten en voetteksten, maar niet gegroepeerde vormen, aan elkaar gekoppelde vakken, of de woorden van een tabel in een vak. **Volgende zoeken**, **Vorige zoeken** (een zoekactie omhoog) en **Vervangen** stoppen ook bij een overeenkomst in een tekstvak of vorm: de pagina scrolt ernaartoe, het vak wordt geopend voor invoer, en de woorden worden geselecteerd. Ze gaan eerst door de tekst, daarna door elke kop- en voettekst en elke notitie (de eigen vakken van een kop- of voettekst komen direct na de woorden, en het vak wordt op de pagina geselecteerd, omdat de woorden daar niet voor invoer kunnen worden geopend), daarna door de vakken in de volgorde waarin ze in de tekst staan. De telling in het deelvenster omvat de vakken. Woorden die u typt in een geopend vak worden meteen gevonden. Gegroepeerde vormen, aan elkaar gekoppelde vakken en de woorden van een tabel in een vak worden niet doorzocht, en het deelvenster meldt dat onder de telling. Een document dat alleen-lezen is geopend, selecteert het vak zonder het te openen, en **Vervangen** en **Alles vervangen** melden waarom er niets is gewijzigd. Er worden maximaal 5.000 vakken doorzocht, en het deelvenster meldt dat wanneer er meer zijn.

De nieuwe woorden krijgen de opmaak van de eerste letter van de woorden die ze vervangen. Als u een vet woord vervangt, is het nieuwe woord ook vet.

Om bijvoorbeeld "color" overal in "colour" te veranderen: typ **color** in **Zoeken naar**, typ **colour** in **Vervangen door**, en klik op **Alles vervangen**.

## Wat de zoekactie doorzoekt

- Het doorzoekt de tekst van het document, ook de tekst in tabellen. Een bladwijzer in het midden van sommige woorden, die sommige bestanden hebben, verhindert niet dat die woorden worden gevonden. **Vervangen** en **Alles vervangen** behouden de bladwijzer.
- **Volgende zoeken** kijkt eerst in de tekst. Daarna gaat het verder met de kopteksten, dan de voetteksten, dan de voetnoten, en daarna weer terug naar het begin van de tekst. Wanneer een overeenkomst in een van die onderdelen staat, opent JeffWrite dat voor bewerking en selecteert de overeenkomst. Het deelvenster meldt waar het is, zoals "Gevonden in de koptekst van pagina 3." **Vervangen** wisselt de overeenkomst waarop u staat, in de tekst of in een kop-, voettekst of voetnoot. **Alles vervangen** wijzigt elke overeenkomst in al deze onderdelen, en één **Ongedaan maken** brengt ze allemaal terug. De eindnoten maken deel uit van de tekst, dus ze worden daarmee doorzocht. Zie [Koptekst en voettekst](headers-footers).
- Het slaat tekst over die is ingesteld op **Verborgen**, omdat die tekst niet wordt getoond. Zie [Tekstopmaak wijzigen](font).

## Zie ook

- [Tekstopmaak wijzigen](font)
- [JeffWrite met het toetsenbord gebruiken](keyboard)
