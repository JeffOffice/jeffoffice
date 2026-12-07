# Notes, commentaires et liens
<!-- keywords: supprimer les liens hypertextes, supprimer l'aspect lien, déplacer la note, dimensionner la note, redimensionner la note, zone de note, rétablir la taille de la note, clavier, langue, langue de vérification, définir la langue, ne pas vérifier l'orthographe, traduire, traduction, libretranslate, volet commentaires, nouveau commentaire, répondre, résoudre, rouvrir, fil, commentaire précédent, commentaire suivant, afficher les commentaires, convertir les notes en commentaires, convertir les commentaires en notes, orthographe, vérifier l'orthographe, mal orthographié, F7, ignorer tout, remplacer tout, ajouter au dictionnaire, dictionnaire des synonymes, synonymes, liste de mots, note, notes, commentaire, commentaires, pointer, repère rouge, coin, nouvelle note, modifier la note, supprimer la note, afficher la note, masquer la note, afficher toutes les notes, lien, liens, lien hypertexte, adresse, page web, e-mail, emplacement dans ce classeur, Ctrl+K, Ctrl+clic, info-bulle, ouvrir le lien, supprimer le lien, conversation, statistiques du classeur, compter, cellules, formules, graphiques, tableaux croisés dynamiques, accessibilité, texte de remplacement, cellules fusionnées, fichiers récents -->

## Notes

Une **note** est une courte phrase associée à une cellule. Une cellule qui en contient une affiche un petit repère rouge dans son coin supérieur droit. Placez le pointeur sur la cellule : la note apparaît à côté d'elle ; éloignez le pointeur, et elle disparaît.

Pour ajouter une note à une cellule, sélectionnez-la puis utilisez **Révision > Nouvelle note** (ou appuyez sur **Maj+F2**). Saisissez le texte, puis cliquez sur **OK**. Sur une cellule qui a déjà une note, la même commande affiche **Modifier la note**. Si vous effacez le texte, la note disparaît.

- **Supprimer la note** supprime les notes des cellules sélectionnées.
- **Afficher ou masquer la note** garde en permanence la note des cellules sélectionnées sur la feuille, dans une zone à côté de chaque cellule, ou la masque à nouveau.
- **Afficher toutes les notes** fait de même pour toutes les notes de la feuille ; le bouton affiche alors **Masquer toutes les notes**.
- **Note précédente** et **Note suivante** passent d'une cellule contenant une note à la suivante.
- **Déplacer ou redimensionner la note** déplace ou redimensionne au clavier la zone d'une note affichée. Sélectionnez la cellule, puis utilisez la commande (**Révision > Notes**, ou clic droit sur la cellule). Les **touches fléchées** déplacent alors la zone de 10 pixels ; **Maj avec une touche fléchée** la rend plus large, plus étroite, plus haute ou plus basse de 10 pixels ; **Ctrl** (**Option** sur Mac) réduit le pas à 1 pixel. Les combinaisons avec Alt ou Méta (ou Commande sur Mac) ne font rien pendant ce temps, et toute autre commande, un changement de feuille, une opération Annuler ou Rétablir fait abandonner la zone. **Entrée** conserve la zone à son emplacement, comme une seule étape que vous pouvez annuler, et **Échap** l'abandonne. Un lecteur d'écran annonce la position de la zone après chaque touche, en pixels à 100 % de zoom (distance horizontale et verticale depuis le coin supérieur gauche de la cellule, puis largeur et hauteur de la zone), et l'annonce lorsque vous relâchez une touche maintenue enfoncée, et non à chaque répétition ; il annonce aussi quand la zone est conservée ou abandonnée. Une zone mesure au maximum 640 pixels de large et 480 de haut, et commence à moins de 1 000 pixels de sa cellule, comme lorsque vous la faites glisser. Faire glisser la zone ou ses huit poignées avec le pointeur produit le même résultat.
- **Rétablir la taille de la note** remet la zone de la note à sa valeur par défaut : à côté de la cellule, aussi grande que l'exigent ses mots.

Chacune de ces actions est une étape que vous pouvez annuler. Une note suit sa cellule lorsque des lignes ou des colonnes sont insérées ou supprimées, et lorsque des cellules sont triées. **Effacer tout** supprime les notes et les commentaires des cellules qu'il efface.

Une cellule peut aussi contenir une conversation de **commentaires**, avec des réponses. Voir la partie suivante.

Les notes peuvent être enregistrées dans un classeur .xlsx, un classeur .ods et un classeur .xls. Un classeur ouvert à partir d'un fichier .ods ou .xls affiche ses notes, et vous pouvez les ajouter, les modifier, les déplacer et les supprimer comme dans un classeur .xlsx. La date d'une note .ods n'est pas conservée lorsque JeffCrunch enregistre. Une conversation de commentaires enregistrée au format .ods ou .xls devient une simple note avec son texte, et reste une simple note lorsque ce fichier est ouvert. Un fichier .xls conserve la distance d'une zone de note par rapport à sa cellule sous une taille fixe ; une zone située loin dans une cellule large peut donc se décaler légèrement. Un classeur ouvert à partir d'un fichier texte ne reprend pas les notes.

## Commentaires

Un **commentaire** ressemble à une note, mais il lance un **fil** : d'autres personnes peuvent y répondre, et l'une d'elles peut marquer le fil comme **résolu** une fois la question réglée. Chaque commentaire indique son auteur et sa date. Une cellule contenant un fil affiche le même repère rouge qu'une cellule contenant une note. Placez le pointeur sur la cellule pour lire le fil entier, chaque réponse étant placée sous le commentaire auquel elle répond. Un fil résolu commence par le mot **Résolu**.

Sous l'onglet **Révision**, dans le groupe **Commentaires** :

- **Nouveau commentaire** (**Ctrl+Maj+F2**) lance un fil sur la cellule sélectionnée. Saisissez le texte, puis cliquez sur **OK**. Cela fonctionne sur une cellule qui n'a ni note ni commentaire.
- **Répondre** ajoute votre texte au fil de la cellule sélectionnée.
- **Résoudre le fil** marque le fil comme terminé. Le même bouton affiche alors **Rouvrir le fil**, qui le rouvre.
- **Supprimer le commentaire** supprime les fils des cellules sélectionnées.
- **Commentaire précédent** et **Commentaire suivant** passent d'une cellule contenant un fil à la suivante.
- **Afficher les commentaires** ouvre le volet **Commentaires** à côté de la feuille. Il liste chaque fil de la feuille sous forme de carte : la cellule, chaque commentaire avec son auteur et son heure, et les boutons **Répondre**, **Résoudre** ou **Rouvrir**, et **Supprimer**. **Atteindre** va à la cellule. Le volet suit chaque modification, y compris l'annulation.
- **Convertir les notes en commentaires** transforme chaque note simple de la feuille en fil d'un seul commentaire. **Convertir les commentaires en notes** retransforme chaque fil en note. Une note n'a pas de réponses : les commentaires d'un fil deviennent donc une seule note contenant tout leur texte, et JeffCrunch demande confirmation avant de le faire pour un fil ayant des réponses.

Chacune de ces actions est une étape que vous pouvez annuler.

Les programmes incapables d'afficher les fils montrent une simple note à la place. JeffCrunch conserve cette note, avec le texte du fil, à chaque enregistrement. Les fils, les réponses et leurs auteurs restent tels qu'ils étaient lorsque vous enregistrez le classeur puis le rouvrez. Un fil de plus de 500 commentaires est affiché et conservé, mais JeffCrunch n'y ajoute rien et ne le modifie pas.

Les commentaires sont enregistrés dans un classeur .xlsx. Un classeur ouvert à partir d'un ancien type de fichier, ou d'un fichier texte, ne conserve ses commentaires qu'après l'avoir enregistré au format de classeur .xlsx.

## Liens

Un **lien** vous envoie quelque part lorsque vous le suivez : vers une page web, vers un fichier, vers une adresse e-mail, ou vers un emplacement de ce classeur (une cellule, des cellules ou un nom).

Pour ajouter un lien à une cellule, sélectionnez-la puis utilisez **Insertion > Lien** (ou appuyez sur **Ctrl+K**). Choisissez la destination, saisissez l'adresse ou l'emplacement (ou choisissez l'un des fichiers ouverts récemment dans **Ou un fichier récent**), et si vous le souhaitez, le texte que la cellule doit afficher ainsi qu'une **info-bulle**. Sur une cellule qui a déjà un lien, la même commande affiche **Modifier le lien**. **Supprimer le lien** retire les liens des cellules sélectionnées. **Supprimer les liens hypertextes** (dans le menu **Effacer** de l'onglet Accueil, et dans le menu contextuel d'une cellule contenant un lien) retire les liens et aussi l'aspect qu'un lien donne à sa cellule, sa couleur bleue et son soulignement, pour qu'elle ne s'affiche plus comme un lien. Le reste de la cellule est conservé : son remplissage, son format de nombre, ses bordures, son alignement et sa police propre. Une cellule que vous avez mise en bleu et soulignée à la main, sans le style Lien hypertexte, garde cet aspect. Ces deux actions sont des étapes que vous pouvez annuler, et une feuille protégée qui n'autorise pas les liens les refuse. Les liens et leur aspect sont enregistrés avec le classeur, dans tous les formats qui gèrent les liens.

Placez le pointeur sur une cellule contenant un lien pour voir sa destination. Pour le suivre, maintenez **Ctrl** enfoncée et cliquez sur la cellule, ou sélectionnez la cellule et utilisez **Ouvrir le lien** dans le menu contextuel. Un simple clic ne fait que sélectionner la cellule.

JeffCrunch n'ouvre jamais rien de lui-même. Une page web ou une adresse e-mail s'ouvre dans votre programme habituel lorsque vous suivez son lien. Un lien vers un fichier, ou vers un autre type d'adresse, vous demande d'abord confirmation. Un lien qui exécuterait un script n'est jamais ouvert.

Un lien suit sa cellule lorsque des lignes ou des colonnes sont insérées ou supprimées, et lorsque des cellules sont triées ; il est enregistré avec le classeur.

## Statistiques du classeur

**Statistiques du classeur** (onglet **Révision**) compte le contenu du classeur : le nombre de **Feuilles**, de **Cellules contenant des données** (cellules qui contiennent un nombre, un texte ou une formule), de **Formules**, de **Graphiques** et de **Tableaux croisés dynamiques**. Les feuilles supprimées ne sont pas comptées. Les mêmes chiffres figurent dans la page **Infos** de l'onglet Fichier.

## Orthographe

**Orthographe** (onglet **Révision**, ou **F7**) vérifie les mots de vos cellules de texte, un mot erroné à la fois. Si vous avez sélectionné plusieurs cellules, seules celles-ci sont vérifiées ; sinon, c'est toute la feuille. Les formules, les nombres et les dates ne sont pas examinés.

La fenêtre affiche le mot absent du dictionnaire, une zone nommée **Remplacer par** avec la meilleure suggestion, et une liste d'autres suggestions. Choisissez une suggestion ou saisissez votre propre mot, puis choisissez :

- **Remplacer** met le nouveau mot à la place de l'erroné dans cette cellule. Chaque remplacement est une étape que vous pouvez annuler.
- **Remplacer tout** le met à la place du même mot dans toutes les cellules vérifiées, en une seule étape que vous pouvez annuler.
- **Ignorer** laisse le mot tel quel cette fois-ci. **Ignorer tout** le laisse tel quel partout jusqu'à la fermeture de JeffCrunch.
- **Ajouter** place le mot dans votre dictionnaire personnel, afin qu'il ne soit plus jamais signalé. Votre dictionnaire est partagé avec les autres applications JeffOffice.

**Fichier > Options > Vérification** détermine si les mots en majuscules et les mots contenant des chiffres sont vérifiés. JeffCrunch vérifie dans la langue de son affichage, s'il dispose d'un dictionnaire pour cette langue, et en anglais américain sinon.

Pendant la saisie dans une cellule, un mot absent du dictionnaire est souligné d'un trait rouge ondulé. Faites un clic droit sur le mot pour choisir une correction, ou pour sélectionner **Ignorer tout** ou **Ajouter au dictionnaire**. Les cellules de la grille ne sont pas soulignées, et une entrée commençant par un signe égal n'est jamais vérifiée. Pour afficher, modifier, importer ou exporter votre liste de mots ajoutés, et pour lister les mots toujours signalés comme erronés, cliquez sur **Fichier > Options > Vérification > Dictionnaire personnalisé**. Vos listes sont les mêmes dans toutes les applications JeffOffice.

## Définir la langue de certaines cellules

L'orthographe vérifie chaque cellule dans sa propre langue. Pour la modifier, sélectionnez les cellules puis cliquez sur **Définir la langue de vérification** dans le groupe **Langue** de l'onglet **Révision**. Choisissez la langue dans la liste, puis cliquez sur **OK**. Une cellule à laquelle vous n'avez rien attribué est vérifiée dans la langue du classeur entier, si vous en avez défini une, et sinon dans la langue définie dans **Fichier > Options**.

Pour définir la langue de tout le classeur d'un coup, cochez **Utiliser pour tout le classeur** dans cette boîte avant de cliquer sur **OK**. Une cellule qui a sa propre langue la conserve. **Annuler** annule ce choix. **Ne pas vérifier l'orthographe** n'est pas proposé avec cette option, car ce repère concerne les cellules sélectionnées.

Un classeur OpenDocument (.ods) conserve la langue de chaque cellule et celle du classeur. Un classeur .xlsx la conserve aussi, à un endroit que les autres programmes ignorent. Un fichier .xls n'a pas d'emplacement pour elle, et un fichier .csv ne contient aucune mise en forme : une copie dans l'un de ces formats ne conserve donc pas la langue. La question d'enregistrement et **Vérifier la compatibilité** vous en informent.

## Exclure certaines cellules de la vérification

Certains textes ne doivent pas être vérifiés : un code, un nom ou une ligne dans une langue inventée. Sélectionnez les cellules puis cliquez sur **Ne pas vérifier l'orthographe** dans le groupe **Langue**. **Orthographe** et les traits rouges ondulés de la cellule les ignorent. Cliquez à nouveau dessus pour que les cellules soient à nouveau vérifiées. Un fichier .ods et un classeur .xlsx conservent ce repère. Un fichier .xls ne le conserve pas.

## Traduire un texte

1. Sélectionnez les cellules, ou une partie des mots que vous saisissez dans une cellule. Le texte des cellules sélectionnées est envoyé ligne par ligne.
2. Cliquez sur **Traduire** dans le groupe **Langue**.
3. Choisissez la langue de traduction.
4. Cliquez sur **OK**.

Votre navigateur web ouvre alors un service de traduction nommé LibreTranslate, avec votre texte. Rien n'est envoyé tant que vous ne cliquez pas sur **OK**. Vous pouvez modifier l'adresse du service dans la zone prévue, par exemple pour utiliser un service que vous hébergez vous-même. Seules les adresses web sécurisées (https) sont utilisées, ainsi que les adresses http de cet ordinateur. 5 000 lettres au maximum sont envoyées.

## Dictionnaire des synonymes

**Dictionnaire des synonymes** (onglet **Révision**, ou **Maj+F7**) trouve des mots dont le sens est presque identique à celui d'un mot de la cellule. Il recherche le premier mot du texte de la cellule où vous vous trouvez. Saisissez un autre mot dans **Rechercher** et appuyez sur **Entrée** pour rechercher celui-ci à la place. Choisissez un mot dans la liste et cliquez sur **Remplacer**, ou double-cliquez dessus. Le mot de la cellule est remplacé, et une majuscule initiale est conservée. **Rechercher** cherche le mot que vous avez choisi, pour suivre une chaîne de sens. La liste de mots fonctionne en anglais.

## Vérifier l'accessibilité

**Vérifier l'accessibilité** (onglet **Révision**) ouvre une petite fenêtre qui liste les éléments du classeur difficiles à utiliser pour certains lecteurs, ou à restituer pour un lecteur d'écran (un programme qui lit l'écran à voix haute). Chaque ligne commence par **Erreur**, **Avertissement** ou **Conseil**. Cliquez sur une ligne pour aller à la cellule.

Elle recherche :

- Un graphique ou une image sans **texte de remplacement** (les mots qui décrivent ce qu'il montre). C'est une erreur.
- Un tableau sans ligne d'en-tête, dont les colonnes n'ont donc pas de noms. C'est une erreur.
- Des **cellules fusionnées**, difficiles à parcourir au clavier. C'est un avertissement.
- Un texte difficile à lire sur la couleur de fond, comme un texte gris clair sur fond blanc. JeffCrunch mesure à quel point le texte se détache du remplissage. Un petit texte doit atteindre un rapport d'au moins 4,5 pour 1, et un grand texte (18 points, ou 14 points en gras) un rapport de 3 pour 1. Elle indique la première cellule de chaque combinaison de police et de remplissage. C'est un avertissement.
- Une feuille qui porte encore le nom qui lui a été donné, comme Feuil1. C'est un conseil.

Cliquez sur **Vérifier à nouveau** après avoir apporté des modifications.
