# Gráficos
<!-- keywords: gráfico, gráficos, diagrama, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico circular, anel, área, dispersão, inserir gráfico, gráfico a partir de ficheiro, trazer um gráfico, dados do gráfico, editar dados, título do gráfico, legenda, etiquetas de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grelha, estilo de gráfico, linha de tendência, barras de erro, cores do gráfico, esquema rápido, formatar elemento do gráfico -->

Um **gráfico** transforma números numa imagem, como colunas, uma linha ou fatias de um círculo. Este tema mostra como colocar um gráfico numa página, como escrever os seus números e como alterar o seu aspeto.

## Colocar um gráfico numa página

1. Vá até à página onde o gráfico deve ficar.
2. Clique em **Inserir > Gráfico** e escolha um tipo: colunas, colunas empilhadas, colunas empilhadas 100%, barras, barras empilhadas, linhas, linhas com marcadores, circular, anel, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, máximo-mínimo-fecho, abertura-máximo-mínimo-fecho, volume-máximo-mínimo-fecho, volume-abertura-máximo-mínimo-fecho, bolhas ou bolhas com efeito 3D.

Um gráfico **de cotações** mostra preços: uma linha para cada categoria, do preço mais alto ao mais baixo, com um pequeno ponto para o fecho ou, quando há abertura, uma barra entre a abertura e o fecho (clara para uma subida, escura para uma descida). O gráfico é feito com as suas colunas exatamente como estão, da esquerda para a direita, e nada verifica se os números correspondem à sua posição; por isso, coloque-os nesta ordem: máximo, mínimo e fecho; abertura, máximo, mínimo e fecho; volume, máximo, mínimo e fecho; ou volume, abertura, máximo, mínimo e fecho. Se as colunas estiverem noutra ordem, o gráfico é desenhado na mesma, mas as marcas têm outro significado (o ponto do fecho fica na terceira coluna de preços, e a caixa vai da primeira coluna de preços à última). Com volume, o volume é lido em colunas no eixo da esquerda e os preços são lidos num segundo eixo, à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice indica quantas são necessárias e não cria nenhum gráfico.

Um gráfico de **bolhas** mostra três números para cada ponto: a sua posição horizontal (x), a sua altura (y) e o tamanho da bolha. No JeffCrunch, selecione as células com os valores de x na primeira coluna e, depois, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas a seguir à primeira surjam em pares; uma última coluna que sobre é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo vale, rodado, para linhas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e não é criado nenhum gráfico. No Write, no Deck e no Pub, **Editar Dados** lista primeiro os números de x e, depois, lado a lado, os números de y de cada série e os respetivos tamanhos. A maior bolha ocupa cerca de um quarto da altura da área de traçado do gráfico, e cada uma das outras é desenhada de modo que a sua área, e não a sua largura, seja proporcional ao tamanho. Uma bolha de tamanho 0, sem tamanho, ou com um tamanho que não é um número, não é desenhada; também não é desenhada uma bolha negativa, a não ser que mostre bolhas negativas. Uma bolha negativa que seja mostrada é branca, com um contorno preto fino, e tem o tamanho que teria sem o sinal de menos. Os eixos são alargados para que nenhuma bolha fique cortada, a menos que os fixe; nesse caso, as bolhas são cortadas na borda da área de traçado. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam a ser círculos planos. Para alterar o modo como as bolhas são desenhadas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala do Tamanho das Bolhas** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho habitual, e as bolhas crescem mais devagar do que o número); **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo; e **O Tamanho é a Área** ou **O Tamanho é a Largura** indica o que o tamanho representa. **Trocar Linhas e Colunas** não é oferecido para um gráfico de bolhas, porque os seus números de x, de y e os tamanhos não são do mesmo tipo. Ao mudar um gráfico para bolhas, os seus pontos são colocados pelos números de categoria (ou 1, 2, 3 para palavras) e recebem um único tamanho; ao voltar ao tipo anterior, os tamanhos são mantidos. Os gráficos de bolhas são desenhados só com parte das bolhas quando há mais do que uma imagem consegue mostrar, e as maiores são sempre mantidas.

Um gráfico **empilhado** sobrepõe as séries umas às outras. Um gráfico **empilhado 100%** faz com que cada pilha tenha a mesma altura, para que veja proporções. Um gráfico de **dispersão** coloca cada ponto onde os seus dois números indicam.

O gráfico surge com números de exemplo, no centro da página, e abre-se o separador **Formatar Gráfico**. Um gráfico é um objeto como uma imagem ou uma forma: arraste-o para o mover, arraste uma alça para alterar o tamanho (o gráfico é desenhado de novo para caber, e as suas palavras mantêm a forma certa) e rode-o com **Rodar** no grupo **Organizar**.

## Trazer um gráfico a partir de um ficheiro

Clique em **Inserir > Gráfico > A partir de Ficheiro** e escolha uma apresentação (.pptx), um documento (.docx) ou um livro de cálculo (.xlsx). Se o ficheiro tiver um gráfico, este é inserido. Se tiver mais, aparece uma lista que indica onde está cada um (o diapositivo, a folha ou o parágrafo a que pertence); escolha um e clique em **OK**. São listados, no máximo, os primeiros 200 gráficos, e a lista indica quando existem mais.

- O gráfico é colocado no centro da página como um único passo que pode ser anulado.
- Um gráfico de uma apresentação ou de um documento vem com o seu livro de cálculo. Quando a grelha consegue conter os seus números, **Editar Dados** altera as células, tal como acontece com qualquer gráfico que tenha um livro.
- Um gráfico de um livro de cálculo vem com os números que mostra, e não com as células do livro, e a barra de estado indica-o. Quando a grelha consegue conter esses números, **Editar Dados** altera-os aqui, e nunca o livro.
- O gráfico é uma cópia. Não é mantida nenhuma ligação ao ficheiro, e uma alteração posterior ao ficheiro não chega até ele. Um livro de cálculo que o gráfico indique por nome de ficheiro ou endereço Web nunca é aberto: o gráfico mantém os números que mostra, e a barra de estado indica que não conseguiu manter o seu livro.
- Alguns gráficos são abertos só para leitura: o gráfico é mostrado tal como está, os seus números não podem ser alterados aqui, e a barra de estado indica o motivo (por exemplo, o gráfico tem partes que são mantidas como estão, ou lê células que a grelha não consegue acompanhar). Os comandos para os seus números ficam esbatidos, e as suas sugestões dizem o mesmo.
- Um gráfico de um tipo que ainda não pode ser desenhado aparece na lista, mas escolhê-lo não insere nada, e uma mensagem indica-o.

## Escrever os seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Abre-se uma tabela.

- A primeira coluna contém as palavras sob os pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As restantes células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para acrescentar, ou em **Remover Última Linha** ou **Remover Última Coluna** para retirar. Clique em **OK**. Se uma célula não for um número, o gráfico não é alterado, e a barra de estado indica-lhe a linha. Um gráfico pode ter até 200 categorias e 24 séries.

Num gráfico de dispersão, a primeira coluna contém os números que colocam os pontos da esquerda para a direita.

## Gráficos com livro de cálculo: fórmulas permitidas

Um gráfico que tem um livro de cálculo por detrás (um criado aqui, ou um que veio com o seu livro) abre esse livro como uma folha quando clica em **Formatar Gráfico > Editar Dados**. Escreva em qualquer célula, use a barra de fórmulas acima das células e use os separadores se o livro tiver mais do que uma folha. Um número que o gráfico lê pode ser uma fórmula, como `=SOMA(B2:B5)`, ou uma referência a uma célula de outra folha do mesmo livro. Clique em **Concluir** e o gráfico mostra o que as células contêm agora. O livro, com as suas fórmulas, e os números do gráfico são guardados em conjunto como um único passo que pode ser anulado. **Cancelar** ou **Esc** não altera nada.

A folha nunca abre outro ficheiro nem obtém nada da Web. Um livro muito grande não é aberto como folha. Se acrescentar uma linha ou coluna acima ou dentro das células que o gráfico lê, o gráfico acompanha-as. Se acrescentar, retirar, mudar o nome ou mover uma folha, ou retirar as células que o gráfico lê, a folha indica-o, e **Concluir** só fica disponível depois de anular essa alteração.

As células que o gráfico lê são marcadas a cor, e uma linha sobre as células indica-as. Para acrescentar uma série a um gráfico criado aqui, preencha a coluna logo à direita da última série, com o nome no topo e um número por baixo. Para acrescentar um ponto, preencha a linha logo abaixo da última. Escolha **Concluir** e o gráfico incorpora-o. Para retirar a última série ou ponto, esvazie a sua coluna ou linha. Um espaço, ou seja, uma coluna ou linha vazia no meio, não é incorporado, e uma célula em branco, ou um erro como #DIV/0!, é uma falha no gráfico.

**Selecionar Dados** e **Trocar Linhas e Colunas** continuam disponíveis para um gráfico criado aqui enquanto as suas células estiverem lado a lado. Estes comandos recriam o livro a partir dos números que o gráfico contém, pelo que uma fórmula passa a ser o seu resultado (Anular repõe a fórmula). Se afastar as células, por exemplo inserindo uma coluna entre duas séries, **Concluir** indica-o primeiro e permite voltar atrás. Uma série que tenha ocultado com o filtro do gráfico continua oculta quando edita os dados, e a folha mostra todas as suas células.

Um gráfico criado aqui guarda também, dentro do seu ficheiro, um pequeno livro de cálculo (um ficheiro de folha de cálculo), com as mesmas palavras e números, para que outro programa possa abrir os dados do gráfico. As palavras de um gráfico têm no máximo 256 carateres, e uma quebra de linha ou outro carácter de controlo passa a espaço. Uma série sem nome é designada **Série1**, **Série2**, e assim por diante. Quando o documento já tem o número máximo de livros que pode guardar, a barra de estado indica que um gráfico não conseguiu guardar o seu livro, e o gráfico guarda os seus números dentro de si próprio.

## Alterar o aspeto

Estes comandos estão no separador **Formatar Gráfico**. Cada um é um único passo que pode ser anulado, e o gráfico mantém as suas cores e o resto do seu aspeto.

- **Alterar Tipo de Gráfico** transforma o gráfico noutro tipo com os mesmos números. Para mudar para um tipo de cotações, as séries do gráfico têm de estar na ordem que esse tipo exige; se não estiverem, o programa indica-lhe a ordem e deixa o gráfico como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** altera as suas palavras.
- **Legenda** é a chave que indica qual a cor de cada série. Coloque-a à direita, em cima, à esquerda ou em baixo, ou retire-a.
- **Eixos** mostra ou oculta a linha de palavras sob o gráfico (as **categorias**) e a linha de números ao lado (os **valores**), e define um título para cada uma. Um gráfico circular não tem eixos.
- **Linhas de Grelha** desenha linhas ténues através do gráfico, para ajudar a seguir os números. As linhas **principais** ficam nos números principais do lado, e as **secundárias** ficam entre elas.
- **Estilos de Gráfico** escolhe um de oito estilos gerais.
- **Etiquetas de Dados** escreve cada número na sua coluna, ponto ou fatia.

## Acrescentar linhas de tendência, barras de erro e cores

Selecione o gráfico. Ao lado dele aparecem três pequenos botões, e os mesmos comandos estão no separador **Formatar Gráfico**.

- **Elementos do Gráfico** (o botão de mais) acrescenta ou retira uma parte do gráfico: o título, as etiquetas, uma tabela com os números, e outros. A sua entrada **Linha de Tendência** desenha uma linha através dos pontos que mostra para onde se dirigem (linear, exponencial e outros tipos), e pode escrever a equação da linha no gráfico. A entrada **Barras de Erro** desenha uma pequena barra em cada ponto, para indicar quanto o número verdadeiro pode diferir do que é mostrado: um valor fixo, uma percentagem ou uma dispersão dos números.
- **Esquemas** escolhe um de vários posicionamentos prontos do título, da legenda e das etiquetas.
- **Cores** altera as cores em que as séries são desenhadas. **Estilos** (o botão do pincel) escolhe um aspeto geral.
- **Filtros do Gráfico** (o botão do funil) oculta uma série sem apagar os seus números.
- **Formatar Gráfico** abre uma janela para o aspeto de uma parte: o gráfico inteiro, a área de traçado ou uma série. **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem o intervalo, os passos e o formato numérico de um eixo.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de traçado e cada série. Escolha uma, e **Formatar Seleção** abre a janela de formatação nessa parte. **Repor para Corresponder ao Estilo** retira o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe atribui. Para a área do gráfico, isso é o seu preenchimento, a sua linha e a cor do texto que um aspeto definiu (o texto claro do aspeto escuro volta à cor de texto do tema). Para a área de traçado, são o seu preenchimento e a sua linha. Para uma série, são a sua cor (a que lhe é atribuída pela escolha de Cores ou pelo estilo do gráfico), o seu contorno, as suas marcas, tal como o tipo de gráfico as tem, e as cores dos seus pontos; uma linha suavizada mantém-se quando o tipo de gráfico é suavizado. Não altera títulos, a legenda, etiquetas, eixos, linhas de grelha nem os dados, e não faz nada a uma parte que já corresponda ao estilo. É um passo de Anular.
- **Editar Dados** e **Trocar Linhas e Colunas** alteram quais os números que são as séries e quais são as categorias.

Cada um destes comandos é um passo que pode ser anulado.

## Guardar, imprimir e PDF

- Um ficheiro **.jpub** mantém o gráfico como gráfico, para que possa abri-lo mais tarde e alterar os seus números.
- Um ficheiro **.pub** não consegue conter um gráfico que outros programas abrem como gráfico. O JeffPub guarda o gráfico como uma imagem dele, e indica quantos gráficos guardou dessa forma. Mantenha uma cópia **.jpub** se quiser alterar os números mais tarde.
- O **PDF** e a impressão desenham o gráfico como linhas, formas e texto real, e não como uma imagem, pelo que se mantém nítido a qualquer tamanho.
