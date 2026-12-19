# Travailler avec les fichiers .pub

<!-- keywords: pub, .pub, fichier pub, ouvrir un pub, enregistrer en pub, convertir, compatibilité, importer, anciennes compositions, autres programmes, jpub, format, polices manquantes, sauvegarder l'original, format de fichier -->

Un fichier .pub est une composition créée avec d'autres logiciels de PAO. JeffPub ouvre les fichiers .pub créés depuis 1998. Il peut aussi enregistrer votre travail sous forme de fichier .pub. Le format propre à JeffPub est .jpub.

## Ouvrir un fichier .pub

1. Appuyez sur Ctrl+O, ou cliquez sur **Fichier > Ouvrir**.
2. Cliquez sur **Parcourir**, choisissez le fichier .pub, puis cliquez sur **Ouvrir**.

Vous pouvez aussi faire glisser le fichier sur la page. Le texte, les images, les formes et les tableaux sont conservés, ainsi que les zones de texte liées. La plupart des pages ressemblent beaucoup à l'original, mais certains détails ne correspondent pas encore. Quelques zones de texte peuvent couper un mot de plus ou de moins qu'auparavant.

Un fichier .pub peut contenir les polices utilisées pour son texte. JeffPub les lit à l'ouverture et s'en sert pour dessiner le texte : une police absente de votre ordinateur s'affiche donc telle que l'auteur l'a créée. Ces polices ne servent que pour cette composition, pendant qu'elle est ouverte. Elles ne sont jamais installées sur votre ordinateur et disparaissent à la fermeture de la composition. JeffPub conserve les polices incorporées et les réécrit lorsque vous enregistrez la composition au format .pub ou .jpub. Si une police est installée sur votre ordinateur, JeffPub utilise votre propre copie. JeffPub n'utilise pas une police incorporée dont la licence de l'éditeur interdit l'incorporation, une police endommagée, ou une police trop volumineuse ou dépassant la limite fixée pour un fichier. Pour ces polices, ainsi que pour une police qui n'est ni incorporée au fichier ni installée sur votre ordinateur, JeffPub utilise une police libre semblable. Si JeffPub a un point à vous signaler après l'ouverture, une note apparaît dans la barre d'état, en bas de la fenêtre.

Si le fichier ne s'ouvre pas, JeffPub indique qu'il est peut-être endommagé ou qu'il utilise des fonctions qu'il ne sait pas encore lire. Il en va de même pour un fichier qui contient du texte ou des formes, mais aucun élément que JeffPub peut placer sur une page : il n'est pas ouvert sous forme de pages vierges, afin que vous ne l'écrasiez pas par erreur, et le fichier reste inchangé.

## Vérifier le résultat

Ouvrir un fichier est une conversion : vérifiez chaque page. Contrôlez les retours à la ligne, les polices et les images. Utilisez le [Vérificateur de conception](design-checker) pour repérer les textes qui ne tiennent pas dans leur cadre.

## Enregistrer au format .pub

- Cliquez sur **Fichier > Exporter**, puis sur **Enregistrer en tant que fichier .pub**.
- Ou cliquez sur **Fichier > Enregistrer sous**, et choisissez **Fichiers de composition .pub (*.pub)** dans **Type** de fichier.

Lorsque JeffPub enregistre un fichier .pub, il peut écrire les pages, les zones de texte et les zones de texte liées, la mise en forme du texte, les formes, les traits, les images, les tableaux, les remplissages, les ombres, le texte artistique, les styles, les livrets, les cartes pliées, les enveloppes, les numéros de page et les liens. Si un élément n'a pas d'équivalent en .pub, JeffPub indique combien d'objets il a omis. Ces objets restent dans votre composition et sont conservés si vous l'enregistrez au format .jpub. Les commentaires non plus n'ont pas d'équivalent en .pub : JeffPub signale qu'il les a omis, et ils ne sont conservés que dans les fichiers .jpub. La rubrique Commentaires de cette aide donne plus de détails.

## Protéger votre original

Lorsque vous ouvrez un fichier .pub et appuyez sur Ctrl+S, JeffPub enregistre les modifications dans ce même fichier .pub. Pour conserver l'original :

- Activez **Toujours créer une copie de sauvegarde** dans **Fichier > Options**, sous l'onglet **Enregistrer**. JeffPub conserve alors l'ancien fichier sous le nom « Sauvegarde de » suivi de son nom d'origine.
- Ou commencez par **Fichier > Enregistrer sous** et enregistrez un fichier .jpub. Un fichier .jpub conserve tout.

Gardez vos fichiers d'origine jusqu'à être certain que les nouveaux sont corrects.

## Voir aussi

- [Ouvrir et enregistrer des compositions](open-save)
- [Enregistrer en tant qu'image, page web ou livre électronique](export)
- [Modifier les paramètres de JeffPub](options)
