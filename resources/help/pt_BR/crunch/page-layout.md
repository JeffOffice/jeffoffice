# Configurar as páginas

<!-- keywords: tema, temas, cores do tema, fontes do tema, cores, fontes, ênfase, fonte de título, fonte do corpo, plano de fundo, imagem atrás das células, lado a lado, papel de parede, layout de página, margens, orientação, retrato, paisagem, papel, tamanho, área de impressão, quebra de página, quebras, títulos de impressão, repetir linhas, dimensionar para ajustar, ajustar à página, linhas de grade, títulos, opções de planilha, da direita para a esquerda, espelhado, cabeçalhos, rodapés, Configurar Página -->

A guia **Layout da Página** define como uma planilha é dividida em páginas quando é impressa ou convertida em PDF. Cada planilha mantém suas próprias escolhas, que são salvas na pasta de trabalho. Cada alteração é uma etapa que você pode desfazer.

## Temas, cores e fontes

Uma pasta de trabalho tem um **tema**: doze cores e duas fontes (uma para títulos e outra para o texto do corpo), que suas células, estilos de célula, estilos de tabela, formas e gráficos podem usar em vez de copiar. Quando você muda o tema, tudo o que o utiliza muda junto: uma célula preenchida com "Ênfase 1, mais clara 40%" passa a usar a nova Ênfase 1, mais clara na mesma proporção.

- **Temas** lista temas prontos que definem cores e fontes juntas. **Procurar Temas** pega o tema de um arquivo de tema, de uma pasta de trabalho, de um documento ou de uma apresentação. **Salvar Tema Atual** guarda o tema desta pasta de trabalho em um arquivo, e **Redefinir para o Tema da Pasta de Trabalho** devolve o tema que a pasta tinha quando você a abriu.
- **Cores** altera apenas as doze cores. **Criar Novas Cores do Tema** permite definir suas próprias cores e dar-lhes um nome; todos os aplicativos do JeffOffice passam a listá-las.
- **Fontes** altera apenas as fontes de título e de corpo. As células que usam as fontes do tema acompanham a mudança; as células com uma fonte escolhida pelo nome continuam com ela.

Cada escolha é uma etapa que você pode desfazer. Os botões de cor (Cor de Preenchimento, Cor da Fonte, Bordas e Cor da Guia) mostram as cores do tema em uma linha, com versões mais claras e mais escuras embaixo de cada uma. Uma cor escolhida ali continua sendo uma cor do tema, por isso muda com o tema. Uma cor de **Cores Padrão** ou de **Mais Cores** permanece como você a escolheu.

Uma pasta de trabalho nova começa com o tema próprio do JeffOffice. Uma forma ou um gráfico que você cria aqui mantém as cores que recebeu; um que veio do arquivo e usa uma cor do tema acompanha o tema. Uma pasta de trabalho aberta a partir de um arquivo binário antigo ou de um arquivo OpenDocument não tem tema para alterar, por isso esses botões não oferecem nada para ela. Ao salvar uma pasta de trabalho como arquivo OpenDocument, que não tem temas, as cores são gravadas como aparecem.

## Margens, orientação e tamanho

- **Margens** define o espaço em branco ao redor das células. **Padrão**, **Largas** e **Estreitas** são conjuntos prontos. **Margens Personalizadas** abre a caixa de diálogo Configurar Página, onde você pode digitar cada uma e dizer a que distância o cabeçalho e o rodapé ficam da borda do papel.
- **Orientação** é **Retrato** (o papel é mais alto que largo) ou **Paisagem** (mais largo que alto).
- **Tamanho** é o papel: A4, Ofício, Carta e outros. **Mais Tamanhos de Papel** lista todos.
  Se o seu computador tiver uma impressora, o menu **Tamanho** e a lista **Papel** da Configurar Página também mostram os tamanhos de papel que essa impressora oferece e a lista padrão não tem, cada um com suas medidas, abaixo dos padrões. Escolher um deles define a página com esse tamanho, arredondado para um quarto de ponto (cerca de 0,09 mm). O tamanho é salvo no arquivo como qualquer tamanho personalizado, assim o arquivo abre da mesma forma em um computador sem impressora. Tamanhos maiores que a maior página que este aplicativo gera não aparecem na lista.

## Área de impressão

Por padrão, uma planilha imprime tudo o que tem algum conteúdo: valores, fórmulas e células com borda ou preenchimento visível, além de qualquer gráfico, imagem ou forma. Para imprimir apenas uma parte:

1. Selecione as células que deseja.
2. Escolha **Área de Impressão > Definir Área de Impressão**.

**Adicionar Seleção à Área de Impressão** coloca um segundo bloco de células na área de impressão. Cada bloco é impresso em páginas próprias. **Limpar Área de Impressão** volta a imprimir tudo. Linhas ou colunas que você inserir ou excluir dentro da área de impressão a alteram junto com as células.

## Quebras de página

O ponto em que uma página termina e a próxima começa é calculado a partir do papel, das margens e dos tamanhos das suas linhas e colunas: uma linha ou coluna nunca é cortada ao meio. Para terminar uma página antes, selecione a célula abaixo e à direita de onde a quebra deve ficar e escolha **Quebras > Inserir Quebra de Página**. Com uma linha inteira selecionada, a quebra vai acima dela, e com uma coluna inteira selecionada, vai à esquerda dela. **Remover Quebra de Página** retira a quebra acima ou à esquerda da célula selecionada, e **Redefinir Todas as Quebras de Página** retira todas as quebras que você definiu. As quebras de página que você define são ignoradas enquanto a planilha está sendo reduzida para caber.

## A exibição Quebra de Página

**Exibir > Quebra de Página** (ou o botão no canto inferior direito da janela) mostra a planilha dividida nas páginas em que ela será impressa. As células que serão impressas permanecem como estão, o restante fica sombreado, e cada página tem seu número sobre as células. Uma linha tracejada é uma quebra que o JeffCrunch calculou, e uma linha contínua é uma quebra que você definiu.

- **Mover uma quebra.** Arraste uma linha para outra linha ou coluna. Ela passa a ser uma quebra que você definiu ali, e as páginas seguintes são divididas novamente.
- **Remover uma quebra.** Arraste uma linha para fora das células impressas, até os números das linhas ou as letras das colunas.
- **Alterar a área de impressão.** Arraste a borda azul das células impressas. Se você não definiu uma área de impressão, as células que são impressas por conta própria se tornam uma área, com essa borda movida.

Cada arrastar é uma etapa de Desfazer. Enquanto a planilha está sendo reduzida para caber, as quebras são ignoradas, por isso as linhas não podem ser arrastadas. **Normal** volta a mostrar as células como estavam. A exibição em que cada planilha foi deixada é salva com a pasta de trabalho.

## A exibição Layout de Página

**Exibir > Layout de Página** (ou o botão central no canto inferior direito da janela) mostra a planilha como as páginas em que será impressa, uma abaixo da outra, cada uma como uma folha de papel com suas margens e um espaço entre as páginas. Réguas correm pela parte superior e pela esquerda. O cabeçalho e o rodapé são desenhados onde serão impressos, assim como as imagens neles.

- **Trabalhe nas células.** Clique em uma célula para selecioná-la, arraste para selecionar várias, e use as setas do teclado, a digitação, F2 e o clique duplo como faz na exibição Normal. O que você digitar vai para uma faixa sobre a célula, na página dela.
- **Comece pela guia Inserir.** **Inserir > Cabeçalho e Rodapé** mostra as páginas (quando não estiverem visíveis) e abre a parte central do cabeçalho da primeira página, pronta para digitar. Clique em outra parte do cabeçalho ou do rodapé para digitar ali.
- **Digite um cabeçalho ou rodapé.** Mova o ponteiro sobre a margem superior ou inferior de uma página: suas partes esquerda, central e direita são destacadas. Clique em uma delas e digite. A guia **Cabeçalho e Rodapé** aparece, com botões que inserem o número da página, a quantidade de páginas, a data, a hora, a pasta e o nome do arquivo, o nome da planilha e uma imagem; suas opções definem uma primeira página, páginas ímpares e pares com cabeçalhos e rodapés próprios, e dizem se o cabeçalho cresce com as células e se alinha às margens. **Cabeçalho** e **Rodapé** nessa guia são galerias de modelos prontos, como **Página 1**, **Página 1 de ?**, o nome da planilha, o nome do arquivo e a data. Escolher um deles substitui todo o cabeçalho ou rodapé das páginas em que você está digitando (as palavras que você ainda estava digitando ali não são mantidas). **(nenhum)** esvazia o cabeçalho ou rodapé. **Ir para Cabeçalho** e **Ir para Rodapé** abrem a parte central dessa margem para digitar. Pressione **Ctrl+Enter** ou clique em qualquer outro lugar para concluir; **Esc** cancela. Cada cabeçalho ou rodapé concluído é uma etapa de Desfazer.
- **Ajuste o zoom** com o controle deslizante, ou mantenha **Ctrl** pressionado e gire a roda do mouse.

Só as páginas visíveis são desenhadas, por isso uma planilha com milhares de páginas abre de imediato. A exibição em que cada planilha foi deixada é salva com a pasta de trabalho.

## Títulos de impressão

**Títulos de Impressão** repete linhas no topo e colunas à esquerda em todas as páginas depois daquela em que estão, para que uma linha de cabeçalho apareça em cada página. Digite as linhas (como **1:3**) e as colunas (como **A:B**) na guia Planilha da caixa de diálogo Configurar Página.

## Dimensionar para ajustar

**Largura** e **Altura** reduzem as células até que a planilha não seja mais larga, ou mais alta, que o número de páginas indicado. **Automático** permite que aquela direção use quantas páginas forem necessárias. **Escala** imprime em uma porcentagem do tamanho normal, de 10 a 400, e funciona enquanto Largura e Altura estiverem ambas em **Automático**. Se reduzir para ajustar deixar as letras muito pequenas, a tela Imprimir avisa.

## Opções da planilha

**Mostrar Linhas de Grade** e **Mostrar Títulos** alteram apenas a tela. **Imprimir Linhas de Grade** coloca no papel as linhas entre as células, e **Imprimir Títulos de Linha e Coluna** coloca no papel os números das linhas e as letras das colunas.

**Planilha da Direita para a Esquerda** faz a planilha ser lida a partir da direita. A coluna A vai para a borda direita, e as colunas são contadas para a esquerda. Os números das linhas também passam para a borda direita. Use para idiomas escritos da direita para a esquerda, como árabe e hebraico. Essa opção altera apenas a aparência da planilha na tela, e a escolha é salva com a planilha, por isso volta quando você abre a pasta de trabalho. Não é uma etapa que pode ser desfeita: clique de novo para desativar.

## Plano de fundo

**Plano de Fundo** (no grupo **Configurar Página**) coloca uma imagem atrás das células da planilha. Escolha uma imagem PNG, JPEG, GIF ou BMP. A imagem é repetida como azulejos para preencher a planilha, e se move com as células quando você rola. Uma célula que tem cor de preenchimento oculta a imagem, por isso dê às células que devem ser lidas com facilidade um preenchimento. A imagem aparece apenas na tela: não é impressa e não entra em um PDF.

**Excluir Plano de Fundo** remove a imagem. Ambas são etapas que você pode desfazer. A imagem é salva com a planilha e volta quando você abre a pasta de trabalho. Em uma cópia .ods, ela é salva como a imagem de fundo da página, que outros programas podem imprimir. Um arquivo de imagem maior que 8 MB, ou com pontos demais, é recusado, e também é recusada uma imagem que faria todas as imagens da pasta de trabalho (planos de fundo, cabeçalhos e rodapés) ultrapassarem 64 MB juntas. Uma imagem com mais de 2.400 pontos em um dos lados ainda é repetida como azulejos em seu tamanho real.

## Mais opções

A pequena seta no canto do grupo **Configurar Página** abre a caixa de diálogo Configurar Página, que tem todas essas opções e mais: [A caixa de diálogo Configurar Página](page-setup).
