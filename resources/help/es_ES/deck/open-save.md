# Abrir y guardar presentaciones
<!-- keywords: macros, con macros, pptm, potm, ppsm, abrir, guardar, guardar como, otp, libreoffice, omitido, omitidos, cerrar, nuevo, archivos recientes, anclado, anclar, tipos de archivo, pptx, potx, ppsx, ppt, odp, plantilla, presentación con diapositivas, cambiar nombre, Ctrl+G, copia de seguridad, formatos de archivo, archivos antiguos, documento de OpenDocument, conservado, no se muestra, fuentes, insertar fuentes, fuentes insertadas, fuente que falta, guardar una copia, solo lectura, abrir como copia, nueva ventana, copia de seguridad, mis plantillas, guardar como plantilla, reparar, abrir y reparar, dañado, ficheros recientes, tipos de fichero, formatos de fichero, ficheros antiguos -->

JeffDeck guarda su trabajo en ficheros .pptx y en ficheros .odp, y abre varios tipos de ficheros de presentación.

## Iniciar una presentación nueva

Pulse Ctrl+N. Se abre una ventana nueva con una presentación en blanco. También puede hacer clic en **Archivo > Nuevo** y luego en **Presentación en blanco**. Si la ventana en la que está contiene una presentación nueva que nadie ha modificado, la presentación en blanco la reemplaza. De lo contrario, se abre en una ventana propia.

## Guardar

Pulse Ctrl+G o haga clic en **Archivo > Guardar**. La primera vez, JeffDeck pide un nombre y una ubicación. Después, Guardar reemplaza el fichero con su trabajo más reciente. En la parte inferior aparece un mensaje que dice «Guardado» y el nombre del fichero.

Un asterisco (*) después del nombre en la barra de título indica que hay cambios sin guardar. Guarde con frecuencia. Si JeffDeck se detiene inesperadamente, consulte [Recuperar trabajo sin guardar](recover).

Si un mensaje indica que algunos objetos «no se pueden guardar en este tipo de fichero todavía», el fichero se guarda, pero JeffDeck no tenía forma de escribir esos objetos. Conserve también el fichero original. Al guardar un fichero .odp, el mensaje indica lo que ese tipo de fichero no puede contener. La sección «Guardar como fichero .odp» más abajo explica qué no puede contener.

## Guardar con otro nombre o tipo

Haga clic en **Archivo > Guardar como** o pulse F12. Escriba un nombre, elija el tipo y haga clic en **Guardar**. Las opciones son:

- **Presentación (*.pptx)** es la opción habitual.
- **Plantilla (*.potx)** guarda las diapositivas como un modelo para empezar nuevas presentaciones.
- **Presentación con diapositivas (*.ppsx)** guarda una presentación para reproducirla.
- **Presentación habilitada para macros (*.pptm)**, **Plantilla habilitada para macros (*.potm)** y **Presentación con diapositivas habilitada para macros (*.ppsm)** son los mismos tres tipos para una presentación que contiene **macros**. Una macro es un pequeño programa que acompaña a un fichero. JeffDeck nunca ejecuta macros, y tampoco las lee ni las muestra. Si abre uno de estos ficheros y lo guarda con el mismo tipo, las macros se conservan tal como estaban. Si lo guarda como .pptx, .potx o .ppsx, las macros se omiten y JeffDeck se lo indica. Una presentación sin macros también puede guardarse con estos tipos, pero no tiene macros que conservar. Si las macros de un fichero son demasiado grandes para conservarlas (más de 32 MB en una parte, o 64 MB en total), JeffDeck las omite y se lo indica al abrirlo.
- **Presentación de OpenDocument (*.odp)** guarda las diapositivas en el formato de fichero que usan LibreOffice y otros programas libres.
- **Plantilla de presentación de OpenDocument (*.otp)** es la forma de plantilla de ese formato.

Si omite la extensión, JeffDeck añade la que corresponde al tipo. Después de guardar, la barra de título muestra el nuevo nombre y usted sigue trabajando en el fichero nuevo.

Una presentación abierta desde una plantilla se guarda como presentación nueva: Guardar pide un nombre, para que la plantilla no cambie. Lo mismo ocurre con una presentación abierta desde un fichero .ppt, .pps o .pot antiguo. Una presentación abierta desde un fichero .odp se vuelve a guardar como fichero .odp, sobre el mismo fichero.

## Guardar una copia

Haga clic en **Archivo > Guardar una copia** y elija un nombre. JeffDeck escribe la presentación en ese fichero, y usted sigue trabajando en la que tenía. Su nombre y sus cambios sin guardar se mantienen como estaban.

## Conservar una copia de seguridad

Haga clic en **Archivo > Opciones** y, en la ficha **General**, active **Crear siempre una copia de seguridad**. Cada vez que guarde, JeffDeck copia primero el fichero anterior en otro llamado «Copia de» seguido de su nombre, en la misma carpeta. Si no se puede crear la copia, la aplicación pregunta si desea guardar sin ella. La respuesta es No, salvo que diga Sí, y el fichero se mantiene como estaba.

## Guardar como plantilla

Una plantilla es una presentación que usa como punto de partida. Haga clic en **Archivo > Guardar como plantilla** y escriba un nombre. La plantilla (un fichero **.potx**) se guarda en **Mis plantillas**, y su presentación no cambia. Para empezar una presentación nueva a partir de ella, haga clic en **Archivo > Nuevo** y, en **Mis plantillas**, haga clic en la plantilla. La presentación nueva aún no tiene fichero propio, así que la plantilla no cambia. Para quitar una plantilla de la lista, haga clic con el botón derecho sobre ella y elija **Quitar de Mis plantillas**.

## Abrir

Pulse Ctrl+O para elegir un fichero de inmediato. También puede hacer clic en **Archivo > Abrir** y luego en **Examinar**, o en un nombre que aparezca en **Anclados** o en **Presentaciones recientes**.

El fichero se abre en esta ventana si contiene una presentación nueva que nadie ha modificado. De lo contrario, se abre en una ventana propia.

Haga clic con el botón derecho sobre un nombre de la lista para **Anclar a la lista** (queda arriba del todo), **Desanclar de la lista** o **Quitar de la lista**. Un nombre en gris indica que JeffDeck no encuentra ese fichero en este momento.

## Otras formas de abrir un fichero

En la página **Abrir**, haga clic en **Más formas de abrir**. También puede hacer clic con el botón derecho sobre un nombre de la lista de recientes.

- **Abrir como solo lectura** abre la presentación solo para leerla. Puede verla, desplazarse por las diapositivas y copiar, pero no puede cambiar nada. La barra de título dice «Solo lectura». Si pulsa **Guardar**, JeffDeck pide un nombre nuevo, así que el fichero que abrió no se modifica.
- **La barra superior de un fichero abierto solo para lectura** indica el motivo en una frase y qué hacer a continuación. Empieza con **Solo lectura** y tiene un botón **Guardar una copia**. La frase es una de estas:
  - «Ha abierto este fichero con Abrir como solo lectura. Para hacer cambios, use Guardar una copia.»
  - «Este fichero procede de Internet u otro equipo. Si confía en él, elija Habilitar edición.» La barra también tiene un botón **Habilitar edición**.
  - «El autor marcó este fichero como final. Para hacer cambios, vaya a Fichero, Información, y elija Marcar como final.»
  - «Este fichero está configurado para abrirse siempre como solo lectura. Para hacer cambios, vaya a Fichero, Información, y elija Siempre se abre como solo lectura.»
  - «Este fichero no se puede cambiar aquí. Para hacer cambios, use Guardar una copia.»
- **Abrir como copia** abre las diapositivas como una presentación nueva sin fichero propio. **Guardar** pide dónde ubicarla.
- **Abrir en una nueva ventana** abre el fichero en una ventana propia, aunque la ventana en la que está esté vacía.
- **Abrir y reparar** sirve para un fichero .pptx o .ppt dañado, por ejemplo uno que se cortó al copiarlo. JeffDeck recupera todo lo que puede: lee cada parte que es capaz de leer, conserva una parte interrumpida hasta el punto donde se cortó y omite una parte que no puede leer. En un fichero .ppt antiguo, busca las diapositivas según su contenido cuando las listas que indican dónde se guardan están dañadas o perdidas. Cuando las listas que indican cómo encajan las piezas del fichero están dañadas, el programa toma cada pieza siguiendo a la anterior y muestra lo que encuentra. Esa parte podría pertenecer a una copia antigua de la presentación o a otra parte del fichero, por eso el mensaje indica la diapositiva donde empieza y le pide que la compare con una copia de seguridad si tiene una. Si la suposición es anterior a la primera diapositiva, el mensaje indica que toda la presentación se reconstruyó a partir de piezas. Si no se pudieron recuperar por completo las imágenes, el mensaje lo indica. Si se perdió la lista que da el orden de las diapositivas, estas aparecen en el orden en que se guardaron, que podría no ser el orden original. Un fichero que tiene contraseña no se puede reparar. Las diapositivas reparadas se abren como una copia llamada «Reparada» más el nombre, y un mensaje le indica lo que se hizo. El fichero dañado no se modifica.

## Ficheros con contraseña

Un fichero **.pptx** o **.odp** que pide una contraseña se abre como de costumbre: JeffDeck pide la contraseña, y puede intentarlo de nuevo si no es correcta, o hacer clic en **Cancelar**. El fichero sigue protegido al guardarlo. Para cambiar o quitar la contraseña, use **Archivo > Información > Cifrar con contraseña** (consulte La pantalla Archivo). Una copia guardada como fichero .odp también conserva la contraseña.

## Fuentes en el fichero

Una fuente es la forma de las letras. No todos los equipos tienen todas las fuentes. Si un equipo no tiene una fuente que usan sus diapositivas, dibuja las letras con otra fuente. Entonces las diapositivas pueden verse distintas.

JeffDeck puede incluir dentro del fichero las fuentes que usan sus diapositivas. Así, las diapositivas se ven igual en cualquier equipo. Esto se llama insertar. JeffDeck lo hace cada vez que guarda. Para desactivarlo, haga clic en **Archivo > Opciones**, abra la pestaña **Guardar** y desactive **Insertar fuentes en el fichero**.

- JeffDeck solo incluye las fuentes que vienen con él, como Fraunces, Lato y Open Sans. Otros equipos no tienen esas fuentes. Nunca incluye una fuente que tienen todos los equipos, como Calibri o Arial. Omite una fuente cuya licencia indica que no puede copiarse dentro de un fichero.
- JeffDeck incluye cada estilo que usan las diapositivas: normal, negrita, cursiva y negrita cursiva. Si las diapositivas usan solo el estilo normal, solo se incluye ese.
- JeffDeck incluye todas las letras de cada fuente, no solo las que usó. Así, quien abra el fichero puede seguir cambiando las palabras.
- El fichero aumenta de tamaño. Cada estilo de una fuente añade entre 40 y 700 KB (un KB son mil bytes). El fichero se comprime al guardarlo, así que crece alrededor de la mitad de esa cantidad.

Cuando abre un fichero que tiene fuentes incluidas, JeffDeck las usa mientras la presentación está abierta. Las diapositivas se ven como se vieron donde se crearon. JeffDeck no instala las fuentes en su equipo ni las copia en ningún lugar. Pertenecen solo a esa presentación: no aparecen en sus listas de fuentes y ninguna otra presentación las usa. Desaparecen al cerrar la presentación. Si su equipo ya tiene una fuente, JeffDeck usa su propia copia.

JeffDeck lee las fuentes de los ficheros .pptx creados por otros programas de presentaciones, incluso cuando el programa las ha comprimido. También lee las fuentes de los ficheros .odp.

Un fichero puede llevar una fuente que JeffDeck no tiene. Al guardar, JeffDeck vuelve a incluir esa fuente en el fichero, siempre que las diapositivas sigan usándola. Lo hace tanto si **Insertar fuentes en el fichero** está activado como si no. Si una fuente de un fichero está dañada o no se puede leer, el mensaje que aparece al abrir el fichero lo indica.

## Tipos de fichero que lee JeffDeck

- **.pptx, .potx y .ppsx** son un mismo formato en tres versiones: presentación, plantilla y presentación con diapositivas. JeffDeck lee y escribe las tres.
- **.ppt, .pps y .pot** son el formato antiguo. JeffDeck los lee, pero no puede escribirlos, así que **Guardar** pide un nombre nuevo y guarda un .pptx (un .ppsx en el caso de .pps). Nunca sobrescribe el original. Un fichero antiguo puede contener animaciones, sonidos, películas, gráficos y otros objetos incrustados que JeffDeck todavía no lee. Al abrir uno que los tenga, JeffDeck indica qué tipos encontró, para que sepa qué mostrarán las diapositivas sin ellos.
- **.odp y .otp** son presentaciones de documento abierto y sus plantillas. JeffDeck lee y escribe ambos. Un .odp abierto aquí se guarda como .odp. Un .otp es una plantilla, así que **Guardar** pide un nombre nuevo y sugiere un .odp.

Si parte de un fichero no se puede leer, JeffDeck abre el resto y enumera lo que omitió. Si el fichero entero no se puede leer, indica el motivo.

## Guardar como fichero .odp

Un fichero .odp se abre en LibreOffice Impress con sus diapositivas, patrones, imágenes, notas y comentarios, y con el aspecto que muestra JeffDeck. Contiene animaciones, transiciones entre diapositivas, presentaciones personalizadas y la configuración de la presentación con diapositivas. La fuente de cada palabra se guarda por nombre, así que un equipo que no tenga la fuente muestra otra.

Cuando abre un fichero .odp guardado por JeffDeck, vuelven tal como estaban: los comentarios con sus respuestas; las animaciones que tienen un tipo estándar (efectos de entrada, salida y énfasis, con su inicio, retraso, duración, valores y ocultación después del efecto); los efectos propios que no son de un tipo estándar (se conservan con su temporización, para que se reproduzcan igual); los sonidos que reproducen los efectos; las animaciones por palabra y por letra; las trayectorias de movimiento (una trayectoria dibujada se conserva con cuatro decimales en relación con la diapositiva, y también se conserva una trayectoria que además gira o crece); los efectos que empiezan al hacer clic en un objeto; los efectos sobre párrafos individuales; las presentaciones personalizadas y la forma en que se reproduce la presentación: como orador, en una ventana o en un quiosco, en bucle, con las animaciones y los intervalos activados o desactivados, la primera diapositiva que se muestra y la presentación personalizada que se reproduce. Algunas cosas no vuelven, y JeffDeck le indica cuáles al guardar: los efectos que cambian un color, los colores del lápiz y del puntero láser, las opciones de narración y de barra de desplazamiento, la última diapositiva de un intervalo y la marca de «hecho» de un comentario. Al abrir un fichero de otro programa, JeffDeck conserva las animaciones que puede asociar, y el mensaje posterior a la apertura indica cuántas omitió.

Un fichero .odp no tiene lugar para algunas cosas. Después de guardar, JeffDeck las enumera en el mensaje de la parte inferior de la ventana:

- **Los gráficos, diagramas y ecuaciones** se guardan como imágenes. Puede verlos, pero no puede editar sus números ni sus partes en el fichero .odp.
- **Las secciones** no se guardan.
- **Los biselados y las sombras interiores** se omiten, y lo mismo ocurre con los resplandores y los reflejos en el texto. Una sombra en el texto se conserva. Un reflejo en una forma, una línea con degradado, una línea de dos o tres trazos y el tamaño de una sombra se conservan de una forma que solo lee JeffDeck. Otro programa muestra la forma sin el reflejo, la línea con su primer color, un solo trazo y la sombra con el tamaño del objeto.
- **Los efectos de animación** que cambian un color se omiten. El color al que se atenúa un objeto tras su efecto también se omite: el efecto se conserva, y el objeto mantiene su propio color. Se conserva el clic sobre una película para pausarla o reproducirla de nuevo. También se conservan los sonidos que reproducen los efectos, y el texto animado por palabra o por letra.
- **Una película o un sonido vinculados** desde otro fichero, en lugar de guardados en la presentación, conservan su dirección y su imagen en el fichero .odp. LibreOffice lo reproduce si encuentra el fichero. Las películas y los sonidos incluidos en la presentación se conservan en el fichero .odp y se reproducen.

Conserve también su fichero .pptx si necesita recuperar estas cosas.

## Qué se conserva pero no se muestra

Algunas partes de un fichero son cosas que JeffDeck todavía no puede mostrar ni cambiar. Las conserva junto con sus diapositivas y las escribe de nuevo al guardar, así que no se pierden. Entre ellas están las animaciones, que se reproducen en la presentación; las películas y los sonidos, que todavía no se reproducen; y un efecto de transición para el que JeffDeck no tiene forma, que se reproduce como un desvanecido. Los gráficos y diagramas se muestran tal como se guardaron. Consulte [Bienvenido a JeffDeck](start).

## Temas relacionados

- [Recuperar trabajo sin guardar](recover)
- [La pantalla Archivo](file-screen)
- [Reutilizar diapositivas de otra presentación](reuse)
- [Imprimir, PDF e imágenes de diapositivas](printing)
