# Gráficos
<!-- keywords: gráfico, gráficos, diagrama, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico circular, anel, área, dispersão, inserir gráfico, dados do gráfico, editar dados, título do gráfico, legenda, etiquetas de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grelha, estilo do gráfico, partes do gráfico, esquemas, cores, aspeto, trocar linhas e colunas, tipo de gráfico, formatar eixo, barras de erro, linha de tendência, filtros do gráfico, elementos do gráfico -->

Um **gráfico** transforma números numa imagem, como colunas, uma linha ou fatias de um círculo. Este tópico mostra como inserir um gráfico num documento, como escrever os seus números e como alterar o seu aspeto.

## Inserir um gráfico

1. Coloque o cursor onde deve ficar o gráfico.
2. Clique em **Inserir > Gráfico** e escolha um tipo: colunas, colunas empilhadas, colunas 100% empilhadas, barras, barras empilhadas, linhas, linhas com marcadores, circular, anel, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, máximo-mínimo-fecho, abertura-máximo-mínimo-fecho, volume-máximo-mínimo-fecho, volume-abertura-máximo-mínimo-fecho, bolhas ou bolhas com efeito 3D.

Um gráfico de **ações** mostra preços: uma linha para cada categoria, do preço mais alto ao mais baixo, com um pequeno ponto para o fecho ou, quando há abertura, uma barra entre a abertura e o fecho (clara para uma subida, escura para uma descida). O gráfico é feito a partir das suas colunas exatamente como estão, da esquerda para a direita, e nada verifica se os números correspondem ao seu lugar; por isso, coloque-os nesta ordem: máximo, mínimo e fecho; abertura, máximo, mínimo e fecho; volume, máximo, mínimo e fecho; ou volume, abertura, máximo, mínimo e fecho. Se as colunas estiverem noutra ordem, o gráfico é desenhado na mesma, mas as marcas têm outro significado (o ponto do fecho fica na terceira coluna de preços, e a caixa vai da primeira coluna de preços até à última). Com volume, o volume é representado por colunas no eixo da esquerda e os preços são lidos num segundo eixo, à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice indica quantas são necessárias e não cria gráfico.

Um gráfico de **bolhas** mostra três números por cada ponto: a distância horizontal (x), a altura (y) e o tamanho da bolha (tamanho). No JeffCrunch, selecione as células com os valores de x na primeira coluna e, depois, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas a seguir à primeira venham em pares; uma última coluna que sobre é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo processo, na horizontal, funciona com linhas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e não é criado nenhum gráfico. No Write, no Deck e no Pub, **Editar Dados** lista primeiro os números de x e, depois, lado a lado, os números de y de cada série e os respetivos tamanhos. A maior bolha ocupa cerca de um quarto da altura da área de traçado do gráfico, e cada uma das outras é desenhada de modo que a sua área, e não a sua largura, seja proporcional ao tamanho. Uma bolha de tamanho 0, sem tamanho, ou com um tamanho que não é um número, não é desenhada; também não é desenhada uma bolha negativa, a menos que mostre bolhas negativas. Uma bolha negativa mostrada é branca, com um contorno fino preto, e tem o tamanho do seu valor sem o sinal de menos. Os eixos são alargados o suficiente para que nenhuma bolha fique cortada, a menos que os fixe; nesse caso, as bolhas são cortadas na margem da área de traçado. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam a ser círculos planos. Para alterar o modo como as bolhas são desenhadas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala do Tamanho das Bolhas** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho habitual, e as bolhas crescem mais devagar do que o número); **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo; e **O Tamanho é a Área** ou **O Tamanho é a Largura** indica o que representa o tamanho. **Trocar Linhas e Colunas** não é oferecido para um gráfico de bolhas, porque os seus números de x, de y e os tamanhos não são do mesmo tipo. Mudar um gráfico para bolhas posiciona os seus pontos pelos números das categorias (ou 1, 2, 3, para palavras) e dá-lhes um único tamanho; voltar ao tipo anterior mantém os tamanhos. Os gráficos de bolhas são desenhados a partir de parte das bolhas quando há mais do que uma imagem consegue mostrar, e as maiores são sempre mantidas.

Um gráfico **empilhado** sobrepõe as séries umas às outras. Um gráfico **100% empilhado** faz com que cada pilha tenha a mesma altura, para que veja as proporções. Um gráfico de **dispersão** coloca cada ponto onde os seus dois números indicam.

O gráfico entra com números de exemplo, em linha com o texto, como uma letra capitular. Abre-se o separador **Formatar Gráfico**.

## Trazer um gráfico de um ficheiro

Coloque o cursor onde deve ficar o gráfico, clique em **Inserir > Gráfico > A partir de Ficheiro** e escolha uma apresentação (.pptx), um documento (.docx) ou um livro (.xlsx). Se o ficheiro tiver um único gráfico, este é inserido. Se tiver mais, aparece uma lista que indica onde está cada um (o diapositivo, a folha ou o parágrafo a que segue); escolha um e clique em **OK**. São listados, no máximo, os primeiros 200 gráficos, e a lista indica quando existem mais.

- O gráfico fica em linha com o texto, como um único passo a anular.
- Um gráfico de uma apresentação ou de um documento vem com o seu livro. Quando a grelha consegue conter os seus números, **Editar Dados** altera as células, tal como acontece com qualquer gráfico que tenha um livro.
- Um gráfico de um livro vem com os números que mostra, e não com as células do livro, e a barra de estado indica-o. Quando a grelha consegue conter esses números, **Editar Dados** altera-os aqui, e nunca o livro.
- O gráfico é uma cópia. Não se mantém nenhuma ligação ao ficheiro, e uma alteração posterior ao ficheiro não chega até ele. Um livro que o gráfico indica por nome de ficheiro ou endereço Web nunca é aberto: o gráfico mantém os números que mostra.
- Um documento mantém, no máximo, 300 livros de gráficos e 64 MB de todas as suas partes. Um gráfico além desse limite vem com os números que mostra, e a barra de estado indica-o.
- Alguns gráficos são abertos só para leitura: o gráfico é mostrado tal como está, os seus números não podem ser alterados aqui, e a barra de estado indica o motivo. Os comandos dos seus números ficam esbatidos, e as respetivas sugestões dizem o mesmo.
- Um gráfico de um tipo que ainda não pode ser desenhado aparece na lista, mas escolhê-lo não insere nada, e uma mensagem indica-o.

## Escrever os seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Abre-se uma tabela.

- A primeira coluna contém as palavras sob os pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As restantes células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para mais, ou em **Remover Última Linha** ou **Remover Última Coluna** para menos. Clique em **OK**. Se uma célula não for um número, o gráfico não é alterado, e a barra de estado indica a linha. Um gráfico pode ter até 200 categorias e 24 séries.

Num gráfico de dispersão, a primeira coluna contém os números que colocam os pontos da esquerda para a direita.

Um gráfico criado aqui guarda também um pequeno livro (um ficheiro de folha de cálculo) dentro do seu ficheiro, com as mesmas palavras e os mesmos números, para que outro programa possa abrir os dados do gráfico. As palavras de um gráfico têm, no máximo, 256 carateres, e uma quebra de linha ou outro carácter de controlo passa a espaço. Uma série sem nome passa a chamar-se **Série1**, **Série2**, e assim sucessivamente. Quando o documento já tem o número máximo de livros que pode guardar, a barra de estado indica que um gráfico não pôde guardar o seu livro, e o gráfico mantém os números dentro de si.

## Gráficos com livro: fórmulas permitidas

Um gráfico que tem um livro por trás (um criado aqui, ou um que veio com o seu livro) abre esse livro como folha quando clica em **Editar Dados** no separador **Gráfico** ou no separador **Formatar Gráfico**. Escreva em qualquer célula, use a barra de fórmulas acima das células e use os separadores, se o livro tiver mais do que uma folha. Um número que o gráfico lê pode ser uma fórmula, como `=SUM(B2:B5)`, ou uma referência a uma célula de outra folha do mesmo livro. Clique em **Concluído** e o gráfico mostra o que as células contêm agora. O livro, com as suas fórmulas, e os números do gráfico entram juntos como um único passo a anular. **Cancelar** ou **Esc** não altera nada.

A folha nunca abre outro ficheiro nem obtém nada da Web. Um livro muito grande não é aberto como folha. Se adicionar uma linha ou coluna acima ou dentro das células que o gráfico lê, o gráfico acompanha-as. Se adicionar, remover, mudar o nome ou mover uma folha, ou remover as células que o gráfico lê, a folha indica-o, e **Concluído** aguarda até que anule essa ação.

As células que o gráfico lê são assinaladas a cor, e uma linha sobre as células indica-as. Para acrescentar uma série a um gráfico criado aqui, preencha a coluna logo à direita da última série, com o seu nome no topo e um número por baixo. Para acrescentar um ponto, preencha a linha logo abaixo da última. Escolha **Concluído** e o gráfico incorpora-o. Para remover a última série ou o último ponto, esvazie a sua coluna ou linha. Uma lacuna, ou seja, uma coluna ou linha vazia pelo meio, não é incorporada, e uma célula em branco, ou um erro como #DIV/0!, é uma lacuna no gráfico.

**Selecionar Dados** e **Trocar Linhas e Colunas** continuam disponíveis para um gráfico criado aqui enquanto as suas células estiverem lado a lado desta forma. Estes comandos voltam a criar o livro a partir dos números que o gráfico contém, pelo que uma fórmula passa a ser o seu resultado (Anular devolve-a). Se afastar as células, por exemplo inserindo uma coluna entre duas séries, **Concluído** indica-o primeiro e permite voltar atrás. Uma série que ocultou com o filtro do gráfico mantém-se oculta quando edita os dados, e a folha mostra todas as suas células.

## Gráficos guardados por outro programa

Alguns gráficos guardados por outros programas mantêm os seus números num pequeno **livro** (um ficheiro de folha de cálculo) guardado dentro do seu ficheiro. Selecione um desses gráficos e clique em **Formatar Gráfico > Editar Dados**. A tabela mostra as células desse livro que o gráfico lê. Altere um número, um nome sob um ponto ou o nome de uma série, e clique em **OK**. A alteração vai para o livro e para o gráfico ao mesmo tempo, como um único passo a anular, para que os outros programas também mostrem os novos números.

Não é possível acrescentar nem remover uma linha ou uma coluna de um gráfico desses, e **Dados do Gráfico** e **Trocar Linhas e Colunas** ficam esbatidos, porque o gráfico está ligado a essas células. O mesmo acontece quando o gráfico lê células de outro ficheiro, num bloco que não é uma só coluna ou uma só linha, ou em células que contêm uma fórmula, uma data ou palavras onde deveria haver um número. O comando fica esbatido, e a sua sugestão indica o motivo.

## Alterar o aspeto

Estes comandos estão no separador **Formatar Gráfico**. Cada um é um único passo a anular, e o gráfico mantém as suas cores e o restante aspeto.

- **Alterar Tipo de Gráfico** transforma o gráfico noutro tipo com os mesmos números. Mudar para um tipo de ações exige que as séries do gráfico estejam na ordem que esse tipo pede; se não estiverem, indica-lhe a ordem e deixa o gráfico como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** altera as suas palavras.
- **Legenda** é a chave que indica qual a cor de cada série. Coloque-a à direita, em cima, à esquerda ou em baixo, ou retire-a.
- **Eixos** mostra ou oculta a linha de palavras sob o gráfico (as **categorias**) e a linha de números ao lado (os **valores**), e define um título para cada uma. Um gráfico circular não tem eixos.
- **Linhas de Grelha** desenha linhas ténues atravessando o gráfico, para ajudar a seguir os números. As linhas **principais** ficam nos números principais do lado, e as linhas **secundárias** ficam entre elas.
- **Estilos de Gráfico** escolhe um de oito estilos gerais.
- **Etiquetas de Dados** escreve cada número na sua coluna, ponto ou fatia.
- **Moldagem de Texto**, **Texto Alternativo**, e **Altura** e **Largura** funcionam como nas imagens. Consulte [Adicionar e alterar imagens](pictures).

## O separador Gráfico

Selecione um gráfico e abre-se o separador **Gráfico**, ao lado do separador **Formatar Gráfico**. Tudo o que está nele altera o gráfico num único passo que pode anular.

- **Partes do Gráfico** acrescenta, retira ou posiciona uma parte do gráfico: **Eixos**, **Títulos dos Eixos**, **Título do Gráfico**, **Etiquetas de Dados** (o que contêm, onde ficam e o separador entre elas), **Linhas de Grelha**, **Legenda**, **Barras de Erro** (barras curtas que mostram quanto um número pode estar errado), **Linhas** (linhas de queda, linhas máximo-mínimo e barras ascendentes e descendentes), **Tabela de Dados** (uma grelha com os números sob o gráfico, com uma coluna para cada categoria; a sua lista liga e desliga a tabela e define as linhas entre as linhas, as linhas entre as colunas, o contorno e as chaves da legenda, que mostram a cor de cada série ao lado do seu nome; é oferecida para gráficos de colunas, de linhas e de áreas) e **Linha de Tendência** (uma linha que mostra para onde os números se dirigem, com a sua equação, se a quiser).
- **Esquemas** define várias partes de uma só vez, como o título, a legenda, as etiquetas e as linhas de grelha.
- **Cores** dá às séries um novo conjunto de cores. **Aspeto** dá ao gráfico inteiro um aspeto, como simples, limpo, escuro ou suave.
- **Trocar Linhas e Colunas** inverte os números: as séries passam a ser as palavras sob os pontos, e essas palavras passam a ser as séries.
- **Dados do Gráfico** lista as séries. Marque as que quer desenhar, altere os seus nomes e mova-as para cima ou para baixo.
- **Editar Dados** abre a tabela de números.
- **Tipo de Gráfico** mostra uma imagem de cada tipo. Escolha um tipo para o gráfico inteiro, ou um tipo para cada série, como colunas com uma linha por cima.
- **Formatar Parte do Gráfico** define o preenchimento e o contorno da página do gráfico, da área de traçado (a caixa onde estão as marcas) ou de uma série. Numa linha, define também se é suavizada e que marca fica em cada ponto.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de traçado e cada série. Escolha uma e **Formatar Seleção** abre a janela de formatação nessa parte. **Repor para Corresponder ao Estilo** retira o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe atribui. Para a área do gráfico, isso significa o seu preenchimento, o seu contorno e a cor do texto que um aspeto definiu (o texto claro do aspeto escuro volta a ser a cor de texto do tema). Para a área de traçado, são o seu preenchimento e o seu contorno. Para uma série, é a sua cor (a que a escolha de Cores ou o estilo do gráfico lhe atribui), o seu contorno, as suas marcas tal como o tipo de gráfico as tem, e as cores dos seus pontos; uma linha suavizada mantém-se quando o tipo de gráfico é suavizado. Não altera títulos, legenda, etiquetas, eixos, linhas de grelha nem dados, e não faz nada a uma parte que já corresponda. É um passo de Anular.
- **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem os números mais baixos e mais altos, o tamanho de cada intervalo, a ordem, onde o outro eixo cruza, o aspeto dos números e as marcas de graduação.

## Os botões ao lado de um gráfico

Três pequenos botões ficam à direita de um gráfico selecionado.

- **Elementos do Gráfico** (o sinal de mais) abre o mesmo menu de **Partes do Gráfico**.
- **Cores e Estilos do Gráfico** (o pincel) lista os conjuntos de cores e os aspetos.
- **Filtros do Gráfico** (o funil) lista as séries. Desmarque uma série para a deixar de fora da imagem. O ficheiro continua a guardá-la, por isso volta quando a marcar de novo. Um gráfico mantém sempre pelo menos uma série visível.

## Guardar um gráfico num ficheiro OpenDocument

Se guardar o documento como ficheiro de **texto OpenDocument** (`.odt`), cada gráfico é incluído como um objeto próprio, e volta a abrir-se como um gráfico que pode alterar. O tipo, os números, o título, a legenda, as etiquetas, as cores, os eixos, as linhas de grelha, até quatro linhas de tendência por cada série e as barras de erro mantêm-se. Algumas partes não cabem nesse formato, como a tabela de dados, as linhas de queda, as linhas máximo-mínimo, as barras ascendentes e descendentes e as barras de erro cujos valores escreveu. O JeffWrite indica o que ficou de fora quando guarda.

## Gráficos noutros documentos

O JeffWrite mostra os gráficos que um documento contém e mantém-nos como estavam. Pode alterar o tipo, o título, a legenda e as etiquetas de um gráfico que consegue escrever por completo. Se um gráfico tiver partes que o JeffWrite não altera, como efeitos especiais, indica-o e deixa o gráfico como está. Se um gráfico lê os seus números de uma folha de cálculo guardada com ele, pode alterar tudo, exceto os números.
