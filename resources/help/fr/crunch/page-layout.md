# Mettre en page

<!-- keywords: thème, thèmes, couleurs du thème, polices du thème, couleurs, polices, accent, police des titres, police du corps de texte, arrière-plan, image derrière les cellules, mosaïque, papier peint, mise en page, marges, orientation, portrait, paysage, papier, format, taille, zone d'impression, saut de page, sauts de page, titres à imprimer, répéter les lignes, titres, ajuster à la page, mise à l'échelle, quadrillage, en-têtes, options de la feuille, de droite à gauche, miroir -->

L'onglet **Mise en page** détermine la façon dont une feuille est découpée en pages lorsqu'elle est imprimée ou transformée en PDF. Chaque feuille conserve ses propres choix, enregistrés dans le classeur. Chaque modification correspond à une étape que vous pouvez annuler.

## Thèmes, couleurs et polices

Un classeur possède un **thème** : douze couleurs et deux polices (une pour les titres et une pour le corps de texte) que ses cellules, styles de cellule, styles de tableau, formes et graphiques peuvent utiliser par référence au lieu de copier leurs valeurs. Lorsque vous modifiez le thème, tout ce qui y fait référence change avec lui : une cellule remplie de « Accent 1, plus clair 40 % » prend la nouvelle couleur Accent 1, éclaircie de la même quantité.

- **Thèmes** propose des thèmes prêts à l'emploi qui définissent couleurs et polices ensemble. **Rechercher des thèmes** récupère le thème d'un fichier de thème, d'un classeur, d'un document ou d'une présentation. **Enregistrer le thème actuel** conserve le thème de ce classeur dans un fichier, et **Rétablir le thème du classeur** rétablit le thème que le classeur avait à l'ouverture.
- **Couleurs** modifie uniquement les douze couleurs. **Créer de nouvelles couleurs de thème** vous permet de les définir et de les nommer ; toutes les applications JeffOffice les proposent ensuite.
- **Polices** modifie uniquement les polices des titres et du corps de texte. Les cellules qui utilisent les polices du thème suivent le changement ; celles dont la police est fixée par son nom la conservent.

Chaque choix correspond à une étape que vous pouvez annuler. Les boutons de couleur (**Couleur de remplissage**, **Couleur de police**, **Bordures** et **Couleur d'onglet**) affichent les couleurs du thème sur une rangée, avec des versions plus claires et plus foncées sous chacune. Une couleur choisie dans cette rangée reste une couleur du thème et change avec lui. Une couleur tirée de **Couleurs standard** ou de **Autres couleurs** reste telle que vous l'avez choisie.

Un nouveau classeur démarre avec le thème propre à JeffOffice. Une forme ou un graphique créé ici conserve les couleurs qui lui ont été données ; un élément venu du fichier qui fait référence à une couleur du thème suit le thème. Un classeur ouvert depuis un ancien fichier binaire ou un fichier OpenDocument n'a pas de thème à modifier : ces boutons ne proposent rien pour lui. Lorsque vous enregistrez un classeur au format OpenDocument, qui ne connaît pas les thèmes, les couleurs sont écrites telles qu'elles apparaissent.

## Marges, orientation et format

- **Marges** définit l'espace blanc autour des cellules. **Standard**, **Larges** et **Étroites** sont des jeux prêts à l'emploi. **Marges personnalisées** ouvre la boîte de dialogue Mise en page, où vous pouvez saisir chaque marge et indiquer la distance de l'en-tête et du pied de page par rapport au bord du papier.
- **Orientation** est **Portrait** (le papier est plus haut que large) ou **Paysage** (plus large que haut).
- **Format** désigne le papier : Lettre, Légal, A4 et d'autres. **Autres formats de papier** les affiche tous.
  Si votre ordinateur dispose d'une imprimante, le menu **Format** et la liste **Papier** de la boîte de dialogue Mise en page proposent aussi les formats de papier que cette imprimante offre et que la liste standard ne comporte pas, chacun avec ses dimensions, sous les formats standard. En choisir un donne à la page ce format, arrondi au quart de point. Le format est enregistré dans le fichier comme tout format personnalisé, de sorte que le fichier s'ouvre de la même façon sur un ordinateur sans imprimante. Les formats plus grands que la plus grande page que cette application peut créer ne sont pas proposés.

## Zone d'impression

Par défaut, une feuille imprime tout ce qui contient quelque chose : valeurs, formules, cellules dotées d'une bordure ou d'un remplissage visible, ainsi que tout graphique, image ou forme. Pour n'imprimer qu'une partie :

1. Sélectionnez les cellules voulues.
2. Choisissez **Zone d'impression > Définir la zone d'impression**.

**Ajouter la sélection à la zone d'impression** ajoute un second bloc de cellules à la zone d'impression. Chaque bloc s'imprime sur ses propres pages. **Effacer la zone d'impression** rétablit l'impression de tout le contenu. Les lignes ou colonnes que vous insérez ou supprimez à l'intérieur de la zone d'impression la modifient avec les cellules.

## Sauts de page

L'endroit où une page se termine et où la suivante commence est calculé à partir du papier, des marges et des dimensions de vos lignes et colonnes : une ligne ou une colonne n'est jamais coupée en deux. Pour terminer une page plus tôt, sélectionnez la cellule située sous et à droite de l'endroit où le saut doit se trouver, puis choisissez **Sauts > Insérer un saut de page**. Si une ligne entière est sélectionnée, le saut est placé au-dessus, et si une colonne entière est sélectionnée, il est placé à sa gauche. **Supprimer le saut de page** retire le saut situé au-dessus ou à gauche de la cellule sélectionnée, et **Rétablir tous les sauts de page** retire tous les sauts que vous avez définis. Les sauts de page que vous avez définis sont ignorés lorsqu'une feuille est réduite pour tenir sur la page.

## L'affichage Sauts de page

**Affichage > Sauts de page** (ou le bouton en bas à droite de la fenêtre) montre la feuille découpée en pages d'impression. Les cellules qui s'impriment restent telles quelles, tout le reste est grisé, et chaque page porte son numéro au-dessus de ses cellules. Un trait en pointillés représente un saut calculé par JeffCrunch, et un trait plein un saut que vous avez défini.

- **Déplacer un saut.** Faites glisser un trait vers une autre ligne ou colonne. Il devient un saut que vous avez défini à cet endroit, et les pages qui suivent sont recalculées.
- **Supprimer un saut.** Faites glisser un trait hors des cellules imprimées, sur les numéros de ligne ou les lettres de colonne.
- **Modifier la zone d'impression.** Faites glisser le bord bleu des cellules imprimées. Si vous n'avez pas défini de zone d'impression, les cellules qui s'impriment d'elles-mêmes en forment une, avec ce bord déplacé.

Chaque glissement correspond à une étape d'annulation. Pendant qu'une feuille est réduite pour tenir sur la page, ses sauts sont ignorés, de sorte que les traits ne peuvent pas être déplacés. **Normal** rétablit les cellules telles qu'elles étaient. L'affichage dans lequel chaque feuille a été laissée est enregistré avec le classeur.

## L'affichage Mise en page

**Affichage > Mise en page** (ou le bouton du milieu en bas à droite de la fenêtre) montre la feuille sous forme de pages d'impression, l'une sous l'autre, chacune représentée comme une feuille de papier avec ses marges et un espace entre les pages. Des règles longent le haut et le côté gauche. L'en-tête et le pied de page sont dessinés à l'endroit où ils s'impriment, de même que les images qu'ils contiennent.

- **Travailler dans les cellules.** Cliquez sur une cellule pour la sélectionner, faites glisser pour en sélectionner plusieurs, et utilisez les touches fléchées, la saisie, F2 et le double-clic comme dans l'affichage Normal. Ce que vous tapez apparaît dans une bande au-dessus de la cellule, sur sa page.
- **Commencer par l'onglet Insertion.** **Insertion > En-tête et pied de page** affiche les pages (si elles ne le sont pas déjà) et ouvre la partie centrale de l'en-tête de la première page, prête à recevoir du texte. Cliquez sur une autre partie de l'en-tête ou du pied de page pour y saisir du texte.
- **Saisir un en-tête ou un pied de page.** Placez le pointeur sur la marge du haut ou du bas d'une page : ses parties gauche, centrale et droite s'allument. Cliquez sur l'une d'elles et saisissez votre texte. L'onglet **En-tête et pied de page** apparaît, avec des boutons qui insèrent le numéro de page, le nombre de pages, la date, l'heure, le dossier et le nom du fichier, le nom de la feuille et une image ; ses options permettent de définir une première page, des pages paires et impaires ayant leurs propres en-têtes et pieds de page, et de préciser si l'en-tête s'agrandit avec les cellules et s'aligne sur les marges. **En-tête** et **Pied de page** de cet onglet sont des galeries de modèles prêts à l'emploi, comme **Page 1**, **Page 1 sur ?**, le nom de la feuille, le nom du fichier et la date. Le choix d'un modèle remplace la totalité de l'en-tête ou du pied de page des pages où vous saisissez (le texte que vous étiez encore en train de taper n'est pas conservé). **(aucun)** le vide. **Atteindre l'en-tête** et **Atteindre le pied de page** ouvrent la partie centrale de cette marge pour y saisir du texte. Appuyez sur **Ctrl+Entrée**, ou cliquez ailleurs, pour terminer ; **Échap** annule la saisie. Chaque en-tête ou pied de page terminé correspond à une étape d'annulation.
- **Zoomer** avec le curseur, ou maintenez **Ctrl** enfoncée et faites tourner la molette de la souris.

Seules les pages visibles sont dessinées, de sorte qu'une feuille de plusieurs milliers de pages s'ouvre immédiatement. L'affichage dans lequel chaque feuille a été laissée est enregistré avec le classeur.

## Titres à imprimer

**Titres à imprimer** répète des lignes en haut, et des colonnes à gauche, sur chaque page suivant celle où elles se trouvent, afin qu'une ligne d'en-tête figure sur chaque page. Saisissez les lignes (par exemple **1:3**) et les colonnes (par exemple **A:B**) dans l'onglet Feuille de la boîte de dialogue Mise en page.

## Mise à l'échelle

**Largeur** et **Hauteur** réduisent les cellules jusqu'à ce que la feuille ne dépasse pas ce nombre de pages en largeur, ou en hauteur. **Automatique** laisse cette dimension prendre autant de pages que nécessaire. **Échelle** imprime à un pourcentage de la taille réelle, de 10 à 400, et fonctionne lorsque Largeur et Hauteur sont toutes deux sur **Automatique**. Si la réduction pour tenir sur la page rendait les caractères très petits, l'écran d'impression le signale.

## Options de la feuille

**Afficher le quadrillage** et **Afficher les en-têtes** ne modifient que l'écran. **Imprimer le quadrillage** place sur le papier les lignes entre les cellules, et **Imprimer les en-têtes** place sur le papier les numéros de ligne et les lettres de colonne.

**Feuille de droite à gauche** fait lire la feuille à partir de la droite. La colonne A passe au bord droit, et les colonnes se comptent vers la gauche. Les numéros de ligne passent eux aussi au bord droit. Utilisez cette option pour les langues qui s'écrivent de droite à gauche, comme l'arabe et l'hébreu. Elle ne modifie que l'aspect de la feuille à l'écran ; ce choix est enregistré avec la feuille et réapparaît à l'ouverture du classeur. Ce n'est pas une étape que vous pouvez annuler : cliquez de nouveau dessus pour la désactiver.

## Arrière-plan

**Arrière-plan** (dans le groupe **Mise en page**) place une image derrière les cellules de la feuille. Choisissez une image au format PNG, JPEG, GIF ou BMP. L'image est répétée en mosaïque pour remplir la feuille, et elle se déplace avec les cellules lorsque vous faites défiler. Une cellule dotée d'une couleur de remplissage masque l'image : donnez donc un remplissage aux cellules que vous voulez lire facilement. L'image n'apparaît qu'à l'écran : elle n'est pas imprimée et n'entre pas dans un PDF.

**Supprimer l'arrière-plan** retire l'image. Ces deux actions peuvent être annulées. L'image est enregistrée avec la feuille et réapparaît à l'ouverture du classeur. Dans une copie au format .ods, elle est enregistrée comme image d'arrière-plan de la page, que d'autres logiciels peuvent imprimer. Un fichier image de plus de 8 Mo, ou comportant trop de points, est refusé, de même qu'une image qui porterait la taille cumulée de toutes les images du classeur (arrière-plans, en-têtes et pieds de page) au-delà de 64 Mo. Une image de plus de 2 400 points de côté reste mise en mosaïque à sa taille réelle.

## Autres options

La petite flèche dans le coin du groupe **Mise en page** ouvre la boîte de dialogue Mise en page, qui réunit toutes ces options et d'autres encore : [La boîte de dialogue Mise en page](page-setup).
