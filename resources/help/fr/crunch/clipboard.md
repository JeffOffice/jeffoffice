# Couper, copier et coller
<!-- keywords: couper, copier, coller, presse-papiers, déplacer, dupliquer, collage spécial, valeurs, formules, formats, transposer, ignorer les blancs, additionner, soustraire, multiplier, diviser, opération, fusionnée, texte, tabulation, html, page web, autre programme, Échap, fourmis, bordure, largeurs de colonnes, notes, commentaires, formats de nombres, tout sauf les bordures, image, bitmap, copier comme image, image imprimée, comme imprimé, coller le lien, lien hypertexte, importation de texte, texte délimité, déposer du texte, virgule, point-virgule, csv, séparateur, définir le collage par défaut, collage par défaut, largeur fixe, collage, copie, couper, déplacement, tableau, cellules -->

**Copier** (**{key:Copy}**) place une copie des cellules sélectionnées dans le presse-papiers, un emplacement où l'ordinateur conserve un élément à la fois. **Coller** (**{key:Paste}**) place le contenu du presse-papiers dans les cellules, à partir de la cellule sélectionnée. **Couper** (**{key:Cut}**) fonctionne comme copier, mais au collage, les cellules sont déplacées et l'emplacement d'origine est vidé.

Une bordure en pointillés animée indique les cellules copiées ou coupées. Appuyez sur **Échap** pour la faire disparaître ; les cellules ne sont alors plus prêtes à être collées. Les cellules coupées sont aussi libérées si vous effectuez une autre modification avant de les coller (saisie, insertion, annulation) : coupez-les à nouveau si vous voulez toujours les déplacer.

## Coller dans JeffCrunch

Tout est repris : les valeurs, les formules, les formats et les cellules fusionnées. Une formule garde ses références relatives à son emplacement. Exemple : copiez **=A1*2** depuis B1 et collez-la en B5, elle devient **=A5*2**. Une partie précédée d'un signe dollar, comme **$A$1**, reste inchangée. Si vous sélectionnez une plage dont le nombre de cellules est un multiple de ce que vous avez copié, la copie est répétée pour la remplir : copiez une cellule, sélectionnez vingt cellules, collez, et les vingt reçoivent le contenu.

Un nombre collé trop large pour une colonne ayant encore sa largeur d'origine élargit la colonne.

## Couper déplace les cellules

Lorsque vous coupez des cellules puis les collez, elles sont réellement déplacées. Toute formule qui pointait vers elles pointe désormais vers leur nouvel emplacement. Exemple : B1 contient **=A1+A2**. Coupez A1:A2 et collez en E4 : B1 devient **=E4+E5**. Le contenu des cellules recouvertes par le collage disparaît (**Annuler** le rétablit), et une formule qui lisait l'une de ces cellules affiche **#REF!**, car la cellule qu'elle lisait n'existe plus. Si les cellules coupées ne forment qu'une partie d'une cellule fusionnée, ou si vous collez sur une partie seulement d'une cellule fusionnée, rien n'est déplacé : sélectionnez la cellule fusionnée entière. Lorsque vous coupez des cellules pour les coller sur une autre feuille, les formules continuent de lire les cellules qu'elles lisaient auparavant (elles indiquent la feuille). Le presse-papiers est vidé après un couper-coller.

## Collage spécial

**Ctrl+Alt+V**, ou la flèche sous **Coller** dans l'onglet **Accueil**, vous permet de choisir ce que vous collez :

- **Tout**, **Formules**, **Valeurs** ou **Formats**. *Valeurs* remplace une formule par le nombre ou le texte qu'elle affiche. Les cellules copiées dans un autre classeur gardent leur apparence (polices, couleurs, remplissages, bordures, alignement et formats de nombres), telle qu'elle s'affichait dans ce classeur, de sorte qu'un tableau copié d'un classeur à l'autre reste identique. Les cellules fusionnées et les mises en forme conditionnelles situées dans les cellules copiées sont également reprises (une mise en forme conditionnelle ne couvre que les cellules copiées et remplace celles qui existaient sur les cellules de destination). Une mise en forme qui lit une autre feuille ou un autre classeur est omise, et JeffCrunch vous en informe. Les liens et les notes des cellules copiées sont repris avec **Tout** (les liens des cellules de destination sont remplacés). Un lien vers un emplacement d'un classeur d'où vous avez copié est omis si ce classeur ne contient pas la feuille visée, et JeffCrunch vous en informe. Le collage de **Valeurs** ou de **Formules** ne reprend rien de tout cela.
- **Respecter le thème de destination** : tout est repris, mais les couleurs et les polices issues du thème du classeur (comme *Accent 1* ou la police du corps de texte) suivent le classeur dans lequel vous collez, au lieu de conserver les couleurs et les polices qu'elles avaient dans le classeur d'origine. Exemple : une cellule remplie d'*Accent 1*, bleue dans le premier classeur et verte dans le second, devient verte. Si les deux classeurs ont le même thème, cela ne change rien.
- **Tout sauf les bordures** : tout est repris, mais les cellules conservent leurs bordures.
- **Formules et formats de nombres**, ou **Valeurs et formats de nombres** : les formules (ou les valeurs) sont reprises avec la manière dont les nombres sont affichés, comme le pourcentage ou la date, mais sans les couleurs, les polices ni les bordures. Les cellules conservent leur apparence.
- **Conserver les largeurs de colonnes source** : les colonnes dans lesquelles vous collez reçoivent les largeurs des colonnes copiées.
- **Commentaires et notes** : les notes des cellules copiées sont placées sur les cellules de collage. Aucune valeur de cellule ne change.
- Une **opération** : **Additionner**, **Soustraire**, **Multiplier** ou **Diviser**. Les nombres copiés sont combinés aux nombres déjà présents dans les cellules. Exemple : les cellules contiennent 10 et 20, vous avez copié 5 et choisi *Multiplier* : elles deviennent 50 et 100.
- **Ignorer les blancs** : les cellules vides de la copie laissent intactes les cellules sur lesquelles elles tombent.
- **Transposer** : les lignes deviennent des colonnes et les colonnes deviennent des lignes.

## Le bouton Options de collage

Juste après avoir collé des cellules copiées dans JeffCrunch, un petit bouton **Options de collage** apparaît à côté de la dernière cellule collée. Cliquez dessus pour choisir une autre manière de placer les mêmes cellules : **Conserver la mise en forme source** (tout), **Valeurs**, **Formules**, **Mise en forme**, **Sans bordures**, **Respecter le thème de destination**, **Formules et mise en forme des nombres**, **Valeurs et mise en forme des nombres**, **Conserver les largeurs de colonnes source** ou **Transposer**. JeffCrunch annule le collage et le refait de cette manière. Le changement compte pour une seule étape : un seul **Annuler** annule le collage entier, quel que soit le nombre de changements d'avis. Exemple : copiez A1:B2, où B1 contient **=A1*2**, et collez en F5. Choisissez **Valeurs** : G5 contient le nombre 2 au lieu de **=F5*2** ; choisissez **Conserver la mise en forme source** : la formule revient.

Au clavier, appuyez sur la touche **Ctrl** (la touche **Commande** sur un Mac) après un collage pour ouvrir le menu du bouton, puis utilisez les touches fléchées et **Entrée** pour choisir. Le bouton disparaît lorsque vous modifiez une cellule ou tout autre élément du classeur, lorsque vous copiez autre chose, lorsque vous appuyez sur **Échap**, ou lorsque la dernière cellule collée sort de l'écran (il réapparaît si vous revenez à elle). Il n'est pas proposé après un couper-coller, ni pour du texte provenant d'un autre programme.

## Coller le lien, Coller en tant que lien hypertexte et Importation de texte

Trois autres choix se trouvent dans la flèche sous **Coller**. Ils fonctionnent sur des cellules copiées dans le même classeur, sauf le dernier.

- **Coller le lien** place dans chaque cellule une formule qui pointe vers la cellule copiée. Exemple : copiez A1:B2, sélectionnez D4 et utilisez **Coller le lien** : D4 devient **=Feuil1!$A$1**. Lorsque A1 change, D4 change avec elle. Une cellule copiée vide affiche 0.
- **Coller en tant que lien hypertexte** place dans chaque cellule les mêmes mots que ceux qu'affiche la cellule copiée, et fait de chacune un lien vers la cellule copiée. Maintenez **Ctrl** et cliquez dessus pour aller à cette cellule. Cela fonctionne sur 2 000 cellules au maximum à la fois.
- **Importation de texte** sert pour du texte provenant d'un autre programme. Elle ouvre la même fenêtre que l'ouverture d'un fichier texte : vous indiquez ce qui sépare les éléments (une virgule, une tabulation, un espace, un point-virgule, une barre verticale ou autre chose), ce qui encadre un élément, la première ligne à utiliser, et la manière de lire chaque colonne (telle quelle, comme texte, comme date, ou ignorée). Certains textes alignent leurs éléments en colonnes de même largeur, séparées par des espaces. Cochez **Les colonnes ont une largeur fixe**, puis indiquez où commence chaque colonne : chaque ligne est coupée à ces endroits, et les espaces autour de chaque élément sont supprimés. Choisissez *Texte* pour une colonne de codes comme 007, afin que les zéros soient conservés. Les éléments sont placés dans les cellules, à partir de la cellule sélectionnée, en une seule étape que vous pouvez annuler.

## Texte avec virgules, points-virgules ou colonnes

Lorsque le texte que vous collez depuis un autre programme est clairement un tableau, JeffCrunch ouvre la même fenêtre que l'ouverture d'un fichier texte, afin que vous puissiez vérifier la découpe avant que quoi que ce soit n'entre dans les cellules. Cela ne se produit qu'avec un **Coller** simple (**{key:Paste}**), jamais avec **Collage spécial** ni l'un de ses choix. Cela se produit lorsque le texte compte au moins deux lignes et aucune tabulation, et que soit chaque ligne compte le même nombre d'éléments, au moins trois, séparés par des virgules, des points-virgules ou des barres verticales, avec une valeur dans chaque colonne (un élément entre guillemets peut contenir une virgule) ; soit les éléments sont alignés en colonnes de même largeur, avec les mêmes espaces entre eux sur chaque ligne (au moins trois lignes et au moins deux espaces). Les nombres avec séparateurs de milliers, comme 1,234, ainsi que les lignes de code ou les listes qui se terminent par une virgule ou un point-virgule ne sont pas considérés comme un tableau. La fenêtre s'ouvre avec la découpe détectée. Si les nombres contiennent des virgules et que les éléments sont séparés par des points-virgules, la virgule est le séparateur décimal. Cliquez sur **OK** pour insérer les éléments, ou sur **Annuler** pour ne rien insérer.

Exemple : copiez ces lignes depuis un courriel.

    nom,qté,prix
    Pomme,12,1.50
    Poire,3,0.25

Collez-les avec une troisième colonne, comme un prix : la fenêtre affiche trois colonnes, avec **Virgule** coché. Une phrase sur une seule ligne, des lignes qui ne comptent pas le même nombre de virgules, ou seulement deux éléments par ligne, sont collées comme des mots, sans fenêtre. Le texte avec tabulations va directement dans les cellules, comme auparavant. Pour ouvrir la fenêtre pour n'importe quel texte, choisissez **Importation de texte** (ci-dessus).

La même chose se produit lorsque vous faites glisser du texte depuis un autre programme et le déposez sur la grille : il est inséré à partir de la cellule sélectionnée. Un dépôt ailleurs dans la fenêtre ne fait rien.

## Définir le collage par défaut

**Définir le collage par défaut** est le dernier choix de la flèche sous **Coller**. Il détermine ce que le bouton **Coller** et **{key:Paste}** insèrent lorsque vous avez copié des cellules : tout (par défaut), ou seulement les valeurs, seulement les formules, seulement la mise en forme, etc. Exemple : choisissez *Valeurs*, et une formule copiée arrive sous forme du nombre qu'elle affiche. Ce choix est conservé pour la prochaine fois. Il ne modifie ni le **Collage spécial** ni les choix du menu, et le texte provenant d'autres programmes est collé tel quel. Choisissez *Tout* pour revenir à la situation initiale.

Le même choix se trouve dans la page **Modification** de **Options**, dans deux zones : l'une pour les cellules copiées dans ce classeur, l'autre pour les cellules copiées dans un autre classeur. Tant que vous n'en choisissez pas un pour un autre classeur, il suit le premier.

## Le menu Coller et les images

La flèche sous **Coller** liste les choix habituels, ainsi que **Sans bordures**, **Respecter le thème de destination**, **Formules et mise en forme des nombres**, **Valeurs et mise en forme des nombres**, **Conserver les largeurs de colonnes source** et **Commentaires et notes**. Ce sont les mêmes choix que dans Collage spécial, en un seul clic chacun.

La flèche à côté de **Copier** propose **Copier comme image** et **Copier comme bitmap**. Chacun place sur le presse-papiers une image des cellules sélectionnées, dessinée telle que vous la voyez, avec le quadrillage. Un bitmap a la taille de l'écran. Une image comporte deux fois plus de points, elle reste donc nette lorsqu'on l'agrandit. **Copier comme image imprimée** dessine les cellules telles que le papier les montrerait : le quadrillage n'apparaît que si la mise en page prévoit de l'imprimer. Collez-la dans JeffWrite ou JeffDeck comme une image. Si les cellules ne tiennent pas dans une seule image, sélectionnez moins de cellules.

## Entre programmes

Lorsque vous copiez, JeffCrunch place également les cellules dans le presse-papiers sous forme de texte (cellules séparées par des tabulations, une ligne par rangée) et sous forme de tableau pour les pages web, afin que d'autres programmes puissent les utiliser. Lorsque vous collez quelque chose qui ne provient pas de JeffCrunch, du texte avec tabulations ou un tableau issu d'une page web ou d'un autre tableur, chaque élément entre dans sa propre cellule et est interprété comme si vous l'aviez saisi : nombres, dates et formules commençant par un signe égal. Copier depuis un autre classeur ouvert dans JeffCrunch reprend les valeurs, les formules et l'apparence des cellules (formats de nombres, polices, remplissages, bordures et alignement). Collez-les dans JeffDeck ou JeffPub : elles s'insèrent sous forme de tableau qui conserve les polices, les trames, les bordures et les nombres tels qu'ils s'affichent (voir **Coller les cellules comme tableau** dans leur aide).

## Ce qui ne peut pas être collé

JeffCrunch vous en informe et ne modifie rien lorsque le collage toucherait une partie d'une **formule matricielle**, la ligne des noms de colonnes d'un **tableau**, des cellules verrouillées d'une **feuille protégée**, qu'il dépasserait la fin de la feuille, ou qu'il concernerait plus de 100 000 cellules. Une **formule matricielle** entière peut être coupée et déplacée (sélectionnez toutes ses cellules) ; une partie d'une formule matricielle, un tableau de données ou la ligne des noms d'un tableau ne le peuvent pas.

## Le volet Presse-papiers

Le volet Presse-papiers conserve les 24 derniers éléments copiés ou coupés dans le programme de cette fenêtre, afin que vous puissiez coller un élément plus ancien sans le copier à nouveau. Cliquez sur la petite flèche dans le coin du groupe **Presse-papiers** de l'onglet **Accueil** (ou appuyez sur **Alt**, puis **H**, puis **FO**) pour l'ouvrir. Un panneau apparaît à côté de la page.

Chaque élément affiche un petit aperçu et le type de contenu : texte, texte mis en forme, cellules, image, formes ou diapositives. Le plus récent se trouve en haut. Cliquez sur un élément pour le coller à l'endroit où se trouvent le curseur ou la sélection. Il se colle comme tout autre collage : une étape d'**Annuler** le retire, et le bouton Options de collage apparaît comme d'habitude.

- **Tout coller** colle tous les éléments, du plus ancien au plus récent, afin qu'ils apparaissent dans l'ordre où vous les avez copiés.
- **Supprimer** retire l'élément choisi. **Tout effacer** les retire tous.
- Le volet ne collecte que lorsqu'il est ouvert. Pour continuer la collecte après l'avoir fermé, cochez **Continuer la collecte lorsque ce volet est fermé**. Ce choix est mémorisé, et la collecte commence au démarrage du programme, avant que vous n'ouvriez le volet.
- Pour collecter aussi ce que vous copiez dans d'autres programmes, cochez **Collecter aussi ce qui est copié dans d'autres programmes**. Seuls le texte brut et les images sont conservés, et cette option est désactivée à chaque ouverture du programme. Lorsqu'elle est active, une copie faite dans un autre programme est entièrement lue avant que ce programme décide de la conserver ; une copie très volumineuse peut donc faire marquer une pause au programme et utiliser autant de mémoire que la copie est grande. Une seule forme est lue : son texte lorsqu'il en contient, sinon une seule image. Lorsque cette option est désactivée, rien de ce qui est copié dans d'autres programmes n'est lu.

Les éléments sont conservés uniquement dans la mémoire du programme. Rien n'est enregistré dans un fichier, et la liste est vidée lorsque vous fermez la dernière fenêtre du programme. Un élément reste dans la liste même après la fermeture du document dont il provient. Un élément de plus de 8 Mo n'est pas conservé, et le volet vous en informe ; une image compte 4 octets par point (pixel), donc une image de plus de 2 millions de pixels environ est trop grande. Tous les éléments réunis sont limités à 64 Mo, et les plus anciens partent en premier. Tout ce qu'un gestionnaire de mots de passe marque comme secret n'est jamais conservé.
