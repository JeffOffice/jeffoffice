# Le volet Format de forme et l'onglet Format de forme

<!-- keywords: format de forme, format de l'image, volet format, volet, format de la forme, ctrl+1, remplissage, remplissage uni, dégradé, points de dégradé, point, remplissage avec image, texture, mosaïque, motif, trait, contour, épaisseur, type composé, type de tiret, type d'extrémité, type de jointure, flèches, flèche de début, flèche de fin, effets, ombre, reflet, lueur, bordures adoucies, taille, hauteur, largeur, rotation, mise à l'échelle, verrouiller les proportions, position, zone de texte, marges, alignement vertical, orientation du texte, ajuster, réduire le texte en cas de débordement, redimensionner la forme pour l'ajuster au texte, habillage du texte, colonnes, texte de remplacement, titre, description, décorative, corrections de l'image, luminosité, contraste, recolorier, noir et blanc, transparence, rogner, remplissage de la forme, contour de la forme, effets de forme, outils de dessin, modifier la forme, modifier les points, fusionner les formes, union, combiner, soustraire, intersection, fragment, styles de forme, styles rapides, style, couleurs du thème, accent, styles de texte artistique, remplissage du texte, contour du texte, effets de texte, transformer, lettres -->

Le **volet Format de la forme** est un panneau situé à droite de la fenêtre. Il affiche l'aspect des objets sélectionnés et permet de le modifier. Une **forme**, une **zone de texte**, un **trait** et une **image** utilisent ce volet. Il comporte une page pour le remplissage et le trait, une pour les effets, une pour la taille et la position et, pour les images, une pour les couleurs de l'image.

## Ouvrir et fermer le volet

- Sélectionnez un objet, puis appuyez sur **Ctrl+1**.
- Ou faites un clic droit sur l'objet et choisissez **Format de la forme…**. (Pour une image, le menu indique **Format de l'image…**.)
- Ou cliquez sur **Volet Format** dans l'onglet **Format de forme**. Un second clic le ferme.
- Ou cliquez sur le petit bouton situé dans le coin d'un groupe de l'onglet **Format de forme**. Le coin du groupe **Styles de forme** ouvre la page **Remplissage et trait**, et le coin du groupe **Taille** ouvre la page **Taille et propriétés**.

Pour fermer le volet, cliquez sur la **×** en haut à droite, ou cliquez à nouveau sur **Volet Format**. JeffDeck mémorise si le volet était ouvert et l'ouvre de la même manière au prochain démarrage.

## Fonctionnement du volet

- **Il suit votre sélection.** Cliquez sur un autre objet, et le volet affiche cet objet. Lorsque rien n'est sélectionné, il l'indique.
- **Plusieurs objets à la fois.** Si vous en sélectionnez plusieurs, une modification s'applique à tous. Lorsque leurs valeurs diffèrent, la case reste vide. Si vous modifiez la case, chaque objet reçoit votre valeur. Chaque objet conserve tout ce que vous n'avez pas modifié. Par exemple, trois formes de trois couleurs différentes conservent leurs couleurs lorsque vous changez leur transparence.
- **Chaque modification constitue une seule étape.** **Ctrl+Z** annule une modification. Lorsque vous faites glisser un curseur, les objets suivent le pointeur, et tout le glissement compte pour une seule étape, validée au relâchement. Un nombre que vous maintenez avec les touches fléchées fonctionne de la même manière.
- **Un groupe** reçoit un remplissage, un trait ou un effet pour tout ce qu'il contient. Sa taille et sa position lui sont propres.
- **Les objets verrouillés** conservent leur taille et leur position.

Les onglets sont représentés par des icônes en haut : **Remplissage et trait**, **Effets**, **Taille et propriétés** et, lorsque vous n'avez sélectionné que des images, **Image**. Pointez une icône pour afficher son nom. Chaque page est une colonne de **sections**. Cliquez sur le nom d'une section pour la replier ou la déployer.

## Remplissage et trait

Le **remplissage** est la couleur ou l'image à l'intérieur d'une forme. Choisissez un type :

- **Aucun remplissage** laisse l'intérieur transparent.
- **Remplissage uni** applique une seule couleur. **Couleur** ouvre les couleurs du thème. **Transparence** indique la part visible de ce qui se trouve derrière : 0 % masque ce qui est derrière, et 100 % le laisse entièrement voir.
- **Remplissage en dégradé** fait passer les couleurs de l'une à l'autre. **Type** est **Linéaire** (le long d'une ligne), **Radial** (depuis le centre), **Rectangulaire** ou **Trajectoire** (le long du contour). Un dégradé linéaire possède aussi un **Angle** : 0° va de gauche à droite, et 90° de haut en bas.
  - La barre montre les couleurs. Chaque petit repère situé sous la barre est un **point**, c'est-à-dire un endroit où la couleur est exactement celle que vous avez choisie. Cliquez sur un repère pour le sélectionner, puis réglez sa **Couleur**, sa **Position** de 0 % à 100 % et sa **Transparence**.
  - Faites glisser un repère, ou utilisez les touches **Gauche** et **Droite**, pour le déplacer. Appuyez sur **Haut** et **Bas** pour en choisir un autre. **Ajouter un point** en place un nouveau à mi-chemin du suivant. **Supprimer le point**, ou la touche **Suppr**, retire le point sélectionné. Un dégradé conserve au moins deux points. Vous pouvez aussi double-cliquer sur la barre pour ajouter un point à l'endroit où vous cliquez.
- **Remplissage avec image ou texture** recouvre l'intérieur d'une image provenant d'un fichier. Cliquez sur **Insérer…** et choisissez un fichier. Cochez **Utiliser l'image comme texture en mosaïque** pour répéter l'image sur la forme, à l'**Échelle** que vous définissez. Si la case est décochée, l'image est étirée pour remplir la forme. La **Transparence** fonctionne aussi ici.
- **Remplissage avec motif** est une petite image répétée, comme des rayures ou des points. Cliquez sur l'un des 13 motifs, puis choisissez sa **Couleur de premier plan** (les traits) et sa **Couleur d'arrière-plan** (ce qui se trouve entre eux).

Le **trait** est le bord d'une forme, ou une ligne elle-même. Choisissez **Aucun trait**, **Trait plein** ou **Trait en dégradé**. Un trait en dégradé fait passer les couleurs sur toute sa longueur. Réglez ensuite :

- la **Couleur** et la **Transparence**, ou les points du dégradé ;
- l'**Épaisseur**, en points. Un point équivaut à 1/72 de pouce ;
- le **Type composé** : un trait simple, ou deux ou trois traits côte à côte, épais et fins ;
- le **Type de tiret** : plein, pointillé ou tirets ;
- le **Type d'extrémité** : l'aspect de la fin d'une ligne. **Plat** s'arrête à la fin, **Rond** ajoute un demi-cercle, et **Carré** ajoute un demi-carré ;
- le **Type de jointure** : l'aspect d'un angle. **Arrondie**, **Biseautée** (coupée) ou **Angle droit** (pointue) ;
- le **Type de flèche de début**, la **Taille de flèche de début**, le **Type de flèche de fin** et la **Taille de flèche de fin**, pour une ligne qui possède des extrémités. Le contour d'une forme n'a pas d'extrémités : ces options n'apparaissent que lorsqu'une ligne est sélectionnée.

## Effets

Un **effet** est un aspect ajouté autour d'un objet. Chaque section comporte une case pour l'activer, une liste de **Préréglages** pour démarrer, et des cases pour le modifier. Un préréglage ne fait que remplir ces cases. Vous pouvez ensuite modifier chacune d'elles.

- **Ombre** : une copie sombre placée derrière l'objet. **Couleur** et **Transparence** s'utilisent comme pour un remplissage. **Taille** agrandit ou réduit l'ombre par rapport à l'objet, à partir du centre de celui-ci. **Flou** adoucit le bord de l'ombre. **Angle** indique de quel côté elle tombe (0° vers la droite, 90° vers le bas), et **Distance** indique son éloignement.
- **Reflet** : une copie estompée et retournée sous l'objet. **Transparence** indique son opacité de départ. **Taille** indique jusqu'où le reflet s'estompe vers le bas. **Distance** est l'espace entre l'objet et son reflet. **Flou** adoucit le reflet.
- **Lueur** : un halo de couleur doux autour de l'objet. **Couleur**, **Taille** et **Transparence**.
- **Bordures adoucies** : estompe le bord de l'objet dans ce qui se trouve derrière. **Taille** indique la largeur du dégradé.

## Taille et propriétés

**Taille** :

- **Hauteur** et **Largeur** s'expriment dans l'unité choisie dans les options (pouces, par exemple). Vous pouvez saisir une autre unité, comme **2 cm**.
- **Rotation** fait pivoter l'objet, en degrés. **Autres options de rotation**, dans le menu **Organiser**, ouvre cette page.
- **Redimensionner à partir de** choisit le point de l'objet qui reste en place lorsque vous saisissez une nouvelle **Hauteur** ou **Largeur** : un coin, le milieu d'un côté ou le **Centre**. Par défaut, c'est **En haut à gauche**. Ce réglage appartient à cette page et n'est pas enregistré avec le fichier.
- **Mise à l'échelle en hauteur** et **Mise à l'échelle en largeur** sont des pourcentages. Pour une image, 100 % correspond à la taille que l'image a dans son fichier. Pour les autres objets, la valeur est 100 % et l'objet est agrandi ou réduit selon le pourcentage saisi.
- **Verrouiller les proportions** conserve les proportions : une nouvelle largeur modifie la hauteur en conséquence, et inversement. Pour une image, cette option est activée par défaut. Elle détermine aussi si le fait de faire glisser un coin conserve les proportions. Maintenez **Maj** pendant le glisser pour faire l'inverse.

**Position** : **Position horizontale** et **Position verticale** indiquent l'emplacement de l'objet, mesuré à partir du coin supérieur gauche de la diapositive. **Position à partir de** choisit le point mesuré : le **coin supérieur gauche** de l'objet ou son **centre**. Un nombre saisi place ce point à cet endroit. Ce choix modifie seulement ce qu'affichent les cases : l'objet et le fichier enregistré restent identiques dans les deux cas.

La section **Zone de texte** apparaît pour les zones de texte et les formes, et s'applique à tous les réglages cochés :

- **Alignement vertical** place le texte en haut, au milieu ou en bas. Les options **Centré** placent aussi le bloc de texte au milieu de la zone, de gauche à droite.
- **Orientation du texte** fait pivoter tout le texte d'un quart de tour. Elle concerne les zones de texte et les formes qui contiennent du texte.
- **Ajuster** indique ce qui se passe lorsqu'il y a plus de texte que de place : **Laisser le texte tel quel** le laisse déborder, **Réduire le texte pour l'ajuster à la forme** diminue la taille des caractères, et **Redimensionner la forme pour l'ajuster au texte** rend la zone plus haute ou plus basse. Chaque choix est appliqué aux zones de texte et aux formes qui peuvent le recevoir.
- **Marge gauche**, **Marge droite**, **Marge supérieure** et **Marge inférieure** indiquent l'espace entre le bord et le texte.
- **Renvoyer à la ligne automatiquement le texte dans la forme** : lorsque l'option est activée, une ligne de texte passe à la ligne au bord. Lorsqu'elle est désactivée, la ligne se prolonge jusqu'à ce que vous appuyiez sur Entrée.
- **Colonnes** et **Espacement** définissent le nombre de colonnes de texte et l'espace qui les sépare.
- **Options du texte…** ouvre la boîte de dialogue commune à tous les programmes JeffOffice, qui regroupe tous ces réglages. Vous pouvez aussi l'ouvrir depuis **Accueil > Paragraphe**, ou en faisant un clic droit sur la zone de texte : **Ajuster** y est un menu rapide des choix d'ajustement.

La boîte affiche les mêmes choix et reste vide lorsque les objets sélectionnés ont des valeurs différentes. Tout ce que vous réglez constitue une seule étape que vous pouvez annuler.

**Texte de remplacement** s'adresse aux personnes qui ne peuvent pas voir la diapositive. Un lecteur d'écran le lit à voix haute.

- **Titre** est un nom court.
- **Description** indique ce que montre l'objet ou pourquoi il est là. Appuyez sur **Tab** ou cliquez ailleurs pour conserver ce que vous avez saisi.
- **Marquer comme décoratif** convient à un objet qui ne fait qu'ajouter un aspect, comme un trait sous un titre. Un lecteur d'écran l'ignore, et JeffDeck ne demande pas de description pour cet objet.

## Image

Lorsque seules des images sont sélectionnées, la page **Image** affiche :

- **Luminosité** et **Contraste** éclaircissent ou assombrissent l'image, et accentuent ou atténuent la différence entre les zones claires et sombres.
- **Recolorier** peut transformer l'image en **Niveaux de gris**, ou en **Noir et blanc**. **Niveau de noir et blanc** indique le degré de clarté qu'une zone doit avoir pour devenir blanche.
- **Saturation** rend les couleurs plus vives ou plus ternes : -100 % donne du gris, 0 % laisse les couleurs telles quelles, et 100 % est le maximum possible.
- **Transparence** laisse voir ce qui se trouve derrière l'image.
- **Rogner** montre où se trouve l'image entière dans son cadre. **Largeur de l'image** et **Hauteur de l'image** indiquent la taille de l'image complète. **Décalage X** et **Décalage Y** la déplacent par rapport au centre du cadre. Ce qui se trouve hors du cadre est masqué, mais conservé. Pour les poignées que vous pouvez faire glisser, utilisez **Rogner** dans l'onglet **Format de l'image**.

Ces modifications ne touchent jamais aux données de l'image. Elles sont enregistrées à côté d'elle.

## L'onglet Format de forme

L'onglet **Format de forme** s'affiche lorsqu'une forme, une zone de texte, un trait ou un groupe de ces éléments est sélectionné. Il disparaît lorsque vous sélectionnez une image, un tableau ou rien.

- **Formes** comporte **Modifier la forme**. Elle remplace les formes sélectionnées par une autre forme prise dans la liste de **Insertion > Formes**. Leur texte, leur remplissage, leur trait, leurs effets, leur position et leur taille restent inchangés. Les poignées jaunes de la forme reprennent celles de la nouvelle forme, et les points que vous aviez déplacés à la main sont remplacés. Cette commande ne concerne que les formes, et non les zones de texte, les traits ou les images. Elle constitue une seule étape : **Ctrl+Z** rétablit l'ancienne forme.
- **Styles de forme** commence par une galerie d'aspects prêts à l'emploi, et comporte **Remplissage de forme**, **Contour de forme** et **Effets de forme**.
  - **La galerie** comporte quatre rangées : **Contour seul** (un trait sans remplissage), **Effet discret**, **Effet modéré** et **Effet intense** (chacune un remplissage avec un trait, et les deux dernières avec une ombre, de plus en plus marquée en descendant). Chaque rangée compte six vignettes, une pour chacune des six couleurs d'accentuation de votre thème. Pointez une vignette pour afficher son nom, et cliquez dessus pour appliquer cet aspect à toutes les formes sélectionnées. Cette action constitue une seule étape.
  - Un style provient du thème : les remplissages, les traits et les ombres sont ceux du thème, dans la couleur d'accentuation que vous avez choisie. La même vignette a un aspect différent dans un autre thème, et chaque vignette montre le résultat dans le thème que vous utilisez. La forme mémorise le style qu'elle a. Un style définit aussi la couleur des mots de la forme, sauf les mots que vous avez colorés vous-même.
  - **Remplissage de forme**, **Contour de forme** et **Effets de forme** ouvrent chacun un menu des choix ci-dessus, ce qui vous évite d'ouvrir le volet pour les options courantes. Ces menus ne modifient qu'une partie d'un style et laissent le reste en place. Le dernier choix de chacun, comme **Autres options de remplissage…**, ouvre le volet sur la bonne page.
  - **Remplissage de forme** : les couleurs du thème, **Aucun remplissage**, **Autres couleurs de remplissage…**, **Image…**, et **Dégradé** (six aspects de départ).
  - **Contour de forme** : les couleurs, **Aucun contour**, **Épaisseur**, **Tirets** et **Flèches**.
  - **Effets de forme** : **Ombre**, **Reflet**, **Lueur** et **Bordures adoucies**, chacun avec ses préréglages.
- **Styles de texte artistique** modifie les lettres des mots d'une forme ou d'une zone de texte, ainsi que du texte artistique. Pendant la saisie dans une zone, la commande s'applique aux mots sélectionnés. Lorsque vous sélectionnez la zone elle-même, elle s'applique à tous ses mots. Lorsque vous sélectionnez du texte artistique, elle s'applique à ce texte. La commande est désactivée pour un objet qui ne contient pas de mots.
  - **La galerie** reprend les mêmes styles que **Insertion > Texte artistique**. Sur les mots d'une forme, un style donne aux lettres son remplissage, son contour et son ombre, et laisse la police inchangée. Sur du texte artistique, il applique le style complet (la police et la courbure aussi), et conserve les mots et la taille.
  - **Remplissage du texte** : les couleurs du thème, **Aucun remplissage** (lettres transparentes, de sorte que seul le contour apparaît), **Autres couleurs de remplissage…**, et **Dégradé** (six aspects de départ, à partir de la couleur des lettres).
  - **Contour du texte** : les couleurs, **Aucun contour**, **Autres couleurs de contour…**, et **Épaisseur**. Un contour fait d'abord un point d'épaisseur.
  - **Effets sur le texte** : **Ombre**, **Reflet** et **Lueur**, chacun avec ses préréglages, et **Transformer**. Chaque effet ajouté se cumule avec les autres. **Transformer** courbe le texte artistique en arc, en cercle, en vague et selon d'autres formes. Les mots d'une forme ne sont pas courbés : la commande est donc désactivée pour eux.
- **Accessibilité** comporte **Texte de remplacement**. Cette commande ouvre le volet sur la section **Texte de remplacement**, avec le curseur dans la description.
- **Taille** comporte les cases **Hauteur** et **Largeur**. Saisissez un nombre pour modifier la taille de tous les objets sélectionnés.
- **Format** comporte **Volet Format**, qui ouvre et ferme le volet.

Chaque choix d'un menu constitue une seule étape, comme une modification faite dans le volet.

## Remodeler une forme et fusionner des formes

- **Modifier les points** (dans **Formes**) affiche un carré blanc sur chaque point du contour de la forme sélectionnée. Faites glisser un point pour le déplacer. **Ctrl**+clic sur un point le supprime, et **Ctrl**+clic sur un bord en ajoute un. **Maj**+clic place un point de votre choix sur la forme, auquel les connecteurs peuvent se rattacher, ou le retire. Appuyez sur **Échap**, ou cliquez ailleurs que sur la forme, lorsque vous avez terminé ; le lancement d'un diaporama ou du mode Lecture met aussi fin à cette opération. La première modification transforme la forme en forme libre. Chaque modification correspond à une étape d'annulation, et un trou dans la forme reste un trou.
- **Fusionner les formes** (dans **Formes**) transforme deux formes ou plus de la diapositive en de nouvelles formes. **Union** crée une seule forme à partir de tout ce qu'elles recouvrent. **Combiner** conserve ce que une seule des formes recouvre et découpe les zones de chevauchement. **Soustraire** retire les autres formes à la forme sélectionnée en premier. **Intersection** ne conserve que ce que toutes les formes recouvrent. **Fragment** les découpe en tous les morceaux qu'elles forment.

La nouvelle forme reprend le remplissage, le trait, les effets, le lien et les animations de la forme sélectionnée en premier, et se place à l'emplacement des anciennes formes. Ces dernières disparaissent, ainsi que leurs animations. Le texte des formes est supprimé, et si plusieurs formes contiennent du texte, JeffDeck vous demande confirmation au préalable. Vous pouvez fusionner jusqu'à 64 formes à la fois. Les commandes sont désactivées pour les formes situées dans un groupe (sélectionnez le groupe entier) et pour plus de 64 formes. Une fusion qui produirait plus de 256 morceaux, ou qui prendrait trop de temps, est refusée avec un message. Une fusion longue s'exécute en arrière-plan, avec une boîte où vous pouvez cliquer sur **Annuler**. Une forme fusionnée est une forme libre : **Modifier les points** permet donc de la remodeler, et elle est enregistrée dans les fichiers `.pptx` et `.odp` comme toute autre forme.

## Utiliser le clavier

- **Ctrl+1** ouvre le volet, et le clavier passe à ses onglets. Utilisez les touches **Gauche** et **Droite** pour passer d'un onglet à l'autre, et **Tab** pour atteindre les sections et les cases.
- **Espace** ou **Entrée** sur le nom d'une section la replie ou la déploie.
- Dans une case numérique, **Haut** et **Bas** modifient légèrement le nombre. Saisissez un nombre et appuyez sur **Entrée** pour le valider.
- **Échap** rend le clavier à la diapositive.

## Dans les fichiers

Un fichier .pptx conserve tous les réglages décrits ci-dessus. Un fichier .odp les conserve aussi, mais ce format n'a pas d'emplacement pour certains d'entre eux. JeffDeck les enregistre donc d'une manière que seul JeffDeck lit : un trait en dégradé, un trait composé de deux ou trois traits, un reflet, la taille d'une ombre, le verrouillage des proportions, les colonnes, la marque de décoration et le style d'une forme. Pour les lettres, il s'agit du remplissage en dégradé, du contour, de la lueur, du reflet, du flou d'une ombre et des lettres transparentes. Un autre programme qui ouvre ce fichier .odp affiche le trait dans sa première couleur, sous forme de trait simple, sans reflet, et affiche les lettres de manière simple, dans une seule couleur, avec une ombre sans flou. JeffDeck restitue tous ces réglages à l'ouverture. Un remplissage avec motif est enregistré avec la trame ou la couleur unie la plus proche, et le niveau de noir et blanc d'une image n'est pas enregistré dans un fichier .odp.

Un style est enregistré dans un fichier .pptx de la même manière que le font les autres programmes. La forme indique l'aspect du thème qu'elle utilise (un trait, un remplissage, une ombre et une couleur de texte, chacun dans une couleur d'accentuation), et ses propres réglages ne décrivent que ce que vous avez modifié ensuite. Ainsi, une forme que vous avez modifiée conserve votre modification, et une forme non modifiée prend l'aspect que lui donne le thème, quel que soit l'endroit où le fichier est ouvert. Une forme d'un fichier ouvert conserve son style de la même manière. Le contour et le remplissage en dégradé des lettres sont également enregistrés dans un fichier .pptx.

## Voir aussi

- [Formes, images, tableaux et texte artistique](objects)
- [Mettre en forme le texte](text)
- [Onglet Accueil](tab-home)
- [Utiliser JeffDeck au clavier](keyboard)
