# Criar formulários com controles de conteúdo
<!-- keywords: controle de conteúdo, controles de conteúdo, formulário, formulários, preencher, texto formatado, controle de imagem, caixa de combinação, seção repetida, adicionar item, texto simples, lista suspensa, seletor de data, calendário, caixa de seleção, marca de seleção, título, tag, espaço reservado, bloquear, não pode ser excluído, propriedades -->

Um **controle de conteúdo** é uma caixa no seu texto que uma pessoa preenche: uma linha de texto, parágrafos formatados, uma imagem, uma escolha de uma lista, uma data de um calendário, uma caixa de seleção ou uma seção que pode ser repetida. Use-os para criar um formulário que outras pessoas possam preencher sem alterar o restante do documento.

## Inserir um controle

1. Posicione o cursor onde o controle deve ficar.
2. Escolha **Inserir > Controle de Conteúdo** e, em seguida, o tipo desejado:
   - **Texto Formatado:** uma caixa para palavras formatadas. Com parágrafos selecionados, ou em um parágrafo sem conteúdo, o controle contém parágrafos inteiros, incluindo listas e tabelas, e Enter cria um novo parágrafo dentro dele. Criado em um parágrafo que já tem outras palavras, contém apenas as palavras desse parágrafo, e Enter ali divide o controle em dois.
   - **Texto Simples:** uma caixa para palavras. Mostra o espaço reservado "Inserir texto" até que alguém digite algo. Com palavras selecionadas, o controle é criado em volta delas.
   - **Imagem:** um espaço para uma imagem. Mostra "Adicionar uma imagem" até que uma seja inserida.
   - **Caixa de Combinação:** uma lista de opções que também aceita o que você digitar. Mostra "Escolher ou digitar um item" até que um item seja escolhido ou digitado.
   - **Lista Suspensa:** uma lista de opções. Mostra "Escolher um item" até que um seja escolhido.
   - **Seletor de Data:** uma data escolhida em um calendário. Mostra "Escolher uma data" até que uma data seja selecionada.
   - **Caixa de Seleção:** uma pequena caixa que fica marcada ou desmarcada.
   - **Seção Repetida:** o parágrafo onde está o cursor (ou os parágrafos selecionados) se torna o primeiro item de uma seção que pode ter mais itens.

Um controle recebe um sombreado claro para que você veja onde ele começa e termina. Quando o cursor está dentro dele, aparece um contorno, e o título fica em uma guia acima dele. Inserir um controle é uma etapa que pode ser desfeita.

## Preencher um controle

- **Texto Formatado:** clique no espaço reservado e digite. Tudo o que você pode fazer no texto, como negrito, listas e tabelas, também pode ser feito dentro de um controle que contém parágrafos.
- **Imagem:** clique no controle, ou pressione Enter com o cursor nele, e escolha um arquivo de imagem; ou arraste um arquivo de imagem para cima dele. Uma imagem colocada no lugar de outra assume o tamanho da primeira, mantendo a proporção. Um controle de imagem começa com 5 cm × 5 cm. **Limpar Imagem** (no menu Controle de Conteúdo) faz o espaço reservado voltar.
- **Caixa de Combinação:** clique no espaço reservado e digite, ou clique duas vezes no controle (ou pressione Alt+Seta para Baixo com o cursor nele) e clique em um item.
- **Seção Repetida:** clique no botão **+** no fim da seção, ou escolha **Adicionar Item**, para acrescentar um item após o último. Cada novo item é uma cópia do último com todos os controles nele vazios novamente. **Remover Item** tira o item onde está o cursor; uma seção mantém pelo menos um item e comporta no máximo 1.000. Com Controlar Alterações ativado, um item adicionado é uma inserção controlada e um item removido é uma exclusão controlada, para que um revisor possa vê-los, e Rejeitar Todas as Alterações devolve tudo ao estado original. Com Controlar Alterações ativado, não é possível adicionar nem remover itens de uma seção que termina o documento: desative Controlar Alterações ou coloque um parágrafo após a seção.
- **Texto Simples:** clique no espaço reservado e digite. O que você digitar ocupa o seu lugar. Pressione Shift+Enter para uma quebra de linha; Enter não cria um novo parágrafo dentro de um controle.
- **Lista Suspensa:** clique no controle (ou pressione Enter ou Alt+Seta para Baixo com o cursor nele) e clique em um item. O item escolhido fica marcado na próxima vez.
- **Seletor de Data:** clique no controle e, em seguida, clique em um dia no calendário. **Hoje** insere a data de hoje. **Limpar** faz o espaço reservado voltar.
- **Caixa de Seleção:** clique nela, ou pressione a barra de espaço com o cursor nela, para marcá-la ou desmarcá-la.

Uma lista suspensa, um seletor de data, uma caixa de seleção e um controle de imagem contêm apenas o que for escolhido para eles: não é possível digitar neles.

## Alterar as propriedades de um controle

Posicione o cursor no controle e escolha **Inserir > Controle de Conteúdo > Propriedades**. Você pode definir:

- **Título** e **Tag:** o título aparece na guia acima do controle. A tag é um nome curto que outros programas podem usar para localizar o controle.
- **Itens da lista** (lista suspensa e caixa de combinação): Adicionar, renomear (clique duas vezes em um item), Remover, Mover para Cima e Mover para Baixo. Uma lista comporta até 1.000 itens.
- **Formato de data** (seletor de data): escolha um formato ou digite o seu, como MMMM d, yyyy. A caixa mostra como fica a data de hoje nesse formato.
- **O controle não pode ser excluído:** o controle permanece, embora o conteúdo dentro dele possa ser alterado.
- **O conteúdo não pode ser editado:** o controle pode ser excluído, mas o conteúdo dentro dele não pode ser alterado. Isso inclui digitar, colar, arrastar, Localizar e Substituir, uma correção ortográfica, uma nova aparência para as palavras, Copiar Formatação, comandos de tabela e aceitar ou rejeitar uma alteração controlada dentro dele. Uma alteração controlada feita antes do bloqueio é resolvida mais tarde.
- **Não é possível adicionar nem remover itens** (seção repetida): Adicionar Item e Remover Item não fazem nada e informam o motivo. Posicione o cursor em qualquer item para ver esta caixa para a seção inteira.

Escolha **OK** para aplicar as alterações como uma única etapa que pode ser desfeita.

## Boas práticas

- Um controle que contém parágrafos inteiros mantém o seu texto separado dos parágrafos ao redor. Se ele não puder ser excluído, ou se o seu conteúdo não puder ser editado, Backspace e Delete na sua borda não fazem nada, pois moveriam palavras para dentro ou para fora dele. Se não houver bloqueio, unir um parágrafo através da borda do controle coloca o parágrafo unido do lado em que o cursor está, e o controle mantém os seus outros parágrafos; um controle com apenas um parágrafo nunca fica sem nenhum, de modo que o parágrafo unido permanece nele.
- Um bloqueio em um controle que envolve linhas ou células inteiras de tabela é mantido no arquivo, mas o JeffWrite não o aplica. O mesmo vale para um controle que começa com uma tabela.
- Em um documento protegido para preenchimento de formulários, o texto é somente leitura, mas você pode preencher os controles que não estão bloqueados. Digite em um controle de texto, marque uma caixa de seleção ou escolha em uma caixa de combinação, uma lista suspensa ou um seletor de data. Pressione **Tab** para ir ao próximo controle e **Shift+Tab** para voltar. Controles que contêm parágrafos inteiros, controles de imagem, seções repetidas e controles com conteúdo bloqueado permanecem como estão.
- Um documento comporta até 10.000 controles, e os controles podem estar dentro uns dos outros até 8 níveis de profundidade. Uma seção repetida e os seus itens contam como controles.
- Controles de arquivos de outros programas são exibidos e mantidos como estavam. Um tipo que o JeffWrite não consegue criar (como uma galeria de blocos de construção, uma equação ou um grupo) é mantido no lugar; você pode alterar o seu título, tag e bloqueios, mas não o seu conteúdo.
- Os controles são salvos em arquivos `.docx`. Em outros tipos de arquivo, as palavras permanecem, mas o controle não. A Verificar Compatibilidade informa isso e indica os tipos sem correspondência: seções repetidas, controles de imagem e caixas de combinação.
