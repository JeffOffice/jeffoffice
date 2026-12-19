# Trabajar con ficheros .pub

<!-- keywords: pub, .pub, archivo pub, abrir pub, guardar pub, convertir, compatibilidad, importar, publicaciones antiguas, otros programas, jpub, formato, fuentes que faltan, copia de seguridad del original, formato de archivo, fichero pub, formato de fichero -->

Un fichero .pub es una publicación creada con otros programas de autoedición. JeffPub abre ficheros .pub creados desde 1998. También puede guardar su trabajo como fichero .pub. El formato propio de JeffPub es .jpub.

## Abrir un fichero .pub

1. Pulse Ctrl+O o haga clic en **Archivo > Abrir**.
2. Haga clic en **Examinar**, elija el fichero .pub y haga clic en **Abrir**.

También puede arrastrar el fichero a la página. El texto, las imágenes, las formas y las tablas se importan, junto con los cuadros de texto vinculados. La mayoría de las páginas se parecen mucho al original, pero no todos los detalles coinciden todavía. Es posible que algunos cuadros de texto terminen una o dos palabras antes o después de como lo hacían antes.

Un fichero .pub puede guardar las fuentes con las que está compuesto su texto. JeffPub las lee al abrir el fichero y las usa para dibujar el texto, de modo que una fuente que su equipo no tiene se muestra tal como la creó el autor. Se usan solo para esa publicación, mientras esté abierta. Nunca se instalan en su equipo y desaparecen al cerrar la publicación. JeffPub conserva las fuentes guardadas y las vuelve a escribir cuando guarda la publicación como fichero .pub o .jpub. Si una fuente está en su equipo, JeffPub usa su propia copia. JeffPub no usa una fuente guardada cuya licencia del fabricante no permita incrustarla, una fuente dañada ni una fuente demasiado grande o que supere el límite de un fichero. En esos casos, y también para una fuente que no está guardada en el fichero ni en su equipo, JeffPub usa en su lugar una fuente abierta parecida. Si JeffPub tiene algo que comunicarle después de abrir el fichero, aparece una nota en la barra de estado de la parte inferior de la ventana.

Si el fichero no se abre, JeffPub indica que puede estar dañado o que usa funciones que todavía no puede leer. Lo mismo ocurre con un fichero que contiene texto o formas, pero ninguno que JeffPub pueda colocar en una página: no se abre como páginas en blanco, para que no sobrescriba el fichero por error, y el fichero se deja tal como estaba.

## Comprobar el resultado

Abrir un fichero implica una conversión, así que revise cada página. Compruebe los saltos de línea, las fuentes y las imágenes. Use el [Comprobador de diseño](design-checker) para encontrar texto que no quepa.

## Guardar como fichero .pub

- Haga clic en **Archivo > Exportar** y, después, en **Guardar como fichero .pub**.
- O bien, haga clic en **Archivo > Guardar como** y elija **Ficheros de publicación .pub (\*.pub)** en **Guardar como tipo**.

Cuando JeffPub guarda un fichero .pub, puede escribir páginas, cuadros de texto y cuadros de texto vinculados, formato de texto, formas, líneas, imágenes, tablas, rellenos, sombras, Texto artístico, estilos, folletos, tarjetas plegadas, sobres, números de página y vínculos. Si algo no tiene forma en .pub, JeffPub le indica cuántos objetos ha omitido. Esos objetos permanecen en su publicación y se conservan si guarda como fichero .jpub. Los comentarios tampoco tienen forma en .pub: JeffPub le indica que los ha omitido y solo se conservan en ficheros .jpub. El tema Comentarios de esta Ayuda da más detalles.

## Proteger el original

Cuando abre un fichero .pub y pulsa Ctrl+S, JeffPub escribe los cambios en ese mismo fichero .pub. Para conservar el original a salvo:

- Active **Crear siempre una copia de seguridad** en **Archivo > Opciones**, en la ficha **Guardar**. JeffPub conservará entonces el fichero anterior con el prefijo «Copia de» seguido de su nombre.
- O bien, empiece con **Archivo > Guardar como** y guarde un fichero .jpub. Un fichero .jpub conserva todo.

Guarde sus ficheros originales hasta que esté seguro de que los nuevos son correctos.

## Temas relacionados

- [Abrir y guardar publicaciones](open-save)
- [Guardar como imagen, página web o libro electrónico](export)
- [Cambiar la configuración de JeffPub](options)
