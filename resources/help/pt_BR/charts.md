# Gráficos
<!-- keywords: gráfico, gráficos, diagrama, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico de pizza, gráfico de rosca, área, dispersão, inserir gráfico, gráfico de arquivo, trazer um gráfico, dados do gráfico, editar dados, título do gráfico, legenda, rótulos de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grade, estilo do gráfico, linha de tendência, barras de erro, cores do gráfico, layout rápido, formatar parte do gráfico -->

Um **gráfico** transforma números em uma imagem, como colunas, uma linha ou fatias de uma pizza. Este tópico mostra como colocar um gráfico em uma página, como digitar os seus números e como mudar a sua aparência.

## Colocar um gráfico em uma página

1. Vá até a página onde o gráfico deve ficar.
2. Clique em **Inserir > Gráfico** e escolha um tipo: coluna, coluna empilhada, coluna 100% empilhada, barra, barra empilhada, linha, linha com marcadores, pizza, rosca, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, alta-baixa-fechamento, abertura-alta-baixa-fechamento, volume-alta-baixa-fechamento, volume-abertura-alta-baixa-fechamento, bolha ou bolha com efeito 3D.

Um gráfico de **ações** mostra preços: uma linha para cada categoria, do preço mais alto ao mais baixo, com um pequeno ponto para o fechamento e, quando há abertura, uma barra entre a abertura e o fechamento (clara para alta, escura para baixa). O gráfico é feito com as suas colunas exatamente como estão, da esquerda para a direita, e nada verifica se os números combinam com a sua posição; por isso, coloque-os nesta ordem: máxima, mínima e fechamento; abertura, máxima, mínima e fechamento; volume, máxima, mínima e fechamento; ou volume, abertura, máxima, mínima e fechamento. Se as colunas estiverem em outra ordem, o gráfico ainda será desenhado, mas as marcas terão outro significado (o ponto de fechamento vai para a terceira coluna de preço, e a caixa vai da primeira à última coluna de preço). Com volume, o volume é lido em colunas no eixo da esquerda, e os preços são lidos em um segundo eixo, à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice informa quantas são necessárias e não cria o gráfico.

Um gráfico de **bolhas** mostra três números para cada ponto: a sua posição horizontal (x), a sua altura (y) e o tamanho da sua bolha (tamanho). No JeffCrunch, selecione as células com os valores de x na primeira coluna e, em seguida, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas depois da primeira fiquem em pares; uma última coluna sobrando é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo vale, deitado, para linhas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e nenhum gráfico é criado. No Write, no Deck e no Pub, **Editar Dados** lista primeiro os números de x e depois, lado a lado, os valores de y de cada série e os seus tamanhos. A maior bolha ocupa cerca de um quarto da altura da área de plotagem do gráfico, e cada outra bolha é desenhada de modo que a sua área, e não a sua largura, seja proporcional ao seu tamanho. Uma bolha de tamanho 0, sem tamanho ou com um tamanho que não é um número não é desenhada; também não é desenhada uma bolha negativa, a menos que você mostre bolhas negativas. Uma bolha negativa exibida é branca, com um contorno preto fino, e tem o tamanho que teria sem o sinal de menos. Os eixos são feitos largos o bastante para que nenhuma bolha seja cortada, a menos que você os fixe; nesse caso, as bolhas são cortadas na borda da área de plotagem. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam sendo círculos planos. Para mudar como as bolhas são desenhadas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala de Tamanho da Bolha** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho usual, e as bolhas crescem mais devagar do que o número); **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo; e **Tamanho É a Área** ou **Tamanho É a Largura** define o que o tamanho representa. **Alternar Linhas e Colunas** não é oferecido para um gráfico de bolhas, porque os números de x, os de y e os tamanhos não são do mesmo tipo. Ao mudar um gráfico para bolhas, os seus pontos são posicionados pelos números das categorias (ou 1, 2, 3 para palavras) e recebem um único tamanho; ao voltar, os tamanhos são mantidos. Gráficos de bolhas são desenhados com parte das bolhas quando há mais do que uma imagem consegue mostrar, e as maiores são sempre mantidas.

Um gráfico **empilhado** coloca as séries umas sobre as outras. Um gráfico **100% empilhado** faz cada pilha ter a mesma altura, para que você veja as proporções. Um gráfico de **dispersão** coloca cada ponto onde os seus dois números indicam.

O gráfico é inserido com números de exemplo, no centro da página, e a guia **Formatar Gráfico** é aberta. Um gráfico é um objeto como uma imagem ou uma forma: arraste-o para movê-lo, arraste uma alça para mudar o seu tamanho (o gráfico é desenhado novamente para caber, de modo que as suas palavras mantêm a forma correta) e gire-o com **Girar**, no grupo **Organizar**.

## Trazer um gráfico de um arquivo

Clique em **Inserir > Gráfico > De Arquivo** e escolha uma apresentação (.pptx), um documento (.docx) ou uma pasta de trabalho (.xlsx). Se o arquivo tiver um gráfico, ele é inserido. Se tiver mais, uma lista mostra onde está cada um (o slide, a planilha ou o parágrafo que o antecede); escolha um e clique em **OK**. No máximo os primeiros 200 gráficos são listados, e a lista informa quando há mais.

- O gráfico é inserido no centro da página como uma única etapa para desfazer.
- Um gráfico de uma apresentação ou de um documento vem com a sua pasta de trabalho. Quando a grade consegue conter os seus números, **Editar Dados** altera as células, como em qualquer gráfico que tenha uma pasta de trabalho.
- Um gráfico de uma pasta de trabalho vem com os números que ele exibe, não com as células da pasta de trabalho, e a barra de status informa isso. Quando a grade consegue conter esses números, **Editar Dados** os altera aqui, e nunca na pasta de trabalho.
- O gráfico é uma cópia. Nenhum vínculo com o arquivo é mantido, e uma alteração posterior no arquivo não chega até ele. Uma pasta de trabalho que o gráfico referencia por nome de arquivo ou endereço da web nunca é aberta: o gráfico mantém os números que exibe, e a barra de status informa que não foi possível manter a pasta de trabalho.
- Alguns gráficos entram somente para leitura: o gráfico é mostrado como está, os seus números não podem ser alterados aqui, e a barra de status informa o motivo (por exemplo, o gráfico tem partes que são mantidas como estão, ou lê células que a grade não consegue acompanhar). Os comandos para os seus números ficam esmaecidos, e as suas dicas dizem o mesmo.
- Um gráfico de um tipo que ainda não pode ser desenhado é listado, mas escolhê-lo não insere nada, e uma mensagem informa isso.

## Digitar os seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Uma tabela é aberta.

- A primeira coluna contém as palavras sob os pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As outras células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para incluir mais, ou em **Remover Última Linha** ou **Remover Última Coluna** para tirar. Clique em **OK**. Se uma célula não for um número, o gráfico não é alterado, e a barra de status informa em qual linha está o problema. Um gráfico pode ter até 200 categorias e 24 séries.

Em um gráfico de dispersão, a primeira coluna contém os números que posicionam os pontos da esquerda para a direita.

## Gráficos com pasta de trabalho: fórmulas permitidas

Um gráfico que tenha uma pasta de trabalho por trás (criada aqui ou que veio com a sua pasta de trabalho) abre essa pasta de trabalho como uma planilha quando você clica em **Formatar Gráfico > Editar Dados**. Digite em qualquer célula, use a barra de fórmulas acima das células e use as guias se a pasta de trabalho tiver mais de uma planilha. Um número que o gráfico lê pode ser uma fórmula, como `=SOMA(B2:B5)`, ou uma referência a uma célula de outra planilha da mesma pasta de trabalho. Clique em **Concluir** e o gráfico mostra o que as células contêm agora. A pasta de trabalho, com as suas fórmulas, e os números do gráfico são gravados juntos, como uma única etapa para desfazer. **Cancelar** ou **Esc** não altera nada.

A planilha nunca abre outro arquivo nem busca nada na web. Uma pasta de trabalho muito grande não é aberta como planilha. Se você adicionar uma linha ou coluna acima ou dentro das células que o gráfico lê, o gráfico acompanha essas células. Se você adicionar, remover, renomear ou mover uma planilha, ou remover as células que o gráfico lê, a planilha informa isso, e **Concluir** espera até que você desfaça a ação.

As células que o gráfico lê são marcadas com cor, e uma linha sobre as células as identifica. Para adicionar uma série a um gráfico criado aqui, preencha a coluna logo à direita da última série, com o nome em cima e um número embaixo. Para adicionar um ponto, preencha a linha logo abaixo da última. Escolha **Concluir** e o gráfico incorpora a alteração. Para remover a última série ou o último ponto, esvazie a sua coluna ou linha. Um espaço, ou seja, uma coluna ou linha vazia no meio, não é incorporado, e uma célula em branco, ou um erro como #DIV/0!, aparece como uma lacuna no gráfico.

**Selecionar Dados** e **Alternar Linhas e Colunas** continuam disponíveis para um gráfico criado aqui enquanto as suas células estiverem lado a lado dessa forma. Eles refazem a pasta de trabalho a partir dos números que o gráfico contém, de modo que uma fórmula se torna o seu resultado (Desfazer a devolve). Se você separar as células, por exemplo colocando uma coluna entre duas séries, **Concluir** avisa antes e permite que você volte. Uma série que você ocultou com o filtro do gráfico continua oculta ao editar os dados, e a planilha mostra todas as suas células.

Um gráfico criado aqui também mantém uma pequena pasta de trabalho (um arquivo de planilha) dentro do seu arquivo, com as mesmas palavras e números, para que outro programa possa abrir os dados do gráfico. As palavras de um gráfico têm no máximo 256 caracteres, e uma quebra de linha ou outro caractere de controle vira um espaço. Uma série sem nome recebe o nome **Série1**, **Série2** e assim por diante. Quando o documento já contém o número máximo de pastas de trabalho que ele mantém, a barra de status informa que não foi possível manter a pasta de trabalho do gráfico, e o gráfico mantém os seus números dentro de si mesmo.

## Mudar a aparência

Estes comandos estão na guia **Formatar Gráfico**. Cada um é uma única etapa para desfazer, e o gráfico mantém as suas cores e o restante da sua aparência.

- **Alterar Tipo de Gráfico** transforma o gráfico em outro tipo com os mesmos números. Mudar para um tipo de ações exige que as séries do gráfico estejam na ordem que esse tipo pede; se não estiverem, o programa informa a ordem e deixa o gráfico como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** altera as suas palavras.
- **Legenda** é a chave que diz qual cor corresponde a cada série. Coloque-a à direita, no topo, à esquerda ou embaixo, ou remova-a.
- **Eixos** mostra ou oculta a linha de palavras sob o gráfico (as **categorias**) e a linha de números ao lado (os **valores**), e define um título para cada um. Um gráfico de pizza não tem eixos.
- **Linhas de Grade** desenha linhas discretas pelo gráfico para ajudar a acompanhar os números. As linhas **principais** ficam nos números principais do lado, e as linhas **secundárias** ficam entre elas.
- **Estilos de Gráfico** escolhe um entre oito estilos gerais.
- **Rótulos de Dados** escreve cada número sobre a sua coluna, ponto ou fatia.

## Adicionar linhas de tendência, barras de erro e cores

Selecione o gráfico. Três pequenos botões ficam ao lado dele, e os mesmos comandos estão na guia **Formatar Gráfico**.

- **Elementos do Gráfico** (o botão de mais) adiciona ou remove uma parte do gráfico: o título, os rótulos, uma tabela com os números e outras. Sua entrada **Linha de Tendência** desenha uma linha através dos pontos que mostra para onde eles estão indo (linear, exponencial e outros tipos), e pode escrever a equação da linha no gráfico. Sua entrada **Barras de Erro** desenha uma pequena barra em cada ponto indicando quanto o número real pode diferir do número mostrado: um valor fixo, uma porcentagem ou uma dispersão dos números.
- **Layouts** escolhe um dos vários posicionamentos prontos do título, da legenda e dos rótulos.
- **Cores** altera as cores em que as séries são desenhadas. **Estilos** (o botão do pincel) escolhe uma aparência geral.
- **Filtros do Gráfico** (o botão do funil) oculta uma série sem apagar os seus números.
- **Formatar Gráfico** abre uma janela para a aparência de uma parte: o gráfico inteiro, a área de plotagem ou uma série. **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem a faixa, os intervalos e o formato de número de um eixo.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de plotagem e cada série. Escolha uma, e **Formatar Seleção** abre a janela de formatação nessa parte. **Redefinir para Corresponder ao Estilo** desfaz o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe atribui. Para a área do gráfico, isso significa o seu preenchimento, a sua linha e a cor do texto definida por uma aparência (o texto claro da aparência escura volta à cor de texto do tema). Para a área de plotagem, significa o seu preenchimento e a sua linha. Para uma série, significa a cor (a que a escolha de Cores ou o estilo do gráfico lhe atribui), o contorno, os marcadores conforme o tipo de gráfico os tem e as cores de seus pontos; uma linha suavizada permanece quando o tipo de gráfico é suavizado. Não altera títulos, legenda, rótulos, eixos, linhas de grade ou dados, e nada faz em uma parte que já corresponde ao estilo. É uma etapa do Desfazer.
- **Dados do Gráfico** e **Alternar Linhas e Colunas** alteram quais números são as séries e quais são as categorias.

Cada um destes comandos é uma única etapa para desfazer.

## Salvar, imprimir e PDF

- Um arquivo **.jpub** mantém o gráfico como gráfico, de modo que você pode abri-lo depois e alterar os seus números.
- Um arquivo **.pub** não consegue conter um gráfico que outros programas abram como gráfico. O JeffPub salva o gráfico como uma imagem dele e informa quantos gráficos salvou dessa forma. Mantenha uma cópia em **.jpub** se quiser alterar os números depois.
- **PDF** e a impressão desenham o gráfico como linhas, formas e texto real, e não como imagem, de modo que ele continua nítido em qualquer tamanho.
