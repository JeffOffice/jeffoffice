# Abrir y guardar presentaciones
<!-- keywords: macros, con macros, pptm, potm, ppsm, abrir, guardar, guardar como, otp, omitido, omitida, cerrar, nuevo, archivos recientes, anclado, tipos de archivo, pptx, potx, ppsx, ppt, odp, plantilla, presentación con diapositivas, cambiar nombre, Ctrl+S, copia de seguridad, formatos de archivo, archivos antiguos, documento abierto, conservado, no mostrado, fuentes, insertar fuentes, fuentes incrustadas, fuente que falta, guardar una copia, solo lectura, abrir como copia, nueva ventana, copia de seguridad, mis plantillas, guardar como plantilla, reparar, abrir y reparar, dañado, ficheros recientes, tipos de fichero, formatos de fichero, ficheros antiguos -->

JeffDeck guarda tu trabajo en ficheros .pptx y en ficheros .odp, y abre varios tipos de ficheros de presentación.

## Crear una presentación nueva

Pulsa Ctrl+N. Se abre una ventana nueva con una presentación en blanco. También puedes hacer clic en **Archivo > Nuevo** y, después, en **Presentación en blanco**. Si la ventana en la que estás contiene una presentación nueva que nadie ha tocado, la presentación en blanco ocupa su lugar. En caso contrario, se abre en una ventana propia.

## Guardar

Pulsa Ctrl+S o haz clic en **Archivo > Guardar**. La primera vez, JeffDeck pide un nombre y una ubicación. Después, Guardar reemplaza el fichero con tu trabajo más reciente. En la parte inferior aparece un mensaje que dice «Guardado» y el nombre del fichero.

Un asterisco (*) después del nombre en la barra de título indica que tienes cambios sin guardar. Guarda con frecuencia. Si JeffDeck se cierra de forma inesperada, consulta [Recuperar trabajo sin guardar](recover).

Si un mensaje indica que algunos objetos «no se pueden guardar en este tipo de fichero todavía», el fichero se guarda, pero JeffDeck no tenía forma de escribir esos objetos. Conserva también el fichero original. Al guardar un fichero .odp, el mensaje indica lo que ese tipo de fichero no puede contener. La sección «Guardar como fichero .odp» más abajo explica qué no puede contener.

## Guardar con otro nombre o tipo

Haz clic en **Archivo > Guardar como** o pulsa F12. Escribe un nombre, elige el tipo y haz clic en **Guardar**. Las opciones son:

- **Presentación (*.pptx)** es la opción habitual.
- **Plantilla (*.potx)** guarda las diapositivas como un modelo para empezar nuevas presentaciones.
- **Presentación con diapositivas (*.ppsx)** guarda una presentación para reproducirla.
- **Presentación con macros (*.pptm)**, **Plantilla con macros (*.potm)** y **Presentación con diapositivas con macros (*.ppsm)** son los mismos tres tipos para una presentación que contiene **macros**. Una macro es un pequeño programa que acompaña a un fichero. JeffDeck nunca ejecuta las macros y tampoco las lee ni las muestra. Si abres uno de estos ficheros y lo guardas con el mismo tipo, las macros se conservan tal como estaban. Si lo guardas como .pptx, .potx o .ppsx, las macros se omiten y JeffDeck te lo indica. Una presentación sin macros también puede guardarse con estos tipos, pero no tiene macros que conservar. Si las macros de un fichero son demasiado grandes para conservarse (más de 32 MB en una parte, o 64 MB en total), JeffDeck las omite y te avisa al abrirlo.
- **Presentación OpenDocument (*.odp)** guarda las diapositivas en el tipo de fichero que usan muchos programas gratuitos.
- **Plantilla de presentación OpenDocument (*.otp)** es la forma de plantilla de ese tipo.

Si no escribes la extensión, JeffDeck añade la que corresponde al tipo. Después de guardar, la barra de título muestra el nombre nuevo y sigues trabajando en el fichero nuevo.

Una presentación que abriste desde una plantilla se guarda como presentación nueva: **Guardar** pide un nombre, para que la plantilla no cambie. Lo mismo ocurre con una presentación abierta desde un fichero .ppt, .pps o .pot antiguo. Una presentación abierta desde un fichero .odp se vuelve a guardar como .odp, sobre el mismo fichero.

## Guardar una copia

Haz clic en **Archivo > Guardar una copia** y elige un nombre. JeffDeck escribe la presentación en ese fichero, y sigues trabajando en la que tenías. Su nombre y sus cambios sin guardar se mantienen como estaban.

## Conservar una copia de seguridad

Haz clic en **Archivo > Opciones** y, en la pestaña **General**, activa **Crear siempre una copia de seguridad**. Cada vez que guardes, JeffDeck copia primero el fichero anterior en otro llamado «Copia de» seguido de su nombre, en la misma carpeta. Si no se puede crear la copia, la aplicación pregunta si quieres guardar sin ella. La respuesta es No, salvo que digas Sí, y el fichero se queda como estaba.

## Guardar como plantilla

Una plantilla es una presentación que usas como punto de partida. Haz clic en **Archivo > Guardar como plantilla** y escribe un nombre. La plantilla (un fichero **.potx**) se guarda en **Mis plantillas**, y tu presentación no cambia. Para empezar una presentación nueva a partir de ella, haz clic en **Archivo > Nuevo** y, en **Mis plantillas**, haz clic en la plantilla. La presentación nueva no tiene todavía fichero propio, así que la plantilla no cambia. Para quitar una plantilla de la lista, haz clic con el botón derecho sobre ella y elige **Quitar de Mis plantillas**.

## Abrir

Pulsa Ctrl+O para elegir un fichero de inmediato. También puedes hacer clic en **Archivo > Abrir** y, después, en **Examinar**, o en un nombre de **Anclado** o de **Presentaciones recientes**.

El fichero se abre en esta ventana si contiene una presentación nueva que nadie ha tocado. En caso contrario, se abre en una ventana propia.

Haz clic con el botón derecho en un nombre de la lista para **Anclar a la lista** (queda arriba del todo), **Desanclar de la lista** o **Quitar de la lista**. Un nombre en gris indica que JeffDeck no encuentra ese fichero en este momento.

## Otras formas de abrir un fichero

En la página **Abrir**, haz clic en **Más formas de abrir**. También puedes hacer clic con el botón derecho en un nombre de la lista de recientes.

- **Abrir como solo lectura** abre la presentación solo para leerla. Puedes ver las diapositivas, desplazarte por ellas y copiar, pero no puedes cambiar nada. La barra de título dice «Solo lectura». Si pulsas **Guardar**, JeffDeck pide un nombre nuevo, así que el fichero que abriste no se modifica.
- **La barra de la parte superior de un fichero abierto solo para lectura** indica el motivo en una frase y lo que debes hacer. Empieza por **Solo lectura** y tiene un botón **Guardar una copia**. La frase es una de estas:
  - «Abriste este fichero con Abrir como solo lectura. Para hacer cambios, usa Guardar una copia.»
  - «Este fichero llegó desde Internet u otro equipo. Si confías en él, elige Habilitar edición.» La barra también tiene un botón **Habilitar edición**.
  - «El autor marcó este fichero como final. Para hacer cambios, ve a Fichero, Información y elige Marcar como final.»
  - «Este fichero está configurado para abrirse siempre en solo lectura. Para hacer cambios, ve a Fichero, Información y elige Se abre siempre como solo lectura.»
  - «Este fichero no se puede cambiar aquí. Para hacer cambios, usa Guardar una copia.»
- **Abrir como copia** abre las diapositivas como una presentación nueva sin fichero propio. **Guardar** pide dónde colocarla.
- **Abrir en una nueva ventana** abre el fichero en una ventana propia, aunque la ventana en la que estás esté vacía.
- **Abrir y reparar** sirve para un fichero .pptx o .ppt dañado, por ejemplo uno que se cortó al copiarlo. JeffDeck recupera todo lo que puede: lee cada parte que puede leer, conserva una parte que se interrumpió hasta el punto donde se cortó y omite una parte que no puede leer. En un fichero .ppt antiguo, busca las diapositivas por su contenido cuando las listas que indican dónde se guardan están dañadas o perdidas. Cuando las listas que indican cómo encajan las piezas del fichero están dañadas, el programa toma cada pieza como continuación de la anterior y muestra lo que encuentra. Esa parte podría pertenecer a una copia anterior de la presentación o a otra parte del fichero, así que el mensaje indica la diapositiva donde empieza y te pide que la compares con una copia de seguridad, si tienes una. Si la suposición llega antes de la primera diapositiva, el mensaje indica que toda la presentación se reconstruyó a partir de piezas. Si no se pudieron recuperar por completo algunas imágenes, el mensaje lo indica. Si se pierde la lista que da el orden de las diapositivas, estas aparecen en el orden en que se guardaron, que puede no ser el que tenían. Un fichero con contraseña no se puede reparar. Las diapositivas reparadas se abren como una copia llamada «Reparada» seguido del nombre, y un mensaje indica lo que se hizo. El fichero dañado no se modifica.

## Ficheros con contraseña

Un fichero **.pptx** u **.odp** que pide una contraseña se abre como de costumbre: JeffDeck pide la contraseña, y puedes volver a intentarlo si no es correcta, o hacer clic en **Cancelar**. El fichero sigue protegido al guardarlo. Para cambiar o quitar la contraseña, usa **Archivo > Información > Cifrar con contraseña** (consulta La pantalla Archivo). Una copia guardada como fichero .odp también conserva la contraseña.

## Fuentes en el fichero

Una fuente es el diseño de las letras. No todos los equipos tienen todas las fuentes. Si a un equipo le falta una fuente que usan tus diapositivas, dibuja las letras con otra fuente. Entonces las diapositivas pueden verse distintas.

JeffDeck puede incluir dentro del fichero las fuentes que usan tus diapositivas. Así, se ven igual en cualquier equipo. Esto se llama incrustar. JeffDeck lo hace en cada guardado. Para desactivarlo, haz clic en **Archivo > Opciones**, abre la pestaña **Guardar** y desmarca **Insertar fuentes en el fichero**.

- JeffDeck incluye solo las fuentes que vienen con él, como Fraunces, Lato y Open Sans, que otros equipos no tienen. Nunca incluye una fuente que todos los equipos tienen, como Calibri o Arial. Omite una fuente cuya licencia indica que no puede copiarse dentro de un fichero.
- JeffDeck incluye cada estilo que usan las diapositivas: normal, negrita, cursiva y negrita cursiva. Si las diapositivas usan solo el estilo normal, solo se incluye ese.
- JeffDeck incluye todas las letras de cada fuente, no solo las que usaste. Así, quien abra el fichero puede seguir cambiando las palabras.
- El fichero crece. Cada estilo de una fuente añade entre 40 y 700 KB (un KB son mil bytes). El fichero se comprime al guardarse, así que crece alrededor de la mitad de esa cantidad.

Al abrir un fichero que contiene fuentes, JeffDeck las usa mientras la presentación está abierta. Las diapositivas se ven como se vieron cuando se hicieron. JeffDeck no instala las fuentes en tu equipo ni las copia en ningún sitio. Pertenecen solo a esa presentación: no aparecen en tus listas de fuentes y ninguna otra presentación las usa. Desaparecen al cerrar la presentación. Si tu equipo ya tiene una fuente, JeffDeck usa tu propia copia.

JeffDeck lee las fuentes de los ficheros .pptx creados por otros programas de presentaciones, aunque el programa las haya comprimido. También lee las fuentes de los ficheros .odp.

Un fichero puede contener una fuente que JeffDeck no tiene. Al guardar, JeffDeck vuelve a incluir esa fuente en el fichero, siempre que las diapositivas sigan usándola. Lo hace tanto si **Insertar fuentes en el fichero** está activado como si no. Si una fuente del fichero está dañada o no se puede leer, el mensaje que ves al abrir el fichero lo indica.

## Tipos de fichero que JeffDeck lee

- **.pptx, .potx y .ppsx** son un mismo formato en tres versiones: presentación, plantilla y presentación con diapositivas. JeffDeck lee y escribe las tres.
- **.ppt, .pps y .pot** son el tipo antiguo. JeffDeck los lee, pero no puede escribirlos, así que **Guardar** pide un nombre nuevo y guarda un .pptx (un .ppsx en el caso de un .pps). Nunca sobrescribe el original. Un fichero antiguo puede contener animaciones, sonidos, vídeos, gráficos y otros objetos incrustados que JeffDeck todavía no lee. Al abrir uno que los contenga, JeffDeck indica qué tipos encontró, para que sepas qué no mostrarán las diapositivas.
- **.odp y .otp** son presentaciones de documento abierto y sus plantillas. JeffDeck lee y escribe ambos. Un .odp abierto aquí se guarda como .odp. Un .otp es una plantilla, así que **Guardar** pide un nombre nuevo y sugiere un .odp.

Si una parte de un fichero no se puede leer, JeffDeck abre el resto y enumera lo que omitió. Si el fichero entero no se puede leer, indica el motivo.

## Guardar como fichero .odp

Un fichero .odp se abre en otro programa de presentaciones con tus diapositivas, patrones, imágenes, notas y comentarios, y con el aspecto que muestra JeffDeck. Contiene animaciones, transiciones de diapositivas, presentaciones personalizadas y la configuración de la presentación con diapositivas. El tipo de letra de cada palabra se guarda por nombre, así que un equipo que no tenga esa fuente muestra otra.

Cuando abres un fichero .odp guardado por JeffDeck, vuelven tal como estaban: los comentarios con sus respuestas; las animaciones de un tipo estándar (efectos de entrada, salida y énfasis, con su inicio, retraso, duración, cantidades y ocultación al terminar el efecto); los efectos propios que no son de un tipo estándar (se conservan con su temporización para que se reproduzcan igual); los sonidos que reproducen los efectos; las animaciones por palabra o por letra; las trayectorias de movimiento (una trayectoria que dibujaste se conserva con cuatro decimales en relación con la diapositiva, y una trayectoria que además gira o crece también se conserva); los efectos que empiezan al hacer clic en un objeto; los efectos en párrafos individuales; las presentaciones personalizadas; y el modo en que se reproduce la presentación: como orador, en una ventana o en modo quiosco, en bucle, con o sin animaciones e intervalos, los colores del bolígrafo y del puntero láser, las opciones de narración y de barra de desplazamiento, la primera diapositiva que se muestra y la presentación personalizada que se reproduce. Algunas cosas no vuelven, y JeffDeck te indica cuáles al guardar: los efectos que cambian un color, la última diapositiva de un intervalo y la marca de «hecho» de un comentario. Al abrir un fichero de otro programa, JeffDeck conserva las animaciones para las que tiene equivalente, y el mensaje que aparece después de abrirlo indica cuántas omitió.

Un fichero .odp no tiene lugar para algunas cosas. JeffDeck las enumera después de guardar, en el mensaje de la parte inferior de la ventana:

- **Gráficos, diagramas y ecuaciones** se guardan como imágenes. Puedes verlos, pero no puedes editar sus números ni sus partes en el fichero .odp.
- **Las secciones** no se guardan.
- **Los biseles y las sombras interiores** se omiten, al igual que los resplandores y los reflejos en el texto. Una sombra en el texto se conserva. El reflejo de una forma, una línea con degradado, una línea de dos o tres trazos y el tamaño de una sombra se conservan de una forma que solo JeffDeck lee. Otro programa muestra la forma sin el reflejo, la línea en su primer color, un trazo único y la sombra con el tamaño del objeto.
- **Los efectos de animación** que cambian un color se omiten. El color al que se atenúa un objeto después de su efecto también se omite: el efecto se conserva y el objeto mantiene su propio color. Un clic en un vídeo, para pausarlo o reproducirlo de nuevo, se conserva. También se conservan los sonidos que reproducen los efectos y el texto animado por palabra o por letra.
- **Un vídeo o un sonido vinculado** desde otro fichero, en lugar de estar incluido en la presentación, conserva su dirección y su imagen en el fichero .odp. Otro programa de presentaciones lo reproduce si encuentra el fichero. Los vídeos y sonidos incluidos en la presentación se guardan en el fichero .odp y se reproducen.

Conserva también tu fichero .pptx si necesitas recuperar estos elementos.

## Lo que se conserva pero no se muestra

Algunas partes de un fichero son elementos que JeffDeck todavía no puede mostrar ni modificar. Los conserva junto con sus diapositivas y los vuelve a escribir al guardar, para que no se pierdan. Incluyen las animaciones, que se reproducen en la presentación; los vídeos y sonidos, que todavía no se reproducen; y un efecto de transición para el que JeffDeck no tiene forma, que se reproduce como un desvanecimiento. Los gráficos y diagramas se muestran como se guardaron. Consulta [Bienvenido a JeffDeck](start).

## Temas relacionados

- [Recuperar trabajo sin guardar](recover)
- [La pantalla Archivo](file-screen)
- [Reutilizar diapositivas de otra presentación](reuse)
- [Imprimir, PDF e imágenes de diapositivas](printing)
