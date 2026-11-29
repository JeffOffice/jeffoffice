# Funzioni di ricerca e riferimento
<!-- keywords: funzioni, ADDRESS, AREAS, COLUMN, COLUMNS, FILTER, FORMULATEXT, GETPIVOTDATA, HLOOKUP, HYPERLINK, INDEX, INDIRECT, LOOKUP, MATCH, OFFSET, ROW, ROWS, SORT, SORTBY, TRANSPOSE, UNIQUE, VLOOKUP, XLOOKUP, XMATCH, cerca, riferimento, funzione, cerca.vert, cerca.oriz, indirizzo, indice, corrispondenza, ordina, filtra, unici, trasponi, collegamento, tabella pivot -->

Queste sono le funzioni di ricerca e riferimento che JeffCrunch può calcolare. Ognuna mostra come si scrive, cosa fa e quali sono i suoi argomenti. Un argomento tra parentesi quadre è facoltativo, e "..." indica che si possono aggiungere quanti altri ne servono dell'ultimo tipo. Per provarne una, vedi [Scegli una funzione](insert-function). Mentre digiti una funzione in una cella, una piccola descrizione sotto la cella mostra i suoi argomenti; un clic sul nome della funzione nella descrizione apre la sua voce qui.

## ADDRESS

`ADDRESS(row_num, column_num, [abs_num], [a1], [sheet_text])`

Scrive come testo l'indirizzo di una cella, a partire dal numero di riga e di colonna.

- `row_num`: Il numero della riga nell'intervallo, contando la prima riga come 1.
- `column_num`: Il numero della colonna nell'intervallo, contando la prima colonna come 1.
- `abs_num` (facoltativo): Quanta parte dell'indirizzo è fissa: 1 tutto, 2 solo la riga, 3 solo la colonna, 4 nulla.
- `a1` (facoltativo): Vero o omesso per leggere l'indirizzo come lettera di colonna e numero di riga; falso per leggerlo come numeri di riga e colonna.
- `sheet_text` (facoltativo): Il nome del foglio da inserire davanti all'indirizzo.

## AREAS

`AREAS(reference)`

Fornisce il numero di intervalli di celle separati in un riferimento.

- `reference`: Una cella o un intervallo di celle.

## COLUMN

`COLUMN([reference])`

Fornisce il numero di colonna di una cella.

- `reference` (facoltativo): Una cella o un intervallo di celle.

## COLUMNS

`COLUMNS(array)`

Conta le colonne di un intervallo di celle.

- `array`: Un intervallo di celle, oppure un elenco di valori scritto tra parentesi graffe.

## FILTER

`FILTER(array, include, [if_empty])`

Fornisce le righe o le colonne di un intervallo che superano una verifica.

- `array`: Un intervallo di celle, oppure un elenco di valori scritto tra parentesi graffe.
- `include`: Una colonna o una riga di valori vero e falso, uno per ogni riga o colonna dell'intervallo: vero la mantiene.
- `if_empty` (facoltativo): Cosa restituire quando nessuna riga o colonna supera la verifica (in assenza, l'errore #CALC!).

## FORMULATEXT

`FORMULATEXT(reference)`

Fornisce come testo la formula di una cella.

- `reference`: Una cella o un intervallo di celle.

## GETPIVOTDATA

`GETPIVOTDATA(data_field, pivot_table, [field1], [item1], ...)`

Fornisce il valore che una tabella pivot mostra per un valore e per gli elementi delle sue righe e colonne. Una cella della tabella è il secondo argomento; i campi indicati devono essere i primi delle righe o delle colonne.

- `data_field`: Il nome del valore da restituire, tra virgolette, così come lo mostra la tabella pivot ("Somma di Importo").
- `pivot_table`: Una qualsiasi cella della tabella pivot.
- `field1` (facoltativo): Il nome di un campo delle righe o delle colonne, tra virgolette (può essere omesso insieme con il suo elemento).
- `item1` (facoltativo): L'elemento di quel campo per cui restituire il valore, tra virgolette.
- `...`: Quanti altri argomenti servono, dello stesso tipo del precedente.

## HLOOKUP

`HLOOKUP(lookup_value, table_array, row_index_num, [range_lookup])`

Cerca un valore nella prima riga di una tabella e fornisce un valore della stessa colonna.

- `lookup_value`: Il valore da cercare.
- `table_array`: L'intervallo di celle in cui cercare; il valore cercato deve trovarsi nella sua prima colonna.
- `row_index_num`: Il numero della riga della tabella da cui prendere il valore, contando la prima riga come 1.
- `range_lookup` (facoltativo): Falso trova una corrispondenza esatta; vero o omesso trova il valore più vicino inferiore (la prima colonna deve essere ordinata in modo crescente).

## HYPERLINK

`HYPERLINK(link_location, [friendly_name])`

Crea una cella che apre un collegamento quando viene cliccata.

Tieni premuto **CTRL** e fai clic sulla cella per seguire il collegamento, oppure seleziona la cella e usa **Apri collegamento**. Questo funziona quando l'indirizzo è scritto nella formula tra virgolette, come in `HYPERLINK("https://example.org", "Vai")`. Un indirizzo calcolato da altre celle viene mostrato ma non viene seguito.

- `link_location`: Dove porta il collegamento: un indirizzo web, un file o una posizione di questa cartella di lavoro.
- `friendly_name` (facoltativo): Il testo da mostrare nella cella (il collegamento stesso, se omesso).

## INDEX

`INDEX(array, row_num, [column_num], [area_num])`

Fornisce il valore in una riga e in una colonna di un intervallo di celle.

- `array`: Un intervallo di celle, oppure un elenco di valori scritto tra parentesi graffe.
- `row_num`: Il numero della riga nell'intervallo, contando la prima riga come 1.
- `column_num` (facoltativo): Il numero della colonna nell'intervallo, contando la prima colonna come 1.
- `area_num` (facoltativo): Quale intervallo usare quando il primo argomento ne indica più di uno (1 per il primo).

## INDIRECT

`INDIRECT(ref_text, [a1])`

Fornisce la cella a cui punta un indirizzo scritto come testo.

- `ref_text`: Un indirizzo scritto come testo, ad esempio "B5".
- `a1` (facoltativo): Vero o omesso per leggere l'indirizzo come lettera di colonna e numero di riga; falso per leggerlo come numeri di riga e colonna.

## LOOKUP

`LOOKUP(lookup_value, lookup_vector, [result_vector])`

Cerca un valore in una riga o in una colonna e fornisce il valore nella stessa posizione di un'altra.

- `lookup_value`: Il valore da cercare.
- `lookup_vector`: L'unica riga o l'unica colonna di celle in cui cercare.
- `result_vector` (facoltativo): L'unica riga o l'unica colonna di celle da cui prendere il risultato.

## MATCH

`MATCH(lookup_value, lookup_array, [match_type])`

Fornisce la posizione di un valore in un elenco.

- `lookup_value`: Il valore da cercare.
- `lookup_array`: L'intervallo di celle, una riga o una colonna, in cui cercare.
- `match_type` (facoltativo): 1 o omesso trova il valore più grande non superiore a quello cercato (l'elenco deve essere ordinato in modo crescente); 0 trova una corrispondenza esatta; -1 trova il valore più piccolo non inferiore a quello cercato (l'elenco deve essere ordinato in modo decrescente).

## OFFSET

`OFFSET(reference, rows, cols, [height], [width])`

Fornisce le celle che si trovano a un dato numero di righe e colonne di distanza da una cella iniziale.

- `reference`: Una cella o un intervallo di celle.
- `rows`: Di quante righe spostarsi: positivo verso il basso, negativo verso l'alto.
- `cols`: Di quante colonne spostarsi: positivo verso destra, negativo verso sinistra.
- `height` (facoltativo): Quante righe deve avere il risultato in altezza.
- `width` (facoltativo): Quante colonne deve avere il risultato in larghezza.

## ROW

`ROW([reference])`

Fornisce il numero di riga di una cella.

- `reference` (facoltativo): Una cella o un intervallo di celle.

## ROWS

`ROWS(array)`

Conta le righe di un intervallo di celle.

- `array`: Un intervallo di celle, oppure un elenco di valori scritto tra parentesi graffe.

## SORT

`SORT(array, [sort_index], [sort_order], [by_col])`

Fornisce un intervallo con le sue righe o colonne ordinate.

- `array`: Un intervallo di celle, oppure un elenco di valori scritto tra parentesi graffe.
- `sort_index` (facoltativo): Il numero della colonna (o della riga) in base a cui ordinare (1 se omesso).
- `sort_order` (facoltativo): 1 o omesso per l'ordine crescente; -1 per quello decrescente.
- `by_col` (facoltativo): Vero per lavorare sulle colonne; falso o omesso per lavorare sulle righe.

## SORTBY

`SORTBY(array, by_array1, [sort_order1], ...)`

Fornisce un intervallo disposto nell'ordine di uno o più altri intervalli.

- `array`: Un intervallo di celle, oppure un elenco di valori scritto tra parentesi graffe.
- `by_array1`: L'intervallo di celle in base al quale disporre il primo intervallo; deve avere la stessa lunghezza del primo.
- `sort_order1` (facoltativo): 1 o omesso per l'ordine crescente; -1 per quello decrescente.
- `...`: Quanti altri argomenti servono, dello stesso tipo del precedente.

## TRANSPOSE

`TRANSPOSE(array)`

Trasforma le righe in colonne e le colonne in righe.

- `array`: Un intervallo di celle, oppure un elenco di valori scritto tra parentesi graffe.

## UNIQUE

`UNIQUE(array, [by_col], [exactly_once])`

Fornisce le righe o le colonne diverse di un intervallo.

- `array`: Un intervallo di celle, oppure un elenco di valori scritto tra parentesi graffe.
- `by_col` (facoltativo): Vero per lavorare sulle colonne; falso o omesso per lavorare sulle righe.
- `exactly_once` (facoltativo): Vero per restituire solo gli elementi che compaiono una sola volta; falso o omesso per restituire ogni elemento diverso.

## VLOOKUP

`VLOOKUP(lookup_value, table_array, col_index_num, [range_lookup])`

Cerca un valore nella prima colonna di una tabella e fornisce un valore della stessa riga.

- `lookup_value`: Il valore da cercare.
- `table_array`: L'intervallo di celle in cui cercare; il valore cercato deve trovarsi nella sua prima colonna.
- `col_index_num`: Il numero della colonna della tabella da cui prendere il valore, contando la prima colonna come 1.
- `range_lookup` (facoltativo): Falso trova una corrispondenza esatta; vero o omesso trova il valore più vicino inferiore (la prima colonna deve essere ordinata in modo crescente).

## XLOOKUP

`XLOOKUP(lookup_value, lookup_array, return_array, [if_not_found], [match_mode], [search_mode])`

Cerca un valore in un elenco e fornisce l'elemento corrispondente di un altro elenco.

- `lookup_value`: Il valore da cercare.
- `lookup_array`: L'intervallo di celle, una riga o una colonna, in cui cercare.
- `return_array`: L'intervallo di celle da cui prendere la corrispondenza.
- `if_not_found` (facoltativo): Cosa restituire quando non c'è corrispondenza (in assenza, l'errore #N/D).
- `match_mode` (facoltativo): 0 o omesso per una corrispondenza esatta, -1 per il valore inferiore più vicino, 1 per quello superiore più vicino, 2 per usare caratteri jolly.
- `search_mode` (facoltativo): 1 o omesso per cercare dal primo, -1 dall'ultimo, 2 o -2 per una ricerca binaria su un elenco ordinato.

## XMATCH

`XMATCH(lookup_value, lookup_array, [match_mode], [search_mode])`

Fornisce la posizione di un valore in un elenco, con opzioni per il tipo di corrispondenza e il verso della ricerca.

- `lookup_value`: Il valore da cercare.
- `lookup_array`: L'intervallo di celle, una riga o una colonna, in cui cercare.
- `match_mode` (facoltativo): 0 o omesso per una corrispondenza esatta, -1 per il valore inferiore più vicino, 1 per quello superiore più vicino, 2 per usare caratteri jolly.
- `search_mode` (facoltativo): 1 o omesso per cercare dal primo, -1 dall'ultimo, 2 o -2 per una ricerca binaria su un elenco ordinato.
