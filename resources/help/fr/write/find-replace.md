# Rechercher et remplacer des mots
<!-- keywords: recherche avancée, son proche, phonétique, soundex, formes du mot, toutes les formes d'un mot, ignorer la ponctuation, ignorer les espaces, spécial, marque de paragraphe, tabulation, rechercher par mise en forme, mise en forme, gras, police, style, caractères génériques, caractère générique, motif, expression régulière, groupes, nombre d'occurrences, surligner toutes les occurrences, remplacer, tout remplacer, rechercher, chercher, changer des mots, respecter la casse, mots entiers, rechercher suivant, ctrl+f, ctrl+h, modification, volet, texte masqué, annuler -->

Utilisez Rechercher pour aller directement aux mots de votre document, et Remplacer pour les modifier. Les deux fonctions fonctionnent dans un même volet, à droite de la fenêtre.

## Rechercher des mots

1. Appuyez sur **Ctrl+F**, ou cliquez sur **Accueil > Modification > Rechercher**. Le volet **Rechercher et remplacer** s'ouvre, avec le curseur dans la zone **Rechercher**.
2. Tapez les mots recherchés, puis appuyez sur **Entrée**, ou cliquez sur **Rechercher suivant**.

JeffWrite part de l'endroit où se trouve votre curseur. Il sélectionne le prochain endroit où il trouve vos mots et fait défiler les pages pour que vous puissiez le voir. Cet endroit s'appelle une **occurrence**. Cliquez de nouveau sur **Rechercher suivant** pour passer à l'occurrence suivante. Après la dernière, la recherche reprend au début du document.

Pendant la frappe, le volet compte les occurrences, par exemple « 9 occurrences », et chacune reçoit une bande jaune sur les pages. Les bandes apparaissent aussi dans les cellules de tableau, les en-têtes, les pieds de page et les notes de bas de page. Après **Rechercher suivant**, le volet indique laquelle est sélectionnée, par exemple « Occurrence 2 sur 4 ». Le nombre et les bandes changent lorsque vous cliquez sur **Respecter la casse** ou **Mots entiers uniquement**, ou lorsque vous modifiez le texte. Les bandes restent affichées sur les pages lorsque vous fermez le volet, et lorsque vous cliquez sur **Mode Lecture**, afin que vous puissiez lire avec toutes les occurrences visibles. Rien ne change dans le document, et les bandes ne sont jamais imprimées ni enregistrées. Elles disparaissent lorsque vous modifiez le document, lorsque vous rouvrez le volet, ou lorsque vous cliquez sur **Accueil > Modification > Effacer les surlignages de recherche**.

## Rechercher avec des caractères génériques

Cochez **Utiliser les caractères génériques** pour rechercher un motif, et pas seulement des mots. Un **caractère générique** est un signe qui remplace d'autres lettres. Voici les signes disponibles :

- **?** remplace une lettre quelconque. **c?t** trouve « cat » et « cot ».
- **\*** remplace une suite quelconque de lettres. **c\*t** trouve « cat » et « chat ».
- **<** marque le début d'un mot, et **>** la fin d'un mot. **<the>** trouve « the », mais pas « other ».
- **[abc]** désigne une seule de ces lettres, **[a-c]** une lettre de a à c, et **[!abc]** une lettre qui n'est aucune de celles-là.
- **{2}** répète deux fois la lettre qui précède. **{1,3}** la répète de une à trois fois.
- **@** désigne une ou plusieurs occurrences de la lettre qui précède.
- **\\** placé devant un signe recherche le signe lui-même. **\\?** trouve un point d'interrogation.
- **^p** est une marque de paragraphe, **^t** une tabulation, **^#** un chiffre, **^$** une lettre, et **^w** un espace blanc.

Placez une partie du motif entre **( )** pour former un **groupe**. Dans **Remplacer par**, **\1** désigne le premier groupe, **\2** le deuxième, et ainsi de suite jusqu'à **\9**. **^&** désigne tout ce qui a été trouvé. Par exemple, recherchez **(<[A-Z]@>), (<[A-Z]@>)** et remplacez par **\2 \1** pour transformer « Dupont, Jean » en « Jean Dupont ». **Mots entiers uniquement** est grisé lorsque les caractères génériques sont activés, car **<** et **>** remplissent ce rôle.

Si le motif comporte une erreur, le volet indique laquelle.

Si vos mots ne figurent pas dans le document, le volet le signale, et rien ne bouge.

Vous pouvez continuer à travailler dans le document pendant que le volet est ouvert. Cliquez sur la page pour taper. Cliquez sur la croix **X** en haut du volet pour le fermer.

## Rechercher avec des expressions régulières

Cochez **Utiliser les expressions régulières** pour des motifs plus élaborés que les caractères génériques. Une **expression régulière** est un court motif composé de lettres et de signes. Elle s'active à la place de **Utiliser les caractères génériques** : une seule des deux options peut être active. Voici les signes les plus courants :

- **.** désigne un caractère quelconque, **\d** un chiffre, **\w** une lettre, un chiffre ou un tiret bas, et **\s** un espace ou une tabulation. **[a-c]** désigne une lettre de a à c, et **[^abc]** un caractère qui n'est aucun de ceux-là.
- **^** marque le début d'un paragraphe, **$** la fin, et **\b** la limite d'un mot. **\bchat\b** trouve « chat », mais pas « chaton ».
- **\*** signifie zéro ou plusieurs fois ce qui précède, **+** une ou plusieurs fois, et **?** zéro ou une fois. **{2}** signifie exactement deux fois, et **{2,5}** de deux à cinq fois ; le nombre de répétitions peut aller jusqu'à 200. Ajoutez **?** après une répétition, comme dans **.+?**, pour trouver la plus courte suite possible.
- **|** signifie « ou » : **chat|chien** trouve l'un ou l'autre mot.
- **( )** forme un **groupe**. Utilisez **(?: )** pour un groupe dont vous n'avez pas besoin dans **Remplacer par**.
- **\\** placé devant un signe recherche le signe lui-même : **\.** trouve un point. **\t** est une tabulation.

**Respecter la casse** fonctionne comme pour les mots. Les lettres accentuées et les lettres d'autres alphabets sont traitées comme des lettres.

Un motif est recherché paragraphe par paragraphe, de sorte que **^** et **$** désignent le début et la fin de chaque paragraphe. Pour rechercher au-delà de la fin d'un paragraphe, placez **\n** (une marque de paragraphe) dans le motif : **accueil\.\nLee** trouve « accueil. » à la fin d'un paragraphe et « Lee » au début du suivant.

Dans **Remplacer par**, **$1** ou **\1** désigne le premier groupe, **$2** ou **\2** le deuxième, et ainsi de suite jusqu'à neuf groupes. **$0** ou **\0** désigne tout ce qui a été trouvé. **$$** est un signe dollar, **\\** une barre oblique inverse, et **\t** une tabulation. Par exemple, recherchez **(\w+), (\w+)** et remplacez par **$2 $1** pour transformer « Dupont, Jean » en « Jean Dupont ».

**Tout remplacer** modifie toutes les occurrences du texte, des en-têtes, des pieds de page, des notes et des zones de texte en une seule étape, de sorte qu'un seul **Annuler** les rétablit toutes. Lorsque le **Suivi des modifications** est activé, chaque modification est suivie, comme pour les mots. Le texte masqué n'est pas modifié.

Si le motif comporte une erreur, le volet indique à proximité de quel caractère. Un motif peut ne correspondre à aucun caractère, comme **^** (le début d'un paragraphe) ou **$** (la fin) : **Remplacer par** insère alors ses mots à cet endroit. Ainsi, **^** avec **> ** ajoute ces signes au début de chaque paragraphe. Un motif qui prendrait beaucoup trop de temps sur votre texte, comme **(a+)+$** sur une longue ligne de a, est arrêté par JeffWrite, qui le signale ; rien n'est modifié. Une recherche longue affiche une boîte **Recherche en cours** avec un bouton **Annuler** ; si vous annulez, votre document reste tel quel, et vous ne pouvez pas taper dans le document tant que la recherche n'est pas terminée. Les motifs qui regardent vers l'avant ou vers l'arrière sans consommer ce qu'ils vérifient, comme **x(?=\d)**, ainsi que les motifs en mode étendu, comme **(?x)**, ne sont pas pris en charge ; JeffWrite le signale. Un paragraphe très long est recherché par parties, et chaque occurrence est celle qu'une recherche sur l'ensemble du paragraphe trouverait. Un motif qui correspond à une portion très longue d'un paragraphe très long (plusieurs dizaines de milliers de caractères) peut être interrompu avec le message « travail trop important », et une occurrence de plus de 200 000 caractères n'est pas remplacée : JeffWrite s'arrête, le signale, et ne modifie rien.

## Recherche avancée

Ces options se trouvent dans le volet, sous **Utiliser les expressions régulières**. Chacune modifie la façon dont JeffWrite lit les mots de la zone **Rechercher**.

- **Son proche** trouve les mots qui se prononcent comme le vôtre. Il attribue à chaque mot un code tiré de ses sons, et trouve les mots ayant le même code. Tapez **Martin**, et il trouve aussi « Martyn ».
- **Toutes les formes du mot** trouve toutes les formes d'un mot. Tapez **courir**, et il trouve « cours », « courons » et « couru ». Cette option agit sur des mots entiers. Si vous tapez deux mots, comme **grand chien**, il les trouve côte à côte, sous toutes leurs formes.
- **Ignorer la ponctuation** ignore les signes, comme les tirets et les points, placés entre les lettres. Tapez **courriel**, et il trouve aussi « cour-riel ».
- **Ignorer les espaces** ignore les espaces et les tabulations placés entre les lettres. Tapez **cour riel**, et il trouve « courriel ».

Une seule des options **Son proche**, **Toutes les formes du mot**, **Utiliser les caractères génériques** et **Utiliser les expressions régulières** peut être active à la fois. **Son proche** et **Toutes les formes du mot** trouvent toujours des mots entiers : **Mots entiers uniquement** et **Respecter la casse** sont donc grisés.

### Spécial

Cliquez sur **Spécial** pour insérer un code dans **Rechercher** : **Marque de paragraphe** (^p), **Caractère de tabulation** (^t), **Tout chiffre** (^#), **Toute lettre** (^$), **Espace blanc** (^w), **Saut de section** (^b), **Champ** (^d), **Appel de note de bas de page** (^f), **Appel de note de fin** (^e), ou **Caractère circonflexe** (^^). Ces codes fonctionnent sans **Utiliser les caractères génériques**. Un **saut de section** est la marque qui termine une section. Un **champ** est un élément de texte que le programme calcule, comme un numéro de page ou une date ; **^d** trouve le début de chacun d'eux. Les appels de note sont les petits chiffres du texte qui renvoient à une note de bas de page ou à une note de fin. Ces quatre marques sont trouvées, mais **Remplacer** et **Tout remplacer** ne les modifient pas, car changer l'une d'elles ferait perdre ce qu'elle représente. Les autres signes de la liste, comme **?** et **\***, sont alors de simples caractères.

### Mise en forme

Cliquez sur **Mise en forme** pour ne rechercher que le texte ayant un certain aspect : **Gras**, **Italique**, **Souligné**, **Barré**, **Surligné**, une **Police**, ou un **Style** de paragraphe. Le volet affiche sous les boutons les aspects que vous avez choisis. Choisissez **Aucune mise en forme** pour les effacer.

Vous pouvez laisser **Rechercher** vide. Chaque portion de texte ayant cet aspect devient alors une occurrence. Si des mots figurent dans **Rechercher**, seuls ceux qui ont cet aspect sont trouvés. **Tout remplacer** ne modifie que ces mots.

## Affiner la recherche

- **Respecter la casse** ne trouve que les mots ayant les mêmes majuscules. Lorsqu'elle est active, « Plan » ne trouve pas « plan ».
- **Mots entiers uniquement** ignore les mots plus longs qui contiennent les vôtres. Lorsqu'elle est active, « plan » ne trouve pas « planète ».
- **Sens** détermine la direction de **Rechercher suivant** à partir du curseur. **Bas** va jusqu'à la fin du document, et **Haut** jusqu'au début. Chaque sens s'arrête à cette extrémité et l'indique. **Tous** poursuit la recherche jusqu'à l'autre extrémité et correspond au choix habituel. **Tout remplacer** modifie toujours l'ensemble du document.

## Remplacer des mots

1. Appuyez sur **Ctrl+H**, ou cliquez sur **Accueil > Modification > Remplacer**. Le curseur passe dans la zone **Remplacer par**.
2. Tapez les nouveaux mots dans **Remplacer par**. Pour supprimer les mots trouvés, laissez cette zone vide.
3. Tapez les anciens mots dans **Rechercher**.
4. Cliquez sur **Remplacer** pour voir la première occurrence. Cliquez de nouveau sur **Remplacer** pour la modifier. JeffWrite passe alors à l'occurrence suivante. Chaque modification constitue une étape, de sorte que **Annuler** (Ctrl+Z) les retire une à une.
5. Cliquez sur **Tout remplacer** pour modifier toutes les occurrences en une fois. Le volet indique combien ont été modifiées. **Tout remplacer** modifie aussi les mots des zones de texte et des formes, et constitue une seule étape : un seul **Annuler** rétablit tous les mots. Lorsque **Suivi des modifications** est activé, chaque remplacement est enregistré comme une modification suivie, dans le texte comme dans les zones. Une zone trop grande pour être modifiée est comptée dans le message. **Tout remplacer** modifie aussi les zones de texte des en-têtes et des pieds de page, mais pas les formes groupées, les zones liées entre elles, ni les mots d'un tableau placé dans une zone. **Rechercher suivant**, **Rechercher précédent** (une recherche vers **Haut**) et **Remplacer** s'arrêtent aussi à une occurrence située dans une zone de texte ou une forme : la page défile jusqu'à elle, la zone s'ouvre pour la saisie, et les mots sont sélectionnés. La recherche parcourt d'abord le texte, puis chaque en-tête, chaque pied de page et chaque note (les zones propres à un en-tête ou à un pied de page viennent juste après ses mots, et la zone est alors sélectionnée sur la page, car ses mots ne peuvent pas être ouverts pour la saisie à cet endroit), puis les zones dans l'ordre où elles figurent dans le texte. Le nombre affiché dans le volet inclut ces zones. Les mots que vous tapez dans une zone ouverte sont trouvés immédiatement. Les formes groupées, les zones liées entre elles et les mots d'un tableau placé dans une zone ne sont pas recherchés, et le volet l'indique sous le compte. Un document ouvert en lecture seule sélectionne la zone sans l'ouvrir, et **Remplacer** et **Tout remplacer** indiquent pourquoi rien n'a été modifié. Au plus 5 000 zones sont recherchées, et le volet l'indique lorsqu'il y en a davantage.

Les nouveaux mots prennent la forme de la première lettre des mots qu'ils remplacent. Si vous remplacez un mot en gras, le nouveau mot est en gras.

Par exemple, pour remplacer « couleur » par « coloris » partout : tapez **couleur** dans **Rechercher**, tapez **coloris** dans **Remplacer par**, puis cliquez sur **Tout remplacer**.

## Ce que la recherche examine

- Elle examine le texte du document, y compris celui des tableaux. Un signet placé au milieu de certains mots, que contiennent certains fichiers, n'empêche pas de les trouver. **Remplacer** et **Tout remplacer** conservent le signet.
- **Rechercher suivant** examine d'abord le texte. Il passe ensuite aux en-têtes, puis aux pieds de page, puis aux notes de bas de page, et revient enfin au début du texte. Lorsqu'une occurrence se trouve dans l'un d'eux, JeffWrite l'ouvre pour la modifier et sélectionne l'occurrence. Le volet indique où elle se trouve, par exemple « Trouvé dans l'en-tête de la page 3 ». **Remplacer** remplace l'occurrence sélectionnée, dans le texte ou dans un en-tête, un pied de page ou une note. **Tout remplacer** modifie toutes les occurrences de tous ces emplacements, et un seul **Annuler** les rétablit toutes. Les notes de fin font partie du texte et sont donc recherchées avec lui. Voir [En-têtes et pieds de page](headers-footers).
- Il ignore le texte défini comme **Masqué**, car ce texte n'est pas affiché. Voir [Modifier l'apparence du texte](font).

## Voir aussi

- [Modifier l'apparence du texte](font)
- [Utiliser JeffWrite au clavier](keyboard)
