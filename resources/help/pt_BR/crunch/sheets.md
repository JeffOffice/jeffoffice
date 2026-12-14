# Trabalhar com planilhas
<!-- keywords: planilha, planilhas, guia, guias, adicionar, inserir, nova planilha, excluir, remover, renomear, nome, mover, copiar, duplicar, reordenar, arrastar, ocultar, reexibir, mostrar, cor da guia, cor, selecionar várias planilhas, Shift+F11, #REF!, referência 3D, Mover ou Copiar -->

Uma pasta de trabalho é formada por **planilhas**, e as **guias** na parte inferior da janela são os nomes delas. Clique em uma guia para exibir essa planilha. Cada alteração abaixo é uma etapa que pode ser desfeita e fica salva na pasta de trabalho.

## Adicionar uma planilha

- Clique no botão **+** depois da última guia para adicionar uma planilha no final.
- Pressione **Shift+F11**, ou use **Página Inicial > Inserir > Inserir Planilha**, para adicionar uma planilha antes da que você está vendo.

A nova planilha fica vazia, recebe o próximo nome livre (Planilha4, Planilha5, e assim por diante) e é aberta imediatamente. Uma pasta de trabalho pode ter até 1.000 planilhas; além disso, o JeffCrunch informa o limite e não adiciona nenhuma, porque um arquivo com mais do que isso não é um que ele consegue abrir.

## Renomear uma planilha

**Clique duas vezes** na guia, digite o novo nome e pressione **Enter** (**Esc** cancela). Você também pode usar **Página Inicial > Formatar > Renomear Planilha**.

Um nome pode ter até 31 caracteres. Ele não pode ficar vazio, não pode conter nenhum dos caracteres **: \ / ? * [ ]**, não pode começar ou terminar com apóstrofo e não pode ser igual ao nome de outra planilha (letras maiúsculas não contam como diferença). O nome "History" é reservado para o programa. Se o nome for recusado, o JeffCrunch informa o motivo e a planilha mantém o nome anterior.

Toda fórmula que cita a planilha passa a usar o novo nome. Exemplo: **=Orçamento!B2** vira **='1º Trim Orçamento'!B2** quando você renomeia Orçamento para 1º Trim Orçamento. Nomes que apontam para a planilha, as regras de formatação condicional e de validação e os gráficos também acompanham a mudança.

## Excluir uma planilha

Clique com o botão direito na guia e escolha **Excluir Planilha**, ou use **Página Inicial > Excluir > Excluir Planilha**. Se a planilha tiver algum conteúdo, o JeffCrunch pergunta antes. As fórmulas de outras planilhas que leem a planilha excluída mostram **#REF!**, o que significa que o conteúdo lido não existe mais. **Desfazer** traz de volta a planilha e essas fórmulas.

Uma pasta de trabalho sempre mantém pelo menos uma planilha visível.

## Mover ou copiar uma planilha

- **Arraste** uma guia para um novo lugar para mover a planilha.
- Ou use **Página Inicial > Formatar > Mover ou Copiar Planilha**. Escolha a planilha na frente da qual a planilha selecionada deve ficar (ou **(depois da última planilha)**) e marque **Copiar, e deixar os originais onde estão** para copiar em vez de mover. A cópia recebe um nome como **Orçamento (2)** e é aberta.

As fórmulas continuam lendo as planilhas que liam, onde quer que elas estejam. Uma cópia tem as mesmas células, fórmulas, formatações e tamanhos da planilha de origem. Uma referência sem nome de planilha (como **A1**) lê a célula da própria cópia; uma referência que cita uma planilha (como **Planilha1!A1**) continua citando essa planilha, mesmo que seja a planilha de onde a cópia veio.

Uma cópia também tem a proteção, o filtro, os vínculos, a configuração de página e as quebras de página do original, os grupos de linhas e colunas, e a aparência das barras de dados; os vínculos acompanham as linhas inseridas ou excluídas, no original antes da cópia e na cópia depois dela. Ela não tem as imagens, gráficos, anotações, tabelas dinâmicas, minigráficos nem os nomes que pertencem somente ao original, porque o JeffCrunch ainda não copia esses itens; ele informa quais são quando isso acontece. Uma planilha que tem tabelas é copiada com cópias delas (cada uma com nome, identificador e parte própria, e as fórmulas da cópia citam as próprias tabelas). Excluir uma planilha leva as tabelas junto; uma fórmula em outra planilha que citava alguma delas passa a mostrar #REF!, e **Desfazer** a traz de volta.

Para enviar uma planilha para **outra pasta de trabalho**, escolha-a em **Para pasta de trabalho** na mesma caixa: uma das pastas de trabalho abertas, ou **(nova pasta de trabalho)**, que é criada com a planilha como única planilha. Com essa opção marcada, a planilha é copiada; desmarcada, a planilha é movida, o que significa que ela é copiada e depois retirada da primeira pasta de trabalho. Cada pasta de trabalho recebe uma etapa de Desfazer: **Desfazer** na outra pasta de trabalho retira a planilha de lá, e **Desfazer** na primeira pasta de trabalho a devolve. As fórmulas de outras planilhas da primeira pasta de trabalho que leem uma planilha movida mostram erro até você desfazer a ação, e a caixa avisa isso antes de qualquer alteração. Uma movimentação nunca retira a planilha antes que ela esteja inteira na outra pasta de trabalho; o que a outra pasta de trabalho não consegue receber é listado na caixa como perdido, e **Cancelar** deixa tudo como estava. Uma pasta de trabalho precisa manter pelo menos uma planilha visível, e uma pasta de trabalho aberta somente para leitura, ou retida, não pode ser alterada; nesses casos, o JeffCrunch informa e não faz nada.

A planilha vai com suas células, formatações, tamanhos, células mescladas, formatações condicionais, regras para o que pode ser digitado, anotações, vínculos para páginas da web, configuração de impressão, cor da guia, filtro, a formatação dentro do texto das células, minigráficos, as células excluídas da Verificação de Erros, cenários e os nomes que pertencem somente à planilha. As formatações, fontes e cores são adicionadas à outra pasta de trabalho (uma cor do tema da primeira pasta de trabalho é mantida como a cor que ela mostra quando os dois temas são diferentes). A forma como a planilha é exibida (linhas e colunas congeladas, zoom, linhas de grade e o sentido de leitura) e sua altura padrão de linha e largura padrão de coluna também são transferidas. Fórmulas que leem a própria planilha copiada continuam na cópia, e o mesmo vale para fórmulas que leem outra planilha enviada junto; uma cópia cujo nome já está em uso recebe um nome como **Orçamento (2)**.

O que não pode ser transferido é listado na caixa antes de qualquer ação, uma linha para cada item, em "Estes itens serão perdidos" para uma movimentação e "Estes itens não serão copiados" para uma cópia. São eles: as imagens, gráficos, formas, imagens em cabeçalhos e rodapés, tabelas dinâmicas, minigráficos que leem outras planilhas, proteção, anotações que são conversas de comentários e as anotações além das primeiras 20.000 de uma planilha; uma regra, nome ou vínculo que lê outra planilha, um nome ou uma tabela da primeira pasta de trabalho; um filtro por cor; e qualquer parte que a outra pasta de trabalho não consiga receber. Uma planilha que tem tabela, ou uma fórmula sobre um intervalo de planilhas, como **Planilha1:Planilha3**, ainda não é copiada para outra pasta de trabalho, e o JeffCrunch informa isso.

As fórmulas que leem outras planilhas da primeira pasta de trabalho se tornam vínculos com o arquivo dela, por isso é preciso ter salvado a primeira pasta de trabalho como arquivo .xlsx pelo menos uma vez. A cópia mostra os valores que a primeira pasta de trabalho tem agora. Eles mudam quando os vínculos são atualizados (**Atualizar Valores** em **Dados > Editar Links**). Se a primeira pasta de trabalho tiver alterações não salvas, os vínculos leem o arquivo salvo dela quando forem atualizados; salve-a para manter esses valores. Células que usam nomes, tabelas, uma matriz ou um derramamento, ou que leem uma terceira pasta de trabalho, chegam como os valores que mostram, e a caixa informa quantas são. As duas pastas de trabalho precisam contar datas a partir do mesmo ano (1900 ou 1904).

## Ocultar e reexibir uma planilha

Clique com o botão direito na guia e escolha **Ocultar Planilha** (ou use **Página Inicial > Formatar > Ocultar Planilha**). A planilha deixa de ser exibida, mas continua na pasta de trabalho, e as fórmulas continuam lendo-a. Para reexibi-la, clique com o botão direito em qualquer guia, escolha **Reexibir Planilha** e clique no nome dela na lista. A lista fica vazia quando nenhuma planilha está oculta.

## Colorir uma guia

Clique com o botão direito na guia, escolha **Cor da Guia** e depois uma cor, ou escolha **Sem Cor**. A cor aparece como uma linha sob o nome. Uma cor escolhida na paleta do tema é salva como a cor simples que ela tem agora.

## Várias planilhas de uma vez

Use **Ctrl+clique** nas guias para selecionar mais de uma, ou clique em uma guia e use **Shift+clique** em outra para selecionar todas as guias entre elas. As guias selecionadas ficam sombreadas. **Excluir**, **Ocultar**, **Cor da Guia** e **Mover ou Copiar** então funcionam em todas elas como uma única etapa. Clique em uma guia que não esteja selecionada para selecionar apenas essa.

O que você digitar ou formatar enquanto várias planilhas estiverem selecionadas altera somente a planilha que você está vendo.

## O que não pode ser feito

- Uma pasta de trabalho que tem uma fórmula sobre um intervalo de planilhas, como **=SOMA(Planilha1:Planilha3!A1)**, ainda não pode ter planilhas adicionadas, excluídas, renomeadas ou movidas, porque isso mudaria quais planilhas a fórmula abrange.
- Depois de salvar, **Desfazer** não volta além de uma planilha adicionada, copiada, excluída, renomeada ou movida antes do salvamento. O arquivo salvo mantém essas alterações como estão. Ocultar, reexibir e a cor da guia ainda podem ser desfeitos.
