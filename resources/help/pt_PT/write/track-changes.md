# Controlar alterações e aceitá-las ou rejeitá-las

<!-- keywords: comparar, comparar documentos, duas versões, o que mudou, controlar alterações, alterações controladas, revisões, marcação, aceitar, rejeitar, aceitar tudo, rejeitar tudo, mostrar para revisão, marcação simples, toda a marcação, sem marcação, original, mostrar marcação, balões, painel de revisão, barra de alteração, inserção, eliminação, ctrl+shift+e, autor, revisor, nome de utilizador, edições de outra pessoa -->

O **Controlar Alterações** regista cada edição que faz, para que você (ou outra pessoa) possa ver o que mudou e decidir se a deve manter. Use-o quando editar um documento que pertence a outra pessoa, ou que alguém vai rever depois de si.

## Ativar e desativar o Controlar Alterações

Clique em **Rever > Controlar Alterações**, ou prima **Ctrl+Shift+E**. A barra de estado, na parte inferior da janela, indica se está ativado. Se clicar nessas palavras, o estado inverte-se. A definição é guardada no documento, por isso continua ativada quando o documento regressa de outra pessoa.

Com o controlo ativado:

- **O que escreve** é marcado como uma inserção.
- **O que elimina** não é removido. Mantém-se no texto, riscado, para que possa ser repostо. A única exceção é o texto que escreveu a si próprio enquanto o controlo estava ativado: eliminá-lo remove-o simplesmente, porque ninguém mais o chegou a ver.
- **Uma quebra de parágrafo que faz** (Enter) é marcada como inserida, e uma que elimina (Backspace no início de um parágrafo) é marcada como eliminada.
- **Uma alteração de aspeto** (negrito, tipo de letra, tamanho, cor, alinhamento, avanços ou estilo) é registada com o aspeto que o texto tinha antes.

Cada alteração é guardada com quem a fez e quando. O nome é o que está em **Ficheiro > Opções**, em **Nome de utilizador**. Altere-o aí se estiver errado.

Cada edição é um passo, por isso **Ctrl+Z** a anula como faz com qualquer outra edição.

## Como é uma alteração

Por predefinição, as alterações de cada pessoa têm uma cor própria. A primeira pessoa cuja alteração o documento mostra recebe a primeira cor, a seguinte recebe a segunda, e assim por diante, e cada pessoa mantém a mesma cor enquanto o documento estiver aberto. O texto inserido é sublinhado com a cor da pessoa, e o texto eliminado é riscado. O texto que foi movido é verde: com duplo risco onde saiu, e com duplo sublinhado onde chegou. O texto cujo formato foi alterado fica a negrito. Uma barra na margem esquerda marca cada linha que tem uma alteração.

Pode alterar tudo isto. Clique em **Rever > Controlar Alterações > Opções de Controlo de Alterações** para abrir a caixa **Opções de Controlo de Alterações**. Em **Marcação**, cada tipo de alteração tem um **Aspeto** e uma **Cor**:

- **Inserções**: sublinhado, duplo sublinhado, riscado, negrito, itálico, apenas cor, ou (nenhum).
- **Eliminações**: riscado, duplo riscado, oculto, acento circunflexo, ou apenas cor. Com **Oculto**, as palavras eliminadas são retiradas da linha. Com **Acento circunflexo**, também são retiradas, e um pequeno ^ indica onde estavam. O texto movido para outro sítio também é retirado quando escolhe **Balões** para as eliminações, mas não de outra forma.
- **Movido de** e **Movido para**: os aspetos e cores do texto movido. Estão disponíveis enquanto **Controlar movimentos** estiver assinalado. Se o desassinalar, o texto movido aparece como uma eliminação e uma inserção comuns.
- **Formatação**: negrito, apenas cor, ou (nenhum). Se desassinalar **Controlar formatação**, as alterações de formatação não são marcadas no texto.
- **Barras de alteração**: limite esquerdo, limite direito, limite exterior (o lado direito de uma página ímpar e o lado esquerdo de uma página par), ou (nenhum), e a cor da barra.

Cada caixa de **Cor** oferece **Por autor** (a cor própria de cada pessoa) ou uma só cor para todas as pessoas. Estas escolhas são suas. Ficam guardadas neste computador, não no documento, aplicam-se a todos os documentos e a todas as janelas abertas, e cada janela muda assim que clicar em **OK**. As barras são desenhadas da mesma forma no ecrã, numa impressão e num PDF sempre que a marcação estiver visível.

## Escolher o que vê: Mostrar para Revisão

Clique em **Rever > Mostrar para Revisão** e escolha uma opção:

- **Toda a Marcação** mostra todas as alterações no texto, com as barras na margem.
- **Marcação Simples** mostra o documento tal como ficará com as alterações aceites, e uma barra na margem junto a cada linha que tem uma alteração.
- **Sem Marcação** mostra o documento tal como ficará com todas as alterações aceites, e nada mais.
- **Original** mostra o documento tal como era antes de qualquer alteração: o texto eliminado volta, e o texto inserido desaparece.

Estas opções alteram apenas o que vê. Nunca alteram o documento, e não são guardadas com ele. Um documento que tenha alterações abre-se com **Toda a Marcação**.

**Rever > Mostrar Marcação** escolhe que tipos de alteração são mostrados: **Inserções e Eliminações**, **Formatação** e **Comentários**. Por baixo, escolha como é mostrado o texto eliminado. **Mostrar Todas as Revisões Inseridas no Texto** mantém-no no texto, riscado. **Mostrar Revisões em Balões** retira o texto eliminado da linha e coloca-o num balão na margem. **Mostrar Apenas Comentários e Formatação em Balões** mantém as inserções e as eliminações no texto.

## Aceitar ou rejeitar alterações

Aceitar uma alteração é mantê-la de forma definitiva. Rejeitá-la é anulá-la.

- **Rever > Aceitar** aceita a alteração onde está o cursor (ou todas as alterações do texto que selecionou) e passa para a seguinte. **Rever > Rejeitar** faz o mesmo, anulando a alteração.
- Clique na seta sob **Aceitar** ou **Rejeitar** para mais opções: **Aceitar Todas as Alterações Mostradas**, **Aceitar Todas as Alterações** e **Aceitar Todas as Alterações e Parar o Controlo**; e **Rejeitar Todas as Alterações Mostradas** e **Rejeitar Todas as Alterações**. "Mostradas" significa as alterações dos tipos que **Mostrar Marcação** tem ativados (e, no painel **Revisão**, o revisor que escolheu).
- **Anterior** e **Seguinte**, no grupo **Alterações**, passam de uma alteração para a seguinte sem alterar nada. Com o cursor no início absoluto do texto, de um cabeçalho ou de uma nota, **Seguinte** vai para uma alteração que começa exatamente aí.

Cada uma destas ações é um passo, por isso **Ctrl+Z** repõe o documento exatamente como estava.

Aceitar uma eliminação remove o texto de forma definitiva. Rejeitar uma inserção também remove o texto. Aceitar uma inserção mantém o texto e remove a marca de que era novo. Rejeitar uma eliminação mantém o texto e remove o risco. Rejeitar uma alteração de aspeto repõe o aspeto que o texto tinha. O texto movido é um par de alterações, uma onde saiu e outra onde chegou, ligadas pelo nome da movimentação. Quando o par está marcado com o mesmo nome, como outros programas o guardam, aceitar ou rejeitar uma das metades faz o mesmo à outra, por isso o texto fica movido de forma definitiva ou volta ao seu lugar. Um nome usado mais do que uma vez, ou que tem apenas uma metade, não liga nada: cada metade é uma alteração própria.

## O painel Revisão

Clique em **Rever > Painel de Revisão** para abrir uma lista das alterações do documento: o tipo, quem a fez, quando e as palavras. Um clique numa delas mostra-a no texto. Use **Aceitar**, **Rejeitar**, **Anterior** e **Seguinte** sob a lista, ou escolha um revisor na caixa acima dela para ver apenas as alterações dessa pessoa.

## Alterações em cabeçalhos, rodapés, notas e tabelas

As alterações feitas por outras pessoas num cabeçalho, num rodapé, numa nota de rodapé ou numa nota de fim são mostradas e listadas como as do texto, incluindo um cabeçalho ou rodapé que nenhuma página usa (o das páginas pares, quando o documento não usa páginas pares e ímpares diferentes): **Seguinte** passa por cima dele, e **Aceitar** e **Rejeitar** fazem a alteração a que chegou por último. **Seguinte**, **Anterior**, **Aceitar**, **Rejeitar** e o painel **Revisão** levam-no ao cabeçalho, rodapé ou nota que tem a alteração, e a ordem é primeiro o texto, depois as notas de rodapé, depois os cabeçalhos e rodapés. **Aceitar Todas** e **Rejeitar Todas** abrangem todos eles.

As suas próprias alterações num cabeçalho, num rodapé, numa nota de rodapé ou numa nota de fim são registadas da mesma forma que no texto: escrever, eliminar, colar, o aspeto do texto e substituir palavras. Inserir Nota de Rodapé e Inserir Nota de Fim registam a marca no texto e a nota como uma só alteração inserida: **Aceitar** mantém as duas e **Rejeitar** retira as duas, e se eliminar uma nota que inseriu você mesmo, ela simplesmente desaparece. Se eliminar uma nota feita por outra pessoa, a marca no texto e as palavras da nota ficam ambas marcadas como eliminadas. Se recortar ou copiar texto que tenha uma marca de nota e o colar com o Controlar Alterações ativado, a marca colada recebe uma nota nova, uma cópia limpa das palavras, registada como uma só alteração inserida. Se as palavras de uma nota copiada tiverem alterações controladas, a nota colada fica com elas tal como se leem, com as inserções mantidas e as eliminações retiradas. Todas as notas do texto que recorta ou copia são copiadas; quando as notas juntas têm mais de 200 000 caracteres, nada é recortado ou copiado, e uma mensagem informa-o. Num documento com uma primeira página diferente ou com páginas pares e ímpares diferentes, uma alteração vai para o cabeçalho ou rodapé da página em que está. Um documento que só pode ler não lhe permite alterar um cabeçalho, um rodapé ou uma nota. Ao guardar como ficheiro de texto OpenDocument (.odt), as alterações em cabeçalhos e rodapés tornam-se simples palavras, e **Ficheiro > Informações > Verificar Compatibilidade** indica-o. Inserir um cabeçalho ou rodapé que não existia não é marcado; as palavras que escrever nele são alterações inseridas, e rejeitá-las deixa um cabeçalho vazio, que tem o mesmo aspeto de não haver nenhum.

As alterações às tabelas também são listadas, no texto e nos cabeçalhos e rodapés: uma linha ou célula inserida ou eliminada, células que foram unidas e uma alteração ao aspeto de uma tabela, de uma linha ou de uma célula. Uma barra na margem marca as linhas da linha ou da célula. Aceitar uma linha eliminada, ou rejeitar uma inserida, remove a linha e as suas palavras. Uma linha em que cada célula tem a alteração é a alteração dessa linha. Quando um ficheiro regista uma alteração ao aspeto de uma tabela na própria tabela e também em cada uma das suas linhas e células (uma coluna acrescentada, um novo estilo de tabela, uma célula sombreada, uma linha mais alta), a lista mostra-a como uma só alteração, **Tabela formatada**, e Aceitar e Rejeitar fazem tudo num só passo. Rejeitar uma alteração de aspeto repõe o aspeto que a tabela, a linha ou a célula tinham, e rejeitar uma união volta a separar as células. Quando retirar uma alteração estragaria a tabela, a alteração é mantida e a mensagem indica quantas foram mantidas. Isso acontece com uma célula unida a outras para baixo, que se mantém e perde a sua marca, e com uma alteração da grelha que as linhas não conseguem acompanhar, que se mantém como alteração que pode aceitar. As alterações dentro de uma tabela numa nota de rodapé são mantidas tal como foram escritas: não são listadas, e Aceitar e Rejeitar não atuam sobre elas.

Uma movimentação é uma linha na lista, e uma alteração na contagem que **Aceitar Todas** e **Rejeitar Todas** indicam: a sua outra metade e as marcas de parágrafo que a acompanhavam ficam resolvidas com ela. As alterações dentro de uma caixa de texto são listadas uma a uma, depois das alterações do texto e antes das notas de rodapé. **Seguinte** e **Anterior** abrem a caixa para escrever, com a alteração selecionada, e **Aceitar** e **Rejeitar** resolvem essa alteração, cada uma num passo. Mover o cursor dentro da caixa aberta faz com que **Seguinte** e **Anterior** continuem a partir do cursor. Uma caixa resolvida alteração a alteração é guardada sem a cópia que os programas mais antigos leem, tal como acontece quando escreve numa caixa. As primeiras 200 caixas que têm alterações são listadas desta forma. Uma caixa de texto que faz parte de um grupo, ou cujas palavras continuam noutras caixas, uma caixa dentro de outra caixa, uma caixa num cabeçalho ou numa nota, e as caixas para além das primeiras 200 não podem ser abertas desta forma: o painel **Revisão** conta as suas alterações numa linha sob a lista, e só **Aceitar Todas** e **Rejeitar Todas** as resolvem.

Uma alteração à numeração de um parágrafo é listada como **Numerada** ou **Numeração alterada**. Quando uma alteração ao aspeto de um parágrafo registou a lista e o nível que o parágrafo tinha, rejeitá-la coloca o parágrafo de volta nessa lista, nesse nível (ou retira-o da lista em que não estava). Uma alteração que apenas mantém a numeração antiga como etiqueta (como alguns programas a guardam) não indica nenhuma lista para onde voltar: aceitá-la mantém a numeração, e rejeitá-la retira a numeração apenas quando a etiqueta está vazia; caso contrário, deixa a alteração no lugar e conta-a como mantida. Rejeitar uma numeração que foi acrescentada devolve ao parágrafo o que o seu estilo lhe dá (um estilo de título que tenha numeração mantém-na), e nenhuma numeração quando o estilo não tem nenhuma. Se a lista que a alteração repõe já não existir no documento, nada desse parágrafo muda, e a alteração é contada como mantida.

Uma alteração a uma secção (tamanho da página, orientação, margens, colunas, numeração de páginas ou tipo de quebra) é listada como **Secção formatada**, no parágrafo que termina a secção, ou no fim do texto para a última secção. Aceitá-la mantém a secção como está e descarta o registo, e rejeitá-la devolve as propriedades que o registo guardou, e as páginas são novamente compostas de imediato. Os cabeçalhos e rodapés que uma secção indica não mudam. Se as propriedades antigas do registo não puderem ser lidas, rejeitar deixa a secção e a alteração como estão, e conta-a como mantida; nada é substituído por uma página predefinida. Quando **Aceitar Todas** ou **Rejeitar Todas** também retira uma quebra de secção ou a repõe, a alteração de cada secção é resolvida primeiro, para que nenhuma fique para trás.

Uma alteração que não pode ser resolvida sem danificar o documento (uma tabela que se partiria, uma lista ou uma secção cujo estado antigo não pode ser reposto, uma caixa de texto demasiado grande para ser reescrita) fica como está escrita, e a mensagem depois de **Aceitar Todas** ou **Rejeitar Todas** indica quantas foram mantidas.

## Que alterações são registadas, e quais não são

Estas alterações são registadas enquanto o Controlar Alterações estiver ativado: escrever, eliminar e colar texto, também em cabeçalhos, rodapés, notas de rodapé e notas de fim; Enter; substituir palavras; inserir uma nota de rodapé ou de fim; o aspeto do texto e dos parágrafos (tipos de letra, tamanhos, cores, alinhamento, espaçamento, limites e estilos); Alterar Maiúsculas/Minúsculas; símbolos e carateres especiais; quebras de página e de coluna; o parágrafo de uma quebra de secção; e, nas tabelas, uma linha que insere (com **Inserir Acima** ou **Inserir Abaixo**, ou com Tab na última célula), uma linha que elimina, uma tabela que elimina, uma tabela que insere, e uma alteração ao aspeto de uma tabela feita ao acrescentar uma coluna com **Inserir à Esquerda** ou **Inserir à Direita**, ao escolher um estilo de tabela, ao sombrear células ou ao definir a altura de uma linha. Uma alteração ao aspeto de uma tabela é listada como uma só alteração, **Tabela formatada**, e uma coluna que acrescentou mantém-se quando rejeita a alteração, como acontece nos ficheiros do outro programa; elimine-a você mesmo. Uma linha que insere ou elimina é listada no painel **Revisão** como uma só alteração, com as suas palavras, e **Aceitar** e **Rejeitar** mantêm-na ou retiram-na. Eliminar uma linha que contém uma tabela marca também as linhas dessa tabela. Uma linha que outra pessoa inseriu e que você elimina tem as duas alterações, e **Aceitar** ou **Rejeitar** retiram-na. Uma linha que você mesmo inseriu desaparece de forma definitiva quando a elimina.

Estas alterações são feitas como de costume, sem marca, e a barra de estado indica "Esta alteração não foi registada como alteração controlada." cada vez: marcas, numeração e os outros comandos de listas; **Aumentar Avanço** e **Diminuir Avanço**; configuração de página, colunas, margens e números de linha; um número de página ou outro campo colocado num cabeçalho ou rodapé; inserir um índice, um índice remissivo, um campo, uma ligação ou um controlo de conteúdo; imagens, gráficos, equações, caixas de texto e formas desenhadas; eliminar colunas ou células, unir, dividir e as outras alterações ao aspeto de uma tabela (limites, larguras e semelhantes); eliminar uma linha que faz parte de uma célula unida para baixo através de linhas; ordenar parágrafos ou as linhas de uma tabela; e mover uma tabela ou uma secção. Enquanto escreve, a mensagem aparece uma só vez, e não a cada tecla. **Anular** desfaz qualquer uma destas ações num só passo.

Algumas alterações não são feitas de todo com o Controlar Alterações ativado, porque sem marca danificariam uma alteração registada: numa tabela que tem uma linha inserida ou eliminada, **Eliminar Colunas**, **Eliminar Células**, **Unir Células**, **Dividir Células**, **Converter em Texto** e colar sobre células. A barra de estado indica-o. Aceite ou rejeite primeiro as alterações dessa tabela, ou desative o Controlar Alterações. Num documento que bloqueia o Controlar Alterações de forma a não poder aceitar nem rejeitar, estas alterações são feitas também, e a barra de estado indica que a alteração não foi registada.

As alterações que outros programas registaram na numeração e nas secções são listadas e podem ser aceites e rejeitadas, como descrito acima.

## Comparar duas versões

Comparar encontra as diferenças entre duas versões de um documento e mostra-as como alterações controladas.

1. Abra a versão mais antiga. É o **original**.
2. Clique em **Comparar** no grupo **Comparar** do separador **Rever**.
3. Clique em **Procurar** e escolha a versão mais recente. É a versão **revista**.
4. Escreva o nome com que quer assinar as alterações. Escolha as opções que pretender, como ignorar maiúsculas e minúsculas. **Localizar texto que foi movido** e **Localizar alterações de formatação** estão ativados, a menos que os desative.
5. Clique em **OK**.

Abre-se uma nova janela com o texto original e as alterações que o transformam no texto revisto. Os seus dois ficheiros não são alterados. Use **Aceitar** e **Rejeitar** como faz para qualquer alteração controlada. Se aceitar todas as alterações, obtém o texto revisto. Se rejeitar todas, obtém o texto original.

Comparar analisa o texto do corpo do documento, as suas notas de rodapé, os cabeçalhos e rodapés e as tabelas do corpo. Ainda não analisa notas de fim nem caixas de texto. Quando algo que difere está num sítio que Comparar não consegue mostrar, indica quantas diferenças não conseguiu mostrar e de que tipo, e deixa essa parte como estava no original.

As tabelas do corpo são comparadas linha a linha e célula a célula. Uma linha que existe apenas na versão revista é mostrada como linha inserida, e uma que existe apenas no original como linha eliminada. Uma tabela que existe apenas numa das versões é mostrada como tabela inserida ou eliminada. As linhas que existem nas duas são comparadas célula a célula. Duas tabelas são a mesma tabela com linhas alteradas quando pelo menos metade das células que têm palavras na maior também têm as mesmas palavras na outra, contando cada célula uma vez. Se coincidirem menos células, a tabela antiga é mostrada como eliminada e a nova como inserida. Comparar não mostra uma coluna acrescentada ou retirada, células que foram unidas ou divididas, nem uma tabela dentro de outra tabela. Conta cada uma, indica-o e deixa essa tabela como estava. Uma tabela num cabeçalho, num rodapé ou numa nota de rodapé é comparada apenas célula a célula.

Um parágrafo de 12 palavras ou mais que foi recortado de um sítio e colocado noutro é mostrado como uma **movimentação**: um registo onde o texto saiu e outro onde chegou. Aceitar ou rejeitar um deles resolve ambos. O parágrafo tem de ser igual, ou pelo menos 9 palavras em cada 10 iguais e na maioria na mesma ordem; caso contrário, é mostrado como uma eliminação e uma inserção. As palavras que diferem dentro de um parágrafo movido são mostradas como inserções e eliminações dentro da movimentação.

O texto que é igual nas duas versões, mas tem aspeto diferente, é mostrado como uma **alteração de formatação**. Comparar verifica negrito, itálico, sublinhado, tamanho, tipo de letra, cor, realce, e o estilo, alinhamento, avanços e espaçamento de um parágrafo. Rejeitar a alteração repõe o aspeto antigo.

Se os dois documentos tiverem alterações em excesso, Comparar indica-o. Nesse caso, mostra alguns parágrafos como substituídos por inteiro, e pode não procurar movimentações ou alterações de formatação em todos eles. Quando dois trechos longos de texto não têm nada em comum, Comparar mostra o trecho antigo inteiro como eliminado e o trecho novo inteiro como inserido, e indica-o. O texto novo mantém os seus estilos, listas, negrito e itálico, mas não as suas cores de texto, sombreados nem o espaçamento entre parágrafos. Imagens, campos, ligações e marcas de notas de rodapé ou de fim no texto que Comparar insere como novo não são transportados; Comparar conta-os e indica quantos são. Além disso, deixa de marcar linhas e tabelas quando um documento tem mais de 5 000 linhas para marcar, e conta as restantes.
