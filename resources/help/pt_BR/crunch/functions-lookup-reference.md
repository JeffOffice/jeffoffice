# Funções de pesquisa e referência
<!-- keywords: funções, ADDRESS, ENDEREÇO, AREAS, ÁREAS, COLUMN, COLUNA, COLUMNS, COLUNAS, FILTER, FILTRO, FORMULATEXT, TEXTOFÓRMULA, GETPIVOTDATA, LERDADOSDINÂMICOS, HLOOKUP, PROCH, HYPERLINK, HIPERLINK, INDEX, ÍNDICE, INDIRECT, INDIRETO, LOOKUP, PROC, MATCH, CORRESP, OFFSET, DESLOC, ROW, LIN, ROWS, LINS, SORT, CLASSIFICAR, SORTBY, CLASSIFICARPOR, TRANSPOSE, TRANSPOR, UNIQUE, EXCLUSIVO, VLOOKUP, PROCV, XLOOKUP, PROCX, XMATCH, CORRESPX -->

Estas são as funções de pesquisa e referência que o JeffCrunch pode calcular. Cada uma mostra como é escrita, o que faz e o que é cada um dos seus argumentos. Um argumento entre colchetes é opcional, e "..." significa que você pode informar quantos outros forem necessários após o último. Para experimentar uma delas, veja [Escolher uma função](insert-function). Enquanto você digita uma função em uma célula, uma pequena dica abaixo da célula mostra os seus argumentos, e um clique no nome da função na dica abre a sua entrada aqui.

## ADDRESS

`ADDRESS(núm_linha, núm_coluna, [núm_abs], [a1], [texto_planilha])`

Escreve o endereço de uma célula como texto, a partir dos seus números de linha e coluna.

- `núm_linha`: O número da linha no intervalo, contando a primeira linha como 1.
- `núm_coluna`: O número da coluna no intervalo, contando a primeira coluna como 1.
- `núm_abs` (opcional): Quanto do endereço fica fixo: 1 tudo, 2 somente a linha, 3 somente a coluna, 4 nada.
- `a1` (opcional): Verdadeiro ou omitido para ler o endereço como letra de coluna e número de linha; falso para lê-lo como números de linha e coluna.
- `texto_planilha` (opcional): O nome da planilha a colocar antes do endereço.

## AREAS

`AREAS(referência)`

Informa o número de blocos separados de células em uma referência.

- `referência`: Uma célula ou um intervalo de células.

## COLUMN

`COLUNA([referência])`

Informa o número da coluna de uma célula.

- `referência` (opcional): Uma célula ou um intervalo de células.

## COLUMNS

`COLUNAS(matriz)`

Conta as colunas de um intervalo de células.

- `matriz`: Um intervalo de células, ou uma lista de valores escrita entre chaves.

## FILTER

`FILTRO(matriz, incluir, [se_vazio])`

Retorna as linhas ou colunas de um intervalo que passam por um teste.

- `matriz`: Um intervalo de células, ou uma lista de valores escrita entre chaves.
- `incluir`: Uma coluna ou linha de valores verdadeiro e falso, um para cada linha ou coluna do intervalo: verdadeiro mantém a linha ou coluna.
- `se_vazio` (opcional): O que retornar quando nenhuma linha ou coluna passa no teste (o erro #CÁLC! se for omitido).

## FORMULATEXT

`TEXTOFÓRMULA(referência)`

Informa a fórmula de uma célula como texto.

- `referência`: Uma célula ou um intervalo de células.

## GETPIVOTDATA

`LERDADOSDINÂMICOS(campo_dados, tabela_dinâmica, [campo1], [item1], ...)`

Retorna o valor que uma tabela dinâmica mostra para um valor e para os itens de suas linhas e colunas. Uma célula da tabela é o segundo argumento; os campos informados devem ser os primeiros das linhas ou das colunas.

- `campo_dados`: O nome do valor a obter, entre aspas, como a tabela dinâmica o mostra ("Soma de Valor").
- `tabela_dinâmica`: Qualquer célula da tabela dinâmica.
- `campo1` (opcional): O nome de um campo das linhas ou das colunas, entre aspas (pode ser omitido junto com o seu item).
- `item1` (opcional): O item desse campo para o qual obter o valor, entre aspas.
- `...`: Quantos outros forem necessários, do mesmo tipo do anterior.

## HLOOKUP

`PROCH(valor_procurado, matriz_tabela, núm_índice_linha, [procurar_intervalo])`

Procura um valor na primeira linha de uma tabela e retorna um valor da mesma coluna.

- `valor_procurado`: O valor a procurar.
- `matriz_tabela`: O intervalo de células em que procurar; o valor procurado deve estar em sua primeira coluna.
- `núm_índice_linha`: O número da linha da tabela de onde retornar um valor, contando a primeira linha como 1.
- `procurar_intervalo` (opcional): Falso encontra uma correspondência exata; verdadeiro ou omitido encontra o valor mais próximo abaixo dele (a primeira linha precisa estar classificada em ordem crescente).

## HYPERLINK

`HIPERLINK(local_link, [nome_amigável])`

Cria uma célula que abre um link quando é clicada.

Mantenha **Ctrl** pressionada e clique na célula para seguir o link, ou selecione a célula e use **Abrir Link**. Isso funciona quando o endereço é digitado na fórmula entre aspas, como em `HIPERLINK("https://example.org"; "Ir")`. Um endereço calculado a partir de outras células é mostrado, mas não é seguido.

- `local_link`: Para onde o link leva: um endereço da web, um arquivo ou um local nesta pasta de trabalho.
- `nome_amigável` (opcional): O texto a mostrar na célula (o próprio link, se omitido).

## INDEX

`ÍNDICE(matriz, núm_linha, [núm_coluna], [núm_área])`

Retorna o valor em uma linha e coluna de um intervalo de células.

- `matriz`: Um intervalo de células, ou uma lista de valores escrita entre chaves.
- `núm_linha`: O número da linha no intervalo, contando a primeira linha como 1.
- `núm_coluna` (opcional): O número da coluna no intervalo, contando a primeira coluna como 1.
- `núm_área` (opcional): Qual intervalo usar quando o primeiro argumento indica vários (1 para o primeiro).

## INDIRECT

`INDIRETO(texto_ref, [a1])`

Retorna a célula para a qual aponta um endereço escrito como texto.

- `texto_ref`: Um endereço escrito como texto, como "B5".
- `a1` (opcional): Verdadeiro ou omitido para ler o endereço como letra de coluna e número de linha; falso para lê-lo como números de linha e coluna.

## LOOKUP

`PROC(valor_procurado, vetor_pesquisa, [vetor_resultado])`

Procura um valor em uma linha ou coluna e retorna o valor da mesma posição em outra.

- `valor_procurado`: O valor a procurar.
- `vetor_pesquisa`: A única linha ou a única coluna de células em que procurar.
- `vetor_resultado` (opcional): A única linha ou a única coluna de células de onde retornar o resultado.

## MATCH

`CORRESP(valor_procurado, matriz_procurada, [tipo_correspondência])`

Informa a posição de um valor em uma lista.

- `valor_procurado`: O valor a procurar.
- `matriz_procurada`: O intervalo de células, uma linha ou uma coluna, em que procurar.
- `tipo_correspondência` (opcional): 1 ou omitido encontra o maior valor que não seja maior que ele (a lista precisa estar em ordem crescente); 0 encontra uma correspondência exata; -1 encontra o menor valor que não seja menor que ele (a lista precisa estar em ordem decrescente).

## OFFSET

`DESLOC(referência, linhas, colunas, [altura], [largura])`

Retorna as células a um determinado número de linhas e colunas de uma célula inicial.

- `referência`: Uma célula ou um intervalo de células.
- `linhas`: Quantas linhas mover: positivo para baixo, negativo para cima.
- `colunas`: Quantas colunas mover: positivo para a direita, negativo para a esquerda.
- `altura` (opcional): Quantas linhas de altura terá o resultado.
- `largura` (opcional): Quantas colunas de largura terá o resultado.

## ROW

`LIN([referência])`

Informa o número da linha de uma célula.

- `referência` (opcional): Uma célula ou um intervalo de células.

## ROWS

`LINS(matriz)`

Conta as linhas de um intervalo de células.

- `matriz`: Um intervalo de células, ou uma lista de valores escrita entre chaves.

## SORT

`CLASSIFICAR(matriz, [índice_classificação], [ordem_classificação], [por_coluna])`

Retorna um intervalo com suas linhas ou colunas colocadas em ordem.

- `matriz`: Um intervalo de células, ou uma lista de valores escrita entre chaves.
- `índice_classificação` (opcional): O número da coluna (ou linha) pela qual classificar (1, se omitido).
- `ordem_classificação` (opcional): 1 ou omitido para crescente; -1 para decrescente.
- `por_coluna` (opcional): Verdadeiro para trabalhar com colunas; falso ou omitido para trabalhar com linhas.

## SORTBY

`CLASSIFICARPOR(matriz, matriz_ordem1, [ordem_classificação1], ...)`

Retorna um intervalo colocado na ordem de um ou mais outros intervalos.

- `matriz`: Um intervalo de células, ou uma lista de valores escrita entre chaves.
- `matriz_ordem1`: O intervalo de células pelo qual colocar o primeiro intervalo em ordem; deve ter o mesmo tamanho do primeiro.
- `ordem_classificação1` (opcional): 1 ou omitido para crescente; -1 para decrescente.
- `...`: Quantos outros forem necessários, do mesmo tipo do anterior.

## TRANSPOSE

`TRANSPOR(matriz)`

Transforma linhas em colunas e colunas em linhas.

- `matriz`: Um intervalo de células, ou uma lista de valores escrita entre chaves.

## UNIQUE

`EXCLUSIVO(matriz, [por_coluna], [aparece_uma_vez])`

Retorna as linhas ou colunas diferentes de um intervalo.

- `matriz`: Um intervalo de células, ou uma lista de valores escrita entre chaves.
- `por_coluna` (opcional): Verdadeiro para trabalhar com colunas; falso ou omitido para trabalhar com linhas.
- `aparece_uma_vez` (opcional): Verdadeiro para retornar somente os itens que aparecem uma única vez; falso ou omitido para retornar cada item diferente.

## VLOOKUP

`PROCV(valor_procurado, matriz_tabela, núm_índice_coluna, [procurar_intervalo])`

Procura um valor na primeira coluna de uma tabela e retorna um valor da mesma linha.

- `valor_procurado`: O valor a procurar.
- `matriz_tabela`: O intervalo de células em que procurar; o valor procurado deve estar em sua primeira coluna.
- `núm_índice_coluna`: O número da coluna da tabela de onde retornar um valor, contando a primeira coluna como 1.
- `procurar_intervalo` (opcional): Falso encontra uma correspondência exata; verdadeiro ou omitido encontra o valor mais próximo abaixo dele (a primeira coluna precisa estar classificada em ordem crescente).

## XLOOKUP

`PROCX(valor_procurado, matriz_procurada, matriz_retorno, [se_não_encontrado], [modo_correspondência], [modo_pesquisa])`

Procura um valor em uma lista e retorna o item correspondente de outra lista.

- `valor_procurado`: O valor a procurar.
- `matriz_procurada`: O intervalo de células, uma linha ou uma coluna, em que procurar.
- `matriz_retorno`: O intervalo de células de onde retornar o resultado da correspondência.
- `se_não_encontrado` (opcional): O que retornar quando não há correspondência (o erro #N/D se for omitido).
- `modo_correspondência` (opcional): 0 ou omitido para correspondência exata; -1 para o próximo menor; 1 para o próximo maior; 2 para usar curingas.
- `modo_pesquisa` (opcional): 1 ou omitido para pesquisar do primeiro; -1 do último; 2 ou -2 para uma pesquisa binária em uma lista classificada.

## XMATCH

`CORRESPX(valor_procurado, matriz_procurada, [modo_correspondência], [modo_pesquisa])`

Informa a posição de um valor em uma lista, com opções de como corresponder e em que sentido procurar.

- `valor_procurado`: O valor a procurar.
- `matriz_procurada`: O intervalo de células, uma linha ou uma coluna, em que procurar.
- `modo_correspondência` (opcional): 0 ou omitido para correspondência exata; -1 para o próximo menor; 1 para o próximo maior; 2 para usar curingas.
- `modo_pesquisa` (opcional): 1 ou omitido para pesquisar do primeiro; -1 do último; 2 ou -2 para uma pesquisa binária em uma lista classificada.
