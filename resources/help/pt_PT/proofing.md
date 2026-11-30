# Ortografia, dicionário de sinónimos, pesquisa e hifenização
<!-- keywords: verificar ortografia, ortografia, corretor ortográfico, dicionário de sinónimos, sinónimos, pesquisa, dicionário, idioma de verificação, hifenização, hifenizar, traduzir, correção automática, palavra errada, sublinhado vermelho ondulado, idioma, gramática, verificar gramática, estilo, linha azul, linha pontilhada, verificar gramática à medida que escreve -->

O separador **Rever** tem ferramentas que o ajudam a escrever as palavras corretas.

## Verificar a ortografia à medida que escreve

O JeffPub põe uma linha vermelha ondulada por baixo de uma palavra que não reconhece. Clique com o botão direito na palavra para escolher uma sugestão, escolher **Ignorar Todos** (nesta sessão) ou escolher **Adicionar ao Dicionário**.

Para desativar isto, clique na seta ao lado de **Rever > Verificação > Ortografia** e clique em **Verificar Ortografia à Medida que Escreve**. A mesma opção está em **Ficheiro > Opções > Verificação**. É uma única opção para todas as aplicações JeffOffice e para todas as janelas, e o JeffPub recorda-a na próxima vez que iniciar.

## As suas próprias palavras

Clique em **Ficheiro > Opções > Verificação > Dicionário Personalizado** para ver as palavras que adicionou e para adicionar, remover, localizar, importar ou exportar palavras. A mesma janela tem uma lista de **Palavras Excluídas**: palavras que são sempre assinaladas como erradas, mesmo que um dicionário as aceite, e que nunca são sugeridas. Uma palavra excluída é apenas essa palavra exata, não as suas outras formas, e adicionar uma palavra ao dicionário retira-a da lista de excluídas. A importação e a exportação usam um ficheiro de texto simples com uma palavra por linha (UTF-8). As suas listas são as mesmas em todas as aplicações JeffOffice e nunca são guardadas num documento.

## Verificar a gramática à medida que escreve

O JeffPub procura também erros claros de gramática e de estilo no texto, em caixas de texto, formas e tabelas. Um problema recebe uma linha azul pontilhada por baixo, e uma palavra errada mantém a sua linha vermelha ondulada. Clique com o botão direito no problema para ver o que está errado e escolher uma sugestão, ou escolha **Ignorar Este Problema** ou **Ignorar Todos**. O texto num idioma que não é verificado, e o texto marcado como "não verificar", é ignorado. Para desativar, clique em **Ficheiro > Opções > Verificação** e desmarque **Verificar gramática à medida que escreve**. É uma única opção para todas as aplicações JeffOffice.

**Que idiomas são verificados.** A gramática só é verificada em inglês, em todas as variantes regionais (americano, britânico, canadiano, australiano e os restantes). O texto em qualquer outro idioma é verificado apenas quanto à ortografia e não recebe marcas de gramática. Um parágrafo é verificado no idioma em que está marcado, e o texto sem idioma é verificado como inglês, a não ser que a maioria das palavras não sejam palavras inglesas, como uma passagem noutra língua que ninguém marcou. Os espaços a mais e os espaços antes de sinais de pontuação são procurados apenas em frases, e não em títulos, etiquetas, listas de nomes, células de tabelas que não são frases completas, ou citações. Num parágrafo com mais do que um idioma, só o inglês é verificado e o restante é ignorado. O texto que um ficheiro marca como "não verificar" também é ignorado.

**Escolher o que procura.** Clique em **Ficheiro > Opções > Verificação > Definições de gramática** para escolher os tipos de problemas: **Gramática** (verbos que não concordam, forma errada de um verbo, "a" e "an"), **Pontuação** (espaços, vírgulas e hífenes a mais ou em falta), **Maiúsculas e minúsculas**, **Palavras confundidas** (palavras que soam de forma parecida), **Repetição** e **Estilo**. O **Estilo** está desativado até o ativar. Sugere melhorias e não corrige erros: frases com mais de 40 palavras, a voz passiva, três frases seguidas que começam pela mesma palavra, e expressões prolixas ("in order to", "due to the fact that"). A escolha mantém-se quando clica em **OK** nas Opções. Aplica-se de imediato às linhas azuis e ao painel Ortografia (F7) nas janelas abertas desta aplicação, e às outras aplicações JeffOffice na próxima vez que forem iniciadas.

**O que deteta.** Erros com uma correção clara, cada um com a correção como sugestão que pode aceitar com um clique. Uma palavra que precisa de apóstrofo ("dont", "isnt", "Im", "I cant"). Palavras confundidas ("it's" e "its" antes ou depois de um substantivo ou de um verbo, "your" e "you're", "their" e "they're", "It is to hot" em vez de "too hot", "apart of" em vez de "a part of"). Um verbo que não concorda ou que está na forma errada ("He do not know", "There was two cars", "I seen it", "could of" e "couldn't of" em vez de "could have", "suppose to"). Um número antes de um substantivo no singular ("two book"). Uma expressão com uma palavra errada ("bare with me", "wreck havoc"). Palavras juntas indevidamente ("eventhough", "infront"). Uma frase que faz uma pergunta mas termina com ponto final ("What do you want."), uma letra minúscula depois de ponto de interrogação ou de exclamação, e uma palavra repetida numa quebra de linha. Com o **Estilo** ativado, sugere também "anyway" em vez de "anyways" e "regarding" em vez de "in regards to". Assinala apenas casos claros, por isso deixa passar muitos erros, e pode enganar-se: quando uma sugestão não serve a sua frase, escolha Ignorar Este Problema. Não verifica os casos mais difíceis, como um verbo distante do seu sujeito.

## Verificar a publicação inteira

1. Clique em **Rever > Verificação > Ortografia**, ou prima F7.
2. A janela **Verificar Ortografia** mostra o primeiro problema em **Não consta do dicionário**, com as **Sugestões** por baixo.
3. Escolha uma sugestão ou escreva a sua própria correção em **Alterar para**.
4. Clique em **Alterar** para esta palavra ou em **Alterar Tudo** para todas as ocorrências. Clique em **Ignorar** para a saltar, em **Ignorar Todos** para a saltar nesta sessão, ou em **Adicionar** para a guardar na sua lista de palavras.

O JeffPub verifica todas as caixas de texto, formas e tabelas, começando na primeira página. Quando **Verificar gramática à medida que escreve** está ativado, a verificação continua para os problemas de gramática depois da ortografia, e mostra o que está errado em vez de **Não consta do dicionário**. Indica quando termina. Ignora palavras em MAIÚSCULAS e palavras com números. Pode alterar isso no separador **Verificação** de **Ficheiro > Opções** (a janela **Opções do JeffPub**).

## Definir o idioma

A ortografia e a hifenização automática seguem o idioma do texto. O texto sem idioma definido é verificado como inglês (Estados Unidos). O JeffPub tem dicionários para inglês (Estados Unidos, Reino Unido, Canadá e Austrália), espanhol (21 variantes, da Argentina à Venezuela, incluindo México e Espanha), francês, alemão, italiano, neerlandês e português (Brasil e Portugal).

1. Selecione o texto.
2. Clique em **Rever > Idioma > Definir Idioma de Verificação…**
3. Escolha um idioma. Escolha **Não verificar ortografia** para texto como nomes ou códigos.

## Encontrar uma palavra melhor

- **Dicionário de sinónimos:** clique numa palavra e clique em **Rever > Verificação > Dicionário de Sinónimos** (Shift+F7). Escolha um sinónimo, ou seja, uma palavra com um significado semelhante. Clique em **Inserir** para substituir a sua palavra. **Procurar** pesquisa o sinónimo que escolheu.
- **Pesquisa:** clique em **Rever > Verificação > Pesquisa** (Alt+F7) para abrir o painel **Pesquisa**. Escreva uma palavra em **Procurar** e clique em **Procurar**.

Ambos usam um dicionário de sinónimos incluído no JeffPub, apenas em inglês. Nada do que escreve é enviado para a Internet.

## Hifenização

A hifenização parte palavras longas com um hífen no fim de uma linha, para que as linhas fiquem mais uniformes. As novas caixas de texto são hifenizadas por predefinição. Para alterar isso nas novas caixas, veja **Hifenizar automaticamente em novas caixas de texto** no separador **Avançadas** de **Ficheiro > Opções** (a janela **Opções do JeffPub**).

Para alterar um artigo, clique na respetiva caixa de texto e clique em **Rever > Verificar > Hifenização…** (Ctrl+Shift+H). Também pode usar **Caixa de Texto > Texto > Hifenização**. Na janela **Hifenização**:

- **Hifenizar automaticamente este artigo** ativa ou desativa a hifenização.
- **Zona de hifenização** define quanto espaço vazio uma linha pode ter no fim antes de o JeffPub partir uma palavra.
- **Inserir Hífen Opcional** adiciona um hífen no cursor. Só aparece se a palavra for partida ali.
- **Adicionar Hífenes Opcionais** adiciona um em cada sítio onde uma palavra longa pode ser partida.

## Traduzir texto

Selecione algum texto e clique em **Rever > Idioma > Traduzir**. O painel Traduzir traduz o texto no seu computador e pode substituir o texto ou adicionar a tradução por baixo dele. Veja [Traduzir texto](translate).

## Ver também

- [Localizar e substituir texto](find-replace)
- [O separador Rever](tab-review)
- [Adicionar e formatar caixas de texto](text-boxes)
