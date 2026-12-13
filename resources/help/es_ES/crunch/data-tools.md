# Herramientas de datos
<!-- keywords: previsión, hoja de previsión, pronóstico, valores futuros, intervalo de confianza, estacionalidad, tendencia, suavizado, formulario, formulario de datos, entrada de datos, registro, registros, nuevo registro, buscar siguiente, buscar anterior, criterios, administrador de escenarios, escenarios, y si, qué pasaría si, resumen de escenarios, datos, pestaña datos, texto en columnas, dividir, separador, coma, tabulación, ancho fijo, quitar duplicados, buscar objetivo, subtotal, totales, filtro avanzado, condiciones, validación de datos, marcar datos no válidos, óvalo rojo, borrar círculos de validación, consolidar, combinar rangos, permitir, lista, desplegable, mensaje de entrada, alerta de error, filas repetidas, único, archivo de texto, csv, desde texto, columnas, delimitador, comillas, editar vínculos, actualizar valores, cambiar origen, vínculos, externo, origen, romper vínculo, comprobar estado, abrir origen, fichero de texto -->

La pestaña **Datos** tiene las herramientas que trabajan con una lista de valores: obtener texto de un fichero, ordenar una lista, dividir un texto en columnas y quitar filas repetidas.

## Importar texto a la hoja

**Importar texto a la hoja** está en el grupo **Obtener datos**, junto a **Desde texto/CSV**. Desde texto/CSV abre un fichero como un libro nuevo. Este comando coloca los valores del fichero en la hoja en la que está trabajando, empezando por la celda seleccionada. Elija un fichero y se abre la misma ventana para indicar cómo se divide el fichero en columnas y qué contiene cada columna (véase más abajo). Los valores se introducen como un paso de **Deshacer** y sustituyen lo que contenían esas celdas.

Hay algunos límites, y se le avisa cuando se alcanza uno:

- Solo se lee un fichero de texto con valores (.csv, .tsv o .txt). Un libro o cualquier otro tipo de fichero se rechaza, aunque su nombre termine en .csv. Para verlo, use **Abrir**.
- Un campo sigue siendo texto a menos que sea un número sencillo, de modo que un código como 007 conserva sus ceros. Un campo que empieza por un signo igual solo se convierte en fórmula si está marcada la casilla **Leer fórmulas** y el fichero no procede del exterior, como una descarga. Un fichero procedente del exterior conserva esos campos como texto, y se le avisa.
- Un paso introduce como máximo 100 000 celdas. Las líneas que no caben se omiten.
- La hoja termina en su última fila y columna. Las columnas y líneas que quedan más allá de ese borde se omiten. Si la celda seleccionada está tan lejos que no cabe nada, no se importa nada y se le pide que seleccione una celda más cerca del inicio.
- Solo se leen los primeros 32 megabytes de un fichero, y se le avisa cuando el resto se ha omitido.

Cuando se omite algo, el mensaje indica cuántas líneas y columnas son, y recuerda que **Abrir fichero de texto** en la pestaña Archivo abre el fichero completo como un libro propio.

## Desde texto/CSV

**Desde texto/CSV** abre un fichero de texto (.csv, .tsv o .txt). Es lo mismo que **Abrir fichero de texto** en la pestaña Archivo. JeffCrunch pregunta cómo se divide el fichero en columnas y qué contiene cada columna, y después lo muestra como un libro nuevo. La misma ventana se abre al abrir un fichero de texto o al usar **Pegar importación de texto**.

La ventana adivina qué contiene cada columna a partir de las primeras 200 filas del fichero y muestra la suposición en el cuadro situado encima de la columna. Cambie cualquier columna antes de abrir el fichero. Un tipo que usted cambie nunca se sustituye por una suposición posterior, aunque después cambie el separador. Una suposición solo hace tres cosas con una columna: la deja como **Tal cual**, que es como se lee un fichero cuando no se adivina nada; la convierte en **Texto** para protegerla; o convierte la columna en fechas en un orden que demuestran los valores. Estas son las reglas:

- Una columna sigue como **Tal cual** cuando Tal cual lee bien sus valores: números, verdadero y falso, horas, fechas escritas con nombres de mes, números con signo como -5 y +3, palabras y números de versión como 1.13.2. Cambiarlos solo empeoraría las cosas.
- Una columna es de **fecha** solo cuando todos sus valores tienen un año de cuatro cifras (o son una fecha completa como 2024-05-13) y se leen como fecha en un orden y en ningún otro (mes, día, año; día, mes, año; o año, mes, día). Sus fechas se muestran como se muestran las fechas que usted escribe. Cuando más de un orden encaja con todos los valores, como 05/06/2024, la columna se mantiene como **Texto**, la ventana la indica y usted elige el orden en su cuadro.
- Los valores con tres números y sin año de cuatro cifras, como 1.13.2 o 13.05.24, nunca se convierten en fechas por la suposición. Si Tal cual los mantendría como texto, la columna queda como Tal cual; si Tal cual los convertiría en fechas, la columna es **Texto**. En cualquiera de los dos casos, la ventana indica una columna que podría ser de fechas con años de dos cifras, para que elija un orden.
- Una columna es **Texto** cuando un valor tiene un cero delante de más cifras o tiene más de 15 cifras, cuando un signo más va delante de siete o más cifras (un número de teléfono), o cuando un exponente como 1E5 aparece junto a otros valores.
- Un valor que empieza por un signo igual queda a cargo de la casilla **Leer fórmulas**. Si la casilla está marcada, la columna se queda como Tal cual para que el valor se lea como fórmula. Si no está marcada, la columna es **Texto**.
- Marque **La primera fila tiene nombres de columna** y la primera fila no se usa para la suposición. La ventana la marca cuando la primera fila es texto sobre números o fechas.
- Las columnas posteriores a las primeras 100 se importan como texto.

Solo se miran las primeras 200 filas, así que un valor más abajo puede ser una sorpresa. En una columna de fechas, un valor más abajo que no sea una fecha en el orden elegido se importa como texto, nunca como una fecha incorrecta. En una columna de Texto, cada valor se importa tal como está escrito. En una columna Tal cual, un valor más abajo se lee como Tal cual lo leería en cualquier otro lugar.

**Pegar importación de texto** introduce el texto como si lo hubiera escrito usted, con sus propios separadores decimales y de miles, así que su ventana no tiene cuadros para esos separadores, y la suposición lee el texto del mismo modo que lo hace el pegado. La ventana de un fichero sí los tiene.

## Desde fichero

**Desde fichero**, en el grupo **Obtener datos**, carga las filas de un fichero JSON, de un fichero XML o de otro libro como una tabla. Solo puede cargarse un fichero de este equipo. Una dirección web o un fichero de otro equipo se rechazan.

1. Haga clic en **Desde fichero**, después en **Examinar** y elija el fichero. Las primeras filas se muestran enseguida, con el tipo que JeffCrunch encontró para cada columna a partir de esas primeras filas: número, fecha, verdadero o falso, o texto. El fichero completo se comprueba al cargarlo, así que una columna puede acabar como texto. Nada de la hoja cambia hasta que haga clic en **Cargar**.
2. Cuando el fichero contiene más de una lista, elija la que se va a cargar. En un fichero JSON es una lista de elementos con valores con nombre, como `$.items`. En un fichero XML es un elemento que se repite, como `/feed/entry`. En un libro es una hoja, una tabla o un rango con nombre.
3. Un elemento JSON dentro de otro elemento se convierte en una columna llamada `externo.interno`, hasta cuatro niveles. Una lista de valores simples se une en una sola celda (los primeros 10 000 valores), o se reparte en columnas (las primeras 16), según elija. En XML, los atributos y los elementos secundarios se convierten en columnas. Dos valores distintos nunca comparten columna: cuando dos recibirían el mismo nombre, al segundo se le añade un número o, en XML, su prefijo, y una nota lo indica. Un nombre repetido dentro de un mismo elemento JSON conserva su último valor, y una nota lo indica. Un número demasiado grande o demasiado pequeño para una celda se conserva como texto, tal como está escrito, y un carácter que no se puede leer se muestra con un carácter de sustitución; ambos casos se anotan.
4. Marque **Cargar todas las columnas como texto** para conservar cada valor tal como está escrito. Una columna de números con cero inicial, como 007, siempre se conserva como texto.
5. Escriba la celda donde va la tabla y haga clic en **Cargar**. Si la tabla cubriría celdas que contienen algo, JeffCrunch pregunta antes de sustituirlas. Si no hay espacio, o la hoja está protegida, se le avisa y no cambia nada.

La tabla es un paso de **Deshacer**. Recuerda el fichero y sus opciones. Para leer de nuevo el fichero, haga clic en una celda de la tabla y después en **Actualizar** de la pestaña Datos. **Actualizar todo** es el botón grande situado junto a él: lee todas las tablas creadas con Obtener datos y después actualiza todas las tablas dinámicas, todo como un paso de Deshacer. La tabla crece o se reduce según las filas del fichero. Las columnas que añada junto a la tabla se conservan: una fórmula que copió hacia abajo se copia en las filas nuevas, y las filas que han desaparecido del fichero también desaparecen de ellas. Si el fichero ya no existe o no se puede leer, se le avisa y no cambia nada. Si cambiaron las columnas propias del fichero, se le indica cuáles faltan o son nuevas, y no cambia nada. Vuelva a crear la tabla con Obtener datos, o restaure las columnas en el fichero.

El vínculo al fichero se guarda en la tabla, dentro de un libro `.xlsx` guardado, en una parte que otros programas ignoran. El vínculo contiene la ruta completa del fichero en este equipo, así que cualquiera que reciba el libro puede leer esa ruta. Para eliminarla antes de compartir el libro, use **Inspeccionar**, después **Vínculos a ficheros de datos** y luego **Quitar**. Una copia guardada como otro tipo de fichero no conserva el vínculo, y **Comprobar compatibilidad** lo indica. **Inspeccionar** enumera los vínculos en **Vínculos a ficheros de datos** y puede quitarlos. Las tablas y sus celdas se conservan.

Los ficheros se leen con límites: un fichero de hasta 64 MB, 200 000 filas, 256 columnas y 32 767 caracteres por celda. No se admite un XML con declaración de tipo de documento o entidades. Todo lo que recorte un límite se indica.

## Consultas y conexiones

**Consultas y conexiones**, en el grupo **Obtener datos**, enumera todas las tablas creadas con Obtener datos. Cada fila muestra el nombre de la consulta, el fichero que lee, cuándo se ejecutó por última vez, las filas que devolvió y si puede ejecutarse. Elija una fila y haga clic en **Actualizar** para leer su fichero de nuevo, o haga clic en **Actualizar todo** para todas las consultas que pueden ejecutarse. Una consulta puede llevar pasos, como elegir columnas, filtrar filas, ordenar o convertir una columna en número o fecha. Actualizar los vuelve a ejecutar sobre el fichero tal como está ahora. Si un paso no puede ejecutarse, se le indica cuál es y por qué, y la tabla conserva sus datos anteriores. Una consulta guardada por una versión más reciente del programa aparece en la lista, no puede ejecutarse y se guarda tal como estaba. Una consulta que no se puede leer también aparece en la lista, y se indica.

Elija una fila y haga clic en **Editar** (o haga clic en una celda de la tabla y use **Editar consulta** en **Herramientas de tabla**) para ver y cambiar los pasos. La ventana enumera los pasos en orden y muestra las primeras 1 000 filas del fichero tras el paso que elija. Haga clic en el encabezado de una columna, o pulse la tecla Menú en una celda, para añadir un paso para esa columna: quitarla, elegir columnas, cambiarle el nombre, filtrar filas, ordenar o cambiar su tipo. **Cambiar nombre del paso**, **Editar configuración del paso**, **Eliminar paso**, **Subir** y **Bajar** modifican la lista; un paso que no puede ejecutarse indica por qué bajo él, y los pasos posteriores aparecen atenuados; y las filas que se muestran son las de después del último paso que se ejecutó. **Cerrar y cargar** vuelve a leer el fichero a través de los pasos y coloca las filas en la tabla como un paso de **Deshacer**; **Cancelar** no cambia nada. La ventana pregunta antes de leer un fichero desde un libro abierto, como lo hace **Actualizar**.

Una fórmula, un gráfico u otro rango junto a la tabla de una consulta, o debajo de ella, lee las celdas donde están, no las filas que vio al principio. Así que, cuando un paso o una **Actualización** cambian el número de filas o cuáles son, leen lo que haya en esas celdas en ese momento.

Cuando abre un libro que hizo otra persona, sus consultas no se leen hasta que usted lo indique. La primera vez que haga clic en **Actualizar** o **Actualizar todo** para una consulta de un libro abierto, aparece un cuadro con la ruta completa del fichero que el libro pide leer. Haga clic en **Leer el fichero** solo si confía en el origen del libro. **No leer** deja todo como estaba. Después de hacer clic en **Leer el fichero**, esa ventana no vuelve a preguntar por el mismo fichero hasta que cierre el libro. La respuesta nunca se guarda en el libro. Si eligió **Actualizarlas** en **Opciones > Seguridad**, JeffCrunch también recuerda el par (este libro y ese fichero) en su propia configuración, y **Olvidar todo** allí lo borra. Una consulta que usted mismo creó con **Desde fichero** se lee sin preguntar.

**Cambiar tipo** convierte una columna en texto, número o fecha. Un número puede tener separador decimal y separador de miles, como 1.234,5 o 1,234.5. El separador de miles solo cuenta entre grupos de tres cifras, así que 12,34 no se lee como 1234. Una fecha se lee en el orden que elija, con cuatro cifras para el año. No se leen años de dos cifras, un número negativo entre paréntesis como (5) ni un porcentaje como 5%. El paso se detiene, indica el valor y su fila, y la tabla conserva sus datos anteriores. Los filtros y ordenaciones colocan primero los números, después las fechas escritas como año-mes-día, luego el texto, y los vacíos al final. Un filtro que compara un número con texto o con una fecha no conserva nada.

## Editar vínculos

Si un libro tiene fórmulas que leen otro libro (como ='[Precios.xlsx]Hoja1'!A1), **Editar vínculos**, en el grupo **Obtener datos**, enumera esos otros libros, que se llaman orígenes. Cada fila muestra dónde está el origen y su estado. Hasta que el libro se vuelva a abrir con sus orígenes, muestra los números que su fichero guardó de ellos.

- **Comprobar estado** busca cada origen en este equipo y muestra **Encontrado**, o indica que no se encontró. Un origen en la web nunca se descarga: su estado indica **No actualizado**, **Actualizar valores** y **Cambiar origen** a una dirección web no cambian nada, y se muestran los valores guardados en el fichero. El vínculo se conserva tal como estaba al guardar.
- **Actualizar valores** lee el origen elegido desde este equipo y da a cada celda que es solo una referencia a una de sus celdas el valor que tiene esa celda ahora. Una celda que hace más con el valor, como `=[1]Precios!A1*2`, conserva el número que guardó su fichero, y el mensaje bajo la lista indica cuántas celdas se actualizaron y cuántas no. Actualizar valores es un solo paso, así que **Deshacer** devuelve los valores antiguos. Los nuevos valores también se escriben en la parte del vínculo dentro del fichero al guardar, de modo que el libro los muestra la próxima vez que se abra, aunque el origen no esté.
- **Cambiar origen** le permite elegir otro fichero para el vínculo elegido, por ejemplo cuando el libro se ha movido. Las fórmulas se quedan como están. El nuevo lugar se escribe en el fichero al guardar, y **Deshacer** anula el cambio.
- **Abrir origen** abre el origen elegido en una nueva ventana, cuando puede encontrarse.
- **Romper vínculo** convierte cada celda que lee el origen elegido en el valor que muestra ahora, y un nombre que representaba un lugar de ese origen en **#¡REF!**. JeffCrunch pregunta antes. Romper vínculo es un solo paso, así que **Deshacer** devuelve las fórmulas, los nombres y los vínculos, hasta que guarde el libro. Cuando no queda ningún vínculo, el fichero se guarda sin las partes que los contenían.

### Escribir un vínculo a otro libro

Puede escribir el nombre de un libro en una fórmula, como `=[Precios.xlsx]Hoja1!A1*10`, o con una carpeta, como `='Presupuestos/[Precios.xlsx]Hoja1'!A1` o `='/home/yo/Presupuestos/[Precios.xlsx]Hoja1'!A1`. Si ese libro está abierto, la fórmula lo lee. Si no lo está, JeffCrunch busca en la carpeta de este libro (o en la carpeta que escribió), y no se lee nada hasta que un cuadro le muestre la ruta completa del fichero y usted haga clic en **Leer el fichero**. Si hace clic en **No leer**, o el fichero no está, la fórmula no se introduce y un mensaje indica el motivo. Un libro que aún no ha guardado no tiene carpeta, así que guárdelo primero. La respuesta se recuerda igual que para los vínculos de un libro que abre (véase Seguridad). Una dirección web nunca se lee, y un libro de otro equipo no se lee desde una fórmula: use **Editar vínculos** para eso. Un libro abierto desde una copia que JeffCrunch guardó tras un fallo nunca lee sus vínculos al abrirse; se muestran los valores guardados en él, y **Actualizar valores** queda en sus manos. Solo lo que escribe usted mismo, en una celda o en el formulario de datos, puede plantear esta pregunta: un valor guardado en un escenario, un control de formulario o una lista nunca crea un vínculo a un libro que no está abierto, y para ellos no se pregunta ni se lee nada. Una dirección web, un fichero de otro equipo y un nombre que este programa no lee (como `CON` o un nombre que empieza por `\\?\`) nunca se leen desde una fórmula, y el mensaje muestra solo el principio y el final de un nombre muy largo.

## Formulario

**Formulario** (en el grupo **Herramientas de datos**, y en el cuadro de búsqueda) muestra una fila de una lista cada vez, en un pequeño formulario. Una lista es una tabla, o un rango de celdas con una fila de nombres arriba y una fila de datos bajo cada nombre. Haga clic primero en cualquier celda de la lista.

- Cada cuadro es una columna, con la etiqueta del nombre de la fila superior. Escriba en un cuadro para cambiar el valor. Un cuadro atenuado contiene una fórmula: el formulario muestra el resultado, y cambia la fórmula en la hoja.
- **Buscar siguiente** y **Buscar anterior** van a la fila siguiente y a la anterior. Ir a otra fila, o pulsar **Intro**, escribe en esta fila lo que haya escrito.
- **Nuevo** muestra un formulario vacío. Rellénelo y pulse **Nuevo** de nuevo, **Buscar siguiente** o **Cerrar**. La fila se añade debajo de la última fila de la lista. Una tabla crece una fila. Si una celda debajo de la lista no está vacía, el formulario se lo indica y no añade nada.
- **Eliminar** quita la fila que está viendo, tras preguntárselo. Las filas de debajo suben. Una tabla siempre conserva al menos una fila de datos. Una fila oculta, o que un filtro oculta, no se muestra en el formulario, no se cuenta y nunca la elimina el formulario. Si la lista es tan larga que no puede recorrerse entera, el formulario indica que solo muestra las primeras filas.
- **Restaurar** deshace lo que escribió en esta fila, antes de salir de ella.
- **Criterios** le permite buscar filas. Escriba una condición en uno o más cuadros y pulse **Buscar siguiente** o **Buscar anterior**. Una condición es un valor, como **Ana** (el texto coincide con el inicio de la palabra, y **?** y ***** representan letras), o un valor precedido de un signo: **>100**, **<=5**, **<>0**, **=Oslo**. Una fila debe cumplir todas las condiciones que escriba. Pulse **Formulario** para volver, o **Borrar** para empezar de nuevo. Mientras haya criterios establecidos, **Buscar siguiente** y **Buscar anterior** omiten las filas que no los cumplen.
- **Cerrar** escribe la fila y cierra el formulario.

Cada fila que cambie, añada o elimine es un paso, así que **Deshacer** en la hoja la anula de una vez.

## Ordenar y filtrar

El grupo **Ordenar y filtrar** tiene los mismos comandos que el menú **Ordenar y filtrar filas** de la pestaña Inicio. Véase [Ordenar y filtrar](sort-filter).

## Texto en columnas

Use esta herramienta cuando una columna contiene varios trozos de texto que quiere en columnas separadas, como «Smith, Ann, 31».

1. Seleccione las celdas de **una** columna.
2. Elija **Texto en columnas** en la pestaña **Datos**.
3. Elija cómo dividir el texto:
   - **Dividir en un separador**: marque los signos que separan los trozos: **Tabulación**, **Punto y coma**, **Coma**, **Espacio** u **Otro**, donde escribe su propio signo. **Tratar separadores consecutivos como uno** evita que dos comas seguidas creen un trozo vacío. **Texto entre comillas** indica el signo que encierra un trozo que no debe dividirse, como «Lee, Bo». Dentro de las comillas, dos signos seguidos representan uno.
   - **Dividir en posiciones fijas**: escriba las posiciones donde empieza una columna nueva, contando caracteres desde 1. Por ejemplo, 5, 12 empieza una columna nueva en el quinto y en el duodécimo carácter.
4. Elija qué es cada trozo: **General** lee números y fechas como si los hubiera escrito usted, y **Texto** conserva cada trozo tal cual, de modo que «007» se mantiene como «007».
   Para tratar un trozo de forma distinta, escriba su número en **Trozo** y elija cómo se lee: **Igual que arriba**, **Tal cual**, **Texto**, una fecha escrita como **mes, día, año**, **día, mes, año** o **año, mes, día**, u **Omitir**, que no coloca ese trozo en ningún sitio. El primer trozo es el 1. Un trozo de fecha puede tener el mes con nombre (**5 mar 2024**, **5 de marzo de 2024**) en inglés o en su idioma, puede separarse con /, -, un punto, una coma o espacios, y puede ir seguido de una hora (**10:30**, **10:30:45** o **10:30 PM**). Un trozo que no es una fecha en el orden elegido (un mes 13, un día que no existe, un año que no tiene dos ni cuatro cifras, o una hora que no tiene sentido) se conserva como texto, tal como se escribió; nunca se lee en otro orden.
5. En **Colocar los trozos desde**, escriba la primera celda para los trozos. Empieza en la primera celda que seleccionó.
6. El cuadro bajo las opciones muestra las primeras filas divididas como usted eligió. Pulse **Aceptar**.

Los trozos se colocan en las celdas a la derecha de la primera celda, y sustituyen lo que había en ellas. Texto en columnas es un paso que puede deshacer.

## Quitar duplicados

Use esta herramienta para conservar solo la primera de cada grupo de filas repetidas.

1. Seleccione las celdas de la lista, o una celda de ella. JeffCrunch toma todo el bloque de datos alrededor de una sola celda.
2. Elija **Quitar duplicados**.
3. Marque **Mis datos tienen fila de encabezado** si la primera fila contiene nombres. Esa fila se conserva y no se compara.
4. Marque las columnas que deben coincidir para que dos filas cuenten como repetidas. Dos filas se repiten solo cuando todas las columnas marcadas son iguales. Las mayúsculas y las minúsculas cuentan como iguales, y una fórmula cuenta como el valor que da.
5. Pulse **Aceptar**. El cuadro indica cuántas filas se quitaron y cuántas quedan.

Las filas situadas debajo de una fila eliminada suben dentro de las celdas seleccionadas, con sus formatos y fórmulas. Las celdas bajo la selección no se mueven. Las filas vacías que quedan al final de la selección se borran. Quitar duplicados es un paso que puede deshacer.

## Buscar objetivo

Use esta herramienta cuando conoce el resultado que quiere, pero no el número que lo produce. Por ejemplo, una celda de pago contiene una fórmula que usa un tipo de interés, y quiere que el pago sea 500. Buscar objetivo prueba números en la celda del tipo hasta que el pago es 500.

1. Elija **Buscar objetivo** en la pestaña **Datos**.
2. En **Celda con la fórmula**, escriba la celda que contiene la fórmula, como B3. Empieza en la celda seleccionada.
3. En **Valor deseado**, escriba el resultado que quiere que dé la fórmula.
4. En **Celda que cambiar**, escriba la celda que Buscar objetivo puede modificar, como B1. Debe contener un número, no una fórmula.
5. Pulse **Aceptar**.

Si Buscar objetivo encuentra un número, este se queda en la celda que cambiar, y la barra de estado indica cuál es. Si no puede, no cambia nada y se le avisa. Pruebe con un número inicial distinto en la celda que cambiar, y compruebe que la fórmula usa realmente esa celda. Buscar objetivo es un paso que puede deshacer.

## Administrador de escenarios

Un escenario es un conjunto con nombre de valores para algunas celdas. Use escenarios para probar «qué pasaría si» en una sola hoja. Por ejemplo, guarde un escenario «Ventas bajas» y otro «Ventas altas» para las mismas celdas de entrada, y muestre el que quiera consultar.

1. Elija **Administrador de escenarios** en la pestaña **Datos**.
2. Pulse **Agregar**. Escriba un nombre, como Ventas altas. En **Celdas que cambian**, escriba las celdas que el escenario establece, como B1:B3 o D5. Un escenario puede cambiar hasta 32 celdas. Las celdas que seleccionó se rellenan por usted. Cada celda empieza con el valor que tiene ahora. Escriba en la tabla el valor que debe usar este escenario, y pulse **Aceptar**.
3. Elija un escenario en la lista y pulse **Mostrar** para poner sus valores en las celdas. Hacer doble clic en un nombre hace lo mismo. Pulse **Editar** para cambiar su nombre, su comentario o sus valores. Pulse **Eliminar** para quitarlo.

Mostrar, Agregar, Editar y Eliminar son cada uno un paso que puede deshacer.

**Resumen** coloca todos los escenarios uno junto a otro en una hoja nueva llamada Resumen de escenarios. Pide las celdas de resultado, que son las celdas que quiere comparar, como el total en B10. Para cada escenario, el resumen muestra los valores de las celdas que cambian y el resultado de las celdas de resultado, calculado con los valores de ese escenario. Una columna llamada Valores actuales muestra cómo estaban las celdas cuando creó el resumen. Sus propias celdas no se modifican.

Los escenarios se guardan en el libro. Un libro creado por otro programa conserva sus escenarios, y aquí los verá. Una copia guardada como fichero .xls antiguo o como .ods no los conserva, y al guardar se le indica.

## Subtotal

Use esta herramienta para colocar una fila de totales bajo cada grupo de filas que tienen la misma entrada en una columna, y un total general al final. La lista necesita una fila de encabezado, y conviene ordenarla por la columna que agrupa, de modo que las entradas iguales queden juntas.

1. Seleccione una celda de la lista.
2. Elija **Subtotal** en el grupo **Esquema** de la pestaña **Datos**.
3. En **En cada cambio en**, elija la columna que agrupa las filas, como Región.
4. En **Usar función**, elija lo que se calcula: **Suma**, **Cuenta**, **Promedio**, **Máx**, **Mín** y otras.
5. En **Agregar subtotal a**, marque cada columna que se va a totalizar.
6. Deje marcada **Reemplazar subtotales actuales** para sustituir los subtotales que ya existen.
7. **Resumen debajo de los datos** toma el valor que tiene el esquema de la hoja. Déjelo marcado para colocar cada fila de total debajo de su grupo, o desmárquelo para colocar cada fila de total encima de su grupo, con el total general arriba. Pulse **Aceptar**.

Cada fila de total dice «Total Este» (o la entrada a la que corresponde) y contiene una fórmula SUBTOTALES, así que no incluye las demás filas de total. Las filas de cada grupo se agrupan, de modo que puede usar los botones 1, 2 y 3 junto a las filas para mostrar solo los totales. Para quitar los totales, vuelva a abrir **Subtotal** y pulse **Quitar todo**. Si los totales pasaron al otro lado de una hoja que ya tenía sus propios grupos, la barra de estado indica que esos grupos tienen ahora sus filas de resumen en ese lado, y Quitar todo devuelve el lado a como estaba antes del primer subtotal, salvo que lo haya cambiado usted después. Cuando los totales están arriba, los botones del esquema se sitúan en las filas de total, así que un botón de más o de menos junto a «Total Este» muestra u oculta las filas Este que están debajo. Si desmarca **Reemplazar subtotales actuales**, los nuevos totales deben ir en el mismo lado que los que ya existen. Si no, no se cambia nada y un mensaje lo indica. Agregar o quitar subtotales es un paso que puede deshacer.

## Filtro avanzado

Los botones de filtro eligen filas por una columna cada vez. **Avanzado** (en el grupo **Ordenar y filtrar**) le permite escribir las condiciones en la hoja, de modo que pueden ser tan largas como necesite.

1. Junto a la lista, copie los encabezados de las columnas que quiere comprobar en una fila de celdas vacías.
2. Debajo de cada encabezado, escriba una condición. Las condiciones de la **misma fila** deben cumplirse todas (esto es «y»). Las condiciones de **filas distintas** son alternativas: una fila de la lista necesita cumplir solo una de esas filas (esto es «o»).
3. Elija **Avanzado**. Compruebe que **Rango de la lista** es la lista con su fila de encabezado, y escriba en **Rango de condiciones** las celdas de sus encabezados y condiciones.
4. Elija **Ocultar las demás filas de la lista**, o **Copiar las filas a otra ubicación** y escriba la primera celda del lugar, como H1. Marque **Omitir las filas que repitan una anterior** para copiar solo una de cada una.
5. Pulse **Aceptar**.

Cómo escribir una condición:

- Una palabra, como **An**, elige el texto que empieza por ella. Las mayúsculas y las minúsculas cuentan como iguales. **?** representa cualquier carácter y ***** cualquier secuencia de caracteres.
- Un número elige las celdas que son iguales a él.
- **=Ana** elige el texto que es exactamente Ana. **=** solo elige las celdas vacías.
- **>**, **>=**, **<**, **<=** y **<>** (distinto de) delante de un número o una palabra comparan con él, como **>25**. **<>** solo elige las celdas que no están vacías.

Una fila de condiciones sin nada en ella elige todas las filas. Para mostrar de nuevo las filas ocultas, elija **Borrar**. Una copia se hace al instante y no cambia cuando cambia la lista. Filtro avanzado es un paso que puede deshacer.

## Validación de datos

Use esta herramienta para indicar qué puede escribirse en algunas celdas, de modo que una entrada incorrecta se detenga o se cuestione.

1. Seleccione las celdas.
2. Elija **Validación de datos** en el grupo **Herramientas de datos** de la pestaña **Datos**.
3. En la ficha **Configuración**, elija qué **Permitir**: **Cualquier valor** (sin regla), **Número entero**, **Decimal**, **Lista**, **Fecha**, **Hora**, **Longitud de texto** o **Personalizada**.
4. Para un número, una fecha, una hora o una longitud de texto, elija **Datos** (**entre**, **no entre**, **igual a**, etc.) y escriba los límites. Un límite puede ser un valor o una fórmula que empieza por =.
5. Para una **Lista**, escriba las opciones separadas por comas, como Rojo,Verde,Azul, o escriba un rango de celdas después de =, como =$A$1:$A$5. La celda muestra entonces una flecha con las opciones. Desactive **Lista desplegable en celda** para ocultar la flecha.
6. Para **Personalizada**, escriba una fórmula que empiece por =. La entrada se permite cuando la fórmula es verdadera.
7. **Omitir espacios en blanco** permite que una celda vacía pase.

En la ficha **Mensaje de entrada**, marque la casilla y escriba un título y un mensaje. Se muestran junto a la celda siempre que esté seleccionada.

En la ficha **Alerta de error**, elija qué ocurre con una entrada que no está permitida. **Detener** la rechaza. **Advertencia** pregunta si debe conservarla. **Información** avisa a la persona y la conserva. Escriba un título y un mensaje para la alerta.

**Marcar datos no válidos** (junto a **Validación de datos**) pone un óvalo rojo alrededor de cada celda de la hoja cuyo valor no permite su regla, como un número que había antes de la regla, o el resultado de una fórmula. Un mensaje le indica si todas las celdas están bien. Una celda que corrija pierde su óvalo. **Borrar círculos de validación** quita todos los óvalos.

**Borrar todo** quita las reglas de las celdas seleccionadas. La nueva regla sustituye cualquier regla que tuvieran las celdas seleccionadas; las demás celdas conservan las suyas. Cambiar reglas es un paso que puede deshacer, y las reglas se guardan en el fichero.

## Consolidar

Use esta herramienta para combinar rangos parecidos, como la misma tabla de varias hojas, en una sola tabla.

1. Elija **Consolidar** en el grupo **Herramientas de datos** de la pestaña **Datos**.
2. Elija la **Función** con la que combinar, como **Suma** o **Promedio**.
3. Escriba un rango en el cuadro y pulse **Agregar**. Use **Hoja2!A1:C10** para un rango de otra hoja. Agregue cada rango que quiera combinar. Seleccione un rango en la lista y pulse **Eliminar** para quitarlo.
4. Si los rangos tienen nombres en su primera fila, marque **La fila superior contiene los nombres de las columnas**. Si tienen nombres en su primera columna, marque **La columna izquierda contiene los nombres de las filas**.
5. En **Colocar el resultado en**, escriba la primera celda del resultado.
6. Marque **Crear vínculos a los datos de origen** si cada resultado debe ser una fórmula que lee sus celdas de origen, de modo que cambie cuando cambien ellas. Sin esta opción, los resultados son números simples.
7. Pulse **Aceptar**.

Con ningún nombre marcado, se combina la celda que ocupa el mismo lugar en cada rango (la primera celda de todos los rangos, después la segunda, y así sucesivamente). Con los nombres marcados, se combinan las celdas con los mismos nombres, estén donde estén en cada rango, y un nombre que solo tienen algunos rangos también obtiene una fila o columna. Consolidar es un paso que puede deshacer.

## Hoja de previsión

Hoja de previsión crea una hoja nueva con una tabla y un gráfico de valores futuros, calculados a partir de una línea temporal y una serie de valores. Halla la tendencia y la temporada que se repite en los valores, y añade una banda dentro de la cual es probable que queden los valores futuros.

1. Seleccione la línea temporal y los valores, dos columnas una al lado de la otra (primero la línea temporal). La línea temporal son fechas o números separados por la misma distancia, como cada mes o cada 5 unidades. Una primera fila de nombres no se tiene en cuenta.
2. Elija **Hoja de previsión** en el grupo **Previsión** de la pestaña **Datos**.
3. Una imagen muestra la previsión y cambia al modificar las opciones. Elija **Gráfico de líneas** o **Gráfico de columnas**.
4. Configure las opciones:
   - **Rango de la línea temporal** y **Rango de valores** son las celdas que se leen. Escriba aquí otras celdas si la selección era incorrecta.
   - **Inicio de la previsión** está vacío para empezar después del último punto. Una fecha o número anterior al último punto empieza allí y usa solo los puntos anteriores a él, de modo que puede comparar la previsión con lo que ocurrió.
   - **Fin de la previsión** es el último momento que se prevé. Se prevén como máximo 10 000 puntos.
   - **Intervalo de confianza** indica cuánta seguridad tiene la banda: 95 % al principio.
   - **Estacionalidad** se obtiene observando los valores, o puede fijar la longitud de la temporada en puntos, o elegir ninguna. Los valores deben contener dos temporadas completas.
   - **Rellenar puntos que faltan usando** indica qué recibe un momento que no tiene valor: una línea recta entre sus vecinos, o cero.
   - **Agregar duplicados usando** indica cómo se combinan los valores en el mismo momento: Promedio, Cuenta, CuentaA, Máx, Mediana, Mín o Suma.
   - **Incluir estadísticas del pronóstico** añade una tabla con Alfa, Beta, Gamma, MASE, SMAPE, MAE y RMSE, que indican lo bien que la previsión se ajusta a los valores.
5. Si algo no va bien, el cuadro lo explica con palabras sencillas (pasos que no son iguales, muy pocos puntos, texto en los valores), y **Crear** espera.
6. Pulse **Crear**.

La hoja nueva se coloca antes de la que estaba usando. Su tabla tiene las columnas Línea temporal, Valores, Pronóstico, Límite inferior de confianza y Límite superior de confianza. El pronóstico y los límites son fórmulas que usan `PRONOSTICO.ETS` y `PRONOSTICO.ETS.CONFINT` sobre las columnas Línea temporal y Valores de la propia tabla, así que se vuelven a calcular cuando cambia un valor. El gráfico muestra los valores, la previsión y la banda. Hoja de previsión es un paso que puede deshacer.

Los números pueden diferir unos pocos por ciento de los de otros programas de hojas de cálculo, que usan su propio método para ajustar el suavizado, y un pronóstico que ya contiene un fichero conserva los valores que el fichero guardó hasta que cambien los datos que lee.

No se usa un fichero con más de 1 000 000 de puntos.
