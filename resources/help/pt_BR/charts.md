# Gráficos

<!-- keywords: gráfico, gráficos, diagrama, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico de pizza, gráfico de rosca, área, dispersão, inserir gráfico, dados do gráfico, editar dados, título do gráfico, legenda, rótulos de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grade, estilo do gráfico, linha de tendência, barras de erro, cores do gráfico, layout rápido, formatar parte do gráfico -->

Um **gráfico** transforma números em uma imagem, como colunas, uma linha ou fatias de uma pizza. Este tópico mostra como colocar um gráfico em uma página, como digitar os seus números e como mudar a sua aparência.

## Colocar um gráfico em uma página

1. Vá até a página onde o gráfico deve ficar.
2. Clique em **Inserir > Gráfico** e escolha um tipo: coluna, colunas empilhadas, colunas empilhadas 100%, barra, barras empilhadas, linha, linha com marcadores, pizza, rosca, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, alta-baixa-fechamento, abertura-alta-baixa-fechamento, volume-alta-baixa-fechamento, volume-abertura-alta-baixa-fechamento, bolhas ou bolhas com efeito 3D.

Um gráfico de **ações** mostra preços: uma linha para cada categoria, do preço mais alto ao mais baixo, com um pequeno ponto para o fechamento or, quando há abertura, uma barra entre a abertura e o fechamento (clara para alta, escura para queda). O gráfico é feito com as suas colunas exatamente como estão, da esquerda para a direita, e nada verifica se os números combinam com a sua posição; por isso, coloque-os nesta ordem: máxima, mínima e fechamento; abertura, máxima, mínima e fechamento; volume, máxima, mínima e fechamento; ou volume, abertura, máxima, mínima e fechamento. Se as colunas estiverem em outra ordem, o gráfico ainda é desenhado, mas as marcas têm outro significado (o ponto do fechamento vai para a terceira coluna de preço, e a caixa vai da primeira coluna de preço até a última). Com volume, o volume é lido em colunas no eixo esquerdo, e os preços são lidos em um segundo eixo, à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice informa quantas são necessárias e não cria o gráfico.

Um gráfico de **bolhas** mostra três números para cada ponto: a posição horizontal (x), a altura (y) e o tamanho da bolha. No JeffCrunch, selecione as células com os valores de x na primeira coluna e, em seguida, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas após a primeira formem pares; uma última coluna que sobrar é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo vale, deitado, para linhas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e nenhum gráfico é criado. No Write, no Deck e no Pub, **Editar Dados** lista primeiro os números de x e, em seguida, lado a lado, os números de y de cada série e os seus tamanhos. A maior bolha ocupa cerca de um quarto da altura da área de plotagem do gráfico, e cada uma das outras é desenhada de modo que a sua área, e não a sua largura, seja proporcional ao seu tamanho. Uma bolha de tamanho 0, sem tamanho ou com um tamanho que não é número não é desenhada, e uma bolha negativa também não, a menos que você mostre bolhas negativas; uma bolha negativa exibida é branca, com um contorno preto fino, e tem o tamanho do seu valor sem o sinal de menos. Os eixos são ampliados para que nenhuma bolha seja cortada, a menos que você os fixe; nesse caso, as bolhas são cortadas na borda da área de plotagem. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam sendo círculos planos. Para mudar como as bolhas são desenhadas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala de Tamanho da Bolha** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho usual, e as bolhas crescem mais devagar do que o número), **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo, e **Tamanho É a Área** ou **Tamanho É a Largura** diz o que o tamanho representa. **Trocar Linhas e Colunas** não é oferecido para um gráfico de bolhas, porque os seus números de x, de y e os tamanhos não são do mesmo tipo. Ao mudar um gráfico para bolhas, os pontos são colocados pelos seus números de categoria (ou 1, 2, 3, se forem palavras) e recebem um só tamanho; ao voltar, os tamanhos são mantidos. Gráficos de bolhas são desenhados a partir de parte das bolhas quando há mais do que uma imagem consegue mostrar, e as maiores são sempre mantidas.

Um gráfico **empilhado** coloca as séries umas sobre as outras. Um gráfico **empilhado 100%** faz com que cada pilha tenha a mesma altura, para que você veja proporções. Um gráfico de **dispersão** coloca cada ponto onde os seus dois números indicarem.

O gráfico aparece com números de exemplo, no centro da página, e a guia **Formatar Gráfico** é aberta. Um gráfico é um objeto, como uma imagem ou uma forma: arraste-o para movê-lo, arraste uma alça para mudar o seu tamanho (o gráfico é desenhado de novo para caber, e as suas palavras mantêm a forma correta) e gire-o com **Girar** no grupo **Organizar**.

## Digitar os seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Abre-se uma tabela.

- A primeira coluna contém as palavras sob os pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As demais células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para acrescentar mais, ou em **Remover Última Linha** ou **Remover Última Coluna** para tirar. Clique em **OK**. Se uma célula não for um número, o gráfico não é alterado, e a barra de status informa em qual linha está o problema. Um gráfico pode ter até 200 categorias e 24 séries.

Em um gráfico de dispersão, a primeira coluna contém os números que posicionam os pontos da esquerda para a direita.

## Mudar a aparência

Estes comandos estão na guia **Formatar Gráfico**. Cada um é uma única etapa para desfazer, e o gráfico mantém as suas cores e o restante da aparência.

- **Alterar Tipo de Gráfico** transforma o gráfico em outro tipo, com os mesmos números. Para mudar para um tipo de ações, as séries do gráfico precisam estar na ordem que esse tipo exige; se não estiverem, o programa informa a ordem e deixa o gráfico como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** altera as suas palavras.
- **Legenda** é a chave que indica qual cor corresponde a cada série. Coloque-a à direita, no topo, à esquerda ou embaixo, ou remova-a.
- **Eixos** mostra ou oculta a linha de palavras sob o gráfico (as **categorias**) e a linha de números ao lado (os **valores**), e define um título para cada uma. Um gráfico de pizza não tem eixos.
- **Linhas de Grade** desenha linhas discretas pelo gráfico para ajudar a acompanhar os números. As linhas **principais** ficam nos números principais do lado, e as **secundárias** ficam entre elas.
- **Estilos de Gráfico** escolhe um de oito estilos gerais.
- **Rótulos de Dados** escreve cada número sobre a sua coluna, ponto ou fatia.

## Adicionar linhas de tendência, barras de erro e cores

Selecione o gráfico. Três pequenos botões ficam ao lado dele, e os mesmos comandos estão na guia **Formatar Gráfico**.

- **Partes do Gráfico** (o botão de mais) adiciona ou remove uma parte do gráfico: o título, os rótulos, uma tabela com os números e outras. Sua opção **Linha de Tendência** desenha uma linha pelos pontos que mostra para onde eles estão indo (linear, exponencial e outros tipos), e pode escrever a equação da linha no gráfico. Sua opção **Barras de Erro** desenha uma pequena barra em cada ponto para indicar quanto o número verdadeiro pode diferir do número mostrado: uma quantidade fixa, uma porcentagem ou a dispersão dos números.
- **Layouts** escolhe um dos vários posicionamentos prontos do título, da legenda e dos rótulos.
- **Cores** altera as cores em que as séries são desenhadas. **Aparência** (o botão com o pincel) escolhe uma aparência geral.
- **Filtros do Gráfico** (o botão de funil) oculta uma série sem apagar os seus números.
- **Formatar Gráfico** abre uma janela para a aparência de uma parte: o gráfico inteiro, a área de plotagem ou uma série. **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem a faixa, os intervalos e o formato numérico de um eixo.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de plotagem e cada série. Escolha uma delas, e **Formatar Seleção** abre a janela de formatação nessa parte. **Redefinir para Corresponder ao Estilo** remove o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe atribui. Para a área do gráfico, isso significa o seu preenchimento, a sua linha e a cor do texto definida por uma aparência (o texto claro da aparência escura volta para a cor de texto do tema). Para a área de plotagem, são o seu preenchimento e a sua linha. Para uma série, é a sua cor (a que a escolha de Cores ou o estilo do gráfico lhe atribui), o seu contorno, as suas marcas como o tipo de gráfico as tem e as cores dos seus pontos; uma linha suavizada permanece quando o tipo de gráfico é suavizado. Não altera títulos, legenda, rótulos, eixos, linhas de grade nem os dados, e não faz nada em uma parte que já corresponde ao estilo. É uma etapa de Desfazer.
- **Dados do Gráfico** e **Trocar Linhas e Colunas** alteram quais números são as séries e quais são as categorias.

Cada um destes comandos é uma única etapa para desfazer.

## Salvar, imprimir e PDF

- Um arquivo **.jpub** mantém o gráfico como gráfico, para que você possa abri-lo depois e alterar os seus números.
- Um arquivo **.pub** não consegue manter um gráfico que outros programas abrem como gráfico. O JeffPub salva o gráfico como uma imagem dele e informa quantos gráficos foram salvos dessa forma. Guarde uma cópia em **.jpub** se quiser alterar os números depois.
- **PDF** e a impressão desenham o gráfico como linhas, formas e texto real, e não como imagem, por isso ele continua nítido em qualquer tamanho.
