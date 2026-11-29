# Graphiques

<!-- keywords: graphique, graphiques, diagramme, histogramme, graphique en colonnes, graphique à barres, graphique en courbes, graphique circulaire, anneau, aires, nuage de points, insérer un graphique, données du graphique, modifier les données, titre du graphique, légende, étiquettes de données, type de graphique, format du graphique, axes, titre de l'axe, quadrillage, style de graphique, éléments du graphique, dispositions, couleurs, apparences, données du graphique, inverser les lignes et les colonnes, modifier le type de graphique, mettre en forme l'axe, barres d'erreur, courbe de tendance, filtres du graphique, éléments du graphique -->

Un **graphique** transforme des nombres en image, sous forme de colonnes, de courbe ou de secteurs de camembert. Cette rubrique explique comment insérer un graphique dans un document, saisir ses nombres et modifier son apparence.

## Insérer un graphique

1. Placez le point d'insertion à l'endroit où le graphique doit apparaître.
2. Cliquez sur **Insertion > Graphique**, puis choisissez un type : colonne, colonnes empilées, colonnes empilées à 100 %, barres, barres empilées, courbes, courbes avec marqueurs, secteurs, anneau, aires, aires empilées, nuage de points, radar, radar avec marqueurs, radar plein, plus haut-plus bas-fermeture, ouverture-plus haut-plus bas-fermeture, volume-plus haut-plus bas-fermeture, volume-ouverture-plus haut-plus bas-fermeture, bulles, ou bulles avec effet 3D.

Un graphique **boursier** montre des cours : une ligne pour chaque catégorie, du cours le plus haut au cours le plus bas, avec un petit point pour la clôture ou, lorsqu'il existe une ouverture, une barre entre l'ouverture et la clôture (claire en cas de hausse, foncée en cas de baisse). Le graphique est construit à partir de vos colonnes dans l'ordre où elles se présentent, de gauche à droite, et rien ne vérifie que les nombres correspondent à leur place. Placez-les donc dans cet ordre : plus haut, plus bas et clôture ; ouverture, plus haut, plus bas et clôture ; volume, plus haut, plus bas et clôture ; ou volume, ouverture, plus haut, plus bas et clôture. Si les colonnes sont dans un autre ordre, le graphique est tout de même tracé, mais les repères ont un autre sens (le point de clôture est placé sur la troisième colonne de cours, et la boîte va de la première colonne de cours à la dernière). Avec un volume, celui-ci est lu sur l'axe de gauche sous forme de colonnes, et les cours sont lus sur un second axe à droite. Si le nombre de colonnes ne correspond pas au type, JeffOffice indique combien il en faut et ne crée pas de graphique.

Un graphique à **bulles** montre trois nombres pour chaque point : sa position horizontale (x), sa position verticale (y) et la taille de sa bulle (taille). Dans JeffCrunch, sélectionnez les cellules contenant les valeurs x dans la première colonne, puis, pour chaque série, une colonne de valeurs y et une colonne de tailles, de sorte que les colonnes après la première se présentent par paires ; une dernière colonne restante forme une série dont toutes les bulles ont la même taille (même principe en lignes). Avec seulement deux colonnes, toutes les bulles ont la même taille. Une seule colonne ou une seule ligne est refusée avec un message, et aucun graphique n'est créé. Dans Write, Deck et Pub, **Modifier les données** liste d'abord les nombres x, puis, côte à côte, les nombres y de chaque série et ses tailles. La plus grande bulle occupe environ un quart de la hauteur de la zone de traçage du graphique, et chaque autre bulle est dessinée de manière que sa surface, et non sa largeur, soit proportionnelle à sa taille. Une bulle de taille 0, sans taille, ou dont la taille n'est pas un nombre n'est pas dessinée ; il en va de même pour une bulle de taille négative, sauf si vous affichez les bulles négatives. Une bulle négative affichée est blanche, avec un mince contour noir, et sa taille correspond à sa valeur sans le signe moins. Les axes sont élargis pour qu'aucune bulle ne soit coupée, sauf si vous les fixez ; dans ce cas, les bulles sont coupées au bord de la zone de traçage. L'**effet 3D** ombre chaque bulle comme une boule ; les bulles restent des cercles plats. Pour modifier l'aspect des bulles, cliquez sur le bouton **Éléments du graphique** (+) et choisissez **Bulles** : **Échelle de taille des bulles** définit la taille de la plus grande bulle, de 0 à 300 % (100 % est la taille habituelle, et les bulles grandissent plus lentement que le nombre) ; **Afficher les bulles négatives** dessine les bulles de taille négative ; **La taille correspond à la surface** ou **La taille correspond à la largeur** précise ce que représente la taille. **Inverser les lignes et les colonnes** n'est pas proposé pour un graphique à bulles, car ses nombres x, ses nombres y et ses tailles ne sont pas de même nature. Passer un graphique au type à bulles place ses points selon ses nombres de catégories (ou 1, 2, 3 pour des mots) et leur donne une seule taille ; repasser à un autre type conserve les tailles. Un graphique à bulles est tracé à partir d'une partie de ses bulles lorsqu'il y en a trop pour qu'une image puisse les montrer, et les plus grandes sont toujours conservées.

Un graphique **empilé** superpose les séries les unes sur les autres. Un graphique **empilé à 100 %** donne à chaque pile la même hauteur, ce qui permet de voir des proportions. Un graphique en **nuage de points** place chaque point là où indiquent ses deux nombres.

Le graphique apparaît avec des nombres d'exemple, aligné sur le texte, comme une grande lettre. L'onglet **Format du graphique** s'ouvre.

## Saisir vos propres nombres

Sélectionnez le graphique, puis cliquez sur **Format du graphique > Modifier les données**. Un tableau s'ouvre.

- La première colonne contient les mots placés sous les points (les **catégories**), par exemple les mois.
- La première ligne contient le nom de chaque **série**, c'est-à-dire un ensemble de nombres, par exemple un produit.
- Les autres cellules contiennent les nombres.

Cliquez sur **Ajouter une ligne** ou **Ajouter une colonne** pour en ajouter, ou sur **Supprimer la dernière ligne** ou **Supprimer la dernière colonne** pour en retirer. Cliquez sur **OK**. Si une cellule ne contient pas un nombre, le graphique n'est pas modifié, et la barre d'état indique la ligne concernée. Un graphique peut comporter jusqu'à 200 catégories et 24 séries.

Pour un nuage de points, la première colonne contient les nombres qui placent les points de gauche à droite.

## Graphiques enregistrés par un autre logiciel

Certains graphiques enregistrés par d'autres logiciels conservent leurs nombres dans un petit **classeur** (un fichier de tableur) stocké dans votre fichier. Sélectionnez un tel graphique, puis cliquez sur **Format du graphique > Modifier les données**. Le tableau affiche les cellules de ce classeur que lit le graphique. Modifiez un nombre, un nom placé sous un point ou le nom d'une série, puis cliquez sur **OK**. La modification est enregistrée à la fois dans le classeur et dans le graphique, en une seule étape annulable, de sorte que les autres logiciels affichent eux aussi les nouveaux nombres.

Vous ne pouvez ni ajouter ni supprimer une ligne ou une colonne de ce type de graphique. **Données du graphique** et **Inverser les lignes et les colonnes** sont grisées, car le graphique est lié à ces cellules. Il en va de même lorsque le graphique lit des cellules d'un autre fichier, une plage qui n'est ni une colonne ni une ligne, ou des cellules contenant une formule, une date ou du texte là où un nombre est attendu. La commande est alors grisée, et son info-bulle indique la raison.

## Modifier l'apparence

Ces commandes se trouvent sous l'onglet **Format du graphique**. Chacune peut être annulée en une seule étape, et le graphique conserve ses couleurs ainsi que le reste de son aspect.

- **Modifier le type de graphique** transforme le graphique en un autre type, avec les mêmes nombres. Pour passer à un type boursier, les séries doivent être dans l'ordre demandé par ce type ; sinon, le programme indique cet ordre et laisse le graphique inchangé.
- **Titre du graphique** affiche ou masque le titre. **Modifier le titre du graphique** change son texte.
- **Légende** est la clé qui indique la couleur de chaque série. Placez-la à droite, en haut, à gauche ou en bas, ou supprimez-la.
- **Axes** affiche ou masque la ligne de mots sous le graphique (les **catégories**) et la ligne de nombres à côté (les **valeurs**), et définit un titre pour chacune. Un graphique en secteurs n'a pas d'axes.
- **Quadrillage** trace des lignes discrètes sur le graphique pour aider l'œil à suivre les nombres. Les lignes **principales** se trouvent aux nombres principaux sur le côté, et les lignes **secondaires** se trouvent entre elles.
- **Styles de graphique** permet de choisir l'un des huit styles généraux.
- **Étiquettes de données** écrit chaque nombre sur sa colonne, son point ou son secteur.
- **Renvoyer à la ligne automatiquement**, **Texte de remplacement**, ainsi que **Hauteur** et **Largeur** fonctionnent comme pour les images. Voir [Ajouter et modifier des images](pictures).

## L'onglet Graphique

Sélectionnez un graphique : l'onglet **Graphique** s'ouvre à côté de l'onglet **Format du graphique**. Toutes les commandes de cet onglet modifient le graphique en une étape annulable.

- **Éléments du graphique** ajoute, retire ou place un élément du graphique : **Axes**, **Titres des axes**, **Titre du graphique**, **Étiquettes de données** (ce qu'elles contiennent, où elles se placent et le séparateur entre elles), **Quadrillage**, **Légende**, **Barres d'erreur** (petites barres indiquant de combien un nombre peut varier), **Traits** (lignes de chute, lignes haut-bas et barres haut-bas), **Tableau de données** (une grille des nombres sous le graphique, avec une colonne par catégorie ; sa liste affiche et masque le tableau, et règle les traits entre les lignes, les traits entre les colonnes, le contour et les clés de légende, qui montrent la couleur de chaque série à côté de son nom ; il est proposé pour les graphiques en colonnes, en courbes et en aires), et **Courbe de tendance** (une ligne indiquant vers où tendent les nombres, avec son équation si vous le souhaitez).
- **Dispositions** règle plusieurs éléments à la fois, comme le titre, la légende, les étiquettes et le quadrillage.
- **Couleurs** attribue aux séries un nouveau jeu de couleurs. **Apparences** donne à l'ensemble du graphique un aspect, par exemple sobre, épuré, sombre ou doux.
- **Inverser les lignes et les colonnes** retourne les nombres : les séries deviennent les mots placés sous les points, et ces mots deviennent les séries.
- **Données du graphique** liste les séries. Cochez celles à tracer, modifiez leurs noms et déplacez-les vers le haut ou vers le bas.
- **Modifier les données** ouvre le tableau des nombres.
- **Type de graphique** affiche un aperçu de chaque type. Choisissez un type pour l'ensemble du graphique, ou un type pour chaque série, par exemple des colonnes avec une courbe par-dessus.
- **Mettre en forme l'élément du graphique** règle le remplissage et le trait de la zone du graphique, de la zone de traçage (le cadre dans lequel se trouvent les repères) ou d'une seule série. Pour une courbe, il permet aussi de définir si elle est lissée et quel repère figure à chaque point.
- **Sélection actuelle** liste les éléments du graphique : la zone du graphique, la zone de traçage et chaque série. Choisissez-en un, puis **Mettre en forme la sélection** ouvre la fenêtre de mise en forme pour cet élément. **Rétablir selon le style** supprime ce qui a été défini sur l'élément choisi et lui redonne l'aspect que lui attribue le style du graphique. Pour la zone du graphique, il s'agit de son remplissage, de son trait et de la couleur du texte définie par une apparence (le texte clair de l'apparence sombre revient à la couleur de texte du thème). Pour la zone de traçage, il s'agit de son remplissage et de son trait. Pour une série, il s'agit de sa couleur (celle que lui attribuent le choix de couleurs ou le style du graphique), de son contour, de ses repères tels que le type de graphique les prévoit, et des couleurs de ses points ; une courbe lissée reste lissée si le type de graphique l'est. Cette commande ne modifie ni les titres, ni la légende, ni les étiquettes, ni les axes, ni le quadrillage, ni les données, et ne fait rien à un élément déjà conforme au style. Elle peut être annulée en une étape.
- **Mettre en forme l'axe horizontal** et **Mettre en forme l'axe vertical** définissent les valeurs minimale et maximale, la taille de chaque graduation, l'ordre, le point où l'autre axe coupe, l'aspect des nombres et les repères de graduation.

## Les boutons à côté d'un graphique

Trois petits boutons apparaissent à droite d'un graphique sélectionné.

- **Éléments du graphique** (le signe plus) ouvre le même menu que **Éléments du graphique** de l'onglet.
- **Styles et couleurs du graphique** (le pinceau) affiche les jeux de couleurs et les apparences.
- **Filtres du graphique** (l'entonnoir) liste les séries. Décochez une série pour la retirer de l'image. Le fichier la conserve tout de même, et elle réapparaît lorsque vous la cochez à nouveau. Un graphique affiche toujours au moins une série.

## Enregistrer un graphique dans un fichier OpenDocument

Si vous enregistrez le document au format **Texte OpenDocument** (`.odt`), chaque graphique est enregistré comme un objet à part entière, et il se rouvre sous forme de graphique modifiable. Le type, les nombres, le titre, la légende, les étiquettes, les couleurs, les axes, le quadrillage, jusqu'à quatre courbes de tendance par série et les barres d'erreur sont conservés. Certains éléments ne peuvent pas être enregistrés dans ce format, comme le tableau de données, les lignes de chute, les lignes haut-bas, les barres haut-bas, et les barres d'erreur dont vous avez saisi les valeurs. JeffWrite indique ce qui a été omis lors de l'enregistrement.

## Graphiques dans d'autres documents

JeffWrite affiche les graphiques contenus dans un document et les conserve tels quels. Il peut modifier le type, le titre, la légende et les étiquettes d'un graphique qu'il sait écrire dans son intégralité. Si un graphique comporte des éléments que JeffWrite ne modifie pas, comme des effets spéciaux, le programme le signale et laisse ce graphique intact. Si un graphique lit ses nombres dans une feuille de calcul enregistrée avec lui, vous pouvez tout modifier sauf les nombres.
