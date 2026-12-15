# Ajouter et régler des images

<!-- keywords: effets d'image, ombre, reflet, lueur, bordures adoucies, biseau, rotation 3D, rétablir l'image et la taille, photo, image, insérer une image, rogner, images clipart, page PDF, jpg, png, svg, recolorier, texte de remplacement, légende, espace réservé, gestionnaire de graphiques, images en ligne, lier au fichier, image liée, insérer et lier, incorporer, image manquante, relier à nouveau, recadrer, remplacer le lien -->

Une image se trouve dans un cadre. Vous pouvez rogner l'image, puis déplacer ou redimensionner le cadre.

## Insérer une image à partir d'un fichier

1. Cliquez sur **Insertion > Illustrations > Images**.
2. Dans la fenêtre **Insérer une image**, choisissez un fichier. JeffPub ouvre les fichiers PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO et PDF.
3. Choisissez **Insérer**, **Lier au fichier** ou **Insérer et lier** dans la zone **Insérer comme**, qui se trouve avec la liste des fichiers et qui est accessible avec la touche Tab. **Insérer** est sélectionné à chaque ouverture de la fenêtre. Voir « Lier une image à son fichier », plus bas.
4. Cliquez sur **Ouvrir**.

L'image apparaît au milieu de la page. Vous pouvez aussi faire glisser un fichier image sur la page ; il est alors toujours inséré avec **Insérer**.

JeffPub lit les fichiers image jusqu'à 256 Mo. Un fichier plus volumineux est refusé, de même qu'un fichier vide ou tout élément qui n'est pas un fichier ordinaire sur le disque, comme un périphérique ou un tube. Le message indique que JeffPub ne peut pas lire le fichier comme une image.

Si vous choisissez plusieurs images à la fois, elles sont alignées sous forme de vignettes sur la zone de travail, l'espace gris à côté de la page. Faites glisser celles que vous voulez sur la page.

Si un PDF comporte plusieurs pages, la fenêtre **Insérer une page PDF** affiche chaque page. Choisissez-en une et cliquez sur **OK**.

Un dessin (SVG) ou une page PDF dont le tracé prendrait à JeffPub plus de quelques secondes, par exemple une image comportant un très grand nombre d'ombres douces ou de calques transparents, n'est pas tracée. Une case grise portant la mention « Cette image est trop complexe à dessiner. » s'affiche à sa place, à l'impression et dans les fichiers exportés, et JeffPub l'indique une fois dans la barre d'état. L'image n'est pas perdue : elle reste dans la composition, et l'enregistrement la conserve telle quelle. Les dessins qui demandent du temps mais qui sont tracés sont conservés une fois dessinés, de sorte que les afficher à nouveau est rapide. Le Vérificateur de conception signale chacun d'eux (« Une image est trop complexe à dessiner et s'imprimera sous forme de case grise. ») ; avant l'impression ou l'exportation, JeffPub demande une seule fois en indiquant leur nombre, afin que vous puissiez annuler ou poursuivre. Dans un cadre trop petit pour le texte, seul le repère d'image s'affiche. Une photo JPEG dont l'ouverture prendrait beaucoup plus de temps qu'une vraie photo, parce qu'elle est enregistrée en trop de passes (balayages) ou qu'elle est surtout un très gros fichier, est traitée de la même façon : elle est conservée telle quelle, s'affiche sous la même case grise et n'est pas ouverte. Une vraie photo est très loin de cette limite : une photo de 100 mégapixels enregistrée en 10 passes dans un fichier de 40 Mo s'ouvre, tout comme des photos de 24 et 50 mégapixels semblables (le fichier le plus lent accepté s'ouvre en environ 3 secondes). Une photo dans une page PDF est jugée de la même façon : une page contenant une photo comportant ce nombre de passes n'est pas dessinée et s'affiche comme la case grise. Une photo en couleurs réelles de plus d'environ 100 mégapixels, enregistrée en plusieurs passes, nécessiterait plus de 1 Go de mémoire pour être ouverte ; elle n'est donc pas ouverte non plus. La photo la plus complexe de nos essais utilisait 14 passes, et aucune n'a été refusée.

## Lier une image à son fichier

**Insérer** place une copie de l'image dans la composition. Cette copie suit la composition partout où elle va, mais une composition contenant de nombreuses grandes photos devient volumineuse. Un lien conserve plutôt les photos dans leurs propres fichiers.

- **Insérer** copie l'image dans la composition. C'est le choix habituel.
- **Lier au fichier** ne conserve que l'emplacement du fichier et un petit aperçu, de 512 pixels au plus sur son plus grand côté. L'image sur la page, et à l'impression, dans un PDF ou un livre électronique, provient du fichier à pleine qualité. Si le fichier est déplacé ou supprimé, la page affiche le petit aperçu à la place.
- **Insérer et lier** fait les deux. La composition conserve l'image entière et le lien. Lorsque vous ouvrez la composition et que le fichier a changé, JeffPub le relit et remplace sa copie.

JeffPub retient l'emplacement complet du fichier, ainsi que sa position par rapport à la composition, par exemple « le dossier Photos à côté d'elle ». Si vous déplacez la composition et ses images ensemble, la seconde information prime, et les images sont donc retrouvées. Conservez les dossiers tels qu'ils sont.

JeffPub n'ouvre de lui-même le fichier d'une image liée que si ce fichier se trouve dans le dossier de la composition ou dans un dossier qu'il contient. Une image liée à un fichier situé ailleurs affiche son aperçu enregistré, flou, et est marquée **Non mis à jour**, jusqu'à ce que vous la sélectionniez et cliquiez sur **Actualiser le lien** dans le Gestionnaire de graphiques. Ainsi, une composition que quelqu'un vous envoie ne peut pas accéder à votre ordinateur. Pour que les images se chargent automatiquement, conservez-les dans le dossier de la composition.

Le **Gestionnaire de graphiques** indique si chaque image est **Incorporée**, **Liée**, **Manquante**, **Modifiée** ou **Non actualisée**, et propose des boutons pour mettre à jour une liaison, la faire pointer vers un autre fichier ou en faire une copie. Voir [Gestionnaire de graphiques](graphics-manager).

Lorsque vous enregistrez une composition sous forme de fichier `.pub`, créez un fichier Pack and Go ou l'envoyez par courriel, JeffPub intègre chaque image liée en entier, afin que le fichier ne dépende pas de fichiers restés ailleurs. Si un fichier lié est alors manquant, ou si l'image est **Non mise à jour**, son petit aperçu est intégré à la place. Un fichier `.pub` que vous ouvrez ne comporte jamais de liens : ses images y arrivent sous forme de copies.

## Ajouter un espace réservé pour une image

Un espace réservé est un cadre vide qui réserve un emplacement pour une image. Cliquez sur **Insertion > Illustrations > Espace réservé pour l'image**, puis double-cliquez sur le cadre et choisissez un fichier. L'image remplit le cadre, et les bords qui dépassent sont masqués. Un espace réservé vide ne s'imprime pas.

## Trouver des images libres en ligne

Cliquez sur **Insertion > Illustrations > Images en ligne**. Le volet **Images en ligne** recherche dans deux bibliothèques gratuites d'images sous licence libre : Openverse, qui regroupe de nombreuses collections, et Wikimedia Commons, la bibliothèque des images de Wikipédia.

1. Choisissez une bibliothèque, saisissez ce que vous cherchez, par exemple « grange rouge », puis appuyez sur Entrée.
2. Cliquez sur une image pour voir qui en est l'auteur et sa licence. Une licence est l'ensemble des règles d'utilisation de l'image. La plupart demandent de citer l'auteur.
3. Cliquez sur **Insérer**. JeffPub place l'image sur la page et utilise son titre comme texte de remplacement. Si la case **Ajouter un crédit sous l'image** est cochée, une ligne telle que « Grange rouge » de Pat Lee, CC BY 2.0 apparaît sous l'image.

Vos mots de recherche sont envoyés à la bibliothèque choisie. Vérifiez que la licence de chaque image convient à votre usage.

Une recherche affiche jusqu'à 24 images. JeffPub n'utilise que les adresses web sécurisées (https) d'une bibliothèque et écarte toute image dont l'adresse ne l'est pas. Depuis Wikimedia Commons, une image de plus de 1 920 pixels de large est fournie sous forme de copie à cette largeur, et non sous forme du fichier original. Un téléchargement de plus de 50 Mo, ou qui dure trop longtemps, est interrompu, et le volet indique que l'image n'a pas pu être téléchargée ou chargée.

## Rogner une image

Rogner masque les bords d'une image.

1. Cliquez sur l'image, puis sur **Format de l'image > Rogner > Rogner**.
2. Faites glisser une poignée pour masquer une partie de l'image. Faites glisser l'image pour la décaler dans le cadre.
3. Cliquez de nouveau sur **Rogner**, ou appuyez sur **Échap**.

Également dans le groupe **Rogner** : **Proportions** découpe le cadre selon une forme telle qu'un carré, 4 de large sur 3 de haut ou 16 sur 9, autour de son centre (l'image reste à sa place sur la page) ; **Ajuster** affiche l'image entière dans son cadre ; **Remplir** remplit le cadre ; **Rogner selon la forme** rogne l'image selon une forme telle qu'un ovale ; **Effacer le rognage** affiche de nouveau l'image entière.

## Modifier l'aspect d'une image

Sous l'onglet **Format de l'image**, utilisez le groupe **Ajuster** :

- **Supprimer l'arrière-plan** : retire l'arrière-plan d'une image, par exemple le mur uni derrière une personne ou le blanc autour d'un logo. Cliquez sur l'image, puis sur **Supprimer l'arrière-plan**. JeffPub repère les couleurs le long des bords de l'image et teinte en rose ce qui semble être l'arrière-plan. Si la suppression est trop étendue ou insuffisante, cliquez sur **Marquer les zones à conserver** ou **Marquer les zones à supprimer** dans l'onglet **Suppression de l'arrière-plan**, puis faites glisser le curseur sur l'image ; là où deux marques se rencontrent, c'est la dernière tracée qui l'emporte. **Conserver les modifications** (ou Entrée) termine l'opération et conserve le résultat ; **Abandonner toutes les modifications** (ou Échap) rétablit tout. Toute la session constitue une seule étape d'annulation. L'image n'est jamais découpée : cliquez de nouveau sur **Supprimer l'arrière-plan** pour continuer à marquer, ou sur **Rétablir l'image** pour retrouver l'image entière. Une image très volumineuse affiche une boîte avec **Annuler** pendant le traitement. Les dessins formés de lignes et de formes (SVG) et les images animées ne peuvent pas voir leur arrière-plan supprimé. Un fichier .jpub conserve la suppression afin que vous puissiez la modifier à nouveau. **Rétablir l'image** annule la suppression effectuée ici ; **Changer d'image** n'est pas disponible pendant le marquage. Passer à une autre page, supprimer l'image ou enregistrer met fin à la suppression de l'arrière-plan et conserve ce que vous avez marqué. Un fichier .pub, un PDF, une page web ou un livre électronique ne contient que l'image finale, et Vérifier la compatibilité le signale pour .pub. L'image finale est enregistrée à la taille à laquelle elle est affichée ; elle peut donc paraître floue si un autre logiciel l'agrandit. JeffPub la reconstruit à partir de l'original à chaque enregistrement.
- **Corrections** : choisissez un couple luminosité et contraste, de moins 40 à plus 40 pour cent, ou **Accentuer la netteté** ou **Adoucir** (25 % et 50 % dans chaque sens). **Mettre en forme l'image…**, en bas du menu, propose des curseurs.
- **Recolorier** propose aussi cinq niveaux de **Température des couleurs** : négatif est plus froid et plus bleu, positif est plus chaud et plus rouge.
- **Effets artistiques** : affiche un petit aperçu de votre image dans chaque effet (**Flou**, **Crayon en niveaux de gris**, **Lumière des contours** et **Mosaïque**). Choisissez-en un pour l'appliquer, ou **Aucun effet artistique** pour le retirer. Chaque choix constitue une étape d'annulation, et **Rétablir l'image** le retire. L'image elle-même n'est jamais modifiée. Dans un fichier .pub, l'image finale est enregistrée, et **Vérifier la compatibilité** indique que l'effet ne peut pas y être modifié. Un effet ne retire pas l'image originale du fichier : **Flou** et **Mosaïque** ne cachent rien à une personne qui reçoit le fichier, car l'original y figure toujours. Pour le retirer, choisissez **Fichier**, puis **Infos**, puis **Inspecter la composition**, et cliquez sur **Supprimer les originaux** à côté de **Images d'origine conservées sous les effets d'image**. L'image ne conserve alors que son aspect final, et **Rétablir l'image** ne peut plus restaurer l'original. La même liste comporte **Parties rognées des images** : une image rognée conserve les parties que vous avez coupées hors de vue, et **Supprimer les parties rognées** réduit chaque image à ce qui est visible, de sorte que la page reste exactement la même (une image comportant un effet est d'abord transformée en image finale, et une image affichée plus petite qu'elle n'est stockée est laissée telle quelle ; la liste le précise). Tant qu'un effet est en cours de calcul, une image **Flou** ou **Mosaïque** s'affiche sous forme d'un aplat de sa couleur moyenne, jamais de l'image qu'elle masque ; le diaporama, l'impression et l'enregistrement attendent la fin du calcul.
- **Recolorier** : rend l'image en **Niveaux de gris**, **Sépia**, **Estompé**, **Noir et blanc** ou une nuance d'accent. **Définir la couleur transparente** rend transparente la couleur située dans le coin supérieur gauche de l'image.
- **Transparence…** : estompe l'image entière.
- **Rétablir l'image** : annule toutes les modifications de cette liste, ainsi que la bordure, la forme et les effets de l'image. Le rognage est aussi annulé, de sorte que le cadre affiche l'image entière. Cliquez sur la flèche à côté pour **Rétablir l'image et la taille**, qui remet également l'image à la taille qu'elle a dans son fichier.
- **Compresser les images…** : réduit la taille du fichier en ramenant la résolution à 300, 220 ou 96 ppp (pixels par pouce). Par défaut, toutes les images sont modifiées et les zones rognées supprimées.
- **Convertir en formes** : transforme une image SVG (un dessin formé de lignes et de formes) en formes modifiables, découpées là où le dessin les rogne. Le texte et les images qu'elle contient ne sont pas repris.

## Styles d'image, bordures et effets

Utilisez le groupe **Styles d'image** sous l'onglet **Format de l'image** :

- La **galerie** présente une vingtaine d'aspects prêts à l'emploi : cadres, ombres, reflets, bordures adoucies, formes arrondies et ovales, une rotation dans l'espace, une lueur et des biseaux. Un biseau est un bord incliné qui donne à l'image un aspect en relief. Chaque vignette montre vos couleurs. Cliquez sur l'une d'elles pour appliquer cet aspect à l'image. Un style définit en même temps la forme, la bordure et les effets, et remplace ceux que l'image avait. Le rognage, la taille et les couleurs sont conservés.
- **Bordure de l'image** définit la couleur, l'**Épaisseur** du trait et les **Tirets** (trait plein, pointillé ou en tirets). **Aucun contour** retire la bordure.
- **Effets d'image** ouvre **Ombre**, **Reflet**, **Lueur**, **Bordures adoucies**, **Biseau** et **Rotation 3D**. Chacun propose des choix prêts à l'emploi. Choisissez-en un pour l'ajouter. Les autres effets restent en place. Choisissez la première entrée, comme **Aucune ombre**, pour en retirer un. **Plus d'options d'effets…** ouvre **Mettre en forme l'objet**.

Chacune de ces actions constitue une étape d'annulation.

## Légende, texte de remplacement et échange

- **Format de l'image > Styles d'image > Légende** ajoute une zone de texte sous l'image.
- Le texte de remplacement est une courte description destinée aux personnes qui ne voient pas l'image, comme les utilisateurs de lecteurs d'écran. Faites un clic droit sur l'image, choisissez **Mettre en forme l'objet…**, ouvrez l'onglet **Texte de remplacement**, et saisissez dans **Texte de remplacement**.
- **Format de l'image > Insertion > Modifier l'image** place un autre fichier dans le même cadre. Le cadre conserve sa taille, sa place et son aspect : la bordure, la forme, les effets et les modifications de couleur. Si la nouvelle image a la même forme que l'ancienne, le rognage est conservé aussi. Si elle a une forme différente, elle remplit le cadre. Cliquez sur la flèche à côté de **Modifier l'image** et choisissez **Depuis le presse-papiers** pour utiliser l'image que vous avez copiée au lieu d'un fichier ; l'opération est identique, et cette option est indisponible lorsque le presse-papiers ne contient pas d'image.
- Pour échanger deux images, faites glisser l'une sur l'autre. Lorsque l'info-bulle indique **Relâchez pour échanger les images**, relâchez : les images changent de cadre, et le cadre que vous avez déplacé revient à sa place. Vous pouvez aussi maintenir Maj, cliquer sur les deux images, puis cliquer sur **Permuter**. Maintenez Ctrl pendant le glissement pour copier une image au lieu de la déplacer. Une copie déposée sur une autre image reste à l'endroit où vous l'avez placée, et aucune permutation n'a lieu.

## Insérer une feuille de calcul

Une feuille de calcul est une petite grille de cellules, contenant des nombres, du texte et des formules, qui se place sur une page. Pour en ajouter une, cliquez sur **Insertion > Tableaux > Feuille de calcul**, puis pointez la grille pour choisir le nombre de colonnes et de lignes à afficher, et cliquez. Vous pouvez aussi utiliser les touches fléchées pour choisir, puis appuyer sur **Entrée**. La feuille de calcul est placée au milieu de la page et s'ouvre aussitôt, afin que vous puissiez commencer à saisir. La grille proposée va jusqu'à 10 colonnes sur 8 lignes ; vous pouvez dépasser ce nombre une fois la feuille de calcul insérée.

Les autres choix du menu **Feuille de calcul** sont **Feuille de calcul vierge**, qui en crée une de 7 colonnes sur 10 lignes, et **Depuis le presse-papiers**, qui insère une feuille de calcul copiée depuis JeffWrite, JeffDeck ou JeffCrunch. JeffPub conserve une feuille de calcul dans son propre fichier. Un fichier .pub ne conserve que son image. L'insertion et la saisie qui suit sont deux étapes de la liste d'annulation : annulez une fois pour retirer la saisie, et une deuxième fois pour retirer la feuille de calcul.

Pour conserver la mise en forme d'une feuille de calcul, copiez une plage dans JeffCrunch et utilisez **Depuis le presse-papiers** : les polices, les couleurs, les bordures, les formats de nombres, les largeurs de colonnes, les hauteurs de lignes et les cellules fusionnées sont repris. Les formules sont collées sous forme de valeurs. Une feuille de calcul conserve ce que vous saisissez et les formats que vous lui appliquez lorsque vous enregistrez le fichier. Un type de fichier qui ne peut pas conserver une feuille de calcul n'en garde que l'image, et **Vérifier la compatibilité** le signale.

## Modifier une feuille de calcul sur la page

Une feuille de calcul collée sur la page comme objet (depuis JeffDeck ou JeffWrite) s'ouvre à son emplacement. Double-cliquez dessus, ou sélectionnez-la et appuyez sur **Entrée** ; ses cellules apparaissent par-dessus la page, avec la zone Nom et la barre de formule au-dessus. Cliquez sur une cellule et saisissez. Pour terminer, appuyez sur **Échap**, cliquez n'importe où en dehors de la feuille de calcul, ou choisissez une commande de la page (Enregistrer, Imprimer et les autres commandes de fichier y mettent d'abord fin) : la page conserve ce que vous avez fait, sous forme d'une étape que vous pouvez annuler. Pendant que la feuille de calcul est ouverte, le ruban affiche l'onglet **Accueil** propre à la feuille, avec ses groupes **Police**, **Alignement**, **Nombre**, **Cellules** et **Modification**, à la place des onglets habituels ; ceux-ci reviennent tels qu'ils étaient lorsque vous terminez. Couper, Copier et Coller de la fenêtre sont désactivés dans l'intervalle, car ils agissent sur la page ; appuyez d'abord sur **Échap** pour les utiliser là. Pendant la saisie dans une cellule, **Échap** annule cette saisie et laisse la feuille de calcul ouverte ; toute autre manière de terminer conserve la saisie. Si les modifications ne peuvent pas être conservées (le fichier serait trop volumineux), JeffPub vous le signale et vous permet de poursuivre la modification ou de terminer sans elles. Une feuille de calcul pivotée, retournée ou rognée, une feuille située sur une page maître et une feuille faisant partie d'un groupe ne peuvent pas être modifiées de cette façon, et JeffPub indique laquelle. JeffPub ne propose pas encore de commande Insérer un objet pour les feuilles de calcul, et un fichier .pub ne conserve que l'image de la feuille de calcul.

## Voir toutes les images

Cliquez sur **Affichage > Afficher > Gestionnaire de graphiques** pour lister chaque image dans le volet **Gestionnaire de graphiques**. Sélectionnez-en une, puis cliquez sur **Atteindre** pour vous y rendre, sur **Enregistrer sous…** pour enregistrer une copie, ou sur **Remplacer…** pour choisir un autre fichier. Pour les images liées, il propose aussi **Mettre à jour le lien**, **Modifier le lien…** et **Incorporer l'image**. Voir [Gestionnaire de graphiques](graphics-manager).

## Voir aussi

- [Gestionnaire de graphiques](graphics-manager)
- [Dessiner des formes et des traits](shapes)
- [Déplacer, aligner, grouper et superposer des objets](arrange)
- [L'onglet Format de l'image](tab-picture-format)
