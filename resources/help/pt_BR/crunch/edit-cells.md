# Digitar em células
<!-- keywords: barra de fórmulas expandida, barra de fórmulas alta, várias linhas, Ctrl+Shift+U, símbolo, fonte de símbolos, caracteres especiais, tecla de atalho para um símbolo, correção automática, aspas inteligentes, travessão, fração, link, endereço, palavra em negrito, parte de uma célula, texto formatado, formatar parte do texto, colorir uma palavra, digitar, digitação, entrada, Enter, editar, alterar, célula, entrada, barra de fórmulas, F2, clique duplo, Tab, Esc, desistir, desfazer, refazer, excluir, limpar, porcentagem, moeda, dinheiro, data, hora, número, texto, apóstrofo, fórmula, igual, substituir, limite, caracteres -->

Para colocar algo em uma célula, selecione a célula e comece a digitar. O que você digitar substitui o que a célula continha. Pressione **Enter** para confirmar, ou **Esc** para desistir da entrada e deixar a célula como estava.

## Três formas de começar

- **Digitar sobre a célula.** Selecione uma célula e digite. O primeiro caractere que você digitar inicia a entrada, e a célula mostra o que você digita à medida que escreve.
- **Editar o que está na célula.** Pressione **F2** ou clique duas vezes na célula. A célula abre com o seu conteúdo, e o cursor fica no final. Use as setas do teclado para se mover no texto.
- **Usar a barra de fórmulas.** Clique na barra de fórmulas, que fica ao lado da Caixa de Nome, e digite ali. A célula também mostra o que você digita.

A barra de fórmulas tem uma linha. Para uma fórmula longa ou uma célula com várias linhas de texto, aumente-a: pressione **Ctrl+Shift+U**, clique na seta no lado direito da barra, ou escolha **Expandir Barra de Fórmulas** no grupo **Mostrar** da guia **Exibir**. Uma caixa de quatro linhas passa então a ocupar o lugar da barra. Ela mostra a mesma entrada, então você pode digitar em qualquer uma das duas, e acompanha a célula que você selecionar. Na caixa, **Enter** confirma a entrada, **Alt+Enter** inicia uma nova linha, e **Esc** desiste da entrada, como na barra. Pressione **Ctrl+Shift+U** de novo, ou clique na seta, para voltar a uma linha. O JeffCrunch lembra sua escolha na próxima vez em que for iniciado. A caixa não colore os endereços de células em uma fórmula, como faz a barra de uma linha.

Ao digitar sobre uma célula, uma tecla de seta finaliza a entrada e move a seleção. Ao editar o que está na célula, as setas do teclado se movem no texto. Pressione **F2** para alternar entre um modo e outro.

## Finalizar a entrada

| Teclas | O que fazem |
| --- | --- |
| Enter | Confirma a entrada e move para baixo (ou para onde **Arquivo > Opções > Edição** indicar) |
| Shift+Enter | Confirma a entrada e move no sentido contrário |
| Ctrl+Enter | Coloca a entrada em todas as células selecionadas e permanece onde está |
| Tab | Confirma a entrada e move para a direita |
| Shift+Tab | Confirma a entrada e move para a esquerda |
| Teclas de seta | Confirmam a entrada e movem uma célula (somente quando você digitou sobre a célula) |
| Esc | Desiste da entrada |
| Alt+Enter | Inicia uma nova linha dentro da célula |
| Ctrl+; | Insere a data de hoje (na entrada, quando você está digitando uma) |
| Ctrl+Shift+; | Insere a hora atual |
| Alt+Seta para baixo | Lista as palavras já existentes na coluna e permite escolher uma |

**Ctrl+Enter** com várias células selecionadas coloca o que você digitou em todas elas. Uma fórmula é escrita para a célula em que você digitou, e em cada uma das outras ela se comporta como uma cópia dela se comportaria: digitar **=A1** com o bloco E6:F7 selecionado resulta em **=B2** em F7. É uma etapa do Desfazer.

**Alt+Seta para baixo** em uma célula lista, em ordem e uma única vez cada, as palavras das células acima e abaixo dela que não estão separadas por uma célula vazia. Escolher uma palavra a digita. Uma célula com lista própria mostra essa lista.

Em **Arquivo > Opções > Edição**, escolha se **Enter** move para baixo, para a direita, para cima ou para a esquerda, ou se não move.

Se você digitar em várias células de uma linha com **Tab** e depois pressionar **Enter**, a seleção desce para a linha seguinte, na coluna em que você começou. Se antes você selecionar um bloco de células, **Enter** e **Tab** percorrem o bloco.

## Correção automática enquanto você digita

Quando você digita um espaço ou um sinal como um ponto depois de uma palavra, o JeffCrunch pode corrigir a palavra assim que você a termina. Ele corrige erros comuns de digitação (como "teh" em vez de "the"), duas letras maiúsculas no início de uma palavra, uma letra minúscula que inicia uma frase ou um dia da semana, e uma aspa reta (ela vira uma aspa curva). Também troca dois hífens entre palavras por um travessão, e 1/2, 1/4 e 3/4 por ½, ¼ e ¾ quando a entrada tem palavras. Um número como 1/2 digitado sozinho continua sendo data ou fração, como sempre.

Cada correção é uma etapa própria. Pressione **{key:Undo}** logo após uma correção para desfazer apenas aquela correção e manter o que você digitou. Nada é alterado em uma fórmula: uma entrada que começa com sinal de igual, ou com sinal de mais ou de menos seguido de uma fórmula, permanece como você digitou. Um endereço na web (como https://example.org) ou um endereço de e-mail que seja a entrada inteira se torna um link na célula ao confirmar a entrada, se **Transformar endereços da web em links conforme você digita** estiver ativado.

Ative ou desative essas opções em **Arquivo > Opções > Revisão de Texto**. Uma palavra com erro de ortografia é marcada enquanto você digita: veja [Ortografia](notes-links).

## Formatar parte do texto

Algumas palavras de uma célula podem aparecer diferentes do restante. Por exemplo, uma palavra pode estar em negrito ou em vermelho.

1. Pressione F2 para editar a célula (ou clique duas vezes nela).
2. Selecione as palavras que quer alterar, com Shift e as teclas de seta, ou com o mouse.
3. Use **Negrito**, **Itálico**, **Sublinhado**, **Tachado**, **Fonte**, **Tamanho da Fonte** ou **Cor da Fonte** na guia **Página Inicial**, ou use Ctrl+B, Ctrl+I e Ctrl+U.
4. Pressione Enter.

Só as palavras selecionadas mudam. O restante da célula mantém a aparência própria da célula. Durante a edição, a célula, a barra de fórmulas e a barra de fórmulas expandida mostram cada parte com a sua aparência. Uma fórmula, e uma entrada com mais de 20.000 caracteres, aparecem com uma única aparência até você pressionar Enter. Se você digitar ou apagar palavras depois, a formatação acompanha as palavras. Escolher uma fonte ou um tamanho sem nenhuma palavra selecionada altera a célula inteira, como sempre.

## A minibarra de ferramentas

Uma pequena barra com a formatação que você mais usa aparece perto de onde você trabalha, para que você não precise ir até a faixa de opções. Ela nunca tira o teclado da célula: o que você estava digitando continua onde estava.

- **Texto selecionado em uma célula:** selecione palavras com o mouse enquanto edita uma célula, e a barra aparece acima delas. Ela tem as caixas de **fonte** e de **tamanho**, **Negrito**, **Itálico**, **Sublinhado**, **Aumentar Tamanho da Fonte**, **Diminuir Tamanho da Fonte** e **Cor da Fonte**. Elas alteram apenas as palavras selecionadas, do mesmo modo que na faixa de opções.
- **Células selecionadas:** clique com o botão direito nas células, e a barra fica no topo do menu de atalho. Ela também tem **Cor de Preenchimento**, **Bordas**, **Moeda**, **Estilo de Porcentagem**, **Estilo de Vírgula**, **Aumentar Casas Decimais**, **Diminuir Casas Decimais**, **Mesclar e Centralizar** e **Copiar formatação**. São os próprios comandos da faixa de opções, e cada um é uma única etapa que você pode desfazer.

A barra sobre o texto selecionado se apaga conforme você afasta o ponteiro dela, e desaparece quando o ponteiro está longe. Ela também desaparece quando você digita, pressiona Esc ou rola a tela. Para desativar a barra, desmarque **Mostrar minibarra de ferramentas ao selecionar** na página **Geral** de **Arquivo > Opções**; os outros aplicativos do JeffOffice também seguem essa escolha. O botão de Análise Rápida que aparece sob um intervalo selecionado não está disponível nesta versão.

Células que têm formatação dentro do texto vindo de outro programa mostram essa formatação, a mantêm e a gravam de volta. Uma célula que você altera mantém a sua formatação. A formatação dentro de um texto se aplica ao texto, não a números ou fórmulas. Uma cópia salva como arquivo .xls mais antigo ou como .ods mantém as palavras, e ao salvar o programa informa que a formatação dentro delas não é mantida.

## O que você digita se torna

O JeffCrunch interpreta o que você digita de acordo com as configurações do seu computador. O separador decimal, o separador de milhares, o símbolo monetário e a ordem do dia e do mês em uma data vêm dessas configurações. Um número digitado em uma célula que não tem formato próprio recebe o formato que o exibe da maneira como você o digitou.

| Você digita | A célula guarda | E mostra |
| --- | --- | --- |
| 1234,5 | o número 1234,5 | 1234,5 |
| 5% | o número 0,05 | 5% |
| R$ 12,50 | o número 12,5 | R$ 12,50 |
| 1 1/2 | o número 1,5 | 1 1/2 |
| 3/4/2025 | a data, como número de dias | 3/4/2025 |
| 22:30 | a hora, como fração de um dia | 22:30 |
| VERDADEIRO | o valor lógico verdadeiro | VERDADEIRO |
| #N/D | o erro #N/D | #N/D |
| =B2*2 | uma fórmula | o resultado da fórmula |
| qualquer outra coisa | texto | o texto |

Uma célula que já tem um formato próprio, como porcentagem ou data, mantém esse formato. Uma célula cujo formato é **Texto** mantém tudo o que você digita como texto, exceto uma fórmula.

Para manter como texto algo que parece um número, como um código **007**, digite um apóstrofo antes: **'007**. O apóstrofo não faz parte do texto. Quando você edita a célula, ele aparece novamente.

## Fórmulas

Uma fórmula começa com sinal de igual. Por exemplo, **=B2*2** dobra o número em B2. Digite os nomes das funções em maiúsculas ou minúsculas; o JeffCrunch as escreve em maiúsculas.

Os nomes das funções são sempre os em inglês, em todos os idiomas: digite **SUM**, e não o nome que o seu idioma dá a ela. Os sinais entre eles seguem as configurações do seu computador. Onde o separador decimal é a vírgula, como no alemão e no francês, você separa os argumentos de uma função com ponto e vírgula e escreve vírgula em um número: **=SUM(A1;A2)*0,5**. A barra de fórmulas e a tecla **F2** mostram as fórmulas do mesmo modo. Onde o separador decimal é o ponto, você separa os argumentos com vírgula: **=SUM(A1,A2)*0.5**. O arquivo sempre guarda a forma que todos os programas leem, com vírgulas entre argumentos e pontos nos números, para que abra igual em qualquer lugar.

Se uma fórmula tiver um erro, como um parêntese que nunca é fechado, o JeffCrunch informa o problema, a entrada permanece como você digitou, com o cursor perto do erro, para que você possa corrigi-lo. Nada é alterado até que a fórmula esteja correta.

Uma célula guarda até 32.767 caracteres, e uma fórmula até 8.192. O JeffCrunch avisa quando uma entrada é maior que isso.

## Limpar células

Selecione as células e pressione **Delete**. Isso limpa o que as células contêm e mantém os formatos delas, e é uma etapa que você pode desfazer. O JeffCrunch limpa até 100.000 células de uma vez.

Na guia **Página Inicial**, o botão **Limpar** tem um menu. **Limpar Tudo** esvazia as células, suas formatações, suas anotações, seus comentários (as discussões com respostas) e seus links. Uma discussão com mais de 500 comentários é mantida, e o JeffCrunch informa isso, porque um Desfazer não conseguiria trazer de volta os comentários que ele não leu. **Limpar Formatos** mantém o que as células contêm e restaura o formato simples. **Limpar Conteúdo** é o mesmo que **Delete**. **Limpar Comentários e Anotações** remove apenas as anotações e os comentários das células selecionadas. **Limpar Hiperlinks** remove apenas os links, e as células mantêm o texto. Uma opção fica esmaecida quando as células selecionadas não têm nada para ela limpar.

## Desfazer e Refazer

**{key:Undo}** desfaz a última alteração, e **{key:Redo}** a refaz. Os dois também estão na barra de ferramentas de acesso rápido, no topo. Cada célula em que você digita é uma etapa, e cada limpeza também. Desfazer devolve a célula ao estado anterior: seu valor, sua fórmula, seu formato e as fórmulas que dependem dela. O JeffCrunch guarda até 1.000 etapas, menos quando elas alteraram muitíssimas células, para nunca usar muita memória.

**Voltar várias etapas de uma vez.** Na barra de ferramentas de acesso rápido, **Desfazer** e **Refazer** têm, cada um, uma seta ao lado. Clique na seta para ver as etapas, da mais recente para a mais antiga (são listadas até 100). Mova o ponteiro para baixo na lista para marcar quantas etapas você quer (a linha sob a lista diz, por exemplo, "Desfazer 3 ações"), e clique para executá-las. Escolher a terceira etapa desfaz as três primeiras. As etapas permanecem em ordem, então Refazer as traz de volta do mesmo modo.

## Repetir

**F4** repete o seu último comando nas células que estão selecionadas agora. Exemplo: deixe **A1** em negrito, selecione **C4:C9** e pressione **F4**; as células de C4:C9 ficam em negrito, em uma única etapa que você pode desfazer. Repetir funciona para formatação, estilos de célula, limpeza e inserção ou exclusão de linhas e colunas. A dica do botão, ou o comando **Repetir**, indica o que ele faria ("Repetir Negrito"). **Ctrl+Y** também repete, mas somente quando não há etapa para refazer (enquanto há uma, **Ctrl+Y** é Refazer). Enquanto você digita uma fórmula, **F4** ainda altera uma referência entre relativa e fixa, como antes. Comandos que abrem uma caixa e a digitação em uma célula não são repetidos.

## Enquanto o JeffCrunch calcula as fórmulas

Quando você altera uma célula, o JeffCrunch recalcula em segundo plano as fórmulas que dependem dela. A célula alterada mostra o novo conteúdo imediatamente, e as outras células são atualizadas um instante depois; a barra de status mostra **Calculando** até que terminem. Você pode continuar digitando nesse meio-tempo.

## O que não pode ser alterado

- Uma célula que faz parte de uma **fórmula de matriz** ou de uma tabela de dados não pode ser alterada isoladamente. Para criar uma fórmula de matriz, selecione as células que ela deve preencher, digite a fórmula e pressione **Ctrl+Shift+Enter**. Uma única fórmula preenche então todas as células, e a barra de fórmulas a mostra entre chaves, como **{=A1:A3*2}**. Para alterá-la, selecione qualquer célula da matriz, pressione **F2**, altere a fórmula e pressione **Ctrl+Shift+Enter** de novo. Para excluí-la, selecione todas as suas células e pressione **Delete**. As duas operações valem para a matriz inteira, em uma única etapa do Desfazer. F2 em qualquer célula de uma matriz abre a fórmula da matriz, e uma planilha protegida ou um intervalo com senha recusa ou pede confirmação, como para qualquer célula. Copiar uma matriz, ou parte dela, e preencher a partir de uma de suas células, resultam nos valores que ela mostra, e não em uma fórmula.
- Em uma **planilha protegida**, uma célula bloqueada não pode ser alterada. Toda célula é bloqueada, a menos que a pasta de trabalho diga o contrário. O JeffCrunch avisa quando você tenta. Para alterar a célula, escolha Desproteger Planilha na guia Revisão.
- A primeira linha de uma **tabela** contém os nomes das suas colunas. Digite um novo nome em uma dessas células para renomear a coluna: as fórmulas que usam o nome antigo acompanham a mudança, e a tabela no arquivo continua válida. Um nome que outra coluna já tem recebe um número depois, um nome não pode ficar vazio, e **Delete** não limpa essa linha.
- Uma pasta de trabalho que não pôde ser lida por completo pode ser consultada, mas não pode ser alterada nem salva.
- Uma função que o JeffCrunch ainda não tem deixa uma nova fórmula sem valor na célula; a pasta de trabalho pede ao programa que a abre em seguida para calcular a fórmula.
- Formatação, classificação e localizar e substituir virão em uma versão futura. Inserir e excluir, recortar e colar, preencher e os tamanhos de linhas e colunas estão em [Inserir e excluir linhas, colunas e células](insert-delete), [Recortar, copiar e colar](clipboard), [Preencher células e somá-las](fill-sum) e [Alterar a largura das colunas e a altura das linhas](sizes).

## Inserir um símbolo

Clique em **Inserir > Símbolos > Símbolo** para abrir a caixa Símbolo. Escolha um caractere e clique em **Inserir**, ou clique duas vezes nele. Ele é colocado no cursor da entrada que você está digitando. Se você não estiver digitando, a própria entrada da célula abre com o símbolo acrescentado ao final, e **Enter** o coloca na célula. Exemplo: com uma célula contendo a palavra *Total*, escolher o sinal de euro resulta na entrada *Total€*. Os símbolos usados por último aparecem listados primeiro.

**Pegar o caractere de uma fonte.** Escolha uma fonte na caixa **Fonte** e, em seguida, o caractere. O caractere entra em um trecho próprio, definido nessa fonte, e o restante do texto da célula mantém a fonte da célula. Exemplo: em uma célula com *Total*, um símbolo de marca de verificação escolhido em uma fonte de símbolos resulta em *Total✓*, com somente a marca naquela fonte. Com **(texto normal)** escolhido, a fonte da célula desenha o símbolo, então um símbolo que a fonte não tem aparece como um quadrado. Em uma fórmula, só o caractere é inserido.

**Caracteres especiais.** A guia **Caracteres Especiais** lista o espaço e o hífen não separáveis, o hífen opcional, o travessão curto e o longo, os espaços curto e longo, as aspas, e a quebra opcional sem largura, cada um com o seu nome. Clique duas vezes em um deles para inseri-lo.

**Dar uma tecla de atalho a um símbolo.** Escolha um símbolo ou um caractere especial, clique em **Tecla de Atalho**, pressione as teclas que deseja, como **Ctrl+Alt+Shift+J**, e clique em **OK**. As teclas passam então a inserir esse símbolo, do mesmo modo que a caixa faz. Deixe as teclas vazias e clique em **OK** para removê-las. O JeffCrunch informa quando outro comando já usa essas teclas. O símbolo se torna um comando, por isso também aparece em **Arquivo > Opções > Personalizar > Teclado**, onde você pode alterar as teclas (veja [Atalhos de teclado](keyboard)).

## Novas pastas de trabalho

Em **Arquivo > Opções > Novas Pastas de Trabalho**, escolha a fonte, o tamanho da fonte e o número de planilhas com que toda nova pasta de trabalho começa. As pastas de trabalho que você já tem não são alteradas.
