# Gráficos

<!-- keywords: gráfico, gráficos, diagrama, gráfico de columnas, gráfico de barras, gráfico de líneas, gráfico circular, anillo, área, dispersión, insertar gráfico, datos del gráfico, editar datos, título del gráfico, leyenda, etiquetas de datos, tipo de gráfico, formato de gráfico, ejes, título del eje, líneas de cuadrícula, estilo de gráfico, elementos del gráfico, diseños, colores, aspectos, intercambiar filas y columnas, formato del eje, barras de error, línea de tendencia, filtros del gráfico, elementos de gráfico -->

Un **gráfico** convierte los números en una imagen, como columnas, una línea o porciones de un círculo. Este tema explica cómo insertar un gráfico en un documento, cómo escribir sus números y cómo cambiar su aspecto.

## Insertar un gráfico

1. Coloque el cursor donde debe ir el gráfico.
2. Haga clic en **Insertar > Gráfico** y elija un tipo: columna, columna apilada, columna 100 % apilada, barra, barra apilada, línea, línea con marcadores, circular, anillo, área, área apilada, dispersión, radar, radar con marcadores, radar relleno, máximo-mínimo-cierre, apertura-máximo-mínimo-cierre, volumen-máximo-mínimo-cierre, volumen-apertura-máximo-mínimo-cierre, burbuja o burbuja con efecto 3D.

Un gráfico de **bolsa** muestra precios: una línea para cada categoría desde su precio más alto hasta el más bajo, con un punto pequeño para el cierre o, si hay apertura, una barra entre la apertura y el cierre (clara si sube y oscura si baja). El gráfico se crea con sus columnas tal como están, de izquierda a derecha, y no se comprueba que los números correspondan a cada posición; por eso colóquelos en este orden: máximo, mínimo y cierre; apertura, máximo, mínimo y cierre; volumen, máximo, mínimo y cierre; o volumen, apertura, máximo, mínimo y cierre. Si las columnas están en otro orden, el gráfico se dibuja igualmente, pero las marcas significan otra cosa (el punto de cierre se coloca en la tercera columna de precios, y la caja va de la primera columna de precios a la última). Con volumen, el volumen se lee en el eje izquierdo y los precios en un segundo eje, a la derecha. Si el número de columnas no corresponde al tipo, JeffOffice indica cuántas necesita y no crea ningún gráfico.

Un gráfico de **burbujas** muestra tres números por cada punto: su posición horizontal (x), su posición vertical (y) y el tamaño de su burbuja. En JeffCrunch, seleccione las celdas con los valores x de la primera columna y, después, para cada serie, una columna de valores y y una columna de tamaños, de modo que las columnas posteriores a la primera vayan por pares; una última columna sobrante es una serie cuyas burbujas tienen todas el mismo tamaño (lo mismo, girado, funciona con filas). Con solo dos columnas, todas las burbujas tienen el mismo tamaño. Una sola columna o fila se rechaza con un mensaje y no se crea ningún gráfico. En Write, Deck y Pub, **Editar datos** muestra primero los números x y, a continuación, uno al lado de otro, los números y de cada serie y sus tamaños. La burbuja más grande ocupa aproximadamente un cuarto de la altura del área de trazado del gráfico, y cada una de las demás se dibuja de forma que su área, y no su anchura, sea proporcional a su tamaño. Una burbuja de tamaño 0, sin tamaño o cuyo tamaño no es un número no se dibuja, y tampoco una negativa, salvo que muestre las burbujas negativas; una burbuja negativa que se muestra es blanca, con un contorno negro fino, y tiene el tamaño que tendría sin el signo menos. Los ejes se amplían para que ninguna burbuja quede cortada, salvo que los fije; en ese caso, las burbujas se cortan en el borde del área de trazado. El **efecto 3D** sombrea cada burbuja como una esfera; las burbujas siguen siendo círculos planos. Para cambiar cómo se dibujan las burbujas, haga clic en el botón **Elementos del gráfico** (+) y elija **Burbujas**: **Escala de tamaño de burbuja** define el tamaño de la burbuja mayor, de 0 a 300 % (100 es el tamaño habitual, y las burbujas crecen más despacio que el número); **Mostrar burbujas negativas** dibuja las burbujas de tamaño negativo, y **El tamaño es el área** o **El tamaño es el ancho** indica qué significa el tamaño. **Intercambiar filas y columnas** no se ofrece para un gráfico de burbujas, porque sus números x, números y y tamaños no son del mismo tipo. Al cambiar un gráfico a burbujas, sus puntos se colocan según sus números de categoría (o 1, 2, 3 si son palabras) y reciben un único tamaño; al volver al tipo anterior, se conservan los tamaños. Los gráficos de burbujas se dibujan con una parte de sus burbujas cuando hay más de las que puede mostrar una imagen, y siempre se conservan las más grandes.

Un gráfico **apilado** superpone las series. Un gráfico **100 % apilado** hace que cada pila tenga la misma altura, para ver proporciones. Un gráfico de **dispersión** coloca cada punto donde indican sus dos números.

El gráfico aparece con números de ejemplo, alineado con el texto, como una letra capital grande. Se abre la pestaña **Formato de gráfico**.

## Traer un gráfico desde un archivo

Coloque el cursor donde debe ir el gráfico, haga clic en **Insertar > Gráfico > Desde archivo** y elija una presentación (.pptx), un documento (.docx) o un libro (.xlsx). Si el archivo contiene un solo gráfico, se inserta. Si contiene varios, aparece una lista que indica dónde está cada uno (la diapositiva, la hoja o el párrafo que lo precede); elija uno y haga clic en **Aceptar**. Se muestran como máximo los primeros 200 gráficos, y la lista indica cuando hay más.

- El gráfico se inserta alineado con el texto, como un único paso que puede deshacer.
- Un gráfico de una presentación o de un documento llega con su libro. Cuando la cuadrícula puede contener sus números, **Editar datos** cambia las celdas, igual que con cualquier gráfico que tenga libro.
- Un gráfico de un libro llega con los números que muestra, no con las celdas del libro, y la barra de estado se lo indica. Cuando la cuadrícula puede contener esos números, **Editar datos** los cambia aquí, y nunca el libro.
- El gráfico es una copia. No se conserva ningún vínculo con el archivo, y un cambio posterior en el archivo no llega al gráfico. Un libro que el gráfico nombra con un nombre de archivo o una dirección web nunca se abre: el gráfico conserva los números que muestra.
- Un documento conserva como máximo 300 libros de gráficos y 64 MB en total de sus partes. Un gráfico que supere ese límite llega con los números que muestra, y la barra de estado lo indica.
- Algunos gráficos llegan en solo lectura: el gráfico se muestra tal como es, sus números no se pueden cambiar aquí, y la barra de estado indica el motivo. Los comandos para sus números aparecen atenuados, y sus información en pantalla dice lo mismo.
- Un gráfico de un tipo que todavía no se puede dibujar aparece en la lista, pero al elegirlo no se inserta nada y un mensaje lo indica.

## Escribir sus propios números

Seleccione el gráfico y haga clic en **Formato de gráfico > Editar datos**. Se abre una tabla.

- La primera columna contiene las palabras bajo los puntos (las **categorías**), como los meses.
- La primera fila contiene el nombre de cada **serie**, que es un conjunto de números, como un producto.
- Las demás celdas contienen los números.

Haga clic en **Agregar fila** o **Agregar columna** para añadir más, o en **Quitar última fila** o **Quitar última columna** para quitar. Haga clic en **Aceptar**. Si una celda no es un número, el gráfico no cambia y la barra de estado indica en qué fila está el problema. Un gráfico puede tener hasta 200 categorías y 24 series.

En un gráfico de dispersión, la primera columna contiene los números que colocan los puntos de izquierda a derecha.

Un gráfico creado aquí también guarda dentro de su archivo un pequeño libro (un archivo de hoja de cálculo) con las mismas palabras y números, para que otro programa pueda abrir los datos del gráfico. Las palabras de un gráfico admiten como máximo 256 caracteres, y un salto de línea u otro carácter de control se convierte en un espacio. Cuando elija **Listo** en la hoja de datos de un gráfico y un nombre o una palabra que lee el gráfico es más largo que eso o tiene un salto de línea, una nota lo indica y explica que el gráfico lo mostrará en una sola línea; las celdas conservan lo que escribió, y si vuelve a elegir **Listo**, el proceso continúa. Una serie sin nombre se llama **Serie1**, **Serie2**, y así sucesivamente. Cuando el documento ya contiene el máximo de libros que conserva, la barra de estado indica que el gráfico no pudo guardar su libro, y el gráfico conserva sus números dentro de sí mismo.

Con **Control de cambios** activado, un gráfico que inserte con **Insertar > Gráfico** o **Desde archivo** es un cambio insertado, como una imagen que pega: aparece una barra en el margen, **Rechazar** quita el gráfico y **Aceptar** lo conserva. Si tenía texto seleccionado, ese texto aparece como un cambio eliminado junto al gráfico, y cada uno se acepta o se rechaza por separado.

## Gráficos con un libro: fórmulas permitidas

Un gráfico que tiene un libro detrás (creado aquí o llegado con su libro) abre ese libro como una hoja cuando hace clic en **Editar datos** en la pestaña **Gráfico** o en la pestaña **Formato de gráfico**. Escriba en cualquier celda, use la barra de fórmulas sobre las celdas y use las pestañas si el libro tiene varias hojas. Un número que lee el gráfico puede ser una fórmula, como `=SUMA(B2:B5)`, o una referencia a una celda de otra hoja del mismo libro. Haga clic en **Listo** y el gráfico muestra lo que contienen ahora las celdas. El libro, con sus fórmulas, y los números del gráfico se guardan juntos como un único paso que puede deshacer. **Cancelar** o **Esc** no cambia nada.

La hoja nunca abre otro archivo ni obtiene nada de la web. Un libro muy grande no se abre como hoja. Si agrega una fila o una columna por encima o dentro de las celdas que lee el gráfico, el gráfico las sigue. Si agrega, quita, renombra o mueve una hoja, o quita las celdas que lee el gráfico, la hoja lo indica y **Listo** espera hasta que deshaga ese cambio.

Las celdas que lee el gráfico aparecen marcadas en color, y una línea sobre las celdas las nombra. Para añadir una serie a un gráfico creado aquí, rellene la columna situada justo a la derecha de la última serie, con su nombre arriba y un número debajo. Para añadir un punto, rellene la fila situada justo debajo de la última. Elija **Listo** y el gráfico lo incorpora. Para quitar la última serie o el último punto, vacíe su columna o su fila. Un hueco, es decir, una columna o fila vacía intermedia, no se incorpora, y una celda en blanco o un error como #DIV/0! es un hueco en el gráfico.

**Seleccionar datos** e **Intercambiar filas y columnas** siguen disponibles para un gráfico creado aquí mientras sus celdas estén juntas así. Vuelven a crear el libro a partir de los números que contiene el gráfico, de modo que una fórmula pasa a ser su resultado (Deshacer lo devuelve). Si separa las celdas, por ejemplo al poner una columna entre dos series, **Listo** lo indica primero y le permite volver atrás. Una serie que ocultó con el filtro del gráfico sigue oculta al editar los datos, y la hoja muestra todas sus celdas.

## Gráficos guardados por otro programa

Algunos gráficos guardados por otros programas conservan sus números en un pequeño **libro** (un archivo de hoja de cálculo) almacenado dentro de su archivo. Seleccione uno de estos gráficos y haga clic en **Formato de gráfico > Editar datos**. La tabla muestra las celdas de ese libro que el gráfico lee. Cambie un número, un nombre bajo un punto o el nombre de una serie, y haga clic en **Aceptar**. El cambio se guarda en el libro y en el gráfico a la vez, como un único paso que puede deshacer, de modo que otros programas también muestran los nuevos números.

No puede agregar ni quitar filas o columnas de un gráfico de este tipo, y **Datos del gráfico** e **Intercambiar filas y columnas** aparecen atenuados, porque el gráfico está ligado a esas celdas. Lo mismo ocurre cuando el gráfico lee celdas de otro archivo, en un bloque que no es una sola columna ni una sola fila, o en celdas que contienen una fórmula, una fecha o palabras donde debería haber un número. El comando aparece atenuado y su información en pantalla indica el motivo.

## Cambiar el aspecto

Estos comandos están en la pestaña **Formato de gráfico**. Cada uno es un único paso que puede deshacer, y el gráfico conserva sus colores y el resto de su aspecto.

- **Cambiar tipo de gráfico** convierte el gráfico en otro tipo con los mismos números. Para cambiar a un tipo de bolsa, las series del gráfico deben estar en el orden que ese tipo requiere; si no lo están, se indica el orden necesario y el gráfico no cambia.
- **Título del gráfico** muestra u oculta el título. **Editar título del gráfico** cambia su texto.
- **Leyenda** es la clave que indica qué color corresponde a cada serie. Colóquela a la derecha, arriba, a la izquierda o abajo, o quítela.
- **Ejes** muestra u oculta la línea de palabras bajo el gráfico (las **categorías**) y la línea de números junto a él (los **valores**), y define un título para cada una. Un gráfico circular no tiene ejes.
- **Líneas de cuadrícula** dibuja líneas tenues a través del gráfico para ayudar a seguir los números. Las líneas **principales** están en los números principales del lateral, y las **secundarias** se sitúan entre ellas.
- **Estilos de gráfico** elige uno de ocho estilos generales.
- **Etiquetas de datos** escribe cada número sobre su columna, punto o porción.
- **Ajustar texto**, **Texto alternativo**, y **Alto** y **Ancho** funcionan como en las imágenes. Consulte [Agregar y cambiar imágenes](pictures).

## La pestaña Gráfico

Seleccione un gráfico y se abre la pestaña **Gráfico** junto a la pestaña **Formato de gráfico**. Todo lo que hay en ella cambia el gráfico en un único paso que puede deshacer.

- **Elementos del gráfico** agrega, quita o coloca una parte del gráfico: **Ejes**, **Títulos de eje**, **Título del gráfico**, **Etiquetas de datos** (qué contienen, dónde van y la marca que hay entre ellas), **Líneas de cuadrícula**, **Leyenda**, **Barras de error** (barras cortas que muestran cuánto puede variar un número), **Líneas** (líneas de caída, líneas de máximos y mínimos, y barras de subida y bajada), **Tabla de datos** (una cuadrícula con los números bajo el gráfico, con una columna por categoría; su lista activa y desactiva la tabla, y define las líneas entre filas, las líneas entre columnas, el contorno y las claves de leyenda, que muestran junto al nombre el color de cada serie; se ofrece para gráficos de columnas, de líneas y de áreas) y **Línea de tendencia** (una línea que muestra hacia dónde se dirigen los números, con su ecuación si lo desea).
- **Diseños** define varias partes a la vez, como el título, la leyenda, las etiquetas y las líneas de cuadrícula.
- **Colores** asigna a las series un nuevo conjunto de colores. **Aspectos** da a todo el gráfico un aspecto, como sencillo, limpio, oscuro o suave.
- **Intercambiar filas y columnas** da la vuelta a los números: las series pasan a ser las palabras bajo los puntos, y esas palabras pasan a ser las series.
- **Datos del gráfico** muestra la lista de series. Marque las que se dibujan, cambie sus nombres y muévalas hacia arriba o hacia abajo.
- **Editar datos** abre la tabla de números.
- **Tipo de gráfico** muestra una imagen de cada tipo. Elija un tipo para todo el gráfico, o un tipo para cada serie, como columnas con una línea encima.
- **Dar formato a la parte del gráfico** define el relleno y la línea de la página del gráfico, del área de trazado (el recuadro en el que se sitúan las marcas) o de una serie. En una línea, también define si es suave y qué marca aparece en cada punto.
- **Selección actual** muestra las partes del gráfico: el área del gráfico, el área de trazado y cada serie. Elija una, y **Dar formato a la selección** abre la ventana de formato en esa parte. **Restablecer para coincidir con el estilo** quita lo que se definió en la parte elegida y devuelve lo que le da el estilo del gráfico. En el área del gráfico, eso incluye su relleno, su línea y el color del texto que haya definido un aspecto (el texto claro del aspecto oscuro vuelve al color de texto del tema). En el área de trazado, son su relleno y su línea. En una serie, es su color (el que le asigna la opción Colores o el estilo del gráfico), su contorno, sus marcas tal como las tiene ese tipo de gráfico, y los colores de sus puntos; una línea suave se conserva si el tipo de gráfico es suave. No cambia títulos, leyenda, etiquetas, ejes, líneas de cuadrícula ni datos, y no hace nada en una parte que ya coincide. Es un paso de Deshacer.
- **Dar formato al eje horizontal** y **Dar formato al eje vertical** definen los números mínimo y máximo, el tamaño de cada paso, el orden, el punto donde cruza el otro eje, el aspecto de los números y las marcas de graduación.

## Los botones junto a un gráfico

Tres botones pequeños aparecen a la derecha de un gráfico seleccionado.

- **Elementos del gráfico** (el signo más) abre el mismo menú que **Elementos del gráfico** de la pestaña **Gráfico**.
- **Estilos y colores del gráfico** (el pincel) muestra los conjuntos de colores y los aspectos.
- **Filtros del gráfico** (el embudo) muestra las series. Desmarque una serie para dejarla fuera de la imagen. El archivo la conserva, así que vuelve al marcarla de nuevo. Un gráfico siempre mantiene al menos una serie visible.

## Guardar un gráfico en un archivo OpenDocument

Si guarda el documento como texto **OpenDocument** (`.odt`), cada gráfico se guarda como un objeto propio, y al abrirlo vuelve a ser un gráfico que puede modificar. Se conservan el tipo, los números, el título, la leyenda, las etiquetas, los colores, los ejes, las líneas de cuadrícula, hasta cuatro líneas de tendencia por serie y las barras de error. Algunas partes no encajan en ese formato, como la tabla de datos, las líneas de caída, las líneas de máximos y mínimos, las barras de subida y bajada, y las barras de error cuyas cantidades escribió usted. JeffWrite indica al guardar qué se ha omitido.

## Gráficos en otros documentos

JeffWrite muestra los gráficos que contiene un documento y los conserva tal como estaban. Puede cambiar el tipo, el título, la leyenda y las etiquetas de un gráfico que sabe escribir completo. Si un gráfico tiene partes que JeffWrite no modifica, como efectos especiales, lo indica y deja el gráfico sin cambios. Si un gráfico lee sus números de una hoja de cálculo guardada con él, puede cambiar todo excepto los números.
