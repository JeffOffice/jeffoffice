# Gráficos
<!-- keywords: gráfico, gráficos, diagrama, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico circular, anel, área, dispersão, inserir gráfico, dados do gráfico, editar dados, título do gráfico, legenda, etiquetas de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grelha, estilo do gráfico, linha de tendência, barras de erro, cores do gráfico, esquema rápido, formatar parte do gráfico -->

Um **gráfico** transforma números numa imagem, como colunas, uma linha ou fatias de um círculo. Este tópico mostra como colocar um gráfico numa página, como escrever os seus números e como alterar o seu aspeto.

## Colocar um gráfico numa página

1. Vá à página onde deve ficar o gráfico.
2. Clique em **Inserir > Gráfico** e escolha um tipo: colunas, colunas empilhadas, colunas empilhadas 100%, barras, barras empilhadas, linhas, linhas com marcadores, circular, anel, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, máximo-mínimo-fecho, abertura-máximo-mínimo-fecho, volume-máximo-mínimo-fecho, volume-abertura-máximo-mínimo-fecho, bolhas ou bolhas com efeito 3D.

Um gráfico de **cotações** mostra preços: uma linha para cada categoria, do preço mais alto ao mais baixo, com um pequeno ponto para o fecho or, quando existe abertura, uma barra entre a abertura e o fecho (clara para uma subida, escura para uma descida). O gráfico é feito a partir das suas colunas tal como estão, da esquerda para a direita, e nada verifica se os números correspondem ao seu lugar; por isso, coloque-os nesta ordem: máximo, mínimo e fecho; abertura, máximo, mínimo e fecho; volume, máximo, mínimo e fecho; ou volume, abertura, máximo, mínimo e fecho. Se as colunas estiverem noutra ordem, o gráfico é desenhado na mesma, mas as marcas significam outra coisa (o ponto do fecho passa para a terceira coluna de preços, e a caixa vai da primeira coluna de preços até à última). Com volume, o volume é representado por colunas no eixo da esquerda e os preços são lidos num segundo eixo, à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice indica quantas são necessárias e não cria nenhum gráfico.

Um gráfico de **bolhas** mostra três números para cada ponto: a sua posição horizontal (x), a sua altura (y) e o tamanho da sua bolha (tamanho). No JeffCrunch, selecione as células com os valores de x na primeira coluna e, depois, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas a seguir à primeira surjam em pares; uma última coluna que sobre é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo, rodado, funciona em linhas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e não é criado nenhum gráfico. No Write, no Deck e no Pub, **Editar Dados** lista primeiro os números de x e, depois, lado a lado, os números de y de cada série e os seus tamanhos. A maior bolha ocupa cerca de um quarto da altura da área de traçado do gráfico, e cada uma das outras é desenhada de forma que a sua área, e não a sua largura, seja proporcional ao seu tamanho. Uma bolha de tamanho 0, sem tamanho, ou com um tamanho que não é um número não é desenhada, e também não é desenhada uma bolha negativa, a não ser que mostre bolhas negativas; uma bolha negativa que seja mostrada é branca, com um contorno preto fino, e tem o tamanho que teria sem o sinal de menos. Os eixos são alargados o suficiente para que nenhuma bolha fique cortada, a não ser que os fixe; nesse caso, as bolhas são cortadas na margem da área de traçado. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam a ser círculos planos. Para alterar a forma como as bolhas são desenhadas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala do Tamanho das Bolhas** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho habitual, e as bolhas crescem mais devagar do que o número); **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo; e **O Tamanho é a Área** ou **O Tamanho é a Largura** indica o que é o tamanho. **Trocar Linhas e Colunas** não é oferecido para um gráfico de bolhas, porque os seus números de x, de y e os tamanhos não são do mesmo tipo. Ao mudar um gráfico para bolhas, os seus pontos são colocados pelos números de categoria (ou 1, 2, 3, no caso de palavras) e recebem todos o mesmo tamanho; ao voltar ao tipo anterior, os tamanhos são mantidos. Os gráficos de bolhas são desenhados só com parte das bolhas quando há mais do que uma imagem consegue mostrar, mantendo-se sempre as maiores.

Um gráfico **empilhado** sobrepõe as séries umas às outras. Um gráfico **empilhado 100%** faz com que cada pilha tenha a mesma altura, para que veja percentagens. Um gráfico de **dispersão** coloca cada ponto onde os seus dois números indicam.

O gráfico aparece com números de exemplo, no centro da página, e o separador **Formatar Gráfico** abre-se. Um gráfico é um objeto como uma imagem ou uma forma: arraste-o para o mover, arraste uma alça para alterar o seu tamanho (o gráfico é desenhado de novo para caber, e as suas palavras mantêm a forma certa) e rode-o com **Rodar** no grupo **Organizar**.

## Escrever os seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Abre-se uma tabela.

- A primeira coluna contém as palavras por baixo dos pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As outras células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para acrescentar mais, ou em **Remover Última Linha** ou **Remover Última Coluna** para retirar. Clique em **OK**. Se uma célula não for um número, o gráfico não é alterado, e a barra de estado indica em que linha está o problema. Um gráfico pode ter até 200 categorias e 24 séries.

Num gráfico de dispersão, a primeira coluna contém os números que colocam os pontos da esquerda para a direita.

## Alterar o aspeto

Estes comandos estão no separador **Formatar Gráfico**. Cada um é um único passo a anular, e o gráfico mantém as suas cores e o resto do seu aspeto.

- **Alterar Tipo de Gráfico** transforma o gráfico noutro tipo com os mesmos números. Para mudar para um tipo de cotações, as séries do gráfico têm de estar na ordem que esse tipo pede; se não estiverem, o programa indica a ordem e deixa o gráfico como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** altera as suas palavras.
- **Legenda** é a chave que indica qual a cor de cada série. Coloque-a à direita, em cima, à esquerda ou em baixo, ou retire-a.
- **Eixos** mostra ou oculta a linha de palavras por baixo do gráfico (as **categorias**) e a linha de números ao lado (os **valores**), e define um título para cada uma. Um gráfico circular não tem eixos.
- **Linhas de Grelha** desenha linhas ténues através do gráfico, para ajudar a seguir os números. As linhas **principais** ficam nos números principais do lado, e as linhas **secundárias** ficam entre elas.
- **Estilos de Gráfico** escolhe um de oito estilos gerais.
- **Etiquetas de Dados** escreve cada número na sua coluna, ponto ou fatia.

## Acrescentar linhas de tendência, barras de erro e cores

Selecione o gráfico. Três pequenos botões ficam ao lado dele, e os mesmos comandos estão no separador **Formatar Gráfico**.

- **Elementos do Gráfico** (o botão de mais) acrescenta ou retira uma parte do gráfico: o título, as etiquetas, uma tabela dos números e outras. A sua entrada **Linha de Tendência** desenha uma linha através dos pontos que mostra para onde se dirigem (linear, exponencial e outros tipos), e pode escrever a equação da linha no gráfico. A sua entrada **Barras de Erro** desenha uma pequena barra em cada ponto para indicar quanto o número real pode diferir do número mostrado: um valor fixo, uma percentagem ou a dispersão dos números.
- **Esquemas** escolhe um de vários posicionamentos prontos do título, da legenda e das etiquetas.
- **Cores** altera as cores em que as séries são desenhadas. **Estilos** (o botão do pincel) escolhe um aspeto geral.
- **Filtros do Gráfico** (o botão do funil) oculta uma série sem apagar os seus números.
- **Formatar Gráfico** abre uma janela para o aspeto de uma parte: o gráfico inteiro, a área de traçado ou uma série. **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem o intervalo, os passos e o formato numérico de um eixo.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de traçado e cada série. Escolha uma, e **Formatar Seleção** abre a janela de formatação nessa parte. **Repor para Corresponder ao Estilo** retira o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe atribui. Para a área do gráfico, isso significa o seu preenchimento, a sua linha e a cor do texto definida por um estilo (o texto claro do aspeto escuro volta a ser a cor de texto do tema). Para a área de traçado, são o seu preenchimento e a sua linha. Para uma série, é a sua cor (a que lhe é atribuída pela escolha de Cores ou pelo estilo do gráfico), o seu contorno, as suas marcas tal como o tipo de gráfico as tem, e as cores dos seus pontos; uma linha suavizada mantém-se quando o tipo de gráfico é suavizado. Não altera títulos, a legenda, etiquetas, eixos, linhas de grelha nem os dados, e não faz nada a uma parte que já corresponda ao estilo. É um passo a anular.
- **Dados do Gráfico** e **Trocar Linhas e Colunas** alteram quais os números que são as séries e quais são as categorias.

Cada um destes comandos é um único passo a anular.

## Guardar, imprimir e PDF

- Um ficheiro **.jpub** mantém o gráfico como gráfico, para que o possa abrir mais tarde e alterar os seus números.
- Um ficheiro **.pub** não consegue guardar um gráfico que outros programas abram como gráfico. O JeffPub guarda o gráfico como uma imagem dele e indica quantos gráficos guardou dessa forma. Mantenha uma cópia **.jpub** se quiser alterar os números mais tarde.
- O **PDF** e a impressão desenham o gráfico como linhas, formas e texto real, e não como imagem, por isso fica nítido em qualquer tamanho.
