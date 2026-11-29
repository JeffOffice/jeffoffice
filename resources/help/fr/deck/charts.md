# Graphiques

<!-- keywords: graphique, graphiques, diagramme, histogramme, graphique en colonnes, graphique en barres, graphique en courbes, graphique en secteurs, anneau, aires, nuage de points, insérer un graphique, données du graphique, modifier les données, titre du graphique, légende, étiquettes de données, type de graphique, format du graphique, axes, titre de l'axe, quadrillage, style de graphique, éléments du graphique, dispositions, couleurs, apparences, données du graphique, intervertir les lignes et les colonnes, type de graphique, mettre en forme l'axe, barres d'erreur, courbe de tendance, filtres du graphique, éléments du graphique -->

Un **graphique** transforme des nombres en image, sous forme de colonnes, de courbe ou de secteurs de camembert. Cette rubrique explique comment insérer un graphique dans une diapositive, saisir ses nombres et modifier son apparence.

## Insérer un graphique dans une diapositive

1. Accédez à la diapositive où doit figurer le graphique.
2. Cliquez sur **Insertion > Graphique**, puis choisissez un type : colonnes, colonnes empilées, colonnes empilées à 100 %, barres, barres empilées, courbes, courbes avec marqueurs, secteurs, anneau, aires, aires empilées, nuage de points, radar, radar avec marqueurs, radar plein, plus haut-plus bas-fermeture, ouverture-plus haut-plus bas-fermeture, volume-plus haut-plus bas-fermeture, volume-ouverture-plus haut-plus bas-fermeture, bulles ou bulles avec effet 3D.

Un graphique **boursier** montre des cours : un trait pour chaque catégorie, du cours le plus haut au plus bas, avec un petit point pour la clôture ou, lorsqu'il existe une ouverture, une barre entre l'ouverture et la clôture (claire en cas de hausse, foncée en cas de baisse). Le graphique est construit à partir de vos colonnes exactement dans l'ordre où elles se présentent, de gauche à droite, et rien ne vérifie que les nombres correspondent à leur place. Placez-les donc dans cet ordre : plus haut, plus bas et clôture ; ouverture, plus haut, plus bas et clôture ; volume, plus haut, plus bas et clôture ; ou volume, ouverture, plus haut, plus bas et clôture. Si les colonnes sont dans un autre ordre, le graphique est tout de même dessiné, mais les repères ont un autre sens (le point de clôture se place sur la troisième colonne de cours, et la boîte va de la première colonne de cours à la dernière). Avec un volume, celui-ci est lu sur l'axe gauche sous forme de colonnes, et les cours sont lus sur un second axe à droite. Si le nombre de colonnes ne correspond pas au type, JeffOffice indique combien il en faut et ne crée pas de graphique.

Un graphique à **bulles** montre trois nombres pour chaque point : sa position horizontale (x), sa hauteur (y) et la taille de sa bulle (taille). Dans JeffCrunch, sélectionnez les cellules contenant les valeurs x dans la première colonne, puis, pour chaque série, une colonne de valeurs y et une colonne de tailles, de sorte que les colonnes situées après la première forment des paires ; une dernière colonne restante constitue une série dont toutes les bulles ont la même taille (même principe en lignes). Avec seulement deux colonnes, toutes les bulles ont la même taille. Une seule colonne ou une seule ligne est refusée avec un message, et aucun graphique n'est créé. Dans Write, Deck et Pub, **Modifier les données** affiche d'abord les nombres x, puis, côte à côte, les nombres y de chaque série et ses tailles. La plus grande bulle occupe environ un quart de la hauteur de la zone de traçage, et chaque autre bulle est dessinée de sorte que sa surface, et non sa largeur, soit proportionnelle à sa taille. Une bulle de taille 0, sans taille, ou dont la taille n'est pas un nombre n'est pas dessinée, de même qu'une bulle de taille négative, sauf si vous choisissez d'afficher les bulles négatives ; une bulle négative affichée est blanche, avec un mince contour noir, et sa dimension correspond à sa taille sans le signe moins. Les axes sont élargis pour qu'aucune bulle ne soit coupée, sauf si vous les fixez ; dans ce cas, les bulles sont coupées au bord de la zone de traçage. L'**effet 3D** ombre chaque bulle comme une balle ; les bulles restent des cercles plats. Pour modifier l'aspect des bulles, cliquez sur le bouton **Éléments du graphique** (+) et choisissez **Bulles** : **Échelle de taille des bulles** fixe la taille de la plus grande bulle, de 0 à 300 % (100 est la taille habituelle, et les bulles croissent moins vite que le nombre) ; **Afficher les bulles négatives** dessine les bulles de taille négative ; **La taille correspond à la surface** ou **La taille correspond à la largeur** précise ce que représente la taille. **Intervertir les lignes et les colonnes** n'est pas proposé pour un graphique à bulles, car ses nombres x, y et ses tailles ne sont pas de même nature. Passer un graphique au type à bulles place ses points selon ses numéros de catégorie (ou 1, 2, 3 pour des mots) et leur donne une taille unique ; repasser à l'ancien type conserve les tailles. Les graphiques à bulles sont dessinés à partir d'une partie de leurs bulles lorsqu'il y en a plus qu'une image ne peut en montrer ; les plus grandes sont toujours conservées.

Un graphique **empilé** superpose les séries les unes sur les autres. Un graphique **empilé à 100 %** donne à chaque pile la même hauteur, ce qui permet de voir les proportions. Un graphique en **nuage de points** place chaque point là où indiquent ses deux nombres.

Le graphique apparaît avec des exemples de nombres, au centre de la diapositive, et l'onglet **Format du graphique** s'ouvre. Un graphique est un objet comme une image ou une forme : faites-le glisser pour le déplacer, faites glisser une poignée pour modifier sa taille (le graphique est redessiné pour s'adapter, de sorte que ses textes gardent la bonne forme), et faites-le pivoter avec **Faire pivoter** dans le groupe **Dessin** de l'onglet **Accueil**.

## Saisir vos propres nombres

Sélectionnez le graphique et cliquez sur **Format du graphique > Modifier les données**. Un tableau s'ouvre.

- La première colonne contient les mots placés sous les points (les **catégories**), par exemple les mois.
- La première ligne contient le nom de chaque **série**, c'est-à-dire un ensemble de nombres, par exemple un produit.
- Les autres cellules contiennent les nombres.

Cliquez sur **Ajouter une ligne** ou **Ajouter une colonne** pour en ajouter, ou sur **Supprimer la dernière ligne** ou **Supprimer la dernière colonne** pour en retirer. Cliquez sur **OK**. Si une cellule ne contient pas un nombre, le graphique n'est pas modifié, et la barre d'état indique la ligne concernée. Un graphique peut comporter jusqu'à 200 catégories et 24 séries.

Pour un graphique en nuage de points, la première colonne contient les nombres qui placent les points de gauche à droite.

## Graphiques enregistrés par un autre programme

Certains graphiques enregistrés par d'autres programmes conservent leurs nombres dans un petit **classeur** (un fichier de feuille de calcul) stocké dans votre fichier. Sélectionnez un tel graphique et cliquez sur **Format du graphique > Modifier les données**. Le tableau affiche les cellules de ce classeur que le graphique lit. Modifiez un nombre, un nom sous un point ou le nom d'une série, puis cliquez sur **OK**. La modification est enregistrée à la fois dans le classeur et dans le graphique, en une seule étape annulable, de sorte que les autres programmes affichent eux aussi les nouveaux nombres.

Vous ne pouvez pas ajouter ni supprimer une ligne ou une colonne de ce type de graphique : **Données du graphique** et **Intervertir les lignes et les colonnes** sont grisés, car le graphique est lié à ces cellules. Il en va de même lorsque le graphique lit des cellules d'un autre fichier, une plage qui n'est ni une colonne ni une ligne, ou des cellules qui contiennent une formule, une date ou du texte là où un nombre est attendu. La commande est alors grisée, et son info-bulle indique la raison.

## Modifier l'apparence

Ces commandes se trouvent dans l'onglet **Format du graphique**. Chacune constitue une seule étape annulable, et le graphique conserve ses couleurs ainsi que le reste de son apparence.

- **Modifier le type de graphique** transforme le graphique en un autre type, avec les mêmes nombres. Pour passer à un type boursier, les séries doivent être dans l'ordre attendu par ce type ; sinon, le programme indique cet ordre et laisse le graphique inchangé.
- **Titre du graphique** affiche ou masque le titre. **Modifier le titre du graphique** change son texte.
- **Légende** est la clé qui indique la couleur de chaque série. Placez-la à droite, en haut, à gauche ou en bas, ou supprimez-la.
- **Axes** affiche ou masque la ligne de mots sous le graphique (les **catégories**) et la ligne de nombres à côté (les **valeurs**), et définit un titre pour chacune. Un graphique en secteurs n'a pas d'axes.
- **Quadrillage** trace des lignes discrètes à travers le graphique pour faciliter la lecture des nombres. Les lignes **principales** se placent aux nombres principaux sur le côté, et les lignes **secondaires** entre elles.
- **Styles de graphique** permet de choisir l'un des huit styles d'ensemble.
- **Étiquettes de données** inscrit chaque nombre sur sa colonne, son point ou son secteur.

## L'onglet Graphique

Sélectionnez un graphique : l'onglet **Graphique** s'ouvre à côté de l'onglet **Format du graphique**. Toutes les commandes de cet onglet modifient le graphique en une étape que vous pouvez annuler.

- **Éléments du graphique** ajoute, retire ou place une partie du graphique : **Axes**, **Titres des axes**, **Titre du graphique**, **Étiquettes de données** (ce qu'elles contiennent, leur emplacement et le signe qui les sépare), **Quadrillage**, **Légende**, **Barres d'erreur** (petites barres qui indiquent de combien un nombre peut varier), **Lignes** (lignes de chute, lignes haut-bas et barres haut-bas), **Tableau de données** (une grille des nombres sous le graphique, avec une colonne par catégorie ; sa liste active et désactive le tableau, et règle les traits entre les lignes, entre les colonnes, le contour et les repères de légende, qui affichent à côté de son nom la couleur de chaque série ; il est proposé pour les graphiques en colonnes, en courbes et en aires), et **Courbe de tendance** (une ligne qui indique la direction que prennent les nombres, avec son équation si vous le souhaitez).
- **Dispositions** règle plusieurs éléments à la fois, comme le titre, la légende, les étiquettes et le quadrillage.
- **Couleurs** attribue aux séries un nouveau jeu de couleurs. **Apparences** donne à l'ensemble du graphique une apparence, par exemple simple, épurée, sombre ou douce.
- **Intervertir les lignes et les colonnes** permute les données : les séries deviennent les mots placés sous les points, et ces mots deviennent les séries.
- **Données du graphique** affiche la liste des séries. Cochez celles à tracer, modifiez leurs noms et déplacez-les vers le haut ou vers le bas.
- **Modifier les données** ouvre le tableau des nombres.
- **Type de graphique** présente une image de chaque type. Choisissez un type pour l'ensemble du graphique, ou un type pour chaque série, par exemple des colonnes surmontées d'une courbe.
- **Mettre en forme l'élément du graphique** définit le remplissage et le trait de la zone du graphique, de la zone de traçage (le cadre dans lequel se trouvent les repères) ou d'une série. Pour une courbe, il permet aussi de régler son lissage et le repère placé à chaque point.
- **Sélection actuelle** affiche la liste des éléments du graphique : la zone du graphique, la zone de traçage et chaque série. Choisissez-en un, puis **Mettre en forme la sélection** ouvre la fenêtre de mise en forme pour cet élément. **Réinitialiser selon le style** supprime les réglages appliqués à l'élément choisi et rétablit ceux que lui donne le style du graphique. Pour la zone du graphique, il s'agit de son remplissage, de son trait et de la couleur de texte définie par une apparence (le texte clair de l'apparence sombre revient à la couleur de texte du thème). Pour la zone de traçage, il s'agit de son remplissage et de son trait. Pour une série, il s'agit de sa couleur (celle que donnent le choix de couleurs ou le style du graphique), de son contour, de ses repères tels que le type de graphique les prévoit, et des couleurs de ses points ; une courbe lissée reste lissée lorsque le type de graphique est un type lissé. Cette commande ne modifie ni les titres, ni la légende, ni les étiquettes, ni les axes, ni le quadrillage, ni les données, et elle ne change rien à un élément qui correspond déjà au style. Elle constitue une étape annulable.
- **Mettre en forme l'axe horizontal** et **Mettre en forme l'axe vertical** définissent les nombres minimal et maximal, la taille de chaque graduation, l'ordre, le point où l'autre axe coupe, l'apparence des nombres et les marques de graduation.

## Les boutons à côté d'un graphique

Trois petits boutons apparaissent à droite d'un graphique sélectionné.

- **Éléments du graphique** (le signe plus) ouvre le même menu que **Éléments du graphique** de l'onglet Graphique.
- **Styles et couleurs du graphique** (le pinceau) présente les jeux de couleurs et les apparences.
- **Filtres du graphique** (l'entonnoir) affiche la liste des séries. Décochez une série pour la retirer de l'image. Le fichier la conserve tout de même, et elle réapparaît lorsque vous la recochez. Un graphique affiche toujours au moins une série.

## Graphiques dans d'autres présentations

Un graphique d'un fichier **.pptx** s'ouvre comme un graphique modifiable lorsqu'il contient ses nombres dans le graphique lui-même. Si un graphique lit ses nombres dans une feuille de calcul conservée avec lui, vous pouvez tout modifier, sauf les nombres. Un graphique comportant des éléments que JeffDeck ne modifie pas, comme des effets spéciaux, est conservé tel quel.

## Enregistrement, impression et PDF

- Un fichier **.pptx** conserve le graphique en tant que graphique, de sorte qu'il s'ouvre comme graphique ici comme dans d'autres programmes.
- Un fichier **.odp** ne prévoit pas de place pour un graphique qui puisse s'ouvrir comme tel ici. JeffDeck enregistre alors le graphique sous forme d'image, et le message affiché après l'enregistrement l'indique.
- Le **PDF** et l'impression dessinent le graphique sous forme de traits, de formes et de texte réel, et non comme une image ; il reste donc net à toute taille.
