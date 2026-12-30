# Changer la casse, trier et coller autrement

<!-- keywords: bouton options de collage, couper et coller intelligent, espaces au collage, ligne horizontale, filet, afficher la mise en forme, inspecteur de styles, maj+f1, tabulations, taquets de tabulation, taquet à barre, barre de tabulation, taquets de tabulation par défaut, distance de tabulation, points de suite, conserver avec le paragraphe suivant, lignes solidaires, saut de page avant, veuve, orpheline, niveau de plan, sauts de ligne et de page, changer la casse, majuscules, minuscules, phrase, majuscule initiale, inverser la casse, maj+f3, trier, trier les paragraphes, ordre alphabétique, ordre, coller, collage spécial, continuer la liste, nouvelle liste, fusionner la liste, imbriquer le tableau, cellules de tableur, conserver uniquement le texte, fusionner la mise en forme, sélectionner une mise en forme semblable, sélectionner le texte à mise en forme semblable, rtf, texte enrichi, texte mis en forme, glisser, glisser-déposer, texte sans mise en forme, image, presse-papiers -->

Ces outils se trouvent dans l'onglet **Accueil**. Ils agissent sur le texte que vous sélectionnez.

## Changer la casse des lettres

La **casse** d'une lettre indique s'il s'agit d'une majuscule (A) ou d'une minuscule (a).

1. Sélectionnez le texte. Si rien n'est sélectionné, JeffWrite modifie le mot où se trouve le curseur.
2. Dans le groupe **Police**, cliquez sur **Modifier la casse**.
3. Choisissez l'une des options :
   - **Phrase** met en majuscule la première lettre de chaque phrase. Les autres lettres restent en minuscules.
   - **minuscules** met toutes les lettres en minuscules.
   - **MAJUSCULES** met toutes les lettres en majuscules.
   - **Majuscule à chaque mot** met en majuscule la première lettre de chaque mot.
   - **iNVERSER lA cASSE** transforme chaque majuscule en minuscule, et chaque minuscule en majuscule.

Appuyez sur **Maj+F3** pour parcourir trois de ces options à tour de rôle : **Majuscule à chaque mot**, puis **MAJUSCULES**, puis **minuscules**.

L'aspect des lettres ne change pas. Le gras reste du gras. **Ctrl+Z** annule la modification en une seule étape. Si le suivi des modifications est activé, la modification apparaît comme une suppression et une insertion.

## Trier des paragraphes

Le tri range les paragraphes dans un ordre, par exemple de A à Z. Utilisez-le pour une liste de noms, ou pour des lignes de tableau créées avec des tabulations ou des virgules.

1. Sélectionnez deux paragraphes ou plus.
2. Dans le groupe **Paragraphe**, cliquez sur **Trier**.
3. Choisissez le critère de tri. Chaque choix comporte un **champ**, un **type** et un **ordre**.
   - Le **champ** est une partie du paragraphe. Le champ 1 est la première partie. Si les parties sont séparées par des virgules ou des tabulations, indiquez-le dans la zone sous les clés. Si vous laissez **Paragraphes**, le paragraphe entier forme le seul champ.
   - Le **type** est **Texte**, **Nombre** ou **Date**. Un nombre se trie selon sa valeur, donc 9 vient avant 10.
   - L'**ordre** est **Croissant** (de A à Z, du plus petit au plus grand, de la plus ancienne à la plus récente) ou **Décroissant**.
4. Utilisez **Puis par** pour départager les égalités.
5. Cochez **La première ligne est un en-tête** pour la laisser à sa place.
6. Cliquez sur **OK**.

Chaque paragraphe conserve sa propre mise en forme. Lorsque le suivi des modifications est activé, le tri est effectué normalement, sans enregistrement, et la barre d'état indique qu'il n'a pas été enregistré comme modification suivie. Le tri des lignes d'un tableau comportant une ligne insérée ou supprimée n'est pas effectué : acceptez ou refusez d'abord ces modifications.

## Coller autrement

Cliquez sur la petite flèche sous **Coller** pour afficher d'autres choix :

- Lorsque le texte provient d'un autre programme qui place du texte enrichi (RTF) dans le presse-papiers, **Ctrl+V** conserve sa mise en forme : polices, tailles, couleurs, gras, listes, tableaux, liens et images. Si le programme n'a fourni aucun texte enrichi, JeffWrite utilise sa forme de page web (HTML), puis le texte brut. Le texte enrichi de plus de 16 Mo n'est pas lu, et le collage utilise la forme suivante. Faire glisser un texte mis en forme depuis un autre programme vers la page produit le même résultat.
- **Fusionner la mise en forme** colle le texte avec la mise en forme de l'endroit où il est placé. Seuls le gras, l'italique, le soulignement et le barré sont conservés.
- **Conserver uniquement le texte** colle les mots sans aucune mise en forme.
- **Image** colle une image du presse-papiers. Cette option est grisée lorsque le presse-papiers ne contient pas d'image.
- **Collage spécial** (**Ctrl+Alt+V**) affiche toutes les façons de coller le contenu du presse-papiers à ce moment, et vous permet d'en choisir une, par exemple **Texte mis en forme (RTF)**, **Texte sans mise en forme** ou **HTML**.

Un choix est grisé lorsque le presse-papiers ne contient rien qu'il puisse utiliser.

Juste après un collage, un petit bouton **Options de collage** apparaît à côté du curseur. Cliquez dessus pour choisir **Conserver la mise en forme source**, **Fusionner la mise en forme** ou **Conserver uniquement le texte**. JeffWrite annule le collage et le refait de cette manière. La modification ne compte que pour une étape : un seul **Annuler** annule tout le collage, quel que soit le nombre de changements d'avis. Au clavier, appuyez sur la touche **Ctrl** (la touche **Contrôle** sur un Mac) après un collage pour ouvrir le menu du bouton, puis utilisez les touches fléchées et **Entrée** pour choisir. Le bouton disparaît dès que vous tapez, déplacez le curseur ou appuyez sur **Échap**, et il n'est pas proposé dans un document que vous ne pouvez pas modifier.

**Définir le collage par défaut** se trouve dans la page **Avancé** de **Options**. Elle comporte une zone pour le collage dans un même document, une pour le collage entre documents, et une pour le collage depuis d'autres programmes. Chacune peut être **Conserver la mise en forme source** (comportement d'origine), **Fusionner la mise en forme** ou **Conserver uniquement le texte**, et **Coller** (**{key:Paste}**) applique le réglage défini pour l'origine du contenu. Exemple : réglez le collage depuis d'autres programmes sur **Conserver uniquement le texte**, et les mots copiés depuis une page web prendront la mise en forme de l'endroit où ils sont placés. Vous pouvez toujours choisir une autre forme pour un collage donné avec le bouton **Options de collage**.

Deux autres zones de cette page déterminent ce que fait **Coller** avec les éléments de liste collés à côté d'une liste (**Tels quels**, **Continuer la liste**, **Nouvelle liste** ou **Fusionner la liste**), et avec les cellules de tableur (**Avec leur mise en forme**, **Sous forme de mots**, **Tableau**, **Imbriquer le tableau**, **Fusionner le tableau**, **Insérer comme nouvelles lignes** ou **Écraser les cellules**). Un choix n'est utilisé que lorsqu'il convient : **Imbriquer le tableau** avec le curseur hors d'un tableau, par exemple, colle les cellules avec leur mise en forme. Si vous avez choisi **Sous forme de mots** dans cette zone, les cellules de tableur sont toujours collées sous forme de mots, avec des tabulations entre les cellules.

Lorsque le collage apporte des paragraphes de liste à côté d'une liste, le bouton propose aussi **Continuer la liste** (la numérotation reprend à partir de la liste voisine), **Nouvelle liste** (la numérotation repart de 1) et **Fusionner la liste** (les éléments rejoignent la liste voisine et prennent sa mise en forme). Un simple **Ctrl+V** insère les éléments tels quels, et un choix modifie ce comportement. Les mêmes choix sont des commandes du menu Coller de l'onglet Accueil et de **Collage spécial**, si bien que le clavier y donne accès aussi.

Lorsque le presse-papiers contient des cellules de tableur (copiées depuis JeffCrunch ou un autre programme, sous forme de tableau ou de lignes avec des tabulations entre les cellules), un simple **Ctrl+V** les colle sous forme de tableau qui ressemble aux cellules d'origine : polices, tailles, couleurs, trames, bordures et alignement de chaque cellule, cellules fusionnées, et largeurs de colonnes lorsque l'autre programme les fournit. Le tableau n'est jamais plus large que l'endroit où il arrive (la zone de texte de la page, ou une colonne d'une page en colonnes), et les grands tableaux sont réduits avec leurs colonnes dans les mêmes proportions. Une image placée dans une cellule est omise, et un message le signale. Hors d'un tableau, le bouton propose alors **Conserver la mise en forme source** (le tableau tel qu'il était), **Adapter au style du tableau de destination** (les mots dans le style de tableau de votre document), **Fusionner la mise en forme** (les mots, avec leur gras et leurs liens, sans tableau) et **Conserver uniquement le texte** (les mots avec des tabulations entre eux) ; **Collage spécial** affiche les mêmes choix. Dans un en-tête, un pied de page ou une note, qui ne peuvent pas contenir de tableau, les cellules arrivent sous forme de mots, une ligne par paragraphe, avec des tabulations entre les cellules. Le texte mis en forme provenant d'un traitement de texte, qui apporte son propre RTF avec son tableau, est d'abord lu à partir de ce RTF. Avec le curseur dans un tableau, un simple **Ctrl+V** colle les mots, et les choix ci-dessous insèrent les cellules sous forme de cellules. Une page web contenant du texte et un tableau se colle sous forme de texte et de tableau, avec chaque mot de ses cellules ; une page trop grande pour être un tableau se colle sous forme de mots, et un message le signale. Avec le curseur dans un tableau, le bouton propose **Imbriquer le tableau** (un tableau dans la cellule), **Fusionner le tableau** (les cellules rejoignent le tableau, qui reçoit les colonnes nécessaires), **Insérer comme nouvelles lignes**, **Insérer comme nouvelles colonnes** (les cellules sont placées dans de nouvelles colonnes après la cellule du curseur, à partir de sa ligne vers le bas ; un tableau peut avoir au plus 256 colonnes et 50 000 cellules, et l'opération est refusée, avec un message, lorsqu'une cellule fusionnée traverse l'emplacement des colonnes) et **Écraser les cellules** (les cellules remplacent celles du tableau, à partir de la cellule du curseur). Un tableau collé comporte au plus 500 lignes et 63 colonnes, et les tableaux d'une même page au plus 31 500 cellules ; une cellule de cellules collées avec le choix **Tableau** contient au plus 4 000 caractères, le surplus est omis, et un message le signale. Un tableau imbriqué dans un tableau peut atteindre 8 niveaux, et un tableau imbriqué dont les colonnes seraient trop étroites pour la cellule est refusé. Chaque collage compte pour une étape : **Annuler** annule l'ensemble, et **Rétablir** le remet.

Le **couper-coller intelligent** conserve les espaces justes lorsque vous déplacez des mots. Si vous coupez des mots entiers situés entre deux espaces, JeffWrite supprime aussi l'une de ces espaces, pour éviter un double espace. Si vous collez un mot directement contre un autre mot, JeffWrite ajoute une espace entre eux. Il ne modifie pas le milieu d'un mot. Pour le désactiver, cliquez sur **Fichier > Options > Avancé** et décochez **Couper-coller intelligent**.

## Sauts de ligne et de page, et tabulations

Cliquez sur le petit bouton dans le coin du groupe **Paragraphe** pour ouvrir la boîte **Paragraphe**. Sous les choix d'espacement, vous trouvez :

- **Contrôle des veuves et des orphelines** empêche une ligne isolée d'un paragraphe de rester seule en haut ou en bas d'une page.
- **Conserver avec le paragraphe suivant** garde le paragraphe sur la même page que le suivant. Utilisez-le pour un titre.
- **Conserver les lignes ensemble** garde toutes les lignes du paragraphe sur une même page.
- **Supprimer la numérotation des lignes** exclut ce paragraphe de la numérotation des lignes lorsque les lignes de la page sont numérotées (voir Mise en page > Numéros de ligne).
- **Saut de page avant** place le paragraphe en haut d'une nouvelle page.
- **Ne pas couper les mots** empêche de couper les mots du paragraphe avec un trait d'union en fin de ligne.
- **Ne pas ajouter d'espace entre les paragraphes du même style** supprime l'espace entre deux paragraphes ayant le même style.
- **Niveau du plan** indique où se situe le paragraphe dans le plan du document : **Corps de texte**, ou un niveau de 1 à 9.

Cliquez sur **Tabulations** dans la boîte pour définir des taquets de tabulation. Un taquet de tabulation est un emplacement où le texte se déplace lorsque vous appuyez sur **Tab**. Saisissez sa position, choisissez l'alignement du texte à cet endroit (gauche, centré, droite ou décimal), puis choisissez un remplissage. Le remplissage est la suite de points, de tirets ou le trait qui comble l'espace avant le taquet. Cliquez sur **Définir** pour l'ajouter. Pour en supprimer un, sélectionnez-le dans la liste et cliquez sur **Effacer**. **Tout effacer** les supprime tous.

Choisissez **Barre** pour définir une barre de tabulation. Une barre n'arrête pas le texte. Elle trace un trait fin et vertical à cet endroit, sur chaque ligne du paragraphe. C'est un moyen de placer un filet entre des colonnes de texte. Une barre n'a pas de remplissage. La règle n'affiche pas les barres. Un paragraphe conserve au plus 64 barres. Pas encore : dans un paragraphe écrit de droite à gauche, les barres sont toujours mesurées depuis le bord gauche. Définissez-les et effacez-les dans la boîte **Tabulations**.

**Taquets de tabulation par défaut** correspond à la distance entre les taquets qu'un paragraphe reçoit lorsqu'il n'en a pas de propres, et au-delà du dernier taquet qu'il possède. La distance habituelle est de 1,3 cm. Ce réglage concerne l'ensemble du document, et pas seulement le paragraphe où vous vous trouvez. La nouvelle distance s'applique à chaque paragraphe dès que vous cliquez sur **OK**.

## Bordures et trames des paragraphes

Sélectionnez un ou plusieurs paragraphes. Dans le groupe **Paragraphe**, le bouton **Bordures** propose des choix rapides : **Bordure inférieure**, **Bordure supérieure**, **Bordure gauche**, **Bordure droite**, **Toutes les bordures** et **Aucune bordure**. Un choix rapide trace un trait simple, d'environ 0,2 mm d'épaisseur, à 0,3 cm du texte. Un choix pour un seul côté laisse les autres côtés tels quels.

**Bordure et trame** au bas de cette liste ouvre une boîte. Cochez les côtés qui reçoivent un trait, ou cliquez sur **Encadrer** ou **Aucun**. Cochez **Entre** pour placer un trait entre les paragraphes sélectionnés qui ont les mêmes bordures. Choisissez ensuite le **Style** (simple, double, épais, pointillé, en tirets, tirets courts, tiret-point ou tiret-point-point), l'**Épaisseur**, la **Couleur** et la **Distance du texte**. **Trame** remplit les paragraphes d'une couleur. Le bouton **Trame** à côté de **Bordures** ne définit que le remplissage, avec les mêmes couleurs que **Couleur de police**.

Les traits et le remplissage forment une seule étape que **Annuler** peut retirer, et ils sont conservés lors de l'enregistrement au format .docx ou .odt. Si un paragraphe provient d'un fichier qui avait sa propre bordure ou sa propre trame, votre choix la remplace.

## Tracer une ligne horizontale

Cliquez sur **Ligne horizontale** dans le groupe **Paragraphe**. JeffWrite ajoute un paragraphe distinct, avec un fin trait sous celui-ci, après le paragraphe où se trouve le curseur. Le curseur passe dans un paragraphe normal placé sous le trait. Pour supprimer le trait, sélectionnez son paragraphe et supprimez-le.

## Voir la mise en forme à l'emplacement du curseur

Appuyez sur **Maj+F1**, ou utilisez **Afficher la mise en forme**. Une boîte liste les styles, la police, la taille, l'aspect des lettres, la couleur, ainsi que l'alignement, les retraits et l'espacement du paragraphe à l'emplacement du curseur. Elle ne fait qu'afficher ces éléments. Pour les modifier, utilisez les boîtes **Police** et **Paragraphe**.

## Le volet Presse-papiers

Le volet Presse-papiers conserve les 24 derniers éléments copiés ou coupés dans le programme de cette fenêtre, afin que vous puissiez coller un élément ancien sans le copier de nouveau. Cliquez sur la petite flèche dans le coin du groupe **Presse-papiers** de l'onglet **Accueil** (ou appuyez sur **Alt**, puis **H**, puis **FO**) pour l'ouvrir. Un panneau apparaît à côté de la page.

Chaque élément affiche un petit aperçu et le type de contenu : texte, texte mis en forme, cellules, image, formes ou diapositives. Le plus récent se trouve en haut. Cliquez sur un élément pour le coller à l'emplacement du curseur ou de la sélection. Il se colle comme n'importe quel collage : une étape d'**Annuler** le retire, et le bouton Options de collage apparaît comme d'habitude.

- **Tout coller** colle tous les éléments, du plus ancien au plus récent, pour qu'ils reprennent l'ordre dans lequel vous les avez copiés.
- **Supprimer** retire l'élément choisi. **Tout effacer** les retire tous.
- Le volet ne collecte que lorsqu'il est ouvert. Pour continuer la collecte après l'avoir fermé, cochez **Continuer la collecte lorsque ce volet est fermé**. Ce choix est mémorisé, et la collecte commence au lancement du programme, avant l'ouverture du volet.
- Pour collecter aussi ce que vous copiez dans d'autres programmes, cochez **Collecter aussi ce qui est copié dans d'autres programmes**. Seuls le texte brut et les images sont conservés, et cette option est désactivée à chaque ouverture du programme. Avec cette option activée, une copie faite dans un autre programme est lue en entier avant que ce programme décide de la conserver ; une copie très volumineuse peut donc le faire pause un instant et utiliser autant de mémoire que la copie est grande. Une seule forme est lue : son texte lorsqu'il en contient, sinon une seule image. Avec cette option désactivée, rien de ce qui est copié dans d'autres programmes n'est lu.

Les éléments ne sont conservés que dans la mémoire du programme. Rien n'est enregistré dans un fichier, et la liste est vidée lorsque vous fermez la dernière fenêtre du programme. Un élément reste dans la liste après la fermeture du document dont il provient. Un élément de plus de 8 Mo n'est pas conservé, et le volet vous le signale ; une image compte 4 octets par point (pixel), donc une image de plus de 2 millions de pixels est trop grande. L'ensemble des éléments est limité à 64 Mo, et les plus anciens sont retirés en premier. Tout ce qu'un gestionnaire de mots de passe marque comme secret n'est jamais conservé.

## Sélectionner tout le texte d'apparence semblable

Sélectionnez un mot, ou placez le curseur dedans. Cliquez ensuite sur **Accueil > Sélectionner > Sélectionner le texte à mise en forme semblable**. JeffWrite sélectionne chaque passage du texte principal qui a le même style de paragraphe, le même style de caractère et les mêmes modifications apportées manuellement (par exemple gras et rouge) que les premiers mots sélectionnés. Les mots d'apparence semblable pour des raisons différentes, comme un mot mis en gras par un style et un autre mis en gras à la main, ne sont pas considérés comme identiques. Le texte des en-têtes, des pieds de page, des notes et des zones de texte est exclu. 2 000 emplacements au plus sont sélectionnés ; JeffWrite vous le signale lorsqu'il y en a davantage. Vous pouvez ensuite tout modifier d'un coup, et **Annuler** retire la modification en une seule étape. La commande ne fait que sélectionner, si bien qu'elle fonctionne aussi dans un document protégé contre les modifications.
