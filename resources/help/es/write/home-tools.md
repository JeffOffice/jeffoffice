# Cambiar mayúsculas y minúsculas, ordenar y pegar de otras formas
<!-- keywords: botón opciones de pegado, cortar y pegar inteligente, espacios al pegar, línea horizontal, regla, mostrar formato, inspector de estilos, mayús+f1, tabulaciones, tabulador, tabulación de barra, barra de tabulación, tabulaciones predeterminadas, distancia de tabulación, carácter de relleno, mantener con el siguiente, mantener líneas juntas, salto de página antes, viuda, huérfana, nivel de esquema, saltos de línea y de página, cambiar mayúsculas y minúsculas, mayúsculas, minúsculas, oración con mayúscula inicial, poner en mayúscula, alternar mayúsculas, mayús+f3, ordenar, ordenar párrafos, alfabético, orden, pegar, pegado especial, continuar lista, nueva lista, combinar lista, anidar tabla, celdas de hoja de cálculo, mantener solo texto, combinar formato, seleccionar formato similar, seleccionar texto con formato similar, rtf, texto enriquecido, texto con formato, arrastrar texto, texto sin formato, imagen, portapapeles -->

Estas herramientas están en la ficha **Inicio**. Actúan sobre el texto seleccionado.

## Cambiar las mayúsculas de las letras

La **capitalización** de una letra indica si es una letra mayúscula (A) o minúscula (a).

1. Seleccione el texto. Si no hay nada seleccionado, JeffWrite cambia la palabra en la que está el cursor.
2. En el grupo **Fuente**, haga clic en **Cambiar mayúsculas y minúsculas**.
3. Elija una opción:
   - **Oración con mayúscula inicial** pone en mayúscula la primera letra de cada oración. El resto queda en minúscula.
   - **minúsculas** convierte todas las letras en minúsculas.
   - **MAYÚSCULAS** convierte todas las letras en mayúsculas.
   - **Poner En Mayúsculas Cada Palabra** pone en mayúscula la primera letra de cada palabra.
   - **tIPO iNVERSO** convierte cada mayúscula en minúscula, y cada minúscula en mayúscula.

Pulse **Mayús+F3** para recorrer tres de ellas en orden: **Poner En Mayúsculas Cada Palabra**, luego **MAYÚSCULAS** y después **minúsculas**.

El aspecto de las letras no cambia. La negrita se mantiene. **Ctrl+Z** deshace el cambio en un solo paso. Si el control de cambios está activado, el cambio aparece como una eliminación y una inserción.

## Ordenar párrafos

Ordenar pone los párrafos en orden, por ejemplo de la A a la Z. Úselo para una lista de nombres o para las líneas de una tabla hecha con tabulaciones o comas.

1. Seleccione dos o más párrafos.
2. En el grupo **Párrafo**, haga clic en **Ordenar**.
3. Elija el criterio de ordenación. Cada opción tiene un **campo**, un **tipo** y un **orden**.
   - El **campo** es una parte del párrafo. El campo 1 es la primera parte. Diga que las partes están separadas por comas o tabulaciones, en el cuadro de abajo de las claves. Si lo deja en **Párrafos**, todo el párrafo es el único campo.
   - El **tipo** es **Texto**, **Número** o **Fecha**. Un número se ordena por su valor, así que 9 va antes que 10.
   - El **orden** es **Ascendente** (de la A a la Z, de menor a mayor, de más antiguo a más reciente) o **Descendente**.
4. Use **Luego por** para desempatar.
5. Marque **El primer párrafo es un encabezado** para dejarlo en su sitio.
6. Haga clic en **Aceptar**.

Cada párrafo conserva su propio aspecto. Mientras el control de cambios está activado, la ordenación se hace como de costumbre, sin registro, y la barra de estado indica que no se registró como cambio controlado. No se ordenan las filas de una tabla que tenga una fila insertada o eliminada: acepte o rechace antes esos cambios.

## Pegar de otras formas

Haga clic en la pequeña flecha debajo de **Pegar** para ver más opciones:

- Cuando el texto procede de otro programa que pone texto enriquecido (RTF) en el portapapeles, **Ctrl+V** conserva su aspecto: fuentes, tamaños, colores, negrita, listas, tablas, vínculos e imágenes. Si el programa no dio texto enriquecido, JeffWrite usa su forma de página web (HTML) y, después, solo las palabras. El texto enriquecido de más de 16 MB no se lee, y el pegado usa la siguiente forma. Arrastrar texto con formato de otro programa a la página hace lo mismo.
- **Combinar formato** pega el texto con el aspecto del lugar donde va. Solo se conservan la negrita, la cursiva, el subrayado y el tachado.
- **Mantener solo texto** pega las palabras sin ningún aspecto.
- **Imagen** pega una imagen del portapapeles. Aparece atenuada cuando el portapapeles no contiene ninguna imagen.
- **Pegado especial** (**Ctrl+Alt+V**) muestra todas las formas en que se puede pegar ahora el contenido del portapapeles y le permite elegir una, como **Texto con formato (RTF)**, **Texto sin formato** o **HTML**.

Una opción aparece atenuada cuando el portapapeles no contiene nada que pueda usar.

Justo después de pegar, aparece junto al cursor un pequeño botón **Opciones de pegado**. Haga clic en él para elegir **Mantener formato de origen**, **Combinar formato** o **Mantener solo texto**. JeffWrite deshace el pegado y lo vuelve a hacer de esa manera. El cambio es un solo paso: un único **Deshacer** deshace todo el pegado, por muchas veces que cambie de opinión. Desde el teclado, pulse la tecla **Ctrl** (la tecla **Control** en un Mac) después de pegar para abrir el menú del botón, y luego use las teclas de flecha y **Entrar** para elegir. El botón desaparece en cuanto escribe, mueve el cursor o pulsa **Esc**, y no se ofrece en un documento que no se puede modificar.

**Establecer pegado predeterminado** está en la página **Avanzado** de **Opciones**. Tiene un cuadro para pegar dentro del mismo documento, otro para pegar entre documentos y otro para pegar desde otros programas. Cada uno puede ser **Mantener formato de origen** (como era antes), **Combinar formato** o **Mantener solo texto**, y **Pegar** (**{key:Paste}**) hace lo que se haya configurado según el origen del contenido. Por ejemplo: si configura pegar desde otros programas como **Mantener solo texto**, las palabras copiadas de una página web se incorporan con el formato del lugar donde se pegan. Aun así, puede elegir otra forma para un pegado concreto con el botón **Opciones de pegado**.

Otros dos cuadros de esa página definen qué hace **Pegar** con los elementos de lista pegados junto a una lista (**Según están**, **Continuar lista**, **Nueva lista** o **Combinar lista**) y con las celdas de una hoja de cálculo (**Con su aspecto**, **Como palabras**, **Tabla**, **Anidar tabla**, **Combinar tabla**, **Insertar como filas nuevas** o **Sobrescribir celdas**). Cada opción se usa solo donde encaja: **Anidar tabla** con el cursor fuera de una tabla, por ejemplo, pega las celdas con su aspecto. Si eligió **Como palabras** en ese cuadro, las celdas de una hoja de cálculo siempre se pegan como palabras, con tabulaciones entre las celdas.

Cuando el pegado trae párrafos de lista junto a una lista, el botón también ofrece **Continuar lista** (los números siguen la lista que está al lado), **Nueva lista** (la numeración empieza de nuevo en 1) y **Combinar lista** (los elementos se unen a la lista de al lado y toman su aspecto). Un **Ctrl+V** normal coloca los elementos tal como venían, y una opción cambia ese comportamiento. Las mismas opciones son comandos del menú Pegar de la ficha Inicio y de **Pegado especial**, de modo que también se pueden usar desde el teclado.

Cuando el portapapeles contiene celdas de hoja de cálculo (copiadas desde JeffCrunch u otro programa como tabla o como líneas con tabulaciones entre las celdas), un **Ctrl+V** normal las pega como una tabla que se parece a las celdas originales: las fuentes, tamaños, colores, sombreados, bordes y alineación de cada celda, las celdas combinadas y los anchos de columna cuando el otro programa los indica. La tabla nunca es más ancha que el lugar donde cae (el área de texto de la página, o una columna de una página con columnas), y las tablas anchas se reducen manteniendo sus columnas en las mismas proporciones. Una imagen dentro de una celda se omite, y un mensaje lo indica. Fuera de una tabla, el botón ofrece entonces **Mantener formato de origen** (la tabla tal como venía), **Coincidir con el estilo de tabla de destino** (las palabras en el estilo de tabla de su documento), **Combinar formato** (las palabras, con su negrita y sus vínculos, y sin tabla) y **Mantener solo texto** (las palabras con tabulaciones entre ellas); **Pegado especial** muestra las mismas opciones. En un encabezado, un pie de página o una nota, que no admiten tablas, las celdas llegan como palabras, una fila por párrafo y con tabulaciones entre las celdas. El texto con formato de un procesador de textos, que trae su propio RTF con la tabla, se lee primero desde ese RTF. Con el cursor dentro de una tabla, un **Ctrl+V** normal pega las palabras, y las opciones siguientes colocan las celdas como celdas. Una página web con palabras y una tabla se pega como palabras y tabla, con todas las palabras de sus celdas; una demasiado grande para ser una tabla se pega como palabras, y un mensaje lo indica. Con el cursor dentro de una tabla, el botón ofrece **Anidar tabla** (una tabla dentro de la celda), **Combinar tabla** (las celdas se unen a la tabla, que obtiene las columnas que necesita), **Insertar como filas nuevas**, **Insertar como columnas nuevas** (las celdas van en columnas nuevas después de la celda del cursor, desde su fila hacia abajo; una tabla puede tener como máximo 256 columnas y 50 000 celdas, y si una celda combinada atraviesa el lugar de las columnas, el pegado se rechaza con un mensaje) y **Sobrescribir celdas** (las celdas reemplazan las de la tabla, desde la celda del cursor en adelante). Una tabla pegada tiene como máximo 500 filas y 63 columnas, y las tablas de una página, como máximo 31 500 celdas; una celda de celdas pegadas con la opción **Tabla** contiene como máximo 4000 caracteres, y lo que exceda se omite con un mensaje. Una tabla anidada dentro de otra puede tener como máximo 8 niveles de profundidad, y una tabla anidada cuyas columnas quedarían demasiado estrechas para la celda se rechaza. Cada pegado es un paso: **Deshacer** lo quita todo, y **Rehacer** lo vuelve a poner.

**Cortar y pegar inteligente** mantiene bien los espacios al mover palabras. Si corta palabras completas que están entre dos espacios, JeffWrite también elimina uno de los espacios, para que no quede un espacio doble. Si pega una palabra pegada a otra, añade un espacio entre ellas. No modifica el interior de una palabra. Para desactivarlo, haga clic en **Archivo > Opciones > Avanzado** y desmarque **Cortar y pegar inteligente**.

## Saltos de línea y de página, y tabulaciones

Haga clic en el pequeño botón de la esquina del grupo **Párrafo** para abrir el cuadro **Párrafo**. Debajo de las opciones de espaciado hay estas:

- **Control de líneas viudas y huérfanas** evita que una línea suelta de un párrafo quede sola al principio o al final de una página.
- **Mantener con el siguiente** mantiene el párrafo en la misma página que el siguiente. Úselo para un título.
- **Mantener líneas juntas** mantiene todas las líneas del párrafo en una misma página.
- **Suprimir números de línea** excluye este párrafo cuando la página numera sus líneas (vea Diseño > Números de línea).
- **Salto de página antes** hace que el párrafo empiece en una página nueva.
- **No dividir palabras** impide que las palabras del párrafo se separen con un guion al final de una línea.
- **No añadir espacio entre párrafos del mismo estilo** elimina el espacio entre dos párrafos que tienen el mismo estilo.
- **Nivel de esquema** indica dónde está el párrafo en el esquema del documento: **Texto del cuerpo**, o un nivel del 1 al 9.

Haga clic en **Tabulaciones** en el cuadro para definir las tabulaciones. Una tabulación es una posición a la que salta el texto al pulsar **Tab**. Escriba su posición, elija cómo se alinea el texto en ese punto (izquierda, centro, derecha o decimal) y elija un carácter de relleno. Un carácter de relleno es la fila de puntos, guiones o una línea que llena el espacio antes de la tabulación. Haga clic en **Establecer** para añadirla. Para quitar una, selecciónela en la lista y haga clic en **Borrar**. **Borrar todas** las elimina todas.

Elija **Barra** para definir una barra. Una barra no detiene el texto. Dibuja una línea vertical fina en esa posición, en cada línea del párrafo. Sirve para poner un filete entre columnas de texto. Una barra no tiene carácter de relleno. La regla no muestra las barras. Un párrafo admite hasta 64. Pendiente: en un párrafo que se lee de derecha a izquierda, las barras aún se miden desde el borde izquierdo. Establézcalas y bórrelas en el cuadro **Tabulaciones**.

**Tabulaciones predeterminadas** es la distancia entre las tabulaciones que tiene un párrafo cuando no tiene las suyas propias, y más allá de la última que sí tiene. La distancia habitual es de 1,3 cm. Esta opción afecta a todo el documento, no solo al párrafo en el que está. La nueva distancia se aplica a todos los párrafos en cuanto hace clic en **Aceptar**.

## Bordes y sombreado de párrafos

Seleccione uno o más párrafos. En el grupo **Párrafo**, el botón **Bordes** tiene las opciones rápidas: **Borde inferior**, **Borde superior**, **Borde izquierdo**, **Borde derecho**, **Todos los bordes** y **Sin borde**. Una opción rápida dibuja una línea sencilla, de medio punto de grosor, a un punto de distancia de las palabras. Una opción para un solo lado deja los demás lados como estaban.

**Bordes y sombreado**, al final de esa lista, abre un cuadro. Marque los lados que llevan línea, o haga clic en **Cuadro** o **Ninguno**. Marque **Entre** para poner una línea entre los párrafos seleccionados que tienen los mismos bordes. Después elija el **Estilo** (simple, doble, grueso, punteado, discontinuo, guiones cortos, guion-punto o guion-punto-punto), el **Ancho**, el **Color** y la **Distancia del texto**. **Sombreado** rellena los párrafos con un color. El botón **Sombreado**, junto a **Bordes**, establece solo el relleno, con los mismos colores que **Color de fuente**.

Las líneas y el relleno son un solo paso que **Deshacer** quita, y se conservan al guardar un archivo .docx u .odt. Si un párrafo procede de un archivo con su propio borde o relleno, su elección lo sustituye.

## Dibujar una línea horizontal

Haga clic en **Línea horizontal** en el grupo **Párrafo**. JeffWrite añade un párrafo propio con una línea fina debajo, después del párrafo en el que está el cursor. El cursor pasa a un párrafo normal debajo de la línea. Para quitar la línea, seleccione su párrafo y elimínelo.

## Ver qué está definido donde está el cursor

Pulse **Mayús+F1**, o use **Mostrar formato**. Un cuadro muestra los estilos, la fuente, el tamaño, el aspecto de las letras, el color, y la alineación, las sangrías y el espaciado del párrafo en el cursor. Solo los muestra. Para cambiarlos, use los cuadros **Fuente** y **Párrafo**.

## El panel Portapapeles

El panel Portapapeles recuerda los últimos 24 elementos que copió o cortó en el programa de esta ventana, para que pueda pegar uno anterior sin volver a copiarlo. Haga clic en la pequeña flecha de la esquina del grupo **Portapapeles** de la ficha **Inicio** (o pulse **Alt**, luego **H** y luego **FO**) para abrirlo. Aparece un panel junto a la página.

Cada elemento muestra una pequeña vista previa y el tipo de contenido: texto, texto con formato, celdas, una imagen, formas o diapositivas. El más reciente está arriba. Haga clic en un elemento para pegarlo donde estén el cursor o la selección. Se pega como cualquier otro pegado: un paso de **Deshacer** lo quita, y el botón Opciones de pegado aparece como de costumbre.

- **Pegar todo** pega todos los elementos, del más antiguo al más reciente, para que se lean en el orden en que los copió.
- **Eliminar** quita el elemento elegido. **Borrar todo** quita todos.
- El panel solo recoge elementos mientras está abierto. Para seguir recogiéndolos después de cerrarlo, marque **Seguir recopilando cuando se cierre este panel**. La elección se recuerda, y la recopilación empieza al iniciar el programa, antes de abrir el panel.
- Para recoger también lo que copie en otros programas, marque **Recopilar también lo que se copie en otros programas**. Solo se guardan el texto sin formato y las imágenes, y esta opción se desactiva cada vez que se abre el programa. Con ella activada, una copia hecha en otro programa se lee por completo antes de que este programa decida si la conserva, de modo que una copia muy grande puede hacer que este programa se detenga un momento y use tanta memoria como tenga la copia. Solo se lee una forma: su texto, cuando lo tiene, o, si no, una imagen. Con esta opción desactivada, no se lee nada copiado en otros programas.

Los elementos se guardan solo en la memoria del programa. No se guarda nada en un archivo, y la lista se vacía al cerrar la última ventana del programa. Un elemento sigue en la lista después de cerrar el documento del que procede. No se conserva un elemento de más de 8 MB, y el panel lo indica cuando ocurre; una imagen cuenta 4 bytes por cada punto (píxel), así que una imagen de más de unos 2 millones de píxeles es demasiado grande. Todos los elementos juntos se limitan a 64 MB, y se eliminan primero los más antiguos. Nunca se conserva nada que un gestor de contraseñas marque como secreto.

## Seleccionar todo el texto que tiene el mismo aspecto

Seleccione una palabra, o coloque el cursor en ella. Después haga clic en **Inicio > Seleccionar > Seleccionar texto con formato similar**. JeffWrite selecciona cada fragmento del texto principal que tiene el mismo estilo de párrafo, el mismo estilo de carácter y los mismos cambios hechos a mano (por ejemplo, negrita y rojo) que las primeras palabras seleccionadas. Las palabras que se ven parecidas por motivos distintos, como una en negrita por un estilo y otra en negrita a mano, no son iguales. El texto de encabezados, pies de página, notas y cuadros de texto no se incluye. Se seleccionan como máximo 2000 lugares; JeffWrite le avisa cuando hay más. Después puede cambiarlos todos a la vez, y **Deshacer** quita el cambio en un solo paso. El comando solo selecciona, así que también funciona en un documento protegido contra cambios.
