# Graphiques

<!-- keywords: graphique, graphiques, diagramme, histogramme, graphique en colonnes, graphique à barres, graphique en courbes, graphique en secteurs, anneau, aires, nuage de points, insérer un graphique, graphique depuis un fichier, importer un graphique, données du graphique, modifier les données, titre du graphique, légende, étiquettes de données, type de graphique, format du graphique, axes, titre de l'axe, quadrillage, style de graphique, éléments du graphique, dispositions, couleurs, apparences, intervertir les lignes et les colonnes, type de graphique, mettre en forme l'axe, barres d'erreur, courbe de tendance, filtres du graphique, éléments du graphique -->

Un **graphique** transforme des nombres en image, sous forme de colonnes, de courbe ou de secteurs de camembert. Cette rubrique explique comment insérer un graphique dans une diapositive, saisir ses nombres et modifier son aspect.

## Insérer un graphique dans une diapositive

1. Accédez à la diapositive où doit figurer le graphique.
2. Cliquez sur **Insertion > Graphique**, puis choisissez un type : histogramme, histogramme empilé, histogramme empilé à 100 %, barres, barres empilées, courbes, courbes avec marqueurs, secteurs, anneau, aires, aires empilées, nuage de points, radar, radar avec marqueurs, radar plein, haut-bas-fermeture, ouverture-haut-bas-fermeture, volume-haut-bas-fermeture, volume-ouverture-haut-bas-fermeture, bulles, ou bulles avec effet 3D.

Un graphique **boursier** montre des cours : une ligne pour chaque catégorie, du cours le plus haut au cours le plus bas, avec un petit point pour la clôture ou, lorsqu'il existe une ouverture, une barre entre l'ouverture et la clôture (claire pour une hausse, foncée pour une baisse). Le graphique est tracé à partir de vos colonnes telles quelles, de gauche à droite, et rien ne vérifie que les nombres correspondent à leur place. Placez donc vos données dans cet ordre : haut, bas et clôture ; ouverture, haut, bas et clôture ; volume, haut, bas et clôture ; ou volume, ouverture, haut, bas et clôture. Si les colonnes sont dans un autre ordre, le graphique est tout de même dessiné, mais les repères ont un autre sens (le point de clôture se place sur la troisième colonne de cours, et la boîte va de la première colonne de cours à la dernière). Avec un volume, celui-ci est lu sur l'axe gauche et les cours sont lus sur un second axe, à droite. Si le nombre de colonnes ne correspond pas au type, JeffOffice indique combien il en faut et ne crée aucun graphique.

Un graphique **à bulles** montre trois nombres pour chaque point : sa position horizontale (x), sa position verticale (y) et la taille de sa bulle (taille). Dans JeffCrunch, sélectionnez les cellules contenant les valeurs x dans la première colonne, puis, pour chaque série, une colonne de valeurs y et une colonne de tailles, de sorte que les colonnes suivant la première se présentent par paires. Une dernière colonne isolée forme une série dont toutes les bulles ont la même taille (la même chose, couchée, fonctionne en lignes). Avec seulement deux colonnes, toutes les bulles ont la même taille. Une seule colonne ou une seule ligne est refusée avec un message, et aucun graphique n'est créé. Dans Write, Deck et Pub, **Modifier les données** affiche d'abord les nombres x, puis, côte à côte, les nombres y de chaque série et ses tailles. La plus grande bulle occupe environ un quart de la hauteur de la zone de traçage du graphique, et chaque autre bulle est dessinée de façon que sa surface, et non sa largeur, soit proportionnelle à sa taille. Une bulle de taille 0, sans taille, ou dont la taille n'est pas un nombre n'est pas dessinée, pas plus qu'une bulle de taille négative, sauf si vous affichez les bulles négatives. Une bulle négative affichée est blanche, avec un mince contour noir, et sa taille correspond à sa valeur sans le signe moins. Les axes sont élargis pour qu'aucune bulle ne soit coupée, sauf si vous les fixez ; dans ce cas, les bulles sont coupées au bord de la zone de traçage. L'**effet 3D** ombre chaque bulle comme une boule ; les bulles restent des cercles plats. Pour modifier le dessin des bulles, cliquez sur le bouton **Éléments du graphique** (+) et choisissez **Bulles** : **Échelle de taille des bulles** définit la taille de la plus grande bulle, de 0 à 300 % (100 % est la taille habituelle, et les bulles grossissent plus lentement que le nombre), **Afficher les bulles négatives** dessine les bulles de taille négative, et **La taille correspond à la surface** ou **La taille correspond à la largeur** précise ce que représente la taille. **Intervertir les lignes et les colonnes** n'est pas proposé pour un graphique à bulles, car ses nombres x, ses nombres y et ses tailles ne sont pas de même nature. Passer un graphique au type bulles place ses points selon ses numéros de catégorie (ou 1, 2, 3 pour des mots) et leur donne une seule taille ; le repasser à son type d'origine conserve les tailles. Les graphiques à bulles sont dessinés à partir d'une partie de leurs bulles lorsqu'il y en a plus qu'une image ne peut en montrer ; les plus grandes sont toujours conservées.

Un graphique **empilé** superpose les séries les unes sur les autres. Un graphique **empilé à 100 %** donne à chaque pile la même hauteur, ce qui permet de voir des proportions. Un graphique en **nuage de points** place chaque point là où l'indiquent ses deux nombres.

Le graphique apparaît avec des exemples de nombres, au centre de la diapositive, et l'onglet **Format du graphique** s'ouvre. Un graphique est un objet comme une image ou une forme : faites-le glisser pour le déplacer, faites glisser une poignée pour changer sa taille (le graphique est redessiné pour s'adapter, et ses mots gardent la bonne forme), et faites-le pivoter avec **Faire pivoter** dans le groupe **Dessin** de l'onglet **Accueil**.

## Insérer un graphique depuis un fichier

Cliquez sur **Insertion > Graphique > Depuis un fichier**, puis choisissez une présentation (.pptx), un document (.docx) ou un classeur (.xlsx). Si le fichier contient un seul graphique, celui-ci est inséré. S'il en contient plusieurs, une liste indique où se trouve chacun (la diapositive, la feuille ou le paragraphe qui le précède) ; choisissez-en un et cliquez sur **OK**. Au maximum, les 200 premiers graphiques sont listés, et la liste indique s'il y en a davantage.

- Le graphique est inséré au centre de la diapositive en une seule étape annulable.
- Un graphique provenant d'une présentation ou d'un document est accompagné de son classeur. Lorsque la grille peut accueillir ses nombres, **Modifier les données** modifie les cellules, comme pour tout graphique disposant d'un classeur.
- Un graphique provenant d'un classeur est accompagné des nombres qu'il affiche, et non des cellules du classeur ; la barre d'état le signale. Lorsque la grille peut accueillir ces nombres, **Modifier les données** les modifie ici, et jamais dans le classeur.
- Le graphique est une copie. Aucun lien vers le fichier n'est conservé, et une modification ultérieure du fichier n'est pas reportée sur lui. Un classeur que le graphique désigne par un nom de fichier ou une adresse web n'est jamais ouvert : le graphique conserve les nombres qu'il affiche, et la barre d'état indique qu'il n'a pas pu conserver son classeur.
- Certains graphiques sont insérés en lecture seule : le graphique est affiché tel quel, ses nombres ne peuvent pas être modifiés ici, et la barre d'état indique la raison (par exemple, le graphique contient des parties conservées telles quelles, ou il lit des cellules que la grille ne peut pas reproduire). Les commandes portant sur ses nombres sont estompées, et leurs info-bulles le précisent.
- Un graphique d'un type qui ne peut pas encore être dessiné est listé, mais le choisir n'insère rien, et un message l'indique.

## Saisir vos propres nombres

Sélectionnez le graphique, puis cliquez sur **Format du graphique > Modifier les données**. Un tableau s'ouvre.

- La première colonne contient les mots placés sous les points (les **catégories**), par exemple les mois.
- La première ligne contient le nom de chaque **série**, c'est-à-dire un ensemble de nombres, par exemple un produit.
- Les autres cellules contiennent les nombres.

Cliquez sur **Ajouter une ligne** ou **Ajouter une colonne** pour en ajouter, ou sur **Supprimer la dernière ligne** ou **Supprimer la dernière colonne** pour en retirer. Cliquez sur **OK**. Si une cellule ne contient pas un nombre, le graphique n'est pas modifié, et la barre d'état indique la ligne concernée. Un graphique peut comporter jusqu'à 200 catégories et 24 séries.

Pour un graphique en nuage de points, la première colonne contient les nombres qui placent les points de gauche à droite.

## Graphiques enregistrés par un autre logiciel

Certains graphiques enregistrés par d'autres logiciels conservent leurs nombres dans un petit **classeur** (un fichier de tableur) stocké à l'intérieur de votre fichier. Sélectionnez un tel graphique, puis cliquez sur **Format du graphique > Modifier les données**. Le tableau affiche les cellules du classeur que le graphique lit. Modifiez un nombre, un nom sous un point ou le nom d'une série, puis cliquez sur **OK**. La modification est reportée à la fois dans le classeur et dans le graphique, en une seule étape annulable, de sorte que les autres logiciels affichent eux aussi les nouveaux nombres.

Vous ne pouvez pas ajouter ni supprimer une ligne ou une colonne de ce type de graphique, et **Données du graphique** ainsi qu'**Intervertir les lignes et les colonnes** sont estompés, car le graphique est lié à ces cellules. Il en va de même lorsque le graphique lit des cellules d'un autre fichier, dans une plage qui n'est ni une colonne ni une ligne, ou dans des cellules qui contiennent une formule, une date ou du texte là où un nombre est attendu. La commande est estompée, et son info-bulle indique la raison.

## Modifier l'aspect

Ces commandes se trouvent dans l'onglet **Format du graphique**. Chacune constitue une seule étape annulable, et le graphique conserve ses couleurs et le reste de son aspect.

- **Modifier le type de graphique** transforme le graphique en un autre type, avec les mêmes nombres. Pour passer à un type boursier, les séries doivent être dans l'ordre que ce type exige ; sinon, le programme indique l'ordre attendu et laisse le graphique inchangé.
- **Titre du graphique** affiche ou masque le titre. **Modifier le titre du graphique** change son texte.
- **Légende** est la clé qui indique la couleur de chaque série. Placez-la à droite, en haut, à gauche ou en bas, ou supprimez-la.
- **Axes** affiche ou masque la ligne de mots sous le graphique (les **catégories**) et la ligne de nombres à côté (les **valeurs**), et définit un titre pour chacune. Un graphique en secteurs n'a pas d'axes.
- **Quadrillage** trace des lignes discrètes en travers du graphique pour faciliter la lecture des nombres. Les lignes **principales** se situent aux nombres principaux de l'axe, et les lignes **secondaires** se placent entre elles.
- **Styles de graphique** permet de choisir l'un des huit styles d'ensemble.
- **Étiquettes de données** inscrit chaque nombre sur sa colonne, son point ou sa part.

## L'onglet Graphique

Sélectionnez un graphique : l'onglet **Graphique** s'ouvre à côté de l'onglet **Format du graphique**. Tout ce qu'il contient modifie le graphique en une seule étape annulable.

- **Éléments du graphique** ajoute, retire ou place un élément du graphique : **Axes**, **Titres des axes**, **Titre du graphique**, **Étiquettes de données** (leur contenu, leur emplacement et le séparateur entre elles), **Quadrillage**, **Légende**, **Barres d'erreur** (de courtes barres qui montrent de combien un nombre peut varier), **Traits** (lignes de chute, lignes haut-bas et barres haut-bas), **Tableau de données** (une grille des nombres sous le graphique, avec une colonne pour chaque catégorie ; sa liste l'affiche ou le masque, et définit les lignes entre les rangées, les lignes entre les colonnes, le contour et les clés de légende, qui montrent la couleur de chaque série à côté de son nom ; il est proposé pour les graphiques en colonnes, en courbes et en aires), et **Courbe de tendance** (une ligne qui indique la direction vers laquelle tendent les nombres, avec son équation si vous le souhaitez).
- **Dispositions** règle plusieurs éléments à la fois, comme le titre, la légende, les étiquettes et le quadrillage.
- **Couleurs** attribue aux séries un nouvel ensemble de couleurs. **Apparences** donne à l'ensemble du graphique un aspect, comme simple, épuré, sombre ou doux.
- **Intervertir les lignes et les colonnes** permute les nombres : les séries deviennent les mots placés sous les points, et ces mots deviennent les séries.
- **Données du graphique** affiche la liste des séries. Cochez celles à tracer, modifiez leurs noms et déplacez-les vers le haut ou vers le bas.
- **Modifier les données** ouvre le tableau de nombres.
- **Type de graphique** affiche un aperçu de chaque type. Choisissez un type pour l'ensemble du graphique, ou un type pour chaque série, par exemple des colonnes avec une courbe par-dessus.
- **Mettre en forme l'élément du graphique** définit le remplissage et le trait de la zone du graphique, de la zone de traçage (le cadre dans lequel se trouvent les repères) ou d'une série. Pour une courbe, il définit aussi si elle est lissée et quel repère se place à chaque point.
- **Sélection actuelle** liste les éléments du graphique : la zone du graphique, la zone de traçage et chaque série. Choisissez-en un, puis **Mettre en forme la sélection** ouvre la fenêtre de mise en forme pour cet élément. **Rétablir selon le style** supprime les réglages appliqués à l'élément choisi et rétablit ceux que lui donne le style du graphique. Pour la zone du graphique, il s'agit de son remplissage, de son trait et de la couleur du texte définie par une apparence (le texte clair de l'apparence sombre revient à la couleur de texte du thème). Pour la zone de traçage, il s'agit de son remplissage et de son trait. Pour une série, il s'agit de sa couleur (celle que lui donnent le choix de Couleurs ou le style du graphique), de son contour, de ses repères tels que le type de graphique les prévoit, et des couleurs de ses points ; une courbe lissée reste lissée si le type de graphique l'est. Cette commande ne modifie ni les titres, ni la légende, ni les étiquettes, ni les axes, ni le quadrillage, ni les données, et ne fait rien à un élément qui correspond déjà au style. Elle constitue une étape d'annulation.
- **Mettre en forme l'axe horizontal** et **Mettre en forme l'axe vertical** définissent les valeurs minimale et maximale, la taille de chaque graduation, l'ordre, le point où l'autre axe coupe, l'aspect des nombres et les repères de graduation.

## Les boutons à côté d'un graphique

Trois petits boutons se trouvent à droite d'un graphique sélectionné.

- **Éléments du graphique** (le signe plus) ouvre le même menu que **Éléments du graphique** de l'onglet.
- **Couleurs et styles du graphique** (le pinceau) affiche les jeux de couleurs et les apparences.
- **Filtres du graphique** (l'entonnoir) affiche la liste des séries. Décochez une série pour la retirer de l'image. Le fichier la conserve tout de même, et elle réapparaît lorsque vous la recochez. Un graphique conserve toujours au moins une série affichée.

## Graphiques dans d'autres présentations

Un graphique d'un fichier **.pptx** s'ouvre comme un graphique modifiable lorsqu'il contient ses nombres à l'intérieur du graphique. Si un graphique lit ses nombres dans une feuille de calcul conservée avec lui, vous pouvez tout modifier, sauf les nombres. Un graphique comportant des parties que JeffDeck ne modifie pas, par exemple des effets spéciaux, est conservé tel quel.

## Enregistrement, impression et PDF

- Un fichier **.pptx** conserve le graphique en tant que graphique : il s'ouvre comme graphique ici comme dans d'autres logiciels.
- Un fichier **.odp** ne prévoit pas d'emplacement pour un graphique qui s'ouvre ici comme tel. JeffDeck enregistre le graphique sous forme d'image, et le message affiché après l'enregistrement l'indique.
- Le **PDF** et l'impression dessinent le graphique sous forme de traits, de formes et de texte réel, et non d'image : il reste net à toutes les tailles.
