# Añadir y ajustar imágenes
<!-- keywords: efectos de imagen, sombra, reflexión, iluminado, bordes suaves, bisel, giro 3D, restablecer imagen y tamaño, foto, imagen, insertar imagen, recortar, imagen prediseñada, página de PDF, jpg, png, svg, volver a colorear, texto alternativo, título, marcador de posición, administrador de gráficos, imágenes en línea, vincular al archivo, imagen vinculada, insertar y vincular, incrustar, imagen que falta, volver a vincular, quitar fondo, eliminar fondo, reemplazar imagen, cambiar imagen, adjuntar, vínculo, archivo, bloquear, relleno, marco, contorno, pegar imagen, arrastrar imagen, ajustar imagen, vincular al fichero, fichero -->

Una imagen se encuentra dentro de un marco. Puede recortar la imagen, y mover o cambiar el tamaño del marco.

## Insertar una imagen desde un fichero

1. Haga clic en **Insertar > Ilustraciones > Imágenes**.
2. En la ventana **Insertar imagen**, elija un fichero. JeffPub abre ficheros PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO y PDF.
3. Elija **Insertar**, **Vincular al fichero** o **Insertar y vincular** en el cuadro **Insertar como**, que está junto a la lista de ficheros y se puede alcanzar con la tecla Tab. Siempre se elige **Insertar** al abrir la ventana. Consulte «Vincular una imagen a su fichero», más abajo.
4. Haga clic en **Abrir**.

La imagen aparece en el centro de la página. También puede arrastrar un fichero de imagen a la página, lo que siempre usa **Insertar**.

JeffPub lee ficheros de imagen de hasta 256 MB. Un fichero más grande se rechaza, y también uno vacío o cualquier cosa que no sea un fichero normal en el disco, como un dispositivo o una tubería. El mensaje indica que JeffPub no puede leerlo como imagen.

Si elige varias imágenes a la vez, se alinean como miniaturas en el área de trabajo, el espacio gris junto a la página. Arrastre a la página las que quiera usar.

Si un PDF tiene más de una página, la ventana **Insertar página de PDF** muestra cada página. Elija una y haga clic en **Aceptar**.

Un dibujo (SVG) o una página de PDF que tardaría en dibujarse más de unos segundos en JeffPub, como uno con un número muy grande de sombras suaves o capas transparentes, no se dibuja. En su lugar aparece un recuadro gris con las palabras «Esta imagen es demasiado compleja para dibujarla.», también al imprimir y en los ficheros exportados, y JeffPub lo indica una vez en la barra de estado. La imagen no se pierde: permanece en la publicación, y al guardar se conserva exactamente como estaba. Los dibujos que tardan pero sí se dibujan se conservan una vez dibujados, así que volver a mostrarlos es rápido. El Comprobador de diseño enumera cada uno («Una imagen es demasiado compleja para dibujarla y se imprimirá como un recuadro gris.»), y antes de imprimir o exportar, JeffPub pregunta una vez indicando cuántos hay, para que pueda cancelar o continuar. En un marco demasiado pequeño para las palabras, solo se muestra el símbolo de imagen.

## Vincular una imagen a su fichero

**Insertar** coloca una copia de la imagen dentro de la publicación. Esa copia va donde vaya la publicación, pero una publicación con muchas fotos grandes también crece mucho. Un vínculo mantiene las fotos en sus propios ficheros.

- **Insertar** copia la imagen en la publicación. Es la opción habitual.
- **Vincular al fichero** guarda solo la ubicación del fichero y una vista previa pequeña, de no más de 512 píxeles en su lado más largo. La imagen de la página, y en una impresión, un PDF o un libro electrónico, se toma del fichero con calidad completa. Si el fichero se mueve o se elimina, la página muestra la vista previa pequeña.
- **Insertar y vincular** hace ambas cosas. La publicación guarda la imagen completa y el vínculo. Al abrir la publicación, si el fichero ha cambiado, JeffPub lo vuelve a leer y sustituye su copia.

JeffPub recuerda la ubicación completa del fichero y también su posición respecto a la publicación, por ejemplo «la carpeta Fotos junto a ella». Si mueve la publicación y sus imágenes juntas, se usa la segunda referencia, de modo que las imágenes se vuelven a encontrar. Mantenga las carpetas como estaban.

JeffPub abre por sí mismo el fichero de una imagen vinculada solo cuando el fichero está en la carpeta de la publicación o en una carpeta dentro de ella. Una imagen vinculada a un fichero situado en cualquier otro lugar muestra su vista previa guardada, borrosa, y aparece marcada como **No actualizada**, hasta que la seleccione y haga clic en **Actualizar vínculo** en el Administrador de gráficos. Así, una publicación que alguien le envíe no puede acceder a su equipo. Para que las imágenes se carguen solas, guárdelas en la carpeta de la publicación.

El **Administrador de gráficos** muestra si cada imagen está **Incrustada**, **Vinculada**, **Falta**, **Modificada** o **No actualizada**, y tiene botones para actualizar un vínculo, apuntarlo a otro fichero o convertirlo en una copia. Consulte [Administrador de gráficos](graphics-manager).

Al guardar una publicación como fichero `.pub`, crear un fichero Empaquetar y llevar o enviarla por correo electrónico, JeffPub incluye cada imagen vinculada completa en el fichero, para que no dependa de ficheros que se queden atrás. Si en ese momento falta un fichero vinculado, o la imagen está **No actualizada**, se incluye en su lugar su vista previa pequeña. Un fichero `.pub` que abra nunca tiene vínculos: sus imágenes se cargan como copias.

## Añadir un marcador de posición de imagen

Un marcador de posición es un marco vacío que reserva un lugar para una imagen. Haga clic en **Insertar > Ilustraciones > Marcador de posición de imagen**, después haga doble clic en el marco y elija un fichero. La imagen llena el marco, y los bordes que sobresalen quedan ocultos. Un marcador de posición vacío no se imprime.

## Buscar imágenes gratuitas en línea

Haga clic en **Insertar > Ilustraciones > Imágenes en línea**. El panel **Imágenes en línea** busca en dos bibliotecas gratuitas de imágenes con licencias abiertas: Openverse, que reúne muchas colecciones, y Wikimedia Commons, la biblioteca de imágenes de Wikipedia.

1. Elija una biblioteca, escriba lo que busca, por ejemplo «granero rojo», y pulse Intro.
2. Haga clic en una imagen para ver quién la creó y su licencia. Una licencia es el conjunto de normas para usar la imagen. La mayoría pide que se cite al autor.
3. Haga clic en **Insertar**. JeffPub coloca la imagen en la página y usa su título como texto alternativo. Con **Agregar un crédito debajo de la imagen** marcada, se añade debajo una línea como «Granero rojo» de Pat Lee, CC BY 2.0.

Las palabras de búsqueda se envían a la biblioteca que eligió. Compruebe que la licencia de cada imagen se ajusta al uso que vaya a darle.

Una búsqueda muestra hasta 24 imágenes. JeffPub usa solo direcciones web seguras (https) de una biblioteca, y deja fuera cualquier imagen cuya dirección no lo sea. Desde Wikimedia Commons, una imagen de más de 1920 píxeles de ancho llega como una copia de ese ancho, no como el original subido. Una descarga de más de 50 MB, o que tarde demasiado, se detiene, y el panel indica que no se pudo descargar ni cargar la imagen.

## Recortar una imagen

Recortar oculta los bordes de una imagen.

1. Haga clic en la imagen y después en **Formato de imagen > Recortar > Recortar**.
2. Arrastre un controlador para ocultar parte de la imagen. Arrastre la imagen para desplazarla dentro del marco.
3. Haga clic de nuevo en **Recortar**, o pulse **Esc**.

También en el grupo **Recortar**: **Relación de aspecto** ajusta el marco a una forma como un cuadrado, 4 de ancho por 3 de alto, o 16 por 9, alrededor de su centro (la imagen se mantiene en su lugar en la página); **Ajustar** muestra la imagen completa dentro de su marco; **Llenar** llena el marco; **Recortar a la forma** recorta a una forma como un óvalo; y **Quitar recorte** vuelve a mostrar la imagen completa.

## Cambiar el aspecto de una imagen

En la ficha **Formato de imagen**, use el grupo **Ajustar**:

- **Quitar fondo**: quita el fondo de una imagen, como la pared lisa detrás de una persona o el blanco alrededor de un logotipo. Haga clic en la imagen y después en **Quitar fondo**. JeffPub localiza los colores a lo largo de los bordes de la imagen y tiñe de rosa lo que parece fondo. Si quitó demasiado o muy poco, haga clic en **Marcar áreas para conservar** o **Marcar áreas para quitar** en la ficha **Quitar fondo** y arrastre sobre la imagen; donde se cruzan dos marcas, gana la que dibujó por último. **Conservar cambios** (o Intro) termina y conserva el resultado, y **Descartar todos los cambios** (o Esc) devuelve todo a su estado original. Toda la sesión es un solo paso para deshacer. La imagen nunca se corta: haga clic de nuevo en **Quitar fondo** para seguir marcando, o en **Restablecer imagen** para recuperar la imagen completa. Una imagen muy grande muestra un cuadro con **Cancelar** mientras JeffPub trabaja. Los dibujos hechos de líneas y formas (SVG) y las imágenes animadas no pueden perder su fondo. Un fichero .jpub conserva la eliminación para que pueda editarla de nuevo. **Restablecer imagen** quita la eliminación hecha aquí; **Cambiar imagen** no está disponible mientras marca. Ir a otra página, eliminar la imagen o guardar termina Quitar fondo y conserva lo que marcó. Un fichero .pub, un PDF, una página web o un libro electrónico solo contienen la imagen terminada, y Comprobar compatibilidad lo indica para .pub. La imagen terminada se guarda con el tamaño con que se muestra, así que puede verse borrosa si otro programa la amplía, y JeffPub la reconstruye desde el original cada vez que guarda aquí.
- **Correcciones**: elija un par de brillo y contraste, de menos 40 a más 40 por ciento, o **Enfocar** o **Suavizar** (25 % y 50 % en cada sentido). **Formato de objeto…**, al final del menú, tiene deslizadores.
- **Volver a colorear** también ofrece cinco opciones de **Temperatura**: los valores negativos son más fríos y azulados, los positivos más cálidos y rojizos.
- **Efectos artísticos**: muestra una pequeña muestra de su imagen con cada efecto (**Desenfocar**, **Lápiz en escala de grises**, **Bordes iluminados** y **Mosaico**). Elija uno para usarlo, o **Sin efecto artístico** para quitarlo. Cada elección es un paso para deshacer, y **Restablecer imagen** lo quita. La imagen original nunca se modifica. En un fichero .pub se guarda la imagen terminada, y **Comprobar compatibilidad** indica que allí el efecto no se puede cambiar. Un efecto no saca la imagen original del fichero: **Desenfocar** y **Mosaico** no ocultan nada a quien reciba el fichero, porque el original sigue dentro. Para quitar el original, elija **Archivo**, después **Información**, después **Inspeccionar publicación**, y haga clic en **Quitar originales** junto a **Imágenes originales conservadas bajo efectos de imagen**. La imagen conserva entonces solo su aspecto terminado, y **Restablecer imagen** ya no puede recuperar el original. La misma lista tiene **Partes recortadas de imágenes**: una imagen recortada conserva las partes que recortó y que no se ven, y **Quitar partes recortadas** reduce cada imagen a lo que se muestra, de modo que la página se ve exactamente igual (una imagen con efecto primero se convierte en su imagen terminada, y una imagen que se dibuja más pequeña de lo que está almacenada se deja como está, y la lista lo indica). Mientras un efecto aún se calcula, una imagen con **Desenfocar** o **Mosaico** se muestra como una mancha plana de su color medio, nunca como la imagen que oculta, y la presentación de diapositivas, la impresión y el guardado esperan a que termine.
- **Volver a colorear**: convierta la imagen en Escala de grises, Sepia, Lavado, Blanco y negro, o un tinte de énfasis. **Establecer color transparente** hace transparente el color de la esquina superior izquierda de la imagen.
- **Transparencia…**: atenúa toda la imagen.
- **Restablecer imagen**: quita todos los cambios de esta lista, así como el borde, la forma y los efectos de la imagen. También se quita el recorte, de modo que el marco muestra la imagen completa. Haga clic en la flecha junto a él para **Restablecer imagen y tamaño**, que además devuelve la imagen al tamaño que tiene en su fichero.
- **Comprimir imágenes…**: reduce el fichero bajando el detalle a 300, 220 o 96 ppp (píxeles por pulgada). De forma predeterminada cambia todas las imágenes y elimina las áreas recortadas.
- **Convertir en formas**: convierte una imagen SVG (un dibujo hecho de líneas y formas) en formas editables, recortadas donde el dibujo las corta. El texto y las imágenes que contiene no se incluyen.

## Estilos, bordes y efectos de imagen

Use el grupo **Estilos de imagen** de la ficha **Formato de imagen**:

- La **galería** muestra unas dos docenas de aspectos predefinidos: marcos, sombras, reflexiones, bordes suaves, formas redondeadas y ovaladas, un giro en el espacio, un iluminado y biseles. Un bisel es un borde inclinado que hace que la imagen parezca en relieve. Cada miniatura muestra sus colores. Haga clic en una para dar ese aspecto a la imagen. Un estilo define a la vez la forma, el borde y los efectos, y reemplaza los que tenía la imagen. El recorte, el tamaño y los colores se mantienen.
- **Borde de imagen** define el color, el **Grosor** (qué grueso es la línea) y los **Guiones** (una línea continua, punteada o discontinua). **Sin contorno** quita el borde.
- **Efectos de imagen** abre **Sombra**, **Reflexión**, **Iluminado**, **Bordes suaves**, **Bisel** y **Giro 3D**. Cada uno tiene opciones predefinidas. Elija una para añadirla. Los demás efectos se mantienen. Elija la primera entrada, como **Sin sombra**, para quitar uno. **Más opciones de efectos…** abre **Formato de objeto**.

Cada acción es un paso para deshacer.

## Título, texto alternativo e intercambio

- **Formato de imagen > Estilos de imagen > Título** añade un cuadro de texto debajo de la imagen.
- El texto alternativo es una descripción breve para las personas que no pueden ver la imagen, como quienes usan lectores de pantalla. Haga clic con el botón derecho en la imagen, elija **Formato de objeto…**, abra la ficha **Texto alternativo** y escriba en **Texto alternativo**.
- **Formato de imagen > Insertar > Cambiar imagen** coloca otro fichero en el mismo marco. El marco mantiene su tamaño, su lugar y su aspecto: el borde, la forma, los efectos y los cambios de color. Si la nueva imagen tiene la misma forma que la anterior, el recorte también se mantiene. Si tiene otra forma, llena el marco.
- Para intercambiar dos imágenes, arrastre una sobre la otra. Cuando la indicación diga **Suelte para intercambiar las imágenes**, suelte: las imágenes cambian de marco, y el marco que arrastró vuelve a su lugar. También puede mantener pulsada Mayús, hacer clic en ambas y hacer clic en **Intercambiar**. Mantenga pulsada Ctrl mientras arrastra para copiar una imagen. Una copia que suelta sobre otra imagen se queda donde la puso, y no se intercambia nada.

## Ver todas las imágenes

Haga clic en **Vista > Mostrar > Administrador de gráficos** para listar cada imagen en el panel **Administrador de gráficos**. Seleccione una y haga clic en **Ir a** para llegar a ella, en **Guardar como…** para guardar una copia, o en **Reemplazar…** para elegir otro fichero. Para las imágenes vinculadas también tiene **Actualizar vínculo**, **Cambiar vínculo…** e **Incrustar imagen**. Consulte [Administrador de gráficos](graphics-manager).

## Temas relacionados

- [Administrador de gráficos](graphics-manager)
- [Dibujar formas y líneas](shapes)
- [Mover, alinear, agrupar y ordenar objetos en capas](arrange)
- [La ficha Formato de imagen](tab-picture-format)
