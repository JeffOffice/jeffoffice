# Ferramentas de dados
<!-- keywords: previsão, folha de previsão, valores futuros, intervalo de confiança, sazonalidade, tendência, suavização, formulário, formulário de dados, introdução de dados, registo, registos, novo registo, localizar seguinte, localizar anterior, critérios, gestor de cenários, cenários, e se, o que acontece se, resumo de cenários, dados, separador dados, texto para colunas, dividir, separador, vírgula, tabulação, largura fixa, remover duplicados, atingir objetivo, subtotal, totais, filtro avançado, condições, validação de dados, assinalar dados inválidos, círculo vermelho, limpar círculos de validação, consolidar, combinar intervalos, permitir, lista, lista pendente, mensagem de entrada, alerta de erro, linhas repetidas, único, ficheiro de texto, csv, de texto, colunas, delimitador, aspas, editar ligações, atualizar valores, alterar origem, ligações, externo, origem, quebrar ligação, verificar estado, abrir origem -->

O separador **Dados** tem as ferramentas que trabalham sobre uma lista de valores: obter texto de um ficheiro, ordenar uma lista, dividir texto em colunas e eliminar linhas repetidas.

## De Texto/CSV

**De Texto/CSV** abre um ficheiro de texto (.csv, .tsv ou .txt). É o mesmo que **Abrir Ficheiro de Texto** no separador Ficheiro. O JeffCrunch pergunta como o ficheiro está dividido em colunas e o que contém cada coluna, e depois mostra-o como um novo livro. A mesma janela abre quando abre um ficheiro de texto ou utiliza **Colar Importação de Texto**.

A janela adivinha o conteúdo de cada coluna a partir das primeiras 200 linhas do ficheiro e mostra a adivinha na caixa acima da coluna. Altere qualquer coluna antes de abrir o ficheiro. Um tipo que altere nunca é substituído por uma adivinha posterior, mesmo que depois altere o separador. Uma adivinha faz apenas três coisas a uma coluna: deixa a coluna **Conforme introduzido**, que é a forma como um ficheiro é lido quando nada é adivinhado; torna a coluna **Texto** para a proteger; ou lê as datas da coluna numa ordem que os valores comprovam. Estas são as regras:

- Uma coluna fica **Conforme introduzido** quando este modo lê bem os valores: números, verdadeiro e falso, horas, datas escritas com nomes de meses, números com sinal como -5 e +3, palavras e números de versão como 1.13.2. Alterá-los só os estragaria.
- Uma coluna é uma **data** apenas quando todos os valores têm um ano de quatro dígitos (ou são uma data completa, como 2024-05-13) e são lidos como data numa só ordem e em nenhuma outra (mês, dia, ano; dia, mês, ano; ou ano, mês, dia). As datas são mostradas como são mostradas as datas que escreve. Quando mais do que uma ordem serve todos os valores, como 05/06/2024, a coluna fica como **Texto**, a janela assinala-a e escolhe a ordem na respetiva caixa.
- Valores com três números e sem ano de quatro dígitos, como 1.13.2 ou 13.05.24, nunca são transformados em datas pela adivinha. Se o modo Conforme introduzido os mantiver como texto, a coluna fica Conforme introduzido; se o modo os transformar em datas, a coluna fica **Texto**. Em qualquer dos casos, a janela assinala uma coluna que poderia ser de datas com anos de dois dígitos, para que escolha uma ordem.
- Uma coluna fica **Texto** quando um valor tem um zero à frente de mais algarismos, ou tem mais de 15 algarismos, quando um sinal de mais surge antes de sete ou mais algarismos (um número de telefone), ou quando um expoente como 1E5 aparece junto de outros valores.
- Um valor que começa com um sinal de igual fica a cargo da caixa **Ler fórmulas**. Quando a caixa está assinalada, a coluna fica Conforme introduzido para que o valor seja lido como fórmula. Quando não está assinalada, a coluna fica **Texto**.
- Assinale **A primeira linha tem nomes de colunas** e a primeira linha não é usada na adivinha. A janela assinala-a quando a primeira linha é texto sobre números ou datas.
- As colunas depois das primeiras 100 são importadas como texto.

Só as primeiras 200 linhas são analisadas, por isso um valor mais abaixo pode ser uma surpresa. Numa coluna de datas, um valor mais abaixo que não seja uma data na ordem escolhida é importado como texto, nunca como uma data errada. Numa coluna Texto, todos os valores são importados tal como estão escritos. Numa coluna Conforme introduzido, um valor mais abaixo é lido da forma como o modo Conforme introduzido o lê em qualquer outro lado.

**Colar Importação de Texto** introduz o texto como se o tivesse escrito, com os seus próprios separadores decimal e de milhares, por isso a janela não tem caixas para esses separadores, e a adivinha lê o texto da mesma forma que a colagem. A janela de um ficheiro tem essas caixas.

## De Ficheiro

**De Ficheiro**, no grupo **Obter Dados**, carrega as linhas de um ficheiro JSON, de um ficheiro XML ou de outro livro como tabela. Só é possível carregar um ficheiro deste computador. Um endereço Web ou um ficheiro de outro computador é recusado.

1. Clique em **De Ficheiro**, depois em **Procurar** e escolha o ficheiro. As primeiras linhas aparecem de imediato, com o tipo que o JeffCrunch encontrou para cada coluna a partir dessas linhas: número, data, verdadeiro ou falso, ou texto. O ficheiro inteiro é verificado ao carregar, por isso uma coluna pode acabar como texto. Nada na folha muda até clicar em **Carregar**.
2. Quando o ficheiro tem mais de uma lista, escolha a que deseja carregar. Num ficheiro JSON, é uma lista de itens com valores com nome, como `$.items`. Num ficheiro XML, é um item que se repete, como `/feed/entry`. Num livro, é uma folha, uma tabela ou um intervalo com nome.
3. Um item JSON dentro de outro item passa a ser uma coluna chamada `externo.interno`, até quatro níveis. Uma lista de valores simples é juntada numa só célula (os primeiros 10 000 valores), ou distribuída por colunas (as primeiras 16), conforme escolher. Em XML, os atributos e os itens filhos tornam-se colunas. Dois valores diferentes nunca partilham uma coluna: quando dois ficariam com o mesmo nome, o segundo recebe um número acrescentado ou, em XML, o seu prefixo, e uma nota indica-o. Um nome repetido dentro de um mesmo item JSON mantém o último valor, e uma nota indica-o. Um número demasiado grande ou demasiado pequeno para uma célula é mantido como texto, tal como está escrito, e um carácter que não pode ser lido é mostrado como um sinal de substituição; ambos ficam assinalados em nota.
4. Assinale **Carregar todas as colunas como texto** para manter cada valor tal como está escrito. Uma coluna de números com zero à frente, como 007, fica sempre como texto.
5. Escreva a célula onde a tabela deve ficar e clique em **Carregar**. Se a tabela cobrir células que contenham algo, o JeffCrunch pergunta antes de as substituir. Se não houver espaço, ou se a folha estiver protegida, é avisado e nada muda.

A tabela é um passo de **Anular**. Guarda o ficheiro e as suas escolhas. Para ler o ficheiro de novo, clique numa célula da tabela e clique em **Atualizar** no separador Dados. **Atualizar Tudo** é o botão grande ao lado: lê todas as tabelas criadas por Obter Dados e depois atualiza todas as tabelas dinâmicas, tudo como um só passo de Anular. A tabela cresce ou diminui conforme as linhas do ficheiro. As colunas que acrescentou ao lado da tabela mantêm-se: uma fórmula preenchida para baixo é preenchida nas novas linhas, e as linhas que deixaram o ficheiro saem também delas. Se o ficheiro já não existir ou não puder ser lido, é avisado e nada muda. Se as próprias colunas do ficheiro mudaram, é avisado de quais estão em falta ou são novas, e nada muda. Crie a tabela de novo com Obter Dados, ou repunha as colunas no ficheiro.

A ligação ao ficheiro é guardada na tabela, num livro `.xlsx` gravado, numa parte que os outros programas ignoram. A ligação contém o caminho completo do ficheiro neste computador, por isso quem receber o livro pode ver esse caminho. Para o retirar antes de partilhar o livro, use **Inspecionar**, depois **Ligações a ficheiros de dados** e depois **Remover**. Uma cópia guardada noutro tipo de ficheiro não a mantém, e **Verificar Compatibilidade** indica-o. **Inspecionar** lista as ligações em **Ligações a ficheiros de dados** e pode removê-las. As tabelas e as suas células mantêm-se.

Os ficheiros são lidos com limites: um ficheiro até 64 MB, 200 000 linhas, 256 colunas e 32 767 carateres numa célula. XML com declaração de tipo de documento ou entidades é recusado. Tudo o que for cortado por um limite é indicado.

## Consultas e Ligações

**Consultas e Ligações**, no grupo **Obter Dados**, lista todas as tabelas criadas por Obter Dados. Cada linha mostra o nome da consulta, o ficheiro que lê, a última vez que foi executada, as linhas que devolveu e se pode ser executada. Escolha uma linha e clique em **Atualizar** para ler o respetivo ficheiro de novo, ou clique em **Atualizar Tudo** para todas as consultas que possam ser executadas. Uma consulta pode ter passos, como escolher colunas, filtrar linhas, ordenar ou alterar uma coluna para número ou data. Atualizar executa-os de novo sobre o ficheiro tal como está agora. Se um passo não puder ser executado, é avisado de qual passo e porquê, e a tabela mantém os dados antigos. Uma consulta guardada por uma versão mais recente do programa é listada, não pode ser executada e é guardada tal como estava. Uma consulta que não possa ser lida também é listada, e é indicado.

Escolha uma linha e clique em **Editar** (ou clique numa célula da tabela e use **Editar Consulta** em **Ferramentas de Tabela**) para ver e alterar os passos. A janela lista os passos por ordem e mostra as primeiras 1000 linhas do ficheiro depois do passo que escolher. Clique no cabeçalho de uma coluna, ou prima a tecla Menu numa célula, para acrescentar um passo para essa coluna: remover, escolher colunas, mudar o nome, filtrar linhas, ordenar ou alterar o tipo. **Mudar o Nome do Passo**, **Editar Definições do Passo**, **Eliminar Passo**, **Mover para Cima** e **Mover para Baixo** alteram a lista; um passo que não pode ser executado indica porquê por baixo dele, e os passos seguintes ficam esbatidos; e as linhas mostradas são as de depois do último passo executado. **Fechar e Carregar** lê o ficheiro de novo através dos passos e coloca as linhas na tabela como um só passo de **Anular**; **Cancelar** não altera nada. A janela pergunta antes de ler um ficheiro a partir de um livro aberto, tal como **Atualizar** faz.

Uma fórmula, um gráfico ou outro intervalo ao lado ou abaixo da tabela de uma consulta lê as células onde estão, e não as linhas que a consulta viu primeiro; por isso, depois de um passo ou de uma **Atualização** alterar o número de linhas ou quais são, lê o que estiver nessas células nesse momento.

Quando abre um livro que outra pessoa criou, as suas consultas não são lidas até que o confirme. Na primeira vez que clicar em **Atualizar** ou **Atualizar Tudo** para uma consulta de um livro aberto, uma caixa mostra o caminho completo do ficheiro que o livro pretende ler. Clique em **Ler o Ficheiro** apenas se confiar na origem do livro. **Não Ler** deixa tudo como estava. Depois de clicar em **Ler o Ficheiro**, essa janela não volta a perguntar sobre o mesmo ficheiro até a fechar. A resposta nunca é guardada no livro. Se escolheu **Atualizar** em **Opções > Segurança**, o JeffCrunch também guarda o par (este livro e esse ficheiro) nas suas próprias definições, e **Esquecer Tudo** aí limpa-o. Uma consulta que criou com **De Ficheiro** é lida sem pedir confirmação.

**Alterar Tipo** transforma uma coluna em texto, número ou data. Um número pode ter separador decimal e separador de milhares, como 1.234,5 ou 1,234.5. Um separador de milhares só conta entre grupos de três algarismos, por isso 12,34 não é lido como 1234. Uma data é lida na ordem que escolher, com quatro algarismos para o ano. Anos de dois algarismos, um número negativo entre parênteses como (5) e uma percentagem como 5% não são lidos. O passo para, indica o valor e a sua linha, e a tabela mantém os dados antigos. Os filtros e as ordenações colocam os números primeiro, depois as datas escritas como ano-mês-dia, depois o texto, e os espaços em branco no fim. Um filtro que compare um número com texto ou com uma data não mantém nada.

## Editar Ligações

Se um livro tiver fórmulas que leem outro livro (como ='[Preços.xlsx]Folha1'!A1), **Editar Ligações**, no grupo **Obter Dados**, lista esses outros livros, que se chamam origens. Cada linha mostra onde está a origem e o seu estado. Até o livro ser aberto de novo com as suas origens, mostra os números que o seu ficheiro guardou delas.

- **Verificar Estado** procura cada origem neste computador e indica **Encontrada**, ou indica que não foi encontrada. Uma origem na Web nunca é obtida: o estado indica **Não atualizada**, **Atualizar Valores** e **Alterar Origem** para um endereço Web não alteram nada, e são mostrados os valores guardados no ficheiro. A ligação é mantida como estava ao guardar.
- **Atualizar Valores** lê a origem escolhida deste computador e dá a cada célula que seja apenas uma referência a uma das suas células o valor que essa célula tem agora. Uma célula que faça mais com o valor, como `=[1]Preços!A1*2`, mantém o número que o seu ficheiro guardou, e a mensagem por baixo da lista indica quantas células foram atualizadas e quantas não foram. Atualizar Valores é um só passo, por isso **Anular** repõe os valores antigos. Os novos valores são também escritos na parte da ligação dentro do ficheiro ao guardar, para que o livro os mostre na próxima abertura, mesmo que a origem não esteja presente.
- **Alterar Origem** permite escolher outro ficheiro para a ligação escolhida, por exemplo quando o livro foi movido. As fórmulas mantêm-se como estão. O novo local é escrito no ficheiro ao guardar, e **Anular** desfaz a alteração.
- **Abrir Origem** abre a origem escolhida numa nova janela, quando puder ser encontrada.
- **Quebrar Ligação** transforma cada célula que lê a origem escolhida no valor que mostra agora, e um nome que representasse um local nela passa a **#REF!**. O JeffCrunch pergunta primeiro. Quebrar Ligação é um só passo, por isso **Anular** repõe as fórmulas, os nomes e as ligações, até guardar o livro. Quando não resta nenhuma ligação, o ficheiro é guardado sem as partes que as continham.

## Formulário

**Formulário** (no grupo **Ferramentas de Dados** e na caixa de pesquisa) mostra uma linha de uma lista de cada vez, como um pequeno formulário. Uma lista é uma tabela, ou um bloco de células com uma linha de nomes no topo e uma linha de dados sob cada nome. Clique primeiro em qualquer célula da lista.

- Cada caixa é uma coluna, identificada com o nome da linha superior. Escreva numa caixa para alterar o valor. Uma caixa esbatida contém uma fórmula: o formulário mostra o resultado, e a fórmula altera-se na folha.
- **Localizar Seguinte** e **Localizar Anterior** vão para a linha seguinte e para a anterior. Ir para outra linha, ou premir **Enter**, escreve o que escreveu nesta linha.
- **Novo** mostra um formulário vazio. Preencha-o e depois prima **Novo** de novo, **Localizar Seguinte** ou **Fechar**. A linha é acrescentada abaixo da última linha da lista. Uma tabela cresce uma linha. Se uma célula abaixo da lista não estiver vazia, o formulário avisa e não acrescenta nada.
- **Eliminar** retira a linha que está a ver, depois de pedir confirmação. As linhas abaixo dela sobem. Uma tabela mantém sempre pelo menos uma linha de dados. Uma linha oculta, ou que um filtro oculta, não é mostrada no formulário, não é contada e nunca é eliminada por ele. Se a lista for demasiado longa para ser percorrida na totalidade, o formulário indica que mostra apenas as primeiras linhas.
- **Repor** desfaz o que escreveu nesta linha, antes de sair dela.
- **Critérios** permite procurar linhas. Escreva uma condição numa ou mais caixas e depois prima **Localizar Seguinte** ou **Localizar Anterior**. Uma condição é um valor, como **Ana** (o texto corresponde ao início da palavra, e **?** e ***** representam carateres), ou um valor precedido de um sinal: **>100**, **<=5**, **<>0**, **=Lisboa**. Uma linha tem de cumprir todas as condições que escrever. Prima **Formulário** para voltar, ou **Limpar** para recomeçar. Enquanto existirem critérios definidos, **Localizar Seguinte** e **Localizar Anterior** saltam as linhas que não os cumprem.
- **Fechar** escreve a linha e fecha o formulário.

Cada linha que altere, acrescente ou elimine é um passo, por isso **Anular** na folha desfaz tudo de uma só vez.

## Ordenar e filtrar

O grupo **Ordenar e Filtrar** tem os mesmos comandos do menu **Ordenar e Filtrar Linhas** no separador Base. Veja [Ordenar e filtrar](sort-filter).

## Texto para Colunas

Use isto quando uma coluna contém vários pedaços de texto que deseja em colunas separadas, como "Silva, Ana, 31".

1. Selecione as células de **uma** coluna.
2. Escolha **Texto para Colunas** no separador **Dados**.
3. Escolha como dividir o texto:
   - **Dividir num separador**: assinale os sinais que ficam entre os pedaços: **Tabulação**, **Ponto e vírgula**, **Vírgula**, **Espaço** ou **Outro**, em que escreve o seu próprio sinal. **Tratar separadores consecutivos como um só** evita que duas vírgulas seguidas criem um pedaço vazio. **Texto entre aspas** indica o sinal que envolve um pedaço que não deve ser dividido, como "Lee, Bo". Dentro das aspas, dois sinais seguidos valem por um.
   - **Dividir em posições fixas**: escreva as posições onde começa uma nova coluna, contando os carateres a partir de 1. Por exemplo, 5, 12 começa uma nova coluna no quinto e no décimo segundo carácter.
4. Escolha o que é cada pedaço: **Geral** lê números e datas como se os tivesse escrito, e **Texto** mantém cada pedaço tal como está, por isso "007" continua "007".
   Para tratar um pedaço de forma diferente, escreva o seu número em **Pedaço** e escolha como é lido: **Igual ao anterior**, **Conforme introduzido**, **Texto**, uma data escrita como **mês, dia, ano**, **dia, mês, ano** ou **ano, mês, dia**, ou **Omitir**, que o coloca em lado nenhum. O primeiro pedaço é o 1. Um pedaço de data pode ter o mês como nome (**5 mar 2024**, **5 de março de 2024**) no seu idioma ou em inglês, pode estar separado por /, -, ponto, vírgula ou espaços, e pode ser seguido de uma hora (**10:30**, **10:30:45** ou **22:30**). Um pedaço que não seja uma data na ordem escolhida (um mês 13, um dia que não existe, um ano que não tem dois ou quatro algarismos, ou uma hora sem sentido) é mantido como texto, tal como foi escrito; nunca é lido noutra ordem.
5. Em **Colocar os pedaços a partir de**, escreva a primeira célula para os pedaços. Começa como a primeira célula que selecionou.
6. A caixa abaixo das escolhas mostra as primeiras linhas divididas da forma escolhida. Prima **OK**.

Os pedaços vão para as células à direita da primeira célula, e substituem o que lá estava. Texto para Colunas é um passo que pode anular.

## Remover Duplicados

Use isto para manter apenas a primeira de cada grupo de linhas repetidas.

1. Selecione as células da lista, ou uma célula dentro dela. O JeffCrunch toma o bloco de dados inteiro à volta de uma única célula.
2. Escolha **Remover Duplicados**.
3. Assinale **Os meus dados têm uma linha de cabeçalho** se a primeira linha tiver nomes. Essa linha mantém-se e não é comparada.
4. Assinale as colunas que têm de coincidir para que duas linhas contem como repetidas. Duas linhas só se repetem quando todas as colunas assinaladas são iguais. Letras maiúsculas e minúsculas contam como iguais, e uma fórmula conta como o valor que dá.
5. Prima **OK**. A caixa indica quantas linhas foram removidas e quantas restam.

As linhas abaixo de uma linha removida sobem dentro das células selecionadas, com os seus formatos e fórmulas. As células abaixo da seleção não se movem. As linhas vazias que ficam no fundo da seleção são limpas. Remover Duplicados é um passo que pode anular.

## Atingir Objetivo

Use isto quando sabe o resultado que quer, mas não o número que o produz. Por exemplo, uma célula de pagamento tem uma fórmula que usa uma taxa de juro, e deseja que o pagamento seja 500. O Atingir Objetivo experimenta números na célula da taxa até o pagamento ser 500.

1. Escolha **Atingir Objetivo** no separador **Dados**.
2. Em **Célula com a fórmula**, escreva a célula que contém a fórmula, como B3. Começa como a célula que selecionou.
3. Em **Valor pretendido**, escreva o resultado que deseja que a fórmula dê.
4. Em **Célula a alterar**, escreva a célula que o Atingir Objetivo pode alterar, como B1. Tem de conter um número, não uma fórmula.
5. Prima **OK**.

Se o Atingir Objetivo encontrar um número, ele fica na célula a alterar, e a barra de estado indica qual é. Se não conseguir, nada muda e é avisado. Experimente outro número inicial na célula a alterar, e confirme que a fórmula usa mesmo essa célula. Atingir Objetivo é um passo que pode anular.

## Gestor de Cenários

Um cenário é um conjunto com nome de valores para algumas células. Use cenários para experimentar "e se" numa só folha. Por exemplo, mantenha um cenário "Vendas baixas" e um cenário "Vendas altas" para as mesmas células de entrada, e mostre o que deseja ver.

1. Escolha **Gestor de Cenários** no separador **Dados**.
2. Prima **Adicionar**. Escreva um nome, como Vendas altas. Em **Células a alterar**, escreva as células que o cenário define, como B1:B3 ou D5. Um cenário pode alterar até 32 células. As células que selecionou são preenchidas por si. Cada célula começa com o valor que tem agora. Escreva na tabela o valor que este cenário deve usar, e prima **OK**.
3. Escolha um cenário na lista e prima **Mostrar** para colocar os seus valores nas células. Clicar duas vezes num nome faz o mesmo. Prima **Editar** para alterar o nome, o comentário ou os valores. Prima **Eliminar** para o retirar.

Mostrar, Adicionar, Editar e Eliminar são cada um um passo que pode anular.

**Resumo** coloca todos os cenários lado a lado numa nova folha chamada Resumo de Cenários. Pede as células de resultado, que são as células que quer comparar, como o total em B10. Para cada cenário, o resumo mostra os valores das células a alterar e o que as células de resultado dão, calculado com os valores desse cenário. Uma coluna chamada Valores Atuais mostra como estavam as células quando fez o resumo. As suas próprias células ficam como estavam.

Os cenários são guardados no livro. Um livro criado por outro programa mantém os seus cenários, e aqui pode vê-los. Uma cópia guardada como ficheiro .xls mais antigo ou como .ods não os contém, e ao guardar é avisado disso.

## Subtotal

Use isto para colocar uma linha de totais abaixo de cada grupo de linhas que têm a mesma entrada numa coluna, e um total geral no fim. A lista precisa de uma linha de cabeçalho, e deve estar ordenada pela coluna que agrupa, para que as entradas iguais fiquem juntas.

1. Selecione uma célula da lista.
2. Escolha **Subtotal** no grupo **Estrutura de Tópicos** do separador **Dados**.
3. Em **Em cada alteração em**, escolha a coluna que agrupa as linhas, como Região.
4. Em **Utilizar função**, escolha o que calcular: **Soma**, **Contar**, **Média**, **Máx.**, **Mín.** e outras.
5. Em **Acrescentar subtotal a**, assinale cada coluna a totalizar.
6. Deixe **Substituir subtotais atuais** assinalado para substituir os subtotais que já existam.
7. **Resumo abaixo dos dados** começa como a estrutura da folha o tem. Deixe-o assinalado para colocar cada linha de total abaixo do seu grupo, ou desassinale-o para colocar cada linha de total acima do seu grupo, com o total geral no topo. Prima **OK**.

Cada linha de total diz "Total Leste" (ou a entrada a que diz respeito) e contém uma fórmula SUBTOTAL, por isso deixa de fora as outras linhas de total. As linhas de cada grupo ficam agrupadas, por isso pode usar os botões 1, 2 e 3 ao lado das linhas para mostrar apenas os totais. Para retirar os totais, abra **Subtotal** de novo e prima **Remover Tudo**. Se os totais foram para o outro lado de uma folha que já tinha os seus próprios grupos, a barra de estado indica que esses grupos passam a ter as linhas de resumo nesse lado, e Remover Tudo repõe o lado como estava antes do primeiro subtotal, a não ser que o tenha alterado depois. Quando os totais estão acima, os botões da estrutura ficam nas linhas de total, por isso um botão de mais ou de menos ao lado de "Total Leste" mostra ou oculta as linhas de Leste abaixo dele. Se desassinalar **Substituir subtotais atuais**, os novos totais têm de ficar do mesmo lado que os que já existem. Caso contrário, nada é alterado e uma mensagem o indica. Acrescentar ou remover subtotais é um passo que pode anular.

## Filtro Avançado

Os botões de filtro escolhem linhas uma coluna de cada vez. **Avançado** (no grupo **Ordenar e Filtrar**) permite escrever as condições na folha, para que sejam tão longas quanto precisar.

1. Junto à lista, copie os cabeçalhos das colunas que quer testar para uma linha de células vazias.
2. Debaixo de cada cabeçalho, escreva uma condição. As condições na **mesma linha** têm de ser todas verdadeiras (isto é "e"). As condições em **linhas diferentes** são alternativas: uma linha da lista tem de cumprir apenas uma dessas linhas (isto é "ou").
3. Escolha **Avançado**. Confirme que **Intervalo da lista** é a lista com a sua linha de cabeçalho, e escreva as células dos seus cabeçalhos e condições em **Intervalo das condições**.
4. Escolha **Ocultar as outras linhas, na lista**, ou **Copiar as linhas para outro local** e escreva a primeira célula do local, como H1. Assinale **Omitir linhas que repetem uma anterior** para copiar apenas uma de cada.
5. Prima **OK**.

Como escrever uma condição:

- Uma palavra, como **An**, escolhe texto que começa por ela. Letras maiúsculas e minúsculas contam como iguais. **?** representa qualquer carácter e ***** qualquer sequência de carateres.
- Um número escolhe células que lhe sejam iguais.
- **=Ana** escolhe texto que é exatamente Ana. **=** sozinho escolhe células vazias.
- **>**, **>=**, **<**, **<=** e **<>** (diferente) antes de um número ou de uma palavra comparam com ele, como **>25**. **<>** sozinho escolhe células que não estão vazias.

Uma linha de condições sem nada escolhe todas as linhas. Para voltar a mostrar as linhas ocultas, escolha **Limpar**. Uma cópia é feita de imediato e não muda quando a lista muda. Filtro Avançado é um passo que pode anular.

## Validação de Dados

Use isto para indicar o que pode ser escrito em algumas células, para que uma entrada errada seja impedida ou questionada.

1. Selecione as células.
2. Escolha **Validação de Dados** no grupo **Ferramentas de Dados** do separador **Dados**.
3. No separador **Definições**, escolha o que **Permitir**: **Qualquer valor** (sem regra), **Número inteiro**, **Decimal**, **Lista**, **Data**, **Hora**, **Comprimento do texto** ou **Personalizado**.
4. Para um número, uma data, uma hora ou um comprimento de texto, escolha **Dados** (**entre**, **não está entre**, **igual a**, e assim por diante) e escreva os limites. Um limite pode ser um valor ou uma fórmula que começa por =.
5. Para uma **Lista**, escreva as opções separadas por ponto e vírgula, como Vermelho;Verde;Azul, ou escreva um intervalo de células depois de =, como =$A$1:$A$5. A célula passa a mostrar uma seta com as opções. Desligue **Lista pendente na célula** para ocultar a seta.
6. Para **Personalizado**, escreva uma fórmula que começa por =. A entrada é permitida quando a fórmula for verdadeira.
7. **Ignorar em branco** deixa passar uma célula vazia.

No separador **Mensagem de Entrada**, assinale a caixa e escreva um título e uma mensagem. Aparecem ao lado da célula sempre que ela for selecionada.

No separador **Alerta de Erro**, escolha o que acontece a uma entrada não permitida. **Parar** recusa-a. **Aviso** pergunta se deve mantê-la. **Informação** avisa a pessoa e mantém-na. Escreva um título e uma mensagem para o alerta.

**Assinalar Dados Inválidos** (ao lado de **Validação de Dados**) coloca um círculo vermelho à volta de cada célula da folha cujo valor a sua regra não permite, como um número que já estava lá antes da regra, ou o resultado de uma fórmula. Uma mensagem indica se todas as células estão corretas. Uma célula que corrija perde o seu círculo. **Limpar Círculos de Validação** retira todos os círculos.

**Limpar Tudo** retira as regras das células selecionadas. A nova regra substitui qualquer regra que as células selecionadas tivessem; as outras células mantêm as suas. Alterar regras é um passo que pode anular, e as regras são guardadas no ficheiro.

## Consolidar

Use isto para combinar intervalos semelhantes, como a mesma tabela em várias folhas, numa só tabela.

1. Escolha **Consolidar** no grupo **Ferramentas de Dados** do separador **Dados**.
2. Escolha a **Função** a usar na combinação, como **Soma** ou **Média**.
3. Escreva um intervalo na caixa e prima **Adicionar**. Use **Folha2!A1:C10** para um intervalo noutra folha. Acrescente cada intervalo que quer combinar. Selecione um intervalo na lista e prima **Eliminar** para o retirar.
4. Se os intervalos tiverem nomes na primeira linha, assinale **A linha superior contém os nomes das colunas**. Se tiverem nomes na primeira coluna, assinale **A coluna da esquerda contém os nomes das linhas**.
5. Em **Colocar o resultado em**, escreva a primeira célula do resultado.
6. Assinale **Criar ligações aos dados de origem** se cada resultado deve ser uma fórmula que lê as suas células de origem, para mudar quando elas mudarem. Sem essa opção, os resultados são números simples.
7. Prima **OK**.

Sem nenhum nome assinalado, combina-se a célula no mesmo lugar em cada intervalo (a primeira célula de cada intervalo, depois a segunda, e assim por diante). Com os nomes assinalados, combinam-se as células com os mesmos nomes, onde quer que estejam em cada intervalo, e um nome que apenas alguns intervalos tenham ainda recebe uma linha ou coluna. Consolidar é um passo que pode anular.

## Folha de Previsão

A Folha de Previsão cria uma nova folha com uma tabela e um gráfico de valores futuros, calculados a partir de uma linha temporal e de uma série de valores. Encontra a tendência e a sazonalidade repetida dos valores, e acrescenta uma faixa dentro da qual os valores futuros provavelmente se manterão.

1. Selecione a linha temporal e os valores, duas colunas lado a lado (a linha temporal primeiro). A linha temporal são datas ou números à mesma distância uns dos outros, como cada mês ou cada 5 unidades. Uma primeira linha de nomes fica de fora.
2. Escolha **Folha de Previsão** no grupo **Previsão** do separador **Dados**.
3. Uma imagem mostra a previsão, e muda à medida que altera as escolhas. Escolha **Gráfico de linhas** ou **Gráfico de colunas**.
4. Defina as escolhas:
   - **Intervalo da linha temporal** e **Intervalo dos valores** são as células a ler. Escreva aqui outras células se a seleção estiver errada.
   - **Início da previsão** fica vazio para começar depois do último ponto. Uma data ou número anterior ao último ponto começa aí e usa apenas os pontos anteriores, para poder comparar a previsão com o que aconteceu.
   - **Fim da previsão** é o último momento a prever. São previstos no máximo 10 000 pontos.
   - **Intervalo de confiança** indica a certeza da faixa, 95% para começar.
   - **Sazonalidade** é encontrada a partir dos valores, ou pode definir o comprimento da estação em pontos, ou escolher nenhuma. Os valores têm de conter duas estações completas.
   - **Preencher pontos em falta com** indica o que recebe um momento sem valor: uma reta entre os vizinhos, ou zero.
   - **Agregar duplicados utilizando** indica como os valores no mesmo momento são combinados: Média, Contar, CountA, Máx., Mediana, Mín. ou Soma.
   - **Incluir estatísticas de previsão** acrescenta uma tabela com Alfa, Beta, Gama, MASE, SMAPE, MAE e RMSE, que indicam o ajuste da previsão aos valores.
5. Se algo estiver errado, a caixa diz o quê em palavras simples (passos que não são iguais, pontos insuficientes, texto nos valores), e **Criar** fica à espera.
6. Prima **Criar**.

A nova folha é colocada antes da folha em que estava. A sua tabela tem as colunas Linha temporal, Valores, Previsão, Limite inferior de confiança e Limite superior de confiança. A Previsão e os limites são fórmulas que usam `PREVISÃO.ETS` e `INT.CONFIANÇA.PREVISÃO.ETS` sobre as próprias colunas de Linha temporal e Valores da tabela, por isso são calculados de novo quando altera um valor. O gráfico mostra os valores, a previsão e a faixa. Folha de Previsão é um passo que pode anular.

Os números podem diferir em alguns por cento dos de outros programas de folhas de cálculo, que usam a sua própria forma de ajustar a suavização, e uma previsão que um ficheiro já contém mantém os valores que o ficheiro guardou até que os dados que ela lê sejam alterados.

Um ficheiro com mais de 1 000 000 de pontos não é usado.
