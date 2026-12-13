# Abrir, guardar, imprimir y exportar
<!-- keywords: fuentes en el archivo, fuentes incrustadas, fuente que falta, libro electrónico, ebook, epub, lector electrónico, capítulos, índice, contenido, página web, html, guardar como página web, página web filtrada, correo electrónico, eml, marcadores, marcadores de pdf, mayús+f5, última edición, donde se quedó, plantillas integradas, galería, carta, carta de presentación, carta comercial, currículum, factura, orden del día, notas de reunión, volante, informe, memorando, manuscrito, boletín, abrir, guardar, guardar como, docx, doc, dot, odt, opendocument, rtf, archivos antiguos, plantilla, dotx, recientes, anclar, nuevo, cerrar, imprimir, pdf, exportar, recuperar, recuperación automática, sin guardar, bloqueo, pantalla archivo, formatos de archivo, guardar una copia, solo lectura, abrir como copia, nueva ventana, copia de seguridad, mis plantillas, guardar como plantilla, ott, reparar, abrir y reparar, dañado, contraseña, cifrar, proteger con contraseña, fuentes en el fichero, ficheros antiguos, pantalla fichero, formatos de fichero -->

Haga clic en **Archivo**, en la parte superior izquierda, para ver la pantalla Archivo. Tiene páginas para Nuevo, Abrir, Imprimir y Exportar, y comandos para Guardar y Guardar como. Pulse **Esc** para volver al documento.

## Iniciar un documento nuevo

Pulse **Ctrl+N**, o haga clic en **Archivo > Nuevo** y después en **Documento en blanco**. Se abre un documento nuevo en su propia ventana. Si la ventana en la que está está vacía y nunca se ha guardado, el documento nuevo ocupa su lugar.

## Abrir un documento

Pulse **Ctrl+O**, o haga clic en **Archivo > Abrir**. Haga clic en **Examinar** para elegir un fichero. JeffWrite abre estos tipos de fichero:

- **.docx** es un documento.
- **.dotx** es una plantilla. Una plantilla se abre como un documento nuevo creado a partir de ella, de modo que la plantilla no cambia.
- **.docm** y **.dotm** son un documento y una plantilla que pueden contener **macros**, pequeños programas que acompañan a un fichero. JeffWrite nunca las ejecuta, y las conserva tal como estaban cuando guarda como .docm o .dotm. Si guarda como .docx o .odt, las macros se omiten y JeffWrite se lo indica.
- **.txt** es texto sin formato, solo las palabras. Al abrirlo, JeffWrite lo lee de inmediato si es ASCII o Unicode simple. Si no lo es, JeffWrite le pregunta con qué codificación debe leerlo y muestra las primeras líneas, para que compruebe que las letras se ven bien. Una **codificación** es la forma en que un fichero guarda las letras, como UTF-8 o Windows 1252. Al guardar como .txt, elige la codificación y los finales de línea, y el fichero conserva solo las palabras: sin fuentes, imágenes ni líneas de tabla.
- **.html** y **.htm** son páginas web. JeffWrite lee las palabras, los títulos, la negrita, la cursiva, el subrayado, los colores, las listas y las tablas. Las viñetas y los números de las listas se importan como marcas escritas, y las imágenes y los vínculos se omiten. Nunca descarga nada de internet e ignora los scripts. Una página web nunca se sobrescribe: **Guardar** pide un nombre nuevo y guarda un fichero .docx. Para crear una página web, consulte **Guardar como página web** más abajo.
- **.doc** y **.dot** son los tipos antiguos de documento y plantilla. JeffWrite los lee y guarda lo que haga con ellos como un fichero .docx nuevo.
- **.odt**, **.ott** y **.fodt** son ficheros OpenDocument. JeffWrite lee los tres. Guarda ficheros .odt, y guarda lo que haga con un fichero .ott o .fodt como un fichero .odt nuevo. Consulte [Abrir y guardar ficheros OpenDocument](open-odt).
- **.rtf** es formato de texto enriquecido. JeffWrite lo lee y lo guarda. Consulte [Abrir ficheros RTF](open-rtf).

La página **Abrir** también muestra los documentos que abrió o guardó recientemente. Haga clic en uno para abrirlo. Haga clic con el botón derecho en uno para anclarlo al principio de la lista, o quitarlo de ella.

Si un fichero tiene partes que JeffWrite todavía no puede editar, como el diseño de una tabla o un encabezado, las conserva. Consulte [Bienvenido a JeffWrite](start). Si una parte del fichero no se puede leer en absoluto, JeffWrite le indica lo que omitió. Entonces no guarda sobre ese fichero: Guardar pide un nombre nuevo, para que el original conserve lo que la copia perdió.

## Guardar un documento

Pulse **Ctrl+S** para guardar. La primera vez, JeffWrite pide un nombre. **Guardar como** (F12) guarda una copia con un nombre nuevo. Elija **Plantilla (*.dotx)** para guardar una plantilla, **Documento habilitado para macros (*.docm)** para conservar las macros, **Texto sin formato (*.txt)** para guardar solo las palabras, o **Formato de texto enriquecido (*.rtf)** para un fichero que puedan leer otros programas. Un fichero que procede de un tipo de fichero antiguo siempre se guarda con un nombre nuevo, para que el fichero antiguo nunca se sobrescriba.

## Guardar una copia

Haga clic en **Archivo > Guardar una copia**. Elija un nombre. JeffWrite escribe el documento en ese fichero, y usted sigue trabajando en el documento que tenía. Su nombre y sus cambios sin guardar siguen como estaban. Es útil cuando quiere enviar una versión a alguien y seguir escribiendo.

## Conservar una copia de seguridad

Haga clic en **Archivo > Opciones** y, en la página **General**, active **Crear siempre una copia de seguridad**. Cada vez que guarde, JeffWrite copia primero el fichero anterior en otro llamado «Copia de» más su nombre, en la misma carpeta. Si no se puede crear la copia, JeffWrite pregunta si desea guardar sin ella. La respuesta es No, salvo que diga Sí, y el fichero se queda como estaba. Así puede volver a la última versión guardada.

## Guardar como plantilla

Una plantilla es un documento que usa como punto de partida. Haga clic en **Archivo > Guardar como plantilla** y escriba un nombre. La plantilla se guarda en **Mis plantillas**, y el documento que está escribiendo no cambia. En **Guardar como** también puede elegir **Plantilla (*.dotx)** o **Plantilla de texto OpenDocument (*.ott)** para guardar un fichero de plantilla donde quiera.

Para empezar un documento nuevo a partir de su plantilla, haga clic en **Archivo > Nuevo**. Sus plantillas aparecen en **Mis plantillas**. Haga clic en una. Se abre un documento nuevo con el texto y los estilos de la plantilla. Para quitar una plantilla de la lista, haga clic con el botón derecho sobre ella y elija **Quitar de Mis plantillas**.

## Otras formas de abrir un fichero

En la página **Abrir**, haga clic en **Más formas de abrir**. También puede hacer clic con el botón derecho en un nombre de la lista de recientes. Cada forma pide un fichero, o usa el que ha seleccionado:

- **Abrir como solo lectura** abre el fichero solo para leerlo. Puede mirar, desplazarse, buscar y copiar, pero no puede cambiar nada. La barra de título dice «Solo lectura». Si pulsa **Guardar**, JeffWrite pide un nombre nuevo, de modo que el fichero que abrió no cambia.
- **La barra de la parte superior de un fichero abierto solo para lectura** indica el motivo, en una frase, y lo que debe hacer a continuación. Empieza con **Solo lectura** y tiene un botón **Guardar una copia**. La frase es una de estas:
  - «Abrió este fichero con Abrir como solo lectura. Para hacer cambios, use Guardar una copia.»
  - «Este fichero procede de internet u otro equipo. Si confía en él, elija Habilitar edición.» La barra también tiene un botón **Habilitar edición**.
  - «El autor marcó este fichero como final. Para hacer cambios, vaya a Fichero, Información, y elija Marcado como final.»
  - «Este fichero está configurado para abrirse siempre como solo lectura. Para hacer cambios, vaya a Fichero, Información, y elija Siempre se abre como solo lectura.»
  - «Este fichero está protegido contra cambios. Para hacer cambios, vaya a Revisar, Restringir edición, y elija Detener protección.» Puede que necesite la contraseña.
  - «Este fichero no se puede cambiar aquí. Para hacer cambios, use Guardar una copia.»
- **Abrir como copia** abre un documento nuevo con el texto del fichero. No tiene fichero propio, así que **Guardar** pregunta dónde guardarlo. El fichero que abrió nunca cambia.
- **Abrir en nueva ventana** abre el fichero en una ventana propia, aunque la ventana en la que está esté vacía.
- **Abrir y reparar** sirve para un fichero .docx o .doc dañado, por ejemplo uno que se cortó al copiarlo. Consulte más abajo.

## Abrir y reparar

A veces un fichero .docx o .doc se daña. Una copia que se interrumpió a mitad, o un disco que cometió errores. Un fichero .docx es un paquete de partes más pequeñas, como el texto, los estilos y las imágenes. **Abrir y reparar** lee cada parte que pueda. Una parte que se cortó a mitad se conserva hasta el punto donde se cortó. Una parte que no se puede leer se omite. Si la lista de partes o los vínculos entre ellas han desaparecido, JeffWrite los vuelve a crear.

Un fichero .doc antiguo es un contenedor grande con algunos flujos de datos dentro. Un flujo contiene el texto, y otro, la tabla que indica dónde está cada fragmento de texto y qué aspecto tiene. Si el contenedor se corta o sus listas están dañadas, **Abrir y reparar** localiza esos flujos según lo que contienen y recupera todo lo que puede. Cuando las listas que indican cómo encajan las partes están dañadas, el programa toma cada fragmento para seguir al anterior, y muestra lo que encuentra allí. Ese texto podría pertenecer a una copia anterior del documento o a otra parte del fichero, así que el mensaje indica el párrafo donde comienza y le pide que lo compare con una copia de seguridad si la tiene. Si la suposición aparece antes del texto, el mensaje indica que se reconstruyó todo el documento, y si aparece después, que se reconstruyó el formato. Si las imágenes no se pudieron recuperar por completo, el mensaje lo dice. Si la tabla se pierde, el texto se conserva como párrafos sin formato, sin estilos, listas, tablas ni imágenes. Un fichero .doc que tiene contraseña no se puede reparar.

El documento reparado se abre como una copia con un nombre como «Carta reparada». Un mensaje le indica lo que se conservó hasta una interrupción y lo que se omitió. El fichero dañado no cambia. Guarde la copia reparada con un nombre propio y compruébela antes de fiarse de ella.

## Recuperar trabajo sin guardar

JeffWrite guarda una copia de repuesto del trabajo sin guardar cada pocos minutos, como un fichero en su propia carpeta. Si el programa se cierra inesperadamente, ofrece esas copias la próxima vez que lo inicie. Haga clic en **Archivo > Abrir > Recuperar trabajo sin guardar** para verlas más adelante. Puede elegir cuáles abrir, y guardar cada una donde quiera.

## Empezar desde una plantilla

**Archivo > Nuevo** muestra **Documento en blanco** y un conjunto de plantillas incluidas con JeffWrite, agrupadas por tipo: cartas (una carta personal, una carta de presentación y una carta comercial), informes (un informe, un informe con portada e índice, y un memorando), un manuscrito, publicaciones (un boletín y un volante) y currículums (uno clásico y otro con columna lateral), y documentos de negocio (una factura, un orden del día y notas de reunión). Señale una imagen para ver para qué sirve la plantilla. Cada imagen es la primera página del documento que obtendrá. Una **plantilla** es un documento que ya está preparado, con sus estilos, márgenes y texto de muestra. Haga clic en una y sustituya el texto de muestra por el suyo. Las plantillas que guardó usted mismo aparecen en **Mis plantillas**.

## Retomar donde lo dejó

JeffWrite recuerda dónde estaba el cursor cuando guardó o cerró un fichero. La próxima vez que lo abra, el cursor estará allí. Pulse **Mayús+F5** para ir a los lugares que editó por última vez. Cada pulsación va al anterior: los tres últimos lugares, y luego vuelve al primero.

## Guardar como .odt

Un fichero .odt no puede contener todo lo que puede contener un fichero .docx. Al guardar como .odt, JeffWrite primero enumera lo que se perdería, y le permite guardar un fichero .docx en su lugar. Consulte [Información](info).

## Imprimir

Pulse **Ctrl+P**, o haga clic en **Archivo > Imprimir**. Elija una impresora, las copias y las páginas, revise cada página en la vista previa y haga clic en **Imprimir**. Consulte [Imprimir](print).

## Crear un PDF

Haga clic en **Archivo > Exportar > Exportar a PDF**. El PDF incluye el título, el autor, el asunto y las palabras clave del documento desde **Archivo > Información** (con **Incluir propiedades del documento** activado), la fecha de creación y JeffWrite como programa que lo creó; el autor y un título basado en el nombre del fichero se omiten al quitar la información personal. Cada uno de estos datos se conserva completo hasta 4.000 caracteres. Marque **Abrir el PDF después de guardarlo** para que el fichero se abra en el programa de PDF de su equipo al guardarlo. Esta opción está desactivada hasta que la marque. Si su equipo no puede abrir el fichero, la barra de estado lo indica (el fichero se guarda igualmente). Elija qué páginas incluir: todas, la página actual o un intervalo como 1-3, 5 (también funcionan p2s3 y s3). Después elija cómo se crea:

- **Optimizar para** tiene **Estándar**, que mantiene las imágenes tal como están, y **Tamaño mínimo**, que hace que cada imagen tenga como máximo 150 píxeles por pulgada, de modo que el fichero ocupe menos. Use Tamaño mínimo para un PDF que publicará en una página web o enviará por correo electrónico.
- **Incluir propiedades del documento** añade al PDF el título, el autor, el asunto y las palabras clave del documento.
- **Crear marcadores a partir de los encabezados** convierte cada título en un **marcador**, una entrada de la lista que un lector de PDF muestra junto a las páginas. Haga clic en un marcador para ir a su página.
- **Etiquetas de estructura del documento para la accesibilidad** etiqueta los títulos, párrafos, listas, tablas (con sus filas de encabezado) e imágenes (con su texto alternativo), e indica el idioma, de modo que un lector de pantalla lea el PDF en orden.

Después elija un nombre. El PDF se ve igual en cualquier equipo, porque las fuentes van incluidas en él. El PDF que **Imprimir** crea cuando elige un fichero PDF también tiene los marcadores y las etiquetas. Cuando coloca varias páginas en una hoja, cada marcador y cada vínculo lleva a la hoja que contiene su página, y las páginas de una hoja se leen en el orden en que aparecen en ella: de izquierda a derecha, y luego de arriba abajo.

## Guardar como página web

Haga clic en **Archivo > Exportar** y elija uno de los dos tipos de página web. Una **página web** es un fichero que puede abrir en cualquier navegador web.

- **Guardar como página web** crea un único fichero .html que contiene sus palabras, su aspecto y sus imágenes. Puede enviar ese único fichero por sí solo. El aspecto que conserva son la fuente, el tamaño, el color, el resaltado, la negrita, la cursiva, el subrayado, la alineación y el espacio alrededor de los párrafos.
- **Guardar como página web filtrada** crea un fichero .html pequeño con solo la estructura: títulos, negrita y cursiva, listas, tablas, vínculos e imágenes. No tiene fuentes, tamaños ni colores, de modo que puede darle después su propio aspecto.

Ambos conservan los títulos, las listas con viñetas y numeradas, las tablas con celdas combinadas, los vínculos y las imágenes. El texto oculto, las palabras que un cambio controlado eliminó, los comentarios, los encabezados, los pies de página y las notas se omiten. Un vínculo que iniciaría un programa o ejecutaría un script se guarda como texto sin formato.

## Guardar como libro electrónico

Un **libro electrónico** es un libro que se lee en un lector electrónico, un teléfono o una tableta. El fichero es un **EPUB**. Las palabras se ajustan a cualquier pantalla, de modo que el lector puede aumentar o reducir el tamaño de las letras.

1. Haga clic en **Archivo > Exportar > Guardar como libro electrónico (EPUB)**.
2. Compruebe el **Título** y el **Autor**. Empiezan con el título y el autor de las propiedades de su documento (**Archivo > Información**). Puede cambiarlos solo para este libro.
3. Active **Usar la primera imagen como portada** si quiere que la primera imagen del documento sea la portada. Si no lo activa, el libro no tiene portada.
4. Haga clic en **Aceptar** y elija dónde guardar el fichero.

Así se crea el libro:

- Cada **Título 1** inicia un capítulo nuevo. Las palabras anteriores al primer Título 1 forman un capítulo propio.
- El **índice** muestra todos los Título 1, Título 2 y Título 3, y el lector puede ir a cada uno. Los títulos más pequeños están en el libro, pero no en el índice.
- Las imágenes y las tablas quedan donde las colocó. El texto alternativo de una imagen la acompaña, de modo que un lector de pantalla puede decir lo que muestra.
- Las notas al pie y las notas al final se colocan al final del capítulo en el que están. Cada nota tiene un vínculo de vuelta al lugar del texto, y cada número del texto es un vínculo a su nota.

Un libro tiene límites para que un fichero dañado no genere uno enorme: hasta 500 capítulos, 4.000 líneas en el índice, 1.000 imágenes (ninguna de más de 32 MB) y 20.000 notas. Lo que supere un límite permanece en el último capítulo o se convierte en texto sin formato, y sus palabras nunca se pierden: una imagen que supera el límite se sustituye por su texto alternativo, y una nota que lo supera no conserva su aspecto. Una imagen que el lector no puede mostrar (un metarchivo, un mapa de bits o un TIFF) se convierte en PNG. Exportar de nuevo el mismo documento guardado crea el mismo libro, de modo que el lector conserva su posición.

## Proteger un PDF con contraseña

En el cuadro **Exportar a PDF**, haga clic en **Cifrar con contraseña…**. Escriba la contraseña dos veces. Cualquiera que abra el PDF tendrá que escribirla. La contraseña protege realmente el fichero: las páginas se cifran con un cifrado robusto (AES-256), y nadie puede leerlas sin ella.

También puede marcar **Restringir la impresión, la copia y la edición**, escribir una segunda contraseña y elegir qué está permitido. Estas restricciones son solo una petición. La mayoría de los lectores de PDF las respetan, pero no impiden a quien quiera saltárselas, así que no confíe en ellas para mantener un fichero privado.

Si olvida la contraseña, no se puede recuperar, así que guárdela en un lugar seguro. La contraseña se usa solo para ese PDF y nunca se guarda. El cuadro desactiva **PDF/A** mientras hay una contraseña establecida, porque un fichero PDF/A no puede tenerla.

## Crear un PDF/A

En el cuadro **Exportar a PDF**, marque **PDF/A, para conservar durante mucho tiempo**. Un fichero PDF/A (PDF/A-1b) incluye todas las fuentes que usa, indica sus colores y sigue una norma pensada para conservar ficheros durante muchos años. Puede tener etiquetas para lectores de pantalla, y no puede tener contraseña.

## Crear un correo electrónico

Haga clic en **Archivo > Exportar > Crear un correo electrónico** para crear un fichero de mensaje (.eml). No se envía nada. Elige qué va en el mensaje: el documento, el documento como PDF, o las páginas mostradas como imágenes en el mensaje (las primeras 30 páginas). Abra el fichero en su programa de correo, añada a quién va dirigido y envíelo. Para un PDF, puede hacer clic en **Cifrar con contraseña…** en el cuadro; comunique la contraseña a la persona por otro medio distinto del mensaje.

## Fuentes en el fichero

Un fichero .docx puede llevar consigo las fuentes con las que está compuesto su texto, de modo que el documento se vea como lo creó su autor, incluso en un equipo que no tenga esas fuentes. JeffWrite las lee al abrir el fichero. Se usan solo para ese documento, mientras está abierto. Nunca se instalan en su equipo, ningún otro documento ni programa las ve, y desaparecen al cerrar el documento. Una fuente que el fichero lleva consigo no cuenta como fuente que falta.

JeffWrite no usa una fuente cuya licencia del fabricante no permita incluirla, una fuente dañada, ni ninguna fuente más allá de las primeras 64 de un mismo fichero. Cuando ocurre, el mensaje que ve al abrir el fichero lo indica, y el texto se muestra con una fuente parecida. El fichero conserva sus fuentes tal como estaban al guardarlo.

Para incluir en los ficheros que guarda las fuentes que usa su texto, haga clic en **Archivo > Opciones**, abra la página **Guardar** y active **Guardar fuentes en el fichero**. Está desactivada al principio. JeffWrite entonces incluye las fuentes que vienen con él y que usa el texto, en cada estilo que usa el documento, al guardar un fichero .docx. Nunca incluye una fuente cuya licencia no lo permita, y cuando omite una, el mensaje posterior al guardado la nombra. Aumenta el tamaño del fichero, y como máximo se incluyen 64 fuentes y 256 MB en un fichero.

## Consulte también

- [Bienvenido a JeffWrite](start)
- [Imprimir](print)
- [Usar JeffWrite con el teclado](keyboard)
