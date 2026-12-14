# Trabajar con hojas
<!-- keywords: hoja, hojas, pestaña, pestañas, agregar, insertar, nueva hoja, eliminar, borrar, quitar, cambiar nombre, renombrar, nombre, mover, copiar, duplicar, reordenar, arrastrar, ocultar, mostrar, mostrar hoja, color de pestaña, color, seleccionar varias hojas, Mayús+F11, #REF!, referencia 3D, Mover o copiar -->

Un libro de trabajo se compone de **hojas**, y las **pestañas** de la parte inferior de la ventana son sus nombres. Haga clic en una pestaña para mostrar esa hoja. Cada cambio que se describe a continuación es un paso que puede deshacer y se guarda en el libro de trabajo.

## Agregar una hoja

- Haga clic en el botón **+** después de la última pestaña para agregar una hoja al final.
- Pulse **Mayús+F11**, o use **Inicio > Insertar > Insertar hoja**, para agregar una hoja delante de la que está viendo.

La hoja nueva está vacía, tiene el siguiente nombre libre (Hoja4, Hoja5, etc.) y se abre de inmediato. Un libro de trabajo puede tener hasta 1000 hojas; a partir de ahí, JeffCrunch lo indica y no agrega ninguna, porque un archivo con más no es uno que pueda abrir.

## Cambiar el nombre de una hoja

**Haga doble clic** en la pestaña, escriba el nuevo nombre y pulse **Entrar** (**Esc** cancela el cambio). También puede usar **Inicio > Formato > Cambiar nombre de hoja**.

Un nombre puede tener hasta 31 caracteres. No puede estar vacío, no puede contener ninguno de los caracteres **: \ / ? * [ ]**, no puede empezar ni terminar con un apóstrofo, y no puede ser igual al nombre de otra hoja (las mayúsculas no cuentan como diferencia). El nombre «History» está reservado para el programa. Si no se acepta el nombre, JeffCrunch indica el motivo y la hoja conserva el suyo.

Toda fórmula que nombre la hoja sigue el nombre nuevo. Por ejemplo, **=Presupuesto!B2** pasa a ser **='Presupuesto T1'!B2** si cambia el nombre de Presupuesto a Presupuesto T1. Los nombres que apuntan a la hoja, las reglas de formato condicional y de validación, y los gráficos también la siguen.

## Eliminar una hoja

Haga clic con el botón derecho en la pestaña y elija **Eliminar hoja**, o use **Inicio > Eliminar > Eliminar hoja**. Si la hoja tiene contenido, JeffCrunch pregunta antes. Las fórmulas de otras hojas que leen la hoja eliminada muestran **#REF!**, lo que indica que lo que leían ya no existe. **Deshacer** devuelve la hoja y esas fórmulas.

Un libro de trabajo siempre conserva al menos una hoja visible.

## Mover o copiar una hoja

- **Arrastre** una pestaña a otra posición para mover la hoja.
- O use **Inicio > Formato > Mover o copiar hoja**. Elija delante de qué hoja debe colocarse la hoja seleccionada (o **(después de la última hoja)**), y marque **Copiarlas y dejar los originales donde están** para copiarla en lugar de moverla. La copia se llama como **Presupuesto (2)** y se abre.

Las fórmulas siguen leyendo las hojas que leían, estén donde estén. Una copia tiene las mismas celdas, fórmulas, formatos y tamaños que la hoja de origen. Una referencia sin nombre de hoja (como **A1**) lee la celda propia de la copia; una referencia que nombra una hoja (como **Hoja1!A1**) sigue nombrando esa hoja, aunque sea la hoja de la que procede la copia.

Una copia también conserva la protección, el filtro, los vínculos, la configuración de página y los saltos de página, los grupos de filas y columnas, y el aspecto de sus barras de datos; los vínculos siguen las filas insertadas o eliminadas, en el original antes de la copia y en la copia después. No tiene las imágenes, gráficos, notas, tablas dinámicas, minigráficos ni los nombres que pertenecen solo al original, porque JeffCrunch todavía no los copia; cuando ocurre, lo indica. Una hoja que tiene tablas se copia con copias de ellas (cada una con un nombre, un identificador y una parte propia, y las fórmulas de la copia nombran sus propias tablas). Al eliminar una hoja se eliminan también sus tablas; una fórmula de otra hoja que nombraba una de ellas muestra #REF!, y **Deshacer** la devuelve.

Para enviar una hoja a **otro libro de trabajo**, elíjalo en **Al libro de trabajo** en el mismo cuadro: uno de los libros abiertos, o **(nuevo libro)**, que se crea con la hoja como única hoja. Si esa casilla está marcada, la hoja se copia; si no lo está, la hoja se mueve, lo que significa que se copia y luego se quita del primer libro. Cada libro de trabajo tiene un paso de Deshacer: **Deshacer** en el otro libro quita la hoja de allí, y **Deshacer** en el primero la devuelve. Las fórmulas de otras hojas del primer libro que leían una hoja que movió muestran un error hasta que deshaga el cambio, y el cuadro lo indica antes de hacer nada. Un movimiento nunca quita la hoja del original hasta que todo su contenido esté en el otro libro; lo que el otro libro no admite aparece en el cuadro como perdido, y **Cancelar** deja todo como estaba. Un libro de trabajo debe conservar al menos una hoja visible, y un libro abierto solo para lectura o retenido no se puede modificar, así que JeffCrunch lo indica y no hace nada.

La hoja se envía con sus celdas, formatos, tamaños, celdas combinadas, formatos condicionales, reglas de entrada de datos, notas, vínculos a páginas web, configuración de impresión, color de pestaña, filtro, el formato dentro del texto de las celdas, minigráficos, las celdas excluidas de la comprobación de errores, escenarios y los nombres que pertenecen solo a la hoja. Los formatos, fuentes y colores se agregan al otro libro (un color del tema del primer libro se conserva como el color que muestra cuando los dos temas son distintos). La forma en que se muestra la hoja (filas y columnas inmovilizadas, zoom, líneas de cuadrícula y sentido de lectura), así como su altura de fila y ancho de columna predeterminados, también se envían. Las fórmulas que leen la propia hoja copiada permanecen en la copia, y lo mismo las que leen otra hoja que se envía con ella; una copia cuyo nombre ya está en uso se llama como **Presupuesto (2)**.

Lo que no puede pasar se indica en el cuadro antes de hacer nada, una línea por cada elemento, bajo «Se perderán» en un movimiento y «No se copiarán» en una copia. Son las imágenes, gráficos, formas, imágenes en encabezados y pies de página, tablas dinámicas, minigráficos que leen otras hojas, protección, notas que son conversaciones de comentarios y las notas a partir de los primeros 20 000 de una hoja; una regla, nombre o vínculo que lee otra hoja, un nombre o una tabla del primer libro; un filtro por color; y cualquier parte que el otro libro no pueda contener. Una hoja que tiene una tabla, o una fórmula sobre un rango de hojas como **Hoja1:Hoja3**, todavía no se copia a otro libro, y JeffCrunch lo indica.

Las fórmulas que leen otras hojas del primer libro se convierten en vínculos a su archivo, así que el primer libro debe haberse guardado al menos una vez como archivo .xlsx. La copia muestra los valores que el primer libro tiene ahora. Cambian cuando se actualizan los vínculos (**Actualizar valores** en **Datos > Editar vínculos**). Si el primer libro tiene cambios sin guardar, los vínculos leen su archivo guardado al actualizarse, así que guárdelo para conservar estos valores. Las celdas que usan nombres, tablas, una matriz o un rango derramado, o que leen un tercer libro de trabajo, se copian como los valores que muestran, y el cuadro indica cuántas son. Ambos libros de trabajo deben contar las fechas con el mismo sistema (base 1900 o base 1904).

## Ocultar y mostrar una hoja

Haga clic con el botón derecho en la pestaña y elija **Ocultar hoja** (o use **Inicio > Formato > Ocultar hoja**). La hoja deja de mostrarse, pero sigue en el libro de trabajo y las fórmulas siguen leyéndola. Para volver a mostrarla, haga clic con el botón derecho en cualquier pestaña, elija **Mostrar hoja** y luego haga clic en su nombre en la lista. La lista está vacía cuando no hay ninguna hoja oculta.

## Dar color a una pestaña

Haga clic con el botón derecho en la pestaña y elija **Color de pestaña**; después elija un color, o **Sin color**. El color se muestra como una línea bajo el nombre. Un color que elija de la paleta del tema se guarda como el color sin tema que tiene en ese momento.

## Varias hojas a la vez

**Ctrl+clic** en pestañas para seleccionar más de una, o haga clic en una pestaña y **Mayús+clic** en otra para seleccionar todas las que hay entre ellas. Las pestañas seleccionadas aparecen sombreadas. **Eliminar**, **Ocultar**, **Color de pestaña** y **Mover o copiar** se aplican entonces a todas como un solo paso. Haga clic en una pestaña no seleccionada para seleccionar solo esa.

Lo que escriba o formatee mientras hay varias hojas seleccionadas cambia solo la hoja que está viendo.

## Lo que no se puede hacer

- Un libro de trabajo que tiene una fórmula sobre un rango de hojas, como **=SUMA(Hoja1:Hoja3!A1)**, todavía no puede tener hojas agregadas, eliminadas, renombradas ni movidas, porque eso cambiaría las hojas que abarca la fórmula.
- Después de guardar, **Deshacer** no puede retroceder más allá de una hoja que agregó, copió, eliminó, renombró o movió antes de guardar. El archivo guardado las conserva tal como están. Ocultar, mostrar y el color de pestaña todavía se pueden deshacer.
