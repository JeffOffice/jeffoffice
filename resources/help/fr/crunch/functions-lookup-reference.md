# Fonctions de recherche et de référence
<!-- keywords: fonctions, ADDRESS, AREAS, COLUMN, COLUMNS, FILTER, FORMULATEXT, GETPIVOTDATA, HLOOKUP, HYPERLINK, INDEX, INDIRECT, LOOKUP, MATCH, OFFSET, ROW, ROWS, SORT, SORTBY, TRANSPOSE, UNIQUE, VLOOKUP, XLOOKUP, XMATCH, recherche, référence, adresse, recherche verticale, recherche horizontale, lien hypertexte, trier, filtrer, transposer, tableau croisé dynamique -->

Voici les fonctions de recherche et de référence que JeffCrunch peut calculer. Chacune indique sa syntaxe, son rôle et la fonction de chacun de ses arguments. Un argument entre crochets est facultatif, et « ... » signifie que vous pouvez ajouter autant d'arguments supplémentaires que nécessaire après le dernier. Pour essayer l'une d'elles, reportez-vous à [Choisir une fonction](insert-function). Pendant que vous saisissez une fonction dans une cellule, une petite info-bulle sous la cellule affiche ses arguments ; un clic sur le nom de la fonction dans cette info-bulle ouvre sa fiche ici.

## ADDRESS

`ADDRESS(no_lig, no_col, [abs_num], [a1], [texte_feuille])`

Écrit sous forme de texte l'adresse d'une cellule, à partir de ses numéros de ligne et de colonne.

- `no_lig` : Le numéro de la ligne dans la plage, la première ligne étant comptée comme 1.
- `no_col` : Le numéro de la colonne dans la plage, la première colonne étant comptée comme 1.
- `abs_num` (facultatif) : La partie de l'adresse à figer : 1 la totalité, 2 la ligne seulement, 3 la colonne seulement, 4 rien.
- `a1` (facultatif) : VRAI ou omis pour lire l'adresse sous forme de lettre de colonne et de numéro de ligne ; FAUX pour la lire sous forme de numéros de ligne et de colonne.
- `texte_feuille` (facultatif) : Le nom de la feuille à placer devant l'adresse.

## AREAS

`AREAS(référence)`

Donne le nombre de plages de cellules distinctes dans une référence.

- `référence` : Une cellule ou une plage de cellules.

## COLUMN

`COLUMN([référence])`

Donne le numéro de colonne d'une cellule.

- `référence` (facultatif) : Une cellule ou une plage de cellules.

## COLUMNS

`COLUMNS(matrice)`

Compte les colonnes d'une plage de cellules.

- `matrice` : Une plage de cellules, ou une liste de valeurs écrite entre accolades.

## FILTER

`FILTER(matrice, inclure, [si_vide])`

Donne les lignes ou les colonnes d'une plage qui répondent à un test.

- `matrice` : Une plage de cellules, ou une liste de valeurs écrite entre accolades.
- `inclure` : Une colonne ou une ligne de valeurs VRAI et FAUX, une pour chaque ligne ou colonne de la plage : VRAI la conserve.
- `si_vide` (facultatif) : Ce qu'il faut donner si aucune ligne ou colonne ne répond au test (l'erreur #CALC! si l'argument est omis).

## FORMULATEXT

`FORMULATEXT(référence)`

Donne la formule d'une cellule sous forme de texte.

- `référence` : Une cellule ou une plage de cellules.

## GETPIVOTDATA

`GETPIVOTDATA(champ_données, tableau_croisé, [champ1], [élément1], ...)`

Donne la valeur qu'affiche un tableau croisé dynamique pour une valeur et pour les éléments de ses lignes et de ses colonnes. Une cellule du tableau constitue le deuxième argument ; les champs indiqués doivent être les premiers des lignes ou des colonnes.

- `champ_données` : Le nom de la valeur à donner, entre guillemets, tel qu'il s'affiche dans le tableau croisé dynamique (« Somme de Montant »).
- `tableau_croisé` : Une cellule quelconque du tableau croisé dynamique.
- `champ1` (facultatif) : Le nom d'un champ des lignes ou des colonnes, entre guillemets (peut être omis avec son élément).
- `élément1` (facultatif) : L'élément de ce champ pour lequel donner la valeur, entre guillemets.
- `...` : Autant d'arguments supplémentaires que nécessaire, du même type que le précédent.

## HLOOKUP

`HLOOKUP(valeur_cherchée, matrice_table, no_index_ligne, [valeur_proche])`

Recherche une valeur dans la première ligne d'un tableau et donne une valeur de la même colonne.

- `valeur_cherchée` : La valeur à rechercher.
- `matrice_table` : La plage de cellules dans laquelle chercher ; la valeur recherchée doit se trouver dans sa première colonne.
- `no_index_ligne` : Le numéro de la ligne du tableau dont il faut donner une valeur, la première ligne étant comptée comme 1.
- `valeur_proche` (facultatif) : FAUX trouve une correspondance exacte ; VRAI ou omis trouve la valeur la plus proche inférieure (la première colonne doit être triée par ordre croissant).

## HYPERLINK

`HYPERLINK(emplacement_lien, [nom_convivial])`

Crée une cellule qui ouvre un lien lorsqu'on clique dessus.

Maintenez la touche **Ctrl** enfoncée et cliquez sur la cellule pour suivre le lien, ou sélectionnez la cellule et utilisez **Ouvrir le lien**. Cela fonctionne lorsque l'adresse est saisie dans la formule entre guillemets, par exemple `HYPERLINK("https://example.org", "Aller")`. Une adresse calculée à partir d'autres cellules est affichée, mais le lien n'est pas suivi.

- `emplacement_lien` : Où mène le lien : une adresse web, un fichier ou un emplacement de ce classeur.
- `nom_convivial` (facultatif) : Le texte à afficher dans la cellule (le lien lui-même si l'argument est omis).

## INDEX

`INDEX(matrice, no_lig, [no_col], [no_zone])`

Donne la valeur située à une ligne et une colonne d'une plage de cellules.

- `matrice` : Une plage de cellules, ou une liste de valeurs écrite entre accolades.
- `no_lig` : Le numéro de la ligne dans la plage, la première ligne étant comptée comme 1.
- `no_col` (facultatif) : Le numéro de la colonne dans la plage, la première colonne étant comptée comme 1.
- `no_zone` (facultatif) : La plage à utiliser lorsque le premier argument en désigne plusieurs (1 pour la première).

## INDIRECT

`INDIRECT(texte_réf, [a1])`

Donne la cellule vers laquelle pointe une adresse écrite sous forme de texte.

- `texte_réf` : Une adresse écrite sous forme de texte, par exemple « B5 ».
- `a1` (facultatif) : VRAI ou omis pour lire l'adresse sous forme de lettre de colonne et de numéro de ligne ; FAUX pour la lire sous forme de numéros de ligne et de colonne.

## LOOKUP

`LOOKUP(valeur_cherchée, vecteur_recherche, [vecteur_résultat])`

Recherche une valeur dans une ligne ou une colonne et donne la valeur située au même emplacement dans une autre.

- `valeur_cherchée` : La valeur à rechercher.
- `vecteur_recherche` : La seule ligne ou la seule colonne de cellules dans laquelle chercher.
- `vecteur_résultat` (facultatif) : La seule ligne ou la seule colonne de cellules dans laquelle prendre le résultat.

## MATCH

`MATCH(valeur_cherchée, matrice_recherche, [type_correspondance])`

Donne la position d'une valeur dans une liste.

- `valeur_cherchée` : La valeur à rechercher.
- `matrice_recherche` : La plage de cellules, une ligne ou une colonne, dans laquelle chercher.
- `type_correspondance` (facultatif) : 1 ou omis trouve la plus grande valeur non supérieure à la valeur recherchée (la liste doit être triée par ordre croissant) ; 0 trouve une correspondance exacte ; -1 trouve la plus petite valeur non inférieure à la valeur recherchée (la liste doit être triée par ordre décroissant).

## OFFSET

`OFFSET(référence, lignes, colonnes, [hauteur], [largeur])`

Donne les cellules situées à un nombre donné de lignes et de colonnes d'une cellule de départ.

- `référence` : Une cellule ou une plage de cellules.
- `lignes` : Le nombre de lignes à décaler : positif vers le bas, négatif vers le haut.
- `colonnes` : Le nombre de colonnes à décaler : positif vers la droite, négatif vers la gauche.
- `hauteur` (facultatif) : Le nombre de lignes du résultat.
- `largeur` (facultatif) : Le nombre de colonnes du résultat.

## ROW

`ROW([référence])`

Donne le numéro de ligne d'une cellule.

- `référence` (facultatif) : Une cellule ou une plage de cellules.

## ROWS

`ROWS(matrice)`

Compte les lignes d'une plage de cellules.

- `matrice` : Une plage de cellules, ou une liste de valeurs écrite entre accolades.

## SORT

`SORT(matrice, [index_tri], [ordre_tri], [par_col])`

Donne une plage dont les lignes ou les colonnes sont mises en ordre.

- `matrice` : Une plage de cellules, ou une liste de valeurs écrite entre accolades.
- `index_tri` (facultatif) : Le numéro de la colonne (ou de la ligne) selon laquelle trier (1 si omis).
- `ordre_tri` (facultatif) : 1 ou omis pour un ordre croissant ; -1 pour un ordre décroissant.
- `par_col` (facultatif) : VRAI pour travailler sur les colonnes ; FAUX ou omis pour travailler sur les lignes.

## SORTBY

`SORTBY(matrice, matrice_tri1, [ordre_tri1], ...)`

Donne une plage classée selon l'ordre d'une ou de plusieurs autres plages.

- `matrice` : Une plage de cellules, ou une liste de valeurs écrite entre accolades.
- `matrice_tri1` : La plage de cellules selon laquelle mettre la première plage en ordre ; elle doit avoir la même longueur que la première plage.
- `ordre_tri1` (facultatif) : 1 ou omis pour un ordre croissant ; -1 pour un ordre décroissant.
- `...` : Autant d'arguments supplémentaires que nécessaire, du même type que le précédent.

## TRANSPOSE

`TRANSPOSE(matrice)`

Transforme les lignes en colonnes et les colonnes en lignes.

- `matrice` : Une plage de cellules, ou une liste de valeurs écrite entre accolades.

## UNIQUE

`UNIQUE(matrice, [par_col], [une_fois])`

Donne les lignes ou les colonnes différentes d'une plage.

- `matrice` : Une plage de cellules, ou une liste de valeurs écrite entre accolades.
- `par_col` (facultatif) : VRAI pour travailler sur les colonnes ; FAUX ou omis pour travailler sur les lignes.
- `une_fois` (facultatif) : VRAI pour ne donner que les éléments qui n'apparaissent qu'une fois ; FAUX ou omis pour donner chaque élément différent.

## VLOOKUP

`VLOOKUP(valeur_cherchée, matrice_table, no_index_col, [valeur_proche])`

Recherche une valeur dans la première colonne d'un tableau et donne une valeur de la même ligne.

- `valeur_cherchée` : La valeur à rechercher.
- `matrice_table` : La plage de cellules dans laquelle chercher ; la valeur recherchée doit se trouver dans sa première colonne.
- `no_index_col` : Le numéro de la colonne du tableau dont il faut donner une valeur, la première colonne étant comptée comme 1.
- `valeur_proche` (facultatif) : FAUX trouve une correspondance exacte ; VRAI ou omis trouve la valeur la plus proche inférieure (la première colonne doit être triée par ordre croissant).

## XLOOKUP

`XLOOKUP(valeur_cherchée, matrice_recherche, matrice_renvoi, [si_absent], [mode_correspondance], [mode_recherche])`

Recherche une valeur dans une liste et donne l'élément correspondant d'une autre liste.

- `valeur_cherchée` : La valeur à rechercher.
- `matrice_recherche` : La plage de cellules, une ligne ou une colonne, dans laquelle chercher.
- `matrice_renvoi` : La plage de cellules dans laquelle prendre la correspondance.
- `si_absent` (facultatif) : Ce qu'il faut donner lorsqu'il n'y a aucune correspondance (l'erreur #N/A si l'argument est omis).
- `mode_correspondance` (facultatif) : 0 ou omis pour une correspondance exacte ; -1 pour la valeur immédiatement inférieure ; 1 pour la valeur immédiatement supérieure ; 2 pour utiliser des caractères génériques.
- `mode_recherche` (facultatif) : 1 ou omis pour chercher à partir du premier élément ; -1 à partir du dernier ; 2 ou -2 pour une recherche dichotomique dans une liste triée.

## XMATCH

`XMATCH(valeur_cherchée, matrice_recherche, [mode_correspondance], [mode_recherche])`

Donne la position d'une valeur dans une liste, avec des choix sur le mode de correspondance et le sens de la recherche.

- `valeur_cherchée` : La valeur à rechercher.
- `matrice_recherche` : La plage de cellules, une ligne ou une colonne, dans laquelle chercher.
- `mode_correspondance` (facultatif) : 0 ou omis pour une correspondance exacte ; -1 pour la valeur immédiatement inférieure ; 1 pour la valeur immédiatement supérieure ; 2 pour utiliser des caractères génériques.
- `mode_recherche` (facultatif) : 1 ou omis pour chercher à partir du premier élément ; -1 à partir du dernier ; 2 ou -2 pour une recherche dichotomique dans une liste triée.
