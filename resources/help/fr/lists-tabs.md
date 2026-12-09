# Puces, numérotation et taquets de tabulation
<!-- keywords: liste à puces, liste à puces, liste numérotée, numérotation, puces, liste, taquets de tabulation, tabulations, règle, points de suite, points de conduite, taquet décimal, retrait suspendu, tabulation, retrait négatif -->

Une liste place chaque élément sur sa propre ligne, précédé d'une puce ou d'un numéro. Les taquets de tabulation alignent le texte en colonnes nettes, comme les prix sur un menu.

## Créer une liste

1. Cliquez dans un paragraphe, ou sélectionnez-en plusieurs.
2. Cliquez sur **Accueil > Paragraphe > Puces** ou sur **Accueil > Paragraphe > Numérotation**.

Cliquez de nouveau sur le même bouton pour désactiver la liste. Chaque bouton possède aussi une flèche. La flèche située à côté de **Puces** propose huit symboles de puces. La flèche située à côté de **Numérotation** propose sept styles, par exemple 1. 2. 3., a. b. c., I. II. III. et (1) (2) (3). Choisissez **Aucun** pour supprimer une liste.

Pour plus de choix, sélectionnez **Puces et numérotation…** dans l'un ou l'autre menu. L'onglet **Puces** propose 12 symboles ainsi que le bouton **Caractère…** pour en choisir un autre. L'onglet **Numérotation** comporte une zone **Commencer à**, qui permet par exemple de démarrer une liste à 5.

**Augmenter le retrait** et **Diminuer le retrait** déplacent les éléments de liste d'un niveau vers l'intérieur ou vers l'extérieur, par tranches de 0,6 cm. Un élément décalé vers l'intérieur commence une liste propre, placée sous l'élément précédent : les numéros y deviennent a. b. c. (puis i. ii. iii. un niveau plus loin), et les puces deviennent des cercles (puis des carrés). Par exemple, sélectionnez les éléments 2 et 3 d'une liste numérotée et cliquez sur **Augmenter le retrait** : ils deviennent a. et b. sous 1., et l'élément suivant reste 2.

## Modifier l'apparence des puces ou des numéros

Cliquez sur une puce ou un numéro de liste (ou placez le point d'insertion dans un élément et appuyez sur **Alt+Maj+N**, ou sélectionnez **Sélectionner les numéros** dans le menu Numérotation ou dans le menu contextuel) pour sélectionner les puces ou les numéros de ce niveau dans le texte. Choisissez ensuite une police, une taille ou une couleur, **Agrandir la police**, **Réduire la police** ou **Effacer la mise en forme**. Seuls les puces ou les numéros changent, jamais les mots, et chaque choix correspond à une étape de **Annuler**. Appuyez sur **Échap**, ou effectuez une autre action, pour revenir aux mots. Un fichier `.pub` conserve la taille, mais pas la couleur d'une puce ni la police d'une puce ronde, et le signale à l'enregistrement.

## Saisir une liste

- Tapez `*` ou `-`, puis une espace, au début d'un paragraphe pour commencer une liste à puces.
- Tapez `1.` ou `1)`, puis une espace, pour commencer une liste numérotée.
- Appuyez sur Entrée pour passer à l'élément suivant. Appuyez sur Entrée dans un élément vide pour terminer la liste.
- Appuyez sur Retour arrière au début d'un élément pour supprimer sa puce.

Pour désactiver cette fonction, décochez **Mise en forme automatique pendant la frappe** dans l'onglet **Vérification** de **Fichier > Options** (la fenêtre **Options de JeffPub**).

## Ce que sont les taquets de tabulation

Un taquet de tabulation est un emplacement sur la ligne où le texte saute lorsque vous appuyez sur la touche Tab. Si vous n'en définissez aucun, Tab saute au taquet par défaut suivant. Ceux-ci sont espacés d'environ 1,25 cm, à partir du bord gauche du texte, sauf si vous les modifiez (voir **Modifier les taquets de tabulation par défaut** ci-dessous). Si le texte placé après une tabulation ne tient pas sur la ligne, la tabulation et ce texte passent ensemble au début de la ligne suivante, à condition que le premier mot tienne à cet endroit après le taquet. Dans le cas contraire, la tabulation reste en fin de ligne et le texte commence la ligne suivante au bord gauche du paragraphe. Un taquet peut être de quatre types :

- **Gauche** : le texte commence au taquet.
- **Centré** : le texte est centré sur le taquet.
- **Droite** : le texte se termine au taquet.
- **Décimal** : les virgules décimales s'alignent sur le taquet.

Un taquet peut aussi avoir des points de suite. Il s'agit d'une suite de points, de tirets, d'un trait ou de puces qui remplit l'espace avant le taquet. Une ligne de menu du type « Soupe ....... 4,50 € » correspond à un taquet droit avec des points de suite.

Les taquets de tabulation appartiennent aux paragraphes. Ils sont calculés à partir du bord gauche du texte, à l'intérieur de la marge du cadre. Les taquets par défaut constituent la seule exception : ils s'appliquent à l'ensemble de la composition.

## Définir des taquets sur la règle

1. Cliquez sur **Affichage > Afficher > Règles** si les règles sont masquées.
2. Cliquez dans le texte. La règle affiche la largeur du texte en blanc.
3. Cliquez sur la règle à l'endroit où vous voulez un taquet. Un taquet gauche apparaît.
4. Faites glisser un taquet pour le déplacer. Faites-le glisser vers le bas, en dehors de la règle, pour le supprimer.

## Définir des taquets dans une boîte de dialogue

1. Cliquez dans le paragraphe, puis double-cliquez sur la règle. La boîte de dialogue **Paragraphe** s'ouvre sur son onglet **Tabulations**. (Vous pouvez aussi l'ouvrir depuis **Accueil > Paragraphe > Interligne > Paragraphe…**, puis cliquer sur l'onglet **Tabulations**.)
2. Cliquez sur **Ajouter**, puis double-cliquez sur la nouvelle **Position** pour saisir un nombre.
3. Choisissez un **Alignement** (gauche, centré, droite ou décimal) et des **Points de suite** pour la ligne.
4. Cliquez sur **OK**.

**Supprimer** efface la ligne sélectionnée. **Tout effacer** supprime tous les taquets.

Dans une cellule de tableau, la touche Tab passe à la cellule suivante. Voir [Créer et modifier des tableaux](tables).

## Modifier les taquets de tabulation par défaut

Lorsqu'un paragraphe ne possède pas de taquets propres, la touche Tab saute au taquet par défaut suivant. Ils sont espacés d'environ 1,25 cm au départ, et un seul réglage les répartit pour tous les paragraphes de la composition.

1. Ouvrez la boîte de dialogue **Paragraphe** et cliquez sur son onglet **Tabulations**, comme décrit ci-dessus. Il n'est pas nécessaire de sélectionner du texte au préalable.
2. Sous la liste des taquets, saisissez une distance dans **Taquets de tabulation par défaut**. Elle peut aller de 1 point à 55,9 cm (environ 22 pouces). La zone utilise les unités de mesure choisies dans **Fichier > Options**, et vous pouvez saisir une unité, par exemple 1 cm.
3. Cliquez sur **OK**.

Tout le texte qui utilise les taquets par défaut adopte immédiatement le nouvel espacement, et **Annuler** rétablit l'ancien. La composition conserve ce réglage à l'enregistrement, au format JeffPub comme au format .pub. Les taquets que vous avez définis vous-même, sur la règle ou avec **Ajouter**, restent à l'emplacement choisi.

## Voir aussi

- [Mettre en forme le texte](formatting-text)
- [Utiliser les styles](styles)
- [L'onglet Accueil](tab-home)
