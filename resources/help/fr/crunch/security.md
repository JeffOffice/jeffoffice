# Sécurité : ce qu'un fichier peut atteindre
<!-- keywords: centre de gestion, sécurité, macros, fichiers liés, liens, images liées, médias liés, internet, téléchargé, lecture seule, protégé, liens externes, programmes, sûr, confiance, approbations -->

Un fichier peut renvoyer vers d'autres éléments : fichiers, pages web, vidéos, voire programmes. La page **Sécurité** vous permet de décider ce que JeffCrunch fait dans ces cas. Cliquez sur **Fichier > Options**, puis sur l'onglet **Sécurité**. Cliquez sur **OK** pour conserver vos modifications, ou sur **Annuler** pour les abandonner.

Ces choix concernent toutes les applications JeffOffice : modifier un réglage dans une application le modifie dans toutes les autres. Une ligne correspondant à une fonction absente de l'application indique **Ce n'est pas applicable** et apparaît grisée.

## Macros

Les macros sont de petits programmes enregistrés dans un fichier. JeffCrunch les conserve dans le fichier, de sorte qu'elles restent présentes lors de l'enregistrement, et il **ne les exécute jamais**. Aucun réglage ne permet de les exécuter.

## Fichiers liés et liens de classeurs

Il s'agit des autres fichiers que lit un classeur, par exemple les classeurs dont il récupère des nombres, appelés **liens**, les fichiers lus par ses requêtes et les fichiers à partir desquels ses tableaux croisés dynamiques sont créés. Ce choix détermine ce que fait JeffCrunch lorsqu'il ouvre un classeur qui lit de tels fichiers, et lorsque vous utilisez **Actualiser** ou **Actualiser tout** sur ses requêtes et tableaux croisés dynamiques.

- **Me demander d'abord** est le choix habituel. Avant de lire l'un de ces fichiers, JeffCrunch affiche le chemin complet du fichier et vous demande confirmation. Cliquez sur **Lire le fichier** seulement si vous faites confiance à l'origine du classeur. **Ne pas lire**, le bouton par défaut, ne lit rien et laisse le classeur tel quel. Ce choix vous demande confirmation à chaque ouverture d'un classeur, puis une fois pour chaque fichier. Après avoir cliqué sur **Lire le fichier** pour un fichier, JeffCrunch ne vous demande plus rien au sujet de ce même fichier dans cette fenêtre, jusqu'à la fermeture de la fenêtre.
- **Les mettre à jour** lit un fichier sans demander uniquement si vous avez déjà accepté que ce même classeur lise ce même fichier. Pour tous les autres fichiers, y compris ceux cités dans un classeur que quelqu'un vient de vous envoyer, JeffCrunch demande d'abord, comme précédemment.
- **Ne jamais les mettre à jour** ne lit rien à l'ouverture d'un classeur et n'affiche aucune question. Les nombres enregistrés dans le fichier restent inchangés. Lorsque vous cliquez vous-même sur **Actualiser**, cela constitue une demande, et JeffCrunch affiche alors la question. Après avoir cliqué sur **Lire le fichier**, JeffCrunch ne vous demande plus rien au sujet de ce même fichier dans cette fenêtre.

## Ce qui est mémorisé

Lorsque vous cliquez sur **Lire le fichier** ou **Lire les fichiers**, JeffCrunch mémorise ce couple : ce classeur et ce fichier, identifiés chacun par son chemin complet. Seul le couple est mémorisé. Si le classeur est déplacé ou renommé, modifié pour lire un autre fichier, ou si le fichier est remplacé par un raccourci vers un autre fichier, JeffCrunch vous demande de nouveau confirmation. Un classeur que vous n'avez jamais enregistré n'a pas de chemin, donc rien le concernant n'est mémorisé après sa fermeture. JeffCrunch lit exactement le fichier affiché dans la boîte : si ce fichier est remplacé par un raccourci ou par un autre emplacement pendant que la boîte est ouverte, il ne lit rien et vous indique que le fichier a changé.

Les couples sont conservés uniquement dans vos propres paramètres, sur cet ordinateur, jamais dans un classeur. Un classeur ne peut donc pas en ajouter, et les personnes qui reçoivent un classeur de votre part n'en reçoivent aucun. Les paramètres conservent une forme brouillée de chaque chemin, et non le chemin lui-même. Jusqu'à 2 000 couples sont conservés ; au-delà, le couple utilisé le plus anciennement est oublié en premier.

**Options > Sécurité** indique le nombre de couples mémorisés (**Approbations mémorisées**). Cliquez sur **Tout oublier** pour les oublier tous d'un coup. Aucun classeur n'est modifié, et chacun vous demandera de nouveau confirmation à sa prochaine ouverture.

Un classeur qui indique « jamais » dans sa propre **Invite de démarrage** (**Données > Modifier les liens**) est toujours laissé tel quel. Un classeur situé sur un autre ordinateur n'est jamais lu à l'ouverture d'un fichier, quel que soit votre choix. Vous pouvez toujours utiliser vous-même **Actualiser les valeurs** dans **Modifier les liens**, à tout moment. Un classeur ouvert à partir d'une copie que JeffCrunch a conservée après un incident est traité de la même façon : il ne demande rien au sujet d'un fichier et n'en lit aucun à l'ouverture.

## Films et sons liés

Cette option ne s'applique pas dans JeffCrunch, qui ne dispose d'aucun film ni son liés à lire. La ligne est grisée.

## Fichiers provenant d'Internet ou d'autres ordinateurs

Un fichier que vous avez téléchargé, ou qui se trouve sur un autre ordinateur de votre réseau, peut ne pas être sûr. Ce choix détermine la manière dont JeffCrunch l'ouvre.

- **Ouvrir d'abord en lecture seule** est le choix habituel. Le fichier s'ouvre pour que vous puissiez le lire, mais vous ne pouvez pas le modifier. Une barre sous le fichier l'indique. Cliquez sur **Activer la modification** dans la barre pour modifier ce seul fichier (jusqu'à la fermeture du programme). Lorsque vous l'enregistrez ensuite à son emplacement, la marque de téléchargement est retirée du fichier. Vous pouvez aussi utiliser **Enregistrer sous** pour créer une copie, ou changer ce réglage pour le choix suivant. Un fichier texte brut (un fichier **.csv**, **.tsv** ou **.txt** qui contient du texte) fait exception : il s'ouvre prêt à être modifié, car rien de ce qu'il contient ne peut atteindre l'extérieur du fichier. Ses cellules restent du texte, sauf si vous cochez **Lire les formules** à l'ouverture ; dans ce cas, une formule peut créer un lien qui ne s'ouvre qu'après un clic, et le fichier s'ouvre alors en lecture seule. Un classeur qui ne comporte que ce type de nom, ainsi que tout fichier qui n'est pas lu comme du texte, reste ouvert en lecture seule.
- **Ouvrir normalement** ouvre tous les fichiers de la même façon.

Un fichier ouvert avec **Ouvrir une copie**, **Ouvrir et réparer** ou **Ouvrir en lecture seule** depuis l'écran **Fichier** s'ouvre de cette manière, quel que soit ce réglage.

## Liens qui lancent un programme

Un lien qui lancerait un programme ou un script (un fichier dont le nom se termine par .exe, .bat, .sh, etc.) est **toujours refusé**. JeffCrunch vous en informe, et rien n'est exécuté. Un lien vers un fichier situé sur un autre ordinateur n'est jamais suivi sans que vous soyez d'abord consulté. Aucun réglage ne modifie ce comportement.

## Voir aussi

- [Modifier les paramètres de JeffCrunch](options)
- [Notes et liens](notes-links)
