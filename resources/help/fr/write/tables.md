# Tableaux
<!-- keywords: supprimer des cellules, décaler les cellules vers la gauche, habillage du texte autour d'un tableau, habillage du texte, tableau flottant, tableau, tableaux, insérer un tableau, lignes, colonnes, cellule, cellules, fusionner les cellules, scinder les cellules, bordures, trame, remplissage, taille de la cellule, largeur de colonne, hauteur de ligne, ajuster, répartir les lignes, répartir les colonnes, propriétés du tableau, ligne d'en-tête, répéter l'en-tête, convertir le texte en tableau, convertir le tableau en texte, scinder le tableau, trier, trier les lignes, formule, formules, somme, afficher le quadrillage, style de tableau, styles de tableau, lignes alternées, alignement, aligner le texte dans une cellule, supprimer une ligne, supprimer une colonne, grille, quadrillage, clic droit, disposition du tableau, création de tableau, dessiner un tableau, stylo, gomme, sens du texte, pivoter le texte, texte vertical -->

Un **tableau** est une grille de **cellules** organisée en **lignes** et en **colonnes**. Chaque cellule contient du texte, que vous saisissez comme n'importe où dans la page. Cette rubrique explique comment ajouter un tableau, modifier sa forme et son aspect, et le préparer pour les pages qu'il traverse.

## Ajouter un tableau

- Cliquez sur **Insertion > Tableau**, puis pointez la grille et cliquez sur la taille souhaitée. Le premier nombre correspond aux colonnes en largeur, et le second aux lignes en hauteur.
- Ou cliquez sur **Insertion > Tableau > Insérer un tableau** pour saisir le nombre de colonnes et de lignes, et pour choisir le mode d'ajustement des colonnes. **Largeur de colonne fixe** conserve à chaque colonne la largeur que vous lui donnez (ou, avec *Auto*, répartit la largeur de la zone de texte entre les colonnes). **Ajuster au contenu** dimensionne les colonnes selon les mots qu'elles contiennent. **Ajuster à la fenêtre** donne au tableau la largeur de la zone de texte. Cochez **Mémoriser les dimensions pour les nouveaux tableaux** pour que le tableau suivant reprenne les mêmes valeurs.

Le tableau est inséré à l'emplacement du curseur. Si le curseur se trouve au milieu d'un paragraphe, celui-ci est coupé en deux et le tableau se place entre les deux moitiés. Le curseur se place alors dans la première cellule. Appuyez sur **Tab** pour passer à la cellule suivante, et sur **Maj+Tab** pour revenir en arrière. **Tab** dans la dernière cellule ajoute une ligne. Il est impossible d'insérer un tableau dans une cellule de cette manière.

## Tableaux prédéfinis

Cliquez sur **Insertion > Tableau > Tableaux prédéfinis**, puis choisissez-en un. Un calendrier affiche les jours du mois en cours. Une matrice comporte une ligne du haut et une colonne de gauche à compléter. Une liste comporte quatre colonnes : article, description, quantité et prix. Un planning affiche les jours d'une semaine de travail et les heures d'une journée. Le tableau contient déjà ses libellés, que vous pouvez remplacer en tapant par-dessus.

## Créer un tableau à partir du texte

Sélectionnez les paragraphes, puis cliquez sur **Insertion > Tableau > Convertir le texte en tableau**. Indiquez ce qui marque la fin d'une cellule et le début de la suivante :

- **Tabulations**, **Virgules** ou **Autre** (saisissez le caractère, par exemple un point-virgule). Chaque paragraphe devient une ligne, et le texte situé entre les marques devient les cellules de cette ligne. Le tableau comporte autant de colonnes que la ligne la plus longue, et une ligne plus courte reçoit des cellules vides à sa fin.
- **Paragraphes**. Chaque paragraphe devient une cellule. Saisissez le nombre de colonnes souhaité : les cellules remplissent une ligne à la fois.

Les mots conservent leur gras, leur italique et leurs autres attributs. Une étape d'**Annuler** transforme de nouveau le tableau en paragraphes.

## Créer du texte à partir d'un tableau

Placez le curseur dans le tableau, puis cliquez sur **Disposition du tableau > Convertir en texte**. Choisissez ce qui sépare les mots des cellules d'une même ligne : une tabulation, une virgule ou un autre caractère. Vous pouvez aussi choisir **Marques de paragraphe** pour faire de chaque paragraphe de chaque cellule un paragraphe distinct. Un tableau qui en contient un autre dans l'une de ses cellules doit être converti de l'intérieur vers l'extérieur : convertissez d'abord le tableau imbriqué.

## Les onglets Tableau

Lorsque le curseur se trouve dans un tableau, deux onglets apparaissent à droite du ruban, sous le nom **Outils de tableau** : **Création de tableau** et **Disposition du tableau**. Ils disparaissent lorsque le curseur quitte le tableau. Vous pouvez aussi faire un clic droit dans une cellule pour accéder aux mêmes commandes dans un menu.

## Sélectionner des cellules

Cliquez dans une cellule, ou faites glisser le pointeur d'une cellule à une autre pour sélectionner un bloc de cellules. **Disposition du tableau > Sélectionner** choisit le tableau entier, la ligne, la colonne ou la cellule où se trouve le curseur. La plupart des commandes ci-dessous s'appliquent aux cellules sélectionnées, ou à la cellule où se trouve le curseur lorsqu'aucune cellule n'est sélectionnée.

## Ajouter et supprimer des lignes et des colonnes

Dans **Disposition du tableau**, utilisez **Insérer au-dessus**, **Insérer en dessous**, **Insérer à gauche** et **Insérer à droite**. La nouvelle ligne ou colonne prend autant de lignes ou de colonnes que vous en avez sélectionné. **Supprimer** retire les lignes, les colonnes ou le tableau entier. **Supprimer > Supprimer les cellules et décaler vers la gauche** retire uniquement les cellules sélectionnées, avec leur contenu, et déplace les autres cellules de la ligne vers la gauche. La ligne se termine alors par un espace vide à l'emplacement de la dernière cellule. La commande est grisée lorsqu'une cellule est fusionnée avec des cellules situées en dessous, ou lorsqu'elle retirerait toutes les cellules d'une ligne (utilisez alors **Supprimer les lignes** pour cela). **Supprimer > Supprimer les cellules et décaler vers le haut** retire le contenu des cellules sélectionnées et remonte le contenu des cellules situées en dessous, dans les mêmes colonnes. Les dernières cellules de ces colonnes restent vides. Les commandes **Supprimer les cellules et décaler vers la gauche** et **Supprimer les cellules et décaler vers le haut** déplacent le contenu sans marquer de modification ; par conséquent, lorsque le suivi des modifications est activé, elles ne font rien et la barre d'état vous demande de le désactiver d'abord. Les cellules conservent leur emplacement, leur largeur et leur mise en forme ; seul le contenu se déplace. La commande est grisée lorsqu'une cellule située en dessous, dans ces colonnes, est fusionnée avec d'autres cellules, contient un tableau, ou lorsque les lignes n'ont pas leurs cellules dans les mêmes colonnes. Si vous supprimez toutes les lignes, le tableau disparaît.

## Fusionner et scinder des cellules

- **Fusionner les cellules** réunit les cellules sélectionnées en une seule. Le contenu de chaque cellule est conservé, l'un après l'autre, dans la cellule fusionnée. Une cellule vide n'ajoute rien. Les cellules réunies horizontalement forment une cellule large ; celles réunies verticalement forment une cellule haute.
- **Fractionner les cellules** demande en combien de colonnes et de lignes diviser la cellule où se trouve le curseur. Une cellule fractionnée en plus de colonnes qu'elle n'en occupe crée de nouvelles colonnes dans la grille, et les cellules situées au-dessus et en dessous s'élargissent pour les couvrir. Une cellule fractionnée en lignes ajoute des lignes sous elle, et les cellules voisines se poursuivent dans les nouvelles lignes. Une cellule fusionnée verticalement peut être fractionnée en autant de lignes qu'elle en réunit, ou en colonnes qui restent fusionnées.

- **Scinder le tableau** coupe le tableau en deux, au-dessus de la ligne où se trouve le curseur. Un paragraphe vide est inséré entre les deux tableaux, pour que vous puissiez y écrire. Il est impossible de couper au-dessus de la première ligne, ou à travers une cellule fusionnée verticalement.

Chacune de ces commandes correspond à une seule étape d'**Annuler**.

## Trier les lignes

**Disposition du tableau > Trier** range les lignes dans l'ordre. Choisissez la colonne de tri, indiquez si ses cellules contiennent du **Texte**, des **Nombres** ou des **Dates**, puis si le tri est **Croissant** (de A à Z, ou du plus petit au plus grand) ou **Décroissant**. Ajoutez jusqu'à deux autres colonnes pour départager les égalités. Si vous sélectionnez au préalable deux lignes ou plus, seules ces lignes sont triées. Cochez **La première ligne est une ligne d'en-tête** pour la conserver en haut.

Les mots d'une ligne se déplacent ensemble. Les traits et les trames propres à une cellule restent à leur place. Un tableau dont les cellules sont fusionnées verticalement, ou qui contient un tableau dans une cellule, ne peut pas être trié.

## Additionner des nombres avec une formule

Placez le curseur dans une cellule, puis cliquez sur **Disposition du tableau > Formule**. La zone commence par **SOMME(AU-DESSUS)**, qui additionne les nombres des cellules situées au-dessus, ou par **SOMME(GAUCHE)** lorsque les nombres se trouvent à gauche. Appuyez sur **OK** : le résultat s'affiche dans la cellule. Il s'agit d'un champ : cliquez dessus puis appuyez sur **F9** pour le recalculer après avoir modifié un nombre.

Dans une formule, vous pouvez désigner des cellules :

- **A1** désigne la cellule de la colonne A, ligne 1. Les colonnes sont désignées par des lettres à partir de la gauche, et les lignes sont numérotées à partir du haut.
- **A1:B3** désigne un bloc de cellules.
- **AU-DESSUS**, **EN-DESSOUS**, **GAUCHE** et **DROITE** désignent les cellules de cette direction qui contiennent des nombres. La liste s'arrête à la première cellule vide.

Utilisez-les dans **SOMME**, **MOYENNE**, **NB**, **MIN**, **MAX**, **PRODUIT** et les autres fonctions, ou dans un calcul tel que **A1 + B2 * 2**. Les nombres peuvent comporter un signe dollar, des virgules ou un signe pour cent, et un nombre entre parenthèses est négatif. **Format du nombre** affiche le résultat comme vous le souhaitez, par exemple **0,00** pour deux décimales, ou **#,##0.00 $** pour une somme d'argent.

## Bordures et trames

- **Création de tableau > Bordures** ajoute ou retire un trait sur les côtés des cellules sélectionnées : en bas, en haut, à gauche ou à droite, sur toutes les lignes, sur les lignes extérieures, sur les lignes intérieures, ou aucun. Un trait placé sur le bord du bloc est également placé sur le côté de la cellule voisine, afin que les deux cellules concordent.
- **Création de tableau > Trame** remplit les cellules sélectionnées avec une couleur, ou avec **Aucune couleur**.
- **Bordure et trame** (dans le menu Bordures, ou dans le menu du clic droit) ouvre une fenêtre pour choisir le style du trait (simple, double, pointillé, en tirets ou triple), son épaisseur et sa couleur, les côtés qui le reçoivent, ainsi que la trame. Choisissez d'appliquer la mise en forme aux cellules sélectionnées ou au tableau.

## Tracer des bordures avec le traceur de bordures

1. Dans **Création de tableau > Traçage des bordures**, choisissez le **Style de stylo** (simple, double, triple, pointillé ou en tirets), l'**Épaisseur du stylo** et la **Couleur du stylo**.
2. Cliquez sur **Traceur de bordures**. Le pointeur devient une croix, et le reste jusqu'à ce que vous appuyiez sur **Échap** ou que vous cliquiez de nouveau sur le bouton.
3. Faites glisser le pointeur le long des traits du tableau, ou le long de son bord extérieur. Chaque côté d'une cellule que votre glissement longe sur au moins la moitié de sa longueur reçoit le trait. Un glissement qui traverse le milieu d'une cellule, ou qui ne fait que croiser un trait, ne modifie rien.

Pour effacer des bordures, réglez le **Style de stylo** sur **Aucune bordure**, puis faites glisser le pointeur le long des traits de la même manière. Les cellules situées de part et d'autre d'un trait concordent : le trait est tracé ou effacé des deux côtés. Chaque glissement correspond à une étape d'**Annuler**.

Une cellule fusionnée sur plusieurs lignes a un côté aussi haut que toutes ces lignes : un glissement sur au moins la moitié de ce côté trace ou efface son trait sur toute sa longueur, et un glissement plus court laisse le trait de cette cellule inchangé, ce qui peut faire réapparaître une partie du trait après un effacement partiel.

Les traits sont conservés dans les fichiers .docx, .odt et .rtf. Une modification de bordures n'est pas marquée comme modification suivie, même lorsque le suivi des modifications est activé, comme pour le menu Bordures.

## Créer votre propre style de tableau

Ouvrez la galerie dans **Création de tableau**, puis cliquez sur **Nouveau style de tableau**. Donnez-lui un nom, choisissez le style dont il part, puis définissez les traits, l'aspect de la ligne d'en-tête, de la ligne de total, de la première et de la dernière colonne, ainsi que les remplissages des lignes et des colonnes alternées. Le nouveau style est appliqué au tableau où vous vous trouvez. Pour modifier un style, cliquez dans un tableau qui l'utilise, puis cliquez sur **Modifier le style de tableau**. Tous les tableaux qui utilisent ce style changent avec lui. La ligne d'en-tête et les autres parties s'affichent lorsque **Options de style de tableau** les active. La modification d'un style correspond à une seule étape ; **Annuler** rétablit l'ancien.

## Afficher les bords des cellules

**Disposition du tableau > Afficher le quadrillage** trace de fins pointillés le long des bords des cellules, pour voir un tableau qui n'a pas de bordures. Ces lignes ne s'affichent qu'à l'écran. Elles ne sont jamais imprimées ni enregistrées dans le fichier.

## Styles de tableau

**Création de tableau > Styles de tableau** affiche des aperçus d'aspects prédéfinis : tableaux simples, quadrillés et en liste, certains en couleurs. Cliquez sur l'un d'eux pour l'appliquer au tableau. Le style définit les traits, les remplissages et le gras des parties du tableau. **Effacer** rétablit un tableau sans style.

Les options à gauche de la galerie indiquent les parties auxquelles le style s'applique : **Ligne d'en-tête** et **Ligne de total** (la première et la dernière ligne), **Première colonne** et **Dernière colonne**, ainsi que **Lignes alternées** et **Colonnes alternées** (une ligne ou une colonne sur deux reçoit le remplissage du style). Les traits et les trames que vous avez appliqués vous-même aux cellules restent tels que vous les avez faits.

## Taille

Dans **Disposition du tableau** :

- Saisissez une valeur dans **Hauteur** pour définir la hauteur des lignes où se trouve le curseur, et dans **Largeur** pour définir la largeur de sa colonne. Une hauteur est une hauteur minimale : la ligne s'agrandit avec son contenu. Pour une hauteur fixe, utilisez les Propriétés du tableau.
- **Ajuster** dimensionne les colonnes selon leur contenu, selon la fenêtre, ou les fixe à leur taille actuelle.
- **Répartir les lignes** et **Répartir les colonnes** donnent aux lignes sélectionnées la même hauteur, ou aux colonnes sélectionnées la même largeur. Si une seule ligne ou colonne est sélectionnée, la commande s'applique à l'ensemble du tableau.

### Déplacer les traits à la souris

- Pointez le trait situé à droite d'une colonne. Le pointeur devient une double flèche. Maintenez le bouton enfoncé, faites glisser latéralement, puis relâchez. La colonne prend cette largeur. Un trait en pointillés indique où se placera le bord.
- Pointez le trait situé sous une ligne, puis faites-le glisser vers le haut ou vers le bas. La ligne prend au moins cette hauteur.
- Cliquez dans un tableau. Un petit carré apparaît dans son coin inférieur droit. Faites-le glisser latéralement pour élargir ou réduire l'ensemble du tableau. Chaque colonne s'agrandit ou se réduit dans la même proportion.

Chaque glissement correspond à une étape. **Annuler** le rétablit.

## Déplacer un tableau

- Cliquez dans un tableau. Un petit carré surmonté d'une croix apparaît dans son coin supérieur gauche. Cliquez dessus pour sélectionner le tableau entier. Faites-le glisser vers un autre emplacement : un trait indique où le tableau se placera. Relâchez, et le tableau se place juste avant le paragraphe situé à cet endroit. Relâchez à l'intérieur d'un tableau, ou appuyez sur **Échap**, et rien ne bouge.
- Ou utilisez **Disposition du tableau > Déplacer le tableau vers le haut** et **Déplacer le tableau vers le bas**, ou **Déplacer le tableau** dans le menu du clic droit. Le tableau passe avant ou après le paragraphe voisin.

Un déplacement correspond à une seule étape. Le contenu, la trame et les bordures des cellules suivent le tableau. Un déplacement n'est pas marqué comme modification suivie.

Un tableau ne peut pas être placé directement contre un autre tableau : laissez donc un paragraphe entre eux. Les commandes de déplacement sont grisées lorsque le tableau ne peut pas aller plus loin : au-dessus du premier paragraphe, en dessous du dernier, ou au-delà d'un paragraphe qui laisserait deux tableaux côte à côte. Un tableau inséré dans une cellule d'un autre tableau ne peut pas être déplacé de cette façon. La poignée n'apparaît pas dans un document en lecture seule ou protégé. Chaque paragraphe autour du tableau conserve sa propre mise en forme.

## Copier et coller un tableau

Sélectionnez un tableau complet, avec le paragraphe qui le précède ou qui le suit, ou depuis sa première cellule jusqu'à sa dernière, puis copiez-le. Le collage insère un tableau : lignes, colonnes, largeurs, bordures, trames, cellules fusionnées, ligne d'en-tête, tableaux imbriqués dans les cellules et style de tableau sont conservés. Vous pouvez coller dans le même document ou dans un autre. Si l'autre document ne contient pas de style de tableau portant ce nom, JeffWrite l'ajoute. S'il en contient un de même nom qui présente un aspect différent, son propre style et ses propres tableaux restent inchangés, et le tableau collé reçoit le style qui l'accompagnait, ajouté sous le même nom suivi d'un numéro (« Grille 2 »). Coller de nouveau le même tableau réutilise ce style. Un collage correspond à une seule étape : **Annuler** retire le tableau entier.

- Lorsque le **suivi des modifications** est activé, un tableau collé est une insertion suivie : ses lignes et ses mots sont marqués comme insérés, de sorte que **Refuser tout** le retire et que **Accepter tout** le conserve.
- Si vous ne sélectionnez qu'une partie d'un tableau, seuls ses mots sont copiés, un paragraphe par cellule.
- Un tableau comportant ses propres modifications suivies est copié sous forme de texte, de même qu'un tableau situé dans une sélection qui ne contient qu'une partie d'un contrôle de contenu, ou lorsque la sélection comprend plus de 100 tableaux ou 20 000 cellules. Dans chaque cas, JeffWrite le signale après la copie.
- Collé dans une cellule, un en-tête, un pied de page ou une note, un tableau n'est inséré que sous forme de texte.
- Les tableaux contenus dans un texte inséré avec **Insertion > Texte à partir d'un fichier**, ainsi que dans du RTF collé depuis un autre programme, sont conservés comme tableaux, selon les mêmes règles et les mêmes limites.

## Dessiner un tableau

Cliquez sur **Insertion > Tableau > Dessiner un tableau**, ou sur **Disposition du tableau > Dessiner un tableau**. Le pointeur devient une croix, et le reste jusqu'à ce que vous appuyiez sur **Échap** ou que vous cliquiez de nouveau sur le bouton.

- Faites glisser un rectangle dans le texte : un tableau d'une seule cellule, de la taille du rectangle, apparaît.
- Faites glisser un trait en travers d'une cellule : elle est divisée. Un trait allant surtout horizontalement crée deux lignes. Un trait allant surtout verticalement crée deux colonnes. Les deux parties sont toujours égales, quel que soit l'endroit où vous tracez le trait.
- Cliquez sur **Disposition du tableau > Gomme**, puis faites glisser le pointeur d'une cellule à la suivante. Les deux cellules se réunissent, et le contenu des deux est conservé.

Chaque glissement correspond à une étape d'**Annuler**.

## Position du texte dans une cellule

Les neuf boutons de **Disposition du tableau > Alignement** placent le texte en haut, au milieu ou en bas de la cellule, et à gauche, au centre ou à droite.

## Orienter le texte d'une cellule

Cliquez sur **Disposition du tableau > Sens du texte**. **Pivoter le texte vers le bas** oriente le texte de haut en bas, et **Pivoter le texte vers le haut** l'oriente de bas en haut. **Texte horizontal** rétablit l'orientation normale. La ligne prend la hauteur nécessaire à la longueur du texte, jusqu'à environ 200 points, de sorte qu'un court libellé tel que « Total » tient sur une seule ligne. Cliquez dans une cellule orientée et saisissez comme dans toute autre cellule. Le même choix figure dans **Propriétés du tableau**, sous l'onglet **Cellule**.

## Propriétés du tableau

Cliquez sur **Propriétés du tableau** dans **Disposition du tableau**, ou dans le menu du clic droit. Il comporte un onglet pour chaque partie :

- **Tableau** : position du tableau (à gauche, au centre ou à droite), distance par rapport à la marge de gauche, largeur préférée (automatique, en points, ou en pourcentage de la zone de texte), indication des colonnes fixes, **Habillage du texte autour du tableau** (le tableau reste à sa place et le texte des paragraphes suivants s'écoule à côté de lui, au lieu de passer en dessous), l'espace à l'intérieur de chaque cellule et l'espace entre les cellules.
- **Ligne** : la hauteur et l'indication d'une hauteur minimale ou exacte, **Ne pas laisser la ligne se couper entre deux pages**, et **Répéter comme ligne d'en-tête en haut de chaque page**. Une ligne d'en-tête réapparaît en haut de chaque page sur laquelle se prolonge un long tableau. Le bouton **Disposition du tableau > Répéter les lignes d'en-tête** fait de même pour les lignes sélectionnées.
- **Colonne** : la largeur de la colonne, en points ou en pourcentage du tableau. Les deux zones se suivent.
- **Cellule** : position verticale et horizontale du texte, sens d'écriture, et autorisation ou non du retour à la ligne automatique dans les mots.
- **Texte de remplacement** : un titre et une description du tableau, destinés aux personnes qui ne le voient pas. Cochez **Marquer comme décoratif** pour un tableau qui ne fait que mettre la page en forme et ne contient aucune donnée. Il n'a alors pas de texte de remplacement, et le Vérificateur d'accessibilité ne demande pas de ligne d'en-tête pour lui. Cette marque est conservée dans un fichier .docx ou .odt enregistré par JeffWrite ; les autres programmes l'ignorent.

## Ce que JeffWrite conserve

Un tableau que vous créez ou modifiez est enregistré dans le fichier avec ses largeurs, ses traits, ses remplissages, ses fusions et ses options, et il s'ouvre de la même manière dans JeffWrite et dans les autres traitements de texte. Les parties d'un tableau que le fichier contenait et que JeffWrite n'affiche pas sont conservées telles quelles.

Dans un fichier `.odt`, un tableau conserve ses traits, ses remplissages et ses largeurs, et les remplissages que son style donne à la ligne d'en-tête et aux bandes sont écrits sur les cellules. Une formule est conservée, mais pas son format de nombre, et un style n'est pas conservé en tant que style : le tableau a le même aspect à la réouverture, mais il n'a plus de nom de style.

[Retour au sommaire](index)
