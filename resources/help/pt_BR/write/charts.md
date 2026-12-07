# Gráficos

<!-- keywords: gráfico, gráficos, chart, charts, graph, gráfico de colunas, gráfico de barras, gráfico de linhas, gráfico de pizza, rosca, área, dispersão, inserir gráfico, dados do gráfico, editar dados, título do gráfico, legenda, rótulos de dados, tipo de gráfico, formatar gráfico, eixos, título do eixo, linhas de grade, estilo do gráfico, partes do gráfico, layouts, cores, aparências, trocar linhas e colunas, alterar tipo, formatar eixo, barras de erro, linha de tendência, filtros do gráfico, elementos do gráfico -->

Um **gráfico** transforma números em uma imagem, como colunas, uma linha ou fatias de uma pizza. Este tópico mostra como inserir um gráfico em um documento, como digitar seus números e como alterar sua aparência.

## Inserir um gráfico

1. Coloque o cursor onde o gráfico deve ficar.
2. Clique em **Inserir > Gráfico** e escolha um tipo: coluna, colunas empilhadas, colunas 100% empilhadas, barra, barras empilhadas, linha, linha com marcadores, pizza, rosca, área, área empilhada, dispersão, radar, radar com marcadores, radar preenchido, alta-baixa-fechamento, abertura-alta-baixa-fechamento, volume-alta-baixa-fechamento, volume-abertura-alta-baixa-fechamento, bolhas ou bolhas com efeito 3D.

Um gráfico de **ações** mostra preços: uma linha para cada categoria, do preço mais alto ao mais baixo, com um pequeno ponto para o fechamento ou, quando há abertura, uma barra entre a abertura e o fechamento (clara para alta, escura para queda). O gráfico é feito com suas colunas exatamente como estão, da esquerda para a direita, e nada verifica se os números combinam com sua posição; por isso, coloque-os nesta ordem: alta, baixa e fechamento; abertura, alta, baixa e fechamento; volume, alta, baixa e fechamento; ou volume, abertura, alta, baixa e fechamento. Se as colunas estiverem em outra ordem, o gráfico ainda é desenhado, mas as marcas têm outro significado (o ponto de fechamento vai na terceira coluna de preço, e a caixa vai da primeira coluna de preço até a última). Com volume, o volume é lido em colunas no eixo esquerdo e os preços são lidos em um segundo eixo, à direita. Se o número de colunas não corresponder ao tipo, o JeffOffice informa quantas são necessárias e não cria o gráfico.

Um gráfico de **bolhas** mostra três números para cada ponto: a posição horizontal (x), a posição vertical (y) e o tamanho da bolha. No JeffCrunch, selecione as células com os valores de x na primeira coluna e, para cada série, uma coluna de valores de y e uma coluna de tamanhos, de modo que as colunas após a primeira formem pares; uma última coluna sobrando é uma série cujas bolhas têm todas o mesmo tamanho (o mesmo vale, deitado, para linhas). Com apenas duas colunas, todas as bolhas têm o mesmo tamanho. Uma única coluna ou linha é recusada com uma mensagem, e nenhum gráfico é criado. No JeffWrite, no JeffDeck e no JeffPub, **Editar Dados** lista primeiro os números de x e, lado a lado, os números de y de cada série e os seus tamanhos. A maior bolha ocupa cerca de um quarto da altura da área de plotagem do gráfico, e cada uma das outras é desenhada de modo que sua área, e não sua largura, seja proporcional ao tamanho. Uma bolha de tamanho 0, sem tamanho ou com um tamanho que não é número não é desenhada, nem uma negativa, a menos que você mostre bolhas negativas; uma bolha negativa exibida é branca, com contorno preto fino, e tem o tamanho de seu valor sem o sinal de menos. Os eixos são ampliados o suficiente para que nenhuma bolha seja cortada, a menos que você os fixe; nesse caso, as bolhas são cortadas na borda da área de plotagem. O **efeito 3D** sombreia cada bolha como uma esfera; as bolhas continuam sendo círculos planos. Para alterar como as bolhas são desenhadas, clique no botão **Elementos do Gráfico** (+) e escolha **Bolhas**: **Escala de Tamanho da Bolha** define o tamanho da maior bolha, de 0 a 300 por cento (100 é o tamanho usual, e as bolhas crescem mais devagar do que o número), **Mostrar Bolhas Negativas** desenha as bolhas de tamanho negativo, e **Tamanho É a Área** ou **Tamanho É a Largura** define o que o tamanho representa. **Trocar Linhas e Colunas** não é oferecido para um gráfico de bolhas, pois seus números de x, de y e os tamanhos não são do mesmo tipo. Ao mudar um gráfico para bolhas, seus pontos são posicionados pelos números das categorias (ou 1, 2, 3, para palavras) e recebem um único tamanho; ao voltar, os tamanhos são mantidos. Gráficos de bolhas são desenhados a partir de parte de suas bolhas quando há mais do que uma imagem pode mostrar, e as maiores são sempre mantidas.

Um gráfico **empilhado** coloca as séries umas sobre as outras. Um gráfico **100% empilhado** faz cada pilha ter a mesma altura, para que você veja proporções. Um gráfico de **dispersão** coloca cada ponto onde seus dois números indicam.

O gráfico entra com números de exemplo, alinhado com o texto, como uma letra capitular grande. A guia **Formatar Gráfico** é aberta.

## Trazer um gráfico de um arquivo

Coloque o cursor onde o gráfico deve ficar, clique em **Inserir > Gráfico > De Arquivo** e escolha uma apresentação (.pptx), um documento (.docx) ou uma pasta de trabalho (.xlsx). Se o arquivo tiver um gráfico, ele é inserido. Se tiver mais, uma lista mostra onde está cada um (o slide, a planilha ou o parágrafo que o precede); escolha um e clique em **OK**. No máximo os primeiros 200 gráficos são listados, e a lista informa quando há mais.

- O gráfico entra alinhado com o texto, como uma única etapa a desfazer.
- Um gráfico de uma apresentação ou de um documento vem com sua pasta de trabalho. Quando a grade consegue conter seus números, **Editar Dados** altera as células, como em qualquer gráfico que tenha uma pasta de trabalho.
- Um gráfico de uma pasta de trabalho vem com os números que exibe, não com as células da pasta de trabalho, e a barra de status informa isso. Quando a grade consegue conter esses números, **Editar Dados** os altera aqui, e nunca a pasta de trabalho.
- O gráfico é uma cópia. Nenhum vínculo com o arquivo é mantido, e uma alteração posterior no arquivo não chega até ele. Uma pasta de trabalho que o gráfico cite por nome de arquivo ou endereço da web nunca é aberta: o gráfico mantém os números que exibe.
- Um documento mantém no máximo 300 pastas de trabalho de gráficos e 64 MB de todas as suas partes. Um gráfico além desse limite vem com os números que exibe, e a barra de status informa isso.
- Alguns gráficos entram somente para leitura: o gráfico é mostrado como está, seus números não podem ser alterados aqui, e a barra de status informa o motivo. Os comandos para os números dele ficam desativados, e suas dicas dizem o mesmo.
- Um gráfico de um tipo que ainda não pode ser desenhado aparece na lista, mas escolhê-lo não insere nada, e uma mensagem informa isso.

## Digitar seus próprios números

Selecione o gráfico e clique em **Formatar Gráfico > Editar Dados**. Uma tabela é aberta.

- A primeira coluna contém as palavras sob os pontos (as **categorias**), como os meses.
- A primeira linha contém o nome de cada **série**, que é um conjunto de números, como um produto.
- As demais células contêm os números.

Clique em **Adicionar Linha** ou **Adicionar Coluna** para incluir mais, ou em **Remover Última Linha** ou **Remover Última Coluna** para retirar. Clique em **OK**. Se uma célula não for um número, o gráfico não é alterado, e a barra de status informa a linha. Um gráfico pode ter até 200 categorias e 24 séries.

Para um gráfico de dispersão, a primeira coluna contém os números que posicionam os pontos da esquerda para a direita.

Um gráfico criado aqui também guarda dentro do arquivo uma pequena pasta de trabalho (um arquivo de planilha), com as mesmas palavras e números, para que outro programa possa abrir os dados do gráfico. As palavras de um gráfico têm no máximo 256 caracteres, e uma quebra de linha ou outro caractere de controle se torna um espaço. Ao escolher **Concluir** na planilha dos dados de um gráfico, se um nome ou uma palavra que o gráfico lê for mais longo que isso ou tiver uma quebra de linha, uma nota informa e diz que o gráfico a mostrará em uma única linha; as células mantêm o que você digitou, e escolher **Concluir** de novo prossegue. Uma série sem nome recebe o nome **Série1**, **Série2** e assim por diante. Quando o documento já tem o máximo de pastas de trabalho que pode manter, a barra de status informa que um gráfico não pôde manter sua pasta de trabalho, e o gráfico mantém seus números dentro de si mesmo.

Com **Controlar Alterações** ativado, um gráfico inserido com **Inserir > Gráfico** ou **De Arquivo** é uma alteração inserida, como uma imagem colada: uma barra aparece na margem, **Rejeitar** remove o gráfico, e **Aceitar** o mantém. Se havia texto selecionado, esse texto é uma alteração de exclusão ao lado, e cada uma é aceita ou rejeitada separadamente.

## Gráficos com pasta de trabalho: fórmulas permitidas

Um gráfico que tem uma pasta de trabalho por trás (um criado aqui ou um que veio com sua pasta de trabalho) abre essa pasta como uma planilha quando você clica em **Editar Dados** na guia **Gráfico** ou na guia **Formatar Gráfico**. Digite em qualquer célula, use a barra de fórmulas acima das células e use as abas, se a pasta de trabalho tiver mais de uma planilha. Um número que o gráfico lê pode ser uma fórmula, como `=SOMA(B2:B5)`, ou uma referência a uma célula de outra planilha da mesma pasta de trabalho. Clique em **Concluir** e o gráfico mostra o que as células contêm agora. A pasta de trabalho, com suas fórmulas, e os números do gráfico são gravados juntos, como uma única etapa a desfazer. **Cancelar** ou **Esc** não altera nada.

A planilha nunca abre outro arquivo nem busca nada na web. Uma pasta de trabalho muito grande não é aberta como planilha. Se você adicionar uma linha ou coluna acima ou dentro das células que o gráfico lê, o gráfico as acompanha. Se você adicionar, remover, renomear ou mover uma planilha, ou remover as células que o gráfico lê, a planilha informa isso, e **Concluir** aguarda até que você desfaça a ação.

As células que o gráfico lê são marcadas em cor, e uma linha sobre as células as identifica. Para adicionar uma série a um gráfico criado aqui, preencha a coluna logo à direita da última série, com o nome no topo e um número abaixo. Para adicionar um ponto, preencha a linha logo abaixo da última. Escolha **Concluir** e o gráfico o incorpora. Para remover a última série ou o último ponto, esvazie sua coluna ou linha. Uma lacuna, ou seja, uma coluna ou linha vazia no meio, não é incorporada, e uma célula em branco, ou um erro como #DIV/0!, é uma falha no gráfico.

**Selecionar Dados** e **Trocar Linhas e Colunas** continuam disponíveis para um gráfico criado aqui enquanto suas células estiverem lado a lado dessa forma. Eles refazem a pasta de trabalho a partir dos números que o gráfico contém, de modo que uma fórmula se torna o seu resultado (Desfazer o devolve). Se você separar as células, por exemplo inserindo uma coluna entre duas séries, **Concluir** informa isso primeiro e permite voltar. Uma série que você ocultou com o filtro do gráfico continua oculta ao editar os dados, e a planilha mostra todas as suas células.

## Gráficos salvos por outro programa

Alguns gráficos salvos por outros programas mantêm seus números em uma pequena **pasta de trabalho** (um arquivo de planilha) guardada dentro do seu arquivo. Selecione um desses gráficos e clique em **Formatar Gráfico > Editar Dados**. A tabela mostra as células dessa pasta de trabalho que o gráfico lê. Altere um número, um nome abaixo de um ponto ou o nome de uma série e clique em **OK**. A alteração vai para a pasta de trabalho e para o gráfico ao mesmo tempo, como uma única etapa a desfazer, de modo que outros programas também mostrem os novos números.

Você não pode adicionar nem remover uma linha ou coluna desse tipo de gráfico, e **Dados do Gráfico** e **Trocar Linhas e Colunas** ficam desativados, porque o gráfico está vinculado a essas células. O mesmo acontece quando o gráfico lê células de outro arquivo, em um bloco que não é uma única coluna ou uma única linha, ou em células que contêm uma fórmula, uma data ou palavras onde deveria haver um número. O comando fica desativado, e sua dica informa o motivo.

## Alterar a aparência

Estes comandos estão na guia **Formatar Gráfico**. Cada um é uma única etapa a desfazer, e o gráfico mantém suas cores e o restante da aparência.

- **Alterar Tipo de Gráfico** transforma o gráfico em outro tipo com os mesmos números. Ao mudar para um tipo de ações, as séries do gráfico precisam estar na ordem que esse tipo exige; se não estiverem, o programa informa a ordem e deixa o gráfico como está.
- **Título do Gráfico** mostra ou oculta o título. **Editar Título do Gráfico** altera suas palavras.
- **Legenda** é a chave que diz qual cor corresponde a qual série. Coloque-a à direita, no topo, à esquerda ou embaixo, ou remova-a.
- **Eixos** mostra ou oculta a linha de palavras sob o gráfico (as **categorias**) e a linha de números ao lado (os **valores**), e define um título para cada uma. Um gráfico de pizza não tem eixos.
- **Linhas de Grade** desenha linhas discretas pelo gráfico para ajudar a acompanhar os números. As linhas **principais** ficam nos números principais do lado, e as **secundárias** ficam entre elas.
- **Estilos de Gráfico** escolhe um entre oito estilos gerais.
- **Rótulos de Dados** escreve cada número sobre sua coluna, ponto ou fatia.
- **Quebra de Texto**, **Texto Alternativo** e **Altura** e **Largura** funcionam como para as imagens. Veja [Adicionar e alterar imagens](pictures).

## A guia Gráfico

Selecione um gráfico e a guia **Gráfico** é aberta ao lado da guia **Formatar Gráfico**. Tudo nela altera o gráfico em uma etapa que você pode desfazer.

- **Partes do Gráfico** adiciona, remove ou posiciona uma parte do gráfico: **Eixos**, **Títulos dos Eixos**, **Título do Gráfico**, **Rótulos de Dados** (o que contêm, onde ficam e a marca entre eles), **Linhas de Grade**, **Legenda**, **Barras de Erro** (barras curtas que mostram o quanto um número pode estar errado), **Linhas** (linhas de queda, linhas de alta e baixa e barras de alta e baixa) , **Tabela de Dados** (uma grade com os números sob o gráfico, com uma coluna para cada categoria; sua lista liga e desliga a tabela e define as linhas entre as linhas, as linhas entre as colunas, o contorno e as chaves de legenda, que mostram a cor de cada série ao lado do nome; ela é oferecida para gráficos de colunas, de linhas e de área) e **Linha de Tendência** (uma linha que mostra para onde os números estão indo, com sua equação, se você quiser).
- **Layouts** define várias partes de uma vez, como o título, a legenda, os rótulos e as linhas de grade.
- **Cores** dá às séries um novo conjunto de cores. **Aparências** dá ao gráfico inteiro um visual, como simples, limpo, escuro ou suave.
- **Trocar Linhas e Colunas** inverte os números: as séries se tornam as palavras sob os pontos, e essas palavras se tornam as séries.
- **Dados do Gráfico** lista as séries. Marque as que devem ser desenhadas, altere seus nomes e mova-as para cima ou para baixo.
- **Editar Dados** abre a tabela de números.
- **Tipo de Gráfico** mostra uma imagem de cada tipo. Escolha um tipo para o gráfico inteiro ou um tipo para cada série, como colunas com uma linha sobre elas.
- **Formatar Parte do Gráfico** define o preenchimento e a linha da área do gráfico, da área de plotagem (a caixa onde ficam as marcas) ou de uma série. Para uma linha, define também se ela é suave e qual marca fica em cada ponto.
- **Seleção Atual** lista as partes do gráfico: a área do gráfico, a área de plotagem e cada série. Escolha uma, e **Formatar Seleção** abre a janela de formatação nessa parte. **Redefinir para Corresponder ao Estilo** remove o que foi definido na parte escolhida e devolve o que o estilo do gráfico lhe atribui. Para a área do gráfico, isso inclui seu preenchimento, sua linha e a cor do texto definida por uma aparência (o texto claro da aparência escura volta à cor de texto do tema). Para a área de plotagem, inclui seu preenchimento e sua linha. Para uma série, inclui sua cor (a que a escolha de Cores ou o estilo do gráfico lhe atribui), seu contorno, suas marcas como o tipo de gráfico as tem, e as cores de seus pontos; uma linha suave permanece quando o tipo de gráfico é suave. Não altera títulos, legenda, rótulos, eixos, linhas de grade nem os dados, e não faz nada numa parte que já corresponde ao estilo. É uma etapa de Desfazer.
- **Formatar Eixo Horizontal** e **Formatar Eixo Vertical** definem os menores e maiores números, o tamanho de cada passo, a ordem, onde o outro eixo cruza, a aparência dos números e as marcas de divisão.

## Os botões ao lado de um gráfico

Três pequenos botões ficam à direita de um gráfico selecionado.

- **Elementos do Gráfico** (o sinal de mais) abre o mesmo menu de **Partes do Gráfico**.
- **Cores e Estilos do Gráfico** (o pincel) lista os conjuntos de cores e as aparências.
- **Filtros do Gráfico** (o funil) lista as séries. Desmarque uma série para retirá-la da imagem. O arquivo continua guardando-a, então ela volta quando você a marcar de novo. Um gráfico sempre mantém pelo menos uma série visível.

## Salvar um gráfico em um arquivo OpenDocument

Se você salvar o documento como texto **OpenDocument** (`.odt`), cada gráfico é gravado como um objeto próprio e é aberto novamente como um gráfico que você pode alterar. O tipo, os números, o título, a legenda, os rótulos, as cores, os eixos, as linhas de grade, até quatro linhas de tendência para cada série e as barras de erro são mantidos. Algumas partes não cabem nesse formato, como a tabela de dados, as linhas de queda, as linhas de alta e baixa, as barras de alta e baixa e as barras de erro cujos valores você digitou. O JeffWrite lista o que ficou de fora quando você salva.

## Gráficos em outros documentos

O JeffWrite mostra os gráficos que um documento contém e os mantém como estavam. Ele pode alterar o tipo, o título, a legenda e os rótulos de um gráfico que consegue gravar por inteiro. Se um gráfico tiver partes que o JeffWrite não altera, como efeitos especiais, ele informa isso e deixa o gráfico como está. Se um gráfico lê seus números de uma planilha guardada com ele, você pode alterar tudo, exceto os números.
