# Gráficos
<!-- keywords: gráfico, gráficos, diagrama, gráfico de columnas, gráfico de barras, gráfico de líneas, gráfico circular, gráfico de anillos, áreas, dispersión, insertar gráfico, gráfico desde archivo, traer un gráfico, datos del gráfico, editar datos, título del gráfico, leyenda, etiquetas de datos, tipo de gráfico, formato de gráfico, ejes, título del eje, líneas de cuadrícula, estilo de gráfico, línea de tendencia, barras de error, colores del gráfico, diseño rápido, dar formato a la parte del gráfico, gráfico desde fichero -->

Un **gráfico** convierte los números en una imagen, como columnas, una línea o porciones de un círculo. Este tema explica cómo colocar un gráfico en una página, cómo escribir sus números y cómo cambiar su aspecto.

## Colocar un gráfico en una página

1. Vaya a la página donde debe ir el gráfico.
2. Haga clic en **Insertar > Gráfico** y elija un tipo: columna, columna apilada, columna 100 % apilada, barra, barra apilada, línea, línea con marcadores, circular, anillo, área, área apilada, dispersión, radar, radar con marcadores, radar relleno, máximo-mínimo-cierre, apertura-máximo-mínimo-cierre, volumen-máximo-mínimo-cierre, volumen-apertura-máximo-mínimo-cierre, burbuja o burbuja con efecto 3D.

Un gráfico **de cotizaciones** muestra precios: una línea para cada categoría desde su precio más alto hasta el más bajo, con un punto pequeño para el cierre o, si hay apertura, una barra entre la apertura y el cierre (clara si sube, oscura si baja). El gráfico se hace con sus columnas tal como están, de izquierda a derecha, y nada comprueba que los números correspondan a su lugar; por eso colóquelos en este orden: máximo, mínimo y cierre; apertura, máximo, mínimo y cierre; volumen, máximo, mínimo y cierre; o volumen, apertura, máximo, mínimo y cierre. Si las columnas están en otro orden, el gráfico se dibuja igualmente, pero las marcas significan otra cosa (el punto del cierre va en la tercera columna de precios, y la caja va de la primera columna de precios a la última). Con volumen, el volumen se lee en el eje izquierdo y los precios en un segundo eje, a la derecha. Si el número de columnas no corresponde al tipo, JeffOffice indica cuántas necesita y no crea ningún gráfico.

Un gráfico **de burbujas** muestra tres números para cada punto: su posición horizontal (x), su posición vertical (y) y el tamaño de su burbuja (tamaño). En JeffCrunch, seleccione las celdas con los valores x en la primera columna y, después, para cada serie, una columna de valores y y una columna de tamaños, de modo que las columnas posteriores a la primera vayan en pares; una última columna sobrante es una serie cuyas burbujas tienen todas el mismo tamaño (lo mismo, girado, vale para filas). Con solo dos columnas, todas las burbujas tienen el mismo tamaño. Una única columna o fila se rechaza con un mensaje y no se crea ningún gráfico. En Write, Deck y Pub, **Editar datos** muestra primero los números x y, después, uno al lado de otro, los números y de cada serie y sus tamaños. La burbuja más grande ocupa aproximadamente una cuarta parte de la altura del área de trazado del gráfico, y cada una de las demás se dibuja de modo que su superficie, no su anchura, sea proporcional a su tamaño. No se dibuja una burbuja de tamaño 0, sin tamaño o con un tamaño que no sea un número, ni una negativa, salvo que muestre las burbujas negativas; una burbuja negativa que se muestra es blanca, con un contorno negro fino, y tiene el tamaño de su valor sin el signo menos. Los ejes se amplían lo necesario para que ninguna burbuja quede cortada, salvo que los fije; en ese caso, las burbujas se cortan en el borde del área de trazado. El **efecto 3D** sombrea cada burbuja como una esfera; las burbujas siguen siendo círculos planos. Para cambiar cómo se dibujan las burbujas, haga clic en el botón **Elementos del gráfico** (+) y elija **Burbujas**: **Escala de tamaño de burbuja** fija el tamaño de la burbuja más grande, de 0 a 300 por ciento (100 es el tamaño habitual, y las burbujas crecen más despacio que el número); **Mostrar burbujas negativas** dibuja las burbujas de tamaño negativo; y **El tamaño es el área** o **El tamaño es el ancho** indica qué significa el tamaño. **Intercambiar filas y columnas** no se ofrece para un gráfico de burbujas, porque sus números x, y y los tamaños no son del mismo tipo. Al cambiar un gráfico a burbujas, sus puntos se colocan según sus números de categoría (o 1, 2, 3 si son palabras) y reciben un único tamaño; al volver al tipo anterior, se conservan los tamaños. Los gráficos de burbujas se dibujan con una parte de sus burbujas cuando hay más de las que puede mostrar una imagen, y siempre se conservan las más grandes.

Un gráfico **apilado** superpone las series unas sobre otras. Un gráfico **100 % apilado** hace que cada pila tenga la misma altura, de modo que se ven las proporciones. Un gráfico de **dispersión** coloca cada punto donde indican sus dos números.

El gráfico aparece con números de ejemplo, en el centro de la página, y se abre la ficha **Formato de gráfico**. Un gráfico es un objeto como una imagen o una forma: arrástrelo para moverlo, arrastre un controlador para cambiar su tamaño (el gráfico se vuelve a dibujar para ajustarse, de modo que sus textos conservan la forma correcta) y gírelo con **Girar** en el grupo **Organizar**.

## Traer un gráfico desde un fichero

Haga clic en **Insertar > Gráfico > Desde fichero** y elija una presentación (.pptx), un documento (.docx) o un libro (.xlsx). Si el fichero contiene un solo gráfico, se inserta. Si contiene varios, aparece una lista que indica dónde está cada uno (la diapositiva, la hoja o el párrafo al que sigue); elija uno y haga clic en **Aceptar**. Se muestran como máximo los primeros 200 gráficos, y la lista indica cuando hay más.

- El gráfico se inserta en el centro de la página como un único paso que se puede deshacer.
- Un gráfico de una presentación o de un documento llega con su libro. Cuando la cuadrícula puede contener sus números, **Editar datos** cambia las celdas, igual que con cualquier gráfico que tenga libro.
- Un gráfico de un libro llega con los números que muestra, no con las celdas del libro, y la barra de estado se lo indica. Cuando la cuadrícula puede contener esos números, **Editar datos** los cambia aquí, y nunca el libro.
- El gráfico es una copia. No se conserva ningún vínculo con el fichero, y un cambio posterior en el fichero no llega a él. Un libro al que el gráfico se refiere mediante un nombre de fichero o una dirección web nunca se abre: el gráfico conserva los números que muestra, y la barra de estado indica que no pudo conservar su libro.
- Algunos gráficos se insertan en modo de solo lectura: el gráfico se muestra tal como es, sus números no se pueden cambiar aquí, y la barra de estado indica el motivo (por ejemplo, el gráfico tiene partes que se conservan tal como están, o lee celdas que la cuadrícula no puede seguir). Los comandos de sus números aparecen atenuados, y sus descripciones lo indican.
- Un gráfico de un tipo que todavía no se puede dibujar aparece en la lista, pero al elegirlo no se inserta nada y se muestra un mensaje.

## Escribir sus propios números

Seleccione el gráfico y haga clic en **Formato de gráfico > Editar datos**. Se abre una tabla.

- La primera columna contiene las palabras bajo los puntos (las **categorías**), como los meses.
- La primera fila contiene el nombre de cada **serie**, que es un conjunto de números, como un producto.
- El resto de celdas contienen los números.

Haga clic en **Agregar fila** o **Agregar columna** para añadir más, o en **Quitar última fila** o **Quitar última columna** para quitar. Haga clic en **Aceptar**. Si una celda no es un número, el gráfico no cambia y la barra de estado indica en qué fila está el problema. Un gráfico puede tener hasta 200 categorías y 24 series.

En un gráfico de dispersión, la primera columna contiene los números que colocan los puntos de izquierda a derecha.

Un gráfico que crea aquí también conserva dentro de su fichero un pequeño libro (un fichero de hoja de cálculo) con las mismas palabras y números, para que otro programa pueda abrir los datos del gráfico. Las palabras de un gráfico admiten como máximo 256 caracteres, y un salto de línea u otro carácter de control se convierte en un espacio. Una serie sin nombre se llama **Serie1**, **Serie2**, etcétera. Cuando el documento ya contiene el mayor número de libros que admite, la barra de estado indica que el gráfico no pudo conservar su libro, y el gráfico conserva sus números dentro de sí mismo.

## Cambiar su aspecto

Estos comandos están en la ficha **Formato de gráfico**. Cada uno es un único paso que se puede deshacer, y el gráfico conserva sus colores y el resto de su aspecto.

- **Cambiar tipo de gráfico** convierte el gráfico en otro tipo con los mismos números. Para cambiar a un tipo de cotizaciones, las series del gráfico deben estar en el orden que pide ese tipo; si no lo están, se indica el orden necesario y el gráfico no cambia.
- **Título del gráfico** muestra u oculta el título. **Editar título del gráfico** cambia su texto.
- **Leyenda** es la clave que indica qué color corresponde a cada serie. Colóquela a la derecha, arriba, a la izquierda o abajo, o quítela.
- **Ejes** muestra u oculta la línea de palabras bajo el gráfico (las **categorías**) y la línea de números junto a él (los **valores**), y asigna un título a cada una. Un gráfico circular no tiene ejes.
- **Líneas de cuadrícula** dibuja líneas tenues a lo largo del gráfico para ayudar a seguir los números. Las líneas **principales** se sitúan en los números principales del lateral, y las **secundarias**, entre ellos.
- **Estilos de gráfico** elige uno de ocho estilos generales.
- **Etiquetas de datos** escribe cada número sobre su columna, punto o porción.

## Añadir líneas de tendencia, barras de error y colores

Seleccione el gráfico. Junto a él aparecen tres botones pequeños, y los mismos comandos están en la ficha **Formato de gráfico**.

- **Elementos del gráfico** (el botón +) agrega o quita una parte del gráfico: el título, las etiquetas, una tabla con los números, y más. Su entrada **Línea de tendencia** dibuja una línea a través de los puntos que muestra hacia dónde se dirigen (lineal, exponencial y otros tipos), y puede escribir la ecuación de la línea en el gráfico. Su entrada **Barras de error** dibuja una pequeña barra en cada punto para indicar cuánto puede diferir el número real del mostrado: una cantidad fija, un porcentaje o una dispersión de los números.
- **Diseños** elige uno de varios diseños predefinidos del título, la leyenda y las etiquetas.
- **Colores** cambia los colores en los que se dibujan las series. **Estilos** (el botón del pincel) elige un aspecto general.
- **Filtros de gráfico** (el botón del embudo) oculta una serie sin borrar sus números.
- **Formato del gráfico** abre una ventana para el aspecto de una parte: todo el gráfico, el área de trazado o una serie. **Dar formato al eje horizontal** y **Dar formato al eje vertical** establecen el intervalo, los pasos y el formato de número de un eje.
- **Selección actual** enumera las partes del gráfico: el área del gráfico, el área de trazado y cada serie. Elija una, y **Dar formato a la selección** abre la ventana de formato de esa parte. **Restablecer para coincidir con el estilo** quita lo que se estableció en la parte elegida y devuelve lo que le da el estilo del gráfico. En el área del gráfico, eso significa su relleno, su línea y el color de texto que establece un aspecto (el texto claro del aspecto oscuro vuelve al color de texto del tema). En el área de trazado, son su relleno y su línea. En una serie, es su color (el que le asigna la opción Colores o el estilo del gráfico), su contorno, sus marcas según el tipo de gráfico y los colores de sus puntos; una línea suavizada se mantiene si el tipo de gráfico es suavizado. No cambia títulos, leyenda, etiquetas, ejes, líneas de cuadrícula ni datos, y no hace nada en una parte que ya coincide. Es un paso que se puede deshacer.
- **Datos del gráfico** e **Intercambiar filas y columnas** cambian qué números son las series y cuáles las categorías.

Cada uno de estos comandos es un paso que se puede deshacer.

## Guardar, imprimir y PDF

- Un fichero **.jpub** conserva el gráfico como gráfico, de modo que puede abrirlo más tarde y cambiar sus números.
- Un fichero **.pub** no puede contener un gráfico que otros programas abran como gráfico. JeffPub guarda el gráfico como una imagen de él e indica cuántos gráficos guardó de esa forma. Conserve una copia en **.jpub** si quiere cambiar los números más adelante.
- **PDF** e impresión dibujan el gráfico como líneas, formas y texto real, no como una imagen, de modo que se mantiene nítido a cualquier tamaño.
