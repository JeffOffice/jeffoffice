# Usar estilos
<!-- keywords: estilo de lista, guardar um estilo de lista, estilo de lista multinível, estilos de lista, gerir estilos, estilo bloqueado, bloquear um estilo, limitar formatação, restringir formatação, exportar estilos, ficheiro de modelo, dotx, ocultar um estilo, estilos recomendados, estilos, estilo, painel de estilos, título, normal, criar estilo, novo estilo, modificar estilo, alterar estilo, baseado em, estilo seguinte, atualizar automaticamente, galeria, estilo de carácter, estilo de parágrafo, ctrl+alt+shift+s -->

Um **estilo** é um conjunto guardado de aspetos: um tipo de letra, um tamanho, espaçamento e muito mais. Quando aplica um estilo a um parágrafo, o parágrafo adota todos os seus aspetos de uma só vez. Quando altera o estilo, todos os parágrafos que o têm também mudam. É por isso que os estilos mantêm os documentos longos organizados.

O JeffWrite tem dois tipos:

- Um **estilo de parágrafo** define o aspeto de parágrafos inteiros. **Título 1** e **Normal** são estilos de parágrafo.
- Um **estilo de carácter** define o aspeto das palavras que selecionar. **Forte** é um estilo de carácter.

## Aplicar um estilo ao texto

1. Clique num parágrafo ou selecione as palavras que quer alterar.
2. Clique num estilo na galeria **Estilos** do separador **Base**. Ou prima **Ctrl+Shift+N** para Normal, ou **Ctrl+Alt+1**, **Ctrl+Alt+2** ou **Ctrl+Alt+3** para Título 1, 2 ou 3.

Um estilo de parágrafo é aplicado a todos os parágrafos que tocar. Um estilo de carácter é aplicado às palavras que selecionou.

## Abrir o painel Estilos

Clique na pequena seta no canto do grupo **Estilos**, ou prima **Ctrl+Alt+Shift+S**. O painel **Estilos** abre-se à direita. Mostra os estilos do seu documento, cada um com o seu próprio aspeto.

- O estilo onde está o cursor aparece em negrito, com uma seta antes do nome.
- Clique num estilo para o aplicar à seleção.
- Use a lista por baixo dos estilos para escolher quais mostrar:
  - **Em utilização** mostra apenas os estilos que o seu texto usa.
  - **Todos os estilos** mostra todos os estilos, incluindo os que o documento ainda não tem. Um estilo é adicionado ao documento na primeira vez que o usa.
  - **Recomendados** mostra os estilos que devem ser vistos. Um estilo que fica oculto até ser usado aparece aqui depois de o usar.
- Clique em **Gerir…** por baixo da lista para escolher, em cada estilo, se é **Recomendado** (mostrado na galeria), se está **Oculto** (omitido de todas as listas) e a sua **Ordem nas listas**. Um número mais baixo aparece primeiro. Clique em **OK**, e todas as alterações acontecem num único passo, por isso um **Anular** as desfaz todas.
- Em **Gerir…**, clique em **Eliminar** para remover um estilo que criou. Os parágrafos que o tinham voltam a Normal, e os estilos que se baseavam nele passam a basear-se naquilo em que ele se baseava. Os estilos que vêm com o JeffWrite não podem ser eliminados. Eliminar é um único passo, por isso **Anular** repõe o estilo.
- Em **Gerir…**, clique em **Importar de ficheiro…** para copiar estilos de outro documento. Escolha o ficheiro, marque os estilos que pretende e clique em **OK**. Um estilo que precise de outro estilo traz esse também. Os estilos que já tem ficam como estão, a menos que marque **Substituir estilos com o mesmo nome**. Importar é um passo que pode ser anulado.
- Em **Gerir…**, clique em **Exportar para ficheiro…** para guardar alguns dos seus estilos num ficheiro de modelo (um ficheiro **.dotx**). Marque os estilos que pretende, clique em **OK** e escolha onde guardar. Outro documento pode obtê-los desse ficheiro com **Importar de ficheiro…**. Um estilo que precise de outro estilo traz esse também.
- Marque **Bloqueado** num estilo para o bloquear. Depois marque **Limitar a formatação aos estilos que não estão bloqueados** para ativar a limitação. Enquanto a limitação estiver ativa, ninguém pode formatar o texto manualmente, por exemplo com **Negrito** ou **Centrar**, e ninguém pode usar um estilo bloqueado. Podem continuar a usar todos os outros estilos. A barra de estado indica quando um comando é recusado. Desmarque a caixa para desativar a limitação. Se o documento estiver protegido com palavra-passe, pare primeiro essa proteção, em **Rever > Restringir Edição**. A limitação e os bloqueios são guardados no ficheiro.
- Por baixo da lista, a caixa **Ordenar** coloca os estilos por ordem. **Alfabeticamente** ordena pelo nome. **Conforme recomendado** coloca primeiro os estilos mais úteis. **Por tipo** lista os estilos de parágrafo, depois os estilos ligados e, por fim, os estilos de carácter. **Baseado em** agrupa cada estilo com o estilo em que assenta.

## Criar um estilo a partir do seu texto

1. Formate um parágrafo da maneira que pretende. Por exemplo, coloque-o a negrito, centre-o e defina o tamanho.
2. Clique em **Novo Estilo** na parte inferior do painel, ou clique em **Criar um Estilo** no separador **Base**.
3. Escreva um **Nome**. Um nome pode ter até 255 letras e não pode ser o nome de outro estilo.
4. Verifique as outras opções e clique em **OK**.

O **Tipo de estilo** pode ser **Parágrafo**, **Carácter** ou **Ligado**. Um estilo ligado é um estilo de parágrafo com um estilo de carácter de aspeto igual a seu lado (com o nome do estilo de parágrafo e "Car" acrescentado), por isso o aspeto pode ser aplicado a um parágrafo inteiro ou apenas a algumas palavras. Quando mais tarde alterar o estilo de parágrafo, o seu estilo de carácter também adota o novo aspeto.

Um estilo de **Tabela** trata das linhas, da linha de cabeçalho e das linhas alternadas de uma tabela, e um estilo de **Lista** trata dos números ou marcas de uma lista. Para estes dois, escreva o **Nome** e clique em **OK**, e a caixa desse tipo abre-se com o nome já preenchido. Uma lista criada desta forma é sempre guardada como estilo de lista. Um estilo de tabela ou de lista não é mantido quando guarda o documento como ficheiro .odt (estilos de tabela) ou .rtf (ambos); Verificar Compatibilidade (Ficheiro > Informações) indica-lho.

**Disponível em** escolhe **Apenas neste documento** ou **Novos documentos baseados neste modelo**. Com a segunda opção, o estilo fica também guardado no modelo a partir do qual os novos documentos são criados.

O novo estilo fica guardado com o seu documento, e o seu parágrafo passa a usá-lo. Um **Anular** (Ctrl+Z) retira o estilo.

## Alterar um estilo

1. Clique num parágrafo que tenha o estilo. Ou clique no estilo no painel.
2. Clique em **Modificar** na parte inferior do painel, ou clique em **Modificar Estilo** no separador **Base**.
3. Altere o que pretender e clique em **OK**.

A caixa de diálogo tem estas opções:

- **Nome** é o nome do estilo. Um estilo que vem com o JeffWrite mantém o seu nome.
- **Baseado em** é o estilo do qual este parte. O novo estilo parece-se com esse estilo, exceto no que alterar. Se mais tarde alterar o estilo base, este estilo acompanha-o.
- **Estilo do parágrafo seguinte** é o estilo que o parágrafo seguinte recebe quando prime **Enter** no fim deste. Um título é normalmente seguido de Normal.
- **Tipo de letra**, **tamanho**, **Negrito**, **Itálico**, **Sublinhado** e **cor** definem o aspeto das palavras.
- **Alinhamento**, **avanço**, **espaçamento** e **espaçamento entre linhas** definem o aspeto dos parágrafos.
- **Adicionar à galeria de estilos** coloca o estilo na galeria do separador **Base**.
- **Atualizar automaticamente** faz com que o estilo acompanhe a sua formatação. Quando altera um parágrafo que tem este estilo, o estilo muda para corresponder, e o mesmo acontece com todos os outros parágrafos que o têm.

Quando altera um estilo, os parágrafos que o têm também mudam. Se deu a um parágrafo um aspeto próprio, como uma palavra a vermelho, esse aspeto mantém-se.

Se clicar em **OK** sem alterar nada, o documento não é alterado.

## Ver de onde vem o aspeto do seu texto

Clique em **Inspetor de Estilos** na parte inferior do painel Estilos. O painel segue o cursor, no texto, num cabeçalho, num rodapé ou numa nota, e mostra três coisas:

- O **Estilo de parágrafo** do parágrafo. Se o parágrafo estiver numa tabela, o estilo da tabela aparece por baixo. Por baixo do nome, "Mais" indica o que o parágrafo define por si próprio, por cima do seu estilo, como o alinhamento, os avanços, o espaçamento, as linhas, as posições de tabulação, os limites, o sombreado, a quebra de página antes, o nível de contorno, a numeração ou as marcas, e a direção do texto. **Limpar Formatação de Parágrafo** retira estes aspetos, para que o parágrafo passe a ter o aspeto indicado pelo seu estilo. O que o estilo de uma tabela dá aos seus parágrafos não é indicado, porque não é próprio do parágrafo.
- O **Estilo de carácter** do texto, se tiver um. **Limpar Estilo de Carácter** retira-o.
- A **Formatação do texto** que as letras têm por si próprias, como um tipo de letra, um tamanho, negrito, uma cor, texto oculto ou um limite. **Limpar Formatação de Carácter** retira-a, para que as letras fiquem com o aspeto indicado pelos seus estilos. O idioma do texto e o seu estilo de carácter mantêm-se.

Selecione primeiro o texto para limpar apenas esse texto. Sem texto selecionado, o painel descreve a letra antes do cursor, e **Limpar Estilo de Carácter** e **Limpar Formatação de Carácter** atuam sobre toda a sequência de letras à volta do cursor que tenham o mesmo aspeto que essa letra. Se selecionar vários parágrafos ou letras diferentes, o painel indica "Vários estilos na seleção" ou "Vários aspetos na seleção", lista o que a seleção tem, e os botões atuam sobre tudo isso.

Cada botão é um único passo, por isso **Anular** (Ctrl+Z) repõe o aspeto, e o cursor mantém-se onde estava. Alterar um estilo nunca faz com que os seus parágrafos passem a indicar o aspeto por si próprios, por isso um parágrafo que segue o seu estilo não mostra nada em "Mais". Shift+F1 continua a abrir Mostrar Formatação, que mostra o próprio aspeto.

## Atualizar um estilo para corresponder ao seu texto

Formate um parágrafo da maneira que pretende. Depois clique em **Atualizar Estilo para Corresponder à Seleção** no separador **Base**. O estilo desse parágrafo passa a incluir as alterações que fez, e todos os parágrafos com esse estilo acompanham-nas.

## Guardar uma lista como estilo de lista

Um **estilo de lista** é uma lista numerada ou com marcas que tem um nome. Mantém os nove níveis: o número ou a marca de cada nível, o seu texto, onde começa e onde fica o texto.

1. Clique em **Lista Multinível** no separador **Base** e depois em **Definir Nova Lista Multinível…**.
2. Configure os níveis da maneira que pretende.
3. Marque **Guardar como estilo de lista** e escreva um nome. Se o nome estiver vazio ou já estiver em uso, a caixa indica-o e continua aberta.
4. Clique em **OK**. Os parágrafos selecionados passam a usar o estilo de lista.

O estilo de lista passa a aparecer em dois sítios: em **Estilos de Lista** na galeria **Lista Multinível** (os primeiros 100), e no painel **Estilos** (todos). Selecione parágrafos e clique no seu nome para lhes dar o estilo de lista.

- **Alterá-lo.** Clique em **Lista Multinível**, **Modificar Estilo de Lista** e no nome, ou escolha o estilo de lista no painel **Estilos** e clique em **Modificar…**. Todos os parágrafos que têm o estilo de lista mudam com ele, no texto, nos cabeçalhos, nos rodapés e nas notas. No texto é um único passo, por isso um **Anular** o desfaz.
- **Eliminá-lo.** Clique em **Lista Multinível**, **Eliminar Estilo de Lista** e no nome. Os parágrafos mantêm os seus números e marcas exatamente como estão. Simplesmente deixam de seguir um estilo.
- **Guardá-lo num ficheiro.** Um estilo de lista é guardado num ficheiro .docx como estilo de numeração, e num ficheiro .odt como estilo de lista. Volta a ser um estilo de lista quando abrir o ficheiro novamente. Um ficheiro pode ter até 1000 estilos de lista, e os restantes são usados como listas simples.

Um nível pode continuar ligado a um estilo de parágrafo, como em qualquer lista multinível. O estilo de parágrafo fica então numerado pelo estilo de lista, e **Modificar Estilo de Lista** mostra a ligação para que a possa alterar.

Se a caixa não tiver nenhuma lista a que atribuir o estilo (por exemplo, se o texto selecionado estiver bloqueado), nenhum estilo de lista é guardado, e uma mensagem indica-o.

## Alterar o aspeto dos números ou das marcas

Pode dar aos números ou às marcas de uma lista um tipo de letra, tamanho, cor, negrito, itálico ou sublinhado próprios, sem alterar as palavras ao lado.

1. Clique num número ou numa marca da lista. Ou coloque o cursor num item e prima **Alt+Shift+N** (**Selecionar Números**, também no menu do botão direito em **Marcas e Numeração**). Os números desse nível da lista ficam selecionados, e uma mensagem na barra de estado indica-o.
2. Escolha o que pretende: um tipo de letra ou tamanho no separador **Base**, **Negrito**, **Itálico**, **Sublinhado**, uma cor, ou a caixa **Tipo de Letra** (**Ctrl+D**), que então mostra o tipo de letra próprio dos números.
3. Prima **Escape**, clique no texto ou mova o cursor para voltar às palavras.

A alteração aplica-se a todos os números ou marcas desse nível nessa lista, e cada escolha é um único passo, por isso um **Anular** a desfaz. Qualquer outro comando, bem como escrever, **Delete**, **Colar** e **Cortar**, primeiro deixam os números e só depois atuam sobre as palavras, como habitualmente. Isto funciona da mesma forma para uma lista no texto, numa célula de tabela, num cabeçalho ou rodapé que esteja a editar, numa nota de rodapé ou de fim que esteja a editar, e numa caixa de texto em que esteja a escrever. O aspeto é mantido nos ficheiros .docx e .odt. Um ficheiro .rtf não o mantém, e mostra os números com o aspeto do texto.

## Ver também

- [Alterar o aspeto do texto](font)
- [Copiar um aspeto com Copiar Formatação](format-painter)
- [Usar o JeffWrite com o teclado](keyboard)
