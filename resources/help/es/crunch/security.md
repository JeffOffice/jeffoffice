# Seguridad: a qué puede acceder un archivo

<!-- keywords: centro de confianza, seguridad, macros, archivos vinculados, vínculos, imágenes vinculadas, multimedia vinculada, internet, descargado, solo lectura, protegido, vínculos externos, programas, seguro, aprobaciones -->

Un archivo puede apuntar a otras cosas: archivos, páginas web, vídeos e incluso programas. La página **Seguridad** es donde decide qué hace JeffCrunch con ellos. Haga clic en **Archivo > Opciones** y, después, en la pestaña **Seguridad**. Haga clic en **Aceptar** para conservar los cambios, o en **Cancelar** para descartarlos.

Estas opciones son comunes a todas las aplicaciones de JeffOffice: si cambia una en una aplicación, el cambio se aplica en todas. Una fila de algo que una aplicación no tiene aparece con el texto **No se aplica** y en gris.

## Macros

Las macros son pequeños programas guardados dentro de un archivo. JeffCrunch las conserva en el archivo, así que siguen ahí al guardar, y **nunca las ejecuta**. No hay ninguna opción que las ejecute.

## Archivos vinculados y vínculos de libros

Esto se refiere a los otros archivos que lee un libro, como los libros de los que toma números (llamados **vínculos**), los archivos que leen sus consultas y los archivos con los que se crean sus tablas dinámicas. La opción determina qué hace JeffCrunch al abrir un libro que lee algunos de ellos, y cuando usa **Actualizar** o **Actualizar todo** en sus consultas y tablas dinámicas.

- **Preguntar primero** es la opción habitual. Antes de que JeffCrunch lea uno de esos archivos, muestra la ruta completa del archivo y pregunta. Haga clic en **Leer el archivo** solo si confía en el origen del libro. **No leer**, el botón predeterminado, no lee nada y deja el libro como estaba. Esta opción pregunta cada vez que abre un libro, y después una vez por cada archivo. Tras hacer clic en **Leer el archivo** para un archivo, JeffCrunch no vuelve a preguntar por ese mismo archivo en esa ventana, hasta que cierre la ventana.
- **Actualizarlas** lee un archivo sin preguntar solo si ya ha confirmado antes que ese mismo libro lea ese mismo archivo. Para cualquier otro archivo, incluido un archivo mencionado en un libro que alguien le acaba de enviar, sigue preguntando primero de la misma manera.
- **No actualizarlas nunca** no lee nada al abrir un libro y no muestra ninguna pregunta. Los números que guardó el archivo se mantienen tal como están. Cuando hace clic en **Actualizar** por su cuenta, eso es una petición, así que JeffCrunch muestra la pregunta en ese momento. Tras hacer clic en **Leer el archivo**, no vuelve a preguntar por ese mismo archivo en esa ventana.

## Qué se recuerda

Cuando hace clic en **Leer el archivo** o en **Leer los archivos**, JeffCrunch recuerda esa pareja: este libro y aquel archivo, cada uno por su ruta completa. Solo se recuerda la pareja. Si el libro se mueve o se renombra, se edita para leer otro archivo, o el archivo se sustituye por un acceso directo a otro archivo, JeffCrunch vuelve a preguntar. Un libro que nunca ha guardado no tiene ruta, así que no se recuerda nada sobre él después de cerrarlo. JeffCrunch lee exactamente el archivo que mostró el cuadro: si ese archivo se cambia por un acceso directo o por otra ubicación mientras el cuadro está abierto, no lee nada y le avisa de que el archivo cambió.

Las parejas se guardan solo en la configuración de su propio equipo, nunca en un libro, así que un libro no puede añadir ninguna, y quien reciba un libro suyo no recibe ninguna. La configuración guarda una forma codificada de cada ruta, no la ruta en sí. Se conservan hasta 2000 parejas; cuando hay más, se olvida primero la pareja que se usó hace más tiempo.

En **Opciones > Seguridad** se muestra cuántas parejas están recordadas (**Aprobaciones recordadas**). Haga clic en **Olvidar todo** para olvidarlas todas a la vez. No se modifica ningún libro, y cada uno volverá a preguntar la próxima vez.

Un libro que indica «nunca» en su propio **Mensaje de inicio** (**Datos > Editar vínculos**) se deja siempre en paz. Un libro de otro equipo nunca se lee al abrir un archivo, sea cual sea su elección. Aun así, puede usar **Actualizar valores** en **Editar vínculos** en cualquier momento. Un libro abierto desde una copia que JeffCrunch guardó tras un fallo se trata de la misma manera: no pregunta por ningún archivo y no lee ninguno al abrirse.

## Vídeos y sonidos vinculados

Esto no se aplica en JeffCrunch, que no tiene vídeos ni sonidos vinculados que reproducir. La fila aparece en gris.

## Archivos de internet u otros equipos

Un archivo que descargó, o que está en otro equipo de su red, puede no ser seguro. Esta opción indica cómo lo abre JeffCrunch.

- **Abrir primero como solo lectura** es la opción habitual. El archivo se abre para que pueda leerlo, pero no se puede modificar. Una barra bajo el archivo lo indica. Haga clic en **Habilitar edición** en la barra para modificar ese archivo (hasta que cierre el programa). Cuando después lo guarde en el mismo lugar, se quita la marca de descarga del archivo. También puede usar **Guardar como** para crear una copia, o cambiar esta opción a la siguiente. Un archivo de texto sin formato (un archivo **.csv**, **.tsv** o **.txt** que contiene texto) es la excepción: se abre listo para modificar, porque nada de su contenido puede llegar fuera del archivo. Sus celdas siguen siendo texto a menos que marque **Leer fórmulas** al abrirlo; si lo marca, una fórmula puede crear un vínculo que solo se abre al hacer clic en él, así que el archivo se abre solo para lectura. Un libro que solo tiene ese nombre, y cualquier archivo que no se lea como texto, sigue abriéndose para lectura.
- **Abrir normalmente** abre todos los archivos de la misma manera.

Un archivo que abra con **Abrir como copia**, **Abrir y reparar** o **Abrir como solo lectura** desde la pantalla **Archivo** se abre de ese modo, sea cual sea esta opción.

## Vínculos que inician un programa

Un vínculo que iniciaría un programa o un script (un archivo que termina en .exe, .bat, .sh, etc.) se **rechaza siempre**. JeffCrunch se lo indica y no se ejecuta nada. Un vínculo a un archivo de otro equipo nunca se sigue sin preguntarle antes. Ninguna opción cambia esto.

## Véase también

- [Cambiar la configuración de JeffCrunch](options)
- [Notas y vínculos](notes-links)
