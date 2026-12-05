# Gráficos
<!-- keywords: gráfico, gráficos, diagrama, gráfico de columnas, gráfico de barras, gráfico de líneas, gráfico circular, gráfico de anillos, áreas, dispersión, insertar gráfico, gráfico desde archivo, traer un gráfico, datos del gráfico, editar datos, título del gráfico, leyenda, etiquetas de datos, tipo de gráfico, formato de gráfico, ejes, título del eje, líneas de cuadrícula, estilo de gráfico, línea de tendencia, barras de error, colores del gráfico, diseño rápido, dar formato a la parte del gráfico, tabla de datos, minigráfico, series, burbujas, bursátil, Insertar gráfico, Dibujo, Elementos del gráfico, Estilos de gráfico, Diseños de gráfico, Filtros de gráfico, Dar formato al gráfico, Seleccionar datos, Editar datos, Cambiar tipo de gráfico, Formato del gráfico, Eje, Gráfico de burbujas, Gráfico bursátil, Línea de tendencia, Barras de error, Colores, Leyenda, Etiquetas, Series, Categorías, Valores, Tabla, Gráfico apilado, Gráfico de burbujas, Gráfico de radar, Dispersión, Columnas, Barras, Líneas, Circular, Anillo, Radar, Área, Burbuja, Bursátil, Volumen, Alto, Bajo, Cierre, Apertura, Volumen, Mínimo, Máximo, Gráfico 3D, Efecto 3D, Burbujas negativas, Escala de burbujas, Tamaño de burbuja, Gráfico de dispersión, Tabla de datos, Libro de trabajo, Fórmulas, Celdas, Hoja, Gráfico en PDF, Guardar gráfico, Imprimir gráfico, gráfico desde fichero -->

Un **gráfico** convierte números en una imagen, como columnas, una línea o porciones de un círculo. Este tema explica cómo insertar un gráfico en una página, cómo escribir sus números y cómo cambiar su aspecto.

## Insertar un gráfico en una página

1. Vaya a la página donde debe ir el gráfico.
2. Haga clic en **Insertar > Gráfico** y elija un tipo: columnas, columnas apiladas, columnas apiladas al 100 %, barras, barras apiladas, líneas, líneas con marcadores, circular, anillo, áreas, áreas apiladas, dispersión, radar, radar con marcadores, radar relleno, máximo-mínimo-cierre, apertura-máximo-mínimo-cierre, volumen-máximo-mínimo-cierre, volumen-apertura-máximo-mínimo-cierre, burbuja o burbuja con efecto 3D.

Un gráfico **bursátil** muestra precios: una línea para cada categoría, desde su precio más alto hasta el más bajo, con un pequeño punto para el cierre o, si hay apertura, una barra entre la apertura y el cierre (clara si sube y oscura si baja). El gráfico se crea con sus columnas tal como están, de izquierda a derecha, y nada comprueba que los números correspondan a cada lugar, así que colóquelos en este orden: máximo, mínimo y cierre; apertura, máximo, mínimo y cierre; volumen, máximo, mínimo y cierre; o volumen, apertura, máximo, mínimo y cierre. Si las columnas están en otro orden, el gráfico se dibuja igualmente, pero las marcas significan otra cosa (el punto de cierre va en la tercera columna de precios, y la caja va desde la primera columna de precios hasta la última). Con volumen, el volumen se lee en columnas sobre el eje izquierdo y los precios se leen en un segundo eje, a la derecha. Si el número de columnas no corresponde al tipo, JeffOffice indica cuántas necesita y no crea ningún gráfico.

Un gráfico de **burbujas** muestra tres números por cada punto: su posición horizontal (x), su posición vertical (y) y el tamaño de su burbuja (tamaño). En JeffCrunch, seleccione las celdas con los valores x en la primera columna y, después, para cada serie, una columna de valores y y una columna de tamaños, de modo que las columnas posteriores a la primera vayan en pares; una última columna sobrante es una serie cuyas burbujas tienen todas el mismo tamaño (lo mismo, girado, funciona en filas). Con solo dos columnas, todas las burbujas tienen el mismo tamaño. Una única columna o fila se rechaza con un mensaje y no se crea ningún gráfico. En Write, Deck y Pub, **Editar datos** muestra primero los números x y, después, uno al lado de otro, los números y de cada serie y sus tamaños. La burbuja más grande ocupa aproximadamente una cuarta parte de la altura del área de trazado del gráfico, y cada una de las demás se dibuja de modo que su área, no su anchura, sea proporcional a su tamaño. No se dibuja una burbuja de tamaño 0, sin tamaño o cuyo tamaño no sea un número, ni una negativa, salvo que active mostrar burbujas negativas; una burbuja negativa que se muestra es blanca, con un contorno negro fino, y tiene el tamaño que tendría sin el signo menos. Los ejes se hacen lo bastante anchos para que ninguna burbuja quede cortada, a menos que los fije; en ese caso, las burbujas se cortan en el borde del área de trazado. El **efecto 3D** sombrea cada burbuja como una esfera; las burbujas siguen siendo círculos planos. Para cambiar cómo se dibujan las burbujas, haga clic en el botón **Elementos del gráfico** (+) y elija **Burbujas**: **Escala de tamaño de burbuja** define el tamaño de la burbuja más grande, de 0 a 300 % (100 es el tamaño habitual, y las burbujas crecen más despacio que el número), **Mostrar burbujas negativas** dibuja las burbujas de tamaño negativo, y **El tamaño es el área** o **El tamaño es el ancho** indica qué es el tamaño. **Intercambiar filas y columnas** no se ofrece para un gráfico de burbujas, porque sus números x, sus números y y sus tamaños no son del mismo tipo. Al cambiar un gráfico a burbujas, sus puntos se colocan según sus números de categoría (o 1, 2, 3 si son palabras) y reciben un único tamaño; al volver al tipo anterior, se conservan los tamaños. Los gráficos de burbujas se dibujan con una parte de sus burbujas cuando hay más de las que puede mostrar una imagen, y siempre se conservan las más grandes.

Un gráfico **apilado** superpone las series unas sobre otras. Un gráfico **apilado al 100 %** hace que cada pila tenga la misma altura, para que vea proporciones. Un gráfico de **dispersión** coloca cada punto donde indican sus dos números.

El gráfico aparece con números de ejemplo, en el centro de la página, y se abre la pestaña **Formato del gráfico**. Un gráfico es un objeto, como una imagen o una forma: arrástrelo para moverlo, arrastre un controlador para cambiar su tamaño (el gráfico se vuelve a dibujar para ajustarse, de modo que sus textos mantienen la forma correcta) y gírelo con **Girar** en el grupo **Organizar**.

## Traer un gráfico desde un fichero

Haga clic en **Insertar > Gráfico > Desde fichero** y elija una presentación (.pptx), un documento (.docx) o un libro (.xlsx). Si el fichero contiene un solo gráfico, se inserta. Si contiene más, aparece una lista que indica dónde está cada uno (la diapositiva, la hoja o el párrafo que lo precede); elija uno y haga clic en **Aceptar**. Se muestran como máximo los primeros 200 gráficos, y la lista indica cuándo hay más.

- El gráfico se inserta en el centro de la página como un único paso que puede deshacer.
- Un gráfico de una presentación o de un documento viene con su libro. Cuando la cuadrícula puede contener sus números, **Editar datos** cambia las celdas, igual que con cualquier gráfico que tenga libro.
- Un gráfico de un libro viene con los números que muestra, no con las celdas del libro, y la barra de estado se lo indica. Cuando la cuadrícula puede contener esos números, **Editar datos** los cambia aquí, y nunca el libro.
- El gráfico es una copia. No se mantiene ningún vínculo con el fichero, y un cambio posterior en el fichero no llega a él. Un libro al que el gráfico hace referencia mediante un nombre de fichero o una dirección web nunca se abre: el gráfico conserva los números que muestra, y la barra de estado indica que no pudo conservar su libro.
- Algunos gráficos se traen de solo lectura: el gráfico se muestra tal como está, sus números no pueden cambiarse aquí, y la barra de estado indica el motivo (por ejemplo, el gráfico tiene partes que se conservan tal como están, o lee celdas que la cuadrícula no puede seguir). Los comandos para sus números aparecen atenuados, y sus información en pantalla lo indica.
- Un gráfico de un tipo que todavía no puede dibujarse aparece en la lista, pero elegirlo no inserta nada, y aparece un mensaje que lo indica.

## Escribir sus propios números

Seleccione el gráfico y haga clic en **Formato del gráfico > Editar datos**. Se abre una tabla.

- La primera columna contiene los textos bajo los puntos (las **categorías**), como los meses.
- La primera fila contiene el nombre de cada **serie**, que es un conjunto de números, como un producto.
- Las demás celdas contienen los números.

Haga clic en **Agregar fila** o **Agregar columna** para añadir más, o en **Quitar última fila** o **Quitar última columna** para quitar. Haga clic en **Aceptar**. Si una celda no es un número, el gráfico no cambia, y la barra de estado indica la fila. Un gráfico puede tener hasta 200 categorías y 24 series.

En un gráfico de dispersión, la primera columna contiene los números que colocan los puntos de izquierda a derecha.

## Gráficos con libro: se permiten fórmulas

Un gráfico que tiene un libro detrás (uno creado aquí, o uno que llegó con su libro) abre ese libro como una hoja cuando hace clic en **Formato del gráfico > Editar datos**. Escriba en cualquier celda, use la barra de fórmulas situada sobre las celdas y use las pestañas si el libro tiene más de una hoja. Un número que lee el gráfico puede ser una fórmula, como `=SUMA(B2:B5)`, o una referencia a una celda de otra hoja del mismo libro. Haga clic en **Listo** y el gráfico muestra lo que contienen ahora las celdas. El libro, con sus fórmulas, y los números del gráfico se guardan juntos como un único paso que puede deshacer. **Cancelar** o **Esc** no cambia nada.

La hoja nunca abre otro fichero ni obtiene nada de la web. Un libro muy grande no se abre como hoja. Si agrega una fila o una columna encima o dentro de las celdas que lee el gráfico, el gráfico las sigue. Si agrega, quita, cambia el nombre o mueve una hoja, o quita las celdas que lee el gráfico, la hoja lo indica y **Listo** espera hasta que lo deshaga.

Las celdas que lee el gráfico se marcan en color, y una línea sobre las celdas las identifica. Para agregar una serie a un gráfico creado aquí, rellene la columna situada justo a la derecha de la última serie, con su nombre arriba y un número debajo. Para agregar un punto, rellene la fila situada justo debajo del último. Elija **Listo** y el gráfico lo incorpora. Para quitar la última serie o el último punto, vacíe su columna o su fila. Un hueco, es decir, una columna o fila vacía intermedia, no se incorpora, y una celda en blanco, o un error como #DIV/0!, es un hueco en el gráfico.

**Seleccionar datos** e **Intercambiar filas y columnas** siguen disponibles para un gráfico creado aquí mientras sus celdas estén juntas de esta forma. Vuelven a crear el libro a partir de los números que contiene el gráfico, de modo que una fórmula se convierte en su resultado (Deshacer la devuelve). Si separa las celdas, por ejemplo al poner una columna entre dos series, **Listo** lo indica primero y le permite volver atrás. Una serie que ocultó con el filtro del gráfico sigue oculta al editar los datos, y la hoja muestra todas sus celdas.

Un gráfico que crea aquí también guarda dentro de su fichero un pequeño libro (un fichero de hoja de cálculo), con las mismas palabras y números, para que otro programa pueda abrir los datos del gráfico. Los textos de un gráfico conservan como máximo 256 caracteres, y un salto de línea u otro carácter de control se convierte en un espacio. Una serie sin nombre se llama **Serie1**, **Serie2**, y así sucesivamente. Cuando el documento ya contiene el mayor número de libros que conserva, la barra de estado indica que un gráfico no pudo conservar su libro, y el gráfico conserva sus números dentro de sí mismo.

## Cambiar su aspecto

Estos comandos están en la pestaña **Formato del gráfico**. Cada uno es un único paso que puede deshacer, y el gráfico conserva sus colores y el resto de su aspecto.

- **Cambiar tipo de gráfico** convierte el gráfico en otro tipo con los mismos números. Al cambiar a un tipo bursátil, las series deben estar en el orden que pide ese tipo; si no lo están, lo indica y deja el gráfico como está.
- **Título del gráfico** muestra u oculta el título. **Editar título del gráfico** cambia su texto.
- **Leyenda** es la clave que indica qué color corresponde a cada serie. Colóquela a la derecha, arriba, a la izquierda o abajo, o quítela.
- **Ejes** muestra u oculta la línea de textos bajo el gráfico (las **categorías**) y la línea de números junto a él (los **valores**), y define un título para cada una. Un gráfico circular no tiene ejes.
- **Líneas de cuadrícula** dibuja líneas tenues sobre el gráfico para ayudar a seguir los números. Las líneas **principales** se sitúan en los números principales del lateral, y las **secundarias** entre ellos.
- **Estilos de gráfico** elige uno de ocho estilos generales.
- **Etiquetas de datos** escribe cada número sobre su columna, punto o porción.

## Agregar líneas de tendencia, barras de error y colores

Seleccione el gráfico. Junto a él aparecen tres botones pequeños, y los mismos comandos están en la pestaña **Formato del gráfico**.

- **Elementos del gráfico** (el botón con el signo más) agrega o quita una parte del gráfico: el título, las etiquetas, una tabla con los números, y más. Su entrada **Línea de tendencia** dibuja una línea a través de los puntos que muestra hacia dónde se dirigen (lineal, exponencial y otros tipos), y puede escribir la ecuación de la línea en el gráfico. Su entrada **Barras de error** dibuja una pequeña barra en cada punto para indicar cuánto puede diferir el número real del que se muestra: una cantidad fija, un porcentaje o una dispersión de los números.
- **Diseños** elige uno de varios esquemas predefinidos de la posición del título, la leyenda y las etiquetas.
- **Colores** cambia los colores en que se dibujan las series. **Estilos** (el botón con el pincel) elige un aspecto general.
- **Filtros de gráfico** (el botón del embudo) oculta una serie sin borrar sus números.
- **Dar formato al gráfico** abre una ventana para el aspecto de una parte: el gráfico completo, el área de trazado o una serie. **Dar formato al eje horizontal** y **Dar formato al eje vertical** definen el intervalo, los pasos y el formato de número de un eje.
- **Selección actual** enumera las partes del gráfico: el área del gráfico, el área de trazado y cada serie. Elija una, y **Dar formato a la selección** abre la ventana de formato en esa parte. **Restablecer para coincidir con el estilo** quita lo que se definió en la parte elegida y devuelve lo que le da el estilo del gráfico. En el caso del área del gráfico, eso significa su relleno, su línea y el color de texto que definió un aspecto (el texto claro del aspecto oscuro vuelve al color de texto del tema). En el caso del área de trazado, son su relleno y su línea. En el caso de una serie, son su color (el que le asigna la opción Colores o el estilo del gráfico), su contorno, sus marcas tal como las tiene ese tipo de gráfico, y los colores de sus puntos; una línea suavizada se mantiene cuando el tipo de gráfico es de ese tipo. No cambia títulos, la leyenda, etiquetas, ejes, líneas de cuadrícula ni datos, y no hace nada en una parte que ya coincide. Es un paso de Deshacer.
- **Datos del gráfico** e **Intercambiar filas y columnas** cambian qué números son las series y cuáles son las categorías.

Cada uno de estos comandos es un paso que puede deshacer.

## Guardar, imprimir y PDF

- Un fichero **.jpub** conserva el gráfico como gráfico, para que pueda abrirlo más tarde y cambiar sus números.
- Un fichero **.pub** no puede contener un gráfico que otros programas abran como gráfico. JeffPub guarda el gráfico como una imagen de él, y le indica cuántos gráficos guardó de esa forma. Conserve una copia **.jpub** si quiere cambiar los números más adelante.
- El **PDF** y la impresión dibujan el gráfico como líneas, formas y texto real, no como una imagen, así que se mantiene nítido a cualquier tamaño.
