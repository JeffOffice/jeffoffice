# Graphiques

<!-- keywords: graphique, graphiques, diagramme, histogramme, graphique en colonnes, graphique à barres, graphique en courbes, graphique circulaire, anneau, aires, nuage de points, insérer un graphique, données du graphique, modifier les données, titre du graphique, légende, étiquettes de données, type de graphique, mise en forme du graphique, axes, titre de l'axe, quadrillage, style de graphique, courbe de tendance, barres d'erreur, couleurs du graphique, disposition rapide, mettre en forme l'élément du graphique -->

Un **graphique** transforme des nombres en image, sous forme de colonnes, de courbes ou de secteurs d'un camembert. Cette rubrique explique comment placer un graphique sur une page, comment saisir ses nombres et comment modifier son aspect.

## Placer un graphique sur une page

1. Allez à la page où le graphique doit figurer.
2. Cliquez sur **Insertion > Graphique**, puis choisissez un type : colonnes, colonnes empilées, colonnes empilées à 100 %, barres, barres empilées, courbes, courbes avec marqueurs, secteurs, anneau, aires, aires empilées, nuage de points, radar, radar avec marqueurs, radar plein, haut-bas-fermeture, ouverture-haut-bas-fermeture, volume-haut-bas-fermeture, volume-ouverture-haut-bas-fermeture, bulles, ou bulles avec effet 3D.

Un graphique **boursier** montre des cours : une ligne pour chaque catégorie, du cours le plus haut au cours le plus bas, avec un petit point pour la clôture, ou, lorsqu'il y a une ouverture, une barre entre l'ouverture et la clôture (claire en cas de hausse, foncée en cas de baisse). Le graphique est construit à partir de vos colonnes exactement dans l'ordre où elles se présentent, de gauche à droite, et rien ne vérifie que les nombres correspondent à leur place. Placez-les donc dans cet ordre : haut, bas et clôture ; ouverture, haut, bas et clôture ; volume, haut, bas et clôture ; ou volume, ouverture, haut, bas et clôture. Si les colonnes sont dans un autre ordre, le graphique est tout de même dessiné, mais les repères ont une autre signification (le point de clôture se place sur la troisième colonne de cours, et la boîte va de la première colonne de cours à la dernière). Avec un volume, le volume est lu sur l'axe de gauche sous forme de colonnes, et les cours sont lus sur un second axe, à droite. Si le nombre de colonnes ne correspond pas au type choisi, JeffOffice indique combien il en faut et ne crée aucun graphique.

Un graphique à **bulles** montre trois nombres pour chaque point : sa position horizontale (x), sa position verticale (y) et la taille de sa bulle (taille). Dans JeffCrunch, sélectionnez les cellules contenant les valeurs x dans la première colonne, puis, pour chaque série, une colonne de valeurs y et une colonne de tailles, de sorte que les colonnes après la première se présentent par paires ; une dernière colonne restante forme une série dont toutes les bulles ont la même taille (la même chose, disposée en lignes, fonctionne aussi). Avec seulement deux colonnes, toutes les bulles ont la même taille. Une seule colonne ou une seule ligne est refusée avec un message, et aucun graphique n'est créé. Dans Write, Deck et Pub, **Modifier les données** liste d'abord les nombres x, puis, côte à côte, les nombres y de chaque série et ses tailles. La plus grande bulle occupe environ un quart de la hauteur de la zone de traçage du graphique, et chaque autre bulle est dessinée de manière que sa surface, et non sa largeur, soit proportionnelle à sa taille. Une bulle de taille 0, sans taille, ou dont la taille n'est pas un nombre n'est pas dessinée, de même qu'une bulle de taille négative, sauf si vous affichez les bulles négatives ; une bulle négative affichée est blanche, avec un mince contour noir, et sa taille correspond à sa valeur sans le signe moins. Les axes sont élargis pour qu'aucune bulle ne soit coupée, sauf si vous les fixez ; dans ce cas, les bulles sont coupées au bord de la zone de traçage. L'**effet 3D** ombre chaque bulle comme une boule ; les bulles restent des cercles plats. Pour modifier l'apparence des bulles, cliquez sur le bouton **Éléments du graphique** (+) et choisissez **Bulles** : **Échelle de taille des bulles** règle la taille de la plus grande bulle, de 0 à 300 % (100 % est la taille habituelle, et les bulles grandissent moins vite que le nombre) ; **Afficher les bulles négatives** dessine les bulles de taille négative ; **La taille correspond à la surface** ou **La taille correspond à la largeur** précise ce que représente la taille. **Permuter les lignes et les colonnes** n'est pas proposé pour un graphique à bulles, car ses nombres x, ses nombres y et ses tailles ne sont pas de même nature. Lorsqu'un graphique est transformé en graphique à bulles, ses points sont placés selon ses numéros de catégorie (ou 1, 2, 3 pour des mots) et reçoivent une taille unique ; le retour à un autre type conserve les tailles. Un graphique à bulles est dessiné à partir d'une partie de ses bulles lorsqu'il y en a plus qu'une image ne peut en montrer ; les plus grandes sont toujours conservées.

Un graphique **empilé** superpose les séries les unes sur les autres. Un graphique **empilé à 100 %** donne à chaque pile la même hauteur, ce qui permet de voir les parts de chacun. Un graphique en **nuage de points** place chaque point là où indiquent ses deux nombres.

Le graphique apparaît avec des nombres d'exemple, au milieu de la page, et l'onglet **Format du graphique** s'ouvre. Un graphique est un objet comme une image ou une forme : faites-le glisser pour le déplacer, faites glisser une poignée pour modifier sa taille (le graphique est redessiné pour s'adapter, de sorte que ses mots gardent la bonne forme), et faites-le pivoter avec **Faire pivoter** dans le groupe **Organiser**.

## Saisir vos propres nombres

Sélectionnez le graphique, puis cliquez sur **Format du graphique > Modifier les données**. Un tableau s'ouvre.

- La première colonne contient les mots placés sous les points (les **catégories**), comme les mois.
- La première ligne contient le nom de chaque **série**, c'est-à-dire un ensemble de nombres, comme un produit.
- Les autres cellules contiennent les nombres.

Cliquez sur **Ajouter une ligne** ou **Ajouter une colonne** pour en ajouter, ou sur **Supprimer la dernière ligne** ou **Supprimer la dernière colonne** pour en retirer. Cliquez sur **OK**. Si une cellule ne contient pas un nombre, le graphique n'est pas modifié et la barre d'état indique la ligne concernée. Un graphique peut comporter jusqu'à 200 catégories et 24 séries.

Pour un nuage de points, la première colonne contient les nombres qui placent les points de gauche à droite.

## Modifier l'aspect

Ces commandes se trouvent dans l'onglet **Format du graphique**. Chacune peut être annulée en une seule étape, et le graphique conserve ses couleurs ainsi que le reste de son aspect.

- **Modifier le type de graphique** transforme le graphique en un autre type, avec les mêmes nombres. Pour passer à un type boursier, les séries doivent être dans l'ordre qu'exige ce type ; sinon, JeffOffice vous indique cet ordre et laisse le graphique tel quel.
- **Titre du graphique** affiche ou masque le titre. **Modifier le titre du graphique** change son texte.
- La **légende** est la clé qui indique la couleur de chaque série. Placez-la à droite, en haut, à gauche ou en bas, ou supprimez-la.
- **Axes** affiche ou masque la ligne de mots sous le graphique (les **catégories**) et la ligne de nombres à côté (les **valeurs**), et définit un titre pour chacune. Un graphique circulaire n'a pas d'axes.
- **Quadrillage** trace des lignes discrètes à travers le graphique pour faciliter la lecture des nombres. Les lignes **principales** se trouvent aux nombres principaux sur le côté, et les lignes **secondaires** se trouvent entre elles.
- **Styles de graphique** permet de choisir l'un des huit styles généraux.
- **Étiquettes de données** écrit chaque nombre sur sa colonne, son point ou son secteur.

## Ajouter des courbes de tendance, des barres d'erreur et des couleurs

Sélectionnez le graphique. Trois petits boutons apparaissent à côté, et les mêmes commandes se trouvent dans l'onglet **Format du graphique**.

- **Éléments du graphique** (le bouton plus) ajoute ou retire une partie du graphique : le titre, les étiquettes, un tableau des nombres, et d'autres. Son entrée **Courbe de tendance** trace une ligne à travers les points qui montre leur évolution (linéaire, exponentielle et autres types), et peut écrire l'équation de cette ligne sur le graphique. Son entrée **Barres d'erreur** trace une petite barre à chaque point pour indiquer de combien le nombre réel peut s'écarter de celui affiché : une quantité fixe, un pourcentage, ou un écart type des nombres.
- **Dispositions** choisit l'une des nombreuses placements prédéfinis du titre, de la légende et des étiquettes.
- **Couleurs** modifie les couleurs des séries. **Styles** (le bouton pinceau) choisit un aspect général.
- **Filtres de graphique** (le bouton entonnoir) masque une série sans supprimer ses nombres.
- **Mettre en forme le graphique** ouvre une fenêtre pour l'aspect d'une partie : le graphique entier, la zone de traçage ou une série. **Mettre en forme l'axe horizontal** et **Mettre en forme l'axe vertical** définissent la plage, les intervalles et le format des nombres d'un axe.
- **Sélection actuelle** répertorie les parties du graphique : la zone du graphique, la zone de traçage et chaque série. Choisissez-en une, et **Mettre en forme la sélection** ouvre la fenêtre de mise en forme pour cette partie. **Rétablir selon le style** annule ce qui a été défini pour la partie choisie et rétablit ce que le style du graphique lui attribue. Pour la zone du graphique, il s'agit de son remplissage, de son trait et de la couleur de texte définie par un aspect (le texte clair du style sombre revient à la couleur de texte du thème). Pour la zone de traçage, il s'agit de son remplissage et de son trait. Pour une série, il s'agit de sa couleur (celle que lui attribue le choix Couleurs ou le style du graphique), de son contour, de ses marqueurs tels que le type de graphique les prévoit, et des couleurs de ses points ; une courbe lissée reste lissée lorsque le type de graphique est un type lissé. Cela ne modifie ni les titres, ni la légende, ni les étiquettes, ni les axes, ni le quadrillage, ni les données, et n'a aucun effet sur une partie déjà conforme au style. Cette action peut être annulée en une étape.
- **Modifier les données** et **Permuter les lignes et les colonnes** modifient les nombres qui forment les séries et ceux qui forment les catégories.

Chacune de ces commandes peut être annulée en une seule étape.

## Enregistrer, imprimer et PDF

- Un fichier **.jpub** conserve le graphique comme graphique, de sorte que vous pouvez l'ouvrir plus tard et modifier ses nombres.
- Un fichier **.pub** ne peut pas conserver un graphique que d'autres programmes ouvriraient comme graphique. JeffPub enregistre le graphique sous forme d'image et vous indique combien de graphiques ont été enregistrés de cette façon. Conservez une copie **.jpub** si vous voulez modifier les nombres plus tard.
- Le **PDF** et l'impression dessinent le graphique sous forme de traits, de formes et de texte réel, et non d'image : il reste net à toute taille.
