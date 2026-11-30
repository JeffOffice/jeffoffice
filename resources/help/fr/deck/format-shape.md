# Le volet Format de la forme et l'onglet Format de forme

<!-- keywords: format de la forme, format de l'image, volet format, volet, format de forme, ctrl+1, remplissage, remplissage uni, dégradé, points de dégradé, point, remplissage avec image, texture, mosaïque, motif, contour, ligne, épaisseur, type composé, type de tiret, type d'extrémité, type de jointure, flèches, flèche de début, flèche de fin, effets, ombre, reflet, lueur, bordures adoucies, taille, hauteur, largeur, rotation, échelle, verrouiller les proportions, position, zone de texte, marges, alignement vertical, orientation du texte, ajuster, réduire le texte, redimensionner la forme pour l'ajuster au texte, renvoyer à la ligne, colonnes, texte de remplacement, titre, description, décoratif, corrections de l'image, luminosité, contraste, recolorier, noir et blanc, transparence, rogner, remplissage de forme, contour de forme, effets de forme, outils de dessin, modifier la forme, modifier les points, fusionner les formes, union, combiner, soustraire, intersection, fragment, styles de forme, styles rapides, style, couleurs du thème, accent, styles de texte artistique, remplissage du texte, contour du texte, effets de texte, transformer, lettres</em>

Le **volet Format de la forme** est un panneau situé à droite de la fenêtre. Il montre l'aspect des objets que vous avez sélectionnés, et vous permet de le modifier. Une **forme**, une **zone de texte**, un **trait** et une **image** utilisent tous ce volet. Il comporte une page pour le remplissage et le contour, une page pour les effets, une page pour la taille et la position, et, pour les images, une page pour les couleurs de l'image.

## Ouvrir et fermer le volet

- Sélectionnez un objet, puis appuyez sur **Ctrl+1**.
- Ou faites un clic droit sur l'objet et choisissez **Format de la forme…**. (Pour une image, le menu indique **Format de l'image…**.)
- Ou cliquez sur **Volet Format** dans l'onglet **Format de forme**. Un second clic le ferme.
- Ou cliquez sur le petit bouton situé dans le coin d'un groupe de l'onglet **Format de forme**. Le coin du groupe **Styles de forme** ouvre la page **Remplissage et contour**, et le coin du groupe **Taille** ouvre la page **Taille et propriétés**.

Pour le fermer, cliquez sur le **×** en haut à droite, ou cliquez à nouveau sur **Volet Format**. JeffDeck mémorise si le volet était ouvert, et il s'ouvre de la même façon la prochaine fois que vous démarrez le programme.

## Fonctionnement du volet

- **Il suit votre sélection.** Cliquez sur un autre objet, et le volet affiche celui-ci. Quand rien n'est sélectionné, il l'indique.
- **Plusieurs objets à la fois.** Si vous en sélectionnez plusieurs, une modification s'applique à tous. Lorsque leurs valeurs diffèrent, la case est vide. Modifiez la case, et chaque objet reçoit votre valeur. Chaque objet conserve tout ce que vous n'avez pas touché. Par exemple, trois formes de trois couleurs différentes gardent leurs couleurs lorsque vous modifiez leur transparence.
- **Chaque modification compte pour une étape.** **Ctrl+Z** annule une modification. Lorsque vous faites glisser un curseur, les objets suivent votre pointeur, et l'ensemble du glissement compte pour une seule étape. Elle est comptée au moment où vous relâchez le bouton. Un nombre que vous maintenez avec les touches fléchées fonctionne de la même façon.
- **Un groupe** reçoit un remplissage, un contour ou un effet pour tout ce qu'il contient. Sa taille et sa position lui sont propres.
- **Les objets verrouillés** conservent leur taille et leur position.

Les onglets sont des icônes en haut : **Remplissage et contour**, **Effets**, **Taille et propriétés** et, lorsque vous avez sélectionné uniquement des images, **Image**. Pointez-en une pour voir son nom. Chaque page est une colonne de **sections**. Cliquez sur le nom d'une section pour la replier ou la déplier.

## Remplissage et contour

**Remplissage** est la couleur ou l'image à l'intérieur d'une forme. Choisissez un type :

- **Aucun remplissage** laisse l'intérieur transparent.
- **Remplissage uni** est une seule couleur. **Couleur** ouvre les couleurs du thème. **Transparence** indique la quantité de ce qui se voit à travers : 0 % masque ce qui se trouve derrière, et 100 % le laisse entièrement visible.
- **Remplissage en dégradé** mélange des couleurs. **Type** peut être **Linéaire** (le long d'une ligne), **Radial** (depuis le centre), **Rectangulaire** ou **Tracé** (le long du contour). Un dégradé linéaire dispose aussi d'un **Angle** : 0° va de gauche à droite, et 90° va de haut en bas.
  - La barre montre les couleurs. Chaque petit repère situé sous elle est un **point**, un emplacement où la couleur est exactement celle que vous avez choisie. Cliquez sur un repère pour le sélectionner, puis réglez sa **Couleur**, sa **Position** de 0 % à 100 % et sa **Transparence**.
  - Faites glisser un repère, ou appuyez sur les touches **Gauche** et **Droite**, pour le déplacer. Appuyez sur **Haut** et **Bas** pour en choisir un autre. **Ajouter un point** en place un nouveau à mi-chemin du suivant. **Supprimer le point**, ou la touche **Suppr**, retire le point sélectionné. Un dégradé conserve au moins deux points. Vous pouvez aussi double-cliquer sur la barre pour ajouter un point à l'endroit où vous cliquez.
- **Remplissage avec image ou texture** recouvre l'intérieur avec une image provenant d'un fichier. Cliquez sur **Insérer…** et choisissez un fichier. Cochez **Afficher l'image en mosaïque comme texture** pour répéter l'image sur toute la forme, à l'**Échelle** que vous avez définie. Si vous la laissez décochée, l'image est étirée pour remplir la forme. **Transparence** fonctionne aussi ici.
- **Remplissage à motif** est une petite image répétée, comme des rayures ou des points. Cliquez sur l'un des 13 motifs, puis choisissez sa couleur **Premier plan** (les traits) et sa couleur **Arrière-plan** (ce qui se trouve entre eux).

**Contour** correspond au bord d'une forme, ou au trait lui-même. Choisissez **Aucun trait**, **Trait plein** ou **Trait en dégradé**. Un trait en dégradé mélange les couleurs sur toute sa longueur. Réglez ensuite :

- **Couleur** et **Transparence**, ou les points du dégradé.
- **Épaisseur**, en points. Un point correspond à 1/72 de pouce, soit environ 0,035 cm.
- **Type composé** : un trait simple, ou deux ou trois traits côte à côte, épais et fins.
- **Type de tiret** : plein, pointillé ou tirets.
- **Type d'extrémité** : l'aspect de la fin d'un trait. **Plat** s'arrête net à l'extrémité, **Arrondi** ajoute un demi-cercle, et **Carré** ajoute un demi-carré.
- **Type de jointure** : l'aspect d'un angle. **Arrondi**, **Biseauté** (coupé) ou **Angle vif** (pointu).
- **Type de flèche de début**, **Taille de flèche de début**, **Type de flèche de fin** et **Taille de flèche de fin**, pour un trait qui possède des extrémités. Le contour d'une forme n'a pas d'extrémités : ces réglages n'apparaissent que lorsqu'un trait est sélectionné.

## Effets

Un **effet** est un aspect ajouté autour d'un objet. Chaque section comporte une case pour l'activer, une liste de **Préréglages** pour partir d'un modèle, et des cases pour le modifier. Un préréglage ne fait que remplir les cases. Vous pouvez ensuite modifier chacune d'elles.

- **Ombre** : une copie sombre placée derrière l'objet. **Couleur** et **Transparence** fonctionnent comme pour un remplissage. **Taille** agrandit ou réduit l'ombre par rapport à l'objet, à partir du centre de celui-ci. **Flou** adoucit son contour. **Angle** indique de quel côté elle tombe (0° est à droite, 90° est en bas), et **Distance** indique à quelle distance.
- **Reflet** : une copie estompée et retournée placée sous l'objet. **Transparence** indique à quel point elle est pâle au départ. **Taille** indique jusqu'où elle s'estompe vers le bas. **Distance** est l'écart entre l'objet et son reflet. **Flou** l'adoucit.
- **Lueur** : un halo de couleur doux autour de l'objet. **Couleur**, **Taille** et **Transparence**.
- **Bordures adoucies** : estompe le bord de l'objet dans ce qui se trouve derrière. **Taille** indique la largeur du fondu.

## Taille et propriétés

**Taille** :

- **Hauteur** et **Largeur** s'expriment dans l'unité choisie dans les options (par exemple en centimètres). Vous pouvez saisir une autre unité, comme **5 cm**.
- **Rotation** fait pivoter l'objet, en degrés. **Autres options de rotation**, dans le menu **Organiser**, ouvre cette page.
- **Redimensionner à partir de** choisit le point de l'objet qui reste en place lorsque vous saisissez une nouvelle **Hauteur** ou une nouvelle **Largeur** : un coin, le milieu d'un côté, ou le **Centre**. Il est réglé par défaut sur **Haut gauche**. Ce réglage concerne cette page uniquement et n'est pas enregistré dans le fichier.
- **Mise à l'échelle de la hauteur** et **Mise à l'échelle de la largeur** sont des pourcentages. Pour une image, 100 % correspond à la taille qu'elle possède dans son fichier. Pour les autres objets, la valeur de départ est 100 % : vous agrandissez ou réduisez l'objet selon le pourcentage saisi.
- **Verrouiller les proportions** conserve les proportions : une nouvelle largeur modifie la hauteur en conséquence, et inversement. Une image démarre avec cette option activée. Elle détermine aussi si le glissement d'un coin conserve les proportions. Maintenez la touche **Maj** enfoncée pendant le glissement pour faire l'inverse.

**Position** : **Position horizontale** et **Position verticale** indiquent où se trouve l'objet, mesuré depuis le coin supérieur gauche de la diapositive. **Position à partir de** choisit ce qui est mesuré : le **Coin supérieur gauche** de l'objet ou son **Centre**. La valeur que vous saisissez place ce point à cet endroit. Ce choix modifie seulement ce qu'affichent les cases ; l'objet et le fichier enregistré restent identiques dans les deux cas.

**Zone de texte** s'affiche pour les zones de texte et les formes :

- **Alignement vertical** place le texte en haut, au milieu ou en bas. Les choix **Centré** placent aussi le bloc de texte au milieu de la zone, dans sa largeur.
- **Orientation du texte** fait pivoter tout le texte d'un quart de tour. Cette option concerne les zones de texte.
- **Ajuster** indique ce qui se passe lorsqu'il y a plus de texte que de place. **Ne pas ajuster** laisse le texte déborder. **Réduire le texte dans la zone de texte** diminue la taille des caractères pour tenir dans la zone. **Redimensionner la forme pour l'ajuster au texte** agrandit ou réduit la hauteur de la zone. Ces deux options concernent les zones de texte. Le texte d'une forme conserve sa taille.
- **Marge gauche**, **Marge droite**, **Marge supérieure** et **Marge inférieure** indiquent l'espace entre le bord et le texte.
- **Renvoyer à la ligne automatiquement le texte dans la forme** : lorsque cette option est activée, une ligne de texte passe à la ligne au bord de la forme. Lorsqu'elle est désactivée, la ligne se prolonge jusqu'à ce que vous appuyiez sur Entrée.
- **Colonnes** et **Espacement** déterminent le nombre de colonnes de texte et l'écart entre elles.

**Texte de remplacement** est destiné aux personnes qui ne peuvent pas voir la diapositive. Un lecteur d'écran le lit à voix haute.

- **Titre** est un nom court.
- **Description** indique ce que l'objet montre ou pourquoi il est là. Appuyez sur **Tab** ou cliquez ailleurs pour conserver ce que vous avez saisi.
- **Marquer comme décoratif** convient à un objet qui n'apporte qu'un effet visuel, comme un trait sous un titre. Un lecteur d'écran l'ignore. JeffDeck ne demande pas de description pour cet objet.

## Image

Lorsque seules des images sont sélectionnées, la page **Image** affiche :

- **Luminosité** et **Contraste** éclaircissent ou assombrissent l'image, et accentuent ou atténuent l'écart entre les zones claires et sombres.
- **Recolorier** permet de passer l'image en **Niveaux de gris** ou en **Noir et blanc**. **Niveau de noir et blanc** indique à partir de quelle luminosité une zone devient blanche.
- **Saturation** rend les couleurs plus vives ou plus ternes : -100 % donne du gris, 0 % laisse les couleurs telles quelles, et 100 % est le maximum.
- **Transparence** laisse voir ce qui se trouve derrière l'image.
- **Rogner** indique où se trouve l'image entière dans son cadre. **Largeur de l'image** et **Hauteur de l'image** correspondent à la taille de l'image complète. **Décalage X** et **Décalage Y** la déplacent par rapport au centre du cadre. Ce qui se trouve en dehors du cadre est masqué, mais conservé. Pour utiliser les poignées que vous pouvez faire glisser, utilisez **Rogner** dans l'onglet **Format de l'image**.

Ces modifications ne touchent jamais aux données de l'image. Elles sont enregistrées à côté d'elle.

## L'onglet Format de forme

L'onglet **Format de forme** apparaît lorsqu'une forme, une zone de texte, un trait ou un groupe de ces objets est sélectionné. Il disparaît lorsque vous sélectionnez une image, un tableau ou rien.

- **Formes** contient **Modifier la forme**. Cette commande donne aux formes sélectionnées une autre forme, choisie dans la liste de **Insertion > Formes**. Leur texte, leur remplissage, leur contour, leurs effets, leur position et leur taille restent inchangés. Les poignées jaunes d'une forme reprennent celles de la nouvelle forme, et les points que vous avez déplacés à la main sont remplacés. Cette commande ne concerne que les formes, et non les zones de texte, les traits ni les images. Elle compte pour une étape, de sorte que **Ctrl+Z** rétablit l'ancienne forme.
- **Styles de forme** commence par une galerie de styles prêts à l'emploi, et contient **Remplissage de forme**, **Contour de forme** et **Effets de forme**.
  - **La galerie** compte quatre rangées : **Contour seul** (un trait, sans remplissage), **Effet discret**, **Effet modéré** et **Effet intense**, chacun associant un remplissage et un contour, les deux derniers avec une ombre, de plus en plus marqué à mesure que l'on descend. Chaque rangée comporte six vignettes, une pour chacune des six couleurs d'accent de votre thème. Placez le pointeur sur une vignette pour voir son nom, et cliquez dessus pour appliquer ce style à toutes les formes sélectionnées. Cette action compte pour une étape.
  - Un style provient du thème : les remplissages, les contours et les ombres sont ceux du thème, dans l'accent que vous avez choisi. La même vignette a un aspect différent dans un autre thème, et chaque vignette montre ce qu'elle donne dans le thème que vous utilisez. La forme mémorise le style qu'elle utilise. Un style définit aussi la couleur du texte de la forme, sauf les mots auxquels vous avez attribué une couleur vous-même.
  - **Remplissage de forme**, **Contour de forme** et **Effets de forme** ouvrent chacun un menu des choix ci-dessus, de sorte que vous n'avez pas besoin du volet pour les options courantes. Chacun modifie une seule partie d'un style et laisse le reste inchangé. Le dernier choix de chaque menu, comme **Autres options de remplissage…**, ouvre le volet à la page correspondante.
  - **Remplissage de forme** : les couleurs du thème, **Aucun remplissage**, **Autres couleurs de remplissage…**, **Image…** et **Dégradé** (six styles de départ).
  - **Contour de forme** : les couleurs, **Aucun contour**, **Épaisseur**, **Tirets** et **Flèches**.
  - **Effets de forme** : **Ombre**, **Reflet**, **Lueur** et **Bordures adoucies**, chacun avec ses préréglages.
- **Styles de texte artistique** modifie les lettres des mots d'une forme ou d'une zone de texte, ainsi que celles du texte artistique. Lorsque vous saisissez du texte dans une zone, cette commande modifie les mots que vous avez sélectionnés. Lorsque vous sélectionnez la zone elle-même, elle modifie tous ses mots. Lorsque vous sélectionnez un texte artistique, elle modifie ce texte artistique. Cette option est désactivée pour un objet qui ne contient pas de mots.
  - **La galerie** propose les mêmes styles que **Insertion > Texte artistique**. Sur les mots d'une forme, un style donne aux lettres leur remplissage, leur contour et leur ombre, et laisse la police inchangée. Sur un texte artistique, il applique le style complet (la police et la courbure comprises), et conserve les mots et la taille.
  - **Remplissage du texte** : les couleurs du thème, **Aucun remplissage** (lettres transparentes, de sorte que seul un contour apparaît), **Autres couleurs de remplissage…** et **Dégradé** (six styles de départ, à partir de la couleur actuelle des lettres).
  - **Contour du texte** : les couleurs, **Aucun contour**, **Autres couleurs de contour…** et **Épaisseur**. Un contour a d'abord une épaisseur d'un point.
  - **Effets de texte** : **Ombre**, **Reflet** et **Lueur**, chacun avec ses préréglages, ainsi que **Transformer**. Chaque effet ajouté reste en place à côté des autres. **Transformer** courbe le texte artistique en arc, en cercle, en vague et plus encore. Les mots d'une forme ne sont pas courbés, donc cette option est désactivée pour eux.
- **Accessibilité** contient **Texte de remplacement**. Elle ouvre le volet sur la section **Texte de remplacement**, avec le curseur placé dans la description.
- **Taille** contient les cases **Hauteur** et **Largeur**. Saisissez un nombre pour modifier la taille de tous les objets sélectionnés.
- **Format** contient **Volet Format**, qui ouvre et ferme le volet.

Chaque choix d'un menu compte pour une étape, comme une modification dans le volet.

## Modifier une forme et fusionner des formes

- **Modifier les points** (dans **Formes**) affiche un carré blanc sur chaque point du contour de la forme sélectionnée. Faites glisser un point pour le déplacer. **Ctrl**+clic sur un point le supprime, et **Ctrl**+clic sur un bord ajoute un point. **Maj**+clic place un point personnalisé sur la forme, auquel les connecteurs peuvent se rattacher, ou retire ce point. Appuyez sur **Échap**, ou cliquez à côté de la forme, lorsque vous avez terminé. Le lancement d'un diaporama ou du mode Lecture met aussi fin à cette action. La première modification transforme la forme en forme libre. Chaque modification est une étape d'annulation, et un trou dans la forme reste un trou.
- **Fusionner les formes** (dans **Formes**) transforme deux formes ou plus de la diapositive en de nouvelles formes. **Union** crée une seule forme à partir de tout ce qu'elles recouvrent. **Combiner** conserve ce qu'une seule d'entre elles recouvre et découpe les zones où elles se chevauchent. **Soustraire** retire les autres formes de la forme que vous avez sélectionnée en premier. **Intersection** ne conserve que ce que toutes recouvrent. **Fragment** découpe les formes en tous les morceaux qu'elles forment.

La nouvelle forme reprend le remplissage, le contour, les effets, le lien et les animations de la forme sélectionnée en premier, et se place à l'endroit des anciennes formes. Les anciennes formes disparaissent, ainsi que leurs animations. Le texte des formes est supprimé, et si plusieurs formes contiennent du texte, on vous le demande d'abord. Vous pouvez fusionner jusqu'à 64 formes à la fois. Ces commandes sont désactivées pour les formes situées dans un groupe (sélectionnez alors le groupe entier) et pour plus de 64 formes. Une fusion qui produirait plus de 256 morceaux, ou qui prendrait trop de temps, est refusée avec un message. Une fusion longue s'exécute en arrière-plan, avec une boîte de dialogue où vous pouvez cliquer sur **Annuler**. Une forme fusionnée est une forme libre : **Modifier les points** permet donc de la remodeler, et elle est enregistrée dans les fichiers `.pptx` et `.odp` comme toute autre forme.

## Utiliser le clavier

- **Ctrl+1** ouvre le volet, et le clavier passe à ses onglets. Utilisez les touches **Gauche** et **Droite** pour passer d'un onglet à l'autre, et **Tab** pour atteindre les sections et les cases.
- **Espace** ou **Entrée** sur le nom d'une section la replie ou la déplie.
- Dans une case numérique, **Haut** et **Bas** modifient légèrement le nombre. Saisissez un nombre puis appuyez sur **Entrée** pour le valider.
- **Échap** redonne le clavier à la diapositive.

## Dans les fichiers

Un fichier .pptx conserve tous les réglages décrits ci-dessus. Un fichier .odp les conserve aussi, mais il ne dispose pas d'emplacement pour certains d'entre eux. JeffDeck les écrit donc d'une manière que seul JeffDeck lit : un trait en dégradé, un trait à deux ou trois traits, un reflet, la taille d'une ombre, le verrouillage des proportions, les colonnes, la marque de décoration et le style d'une forme. Pour les lettres, il s'agit du remplissage en dégradé, du contour, de la lueur, du reflet, du flou d'une ombre, et des lettres transparentes. Un autre programme qui ouvre ce fichier .odp affiche le trait dans sa première couleur, comme un trait simple, et sans reflet. Il affiche les lettres de manière simple, dans une seule couleur, avec une ombre sans flou. JeffDeck restaure tous ces éléments. Un remplissage à motif est enregistré avec la trame ou la couleur unie la plus proche, et le niveau de noir et blanc d'une image n'est pas enregistré dans un fichier .odp.

Un style est enregistré dans un fichier .pptx de la même façon que les autres programmes l'enregistrent. La forme indique quels styles du thème elle utilise (un trait, un remplissage, une ombre et une couleur de texte, chacun dans une couleur d'accent), et ses propres réglages ne décrivent que ce que vous avez modifié ensuite. Ainsi, une forme que vous avez modifiée conserve votre modification, et une forme que vous n'avez pas modifiée apparaît comme le thème la définit, quel que soit le lieu où le fichier est ouvert. Une forme d'un fichier que vous ouvrez conserve son style de la même manière. Le contour et le remplissage en dégradé des lettres sont également enregistrés dans un fichier .pptx.

## Voir aussi

- [Formes, images, tableaux et texte artistique](objects)
- [Saisir et mettre en forme du texte](text)
- [Onglet Accueil](tab-home)
- [Utiliser JeffDeck avec le clavier](keyboard)
