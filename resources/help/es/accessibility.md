# Lectores de pantalla, alto contraste y texto alternativo
<!-- keywords: accesibilidad, lector de pantalla, narrador, ciego, baja visión, alto contraste, modo oscuro, tema oscuro, contorno de foco, texto alternativo, descripción de imagen, zoom, ampliar, solo teclado, accesibilidad, teclado -->

JeffPub está diseñado para que las personas que usan lectores de pantalla, el teclado o colores de alto contraste también puedan usarlo.

## Lectores de pantalla

Un **lector de pantalla** es un programa que lee en voz alta lo que aparece en la pantalla. JeffPub funciona con lectores de pantalla como Narrador en Windows. Todos los controles tienen un nombre y una descripción. Esto incluye las pestañas de la cinta de opciones, los botones, las galerías y los botones de color, la lista de páginas, la página, los paneles de tareas y la barra de estado.

En todos los cuadros de diálogo, cada cuadro, lista y botón también tiene un nombre: un cuadro con una etiqueta al lado o encima se identifica con esa etiqueta, y un botón que solo muestra una imagen se identifica con su información sobre herramientas. JeffWrite, JeffCrunch y JeffDeck nombran sus controles de la misma manera. Una lista desplegable que solo muestra un símbolo, como un signo de comparación, se lee por su símbolo.

También se leen los objetos de la página. En la página, pulse **Tab** para seleccionar el siguiente objeto: el lector de pantalla indica qué tipo de objeto es y qué contiene, por ejemplo «Cuadro de texto: Oferta de primavera» o «Imagen: un granero rojo», y después dónde está y qué tamaño tiene. Una imagen sin texto alternativo se lee como «Imagen, sin texto alternativo», para que sepa cuáles todavía lo necesitan. Pulse **Intro** para escribir en un cuadro de texto; el lector de pantalla puede leer entonces su texto, la línea o la palabra donde está el cursor y lo que seleccione.

- La lista de páginas lee cada página como «Página 1», «Página 2», etc. Si ha dado nombre a una página, el nombre aparece a continuación, por ejemplo «Página 3, Portada».
- El área de la página se llama «Página». Su descripción le indica las teclas que debe usar: Tab selecciona el siguiente objeto, las teclas de flecha lo mueven, Intro edita su texto y Supr lo elimina.
- Las pestañas se leen como pestañas de la cinta de opciones. Las pestañas que aparecen al seleccionar algo también indican su grupo, por ejemplo Herramientas de imagen.

## Usar el teclado

Puede llegar a la cinta de opciones, a la lista de páginas y a los objetos de la página usando solo el teclado. Pulse F6 para pasar entre la cinta de opciones, la lista de páginas y la página. Pulse Alt para ver las teclas de acceso. Un contorno de color indica qué control tiene el foco. Consulte [Usar JeffPub con el teclado](keyboard).

## Cambiar los colores

- **Claro u oscuro**: haga clic en **Archivo > Opciones** y, en la ficha **General**, establezca **Tema** en **Claro**, **Oscuro** o **Usar la configuración del sistema**. El cambio se aplica de inmediato.
- **Alto contraste**: en Windows, cuando activa un tema de alto contraste, JeffPub lo sigue. Usa los colores que ha elegido Windows y cambia al activar o desactivar el tema.

## Hacer que las imágenes se entiendan mejor

El **texto alternativo** es una descripción breve de una imagen u otro objeto. Los lectores de pantalla lo leen en voz alta. JeffPub también lo incluye en las páginas web y los libros electrónicos que guarde.

1. Haga clic con el botón derecho en la imagen u objeto.
2. Haga clic en **Formato de objeto…**.
3. Haga clic en la ficha **Texto alternativo**.
4. Escriba una descripción en el cuadro **Texto alternativo**.
5. Haga clic en **Aceptar**.

Describa lo que muestra la imagen, en pocas palabras, por ejemplo «Dos niños plantando un árbol». Los iconos y los códigos de barras que inserte reciben texto alternativo por sí solos.

## Comprobar la página

Haga clic en **Revisar > Comprobar accesibilidad** para ver una lista de lo que puede resultar difícil de usar para algunas personas. Además de las imágenes y formas sin texto alternativo, detecta otros cuatro problemas.

- **Texto difícil de leer.** El texto necesita suficiente *contraste* con el fondo: el relleno de su cuadro o el color de página, si el cuadro no tiene relleno. El comprobador calcula el contraste como una relación. Una relación de 4,5 a 1 basta para el texto normal, y de 3 a 1 para el texto grande (18 puntos o más, o 14 puntos o más en negrita). Por ejemplo, el gris #777777 sobre blanco tiene una relación de 4,48 a 1, un poco por debajo, y #767676 tiene 4,54 a 1. Elija un color de texto más oscuro o un fondo más claro. Cuando el texto está sobre una imagen, el comprobador no puede determinar el contraste, así que añade un consejo para comprobarlo a simple vista.
- **Objetos que se leen en otro orden.** Un lector de pantalla y un PDF etiquetado leen los objetos de una página desde el fondo de la pila hasta el frente. Si ese orden no es de arriba abajo y, después, de izquierda a derecha, el comprobador enumera como consejos los objetos que están fuera de lugar. Haga clic en **Orden de lectura** para ver los objetos en el orden en que se leen. Seleccione uno y haga clic en **Leer antes** o **Leer después**, o arrástrelo. Cada movimiento es un paso de Deshacer, y también cambia qué objeto queda delante.
- **Una tabla sin fila de encabezado.** Un lector de pantalla usa la primera fila de una tabla para nombrar sus columnas. Una tabla cuya primera fila no está marcada como fila de encabezado aparece en la lista como advertencia. Haga clic en el problema y, después, en **Usar la primera fila como encabezado** para activar la fila de encabezado. Es un paso de Deshacer.
- **Una tabla con celdas combinadas.** Un lector de pantalla puede perder su posición en una tabla cuando las celdas están combinadas, así que una tabla con una celda combinada aparece como advertencia. Mantenga cada celda de una tabla sin combinar: separe las celdas combinadas o use dos tablas.
- **Un vínculo que no indica adónde lleva.** Un lector de pantalla puede leer los vínculos de una página como una lista, así que el texto de cada vínculo debe indicar la página que abre. Un vínculo cuyo texto es su propia dirección, solo dice «aquí», «haga clic aquí», «leer más» o una palabra similar, o está vacío, aparece en la lista como advertencia. Cambie el texto, por ejemplo por «Nuestro informe anual» en lugar de «haga clic aquí». Los primeros 50 se enumeran uno a uno, y el resto se cuentan en una sola línea.

## Ampliar la página

Acerque la vista para leer texto pequeño. Use los controles de **Zoom** de la barra de estado, mantenga pulsada Ctrl y gire la rueda del ratón, o elija un tamaño en el cuadro **Zoom** de la pestaña **Vista**. El control deslizante de zoom va de aproximadamente el 10 % al 1600 %.

## Temas relacionados

- [Usar JeffPub con el teclado](keyboard)
- [Agregar y ajustar imágenes](pictures)
- [Cambiar la configuración de JeffPub](options)
- [Guardar como imagen, página web o libro electrónico](export)
