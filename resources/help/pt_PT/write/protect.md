# Proteger um documento e bloquear o controlo de alterações
<!-- keywords: proteger, proteção, restringir edição, só de leitura, palavra-passe, bloquear controlo de alterações, opções de controlo de alterações, nome de utilizador, iniciais, apenas alterações controladas, apenas comentários, parar proteção -->

A proteção limita o que as pessoas podem fazer num documento. Estas ferramentas encontram-se no separador **Rever**.

## Restringir edição

1. Clique em **Restringir Edição** no grupo **Proteger**.
2. Escolha o que as pessoas podem fazer:
   - **Sem alterações (só de leitura)**: o texto não pode ser alterado.
   - **Alterações controladas**: as pessoas podem editar, mas cada edição fica registada, e o controlo de alterações não pode ser desativado.
   - **Comentários**: as pessoas podem adicionar comentários, mas não podem alterar o texto.
   - **Preenchimento de formulários**: o texto é só de leitura, mas as pessoas podem preencher os campos de formulário que existem nele.
3. Escreva uma palavra-passe, duas vezes. Pode deixar a palavra-passe vazia. Nesse caso, qualquer pessoa pode parar a proteção.
4. Clique em **Iniciar Imposição**.

A barra de título passa então a mostrar "Protegido". Para parar, clique de novo em **Restringir Edição** e depois em **Parar Proteção**. Escreva a palavra-passe, se existir.

### Deixar uma parte aberta a todos

Com **Sem alterações (só de leitura)** ou **Comentários** escolhidos, pode manter algum texto aberto. Selecione o texto, clique em **Restringir Edição** e clique em **Deixar Seleção Aberta**. A parte fica sombreada a verde até iniciar a imposição. Quando a proteção estiver ativa, qualquer pessoa pode alterar essa parte, e mais nada. Para fechar uma parte, coloque o cursor nela, clique em **Restringir Edição** e clique em **Fechar Esta Parte**. Uma parte tem de estar no texto principal e não pode ir de uma célula de tabela para outra nem sobrepor-se a outra parte.

Uma palavra-passe evita que pessoas de boa-fé alterem o documento por engano. Não é uma segurança forte. Não use a proteção para ocultar informações privadas.

A palavra-passe é guardada no ficheiro como um número codificado, chamado valor de dispersão (hash). A própria palavra-passe nunca é guardada. Se a esquecer, o JeffWrite não a consegue recuperar.

## Preencher um formulário

Um documento pode ter campos de formulário: caixas para escrever, caixas de verificação e listas para escolher. O JeffWrite preenche-os, mas não acrescenta novos.

- **Escrever num campo.** Clique nele e escreva. Um campo pode aceitar apenas um certo número de letras, alterar o que escreve para maiúsculas, ou aceitar apenas um número ou uma data. O JeffWrite cumpre isso ao escrever, colar ou introduzir texto com um método de introdução. O texto colado que for cortado para caber mantém as primeiras letras. Uma quebra de linha no texto colado torna-se um espaço. Uma quebra de linha que já esteja no campo mantém-se, a não ser que a selecione e escreva por cima, e escrever nunca acrescenta uma. Um número ou uma data são apresentados no formato definido quando sair do campo: prima Tab, prima Enter, clique noutro sítio, saia com as teclas de seta, guarde ou imprima.
- **Marcar uma caixa de verificação.** Clique nela, ou desloque-se até ela e prima a tecla Espaço.
- **Escolher numa lista.** Clique nela, ou desloque-se até ela e prima Enter. Depois escolha uma entrada. Ao premir uma letra, é escolhida a entrada seguinte que começa por essa letra.
- **Deslocar-se entre campos.** Quando o documento está protegido para preenchimento de formulários, prima Tab ou Enter para ir para o campo seguinte, e Shift+Tab para voltar atrás. Em qualquer documento, Enter dentro de um campo não inicia um novo parágrafo. Só os campos podem ser alterados. Uma parte do documento que quem fez o formulário deixou fora da proteção também pode ser alterada; aí, Tab é a tecla normal, e Substituir Tudo altera apenas as correspondências dessa parte, indica quantas deixou por alterar e informa que o texto de cabeçalhos, rodapés, notas e caixas de texto foi deixado como está. O que escreve, cola, arrasta ou corrige é verificado pelo local onde ficaria, e não pela posição do cursor. Imagens, formas e tabelas podem ser adicionadas e alteradas numa parte deixada fora da proteção, como em qualquer documento, e não são alteradas em mais nenhum lado.
- **Repor.** Prima Anular. As letras que escreve num campo contam como um passo. Anular repõe os passos feitos desde o início da proteção, que são as suas entradas e as suas alterações numa parte deixada fora da proteção, e nada do que existia antes.

Um campo que esteja desativado no formulário, ou um que o formulário calcule sozinho, não pode ser preenchido. Em qualquer documento, as marcas de início, de fim e outras marcas de um campo nunca são eliminadas uma a uma: selecione o campo inteiro para o eliminar. Um campo num documento só de leitura, ou aberto apenas para comentários, também não pode ser preenchido. Com o Controlo de alterações ativado num documento que não está protegido, o que escreve num campo de texto fica registado como alteração controlada, e o comprimento máximo do texto e as maiúsculas do campo não são impostos.

## Bloquear o controlo de alterações

Clique em **Opções de Controlo de Alterações** e depois em **Bloquear Controlo de Alterações**. Todas as alterações a partir desse momento ficam registadas. Ninguém pode desativar o Controlo de alterações, nem aceitar ou rejeitar uma alteração, sem a palavra-passe. É o mesmo que proteger o documento para alterações controladas.

## Alterar o seu nome nas alterações

Clique em **Opções de Controlo de Alterações** e depois em **Opções de Controlo de Alterações…**. Escreva o seu nome e as suas iniciais. Estes identificam as alterações e os comentários que fizer a partir desse momento.
