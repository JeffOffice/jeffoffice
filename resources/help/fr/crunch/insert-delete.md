# Insérer et supprimer des lignes, des colonnes et des cellules
<!-- keywords: insérer cellules coupées, insérer cellules copiées, décaler vers la droite, décaler vers le bas, insérer, supprimer, effacer, retirer, ligne, colonne, cellule, décaler, déplacer, ajouter, vide, Ctrl+plus, Ctrl+moins, clic droit, en-tête, annuler, référence, #REF!, formule, nom, fusionnée, fusionner, tableau, matrice, bord -->

Vous pouvez ajouter des lignes, des colonnes ou des cellules vides au milieu de vos données, et en retirer. Tout ce qui se trouve en dessous ou à droite se décale pour faire de la place ou pour combler le vide, et les formules qui pointent vers les cellules déplacées continuent de pointer vers elles.

## Insérer

1. Sélectionnez les numéros de lignes, les lettres de colonnes ou les cellules à l'endroit où vous voulez les nouvelles. Pour ajouter trois lignes, sélectionnez trois lignes.
2. Appuyez sur **Ctrl et la touche plus** (**Ctrl et la touche moins** supprime), ou utilisez **Accueil > Insérer**, ou faites un clic droit sur la sélection et choisissez **Insérer**.

Lorsque des lignes ou des colonnes entières sont sélectionnées, les nouvelles sont insérées d'un coup, au-dessus des lignes ou à gauche des colonnes. Lorsque des cellules sont sélectionnées, une petite fenêtre vous demande comment décaler les cellules qui suivent :

- **Décaler les cellules vers la droite** ou **Décaler les cellules vers le bas** ne déplace que les cellules des colonnes (ou des lignes) de votre sélection, et laisse le reste de la feuille en place.
- **Ligne entière** ou **Colonne entière** ajoute des lignes ou des colonnes complètes.

## Insérer des cellules coupées ou copiées

Pour placer entre d'autres cellules les cellules que vous avez coupées ou copiées, au lieu de les mettre par-dessus, coupez-les ou copiez-les d'abord (**Ctrl+X** ou **Ctrl+C**). Sélectionnez ensuite la cellule où elles doivent aller, puis utilisez **Accueil > Insérer > Insérer les cellules coupées ou copiées** (la commande affiche **Insérer les cellules coupées** ou **Insérer les cellules copiées** dès qu'il y a quelque chose à placer), ou faites un clic droit sur la cellule et choisissez-la. Une petite fenêtre vous demande si les cellules qui s'y trouvent doivent **se décaler vers la droite** ou **vers le bas** pour faire de la place.

Le bouton **Insérer** et **Ctrl et la touche plus** (également **Ctrl+Maj et la touche plus**) font de même, mais seulement lorsque l'intention est claire :

- lorsque des cellules sont **coupées** et que la coupe est toujours en attente (son contour en pointillés est visible) sur la feuille d'origine, et
- lorsque des cellules sont **copiées** et que vous n'avez rien modifié depuis (pas de saisie, pas d'autre modification, ni Annuler ni Rétablir).

Dans tous les autres cas, le bouton et les touches insèrent des cellules vides, comme ils le font toujours. Après une modification, la copie reste disponible pour **Coller** et pour la commande du menu. **Échap** met fin à une coupe ou à une copie : le contour disparaît, et le bouton et les touches insèrent à nouveau des cellules vides. Si des cellules sont coupées sur une feuille et que vous appuyez sur les touches sur une autre, des cellules vides sont insérées ; la commande du menu indique que les cellules coupées ne peuvent être placées entre d'autres que sur leur propre feuille. Lorsque des lignes ou des colonnes entières sont sélectionnées, la commande est inactive, et Insérer ajoute des lignes ou des colonnes comme auparavant.

- Les cellules coupées sont **déplacées** : elles quittent leur ancien emplacement, et ce qui pointe vers elles les suit. C'est la même opération que maintenir **Maj** enfoncée pendant que vous faites glisser le bord de la sélection, et c'est tout ou rien : si une partie est refusée, rien ne change.
- Les cellules copiées sont **insérées** en tant que copie, comme le ferait **Coller** (selon le réglage **Collage par défaut**, et avec les formules adaptées à leur nouvel emplacement), et la copie reste prête : vous pouvez l'insérer à nouveau ailleurs.
- Les cellules sont insérées une seule fois, dans la cellule en haut à gauche de ce que vous avez sélectionné, même si vous avez sélectionné plus de cellules que vous n'en avez copié.
- Si la liste est filtrée, les cellules entrent dans les lignes visibles, comme pour un collage, et la place créée comprend les lignes masquées par le filtre entre elles. Une ligne que vous avez masquée manuellement compte comme n'importe quelle autre ligne.
- Chaque opération correspond à une étape que vous pouvez annuler. Les cellules coupées ne peuvent être placées entre d'autres cellules que sur la feuille d'origine ; pour les déplacer vers une autre feuille, utilisez **Coller**.
- Une cellule ne peut pas être insérée dans son propre chemin (des cellules coupées de A3:A4 ne peuvent pas aller entre A3 et A4), et une feuille protégée la refuse. JeffCrunch indique la raison et ne modifie rien.

## Supprimer

Sélectionnez ce que vous voulez retirer et appuyez sur **Ctrl et la touche moins**, ou utilisez **Accueil > Supprimer**. Lorsque des cellules sont sélectionnées, la fenêtre vous demande si vous voulez **décaler les cellules vers la gauche**, **décaler les cellules vers le haut**, ou supprimer la **ligne entière** ou la **colonne entière**. La suppression constitue une seule étape, et **Annuler** rétablit tout ce qui a été retiré, y compris les formules.

## Conséquences

Une formule qui pointe vers des cellules déplacées pointe vers elles à leur nouvel emplacement. Exemple : en B1, vous avez **=SOMME(A1:A5)**. Si vous insérez une ligne au-dessus de la ligne 3, la formule devient **=SOMME(A1:A6)**, car la plage s'est agrandie pour contenir la nouvelle ligne. Si vous supprimez la ligne 3, elle devient **=SOMME(A1:A4)**. Une formule qui pointait vers une cellule supprimée affiche **#REF!**, ce qui signifie que la cellule dont elle a besoin n'existe plus. **Annuler** rétablit la cellule et la formule.

Suivent aussi les cellules : les formules de toutes les feuilles, les noms (comme les zones d'impression et les titres à imprimer), les cellules fusionnées, les cellules auxquelles se rapportent les règles de validation et les mises en forme conditionnelles, les tableaux, les graphiques, les images, les notes, les liens hypertexte et les sauts de page.

## Ce qui ne peut pas être fait

- Des cellules ne peuvent pas être insérées ou supprimées dans une partie d'une **formule matricielle** ou d'un tableau de données. Déplacez-les en bloc, ou ne les modifiez pas. Une cellule que lit un tableau de données comme valeur d'entrée ne peut pas non plus être supprimée.
- Un **tableau croisé dynamique** se déplace avec les cellules qui l'entourent : les lignes, colonnes ou cellules insérées ou supprimées au-dessus ou à gauche le poussent, avec les filtres situés au-dessus, et les données dont il est issu les suivent. Un tableau croisé dynamique ne peut pas être modifié par morceaux : JeffCrunch refuse et vous l'indique lorsqu'une insertion ou une suppression le traverserait, en retirerait une partie, ou le repousserait hors de la feuille, et lorsque des cellules sont coupées depuis lui ou vers lui. Utilisez des lignes ou des colonnes à côté de lui, ou choisissez d'abord **Déplacer le tableau croisé dynamique…**. Un tableau croisé dynamique se modifie avec les commandes de l'onglet **Tableau croisé dynamique** (actualiser, modifier la source de données, champs et disposition), et non en saisissant dans ses cellules.
- Un **tableau** ne peut pas être coupé en travers : vous ne pouvez pas insérer une colonne à l'intérieur, ni supprimer sa ligne d'en-tête ou toutes ses lignes. Insérez ou supprimez des lignes à l'intérieur, ou modifiez les cellules qui l'entourent.
- Une **feuille protégée** ne permet pas d'insérer ou de supprimer des lignes, des colonnes ou des cellules. Pour cela, choisissez Ôter la protection de la feuille dans l'onglet Révision.
- Les cellules situées à la fin de la feuille qui contiennent des données ne peuvent pas être repoussées hors du bord. Supprimez-les d'abord.
- Après l'enregistrement, **Annuler** remonte toujours sur ce que vous avez fait auparavant, y compris les lignes et colonnes insérées (l'enregistrement suivant les retire à nouveau). Le seul élément qu'il ne peut pas restituer est ce qui a été **supprimé** : le fichier enregistré a perdu le contenu de ces lignes, colonnes ou cellules. **Annuler** s'arrête donc à la dernière suppression enregistrée, et la ligne en bas de la fenêtre le signale lors de l'enregistrement.
- Une étape qui déplace ou supprime tant de cellules que **Annuler** ne peut pas la conserver (plus d'environ 128 Mo) demande d'abord confirmation, comme le font les tableurs connus : « Cette opération ne peut pas être annulée. » Si vous poursuivez, elle est effectuée, et **Annuler** ne remonte ni sur elle ni sur ce qui la précède.
