# Changer la casse, trier et coller autrement

<!-- keywords: bouton options de collage, couper et coller intelligent, espaces lors du collage, ligne horizontale, filet, afficher la mise en forme, inspecteur de styles, maj+F1, tabulations, taquets de tabulation, taquet à barre, barre de tabulation, taquets par défaut, distance de tabulation, points de suite, paragraphes solidaires, lignes solidaires, saut de page avant, veuve, orpheline, niveau de plan, sauts de ligne et de page, changer la casse, majuscules, minuscules, phrase, mettre en majuscule, inverser la casse, maj+F3, trier, trier les paragraphes, ordre alphabétique, ordre, coller, collage spécial, continuer la liste, nouvelle liste, fusionner la liste, imbriquer le tableau, cellules de tableur, conserver uniquement le texte, fusionner la mise en forme, rtf, texte enrichi, texte mis en forme, glisser, texte non mis en forme, image, presse-papiers -->

Ces outils se trouvent sous l'onglet **Accueil**. Ils agissent sur le texte que vous sélectionnez.

## Changer la casse des lettres

La **casse** d'une lettre indique s'il s'agit d'une majuscule (A) ou d'une minuscule (a).

1. Sélectionnez le texte. Si rien n'est sélectionné, JeffWrite modifie le mot où se trouve le curseur.
2. Dans le groupe **Police**, cliquez sur **Modifier la casse**.
3. Choisissez l'une des options :
   - **Phrase** met en majuscule la première lettre de chaque phrase. Les autres lettres sont en minuscules.
   - **minuscules** met toutes les lettres en minuscules.
   - **MAJUSCULES** met toutes les lettres en majuscules.
   - **Majuscule à chaque mot** met en majuscule la première lettre de chaque mot.
   - **iNVERSER lA cASSE** transforme chaque majuscule en minuscule, et chaque minuscule en majuscule.

Appuyez sur **Maj+F3** pour passer successivement à trois de ces options : **Majuscule à chaque mot**, puis **MAJUSCULES**, puis **minuscules**.

L'aspect des lettres ne change pas. Le gras reste du gras. **Ctrl+Z** annule la modification en une seule étape. Si le suivi des modifications est activé, le changement apparaît comme une suppression et une insertion.

## Trier les paragraphes

Le tri range les paragraphes dans un ordre, de A à Z par exemple. Utilisez-le pour une liste de noms, ou pour des lignes de tableau créées avec des tabulations ou des virgules.

1. Sélectionnez deux paragraphes ou plus.
2. Dans le groupe **Paragraphe**, cliquez sur **Trier**.
3. Choisissez le critère de tri. Chaque choix comporte un **champ**, un **type** et un **ordre**.
   - Le **champ** est une partie du paragraphe. Le champ 1 est la première partie. Indiquez si les parties sont séparées par des virgules ou des tabulations, dans la zone sous les clés. Si vous laissez **Paragraphes**, le paragraphe entier constitue l'unique champ.
   - Le **type** est **Texte**, **Nombre** ou **Date**. Un nombre se trie selon sa valeur : 9 vient avant 10.
   - L'**ordre** est **Croissant** (de A à Z, du plus petit au plus grand, de l'plus ancien au plus récent) ou **Décroissant**.
4. Utilisez **Puis par** pour départager les égalités.
5. Cochez **La première ligne est un en-tête** pour la laisser à sa place.
6. Cliquez sur **OK**.

Chaque paragraphe conserve sa propre mise en forme. Pendant que le suivi des modifications est activé, le tri est effectué normalement, sans enregistrement, et la barre d'état indique qu'il n'a pas été enregistré comme modification suivie. Le tri des lignes d'un tableau comportant une ligne insérée ou supprimée n'est pas effectué : acceptez ou refusez d'abord ces modifications.

## Coller autrement

Cliquez sur la petite flèche sous **Coller** pour afficher d'autres choix :

- Lorsque le texte provient d'un autre programme qui place du texte enrichi (RTF) dans le presse-papiers, **Ctrl+V** conserve son aspect : polices, tailles, couleurs, gras, listes, tableaux, liens et images. Si le programme n'a fourni aucun texte enrichi, JeffWrite utilise sa forme de page web (HTML), puis le texte seul. Le texte enrichi de plus de 16 Mo n'est pas lu, et le collage utilise la forme suivante. Le glisser-déplacer de texte mis en forme depuis un autre programme vers la page produit le même résultat.
- **Fusionner la mise en forme** colle le texte avec l'aspect de l'endroit où il est placé. Seuls le gras, l'italique, le soulignement et le barré sont conservés.
- **Conserver uniquement le texte** colle les mots sans aucune mise en forme.
- **Image** colle une image provenant du presse-papiers. Elle est grisée lorsque le presse-papiers ne contient pas d'image.
- **Collage spécial** (**Ctrl+Alt+V**) affiche toutes les façons de coller le contenu du presse-papiers à ce moment, et vous laisse en choisir une, comme **Texte mis en forme (RTF)**, **Texte non mis en forme** ou **HTML**.

Un choix est grisé lorsque le presse-papiers ne contient rien qu'il puisse utiliser.

Juste après un collage, un petit bouton **Options de collage** apparaît près du curseur. Cliquez dessus pour choisir **Conserver la mise en forme source**, **Fusionner la mise en forme** ou **Conserver uniquement le texte**. JeffWrite annule le collage et le refait de cette manière. Le changement compte pour une seule étape : un seul **Annuler** annule tout le collage, quel que soit le nombre de fois où vous avez changé d'avis. Au clavier, appuyez sur la touche **Ctrl** (la touche **Commande** sur un Mac) après un collage pour ouvrir le menu du bouton, puis utilisez les touches fléchées et **Entrée** pour choisir. Le bouton disparaît dès que vous saisissez du texte, déplacez le curseur ou appuyez sur **Échap**, et il n'est pas proposé dans un document que vous ne pouvez pas modifier.

**Définir le collage par défaut** se trouve dans la page **Avancé** des **Options**. Elle comporte une zone pour le collage dans le même document, une pour le collage entre documents et une pour le collage depuis d'autres programmes. Chacune peut être réglée sur **Conserver la mise en forme source** (comportement d'origine), **Fusionner la mise en forme** ou **Conserver uniquement le texte**, et **Coller** (**{key:Paste}**) applique le réglage correspondant à l'origine du contenu. Exemple : réglez le collage depuis d'autres programmes sur **Conserver uniquement le texte** ; les mots copiés depuis une page web prennent alors la mise en forme de l'endroit où ils sont placés. Vous pouvez toujours choisir une autre forme pour un collage donné avec le bouton **Options de collage**.

Deux autres zones de cette page règlent ce que **Coller** fait des éléments de liste collés à côté d'une liste (**Tels quels**, **Continuer la liste**, **Nouvelle liste** ou **Fusionner la liste**) et des cellules de tableur (**Avec leur mise en forme**, **En texte**, **Tableau**, **Imbriquer le tableau**, **Fusionner le tableau**, **Insérer comme nouvelles lignes** ou **Remplacer les cellules**). Un choix n'est utilisé que lorsqu'il convient : **Imbriquer le tableau** avec le curseur hors d'un tableau, par exemple, colle les cellules avec leur mise en forme. Si vous avez choisi **En texte** dans cette zone, les cellules de tableur sont toujours collées sous forme de mots, séparés par des tabulations.

Lorsque le collage apporte des paragraphes de liste à côté d'une liste, le bouton propose aussi **Continuer la liste** (la numérotation reprend celle de la liste voisine), **Nouvelle liste** (la numérotation recommence à 1) et **Fusionner la liste** (les éléments rejoignent la liste voisine et prennent son aspect). **Ctrl+V** simple insère les éléments tels qu'ils sont, et un choix modifie ce comportement. Ces mêmes choix sont disponibles sous forme de commandes dans le menu Coller de l'onglet Accueil et dans **Collage spécial**, de sorte que le clavier y accède également.

Lorsque le presse-papiers contient des cellules de tableur (copiées depuis JeffCrunch ou un autre programme, sous forme de tableau ou de lignes avec des tabulations entre les cellules), **Ctrl+V** simple les colle sous forme de tableau semblable aux cellules d'origine : polices, tailles, couleurs, trames, bordures et alignement de chaque cellule, cellules fusionnées, et largeurs de colonnes lorsque l'autre programme les fournit. Le tableau n'est jamais plus large que l'emplacement où il est placé (la zone de texte de la page, ou une colonne d'une page à colonnes), et les tableaux larges sont réduits en conservant les proportions de leurs colonnes. Une image contenue dans une cellule est omise, et un message le signale. Hors d'un tableau, le bouton propose alors **Conserver la mise en forme source** (le tableau tel qu'il était), **Appliquer le style de tableau de destination** (les mots dans le style de tableau de votre document), **Fusionner la mise en forme** (les mots, avec leur gras et leurs liens, sans tableau) et **Conserver uniquement le texte** (les mots séparés par des tabulations) ; **Collage spécial** affiche les mêmes choix. Dans un en-tête, un pied de page ou une note, qui ne contiennent pas de tableaux, les cellules arrivent sous forme de mots, une ligne par paragraphe, avec des tabulations entre les cellules. Le texte mis en forme provenant d'un traitement de texte, qui apporte son propre RTF avec son tableau, est d'abord lu à partir de ce RTF. Avec le curseur dans un tableau, **Ctrl+V** simple colle les mots, et les choix ci-dessous insèrent les cellules sous forme de cellules. Une page web comportant du texte et un tableau se colle sous forme de mots et de tableau, avec chaque mot de ses cellules ; une page trop grande pour former un tableau se colle sous forme de mots, et un message le signale. Avec le curseur dans un tableau, le bouton propose **Imbriquer le tableau** (un tableau dans la cellule), **Fusionner le tableau** (les cellules rejoignent le tableau, qui reçoit les colonnes nécessaires), **Insérer comme nouvelles lignes**, **Insérer comme nouvelles colonnes** (les cellules vont dans de nouvelles colonnes après la cellule du curseur, à partir de sa ligne vers le bas ; un tableau peut comporter au maximum 256 colonnes et 50 000 cellules, et l'opération est refusée, avec un message, lorsqu'une cellule fusionnée déborde sur l'emplacement des colonnes) et **Remplacer les cellules** (les cellules remplacent celles du tableau, à partir de la cellule du curseur). Un tableau collé comporte au maximum 500 lignes et 63 colonnes, et les tableaux d'une même page au maximum 31 500 cellules ; une cellule de cellules collées avec le choix **Tableau** contient au maximum 4 000 caractères, le surplus est omis et un message le signale. Un tableau imbriqué dans un tableau peut descendre au maximum à 8 niveaux, et un tableau imbriqué dont les colonnes seraient trop étroites pour la cellule est refusé. Chaque collage compte pour une étape : Annuler les annule tous, et Rétablir les restaure.

**Couper et coller intelligent** conserve les espaces correctes lorsque vous déplacez des mots. Si vous coupez des mots entiers situés entre deux espaces, JeffWrite supprime aussi l'une de ces espaces, pour éviter un double espace. Si vous collez un mot directement contre un autre mot, il ajoute une espace entre les deux. Il ne modifie pas le milieu d'un mot. Pour le désactiver, cliquez sur **Fichier > Options > Avancé** et décochez **Couper et coller intelligent**.

## Sauts de ligne et de page, et tabulations

Cliquez sur le petit bouton dans le coin du groupe **Paragraphe** pour ouvrir la boîte **Paragraphe**. Sous les choix d'espacement se trouvent les options suivantes :

- **Contrôle des veuves et des orphelines** empêche qu'une ligne isolée d'un paragraphe reste seule en haut ou en bas d'une page.
- **Paragraphes solidaires** garde le paragraphe sur la même page que le suivant. Utilisez-le pour un titre.
- **Lignes solidaires** garde toutes les lignes du paragraphe sur une même page.
- **Masquer les numéros de ligne** exclut ce paragraphe de la numérotation des lignes (voir Mise en page > Numéros de ligne).
- **Saut de page avant** place le paragraphe en début de nouvelle page.
- **Ne pas diviser les mots** empêche de couper les mots du paragraphe par un trait d'union en fin de ligne.
- **Ne pas ajouter d'espace entre les paragraphes du même style** supprime l'espace entre deux paragraphes qui ont le même style.
- **Niveau de plan** indique la place du paragraphe dans le plan du document : **Corps de texte**, ou un niveau de 1 à 9.

Cliquez sur **Tabulations** dans la boîte pour définir des taquets de tabulation. Un taquet de tabulation est un emplacement où le texte saute lorsque vous appuyez sur **Tab**. Saisissez sa position, choisissez l'alignement du texte à cet endroit (à gauche, centré, à droite ou décimal) et choisissez des points de suite. Un point de suite est la rangée de points, de tirets ou la ligne qui remplit l'espace avant le taquet. Cliquez sur **Définir** pour l'ajouter. Pour en supprimer un, sélectionnez-le dans la liste et cliquez sur **Effacer**. **Tout effacer** les supprime tous.

Choisissez **Barre** pour définir une barre de tabulation. Une barre n'arrête pas le texte. Elle trace un trait fin, vertical, à cet emplacement sur chaque ligne du paragraphe. C'est un moyen de placer un filet entre des colonnes de texte. Une barre n'a pas de points de suite. La règle n'affiche pas les barres. Un paragraphe peut en comporter jusqu'à 64. Point non encore géré : dans un paragraphe écrit de droite à gauche, les barres sont toujours mesurées depuis le bord gauche. Définissez-les et effacez-les dans la boîte **Tabulations**.

**Taquets de tabulation par défaut** correspond à la distance entre les taquets qu'un paragraphe reçoit lorsqu'il n'en a aucun en propre, et au-delà du dernier taquet qu'il possède. La distance habituelle est de 1,3 cm. Ce réglage concerne tout le document, et non le seul paragraphe où se trouve le curseur. La nouvelle distance s'applique à tous les paragraphes dès que vous cliquez sur **OK**.

## Bordures et trame des paragraphes

Sélectionnez un ou plusieurs paragraphes. Dans le groupe **Paragraphe**, le bouton **Bordures** propose des choix rapides : **Bordure inférieure**, **Bordure supérieure**, **Bordure gauche**, **Bordure droite**, **Toutes les bordures** et **Aucune bordure**. Un choix rapide trace un trait simple, de 0,2 mm d'épaisseur, à un point du texte. Un choix pour un seul côté laisse les autres côtés tels qu'ils étaient.

**Bordure et trame** en bas de cette liste ouvre une boîte. Cochez les côtés qui reçoivent un trait, ou cliquez sur **Encadré** ou **Aucun**. Cochez **Entre** pour placer un trait entre les paragraphes sélectionnés qui ont les mêmes bordures. Choisissez ensuite le **Style** (simple, double, épais, pointillé, tireté, tirets courts, tiret-point ou tiret-point-point), l'**Épaisseur**, la **Couleur** et la **Distance du texte**. **Trame** remplit les paragraphes d'une couleur. Le bouton **Trame** à côté de **Bordures** ne règle que le remplissage, avec les mêmes couleurs que **Couleur de police**.

Les traits et le remplissage forment une seule étape que **Annuler** annule, et ils sont conservés lors de l'enregistrement au format .docx ou .odt. Si un paragraphe provient d'un fichier qui avait sa propre bordure ou sa propre trame, votre choix la remplace.

## Tracer une ligne horizontale

Cliquez sur **Ligne horizontale** dans le groupe **Paragraphe**. JeffWrite ajoute un paragraphe distinct, avec un trait fin sous lui, après le paragraphe où se trouve le curseur. Le curseur passe dans un paragraphe normal situé sous le trait. Pour supprimer le trait, sélectionnez son paragraphe et supprimez-le.

## Voir la mise en forme à l'emplacement du curseur

Appuyez sur **Maj+F1**, ou utilisez **Afficher la mise en forme**. Une boîte liste les styles, la police, la taille, l'aspect des lettres, la couleur, ainsi que l'alignement, les retraits et l'espacement du paragraphe à l'emplacement du curseur. Elle ne fait qu'afficher ces éléments. Pour les modifier, utilisez les boîtes **Police** et **Paragraphe**.

## Le volet Presse-papiers

Le volet Presse-papiers conserve les 24 derniers éléments copiés ou coupés dans le programme de cette fenêtre, afin que vous puissiez coller un élément plus ancien sans le copier de nouveau. Cliquez sur la petite flèche dans le coin du groupe **Presse-papiers** de l'onglet **Accueil** (ou appuyez sur **Alt**, puis **H**, puis **FO**) pour l'ouvrir. Un panneau apparaît à côté de la page.

Chaque élément affiche un petit aperçu et le type de contenu : texte, texte mis en forme, cellules, image, formes ou diapositives. Le plus récent est en haut. Cliquez sur un élément pour le coller à l'emplacement du curseur ou de la sélection. Il se colle comme tout autre collage : une étape d'**Annuler** le retire, et le bouton Options de collage apparaît comme d'habitude.

- **Tout coller** colle tous les éléments, du plus ancien au plus récent, afin qu'ils se lisent dans l'ordre où vous les avez copiés.
- **Supprimer** retire l'élément choisi. **Tout effacer** les retire tous.
- Le volet ne collecte qu'à condition d'être ouvert. Pour continuer la collecte après l'avoir fermé, cochez **Continuer la collecte lorsque ce volet est fermé**. Ce choix est mémorisé, et la collecte commence au démarrage du programme, avant que vous ouvriez le volet.
- Pour collecter également ce que vous copiez dans d'autres programmes, cochez **Collecter aussi ce qui est copié dans d'autres programmes**. Seuls le texte brut et les images sont conservés, et cette option est désactivée à chaque ouverture du programme. Avec cette option, une copie faite dans un autre programme est lue en entier avant que ce programme décide de la conserver ; une copie très volumineuse peut donc faire marquer une pause au programme et utiliser autant de mémoire que la copie est grande. Une seule forme est lue : son texte lorsqu'il en a un, sinon une seule image. Si l'option est désactivée, rien de ce qui est copié dans d'autres programmes n'est lu.

Les éléments sont conservés uniquement dans la mémoire du programme. Rien n'est enregistré dans un fichier, et la liste est vidée lorsque vous fermez la dernière fenêtre du programme. Un élément reste dans la liste après la fermeture du document dont il provient. Un élément de plus de 8 Mo n'est pas conservé, et le volet le signale ; une image compte 4 octets par point (pixel), de sorte qu'une image de plus de 2 millions de pixels environ est trop grande. L'ensemble des éléments est limité à 64 Mo, et les plus anciens sont retirés en premier. Tout ce qu'un gestionnaire de mots de passe marque comme secret n'est jamais conservé.
