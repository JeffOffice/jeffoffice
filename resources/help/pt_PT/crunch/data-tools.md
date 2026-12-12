# Ferramentas de dados
<!-- keywords: previsão, folha de previsão, valores futuros, intervalo de confiança, sazonalidade, tendência, suavização, formulário, formulário de dados, introdução de dados, registo, registos, novo registo, localizar seguinte, localizar anterior, critérios, gestor de cenários, cenários, e se, o que aconteceria se, resumo de cenário, dados, separador dados, texto para colunas, dividir, separador, vírgula, tabulação, largura fixa, remover duplicados, atingir objetivo, subtotal, totais, filtro avançado, condições, validação de dados, assinalar dados inválidos, círculo vermelho, limpar círculos de validação, consolidar, combinar intervalos, permitir, lista, lista pendente, mensagem de entrada, alerta de erro, linhas repetidas, único, ficheiro de texto, csv, a partir de texto, colunas, delimitador, aspas, editar ligações, atualizar valores, alterar origem, ligações, externo, origem, interromper ligação, verificar estado, abrir origem -->

O separador **Dados** tem as ferramentas que trabalham sobre uma lista de valores: obter texto de um ficheiro, ordenar uma lista, dividir texto em colunas e remover linhas repetidas.

## A partir de Texto/CSV

**A partir de Texto/CSV** abre um ficheiro de texto (.csv, .tsv ou .txt). É o mesmo que **Abrir Ficheiro de Texto** no separador Ficheiro. O JeffCrunch pergunta como o ficheiro está dividido em colunas e o que contém cada coluna, e depois mostra-o como um novo livro. A mesma janela abre quando abre um ficheiro de texto ou usa **Colar Importação de Texto**.

A janela adivinha o conteúdo de cada coluna a partir das primeiras 200 linhas do ficheiro e mostra a estimativa na caixa acima da coluna. Altere qualquer coluna antes de abrir o ficheiro. Um tipo que alterar nunca é substituído por uma estimativa posterior, mesmo que depois mude o separador. A estimativa faz apenas três coisas a uma coluna: deixa-a **Tal como escrito**, que é a forma como um ficheiro é lido quando não se adivinha nada; torna-a **Texto** para a proteger; ou lê as datas numa ordem que os valores comprovam. Estas são as regras:

- Uma coluna fica **Tal como escrito** quando este modo a lê corretamente: números, verdadeiro e falso, horas, datas escritas com nomes de meses, números com sinal, como -5 e +3, palavras e números de versão, como 1.13.2. Alterá-las só as estragaria.
- Uma coluna é uma **data** apenas quando todos os valores têm um ano de quatro algarismos (ou são uma data completa, como 2024-05-13) e são lidos como data numa única ordem (mês, dia, ano; dia, mês, ano; ou ano, mês, dia). As datas são mostradas como são mostradas as datas que escreve. Quando mais de uma ordem serve todos os valores, como 05/06/2024, a coluna fica como **Texto**, a janela a indica, e escolhe a ordem na sua caixa.
- Valores com três números e sem ano de quatro algarismos, como 1.13.2 ou 13.05.24, nunca são transformados em datas pela estimativa. Se o modo Tal como escrito os mantiver como texto, a coluna fica Tal como escrito; se os transformasse em datas, a coluna fica como **Texto**. Em qualquer dos casos, a janela indica uma coluna que poderia ser de datas com anos de dois algarismos, para que escolha uma ordem.
- Uma coluna fica como **Texto** quando um valor tem um zero à frente de mais algarismos ou tem mais de 15 algarismos, quando um sinal de mais surge antes de sete ou mais algarismos (um número de telefone), ou quando um expoente, como 1E5, aparece junto de outros valores.
- Um valor que começa com um sinal de igual fica a cargo da caixa **Ler fórmulas**. Quando a caixa está marcada, a coluna fica Tal como escrito para que o valor seja lido como fórmula. Quando não está marcada, a coluna fica como **Texto**.
- Marque **A primeira linha tem nomes de colunas** e a primeira linha não é usada na estimativa. A janela marca-a quando a primeira linha é texto sobre números ou datas.
- As colunas depois das primeiras 100 são importadas como texto.

Só as primeiras 200 linhas são analisadas, por isso um valor mais abaixo pode ser uma surpresa. Numa coluna de datas, um valor mais abaixo que não seja uma data na ordem escolhida é importado como texto, nunca como uma data errada. Numa coluna de Texto, cada valor é importado tal como está escrito. Numa coluna Tal como escrito, um valor mais abaixo é lido da forma como o modo Tal como escrito o lê em qualquer outro lado.

**Colar Importação de Texto** introduz o texto como se o tivesse escrito, com os seus próprios separadores decimais e de milhares, por isso a sua janela não tem caixas para esses separadores, e a estimativa lê o texto da mesma forma que a colagem. A janela de um ficheiro tem essas caixas.

## A partir de Ficheiro

**A partir de Ficheiro**, no grupo **Obter Dados**, carrega as linhas de um ficheiro JSON, de um ficheiro XML ou de outro livro como tabela. Só pode ser carregado um ficheiro deste computador. Um endereço Web ou um ficheiro de outro computador é recusado.

1. Clique em **A partir de Ficheiro**, depois em **Procurar** e escolha o ficheiro. As primeiras linhas aparecem de imediato, com o tipo que o JeffCrunch encontrou para cada coluna a partir dessas linhas: número, data, verdadeiro ou falso, ou texto. O ficheiro inteiro é verificado ao carregar, por isso uma coluna pode acabar como texto. Nada na folha muda até clicar em **Carregar**.
2. Quando o ficheiro tem mais do que uma lista, escolha a que carregar. Num ficheiro JSON é uma lista de itens com valores com nome, como `$.items`. Num ficheiro XML é um item que se repete, como `/feed/entry`. Num livro é uma folha, uma tabela ou um intervalo com nome.
3. Um item JSON dentro de um item torna-se uma coluna chamada `externo.interno`, até quatro níveis. Uma lista de valores simples fica junta numa só célula (os primeiros 10 000 valores), ou distribuída por colunas (as primeiras 16), conforme escolher. Em XML, os atributos e os itens filhos tornam-se colunas. Dois valores diferentes nunca partilham uma coluna: quando dois ficariam com o mesmo nome, ao segundo é acrescentado um número ou, em XML, o seu prefixo, e uma nota indica-o. Um nome repetido dentro de um item JSON mantém o seu último valor, e uma nota indica-o. Um número demasiado grande ou demasiado pequeno para uma célula é mantido como texto, tal como está escrito, e um carácter que não pode ser lido é mostrado como marca de substituição; ambos são indicados em nota.
4. Marque **Carregar todas as colunas como texto** para manter todos os valores tal como estão escritos. Uma coluna de números com um zero à frente, como 007, fica sempre como texto.
5. Escreva a célula onde fica a tabela e clique em **Carregar**. Se a tabela cobrir células que tenham conteúdo, o JeffCrunch pergunta antes de as substituir. Se não houver espaço, ou se a folha estiver protegida, é informado e nada muda.

A tabela é um passo de **Anular**. Guarda o ficheiro e as suas escolhas. Para ler o ficheiro outra vez, clique numa célula da tabela e clique em **Atualizar** no separador Dados. **Atualizar Tudo** é o botão grande ao lado: lê todas as tabelas criadas com Obter Dados e depois atualiza todas as tabelas dinâmicas, tudo como um único passo de Anular. A tabela cresce ou diminui para as linhas do ficheiro. As colunas que acrescentou ao lado da tabela mantêm-se: uma fórmula que copiou para baixo é preenchida nas novas linhas, e as linhas que deixaram o ficheiro saem também delas. Se o ficheiro já não existir ou não puder ser lido, é informado e nada muda. Se as colunas do próprio ficheiro mudaram, é informado de quais estão em falta ou são novas, e nada muda. Crie a tabela de novo com Obter Dados, ou volte a pôr as colunas no ficheiro.

A ligação ao ficheiro fica guardada na tabela, num livro .xlsx guardado, numa parte que outros programas ignoram. A ligação contém o caminho completo do ficheiro neste computador, por isso quem receber o livro pode ver esse caminho. Para a retirar antes de partilhar o livro, use **Inspecionar**, depois **Ligações a ficheiros de dados** e depois **Remover**. Uma cópia guardada com outro tipo de ficheiro não mantém a ligação, e **Verificar Compatibilidade** indica-o. **Inspecionar** lista as ligações em **Ligações a ficheiros de dados** e pode removê-las. As tabelas e as suas células mantêm-se.

Os ficheiros são lidos com limites: um ficheiro até 64 MB, 200 000 linhas, 256 colunas e 32 767 carateres numa célula. XML com declaração de tipo de documento ou entidades é recusado. Tudo o que for cortado por um limite é indicado.

## Consultas e Ligações

**Consultas e Ligações**, no grupo **Obter Dados**, lista cada tabela criada com Obter Dados. Cada linha mostra o nome da consulta, o ficheiro que lê, a última vez que foi executada, as linhas que devolveu e se pode ser executada. Escolha uma linha e clique em **Atualizar** para ler o seu ficheiro outra vez, ou clique em **Atualizar Tudo** para todas as consultas que podem ser executadas. Uma consulta pode ter passos, como escolher colunas, filtrar linhas, ordenar ou mudar uma coluna para número ou data. Atualizar executa-os de novo sobre o ficheiro tal como está agora. Se um passo não puder ser executado, é informado de qual passo e porquê, e a tabela mantém os seus dados antigos. Uma consulta guardada por uma versão mais recente do programa aparece na lista, não pode ser executada, e é guardada exatamente como estava. Uma consulta que não pode ser lida também aparece na lista, e isso é indicado.

Escolha uma linha e clique em **Editar** (ou clique numa célula da tabela e use **Editar Consulta** em **Ferramentas de Tabela**) para ver e alterar os passos. A janela lista os passos por ordem e mostra as primeiras 1 000 linhas do ficheiro depois do passo escolhido. Clique no cabeçalho de uma coluna, ou prima a tecla de Menu numa célula, para acrescentar um passo para essa coluna: remover, escolher colunas, mudar o nome, filtrar linhas, ordenar ou mudar o tipo. **Mudar Nome do Passo**, **Editar Definições do Passo**, **Eliminar Passo**, **Mover para Cima** e **Mover para Baixo** alteram a lista; um passo que não pode ser executado diz porquê por baixo dele, os passos seguintes ficam esbatidos, e as linhas mostradas são as de depois do último passo executado. **Fechar e Carregar** lê o ficheiro de novo através dos passos e coloca as linhas na tabela como um passo de **Anular**; **Cancelar** não altera nada. A janela pergunta antes de ler um ficheiro a partir de um livro aberto, tal como acontece com **Atualizar**.

Uma fórmula, um gráfico ou outro intervalo ao lado ou abaixo da tabela de uma consulta lê as células onde estão, e não as linhas que a consulta viu primeiro. Por isso, depois de um passo ou de uma **Atualização** mudar o número de linhas ou quais são, lê o que estiver nessas células nesse momento.

Quando abre um livro que outra pessoa criou, as suas consultas não são lidas até que o confirme. A primeira vez que clica em **Atualizar** ou **Atualizar Tudo** para uma consulta de um livro aberto, uma caixa mostra o caminho completo do ficheiro que o livro pede para ler. Clique em **Ler o Ficheiro** apenas se confiar na origem do livro. **Não Ler** deixa tudo como estava. Depois de clicar em **Ler o Ficheiro**, essa janela não pergunta de novo sobre o mesmo ficheiro até a fechar. A resposta nunca é guardada no livro. Se escolheu **Atualizar-os** em **Opções > Segurança**, o JeffCrunch também guarda o par (este livro e aquele ficheiro) nas suas próprias definições, e **Esquecer Tudo** aí limpa-o. Uma consulta que criou com **A partir de Ficheiro** é lida sem perguntar.

**Alterar Tipo** transforma uma coluna em texto, número ou data. Um número pode ter um separador decimal e um separador de milhares, como 1.234,5 ou 1,234.5. Um separador de milhares só conta entre grupos de três algarismos, por isso 12,34 não é lido como 1234. Uma data é lida na ordem que escolher, com quatro algarismos para o ano. Anos de dois algarismos, um número negativo entre parênteses, como (5), e uma percentagem, como 5%, não são lidos. O passo pára, indica o valor e a sua linha, e a tabela mantém os seus dados antigos. Os filtros e as ordenações colocam os números primeiro, depois as datas escritas como ano-mês-dia, depois o texto, e as células vazias no fim. Um filtro que compare um número com texto ou com uma data não mantém nada.

## Editar Ligações

Se um livro tiver fórmulas que leem outro livro (como ='[Preços.xlsx]Folha1'!A1), **Editar Ligações**, no grupo **Obter Dados**, lista esses outros livros, que se chamam origens. Cada linha mostra onde está a origem e o respetivo estado. Até o livro ser aberto de novo com as suas origens, mostra os números que o seu ficheiro guardou delas.

- **Verificar Estado** procura cada origem neste computador e indica **Encontrada**, ou indica que não foi encontrada. Uma origem na Web nunca é obtida: o estado indica **Não atualizada**, **Atualizar Valores** e **Alterar Origem** para um endereço Web não mudam nada, e são mostrados os valores guardados no ficheiro. A ligação mantém-se como estava ao guardar.
- **Atualizar Valores** lê a origem escolhida deste computador e dá a cada célula que seja apenas uma referência a uma das suas células o valor que essa célula tem agora. Uma célula que faz mais com o valor, como `=[1]Preços!A1*2`, mantém o número que o seu ficheiro guardou, e a mensagem por baixo da lista indica quantas células foram atualizadas e quantas não foram. Atualizar Valores é um só passo, por isso **Anular** repõe os valores antigos. Os novos valores são também escritos na parte da própria ligação dentro do ficheiro quando guarda, para que o livro os mostre da próxima vez que for aberto, mesmo que a origem não esteja presente.
- **Alterar Origem** permite escolher outro ficheiro para a ligação escolhida, por exemplo quando o livro foi movido. As fórmulas mantêm-se como estão. O novo local é escrito no ficheiro quando guardar, e **Anular** desfaz a alteração.
- **Abrir Origem** abre a origem escolhida numa nova janela, quando pode ser encontrada.
- **Interromper Ligação** transforma cada célula que lê a origem escolhida no valor que mostra agora, e um nome que representava um local nela passa a **#REF!**. O JeffCrunch pergunta primeiro. Interromper Ligação é um só passo, por isso **Anular** repõe as fórmulas, os nomes e as ligações, até guardar o livro. Quando não resta nenhuma ligação, o ficheiro é guardado sem as partes que as continham.

### Escrever uma ligação a outro livro

Pode escrever o nome de um livro numa fórmula, como `=[Preços.xlsx]Folha1!A1*10`, ou com uma pasta, como `='Orçamentos/[Preços.xlsx]Folha1'!A1` ou `='/home/eu/Orçamentos/[Preços.xlsx]Folha1'!A1`. Se esse livro estiver aberto, a fórmula lê-o. Se não estiver aberto, o JeffCrunch procura na pasta deste livro (ou na pasta que escreveu), e nada é lido até que uma caixa mostre o caminho completo do ficheiro e clique em **Ler o Ficheiro**. Se clicar em **Não Ler**, ou se o ficheiro não existir, a fórmula não é introduzida e uma mensagem indica porquê. Um livro que ainda não guardou não tem pasta, por isso guarde-o primeiro. A resposta fica registada da mesma forma que para as ligações de um livro que abre (veja Segurança). Um endereço Web nunca é lido, e um livro de outro computador não é lido a partir de uma fórmula: use **Editar Ligações** para isso. Um livro aberto a partir de uma cópia que o JeffCrunch guardou depois de uma falha nunca lê as suas ligações ao abrir; são mostrados os valores nele guardados, e **Atualizar Valores** fica à sua escolha. Só o que escreve diretamente, numa célula ou no formulário de dados, pode fazer esta pergunta: um valor guardado num cenário, num controlo de formulário ou numa lista nunca cria uma ligação a um livro que não está aberto, e nada é perguntado nem lido por causa dele. Um endereço Web, um ficheiro de outro computador e um nome que este programa não lê (como `CON` ou um nome que começa por `\\?\`) nunca são lidos a partir de uma fórmula, e a mensagem mostra apenas o início e o fim de um nome muito longo.

## Formulário

**Formulário** (no grupo **Ferramentas de Dados** e na caixa de pesquisa) mostra uma linha de cada vez de uma lista, como um pequeno formulário. Uma lista é uma tabela, ou um bloco de células com uma linha de nomes no topo e uma linha de dados sob cada nome. Clique primeiro em qualquer célula da lista.

- Cada caixa é uma coluna, identificada com o nome da linha superior. Escreva numa caixa para alterar o valor. Uma caixa esbatida contém uma fórmula: o formulário mostra o resultado, e a fórmula é alterada na folha.
- **Localizar Seguinte** e **Localizar Anterior** vão para a linha seguinte e para a anterior. Mudar para outra linha, ou premir **Enter**, escreve o que escreveu nesta linha.
- **Novo** mostra um formulário vazio. Preencha-o e depois prima **Novo** de novo, **Localizar Seguinte** ou **Fechar**. A linha é acrescentada abaixo da última linha da lista. Uma tabela cresce uma linha. Se uma célula abaixo da lista não estiver vazia, o formulário avisa e não acrescenta nada.
- **Eliminar** retira a linha que está a ver, depois de pedir confirmação. As linhas abaixo sobem. Uma tabela mantém sempre pelo menos uma linha de dados. Uma linha oculta, ou que um filtro oculta, não é mostrada no formulário, não é contada, e nunca é eliminada por ele. Se a lista for demasiado longa para ser percorrida por inteiro, o formulário indica que mostra apenas as primeiras linhas.
- **Restaurar** repõe o que escreveu nesta linha, antes de a deixar.
- **Critérios** permite procurar linhas. Escreva uma condição numa ou mais caixas e depois prima **Localizar Seguinte** ou **Localizar Anterior**. Uma condição é um valor, como **Ana** (o texto que corresponde ao início da palavra, e **?** e ***** representam letras), ou um valor precedido de um sinal: **>100**, **<=5**, **<>0**, **=Oslo**. Uma linha tem de cumprir todas as condições que escrever. Prima **Formulário** para voltar, ou **Limpar** para recomeçar. Enquanto houver critérios definidos, **Localizar Seguinte** e **Localizar Anterior** saltam as linhas que não os cumprem.
- **Fechar** escreve a linha e fecha o formulário.

Cada linha que altera, acrescenta ou elimina é um passo, por isso **Anular** na folha desfaz tudo de uma vez.

## Ordenar e filtrar

O grupo **Ordenar e Filtrar** tem os mesmos comandos do menu **Ordenar e Filtrar Linhas** no separador Base. Veja [Ordenar e filtrar](sort-filter).

## Texto para Colunas

Use isto quando uma coluna tem vários pedaços de texto que quer ter em colunas separadas, como "Silva, Ana, 31".

1. Selecione as células de **uma** coluna.
2. Escolha **Texto para Colunas** no separador **Dados**.
3. Escolha como dividir o texto:
   - **Dividir num separador**: marque as marcas que ficam entre os pedaços: **Tabulação**, **Ponto e vírgula**, **Vírgula**, **Espaço**, ou **Outro**, onde escreve a sua própria marca. **Tratar separadores consecutivos como um só** evita que duas vírgulas seguidas criem um pedaço vazio. **Texto entre aspas** indica a marca que envolve um pedaço que não deve ser dividido, como "Lee, Bo". Dentro das aspas, duas marcas seguidas valem uma só.
   - **Dividir em posições fixas**: escreva as posições onde começa uma nova coluna, contando carateres a partir de 1. Por exemplo, 5, 12 começa uma nova coluna no quinto e no décimo segundo carácter.
4. Escolha o que é cada pedaço: **Geral** lê números e datas como se os tivesse escrito, e **Texto** mantém cada pedaço tal como está, por isso "007" continua "007".
   Para tratar um pedaço de forma diferente, escreva o seu número em **Pedaço** e escolha como é lido: **Igual ao anterior**, **Tal como escrito**, **Texto**, uma data escrita como **mês, dia, ano**, **dia, mês, ano**, ou **ano, mês, dia**, ou **Omitir**, que coloca esse pedaço em lado nenhum. O primeiro pedaço é o 1. Um pedaço de data pode ter o mês como nome (**5 mar 2024**, **5 de março de 2024**), em português ou em inglês, pode estar separado por /, -, ponto, vírgula ou espaços, e pode ser seguido de uma hora (**10:30**, **10:30:45**, ou **10:30 PM**). Um pedaço que não seja uma data na ordem escolhida (um mês 13, um dia que não existe, um ano que não tem dois ou quatro algarismos, ou uma hora sem sentido) é mantido como texto, exatamente como foi escrito; nunca é lido noutra ordem.
5. Em **Colocar os pedaços a partir de**, escreva a primeira célula para os pedaços. Começa na primeira célula que selecionou.
6. A caixa por baixo das escolhas mostra as primeiras linhas divididas da forma escolhida. Prima **OK**.

Os pedaços vão para as células à direita da primeira célula, e substituem o que lá estava. Texto para Colunas é um passo que pode anular.

## Remover Duplicados

Use isto para manter apenas a primeira de cada grupo de linhas repetidas.

1. Selecione as células da lista, ou uma célula dentro dela. O JeffCrunch toma o bloco de dados completo à volta de uma única célula.
2. Escolha **Remover Duplicados**.
3. Marque **Os meus dados têm uma linha de cabeçalho** se a primeira linha tiver nomes. Essa linha fica, e não é comparada.
4. Marque as colunas que têm de coincidir para que duas linhas contem como repetidas. Duas linhas só se repetem quando todas as colunas marcadas são iguais. Maiúsculas e minúsculas contam como iguais, e uma fórmula conta pelo valor que dá.
5. Prima **OK**. A caixa indica quantas linhas foram removidas e quantas restam.

As linhas abaixo de uma linha removida sobem dentro das células selecionadas, com os seus formatos e fórmulas. As células abaixo da seleção não se movem. As linhas vazias que ficam no fim da seleção são limpas. Remover Duplicados é um passo que pode anular.

## Atingir Objetivo

Use isto quando sabe a resposta que quer, mas não o número que a dá. Por exemplo, uma célula de pagamento tem uma fórmula que usa uma taxa de juro, e quer que o pagamento seja 500. Atingir Objetivo experimenta números na célula da taxa até o pagamento ser 500.

1. Escolha **Atingir Objetivo** no separador **Dados**.
2. Em **Célula com a fórmula**, escreva a célula que tem a fórmula, como B3. Começa na célula que selecionou.
3. Em **Valor pretendido**, escreva a resposta que quer que a fórmula dê.
4. Em **Célula a alterar**, escreva a célula que Atingir Objetivo pode alterar, como B1. Tem de conter um número, não uma fórmula.
5. Prima **OK**.

Se Atingir Objetivo encontrar um número, ele fica na célula a alterar, e a barra de estado indica qual é. Se não conseguir, nada muda e é informado. Experimente outro número inicial na célula a alterar, e confirme que a fórmula usa mesmo essa célula. Atingir Objetivo é um passo que pode anular.

## Gestor de Cenários

Um cenário é um conjunto com nome de valores para algumas células. Use cenários para experimentar "e se" numa só folha. Por exemplo, guarde um cenário "Vendas baixas" e um cenário "Vendas altas" para as mesmas células de entrada, e mostre o que quer ver.

1. Escolha **Gestor de Cenários** no separador **Dados**.
2. Prima **Adicionar**. Escreva um nome, como Vendas altas. Em **Células a alterar**, escreva as células que o cenário define, como B1:B3 ou D5. Um cenário pode alterar até 32 células. As células que selecionou são preenchidas para si. Cada célula começa com o valor que tem agora. Escreva na tabela o valor que este cenário deve usar, e prima **OK**.
3. Escolha um cenário na lista e prima **Mostrar** para colocar os seus valores nas células. Clicar duas vezes num nome faz o mesmo. Prima **Editar** para alterar o nome, o comentário ou os valores. Prima **Eliminar** para o retirar.

Mostrar, Adicionar, Editar e Eliminar são cada um um passo que pode anular.

**Resumo** coloca todos os cenários lado a lado numa nova folha chamada Resumo de Cenário. Pede as células de resultado, que são as células que quer comparar, como o total em B10. Para cada cenário, o resumo mostra os valores das células alteráveis e o que as células de resultado dão, calculado com os valores desse cenário. Uma coluna chamada Valores Atuais mostra como estavam as células quando fez o resumo. As suas próprias células são deixadas como estavam.

Os cenários ficam guardados no livro. Um livro criado noutro programa mantém os seus cenários, e aqui pode vê-los. Uma cópia guardada como ficheiro .xls mais antigo ou como .ods não os contém, e ao guardar é informado disso.

## Subtotal

Use isto para colocar uma linha de totais sob cada grupo de linhas que têm a mesma entrada numa coluna, e um total geral no fim. A lista precisa de uma linha de cabeçalho, e deve estar ordenada pela coluna que agrupa, para que entradas iguais fiquem juntas.

1. Selecione uma célula da lista.
2. Escolha **Subtotal** no grupo **Estrutura de Tópicos** do separador **Dados**.
3. Em **Em cada alteração em**, escolha a coluna que agrupa as linhas, como Região.
4. Em **Usar função**, escolha o que calcular: **Soma**, **Contar**, **Média**, **Máx**, **Mín**, e outras.
5. Em **Adicionar subtotal a**, marque cada coluna a totalizar.
6. Deixe **Substituir subtotais atuais** marcado para trocar os subtotais que já existem.
7. **Resumo abaixo dos dados** começa como a estrutura de tópicos da folha o tem. Deixe-o marcado para colocar cada linha de total sob o seu grupo, ou desmarque-o para colocar cada linha de total acima do seu grupo, com o total geral no topo. Prima **OK**.

Cada linha de total diz "Total Leste" (ou a entrada a que se refere) e contém uma fórmula SUBTOTAL, por isso deixa de fora as outras linhas de total. As linhas de cada grupo ficam agrupadas, por isso pode usar os botões 1, 2 e 3 ao lado das linhas para mostrar apenas os totais. Para retirar os totais, abra **Subtotal** outra vez e prima **Remover Tudo**. Se os totais foram para o outro lado de uma folha que já tinha os seus próprios grupos, a barra de estado indica que esses grupos passam a ter as suas linhas de resumo desse lado, e Remover Tudo repõe o lado como estava antes do primeiro subtotal, a não ser que o tenha alterado depois. Quando os totais estão acima, os botões da estrutura ficam nas linhas de total, por isso um botão de mais ou menos ao lado de "Total Leste" mostra ou oculta as linhas Leste abaixo dele. Se desativar **Substituir subtotais atuais**, os novos totais têm de ficar do mesmo lado dos que já existem. Caso contrário, nada é alterado, e uma mensagem indica-o. Acrescentar ou remover subtotais é um passo que pode anular.

## Filtro Avançado

Os botões de filtro escolhem linhas uma coluna de cada vez. **Avançado** (no grupo **Ordenar e Filtrar**) permite escrever as condições na folha, para que sejam tão longas quanto precisar.

1. Junto à lista, copie os cabeçalhos das colunas que quer testar para uma linha de células vazias.
2. Sob cada cabeçalho, escreva uma condição. As condições na **mesma linha** têm de ser todas verdadeiras (isto é "e"). As condições em **linhas diferentes** são alternativas: uma linha da lista precisa de cumprir apenas uma dessas linhas (isto é "ou").
3. Escolha **Avançado**. Confirme que **Intervalo da lista** é a lista com a sua linha de cabeçalho, e escreva as células dos seus cabeçalhos e condições em **Intervalo das condições**.
4. Escolha **Ocultar as outras linhas, na lista**, ou **Copiar as linhas para outro local** e escreva a primeira célula do local, como H1. Marque **Omitir linhas que repetem uma anterior** para copiar apenas uma de cada.
5. Prima **OK**.

Como escrever uma condição:

- Uma palavra, como **An**, escolhe texto que começa por ela. Maiúsculas e minúsculas contam como iguais. **?** representa qualquer carácter e ***** qualquer sequência de carateres.
- Um número escolhe as células que são iguais a ele.
- **=Ana** escolhe texto que é exatamente Ana. **=** sozinho escolhe células vazias.
- **>**, **>=**, **<**, **<=** e **<>** (diferente de) antes de um número ou de uma palavra comparam com ele, como **>25**. **<>** sozinho escolhe células que não estão vazias.

Uma linha de condições sem nada escolhe todas as linhas. Para mostrar outra vez as linhas ocultas, escolha **Limpar**. A cópia é feita de imediato e não muda quando a lista muda. Filtro Avançado é um passo que pode anular.

## Validação de Dados

Use isto para definir o que pode ser escrito em algumas células, de modo que uma entrada errada seja impedida ou questionada.

1. Selecione as células.
2. Escolha **Validação de Dados** no grupo **Ferramentas de Dados** do separador **Dados**.
3. No separador **Definições**, escolha o que **Permitir**: **Qualquer valor** (sem regra), **Número inteiro**, **Decimal**, **Lista**, **Data**, **Hora**, **Comprimento do texto**, ou **Personalizado**.
4. Para um número, uma data, uma hora ou um comprimento de texto, escolha **Dados** (**entre**, **não está entre**, **é igual a**, e assim por diante) e escreva os limites. Um limite pode ser um valor ou uma fórmula que começa por =.
5. Para uma **Lista**, escreva as opções separadas por vírgulas, como Vermelho,Verde,Azul, ou escreva um intervalo de células depois de =, como =$A$1:$A$5. A célula passa a mostrar uma seta com as opções. Desative **Lista pendente na célula** para ocultar a seta.
6. Para **Personalizado**, escreva uma fórmula que começa por =. A entrada é permitida quando a fórmula for verdadeira.
7. **Ignorar em branco** deixa passar uma célula vazia.

No separador **Mensagem de Entrada**, marque a caixa e escreva um título e uma mensagem. Aparecem junto à célula sempre que ela estiver selecionada.

No separador **Alerta de Erro**, escolha o que acontece a uma entrada não permitida. **Parar** recusa-a. **Aviso** pergunta se a deve manter. **Informação** informa a pessoa e mantém a entrada. Escreva um título e uma mensagem para o alerta.

**Assinalar Dados Inválidos** (ao lado de **Validação de Dados**) coloca um círculo vermelho em cada célula da folha cujo valor a sua regra não permite, como um número que estava lá antes da regra, ou o resultado de uma fórmula. Uma mensagem indica se todas as células estão corretas. Uma célula que corrigir perde o seu círculo. **Limpar Círculos de Validação** retira todos os círculos.

**Limpar Tudo** retira as regras das células selecionadas. A nova regra substitui qualquer regra que as células selecionadas tivessem; as outras células mantêm as suas. Alterar regras é um passo que pode anular, e as regras ficam guardadas no ficheiro.

## Consolidar

Use isto para combinar intervalos semelhantes, como a mesma tabela de várias folhas, numa só tabela.

1. Escolha **Consolidar** no grupo **Ferramentas de Dados** do separador **Dados**.
2. Escolha a **Função** a combinar, como **Soma** ou **Média**.
3. Escreva um intervalo na caixa e prima **Adicionar**. Use **Folha2!A1:C10** para um intervalo noutra folha. Acrescente cada intervalo que quer combinar. Selecione um intervalo na lista e prima **Eliminar** para o retirar.
4. Se os intervalos tiverem nomes na primeira linha, marque **A linha superior contém os nomes das colunas**. Se tiverem nomes na primeira coluna, marque **A coluna da esquerda contém os nomes das linhas**.
5. Em **Colocar o resultado em**, escreva a primeira célula do resultado.
6. Marque **Criar ligações aos dados de origem** se cada resultado deve ser uma fórmula que lê as suas células de origem, para mudar quando elas mudam. Sem esta opção, os resultados são números simples.
7. Prima **OK**.

Sem nomes marcados, combina-se a célula no mesmo lugar em cada intervalo (a primeira célula de cada intervalo, depois a segunda, e assim por diante). Com os nomes marcados, combinam-se as células com os mesmos nomes, estejam onde estiverem em cada intervalo, e um nome que só alguns intervalos têm continua a ter uma linha ou coluna. Consolidar é um passo que pode anular.

## Folha de Previsão

Folha de Previsão cria uma nova folha com uma tabela e um gráfico de valores futuros, calculados a partir de uma escala de tempo e de uma série de valores. Encontra a tendência e a estação repetida dos valores, e acrescenta uma faixa dentro da qual os valores futuros provavelmente ficarão.

1. Selecione a escala de tempo e os valores, duas colunas lado a lado (a escala de tempo primeiro). A escala de tempo são datas ou números igualmente espaçados, como todos os meses ou de 5 em 5 unidades. Uma primeira linha de nomes fica de fora.
2. Escolha **Folha de Previsão** no grupo **Previsão** do separador **Dados**.
3. Uma imagem mostra a previsão, e muda à medida que altera as escolhas. Escolha **Gráfico de linhas** ou **Gráfico de colunas**.
4. Defina as escolhas:
   - **Intervalo da escala de tempo** e **Intervalo dos valores** são as células a ler. Escreva aqui outras células se a seleção estiver errada.
   - **Início da previsão** fica vazio para começar depois do último ponto. Uma data ou número anterior ao último ponto começa aí e usa apenas os pontos anteriores, para que possa comparar a previsão com o que aconteceu.
   - **Fim da previsão** é a última data a prever. São previstos no máximo 10 000 pontos.
   - **Intervalo de confiança** é o grau de certeza da faixa, 95% para começar.
   - **Sazonalidade** é encontrada ao analisar os valores, ou pode definir o comprimento da estação em pontos, ou escolher nenhuma. Os valores devem conter duas estações completas.
   - **Preencher pontos em falta com** indica o que recebe um momento sem valor: uma linha reta entre os vizinhos, ou zero.
   - **Agregar duplicados utilizando** indica como se combinam os valores no mesmo momento: Média, Contar, CountA, Máx, Mediana, Mín ou Soma.
   - **Incluir estatísticas de previsão** acrescenta uma tabela com Alfa, Beta, Gama, MASE, SMAPE, MAE e RMSE, que indicam o ajuste da previsão aos valores.
5. Se algo estiver errado, a janela diz o quê em palavras simples (passos que não são iguais, poucos pontos, texto nos valores), e **Criar** fica à espera.
6. Prima **Criar**.

A nova folha é colocada antes da que estava a usar. A sua tabela tem as colunas Escala de tempo, Valores, Previsão, Limite Inferior de Confiança e Limite Superior de Confiança. A Previsão e os limites são fórmulas que usam `FORECAST.ETS` e `FORECAST.ETS.CONFINT` sobre as próprias colunas Escala de tempo e Valores da tabela, por isso são calculadas de novo quando altera um valor. O gráfico mostra os valores, a previsão e a faixa. Folha de Previsão é um passo que pode anular.

Os números podem diferir em alguns por cento dos de outros programas de folhas de cálculo, que usam a sua própria forma de ajustar a suavização, e uma previsão que um ficheiro já contém mantém os valores que o ficheiro guardou até os dados que ela lê serem alterados.

Um ficheiro com mais de 1 000 000 de pontos não é utilizado.
