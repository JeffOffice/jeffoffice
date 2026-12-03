# Gráficos
<!-- keywords: gráfico, gráficos, gráfica, gráfico de columnas, gráfico de barras, gráfico de líneas, gráfico circular, anillo, área, dispersión, insertar gráfico, datos del gráfico, editar datos, título del gráfico, leyenda, etiquetas de datos, tipo de gráfico, formato de gráfico, ejes, título del eje, líneas de cuadrícula, estilo de gráfico, partes del gráfico, diseños, colores, estilos, intercambiar filas y columnas, formatear eje, barras de error, línea de tendencia, filtros de gráfico, elementos del gráfico -->

Un **gráfico** convierte los números en una imagen, como columnas, una línea o porciones de un círculo. En este tema se explica cómo insertar un gráfico en un documento, cómo escribir sus números y cómo cambiar su aspecto.

## Insertar un gráfico

1. Coloque el cursor donde debe ir el gráfico.
2. Haga clic en **Insertar > Gráfico** y elija un tipo: columnas, columnas apiladas, columnas apiladas al 100 %, barras, barras apiladas, líneas, líneas con marcadores, circular, anillo, área, área apilada, dispersión, radar, radar con marcadores, radar relleno, máximo-mínimo-cierre, apertura-máximo-mínimo-cierre, volumen-máximo-mínimo-cierre, volumen-apertura-máximo-mínimo-cierre, burbuja o burbuja con efecto 3D.

Un gráfico **bursátil** muestra precios: una línea para cada categoría desde su precio más alto hasta el más bajo, con un pequeño punto para el cierre o, cuando hay apertura, una barra entre la apertura y el cierre (clara si sube y oscura si baja). El gráfico se crea con sus columnas tal como están, de izquierda a derecha, y no se comprueba que los números correspondan a cada lugar. Por eso colóquelos en este orden: máximo, mínimo y cierre; apertura, máximo, mínimo y cierre; volumen, máximo, mínimo y cierre; o volumen, apertura, máximo, mínimo y cierre. Si las columnas están en otro orden, el gráfico se dibuja igualmente, pero las marcas significan otra cosa (el punto de cierre va en la tercera columna de precios, y la caja va desde la primera columna de precios hasta la última). Con volumen, este se lee en el eje izquierdo, y los precios, en un segundo eje a la derecha. Si el número de columnas no corresponde al tipo, JeffOffice indica cuántas necesita y no crea el gráfico.

Un gráfico de **burbujas** muestra tres números para cada punto: su posición horizontal (x), su posición vertical (y) y el tamaño de su burbuja (tamaño). En JeffCrunch, seleccione las celdas con los valores x en la primera columna y, a continuación, para cada serie, una columna de valores y y una columna de tamaños, de modo que las columnas después de la primera vayan en pares. Una última columna sobrante es una serie cuyas burbujas tienen todas el mismo tamaño (lo mismo, girado, funciona con filas). Si solo hay dos columnas, todas las burbujas tienen el mismo tamaño. Una sola columna o una sola fila no se admite y se muestra un mensaje; en ese caso no se crea ningún gráfico. En Write, Deck y Pub, **Editar datos** muestra primero los números x y, después, uno al lado de otro, los números y de cada serie y sus tamaños. La burbuja más grande ocupa aproximadamente una cuarta parte de la altura del área de trazado del gráfico, y el resto de burbujas se dibujan de modo que su área, y no su anchura, sea proporcional a su tamaño. Una burbuja de tamaño 0, sin tamaño o con un tamaño que no es un número no se dibuja, tampoco una de tamaño negativo, salvo que muestre las burbujas negativas. Una burbuja negativa que se muestra es blanca, con un contorno negro fino, y tiene el tamaño que tendría sin el signo menos. Los ejes se amplían lo necesario para que ninguna burbuja quede cortada, salvo que los fije; en ese caso, las burbujas se cortan en el borde del área de trazado. El **efecto 3D** sombrea cada burbuja como una esfera; las burbujas siguen siendo círculos planos. Para cambiar cómo se dibujan las burbujas, haga clic en el botón **Elementos del gráfico** (+) y elija **Burbujas**: **Escala de tamaño de burbuja** fija el tamaño de la burbuja más grande, de 0 a 300 por ciento (100 es el tamaño habitual; las burbujas crecen más despacio que el número); **Mostrar burbujas negativas** dibuja las burbujas de tamaño negativo; y **El tamaño es el área** o **El tamaño es el ancho** indica qué significa el tamaño. **Intercambiar filas y columnas** no se ofrece para un gráfico de burbujas, porque sus números x, sus números y y sus tamaños no son del mismo tipo. Si cambia un gráfico a burbujas, sus puntos se colocan según sus números de categoría (o 1, 2, 3 si son palabras) y reciben un único tamaño; al volver al tipo anterior, se conservan los tamaños. Los gráficos de burbujas se dibujan a partir de una parte de sus burbujas cuando hay más de las que puede mostrar una imagen; siempre se conservan las más grandes.

Un gráfico **apilado** coloca las series una encima de otra. Un gráfico **apilado al 100 %** hace que cada pila tenga la misma altura, para que vea proporciones. Un gráfico de **dispersión** coloca cada punto donde indican sus dos números.

El gráfico aparece con números de ejemplo, alineado con el texto, como una letra capital grande. Se abre la pestaña **Formato de gráfico**.

## Traer un gráfico desde un fichero

Coloque el cursor donde debe ir el gráfico, haga clic en **Insertar > Gráfico > Desde fichero** y elija una presentación (.pptx), un documento (.docx) o un libro (.xlsx). Si el fichero contiene un gráfico, se inserta. Si contiene más, aparece una lista que indica dónde está cada uno (la diapositiva, la hoja o el párrafo que lo precede); elija uno y haga clic en **Aceptar**. Se muestran como máximo los primeros 200 gráficos, y la lista indica cuando hay más.

- El gráfico se inserta alineado con el texto, como un único paso que se puede deshacer.
- Un gráfico de una presentación o de un documento viene con su libro. Cuando la cuadrícula puede contener sus números, **Editar datos** cambia las celdas, igual que con cualquier gráfico que tenga libro.
- Un gráfico de un libro viene con los números que muestra, no con las celdas del libro, y la barra de estado se lo indica. Cuando la cuadrícula puede contener esos números, **Editar datos** los cambia aquí, y nunca en el libro.
- El gráfico es una copia. No se conserva ningún vínculo con el fichero, y un cambio posterior en el fichero no llega al gráfico. Un libro que el gráfico nombra con un nombre de fichero o una dirección web nunca se abre: el gráfico conserva los números que muestra.
- Un documento conserva como máximo 300 libros de gráficos y 64 MB en total de todas sus partes. Un gráfico que supere ese límite viene con los números que muestra, y la barra de estado lo indica.
- Algunos gráficos se traen de solo lectura: el gráfico se muestra tal como está, sus números no se pueden cambiar aquí y la barra de estado indica el motivo. Los comandos para sus números aparecen atenuados, y sus información en pantalla lo explica.
- Un gráfico de un tipo que todavía no se puede dibujar aparece en la lista, pero al elegirlo no se inserta nada y se muestra un mensaje.

## Escribir sus propios números

Seleccione el gráfico y haga clic en **Formato de gráfico > Editar datos**. Se abre una tabla.

- La primera columna contiene las palabras que van debajo de los puntos (las **categorías**), como los meses.
- La primera fila contiene el nombre de cada **serie**, es decir, un conjunto de números, como un producto.
- Las demás celdas contienen los números.

Haga clic en **Agregar fila** o **Agregar columna** para añadir más, o en **Quitar última fila** o **Quitar última columna** para quitar. Haga clic en **Aceptar**. Si una celda no contiene un número, el gráfico no se cambia y la barra de estado le indica en qué fila está el problema. Un gráfico puede tener hasta 200 categorías y 24 series.

En un gráfico de dispersión, la primera columna contiene los números que colocan los puntos de izquierda a derecha.

Un gráfico que crea aquí también conserva dentro del fichero un pequeño libro (un fichero de hoja de cálculo) con las mismas palabras y números, para que otro programa pueda abrir los datos del gráfico. Las palabras de un gráfico admiten como máximo 256 caracteres, y un salto de línea u otro carácter de control se convierte en un espacio. Una serie sin nombre se llama **Series1**, **Series2**, etc. Cuando el documento ya contiene el máximo de libros que admite, la barra de estado indica que el gráfico no pudo conservar su libro, y el gráfico conserva sus números dentro de sí mismo.

## Gráficos guardados por otro programa

Algunos gráficos guardados por otros programas conservan sus números en un pequeño **libro** (un fichero de hoja de cálculo) almacenado dentro del fichero. Seleccione un gráfico de este tipo y haga clic en **Formato de gráfico > Editar datos**. La tabla muestra las celdas de ese libro que lee el gráfico. Cambie un número, un nombre debajo de un punto o el nombre de una serie, y haga clic en **Aceptar**. El cambio se aplica al libro y al gráfico a la vez, como un único paso que se puede deshacer, de modo que otros programas también muestran los nuevos números.

No puede agregar ni quitar filas o columnas de un gráfico de este tipo, y **Datos del gráfico** e **Intercambiar filas y columnas** aparecen atenuados, porque el gráfico está ligado a esas celdas. Lo mismo ocurre cuando el gráfico lee celdas de otro fichero, en un rango que no es una sola columna ni una sola fila, o en celdas que contienen una fórmula, una fecha o palabras donde debería haber un número. El comando aparece atenuado, y su información en pantalla indica el motivo.

## Cambiar su aspecto

Estos comandos están en la pestaña **Formato de gráfico**. Cada uno es un único paso que se puede deshacer, y el gráfico conserva sus colores y el resto de su aspecto.

- **Cambiar tipo de gráfico** convierte el gráfico en otro tipo con los mismos números. Para cambiar a un tipo bursátil, las series del gráfico deben estar en el orden que pide ese tipo; si no lo están, se indica el orden necesario y el gráfico no cambia.
- **Título del gráfico** muestra u oculta el título. **Editar título del gráfico** cambia sus palabras.
- **Leyenda** es la clave que indica qué color corresponde a cada serie. Colóquela a la derecha, arriba, a la izquierda o abajo, o quítela.
- **Ejes** muestra u oculta la línea de palabras debajo del gráfico (las **categorías**) y la línea de números junto a ella (los **valores**), y establece un título para cada una. Un gráfico circular no tiene ejes.
- **Líneas de cuadrícula** dibuja líneas tenues a través del gráfico para ayudar a seguir los números. Las líneas **principales** se sitúan en los números principales del lateral, y las **secundarias**, entre ellas.
- **Estilos de gráfico** elige uno de ocho estilos generales.
- **Etiquetas de datos** escribe cada número sobre su columna, punto o porción.
- **Ajustar texto**, **Texto alternativo**, y **Alto** y **Ancho** funcionan igual que con las imágenes. Consulte [Agregar y cambiar imágenes](pictures).

## La pestaña Gráfico

Seleccione un gráfico y se abre la pestaña **Gráfico** junto a la pestaña **Formato de gráfico**. Todo lo que hay en ella cambia el gráfico en un paso que se puede deshacer.

- **Partes del gráfico** agrega, quita o coloca una parte del gráfico: **Ejes**, **Títulos de eje**, **Título del gráfico**, **Etiquetas de datos** (qué contienen, dónde se colocan y el separador entre ellas), **Líneas de cuadrícula**, **Leyenda**, **Barras de error** (barras cortas que muestran cuánto puede desviarse un número), **Líneas** (líneas de caída, líneas de máximos y mínimos, y barras de subida y bajada) y **Tabla de datos** (una cuadrícula con los números debajo del gráfico, con una columna para cada categoría; su lista activa y desactiva la tabla, y establece las líneas entre filas, las líneas entre columnas, el contorno y las claves de leyenda, que muestran el color de cada serie junto a su nombre; se ofrece para gráficos de columnas, de líneas y de áreas), y **Línea de tendencia** (una línea que muestra hacia dónde se dirigen los números, con su ecuación si lo desea).
- **Diseños** establece varias partes a la vez, como el título, la leyenda, las etiquetas y las líneas de cuadrícula.
- **Colores** asigna a las series un nuevo conjunto de colores. **Estilos** da al gráfico completo un aspecto, como sencillo, limpio, oscuro o suave.
- **Intercambiar filas y columnas** cambia la disposición de los números: las series pasan a ser las palabras debajo de los puntos, y esas palabras pasan a ser las series.
- **Datos del gráfico** muestra la lista de series. Marque las que desea dibujar, cambie sus nombres y muévalas hacia arriba o hacia abajo.
- **Editar datos** abre la tabla de números.
- **Tipo de gráfico** muestra una imagen de cada tipo. Elija un tipo para todo el gráfico, o un tipo para cada serie, como columnas con una línea encima.
- **Formato de elemento de gráfico** establece el relleno y la línea de la página del gráfico, del área de trazado (el recuadro donde están las marcas) o de una serie. En el caso de una línea, también indica si es suave y qué marca aparece en cada punto.
- **Selección actual** enumera las partes del gráfico: el área del gráfico, el área de trazado y cada serie. Elija una y **Dar formato a la selección** abre la ventana de formato en esa parte. **Restablecer para coincidir con el estilo** elimina lo que se haya definido en la parte elegida y le devuelve lo que le asigna el estilo del gráfico. En el caso del área del gráfico, eso incluye su relleno, su línea y el color del texto que haya aplicado un estilo (el texto claro del estilo oscuro vuelve al color de texto del tema). En el caso del área de trazado, son su relleno y su línea. En el caso de una serie, son su color (el que le asigna la opción Colores o el estilo del gráfico), su contorno, sus marcas tal como las tiene ese tipo de gráfico y los colores de sus puntos; una línea suave se mantiene si el tipo de gráfico es suave. No cambia títulos, leyenda, etiquetas, ejes, líneas de cuadrícula ni datos, y no hace nada con una parte que ya coincide. Es un paso de Deshacer.
- **Dar formato al eje horizontal** y **Dar formato al eje vertical** establecen los números más bajo y más alto, el tamaño de cada intervalo, el orden, el punto donde el otro eje lo corta, el aspecto de los números y las marcas de graduación.

## Los botones junto a un gráfico

Tres pequeños botones aparecen a la derecha de un gráfico seleccionado.

- **Elementos del gráfico** (el signo más) abre el mismo menú que **Partes del gráfico**.
- **Colores y estilos del gráfico** (el pincel) enumera los conjuntos de colores y los estilos.
- **Filtros de gráfico** (el embudo) enumera las series. Desmarque una serie para dejarla fuera de la imagen. El fichero sigue conservándola, así que vuelve a aparecer al volver a marcarla. Un gráfico siempre mantiene visible al menos una serie.

## Guardar un gráfico en un fichero OpenDocument

Si guarda el documento como texto **OpenDocument** (`.odt`), cada gráfico se guarda como un objeto propio y se abre de nuevo como un gráfico que puede modificar. Se conservan el tipo, los números, el título, la leyenda, las etiquetas, los colores, los ejes, las líneas de cuadrícula, hasta cuatro líneas de tendencia por cada serie y las barras de error. Algunas partes no encajan en ese formato, como la tabla de datos, las líneas de caída, las líneas de máximos y mínimos, las barras de subida y bajada, y las barras de error cuyos importes escribió usted. JeffWrite muestra la lista de lo que se omitió al guardar.

## Gráficos en otros documentos

JeffWrite muestra los gráficos que contiene un documento y los conserva tal como estaban. Puede cambiar el tipo, el título, la leyenda y las etiquetas de un gráfico que sabe escribir completo. Si un gráfico tiene partes que JeffWrite no cambia, como efectos especiales, lo indica y deja el gráfico sin modificar. Si un gráfico lee sus números de una hoja de cálculo que se guarda con él, puede cambiar todo excepto los números.
