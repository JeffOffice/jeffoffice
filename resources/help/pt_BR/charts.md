# Gráficos
<!-- keywords: gráfico, gráficos, diagrama, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico de pizza, gráfico de rosca, área, dispersão, inserir gráfico, gráfico de arquivo, trazer um gráfico, dados do gráfico, editar dados, título do gráfico, legenda, rótulos de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grade, estilo de gráfico, linha de tendência, barras de erro, cores do gráfico, layout rápido, formatar parte do gráfico, pizza, rosca, bolhas, cotação, ações, pasta de trabalho -->

Um **gráfico** transforma números em uma imagem, como colunas, uma linha ou fatias de uma pizza. Este tópico mostra como colocar um gráfico em uma página, como digitar os seus números e como mudar a sua aparência.

## Colocar um gráfico em uma página

1. Vá até a página onde o gráfico deve ficar.
2. Clique em **Inserir > Gráfico** e escolha um tipo: coluna, colunas empilhadas, colunas 100% empilhadas, barra, barras empilhadas, linha, linha com marcadores, pizza, rosca, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, alta-baixa-fechamento, abertura-alta-baixa-fechamento, volume-alta-baixa-fechamento, volume-abertura-alta-baixa-fechamento, bolhas ou bolhas com efeito 3D.

Um gráfico de **ações** mostra preços: uma linha para cada categoria, do preço mais alto ao mais baixo, com um pequeno ponto para o fechamento ou, quando há abertura, uma barra entre a abertura e o fechamento (clara para alta, escura para baixa). O gráfico é feito com as suas colunas exatamente como estão, da esquerda para a direita, e nada verifica se os números combinam com a sua posição; por isso, coloque-os nesta ordem: alta, baixa e fechamento; abertura, alta, baixa e fechamento; volume, alta, baixa e fechamento; ou volume, abertura, alta, baixa e fechamento. Se as colunas estiverem em outra ordem, o gráfico ainda é desenhado, mas as marcas significam outra coisa (o ponto do fechamento vai para a terceira coluna de preço, e a caixa vai da primeira coluna de preço até a última). Com volume, o volume é lido em colunas no eixo da esquerda, e os preços são lidos em um segundo eixo, à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice informa quantas são necessárias e não cria o gráfico.

Um gráfico de **bolhas** mostra três números para cada ponto: a distância horizontal (x), a altura (y) e o tamanho da bolha (tamanho). No JeffCrunch, selecione as células com os valores de x na primeira coluna e, em seguida, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas depois da primeira venham em pares. Uma última coluna sobrando é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo vale, deitado, para linhas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e nenhum gráfico é criado. No Write, no Deck e no Pub, **Editar Dados** lista primeiro os números de x e depois, lado a lado, os números de y de cada série e os seus tamanhos. A maior bolha ocupa cerca de um quarto da altura da área de plotagem do gráfico, e cada uma das outras é desenhada de modo que a sua área, e não a sua largura, seja proporcional ao seu tamanho. Uma bolha de tamanho 0, sem tamanho ou com tamanho que não seja um número não é desenhada, e o mesmo vale para uma bolha negativa, a menos que você mostre bolhas negativas; uma bolha negativa mostrada é branca, com contorno preto fino, e tem o tamanho do seu valor sem o sinal de menos. Os eixos são ampliados o bastante para que nenhuma bolha fique cortada, a menos que você os fixe; nesse caso, as bolhas são cortadas na borda da área de plotagem. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam sendo círculos planos. Para mudar a forma como as bolhas são desenhadas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala de Tamanho da Bolha** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho usual, e as bolhas crescem mais devagar do que o número); **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo; e **Tamanho É a Área** ou **Tamanho É a Largura** define o que o tamanho representa. **Trocar Linhas e Colunas** não é oferecido para um gráfico de bolhas, porque seus números de x, de y e os tamanhos não são do mesmo tipo. Ao mudar um gráfico para bolhas, os pontos são posicionados pelos números de suas categorias (ou 1, 2, 3, para palavras) e recebem um só tamanho; ao voltar, os tamanhos são mantidos. Gráficos de bolhas com mais pontos do que uma imagem comporta são desenhados com parte das bolhas, e as maiores são sempre mantidas.

Um gráfico **empilhado** coloca as séries umas sobre as outras. Um gráfico **100% empilhado** faz cada pilha ter a mesma altura, para que você veja as proporções. Um gráfico de **dispersão** coloca cada ponto onde os seus dois números indicam.

O gráfico aparece com números de exemplo, no centro da página, e a guia **Formatar Gráfico** é aberta. Um gráfico é um objeto como uma imagem ou uma forma: arraste-o para movê-lo, arraste uma alça para mudar o seu tamanho (o gráfico é desenhado novamente para caber, de modo que as suas palavras mantenham a forma correta) e gire-o com **Girar**, no grupo **Organizar**.

## Trazer um gráfico de um arquivo

Clique em **Inserir > Gráfico > De Arquivo** e escolha uma apresentação (.pptx), um documento (.docx) ou uma pasta de trabalho (.xlsx). Se o arquivo tiver um só gráfico, ele é inserido. Se tiver mais, uma lista mostra onde cada um está (o slide, a planilha ou o parágrafo em que aparece); escolha um e clique em **OK**. No máximo os primeiros 200 gráficos são listados, e a lista informa quando há mais.

- O gráfico é inserido no centro da página como uma única etapa a desfazer.
- Um gráfico de uma apresentação ou de um documento vem com a sua pasta de trabalho. Quando a grade consegue conter os seus números, **Editar Dados** altera as células, como em qualquer gráfico que tenha uma pasta de trabalho.
- Um gráfico de uma pasta de trabalho vem com os números que ele mostra, não com as células da pasta de trabalho, e a barra de status informa isso. Quando a grade consegue conter esses números, **Editar Dados** os altera aqui, e nunca na pasta de trabalho.
- O gráfico é uma cópia. Nenhum vínculo com o arquivo é mantido, e uma alteração posterior no arquivo não chega até ele. Uma pasta de trabalho que o gráfico indica por nome de arquivo ou endereço da web nunca é aberta: o gráfico mantém os números que mostra, e a barra de status informa que não foi possível manter sua pasta de trabalho.
- Alguns gráficos são inseridos somente para leitura: o gráfico é mostrado como está, os seus números não podem ser alterados aqui, e a barra de status informa o motivo (por exemplo, o gráfico tem partes que são mantidas como estão, ou lê células que a grade não consegue acompanhar). Os comandos para os seus números ficam desativados, e as dicas deles dizem o mesmo.
- Um gráfico de um tipo que ainda não pode ser desenhado aparece na lista, mas escolhê-lo não insere nada, e uma mensagem informa isso.

## Digitar os seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Uma tabela é aberta.

- A primeira coluna contém as palavras abaixo dos pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As outras células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para incluir mais, ou em **Remover Última Linha** ou **Remover Última Coluna** para tirar. Clique em **OK**. Se uma célula não for um número, o gráfico não é alterado, e a barra de status informa em qual linha está o problema. Um gráfico pode ter até 200 categorias e 24 séries.

Em um gráfico de dispersão, a primeira coluna contém os números que posicionam os pontos da esquerda para a direita.

## Gráficos com pasta de trabalho: fórmulas permitidas

Um gráfico que tem uma pasta de trabalho por trás dele (um criado aqui ou um que veio com a sua pasta de trabalho) abre essa pasta de trabalho como uma planilha quando você clica em **Formatar Gráfico > Editar Dados**. Digite em qualquer célula, use a barra de fórmulas acima das células e use as guias se a pasta de trabalho tiver mais de uma planilha. Um número lido pelo gráfico pode ser uma fórmula, como `=SOMA(B2:B5)`, ou uma referência a uma célula de outra planilha da mesma pasta de trabalho. Clique em **Concluído** e o gráfico mostra o que as células contêm agora. A pasta de trabalho, com as suas fórmulas, e os números do gráfico são gravados juntos como uma única etapa a desfazer. **Cancelar** ou **Esc** não altera nada.

A planilha nunca abre outro arquivo nem busca nada na web. Uma pasta de trabalho muito grande não é aberta como planilha. Se você adicionar uma linha ou coluna acima das células que o gráfico lê ou dentro delas, o gráfico acompanha essas células. Se você adicionar, remover, renomear ou mover uma planilha, ou remover as células que o gráfico lê, a planilha informa isso, e **Concluído** fica indisponível até que você desfaça a alteração.

As células que o gráfico lê são marcadas com cor, e uma linha sobre as células as identifica. Para adicionar uma série a um gráfico criado aqui, preencha a coluna logo à direita da última série, com o seu nome no topo e um número abaixo. Para adicionar um ponto, preencha a linha logo abaixo do último. Escolha **Concluído** e o gráfico incorpora a alteração. Para remover a última série ou o último ponto, esvazie a sua coluna ou linha. Um vazio, uma coluna ou linha vazia no meio, não é incorporado, e uma célula em branco, ou um erro como #DIV/0!, é uma lacuna no gráfico.

**Selecionar Dados** e **Trocar Linhas e Colunas** continuam disponíveis para um gráfico criado aqui enquanto as suas células estiverem lado a lado dessa forma. Eles refazem a pasta de trabalho a partir dos números que o gráfico contém, de modo que uma fórmula passa a ser o seu resultado (Desfazer a devolve). Se você separar as células, por exemplo colocando uma coluna entre duas séries, **Concluído** avisa primeiro e permite voltar. Uma série que você ocultou com o filtro do gráfico continua oculta ao editar os dados, e a planilha mostra todas as suas células.

Um gráfico criado aqui também mantém uma pequena pasta de trabalho (um arquivo de planilha) dentro do seu arquivo, com as mesmas palavras e números, para que outro programa possa abrir os dados do gráfico. As palavras de um gráfico têm no máximo 256 caracteres, e uma quebra de linha ou outro caractere de controle vira um espaço. Quando você escolhe **Concluído** na planilha dos dados de um gráfico e um nome ou uma palavra que o gráfico lê é mais longo que isso ou tem uma quebra de linha, uma nota informa e diz que o gráfico vai mostrá-lo em uma só linha; as células mantêm o que você digitou, e escolher **Concluído** de novo segue em frente. Uma série sem nome recebe o nome **Série1**, **Série2** e assim por diante. Quando o documento já tem o número máximo de pastas de trabalho que ele mantém, a barra de status informa que um gráfico não pôde manter a sua pasta de trabalho, e o gráfico mantém os seus números dentro de si.

## Mudar a aparência

Estes comandos estão na guia **Formatar Gráfico**. Cada um é uma única etapa a desfazer, e o gráfico mantém as suas cores e o restante da sua aparência.

- **Alterar Tipo de Gráfico** transforma o gráfico em outro tipo com os mesmos números. Mudar para um tipo de ações exige que as séries do gráfico estejam na ordem que esse tipo pede; se não estiverem, o programa informa a ordem e deixa o gráfico como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** altera o seu texto.
- **Legenda** é a chave que indica qual cor corresponde a cada série. Coloque-a à direita, no topo, à esquerda ou embaixo, ou remova-a.
- **Eixos** mostra ou oculta a linha de palavras sob o gráfico (as **categorias**) e a linha de números ao lado (os **valores**), e define um título para cada uma. Um gráfico de pizza não tem eixos.
- **Linhas de Grade** desenha linhas discretas pelo gráfico para ajudar a acompanhar os números. As linhas **principais** ficam nos números principais do lado, e as **secundárias** ficam entre elas.
- **Estilos de Gráfico** escolhe um entre oito estilos gerais.
- **Rótulos de Dados** escreve cada número sobre a sua coluna, ponto ou fatia.

## Adicionar linhas de tendência, barras de erro e cores

Selecione o gráfico. Três pequenos botões ficam ao seu lado, e os mesmos comandos estão na guia **Formatar Gráfico**.

- **Elementos do Gráfico** (o botão de mais) adiciona ou remove uma parte do gráfico: o título, os rótulos, uma tabela com os números e outras. Sua entrada **Linha de Tendência** desenha uma linha que passa pelos pontos e mostra para onde eles estão indo (linear, exponencial e outros tipos), e pode escrever a equação da linha no gráfico. Sua entrada **Barras de Erro** desenha uma pequena barra em cada ponto, indicando quanto o número verdadeiro pode diferir do mostrado: uma quantidade fixa, uma porcentagem ou a dispersão dos números.
- **Layouts** escolhe um entre vários posicionamentos prontos do título, da legenda e dos rótulos.
- **Cores** altera as cores em que as séries são desenhadas. **Estilos** (o botão de pincel) escolhe uma aparência geral.
- **Filtros do Gráfico** (o botão de funil) oculta uma série sem apagar os seus números.
- **Formatar Gráfico** abre uma janela para a aparência de uma parte: o gráfico inteiro, a área de plotagem ou uma série. **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem o intervalo, os passos e o formato numérico de um eixo.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de plotagem e cada série. Escolha uma, e **Formatar Seleção** abre a janela de formatação nessa parte. **Redefinir para Corresponder ao Estilo** remove o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe atribui. Para a área do gráfico, isso significa o preenchimento, a linha e a cor do texto definidos por uma aparência (o texto claro da aparência escura volta à cor de texto do tema). Para a área de plotagem, são o preenchimento e a linha. Para uma série, são a sua cor (a que a escolha de Cores ou o estilo do gráfico lhe atribui), o seu contorno, as suas marcas como o tipo de gráfico as tem, e as cores de seus pontos; uma linha suavizada continua suavizada quando o tipo de gráfico é suavizado. Não altera títulos, a legenda, rótulos, eixos, linhas de grade ou os dados, e não faz nada em uma parte que já corresponde ao estilo. É uma etapa de Desfazer.
- **Dados do Gráfico** e **Trocar Linhas e Colunas** mudam quais números são as séries e quais são as categorias.

Cada um destes comandos é uma única etapa a desfazer.

## Salvar, imprimir e PDF

- Um arquivo **.jpub** mantém o gráfico como gráfico, para que você possa abri-lo mais tarde e alterar os seus números.
- Um arquivo **.pub** não pode conter um gráfico que outros programas abram como gráfico. O JeffPub salva o gráfico como uma imagem dele e informa quantos gráficos foram salvos dessa forma. Guarde uma cópia em **.jpub** se quiser alterar os números depois.
- O **PDF** e a impressão desenham o gráfico como linhas, formas e texto real, não como imagem, de modo que ele continua nítido em qualquer tamanho.
