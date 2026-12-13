# Beveiliging: wat een bestand naar buiten mag zoeken

<!-- keywords: vertrouwenscentrum, beveiliging, macro's, gekoppelde bestanden, koppelingen, gekoppelde afbeeldingen, gekoppelde media, internet, gedownload, alleen-lezen, beveiligd, externe koppelingen, programma's, veilig -->

Een bestand kan naar andere dingen verwijzen: bestanden, webpagina's, video's en zelfs programma's. Op de pagina **Beveiliging** bepaalt u wat JeffCrunch daarmee doet. Klik op **Bestand > Opties** en daarna op het tabblad **Beveiliging**. Klik op **OK** om uw wijzigingen te bewaren, of op **Annuleren** om ze weg te gooien.

Deze keuzes gelden voor alle JeffOffice-apps: wijzigt u er één in één app, dan wijzigt die in alle apps. Een rij voor iets wat een app niet heeft, staat op **Dit is niet van toepassing** en is grijs.

## Macro's

Macro's zijn kleine programma's die in een bestand zijn opgeslagen. JeffCrunch bewaart ze in het bestand, dus ze blijven bestaan wanneer u opslaat, en JeffCrunch **voert ze nooit uit**. Er is geen instelling die ze uitvoert.

## Gekoppelde bestanden en werkmapkoppelingen

Dit gaat over de andere bestanden die een werkmap leest, zoals de werkmappen waaruit hij getallen haalt, de **koppelingen** genoemd, de bestanden die zijn query's lezen en de bestanden waarop zijn draaitabellen zijn gebaseerd. De keuze bepaalt wat JeffCrunch doet wanneer het een werkmap opent die sommige van die bestanden leest, en wanneer u op **Vernieuwen** of **Alles vernieuwen** klikt bij zijn query's en draaitabellen.

- **Eerst vragen** is de gebruikelijke keuze. Voordat JeffCrunch een van die bestanden leest, toont het het volledige pad van het bestand en vraagt het om toestemming. Klik alleen op **Bestand lezen** als u de herkomst van de werkmap vertrouwt. **Niet lezen**, de standaardknop, leest niets en laat de werkmap zoals hij was. Deze keuze vraagt elke keer wanneer u een werkmap opent, en daarna één keer voor elk bestand. Nadat u voor een bestand op **Bestand lezen** hebt geklikt, vraagt JeffCrunch in hetzelfde venster niet opnieuw naar dat bestand, tot u het venster sluit.
- **Bijwerken** leest een bestand zonder te vragen, alleen als u al ja hebt gezegd tegen het lezen van dat bestand door diezelfde werkmap. Voor elk ander bestand, ook een bestand dat genoemd wordt in een werkmap die iemand net naar u heeft gestuurd, vraagt het nog steeds eerst, op dezelfde manier.
- **Nooit bijwerken** leest niets wanneer een werkmap opent, en toont geen vraag. De getallen die het bestand heeft opgeslagen blijven staan. Wanneer u zelf op **Vernieuwen** klikt, is dat een verzoek, dus dan toont JeffCrunch wel de vraag. Nadat u op **Bestand lezen** hebt geklikt, vraagt het in hetzelfde venster niet opnieuw naar datzelfde bestand.

## Wat wordt onthouden

Wanneer u op **Bestand lezen** of **Bestanden lezen** klikt, onthoudt JeffCrunch dat paar: deze werkmap en dat bestand, elk met het volledige pad. Alleen het paar wordt onthouden. Als de werkmap wordt verplaatst of hernoemd, of wordt bewerkt zodat hij een ander bestand leest, of als het bestand wordt vervangen door een snelkoppeling naar een ander bestand, vraagt JeffCrunch opnieuw. Een werkmap die u nog nooit hebt opgeslagen, heeft geen pad, dus over zo'n werkmap wordt na het sluiten niets onthouden. JeffCrunch leest precies het bestand dat in het vak stond: wordt dat bestand terwijl het vak open is vervangen door een snelkoppeling of door een andere locatie, dan leest het niets en meldt het dat het bestand is gewijzigd.

De paren worden alleen bewaard in uw eigen instellingen op deze computer, nooit in een werkmap. Daardoor kan een werkmap er geen toevoegen, en krijgt niemand die een werkmap van u ontvangt ze mee. De instellingen bewaren een versleutelde vorm van elk pad, niet het pad zelf. Er worden maximaal 2.000 paren bewaard; zijn het er meer, dan wordt het paar dat het langst geleden is gebruikt als eerste vergeten.

**Opties > Beveiliging** toont hoeveel paren er worden onthouden (**Onthouden goedkeuringen**). Klik op **Alles vergeten** om ze allemaal in één keer te vergeten. Er wordt geen werkmap gewijzigd, en elke werkmap vraagt de volgende keer opnieuw.

Een werkmap die in zijn eigen **Opstartvraag** (**Gegevens > Koppelingen bewerken**) op "nooit" is ingesteld, wordt altijd met rust gelaten. Een werkmap op een andere computer wordt nooit gelezen wanneer een bestand wordt geopend, wat u ook kiest. U kunt zelf op elk moment **Waarden bijwerken** gebruiken in **Koppelingen bewerken**. Een werkmap die is geopend vanuit een kopie die JeffCrunch na een vastloper heeft bewaard, wordt op dezelfde manier behandeld: hij vraagt over geen enkel bestand en leest er geen wanneer hij opent.

## Gekoppelde video's en geluiden

Dit is niet van toepassing in JeffCrunch: het heeft geen gekoppelde video's of geluiden om af te spelen. De rij is grijs.

## Bestanden van internet of van andere computers

Een bestand dat u hebt gedownload, of dat op een andere computer in uw netwerk staat, is misschien niet veilig. Deze keuze bepaalt hoe JeffCrunch het opent.

- **Eerst als alleen-lezen openen** is de gebruikelijke keuze. Het bestand wordt geopend zodat u het kunt lezen, maar u kunt het niet wijzigen. Een balk onder het bestand laat dat zien. Klik op de balk op **Bewerken inschakelen** om alleen dat bestand te kunnen wijzigen (tot u het programma sluit). Wanneer u het daarna op dezelfde plek opslaat, wordt de downloadmarkering van het bestand verwijderd. Of gebruik **Opslaan als** om een kopie te maken, of zet deze instelling op de volgende keuze. Een gewoon tekstbestand (een **.csv-**, **.tsv-** of **.txt-**bestand dat tekst bevat) is de uitzondering: het wordt klaar voor wijzigingen geopend, omdat niets erin naar buiten kan reiken buiten het bestand. De cellen blijven tekst, tenzij u het vinkje **Formules importeren** aanzet wanneer u het opent. Met dat vinkje kan een formule een koppeling maken die pas opent wanneer u erop klikt, dus dan wordt het bestand alleen-lezen geopend. Een werkmap die alleen zo'n naam heeft, en elk bestand dat niet als tekst wordt gelezen, wordt nog steeds alleen-lezen geopend.
- **Normaal openen** opent elk bestand op dezelfde manier.

Een bestand dat u opent met **Kopie openen**, **Openen en herstellen** of **Alleen-lezen openen** vanuit het scherm **Bestand**, wordt op die manier geopend, wat deze instelling ook zegt.

## Koppelingen die een programma starten

Een koppeling die een programma of een script zou starten (een bestand dat eindigt op .exe, .bat, .sh, enzovoort) wordt **altijd geweigerd**. JeffCrunch laat u dat weten, en er wordt niets uitgevoerd. Een koppeling naar een bestand op een andere computer wordt nooit gevolgd zonder dat JeffCrunch u eerst vraagt. Geen enkele instelling verandert dit.

## Zie ook

- [Instellingen van JeffCrunch wijzigen](options)
- [Notities en koppelingen](notes-links)
