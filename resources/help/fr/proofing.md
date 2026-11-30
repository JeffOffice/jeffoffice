# Orthographe, dictionnaire des synonymes, recherche et coupure de mots

<!-- keywords: vérification orthographique, orthographe, correcteur, dictionnaire, synonymes, thésaurus, recherche, dictionnaire personnalisé, langue de vérification, coupure de mots, couper les mots, traduire, correction automatique, mot mal orthographié, soulignement rouge, langue, grammaire, vérification grammaticale, style, soulignement bleu, pointillés bleus, vérifier la grammaire pendant la frappe -->

L'onglet **Révision** contient des outils qui vous aident à bien écrire vos mots.

## Vérifier l'orthographe pendant la frappe

JeffPub place un trait ondulé rouge sous chaque mot qu'il ne connaît pas. Faites un clic droit sur le mot pour choisir une suggestion, cliquer sur **Ignorer tout** (pour cette session) ou sur **Ajouter au dictionnaire**.

Pour désactiver cette fonction, cliquez sur la flèche située à côté de **Révision > Vérification > Orthographe**, puis cliquez sur **Vérifier l'orthographe pendant la frappe**. Ce même choix se trouve dans **Fichier > Options > Vérification**. Il s'applique à toutes les applications JeffOffice et à toutes les fenêtres, et JeffPub s'en souvient au prochain démarrage.

## Vos propres mots

Cliquez sur **Fichier > Options > Vérification > Dictionnaire personnalisé** pour voir les mots que vous avez ajoutés, et pour en ajouter, en supprimer, en rechercher, en importer ou en exporter. Cette même boîte de dialogue comporte une liste de **Mots exclus** : des mots toujours signalés comme mal orthographiés, même si un dictionnaire les accepte, et qui ne sont jamais proposés comme suggestions. Un mot exclu désigne ce mot exact, et non ses autres formes. Ajouter un mot au dictionnaire le retire de la liste des mots exclus. L'importation et l'exportation utilisent un fichier texte brut contenant un mot par ligne (UTF-8). Vos listes sont les mêmes dans toutes les applications JeffOffice et ne sont jamais enregistrées dans un document.

## Vérifier la grammaire pendant la frappe

JeffPub recherche également les erreurs de grammaire et de style évidentes dans le texte, dans les zones de texte, les formes et les tableaux. Un problème est souligné d'un trait bleu pointillé, et un mot mal orthographié conserve son trait ondulé rouge. Faites un clic droit sur le problème pour voir ce qui ne va pas et choisir une suggestion, ou choisissez **Ignorer ce problème** ou **Ignorer tout**. Le texte dans une langue non vérifiée, et le texte marqué « ne pas vérifier », est ignoré. Pour désactiver cette fonction, cliquez sur **Fichier > Options > Vérification**, puis décochez **Vérifier la grammaire pendant la frappe**. Ce choix s'applique à toutes les applications JeffOffice.

**Langues vérifiées.** La grammaire n'est vérifiée qu'en anglais, pour toutes les variantes régionales (américaine, britannique, canadienne, australienne et les autres). Le texte dans toute autre langue n'est vérifié que pour l'orthographe et ne reçoit aucune marque de grammaire. Un paragraphe est vérifié dans la langue qui lui est attribuée, et un texte sans langue est vérifié comme de l'anglais, sauf si la plupart de ses mots ne sont pas anglais, comme dans un passage en une autre langue que personne n'a identifié. Les espaces superflus et les espaces avant les signes de ponctuation ne sont recherchés que dans les phrases, et non dans les titres, les étiquettes, les listes de noms, les cellules de tableau qui ne sont pas des phrases complètes, ni les références bibliographiques. Dans un paragraphe comportant plusieurs langues, seul l'anglais est vérifié, et le reste est ignoré. Un texte que le fichier marque « ne pas vérifier » est également ignoré.

**Choisir ce qui est recherché.** Cliquez sur **Fichier > Options > Vérification > Paramètres de grammaire** pour choisir les types de problèmes : **Grammaire** (accords verbaux incorrects, mauvaise forme d'un verbe, « a » et « an »), **Ponctuation** (espaces superflus ou manquants, virgules et traits d'union), **Majuscules**, **Mots confondus** (mots qui se prononcent de la même façon), **Répétitions** et **Style**. **Style** est désactivé tant que vous ne l'activez pas. Il formule des suggestions et ne signale pas des fautes : phrases de plus de 40 mots, voix passive, trois phrases consécutives commençant par le même mot, et formulations lourdes (« in order to », « due to the fact that »). Ce choix est conservé lorsque vous cliquez sur **OK** dans les options. Il s'applique immédiatement aux traits bleus et au volet Orthographe (F7) dans les fenêtres ouvertes de cette application, et aux autres applications JeffOffice à leur prochain démarrage.

**Ce qu'il repère.** Les erreurs qui ont une correction évidente, chacune avec la correction proposée en suggestion que vous pouvez accepter en un clic. Un mot qui a besoin d'une apostrophe (« dont », « isnt », « Im », « I cant »). Les mots confondus (« it's » et « its » avant ou après un nom ou un verbe, « your » et « you're », « their » et « they're », « It is to hot » pour « too hot », « apart of » pour « a part of »). Un verbe qui ne s'accorde pas ou qui est sous une mauvaise forme (« He do not know », « There was two cars », « I seen it », « could of » et « couldn't of » pour « could have », « suppose to »). Un nombre suivi d'un nom au singulier (« two book »). Une expression dont un mot est erroné (« bare with me », « wreck havoc »). Des mots soudés (« eventhough », « infront »). Une phrase qui pose une question mais se termine par un point (« What do you want. »), une minuscule après un point d'interrogation ou un point d'exclamation, et un mot répété d'une ligne à l'autre. Avec **Style** activé, il suggère aussi « anyway » à la place de « anyways » et « regarding » à la place de « in regards to ». Il ne signale que les cas sans ambiguïté, il laisse passer beaucoup d'erreurs et peut se tromper : si une suggestion ne convient pas à votre phrase, choisissez Ignorer ce problème. Il ne détecte pas les cas plus complexes, comme un verbe éloigné de son sujet.

## Vérifier toute la composition

1. Cliquez sur **Révision > Vérification > Orthographe**, ou appuyez sur F7.
2. La boîte de dialogue **Vérifier l'orthographe** affiche le premier mot à problème sous **Absent du dictionnaire**, avec les **Suggestions** en dessous.
3. Choisissez une suggestion, ou saisissez votre propre mot dans **Remplacer par**.
4. Cliquez sur **Modifier** pour ce mot ou sur **Tout remplacer** pour toutes les occurrences. Cliquez sur **Ignorer** pour passer ce mot, sur **Ignorer tout** pour le passer pendant cette session, ou sur **Ajouter** pour l'enregistrer dans votre liste de mots personnelle.

JeffPub vérifie chaque zone de texte, forme et tableau, en commençant par la première page. Lorsque **Vérifier la grammaire pendant la frappe** est activé, la vérification passe ensuite aux problèmes de grammaire, après l'orthographe, et affiche ce qui ne va pas à la place de **Absent du dictionnaire**. Le programme indique la fin de la vérification. Il ignore les mots en MAJUSCULES et les mots contenant des chiffres. Vous pouvez modifier ce comportement dans l'onglet **Vérification** de **Fichier > Options** (la fenêtre **Options de JeffPub**).

## Définir la langue

L'orthographe et la coupure automatique des mots suivent la langue du texte. Un texte sans langue définie est vérifié en anglais (États-Unis). JeffPub dispose de dictionnaires pour l'anglais (États-Unis, Royaume-Uni, Canada et Australie), l'espagnol (21 variantes régionales, de l'Argentine au Venezuela, y compris le Mexique et l'Espagne), le français, l'allemand, l'italien, le néerlandais et le portugais (Brésil et Portugal).

1. Sélectionnez le texte.
2. Cliquez sur **Révision > Langue > Définir la langue de vérification…**
3. Choisissez une langue. Choisissez **Ne pas vérifier l'orthographe** pour les textes tels que les noms ou les codes.

## Trouver un meilleur mot

- **Dictionnaire des synonymes :** cliquez dans un mot, puis cliquez sur **Révision > Vérification > Dictionnaire des synonymes** (Maj+F7). Choisissez un synonyme, c'est-à-dire un mot de sens voisin. Cliquez sur **Insérer** pour remplacer votre mot. **Rechercher** lance une recherche sur le synonyme choisi.
- **Recherche :** cliquez sur **Révision > Vérification > Recherche** (Alt+F7) pour ouvrir le volet **Recherche**. Saisissez un mot dans **Rechercher** et cliquez sur **Rechercher**.

Ces deux fonctions utilisent un dictionnaire des synonymes intégré à JeffPub, uniquement en anglais. Rien de ce que vous saisissez n'est envoyé en ligne.

## Coupure de mots

La coupure de mots découpe les mots longs avec un trait d'union en fin de ligne, afin que les lignes soient régulières. Les nouvelles zones de texte coupent les mots par défaut. Pour modifier ce comportement pour les nouvelles zones, voir **Coupure de mots automatique dans les nouvelles zones de texte** dans l'onglet **Avancé** de **Fichier > Options** (la fenêtre **Options de JeffPub**).

Pour modifier un seul article, cliquez dans sa zone de texte, puis cliquez sur **Révision > Vérifier > Coupure de mots…** (Ctrl+Maj+H). Vous pouvez aussi utiliser **Zone de texte > Texte > Coupure de mots**. Dans la boîte de dialogue **Coupure de mots** :

- **Coupure automatique des mots dans cet article** l'active ou la désactive.
- **Zone de coupure** définit l'espace vide qu'une ligne peut laisser en fin de ligne avant que JeffPub ne coupe un mot à la place.
- **Insérer un trait d'union conditionnel** ajoute un trait d'union au point d'insertion. Il n'apparaît que si le mot se coupe à cet endroit.
- **Ajouter des traits d'union conditionnels** en ajoute un à chaque endroit où un mot long peut être coupé.

## Traduire du texte

Sélectionnez du texte, puis cliquez sur **Révision > Langue > Traduire**. Le volet Traduction traduit le texte sur votre ordinateur et peut remplacer le texte ou ajouter la traduction en dessous. Voir [Traduire du texte](translate).

## Voir aussi

- [Rechercher et remplacer du texte](find-replace)
- [L'onglet Révision](tab-review)
- [Ajouter et mettre en forme des zones de texte](text-boxes)
