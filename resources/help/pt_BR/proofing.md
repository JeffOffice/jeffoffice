# Ortografia, dicionário de sinônimos, pesquisa e hifenização
<!-- keywords: verificar ortografia, ortografia, corretor ortográfico, dicionário de sinônimos, sinônimos, pesquisar, pesquisa, dicionário, idioma de revisão, hifenização, hifenizar, traduzir, autocorreção, palavra incorreta, linha vermelha ondulada, idioma, gramática, verificar gramática, estilo, linha azul, linha pontilhada, verificar gramática enquanto digita -->

A guia **Revisão** tem ferramentas que ajudam você a escrever as palavras corretamente.

## Verificar ortografia enquanto você digita

O JeffPub coloca uma linha vermelha ondulada sob uma palavra que ele não reconhece. Clique com o botão direito na palavra para escolher uma sugestão, escolher **Ignorar Tudo** (nesta sessão) ou escolher **Adicionar ao Dicionário**.

Para desativar isso, clique na seta ao lado de **Revisão > Revisão de Texto > Ortografia** e clique em **Verificar Ortografia ao Digitar**. A mesma opção está em **Arquivo > Opções > Revisão de Texto**. É uma única opção para todos os aplicativos do JeffOffice e para todas as janelas, e o JeffPub a mantém na próxima vez que você o iniciar.

## Suas próprias palavras

Clique em **Arquivo > Opções > Revisão de Texto > Dicionário Personalizado** para ver as palavras que você adicionou e para adicionar, remover, localizar, importar ou exportar essas palavras. A mesma caixa de diálogo tem uma lista de **Palavras Excluídas**: palavras que são sempre marcadas como incorretas, mesmo que um dicionário as aceite, e que nunca são oferecidas como sugestões. Uma palavra excluída vale apenas para aquela forma exata, não para as outras formas dela, e adicionar uma palavra ao dicionário a tira da lista de excluídas. A importação e a exportação usam um arquivo de texto simples com uma palavra por linha (UTF-8). Suas listas são as mesmas em todos os aplicativos do JeffOffice e nunca são salvas em um documento.

## Verificar gramática enquanto você digita

O JeffPub também procura erros claros de gramática e de estilo em textos, em caixas de texto, formas e tabelas. Um problema recebe uma linha azul pontilhada, e uma palavra incorreta mantém sua linha vermelha ondulada. Clique com o botão direito no problema para ver o que está errado e escolher uma sugestão, ou escolha **Ignorar Este Problema** ou **Ignorar Tudo**. Textos em um idioma que não é verificado, e textos marcados como "não verificar", são ignorados. Para desativar, clique em **Arquivo > Opções > Revisão de Texto** e desmarque **Verificar gramática enquanto digita**. É uma única opção para todos os aplicativos do JeffOffice.

**Quais idiomas são verificados.** A gramática é verificada somente em inglês, em todas as variantes regionais (americano, britânico, canadense, australiano e os demais). Textos em qualquer outro idioma são verificados apenas quanto à ortografia e não recebem marcas de gramática. Um parágrafo é verificado no idioma em que está marcado, e um texto sem idioma é verificado como inglês, a menos que a maioria de suas palavras não seja de inglês, como em um trecho em outro idioma que ninguém marcou. Espaços extras e espaços antes de sinais de pontuação são procurados apenas em frases, não em títulos, rótulos, listas de nomes, células de tabela que não sejam frases completas ou citações. Em um parágrafo com mais de um idioma, apenas o inglês é verificado, e o restante é ignorado. Textos que um arquivo marca como "não verificar" também são ignorados.

**Escolha o que procurar.** Clique em **Arquivo > Opções > Revisão de Texto > Configurações de gramática** para escolher os tipos de problema: **Gramática** (verbos que não concordam, forma errada de um verbo, "a" e "an"), **Pontuação** (espaços extras ou ausentes, vírgulas e hífens), **Maiúsculas e minúsculas**, **Palavras trocadas** (palavras que soam parecidas), **Repetição** e **Estilo**. **Estilo** fica desativado até que você o ative. Ele faz sugestões, e não aponta erros: frases com mais de 40 palavras, a voz passiva, três frases seguidas que começam com a mesma palavra, e expressões prolixas ("in order to", "due to the fact that"). A escolha é mantida quando você clica em **OK** nas Opções. Ela vale imediatamente para as linhas azuis e para o painel Ortografia (F7) nas janelas abertas deste aplicativo, e para os outros aplicativos do JeffOffice na próxima vez que forem iniciados.

**O que ele encontra.** Erros simples que têm uma correção clara, cada um com a correção como sugestão que você pode aceitar com um clique. Uma palavra que precisa de apóstrofo ("dont", "isnt", "Im", "I cant"). Palavras trocadas ("it's" e "its" antes ou depois de um substantivo ou verbo, "your" e "you're", "their" e "they're", "It is to hot" para "too hot", "apart of" para "a part of"). Um verbo que não concorda ou está na forma errada ("He do not know", "There was two cars", "I seen it", "could of" e "couldn't of" para "could have", "suppose to"). Um número antes de um substantivo no singular ("two book"). Uma expressão com uma palavra errada ("bare with me", "wreck havoc"). Palavras juntas indevidamente ("eventhough", "infront"). Uma frase que faz uma pergunta mas termina com ponto ("What do you want."), uma letra minúscula depois de ponto de interrogação ou de exclamação, e uma palavra repetida na quebra de linha. Com **Estilo** ativado, ele também sugere "anyway" para "anyways" e "regarding" para "in regards to". Ele aponta apenas casos claros, por isso deixa passar muitos erros, e pode errar: quando uma sugestão não serve para a sua frase, escolha Ignorar Este Problema. Ele não verifica os casos mais difíceis, como um verbo distante do seu sujeito.

## Verificar a publicação inteira

1. Clique em **Revisão > Revisão de Texto > Ortografia**, ou pressione F7.
2. A caixa de diálogo **Verificar Ortografia** mostra a primeira palavra com problema em **Não consta no dicionário**, com as **Sugestões** abaixo.
3. Escolha uma sugestão ou digite a sua em **Alterar para**.
4. Clique em **Alterar** para esta palavra ou em **Alterar Tudo** para todas as ocorrências. Clique em **Ignorar** para pulá-la, em **Ignorar Tudo** para pulá-la nesta sessão, ou em **Adicionar** para salvá-la na sua lista de palavras.

O JeffPub verifica todas as caixas de texto, formas e tabelas, começando pela primeira página. Quando **Verificar gramática enquanto digita** está ativado, a verificação passa aos problemas de gramática depois da ortografia, e mostra o que está errado no lugar de **Não consta no dicionário**. Ele avisa quando termina. Palavras em MAIÚSCULAS e palavras com números são ignoradas. Você pode alterar isso na guia **Revisão de Texto** de **Arquivo > Opções** (janela **Opções do JeffPub**).

## Definir o idioma

A ortografia e a hifenização automática seguem o idioma do texto. Um texto sem idioma definido é verificado como inglês (Estados Unidos). O JeffPub tem dicionários para inglês (Estados Unidos, Reino Unido, Canadá e Austrália), espanhol (21 regiões, da Argentina à Venezuela, incluindo México e Espanha), francês, alemão, italiano, holandês e português (Brasil e Portugal).

1. Selecione o texto.
2. Clique em **Revisão > Idioma > Definir Idioma de Revisão de Texto…**
3. Escolha um idioma e clique em **OK**. Para encontrar um, digite parte do nome em **Pesquisar por nome**. Marque **Não verificar ortografia** para textos como nomes ou códigos.

A lista tem todos os idiomas, na ordem dos nomes. Os que têm dicionário aparecem como **verificados quanto à ortografia**. Textos em qualquer outro idioma não são verificados, mas mantêm o idioma ao serem salvos como publicação do JeffPub.

## Encontrar uma palavra melhor

- **Dicionário de sinônimos:** clique em uma palavra e clique em **Revisão > Revisão de Texto > Dicionário de Sinônimos** (Shift+F7). Escolha um sinônimo, que é uma palavra de significado parecido. Clique em **Inserir** para substituir a sua palavra. **Pesquisar** procura o sinônimo que você escolheu.
- **Pesquisa:** clique em **Revisão > Revisão de Texto > Pesquisa** (Alt+F7) para abrir o painel **Pesquisa**. Digite uma palavra em **Pesquisar** e clique em **Pesquisar**.

Ambos usam um dicionário de sinônimos integrado ao JeffPub, somente em inglês. Nada do que você digita é enviado pela internet.

## Hifenização

A hifenização quebra palavras longas com um hífen no fim de uma linha, para que as linhas fiquem uniformes. Novas caixas de texto são hifenizadas por padrão. Para mudar isso nas novas caixas, veja **Hifenizar automaticamente em novas caixas de texto** na guia **Avançado** de **Arquivo > Opções** (janela **Opções do JeffPub**).

Para alterar uma matéria, clique na sua caixa de texto e clique em **Revisão > Verificar > Hifenização…** (Ctrl+Shift+H). Você também pode usar **Caixa de Texto > Texto > Hifenização**. Na caixa de diálogo **Hifenização**:

- **Hifenizar esta matéria automaticamente** liga ou desliga a hifenização.
- **Zona de hifenização** define quanto espaço vazio uma linha pode ter no fim antes que o JeffPub quebre uma palavra.
- **Inserir hífen opcional** adiciona um hífen no cursor. Ele só aparece se a palavra quebrar ali.
- **Adicionar hifens opcionais** adiciona um em cada lugar onde uma palavra longa pode ser quebrada.

## Traduzir texto

Selecione um texto e clique em **Revisão > Idioma > Traduzir**. O painel Traduzir o traduz no seu computador e pode substituir o texto ou adicionar a tradução abaixo dele. Veja [Traduzir texto](translate).

## Relacionados

- [Localizar e substituir texto](find-replace)
- [A guia Revisão](tab-review)
- [Adicionar e formatar caixas de texto](text-boxes)
