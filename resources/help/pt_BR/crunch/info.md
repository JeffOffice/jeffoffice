# Info: propriedades, senhas e Inspecionar

<!-- keywords: informações, propriedades, título, autor, assunto, palavras-chave, categorias, comentários, empresa, gerente, propriedades personalizadas, marcar como final, final, somente leitura, senha, criptografar, proteger, inspecionar pasta de trabalho, informações pessoais, planilhas ocultas, nomes ocultos, objetos ocultos, anotações, links externos, XML personalizado, mostrar na pasta, copiar caminho, pasta, caminho, histórico de versões, versões, voltar -->

Clique em **Arquivo > Informações** para ver os dados da sua pasta de trabalho e protegê-la antes de compartilhá-la. Pressione **Esc** para voltar à sua pasta de trabalho.

## Onde está o arquivo

No alto, a página mostra onde o arquivo está salvo. Clique em **Mostrar na Pasta** para abrir essa pasta. Clique em **Copiar Caminho** para copiar o caminho e colá-lo em um e-mail ou em um chat.

## Propriedades

Propriedades são dados sobre a pasta de trabalho, como o título e quem a escreveu. A página tem uma caixa para cada uma: **Título**, **Autor**, **Assunto**, **Palavras-chave**, **Categorias**, **Comentários**, **Empresa** e **Gerente**. Digite em uma caixa e pressione **Tab** ou **Enter**. O JeffCrunch mantém a alteração e a grava no arquivo na próxima vez que você salvar a pasta de trabalho. A página também mostra quando a pasta de trabalho foi criada, salva e impressa.

Clique em **Propriedades Personalizadas** para criar propriedades próprias, como **Projeto** ou **Cliente**. Clique em **Adicionar**, digite um nome, escolha o tipo de valor (texto, número inteiro, número, sim ou não, ou data) e digite o valor. O JeffCrunch salva as propriedades exatamente como você as digitou.

## Marcar como Final

Clique em **Marcar como Final** para informar aos leitores que a pasta de trabalho está concluída. O JeffCrunch salva a pasta de trabalho e a mantém apenas para leitura. Quando alguém a abre, a barra de título indica que ela é somente leitura. Isso é uma forma gentil de dizer "por favor, não altere isto". Não é um bloqueio, porque qualquer pessoa pode escolher **Marcada como Final** novamente para editá-la.

## Sempre Abrir como Somente Leitura

Clique em **Sempre Abrir como Somente Leitura** para que a pasta de trabalho abra apenas para leitura em todas as vezes, evitando alterações acidentais. A escolha é salva com o arquivo quando você o salva. Na próxima vez que alguém abrir o arquivo, a barra de status informa que ele está aberto apenas para leitura. Para editá-lo, abra **Arquivo > Informações** e clique em **Sempre Abre como Somente Leitura**. É um único clique, então isso serve como lembrete e não como bloqueio. Outros programas não leem essa escolha. Um arquivo de texto, um arquivo .xls e um arquivo .ods não podem armazená-la, então salve a pasta de trabalho como arquivo .xlsx antes.

## Criptografar com Senha

Clique em **Criptografar com Senha** para exigir uma senha sempre que o arquivo for aberto. É o mesmo que **Proteger com Senha**. Veja [Abrir pastas de trabalho protegidas por senha](open-password). Uma senha protege um arquivo **.xlsx** com proteção forte. Se você esquecer a senha, ela **não pode ser recuperada**. As versões guardadas e a cópia de backup seguem a senha.

Para impedir alterações em uma planilha ou no layout, veja [Proteger uma planilha ou a pasta de trabalho](protect).

## Proteger a planilha ou as planilhas

**Proteger Planilha Atual** permite escolher o que as pessoas podem alterar na planilha em que você está, com uma senha, se quiser. **Proteger Estrutura da Pasta de Trabalho** impede que as pessoas adicionem, excluam, movam, ocultem ou renomeiem planilhas. As duas opções também estão na guia **Revisão**.

## Histórico de Versões

**Histórico de Versões** mantém cópias da sua pasta de trabalho neste computador. Nada é enviado para lugar nenhum. Cada cópia se chama versão. Guarde uma versão antes de uma grande alteração.

- **Manter uma Versão** salva a pasta de trabalho como está agora, com um nome que você escolhe.
- **Abrir uma Cópia** abre uma versão em uma janela própria, para que você a compare com a pasta de trabalho.
- **Voltar a Esta Versão** coloca uma versão de volta como sua pasta de trabalho. A pasta de trabalho como está agora é guardada primeiro como versão, então nada se perde.
- **Excluir** descarta uma versão.

A pasta de trabalho precisa estar salva antes, porque as versões pertencem a um arquivo. Voltar a uma versão funciona para um arquivo .xlsx.

## Inspecionar Pasta de Trabalho

Clique em **Inspecionar Pasta de Trabalho** antes de enviar uma pasta de trabalho a alguém. A janela lista o que o arquivo contém e que você talvez não queira compartilhar, e quantos itens de cada tipo foram encontrados:

- **Anotações** são notas que as pessoas deixaram em células. **Remover Tudo** as retira.
- **Propriedades do documento e informações pessoais** são o autor, a pessoa que salvou o arquivo por último, a empresa e o gerente. **Remover Tudo** as apaga.
- **Planilhas ocultas** são planilhas que não aparecem como guias. **Mostrar Tudo** as exibe, para que você veja o que contêm, e exclua as que não quiser.
- **Linhas e colunas ocultas** são linhas que você ocultou manualmente. Linhas ocultas por um filtro não são contadas aqui. **Mostrar Tudo** exibe as demais, para que você veja o que contêm.
- **Linhas ocultas por filtro** são as linhas que um filtro de uma planilha ou de uma tabela oculta. **Mostrar Tudo** remove as condições desses filtros, para que todas as linhas apareçam. Os filtros e seus botões permanecem, e um Desfazer oculta as linhas novamente em todas as planilhas. Uma planilha protegida não pode ser alterada: a linha indica qual planilha é, e as linhas dela continuam ocultas até que você remova a proteção.
- **Nomes ocultos** são nomes definidos como ocultos, então as listas de nomes não os oferecem. **Mostrar Tudo** os exibe todos de uma vez, e isso pode ser desfeito, para que você veja o que representam. Eles continuam na pasta de trabalho, porque uma fórmula pode lê-los.
- **Objetos ocultos** são gráficos, imagens, formas e caixas de texto definidos como ocultos, então não aparecem nem são impressos. **Remover Tudo** os retira do arquivo ao salvar, junto com as imagens e os dados de gráfico que só eles usavam. Isso não pode ser desfeito. Inclui uma forma oculta dentro de um grupo que aparece. Se uma linha abaixo da contagem disser que alguns desenhos são grandes demais para serem verificados por completo, ou que formas de um tipo antigo não podem ser lidas, a contagem não está completa, e a linha mostra "Não verificado por completo" em vez de "Nenhum encontrado".
- **Cabeçalhos e rodapés** são os textos impressos no alto e na base de cada página. **Remover Tudo** os apaga em todas as planilhas.
- **Links externos** são vínculos com valores de outras pastas de trabalho. **Remover Tudo** transforma cada célula que lê um deles no número ou texto que ela mostra agora, e deixa os vínculos de fora ao salvar. Um nome que representava um local em outra pasta de trabalho passa a ser **#REF!**, um erro que indica que o local não existe mais. Isso não pode ser desfeito, então salve uma cópia antes, caso queira os vínculos de volta.
- **Dados XML personalizados** são dados que outros programas acrescentaram ao arquivo e que você não vê em uma planilha. **Remover Tudo** os deixa de fora ao salvar.

Salve a pasta de trabalho depois para manter a cópia limpa.

**Remover informações pessoais deste arquivo ao salvar**, abaixo dos cartões, faz isso toda vez que você salva, para qualquer arquivo, sem alterar o documento aberto. É a mesma caixa das **Opções**, e igual em todos os aplicativos do JeffOffice.

## Verificar Compatibilidade para .csv

Escolha **.csv** em **Verificar Compatibilidade** para ver o que um arquivo .csv deixaria de fora da sua pasta de trabalho. Um arquivo .csv guarda apenas os valores de uma planilha. A lista informa as outras planilhas, as fórmulas (o arquivo guarda os resultados delas), as imagens, os gráficos, as anotações, as tabelas dinâmicas e o restante que a sua pasta de trabalho tem, os nomes definidos e as tabelas, além de tudo o que não é valor, como formatos de número, fontes, cores, bordas, larguras de coluna, células mescladas, painéis congelados, filtros, formatação condicional, validação de dados, links e configurações de impressão. Também lista as escolhas guardadas nas propriedades do arquivo, como Marcar como Final e Sempre Abrir como Somente Leitura. Não salva nada. Escolha **Salvar como .xlsx** ao salvar para manter tudo.

## Verificar Compatibilidade

Clique em **Verificar Compatibilidade** e escolha **.xls**, **.ods** ou **.csv** para ver o que esse tipo de arquivo não armazenaria. A lista mostra as partes da pasta de trabalho que seriam deixadas de fora ou cortadas para caber, como gráficos, anotações ou linhas além do limite antigo, e as escolhas guardadas no próprio arquivo, Marcar como Final e Sempre Abrir como Somente Leitura, quando estiverem ativas. Também nomeia as funções mais recentes que as suas fórmulas usam (em células, nomes, formatações condicionais, regras de validação, colunas de tabela e gráficos), porque um programa mais antigo que a função não consegue calculá-la, além das segmentações de dados e linhas do tempo, que um arquivo .ods não armazena. Não salva nada, e a sua pasta de trabalho permanece como está.
