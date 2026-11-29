# Segurança: até onde pode um ficheiro chegar
<!-- keywords: centro de confiança, segurança, macros, ficheiros ligados, ligações, imagens ligadas, multimédia ligada, internet, transferido, só de leitura, protegido, ligações externas, programas, seguro -->

Um ficheiro pode apontar para outras coisas: ficheiros, páginas Web, vídeos, e até programas. A página **Segurança** é onde decide o que o JeffCrunch faz em relação a isso. Clique em **Ficheiro > Opções** e, em seguida, no separador **Segurança**. Clique em **OK** para manter as alterações ou em **Cancelar** para as descartar.

Estas opções são comuns a todas as aplicações do JeffOffice: se alterar uma numa aplicação, a alteração aplica-se em todas. Uma linha referente a algo que uma aplicação não tem indica **Não se aplica** e aparece a cinzento.

## Macros

As macros são pequenos programas guardados dentro de um ficheiro. O JeffCrunch mantém-nas no ficheiro, pelo que continuam lá quando guarda, e **nunca as executa**. Não existe nenhuma definição que as execute.

## Ficheiros ligados e ligações de livros

Trata-se dos outros ficheiros que um livro de cálculo lê, como os livros de onde obtém números, chamados **ligações**, os ficheiros que as suas consultas leem e os ficheiros a partir dos quais as suas tabelas dinâmicas são criadas. A escolha define o que o JeffCrunch faz quando abre um livro que lê alguns desses ficheiros, e quando utiliza **Atualizar** ou **Atualizar Tudo** nas respetivas consultas e tabelas dinâmicas.

- **Perguntar primeiro** é a opção habitual. Antes de o JeffCrunch ler um desses ficheiros, mostra o caminho completo do ficheiro e pergunta. Clique em **Ler o Ficheiro** apenas se confiar na origem do livro. **Não Ler**, o botão predefinido, não lê nada e deixa o livro como estava. Esta opção pergunta sempre que abre um livro, e depois uma vez por cada ficheiro. Depois de clicar em **Ler o Ficheiro** para um ficheiro, o JeffCrunch não volta a perguntar por esse mesmo ficheiro nessa janela, até fechar a janela.
- **Atualizar sempre** lê um ficheiro sem perguntar apenas se já tiver confirmado que esse livro pode ler esse mesmo ficheiro. Para todos os outros ficheiros, incluindo qualquer ficheiro referido num livro que alguém lhe tenha acabado de enviar, continua a perguntar primeiro, da mesma forma.
- **Nunca atualizar** não lê nada quando um livro é aberto e não mostra qualquer pergunta. Os números que o ficheiro guardou mantêm-se como estão. Quando clicar em **Atualizar** por iniciativa própria, esse clique é um pedido, pelo que o JeffCrunch mostra então a pergunta. Depois de clicar em **Ler o Ficheiro**, não volta a perguntar por esse mesmo ficheiro nessa janela.

## O que fica memorizado

Quando clica em **Ler o Ficheiro** ou em **Ler os Ficheiros**, o JeffCrunch memoriza esse par: este livro e aquele ficheiro, identificados pelo respetivo caminho completo. Só o par fica memorizado. Se o livro for movido ou mudado de nome, editado para ler outro ficheiro, ou se o ficheiro for substituído por um atalho para outro ficheiro, o JeffCrunch volta a perguntar. Um livro que nunca tenha guardado não tem caminho, por isso nada sobre ele fica memorizado depois de o fechar. O JeffCrunch lê exatamente o ficheiro que a caixa mostrou: se esse ficheiro for trocado por um atalho ou por outro local enquanto a caixa estiver aberta, não lê nada e avisa-o de que o ficheiro foi alterado.

Os pares são guardados apenas nas definições do seu próprio computador, nunca num livro, pelo que um livro não consegue acrescentar nenhum par, e quem receber um livro seu não recebe esses pares. As definições guardam uma forma codificada de cada caminho, não o próprio caminho. São guardados até 2000 pares; quando houver mais, é esquecido primeiro o par utilizado há mais tempo.

**Opções > Segurança** mostra quantos pares estão memorizados (**Aprovações memorizadas**). Clique em **Esquecer Tudo** para esquecer todos de uma só vez. Nenhum livro é alterado, e cada um volta a perguntar na próxima vez.

Um livro que indique "nunca" no seu próprio **Pedido ao iniciar** (**Dados > Editar Ligações**) é sempre deixado em paz. Um livro existente noutro computador nunca é lido quando um ficheiro é aberto, seja qual for a sua escolha. Pode continuar a usar **Atualizar Valores** em **Editar Ligações** sempre que quiser.

## Vídeos e sons ligados

Isto não se aplica no JeffCrunch: não tem vídeos nem sons ligados para reproduzir. A linha aparece a cinzento.

## Ficheiros da Internet ou de outros computadores

Um ficheiro que tenha transferido, ou que esteja noutro computador da sua rede, pode não ser seguro. Esta opção define a forma como o JeffCrunch o abre.

- **Abrir primeiro como só de leitura** é a opção habitual. O ficheiro abre para que o possa ler, mas não o pode alterar. Uma barra por baixo do ficheiro indica isso. Clique em **Ativar Edição** na barra para alterar apenas esse ficheiro (até fechar o programa). Quando o guardar no mesmo local depois, a marca de transferência é retirada do ficheiro. Ou utilize **Guardar Como** para criar uma cópia, ou altere esta definição para a opção seguinte.
- **Abrir normalmente** abre todos os ficheiros da mesma forma.

Um ficheiro aberto com **Abrir como Cópia**, **Abrir e Reparar** ou **Abrir Só de Leitura** a partir do ecrã **Ficheiro** abre-se dessa forma, independentemente do que esta opção indique.

## Ligações que iniciam um programa

Uma ligação que iniciaria um programa ou um script (um ficheiro com a extensão .exe, .bat, .sh, e assim por diante) é **sempre recusada**. O JeffCrunch avisa-o e nada é executado. Uma ligação para um ficheiro noutro computador nunca é seguida sem lhe perguntar primeiro. Nenhuma definição altera isto.

## Consulte também

- [Alterar as definições do JeffCrunch](options)
- [Notas e ligações](notes-links)
