# Salvar e abrir publicações
<!-- keywords: abrir, salvar, salvar como, salvar uma cópia, fechar, arquivos recentes, fixar, tipos de arquivo, jpub, renomear, backup, cópia de segurança, propriedades, informações, marcar como final, inspecionar, histórico de versões, novo nome, copiar, Ctrl+S, somente leitura, abrir como cópia, nova janela, meus modelos, salvar como modelo, reparar, abrir e reparar, danificado, verificar compatibilidade, salvar mesmo assim, não perguntar novamente -->

O JeffPub salva o seu trabalho em arquivos .jpub. Ele também abre e salva arquivos .pub. Consulte [Trabalhar com arquivos .pub](pub-files).

## Salvar

Pressione Ctrl+S, clique no botão **Salvar** na barra de ferramentas de acesso rápido ou clique em **Arquivo > Salvar**. Na primeira vez, o JeffPub pede um nome e um local. Depois disso, Salvar substitui o arquivo pelo seu trabalho mais recente.

Um asterisco (*) depois do nome na barra de título significa que há alterações que você ainda não salvou. Salve com frequência. Se o JeffPub fechar inesperadamente, consulte [Recuperar trabalho não salvo](recover).

Para manter a última cópia salva de um arquivo, ative **Sempre criar cópia de backup**. Toda vez que você salvar, o JeffPub copia primeiro o arquivo antigo para outro com o nome "Backup de" seguido do nome original, na mesma pasta. Se a cópia não puder ser feita, o programa pergunta se deve salvar sem ela. A resposta padrão é Não, a menos que você diga Sim, e o arquivo continua como estava. Você encontra esta opção em **Arquivo > Opções**, na guia **Geral**. Todos os aplicativos do JeffOffice têm essa opção.

## Salvar com um novo nome

Clique em **Arquivo > Salvar como** ou pressione F12. Digite um nome, escolha **Salvar como tipo** e clique em **Salvar**. As opções são:

- **Publicação JeffPub (*.jpub)** é a escolha normal.
- **Arquivos de publicação .pub (*.pub)** cria um arquivo .pub.
- **PDF (*.pdf)** cria um PDF e deixa a sua publicação como estava.
- **Modelo do JeffPub (*.jpub)** adiciona a publicação a **Meus Modelos**.

Um modelo de **Meus Modelos** abre como uma nova publicação que ainda não tem arquivo. **Salvar** pede um nome, para que o modelo continue como estava. Para alterar um modelo, abra-o, faça as mudanças, clique em **Arquivo > Salvar como**, escolha **Modelo do JeffPub (*.jpub)** e digite o próprio nome do modelo; o JeffPub pede confirmação antes de substituí-lo.

Depois de salvar como .jpub ou .pub, a barra de título mostra o novo nome, e você continua trabalhando no novo arquivo.

## Salvar uma cópia

Clique em **Arquivo > Salvar uma Cópia** e escolha um nome. O JeffPub grava a publicação nesse arquivo, e você continua trabalhando no que já tinha aberto. O nome e as alterações não salvas dele permanecem como estavam.

## Abrir

1. Pressione Ctrl+O ou clique em **Arquivo > Abrir**.
2. Clique em **Procurar** para escolher um arquivo. Ou clique em um nome em **Fixados** ou em **Publicações Recentes**.

Você também pode arrastar um arquivo .jpub ou .pub para a página. Se a publicação atual tiver alterações não salvas, o JeffPub pergunta sobre elas antes.

Clique com o botão direito em um nome da lista para **Fixar na lista** (ele fica no topo) ou **Remover da lista**. Um nome em cinza significa que o JeffPub não encontra mais esse arquivo. Para alterar quantos nomes recentes aparecem, consulte [Alterar as configurações do JeffPub](options).

## Outras formas de abrir um arquivo

Na página **Abrir**, clique em **Mais Formas de Abrir**. Você também pode clicar com o botão direito em um nome da lista de recentes.

- **Abrir como Somente Leitura** abre a publicação apenas para leitura. Você pode consultar e rolar a página, mas não pode alterar nada. A barra de título diz "Somente Leitura". Se você pressionar **Salvar**, o JeffPub pede um novo nome, de modo que o arquivo aberto não é alterado.
- **A barra no topo de um arquivo aberto apenas para leitura** informa o motivo, em uma frase, e o que fazer em seguida. Ela começa com **Somente Leitura** e tem um botão **Salvar uma Cópia**. A frase é uma destas:
  - "Você abriu este arquivo com Abrir como Somente Leitura. Para fazer alterações, use Salvar uma Cópia."
  - "Este arquivo veio da internet ou de outro computador. Se você confia nele, escolha Habilitar Edição." A barra também tem um botão **Habilitar Edição**.
  - "O autor marcou este arquivo como final. Para fazer alterações, vá em Arquivo, Informações e escolha Marcar como Final."
  - "Este arquivo está configurado para sempre abrir somente para leitura. Para fazer alterações, vá em Arquivo, Informações e escolha Sempre Abre como Somente Leitura."
  - "Este arquivo não pode ser alterado aqui. Para fazer alterações, use Salvar uma Cópia."
- **Abrir como Cópia** abre a publicação sem arquivo próprio. **Salvar** pergunta onde guardá-la.
- **Abrir em Nova Janela** abre o arquivo em uma janela própria.
- **Abrir e Reparar** serve para um arquivo .jpub danificado, por exemplo um que foi cortado ao ser copiado. O JeffPub lê todas as partes do arquivo que consegue e deixa de fora as que não consegue ler. A publicação abre como uma cópia chamada "Reparado" seguido do nome, e uma mensagem informa o que ficou de fora. O arquivo danificado não é alterado.

## Fechar

Clique em **Arquivo > Fechar** ou pressione Ctrl+F4. O JeffPub pergunta se deve salvar as alterações e, em seguida, exibe uma página em branco.

## Informações: propriedades, Marcar como Final, Inspecionar e versões

**Arquivo > Informações** mostra onde está o arquivo, com **Mostrar na Pasta** e **Copiar Caminho**. Também mostra dados sobre a sua publicação: páginas, tamanho da página, imagens, palavras e datas. Digite nas caixas para definir **Título**, **Autor**, **Assunto**, **Palavras-chave**, **Categorias**, **Comentários**, **Empresa** e **Gerente**, e clique em **Propriedades Personalizadas** para criar propriedades próprias. A alteração é salva com a publicação, e **Ctrl+Z** a desfaz. A página também abre suas informações comerciais, as **Configurações de Impressão Comercial** (consulte [Arquivos PDF e gráficas](pdf)) e o [Verificador de Design](design-checker).

- **Verificar Compatibilidade** lista o que um arquivo .pub não consegue manter da sua publicação, sem salvar nada: objetos ocultos, alguns estilos de lista e tudo o mais que o gravador de .pub deixa de fora. Ao salvar como arquivo .pub, o JeffPub mostra a mesma lista **antes** de gravar qualquer coisa. Escolha **Salvar mesmo assim**, **Salvar como .jpub** (o arquivo .jpub é criado ao lado, e nada se perde) ou **Cancelar**. Marque **Não perguntar novamente para este arquivo** e o JeffPub deixa de perguntar sobre esse arquivo até você fechar o programa.
- **Sempre Abre como Somente Leitura** faz a publicação abrir apenas para leitura todas as vezes. A escolha é salva com um arquivo .jpub, e a barra de status informa isso quando alguém o abre. Para editar, escolha **Sempre Abre como Somente Leitura** na mesma página. É um lembrete, e não um bloqueio. Um arquivo .pub não consegue guardar essa opção (o gravador de .pub não mantém propriedades desse tipo, e o JeffPub não lê uma opção assim em arquivos .pub), por isso salve primeiro como arquivo .jpub. Verificar Compatibilidade lista essa opção para um arquivo .pub.
- **Marcar como Final** salva a publicação e depois a mantém apenas para leitura. Quando alguém a abre, a barra de título informa que ela é somente leitura, e uma nota informa que foi marcada como final. Não é um bloqueio: escolha **Marcada como Final** novamente para editar. Um arquivo .pub não consegue guardar essa marca, por isso salve primeiro como arquivo .jpub.
- **Inspecionar Publicação** lista o que o arquivo contém e que você talvez não queira compartilhar, e o remove: os comentários e os nomes das pessoas que os escreveram, o autor e outros nomes nas propriedades, as informações comerciais, a lista de mala direta e os objetos guardados na área de rascunho ao lado das páginas.
- **Remover informações pessoais deste arquivo ao salvar**, abaixo dos cartões, retira o autor, a pessoa que salvou o arquivo por último, a empresa e o gerente do arquivo a cada vez que você salvar, em um arquivo .jpub ou .pub. É a mesma caixa das **Opções**, e a mesma em todos os aplicativos do JeffOffice.
- **Histórico de Versões** mantém cópias nomeadas da publicação no seu computador. Salve a publicação primeiro. Clique em **Manter uma Versão…** e, depois, escolha uma versão para **Abrir uma Cópia**, **Voltar a Esta Versão** (a publicação como está agora é guardada primeiro como versão) ou **Excluir**.

Um arquivo .jpub não tem campo para senha, por isso o JeffPub não tem cartão de senha. O JeffPub ainda não tem verificação de acessibilidade, então a página não tem um cartão para ela.

## Se o Windows não deixar o JeffPub salvar

A Segurança do Windows pode bloquear programas de salvar em pastas como Documentos. Nesse caso, o JeffPub mostra uma mensagem com os passos para permitir. Ou salve em outra pasta.

## Veja também

- [Recuperar trabalho não salvo](recover)
- [Trabalhar com arquivos .pub](pub-files)
- [Criar uma nova publicação](create)
- [Alterar as configurações do JeffPub](options)
