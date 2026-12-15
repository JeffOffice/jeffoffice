# Configurar as páginas
<!-- keywords: tema, temas, cores do tema, tipos de letra do tema, cores, tipos de letra, destaque, tipo de letra de título, tipo de letra do corpo, fundo, imagem atrás das células, mosaico, papel de parede, esquema de página, margens, orientação, vertical, horizontal, papel, tamanho, área de impressão, quebra de página, quebras, títulos de impressão, repetir linhas, títulos, ajustar à página, linhas de grelha, cabeçalhos, opções de folha, da direita para a esquerda, espelhar -->

O separador **Esquema de Página** define como uma folha é dividida em páginas quando é impressa ou convertida em PDF. Cada folha guarda as suas próprias escolhas, que são guardadas no livro. Cada alteração é um passo que pode anular.

## Temas, cores e tipos de letra

Um livro tem um **tema**: doze cores e dois tipos de letra (um para títulos e outro para o texto corrente) que as suas células, estilos de célula, estilos de tabela, formas e gráficos podem usar em vez de copiar valores. Quando altera o tema, tudo o que o usa muda com ele: uma célula preenchida com "Destaque 1, mais claro 40%" passa a usar o novo Destaque 1, igualmente mais claro.

- **Temas** lista temas prontos que definem cores e tipos de letra em conjunto. **Procurar Temas** obtém o tema a partir de um ficheiro de tema, de um livro, de um documento ou de uma apresentação. **Guardar Tema Atual** guarda o tema deste livro num ficheiro, e **Repor o Tema do Livro** devolve o tema que o livro tinha quando o abriu.
- **Cores** altera apenas as doze cores. **Criar Novas Cores do Tema** permite definir as suas próprias cores e dar-lhes um nome; todas as aplicações do JeffOffice passam então a listá-las.
- **Tipos de Letra** altera apenas os tipos de letra de título e de corpo. As células que usam os tipos de letra do tema seguem-nos; as células com um tipo de letra definido pelo nome mantêm-no.

Cada escolha é um passo que pode anular. Os botões de cor (Cor de Preenchimento, Cor do Tipo de Letra, Limites e Cor do Separador) mostram as cores do tema numa linha, com versões mais claras e mais escuras por baixo; uma cor escolhida aqui continua a ser uma cor do tema e muda com ele. Uma cor de **Cores Padrão** ou de **Mais Cores** mantém-se como a escolheu.

Um livro novo começa com o tema do próprio JeffOffice. Uma forma ou um gráfico que criar aqui mantém as cores que lhe foram dadas; um que veio no ficheiro e usa uma cor do tema segue o tema. Um livro aberto a partir de um ficheiro binário mais antigo ou de um ficheiro OpenDocument não tem tema para alterar, pelo que estes botões não oferecem nada para ele. Quando guarda um livro como ficheiro OpenDocument, que não tem temas, as cores são gravadas tal como aparecem.

## Margens, orientação e tamanho

- **Margens** define o espaço em branco à volta das células. **Normal**, **Larga** e **Estreita** são conjuntos prontos. **Margens Personalizadas** abre a caixa de diálogo Configurar Página, onde pode escrever cada uma e indicar a distância do cabeçalho e do rodapé à margem do papel.
- **Orientação** é **Vertical** (o papel é mais alto do que largo) ou **Horizontal** (mais largo do que alto).
- **Tamanho** é o papel: Carta, Ofício, A4 e outros. **Mais Tamanhos de Papel** lista todos.
  Se o seu computador tiver uma impressora, o menu **Tamanho** e a lista **Papel** na caixa Configurar Página também incluem os tamanhos de papel que essa impressora oferece e que a lista padrão não tem, cada um com as suas dimensões, abaixo dos padrões. Escolher um define a página com esse tamanho, arredondado a um quarto de ponto. O tamanho é guardado no ficheiro como qualquer tamanho personalizado, pelo que o ficheiro abre da mesma forma num computador sem impressora. Os tamanhos maiores do que a maior página que esta aplicação cria não são listados.

## Área de impressão

Por predefinição, uma folha imprime tudo o que tem conteúdo: valores, fórmulas, células com limite ou preenchimento visível, e qualquer gráfico, imagem ou forma. Para imprimir apenas uma parte:

1. Selecione as células que pretende.
2. Escolha **Área de Impressão > Definir Área de Impressão**.

**Adicionar Seleção à Área de Impressão** acrescenta à área de impressão um segundo bloco de células. Cada bloco é impresso em páginas próprias. **Limpar Área de Impressão** volta a imprimir tudo. As linhas ou colunas que inserir ou eliminar dentro da área de impressão alteram-na juntamente com as células.

## Quebras de página

O ponto onde uma página termina e a seguinte começa é calculado a partir do papel, das margens e dos tamanhos das suas linhas e colunas: uma linha ou coluna nunca é cortada ao meio. Para terminar uma página mais cedo, selecione a célula abaixo e à direita de onde a quebra deve ficar e escolha **Quebras > Inserir Quebra de Página**. Com uma linha inteira selecionada, a quebra fica acima dela, e com uma coluna inteira selecionada, fica à esquerda dela. **Remover Quebra de Página** elimina a quebra acima ou à esquerda da célula selecionada, e **Repor Todas as Quebras de Página** elimina todas as quebras que definiu. As quebras de página que definiu são ignoradas enquanto a folha estiver a ser reduzida para caber.

## A vista Quebras de Página

**Ver > Quebras de Página** (ou o botão no canto inferior direito da janela) mostra a folha dividida nas páginas em que será impressa. As células que são impressas mantêm o seu aspeto, o resto fica sombreado, e cada página tem o seu número sobre as suas células. Uma linha tracejada é uma quebra calculada pelo JeffCrunch, e uma linha contínua é uma quebra que definiu.

- **Mover uma quebra.** Arraste uma linha para outra linha ou coluna. Fica então uma quebra que definiu nesse ponto, e as páginas seguintes são novamente divididas.
- **Remover uma quebra.** Arraste uma linha para fora das células impressas, para os números das linhas ou para as letras das colunas.
- **Alterar a área de impressão.** Arraste a extremidade azul das células impressas. Se não tiver definido uma área de impressão, as células que são impressas por si só tornam-se uma área, com essa extremidade movida.

Cada arrastamento é um passo de Anular. Enquanto a folha estiver a ser reduzida para caber, as suas quebras são ignoradas, pelo que as linhas não podem ser arrastadas. **Normal** repõe as células como estavam. A vista em que cada folha ficou é guardada com o livro.

## A vista Esquema de Página

**Ver > Esquema de Página** (ou o botão do meio no canto inferior direito da janela) mostra a folha como as páginas em que será impressa, umas abaixo das outras, cada uma como uma folha de papel com as suas margens e um intervalo entre páginas. Réguas correm pelo topo e pela esquerda. O cabeçalho e o rodapé são desenhados onde serão impressos, e o mesmo acontece com as imagens que contêm.

- **Trabalhar nas células.** Clique numa célula para a selecionar, arraste para selecionar várias, e use as teclas de seta, a escrita, F2 e um duplo clique como faz na vista Normal. O que escrever aparece numa faixa sobre a célula, na sua página.
- **Começar pelo separador Inserir.** **Inserir > Cabeçalho e Rodapé** mostra as páginas (se não estiverem visíveis) e abre a parte central do cabeçalho da primeira página, pronta para escrever. Clique noutra parte do cabeçalho ou do rodapé para escrever aí.
- **Escrever um cabeçalho ou rodapé.** Aponte para a margem superior ou inferior de uma página: as suas partes esquerda, central e direita ficam realçadas. Clique numa delas e escreva. Aparece o separador **Cabeçalho e Rodapé**, com botões que inserem o número da página, o número total de páginas, a data, a hora, a pasta e o nome do ficheiro, o nome da folha e uma imagem; as suas opções definem a primeira página, as páginas pares e ímpares, cabeçalhos e rodapés próprios, e se o cabeçalho cresce com as células e se alinha com as margens. **Cabeçalho** e **Rodapé** neste separador são galerias de formatos prontos, como **Página 1**, **Página 1 de ?**, o nome da folha, o nome do ficheiro e a data. Escolher um substitui todo o cabeçalho ou rodapé das páginas onde está a escrever (as palavras que ainda estava a escrever não são mantidas). **(nenhum)** esvazia-o. **Ir para o Cabeçalho** e **Ir para o Rodapé** abrem a parte central dessa margem para escrever. Prima **Ctrl+Enter**, ou clique em qualquer outro sítio, para terminar; **Esc** desiste. Cada cabeçalho ou rodapé concluído é um passo de Anular.
- **Ampliar** com o cursor deslizante, ou mantenha **Ctrl** premido e rode a roda do rato.

Só são desenhadas as páginas visíveis, pelo que uma folha com milhares de páginas abre de imediato. A vista em que cada folha ficou é guardada com o livro.

## Títulos de impressão

**Títulos de Impressão** repete linhas no topo, e colunas à esquerda, em todas as páginas seguintes à da sua primeira aparição, para que uma linha de cabeçalho esteja em todas as páginas. Escreva as linhas (como **1:3**) e as colunas (como **A:B**) no separador Folha da caixa de diálogo Configurar Página.

## Ajustar à página

**Largura** e **Altura** reduzem as células até que a folha não tenha mais do que esse número de páginas de largura ou de altura. **Automático** deixa essa direção ocupar as páginas de que precisar. **Escala** imprime a uma percentagem do tamanho real, de 10 a 400, e funciona enquanto Largura e Altura estiverem ambas em **Automático**. Se reduzir para caber tornar as letras muito pequenas, o ecrã de Impressão avisa.

## Opções da folha

**Mostrar Linhas de Grelha** e **Mostrar Cabeçalhos** alteram apenas o ecrã. **Imprimir Linhas de Grelha** coloca no papel as linhas entre células, e **Imprimir Cabeçalhos** coloca no papel os números das linhas e as letras das colunas.

**Folha da Direita para a Esquerda** faz com que a folha seja lida a partir da direita. A coluna A passa para a extremidade direita, e as colunas contam para a esquerda. Os números das linhas também passam para a extremidade direita. Use esta opção para idiomas escritos da direita para a esquerda, como o árabe e o hebraico. Altera apenas o aspeto da folha no ecrã, e a escolha é guardada com a folha, pelo que volta a aparecer quando abre o livro. Não é um passo que possa anular: clique de novo para a desativar.

## Fundo

**Fundo** (no grupo **Configurar Página**) coloca uma imagem atrás das células da folha. Escolha uma imagem PNG, JPEG, GIF ou BMP. A imagem é repetida em mosaico para preencher a folha, e move-se com as células ao deslocar. Uma célula com cor de preenchimento oculta a imagem, pelo que deve dar preenchimento às células que quer ler com facilidade. A imagem só aparece no ecrã: não é impressa nem entra num PDF.

**Eliminar Fundo** remove a imagem. Ambas as ações são passos que pode anular. A imagem é guardada com a folha e volta a aparecer quando abre o livro. Numa cópia .ods, é guardada como imagem de fundo da página, que outros programas poderão imprimir. Um ficheiro de imagem maior do que 8 MB, ou com demasiados pontos, é recusado, e também é recusada uma imagem que faça com que todas as imagens do livro (fundos, cabeçalhos e rodapés) passem juntas dos 64 MB. Uma imagem com mais de 2400 pontos num dos lados continua a ser repetida em mosaico no seu tamanho real.

## Mais opções

A pequena seta no canto do grupo **Configurar Página** abre a caixa de diálogo Configurar Página, que tem todas estas opções e mais: [A caixa de diálogo Configurar Página](page-setup).
