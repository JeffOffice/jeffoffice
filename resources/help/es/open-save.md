# Abrir y guardar publicaciones
<!-- keywords: abrir, guardar, guardar como, guardar una copia, cerrar, archivos recientes, anclado, tipos de archivo, jpub, cambiar nombre, copia de seguridad, propiedades, información, marcar como final, inspeccionar, historial de versiones, nuevo nombre, copiar, Ctrl+G, solo lectura, abrir como copia, nueva ventana, mis plantillas, guardar como plantilla, reparar, abrir y reparar, dañado, comprobar compatibilidad, guardar de todos modos, no volver a preguntar -->

JeffPub guarda su trabajo en archivos .jpub. También abre y guarda archivos .pub. Consulte [Trabajar con archivos .pub](pub-files).

## Guardar

Presione Ctrl+G, haga clic en el botón **Guardar** de la barra de herramientas rápida o haga clic en **Archivo > Guardar**. La primera vez, JeffPub le pide un nombre y una ubicación. Después, Guardar reemplaza el archivo con su trabajo más reciente.

Un asterisco (*) después del nombre en la barra de título indica que tiene cambios sin guardar. Guarde con frecuencia. Si JeffPub se cierra de forma inesperada, consulte [Recuperar trabajo sin guardar](recover).

Para conservar la última copia guardada de un archivo, active **Crear siempre una copia de seguridad**. Cada vez que guarde, JeffPub copia primero el archivo anterior a otro llamado «Copia de» más su nombre, en la misma carpeta. Si no se puede crear la copia, la aplicación pregunta si desea guardar sin ella. La respuesta predeterminada es No, a menos que diga Sí, y el archivo se mantiene como estaba. Encontrará esta opción en **Archivo > Opciones**, en la pestaña **General**. Todas las aplicaciones de JeffOffice la tienen.

## Guardar con un nombre nuevo

Haga clic en **Archivo > Guardar como** o presione F12. Escriba un nombre, elija **Guardar como tipo** y haga clic en **Guardar**. Las opciones son:

- **Publicación de JeffPub (*.jpub)** es la opción habitual.
- **Archivos de publicación .pub (*.pub)** crea un archivo .pub.
- **PDF (*.pdf)** crea un PDF y deja su publicación como estaba.
- **Plantilla de JeffPub (*.jpub)** añade la publicación a **Mis plantillas**.

Una plantilla de **Mis plantillas** se abre como una publicación nueva que todavía no tiene archivo. **Guardar** le pide un nombre, de modo que la plantilla se conserva igual. Para cambiar una plantilla, ábrala, haga los cambios, haga clic en **Archivo > Guardar como**, elija **Plantilla de JeffPub (*.jpub)** y escriba el nombre de la propia plantilla; JeffPub pide confirmación antes de reemplazarla.

Después de guardar como .jpub o .pub, la barra de título muestra el nombre nuevo y usted sigue trabajando en el archivo nuevo.

## Guardar una copia

Haga clic en **Archivo > Guardar una copia** y elija un nombre. JeffPub escribe la publicación en ese archivo, y usted sigue trabajando en la que tenía abierta. Su nombre y sus cambios sin guardar se mantienen como estaban.

## Abrir

1. Presione Ctrl+A, o haga clic en **Archivo > Abrir**.
2. Haga clic en **Examinar** para elegir un archivo, o haga clic en un nombre en **Anclados** o en **Publicaciones recientes**.

También puede arrastrar un archivo .jpub o .pub a la página. Si su publicación actual tiene cambios sin guardar, JeffPub le pregunta por ellos antes.

Haga clic con el botón derecho en un nombre de la lista para **Anclar a la lista** (queda arriba) o **Quitar de la lista**. Un nombre en gris indica que JeffPub no encuentra ese archivo en este momento. Para cambiar cuántos nombres recientes se muestran, consulte [Cambiar la configuración de JeffPub](options).

## Otras formas de abrir un archivo

En la página **Abrir**, haga clic en **Más formas de abrir**. También puede hacer clic con el botón derecho en un nombre de la lista Recientes.

- **Abrir como solo lectura** abre la publicación solo para leerla. Puede mirar y desplazarse, pero no cambiar nada. La barra de título dice «Solo lectura». Si pulsa **Guardar**, JeffPub le pide un nombre nuevo, de modo que el archivo que abrió no se modifica.
- **La barra superior de un archivo abierto solo para lectura** indica el motivo en una frase y qué hacer a continuación. Empieza por **Solo lectura** y tiene un botón **Guardar una copia**. La frase es una de estas:
  - «Abrió este archivo con Abrir como solo lectura. Para hacer cambios, use Guardar una copia.»
  - «Este archivo procede de Internet u otro equipo. Si confía en él, elija Habilitar edición.» La barra también tiene un botón **Habilitar edición**.
  - ««El autor marcó este archivo como final. Para hacer cambios, vaya a Archivo, Información y elija Marcado como final.»»
  - ««Este archivo está configurado para abrirse siempre como solo lectura. Para hacer cambios, vaya a Archivo, Información y elija Siempre se abre como solo lectura.»»
  - «Este archivo no se puede cambiar aquí. Para hacer cambios, use Guardar una copia.»
- **Abrir como copia** abre la publicación sin archivo propio. **Guardar** pregunta dónde colocarla.
- **Abrir en una nueva ventana** abre el archivo en una ventana propia.
- **Abrir y reparar** sirve para un archivo .jpub dañado, por ejemplo uno que se cortó al copiarlo. JeffPub lee todas las partes del archivo que puede y deja fuera las que no puede leer. La publicación se abre como una copia llamada «Reparada» seguido del nombre, y un mensaje le indica qué se dejó fuera. El archivo dañado no se modifica.

## Cerrar

Haga clic en **Archivo > Cerrar** o presione Ctrl+F4. JeffPub le pregunta si desea guardar los cambios y después le muestra una página en blanco.

## Información: propiedades, Marcar como final, Inspeccionar y versiones

**Archivo > Información** muestra dónde está el archivo, con **Mostrar en la carpeta** y **Copiar ruta**. Muestra datos de su publicación: páginas, tamaño de página, imágenes, palabras y fechas. Escriba en los cuadros para definir **Título**, **Autor**, **Asunto**, **Palabras clave**, **Categorías**, **Comentarios**, **Empresa** y **Responsable**, y haga clic en **Propiedades personalizadas** para propiedades propias. El cambio se guarda con la publicación, y **Ctrl+Z** lo deshace. La página también abre su información empresarial, la **Configuración de impresión comercial** (consulte [Archivos PDF y imprentas](pdf)) y el [Comprobador de diseño](design-checker).

- **Comprobar compatibilidad** indica qué no puede guardar un archivo .pub de su publicación, sin guardar nada: objetos ocultos, algunos estilos de lista y cualquier otro elemento que el escritor de .pub no incluya. Al guardar como archivo .pub, JeffPub muestra la misma lista **antes** de escribir nada. Elija **Guardar de todos modos**, **Guardar como .jpub** (el archivo .jpub se crea junto a él, y no se pierde nada) o **Cancelar**. Marque **No volver a preguntar para este archivo** y JeffPub deja de preguntar por ese archivo hasta que cierre el programa.
- **Siempre abrir como solo lectura** hace que la publicación se abra solo para leer cada vez. La opción se guarda con un archivo .jpub, y la barra de estado lo indica cuando alguien la abre. Para editarla, elija **Siempre se abre como solo lectura** en la misma página. Es un recordatorio y no un bloqueo. Un archivo .pub no puede guardarla (el escritor de .pub no conserva propiedades de este tipo, y JeffPub no la lee de un archivo .pub), así que guarde primero como archivo .jpub. Comprobar compatibilidad la indica para un archivo .pub.
- **Marcar como final** guarda la publicación y después la deja solo para lectura. Cuando alguien la abre, la barra de título indica que es de solo lectura y una nota le dice que se marcó como final. No es un bloqueo: elija **Marcado como final** de nuevo para editarla. Un archivo .pub no puede guardar la marca, así que guarde primero como archivo .jpub.
- **Inspeccionar publicación** muestra lo que contiene el archivo que quizá no quiera compartir, y lo elimina: los comentarios y los nombres de quienes los escribieron, el autor y otros nombres de las propiedades, la información empresarial, la lista de combinación de correspondencia y los objetos guardados en el área de trabajo junto a las páginas.
- **Quitar la información personal de este archivo al guardarlo**, debajo de las tarjetas, quita el autor, la persona que guardó el archivo por última vez, la empresa y el responsable del archivo cada vez que guarda, en un archivo .jpub o .pub. Es la misma casilla que en **Opciones**, y aparece igual en todas las aplicaciones de JeffOffice.
- **Historial de versiones** guarda copias con nombre de la publicación en su equipo. Guarde primero la publicación. Haga clic en **Guardar una versión…** y, después, elija una versión para **Abrir una copia**, **Volver a esta versión** (la publicación tal como está ahora se guarda antes como versión) o **Eliminar**.

Un archivo .jpub no tiene un campo para contraseña, por lo que JeffPub no tiene una tarjeta de contraseña. JeffPub todavía no tiene una comprobación de accesibilidad, así que la página no tiene una tarjeta para ella.

## Si Windows no deja que JeffPub guarde

El Seguridad de Windows puede bloquear que los programas guarden en carpetas como Documentos. En ese caso, JeffPub muestra un mensaje con los pasos para permitirlo. También puede guardar en otra carpeta.

## Relacionado

- [Recuperar trabajo sin guardar](recover)
- [Trabajar con archivos .pub](pub-files)
- [Crear una publicación nueva](create)
- [Cambiar la configuración de JeffPub](options)
