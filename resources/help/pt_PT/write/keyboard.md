# Usar o JeffWrite com o teclado
<!-- keywords: teclado, atalhos, teclas, teclas de atalho, sugestões de teclas, ctrl, alt, navegar, mover, selecionar, cursor, personalizar teclado, alterar teclas de atalho, reatribuir teclas, repor teclas, tecla para um estilo, tecla para um símbolo -->

Pode fazer tudo no JeffWrite com o teclado. Esta página indica as teclas.

## Mover e selecionar

- **Teclas de seta** movem o cursor. O **cursor** é a linha intermitente que indica onde a escrita vai aparecer.
- **Ctrl+Seta para a esquerda** e **Ctrl+Seta para a direita** movem uma palavra.
- **Home** e **End** movem para o início e o fim de uma linha. **Ctrl+Home** e **Ctrl+End** movem para o início e o fim do documento.
- **Page Up** e **Page Down** movem uma janela de texto de cada vez.
- Mantenha **Shift** premido com qualquer uma destas teclas para selecionar texto enquanto se move.
- **Ctrl+A** seleciona tudo.
- **F8** ativa o **modo de extensão**, e a barra de estado mostra "Extend Selection". A partir daí, as teclas de seta, **Home**, **End**, **Page Up**, **Page Down** e um clique do rato selecionam texto à medida que avança, sem ser preciso manter Shift premido. Prima **F8** de novo para selecionar a palavra onde o modo começou. Prima outra vez para a frase, mais uma vez para o parágrafo, e novamente para o documento inteiro. **Shift+F8** recua um passo. **Esc** desativa o modo de extensão e mantém a seleção. Escrever, **Cortar** ou uma formatação como **Negrito** também desativam o modo, e a ação é aplicada à seleção.

## Escrever e apagar

- **Enter** inicia um novo parágrafo. **Shift+Enter** inicia uma nova linha no mesmo parágrafo.
- **Ctrl+Enter** inicia uma nova página.
- **Esc** fecha um cabeçalho ou rodapé que esteja a editar, e sai de uma nota de rodapé que esteja a editar, voltando ao texto.
- **Tab** insere um tabulador. Numa lista, passa o item para um nível mais abaixo. **Shift+Tab** passa-o para um nível mais acima.
- **Backspace** e **Delete** apagam texto. Mantenha **Ctrl** premido para apagar uma palavra.
- **Ctrl+F3** recorta o texto selecionado para a Área de Transferência Temporária, um suporte que reúne vários recortes, um a seguir ao outro. **Ctrl+Shift+F3** cola tudo o que está na Área de Transferência Temporária, pela ordem em que foi recortado, de uma só vez, e esvazia-a. A Área de Transferência Temporária mantém os recortes, com a respetiva formatação, até os colar ou fechar o JeffWrite.

## Chegar ao friso

Prima **Alt** para mostrar uma letra em cada separador. Prima a letra para abrir o separador e, depois, as letras que aparecem para chegar a um botão. Prima **Esc** para recuar. **F6** move o teclado entre o friso e a página.

## Escolher as suas próprias teclas de atalho

Pode alterar as teclas de qualquer comando, ou atribuir uma tecla a um comando que não tenha nenhuma. Clique em **Ficheiro > Opções** e, depois, no separador **Personalizar**.

1. Escreva na caixa **Pesquisar** para encontrar um comando pelo nome ou pelas teclas. A lista está agrupada pelos separadores do friso, e cada comando mostra as suas teclas. Os comandos que não estão no friso aparecem em **Outros**.
2. Clique no comando. As respetivas teclas aparecem em **Teclas para este comando**.
3. Clique na caixa **Premir as novas teclas** e prima as teclas que pretende, como **Ctrl+Shift+B**. Depois, clique em **Atribuir**. Um comando pode ter até quatro teclas.
4. Para remover uma tecla, selecione-a na lista e clique em **Remover**.

Se outro comando já usar as teclas que premiu, o JeffWrite indica qual. Clique em **Reatribuir** para dar as teclas a este comando, e o outro comando deixa de as ter. Nada muda até clicar em **OK**. Depois, todas as janelas abertas do JeffWrite usam as suas teclas, e também todas as janelas que abrir mais tarde. As sugestões, os menus e a tabela de atalhos abaixo mostram as suas teclas.

**Repor uma** repõe as teclas habituais do comando escolhido. **Repor tudo** repõe as teclas habituais de todos os comandos. O JeffWrite guarda apenas os comandos cujas teclas alterou, para que um comando que nunca alterou receba as teclas melhores que uma versão posterior lhe atribua.

### Teclas para estilos e símbolos

Pode atribuir uma tecla a um estilo, para que, ao premi-la, o estilo seja aplicado ao parágrafo ou aos carateres selecionados, e a um símbolo, para que, ao premi-la, o símbolo seja escrito. Abaixo da lista, na página **Teclado**, existem três botões.

- **Adicionar Estilo** lista os estilos do seu documento e os estilos incorporados. Escolha um, e ele é acrescentado ao grupo **Estilos**.
- **Adicionar Símbolo** abre a caixa de diálogo **Símbolo**. Escolha um símbolo, clique em **Inserir** e, depois, em **Fechar**. O símbolo é acrescentado ao grupo **Símbolos**, com o tipo de letra escolhido na caixa de diálogo, caso não seja o texto normal.
- **Adicionar Símbolo por Código** serve para um símbolo que a caixa de diálogo não mostra. Escreva o respetivo código Unicode em hexadecimal, como **1F600**.

Depois, clique na nova entrada e atribua-lhe as teclas como faria com qualquer comando. Estas entradas ficam nos seus próprios grupos, no fim da lista. A tecla de um estilo ou de um símbolo segue as mesmas regras de qualquer outra tecla: pode ser reatribuída, removida e reposta com **Reparar uma** e **Repor tudo**.

Uma tecla de estilo encontra o estilo pelo nome sempre que a prime, e não importa se o nome está em maiúsculas. Se o documento não tiver nenhum estilo com esse nome, mas for um dos estilos incorporados, o estilo é acrescentado ao documento, tal como acontece quando o clica no painel Estilos. Se não existir tal estilo, o JeffWrite indica-o na barra de estado e não altera nada. Se mudar o nome de um estilo, uma tecla que lhe tenha atribuído pelo nome antigo deixa de funcionar, e a página **Teclado** mostra "(no such style)" depois do nome. Adicione o estilo de novo com o novo nome e atribua-lhe a tecla. As teclas para blocos modulares ainda não estão disponíveis.

Algumas teclas não podem ser atribuídas a um comando, porque o sistema ou a escrita precisam delas. O JeffWrite indica **reservada** quando prime uma dessas teclas. As teclas reservadas são **Ctrl+C**, **Ctrl+X**, **Ctrl+V**, **Ctrl+Z**, **Ctrl+A**, **Tab**, **Shift+Tab**, **Enter**, **Esc**, **Backspace**, **Delete**, **Alt+F4**, as teclas de seta, **Home**, **End**, **Page Up**, **Page Down** e **Espaço**, **F1**, **F6**, **Shift+F6**, **Ctrl+Y**, **Ctrl+Shift+Z**, **Ctrl** com uma tecla de seta, **Home**, **End**, **Backspace** ou **Delete** (com ou sem **Shift**, quando faça sentido numa caixa de texto), e uma tecla de letra, algarismo ou símbolo, premida sozinha ou com **Shift**. Uma tecla que outra parte da janela já utilize também fica reservada. **Guardar**, **Anular** e **Refazer** mantêm sempre pelo menos uma tecla. No Mac, **Ctrl** aqui significa a tecla **Command**.

## Todos os atalhos

<!-- shortcuts -->

## Relacionados

- [Bem-vindo ao JeffWrite](start)
- [Abrir, guardar, imprimir e exportar](open-save)
