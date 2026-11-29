# Gráficos
<!-- keywords: gráfico, gráficos, diagrama, gráfico de columnas, gráfico de barras, gráfico de líneas, gráfico circular, anillo, área, dispersión, insertar gráfico, datos del gráfico, editar datos, título del gráfico, leyenda, etiquetas de datos, tipo de gráfico, formato de gráfico, ejes, título del eje, líneas de cuadrícula, estilo de gráfico, línea de tendencia, barras de error, colores del gráfico, diseño rápido, dar formato al elemento del gráfico, burbujas, mercado, cotizaciones -->

Un **gráfico** convierte números en una imagen, como columnas, una línea o porciones de una circunferencia. Este tema explica cómo colocar un gráfico en una página, cómo escribir sus números y cómo cambiar su aspecto.

## Colocar un gráfico en una página

1. Vaya a la página donde debe ir el gráfico.
2. Haga clic en **Insertar > Gráfico** y elija un tipo: columnas, columnas apiladas, columnas apiladas al 100 %, barras, barras apiladas, líneas, líneas con marcadores, circular, anillo, área, áreas apiladas, dispersión, radar, radar con marcadores, radar relleno, máximo-mínimo-cierre, apertura-máximo-mínimo-cierre, volumen-máximo-mínimo-cierre, volumen-apertura-máximo-mínimo-cierre, burbujas o burbujas con efecto 3D.

Un gráfico de **cotizaciones** muestra precios: una línea para cada categoría desde su precio más alto hasta el más bajo, con un punto pequeño para el cierre o, cuando hay apertura, una barra entre la apertura y el cierre (clara si sube y oscura si baja). El gráfico se hace con sus columnas tal como están, de izquierda a derecha, y nada comprueba que los números correspondan a su posición, así que colóquelos en este orden: máximo, mínimo y cierre; apertura, máximo, mínimo y cierre; volumen, máximo, mínimo y cierre; o volumen, apertura, máximo, mínimo y cierre. Si las columnas están en otro orden, el gráfico se dibuja igualmente, pero las marcas significan otra cosa (el punto de cierre va en la tercera columna de precios, y la caja va desde la primera columna de precios hasta la última). Con volumen, el volumen se lee en el eje izquierdo como columnas y los precios se leen en un segundo eje, a la derecha. Si el número de columnas no corresponde al tipo, JeffOffice indica cuántas necesita y no crea el gráfico.

Un gráfico de **burbujas** muestra tres números para cada punto: su posición horizontal (x), su posición vertical (y) y el tamaño de su burbuja (tamaño). En JeffCrunch, seleccione las celdas con los valores de x en la primera columna y, después, para cada serie, una columna de valores de y y una columna de tamaños, de modo que las columnas posteriores a la primera vayan en parejas. Una última columna sobrante es una serie cuyas burbujas tienen todas el mismo tamaño (lo mismo, girado, vale para filas). Con solo dos columnas, todas las burbujas tienen el mismo tamaño. Una sola columna o fila se rechaza con un mensaje, y no se crea ningún gráfico. En Write, Deck y Pub, **Editar datos** muestra primero los números de x y, a continuación, uno al lado del otro, los números de y de cada serie y sus tamaños. La burbuja más grande ocupa aproximadamente una cuarta parte de la altura del área de trazado del gráfico, y cada una de las demás se dibuja de modo que su área, no su anchura, sea proporcional a su tamaño. No se dibuja una burbuja de tamaño 0, sin tamaño o cuyo tamaño no sea un número, ni una negativa, salvo que muestre las burbujas negativas; una burbuja negativa mostrada es blanca, con un contorno negro fino, y tiene el tamaño de su valor sin el signo menos. Los ejes se hacen lo bastante amplios para que ninguna burbuja quede cortada, a menos que los fije; en ese caso, las burbujas se cortan en el borde del área de trazado. El **efecto 3D** sombrea cada burbuja como una esfera; las burbujas siguen siendo círculos planos. Para cambiar la forma en que se dibujan las burbujas, haga clic en el botón **Elementos del gráfico** (+) y elija **Burbujas**: **Escala de tamaño de burbuja** fija el tamaño de la burbuja más grande, de 0 a 300 % (100 es el tamaño habitual, y las burbujas crecen más despacio que el número); **Mostrar burbujas negativas** dibuja las burbujas de tamaño negativo; y **El tamaño es el área** o **El tamaño es el ancho** indica qué significa el tamaño. **Intercambiar filas y columnas** no se ofrece para un gráfico de burbujas, porque sus números de x, de y y sus tamaños no son del mismo tipo. Al cambiar un gráfico a burbujas, sus puntos se colocan según sus números de categoría (o 1, 2, 3 si son palabras) y se les da un único tamaño; al volver al tipo anterior, los tamaños se conservan. Los gráficos de burbujas se dibujan con una parte de sus burbujas cuando hay más de las que puede mostrar una imagen, y las más grandes siempre se conservan.

Un gráfico **apilado** coloca las series una encima de otra. Un gráfico **apilado al 100 %** hace que cada pila tenga la misma altura, para que vea las proporciones. Un gráfico de **dispersión** coloca cada punto donde indican sus dos números.

El gráfico aparece con números de ejemplo, en el centro de la página, y se abre la pestaña **Formato de gráfico**. Un gráfico es un objeto como una imagen o una forma: arrástrelo para moverlo, arrastre un controlador para cambiar su tamaño (el gráfico se vuelve a dibujar para ajustarse, de modo que sus textos mantienen la forma correcta) y gírelo con **Girar** en el grupo **Organizar**.

## Escribir sus propios números

Seleccione el gráfico y haga clic en **Formato de gráfico > Editar datos**. Se abre una tabla.

- La primera columna contiene las palabras bajo los puntos (las **categorías**), como los meses.
- La primera fila contiene el nombre de cada **serie**, que es un conjunto de números, como un producto.
- Las demás celdas contienen los números.

Haga clic en **Agregar fila** o **Agregar columna** para añadir más, o en **Quitar última fila** o **Quitar última columna** para quitar. Haga clic en **Aceptar**. Si una celda no es un número, el gráfico no cambia y la barra de estado indica en qué fila está el error. Un gráfico puede tener hasta 200 categorías y 24 series.

En un gráfico de dispersión, la primera columna contiene los números que colocan los puntos de izquierda a derecha.

## Cambiar su aspecto

Estos comandos están en la pestaña **Formato de gráfico**. Cada uno es un único paso para deshacer, y el gráfico conserva sus colores y el resto de su aspecto.

- **Cambiar tipo de gráfico** convierte el gráfico en otro tipo con los mismos números. Para cambiar a un tipo de cotizaciones, las series del gráfico deben estar en el orden que pide ese tipo; si no lo están, se indica el orden necesario y el gráfico no cambia.
- **Título del gráfico** muestra u oculta el título. **Editar título del gráfico** cambia sus palabras.
- **Leyenda** es la clave que indica qué color corresponde a cada serie. Colóquela a la derecha, arriba, a la izquierda o abajo, o quítela.
- **Ejes** muestra u oculta la línea de palabras bajo el gráfico (las **categorías**) y la línea de números a su lado (los **valores**), y asigna un título a cada una. Un gráfico circular no tiene ejes.
- **Líneas de cuadrícula** dibuja líneas tenues a lo largo del gráfico para facilitar la lectura de los números. Las líneas **principales** están en los números principales del lateral, y las **secundarias**, entre ellos.
- **Estilos de gráfico** elige uno de ocho estilos generales.
- **Etiquetas de datos** escribe cada número sobre su columna, punto o porción.

## Añadir líneas de tendencia, barras de error y colores

Seleccione el gráfico. Junto a él aparecen tres botones pequeños, y los mismos comandos están en la pestaña **Formato de gráfico**.

- **Partes del gráfico** (el botón +) agrega o quita una parte del gráfico: el título, las etiquetas, una tabla con los números, etc. Su entrada **Línea de tendencia** traza una línea por los puntos que muestra hacia dónde se dirigen (lineal, exponencial y otros tipos), y puede escribir la ecuación de la línea en el gráfico. Su entrada **Barras de error** dibuja una pequeña barra en cada punto para indicar cuánto puede diferir el número real del que se muestra: una cantidad fija, un porcentaje o una dispersión de los números.
- **Diseños** elige una de varias disposiciones preparadas del título, la leyenda y las etiquetas.
- **Colores** cambia los colores en que se dibujan las series. **Apariencia** (el botón de pincel) elige un aspecto general.
- **Filtros de gráfico** (el botón de embudo) oculta una serie sin borrar sus números.
- **Formato del gráfico** abre una ventana para el aspecto de una parte: el gráfico completo, el área de trazado o una serie. **Dar formato al eje horizontal** y **Dar formato al eje vertical** fijan el intervalo, los pasos y el formato numérico de un eje.
- **Selección actual** enumera las partes del gráfico: el área del gráfico, el área de trazado y cada serie. Elija una y **Dar formato a la selección** abre la ventana de formato en esa parte. **Restablecer para igualar al estilo** quita lo que se haya definido en la parte elegida y devuelve lo que le da el estilo del gráfico. En el área del gráfico, eso significa su relleno, su línea y el color del texto que haya fijado un aspecto (el texto claro del aspecto oscuro vuelve al color de texto del tema). En el área de trazado, son su relleno y su línea. En una serie, es su color (el que le asignan la opción Colores o el estilo del gráfico), su contorno, sus marcas tal como las tiene ese tipo de gráfico y los colores de sus puntos; una línea suavizada se mantiene si el tipo de gráfico es suavizado. No cambia títulos, leyenda, etiquetas, ejes, líneas de cuadrícula ni datos, y no hace nada en una parte que ya coincida con el estilo. Es un paso de Deshacer.
- **Datos del gráfico** e **Intercambiar filas y columnas** cambian qué números son las series y cuáles son las categorías.

Cada uno de estos comandos es un paso para deshacer.

## Guardar, imprimir y PDF

- Un archivo **.jpub** conserva el gráfico como gráfico, de modo que puede abrirlo más tarde y cambiar sus números.
- Un archivo **.pub** no puede conservar un gráfico que otros programas abran como gráfico. JeffPub guarda el gráfico como una imagen de este y le indica cuántos gráficos ha guardado de esa forma. Conserve una copia **.jpub** si quiere cambiar los números más adelante.
- Los archivos **PDF** y la impresión dibujan el gráfico con líneas, formas y texto real, no como imagen, de modo que se ve nítido a cualquier tamaño.
