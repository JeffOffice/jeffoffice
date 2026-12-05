# Gráficos

<!-- keywords: gráfico, gráficos, diagrama, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico circular, anel, área, dispersão, inserir gráfico, gráfico a partir de ficheiro, trazer um gráfico, dados do gráfico, editar dados, título do gráfico, legenda, etiquetas de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grelha, estilo do gráfico, elementos do gráfico, esquemas, cores, aspetos, trocar linhas e colunas, tipo de gráfico, formatar eixo, barras de erro, linha de tendência, filtros do gráfico, elementos do gráfico -->

Um **gráfico** transforma números numa imagem, como colunas, uma linha ou fatias de um círculo. Este tópico mostra como colocar um gráfico num diapositivo, como introduzir os seus números e como alterar o seu aspeto.

## Colocar um gráfico num diapositivo

1. Aceda ao diapositivo onde o gráfico deve ficar.
2. Clique em **Inserir > Gráfico** e escolha um tipo: colunas, colunas empilhadas, colunas empilhadas a 100%, barras, barras empilhadas, linhas, linhas com marcadores, circular, anel, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, máximo-mínimo-fecho, abertura-máximo-mínimo-fecho, volume-máximo-mínimo-fecho, volume-abertura-máximo-mínimo-fecho, bolhas ou bolhas com efeito 3D.

Um gráfico **de cotações** mostra preços: uma linha para cada categoria, do preço mais alto ao mais baixo, com um pequeno ponto para o fecho or, quando há abertura, uma barra entre a abertura e o fecho (clara para uma subida, escura para uma descida). O gráfico é feito com as suas colunas exatamente pela ordem em que estão, da esquerda para a direita, e nada verifica se os números correspondem à sua posição; por isso, coloque-os nesta ordem: máximo, mínimo e fecho; abertura, máximo, mínimo e fecho; volume, máximo, mínimo e fecho; ou volume, abertura, máximo, mínimo e fecho. Se as colunas estiverem noutra ordem, o gráfico é desenhado na mesma, mas as marcas têm outro significado (o ponto do fecho fica na terceira coluna de preços, e a caixa vai da primeira coluna de preços até à última). Com volume, o volume é lido numa coluna no eixo da esquerda e os preços são lidos num segundo eixo, à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice indica quantas são necessárias e não cria nenhum gráfico.

Um gráfico de **bolhas** mostra três números para cada ponto: a sua posição horizontal (x), a sua altura (y) e o tamanho da sua bolha (tamanho). No JeffCrunch, selecione as células com os valores de x na primeira coluna e, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas a seguir à primeira venham em pares; uma última coluna que sobre é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo, rodado para o lado, funciona em linhas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e nenhum gráfico é criado. No Write, no Deck e no Pub, **Editar Dados** lista primeiro os números de x e, lado a lado, os números de y de cada série e os seus tamanhos. A maior bolha ocupa cerca de um quarto da altura da área do gráfico, e cada uma das outras é desenhada de modo que a sua área, e não a sua largura, seja proporcional ao seu tamanho. Uma bolha de tamanho 0, sem tamanho ou com um tamanho que não é um número não é desenhada, nem uma bolha negativa, a menos que escolha mostrar bolhas negativas; uma bolha negativa que seja mostrada é branca, com um contorno preto fino, e tem o tamanho do seu valor sem o sinal de menos. Os eixos são alargados o suficiente para que nenhuma bolha fique cortada, a menos que os fixe; nesse caso, as bolhas são cortadas na borda da área do gráfico. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam a ser círculos planos. Para alterar o desenho das bolhas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala do Tamanho das Bolhas** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho habitual, e as bolhas crescem mais devagar do que o número), **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo, e **O Tamanho é a Área** ou **O Tamanho é a Largura** indica o que é o tamanho. **Trocar Linhas e Colunas** não é oferecido para um gráfico de bolhas, porque os seus números de x, de y e os tamanhos não são do mesmo tipo. Mudar um gráfico para bolhas coloca os seus pontos pelos números das categorias (ou 1, 2, 3 para palavras) e dá-lhes um único tamanho; voltar atrás mantém os tamanhos. Os gráficos de bolhas são desenhados a partir de parte das suas bolhas quando há mais do que uma imagem pode mostrar, e as maiores são sempre mantidas.

Um gráfico **empilhado** sobrepõe as séries umas às outras. Um gráfico **empilhado a 100%** torna cada pilha com a mesma altura, para ver as proporções. Um gráfico de **dispersão** coloca cada ponto onde indicam os seus dois números.

O gráfico aparece com números de exemplo, no centro do diapositivo, e o separador **Formatar Gráfico** abre-se. Um gráfico é um objeto como uma imagem ou uma forma: arraste-o para o mover, arraste uma alça para alterar o seu tamanho (o gráfico é desenhado de novo para caber, para que as suas palavras mantenham a forma certa) e rode-o com **Rodar**, no grupo **Desenho** do separador **Base**.

## Trazer um gráfico de um ficheiro

Clique em **Inserir > Gráfico > A partir de Ficheiro** e escolha uma apresentação (.pptx), um documento (.docx) ou um livro de cálculo (.xlsx). Se o ficheiro tiver um gráfico, esse gráfico é inserido. Se tiver mais, aparece uma lista que indica onde está cada um (o diapositivo, a folha ou o parágrafo a que segue); escolha um e clique em **OK**. São listados, no máximo, os primeiros 200 gráficos, e a lista indica quando existem mais.

- O gráfico é colocado no centro do diapositivo como um único passo a anular.
- Um gráfico de uma apresentação ou de um documento vem com o seu livro de cálculo. Quando a grelha consegue conter os seus números, **Editar Dados** altera as células, tal como acontece com qualquer gráfico que tenha um livro.
- Um gráfico de um livro de cálculo vem com os números que mostra, e não com as células do livro, e a barra de estado indica-o. Quando a grelha consegue conter esses números, **Editar Dados** altera-os aqui, e nunca o livro.
- O gráfico é uma cópia. Não é mantida nenhuma ligação ao ficheiro, e uma alteração posterior ao ficheiro não chega até ele. Um livro de cálculo que o gráfico indique por nome de ficheiro ou endereço Web nunca é aberto: o gráfico mantém os números que mostra, e a barra de estado indica que não conseguiu manter o seu livro.
- Alguns gráficos entram só para leitura: o gráfico é mostrado tal como está, os seus números não podem ser alterados aqui, e a barra de estado indica o motivo (por exemplo, o gráfico tem partes que são mantidas tal como estão, ou lê células que a grelha não consegue seguir). Os comandos para os seus números ficam a cinzento, e as suas indicações dizem o mesmo.
- Um gráfico de um tipo que ainda não pode ser desenhado aparece na lista, mas escolhê-lo não insere nada, e uma mensagem indica-o.

## Introduzir os seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Abre-se uma tabela.

- A primeira coluna contém as palavras debaixo dos pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As outras células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para acrescentar, ou em **Remover Última Linha** ou **Remover Última Coluna** para retirar. Clique em **OK**. Se uma célula não for um número, o gráfico não é alterado, e a barra de estado indica em que linha está o problema. Um gráfico pode ter até 200 categorias e 24 séries.

Num gráfico de dispersão, a primeira coluna contém os números que colocam os pontos da esquerda para a direita.

## Gráficos com livro de cálculo: fórmulas permitidas

Um gráfico que tem um livro de cálculo por trás (um criado aqui, ou um que veio com o seu livro) abre esse livro como uma folha quando clica em **Editar Dados** no separador **Gráfico** ou no separador **Formatar Gráfico**. Escreva em qualquer célula, use a barra de fórmulas acima das células e use os separadores se o livro tiver mais do que uma folha. Um número que o gráfico lê pode ser uma fórmula, como `=SOMA(B2:B5)`, ou uma referência a uma célula de outra folha do mesmo livro. Clique em **Concluído** e o gráfico mostra o que as células contêm agora. O livro, com as suas fórmulas, e os números do gráfico são guardados em conjunto como um único passo a anular. **Cancelar** ou **Esc** não altera nada.

A folha nunca abre outro ficheiro nem vai buscar nada à Web. Um livro muito grande não é aberto como folha. Se acrescentar uma linha ou uma coluna acima ou dentro das células que o gráfico lê, o gráfico acompanha-as. Se acrescentar, retirar, mudar o nome ou mover uma folha, ou retirar as células que o gráfico lê, a folha indica-o, e **Concluído** fica à espera de que anule essa ação.

As células que o gráfico lê são marcadas a cor, e uma linha por cima das células indica-as. Para acrescentar uma série a um gráfico criado aqui, preencha a coluna logo à direita da última série, com o nome no topo e um número por baixo. Para acrescentar um ponto, preencha a linha logo abaixo da última. Escolha **Concluído** e o gráfico incorpora-o. Para retirar a última série ou o último ponto, esvazie a sua coluna ou linha. Uma falha, uma coluna ou linha vazia pelo meio, não é incorporada, e uma célula em branco, ou um erro como #DIV/0!, é uma falha no gráfico.

**Selecionar Dados** e **Trocar Linhas e Colunas** continuam disponíveis para um gráfico criado aqui enquanto as suas células estiverem lado a lado desta forma. Estes comandos refazem o livro a partir dos números que o gráfico contém, por isso uma fórmula passa a ser o seu resultado (Anular devolve-a). Se afastar as células, por exemplo colocando uma coluna entre duas séries, **Concluído** indica-o primeiro e permite-lhe voltar atrás. Uma série que tenha ocultado com o filtro do gráfico continua oculta quando edita os dados, e a folha mostra todas as suas células.

## Gráficos guardados por outro programa

Alguns gráficos guardados por outros programas mantêm os seus números num pequeno **livro de cálculo** (um ficheiro de folha de cálculo) guardado dentro do seu ficheiro. Selecione um desses gráficos e clique em **Formatar Gráfico > Editar Dados**. A tabela mostra as células desse livro que o gráfico lê. Altere um número, um nome debaixo de um ponto ou o nome de uma série, e clique em **OK**. A alteração vai para o livro e para o gráfico em conjunto, como um único passo a anular, para que outros programas também mostrem os novos números.

Não pode acrescentar nem remover uma linha ou uma coluna deste tipo de gráfico, e **Dados do Gráfico** e **Trocar Linhas e Colunas** ficam a cinzento, porque o gráfico está ligado a essas células. O mesmo acontece quando o gráfico lê células de outro ficheiro, num bloco que não é uma coluna nem uma linha, ou em células que contêm uma fórmula, uma data ou palavras onde deveria haver um número. O comando fica a cinzento, e a sua indicação diz porquê.

## Alterar o aspeto

Estes comandos estão no separador **Formatar Gráfico**. Cada um é um único passo a anular, e o gráfico mantém as suas cores e o resto do seu aspeto.

- **Alterar Tipo de Gráfico** transforma o gráfico noutro tipo com os mesmos números. Para mudar para um tipo de cotações, as séries do gráfico têm de estar na ordem que esse tipo exige; se não estiverem, indica-lhe a ordem e deixa o gráfico como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** altera as suas palavras.
- A **Legenda** é a chave que indica qual a cor de cada série. Coloque-a à direita, em cima, à esquerda ou em baixo, ou retire-a.
- **Eixos** mostra ou oculta a linha de palavras debaixo do gráfico (as **categorias**) e a linha de números ao lado (os **valores**), e define um título para cada uma. Um gráfico circular não tem eixos.
- **Linhas de Grelha** desenha linhas ténues atravessando o gráfico para ajudar a seguir os números. As linhas **principais** ficam nos números principais do lado, e as linhas **secundárias** ficam entre elas.
- **Estilos do Gráfico** escolhe um de oito estilos gerais.
- **Etiquetas de Dados** escreve cada número na sua coluna, ponto ou fatia.

## O separador Gráfico

Selecione um gráfico e abre-se o separador **Gráfico**, ao lado do separador **Formatar Gráfico**. Tudo o que está nele altera o gráfico num passo que pode anular.

- **Elementos do Gráfico** acrescenta, retira ou posiciona uma parte do gráfico: **Eixos**, **Títulos dos Eixos**, **Título do Gráfico**, **Etiquetas de Dados** (o que mostram, onde ficam e a marca entre elas), **Linhas de Grelha**, **Legenda**, **Barras de Erro** (barras curtas que mostram quanto um número pode estar errado), **Linhas** (linhas de queda, linhas máximo-mínimo e barras ascendentes e descendentes), **Tabela de Dados** (uma grelha com os números debaixo do gráfico, com uma coluna para cada categoria; a sua lista liga e desliga a tabela, e define as linhas entre as linhas, as linhas entre as colunas, o contorno e as chaves da legenda, que mostram a cor de cada série ao lado do seu nome; é oferecida para gráficos de colunas, de linhas e de área) e **Linha de Tendência** (uma linha que mostra para onde se dirigem os números, com a sua equação, se a quiser).
- **Esquemas** define várias partes de uma só vez, como o título, a legenda, as etiquetas e as linhas de grelha.
- **Cores** dá às séries um novo conjunto de cores. **Aspetos** dá ao gráfico inteiro um aspeto, como simples, limpo, escuro ou suave.
- **Trocar Linhas e Colunas** inverte os números: as séries passam a ser as palavras debaixo dos pontos, e essas palavras passam a ser as séries.
- **Dados do Gráfico** lista as séries. Marque as que quer desenhar, altere os seus nomes e mova-as para cima ou para baixo.
- **Editar Dados** abre a tabela de números.
- **Tipo de Gráfico** mostra uma imagem de cada tipo. Escolha um tipo para o gráfico inteiro, ou um tipo para cada série, como colunas com uma linha por cima.
- **Formatar Parte do Gráfico** define o preenchimento e a linha da página do gráfico, da área de traçado (a caixa onde estão as marcas) ou de uma série. Numa linha, define também se é suave e que marca fica em cada ponto.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de traçado e cada série. Escolha uma, e **Formatar Seleção** abre a janela de formatação nessa parte. **Repor para Corresponder ao Estilo** retira o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe atribui. Para a área do gráfico, isso é o seu preenchimento, a sua linha e a cor do texto que um aspeto definiu (o texto claro do aspeto escuro volta a ser a cor de texto do tema). Para a área de traçado, são o seu preenchimento e a sua linha. Para uma série, é a sua cor (a que lhe dá a escolha de Cores ou o estilo do gráfico), o seu contorno, as suas marcas tal como o tipo de gráfico as tem, e as cores dos seus pontos; uma linha suave mantém-se quando o tipo de gráfico é suave. Não altera títulos, legenda, etiquetas, eixos, linhas de grelha nem dados, e não faz nada a uma parte que já corresponda. É um passo de Anular.
- **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem os números mais baixos e mais altos, o tamanho de cada passo, a ordem, onde o outro eixo cruza, o aspeto dos números e as marcas de graduação.

## Os botões ao lado de um gráfico

Três pequenos botões ficam à direita de um gráfico selecionado.

- **Elementos do Gráfico** (o sinal de mais) abre o mesmo menu que **Elementos do Gráfico**.
- **Cores e Estilos do Gráfico** (o pincel) lista os conjuntos de cores e os aspetos.
- **Filtros do Gráfico** (o funil) lista as séries. Desmarque uma série para a deixar de fora da imagem. O ficheiro continua a guardá-la, por isso volta quando a marcar de novo. Um gráfico mantém sempre pelo menos uma série visível.

## Gráficos noutras apresentações

Um gráfico num ficheiro **.pptx** abre-se como um gráfico que pode alterar, quando tem os seus números dentro do gráfico. Se um gráfico lê os seus números de uma folha de cálculo guardada com ele, pode alterar tudo menos os números. Um gráfico com partes que o JeffDeck não altera, como efeitos especiais, é mantido tal como está.

## Guardar, imprimir e PDF

- Um ficheiro **.pptx** mantém o gráfico como gráfico, pelo que se abre como gráfico aqui e noutros programas.
- Um ficheiro **.odp** não tem lugar para um gráfico que se abra aqui como gráfico. O JeffDeck guarda o gráfico como imagem, e a mensagem após a gravação indica-o.
- **PDF** e a impressão desenham o gráfico como linhas, formas e texto real, e não como imagem, pelo que fica nítido em qualquer tamanho.
