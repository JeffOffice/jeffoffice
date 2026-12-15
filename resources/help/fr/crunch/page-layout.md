# Mettre en page

<!-- keywords: thème, thèmes, couleurs du thème, polices du thème, couleurs, polices, accent, police des titres, police du corps de texte, arrière-plan, image derrière les cellules, mosaïque, papier peint, mise en page, marges, orientation, portrait, paysage, papier, taille, zone d'impression, saut de page, sauts, titres à imprimer, répéter les lignes, titres, mise à l'échelle, ajuster à la page, quadrillage, en-têtes, options de feuille, de droite à gauche, miroir -->

L'onglet **Mise en page** détermine la manière dont une feuille est découpée en pages lorsqu'elle est imprimée ou transformée en PDF. Chaque feuille conserve ses propres choix, enregistrés dans le classeur. Chaque modification correspond à une étape que vous pouvez annuler.

## Thèmes, couleurs et polices

Un classeur possède un **thème** : douze couleurs et deux polices (une pour les titres et une pour le corps de texte). Ses cellules, styles de cellule, styles de tableau, formes et graphiques peuvent utiliser ce thème au lieu de copier ses valeurs. Lorsque vous changez de thème, tout ce qui s'y réfère change avec lui : une cellule remplie de « Accent 1, plus clair 40 % » prend le nouvel Accent 1, éclairci de la même quantité.

- **Thèmes** affiche des thèmes prêts à l'emploi, qui définissent couleurs et polices ensemble. **Rechercher des thèmes** prend le thème dans un fichier de thème, un classeur, un document ou une présentation. **Enregistrer le thème actuel** conserve le thème de ce classeur dans un fichier, et **Rétablir le thème du classeur** rétablit le thème que le classeur avait à l'ouverture.
- **Couleurs** ne modifie que les douze couleurs. **Créer de nouvelles couleurs de thème** vous permet de définir vos propres couleurs et de les nommer ; toutes les applications JeffOffice les proposent alors.
- **Polices** ne modifie que les polices des titres et du corps de texte. Les cellules qui utilisent les polices du thème suivent ce changement ; les cellules réglées sur une police désignée par son nom la conservent.

Chaque choix est une étape que vous pouvez annuler. Les boutons de couleur (**Couleur de remplissage**, **Couleur de police**, **Bordures** et **Couleur d'onglet**) affichent les couleurs du thème en une rangée, avec des versions plus claires et plus foncées sous chacune. Une couleur choisie dans cette rangée reste une couleur du thème, et change donc avec lui. Une couleur tirée de **Couleurs standard** ou de **Plus de couleurs** reste telle que vous l'avez choisie.

Un nouveau classeur démarre avec le thème de JeffOffice. Une forme ou un graphique que vous créez ici conserve les couleurs qui lui ont été données ; celui qui vient du fichier et fait référence à une couleur du thème suit le thème. Un classeur ouvert depuis un ancien fichier binaire ou un fichier OpenDocument ne possède pas de thème à modifier : ces boutons ne proposent donc rien pour lui. Lorsque vous enregistrez un classeur au format OpenDocument, qui n'a pas de thèmes, les couleurs sont écrites telles qu'elles apparaissent.

## Marges, orientation et taille

- **Marges** définit l'espace blanc autour des cellules. **Standard**, **Larges** et **Étroites** sont des ensembles prêts à l'emploi. **Marges personnalisées** ouvre la boîte de dialogue Mise en page, où vous saisissez chacune d'elles et indiquez la distance de l'en-tête et du pied de page par rapport au bord de la feuille.
- **Orientation** est **Portrait** (le papier est plus haut que large) ou **Paysage** (plus large que haut).
- **Taille** correspond au papier : A4, Lettre, Légal et d'autres. **Plus de formats de papier** les affiche tous.
  Si votre ordinateur possède une imprimante, le menu **Taille** et la liste **Papier** de la boîte de dialogue Mise en page proposent aussi les formats que cette imprimante offre et que la liste standard ne contient pas, chacun avec ses dimensions, sous les formats standard. Choisir l'un d'eux règle la page à ce format, arrondi au quart de point. Le format est enregistré dans le fichier comme tout format personnalisé, de sorte que le fichier s'ouvre de la même manière sur un ordinateur sans imprimante. Les formats plus grands que la plus grande page créée par cette application ne sont pas proposés.

## Zone d'impression

Par défaut, une feuille imprime tout ce qui contient quelque chose : valeurs, formules, cellules dotées d'une bordure ou d'un remplissage visible, ainsi que tout graphique, image ou forme. Pour n'imprimer qu'une partie :

1. Sélectionnez les cellules voulues.
2. Choisissez **Zone d'impression > Définir la zone d'impression**.

**Ajouter la sélection à la zone d'impression** ajoute un second bloc de cellules à la zone. Chaque bloc s'imprime sur ses propres pages. **Annuler la zone d'impression** revient à l'impression de tout. Les lignes ou colonnes que vous insérez ou supprimez à l'intérieur de la zone d'impression la modifient en même temps que les cellules.

## Sauts de page

L'endroit où une page se termine et où la suivante commence est calculé à partir du papier, des marges et des dimensions de vos lignes et colonnes : une ligne ou une colonne n'est jamais coupée en deux. Pour terminer une page plus tôt, sélectionnez la cellule située en dessous et à droite de l'endroit où le saut doit se trouver, puis choisissez **Sauts > Insérer un saut de page**. Si une ligne entière est sélectionnée, le saut est placé au-dessus d'elle ; si une colonne entière est sélectionnée, il est placé à sa gauche. **Supprimer le saut de page** retire le saut situé au-dessus ou à gauche de la cellule sélectionnée, et **Rétablir tous les sauts de page** retire tous les sauts que vous avez définis. Les sauts de page que vous avez définis sont ignorés lorsqu'une feuille est réduite pour tenir sur la page.

## L'affichage Sauts de page

**Affichage > Sauts de page** (ou le bouton en bas à droite de la fenêtre) montre la feuille découpée en pages d'impression. Les cellules imprimées restent telles quelles, tout le reste est grisé, et chaque page porte son numéro au-dessus de ses cellules. Une ligne en pointillés indique un saut calculé par JeffCrunch, et une ligne continue un saut que vous avez défini.

- **Déplacer un saut.** Faites glisser une ligne vers une autre ligne ou colonne. Elle devient un saut que vous avez défini à cet endroit, et les pages qui suivent sont recalculées.
- **Supprimer un saut.** Faites glisser une ligne hors des cellules imprimées, sur les numéros de ligne ou les lettres de colonne.
- **Modifier la zone d'impression.** Faites glisser le bord bleu des cellules imprimées. Si vous n'avez pas défini de zone d'impression, les cellules qui s'impriment d'elles-mêmes deviennent une zone, dont ce bord est déplacé.

Chaque glissement correspond à une étape d'annulation. Lorsqu'une feuille est réduite pour tenir sur la page, ses sauts sont ignorés, de sorte que les lignes ne peuvent pas être glissées. **Normal** rétablit l'affichage des cellules telles qu'elles étaient. L'affichage dans lequel chaque feuille a été laissée est enregistré avec le classeur.

## L'affichage Mise en page

**Affichage > Mise en page** (ou le bouton central en bas à droite de la fenêtre) montre la feuille sous forme des pages qu'elle imprime, les unes sous les autres, chacune représentée comme une feuille de papier avec ses marges et un espace entre les pages. Des règles longent le haut et le côté gauche. L'en-tête et le pied de page sont dessinés à l'endroit où ils s'impriment, ainsi que les images qu'ils contiennent.

- **Travaillez dans les cellules.** Cliquez sur une cellule pour la choisir, faites glisser pour en choisir plusieurs, et utilisez les touches fléchées, la saisie, F2 et le double-clic comme dans l'affichage Normal. Ce que vous tapez s'écrit dans une bande placée au-dessus de la cellule, sur sa page.
- **Commencez depuis l'onglet Insertion.** **Insertion > En-tête et pied de page** affiche les pages (si elles ne le sont pas déjà) et ouvre la partie centrale de l'en-tête de la première page, prête à recevoir du texte. Cliquez sur une autre partie de l'en-tête ou du pied de page pour y écrire.
- **Saisissez un en-tête ou un pied de page.** Placez le pointeur sur la marge supérieure ou inférieure d'une page : ses parties gauche, centrale et droite s'illuminent. Cliquez sur l'une d'elles et tapez. L'onglet **Outils en-tête et pied de page** apparaît, avec des boutons qui insèrent le numéro de page, le nombre de pages, la date, l'heure, le dossier et le nom du fichier, le nom de la feuille et une image ; ses options permettent de définir la première page, les pages paires et impaires, des en-têtes et pieds de page distincts, et de préciser si l'en-tête s'agrandit avec les cellules et s'aligne sur les marges. **En-tête** et **Pied de page** dans cet onglet sont des galeries de modèles prêts à l'emploi, comme **Page 1**, **Page 1 sur ?**, le nom de la feuille, le nom du fichier et la date. En choisir un remplace tout l'en-tête ou le pied de page des pages où vous écrivez (les mots que vous étiez encore en train de saisir ne sont pas conservés). **(aucun)** le vide. **Atteindre l'en-tête** et **Atteindre le pied de page** ouvrent la partie centrale de cette marge pour y écrire. Appuyez sur **Ctrl+Entrée**, ou cliquez ailleurs, pour terminer ; **Échap** l'abandonne. Chaque en-tête ou pied de page terminé correspond à une étape d'annulation.
- **Zoomez** avec le curseur, ou maintenez **Ctrl** et faites tourner la molette de la souris.

Seules les pages visibles sont dessinées, de sorte qu'une feuille de plusieurs milliers de pages s'ouvre immédiatement. L'affichage dans lequel chaque feuille a été laissée est enregistré avec le classeur.

## Titres à imprimer

**Titres à imprimer** répète des lignes en haut, et des colonnes à gauche, sur chaque page qui suit celle où elles figurent, afin qu'une ligne d'en-tête soit présente sur chaque page. Saisissez les lignes (par exemple **1:3**) et les colonnes (par exemple **A:B**) dans l'onglet Feuille de la boîte de dialogue Mise en page.

## Mise à l'échelle pour tenir sur la page

**Largeur** et **Hauteur** réduisent les cellules jusqu'à ce que la feuille ne dépasse pas en largeur, ou en hauteur, ce nombre de pages. **Automatique** laisse cette direction prendre autant de pages que nécessaire. **Échelle** imprime à un pourcentage de la taille réelle, de 10 à 400, et fonctionne lorsque Largeur et Hauteur sont toutes deux sur **Automatique**. Si la réduction pour tenir sur la page rendait les caractères très petits, l'écran Imprimer le signale.

## Options de feuille

**Afficher le quadrillage** et **Afficher les en-têtes** ne modifient que l'écran. **Imprimer le quadrillage** place les traits entre les cellules sur le papier, et **Imprimer les en-têtes** y place les numéros de ligne et les lettres de colonne.

**Feuille de droite à gauche** fait lire la feuille de droite à gauche. La colonne A passe au bord droit, et les colonnes se comptent vers la gauche. Les numéros de ligne passent aussi au bord droit. Utilisez cette option pour les langues qui s'écrivent de droite à gauche, comme l'arabe et l'hébreu. Elle ne modifie que l'aspect de la feuille à l'écran. Le choix est enregistré avec la feuille, de sorte qu'il est rétabli à l'ouverture du classeur. Ce n'est pas une étape que vous pouvez annuler : cliquez de nouveau dessus pour la désactiver.

## Arrière-plan

**Arrière-plan** (dans le groupe **Mise en page**) place une image derrière les cellules de la feuille. Choisissez une image PNG, JPEG, GIF ou BMP. L'image est répétée en mosaïque pour remplir la feuille, et elle se déplace avec les cellules lorsque vous faites défiler. Une cellule dotée d'une couleur de remplissage masque l'image : donnez donc un remplissage aux cellules que vous voulez lire facilement. L'image n'apparaît qu'à l'écran : elle n'est pas imprimée et n'entre pas dans un PDF.

**Supprimer l'arrière-plan** retire l'image. Les deux actions sont annulables. L'image est enregistrée avec la feuille et réapparaît à l'ouverture du classeur. Dans une copie .ods, elle est enregistrée comme image d'arrière-plan de la page, que d'autres programmes peuvent imprimer. Un fichier image de plus de 8 Mo, ou comportant un nombre de points trop élevé, est refusé ; il en va de même pour une image qui ferait dépasser ensemble 64 Mo à toutes les images du classeur (arrière-plans, en-têtes et pieds de page). Une image de plus de 2 400 points de côté reste répétée en mosaïque à sa taille réelle.

## Pour aller plus loin

La petite flèche à l'angle du groupe **Mise en page** ouvre la boîte de dialogue Mise en page, qui regroupe toutes ces options et d'autres encore : [La boîte de dialogue Mise en page](page-setup).
