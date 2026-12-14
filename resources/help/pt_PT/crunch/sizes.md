# Alterar a largura das colunas e a altura das linhas
<!-- keywords: largura predefinida, altura predefinida de linha, largura padrão, altura padrão, largura, altura, coluna, linha, tamanho, mais larga, mais alta, mais estreita, mais baixa, ajustar, ajustar, ocultar, mostrar, arrastar, limite, duplo clique, carateres, pontos, Ctrl+0, Ctrl+9, píxeis, número demasiado largo, cardinais, cardinais, sinais de libra -->

A **largura de uma coluna** é medida em carateres: quantos algarismos cabem nela. A **altura de uma linha** é medida em pontos, uma unidade usada para tipos de letra (72 pontos fazem uma polegada). A coluna habitual tem espaço para cerca de 8 algarismos, e a linha habitual tem 15 pontos de altura.

## Arrastar um limite

Aponte para a linha entre duas letras de coluna (ou entre dois números de linha). O ponteiro passa a setas, e pode arrastar a linha. Uma linha tracejada mostra onde ficará o limite, e nada muda até soltar o botão do rato. Arraste-a até ao outro limite para ocultar a coluna ou a linha.

Se estiverem selecionadas colunas (ou linhas) inteiras e arrastar o limite de uma delas, todas ficam com o mesmo tamanho.

## Ajustar ao conteúdo

**Faça duplo clique** no limite para que a coluna fique com a largura mínima necessária para o elemento mais longo que contém, ou a linha com a altura mínima para a sua linha mais alta. Isto também funciona a partir de **Base > Formatar > Ajustar Largura da Coluna** e **Ajustar Altura da Linha**, para todas as colunas ou linhas selecionadas de uma só vez. O texto que quebra linha dentro da célula é ajustado à sua linha mais longa, mas um parágrafo longo pede cerca de 50 algarismos, e nunca menos do que a palavra mais longa; ajuste depois as linhas para mostrar todas as linhas de texto. Uma coluna ou linha vazia mantém o seu tamanho. Para ajustar todas as colunas ou todas as linhas da folha, clique no quadrado no canto superior esquerdo da folha (ou prima **Ctrl+A** duas vezes) e faça duplo clique em qualquer limite de coluna ou de linha.

## Escrever um tamanho

Selecione as colunas ou linhas e use **Base > Formatar > Largura da Coluna** ou **Altura da Linha**, e escreva o tamanho. Um tamanho de 0 oculta-as.

## Alterar o tamanho predefinido

As colunas e as linhas que não têm tamanho próprio assumem o tamanho **padrão**: 8,43 carateres de largura e 15 pontos de altura, salvo indicação em contrário no livro. Para o alterar em toda a folha, use **Base > Formatar > Largura Predefinida** ou **Altura de Linha Predefinida**, escreva o tamanho e clique em **OK**. Todas as colunas (ou linhas) a que não tenha sido atribuído um tamanho próprio mudam de imediato; as que definiu manualmente mantêm o seu tamanho. Trata-se de um passo que pode anular, e o livro mantém o novo padrão.

## Ocultar e mostrar

**Ctrl+0** oculta as colunas selecionadas, e **Ctrl+9** oculta as linhas selecionadas. Para mostrar colunas ou linhas ocultas, selecione as colunas ou linhas de ambos os lados (ou um bloco que as abranja) e use **Base > Formatar > Mostrar Colunas** ou **Mostrar Linhas**. O menu do botão direito nas letras das colunas e nos números das linhas também tem estes comandos.

## Um número demasiado largo para a célula

Quando escreve ou cola um número que não cabe na coluna, a coluna alarga-se para o mostrar, desde que a coluna ainda tenha a largura com que começou. Uma coluna cuja largura definiu manualmente mantém essa largura, e um número que não cabe mostra-se com sinais **#** até alargar a coluna. A escrita e o alargamento são um só passo, pelo que **Anular** desfaz ambos.

Cada alteração é um passo que pode anular, e o ficheiro guarda os tamanhos. Para ter uma ideia de escala: a 100% de zoom, uma coluna com 8,43 carateres de largura tem cerca de 64 píxeis, e uma linha com 15 pontos de altura tem 20 píxeis.

## Linhas que crescem com o texto

Uma linha a que não tenha atribuído uma altura própria acompanha o conteúdo. Ative **Moldar Texto** e a linha cresce para mostrar todas as linhas de texto; aumente o tamanho do tipo de letra, ou escreva várias linhas numa célula (mantenha **Alt** premido e prima **Enter** para uma nova linha, o que também ativa Moldar Texto), e a linha cresce para as conter. Quando o texto desaparece, ou a coluna é alargada, a linha volta a diminuir. Uma linha cuja altura definiu manualmente, ou que ocultou, mantém-se como está. Estas alterações resultam do conteúdo das células, pelo que não são passos próprios: **Anular** altera as células, e a linha acompanha-as. Numa folha muito grande, a medição é feita apenas onde está a ver, e uma linha é medida quando percorre até ela.
