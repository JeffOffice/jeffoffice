# Abrir y guardar ficheros de OpenDocument
<!-- keywords: odt, fodt, ott, opendocument, open document, abrir, guardar, guardar como, formato, tipo de archivo, otros programas, documentos de trabajo, compartir, compatibilidad, control de cambios, omitido, plantilla, tipo de fichero -->

JeffWrite abre y guarda texto en formato OpenDocument, el tipo de fichero cuyo nombre termina en **.odt**. Muchos programas gratuitos lo leen y lo escriben, así que es una buena forma de intercambiar un documento con alguien que no usa JeffWrite.

## Abrir un fichero de OpenDocument

Pulse **Ctrl+A**, o haga clic en **Archivo > Abrir**, y elija un fichero:

- **.odt** es un documento.
- **.ott** es una plantilla. Se abre como un documento nuevo creado a partir de ella, de modo que la plantilla no cambia.
- **.fodt** es el mismo tipo de documento guardado en un único fichero XML de texto plano. JeffWrite no escribe ficheros .fodt: si pulsa **Guardar** en uno, le pedirá un nombre nuevo y lo guardará como fichero .odt.

JeffWrite reconoce lo que es un fichero por su contenido, no por su nombre, así que un fichero con una terminación equivocada también se abre. También puede indicar el nombre de un fichero al iniciar JeffWrite, o arrastrarlo al programa desde el administrador de ficheros, como hace con un fichero .docx.

JeffWrite lee el texto y su aspecto, los encabezados, los estilos y los estilos en que se basan, las listas con viñetas y numeradas, las tablas (con celdas combinadas, anchos de columna, bordes, sombreado y tablas dentro de tablas), las secciones y columnas, el tamaño, los márgenes y la dirección de la página, los encabezados y pies de página (primera página, izquierda y derecha), las notas al pie y las notas al final, los campos (números de página, número total de páginas, título, autor, nombre de fichero, referencias cruzadas y números contados), los marcadores, los vínculos, una tabla de contenido, las imágenes, los cuadros de texto, las tabulaciones, los comentarios y los cambios controlados, que aparecen como marcas que puede aceptar o rechazar.

Hay cosas que JeffWrite todavía no puede mostrar: formas dibujadas sin texto, fórmulas, gráficos y otros objetos insertados en el texto. Si un fichero las contiene, JeffWrite le indica cuáles al abrirlo. En ese caso no sobrescribe el fichero: **Guardar** le pedirá un nombre nuevo, para que el original conserve lo que la copia perdió. Un documento protegido con contraseña no se abre. Ábralo en el programa que lo creó y guarde una copia sin la contraseña.

## Guardar un fichero de OpenDocument

Haga clic en **Archivo > Guardar como** y elija **Texto OpenDocument (*.odt)** en la lista de tipos de fichero. Después, **Ctrl+G** guardará de nuevo en el mismo formato.

El fichero conserva lo indicado arriba, con sus comentarios y sus cambios controlados: texto añadido y eliminado, cambios de aspecto y saltos de párrafo añadidos o eliminados. Para algunas cosas el formato no tiene un lugar, y JeffWrite le indica cuáles después de guardar: se guardan tal como están ahora o se omiten. Se trata de cambios controlados en tablas, celdas combinadas o divididas, columnas y configuración de página, así como cambios controlados en encabezados, pies de página y notas (se guardan tal como están ahora); campos de formulario (se guardan como el texto que muestran); ecuaciones (se guardan como texto sin formato); y dibujos, formas, gráficos y objetos incrustados que no se pueden conservar. Si guarda de nuevo tras un cambio que omite algo nuevo, JeffWrite también le avisará de ello, y no repetirá lo que ya le había indicado.

Otros programas que leen OpenDocument abren el fichero sin preguntar si debe repararlo.

## Temas relacionados

- [Abrir, guardar, imprimir y exportar](open-save)
- [Control de cambios: aceptar o rechazar cambios](track-changes)
- [Bienvenido a JeffWrite](start)
