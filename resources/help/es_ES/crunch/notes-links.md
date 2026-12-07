# Notas, comentarios y vínculos
<!-- keywords: quitar hipervínculos, quitar aspecto de vínculo, mover nota, cambiar tamaño de nota, redimensionar nota, cuadro de nota, restablecer tamaño de nota, teclado, idioma, idioma de revisión, establecer idioma, no comprobar ortografía, traducir, traducción, libretranslate, panel de comentarios, nuevo comentario, responder, resolver, reabrir, hilo, comentario anterior, comentario siguiente, mostrar comentarios, convertir notas en comentarios, convertir comentarios en notas, ortografía, corrector ortográfico, palabra mal escrita, F7, omitir todo, cambiar todo, agregar al diccionario, sinónimos, lista de palabras, nota, notas, comentario, comentarios, pasar el puntero, marca roja, esquina, nueva nota, modificar nota, eliminar nota, mostrar nota, ocultar nota, mostrar todas las notas, vínculo, vínculos, hipervínculo, dirección, página web, correo electrónico, lugar de este libro, Ctrl+K, Ctrl+clic, información en pantalla, abrir vínculo, quitar vínculo, conversación, estadísticas del libro, contar, celdas, fórmulas, gráficos, tablas dinámicas, accesibilidad, texto alternativo, celdas combinadas, archivos recientes, ficheros recientes -->

## Notas

Una **nota** es unas pocas palabras guardadas junto a una celda. Una celda que tiene una nota muestra una pequeña marca roja en su esquina superior derecha. Si sitúa el puntero sobre la celda, la nota aparece junto a ella; si aleja el puntero, desaparece.

Para poner una nota en una celda, selecciónela y use **Revisar > Nueva nota** (o pulse **Mayús+F2**). Escriba las palabras y haga clic en **Aceptar**. En una celda que ya tiene una nota, el mismo comando aparece como **Modificar nota**. Si borra las palabras, la nota desaparece.

- **Eliminar nota** quita las notas de las celdas seleccionadas.
- **Mostrar u ocultar nota** mantiene visible en la hoja, todo el tiempo, la nota de las celdas seleccionadas, en un cuadro junto a cada celda, o vuelve a ocultarla.
- **Mostrar todas las notas** hace lo mismo con todas las notas de la hoja; el mismo botón pasa entonces a llamarse **Ocultar todas las notas**.
- **Nota anterior** y **Nota siguiente** pasan de una celda con nota a la siguiente.
- **Mover o cambiar tamaño de nota** mueve o cambia el tamaño del cuadro de una nota visible con las teclas. Seleccione la celda y use el comando (**Revisar > Notas**, o haga clic con el botón derecho en la celda). Después, las **teclas de flecha** mueven el cuadro 10 píxeles; **Mayús con una flecha** lo hace más ancho, más estrecho, más alto o más bajo en 10 píxeles, y **Ctrl** (**Opción** en un Mac) hace que los pasos sean de 1 píxel. Las combinaciones con Alt o Meta (o Comando, en un Mac) no hacen nada mientras tanto, y cualquier otro comando, un cambio de hoja, un Deshacer o un Rehacer hacen que el cuadro se abandone. **Intro** mantiene el cuadro donde está, como un único paso que puede deshacer, y **Esc** lo abandona. Un lector de pantalla indica la posición del cuadro después de cada tecla, en píxeles con el zoom al 100 % (a qué distancia a la derecha y hacia abajo está de la esquina superior izquierda de la celda, y qué ancho y alto tiene el cuadro). Lo dice al soltar una tecla que mantuvo pulsada, no en cada repetición; también indica cuándo se mantiene o se abandona el cuadro. Un cuadro tiene como máximo 640 píxeles de ancho y 480 de alto, y empieza a menos de 1000 píxeles de su celda, como cuando lo arrastra. Arrastrar el cuadro y sus ocho controladores con el puntero produce el mismo resultado.
- **Restablecer tamaño de nota** devuelve el cuadro de la nota a su tamaño predeterminado: junto a la celda, con el tamaño que necesitan sus palabras.

Cada una de estas acciones es un paso que puede deshacer. Una nota se desplaza con su celda cuando se insertan o eliminan filas o columnas, y cuando se ordenan celdas. **Borrar todo** elimina las notas y los comentarios de las celdas que borra.

Una celda también puede contener una conversación de **comentarios**, con respuestas. Consulte la siguiente parte.

Las notas se pueden guardar en un libro .xlsx, en un libro .ods y en un libro .xls. Un libro abierto desde un fichero .ods o .xls muestra sus notas, y puede agregarlas, modificarlas, moverlas y eliminarlas igual que en un libro .xlsx. La fecha de una nota .ods no se conserva al guardar en JeffCrunch. Una conversación de comentarios guardada como fichero .ods o .xls se convierte en una nota sencilla con sus palabras, y sigue siendo una nota sencilla al abrir ese fichero. Un fichero .xls guarda la distancia de un cuadro hasta su celda con un tamaño fijo, por lo que un cuadro situado muy lejos dentro de una celda ancha puede desplazarse un poco. Un libro abierto desde un fichero de texto no admite notas.

## Comentarios

Un **comentario** es como una nota, pero inicia un **hilo**: otras personas pueden responderle, y una de ellas puede marcar el hilo como **resuelto** cuando la pregunta está contestada. Cada comentario muestra quién lo escribió y cuándo. Una celda con un hilo tiene la misma marca roja que una celda con una nota. Sitúe el puntero sobre la celda para leer el hilo completo, con cada respuesta sangrada bajo el comentario al que responde. Un hilo resuelto empieza con la palabra **Resuelto**.

En la ficha **Revisar**, en el grupo **Comentarios**:

- **Nuevo comentario** (**Ctrl+Mayús+F2**) inicia un hilo en la celda seleccionada. Escriba las palabras y haga clic en **Aceptar**. Funciona en una celda que no tiene nota ni comentarios.
- **Responder** agrega sus palabras al hilo de la celda seleccionada.
- **Resolver hilo** marca el hilo como terminado. El mismo botón pasa entonces a llamarse **Reabrir hilo**, que vuelve a abrirlo.
- **Eliminar comentario** quita los hilos de las celdas seleccionadas.
- **Comentario anterior** y **Comentario siguiente** pasan de una celda con hilo a la siguiente.
- **Mostrar comentarios** abre el panel **Comentarios** junto a la hoja. Muestra cada hilo de la hoja en forma de tarjeta: la celda, cada comentario con su autor y su hora, y los botones **Responder**, **Resolver** o **Reabrir**, y **Eliminar**. **Ir a** lleva a la celda. El panel sigue cada cambio, también el de Deshacer.
- **Convertir notas en comentarios** convierte cada nota sencilla de la hoja en un hilo de un comentario. **Convertir comentarios en notas** convierte cada hilo de nuevo en una nota. Una nota no tiene respuestas, así que los comentarios de un hilo se convierten en una sola nota con todas sus palabras, y JeffCrunch pide confirmación antes de hacerlo con un hilo que tiene respuestas.

Cada una de estas acciones es un paso que puede deshacer.

Los programas que no pueden mostrar hilos muestran en su lugar una nota sencilla. JeffCrunch conserva esa nota, con las palabras del hilo, cada vez que guarda. Los hilos, las respuestas y las personas que las escribieron se mantienen como estaban al guardar el libro y volver a abrirlo. Un hilo con más de 500 comentarios se muestra y se conserva, pero JeffCrunch no le agrega nada ni lo modifica.

Los comentarios se guardan en un libro .xlsx. Un libro abierto desde un tipo de fichero más antiguo, o desde un fichero de texto, conserva sus comentarios solo después de guardarlo como libro .xlsx.

## Vínculos

Un **vínculo** le lleva a otro lugar cuando lo sigue: a una página web, a un fichero, a una dirección de correo electrónico o a un lugar de este libro (una celda, varias celdas o un nombre).

Para poner un vínculo en una celda, selecciónela y use **Insertar > Vínculo** (o pulse **Ctrl+K**). Elija adónde va, escriba la dirección o el lugar (o elija uno de los ficheros que abrió hace poco en **O un fichero reciente**) y, si lo desea, las palabras que debe mostrar la celda y una **información en pantalla**. En una celda que ya tiene un vínculo, el mismo comando aparece como **Modificar vínculo**. **Quitar vínculo** elimina los vínculos de las celdas seleccionadas. **Quitar hipervínculos** (en el menú **Borrar** de la ficha Inicio, y en el menú contextual de una celda con vínculo) quita los vínculos y también el aspecto que el vínculo da a la celda, su color azul y su subrayado, para que ya no parezca un vínculo. El resto de la celda se conserva: su relleno, su formato de número, sus bordes, su alineación y su propia fuente. Una celda que usted puso en azul y subrayada a mano, sin el estilo Hipervínculo, conserva ese aspecto. Ambas acciones son un paso que puede deshacer, y una hoja protegida que no permite vínculos las rechaza.

Los vínculos y su aspecto se guardan con el libro, en todas las formas que admiten vínculos.

Sitúe el puntero sobre una celda con vínculo para ver adónde va. Para seguirlo, mantenga pulsada **Ctrl** y haga clic en la celda, o seleccione la celda y use **Abrir vínculo** del menú contextual. Un clic normal solo selecciona la celda.

JeffCrunch nunca abre nada por sí mismo. Una página web o una dirección de correo electrónico se abre en su programa habitual cuando sigue su vínculo. Un vínculo a un fichero, o a otro tipo de dirección, le pregunta antes. Un vínculo que ejecutaría un script nunca se abre.

Un vínculo se desplaza con su celda cuando se insertan o eliminan filas o columnas, y cuando se ordenan celdas, y se guarda con el libro.

## Estadísticas del libro

**Estadísticas del libro** (ficha **Revisar**) cuenta lo que contiene el libro: cuántas **Hojas** tiene, cuántas **Celdas con datos** (celdas que contienen un número, un texto o una fórmula), cuántas **Fórmulas**, cuántos **Gráficos** y cuántas **Tablas dinámicas**. Las hojas que eliminó no se cuentan. Los mismos datos aparecen en la página **Información** de la ficha Archivo.

## Ortografía

**Ortografía** (ficha **Revisar**, o **F7**) comprueba las palabras de sus celdas de texto, una palabra incorrecta cada vez. Si ha seleccionado más de una celda, solo comprueba esas celdas; si no, comprueba toda la hoja. No revisa fórmulas, números ni fechas.

La ventana muestra la palabra que no está en el diccionario, un cuadro llamado **Cambiar a** con la mejor sugerencia y una lista de otras sugerencias. Elija una sugerencia o escriba la suya, y después elija:

- **Cambiar** pone la nueva palabra en lugar de la incorrecta en esa celda. Cada cambio es un paso que puede deshacer.
- **Cambiar todo** la pone en lugar de la misma palabra en cada celda revisada, como un único paso que puede deshacer.
- **Omitir** deja la palabra tal como está esta vez. **Omitir todo** la deja tal como está en todas partes hasta que cierre JeffCrunch.
- **Agregar** pone la palabra en su propio diccionario, para que nunca vuelva a marcarse. Su diccionario se comparte con las demás aplicaciones de JeffOffice.

**Archivo > Opciones > Revisión** decide si se comprueban las palabras en mayúsculas y las palabras con números. JeffCrunch revisa en el idioma en que se muestra, si tiene un diccionario para él, y en inglés de Estados Unidos si no lo tiene.

Mientras escribe en una celda, una palabra que no está en el diccionario recibe una línea roja ondulada debajo. Haga clic con el botón derecho en la palabra para elegir una corrección, u otra opción como **Omitir todo** o **Agregar al diccionario**. Las celdas de la cuadrícula no se subrayan, y una entrada que empieza por el signo igual nunca se comprueba. Para ver, modificar, importar o exportar su lista de palabras agregadas, y para indicar las palabras que siempre se marcan como incorrectas, haga clic en **Archivo > Opciones > Revisión > Diccionario personalizado**. Sus listas son las mismas en todas las aplicaciones de JeffOffice.

## Establecer el idioma de algunas celdas

La revisión ortográfica comprueba cada celda en su propio idioma. Para cambiarlo, seleccione las celdas y haga clic en **Establecer idioma de revisión** en el grupo **Idioma** de la ficha **Revisar**. Elija el idioma en la lista y haga clic en **Aceptar**. Una celda que no ha marcado se comprueba en el idioma de todo el libro, si ha establecido uno, y si no, en el idioma establecido en **Archivo > Opciones**.

Para establecer el idioma de todo el libro a la vez, active **Usar para todo el libro** en ese cuadro antes de hacer clic en **Aceptar**. Una celda que tiene un idioma propio lo conserva. **Deshacer** anula la elección. **No comprobar ortografía** no se ofrece junto a esta opción, porque esa marca es para las celdas seleccionadas.

Una hoja de cálculo OpenDocument (.ods) conserva el idioma de cada celda y el del libro. Un libro .xlsx también los conserva, en un lugar que otros programas ignoran. Un fichero .xls no tiene lugar para ellos, y un fichero .csv no guarda formatos, así que una copia en cualquiera de esos formatos no conserva el idioma. El aviso al guardar y **Comprobar compatibilidad** se lo indican.

## No comprobar algunas celdas

Hay textos que no deben comprobarse: un código, un nombre o una línea en un idioma inventado. Seleccione las celdas y haga clic en **No comprobar ortografía** en el grupo **Idioma**. **Ortografía** y las líneas rojas onduladas de la celda las omiten. Haga clic de nuevo para volver a revisar las celdas. Un fichero .ods y un libro .xlsx conservan esta marca. Un fichero .xls no.

## Traducir texto

1. Seleccione las celdas, o seleccione parte de las palabras que está escribiendo en una celda. El texto de las celdas seleccionadas se envía una fila por línea.
2. Haga clic en **Traducir** en el grupo **Idioma**.
3. Elija el idioma al que traducir.
4. Haga clic en **Aceptar**.

Entonces su navegador web abre un servicio de traducción llamado LibreTranslate, con su texto. Nada se envía hasta que hace clic en **Aceptar**. Puede cambiar la dirección del servicio en el cuadro, por ejemplo por una que usted mismo gestione. Solo se usan direcciones web seguras (https), y direcciones http de este equipo. Se envían como máximo 5000 letras.

## Sinónimos

**Sinónimos** (ficha **Revisar**, o **Mayús+F7**) busca palabras que significan casi lo mismo que una palabra de una celda. Busca la primera palabra del texto de la celda en la que se encuentra. Escriba otra palabra en **Buscar** y pulse **Intro** para buscar esa en su lugar. Elija una palabra de la lista y haga clic en **Reemplazar**, o haga doble clic en ella. La palabra de la celda se reemplaza, y una primera letra mayúscula se mantiene en mayúscula. **Buscar** busca la palabra que eligió, para seguir una cadena de significados. La lista de palabras funciona en inglés.

## Comprobar accesibilidad

**Comprobar accesibilidad** (ficha **Revisar**) abre una ventana pequeña que enumera lo que en el libro es difícil de usar para algunos lectores, o para que un lector de pantalla (un programa que lee la pantalla en voz alta) lo diga. Cada línea empieza por **Error**, **Advertencia** o **Sugerencia**. Haga clic en una línea para ir a la celda.

Busca:

- Un gráfico o una imagen sin **texto alternativo** (las palabras que dicen lo que muestra). Esto es un error.
- Una tabla sin fila de encabezados, por lo que sus columnas no tienen nombre. Esto es un error.
- **Celdas combinadas**, que son difíciles de recorrer con el teclado. Esto es una advertencia.
- Texto que es difícil de leer sobre el color de fondo, como texto gris claro sobre blanco. JeffCrunch mide cuánto destaca el texto sobre el relleno. El texto pequeño necesita una proporción de al menos 4,5 a 1, y el texto grande (18 puntos, o 14 puntos en negrita) necesita 3 a 1. Indica la primera celda de cada combinación de fuente y relleno. Esto es una advertencia.
- Una hoja que todavía tiene el nombre que se le dio, como Hoja1. Esto es una sugerencia.

Pulse **Volver a comprobar** después de hacer cambios.
