# Gráficos

<!-- keywords: gráfico, gráficos, diagrama, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico circular, anel, área, dispersão, inserir gráfico, dados do gráfico, editar dados, título do gráfico, legenda, etiquetas de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grelha, estilo do gráfico, partes do gráfico, esquemas, cores, aspeto, dados do gráfico, trocar linhas e colunas, tipo de gráfico, formatar eixo, barras de erro, linha de tendência, filtros do gráfico, elementos do gráfico -->

Um **gráfico** transforma números numa imagem, como colunas, uma linha ou fatias de um círculo. Este tópico mostra como inserir um gráfico num documento, como escrever os seus números e como alterar o respetivo aspeto.

## Inserir um gráfico

1. Coloque o cursor onde deve ficar o gráfico.
2. Clique em **Inserir > Gráfico** e escolha um tipo: colunas, colunas empilhadas, colunas empilhadas a 100%, barras, barras empilhadas, linhas, linhas com marcadores, circular, anel, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, máximo-mínimo-fecho, abertura-máximo-mínimo-fecho, volume-máximo-mínimo-fecho, volume-abertura-máximo-mínimo-fecho, bolhas ou bolhas com efeito 3D.

Um gráfico de **cotações** mostra preços: uma linha para cada categoria, desde o preço mais alto até ao mais baixo, com um pequeno ponto para o fecho ou, quando há abertura, uma barra entre a abertura e o fecho (clara para uma subida, escura para uma descida). O gráfico é feito com as suas colunas exatamente como estão, da esquerda para a direita, e nada verifica se os números correspondem à posição em que estão; por isso, coloque-os nesta ordem: máximo, mínimo e fecho; abertura, máximo, mínimo e fecho; volume, máximo, mínimo e fecho; ou volume, abertura, máximo, mínimo e fecho. Se as colunas estiverem noutra ordem, o gráfico é desenhado na mesma, mas as marcas têm outro significado (o ponto do fecho fica na terceira coluna de preços, e a caixa vai da primeira coluna de preços até à última). Com volume, este é representado por colunas lidas no eixo da esquerda, e os preços são lidos num segundo eixo, à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice indica quantas são necessárias e não cria o gráfico.

Um gráfico de **bolhas** mostra três números para cada ponto: a distância horizontal (x), a altura (y) e o tamanho da bolha (tamanho). No JeffCrunch, selecione as células com os valores de x na primeira coluna e, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas a seguir à primeira surjam em pares; uma última coluna que sobre é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo processo, na horizontal, funciona por linhas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e não é criado nenhum gráfico. No Write, no Deck e no Pub, **Editar Dados** lista primeiro os números de x e, depois, lado a lado, os números de y de cada série e os respetivos tamanhos. A maior bolha ocupa cerca de um quarto da altura da área de traçado do gráfico, e cada uma das outras é desenhada de forma que a sua área, e não a sua largura, seja proporcional ao tamanho. Uma bolha de tamanho 0, sem tamanho ou com um tamanho que não seja um número não é desenhada, e também não o é uma bolha negativa, a menos que mostre as bolhas negativas; uma bolha negativa mostrada é branca, com um contorno preto fino, e tem o tamanho que teria sem o sinal de menos. Os eixos são alargados o suficiente para que nenhuma bolha fique cortada, a não ser que os fixe; nesse caso, as bolhas são cortadas na margem da área de traçado. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam a ser círculos planos. Para alterar o modo como as bolhas são desenhadas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala do Tamanho das Bolhas** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho habitual, e as bolhas crescem mais devagar do que o número), **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo, e **O Tamanho é a Área** ou **O Tamanho é a Largura** indica o que é o tamanho. **Trocar Linhas e Colunas** não é oferecido para um gráfico de bolhas, porque os seus números de x, de y e os tamanhos não são do mesmo tipo. Ao mudar um gráfico para bolhas, os pontos são colocados segundo os números das categorias (ou 1, 2, 3 para palavras) e recebem um só tamanho; ao voltar atrás, os tamanhos são mantidos. Os gráficos de bolhas são desenhados a partir de parte das bolhas quando há mais do que uma imagem consegue mostrar, e as maiores são sempre mantidas.

Um gráfico **empilhado** sobrepõe as séries umas às outras. Um gráfico **empilhado a 100%** torna cada pilha da mesma altura, para que se vejam as proporções. Um gráfico de **dispersão** coloca cada ponto onde os seus dois números indicam.

O gráfico é inserido com números de exemplo, alinhado com o texto, como uma letra capitular grande. Abre-se o separador **Formatar Gráfico**.

## Trazer um gráfico de um ficheiro

Coloque o cursor onde deve ficar o gráfico, clique em **Inserir > Gráfico > A partir de Ficheiro** e escolha uma apresentação (.pptx), um documento (.docx) ou um livro (.xlsx). Se o ficheiro tiver um só gráfico, este é inserido. Se tiver mais, aparece uma lista com a localização de cada um (o diapositivo, a folha ou o parágrafo que o antecede); escolha um e clique em **OK**. São listados no máximo os primeiros 200 gráficos, e a lista indica quando existem mais.

- O gráfico é inserido alinhado com o texto, como um único passo a anular.
- Um gráfico de uma apresentação ou de um documento vem com o respetivo livro. Quando a grelha consegue conter os seus números, **Editar Dados** altera as células, tal como em qualquer gráfico que tenha um livro.
- Um gráfico de um livro vem com os números que mostra, e não com as células do livro, e a barra de estado indica-o. Quando a grelha consegue conter esses números, **Editar Dados** altera-os aqui, e nunca no livro.
- O gráfico é uma cópia. Não é mantida nenhuma ligação ao ficheiro, e uma alteração posterior ao ficheiro não chega a ele. Um livro que o gráfico indica por nome de ficheiro ou endereço Web nunca é aberto: o gráfico mantém os números que mostra.
- Um documento mantém no máximo 300 livros de gráficos, e 64 MB de todas as suas partes. Um gráfico além desse limite vem com os números que mostra, e a barra de estado indica-o.
- Alguns gráficos são inseridos só para leitura: o gráfico é mostrado tal como está, os seus números não podem ser alterados aqui, e a barra de estado indica o motivo. Os comandos para os seus números ficam esbatidos, e as respetivas sugestões dizem o mesmo.
- Um gráfico de um tipo que ainda não pode ser desenhado é listado, mas escolhê-lo não insere nada, e uma mensagem informa disso.

## Escrever os seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Abre-se uma tabela.

- A primeira coluna contém as palavras abaixo dos pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As restantes células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para acrescentar, ou em **Remover Última Linha** ou **Remover Última Coluna** para retirar. Clique em **OK**. Se uma célula não for um número, o gráfico não é alterado, e a barra de estado indica a linha em causa. Um gráfico pode ter até 200 categorias e 24 séries.

Num gráfico de dispersão, a primeira coluna contém os números que colocam os pontos da esquerda para a direita.

Um gráfico criado aqui guarda também um pequeno livro (um ficheiro de folha de cálculo) dentro do seu ficheiro, com as mesmas palavras e números, para que outro programa possa abrir os dados do gráfico. As palavras de um gráfico têm no máximo 256 carateres, e uma quebra de linha ou outro carácter de controlo passa a espaço. Uma série sem nome passa a chamar-se **Série1**, **Série2**, e assim por diante. Quando o documento já tem o número máximo de livros que guarda, a barra de estado indica que um gráfico não pôde guardar o seu livro, e o gráfico mantém os números dentro de si.

## Gráficos guardados por outro programa

Alguns gráficos guardados por outros programas mantêm os seus números num pequeno **livro** (um ficheiro de folha de cálculo) guardado dentro do seu ficheiro. Selecione um desses gráficos e clique em **Formatar Gráfico > Editar Dados**. A tabela mostra as células desse livro que o gráfico lê. Altere um número, um nome abaixo de um ponto ou o nome de uma série, e clique em **OK**. A alteração vai para o livro e para o gráfico ao mesmo tempo, como um único passo a anular, para que os outros programas também mostrem os novos números.

Não é possível acrescentar nem remover uma linha ou uma coluna num gráfico destes, e **Dados do Gráfico** e **Trocar Linhas e Colunas** ficam esbatidos, porque o gráfico está ligado a essas células. O mesmo acontece quando o gráfico lê células de outro ficheiro, num bloco que não é uma só coluna nem uma só linha, ou em células que contêm uma fórmula, uma data ou palavras onde deveria haver um número. O comando fica esbatido, e a respetiva sugestão indica o motivo.

## Alterar o aspeto

Estes comandos estão no separador **Formatar Gráfico**. Cada um é um único passo a anular, e o gráfico mantém as suas cores e o restante aspeto.

- **Alterar Tipo de Gráfico** transforma o gráfico noutro tipo, com os mesmos números. Ao mudar para um tipo de cotações, as séries do gráfico têm de estar na ordem que esse tipo exige; se não estiverem, é indicada a ordem e o gráfico fica como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** altera as suas palavras.
- **Legenda** é a chave que indica qual a cor de cada série. Coloque-a à direita, em cima, à esquerda ou em baixo, ou retire-a.
- **Eixos** mostra ou oculta a linha de palavras abaixo do gráfico (as **categorias**) e a linha de números ao lado (os **valores**), e define um título para cada uma. Um gráfico circular não tem eixos.
- **Linhas de Grelha** desenha linhas ténues atravessando o gráfico, para ajudar a seguir os números. As linhas **principais** ficam nos números principais do lado, e as **secundárias** ficam entre elas.
- **Estilos de Gráfico** escolhe um de oito estilos gerais.
- **Etiquetas de Dados** escreve cada número sobre a respetiva coluna, ponto ou fatia.
- **Moldar Texto**, **Texto Alternativo**, e **Altura** e **Largura** funcionam como nas imagens. Consulte [Adicionar e alterar imagens](pictures).

## O separador Gráfico

Selecione um gráfico e abre-se o separador **Gráfico**, ao lado do separador **Formatar Gráfico**. Tudo o que está nele altera o gráfico num único passo que pode anular.

- **Partes do Gráfico** adiciona, retira ou coloca uma parte do gráfico: **Eixos**, **Títulos dos Eixos**, **Título do Gráfico**, **Etiquetas de Dados** (o que contêm, onde ficam e a marca entre elas), **Linhas de Grelha**, **Legenda**, **Barras de Erro** (barras curtas que mostram quanto um número pode estar errado), **Linhas** (linhas de queda, linhas máximo-mínimo e barras ascendentes e descendentes), **Tabela de Dados** (uma grelha com os números por baixo do gráfico, com uma coluna para cada categoria; a sua lista liga e desliga a tabela e define as linhas entre as linhas, as linhas entre as colunas, o contorno e os símbolos da legenda, que mostram a cor de cada série ao lado do seu nome; é oferecida para gráficos de colunas, de linhas e de área) e **Linha de Tendência** (uma linha que mostra para onde os números se dirigem, com a sua equação, se a quiser).
- **Esquemas** define várias partes de uma só vez, como o título, a legenda, as etiquetas e as linhas de grelha.
- **Cores** dá às séries um novo conjunto de cores. **Aspeto** dá ao gráfico inteiro um aspeto, como simples, limpo, escuro ou suave.
- **Trocar Linhas e Colunas** inverte os números: as séries passam a ser as palavras abaixo dos pontos, e essas palavras passam a ser as séries.
- **Dados do Gráfico** lista as séries. Marque as que quer desenhar, altere os respetivos nomes e mova-as para cima ou para baixo.
- **Editar Dados** abre a tabela de números.
- **Tipo de Gráfico** mostra uma imagem de cada tipo. Escolha um tipo para todo o gráfico, ou um tipo para cada série, como colunas com uma linha por cima.
- **Formatar Elemento do Gráfico** define o preenchimento e a linha da página do gráfico, da área de traçado (a caixa onde ficam as marcas) ou de uma série. Para uma linha, define também se é suave e que marca fica em cada ponto.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de traçado e cada série. Escolha uma, e **Formatar Seleção** abre a janela de formatação nessa parte. **Repor para Corresponder ao Estilo** retira o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe atribui. Para a área do gráfico, isso é o seu preenchimento, a sua linha e a cor do texto definida por um aspeto (o texto claro do aspeto escuro volta à cor de texto do tema). Para a área de traçado, são o seu preenchimento e a sua linha. Para uma série, é a sua cor (a que a escolha de Cores ou o estilo do gráfico lhe dá), o seu contorno, as suas marcas tal como o tipo de gráfico as tem, e as cores dos seus pontos; uma linha suave mantém-se quando o tipo de gráfico é suave. Não altera títulos, legenda, etiquetas, eixos, linhas de grelha nem os dados, e não faz nada a uma parte que já corresponda. É um passo de Anular.
- **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem os números mais baixos e mais altos, o tamanho de cada passo, a ordem, o ponto em que o outro eixo o cruza, o aspeto dos números e as marcas de graduação.

## Os botões ao lado de um gráfico

Três pequenos botões ficam à direita de um gráfico selecionado.

- **Elementos do Gráfico** (o sinal de mais) abre o mesmo menu que **Partes do Gráfico**.
- **Cores e Estilos do Gráfico** (o pincel) lista os conjuntos de cores e os aspetos.
- **Filtros do Gráfico** (o funil) lista as séries. Desmarque uma série para a deixar fora da imagem. O ficheiro continua a guardá-la, por isso volta quando a marcar de novo. Um gráfico mantém sempre pelo menos uma série visível.

## Guardar um gráfico num ficheiro OpenDocument

Se guardar o documento como ficheiro **Texto OpenDocument** (`.odt`), cada gráfico é guardado como um objeto próprio, e abre-se de novo como um gráfico que pode alterar. O tipo, os números, o título, a legenda, as etiquetas, as cores, os eixos, as linhas de grelha, até quatro linhas de tendência por cada série e as barras de erro mantêm-se. Algumas partes não cabem nesse formato, como a tabela de dados, as linhas de queda, as linhas máximo-mínimo, as barras ascendentes e descendentes e as barras de erro cujos valores escreveu. O JeffWrite lista o que ficou de fora quando guarda.

## Gráficos noutros documentos

O JeffWrite mostra os gráficos que um documento contém e mantém-nos tal como estavam. Pode alterar o tipo, o título, a legenda e as etiquetas de um gráfico que consegue escrever por inteiro. Se um gráfico tiver partes que o JeffWrite não altera, como efeitos especiais, o programa indica-o e deixa o gráfico como está. Se um gráfico lê os seus números de uma folha de cálculo guardada com ele, pode alterar tudo, exceto os números.
