# Segurança: até onde um ficheiro pode chegar

<!-- keywords: centro de confiança, segurança, macros, ficheiros ligados, ligações, imagens ligadas, multimédia ligada, internet, transferido, só de leitura, protegido, ligações externas, programas, seguro -->

Um ficheiro pode apontar para outras coisas: ficheiros, páginas Web, vídeos, e até programas. A página **Segurança** é onde decide o que o JeffWrite faz em relação a isso. Clique em **Ficheiro > Opções** e, depois, no separador **Segurança**. Clique em **OK** para manter as alterações ou em **Cancelar** para as descartar.

Estas opções pertencem a todas as aplicações do JeffOffice: se alterar uma numa aplicação, ela muda em todas. Uma linha para algo que uma aplicação não tem indica **Não se aplica** e aparece a cinzento.

## Macros

As macros são pequenos programas guardados dentro de um ficheiro. O JeffWrite mantém-nas no ficheiro, por isso continuam lá quando guarda, e **nunca as executa**. Não existe nenhuma definição que as execute.

## Ficheiros ligados e ligações a livros

Isto não se aplica no JeffWrite: este programa não tem ficheiros ligados para atualizar. A linha aparece a cinzento.

## Multimédia ligada

Isto não se aplica no JeffWrite: este programa não tem filmes ou sons ligados para reproduzir. A linha aparece a cinzento.

## Ficheiros da Internet ou de outros computadores

Um ficheiro que transferiu, ou que está noutro computador da sua rede, pode não ser seguro. Esta opção indica como o JeffWrite o abre.

- **Abrir primeiro como só de leitura** é a escolha habitual. O ficheiro abre para que o possa ler, mas não o pode alterar. Uma barra por baixo do ficheiro indica isso. Clique em **Ativar Edição** na barra para alterar apenas esse ficheiro (até fechar o programa). Quando o guardar no próprio local, a marca de transferência é retirada do ficheiro. Em alternativa, use **Guardar Como** para criar uma cópia, ou altere esta definição para a opção seguinte. Um ficheiro de texto simples (um ficheiro **.txt** com texto dentro) é a exceção: abre pronto a ser alterado, porque nada nele pode chegar para fora do ficheiro. Um documento que apenas tenha esse nome continua a ser aberto para leitura.
- **Abrir normalmente** abre todos os ficheiros da mesma forma.

Um ficheiro que abra com **Abrir como Cópia**, **Abrir e Reparar** ou **Abrir Só para Leitura** a partir do ecrã **Ficheiro** abre dessa forma, independentemente desta definição.

## Ligações que iniciam um programa

Uma ligação que iniciaria um programa ou um script (um ficheiro com a extensão .exe, .bat, .sh, e similares) é **sempre recusada**. O JeffWrite avisa-o e nada é executado. Uma ligação para um ficheiro noutro computador nunca é seguida sem que lhe seja pedido primeiro. Nenhuma definição altera isto.

## Consulte também

- [Alterar as definições do JeffWrite](options)
- [Ligações](links)
