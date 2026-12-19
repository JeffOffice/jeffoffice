# Ouvrir et enregistrer des présentations
<!-- keywords: macros, macro-enabled, pptm, potm, ppsm, ouvrir, enregistrer, enregistrer sous, otp, omis, fermer, nouveau, fichiers récents, épinglé, types de fichiers, pptx, potx, ppsx, ppt, odp, modèle, diaporama, renommer, Ctrl+S, sauvegarde, formats de fichiers, anciens fichiers, document OpenDocument, conservé, non affiché, polices, intégrer les polices, polices intégrées, police manquante, enregistrer une copie, lecture seule, ouvrir en lecture seule, ouvrir comme copie, nouvelle fenêtre, copie de sauvegarde, mes modèles, enregistrer comme modèle, réparer, ouvrir et réparer, endommagé -->

JeffDeck enregistre votre travail dans des fichiers .pptx et dans des fichiers .odp, et ouvre plusieurs types de fichiers de présentation.

## Créer une présentation

Appuyez sur Ctrl+N. Une nouvelle fenêtre s'ouvre avec une présentation vierge. Vous pouvez aussi cliquer sur **Fichier > Nouveau**, puis sur **Présentation vierge**. Si la fenêtre où vous vous trouvez contient une présentation neuve que personne n'a modifiée, la présentation vierge la remplace. Sinon, elle s'ouvre dans une fenêtre distincte.

## Enregistrer

Appuyez sur Ctrl+S, ou cliquez sur **Fichier > Enregistrer**. La première fois, JeffDeck demande un nom et un emplacement. Ensuite, Enregistrer remplace le fichier par votre dernière version. Un message en bas indique « Enregistré » et le nom du fichier.

Une étoile (*) après le nom dans la barre de titre signale des modifications non enregistrées. Enregistrez souvent. Si JeffDeck s'arrête brusquement, consultez [Récupérer un travail non enregistré](recover).

Si un message indique que certains objets « ne peuvent pas encore être enregistrés dans ce type de fichier », le fichier est enregistré, mais JeffDeck ne sait pas écrire ces objets. Conservez aussi le fichier d'origine. Lorsque vous enregistrez un fichier .odp, le message indique ce que ce type de fichier ne peut pas contenir. La section « Enregistrer au format .odp » ci-dessous précise ce qu'il ne peut pas contenir.

## Enregistrer sous un nouveau nom ou un autre type

Cliquez sur **Fichier > Enregistrer sous**, ou appuyez sur F12. Saisissez un nom, choisissez le type, puis cliquez sur **Enregistrer**. Les choix sont les suivants :

- **Présentation (*.pptx)** est le choix habituel.
- **Modèle (*.potx)** enregistre les diapositives comme modèle pour créer de nouvelles présentations.
- **Diaporama (*.ppsx)** enregistre une présentation destinée à être lue en diaporama.
- **Présentation avec macros (*.pptm)**, **Modèle avec macros (*.potm)** et **Diaporama avec macros (*.ppsm)** correspondent aux mêmes trois types, pour une présentation qui contient des **macros**. Une macro est un petit programme qui accompagne un fichier. JeffDeck n'exécute jamais les macros, et il ne les lit ni ne les affiche jamais. Si vous ouvrez un de ces fichiers et que vous l'enregistrez dans le même type, les macros sont conservées telles quelles. Si vous l'enregistrez en .pptx, .potx ou .ppsx, les macros sont omises, et JeffDeck vous le signale. Une présentation sans macros peut aussi être enregistrée dans ces types, mais elle n'a alors aucune macro à conserver. Si les macros d'un fichier sont trop volumineuses pour être conservées (plus de 32 Mo dans une partie, ou 64 Mo au total), JeffDeck les omet et vous le signale à l'ouverture.
- **Présentation OpenDocument (*.odp)** enregistre les diapositives dans le format de fichier qu'utilisent de nombreux logiciels libres.
- **Modèle de présentation OpenDocument (*.otp)** est la forme modèle de ce format.

Si vous ne saisissez pas d'extension, JeffDeck ajoute celle qui correspond au type choisi. Après un enregistrement, la barre de titre affiche le nouveau nom, et vous continuez à travailler dans le nouveau fichier.

Une présentation ouverte à partir d'un modèle est enregistrée comme une nouvelle présentation : **Enregistrer** demande alors un nom, afin que le modèle reste inchangé. Il en va de même pour une présentation ouverte à partir d'un ancien fichier .ppt, .pps ou .pot. Une présentation ouverte à partir d'un fichier .odp est enregistrée de nouveau en .odp, dans le même fichier.

## Enregistrer une copie

Cliquez sur **Fichier > Enregistrer une copie**, puis choisissez un nom. JeffDeck écrit la présentation dans ce fichier, et vous continuez à travailler dans celle que vous aviez ouverte. Son nom et ses modifications non enregistrées restent inchangés.

## Conserver une copie de sauvegarde

Cliquez sur **Fichier > Options**, puis, dans l'onglet **Général**, activez **Toujours créer une copie de sauvegarde**. À chaque enregistrement, JeffDeck copie d'abord l'ancien fichier dans un fichier nommé « Sauvegarde de » suivi de son nom, dans le même dossier. Si la copie ne peut pas être créée, l'application demande s'il faut enregistrer sans elle. La réponse par défaut est Non, sauf si vous répondez Oui, et le fichier reste alors inchangé.

## Enregistrer comme modèle

Un modèle est une présentation que vous utilisez comme point de départ. Cliquez sur **Fichier > Enregistrer comme modèle**, puis saisissez un nom. Le modèle (un fichier **.potx**) est placé dans **Mes modèles**, et votre présentation n'est pas modifiée. Pour créer une présentation à partir de ce modèle, cliquez sur **Fichier > Nouveau**, puis sur le modèle sous **Mes modèles**. La nouvelle présentation n'a pas encore de fichier propre, si bien que le modèle reste inchangé. Pour retirer un modèle de la liste, faites un clic droit dessus et choisissez **Supprimer de Mes modèles**.

## Ouvrir

Appuyez sur Ctrl+O pour choisir tout de suite un fichier. Vous pouvez aussi cliquer sur **Fichier > Ouvrir**, puis sur **Parcourir**, ou sur un nom sous **Épinglé** ou **Présentations récentes**.

Le fichier s'ouvre dans cette fenêtre si elle contient une présentation neuve que personne n'a modifiée. Sinon, il s'ouvre dans une fenêtre distincte.

Faites un clic droit sur un nom de la liste pour **Épingler à la liste** (il reste en haut), **Désépingler de la liste**, ou **Supprimer de la liste**. Un nom affiché en gris signifie que JeffDeck ne trouve plus ce fichier.

## Autres façons d'ouvrir un fichier

Sur la page **Ouvrir**, cliquez sur **Autres façons d'ouvrir**. Vous pouvez aussi faire un clic droit sur un nom de la liste des récents.

- **Ouvrir en lecture seule** ouvre la présentation uniquement pour la lire. Vous pouvez la consulter, parcourir les diapositives et copier, mais vous ne pouvez rien modifier. La barre de titre indique « Lecture seule ». Si vous appuyez sur **Enregistrer**, JeffDeck demande un nouveau nom, afin que le fichier ouvert reste inchangé.
- **La barre en haut d'un fichier ouvert en lecture seule** indique la raison, en une phrase, ainsi que la marche à suivre. Elle commence par **Lecture seule** et comporte un bouton **Enregistrer une copie**. La phrase est l'une des suivantes :
  - « Vous avez ouvert ce fichier avec Ouvrir en lecture seule. Pour le modifier, utilisez Enregistrer une copie. »
  - « Ce fichier provient d'Internet ou d'un autre ordinateur. Si vous lui faites confiance, choisissez Activer la modification. » La barre comporte aussi un bouton **Activer la modification**.
  - « L'auteur a marqué ce fichier comme final. Pour le modifier, allez dans Fichier, Informations, puis choisissez Marquer comme final. »
  - « Ce fichier est configuré pour toujours s'ouvrir en lecture seule. Pour le modifier, allez dans Fichier, Informations, puis choisissez Toujours ouvrir en lecture seule. »
  - « Ce fichier ne peut pas être modifié ici. Pour le modifier, utilisez Enregistrer une copie. »
- **Ouvrir comme copie** ouvre les diapositives comme une nouvelle présentation sans fichier propre. **Enregistrer** demande alors où la placer.
- **Ouvrir dans une nouvelle fenêtre** ouvre le fichier dans une fenêtre distincte, même si la fenêtre active est vide.
- **Ouvrir et réparer** sert pour un fichier .pptx ou .ppt endommagé, par exemple un fichier tronqué lors d'une copie. JeffDeck récupère le maximum : il lit chaque partie qu'il peut lire, conserve une partie interrompue jusqu'à l'endroit où elle s'arrête, et omet une partie qu'il ne peut pas lire. Pour un ancien fichier .ppt, il retrouve les diapositives d'après leur contenu lorsque les listes qui indiquent où elles sont rangées sont endommagées ou perdues. Lorsque les listes qui indiquent comment les éléments du fichier s'enchaînent sont endommagées, le programme prend chaque élément en le faisant suivre de celui qui le précède, et affiche ce qu'il y trouve. Cet élément peut appartenir à une copie plus ancienne de la présentation ou à une autre partie du fichier ; le message indique donc la diapositive où il commence et vous invite à le comparer avec une sauvegarde, si vous en avez une. Si l'estimation intervient avant la première diapositive, le message indique que la présentation entière a été reconstituée. Si des images n'ont pas pu être entièrement récupérées, le message le signale. Si la liste qui donne l'ordre des diapositives est perdue, les diapositives apparaissent dans l'ordre où elles ont été stockées, qui n'est peut-être pas celui d'origine. Un fichier protégé par un mot de passe ne peut pas être réparé. Les diapositives réparées s'ouvrent comme une copie nommée « Réparé » suivi du nom, et un message indique les opérations effectuées. Le fichier endommagé n'est pas modifié.

## Fichiers protégés par un mot de passe

Un fichier .pptx ou .odp qui demande un mot de passe s'ouvre normalement : JeffDeck demande le mot de passe, et vous pouvez réessayer s'il est incorrect, ou cliquer sur **Annuler**. Le fichier reste protégé lorsque vous l'enregistrez. Pour modifier ou supprimer le mot de passe, utilisez **Fichier > Informations > Chiffrer avec un mot de passe** (voir L'écran Fichier). Une copie enregistrée au format .odp conserve elle aussi le mot de passe.

## Polices dans le fichier

Une police est la forme des caractères. Tous les ordinateurs n'ont pas toutes les polices. Si un ordinateur ne possède pas une police utilisée par vos diapositives, il dessine les caractères avec une autre police. Les diapositives peuvent alors avoir un aspect différent.

JeffDeck peut intégrer dans le fichier les polices utilisées par vos diapositives. Les diapositives ont alors le même aspect sur tous les ordinateurs. C'est ce qu'on appelle l'incorporation. JeffDeck le fait à chaque enregistrement. Pour le désactiver, cliquez sur **Fichier > Options**, ouvrez l'onglet **Enregistrer**, et décochez **Incorporer les polices dans le fichier**.

- JeffDeck n'intègre que les polices livrées avec lui, comme Fraunces, Lato et Open Sans, que les autres ordinateurs n'ont pas. Il n'intègre jamais une police présente sur tous les ordinateurs, comme Calibri ou Arial. Il omet une police dont la licence interdit la copie dans un fichier.
- JeffDeck intègre chaque style utilisé par les diapositives : normal, gras, italique et gras italique. Si les diapositives n'utilisent que le style normal, seul celui-ci est intégré.
- JeffDeck intègre tous les caractères de chaque police, et non seulement ceux que vous avez utilisés. Ainsi, une personne qui ouvre le fichier peut tout de même modifier les textes.
- Le fichier grossit. Chaque style d'une police ajoute environ 40 à 700 Ko (un Ko correspond à mille octets). Le fichier est compressé à l'enregistrement, si bien qu'il grossit d'environ la moitié de cette valeur.

Lorsque vous ouvrez un fichier qui contient des polices intégrées, JeffDeck les utilise pendant que la présentation est ouverte. Les diapositives ont alors l'aspect qu'elles avaient à leur création. JeffDeck n'installe pas ces polices sur votre ordinateur et ne les copie nulle part. Elles n'appartiennent qu'à cette présentation : elles n'apparaissent pas dans vos listes de polices, et aucune autre présentation ne les utilise. Elles disparaissent à la fermeture de la présentation. Si votre ordinateur possède déjà une police, JeffDeck utilise votre propre copie.

JeffDeck lit les polices des fichiers .pptx créés par d'autres logiciels de présentation, même lorsque ceux-ci les ont compressées. Il lit aussi les polices des fichiers .odp.

Un fichier peut contenir une police que JeffDeck ne possède pas. À l'enregistrement, JeffDeck réintègre cette police dans le fichier, tant que les diapositives l'utilisent encore. Il le fait que l'option **Incorporer les polices dans le fichier** soit activée ou non. Si une police du fichier est endommagée ou ne peut pas être lue, le message affiché à l'ouverture du fichier l'indique.

## Types de fichiers que JeffDeck lit

- **.pptx, .potx et .ppsx** sont un même format sous trois formes : présentation, modèle et diaporama. JeffDeck lit et écrit les trois.
- **.ppt, .pps et .pot** sont l'ancien format. JeffDeck les lit, mais ne peut pas les écrire : **Enregistrer** demande donc un nouveau nom et enregistre un .pptx (un .ppsx pour un .pps). Il n'écrase jamais l'original. Un ancien fichier peut contenir des animations, des sons, des vidéos, des graphiques et d'autres objets incorporés que JeffDeck ne lit pas encore. Lorsque vous en ouvrez un qui en contient, JeffDeck indique les types trouvés, afin que vous sachiez ce que les diapositives montreront sans eux.
- **.odp et .otp** sont des présentations OpenDocument et leurs modèles. JeffDeck lit et écrit les deux. Un .odp ouvert ici est enregistré en .odp. Un .otp est un modèle : **Enregistrer** demande donc un nouveau nom et propose un .odp.

Si une partie du fichier ne peut pas être lue, JeffDeck ouvre le reste et indique ce qu'il a laissé de côté. Si le fichier entier ne peut pas être lu, il indique la raison.

## Enregistrer au format .odp

Un fichier .odp s'ouvre dans un autre logiciel de présentation avec vos diapositives, vos masques, vos images, vos notes et vos commentaires, ainsi que l'aspect affiché par JeffDeck. Il contient les animations, les transitions entre diapositives, les diaporamas personnalisés et les réglages du diaporama. La police de chaque mot est enregistrée par son nom : un ordinateur qui ne possède pas cette police affiche donc une autre police.

Lorsque vous ouvrez un fichier .odp enregistré par JeffDeck, les commentaires avec leurs réponses reviennent, de même que les animations d'un type standard (effets d'entrée, de sortie et d'accentuation, avec leur début, leur délai, leur durée, leurs valeurs et leur masquage après l'effet), les effets personnalisés qui ne sont pas d'un type standard (conservés avec leur minutage afin de se jouer à l'identique), les sons joués par les effets, les animations par mot ou par lettre, les trajectoires (une trajectoire tracée est conservée à quatre décimales près sur la diapositive, et une trajectoire qui tourne ou grandit est conservée aussi), les effets déclenchés par le clic sur un objet, les effets sur des paragraphes isolés, les diaporamas personnalisés, ainsi que la manière dont le diaporama se déroule : présentation par un présentateur, dans une fenêtre ou sur une borne, en boucle, animations et minutages activés ou non, couleurs du stylet et du pointeur laser, choix de la narration et des barres de défilement, première diapositive à afficher et diaporama personnalisé à lire. Quelques éléments ne reviennent pas, et JeffDeck les signale lors de l'enregistrement : les effets qui modifient une couleur, la dernière diapositive d'une plage, et la marque « terminé » d'un commentaire. Lorsque vous ouvrez un fichier d'un autre logiciel, JeffDeck conserve les animations qu'il sait reproduire, et le message affiché après l'ouverture indique celles qu'il a omises.

Un fichier .odp ne peut pas contenir certains éléments. JeffDeck les énumère après l'enregistrement, dans le message en bas de la fenêtre :

- **Les graphiques, diagrammes et équations** sont enregistrés sous forme d'images. Vous pouvez les voir, mais vous ne pouvez pas modifier leurs valeurs ni leurs éléments dans le fichier .odp.
- **Les sections** ne sont pas enregistrées.
- **Les biseaux et les ombres intérieures** sont omis, de même que les lueurs et les reflets sur le texte. Une ombre sur le texte est conservée. Un reflet sur une forme, un trait à dégradé, un trait de deux ou trois traits parallèles et la taille d'une ombre sont conservés d'une façon que seul JeffDeck lit. Un autre logiciel affiche la forme sans reflet, le trait dans sa première couleur, en un seul trait, et l'ombre à la taille de l'objet.
- **Les effets d'animation** qui modifient une couleur sont omis. La couleur vers laquelle un objet s'estompe après son effet est omise aussi : l'effet reste, et l'objet garde sa propre couleur. Un clic sur une vidéo, pour la mettre en pause ou la relancer, est conservé. Il en va de même pour les sons joués par les effets et pour le texte animé par mot ou par lettre.
- **Une vidéo ou un son lié** depuis un autre fichier, et non intégré à la présentation, conserve son adresse et son image dans le fichier .odp. Un autre logiciel de présentation le lit s'il retrouve le fichier. Les vidéos et les sons intégrés à la présentation sont conservés dans le fichier .odp et se lisent.

Conservez aussi votre fichier .pptx si vous avez besoin de ces éléments.

## Ce qui est conservé mais non affiché

Certaines parties d'un fichier sont des éléments que JeffDeck ne peut pas encore afficher ni modifier. Il les conserve avec leurs diapositives et les réécrit à l'enregistrement, afin qu'ils ne soient pas perdus. Il s'agit notamment des animations, qui se jouent pendant le diaporama, des vidéos et des sons, qui ne se lisent pas encore, et d'un effet de transition pour lequel JeffDeck n'a pas de forme, lequel se joue comme un fondu. Les graphiques et diagrammes s'affichent tels qu'ils ont été enregistrés. Voir [Bienvenue dans JeffDeck](start).

## Voir aussi

- [Récupérer un travail non enregistré](recover)
- [L'écran Fichier](file-screen)
- [Réutiliser des diapositives d'une autre présentation](reuse)
- [Impression, PDF et images des diapositives](printing)
