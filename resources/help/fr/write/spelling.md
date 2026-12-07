# Vérifier l'orthographe
<!-- keywords: orthographe, vérification orthographique, correcteur orthographique, faute d'orthographe, soulignement rouge, trait ondulé, suggestions, ignorer, ignorer tout, ajouter au dictionnaire, dictionnaire personnalisé, dictionnaire, langue, vérification, F7, révision, vérifier l'orthographe pendant la frappe, majuscules, chiffres, grammaire, vérification grammaticale, style, soulignement bleu, pointillé bleu, vérifier la grammaire pendant la frappe -->

JeffWrite vérifie votre orthographe au fur et à mesure de la saisie. Un mot absent du dictionnaire est souligné d'un trait ondulé rouge. La vérification s'effectue sur votre ordinateur, sans connexion à Internet, et elle connaît 31 langues et variantes régionales.

## Pendant la saisie

- Un trait ondulé rouge signifie que le dictionnaire ne contient pas le mot. Le mot peut tout de même être correct. Les noms propres et les mots nouveaux sont souvent absents du dictionnaire. Les noms des applications JeffOffice (JeffWrite, JeffPub, JeffDeck, JeffOffice, JeffCrunch, JeffDrive, JeffMail et JeffBase) ainsi que « LLC » ne sont jamais signalés, dans aucune langue, avec ou sans « s ».
- Le mot que vous êtes en train de saisir n'est pas signalé tant que vous n'avez pas passé à la suite. Un mot à moitié saisi ne clignote donc pas.
- Les soulignements n'apparaissent qu'à l'écran. Ils ne sont jamais imprimés et n'apparaissent jamais dans un PDF.

Pour corriger un mot, faites un **clic droit** dessus. Le menu affiche les choix suivants, au-dessus des options habituelles :

- Jusqu'à six **suggestions**, la meilleure en premier, en gras. Cliquez sur l'une d'elles pour la mettre à la place du mot. Il s'agit d'une seule étape : **Ctrl+Z** l'annule.
- **Ignorer tout** laisse ce mot tranquille à chaque occurrence, jusqu'à la fermeture de JeffWrite.
- **Ajouter au dictionnaire** apprend définitivement le mot à JeffWrite. Le mot est enregistré dans un petit fichier de votre dossier JeffOffice, et toutes les applications JeffOffice l'utilisent. Pour voir ou modifier votre liste de mots, consultez la section Vos propres mots, plus bas.

Si le dictionnaire ne propose aucune suggestion, le menu l'indique.

## Parcourir les fautes d'orthographe

Appuyez sur **F7**, ou cliquez sur **Révision > Orthographe**. Le volet Orthographe s'ouvre à droite. Il affiche le premier mot mal orthographié après le point d'insertion, sélectionné dans votre texte, avec la ligne où il se trouve et la liste des suggestions.

- **Modifier** remplace le mot par la suggestion choisie. Double-cliquez sur une suggestion pour obtenir le même résultat.
- **Modifier tout** fait de même pour chaque occurrence du mot dans les emplacements parcourus par le volet, listés ci-dessous. Il s'agit d'une seule étape : **Ctrl+Z** annule toutes les modifications, où qu'elles se trouvent. Une fois l'opération terminée, le volet indique le nombre de mots modifiés et le nombre d'emplacements concernés. Le texte, chaque zone de texte, chaque note et chaque en-tête ou pied de page comptent chacun pour un emplacement.
- **Ignorer** passe ce mot. Son soulignement rouge reste en place.
- **Ignorer tout** et **Ajouter au dictionnaire** fonctionnent comme dans le menu du clic droit.

Le volet commence à l'endroit où se trouve le point d'insertion : dans le texte, ou dans la zone de texte, la note de bas de page, l'en-tête ou le pied de page que vous modifiez. Il parcourt d'abord le texte du document, y compris les tableaux, puis les zones de texte, puis les notes de bas de page, puis les en-têtes et pieds de page. Lorsqu'un mot se trouve dans une zone de texte, une note de bas de page, un en-tête ou un pied de page, JeffWrite l'ouvre pour modification, comme le fait Rechercher, afin que vous voyiez le mot à son emplacement. Un en-tête ou un pied de page qu'aucune page n'affiche est ignoré, et Modifier tout le laisse également intact. À partir du point d'insertion, le volet va jusqu'à la fin de cet emplacement, puis continue vers les autres dans cet ordre, puis reprend depuis le début jusqu'à l'endroit où il a commencé. **Modifier** est une seule étape annulable, et **Modifier tout** parcourt tous les emplacements visités par le volet et constitue également une seule étape. Un mot figurant dans une note de fin peut être ignoré ou ajouté au dictionnaire, mais il ne peut pas être modifié. Lorsqu'il ne reste plus aucun mot à vérifier, le volet indique que la vérification orthographique est terminée. Une fois l'orthographe vérifiée, il passe aux problèmes de grammaire et de style (voir Vérifier la grammaire, plus bas).

## Compter les erreurs dans la barre d'état

La barre d'état indique le nombre d'erreurs d'orthographe et de grammaire du document, par exemple **3 erreurs de vérification**. Cliquez dessus pour sélectionner l'erreur suivante après le point d'insertion. Après la dernière, un clic revient à la première.

JeffWrite compte au fil de votre travail, par petites portions, et ne vérifie de nouveau que les paragraphes que vous modifiez. Dans un long document, le compteur affiche un signe plus, par exemple **120+ erreurs de vérification**, tant que tous les paragraphes n'ont pas été vérifiés. Un mot signalé à la fois par la vérification orthographique et par la vérification grammaticale est compté deux fois. Les erreurs de grammaire sont comptées pour les paragraphes déjà examinés par la vérification grammaticale, de sorte que ce nombre peut augmenter au fil du défilement. Le compteur est masqué lorsque la vérification orthographique et la vérification grammaticale sont toutes deux désactivées.

## Vos propres mots

Cliquez sur **Fichier > Options > Vérification > Dictionnaire personnalisé** pour voir et modifier vos mots. La boîte de dialogue comporte deux listes, chacune avec une zone **Rechercher** pour les filtrer :

- **Mots ajoutés** sont les mots que vous avez enseignés à JeffWrite. Ils sont acceptés dans toutes les langues.
- **Mots exclus** sont les mots que vous voulez voir signalés comme mal orthographiés, même si un dictionnaire les accepte, par exemple un mot que vous tapez toujours de travers. Ils sont signalés partout où ils apparaissent, quelle que soit la casse, et ne sont jamais proposés comme suggestion. Un mot exclu désigne exactement ce mot, et non ses autres formes : exclure « maison » ne signale pas « maisons ». Ajouter un mot à votre dictionnaire, depuis le volet, le menu du clic droit ou la boîte de dialogue, le retire de la liste des mots exclus. **Ignorer tout** fonctionne encore sur un mot exclu jusqu'à la fermeture du programme.

Saisissez un mot puis cliquez sur **Ajouter**, ou sélectionnez des mots puis cliquez sur **Supprimer**. Un mot ne figure que dans une seule liste à la fois : l'ajouter à l'une le retire de l'autre. **Importer** lit les mots d'un fichier texte brut comportant un mot par ligne, et **Exporter** écrit la liste dans le même type de fichier (UTF-8). Une ligne contenant un espace ou un caractère de contrôle, ou dépassant 100 lettres, est ignorée, et la boîte de dialogue vous indique combien de lignes ont été écartées. Une liste peut atteindre 1 Mo de texte. Rien ne change tant que vous ne cliquez pas sur **OK**. Ces listes vous appartiennent, sont identiques dans toutes les applications JeffOffice et ne sont jamais enregistrées dans un document.

## Lorsque la correction automatique modifie un mot

Lorsque la correction automatique modifie un mot pendant la saisie, un petit bouton **Options de correction automatique** apparaît sous le point d'insertion. Il propose trois choix. Un lecteur d'écran annonce l'existence de ces choix lorsque le bouton apparaît, et la description du bouton indique comment les ouvrir. Vous pouvez aussi appuyer sur **Alt+Maj+F10** pour les ouvrir. Il s'agit de la commande **Menu des options de correction automatique**, qui se trouve dans la page Clavier des options, avec les autres commandes, et vous pouvez lui attribuer une autre touche à cet endroit.

- **Annuler la correction automatique** rétablit le mot tel que vous l'avez saisi. Il s'agit d'une seule étape : **Rétablir** refait la modification.
- Un choix qui arrête la modification. Il dépend de ce qui a changé le mot : **Arrêter le remplacement** retire l'entrée de votre liste de remplacements, **Conserver tel quel** ajoute un mot comportant deux majuscules (« THursday ») à la liste des mots qui les conservent, et **Arrêter la mise en majuscule** désactive la majuscule pour les noms de jours, la première lettre des phrases ou la première lettre des cellules de tableau partout, et pas seulement pour ce mot, et l'indique. Ce choix correspond au même commutateur que dans la boîte de dialogue Correction automatique. Il rétablit aussi le mot tel que vous l'avez saisi.
- **Options de correction automatique...** ouvre la boîte de dialogue Correction automatique.

L'onglet **Symboles mathématiques** de la boîte de dialogue Correction automatique comporte une option, **Remplacer les noms des symboles mathématiques pendant la frappe**, désactivée tant que vous ne l'activez pas. Lorsqu'elle est activée, une barre oblique inverse suivie d'un nom, comme \alpha, devient le symbole (α) dès que vous tapez une espace ou un signe de ponctuation après lui. Le nom doit commencer un mot, de sorte qu'un chemin de dossier tel que C:\temp\pi reste tel que vous l'avez saisi. L'onglet répertorie tous les noms. Lorsqu'un nom a été remplacé, le choix du bouton est **Arrêter le remplacement des noms mathématiques**, qui désactive l'option. JeffDeck et JeffPub modifient aussi ces noms ; JeffCrunch ne modifie rien dans une cellule.

Le bouton disparaît lorsque vous saisissez du texte, modifiez le document ou déplacez le point d'insertion.

## Activer ou désactiver les soulignements rouges

Cliquez sur **Révision > Vérifier l'orthographe pendant la frappe**. Ce choix figure aussi dans **Fichier > Options > Vérification**, et c'est le seul choix commun à toutes les applications JeffOffice. Vous pouvez également choisir d'ignorer les mots en MAJUSCULES et les mots contenant des chiffres, comme 3e. Ces deux types de mots sont ignorés par défaut.

## Vérifier la grammaire pendant la frappe

JeffWrite recherche également les erreurs de grammaire et de style évidentes dans le texte. Un problème reçoit un soulignement pointillé bleu. L'orthographe conserve son soulignement ondulé rouge, et un mot mal orthographié n'est jamais signalé comme problème de grammaire. Voici les erreurs recherchées :

- un mot répété (« the the »)
- « a » et « an » devant un son inadapté (« an test », « a hour »)
- une phrase commençant par une minuscule après un point
- « its » et « it's », « their » et « there », « your » et « you're », « then » et « than », « lose » et « loose », lorsque les mots qui les entourent rendent l'erreur évidente
- « could of » pour « could have »
- deux espaces consécutives à l'intérieur d'une phrase
- une espace avant une virgule, un point ou un autre signe qui se rattache au mot précédent
- aucune espace après la fin d'une phrase
- « alot », et « everyday » pour « every day » (« almost everyday »)
- des verbes qui ne s'accordent pas avec le sujet dans les cas évidents (« she don't », « they was », « it have », « everyone are », « there is many reasons »)
- une mauvaise forme de verbe (« did went », « has went », « can't hardly », « don't have no »)
- des mots confondus (« who's car », « an affect on », « less people », « irregardless », « can't breath », « weather » pour « whether », « chose » pour « choose », « advise » pour « advice »)
- « between you and I », « Me and him went », « more better » et « these thing »
- une virgule après l'année d'une date (« On June 5, 2020, we left »), une virgule après une ville et un État (« in Austin, Texas, the heat »), et un trait d'union dans un composé placé avant un nom (« a well-known author »)
- un « i » minuscule pour le pronom « I », et les jours et les mois écrits en minuscules

JeffWrite préfère manquer une faute plutôt que de signaler un texte correct. Une phrase sans soulignement bleu n'est donc pas la garantie qu'elle est juste.

Faites un clic droit sur le problème. Le menu indique la nature de l'erreur, puis propose une ou plusieurs suggestions. Cliquez sur une suggestion pour la mettre dans le texte, et appuyez sur Ctrl+Z pour l'annuler. **Ignorer ce problème** retire le soulignement à cet endroit précis, jusqu'à la fermeture de JeffWrite. Les mêmes mots ailleurs conservent leur soulignement, et une modification ailleurs dans le paragraphe ne le fait pas réapparaître. **Ignorer tout** retire le soulignement de tous les problèmes de ce message portant sur ces mots.

La vérification s'effectue sur votre ordinateur, sans connexion à Internet, en arrière-plan : la saisie n'est jamais ralentie, et un paragraphe est vérifié peu après que vous avez cessé de le modifier. Un paragraphe est vérifié jusqu'à ses 100 000 premiers caractères. Un document dont la vérification dépasse cette limite cesse d'être vérifié, et la barre d'état vous l'indique une seule fois ; la vérification orthographique continue de fonctionner.

**Langues vérifiées.** La grammaire n'est vérifiée qu'en anglais, sous toutes ses variantes régionales (américain, britannique, canadien, australien et les autres). Un texte dans une autre langue n'est vérifié que pour l'orthographe et ne reçoit aucun signalement grammatical. Un paragraphe est vérifié dans la langue qui lui est attribuée, et un texte sans langue est vérifié en anglais. Dans un paragraphe comportant plusieurs langues, seul l'anglais est vérifié, et le reste est ignoré. Le texte qu'un fichier marque « ne pas vérifier » est lui aussi ignoré, ainsi que les mots supprimés dans une modification suivie, le texte masqué et les résultats des champs (comme les numéros de page). La grammaire est vérifiée dans le texte du document, mais pas encore dans les tableaux, les en-têtes, les pieds de page ni les notes.

Pour la désactiver, cliquez sur **Révision > Vérifier la grammaire pendant la frappe**. Ce choix figure aussi dans **Fichier > Options > Vérification**. Il s'agit d'un choix commun à toutes les applications JeffOffice, identique dans toutes les fenêtres. Lorsqu'il est activé, le volet Orthographe (F7) parcourt les problèmes de grammaire après les fautes d'orthographe.

**Choisir ce qui est recherché.** Cliquez sur **Fichier > Options > Vérification > Paramètres de grammaire** pour choisir les types de problèmes : **Grammaire** (accords des verbes, mauvaise forme de verbe, « a » et « an »), **Ponctuation** (espaces, virgules et traits d'union superflus ou manquants), **Majuscules**, **Mots confondus** (mots qui se prononcent de la même façon), **Répétitions** et **Style**. **Style** est désactivé tant que vous ne l'activez pas. Il formule des suggestions et ne concerne pas les fautes : phrases de plus de 40 mots, voix passive, trois phrases consécutives commençant par le même mot, et formulations lourdes (« in order to », « due to the fact that »). Votre choix est conservé lorsque vous cliquez sur **OK** dans les options. Il s'applique immédiatement aux soulignements bleus et au volet Orthographe (F7) dans les fenêtres ouvertes de cette application, et aux autres applications JeffOffice à leur prochain démarrage.

**Ce qu'il détecte.** Des fautes qui ont une correction évidente, chacune avec la correction proposée sous forme de suggestion que vous pouvez accepter d'un seul clic. Un mot qui a besoin d'une apostrophe (« dont », « isnt », « Im », « I cant »). Des mots confondus (« it's » et « its » avant ou après un nom ou un verbe, « your » et « you're », « their » et « they're », « It is to hot » pour « too hot », « apart of » pour « a part of »). Un verbe qui ne s'accorde pas ou qui est à la mauvaise forme (« He do not know », « There was two cars », « I seen it », « could of » et « couldn't of » pour « could have », « suppose to »). Un nombre devant un nom au singulier (« two book »). Une expression dont un mot est erroné (« bare with me », « wreck havoc »). Des mots soudés (« eventhough », « infront »). Une phrase qui pose une question mais se termine par un point (« What do you want. »), une minuscule après un point d'interrogation ou un point d'exclamation, et un mot répété à cheval sur un saut de ligne. Lorsque **Style** est activé, il suggère aussi « anyway » pour « anyways » et « regarding » pour « in regards to ». Il ne signale que les cas nets, il laisse passer beaucoup de fautes, et il peut se tromper : lorsqu'une suggestion ne convient pas à votre phrase, choisissez Ignorer ce problème. Il ne vérifie pas les cas plus complexes, comme un verbe éloigné de son sujet.

## Langues

JeffWrite vérifie chaque passage de texte dans sa propre langue. Un fichier peut indiquer la langue de son texte, jusqu'à un seul mot, et JeffWrite en tient compte. Un texte sans indication est vérifié dans la langue du document. Le fichier fixe cette langue pour l'ensemble du document, et un nouveau document utilise l'anglais américain.

Un texte dans une langue pour laquelle JeffWrite ne dispose d'aucun dictionnaire n'est pas vérifié. Il en va de même pour un texte marqué « ne pas vérifier l'orthographe ».

**Définir la langue vous-même.** Sélectionnez le texte, puis cliquez sur **Révision > Langue > Définir la langue de vérification…** (ou cliquez sur la langue dans la barre d'état). Choisissez une langue, puis cliquez sur **OK**. Sélectionnez **Ne pas vérifier l'orthographe** pour laisser les noms ou les codes non vérifiés. Un fichier .docx conserve la langue et la marque avec le texte.

**Laisser JeffWrite la détecter pendant la saisie.** Lorsque vous marquez une pause après avoir saisi des phrases dans une autre langue que celle du document, par exemple des phrases françaises dans un document anglais, JeffWrite marque ces phrases comme étant dans cette langue. La barre d'état l'indique pendant quelques secondes, puis affiche la langue au point d'insertion. Les phrases que vous aviez écrites auparavant dans la langue du document ne sont pas modifiées. Cliquez sur **Annuler** si la détection s'est trompée : le paragraphe est alors laissé tel quel tant que le document reste ouvert. Seul le texte sans langue propre est analysé, de sorte qu'un texte que vous avez marqué, ou marqué « ne pas vérifier l'orthographe », n'est jamais modifié. Un nouveau paragraphe commencé avec Entrée est dans la langue du document ; si vous revenez à la langue du document après les phrases marquées, la marque est retirée de ce que vous saisissez. La détection ne fait rien pendant que le suivi des modifications est activé, et elle ne transforme jamais l'anglais (États-Unis) en anglais (Royaume-Uni), ni l'inverse. Elle n'utilise que les dictionnaires fournis avec JeffWrite, et rien n'est envoyé nulle part. Elle a besoin d'environ six mots différents pour se décider. La langue n'est pas enregistrée dans un fichier .rtf, et l'enregistrement dans ce format vous en avertit. Pour la désactiver, décochez **Détecter la langue pendant la frappe** dans **Fichier > Options > Avancé**.

Les 31 dictionnaires comprennent : l'anglais (américain, britannique, canadien et australien), l'espagnol (21 régions, dont le Mexique et l'Espagne), le français, l'allemand, l'italien, le néerlandais et le portugais (Brésil et Portugal).

## Ce qui n'est pas encore vérifié

Les soulignements rouges apparaissent dans le texte, dans les cellules des tableaux, ainsi que dans un en-tête, un pied de page ou une note de bas de page pendant que vous les modifiez. Ils n'apparaissent pas encore dans les zones de texte, mais le volet Orthographe les parcourt.

## Voir aussi

- [Bienvenue dans JeffWrite](start)
- [Imprimer](print)
