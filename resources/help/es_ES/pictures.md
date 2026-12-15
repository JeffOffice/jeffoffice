# Añadir y ajustar imágenes
<!-- keywords: efectos de imagen, sombra, reflexión, iluminado, bordes suaves, bisel, giro 3D, restablecer imagen y tamaño, foto, imagen, insertar imagen, recortar, imagen prediseñada, página PDF, jpg, png, svg, volver a colorear, texto alternativo, título, marcador de posición, administrador de gráficos, imágenes en línea, vincular a archivo, imagen vinculada, insertar y vincular, incrustar, imagen que falta, volver a vincular, fotografía, ilustración, insertar imagen desde archivo, vincular a fichero, insertar imagen desde fichero -->

Una imagen se encuentra dentro de un marco. Puede recortar la imagen, y mover o cambiar el tamaño del marco.

## Insertar una imagen desde un fichero

1. Haga clic en **Insertar > Ilustraciones > Imágenes**.
2. En la ventana **Insertar imagen**, elija un fichero. JeffPub abre ficheros PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO y PDF.
3. Elija **Insertar**, **Vincular a fichero** o **Insertar y vincular** en el cuadro **Insertar como**, que está junto a la lista de ficheros y se puede alcanzar con la tecla Tab. Siempre se elige **Insertar** al abrir la ventana. Consulte «Vincular una imagen a su fichero», más abajo.
4. Haga clic en **Abrir**.

La imagen aparece en el centro de la página. También puede arrastrar un fichero de imagen a la página, lo que siempre usa **Insertar**.

JeffPub lee ficheros de imagen de hasta 256 MB. Un fichero más grande se rechaza, al igual que un fichero vacío o cualquier elemento que no sea un fichero normal en el disco, como un dispositivo o una tubería. El mensaje indica que JeffPub no puede leerlo como imagen.

Si elige varias imágenes a la vez, se colocan como miniaturas en el área de trabajo, el espacio gris junto a la página. Arrastre a la página las que quiera usar.

Si un PDF tiene más de una página, la ventana **Insertar página de PDF** muestra cada una. Elija una y haga clic en **Aceptar**.

Un dibujo (SVG) o una página PDF que tardaría más de unos segundos en dibujarse en JeffPub, como una con un número muy grande de sombras suaves o capas transparentes, no se dibuja. En su lugar aparece un recuadro gris con las palabras «Esta imagen es demasiado compleja para dibujarla.», tanto en la impresión como en los ficheros exportados, y JeffPub lo indica una sola vez en la barra de estado. La imagen no se pierde: permanece en la publicación, y al guardar se conserva exactamente como estaba. Los dibujos que tardan, pero se dibujan, se conservan una vez dibujados, así que volver a mostrarlos es rápido. El Comprobador de diseño enumera cada una («Una imagen es demasiado compleja para dibujarla y se imprimirá como un recuadro gris.»), y antes de imprimir o exportar, JeffPub pregunta una vez indicando cuántas hay, para que pueda cancelar o continuar. En un marco demasiado pequeño para las palabras, solo se muestra el icono de imagen. Una fotografía JPEG que tardaría mucho más en abrirse que una fotografía real, porque está guardada en tantas pasadas (escaneos) o porque es en su mayor parte un fichero muy grande, se trata del mismo modo: se conserva tal cual, aparece como el mismo recuadro gris y no se abre. Una fotografía real está muy por debajo del límite: una fotografía de 100 megapíxeles guardada en 10 pasadas dentro de un fichero de 40 MB se abre, y lo mismo ocurre con fotografías de 24 y 50 megapíxeles similares (el fichero más lento que se admite se abre en unos 3 segundos). Una fotografía en una página PDF se evalúa del mismo modo: una página con una fotografía de tantas pasadas no se dibuja y aparece como el recuadro gris. Una fotografía a todo color de más de unos 100 megapíxeles guardada en varias pasadas necesitaría más de 1 GB de memoria para abrirse, así que tampoco se abre. La cifra más alta de pasadas que usó alguna de las fotos probadas fue 14, y ninguna se rechazó.

## Vincular una imagen a su fichero

**Insertar** coloca una copia de la imagen dentro de la publicación. Esa copia viaja con la publicación, pero una publicación con muchas fotos grandes también crece mucho. Un vínculo mantiene las fotos en sus propios ficheros.

- **Insertar** copia la imagen dentro de la publicación. Es la opción habitual.
- **Vincular a fichero** guarda solo la ubicación del fichero y una vista previa pequeña, de no más de 512 píxeles en su lado más largo. La imagen de la página, y en una impresión, un PDF o un libro electrónico, procede del fichero con calidad completa. Si el fichero se mueve o se elimina, la página muestra la vista previa pequeña.
- **Insertar y vincular** hace ambas cosas. La publicación conserva la imagen completa y el vínculo. Al abrir la publicación, si el fichero ha cambiado, JeffPub lo vuelve a leer y reemplaza su copia.

JeffPub recuerda la ubicación completa del fichero, y también su posición relativa a la publicación, como «la carpeta Fotos junto a ella». Si mueve la publicación y sus imágenes juntas, se usa la segunda referencia, de modo que las imágenes se vuelven a encontrar. Mantenga las carpetas como estaban.

JeffPub abre por sí solo el fichero de una imagen vinculada únicamente si el fichero está en la carpeta de la publicación o en una carpeta dentro de ella. Una imagen vinculada a un fichero situado en cualquier otro lugar muestra su vista previa guardada, borrosa, y aparece marcada como **No actualizada**, hasta que la seleccione y haga clic en **Actualizar vínculo** en el Administrador de gráficos. Así, una publicación que alguien le envíe no puede acceder a su equipo. Para que las imágenes se carguen solas, guárdelas en la carpeta de la publicación.

El **Administrador de gráficos** indica si cada imagen está **Incrustada**, **Vinculada**, **Falta**, **Modificada** o **No actualizada», y tiene botones para actualizar un vínculo, apuntarlo a otro fichero o convertirla en una copia. Consulte [Administrador de gráficos](graphics-manager).

Al guardar una publicación como fichero `.pub`, crear un fichero Empaquetar y llevar o enviarla por correo electrónico, JeffPub incluye cada imagen vinculada completa en el fichero, para que no dependa de ficheros que se quedan atrás. Si un fichero vinculado falta en ese momento, o la imagen está **No actualizada**, se incluye su vista previa pequeña. Un fichero `.pub` que abre nunca tiene vínculos: sus imágenes llegan como copias.

## Añadir un marcador de posición de imagen

Un marcador de posición es un marco vacío que reserva un lugar para una imagen. Haga clic en **Insertar > Ilustraciones > Marcador de posición de imagen**, luego haga doble clic en el marco y elija un fichero. La imagen llena el marco, y los bordes que sobresalen quedan ocultos. Un marcador vacío no se imprime.

## Buscar imágenes gratuitas en línea

Haga clic en **Insertar > Ilustraciones > Imágenes en línea**. El panel **Imágenes en línea** busca en dos bibliotecas gratuitas de imágenes con licencia abierta: Openverse, que incluye muchas colecciones, y Wikimedia Commons, la biblioteca de imágenes de Wikipedia.

1. Elija una biblioteca, escriba lo que busca, por ejemplo «granero rojo», y pulse Intro.
2. Haga clic en una imagen para ver quién la hizo y su licencia. Una licencia es el conjunto de reglas para usar la imagen. La mayoría pide que se cite al autor.
3. Haga clic en **Insertar**. JeffPub coloca la imagen en la página y usa su título como texto alternativo. Si marca **Agregar un crédito debajo de la imagen**, debajo aparece una línea como «Granero rojo» de Pat Lee, CC BY 2.0.

Las palabras de búsqueda se envían a la biblioteca que elija. Compruebe que la licencia de cada imagen se ajusta a cómo la va a usar.

Una búsqueda muestra hasta 24 imágenes. JeffPub solo usa direcciones web seguras (https) de una biblioteca, y omite la imagen cuya dirección no lo sea. Desde Wikimedia Commons, una imagen de más de 1920 píxeles de ancho se obtiene como copia de ese ancho, no como el original subido. Una descarga de más de 50 MB, o una que tarde demasiado, se detiene, y el panel indica que no se pudo descargar o cargar la imagen.

## Recortar una imagen

Recortar oculta los bordes de una imagen.

1. Haga clic en la imagen y después en **Formato de imagen > Recortar > Recortar**.
2. Arrastre un controlador para ocultar parte de la imagen. Arrastre la imagen para deslizarla dentro del marco.
3. Haga clic de nuevo en **Recortar**, o pulse **Esc**.

También en el grupo **Recortar**: **Relación de aspecto** ajusta el marco a una forma como cuadrado, 4 de ancho por 3 de alto, o 16 por 9, alrededor de su centro (la imagen sigue en el mismo lugar de la página); **Ajustar** muestra la imagen completa dentro de su marco; **Rellenar** llena el marco; **Recortar a la forma** recorta a una forma como un óvalo; y **Quitar recorte** vuelve a mostrar la imagen completa.

## Cambiar el aspecto de una imagen

En la pestaña **Formato de imagen**, use el grupo **Ajustar**:

- **Quitar fondo**: elimina el fondo de una imagen, como la pared lisa detrás de una persona o el blanco alrededor de un logotipo. Haga clic en la imagen y después en **Quitar fondo**. JeffPub busca los colores de los bordes de la imagen y tiñe de rosa lo que parece fondo. Si quitó demasiado o muy poco, haga clic en **Marcar áreas para conservar** o **Marcar áreas para quitar** en la pestaña **Quitar fondo** y arrastre sobre la imagen; donde se cruzan dos marcas, gana la que dibujó por último. **Conservar cambios** (o Intro) termina y mantiene el resultado, y **Descartar todos los cambios** (o Esc) lo devuelve todo a su estado anterior. Toda la sesión es un solo paso para deshacer. La imagen nunca se corta: haga clic de nuevo en **Quitar fondo** para seguir marcando, o en **Restablecer imagen** para recuperar la imagen completa. Una imagen muy grande muestra un cuadro con **Cancelar** mientras JeffPub trabaja. Los dibujos hechos con líneas y formas (SVG) y las imágenes animadas no pueden quitarles el fondo. Un fichero .jpub conserva la eliminación para que pueda editarla después. **Restablecer imagen** quita la eliminación hecha aquí; **Cambiar imagen** no está disponible mientras marca. Ir a otra página, eliminar la imagen o guardar termina Quitar fondo y conserva lo que marcó. Un fichero .pub, un PDF, una página web o un libro electrónico guardan solo la imagen terminada, y Comprobar compatibilidad lo indica para .pub. La imagen terminada se guarda con el tamaño con que se muestra, así que puede verse borrosa si otro programa la amplía, y JeffPub la reconstruye desde el original cada vez que guarda aquí.
- **Correcciones**: elija un par de brillo y contraste, de menos 40 a más 40 por ciento, o **Enfocar** o **Suavizar** (25 % y 50 % en cada sentido). **Formato de objeto…**, al final del menú, tiene controles deslizantes.
- **Volver a colorear** también ofrece cinco opciones de **Temperatura**: los valores negativos son más fríos y azulados, y los positivos más cálidos y rojizos.
- **Efectos artísticos**: muestra una pequeña muestra de su imagen con cada efecto (**Desenfocar**, **Lápiz en escala de grises**, **Bordes iluminados** y **Mosaico**). Elija uno para usarlo, o **Sin efecto artístico** para quitarlo. Cada elección es un paso para deshacer, y **Restablecer imagen** lo quita. La imagen en sí nunca se modifica. En un fichero .pub se guarda la imagen terminada, y **Comprobar compatibilidad** indica que el efecto no se puede cambiar allí. Un efecto no retira la imagen original del fichero: **Desenfocar** y **Mosaico** no ocultan nada a quien reciba el fichero, porque el original sigue dentro. Para quitar el original, elija **Archivo**, luego **Información**, luego **Inspeccionar publicación**, y haga clic en **Quitar originales** junto a **Imágenes originales conservadas bajo efectos de imagen**. La imagen conserva entonces solo su aspecto terminado, y **Restablecer imagen** ya no puede recuperar el original. La misma lista tiene **Partes recortadas de imágenes**: una imagen recortada conserva las partes que recortó y que no se ven, y **Quitar partes recortadas** reduce cada imagen a lo que se muestra, de modo que la página se ve exactamente igual (una imagen con efecto se convierte primero en su imagen terminada, y una imagen dibujada más pequeña de lo que está guardada se deja como está, y la lista lo indica). Mientras un efecto se calcula, una imagen con **Desenfocar** o **Mosaico** se muestra como un parche plano de su color medio, nunca como la imagen que oculta, y la presentación, la impresión y el guardado esperan a que termine.
- **Volver a colorear**: convierte la imagen en Escala de grises, Sepia, Lavado, Blanco y negro o un tinte de color de énfasis. **Establecer color transparente** hace transparente el color de la esquina superior izquierda de la imagen.
- **Transparencia…**: difumina toda la imagen.
- **Restablecer imagen**: quita todos los cambios de esta lista, así como el borde, la forma y los efectos de la imagen. El recorte también se quita, de modo que el marco muestra la imagen completa. Haga clic en la flecha junto a él para **Restablecer imagen y tamaño**, que además devuelve la imagen al tamaño que tiene en su fichero.
- **Comprimir imágenes…**: reduce el fichero bajando el detalle a 300, 220 o 96 ppp (píxeles por pulgada). Por defecto cambia todas las imágenes y elimina las áreas recortadas.
- **Convertir en formas**: convierte una imagen SVG (un dibujo hecho de líneas y formas) en formas editables, recortadas donde el dibujo las corta. El texto y las imágenes que contiene no se incluyen.

## Estilos, bordes y efectos de imagen

Use el grupo **Estilos de imagen** de la pestaña **Formato de imagen**:

- La **galería** muestra unos dos docenas de estilos predefinidos: marcos, sombras, reflejos, bordes suaves, formas redondeadas y ovaladas, un giro en el espacio, un iluminado y biseles. Un bisel es un borde inclinado que hace que la imagen parezca en relieve. Cada miniatura muestra sus colores. Haga clic en una para dar a la imagen ese aspecto. Un estilo define a la vez la forma, el borde y los efectos, y sustituye a los que tenía la imagen. El recorte, el tamaño y los colores se mantienen.
- **Borde de imagen** establece el color, el **Grosor** (el grosor de la línea) y los **Guiones** (una línea continua, punteada o discontinua). **Sin contorno** quita el borde.
- **Efectos de imagen** abre **Sombra**, **Reflexión**, **Iluminado**, **Bordes suaves**, **Bisel** y **Giro 3D**. Cada uno tiene opciones predefinidas. Elija una para añadirla. Los demás efectos se mantienen. Elija la primera entrada, como **Sin sombra**, para quitar uno. **Más opciones de efectos…** abre **Formato de objeto**.

Cada cambio es un paso para deshacer.

## Título, texto alternativo e intercambio

- **Formato de imagen > Estilos de imagen > Título** añade un cuadro de texto debajo de la imagen.
- El texto alternativo es una descripción breve para las personas que no pueden ver la imagen, como quienes usan un lector de pantalla. Haga clic con el botón derecho en la imagen, elija **Formato de objeto…**, abra la pestaña **Texto alternativo** y escriba en **Texto alternativo**.
- **Formato de imagen > Insertar > Cambiar imagen** coloca otro fichero en el mismo marco. El marco conserva su tamaño, su posición y su aspecto: el borde, la forma, los efectos y los cambios de color. Si la nueva imagen tiene la misma forma que la anterior, el recorte también se mantiene. Si tiene una forma distinta, llena el marco. Haga clic en la flecha junto a **Cambiar imagen** y elija **Desde el Portapapeles** para usar la imagen que copió en lugar de un fichero; funciona igual, y está desactivado cuando el Portapapeles no contiene ninguna imagen.
- Para intercambiar dos imágenes, arrastre una sobre la otra. Cuando la indicación diga **Suelte para intercambiar las imágenes**, suelte el botón: las imágenes cambian de marco, y el marco que arrastró vuelve a su sitio. También puede mantener pulsada Mayús, hacer clic en ambas y hacer clic en **Intercambiar**. Mantenga pulsada Ctrl mientras arrastra para copiar una imagen en lugar de moverla. Una copia que suelta sobre otra imagen queda donde la puso, y no se intercambia nada.

## Insertar una hoja de cálculo

Una hoja de cálculo es una pequeña cuadrícula de celdas, con números, texto y fórmulas, que se coloca en una página. Para añadirla, haga clic en **Insertar > Tablas > Hoja de cálculo**, luego señale la cuadrícula para elegir cuántas columnas y filas mostrará, y haga clic. También puede usar las teclas de flecha para elegir y pulsar **Intro**. La hoja de cálculo se coloca en el centro de la página y se abre de inmediato, para que pueda empezar a escribir. La cuadrícula ofrece como máximo 10 columnas por 8 filas; una vez insertada, puede escribir más allá de ese tamaño.

Las demás opciones del menú **Hoja de cálculo** son **Hoja en blanco**, que crea una de 7 columnas por 10 filas, y **Desde el Portapapeles**, que inserta una hoja copiada desde JeffWrite, JeffDeck o JeffCrunch. JeffPub guarda una hoja de cálculo en su propio fichero. Un fichero .pub conserva solo su imagen. La inserción y la escritura posterior son dos pasos en la lista de deshacer: deshaga una vez para quitar lo escrito, y otra más para quitar la hoja.

Para mantener el aspecto de una hoja de cálculo, copie un rango en JeffCrunch y use **Desde el Portapapeles**: se conservan las fuentes, los colores, los bordes, los formatos de número, los anchos de columna, los alturas de fila y las celdas combinadas. Las fórmulas se pegan como sus valores. Una hoja de cálculo conserva lo que escribe y los formatos que aplica al guardar el fichero. Un tipo de fichero que no puede conservar una hoja de cálculo guarda solo su imagen, y **Comprobar compatibilidad** lo indica.

## Editar una hoja de cálculo en la página

Una hoja de cálculo pegada en la página como objeto (desde JeffDeck o JeffWrite) se abre en el mismo lugar. Haga doble clic en ella, o selecciónela y pulse **Intro**, y sus celdas aparecen sobre la página, con el cuadro de nombres y la barra de fórmulas encima. Haga clic en una celda y escriba. Para terminar, pulse **Esc**, haga clic en cualquier parte fuera de la hoja de cálculo, o elija un comando de la página (Guardar, Imprimir y los demás comandos de fichero la cierran antes): la página conserva lo que hizo, como un paso que puede deshacer. Mientras la hoja está abierta, la cinta muestra la pestaña **Inicio** propia de la hoja, con sus grupos **Fuente**, **Alineación**, **Número**, **Celdas** y **Edición**, en lugar de las pestañas habituales, y las pestañas habituales vuelven como estaban al terminar. Cortar, Copiar y Pegar de la ventana quedan desactivados mientras tanto, porque actúan sobre la página; pulse **Esc** primero para usarlos allí. Mientras escribe en una celda, **Esc** descarta esa entrada y deja la hoja abierta, y cualquier otra forma de terminar conserva la entrada. Si los cambios no se pueden conservar (el fichero sería demasiado grande), JeffPub lo indica y le permite seguir editando o terminar sin ellos. Una hoja de cálculo girada, volteada o recortada, una situada en una página maestra y una dentro de un grupo no se pueden editar así, y JeffPub indica cuál es el caso. JeffPub todavía no tiene el comando Insertar objeto para hojas de cálculo, y un fichero .pub conserva solo la imagen de la hoja.

## Ver todas las imágenes

Haga clic en **Ver > Mostrar > Administrador de gráficos** para listar todas las imágenes en el panel **Administrador de gráficos**. Seleccione una y haga clic en **Ir a** para ir a ella, en **Guardar como…** para guardar una copia, o en **Reemplazar…** para elegir otro fichero. En las imágenes vinculadas también hay **Actualizar vínculo**, **Cambiar vínculo…** e **Incrustar imagen**. Consulte [Administrador de gráficos](graphics-manager).

## Temas relacionados

- [Administrador de gráficos](graphics-manager)
- [Dibujar formas y líneas](shapes)
- [Mover, alinear, agrupar y ordenar objetos](arrange)
- [La pestaña Formato de imagen](tab-picture-format)
