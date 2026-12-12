# Segurança: o que um arquivo pode acessar
<!-- keywords: central de confiabilidade, segurança, macros, arquivos vinculados, vínculos, imagens vinculadas, mídia vinculada, internet, baixado, somente leitura, protegido, links externos, programas, seguro -->

Um arquivo pode apontar para outras coisas: arquivos, páginas da web, vídeos e até programas. A página **Segurança** é onde você decide o que o JeffCrunch faz com isso. Clique em **Arquivo > Opções** e, em seguida, na guia **Segurança**. Clique em **OK** para manter suas alterações ou em **Cancelar** para descartá-las.

Essas escolhas valem para todos os aplicativos do JeffOffice: se você alterar uma em um aplicativo, ela muda em todos. Uma linha para algo que um aplicativo não possui diz **Isto não se aplica** e aparece esmaecida.

## Macros

Macros são pequenos programas guardados dentro de um arquivo. O JeffCrunch as mantém no arquivo, para que continuem ali quando você salvar, e **nunca as executa**. Não existe nenhuma configuração que as execute.

## Arquivos vinculados e vínculos de pastas de trabalho

Isto se refere aos outros arquivos que uma pasta de trabalho lê, como as pastas de trabalho de onde ela obtém números, chamadas **vínculos**, os arquivos que suas consultas leem e os arquivos a partir dos quais suas tabelas dinâmicas são criadas. A escolha define o que o JeffCrunch faz ao abrir uma pasta de trabalho que lê alguns desses arquivos e quando você usa **Atualizar** ou **Atualizar Tudo** em suas consultas e tabelas dinâmicas.

- **Perguntar antes** é a opção habitual. Antes que o JeffCrunch leia um desses arquivos, ele mostra o caminho completo do arquivo e pergunta. Clique em **Ler o Arquivo** somente se você confiar na origem da pasta de trabalho. **Não Ler**, o botão padrão, não lê nada e deixa a pasta de trabalho como estava. Esta opção pergunta toda vez que você abre uma pasta de trabalho e, depois, uma vez para cada arquivo. Depois que você clicar em **Ler o Arquivo** para um arquivo, o JeffCrunch não perguntará de novo sobre esse mesmo arquivo nesta janela, até que você feche a janela.
- **Atualizar** lê um arquivo sem perguntar somente se você já tiver autorizado essa mesma pasta de trabalho a ler esse mesmo arquivo. Para qualquer outro arquivo, inclusive um arquivo mencionado em uma pasta de trabalho que alguém acabou de enviar para você, ele continua perguntando antes, da mesma forma.
- **Nunca atualizar** não lê nada quando uma pasta de trabalho é aberta e não mostra nenhuma pergunta. Os números que o arquivo armazenou permanecem como estão. Quando você clicar em **Atualizar** por conta própria, isso é um pedido, e então o JeffCrunch mostra a pergunta. Depois que você clicar em **Ler o Arquivo**, ele não perguntará de novo sobre esse mesmo arquivo nesta janela.

## O que fica lembrado

Quando você clica em **Ler o Arquivo** ou **Ler os Arquivos**, o JeffCrunch lembra desse par: esta pasta de trabalho e aquele arquivo, cada um pelo seu caminho completo. Somente o par é lembrado. Se a pasta de trabalho for movida ou renomeada, editada para ler outro arquivo, ou se o arquivo for substituído por um atalho para outro arquivo, o JeffCrunch perguntará novamente. Uma pasta de trabalho que você nunca salvou não tem caminho, então nada sobre ela é lembrado depois que você a fecha. Se o arquivo que a caixa mostrou for trocado por um atalho ou por outro local enquanto a caixa estiver aberta, o JeffCrunch lê exatamente o arquivo exibido: se ele mudou, não lê nada e informa que o arquivo foi alterado.

Os pares são guardados somente nas suas próprias configurações neste computador, nunca em uma pasta de trabalho, então uma pasta de trabalho não consegue acrescentar um par, e ninguém que receba uma pasta de trabalho de você recebe esses pares. As configurações guardam uma forma embaralhada de cada caminho, não o caminho em si. São mantidos até 2.000 pares; quando houver mais, o par usado há mais tempo é esquecido primeiro.

**Opções > Segurança** mostra quantos pares estão lembrados (**Aprovações lembradas**). Clique em **Esquecer Tudo** para esquecê-los todos de uma vez. Nenhuma pasta de trabalho é alterada, e cada uma perguntará de novo na próxima vez.

Uma pasta de trabalho que diz "nunca" em seu próprio **Aviso de inicialização** (**Dados > Editar Vínculos**) é sempre deixada em paz. Uma pasta de trabalho de outro computador nunca é lida quando um arquivo é aberto, seja qual for a sua escolha. Você ainda pode usar **Atualizar Valores** em **Editar Vínculos** por conta própria, a qualquer momento. Uma pasta de trabalho aberta a partir de uma cópia que o JeffCrunch guardou após uma falha é tratada da mesma forma: não pergunta sobre arquivo algum e não lê nenhum ao ser aberta.

## Vídeos e sons vinculados

Isto não se aplica ao JeffCrunch: ele não tem vídeos nem sons vinculados para reproduzir. A linha aparece esmaecida.

## Arquivos da internet ou de outros computadores

Um arquivo que você baixou, ou que está em outro computador da sua rede, pode não ser seguro. Esta opção define como o JeffCrunch o abre.

- **Abrir primeiro como somente leitura** é a opção habitual. O arquivo abre para que você possa lê-lo, mas não pode alterá-lo. Uma barra sob o arquivo informa isso. Clique em **Habilitar Edição** na barra para alterar somente esse arquivo (até você fechar o programa). Quando você salvá-lo no mesmo lugar depois, a marca de download é removida do arquivo. Ou use **Salvar Como** para criar uma cópia, ou mude esta configuração para a próxima opção.
- **Abrir normalmente** abre todos os arquivos da mesma forma.

Um arquivo que você abrir com **Abrir como Cópia**, **Abrir e Reparar** ou **Abrir como Somente Leitura** na tela **Arquivo** é aberto dessa maneira, seja qual for o valor desta configuração.

## Vínculos que iniciam um programa

Um vínculo que iniciaria um programa ou um script (um arquivo com extensão .exe, .bat, .sh e similares) é **sempre recusado**. O JeffCrunch informa isso, e nada é executado. Um vínculo para um arquivo em outro computador nunca é seguido sem antes perguntar a você. Nenhuma configuração altera isso.

## Relacionados

- [Alterar as configurações do JeffCrunch](options)
- [Notas e links](notes-links)
