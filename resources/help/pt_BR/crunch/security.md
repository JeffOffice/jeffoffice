# Segurança: o que um arquivo pode acessar
<!-- keywords: central de confiança, segurança, macros, arquivos vinculados, vínculos, imagens vinculadas, mídia vinculada, internet, baixado, somente leitura, protegido, links externos, programas, seguro, confiança, aprovações, vínculos de dados, bloqueio -->

Um arquivo pode apontar para outras coisas: arquivos, páginas da web, vídeos e até programas. A página **Segurança** é onde você decide o que o JeffCrunch faz em relação a isso. Clique em **Arquivo > Opções** e depois na guia **Segurança**. Clique em **OK** para manter as alterações ou em **Cancelar** para descartá-las.

Essas escolhas valem para todos os aplicativos do JeffOffice: se você alterar uma delas em um aplicativo, ela muda em todos. Uma linha referente a algo que um aplicativo não possui diz **Não se aplica** e fica acinzentada.

## Macros

Macros são pequenos programas guardados dentro de um arquivo. O JeffCrunch os mantém no arquivo, então eles continuam ali quando você salva, e ele **nunca os executa**. Não existe nenhuma configuração que os execute.

## Arquivos vinculados e vínculos de pastas de trabalho

Isto se refere a outros arquivos que uma pasta de trabalho lê, como as pastas de trabalho de onde ela obtém números, chamadas **vínculos**, os arquivos que suas consultas leem e os arquivos a partir dos quais suas tabelas dinâmicas são criadas. A escolha define o que o JeffCrunch faz quando abre uma pasta de trabalho que lê alguns desses arquivos e quando você usa **Atualizar** ou **Atualizar Tudo** em suas consultas e tabelas dinâmicas.

- **Perguntar antes** é a opção usual. Antes que o JeffCrunch leia um desses arquivos, ele mostra o caminho completo do arquivo e pergunta. Clique em **Ler o Arquivo** somente se você confiar na origem da pasta de trabalho. **Não Ler**, o botão padrão, não lê nada e deixa a pasta de trabalho como estava. Esta escolha pergunta toda vez que você abre uma pasta de trabalho, e depois uma vez para cada arquivo. Depois que você clica em **Ler o Arquivo** para um arquivo, o JeffCrunch não pergunta novamente sobre esse mesmo arquivo nessa janela, até que você feche a janela.
- **Atualizar sempre** lê um arquivo sem perguntar somente se você já disse sim para essa mesma pasta de trabalho lendo esse mesmo arquivo. Para qualquer outro arquivo, inclusive um arquivo citado em uma pasta de trabalho que alguém acabou de enviar para você, ele ainda pergunta antes, da mesma forma.
- **Nunca atualizar** não lê nada quando uma pasta de trabalho é aberta e não mostra nenhuma pergunta. Os números que o arquivo armazenou permanecem como estão. Quando você clica em **Atualizar** por conta própria, isso é um pedido, então o JeffCrunch mostra a pergunta nesse momento. Depois que você clica em **Ler o Arquivo**, ele não pergunta novamente sobre esse mesmo arquivo nessa janela.

## O que fica lembrado

Quando você clica em **Ler o Arquivo** ou **Ler os Arquivos**, o JeffCrunch lembra esse par: esta pasta de trabalho e aquele arquivo, cada um pelo seu caminho completo. Somente o par é lembrado. Se a pasta de trabalho for movida ou renomeada, editada para ler outro arquivo, ou se o arquivo for substituído por um atalho para outro arquivo, o JeffCrunch pergunta novamente. Uma pasta de trabalho que você nunca salvou não tem caminho, então nada sobre ela é lembrado depois que você a fecha. Ao ler exatamente o arquivo que a caixa mostrou: se esse arquivo for trocado por um atalho ou outro local enquanto a caixa estiver aberta, o JeffCrunch não lê nada e informa que o arquivo mudou.

Os pares são guardados somente nas suas próprias configurações neste computador, nunca em uma pasta de trabalho, então uma pasta de trabalho não consegue adicionar um par, e ninguém que receba uma pasta de trabalho sua recebe esses pares. As configurações guardam uma forma embaralhada de cada caminho, não o caminho em si. São mantidos até 2.000 pares; quando há mais, o par usado há mais tempo é esquecido primeiro.

**Opções > Segurança** mostra quantos pares estão lembrados (**Aprovações lembradas**). Clique em **Esquecer Tudo** para esquecer todos de uma vez. Nenhuma pasta de trabalho é alterada, e cada uma pergunta novamente na próxima vez.

Uma pasta de trabalho que diz "nunca" em seu próprio **Aviso de inicialização** (**Dados > Editar Vínculos**) é sempre deixada em paz. Uma pasta de trabalho de outro computador nunca é lida quando um arquivo é aberto, seja qual for a sua escolha. Você ainda pode usar **Atualizar Valores** em **Editar Vínculos** por conta própria a qualquer momento.

## Filmes e sons vinculados

Isto não se aplica no JeffCrunch: ele não tem filmes nem sons vinculados para reproduzir. A linha fica acinzentada.

## Arquivos da internet ou de outros computadores

Um arquivo que você baixou, ou que está em outro computador da sua rede, pode não ser seguro. Esta escolha define como o JeffCrunch o abre.

- **Abrir como somente leitura primeiro** é a opção usual. O arquivo abre para que você possa lê-lo, mas não pode alterá-lo. Uma barra sob o arquivo informa isso. Clique em **Habilitar Edição** na barra para alterar somente esse arquivo (até que você feche o programa). Quando você salvá-lo no mesmo lugar depois, a marca de download é removida do arquivo. Ou use **Salvar Como** para criar uma cópia, ou altere esta configuração para a próxima opção.
- **Abrir normalmente** abre todos os arquivos da mesma forma.

Um arquivo que você abre com **Abrir como Cópia**, **Abrir e Reparar** ou **Abrir como Somente Leitura** na tela **Arquivo** é aberto desse modo, independentemente do que esta configuração diz.

## Vínculos que iniciam um programa

Um vínculo que iniciaria um programa ou um script (um arquivo com extensão .exe, .bat, .sh e similares) é **sempre recusado**. O JeffCrunch informa isso, e nada é executado. Um vínculo para um arquivo em outro computador nunca é seguido sem perguntar antes a você. Nenhuma configuração altera isso.

## Veja também

- [Alterar as configurações do JeffCrunch](options)
- [Notas e links](notes-links)
