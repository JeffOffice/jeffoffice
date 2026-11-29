# Gráficos

<!-- keywords: gráfico, gráficos, diagrama, gráfico de columnas, gráfico de barras, gráfico de líneas, gráfico circular, anillo, área, dispersión, insertar gráfico, datos del gráfico, editar datos, título del gráfico, leyenda, etiquetas de datos, tipo de gráfico, formato de gráfico, ejes, título del eje, líneas de cuadrícula, estilo de gráfico, elementos de gráfico, diseños, colores, aspecto, intercambiar filas y columnas, tipo de gráfico, formato del eje, barras de error, línea de tendencia, filtros de gráfico, partes del gráfico -->

Un **gráfico** convierte números en una imagen, como columnas, una línea o porciones de un círculo. Este tema explica cómo insertar un gráfico en un documento, cómo escribir sus números y cómo cambiar su aspecto.

## Insertar un gráfico

1. Coloque el cursor donde debe ir el gráfico.
2. Haga clic en **Insertar > Gráfico** y elija un tipo: columna, columna apilada, columna 100 % apilada, barra, barra apilada, línea, línea con marcadores, circular, anillo, área, área apilada, dispersión, radar, radar con marcadores, radar relleno, máximo-mínimo-cierre, apertura-máximo-mínimo-cierre, volumen-máximo-mínimo-cierre, volumen-apertura-máximo-mínimo-cierre, burbuja o burbuja con efecto 3D.

Un gráfico **bursátil** muestra precios: una línea para cada categoría desde su precio más alto hasta el más bajo, con un pequeño punto para el cierre o, si hay apertura, una barra entre la apertura y el cierre (clara si sube y oscura si baja). El gráfico se crea con sus columnas tal como están, de izquierda a derecha, y nada comprueba que los números correspondan a su posición; por eso colóquelos en este orden: máximo, mínimo y cierre; apertura, máximo, mínimo y cierre; volumen, máximo, mínimo y cierre; o volumen, apertura, máximo, mínimo y cierre. Si las columnas están en otro orden, el gráfico se dibuja igualmente, pero las marcas significan otra cosa (el punto de cierre va en la tercera columna de precios y la caja va desde la primera columna de precios hasta la última). Con volumen, este se lee en el eje izquierdo y los precios en un segundo eje, a la derecha. Si el número de columnas no corresponde al tipo, JeffOffice indica cuántas necesita y no crea el gráfico.

Un gráfico de **burbujas** muestra tres números por cada punto: su posición horizontal (x), su posición vertical (y) y el tamaño de su burbuja (tamaño). En JeffCrunch, seleccione las celdas con los valores x en la primera columna y, a continuación, para cada serie, una columna de valores y y una columna de tamaños, de modo que las columnas posteriores a la primera vayan en pares; una última columna sobrante es una serie cuyas burbujas tienen todas el mismo tamaño (lo mismo, girado, funciona por filas). Con solo dos columnas, todas las burbujas tienen el mismo tamaño. Una única columna o fila se rechaza con un mensaje y no se crea ningún gráfico. En Write, Deck y Pub, **Editar datos** muestra primero los números x y, a continuación, uno al lado del otro, los números y de cada serie y sus tamaños. La burbuja más grande ocupa aproximadamente una cuarta parte de la altura del área de trazado del gráfico, y cada una de las demás se dibuja de modo que su área, no su anchura, sea proporcional a su tamaño. No se dibuja una burbuja de tamaño 0, sin tamaño o de un tamaño que no es un número, ni tampoco una negativa, salvo que muestre las burbujas negativas; una burbuja negativa que se muestra es blanca, con un contorno negro fino, y tiene el tamaño que tendría sin el signo menos. Los ejes se amplían lo necesario para que ninguna burbuja quede cortada, salvo que los fije; en ese caso, las burbujas se cortan en el borde del área de trazado. El **efecto 3D** sombrea cada burbuja como una esfera; las burbujas siguen siendo círculos planos. Para cambiar cómo se dibujan las burbujas, haga clic en el botón **Elementos del gráfico** (+) y elija **Burbujas**: **Escala de tamaño de burbuja** fija el tamaño de la burbuja mayor, de 0 a 300 por ciento (100 es el tamaño habitual, y las burbujas crecen más despacio que el número); **Mostrar burbujas negativas** dibuja las burbujas de tamaño negativo, y **El tamaño es el área** o **El tamaño es el ancho** indica qué representa el tamaño. **Intercambiar filas y columnas** no se ofrece en un gráfico de burbujas, porque sus números x, sus números y y sus tamaños no son del mismo tipo. Al cambiar un gráfico a burbujas, sus puntos se colocan según sus números de categoría (o 1, 2, 3 si son palabras) y reciben un único tamaño; al volver atrás, se conservan los tamaños. Los gráficos de burbujas se dibujan a partir de una parte de sus burbujas cuando hay más de las que puede mostrar una imagen, y las más grandes siempre se conservan.

Un gráfico **apilado** superpone las series unas sobre otras. Un gráfico **100 % apilado** hace que cada pila tenga la misma altura, de modo que se ven proporciones. Un gráfico de **dispersión** coloca cada punto donde indican sus dos números.

El gráfico se inserta con datos de muestra, alineado con el texto, como una letra capital. Se abre la pestaña **Formato de gráfico**.

## Escribir sus propios números

Seleccione el gráfico y haga clic en **Formato de gráfico > Editar datos**. Se abre una tabla.

- La primera columna contiene las palabras bajo los puntos (las **categorías**), como los meses.
- La primera fila contiene el nombre de cada **serie**, que es un conjunto de números, como un producto.
- Las demás celdas contienen los números.

Haga clic en **Agregar fila** o **Agregar columna** para añadir más, o en **Quitar última fila** o **Quitar última columna** para quitar. Haga clic en **Aceptar**. Si una celda no es un número, el gráfico no cambia y la barra de estado indica en qué fila está el problema. Un gráfico puede tener hasta 200 categorías y 24 series.

En un gráfico de dispersión, la primera columna contiene los números que colocan los puntos de izquierda a derecha.

## Gráficos guardados por otro programa

Algunos gráficos guardados por otros programas conservan sus números en un pequeño **libro de cálculo** (un fichero de hoja de cálculo) incluido en su fichero. Seleccione un gráfico de este tipo y haga clic en **Formato de gráfico > Editar datos**. La tabla muestra las celdas de ese libro que lee el gráfico. Cambie un número, un nombre bajo un punto o el nombre de una serie, y haga clic en **Aceptar**. El cambio se aplica al libro y al gráfico a la vez, como un único paso que puede deshacer, de modo que los otros programas también muestran los nuevos números.

No puede agregar ni quitar filas o columnas de estos gráficos, y **Datos del gráfico** e **Intercambiar filas y columnas** aparecen atenuados, porque el gráfico está ligado a esas celdas. Lo mismo ocurre cuando el gráfico lee celdas de otro fichero, en un rango que no es una sola columna ni una sola fila, o en celdas que contienen una fórmula, una fecha o palabras donde debería haber un número. El comando aparece atenuado y su información en pantalla indica el motivo.

## Cambiar el aspecto

Estos comandos están en la pestaña **Formato de gráfico**. Cada uno es un único paso que puede deshacer, y el gráfico conserva sus colores y el resto de su aspecto.

- **Cambiar tipo de gráfico** convierte el gráfico en otro tipo con los mismos números. Para cambiar a un tipo bursátil, las series del gráfico deben estar en el orden que ese tipo exige; si no lo están, se indica el orden necesario y el gráfico no cambia.
- **Título del gráfico** muestra u oculta el título. **Editar título del gráfico** cambia sus palabras.
- **Leyenda** es la clave que indica qué color corresponde a cada serie. Colóquela a la derecha, arriba, a la izquierda o abajo, o quítela.
- **Ejes** muestra u oculta la línea de palabras bajo el gráfico (las **categorías**) y la línea de números junto a él (los **valores**), y establece un título para cada una. Un gráfico circular no tiene ejes.
- **Líneas de cuadrícula** dibuja líneas tenues a lo largo del gráfico para facilitar la lectura de los números. Las líneas **principales** se sitúan en los números principales del lateral, y las **secundarias** entre ellas.
- **Estilos de gráfico** permite elegir uno de ocho estilos generales.
- **Etiquetas de datos** escribe cada número sobre su columna, punto o porción.
- **Ajustar texto**, **Texto alternativo**, y **Alto** y **Ancho** funcionan como en las imágenes. Consulte [Agregar y cambiar imágenes](pictures).

## La pestaña Gráfico

Seleccione un gráfico y se abre la pestaña **Gráfico** junto a la pestaña **Formato de gráfico**. Todo lo que hay en ella cambia el gráfico en un paso que puede deshacer.

- **Elementos del gráfico** agrega, quita o coloca una parte del gráfico: **Ejes**, **Títulos de eje**, **Título del gráfico**, **Etiquetas de datos** (qué contienen, dónde van y el separador entre ellas), **Líneas de cuadrícula**, **Leyenda**, **Barras de error** (barras cortas que muestran cuánto puede desviarse un número), **Líneas** (líneas de caída, líneas de máximos y mínimos, y barras de subida y bajada), **Tabla de datos** (una cuadrícula con los números bajo el gráfico, con una columna por categoría; su lista activa y desactiva la tabla, y establece las líneas entre filas, las líneas entre columnas, el contorno y las claves de leyenda, que muestran junto al nombre el color de cada serie; se ofrece para gráficos de columnas, de líneas y de áreas), y **Línea de tendencia** (una línea que muestra hacia dónde se dirigen los números, con su ecuación si lo desea).
- **Diseños** establece varias partes a la vez, como el título, la leyenda, las etiquetas y las líneas de cuadrícula.
- **Colores** asigna a las series un nuevo conjunto de colores. **Aspecto** da al gráfico entero un aspecto, como sencillo, limpio, oscuro o suave.
- **Intercambiar filas y columnas** cambia la disposición de los números: las series pasan a ser las palabras bajo los puntos, y esas palabras pasan a ser las series.
- **Datos del gráfico** muestra las series. Marque las que desea dibujar, cambie sus nombres y muévalas hacia arriba o hacia abajo.
- **Editar datos** abre la tabla de números.
- **Tipo de gráfico** muestra una imagen de cada tipo. Elija un tipo para todo el gráfico, o un tipo para cada serie, como columnas con una línea encima.
- **Dar formato a la parte del gráfico** establece el relleno y la línea de la página del gráfico, del área de trazado (el recuadro en el que se sitúan las marcas) o de una serie. En una línea, también indica si es suave y qué marca aparece en cada punto.
- **Selección actual** muestra las partes del gráfico: el área del gráfico, el área de trazado y cada serie. Elija una y **Dar formato a la selección** abre la ventana de formato en esa parte. **Restablecer para coincidir con el estilo** elimina lo que se haya establecido en la parte elegida y devuelve lo que le asigna el estilo del gráfico. En el área del gráfico, eso significa su relleno, su línea y el color de texto que asigna un aspecto (el texto claro del aspecto oscuro vuelve al color de texto del tema). En el área de trazado, son su relleno y su línea. En una serie, es su color (el que le asigna la opción Colores o el estilo del gráfico), su contorno, sus marcas tal como las tiene ese tipo de gráfico, y los colores de sus puntos; una línea suave se mantiene cuando el tipo de gráfico es suave. No cambia títulos, la leyenda, las etiquetas, los ejes, las líneas de cuadrícula ni los datos, y no hace nada con una parte que ya coincide. Es un paso de Deshacer.
- **Dar formato al eje horizontal** y **Dar formato al eje vertical** establecen los números más bajos y más altos, el tamaño de cada paso, el orden, el punto en que el otro eje lo cruza, el aspecto de los números y las marcas de graduación.

## Los botones junto a un gráfico

Tres pequeños botones aparecen a la derecha de un gráfico seleccionado.

- **Elementos del gráfico** (el signo más) abre el mismo menú que **Elementos del gráfico** en la pestaña Gráfico.
- **Colores y estilos del gráfico** (el pincel) muestra los conjuntos de colores y los aspectos.
- **Filtros de gráfico** (el embudo) muestra las series. Desmarque una serie para quitarla de la imagen. El fichero la conserva, así que vuelve a aparecer al marcarla de nuevo. Un gráfico siempre mantiene al menos una serie visible.

## Guardar un gráfico en un fichero OpenDocument

Si guarda el documento como **texto OpenDocument** (`.odt`), cada gráfico se incluye como un objeto propio y se abre de nuevo como un gráfico que puede modificar. Se conservan el tipo, los números, el título, la leyenda, las etiquetas, los colores, los ejes, las líneas de cuadrícula, hasta cuatro líneas de tendencia por serie y las barras de error. Algunas partes no encajan en ese formato, como la tabla de datos, las líneas de caída, las líneas de máximos y mínimos, las barras de subida y bajada, y las barras de error cuyos importes escribió usted. JeffWrite indica al guardar lo que se ha omitido.

## Gráficos en otros documentos

JeffWrite muestra los gráficos que contiene un documento y los conserva tal como estaban. Puede cambiar el tipo, el título, la leyenda y las etiquetas de un gráfico que pueda escribir completo. Si un gráfico tiene partes que JeffWrite no modifica, como efectos especiales, lo indica y no toca el gráfico. Si un gráfico lee sus números de una hoja de cálculo guardada con él, puede cambiarlo todo excepto los números.
