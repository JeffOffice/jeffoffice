# Ouvrir et enregistrer des fichiers OpenDocument
<!-- keywords: odt, fodt, ott, opendocument, open document, ouvrir, enregistrer, enregistrer sous, format, type de fichier, autres programmes, documents professionnels, partager, compatibilité, modifications suivies, exclus, modèle -->

JeffWrite ouvre et enregistre les documents texte OpenDocument, c'est-à-dire les fichiers dont le nom se termine par **.odt**. De nombreux programmes gratuits lisent et écrivent ce format, ce qui en fait un bon moyen d'échanger un document avec quelqu'un qui n'utilise pas JeffWrite.

## Ouvrir un fichier OpenDocument

Appuyez sur **Ctrl+O**, ou cliquez sur **Fichier > Ouvrir**, puis choisissez un fichier :

- **.odt** est un document.
- **.ott** est un modèle. Il s'ouvre comme un nouveau document créé à partir de celui-ci, si bien que le modèle reste inchangé.
- **.fodt** est le même type de document, enregistré dans un seul fichier XML en texte brut. JeffWrite n'écrit pas de fichiers .fodt : **Enregistrer** sur un tel fichier demande un nouveau nom et l'enregistre au format .odt.

JeffWrite détermine ce qu'est un fichier d'après son contenu et non d'après son nom : un fichier portant une mauvaise extension s'ouvre donc quand même. Vous pouvez aussi indiquer le nom d'un fichier au lancement de JeffWrite, ou le faire glisser depuis votre gestionnaire de fichiers sur le programme, comme vous le feriez avec un fichier .docx.

JeffWrite lit le texte et sa mise en forme, les titres, les styles et les styles dont ils dérivent, les listes à puces et numérotées, les tableaux (avec cellules fusionnées, largeurs de colonnes, bordures, trames et tableaux imbriqués), les sections et les colonnes, la taille, les marges et le sens de la page, les en-têtes et pieds de page (première page, gauche et droite), les notes de bas de page et notes de fin, les champs (numéros de page, nombre de pages, titre, auteur, nom de fichier, renvois et nombres comptés), les signets, les liens, une table des matières, les images, les zones de texte, les taquets de tabulation, les commentaires et les modifications suivies, qui apparaissent sous forme de repères que vous pouvez accepter ou refuser.

Certains éléments ne peuvent pas encore être affichés par JeffWrite : les formes dessinées sans texte, les formules, les graphiques et les autres objets insérés dans le texte. Si un fichier en contient, JeffWrite vous l'indique à l'ouverture. Il n'écrase alors pas ce fichier : **Enregistrer** demande un nouveau nom, afin que l'original conserve ce que la copie n'a pas pu reprendre. Un document protégé par un mot de passe ne s'ouvre pas. Ouvrez-le dans le programme qui l'a créé, puis enregistrez une copie sans mot de passe.

## Enregistrer un fichier OpenDocument

Cliquez sur **Fichier > Enregistrer sous**, puis choisissez **Texte OpenDocument (*.odt)** dans la liste des types de fichiers. Ensuite, **Ctrl+S** enregistre à nouveau dans ce même format.

Le fichier contient ce qui est indiqué ci-dessus, ainsi que les commentaires et les modifications suivies : texte ajouté et supprimé, mises en forme modifiées, et sauts de paragraphe ajoutés ou supprimés. Pour certains éléments, le format n'a pas d'équivalent : JeffWrite vous indique lesquels après l'enregistrement, et ils sont alors enregistrés tels qu'ils sont actuellement ou omis. Il s'agit des modifications suivies portant sur des tableaux, des cellules fusionnées ou divisées, des colonnes et la mise en page ; des modifications suivies dans les en-têtes, les pieds de page et les notes (enregistrées telles qu'elles sont actuellement) ; des champs de formulaire (enregistrés sous forme du texte affiché) ; des équations (enregistrées en texte brut) ; ainsi que des dessins, formes, graphiques et objets incorporés qui ne peuvent pas être conservés. Si vous enregistrez de nouveau après une modification qui fait perdre un nouvel élément, JeffWrite vous en informe également, et ne répète pas ce qu'il vous a déjà signalé.

Les autres programmes qui lisent le format OpenDocument ouvrent le fichier sans demander de réparation.

## Voir aussi

- [Ouvrir, enregistrer, imprimer et exporter](open-save)
- [Suivre les modifications, et les accepter ou les refuser](track-changes)
- [Bienvenue dans JeffWrite](start)
