# Insertar y eliminar filas, columnas y celdas
<!-- keywords: insertar celdas cortadas, insertar celdas copiadas, desplazar a la derecha, desplazar hacia abajo, insertar, eliminar, quitar, fila, columna, celda, desplazar, mover, añadir, agregar, en blanco, Ctrl+más, Ctrl+menos, clic derecho, encabezado, deshacer, referencia, #¡REF!, fórmula, nombre, combinada, combinadas, tabla, matriz, borde, extremo -->

Puede agregar filas, columnas o celdas vacías en medio de sus datos, y quitar filas, columnas o celdas. Todo lo que está debajo o a la derecha se desplaza para hacer sitio o para cerrar el hueco, y las fórmulas que apuntan a las celdas que se movieron siguen apuntando a ellas.

## Insertar

1. Seleccione los números de fila, las letras de columna o las celdas donde quiere las nuevas. Para agregar tres filas, seleccione tres filas.
2. Pulse **Ctrl y la tecla más** (**Ctrl y la tecla menos** elimina), o use **Inicio > Insertar**, o haga clic con el botón derecho en la selección y elija **Insertar**.

Si selecciona filas o columnas completas, las nuevas se insertan de una vez, encima de las filas o a la izquierda de las columnas. Si selecciona celdas, aparece una pequeña ventana que pregunta cómo deben moverse las celdas siguientes:

- **Desplazar celdas a la derecha** o **Desplazar celdas hacia abajo** mueve solo las celdas de las columnas (o filas) de su selección, y deja el resto de la hoja donde está.
- **Fila completa** o **Columna completa** agrega filas o columnas enteras.

## Insertar celdas cortadas o copiadas

Para colocar celdas que cortó o copió entre otras celdas, en lugar de sobre ellas, córtelas o cópielas primero (**Ctrl+X** o **Ctrl+C**). Después seleccione la celda donde deben ir y use **Inicio > Insertar > Insertar celdas cortadas o copiadas** (el comando dice **Insertar celdas cortadas** o **Insertar celdas copiadas** cuando hay algo que colocar), o haga clic con el botón derecho en la celda y elija ese comando. Una pequeña ventana pregunta si las celdas que están ahí deben **desplazarse a la derecha** o **hacia abajo** para hacer sitio.

El botón **Insertar** y **Ctrl y la tecla más** (también **Ctrl+Mayús y la tecla más**) hacen lo mismo, pero solo cuando está claro lo que quiere:

- cuando las celdas están **cortadas** y el corte sigue pendiente (se ve su borde discontinuo) en la hoja de origen, y
- cuando las celdas están **copiadas** y no ha cambiado nada desde entonces (ni escritura, ni otra edición, ni Deshacer o Rehacer).

En cualquier otro caso, el botón y las teclas insertan celdas en blanco, como siempre. Después de cambiar algo, la copia sigue disponible para **Pegar** y para el comando del menú. **Esc** termina un corte o una copia: desaparece el borde, y el botón y las teclas vuelven a insertar celdas en blanco. Si corta celdas en una hoja y pulsa las teclas en otra, se insertan celdas en blanco; el comando del menú le indica que las celdas cortadas solo pueden colocarse entre otras en su propia hoja. Si hay filas o columnas completas seleccionadas, el comando no está disponible, y Insertar agrega filas o columnas como antes.

- Las celdas cortadas **se mueven**: dejan su lugar original, y lo que apunta a ellas las sigue. Es lo mismo que mantener **Mayús** mientras arrastra el borde de la selección, y es todo o nada: si alguna parte se rechaza, no cambia nada.
- Las celdas copiadas **se colocan** como una copia, tal como lo haría **Pegar** (según indique **Establecer pegado predeterminado**, y con las fórmulas cambiadas para su nueva posición), y la copia sigue lista para que la vuelva a colocar en otro lugar.
- Las celdas se insertan una sola vez, en la celda superior izquierda de lo que seleccionó, aunque haya seleccionado más celdas de las que copió.
- Si la lista está filtrada, las celdas se colocan en las filas visibles, como ocurre al pegar, y el espacio que se crea incluye las filas que el filtro oculta entre medias. Una fila que ocultó a mano cuenta como cualquier otra fila.
- Cada una es un paso que puede deshacer. Las celdas cortadas solo pueden colocarse entre otras en la hoja de la que proceden; para moverlas a otra hoja, use **Pegar**.
- Una celda no puede colocarse en su propio camino (las celdas cortadas de A3:A4 no pueden ir entre A3 y A4), y una hoja protegida lo rechaza. JeffCrunch le indica el motivo y no cambia nada.

## Eliminar

Seleccione lo que quiere quitar y pulse **Ctrl y la tecla menos**, o use **Inicio > Eliminar**. Si hay celdas seleccionadas, la ventana pregunta si desea **desplazar celdas a la izquierda**, **desplazar celdas hacia arriba**, o eliminar la **fila completa** o la **columna completa**. Eliminar es un solo paso, y **Deshacer** devuelve todo lo que quitó, incluidas las fórmulas.

## Qué ocurre después

Una fórmula que apunta a celdas que se mueven apunta a ellas en sus nuevas posiciones. Por ejemplo, en B1 tiene **=SUMA(A1:A5)**. Si inserta una fila encima de la fila 3, la fórmula pasa a ser **=SUMA(A1:A6)**, porque el rango creció para incluir la nueva fila. Si elimina la fila 3, pasa a ser **=SUMA(A1:A4)**. Una fórmula que apuntaba a una celda eliminada muestra **#¡REF!**, lo que indica que la celda que necesita ya no existe. **Deshacer** devuelve la celda y la fórmula.

También siguen a las celdas: las fórmulas de todas las hojas, los nombres (como las áreas de impresión y los títulos de impresión), las celdas combinadas, las celdas a las que se aplican las reglas de validación y los formatos condicionales, las tablas, los gráficos, las imágenes, las notas, los hipervínculos y los saltos de página.

## Lo que no se puede hacer

- No se pueden insertar ni eliminar celdas dentro de una parte de una **fórmula matricial** o de una tabla de datos. Muévalas completas, o déjelas como están. Tampoco se puede eliminar una celda que una tabla de datos lee como entrada.
- Una **tabla dinámica** se mueve con las celdas que la rodean: las filas, columnas o celdas insertadas o eliminadas encima de ella o a su izquierda la desplazan, junto con los filtros que tiene encima, y los datos de los que se genera también se desplazan. Una tabla dinámica no puede modificarse por partes, así que JeffCrunch lo rechaza y se lo indica cuando una inserción o eliminación la atravesaría, le quitaría una parte o la empujaría fuera de la hoja, y cuando se cortan celdas de ella o hacia ella. Use filas o columnas junto a ella, o elija primero **Mover tabla dinámica…**. Una tabla dinámica se cambia con los comandos de la pestaña **Tabla dinámica** (actualizar, cambiar el origen de datos, campos y diseño), no escribiendo en sus celdas.
- Una **tabla** no puede cortarse: no puede insertar una columna dentro de ella, ni eliminar su fila de encabezado o todas sus filas. Inserte o elimine filas dentro de ella, o cambie las celdas que la rodean.
- Una **hoja protegida** no admite insertar ni eliminar filas, columnas o celdas. Para hacerlo, elija **Desproteger hoja** en la pestaña **Revisar**.
- Las celdas al final de la hoja que contienen algo no pueden empujarse fuera del borde. Elimínelas primero.
- Después de guardar, **Deshacer** sigue deshaciendo lo que hizo antes, incluidas las filas y columnas que insertó (en el siguiente guardado se vuelven a quitar). Lo único que no puede devolver son las filas, columnas o celdas que **eliminó**: el fichero guardado ya ha perdido lo que contenían. Por eso **Deshacer** se detiene en la última eliminación guardada, y la línea de la parte inferior de la ventana lo indica al guardar.
- Un paso que mueve o elimina tantas celdas que **Deshacer** no puede guardar (más de unos 128 MB) pide confirmación antes, como lo hacen los programas de hojas de cálculo habituales: «Esto no se puede deshacer». Si continúa, se realiza y **Deshacer** no vuelve atrás ni sobre ese paso ni sobre lo anterior.
