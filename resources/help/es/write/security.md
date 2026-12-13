# Seguridad: a qué puede acceder un archivo

<!-- keywords: centro de confianza, seguridad, macros, archivos vinculados, vínculos, imágenes vinculadas, multimedia vinculada, internet, descargado, solo lectura, protegido, vínculos externos, programas, seguro, opciones, configuración, archivos de internet, bloqueo -->

Un archivo puede apuntar a otras cosas: archivos, páginas web, vídeos e incluso programas. La página **Seguridad** es donde decide qué hace JeffWrite al respecto. Haga clic en **Archivo > Opciones** y, después, en la ficha **Seguridad**. Haga clic en **Aceptar** para conservar los cambios, o en **Cancelar** para descartarlos.

Estas opciones son comunes a todas las aplicaciones de JeffOffice: si cambia una en una aplicación, cambia en todas. Una fila de algo que una aplicación no tiene dice **No se aplica** y aparece atenuada.

## Macros

Las macros son pequeños programas guardados dentro de un archivo. JeffWrite las conserva en el archivo, de modo que siguen ahí al guardar, y **nunca las ejecuta**. No hay ninguna opción que las ejecute.

## Archivos vinculados y vínculos a libros de trabajo

Esto no se aplica en JeffWrite, porque no tiene archivos vinculados que actualizar. La fila aparece atenuada.

## Multimedia vinculada

Esto no se aplica en JeffWrite, porque no tiene vídeos ni sonidos vinculados que reproducir. La fila aparece atenuada.

## Archivos de internet u otros equipos

Un archivo que descargó, o que está en otro equipo de su red, puede no ser seguro. Esta opción indica cómo lo abre JeffWrite.

- **Abrir primero como solo lectura** es la opción habitual. El archivo se abre para que pueda leerlo, pero no puede modificarlo. Una barra situada debajo del archivo lo indica. Haga clic en **Habilitar edición** en la barra para modificar ese archivo (hasta que cierre el programa). Cuando lo guarde en su sitio, se quita la marca de descarga del archivo. También puede usar **Guardar como** para crear una copia, o cambiar esta opción a la siguiente. Un archivo de texto sin formato (un archivo **.txt** que contiene texto) es la excepción: se abre listo para modificar, porque nada de su contenido puede acceder fuera del archivo. Un documento que solo tenga ese nombre se sigue abriendo para lectura.
- **Abrir normalmente** abre todos los archivos de la misma manera.

Un archivo que abra con **Abrir como copia**, **Abrir y reparar** o **Abrir como solo lectura** desde la pantalla **Archivo** se abre de esa forma, sea cual sea esta configuración.

## Vínculos que inician un programa

Un vínculo que iniciaría un programa o un script (un archivo que termina en .exe, .bat, .sh, etc.) **siempre se rechaza**. JeffWrite se lo indica y no se ejecuta nada. Un vínculo a un archivo de otro equipo nunca se sigue sin preguntarle antes. Ninguna opción cambia esto.

## Véase también

- [Cambiar la configuración de JeffWrite](options)
- [Vínculos](links)
