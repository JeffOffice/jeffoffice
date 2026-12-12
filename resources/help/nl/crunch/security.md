# Beveiliging: waar een bestand naartoe mag verwijzen
<!-- keywords: vertrouwenscentrum, beveiliging, macro's, gekoppelde bestanden, koppelingen, gekoppelde afbeeldingen, gekoppelde media, internet, gedownload, alleen-lezen, beveiligd, externe koppelingen, programma's, veilig -->

Een bestand kan naar andere dingen verwijzen: bestanden, webpagina's, video's en zelfs programma's. Op de pagina **Beveiliging** bepaalt u wat JeffCrunch daarmee doet. Klik op **Bestand > Opties** en daarna op het tabblad **Beveiliging**. Klik op **OK** om uw wijzigingen te bewaren, of op **Annuleren** om ze weg te gooien.

Deze keuzes gelden voor alle JeffOffice-apps: wijzigt u er een in één app, dan verandert die in alle apps. Een rij voor iets wat een app niet heeft, zegt **Dit is niet van toepassing** en is grijs weergegeven.

## Macro's

Macro's zijn kleine programma's die in een bestand zijn opgeslagen. JeffCrunch bewaart ze in het bestand, dus ze blijven er staan wanneer u opslaat, en JeffCrunch **voert ze nooit uit**. Er is geen instelling die ze uitvoert.

## Gekoppelde bestanden en werkmapkoppelingen

Dit gaat over de andere bestanden die een werkmap leest, zoals de werkmappen waaruit hij getallen haalt (**koppelingen** genoemd), de bestanden die zijn query's lezen, en de bestanden waarop zijn draaitabellen zijn gebaseerd. De keuze bepaalt wat JeffCrunch doet wanneer het een werkmap opent die sommige daarvan leest, en wanneer u op **Vernieuwen** of **Alles vernieuwen** klikt bij zijn query's en draaitabellen.

- **Eerst vragen** is de gebruikelijke keuze. Voordat JeffCrunch een van die bestanden leest, toont het het volledige pad van het bestand en vraagt het of het mag. Klik alleen op **Bestand lezen** als u de herkomst van de werkmap vertrouwt. **Niet lezen**, de standaardknop, leest niets en laat de werkmap ongewijzigd. Deze keuze vraagt elke keer dat u een werkmap opent, en daarna eenmaal per bestand. Nadat u voor een bestand op **Bestand lezen** hebt geklikt, vraagt JeffCrunch in hetzelfde venster niet opnieuw naar datzelfde bestand, totdat u het venster sluit.
- **Bijwerken** leest een bestand zonder te vragen alleen als u al hebt toegestaan dat diezelfde werkmap dat bestand leest. Voor elk ander bestand, ook een bestand dat in een werkmap staat die u zojuist hebt ontvangen, vraagt het eerst op dezelfde manier.
- **Nooit bijwerken** leest niets wanneer een werkmap opent en toont geen vraag. De getallen die het bestand heeft opgeslagen, blijven staan. Wanneer u zelf op **Vernieuwen** klikt, is dat een verzoek, dus dan toont JeffCrunch de vraag wel. Nadat u op **Bestand lezen** hebt geklikt, vraagt het in hetzelfde venster niet opnieuw naar datzelfde bestand.

## Wat er wordt onthouden

Wanneer u op **Bestand lezen** of **Bestanden lezen** klikt, onthoudt JeffCrunch dat paar: deze werkmap en dat bestand, elk met het volledige pad. Alleen het paar wordt onthouden. Als de werkmap wordt verplaatst of hernoemd, wordt bewerkt zodat hij een ander bestand leest, of het bestand wordt vervangen door een snelkoppeling naar een ander bestand, dan vraagt JeffCrunch opnieuw. Een werkmap die u nog nooit hebt opgeslagen, heeft geen pad, dus over zo'n werkmap wordt na het sluiten niets onthouden. JeffCrunch leest precies het bestand dat in het vak werd getoond: wordt dat bestand terwijl het vak open staat vervangen door een snelkoppeling of door een andere locatie, dan leest het niets en meldt het dat het bestand is gewijzigd.

De paren worden alleen bewaard in uw eigen instellingen op deze computer, nooit in een werkmap, dus een werkmap kan er geen toevoegen, en wie een werkmap van u krijgt, krijgt ze niet mee. De instellingen bewaren een versleutelde vorm van elk pad, niet het pad zelf. Er worden maximaal 2.000 paren bewaard; zijn er meer, dan wordt het paar dat het langst geleden is gebruikt, als eerste vergeten.

**Opties > Beveiliging** toont hoeveel paren er worden onthouden (**Onthouden goedkeuringen**). Klik op **Alles vergeten** om ze in één keer allemaal te vergeten. Er wordt geen werkmap gewijzigd, en elke werkmap vraagt de volgende keer opnieuw.

Een werkmap die in zijn eigen **Opstartvraag** op "nooit" staat (**Gegevens > Koppelingen bewerken**), wordt altijd met rust gelaten. Een werkmap op een andere computer wordt bij het openen van een bestand nooit gelezen, wat u ook kiest. U kunt zelf op elk moment **Waarden bijwerken** gebruiken in **Koppelingen bewerken**. Een werkmap die is geopend vanuit een kopie die JeffCrunch na een vastlopen heeft bewaard, wordt op dezelfde manier behandeld: hij vraagt over geen enkel bestand en leest er bij het openen geen.

## Gekoppelde video's en geluiden

Dit is niet van toepassing in JeffCrunch: het heeft geen gekoppelde video's of geluiden om af te spelen. De rij is grijs weergegeven.

## Bestanden van internet of van andere computers

Een bestand dat u hebt gedownload, of dat op een andere computer in uw netwerk staat, is mogelijk niet veilig. Deze keuze bepaalt hoe JeffCrunch het opent.

- **Eerst als alleen-lezen openen** is de gebruikelijke keuze. Het bestand wordt geopend zodat u het kunt lezen, maar u kunt het niet wijzigen. Een balk onder het bestand laat dat zien. Klik op de balk op **Bewerken inschakelen** om dat ene bestand te kunnen wijzigen (tot u het programma afsluit). Wanneer u het daarna op dezelfde plek opslaat, wordt de downloadmarkering van het bestand verwijderd. Of gebruik **Opslaan als** om een kopie te maken, of kies de volgende keuze in deze instelling.
- **Normaal openen** opent elk bestand op dezelfde manier.

Een bestand dat u opent met **Kopie openen**, **Openen en herstellen** of **Openen als alleen-lezen** vanuit het scherm **Bestand**, wordt altijd op die manier geopend, wat deze instelling ook zegt.

## Koppelingen die een programma starten

Een koppeling die een programma of script zou starten (een bestand met de extensie .exe, .bat, .sh, enzovoort), wordt **altijd geweigerd**. JeffCrunch meldt dat, en er wordt niets uitgevoerd. Een koppeling naar een bestand op een andere computer wordt nooit gevolgd zonder dat u eerst wordt gevraagd. Geen enkele instelling wijzigt dit.

## Zie ook

- [JeffCrunch-instellingen wijzigen](options)
- [Notities en koppelingen](notes-links)
