# Marcas, numeração e tabulações
<!-- keywords: lista com marcas, lista com marcadores, lista numerada, numeração, marcas, marcadores, lista, posições de tabulação, tabulações, régua, carácter de preenchimento, preenchimento com pontos, tabulação decimal, avanço pendente, deslocamento de lista -->

Uma lista coloca cada item na sua própria linha, assinalado com uma marca ou um número. As posições de tabulação alinham o texto em colunas organizadas, como os preços numa ementa.

## Criar uma lista

1. Clique num parágrafo ou selecione vários.
2. Clique em **Base > Parágrafo > Marcas** ou em **Base > Parágrafo > Numeração**.

Clique novamente no mesmo botão para desativar a lista. Cada botão também tem uma seta. A seta ao lado de **Marcas** oferece oito símbolos de marca. A seta ao lado de **Numeração** oferece sete estilos, como 1. 2. 3., a. b. c., I. II. III. e (1) (2) (3). Escolha **Nenhuma** para remover uma lista.

Para mais opções, escolha **Marcas e Numeração…** em qualquer um dos menus. O separador **Marcas** tem 12 símbolos e um botão **Carácter…** para o seu próprio símbolo. O separador **Numeração** tem uma caixa **Iniciar em**, para que uma lista possa começar em 5, por exemplo.

**Aumentar Avanço** e **Diminuir Avanço** deslocam os itens da lista para dentro ou para fora de um nível, cerca de 0,6 cm de cada vez. Um item deslocado para dentro inicia uma lista própria, subordinada ao item anterior: aí, os números passam a a. b. c. (e depois i. ii. iii., um nível abaixo), e as marcas passam a círculos (e depois a quadrados). Por exemplo, selecione os itens 2 e 3 de uma lista numerada e clique em **Aumentar Avanço**: passam a a. e b. sob 1., e o item seguinte continua a ser 2.

## Alterar o aspeto das marcas ou dos números

Clique numa marca ou num número de uma lista (ou coloque o cursor num item e prima **Alt+Shift+N**, ou escolha **Selecionar Números** no menu Numeração ou no menu de clique com o botão direito) para selecionar as marcas ou os números desse nível no artigo. Depois, escolha um tipo de letra, um tamanho ou uma cor, **Aumentar Tipo de Letra**, **Reduzir Tipo de Letra** ou **Limpar Formatação**. Apenas as marcas ou os números mudam, nunca as palavras, e cada escolha corresponde a um passo de **Anular**. Prima **Esc**, ou faça outra ação, para voltar às palavras. Um ficheiro `.pub` mantém o tamanho, mas não a cor de uma marca nem o tipo de letra de uma marca redonda, e avisa disso ao guardar.

## Escrever uma lista

- Escreva `*` ou `-` e um espaço no início de um parágrafo para começar uma lista com marcas.
- Escreva `1.` ou `1)` e um espaço para começar uma lista numerada.
- Prima Enter para o item seguinte. Prima Enter num item vazio para terminar a lista.
- Prima Backspace no início de um item para remover a sua marca.

Para desativar isto, desmarque **Formatar automaticamente à medida que escreve** no separador **Verificação** de **Ficheiro > Opções** (a janela **Opções do JeffPub**).

## O que são as posições de tabulação

Uma posição de tabulação é um ponto na linha para onde o texto salta ao premir a tecla Tab. Se não definir nenhuma, Tab salta para a próxima posição de tabulação predefinida. Estas estão afastadas cerca de 1,3 cm, contadas a partir da margem esquerda do texto, salvo se as alterar (veja **Alterar as posições de tabulação predefinidas** abaixo). Se o texto a seguir a um Tab não couber na linha, o Tab e esse texto passam juntos para o início da linha seguinte, desde que a primeira palavra caiba aí depois da posição do Tab. Se não couber, o Tab fica no fim da linha e o texto começa na linha seguinte, na margem esquerda do parágrafo. Uma posição pode ser de um de quatro tipos:

- **Esquerda:** o texto começa na posição.
- **Centro:** o texto fica centrado na posição.
- **Direita:** o texto termina na posição.
- **Decimal:** as vírgulas decimais alinham-se na posição.

Uma posição pode também ter um carácter de preenchimento. Trata-se de uma linha de pontos, traços, uma linha ou marcas que preenche o espaço antes da posição. Uma linha de menu como "Sopa ....... 4,50 €" é uma tabulação à direita com um carácter de preenchimento de pontos.

As posições de tabulação pertencem aos parágrafos. Contam a partir da margem esquerda do texto, dentro da margem da caixa. As posições de tabulação predefinidas são a única exceção: pertencem a toda a publicação.

## Definir posições de tabulação na régua

1. Clique em **Ver > Mostrar > Réguas** se as réguas estiverem ocultas.
2. Clique no texto. A régua mostra a largura do texto a branco.
3. Clique na régua onde quer uma posição. Aparece uma posição de tabulação à esquerda.
4. Arraste uma posição para a mover. Arraste-a para baixo, para fora da régua, para a remover.

## Definir posições de tabulação numa caixa de diálogo

1. Clique no parágrafo e faça duplo clique na régua. Abre-se a caixa de diálogo **Parágrafo** no separador **Tabulações**. (Também pode abri-la em **Base > Parágrafo > Espaçamento entre Linhas > Parágrafo…** e clicar no separador **Tabulações**.)
2. Clique em **Adicionar** e, depois, faça duplo clique na nova **Posição** para escrever um número.
3. Escolha um **Alinhamento** (esquerda, centro, direita ou decimal) e um **Carácter de preenchimento** para a linha.
4. Clique em **OK**.

**Eliminar** remove a linha selecionada. **Limpar Tudo** remove todas as posições.

Numa célula de tabela, a tecla Tab passa para a célula seguinte. Veja [Criar e editar tabelas](tables).

## Alterar as posições de tabulação predefinidas

Quando um parágrafo não tem posições de tabulação próprias, a tecla Tab salta para a próxima posição predefinida. Começam afastadas cerca de 1,3 cm, e uma única definição as espaça igualmente em todos os parágrafos da publicação.

1. Abra a caixa de diálogo **Parágrafo** e clique no seu separador **Tabulações**, como descrito acima. Não precisa de selecionar qualquer texto primeiro.
2. Abaixo da lista de posições, escreva uma distância em **Posições de tabulação predefinidas**. Pode ser qualquer valor entre 1 ponto e 1 584 pontos (cerca de 56 cm). A caixa usa as unidades de medida que escolheu em **Ficheiro > Opções**, e pode escrever uma unidade, como 1 cm.
3. Clique em **OK**.

Todo o texto que usa posições predefinidas passa de imediato para o novo espaçamento, e **Anular** repõe o espaçamento antigo. A publicação mantém a definição ao ser guardada, como ficheiro JeffPub ou como ficheiro .pub. As posições que definir por si, na régua ou com **Adicionar**, mantêm-se onde as colocou.

## Ver também

- [Formatar texto](formatting-text)
- [Usar estilos](styles)
- [O separador Base](tab-home)
