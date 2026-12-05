# Graphiques
<!-- keywords: graphique, graphiques, diagramme, histogramme, graphique en colonnes, graphique à barres, graphique en courbes, graphique en secteurs, anneau, aires, nuage de points, insérer un graphique, graphique à partir d'un fichier, importer un graphique, données du graphique, modifier les données, titre du graphique, légende, étiquettes de données, type de graphique, format du graphique, axes, titre de l'axe, quadrillage, style de graphique, courbe de tendance, barres d'erreur, couleurs du graphique, disposition rapide, mettre en forme l'élément du graphique -->

Un **graphique** transforme des nombres en image : des colonnes, une courbe ou des parts d'un camembert. Cette rubrique explique comment placer un graphique sur une page, comment saisir ses nombres et comment modifier son apparence.

## Placer un graphique sur une page

1. Allez à la page où doit figurer le graphique.
2. Cliquez sur **Insertion > Graphique**, puis choisissez un type : colonnes, colonnes empilées, colonnes empilées à 100 %, barres, barres empilées, courbes, courbes avec marqueurs, secteurs, anneau, aires, aires empilées, nuage de points, radar, radar avec marqueurs, radar plein, plus haut-plus bas-fermeture, ouverture-plus haut-plus bas-fermeture, volume-plus haut-plus bas-fermeture, volume-ouverture-plus haut-plus bas-fermeture, bulles ou bulles avec effet 3D.

Un graphique **boursier** montre des cours : une ligne pour chaque catégorie, du cours le plus haut au plus bas, avec un petit point pour le cours de clôture ou, lorsqu'il existe un cours d'ouverture, une barre entre l'ouverture et la clôture (claire en cas de hausse, foncée en cas de baisse). Le graphique est construit à partir de vos colonnes exactement dans l'ordre où elles se trouvent, de gauche à droite. Rien ne vérifie que les nombres correspondent à leur place ; mettez-les donc dans cet ordre : plus haut, plus bas et clôture ; ouverture, plus haut, plus bas et clôture ; volume, plus haut, plus bas et clôture ; ou volume, ouverture, plus haut, plus bas et clôture. Si les colonnes sont dans un autre ordre, le graphique est tout de même tracé, mais les repères ont une autre signification (le point de clôture se place sur la troisième colonne de cours, et la boîte va de la première colonne de cours à la dernière). Avec un volume, celui-ci est lu sur l'axe gauche en colonnes, et les cours sont lus sur un second axe à droite. Si le nombre de colonnes ne convient pas à ce type, JeffOffice indique combien il en faut et ne crée pas de graphique.

Un graphique à **bulles** montre trois nombres pour chaque point : sa position horizontale (x), sa position verticale (y) et la taille de sa bulle. Dans JeffCrunch, sélectionnez les cellules contenant les valeurs x dans la première colonne, puis, pour chaque série, une colonne de valeurs y et une colonne de tailles, de sorte que les colonnes après la première forment des paires ; une dernière colonne restante constitue une série dont toutes les bulles ont la même taille (la même disposition, en lignes, fonctionne aussi). Avec seulement deux colonnes, toutes les bulles ont la même taille. Une seule colonne ou une seule ligne est refusée par un message, et aucun graphique n'est créé. Dans Write, Deck et Pub, **Modifier les données** affiche d'abord les nombres x, puis, côte à côte, les nombres y de chaque série et ses tailles. La plus grande bulle occupe environ un quart de la hauteur de la zone de traçage, et chaque autre bulle est dessinée de sorte que sa **surface**, et non sa largeur, soit proportionnelle à sa taille. Une bulle de taille 0, sans taille ou dont la taille n'est pas un nombre n'est pas dessinée, pas plus qu'une bulle de taille négative, sauf si vous choisissez d'afficher les bulles négatives ; une bulle négative affichée est blanche, avec un mince contour noir, et a la taille de sa valeur sans le signe moins. Les axes sont suffisamment larges pour qu'aucune bulle ne soit coupée, sauf si vous les fixez manuellement ; dans ce cas, les bulles sont coupées au bord de la zone de traçage. L'**effet 3D** ombre chaque bulle comme une boule ; les bulles restent des cercles plats. Pour modifier le dessin des bulles, cliquez sur le bouton **Éléments du graphique** (+) et choisissez **Bulles** : **Échelle de taille des bulles** règle la taille de la plus grande bulle, de 0 à 300 % (100 % est la taille habituelle, et les bulles grandissent moins vite que le nombre) ; **Afficher les bulles négatives** dessine les bulles de taille négative ; **La taille correspond à la surface** ou **La taille correspond à la largeur** précise ce que représente la taille. La commande **Permuter les lignes et les colonnes** n'est pas proposée pour un graphique à bulles, car ses nombres x, ses nombres y et ses tailles ne sont pas de même nature. Passer un graphique au type « bulles » place ses points selon ses numéros de catégorie (ou 1, 2, 3 pour des mots) et leur donne une taille unique ; revenir à l'ancien type conserve les tailles. Lorsqu'un graphique à bulles comporte plus de bulles qu'une image peut en montrer, il est tracé à partir d'une partie de ses bulles, et les plus grandes sont toujours conservées.

Un graphique **empilé** superpose les séries les unes sur les autres. Un graphique **empilé à 100 %** donne à chaque pile la même hauteur, ce qui fait apparaître des parts. Un graphique en **nuage de points** place chaque point là où ses deux nombres l'indiquent.

Le graphique apparaît au centre de la page, avec des exemples de nombres, et l'onglet **Format du graphique** s'ouvre. Un graphique est un objet comme une image ou une forme : faites-le glisser pour le déplacer, faites glisser une poignée pour changer sa taille (le graphique est retracé pour s'adapter, et ses textes gardent la bonne forme), et faites-le pivoter avec **Faire pivoter** dans le groupe **Organiser**.

## Importer un graphique depuis un fichier

Cliquez sur **Insertion > Graphique > À partir d'un fichier**, puis choisissez une présentation (.pptx), un document (.docx) ou un classeur (.xlsx). Si le fichier ne contient qu'un graphique, il est inséré. S'il en contient plusieurs, une liste indique où se trouve chacun (la diapositive, la feuille ou le paragraphe qui le précède) ; choisissez-en un, puis cliquez sur **OK**. Au plus les 200 premiers graphiques sont listés, et la liste indique s'il y en a davantage.

- Le graphique est inséré au centre de la page, en une seule étape annulable.
- Un graphique provenant d'une présentation ou d'un document est accompagné de son classeur. Lorsque la grille peut accueillir ses nombres, **Modifier les données** modifie les cellules, comme pour tout graphique qui possède un classeur.
- Un graphique provenant d'un classeur est accompagné des nombres qu'il affiche, et non des cellules du classeur ; la barre d'état l'indique. Lorsque la grille peut accueillir ces nombres, **Modifier les données** les modifie ici, et jamais dans le classeur.
- Le graphique est une copie. Aucun lien vers le fichier n'est conservé, et une modification ultérieure du fichier ne l'affecte pas. Un classeur que le graphique désigne par un nom de fichier ou une adresse web n'est jamais ouvert : le graphique conserve les nombres qu'il affiche, et la barre d'état indique qu'il n'a pas pu conserver son classeur.
- Certains graphiques sont importés en lecture seule : le graphique s'affiche tel quel, ses nombres ne peuvent pas être modifiés ici, et la barre d'état indique la raison (par exemple, le graphique contient des parties conservées telles quelles, ou il lit des cellules que la grille ne peut pas suivre). Les commandes de ses nombres sont grisées, et leurs info-bulles le précisent.
- Un graphique d'un type qui ne peut pas encore être dessiné est listé, mais le choisir n'insère rien, et un message l'indique.

## Saisir vos propres nombres

Sélectionnez le graphique, puis cliquez sur **Format du graphique > Modifier les données**. Un tableau s'ouvre.

- La première colonne contient les mots placés sous les points (les **catégories**), comme les mois.
- La première ligne contient le nom de chaque **série**, c'est-à-dire un ensemble de nombres, comme un produit.
- Les autres cellules contiennent les nombres.

Cliquez sur **Ajouter une ligne** ou **Ajouter une colonne** pour en ajouter, ou sur **Supprimer la dernière ligne** ou **Supprimer la dernière colonne** pour en retirer. Cliquez sur **OK**. Si une cellule ne contient pas un nombre, le graphique n'est pas modifié, et la barre d'état indique la ligne concernée. Un graphique peut comporter jusqu'à 200 catégories et 24 séries.

Pour un nuage de points, la première colonne contient les nombres qui placent les points de gauche à droite.

## Graphiques avec un classeur : formules autorisées

Un graphique disposant d'un classeur (créé ici, ou accompagné de son classeur) ouvre ce classeur sous forme de feuille lorsque vous cliquez sur **Format du graphique > Modifier les données**. Saisissez dans n'importe quelle cellule, utilisez la barre de formule au-dessus des cellules, et utilisez les onglets si le classeur comporte plusieurs feuilles. Un nombre lu par le graphique peut être une formule, comme `=SOMME(B2:B5)`, ou une référence à une cellule d'une autre feuille du même classeur. Cliquez sur **Terminer** : le graphique affiche le contenu actuel des cellules. Le classeur, avec ses formules, et les nombres du graphique forment une seule étape annulable. **Annuler** ou **Échap** ne modifie rien.

La feuille n'ouvre jamais un autre fichier et ne récupère jamais rien sur le web. Un classeur très volumineux n'est pas ouvert sous forme de feuille. Si vous ajoutez une ligne ou une colonne au-dessus ou à l'intérieur des cellules lues par le graphique, celui-ci les suit. Si vous ajoutez, supprimez, renommez ou déplacez une feuille, ou si vous supprimez les cellules lues par le graphique, la feuille l'indique, et **Terminer** attend que vous annuliez cette opération.

Les cellules lues par le graphique sont signalées par une couleur, et une ligne au-dessus des cellules les désigne. Pour ajouter une série à un graphique créé ici, remplissez la colonne située juste à droite de la dernière série, avec son nom en haut et un nombre dessous. Pour ajouter un point, remplissez la ligne située juste sous le dernier point. Choisissez **Terminer** : le graphique en tient compte. Pour retirer la dernière série ou le dernier point, videz sa colonne ou sa ligne. Un espace, c'est-à-dire une colonne ou une ligne vide au milieu, n'est pas pris en compte ; une cellule vide, ou une erreur comme #DIV/0!, correspond à un vide dans le graphique.

**Sélectionner les données** et **Permuter les lignes et les colonnes** restent disponibles pour un graphique créé ici tant que ses cellules sont côte à côte. Elles recréent le classeur à partir des nombres que contient le graphique, de sorte qu'une formule devient son résultat (Annuler la rétablit). Si vous écartez les cellules, par exemple en insérant une colonne entre deux séries, **Terminer** le signale d'abord et vous permet de revenir en arrière. Une série masquée avec le filtre du graphique reste masquée lorsque vous modifiez les données, et la feuille affiche toutes ses cellules.

Un graphique créé ici conserve aussi, à l'intérieur de votre fichier, un petit classeur (un fichier de tableur) contenant les mêmes textes et nombres, afin qu'un autre logiciel puisse ouvrir les données du graphique. Les textes d'un graphique sont limités à 256 caractères au maximum, et un saut de ligne ou un autre caractère de contrôle devient une espace. Une série sans nom s'appelle **Série1**, **Série2**, et ainsi de suite. Lorsque le document contient déjà le nombre maximal de classeurs qu'il peut conserver, la barre d'état indique qu'un graphique n'a pas pu conserver son classeur ; le graphique conserve alors ses nombres à l'intérieur de lui-même.

## Modifier l'apparence

Ces commandes se trouvent dans l'onglet **Format du graphique**. Chacune constitue une étape annulable, et le graphique conserve ses couleurs ainsi que le reste de son aspect.

- **Modifier le type de graphique** transforme le graphique en un autre type, avec les mêmes nombres. Pour passer à un type boursier, les séries doivent être dans l'ordre attendu par ce type ; sinon, le programme indique cet ordre et laisse le graphique inchangé.
- **Titre du graphique** affiche ou masque le titre. **Modifier le titre du graphique** change son texte.
- **Légende** est la clé qui indique la couleur de chaque série. Placez-la à droite, en haut, à gauche ou en bas, ou supprimez-la.
- **Axes** affiche ou masque la ligne de mots sous le graphique (les **catégories**) et la ligne de nombres à côté (les **valeurs**), et définit un titre pour chacune. Un graphique en secteurs n'a pas d'axes.
- **Quadrillage** trace des lignes discrètes à travers le graphique pour aider l'œil à suivre les nombres. Les lignes **principales** se placent aux grandes valeurs de l'axe, et les lignes **secondaires** se placent entre elles.
- **Styles de graphique** permet de choisir l'un des huit styles généraux.
- **Étiquettes de données** inscrit chaque nombre sur sa colonne, son point ou sa part.

## Ajouter des courbes de tendance, des barres d'erreur et des couleurs

Sélectionnez le graphique. Trois petits boutons apparaissent à côté, et les mêmes commandes se trouvent dans l'onglet **Format du graphique**.

- **Éléments du graphique** (bouton plus) ajoute ou retire un élément du graphique : le titre, les étiquettes, un tableau des nombres, et d'autres. Son entrée **Courbe de tendance** trace une droite à travers les points pour indiquer leur évolution (linéaire, exponentielle et autres types), et peut inscrire son équation sur le graphique. Son entrée **Barres d'erreur** trace un petit segment à chaque point pour indiquer de combien le nombre réel peut s'écarter de celui affiché : une valeur fixe, un pourcentage ou un écart type des nombres.
- **Dispositions** permet de choisir l'une des nombreuses mises en place prédéfinies du titre, de la légende et des étiquettes.
- **Couleurs** modifie les couleurs des séries. **Styles** (le bouton pinceau) choisit un aspect général.
- **Filtres du graphique** (le bouton entonnoir) masque une série sans supprimer ses nombres.
- **Mettre en forme le graphique** ouvre une fenêtre pour l'aspect d'un élément : le graphique entier, la zone de traçage ou une série. **Mettre en forme l'axe horizontal** et **Mettre en forme l'axe vertical** règlent la plage, les intervalles et le format des nombres d'un axe.
- **Sélection actuelle** liste les éléments du graphique : la zone du graphique, la zone de traçage et chaque série. Choisissez-en un, puis **Mettre en forme la sélection** ouvre la fenêtre de mise en forme pour cet élément. **Rétablir selon le style** supprime les réglages appliqués à l'élément choisi et lui rend ceux que son style lui attribue. Pour la zone du graphique, cela concerne son remplissage, son contour et la couleur du texte définie par un aspect (le texte clair du thème sombre revient à la couleur de texte du thème). Pour la zone de traçage, cela concerne son remplissage et son contour. Pour une série, cela concerne sa couleur (celle que donnent le choix Couleurs du graphique ou son style), son contour, ses marqueurs tels que le type de graphique les prévoit, et les couleurs de ses points ; une courbe lisse reste lissée lorsque le type de graphique est lisse. Cette commande ne modifie ni les titres, ni la légende, ni les étiquettes, ni les axes, ni le quadrillage, ni les données, et ne fait rien à un élément qui correspond déjà au style. Elle constitue une étape annulable.
- **Données du graphique** et **Permuter les lignes et les colonnes** modifient les nombres qui forment les séries et ceux qui forment les catégories.

Chacune de ces commandes constitue une étape annulable.

## Enregistrement, impression et PDF

- Un fichier **.jpub** conserve le graphique en tant que graphique, de sorte que vous pouvez l'ouvrir plus tard et modifier ses nombres.
- Un fichier **.pub** ne peut pas contenir un graphique que d'autres logiciels ouvrent comme graphique. JeffPub enregistre alors le graphique sous forme d'image et vous indique combien de graphiques ont été enregistrés de cette façon. Conservez une copie en **.jpub** si vous voulez modifier les nombres plus tard.
- Le **PDF** et l'impression dessinent le graphique sous forme de traits, de formes et de texte réel, et non d'image : il reste net à toute taille.
