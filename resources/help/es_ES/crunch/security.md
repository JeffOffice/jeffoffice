# Seguridad: a qué puede acceder un fichero
<!-- keywords: centro de confianza, seguridad, macros, archivos vinculados, vínculos, imágenes vinculadas, multimedia vinculada, internet, descargado, solo lectura, protegido, vínculos externos, programas, seguro, confianza, archivos, aprobaciones, ficheros vinculados, ficheros -->

Un fichero puede apuntar a otras cosas: ficheros, páginas web, vídeos e incluso programas. La página **Seguridad** es donde decide qué hace JeffCrunch con ello. Haga clic en **Archivo > Opciones** y, después, en la pestaña **Seguridad**. Haga clic en **Aceptar** para conservar los cambios, o en **Cancelar** para descartarlos.

Estas opciones son comunes a todas las aplicaciones de JeffOffice: si cambia una en una aplicación, cambia en todas. Una fila de algo que una aplicación no tiene dice **Esto no se aplica** y aparece atenuada.

## Macros

Las macros son pequeños programas guardados dentro de un fichero. JeffCrunch las conserva en el fichero, de modo que siguen ahí al guardar, y **nunca las ejecuta**. No hay ninguna opción que las ejecute.

## Ficheros vinculados y vínculos de libros

Se trata de los otros ficheros que lee un libro de trabajo, como los libros de los que obtiene números, llamados **vínculos**, los ficheros que leen sus consultas y los ficheros con los que se crean sus tablas dinámicas. La opción indica qué hace JeffCrunch al abrir un libro que lee algunos de ellos, y cuando usa **Actualizar** o **Actualizar todo** en sus consultas y tablas dinámicas.

- **Preguntar primero** es la opción habitual. Antes de que JeffCrunch lea uno de esos ficheros, muestra la ruta completa del fichero y pregunta. Haga clic en **Leer el fichero** solo si confía en el origen del libro. **No leer**, el botón predeterminado, no lee nada y deja el libro como estaba. Esta opción pregunta cada vez que abre un libro, y después una vez por cada fichero. Tras hacer clic en **Leer el fichero** para un fichero, JeffCrunch no vuelve a preguntar por ese mismo fichero en esa ventana, hasta que cierre la ventana.
- **Actualizarlas** lee un fichero sin preguntar solo si ya ha dicho que sí a ese mismo libro leyendo ese mismo fichero. Para cualquier otro fichero, incluido un fichero mencionado en un libro que alguien le acaba de enviar, sigue preguntando primero, del mismo modo.
- **No actualizarlas nunca** no lee nada al abrir un libro y no muestra ninguna pregunta. Los números que el fichero guardó se mantienen tal cual. Cuando hace clic en **Actualizar** por su cuenta, eso es una petición, así que JeffCrunch muestra la pregunta en ese momento. Tras hacer clic en **Leer el fichero**, no vuelve a preguntar por ese mismo fichero en esa ventana.

## Qué se recuerda

Cuando hace clic en **Leer el fichero** o en **Leer los ficheros**, JeffCrunch recuerda esa pareja: este libro y aquel fichero, cada uno por su ruta completa. Solo se recuerda la pareja. Si el libro se mueve o se cambia de nombre, se edita para leer otro fichero, o el fichero se sustituye por un acceso directo a otro fichero, JeffCrunch vuelve a preguntar. Un libro que nunca ha guardado no tiene ruta, así que nada sobre él se recuerda tras cerrarlo. JeffCrunch lee exactamente el fichero que mostró el cuadro: si ese fichero se cambia por un acceso directo o por otro lugar mientras el cuadro está abierto, no lee nada y le avisa de que el fichero cambió.

Las parejas se guardan solo en la configuración de su propio equipo, nunca en un libro, así que un libro no puede añadir ninguna, y quien reciba un libro de usted no recibe ninguna. La configuración guarda una forma codificada de cada ruta, no la ruta en sí. Se guardan hasta 2000 parejas; cuando hay más, se olvida primero la pareja que se usó hace más tiempo.

**Opciones > Seguridad** muestra cuántas parejas se recuerdan (**Aprobaciones recordadas**). Haga clic en **Olvidar todo** para olvidarlas todas a la vez. No se modifica ningún libro, y cada uno volverá a preguntar la próxima vez.

Un libro que indica «nunca» en su propio **Aviso de inicio** (**Datos > Editar vínculos**) siempre se deja en paz. Un libro de otro equipo nunca se lee al abrir un fichero, sea cual sea su elección. Aun así, puede usar **Actualizar valores** en **Editar vínculos** en cualquier momento.

## Vínculos a películas y sonidos

Esto no se aplica en JeffCrunch: no tiene películas ni sonidos vinculados que reproducir. La fila aparece atenuada.

## Ficheros de internet u otros equipos

Un fichero que descargó, o que está en otro equipo de su red, puede no ser seguro. Esta opción indica cómo lo abre JeffCrunch.

- **Abrir primero como solo lectura** es la opción habitual. El fichero se abre para que pueda leerlo, pero no puede modificarlo. Una barra bajo el fichero lo indica. Haga clic en **Habilitar edición** en la barra para cambiar ese único fichero (hasta que cierre el programa). Cuando lo guarde en el mismo sitio después, se quita la marca de descarga del fichero. También puede usar **Guardar como** para hacer una copia, o cambiar esta opción a la siguiente.
- **Abrir normalmente** abre todos los ficheros del mismo modo.

Un fichero que abra con **Abrir como copia**, **Abrir y reparar** o **Abrir como solo lectura** desde la pantalla **Archivo** se abre así sea cual sea esta opción.

## Vínculos que inician un programa

Un vínculo que iniciaría un programa o un script (un fichero que termina en .exe, .bat, .sh, etc.) se **rechaza siempre**. JeffCrunch se lo indica, y no se ejecuta nada. Un vínculo a un fichero de otro equipo nunca se sigue sin preguntarle antes. Ninguna opción cambia esto.

## Relacionado

- [Cambiar la configuración de JeffCrunch](options)
- [Notas y vínculos](notes-links)
