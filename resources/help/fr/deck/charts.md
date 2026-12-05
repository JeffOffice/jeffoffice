# Graphiques

<!-- keywords: graphique, graphiques, diagramme, histogramme, graphique en colonnes, graphique à barres, graphique en courbes, graphique en secteurs, anneau, aires, nuage de points, insérer un graphique, graphique à partir d'un fichier, importer un graphique, données du graphique, modifier les données, titre du graphique, légende, étiquettes de données, type de graphique, format du graphique, axes, titre de l'axe, quadrillage, style de graphique, éléments du graphique, dispositions, couleurs, apparences, données du graphique, inverser les lignes et les colonnes, type de graphique, mettre en forme l'axe, barres d'erreur, courbe de tendance, filtres du graphique, éléments du graphique -->

Un **graphique** transforme des nombres en image, sous forme de colonnes, de courbe ou de secteurs de camembert. Cette rubrique explique comment insérer un graphique sur une diapositive, saisir ses nombres et modifier son apparence.

## Insérer un graphique sur une diapositive

1. Accédez à la diapositive où doit figurer le graphique.
2. Cliquez sur **Insertion > Graphique**, puis choisissez un type : colonnes, colonnes empilées, colonnes empilées à 100 %, barres, barres empilées, courbes, courbes avec marqueurs, secteurs, anneau, aires, aires empilées, nuage de points, radar, radar avec marqueurs, radar plein, haut-bas-fermeture, ouverture-haut-bas-fermeture, volume-haut-bas-fermeture, volume-ouverture-haut-bas-fermeture, bulles ou bulles avec effet 3D.

Un graphique **boursier** représente des cours : pour chaque catégorie, un trait relie le cours le plus haut au cours le plus bas, avec un petit point pour la clôture ou, lorsqu'il existe une ouverture, une barre entre l'ouverture et la clôture (claire en cas de hausse, foncée en cas de baisse). Le graphique est tracé à partir de vos colonnes telles qu'elles sont, de gauche à droite, et rien ne vérifie que les nombres correspondent à leur place. Placez donc vos données dans cet ordre : haut, bas et clôture ; ouverture, haut, bas et clôture ; volume, haut, bas et clôture ; ou volume, ouverture, haut, bas et clôture. Si les colonnes sont dans un autre ordre, le graphique est tout de même tracé, mais les repères ont un autre sens (le point de clôture se place sur la troisième colonne de cours, et la boîte relie la première colonne de cours à la dernière). Avec un volume, celui-ci est lu sur l'axe gauche en colonnes, et les cours sont lus sur un second axe, à droite. Si le nombre de colonnes ne correspond pas au type choisi, JeffOffice indique combien il en faut et ne crée aucun graphique.

Un graphique **à bulles** représente trois nombres pour chaque point : sa position horizontale (x), sa position verticale (y) et la taille de sa bulle. Dans JeffCrunch, sélectionnez les cellules contenant les valeurs x dans la première colonne, puis, pour chaque série, une colonne de valeurs y et une colonne de tailles, de sorte que les colonnes suivant la première viennent par paires ; une dernière colonne restante forme une série dont toutes les bulles ont la même taille (la même chose, en lignes, fonctionne aussi). Avec seulement deux colonnes, toutes les bulles ont la même taille. Une seule colonne ou une seule ligne est refusée avec un message, et aucun graphique n'est créé. Dans Write, Deck et Pub, **Modifier les données** liste d'abord les nombres x, puis, côte à côte, les nombres y de chaque série et ses tailles. La plus grande bulle occupe environ un quart de la hauteur de la zone de traçage du graphique, et chaque autre bulle est dessinée de sorte que sa surface, et non sa largeur, soit proportionnelle à sa taille. Une bulle de taille 0, sans taille ou dont la taille n'est pas un nombre n'est pas dessinée, pas plus qu'une bulle de taille négative, sauf si vous affichez les bulles négatives ; une bulle négative affichée est blanche, avec un mince contour noir, et sa taille correspond à sa valeur sans le signe moins. Les axes sont élargis pour qu'aucune bulle ne soit coupée, sauf si vous les fixez ; dans ce cas, les bulles sont coupées au bord de la zone de traçage. L'**effet 3D** ombre chaque bulle comme une boule ; les bulles restent des cercles plats. Pour modifier l'aspect des bulles, cliquez sur le bouton **Éléments du graphique** (+) et choisissez **Bulles** : **Échelle de taille des bulles** règle la taille de la plus grande bulle, de 0 à 300 % (100 % est la taille habituelle, et les bulles grandissent moins vite que le nombre) ; **Afficher les bulles négatives** dessine les bulles de taille négative ; **La taille correspond à la surface** ou **La taille correspond à la largeur** précise ce que représente la taille. **Inverser les lignes et les colonnes** n'est pas proposé pour un graphique à bulles, car ses valeurs x, ses valeurs y et ses tailles ne sont pas de même nature. Passer un graphique au type bulles place ses points selon ses nombres de catégories (ou 1, 2, 3 pour des mots) et leur donne une seule taille ; repasser au type précédent conserve les tailles. Les graphiques à bulles sont tracés à partir d'une partie de leurs bulles lorsqu'il y en a trop pour être affichées ; les plus grandes sont toujours conservées.

Un graphique **empilé** superpose les séries les unes sur les autres. Un graphique **empilé à 100 %** donne à chaque pile la même hauteur, ce qui permet de voir les parts de chacun. Un graphique **nuage de points** place chaque point là où indiquent ses deux nombres.

Le graphique apparaît avec des exemples de nombres, au milieu de la diapositive, et l'onglet **Format du graphique** s'ouvre. Un graphique est un objet comme une image ou une forme : faites-le glisser pour le déplacer, faites glisser une poignée pour le redimensionner (le graphique est retracé pour s'adapter, et ses textes gardent leur forme), et faites-le pivoter avec **Faire pivoter** dans le groupe **Dessin** de l'onglet **Accueil**.

## Importer un graphique depuis un fichier

Cliquez sur **Insertion > Graphique > À partir d'un fichier**, puis choisissez une présentation (.pptx), un document (.docx) ou un classeur (.xlsx). Si le fichier contient un seul graphique, il est inséré. S'il en contient plusieurs, une liste indique où se trouve chacun (la diapositive, la feuille ou le paragraphe qui le précède) ; choisissez-en un, puis cliquez sur **OK**. La liste affiche au maximum les 200 premiers graphiques et indique s'il y en a davantage.

- Le graphique est inséré au milieu de la diapositive, en une seule étape annulable.
- Un graphique issu d'une présentation ou d'un document est accompagné de son classeur. Lorsque la grille peut contenir ses nombres, **Modifier les données** modifie les cellules, comme pour tout graphique accompagné d'un classeur.
- Un graphique issu d'un classeur est accompagné des nombres qu'il affiche, et non des cellules du classeur ; la barre d'état vous l'indique. Lorsque la grille peut contenir ces nombres, **Modifier les données** les modifie ici, et jamais dans le classeur.
- Le graphique est une copie. Aucun lien vers le fichier n'est conservé, et une modification ultérieure du fichier ne le touche pas. Un classeur que le graphique désigne par un nom de fichier ou une adresse web n'est jamais ouvert : le graphique conserve les nombres qu'il affiche, et la barre d'état indique qu'il n'a pas pu conserver son classeur.
- Certains graphiques sont importés en lecture seule : le graphique est affiché tel quel, ses nombres ne peuvent pas être modifiés ici, et la barre d'état indique la raison (par exemple, le graphique contient des éléments conservés tels quels, ou il lit des cellules que la grille ne peut pas reproduire). Les commandes liées à ses nombres sont grisées, et leurs info-bulles le précisent.
- Un graphique d'un type qui ne peut pas encore être dessiné figure dans la liste, mais le choisir n'insère rien, et un message le signale.

## Saisir vos propres nombres

Sélectionnez le graphique et cliquez sur **Format du graphique > Modifier les données**. Un tableau s'ouvre.

- La première colonne contient les mots placés sous les points (les **catégories**), par exemple les mois.
- La première ligne contient le nom de chaque **série**, c'est-à-dire un ensemble de nombres, par exemple un produit.
- Les autres cellules contiennent les nombres.

Cliquez sur **Ajouter une ligne** ou **Ajouter une colonne** pour en ajouter, ou sur **Supprimer la dernière ligne** ou **Supprimer la dernière colonne** pour en retirer. Cliquez sur **OK**. Si une cellule ne contient pas un nombre, le graphique n'est pas modifié, et la barre d'état indique la ligne concernée. Un graphique peut comporter jusqu'à 200 catégories et 24 séries.

Pour un nuage de points, la première colonne contient les nombres qui placent les points de gauche à droite.

## Graphiques accompagnés d'un classeur : formules autorisées

Un graphique accompagné d'un classeur (créé ici, ou livré avec son classeur) ouvre ce classeur comme une feuille lorsque vous cliquez sur **Modifier les données** dans l'onglet **Graphique** ou **Format du graphique**. Saisissez dans n'importe quelle cellule, utilisez la barre de formule au-dessus des cellules, et servez-vous des onglets si le classeur compte plusieurs feuilles. Un nombre lu par le graphique peut être une formule, par exemple `=SOMME(B2:B5)`, ou une référence à une cellule d'une autre feuille du même classeur. Cliquez sur **Terminer** : le graphique affiche le contenu actuel des cellules. Le classeur, avec ses formules, et les nombres du graphique sont enregistrés ensemble, en une seule étape annulable. **Annuler** ou **Échap** ne modifie rien.

La feuille n'ouvre jamais un autre fichier et ne va jamais chercher quoi que ce soit sur le web. Un classeur très volumineux n'est pas ouvert comme feuille. Si vous ajoutez une ligne ou une colonne au-dessus ou à l'intérieur des cellules lues par le graphique, celui-ci les suit. Si vous ajoutez, supprimez, renommez ou déplacez une feuille, ou si vous supprimez les cellules lues par le graphique, la feuille l'indique, et **Terminer** attend que vous annuliez cette action.

Les cellules lues par le graphique sont signalées par une couleur, et une ligne au-dessus des cellules les désigne. Pour ajouter une série à un graphique créé ici, remplissez la colonne située juste à droite de la dernière série, avec son nom en haut et un nombre dessous. Pour ajouter un point, remplissez la ligne située juste sous le dernier point. Choisissez **Terminer** : le graphique les prend en compte. Pour retirer la dernière série ou le dernier point, videz sa colonne ou sa ligne. Un espace, c'est-à-dire une colonne ou une ligne vide entre deux autres, n'est pas pris en compte ; une cellule vide, ou une erreur comme #DIV/0!, correspond à un vide dans le graphique.

**Sélectionner les données** et **Inverser les lignes et les colonnes** restent disponibles pour un graphique créé ici tant que ses cellules sont alignées ainsi. Elles reconstruisent le classeur à partir des nombres du graphique, de sorte qu'une formule devient son résultat (Annuler la restaure). Si vous éloignez les cellules les unes des autres, par exemple en insérant une colonne entre deux séries, **Terminer** le signale d'abord et vous permet de revenir en arrière. Une série masquée avec le filtre du graphique reste masquée lorsque vous modifiez les données, et la feuille affiche toutes ses cellules.

## Graphiques enregistrés par un autre logiciel

Certains graphiques enregistrés par d'autres logiciels conservent leurs nombres dans un petit **classeur** (fichier de tableur) stocké à l'intérieur de votre fichier. Sélectionnez un tel graphique et cliquez sur **Format du graphique > Modifier les données**. Le tableau affiche les cellules de ce classeur que le graphique lit. Modifiez un nombre, un nom sous un point ou le nom d'une série, puis cliquez sur **OK**. La modification est enregistrée dans le classeur et dans le graphique à la fois, en une seule étape annulable, de sorte que les autres logiciels affichent eux aussi les nouveaux nombres.

Vous ne pouvez pas ajouter ni retirer une ligne ou une colonne d'un tel graphique, et **Données du graphique** ainsi que **Inverser les lignes et les colonnes** sont grisées, car le graphique est lié à ces cellules. Il en va de même lorsque le graphique lit des cellules d'un autre fichier, dans une plage qui n'est pas une seule colonne ou une seule ligne, ou dans des cellules qui contiennent une formule, une date ou des mots là où un nombre serait attendu. La commande est grisée, et son info-bulle en indique la raison.

## Modifier l'apparence

Ces commandes se trouvent dans l'onglet **Format du graphique**. Chacune constitue une seule étape annulable, et le graphique conserve ses couleurs et le reste de son apparence.

- **Changer le type de graphique** transforme le graphique en un autre type, avec les mêmes nombres. Pour passer à un type boursier, les séries doivent être dans l'ordre demandé par ce type ; si ce n'est pas le cas, le logiciel vous indique l'ordre attendu et laisse le graphique tel quel.
- **Titre du graphique** affiche ou masque le titre. **Modifier le titre du graphique** change son texte.
- **Légende** est la clé qui indique la couleur de chaque série. Placez-la à droite, en haut, à gauche ou en bas, ou supprimez-la.
- **Axes** affiche ou masque la ligne de mots sous le graphique (les **catégories**) et la ligne de nombres à côté (les **valeurs**), et définit un titre pour chacune. Un graphique en secteurs n'a pas d'axes.
- **Quadrillage** trace de légères lignes à travers le graphique pour faciliter la lecture des nombres. Les lignes **principales** se situent aux nombres principaux sur le côté, et les lignes **secondaires** se situent entre elles.
- **Styles de graphique** permet de choisir l'un des huit styles d'ensemble.
- **Étiquettes de données** inscrit chaque nombre sur sa colonne, son point ou sa part.

## L'onglet Graphique

Sélectionnez un graphique : l'onglet **Graphique** s'ouvre à côté de l'onglet **Format du graphique**. Toutes les commandes de cet onglet modifient le graphique en une seule étape annulable.

- **Éléments du graphique** ajoute, retire ou place un élément du graphique : **Axes**, **Titres des axes**, **Titre du graphique**, **Étiquettes de données** (ce qu'elles affichent, où elles se placent et le signe qui les sépare), **Quadrillage**, **Légende**, **Barres d'erreur** (petites barres qui indiquent de combien un nombre peut varier), **Traits** (lignes de chute, lignes haut-bas et barres haut-bas), **Tableau de données** (une grille des nombres sous le graphique, avec une colonne par catégorie ; sa liste l'active ou le désactive, et règle les traits entre les lignes, entre les colonnes, le contour et les clés de légende, qui affichent à côté de son nom la couleur de chaque série ; il est proposé pour les graphiques en colonnes, en courbes et en aires), et **Courbe de tendance** (une droite qui indique vers où tendent les nombres, avec son équation si vous le souhaitez).
- **Dispositions** règle plusieurs éléments à la fois, comme le titre, la légende, les étiquettes et le quadrillage.
- **Couleurs** attribue aux séries un nouveau jeu de couleurs. **Apparences** donne au graphique entier un aspect, comme simple, épuré, sombre ou doux.
- **Inverser les lignes et les colonnes** permute les données : les séries deviennent les mots placés sous les points, et ces mots deviennent les séries.
- **Données du graphique** liste les séries. Cochez celles à tracer, modifiez leurs noms et déplacez-les vers le haut ou vers le bas.
- **Modifier les données** ouvre le tableau des nombres.
- **Type de graphique** présente une image de chaque type. Choisissez un type pour l'ensemble du graphique, ou un type pour chaque série, par exemple des colonnes avec une courbe par-dessus.
- **Mettre en forme l'élément du graphique** définit le remplissage et le trait de la zone du graphique, de la zone de traçage (le cadre où se placent les repères) ou d'une série. Pour une courbe, il indique aussi si elle est lissée et quel repère marque chaque point.
- **Sélection actuelle** liste les parties du graphique : la zone du graphique, la zone de traçage et chaque série. Choisissez-en une : **Mettre en forme la sélection** ouvre la fenêtre de mise en forme sur cette partie. **Rétablir selon le style** supprime ce qui a été défini sur la partie choisie et lui redonne ce que le style du graphique lui attribue. Pour la zone du graphique, il s'agit de son remplissage, de son trait et de la couleur de texte définie par une apparence (le texte clair de l'apparence sombre revient à la couleur de texte du thème). Pour la zone de traçage, il s'agit de son remplissage et de son trait. Pour une série, il s'agit de sa couleur (celle que lui attribue le choix Couleurs ou le style du graphique), de son contour, de ses repères tels que le type de graphique les prévoit, et des couleurs de ses points ; une courbe lissée reste lissée lorsque le type de graphique est un type lissé. Cette commande ne modifie ni les titres, ni la légende, ni les étiquettes, ni les axes, ni le quadrillage, ni les données, et elle n'agit pas sur une partie qui correspond déjà au style. Elle constitue une étape d'Annuler.
- **Mettre en forme l'axe horizontal** et **Mettre en forme l'axe vertical** règlent les valeurs minimale et maximale, la taille de chaque graduation, l'ordre, l'endroit où l'autre axe coupe, l'apparence des nombres et les marques de graduation.

## Les boutons à côté d'un graphique

Trois petits boutons se trouvent à droite d'un graphique sélectionné.

- **Éléments du graphique** (le plus) ouvre le même menu que **Éléments du graphique** de l'onglet.
- **Couleurs et styles du graphique** (le pinceau) affiche la liste des jeux de couleurs et des apparences.
- **Filtres du graphique** (l'entonnoir) affiche la liste des séries. Décochez une série pour la retirer de l'affichage. Le fichier la conserve toutefois, de sorte qu'elle réapparaît lorsque vous la cochez de nouveau. Un graphique conserve toujours au moins une série affichée.

## Graphiques dans d'autres présentations

Un graphique d'un fichier **.pptx** s'ouvre comme un graphique modifiable lorsqu'il contient ses nombres à l'intérieur du graphique. Si un graphique lit ses nombres dans une feuille de calcul conservée avec lui, vous pouvez tout modifier sauf les nombres. Un graphique comportant des éléments que JeffDeck ne modifie pas, comme des effets spéciaux, est conservé tel quel.

## Enregistrement, impression et PDF

- Un fichier **.pptx** conserve le graphique en tant que graphique, de sorte qu'il s'ouvre comme graphique ici comme dans d'autres logiciels.
- Un fichier **.odp** ne prévoit pas d'emplacement pour un graphique qui s'ouvrirait comme tel ici. JeffDeck enregistre le graphique sous forme d'image, et le message affiché après l'enregistrement l'indique.
- Le **PDF** et l'impression dessinent le graphique sous forme de traits, de formes et de texte réel, et non d'image : il reste net à toute taille.
