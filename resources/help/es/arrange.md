# Mover, alinear, agrupar y superponer objetos
<!-- keywords: panel de selección, ocultar objeto, mostrar objeto, cambiar nombre del objeto, nombre del objeto, seleccionar, mover, cambiar tamaño, girar, voltear, alinear, distribuir, agrupar, desagrupar, capa, traer al frente, enviar al fondo, desplazar, bloquear, duplicar, objetos, orden de apilamiento -->

Cada imagen, cuadro de texto, forma y línea de una página es un objeto. Este tema explica cómo seleccionar, mover, cambiar de tamaño y superponer objetos.

## Seleccionar objetos

- Haga clic en un objeto. Para seleccionar un cuadro de texto, haga clic dentro de él y, a continuación, presione **Esc**.
- Mantenga presionada **Mayús** y haga clic para agregar un objeto a la selección o quitarlo.
- Arrastre un recuadro alrededor de los objetos en una parte vacía de la página. Se seleccionan los objetos que quedan completamente dentro del recuadro.
- Presione **Ctrl+A** para seleccionar todos los objetos de la página. Presione **Tab** para pasar al siguiente objeto.
- **Inicio > Edición > Seleccionar** permite seleccionar a la vez todos los cuadros de texto, imágenes, formas, tablas o textos artísticos.

## Mover y cambiar de tamaño

- Arrastre un objeto para moverlo. Mantenga presionada **Mayús** para moverlo solo en línea recta horizontal o vertical. Mantenga presionada **Alt** para desactivar el ajuste. Mantenga presionada **Ctrl** mientras arrastra para crear una copia.
- Presione las teclas de flecha para desplazar el objeto 0,3 cm. Con **Alt** y una tecla de flecha lo mueve un píxel de pantalla. Puede cambiar la distancia de desplazamiento en **Archivo > Opciones > Avanzadas**.
- Arrastre un controlador cuadrado para cambiar el tamaño. Un controlador de esquina cambia el ancho y el alto a la vez. Un controlador lateral cambia solo una dimensión.
- Cuadros de texto y formas: mantenga presionada **Mayús** mientras arrastra una esquina para conservar las proporciones.
- Las imágenes, los textos artísticos, los iconos y los grupos ya conservan las proporciones al arrastrar una esquina. Mantenga presionada **Mayús** para estirarlos libremente.
- Mantenga presionada **Ctrl** para cambiar el tamaño desde el centro.
- Para valores exactos, escriba en los cuadros **Alto** y **Ancho** del grupo **Tamaño** (en fichas como **Formato de forma**), o haga clic con el botón derecho en el objeto, elija **Formato de objeto…** y use las fichas **Tamaño** y **Diseño**. **Vista > Herramientas > Medidas** abre una pequeña ventana que muestra y establece la posición, el tamaño y el giro.

## Girar y voltear

Arrastre el controlador verde redondeado situado encima de un objeto seleccionado. Mantenga presionada **Mayús** para girar en pasos de 15 grados. También puede hacer clic en **Inicio > Organizar > Girar** y elegir **Girar 90° a la derecha**, **Girar 90° a la izquierda**, **Voltear verticalmente**, **Voltear horizontalmente** o **Más opciones de giro…** para escribir un ángulo.

## Alinear y distribuir

1. Seleccione los objetos.
2. Haga clic en **Inicio > Organizar > Alinear**.
3. Elija Alinear a la izquierda, Centrar, Alinear a la derecha, Alinear arriba, Centrar verticalmente o Alinear abajo.

Con varios objetos seleccionados, se alinean entre sí. Con un solo objeto seleccionado, se alinea con los bordes de la página. Active **Alinear en relación con las guías de márgenes** en el mismo menú para usar las guías de márgenes.

**Distribuir horizontalmente** y **Distribuir verticalmente** reparten tres o más objetos de forma uniforme entre los dos extremos.

## Dar el mismo tamaño a los objetos

1. Seleccione dos o más objetos. Seleccione primero el objeto cuyo tamaño deben tomar los demás.
2. Haga clic en **Inicio > Organizar > Alinear**.
3. Elija **Igualar ancho**, **Igualar alto** o **Igualar ancho y alto**.

Cada uno de los demás objetos toma el ancho y el alto de ese (un objeto girado toma su propio ancho y alto, no los de su contorno girado) y conserva la posición de su esquina superior izquierda. Un objeto bloqueado conserva su propio tamaño. Cada opción es un paso de Deshacer.

## Radio de esquina y punto desde el que cambiar el tamaño

La sección **Tamaño** del panel Formato y **Formato de objeto… > Tamaño** tienen **Cambiar tamaño desde**. Indica el punto del objeto que permanece en su sitio al cambiar el alto o el ancho: una esquina, el centro de un lado o el centro. La opción habitual es **Arriba a la izquierda**. En un objeto girado, el punto permanece donde se ve en la página. Si además escribe una nueva posición, prevalece la posición escrita. En un rectángulo redondeado (y en las formas con una o dos esquinas redondeadas), **Radio de esquina** define lo redondeadas que son las esquinas, en la unidad que use. El valor máximo es la mitad del lado más corto, donde se encuentran las esquinas.

## Duplicar varias veces

Ctrl+D crea una copia, desplazada 12 puntos hacia abajo y hacia la derecha. Para crear más, seleccione los objetos y haga clic en **Inicio > Organizar > Duplicar varias veces…** (o haga clic con el botón derecho en el objeto y elíjalo). En la ventana, establezca:

- **Número de copias**, de 1 a 200. Se crean como máximo 2000 objetos nuevos a la vez, y las copias se detienen antes de la primera que estaría a más de 20 veces el lado mayor de la página, más pequeña que un punto o desplazada más allá de ese límite.
- **Desplazamiento horizontal** y **Desplazamiento vertical**: cuánto se desplaza cada copia respecto a la anterior. Un número negativo la desplaza hacia la izquierda o hacia arriba.
- **Cambio de tamaño de cada copia**, en porcentaje. Por ejemplo, 10 % hace que cada copia sea un 10 % más grande que la anterior, y -10 % hace que cada una sea más pequeña. La esquina superior izquierda de cada copia queda donde la sitúe su desplazamiento.
- **Cambiar gradualmente el color de relleno a**: elija un color, y las copias cambian paso a paso desde el relleno sólido del propio objeto hasta ese color, de modo que la última copia tiene exactamente ese color. Un objeto sin relleno sólido conserva su relleno.

Todas las copias son un solo paso de Deshacer, y las últimas copias quedan seleccionadas.

## Enviar objetos a la página maestra

1. Seleccione los objetos de una página.
2. Haga clic en **Inicio > Organizar > Enviar a la página maestra**.

Los objetos pasan a la página maestra que usa la página, delante de lo que ya haya allí, y tienen el mismo aspecto: permanecen en el mismo lugar de la página. Después, aparecen en todas las páginas que usan la maestra, y se modifican en la página maestra. Para devolverlos, abra la página maestra (**Vista > Vistas > Página maestra**), selecciónelos y haga clic en **Enviar a la página** (el mismo botón); quedan en la página en la que estaba. Los objetos salen de la página, de modo que se muestran en todas las páginas que usan esa maestra, y no solo en esta. Cada acción es un paso de Deshacer. Una página sin página maestra, un objeto bloqueado, un objeto dentro de un grupo (seleccione mejor el grupo completo), un cuadro de texto vinculado a otro y un objeto que va con su página (un gráfico o un objeto incrustado) permanecen donde están, y la barra de estado indica el motivo.

## Agrupar objetos

Un grupo se mueve, cambia de tamaño y gira como un solo objeto.

1. Seleccione dos o más objetos.
2. Haga clic en **Inicio > Organizar > Agrupar** (Ctrl+Mayús+G).

Para separar un grupo, selecciónelo y haga clic en **Desagrupar**. La flecha situada junto a **Desagrupar** ofrece **Volver a agrupar**, que reúne de nuevo el último grupo. Para seleccionar un objeto dentro de un grupo, haga doble clic en él. Presione **Esc** para volver a seleccionar todo el grupo.

## Cambiar el orden de apilamiento

Los objetos se apilan como hojas de papel. Use **Traer adelante** y **Enviar atrás** para mover un objeto un paso. La flecha situada junto a cada botón ofrece **Traer al frente** (Alt+F6) y **Enviar al fondo** (Alt+Mayús+F6). Haga clic con el botón derecho y elija **Orden** para ver las mismas opciones.

## Ver la lista de objetos en el Panel de selección

**Organizar > Panel de selección** abre una lista de todos los objetos de la página, con el que está delante en primer lugar. Resulta útil cuando los objetos se tapan unos a otros.

- Haga clic en un nombre para seleccionar ese objeto.
- Haga doble clic en un nombre, o presione **F2**, para escribir un nuevo nombre para el objeto. Un objeto sin nombre propio muestra su tipo y su número, como Forma 2.
- Desmarque la casilla junto a un nombre para ocultar el objeto. Un objeto oculto no se dibuja en la página, ni en una impresión ni en un PDF, y un clic en la página no lo selecciona. Vuelva a marcar la casilla para mostrarlo. **Mostrar todo** y **Ocultar todo** cambian todas las casillas a la vez.
- Seleccione un nombre y haga clic en **Traer adelante** o **Enviar atrás** para mover el objeto una posición en la lista, o arrastre un nombre hacia arriba o hacia abajo.

Cada una de estas acciones se puede deshacer. El nombre y la marca de oculto se guardan en un archivo .jpub. Un archivo .pub no tiene dónde guardarlos.

## Bloquear un objeto

Haga clic con el botón derecho en un objeto y elija **Bloquear posición y tamaño**. No se puede mover ni cambiar de tamaño, y sus controladores se convierten en marcas rojas de X. Elija de nuevo la opción para desbloquearlo.

## Temas relacionados

- [Ajustar texto alrededor de objetos](wrap)
- [Reglas, guías y ajuste](guides)
- [La ficha Formato de forma](tab-shape-format)
