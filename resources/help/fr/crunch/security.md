# Sécurité : ce qu'un fichier peut atteindre
<!-- keywords: centre de gestion de la confidentialité, sécurité, macros, fichiers liés, liens, images liées, médias liés, internet, téléchargé, lecture seule, protégé, liens externes, programmes, sûr -->

Un fichier peut renvoyer vers d'autres éléments : fichiers, pages web, vidéos, voire programmes. La page **Sécurité** vous permet de décider ce que JeffCrunch fait dans ces cas-là. Cliquez sur **Fichier > Options**, puis sur l'onglet **Sécurité**. Cliquez sur **OK** pour conserver vos modifications, ou sur **Annuler** pour les abandonner.

Ces choix valent pour toutes les applications JeffOffice : une modification dans une application s'applique à toutes les autres. Une ligne correspondant à une fonction absente de l'application indique **Non applicable** et est grisée.

## Macros

Les macros sont de petits programmes enregistrés dans un fichier. JeffCrunch les conserve dans le fichier, de sorte qu'elles y restent à l'enregistrement, et il **ne les exécute jamais**. Aucun paramètre ne permet de les exécuter.

## Fichiers liés et liens de classeurs

Il s'agit des autres fichiers que lit un classeur, par exemple les classeurs dont il reprend des nombres, appelés **liens**, les fichiers lus par ses requêtes, et les fichiers à partir desquels ses tableaux croisés dynamiques sont créés. Ce choix détermine ce que JeffCrunch fait lorsqu'il ouvre un classeur qui en lit, et lorsque vous utilisez **Actualiser** ou **Actualiser tout** sur ses requêtes et tableaux croisés dynamiques.

- **Me demander d'abord** est le choix habituel. Avant que JeffCrunch ne lise l'un de ces fichiers, il affiche le chemin complet du fichier et vous demande confirmation. Cliquez sur **Lire le fichier** seulement si vous faites confiance à l'origine du classeur. **Ne pas lire**, le bouton par défaut, ne lit rien et laisse le classeur tel qu'il était. Ce choix demande confirmation à chaque ouverture d'un classeur, puis une fois pour chaque fichier. Après avoir cliqué sur **Lire le fichier** pour un fichier, JeffCrunch ne redemande pas pour ce même fichier dans cette fenêtre, jusqu'à la fermeture de celle-ci.
- **Les mettre à jour** lit un fichier sans demander uniquement si vous avez déjà accepté que ce même classeur lise ce même fichier. Pour tout autre fichier, y compris un fichier mentionné dans un classeur qu'on vient de vous envoyer, JeffCrunch demande d'abord, de la même manière.
- **Ne jamais les mettre à jour** ne lit aucun fichier à l'ouverture d'un classeur et n'affiche aucune question. Les nombres enregistrés dans le fichier restent tels quels. Lorsque vous cliquez vous-même sur **Actualiser**, il s'agit d'une demande explicite : JeffCrunch affiche alors la question. Après avoir cliqué sur **Lire le fichier**, JeffCrunch ne redemande pas pour ce même fichier dans cette fenêtre.

## Ce qui est mémorisé

Lorsque vous cliquez sur **Lire le fichier** ou **Lire les fichiers**, JeffCrunch mémorise ce couple : ce classeur et ce fichier, identifiés chacun par son chemin complet. Seul le couple est mémorisé. Si le classeur est déplacé ou renommé, modifié pour lire un autre fichier, ou si le fichier est remplacé par un raccourci vers un autre fichier, JeffCrunch demande de nouveau. Un classeur que vous n'avez jamais enregistré n'a pas de chemin : rien le concernant n'est donc mémorisé après sa fermeture. JeffCrunch lit exactement le fichier indiqué dans la boîte de dialogue : si ce fichier est remplacé par un raccourci ou un autre emplacement pendant que la boîte est ouverte, il ne lit rien et vous signale que le fichier a changé.

Les couples sont conservés uniquement dans vos propres paramètres, sur cet ordinateur, jamais dans un classeur. Un classeur ne peut donc pas en ajouter, et les personnes qui reçoivent un classeur de votre part n'en reçoivent aucun. Les paramètres conservent une forme brouillée de chaque chemin, et non le chemin lui-même. Jusqu'à 2 000 couples sont conservés ; au-delà, c'est le couple utilisé il y a le plus longtemps qui est oublié en premier.

**Options > Sécurité** indique le nombre de couples mémorisés (**Autorisations mémorisées**). Cliquez sur **Tout oublier** pour les oublier tous à la fois. Aucun classeur n'est modifié, et chacun demandera de nouveau confirmation à sa prochaine ouverture.

Un classeur qui indique « jamais » dans sa propre **Invite de démarrage** (**Données > Modifier les liens**) est toujours laissé tel quel. Un classeur provenant d'un autre ordinateur n'est jamais lu à l'ouverture d'un fichier, quel que soit votre choix. Vous pouvez toujours utiliser vous-même **Actualiser les valeurs** dans **Modifier les liens**, à tout moment. Un classeur ouvert à partir d'une copie conservée par JeffCrunch après un incident est traité de la même façon : il ne pose aucune question et ne lit aucun fichier à l'ouverture.

## Vidéos et sons liés

Cette option ne s'applique pas dans JeffCrunch, qui n'a pas de vidéos ni de sons liés à lire. La ligne est grisée.

## Fichiers provenant d'internet ou d'autres ordinateurs

Un fichier que vous avez téléchargé, ou qui se trouve sur un autre ordinateur de votre réseau, peut ne pas être sûr. Ce choix détermine la manière dont JeffCrunch l'ouvre.

- **Ouvrir d'abord en lecture seule** est le choix habituel. Le fichier s'ouvre pour que vous puissiez le lire, mais vous ne pouvez pas le modifier. Une barre sous le fichier l'indique. Cliquez sur **Activer la modification** dans la barre pour modifier ce seul fichier (jusqu'à la fermeture du programme). Lorsque vous l'enregistrez ensuite à au même endroit, la marque de téléchargement est retirée du fichier. Vous pouvez aussi utiliser **Enregistrer sous** pour en faire une copie, ou changer ce paramètre pour le choix suivant.
- **Ouvrir normalement** ouvre tous les fichiers de la même façon.

Un fichier ouvert avec **Ouvrir une copie**, **Ouvrir et réparer** ou **Ouvrir en lecture seule** depuis l'écran **Fichier** s'ouvre de cette façon, quel que soit ce paramètre.

## Liens qui lancent un programme

Un lien qui lancerait un programme ou un script (un fichier dont l'extension est .exe, .bat, .sh, etc.) est **toujours refusé**. JeffCrunch vous en informe, et rien n'est exécuté. Un lien vers un fichier situé sur un autre ordinateur n'est jamais suivi sans votre confirmation préalable. Aucun paramètre ne modifie ce comportement.

## Voir aussi

- [Modifier les paramètres de JeffCrunch](options)
- [Notes et liens](notes-links)
