# Ouvrir et enregistrer des compositions
<!-- keywords: ouvrir, enregistrer, enregistrer sous, enregistrer une copie, fermer, fichiers récents, épinglé, types de fichiers, jpub, renommer, sauvegarde, propriétés, informations, marquer comme final, inspecter, historique des versions, nouveau nom, copie, Ctrl+S, lecture seule, ouvrir en lecture seule, ouvrir une copie, nouvelle fenêtre, mes modèles, enregistrer comme modèle, réparer, ouvrir et réparer, endommagé, vérifier la compatibilité, enregistrer quand même, ne plus demander -->

JeffPub enregistre votre travail dans des fichiers .jpub. Il ouvre et enregistre aussi des fichiers .pub. Voir [Travailler avec les fichiers .pub](pub-files).

## Enregistrer

Appuyez sur Ctrl+S, cliquez sur le bouton **Enregistrer** dans la barre d'outils rapide, ou cliquez sur **Fichier > Enregistrer**. La première fois, JeffPub demande un nom et un emplacement. Ensuite, Enregistrer remplace le fichier par la version la plus récente de votre travail.

Une étoile (*) après le nom dans la barre de titre indique que vous avez des modifications non enregistrées. Enregistrez souvent. Si JeffPub s'arrête brusquement, voir [Récupérer un travail non enregistré](recover).

Pour conserver la dernière copie enregistrée d'un fichier, activez **Toujours créer une copie de sauvegarde**. À chaque enregistrement, JeffPub copie d'abord l'ancien fichier dans un fichier nommé « Sauvegarde de » suivi du nom du fichier, dans le même dossier. Si la copie ne peut pas être créée, l'application demande s'il faut enregistrer sans cette copie. La réponse par défaut est Non, sauf si vous répondez Oui, et le fichier reste alors inchangé. Cette option se trouve dans **Fichier > Options**, sous l'onglet **Général**. Toutes les applications JeffOffice la proposent.

## Enregistrer sous un nouveau nom

Cliquez sur **Fichier > Enregistrer sous**, ou appuyez sur F12. Tapez un nom, choisissez **Type** (ou **Enregistrer au format**), puis cliquez sur **Enregistrer**. Les choix sont :

- **Composition JeffPub (*.jpub)** est le choix habituel.
- **Fichiers de composition .pub (*.pub)** crée un fichier .pub.
- **PDF (*.pdf)** crée un PDF et laisse votre composition telle quelle.
- **Modèle JeffPub (*.jpub)** ajoute la composition à **Mes modèles**.

Un modèle de **Mes modèles** s'ouvre comme une nouvelle composition qui n'a pas encore de fichier. **Enregistrer** demande un nom, si bien que le modèle reste inchangé. Pour modifier un modèle, ouvrez-le, faites vos changements, cliquez sur **Fichier > Enregistrer sous**, choisissez **Modèle JeffPub (*.jpub)**, puis tapez le nom du modèle lui-même ; JeffPub demande confirmation avant de remplacer le modèle.

Après un enregistrement en .jpub ou .pub, la barre de titre affiche le nouveau nom, et vous continuez à travailler dans le nouveau fichier.

## Enregistrer une copie

Cliquez sur **Fichier > Enregistrer une copie** et choisissez un nom. JeffPub écrit la composition dans ce fichier, et vous continuez à travailler dans celui que vous aviez ouvert. Son nom et ses modifications non enregistrées restent inchangés.

## Ouvrir

1. Appuyez sur Ctrl+O, ou cliquez sur **Fichier > Ouvrir**.
2. Cliquez sur **Parcourir** pour choisir un fichier. Ou cliquez sur un nom sous **Épinglés** ou **Compositions récentes**.

Vous pouvez aussi glisser un fichier .jpub ou .pub sur la page. Si votre composition actuelle contient des modifications non enregistrées, JeffPub vous demande d'abord ce qu'il faut en faire.

Faites un clic droit sur un nom de la liste pour **Épingler à la liste** (il reste en haut) ou **Retirer de la liste**. Un nom en gris signifie que JeffPub ne trouve pas ce fichier pour le moment. Pour changer le nombre de noms récents affichés, voir [Modifier les paramètres de JeffPub](options).

## Autres façons d'ouvrir un fichier

Sur la page **Ouvrir**, cliquez sur **Autres façons d'ouvrir**. Vous pouvez aussi faire un clic droit sur un nom de la liste des récents.

- **Ouvrir en lecture seule** ouvre la composition pour la lecture uniquement. Vous pouvez la consulter et la faire défiler, mais vous ne pouvez rien modifier. La barre de titre indique « Lecture seule ». Si vous cliquez sur **Enregistrer**, JeffPub demande un nouveau nom, si bien que le fichier ouvert n'est pas modifié.
- **La barre en haut d'un fichier ouvert en lecture seule** indique en une phrase pourquoi, et ce qu'il faut faire ensuite. Elle commence par **Lecture seule** et comporte un bouton **Enregistrer une copie**. La phrase est l'une des suivantes :
  - « Vous avez ouvert ce fichier avec Ouvrir en lecture seule. Pour le modifier, utilisez Enregistrer une copie. »
  - « Ce fichier provient d'Internet ou d'un autre ordinateur. Si vous lui faites confiance, choisissez Activer la modification. » La barre comporte aussi un bouton **Activer la modification**.
  - « L'auteur a marqué ce fichier comme final. Pour le modifier, allez dans Fichier, Informations, et choisissez Marquer comme final. »
  - « Ce fichier est défini pour toujours s'ouvrir en lecture seule. Pour le modifier, allez dans Fichier, Informations, et choisissez Toujours ouvrir en lecture seule. »
  - « Ce fichier ne peut pas être modifié ici. Pour le modifier, utilisez Enregistrer une copie. »
- **Ouvrir une copie** ouvre la composition sans fichier propre. **Enregistrer** demande où la placer.
- **Ouvrir dans une nouvelle fenêtre** ouvre le fichier dans une fenêtre distincte.
- **Ouvrir et réparer** sert pour un fichier .jpub endommagé, par exemple un fichier tronqué lors de sa copie. JeffPub lit toutes les parties du fichier qu'il peut lire, et omet celles qu'il ne peut pas lire. La composition s'ouvre comme une copie nommée « Réparé » suivi du nom, et un message indique ce qui a été omis. Le fichier endommagé n'est pas modifié.

## Fermer

Cliquez sur **Fichier > Fermer**, ou appuyez sur Ctrl+F4. JeffPub demande si vous voulez enregistrer les modifications, puis affiche une page vierge.

## Infos : propriétés, Marquer comme final, Inspecter et versions

**Fichier > Informations** indique où se trouve le fichier, avec **Afficher dans le dossier** et **Copier le chemin**. La page présente des informations sur votre composition : pages, taille de page, images, mots et dates. Saisissez dans les zones pour définir le **Titre**, l'**Auteur**, l'**Objet**, les **Mots clés**, les **Catégories**, les **Commentaires**, la **Société** et le **Responsable**, puis cliquez sur **Propriétés personnalisées** pour créer vos propres propriétés. La modification est enregistrée avec la composition, et **Ctrl+Z** l'annule. La page donne aussi accès à vos informations professionnelles, aux **Paramètres d'impression commerciale** (voir [Fichiers PDF et imprimeurs](pdf)) et au [Vérificateur de conception](design-checker).

- **Vérifier la compatibilité** liste ce qu'un fichier .pub ne peut pas conserver de votre composition, sans rien enregistrer : objets masqués, certains aspects de listes, et tout autre élément que l'écrivain .pub omet. Lorsque vous enregistrez en fichier .pub, JeffPub affiche la même liste **avant** d'écrire quoi que ce soit. Choisissez **Enregistrer quand même**, **Enregistrer en .jpub** (le fichier .jpub est placé à côté, et rien n'est perdu), ou **Annuler**. Cochez **Ne plus demander pour ce fichier** pour que JeffPub ne pose plus la question pour ce fichier jusqu'à la fermeture du programme.
- **Toujours ouvrir en lecture seule** fait s'ouvrir la composition en lecture seule à chaque fois. Ce choix est enregistré avec un fichier .jpub, et la barre d'état l'indique lorsqu'une personne l'ouvre. Pour la modifier, choisissez **Toujours ouvrir en lecture seule** sur la même page. Il s'agit d'un rappel et non d'un verrou. Un fichier .pub ne peut pas le conserver (l'écrivain .pub ne conserve aucune propriété de ce type, et JeffPub n'en lit pas dans un fichier .pub) : enregistrez donc d'abord en fichier .jpub. Vérifier la compatibilité le signale pour un fichier .pub.
- **Marquer comme final** enregistre la composition, puis la réserve à la lecture seule. Lorsqu'une personne l'ouvre, la barre de titre indique qu'elle est en lecture seule, et une note précise qu'elle a été marquée comme finale. Ce n'est pas un verrou : choisissez de nouveau **Marquer comme final** pour la modifier. Un fichier .pub ne peut pas conserver ce marquage : enregistrez donc d'abord en fichier .jpub.
- **Inspecter la composition** liste ce que le fichier contient et que vous ne souhaitez peut-être pas partager, puis le supprime : les commentaires et les noms de leurs auteurs, l'auteur et les autres noms dans les propriétés, les informations professionnelles, la liste de publipostage et les objets placés sur la zone de travail à côté des pages.
- **Supprimer les informations personnelles de ce fichier à l'enregistrement**, sous les cartes, retire à chaque enregistrement l'auteur, la personne ayant enregistré le fichier en dernier, la société et le responsable du fichier, pour un fichier .jpub ou .pub. C'est la même case que dans **Options**, et elle est identique dans toutes les applications JeffOffice.
- **Historique des versions** conserve des copies nommées de la composition sur votre ordinateur. Enregistrez d'abord la composition. Cliquez sur **Conserver une version…**, puis choisissez une version pour **Ouvrir une copie**, **Revenir à cette version** (la composition telle qu'elle est actuellement est d'abord conservée comme version), ou **Supprimer**.

Un fichier .jpub ne prévoit pas de champ pour un mot de passe, donc JeffPub n'a pas de carte de mot de passe. JeffPub ne dispose pas encore de vérification d'accessibilité, si bien que la page ne comporte pas de carte pour cela.

## Si Windows empêche JeffPub d'enregistrer

La sécurité Windows peut empêcher des programmes d'enregistrer dans des dossiers comme Documents. JeffPub affiche alors un message avec les étapes pour l'autoriser. Vous pouvez aussi enregistrer dans un autre dossier.

## Voir aussi

- [Récupérer un travail non enregistré](recover)
- [Travailler avec les fichiers .pub](pub-files)
- [Créer une nouvelle composition](create)
- [Modifier les paramètres de JeffPub](options)
