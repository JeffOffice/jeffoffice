# Como as fórmulas são apresentadas e calculadas

<!-- keywords: transbordo, transbordar, #SPILL!, matriz dinâmica, intervalo de transbordo, A1#, erro seguinte, erro anterior, percorrer erros, rastrear erro, calcular antes de guardar, fórmula, fórmulas, calcular, cálculo, recalcular, função, funções, valor, resultado, guardado, F9, circular, mostrar fórmulas, barra de fórmulas, erro, apontar, clicar numa célula, referência, F4, verificação de erros, ignorar erro, avaliar fórmula, passo, janela de vigilância, vigiar, LET, nomear um valor, função CELL, função INFO, FILTERXML, xml, xpath, precisão tal como apresentada, definir precisão tal como apresentada, arredondar, arredondamento, casas decimais, algarismos -->

Uma **fórmula** é uma célula que calcula o seu valor a partir de outras células, como =SOMA(B3:B8). A célula mostra o valor, e a **barra de fórmulas** mostra a fórmula.

## O que o JeffCrunch faz com elas

Quando abre um livro de cálculo, o ficheiro guarda o último valor de cada fórmula, para que a folha possa ser mostrada de imediato. Depois, o JeffCrunch volta a calcular cada fórmula, poucas de cada vez, para que a janela continue rápida. A barra de estado indica **A calcular** com uma percentagem enquanto o faz. Quando termina, as células contêm os resultados do próprio JeffCrunch. Para calcular tudo de novo, clique em **Recalcular Tudo** no separador **Fórmulas**, ou prima **F9**.

## Quando o JeffCrunch não consegue calcular uma fórmula

O JeffCrunch tem mais de 400 funções, e continua a crescer. Uma fórmula que usa uma função que o JeffCrunch ainda não tem mantém o valor que o ficheiro guardou para ela. O mesmo acontece com uma fórmula que se refere a outro livro de cálculo. As células que dependem destas são calculadas a partir dos valores guardados.

## Funções que requerem algumas notas

- **Obrigações e empréstimos.** PREÇO, RENDIMENTO, DURAÇÃO, PREÇOPRIMINC, e as outras funções de obrigações contam os dias da forma indicada pela **base** que indicar (0 são 30 dias por mês num ano de 360 dias, 1 são os dias reais, e assim por diante). RENDIMENTO, RENDIMENTOPRIMINC, RENDIMENTOÚLTINC e TAXA encontram a resposta experimentando valores até que o preço ou o pagamento coincida. Param quando a resposta está correta até cerca de 15 algarismos, por isso os últimos algarismos podem diferir de outro programa.
- **Distribuições e testes.** As funções que terminam em .DIST, .INV, .TESTE, e os nomes mais antigos como DIST.NORM e DISTT, dão as mesmas respostas: um nome antigo é mantido para que os ficheiros antigos continuem a funcionar. As funções *.INV também são encontradas experimentando valores.
- **Listas que preenchem várias células.** SORT, SORTBY, FILTER, UNIQUE, SEQUENCE, RANDARRAY, XLOOKUP, MMULT, MINVERSE e LINEST devolvem um bloco de valores. Escreva uma numa única célula e o bloco transborda para as células abaixo e ao lado (veja **Fórmulas que preenchem as células ao lado**), ou introduza-a como fórmula matricial (**Ctrl+Shift+Enter**) sobre as células que deve preencher.
- **Textos noutros sistemas de escrita.** LENB, LEFTB, MIDB, RIGHTB, FINDB, SEARCHB e REPLACEB contam cada carácter como um, como acontece num computador que não está configurado para texto de byte duplo. FONÉTICA devolve o texto da célula, porque o JeffCrunch não guarda as leituras de texto japonês.
- **CONVERTER.** As unidades são escritas como texto, com maiúsculas e minúsculas como indicado na lista da função: "kg", "lbm", "mi", "F". Um prefixo métrico pode ir à frente de uma unidade que o aceite, como "km" ou "mL".

## MOD: o resto

**MOD(n; d)** dá o que sobra de **n** depois de retirar o maior número inteiro de cópias de **d**: é n - d * INT(n / d). Exemplo: **=MOD(10; 3)** é 1, e **=MOD(-10; 3)** é 2, porque INT(-10 / 3) é -4 e -10 - 3 * -4 é 2. O resultado tem o sinal de **d**. Se **d** for 0, o resultado é #DIV/0!.

## Mostrar as fórmulas

Clique em **Mostrar Fórmulas** no separador **Fórmulas**, ou prima **Ctrl+'** (em Mac, a tecla Control e não a tecla Command), para ver a fórmula de cada célula em vez do seu valor. As colunas que contêm fórmulas são alargadas, até um limite, para que as fórmulas se vejam por completo; voltam às larguras anteriores quando desativa esta opção, e as larguras do seu ficheiro não são alteradas.

## Alterar fórmulas

Para alterar uma fórmula, selecione a sua célula, prima **F2**, edite-a e prima **Enter**. Também pode editá-la na barra de fórmulas. Quando altera uma célula, as fórmulas que dependem dela são calculadas de novo em segundo plano. Veja [Escrever nas células](edit-cells).

## Escrever uma fórmula

Escreva **=** e as primeiras letras de uma função, e surge uma lista curta com as funções e [nomes](names) que começam assim, com uma frase sobre cada uma. Prima **Tab** para escolher a que está marcada. Use as setas **Para Baixo** e **Para Cima** para marcar outra, e depois **Tab** ou **Enter**. **Esc** fecha a lista. Quando estiver dentro dos parênteses de uma função, os seus argumentos aparecem sob a célula, sendo o que está a escrever apresentado a negrito. A lista e os argumentos são os mesmos que **Escolher uma Função** mostra. Os argumentos são separados por vírgulas, ou por ponto e vírgula quando na sua língua a vírgula é usada como separador decimal.

## Nomes de funções na sua língua

Quando o JeffCrunch é apresentado em alemão, francês, espanhol, italiano, neerlandês, português ou russo, pode escrever uma fórmula com os nomes das funções usados na sua língua, como `=SUMME(A1;A2)` em alemão ou `=SOMME(A1;A2)` em francês. Os nomes em inglês também funcionam, por isso uma fórmula copiada da Web não precisa de ser alterada. A barra de fórmulas, a célula, a lista de funções e **Escolher uma Função** mostram os nomes da sua língua.

O livro de cálculo não muda quando troca de idioma. Um ficheiro guarda sempre os nomes em inglês, por isso um livro feito numa língua abre e é lido corretamente noutra, e em qualquer outro programa. Os nomes locais estão disponíveis em alemão, francês, espanhol, italiano, neerlandês, português (Brasil e Portugal) e russo; os nomes em inglês funcionam sempre, em todas as línguas. Os programas em ucraniano e indonésio mantêm os nomes em inglês para quase todas as funções. Quando uma língua tem dois nomes comuns para uma função, ambos são lidos e é mostrado o mais comum. Uma função que não tem um nome habitual na sua língua mantém o nome inglês. VERDADEIRO e FALSO também seguem o seu idioma. Os valores de erro da sua língua, como `#NV` em alemão, são reconhecidos quando escreve uma fórmula e são mostrados na barra de fórmulas, mas uma célula com um erro mostra sempre a forma padrão, como `#N/A`.

Quando as definições regionais do seu computador usam a vírgula como separador decimal, os argumentos de uma função são distinguidos por um ponto e vírgula. Uma matriz entre chavetas com mais de uma linha é mostrada com um ponto e vírgula entre os valores de uma linha e uma barra invertida entre linhas, como `{1;2\3;4}`, e pode escrevê-la assim. Uma matriz escrita sem barra invertida é lida como um ficheiro a escreve: vírgulas entre os valores de uma linha, pontos e vírgulas entre linhas, e um ponto como separador decimal.

Para escrever apenas nomes em inglês, clique em **Ficheiro > Opções > Fórmulas** e marque **Utilizar nomes de funções em inglês**.

## Apontar para células

Em vez de escrever o endereço de uma célula, pode apontar para ela. Enquanto escreve uma fórmula, coloque o cursor onde pode entrar uma célula (logo a seguir a **=**, um operador como **+**, um parêntese de abertura ou uma vírgula) e clique na célula. O seu endereço é escrito por si. Arraste sobre células para escrever um bloco, como B2:D5. Clique de novo antes de escrever mais alguma coisa, e a nova célula substitui a que acabou de escrever. Mantenha **Ctrl** premido e clique para acrescentar outro endereço depois de uma vírgula. Clique numa letra de coluna para escrever uma coluna inteira, como A:A, ou num número de linha para escrever uma linha inteira, como 3:3, e arraste ao longo das letras ou dos números para B:D ou 2:5.

As teclas de seta também funcionam. Prima uma seta e um apontador afasta-se da célula que está a escrever, e o seu endereço é escrito; prima mais setas para avançar, ou mantenha **Shift** premido para estender o apontador sobre um bloco. A barra de estado indica **Apontar** enquanto as setas apontam, **Introduzir** enquanto escreve, e **Editar** enquanto as setas movem o cursor no texto. Prima **F2** para alternar entre apontar e editar o texto.

Para apontar para uma célula de outra folha, clique no separador dessa folha enquanto o cursor estiver onde pode entrar uma célula, e depois clique na célula. O nome da folha é escrito junto, entre aspas quando for necessário, como em 'A Minha Folha'!B3. **Enter** leva-o de volta à folha onde começou e coloca a fórmula na sua célula. **Esc** cancela tudo, incluindo a mudança de folha.

Também pode arrastar a moldura de um bloco com contorno na folha para deslocar esse endereço, ou arrastar o seu quadrado de canto para o estender; a fórmula muda enquanto arrasta.

Prima **F4** com o cursor dentro de um endereço ou logo depois dele para fixar partes dele com um cifrão: A1 passa a $A$1, depois a A$1, depois a $A1, e depois de novo a A1.

Cada endereço da fórmula é colorido no texto, e as células que ele refere são delimitadas na folha com a mesma cor, para que veja de relance o que a fórmula lê. Um clique depois de um endereço completo, como em =A1, termina a entrada e seleciona a célula em que clicou, como acontece com qualquer outro texto.

## Tabelas de dados

Uma tabela de dados (tabela de hipóteses) mostra o resultado de uma fórmula para muitos valores de uma ou duas células. Ao abrir um livro que tenha uma, o JeffCrunch calcula as suas células: numa tabela com duas entradas, a fórmula está na célula do canto superior esquerdo da tabela, os valores a testar na horizontal são colocados na célula de entrada de linha, e os da vertical na célula de entrada de coluna. Numa tabela com uma entrada, os valores são colocados na coluna à sua esquerda (e as fórmulas estão na linha acima) ou na linha acima dela (e as fórmulas estão na coluna à sua esquerda). Cada célula da tabela é o resultado da fórmula, e de cada fórmula que depende da célula de entrada, com a entrada definida para esse valor; nada mais no livro é alterado. No modo **Automático**, as tabelas são calculadas juntamente com as fórmulas, e as fórmulas que leem as células de uma tabela são atualizadas. Ainda não é possível criar uma nova tabela de dados. Uma tabela que não pode ser calculada (uma fórmula que depende da entrada usa uma função que o JeffCrunch não tem, ou muda por si própria, como ALEATÓRIO ou AGORA) mantém os valores que o seu ficheiro contém.

## Calcular manualmente

Clique em **Modo de Cálculo** no separador **Fórmulas** para escolher a forma como o livro calcula as fórmulas:

- **Automático** calcula-as à medida que altera células.
- **Automático, Tabelas Manuais** faz o mesmo, mas deixa as células das tabelas de dados como estão até premir **F9**.
- **Manual** não calcula nada, incluindo as tabelas de dados, até que o peça. A barra de estado lembra-o com **Cálculo manual** (um livro automático não mostra nada), e indica **Cálculo manual: resultados em espera** depois de uma alteração; clique nessa indicação para calcular tudo. Prima **F9** (**Recalcular Tudo**) para calcular tudo, ou **Shift+F9** (**Recalcular Esta Folha**) para calcular as fórmulas da folha em que está, e tudo o que estava em espera. Um livro definido como Manual abre com os resultados que o seu ficheiro contém. **Calcular Antes de Guardar**, também no menu **Modo de Cálculo**, vem marcado por omissão: ao guardar um livro Manual que esteja desatualizado, as fórmulas são calculadas primeiro, para que o ficheiro contenha números atualizados. Desative-o para guardar os números como estão.

A escolha fica guardada com o livro, e é um passo que pode anular.

## Fórmulas que leem o próprio resultado

Uma fórmula que lê o seu próprio resultado, diretamente ou através de outras células, não pode ser calculada da forma habitual. O JeffCrunch avisa uma vez, indica as células e delimita-as na folha; elas mantêm os valores que tinham. Clique em **Referências Circulares** no separador **Fórmulas** para ver a lista, e faça duplo clique numa célula dela para ir até lá.

Alguns modelos precisam de um ciclo deste tipo de propósito. Escolha **Iterar Fórmulas Circulares** no menu **Modo de Cálculo**, e as fórmulas são calculadas repetidamente, cada uma lendo os valores mais recentes das outras, até que nenhum valor mude mais do que a quantidade que indicar ou se esgote o número de iterações permitido.

## Manter os números tal como as células os mostram

Uma célula pode mostrar menos algarismos do que os que contém. Se uma célula contiver 2,675 e mostrar 2,68, as fórmulas que a leem continuam a usar 2,675. Por vezes, pretende que usem o que vê. Nesse caso, escolha **Definir Precisão Tal Como Apresentada** no menu **Opções de Cálculo** do separador **Fórmulas**.

O JeffCrunch avisa primeiro, porque os algarismos ocultos se perdem. Escolha **Cancelar** e nada muda. Escolha **OK** e cada número do livro é arredondado para o que a sua célula mostra. Uma célula que mostra duas casas decimais mantém duas. Uma célula que mostra uma percentagem mantém a percentagem. Uma célula com uma data mantém o dia, e uma célula com uma hora mantém a menor unidade de tempo que mostra, como o minuto. Uma célula que mostra **Geral** mantém todos os seus algarismos. Um livro grande mostra uma nota com um botão **Cancelar** enquanto isto é feito. Cancele enquanto a nota estiver visível, e nada é alterado.

Depois disso, cada número que escreve ou cola, e cada resposta dada por uma fórmula, é arredondado da mesma forma. As próprias fórmulas não são alteradas. A escolha fica guardada com o livro.

O arredondamento é um passo que pode anular, e **Anular** repõe os números. Escolher **Definir Precisão Tal Como Apresentada** de novo desativa-o. Isso só impede o arredondamento a partir desse momento. Os números que já tinham sido arredondados continuam arredondados.

## Ver o que uma fórmula lê

Selecione uma célula e clique em **Mostrar o Que Alimenta Esta Célula** para desenhar setas a partir das células que a sua fórmula lê. Clique de novo para recuar mais um passo. **Mostrar o Que Usa Esta Célula** desenha setas até às fórmulas que leem a célula, e cada clique avança um passo. Uma pequena página representa uma célula de outra folha. São desenhadas, no máximo, 2000 setas, e a barra de estado indica quando havia mais. **Limpar Setas** remove-as, tal como qualquer alteração ao livro.

Quando uma célula mostra um erro, como #DIV/0!, selecione-a e clique em **Rastrear Erro**. São desenhadas setas até às células que ela lê e que também mostram um erro. Clique de novo para recuar mais um passo. Quando nenhuma das células que lê mostra um erro, a barra de estado indica que esta célula é a que produz o erro, e é essa que deve corrigir.

Para percorrer todos os erros da folha, clique em **Erro Seguinte** ou **Erro Anterior**. As células que mostram um erro são visitadas uma linha de cada vez, e depois do último recomeça-se no primeiro. Cada célula é selecionada, e as setas são desenhadas até à célula que produz o erro. A barra de estado indica em que erro está e quantos há.

## Verificação de Erros

Escolha **Verificação de Erros** no grupo **Verificar** do separador Fórmulas para procurar na folha células que possam estar erradas. Procura uma fórmula que resulte num erro (como #DIV/0!), um número guardado como texto (que as fórmulas podem ignorar), e mais: uma fórmula diferente das vizinhas, uma data guardada como texto com um ano de dois algarismos, uma fórmula numa célula que não está bloqueada, uma fórmula que deixa de fora um número junto às células que usa (apenas para uma função que soma um intervalo, como **SOMA**, **MÉDIA**, **CONTAR**, **MÍN** ou **MÁX**, quando o intervalo surge sozinho como argumento), e uma fórmula que usa uma célula vazia.

A caixa de diálogo mostra uma célula de cada vez, vai até essa célula na folha e diz numa frase qual é o problema. **Seguinte** e **Anterior** percorrem as células. Um pequeno triângulo verde no canto superior esquerdo de uma célula assinala-a na folha. Clique no próprio triângulo para abrir um menu junto à célula: indica o problema, oferece a correção quando existe uma, e tem **Ignorar Erro** e **Verificação de Erros…**. Quando a célula pode ser corrigida, surge um botão com a correção (para uma fórmula que deixa de fora um número, **Incluir a Célula**); ele altera a fórmula, e um passo de Anular repõe a fórmula antiga. **Ignorar Erro** retira a célula da lista, retira-lhe o triângulo, e fica guardado no ficheiro. Um passo de Anular repõe-no. Se não houver nenhum problema, é informado disso. Para escolher quais destes são assinalados, abra **Opções** e a página **Fórmulas**: há uma caixa de verificação para cada um, e uma caixa que desmarcar impede que esse tipo seja assinalado. A escolha é do programa, por isso vale para todas as janelas abertas. Uma célula pode ter mais de um problema, e **Ignorar Erro** ignora apenas o que está à vista.

## Avaliar Fórmula

Use esta opção para ver como uma fórmula chega ao seu valor. Selecione uma célula que contenha uma fórmula e escolha **Avaliar Fórmula**. A fórmula é mostrada com a parte seguinte sublinhada. Prima **Avaliar** para calcular essa parte; o seu valor ocupa o lugar dela. As partes seguem esta ordem: primeiro cada célula isolada, da esquerda para a direita, depois cada função com os seus parênteses, começando pela mais interior, e por fim o que resta. **Reiniciar** começa de novo. Se uma parte não puder ser calculada, a caixa de diálogo diz porquê e deixa a fórmula como estava.

## Janela de Vigilância

A **Janela de Vigilância** é uma pequena janela que fica visível enquanto trabalha. Lista as células que quer acompanhar, com a sua folha, célula, valor e fórmula, mesmo quando estão noutra folha. Selecione células e prima **Adicionar Vigilância**. Selecione linhas da lista e prima **Eliminar Vigilância**. Faça duplo clique numa linha para ir até à célula. Os valores mudam quando a folha é calculada de novo. A lista mantém-se enquanto o livro estiver aberto.

## Fórmulas que preenchem as células ao lado

Quando uma fórmula dá um bloco de valores, o bloco preenche as células abaixo e ao lado da célula onde a escreveu. Chama-se a isto transbordo. Experimente =SEQUÊNCIA(3) em A1: A1 mostra 1, e A2 e A3 mostram 2 e 3. Uma fórmula transborda quando chama uma função que dá um bloco (SORT, SORTBY, FILTER, UNIQUE, SEQUENCE, RANDARRAY, TRANSPOSE, XLOOKUP ou MMULT), escreve um bloco entre chavetas, usa um intervalo de transbordo (abaixo), ou faz uma operação aritmética sobre um intervalo, como em =A1:A3*2.

- **As células que preenche não têm fórmula própria.** Mostram os valores. Quando selecionar uma delas, a barra de fórmulas mostra a fórmula da célula que a preenche, a cinzento. Premir Enter sobre ela tal como está não altera nada. Para alterar o bloco, altere primeiro essa célula inicial.
- **O bloco segue o resultado.** Se a fórmula der mais ou menos valores quando algo que ela lê muda, o bloco cresce ou diminui, e as fórmulas que leem essas células são calculadas de novo.
- **Uma célula no caminho dá #SPILL!.** Se alguma célula onde o bloco iria ficar tiver um valor ou uma fórmula, a primeira célula mostra **#SPILL!** e nada é preenchido. Limpe a célula no caminho e o bloco preenche-se de imediato. Escrever numa célula que o bloco preencheria produz o mesmo efeito: a primeira célula mostra #SPILL!.
- **Um bloco tem um limite de tamanho.** Um bloco maior do que a folha, ou com mais de 200 000 células, dá #SPILL!.
- **A1# é o bloco inteiro.** Escreva a célula que contém a fórmula seguida de **#**, como em =SOMA(A1#), para usar o bloco inteiro tal como está agora, nesta folha ou noutra (=SOMA(Folha1!A1#)). Se A1 não transbordar, A1# é #REF!.

Um transbordo é guardado com o ficheiro como matriz dinâmica, por isso o programa em que o ficheiro foi criado também o mostra como transbordo. Ao guardar na forma mais antiga .xls ou .ods, os valores são mantidos, e a fórmula passa a ser uma fórmula matricial sobre o bloco, quando a forma mais antiga tem as funções que ela usa. A Verificação de Compatibilidade identifica estas fórmulas.

## Dar nomes a valores dentro de uma fórmula

**LET** dá um nome a um valor no meio de uma fórmula, para que o escreva uma vez e o possa usar de novo. Os pares de nome e valor vêm primeiro, e o cálculo no fim. Em =LET(preço; B2; imposto; preço*0,08; preço+imposto) o nome **preço** representa o valor de B2, **imposto** é calculado a partir dele, e a última parte soma os dois. Um nome pode usar os nomes anteriores, e um LET pode ter até 126 pares. Um nome só funciona dentro do seu próprio LET, e um LET dentro de outro pode voltar a usar um nome. Um nome pode também representar um bloco de células, como em =LET(linhas; B2:B9; SOMA(linhas)/CONTAR(linhas)).

## Perguntar sobre uma célula ou o livro

**CÉL** indica algo sobre uma célula. O primeiro argumento diz o quê: "endereço", "linha", "col", "conteúdo", "tipo", "formato" (como os números são mostrados, como "F2" para duas casas decimais, "P0" para uma percentagem, ou "D1" para uma data), "cor" (1 quando os números negativos são mostrados a cores), "parênteses" (1 quando os números positivos são mostrados entre parênteses), "prefixo" (a marca de um texto alinhado à esquerda, à direita ou ao centro), "proteger" (1 quando a célula está bloqueada), "largura" (a largura da coluna em carateres), e "nomeficheiro" (a pasta, o ficheiro e a folha, como /home/eu/[Orçamento.xlsx]Folha1; vazio até o livro ser guardado). **INFORMAÇÃO** indica dados sobre o programa e o livro: "diretório", "numficheiro" (quantas folhas são mostradas), "origem", "versãosO", "recalcular" (Automático ou Manual), "versão" e "sistema".

## Extrair valores de XML

**FILTERXML** recebe um texto que contém XML e um XPath, que é uma forma curta de dizer que partes quer, e devolve os valores que encontra. =FILTERXML(A1; "//item/price") devolve todos os preços do texto em A1, um debaixo do outro. Use "/shop/item[2]/name" para o segundo item, "//item[@id='b']/name" para o item cujo id é b, ou "count(//item)" para saber quantos há. Se o texto não for XML válido, ou o caminho não for um XPath, o resultado é #VALOR!. Se nada corresponder, é #N/D. XML que tenha um tipo de documento é recusado.
