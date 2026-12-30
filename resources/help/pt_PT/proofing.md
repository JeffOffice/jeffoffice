# Ortografia, dicionário de sinónimos, pesquisa e hifenização
<!-- keywords: verificar ortografia, ortografia, verificador ortográfico, dicionário de sinónimos, sinónimos, pesquisa, dicionário, idioma de verificação, hifenização, hifenizar, traduzir, correção automática, palavra mal escrita, linha ondulada vermelha, idioma, gramática, verificar gramática, estilo, linha azul, linha pontilhada, verificar gramática à medida que escreve -->

O separador **Rever** tem ferramentas que o ajudam a escrever as palavras corretamente.

## Verificar ortografia à medida que escreve

O JeffPub coloca uma linha ondulada vermelha por baixo de uma palavra que não reconhece. Clique com o botão direito na palavra para escolher uma sugestão, escolher **Ignorar Tudo** (para esta sessão) ou escolher **Adicionar ao Dicionário**.

Para desativar esta opção, clique na seta ao lado de **Rever > Verificação > Ortografia** e clique em **Verificar Ortografia ao Escrever**. A mesma opção está em **Ficheiro > Opções > Verificação**. É uma única opção para todas as aplicações do JeffOffice e para todas as janelas, e o JeffPub mantém-na da próxima vez que o iniciar.

## As suas próprias palavras

Clique em **Ficheiro > Opções > Verificação > Dicionário Personalizado** para ver as palavras que adicionou e para adicionar, remover, procurar, importar ou exportar palavras. A mesma caixa de diálogo tem uma lista de **Palavras Excluídas**: palavras que são sempre assinaladas como erradas, mesmo que um dicionário as aceite, e que nunca são sugeridas. Uma palavra excluída é apenas essa palavra exata, não as outras formas dela, e adicionar uma palavra ao dicionário retira-a da lista de excluídas. A importação e a exportação usam um ficheiro de texto simples com uma palavra por linha (UTF-8). As suas listas são iguais em todas as aplicações do JeffOffice e nunca são guardadas num documento.

## Verificar gramática à medida que escreve

O JeffPub também procura erros claros de gramática e de estilo em texto, em caixas de texto, formas e tabelas. Um problema recebe uma linha azul pontilhada por baixo, e uma palavra mal escrita mantém a sua linha ondulada vermelha. Clique com o botão direito no problema para ver o que está errado e escolher uma sugestão, ou escolha **Ignorar Este Problema** ou **Ignorar Tudo**. O texto numa língua que não é verificada, e o texto marcado como "não verificar", é ignorado. Para desativar esta opção, clique em **Ficheiro > Opções > Verificação** e desmarque **Verificar gramática à medida que escreve**. É uma única opção para todas as aplicações do JeffOffice.

**Que línguas são verificadas.** A gramática é verificada apenas em inglês, em todas as variantes regionais (americano, britânico, canadiano, australiano e as restantes). O texto em qualquer outra língua é verificado apenas quanto à ortografia e não recebe marcas de gramática. Um parágrafo é verificado na língua em que está marcado, e o texto sem língua é verificado como inglês, a não ser que a maioria das suas palavras não sejam palavras inglesas, como uma passagem noutra língua que ninguém marcou. Os espaços extra e os espaços antes de sinais de pontuação são procurados apenas em frases, e não em títulos, etiquetas, listas de nomes, células de tabelas que não sejam frases completas, ou citações. Num parágrafo com mais de uma língua, só o inglês é verificado e o restante é ignorado. O texto que um ficheiro marca como "não verificar" também é ignorado.

**Escolher o que é verificado.** Clique em **Ficheiro > Opções > Verificação > Definições de gramática** para escolher os tipos de problemas: **Gramática** (verbos que não concordam, a forma errada de um verbo, "a" e "an"), **Pontuação** (espaços, vírgulas e hífenes em excesso ou em falta), **Maiúsculas e minúsculas**, **Palavras confundidas** (palavras que soam parecido), **Repetição** e **Estilo**. O **Estilo** está desativado até o ativar. Este tipo sugere e não aponta erros: frases com mais de 40 palavras, a voz passiva, três frases seguidas que começam pela mesma palavra e expressões redundantes ("in order to", "due to the fact that"). A escolha mantém-se quando clica em **OK** nas Opções. É aplicada de imediato às linhas azuis e ao painel Ortografia (F7) nas janelas abertas desta aplicação, e às outras aplicações do JeffOffice na próxima vez que forem iniciadas.

**O que deteta.** Erros com uma correção clara, cada um com a correção como sugestão que pode aceitar com um clique. Uma palavra que precisa de apóstrofo ("dont", "isnt", "Im", "I cant"). Palavras confundidas ("it's" e "its" antes ou depois de um substantivo ou de um verbo, "your" e "you're", "their" e "they're", "It is to hot" em vez de "too hot", "apart of" em vez de "a part of"). Um verbo que não concorda ou está na forma errada ("He do not know", "There was two cars", "I seen it", "could of" e "couldn't of" em vez de "could have", "suppose to"). Um número antes de um substantivo no singular ("two book"). Uma expressão com uma palavra errada ("bare with me", "wreck havoc"). Palavras juntas indevidamente ("eventhough", "infront"). Uma frase que faz uma pergunta mas termina com ponto ("What do you want."), uma letra minúscula depois de um ponto de interrogação ou de exclamação, e uma palavra repetida numa quebra de linha. Com o **Estilo** ativado, sugere também "anyway" em vez de "anyways" e "regarding" em vez de "in regards to". Assinala apenas casos claros, pelo que deixa passar muitos erros, e pode estar errado: quando uma sugestão não se adequa à sua frase, escolha Ignorar Este Problema. Não verifica casos mais difíceis, como um verbo longe do sujeito.

## Verificar a publicação inteira

1. Clique em **Rever > Verificação > Ortografia**, ou prima F7.
2. A caixa de diálogo **Verificar Ortografia** mostra a primeira palavra com problema em **Não consta do dicionário**, com as **Sugestões** por baixo.
3. Escolha uma sugestão, ou escreva a sua própria em **Alterar para**.
4. Clique em **Alterar** para esta palavra ou em **Alterar Tudo** para todas as ocorrências. Clique em **Ignorar** para a saltar, em **Ignorar Tudo** para a saltar nesta sessão, ou em **Adicionar** para a guardar na sua lista de palavras.

O JeffPub verifica todas as caixas de texto, formas e tabelas, começando na primeira página. Quando **Verificar gramática à medida que escreve** está ativado, a verificação passa aos problemas de gramática depois da ortografia, e mostra o que está errado no lugar de **Não consta do dicionário**. Indica quando termina. Ignora palavras em MAIÚSCULAS e palavras com números. Pode alterar isso no separador **Verificação** de **Ficheiro > Opções** (a janela **Opções do JeffPub**).

## Definir o idioma

A ortografia e a hifenização automática seguem o idioma do texto. O texto sem idioma definido é verificado como inglês (Estados Unidos). O JeffPub tem dicionários para inglês (Estados Unidos, Reino Unido, Canadá e Austrália), espanhol (21 variantes regionais, de Argentina a Venezuela, incluindo México e Espanha), francês, alemão, italiano, neerlandês e português (Brasil e Portugal).

1. Selecione o texto.
2. Clique em **Rever > Idioma > Definir Idioma de Verificação…**
3. Escolha um idioma e clique em **OK**. Para encontrar um, escreva parte do nome em **Pesquisar por nome**. Marque **Não verificar ortografia** para texto como nomes ou códigos.

A lista tem todos os idiomas, pela ordem dos respetivos nomes. Os que têm dicionário indicam **verificado quanto à ortografia**. O texto noutro idioma não é verificado, mas mantém o seu idioma quando o guarda como publicação do JeffPub.

## Encontrar uma palavra melhor

- **Dicionário de sinónimos:** clique numa palavra e clique em **Rever > Verificação > Dicionário de Sinónimos** (Shift+F7). Escolha um sinónimo, ou seja, uma palavra com significado semelhante. Clique em **Inserir** para substituir a sua palavra. **Procurar** pesquisa o sinónimo que escolheu.
- **Pesquisa:** clique em **Rever > Verificação > Pesquisa** (Alt+F7) para abrir o painel **Pesquisa**. Escreva uma palavra em **Procurar** e clique em **Procurar**.

Ambos usam um dicionário de sinónimos incorporado no JeffPub, apenas em inglês. Nada do que escreve é enviado para a Internet.

## Hifenização

A hifenização parte palavras longas com um hífen no fim de uma linha, para que as linhas fiquem uniformes. As novas caixas de texto são hifenizadas por predefinição. Para alterar isso para as novas caixas, veja **Hifenizar automaticamente em novas caixas de texto** no separador **Avançadas** de **Ficheiro > Opções** (a janela **Opções do JeffPub**).

Para alterar um só artigo, clique na respetiva caixa de texto e clique em **Rever > Verificar > Hifenização…** (Ctrl+Shift+H). Também pode usar **Caixa de Texto > Texto > Hifenização**. Na caixa de diálogo **Hifenização**:

- **Hifenizar automaticamente este artigo** ativa ou desativa a hifenização.
- **Zona de hifenização** define quanto espaço vazio uma linha pode ter no fim antes de o JeffPub partir uma palavra.
- **Inserir Hífen Opcional** adiciona um hífen no cursor. Só aparece se a palavra for partida ali.
- **Adicionar Hífenes Opcionais** adiciona um em cada sítio onde uma palavra longa pode ser partida.

## Traduzir texto

Selecione algum texto e clique em **Rever > Idioma > Traduzir**. O painel Traduzir traduz o texto no seu computador e pode substituir o texto ou acrescentar a tradução por baixo dele. Veja [Traduzir texto](translate).

## Relacionados

- [Localizar e substituir texto](find-replace)
- [O separador Rever](tab-review)
- [Adicionar e formatar caixas de texto](text-boxes)
