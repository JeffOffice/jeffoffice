# Gráficos
<!-- keywords: gráfico, gráficos, diagrama, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico de pizza, gráfico de rosca, área, dispersão, inserir gráfico, gráfico de arquivo, trazer um gráfico, dados do gráfico, editar dados, título do gráfico, legenda, rótulos de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grade, estilo do gráfico, linha de tendência, barras de erro, cores do gráfico, layout rápido, formatar parte do gráfico -->

Um **gráfico** transforma números em uma imagem, como colunas, uma linha ou fatias de uma pizza. Este tópico mostra como colocar um gráfico em uma página, como digitar os seus números e como mudar a sua aparência.

## Colocar um gráfico em uma página

1. Vá até a página onde o gráfico deve ficar.
2. Clique em **Inserir > Gráfico** e escolha um tipo: coluna, colunas empilhadas, colunas 100% empilhadas, barra, barras empilhadas, linha, linha com marcadores, pizza, rosca, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, alta-baixa-fechamento, abertura-alta-baixa-fechamento, volume-alta-baixa-fechamento, volume-abertura-alta-baixa-fechamento, bolhas ou bolhas com efeito 3D.

Um gráfico de **ações** mostra preços: uma linha para cada categoria, do preço mais alto ao mais baixo, com um pequeno ponto para o fechamento ou, quando há abertura, uma barra entre a abertura e o fechamento (clara para alta, escura para queda). O gráfico é feito com as suas colunas exatamente como estão, da esquerda para a direita, e nada verifica se os números combinam com a sua posição; por isso, coloque-os nesta ordem: alta, baixa e fechamento; abertura, alta, baixa e fechamento; volume, alta, baixa e fechamento; ou volume, abertura, alta, baixa e fechamento. Se as colunas estiverem em outra ordem, o gráfico ainda é desenhado, mas as marcas têm outro significado (o ponto do fechamento vai para a terceira coluna de preços, e a caixa vai da primeira coluna de preços até a última). Com volume, o volume é lido em colunas no eixo da esquerda, e os preços são lidos em um segundo eixo, à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice informa quantas são necessárias e não cria o gráfico.

Um gráfico de **bolhas** mostra três números para cada ponto: a sua posição horizontal (x), a sua altura (y) e o tamanho da sua bolha. No JeffCrunch, selecione as células com os valores de x na primeira coluna e, em seguida, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas após a primeira venham em pares; uma última coluna sobrando é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo, girado, vale para linhas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e nenhum gráfico é criado. No JeffWrite, no JeffDeck e no JeffPub, **Editar Dados** lista primeiro os números de x e, lado a lado, os números de y de cada série e os seus tamanhos. A maior bolha ocupa cerca de um quarto da altura da área de plotagem do gráfico, e cada uma das outras é desenhada de modo que a sua área, e não a sua largura, seja proporcional ao seu tamanho. Uma bolha de tamanho 0, sem tamanho ou com um tamanho que não é número não é desenhada, e uma bolha negativa também não, a menos que você mostre bolhas negativas; uma bolha negativa mostrada é branca, com um contorno preto fino, e tem o tamanho do seu valor sem o sinal de menos. Os eixos são feitos largos o bastante para que nenhuma bolha fique cortada, a menos que você os fixe; nesse caso, as bolhas são cortadas na borda da área de plotagem. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam sendo círculos planos. Para mudar como as bolhas são desenhadas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala do Tamanho das Bolhas** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho usual, e as bolhas crescem mais devagar que o número); **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo; e **Tamanho É a Área** ou **Tamanho É a Largura** define o que o tamanho representa. **Trocar Linhas e Colunas** não é oferecido para um gráfico de bolhas, porque os seus números de x, de y e os tamanhos não são do mesmo tipo. Ao mudar um gráfico para bolhas, os seus pontos são posicionados pelos números das categorias (ou 1, 2, 3, se forem palavras) e recebem um único tamanho; ao voltar, os tamanhos são mantidos. Gráficos de bolhas são desenhados a partir de parte das bolhas quando há mais do que uma imagem consegue mostrar, e as maiores são sempre mantidas.

Um gráfico **empilhado** coloca as séries umas sobre as outras. Um gráfico **100% empilhado** faz com que cada pilha tenha a mesma altura, para que você veja as proporções. Um gráfico de **dispersão** coloca cada ponto onde os seus dois números indicarem.

O gráfico aparece com números de exemplo, no meio da página, e a guia **Formatar Gráfico** é aberta. Um gráfico é um objeto, como uma imagem ou uma forma: arraste-o para movê-lo, arraste uma alça para mudar o seu tamanho (o gráfico é desenhado de novo para caber, e as suas palavras continuam com a forma certa) e gire-o com **Girar**, no grupo **Organizar**.

## Trazer um gráfico de um arquivo

Clique em **Inserir > Gráfico > De Arquivo** e escolha uma apresentação (.pptx), um documento (.docx) ou uma pasta de trabalho (.xlsx). Se o arquivo tiver um gráfico, ele é inserido. Se tiver mais, uma lista mostra onde cada um está (o slide, a planilha ou o parágrafo em que ele aparece); escolha um e clique em **OK**. No máximo os primeiros 200 gráficos são listados, e a lista informa quando há mais.

- O gráfico é inserido no meio da página como uma única etapa a desfazer.
- Um gráfico de uma apresentação ou de um documento vem com a sua pasta de trabalho. Quando a grade pode conter os seus números, **Editar Dados** altera as células, como em qualquer gráfico que tenha uma pasta de trabalho.
- Um gráfico de uma pasta de trabalho vem com os números que ele mostra, e não com as células da pasta de trabalho; a barra de status informa isso. Quando a grade pode conter esses números, **Editar Dados** os altera aqui, e nunca na pasta de trabalho.
- O gráfico é uma cópia. Nenhum vínculo com o arquivo é mantido, e uma alteração posterior no arquivo não chega até ele. Uma pasta de trabalho que o gráfico cita por nome de arquivo ou endereço da web nunca é aberta: o gráfico mantém os números que mostra, e a barra de status informa que não pôde manter a sua pasta de trabalho.
- Alguns gráficos são inseridos somente para leitura: o gráfico é exibido como está, os seus números não podem ser alterados aqui, e a barra de status informa o motivo (por exemplo, o gráfico tem partes que são mantidas como estão, ou lê células que a grade não consegue acompanhar). Os comandos para os seus números ficam desativados, e as suas dicas dizem o mesmo.
- Um gráfico de um tipo que ainda não pode ser desenhado aparece na lista, mas escolhê-lo não insere nada, e uma mensagem informa isso.

## Digitar os seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Uma tabela é aberta.

- A primeira coluna contém as palavras abaixo dos pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As outras células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para acrescentar mais, ou em **Remover Última Linha** ou **Remover Última Coluna** para tirar. Clique em **OK**. Se uma célula não for um número, o gráfico não é alterado, e a barra de status informa em qual linha está o problema. Um gráfico pode ter até 200 categorias e 24 séries.

Em um gráfico de dispersão, a primeira coluna contém os números que posicionam os pontos da esquerda para a direita.

Um gráfico criado aqui também mantém dentro do seu arquivo uma pequena pasta de trabalho (um arquivo de planilha), com as mesmas palavras e os mesmos números, para que outro programa possa abrir os dados do gráfico. As palavras de um gráfico têm no máximo 256 caracteres, e uma quebra de linha ou outro caractere de controle se torna um espaço. Uma série sem nome recebe o nome **Série1**, **Série2** e assim por diante. Quando o documento já tem o número máximo de pastas de trabalho que pode manter, a barra de status informa que um gráfico não pôde manter a sua pasta de trabalho, e o gráfico mantém os seus números dentro de si.

## Mudar a aparência

Estes comandos ficam na guia **Formatar Gráfico**. Cada um é uma única etapa a desfazer, e o gráfico mantém as suas cores e o restante da aparência.

- **Alterar Tipo de Gráfico** transforma o gráfico em outro tipo com os mesmos números. Para mudar para um tipo de ações, as séries do gráfico precisam estar na ordem que o tipo exige; se não estiverem, o programa informa a ordem e deixa o gráfico como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** altera as suas palavras.
- **Legenda** é a chave que indica qual cor corresponde a qual série. Coloque-a à direita, no alto, à esquerda ou embaixo, ou retire-a.
- **Eixos** mostra ou oculta a linha de palavras abaixo do gráfico (as **categorias**) e a linha de números ao seu lado (os **valores**), e define um título para cada uma. Um gráfico de pizza não tem eixos.
- **Linhas de Grade** desenha linhas discretas pelo gráfico para ajudar a acompanhar os números. As linhas **principais** ficam nos números principais do lado, e as linhas **secundárias** ficam entre elas.
- **Estilos de Gráfico** escolhe um entre oito estilos gerais.
- **Rótulos de Dados** escreve cada número sobre a sua coluna, o seu ponto ou a sua fatia.

## Acrescentar linhas de tendência, barras de erro e cores

Selecione o gráfico. Três pequenos botões ficam ao lado dele, e os mesmos comandos estão na guia **Formatar Gráfico**.

- **Elementos do Gráfico** (o botão de mais) acrescenta ou retira uma parte do gráfico: o título, os rótulos, uma tabela com os números e outros. A sua entrada **Linha de Tendência** desenha uma linha pelos pontos que mostra para onde eles estão indo (linear, exponencial e outros tipos), e pode escrever a equação da linha no gráfico. Sua entrada **Barras de Erro** desenha uma pequena barra em cada ponto indicando o quanto o número verdadeiro pode diferir do número mostrado: um valor fixo, uma porcentagem ou a dispersão dos números.
- **Layouts** escolhe um entre vários posicionamentos prontos do título, da legenda e dos rótulos.
- **Cores** altera as cores em que as séries são desenhadas. **Aparência** (o botão de pincel) escolhe uma aparência geral.
- **Filtros do Gráfico** (o botão de funil) oculta uma série sem apagar os seus números.
- **Formatar Gráfico** abre uma janela para a aparência de uma parte: o gráfico inteiro, a área de plotagem ou uma série. **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem o intervalo, os passos e o formato numérico de um eixo.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de plotagem e cada série. Escolha uma, e **Formatar Seleção** abre a janela de formatação nessa parte. **Redefinir para Corresponder ao Estilo** remove o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe atribui. Para a área do gráfico, isso significa o seu preenchimento, a sua linha e a cor do texto definida por uma aparência (o texto claro da aparência escura volta a ser a cor de texto do tema). Para a área de plotagem, são o seu preenchimento e a sua linha. Para uma série, é a sua cor (a que a escolha Cores ou o estilo do gráfico lhe atribui), o seu contorno, os seus marcadores como o tipo de gráfico os tem, e as cores dos seus pontos; uma linha suavizada permanece quando o tipo de gráfico é suavizado. Não altera títulos, legenda, rótulos, eixos, linhas de grade nem os dados, e não faz nada em uma parte que já corresponde ao estilo. É uma etapa a desfazer.
- **Dados do Gráfico** e **Trocar Linhas e Colunas** alteram quais números são as séries e quais são as categorias.

Cada um desses comandos é uma única etapa a desfazer.

## Salvar, imprimir e PDF

- Um arquivo **.jpub** mantém o gráfico como gráfico, para que você possa abri-lo depois e alterar os seus números.
- Um arquivo **.pub** não pode conter um gráfico que outros programas abram como gráfico. O JeffPub salva o gráfico como uma imagem dele e informa quantos gráficos foram salvos dessa forma. Mantenha uma cópia em **.jpub** se quiser alterar os números depois.
- O **PDF** e a impressão desenham o gráfico como linhas, formas e texto real, e não como uma imagem, por isso ele continua nítido em qualquer tamanho.
