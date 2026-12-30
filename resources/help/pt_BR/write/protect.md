# Proteger um documento e bloquear o controle de alterações
<!-- keywords: proteger, proteção, restringir edição, somente leitura, senha, bloquear controle de alterações, opções de controle de alterações, nome de usuário, iniciais, somente alterações controladas, somente comentários, interromper proteção, deixar aberto, formulário, campo de formulário -->

A proteção limita o que as pessoas podem fazer em um documento. Estas ferramentas estão na guia **Revisão**.

## Restringir edição

1. Clique em **Restringir Edição** no grupo **Proteger**.
2. Escolha o que as pessoas podem fazer:
   - **Nenhuma alteração (somente leitura)**: o texto não pode ser alterado.
   - **Alterações controladas**: as pessoas podem editar, mas toda edição é controlada, e o Controle de Alterações não pode ser desativado.
   - **Comentários**: as pessoas podem adicionar comentários, mas não podem alterar o texto.
   - **Preenchimento de formulários**: o texto é somente leitura, mas as pessoas podem preencher os campos de formulário que ele contém.
3. Digite uma senha, duas vezes. Você pode deixar a senha em branco. Nesse caso, qualquer pessoa pode interromper a proteção.
4. Clique em **Iniciar Aplicação**.

A barra de título então exibe "Protegido". Para interromper, clique em **Restringir Edição** novamente e depois em **Interromper Proteção**. Digite a senha, se houver uma.

### Deixar uma parte aberta para todos

Com **Nenhuma alteração (somente leitura)** ou **Comentários** selecionado, você pode deixar parte do texto aberta. Selecione o texto, clique em **Restringir Edição** e clique em **Deixar Seleção Aberta**. A parte fica sombreada em verde até você iniciar a aplicação. Depois que a proteção estiver ativada, qualquer pessoa pode alterar essa parte, e nada mais. Para fechar uma parte, coloque o cursor nela, clique em **Restringir Edição** e clique em **Fechar Esta Parte**. Uma parte deve estar no texto principal; ela não pode ir de uma célula de tabela até outra nem se sobrepor a outra parte.

Uma senha evita que pessoas de boa-fé alterem o documento por engano. Ela não é uma segurança forte. Não use a proteção para ocultar informações privadas.

A senha é guardada no arquivo como um número embaralhado, chamado hash. A própria senha nunca é salva. Se você a esquecer, o JeffWrite não consegue recuperá-la.

## Preencher um formulário

Um documento pode ter campos de formulário: caixas para digitar, caixas de seleção e listas para escolher. O JeffWrite preenche esses campos, mas não adiciona novos.

- **Digitar em um campo.** Clique nele e digite. Um campo pode aceitar apenas um certo número de letras, converter o que você digita em maiúsculas, ou aceitar apenas um número ou uma data. O JeffWrite segue essas regras ao digitar, colar ou inserir texto com um método de entrada. Texto colado que é cortado para caber mantém suas primeiras letras. Uma quebra de linha no texto colado vira um espaço. Uma quebra de linha que já está no campo permanece, a menos que você a selecione e digite por cima; digitar nunca adiciona uma. Um número ou uma data é colocado no formato definido quando você sai do campo: pressione Tab, pressione Enter, clique em outro lugar, saia com as setas de direção, salve ou imprima.
- **Marcar uma caixa de seleção.** Clique nela ou posicione-se sobre ela e pressione Espaço.
- **Escolher em uma lista.** Clique nela ou posicione-se sobre ela e pressione Enter. Depois escolha uma entrada. Pressionar uma letra escolhe a próxima entrada que começa com ela.
- **Mover-se entre os campos.** Quando o documento está protegido para preenchimento de formulários, pressione Tab ou Enter para ir ao próximo campo, e Shift+Tab para voltar. Em qualquer documento, Enter dentro de um campo não inicia um novo parágrafo. Somente os campos podem ser alterados. Uma parte do documento que quem criou o formulário deixou fora da proteção também pode ser alterada; nela, Tab é a tecla comum, e Substituir Tudo altera apenas as ocorrências dessa parte, informa quantas deixou de fora e avisa que textos em cabeçalhos, rodapés, notas e caixas de texto foram mantidos como estão. O que você digita, cola, solta ou corrige é verificado pelo local onde ficaria, e não pela posição do cursor. Imagens, formas e tabelas podem ser inseridas e alteradas em uma parte deixada fora da proteção, como em qualquer documento, e não são alteradas em nenhum outro lugar.
- **Desfazer.** Pressione Desfazer. As letras que você digita em um campo formam uma etapa. Desfazer retira as etapas feitas desde o início da proteção, que são suas entradas e alterações em uma parte deixada fora da proteção, e nada anterior a isso.

Um campo desativado no formulário, ou um campo que o formulário calcula sozinho, não pode ser preenchido. Em qualquer documento, as marcas de início, fim e outras marcas de um campo nunca são excluídas uma a uma: selecione o campo inteiro para excluí-lo. Um campo em um documento somente leitura, ou aberto apenas para comentários, também não pode ser preenchido. Com o Controle de Alterações ativado em um documento não protegido, o que você digita em um campo de texto é uma alteração controlada, e o tamanho máximo do texto e as maiúsculas do campo não são aplicados.

## Bloquear o controle de alterações

Clique em **Opções de Controle de Alterações** e depois em **Bloquear Controle de Alterações**. A partir daí, toda alteração é controlada. Ninguém pode desativar o Controle de Alterações, nem aceitar ou rejeitar uma alteração, sem a senha. É o mesmo que proteger o documento para alterações controladas.

## Alterar seu nome nas alterações

Clique em **Opções de Controle de Alterações** e depois em **Alterar Opções de Controle de Alterações**. Digite seu nome e suas iniciais. Eles assinam as alterações e os comentários que você fizer a partir daí.
