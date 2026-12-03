# Gráficos
<!-- keywords: gráfico, gráficos, diagrama, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico circular, anel, área, dispersão, inserir gráfico, gráfico de um ficheiro, trazer um gráfico, dados do gráfico, editar dados, título do gráfico, legenda, etiquetas de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grelha, estilo do gráfico, linha de tendência, barras de erro, cores do gráfico, esquema rápido, formatar elemento do gráfico -->

Um **gráfico** transforma números numa imagem, como colunas, uma linha ou fatias de um círculo. Este tópico mostra como colocar um gráfico numa página, como escrever os seus números e como alterar o seu aspeto.

## Colocar um gráfico numa página

1. Vá até à página onde o gráfico deve ficar.
2. Clique em **Inserir > Gráfico** e escolha um tipo: colunas, colunas empilhadas, colunas empilhadas 100%, barras, barras empilhadas, linhas, linhas com marcadores, circular, anel, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, máximo-mínimo-fecho, abertura-máximo-mínimo-fecho, volume-máximo-mínimo-fecho, volume-abertura-máximo-mínimo-fecho, bolhas ou bolhas com efeito 3D.

Um gráfico de **cotações** mostra preços: uma linha para cada categoria, do preço mais alto ao mais baixo, com um pequeno ponto para o fecho or, quando há abertura, uma barra entre a abertura e o fecho (clara para uma subida, escura para uma descida). O gráfico é feito a partir das suas colunas exatamente como estão, da esquerda para a direita, e nada verifica se os números correspondem à sua posição; por isso, coloque-os nesta ordem: máximo, mínimo e fecho; abertura, máximo, mínimo e fecho; volume, máximo, mínimo e fecho; ou volume, abertura, máximo, mínimo e fecho. Se as colunas estiverem noutra ordem, o gráfico é desenhado na mesma, mas as marcas significam outra coisa (o ponto do fecho passa para a terceira coluna de preços, e a caixa vai da primeira coluna de preços até à última). Com um volume, o volume é representado por colunas no eixo da esquerda, e os preços são lidos num segundo eixo, à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice indica quantas são necessárias e não cria nenhum gráfico.

Um gráfico de **bolhas** mostra três números para cada ponto: a distância na horizontal (x), a altura (y) e o tamanho da bolha (tamanho). No JeffCrunch, selecione as células com os valores de x na primeira coluna e, depois, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas a seguir à primeira venham em pares; uma última coluna que sobre é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo, deitado, funciona com linhas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e nenhum gráfico é criado. No Write, no Deck e no Pub, **Editar Dados** lista primeiro os números de x e, depois, lado a lado, os números de y de cada série e os respetivos tamanhos. A maior bolha ocupa cerca de um quarto da altura da área de traçado do gráfico, e cada uma das outras é desenhada de modo que a sua área, e não a sua largura, seja proporcional ao seu tamanho. Uma bolha de tamanho 0, sem tamanho ou com um tamanho que não é um número não é desenhada; uma bolha negativa também não, a menos que mostre bolhas negativas. Uma bolha negativa que seja mostrada é branca, com um contorno preto fino, e tem o tamanho que teria sem o sinal de menos. Os eixos são alargados para que nenhuma bolha fique cortada, a menos que os fixe; nesse caso, as bolhas são cortadas na margem da área de traçado. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam a ser círculos planos. Para alterar a forma como as bolhas são desenhadas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala de Tamanho das Bolhas** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho habitual, e as bolhas crescem mais devagar do que o número); **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo; e **Size Is the Area** ou **Size Is the Width** indica o que é o tamanho. **Trocar Linhas e Colunas** não é oferecido para um gráfico de bolhas, porque os seus números de x, de y e os tamanhos não são do mesmo tipo. Mudar um gráfico para bolhas coloca os seus pontos segundo os números das categorias (ou 1, 2, 3 para palavras) e atribui-lhes um só tamanho; voltar ao tipo anterior mantém os tamanhos. Os gráficos de bolhas são desenhados a partir de uma parte das bolhas quando há mais do que uma imagem consegue mostrar, e as maiores são sempre mantidas.

Um gráfico **empilhado** sobrepõe as séries umas às outras. Um gráfico **empilhado 100%** faz com que cada pilha tenha a mesma altura, para que veja as proporções. Um gráfico de **dispersão** coloca cada ponto onde os seus dois números indicam.

O gráfico aparece com números de exemplo, no centro da página, e o separador **Formatar Gráfico** abre-se. Um gráfico é um objeto como uma imagem ou uma forma: arraste-o para o mover, arraste uma alça para alterar o tamanho (o gráfico é desenhado de novo para caber, para que as suas palavras mantenham a forma certa) e rode-o com **Rodar** no grupo **Organizar**.

## Trazer um gráfico de um ficheiro

Clique em **Inserir > Gráfico > A partir de Ficheiro** e escolha uma apresentação (.pptx), um documento (.docx) ou um livro de cálculo (.xlsx). Se o ficheiro tiver um só gráfico, esse gráfico é inserido. Se tiver mais, aparece uma lista com a posição de cada um (o diapositivo, a folha ou o parágrafo a que pertence); escolha um e clique em **OK**. São listados, no máximo, os primeiros 200 gráficos, e a lista indica quando há mais.

- O gráfico é inserido no centro da página como um só passo a anular.
- Um gráfico de uma apresentação ou de um documento vem com o respetivo livro. Quando a grelha consegue conter os seus números, **Editar Dados** altera as células, tal como acontece com qualquer gráfico que tenha um livro.
- Um gráfico de um livro de cálculo vem com os números que mostra, e não com as células do livro, e a barra de estado indica-o. Quando a grelha consegue conter esses números, **Editar Dados** altera-os aqui, e nunca o livro.
- O gráfico é uma cópia. Não é mantida nenhuma ligação ao ficheiro, e uma alteração posterior ao ficheiro não chega ao gráfico. Um livro de cálculo que o gráfico indica por nome de ficheiro ou endereço Web nunca é aberto: o gráfico mantém os números que mostra, e a barra de estado indica que não conseguiu manter o seu livro.
- Alguns gráficos são inseridos apenas para leitura: o gráfico é mostrado tal como está, os seus números não podem ser alterados aqui, e a barra de estado indica o motivo (por exemplo, o gráfico tem partes que são mantidas tal como estão, ou lê células que a grelha não consegue acompanhar). Os comandos para os seus números ficam esbatidos, e as respetivas dicas dizem o mesmo.
- Um gráfico de um tipo que ainda não pode ser desenhado aparece na lista, mas escolhê-lo não insere nada, e uma mensagem informa isso.

## Escrever os seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Abre-se uma tabela.

- A primeira coluna contém as palavras por baixo dos pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As restantes células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para acrescentar, ou em **Remover Última Linha** ou **Remover Última Coluna** para retirar. Clique em **OK**. Se uma célula não for um número, o gráfico não é alterado, e a barra de estado indica em que linha está o problema. Um gráfico pode ter até 200 categorias e 24 séries.

Para um gráfico de dispersão, a primeira coluna contém os números que colocam os pontos da esquerda para a direita.

Um gráfico que cria aqui guarda também, dentro do seu ficheiro, um pequeno livro de cálculo, com as mesmas palavras e números, para que outro programa possa abrir os dados do gráfico. As palavras de um gráfico mantêm, no máximo, 256 carateres, e uma quebra de linha ou outro carácter de controlo passa a espaço. Uma série sem nome é designada **Série1**, **Série2**, e assim por diante. Quando o documento já tem o número máximo de livros que pode manter, a barra de estado indica que um gráfico não conseguiu manter o seu livro, e o gráfico guarda os seus números dentro de si.

## Alterar o aspeto

Estes comandos estão no separador **Formatar Gráfico**. Cada um é um único passo a anular, e o gráfico mantém as suas cores e o resto do aspeto.

- **Alterar Tipo de Gráfico** transforma o gráfico noutro tipo com os mesmos números. Para mudar para um tipo de cotações, as séries do gráfico têm de estar na ordem que esse tipo pede; se não estiverem, o programa indica a ordem e deixa o gráfico como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** altera as suas palavras.
- **Legenda** é a chave que indica qual a cor de cada série. Coloque-a à direita, em cima, à esquerda ou em baixo, ou retire-a.
- **Eixos** mostra ou oculta a linha de palavras por baixo do gráfico (as **categorias**) e a linha de números ao lado (os **valores**), e define um título para cada uma. Um gráfico circular não tem eixos.
- **Linhas de Grelha** desenha linhas ténues no gráfico para ajudar a seguir os números. As linhas **principais** ficam nos números principais do lado, e as **secundárias** ficam entre elas.
- **Estilos de Gráfico** escolhe um de oito estilos gerais.
- **Etiquetas de Dados** escreve cada número na sua coluna, ponto ou fatia.

## Acrescentar linhas de tendência, barras de erro e cores

Selecione o gráfico. Três pequenos botões ficam ao lado dele, e os mesmos comandos estão no separador **Formatar Gráfico**.

- **Elementos do Gráfico** (o botão de adição) acrescenta ou retira uma parte do gráfico: o título, as etiquetas, uma tabela com os números e muito mais. A sua entrada **Linha de Tendência** desenha uma linha que passa pelos pontos e mostra para onde se dirigem (linear, exponencial e outros tipos), e pode escrever a equação da linha no gráfico. A sua entrada **Barras de Erro** desenha uma pequena barra em cada ponto, para indicar quanto o número verdadeiro pode diferir do número mostrado: um valor fixo, uma percentagem ou a dispersão dos números.
- **Esquemas** escolhe um de vários posicionamentos prontos do título, da legenda e das etiquetas.
- **Cores** altera as cores em que as séries são desenhadas. **Aspetos** (o botão do pincel) escolhe um aspeto geral.
- **Filtros do Gráfico** (o botão do funil) oculta uma série sem apagar os seus números.
- **Formatar Gráfico** abre uma janela para o aspeto de uma parte: o gráfico inteiro, a área de traçado ou uma série. **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem o intervalo, os passos e o formato numérico de um eixo.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de traçado e cada série. Escolha uma, e **Formatar Seleção** abre a janela de formatação nessa parte. **Repor para Corresponder ao Estilo** retira o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe atribui. Para a área do gráfico, isso é o seu preenchimento, a sua linha e a cor do texto que um aspeto definiu (o texto claro do aspeto escuro volta à cor de texto do tema). Para a área de traçado, são o seu preenchimento e a sua linha. Para uma série, é a sua cor (a que a escolha de Cores ou o estilo do gráfico lhe dá), o seu contorno, as suas marcas tal como o tipo de gráfico as tem e as cores dos seus pontos; uma linha suavizada mantém-se quando o tipo de gráfico é suavizado. Não altera títulos, a legenda, etiquetas, eixos, linhas de grelha ou dados, e não faz nada a uma parte que já corresponda ao estilo. É um passo a anular.
- **Dados do Gráfico** e **Trocar Linhas e Colunas** alteram quais os números que são as séries e quais são as categorias.

Cada um destes comandos é um passo a anular.

## Guardar, imprimir e PDF

- Um ficheiro **.jpub** mantém o gráfico como gráfico, para que o possa abrir mais tarde e alterar os seus números.
- Um ficheiro **.pub** não consegue conter um gráfico que outros programas abram como gráfico. O JeffPub guarda o gráfico como uma imagem dele e indica quantos gráficos guardou dessa forma. Mantenha uma cópia em **.jpub** se quiser alterar os números mais tarde.
- O **PDF** e a impressão desenham o gráfico como linhas, formas e texto real, e não como imagem, por isso mantém-se nítido a qualquer tamanho.
