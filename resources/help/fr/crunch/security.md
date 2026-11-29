# Sécurité : ce qu'un fichier peut atteindre
<!-- keywords: centre de gestion de la confidentialité, sécurité, macros, fichiers liés, liens, images liées, médias liés, internet, téléchargé, lecture seule, protégé, liens externes, programmes, sûr -->

Un fichier peut renvoyer vers d'autres éléments : fichiers, pages web, vidéos, et même programmes. La page **Sécurité** vous permet de décider ce que JeffCrunch fait dans ces cas. Cliquez sur **Fichier > Options**, puis sur l'onglet **Sécurité**. Cliquez sur **OK** pour conserver vos modifications, ou sur **Annuler** pour les abandonner.

Ces choix concernent toutes les applications JeffOffice : si vous en modifiez un dans une application, il change dans toutes les autres. Une ligne correspondant à une fonction absente de l'application indique **Non applicable** et apparaît grisée.

## Macros

Les macros sont de petits programmes enregistrés dans un fichier. JeffCrunch les conserve dans le fichier, afin qu'elles soient toujours présentes après un enregistrement, et il **ne les exécute jamais**. Aucun paramètre ne permet de les exécuter.

## Fichiers liés et liens de classeur

Il s'agit des autres fichiers qu'un classeur lit, par exemple les classeurs dont il récupère des nombres, appelés **liens**, les fichiers lus par ses requêtes, et les fichiers à partir desquels ses tableaux croisés dynamiques sont créés. Ce choix détermine ce que JeffCrunch fait lorsqu'il ouvre un classeur qui lit de tels fichiers, et lorsque vous utilisez **Actualiser** ou **Actualiser tout** sur ses requêtes et tableaux croisés dynamiques.

- **Me demander d'abord** est le choix habituel. Avant de lire l'un de ces fichiers, JeffCrunch affiche le chemin complet du fichier et vous demande confirmation. Cliquez sur **Lire le fichier** seulement si vous faites confiance à l'origine du classeur. **Ne pas lire**, le bouton par défaut, ne lit rien et laisse le classeur tel qu'il était. Ce choix vous est demandé à chaque ouverture d'un classeur, puis une fois pour chaque fichier. Après avoir cliqué sur **Lire le fichier** pour un fichier, JeffCrunch ne vous le redemande pas dans la même fenêtre, tant que vous ne l'avez pas fermée.
- **Mettre à jour** lit un fichier sans demander seulement si vous avez déjà accepté que ce même classeur lise ce même fichier. Pour tous les autres fichiers, y compris ceux mentionnés dans un classeur que l'on vient de vous envoyer, JeffCrunch demande toujours d'abord, de la même manière.
- **Ne jamais mettre à jour** ne lit aucun fichier à l'ouverture d'un classeur et n'affiche aucune question. Les nombres enregistrés dans le fichier restent inchangés. Lorsque vous cliquez vous-même sur **Actualiser**, il s'agit d'une demande explicite, et JeffCrunch affiche alors la question. Après avoir cliqué sur **Lire le fichier**, il ne vous redemande pas ce même fichier dans la même fenêtre.

## Ce qui est mémorisé

Lorsque vous cliquez sur **Lire le fichier** ou **Lire les fichiers**, JeffCrunch mémorise ce couple : ce classeur et ce fichier, identifiés chacun par son chemin complet. Seul le couple est mémorisé. Si le classeur est déplacé ou renommé, modifié pour lire un autre fichier, ou si le fichier est remplacé par un raccourci vers un autre fichier, JeffCrunch vous le demande de nouveau. Un classeur que vous n'avez jamais enregistré n'a pas de chemin : rien le concernant n'est donc mémorisé après sa fermeture. JeffCrunch lit exactement le fichier affiché dans la boîte de dialogue : si ce fichier est remplacé par un raccourci ou par un autre emplacement pendant que la boîte est ouverte, il ne lit rien et vous signale que le fichier a changé.

Les couples sont conservés uniquement dans vos propres paramètres sur cet ordinateur, jamais dans un classeur. Un classeur ne peut donc pas en ajouter un, et les personnes qui reçoivent un classeur de votre part n'obtiennent pas ces couples. Les paramètres conservent une forme brouillée de chaque chemin, et non le chemin lui-même. Jusqu'à 2 000 couples sont conservés ; au-delà, le couple utilisé il y a le plus longtemps est oublié en premier.

**Options > Sécurité** indique le nombre de couples mémorisés (**Autorisations mémorisées**). Cliquez sur **Tout oublier** pour les effacer tous en une seule fois. Aucun classeur n'est modifié, et JeffCrunch vous demandera à nouveau la permission lors de la prochaine ouverture.

Un classeur qui indique « jamais » dans son propre **Invite de démarrage** (**Données > Modifier les liens**) n'est jamais touché. Un classeur situé sur un autre ordinateur n'est jamais lu à l'ouverture d'un fichier, quel que soit votre choix. Vous pouvez toutefois utiliser à tout moment **Mettre à jour les valeurs** dans **Modifier les liens**.

## Vidéos et sons liés

Cette option ne s'applique pas dans JeffCrunch : il ne contient aucune vidéo ni aucun son liés à lire. La ligne est grisée.

## Fichiers provenant d'Internet ou d'autres ordinateurs

Un fichier que vous avez téléchargé, ou qui se trouve sur un autre ordinateur de votre réseau, peut ne pas être sûr. Ce choix indique comment JeffCrunch l'ouvre.

- **Ouvrir d'abord en lecture seule** est le choix habituel. Le fichier s'ouvre pour que vous puissiez le lire, mais vous ne pouvez pas le modifier. Une barre sous le fichier l'indique. Cliquez sur **Activer la modification** dans cette barre pour modifier ce seul fichier (jusqu'à la fermeture du programme). Lorsque vous l'enregistrez ensuite à son emplacement, la marque de téléchargement est retirée du fichier. Vous pouvez aussi utiliser **Enregistrer sous** pour créer une copie, ou modifier ce paramètre en choisissant l'option suivante.
- **Ouvrir normalement** ouvre tous les fichiers de la même manière.

Un fichier ouvert avec **Ouvrir une copie**, **Ouvrir et réparer** ou **Ouvrir en lecture seule** depuis l'écran **Fichier** s'ouvre de cette façon, quel que soit ce paramètre.

## Liens qui lancent un programme

Un lien qui lancerait un programme ou un script (un fichier se terminant par .exe, .bat, .sh, etc.) est **toujours refusé**. JeffCrunch vous en informe, et rien ne s'exécute. Un lien vers un fichier situé sur un autre ordinateur n'est jamais suivi sans que l'on vous le demande. Aucun paramètre ne modifie ce comportement.

## Voir aussi

- [Modifier les paramètres de JeffCrunch](options)
- [Notes et liens](notes-links)
