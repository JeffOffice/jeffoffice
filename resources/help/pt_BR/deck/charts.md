# Gráficos
<!-- keywords: gráfico, gráficos, chart, colunas, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico de pizza, rosca, área, dispersão, inserir gráfico, gráfico de arquivo, trazer gráfico, dados do gráfico, editar dados, título do gráfico, legenda, rótulos de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grade, estilo de gráfico, partes do gráfico, layouts, cores, aparência, trocar linhas e colunas, tipo de gráfico, formatar eixo, barras de erro, linha de tendência, filtros do gráfico, elementos do gráfico -->

Um **gráfico** transforma números em uma imagem, como colunas, uma linha ou fatias de uma pizza. Este tópico mostra como inserir um gráfico em um slide, como digitar os seus números e como mudar a sua aparência.

## Inserir um gráfico em um slide

1. Vá até o slide onde o gráfico deve ficar.
2. Clique em **Inserir > Gráfico** e escolha um tipo: coluna, coluna empilhada, coluna 100% empilhada, barra, barra empilhada, linha, linha com marcadores, pizza, rosca, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, alta-baixa-fechamento, abertura-alta-baixa-fechamento, volume-alta-baixa-fechamento, volume-abertura-alta-baixa-fechamento, bolhas ou bolhas com efeito 3D.

Um gráfico de **ações** mostra preços: uma linha para cada categoria, do preço mais alto ao mais baixo, com um pequeno ponto para o fechamento ou, quando há abertura, uma barra entre a abertura e o fechamento (clara para alta, escura para queda). O gráfico é feito com as suas colunas exatamente como estão, da esquerda para a direita, e nada verifica se os números combinam com a sua posição. Por isso, coloque-os nesta ordem: alta, baixa e fechamento; abertura, alta, baixa e fechamento; volume, alta, baixa e fechamento; ou volume, abertura, alta, baixa e fechamento. Se as colunas estiverem em outra ordem, o gráfico ainda é desenhado, mas as marcas significam outra coisa (o ponto do fechamento vai para a terceira coluna de preço, e a caixa vai da primeira coluna de preço até a última). Com volume, o volume é lido em colunas no eixo da esquerda, e os preços são lidos em um segundo eixo, à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice informa quantas são necessárias e não cria o gráfico.

Um gráfico de **bolhas** mostra três números para cada ponto: a distância horizontal (x), a altura (y) e o tamanho da bolha (tamanho). No JeffCrunch, selecione as células com os valores de x na primeira coluna e, em seguida, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas depois da primeira venham em pares. Uma última coluna sobrando é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo vale para linhas, se estiverem deitadas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e nenhum gráfico é criado. No JeffWrite, no JeffDeck e no JeffPub, **Editar Dados** lista primeiro os números de x e, lado a lado, os números de y de cada série e os seus tamanhos. A maior bolha ocupa cerca de um quarto da altura da área de plotagem do gráfico, e cada uma das outras é desenhada de modo que a sua área, e não a sua largura, seja proporcional ao seu tamanho. Uma bolha de tamanho 0, sem tamanho ou de um valor que não é número não é desenhada, e uma bolha negativa também não, a menos que você mostre bolhas negativas. Uma bolha negativa que é mostrada é branca, com um contorno preto fino, e tem o tamanho do seu valor sem o sinal de menos. Os eixos são feitos largos o suficiente para que nenhuma bolha seja cortada, a menos que você os fixe; nesse caso, as bolhas são cortadas na borda da área de plotagem. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam sendo círculos planos. Para mudar como as bolhas são desenhadas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala de Tamanho da Bolha** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho usual, e as bolhas crescem mais devagar que o número); **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo; e **Tamanho É a Área** ou **Tamanho É a Largura** indica o que o tamanho representa. **Trocar Linhas e Colunas** não é oferecido para um gráfico de bolhas, porque os seus números de x, de y e os tamanhos não são do mesmo tipo. Ao mudar um gráfico para o tipo de bolhas, os seus pontos são posicionados pelos números das categorias (ou 1, 2, 3, se forem palavras) e recebem um só tamanho; ao voltar, os tamanhos são mantidos. Gráficos de bolhas são desenhados a partir de parte das suas bolhas quando há mais do que uma imagem pode mostrar, e as maiores são sempre mantidas.

Um gráfico **empilhado** coloca as séries umas sobre as outras. Um gráfico **100% empilhado** faz com que cada pilha tenha a mesma altura, para que você veja as proporções. Um gráfico de **dispersão** coloca cada ponto onde os seus dois números indicam.

O gráfico entra com números de exemplo, no centro do slide, e a guia **Formatar Gráfico** é aberta. Um gráfico é um objeto como uma imagem ou uma forma: arraste-o para movê-lo, arraste uma alça para mudar o seu tamanho (o gráfico é desenhado de novo para caber, e as suas palavras mantêm a forma certa) e gire-o com **Girar**, no grupo **Desenho** da guia **Página Inicial**.

## Trazer um gráfico de um arquivo

Clique em **Inserir > Gráfico > A partir de Arquivo** e escolha uma apresentação (.pptx), um documento (.docx) ou uma pasta de trabalho (.xlsx). Se o arquivo tiver um único gráfico, ele é inserido. Se tiver mais de um, uma lista mostra onde cada um está (o slide, a planilha ou o parágrafo ao qual ele segue), e você escolhe um e clica em **OK**. No máximo, os primeiros 200 gráficos são listados, e a lista informa quando há mais.

- O gráfico entra no centro do slide como uma única etapa de desfazer.
- Um gráfico de uma apresentação ou de um documento vem com a sua pasta de trabalho. Quando a grade consegue conter os seus números, **Editar Dados** altera as células, como em qualquer gráfico que tenha uma pasta de trabalho.
- Um gráfico de uma pasta de trabalho vem com os números que ele mostra, não com as células da pasta de trabalho, e a barra de status informa isso. Quando a grade consegue conter esses números, **Editar Dados** os altera aqui, e nunca a pasta de trabalho.
- O gráfico é uma cópia. Nenhum vínculo com o arquivo é mantido, e uma alteração posterior no arquivo não chega até ele. Uma pasta de trabalho que o gráfico cita por nome de arquivo ou endereço da web nunca é aberta: o gráfico mantém os números que mostra, e a barra de status informa que não foi possível manter a sua pasta de trabalho.
- Alguns gráficos entram somente para leitura: o gráfico é mostrado como está, os seus números não podem ser alterados aqui, e a barra de status informa o motivo (por exemplo, o gráfico tem partes que são mantidas como estão, ou lê células que a grade não consegue acompanhar). Os comandos para os seus números ficam desativados, e as suas dicas dizem o mesmo.
- Um gráfico de um tipo que ainda não pode ser desenhado aparece na lista, mas escolhê-lo não insere nada, e uma mensagem informa isso.

## Digitar os seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Uma tabela é aberta.

- A primeira coluna contém as palavras sob os pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As outras células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para incluir mais, ou em **Remover Última Linha** ou **Remover Última Coluna** para retirar. Clique em **OK**. Se uma célula não for um número, o gráfico não é alterado, e a barra de status informa em qual linha está o problema. Um gráfico pode ter até 200 categorias e 24 séries.

Em um gráfico de dispersão, a primeira coluna contém os números que posicionam os pontos da esquerda para a direita.

## Gráficos com pasta de trabalho: fórmulas permitidas

Um gráfico que tem uma pasta de trabalho por trás (criada aqui ou que veio com a sua pasta de trabalho) abre essa pasta de trabalho como uma planilha quando você clica em **Editar Dados** na guia **Gráfico** ou na guia **Formatar Gráfico**. Digite em qualquer célula, use a barra de fórmulas acima das células e use as guias se a pasta de trabalho tiver mais de uma planilha. Um número que o gráfico lê pode ser uma fórmula, como `=SOMA(B2:B5)`, ou uma referência a uma célula em outra planilha da mesma pasta de trabalho. Clique em **Concluir**, e o gráfico mostra o que as células contêm agora. A pasta de trabalho, com as suas fórmulas, e os números do gráfico entram juntos como uma única etapa de desfazer. **Cancelar** ou **Esc** não altera nada.

A planilha nunca abre outro arquivo nem busca nada na web. Uma pasta de trabalho muito grande não é aberta como planilha. Se você adicionar uma linha ou coluna acima ou dentro das células que o gráfico lê, o gráfico acompanha as células. Se você adicionar, remover, renomear ou mover uma planilha, ou remover as células que o gráfico lê, a planilha informa isso, e **Concluir** aguarda até que você desfaça a alteração.

As células que o gráfico lê são marcadas com cor, e uma linha sobre as células as identifica. Para adicionar uma série a um gráfico criado aqui, preencha a coluna logo à direita da última série, com o nome no topo e um número abaixo. Para adicionar um ponto, preencha a linha logo abaixo da última. Escolha **Concluir**, e o gráfico incorpora a alteração. Para retirar a última série ou o último ponto, esvazie a sua coluna ou linha. Uma lacuna, ou seja, uma coluna ou linha vazia no meio, não é incorporada, e uma célula em branco, ou um erro como #DIV/0!, fica como uma lacuna no gráfico.

**Selecionar Dados** e **Trocar Linhas e Colunas** continuam disponíveis para um gráfico criado aqui enquanto as suas células estiverem lado a lado. Esses comandos refazem a pasta de trabalho a partir dos números que o gráfico contém, portanto uma fórmula passa a ser o seu resultado (Desfazer a devolve). Se você separar as células, por exemplo colocando uma coluna entre duas séries, **Concluir** informa isso primeiro e permite voltar. Uma série que você ocultou com o filtro do gráfico continua oculta ao editar os dados, e a planilha mostra todas as suas células.

## Gráficos salvos por outro programa

Alguns gráficos salvos por outros programas guardam os seus números em uma pequena **pasta de trabalho** (um arquivo de planilha) armazenada dentro do seu arquivo. Selecione um desses gráficos e clique em **Formatar Gráfico > Editar Dados**. A tabela mostra as células dessa pasta de trabalho que o gráfico lê. Altere um número, um nome sob um ponto ou o nome de uma série, e clique em **OK**. A alteração vai para a pasta de trabalho e para o gráfico ao mesmo tempo, como uma única etapa de desfazer, de modo que outros programas também mostrem os novos números.

Você não pode adicionar nem remover uma linha ou coluna desse tipo de gráfico, e **Dados do Gráfico** e **Trocar Linhas e Colunas** ficam desativados, porque o gráfico está ligado a essas células. O mesmo vale quando o gráfico lê células de outro arquivo, em um bloco que não é uma coluna nem uma linha, ou em células que contêm uma fórmula, uma data ou palavras onde deveria haver um número. O comando fica desativado, e a sua dica explica o motivo.

## Mudar a aparência

Esses comandos estão na guia **Formatar Gráfico**. Cada um é uma única etapa de desfazer, e o gráfico mantém as suas cores e o restante da sua aparência.

- **Alterar Tipo de Gráfico** transforma o gráfico em outro tipo com os mesmos números. Ao mudar para um tipo de ações, as séries do gráfico precisam estar na ordem que esse tipo exige; se não estiverem, o programa informa a ordem e deixa o gráfico como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** muda as suas palavras.
- **Legenda** é a chave que indica qual cor corresponde a cada série. Coloque-a à direita, no topo, à esquerda ou embaixo, ou remova-a.
- **Eixos** mostra ou oculta a linha de palavras sob o gráfico (as **categorias**) e a linha de números ao lado (os **valores**), e define um título para cada uma. Um gráfico de pizza não tem eixos.
- **Linhas de Grade** desenha linhas discretas pelo gráfico para ajudar o olhar a acompanhar os números. As linhas **principais** ficam nos números principais do lado, e as linhas **secundárias** ficam entre elas.
- **Estilos de Gráfico** escolhe um entre oito estilos gerais.
- **Rótulos de Dados** escreve cada número sobre a sua coluna, ponto ou fatia.

## A guia Gráfico

Selecione um gráfico, e a guia **Gráfico** é aberta ao lado da guia **Formatar Gráfico**. Tudo o que está nela altera o gráfico em uma única etapa que você pode desfazer.

- **Partes do Gráfico** adiciona, remove ou posiciona uma parte do gráfico: **Eixos**, **Títulos dos Eixos**, **Título do Gráfico**, **Rótulos de Dados** (o que mostram, onde ficam e a marca entre eles), **Linhas de Grade**, **Legenda**, **Barras de Erro** (barras curtas que mostram quanto um número pode ser impreciso), **Linhas** (linhas de queda, linhas de alta e baixa, e barras de alta e baixa) e **Tabela de Dados** (uma grade com os números sob o gráfico, com uma coluna para cada categoria; a sua lista liga e desliga a tabela e define as linhas entre as linhas, as linhas entre as colunas, o contorno e as chaves da legenda, que mostram a cor de cada série ao lado do seu nome; é oferecida para gráficos de colunas, de linhas e de área), e **Linha de Tendência** (uma linha que mostra para onde os números estão indo, com a sua equação, se você quiser).
- **Layouts** define várias partes de uma vez, como o título, a legenda, os rótulos e as linhas de grade.
- **Cores** dá às séries um novo conjunto de cores. **Aparência** dá ao gráfico inteiro um visual, como simples, limpo, escuro ou suave.
- **Trocar Linhas e Colunas** inverte os números: as séries se tornam as palavras sob os pontos, e essas palavras se tornam as séries.
- **Dados do Gráfico** lista as séries. Marque as que devem ser desenhadas, altere os seus nomes e mova-as para cima ou para baixo.
- **Editar Dados** abre a tabela de números.
- **Tipo de Gráfico** mostra uma imagem de cada tipo. Escolha um tipo para o gráfico inteiro, ou escolha um tipo para cada série, como colunas com uma linha por cima.
- **Formatar Parte do Gráfico** define o preenchimento e a linha da página do gráfico, da área de plotagem (a caixa onde ficam as marcas) ou de uma série. Para uma linha, também define se ela é suave e qual marca fica em cada ponto.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de plotagem e cada série. Escolha uma, e **Formatar Seleção** abre a janela de formatação nessa parte. **Redefinir para Corresponder ao Estilo** remove o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe atribui. Para a área do gráfico, isso significa o seu preenchimento, a sua linha e a cor do texto definida por uma aparência (o texto claro do visual escuro volta para a cor de texto do tema). Para a área de plotagem, significa o seu preenchimento e a sua linha. Para uma série, significa a sua cor (a que a escolha de Cores ou o estilo do gráfico lhe atribui), o seu contorno, as suas marcas como o tipo de gráfico as tem e as cores dos seus pontos; uma linha suave continua suave quando o tipo de gráfico é um tipo suave. Isso não altera títulos, legenda, rótulos, eixos, linhas de grade nem dados, e não faz nada em uma parte que já corresponde ao estilo. É uma etapa de Desfazer.
- **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem os menores e maiores números, o tamanho de cada passo, a ordem, onde o outro eixo cruza, a aparência dos números e as marcas de divisão.

## Os botões ao lado de um gráfico

Três pequenos botões ficam à direita de um gráfico selecionado.

- **Elementos do Gráfico** (o sinal de mais) abre o mesmo menu de **Partes do Gráfico**.
- **Cores e Estilos do Gráfico** (o pincel) lista os conjuntos de cores e as aparências.
- **Filtros do Gráfico** (o funil) lista as séries. Desmarque uma série para deixá-la fora da imagem. O arquivo continua mantendo a série, então ela volta quando você a marca de novo. Um gráfico sempre mantém pelo menos uma série visível.

## Gráficos em outras apresentações

Um gráfico em um arquivo **.pptx** é aberto como um gráfico que você pode alterar, quando mantém os seus números dentro do próprio gráfico. Se um gráfico lê os seus números de uma planilha guardada junto com ele, você pode alterar tudo, exceto os números. Um gráfico com partes que o JeffDeck não altera, como efeitos especiais, é mantido como está.

## Salvar, imprimir e PDF

- Um arquivo **.pptx** mantém o gráfico como gráfico, então ele é aberto como gráfico aqui e em outros programas.
- Um arquivo **.odp** não tem espaço para um gráfico que seja aberto como gráfico aqui. O JeffDeck salva o gráfico como imagem, e a mensagem exibida após o salvamento informa isso.
- **PDF** e impressão desenham o gráfico como linhas, formas e texto real, e não como imagem, então ele continua nítido em qualquer tamanho.
