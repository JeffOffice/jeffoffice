# Viñetas, numeración y tabulaciones
<!-- keywords: lista con viñetas, lista de viñetas, lista numerada, numeración, viñetas, lista, tabulaciones, tabuladores, regla, carácter de relleno, relleno de puntos, tabulación decimal, sangría francesa, marcadores, listas -->

Una lista coloca cada elemento en su propia línea, marcado con una viñeta o un número. Las tabulaciones alinean el texto en columnas ordenadas, como los precios de una carta.

## Crear una lista

1. Haga clic en un párrafo o seleccione varios.
2. Haga clic en **Inicio > Párrafo > Viñetas** o en **Inicio > Párrafo > Numeración**.

Vuelva a hacer clic en el mismo botón para desactivar la lista. Cada botón también tiene una flecha. La flecha junto a **Viñetas** ofrece ocho símbolos de viñeta. La flecha junto a **Numeración** ofrece siete estilos, como 1. 2. 3., a. b. c., I. II. III. y (1) (2) (3). Elija **Ninguna** para quitar una lista.

Para más opciones, elija **Viñetas y numeración…** en cualquiera de los menús. La ficha **Viñetas** tiene 12 símbolos y un botón **Carácter…** para usar el suyo propio. La ficha **Numeración** tiene un cuadro **Iniciar en**, de modo que una lista puede empezar en 5, por ejemplo.

**Aumentar sangría** y **Disminuir sangría** desplazan los elementos de la lista un nivel hacia dentro o hacia fuera, de 0,6 cm en 0,6 cm. Un elemento desplazado hacia dentro inicia una lista propia bajo el elemento superior: allí los números van a. b. c. (y después i. ii. iii., un nivel más adentro), y las viñetas pasan a círculos (y después a cuadrados). Por ejemplo, seleccione los elementos 2 y 3 de una lista numerada y haga clic en **Aumentar sangría**: pasan a ser a. y b. bajo 1., y el siguiente elemento sigue siendo 2.

## Cambiar el aspecto de las viñetas o los números

Haga clic en una viñeta o un número de una lista (o coloque el cursor en un elemento y pulse **Alt+Mayús+N**, o elija **Seleccionar números** en el menú Numeración o en el menú contextual) para seleccionar las viñetas o los números de ese nivel en el texto. Después elija una fuente, un tamaño o un color, **Aumentar fuente**, **Reducir fuente** o **Borrar formato**. Solo cambian las viñetas o los números, nunca las palabras, y cada cambio es un paso de **Deshacer**. Pulse **Esc**, o haga cualquier otra cosa, para volver a las palabras. Un archivo `.pub` conserva el tamaño, pero no el color de una viñeta ni la fuente de una viñeta redonda, y se lo indica al guardar.

## Escribir una lista

- Escriba `*` o `-` y un espacio al principio de un párrafo para empezar una lista con viñetas.
- Escriba `1.` o `1)` y un espacio para empezar una lista numerada.
- Pulse Intro para el siguiente elemento. Pulse Intro en un elemento vacío para terminar la lista.
- Pulse Retroceso al principio de un elemento para quitar su viñeta.

Para desactivarlo, desmarque **Aplicar formato automático mientras escribe** en la ficha **Revisión** de **Archivo > Opciones** (la ventana **Opciones de JeffPub**).

## Qué son las tabulaciones

Una tabulación es una posición de la línea a la que salta el texto al pulsar la tecla Tab. Si no define ninguna, Tab salta a la siguiente tabulación predeterminada. Están separadas 1,3 cm, contando desde el borde izquierdo del texto, salvo que las cambie (vea **Cambiar las tabulaciones predeterminadas** más abajo). Si el texto que sigue a un Tab no cabe en la línea, el Tab y ese texto pasan juntos al inicio de la línea siguiente, siempre que la primera palabra quepa allí después de la posición de tabulación. Si no cabe, el Tab se queda al final de la línea y el texto empieza la línea siguiente en el margen izquierdo del párrafo. Una tabulación puede ser de cuatro tipos:

- **Izquierda:** el texto empieza en la tabulación.
- **Centrada:** el texto se centra en la tabulación.
- **Derecha:** el texto termina en la tabulación.
- **Decimal:** los puntos decimales se alinean en la tabulación.

Una tabulación también puede tener un carácter de relleno. Es una serie de puntos, guiones, una línea o viñetas que llena el espacio antes de la tabulación. Una línea de menú como «Sopa ....... 4,50 €» es una tabulación derecha con relleno de puntos.

Las tabulaciones pertenecen a los párrafos. Se cuentan desde el borde izquierdo del texto, dentro del margen del cuadro. Las tabulaciones predeterminadas son la excepción: pertenecen a toda la publicación.

## Definir tabulaciones en la regla

1. Haga clic en **Vista > Mostrar > Reglas** si las reglas están ocultas.
2. Haga clic en el texto. La regla muestra en blanco el ancho del texto.
3. Haga clic en la regla donde quiera una tabulación. Aparece una tabulación izquierda.
4. Arrastre una tabulación para moverla. Arrástrela hacia abajo, fuera de la regla, para quitarla.

## Definir tabulaciones en un cuadro de diálogo

1. Haga clic en el párrafo y haga doble clic en la regla. Se abre el cuadro de diálogo **Párrafo** en su ficha **Tabulaciones**. (También puede abrirlo desde **Inicio > Párrafo > Interlineado > Párrafo…** y hacer clic en la ficha **Tabulaciones**).
2. Haga clic en **Agregar** y, después, haga doble clic en la nueva **Posición** para escribir un número.
3. Elija una **Alineación** (izquierda, centrada, derecha o decimal) y un **Carácter de relleno** para la fila.
4. Haga clic en **Aceptar**.

**Eliminar** quita la fila seleccionada. **Borrar todo** quita todas las tabulaciones.

En una celda de tabla, la tecla Tab pasa a la celda siguiente. Vea [Crear y editar tablas](tables).

## Cambiar las tabulaciones predeterminadas

Cuando un párrafo no tiene tabulaciones propias, la tecla Tab salta a la siguiente tabulación predeterminada. Al principio están separadas 1,3 cm, y un solo ajuste las distribuye para todos los párrafos de la publicación.

1. Abra el cuadro de diálogo **Párrafo** y haga clic en su ficha **Tabulaciones**, como se ha descrito antes. No necesita seleccionar ningún texto.
2. Debajo de la lista de tabulaciones, escriba una distancia en **Tabulaciones predeterminadas**. Puede ir de 1 punto a 1.584 puntos (56 cm). El cuadro usa las unidades de medida que eligió en **Archivo > Opciones**, y puede escribir una unidad, como 1 cm.
3. Haga clic en **Aceptar**.

Todo el texto que usa tabulaciones predeterminadas pasa al nuevo espaciado de inmediato, y **Deshacer** restaura el anterior. La publicación conserva este ajuste al guardarla, tanto como archivo JeffPub como en formato .pub. Las tabulaciones que usted define, en la regla o con **Agregar**, se mantienen donde las puso.

## Relacionado

- [Dar formato al texto](formatting-text)
- [Usar estilos](styles)
- [La ficha Inicio](tab-home)
