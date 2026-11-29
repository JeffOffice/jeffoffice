# Herramientas de datos
<!-- keywords: previsión, pronóstico, hoja de previsión, valores futuros, intervalo de confianza, estacionalidad, tendencia, suavizado, formulario, formulario de datos, entrada de datos, registro, registros, nuevo registro, buscar siguiente, buscar anterior, criterios, administrador de escenarios, escenarios, qué pasa si, hipótesis, resumen de escenarios, datos, pestaña datos, texto en columnas, dividir, separador, coma, tabulación, ancho fijo, quitar duplicados, buscar objetivo, subtotal, totales, filtro avanzado, condiciones, validación de datos, marcar datos no válidos, óvalo rojo, borrar círculos de validación, consolidar, combinar rangos, permitir, lista, lista desplegable, mensaje de entrada, alerta de error, filas repetidas, único, archivo de texto, csv, desde texto, columnas, delimitador, comillas, editar vínculos, actualizar valores, cambiar origen, vínculos, externo, origen, romper vínculo, comprobar estado, abrir origen, fichero de texto -->

La pestaña **Datos** tiene las herramientas que trabajan con una lista de valores: obtener texto de un fichero, ordenar una lista, dividir un texto en columnas y quitar filas repetidas.

## Desde texto/CSV

**Desde texto/CSV** abre un fichero de texto (.csv, .tsv o .txt). Es lo mismo que **Abrir fichero de texto** en la pestaña Archivo. JeffCrunch pregunta cómo se divide el fichero en columnas y qué contiene cada columna, y lo muestra como un libro nuevo. La misma ventana aparece al abrir un fichero de texto o al usar **Pegar importación de texto**.

La ventana adivina qué contiene cada columna a partir de las primeras 200 filas del fichero y muestra la suposición en el cuadro situado encima de la columna. Cambie cualquier columna antes de abrir el fichero. Un tipo que usted cambie nunca se reemplaza por una suposición posterior, aunque después cambie el separador. La suposición solo hace tres cosas con una columna: la deja **Tal como se escribió**, que es como se lee un fichero cuando no se adivina nada; la convierte en **Texto** para protegerla; o convierte la columna en fechas con un orden que demuestren los valores. Estas son las reglas:

- Una columna queda **Tal como se escribió** cuando este formato lee bien sus valores: números, verdadero y falso, horas, fechas escritas con nombres de mes, números con signo como -5 y +3, palabras y números de versión como 1.13.2. Cambiarlos solo empeoraría las cosas.
- Una columna es de **fechas** solo cuando todos sus valores tienen un año de cuatro cifras (o son una fecha completa como 2024-05-13) y se leen como fecha en un único orden (mes, día, año; día, mes, año; o año, mes, día). Sus fechas se muestran como se muestran las fechas que usted escribe. Cuando más de un orden encaja con todos los valores, como 05/06/2024, la columna se queda como **Texto**, la ventana la indica y usted elige el orden en su cuadro.
- Los valores con tres números y sin año de cuatro cifras, como 1.13.2 o 13.05.24, nunca se convierten en fechas con la suposición. Si Tal como se escribió los dejaría como texto, la columna queda Tal como se escribió; si los convertiría en fechas, la columna pasa a ser **Texto**. En cualquiera de los dos casos, la ventana indica una columna que podría ser de fechas con años de dos cifras, para que pueda elegir un orden.
- Una columna es **Texto** cuando un valor tiene un cero delante de más cifras o tiene más de 15 cifras, cuando un signo más va antes de siete cifras o más (un número de teléfono), o cuando un exponente como 1E5 aparece junto a otros valores.
- Un valor que empieza por un signo igual se deja para el cuadro **Leer fórmulas**. Cuando el cuadro está marcado, la columna queda Tal como se escribió para que el valor se lea como fórmula. Cuando no está marcado, la columna es **Texto**.
- Marque **La primera fila contiene los nombres de las columnas** y la primera fila no se usará para la suposición. La ventana la marca cuando la primera fila es texto sobre números o fechas.
- Las columnas posteriores a las primeras 100 se importan como texto.

Solo se miran las primeras 200 filas, así que un valor más abajo puede resultar inesperado. En una columna de fechas, un valor más abajo que no sea una fecha en el orden elegido se importa como texto, nunca como una fecha equivocada. En una columna de Texto, cada valor se importa tal como está escrito. En una columna Tal como se escribió, un valor más abajo se lee como lo leería Tal como se escribió en cualquier otro lugar.

**Pegar importación de texto** introduce el texto como si lo hubiera escrito usted, con sus propios separadores decimales y de miles, por lo que su ventana no tiene cuadros para esos separadores, y la suposición lee el texto del mismo modo que lo hace el pegado. La ventana de un fichero sí los tiene.

## Desde fichero

**Desde fichero**, en el grupo **Obtener datos**, carga las filas de un fichero JSON, de un fichero XML o de otro libro como una tabla. Solo se puede cargar un fichero de este equipo. Se rechaza una dirección web o un fichero de otro equipo.

1. Haga clic en **Desde fichero**, luego en **Examinar** y elija el fichero. Las primeras filas se muestran de inmediato, con el tipo que JeffCrunch encontró para cada columna a partir de esas filas: número, fecha, verdadero o falso, o texto. Se comprueba todo el fichero al cargarlo, así que una columna puede acabar como texto. Nada de la hoja cambia hasta que haga clic en **Cargar**.
2. Cuando el fichero contiene más de una lista, elija cuál cargar. En un fichero JSON es una lista de elementos con valores con nombre, como `$.items`. En un fichero XML es un elemento que se repite, como `/feed/entry`. En un libro es una hoja, una tabla o un rango con nombre.
3. Un elemento JSON dentro de otro elemento se convierte en una columna llamada `externo.interno`, hasta cuatro niveles. Una lista de valores sencillos se une en una sola celda (los primeros 10.000 valores) o se reparte en columnas (las primeras 16), según usted elija. En XML, los atributos y los elementos secundarios se convierten en columnas. Dos valores distintos nunca comparten columna: cuando dos recibirían el mismo nombre, el segundo recibe un número o, en XML, su prefijo, y una nota lo indica. Un nombre repetido dentro de un mismo elemento JSON conserva su último valor, y una nota lo indica. Un número demasiado grande o demasiado pequeño para una celda se conserva como texto, tal como está escrito, y un carácter que no se puede leer se muestra como un signo de sustitución; ambos casos se anotan.
4. Marque **Cargar todas las columnas como texto** para conservar cada valor tal como está escrito. Una columna de números con un cero inicial, como 007, siempre se conserva como texto.
5. Escriba la celda donde va la tabla y haga clic en **Cargar**. Si la tabla cubriría celdas que contienen algo, JeffCrunch pregunta antes de reemplazarlas. Si no hay espacio, o la hoja está protegida, se le avisa y nada cambia.

La tabla es un paso de **Deshacer**. Recuerda el fichero y sus opciones. Para leer el fichero de nuevo, haga clic en una celda de la tabla y luego en **Actualizar** en la pestaña Datos. **Actualizar todo** es el botón grande junto a él: lee todas las tablas creadas con Obtener datos y después actualiza todas las tablas dinámicas, todo como un solo paso de Deshacer. La tabla crece o se reduce según las filas del fichero. Las columnas que haya añadido junto a la tabla se mantienen: una fórmula que arrastró hacia abajo se copia a las filas nuevas, y las filas que ya no están en el fichero también desaparecen de ella. Si el fichero ya no existe o no se puede leer, se le avisa y nada cambia. Si cambiaron las columnas propias del fichero, se le indica cuáles faltan o son nuevas, y nada cambia. Vuelva a crear la tabla con Obtener datos, o restaure las columnas en el fichero.

El vínculo al fichero se guarda en la tabla, dentro de un libro `.xlsx` guardado, en una parte que otros programas ignoran. El vínculo contiene la ruta completa del fichero en este equipo, así que quien reciba el libro puede leer esa ruta. Para quitarla antes de compartir el libro, use **Inspeccionar**, luego **Vínculos a ficheros de datos** y después **Quitar**. Una copia guardada en otro tipo de fichero no la conserva, y **Comprobar compatibilidad** lo indica. **Inspeccionar** enumera los vínculos en **Vínculos a ficheros de datos** y puede quitarlos. Las tablas y sus celdas se conservan.

Los ficheros se leen con límites: un fichero de hasta 64 MB, 200.000 filas, 256 columnas y 32.767 caracteres por celda. Se rechaza un XML con declaración de tipo de documento o entidades. Lo que quede cortado por un límite se indica.

## Consultas y conexiones

**Consultas y conexiones**, en el grupo **Obtener datos**, enumera cada tabla creada con Obtener datos. Cada fila muestra el nombre de la consulta, el fichero que lee, cuándo se ejecutó por última vez, las filas que devolvió y si puede ejecutarse. Elija una fila y haga clic en **Actualizar** para volver a leer su fichero, o en **Actualizar todo** para todas las consultas que pueden ejecutarse. Una consulta puede llevar pasos, como elegir columnas, filtrar filas, ordenar o cambiar una columna a número o a fecha. Actualizar los vuelve a ejecutar sobre el fichero tal como está ahora. Si un paso no puede ejecutarse, se le indica cuál es y por qué, y la tabla conserva sus datos anteriores. Una consulta guardada por una versión más nueva del programa aparece en la lista, no puede ejecutarse y se guarda tal como estaba. Una consulta que no se puede leer también aparece en la lista, y se indica.

Elija una fila y haga clic en **Editar** (o haga clic en una celda de la tabla y use **Editar consulta** en **Herramientas de tabla**) para ver y cambiar los pasos. La ventana enumera los pasos en orden y muestra las primeras 1.000 filas del fichero tras el paso elegido. Haga clic en el encabezado de una columna, o pulse la tecla Menú en una celda, para añadir un paso para esa columna: quitarla, elegir columnas, cambiarle el nombre, filtrar filas, ordenar o cambiar su tipo. **Cambiar nombre del paso**, **Editar configuración del paso**, **Eliminar paso**, **Subir** y **Bajar** cambian la lista; un paso que no puede ejecutarse indica por qué debajo, los pasos posteriores aparecen atenuados, y las filas mostradas son las de después del último paso que se ejecutó. **Cerrar y cargar** vuelve a leer el fichero a través de los pasos y coloca las filas en la tabla como un paso de **Deshacer**; **Cancelar** no cambia nada. La ventana pide confirmación antes de leer un fichero desde un libro abierto, igual que lo hace **Actualizar**.

Una fórmula, un gráfico u otro rango situado junto a la tabla de una consulta o debajo de ella lee las celdas donde están, no las filas que vio al principio. Por eso, si un paso o una **actualización** cambia el número de filas o cuáles son, lee lo que haya en esas celdas en ese momento.

Cuando abre un libro que hizo otra persona, sus consultas no se leen hasta que usted lo indique. La primera vez que haga clic en **Actualizar** o **Actualizar todo** para una consulta de un libro abierto, un cuadro muestra la ruta completa del fichero que el libro pide leer. Haga clic en **Leer el fichero** solo si confía en el origen del libro. **No leer** deja todo como estaba. Después de hacer clic en **Leer el fichero**, la ventana no vuelve a preguntar por el mismo fichero hasta que cierre el libro. La respuesta nunca se guarda en el libro. Si eligió **Actualizarlas** en **Opciones > Seguridad**, JeffCrunch también recuerda el par (este libro y ese fichero) en su propia configuración, y **Olvidar todo** allí lo borra. Una consulta que usted creó con **Desde fichero** se lee sin preguntar.

**Cambiar tipo** convierte una columna en texto, número o fecha. Un número puede llevar separador decimal y separador de miles, como 1.234,5 o 1,234.5. El separador de miles cuenta solo entre grupos de tres cifras, así que 12,34 no se lee como 1234. Una fecha se lee en el orden que elija, con cuatro cifras para el año. No se leen años de dos cifras, un número negativo entre paréntesis como (5) ni un porcentaje como 5%. El paso se detiene, indica el valor y su fila, y la tabla conserva sus datos anteriores. Los filtros y las ordenaciones colocan primero los números, luego las fechas escritas como año-mes-día, después el texto, y las celdas vacías al final. Un filtro que compara un número con texto o con una fecha no devuelve nada.

## Editar vínculos

Si un libro tiene fórmulas que leen otro libro (como ='[Precios.xlsx]Hoja1'!A1), **Editar vínculos**, en el grupo **Obtener datos**, enumera esos otros libros, que se llaman orígenes. Cada fila muestra dónde está el origen y su estado. Hasta que el libro se vuelva a abrir con sus orígenes, muestra los números que su fichero guardó a partir de ellos.

- **Comprobar estado** busca cada origen en este equipo y muestra **Encontrado**, o indica que no se encontró. Un origen en la web no se descarga, así que su estado indica que no se comprobó.
- **Actualizar valores** lee el origen elegido desde este equipo y da a cada celda que solo es una referencia a una de sus celdas el valor que tiene esa celda ahora. Una celda que hace más cosas con el valor, como `=[1]Precios!A1*2`, conserva el número que guardó su fichero, y el mensaje bajo la lista indica cuántas celdas se actualizaron y cuántas no. Actualizar valores es un solo paso, así que **Deshacer** devuelve los valores antiguos. Los valores nuevos también se escriben en la parte del vínculo dentro del fichero al guardar, así que el libro los muestra la próxima vez que se abra, incluso cuando el origen no esté.
- **Cambiar origen** le permite elegir otro fichero para el vínculo seleccionado, por ejemplo cuando el libro se ha movido. Las fórmulas se mantienen como están. La nueva ubicación se escribe en el fichero al guardar, y **Deshacer** revierte el cambio.
- **Abrir origen** abre el origen elegido en una nueva ventana, cuando se puede encontrar.
- **Romper vínculo** convierte cada celda que lee el origen elegido en el valor que muestra ahora, y un nombre que representaba un lugar en él en **#¡REF!**. JeffCrunch pregunta antes. Romper vínculo es un solo paso, así que **Deshacer** devuelve las fórmulas, los nombres y los vínculos, hasta que guarde el libro. Cuando no queda ningún vínculo, el fichero se guarda sin las partes que los contenían.

## Formulario

**Formulario** (en el grupo **Herramientas de datos** y en el cuadro de búsqueda) muestra una fila de una lista cada vez, como un pequeño formulario. Una lista es una tabla, o un rango de celdas con una fila de nombres arriba y una fila de datos debajo de cada nombre. Haga clic primero en cualquier celda de la lista.

- Cada cuadro es una columna, con el nombre de la fila superior como etiqueta. Escriba en un cuadro para cambiar el valor. Un cuadro atenuado contiene una fórmula: el formulario muestra el resultado, y la fórmula se cambia en la hoja.
- **Buscar siguiente** y **Buscar anterior** van a la fila siguiente y a la anterior. Pasar a otra fila, o pulsar **Intro**, escribe lo que usted ha introducido en esta.
- **Nuevo** muestra un formulario vacío. Rellénelo y luego pulse **Nuevo** de nuevo, **Buscar siguiente** o **Cerrar**. La fila se añade debajo de la última fila de la lista. Una tabla crece una fila. Si una celda bajo la lista no está vacía, el formulario se lo indica y no añade nada.
- **Eliminar** quita la fila que está viendo, después de pedir confirmación. Las filas que hay debajo suben. Una tabla conserva siempre al menos una fila de datos. Una fila oculta, o que un filtro oculta, no se muestra en el formulario, no se cuenta y nunca la elimina el formulario. Si la lista es demasiado larga para recorrerla entera, el formulario indica que solo muestra las primeras filas.
- **Restaurar** deshace lo que escribió en esta fila, antes de salir de ella.
- **Criterios** le permite buscar filas. Escriba una condición en uno o más cuadros y pulse **Buscar siguiente** o **Buscar anterior**. Una condición es un valor, como **Ana** (el texto coincide con el inicio de la palabra, y **?** y ***** representan letras), o un valor precedido de un signo: **>100**, **<=5**, **<>0**, **=Oslo**. Una fila debe cumplir todas las condiciones que escriba. Pulse **Formulario** para volver, o **Borrar** para empezar de nuevo. Mientras haya criterios establecidos, **Buscar siguiente** y **Buscar anterior** omiten las filas que no los cumplen.
- **Cerrar** escribe la fila y cierra el formulario.

Cada fila que cambie, añada o elimine es un paso, así que **Deshacer** en la hoja la revierte de una vez.

## Ordenar y filtrar

El grupo **Ordenar y filtrar** tiene los mismos comandos que el menú **Ordenar y filtrar** de la pestaña Inicio. Consulte [Ordenar y filtrar](sort-filter).

## Texto en columnas

Use esta herramienta cuando una columna contiene varios fragmentos de texto que quiere separar en columnas distintas, como «Smith, Ann, 31».

1. Seleccione las celdas de **una** columna.
2. Elija **Texto en columnas** en la pestaña **Datos**.
3. Elija cómo dividir el texto:
   - **Dividir con un separador**: marque los signos que separan los fragmentos: **Tabulación**, **Punto y coma**, **Coma**, **Espacio** u **Otro**, donde escribe su propio signo. **Tratar separadores consecutivos como uno** evita que dos comas seguidas generen un fragmento vacío. **Comillas de texto** indica el signo que encierra un fragmento que no debe dividirse, como «Lee, Bo». Dentro de las comillas, dos signos seguidos equivalen a uno.
   - **Dividir en posiciones fijas**: escriba las posiciones en las que empieza una columna nueva, contando caracteres desde 1. Por ejemplo, 5, 12 empieza una columna nueva en el quinto y en el duodécimo carácter.
4. Elija qué es cada fragmento: **General** lee los números y las fechas como si los hubiera escrito usted, y **Texto** conserva cada fragmento tal como está, de modo que «007» sigue siendo «007».
   Para tratar un fragmento de forma distinta, escriba su número en **Fragmento** y elija cómo se lee: **Igual que arriba**, **Tal como se escribió**, **Texto**, una fecha escrita como **mes, día, año**, **día, mes, año** o **año, mes, día**, o **Omitir**, que no coloca ese fragmento en ninguna parte. El primer fragmento es el 1. Un fragmento de fecha puede tener el mes con nombre (**5 mar 2024**, **5 de marzo de 2024**) en inglés o en su idioma, puede separarse con /, -, un punto, una coma o espacios, y puede ir seguido de una hora (**10:30**, **10:30:45** o **10:30 p. m.**). Un fragmento que no es una fecha en el orden elegido (un mes 13, un día que no existe, un año que no tiene dos o cuatro cifras, o una hora que no tiene sentido) se conserva como texto, tal como se escribió; nunca se lee en otro orden.
5. En **Colocar los fragmentos desde**, escriba la primera celda para los fragmentos. Al principio es la primera celda que seleccionó.
6. El cuadro bajo las opciones muestra las primeras filas divididas como eligió. Pulse **Aceptar**.

Los fragmentos se colocan en las celdas a la derecha de la primera celda, y reemplazan lo que hubiera en ellas. Texto en columnas es un paso que puede deshacer.

## Quitar duplicados

Use esta herramienta para conservar solo la primera de cada grupo de filas repetidas.

1. Seleccione las celdas de la lista, o una celda de ella. JeffCrunch toma todo el bloque de datos alrededor de una sola celda.
2. Elija **Quitar duplicados**.
3. Marque **Mis datos tienen fila de encabezado** si la primera fila contiene nombres. Esa fila se conserva y no se compara.
4. Marque las columnas que deben coincidir para que dos filas cuenten como repetidas. Dos filas se repiten solo cuando todas las columnas marcadas son iguales. Las mayúsculas y las minúsculas cuentan como iguales, y una fórmula cuenta como el valor que devuelve.
5. Pulse **Aceptar**. El cuadro le indica cuántas filas se han quitado y cuántas quedan.

Las filas situadas debajo de una fila eliminada suben dentro de las celdas seleccionadas, con sus formatos y fórmulas. Las celdas que quedan debajo de la selección no se mueven. Las filas vacías que quedan al final de la selección se borran. Quitar duplicados es un paso que puede deshacer.

## Buscar objetivo

Use esta herramienta cuando conoce el resultado que quiere, pero no el número que lo produce. Por ejemplo, una celda de pago contiene una fórmula que usa un tipo de interés, y quiere que el pago sea 500. Buscar objetivo prueba números en la celda del tipo hasta que el pago sea 500.

1. Elija **Buscar objetivo** en la pestaña **Datos**.
2. En **Celda con la fórmula**, escriba la celda que contiene la fórmula, como B3. Al principio es la celda que seleccionó.
3. En **Valor deseado**, escriba el resultado que quiere que dé la fórmula.
4. En **Celda que cambiar**, escriba la celda que Buscar objetivo puede modificar, como B1. Debe contener un número, no una fórmula.
5. Pulse **Aceptar**.

Si Buscar objetivo encuentra un número, este se queda en la celda que cambiar, y la barra de estado indica cuál es. Si no lo consigue, nada cambia y se le avisa. Pruebe con un número inicial distinto en la celda que cambiar, y compruebe que la fórmula realmente usa esa celda. Buscar objetivo es un paso que puede deshacer.

## Administrador de escenarios

Un escenario es un conjunto con nombre de valores para algunas celdas. Use escenarios para probar situaciones de «qué pasa si» en una misma hoja. Por ejemplo, guarde un escenario «Ventas bajas» y otro «Ventas altas» para las mismas celdas de entrada, y muestre el que quiera revisar.

1. Elija **Administrador de escenarios** en la pestaña **Datos**.
2. Pulse **Agregar**. Escriba un nombre, como Ventas altas. En **Celdas que cambiar**, escriba las celdas que el escenario establece, como B1:B3 o D5. Un escenario puede cambiar hasta 32 celdas. Las celdas que seleccionó se rellenan por usted. Cada celda empieza con el valor que tiene ahora. Escriba en la tabla el valor que debe usar este escenario, y pulse **Aceptar**.
3. Elija un escenario de la lista y pulse **Mostrar** para poner sus valores en las celdas. Hacer doble clic en un nombre hace lo mismo. Pulse **Editar** para cambiar su nombre, su comentario o sus valores. Pulse **Eliminar** para quitarlo.

Mostrar, Agregar, Editar y Eliminar son cada uno un paso que puede deshacer.

**Resumen** coloca todos los escenarios uno al lado de otro en una hoja nueva llamada Resumen de escenarios. Pide las celdas de resultado, que son las celdas que quiere comparar, como el total en B10. Para cada escenario, el resumen muestra los valores de las celdas que cambian y el resultado de las celdas de resultado, calculado con los valores de ese escenario. Una columna llamada Valores actuales muestra cómo estaban las celdas cuando creó el resumen. Sus propias celdas se dejan como estaban.

Los escenarios se guardan en el libro. Un libro hecho por otro programa conserva sus escenarios, y aquí los verá. Una copia guardada como fichero .xls antiguo o como .ods no los conserva, y el guardado se lo indica.

## Subtotales

Use esta herramienta para colocar una fila de totales debajo de cada grupo de filas que tienen el mismo valor en una columna, y un total general al final. La lista necesita una fila de encabezado, y conviene ordenarla por la columna que agrupa, para que los valores iguales queden juntos.

1. Seleccione una celda de la lista.
2. Elija **Subtotal** en el grupo **Esquema** de la pestaña **Datos**.
3. En **En cada cambio en**, elija la columna que agrupa las filas, como Región.
4. En **Usar función**, elija lo que se calcula: **Suma**, **Cuenta**, **Promedio**, **Máx**, **Mín** y otras.
5. En **Agregar subtotal a**, marque cada columna que se va a totalizar.
6. Deje marcado **Reemplazar subtotales actuales** para sustituir los subtotales que ya existan.
7. **Resumen debajo de los datos** empieza como lo tenga el esquema de la hoja. Déjelo marcado para colocar cada fila de total debajo de su grupo, o desmárquelo para colocar cada fila de total encima de su grupo, con el total general arriba. Pulse **Aceptar**.

Cada fila de total dice «Total Este» (o el valor al que corresponde) y contiene una fórmula SUBTOTAL, de modo que no incluye las otras filas de total. Las filas de cada grupo quedan agrupadas, así que puede usar los botones 1, 2 y 3 junto a las filas para mostrar solo los totales. Para quitar los totales, abra **Subtotal** de nuevo y pulse **Quitar todo**. Si los totales pasaron al otro lado de una hoja que ya tenía sus propios grupos, la barra de estado indica que esos grupos tienen ahora sus filas de resumen en ese lado, y Quitar todo devuelve el lado a como estaba antes del primer subtotal, salvo que lo haya cambiado usted después. Cuando los totales están arriba, los botones del esquema se sitúan en las filas de total, de modo que un botón de más o de menos junto a «Total Este» muestra u oculta las filas de Este que hay debajo. Si desmarca **Reemplazar subtotales actuales**, los nuevos totales deben ir en el mismo lado que los que ya existen. Si no, nada se cambia y un mensaje lo indica. Agregar o quitar subtotales es un paso que puede deshacer.

## Filtro avanzado

Los botones de filtro eligen filas por una columna cada vez. **Avanzado** (en el grupo **Ordenar y filtrar**) le permite escribir las condiciones en la hoja, así que pueden ser tan largas como necesite.

1. Junto a la lista, copie los encabezados de las columnas que quiere probar en una fila de celdas vacías.
2. Debajo de cada encabezado, escriba una condición. Las condiciones de la **misma fila** deben cumplirse todas (esto es «y»). Las condiciones de **filas distintas** son alternativas: una fila de la lista debe cumplir solo una de esas filas (esto es «o»).
3. Elija **Avanzado**. Compruebe que **Rango de la lista** es la lista con su fila de encabezado, y escriba en **Rango de condiciones** las celdas de sus encabezados y condiciones.
4. Elija **Ocultar las demás filas de la lista**, o **Copiar las filas en otra ubicación** y escriba la primera celda del destino, como H1. Marque **Omitir las filas que repiten una anterior** para copiar solo una de cada una.
5. Pulse **Aceptar**.

Cómo escribir una condición:

- Una palabra, como **An**, selecciona el texto que empieza por ella. Las mayúsculas y las minúsculas cuentan como iguales. **?** representa cualquier carácter y ***** cualquier secuencia de caracteres.
- Un número selecciona las celdas que son iguales a él.
- **=Ana** selecciona el texto que es exactamente Ana. **=** solo selecciona las celdas vacías.
- **>**, **>=**, **<**, **<=** y **<>** (distinto de) delante de un número o una palabra comparan con él, como **>25**. **<>** solo selecciona las celdas que no están vacías.

Una fila de condiciones sin nada en ella selecciona todas las filas. Para volver a mostrar las filas ocultas, elija **Borrar**. La copia se hace al momento y no cambia cuando cambia la lista. Filtro avanzado es un paso que puede deshacer.

## Validación de datos

Use esta herramienta para indicar qué se puede escribir en algunas celdas, de modo que una entrada incorrecta se detenga o se cuestione.

1. Seleccione las celdas.
2. Elija **Validación de datos** en el grupo **Herramientas de datos** de la pestaña **Datos**.
3. En la pestaña **Configuración**, elija qué **Permitir**: **Cualquier valor** (sin regla), **Número entero**, **Decimal**, **Lista**, **Fecha**, **Hora**, **Longitud de texto** o **Personalizada**.
4. Para un número, una fecha, una hora o una longitud de texto, elija **Datos** (**entre**, **no entre**, **igual a**, etc.) y escriba los límites. Un límite puede ser un valor o una fórmula que empiece por =.
5. Para una **Lista**, escriba las opciones separadas por comas, como Rojo,Verde,Azul, o escriba un rango de celdas después de =, como =$A$1:$A$5. La celda muestra entonces una flecha con las opciones. Desactive **Lista desplegable en celda** para ocultar la flecha.
6. Para **Personalizada**, escriba una fórmula que empiece por =. La entrada se permite cuando la fórmula es verdadera.
7. **Omitir espacios en blanco** deja pasar una celda vacía.

En la pestaña **Mensaje de entrada**, marque la casilla y escriba un título y un mensaje. Se muestran junto a la celda cada vez que se selecciona.

En la pestaña **Alerta de error**, elija qué ocurre con una entrada no permitida. **Detener** la rechaza. **Advertencia** pregunta si debe conservarla. **Información** avisa a la persona y la conserva. Escriba un título y un mensaje para la alerta.

**Marcar datos no válidos** (junto a **Validación de datos**) coloca un óvalo rojo alrededor de cada celda de la hoja cuyo valor su regla no permite, como un número que había antes de la regla, o el resultado de una fórmula. Un mensaje le indica si todas las celdas son correctas. Una celda que corrija pierde su óvalo. **Borrar círculos de validación** quita todos los óvalos.

**Borrar todo** quita las reglas de las celdas seleccionadas. La nueva regla reemplaza cualquier regla que tuvieran las celdas seleccionadas; las demás celdas conservan las suyas. Cambiar reglas es un paso que puede deshacer, y las reglas se guardan en el fichero.

## Consolidar

Use esta herramienta para combinar en una sola tabla rangos parecidos, como la misma tabla de varias hojas.

1. Elija **Consolidar** en el grupo **Herramientas de datos** de la pestaña **Datos**.
2. Elija la **Función** con la que combinar, como **Suma** o **Promedio**.
3. Escriba un rango en el cuadro y pulse **Agregar**. Use **Hoja2!A1:C10** para un rango de otra hoja. Agregue cada rango que quiera combinar. Seleccione un rango de la lista y pulse **Eliminar** para quitarlo.
4. Si los rangos tienen nombres en su primera fila, marque **La fila superior contiene los nombres de las columnas**. Si tienen nombres en su primera columna, marque **La columna izquierda contiene los nombres de las filas**.
5. En **Colocar el resultado en**, escriba la primera celda del resultado.
6. Marque **Crear vínculos a los datos de origen** si cada resultado debe ser una fórmula que lee sus celdas de origen, de modo que cambie cuando cambien ellas. Sin esta opción, los resultados son números fijos.
7. Pulse **Aceptar**.

Sin nombres marcados, se combina la celda que ocupa el mismo lugar en cada rango (la primera celda de cada rango, después la segunda, y así sucesivamente). Con los nombres marcados, se combinan las celdas con los mismos nombres, estén donde estén en cada rango, y un nombre que solo tienen algunos rangos también recibe una fila o columna. Consolidar es un paso que puede deshacer.

## Hoja de previsión

La Hoja de previsión crea una hoja nueva con una tabla y un gráfico de valores futuros, calculados a partir de una serie temporal y de una serie de valores. Encuentra la tendencia y la temporada que se repite en los valores, y añade una banda dentro de la cual es probable que se sitúen los valores futuros.

1. Seleccione la línea temporal y los valores, dos columnas juntas (primero la línea temporal). La línea temporal son fechas o números separados por la misma distancia, como cada mes o cada 5 unidades. Una primera fila de nombres se omite.
2. Elija **Hoja de previsión** en el grupo **Previsión** de la pestaña **Datos**.
3. Una imagen muestra la previsión y cambia a medida que cambia las opciones. Elija **Gráfico de líneas** o **Gráfico de columnas**.
4. Configure las opciones:
   - **Rango de la línea temporal** y **Rango de valores** son las celdas que se leen. Escriba aquí otras celdas si la selección era incorrecta.
   - **Inicio de la previsión** está vacío para empezar después del último punto. Una fecha o número anterior al último punto empieza allí y usa solo los puntos anteriores a él, de modo que puede comparar la previsión con lo que ocurrió.
   - **Fin de la previsión** es el último momento que se prevé. Se prevén como máximo 10.000 puntos.
   - **Intervalo de confianza** indica cuán seguro es el margen, 95 % al principio.
   - **Estacionalidad** se obtiene observando los valores, o puede indicar la longitud de la temporada en puntos, o elegir ninguna. Los valores deben contener dos temporadas completas.
   - **Completar los puntos que faltan con** indica qué recibe un momento que no tiene valor: una línea recta entre sus vecinos, o cero.
   - **Agregar duplicados usando** indica cómo se combinan los valores en el mismo momento: Promedio, Cuenta, CuentaA, Máx, Mediana, Mín o Suma.
   - **Incluir estadísticas de previsión** agrega una tabla con Alfa, Beta, Gamma, MASE, SMAPE, MAE y RMSE, que indican lo bien que se ajusta la previsión a los valores.
5. Si algo está mal, el cuadro lo explica con palabras sencillas (pasos que no son iguales, muy pocos puntos, texto en los valores), y **Crear** no se activa.
6. Pulse **Crear**.

La hoja nueva se coloca antes de la que estaba usando. Su tabla tiene las columnas Línea temporal, Valores, Previsión, Límite inferior de confianza y Límite superior de confianza. La Previsión y los límites son fórmulas que usan `PREVISION.ETS` y `PREVISION.ETS.CONFINT` sobre las columnas Línea temporal y Valores de la propia tabla, así que se vuelven a calcular cuando cambia un valor. El gráfico muestra los valores, la previsión y la banda. Hoja de previsión es un paso que puede deshacer.

Los números pueden diferir en unos pocos por ciento de los de otros programas de hojas de cálculo, que usan su propio método para ajustar el suavizado, y una previsión que ya contiene un fichero conserva los valores que guardó el fichero hasta que cambien los datos que lee.

No se usa un fichero con más de 1.000.000 de puntos.
