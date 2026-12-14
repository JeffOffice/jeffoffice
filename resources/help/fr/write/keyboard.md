# Utiliser JeffWrite au clavier
<!-- keywords: clavier, raccourcis, touches, raccourcis clavier, touches de raccourci, info-touches, ctrl, alt, naviguer, déplacer, sélectionner, point d'insertion, curseur, personnaliser le clavier, modifier les raccourcis, réaffecter les touches, rétablir les touches, touche pour un style, touche pour un symbole -->

Vous pouvez tout faire dans JeffWrite au clavier. Cette page répertorie les touches.

## Déplacer et sélectionner

- **Touches fléchées** déplacent le point d'insertion. Le **point d'insertion** est le trait clignotant qui indique où s'écrit le texte.
- **Ctrl+Gauche** et **Ctrl+Droite** déplacent d'un mot.
- **Début** et **Fin** déplacent au début et à la fin d'une ligne. **Ctrl+Début** et **Ctrl+Fin** déplacent au début et à la fin du document.
- **Page précédente** et **Page suivante** déplacent d'un écran de texte.
- Maintenez **Maj** avec l'une de ces touches pour sélectionner le texte pendant le déplacement.
- **Ctrl+A** sélectionne tout.
- **F8** active le **mode Extension**, et la barre d'état affiche « Étendre la sélection ». Les touches fléchées, **Début**, **Fin**, **Page précédente**, **Page suivante** et un clic de souris sélectionnent alors le texte au fur et à mesure, sans avoir à maintenir Maj. Appuyez de nouveau sur **F8** pour sélectionner le mot où le mode a commencé. Appuyez encore pour la phrase, encore pour le paragraphe, et encore pour le document entier. **Maj+F8** revient d'une étape en arrière. **Échap** désactive le mode Extension et conserve la sélection. La saisie, **Couper** ou une mise en forme comme **Gras** désactivent également ce mode et s'appliquent à la sélection.

## Saisir et supprimer

- **Entrée** crée un nouveau paragraphe. **Maj+Entrée** crée une nouvelle ligne dans le même paragraphe.
- **Ctrl+Entrée** insère un saut de page.
- **Échap** ferme un en-tête ou un pied de page en cours de modification, et quitte une note de bas de page en cours de modification pour revenir au texte.
- **Tab** insère une tabulation. Dans une liste, il fait passer l'élément à un niveau inférieur. **Maj+Tab** le fait remonter d'un niveau.
- **Retour arrière** et **Suppr** suppriment du texte. Maintenez **Ctrl** pour supprimer un mot.
- **Ctrl+F3** coupe le texte sélectionné et le place dans le **Presse-papiers spécial**, un conteneur qui rassemble plusieurs coupures les unes après les autres. **Ctrl+Maj+F3** colle tout le contenu du Presse-papiers spécial, dans l'ordre où il a été coupé, en une seule opération, puis le vide. Le Presse-papiers spécial conserve ses coupures, avec leur mise en forme, jusqu'à ce que vous les colliez ou que vous fermiez JeffWrite.

## Accéder au ruban

Appuyez sur **Alt** pour afficher une lettre sur chaque onglet. Appuyez sur la lettre pour ouvrir l'onglet, puis sur les lettres qui apparaissent pour atteindre un bouton. Appuyez sur **Échap** pour revenir en arrière. **F6** fait passer le clavier du ruban à la page.

## Choisir vos propres touches de raccourci

Vous pouvez modifier les touches de n'importe quelle commande, ou attribuer une touche à une commande qui n'en a pas. Cliquez sur **Fichier > Options**, puis sur l'onglet **Personnaliser**.

1. Saisissez dans la zone **Rechercher** pour trouver une commande par son nom ou par ses touches. La liste est regroupée par onglets du ruban, et chaque commande affiche ses touches. Les commandes absentes du ruban sont répertoriées sous **Autres**.
2. Cliquez sur la commande. Ses touches sont listées sous **Touches de cette commande**.
3. Cliquez dans la zone **Appuyez sur les nouvelles touches**, puis appuyez sur les touches souhaitées, par exemple **Ctrl+Maj+B**. Cliquez ensuite sur **Attribuer**. Une commande peut avoir jusqu'à quatre touches.
4. Pour retirer une touche, cliquez dessus dans la liste, puis cliquez sur **Supprimer**.

Si une autre commande utilise déjà les touches saisies, JeffWrite indique laquelle. Cliquez sur **Réaffecter** pour attribuer ces touches à cette commande ; l'autre commande les perd alors. Rien ne change tant que vous ne cliquez pas sur **OK**. Ensuite, chaque fenêtre JeffWrite ouverte utilise vos touches, ainsi que toute fenêtre que vous ouvrirez plus tard. Les info-bulles, les menus et le tableau des raccourcis ci-dessous affichent vos touches.

**Rétablir une** remet les touches habituelles de la commande choisie. **Tout rétablir** remet les touches habituelles de toutes les commandes. JeffWrite ne conserve que les commandes dont vous avez modifié les touches : une commande que vous n'avez jamais modifiée reçoit donc les meilleures touches qu'une version ultérieure lui attribuera.

### Touches pour les styles et les symboles

Vous pouvez attribuer une touche à un style, pour qu'elle applique ce style au paragraphe ou aux caractères sélectionnés, et à un symbole, pour qu'elle insère ce symbole. Sous la liste de la page **Clavier**, trois boutons sont disponibles.

- **Ajouter un style** répertorie les styles de votre document et les styles intégrés. Choisissez-en un : il est ajouté au groupe **Styles**.
- **Ajouter un symbole** ouvre la boîte de dialogue **Symbole**. Choisissez un symbole, cliquez sur **Insérer**, puis sur **Fermer**. Le symbole est ajouté au groupe **Symboles**, avec la police choisie dans la boîte de dialogue si ce n'était pas du texte normal.
- **Ajouter un symbole par code** sert à un symbole que la boîte de dialogue n'affiche pas. Saisissez son code Unicode en hexadécimal, par exemple **1F600**.

Cliquez ensuite sur le nouvel élément et attribuez-lui ses touches comme pour n'importe quelle commande. Ces éléments figurent dans leurs propres groupes, à la fin de la liste. Une touche pour un style ou un symbole suit les mêmes règles que les autres touches : elle peut être réaffectée, retirée, et rétablie avec **Rétablir une** et **Tout rétablir**.

Une touche de style retrouve son style par son nom à chaque pression, sans tenir compte des majuscules. Si votre document n'a pas de style de ce nom mais qu'il s'agit d'un style intégré, le style est ajouté au document, comme lorsque vous cliquez dessus dans le volet Styles. S'il n'existe pas, JeffWrite l'indique dans la barre d'état et ne modifie rien. Si vous renommez un style, une touche que vous lui avez attribuée sous l'ancien nom cesse de fonctionner, et la page **Clavier** l'affiche avec « (style inexistant) » après son nom. Ajoutez de nouveau le style sous son nouveau nom, puis attribuez-lui la touche. Les touches pour les blocs de construction ne sont pas encore disponibles.

Certaines touches ne peuvent pas être attribuées à une commande, car le système ou la saisie en ont besoin. JeffWrite indique **réservée** lorsque vous en appuyez une. Les touches réservées sont **Ctrl+C**, **Ctrl+X**, **Ctrl+V**, **Ctrl+Z**, **Ctrl+A**, **Tab**, **Maj+Tab**, **Entrée**, **Échap**, **Retour arrière**, **Suppr**, **Alt+F4**, les touches fléchées, **Début**, **Fin**, **Page précédente**, **Page suivante** et **Espace**, **F1**, **F6**, **Maj+F6**, **Ctrl+Y**, **Ctrl+Maj+Z**, **Ctrl** avec une touche fléchée, **Début**, **Fin**, **Retour arrière** ou **Suppr** (avec ou sans **Maj**, lorsque cela a un sens dans une zone de texte), ainsi qu'une lettre, un chiffre ou un symbole pressé seul ou avec **Maj**. Une touche déjà utilisée par une autre partie de la fenêtre est également réservée. **Enregistrer**, **Annuler** et **Rétablir** conservent toujours au moins une touche. Sur Mac, **Ctrl** désigne ici la touche **Commande**.

## Tous les raccourcis

<!-- shortcuts -->

## Voir aussi

- [Bienvenue dans JeffWrite](start)
- [Ouvrir, enregistrer, imprimer et exporter](open-save)
