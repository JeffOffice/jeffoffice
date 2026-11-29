# Funciones de búsqueda y referencia

<!-- keywords: funciones, ADDRESS, AREAS, COLUMN, COLUMNS, FILTER, FORMULATEXT, GETPIVOTDATA, HLOOKUP, HYPERLINK, INDEX, INDIRECT, LOOKUP, MATCH, OFFSET, ROW, ROWS, SORT, SORTBY, TRANSPOSE, UNIQUE, VLOOKUP, XLOOKUP, XMATCH, funciones de búsqueda, buscarv, buscarh, buscar, coincidir, índice, dirección, fórmulas, referencia, columna, fila, filtrar, ordenar, transponer, únicos, hipervínculo, tabla dinámica -->

Estas son las funciones de búsqueda y referencia que JeffCrunch puede calcular. Cada una muestra cómo se escribe, qué hace y qué es cada uno de sus argumentos. Un argumento entre corchetes es opcional, y «...» significa que puede añadir tantos más del último como necesite. Para probar una, consulte [Elegir una función](insert-function). Mientras escribe una función en una celda, aparece un pequeño aviso debajo de la celda con sus argumentos, y si hace clic en el nombre de la función en el aviso, se abre su entrada en esta página.

## ADDRESS

`ADDRESS(núm_fila, núm_columna, [núm_abs], [a1], [texto_hoja])`

Escribe como texto la dirección de una celda, a partir de sus números de fila y de columna.

- `núm_fila`: El número de la fila del bloque, contando la primera fila como 1.
- `núm_columna`: El número de la columna del bloque, contando la primera columna como 1.
- `núm_abs` (opcional): Cuánta parte de la dirección queda fija: 1 toda, 2 solo la fila, 3 solo la columna, 4 ninguna.
- `a1` (opcional): Verdadero u omitido para leer la dirección como letra de columna y número de fila; falso para leerla como números de fila y de columna.
- `texto_hoja` (opcional): El nombre de la hoja que se antepone a la dirección.

## AREAS

`AREAS(referencia)`

Devuelve el número de bloques de celdas separados que hay en una referencia.

- `referencia`: Una celda o un bloque de celdas.

## COLUMN

`COLUMN([referencia])`

Devuelve el número de columna de una celda.

- `referencia` (opcional): Una celda o un bloque de celdas.

## COLUMNS

`COLUMNS(matriz)`

Cuenta las columnas de un bloque de celdas.

- `matriz`: Un bloque de celdas, o una lista de valores escrita entre llaves.

## FILTER

`FILTER(matriz, incluir, [si_vacío])`

Devuelve las filas o columnas de un bloque que cumplen una prueba.

- `matriz`: Un bloque de celdas, o una lista de valores escrita entre llaves.
- `incluir`: Una columna o fila de valores verdadero y falso, uno por cada fila o columna del bloque: verdadero la conserva.
- `si_vacío` (opcional): Lo que se devuelve cuando ninguna fila o columna cumple la prueba (el error #¡CALC! si se omite).

## FORMULATEXT

`FORMULATEXT(referencia)`

Devuelve como texto la fórmula de una celda.

- `referencia`: Una celda o un bloque de celdas.

## GETPIVOTDATA

`GETPIVOTDATA(campo_datos, tabla_dinámica, [campo1], [elemento1], ...)`

Devuelve el valor que muestra una tabla dinámica para un valor y los elementos de sus filas y columnas. Una celda de la tabla es el segundo argumento; los campos indicados deben ser los primeros de las filas o de las columnas.

- `campo_datos`: El nombre del valor que se quiere obtener, entre comillas, tal como lo muestra la tabla dinámica («Suma de Importe»).
- `tabla_dinámica`: Cualquier celda de la tabla dinámica.
- `campo1` (opcional): El nombre de un campo de las filas o de las columnas, entre comillas (puede omitirse junto con su elemento).
- `elemento1` (opcional): El elemento de ese campo para el que se quiere obtener el valor, entre comillas.
- `...`: Tantos más como necesite, del mismo tipo que el anterior.

## HLOOKUP

`HLOOKUP(valor_buscado, matriz_buscar_en, indicador_fila, [ordenado])`

Busca un valor en la primera fila de una tabla y devuelve un valor de la misma columna.

- `valor_buscado`: El valor que se busca.
- `matriz_buscar_en`: El rango de celdas en el que se busca; el valor buscado debe estar en su primera fila.
- `indicador_fila`: El número de la fila de la tabla de la que se toma el valor, contando la primera fila como 1.
- `ordenado` (opcional): Falso busca una coincidencia exacta; verdadero u omitido busca el valor más próximo por debajo (la primera fila debe estar ordenada de forma ascendente).

## HYPERLINK

`HYPERLINK(ubicación_vínculo, [nombre_descriptivo])`

Crea una celda que abre un vínculo al hacer clic en ella.

Mantenga pulsada la tecla **Ctrl** y haga clic en la celda para seguir el vínculo, o seleccione la celda y use **Abrir vínculo**. Esto funciona cuando la dirección se escribe en la fórmula entre comillas, como en `HYPERLINK("https://example.org", "Ir")`. Una dirección calculada a partir de otras celdas se muestra, pero no se sigue.

- `ubicación_vínculo`: Adónde lleva el vínculo: una dirección web, un fichero o un lugar de este libro.
- `nombre_descriptivo` (opcional): El texto que se muestra en la celda (el propio vínculo si se omite).

## INDEX

`INDEX(matriz, núm_fila, [núm_columna], [núm_área])`

Devuelve el valor de una fila y una columna de un bloque de celdas.

- `matriz`: Un bloque de celdas, o una lista de valores escrita entre llaves.
- `núm_fila`: El número de la fila del bloque, contando la primera fila como 1.
- `núm_columna` (opcional): El número de la columna del bloque, contando la primera columna como 1.
- `núm_área` (opcional): Qué bloque se usa cuando el primer argumento indica varios (1 para el primero).

## INDIRECT

`INDIRECT(texto_ref, [a1])`

Devuelve la celda a la que apunta una dirección escrita como texto.

- `texto_ref`: Una dirección escrita como texto, como «B5».
- `a1` (opcional): Verdadero u omitido para leer la dirección como letra de columna y número de fila; falso para leerla como números de fila y de columna.

## LOOKUP

`LOOKUP(valor_buscado, vector_buscar_en, [vector_resultado])`

Busca un valor en una fila o columna y devuelve el valor de la misma posición en otra.

- `valor_buscado`: El valor que se busca.
- `vector_buscar_en`: La única fila o columna de celdas en la que se busca.
- `vector_resultado` (opcional): La única fila o columna de celdas de la que se toma el resultado.

## MATCH

`MATCH(valor_buscado, matriz_buscar_en, [tipo_coincidencia])`

Devuelve la posición de un valor en una lista.

- `valor_buscado`: El valor que se busca.
- `matriz_buscar_en`: El bloque de celdas, una fila o una columna, en el que se busca.
- `tipo_coincidencia` (opcional): 1 u omitido busca el mayor valor que no supere el buscado (la lista debe estar ordenada de forma ascendente); 0 busca una coincidencia exacta; -1 busca el menor valor que no sea inferior al buscado (la lista debe estar ordenada de forma descendente).

## OFFSET

`OFFSET(referencia, filas, columnas, [alto], [ancho])`

Devuelve las celdas que están a un número determinado de filas y columnas de una celda inicial.

- `referencia`: Una celda o un bloque de celdas.
- `filas`: Cuántas filas desplazarse: positivo hacia abajo, negativo hacia arriba.
- `columnas`: Cuántas columnas desplazarse: positivo hacia la derecha, negativo hacia la izquierda.
- `alto` (opcional): Cuántas filas de alto tiene el resultado.
- `ancho` (opcional): Cuántas columnas de ancho tiene el resultado.

## ROW

`ROW([referencia])`

Devuelve el número de fila de una celda.

- `referencia` (opcional): Una celda o un bloque de celdas.

## ROWS

`ROWS(matriz)`

Cuenta las filas de un bloque de celdas.

- `matriz`: Un bloque de celdas, o una lista de valores escrita entre llaves.

## SORT

`SORT(matriz, [índice_orden], [orden], [por_columna])`

Devuelve un bloque con sus filas o columnas ordenadas.

- `matriz`: Un bloque de celdas, o una lista de valores escrita entre llaves.
- `índice_orden` (opcional): El número de la columna (o fila) por la que se ordena (1 si se omite).
- `orden` (opcional): 1 u omitido para ascendente; -1 para descendente.
- `por_columna` (opcional): Verdadero para trabajar con columnas; falso u omitido para trabajar con filas.

## SORTBY

`SORTBY(matriz, matriz_orden1, [orden1], ...)`

Devuelve un bloque ordenado según uno o más bloques de celdas.

- `matriz`: Un bloque de celdas, o una lista de valores escrita entre llaves.
- `matriz_orden1`: El bloque de celdas según el que se ordena el primer bloque; debe tener la misma longitud que el primero.
- `orden1` (opcional): 1 u omitido para ascendente; -1 para descendente.
- `...`: Tantos más como necesite, del mismo tipo que el anterior.

## TRANSPOSE

`TRANSPOSE(matriz)`

Convierte las filas en columnas y las columnas en filas.

- `matriz`: Un bloque de celdas, o una lista de valores escrita entre llaves.

## UNIQUE

`UNIQUE(matriz, [por_columna], [una_vez])`

Devuelve las filas o columnas distintas de un bloque.

- `matriz`: Un bloque de celdas, o una lista de valores escrita entre llaves.
- `por_columna` (opcional): Verdadero para trabajar con columnas; falso u omitido para trabajar con filas.
- `una_vez` (opcional): Verdadero para devolver solo los elementos que aparecen una vez; falso u omitido para devolver cada elemento distinto.

## VLOOKUP

`VLOOKUP(valor_buscado, matriz_buscar_en, indicador_columna, [ordenado])`

Busca un valor en la primera columna de una tabla y devuelve un valor de la misma fila.

- `valor_buscado`: El valor que se busca.
- `matriz_buscar_en`: El rango de celdas en el que se busca; el valor buscado debe estar en su primera columna.
- `indicador_columna`: El número de la columna de la tabla de la que se toma el valor, contando la primera columna como 1.
- `ordenado` (opcional): Falso busca una coincidencia exacta; verdadero u omitido busca el valor más próximo por debajo (la primera columna debe estar ordenada de forma ascendente).

## XLOOKUP

`XLOOKUP(valor_buscado, matriz_buscar_en, matriz_devolver, [si_no_encontrado], [modo_coincidencia], [modo_búsqueda])`

Busca un valor en una lista y devuelve el elemento coincidente de otra lista.

- `valor_buscado`: El valor que se busca.
- `matriz_buscar_en`: El bloque de celdas, una fila o una columna, en el que se busca.
- `matriz_devolver`: El rango de celdas del que se toma el resultado de la coincidencia.
- `si_no_encontrado` (opcional): Lo que se devuelve cuando no hay coincidencia (el error #N/A si se omite).
- `modo_coincidencia` (opcional): 0 u omitido para una coincidencia exacta; -1 para el siguiente más pequeño; 1 para el siguiente más grande; 2 para usar comodines.
- `modo_búsqueda` (opcional): 1 u omitido para buscar desde el primero; -1 desde el último; 2 o -2 para una búsqueda binaria en una lista ordenada.

## XMATCH

`XMATCH(valor_buscado, matriz_buscar_en, [modo_coincidencia], [modo_búsqueda])`

Devuelve la posición de un valor en una lista, con opciones para elegir cómo coincidir y en qué sentido buscar.

- `valor_buscado`: El valor que se busca.
- `matriz_buscar_en`: El bloque de celdas, una fila o una columna, en el que se busca.
- `modo_coincidencia` (opcional): 0 u omitido para una coincidencia exacta; -1 para el siguiente más pequeño; 1 para el siguiente más grande; 2 para usar comodines.
- `modo_búsqueda` (opcional): 1 u omitido para buscar desde el primero; -1 desde el último; 2 o -2 para una búsqueda binaria en una lista ordenada.
