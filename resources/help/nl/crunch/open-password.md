# Werkmappen met wachtwoord openen

<!-- keywords: wachtwoord, beveiligd, versleuteld, versleutelen, openen, vergrendeld, verkeerd wachtwoord, annuleren, xlsx, xls, ods, bestandsbeveiliging, standaardwachtwoord, privé -->

Sommige werkmappen worden bij het opslaan met een wachtwoord beveiligd: zonder wachtwoord kan geen enkel programma lezen wat erin staat. Dit is iets anders dan **Blad beveiligen** en **Werkmap beveiligen** (zie [Een blad of de werkmap beveiligen](protect)), die alleen wijzigingen tegenhouden. Een werkmap die met een wachtwoord is beveiligd, kan pas worden geopend als het wachtwoord is ingetypt. Op deze pagina leest u hoe u zo'n werkmap opent en hoe u er een maakt.

## Een beveiligde werkmap openen

Open het bestand zoals u elk ander bestand opent: druk op **{key:Open}**, kies het bestand, of sleep het naar het venster. JeffCrunch ziet dat het bestand beveiligd is en vraagt om het wachtwoord voordat het iets leest:

1. Typ het wachtwoord in het vak met de tekst **Dit bestand is beveiligd met een wachtwoord.** De letters worden als stippen weergegeven.
2. Klik op **Openen**.

Als het wachtwoord niet juist is, meldt JeffCrunch dat en vraagt het opnieuw, zo vaak als u wilt. Klik op **Annuleren** om te stoppen: er wordt niets geopend en de werkmappen die u al open hebt, blijven zoals ze zijn. Wachtwoorden moeten exact kloppen: hoofdletters, spaties en accenten tellen mee.

JeffCrunch slaat het wachtwoord nergens op. Het houdt het alleen in het geheugen zolang de werkmap open is, zodat **Opslaan** het bestand opnieuw kan beveiligen, en wist het zodra u de werkmap sluit. De volgende keer dat u het bestand opent, vraagt het programma opnieuw om het wachtwoord.

## Wat kan er worden geopend?

- **.xlsx- en .xlsm-werkmappen** die beveiligd zijn op een van de twee manieren die het oorspronkelijke programma sinds 2007 gebruikt: de nieuwere manier (de sleutel is 128, 192 of 256 bit, en JeffCrunch controleert ook of het bestand niet is gewijzigd nadat het beveiligd werd) en de oudere manier (AES met een sleutel van 128, 192 of 256 bit).
- **.xls-werkmappen** die beveiligd zijn op een van de drie manieren van dat formaat: de eenvoudige versleuteling van de oudste bestanden, de versleuteling van 40 bit, en de sterkere versleuteling die de sleutelservice van de computer gebruikt.
- **.ods-spreadsheets** die met een wachtwoord zijn beveiligd, op alle drie de manieren waarop andere programma's ze opslaan: de nieuwste (recente versies vergrendelen het hele bestand met een sleutel van 256 bit, en maken de sleutel uit het wachtwoord met een methode die bewust traag is gemaakt en veel geheugen gebruikt, dus het openen van zo'n bestand duurt even langer), de variant met 256 bit van de versies daarvoor, en de oudste variant.

Bij oudere .xls-bestanden gelden beperkingen voor het wachtwoord zelf. De eenvoudige versleuteling van de oudste bestanden gebruikt alleen de eerste 15 tekens van een wachtwoord en kan alleen letters, cijfers en tekens uit de West-Europese (Latin-1) tekenset bevatten: een wachtwoord met andere letters (zoals Grieks of Chinees) wordt daar nooit als juist herkend. De versleuteling van 40 bit accepteert alle letters, maar gebruikt alleen de eerste 16 tekens. JeffCrunch schrijft een .xls-kopie met wachtwoord in de sterkere variant (die de sleutelservice van de computer gebruikt, met een sleutel van 128 bit), omdat de andere twee zwakker zijn. Die variant gebruikt de eerste 255 tekens van het wachtwoord, en dat mogen elke letters zijn.

Sommige bestanden zijn vergrendeld met een wachtwoord dat iedereen kent, zodat ze door iedereen kunnen worden geopend maar niet per ongeluk kunnen worden gewijzigd. JeffCrunch opent die zonder te vragen.

## Als een bestand niet kan worden geopend

- **"Het wachtwoord is niet juist."** Het wachtwoord dat u hebt getypt, is niet het wachtwoord waarmee het bestand is beveiligd. Probeer het opnieuw en let op hoofdletters en spaties; JeffCrunch kan een verloren wachtwoord niet herstellen.
- **"Dit bestand is beveiligd op een manier die dit programma niet kan openen."** Het bestand is vergrendeld door iets anders dan een wachtwoord (bijvoorbeeld een sleutel die in een certificaat is opgeslagen), of in een vorm die JeffCrunch niet leest.
- **"De wachtwoordbeveiliging van dit bestand vraagt om meer geheugen of tijd dan dit programma toestaat, dus het wordt niet geopend."** Een bestand van een recente versie van het programma dat het heeft gemaakt, bepaalt hoeveel geheugen en tijd het kost om het wachtwoord te controleren. JeffCrunch accepteert maximaal tien keer wat het programma dat het heeft gemaakt, instelt (640 MiB geheugen), zodat een bestand dat uw computer lamlegt niet kan worden geopend. Een bestand dat dat programma zelf heeft geschreven, valt ruim binnen die grens.
- **"Het bestand is beschadigd of is gewijzigd nadat het beveiligd was."** Het wachtwoord was juist, maar de inhoud van het bestand is niet wat er is vergrendeld: het is afgekapt, beschadigd of door een ander programma gewijzigd. Kopieer het opnieuw vanaf het origineel.

## Opslaan met een wachtwoord

Klik op **Bestand** en daarna op **Beveiligen met wachtwoord** (of **Controleren > Beveiligen met wachtwoord**), typ het wachtwoord twee keer en klik op **Beveiligen**. De werkmap wordt de volgende keer dat u opslaat beveiligd geschreven: wie het bestand opent, moet het wachtwoord typen. Wilt u het wachtwoord wijzigen, kies dan dezelfde opdracht en typ een nieuw wachtwoord. Wilt u het wachtwoord verwijderen, klik dan op **Wachtwoord verwijderen** en sla op.

Een werkmap die u met een wachtwoord hebt geopend, behoudt dat wachtwoord zolang de werkmap open is, dus **Opslaan** schrijft het bestand opnieuw beveiligd met hetzelfde wachtwoord. JeffCrunch houdt het wachtwoord alleen in het geheugen tot u de werkmap sluit, en wist het daarna. Het bestand dat u met het wachtwoord hebt geopend, blijft niet per ongeluk onbeveiligd: een kopie die u als .xls-bestand opslaat, wordt met hetzelfde wachtwoord beveiligd op de sterkere .xls-manier, en een kopie die u als .ods- of .ots-bestand opslaat, wordt op de manier beveiligd die de OpenDocument-standaard beschrijft, zodat andere programma's die die standaarden volgen de kopie met het wachtwoord kunnen openen. Een kopie als platte tekst kan niet worden beveiligd. JeffCrunch laat u dat dan eerst weten, zodat u kunt annuleren.

Gebruik een lang wachtwoord en bewaar het op een veilige plek: niemand, ook wij niet, kan het bestand zonder wachtwoord openen.
