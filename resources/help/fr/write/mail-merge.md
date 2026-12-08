# Publipostage, enveloppes et étiquettes
<!-- keywords: publipostage, fusion, mailings, destinataires, liste d'adresses, lettre type, étiquettes, enveloppes, champ de fusion, bloc d'adresse, formule d'appel, règles, si alors sinon, ignorer l'enregistrement, enregistrement suivant, aperçu des résultats, terminer et fusionner, annuaire, messages électroniques, csv, xlsx, ods, vcard, mailing, courriel, carte de visite, fusion de catalogue -->

Un **publipostage** crée de nombreux exemplaires d'une même lettre, chacun contenant les coordonnées d'une personne différente. Vous rédigez la lettre une seule fois. Vous conservez les coordonnées des personnes dans une **liste**. JeffWrite insère le nom et l'adresse de la première personne dans le premier exemplaire, ceux de la deuxième dans le deuxième exemplaire, et ainsi de suite.

Les outils se trouvent dans l'onglet **Publipostage**. Pour suivre un parcours guidé, cliquez sur **Publipostage > Démarrer le publipostage > Assistant Publipostage pas à pas**.

## Choisir ce que vous créez

Cliquez sur **Publipostage > Démarrer le publipostage**, puis choisissez :

- **Lettres** : un exemplaire de la page pour chaque personne. Chaque exemplaire commence sur une nouvelle page.
- **Messages électroniques** : un message pour chaque personne. Voir « Envoyer des messages électroniques » plus loin.
- **Enveloppes** et **Étiquettes** : une page prévue pour elles. Voir les sections ci-dessous.
- **Annuaire** : une liste unique de toutes les personnes, sans saut de page entre elles. Utilisez-le pour un annuaire téléphonique ou un catalogue.
- **Effacer le type de fusion** redonne au document son aspect de document ordinaire.

JeffWrite conserve le type de publipostage et le nom de la liste dans le fichier lorsque vous l'enregistrez. Lorsque vous rouvrez le fichier, le publipostage est toujours présent.

## Choisir vos destinataires

Un **destinataire** est une personne qui reçoit un exemplaire. Cliquez sur **Publipostage > Sélectionner les destinataires** :

- **Saisir une nouvelle liste** : saisissez les personnes dans la fenêtre qui s'ouvre. Cliquez sur **Nouvelle entrée** pour chacune d'elles. JeffWrite vous propose ensuite d'enregistrer la liste dans un fichier .csv.
- **Utiliser une liste existante** : choisissez un fichier qui est déjà une liste. Il peut s'agir d'un fichier .csv ou d'un fichier texte avec des tabulations (une ligne par personne, la première ligne contenant les noms des colonnes), d'une feuille de calcul (.xlsx, .xls ou .ods, issue de JeffCrunch ou d'un autre programme), ou d'un fichier de contacts (.vcf).
- **Sélectionner dans les contacts** : choisissez un fichier de contacts (.vcf). La plupart des carnets d'adresses et des téléphones peuvent enregistrer leurs contacts sous cette forme.

Cliquez ensuite sur **Publipostage > Modifier la liste de destinataires** pour vérifier la liste :

- Décochez une ligne pour exclure la personne correspondante.
- Cliquez sur un en-tête de colonne pour trier.
- Saisissez dans **Filtrer les destinataires** pour n'afficher que les lignes contenant vos mots.
- **Distinguer les destinataires par** choisit la colonne qui permet de distinguer une personne d'une autre, par exemple une adresse e-mail. Lorsque vous rouvrez le document et que la liste est relue, les personnes que vous avez décochées restent exclues, même si la liste a un ordre différent ou de nouvelles personnes. Avec **Placer dans la liste**, elles sont repérées par leur numéro de ligne dans le fichier de liste, même si vous avez trié ou filtré les lignes dans cette fenêtre. Si la liste a changé au point que ce repérage ne correspond plus, JeffWrite vous le signale et inclut toutes les personnes qu'il n'a pas pu associer. Le document conserve une forme codée de chaque adresse, et non l'adresse elle-même, mais une personne qui possède le document et devine une adresse peut toujours vérifier cette supposition. **Inspecter le document** (Fichier > Infos) supprime la trace des personnes exclues.
- **Rechercher les doublons** décoche les répétitions.
- **Valider les adresses** colore les lignes qui n'ont pas d'adresse ou dont le code postal semble incorrect.

## Insérer les coordonnées dans la lettre

Un **champ de fusion** est un espace réservé. Il affiche le nom d'une colonne entre guillemets français, comme « Prénom ». Dans chaque exemplaire, il est remplacé par la donnée de la personne concernée.

Cliquez à l'endroit où la donnée doit figurer, puis utilisez **Publipostage > Rédiger et insérer des champs** :

- **Insérer un champ de fusion** affiche les colonnes de votre liste. Choisissez-en une.
  - **Code-barres à partir d'un champ**, dans la même liste, insère un code-barres dont la valeur provient d'une colonne, comme une référence d'article ou un ISBN à 13 chiffres. Choisissez la colonne, puis le type, et réglez l'aspect dans la fenêtre **Insérer un code-barres** (ce que vous saisissez à cet endroit n'est qu'un exemple). La fenêtre n'propose que ce qu'un champ peut porter : le type, la taille, la hauteur des barres, les chiffres et le niveau du code QR. Elle omet le prix d'un livre, un complément, un chiffre de contrôle et le fond clair, que un champ ne peut pas indiquer ; l'ISBN d'un livre est un EAN-13. Dans le document, le champ est dessiné comme un code-barres, sous forme d'exemple du type jusqu'à la fusion ; pour changer le type ou l'aspect, double-cliquez dessus, ou faites un clic droit et choisissez **Modifier le code-barres**. Lors de la fusion, chaque exemplaire reçoit un code-barres correspondant à la valeur propre de la personne, dessiné sous forme d'image dans la ligne ; il s'imprime et s'enregistre en PDF comme n'importe quelle image. La valeur n'est que une donnée : les guillemets ou une barre oblique inverse qu'elle contient ne changent rien. Si une valeur est vide, il n'y a pas de code-barres. Si un code ne peut pas contenir une valeur (une lettre dans un EAN-13, ou plus de 500 caractères dans Code 128), l'exemplaire affiche un court message entre crochets à sa place, et les autres exemplaires ne sont pas touchés. Une fusion crée au plus 2 000 codes-barres, en comptant chaque valeur qui ne peut pas être contenue ; fusionnez moins de personnes si le programme signale qu'il y en a trop. Dans un fichier `.docx` enregistré, le champ est un champ DISPLAYBARCODE qui contient la colonne, il est donc conservé lors de l'enregistrement et de la réouverture du fichier. Un champ dont la valeur est saisie directement, ou d'un type que JeffWrite ne dessine pas (UPC-E, par exemple), reste tel quel. Les fusions par e-mail insèrent la valeur sous forme de texte.
- **Bloc d'adresse** insère une adresse postale complète : le nom, la société, la rue et la ville. Choisissez les lignes souhaitées. Une ligne vide est omise. Vous pouvez aussi indiquer un pays à omettre, comme le vôtre. L'**Aperçu** affiche l'adresse de la première personne.
- **Formule d'appel** insère une formule telle que « Bonjour Docteur Fenwick, ». Vous choisissez les termes. Le premier choix, « Bonjour Docteur Fenwick, », utilise le titre de la personne. Si une personne n'a pas de titre, la formule utilise à la place son prénom et son nom, par exemple « Bonjour Nora Pell, ». Si une personne n'a pas de nom, la formule est différente, par exemple « Madame, Monsieur, », que vous pouvez modifier.
- **Associer les champs** indique au bloc d'adresse et à la formule d'appel la colonne qui contient chaque élément, lorsque vos noms de colonnes sont inhabituels.

## Règles

Une **règle** rend un exemplaire différent pour certaines personnes. Cliquez sur **Règles** et choisissez :

- **Si…Alors…Sinon** : affiche un texte lorsqu'une colonne contient une valeur, et un autre texte lorsqu'elle est vide. Par exemple, si le département vaut « 75 », écrivez « Bienvenue à Paris ».
- **Ignorer l'enregistrement si** : exclut une personne lorsqu'une colonne satisfait un test que vous définissez, par exemple lorsque le nom de famille est vide.
- **Enregistrement suivant** et **Enregistrement suivant si** : utilisent les données de la personne suivante au même emplacement. Les étiquettes s'en servent pour placer une personne différente sur chaque étiquette.
- **Numéro d'enregistrement de fusion** insère le numéro de la ligne de la personne dans la liste. **Numéro de séquence de fusion** compte les exemplaires créés jusqu'à présent.
- **Demander** et **Saisie** : vous posent une question lorsque vous terminez la fusion. Demander conserve la réponse sous un nom. Saisie insère la réponse dans le texte.
- **Définir un signet** : attribue une valeur à un nom. Un renvoi vers ce nom affiche la valeur.

## Aperçu des résultats

Cliquez sur **Publipostage > Aperçu des résultats**. Un volet s'ouvre et affiche la page d'une personne. Utilisez **Premier enregistrement**, **Enregistrement précédent**, **Enregistrement suivant** et **Dernier enregistrement** pour parcourir les personnes, ou saisissez un numéro. **Rechercher un destinataire** passe à la personne suivante dont une donnée contient vos mots.

**Mettre en surbrillance les champs de fusion** grise les champs de fusion de votre page afin que vous puissiez voir où ils se trouvent. Les autres champs, comme les numéros de page, ne sont pas grisés. Le grisage s'affiche à l'écran et n'est jamais imprimé.

Votre document n'est pas modifié. **Vérifier les erreurs** vous signale lorsque la liste ne contient aucune colonne correspondant à un champ, ou lorsque aucune personne n'est incluse.

## Terminer la fusion

Cliquez sur **Publipostage > Terminer et fusionner** :

- **Modifier les documents individuels** crée un nouveau document contenant la copie de chaque personne. Vous pouvez le modifier avant de l'imprimer.
- **Imprimer les documents** crée ce document et ouvre la page **Imprimer**.
- **Enregistrer au format PDF** enregistre toutes les copies dans un seul fichier PDF.
- **Envoyer les messages électroniques** crée un fichier de message .eml pour chaque personne, dans un dossier que vous choisissez. Choisissez la colonne qui contient les adresses e-mail, puis saisissez un objet. JeffWrite n'envoie pas les messages. Ouvrez les fichiers dans votre messagerie.
- **Enregistrer chacun dans un fichier** crée un fichier pour chaque personne, dans un dossier que vous choisissez, au format .docx ou PDF. Nommez les fichiers à l'aide de colonnes entre accolades, comme {Nom}, {Prénom} ; un nom utilisé deux fois reçoit un numéro. Une boîte affiche les prénoms et le nombre de fichiers à créer. Une confirmation vous est demandée au-delà de 200 fichiers, et une fois si des fichiers portant les mêmes noms existent déjà dans le dossier. Cliquez sur **Annuler** pour arrêter entre deux fichiers : les fichiers déjà créés sont conservés ; fermer la fenêtre a le même effet. Un fichier qui est un lien vers un autre fichier est remplacé par un nouveau fichier, et le fichier visé n'est pas modifié. Les fichiers ne contiennent que la lettre d'une personne : ils ne contiennent ni la liste, ni son emplacement, ni les personnes exclues. Une fusion crée au plus 100 000 fichiers.

Les personnes que vous avez décochées dans la liste sont exclues.

Un fichier de message n'est créé que pour une personne dont l'adresse ne contient qu'une seule adresse e-mail. Si une adresse en contient deux (séparées par une virgule ou un point-virgule), si elle comporte un nom, ou si elle n'a pas de domaine, cette personne ne reçoit aucun message, et JeffWrite vous indique combien de personnes sont concernées. Un objet long est enregistré en plusieurs parties que les messageries reconstituent.

Une fusion affiche une fenêtre de progression, et **Annuler** l'arrête. Si une règle pose une question (Demander ou Saisie), vous êtes interrogé une fois pour chaque question différente, jusqu'à 20 questions. Ensuite, les autres utilisent leurs réponses par défaut. Si vous annulez une question, toute la fusion s'arrête. Une fusion s'arrête, et le signale, si elle doit créer plus de 10 000 pages, afin qu'un document très long avec une liste très longue ne prenne pas des heures. Fusionnez alors une partie de la liste à la fois.

## Enveloppes

Cliquez sur **Publipostage > Enveloppes**. Saisissez l'adresse du destinataire et votre adresse, puis choisissez le format de l'enveloppe dans la liste. Les formats sont indiqués par leur largeur et leur hauteur. Cliquez sur **Ajouter au document** pour placer l'enveloppe sur sa propre page, au début de votre document, ou sur **Imprimer** pour l'imprimer. La page a la largeur du grand côté de l'enveloppe, ce qui correspond à la façon dont la plupart des imprimantes prennent une enveloppe.

Sous les formats, indiquez comment l'enveloppe entre dans votre imprimante. **Bord d'introduction** est le bord qui entre en premier, **Placer dans le bac** indique sa position (contre la gauche, centrée ou contre la droite), et **Face** indique la face orientée vers le haut. Pour le petit côté en premier, **Tourner la page dans le sens horaire** choisit le sens de rotation de la page. L'image à côté des choix montre le bac vu d'en haut, l'enveloppe dans le bac et une flèche indiquant le sens d'introduction. À l'impression, la page est tournée en conséquence : le grand côté en premier imprime la page telle qu'elle est posée (à l'envers lorsqu'elle entre face vers le bas), et le petit côté en premier l'imprime sur le côté. La position de l'enveloppe dans le bac ne modifie que l'image, à titre de rappel : réglez à la main les guides du bac de l'imprimante. La face vers le bas fait tourner la page d'un demi-tour supplémentaire ; imprimez donc d'abord une enveloppe d'essai pour vérifier le sens dans lequel l'adresse sort. Votre choix est conservé pour l'enveloppe suivante, et une enveloppe ajoutée à un document le conserve dans les fichiers .docx et .odt. Un fichier .rtf ne peut pas le conserver : JeffWrite vous en avertit à l'enregistrement. L'écran Imprimer montre l'enveloppe tournée telle qu'elle sortira, et indique lorsque la rotation n'est pas appliquée parce que des pages partagent une feuille, sont mises à l'échelle d'un format de papier, sont tournées ou sont en livret. L'export au format PDF n'effectue pas la rotation de l'enveloppe, car un PDF est destiné à la lecture à l'écran ; utilisez l'impression et choisissez un fichier pour obtenir la page tournée. Chaque enveloppe est tournée selon le choix qui la concerne, de sorte qu'un même document peut contenir des enveloppes alimentées différemment.

Pour créer des enveloppes pour une fusion, cliquez sur **Publipostage > Démarrer le publipostage > Enveloppes**. Chaque enveloppe contient un bloc d'adresse.

## Étiquettes

Cliquez sur **Publipostage > Étiquettes**. Saisissez l'adresse, puis choisissez la planche dans la liste. Une planche est désignée par le nombre d'étiquettes qu'elle porte et par la taille de chaque étiquette. Si votre planche ne figure pas dans la liste, choisissez **Votre propre planche** et saisissez les dimensions : le nombre d'étiquettes en largeur et en hauteur, la taille d'une étiquette, l'espace au-dessus et à côté de la première étiquette, et la distance entre les étiquettes.

- **Page entière de la même étiquette** place la même adresse sur chaque étiquette de la planche.
- **Étiquette unique** place l'adresse sur une seule étiquette, afin que vous puissiez utiliser une planche déjà entamée. Indiquez la ligne et la colonne.

Cliquez sur **Nouveau document** pour créer un document que vous pouvez consulter et modifier, ou sur **Imprimer** pour l'imprimer.

Pour créer des étiquettes pour une fusion, cliquez sur **Publipostage > Démarrer le publipostage > Étiquettes**. La première étiquette contient un bloc d'adresse, et chacune des autres commence par une règle **Enregistrement suivant**. Si vous modifiez la première étiquette, cliquez sur **Mettre à jour les étiquettes** pour reporter la modification sur toutes les autres.

## Contenu du fichier

Le type de publipostage, le nom et l'emplacement de la liste, l'objet et la colonne des adresses e-mail sont enregistrés dans votre fichier .docx. Les personnes que vous avez décochées sont également enregistrées, sous forme de codes courts tirés de la colonne que vous avez choisie, et non de leurs noms ou adresses (seul un fichier .docx conserve cette information ; Vérifier la compatibilité le signale pour les autres types de fichiers). Vos choix dans Associer les champs sont également conservés. Une liste est relue depuis son fichier à chaque fois. Si le fichier ne se trouve plus à son emplacement, JeffWrite le cherche à côté de votre document, puis vous demande de le choisir.

Une liste peut comporter jusqu'à 1 000 colonnes et 4 000 000 de cellules au total, et une fusion utilise les 100 000 premières personnes. Si un fichier en contient davantage, JeffWrite utilise ce qui peut être pris en charge et vous en informe. Les lignes vides de la liste sont ignorées.

## Voir aussi

- [Utiliser les champs](fields)
- [Imprimer](print)
- [Créer et modifier des tableaux](tables)
