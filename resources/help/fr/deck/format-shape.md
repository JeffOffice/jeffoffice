# Le volet Format de forme et l'onglet Format de forme

<!-- keywords: format de forme, format de l'image, volet format, volet, format de forme, ctrl+1, remplissage, remplissage uni, dégradé, arrêts de dégradé, arrêt, remplissage avec image, texture, mosaïque, motif, trait, contour, épaisseur, type composé, type de tiret, type d'extrémité, type de jointure, flèches, flèche de début, flèche de fin, effets, ombre, reflet, lueur, bordures adoucies, taille, hauteur, rotation, échelle, verrouiller les proportions, position, zone de texte, marges, alignement vertical, orientation du texte, ajuster, réduire le texte en cas de débordement, redimensionner la forme pour l'ajuster au texte, renvoi à la ligne, colonnes, texte de remplacement, titre, description, décoratif, corrections de l'image, luminosité, contraste, recolorier, noir et blanc, transparence, rogner, remplissage de forme, contour de forme, effets de forme, outils de dessin, modifier la forme, modifier les points, fusionner les formes, union, combiner, soustraire, intersection, fragment, styles de forme, styles rapides, style, couleurs du thème, accent, styles de texte artistique, remplissage du texte, contour du texte, effets du texte, transformer, lettres, format pane, shape format, pane, fill, line, outline, picture, format, effects, merge shapes, edit points, union, combine, subtract, intersect, fragment, shape styles, gradient stops, pattern, texture, tile, aspect ratio, crop, text fit, alt text, columns, wrap text, glow, soft edges, shadow, reflection, rotation, arrows, dash, cap type, join type, compound type, transparency, brightness, contrast, recolor, black and white, title, description, decorative, change shape, text art styles -->

Le **volet Format de forme** est un panneau situé à droite de la fenêtre. Il montre l'aspect des objets sélectionnés et permet de le modifier. Une **forme**, une **zone de texte**, un **trait** et une **image** utilisent ce volet. Il comporte une page pour le remplissage et le trait, une pour les effets, une pour la taille et la position et, pour les images, une pour les couleurs de l'image.

## Ouvrir et fermer le volet

- Sélectionnez un objet, puis appuyez sur **Ctrl+1**.
- Ou faites un clic droit sur l'objet et choisissez **Format de forme…**. (Pour une image, la commande s'intitule **Format de l'image…**.)
- Ou cliquez sur **Volet Format** dans l'onglet **Format de forme**. Un second clic le ferme.
- Ou cliquez sur le petit bouton situé dans le coin d'un groupe de l'onglet **Format de forme**. Le coin du groupe **Styles de forme** ouvre la page **Remplissage et trait**, et le coin du groupe **Taille** ouvre la page **Taille et propriétés**.

Pour le fermer, cliquez sur le **×** en haut à droite, ou cliquez de nouveau sur **Volet Format**. JeffDeck retient si le volet était ouvert et le rouvre de la même façon au prochain démarrage.

## Fonctionnement du volet

- **Il suit votre sélection.** Cliquez sur un autre objet et le volet affiche celui-ci. Lorsque rien n'est sélectionné, il l'indique.
- **Plusieurs objets à la fois.** Si vous en sélectionnez plusieurs, une modification s'applique à tous. Lorsque leurs valeurs diffèrent, la case reste vide. Si vous modifiez la case, chaque objet reçoit votre valeur. Chaque objet conserve tout ce que vous n'avez pas modifié. Par exemple, trois formes de trois couleurs différentes gardent leurs couleurs lorsque vous changez leur transparence.
- **Chaque modification constitue une étape.** **Ctrl+Z** annule une modification. Lorsque vous faites glisser un curseur, les objets suivent le pointeur, et le glissement entier forme une seule étape. Elle est comptée lorsque vous relâchez le bouton. Un nombre que vous maintenez avec les touches fléchées se comporte de la même façon.
- **Un groupe** reçoit un remplissage, un trait ou un effet pour tout ce qu'il contient. Sa taille et sa position lui sont propres.
- **Les objets verrouillés** conservent leur taille et leur position.

Les onglets sont représentés par des icônes en haut : **Remplissage et trait**, **Effets**, **Taille et propriétés** et, lorsque vous avez sélectionné uniquement des images, **Image**. Pointez une icône pour voir son nom. Chaque page est une colonne de **sections**. Cliquez sur le nom d'une section pour la replier ou la déplier.

## Remplissage et trait

Le **remplissage** est la couleur ou l'image à l'intérieur d'une forme. Choisissez un type :

- **Aucun remplissage** laisse l'intérieur transparent.
- **Remplissage uni** est une seule couleur. **Couleur** ouvre les couleurs du thème. **Transparence** indique la part de ce qui transparaît : 0 % masque ce qui se trouve derrière, et 100 % le laisse voir entièrement.
- **Remplissage en dégradé** mélange des couleurs. **Type** peut être **Linéaire** (le long d'une ligne), **Radial** (depuis le centre), **Rectangulaire** ou **Trajectoire** (le long du contour). Un dégradé linéaire comporte aussi un **Angle** : 0° va de gauche à droite, et 90° de haut en bas.
  - La barre montre les couleurs. Chaque petit repère situé sous celle-ci est un **arrêt**, un emplacement où la couleur est exactement celle que vous avez choisie. Cliquez sur un repère pour le sélectionner, puis réglez sa **Couleur**, sa **Position** de 0 % à 100 % et sa **Transparence**.
  - Faites glisser un repère, ou appuyez sur les touches **Gauche** et **Droite**, pour le déplacer. Appuyez sur **Haut** et **Bas** pour en choisir un autre. **Ajouter un arrêt** en place un nouveau à mi-chemin du suivant. **Supprimer l'arrêt**, ou la touche **Suppr**, supprime celui qui est sélectionné. Un dégradé conserve au moins deux arrêts. Vous pouvez aussi double-cliquer sur la barre pour ajouter un arrêt à l'endroit où vous cliquez.
- **Remplissage avec image ou texture** recouvre l'intérieur avec une image provenant d'un fichier. Cliquez sur **Insérer…** et choisissez un fichier. Cochez **Afficher l'image en mosaïque comme texture** pour répéter l'image sur toute la forme, à l'**Échelle** que vous définissez. Si vous la laissez décochée, l'image est étirée pour remplir la forme. **Transparence** fonctionne aussi ici.
- **Remplissage avec motif** est une petite image répétée, comme des rayures ou des points. Cliquez sur l'un des 13 motifs, puis choisissez sa **Couleur d'avant-plan** (les traits) et sa **Couleur d'arrière-plan** (ce qui se trouve entre eux).

Le **trait** est le bord d'une forme, ou une ligne elle-même. Choisissez **Aucun trait**, **Trait plein** ou **Trait en dégradé**. Un trait en dégradé mélange des couleurs sur toute sa longueur. Réglez ensuite :

- la **Couleur** et la **Transparence**, ou les arrêts du dégradé ;
- l'**Épaisseur**, en points. Un point équivaut à 1/72 de pouce ;
- le **Type composé** : un trait simple, ou deux ou trois traits côte à côte, épais et fins ;
- le **Type de tiret** : plein, pointillé ou tireté ;
- le **Type d'extrémité** : l'aspect de la fin d'un trait. **Plat** s'arrête à la fin, **Rond** ajoute un demi-cercle, et **Carré** ajoute un demi-carré ;
- le **Type de jointure** : l'aspect d'un angle. **Arrondi**, **Biseauté** (coupé) ou **Onglet** (pointu) ;
- le **Type de flèche de début**, la **Taille de flèche de début**, le **Type de flèche de fin** et la **Taille de flèche de fin**, pour un trait qui possède des extrémités. Le contour d'une forme n'a pas d'extrémités : ces réglages n'apparaissent que lorsqu'un trait est sélectionné.

## Effets

Un **effet** est un aspect ajouté autour d'un objet. Chaque section comporte une case pour l'activer, une liste de **Préréglages** pour partir d'un modèle, et des cases pour le modifier. Un préréglage règle seulement les cases. Vous pouvez ensuite modifier chacune d'elles.

- **Ombre** : une copie sombre placée derrière l'objet. **Couleur** et **Transparence** sont les mêmes que pour un remplissage. La **Taille** agrandit ou réduit l'ombre par rapport à l'objet, à partir du centre de celui-ci. Le **Flou** adoucit son bord. L'**Angle** indique de quel côté elle tombe (0° à droite, 90° vers le bas), et la **Distance** indique à quelle distance.
- **Reflet** : une copie estompée, retournée, placée sous l'objet. **Transparence** indique à quel point elle est pâle au départ. La **Taille** indique jusqu'où le reflet s'estompe vers le bas. La **Distance** est l'espace entre l'objet et son reflet. Le **Flou** l'adoucit.
- **Lueur** : un halo doux de couleur autour de l'objet. **Couleur**, **Taille** et **Transparence**.
- **Bordures adoucies** : estompe le bord de l'objet vers ce qui se trouve derrière lui. La **Taille** indique la largeur du fondu.

## Taille et propriétés

**Taille** :

- **Hauteur** et **Largeur** s'expriment dans l'unité choisie dans les options (par exemple, en centimètres). Vous pouvez saisir une autre unité, comme **5 cm**.
- **Rotation** fait pivoter l'objet, en degrés. **Autres options de rotation**, dans le menu **Organiser**, ouvre cette page.
- **Redimensionner à partir de** choisit le point de l'objet qui reste en place lorsque vous saisissez une nouvelle **Hauteur** ou **Largeur** : un coin, le milieu d'un côté, ou le **Centre**. Il commence sur **Haut à gauche**. C'est un choix de cette page, qui n'est pas enregistré avec le fichier.
- **Échelle en hauteur** et **Échelle en largeur** sont des pourcentages. Pour une image, 100 % correspond à la taille qu'elle a dans son fichier. Pour les autres objets, ces valeurs indiquent 100 % et agrandissent ou réduisent l'objet du pourcentage saisi.
- **Verrouiller les proportions** conserve le rapport entre hauteur et largeur : une nouvelle largeur modifie la hauteur en conséquence, et inversement. Une image est verrouillée par défaut. Ce réglage détermine aussi si le glissement d'un coin conserve les proportions. Maintenez **Maj** pendant le glissement pour faire l'inverse.

**Position** : **Position horizontale** et **Position verticale** indiquent où se trouve l'objet, mesuré depuis le coin supérieur gauche de la diapositive. **Position à partir de** choisit ce qui est mesuré : le **Coin supérieur gauche** de l'objet ou son **Centre**. Un nombre saisi place ce point à l'endroit indiqué. Ce choix modifie seulement ce qu'affichent les cases ; l'objet et le fichier enregistré restent identiques dans les deux cas.

**Zone de texte** s'affiche pour les zones de texte et les formes, et s'applique à tous les réglages sélectionnés :

- **Alignement vertical** place le texte en haut, au milieu ou en bas. Les choix **Centré** placent aussi le bloc de texte au milieu de la zone.
- **Orientation du texte** fait pivoter tout le texte d'un quart de tour. Ce réglage concerne les zones de texte et reste grisé lorsque seules des formes sont sélectionnées.
- **Ajuster** détermine ce qui se passe lorsque le texte dépasse l'espace disponible : **Laisser le texte tel quel** le laisse déborder, **Réduire le texte pour l'ajuster à la forme** réduit la taille des caractères, et **Redimensionner la forme pour l'ajuster au texte** agrandit ou réduit la hauteur de la zone. Chaque choix est transmis aux zones de texte et aux formes qui peuvent le recevoir.
- **Marge gauche**, **Marge droite**, **Marge supérieure** et **Marge inférieure** indiquent l'espace entre le bord et le texte.
- **Renvoyer à la ligne automatiquement le texte dans la forme** : lorsque ce réglage est activé, une ligne de texte passe à la ligne au bord de la zone. Lorsqu'il est désactivé, la ligne se prolonge jusqu'à ce que vous appuyiez sur Entrée.
- **Colonnes** et **Espacement** règlent le nombre de colonnes de texte et l'espace qui les sépare.
- **Options du texte…** ouvre la boîte de dialogue commune à tous les programmes JeffOffice, où figurent tous ces réglages au même endroit. Vous pouvez aussi l'ouvrir depuis **Accueil > Paragraphe**, ou en faisant un clic droit sur la zone de texte : **Ajuster** y est proposé comme menu rapide des choix d'ajustement.

La boîte affiche les mêmes choix et laisse une case vide lorsque les objets sélectionnés ne concordent pas. Tout ce que vous réglez constitue une étape que vous pouvez annuler.

**Texte de remplacement** sert aux personnes qui ne voient pas la diapositive. Un lecteur d'écran le lit à voix haute.

- Le **Titre** est un nom court.
- La **Description** indique ce que montre l'objet ou pourquoi il est là. Appuyez sur **Tab** ou cliquez ailleurs pour conserver ce que vous avez saisi.
- **Marquer comme décoratif** s'applique à un objet qui ne fait qu'ajouter un effet visuel, comme un trait sous un titre. Un lecteur d'écran l'ignore, et JeffDeck ne demande pas de description pour lui.

## Image

Lorsque seules des images sont sélectionnées, la page **Image** affiche :

- **Luminosité** et **Contraste** rendent l'image plus claire ou plus sombre, et accentuent ou atténuent la différence entre les zones claires et sombres.
- **Recolorier** peut transformer l'image en **Niveaux de gris** ou en **Noir et blanc**. **Niveau de noir et blanc** indique le degré de clarté qu'une zone doit avoir pour devenir blanche.
- **Saturation** rend les couleurs plus vives ou plus ternes : -100 % donne du gris, 0 % laisse les couleurs telles quelles, et 100 % est le maximum.
- **Transparence** laisse transparaître ce qui se trouve derrière l'image.
- **Rogner** indique où se trouve l'image entière dans son cadre. **Largeur de l'image** et **Hauteur de l'image** correspondent à la taille de l'image entière. **Décalage X** et **Décalage Y** la déplacent par rapport au centre du cadre. Ce qui se trouve hors du cadre est masqué, mais conservé. Pour utiliser les poignées que vous pouvez faire glisser, servez-vous de **Rogner** dans l'onglet **Format de l'image**.

Ces modifications ne touchent jamais aux données de l'image. Elles sont enregistrées à côté de celles-ci.

## L'onglet Format de forme

L'onglet **Format de forme** s'affiche lorsqu'une forme, une zone de texte, un trait ou un groupe de ces objets est sélectionné. Il disparaît lorsque vous sélectionnez une image, un tableau ou rien.

- **Formes** comprend **Modifier la forme**. Elle remplace les formes sélectionnées par une autre forme prise dans la liste de **Insertion > Formes**. Leur texte, remplissage, trait, effets, position et taille sont conservés. Les poignées jaunes d'une forme reviennent à celles de la nouvelle forme, et les points que vous avez déplacés à la main sont remplacés. Cette commande ne concerne que les formes, et non les zones de texte, les traits ni les images. Elle constitue une seule étape : **Ctrl+Z** rétablit l'ancienne forme.
- **Styles de forme** commence par une galerie d'aspects prêts à l'emploi, et comprend **Remplissage de forme**, **Contour de forme** et **Effets de forme**.
  - **La galerie** comporte quatre rangées : **Contour seul** (un trait, sans remplissage), **Effet discret**, **Effet modéré** et **Effet intense** (chacun avec un remplissage et un trait, et les deux derniers avec une ombre, de plus en plus marquée vers le bas). Chaque rangée comprend six vignettes, une pour chacune des six couleurs d'accent de votre thème. Pointez une vignette pour voir son nom, et cliquez dessus pour donner à toutes les formes sélectionnées cet aspect. Cette action constitue une seule étape.
  - Un style provient du thème : les remplissages, les traits et les ombres sont ceux du thème, dans la couleur d'accent que vous avez choisie. La même vignette présente un aspect différent dans un autre thème, et une vignette montre ce qu'elle donne dans le thème que vous utilisez. La forme retient le style qu'elle a reçu. Un style règle aussi la couleur des mots de la forme, sauf ceux que vous avez colorés vous-même.
  - **Remplissage de forme**, **Contour de forme** et **Effets de forme** ouvrent chacun un menu des choix ci-dessus, ce qui évite d'utiliser le volet pour les options courantes. Ils ne modifient qu'une partie du style et laissent le reste intact. Le dernier choix de chaque menu, comme **Autres options de remplissage…**, ouvre le volet sur la bonne page.
  - **Remplissage de forme** : les couleurs du thème, **Aucun remplissage**, **Autres couleurs de remplissage…**, **Image…** et **Dégradé** (six aspects de départ).
  - **Contour de forme** : les couleurs, **Aucun contour**, **Épaisseur**, **Tirets** et **Flèches**.
  - **Effets de forme** : **Ombre**, **Reflet**, **Lueur** et **Bordures adoucies**, chacun avec ses préréglages.
- **Styles de texte artistique** modifie les lettres des mots d'une forme ou d'une zone de texte, ainsi que du texte artistique. Pendant que vous saisissez dans une zone, il modifie les mots que vous avez sélectionnés. Lorsque vous sélectionnez la zone elle-même, il modifie tous ses mots. Lorsque vous sélectionnez le texte artistique, il modifie ce texte. Il est désactivé pour un objet qui ne contient pas de texte.
  - **La galerie** propose les mêmes styles que **Insertion > Texte artistique**. Sur les mots d'une forme, un style donne aux lettres son remplissage, son contour et son ombre, et laisse la police intacte. Sur le texte artistique, il applique le style complet (la police et la courbure aussi), tout en conservant les mots et la taille.
  - **Remplissage du texte** : les couleurs du thème, **Aucun remplissage** (lettres transparentes, de sorte que seul un contour apparaît), **Autres couleurs de remplissage…** et **Dégradé** (six aspects de départ, à partir de la couleur des lettres).
  - **Contour du texte** : les couleurs, **Aucun contour**, **Autres couleurs de contour…** et **Épaisseur**. Un contour mesure un point d'épaisseur au départ.
  - **Effets du texte** : **Ombre**, **Reflet** et **Lueur**, chacun avec ses préréglages, ainsi que **Transformer**. Chaque effet ajouté s'ajoute aux autres. **Transformer** courbe le texte artistique en arc, en cercle, en vague et selon d'autres formes. Les mots d'une forme ne sont pas courbés : cette option est donc désactivée pour eux.
- **Accessibilité** comprend **Texte de remplacement**. Elle ouvre le volet sur la section **Texte de remplacement**, avec le curseur dans la description.
- **Taille** comprend les cases **Hauteur** et **Largeur**. Saisissez un nombre pour modifier la taille de tous les objets sélectionnés.
- **Format** comprend **Volet Format**, qui ouvre et ferme le volet.

Chaque choix d'un menu constitue une étape, comme une modification faite dans le volet.

## Modifier une forme et fusionner des formes

- **Modifier les points** (dans **Formes**) affiche un carré blanc sur chaque point du contour de la forme sélectionnée. Faites glisser un point pour le déplacer. **Ctrl**+clic sur un point le supprime, et **Ctrl**+clic sur un bord en ajoute un. **Maj**+clic place un point personnel sur la forme, auquel les connecteurs peuvent se rattacher, ou le retire. Appuyez sur **Échap**, ou cliquez en dehors de la forme, lorsque vous avez terminé ; le lancement d'un diaporama ou de la Lecture ferme également ce mode. La première modification transforme la forme en forme libre. Chaque modification constitue une étape d'annulation, et un trou dans la forme reste un trou.
- **Fusionner les formes** (dans **Formes**) transforme deux formes ou plus de la diapositive en nouvelles formes. **Union** crée une seule forme à partir de tout ce qu'elles recouvrent. **Combiner** conserve ce que une seule d'entre elles recouvre et découpe les zones de chevauchement. **Soustraire** retire les autres formes de la forme que vous avez sélectionnée en premier. **Intersection** ne conserve que ce que toutes les formes recouvrent. **Fragmenter** les découpe en tous les morceaux qu'elles forment.

La nouvelle forme reprend le remplissage, le trait, les effets, le lien et les animations de la forme sélectionnée en premier, et se place à l'emplacement des anciennes formes. Les anciennes formes disparaissent, ainsi que leurs animations. Le texte des formes est supprimé ; si plusieurs formes contiennent du texte, un message vous demande confirmation. Vous pouvez fusionner jusqu'à 64 formes à la fois. Les commandes restent désactivées pour les formes situées dans un groupe (sélectionnez le groupe entier) et lorsque vous sélectionnez plus de 64 formes. Une fusion qui produirait plus de 256 fragments, ou qui prendrait trop de temps, est refusée avec un message. Une fusion qui prend un certain temps s'exécute en arrière-plan, avec une boîte où vous pouvez cliquer sur **Annuler**. Une forme fusionnée est une forme libre : **Modifier les points** permet donc de la remodeler, et elle est enregistrée dans les fichiers `.pptx` et `.odp` comme toute autre forme.

## Utiliser le clavier

- **Ctrl+1** ouvre le volet, et le clavier passe à ses onglets. Utilisez les touches **Gauche** et **Droite** pour passer d'un onglet à l'autre, et **Tab** pour atteindre les sections et les cases.
- **Espace** ou **Entrée** sur le nom d'une section la replie ou la déplie.
- Dans une case numérique, **Haut** et **Bas** modifient légèrement le nombre. Saisissez un nombre et appuyez sur **Entrée** pour le valider.
- **Échap** ramène le clavier sur la diapositive.

## Dans les fichiers

Un fichier .pptx conserve tous les réglages décrits ci-dessus. Un fichier .odp les conserve aussi, mais il ne dispose pas d'emplacement pour quelques-uns d'entre eux. JeffDeck les écrit donc d'une façon que seul JeffDeck lit : un trait en dégradé, un trait composé de deux ou trois traits, un reflet, la taille d'une ombre, le verrouillage des proportions, les colonnes, la marque de décoration et le style d'une forme. Pour les lettres, il s'agit du remplissage en dégradé, du contour, de la lueur, du reflet, du flou d'une ombre et des lettres transparentes. Un autre programme qui ouvre ce fichier .odp affiche le trait dans sa première couleur, sous forme de ligne simple, sans le reflet, et il affiche les lettres de façon simple, dans une seule couleur, avec une ombre sans flou. JeffDeck restitue tous ces éléments. Un remplissage à motif est enregistré sous la trame ou la couleur unie la plus proche, et le niveau de noir et blanc d'une image n'est pas enregistré dans un fichier .odp.

Un style est enregistré dans un fichier .pptx de la même façon que les autres programmes l'enregistrent. La forme indique lequel des aspects du thème elle utilise (un trait, un remplissage, une ombre et une couleur de texte, chacun dans une couleur d'accent), et ses propres réglages ne décrivent que ce que vous avez modifié ensuite. Ainsi, une forme que vous avez modifiée conserve votre modification, et une forme que vous n'avez pas modifiée présente l'aspect que lui donne le thème, quel que soit l'endroit où le fichier est ouvert. Une forme d'un fichier que vous ouvrez conserve son style de la même façon. Le contour et le remplissage en dégradé des lettres sont également enregistrés dans un fichier .pptx.

## Voir aussi

- [Formes, images, tableaux et texte artistique](objects)
- [Mettre en forme le texte](text)
- [Onglet Accueil](tab-home)
- [Utiliser JeffDeck avec le clavier](keyboard)
