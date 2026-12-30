# Vérification orthographique, dictionnaire des synonymes, recherche et coupure de mots

<!-- keywords: vérifier l'orthographe, orthographe, correction orthographique, dictionnaire des synonymes, synonymes, recherche, dictionnaire, langue de vérification, coupure de mots, couper les mots, traduire, correction automatique, mot mal orthographié, ondulation rouge, langue, grammaire, vérifier la grammaire, style, ligne bleue, pointillés bleus, vérifier la grammaire pendant la frappe -->

L'onglet **Révision** contient des outils qui vous aident à bien choisir vos mots.

## Vérifier l'orthographe pendant la frappe

JeffPub souligne d'un trait rouge ondulé un mot qu'il ne connaît pas. Faites un clic droit sur le mot pour choisir une suggestion, cliquez sur **Ignorer tout** (pour cette session) ou sur **Ajouter au dictionnaire**.

Pour désactiver cette option, cliquez sur la flèche située à côté de **Révision > Vérification > Orthographe**, puis cliquez sur **Vérifier l'orthographe lors de la frappe**. Le même choix se trouve dans **Fichier > Options > Vérification**. Ce choix s'applique à toutes les applications JeffOffice et à toutes les fenêtres, et JeffPub s'en souvient au prochain démarrage.

## Vos propres mots

Cliquez sur **Fichier > Options > Vérification > Dictionnaire personnalisé** pour voir les mots que vous avez ajoutés et pour en ajouter, en supprimer, en rechercher, en importer ou en exporter. La même boîte de dialogue contient une liste de **Mots exclus** : des mots toujours signalés comme mal orthographiés, même si un dictionnaire les accepte, et jamais proposés comme suggestions. Un mot exclu désigne uniquement ce mot exact, et non ses autres formes. Ajouter un mot au dictionnaire le retire de la liste des mots exclus. L'importation et l'exportation utilisent un fichier texte brut contenant un mot par ligne (UTF-8). Vos listes sont les mêmes dans toutes les applications JeffOffice et ne sont jamais enregistrées dans un document.

## Vérifier la grammaire pendant la frappe

JeffPub recherche aussi les erreurs de grammaire et de style évidentes dans le texte, dans les zones de texte, les formes et les tableaux. Un problème reçoit une ligne bleue en pointillés, et un mot mal orthographié conserve son trait rouge ondulé. Faites un clic droit sur le problème pour voir ce qui ne va pas et choisir une suggestion, ou choisissez **Ignorer ce problème** ou **Ignorer tout**. Le texte dans une langue non vérifiée, ainsi que le texte marqué « ne pas vérifier », est ignoré. Pour désactiver cette option, cliquez sur **Fichier > Options > Vérification**, puis décochez **Vérifier la grammaire au fur et à mesure de la saisie**. Ce choix s'applique à toutes les applications JeffOffice.

**Langues vérifiées.** La grammaire n'est vérifiée qu'en anglais, pour toutes les variantes régionales (américain, britannique, canadien, australien et les autres). Le texte dans toute autre langue n'est vérifié que pour l'orthographe et ne reçoit aucune marque de grammaire. Un paragraphe est vérifié selon la langue qui lui est attribuée, et le texte sans langue est vérifié en anglais, sauf si la plupart de ses mots ne sont pas des mots anglais, comme dans un passage en une autre langue que personne n'a marqué. Les espaces superflus et les espaces avant les signes de ponctuation ne sont recherchés que dans les phrases, et non dans les titres, les étiquettes, les listes de noms, les cellules de tableau qui ne sont pas des phrases complètes, ni les références. Dans un paragraphe comportant plusieurs langues, seul le texte anglais est vérifié, et le reste est ignoré. Le texte qu'un fichier marque « ne pas vérifier » est aussi ignoré.

**Choisir ce qui est recherché.** Cliquez sur **Fichier > Options > Vérification > Paramètres de grammaire** pour choisir les types de problèmes : **Grammaire** (verbes qui ne s'accordent pas, mauvaise forme d'un verbe, « a » et « an »), **Ponctuation** (espaces superflus ou manquants, virgules et traits d'union), **Majuscules**, **Mots confondus** (mots qui se prononcent de la même façon), **Répétition** et **Style**. L'option **Style** est désactivée tant que vous ne l'activez pas. Elle formule des suggestions et ne signale pas des fautes : phrases de plus de 40 mots, voix passive, trois phrases de suite commençant par le même mot, et formulations lourdes (« in order to », « due to the fact that »). Le choix est conservé lorsque vous cliquez sur **OK** dans les Options. Il s'applique immédiatement aux lignes bleues et au volet Orthographe (F7) dans les fenêtres ouvertes de cette application, et aux autres applications JeffOffice à leur prochain démarrage.

**Ce qui est détecté.** Les fautes qui ont une correction évidente, chacune avec la correction proposée en suggestion que vous pouvez accepter d'un seul clic. Un mot qui demande une apostrophe (« dont », « isnt », « Im », « I cant »). Des mots confondus (« it's » et « its » avant ou après un nom ou un verbe, « your » et « you're », « their » et « they're », « It is to hot » pour « too hot », « apart of » pour « a part of »). Un verbe qui ne s'accorde pas ou qui est mal conjugué (« He do not know », « There was two cars », « I seen it », « could of » et « couldn't of » pour « could have », « suppose to »). Un nombre suivi d'un nom au singulier (« two book »). Une expression comportant un mot erroné (« bare with me », « wreck havoc »). Des mots soudés (« eventhough », « infront »). Une phrase qui pose une question mais se termine par un point (« What do you want. »), une minuscule après un point d'interrogation ou un point d'exclamation, et un mot répété à cheval sur un saut de ligne. Avec l'option **Style** activée, il suggère aussi « anyway » pour « anyways » et « regarding » pour « in regards to ». Il ne signale que les cas sans ambiguïté, il laisse passer beaucoup de fautes et peut se tromper : si une suggestion ne convient pas à votre phrase, choisissez Ignorer ce problème. Les cas plus difficiles, comme un verbe éloigné de son sujet, ne sont pas vérifiés.

## Vérifier toute la composition

1. Cliquez sur **Révision > Vérification > Orthographe**, ou appuyez sur F7.
2. La boîte de dialogue **Vérifier l'orthographe** affiche le premier mot problématique sous **Absent du dictionnaire**, avec les **Suggestions** en dessous.
3. Choisissez une suggestion, ou saisissez votre propre correction dans **Remplacer par**.
4. Cliquez sur **Remplacer** pour ce mot, ou sur **Tout remplacer** pour toutes les occurrences. Cliquez sur **Ignorer** pour passer ce mot, sur **Tout ignorer** pour le passer pendant cette session, ou sur **Ajouter** pour l'enregistrer dans votre liste personnelle.

JeffPub vérifie chaque zone de texte, forme et tableau, en commençant par la première page. Lorsque l'option **Vérifier la grammaire pendant la frappe** est activée, la vérification passe aux problèmes de grammaire après l'orthographe et affiche ce qui ne va pas à la place de **Absent du dictionnaire**. Elle indique quand elle est terminée. Elle ignore les mots en MAJUSCULES et les mots contenant des chiffres. Vous pouvez modifier ce comportement dans l'onglet **Vérification** de **Fichier > Options** (fenêtre **Options de JeffPub**).

## Définir la langue

L'orthographe et la coupure automatique des mots suivent la langue du texte. Un texte sans langue définie est vérifié en anglais (États-Unis). JeffPub dispose de dictionnaires pour l'anglais (États-Unis, Royaume-Uni, Canada et Australie), l'espagnol (21 variantes régionales, de l'Argentine au Venezuela, y compris le Mexique et l'Espagne), le français, l'allemand, l'italien, le néerlandais et le portugais (Brésil et Portugal).

1. Sélectionnez le texte.
2. Cliquez sur **Révision > Langue > Définir la langue de vérification…**
3. Choisissez une langue, puis cliquez sur **OK**. Pour en trouver une, saisissez une partie de son nom dans **Rechercher par nom**. Cochez **Ne pas vérifier l'orthographe** pour un texte tel qu'un nom ou un code.

La liste contient toutes les langues, classées par ordre alphabétique de leur nom. Celles qui disposent d'un dictionnaire sont marquées **vérifiée pour l'orthographe**. Le texte dans une autre langue n'est pas vérifié, mais il conserve sa langue lorsque vous l'enregistrez en tant que composition JeffPub.

## Trouver un meilleur mot

- **Dictionnaire des synonymes :** cliquez dans un mot, puis cliquez sur **Révision > Vérification > Dictionnaire des synonymes** (Maj+F7). Choisissez un synonyme, c'est-à-dire un mot de sens voisin. Cliquez sur **Insérer** pour remplacer votre mot. **Rechercher** lance une recherche sur le synonyme choisi.
- **Recherche :** cliquez sur **Révision > Vérification > Recherche** (Alt+F7) pour ouvrir le volet **Recherche**. Saisissez un mot dans **Rechercher** et cliquez sur **Rechercher**.

Les deux utilisent un dictionnaire des synonymes intégré à JeffPub, en anglais uniquement. Rien de ce que vous saisissez n'est envoyé en ligne.

## Coupure de mots

La coupure de mots découpe les mots longs à l'aide d'un trait d'union en fin de ligne, afin que les lignes soient régulières. Les nouvelles zones de texte coupent les mots par défaut. Pour modifier ce comportement pour les nouvelles zones, voyez **Couper automatiquement les mots dans les nouvelles zones de texte** dans l'onglet **Avancé** de **Fichier > Options** (fenêtre **Options de JeffPub**).

Pour modifier un seul article, cliquez dans sa zone de texte, puis cliquez sur **Révision > Vérifier > Coupure de mots…** (Ctrl+Maj+H). Vous pouvez aussi utiliser **Zone de texte > Texte > Coupure de mots**. Dans la boîte de dialogue **Coupure de mots** :

- **Couper automatiquement les mots dans cet article** active ou désactive la coupure pour cet article.
- **Zone de coupure** définit l'espace vide qu'une ligne peut laisser à sa fin avant que JeffPub ne coupe un mot à la place.
- **Insérer un trait d'union conditionnel** ajoute un trait d'union au point d'insertion. Il n'apparaît que si le mot se coupe à cet endroit.
- **Ajouter des traits d'union conditionnels** en ajoute un à chaque endroit où un mot long peut être coupé.

## Traduire du texte

Sélectionnez du texte, puis cliquez sur **Révision > Langue > Traduire**. Le volet Traduction le traduit sur votre ordinateur et peut remplacer le texte ou ajouter la traduction en dessous. Voir [Traduire du texte](translate).

## Voir aussi

- [Rechercher et remplacer du texte](find-replace)
- [L'onglet Révision](tab-review)
- [Ajouter et mettre en forme des zones de texte](text-boxes)
