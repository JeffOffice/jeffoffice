# Vérifier l'orthographe
<!-- keywords: orthographe, vérification orthographique, correcteur orthographique, correcteur, faute, mot mal orthographié, soulignement rouge, soulignement ondulé, ligne ondulée, suggestions, ignorer, ignorer tout, ajouter au dictionnaire, dictionnaire personnalisé, dictionnaire, langue, vérification, F7, révision, vérifier l'orthographe pendant la frappe, majuscules, chiffres, grammaire, vérification grammaticale, style, soulignement bleu, ligne pointillée, vérifier la grammaire pendant la frappe -->

JeffWrite vérifie votre orthographe au fur et à mesure que vous tapez. Un mot absent du dictionnaire reçoit un soulignement ondulé rouge. La vérification s'effectue sur votre ordinateur, sans connexion à Internet, et elle connaît 31 langues et variantes régionales.

## Pendant la saisie

- Un soulignement ondulé rouge signifie que le dictionnaire ne contient pas le mot. Le mot peut tout de même être correct. Les noms propres et les mots récents manquent souvent. Les noms des applications JeffOffice (JeffWrite, JeffPub, JeffDeck, JeffOffice, JeffCrunch, JeffMail et JeffBase) et LLC ne sont jamais signalés, quelle que soit la langue, avec ou sans « s ».
- Le mot que vous êtes en train de saisir n'est pas vérifié tant que vous ne passez pas à la suite. Un mot à moitié saisi ne clignote donc pas.
- Les soulignements ne s'affichent qu'à l'écran. Ils ne sont jamais imprimés et n'apparaissent jamais dans un PDF.

Pour corriger un mot, faites un clic droit dessus. Le menu affiche ces choix au-dessus des choix habituels :

- Jusqu'à six **suggestions**, la meilleure en premier, en gras. Cliquez sur une suggestion pour remplacer le mot. Il s'agit d'une seule étape : **Ctrl+Z** l'annule.
- **Ignorer tout** laisse ce mot tel quel, à chaque endroit où il apparaît, jusqu'à la fermeture de JeffWrite.
- **Ajouter au dictionnaire** apprend définitivement le mot à JeffWrite. Le mot est stocké dans un petit fichier, dans votre dossier JeffOffice, et toutes les applications JeffOffice l'utilisent. Pour voir ou modifier votre liste de mots, reportez-vous à la section Vos propres mots, ci-dessous.

Si le dictionnaire ne propose aucune suggestion, le menu l'indique.

## Parcourir les fautes d'orthographe

Appuyez sur **F7** ou cliquez sur **Révision > Orthographe**. Le volet Orthographe s'ouvre à droite. Il affiche le premier mot mal orthographié après le point d'insertion, sélectionné dans votre texte, avec la ligne dans laquelle il se trouve et une liste de suggestions.

- **Modifier** remplace le mot par la suggestion choisie. Double-cliquez sur une suggestion pour obtenir le même résultat.
- **Tout modifier** fait de même pour chaque occurrence du mot dans les emplacements parcourus par le volet, énumérés ci-dessous. Il s'agit d'une seule étape : **Ctrl+Z** annule toutes les modifications, quel que soit leur emplacement. Une fois l'opération terminée, le volet indique le nombre de mots modifiés et le nombre d'emplacements concernés. Le texte, chaque zone de texte, chaque note et chaque en-tête ou pied de page comptent chacun pour un emplacement.
- **Ignorer** passe ce mot. Son soulignement rouge reste affiché.
- **Ignorer tout** et **Ajouter au dictionnaire** fonctionnent comme dans le menu du clic droit.

Le volet commence à l'endroit où se trouve le point d'insertion : dans le texte, ou dans la zone de texte, la note de bas de page, l'en-tête ou le pied de page que vous modifiez. Il parcourt d'abord le texte du document, tableaux compris, puis les zones de texte, puis les notes de bas de page, puis les en-têtes et pieds de page. Lorsqu'un mot se trouve dans une zone de texte, une note de bas de page, un en-tête ou un pied de page, JeffWrite ouvre cet élément en modification, comme le fait Rechercher. Un en-tête ou un pied de page qu'aucune page n'affiche est ignoré, et Tout modifier le laisse également tel quel. À partir du point d'insertion, le volet va jusqu'à la fin de cet emplacement, puis continue dans les autres dans l'ordre indiqué, puis reprend depuis le début jusqu'à l'endroit où il a commencé. **Modifier** est une étape annulable, et **Tout modifier** parcourt chaque emplacement du volet et constitue également une seule étape. Un mot figurant dans une note de fin peut être ignoré ou ajouté, mais pas modifié. Lorsqu'il n'en reste plus aucun, le volet indique que la vérification orthographique est terminée. Une fois l'orthographe vérifiée, il passe aux problèmes de grammaire et de style (voir Vérifier la grammaire, ci-dessous).

## Compter les erreurs dans la barre d'état

La barre d'état indique le nombre d'erreurs d'orthographe et de grammaire du document, par exemple **3 erreurs de vérification**. Cliquez dessus pour sélectionner l'erreur suivante après le point d'insertion. Lorsque vous atteignez la dernière, un clic vous ramène à la première.

JeffWrite compte les erreurs au fil de votre travail, progressivement, et ne revérifie que les paragraphes que vous modifiez. Dans un long document, le nombre s'affiche avec un signe plus, par exemple **120+ erreurs de vérification**, jusqu'à ce que chaque paragraphe ait été vérifié. Un mot signalé à la fois par la vérification orthographique et par la vérification grammaticale est compté deux fois. Les erreurs de grammaire sont comptées pour les paragraphes déjà examinés par la vérification grammaticale, si bien que ce nombre peut augmenter au fil du défilement. Le compteur est masqué lorsque la vérification orthographique et la vérification grammaticale sont toutes deux désactivées.

## Vos propres mots

Cliquez sur **Fichier > Options > Vérification > Dictionnaire personnalisé** pour afficher et modifier vos mots. La boîte de dialogue comporte deux listes, chacune avec une zone Rechercher pour les filtrer :

- Les **Mots ajoutés** sont les mots que vous avez enseignés à JeffWrite. Ils sont acceptés dans toutes les langues.
- Les **Mots exclus** sont des mots que vous voulez voir signalés comme fautifs, même si un dictionnaire les accepte, par exemple un mot que vous tapez toujours mal. Ils sont signalés partout où ils apparaissent, quelle que soit leur casse, et ne sont jamais proposés comme suggestion. Un mot exclu désigne ce mot exact, et non ses autres formes : exclure « maison » ne signale pas « maisons ». Ajouter un mot à votre dictionnaire, depuis le volet, le menu du clic droit ou la boîte de dialogue, le retire de la liste des mots exclus. **Ignorer tout** fonctionne toujours sur un mot exclu jusqu'à la fermeture du programme.

Saisissez un mot, puis cliquez sur **Ajouter**, ou sélectionnez des mots et cliquez sur **Supprimer**. Un mot ne figure que dans une seule liste à la fois : l'ajouter à l'une le retire de l'autre. **Importer** lit les mots d'un fichier texte brut, un mot par ligne, et **Exporter** écrit la liste dans le même type de fichier (UTF-8). Une ligne contenant un espace ou un caractère de commande, ou dépassant 100 lettres, est ignorée, et la boîte de dialogue indique combien de lignes ont été écartées. Une liste peut atteindre 1 Mo de texte. Rien ne change tant que vous n'avez pas cliqué sur **OK**. Les listes vous appartiennent, sont identiques dans toutes les applications JeffOffice et ne sont jamais enregistrées dans un document.

## Lorsque la correction automatique modifie un mot

Lorsque la correction automatique modifie un mot pendant la saisie, un petit bouton **Options de correction automatique** apparaît sous le point d'insertion. Il propose trois choix. Un lecteur d'écran annonce la présence de ces choix lorsque le bouton apparaît, et la description du bouton indique comment les ouvrir. Vous pouvez aussi appuyer sur **Alt+Maj+F10** pour les ouvrir. Il s'agit de la commande **Menu des options de correction automatique**, qui se trouve dans la page Clavier des options, avec les autres commandes, et vous pouvez lui attribuer une autre touche à cet endroit.

- **Annuler la correction automatique** rétablit le mot tel que vous l'avez saisi. Il s'agit d'une seule étape : **Rétablir** applique de nouveau la modification.
- Un choix qui arrête la modification, selon ce qui a changé le mot : **Arrêter le remplacement** retire l'entrée de votre liste de remplacement, **Conserver tel quel** ajoute à la liste des mots conservés un mot comportant deux majuscules (« JEudi »), et **Arrêter la mise en majuscule** désactive partout la majuscule des noms de jours, de la première lettre des phrases ou de la première lettre des cellules de tableau, et non seulement pour ce mot, et l'indique (c'est le même commutateur que dans la boîte de dialogue Correction automatique). Il rétablit aussi le mot tel que vous l'avez saisi.
- **Options de correction automatique...** ouvre la boîte de dialogue Correction automatique.

L'onglet **Symboles mathématiques** de la boîte de dialogue Correction automatique comporte une option, **Remplacer les noms des symboles mathématiques pendant la saisie**, désactivée tant que vous ne l'activez pas. Lorsqu'elle est activée, une barre oblique inverse suivie d'un nom, comme \alpha, devient le symbole (α) lorsque vous tapez une espace ou un signe après lui. Le nom doit commencer un mot, de sorte qu'un chemin d'accès tel que C:\temp\pi reste tel que vous l'avez saisi. L'onglet répertorie tous les noms. Lorsqu'un nom a été remplacé, le choix du bouton est **Arrêter le remplacement des noms mathématiques**, qui désactive l'option. JeffDeck et JeffPub les modifient également ; JeffCrunch ne modifie rien dans une cellule.

Le bouton disparaît dès que vous tapez, modifiez le texte ou déplacez le point d'insertion.

## Activer ou désactiver les soulignements rouges

Cliquez sur **Révision > Vérifier l'orthographe pendant la frappe**. Ce même choix se trouve dans **Fichier > Options > Vérification**, et c'est le seul choix commun à toutes les applications JeffOffice. Vous pouvez également choisir d'ignorer les mots en MAJUSCULES et les mots contenant des chiffres, comme 3e. Ces deux options sont ignorées par défaut.

## Vérifier la grammaire pendant la frappe

JeffWrite recherche aussi les erreurs de grammaire et de style évidentes dans le texte. Un problème reçoit un soulignement bleu pointillé. L'orthographe conserve son soulignement ondulé rouge, et un mot mal orthographié n'est jamais signalé comme problème de grammaire. Voici les erreurs recherchées :

- un mot répété (« the the »)
- « a » et « an » devant le mauvais son (« an test », « a hour »)
- une phrase qui commence par une minuscule après un point
- « its » et « it's », « their » et « there », « your » et « you're », « then » et « than », « lose » et « loose », lorsque les mots qui les entourent rendent l'erreur évidente
- « could of » pour « could have »
- deux espaces de suite à l'intérieur d'une phrase
- une espace avant une virgule, un point ou un autre signe qui se rattache au mot précédent
- aucune espace après la fin d'une phrase
- « alot », et « everyday » pour « every day » (« almost everyday »)
- des verbes qui ne s'accordent pas avec le sujet dans les cas évidents (« she don't », « they was », « it have », « everyone are », « there is many reasons »)
- la mauvaise forme d'un verbe (« did went », « has went », « can't hardly », « don't have no »)
- des mots confondus (« who's car », « an affect on », « less people », « irregardless », « can't breath », « weather » pour « whether », « chose » pour « choose », « advise » pour « advice »)
- « between you and I », « Me and him went », « more better » et « these thing »
- une virgule après l'année d'une date (« On June 5, 2020, we left »), une virgule après une ville et un État (« in Austin, Texas, the heat »), et un trait d'union dans un composé placé devant un nom (« a well-known author »)
- un « i » minuscule pour le mot « I », et les jours et les mois écrits en minuscules

Il préfère laisser passer une erreur plutôt que de signaler un texte correct. Une phrase sans soulignement bleu n'est donc pas une garantie qu'elle est correcte.

Faites un clic droit sur le problème. Le menu indique la nature de l'erreur, puis propose une ou plusieurs suggestions. Cliquez sur une suggestion pour l'insérer dans le texte, et appuyez sur Ctrl+Z pour l'annuler. **Ignorer ce problème** retire le soulignement à cet endroit seulement, jusqu'à la fermeture de JeffWrite. Les mêmes mots ailleurs conservent leur soulignement, et modifier un autre endroit du paragraphe ne le fait pas réapparaître. **Ignorer tout** retire le soulignement de tous les problèmes ayant ce message sur ces mots.

La vérification s'effectue sur votre ordinateur, sans connexion à Internet, en arrière-plan : la saisie n'est jamais interrompue, et un paragraphe est vérifié peu après que vous avez cessé de le modifier. Un paragraphe est vérifié jusqu'à ses 100 000 premiers caractères. Un document qui demande plus de vérifications que la limite cesse d'être vérifié, et la barre d'état vous le signale une seule fois ; la vérification orthographique continue de fonctionner.

**Langues vérifiées.** La grammaire n'est vérifiée qu'en anglais, dans toutes les variantes régionales (américain, britannique, canadien, australien et les autres). Un texte dans une autre langue n'est vérifié que pour l'orthographe, et ne reçoit aucun signalement grammatical. Un paragraphe est vérifié selon la langue qui lui est attribuée, et un texte sans langue est vérifié en anglais. Dans un paragraphe comportant plusieurs langues, seul l'anglais est vérifié et le reste est ignoré. Le texte que le fichier marque « ne pas vérifier l'orthographe » est ignoré, de même que les mots supprimés dans une modification suivie, le texte masqué et les résultats des champs (comme les numéros de page). La grammaire est vérifiée dans le texte du document, mais pas encore dans les tableaux, les en-têtes, les pieds de page et les notes.

Pour la désactiver, cliquez sur **Révision > Vérifier la grammaire pendant la frappe**. Ce choix se trouve également dans **Fichier > Options > Vérification**. Il s'agit d'un choix commun à toutes les applications JeffOffice, identique dans toutes les fenêtres. Lorsqu'il est activé, le volet Orthographe (F7) parcourt les problèmes de grammaire après les fautes d'orthographe.

**Choisir les types recherchés.** Cliquez sur **Fichier > Options > Vérification > Paramètres de grammaire** pour choisir les types de problèmes : **Grammaire** (verbes qui ne s'accordent pas, mauvaise forme d'un verbe, « a » et « an »), **Ponctuation** (espaces, virgules et traits d'union superflus ou manquants), **Majuscules**, **Mots confondus** (mots qui se prononcent de la même façon), **Répétition**, et **Style**. L'option **Style** est désactivée tant que vous ne l'activez pas. Elle formule des suggestions et ne signale pas des fautes : phrases de plus de 40 mots, voix passive, trois phrases de suite commençant par le même mot, et formules verbeuses (« in order to », « due to the fact that »). Le choix est conservé lorsque vous cliquez sur **OK** dans les Options. Il s'applique immédiatement aux soulignements bleus et au volet Orthographe (F7) dans les fenêtres ouvertes de cette application, et aux autres applications JeffOffice à leur prochain démarrage.

**Ce qui est détecté.** Les étourderies qui ont une correction évidente, chacune avec la correction en suggestion, à accepter en un clic. Un mot qui demande une apostrophe (« dont », « isnt », « Im », « I cant »). Des mots confondus (« it's » et « its » avant ou après un nom ou un verbe, « your » et « you're », « their » et « they're », « It is to hot » pour « too hot », « apart of » pour « a part of »). Un verbe qui ne s'accorde pas ou qui est mal conjugué (« He do not know », « There was two cars », « I seen it », « could of » et « couldn't of » pour « could have », « suppose to »). Un nombre devant un nom au singulier (« two book »). Une expression comportant un mot erroné (« bare with me », « wreck havoc »). Des mots soudés (« eventhough », « infront »). Une phrase qui pose une question mais se termine par un point (« What do you want. »), une minuscule après un point d'interrogation ou un point d'exclamation, et un mot répété à cheval sur deux lignes. Avec l'option **Style** activée, elle suggère également « anyway » pour « anyways » et « regarding » pour « in regards to ». Elle ne signale que les cas clairs : elle en manque donc beaucoup, et peut se tromper. Lorsqu'une suggestion ne convient pas à votre phrase, choisissez Ignorer ce problème. Elle ne traite pas les cas plus complexes, comme un verbe éloigné de son sujet.

## Langues

JeffWrite vérifie chaque passage de texte selon sa propre langue. Un fichier peut indiquer la langue de son texte, jusqu'à un seul mot, et JeffWrite en tient compte. Un texte qui ne précise rien est vérifié dans la langue propre au document. Le fichier indique cette langue pour l'ensemble du document, et un nouveau document utilise l'anglais américain.

Un texte dans une langue pour laquelle JeffWrite ne dispose d'aucun dictionnaire n'est pas vérifié. Il en va de même pour un texte que le fichier marque « ne pas vérifier l'orthographe ». Vous ne pouvez pas encore modifier la langue d'un texte dans JeffWrite, mais la langue indiquée par le fichier est conservée.

Les 31 dictionnaires comprennent l'anglais (américain, britannique, canadien et australien), l'espagnol (21 variantes régionales, dont le Mexique et l'Espagne), le français, l'allemand, l'italien, le néerlandais et le portugais (Brésil et Portugal).

## Ce qui n'est pas encore vérifié

Les soulignements rouges s'affichent dans le texte, dans les cellules des tableaux, ainsi que dans un en-tête, un pied de page ou une note de bas de page pendant que vous les modifiez. Ils ne s'affichent pas encore dans les zones de texte, mais le volet Orthographe les parcourt.

## Voir aussi

- [Bienvenue dans JeffWrite](start)
- [Imprimer](print)
