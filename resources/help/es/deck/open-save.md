# Abrir y guardar presentaciones
<!-- keywords: macros, macroinstrucciones, habilitado para macros, pptm, potm, ppsm, abrir, guardar, guardar como, otp, libreoffice, omitidos, cerrar, nuevo, archivos recientes, anclado, tipos de archivo, pptx, potx, ppsx, ppt, odp, plantilla, presentación, renombrar, Ctrl+S, copia de seguridad, formatos de archivo, archivos antiguos, documento abierto, conservado, no se muestra, fuentes, insertar fuentes, fuentes incrustadas, fuente que falta, guardar una copia, solo lectura, abrir como copia, nueva ventana, copia de seguridad, mis plantillas, guardar como plantilla, reparar, abrir y reparar, dañado -->

JeffDeck guarda su trabajo en archivos .pptx y en archivos .odp, y abre varios tipos de archivos de presentación.

## Crear una presentación nueva

Pulse Ctrl+N. Se abre una ventana nueva con una presentación en blanco. También puede hacer clic en **Archivo > Nuevo** y después en **Presentación en blanco**. Si la ventana en la que está contiene una presentación nueva que nadie ha tocado, la presentación en blanco ocupa su lugar. Si no, se abre en una ventana propia.

## Guardar

Pulse Ctrl+S, o haga clic en **Archivo > Guardar**. La primera vez, JeffDeck le pide un nombre y una ubicación. Después, Guardar reemplaza el archivo con su trabajo más reciente. Un mensaje en la parte inferior dice «Guardado» y el nombre del archivo.

Un asterisco (*) después del nombre en la barra de título indica que tiene cambios sin guardar. Guarde con frecuencia. Si JeffDeck se detiene inesperadamente, consulte [Recuperar trabajo sin guardar](recover).

Si un mensaje indica que algunos objetos «no se pueden guardar en este tipo de archivo todavía», el archivo se guarda, pero JeffDeck no tenía forma de escribir esos objetos. Conserve también el archivo original. Al guardar un archivo .odp, el mensaje indica lo que ese tipo de archivo no puede contener. La sección «Guardar como archivo .odp», más abajo, explica qué no puede contener.

## Guardar con otro nombre o tipo

Haga clic en **Archivo > Guardar como**, o pulse F12. Escriba un nombre, elija el tipo y haga clic en **Guardar**. Las opciones son:

- **Presentación (*.pptx)** es la opción normal.
- **Plantilla (*.potx)** guarda las diapositivas como modelo para crear nuevas presentaciones.
- **Presentación con diapositivas (*.ppsx)** guarda una presentación para reproducirla.
- **Presentación habilitada para macros (*.pptm)**, **Plantilla habilitada para macros (*.potm)** y **Presentación con diapositivas habilitada para macros (*.ppsm)** son los mismos tres tipos para una presentación que contiene **macros**. Una macro es un pequeño programa que acompaña a un archivo. JeffDeck nunca ejecuta macros, y tampoco las lee ni las muestra. Si abre uno de estos archivos y lo guarda con el mismo tipo, las macros se conservan tal como estaban. Si lo guarda como .pptx, .potx o .ppsx, las macros se omiten, y JeffDeck se lo indica. Una presentación sin macros también se puede guardar con estos tipos, pero no tiene macros que conservar. Si las macros de un archivo son demasiado grandes para conservarlas (más de 32 MB en una parte, o 64 MB en total), JeffDeck las omite y se lo indica al abrirlo.
- **Presentación OpenDocument (*.odp)** guarda las diapositivas en el tipo de archivo que usan LibreOffice y otros programas libres.
- **Plantilla de presentación OpenDocument (*.otp)** es la forma de plantilla de ese tipo.

Si omite la extensión, JeffDeck añade la que corresponde al tipo. Después de guardar, la barra de título muestra el nombre nuevo, y usted sigue trabajando en el archivo nuevo.

Una presentación abierta desde una plantilla se guarda como presentación nueva: **Guardar** le pide un nombre, así la plantilla no cambia. Lo mismo ocurre con una presentación abierta desde un archivo .ppt, .pps o .pot antiguo. Una presentación abierta desde un archivo .odp se vuelve a guardar como archivo .odp, sobre el mismo archivo.

## Guardar una copia

Haga clic en **Archivo > Guardar una copia** y elija un nombre. JeffDeck escribe la presentación en ese archivo, y usted sigue trabajando en la que tenía. Su nombre y sus cambios sin guardar siguen como estaban.

## Conservar una copia de seguridad

Haga clic en **Archivo > Opciones** y, en la pestaña **General**, active **Crear siempre una copia de seguridad**. Cada vez que guarde, JeffDeck copia primero el archivo anterior a otro llamado «Copia de seguridad de» seguido de su nombre, en la misma carpeta. Si no se puede crear la copia, la aplicación pregunta si desea guardar sin ella. La respuesta es No, salvo que diga Sí, y el archivo se queda como estaba.

## Guardar como plantilla

Una plantilla es una presentación que usa como punto de partida. Haga clic en **Archivo > Guardar como plantilla** y escriba un nombre. La plantilla (un archivo **.potx**) se guarda en **Mis plantillas**, y su presentación no cambia. Para crear una presentación nueva a partir de ella, haga clic en **Archivo > Nuevo** y después en la plantilla que aparece en **Mis plantillas**. La presentación nueva todavía no tiene archivo propio, así que la plantilla no cambia. Para quitar una plantilla de la lista, haga clic con el botón derecho en ella y elija **Quitar de Mis plantillas**.

## Abrir

Pulse Ctrl+O para elegir un archivo de inmediato. También puede hacer clic en **Archivo > Abrir** y luego en **Examinar**, o en un nombre de **Anclado** o de **Presentaciones recientes**.

El archivo se abre en esta ventana si contiene una presentación nueva que nadie ha tocado. Si no, se abre en una ventana propia.

Haga clic con el botón derecho en un nombre de la lista para **Anclar a la lista** (se queda arriba), **Desanclar de la lista** o **Quitar de la lista**. Un nombre en gris indica que JeffDeck no encuentra ese archivo en este momento.

## Otras formas de abrir un archivo

En la página **Abrir**, haga clic en **Más formas de abrir**. También puede hacer clic con el botón derecho en un nombre de la lista de recientes.

- **Abrir como solo lectura** abre la presentación solo para leerla. Puede mirarla, desplazarse por las diapositivas y copiar, pero no puede cambiar nada. La barra de título dice «Solo lectura». Si pulsa **Guardar**, JeffDeck le pide un nombre nuevo, así que el archivo que abrió no cambia.
- **Abrir como copia** abre las diapositivas como una presentación nueva sin archivo propio. **Guardar** le pide dónde ponerla.
- **Abrir en nueva ventana** abre el archivo en una ventana propia, incluso cuando la ventana en la que está está vacía.
- **Abrir y reparar** sirve para un archivo .pptx o .ppt dañado, por ejemplo uno que se cortó al copiarlo. JeffDeck recupera todo lo que puede: lee cada parte que puede leer, conserva una parte que se interrumpió hasta el punto donde se cortó, y omite una parte que no puede leer. En un archivo .ppt antiguo, busca las diapositivas según su contenido cuando las listas que indican dónde se guardan están dañadas o perdidas. Cuando las listas que indican cómo encajan las piezas del archivo están dañadas, el programa toma cada pieza como continuación de la anterior y muestra lo que encuentra allí. Esa parte podría pertenecer a una copia anterior de la presentación o a otra parte del archivo, así que el mensaje indica la diapositiva donde empieza y le pide que la compare con una copia de seguridad si la tiene. Si la suposición llega antes de la primera diapositiva, el mensaje indica que se reconstruyó toda la presentación. Si no se pudieron recuperar por completo algunas imágenes, el mensaje lo indica. Si se pierde la lista que da el orden de las diapositivas, estas aparecen en el orden en que se guardaron, que podría no ser el orden original. Un archivo que tiene contraseña no se puede reparar. Las diapositivas reparadas se abren como una copia llamada «Reparada» seguido del nombre, y un mensaje le indica lo que se hizo. El archivo dañado no cambia.

## Archivos con contraseña

Un archivo **.pptx** u **.odp** que pide una contraseña se abre de la forma habitual: JeffDeck le pide la contraseña, y puede intentarlo de nuevo si no es correcta, o hacer clic en **Cancelar**. El archivo sigue protegido al guardarlo. Para cambiar o quitar la contraseña, use **Archivo > Información > Cifrar con contraseña** (consulte La pantalla Archivo). Una copia guardada como archivo .odp también conserva la contraseña.

## Fuentes en el archivo

Una fuente es la forma de las letras. No todos los equipos tienen todas las fuentes. Si a un equipo le falta una fuente que usan sus diapositivas, dibuja las letras con otra fuente. Entonces las diapositivas pueden verse diferentes.

JeffDeck puede incluir dentro del archivo las fuentes que usan sus diapositivas. Así, las diapositivas se ven igual en cualquier equipo. Esto se llama incrustar. JeffDeck lo hace cada vez que guarda. Para desactivarlo, haga clic en **Archivo > Opciones**, abra la pestaña **Guardar** y desmarque **Insertar fuentes en el archivo**.

- JeffDeck solo inserta las fuentes que vienen con él, como Fraunces, Lato y Open Sans. Otros equipos no las tienen. Nunca inserta una fuente que todos los equipos tienen, como Calibri o Arial. Omite una fuente cuya licencia indica que no se puede copiar dentro de un archivo.
- JeffDeck inserta cada estilo que usan las diapositivas: normal, negrita, cursiva y negrita cursiva. Si las diapositivas usan solo el estilo normal, solo se inserta ese.
- JeffDeck inserta todas las letras de cada fuente, no solo las que usó. Así, quien abra el archivo puede seguir cambiando las palabras.
- El archivo crece. Cada estilo de una fuente añade entre 40 y 700 KB (un KB son mil bytes). El archivo se comprime al guardarse, de modo que crece aproximadamente la mitad de esa cantidad.

Al abrir un archivo que tiene fuentes incluidas, JeffDeck las usa mientras la presentación está abierta. Las diapositivas se ven como se vieron donde se crearon. JeffDeck no instala las fuentes en su equipo y no las copia en ningún otro lugar. Pertenecen solo a esa presentación: no aparecen en sus listas de fuentes y ninguna otra presentación las usa. Desaparecen al cerrar la presentación. Si su equipo ya tiene una fuente, JeffDeck usa su propia copia.

JeffDeck lee las fuentes de los archivos .pptx creados por otros programas de presentaciones, incluso cuando el programa las comprimió. También lee las fuentes de los archivos .odp.

Un archivo puede contener una fuente que JeffDeck no tiene. Al guardar, JeffDeck vuelve a incluir esa fuente en el archivo, siempre que las diapositivas sigan usándola. Lo hace tanto si **Insertar fuentes en el archivo** está activado como si no. Si una fuente del archivo está dañada o no se puede leer, el mensaje que ve al abrir el archivo lo indica.

## Tipos de archivo que JeffDeck lee

- **.pptx, .potx y .ppsx** son un mismo formato en tres versiones: presentación, plantilla y presentación con diapositivas. JeffDeck lee y escribe las tres.
- **.ppt, .pps y .pot** son el tipo antiguo. JeffDeck los lee, pero no puede escribirlos, así que **Guardar** le pide un nombre nuevo y guarda un .pptx (un .ppsx en el caso de .pps). Nunca sobrescribe el original.
- **.odp y .otp** son presentaciones de documento abierto y sus plantillas. JeffDeck lee y escribe ambos. Un .odp abierto aquí se guarda como .odp. Un .otp es una plantilla, así que **Guardar** pide un nombre nuevo y sugiere un .odp.

Si una parte de un archivo no se puede leer, JeffDeck abre el resto y enumera lo que omitió. Si no se puede leer el archivo completo, indica el motivo.

## Guardar como archivo .odp

Un archivo .odp se abre en LibreOffice Impress con sus diapositivas, patrones, imágenes, notas y comentarios, y con el aspecto que muestra JeffDeck. Conserva animaciones, transiciones entre diapositivas, presentaciones personalizadas y la configuración de la presentación con diapositivas. La fuente de cada palabra se guarda por su nombre, así que un equipo que no tenga la fuente muestra otra.

Cuando abre un archivo .odp guardado por JeffDeck, los comentarios con sus respuestas, las animaciones que tienen un tipo estándar (efectos de entrada, salida y énfasis, con su inicio, retraso, duración, valores y ocultación tras el efecto), las trayectorias de animación (una trayectoria que dibujó se conserva con cuatro decimales en relación con la diapositiva), los efectos que empiezan al hacer clic en un objeto, los efectos en párrafos individuales, las presentaciones personalizadas y la forma en que se reproduce la presentación vuelven tal como estaban: presentador, ventana o quiosco, en bucle, animaciones y intervalos activados o desactivados, la primera diapositiva que se muestra y la presentación personalizada que se reproduce. Algunas cosas no vuelven, y JeffDeck se lo indica al guardar: efectos que no son de un tipo estándar, una trayectoria de animación que además gira, crece o se desvanece, sonidos y animaciones de efectos por palabra o por letra, los colores del lápiz y del puntero láser, las opciones de narración y de barra de desplazamiento, la última diapositiva de un intervalo y la marca de «hecho» de un comentario. Al abrir un archivo de otro programa, JeffDeck conserva las animaciones que puede equiparar, y el mensaje posterior a la apertura indica cuántas omitió.

Un archivo .odp no tiene lugar para algunas cosas. JeffDeck las enumera después de guardar, en el mensaje de la parte inferior de la ventana:

- **Los gráficos, diagramas y ecuaciones** se guardan como imágenes. Se ven, pero no puede editar sus números ni sus partes en el archivo .odp.
- **Las secciones** no se guardan.
- **Los biseles y las sombras interiores** se omiten, y también los resplandores y reflejos en el texto. Una sombra en el texto se conserva. Un reflejo en una forma, una línea con degradado, una línea de dos o tres trazos y el tamaño de una sombra se conservan de una forma que solo lee JeffDeck. Otro programa muestra la forma sin el reflejo, la línea en su primer color, un solo trazo y la sombra con el tamaño del objeto.
- **Los efectos de animación** que empiezan al hacer clic en un objeto, y los efectos que cambian un color, se omiten. El color al que se atenúa un objeto después de su efecto también se omite: el efecto se conserva, y el objeto mantiene su propio color. El texto animado por palabra o por letra se guarda como una sola animación de todo el texto. Se conserva un clic en un vídeo, para pausarlo o reproducirlo de nuevo.
- **Un vídeo o sonido vinculado** desde otro archivo, que no está incluido en la presentación, conserva su dirección y su imagen en el archivo .odp. LibreOffice lo reproduce si puede encontrar el archivo. Los vídeos y sonidos que están en la presentación se conservan en el archivo .odp y se reproducen.

Conserve también su archivo .pptx si necesita recuperar estas cosas.

## Lo que se conserva pero no se muestra

Algunas partes de un archivo son cosas que JeffDeck todavía no puede mostrar ni cambiar. Las conserva junto con sus diapositivas y las vuelve a escribir al guardar, de modo que no se pierden. Entre ellas están las animaciones, que se reproducen en la presentación con diapositivas; los vídeos y sonidos, que aún no se reproducen; y un efecto de transición para el que JeffDeck no tiene forma, que se reproduce como un desvanecimiento. Los gráficos y diagramas se muestran tal como se guardaron. Consulte [Bienvenido a JeffDeck](start).

## Temas relacionados

- [Recuperar trabajo sin guardar](recover)
- [La pantalla Archivo](file-screen)
- [Reutilizar diapositivas de otra presentación](reuse)
- [Imprimir, PDF e imágenes de diapositivas](printing)
