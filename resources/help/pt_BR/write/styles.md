# Usar estilos
<!-- keywords: estilo de lista, salvar estilo de lista, estilo de lista multinível, estilos de lista, gerenciar estilos, estilo bloqueado, bloquear estilo, limitar formatação, restringir formatação, exportar estilos, arquivo de modelo, dotx, ocultar estilo, estilos recomendados, estilos, estilo, painel de estilos, título, normal, criar estilo, novo estilo, modificar estilo, alterar estilo, baseado em, próximo estilo, atualizar automaticamente, galeria, estilo de caractere, estilo de parágrafo, ctrl+alt+shift+s -->

Um **estilo** é um conjunto salvo de aparências: uma fonte, um tamanho, espaçamento e muito mais. Quando você aplica um estilo a um parágrafo, ele assume todas essas aparências de uma vez. Quando você altera o estilo, todos os parágrafos que o usam também mudam. É por isso que os estilos mantêm documentos longos organizados.

O JeffWrite tem dois tipos:

- Um **estilo de parágrafo** define a aparência de parágrafos inteiros. **Título 1** e **Normal** são estilos de parágrafo.
- Um **estilo de caractere** define a aparência das palavras que você selecionar. **Forte** é um estilo de caractere.

## Aplicar um estilo ao seu texto

1. Clique em um parágrafo ou selecione as palavras que deseja alterar.
2. Clique em um estilo na galeria **Estilos** da guia **Página Inicial**. Ou pressione **Ctrl+Shift+N** para Normal, ou **Ctrl+Alt+1**, **Ctrl+Alt+2** ou **Ctrl+Alt+3** para Título 1, 2 ou 3.

Um estilo de parágrafo vai para todos os parágrafos que você tocar. Um estilo de caractere vai para as palavras selecionadas.

## Abrir o painel Estilos

Clique na pequena seta no canto do grupo **Estilos**, ou pressione **Ctrl+Alt+Shift+S**. O painel **Estilos** abre à direita. Ele lista os estilos do seu documento, cada um com a sua própria aparência.

- O estilo na posição do cursor aparece em negrito, com uma seta antes do nome.
- Clique em um estilo para aplicá-lo à seleção.
- Use a lista abaixo dos estilos para escolher quais mostrar:
  - **Em uso** mostra apenas os estilos que o seu texto usa.
  - **Todos os estilos** mostra todos os estilos, inclusive os que o seu documento ainda não tem. Um estilo é adicionado ao documento na primeira vez que você o usa.
  - **Recomendados** mostra os estilos que devem ser vistos. Um estilo que fica oculto até ser usado aparece aqui depois que você o usa.
- Clique em **Gerenciar…** abaixo da lista para escolher, para cada estilo, se ele é **Recomendado** (aparece na galeria), se está **Oculto** (não aparece em nenhuma lista) e a sua **Ordem nas listas**. Um número menor vem primeiro. Clique em **OK**, e todas as alterações acontecem em uma única etapa, de modo que um **Desfazer** as desfaz.
- Em **Gerenciar…**, clique em **Excluir** para remover um estilo que você criou. Os parágrafos que o usavam voltam para Normal, e os estilos baseados nele passam a basear-se naquilo em que ele se baseava. Estilos que vêm com o JeffWrite não podem ser excluídos. A exclusão é uma única etapa, então **Desfazer** restaura o estilo.
- Em **Gerenciar…**, clique em **Importar de arquivo…** para copiar estilos de outro documento. Escolha o arquivo, marque os estilos que deseja e clique em **OK**. Um estilo que depende de outro estilo traz esse outro junto. Os estilos que você já tem são mantidos, a menos que você marque **Substituir estilos que têm o mesmo nome**. A importação é uma etapa que pode ser desfeita.
- Em **Gerenciar…**, clique em **Exportar para arquivo…** para salvar alguns dos seus estilos em um arquivo de modelo (um arquivo **.dotx**). Marque os estilos que deseja, clique em **OK** e escolha onde salvar. Outro documento pode obtê-los desse arquivo com **Importar de arquivo…**. Um estilo que depende de outro estilo traz esse outro junto.
- Marque **Bloqueado** em um estilo para bloqueá-lo. Depois marque **Limitar formatação aos estilos que não estão bloqueados** para ativar a limitação. Enquanto ela estiver ativa, ninguém pode formatar o texto manualmente, com **Negrito** ou **Centralizar**, e ninguém pode usar um estilo bloqueado. Todos os outros estilos continuam disponíveis. A barra de status informa quando um comando é recusado. Desmarque a caixa para desativar a limitação. Se o documento estiver protegido com senha, interrompa essa proteção primeiro, em **Revisão > Restringir Edição**. A limitação e os bloqueios são salvos no arquivo.
- Abaixo da lista, a caixa **Classificar** coloca os estilos em ordem. **Alfabética** segue o nome. **Como recomendado** coloca os estilos mais úteis primeiro. **Por tipo** lista os estilos de parágrafo, depois os estilos vinculados e, por último, os estilos de caractere. **Baseado em** agrupa cada estilo com o estilo em que ele se baseia.

## Criar um estilo a partir do seu texto

1. Formate um parágrafo do jeito que você quer. Por exemplo, deixe-o em negrito, centralize-o e defina o tamanho.
2. Clique em **Novo Estilo** na parte inferior do painel, ou clique em **Criar Estilo** na guia **Página Inicial**.
3. Digite um **Nome**. Um nome pode ter até 255 letras e não pode ser igual ao nome de outro estilo.
4. Confira as outras opções e clique em **OK**.

O **Tipo de estilo** pode ser **Parágrafo**, **Caractere** ou **Vinculado**. Um estilo vinculado é um estilo de parágrafo com um estilo de caractere de mesma aparência ao lado (com o mesmo nome do estilo de parágrafo, acrescido de "Char"), de modo que a aparência pode ser aplicada a um parágrafo inteiro ou apenas a algumas palavras. Quando você altera depois o estilo de parágrafo, o seu estilo de caractere também assume a nova aparência.

Um estilo de **Tabela** cuida das linhas, da linha de cabeçalho e das linhas alternadas de uma tabela, e um estilo de **Lista** cuida dos números ou marcadores de uma lista. Para esses dois, digite o **Nome** e clique em **OK**, e a caixa desse tipo abre com o nome já preenchido. Uma lista criada dessa forma é sempre salva como estilo de lista. Um estilo de tabela ou de lista não é mantido quando você salva o documento como arquivo .odt (estilos de tabela) ou .rtf (ambos); **Verificar Compatibilidade** (Arquivo > Informações) informa isso.

**Disponível em** escolhe entre **Somente neste documento** ou **Novos documentos baseados neste modelo**. Na segunda opção, o estilo também é salvo no modelo a partir do qual os novos documentos são criados.

O novo estilo é salvo com o seu documento, e o seu parágrafo assume esse estilo. Um **Desfazer** (Ctrl+Z) remove o estilo.

## Alterar um estilo

1. Clique em um parágrafo que tenha o estilo. Ou clique no estilo no painel.
2. Clique em **Modificar** na parte inferior do painel, ou clique em **Modificar Estilo** na guia **Página Inicial**.
3. Altere o que deseja e clique em **OK**.

A caixa de diálogo tem estas opções:

- **Nome** é o nome do estilo. Um estilo que vem com o JeffWrite mantém o seu nome.
- **Baseado em** é o estilo do qual este parte. O novo estilo se parece com esse estilo, exceto pelo que você alterar. Se você alterar o estilo-base depois, este estilo acompanha a mudança.
- **Estilo para o parágrafo seguinte** é o estilo que o próximo parágrafo recebe quando você pressiona **Enter** no fim deste. Um título costuma ser seguido por Normal.
- **Fonte**, **tamanho**, **Negrito**, **Itálico**, **Sublinhado** e **cor** definem a aparência das palavras.
- **Alinhamento**, **recuo**, **espaçamento** e **espaçamento entre linhas** definem a aparência dos parágrafos.
- **Adicionar à galeria de estilos** coloca o estilo na galeria da guia **Página Inicial**.
- **Atualizar automaticamente** faz o estilo acompanhar a sua formatação. Quando você altera um parágrafo que tem este estilo, o estilo muda para acompanhar, e todos os outros parágrafos que o usam também mudam.

Quando você altera um estilo, os parágrafos que o usam mudam. Se você deu a um parágrafo uma aparência própria, como uma palavra em vermelho, ele mantém essa aparência.

Se você clicar em **OK** sem alterar nada, o documento não é modificado.

## Ver de onde vem a aparência do seu texto

Clique em **Inspetor de Estilos** na parte inferior do painel Estilos. O painel acompanha o cursor, no texto, em um cabeçalho, em um rodapé ou em uma nota, e mostra três coisas:

- O **Estilo de parágrafo** do parágrafo. Se o parágrafo estiver em uma tabela, o estilo da tabela é indicado abaixo dele. Abaixo do nome, "Extra" lista o que o próprio parágrafo define por conta própria sobre o seu estilo, como alinhamento, recuos, espaçamento, linhas, paradas de tabulação, bordas, sombreamento, quebra de página antes, nível de estrutura de tópicos, numeração ou marcadores e direção do texto. **Limpar Formatação de Parágrafo** remove essas definições, de modo que o parágrafo fique como diz o seu estilo. O que o estilo de uma tabela dá aos seus parágrafos não é listado, porque não é próprio do parágrafo.
- O **Estilo de caractere** do texto, se ele tiver um. **Limpar Estilo de Caractere** o remove.
- A **Formatação de texto** que as letras têm por conta própria, como fonte, tamanho, negrito, cor, texto oculto ou borda. **Limpar Formatação de Caractere** a remove, de modo que as letras fiquem como dizem os seus estilos. O idioma do texto e o estilo de caractere são mantidos.

Selecione o texto antes para limpar apenas ele. Sem texto selecionado, o painel descreve a letra antes do cursor, e **Limpar Estilo de Caractere** e **Limpar Formatação de Caractere** atuam sobre todo o trecho de letras ao redor do cursor que tenham a mesma aparência dessa letra. Se você selecionar vários parágrafos ou letras diferentes, o painel informa "Vários estilos na seleção" ou "Várias aparências na seleção", lista o que a seleção tem, e os botões atuam sobre tudo isso.

Cada botão é uma etapa, de modo que **Desfazer** (Ctrl+Z) restaura a aparência, e o cursor permanece onde estava. Alterar um estilo nunca faz os seus parágrafos definirem a aparência por conta própria, então um parágrafo que segue o seu estilo não mostra nada em "Extra". **Shift+F1** ainda abre Revelar Formatação, que mostra a própria aparência.

## Atualizar um estilo para combinar com o seu texto

Formate um parágrafo do jeito que você quer. Depois clique em **Atualizar Estilo para Corresponder à Seleção** na guia **Página Inicial**. O estilo desse parágrafo assume as alterações que você fez, e todos os parágrafos com esse estilo acompanham.

## Salvar uma lista como estilo de lista

Um **estilo de lista** é uma lista numerada ou com marcadores com um nome. Ele mantém os nove níveis: o número ou marcador de cada nível, o seu texto, onde ele começa e onde o texto fica.

1. Clique em **Lista de Vários Níveis** na guia **Página Inicial** e depois em **Definir Nova Lista Multinível…**.
2. Configure os níveis do jeito que você quer.
3. Marque **Salvar como estilo de lista** e digite um nome. Se o nome estiver vazio ou já for usado, a caixa avisa e continua aberta.
4. Clique em **OK**. Os parágrafos selecionados assumem o estilo de lista.

O estilo de lista agora aparece em dois lugares: em **Estilos de Lista** na galeria **Lista de Vários Níveis** (os primeiros 100), e no painel **Estilos** (todos). Selecione parágrafos e clique no nome dele para aplicar o estilo de lista.

- **Alterar.** Clique em **Lista de Vários Níveis**, **Modificar Estilo de Lista** e escolha o nome, ou escolha o estilo de lista no painel **Estilos** e clique em **Modificar…**. Todos os parágrafos que usam o estilo de lista mudam junto, no texto e em cabeçalhos, rodapés e notas. No texto, é uma única etapa, então um **Desfazer** a desfaz.
- **Excluir.** Clique em **Lista de Vários Níveis**, **Excluir Estilo de Lista** e escolha o nome. Os parágrafos mantêm seus números e marcadores exatamente como estão. Apenas deixam de seguir um estilo.
- **Salvar em um arquivo.** Um estilo de lista é mantido em um arquivo `.docx` como estilo de numeração, e em um arquivo `.odt` como estilo de lista. Ele volta como estilo de lista quando você abre o arquivo novamente. Um arquivo pode ter até 1.000 estilos de lista, e os demais são usados como listas simples.

Um nível ainda pode ser vinculado a um estilo de parágrafo, como em qualquer lista de vários níveis. O estilo de parágrafo passa então a ser numerado pelo estilo de lista, e **Modificar Estilo de Lista** mostra o vínculo para que você possa alterá-lo.

Se a caixa não tiver uma lista à qual aplicar o estilo (por exemplo, quando o texto selecionado está bloqueado), nenhum estilo de lista é salvo, e uma mensagem informa isso.

## Alterar a aparência dos números ou marcadores

Você pode dar aos números ou marcadores de uma lista uma fonte, tamanho, cor, negrito, itálico ou sublinhado próprios, sem alterar as palavras ao lado.

1. Clique em um número ou marcador da lista. Ou coloque o cursor em um item e pressione **Alt+Shift+N** (**Selecionar Números**, também no menu de clique com o botão direito em **Marcadores e Numeração**). Os números desse nível da lista aparecem selecionados, e uma mensagem na barra de status informa isso.
2. Escolha o que deseja: uma fonte ou tamanho na guia **Página Inicial**, **Negrito**, **Itálico**, **Sublinhado**, uma cor, ou a caixa **Fonte** (**Ctrl+D**), que então mostra a fonte própria dos números.
3. Pressione **Esc**, clique no texto ou mova o cursor para voltar às palavras.

A alteração vale para todos os números ou marcadores desse nível naquela lista, e cada escolha é uma etapa, de modo que um **Desfazer** a desfaz. Qualquer outro comando, e também digitar, **Delete**, **Colar** e **Recortar**, primeiro removem a seleção dos números e depois atuam sobre as palavras normalmente. Isso funciona da mesma forma para uma lista no texto, em uma célula de tabela, em um cabeçalho ou rodapé que você esteja editando, em uma nota de rodapé ou nota de fim que você esteja editando, e em uma caixa de texto onde você está digitando. A aparência é mantida em arquivos `.docx`, `.odt` e `.rtf`. Em um arquivo `.rtf`, a fonte, o tamanho, o negrito, o itálico, o sublinhado e a cor dos números voltam quando você abre o arquivo novamente.

## Veja também

- [Alterar a aparência do texto](font)
- [Copiar uma aparência com Pincel de Formatação](format-painter)
- [Usar o JeffWrite com o teclado](keyboard)
