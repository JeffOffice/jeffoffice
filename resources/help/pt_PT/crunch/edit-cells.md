# Escrever em células

<!-- keywords: barra de fórmulas expandida, barra de fórmulas alta, várias linhas, Ctrl+Shift+U, símbolo, tipo de letra de símbolos, carateres especiais, tecla de atalho para um símbolo, correção automática, aspas inteligentes, travessão, fração, ligação, endereço, palavra em negrito, parte de uma célula, texto formatado, formatar parte do texto, colorir uma palavra, escrever, introduzir, editar, alterar, célula, entrada, barra de fórmulas, F2, duplo clique, Tab, Esc, desistir, anular, refazer, eliminar, limpar, percentagem, moeda, dinheiro, data, hora, número, texto, apóstrofo, fórmula, igual, substituir, limite, carateres -->

Para colocar algo numa célula, selecione a célula e comece a escrever. O que escrever substitui o que a célula continha. Prima **Enter** para o manter, ou **Esc** para desistir e deixar a célula como estava.

## Três formas de começar

- **Escrever por cima da célula.** Selecione uma célula e escreva. O primeiro carácter que escrever inicia a entrada, e a célula mostra o que escreve à medida que avança.
- **Editar o que está na célula.** Prima **F2**, ou faça duplo clique na célula. A célula abre com o seu conteúdo, e o cursor fica no fim. Use as teclas de seta para se deslocar no texto.
- **Usar a barra de fórmulas.** Clique na barra de fórmulas, que está ao lado da Caixa de nome, e escreva aí. A célula mostra também o que escreve.

A barra de fórmulas tem uma só linha. Para uma fórmula longa ou uma célula com várias linhas de texto, aumente-a: prima **Ctrl+Shift+U**, clique na seta no extremo direito da barra, ou escolha **Expandir Barra de Fórmulas** no grupo **Mostrar** do separador **Ver**. Uma caixa de quatro linhas passa então a ocupar o lugar da barra. Mostra a mesma entrada, por isso pode escrever em qualquer uma das duas, e acompanha a célula que selecionar. Na caixa, **Enter** mantém a entrada, **Alt+Enter** inicia uma nova linha, e **Esc** desiste da entrada, como na barra. Prima **Ctrl+Shift+U** novamente, ou clique na seta, para voltar a uma linha. O JeffCrunch recorda a sua escolha da próxima vez que o iniciar. A caixa não colore os endereços das células numa fórmula, como o faz a barra de uma linha.

Quando escreve por cima de uma célula, uma tecla de seta termina a entrada e move a seleção. Quando edita o que está na célula, as teclas de seta deslocam-se no texto. Prima **F2** para mudar de um modo para o outro.

## Terminar a entrada

| Teclas | O que fazem |
| --- | --- |
| Enter | Mantém a entrada e desce (ou para onde indicar **Ficheiro > Opções > Edição**) |
| Shift+Enter | Mantém a entrada e move-se no sentido contrário |
| Ctrl+Enter | Coloca a entrada em todas as células selecionadas e mantém-se no mesmo sítio |
| Tab | Mantém a entrada e move-se para a direita |
| Shift+Tab | Mantém a entrada e move-se para a esquerda |
| Teclas de seta | Mantêm a entrada e movem uma célula (apenas quando escreveu por cima da célula) |
| Esc | Desiste da entrada |
| Alt+Enter | Inicia uma nova linha dentro da célula |
| Ctrl+; | Introduz a data de hoje (na entrada, quando a estiver a escrever) |
| Ctrl+Shift+; | Introduz a hora atual |
| Alt+Seta para baixo | Lista as palavras já existentes na coluna, e permite escolher uma |

**Ctrl+Enter** com várias células selecionadas coloca o que escreveu em todas elas. Uma fórmula é escrita para a célula em que escreveu, e nas restantes é lida como uma cópia dela seria: escrever **=A1** com o bloco E6:F7 selecionado dá **=B2** em F7. É um passo de Anular.

**Alt+Seta para baixo** numa célula lista, por ordem e uma única vez, as palavras das células acima e abaixo dela que não estejam separadas por uma célula vazia. Escolher uma delas escreve-a. Uma célula com uma lista própria mostra essa lista.

Em **Ficheiro > Opções > Edição**, escolha se **Enter** desce, vai para a direita, sobe, para a esquerda, ou não se move.

Se escrever em várias células ao longo de uma linha com **Tab**, e depois premir **Enter**, a seleção desce para a linha seguinte, na coluna onde começou. Se selecionar primeiro um bloco de células, **Enter** e **Tab** movem-se pelo bloco.

## Correção automática ao escrever

Quando escreve um espaço ou um sinal como um ponto depois de uma palavra, o JeffCrunch pode corrigir a palavra, à medida que a termina. Corrige erros comuns de escrita (como "teh" em vez de "the"), duas maiúsculas no início de uma palavra, uma letra minúscula que inicia uma frase ou um dia da semana, e um apóstrofo reto (passa a curvo). Também troca dois hífenes entre palavras por um travessão, e 1/2, 1/4 e 3/4 por ½, ¼ e ¾ quando a entrada tem palavras. Um número como 1/2 escrito sozinho continua a ser uma data ou uma fração, como sempre.

Cada correção é um passo próprio. Prima **{key:Undo}** logo a seguir a uma correção para anular apenas essa correção e manter o que escreveu. Nada é alterado numa fórmula: uma entrada que começa com um sinal de igual, ou com um sinal de mais ou de menos seguido de uma fórmula, fica como a escreveu. Um endereço na Web (como https://example.org) ou um endereço de correio eletrónico que seja a entrada inteira torna-se uma ligação na sua célula quando termina a entrada, se **Transformar endereços Web em hiperligações à medida que escreve** estiver ativado.

Ative ou desative estas opções em **Ficheiro > Opções > Revisão**. Uma palavra com erro ortográfico é assinalada enquanto escreve: veja [Ortografia](notes-links).

## Formatar parte do texto

Algumas palavras numa célula podem ter um aspeto diferente do resto. Por exemplo, uma palavra pode estar a negrito ou a vermelho.

1. Prima F2 para editar a célula (ou faça duplo clique nela).
2. Selecione as palavras que quer alterar, com Shift e as teclas de seta ou com o rato.
3. Use **Negrito**, **Itálico**, **Sublinhado**, **Rasurado**, **Tipo de Letra**, **Tamanho do Tipo de Letra** ou **Cor do Tipo de Letra** no separador **Base**, ou Ctrl+B, Ctrl+I e Ctrl+U.
4. Prima Enter.

Só as palavras selecionadas mudam. O resto da célula mantém o aspeto próprio da célula. Enquanto edita, a célula, a barra de fórmulas e a barra de fórmulas expandida mostram cada parte com o seu próprio aspeto. Uma fórmula, e uma entrada com mais de 20 000 carateres, são mostradas com um só aspeto até premir Enter. Se escrever ou eliminar palavras mais tarde, a formatação move-se com as palavras. Escolher um tipo de letra ou um tamanho sem palavras selecionadas altera a célula inteira, como sempre.

## A mini barra de ferramentas

Uma pequena barra com a formatação que mais usa aparece junto ao local onde trabalha, para não ter de subir ao friso. Nunca tira o teclado à célula: o que estava a escrever mantém-se onde estava.

- **Texto selecionado numa célula:** selecione palavras com o rato enquanto edita uma célula, e a barra aparece por cima delas. Tem as caixas de **tipo de letra** e **tamanho**, **Negrito**, **Itálico**, **Sublinhado**, **Aumentar Tamanho do Tipo de Letra**, **Diminuir Tamanho do Tipo de Letra** e **Cor do Tipo de Letra**. Alteram apenas as palavras selecionadas, tal como no friso.
- **Células selecionadas:** clique com o botão direito nas células, e a barra fica no topo do menu de atalho. Tem também **Cor de Preenchimento**, **Limites**, **Moeda**, **Estilo de Percentagem**, **Estilo de Vírgula**, **Aumentar Casas Decimais**, **Diminuir Casas Decimais**, **Unir e Centrar** e **Copiar Formatação**. São os comandos próprios do friso, e cada um é um único passo que pode anular.

A barra sobre o texto selecionado desvanece quando afasta o ponteiro, e desaparece quando está longe. Também desaparece quando escreve, prime Esc ou desloca a página. Para desativar a barra, desmarque **Mostrar a mini barra de ferramentas ao selecionar** na página **Geral** de **Ficheiro > Opções**; as outras aplicações do JeffOffice seguem essa escolha. O botão Análise Rápida que aparece por baixo de um intervalo selecionado não existe nesta versão.

As células que têm formatação dentro do texto vinda de outro programa mostram-na, mantêm-na e guardam-na de novo. Uma célula que altera mantém a sua formatação. A formatação dentro de um texto aplica-se ao texto, e não aos números ou às fórmulas. Uma cópia guardada como ficheiro .xls mais antigo ou como .ods mantém as palavras, e ao guardar o programa indica que a formatação dentro delas não é mantida.

## O que escreve torna-se

O JeffCrunch lê o que escreve de acordo com as definições do seu computador. O separador decimal, o separador de milhares, o símbolo monetário e a ordem do dia e do mês numa data vêm todos dessas definições. Um número que escreve numa célula sem formato próprio recebe o formato que o mostra da forma como o escreveu.

| Escreve | A célula contém | E mostra |
| --- | --- | --- |
| 1234,5 | o número 1234,5 | 1234,5 |
| 5% | o número 0,05 | 5% |
| 12,50 € | o número 12,5 | 12,50 € |
| 1 1/2 | o número 1,5 | 1 1/2 |
| 4/3/2025 | a data, como número de dias | 4/3/2025 |
| 22:30 | a hora, como parte de um dia | 22:30 |
| VERDADEIRO | o valor lógico verdadeiro | VERDADEIRO |
| #N/D | o erro #N/D | #N/D |
| =B2*2 | uma fórmula | o resultado da fórmula |
| qualquer outra coisa | texto | o texto |

Uma célula que já tem um formato próprio, como uma percentagem ou uma data, mantém-no. Uma célula cujo formato é **Texto** mantém tudo o que escrever como texto, exceto uma fórmula.

Para manter como texto algo que parece um número, como um código **007**, escreva primeiro um apóstrofo: **'007**. O apóstrofo não faz parte do texto. Ao editar a célula, volta a vê-lo.

## Fórmulas

Uma fórmula começa com um sinal de igual. Por exemplo, **=B2*2** duplica o número em B2. Escreva os nomes das funções em maiúsculas ou minúsculas; o JeffCrunch escreve-os em maiúsculas.

Os nomes das funções são sempre os ingleses, em todas as línguas: escreva **SUM**, e não o nome que a sua língua lhe dá. As marcas entre eles seguem as definições do seu computador. Quando o separador decimal é a vírgula, como em alemão e francês, separa os argumentos de uma função com ponto e vírgula e escreve uma vírgula num número: **=SUM(A1;A2)*0,5**. A barra de fórmulas e a tecla **F2** mostram as fórmulas da mesma forma. Quando o separador decimal é o ponto, separa os argumentos com vírgula: **=SUM(A1,A2)*0.5**. O ficheiro guarda sempre a forma que todos os programas leem, com vírgulas entre argumentos e pontos nos números, para que abra da mesma forma em qualquer lado.

Se uma fórmula tiver um erro, como um parêntese que nunca é fechado, o JeffCrunch indica o problema, e a entrada fica como a escreveu, com o cursor perto do erro, para que a possa corrigir. Nada é alterado até a fórmula estar correta.

Uma célula contém até 32 767 carateres, e uma fórmula até 8 192. O JeffCrunch avisa quando uma entrada é mais longa.

## Limpar células

Selecione as células e prima **Delete**. Isto limpa o que as células contêm e mantém os seus formatos, e é um passo que pode anular. O JeffCrunch limpa até 100 000 células de cada vez.

No separador **Base**, o botão **Limpar** tem um menu. **Limpar Tudo** esvazia as células, os seus formatos, as suas notas, os seus comentários (as conversas com respostas) e as suas ligações. Uma conversa com mais de 500 comentários é mantida, e o JeffCrunch indica-o, porque uma anulação não conseguiria repor os comentários que não leu. **Limpar Formatos** mantém o que as células contêm e repõe o formato simples. **Limpar Conteúdo** é o mesmo que **Delete**. **Limpar Comentários e Notas** retira apenas as notas e os comentários das células selecionadas. **Limpar Hiperligações** retira apenas as ligações, e as células mantêm o seu texto. Uma opção fica esbatida quando as células selecionadas não têm nada para limpar.

## Anular e Refazer

**{key:Undo}** anula a última alteração, e **{key:Redo}** volta a fazê-la. Também estão na barra de ferramentas rápida, no topo. Cada célula em que escreve é um passo, e cada limpeza também. Anular repõe a célula como estava: o seu valor, a sua fórmula, o seu formato e as fórmulas que dependem dela. O JeffCrunch recorda até 1000 passos, menos quando alteraram células em grande número, para nunca ocupar muita memória.

**Recuar vários passos de uma vez.** Na barra de ferramentas rápida, **Anular** e **Refazer** têm, cada um, uma seta ao lado. Clique na seta para ver os passos, do mais recente para o mais antigo (são listados até 100). Desloque o ponteiro para baixo na lista para indicar quantos passos pretende (a linha por baixo da lista diz, por exemplo, "Anular 3 ações"), e clique para os executar. Escolher o terceiro passo anula os três primeiros. Os passos mantêm a ordem, por isso Refazer os repõe da mesma forma.

## Repetir

**F4** repete o último comando sobre as células que estão selecionadas agora. Exemplo: coloque **A1** a negrito, selecione **C4:C9** e prima **F4**, e as células de C4:C9 ficam a negrito, num só passo que pode anular. Repetir funciona para formatação, estilos de célula, limpeza e inserção ou eliminação de linhas e colunas. A dica do botão, ou o comando **Repetir**, indica o que faria ("Repetir Negrito"). **Ctrl+Y** também repete, mas apenas quando não há nenhum passo para refazer (enquanto houver, **Ctrl+Y** é Refazer). Ao escrever uma fórmula, **F4** continua a alterar uma referência entre relativa e fixa, como antes. Os comandos que abrem uma caixa, e a escrita numa célula, não são repetidos.

## Enquanto o JeffCrunch calcula as fórmulas

Quando altera uma célula, o JeffCrunch calcula em segundo plano as fórmulas que dependem dela. A célula que alterou mostra logo o novo conteúdo, e as outras atualizam-se um pouco depois; a barra de estado diz **A calcular** até terminarem. Entretanto, pode continuar a escrever.

## O que não pode ser alterado

- Uma célula que faz parte de uma **fórmula matricial** ou de uma tabela de dados não pode ser alterada sozinha. Para criar uma fórmula matricial, selecione as células que deve preencher, escreva a fórmula e prima **Ctrl+Shift+Enter**. Uma só fórmula preenche então todas as células, e a barra de fórmulas a mostra entre chavetas, como **{=A1:A3*2}**. Para a alterar, selecione qualquer célula da matriz, prima **F2**, altere a fórmula e volte a premir **Ctrl+Shift+Enter**. Para a eliminar, selecione todas as suas células e prima **Delete**. Ambas as operações atuam sobre toda a matriz, num só passo de Anular. **F2** em qualquer célula de uma matriz abre a fórmula da matriz, e uma folha protegida ou um intervalo com palavra-passe recusa ou pede confirmação, como acontece com qualquer célula. Copiar uma matriz, ou parte dela, e preencher a partir de uma das suas células, dão os valores que ela mostra, e não uma fórmula.
- Numa **folha protegida**, uma célula bloqueada não pode ser alterada. Todas as células estão bloqueadas, a menos que o livro indique o contrário. O JeffCrunch avisa quando tenta fazê-lo. Para alterar a célula, escolha Desproteger Folha no separador Rever.
- A primeira linha de uma **tabela** contém os nomes das suas colunas. Escreva um novo nome numa dessas células para mudar o nome da coluna: as fórmulas que usam o nome antigo acompanham a alteração, e a tabela no ficheiro continua válida. Um nome que outra coluna já tem recebe um número no fim, um nome não pode estar vazio, e **Delete** não limpa essa linha.
- Um livro que não pôde ser lido por inteiro pode ser consultado, mas não pode ser alterado nem guardado.
- Uma função que o JeffCrunch ainda não tem deixa uma nova fórmula sem valor na célula; o livro pede ao programa que o abre a seguir para calcular a fórmula.
- A formatação, a ordenação, e a localização e substituição ficam para uma versão posterior. A inserção e eliminação, o recortar e colar, o preenchimento e os tamanhos de linhas e colunas estão em [Inserir e eliminar linhas, colunas e células](insert-delete), [Recortar, copiar e colar](clipboard), [Preencher células e somá-las](fill-sum), e [Alterar a largura das colunas e a altura das linhas](sizes).

## Inserir um símbolo

Clique em **Inserir > Símbolos > Símbolo** para abrir a caixa Símbolo. Escolha um carácter e clique em **Inserir**, ou faça duplo clique nele. Ele entra no cursor da entrada que está a escrever. Se não estiver a escrever, a entrada da própria célula abre com o símbolo acrescentado no fim, e **Enter** coloca-o na célula. Exemplo: com uma célula que contém a palavra *Total*, escolher o sinal do euro torna a entrada *Total€*. Os símbolos que usou por último aparecem primeiro na lista.

**Obter o carácter de um tipo de letra.** Escolha um tipo de letra na caixa **Tipo de letra** e depois o carácter. O carácter entra num trecho próprio, composto nesse tipo de letra, e o resto do texto da célula mantém o tipo de letra da célula. Exemplo: numa célula com a palavra *Total*, um visto escolhido num tipo de letra de símbolos dá *Total✓*, com apenas o visto nesse tipo de letra. Com **(texto normal)** escolhido, o tipo de letra da célula desenha o símbolo, por isso um símbolo que o tipo de letra não tenha aparece como um quadrado. Numa fórmula, entra apenas o carácter.

**Carateres especiais.** O separador **Carateres Especiais** lista o espaço e o hífen não separáveis, o hífen opcional, o travessão curto e longo, o espaço curto e longo, as aspas e a quebra opcional de largura nula, cada um com o seu nome. Faça duplo clique num deles para o colocar.

**Dar uma tecla de atalho a um símbolo.** Escolha um símbolo ou um carácter especial, clique em **Tecla de Atalho**, prima as teclas que pretende, como **Ctrl+Alt+Shift+J**, e clique em **OK**. As teclas passam então a colocar esse símbolo, da mesma forma que a caixa o faz. Deixe as teclas vazias e clique em **OK** para as retirar. O JeffCrunch avisa quando outro comando já usa essas teclas. O símbolo torna-se um comando, por isso também aparece em **Ficheiro > Opções > Personalizar > Teclado**, onde pode alterar as suas teclas (veja [Atalhos de teclado](keyboard)).

## Novos livros

Em **Ficheiro > Opções > Novos Livros**, escolha o tipo de letra, o tamanho do tipo de letra e o número de folhas com que todo o novo livro começa. Os livros que já tem não são alterados.
