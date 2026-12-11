# Cortar, copiar y pegar
<!-- keywords: cortar, copiar, pegar, portapapeles, mover, duplicar, pegado especial, valores, fórmulas, formatos, transponer, omitir espacios en blanco, sumar, restar, multiplicar, dividir, operación, combinadas, texto, pestaña, html, página web, otro programa, Escape, hormigas marchantes, borde, anchos de columna, notas, comentarios, formatos de número, todo excepto bordes, imagen, mapa de bits, copiar como imagen, imagen impresa, como se imprime, pegar vínculo, hipervínculo, importación de texto, texto delimitado, soltar texto, coma, punto y coma, csv, separador, establecer pegado predeterminado, pegado predeterminado, ancho fijo -->

**Copiar** (**{key:Copy}**) pone una copia de las celdas seleccionadas en el Portapapeles, un lugar donde el equipo guarda una cosa a la vez. **Pegar** (**{key:Paste}**) coloca lo que hay en el Portapapeles en las celdas, empezando por la celda seleccionada. **Cortar** (**{key:Cut}**) es como copiar, pero al pegar, las celdas se mueven y el lugar original queda vacío.

Un borde discontinuo animado muestra las celdas que se copiaron o cortaron. Pulse **Esc** para quitar el borde; entonces las celdas ya no están listas para pegarse. Las celdas cortadas también se liberan si hace cualquier otro cambio antes de pegarlas (escribir, insertar, deshacer): córtelas de nuevo si todavía quiere moverlas.

## Pegar dentro de JeffCrunch

Se traslada todo: los valores, las fórmulas, los formatos y las celdas combinadas. Una fórmula sigue apuntando a los mismos lugares *en relación con su posición*. Ejemplo: copie **=A1*2** desde B1 y péguela en B5, y pasará a ser **=A5*2**. Una parte con signo de dólar, como **$A$1**, se mantiene tal cual. Si selecciona un bloque que es un número entero de veces el tamaño de lo copiado, la copia se repite para llenarlo: copie una celda, seleccione veinte celdas, pegue, y las veinte recibirán el contenido.

Un número pegado que es demasiado ancho para una columna que todavía tiene su primer ancho amplía la columna.

## Cortar mueve las celdas

Cuando corta celdas y las pega, las celdas se mueven de verdad. Cada fórmula que apuntaba a ellas apunta a su nueva posición. Ejemplo: B1 contiene **=A1+A2**. Corte A1:A2 y pegue en E4, y B1 pasará a ser **=E4+E5**. Lo que había en las celdas sobre las que pegó desaparece (**Deshacer** lo recupera), y una fórmula que leía alguna de esas celdas muestra **#¡REF!**, porque la celda que leía ya no está. Si las celdas cortadas son solo parte de una celda combinada, o si pega sobre solo una parte de una, no se mueve nada: seleccione la celda combinada completa. Cuando corta celdas a otra hoja, las fórmulas siguen leyendo las celdas que leían antes (indican la hoja). El Portapapeles se vacía después de un corte y pegado.

## Pegado especial

**Ctrl+Alt+V**, o la flecha debajo de **Pegar** en la ficha Inicio, le permite elegir qué pegar:

- **Todo**, **Fórmulas**, **Valores** o **Formatos**. *Valores* convierte una fórmula en el número o texto que muestra. Las celdas copiadas de otro libro traen su aspecto (fuentes, colores, rellenos, bordes, alineación y formatos de número), tal como se veían allí, de modo que una tabla copiada entre dos libros se ve igual en ambos. Las celdas combinadas y los formatos condicionales que están dentro de las celdas copiadas también llegan (un formato condicional abarca solo las celdas copiadas y reemplaza los que tenían las celdas donde pega). Un formato que lee otra hoja, u otro libro, se omite, y JeffCrunch se lo indica. Los vínculos y las notas de las celdas copiadas también llegan, con **Todo** (los vínculos que tenían las celdas de destino se reemplazan). Un vínculo a un lugar de un libro desde el que copió se omite cuando este libro no tiene esa hoja, y JeffCrunch se lo indica. Al pegar **Valores** o **Fórmulas** no llega nada de esto.
- **Coincidir con el tema de destino**: todo, pero los colores y fuentes que proceden del tema del libro (como *Énfasis 1* o la fuente del cuerpo) siguen el libro en el que pega, en lugar de conservar los colores y fuentes que tenían en el libro desde el que copió. Ejemplo: una celda rellena con *Énfasis 1*, que es azul en el primer libro y verde en el segundo, queda en verde. Cuando ambos libros tienen el mismo tema, no hay diferencia.
- **Todo excepto bordes**: todo, pero las celdas conservan los bordes que tenían.
- **Fórmulas y formatos de número**, o **Valores y formatos de número**: las fórmulas (o los valores) llegan con la forma en que se muestran los números, como porcentaje o fecha, pero no los colores, fuentes ni bordes. Las celdas conservan el aspecto que tenían.
- **Anchos de columna**: las columnas en las que pega reciben los anchos de las columnas copiadas.
- **Comentarios y notas**: las notas de las celdas copiadas se colocan en las celdas donde pega. Ningún valor de celda cambia.
- Una **operación**: **Sumar**, **Restar**, **Multiplicar** o **Dividir**. Los números copiados se combinan con los que ya hay en las celdas. Ejemplo: las celdas contienen 10 y 20, copió 5 y eligió *Multiplicar*: pasan a ser 50 y 100.
- **Omitir espacios en blanco**: las celdas vacías de la copia dejan como estaban las celdas donde caen.
- **Transponer**: las filas se convierten en columnas y las columnas en filas.

## El botón Opciones de pegado

Justo después de pegar celdas copiadas en JeffCrunch aparece un pequeño botón **Opciones de pegado** junto a la última celda pegada. Haga clic en él para elegir otra forma de colocar las mismas celdas: **Mantener formato de origen** (todo), **Valores**, **Fórmulas**, **Formato**, **Sin bordes**, **Coincidir con el tema de destino**, **Fórmulas y formato de número**, **Valores y formato de número**, **Mantener anchos de columna de origen** o **Transponer**. JeffCrunch deshace el pegado y lo vuelve a hacer de esa manera. El cambio es un solo paso: un único **Deshacer** deshace todo el pegado, por muchas veces que haya cambiado de opinión. Ejemplo: copie A1:B2, donde B1 es **=A1*2**, y pegue en F5. Elija **Valores** y G5 contiene el número 2 en lugar de **=F5*2**; elija **Mantener formato de origen** y la fórmula vuelve.

Desde el teclado, pulse la tecla **Ctrl** (la tecla **Control** en un Mac) después de pegar para abrir el menú del botón, y luego use las teclas de flecha y **Intro** para elegir. El botón desaparece cuando cambia una celda u otra cosa del libro, copia algo distinto, pulsa **Esc**, o cuando la última celda pegada sale de la vista al desplazarse (vuelve al desplazarse de nuevo). No se ofrece después de cortar y pegar, ni para texto de otro programa.

## Pegar vínculo, Pegar como hipervínculo e Importación de texto al pegar

Otras tres opciones están en la flecha debajo de **Pegar**. Funcionan con celdas copiadas en el mismo libro, salvo la última.

- **Pegar vínculo** pone en cada celda una fórmula que apunta a la celda copiada. Ejemplo: copie A1:B2, seleccione D4 y use **Pegar vínculo**: D4 pasa a ser **=Hoja1!$A$1**. Cuando cambie A1, D4 cambiará con ella. Una celda copiada que está vacía muestra 0.
- **Pegar como hipervínculo** pone en cada celda las mismas palabras que muestra la celda copiada, y convierte cada una en un vínculo a la celda copiada. Mantenga pulsada **Ctrl** y haga clic en una para ir a esa celda. Funciona con hasta 2000 celdas a la vez.
- **Importación de texto al pegar** es para texto de otro programa. Abre la misma ventana que al abrir un archivo de texto: indica qué separa las partes (una coma, un tabulador, un espacio, un punto y coma, una barra u otro carácter), qué encierra una parte entre comillas, la primera fila que se usa y cómo leer cada columna (tal como se escribió, como texto, como fecha u omitida). Algún texto alinea sus partes en columnas del mismo ancho, con espacios entre ellas. Marque **Las columnas tienen un ancho fijo** e indique dónde empieza cada columna: cada línea se corta en esos puntos y se quitan los espacios alrededor de cada parte. Elija *Texto* para una columna de códigos como 007, para que se conserven los ceros. Las partes se colocan en las celdas, empezando por la celda seleccionada, como un solo paso que puede deshacer.

## Texto con comas, punto y coma o columnas

Cuando el texto que pega desde otro programa es claramente una tabla, JeffCrunch abre la misma ventana que al abrir un archivo de texto, para que pueda revisar cómo se divide antes de que algo llegue a las celdas. Esto ocurre solo con un **Pegar** normal (**{key:Paste}**), nunca con **Pegado especial** ni con una de sus opciones. Ocurre cuando el texto tiene al menos dos líneas y ningún tabulador, y, o bien todas las líneas tienen el mismo número de partes, al menos tres, separadas por comas, puntos y coma o barras, con algo en cada columna (una parte entre comillas puede contener una coma); o bien las partes se alinean en columnas del mismo ancho, con los mismos espacios entre ellas en todas las líneas (al menos tres líneas y al menos dos espacios). Los números con comas de miles, como 1,234, y las líneas de código o las listas que terminan en coma o punto y coma no se toman por una tabla. La ventana empieza con la forma en que se detectó la división del texto. Si los números tienen comas y las partes están separadas por punto y coma, la coma es el separador decimal. Haga clic en **Aceptar** para colocar las partes, o en **Cancelar** para no colocar nada.

Ejemplo: copie estas líneas de un correo electrónico.

    name,qty,price
    Apple,12,1.50
    Pear,3,0.25

Péguelas con una tercera columna, como un precio, y la ventana muestra tres columnas, con **Coma** marcada. Una frase en una sola línea, o líneas con distinto número de comas, o solo dos partes por línea, se pegan como palabras, sin ventana. El texto con tabuladores va directamente a las celdas, como siempre. Para abrir la ventana con cualquier texto, elija **Importación de texto al pegar** (arriba).

Lo mismo ocurre cuando arrastra texto desde otro programa y lo suelta sobre la cuadrícula: entra en la celda seleccionada. Si lo suelta en cualquier otro lugar de la ventana, no pasa nada.

## Establecer pegado predeterminado

**Establecer pegado predeterminado** es la última opción de la flecha debajo de **Pegar**. Decide qué pegan el botón **Pegar** y **{key:Paste}** cuando ha copiado celdas: todo (al principio), o solo los valores, solo las fórmulas, solo el formato, etc. Ejemplo: elija *Valores*, y una fórmula copiada aparece como el número que muestra. La elección se conserva para la próxima vez. No cambia **Pegado especial** ni las opciones del menú, y el texto de otros programas se pega tal como es. Elija *Todo* para volver a la situación inicial.

La misma elección está en la página **Edición** de **Opciones**, en dos cuadros: uno para las celdas copiadas en este libro, y otro para las copiadas en otro libro. Hasta que elija una para otro libro, sigue a la primera.

## El menú Pegar e imágenes

La flecha debajo de **Pegar** muestra las opciones habituales, y también **Sin bordes**, **Coincidir con el tema de destino**, **Fórmulas y formato de número**, **Valores y formato de número**, **Mantener anchos de columna de origen** y **Comentarios y notas**. Son las mismas opciones de Pegado especial, con un solo clic cada una.

La flecha junto a **Copiar** tiene **Copiar como imagen** y **Copiar como mapa de bits**. Cada una pone en el Portapapeles una imagen de las celdas seleccionadas, dibujada tal como las ve, con las líneas de cuadrícula. Un mapa de bits tiene el tamaño de la pantalla. Una imagen tiene el doble de puntos, así que se mantiene nítida al ampliarla. **Copiar como imagen impresa** dibuja las celdas tal como las mostraría el papel: las líneas de cuadrícula aparecen solo si la configuración de página las imprime. Péguela en JeffWrite o JeffDeck como imagen. Si las celdas no caben en una sola imagen, seleccione menos.

## Entre programas

Al copiar, JeffCrunch también pone las celdas en el Portapapeles como texto (celdas separadas por tabuladores, una fila por línea) y como tabla para páginas web, para que otros programas puedan tomarlas. Cuando pega algo que no procede de JeffCrunch, texto con tabuladores o una tabla de una página web u otra hoja de cálculo, cada parte va a su propia celda y se lee como si la hubiera escrito: números, fechas y fórmulas que empiezan con un signo igual. Copiar desde otro libro abierto en JeffCrunch trae valores, fórmulas y el aspecto de las celdas (formatos de número, fuentes, rellenos, bordes y alineación). Péguelas en JeffDeck o JeffPub, y llegan como una tabla que conserva las fuentes, los sombreados, los bordes y los números tal como se muestran (consulte **Pegar celdas como tabla** en su Ayuda).

## Lo que no se puede pegar

JeffCrunch se lo indica y no cambia nada cuando el pegado llegaría a parte de una **fórmula matricial**, a la fila de nombres de columna de una **tabla**, a celdas bloqueadas de una **hoja protegida**, más allá del final de la hoja, o a más de 100 000 celdas. Una **fórmula matricial** completa se puede cortar y mover (seleccione todas sus celdas); una parte de una, una tabla de datos o la fila de nombres de una tabla no.

## El panel Portapapeles

El panel Portapapeles recuerda los últimos 24 elementos copiados o cortados en el programa de esta ventana, para que pueda pegar uno anterior sin copiarlo de nuevo. Haga clic en la pequeña flecha de la esquina del grupo **Portapapeles** de la ficha **Inicio** (o pulse **Alt**, luego **H** y luego **FO**) para abrirlo. Aparece un panel junto a la página.

Cada elemento muestra una pequeña vista previa y el tipo de contenido: texto, texto con formato, celdas, una imagen, formas o diapositivas. El más reciente está arriba. Haga clic en un elemento para pegarlo donde estén el cursor o la selección. Se pega como cualquier otro pegado: un paso de **Deshacer** lo deshace, y el botón Opciones de pegado aparece como de costumbre.

- **Pegar todo** pega todos los elementos, del más antiguo al más reciente, para que queden en el orden en que los copió.
- **Eliminar** quita el elemento que eligió. **Borrar todo** quita todos.
- El panel solo recoge elementos mientras está abierto. Para seguir recogiéndolos después de cerrarlo, marque **Seguir recopilando cuando se cierre este panel**. La elección se recuerda, y la recopilación empieza al iniciar el programa, antes de abrir el panel.
- Para recoger también lo que copie en otros programas, marque **Recopilar también lo que se copie en otros programas**. Solo se conservan texto sin formato e imágenes, y se desactiva de nuevo cada vez que abre el programa. Con esta opción activada, una copia hecha en otro programa se lee completa antes de que este programa decida si la conserva, de modo que una copia muy grande puede hacer que este programa se detenga un momento y use tanta memoria como tamaño tenga la copia. Solo se lee una forma: su texto cuando tiene texto, y si no, una imagen. Con esta opción desactivada, no se lee nada copiado en otros programas.

Los elementos se guardan solo en la memoria del programa. No se guarda nada en un archivo, y la lista se vacía al cerrar la última ventana del programa. Un elemento permanece en la lista aunque se cierre el documento del que procede. Un elemento de más de 8 MB no se conserva, y el panel se lo indica; una imagen cuenta 4 bytes por cada punto (píxel), así que una imagen de más de unos 2 millones de píxeles es demasiado grande. Todos los elementos juntos se limitan a 64 MB, y se eliminan primero los más antiguos. Cualquier cosa que un gestor de contraseñas marque como secreta nunca se conserva.
