# Outils de données

<!-- keywords: prévision, feuille de prévision, valeurs futures, intervalle de confiance, saisonnalité, tendance, lissage, formulaire, formulaire de données, saisie de données, enregistrement, enregistrements, nouvel enregistrement, rechercher suivant, rechercher précédent, critères, gestionnaire de scénarios, scénarios, simulation, analyse de scénarios, synthèse des scénarios, que se passe-t-il si, données, onglet données, convertir du texte en colonnes, scinder, séparateur, virgule, tabulation, largeur fixe, supprimer les doublons, valeur cible, sous-total, totaux, filtre avancé, conditions, validation des données, entourer les données non valides, ovale rouge, effacer les entourages de validation, consolider, combiner les plages, autoriser, liste, liste déroulante, message de saisie, alerte d'erreur, lignes répétées, unique, fichier texte, csv, à partir du texte, colonnes, délimiteur, guillemets, modifier les liens, actualiser les valeurs, changer la source, liens, externe, source, rompre le lien, vérifier l'état, ouvrir la source -->

L'onglet **Données** regroupe les outils qui travaillent sur une liste de valeurs : obtenir du texte depuis un fichier, trier une liste, répartir un texte en colonnes et supprimer les lignes répétées.

## À partir de texte/CSV

**À partir de texte/CSV** ouvre un fichier texte (.csv, .tsv ou .txt). C'est la même chose que **Ouvrir un fichier texte** dans l'onglet Fichier. JeffCrunch demande comment le fichier est réparti en colonnes et ce que contient chaque colonne, puis l'affiche dans un nouveau classeur. La même fenêtre s'ouvre lorsque vous ouvrez un fichier texte ou utilisez **Coller l'importation de texte**.

La fenêtre devine le contenu de chaque colonne à partir des 200 premières lignes du fichier et affiche cette supposition dans la zone située au-dessus de la colonne. Modifiez toute colonne avant d'ouvrir le fichier. Un type que vous modifiez n'est jamais remplacé par une supposition ultérieure, même si vous changez ensuite le séparateur. La supposition ne fait que trois choses à une colonne : elle la laisse **Tel quel**, c'est-à-dire la façon dont un fichier est lu lorsque rien n'est deviné ; elle la met en **Texte** pour la protéger ; ou elle lui donne des dates dans un ordre que les valeurs confirment. Voici les règles :

- Une colonne reste **Tel quel** lorsque Tel quel lit correctement ses valeurs : nombres, vrai et faux, heures, dates écrites avec des noms de mois, nombres signés comme -5 et +3, mots et numéros de version comme 1.13.2. Les modifier ne ferait qu'empirer les choses.
- Une colonne est une **date** uniquement lorsque chaque valeur comporte une année à quatre chiffres (ou est une date complète comme 2024-05-13) et se lit comme une date dans un seul ordre (mois, jour, année ; jour, mois, année ; ou année, mois, jour). Ses dates s'affichent comme les dates que vous saisissez. Lorsque plusieurs ordres conviennent à toutes les valeurs, comme 05/06/2024, la colonne reste en **Texte**, la fenêtre la signale, et vous choisissez l'ordre dans sa zone.
- Les valeurs à trois nombres sans année à quatre chiffres, comme 1.13.2 ou 13.05.24, ne sont jamais transformées en dates par la supposition. Si Tel quel les garderait comme texte, la colonne reste Tel quel ; si Tel quel les transformerait en dates, la colonne passe en **Texte**. Dans les deux cas, la fenêtre signale une colonne qui pourrait contenir des dates à deux chiffres d'année, afin que vous choisissiez un ordre.
- Une colonne est en **Texte** lorsqu'une valeur commence par un zéro suivi d'autres chiffres, comporte plus de 15 chiffres, lorsqu'un signe plus précède sept chiffres ou plus (un numéro de téléphone), ou lorsqu'un exposant comme 1E5 se trouve à côté d'autres valeurs.
- Une valeur qui commence par un signe égal est traitée par la case **Lire les formules**. Lorsque la case est cochée, la colonne reste Tel quel afin que la valeur soit lue comme une formule. Lorsqu'elle n'est pas cochée, la colonne est en **Texte**.
- Cochez **La première ligne contient les noms de colonnes** : la première ligne n'est alors pas utilisée pour la supposition. La fenêtre la coche lorsque la première ligne est du texte au-dessus de nombres ou de dates.
- Les colonnes au-delà de la 100e sont importées en tant que texte.

Seules les 200 premières lignes sont examinées ; une valeur plus bas peut donc surprendre. Dans une colonne de dates, une valeur plus bas qui ne correspond pas à une date dans l'ordre choisi est importée en tant que texte, jamais en tant que mauvaise date. Dans une colonne Texte, chaque valeur est importée telle qu'elle est écrite. Dans une colonne Tel quel, une valeur plus bas est lue comme Tel quel la lirait partout ailleurs.

**Coller l'importation de texte** insère le texte comme si vous l'aviez saisi, avec vos propres séparateurs décimal et de milliers ; sa fenêtre ne comporte donc pas de zones pour ces séparateurs, et la supposition lit le texte comme le fait le collage. La fenêtre d'un fichier, elle, les comporte.

## À partir d'un fichier

**À partir d'un fichier**, dans le groupe **Obtenir des données**, charge les lignes d'un fichier JSON, d'un fichier XML ou d'un autre classeur sous forme de tableau. Seul un fichier situé sur cet ordinateur peut être chargé. Une adresse web ou un fichier situé sur un autre ordinateur est refusé.

1. Cliquez sur **À partir d'un fichier**, puis sur **Parcourir** et choisissez le fichier. Les premières lignes s'affichent immédiatement, avec le type que JeffCrunch a trouvé pour chaque colonne d'après ces premières lignes : nombre, date, vrai ou faux, ou texte. Le fichier entier est vérifié au chargement, si bien qu'une colonne peut finalement être en texte. Rien ne change dans la feuille tant que vous ne cliquez pas sur **Charger**.
2. Lorsque le fichier contient plusieurs listes, choisissez celle à charger. Dans un fichier JSON, c'est une liste d'éléments aux valeurs nommées, comme `$.items`. Dans un fichier XML, c'est un élément qui se répète, comme `/feed/entry`. Dans un classeur, c'est une feuille, un tableau ou une plage nommée.
3. Un élément JSON contenu dans un autre élément devient une colonne nommée `externe.interne`, jusqu'à quatre niveaux. Une liste de valeurs simples est regroupée dans une cellule (les 10 000 premières valeurs), ou répartie sur des colonnes (les 16 premières), selon votre choix. En XML, les attributs et les éléments enfants deviennent des colonnes. Deux valeurs différentes ne partagent jamais une colonne : lorsque deux noms seraient identiques, le second reçoit un numéro ajouté ou, en XML, son préfixe, et une note le signale. Un nom répété dans un même élément JSON conserve sa dernière valeur, et une note le signale. Un nombre trop grand ou trop petit pour une cellule est conservé en tant que texte, tel qu'écrit, et un caractère qui ne peut pas être lu est remplacé par un signe de substitution ; ces deux cas sont signalés dans une note.
4. Cochez **Charger chaque colonne en tant que texte** pour conserver chaque valeur telle qu'elle est écrite. Une colonne de nombres commençant par un zéro, comme 007, est toujours conservée en tant que texte.
5. Saisissez la cellule où placer le tableau, puis cliquez sur **Charger**. Si le tableau recouvrirait des cellules non vides, JeffCrunch demande confirmation avant de les remplacer. S'il n'y a pas assez de place, ou si la feuille est protégée, vous êtes averti et rien ne change.

Le tableau constitue une étape d'**Annuler**. Il mémorise le fichier et vos choix. Pour relire le fichier, cliquez dans une cellule du tableau puis sur **Actualiser** dans l'onglet Données. **Actualiser tout** est le grand bouton à côté : il relit tous les tableaux créés par À partir d'un fichier, puis actualise tous les tableaux croisés dynamiques, le tout en une seule étape d'Annuler. Le tableau s'agrandit ou se réduit selon les lignes du fichier. Les colonnes que vous ajoutez à côté du tableau restent : une formule recopiée vers le bas est reproduite dans les nouvelles lignes, et les lignes qui ont disparu du fichier disparaissent aussi du tableau. Si le fichier est introuvable ou ne peut pas être lu, vous êtes averti et rien ne change. Si les colonnes du fichier ont changé, vous êtes informé de celles qui manquent ou qui sont nouvelles, et rien ne change. Recréez le tableau avec À partir d'un fichier, ou rétablissez les colonnes dans le fichier.

Le lien vers le fichier est conservé dans le tableau, dans un classeur `.xlsx` enregistré, dans une partie que les autres programmes ignorent. Le lien contient le chemin complet du fichier sur cet ordinateur ; quiconque reçoit le classeur peut donc lire ce chemin. Pour le supprimer avant de partager le classeur, utilisez **Inspecter**, puis **Liens vers les fichiers de données**, puis **Supprimer**. Une copie enregistrée dans un autre type de fichier ne le conserve pas, et **Vérifier la compatibilité** le signale. **Inspecter** liste les liens sous **Liens vers les fichiers de données** et peut les supprimer. Les tableaux et leurs cellules restent en place.

Les fichiers sont lus avec des limites : un fichier de 64 Mo au plus, 200 000 lignes, 256 colonnes et 32 767 caractères par cellule. Un XML comportant une déclaration de type de document ou des entités est refusé. Tout élément coupé par une limite est signalé.

## Requêtes et connexions

**Requêtes et connexions**, dans le groupe **Obtenir des données**, liste chaque tableau créé par À partir d'un fichier. Chaque ligne indique le nom de la requête, le fichier lu, la date de sa dernière exécution, le nombre de lignes obtenues et si elle peut être exécutée. Sélectionnez une ligne et cliquez sur **Actualiser** pour relire son fichier, ou cliquez sur **Actualiser tout** pour toutes les requêtes qui peuvent être exécutées. Une requête peut comporter des étapes, comme choisir des colonnes, filtrer des lignes, trier ou convertir une colonne en nombre ou en date. Actualiser les exécute de nouveau sur le fichier tel qu'il est maintenant. Si une étape ne peut pas s'exécuter, vous êtes informé de l'étape et de la raison, et le tableau conserve ses anciennes données. Une requête enregistrée par une version plus récente du programme est listée, ne peut pas être exécutée, et reste enregistrée telle quelle. Une requête qui ne peut pas être lue est également listée, avec un message le signalant.

Sélectionnez une ligne et cliquez sur **Modifier** (ou cliquez dans une cellule du tableau et utilisez **Modifier la requête** dans **Outils de tableau**) pour voir et modifier les étapes. La fenêtre liste les étapes dans l'ordre et affiche les 1 000 premières lignes du fichier après l'étape choisie. Cliquez sur l'en-tête d'une colonne, ou appuyez sur la touche Menu dans une cellule, pour ajouter une étape pour cette colonne : la supprimer, choisir des colonnes, la renommer, filtrer les lignes, trier ou modifier son type. **Renommer l'étape**, **Modifier les paramètres de l'étape**, **Supprimer l'étape**, **Monter** et **Descendre** modifient la liste ; une étape qui ne peut pas s'exécuter indique pourquoi sous elle, et les étapes qui la suivent sont estompées ; les lignes affichées sont celles qui suivent la dernière étape exécutée. **Fermer et charger** relit le fichier à travers les étapes et place les lignes dans le tableau, en une seule étape d'Annuler ; **Annuler** ne modifie rien. La fenêtre demande confirmation avant de lire un fichier depuis un classeur ouvert, comme le fait **Actualiser**.

Une formule, un graphique ou une autre plage situés à côté ou sous le tableau d'une requête lisent les cellules à leur emplacement, et non les lignes vues à l'origine. Ainsi, après une étape ou un **Actualiser** qui modifie le nombre de lignes ou leur contenu, ils lisent ce qui se trouve alors dans ces cellules.

Lorsque vous ouvrez un classeur créé par quelqu'un d'autre, ses requêtes ne sont pas lues tant que vous ne l'avez pas demandé. La première fois que vous cliquez sur **Actualiser** ou **Actualiser tout** pour une requête d'un classeur ouvert, une boîte affiche le chemin complet du fichier que le classeur demande à lire. Cliquez sur **Lire le fichier** uniquement si vous faites confiance à l'origine du classeur. **Ne pas lire** laisse tout tel quel. Après avoir cliqué sur **Lire le fichier**, la fenêtre ne demande plus rien au sujet de ce même fichier tant que vous ne l'avez pas fermée. La réponse n'est jamais enregistrée dans le classeur. Si vous avez choisi **Mettre à jour** dans **Options > Sécurité**, JeffCrunch mémorise aussi le couple (ce classeur et ce fichier) dans vos propres paramètres, et **Tout oublier** à cet endroit l'efface. Une requête que vous avez créée vous-même avec **À partir d'un fichier** est lue sans demande.

**Modifier le type** convertit une colonne en texte, en nombre ou en date. Un nombre peut comporter un séparateur décimal et un séparateur de milliers, comme 1.234,5 ou 1,234.5. Un séparateur de milliers n'est reconnu qu'entre des groupes de trois chiffres ; 12,34 n'est donc pas lu comme 1234. Une date est lue dans l'ordre que vous choisissez, avec quatre chiffres pour l'année. Les années à deux chiffres, un nombre négatif entre parenthèses comme (5) et un pourcentage comme 5 % ne sont pas lus. L'étape s'arrête, indique la valeur et sa ligne, et le tableau conserve ses anciennes données. Les filtres et les tris placent les nombres d'abord, puis les dates écrites année-mois-jour, puis le texte, et les cellules vides en dernier. Un filtre qui compare un nombre avec du texte ou une date ne conserve rien.

## Modifier les liens

Si un classeur contient des formules qui lisent un autre classeur (comme `='[Prix.xlsx]Feuil1'!A1`), **Modifier les liens**, dans le groupe **Obtenir des données**, liste ces autres classeurs, appelés sources. Chaque ligne indique où se trouve la source et son état. Tant que le classeur n'est pas rouvert avec ses sources, il affiche les nombres que son fichier a enregistrés à partir d'elles.

- **Vérifier l'état** recherche chaque source sur cet ordinateur et indique **Trouvée**, ou indique qu'elle n'a pas été trouvée. Une source située sur le web n'est jamais récupérée : son état indique **Non actualisé**, et **Actualiser les valeurs** ainsi que **Changer la source** vers une adresse web ne changent rien ; les valeurs enregistrées dans le fichier sont affichées. Le lien est conservé tel qu'il était lors de l'enregistrement.
- **Actualiser les valeurs** lit la source choisie sur cet ordinateur et donne à chaque cellule qui n'est qu'une référence à l'une de ses cellules la valeur que celle-ci a maintenant. Une cellule qui fait davantage avec la valeur, comme `=[1]Prix!A1*2`, conserve le nombre que son fichier avait enregistré ; le message sous la liste indique combien de cellules ont été mises à jour et combien ne l'ont pas été. Actualiser les valeurs constitue une seule étape, si bien qu'**Annuler** rétablit les anciennes valeurs. Les nouvelles valeurs sont aussi écrites dans la partie du fichier réservée au lien lors de l'enregistrement, afin que le classeur les affiche à sa prochaine ouverture, même lorsque la source n'est pas présente.
- **Changer la source** vous permet de choisir un autre fichier pour le lien sélectionné, par exemple lorsque le classeur a été déplacé. Les formules restent telles quelles. Le nouvel emplacement est écrit dans le fichier à l'enregistrement, et **Annuler** annule ce changement.
- **Ouvrir la source** ouvre la source choisie dans une nouvelle fenêtre, lorsqu'elle peut être trouvée.
- **Rompre le lien** transforme chaque cellule qui lit la source choisie en la valeur qu'elle affiche maintenant, et un nom qui désignait un emplacement dans cette source en **#REF!**. JeffCrunch demande d'abord confirmation. Rompre le lien est une seule étape, si bien qu'**Annuler** rétablit les formules, les noms et les liens, jusqu'à l'enregistrement du classeur. Lorsqu'il ne reste plus aucun lien, le fichier est enregistré sans les parties qui les contenaient.

### Saisir un lien vers un autre classeur

Vous pouvez saisir le nom d'un classeur dans une formule, comme `=[Prix.xlsx]Feuil1!A1*10`, ou avec un dossier, comme `='Budgets/[Prix.xlsx]Feuil1'!A1` ou `='/home/moi/Budgets/[Prix.xlsx]Feuil1'!A1`. Si ce classeur est ouvert, la formule le lit. S'il n'est pas ouvert, JeffCrunch cherche dans le dossier de ce classeur (ou dans le dossier que vous avez saisi), et rien n'est lu tant qu'une boîte ne vous montre pas le chemin complet du fichier et que vous ne cliquez pas sur **Lire le fichier**. Si vous cliquez sur **Ne pas lire**, ou si le fichier est introuvable, la formule n'est pas saisie et un message indique pourquoi. Un classeur que vous n'avez pas encore enregistré n'a pas de dossier : enregistrez-le d'abord. La réponse est mémorisée de la même façon que pour les liens d'un classeur ouvert (voir Sécurité). Une adresse web n'est jamais lue, et un classeur situé sur un autre ordinateur n'est pas lu depuis une formule : utilisez **Modifier les liens** pour cela. Un classeur ouvert à partir d'une copie de sauvegarde créée par JeffCrunch après un plantage ne lit jamais ses liens à l'ouverture ; les valeurs enregistrées sont affichées, et **Actualiser les valeurs** ne se lance que si vous le demandez. Seul ce que vous saisissez vous-même, dans une cellule ou dans le formulaire de données, peut poser cette question : une valeur enregistrée dans un scénario, un contrôle de formulaire ou une liste ne crée jamais de lien vers un classeur qui n'est pas ouvert, et rien n'est demandé ni lu pour elle. Une adresse web, un fichier situé sur un autre ordinateur et un nom que ce programme ne lit pas (comme `CON` ou un nom commençant par `\\?\`) ne sont jamais lus depuis une formule ; le message n'affiche que le début et la fin d'un nom très long.

## Formulaire

**Formulaire** (dans le groupe **Outils de données**, et dans la zone de recherche) affiche une ligne d'une liste à la fois, dans un petit formulaire. Une liste est un tableau, ou une plage de cellules dont la première ligne contient les noms et dont chaque nom est suivi d'une ligne de données. Cliquez d'abord sur une cellule quelconque de la liste.

- Chaque zone correspond à une colonne, identifiée par le nom de la ligne du haut. Saisissez dans une zone pour modifier la valeur. Une zone grisée contient une formule : le formulaire affiche le résultat, et vous modifiez la formule dans la feuille.
- **Rechercher suivant** et **Rechercher précédent** passent à la ligne suivante et à la ligne précédente. Passer à une autre ligne, ou appuyer sur **Entrée**, enregistre ce que vous avez saisi dans celle-ci.
- **Nouveau** affiche un formulaire vide. Remplissez-le, puis appuyez de nouveau sur **Nouveau**, sur **Rechercher suivant** ou sur **Fermer**. La ligne est ajoutée sous la dernière ligne de la liste. Un tableau s'agrandit d'une ligne. Si une cellule située sous la liste n'est pas vide, le formulaire vous le signale et n'ajoute rien.
- **Supprimer** retire la ligne affichée, après confirmation. Les lignes situées dessous remontent. Un tableau conserve toujours au moins une ligne de données. Une ligne masquée, ou masquée par un filtre, n'est pas affichée dans le formulaire, n'est pas comptée et n'est jamais supprimée par lui. Si la liste est trop longue pour être parcourue entièrement, le formulaire indique qu'il n'affiche que les premières lignes.
- **Restaurer** annule ce que vous avez saisi dans cette ligne, avant de la quitter.
- **Critères** vous permet de rechercher des lignes. Saisissez une condition dans une ou plusieurs zones, puis appuyez sur **Rechercher suivant** ou **Rechercher précédent**. Une condition est une valeur, comme **Ann** (le texte correspond au début du mot, et **?** et ***** représentent des caractères), ou une valeur précédée d'un signe : **>100**, **<=5**, **<>0**, **=Oslo**. Une ligne doit respecter toutes les conditions saisies. Appuyez sur **Formulaire** pour revenir, ou sur **Effacer** pour recommencer. Tant que des critères sont définis, **Rechercher suivant** et **Rechercher précédent** ignorent les lignes qui ne les respectent pas.
- **Fermer** enregistre la ligne et ferme le formulaire.

Chaque ligne que vous modifiez, ajoutez ou supprimez constitue une étape, si bien qu'**Annuler** dans la feuille la rétablit d'un seul coup.

## Trier et filtrer

Le groupe **Trier et filtrer** contient les mêmes commandes que le menu **Trier et filtrer** de l'onglet Accueil. Voir [Trier et filtrer](sort-filter).

## Convertir du texte en colonnes

Utilisez cette commande lorsqu'une colonne contient plusieurs éléments de texte que vous voulez placer dans des colonnes séparées, comme « Dupont, Anne, 31 ».

1. Sélectionnez les cellules d'**une seule** colonne.
2. Choisissez **Convertir du texte en colonnes** dans l'onglet **Données**.
3. Choisissez comment scinder le texte :
   - **Scinder à un séparateur** : cochez les signes qui séparent les éléments : **Tabulation**, **Point-virgule**, **Virgule**, **Espace** ou **Autre**, où vous saisissez votre propre signe. **Considérer les séparateurs consécutifs comme un seul** évite qu'une double virgule crée un élément vide. **Texte entre guillemets** indique le signe qui encadre un élément qui ne doit pas être scindé, comme « Lee, Bo ». À l'intérieur des guillemets, deux signes à la suite représentent un seul signe.
   - **Scinder à des positions fixes** : saisissez les positions où commence une nouvelle colonne, en comptant les caractères à partir de 1. Par exemple, 5, 12 commence une nouvelle colonne au cinquième et au douzième caractère.
4. Choisissez le type de chaque élément : **Standard** lit les nombres et les dates comme si vous les aviez saisis, et **Texte** conserve chaque élément tel quel, si bien que « 007 » reste « 007 ».
   Pour traiter différemment un élément, saisissez son numéro dans **Élément**, puis choisissez sa lecture : **Identique à ci-dessus**, **Tel quel**, **Texte**, une date écrite sous la forme **mois, jour, année**, **jour, mois, année** ou **année, mois, jour**, ou **Ignorer**, qui ne place cet élément nulle part. Le premier élément est le 1. Un élément de date peut avoir son mois écrit en toutes lettres (**5 mars 2024**, **mars 5, 2024**) en anglais ou dans votre langue, peut être séparé par /, -, un point, une virgule ou des espaces, et peut être suivi d'une heure (**10:30**, **10:30:45** ou **10:30 PM**). Un élément qui n'est pas une date dans l'ordre choisi (un mois 13, un jour inexistant, une année qui n'a pas deux ou quatre chiffres, ou une heure incohérente) est conservé en tant que texte, exactement tel qu'il a été saisi ; il n'est jamais lu dans un autre ordre.
5. Dans **Placer les éléments à partir de**, saisissez la première cellule des éléments. Elle correspond d'abord à la première cellule sélectionnée.
6. La zone située sous les choix affiche les premières lignes scindées comme vous l'avez choisi. Appuyez sur **OK**.

Les éléments sont placés dans les cellules à droite de la première cellule, et remplacent ce qui s'y trouvait. Convertir du texte en colonnes est une étape que vous pouvez annuler.

## Supprimer les doublons

Utilisez cette commande pour ne conserver que la première ligne de chaque groupe de lignes identiques.

1. Sélectionnez les cellules de la liste, ou une seule cellule de celle-ci. JeffCrunch prend tout le bloc de données autour d'une cellule unique.
2. Choisissez **Supprimer les doublons**.
3. Cochez **Mes données ont une ligne d'en-tête** si la première ligne contient des noms. Cette ligne reste et n'est pas comparée.
4. Cochez les colonnes qui doivent être identiques pour que deux lignes soient considérées comme des doublons. Deux lignes ne sont des doublons que lorsque toutes les colonnes cochées sont identiques. Les majuscules et les minuscules sont considérées comme identiques, et une formule compte pour la valeur qu'elle donne.
5. Appuyez sur **OK**. La boîte de dialogue indique combien de lignes ont été supprimées et combien en restent.

Les lignes situées sous une ligne supprimée remontent à l'intérieur des cellules sélectionnées, avec leur mise en forme et leurs formules. Les cellules situées sous la sélection ne bougent pas. Les lignes vides laissées en bas de la sélection sont effacées. Supprimer les doublons est une étape que vous pouvez annuler.

## Valeur cible

Utilisez cette commande lorsque vous connaissez le résultat souhaité, mais pas le nombre qui le produit. Par exemple, une cellule de mensualité contient une formule qui utilise un taux d'intérêt, et vous voulez que la mensualité soit de 500. La valeur cible essaie des nombres dans la cellule du taux jusqu'à ce que la mensualité soit de 500.

1. Choisissez **Valeur cible** dans l'onglet **Données**.
2. Dans **Cellule à calculer**, saisissez la cellule qui contient la formule, comme B3. Elle correspond d'abord à la cellule sélectionnée.
3. Dans **Valeur à atteindre**, saisissez le résultat que vous voulez obtenir avec la formule.
4. Dans **Cellule à modifier**, saisissez la cellule que la valeur cible peut modifier, comme B1. Elle doit contenir un nombre, et non une formule.
5. Appuyez sur **OK**.

Si la valeur cible trouve un nombre, celui-ci reste dans la cellule à modifier, et la barre d'état indique sa valeur. Si elle n'en trouve pas, rien ne change et vous êtes averti. Essayez un autre nombre de départ dans la cellule à modifier, et vérifiez que la formule utilise bien cette cellule. La valeur cible est une étape que vous pouvez annuler.

## Gestionnaire de scénarios

Un scénario est un ensemble de valeurs nommé, appliqué à certaines cellules. Utilisez les scénarios pour tester des hypothèses sur une même feuille. Par exemple, conservez un scénario « Ventes faibles » et un scénario « Ventes fortes » pour les mêmes cellules de saisie, et affichez celui que vous voulez examiner.

1. Choisissez **Gestionnaire de scénarios** dans l'onglet **Données**.
2. Appuyez sur **Ajouter**. Saisissez un nom, comme Ventes fortes. Dans **Cellules modifiables**, saisissez les cellules que le scénario définit, comme B1:B3 ou D5. Un scénario peut modifier jusqu'à 32 cellules. Les cellules que vous avez sélectionnées sont renseignées automatiquement. Chaque cellule commence avec la valeur qu'elle contient actuellement. Saisissez dans le tableau la valeur que ce scénario doit utiliser, puis appuyez sur **OK**.
3. Choisissez un scénario dans la liste et appuyez sur **Afficher** pour placer ses valeurs dans les cellules. Double-cliquer sur un nom fait de même. Appuyez sur **Modifier** pour changer son nom, son commentaire ou ses valeurs. Appuyez sur **Supprimer** pour l'enlever.

Afficher, Ajouter, Modifier et Supprimer constituent chacun une étape que vous pouvez annuler.

**Synthèse** place tous les scénarios côte à côte sur une nouvelle feuille nommée Synthèse des scénarios. Elle demande les cellules de résultat, c'est-à-dire les cellules que vous voulez comparer, comme le total en B10. Pour chaque scénario, la synthèse affiche les valeurs des cellules modifiables et le résultat des cellules de résultat, calculé avec les valeurs de ce scénario. Une colonne nommée Valeurs actuelles indique l'état des cellules au moment où vous avez créé la synthèse. Vos propres cellules restent telles qu'elles étaient.

Les scénarios sont enregistrés dans le classeur. Un classeur créé par un autre programme conserve ses scénarios, que vous voyez ici. Une copie enregistrée au format .xls plus ancien ou au format .ods ne les conserve pas, et l'enregistrement vous en avertit.

## Sous-total

Utilisez cette commande pour placer une ligne de totaux sous chaque groupe de lignes qui ont la même entrée dans une colonne, ainsi qu'un total général en bas. La liste doit avoir une ligne d'en-tête et être triée selon la colonne de regroupement, afin que les entrées identiques soient voisines.

1. Sélectionnez une cellule de la liste.
2. Choisissez **Sous-total** dans le groupe **Plan** de l'onglet **Données**.
3. Dans **À chaque modification de**, choisissez la colonne qui regroupe les lignes, comme Région.
4. Dans **Utiliser la fonction**, choisissez le calcul à effectuer : **Somme**, **Nb**, **Moyenne**, **Max**, **Min**, et d'autres.
5. Dans **Ajouter un sous-total à**, cochez chaque colonne à totaliser.
6. Laissez **Remplacer les sous-totaux existants** coché pour remplacer les sous-totaux déjà présents.
7. **Résumé sous les données** reprend l'option du plan de la feuille. Laissez-la cochée pour placer chaque ligne de total sous son groupe, ou décochez-la pour placer chaque ligne de total au-dessus de son groupe, avec le total général en haut. Appuyez sur **OK**.

Chaque ligne de total indique « Total Est » (ou l'entrée qu'elle concerne) et contient une formule SOUS.TOTAL, si bien qu'elle ignore les autres lignes de total. Les lignes de chaque groupe sont regroupées ; vous pouvez donc utiliser les boutons 1, 2 et 3 à côté des lignes pour n'afficher que les totaux. Pour supprimer les totaux, ouvrez de nouveau **Sous-total** et appuyez sur **Supprimer tout**. Si les totaux ont été placés de l'autre côté d'une feuille qui avait déjà ses propres groupes, la barre d'état indique que ces groupes ont désormais leurs lignes de résumé de ce côté, et Supprimer tout rétablit le côté tel qu'il était avant le premier sous-total, sauf si vous l'avez modifié entre-temps. Lorsque les totaux sont au-dessus, les boutons du plan se trouvent sur les lignes de total, si bien qu'un bouton plus ou moins à côté de « Total Est » affiche ou masque les lignes Est situées en dessous. Si vous décochez **Remplacer les sous-totaux existants**, les nouveaux totaux doivent être du même côté que ceux qui existent déjà. Sinon, rien n'est modifié, et un message l'indique. Ajouter ou supprimer des sous-totaux est une étape que vous pouvez annuler.

## Filtre avancé

Les boutons de filtre sélectionnent les lignes colonne par colonne. **Avancé** (dans le groupe **Trier et filtrer**) vous permet d'écrire les conditions dans la feuille, si longues soient-elles.

1. À côté de la liste, copiez les en-têtes des colonnes à tester dans une ligne de cellules vides.
2. Sous chaque en-tête, écrivez une condition. Les conditions situées sur la **même ligne** doivent être toutes vraies (c'est un « et »). Les conditions situées sur des **lignes différentes** sont des solutions de rechange : une ligne de la liste doit respecter une seule de ces lignes (c'est un « ou »).
3. Choisissez **Avancé**. Vérifiez que **Plage de la liste** correspond à la liste avec sa ligne d'en-tête, et saisissez dans **Plage des conditions** les cellules de vos en-têtes et de vos conditions.
4. Choisissez **Masquer les autres lignes de la liste**, ou **Copier les lignes à un autre emplacement**, puis saisissez la première cellule de l'emplacement, comme H1. Cochez **Ignorer les lignes en double** pour ne copier qu'une seule occurrence de chacune.
5. Appuyez sur **OK**.

Comment écrire une condition :

- Un mot, comme **An**, sélectionne le texte qui commence par ce mot. Les majuscules et les minuscules sont considérées comme identiques. **?** représente un caractère quelconque et ***** une suite quelconque de caractères.
- Un nombre sélectionne les cellules qui lui sont égales.
- **=Ann** sélectionne le texte qui est exactement Ann. **=** seul sélectionne les cellules vides.
- **>**, **>=**, **<**, **<=** et **<>** (différent de) placés devant un nombre ou un mot effectuent une comparaison, comme **>25**. **<>** seul sélectionne les cellules non vides.

Une ligne de conditions vide sélectionne toutes les lignes. Pour afficher de nouveau les lignes masquées, choisissez **Effacer**. Une copie est faite immédiatement et ne change pas lorsque la liste change. Filtre avancé est une étape que vous pouvez annuler.

## Validation des données

Utilisez cette commande pour définir ce qui peut être saisi dans certaines cellules, afin qu'une saisie incorrecte soit bloquée ou contestée.

1. Sélectionnez les cellules.
2. Choisissez **Validation des données** dans le groupe **Outils de données** de l'onglet **Données**.
3. Dans l'onglet **Paramètres**, choisissez ce qu'il faut **Autoriser** : **Toute valeur** (aucune règle), **Nombre entier**, **Décimal**, **Liste**, **Date**, **Heure**, **Longueur du texte** ou **Personnalisé**.
4. Pour un nombre, une date, une heure ou une longueur de texte, choisissez **Données** (**compris entre**, **non compris entre**, **égal à**, etc.) et saisissez les limites. Une limite peut être une valeur ou une formule qui commence par =.
5. Pour une **Liste**, saisissez les choix séparés par des virgules, comme Rouge,Vert,Bleu, ou saisissez une plage de cellules précédée de =, comme =$A$1:$A$5. La cellule affiche alors une flèche donnant accès aux choix. Décochez **Liste déroulante dans la cellule** pour masquer la flèche.
6. Pour **Personnalisé**, saisissez une formule qui commence par =. La saisie est autorisée lorsque la formule est vraie.
7. **Ignorer les blancs** laisse passer une cellule vide.

Dans l'onglet **Message de saisie**, cochez la case et rédigez un titre et un message. Ils s'affichent à côté de la cellule chaque fois qu'elle est sélectionnée.

Dans l'onglet **Alerte d'erreur**, choisissez ce qui se passe pour une saisie non autorisée. **Arrêt** la refuse. **Avertissement** demande s'il faut la conserver. **Information** prévient la personne et conserve la saisie. Rédigez un titre et un message pour l'alerte.

**Entourer les données non valides** (à côté de **Validation des données**) place un ovale rouge autour de chaque cellule de la feuille dont la valeur n'est pas autorisée par sa règle, comme un nombre qui était déjà là avant la règle, ou le résultat d'une formule. Un message vous indique si toutes les cellules sont correctes. Une cellule que vous corrigez perd son ovale. **Effacer les entourages de validation** supprime tous les ovales.

**Effacer tout** supprime les règles des cellules sélectionnées. La nouvelle règle remplace toute règle que les cellules sélectionnées avaient déjà ; les autres cellules conservent les leurs. La modification des règles est une étape que vous pouvez annuler, et les règles sont enregistrées dans le fichier.

## Consolider

Utilisez cette commande pour combiner des plages semblables, comme le même tableau présent sur plusieurs feuilles, en un seul tableau.

1. Choisissez **Consolider** dans le groupe **Outils de données** de l'onglet **Données**.
2. Choisissez la **Fonction** à appliquer, comme **Somme** ou **Moyenne**.
3. Saisissez une plage dans la zone et appuyez sur **Ajouter**. Utilisez **Feuil2!A1:C10** pour une plage située sur une autre feuille. Ajoutez chaque plage à combiner. Sélectionnez une plage dans la liste et appuyez sur **Supprimer** pour la retirer.
4. Si les plages ont des noms dans leur première ligne, cochez **La ligne du haut contient les noms des colonnes**. Si elles ont des noms dans leur première colonne, cochez **La colonne de gauche contient les noms des lignes**.
5. Dans **Placer le résultat à**, saisissez la première cellule du résultat.
6. Cochez **Créer des liens vers les données source** si chaque résultat doit être une formule qui lit ses cellules sources, afin qu'il change lorsque celles-ci changent. Sans cette case, les résultats sont des nombres simples.
7. Appuyez sur **OK**.

Lorsqu'aucun nom n'est coché, la cellule située au même emplacement dans chaque plage est combinée (la première cellule de chaque plage, puis la deuxième, et ainsi de suite). Lorsque les noms sont cochés, les cellules portant les mêmes noms sont combinées, quel que soit leur emplacement dans chaque plage, et un nom que seules certaines plages possèdent reçoit tout de même une ligne ou une colonne. Consolider est une étape que vous pouvez annuler.

## Feuille de prévision

La feuille de prévision crée une nouvelle feuille contenant un tableau et un graphique des valeurs futures, calculés à partir d'une chronologie et d'une série de valeurs. Elle repère la tendance et la saison qui se répète dans les valeurs, et ajoute une bande à l'intérieur de laquelle les valeurs futures sont susceptibles de rester.

1. Sélectionnez la chronologie et les valeurs, deux colonnes côte à côte (la chronologie en premier). La chronologie est constituée de dates ou de nombres espacés régulièrement, comme chaque mois ou tous les 5 unités. Une première ligne de noms est exclue.
2. Choisissez **Feuille de prévision** dans le groupe **Prévision** de l'onglet **Données**.
3. Une image montre la prévision et change lorsque vous modifiez les choix. Choisissez **Graphique en courbes** ou **Graphique en colonnes**.
4. Réglez les choix :
   - **Plage de la chronologie** et **Plage des valeurs** sont les cellules lues. Saisissez ici d'autres cellules si la sélection était incorrecte.
   - **Début de la prévision** est vide pour commencer après le dernier point. Une date ou un nombre antérieur au dernier point commence à cet endroit et n'utilise que les points qui le précèdent, ce qui vous permet de comparer la prévision à ce qui s'est réellement produit.
   - **Fin de la prévision** est la dernière date à prévoir. 10 000 points au maximum sont prévus.
   - **Intervalle de confiance** indique le degré de certitude de la bande, 95 % par défaut.
   - **Saisonnalité** est déterminée en examinant les valeurs ; vous pouvez aussi fixer la longueur de la saison en points, ou choisir aucune. Les valeurs doivent couvrir deux saisons complètes.
   - **Compléter les points manquants à l'aide de** indique la valeur attribuée à un moment sans valeur : une ligne droite entre ses voisins, ou zéro.
   - **Regrouper les doublons à l'aide de** indique comment les valeurs situées au même moment sont combinées : Moyenne, Nb, NBVAL, Max, Médiane, Min ou Somme.
   - **Inclure les statistiques de prévision** ajoute un tableau d'Alpha, Bêta, Gamma, MASE, SMAPE, MAE et RMSE, qui indiquent dans quelle mesure la prévision correspond aux valeurs.
5. Si quelque chose ne va pas, la boîte de dialogue l'indique en termes simples (étapes inégales, trop peu de points, texte dans les valeurs), et **Créer** reste inactif.
6. Appuyez sur **Créer**.

La nouvelle feuille est placée avant celle sur laquelle vous vous trouviez. Son tableau comporte les colonnes Chronologie, Valeurs, Prévision, Borne inférieure de l'intervalle de confiance et Borne supérieure de l'intervalle de confiance. La prévision et les bornes sont des formules qui utilisent `PREVISION.ETS` et `PREVISION.ETS.CONFINT` sur les propres colonnes Chronologie et Valeurs du tableau, si bien qu'elles sont recalculées lorsque vous modifiez une valeur. Le graphique affiche les valeurs, la prévision et la bande. La feuille de prévision est une étape que vous pouvez annuler.

Les nombres peuvent différer de quelques pour cent de ceux d'autres tableurs, qui utilisent leur propre méthode d'ajustement du lissage. Une prévision déjà présente dans un fichier conserve les valeurs enregistrées dans ce fichier, jusqu'à ce que les données qu'elle lit soient modifiées.

Un fichier comportant plus de 1 000 000 de points n'est pas utilisé.
