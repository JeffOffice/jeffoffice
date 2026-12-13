# Segurança: até onde um arquivo pode alcançar
<!-- keywords: central de confiabilidade, segurança, macros, arquivos vinculados, vínculos, imagens vinculadas, mídia vinculada, internet, baixado, somente leitura, protegido, links externos, programas, seguro, confiança, opções, configurações, vincular, atualizar vínculos -->

Um arquivo pode apontar para outras coisas: arquivos, páginas da web, vídeos e até programas. A página **Segurança** é onde você decide o que o JeffCrunch faz com isso. Clique em **Arquivo > Opções** e depois na guia **Segurança**. Clique em **OK** para manter as alterações ou em **Cancelar** para descartá-las.

Estas escolhas valem para todos os aplicativos do JeffOffice: se você alterar uma em um aplicativo, ela muda em todos. Uma linha referente a algo que um aplicativo não possui diz **Não se aplica** e fica acinzentada.

## Macros

Macros são pequenos programas guardados dentro de um arquivo. O JeffCrunch as mantém no arquivo, para que continuem lá quando você salvar, e **nunca as executa**. Não existe nenhuma configuração que as execute.

## Arquivos vinculados e vínculos de pastas de trabalho

Isto se refere aos outros arquivos que uma pasta de trabalho lê, como as pastas de trabalho de onde ela obtém números, chamadas **vínculos**, os arquivos que suas consultas leem e os arquivos a partir dos quais suas tabelas dinâmicas são criadas. A escolha define o que o JeffCrunch faz ao abrir uma pasta de trabalho que lê alguns desses arquivos e quando você usa **Atualizar** ou **Atualizar Tudo** em suas consultas e tabelas dinâmicas.

- **Perguntar antes** é a opção habitual. Antes de o JeffCrunch ler um desses arquivos, ele mostra o caminho completo do arquivo e pergunta. Clique em **Ler o Arquivo** somente se você confiar na origem da pasta de trabalho. **Não Ler**, o botão padrão, não lê nada e deixa a pasta de trabalho como estava. Esta opção pergunta toda vez que você abre uma pasta de trabalho e, depois, uma vez para cada arquivo. Depois que você clica em **Ler o Arquivo** para um arquivo, o JeffCrunch não pergunta novamente sobre esse mesmo arquivo nessa janela, até você fechá-la.
- **Atualizar os vínculos** lê um arquivo sem perguntar somente se você já tiver dito sim para essa mesma pasta de trabalho lendo esse mesmo arquivo. Para todos os outros arquivos, inclusive qualquer arquivo citado em uma pasta de trabalho que alguém acabou de lhe enviar, ele continua perguntando antes, do mesmo modo.
- **Nunca atualizar** não lê nada quando uma pasta de trabalho é aberta e não mostra nenhuma pergunta. Os números que o arquivo guardou permanecem como estão. Quando você clica em **Atualizar** por conta própria, isso é um pedido, e o JeffCrunch mostra a pergunta nesse momento. Depois que você clica em **Ler o Arquivo**, ele não pergunta novamente sobre esse mesmo arquivo nessa janela.

## O que fica memorizado

Quando você clica em **Ler o Arquivo** ou **Ler os Arquivos**, o JeffCrunch memoriza esse par: esta pasta de trabalho e aquele arquivo, cada um pelo seu caminho completo. Somente o par é memorizado. Se a pasta de trabalho for movida ou renomeada, editada para ler outro arquivo, ou se o arquivo for substituído por um atalho para outro arquivo, o JeffCrunch perguntará novamente. Uma pasta de trabalho que você nunca salvou não tem caminho, então nada sobre ela é memorizado depois que você a fecha. O JeffCrunch lê exatamente o arquivo que a caixa mostrou: se esse arquivo for trocado por um atalho ou outro local enquanto a caixa estiver aberta, ele não lê nada e avisa que o arquivo foi alterado.

Os pares são guardados somente nas suas próprias configurações neste computador, nunca em uma pasta de trabalho. Assim, uma pasta de trabalho não pode acrescentar nenhum par, e quem recebe uma pasta de trabalho de você não recebe nenhum deles. As configurações guardam uma forma embaralhada de cada caminho, não o caminho em si. São mantidos até 2.000 pares; quando há mais, o par usado há mais tempo é esquecido primeiro.

**Opções > Segurança** mostra quantos pares estão memorizados (**Aprovações memorizadas**). Clique em **Esquecer Tudo** para esquecer todos de uma vez. Nenhuma pasta de trabalho é alterada, e cada uma perguntará novamente na próxima vez.

Uma pasta de trabalho que diz "nunca" em seu próprio **Aviso de inicialização** (**Dados > Editar Vínculos**) é sempre deixada em paz. Uma pasta de trabalho de outro computador nunca é lida quando um arquivo é aberto, seja qual for a sua escolha. Você ainda pode usar **Atualizar Valores** em **Editar Vínculos** por conta própria a qualquer momento. Uma pasta de trabalho aberta a partir de uma cópia que o JeffCrunch guardou após uma falha é tratada da mesma forma: não pergunta sobre nenhum arquivo e não lê nenhum quando é aberta.

## Vídeos e sons vinculados

Isto não se aplica ao JeffCrunch, que não tem vídeos nem sons vinculados para reproduzir. A linha fica acinzentada.

## Arquivos da internet ou de outros computadores

Um arquivo que você baixou, ou que está em outro computador da sua rede, pode não ser seguro. Esta escolha define como o JeffCrunch o abre.

- **Abrir primeiro como somente leitura** é a opção habitual. O arquivo abre para que você possa lê-lo, mas não pode alterá-lo. Uma barra sob o arquivo informa isso. Clique em **Habilitar Edição** na barra para alterar somente esse arquivo (até você fechar o programa). Quando você o salvar no mesmo lugar depois, a marca de download é removida do arquivo. Ou use **Salvar Como** para criar uma cópia, ou mude esta configuração para a próxima opção. Um arquivo de texto simples (um arquivo **.csv**, **.tsv** ou **.txt** que contém texto) é a exceção: ele abre pronto para ser alterado, porque nada nele pode alcançar algo fora do arquivo. Suas células continuam como texto, a menos que você marque **Ler fórmulas** ao abri-lo; com essa opção marcada, uma fórmula pode criar um vínculo que só se abre quando você clicar nele, por isso o arquivo abre somente para leitura. Uma pasta de trabalho que só tenha esse tipo de nome, e qualquer arquivo que não seja lido como texto, ainda é aberta somente para leitura.
- **Abrir normalmente** abre todos os arquivos do mesmo modo.

Um arquivo que você abre com **Abrir como Cópia**, **Abrir e Reparar** ou **Abrir como Somente Leitura** na tela **Arquivo** é aberto desse modo, independentemente desta configuração.

## Links que iniciam um programa

Um link que iniciaria um programa ou um script (um arquivo com extensão .exe, .bat, .sh e similares) é **sempre recusado**. O JeffCrunch avisa você, e nada é executado. Um link para um arquivo em outro computador nunca é seguido sem perguntar antes a você. Nenhuma configuração altera isso.

## Veja também

- [Alterar as configurações do JeffCrunch](options)
- [Notas e links](notes-links)
