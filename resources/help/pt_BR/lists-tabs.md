# Marcadores, numeração e tabulações
<!-- keywords: lista com marcadores, marcadores, lista numerada, numeração, lista, tabulações, paradas de tabulação, régua, preenchimento de tabulação, preenchimento pontilhado, tabulação decimal, recuo deslocado, recuo francês, bullets -->

Uma lista coloca cada item em sua própria linha, marcado com um marcador ou um número. As paradas de tabulação alinham o texto em colunas organizadas, como os preços em um cardápio.

## Criar uma lista

1. Clique em um parágrafo ou selecione vários.
2. Clique em **Página Inicial > Parágrafo > Marcadores** ou em **Página Inicial > Parágrafo > Numeração**.

Clique no mesmo botão novamente para desativar a lista. Cada botão também tem uma seta. A seta ao lado de **Marcadores** oferece oito símbolos de marcador. A seta ao lado de **Numeração** oferece sete estilos, como 1. 2. 3., a. b. c., I. II. III. e (1) (2) (3). Escolha **Nenhum** para remover uma lista.

Para mais opções, escolha **Marcadores e Numeração…** em qualquer um dos menus. A guia **Marcadores** tem 12 símbolos e um botão **Caractere…** para um símbolo próprio. A guia **Numeração** tem uma caixa **Iniciar em**, para que a lista comece em 5, por exemplo.

**Aumentar Recuo** e **Diminuir Recuo** movem os itens da lista para dentro ou para fora de um nível, em intervalos de 0,6 cm. Um item recuado inicia uma lista própria, abaixo da anterior: os números ali seguem a. b. c. (e depois i. ii. iii., um nível adiante), e os marcadores passam a círculos (depois, quadrados). Por exemplo, selecione os itens 2 e 3 de uma lista numerada e clique em **Aumentar Recuo**: eles se tornam a. e b. abaixo de 1., e o item seguinte continua como 2.

## Alterar a aparência dos marcadores ou números

Clique em um marcador ou número de uma lista (ou posicione o cursor em um item e pressione **Alt+Shift+N**, ou escolha **Selecionar Números** no menu Numeração ou no menu do botão direito) para selecionar os marcadores ou números daquele nível no texto. Em seguida, escolha uma fonte, um tamanho ou uma cor, **Aumentar Fonte**, **Diminuir Fonte** ou **Limpar Formatação**. Apenas os marcadores ou números mudam, nunca as palavras, e cada escolha é uma etapa de **Desfazer**. Pressione **Esc** ou faça qualquer outra ação para voltar às palavras. Um arquivo `.pub` mantém o tamanho, mas não a cor de um marcador nem a fonte de um marcador redondo, e avisa disso ao salvar.

## Digitar uma lista

- Digite `*` ou `-` seguido de um espaço no início de um parágrafo para começar uma lista com marcadores.
- Digite `1.` ou `1)` seguido de um espaço para começar uma lista numerada.
- Pressione Enter para o próximo item. Pressione Enter em um item vazio para encerrar a lista.
- Pressione Backspace no início de um item para remover o marcador.

Para desativar isso, desmarque **Formatação automática ao digitar** na guia **Revisão de Texto** de **Arquivo > Opções** (janela **Opções do JeffPub**).

## O que são paradas de tabulação

Uma parada de tabulação é um ponto na linha para onde o texto salta quando você pressiona a tecla Tab. Se você não definir nenhuma, Tab salta até a próxima parada padrão. Essas paradas ficam a cerca de 1,3 cm uma da outra, contadas a partir da borda esquerda do texto, a menos que você as altere (veja **Alterar as paradas de tabulação padrão** abaixo). Se o texto após um Tab não couber na linha, o Tab e esse texto passam juntos para o início da linha seguinte, desde que a primeira palavra caiba ali depois da parada do Tab. Se não couber, o Tab fica no fim da linha e o texto começa na linha seguinte, na borda esquerda do parágrafo. Uma parada pode ser de um destes quatro tipos:

- **Esquerda:** o texto começa na parada.
- **Centralizada:** o texto fica centralizado na parada.
- **Direita:** o texto termina na parada.
- **Decimal:** os pontos decimais se alinham na parada.

Uma parada também pode ter um preenchimento. É uma sequência de pontos, traços, uma linha ou marcadores que preenche o espaço antes da parada. Uma linha de cardápio como "Sopa ....... R$ 4,50" é uma parada à direita com preenchimento pontilhado.

As paradas de tabulação pertencem aos parágrafos. Elas são contadas a partir da borda esquerda do texto, dentro da margem da caixa. As paradas padrão são a única exceção: pertencem à publicação inteira.

## Definir paradas de tabulação na régua

1. Clique em **Exibir > Mostrar > Réguas**, se as réguas estiverem ocultas.
2. Clique no texto. A régua mostra a largura do texto em branco.
3. Clique na régua no ponto onde deseja uma parada. Aparece uma parada de tabulação à esquerda.
4. Arraste uma parada para movê-la. Arraste-a para baixo, para fora da régua, para removê-la.

## Definir paradas de tabulação em uma caixa de diálogo

1. Clique no parágrafo e dê um clique duplo na régua. A caixa de diálogo **Parágrafo** abre na guia **Tabulações**. (Você também pode abri-la em **Página Inicial > Parágrafo > Espaçamento entre Linhas > Parágrafo…** e clicar na guia **Tabulações**.)
2. Clique em **Adicionar** e dê um clique duplo na nova **Posição** para digitar um número.
3. Escolha um **Alinhamento** (esquerda, centralizado, direita ou decimal) e um **Preenchimento** para a linha.
4. Clique em **OK**.

**Excluir** remove a linha selecionada. **Limpar Tudo** remove todas as paradas.

Em uma célula de tabela, a tecla Tab passa para a próxima célula. Veja [Criar e editar tabelas](tables).

## Alterar as paradas de tabulação padrão

Quando um parágrafo não tem paradas de tabulação próprias, a tecla Tab salta para a próxima parada padrão. Inicialmente elas ficam a cerca de 1,3 cm uma da outra, e uma única configuração define o espaçamento de todos os parágrafos da publicação.

1. Abra a caixa de diálogo **Parágrafo** e clique em sua guia **Tabulações**, como descrito acima. Não é preciso selecionar nenhum texto antes.
2. Abaixo da lista de paradas, digite uma distância em **Paradas de tabulação padrão**. Ela pode variar de 1 ponto a 1.584 pontos (22 polegadas). A caixa usa as unidades de medida escolhidas em **Arquivo > Opções**, e você pode digitar uma unidade, como 1 cm.
3. Clique em **OK**.

Todo o texto que usa paradas padrão passa ao novo espaçamento de imediato, e **Desfazer** restaura o espaçamento anterior. A publicação mantém a configuração ao ser salva, tanto como arquivo JeffPub quanto como arquivo .pub. As paradas que você define sozinho, na régua ou com **Adicionar**, permanecem onde você as colocou.

## Consulte também

- [Formatar texto](formatting-text)
- [Usar estilos](styles)
- [A guia Página Inicial](tab-home)
