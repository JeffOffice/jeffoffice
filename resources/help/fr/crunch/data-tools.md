# Outils de données

<!-- keywords: prévision, feuille de prévision, valeurs futures, intervalle de confiance, saisonnalité, tendance, lissage, formulaire, saisie de données, enregistrement, nouvel enregistrement, rechercher suivant, rechercher précédent, critères, gestionnaire de scénarios, scénarios, analyse de scénarios, synthèse des scénarios, que se passe-t-il si, données, onglet données, convertir du texte en colonnes, scinder, séparateur, virgule, tabulation, largeur fixe, supprimer les doublons, valeur cible, sous-total, totaux, filtre avancé, conditions, validation des données, entourer les données non valides, ovale rouge, effacer les entourages de validation, consolider, combiner des plages, autoriser, liste, liste déroulante, message de saisie, alerte d'erreur, lignes répétées, unique, fichier texte, csv, à partir d'un texte, colonnes, délimiteur, guillemets, modifier les liens, actualiser les valeurs, modifier la source, liens, externe, source, rompre le lien, vérifier l'état, ouvrir la source -->

L'onglet **Données** regroupe les outils qui travaillent sur une liste de valeurs : récupérer du texte depuis un fichier, mettre une liste en ordre, répartir un texte en colonnes et supprimer les lignes répétées.

## Importer dans la feuille

**Importer dans la feuille** se trouve dans le groupe **Obtenir des données**, à côté de **À partir de texte/CSV**. À partir de texte/CSV ouvre un fichier comme un nouveau classeur. Cette commande place les valeurs du fichier dans la feuille en cours, la première valeur allant dans la cellule sélectionnée. Choisissez un fichier : la même fenêtre s'ouvre pour définir la manière dont le fichier est réparti en colonnes et ce que contient chaque colonne (voir ci-dessous). Les valeurs sont insérées en une seule étape de **Annuler**, et remplacent le contenu de ces cellules.

Certaines limites s'appliquent, et vous êtes averti lorsque l'une d'elles est atteinte :

- Seul un fichier texte de valeurs est lu (.csv, .tsv ou .txt). Un classeur ou tout autre type de fichier est refusé, même si son nom se termine par .csv. Pour l'examiner, utilisez **Ouvrir**.
- Un champ reste du texte, sauf s'il s'agit d'un nombre simple : un code tel que 007 conserve ses zéros. Un champ qui commence par un signe égal ne devient une formule que si **Lire les formules** est coché et que le fichier ne provient pas de l'extérieur, par exemple d'un téléchargement. Un fichier venant de l'extérieur conserve ces champs en texte, et vous en êtes averti.
- Une étape importe au maximum 100 000 cellules. Les lignes qui ne tiennent pas sont omises.
- La feuille s'arrête à sa dernière ligne et à sa dernière colonne. Les colonnes et les lignes au-delà de cette limite sont omises. Si la cellule sélectionnée est si loin que rien ne peut être inséré, rien n'est importé, et l'on vous demande de sélectionner une cellule plus proche du début.
- Seuls les 32 premiers mégaoctets d'un fichier sont lus, et vous êtes averti lorsque le reste a été omis.

Lorsque des données sont omises, le message indique combien de lignes et de colonnes ont été écartées, et rappelle que **Ouvrir un fichier texte** dans l'onglet Fichier ouvre le fichier complet comme classeur distinct.

## À partir de texte/CSV

**À partir de texte/CSV** ouvre un fichier texte (.csv, .tsv ou .txt). C'est la même commande que **Ouvrir un fichier texte** dans l'onglet Fichier. JeffCrunch demande comment le fichier est réparti en colonnes et ce que contient chaque colonne, puis l'affiche comme nouveau classeur. La même fenêtre s'ouvre lorsque vous ouvrez un fichier texte ou utilisez **Collage spécial de texte**.

La fenêtre devine le contenu de chaque colonne à partir des 200 premières lignes du fichier, et affiche cette estimation dans la zone située au-dessus de la colonne. Modifiez toute colonne avant d'ouvrir le fichier. Un type que vous avez modifié n'est jamais remplacé par une estimation ultérieure, même si vous changez ensuite le séparateur. L'estimation ne fait que trois choses à une colonne : elle la laisse **Tel quel**, c'est-à-dire la manière dont un fichier est lu lorsque rien n'est deviné ; elle la passe en **Texte** pour la protéger ; ou elle lui donne des dates dans un ordre que les valeurs confirment. Voici les règles :

- Une colonne reste **Tel quel** lorsque ce mode lit correctement ses valeurs : nombres, vrai et faux, heures, dates écrites avec le nom du mois, nombres signés comme -5 et +3, mots et numéros de version comme 1.13.2. Les modifier ne ferait que les dégrader.
- Une colonne est une **date** seulement si chaque valeur comporte une année à quatre chiffres (ou est une date complète comme 2024-05-13) et ne se lit comme date que dans un seul ordre (mois, jour, année ; jour, mois, année ; ou année, mois, jour). Ses dates sont affichées comme les dates que vous saisissez. Lorsque plusieurs ordres conviennent à toutes les valeurs, comme 05/06/2024, la colonne reste en **Texte**, la fenêtre la signale, et vous choisissez l'ordre dans sa zone.
- Les valeurs formées de trois nombres sans année à quatre chiffres, comme 1.13.2 ou 13.05.24, ne sont jamais transformées en dates par l'estimation. Si Tel quel les conserverait en texte, la colonne reste Tel quel ; si Tel quel les transformerait en dates, la colonne passe en **Texte**. Dans les deux cas, la fenêtre signale une colonne qui pourrait contenir des dates à deux chiffres d'année, afin que vous choisissiez un ordre.
- Une colonne est en **Texte** lorsqu'une valeur commence par un zéro suivi d'autres chiffres, comporte plus de 15 chiffres, lorsqu'un signe plus précède sept chiffres ou plus (un numéro de téléphone), ou lorsqu'un exposant comme 1E5 figure à côté d'autres valeurs.
- Une valeur qui commence par un signe égal est laissée à la case **Lire les formules**. Lorsque la case est cochée, la colonne reste Tel quel afin que la valeur soit lue comme formule. Lorsqu'elle ne l'est pas, la colonne est en **Texte**.
- Cochez **La première ligne contient les noms de colonnes** : la première ligne n'est alors pas prise en compte dans l'estimation. La fenêtre la coche lorsque la première ligne est du texte au-dessus de nombres ou de dates.
- Les colonnes au-delà de la centième sont importées en texte.

Seules les 200 premières lignes sont examinées, si bien qu'une valeur plus bas peut surprendre. Dans une colonne de dates, une valeur plus bas qui n'est pas une date dans l'ordre choisi est importée en texte, jamais comme une fausse date. Dans une colonne Texte, chaque valeur est importée telle qu'écrite. Dans une colonne Tel quel, une valeur plus bas est lue comme Tel quel la lit partout ailleurs.

**Collage spécial de texte** insère le texte comme si vous l'aviez saisi, avec vos propres séparateurs décimal et de milliers ; sa fenêtre ne comporte donc pas de zones pour ces séparateurs, et l'estimation lit le texte de la même manière que le collage. La fenêtre d'un fichier, elle, les comporte.

## À partir d'un fichier

**À partir d'un fichier**, dans le groupe **Obtenir des données**, charge les lignes d'un fichier JSON, d'un fichier XML ou d'un autre classeur comme tableau. Seul un fichier situé sur cet ordinateur peut être chargé. Une adresse web ou un fichier situé sur un autre ordinateur est refusé.

1. Cliquez sur **À partir d'un fichier**, puis sur **Parcourir** et choisissez le fichier. Les premières lignes s'affichent aussitôt, avec le type que JeffCrunch a reconnu pour chaque colonne d'après ces lignes : nombre, date, vrai ou faux, ou texte. Tout le fichier est vérifié au chargement, si bien qu'une colonne peut finir en texte. Rien ne change dans la feuille tant que vous ne cliquez pas sur **Charger**.
2. Lorsque le fichier contient plusieurs listes, choisissez celle à charger. Dans un fichier JSON, il s'agit d'une liste d'éléments comportant des valeurs nommées, comme `$.items`. Dans un fichier XML, il s'agit d'un élément qui se répète, comme `/feed/entry`. Dans un classeur, il s'agit d'une feuille, d'un tableau ou d'une plage nommée.
3. Un élément JSON placé dans un autre élément devient une colonne nommée `externe.interne`, jusqu'à quatre niveaux. Une liste de valeurs simples est réunie dans une seule cellule (les 10 000 premières valeurs), ou répartie sur des colonnes (les 16 premières), selon votre choix. En XML, les attributs et les éléments enfants deviennent des colonnes. Deux valeurs différentes ne partagent jamais une colonne : lorsque deux auraient le même nom, la seconde reçoit un numéro ajouté ou, en XML, son préfixe, et une note le signale. Un nom répété dans un même élément JSON conserve sa dernière valeur, et une note le signale. Un nombre trop grand ou trop petit pour une cellule est conservé en texte, tel qu'écrit, et un caractère illisible est affiché sous forme de caractère de remplacement ; ces deux cas sont signalés dans une note.
4. Cochez **Charger toutes les colonnes en texte** pour conserver chaque valeur telle qu'elle est écrite. Une colonne de nombres commençant par un zéro, comme 007, reste toujours en texte.
5. Saisissez la cellule où doit aller le tableau, puis cliquez sur **Charger**. Si le tableau recouvrirait des cellules non vides, JeffCrunch demande confirmation avant de les remplacer. S'il n'y a pas assez de place, ou si la feuille est protégée, vous en êtes averti et rien ne change.

Le tableau constitue une étape de **Annuler**. Il mémorise le fichier et vos choix. Pour lire de nouveau le fichier, cliquez dans une cellule du tableau puis sur **Actualiser** dans l'onglet Données. **Tout actualiser** est le grand bouton à côté : il lit chaque tableau créé par Obtenir des données, puis actualise chaque tableau croisé dynamique, le tout en une seule étape de Annuler. Le tableau s'agrandit ou se réduit selon les lignes du fichier. Les colonnes que vous avez ajoutées à côté du tableau restent : une formule recopiée vers le bas est reportée sur les nouvelles lignes, et les lignes disparues du fichier disparaissent aussi du tableau. Si le fichier est introuvable ou ne peut pas être lu, vous en êtes averti et rien ne change. Si les colonnes du fichier ont changé, vous êtes informé de celles qui manquent ou sont nouvelles, et rien ne change. Recréez alors le tableau avec Obtenir des données, ou rétablissez les colonnes dans le fichier.

Le lien vers le fichier est conservé dans le tableau, dans un classeur `.xlsx` enregistré, dans une partie que les autres programmes ignorent. Ce lien contient le chemin complet du fichier sur cet ordinateur ; toute personne qui reçoit le classeur peut donc lire ce chemin. Pour le supprimer avant de partager le classeur, utilisez **Inspecter**, puis **Liens vers les fichiers de données**, puis **Supprimer**. Une copie enregistrée dans un autre type de fichier ne conserve pas ce lien, et **Vérifier la compatibilité** le signale. **Inspecter** liste les liens sous **Liens vers les fichiers de données** et permet de les supprimer. Les tableaux et leurs cellules restent en place.

Les fichiers sont lus avec des limites : un fichier jusqu'à 64 Mo, 200 000 lignes, 256 colonnes et 32 767 caractères par cellule. Un XML comportant une déclaration de type de document ou des entités est refusé. Tout ce qui est coupé par une limite est signalé.

## Requêtes et connexions

**Requêtes et connexions**, dans le groupe **Obtenir des données**, liste chaque tableau créé par Obtenir des données. Chaque ligne indique le nom de la requête, le fichier qu'elle lit, sa dernière exécution, le nombre de lignes produites et si elle peut être exécutée. Sélectionnez une ligne et cliquez sur **Actualiser** pour relire son fichier, ou sur **Tout actualiser** pour toutes les requêtes qui peuvent être exécutées. Une requête peut comporter des étapes, comme le choix de colonnes, le filtrage de lignes, le tri, ou la conversion d'une colonne en nombre ou en date. Actualiser les exécute de nouveau sur le fichier tel qu'il est maintenant. Si une étape ne peut pas s'exécuter, vous êtes informé de l'étape concernée et de la raison, et le tableau conserve ses anciennes données. Une requête enregistrée par une version plus récente du programme est listée, ne peut pas être exécutée, et reste enregistrée telle quelle. Une requête qui ne peut pas être lue est listée également, avec un message qui le signale.

Sélectionnez une ligne et cliquez sur **Modifier** (ou cliquez dans une cellule du tableau et utilisez **Modifier la requête** dans **Outils de tableau**) pour voir et modifier les étapes. La fenêtre liste les étapes dans l'ordre et affiche les 1 000 premières lignes du fichier après l'étape choisie. Cliquez sur l'en-tête d'une colonne, ou appuyez sur la touche Menu dans une cellule, pour ajouter une étape pour cette colonne : la supprimer, choisir des colonnes, la renommer, filtrer des lignes, trier, ou changer son type. **Renommer l'étape**, **Modifier les paramètres de l'étape**, **Supprimer l'étape**, **Monter** et **Descendre** modifient la liste ; une étape qui ne peut pas s'exécuter indique la raison sous elle, et les étapes qui la suivent sont grisées ; les lignes affichées sont celles qui suivent la dernière étape exécutée. **Fermer et charger** relit le fichier à travers les étapes et place les lignes dans le tableau en une seule étape de Annuler ; **Annuler** ne change rien. La fenêtre demande confirmation avant de lire un fichier depuis un classeur ouvert, comme le fait **Actualiser**.

Une formule, un graphique ou une autre plage placés à côté ou sous le tableau d'une requête lisent les cellules à leur emplacement, et non les lignes vues à l'origine. Ainsi, après une étape ou une actualisation qui modifie le nombre de lignes ou les lignes elles-mêmes, ils lisent ce qui se trouve alors dans ces cellules.

Lorsque vous ouvrez un classeur créé par quelqu'un d'autre, ses requêtes ne sont pas lues tant que vous ne l'avez pas demandé. La première fois que vous cliquez sur **Actualiser** ou **Tout actualiser** pour une requête d'un classeur ouvert, une boîte affiche le chemin complet du fichier que le classeur demande à lire. Cliquez sur **Lire le fichier** seulement si vous faites confiance à l'origine du classeur. **Ne pas lire** laisse tout inchangé. Après avoir cliqué sur **Lire le fichier**, la fenêtre ne demande plus rien pour le même fichier tant que vous ne l'avez pas fermée. La réponse n'est jamais enregistrée dans le classeur. Si vous avez choisi **Mettre à jour** dans **Options > Sécurité**, JeffCrunch mémorise aussi le couple (ce classeur et ce fichier) dans vos propres paramètres, et **Tout oublier** dans ce même écran l'efface. Une requête que vous avez créée vous-même avec **À partir d'un fichier** est lue sans demande.

**Modifier le type** transforme une colonne en texte, en nombre ou en date. Un nombre peut comporter un séparateur décimal et un séparateur de milliers, comme 1.234,5 ou 1,234.5. Un séparateur de milliers n'est reconnu qu'entre des groupes de trois chiffres, si bien que 12,34 n'est pas lu comme 1234. Une date est lue dans l'ordre que vous choisissez, avec quatre chiffres pour l'année. Les années à deux chiffres, un nombre négatif entre parenthèses comme (5) et un pourcentage comme 5 % ne sont pas lus. L'étape s'arrête, indique la valeur et sa ligne, et le tableau conserve ses anciennes données. Les filtres et les tris placent les nombres en premier, puis les dates écrites année-mois-jour, puis le texte, et les cellules vides en dernier. Un filtre qui compare un nombre avec du texte ou une date ne conserve rien.

## Modifier les liens

Si un classeur contient des formules qui lisent un autre classeur (comme ='[Prix.xlsx]Feuil1'!A1), **Modifier les liens**, dans le groupe **Obtenir des données**, liste ces autres classeurs, appelés sources. Chaque ligne indique où se trouve la source et son état. Tant que le classeur n'a pas été rouvert avec ses sources, il affiche les nombres que son fichier a enregistrés à partir d'elles.

- **Vérifier l'état** recherche chaque source sur cet ordinateur et indique **Trouvée**, ou signale qu'elle est introuvable. Une source située sur le web n'est jamais récupérée : son état indique **Non actualisée**, et **Actualiser les valeurs** ainsi que **Modifier la source** vers une adresse web ne changent rien ; les valeurs enregistrées dans le fichier restent affichées. Le lien est conservé tel qu'il était à l'enregistrement.
- **Actualiser les valeurs** lit la source choisie sur cet ordinateur et donne à chaque cellule qui n'est qu'une référence à l'une de ses cellules la valeur que celle-ci a maintenant. Une cellule qui fait davantage avec la valeur, comme `=[1]Prix!A1*2`, conserve le nombre enregistré par son fichier, et le message sous la liste indique combien de cellules ont été mises à jour et combien ne l'ont pas été. Actualiser les valeurs est une seule étape : **Annuler** rétablit les anciennes valeurs. Les nouvelles valeurs sont aussi écrites dans la partie du fichier réservée au lien lors de l'enregistrement, si bien que le classeur les affiche à sa prochaine ouverture, même si la source est absente.
- **Modifier la source** permet de choisir un autre fichier pour le lien sélectionné, par exemple lorsque le classeur a été déplacé. Les formules restent inchangées. Le nouvel emplacement est écrit dans le fichier à l'enregistrement, et **Annuler** annule ce changement.
- **Ouvrir la source** ouvre la source choisie dans une nouvelle fenêtre, lorsqu'elle peut être trouvée.
- **Rompre le lien** transforme chaque cellule qui lit la source choisie en la valeur qu'elle affiche maintenant, et un nom qui désignait un emplacement dans cette source en **#REF!**. JeffCrunch demande confirmation d'abord. Rompre le lien est une seule étape : **Annuler** rétablit les formules, les noms et les liens, jusqu'à ce que vous enregistriez le classeur. Lorsqu'il ne reste plus aucun lien, le fichier est enregistré sans les parties qui les contenaient.

### Saisir un lien vers un autre classeur

Vous pouvez saisir le nom d'un classeur dans une formule, comme `=[Prix.xlsx]Feuil1!A1*10`, ou avec un dossier, comme `='Budgets/[Prix.xlsx]Feuil1'!A1` ou `='/home/moi/Budgets/[Prix.xlsx]Feuil1'!A1`. Si ce classeur est ouvert, la formule le lit. S'il ne l'est pas, JeffCrunch cherche dans le dossier de ce classeur (ou dans le dossier que vous avez saisi), et rien n'est lu tant qu'une boîte n'affiche pas le chemin complet du fichier et que vous ne cliquez pas sur **Lire le fichier**. Si vous cliquez sur **Ne pas lire**, ou si le fichier est absent, la formule n'est pas saisie et un message en indique la raison. Un classeur que vous n'avez pas encore enregistré n'a pas de dossier : enregistrez-le d'abord. La réponse est mémorisée de la même façon que pour les liens d'un classeur que vous ouvrez (voir Sécurité). Une adresse web n'est jamais lue, et un classeur situé sur un autre ordinateur n'est pas lu depuis une formule : utilisez **Modifier les liens** pour cela. Un classeur ouvert à partir d'une copie de sauvegarde conservée après un incident ne lit jamais ses liens à l'ouverture ; les valeurs qu'il contient sont affichées, et **Actualiser les valeurs** reste à votre initiative. Seul ce que vous saisissez vous-même, dans une cellule ou dans le formulaire de données, peut déclencher cette question : une valeur enregistrée dans un scénario, un contrôle de formulaire ou une liste ne crée jamais de lien vers un classeur non ouvert, et rien n'est demandé ni lu pour elle. Une adresse web, un fichier situé sur un autre ordinateur, et un nom que ce programme ne lit pas (comme `CON` ou un nom commençant par `\\?\`) ne sont jamais lus depuis une formule ; le message n'affiche que le début et la fin d'un nom très long.

## Formulaire

**Formulaire** (dans le groupe **Outils de données**, et dans la zone de recherche) affiche une ligne d'une liste à la fois, sous forme de petit formulaire. Une liste est un tableau, ou une plage de cellules avec une ligne de noms en haut et une ligne de données sous chaque nom. Cliquez d'abord dans une cellule quelconque de la liste.

- Chaque zone correspond à une colonne, étiquetée avec le nom de la ligne du haut. Saisissez dans une zone pour modifier la valeur. Une zone grisée contient une formule : le formulaire affiche le résultat, et vous modifiez la formule dans la feuille.
- **Rechercher suivant** et **Rechercher précédent** vont à la ligne suivante et à la ligne précédente. Passer à une autre ligne, ou appuyer sur **Entrée**, enregistre ce que vous avez saisi dans cette ligne.
- **Nouveau** affiche un formulaire vide. Remplissez-le, puis appuyez de nouveau sur **Nouveau**, sur **Rechercher suivant** ou sur **Fermer**. La ligne est ajoutée sous la dernière ligne de la liste. Un tableau gagne une ligne. Si une cellule sous la liste n'est pas vide, le formulaire vous en informe et n'ajoute rien.
- **Supprimer** retire la ligne affichée, après une demande de confirmation. Les lignes situées dessous remontent. Un tableau conserve toujours au moins une ligne de données. Une ligne masquée, ou qu'un filtre masque, n'est pas affichée dans le formulaire, n'est pas comptée, et n'est jamais supprimée par lui. Si la liste est trop longue pour être parcourue entièrement, le formulaire indique qu'il n'affiche que les premières lignes.
- **Restaurer** annule ce que vous avez saisi dans cette ligne, avant de la quitter.
- **Critères** permet de rechercher des lignes. Saisissez une condition dans une ou plusieurs zones, puis appuyez sur **Rechercher suivant** ou **Rechercher précédent**. Une condition est une valeur, comme **Ann** (le texte commence par ce mot ; **?** et **\*** remplacent des lettres), ou une valeur précédée d'un signe : **>100**, **<=5**, **<>0**, **=Oslo**. Une ligne doit répondre à toutes les conditions saisies. Appuyez sur **Formulaire** pour revenir, ou sur **Effacer** pour recommencer. Tant que des critères sont définis, **Rechercher suivant** et **Rechercher précédent** ignorent les lignes qui ne les respectent pas.
- **Fermer** enregistre la ligne et ferme le formulaire.

Chaque ligne que vous modifiez, ajoutez ou supprimez constitue une étape, si bien que **Annuler** dans la feuille la rétablit en une seule fois.

## Trier et filtrer

Le groupe **Trier et filtrer** propose les mêmes commandes que le menu **Trier et filtrer** de l'onglet Accueil. Voir [Trier et filtrer](sort-filter).

## Convertir du texte en colonnes

Utilisez cette commande lorsqu'une colonne contient plusieurs morceaux de texte que vous voulez placer dans des colonnes distinctes, comme « Martin, Léa, 31 ».

1. Sélectionnez les cellules d'**une seule** colonne.
2. Choisissez **Convertir du texte en colonnes** dans l'onglet **Données**.
3. Choisissez la manière de scinder le texte :
   - **Scinder selon un séparateur** : cochez les signes qui séparent les morceaux : **Tabulation**, **Point-virgule**, **Virgule**, **Espace**, ou **Autre**, où vous saisissez votre propre signe. **Traiter les séparateurs consécutifs comme un seul** évite que deux virgules à la suite ne produisent un élément vide. **Texte entre guillemets** indique le signe qui entoure un élément qui ne doit pas être scindé, comme « Lee, Bo ». À l'intérieur des guillemets, deux signes à la suite correspondent à un seul.
   - **Scinder à des positions fixes** : saisissez les positions où une nouvelle colonne commence, en comptant les caractères à partir de 1. Par exemple, 5, 12 démarre une nouvelle colonne au cinquième et au douzième caractère.
4. Choisissez le type de chaque élément : **Standard** lit les nombres et les dates comme si vous les aviez saisis, et **Texte** conserve chaque élément tel quel, si bien que « 007 » reste « 007 ».
   Pour traiter un élément différemment, saisissez son numéro dans **Élément** et choisissez sa lecture : **Identique à ci-dessus**, **Tel quel**, **Texte**, une date écrite **mois, jour, année**, **jour, mois, année**, ou **année, mois, jour**, ou **Ignorer**, qui ne place cet élément nulle part. Le premier élément porte le numéro 1. Un élément de date peut avoir le mois sous forme de nom (**5 mars 2024**, **March 5, 2024**), en anglais ou dans votre langue, peut être séparé par /, -, un point, une virgule ou des espaces, et peut être suivi d'une heure (**10:30**, **10:30:45**, ou **10:30 PM**). Un élément qui n'est pas une date dans l'ordre choisi (mois 13, jour inexistant, année qui n'a ni deux ni quatre chiffres, ou heure incohérente) est conservé en texte, tel qu'il a été saisi ; il n'est jamais lu dans un autre ordre.
5. Dans **Placer les éléments à partir de**, saisissez la première cellule des éléments. Elle vaut d'abord la première cellule sélectionnée.
6. La zone sous les choix montre les premières lignes scindées selon votre choix. Appuyez sur **OK**.

Les éléments sont placés dans les cellules à droite de la première cellule, et remplacent ce qui s'y trouvait. Convertir du texte en colonnes est une étape que vous pouvez annuler.

## Supprimer les doublons

Utilisez cette commande pour ne conserver que la première ligne de chaque groupe de lignes répétées.

1. Sélectionnez les cellules de la liste, ou une seule cellule de celle-ci. JeffCrunch prend tout le bloc de données autour d'une cellule unique.
2. Choisissez **Supprimer les doublons**.
3. Cochez **Mes données ont une ligne d'en-tête** si la première ligne contient des noms. Cette ligne est conservée, et elle n'est pas comparée.
4. Cochez les colonnes qui doivent être identiques pour que deux lignes soient considérées comme des doublons. Deux lignes ne sont des doublons que si toutes les colonnes cochées sont identiques. Les majuscules et les minuscules sont considérées comme identiques, et une formule compte pour la valeur qu'elle donne.
5. Appuyez sur **OK**. La boîte indique combien de lignes ont été supprimées et combien en restent.

Les lignes situées sous une ligne supprimée remontent à l'intérieur des cellules sélectionnées, avec leurs formats et leurs formules. Les cellules sous la sélection ne bougent pas. Les lignes vides laissées au bas de la sélection sont effacées. Supprimer les doublons est une étape que vous pouvez annuler.

## Valeur cible

Utilisez cette commande lorsque vous connaissez le résultat voulu, mais pas le nombre qui le produit. Par exemple, une cellule de mensualité contient une formule qui utilise un taux d'intérêt, et vous voulez que la mensualité soit de 500. Valeur cible essaie des nombres dans la cellule du taux jusqu'à ce que la mensualité atteigne 500.

1. Choisissez **Valeur cible** dans l'onglet **Données**.
2. Dans **Cellule contenant la formule**, saisissez la cellule qui contient la formule, comme B3. Elle vaut d'abord la cellule sélectionnée.
3. Dans **Valeur souhaitée**, saisissez le résultat que la formule doit donner.
4. Dans **Cellule à modifier**, saisissez la cellule que Valeur cible peut modifier, comme B1. Elle doit contenir un nombre, et non une formule.
5. Appuyez sur **OK**.

Si Valeur cible trouve un nombre, celui-ci reste dans la cellule à modifier, et la barre d'état indique sa valeur. Sinon, rien ne change et vous en êtes averti. Essayez une autre valeur de départ dans la cellule à modifier, et vérifiez que la formule utilise bien cette cellule. Valeur cible est une étape que vous pouvez annuler.

## Gestionnaire de scénarios

Un scénario est un jeu de valeurs nommé pour certaines cellules. Utilisez les scénarios pour tester des hypothèses (« que se passe-t-il si ») sur une même feuille. Par exemple, conservez un scénario « Ventes faibles » et un scénario « Ventes fortes » pour les mêmes cellules de saisie, et affichez celui que vous voulez examiner.

1. Choisissez **Gestionnaire de scénarios** dans l'onglet **Données**.
2. Appuyez sur **Ajouter**. Saisissez un nom, comme Ventes fortes. Dans **Cellules modifiables**, saisissez les cellules que le scénario définit, comme B1:B3 ou D5. Un scénario peut modifier jusqu'à 32 cellules. Les cellules que vous avez sélectionnées sont remplies pour vous. Chaque cellule commence avec la valeur qu'elle contient actuellement. Saisissez dans le tableau la valeur que ce scénario doit utiliser, puis appuyez sur **OK**.
3. Choisissez un scénario dans la liste et appuyez sur **Afficher** pour placer ses valeurs dans les cellules. Un double-clic sur un nom fait de même. Appuyez sur **Modifier** pour changer son nom, son commentaire ou ses valeurs. Appuyez sur **Supprimer** pour le retirer.

Afficher, Ajouter, Modifier et Supprimer sont chacun une étape que vous pouvez annuler.

**Synthèse** place tous les scénarios côte à côte sur une nouvelle feuille nommée Synthèse des scénarios. Elle demande les cellules de résultat, c'est-à-dire les cellules que vous voulez comparer, comme le total en B10. Pour chaque scénario, la synthèse affiche les valeurs des cellules modifiables et le résultat des cellules de résultat, calculé avec les valeurs de ce scénario. Une colonne nommée Valeurs actuelles indique l'état des cellules au moment où vous avez créé la synthèse. Vos propres cellules restent telles qu'elles étaient.

Les scénarios sont enregistrés dans le classeur. Un classeur créé par un autre programme conserve ses scénarios, que vous voyez ici. Une copie enregistrée au format .xls ancien ou au format .ods ne les contient pas, et l'enregistrement vous en informe.

## Sous-total

Utilisez cette commande pour placer une ligne de totaux sous chaque groupe de lignes ayant la même valeur dans une colonne, ainsi qu'un total général en bas. La liste doit avoir une ligne d'en-tête, et il est préférable de la trier selon la colonne de regroupement, afin que les valeurs identiques se suivent.

1. Sélectionnez une cellule de la liste.
2. Choisissez **Sous-total** dans le groupe **Plan** de l'onglet **Données**.
3. Dans **À chaque modification de**, choisissez la colonne qui regroupe les lignes, comme Région.
4. Dans **Utiliser la fonction**, choisissez le calcul : **Somme**, **Nombre**, **Moyenne**, **Max**, **Min**, et d'autres.
5. Dans **Ajouter un sous-total à**, cochez chaque colonne à totaliser.
6. Laissez **Remplacer les sous-totaux existants** coché pour remplacer les sous-totaux déjà présents.
7. **Récapitulatif sous les données** reprend la configuration du plan de la feuille. Laissez-le coché pour placer chaque ligne de total sous son groupe, ou décochez-le pour la placer au-dessus, avec le total général en haut. Appuyez sur **OK**.

Chaque ligne de total porte le nom « Total Est » (ou la valeur concernée) et contient une formule SOUS.TOTAL, si bien qu'elle ignore les autres lignes de total. Les lignes de chaque groupe sont regroupées, et vous pouvez utiliser les boutons 1, 2 et 3 à côté des lignes pour n'afficher que les totaux. Pour supprimer les totaux, rouvrez **Sous-total** et appuyez sur **Supprimer tout**. Si les totaux ont été placés de l'autre côté d'une feuille qui avait déjà ses propres groupes, la barre d'état indique que ces groupes ont désormais leurs lignes récapitulatives de ce côté, et **Supprimer tout** rétablit le côté tel qu'il était avant le premier sous-total, sauf si vous l'avez modifié depuis. Lorsque les totaux sont au-dessus, les boutons du plan se placent sur les lignes de total, si bien qu'un bouton plus ou moins à côté de « Total Est » affiche ou masque les lignes Est situées en dessous. Si vous décochez **Remplacer les sous-totaux existants**, les nouveaux totaux doivent se placer du même côté que ceux déjà présents. Sinon, rien n'est modifié, et un message le signale. Ajouter ou supprimer des sous-totaux est une étape que vous pouvez annuler.

## Filtre avancé

Les boutons de filtre sélectionnent les lignes colonne par colonne. **Avancé** (dans le groupe **Trier et filtrer**) vous permet d'écrire les conditions dans la feuille, aussi longues que nécessaire.

1. À côté de la liste, copiez les en-têtes des colonnes à tester dans une ligne de cellules vides.
2. Sous chaque en-tête, écrivez une condition. Les conditions placées sur la **même ligne** doivent être toutes vraies (c'est un « et »). Les conditions placées sur des **lignes différentes** sont des solutions de rechange : une ligne de la liste doit répondre à une seule de ces lignes (c'est un « ou »).
3. Choisissez **Avancé**. Vérifiez que **Plage de la liste** est la liste avec sa ligne d'en-tête, et saisissez les cellules de vos en-têtes et conditions dans **Plage des conditions**.
4. Choisissez **Masquer les autres lignes de la liste**, ou **Copier les lignes à un autre emplacement** et saisissez la première cellule de la destination, comme H1. Cochez **Ignorer les lignes en double** pour ne copier qu'une occurrence de chacune.
5. Appuyez sur **OK**.

Comment écrire une condition :

- Un mot, comme **An**, sélectionne le texte qui commence par lui. Les majuscules et les minuscules sont considérées comme identiques. **?** remplace un caractère quelconque et **\*** une suite quelconque de caractères.
- Un nombre sélectionne les cellules qui lui sont égales.
- **=Ann** sélectionne le texte qui est exactement Ann. **=** seul sélectionne les cellules vides.
- **>**, **>=**, **<**, **<=**, et **<>** (différent de) placés devant un nombre ou un mot le comparent, comme **>25**. **<>** seul sélectionne les cellules non vides.

Une ligne de conditions vide sélectionne toutes les lignes. Pour afficher de nouveau les lignes masquées, choisissez **Effacer**. Une copie est faite immédiatement et ne change pas lorsque la liste change. Le filtre avancé est une étape que vous pouvez annuler.

## Validation des données

Utilisez cette commande pour définir ce qui peut être saisi dans certaines cellules, afin qu'une saisie incorrecte soit bloquée ou contestée.

1. Sélectionnez les cellules.
2. Choisissez **Validation des données** dans le groupe **Outils de données** de l'onglet **Données**.
3. Dans l'onglet **Paramètres**, choisissez ce qu'il faut **Autoriser** : **Toute valeur** (aucune règle), **Nombre entier**, **Décimal**, **Liste**, **Date**, **Heure**, **Longueur du texte**, ou **Personnalisé**.
4. Pour un nombre, une date, une heure ou une longueur de texte, choisissez **Données** (**compris entre**, **non compris entre**, **égal à**, etc.) et saisissez les limites. Une limite peut être une valeur ou une formule qui commence par =.
5. Pour une **Liste**, saisissez les choix séparés par des points-virgules, comme Rouge;Vert;Bleu, ou saisissez une plage de cellules après =, comme =$A$1:$A$5. La cellule affiche alors une flèche avec les choix. Décochez **Liste déroulante dans la cellule** pour masquer la flèche.
6. Pour **Personnalisé**, saisissez une formule qui commence par =. La saisie est autorisée lorsque la formule est vraie.
7. **Ignorer les blancs** laisse passer une cellule vide.

Dans l'onglet **Message de saisie**, cochez la case et saisissez un titre et un message. Ils s'affichent à côté de la cellule chaque fois qu'elle est sélectionnée.

Dans l'onglet **Alerte d'erreur**, choisissez ce qui se passe lorsqu'une saisie n'est pas autorisée. **Arrêt** la refuse. **Avertissement** demande si elle doit être conservée. **Information** prévient la personne et conserve la saisie. Saisissez un titre et un message pour l'alerte.

**Entourer les données non valides** (à côté de **Validation des données**) place un ovale rouge autour de chaque cellule de la feuille dont la valeur n'est pas autorisée par sa règle, comme un nombre saisi avant la règle, ou le résultat d'une formule. Un message indique si toutes les cellules sont correctes. Une cellule que vous corrigez perd son ovale. **Effacer les entourages de validation** retire tous les ovales.

**Effacer tout** supprime les règles des cellules sélectionnées. La nouvelle règle remplace toute règle que ces cellules avaient ; les autres cellules conservent les leurs. La modification des règles est une étape que vous pouvez annuler, et les règles sont enregistrées dans le fichier.

## Consolider

Utilisez cette commande pour combiner des plages semblables, comme un même tableau présent sur plusieurs feuilles, en un seul tableau.

1. Choisissez **Consolider** dans le groupe **Outils de données** de l'onglet **Données**.
2. Choisissez la **Fonction** à appliquer, comme **Somme** ou **Moyenne**.
3. Saisissez une plage dans la zone et appuyez sur **Ajouter**. Utilisez **Feuil2!A1:C10** pour une plage située sur une autre feuille. Ajoutez chaque plage à combiner. Sélectionnez une plage dans la liste et appuyez sur **Supprimer** pour la retirer.
4. Si les plages ont des noms dans leur première ligne, cochez **La ligne du haut contient les noms de colonnes**. Si elles ont des noms dans leur première colonne, cochez **La colonne de gauche contient les noms de lignes**.
5. Dans **Placer le résultat à**, saisissez la première cellule du résultat.
6. Cochez **Créer des liens vers les données source** si chaque résultat doit être une formule qui lit ses cellules sources, afin qu'il change lorsqu'elles changent. Sans cette case, les résultats sont des nombres simples.
7. Appuyez sur **OK**.

Sans noms cochés, la cellule située au même endroit dans chaque plage est combinée (la première cellule de chaque plage, puis la deuxième, et ainsi de suite). Avec les noms cochés, les cellules qui ont les mêmes noms sont combinées, où qu'elles se trouvent dans chaque plage, et un nom présent seulement dans certaines plages obtient tout de même une ligne ou une colonne. Consolider est une étape que vous pouvez annuler.

## Feuille de prévision

La feuille de prévision crée une nouvelle feuille contenant un tableau et un graphique de valeurs futures, calculés à partir d'une chronologie et d'une série de valeurs. Elle repère la tendance et la saison qui se répète dans les valeurs, et ajoute une bande à l'intérieur de laquelle les valeurs futures sont susceptibles de rester.

1. Sélectionnez la chronologie et les valeurs, deux colonnes côte à côte (la chronologie d'abord). La chronologie est constituée de dates ou de nombres espacés régulièrement, comme chaque mois ou tous les 5 éléments. Une première ligne de noms est ignorée.
2. Choisissez **Feuille de prévision** dans le groupe **Prévision** de l'onglet **Données**.
3. Une image montre la prévision et change lorsque vous modifiez les choix. Choisissez **Graphique en courbes** ou **Graphique en colonnes**.
4. Réglez les choix :
   - **Plage de la chronologie** et **Plage des valeurs** sont les cellules à lire. Saisissez d'autres cellules ici si la sélection était incorrecte.
   - **Début de la prévision** est vide pour commencer après le dernier point. Une date ou un nombre antérieur au dernier point démarre la prévision à cet endroit et n'utilise que les points qui le précèdent, ce qui vous permet de comparer la prévision à ce qui s'est réellement passé.
   - **Fin de la prévision** est le dernier moment à prévoir. Au maximum 10 000 points sont prévus.
   - **Intervalle de confiance** indique le degré de certitude de la bande, 95 % par défaut.
   - **Saisonnalité** est déterminée en examinant les valeurs, ou vous pouvez fixer la longueur de la saison en points, ou choisir aucune. Les valeurs doivent couvrir deux saisons complètes.
   - **Compléter les points manquants par** indique ce que reçoit un moment sans valeur : une droite entre ses voisins, ou zéro.
   - **Regrouper les doublons à l'aide de** indique comment les valeurs d'un même moment sont combinées : Moyenne, Nombre, NBVAL, Max, Médiane, Min ou Somme.
   - **Inclure les statistiques de prévision** ajoute un tableau d'Alpha, Bêta, Gamma, MASE, SMAPE, MAE et RMSE, qui indiquent dans quelle mesure la prévision correspond aux valeurs.
5. Si quelque chose ne va pas, la boîte de dialogue l'explique en termes simples (étapes inégales, trop peu de points, texte dans les valeurs), et **Créer** reste inactif.
6. Appuyez sur **Créer**.

La nouvelle feuille est placée avant celle où vous étiez. Son tableau comporte les colonnes Chronologie, Valeurs, Prévision, Borne inférieure de l'intervalle de confiance et Borne supérieure de l'intervalle de confiance. La prévision et les bornes sont des formules qui utilisent `PREVISION.ETS` et `PREVISION.ETS.CONFIANCE` sur les colonnes Chronologie et Valeurs du tableau, si bien qu'elles sont recalculées lorsque vous modifiez une valeur. Le graphique affiche les valeurs, la prévision et la bande. La feuille de prévision est une étape que vous pouvez annuler.

Les nombres peuvent différer de quelques pour cent de ceux des autres tableurs, qui utilisent leur propre méthode d'ajustement du lissage ; et une prévision qu'un fichier contient déjà conserve les valeurs enregistrées dans ce fichier, tant que les données qu'elle lit ne sont pas modifiées.

Un fichier comportant plus de 1 000 000 de points n'est pas utilisé.
