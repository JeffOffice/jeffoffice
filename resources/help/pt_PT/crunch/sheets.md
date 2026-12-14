# Trabalhar com folhas
<!-- keywords: folha, folhas, separador, separadores, adicionar, inserir, nova folha, eliminar, remover, mudar o nome, renomear, nome, mover, copiar, duplicar, reordenar, arrastar, ocultar, mostrar, reexibir, cor do separador, cor, selecionar várias folhas, Shift+F11, #REF!, referência 3D, Mover ou Copiar -->

Um livro de cálculo é composto por **folhas**, e os **separadores** na parte inferior da janela são os respetivos nomes. Clique num separador para mostrar essa folha. Cada alteração indicada abaixo é um passo que pode ser anulado e fica guardada no livro de cálculo.

## Adicionar uma folha

- Clique no botão **+** depois do último separador para adicionar uma folha no fim.
- Prima **Shift+F11**, ou use **Base > Inserir > Inserir Folha**, para adicionar uma folha antes da que está a ver.

A nova folha fica vazia, recebe o próximo nome livre (Sheet4, Sheet5, e assim sucessivamente) e abre de imediato. Um livro de cálculo pode ter até 1000 folhas; a partir daí, o JeffCrunch informa o utilizador e não adiciona nenhuma, porque um ficheiro com mais do que isso não é um que o programa consiga abrir.

## Mudar o nome de uma folha

**Clique duas vezes** no separador, escreva o novo nome e prima **Enter** (**Esc** cancela). Também pode usar **Base > Formatar > Renomear Folha**.

Um nome pode ter até 31 carateres. Não pode estar vazio, não pode conter nenhum dos carateres **: \ / ? * [ ]**, não pode começar nem terminar com um apóstrofo, e não pode ser igual ao nome de outra folha (as maiúsculas e minúsculas não contam como diferença). O nome "History" está reservado para o programa. Se o nome for recusado, o JeffCrunch indica o motivo e a folha mantém o seu nome.

Cada fórmula que indica o nome da folha passa a usar o novo nome. Exemplo: **=Orçamento!B2** passa a ser **='1.º Trimestre'!B2** quando muda o nome de Orçamento para 1.º Trimestre. Os nomes que apontam para a folha, as regras de formatação condicional e de validação, e os gráficos também seguem o novo nome.

## Eliminar uma folha

Clique com o botão direito no separador e escolha **Eliminar Folha**, ou use **Base > Eliminar > Eliminar Folha**. Se a folha tiver algum conteúdo, o JeffCrunch pergunta primeiro. As fórmulas de outras folhas que leem a folha eliminada mostram **#REF!**, o que significa que aquilo que liam já não existe. **Anular** repõe a folha e essas fórmulas.

Um livro de cálculo mantém sempre pelo menos uma folha visível.

## Mover ou copiar uma folha

- **Arraste** um separador para um novo lugar para mover a folha.
- Ou use **Base > Formatar > Mover ou Copiar Folha**. Escolha a folha à frente da qual deve ficar a folha escolhida (ou **(depois da última folha)**) e marque **Copiar, deixando os originais no lugar** para copiar em vez de mover. Uma cópia recebe um nome como **Orçamento (2)** e abre de imediato.

As fórmulas continuam a ler as folhas que liam, independentemente de onde as folhas estejam. Uma cópia tem as mesmas células, fórmulas, formatos e tamanhos da folha de origem. Uma referência sem nome de folha (como **A1**) lê a célula da própria cópia; uma referência que indica uma folha (como **Folha1!A1**) continua a indicar essa folha, mesmo que seja a folha de onde a cópia provém.

Uma cópia também tem a proteção, o filtro, as ligações, a configuração de página e as quebras de página da original, os grupos de linhas e colunas e o aspeto das suas barras de dados; as ligações acompanham as linhas inseridas ou eliminadas, na original antes da cópia e na cópia depois dela. Não tem as imagens, gráficos, notas, tabelas dinâmicas, minigráficos nem os nomes que pertencem apenas à original, porque o JeffCrunch ainda não copia esses elementos; quando isso acontece, indica quais são. Uma folha que tenha tabelas é copiada com cópias delas (cada uma com um nome, um identificador e uma parte própria, e as fórmulas da cópia referem as suas próprias tabelas). Eliminar uma folha leva consigo as respetivas tabelas; uma fórmula de outra folha que mencionasse uma delas passa a mostrar #REF!, e **Anular** a repõe.

Para enviar uma folha para **outro livro de cálculo**, escolha-o em **Para o livro** na mesma caixa: um dos livros abertos, ou **(nova pasta de trabalho)**, que é criado com a folha como única folha. Com essa caixa marcada, a folha é copiada; com a caixa desmarcada, a folha é movida, o que significa que é copiada e depois retirada do primeiro livro. Cada livro de cálculo tem um passo de **Anular**: **Anular** no outro livro retira lá a folha, e **Anular** no primeiro livro volta a colocá-la lá. As fórmulas de outras folhas do primeiro livro que leiam uma folha movida mostram um erro até anular a operação, e a caixa indica isso antes de se fazer seja o que for. Uma movimentação nunca retira a folha enquanto não estiver toda no outro livro; o que o outro livro não consegue conter aparece na caixa como perdido, e **Cancelar** deixa tudo como estava. Um livro tem de manter pelo menos uma folha visível, e um livro aberto apenas para leitura, ou retido, não pode ser alterado, pelo que o JeffCrunch informa e não faz nada.

A folha segue com as suas células, formatos, tamanhos, células unidas, formatação condicional, regras do que pode ser escrito, notas, ligações para páginas Web, configuração de impressão, cor do separador, filtro, a formatação dentro do texto das células, minigráficos, as células excluídas da Verificação de Erros, cenários e os nomes que pertencem apenas à folha. Os formatos, tipos de letra e cores são acrescentados ao outro livro (uma cor do tema do primeiro livro é mantida como a cor que apresenta quando os dois temas são diferentes). A forma como a folha é apresentada (linhas e colunas fixas, zoom, linhas de grelha e a forma como é lida), a altura predefinida das linhas e a largura predefinida das colunas também são transferidas. As fórmulas que leem a própria folha copiada permanecem na cópia, e o mesmo acontece com as fórmulas que leem outra folha enviada com ela; uma cópia cujo nome já está em uso recebe um nome como **Orçamento (2)**.

O que não pode ser transferido aparece na caixa antes de se fazer seja o que for, uma linha por cada item, em "Estes serão perdidos" no caso de uma movimentação e "Estes não serão copiados" no caso de uma cópia. Trata-se das imagens, gráficos, formas, imagens em cabeçalhos e rodapés, tabelas dinâmicas, minigráficos que leem outras folhas, proteção, notas que são conversas de comentários, e as notas para além dos primeiros 20 000 de uma folha; uma regra, nome ou ligação que lê outra folha, um nome ou uma tabela do primeiro livro; um filtro por cor; e qualquer parte que o outro livro não consiga conter. Uma folha que tenha uma tabela, ou uma fórmula sobre um bloco de folhas, como **Folha1:Folha3**, ainda não é copiada para outro livro, e o JeffCrunch indica isso.

As fórmulas que leem outras folhas do primeiro livro passam a ser ligações para o respetivo ficheiro, por isso o primeiro livro tem de ter sido guardado pelo menos uma vez como ficheiro .xlsx. A cópia mostra os valores que o primeiro livro tem neste momento. Esses valores mudam quando as ligações forem atualizadas (**Atualizar Valores** em **Dados > Editar Ligações**). Se o primeiro livro tiver alterações não guardadas, as ligações leem o seu ficheiro guardado quando forem atualizadas, por isso guarde-o para manter estes valores. As células que usam nomes, tabelas, uma matriz ou um transbordo, ou que leem um terceiro livro, são transferidas com os valores que mostram, e a caixa indica quantas são. Ambos os livros têm de contar as datas a partir do mesmo ano (1900 ou 1904).

## Ocultar e mostrar uma folha

Clique com o botão direito no separador e escolha **Ocultar Folha** (ou use **Base > Formatar > Ocultar Folha**). A folha deixa de ser apresentada, mas continua no livro de cálculo e as fórmulas continuam a lê-la. Para a mostrar novamente, clique com o botão direito em qualquer separador e escolha **Mostrar Folha**, depois clique no nome dela na lista. A lista fica vazia quando não há nenhuma folha oculta.

## Colorir um separador

Clique com o botão direito no separador e escolha **Cor do Separador**, depois escolha uma cor, ou escolha **Sem Cor**. A cor aparece como uma linha por baixo do nome. Uma cor escolhida na paleta do tema fica guardada como a cor simples que tem atualmente.

## Várias folhas de uma vez

Use **Ctrl+clique** nos separadores para escolher mais do que um, ou clique num separador e use **Shift+clique** noutro para escolher todos os separadores entre eles. Os separadores escolhidos ficam sombreados. **Eliminar**, **Ocultar**, **Cor do Separador** e **Mover ou Copiar** passam então a atuar sobre todos eles como um único passo. Clique num separador que não esteja escolhido para escolher apenas esse.

O que escrever ou formatar enquanto várias folhas estiverem escolhidas altera apenas a folha que está a ver.

## O que não pode ser feito

- Um livro de cálculo que tenha uma fórmula sobre um bloco de folhas, como **=SOMA(Sheet1:Sheet3!A1)**, não pode ter folhas adicionadas, eliminadas, renomeadas ou movidas, porque isso mudaria as folhas que a fórmula abrange.
- Depois de guardar, **Anular** não pode recuar além de uma folha que tenha adicionado, copiado, eliminado, renomeado ou movido antes de guardar. O ficheiro guardado tem-nas tal como estão. Ocultar, mostrar e a cor do separador ainda podem ser anulados.
