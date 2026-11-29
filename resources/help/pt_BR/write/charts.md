# Gráficos

<!-- keywords: gráfico, gráficos, diagrama de gráfico, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico de pizza, gráfico de rosca, área, dispersão, inserir gráfico, dados do gráfico, editar dados, título do gráfico, legenda, rótulos de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grade, estilo de gráfico, partes do gráfico, layouts, cores, aparência, dados do gráfico, trocar linhas e colunas, tipo de gráfico, formatar eixo, barras de erro, linha de tendência, filtros do gráfico, elementos do gráfico, pizza, bolhas, ações, mala direta -->

Um **gráfico** transforma números em uma imagem, como colunas, uma linha ou fatias de uma pizza. Este tópico mostra como inserir um gráfico em um documento, como digitar os seus números e como alterar a aparência dele.

## Inserir um gráfico

1. Coloque o cursor onde o gráfico deve ficar.
2. Clique em **Inserir > Gráfico** e escolha um tipo: coluna, colunas empilhadas, colunas 100% empilhadas, barra, barras empilhadas, linha, linha com marcadores, pizza, rosca, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, alta-baixa-fechamento, abertura-alta-baixa-fechamento, volume-alta-baixa-fechamento, volume-abertura-alta-baixa-fechamento, bolhas ou bolhas com efeito 3D.

Um gráfico de **ações** mostra cotações: uma linha para cada categoria, do preço mais alto ao mais baixo, com um pequeno ponto para o fechamento; quando há abertura, uma barra vai da abertura ao fechamento (clara para alta, escura para baixa). O gráfico é feito com as suas colunas exatamente como estão, da esquerda para a direita, e nada verifica se os números correspondem à posição em que estão. Por isso, coloque-os nesta ordem: alta, baixa e fechamento; abertura, alta, baixa e fechamento; volume, alta, baixa e fechamento; ou volume, abertura, alta, baixa e fechamento. Se as colunas estiverem em outra ordem, o gráfico ainda é desenhado, mas as marcas têm outro significado (o ponto do fechamento vai na terceira coluna de preços, e a caixa vai da primeira à última coluna de preços). Com volume, o volume é lido em colunas no eixo da esquerda, e os preços, em um segundo eixo à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice informa quantas são necessárias e não cria o gráfico.

Um gráfico de **bolhas** mostra três números para cada ponto: a posição horizontal (x), a altura (y) e o tamanho da bolha. No JeffCrunch, selecione as células com os valores de x na primeira coluna e, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas após a primeira venham em pares; uma última coluna sobrando é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo vale, deitado, para linhas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e nenhum gráfico é criado. No JeffWrite, no JeffDeck e no JeffPub, **Editar Dados** lista primeiro os números de x e, lado a lado, os números de y de cada série e os seus tamanhos. A maior bolha ocupa cerca de um quarto da altura da área de plotagem do gráfico, e cada uma das outras é desenhada de modo que a sua **área**, e não a sua largura, seja proporcional ao tamanho. Uma bolha de tamanho 0, sem tamanho ou com um tamanho que não é número não é desenhada, e o mesmo vale para uma bolha negativa, a menos que você mostre bolhas negativas; uma bolha negativa mostrada é branca, com contorno preto fino, e tem o tamanho do seu valor sem o sinal de menos. Os eixos são ampliados para que nenhuma bolha seja cortada, a menos que você os defina manualmente; nesse caso, as bolhas são cortadas na borda da área de plotagem. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam sendo círculos planos. Para alterar como as bolhas são desenhadas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala de Tamanho da Bolha** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho usual, e as bolhas crescem mais devagar do que o número); **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo; e **Tamanho É a Área** ou **Tamanho É a Largura** define o que o tamanho representa. **Trocar Linhas e Colunas** não é oferecido para um gráfico de bolhas, porque os seus números de x, de y e os tamanhos não são do mesmo tipo. Ao mudar um gráfico para o tipo bolhas, os pontos são posicionados pelos números das categorias (ou 1, 2, 3, para palavras) e recebem um único tamanho; ao voltar ao tipo anterior, os tamanhos são mantidos. Gráficos de bolhas com mais bolhas do que uma imagem comporta são desenhados com parte delas, e as maiores são sempre mantidas.

Um gráfico **empilhado** coloca as séries umas sobre as outras. Um gráfico **100% empilhado** faz cada pilha ter a mesma altura, para que você veja as proporções. Um gráfico de **dispersão** coloca cada ponto onde os seus dois números indicam.

O gráfico é inserido com números de exemplo, alinhado com o texto, como uma letra grande. A guia **Formatar Gráfico** é aberta.

## Digitar os seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Uma tabela é aberta.

- A primeira coluna contém as palavras sob os pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As demais células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para incluir mais, ou em **Remover Última Linha** ou **Remover Última Coluna** para retirar. Clique em **OK**. Se uma célula não contiver um número, o gráfico não é alterado, e a barra de status informa a linha. Um gráfico pode ter até 200 categorias e 24 séries.

Em um gráfico de dispersão, a primeira coluna contém os números que posicionam os pontos da esquerda para a direita.

## Gráficos salvos por outro programa

Alguns gráficos salvos por outros programas guardam os seus números em uma pequena **pasta de trabalho** (um arquivo de planilha) dentro do seu arquivo. Selecione um gráfico desse tipo e clique em **Formatar Gráfico > Editar Dados**. A tabela mostra as células dessa pasta de trabalho que o gráfico lê. Altere um número, um nome sob um ponto ou o nome de uma série e clique em **OK**. A alteração vai para a pasta de trabalho e para o gráfico ao mesmo tempo, como uma única etapa a desfazer, de modo que os outros programas também mostram os novos números.

Não é possível adicionar nem remover uma linha ou uma coluna desse tipo de gráfico, e **Dados do Gráfico** e **Trocar Linhas e Colunas** ficam esmaecidos, porque o gráfico está ligado a essas células. O mesmo acontece quando o gráfico lê células de outro arquivo, em um bloco que não é uma coluna ou uma linha, ou em células que contêm uma fórmula, uma data ou palavras onde deveria haver um número. O comando fica esmaecido, e a sua dica explica o motivo.

## Alterar a aparência

Estes comandos estão na guia **Formatar Gráfico**. Cada um é uma única etapa a desfazer, e o gráfico mantém as suas cores e o restante da aparência.

- **Alterar Tipo de Gráfico** transforma o gráfico em outro tipo com os mesmos números. Para mudar para um tipo de ações, as séries do gráfico precisam estar na ordem que esse tipo exige; se não estiverem, o programa informa a ordem e deixa o gráfico como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** altera as suas palavras.
- **Legenda** é a chave que indica qual cor corresponde a qual série. Coloque-a à direita, no topo, à esquerda ou embaixo, ou retire-a.
- **Eixos** mostra ou oculta a linha de palavras sob o gráfico (as **categorias**) e a linha de números ao lado (os **valores**), e define um título para cada uma. Um gráfico de pizza não tem eixos.
- **Linhas de Grade** desenha linhas discretas pelo gráfico para ajudar a acompanhar os números. As linhas **principais** ficam nos números principais do lado, e as linhas **secundárias** ficam entre elas.
- **Estilos de Gráfico** escolhe um entre oito estilos gerais.
- **Rótulos de Dados** escreve cada número sobre a sua coluna, ponto ou fatia.
- **Quebra de Texto**, **Texto Alternativo** e **Altura** e **Largura** funcionam como nas imagens. Consulte [Adicionar e alterar imagens](pictures).

## A guia Gráfico

Selecione um gráfico e a guia **Gráfico** é aberta ao lado da guia **Formatar Gráfico**. Tudo nela altera o gráfico em uma única etapa que você pode desfazer.

- **Partes do Gráfico** adiciona, remove ou posiciona uma parte do gráfico: **Eixos**, **Títulos dos Eixos**, **Título do Gráfico**, **Rótulos de Dados** (o que mostram, onde ficam e a marca entre eles), **Linhas de Grade**, **Legenda**, **Barras de Erro** (pequenas barras que mostram o quanto um número pode estar errado), **Linhas** (linhas de queda, linhas de máximo e mínimo, e barras de alta e baixa), **Tabela de Dados** (uma grade com os números sob o gráfico, com uma coluna para cada categoria; a sua lista liga e desliga a tabela e define as linhas entre as linhas, as linhas entre as colunas, o contorno e as chaves de legenda, que mostram a cor de cada série ao lado do nome; é oferecida para gráficos de colunas, de linhas e de área) e **Linha de Tendência** (uma linha que mostra para onde os números estão indo, com a sua equação, se você quiser).
- **Layouts** define várias partes de uma vez, como o título, a legenda, os rótulos e as linhas de grade.
- **Cores** dá às séries um novo conjunto de cores. **Aparência** dá ao gráfico inteiro um visual, como simples, limpo, escuro ou suave.
- **Trocar Linhas e Colunas** inverte os números: as séries passam a ser as palavras sob os pontos, e essas palavras passam a ser as séries.
- **Dados do Gráfico** lista as séries. Marque as que devem ser desenhadas, altere os seus nomes e mova-as para cima ou para baixo.
- **Editar Dados** abre a tabela de números.
- **Tipo de Gráfico** mostra uma imagem de cada tipo. Escolha um tipo para o gráfico inteiro ou um tipo para cada série, como colunas com uma linha por cima.
- **Formatar Parte do Gráfico** define o preenchimento e a linha da área do gráfico, da área de plotagem (a caixa onde ficam as marcas) ou de uma série. Para uma linha, define também se ela é suavizada e qual marca fica em cada ponto.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de plotagem e cada série. Escolha uma, e **Formatar Seleção** abre a janela de formatação nessa parte. **Redefinir para Corresponder ao Estilo** remove o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe atribui. Para a área do gráfico, isso significa o seu preenchimento, a sua linha e a cor do texto definida por uma aparência (o texto claro da aparência escura volta à cor de texto do tema). Para a área de plotagem, significa o seu preenchimento e a sua linha. Para uma série, significa a sua cor (a que a escolha de Cores ou o estilo do gráfico lhe atribui), o seu contorno, as suas marcas como o tipo de gráfico as tem, e as cores dos seus pontos; uma linha suavizada continua suavizada quando o tipo de gráfico é um tipo suavizado. Não altera títulos, legenda, rótulos, eixos, linhas de grade nem dados, e não faz nada com uma parte que já corresponde ao estilo. É uma etapa do Desfazer.
- **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem os menores e maiores números, o tamanho de cada passo, a ordem, onde o outro eixo cruza, a aparência dos números e as marcas de divisão.

## Os botões ao lado de um gráfico

Três pequenos botões ficam à direita de um gráfico selecionado.

- **Elementos do Gráfico** (o sinal de mais) abre o mesmo menu de **Partes do Gráfico**.
- **Cores e Estilos do Gráfico** (o pincel) lista os conjuntos de cores e as aparências.
- **Filtros do Gráfico** (o funil) lista as séries. Desmarque uma série para retirá-la da imagem. O arquivo continua guardando essa série, então ela volta quando você a marcar novamente. Um gráfico sempre mantém pelo menos uma série visível.

## Salvar um gráfico em um arquivo OpenDocument

Se você salvar o documento como arquivo **Texto OpenDocument** (`.odt`), cada gráfico é gravado como um objeto próprio e é aberto novamente como um gráfico que você pode alterar. O tipo, os números, o título, a legenda, os rótulos, as cores, os eixos, as linhas de grade, até quatro linhas de tendência por série e as barras de erro são mantidos. Algumas partes não cabem nesse formato, como a tabela de dados, as linhas de queda, as linhas de máximo e mínimo, as barras de alta e baixa, e as barras de erro cujos valores você digitou. O JeffWrite lista o que ficou de fora ao salvar.

## Gráficos em outros documentos

O JeffWrite mostra os gráficos que um documento contém e os mantém como estavam. Ele pode alterar o tipo, o título, a legenda e os rótulos de um gráfico que consegue gravar por inteiro. Se um gráfico tiver partes que o JeffWrite não altera, como efeitos especiais, ele informa isso e deixa o gráfico como está. Se um gráfico lê os seus números de uma planilha guardada junto com ele, você pode alterar tudo, exceto os números.
