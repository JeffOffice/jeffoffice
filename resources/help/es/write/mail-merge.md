# Combinación de correspondencia, sobres y etiquetas
<!-- keywords: combinación de correspondencia, combinar, correspondencia, destinatarios, lista de direcciones, carta modelo, etiquetas, sobres, campo de combinación, bloque de direcciones, línea de saludo, reglas, si entonces si no, omitir registro, registro siguiente, vista previa de resultados, finalizar y combinar, directorio, mensajes de correo electrónico, csv, xlsx, ods, vcard, combinar correo, lista de contactos, mailing -->

Una **combinación de correspondencia** crea muchas copias de una misma carta, cada una con los datos de una persona distinta. Usted escribe la carta una sola vez. Guarda los datos de las personas en una **lista**. JeffWrite pone el nombre y la dirección de la primera persona en la primera copia, los de la segunda persona en la segunda copia, y así sucesivamente.

Las herramientas están en la ficha **Correspondencia**. Para seguir un proceso guiado, haga clic en **Correspondencia > Iniciar combinación de correspondencia > Asistente paso a paso para combinación de correspondencia**.

## Elija qué va a crear

Haga clic en **Correspondencia > Iniciar combinación de correspondencia** y elija una opción:

- **Cartas**: una copia de la página para cada persona. Cada copia empieza en una página nueva.
- **Mensajes de correo electrónico**: un mensaje para cada persona. Vea «Enviar mensajes de correo electrónico» más abajo.
- **Sobres** y **Etiquetas**: una página preparada para ellos. Vea las secciones siguientes.
- **Directorio**: una sola lista de todas las personas, sin saltos de página entre ellas. Úselo para una lista de teléfonos o un catálogo.
- **Borrar tipo de combinación** convierte el documento de nuevo en un documento normal.

JeffWrite guarda en el archivo el tipo de combinación y el nombre de la lista cuando guarda el documento. Al volver a abrir el archivo, la combinación sigue ahí.

## Elija los destinatarios

Un **destinatario** es una persona que recibe una copia. Haga clic en **Correspondencia > Seleccionar destinatarios**:

- **Escribir una lista nueva**: escriba las personas en la ventana que se abre. Haga clic en **Nueva entrada** para cada una. Después, JeffWrite le ofrece guardar la lista como archivo .csv.
- **Usar una lista existente**: elija un archivo que ya sea una lista. Puede ser un archivo .csv o un archivo de texto con tabulaciones (una fila por persona, y la primera fila contiene los nombres de las columnas), una hoja de cálculo (.xlsx, .xls u .ods, de JeffCrunch u otro programa) o un archivo de contactos (.vcf).
- **Seleccionar de contactos**: elija un archivo de contactos (.vcf). La mayoría de las libretas de direcciones y los teléfonos pueden guardar sus contactos en ese formato.

Después haga clic en **Correspondencia > Editar lista de destinatarios** para revisar la lista:

- Desmarque una fila para dejar fuera a esa persona.
- Haga clic en el encabezado de una columna para ordenar.
- Escriba en **Filtrar destinatarios** para mostrar solo las filas que contienen sus palabras.
- **Distinguir destinatarios por** elige la columna que permite diferenciar a una persona de otra, como una dirección de correo electrónico. Cuando vuelve a abrir el documento y se lee la lista, las personas que desmarcó vuelven a quedar fuera, aunque la lista tenga otro orden o personas nuevas. Con **Lugar en la lista**, se recuerdan por el número de fila del archivo de la lista, aunque haya ordenado o filtrado las filas en esta ventana. Si la lista ha cambiado y esto ya no encaja, JeffWrite se lo indica e incluye a todas las personas que no pudo relacionar. El documento guarda una forma codificada de cada dirección, no la dirección en sí, pero alguien que tenga el documento y adivine una dirección todavía puede comprobar esa suposición. **Inspeccionar documento** (Archivo > Información) elimina el registro de quién quedó fuera.
- **Buscar duplicados** desmarca las repeticiones.
- **Validar direcciones** colorea las filas que no tienen dirección o que tienen un código postal que parece incorrecto.

## Ponga los datos en la carta

Un **campo de combinación** es un marcador de posición. Muestra el nombre de una columna entre dobles comillas angulares, como «Nombre». En cada copia, se sustituye por el dato de esa persona.

Haga clic donde debe ir el dato y use **Correspondencia > Escribir e insertar campos**:

- **Insertar campo de combinación** muestra las columnas de su lista. Elija una.
  - **Código de barras desde campo**, en la misma lista, inserta un código de barras cuyo valor es una columna, como un número de pieza o el ISBN de 13 dígitos de un libro. Elija la columna y después el tipo; en la ventana **Insertar código de barras** lo que escriba es solo una muestra. La ventana ofrece solo lo que un campo puede contener: el tipo, el tamaño, la altura de las barras, los dígitos y el nivel de QR. No incluye el precio de un libro, el complemento, el carácter de control ni el fondo transparente, que un campo no puede indicar; el ISBN de un libro es un EAN-13. En el documento, el campo se dibuja como un código de barras, con una muestra del tipo hasta que combine; para cambiar el tipo o el aspecto, haga doble clic en él o haga clic derecho y elija **Editar código de barras**. Al combinar, la copia de cada persona recibe un código de barras con su propio valor, dibujado como imagen en la línea, de modo que se imprime y se guarda en PDF como cualquier imagen. El valor es solo un dato: las comillas o una barra invertida que contenga no cambian nada. Si un valor está vacío, no hay código de barras. Si un código no puede contener el valor (una letra en un EAN-13, o más de 500 caracteres en Code 128), la copia muestra un mensaje breve entre corchetes en su lugar, y las demás copias no se ven afectadas. Una combinación crea como máximo 2000 códigos de barras, contando cada valor que no pueda representarse; combine a menos personas si indica que hay demasiados. En un `.docx` guardado, el campo es un campo DISPLAYBARCODE con la columna dentro, de modo que se conserva al guardar y volver a abrir el archivo. Un campo con un valor escrito a mano, o de un tipo que JeffWrite no dibuja (UPC-E, por ejemplo), se deja tal cual. Las combinaciones de correo electrónico insertan el valor como texto.
- **Bloque de direcciones** inserta una dirección postal completa: el nombre, la empresa, la calle y la ciudad. Elija las líneas que quiera. Una línea sin contenido se omite. También puede indicar un país que se omite, como el suyo. La **Vista previa** muestra la dirección de la primera persona.
- **Línea de saludo** inserta una línea como «Estimado Dr. Fenwick:». Usted elige las palabras. La primera opción, «Estimado Dr. Fenwick:», usa el tratamiento de la persona. Si una persona no tiene tratamiento, usa el nombre y los apellidos, como en «Estimada Nora Pell:». Si una persona no tiene nombre, el saludo dice otra cosa, como «Estimado/a señor/a:», que puede cambiar.
- **Establecer correspondencias de campos** indica al bloque de direcciones y a la línea de saludo qué columna contiene cada parte, cuando los nombres de sus columnas son poco habituales.

## Reglas

Una **regla** hace que una copia sea distinta para algunas personas. Haga clic en **Reglas** y elija una:

- **Si…Entonces…Si no**: muestra un texto cuando una columna tiene un valor y otro texto cuando no lo tiene. Por ejemplo, si Provincia es «CA», escriba «Bienvenido a casa».
- **Omitir registro si**: deja fuera a una persona cuando una columna cumple una prueba que usted define, como cuando el apellido está vacío.
- **Registro siguiente** y **Registro siguiente si**: usan los datos de la persona siguiente en el mismo lugar. Las etiquetas usan esta regla para poner una persona distinta en cada etiqueta.
- **Número de registro de combinación** inserta el número de fila de la persona en la lista. **Número de secuencia de combinación** cuenta las copias hechas hasta ese momento.
- **Preguntar** y **Rellenar**: le preguntan algo al terminar la combinación. Preguntar guarda la respuesta con un nombre. Rellenar pone la respuesta en el texto.
- **Establecer marcador**: da a un nombre un valor. Una referencia cruzada a ese nombre muestra el valor.

## Vista previa de los resultados

Haga clic en **Correspondencia > Vista previa de resultados**. Se abre un panel que muestra la página de una persona. Use **Primer registro**, **Registro anterior**, **Registro siguiente** y **Último registro** para recorrer las personas, o escriba un número. **Buscar destinatario** salta a la siguiente persona que tiene sus palabras en algún dato.

**Resaltar campos de combinación** sombrea en gris los campos de combinación de la página para que vea dónde están. Otros campos, como los números de página, no se sombrean. El sombreado se ve en pantalla y nunca se imprime.

Su documento no cambia. **Buscar errores** le avisa cuando la lista no tiene una columna para un campo o cuando no se incluye a nadie.

## Finalizar la combinación

Haga clic en **Correspondencia > Finalizar y combinar**:

- **Editar documentos individuales** crea un documento nuevo con la copia de cada persona. Puede cambiarlo antes de imprimir.
- **Imprimir documentos** crea ese documento y abre la página **Imprimir**.
- **Guardar como PDF** guarda todas las copias en un solo archivo PDF.
- **Enviar mensajes de correo electrónico** crea un archivo de mensaje .eml por cada persona, en una carpeta que usted elige. Elija la columna que contiene las direcciones de correo electrónico y escriba un asunto. JeffWrite no envía los mensajes. Abra los archivos en su programa de correo.
- **Guardar cada uno como archivo** crea un archivo por persona, en una carpeta que usted elige, como archivo .docx o PDF. Nombre los archivos con columnas entre llaves, como {Apellido}, {Nombre}; un nombre usado dos veces recibe un número. Un cuadro muestra los nombres de los primeros archivos y cuántos se crearán. Se le pregunta antes de crear más de 200 archivos, y una vez si ya hay archivos con los mismos nombres en la carpeta. Haga clic en **Cancelar** para detener el proceso entre archivos: los archivos ya creados se conservan; cerrar la ventana tiene el mismo efecto. Un archivo que es un vínculo a otro archivo se reemplaza por un archivo nuevo, y el archivo al que apuntaba no se modifica. Los archivos contienen la carta de una sola persona: no contienen la lista, su ubicación ni quién quedó fuera. Una combinación crea como máximo 100 000 archivos.

Las personas que desmarcó en la lista quedan fuera.

Solo se crea un archivo de mensaje para una persona cuya dirección es una sola dirección de correo electrónico. Si una dirección contiene dos (separadas por una coma o un punto y coma), tiene un nombre añadido o no tiene dominio, esa persona no recibe mensaje, y JeffWrite le indica cuántas son. Un asunto largo se guarda en partes que los programas de correo vuelven a unir.

La combinación muestra una ventana de progreso, y **Cancelar** la detiene. Si una regla hace una pregunta (Preguntar o Rellenar), se le pregunta cada pregunta distinta una vez, hasta 20. Después, el resto usa sus respuestas predeterminadas. Si cancela una pregunta, se detiene toda la combinación. Una combinación se detiene, y lo indica, si fuera a crear más de 10 000 páginas, para que un documento muy largo con una lista muy larga no tarde horas. Combine una parte de la lista cada vez.

## Sobres

Haga clic en **Correspondencia > Sobres**. Escriba la dirección del destinatario y su dirección de remitente, y elija el tamaño del sobre de la lista. Los tamaños aparecen con su ancho y alto. Haga clic en **Añadir al documento** para poner el sobre en una página propia al principio del documento, o en **Imprimir** para imprimirlo. La página tiene el ancho del lado largo del sobre, que es como la mayoría de las impresoras aceptan un sobre.

Debajo de los tamaños, indique cómo entra el sobre en la impresora. **Borde de alimentación** es el borde que entra primero, **Colocar en la bandeja** es dónde se sitúa (contra la izquierda, centrado o contra la derecha), y **Cara** es el lado que mira hacia arriba. Si el borde corto entra primero, **Girar la página en el sentido de las agujas del reloj** elige el sentido en que se gira la página. La imagen junto a las opciones muestra la bandeja desde arriba, el sobre en ella y una flecha que indica por dónde entra. Al imprimir, la página se gira para coincidir: si entra primero el borde largo, se imprime la página tal como está colocada (boca abajo cuando entra con la cara hacia abajo), y si entra primero el borde corto, se imprime de lado. La posición del sobre en la bandeja solo cambia la imagen, como recordatorio: ajuste a mano las guías de la bandeja de la impresora. Con la cara hacia abajo, la página gira media vuelta más, así que imprima primero un sobre de prueba y compruebe en qué sentido sale la dirección. Su elección se conserva para el siguiente sobre, y un sobre añadido a un documento la conserva en los archivos .docx y .odt. Un archivo .rtf no puede guardarla: JeffWrite le avisa cuando guarda uno. La pantalla Imprimir muestra el sobre girado tal como saldrá, e indica cuándo no se aplica el giro porque las páginas comparten hoja, se escalan a un tamaño de papel, están giradas o están en un folleto plegado. Exportar a PDF no gira el sobre, porque un PDF es para leerlo en pantalla; use Imprimir y elija un archivo para obtener la página girada. Cada sobre se gira según la opción elegida para él, así que un mismo documento puede tener sobres que entran de formas distintas.

Para crear sobres en una combinación, haga clic en **Correspondencia > Iniciar combinación de correspondencia > Sobres**. Cada sobre tiene un bloque de direcciones.

## Etiquetas

Haga clic en **Correspondencia > Etiquetas**. Escriba la dirección y elija la hoja de la lista. Una hoja se nombra por cuántas etiquetas tiene y por el tamaño de cada una. Si su hoja no está en la lista, elija **Hoja propia** y escriba las medidas: cuántas etiquetas van a lo ancho y a lo alto, el tamaño de una etiqueta, el espacio por encima y al lado de la primera etiqueta, y la distancia entre etiquetas.

- **Página completa de la misma etiqueta** pone la misma dirección en todas las etiquetas de la hoja.
- **Una sola etiqueta** pone la dirección en una etiqueta, para que pueda aprovechar una hoja que ya está parcialmente usada. Indique la fila y la columna.

Haga clic en **Documento nuevo** para crear un documento que pueda revisar y cambiar, o en **Imprimir** para imprimirlo.

Para crear etiquetas en una combinación, haga clic en **Correspondencia > Iniciar combinación de correspondencia > Etiquetas**. La primera etiqueta tiene un bloque de direcciones, y cada una de las demás empieza con una regla de **Registro siguiente**. Si cambia la primera etiqueta, haga clic en **Actualizar etiquetas** para copiar el cambio a todas las demás.

## Qué guarda el archivo

El tipo de combinación, el nombre y la ubicación de la lista, el asunto y la columna de correo electrónico se guardan en su archivo .docx. Las personas que desmarcó también se guardan, como códigos breves de la columna que eligió, no como nombres ni direcciones (solo un archivo .docx conserva esto; Comprobar compatibilidad lo indica para los demás tipos). Sus elecciones de Establecer correspondencias de campos también se guardan. Una lista se vuelve a leer de su archivo cada vez. Si el archivo no está donde estaba, JeffWrite busca junto a su documento y, si no lo encuentra, le pide que lo elija.

Una lista puede tener hasta 1000 columnas y 4 000 000 de celdas en total, y una combinación usa las primeras 100 000 personas. Si un archivo tiene más, JeffWrite usa lo que cabe y se lo indica. Las filas vacías se omiten de la lista.

## Temas relacionados

- [Usar campos](fields)
- [Imprimir](print)
- [Crear y cambiar tablas](tables)
