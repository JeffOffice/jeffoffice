# Usar estilos
<!-- keywords: estilo de lista, salvar estilo de lista, estilo de lista multinível, estilos de lista, gerenciar estilos, estilo bloqueado, bloquear estilo, limitar formatação, restringir formatação, exportar estilos, arquivo de modelo, dotx, ocultar estilo, estilos recomendados, estilos, estilo, painel de estilos, título, normal, criar estilo, novo estilo, modificar estilo, alterar estilo, baseado em, próximo estilo, atualizar automaticamente, galeria, estilo de caractere, estilo de parágrafo, ctrl+alt+shift+s -->

Um **estilo** é um conjunto salvo de aparências: uma fonte, um tamanho, espaçamento e outros itens. Quando você aplica um estilo a um parágrafo, ele recebe todas essas aparências de uma só vez. Quando você altera o estilo, todos os parágrafos que o usam também mudam. É por isso que os estilos mantêm documentos longos organizados.

O JeffWrite tem dois tipos:

- Um **estilo de parágrafo** define a aparência de parágrafos inteiros. **Título 1** e **Normal** são estilos de parágrafo.
- Um **estilo de caractere** define a aparência das palavras que você seleciona. **Forte** é um estilo de caractere.

## Aplicar um estilo ao texto

1. Clique em um parágrafo ou selecione as palavras que você quer alterar.
2. Clique em um estilo na galeria **Estilos** da guia **Página Inicial**. Ou pressione **Ctrl+Shift+N** para Normal, ou **Ctrl+Alt+1**, **Ctrl+Alt+2** ou **Ctrl+Alt+3** para Título 1, 2 ou 3.

Um estilo de parágrafo se aplica a todos os parágrafos que você tocar. Um estilo de caractere se aplica às palavras selecionadas.

## Abrir o painel Estilos

Clique na pequena seta no canto do grupo **Estilos**, ou pressione **Ctrl+Alt+Shift+S**. O painel **Estilos** abre à direita e lista os estilos do seu documento, cada um com a própria aparência.

- O estilo onde está o cursor aparece em negrito, com uma seta antes do nome.
- Clique em um estilo para aplicá-lo à seleção.
- Use a lista abaixo dos estilos para escolher quais mostrar:
  - **Em uso** mostra apenas os estilos que o seu texto usa.
  - **Todos os estilos** mostra todos os estilos, inclusive os que o documento ainda não tem. Um estilo é adicionado ao documento na primeira vez que você o usa.
  - **Recomendados** mostra os estilos que devem ser vistos. Um estilo que fica oculto até ser usado aparece aqui assim que você o utilizar.
- Clique em **Gerenciar…** abaixo da lista para escolher, para cada estilo, se ele é **Recomendado** (mostrado na galeria), se está **Oculto** (não aparece em nenhuma lista) e sua **Ordem nas listas**. Um número menor aparece primeiro. Clique em **OK**, e todas as alterações acontecem em uma única etapa, de modo que um **Desfazer** as desfaz.
- Em **Gerenciar…**, clique em **Excluir** para remover um estilo que você criou. Os parágrafos que o usavam voltam para Normal, e os estilos baseados nele passam a basear-se naquilo em que ele se baseava. Os estilos que vêm com o JeffWrite não podem ser excluídos. A exclusão é uma única etapa, então **Desfazer** restaura o estilo.
- Em **Gerenciar…**, clique em **Importar de arquivo…** para copiar estilos de outro documento. Escolha o arquivo, marque os estilos desejados e clique em **OK**. Um estilo que depende de outro estilo traz esse outro junto. Os estilos que você já tem são mantidos, a não ser que você marque **Substituir estilos que têm o mesmo nome**. A importação pode ser desfeita em uma única etapa.
- Em **Gerenciar…**, clique em **Exportar para arquivo…** para salvar alguns estilos em um arquivo de modelo (um arquivo **.dotx**). Marque os estilos desejados, clique em **OK** e escolha onde salvar. Outro documento pode pegar esses estilos desse arquivo com **Importar de arquivo…**. Um estilo que depende de outro estilo traz esse outro junto.
- Marque **Bloqueado** para um estilo para bloqueá-lo. Depois, marque **Limitar formatação aos estilos que não estão bloqueados** para ativar a restrição. Com a restrição ativa, ninguém pode formatar o texto manualmente, por exemplo com **Negrito** ou **Centralizar**, e ninguém pode usar um estilo bloqueado. Todos os outros estilos continuam disponíveis. A barra de status informa quando um comando é recusado. Desmarque a caixa para desativar a restrição. Se o documento estiver protegido com senha, interrompa essa proteção antes, em **Revisão > Restringir Edição**. A restrição e os bloqueios são salvos no arquivo.
- Abaixo da lista, a caixa **Classificar** coloca os estilos em ordem. **Alfabética** segue o nome. **Como recomendado** coloca primeiro os estilos mais úteis. **Por tipo** lista os estilos de parágrafo, depois os estilos vinculados e, por fim, os estilos de caractere. **Baseada em** agrupa cada estilo com o estilo em que ele se baseia.

## Criar um estilo a partir do seu texto

1. Formate um parágrafo do jeito que você quer. Por exemplo, deixe-o em negrito, centralizado e defina o tamanho.
2. Clique em **Novo Estilo** na parte inferior do painel, ou clique em **Criar um Estilo** na guia **Página Inicial**.
3. Digite um **Nome**. Um nome pode ter até 255 letras, e não pode ser o nome de outro estilo.
4. Confira as outras opções e clique em **OK**.

O **Tipo de estilo** pode ser **Parágrafo**, **Caractere** ou **Vinculado**. Um estilo vinculado é um estilo de parágrafo com um estilo de caractere de mesma aparência ao lado (com o mesmo nome do estilo de parágrafo e "Char" acrescentado), de modo que a aparência pode ser aplicada a um parágrafo inteiro ou apenas a algumas palavras. Quando você altera depois o estilo de parágrafo, o estilo de caractere também assume a nova aparência.

Um estilo de **Tabela** cuida das bordas, da linha de cabeçalho e das linhas alternadas de uma tabela, e um estilo de **Lista** cuida dos números ou marcadores de uma lista. Para esses dois, digite o **Nome** e clique em **OK**; a caixa desse tipo abre com o nome já preenchido. Uma lista criada dessa forma é sempre salva como estilo de lista. Um estilo de tabela ou de lista não é mantido quando você salva o documento como arquivo .odt (estilos de tabela) ou .rtf (ambos); **Verificar Compatibilidade** (Arquivo > Informações) indica isso.

**Disponível em** escolhe **Somente neste documento** ou **Novos documentos baseados neste modelo**. Com a segunda opção, o estilo também é salvo no modelo a partir do qual os novos documentos são criados.

O novo estilo é salvo com o seu documento, e o seu parágrafo passa a usá-lo. Um **Desfazer** (Ctrl+Z) remove o estilo.

## Alterar um estilo

1. Clique em um parágrafo que tenha o estilo. Ou clique no estilo no painel.
2. Clique em **Modificar** na parte inferior do painel, ou clique em **Modificar Estilo** na guia **Página Inicial**.
3. Altere o que quiser e clique em **OK**.

A caixa de diálogo tem estas opções:

- **Nome** é o nome do estilo. Um estilo que vem com o JeffWrite mantém o seu nome.
- **Baseado em** é o estilo do qual este parte. O novo estilo tem a aparência desse estilo, exceto pelo que você alterar. Se você alterar o estilo-base depois, este estilo acompanha a mudança.
- **Estilo do parágrafo seguinte** é o estilo que o próximo parágrafo recebe quando você pressiona **Enter** no fim deste. Depois de um título, normalmente vem Normal.
- **Fonte**, **tamanho**, **Negrito**, **Itálico**, **Sublinhado** e **cor** definem a aparência das palavras.
- **Alinhamento**, **recuo**, **espaçamento** e **espaçamento entre linhas** definem a aparência dos parágrafos.
- **Adicionar à galeria de estilos** coloca o estilo na galeria da guia **Página Inicial**.
- **Atualizar automaticamente** faz o estilo acompanhar a sua formatação. Quando você altera um parágrafo que usa este estilo, o estilo muda para corresponder, e o mesmo acontece com todos os outros parágrafos que o usam.

Quando você altera um estilo, os parágrafos que o usam também mudam. Se você deu a um parágrafo uma aparência própria, como uma palavra em vermelho, ele mantém essa aparência.

Se você clicar em **OK** sem alterar nada, o documento não é modificado.

## Ver de onde vem a aparência do texto

Clique em **Inspetor de Estilos** na parte inferior do painel Estilos. O painel acompanha o cursor, no texto, em um cabeçalho, um rodapé ou uma nota, e mostra três coisas:

- O **Estilo de parágrafo** do parágrafo. Se o parágrafo estiver em uma tabela, o estilo da tabela aparece abaixo dele. Abaixo do nome, "Mais" lista o que o próprio parágrafo define além do estilo, como alinhamento, recuos, espaçamento, linhas, paradas de tabulação, bordas, sombreamento, quebra de página antes, nível de tópico, numeração ou marcadores e direção do texto. **Limpar Formatação de Parágrafo** remove esses itens, para que o parágrafo fique como o estilo indica. O que o estilo de uma tabela dá a seus parágrafos não é listado, porque não pertence ao parágrafo.
- O **Estilo de caractere** do texto, se ele tiver um. **Limpar Estilo de Caractere** o remove.
- A **Formatação do texto** que as letras têm por conta própria, como fonte, tamanho, negrito, cor, texto oculto ou borda. **Limpar Formatação de Caractere** remove isso, para que as letras fiquem como os estilos indicam. O idioma do texto e o estilo de caractere permanecem.

Selecione o texto antes para limpar apenas esse trecho. Sem texto selecionado, o painel descreve a letra antes do cursor, e **Limpar Estilo de Caractere** e **Limpar Formatação de Caractere** atuam sobre todo o trecho de letras ao redor do cursor que têm a mesma aparência daquela letra. Se você selecionar vários parágrafos ou letras diferentes, o painel informa "Vários estilos na seleção" ou "Várias aparências na seleção", lista o que a seleção contém, e os botões atuam sobre tudo isso.

Cada botão é uma etapa, então **Desfazer** (Ctrl+Z) devolve a aparência, e o cursor permanece onde estava. Alterar um estilo nunca faz os parágrafos definirem a aparência por conta própria, então um parágrafo que segue o seu estilo não mostra nada em "Mais". A tecla Shift+F1 ainda abre Revelar Formatação, que exibe a aparência em si.

## Atualizar um estilo para corresponder ao texto

Formate um parágrafo do jeito que você quer. Depois clique em **Atualizar Estilo para Corresponder à Seleção** na guia **Página Inicial**. O estilo desse parágrafo assume as alterações feitas, e todos os parágrafos com esse estilo acompanham a mudança.

## Salvar uma lista como estilo de lista

Um **estilo de lista** é uma lista numerada ou com marcadores com um nome. Ele guarda os nove níveis: o número ou marcador de cada nível, seu texto, onde ele começa e onde o texto fica.

1. Clique em **Lista de Vários Níveis** na guia **Página Inicial** e depois em **Definir Nova Lista Multinível…**.
2. Configure os níveis do jeito que você quer.
3. Marque **Salvar como estilo de lista** e digite um nome. Se o nome estiver vazio ou já estiver em uso, a caixa avisa e permanece aberta.
4. Clique em **OK**. Os parágrafos selecionados passam a usar o estilo de lista.

O estilo de lista aparece em dois lugares: em **Estilos de Lista** na galeria **Lista de Vários Níveis** (os primeiros 100), e no painel **Estilos** (todos). Selecione parágrafos e clique no nome dele para aplicar o estilo de lista.

- **Alterar.** Clique em **Lista de Vários Níveis**, **Modificar Estilo de Lista** e escolha o nome; ou escolha o estilo de lista no painel **Estilos** e clique em **Modificar…**. Todos os parágrafos que usam o estilo de lista mudam junto, no texto e em cabeçalhos, rodapés e notas. No texto, a alteração é uma única etapa, então um **Desfazer** a desfaz.
- **Excluir.** Clique em **Lista de Vários Níveis**, **Excluir Estilo de Lista** e escolha o nome. Os parágrafos mantêm seus números e marcadores exatamente como estão. Apenas deixam de seguir um estilo.
- **Salvar em um arquivo.** Um estilo de lista é salvo em um arquivo `.docx` como estilo de numeração, e em um arquivo `.odt` como estilo de lista. Ele volta como estilo de lista quando você abre o arquivo novamente. Um arquivo pode ter até 1.000 estilos de lista; os demais são usados como listas comuns.

Um nível ainda pode ser vinculado a um estilo de parágrafo, como em qualquer lista multinível. Nesse caso, o estilo de parágrafo é numerado pelo estilo de lista, e **Modificar Estilo de Lista** mostra o vínculo para que você possa alterá-lo.

Se a caixa não tiver uma lista à qual aplicar o estilo (por exemplo, porque o texto selecionado está bloqueado), nenhum estilo de lista é salvo, e uma mensagem informa isso.

## Alterar a aparência dos números ou marcadores

Você pode dar aos números ou marcadores de uma lista uma fonte, tamanho, cor, negrito, itálico ou sublinhado próprios, sem alterar as palavras ao lado.

1. Clique em um número ou marcador da lista. Ou coloque o cursor em um item e pressione **Alt+Shift+N** (**Selecionar Números**, também no menu de clique com o botão direito em **Marcadores e Numeração**). Os números desse nível da lista ficam selecionados, e uma mensagem na barra de status informa isso.
2. Escolha o que deseja: uma fonte ou tamanho na guia **Página Inicial**, **Negrito**, **Itálico**, **Sublinhado**, uma cor, ou a caixa **Fonte** (**Ctrl+D**), que então mostra a fonte própria dos números.
3. Pressione **Esc**, clique no texto ou mova o cursor para voltar às palavras.

A alteração vale para todos os números ou marcadores daquele nível nessa lista, e cada escolha é uma etapa, então um **Desfazer** a desfaz. Qualquer outro comando, e a digitação, **Delete**, **Colar** e **Recortar**, primeiro removem a seleção dos números e depois atuam sobre as palavras normalmente. Isso funciona da mesma forma para uma lista no texto, em uma célula de tabela, em um cabeçalho ou rodapé que você esteja editando, e em uma nota de rodapé ou de fim que você esteja editando. A aparência é mantida em arquivos `.docx` e `.odt`. Um arquivo `.rtf` não a mantém e mostra os números com a aparência do texto.

## Relacionados

- [Alterar a aparência do texto](font)
- [Copiar uma aparência com Copiar Formatação](format-painter)
- [Usar o JeffWrite com o teclado](keyboard)
