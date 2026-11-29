# Controlar alterações, e aceitar ou rejeitar

<!-- keywords: comparar, comparar documentos, duas versões, o que mudou, controlar alterações, alterações controladas, revisões, marcação, aceitar, rejeitar, aceitar tudo, rejeitar tudo, exibir para revisão, marcação simples, todas as marcações, sem marcação, original, mostrar marcações, balões, painel de revisão, barra de alteração, inserção, exclusão, ctrl+shift+e, autor, revisor, nome de usuário, edições de outra pessoa, rastrear alterações, marcas de revisão, aceitar alterações, rejeitar alterações -->

O **Controlar Alterações** registra cada edição que você faz, para que você (ou outra pessoa) possa ver o que mudou e decidir se quer mantê-la. Use-o quando editar um documento que pertence a outra pessoa, ou que alguém vai revisar depois de você.

## Ativar e desativar o Controlar Alterações

Clique em **Revisão > Controlar Alterações**, ou pressione **Ctrl+Shift+E**. A barra de status, na parte inferior da janela, informa se ele está ativado. Um clique nessas palavras inverte a configuração. A configuração é salva no documento, por isso continua ativada quando o documento volta de outra pessoa.

Enquanto ele estiver ativado:

- **O que você digitar** é marcado como inserção.
- **O que você excluir** não é removido. Ele permanece no texto, riscado, para que possa ser restaurado. A única exceção é o texto que você mesmo digitou com o controle ativado: ao excluí-lo, ele simplesmente desaparece, porque ninguém mais o viu.
- **Uma quebra de parágrafo que você fizer** (Enter) é marcada como inserida, e uma que você excluir (Backspace no início de um parágrafo) é marcada como excluída.
- **Uma mudança de aparência** (negrito, fonte, tamanho, cor, alinhamento, recuos ou estilo) é registrada com a forma como o texto estava antes.

Cada alteração é salva com quem a fez e quando. O nome é o que aparece em **Arquivo > Opções**, em **Nome de usuário**. Altere-o ali se estiver errado.

Cada edição é uma etapa, por isso **Ctrl+Z** a desfaz como faz com qualquer outra edição.

## Como uma alteração aparece

Por padrão, as alterações de cada pessoa têm uma cor própria. A primeira pessoa cuja alteração o documento exibe recebe a primeira cor, a seguinte recebe a segunda, e assim por diante, e cada pessoa mantém a mesma cor enquanto o documento estiver aberto. O texto inserido é sublinhado na cor da pessoa, e o texto excluído é riscado. O texto que foi movido aparece em verde: riscado duplo onde saiu e sublinhado duplo onde chegou. O texto cuja formatação foi alterada fica em negrito. Uma barra na margem esquerda marca cada linha que tem alguma alteração.

Você pode mudar tudo isso. Clique em **Revisão > Controle > Opções de Controle de Alterações** para abrir a caixa **Opções de Controle de Alterações**. Em **Marcação**, cada tipo de alteração tem um **Estilo** e uma **Cor**:

- **Inserções**: sublinhado, sublinhado duplo, tachado, negrito, itálico, apenas cor, ou (nenhum).
- **Exclusões**: tachado, tachado duplo, oculta, circunflexo, ou apenas cor. Com **Oculta**, as palavras excluídas são retiradas da linha. Com **Circunflexo**, elas também são retiradas, e um pequeno ^ mostra onde estavam. O texto movido para outro lugar também é retirado quando você escolhe **Balões** para as exclusões, mas não de outra forma.
- **Movido de** e **Movido para**: os estilos e cores do texto movido. Estão disponíveis enquanto **Controlar movimentos** estiver marcado. Se você desmarcá-lo, o texto movido aparece como uma exclusão comum e uma inserção comum.
- **Formatação**: negrito, apenas cor, ou (nenhum). Se você desmarcar **Controlar formatação**, as mudanças de formatação não são marcadas no texto.
- **Barras de alteração**: borda esquerda, borda direita, borda externa (o lado direito de uma página ímpar e o lado esquerdo de uma par), ou (nenhuma), e a cor da barra.

Cada caixa **Cor** oferece **Por autor** (a cor própria de cada pessoa) ou uma só cor para todas as pessoas. Essas escolhas são suas. Elas ficam guardadas neste computador, não no documento, valem para todos os documentos e todas as janelas abertas, e cada janela muda assim que você clica em **OK**. As barras são desenhadas da mesma forma na tela, na impressão e em PDF sempre que as marcações estiverem visíveis.

## Escolher o que você vê: Exibir para Revisão

Clique em **Revisão > Exibir para Revisão** e escolha uma opção:

- **Todas as Marcações** mostra todas as alterações no texto, com as barras na margem.
- **Marcação Simples** mostra o documento como ficará com as alterações aceitas, e uma barra na margem ao lado de cada linha que tem alguma alteração.
- **Sem Marcação** mostra o documento como ficará com todas as alterações aceitas, e nada além disso.
- **Original** mostra o documento como era antes de qualquer alteração: o texto excluído volta, e o texto inserido desaparece.

Essas opções mudam apenas o que você vê. Elas nunca alteram o documento e não são salvas com ele. Um documento que tenha alterações é aberto com **Todas as Marcações**.

**Revisão > Mostrar Marcações** escolhe quais tipos de alteração são exibidos: **Inserções e Exclusões**, **Formatação** e **Comentários**. Abaixo deles, escolha como o texto excluído é exibido. **Mostrar Todas as Revisões Embutidas** mantém o texto excluído no texto, riscado. **Mostrar Revisões em Balões** retira o texto excluído da linha e o coloca em um balão na margem. **Mostrar Somente Comentários e Formatação em Balões** mantém as inserções e exclusões no texto.

## Aceitar ou rejeitar alterações

Aceitar uma alteração é mantê-la definitivamente. Rejeitá-la é desfazê-la.

- **Revisão > Aceitar** aceita a alteração em que está o cursor (ou cada alteração do texto selecionado) e depois passa para a próxima. **Revisão > Rejeitar** faz o mesmo, desfazendo a alteração.
- Clique na seta sob **Aceitar** ou **Rejeitar** para mais opções: **Aceitar Todas as Alterações Mostradas**, **Aceitar Todas as Alterações** e **Aceitar Todas as Alterações e Parar o Controle**; e **Rejeitar Todas as Alterações Mostradas** e **Rejeitar Todas as Alterações**. "Mostradas" significa as alterações dos tipos que **Mostrar Marcações** deixou ativados (e, no painel **Revisão**, o revisor que você escolheu).
- **Anterior** e **Próxima**, no grupo **Alterações**, passam de uma alteração para a seguinte sem mudar nada. Com o cursor no início absoluto do texto, de um cabeçalho ou de uma nota, **Próxima** vai para uma alteração que começa exatamente ali.

Cada uma dessas ações é uma etapa, por isso **Ctrl+Z** devolve o documento exatamente como estava.

Aceitar uma exclusão remove o texto definitivamente. Rejeitar uma inserção também remove o texto. Aceitar uma inserção mantém o texto e remove a marca de que ele era novo. Rejeitar uma exclusão mantém o texto e remove o tachado. Rejeitar uma mudança de aparência devolve a aparência que o texto tinha. O texto movido é um par de alterações, uma onde saiu e outra onde chegou, unidas pelo nome do movimento. Quando o par está marcado com o mesmo nome, como outros programas o salvam, aceitar ou rejeitar uma das metades faz o mesmo com a outra, de modo que o texto é movido definitivamente ou devolvido ao lugar. Um nome usado mais de uma vez, ou que tenha apenas uma metade, não une nada: cada metade é uma alteração independente.

## O painel Revisão

Clique em **Revisão > Painel de Revisão** para abrir uma lista das alterações do documento: o tipo, quem a fez, quando e as palavras. Um clique em uma delas a mostra no texto. Use **Aceitar**, **Rejeitar**, **Anterior** e **Próxima** sob a lista, ou escolha um revisor na caixa acima dela para ver apenas as alterações dessa pessoa.

## Alterações em cabeçalhos, rodapés, notas e tabelas

As alterações feitas por outras pessoas em um cabeçalho, um rodapé, uma nota de rodapé ou uma nota de fim são exibidas e listadas como as alterações do texto, inclusive um cabeçalho ou rodapé que nenhuma página usa (o das páginas pares, quando o documento não usa páginas pares e ímpares diferentes): **Próxima** passa por ele, e **Aceitar** e **Rejeitar** fazem a alteração para a qual você foi por último. **Próxima**, **Anterior**, **Aceitar**, **Rejeitar** e o painel **Revisão** levam você ao cabeçalho, rodapé ou nota que contém a alteração, e a ordem é primeiro o texto, depois as notas de rodapé, depois os cabeçalhos e rodapés. **Aceitar Todas** e **Rejeitar Todas** abrangem todos eles.

Suas próprias alterações em um cabeçalho, rodapé, nota de rodapé ou nota de fim são registradas do mesmo modo que no texto: digitar, excluir, colar, a aparência do texto e substituir palavras. **Inserir Nota de Rodapé** e **Inserir Nota de Fim** registram a marca no texto e a nota como uma única alteração inserida: **Aceitar** mantém as duas e **Rejeitar** retira as duas, e, se você excluir uma nota que você mesmo inseriu, ela simplesmente desaparece. Se você excluir uma nota feita por outra pessoa, a marca no texto e as palavras da nota são marcadas como excluídas. Se você recortar ou copiar um texto que tenha uma marca de nota e colá-lo com o Controlar Alterações ativado, a marca colada recebe uma nota nova, uma cópia limpa das palavras, registrada como uma única alteração inserida. Se as palavras de uma nota copiada tiverem alterações controladas, a nota colada as mantém como estão lidas: as inserções são mantidas e as exclusões são deixadas de fora. Todas as notas do texto recortado ou copiado são copiadas; quando as notas juntas somam mais de 200.000 caracteres, nada é recortado ou copiado, e uma mensagem informa isso. Em um documento com primeira página diferente ou com páginas pares e ímpares diferentes, uma alteração vai para o cabeçalho ou rodapé da página em que você está. Um documento que você só pode ler não permite alterar cabeçalho, rodapé ou nota. Ao salvar como arquivo de texto OpenDocument (.odt), as alterações nos cabeçalhos e rodapés se tornam palavras simples, e **Arquivo > Informações > Verificar Compatibilidade** informa isso. Inserir um cabeçalho ou rodapé que não existia não é marcado; as palavras que você digitar nele são alterações inseridas, e rejeitá-las deixa um cabeçalho vazio, que tem a mesma aparência de um cabeçalho inexistente.

As alterações em tabelas também são listadas, no texto, nos cabeçalhos e nos rodapés: uma linha ou célula inserida ou excluída, células que foram mescladas e uma mudança de aparência de uma tabela, de uma linha ou de uma célula. Uma barra na margem marca as linhas da linha ou célula. Aceitar uma linha excluída, ou rejeitar uma inserida, remove a linha e suas palavras. Uma linha em que todas as células têm a alteração é a alteração daquela linha. Quando um arquivo registra uma mudança de aparência da tabela e também de cada uma de suas linhas e células (uma coluna acrescentada, um novo estilo de tabela, uma célula sombreada, uma linha mais alta), a lista a mostra como uma única alteração, **Tabela formatada**, e Aceitar e Rejeitar fazem tudo em uma só etapa. Rejeitar uma mudança de aparência devolve a aparência que a tabela, a linha ou a célula tinha, e rejeitar uma mesclagem separa as células novamente. Quando retirar uma alteração quebraria a tabela, a alteração é mantida no lugar, e a mensagem informa quantas foram mantidas. Isso acontece com uma célula unida a outras para baixo, que permanece e perde a marca, e com uma mudança da grade que as linhas não conseguem acompanhar, que permanece como uma alteração que você pode aceitar. Alterações dentro de uma tabela em uma nota de rodapé são mantidas como foram escritas: não são listadas, e Aceitar e Rejeitar não agem sobre elas.

Um movimento é uma linha na lista e uma alteração na contagem que **Aceitar Todas** e **Rejeitar Todas** informam: sua outra metade e as marcas de parágrafo que foram com ele são resolvidas junto. Alterações dentro de uma caixa de texto são listadas uma a uma, depois das alterações do texto e antes das que estão nas notas de rodapé. **Próxima** e **Anterior** abrem a caixa para digitação, com a alteração selecionada, e **Aceitar** e **Rejeitar** resolvem essa alteração, cada uma como uma etapa. Mover o cursor dentro da caixa aberta faz **Próxima** e **Anterior** continuarem a partir do cursor. Uma caixa resolvida uma alteração de cada vez é salva sem a cópia que os programas antigos leem, como acontece quando você digita em uma caixa. As primeiras 200 caixas que contêm alterações são listadas dessa forma. Uma caixa de texto que faz parte de um grupo, ou cujas palavras continuam em outras caixas, uma caixa dentro de outra caixa, uma caixa em cabeçalho ou nota, e as caixas além das primeiras 200 não podem ser abertas dessa forma: o painel **Revisão** conta as alterações delas em uma linha abaixo da lista, e somente **Aceitar Todas** e **Rejeitar Todas** as resolvem.

Uma alteração na numeração de um parágrafo é listada como **Numerado** ou **Numeração alterada**. Quando uma mudança de aparência de um parágrafo registrou a lista e o nível que ele tinha, rejeitá-la coloca o parágrafo de volta nessa lista, nesse nível (ou o retira da lista em que não estava). Uma alteração que apenas mantém a numeração antiga como rótulo (como alguns programas a salvam) não indica nenhuma lista para a qual voltar: aceitá-la mantém a numeração, e rejeitá-la retira a numeração somente quando o rótulo está vazio; caso contrário, deixa a alteração no lugar e a conta como mantida. Rejeitar uma numeração que foi acrescentada devolve ao parágrafo o que o estilo dele define (um estilo de título que tenha numeração a mantém), e nenhuma numeração onde o estilo não tem nenhuma. Se a lista que uma alteração recolocaria não existe mais no documento, nada sobre aquele parágrafo muda, e a alteração é contada como mantida.

Uma alteração em uma seção (tamanho do papel, orientação, margens, colunas, numeração de páginas ou tipo de quebra) é listada como **Seção formatada**, no parágrafo que termina a seção, ou no fim do texto para a última seção. Aceitá-la mantém a seção como está e descarta o registro, e rejeitá-la devolve as propriedades que o registro guardou, e as páginas são recalculadas de imediato. Os cabeçalhos e rodapés que uma seção indica não mudam. Se as propriedades antigas do registro não puderem ser lidas, rejeitar deixa a seção e a alteração como estão e a conta como mantida; nada é substituído por uma página padrão. Quando **Aceitar Todas** ou **Rejeitar Todas** também retira uma quebra de seção ou a recoloca, a alteração de cada seção é resolvida antes, para que nenhuma fique para trás.

Uma alteração que não pode ser resolvida sem danificar o documento (uma tabela que se quebraria, uma lista ou seção cujo estado antigo não pode ser recolocado, uma caixa de texto grande demais para ser gravada de volta) é mantida como está, e a mensagem após **Aceitar Todas** ou **Rejeitar Todas** informa quantas foram mantidas.

## Quais alterações são registradas e quais não são

Estas alterações são registradas enquanto o Controlar Alterações estiver ativado: digitar, excluir e colar texto, inclusive em cabeçalhos, rodapés, notas de rodapé e notas de fim; Enter; substituir palavras; inserir uma nota de rodapé ou de fim; a aparência do texto e dos parágrafos (fontes, tamanhos, cores, alinhamento, espaçamento, bordas e estilos); **Alterar Maiúsculas/Minúsculas**; símbolos e caracteres especiais; quebras de página e de coluna; o marcador de parágrafo de uma quebra de seção; e, em tabelas, uma linha que você insere (com **Inserir Acima** ou **Inserir Abaixo**, ou com Tab na última célula), uma linha que você exclui, uma tabela que você exclui, uma tabela que você insere, e uma mudança de aparência da tabela feita ao acrescentar uma coluna com **Inserir à Esquerda** ou **Inserir à Direita**, ao escolher um estilo de tabela, ao sombrear células ou ao definir a altura de uma linha. Uma mudança de aparência da tabela é listada como uma única alteração, **Tabela formatada**, e uma coluna que você acrescentou permanece quando você rejeita a alteração, como acontece nos arquivos do outro programa; exclua-a você mesmo. Uma linha que você insere ou exclui é listada no painel **Revisão** como uma única alteração, com suas palavras, e **Aceitar** e **Rejeitar** a mantêm ou a retiram. Excluir uma linha que contém uma tabela marca também as linhas dessa tabela. Uma linha que outra pessoa inseriu e você excluiu carrega as duas alterações, e **Aceitar** ou **Rejeitar** a retira. Uma linha que você mesmo inseriu desaparece definitivamente quando você a exclui.

Estas alterações são feitas normalmente, sem marca, e a barra de status exibe "Esta alteração não foi registrada como alteração controlada." a cada vez: marcadores, numeração e os demais comandos de lista; **Aumentar Recuo** e **Diminuir Recuo**; configuração de página, colunas, margens e numeração de linhas; um número de página ou outro campo inserido em um cabeçalho ou rodapé; a inserção de sumário, índice, campo, link ou controle de conteúdo; imagens, gráficos, equações, caixas de texto e formas desenhadas; excluir colunas ou células, mesclar, dividir e as demais mudanças de aparência de uma tabela (bordas, larguras e similares); excluir uma linha que faz parte de uma célula unida para baixo entre linhas; classificar parágrafos ou as linhas de uma tabela; e mover uma tabela ou uma seção. Ao digitar, a mensagem aparece uma vez, não a cada tecla. **Desfazer** desfaz qualquer uma delas em uma única etapa.

Algumas ações não são feitas de forma alguma enquanto o Controlar Alterações está ativado, porque, sem marca, danificariam uma alteração registrada: em uma tabela que tenha uma linha inserida ou excluída, **Excluir Colunas**, **Excluir Células**, **Mesclar Células**, **Dividir Células**, **Converter em Texto** e colar sobre células. A barra de status informa isso. Aceite ou rejeite antes as alterações dessa tabela, ou desative o Controlar Alterações. Em um documento que bloqueia o Controlar Alterações como ativado, em que você não pode aceitar nem rejeitar, essas ações também são feitas, e a barra de status informa que a alteração não foi registrada.

Alterações que outros programas registraram em numeração e em seções são listadas e podem ser aceitas e rejeitadas, como descrito acima.

## Comparar duas versões

Comparar encontra as diferenças entre duas versões de um documento e as mostra como alterações controladas.

1. Abra a versão mais antiga. Ela é o **original**.
2. Clique em **Comparar** no grupo **Comparar** da guia **Revisão**.
3. Clique em **Procurar** e escolha a versão mais recente. Ela é a versão **revisada**.
4. Digite o nome com que as alterações serão assinadas. Marque as opções desejadas, como ignorar maiúsculas e minúsculas. **Localizar texto que foi movido** e **Localizar alterações de formatação** estão ativadas, a menos que você as desative.
5. Clique em **OK**.

Uma nova janela se abre com o texto original e as alterações que o transformam no texto revisado. Seus dois arquivos não são alterados. Use **Aceitar** e **Rejeitar** como faz com qualquer alteração controlada. Se você aceitar todas as alterações, obtém o texto revisado. Se rejeitar todas, obtém o texto original.

Comparar analisa o texto do corpo do documento, suas notas de rodapé, seus cabeçalhos e rodapés e as tabelas do corpo. Ainda não analisa notas de fim nem caixas de texto. Quando algo que difere está em um lugar que Comparar não consegue mostrar, ele informa quantas diferenças não pôde mostrar e de que tipo, e deixa essa parte como estava no original.

As tabelas do corpo são comparadas linha por linha e célula por célula. Uma linha que existe apenas na versão revisada é mostrada como linha inserida, e uma que existe apenas no original, como linha excluída. Uma tabela que existe em apenas uma das versões é mostrada como tabela inserida ou excluída. Linhas presentes nas duas versões são comparadas célula por célula. Duas tabelas são a mesma tabela com linhas alteradas quando pelo menos metade das células que têm palavras na maior também têm as mesmas palavras na outra, contando cada célula uma vez. Se menos células coincidirem, a tabela antiga é mostrada como excluída e a nova como inserida. Comparar não mostra uma coluna acrescentada ou retirada, células unidas ou divididas, nem uma tabela dentro de outra tabela. Ele conta cada uma, informa isso e deixa essa tabela como estava. Uma tabela em um cabeçalho, rodapé ou nota de rodapé é comparada apenas célula por célula.

Um parágrafo de 12 palavras ou mais que foi cortado de um lugar e colocado em outro é mostrado como **movimento**: um registro onde o texto saiu e outro onde ele chegou. Aceitar ou rejeitar um deles faz o mesmo com os dois. O parágrafo precisa ser o mesmo, ou pelo menos 9 em cada 10 palavras devem ser iguais e, em sua maioria, na mesma ordem; caso contrário, é mostrado como uma exclusão e uma inserção. Palavras que diferem dentro de um parágrafo movido são mostradas como inserções e exclusões dentro do movimento.

Texto que é igual nas duas versões, mas tem aparência diferente, é mostrado como **alteração de formatação**. Comparar verifica negrito, itálico, sublinhado, tamanho, fonte, cor, realce e o estilo, o alinhamento, os recuos e o espaçamento de um parágrafo. Rejeitar a alteração devolve a aparência antiga.

Se os dois documentos tiverem alterações demais, Comparar informa isso. Nesse caso, mostra alguns parágrafos como substituídos por inteiro, e pode não procurar movimentos ou mudanças de formatação em todos eles. Quando dois trechos longos de texto não têm nada em comum, Comparar mostra todo o trecho antigo como excluído e todo o trecho novo como inserido, e informa isso. O texto novo mantém seus estilos, listas, negrito e itálico, mas não suas cores de texto, sombreamento nem o espaçamento entre parágrafos. Imagens, campos, links e marcas de nota de rodapé ou de fim em um texto que Comparar insere como novo não são levados para ele; Comparar os conta e informa quantos são. Também deixa de marcar linhas e tabelas quando um documento tem mais de 5.000 linhas a marcar, e conta as demais.
