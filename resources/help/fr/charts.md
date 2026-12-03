# Graphiques

<!-- keywords: graphique, graphiques, diagramme, histogramme, graphique en colonnes, graphique en barres, graphique en courbes, graphique circulaire, anneau, aires, nuage de points, insérer un graphique, graphique depuis un fichier, importer un graphique, données du graphique, modifier les données, titre du graphique, légende, étiquettes de données, type de graphique, mise en forme du graphique, axes, titre de l'axe, quadrillage, style de graphique, courbe de tendance, barres d'erreur, couleurs du graphique, disposition rapide, mettre en forme l'élément du graphique -->

Un **graphique** transforme des nombres en image, sous forme de colonnes, de courbe ou de secteurs d'un camembert. Cette rubrique explique comment placer un graphique sur une page, comment saisir ses nombres et comment modifier son apparence.

## Placer un graphique sur une page

1. Accédez à la page où doit figurer le graphique.
2. Cliquez sur **Insertion > Graphique**, puis choisissez un type : colonnes, colonnes empilées, colonnes empilées à 100 %, barres, barres empilées, courbes, courbes avec marqueurs, secteurs, anneau, aires, aires empilées, nuage de points, radar, radar avec marqueurs, radar plein, haut-bas-fermeture, ouverture-haut-bas-fermeture, volume-haut-bas-fermeture, volume-ouverture-haut-bas-fermeture, bulles ou bulles avec effet 3D.

Un graphique **boursier** représente des cours : un trait pour chaque catégorie, du cours le plus haut au cours le plus bas, avec un petit point pour la clôture ou, lorsqu'il existe une ouverture, une barre entre l'ouverture et la clôture (claire en cas de hausse, foncée en cas de baisse). Le graphique est construit à partir de vos colonnes telles qu'elles sont, de gauche à droite, et rien ne vérifie que les nombres correspondent à leur position. Placez-les donc dans cet ordre : haut, bas et clôture ; ouverture, haut, bas et clôture ; volume, haut, bas et clôture ; ou volume, ouverture, haut, bas et clôture. Si les colonnes sont dans un autre ordre, le graphique est tout de même tracé, mais les repères n'ont pas le même sens (le point de clôture se place sur la troisième colonne de cours, et la boîte va de la première colonne de cours à la dernière). Avec un volume, celui-ci est lu sur l'axe gauche en colonnes, et les cours sont lus sur un second axe à droite. Si le nombre de colonnes ne convient pas au type choisi, JeffOffice indique combien il en faut et ne crée aucun graphique.

Un graphique à **bulles** représente trois nombres pour chaque point : sa position horizontale (x), sa position verticale (y) et la taille de sa bulle (taille). Dans JeffCrunch, sélectionnez les cellules contenant les valeurs x dans la première colonne, puis, pour chaque série, une colonne de valeurs y et une colonne de tailles, de sorte que les colonnes après la première se présentent par paires ; une dernière colonne isolée constitue une série dont toutes les bulles ont la même taille (la même disposition, en lignes, fonctionne aussi). Avec seulement deux colonnes, toutes les bulles ont la même taille. Une seule colonne ou une seule ligne est refusée avec un message, et aucun graphique n'est créé. Dans Write, Deck et Pub, **Modifier les données** liste d'abord les nombres x, puis, côte à côte, les nombres y de chaque série et ses tailles. La plus grande bulle occupe environ un quart de la hauteur de la zone de traçage, et chacune des autres est dessinée de façon que sa surface, et non sa largeur, soit proportionnelle à sa taille. Une bulle de taille 0, sans taille ou dont la taille n'est pas un nombre n'est pas dessinée, pas plus qu'une bulle de taille négative, sauf si vous affichez les bulles négatives ; une bulle négative affichée est blanche, avec un mince contour noir, et sa taille correspond à sa valeur sans le signe moins. Les axes sont élargis de façon qu'aucune bulle ne soit coupée, sauf si vous les fixez ; dans ce cas, les bulles sont coupées au bord de la zone de traçage. L'**effet 3D** ombre chaque bulle comme une boule ; les bulles restent des cercles plats. Pour modifier le dessin des bulles, cliquez sur le bouton **Éléments du graphique** (+) et choisissez **Bulles** : **Échelle de taille des bulles** définit la taille de la plus grande bulle, de 0 à 300 % (100 est la taille habituelle, et les bulles grandissent moins vite que le nombre) ; **Afficher les bulles négatives** dessine les bulles de taille négative ; **La taille correspond à la surface** ou **La taille correspond à la largeur** précise ce que représente la taille. **Permuter les lignes et les colonnes** n'est pas proposé pour un graphique à bulles, car ses nombres x, ses nombres y et ses tailles ne sont pas de même nature. Passer un graphique au type à bulles place ses points selon ses numéros de catégorie (ou 1, 2, 3 pour des mots) et leur donne une taille unique ; repasser à un autre type conserve les tailles. Les graphiques à bulles sont dessinés à partir d'une partie de leurs bulles lorsqu'il y en a plus qu'une image ne peut en afficher ; les plus grandes sont toujours conservées.

Un graphique **empilé** superpose les séries les unes sur les autres. Un graphique **empilé à 100 %** donne à chaque pile la même hauteur, ce qui fait apparaître des proportions. Un graphique en **nuage de points** place chaque point là où indiquent ses deux nombres.

Le graphique apparaît avec des exemples de nombres, au milieu de la page, et l'onglet **Format du graphique** s'ouvre. Un graphique est un objet comme une image ou une forme : faites-le glisser pour le déplacer, faites glisser une poignée pour modifier sa taille (le graphique est redessiné pour s'adapter, et ses mots gardent la bonne forme), et faites-le pivoter avec **Faire pivoter** dans le groupe **Organiser**.

## Importer un graphique depuis un fichier

Cliquez sur **Insertion > Graphique > Depuis un fichier**, puis choisissez une présentation (.pptx), un document (.docx) ou un classeur (.xlsx). Si le fichier contient un seul graphique, celui-ci est inséré. S'il en contient plusieurs, une liste indique où se trouve chacun (la diapositive, la feuille ou le paragraphe qui le précède) ; choisissez-en un et cliquez sur **OK**. Au maximum, les 200 premiers graphiques sont listés, et la liste indique s'il y en a davantage.

- Le graphique est inséré au milieu de la page, en une seule étape annulable.
- Un graphique provenant d'une présentation ou d'un document est accompagné de son classeur. Lorsque la grille peut accueillir ses nombres, **Modifier les données** modifie les cellules, comme pour tout graphique disposant d'un classeur.
- Un graphique provenant d'un classeur est accompagné des nombres qu'il affiche, et non des cellules du classeur ; la barre d'état le signale. Lorsque la grille peut accueillir ces nombres, **Modifier les données** les modifie ici, et jamais dans le classeur.
- Le graphique est une copie. Aucun lien vers le fichier n'est conservé, et une modification ultérieure du fichier n'est pas reportée dans le graphique. Un classeur que le graphique désigne par un nom de fichier ou une adresse web n'est jamais ouvert : le graphique conserve les nombres qu'il affiche, et la barre d'état indique qu'il n'a pas pu conserver son classeur.
- Certains graphiques sont importés en lecture seule : le graphique est affiché tel quel, ses nombres ne peuvent pas être modifiés ici, et la barre d'état indique la raison (par exemple, le graphique comporte des éléments conservés tels quels, ou il lit des cellules que la grille ne peut pas reproduire). Les commandes liées à ses nombres sont grisées, et leurs info-bulles le précisent.
- Un graphique d'un type qui ne peut pas encore être dessiné est listé, mais le choisir n'insère rien, et un message le signale.

## Saisir vos propres nombres

Sélectionnez le graphique, puis cliquez sur **Format du graphique > Modifier les données**. Un tableau s'ouvre.

- La première colonne contient les libellés placés sous les points (les **catégories**), par exemple les mois.
- La première ligne contient le nom de chaque **série**, c'est-à-dire un ensemble de nombres, par exemple un produit.
- Les autres cellules contiennent les nombres.

Cliquez sur **Ajouter une ligne** ou **Ajouter une colonne** pour en ajouter, ou sur **Supprimer la dernière ligne** ou **Supprimer la dernière colonne** pour en retirer. Cliquez sur **OK**. Si une cellule ne contient pas un nombre, le graphique n'est pas modifié, et la barre d'état indique la ligne concernée. Un graphique peut comporter jusqu'à 200 catégories et 24 séries.

Pour un nuage de points, la première colonne contient les nombres qui placent les points de gauche à droite.

Un graphique créé ici conserve aussi un petit classeur (un fichier de tableur) à l'intérieur de votre fichier, avec les mêmes mots et nombres, afin qu'un autre programme puisse ouvrir les données du graphique. Les textes d'un graphique sont limités à 256 caractères ; un saut de ligne ou un autre caractère de contrôle devient une espace. Une série sans nom s'appelle **Série1**, **Série2**, et ainsi de suite. Lorsque le document contient déjà le nombre maximal de classeurs qu'il peut conserver, la barre d'état indique qu'un graphique n'a pas pu conserver son classeur, et le graphique garde ses nombres en interne.

## Modifier l'apparence

Ces commandes se trouvent dans l'onglet **Format du graphique**. Chacune est une étape annulable, et le graphique conserve ses couleurs ainsi que le reste de son apparence.

- **Modifier le type de graphique** transforme le graphique en un autre type, avec les mêmes nombres. Pour passer à un type boursier, les séries du graphique doivent être dans l'ordre demandé par ce type ; sinon, le programme indique l'ordre attendu et laisse le graphique tel quel.
- **Titre du graphique** affiche ou masque le titre. **Modifier le titre du graphique** change son texte.
- **Légende** est la clé qui indique la couleur de chaque série. Placez-la à droite, en haut, à gauche ou en bas, ou supprimez-la.
- **Axes** affiche ou masque la ligne de libellés sous le graphique (les **catégories**) et la ligne de nombres à côté (les **valeurs**), et définit un titre pour chacune. Un graphique circulaire n'a pas d'axes.
- **Quadrillage** trace des lignes discrètes à travers le graphique pour faciliter la lecture des nombres. Les lignes **principales** correspondent aux grandes valeurs de l'axe, et les lignes **secondaires** se situent entre elles.
- **Styles de graphique** permet de choisir l'un des huit styles d'ensemble.
- **Étiquettes de données** inscrit chaque nombre sur sa colonne, son point ou son secteur.

## Ajouter des courbes de tendance, des barres d'erreur et des couleurs

Sélectionnez le graphique. Trois petits boutons se trouvent à côté, et les mêmes commandes figurent dans l'onglet **Format du graphique**.

- **Éléments du graphique** (le bouton plus) ajoute ou retire un élément du graphique : le titre, les étiquettes, un tableau des nombres, et d'autres encore. Son entrée **Courbe de tendance** trace une ligne à travers les points pour indiquer leur évolution (linéaire, exponentielle et autres types), et peut inscrire l'équation de cette ligne sur le graphique. Son entrée **Barres d'erreur** trace un petit segment en chaque point, indiquant de combien la valeur réelle peut s'écarter de celle affichée : une quantité fixe, un pourcentage ou un écart type des nombres.
- **Dispositions** choisit l'une des nombreuses mises en place prédéfinies du titre, de la légende et des étiquettes.
- **Couleurs** modifie les couleurs des séries. **Styles** (le bouton pinceau) choisit une apparence générale.
- **Filtres de graphique** (le bouton entonnoir) masque une série sans supprimer ses nombres.
- **Mettre en forme le graphique** ouvre une fenêtre pour l'apparence d'un élément : le graphique entier, la zone de traçage ou une série. **Mettre en forme l'axe horizontal** et **Mettre en forme l'axe vertical** définissent l'étendue, les intervalles et le format des nombres d'un axe.
- **Sélection actuelle** répertorie les éléments du graphique : la zone du graphique, la zone de traçage et chaque série. Choisissez-en un, puis **Mettre en forme la sélection** ouvre la fenêtre de mise en forme pour cet élément. **Rétablir selon le style** supprime ce qui a été défini sur l'élément choisi et lui rend ce que le style du graphique lui attribue. Pour la zone du graphique, cela concerne son remplissage, son trait et la couleur du texte définie par une apparence (le texte clair de l'apparence sombre revient à la couleur de texte du thème). Pour la zone de traçage, cela concerne son remplissage et son trait. Pour une série, cela concerne sa couleur (celle que lui attribue le choix Couleurs ou le style du graphique), son contour, ses marqueurs tels que le type de graphique les prévoit, et les couleurs de ses points ; une courbe lissée reste lissée lorsque le type de graphique est un type lissé. Cette commande ne modifie ni les titres, ni la légende, ni les étiquettes, ni les axes, ni le quadrillage, ni les données, et elle ne fait rien à un élément qui correspond déjà au style. Elle constitue une étape annulable.
- **Données du graphique** et **Permuter les lignes et les colonnes** modifient les nombres qui forment les séries et ceux qui forment les catégories.

Chacune de ces commandes est une étape annulable.

## Enregistrement, impression et PDF

- Un fichier **.jpub** conserve le graphique en tant que graphique, de sorte que vous pouvez l'ouvrir plus tard et modifier ses nombres.
- Un fichier **.pub** ne peut pas contenir un graphique que d'autres programmes ouvriraient comme graphique. JeffPub enregistre le graphique sous forme d'image et indique combien de graphiques ont été enregistrés de cette façon. Conservez une copie **.jpub** si vous voulez modifier les nombres plus tard.
- Le **PDF** et l'impression dessinent le graphique sous forme de traits, de formes et de texte réel, et non d'image ; il reste donc net à toute taille.
