# Ajouter et ajuster des images
<!-- keywords: effets d'image, ombre, réflexion, lueur, bords adoucis, biseau, rotation 3D, rétablir l'image et la taille, photo, image, insérer une image, rogner, images clipart, page PDF, jpg, png, svg, recolorier, texte de remplacement, légende, espace réservé, gestionnaire de graphiques, images en ligne, lier au fichier, image liée, insérer et lier, incorporer, image manquante, relier à nouveau, recadrer, redimensionner, cadre, habillage -->

Une image se trouve dans un cadre. Vous pouvez rogner l'image, et déplacer ou redimensionner le cadre.

## Insérer une image depuis un fichier

1. Cliquez sur **Insertion > Illustrations > Images**.
2. Dans la fenêtre **Insérer une image**, choisissez un fichier. JeffPub ouvre les fichiers PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO et PDF.
3. Choisissez **Insérer**, **Lier au fichier** ou **Insérer et lier** dans la zone **Insérer comme**, qui se trouve avec la liste des fichiers et peut être atteinte avec la touche Tab. **Insérer** est sélectionné à chaque ouverture de la fenêtre. Voir « Lier une image à son fichier », plus bas.
4. Cliquez sur **Ouvrir**.

L'image apparaît au milieu de la page. Vous pouvez aussi glisser un fichier image sur la page ; dans ce cas, c'est toujours **Insérer** qui est utilisé.

JeffPub lit les fichiers image d'une taille maximale de 256 Mo. Un fichier plus volumineux est refusé, de même qu'un fichier vide ou tout élément qui n'est pas un fichier ordinaire sur le disque, comme un périphérique ou un tube. Le message indique que JeffPub ne peut pas le lire comme une image.

Si vous choisissez plusieurs images à la fois, elles sont alignées sous forme de miniatures sur la zone de travail, l'espace gris à côté de la page. Faites glisser celles que vous voulez sur la page.

Si un PDF comporte plusieurs pages, la fenêtre **Insérer une page PDF** affiche chacune d'elles. Choisissez-en une, puis cliquez sur **OK**.

Un dessin (SVG) ou une page PDF dont le tracé prendrait à JeffPub plus de quelques secondes, par exemple parce qu'il comporte un très grand nombre d'ombres douces ou de calques transparents, n'est pas dessiné. Un cadre gris portant la mention « Cette image est trop complexe pour être dessinée. » s'affiche à sa place, à l'impression et dans les fichiers exportés également, et JeffPub l'indique une seule fois dans la barre d'état. L'image elle-même n'est pas perdue : elle reste dans la composition, et l'enregistrement la conserve exactement telle qu'elle était. Les dessins dont le tracé est long mais qui sont dessinés sont conservés une fois tracés, si bien que les afficher à nouveau est rapide. Le Vérificateur de conception les répertorie un à un (« Une image est trop complexe pour être dessinée et sera imprimée sous forme de cadre gris. »), et avant l'impression ou l'exportation, JeffPub demande une seule fois, en indiquant leur nombre, si vous voulez annuler ou continuer. Dans un cadre trop petit pour contenir le texte, seul le repère d'image s'affiche. Une photo JPEG qui mettrait beaucoup plus de temps à s'ouvrir qu'une vraie photo, parce qu'elle est enregistrée en trop nombreux passages (balayages) ou qu'elle est surtout un très gros fichier, est traitée de la même façon : elle est conservée telle quelle, s'affiche sous le même cadre gris et n'est pas ouverte. Une vraie photo est très loin de cette limite : une photo de 100 mégapixels enregistrée en 10 passages dans un fichier de 40 Mo s'ouvre, de même que les photos de 24 et 50 mégapixels qui lui ressemblent (le fichier le plus lent accepté s'ouvre en environ 3 secondes). Une photo dans une page PDF est jugée de la même façon : une page contenant une photo comportant ce nombre de passages n'est pas dessinée et s'affiche sous forme de cadre gris. Une photo couleur de plus d'environ 100 mégapixels, enregistrée en plusieurs passages, demanderait plus de 1 Go de mémoire pour s'ouvrir ; elle n'est donc pas ouverte non plus. Les photos que nous avons testées ont utilisé au maximum 14 passages, et aucune n'a été refusée.

## Lier une image à son fichier

**Insérer** place une copie de l'image à l'intérieur de la composition. Cette copie suit la composition partout où elle va, mais une composition contenant beaucoup de grandes photos devient volumineuse. Un lien conserve les photos dans leurs propres fichiers.

- **Insérer** copie l'image dans la composition. C'est le choix habituel.
- **Lier au fichier** ne conserve que l'emplacement du fichier et un petit aperçu, d'au plus 512 pixels sur son plus grand côté. L'image sur la page, de même que dans une impression, un PDF ou un livre électronique, provient du fichier en pleine qualité. Si le fichier est déplacé ou supprimé, la page affiche le petit aperçu à la place.
- **Insérer et lier** fait les deux. La composition conserve l'image entière et le lien. Lorsque vous ouvrez la composition et que le fichier a changé, JeffPub le relit et remplace sa copie.

JeffPub mémorise l'emplacement complet du fichier, ainsi que sa position par rapport à la composition, par exemple « le dossier Photos à côté d'elle ». Si vous déplacez la composition et ses images ensemble, la seconde information prend le dessus et les images sont retrouvées. Conservez les dossiers tels qu'ils sont.

JeffPub n'ouvre automatiquement le fichier d'une image liée que si ce fichier se trouve dans le dossier de la composition ou dans un dossier qui s'y trouve. Une image liée à un fichier situé ailleurs affiche son aperçu enregistré, flou, et est marquée **Non mise à jour**, jusqu'à ce que vous la sélectionniez et cliquiez sur **Mettre à jour le lien** dans le Gestionnaire de graphiques. Cela évite qu'une composition reçue de quelqu'un d'autre n'aille chercher des fichiers dans votre ordinateur. Pour que les images se chargent seules, conservez-les dans le dossier de la composition.

Le **Gestionnaire de graphiques** indique si chaque image est **Incorporée**, **Liée**, **Manquante**, **Modifiée** ou **Non mise à jour », et propose des boutons pour mettre à jour un lien, le faire pointer vers un autre fichier ou le transformer en copie. Voir [Gestionnaire de graphiques](graphics-manager).

Lorsque vous enregistrez une composition au format `.pub`, créez un fichier Pack and Go ou envoyez-la par courriel, JeffPub place chaque image liée en entier dans le fichier, afin qu'il ne dépende pas de fichiers restés ailleurs. Si un fichier lié est manquant à ce moment, ou si l'image est **Non mise à jour**, son petit aperçu est inséré à la place. Un fichier `.pub` que vous ouvrez ne comporte jamais de liens : ses images arrivent sous forme de copies.

## Ajouter un espace réservé pour une image

Un espace réservé est un cadre vide qui réserve un emplacement pour une image. Cliquez sur **Insertion > Illustrations > Espace réservé pour l'image**, puis double-cliquez sur le cadre et choisissez un fichier. L'image remplit le cadre, et les bords qui dépassent sont masqués. Un espace réservé vide ne s'imprime pas.

## Trouver des images libres en ligne

Cliquez sur **Insertion > Illustrations > Images en ligne**. Le volet **Images en ligne** recherche dans deux bibliothèques gratuites d'images sous licence libre : Openverse, qui regroupe de nombreuses collections, et Wikimedia Commons, la bibliothèque des images de Wikipédia.

1. Choisissez une bibliothèque, saisissez ce que vous cherchez, par exemple « grange rouge », puis appuyez sur Entrée.
2. Cliquez sur une image pour voir qui en est l'auteur et sa licence. Une licence est l'ensemble des règles d'utilisation de l'image. La plupart demandent de citer l'auteur.
3. Cliquez sur **Insérer**. JeffPub place l'image sur la page et utilise son titre comme texte de remplacement. Si l'option **Ajouter un crédit sous l'image** est cochée, une ligne telle que « Grange rouge » de Pat Lee, CC BY 2.0 apparaît dessous.

Vos mots de recherche sont envoyés à la bibliothèque que vous avez choisie. Vérifiez que la licence de chaque image convient à l'usage que vous en ferez.

Une recherche affiche jusqu'à 24 images. JeffPub n'utilise que les adresses web sécurisées (https) d'une bibliothèque et écarte toute image dont l'adresse ne l'est pas. Depuis Wikimedia Commons, une image plus large que 1 920 pixels est récupérée sous forme de copie de cette largeur, et non du fichier d'origine. Un téléchargement de plus de 50 Mo, ou qui dure trop longtemps, est interrompu, et le volet indique que l'image n'a pas pu être téléchargée ou chargée.

## Rogner une image

Rogner masque les bords d'une image.

1. Cliquez sur l'image, puis sur **Format de l'image > Rogner > Rogner**.
2. Faites glisser une poignée pour masquer une partie de l'image. Faites glisser l'image pour la déplacer à l'intérieur du cadre.
3. Cliquez de nouveau sur **Rogner**, ou appuyez sur **Échap**.

Également dans le groupe **Rogner** : **Proportions** découpe le cadre selon une forme telle qu'un carré, 4 de large sur 3 de haut ou 16 sur 9, autour de son centre (l'image reste à sa place sur la page) ; **Ajuster** affiche l'image entière dans son cadre ; **Remplir** remplit le cadre ; **Rogner selon la forme** rogne l'image selon une forme, telle qu'un ovale ; et **Effacer le rognage** affiche de nouveau l'image entière.

## Modifier l'aspect d'une image

Dans l'onglet **Format de l'image**, utilisez le groupe **Ajuster** :

- **Supprimer l'arrière-plan** : retire l'arrière-plan d'une image, par exemple le mur uni derrière une personne ou le blanc autour d'un logo. Cliquez sur l'image, puis sur **Supprimer l'arrière-plan**. JeffPub repère les couleurs le long des bords de l'image et teinte en rose ce qui ressemble à de l'arrière-plan. Si le résultat en retire trop ou pas assez, cliquez sur **Marquer les zones à conserver** ou **Marquer les zones à supprimer** dans l'onglet **Suppression de l'arrière-plan**, puis faites glisser sur l'image ; là où deux marques se rencontrent, c'est la dernière tracée qui l'emporte. **Conserver les modifications** (ou Entrée) termine l'opération et garde le résultat, et **Abandonner toutes les modifications** (ou Échap) rétablit tout. Toute la session ne compte que pour une seule étape d'annulation. L'image n'est jamais découpée : cliquez de nouveau sur **Supprimer l'arrière-plan** pour continuer à marquer, ou sur **Rétablir l'image** pour retrouver l'image entière. Une image très volumineuse affiche une boîte avec **Annuler** pendant que JeffPub travaille. Les dessins faits de lignes et de formes (SVG) et les images animées ne peuvent pas voir leur arrière-plan supprimé. Un fichier `.jpub` conserve la suppression, afin que vous puissiez la modifier de nouveau. **Rétablir l'image** annule la suppression faite ici ; **Modifier l'image** n'est pas disponible pendant le marquage. Passer à une autre page, supprimer l'image ou enregistrer met fin à la suppression de l'arrière-plan et conserve ce que vous avez marqué. Un fichier `.pub`, un PDF, une page web ou un livre électronique ne contiennent que l'image terminée, et Vérifier la compatibilité le signale pour un `.pub`. L'image terminée est enregistrée à la taille à laquelle elle est affichée ; elle peut donc paraître floue si un autre logiciel l'agrandit, et JeffPub la reconstruit à partir de l'original chaque fois que vous enregistrez ici.
- **Corrections** : choisissez un couple luminosité et contraste, de moins 40 à plus 40 pour cent, ou **Accentuer la netteté** ou **Adoucir** (25 % et 50 % dans chaque sens). **Mettre en forme l'objet…**, en bas du menu, propose des curseurs.
- **Recolorier** propose aussi cinq niveaux de **Température** : négative pour une image plus froide et plus bleue, positive pour une image plus chaude et plus rouge.
- **Effets artistiques** : affiche un petit échantillon de votre image pour chaque effet (**Flou**, **Crayon en niveaux de gris**, **Contours en lumière** et **Mosaïque**). Choisissez-en un pour l'appliquer, ou **Aucun effet artistique** pour le retirer. Chaque choix compte pour une étape d'annulation, et **Rétablir l'image** le retire. L'image elle-même n'est jamais modifiée. Dans un fichier `.pub`, l'image terminée est enregistrée, et **Vérifier la compatibilité** indique que l'effet ne peut pas y être modifié. Un effet ne retire pas l'image d'origine du fichier : **Flou** et **Mosaïque** ne cachent rien à la personne qui reçoit le fichier, car l'original s'y trouve toujours. Pour retirer l'original, choisissez **Fichier**, puis **Infos**, puis **Inspecter la composition**, et cliquez sur **Supprimer les originaux** à côté de **Images d'origine conservées sous les effets d'image**. L'image ne conserve alors que son aspect final, et **Rétablir l'image** ne peut plus restaurer l'original. La même liste comporte **Parties rognées des images** : une image rognée conserve encore les parties que vous avez rognées hors de vue, et **Supprimer les parties rognées** réduit chaque image à ce qui est affiché, si bien que la page reste exactement la même (une image avec un effet est d'abord transformée en image finale, et une image dessinée plus petite qu'elle n'est stockée est laissée telle quelle, ce que la liste indique). Tant qu'un effet est en cours de calcul, une image **Flou** ou **Mosaïque** s'affiche comme une plage unie de sa couleur moyenne, jamais comme l'image qu'elle masque, et le diaporama, l'impression et l'enregistrement attendent qu'il soit terminé.
- **Recolorier** : rend l'image en **Niveaux de gris**, **Sépia**, **Estompé**, **Noir et blanc** ou en nuance d'accent. **Définir la couleur transparente** rend transparente la couleur située dans le coin supérieur gauche de l'image.
- **Transparence…** : estompe l'image entière.
- **Rétablir l'image** : annule toutes les modifications de cette liste, ainsi que la bordure, la forme et les effets de l'image. Le rognage disparaît aussi, si bien que le cadre affiche l'image entière. Cliquez sur la flèche à côté pour **Rétablir l'image et la taille**, qui remet aussi l'image à la taille qu'elle a dans son fichier.
- **Compresser les images…** : réduit le fichier en abaissant le niveau de détail à 300, 220 ou 96 ppp (pixels par pouce). Par défaut, cela modifie toutes les images et supprime les zones rognées.
- **Convertir en formes** : transforme une image SVG (un dessin fait de lignes et de formes) en formes modifiables, découpées là où le dessin les rogne. Le texte et les images qui s'y trouvent ne sont pas repris.

## Styles, bordures et effets d'image

Utilisez le groupe **Styles d'image** de l'onglet **Format de l'image** :

- La **galerie** présente une vingtaine de présentations prêtes à l'emploi : cadres, ombres, réflexions, bords adoucis, formes arrondies ou ovales, une rotation dans l'espace, une lueur et des biseaux. Un biseau est un bord incliné qui donne à l'image un aspect en relief. Chaque vignette affiche vos couleurs. Cliquez sur l'une pour appliquer ce style à l'image. Un style définit en même temps la forme, la bordure et les effets, et remplace ceux que l'image avait. Le rognage, la taille et les couleurs sont conservés.
- **Bordure de l'image** définit la couleur, l'**Épaisseur** (l'épaisseur du trait) et les **Tirets** (un trait plein, pointillé ou en tirets). **Aucun contour** supprime la bordure.
- **Effets d'image** ouvre **Ombre**, **Réflexion**, **Lueur**, **Bords adoucis**, **Biseau** et **Rotation 3D**. Chacun propose des choix prêts à l'emploi. Choisissez-en un pour l'ajouter ; les autres effets restent en place. Choisissez la première entrée, comme **Aucune ombre**, pour en retirer un. **Autres options d'effets…** ouvre **Mettre en forme l'objet**.

Chaque opération compte pour une étape d'annulation.

## Légende, texte de remplacement et permutation

- **Format de l'image > Styles d'image > Légende** ajoute une zone de texte sous l'image.
- Le texte de remplacement est une courte description destinée aux personnes qui ne peuvent pas voir l'image, comme les utilisateurs de lecteurs d'écran. Faites un clic droit sur l'image, choisissez **Mettre en forme l'objet…**, ouvrez l'onglet **Texte de remplacement**, puis saisissez le texte dans **Texte de remplacement**.
- **Format de l'image > Insertion > Modifier l'image** place un autre fichier dans le même cadre. Le cadre conserve sa taille, sa place et son aspect : la bordure, la forme, les effets et les modifications de couleur. Si la nouvelle image a la même forme que l'ancienne, le rognage est conservé aussi. Si sa forme est différente, elle remplit le cadre.
- Pour échanger deux images, faites glisser l'une sur l'autre. Lorsque l'info-bulle affiche **Relâchez pour échanger les images**, relâchez le bouton : les images changent de cadre, et le cadre que vous avez fait glisser retourne à sa place d'origine. Vous pouvez aussi maintenir Maj, cliquer sur les deux images, puis cliquer sur **Permuter**. Maintenez Ctrl pendant le glissement pour copier une image au lieu de la déplacer. Une copie déposée sur une autre image reste à l'endroit où vous l'avez placée, et rien n'est échangé.

## Modifier une feuille de calcul sur la page

Une feuille de calcul collée sur la page sous forme d'objet (depuis JeffDeck ou JeffWrite) s'ouvre à son emplacement. Double-cliquez dessus, ou sélectionnez-la et appuyez sur **Entrée** : ses cellules apparaissent par-dessus la page, avec la zone Nom et la barre de formule au-dessus. Cliquez dans une cellule et saisissez du texte. Pour terminer, appuyez sur **Échap**, cliquez n'importe où en dehors de la feuille de calcul, ou choisissez une commande de la page (Enregistrer, Imprimer et les autres commandes de fichier y mettent fin d'abord) : la page conserve ce que vous avez fait, sous forme d'une étape que vous pouvez annuler. Pendant que la feuille de calcul est ouverte, le ruban affiche l'onglet **Accueil** propre à la feuille, avec ses groupes **Police**, **Alignement**, **Nombre**, **Cellules** et **Modification**, à la place des onglets habituels ; ceux-ci reviennent tels qu'ils étaient à la fin de l'édition. Couper, Copier et Coller de la fenêtre sont désactivés entre-temps, car ils agissent sur la page ; appuyez d'abord sur **Échap** pour les utiliser sur la page. Pendant que vous saisissez dans une cellule, **Échap** annule cette saisie et laisse la feuille de calcul ouverte ; les autres moyens de terminer conservent la saisie. Si les modifications ne peuvent pas être conservées (le fichier serait trop volumineux), JeffPub le signale et vous permet de continuer à modifier ou de terminer sans elles. Une feuille de calcul qui est tournée, retournée ou rognée, une feuille située sur une page maîtresse et une feuille comprise dans un groupe ne peuvent pas être modifiées de cette façon, et JeffPub indique laquelle. JeffPub ne propose pas encore de commande Insérer un objet pour les feuilles de calcul, et un fichier `.pub` ne conserve que l'image de la feuille de calcul.

## Voir toutes les images

Cliquez sur **Affichage > Afficher > Gestionnaire de graphiques** pour afficher la liste de toutes les images dans le volet **Gestionnaire de graphiques**. Sélectionnez une image, puis cliquez sur **Atteindre** pour vous y rendre, sur **Enregistrer sous…** pour enregistrer une copie, ou sur **Remplacer…** pour choisir un autre fichier. Pour les images liées, le volet propose aussi **Mettre à jour le lien**, **Modifier le lien…** et **Incorporer l'image**. Voir [Gestionnaire de graphiques](graphics-manager).

## Voir aussi

- [Gestionnaire de graphiques](graphics-manager)
- [Dessiner des formes et des traits](shapes)
- [Déplacer, aligner, grouper et superposer des objets](arrange)
- [L'onglet Format de l'image](tab-picture-format)
