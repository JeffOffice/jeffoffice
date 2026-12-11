# Inserir e eliminar linhas, colunas e células
<!-- keywords: inserir células cortadas, inserir células copiadas, deslocar para a direita, deslocar para baixo, inserir, eliminar, remover, linha, coluna, célula, deslocar, mover, adicionar, em branco, Ctrl+mais, Ctrl+menos, botão direito, cabeçalho, anular, referência, #REF!, fórmula, nome, unida, unidas, tabela, matricial, margem -->

Pode adicionar linhas, colunas ou células vazias no meio dos seus dados, e retirar linhas, colunas ou células. Tudo o que está abaixo move-se para abrir espaço ou para fechar a lacuna, e as fórmulas que apontam para as células que se moveram continuam a apontar para elas.

## Inserir

1. Selecione os números das linhas, as letras das colunas ou as células onde pretende as novas. Para adicionar três linhas, selecione três linhas.
2. Prima **Ctrl e a tecla de mais** (**Ctrl e a tecla de menos** elimina), use **Base > Inserir**, ou clique com o botão direito na seleção e escolha **Inserir**.

Com linhas ou colunas inteiras selecionadas, as novas são inseridas de uma só vez, por cima das linhas ou à esquerda das colunas. Com células selecionadas, uma pequena janela pergunta como devem mover-se as células seguintes:

- **Deslocar células para a direita** ou **Deslocar células para baixo** move apenas as células das colunas (ou linhas) da seleção, e deixa o resto da folha onde está.
- **Linha inteira** ou **Coluna inteira** adiciona linhas ou colunas completas.

## Inserir células cortadas ou copiadas

Para colocar células que cortou ou copiou entre outras células, em vez de as substituir, corte-as ou copie-as primeiro (**Ctrl+X** ou **Ctrl+C**). Depois selecione a célula onde devem ficar e use **Base > Inserir > Inserir Células Recortadas ou Copiadas** (o comando aparece como **Inserir Células Recortadas** ou **Inserir Células Copiadas** quando houver algo para colocar), ou clique com o botão direito na célula e escolha-o. Uma pequena janela pergunta se as células que lá estão devem **deslocar-se para a direita** ou **para baixo** para abrir espaço.

O botão **Inserir** e **Ctrl e a tecla de mais** (também **Ctrl+Shift e a tecla de mais**) fazem o mesmo, mas só quando é claro o que pretende:

- quando as células estão **cortadas** e o corte ainda está à espera (a moldura tracejada aparece) na folha de onde vieram, e
- quando as células estão **copiadas** e não alterou nada desde então (nada de escrita, nenhuma outra edição, nem Anular ou Refazer).

Em todos os outros casos, o botão e as teclas inserem células em branco, como sempre. Depois de alterar algo, a cópia continua disponível para **Colar** e para o comando do menu. **Esc** termina um corte ou uma cópia: a moldura desaparece, e o botão e as teclas voltam a inserir células em branco. Se as células forem cortadas numa folha e premir as teclas noutra, são inseridas células em branco; o comando do menu indica que as células cortadas só podem ser colocadas entre outras na folha onde foram cortadas. Com linhas ou colunas inteiras selecionadas, o comando fica desativado, e Inserir adiciona linhas ou colunas como antes.

- As células cortadas **movem-se**: deixam o sítio antigo, e o que aponta para elas acompanha-as. É o mesmo que manter **Shift** premido enquanto arrasta a margem da seleção, e é tudo ou nada: se alguma parte for recusada, nada é alterado.
- As células copiadas são **colocadas** como cópia, como **Colar** as colocaria (conforme indica **Definir Colagem Predefinida**, e com as fórmulas alteradas para o seu novo lugar), e a cópia continua pronta para ser colocada novamente noutro sítio.
- As células são inseridas uma só vez, na célula superior esquerda do que selecionou, mesmo que tenha selecionado mais células do que as copiadas.
- Se a lista estiver filtrada, as células são colocadas nas linhas visíveis, como uma colagem faria, e o espaço criado inclui as linhas que o filtro oculta pelo meio. Uma linha que ocultou manualmente conta como qualquer outra linha.
- Cada uma destas ações é um passo que pode anular. As células cortadas só podem ser colocadas entre outras na folha de onde vieram; para as mover para outra folha, use **Colar**.
- Uma célula não pode ser colocada dentro de si própria (células cortadas de A3:A4 não podem ir entre A3 e A4), e uma folha protegida recusa a operação. O JeffCrunch indica o motivo e não altera nada.

## Eliminar

Selecione o que pretende retirar e prima **Ctrl e a tecla de menos**, ou use **Base > Eliminar**. Com células selecionadas, a janela pergunta se deve **deslocar células para a esquerda**, **deslocar células para cima**, ou eliminar a **linha inteira** ou a **coluna inteira**. Eliminar é um só passo, e **Anular** repõe tudo o que foi retirado, incluindo as fórmulas.

## O que acompanha

Uma fórmula que aponta para células que se movem continua a apontar para elas nos seus novos lugares. Exemplo: na célula B1 tem **=SOMA(A1:A5)**. Se inserir uma linha acima da linha 3, a fórmula passa a ser **=SOMA(A1:A6)**, porque o intervalo cresceu para incluir a nova linha. Se eliminar a linha 3, passa a ser **=SOMA(A1:A4)**. Uma fórmula que apontava para uma célula eliminada mostra **#REF!**, o que significa que a célula de que precisa já não existe. **Anular** repõe a célula e a fórmula.

Estes elementos também acompanham as células: fórmulas em todas as folhas, nomes (como áreas de impressão e títulos de impressão), células unidas, as células a que se destinam as regras de validação e as formatações condicionais, tabelas, gráficos, imagens, notas, hiperligações e quebras de página.

## O que não é possível fazer

- Não é possível inserir nem eliminar células em parte de uma **fórmula matricial** ou de uma tabela de dados. Mova-as por inteiro ou deixe-as como estão. Também não pode ser eliminada uma célula que uma tabela de dados lê como valor de entrada.
- Uma **tabela dinâmica** move-se com as células à sua volta: linhas, colunas ou células inseridas ou eliminadas acima dela ou à sua esquerda empurram-na, com os filtros acima, e os dados de que é feita acompanham-na também. Uma tabela dinâmica não pode ser alterada por partes, por isso o JeffCrunch recusa e avisa quando uma inserção ou eliminação a atravessaria, lhe retirasse parte, a empurrasse para fora da folha, ou quando células são cortadas dela ou para ela. Use linhas ou colunas ao lado dela, ou escolha primeiro **Mover Tabela Dinâmica…**. Uma tabela dinâmica é alterada com os comandos do separador **Tabela Dinâmica** (atualizar, alterar a origem dos dados, campos e esquema), e não escrevendo nas suas células.
- Uma **tabela** não pode ser cortada a meio: não pode inserir uma coluna dentro dela, nem eliminar a sua linha de cabeçalho ou todas as suas linhas. Insira ou elimine linhas dentro dela, ou altere as células à sua volta.
- Uma **folha protegida** não permite inserir nem eliminar linhas, colunas ou células. Para o fazer, escolha Desproteger Folha no separador Rever.
- As células no fim da folha que contenham algo não podem ser empurradas para fora da margem. Elimine-as primeiro.
- Depois de guardar, **Anular** continua a desfazer o que fez antes, incluindo as linhas e colunas que inseriu (a próxima gravação volta a retirá-las). A única coisa que não pode repor são as linhas, colunas ou células que **eliminou**: o ficheiro guardado perdeu o que estava nelas, por isso **Anular** para no último eliminar que guardou, e a linha no fundo da janela indica-o quando guarda.
- Um passo que desloque ou elimine tantas células que o **Anular** não consiga guardá-lo (mais de cerca de 128 MB) pergunta primeiro, como fazem os programas de folhas de cálculo que as pessoas conhecem: "Isto não pode ser anulado." Se continuar, a operação é feita, e **Anular** não recua sobre ela nem sobre o que a precedeu.
