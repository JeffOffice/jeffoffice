# Utiliser les styles
<!-- keywords: style de liste, enregistrer un style de liste, style de liste à plusieurs niveaux, styles de liste, gérer les styles, style verrouillé, verrouiller un style, limiter la mise en forme, restreindre la mise en forme, exporter des styles, fichier modèle, dotx, masquer un style, styles recommandés, styles, style, volet Styles, titre, normal, créer un style, nouveau style, modifier le style, changer de style, basé sur, style suivant, mise à jour automatique, galerie, style de caractère, style de paragraphe, ctrl+alt+maj+s, jeu de styles, mise en forme, modèle -->

Un **style** est un ensemble enregistré d'attributs de mise en forme : une police, une taille, un espacement, et plus encore. Quand vous appliquez un style à un paragraphe, celui-ci prend tous ces attributs en une seule fois. Quand vous modifiez le style, chaque paragraphe qui l'utilise change lui aussi. C'est pour cette raison que les styles gardent les longs documents bien ordonnés.

JeffWrite propose deux types de styles :

- Un **style de paragraphe** définit la mise en forme de paragraphes entiers. **Titre 1** et **Normal** sont des styles de paragraphe.
- Un **style de caractère** définit la mise en forme des mots que vous sélectionnez. **Forte** est un style de caractère.

## Appliquer un style à votre texte

1. Cliquez dans un paragraphe, ou sélectionnez les mots que vous voulez modifier.
2. Cliquez sur un style dans la galerie **Styles** de l'onglet **Accueil**. Vous pouvez aussi appuyer sur **Ctrl+Maj+N** pour Normal, ou sur **Ctrl+Alt+1**, **Ctrl+Alt+2** ou **Ctrl+Alt+3** pour Titre 1, 2 ou 3.

Un style de paragraphe s'applique à chaque paragraphe que vous touchez. Un style de caractère s'applique aux mots que vous avez sélectionnés.

## Ouvrir le volet Styles

Cliquez sur la petite flèche dans le coin du groupe **Styles**, ou appuyez sur **Ctrl+Alt+Maj+S**. Le volet **Styles** s'ouvre à droite. Il affiche les styles de votre document, chacun avec sa propre apparence.

- Le style situé au niveau de votre curseur est en gras, avec une flèche devant son nom.
- Cliquez sur un style pour l'appliquer à votre sélection.
- Utilisez la liste sous les styles pour choisir lesquels afficher :
  - **Utilisés** n'affiche que les styles employés dans votre texte.
  - **Tous les styles** affiche tous les styles, y compris ceux que votre document n'utilise pas encore. Un style est ajouté au document la première fois que vous l'utilisez.
  - **Recommandés** affiche les styles destinés à être vus. Un style masqué jusqu'à son utilisation apparaît ici dès que vous l'utilisez.
- Cliquez sur **Gérer…** sous la liste pour choisir, pour chaque style, s'il est **Recommandé** (affiché dans la galerie), s'il est **Masqué** (exclu de toutes les listes), et son **Ordre dans les listes**. Un numéro plus petit apparaît en premier. Cliquez sur **OK** : toutes les modifications sont appliquées en une seule étape, si bien qu'un seul **Annuler** les rétablit.
- Dans **Gérer…**, cliquez sur **Supprimer** pour retirer un style que vous avez créé. Les paragraphes qui l'utilisaient reviennent au style Normal, et les styles qui étaient basés sur lui se basent sur ce dont il était lui-même basé. Les styles fournis avec JeffWrite ne peuvent pas être supprimés. La suppression se fait en une seule étape : **Annuler** rétablit le style.
- Dans **Gérer…**, cliquez sur **Importer depuis un fichier…** pour copier des styles depuis un autre document. Choisissez le fichier, cochez les styles souhaités, puis cliquez sur **OK**. Un style qui en nécessite un autre l'entraîne avec lui. Les styles que vous possédez déjà sont conservés, sauf si vous cochez **Remplacer les styles portant le même nom**. L'importation s'annule en une seule étape.
- Dans **Gérer…**, cliquez sur **Exporter vers un fichier…** pour enregistrer certains de vos styles dans un fichier modèle (un fichier **.dotx**). Cochez les styles voulus, cliquez sur **OK**, puis choisissez où enregistrer le fichier. Un autre document peut reprendre ces styles depuis ce fichier avec **Importer depuis un fichier…**. Un style qui en nécessite un autre l'entraîne avec lui.
- Cochez **Verrouillé** pour verrouiller un style. Cochez ensuite **Limiter la mise en forme aux styles non verrouillés** pour activer la limitation. Tant que la limitation est active, personne ne peut mettre le texte en forme à la main, par exemple avec **Gras** ou **Centrer**, et personne ne peut utiliser un style verrouillé. Les autres styles restent disponibles. La barre d'état l'indique lorsqu'une commande est refusée. Décochez la case pour désactiver la limitation. Si le document est protégé par un mot de passe, arrêtez d'abord cette protection, dans **Révision > Restreindre la modification**. La limitation et les verrouillages sont enregistrés dans le fichier.
- Sous la liste, la zone **Trier** classe les styles. **Alphabétique** les classe par nom. **Recommandé** place en premier les styles les plus utiles. **Par type** affiche les styles de paragraphe, puis les styles liés, puis les styles de caractère. **Basé sur** regroupe chaque style avec le style sur lequel il est fondé.

## Créer un style à partir de votre texte

1. Mettez un paragraphe en forme comme vous le souhaitez. Par exemple, mettez-le en gras, centrez-le et définissez sa taille.
2. Cliquez sur **Nouveau style** en bas du volet, ou cliquez sur **Créer un style** dans l'onglet **Accueil**.
3. Saisissez un **Nom**. Un nom peut comporter jusqu'à 255 caractères, et il ne peut pas être identique au nom d'un autre style.
4. Vérifiez les autres options, puis cliquez sur **OK**.

Le **Type de style** peut être **Paragraphe**, **Caractère** ou **Lié**. Un style lié est un style de paragraphe accompagné d'un style de caractère de même apparence (portant le nom du style de paragraphe, auquel on ajoute « Char »). Ainsi, l'apparence peut être appliquée à un paragraphe entier ou seulement à certains mots. Lorsque vous modifiez plus tard le style de paragraphe, son style de caractère reprend la nouvelle apparence.

Un style de **Tableau** gère les bordures, la ligne d'en-tête et les lignes alternées d'un tableau, et un style de **Liste** gère les numéros ou les puces d'une liste. Pour ces deux types, saisissez le **Nom** et cliquez sur **OK** : la boîte de dialogue correspondant à ce type s'ouvre avec le nom déjà saisi. Une liste créée de cette façon est toujours enregistrée comme style de liste. Un style de tableau ou de liste n'est pas conservé lorsque vous enregistrez le document au format .odt (styles de tableau) ou .rtf (les deux). Vérifier la compatibilité (Fichier > Informations) vous en avertit.

**Disponible dans** permet de choisir **Dans ce document uniquement** ou **Nouveaux documents basés sur ce modèle**. Avec ce second choix, le style est aussi enregistré dans le modèle à partir duquel les nouveaux documents sont créés.

Le nouveau style est enregistré avec votre document, et votre paragraphe l'applique. Un seul **Annuler** (Ctrl+Z) supprime le style.

## Modifier un style

1. Cliquez dans un paragraphe qui utilise le style. Ou cliquez sur le style dans le volet.
2. Cliquez sur **Modifier** en bas du volet, ou cliquez sur **Modifier le style** dans l'onglet **Accueil**.
3. Modifiez ce que vous voulez, puis cliquez sur **OK**.

La boîte de dialogue propose les options suivantes :

- **Nom** est le nom du style. Un style fourni avec JeffWrite conserve son nom.
- **Basé sur** est le style dont celui-ci part. Le nouveau style ressemble à ce style, sauf pour ce que vous modifiez. Si vous modifiez plus tard le style de base, ce style suit la modification.
- **Style du paragraphe suivant** est le style qu'obtient le paragraphe suivant lorsque vous appuyez sur **Entrée** à la fin de celui-ci. Un titre est généralement suivi de Normal.
- **Police**, **taille**, **Gras**, **Italique**, **Souligné** et **couleur** définissent l'apparence des mots.
- **Alignement**, **retrait**, **espacement** et **interligne** définissent l'apparence des paragraphes.
- **Ajouter à la galerie de styles** place le style dans la galerie de l'onglet **Accueil**.
- **Mise à jour automatique** fait suivre au style votre mise en forme. Lorsque vous modifiez un paragraphe qui utilise ce style, le style change pour correspondre, et tous les autres paragraphes qui l'utilisent changent aussi.

Lorsque vous modifiez un style, les paragraphes qui l'utilisent changent. Si vous avez donné à un paragraphe une apparence propre, par exemple un mot en rouge, il conserve cette apparence.

Si vous cliquez sur **OK** sans rien modifier, le document n'est pas changé.

## Voir d'où vient l'apparence de votre texte

Cliquez sur **Inspecteur de styles** en bas du volet Styles. Le volet suit votre curseur, dans le texte, un en-tête, un pied de page ou une note, et affiche trois éléments :

- Le **Style de paragraphe** du paragraphe. Si le paragraphe se trouve dans un tableau, le style du tableau est indiqué sous son nom. Sous ce nom, « Plus » liste ce que le paragraphe applique lui-même par-dessus son style, comme l'alignement, les retraits, l'espacement, les interlignes, les taquets de tabulation, les bordures, la trame, le saut de page avant, le niveau de plan, la numérotation ou les puces, et le sens du texte. **Effacer la mise en forme du paragraphe** supprime ces éléments, afin que le paragraphe n'affiche plus que ce que dit son style. Ce que le style d'un tableau applique à ses paragraphes n'est pas listé, car cela ne relève pas du paragraphe lui-même.
- Le **Style de caractère** du texte, s'il en a un. **Effacer le style de caractère** le supprime.
- La **Mise en forme du texte** propre aux lettres, par exemple une police, une taille, le gras, une couleur, un texte masqué ou une bordure. **Effacer la mise en forme des caractères** la supprime, afin que les lettres suivent leurs styles. La langue du texte et son style de caractère sont conservés.

Sélectionnez d'abord le texte pour n'effacer que celui-ci. Sans sélection, le volet décrit la lettre située avant le curseur, et **Effacer le style de caractère** et **Effacer la mise en forme des caractères** agissent sur toute la suite de lettres autour du curseur qui ont la même apparence que cette lettre. Si vous sélectionnez plusieurs paragraphes ou lettres différents, le volet indique « Plusieurs styles dans la sélection » ou « Plusieurs apparences dans la sélection », liste ce que contient la sélection, et les boutons agissent sur l'ensemble.

Chaque bouton correspond à une seule étape : **Annuler** (Ctrl+Z) rétablit l'apparence, et le curseur reste à sa place. Modifier un style ne fait jamais apparaître cette apparence dans le paragraphe lui-même : un paragraphe qui suit son style n'affiche donc rien sous « Plus ». Maj+F1 ouvre toujours l'**Affichage de la mise en forme**, qui montre la mise en forme elle-même.

## Mettre un style à jour à partir de votre texte

Mettez un paragraphe en forme comme vous le souhaitez, puis cliquez sur **Mettre à jour le style pour correspondre à la sélection** dans l'onglet **Accueil**. Le style de ce paragraphe reprend les modifications que vous avez faites, et tous les paragraphes qui l'utilisent suivent.

## Enregistrer une liste comme style de liste

Un **style de liste** est une liste numérotée ou à puces portant un nom. Il conserve les neuf niveaux : le numéro ou la puce de chaque niveau, son texte, son point de départ et l'emplacement du texte.

1. Cliquez sur **Liste à plusieurs niveaux** dans l'onglet **Accueil**, puis sur **Définir une nouvelle liste à plusieurs niveaux…**.
2. Définissez les niveaux comme vous le souhaitez.
3. Cochez **Enregistrer comme style de liste**, puis saisissez un nom. Si le nom est vide ou déjà utilisé, la boîte le signale et reste ouverte.
4. Cliquez sur **OK**. Les paragraphes sélectionnés prennent le style de liste.

Le style de liste apparaît désormais à deux endroits : sous **Styles de liste** dans la galerie **Liste à plusieurs niveaux** (les 100 premiers), et dans le volet **Styles** (tous). Sélectionnez des paragraphes, puis cliquez sur son nom pour leur appliquer le style de liste.

- **Le modifier.** Cliquez sur **Liste à plusieurs niveaux**, puis **Modifier le style de liste**, et choisissez son nom ; vous pouvez aussi choisir le style de liste dans le volet **Styles** et cliquer sur **Modifier…**. Chaque paragraphe qui utilise le style de liste change avec lui, dans le texte comme dans les en-têtes, les pieds de page et les notes. Dans le texte, la modification est une seule étape : un seul **Annuler** la rétablit.
- **Le supprimer.** Cliquez sur **Liste à plusieurs niveaux**, puis **Supprimer le style de liste**, et choisissez son nom. Les paragraphes conservent leurs numéros et leurs puces exactement tels qu'ils apparaissent. Ils ne suivent simplement plus de style.
- **L'enregistrer dans un fichier.** Un style de liste est conservé dans un fichier `.docx` comme style de numérotation, et dans un fichier `.odt` comme style de liste. Il redevient un style de liste lorsque vous rouvrez le fichier. Un fichier peut contenir jusqu'à 1 000 styles de liste ; les autres sont utilisés comme listes simples.

Un niveau peut toujours être lié à un style de paragraphe, comme dans toute liste à plusieurs niveaux. Le style de paragraphe est alors numéroté par le style de liste, et **Modifier le style de liste** affiche ce lien afin que vous puissiez le changer.

Si la boîte n'a aucune liste à laquelle appliquer le style (par exemple, si le texte sélectionné est verrouillé), aucun style de liste n'est enregistré, et un message l'indique.

## Modifier l'apparence des numéros ou des puces

Vous pouvez donner aux numéros ou aux puces d'une liste leur propre police, taille, couleur, gras, italique ou soulignement, sans modifier le texte qui les accompagne.

1. Cliquez sur un numéro ou une puce de la liste. Ou placez le point d'insertion dans un élément et appuyez sur **Alt+Maj+N** (**Sélectionner les numéros**, également disponible dans le menu contextuel sous **Puces et numérotation**). Les numéros de ce niveau de la liste apparaissent sélectionnés, et la barre d'état l'indique.
2. Choisissez ce que vous voulez : une police ou une taille dans l'onglet **Accueil**, **Gras**, **Italique**, **Souligné**, une couleur, ou la zone **Police** (**Ctrl+D**), qui affiche alors la police propre aux numéros.
3. Appuyez sur **Échap**, cliquez dans le texte ou déplacez le point d'insertion pour revenir au texte.

La modification s'applique à tous les numéros ou puces de ce niveau dans cette liste, et chaque choix est une seule étape : un seul **Annuler** la rétablit. Toute autre commande, ainsi que la saisie, **Supprimer**, **Coller** et **Couper**, commencent par désélectionner les numéros, puis agissent sur le texte comme d'habitude. Cela fonctionne de la même façon pour une liste dans le texte, dans une cellule de tableau, dans un en-tête ou un pied de page en cours de modification, et dans une note de bas de page ou de fin en cours de modification. L'apparence est conservée dans les fichiers `.docx` et `.odt`. Un fichier `.rtf` ne la conserve pas et affiche les numéros dans l'apparence du texte.

## Voir aussi

- [Modifier l'apparence du texte](font)
- [Copier une apparence avec Reproduire la mise en forme](format-painter)
- [Utiliser JeffWrite au clavier](keyboard)
