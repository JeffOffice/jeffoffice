# Opzoek- en verwijzingsfuncties
<!-- keywords: functies, ADRES, AANTAL.GEBIEDEN, KOLOM, KOLOMMEN, FILTER, FORMULETEKST, DRAAITABELGEGEVENS, HLOOKUP, HYPERLINK, INDEX, INDIRECT, ZOEKEN, VERGELIJKEN, VERSCHUIVING, RIJ, RIJEN, SORTEREN, SORTEREN.OP, TRANSPONEREN, UNIEK, VERT.ZOEKEN, XZOEKEN, XVERGELIJKEN, verwijzing, opzoeken, koppeling -->

Dit zijn de opzoek- en verwijzingsfuncties die JeffCrunch kan berekenen. Elke functie laat zien hoe ze wordt geschreven, wat ze doet en wat elk van haar argumenten is. Een argument tussen haakjes is optioneel, en "..." betekent dat u zoveel extra argumenten van het laatste soort kunt opgeven als nodig is. Om een functie uit te proberen, zie [Een functie kiezen](insert-function). Terwijl u een functie in een cel typt, toont een klein tipje onder de cel de argumenten ervan. Als u op de naam van de functie in het tipje klikt, opent zich het onderdeel hier.

## ADRES

`ADRES(rijnummer, kolomnummer, [abs_getal], [a1], [bladtekst])`

Schrijft het adres van een cel als tekst, op basis van het rij- en kolomnummer.

- `rijnummer`: Het nummer van de rij in het blok, waarbij de eerste rij als 1 telt.
- `kolomnummer`: Het nummer van de kolom in het blok, waarbij de eerste kolom als 1 telt.
- `abs_getal` (optioneel): Hoeveel van het adres vastgezet is: 1 alles, 2 alleen de rij, 3 alleen de kolom, 4 niets.
- `a1` (optioneel): Waar of weggelaten om het adres te lezen als kolomletter en rijnummer; onwaar om het te lezen als rij- en kolomnummers.
- `bladtekst` (optioneel): De naam van het blad dat voor het adres wordt geplaatst.

## AANTAL.GEBIEDEN

`AANTAL.GEBIEDEN(verwijzing)`

Geeft het aantal afzonderlijke celbereiken in een verwijzing.

- `verwijzing`: Een cel of een celbereik.

## KOLOM

`KOLOM([verwijzing])`

Geeft het kolomnummer van een cel.

- `verwijzing` (optioneel): Een cel of een celbereik.

## KOLOMMEN

`KOLOMMEN(matrix)`

Telt de kolommen in een celbereik.

- `matrix`: Een celbereik, of een lijst met waarden tussen accolades.

## FILTER

`FILTER(matrix, opnemen, [als_leeg])`

Geeft de rijen of kolommen van een blok die aan een test voldoen.

- `matrix`: Een celbereik, of een lijst met waarden tussen accolades.
- `opnemen`: Een kolom of rij met waar- en onwaarwaarden, één voor elke rij of kolom van het blok: waar houdt die rij of kolom.
- `als_leeg` (optioneel): Wat wordt gegeven wanneer geen enkele rij of kolom voldoet (de fout #CALC! als dit wordt weggelaten).

## FORMULETEKST

`FORMULETEKST(verwijzing)`

Geeft de formule van een cel als tekst.

- `verwijzing`: Een cel of een celbereik.

## DRAAITABELGEGEVENS

`DRAAITABELGEGEVENS(gegevensveld, draaitabel, [veld1], [item1], ...)`

Geeft de waarde die een draaitabel toont voor een waarde en de items van haar rijen en kolommen. Een cel van de tabel is het tweede argument; de genoemde velden moeten de eerste velden van de rijen of van de kolommen zijn.

- `gegevensveld`: De naam van de waarde die u wilt ophalen, tussen aanhalingstekens, zoals de draaitabel die toont ("Som van Bedrag").
- `draaitabel`: Een willekeurige cel van de draaitabel.
- `veld1` (optioneel): De naam van een veld van de rijen of van de kolommen, tussen aanhalingstekens (kan samen met het item worden weggelaten).
- `item1` (optioneel): Het item van dat veld waarvoor de waarde wordt gegeven, tussen aanhalingstekens.
- `...`: Zoveel extra argumenten als nodig zijn, van dezelfde soort als het argument ervoor.

## HLOOKUP

`HLOOKUP(opzoekwaarde, tabelmatrix, rijindex_getal, [benaderen])`

Zoekt een waarde in de eerste rij van een tabel en geeft een waarde uit dezelfde kolom.

- `opzoekwaarde`: De waarde waarnaar wordt gezocht.
- `tabelmatrix`: Het celbereik waarin wordt gezocht; de waarde waarnaar wordt gezocht moet in de eerste rij staan.
- `rijindex_getal`: Het nummer van de rij van de tabel waaruit een waarde wordt gegeven, waarbij de eerste rij als 1 telt.
- `benaderen` (optioneel): Onwaar zoekt naar een exacte overeenkomst; waar of weggelaten zoekt naar de dichtstbijzijnde kleinere waarde (de eerste rij moet oplopend gesorteerd zijn).

## HYPERLINK

`HYPERLINK(linklocatie, [vriendelijke_naam])`

Maakt een cel die een koppeling opent wanneer erop wordt geklikt.

Houd **Ctrl** ingedrukt en klik op de cel om de koppeling te volgen, of selecteer de cel en gebruik **Koppeling openen**. Dit werkt wanneer het adres in de formule tussen aanhalingstekens is getypt, zoals in `HYPERLINK("https://example.org", "Ga")`. Een adres dat uit andere cellen wordt berekend, wordt getoond maar niet gevolgd.

- `linklocatie`: Waar de koppeling naartoe gaat: een webadres, een bestand of een plaats in deze werkmap.
- `vriendelijke_naam` (optioneel): De tekst die in de cel wordt getoond (de koppeling zelf als dit wordt weggelaten).

## INDEX

`INDEX(matrix, rijnummer, [kolomnummer], [gebiednummer])`

Geeft de waarde op een rij en kolom van een celbereik.

- `matrix`: Een celbereik, of een lijst met waarden tussen accolades.
- `rijnummer`: Het nummer van de rij in het blok, waarbij de eerste rij als 1 telt.
- `kolomnummer` (optioneel): Het nummer van de kolom in het blok, waarbij de eerste kolom als 1 telt.
- `gebiednummer` (optioneel): Welk bereik wordt gebruikt wanneer het eerste argument er meerdere noemt (1 voor het eerste).

## INDIRECT

`INDIRECT(verwijzingstekst, [a1])`

Geeft de cel waarnaar een als tekst geschreven adres verwijst.

- `verwijzingstekst`: Een adres als tekst, zoals "B5".
- `a1` (optioneel): Waar of weggelaten om het adres te lezen als kolomletter en rijnummer; onwaar om het te lezen als rij- en kolomnummers.

## ZOEKEN

`ZOEKEN(opzoekwaarde, opzoekvector, [resultaatvector])`

Zoekt een waarde in één rij of kolom en geeft de waarde op dezelfde plaats in een andere.

- `opzoekwaarde`: De waarde waarnaar wordt gezocht.
- `opzoekvector`: De ene rij of de ene kolom met cellen waarin wordt gezocht.
- `resultaatvector` (optioneel): De ene rij of de ene kolom met cellen waaruit het resultaat wordt gegeven.

## VERGELIJKEN

`VERGELIJKEN(opzoekwaarde, zoekmatrix, [overeenkomsttype])`

Geeft de plaats van een waarde in een lijst.

- `opzoekwaarde`: De waarde waarnaar wordt gezocht.
- `zoekmatrix`: Het celbereik, één rij of één kolom, waarin wordt gezocht.
- `overeenkomsttype` (optioneel): 1 of weggelaten zoekt de grootste waarde die niet boven de opzoekwaarde ligt (de lijst moet oplopend gesorteerd zijn); 0 zoekt een exacte overeenkomst; -1 zoekt de kleinste waarde die niet onder de opzoekwaarde ligt (de lijst moet aflopend gesorteerd zijn).

## VERSCHUIVING

`VERSCHUIVING(verwijzing, rijen, kolommen, [hoogte], [breedte])`

Geeft de cellen die een opgegeven aantal rijen en kolommen verwijderd zijn van een startcel.

- `verwijzing`: Een cel of een celbereik.
- `rijen`: Hoeveel rijen moet worden verplaatst: positief omlaag, negatief omhoog.
- `kolommen`: Hoeveel kolommen moet worden verplaatst: positief naar rechts, negatief naar links.
- `hoogte` (optioneel): Hoeveel rijen hoog het resultaat is.
- `breedte` (optioneel): Hoeveel kolommen breed het resultaat is.

## RIJ

`RIJ([verwijzing])`

Geeft het rijnummer van een cel.

- `verwijzing` (optioneel): Een cel of een celbereik.

## RIJEN

`RIJEN(matrix)`

Telt de rijen in een celbereik.

- `matrix`: Een celbereik, of een lijst met waarden tussen accolades.

## SORTEREN

`SORTEREN(matrix, [sorteerindex], [sorteervolgorde], [op_kolom])`

Geeft een blok met zijn rijen of kolommen in volgorde gezet.

- `matrix`: Een celbereik, of een lijst met waarden tussen accolades.
- `sorteerindex` (optioneel): Het nummer van de kolom (of rij) waarop wordt gesorteerd (1 als dit wordt weggelaten).
- `sorteervolgorde` (optioneel): 1 of weggelaten voor oplopend; -1 voor aflopend.
- `op_kolom` (optioneel): Waar om op kolommen te werken; onwaar of weggelaten om op rijen te werken.

## SORTEREN.OP

`SORTEREN.OP(matrix, op_matrix1, [sorteervolgorde1], ...)`

Geeft een blok in de volgorde van een of meer andere blokken.

- `matrix`: Een celbereik, of een lijst met waarden tussen accolades.
- `op_matrix1`: Het celbereik waarnaar het eerste bereik wordt gesorteerd; even lang als het eerste bereik.
- `sorteervolgorde1` (optioneel): 1 of weggelaten voor oplopend; -1 voor aflopend.
- `...`: Zoveel extra argumenten als nodig zijn, van dezelfde soort als het argument ervoor.

## TRANSPONEREN

`TRANSPONEREN(matrix)`

Maakt van rijen kolommen en van kolommen rijen.

- `matrix`: Een celbereik, of een lijst met waarden tussen accolades.

## UNIEK

`UNIEK(matrix, [op_kolom], [precies_eenmaal])`

Geeft de verschillende rijen of kolommen van een blok.

- `matrix`: Een celbereik, of een lijst met waarden tussen accolades.
- `op_kolom` (optioneel): Waar om op kolommen te werken; onwaar of weggelaten om op rijen te werken.
- `precies_eenmaal` (optioneel): Waar om alleen de items te geven die één keer voorkomen; onwaar of weggelaten om elk verschillend item te geven.

## VERT.ZOEKEN

`VERT.ZOEKEN(opzoekwaarde, tabelmatrix, kolomindex_getal, [benaderen])`

Zoekt een waarde in de eerste kolom van een tabel en geeft een waarde uit dezelfde rij.

- `opzoekwaarde`: De waarde waarnaar wordt gezocht.
- `tabelmatrix`: Het celbereik waarin wordt gezocht; de waarde waarnaar wordt gezocht moet in de eerste kolom staan.
- `kolomindex_getal`: Het nummer van de kolom van de tabel waaruit een waarde wordt gegeven, waarbij de eerste kolom als 1 telt.
- `benaderen` (optioneel): Onwaar zoekt naar een exacte overeenkomst; waar of weggelaten zoekt naar de dichtstbijzijnde kleinere waarde (de eerste kolom moet oplopend gesorteerd zijn).

## XZOEKEN

`XZOEKEN(opzoekwaarde, zoekmatrix, retourmatrix, [als_niet_gevonden], [overeenkomsttype], [zoekmodus])`

Zoekt een waarde op in een lijst en geeft het bijbehorende item van een andere lijst.

- `opzoekwaarde`: De waarde waarnaar wordt gezocht.
- `zoekmatrix`: Het celbereik, één rij of één kolom, waarin wordt gezocht.
- `retourmatrix`: Het celbereik waaruit de overeenkomst wordt gegeven.
- `als_niet_gevonden` (optioneel): Wat wordt gegeven wanneer er geen overeenkomst is (de fout #N/B als dit wordt weggelaten).
- `overeenkomsttype` (optioneel): 0 of weggelaten voor een exacte overeenkomst, -1 voor de volgende kleinere, 1 voor de volgende grotere, 2 om jokertekens te gebruiken.
- `zoekmodus` (optioneel): 1 of weggelaten om vanaf het eerste te zoeken, -1 vanaf het laatste, 2 of -2 voor een binaire zoekactie op een gesorteerde lijst.

## XVERGELIJKEN

`XVERGELIJKEN(opzoekwaarde, zoekmatrix, [overeenkomsttype], [zoekmodus])`

Geeft de plaats van een waarde in een lijst, met keuzes voor hoe wordt vergeleken en in welke richting wordt gezocht.

- `opzoekwaarde`: De waarde waarnaar wordt gezocht.
- `zoekmatrix`: Het celbereik, één rij of één kolom, waarin wordt gezocht.
- `overeenkomsttype` (optioneel): 0 of weggelaten voor een exacte overeenkomst, -1 voor de volgende kleinere, 1 voor de volgende grotere, 2 om jokertekens te gebruiken.
- `zoekmodus` (optioneel): 1 of weggelaten om vanaf het eerste te zoeken, -1 vanaf het laatste, 2 of -2 voor een binaire zoekactie op een gesorteerde lijst.
