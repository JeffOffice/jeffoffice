# Tabelas dinâmicas
<!-- keywords: outro arquivo, outra pasta de trabalho, fonte externa, fórmulas de lista, campo calculado, item calculado, ordem de cálculo, campo de fórmula, páginas de filtro do relatório, tabela dinâmica, detalhar, subir nível, inserir tabela dinâmica, criar, fazer, selecionar, mover tabela dinâmica, getpivotdata, gerar getpivotdata, atualizar, atualizar tudo, alterar fonte de dados, lista de campos, campos, linhas, colunas, valores, filtros, filtro de relatório, total geral, subtotal, layout, compacto, estrutura de tópicos, tabular, limpar, configurações do campo de valor, soma, contagem, média, mostrar valores como, porcentagem do total, diferença, total acumulado, formato de número, configurações do campo, classificar, filtrar, primeiros, agrupar, desagrupar, datas, meses, anos, expandir, recolher, opções, estilo, linhas alternadas, linhas em branco, repetir rótulos, atualizar ao abrir o arquivo, gráfico dinâmico, segmentação de dados, linha do tempo, mostrar detalhes, detalhar, linhas por trás de um valor -->

Uma tabela dinâmica é um pequeno relatório feito a partir de uma lista longa. A lista tem uma linha para cada venda, por exemplo; o relatório soma as vendas por região e por mês. Você não escreve nenhuma fórmula. Você diz quais colunas da lista ficam na lateral, quais ficam no topo e qual delas é somada, e o relatório se preenche sozinho.

## Um exemplo

Aqui está uma lista nas células A1 a C7. Cada linha é uma venda.

| Região | Mês | Valor |
|---|---|---|
| Leste | Jan | 10 |
| Leste | Jan | 5 |
| Leste | Fev | 20 |
| Oeste | Jan | 7 |
| Oeste | Fev | 3 |
| Oeste | Fev | 4 |

Uma tabela dinâmica com **Região** na lateral, **Mês** no topo e a soma de **Valor** no meio fica assim.

| Soma de Valor | Mês | | |
|---|---|---|---|
| Região | Jan | Fev | Total Geral |
| Leste | 15 | 20 | 35 |
| Oeste | 7 | 7 | 14 |
| Total Geral | 22 | 27 | 49 |

Leste em janeiro é 15 porque as duas linhas de Leste de janeiro, 10 e 5, são somadas. A coluna Total Geral soma cada linha, a linha Total Geral soma cada coluna, e a célula do canto soma tudo.

As palavras usadas aqui:

- **Campo** é uma coluna da lista. Região, Mês e Valor são campos.
- **Linhas**, **Colunas** e **Valores** são os três lugares onde um campo pode ficar. Um campo em Linhas gera uma linha para cada um de seus itens diferentes; um campo em Colunas gera uma coluna para cada um; um campo em Valores é o que é somado. Um quarto lugar, **Filtros**, guarda um campo que deixa de fora as linhas que você não escolhe.
- Um **cache** (o cache da tabela dinâmica) é uma cópia da sua lista que a tabela dinâmica guarda dentro do arquivo, para mostrar os totais sem precisar consultar as células. O relatório é calculado a partir do cache, e não das células, por isso não muda quando as células mudam. **Atualizar** copia as células para o cache novamente.

## Criar uma tabela dinâmica

1. Clique em uma célula da lista ou selecione as células que você quer usar. A lista precisa de uma linha com nomes acima dos dados.
2. Escolha **Inserir** e depois **Tabela Dinâmica**.
3. A caixa mostra as células em que estão os dados. Altere-as se não estiverem certas. Você também pode digitar o nome de uma tabela. Para usar uma lista que está em outro arquivo, escolha **Um intervalo em outro arquivo**, selecione o arquivo com **Procurar** e digite o intervalo, ou o nome de uma tabela ou de um nome que você criou nesse arquivo, como `Planilha1!A1:D100`. O JeffCrunch lê pastas de trabalho (`.xlsx`, `.xlsm`, `.xls` e `.ods`) e arquivos `.csv`.
4. Escolha onde a tabela dinâmica vai ficar: **Uma nova planilha** (o padrão) ou uma célula desta planilha ou de outra. Escolha um lugar onde não haja nada, porque a tabela vazia ocupa cerca de dezoito linhas e três colunas.
5. Escolha **OK**. A tabela começa vazia, e o painel **Campos da Tabela Dinâmica** se abre. Marque os campos que você quer: um campo de números é somado, e qualquer outro vira uma linha. Depois, mova os campos para as caixas, como explicam as próximas seções.

Quando os dados estão em outro arquivo, a tabela dinâmica mantém uma cópia deles, e assim a tabela funciona e é salva sem esse arquivo. Veja Dados em outro arquivo, adiante.

Uma nova planilha é uma etapa própria do Desfazer, e a tabela também. Ao salvar como .xlsx, a tabela é gravada do jeito que o programa original grava uma, por isso ela abre lá como tabela dinâmica. Uma cópia salva como .xls ou .ods mantém em suas células os números que a tabela mostra, mas não a tabela em si, e ao salvar o programa avisa você disso.

## GETPIVOTDATA: ler um número de uma tabela dinâmica

`GETPIVOTDATA` informa o número que uma tabela dinâmica mostra para os valores, linhas e colunas que você indicar. Para o exemplo acima:

`=GETPIVOTDATA("Soma de Valor"; $E$3; "Região"; "Leste"; "Mês"; "Jan")` resulta em 15.

- O primeiro argumento é o nome do valor, como a tabela o mostra (por exemplo Soma de Valor). O nome do campo que é somado (Valor) também funciona.
- O segundo argumento é qualquer célula da tabela dinâmica.
- Depois vêm pares de um campo e um de seus itens. Se você indicar apenas Região e Leste, obtém o total de Leste, 35. Se não indicar nada, obtém o total geral, 49. Os campos indicados precisam ser os primeiros campos das linhas, ou os primeiros campos das colunas, na ordem.
- Se a tabela não mostrar o número, a célula exibe `#REF!`.

Quando você clica em um valor de uma tabela dinâmica enquanto digita uma fórmula, o JeffCrunch escreve essa fórmula para você, para que ela continue lendo o número certo depois que a tabela for reorganizada. Para desativar isso, escolha **Opções** na guia **Tabela Dinâmica** e desmarque a caixa de seleção sobre GETPIVOTDATA.

## O que o JeffCrunch faz com uma tabela dinâmica

Uma tabela dinâmica em uma pasta de trabalho é mostrada como foi salva. Se você não alterar nada nela, o arquivo é salvo com a tabela dinâmica exatamente como estava. Quando você a atualiza ou altera, o JeffCrunch calcula o relatório novamente, coloca os números novos nas células e grava a tabela dinâmica de volta, de modo que o programa que a criou a abra sem reclamar.

O JeffCrunch calcula tabelas dinâmicas que somam, contam, calculam médias e assim por diante, que agrupam datas e números, e que mostram valores como porcentagem, diferença ou total acumulado. Uma tabela dinâmica que mostra um valor como classificação ou como porcentagem de um item pai, que tem grupos de itens criados manualmente, ou que usa um modelo de dados é mostrada e mantida como foi salva, e os comandos informam que não é possível alterá-la.

Clique em qualquer célula de uma tabela dinâmica. A guia **Tabela Dinâmica** aparece.

## Atualizar

**Atualizar** lê as células a partir das quais a tabela dinâmica foi feita e calcula o relatório novamente. Os itens novos são acrescentados depois dos que já existem; os itens que não existem mais são retirados. As larguras das colunas e o layout que você escolheu continuam como estavam. **Atualizar Tudo**, na guia **Dados** e na guia **Tabela Dinâmica**, faz o mesmo para todas as tabelas dinâmicas da pasta de trabalho.

Se o relatório fosse crescer sobre células que contêm algo, o JeffCrunch não atualiza. Ele informa quais células estão no caminho. Limpe-as ou mova a tabela dinâmica e atualize de novo.

**Desfazer** desfaz uma atualização em uma só etapa.

## Alterar fonte de dados

**Alterar Fonte de Dados** pede as células em que está a lista, incluindo a primeira linha de nomes. Digite-as como `Planilha1!A1:D100`, ou digite o nome de uma tabela ou de um nome que você criou. O JeffCrunch lê essas células e calcula o relatório novamente. Se um campo da lista tiver o mesmo nome nas novas células, a posição dele no relatório se mantém.

Você também pode apontar a tabela para um intervalo em outro arquivo. Na caixa, escolha **Um intervalo em outro arquivo**, selecione o arquivo e digite o intervalo nele. Escolher **Um intervalo nesta pasta de trabalho** aponta a tabela de volta para células daqui. Cada uma dessas alterações é uma etapa do Desfazer.

## Dados em outro arquivo

Uma tabela dinâmica feita a partir de outro arquivo mantém os dados de que foi feita dentro desta pasta de trabalho, por isso você pode abrir, alterar e salvar a pasta de trabalho quando o outro arquivo não estiver mais disponível. **Atualizar** lê o outro arquivo novamente. Se o arquivo foi movido, está ausente, é grande demais, não é uma pasta de trabalho ou não tem mais o intervalo, a tabela mantém os dados que tinha, e uma mensagem informa que o arquivo não pôde ser lido. Um arquivo que está em outro computador da sua rede não é lido até que você o escolha em **Alterar Fonte de Dados**. Cada atualização lê cada arquivo uma vez, e no máximo 32 arquivos, 1 GB e 30 segundos no total; uma tabela além desse limite mantém seus dados.

Se uma pasta de trabalho indica que a tabela deve ser lida novamente ao ser aberta, e os dados da tabela estão em outro arquivo, o JeffCrunch pergunta antes, do mesmo modo que faz para os vínculos com outras pastas de trabalho. Até você dizer sim, nenhum arquivo é lido.

Uma pasta de trabalho salva como .xlsx guarda onde está o arquivo. Escolher o arquivo na caixa grava seu endereço completo. Uma pasta de trabalho feita por outro programa, cuja tabela aponta para um arquivo por um caminho curto, como `Preços.xlsx`, mantém esse caminho, e o JeffCrunch procura o arquivo na mesma pasta da pasta de trabalho. Quando você usa **Salvar Como** para salvar a pasta de trabalho em outra pasta, um caminho assim é reescrito para que continue indicando o mesmo arquivo. Atualizar não segue os vínculos que o outro arquivo tem com outros arquivos.

## Limpar

**Limpar** tem duas opções. **Limpar Filtros** remove todos os filtros e mostra todos os itens de novo. **Limpar Tudo** retira todos os campos do relatório e o deixa vazio, pronto para ser montado de novo.

## Detalhar e subir nível

## Páginas de Filtro do Relatório

Um filtro fica acima de uma tabela dinâmica e permite ver um item de cada vez, como um mês. **Mostrar Páginas de Filtro do Relatório**, na guia **Tabela Dinâmica**, cria uma página para cada item de uma só vez. Cada página é uma nova planilha, com o nome do item, e com sua própria cópia da tabela. O filtro de cada cópia é definido para esse item. Se a tabela tiver mais de um filtro, você escolhe qual usar. Um único **Desfazer** remove todas as páginas.

Quando um relatório tem mais de um campo nas linhas, um item do primeiro campo pode ser aberto ou fechado. Clique na célula com o nome do item e escolha **Subir Nível** para fechá-lo: as linhas do próximo campo abaixo dele são ocultadas e só o total permanece. **Detalhar** o abre de novo. Um item do último campo não tem nada abaixo dele. Cada ação é um **Desfazer**.

## Classificar e filtrar a partir do relatório

Clique no nome de um item do relatório (um nome na lateral ou no topo, ou o título de um campo na lateral) e escolha **Classificar de A a Z** ou **Classificar de Z a A** para colocar os itens desse campo em ordem. Clique em um número de uma coluna **Total Geral** para colocar as linhas em ordem pelo valor dessa coluna. As células nunca são classificadas uma a uma: o relatório é calculado novamente na nova ordem, como uma etapa do **Desfazer**. Para classificar por um valor de outra coluna, abra **Configurações do Campo**. Se você clicar em um lugar que não é um item, o JeffCrunch informa o que deve ser clicado.

**Filtrar** na guia Dados, com o cursor sobre um item, abre **Configurações do Campo** para esse campo, onde estão os filtros. Não é aplicado nenhum filtro às células da planilha.

## Selecionar e mover

**Selecionar** na guia **Tabela Dinâmica** seleciona uma parte do relatório: **Tabela Dinâmica Inteira**, **Valores** (os números) ou **Rótulos** (os nomes na lateral; se o relatório não tiver nomes na lateral, os nomes no topo). **Mover Tabela Dinâmica…** pede uma célula na mesma planilha e desenha o relatório de novo com a primeira célula ali. As células que ele deixa são esvaziadas. Fórmulas que apontam para as células do relatório as acompanham, como acontece ao recortar e colar. Se o novo lugar tiver algo, o JeffCrunch não move o relatório e informa isso. Um único **Desfazer** o devolve ao lugar anterior.

## O painel de campos

**Lista de Campos**, na guia **Tabela Dinâmica**, abre o painel **Campos da Tabela Dinâmica**. Ele lista os campos da lista com uma caixa ao lado de cada um e, abaixo, os quatro lugares: **Filtros**, **Colunas**, **Linhas** e **Valores**.

- Marque um campo para acrescentá-lo. Um campo que tem apenas números vai para **Valores** e é somado; qualquer outro vai para **Linhas**.
- Desmarque um campo para retirá-lo de todos os lugares.
- Clique em um campo em um dos quatro lugares e escolha **Mover Para** para colocá-lo em outro. As opções **Mover para Cima** e **Mover para Baixo** mudam sua ordem dentro do lugar, e **Remover Campo** o tira dali.
- Com mais de um valor, uma linha chamada **Valores** aparece em **Colunas**. Mova-a para **Linhas** para colocar os valores na lateral.
- **Configurações do Campo de Valor** (um clique duplo em um valor, ou o botão) define o nome que o relatório mostra para o valor e como ele é totalizado: **Soma**, **Contagem**, **Contagem de Números**, **Média**, **Máx**, **Mín**, **Produto**, **DesvPad** e **DesvPadp** (o desvio padrão de uma amostra, ou de todos os valores), e **Var** e **VarP** (a variância dos mesmos). Também define como o valor é mostrado e seu formato de número. Veja a próxima seção.
- **Configurações do Campo** (um clique duplo em um campo em Filtros, Colunas ou Linhas, ou o botão) define um campo. Veja "Configurações do Campo".

Cada alteração é uma etapa do **Desfazer**.

## Mostrar valores como, e o formato de número de um valor

Em **Configurações do Campo de Valor**, **Mostrar valores como** altera o que uma célula do relatório mostra.

- **% do Total Geral**: a célula dividida pelo total de todo o relatório. No exemplo, Leste em janeiro é 15 de 49, o que dá 30,6%.
- **% do Total da Coluna** e **% do Total da Linha**: a célula dividida pelo total de sua coluna ou de sua linha.
- **Índice**: como a célula se compara com o que sua linha e sua coluna dariam se os dados estivessem distribuídos igualmente. Um número acima de 1 significa mais do que a parcela igual.
- **Diferença De**, **% De** e **% da Diferença De**: a célula comparada com outro item de um campo. Escolha o **Campo base** (um campo em Linhas ou Colunas) e o **Item base** (um de seus itens, ou o anterior ou o seguinte). Por exemplo, com Mês como campo base e Jan como item base, fevereiro mostra quanto ele é a mais ou a menos que janeiro. O próprio item base fica vazio em uma diferença, e é 100% em **% De**.
- **Total Acumulado Em**: cada célula soma as células anteriores ao longo do campo base.
- **Classificar do Menor para o Maior** e **Classificar do Maior para o Menor**: cada célula mostra sua posição, 1, 2, 3 e assim por diante, entre as células do campo base na mesma linha ou coluna. A posição 1 é o menor número, ou o maior.
- **% do Total da Linha Pai** e **% do Total da Coluna Pai**: cada célula mostra que parte de seu pai ela é. O pai de um item é o item um nível acima, como o ano que contém um mês. Um item sem pai é mostrado como parte do total geral.

**Formato de número** aceita um código de formato, como `0,00`, `#.##0` ou `0,0%`. Deixe-o vazio para manter o formato que as células já têm. Um valor mostrado como porcentagem recebe `0,00%`, a menos que você escolha um formato. As células do relatório assumem o formato de imediato. **Desfazer** o desfaz junto com os números.

## Configurações do Campo

Selecione um campo nas caixas **Filtros**, **Colunas** ou **Linhas** e escolha **Configurações do Campo** na guia **Tabela Dinâmica** (ou dê um clique duplo sobre ele).

- **Nome personalizado** altera o nome que o relatório mostra para o campo.
- **Subtotais**: **Automático** mostra um total para cada grupo do campo; **Nenhum** não mostra.
- **Mostrar rótulos de itens em**: formato compacto, de estrutura de tópicos ou tabular, como em Layout do Relatório.
- **Inserir uma linha em branco após cada item** coloca uma linha vazia depois de cada grupo.
- **Repetir rótulos de itens** mostra o nome de um item externo em cada linha de seu grupo (formatos de estrutura de tópicos e tabular).
- **Classificar**: manter a ordem em que os itens estão (manual), ou classificar de A a Z ou de Z a A pelos rótulos. **Do menor para o maior por um valor** e **Do maior para o menor por um valor** classificam os itens pelos números de um campo de valor. O relatório mantém a classificação quando os dados mudam.
- **Filtrar** deixa itens de fora pelos rótulos (começa com, termina com, contém, é igual a) ou por um valor (maior que, menor que, entre e assim por diante), ou mantém apenas os primeiros ou os últimos itens por um valor. O filtro é calculado quando você escolhe OK. Ele oculta os itens que deixa de fora; as caixas de seleção abaixo mostram quais são, e você pode marcar um item para mostrá-lo novamente.
- **Mostrar estes itens** é uma lista dos itens do campo, com uma marca em cada um. Desmarque um item para ocultá-lo, e os totais deixam de incluí-lo.

## Agrupar datas e números

Selecione um campo de datas ou de números em **Linhas** ou **Colunas** e escolha **Agrupar Campo** na guia **Tabela Dinâmica**. Os grupos são criados a partir dos dados, por isso a coluna precisa ter apenas números ou datas, sem texto e sem células vazias.

- **Datas**: marque o que agrupar: **Segundos**, **Minutos**, **Horas**, **Dias**, **Meses**, **Trimestres** ou **Anos**. A parte mais fina que você marcar permanece no campo. Para cada parte mais grossa, o JeffCrunch acrescenta um campo com o nome dela (por exemplo **Anos**) e o coloca antes do campo de data, no mesmo lugar. **Início em** e **Fim em** são a primeira e a última data; deixe-as como estão para usar a menor e a maior data dos dados. Datas anteriores ao início ou posteriores ao fim vão para dois grupos extras, que começam com `<` e `>`.
- **Números**: **Início em**, **Fim em** e **Em intervalos de** criam grupos como 1-10, 11-20, e assim por diante.

**Desagrupar** remove os grupos e os campos que foram acrescentados para eles. Atualizar cria os grupos novamente a partir dos dados novos. Quando duas tabelas dinâmicas são feitas dos mesmos dados, não é possível criar grupos, porque um grupo é uma parte dos dados que elas compartilham.

## Campos calculados

Um campo calculado é um campo que você cria a partir de uma fórmula. Ele usa outros campos da lista. Por exemplo, uma bonificação de um décimo do valor é `=Valor*0,1`.

Escolha **Campo Calculado** na guia **Tabela Dinâmica**. Digite um nome e uma fórmula. Escreva o nome de um campo na fórmula, ou dê um clique duplo nele na lista **Campos** para colocá-lo ali. Coloque entre aspas simples um nome que tenha espaços, como em `='Preço unitário'*Quantidade`. Você pode usar números, `+ - * / ^ %`, comparações e algumas funções, como `SE`, `ARRED`, `SOMA`, `MÍN`, `MÁX`, `MÉDIA` e `ABS`.

Escolha **Adicionar**. O novo campo é colocado na caixa **Valores**. Ele também aparece na lista de campos, onde você pode marcá-lo ou desmarcá-lo como qualquer outro. Ele não pode ir para as linhas, colunas ou filtros.

Um campo calculado é calculado em cada célula do relatório. O nome de um campo representa o total desse campo na célula, por isso `=Valor*Valor` eleva ao quadrado o total da célula. Ele não eleva ao quadrado cada linha e depois soma. Um total geral usa os totais de toda a lista.

**Fórmulas de Lista** (ao lado de **Campo Calculado**) cria uma nova planilha que informa o nome de cada campo calculado e sua fórmula, e cada item calculado com sua fórmula, seu campo e sua ordem de cálculo. **Desfazer** remove as células, e outro **Desfazer** remove a planilha.

Para alterar um campo, escolha o nome dele na caixa **Nome**. Sua fórmula aparece. Altere-a e escolha **Modificar**. **Excluir** remove o campo e seu valor. Cada ação é uma etapa do **Desfazer**. Um campo calculado é salvo com o arquivo e é mantido quando o relatório é atualizado. Duas tabelas dinâmicas feitas dos mesmos dados não podem ter um, porque um campo calculado é parte dos dados que elas compartilham.

## Itens calculados

Um item calculado é um item que você cria a partir de outros itens do mesmo campo. Por exemplo, o campo Região tem os itens Leste e Oeste. Um novo item chamado Ambos pode ser `=Leste+Oeste`.

Clique em uma célula da tabela dinâmica e escolha **Item Calculado** na guia **Tabela Dinâmica**. Escolha o **Campo**. Ele precisa estar nas linhas ou nas colunas. Digite um **Nome** e uma **Fórmula**. Escreva o nome de um item na fórmula, ou dê um clique duplo nele na lista **Itens** para colocá-lo ali. Coloque entre aspas simples um nome que tenha espaços, como em `='Leste grande'+Oeste`. Você pode usar números, `+ - * / ^ %` e parênteses.

O novo item ganha uma linha no relatório. Em cada coluna, ele mostra a fórmula calculada a partir das linhas dos itens que ela cita. O novo item conta nos totais. Um total de somas, como um total geral ou um subtotal, acrescenta a linha do novo item às linhas dos outros itens. Assim, com Leste em 35, Oeste em 14 e Ambos (Leste mais Oeste) em 49, o total geral é 98. Se um item citado na fórmula estiver oculto, a célula mostra **#REF!**. Se a fórmula citar um item que não existe, a célula mostra **#NOME?**.

Para alterar um item, escolha o nome dele na caixa **Nome**. Sua fórmula aparece. Altere-a e escolha **Modificar**. **Excluir** remove o item e sua linha. Cada ação é uma etapa do **Desfazer**. Um item calculado é salvo com o arquivo e é mantido quando o relatório é atualizado. Duas tabelas dinâmicas feitas dos mesmos dados não podem ter um, porque um item calculado é parte dos dados que elas compartilham.

### Ordem de cálculo

Às vezes uma célula tem dois itens calculados. Um está em sua linha e o outro em sua coluna. A ordem em que eles são calculados pode mudar o resultado. Suponha que o item da linha seja `=Leste-Oeste` e o item da coluna seja `=Jan+1`. Calculada em uma ordem, a célula é (Leste - Oeste) + 1. Na outra ordem, é (Leste + 1) - (Oeste + 1), que é outro número.

**Ordem de Cálculo**, na guia **Tabela Dinâmica**, lista os itens calculados na ordem em que são calculados. O item mais abaixo na lista é calculado por último. Escolha um item e clique em **Mover para Cima** ou **Mover para Baixo**. A ordem é salva com o arquivo como a ordem dos itens, e outros programas a leem da mesma forma. **Fórmulas de Lista** mostra o lugar de cada item nela.

## Mostrar as linhas por trás de um valor

Dê um clique duplo em um valor de uma tabela dinâmica, ou escolha **Mostrar Detalhes** na guia **Tabela Dinâmica**. O JeffCrunch cria uma nova planilha, chamada Detalhe 1, 2, e assim por diante, com as linhas da lista que formam o número. Os nomes dos campos ficam na primeira linha. F2 ainda edita a célula, se a célula puder ser editada. **Desfazer** remove as linhas, e outro **Desfazer** remove a planilha.

## Expandir e recolher

Um campo cujos itens têm outros abaixo deles pode mostrar ou ocultar as linhas sob seus itens. **Expandir Campo Inteiro** e **Recolher Campo Inteiro** fazem isso para todos os itens do campo selecionado no painel.

## Opções da Tabela Dinâmica

**Opções**, na guia **Tabela Dinâmica**, abre uma caixa com as opções da tabela.

- **Nome** é o nome da tabela dinâmica. Nenhuma outra tabela dinâmica da pasta de trabalho pode tê-lo.
- **Para valores de erro, mostrar** e **Para células vazias, mostrar** colocam um texto próprio nessas células.
- **Mesclar e centralizar células com rótulos**, **Ajustar a largura das colunas ao atualizar a tabela** e **Manter a formatação das células ao atualizar a tabela** são salvos com a tabela.
- **Mostrar totais gerais para linhas** e **para colunas** são o mesmo que as opções de Totais Gerais.
- **Atualizar os dados ao abrir o arquivo** lê as células novamente cada vez que a pasta de trabalho é aberta. É uma etapa do Desfazer, como qualquer atualização.

## Estilo: cabeçalhos, faixas e galeria

As **Opções de Estilo**, na guia **Tabela Dinâmica**, ligam ou desligam a linha de cabeçalho, a primeira coluna (cabeçalhos de linha) e as faixas de linhas e de colunas. **Estilos** tem uma galeria de aparências, e **Limpar Estilo** remove a aparência. Essas aparências são desenhadas do mesmo modo que as aparências das tabelas. **Linhas em Branco** e **Repetir Rótulos** definem a linha em branco e os rótulos repetidos para todos os campos das linhas de uma vez.

## Design: subtotais, totais gerais e layout

- **Subtotais** mostra ou oculta o total de cada grupo, no início ou no fim do grupo. Quando há mais de um campo em Linhas, o total de cada campo externo é um subtotal.
- **Totais Gerais** tem quatro opções: desativado para linhas e colunas, ativado para ambos, ativado somente para linhas (uma coluna de totais à direita, um para cada linha) e ativado somente para colunas (uma linha de totais embaixo).
- **Layout do Relatório** é a forma dos rótulos. No formato **compacto**, todos os campos de Linhas dividem uma só coluna, e um novo grupo é mostrado um pouco mais à direita. No formato de **estrutura de tópicos**, cada campo tem sua própria coluna, e cada grupo tem uma linha própria acima de seus itens. No formato **tabular**, cada campo tem sua própria coluna e o nome do grupo fica na primeira linha dele, com o subtotal abaixo do grupo.

## A mesma lista, com um filtro

Mova **Mês** de **Colunas** para **Filtros**. O relatório perde suas colunas, e uma linha acima dele mostra **Mês** e **(Todos)**. Os números passam a ser o total de cada região em todos os meses.

## Gráfico dinâmico

Clique em uma célula de uma tabela dinâmica e escolha **Inserir** e depois **Gráfico Dinâmico**. O JeffCrunch cria um gráfico de colunas com os valores da tabela. Ele deixa de fora os totais gerais. O gráfico fica marcado como gráfico da tabela dinâmica no arquivo. Ele lê as células da tabela, por isso seus números mudam quando você atualiza a tabela ou altera o layout dela. Se a tabela ganhar mais linhas ou colunas, crie o gráfico de novo, porque o gráfico mantém as células a partir das quais foi feito. Um gráfico dinâmico que vem de um arquivo é mostrado como foi salvo.

## Segmentações de dados e linhas do tempo

Uma segmentação de dados é um conjunto de botões que filtra uma tabela dinâmica, e uma linha do tempo é um controle deslizante que faz o mesmo com datas.

Clique em uma célula de uma tabela dinâmica e depois em **Segmentações** na guia Tabela Dinâmica. O painel Segmentações se abre e lista as segmentações e linhas do tempo da pasta de trabalho. Uma segmentação tem um botão para cada item do seu campo. Os botões azuis são os itens que a tabela mostra.

Clique em um botão para mostrar apenas esse item. Clique nele de novo para mostrar todos os itens. Mantenha **Ctrl** pressionado e clique para acrescentar um item aos que estão exibidos, ou para retirar um. Cada clique é uma etapa do Desfazer, e o Desfazer devolve a tabela ao estado anterior. Ao salvar, o arquivo guarda a escolha da segmentação.

Uma segmentação que veio com o arquivo também é desenhada sobre as células, no lugar onde o arquivo a coloca. Ela mostra seu título e um botão para cada item. Os botões azuis são os itens que a tabela mostra. Clique em um botão para mostrar apenas esse item, mantenha **Ctrl** pressionado e clique para acrescentar um item ou retirar outro, e clique no funil no canto superior direito para mostrar todos os itens de novo. Cada clique é uma etapa do Desfazer. Quando a tabela é filtrada de outra forma, ou quando você clica em Desfazer, os botões acompanham essa mudança. Quando uma segmentação é pequena demais para mostrar todos os botões, aparece uma barra de rolagem à direita: role a roda do mouse sobre a segmentação, clique acima ou abaixo do cursor da barra, ou arraste o cursor para alcançar o restante. Mantenha **Shift** pressionado e clique em um segundo botão para escolher todos os itens entre o primeiro botão clicado e este; mantenha **Shift** e **Ctrl** pressionados para acrescentar esse intervalo aos itens já escolhidos. Uma segmentação impressa não pode rolar, por isso são impressos os botões que cabem, e sua última linha informa quantos outros itens existem. Uma segmentação que filtra uma tabela que não é dinâmica, ou cuja tabela dinâmica não está no arquivo, é desenhada com seu título e uma frase que informa que o JeffCrunch ainda não pode usá-la; ela é mantida no arquivo como estava. Uma pasta de trabalho aberta somente para leitura, e uma planilha protegida contra alterações em tabelas dinâmicas, não permitem que um clique filtre a tabela. Uma segmentação é impressa com a planilha, a menos que o arquivo indique o contrário. Clicar em um botão de uma segmentação filtra; clicar no título ou na borda dela a seleciona como objeto, como uma imagem. Uma segmentação selecionada tem alças: arraste-a para mover, arraste uma alça para redimensionar, ou pressione uma tecla de seta para movê-la. Mantenha **Ctrl** ou **Shift** pressionado e clique no título para selecioná-la junto com outros objetos. Clique com o botão direito em uma segmentação para abrir um menu com **Excluir** e o painel **Segmentações**. Pressione **Delete** para remover uma segmentação selecionada: o arquivo então não tem mais a segmentação, e o filtro que ela aplicou à tabela dinâmica continua até que você o altere. Mover, redimensionar e excluir são, cada um, uma etapa do Desfazer, e uma pasta de trabalho aberta somente para leitura, ou uma planilha protegida contra alteração de objetos, não permite essas ações.

Para usar uma segmentação pelo teclado, pressione **F6** para ir à primeira segmentação da planilha (**Shift+F6** vai à última). Depois use as teclas de seta, **Home**, **End**, **Page Up** e **Page Down** para se mover entre os botões, **Espaço** ou **Enter** para escolher o botão, **Ctrl+Espaço** para acrescentá-lo aos itens escolhidos ou retirá-lo, **Shift+Espaço** para escolher o intervalo a partir do último botão escolhido, e **Ctrl+Alt+C** para mostrar todos os itens de novo. Pressione **Esc** para sair dos botões (as teclas de seta então movem a segmentação, e **Delete** a remove; enquanto você estiver entre os botões, **Delete** não faz nada), e **Esc** de novo para voltar às células. **F6** passa para a próxima segmentação, e depois da última volta para as células.

**Conexões do Relatório** informa quais tabelas dinâmicas uma segmentação filtra. Uma linha do tempo mostra o período de datas que ela escolheu. O JeffCrunch ainda não desenha uma linha do tempo sobre as células nem a altera. Ambas são mantidas no arquivo como foram salvas.

## Limites

Uma tabela dinâmica pode ter até 2.000 campos, uma lista de até cinco milhões de linhas e um relatório de até quatro milhões de células. Um arquivo que ultrapasse esses limites é mostrado como foi salvo e não pode ser alterado. Ler de novo cem mil linhas de vinte colunas e calcular o relatório levou cerca de meio segundo no computador em que isso foi medido; um computador mais lento leva mais tempo.
