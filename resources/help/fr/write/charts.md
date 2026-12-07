# Graphiques

<!-- keywords: graphique, graphiques, diagramme, histogramme en colonnes, graphique à barres, graphique en courbes, graphique en secteurs, anneau, aire, nuage de points, insérer un graphique, données du graphique, modifier les données, titre du graphique, légende, étiquettes de données, type de graphique, format du graphique, axes, titre de l'axe, quadrillage, style de graphique, éléments du graphique, dispositions, couleurs, apparences, inverser les lignes et les colonnes, type de graphique, mettre en forme l'axe, barres d'erreur, courbe de tendance, filtres du graphique, éléments du graphique -->

Un **graphique** transforme des nombres en image, par exemple des colonnes, une courbe ou des parts de tarte. Cette rubrique explique comment insérer un graphique dans un document, saisir ses nombres et modifier son apparence.

## Insérer un graphique

1. Placez le point d'insertion à l'endroit où le graphique doit apparaître.
2. Cliquez sur **Insertion > Graphique**, puis choisissez un type : colonnes, colonnes empilées, colonnes empilées à 100 %, barres, barres empilées, courbes, courbes avec marqueurs, secteurs, anneau, aires, aires empilées, nuage de points, radar, radar avec marqueurs, radar plein, haut-bas-fermeture, ouverture-haut-bas-fermeture, volume-haut-bas-fermeture, volume-ouverture-haut-bas-fermeture, bulles ou bulles avec effet 3D.

Un graphique **boursier** montre des cours : une ligne pour chaque catégorie, du cours le plus haut au cours le plus bas, avec un petit point pour la clôture ou, lorsqu'il existe une ouverture, une barre entre l'ouverture et la clôture (claire en cas de hausse, foncée en cas de baisse). Le graphique est tracé à partir de vos colonnes telles qu'elles sont, de gauche à droite, et rien ne vérifie que les nombres correspondent à leur place. Placez-les donc dans cet ordre : haut, bas et clôture ; ouverture, haut, bas et clôture ; volume, haut, bas et clôture ; ou volume, ouverture, haut, bas et clôture. Si les colonnes sont dans un autre ordre, le graphique est tout de même tracé, mais les repères ont un autre sens (le point de clôture se place sur la troisième colonne de cours, et la boîte va de la première à la dernière colonne de cours). Avec un volume, celui-ci est lu sur l'axe de gauche et les cours sont lus sur un second axe, à droite. Si le nombre de colonnes ne convient pas au type choisi, JeffOffice indique combien il en faut et ne crée aucun graphique.

Un graphique à **bulles** montre trois nombres pour chaque point : sa position horizontale (x), sa position verticale (y) et la taille de sa bulle. Dans JeffCrunch, sélectionnez les cellules contenant les valeurs x dans la première colonne, puis, pour chaque série, une colonne de valeurs y et une colonne de tailles, de sorte que les colonnes après la première forment des paires. Une dernière colonne isolée constitue une série dont toutes les bulles ont la même taille (la même disposition, en lignes, fonctionne aussi). Avec seulement deux colonnes, toutes les bulles ont la même taille. Une seule colonne ou une seule ligne est refusée avec un message, et aucun graphique n'est créé. Dans Write, Deck et Pub, **Modifier les données** affiche d'abord les nombres x, puis, côte à côte, les nombres y de chaque série et ses tailles. La plus grande bulle occupe environ un quart de la hauteur de la zone de traçage, et chaque autre bulle est dessinée de sorte que sa surface, et non sa largeur, soit proportionnelle à sa taille. Une bulle de taille 0, sans taille ou dont la taille n'est pas un nombre n'est pas dessinée, pas plus qu'une bulle de taille négative, sauf si vous affichez les bulles négatives ; une bulle négative affichée est blanche, avec un mince contour noir, et sa taille est celle de sa valeur sans le signe moins. Les axes sont élargis pour qu'aucune bulle ne soit coupée, sauf si vous les fixez ; dans ce cas, les bulles sont coupées au bord de la zone de traçage. L'**effet 3D** ombre chaque bulle comme une boule ; les bulles restent des cercles plats. Pour modifier l'aspect des bulles, cliquez sur le bouton **Éléments du graphique** (+) et choisissez **Bulles** : **Échelle de taille des bulles** règle la taille de la plus grande bulle, de 0 à 300 % (100 % est la taille habituelle ; les bulles grandissent moins vite que le nombre), **Afficher les bulles négatives** dessine les bulles de taille négative, et **La taille correspond à la surface** ou **La taille correspond à la largeur** précise ce que représente la taille. **Inverser les lignes et les colonnes** n'est pas proposé pour un graphique à bulles, car ses valeurs x, ses valeurs y et ses tailles ne sont pas de même nature. Passer un graphique au type bulles place ses points selon ses numéros de catégorie (ou 1, 2, 3 pour des mots) et leur donne une seule taille ; repasser à l'ancien type conserve les tailles. Les graphiques à bulles sont tracés à partir d'une partie de leurs bulles lorsqu'il y en a plus qu'une image ne peut en montrer ; les plus grandes sont toujours conservées.

Un graphique **empilé** superpose les séries. Un graphique **empilé à 100 %** donne à chaque pile la même hauteur, ce qui permet de voir des proportions. Un graphique en **nuage de points** place chaque point là où indiquent ses deux nombres.

Le graphique s'insère avec des exemples de nombres, aligné sur le texte, comme une grande lettre. L'onglet **Format du graphique** s'ouvre.

## Importer un graphique depuis un fichier

Placez le point d'insertion à l'endroit où le graphique doit apparaître, cliquez sur **Insertion > Graphique > À partir d'un fichier**, puis choisissez une présentation (.pptx), un document (.docx) ou un classeur (.xlsx). Si le fichier contient un seul graphique, celui-ci est inséré. S'il en contient plusieurs, une liste indique où se trouve chacun (la diapositive, la feuille ou le paragraphe qui le précède) ; choisissez-en un et cliquez sur **OK**. Au maximum les 200 premiers graphiques sont listés, et la liste indique s'il en existe davantage.

- Le graphique s'insère aligné sur le texte, en une seule étape d'annulation.
- Un graphique provenant d'une présentation ou d'un document est accompagné de son classeur. Lorsque la grille peut accueillir ses nombres, **Modifier les données** modifie les cellules, comme pour tout graphique disposant d'un classeur.
- Un graphique provenant d'un classeur est accompagné des nombres qu'il affiche, et non des cellules du classeur ; la barre d'état le signale. Lorsque la grille peut accueillir ces nombres, **Modifier les données** les modifie ici, et jamais dans le classeur.
- Le graphique est une copie. Aucun lien vers le fichier n'est conservé, et une modification ultérieure du fichier ne lui parvient pas. Un classeur que le graphique désigne par un nom de fichier ou une adresse web n'est jamais ouvert : le graphique conserve les nombres qu'il affiche.
- Un document conserve au maximum 300 classeurs de graphiques, pour un total de 64 Mo pour l'ensemble de leurs parties. Un graphique au-delà de cette limite est inséré avec les nombres qu'il affiche, et la barre d'état l'indique.
- Certains graphiques sont insérés en lecture seule : le graphique s'affiche tel quel, ses nombres ne peuvent pas être modifiés ici, et la barre d'état en donne la raison. Les commandes de ses nombres sont estompées, et leurs info-bulles le précisent.
- Un graphique d'un type qui ne peut pas encore être dessiné est listé, mais le choisir n'insère rien, et un message le signale.

## Saisir vos propres nombres

Sélectionnez le graphique, puis cliquez sur **Format du graphique > Modifier les données**. Un tableau s'ouvre.

- La première colonne contient les mots placés sous les points (les **catégories**), par exemple les mois.
- La première ligne contient le nom de chaque **série**, c'est-à-dire un ensemble de nombres, par exemple un produit.
- Les autres cellules contiennent les nombres.

Cliquez sur **Ajouter une ligne** ou **Ajouter une colonne** pour en ajouter, ou sur **Supprimer la dernière ligne** ou **Supprimer la dernière colonne** pour en retirer. Cliquez sur **OK**. Si une cellule ne contient pas un nombre, le graphique n'est pas modifié, et la barre d'état indique la ligne concernée. Un graphique peut comporter jusqu'à 200 catégories et 24 séries.

Pour un nuage de points, la première colonne contient les nombres qui placent les points de gauche à droite.

Un graphique créé ici conserve aussi un petit classeur (un fichier de feuille de calcul) à l'intérieur de votre fichier, avec les mêmes mots et nombres, afin qu'une autre application puisse ouvrir les données du graphique. Les mots d'un graphique sont limités à 256 caractères ; un saut de ligne ou un autre caractère de commande devient une espace. Lorsque vous choisissez **Terminer** dans la feuille des données d'un graphique et qu'un nom ou un mot lu par le graphique dépasse cette limite ou contient un saut de ligne, une note le signale et indique que le graphique l'affichera sur une seule ligne ; les cellules conservent ce que vous avez saisi, et choisir de nouveau **Terminer** poursuit l'opération. Une série sans nom s'appelle **Série1**, **Série2**, et ainsi de suite. Lorsque le document contient déjà le nombre maximal de classeurs conservés, la barre d'état indique qu'un graphique n'a pas pu conserver son classeur, et le graphique garde ses nombres en interne.

Lorsque le **suivi des modifications** est activé, un graphique inséré avec **Insertion > Graphique** ou **À partir d'un fichier** constitue une modification insérée, comme une image collée : une barre apparaît dans la marge, **Refuser** supprime le graphique et **Accepter** le conserve. Si du texte était sélectionné, ce texte devient une suppression suivie placée à côté, et chaque modification est acceptée ou refusée séparément.

## Graphiques avec classeur : formules autorisées

Un graphique qui dispose d'un classeur (créé ici, ou livré avec son classeur) ouvre ce classeur comme une feuille lorsque vous cliquez sur **Modifier les données** dans l'onglet **Graphique** ou **Format du graphique**. Saisissez dans n'importe quelle cellule, utilisez la barre de formule au-dessus des cellules, et servez-vous des onglets si le classeur compte plusieurs feuilles. Un nombre lu par le graphique peut être une formule, par exemple `=SOMME(B2:B5)`, ou une référence à une cellule d'une autre feuille du même classeur. Cliquez sur **Terminer** : le graphique affiche le contenu actuel des cellules. Le classeur, avec ses formules, et les nombres du graphique sont enregistrés ensemble, en une seule étape d'annulation. **Annuler** ou **Échap** ne modifie rien.

La feuille n'ouvre jamais un autre fichier et ne récupère jamais rien sur le web. Un classeur très volumineux n'est pas ouvert comme feuille. Si vous ajoutez une ligne ou une colonne au-dessus ou à l'intérieur des cellules lues par le graphique, le graphique les suit. Si vous ajoutez, supprimez, renommez ou déplacez une feuille, ou si vous supprimez les cellules lues par le graphique, la feuille le signale, et **Terminer** attend que vous annuliez cette opération.

Les cellules lues par le graphique sont marquées en couleur, et une ligne au-dessus des cellules les désigne. Pour ajouter une série à un graphique créé ici, remplissez la colonne située juste à droite de la dernière série, avec son nom en haut et un nombre dessous. Pour ajouter un point, remplissez la ligne située juste sous la dernière. Choisissez **Terminer** : le graphique la prend en compte. Pour retirer la dernière série ou le dernier point, videz sa colonne ou sa ligne. Un vide, c'est-à-dire une colonne ou une ligne vide au milieu, n'est pas pris en compte ; une cellule vide, ou une erreur comme #DIV/0!, correspond à un manque dans le graphique.

**Sélectionner les données** et **Inverser les lignes et les colonnes** restent disponibles pour un graphique créé ici tant que ses cellules sont placées côte à côte. Ces commandes recréent le classeur à partir des nombres du graphique : une formule devient son résultat (Annuler le restaure). Si vous éloignez les cellules, par exemple en plaçant une colonne entre deux séries, **Terminer** le signale d'abord et vous permet de revenir en arrière. Une série masquée avec le filtre du graphique reste masquée lorsque vous modifiez les données, et la feuille affiche toutes ses cellules.

## Graphiques enregistrés par une autre application

Certains graphiques enregistrés par d'autres applications conservent leurs nombres dans un petit **classeur** (un fichier de feuille de calcul) stocké à l'intérieur de votre fichier. Sélectionnez un tel graphique, puis cliquez sur **Format du graphique > Modifier les données**. Le tableau affiche les cellules de ce classeur que le graphique lit. Modifiez un nombre, un nom placé sous un point ou le nom d'une série, puis cliquez sur **OK**. La modification est enregistrée à la fois dans le classeur et dans le graphique, en une seule étape d'annulation, de sorte que les autres applications affichent elles aussi les nouveaux nombres.

Vous ne pouvez pas ajouter ni supprimer une ligne ou une colonne d'un tel graphique, et **Données du graphique** et **Inverser les lignes et les colonnes** sont estompées, car le graphique est lié à ces cellules. Il en va de même lorsque le graphique lit des cellules d'un autre fichier, dans un bloc qui n'est ni une colonne ni une ligne, ou dans des cellules contenant une formule, une date ou des mots là où un nombre est attendu. La commande est estompée, et son info-bulle indique la raison.

## Modifier l'apparence

Ces commandes se trouvent dans l'onglet **Format du graphique**. Chacune constitue une seule étape d'annulation, et le graphique conserve ses couleurs ainsi que le reste de son apparence.

- **Changer le type de graphique** transforme le graphique en un autre type, avec les mêmes nombres. Pour passer à un type boursier, les séries du graphique doivent être dans l'ordre demandé par ce type ; si ce n'est pas le cas, le message indique l'ordre attendu et le graphique reste inchangé.
- **Titre du graphique** affiche ou masque le titre. **Modifier le titre du graphique** en change le texte.
- **Légende** est la clé qui indique la couleur de chaque série. Placez-la à droite, en haut, à gauche ou en bas, ou supprimez-la.
- **Axes** affiche ou masque la ligne de mots située sous le graphique (les **catégories**) et la ligne de nombres placée à côté (les **valeurs**), et définit un titre pour chacune. Un graphique en secteurs n'a pas d'axes.
- **Quadrillage** trace des lignes discrètes à travers le graphique pour faciliter la lecture des nombres. Les lignes **principales** correspondent aux grands nombres de l'axe, et les lignes **secondaires** se placent entre elles.
- **Styles de graphique** permet de choisir l'un des huit styles d'ensemble.
- **Étiquettes de données** inscrit chaque nombre sur sa colonne, son point ou sa part.
- **Habillage du texte**, **Texte de remplacement**, ainsi que **Hauteur** et **Largeur** fonctionnent comme pour les images. Voir [Ajouter et modifier des images](pictures).

## L'onglet Graphique

Sélectionnez un graphique : l'onglet **Graphique** s'ouvre à côté de l'onglet **Format du graphique**. Tout ce qu'il contient modifie le graphique en une étape que vous pouvez annuler.

- **Éléments du graphique** ajoute, supprime ou place un élément du graphique : **Axes**, **Titres des axes**, **Titre du graphique**, **Étiquettes de données** (leur contenu, leur emplacement et le séparateur entre elles), **Quadrillage**, **Légende**, **Barres d'erreur** (petites barres indiquant de combien un nombre peut varier), **Lignes** (lignes de chute, lignes haut-bas et barres haut-bas), **Tableau de données** (une grille des nombres placée sous le graphique, avec une colonne par catégorie ; sa liste active et désactive le tableau, et règle les traits entre les lignes, les traits entre les colonnes, le contour et les clés de légende, qui affichent la couleur de chaque série à côté de son nom ; il est proposé pour les graphiques en colonnes, en courbes et en aires) et **Courbe de tendance** (une droite indiquant la direction des nombres, avec son équation si vous le souhaitez).
- **Dispositions** règle plusieurs éléments à la fois, comme le titre, la légende, les étiquettes et le quadrillage.
- **Couleurs** attribue aux séries un nouvel ensemble de couleurs. **Apparences** donne au graphique entier un aspect, par exemple sobre, épuré, sombre ou doux.
- **Inverser les lignes et les colonnes** permute les données : les séries deviennent les mots placés sous les points, et ces mots deviennent les séries.
- **Données du graphique** affiche la liste des séries. Cochez celles à tracer, modifiez leurs noms et déplacez-les vers le haut ou vers le bas.
- **Modifier les données** ouvre le tableau des nombres.
- **Type de graphique** présente une image de chaque type. Choisissez un type pour l'ensemble du graphique, ou un type pour chaque série, par exemple des colonnes surmontées d'une courbe.
- **Mettre en forme l'élément du graphique** règle le remplissage et le trait de la zone du graphique, de la zone de traçage (le cadre dans lequel se placent les repères) ou d'une série. Pour une courbe, il règle aussi le lissage et le marqueur placé à chaque point.
- **Sélection actuelle** liste les parties du graphique : la zone du graphique, la zone de traçage et chaque série. Choisissez-en une, puis **Mettre en forme la sélection** ouvre la fenêtre de mise en forme pour cette partie. **Rétablir selon le style** supprime les réglages appliqués à la partie choisie et lui rend ceux que son style lui donne. Pour la zone du graphique, il s'agit de son remplissage, de son trait et de la couleur de texte que l'apparence a définie (le texte clair de l'apparence sombre revient à la couleur de texte du thème). Pour la zone de traçage, il s'agit de son remplissage et de son trait. Pour une série, il s'agit de sa couleur (celle que lui donne le choix de Couleurs ou le style du graphique), de son contour, de ses marqueurs selon le type de graphique, et des couleurs de ses points ; une courbe lissée reste lissée si le type de graphique l'est. Cette commande ne modifie ni les titres, ni la légende, ni les étiquettes, ni les axes, ni le quadrillage, ni les données, et ne change rien à une partie déjà conforme. Elle constitue une étape d'annulation.
- **Mettre en forme l'axe horizontal** et **Mettre en forme l'axe vertical** règlent les valeurs minimale et maximale, la taille de chaque graduation, l'ordre, l'endroit où l'autre axe coupe, l'aspect des nombres et les graduations.

## Les boutons à côté d'un graphique

Trois petits boutons apparaissent à droite d'un graphique sélectionné.

- **Éléments du graphique** (le plus) ouvre le même menu que **Éléments du graphique**.
- **Styles et couleurs du graphique** (le pinceau) affiche les jeux de couleurs et les apparences.
- **Filtres du graphique** (l'entonnoir) liste les séries. Décochez une série pour la retirer de l'image. Le fichier la conserve tout de même, et elle réapparaît lorsque vous la recochez. Un graphique affiche toujours au moins une série.

## Enregistrer un graphique dans un fichier OpenDocument

Si vous enregistrez le document au format **texte OpenDocument** (`.odt`), chaque graphique est enregistré comme un objet à part entière, et se rouvre comme un graphique modifiable. Le type, les nombres, le titre, la légende, les étiquettes, les couleurs, les axes, le quadrillage, jusqu'à quatre courbes de tendance pour chaque série et les barres d'erreur sont conservés. Certains éléments ne sont pas compatibles avec ce format, par exemple le tableau de données, les lignes de chute, les lignes haut-bas, les barres haut-bas, et les barres d'erreur dont vous avez saisi les valeurs. JeffWrite affiche la liste des éléments omis lors de l'enregistrement.

## Graphiques dans d'autres documents

JeffWrite affiche les graphiques contenus dans un document et les conserve tels quels. Il peut modifier le type, le titre, la légende et les étiquettes d'un graphique qu'il sait écrire dans son intégralité. Si un graphique comporte des éléments que JeffWrite ne modifie pas, comme des effets spéciaux, il le signale et laisse le graphique intact. Si un graphique lit ses nombres dans une feuille de calcul conservée avec lui, vous pouvez tout modifier, sauf les nombres.
