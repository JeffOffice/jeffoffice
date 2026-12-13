# Sécurité : à quoi un fichier peut-il accéder ?
<!-- keywords: centre de gestion de la confidentialité, centre de confiance, sécurité, macros, fichiers liés, liens, images liées, médias liés, internet, téléchargé, lecture seule, protégé, liens externes, programmes, sûr -->

Un fichier peut renvoyer vers d'autres éléments : fichiers, pages web, vidéos, et même programmes. La page **Sécurité** vous permet de décider ce que fait JeffWrite dans ces cas-là. Cliquez sur **Fichier > Options**, puis sur l'onglet **Sécurité**. Cliquez sur **OK** pour conserver vos modifications, ou sur **Annuler** pour les abandonner.

Ces choix concernent toutes les applications JeffOffice : si vous en modifiez un dans une application, il change dans toutes les autres. Une ligne correspondant à une fonction absente de l'application indique **Ce paramètre ne s'applique pas** et apparaît grisée.

## Macros

Les macros sont de petits programmes enregistrés dans un fichier. JeffWrite les conserve dans le fichier, qui les contient donc toujours après l'enregistrement, et il ne **les exécute jamais**. Aucun paramètre ne permet de les exécuter.

## Fichiers liés et liaisons vers des classeurs

Ce paramètre ne s'applique pas dans JeffWrite : ce logiciel ne possède pas de fichiers liés à mettre à jour. La ligne est grisée.

## Vidéos et sons liés

Ce paramètre ne s'applique pas dans JeffWrite : ce logiciel ne possède pas de vidéos ni de sons liés à lire. La ligne est grisée.

## Fichiers provenant d'Internet ou d'autres ordinateurs

Un fichier téléchargé, ou situé sur un autre ordinateur de votre réseau, peut ne pas être sûr. Ce choix détermine la manière dont JeffWrite l'ouvre.

- **Ouvrir d'abord en lecture seule** est le choix habituel. Le fichier s'ouvre pour que vous puissiez le lire, mais vous ne pouvez pas le modifier. Une barre sous le fichier l'indique. Cliquez sur **Activer la modification** dans cette barre pour modifier ce seul fichier (jusqu'à la fermeture du programme). Lorsque vous l'enregistrez ensuite sur place, la marque de téléchargement est retirée du fichier. Vous pouvez aussi utiliser **Enregistrer sous** pour créer une copie, ou changer ce paramètre pour le choix suivant. Un fichier texte brut (un fichier **.txt** contenant du texte) fait exception : il s'ouvre prêt à être modifié, car rien de son contenu ne peut atteindre l'extérieur du fichier. Un document qui n'a que ce nom reste ouvert en lecture seule.
- **Ouvrir normalement** ouvre tous les fichiers de la même manière.

Un fichier ouvert avec **Ouvrir une copie**, **Ouvrir et réparer** ou **Ouvrir en lecture seule** depuis l'écran **Fichier** s'ouvre de cette façon, quel que soit ce paramètre.

## Liens qui lancent un programme

Un lien qui lancerait un programme ou un script (un fichier se terminant par .exe, .bat, .sh, etc.) est **toujours refusé**. JeffWrite vous en informe, et rien n'est exécuté. Un lien vers un fichier situé sur un autre ordinateur n'est jamais suivi sans que l'on vous demande d'abord votre accord. Aucun paramètre ne modifie ce comportement.

## Voir aussi

- [Modifier les paramètres de JeffWrite](options)
- [Liens](links)
