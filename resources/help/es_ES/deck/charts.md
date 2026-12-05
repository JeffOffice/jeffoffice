# Gráficos

<!-- keywords: gráfico, gráficos, grafico, diagrama, gráfico de columnas, gráfico de barras, gráfico de líneas, gráfico circular, gráfico de anillo, gráfico de áreas, gráfico de dispersión, insertar gráfico, gráfico desde archivo, traer un gráfico, datos del gráfico, editar datos, título del gráfico, leyenda, etiquetas de datos, tipo de gráfico, formato de gráfico, ejes, título del eje, líneas de cuadrícula, estilo de gráfico, elementos del gráfico, diseños, colores, aspectos, intercambiar filas y columnas, tipo de gráfico, formato del eje, barras de error, línea de tendencia, filtros del gráfico, elementos, gráfico desde fichero -->

Un **gráfico** convierte los números en una imagen, como columnas, una línea o porciones de una tarta. Este tema explica cómo insertar un gráfico en una diapositiva, cómo escribir sus números y cómo cambiar su aspecto.

## Insertar un gráfico en una diapositiva

1. Vaya a la diapositiva donde debe ir el gráfico.
2. Haga clic en **Insertar > Gráfico** y elija un tipo: columnas, columnas apiladas, columnas apiladas al 100 %, barras, barras apiladas, líneas, líneas con marcadores, circular, anillo, áreas, áreas apiladas, dispersión, radar, radar con marcadores, radar relleno, máximo-mínimo-cierre, apertura-máximo-mínimo-cierre, volumen-máximo-mínimo-cierre, volumen-apertura-máximo-mínimo-cierre, burbuja o burbuja con efecto 3D.

Un gráfico de **cotizaciones** muestra precios: una línea para cada categoría desde su precio más alto hasta el más bajo, con un pequeño punto para el cierre o, si hay apertura, una barra entre la apertura y el cierre (clara si sube y oscura si baja). El gráfico se crea con sus columnas tal como están, de izquierda a derecha, y nada comprueba que los números correspondan a su posición; por eso, colóquelos en este orden: máximo, mínimo y cierre; apertura, máximo, mínimo y cierre; volumen, máximo, mínimo y cierre; o volumen, apertura, máximo, mínimo y cierre. Si las columnas están en otro orden, el gráfico se dibuja igualmente, pero las marcas significan otra cosa (el punto del cierre va en la tercera columna de precios, y la caja va desde la primera columna de precios hasta la última). Con volumen, el volumen se lee en el eje izquierdo en columnas y los precios se leen en un segundo eje, a la derecha. Si el número de columnas no corresponde al tipo, JeffOffice indica cuántas necesita y no crea ningún gráfico.

Un gráfico de **burbujas** muestra tres números para cada punto: su posición horizontal (x), su posición vertical (y) y el tamaño de su burbuja (tamaño). En JeffCrunch, seleccione las celdas con los valores de x en la primera columna y, después, para cada serie, una columna de valores de y y una columna de tamaños, de modo que las columnas posteriores a la primera vayan por parejas; una última columna sobrante es una serie cuyas burbujas tienen todas el mismo tamaño (lo mismo, girado, vale para filas). Con solo dos columnas, todas las burbujas tienen el mismo tamaño. Una única columna o fila se rechaza con un mensaje y no se crea ningún gráfico. En Write, Deck y Pub, **Editar datos** muestra primero los números de x y después, uno al lado de otro, los números de y de cada serie y sus tamaños. La burbuja más grande ocupa aproximadamente una cuarta parte de la altura del área de trazado del gráfico, y cada una de las demás se dibuja de forma que su **superficie**, y no su anchura, sea proporcional a su tamaño. No se dibuja una burbuja de tamaño 0, sin tamaño o cuyo tamaño no sea un número; tampoco una negativa, salvo que muestre las burbujas negativas. Una burbuja negativa que se muestra es blanca, con un contorno negro fino, y tiene el tamaño de su valor sin el signo menos. Los ejes se amplían lo suficiente para que ninguna burbuja quede cortada, salvo que los fije; en ese caso, las burbujas se cortan en el borde del área de trazado. El **efecto 3D** sombrea cada burbuja como una esfera; las burbujas siguen siendo círculos planos. Para cambiar cómo se dibujan las burbujas, haga clic en el botón **Elementos del gráfico** (+) y elija **Burbujas**: **Escala de tamaño de burbuja** define el tamaño de la burbuja más grande, de 0 a 300 % (100 es el tamaño habitual, y las burbujas crecen más despacio que el número); **Mostrar burbujas negativas** dibuja las burbujas de tamaño negativo, y **El tamaño es el área** o **El tamaño es el ancho** indica qué representa el tamaño. **Intercambiar filas y columnas** no se ofrece para un gráfico de burbujas, porque sus números de x, de y y sus tamaños no son del mismo tipo. Al cambiar un gráfico a burbujas, sus puntos se colocan según sus números de categoría (o 1, 2, 3 si son palabras) y reciben un único tamaño; al volver al tipo anterior, se conservan los tamaños. Los gráficos de burbujas se dibujan con una parte de sus burbujas cuando hay más de las que cabe en una imagen, y siempre se conservan las más grandes.

Un gráfico **apilado** superpone las series unas sobre otras. Un gráfico **apilado al 100 %** hace que cada pila tenga la misma altura, para que vea las proporciones. Un gráfico de **dispersión** coloca cada punto donde indican sus dos números.

El gráfico aparece con números de ejemplo, en el centro de la diapositiva, y se abre la pestaña **Formato de gráfico**. Un gráfico es un objeto como una imagen o una forma: arrástrelo para moverlo, arrastre un controlador para cambiar su tamaño (el gráfico se vuelve a dibujar para ajustarse, de modo que sus textos mantienen la forma correcta) y gírelo con **Girar** en el grupo **Dibujo** de la pestaña **Inicio**.

## Traer un gráfico desde un fichero

Haga clic en **Insertar > Gráfico > Desde fichero** y elija una presentación (.pptx), un documento (.docx) o un libro de cálculo (.xlsx). Si el fichero contiene un solo gráfico, este se inserta. Si contiene más, aparece una lista que indica dónde está cada uno (la diapositiva, la hoja o el párrafo al que sigue); elija uno y haga clic en **Aceptar**. Se muestran como máximo los primeros 200 gráficos, y la lista indica si hay más.

- El gráfico se inserta en el centro de la diapositiva como un solo paso que puede deshacer.
- Un gráfico de una presentación o de un documento viene con su libro. Cuando la cuadrícula puede contener sus números, **Editar datos** modifica las celdas, igual que con cualquier gráfico que tenga libro.
- Un gráfico de un libro de cálculo viene con los números que muestra, no con las celdas del libro, y la barra de estado lo indica. Cuando la cuadrícula puede contener esos números, **Editar datos** los modifica aquí, y nunca el libro.
- El gráfico es una copia. No se conserva ningún vínculo con el fichero, y los cambios posteriores en el fichero no llegan a él. Un libro que el gráfico nombra por un nombre de fichero o una dirección web nunca se abre: el gráfico conserva los números que muestra, y la barra de estado indica que no pudo conservar su libro.
- Algunos gráficos se abren en modo de solo lectura: el gráfico se muestra tal cual, sus números no se pueden cambiar aquí, y la barra de estado indica el motivo (por ejemplo, el gráfico tiene partes que se conservan tal como están, o lee celdas que la cuadrícula no puede seguir). Los comandos para sus números aparecen atenuados, y sus información en pantalla lo explica.
- Un gráfico de un tipo que todavía no se puede dibujar aparece en la lista, pero al elegirlo no se inserta nada y se muestra un mensaje.

## Escribir sus propios números

Seleccione el gráfico y haga clic en **Formato de gráfico > Editar datos**. Se abre una tabla.

- La primera columna contiene las palabras bajo los puntos (las **categorías**), como los meses.
- La primera fila contiene el nombre de cada **serie**, que es un conjunto de números, como un producto.
- Las demás celdas contienen los números.

Haga clic en **Agregar fila** o **Agregar columna** para añadir más, o en **Quitar última fila** o **Quitar última columna** para quitar. Haga clic en **Aceptar**. Si una celda no contiene un número, el gráfico no se modifica, y la barra de estado indica en qué fila está el problema. Un gráfico puede tener hasta 200 categorías y 24 series.

En un gráfico de dispersión, la primera columna contiene los números que colocan los puntos de izquierda a derecha.

## Gráficos con libro: se admiten fórmulas

Un gráfico que tiene un libro detrás (uno creado aquí, o uno que llegó con su libro) abre ese libro como una hoja cuando hace clic en **Editar datos** en la pestaña **Gráfico** o en la pestaña **Formato de gráfico**. Escriba en cualquier celda, use la barra de fórmulas encima de las celdas y utilice las pestañas si el libro tiene más de una hoja. Un número que lee el gráfico puede ser una fórmula, como `=SUMA(B2:B5)`, o una referencia a una celda de otra hoja del mismo libro. Haga clic en **Listo** y el gráfico mostrará el contenido actual de las celdas. El libro, con sus fórmulas, y los números del gráfico se guardan juntos como un solo paso que puede deshacer. **Cancelar** o **Esc** no cambian nada.

La hoja nunca abre otro fichero ni descarga nada de la web. Un libro muy grande no se abre como hoja. Si agrega una fila o una columna encima de las celdas que lee el gráfico o dentro de ellas, el gráfico las sigue. Si agrega, quita, cambia el nombre o mueve una hoja, o quita las celdas que lee el gráfico, la hoja lo indica y **Listo** espera hasta que lo deshaga.

Las celdas que lee el gráfico aparecen marcadas en color, y una línea sobre las celdas las identifica. Para agregar una serie a un gráfico creado aquí, rellene la columna situada justo a la derecha de la última serie, con su nombre arriba y un número debajo. Para agregar un punto, rellene la fila justo debajo del último. Elija **Listo** y el gráfico lo incorpora. Para quitar la última serie o el último punto, vacíe su columna o su fila. Un hueco, es decir, una columna o fila vacía entre medias, no se incorpora, y una celda en blanco, o un error como #DIV/0!, es un hueco en el gráfico.

**Seleccionar datos** e **Intercambiar filas y columnas** siguen disponibles para un gráfico creado aquí mientras sus celdas estén juntas de esta forma. Vuelven a crear el libro a partir de los números que contiene el gráfico, de modo que una fórmula pasa a ser su resultado (Deshacer la devuelve). Si separa las celdas, por ejemplo al colocar una columna entre dos series, **Listo** lo indica antes y le permite volver atrás. Una serie que ocultó con el filtro del gráfico sigue oculta al editar los datos, y la hoja muestra todas sus celdas.

## Gráficos guardados por otro programa

Algunos gráficos guardados por otros programas conservan sus números en un pequeño **libro** (un fichero de hoja de cálculo) almacenado dentro de su fichero. Seleccione uno de estos gráficos y haga clic en **Formato de gráfico > Editar datos**. La tabla muestra las celdas de ese libro que lee el gráfico. Cambie un número, un nombre bajo un punto o el nombre de una serie, y haga clic en **Aceptar**. El cambio se aplica al libro y al gráfico a la vez, como un solo paso que puede deshacer, de modo que otros programas también muestran los nuevos números.

No puede agregar ni quitar filas o columnas de estos gráficos, y **Datos del gráfico** e **Intercambiar filas y columnas** aparecen atenuados, porque el gráfico está ligado a esas celdas. Lo mismo ocurre cuando el gráfico lee celdas de otro fichero, en un bloque que no es una sola columna ni una sola fila, o en celdas que contienen una fórmula, una fecha o palabras donde debería haber un número. El comando aparece atenuado, y su información en pantalla indica el motivo.

## Cambiar su aspecto

Estos comandos están en la pestaña **Formato de gráfico**. Cada uno es un solo paso que puede deshacer, y el gráfico conserva sus colores y el resto de su aspecto.

- **Cambiar tipo de gráfico** convierte el gráfico en otro tipo con los mismos números. Para cambiar a un tipo de cotizaciones, las series deben estar en el orden que exige ese tipo; si no lo están, se le indica el orden y el gráfico no cambia.
- **Título del gráfico** muestra u oculta el título. **Editar título del gráfico** cambia su texto.
- **Leyenda** es la clave que indica qué color corresponde a cada serie. Colóquela a la derecha, arriba, a la izquierda o abajo, o quítela.
- **Ejes** muestra u oculta la línea de palabras bajo el gráfico (las **categorías**) y la línea de números junto a ella (los **valores**), y establece un título para cada una. Un gráfico circular no tiene ejes.
- **Líneas de cuadrícula** dibuja líneas tenues a través del gráfico para ayudarle a seguir los números. Las líneas **principales** se sitúan en los números principales del lateral, y las **secundarias** entre ellas.
- **Estilos de gráfico** elige uno de ocho estilos generales.
- **Etiquetas de datos** escribe cada número sobre su columna, punto o porción.

## La pestaña Gráfico

Seleccione un gráfico y se abre la pestaña **Gráfico** junto a la pestaña **Formato de gráfico**. Todo lo que hay en ella cambia el gráfico en un paso que puede deshacer.

- **Elementos de gráfico** agrega, quita o coloca una parte del gráfico: **Ejes**, **Títulos de ejes**, **Título del gráfico**, **Etiquetas de datos** (qué muestran, dónde van y el separador entre ellas), **Líneas de cuadrícula**, **Leyenda**, **Barras de error** (barras cortas que muestran cuánto puede variar un número), **Líneas** (líneas de caída, líneas de máximos y mínimos, y barras de subida y bajada), **Tabla de datos** (una cuadrícula con los números bajo el gráfico, con una columna para cada categoría; su lista activa y desactiva la tabla, y define las líneas entre filas, las líneas entre columnas, el contorno y las claves de leyenda, que muestran el color de cada serie junto a su nombre; se ofrece para gráficos de columnas, de líneas y de áreas) y **Línea de tendencia** (una línea que muestra hacia dónde se dirigen los números, con su ecuación si lo desea).
- **Diseños** establece varias partes a la vez, como el título, la leyenda, las etiquetas y las líneas de cuadrícula.
- **Colores** asigna a las series un nuevo conjunto de colores. **Aspectos** da al gráfico completo un aspecto, como sencillo, limpio, oscuro o suave.
- **Intercambiar filas y columnas** da la vuelta a los números: las series pasan a ser las palabras bajo los puntos, y esas palabras pasan a ser las series.
- **Datos del gráfico** muestra la lista de series. Marque las que se deben dibujar, cambie sus nombres y muévalas hacia arriba o hacia abajo.
- **Editar datos** abre la tabla de números.
- **Tipo de gráfico** muestra una imagen de cada tipo. Elija un tipo para todo el gráfico, o un tipo para cada serie, como columnas con una línea encima.
- **Dar formato a la parte del gráfico** define el relleno y la línea de la página del gráfico, del área de trazado (el recuadro en el que se sitúan las marcas) o de una serie. En una línea, además, indica si es suave y qué marca aparece en cada punto.
- **Selección actual** muestra las partes del gráfico: el área del gráfico, el área de trazado y cada serie. Elija una, y **Dar formato a la selección** abre la ventana de formato en esa parte. **Restablecer para coincidir con el estilo** elimina lo que se definió en la parte elegida y devuelve lo que le asigna el estilo del gráfico. En el área del gráfico, eso significa su relleno, su línea y el color del texto que establezca un aspecto (el texto claro del aspecto oscuro vuelve al color de texto del tema). En el área de trazado, son su relleno y su línea. En una serie, es su color (el que le asigna la opción Colores o el estilo del gráfico), su contorno, sus marcas tal como las tiene ese tipo de gráfico, y los colores de sus puntos; una línea suave se conserva si el tipo de gráfico es suave. No cambia los títulos, la leyenda, las etiquetas, los ejes, las líneas de cuadrícula ni los datos, y no hace nada con una parte que ya coincide. Es un paso de Deshacer.
- **Dar formato al eje horizontal** y **Dar formato al eje vertical** definen los números menor y mayor, el tamaño de cada paso, el orden, el punto donde el otro eje lo corta, el aspecto de los números y las marcas de graduación.

## Los botones junto a un gráfico

Tres pequeños botones aparecen a la derecha de un gráfico seleccionado.

- **Elementos del gráfico** (el signo más) abre el mismo menú que **Elementos de gráfico**.
- **Estilos y colores del gráfico** (el pincel) muestra los conjuntos de colores y los aspectos.
- **Filtros del gráfico** (el embudo) muestra las series. Desmarque una serie para dejarla fuera de la imagen. El fichero sigue conteniéndola, así que vuelve a aparecer si la marca de nuevo. Un gráfico siempre mantiene visible al menos una serie.

## Gráficos en otras presentaciones

Un gráfico de un fichero **.pptx** se abre como un gráfico que puede modificar, cuando contiene sus números dentro del propio gráfico. Si un gráfico lee sus números de una hoja de cálculo guardada con él, puede cambiar todo excepto los números. Un gráfico con partes que JeffDeck no modifica, como efectos especiales, se conserva tal como está.

## Guardar, imprimir y PDF

- Un fichero **.pptx** conserva el gráfico como gráfico, de modo que se abre como gráfico aquí y en otros programas.
- Un fichero **.odp** no tiene un lugar para un gráfico que se abra como gráfico aquí. JeffDeck guarda el gráfico como imagen, y el mensaje que aparece tras guardar lo indica.
- El **PDF** y la impresión dibujan el gráfico como líneas, formas y texto real, no como imagen, de modo que se ve nítido a cualquier tamaño.
