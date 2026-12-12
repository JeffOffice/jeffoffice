# Seguridad: a qué puede acceder un fichero
<!-- keywords: centro de confianza, seguridad, macros, archivos vinculados, vínculos, imágenes vinculadas, multimedia vinculada, internet, descargado, solo lectura, protegido, vínculos externos, programas, seguro, confianza, aprobaciones, ficheros vinculados -->

Un fichero puede apuntar a otras cosas: ficheros, páginas web, vídeos e incluso programas. La página **Seguridad** es donde decide qué hace JeffCrunch al respecto. Haga clic en **Archivo > Opciones** y, después, en la pestaña **Seguridad**. Haga clic en **Aceptar** para conservar los cambios o en **Cancelar** para descartarlos.

Estas opciones son comunes a todas las aplicaciones de JeffOffice: si cambia una en una aplicación, se modifica en todas. Una fila correspondiente a algo que una aplicación no tiene muestra **No se aplica** y aparece atenuada.

## Macros

Las macros son pequeños programas guardados dentro de un fichero. JeffCrunch las conserva en el fichero, de modo que siguen ahí al guardar, y **nunca las ejecuta**. No hay ninguna opción que las ejecute.

## Ficheros vinculados y vínculos de libros

Se trata de los otros ficheros que un libro de cálculo lee, como los libros de los que obtiene números, llamados **vínculos**, los ficheros que leen sus consultas y los ficheros con los que se crean sus tablas dinámicas. La opción indica qué hace JeffCrunch al abrir un libro que lea algunos de ellos, y al usar **Actualizar** o **Actualizar todo** en sus consultas y tablas dinámicas.

- **Preguntar primero** es la opción habitual. Antes de que JeffCrunch lea uno de esos ficheros, muestra la ruta completa del fichero y pregunta. Haga clic en **Leer el fichero** solo si confía en el origen del libro. **No leer**, el botón predeterminado, no lee nada y deja el libro como estaba. Esta opción pregunta cada vez que abre un libro y, después, una vez por cada fichero. Tras hacer clic en **Leer el fichero** para un fichero, JeffCrunch no vuelve a preguntar por ese mismo fichero en esa ventana, hasta que cierre la ventana.
- **Actualizar siempre** lee un fichero sin preguntar solo si ya ha aceptado que ese mismo libro lea ese mismo fichero. Para cualquier otro fichero, incluido cualquier fichero mencionado en un libro que alguien le acaba de enviar, sigue preguntando primero, del mismo modo.
- **No actualizar nunca** no lee nada al abrir un libro y no muestra ninguna pregunta. Los números que el fichero guardó se mantienen tal cual. Cuando hace clic en **Actualizar** usted mismo, eso es una petición, así que JeffCrunch muestra la pregunta en ese momento. Tras hacer clic en **Leer el fichero**, no vuelve a preguntar por ese mismo fichero en esa ventana.

## Qué se recuerda

Cuando hace clic en **Leer el fichero** o en **Leer los ficheros**, JeffCrunch recuerda esa pareja: este libro y aquel fichero, cada uno por su ruta completa. Solo se recuerda la pareja. Si el libro se mueve o se renombra, se edita para leer otro fichero, o el fichero se sustituye por un acceso directo a otro fichero, JeffCrunch vuelve a preguntar. Un libro que nunca ha guardado no tiene ruta, así que nada sobre él se recuerda después de cerrarlo. JeffCrunch lee exactamente el fichero que mostraba el cuadro: si ese fichero se sustituye por un acceso directo o por otra ubicación mientras el cuadro está abierto, no lee nada y le indica que el fichero ha cambiado.

Las parejas se guardan solo en su propia configuración de este equipo, nunca en un libro, así que un libro no puede añadir ninguna, y quien reciba un libro de usted no recibe ninguna. La configuración guarda una forma codificada de cada ruta, no la ruta en sí. Se conservan hasta 2.000 parejas; cuando hay más, se olvida primero la pareja que se usó hace más tiempo.

**Opciones > Seguridad** muestra cuántas parejas se recuerdan (**Aprobaciones recordadas**). Haga clic en **Olvidar todo** para olvidarlas todas a la vez. No se modifica ningún libro, y cada uno volverá a preguntar la próxima vez.

Un libro que indica «nunca» en su propio **Mensaje de inicio** (**Datos > Editar vínculos**) se deja siempre en paz. Un libro de otro equipo nunca se lee al abrir un fichero, independientemente de lo que elija. Aun así, puede usar **Actualizar valores** en **Editar vínculos** en cualquier momento. Un libro abierto desde una copia que JeffCrunch guardó tras un fallo se trata de la misma manera: no pregunta por ningún fichero y no lee ninguno al abrirse.

## Vínculos a multimedia

Esto no se aplica en JeffCrunch: no tiene vídeos ni sonidos vinculados que reproducir. La fila aparece atenuada.

## Ficheros de internet u otros equipos

Un fichero que ha descargado, o que se encuentra en otro equipo de su red, puede no ser seguro. Esta opción indica cómo lo abre JeffCrunch.

- **Abrir primero como solo lectura** es la opción habitual. El fichero se abre para que pueda leerlo, pero no puede modificarlo. Una barra debajo del fichero lo indica. Haga clic en **Habilitar edición** en la barra para cambiar ese fichero (hasta que cierre el programa). Cuando lo guarde después en el mismo lugar, se quitará la marca de descarga del fichero. También puede usar **Guardar como** para crear una copia, o cambiar esta opción a la siguiente.
- **Abrir normalmente** abre todos los ficheros del mismo modo.

Un fichero que abra con **Abrir como copia**, **Abrir y reparar** o **Abrir como solo lectura** desde la pantalla **Archivo** se abre de esa forma, independientemente de lo que indique esta opción.

## Vínculos que inician un programa

Un vínculo que iniciaría un programa o un script (un fichero que termina en .exe, .bat, .sh, etc.) se **rechaza siempre**. JeffCrunch se lo indica y no se ejecuta nada. Un vínculo a un fichero de otro equipo nunca se sigue sin preguntarle antes. Ninguna opción cambia esto.

## Temas relacionados

- [Cambiar la configuración de JeffCrunch](options)
- [Notas y vínculos](notes-links)
