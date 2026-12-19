# Crear formularios con controles de contenido
<!-- keywords: control de contenido, controles de contenido, formulario, formularios, rellenar, texto con formato, control de imagen, cuadro combinado, sección repetible, agregar elemento, texto sin formato, lista desplegable, selector de fecha, calendario, casilla de verificación, título, etiqueta, marcador de posición, bloquear, no se puede eliminar, propiedades -->

Un **control de contenido** es un cuadro de su texto que una persona rellena: una línea de texto, párrafos con formato, una imagen, una opción de una lista, una fecha de un calendario, una casilla de verificación o una sección que se puede repetir. Use los controles para crear un formulario que otros puedan completar sin cambiar el resto del documento.

## Insertar un control

1. Coloque el cursor donde debe ir el control.
2. Elija **Insertar > Control de contenido** y, a continuación, seleccione el tipo:
   - **Texto con formato:** un cuadro para palabras con formato. Si hay párrafos seleccionados, o si el cursor está en un párrafo vacío, el control contiene párrafos completos, incluidas listas y tablas, y al pulsar Entrar se crea un párrafo nuevo dentro del control. Si se crea en un párrafo que ya tiene texto, el control contiene solo las palabras de ese párrafo, y al pulsar Entrar allí, el párrafo se divide en dos controles.
   - **Texto sin formato:** un cuadro para palabras. Muestra el marcador de posición «Escriba texto» hasta que alguien escribe. Si hay palabras seleccionadas, el control se crea alrededor de ellas.
   - **Imagen:** un lugar para una imagen. Muestra «Agregar una imagen» hasta que se inserta una.
   - **Cuadro combinado:** una lista de opciones que también admite lo que escriba. Muestra «Elija o escriba un elemento» hasta que se elige o se escribe uno.
   - **Lista desplegable:** una lista de opciones. Muestra «Elija un elemento» hasta que se elige uno.
   - **Selector de fecha:** una fecha de un calendario. Muestra «Elija una fecha» hasta que se elige una.
   - **Casilla de verificación:** una casilla pequeña que se marca o se desmarca.
   - **Sección repetible:** el párrafo donde está el cursor (o los párrafos seleccionados) pasa a ser el primer elemento de una sección que puede tener más elementos.

Un control tiene un sombreado claro para que vea dónde empieza y termina. Cuando el cursor está en él, aparece un contorno, y su título se muestra en una pestaña encima. Insertar un control es un solo paso que se puede deshacer.

## Rellenar un control

- **Texto con formato:** haga clic en el marcador de posición y escriba. Todo lo que puede hacer en el texto, como negrita, listas y tablas, también puede hacerlo dentro de un control que contiene párrafos.
- **Imagen:** haga clic en el control, o pulse Entrar con el cursor dentro, y elija un fichero de imagen; también puede arrastrar un fichero de imagen sobre el control. Una imagen que se pone en lugar de otra adopta el tamaño de la primera, manteniendo la proporción. Un control de imagen empieza con 2 pulgadas de lado, es decir, unos 5 cm de lado. **Borrar imagen** (en el menú Control de contenido) vuelve a mostrar el marcador de posición.
- **Cuadro combinado:** haga clic en el marcador de posición y escriba, o haga doble clic en el control (o pulse Alt+Flecha abajo con el cursor dentro) y haga clic en un elemento.
- **Sección repetible:** haga clic en el botón **+** al final de la sección, o elija **Agregar elemento**, para añadir un elemento después del último. Cada elemento nuevo es una copia del último con todos sus controles vacíos de nuevo. **Quitar elemento** elimina el elemento donde está el cursor; una sección conserva al menos un elemento y admite como máximo 1000. Con el control de cambios activado, un elemento añadido es una inserción controlada y un elemento quitado es una eliminación controlada, para que un revisor los vea; **Rechazar todos** lo devuelve todo a su estado. Con el control de cambios activado, no se puede agregar ni quitar un elemento en una sección que termina el documento: desactive el control de cambios o ponga un párrafo después de la sección.
- **Texto sin formato:** haga clic en el marcador de posición y escriba. Lo que escriba ocupa su lugar. Pulse Mayús+Entrar para un salto de línea; Entrar no crea un párrafo nuevo dentro de un control.
- **Lista desplegable:** haga clic en el control (o pulse Entrar o Alt+Flecha abajo con el cursor dentro) y haga clic en un elemento. El elemento elegido aparece marcado la próxima vez.
- **Selector de fecha:** haga clic en el control y, a continuación, haga clic en un día del calendario. **Hoy** inserta la fecha de hoy. **Borrar** vuelve a mostrar el marcador de posición.
- **Casilla de verificación:** haga clic en ella, o pulse la barra espaciadora con el cursor dentro, para marcarla o desmarcarla.

Una lista desplegable, un selector de fecha, una casilla de verificación y un control de imagen contienen solo lo que se elige para ellos: no se puede escribir en ellos.

## Cambiar las propiedades de un control

Coloque el cursor en el control y elija **Insertar > Control de contenido > Propiedades**. Puede definir:

- **Título** y **Etiqueta:** el título aparece en la pestaña encima del control. La etiqueta es un nombre corto que otros programas pueden usar para encontrar el control.
- **Elementos de la lista** (lista desplegable y cuadro combinado): Agregar, cambiar el nombre (haga doble clic en un elemento), Quitar, Subir y Bajar. Una lista admite hasta 1000 elementos.
- **Formato de fecha** (selector de fecha): elija un formato o escriba el suyo, como MMMM d, yyyy. El cuadro muestra cómo se ve la fecha de hoy con ese formato.
- **El control no se puede eliminar:** el control permanece, aunque se puede cambiar lo que contiene.
- **El contenido no se puede editar:** el control se puede eliminar, pero no se puede cambiar lo que contiene. Esto incluye escribir, pegar, arrastrar, Buscar y reemplazar, un cambio de ortografía, un nuevo aspecto de las palabras, Copiar formato, los comandos de tabla y aceptar o rechazar un cambio controlado dentro del control. Un cambio dentro del control que se registró antes del bloqueo se resolverá más tarde.
- **No se pueden agregar ni quitar elementos** (sección repetible): Agregar elemento y Quitar elemento no hacen nada, y le indican el motivo. Coloque el cursor en cualquier elemento para ver este cuadro para toda la sección.

Elija **Aceptar** para aplicar los cambios como un solo paso que se puede deshacer.

## Conviene saber

- Un control que contiene párrafos completos mantiene su texto separado de los párrafos que lo rodean. Si no se puede eliminar, o si su contenido no se puede editar, Retroceso y Supr en su borde no hacen nada, porque moverían palabras hacia dentro o hacia fuera del control. Si no tiene bloqueo, al unir un párrafo a través de su borde, el párrafo unido queda en el lado donde está el cursor, y el control conserva sus otros párrafos; un control con un solo párrafo nunca se queda sin ninguno, de modo que el párrafo unido permanece en él.
- Un bloqueo en un control que abarca filas o celdas de tabla completas se conserva en el fichero, pero JeffWrite no lo mantiene. Lo mismo ocurre con un control que empieza con una tabla.
- En un documento protegido para rellenar formularios, el texto es de solo lectura, pero puede rellenar los controles que no estén bloqueados. Escriba en un control de texto, marque una casilla de verificación o elija en un cuadro combinado, una lista desplegable o un selector de fecha. Pulse **Tab** para ir al control siguiente y **Mayús+Tab** para volver. Los controles que contienen párrafos completos, los controles de imagen, las secciones repetibles y los controles con el contenido bloqueado permanecen como están.
- Un documento admite hasta 10 000 controles, y los controles pueden estar anidados hasta 8 niveles de profundidad. Una sección repetible y sus elementos cuentan como controles.
- Los controles de los ficheros de otros programas se muestran y se conservan tal como estaban. Un tipo que JeffWrite no puede crear (como una galería de bloques de creación, una ecuación o un grupo) se conserva en su lugar; puede cambiar su título, su etiqueta y sus bloqueos, pero no su contenido.
- Los controles se guardan en ficheros `.docx`. En otros tipos de fichero, las palabras se conservan, pero el control no. Comprobar compatibilidad lo indica y nombra los tipos sin equivalente: secciones repetibles, controles de imagen y cuadros combinados.
