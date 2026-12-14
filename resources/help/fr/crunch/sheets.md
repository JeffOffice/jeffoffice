# Utiliser les feuilles

<!-- keywords: feuille, feuilles, onglet, onglets, ajouter, insérer, nouvelle feuille, supprimer, effacer, renommer, nom, déplacer, copier, dupliquer, réorganiser, glisser, masquer, afficher, afficher la feuille, couleur d'onglet, couleur, sélectionner plusieurs feuilles, Maj+F11, #REF!, référence 3D, Déplacer ou copier -->

Un classeur se compose de **feuilles**, et les **onglets** en bas de la fenêtre portent leur nom. Cliquez sur un onglet pour afficher cette feuille. Chacune des modifications ci-dessous constitue une étape que vous pouvez annuler, et elle est enregistrée dans le classeur.

## Ajouter une feuille

- Cliquez sur le bouton **+** après le dernier onglet pour ajouter une feuille à la fin.
- Appuyez sur **Maj+F11**, ou utilisez **Accueil > Insérer > Insérer une feuille**, pour ajouter une feuille devant celle que vous consultez.

La nouvelle feuille est vide, reçoit le prochain nom libre (Feuil4, Feuil5, et ainsi de suite) et s'ouvre immédiatement. Un classeur peut comporter jusqu'à 1 000 feuilles ; au-delà, JeffCrunch l'indique et n'en ajoute aucune, car un fichier qui en contient davantage n'est pas un fichier qu'il ouvre.

## Renommer une feuille

**Double-cliquez** sur l'onglet, saisissez le nouveau nom, puis appuyez sur **Entrée** (**Échap** annule la modification). Vous pouvez aussi utiliser **Accueil > Format > Renommer la feuille**.

Un nom peut comporter jusqu'à 31 caractères. Il ne peut pas être vide, ne peut contenir aucun des caractères **: \ / ? * [ ]**, ne peut ni commencer ni se terminer par une apostrophe, et ne peut pas être identique au nom d'une autre feuille (les majuscules ne constituent pas une différence). Le nom « Historique » est réservé au programme. Si le nom est refusé, JeffCrunch indique la raison et la feuille conserve son nom.

Chaque formule qui désigne la feuille suit le nouveau nom. Exemple : **=Budget!B2** devient **='Budget T1'!B2** lorsque vous renommez Budget en Budget T1. Les noms qui pointent vers la feuille, les règles de mise en forme conditionnelle et de validation, ainsi que les graphiques, la suivent également.

## Supprimer une feuille

Faites un clic droit sur l'onglet et choisissez **Supprimer la feuille**, ou utilisez **Accueil > Supprimer > Supprimer la feuille**. Si la feuille contient des données, JeffCrunch vous demande d'abord confirmation. Les formules placées sur d'autres feuilles qui lisaient la feuille supprimée affichent **#REF!**, ce qui signifie que ce qu'elles lisaient n'existe plus. **Annuler** rétablit la feuille et ces formules.

Un classeur conserve toujours au moins une feuille affichée.

## Déplacer ou copier une feuille

- **Faites glisser** un onglet à un nouvel emplacement pour déplacer la feuille.
- Vous pouvez aussi utiliser **Accueil > Format > Déplacer ou copier la feuille**. Choisissez la feuille devant laquelle placer la feuille sélectionnée (ou **(après la dernière feuille)**), puis cochez **Copier et laisser les originaux à leur place** pour la copier au lieu de la déplacer. Une copie porte un nom du type **Budget (2)** et s'ouvre.

Les formules continuent de lire les feuilles qu'elles lisaient, où qu'elles se trouvent. Une copie possède les mêmes cellules, formules, formats et dimensions que la feuille d'origine. Une référence sans nom de feuille (comme **A1**) lit la cellule propre à la copie ; une référence qui désigne une feuille (comme **Feuil1!A1**) désigne toujours cette feuille, même s'il s'agit de la feuille d'origine.

Une copie reprend aussi la protection, le filtre, les liens, la mise en page et les sauts de page de l'original, les groupes de lignes et de colonnes, ainsi que l'aspect de ses barres de données ; les liens suivent les lignes insérées ou supprimées, dans l'original avant la copie et dans la copie après celle-ci. Elle ne comporte pas les images, graphiques, notes, tableaux croisés dynamiques, sparklines ni les noms propres à l'original, car JeffCrunch ne sait pas encore les copier ; il vous indique lesquels dans ce cas. Une feuille qui contient des tableaux est copiée avec des copies de ces tableaux (chacune avec un nom, un identifiant et une partie qui lui sont propres, et les formules de la copie désignent ses propres tableaux). La suppression d'une feuille emporte ses tableaux ; une formule située sur une autre feuille qui désignait l'un d'eux affiche alors #REF!, et **Annuler** le rétablit.

Pour envoyer une feuille vers **un autre classeur**, choisissez-le dans **Vers le classeur** de la même boîte : l'un des classeurs ouverts, ou **(nouveau classeur)**, qui est créé avec la feuille comme seule feuille. Lorsque cette case est cochée, la feuille est copiée ; lorsqu'elle est décochée, la feuille est déplacée, c'est-à-dire copiée puis retirée du premier classeur. Chaque classeur bénéficie d'une seule étape d'annulation : **Annuler** dans l'autre classeur retire la feuille de celui-ci, et **Annuler** dans le premier classeur la rétablit. Les formules placées dans les autres feuilles du premier classeur qui lisaient une feuille déplacée affichent une erreur jusqu'à l'annulation, et la boîte de dialogue le signale avant toute action. Un déplacement ne retire jamais la feuille tant qu'elle n'est pas entièrement copiée dans l'autre classeur ; les éléments que l'autre classeur ne peut pas accueillir sont listés dans la boîte comme perdus, et **Annuler** laisse tout en l'état. Un classeur doit conserver au moins une feuille affichée, et un classeur ouvert en lecture seule, ou bloqué, ne peut pas être modifié : JeffCrunch l'indique alors et n'effectue aucune action.

La feuille est transférée avec ses cellules, formats, dimensions, cellules fusionnées, mises en forme conditionnelle, règles de saisie, notes, liens vers des pages web, mise en page pour l'impression, couleur d'onglet, filtre, mise en forme à l'intérieur du texte des cellules, sparklines, cellules exclues de la vérification des erreurs, scénarios et noms propres à la feuille. Les formats, polices et couleurs sont ajoutés à l'autre classeur (une couleur provenant du thème du premier classeur est conservée sous la forme de la couleur qu'elle affiche lorsque les deux thèmes diffèrent). L'affichage de la feuille (lignes et colonnes figées, zoom, quadrillage, sens de lecture), ainsi que sa hauteur de ligne par défaut et sa largeur de colonne par défaut, sont également transférés. Les formules qui lisent la feuille copiée elle-même restent sur la copie, de même que les formules qui lisent une autre feuille envoyée avec elle ; une copie dont le nom est déjà pris s'appelle **Budget (2)**.

Ce qui ne peut pas être transféré est listé dans la boîte avant toute action, une ligne par élément, sous « Ces éléments seront perdus » pour un déplacement et « Ces éléments ne seront pas copiés » pour une copie. Il s'agit des images, graphiques, formes, images des en-têtes et pieds de page, tableaux croisés dynamiques, sparklines qui lisent d'autres feuilles, protection, notes qui sont des fils de commentaires, et des notes au-delà des 20 000 premières d'une feuille ; une règle, un nom ou un lien qui lit une autre feuille, un nom ou un tableau du premier classeur ; un filtre par couleur ; et toute partie que l'autre classeur ne peut pas contenir. Une feuille qui contient un tableau, ou une formule portant sur une plage de feuilles telle que **Feuil1:Feuil3**, n'est pas encore copiée vers un autre classeur, et JeffCrunch le signale.

Les formules qui lisent d'autres feuilles du premier classeur deviennent des liens vers son fichier ; le premier classeur doit donc avoir été enregistré au moins une fois au format .xlsx. La copie affiche les valeurs actuelles du premier classeur. Ces valeurs changent lorsque les liens sont mis à jour (**Actualiser les valeurs** dans **Données > Modifier les liens**). Si le premier classeur contient des modifications non enregistrées, les liens lisent son fichier enregistré lors de leur mise à jour : enregistrez-le donc pour conserver ces valeurs. Les cellules qui utilisent des noms, des tableaux, une formule matricielle ou un déversement, ou qui lisent un troisième classeur, sont transférées avec les valeurs qu'elles affichent, et la boîte indique leur nombre. Les deux classeurs doivent compter les dates à partir de la même année (1900 ou 1904).

## Masquer et afficher une feuille

Faites un clic droit sur l'onglet et choisissez **Masquer la feuille** (ou utilisez **Accueil > Format > Masquer la feuille**). La feuille n'est plus affichée, mais elle reste dans le classeur et les formules continuent de la lire. Pour l'afficher à nouveau, faites un clic droit sur n'importe quel onglet et choisissez **Afficher la feuille**, puis cliquez sur son nom dans la liste. La liste est vide lorsqu'aucune feuille n'est masquée.

## Colorer un onglet

Faites un clic droit sur l'onglet et choisissez **Couleur d'onglet**, puis sélectionnez une couleur, ou choisissez **Aucune couleur**. La couleur apparaît sous forme de trait sous le nom. Une couleur choisie dans la palette du thème est enregistrée sous la forme de la couleur simple qu'elle représente à ce moment.

## Plusieurs feuilles à la fois

**Ctrl+clic** sur des onglets pour en sélectionner plusieurs, ou cliquez sur un onglet puis **Maj+clic** sur un autre pour sélectionner tous les onglets situés entre les deux. Les onglets sélectionnés sont grisés. **Supprimer**, **Masquer**, **Couleur d'onglet** et **Déplacer ou copier** s'appliquent alors à tous en une seule étape. Cliquez sur un onglet non sélectionné pour ne sélectionner que celui-ci.

Ce que vous saisissez ou mettez en forme alors que plusieurs feuilles sont sélectionnées ne modifie que la feuille que vous consultez.

## Ce qui ne peut pas être fait

- Un classeur qui contient une formule portant sur une plage de feuilles, comme **=SOMME(Feuil1:Feuil3!A1)**, ne peut pas encore recevoir de feuilles, ni en perdre, être renommé ou voir ses feuilles déplacées, car cela modifierait les feuilles couvertes par la formule.
- Après un enregistrement, **Annuler** ne peut pas revenir en arrière au-delà d'une feuille ajoutée, copiée, supprimée, renommée ou déplacée avant cet enregistrement. Le fichier enregistré conserve ces modifications telles quelles. Le masquage, l'affichage et la couleur d'onglet peuvent toujours être annulés.
