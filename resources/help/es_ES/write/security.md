# Seguridad: a qué puede acceder un fichero

<!-- keywords: centro de confianza, seguridad, macros, archivos vinculados, vínculos, imágenes vinculadas, multimedia vinculada, internet, descargado, solo lectura, protegido, vínculos externos, programas, seguro, opciones, configuración, archivos de internet, bloqueo, ficheros vinculados, ficheros de internet -->

Un fichero puede apuntar a otras cosas: ficheros, páginas web, vídeos e incluso programas. La página **Seguridad** es donde decide qué hace JeffWrite al respecto. Haga clic en **Archivo > Opciones** y, después, en la ficha **Seguridad**. Haga clic en **Aceptar** para conservar los cambios, o en **Cancelar** para descartarlos.

Estas opciones son comunes a todas las aplicaciones de JeffOffice: si cambia una en una aplicación, cambia en todas. Una fila de algo que una aplicación no tiene dice **No se aplica** y aparece atenuada.

## Macros

Las macros son pequeños programas guardados dentro de un fichero. JeffWrite las conserva en el fichero, de modo que siguen ahí al guardar, y **nunca las ejecuta**. No hay ninguna opción que las ejecute.

## Ficheros vinculados y vínculos a libros de trabajo

Esto no se aplica en JeffWrite, porque no tiene ficheros vinculados que actualizar. La fila aparece atenuada.

## Multimedia vinculada

Esto no se aplica en JeffWrite, porque no tiene vídeos ni sonidos vinculados que reproducir. La fila aparece atenuada.

## Ficheros de internet u otros equipos

Un fichero que descargó, o que está en otro equipo de su red, puede no ser seguro. Esta opción indica cómo lo abre JeffWrite.

- **Abrir primero como solo lectura** es la opción habitual. El fichero se abre para que pueda leerlo, pero no puede modificarlo. Una barra situada debajo del fichero lo indica. Haga clic en **Habilitar edición** en la barra para modificar ese fichero (hasta que cierre el programa). Cuando lo guarde en su sitio, se quita la marca de descarga del fichero. También puede usar **Guardar como** para crear una copia, o cambiar esta opción a la siguiente. Un fichero de texto sin formato (un fichero **.txt** que contiene texto) es la excepción: se abre listo para modificar, porque nada de su contenido puede acceder fuera del fichero. Un documento que solo tenga ese nombre se sigue abriendo para lectura.
- **Abrir normalmente** abre todos los ficheros de la misma manera.

Un fichero que abra con **Abrir como copia**, **Abrir y reparar** o **Abrir como solo lectura** desde la pantalla **Archivo** se abre de esa forma, sea cual sea esta configuración.

## Vínculos que inician un programa

Un vínculo que iniciaría un programa o un script (un fichero que termina en .exe, .bat, .sh, etc.) **siempre se rechaza**. JeffWrite se lo indica y no se ejecuta nada. Un vínculo a un fichero de otro equipo nunca se sigue sin preguntarle antes. Ninguna opción cambia esto.

## Véase también

- [Cambiar la configuración de JeffWrite](options)
- [Vínculos](links)
