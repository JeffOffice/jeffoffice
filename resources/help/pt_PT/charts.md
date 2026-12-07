# Gráficos

<!-- keywords: gráfico, gráficos, diagrama, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico circular, anel, área, dispersão, inserir gráfico, gráfico a partir de ficheiro, trazer um gráfico, dados do gráfico, editar dados, título do gráfico, legenda, etiquetas de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grelha, estilo de gráfico, linha de tendência, barras de erro, cores do gráfico, esquema rápido, formatar elemento do gráfico -->

Um **gráfico** transforma números numa imagem, como colunas, uma linha ou fatias de um círculo. Este tema mostra como colocar um gráfico numa página, como escrever os seus números e como alterar o seu aspeto.

## Colocar um gráfico numa página

1. Vá até à página onde deve ficar o gráfico.
2. Clique em **Inserir > Gráfico** e escolha um tipo: colunas, colunas empilhadas, colunas 100% empilhadas, barras, barras empilhadas, linhas, linhas com marcadores, circular, anel, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, máximo-mínimo-fecho, abertura-máximo-mínimo-fecho, volume-máximo-mínimo-fecho, volume-abertura-máximo-mínimo-fecho, bolhas ou bolhas com efeito 3D.

Um gráfico de **cotações** mostra preços: uma linha para cada categoria, do preço mais alto ao mais baixo, com um pequeno ponto para o fecho; quando há abertura, uma barra entre a abertura e o fecho (clara para uma subida, escura para uma descida). O gráfico é feito a partir das suas colunas exatamente como estão, da esquerda para a direita, e nada verifica se os números correspondem ao seu lugar; por isso, coloque-os nesta ordem: máximo, mínimo e fecho; abertura, máximo, mínimo e fecho; volume, máximo, mínimo e fecho; ou volume, abertura, máximo, mínimo e fecho. Se as colunas estiverem noutra ordem, o gráfico continua a ser desenhado, mas as marcas significam outra coisa (o ponto do fecho fica na terceira coluna de preços, e a caixa vai da primeira coluna de preços à última). Com volume, o volume é lido em colunas no eixo da esquerda e os preços são lidos num segundo eixo, à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice indica quantas são necessárias e não cria gráfico.

Um gráfico de **bolhas** mostra três números para cada ponto: a sua posição horizontal (x), a sua altura (y) e o tamanho da bolha. No JeffCrunch, selecione as células com os valores de x na primeira coluna e, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas a seguir à primeira venham em pares; uma última coluna que sobre é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo vale, deitado, para linhas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e não é criado gráfico. No Write, no Deck e no Pub, **Editar Dados** lista primeiro os números de x e, lado a lado, os números de y de cada série e os seus tamanhos. A maior bolha ocupa cerca de um quarto da altura da área de traçado do gráfico, e cada outra bolha é desenhada de forma a que a sua área, e não a sua largura, seja proporcional ao tamanho. Uma bolha de tamanho 0, sem tamanho ou com um tamanho que não é um número não é desenhada, nem uma de tamanho negativo, a menos que mostre bolhas negativas; uma bolha negativa mostrada é branca, com um contorno preto fino, e tem o tamanho do seu valor sem o sinal de menos. Os eixos são alargados para que nenhuma bolha fique cortada, a menos que os fixe; nesse caso, as bolhas são cortadas na margem da área de traçado. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam a ser círculos planos. Para alterar o modo como as bolhas são desenhadas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala de Tamanho das Bolhas** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho habitual, e as bolhas crescem mais devagar do que o número); **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo; e **O Tamanho é a Área** ou **O Tamanho é a Largura** indica o que é o tamanho. **Trocar Linhas e Colunas** não é oferecido para um gráfico de bolhas, porque os seus números de x, de y e os tamanhos não são do mesmo tipo. Ao mudar um gráfico para bolhas, os seus pontos são colocados pelos números das categorias (ou 1, 2, 3 para palavras) e recebem um só tamanho; ao voltar atrás, os tamanhos são mantidos. Os gráficos de bolhas são desenhados a partir de parte das suas bolhas quando há mais do que uma imagem consegue mostrar, mas as maiores são sempre mantidas.

Um gráfico **empilhado** coloca as séries umas sobre as outras. Um gráfico **100% empilhado** faz com que cada pilha tenha a mesma altura, para que veja as proporções. Um gráfico de **dispersão** coloca cada ponto onde os seus dois números indicam.

O gráfico entra com números de exemplo, no centro da página, e abre-se o separador **Formatar Gráfico**. Um gráfico é um objeto como uma imagem ou uma forma: arraste-o para o mover, arraste uma alça para alterar o tamanho (o gráfico é desenhado de novo para caber, para que as suas palavras mantenham a forma correta) e rode-o com **Rodar** no grupo **Organizar**.

## Trazer um gráfico a partir de um ficheiro

Clique em **Inserir > Gráfico > A partir de Ficheiro** e escolha uma apresentação (.pptx), um documento (.docx) ou um livro de cálculo (.xlsx). Se o ficheiro tiver um só gráfico, este é inserido. Se tiver mais, aparece uma lista que indica onde está cada um (o diapositivo, a folha ou o parágrafo a que pertence); escolha um e clique em **OK**. São listados no máximo os primeiros 200 gráficos, e a lista indica quando há mais.

- O gráfico é inserido no centro da página como um passo a anular.
- Um gráfico de uma apresentação ou de um documento vem com o seu livro de cálculo. Quando a grelha consegue conter os seus números, **Editar Dados** altera as células, tal como em qualquer gráfico que tenha um livro.
- Um gráfico de um livro de cálculo vem com os números que apresenta, e não com as células do livro, e a barra de estado indica-o. Quando a grelha consegue conter esses números, **Editar Dados** altera-os aqui, e nunca o livro.
- O gráfico é uma cópia. Não é mantida nenhuma ligação ao ficheiro, e uma alteração posterior ao ficheiro não chega até ele. Um livro que o gráfico indica por um nome de ficheiro ou por um endereço Web nunca é aberto: o gráfico mantém os números que apresenta, e a barra de estado indica que não conseguiu manter o seu livro.
- Alguns gráficos entram só para leitura: o gráfico é apresentado tal como está, os seus números não podem ser alterados aqui, e a barra de estado indica o motivo (por exemplo, o gráfico tem partes que são mantidas como estão, ou lê células que a grelha não consegue acompanhar). Os comandos para os seus números ficam desativados, e as respetivas descrições dizem o mesmo.
- Um gráfico de um tipo que ainda não pode ser desenhado é listado, mas escolhê-lo não insere nada, e aparece uma mensagem a dizê-lo.

## Escrever os seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Abre-se uma tabela.

- A primeira coluna contém as palavras debaixo dos pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As outras células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para acrescentar, ou em **Remover Última Linha** ou **Remover Última Coluna** para retirar. Clique em **OK**. Se uma célula não for um número, o gráfico não é alterado, e a barra de estado indica em que linha está o problema. Um gráfico pode ter até 200 categorias e 24 séries.

Num gráfico de dispersão, a primeira coluna contém os números que colocam os pontos da esquerda para a direita.

## Gráficos com livro de cálculo: fórmulas permitidas

Um gráfico que tem um livro de cálculo por trás (um criado aqui, ou um que veio com o seu livro) abre esse livro como uma folha quando clica em **Formatar Gráfico > Editar Dados**. Escreva em qualquer célula, use a barra de fórmulas acima das células e use os separadores se o livro tiver mais do que uma folha. Um número que o gráfico lê pode ser uma fórmula, como `=SOMA(B2:B5)`, ou uma referência a uma célula de outra folha do mesmo livro. Clique em **Concluído** e o gráfico mostra o que as células contêm agora. O livro, com as suas fórmulas, e os números do gráfico são guardados em conjunto como um passo a anular. **Cancelar** ou **Esc** não altera nada.

A folha nunca abre outro ficheiro nem obtém nada da Web. Um livro muito grande não é aberto como folha. Se acrescentar uma linha ou coluna acima ou dentro das células que o gráfico lê, o gráfico segue-as. Se acrescentar, retirar, mudar o nome ou mover uma folha, ou retirar as células que o gráfico lê, a folha indica-o, e **Concluído** só fica disponível depois de anular essa alteração.

As células que o gráfico lê são assinaladas com cor, e uma linha por cima delas indica-as. Para acrescentar uma série a um gráfico criado aqui, preencha a coluna logo à direita da última série, com o nome no topo e um número por baixo. Para acrescentar um ponto, preencha a linha logo abaixo da última. Escolha **Concluído** e o gráfico incorpora-o. Para retirar a última série ou ponto, esvazie a sua coluna ou linha. Uma falha, isto é, uma coluna ou linha vazia pelo meio, não é incorporada, e uma célula em branco, ou um erro como #DIV/0!, é uma falha no gráfico.

**Selecionar Dados** e **Trocar Linhas e Colunas** continuam disponíveis para um gráfico criado aqui enquanto as suas células estiverem lado a lado. Estes comandos recriam o livro a partir dos números que o gráfico contém, pelo que uma fórmula passa a ser o seu resultado (Anular repõe-na). Se afastar as células, por exemplo colocando uma coluna entre duas séries, **Concluído** indica-o primeiro e permite-lhe voltar atrás. Uma série que ocultou com o filtro do gráfico continua oculta quando edita os dados, e a folha mostra todas as suas células.

Um gráfico criado aqui também guarda dentro do seu ficheiro um pequeno livro de cálculo (um ficheiro de folha de cálculo), com as mesmas palavras e números, para que outro programa possa abrir os dados do gráfico. As palavras de um gráfico mantêm no máximo 256 carateres, e uma quebra de linha ou outro carácter de controlo passa a espaço. Quando, na folha dos dados de um gráfico, clica em **Concluído** e um nome ou uma palavra que o gráfico lê é mais longo do que isso ou tem uma quebra de linha, uma nota diz-lho e indica que o gráfico o mostrará numa só linha; as células mantêm o que escreveu, e clicar em **Concluído** outra vez continua. Uma série sem nome é designada **Série1**, **Série2**, e assim por diante. Quando o documento já tem o número máximo de livros que mantém, a barra de estado indica que um gráfico não conseguiu manter o seu livro, e o gráfico mantém os seus números dentro de si.

## Alterar o aspeto

Estes comandos estão no separador **Formatar Gráfico**. Cada um é um passo único a anular, e o gráfico mantém as suas cores e o resto do aspeto.

- **Alterar Tipo de Gráfico** transforma o gráfico noutro tipo com os mesmos números. Mudar para um tipo de cotações exige que as séries do gráfico estejam na ordem que esse tipo pede; se não estiverem, indica-lhe a ordem e deixa o gráfico como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** altera as suas palavras.
- **Legenda** é a chave que diz qual a cor de cada série. Coloque-a à direita, em cima, à esquerda ou em baixo, ou retire-a.
- **Eixos** mostra ou oculta a linha de palavras debaixo do gráfico (as **categorias**) e a linha de números ao lado (os **valores**), e define um título para cada uma. Um gráfico circular não tem eixos.
- **Linhas de Grelha** desenha linhas ténues no gráfico para ajudar a seguir os números. As linhas **principais** ficam nos números principais do lado, e as **secundárias** ficam entre elas.
- **Estilos de Gráfico** escolhe um de oito estilos gerais.
- **Etiquetas de Dados** escreve cada número na sua coluna, ponto ou fatia.

## Acrescentar linhas de tendência, barras de erro e cores

Selecione o gráfico. Ao lado dele aparecem três pequenos botões, e os mesmos comandos estão no separador **Formatar Gráfico**.

- **Elementos do Gráfico** (o botão de mais) acrescenta ou retira uma parte do gráfico: o título, as etiquetas, uma tabela dos números e mais. A sua entrada **Linha de Tendência** desenha uma linha que passa pelos pontos e mostra para onde estão a caminhar (linear, exponencial e outros tipos), e pode escrever a equação da linha no gráfico. A sua entrada **Barras de Erro** desenha uma pequena barra em cada ponto, para indicar o quanto o número verdadeiro pode diferir do que é mostrado: uma quantidade fixa, uma percentagem ou uma dispersão dos números.
- **Esquemas** escolhe uma de várias disposições prontas do título, da legenda e das etiquetas.
- **Cores** altera as cores em que as séries são desenhadas. **Estilos** (o botão de pincel) escolhe um aspeto geral.
- **Filtros do Gráfico** (o botão de funil) oculta uma série sem apagar os seus números.
- **Formatar Gráfico** abre uma janela para o aspeto de uma parte: o gráfico inteiro, a área de traçado ou uma série. **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem o intervalo, os passos e o formato numérico de um eixo.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de traçado e cada série. Escolha uma, e **Formatar Seleção** abre a janela de formatação nessa parte. **Repor para Corresponder ao Estilo** retira o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe dá. Para a área do gráfico, isso é o seu preenchimento, a sua linha e a cor do texto que um aspeto definiu (o texto claro do aspeto escuro volta à cor de texto do tema). Para a área de traçado, é o seu preenchimento e a sua linha. Para uma série, é a sua cor (a que a escolha de Cores ou o estilo do gráfico lhe dá), o seu contorno, as suas marcas tal como o tipo de gráfico as tem, e as cores dos seus pontos; uma linha suave mantém-se quando o tipo de gráfico é suave. Não altera os títulos, a legenda, as etiquetas, os eixos, as linhas de grelha nem os dados, e não faz nada a uma parte que já corresponde ao estilo. É um passo a anular.
- **Dados do Gráfico** e **Trocar Linhas e Colunas** alteram quais os números que são séries e quais são categorias.

## Guardar, imprimir e PDF

- Um ficheiro **.jpub** mantém o gráfico como gráfico, para que o possa abrir mais tarde e alterar os seus números.
- Um ficheiro **.pub** não consegue conter um gráfico que outros programas abrem como gráfico. O JeffPub guarda o gráfico como uma imagem dele, e indica quantos gráficos guardou dessa forma. Mantenha uma cópia **.jpub** se quiser alterar os números mais tarde.
- **PDF** e a impressão desenham o gráfico como linhas, formas e texto real, e não como imagem, para que fique nítido a qualquer tamanho.
