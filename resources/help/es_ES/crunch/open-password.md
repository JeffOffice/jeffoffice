# Abrir libros protegidos con contraseña

<!-- keywords: contraseña, protegido, cifrado, cifrar, abrir, bloqueado, contraseña incorrecta, cancelar, xlsx, xls, ods, protección de archivos, contraseña predeterminada, privado, protección de ficheros -->

Algunos libros se protegen con una contraseña al guardarlos: sin ella, ningún programa puede leer lo que contiene el fichero. Esto es distinto de **Proteger hoja** y **Proteger libro** (véase [Proteger una hoja o el libro](protect)), que solo impiden hacer cambios. Un libro protegido con contraseña no se puede abrir en absoluto hasta que se escribe la contraseña. En esta página se explica cómo abrir uno y cómo crear uno.

## Abrir uno

Abra el fichero como abre cualquier otro: pulse **{key:Open}**, elíjalo o arrástrelo a la ventana. JeffCrunch detecta que el fichero está protegido y pide la contraseña antes de leer nada:

1. Escriba la contraseña en el cuadro que dice **Este fichero está protegido con contraseña.** Las letras se muestran como puntos.
2. Haga clic en **Abrir**.

Si la contraseña no es la correcta, JeffCrunch lo indica y vuelve a pedirla, tantas veces como quiera. Haga clic en **Cancelar** para detenerse: no se abre nada, y los libros que ya tenga abiertos siguen como estaban. Las contraseñas son exactas: las mayúsculas, los espacios y los acentos cuentan.

JeffCrunch no guarda la contraseña en ningún sitio. La mantiene en memoria mientras el libro está abierto, para que **Guardar** pueda volver a proteger el fichero, y la borra al cerrar el libro. La próxima vez que abra el fichero, volverá a pedirla.

## Qué se puede abrir

- **Libros .xlsx y .xlsm** protegidos de cualquiera de las dos formas que el programa original ha usado desde 2007: la más reciente (la clave tiene 128, 192 o 256 bits, y JeffCrunch comprueba además que nadie modificó el fichero después de protegerlo) y la anterior (AES con una clave de 128, 192 o 256 bits).
- **Libros .xls** protegidos de cualquiera de las tres formas de ese formato: el cifrado sencillo de los ficheros más antiguos, el de 40 bits y el más seguro, que usa el servicio de claves del propio equipo.
- **Hojas de cálculo .ods** protegidas con contraseña, de las tres formas en que otros programas las guardan: la más reciente (las versiones recientes cifran todo el fichero con una clave de 256 bits y generan la clave a partir de la contraseña con un método deliberadamente lento y que usa mucha memoria, por lo que abrir este tipo de fichero tarda un poco más), la de 256 bits de las versiones anteriores y la más antigua.

Los ficheros .xls más antiguos tienen límites en la propia contraseña. El cifrado sencillo de los ficheros más antiguos usa solo los primeros 15 caracteres de la contraseña y solo admite letras, dígitos y signos del juego de caracteres occidental (Latín-1): una contraseña con otras letras (como griegas o chinas) nunca se acepta como correcta en ese caso. El de 40 bits admite cualquier letra, pero solo los primeros 16 caracteres. JeffCrunch guarda las copias .xls con contraseña en la forma más segura (la que usa el servicio de claves del equipo, con una clave de 128 bits), porque las otras dos son más débiles. Esa forma usa los primeros 255 caracteres de la contraseña, que pueden ser de cualquier letra.

Algunos ficheros están bloqueados con una contraseña que todo el mundo conoce, para que cualquiera los pueda abrir pero no se modifiquen por accidente. JeffCrunch los abre sin pedir nada.

## Cuando no se puede abrir un fichero

- **«La contraseña no es correcta.»** La contraseña escrita no es la que se usó para proteger el fichero. Vuelva a intentarlo con cuidado con las mayúsculas y los espacios; JeffCrunch no puede recuperar una contraseña perdida.
- **«Este fichero está protegido de una forma que este programa no puede abrir.»** El fichero está bloqueado por algo distinto de una contraseña (por ejemplo, una clave guardada en un certificado), o en una forma que JeffCrunch no lee.
- **«La protección con contraseña de este fichero exige más memoria o tiempo de los que este programa permite, así que no se abre.»** Un fichero de una versión reciente del programa que lo creó establece cuánta memoria y tiempo cuesta comprobar la contraseña. JeffCrunch acepta hasta diez veces lo que establece el programa que lo creó (640 MiB de memoria), para que un fichero diseñado para acaparar el equipo no pueda usarse así. Un fichero creado por ese mismo programa queda muy por debajo de ese límite.
- **«El fichero está dañado o se modificó después de protegerlo.»** La contraseña era correcta, pero el contenido del fichero no es el que se bloqueó: está incompleto, dañado o lo cambió otro programa. Cópielo de nuevo desde el original.

## Guardar con contraseña

Haga clic en **Archivo** y después en **Proteger con contraseña** (o en **Revisar > Proteger con contraseña**), escriba la contraseña dos veces y haga clic en **Proteger**. El libro se guardará protegido la próxima vez que lo guarde: quien abra el fichero deberá escribir la contraseña. Para cambiarla, elija el mismo comando y escriba una nueva; para quitarla, haga clic en **Quitar contraseña** y guarde.

Un libro que abrió con contraseña la conserva mientras está abierto, así que **Guardar** escribe el fichero protegido de nuevo con la misma contraseña. JeffCrunch mantiene la contraseña en memoria solo hasta que cierra el libro, y después la borra. El fichero que abrió con contraseña no queda desprotegido por accidente: una copia guardada como fichero .xls queda protegida con la misma contraseña en la forma más segura de .xls, y una copia guardada como .ods o .ots queda protegida en la forma que describe el estándar OpenDocument, de modo que otros programas que sigan ese estándar puedan abrir la copia con la contraseña. Una copia en texto no se puede proteger, así que JeffCrunch le avisa antes de que la copia no quedará protegida, y puede cancelar.

Use una contraseña larga y guárdela en un lugar seguro: nadie, tampoco nosotros, puede abrir el fichero sin ella.
