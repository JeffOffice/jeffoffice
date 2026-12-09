# Usar estilos
<!-- keywords: estilo de lista, guardar un estilo de lista, estilo de lista multinivel, estilos de lista, administrar estilos, estilo bloqueado, bloquear un estilo, limitar el formato, restringir el formato, exportar estilos, archivo de plantilla, dotx, ocultar un estilo, estilos recomendados, estilos, estilo, panel Estilos, título, normal, crear estilo, nuevo estilo, modificar estilo, cambiar estilo, basado en, estilo siguiente, actualizar automáticamente, galería, estilo de carácter, estilo de párrafo, ctrl+alt+mayús+s, fichero de plantilla -->

Un **estilo** es un conjunto guardado de aspectos: una fuente, un tamaño, el espaciado y más. Cuando da un estilo a un párrafo, el párrafo adopta todos sus aspectos a la vez. Si cambia el estilo, cambian también todos los párrafos que lo tienen. Por eso los estilos mantienen ordenados los documentos largos.

JeffWrite tiene dos tipos:

- Un **estilo de párrafo** define el aspecto de párrafos completos. **Título 1** y **Normal** son estilos de párrafo.
- Un **estilo de carácter** define el aspecto de las palabras que selecciona. **Strong** es un estilo de carácter.

## Aplicar un estilo a su texto

1. Haga clic en un párrafo o seleccione las palabras que quiere cambiar.
2. Haga clic en un estilo de la galería **Estilos** de la pestaña **Inicio**. También puede pulsar **Ctrl+Mayús+N** para Normal, o **Ctrl+Alt+1**, **Ctrl+Alt+2** o **Ctrl+Alt+3** para Título 1, 2 o 3.

Un estilo de párrafo se aplica a todos los párrafos que toque. Un estilo de carácter se aplica a las palabras que seleccionó.

## Abrir el panel Estilos

Haga clic en la pequeña flecha de la esquina del grupo **Estilos**, o pulse **Ctrl+Alt+Mayús+S**. El panel **Estilos** se abre a la derecha. Muestra los estilos de su documento, cada uno con su propio aspecto.

- El estilo donde está el cursor aparece en negrita, con una flecha delante de su nombre.
- Haga clic en un estilo para aplicarlo a su selección.
- Use la lista bajo los estilos para elegir cuáles mostrar:
  - **En uso** muestra solo los estilos que usa su texto.
  - **Todos los estilos** muestra todos, incluidos los que su documento aún no tiene. Un estilo se añade al documento la primera vez que lo usa.
  - **Recomendados** muestra los estilos pensados para verse. Un estilo que está oculto hasta que se usa aparece aquí en cuanto lo usa.
- Haga clic en **Administrar…** bajo la lista para elegir, en cada estilo, si es **Recomendado** (se muestra en la galería), si está **Oculto** (no aparece en ninguna lista) y su **Orden en las listas**. Un número menor aparece antes. Haga clic en **Aceptar**; todos los cambios se realizan en un solo paso, así que un **Deshacer** los revierte.
- En **Administrar…**, haga clic en **Eliminar** para quitar un estilo que creó. Los párrafos que lo tenían vuelven a Normal, y los estilos que se basaban en él pasan a basarse en lo que él usaba. Los estilos que vienen con JeffWrite no se pueden eliminar. Eliminar es un solo paso, así que **Deshacer** devuelve el estilo.
- En **Administrar…**, haga clic en **Importar desde fichero…** para copiar estilos de otro documento. Elija el fichero, marque los estilos que quiere y haga clic en **Aceptar**. Un estilo que necesita otro estilo trae consigo ese otro. Los estilos que ya tiene se dejan como están, salvo que marque **Reemplazar estilos que tienen el mismo nombre**. Importar es un solo paso para deshacer.
- En **Administrar…**, haga clic en **Exportar a fichero…** para guardar algunos de sus estilos en un fichero de plantilla (un fichero **.dotx**). Marque los estilos que quiere, haga clic en **Aceptar** y elija dónde guardarlo. Otro documento puede tomarlos de ese fichero con **Importar desde fichero…**. Un estilo que necesita otro estilo trae consigo ese otro.
- Marque **Bloqueado** en un estilo para bloquearlo. Después, marque **Limitar el formato a los estilos que no están bloqueados** para activar el límite. Mientras el límite está activo, nadie puede dar formato a mano al texto, por ejemplo con **Negrita** o **Centrar**, ni usar un estilo bloqueado. Pueden seguir usando todos los demás estilos. La barra de estado lo indica cuando se rechaza un comando. Desmarque la casilla para desactivar el límite. Si el documento está protegido con contraseña, primero detenga esa protección en **Revisar > Restringir edición**. El límite y los bloqueos se guardan en el fichero.
- Bajo la lista, el cuadro **Ordenar** pone los estilos en orden. **Alfabéticamente** los ordena por nombre. **Según recomendación** pone primero los estilos más útiles. **Por tipo** muestra los estilos de párrafo, luego los vinculados y después los de carácter. **Basado en** agrupa cada estilo con el estilo en el que se basa.

## Crear un estilo a partir de su texto

1. Dé formato a un párrafo como desee. Por ejemplo, póngalo en negrita, céntrelo y ajuste el tamaño.
2. Haga clic en **Nuevo estilo** en la parte inferior del panel, o en **Crear un estilo** en la pestaña **Inicio**.
3. Escriba un **Nombre**. El nombre puede tener hasta 255 letras y no puede ser el nombre de otro estilo.
4. Revise las demás opciones y haga clic en **Aceptar**.

El **Tipo de estilo** puede ser **Párrafo**, **Carácter** o **Vinculado**. Un estilo vinculado es un estilo de párrafo con un estilo de carácter de igual aspecto a su lado (con el mismo nombre que el de párrafo y «Car» añadido), de modo que el aspecto se puede aplicar a un párrafo completo o solo a algunas palabras. Cuando cambie después el estilo de párrafo, su estilo de carácter también adopta el nuevo aspecto.

Un estilo de **Tabla** controla los bordes, la fila de encabezado y las filas con bandas de una tabla, y un estilo de **Lista** controla los números o viñetas de una lista. Para estos dos, escriba el **Nombre** y haga clic en **Aceptar**; se abre el cuadro de ese tipo con el nombre ya escrito. Una lista creada así siempre se guarda como estilo de lista. Un estilo de tabla o de lista no se conserva al guardar el documento como fichero .odt (estilos de tabla) o .rtf (ambos); **Comprobar compatibilidad** (Archivo > Información) se lo indica.

**Disponible en** permite elegir **Solo en este documento** o **Nuevos documentos basados en esta plantilla**. Con la segunda opción, el estilo también se guarda en la plantilla de la que parten los documentos nuevos.

El nuevo estilo se guarda con su documento, y su párrafo lo adopta. Un **Deshacer** (Ctrl+Z) elimina el estilo.

## Cambiar un estilo

1. Haga clic en un párrafo que tenga el estilo. O haga clic en el estilo del panel.
2. Haga clic en **Modificar** en la parte inferior del panel, o en **Modificar estilo** en la pestaña **Inicio**.
3. Cambie lo que quiera y haga clic en **Aceptar**.

El cuadro de diálogo tiene estas opciones:

- **Nombre** es el nombre del estilo. Un estilo que viene con JeffWrite conserva su nombre.
- **Basado en** es el estilo del que parte este. El nuevo estilo se parece a ese, salvo en lo que cambie. Si cambia después el estilo base, este lo sigue.
- **Estilo para el párrafo siguiente** es el estilo que recibe el párrafo siguiente al pulsar **Intro** al final de este. Un encabezado suele ir seguido de Normal.
- **Fuente**, **tamaño**, **Negrita**, **Cursiva**, **Subrayado** y **color** definen el aspecto de las palabras.
- **Alineación**, **sangría**, **espaciado** e **interlineado** definen el aspecto de los párrafos.
- **Agregar a la galería de estilos** coloca el estilo en la galería de la pestaña **Inicio**.
- **Actualizar automáticamente** hace que el estilo siga su formato. Cuando cambia un párrafo que tiene este estilo, el estilo cambia para coincidir, y también cambian todos los demás párrafos que lo tienen.

Cuando cambia un estilo, cambian los párrafos que lo tienen. Si dio a un párrafo un aspecto propio, como una palabra en rojo, lo conserva.

Si hace clic en **Aceptar** sin cambiar nada, el documento no se modifica.

## Ver de dónde viene el aspecto de su texto

Haga clic en **Inspector de estilos** en la parte inferior del panel Estilos. El panel sigue al cursor, ya esté en el texto, en un encabezado, en un pie de página o en una nota, y muestra tres cosas:

- El **Estilo de párrafo** del párrafo. Si el párrafo está en una tabla, debajo se indica el estilo de la tabla. Bajo el nombre, «Más» enumera lo que el párrafo define por sí mismo, por encima de su estilo, como la alineación, las sangrías, el espaciado, los interlineados, las tabulaciones, los bordes, el sombreado, el salto de página antes, el nivel de esquema, la numeración o las viñetas y la dirección del texto. **Borrar formato de párrafo** quita esos aspectos, de modo que el párrafo se vea como indica su estilo. Lo que el estilo de una tabla aporta a sus párrafos no se enumera, porque no es propio del párrafo.
- El **Estilo de carácter** del texto, si tiene uno. **Borrar estilo de carácter** lo quita.
- El **Formato de texto** que tienen las letras por sí mismas, como una fuente, un tamaño, negrita, un color, texto oculto o un borde. **Borrar formato de carácter** lo quita, de modo que las letras se vean como indican sus estilos. El idioma del texto y su estilo de carácter se mantienen.

Seleccione primero el texto para borrar solo ese texto. Sin texto seleccionado, el panel describe la letra que está antes del cursor, y **Borrar estilo de carácter** y **Borrar formato de carácter** actúan sobre todo el tramo de letras alrededor del cursor que tienen el mismo aspecto que esa letra. Si selecciona varios párrafos o letras distintas, el panel indica «Varios estilos en la selección» o «Varios aspectos en la selección», enumera lo que contiene la selección, y los botones actúan sobre todo ello.

Cada botón es un solo paso, así que **Deshacer** (Ctrl+Z) devuelve el aspecto, y el cursor se queda donde estaba. Cambiar un estilo nunca hace que sus párrafos definan el aspecto por sí mismos, de modo que un párrafo que sigue a su estilo no muestra nada bajo «Más». Mayús+F1 sigue abriendo Mostrar formato, que muestra el aspecto en sí.

## Actualizar un estilo para que coincida con su texto

Dé formato a un párrafo como desee. Después haga clic en **Actualizar estilo para que coincida con la selección** en la pestaña **Inicio**. El estilo de ese párrafo adopta los cambios que hizo, y todos los párrafos con ese estilo lo siguen.

## Guardar una lista como estilo de lista

Un **estilo de lista** es una lista numerada o con viñetas con nombre. Conserva los nueve niveles: el número o la viñeta de cada nivel, su texto, dónde empieza y dónde se sitúa el texto.

1. Haga clic en **Lista multinivel** en la pestaña **Inicio** y, después, en **Definir nueva lista multinivel…**.
2. Configure los niveles como desee.
3. Marque **Guardar como estilo de lista** y escriba un nombre. Si el nombre está vacío o ya se usa, el cuadro lo indica y sigue abierto.
4. Haga clic en **Aceptar**. Los párrafos seleccionados adoptan el estilo de lista.

El estilo de lista aparece ahora en dos lugares: bajo **Estilos de lista** en la galería **Lista multinivel** (los primeros 100), y en el panel **Estilos** (todos). Seleccione párrafos y haga clic en su nombre para dárselo.

- **Cambiarlo.** Haga clic en **Lista multinivel**, **Modificar estilo de lista** y el nombre; o elija el estilo de lista en el panel **Estilos** y haga clic en **Modificar…**. Todos los párrafos que tienen el estilo de lista cambian con él, en el texto y en encabezados, pies de página y notas. En el texto es un solo paso, así que un **Deshacer** lo revierte.
- **Eliminarlo.** Haga clic en **Lista multinivel**, **Eliminar estilo de lista** y el nombre. Los párrafos conservan sus números y viñetas tal como se ven; simplemente ya no siguen a un estilo.
- **Guardarlo en un fichero.** Un estilo de lista se conserva en un fichero `.docx` como estilo de numeración, y en un fichero `.odt` como estilo de lista. Vuelve a ser un estilo de lista al abrir de nuevo el fichero. Un fichero puede tener hasta 1000 estilos de lista; los demás se usan como listas normales.

Un nivel puede seguir vinculado a un estilo de párrafo, como en cualquier lista multinivel. Entonces el estilo de párrafo se numera según el estilo de lista, y **Modificar estilo de lista** muestra el vínculo para que pueda cambiarlo.

Si el cuadro no tiene una lista a la que asignar el estilo (por ejemplo, porque el texto seleccionado está bloqueado), no se guarda ningún estilo de lista y un mensaje lo indica.

## Cambiar el aspecto de los números o viñetas

Puede dar a los números o viñetas de una lista su propia fuente, tamaño, color, negrita, cursiva o subrayado, sin cambiar las palabras que hay junto a ellos.

1. Haga clic en un número o viñeta de la lista. O sitúe el cursor en un elemento y pulse **Alt+Mayús+N** (**Seleccionar números**, también en el menú contextual, en **Viñetas y numeración**). Los números de ese nivel de la lista aparecen seleccionados, y la barra de estado lo indica.
2. Elija lo que quiera: una fuente o un tamaño en la pestaña **Inicio**, **Negrita**, **Cursiva**, **Subrayado**, un color, o el cuadro **Fuente** (**Ctrl+D**), que muestra entonces la fuente propia de los números.
3. Pulse **Esc**, haga clic en el texto o mueva el cursor para volver a las palabras.

El cambio afecta a todos los números o viñetas de ese nivel en esa lista, y cada elección es un paso, así que un **Deshacer** lo revierte. Cualquier otro comando, y escribir, **Suprimir**, **Pegar** y **Cortar**, primero dejan de lado los números y después actúan sobre las palabras como de costumbre. Esto funciona igual para una lista en el texto, en una celda de tabla, en un encabezado o pie de página que esté editando, y en una nota al pie o al final que esté editando. El aspecto se conserva en ficheros `.docx` y `.odt`. Un fichero `.rtf` no lo conserva y muestra los números con el aspecto del texto.

## Temas relacionados

- [Cambiar el aspecto del texto](font)
- [Copiar un aspecto con Copiar formato](format-painter)
- [Usar JeffWrite con el teclado](keyboard)
