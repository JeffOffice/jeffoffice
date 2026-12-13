# Segurança: o que um arquivo pode acessar
<!-- keywords: central de confiança, segurança, macros, arquivos vinculados, links, imagens vinculadas, mídia vinculada, internet, baixado, somente leitura, protegido, links externos, programas, seguro -->

Um arquivo pode apontar para outras coisas: arquivos, páginas da web, vídeos e até programas. A página **Segurança** é onde você decide o que o JeffWrite faz com isso. Clique em **Arquivo > Opções** e, em seguida, na guia **Segurança**. Clique em **OK** para manter as alterações ou em **Cancelar** para descartá-las.

Estas opções valem para todos os aplicativos do JeffOffice: se você alterar uma delas em um aplicativo, ela será alterada em todos. Uma linha para algo que o aplicativo não possui diz **Não se aplica** e fica desativada (em cinza).

## Macros

Macros são pequenos programas guardados dentro de um arquivo. O JeffWrite os mantém no arquivo, para que continuem lá quando você salvar, e **nunca os executa**. Não existe nenhuma configuração que os execute.

## Arquivos vinculados e links de pastas de trabalho

Não se aplica ao JeffWrite, pois ele não tem arquivos vinculados para atualizar. A linha fica desativada (em cinza).

## Filmes e sons vinculados

Não se aplica ao JeffWrite, pois ele não tem filmes nem sons vinculados para reproduzir. A linha fica desativada (em cinza).

## Arquivos da internet ou de outros computadores

Um arquivo que você baixou, ou que está em outro computador da sua rede, pode não ser seguro. Esta opção define como o JeffWrite o abre.

- **Abrir primeiro como somente leitura** é a escolha usual. O arquivo abre para que você possa lê-lo, mas não pode alterá-lo. Uma barra abaixo do arquivo informa isso. Clique em **Habilitar Edição** na barra para alterar apenas esse arquivo (até você fechar o programa). Quando você salvar o arquivo no mesmo lugar depois, a marca de download é removida. Ou use **Salvar Como** para criar uma cópia, ou altere esta configuração para a próxima opção. Um arquivo de texto simples (um arquivo **.txt** que contém texto) é a exceção: ele abre pronto para edição, porque nada nele pode acessar algo fora do arquivo. Um documento que apenas tenha esse nome ainda é aberto para leitura.
- **Abrir normalmente** abre todos os arquivos da mesma forma.

Um arquivo aberto com **Abrir como Cópia**, **Abrir e Reparar** ou **Abrir como Somente Leitura** a partir da tela **Arquivo** é aberto desse modo, independentemente desta configuração.

## Links que iniciam um programa

Um link que iniciaria um programa ou um script (um arquivo com extensão .exe, .bat, .sh e similares) é **sempre recusado**. O JeffWrite avisa você, e nada é executado. Um link para um arquivo em outro computador nunca é seguido sem que você seja consultado antes. Nenhuma configuração altera isso.

## Veja também

- [Alterar as configurações do JeffWrite](options)
- [Links](links)
