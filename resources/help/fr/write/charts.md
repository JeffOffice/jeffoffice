# Graphiques

<!-- keywords: graphique, graphiques, diagramme, histogramme, colonnes, barres, courbes, secteurs, anneau, aires, nuage de points, insérer un graphique, données du graphique, modifier les données, titre du graphique, légende, étiquettes de données, type de graphique, format du graphique, axes, titre de l'axe, quadrillage, style de graphique, éléments du graphique, dispositions, couleurs, apparences, graphique, inverser les lignes et les colonnes, type de graphique, mettre en forme l'axe, barres d'erreur, courbe de tendance, filtres du graphique, éléments du graphique -->

Un **graphique** transforme des nombres en image, sous forme de colonnes, de courbe ou de secteurs de camembert. Cette rubrique explique comment insérer un graphique dans un document, saisir ses nombres et modifier son aspect.

## Insérer un graphique

1. Placez le point d'insertion à l'endroit où le graphique doit apparaître.
2. Cliquez sur **Insertion > Graphique**, puis choisissez un type : colonnes, colonnes empilées, colonnes empilées à 100 %, barres, barres empilées, courbes, courbes avec marqueurs, secteurs, anneau, aires, aires empilées, nuage de points, radar, radar avec marqueurs, radar plein, haut-bas-fermeture, ouverture-haut-bas-fermeture, volume-haut-bas-fermeture, volume-ouverture-haut-bas-fermeture, bulles ou bulles avec effet 3D.

Un graphique **boursier** montre des cours : une ligne pour chaque catégorie, du cours le plus haut au cours le plus bas, avec un petit point pour la clôture ou, lorsqu'il existe une ouverture, une barre entre l'ouverture et la clôture (claire en cas de hausse, foncée en cas de baisse). Le graphique est construit à partir de vos colonnes telles quelles, de gauche à droite, et rien ne vérifie que les nombres correspondent à leur place. Placez-les donc dans cet ordre : haut, bas et clôture ; ouverture, haut, bas et clôture ; volume, haut, bas et clôture ; ou volume, ouverture, haut, bas et clôture. Si les colonnes sont dans un autre ordre, le graphique est tout de même dessiné, mais les repères ont un autre sens (le point de clôture se place sur la troisième colonne de cours, et la boîte va de la première à la dernière colonne de cours). Avec un volume, le volume est lu sur l'axe de gauche en colonnes, et les cours sont lus sur un second axe, à droite. Si le nombre de colonnes ne correspond pas au type choisi, JeffWrite indique combien il en faut et ne crée aucun graphique.

Un graphique à **bulles** montre trois nombres pour chaque point : sa position horizontale (x), sa hauteur (y) et la taille de sa bulle. Dans JeffCrunch, sélectionnez les cellules contenant les valeurs x dans la première colonne, puis, pour chaque série, une colonne de valeurs y et une colonne de tailles, de sorte que les colonnes après la première se suivent par paires. Une dernière colonne isolée constitue une série dont toutes les bulles ont la même taille (la même disposition, en lignes, fonctionne aussi). Avec seulement deux colonnes, toutes les bulles ont la même taille. Une seule colonne ou une seule ligne est refusée par un message, et aucun graphique n'est créé. Dans Write, Deck et Pub, **Modifier les données** liste d'abord les nombres x, puis, côte à côte, les nombres y de chaque série et ses tailles. La plus grande bulle occupe environ un quart de la hauteur de la zone de tracé du graphique, et chaque autre bulle est dessinée de sorte que sa surface, et non sa largeur, soit proportionnelle à sa taille. Une bulle de taille 0, sans taille, ou dont la taille n'est pas un nombre n'est pas dessinée, pas plus qu'une bulle de taille négative, sauf si vous choisissez d'afficher les bulles négatives. Une bulle négative affichée est blanche, avec un mince contour noir, et a la taille de sa valeur sans le signe moins. Les axes sont élargis pour qu'aucune bulle ne soit coupée, sauf si vous les fixez ; dans ce cas, les bulles sont coupées au bord de la zone de tracé. L'**effet 3D** ombre chaque bulle comme une boule ; les bulles restent des cercles plats. Pour modifier l'aspect des bulles, cliquez sur le bouton **Éléments du graphique** (+) et choisissez **Bulles** : **Échelle de taille des bulles** règle la taille de la plus grande bulle, de 0 à 300 % (100 est la taille habituelle ; les bulles grossissent plus lentement que le nombre), **Afficher les bulles négatives** dessine les bulles de taille négative, et **La taille correspond à la surface** ou **La taille correspond à la largeur** précise ce que représente la taille. **Inverser les lignes et les colonnes** n'est pas proposé pour un graphique à bulles, car ses nombres x, ses nombres y et ses tailles ne sont pas de même nature. Passer un graphique au type bulles place ses points selon ses numéros de catégorie (ou 1, 2, 3 pour des mots) et leur donne une taille unique ; revenir au type précédent conserve les tailles. Les graphiques à bulles sont dessinés à partir d'une partie de leurs bulles lorsqu'il y en a plus qu'une image ne peut en montrer, et les plus grandes sont toujours conservées.

Un graphique **empilé** superpose les séries les unes sur les autres. Un graphique **empilé à 100 %** donne à chaque pile la même hauteur, ce qui permet de voir des parts. Un graphique en **nuage de points** place chaque point là où indiquent ses deux nombres.

Le graphique est inséré avec des exemples de nombres, aligné sur le texte, comme une grande lettrine. L'onglet **Format du graphique** s'ouvre.

## Importer un graphique depuis un fichier

Placez le point d'insertion à l'endroit où le graphique doit apparaître, cliquez sur **Insertion > Graphique > À partir d'un fichier**, puis choisissez une présentation (.pptx), un document (.docx) ou un classeur (.xlsx). Si le fichier contient un seul graphique, il est inséré. S'il en contient plusieurs, une liste indique où se trouve chacun (la diapositive, la feuille ou le paragraphe qui le précède) ; choisissez-en un, puis cliquez sur **OK**. Au maximum les 200 premiers graphiques sont listés, et la liste indique s'il y en a davantage.

- Le graphique est inséré aligné sur le texte, en une seule étape annulable.
- Un graphique issu d'une présentation ou d'un document est accompagné de son classeur. Lorsque la grille peut contenir ses nombres, **Modifier les données** modifie les cellules, comme pour tout graphique accompagné d'un classeur.
- Un graphique issu d'un classeur est accompagné des nombres qu'il affiche, et non des cellules du classeur ; la barre d'état le signale. Lorsque la grille peut contenir ces nombres, **Modifier les données** les modifie ici, et jamais le classeur.
- Le graphique est une copie. Aucun lien vers le fichier n'est conservé, et une modification ultérieure du fichier n'est pas reprise. Un classeur que le graphique désigne par un nom de fichier ou une adresse web n'est jamais ouvert : le graphique conserve les nombres qu'il affiche.
- Un document conserve au maximum 300 classeurs de graphiques, pour un total de 64 Mo de leurs éléments. Au-delà, un graphique est accompagné des nombres qu'il affiche, et la barre d'état le signale.
- Certains graphiques sont insérés en lecture seule : le graphique est affiché tel quel, ses nombres ne peuvent pas être modifiés ici, et la barre d'état indique la raison. Les commandes de ses nombres sont estompées, et leurs info-bulles le précisent.
- Un graphique d'un type qui ne peut pas encore être dessiné est listé, mais le choisir n'insère rien, et un message le signale.

## Saisir vos propres nombres

Sélectionnez le graphique, puis cliquez sur **Format du graphique > Modifier les données**. Un tableau s'ouvre.

- La première colonne contient les mots placés sous les points (les **catégories**), par exemple les mois.
- La première ligne contient le nom de chaque **série**, c'est-à-dire un ensemble de nombres, par exemple un produit.
- Les autres cellules contiennent les nombres.

Cliquez sur **Ajouter une ligne** ou **Ajouter une colonne** pour en ajouter, ou sur **Supprimer la dernière ligne** ou **Supprimer la dernière colonne** pour en retirer. Cliquez sur **OK**. Si une cellule ne contient pas un nombre, le graphique n'est pas modifié, et la barre d'état indique la ligne concernée. Un graphique peut comporter jusqu'à 200 catégories et 24 séries.

Pour un nuage de points, la première colonne contient les nombres qui placent les points de gauche à droite.

Un graphique créé ici conserve aussi un petit classeur (un fichier de feuille de calcul) à l'intérieur de votre fichier, avec les mêmes mots et les mêmes nombres, afin qu'un autre logiciel puisse ouvrir les données du graphique. Les textes d'un graphique sont limités à 256 caractères, et un saut de ligne ou un autre caractère de commande devient une espace. Une série sans nom s'appelle **Série1**, **Série2**, et ainsi de suite. Lorsque le document contient déjà le nombre maximal de classeurs qu'il conserve, la barre d'état indique qu'un graphique n'a pas pu conserver son classeur, et le graphique garde ses nombres en lui-même.

## Graphiques enregistrés par d'autres logiciels

Certains graphiques enregistrés par d'autres logiciels conservent leurs nombres dans un petit **classeur** (un fichier de feuille de calcul) stocké à l'intérieur de votre fichier. Sélectionnez un tel graphique, puis cliquez sur **Format du graphique > Modifier les données**. Le tableau affiche les cellules de ce classeur que le graphique lit. Modifiez un nombre, un nom placé sous un point ou le nom d'une série, puis cliquez sur **OK**. La modification est portée à la fois dans le classeur et dans le graphique, en une seule étape annulable, de sorte que les autres logiciels affichent eux aussi les nouveaux nombres.

Vous ne pouvez ni ajouter ni supprimer une ligne ou une colonne d'un tel graphique, et **Données du graphique** et **Inverser les lignes et les colonnes** sont estompées, car le graphique est lié à ces cellules. Il en va de même lorsque le graphique lit des cellules d'un autre fichier, dans une plage qui n'est ni une seule colonne ni une seule ligne, ou dans des cellules contenant une formule, une date ou des mots là où un nombre est attendu. La commande est estompée, et son info-bulle indique la raison.

## Modifier l'aspect

Ces commandes se trouvent dans l'onglet **Format du graphique**. Chacune constitue une seule étape annulable, et le graphique conserve ses couleurs ainsi que le reste de son aspect.

- **Modifier le type de graphique** transforme le graphique en un autre type, avec les mêmes nombres. Pour passer à un type boursier, les séries doivent être dans l'ordre que ce type demande ; sinon, le programme indique cet ordre et laisse le graphique tel quel.
- **Titre du graphique** affiche ou masque le titre. **Modifier le titre du graphique** change son texte.
- **Légende** est la clé qui indique quelle couleur correspond à quelle série. Placez-la à droite, en haut, à gauche ou en bas, ou supprimez-la.
- **Axes** affiche ou masque la ligne de mots placée sous le graphique (les **catégories**) et la ligne de nombres à côté (les **valeurs**), et définit un titre pour chacune. Un graphique en secteurs n'a pas d'axes.
- **Quadrillage** trace des lignes discrètes sur le graphique pour faciliter la lecture des nombres. Les lignes **principales** se placent aux grandes valeurs sur le côté, et les lignes **secondaires** se placent entre elles.
- **Styles de graphique** choisit l'un des huit styles d'ensemble.
- **Étiquettes de données** inscrit chaque nombre sur sa colonne, son point ou sa part.
- **Habillage du texte**, **Texte de remplacement**, ainsi que **Hauteur** et **Largeur** fonctionnent comme pour les images. Voir [Ajouter et modifier des images](pictures).

## L'onglet Graphique

Sélectionnez un graphique : l'onglet **Graphique** s'ouvre à côté de l'onglet **Format du graphique**. Toutes les commandes de cet onglet modifient le graphique en une seule étape que vous pouvez annuler.

- **Éléments du graphique** ajoute, retire ou place un élément du graphique : **Axes**, **Titres des axes**, **Titre du graphique**, **Étiquettes de données** (leur contenu, leur emplacement et le séparateur entre elles), **Quadrillage**, **Légende**, **Barres d'erreur** (petites barres qui indiquent de combien un nombre peut varier), **Lignes** (lignes de chute, lignes haut-bas et barres haut-bas), **Tableau de données** (une grille des nombres sous le graphique, avec une colonne par catégorie ; sa liste l'affiche ou le masque, et règle les traits entre les lignes, les traits entre les colonnes, le contour et les clés de légende, qui affichent la couleur de chaque série à côté de son nom ; il est proposé pour les graphiques en colonnes, en courbes et en aires) et **Courbe de tendance** (une ligne qui montre vers où tendent les nombres, avec son équation si vous le souhaitez).
- **Dispositions** règle plusieurs éléments à la fois, comme le titre, la légende, les étiquettes et le quadrillage.
- **Couleurs** donne aux séries un nouveau jeu de couleurs. **Apparences** donne à l'ensemble du graphique une apparence, par exemple unie, épurée, sombre ou douce.
- **Inverser les lignes et les colonnes** retourne les nombres : les séries deviennent les mots placés sous les points, et ces mots deviennent les séries.
- **Données du graphique** liste les séries. Cochez celles à dessiner, changez leurs noms et déplacez-les vers le haut ou vers le bas.
- **Modifier les données** ouvre le tableau des nombres.
- **Type de graphique** présente une image de chaque type. Choisissez un seul type pour l'ensemble du graphique, ou un type pour chaque série, par exemple des colonnes avec une courbe par-dessus.
- **Mettre en forme l'élément du graphique** règle le remplissage et le trait de la zone du graphique, de la zone de tracé (le cadre où se placent les repères) ou d'une seule série. Pour une courbe, il règle aussi si elle est lissée et quel repère marque chaque point.
- **Sélection actuelle** liste les parties du graphique : la zone du graphique, la zone de tracé et chaque série. Choisissez-en une, puis **Mettre en forme la sélection** ouvre la fenêtre de mise en forme sur cette partie. **Rétablir selon le style** supprime les réglages appliqués à la partie choisie et lui rend ceux que son style lui attribue. Pour la zone du graphique, il s'agit de son remplissage, de son trait et de la couleur de texte qu'une apparence a définie (le texte clair de l'apparence sombre revient à la couleur de texte du thème). Pour la zone de tracé, il s'agit de son remplissage et de son trait. Pour une série, il s'agit de sa couleur (celle que lui donnent le choix de Couleurs ou le style du graphique), de son contour, de ses repères tels que le type de graphique les prévoit, et des couleurs de ses points ; une courbe lissée reste lissée lorsque le type de graphique est lui-même lissé. Cette commande ne modifie ni les titres, ni la légende, ni les étiquettes, ni les axes, ni le quadrillage, ni les données, et elle ne touche pas à une partie déjà conforme. Elle constitue une étape d'annulation.
- **Mettre en forme l'axe horizontal** et **Mettre en forme l'axe vertical** règlent les valeurs minimale et maximale, la taille de chaque graduation, l'ordre, l'endroit où l'autre axe coupe, l'aspect des nombres et les repères de graduation.

## Les boutons à côté d'un graphique

Trois petits boutons se trouvent à droite d'un graphique sélectionné.

- **Éléments du graphique** (le plus) ouvre le même menu que **Éléments du graphique** de l'onglet.
- **Styles et couleurs du graphique** (le pinceau) liste les jeux de couleurs et les apparences.
- **Filtres du graphique** (l'entonnoir) liste les séries. Décochez une série pour la retirer de l'image. Le fichier la conserve, de sorte qu'elle réapparaît lorsque vous la recochez. Un graphique affiche toujours au moins une série.

## Enregistrer un graphique dans un fichier OpenDocument

Si vous enregistrez le document au format **Texte OpenDocument** (`.odt`), chaque graphique est enregistré comme un objet distinct, et il se rouvre comme un graphique que vous pouvez modifier. Le type, les nombres, le titre, la légende, les étiquettes, les couleurs, les axes, le quadrillage, jusqu'à quatre courbes de tendance par série et les barres d'erreur sont conservés. Certains éléments ne peuvent pas être enregistrés dans ce format, comme le tableau de données, les lignes de chute, les lignes haut-bas, les barres haut-bas et les barres d'erreur dont vous avez saisi les valeurs. JeffWrite indique ce qui a été omis lors de l'enregistrement.

## Graphiques dans d'autres documents

JeffWrite affiche les graphiques qu'un document contient, et les conserve tels quels. Il peut modifier le type, le titre, la légende et les étiquettes d'un graphique qu'il sait écrire dans son intégralité. Si un graphique comporte des éléments que JeffWrite ne modifie pas, comme des effets spéciaux, il le signale et laisse le graphique intact. Si un graphique lit ses nombres dans une feuille de calcul conservée avec lui, vous pouvez tout modifier, sauf les nombres.
