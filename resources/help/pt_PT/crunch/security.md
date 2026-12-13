# Segurança: até onde um ficheiro pode aceder

<!-- keywords: centro de confiança, segurança, macros, ficheiros ligados, ligações, imagens ligadas, multimédia ligada, internet, transferido, só de leitura, protegido, ligações externas, programas, seguro -->

Um ficheiro pode apontar para outras coisas: ficheiros, páginas Web, vídeos, até programas. A página **Segurança** é onde decide o que o JeffCrunch faz em relação a isso. Clique em **Ficheiro > Opções** e, depois, no separador **Segurança**. Clique em **OK** para manter as alterações, ou em **Cancelar** para as descartar.

Estas opções aplicam-se a todas as aplicações do JeffOffice: se alterar uma numa aplicação, a alteração passa a valer em todas. Uma linha referente a algo que uma aplicação não faz indica **Não se aplica** e aparece a cinzento.

## Macros

As macros são pequenos programas guardados dentro de um ficheiro. O JeffCrunch mantém-nas no ficheiro, por isso continuam lá quando guarda, e nunca as executa. Não existe nenhuma definição que as execute.

## Ficheiros ligados e ligações a livros

Trata-se dos outros ficheiros que um livro lê, como os livros de onde obtém números, chamados **ligações**, os ficheiros que as suas consultas leem e os ficheiros em que as suas tabelas dinâmicas se baseiam. A opção define o que o JeffCrunch faz quando abre um livro que lê alguns desses ficheiros, e quando utiliza **Atualizar** ou **Atualizar Tudo** nas suas consultas e tabelas dinâmicas.

- **Perguntar primeiro** é a escolha habitual. Antes de o JeffCrunch ler um desses ficheiros, mostra o caminho completo do ficheiro e pergunta. Clique em **Ler o Ficheiro** apenas se confiar na origem do livro. **Não Ler**, o botão predefinido, não lê nada e deixa o livro como estava. Esta opção pergunta sempre que abre um livro e, depois, uma vez por cada ficheiro. Depois de clicar em Ler o Ficheiro para um ficheiro, o JeffCrunch não volta a perguntar por esse mesmo ficheiro nessa janela, até fechar a janela.
- **Atualizar** lê um ficheiro sem perguntar apenas se já tiver dito sim a esse mesmo livro a ler esse mesmo ficheiro. Para todos os outros ficheiros, incluindo qualquer ficheiro mencionado num livro que alguém lhe tenha acabado de enviar, continua a perguntar primeiro, da mesma forma.
- **Nunca atualizar** não lê nada quando um livro é aberto, e não mostra nenhuma pergunta. Os valores que o ficheiro guardou mantêm-se como estão. Quando clica em **Atualizar** por iniciativa própria, isso é um pedido, por isso o JeffCrunch mostra a pergunta nesse momento. Depois de clicar em Ler o Ficheiro, não volta a perguntar por esse mesmo ficheiro nessa janela.

## O que fica memorizado

Quando clica em **Ler o Ficheiro** ou em **Ler os Ficheiros**, o JeffCrunch memoriza esse par: este livro e aquele ficheiro, cada um pelo respetivo caminho completo. Só o par é memorizado. Se o livro for movido ou mudado de nome, editado para ler outro ficheiro, ou se o ficheiro for substituído por um atalho para outro ficheiro, o JeffCrunch volta a perguntar. Um livro que nunca tenha guardado não tem caminho, por isso nada sobre ele é memorizado depois de o fechar. O JeffCrunch lê exatamente o ficheiro que a caixa mostrou: se esse ficheiro for trocado por um atalho ou por outro local enquanto a caixa estiver aberta, não lê nada e informa-o de que o ficheiro foi alterado.

Os pares ficam guardados apenas nas suas próprias definições neste computador, nunca num livro, por isso um livro não pode acrescentar nenhum, e quem receber um livro seu não recebe nenhum. As definições guardam uma forma codificada de cada caminho, não o próprio caminho. São guardados até 2.000 pares; quando há mais, esquece-se primeiro o par usado há mais tempo.

Em **Opções > Segurança** pode ver quantos pares estão memorizados (**Aprovações memorizadas**). Clique em **Esquecer Tudo** para os esquecer todos de uma só vez. Nenhum livro é alterado, e cada um volta a perguntar na próxima vez.

Um livro que diga "nunca" no seu próprio **Pedido ao iniciar** (**Dados > Editar Ligações**) é sempre deixado em paz. Um livro de outro computador nunca é lido quando um ficheiro é aberto, seja qual for a sua escolha. Pode, ainda assim, usar **Atualizar Valores** em **Editar Ligações** sempre que quiser. Um livro aberto a partir de uma cópia que o JeffCrunch guardou após uma falha é tratado da mesma forma: não pergunta por nenhum ficheiro e não lê nenhum quando é aberto.

## Ligações a ficheiros multimédia

Isto não se aplica no JeffCrunch: este não tem filmes nem sons ligados para reproduzir. A linha aparece a cinzento.

## Ficheiros da Internet ou de outros computadores

Um ficheiro que tenha transferido, ou que esteja noutro computador da sua rede, pode não ser seguro. Esta opção define como o JeffCrunch o abre.

- **Abrir primeiro como só de leitura** é a escolha habitual. O ficheiro abre para que o possa ler, mas não o pode alterar. Uma barra por baixo do ficheiro indica-o. Clique em **Ativar Edição** na barra para alterar esse ficheiro (até fechar o programa). Quando o guardar no mesmo sítio, a marca de transferência é retirada do ficheiro. Ou utilize **Guardar Como** para criar uma cópia, ou mude esta definição para a escolha seguinte. Um ficheiro de texto simples (um ficheiro **.csv**, **.tsv** ou **.txt** que contenha texto) é a exceção: abre pronto a ser alterado, porque nada nele pode aceder ao exterior do ficheiro. As suas células continuam a ser texto, a menos que marque **Ler fórmulas** ao abrir; com essa opção marcada, uma fórmula pode criar uma ligação que só se abre quando clica nela, por isso o ficheiro abre apenas para leitura. Um livro que tenha apenas esse nome, e qualquer ficheiro que não seja lido como texto, continua a ser aberto apenas para leitura.
- **Abrir normalmente** abre todos os ficheiros da mesma forma.

Um ficheiro que abra com **Abrir como Cópia**, **Abrir e Reparar** ou **Abrir Só para Leitura** a partir do ecrã **Ficheiro** abre dessa forma, seja qual for a definição.

## Ligações que iniciam um programa

Uma ligação que iniciaria um programa ou um script (um ficheiro com a extensão .exe, .bat, .sh, e outras) é **sempre recusada**. O JeffCrunch informa-o e nada é executado. Uma ligação a um ficheiro de outro computador nunca é seguida sem que lhe seja pedida confirmação prévia. Nenhuma definição altera isto.

## Consulte também

- [Alterar as definições do JeffCrunch](options)
- [Notas e ligações](notes-links)
