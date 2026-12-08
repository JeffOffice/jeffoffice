# Buscar y reemplazar palabras
<!-- keywords: búsqueda avanzada, suena como, soundex, formas de palabra, todas las formas de una palabra, ignorar signos de puntuación, ignorar espacios, especial, marca de párrafo, tabulación, buscar por formato, formato, negrita, fuente, estilo, comodines, comodín, patrón, expresión regular, grupos, recuento de coincidencias, resaltar todas las coincidencias, reemplazar, reemplazar todo, buscar, buscar palabras, cambiar palabras, coincidir mayúsculas y minúsculas, palabras completas, buscar siguiente, ctrl+f, ctrl+h, edición, panel, texto oculto, deshacer -->

Use Buscar para ir a palabras de su documento. Use Reemplazar para cambiarlas. Ambas funciones funcionan en un único panel a la derecha de la ventana.

## Buscar palabras

1. Pulse **Ctrl+F**, o haga clic en **Inicio > Edición > Buscar**. Se abre el panel **Buscar y reemplazar**, con el cursor en **Buscar**.
2. Escriba las palabras que desea encontrar. Después pulse **Entrar**, o haga clic en **Buscar siguiente**.

JeffWrite empieza donde esté el cursor. Selecciona el siguiente lugar donde encuentra sus palabras y desplaza las páginas para que lo vea. Ese lugar se llama **coincidencia**. Haga clic de nuevo en **Buscar siguiente** para ir a la siguiente coincidencia. Después de la última, vuelve al inicio del documento.

Mientras escribe, el panel cuenta las coincidencias, por ejemplo "9 coincidencias", y cada una aparece con una franja amarilla en las páginas. Las franjas también se ven en las celdas de tablas, en encabezados, pies de página y notas al pie. Tras **Buscar siguiente**, el panel indica en cuál está, por ejemplo "Coincidencia 2 de 4". El recuento y las franjas cambian al hacer clic en **Coincidir mayúsculas y minúsculas** o en **Buscar solo palabras completas**, o al cambiar el texto. Las franjas permanecen en las páginas al cerrar el panel y al hacer clic en **Modo de lectura**, para que pueda leer con todas las coincidencias a la vista. El documento no cambia, y las franjas nunca se imprimen ni se guardan. Desaparecen al modificar el documento, al volver a abrir el panel o al hacer clic en **Inicio > Edición > Borrar resaltados de búsqueda**.

## Buscar con comodines

Marque **Usar comodines** para buscar un patrón y no solo palabras. Un **comodín** es un signo que representa otras letras. Estos son los signos:

- **?** representa una letra cualquiera. **c?t** encuentra "cat" y "cot".
- **\*** representa una secuencia cualquiera de letras. **c\*t** encuentra "cat" y "cart".
- **<** es el inicio de una palabra, y **>** es el final. **<the>** encuentra "the" pero no "other".
- **[abc]** es una de esas letras, **[a-c]** es cualquier letra de la a a la c, y **[!abc]** es cualquier letra excepto esas.
- **{2}** repite dos veces la letra anterior. **{1,3}** la repite de una a tres veces.
- **@** significa una o más veces la letra anterior.
- **\\** delante de un signo encuentra el signo en sí. **\\?** encuentra un signo de interrogación.
- **^p** es una marca de párrafo, **^t** es una tabulación, **^#** es un dígito, **^$** es una letra, y **^w** es un espacio en blanco.

Coloque parte del patrón entre **( )** para crear un **grupo**. En **Reemplazar con**, **\1** es el primer grupo, **\2** el segundo, y así hasta **\9**. **^&** es todo lo encontrado. Por ejemplo, busque **(<[A-Z]@>), (<[A-Z]@>)** y reemplace con **\2 \1** para convertir "Smith, John" en "John Smith". **Buscar solo palabras completas** aparece atenuada mientras los comodines están activados, porque **<** y **>** hacen ese trabajo.

Si el patrón tiene un error, el panel indica cuál es.

Si sus palabras no están en el documento, el panel lo indica y nada se mueve.

Puede seguir trabajando en el documento mientras el panel está abierto. Haga clic en la página para escribir. Haga clic en la **X** de la parte superior del panel para cerrarlo.

## Buscar con expresiones regulares

Marque **Usar expresiones regulares** para patrones más avanzados que los comodines. Una **expresión regular** es un patrón corto formado por letras y signos. Se activa en lugar de **Usar comodines**: solo puede estar activada una de las dos opciones. Estos son los signos más comunes:

- **.** es cualquier carácter, **\d** es un dígito, **\w** es una letra, un dígito o un guion bajo, y **\s** es un espacio o una tabulación. **[a-c]** es cualquier letra de la a a la c, y **[^abc]** es cualquier carácter excepto esas.
- **^** es el inicio de un párrafo, **$** es el final, y **\b** es el límite de una palabra. **\bgato\b** encuentra "gato" pero no "gatos".
- **\*** significa ninguna o más veces lo anterior, **+** significa una o más, y **?** significa ninguna o una. **{2}** significa exactamente dos veces, y **{2,5}** significa de dos a cinco veces; el número puede llegar a 200. Añada **?** después de una repetición, como en **.+?**, para encontrar la secuencia más corta que encaje.
- **|** significa "o": **gato|perro** encuentra cualquiera de las dos palabras.
- **( )** crea un **grupo**. Use **(?: )** para un grupo que no necesite en **Reemplazar con**.
- **\\** delante de un signo encuentra el signo en sí: **\.** encuentra un punto. **\t** es una tabulación.

**Coincidir mayúsculas y minúsculas** funciona igual que con las palabras. Las letras con tilde y las letras de otros alfabetos cuentan como letras.

El patrón se busca párrafo a párrafo, así que **^** y **$** significan el inicio y el final de cada párrafo. Para buscar a través del final de un párrafo, incluya **\n** (una marca de párrafo) en el patrón: **casa\.\nLuis** encuentra "casa." al final de un párrafo y "Luis" al inicio del siguiente.

En **Reemplazar con**, **$1** o **\1** es el primer grupo, **$2** o **\2** el segundo, y así hasta nueve grupos. **$0** o **\0** es todo lo encontrado. **$$** es un signo de dólar, **\\** es una barra invertida, y **\t** es una tabulación. Por ejemplo, busque **(\w+), (\w+)** y reemplace con **$2 $1** para convertir "Smith, John" en "John Smith".

**Reemplazar todo** cambia cada coincidencia del texto, los encabezados, los pies de página, las notas y los cuadros de texto en un solo paso, así que un **Deshacer** las devuelve todas. Con **Control de cambios** activado, cada cambio se registra, igual que con las palabras. El texto oculto no se modifica.

Si el patrón tiene un error, el panel indica cerca de qué carácter. Un patrón puede no encontrar ningún carácter, como **^** (el inicio de un párrafo) o **$** (el final): **Reemplazar con** entonces inserta sus palabras en ese lugar, así que **^** con **> ** añade esos signos al principio de cada párrafo. Un patrón que tardaría demasiado en su texto, como **(a+)+$** en una línea larga de aes, lo detiene JeffWrite y lo indica; nada se cambia. Una búsqueda larga muestra un cuadro **Buscando** con un botón **Cancelar**; al cancelar, el documento queda como estaba, y no puede escribir en el documento hasta que termine la búsqueda. Los patrones que miran hacia delante o hacia atrás sin consumir lo que comprueban, como **x(?=\d)**, y los patrones en modo extendido, como **(?x)**, no son compatibles; JeffWrite lo indica. Un párrafo muy largo se busca por partes, y cada coincidencia es la que encontraría una búsqueda de todo el párrafo. Un patrón que coincida con un tramo muy largo de un párrafo muy extenso (decenas de miles de caracteres) puede detenerse con el mensaje de "requiere demasiado trabajo", y una coincidencia de más de 200 000 caracteres no se reemplaza: JeffWrite se detiene, lo indica y no cambia nada.

## Búsqueda avanzada

Estas opciones están en el panel, debajo de **Usar expresiones regulares**. Cada una cambia la manera en que JeffWrite interpreta las palabras de **Buscar**.

- **Suena como** encuentra palabras que se pronuncian como la suya. Asigna a cada palabra un código según sus sonidos y encuentra las palabras con el mismo código. Escriba **Sánchez** y también encontrará "Sanchez".
- **Buscar todas las formas de la palabra** encuentra todas las formas de la palabra. Escriba **correr**, y encontrará "corro", "corría" y "corrieron". Funciona con palabras completas. Si escribe dos palabras, como **perro grande**, las encuentra juntas, en cualquiera de sus formas.
- **Ignorar signos de puntuación** omite signos como guiones y puntos entre las letras. Escriba **correo-e**, y también encontrará "correo e".
- **Ignorar espacios en blanco** omite espacios y tabulaciones entre las letras. Escriba **correo electrónico**, y encontrará "correoelectrónico".

Solo puede estar activada una de estas opciones a la vez: **Suena como**, **Buscar todas las formas de la palabra**, **Usar comodines** o **Usar expresiones regulares**. **Suena como** y **Buscar todas las formas de la palabra** siempre encuentran palabras completas, así que **Buscar solo palabras completas** y **Coincidir mayúsculas y minúsculas** aparecen atenuadas.

### Especial

Haga clic en **Especial** para poner un código en **Buscar**: **Marca de párrafo** (^p), **Carácter de tabulación** (^t), **Cualquier dígito** (^#), **Cualquier letra** (^$), **Espacio en blanco** (^w), **Salto de sección** (^b), **Campo** (^d), **Marca de nota al pie** (^f), **Marca de nota al final** (^e) o **Carácter de intercalación** (^^). Los códigos funcionan sin **Usar comodines**. Un **salto de sección** es la marca que termina una sección. Un **campo** es un fragmento de texto que el programa calcula, como un número de página o una fecha, y **^d** encuentra dónde empieza cada uno. Las marcas de nota son los números pequeños del texto que remiten a una nota al pie o al final. Estos cuatro se encuentran, pero **Reemplazar** y **Reemplazar todo** no los modifican, porque cambiar uno haría perder lo que representa. Los demás signos del cuadro, como **?** y **\***, son entonces solo esos caracteres.

### Formato

Haga clic en **Formato** para buscar solo el texto con un determinado aspecto: **Negrita**, **Cursiva**, **Subrayado**, **Tachado**, **Resaltado**, una **Fuente** o un **Estilo** de párrafo. El panel muestra debajo de los botones los aspectos que eligió. Elija **Sin formato** para borrarlos.

Puede dejar **Buscar** vacío. Entonces, cada fragmento de texto con ese aspecto es una coincidencia. Si hay palabras en **Buscar**, solo se encuentran las palabras con ese aspecto. **Reemplazar todo** cambia solo esas palabras.

## Acotar la búsqueda

- **Coincidir mayúsculas y minúsculas** encuentra solo palabras con las mismas mayúsculas. Con esta opción activa, "Plan" no encuentra "plan".
- **Buscar solo palabras completas** omite las palabras más largas que contienen la suya. Con esta opción activa, "plan" no encuentra "planta".
- **Buscar** indica en qué sentido va **Buscar siguiente** desde el cursor. **Abajo** llega hasta el final del documento, y **Arriba** hasta el inicio. Cada una se detiene allí y lo indica. **Todo** continúa desde el otro extremo y es la opción habitual. **Reemplazar todo** siempre cambia todo el documento.

## Reemplazar palabras

1. Pulse **Ctrl+H**, o haga clic en **Inicio > Edición > Reemplazar**. El cursor pasa a **Reemplazar con**.
2. Escriba las palabras nuevas en **Reemplazar con**. Para eliminar las palabras encontradas, déjelo vacío.
3. Escriba las palabras antiguas en **Buscar**.
4. Haga clic en **Reemplazar** para ver la primera coincidencia. Haga clic de nuevo en **Reemplazar** para cambiarla. JeffWrite pasa entonces a la siguiente coincidencia. Cada cambio es un paso, así que **Deshacer** (Ctrl+Z) los revierte de uno en uno.
5. Haga clic en **Reemplazar todo** para cambiar todas las coincidencias de una vez. El panel indica cuántas cambió. **Reemplazar todo** también cambia las palabras de los cuadros de texto y las formas, y es un solo paso, así que un **Deshacer** devuelve todas las palabras. Con **Control de cambios** activado, cada reemplazo se registra como cambio controlado, en el texto y en los cuadros. Un cuadro demasiado grande para cambiarlo se cuenta en el mensaje. **Reemplazar todo** también cambia los cuadros de texto de los encabezados y pies de página, pero no las formas agrupadas, los cuadros vinculados entre sí ni las palabras de una tabla dentro de un cuadro. **Buscar siguiente**, **Buscar anterior** (una búsqueda **Arriba**) y **Reemplazar** también se detienen en una coincidencia dentro de un cuadro de texto o una forma: la página se desplaza hasta ella, el cuadro se abre para escribir y las palabras quedan seleccionadas. Recorren primero el texto, luego cada encabezado, pie de página y nota (los cuadros propios de un encabezado o pie de página aparecen justo después de sus palabras, y el cuadro se selecciona en la página, porque allí sus palabras no pueden abrirse para escribir), y después los cuadros en el orden en que están en el texto; el recuento del panel incluye los cuadros. Las palabras que escribe en un cuadro abierto se encuentran de inmediato. Las formas agrupadas, los cuadros vinculados entre sí y las palabras de una tabla dentro de un cuadro no se buscan, y el panel lo indica debajo del recuento. Un documento abierto solo para lectura selecciona el cuadro sin abrirlo, y **Reemplazar** y **Reemplazar todo** le indican por qué no se cambió nada. Se buscan como máximo 5 000 cuadros, y el panel lo indica si hay más.

Las palabras nuevas toman el aspecto de la primera letra de las palabras que reemplazan. Si reemplaza una palabra en negrita, la nueva palabra también va en negrita.

Por ejemplo, para cambiar "color" por "colour" en todo el documento: escriba **color** en **Buscar**, escriba **colour** en **Reemplazar con** y haga clic en **Reemplazar todo**.

## Qué revisa la búsqueda

- Revisa el texto del documento, incluido el texto de las tablas. Un marcador en medio de algunas palabras, que tienen algunos ficheros, no impide que se encuentren. **Reemplazar** y **Reemplazar todo** conservan el marcador.
- **Buscar siguiente** revisa primero el texto. Después continúa con los encabezados, luego los pies de página, luego las notas al pie, y vuelve al inicio del texto. Cuando una coincidencia está en uno de ellos, JeffWrite lo abre para editarlo y selecciona la coincidencia. El panel indica dónde está, por ejemplo "Encontrado en el encabezado de la página 3". **Reemplazar** cambia la coincidencia en la que está, ya sea en el texto o en un encabezado, pie de página o nota al pie. **Reemplazar todo** cambia todas las coincidencias de todos ellos, y un **Deshacer** las devuelve todas. Las notas al final forman parte del texto, así que se buscan con él. Consulte [Encabezados y pies de página](headers-footers).
- Omite el texto configurado como **Oculto**, porque ese texto no se muestra. Consulte [Cambiar el aspecto del texto](font).

## Relacionado

- [Cambiar el aspecto del texto](font)
- [Usar JeffWrite con el teclado](keyboard)
