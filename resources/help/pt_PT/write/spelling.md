# Verificar a ortografia
<!-- keywords: ortografia, verificação ortográfica, verificador ortográfico, palavra incorreta, linha vermelha, linha ondulada, sublinhado ondulado, sugestões, ignorar, ignorar tudo, adicionar ao dicionário, dicionário personalizado, dicionário, idioma, verificação, f7, rever, verificar ortografia à medida que escreve, maiúsculas, números, gramática, verificação gramatical, estilo, linha azul, linha pontilhada, verificar gramática à medida que escreve -->

O JeffWrite verifica a ortografia à medida que escreve. Uma palavra que não está no dicionário fica com uma linha vermelha ondulada por baixo. A verificação é feita no seu próprio computador, sem ligação à Internet, e conhece 31 idiomas e variantes regionais.

## Enquanto escreve

- Uma linha vermelha ondulada indica que a palavra não está no dicionário. A palavra pode, ainda assim, estar correta. Nomes e palavras novas costumam estar em falta. Os nomes das aplicações JeffOffice (JeffWrite, JeffPub, JeffDeck, JeffOffice, JeffCrunch, JeffMail e JeffBase) e LLC nunca são assinalados, em nenhum idioma, com ou sem "s".
- A palavra que está a escrever fica sem marcação até sair dela, para que uma palavra ainda incompleta não pisque.
- As linhas são mostradas apenas no ecrã. Nunca são impressas nem incluídas num PDF.

Para corrigir uma palavra, **clique com o botão direito** nela. O menu mostra estas opções acima das habituais:

- Até seis **sugestões**, a melhor primeiro, em negrito. Clique numa delas para a substituir pela palavra. É um único passo, por isso **Ctrl+Z** a desfaz.
- **Ignorar Tudo** deixa essa palavra em paz, onde quer que apareça, até fechar o JeffWrite.
- **Adicionar ao Dicionário** ensina a palavra ao JeffWrite de forma permanente. A palavra fica num pequeno ficheiro na sua pasta pessoal do JeffOffice, e todas as aplicações do JeffOffice a utilizam. Para ver ou alterar a sua lista de palavras, consulte As suas próprias palavras, mais abaixo.

Se o dicionário não tiver nenhuma sugestão, o menu indica-o.

## Percorrer os erros ortográficos

Prima **F7**, ou clique em **Rever > Ortografia**. O painel Ortografia abre-se à direita. Mostra a primeira palavra mal escrita depois do cursor, selecionada no texto, com a linha onde se encontra e uma lista de sugestões.

- **Alterar** substitui a palavra pela sugestão escolhida. Faça duplo clique numa sugestão para o mesmo efeito.
- **Alterar Tudo** faz isso para todas as cópias da palavra nos locais por onde o painel passa, indicados abaixo. É um único passo, por isso **Ctrl+Z** as desfaz todas, onde quer que estejam. Quando termina, o painel indica quantas palavras foram alteradas e em quantos locais. O texto, cada caixa de texto, cada nota e cada cabeçalho ou rodapé contam como um local cada.
- **Ignorar** deixa passar esta palavra. A sua linha vermelha mantém-se.
- **Ignorar Tudo** e **Adicionar ao Dicionário** funcionam como no menu do botão direito.

O painel começa onde está o cursor: no texto, ou na caixa de texto, nota de rodapé, cabeçalho ou rodapé que está a editar. Percorre primeiro o texto do documento, incluindo as tabelas, depois as caixas de texto, depois as notas de rodapé e, por fim, os cabeçalhos e rodapés. Quando uma palavra está numa caixa de texto, nota de rodapé, cabeçalho ou rodapé, o JeffWrite abre-a para edição, como acontece em Localizar, para que veja a palavra onde ela está. Um cabeçalho ou rodapé que nenhuma página mostra é ignorado, e **Alterar Tudo** também o deixa como está. A partir do cursor, o painel segue até ao fim desse local, depois continua pelos restantes nesta ordem e recomeça no início, até ao local onde começou. **Alterar** é um passo que pode ser anulado, e **Alterar Tudo** procura em todos os locais por onde o painel passa e também é um único passo. Uma palavra numa nota de fim pode ser ignorada ou adicionada, mas não alterada. Quando não restarem mais, o painel indica que a verificação ortográfica está concluída. Depois da ortografia, passa aos problemas de gramática e estilo (ver Verificar a gramática, mais abaixo).

## Contar os erros na barra de estado

A barra de estado mostra quantos erros ortográficos e gramaticais tem o documento, por exemplo **3 erros de revisão**. Clique nela para selecionar o erro seguinte ao cursor. Quando chegar ao último, um clique leva-o de novo ao primeiro.

O JeffWrite conta à medida que trabalha, aos poucos, e volta a verificar apenas os parágrafos que altera. Num documento longo, a contagem mostra um sinal de mais, por exemplo **120+ erros de revisão**, até todos os parágrafos terem sido verificados. Uma palavra que a verificação ortográfica e a gramatical assinalam é contada duas vezes. Os erros gramaticais são contados nos parágrafos que a verificação gramatical já analisou, por isso esse número pode aumentar à medida que desloca o documento. A contagem fica oculta quando a verificação ortográfica e a gramatical estão ambas desativadas.

## As suas próprias palavras

Clique em **Ficheiro > Opções > Verificação > Dicionário Personalizado** para ver e alterar as suas palavras. A caixa de diálogo tem duas listas, cada uma com uma caixa **Localizar** para as filtrar:

- **Palavras Adicionadas** são palavras que ensinou ao JeffWrite. São aceites em todos os idiomas.
- **Palavras Excluídas** são palavras que quer ver assinaladas como incorretas, embora um dicionário as aceite, como uma palavra que costuma escrever mal. São assinaladas onde quer que apareçam, com qualquer tipo de maiúsculas, e nunca são sugeridas. Uma palavra excluída é apenas aquela forma exata, não as suas outras formas: excluir "casa" não assinala "casas". Adicionar uma palavra ao dicionário, a partir do painel, do menu do botão direito ou da caixa de diálogo, retira-a da lista de excluídas. **Ignorar Tudo** continua a funcionar numa palavra excluída até fechar o programa.

Escreva uma palavra e clique em **Adicionar**, ou selecione palavras e clique em **Remover**. Uma palavra está numa só lista de cada vez: adicioná-la a uma das listas retira-a da outra. **Importar** recolhe as palavras de um ficheiro de texto simples com uma palavra por linha, e **Exportar** grava a lista no mesmo tipo de ficheiro (UTF-8). Uma linha com um espaço ou um carácter de controlo, ou com mais de 100 letras, fica de fora, e a caixa de diálogo indica quantas foram deixadas de fora. Uma lista pode ter até 1 MB de texto. Nada muda até clicar em **OK**. As listas são suas, são as mesmas em todas as aplicações do JeffOffice e nunca são guardadas num documento.

## Quando a Correção Automática altera uma palavra

Quando a Correção Automática altera uma palavra enquanto escreve, aparece um pequeno botão **Opções de Correção Automática** abaixo do cursor. Tem três opções. Um leitor de ecrã indica que existem opções quando o botão aparece, e a descrição do botão diz como as abrir. Também pode premir **Alt+Shift+F10** para as abrir. Trata-se do comando **Menu Opções de Correção Automática**, que está na página Teclado das opções, junto com os outros comandos, e pode atribuir-lhe outra tecla aí.

- **Anular Correção Automática** repõe a palavra tal como a escreveu. É um único passo, por isso **Refazer** volta a aplicar a alteração.
- Uma opção que impede a alteração. Depende do que alterou a palavra: **Parar de Substituir** retira a entrada da sua lista de substituições, **Manter Como Escrito** acrescenta uma palavra com duas maiúsculas ("THursday") às palavras que as mantêm, e **Parar de Pôr em Maiúscula** desliga a maiúscula dos nomes dos dias, da primeira letra das frases ou da primeira letra das células de tabela em todo o lado, e não apenas nesta palavra, e indica-o (é o mesmo interruptor da caixa de diálogo Correção Automática). Também repõe a palavra tal como a escreveu.
- **Opções de Correção Automática...** abre a caixa de diálogo Correção Automática.

O separador **Símbolos Matemáticos** da caixa de diálogo Correção Automática tem um interruptor, **Substituir os nomes dos símbolos matemáticos à medida que escreve**, que está desativado até o ativar. Com ele ativo, uma barra invertida seguida de um nome, como \alpha, transforma-se no símbolo (α) quando escreve um espaço ou um sinal a seguir. O nome tem de começar uma palavra, por isso um caminho de pasta como C:\temp\pi fica como o escreveu. O separador lista todos os nomes. Quando um nome foi substituído, a opção do botão é **Parar de Substituir Nomes Matemáticos**, que desliga o interruptor. O JeffDeck e o JeffPub também fazem estas alterações; o JeffCrunch não altera nada numa célula.

O botão desaparece quando escreve, edita ou move o cursor.

## Ativar ou desativar as linhas vermelhas

Clique em **Rever > Verificar Ortografia à Medida que Escreve**. A mesma opção está em **Ficheiro > Opções > Verificação**, e é a única opção que todas as aplicações do JeffOffice partilham. Aí também pode optar por ignorar palavras em MAIÚSCULAS e palavras com números, como 3.º. Ambas são ignoradas por predefinição.

## Verificar a gramática à medida que escreve

O JeffWrite também procura erros gramaticais e de estilo evidentes no texto. Um problema fica com uma linha azul pontilhada por baixo. A ortografia mantém a sua linha vermelha ondulada, e uma palavra mal escrita nunca é assinalada como problema gramatical. Estes são os erros que procura:

- uma palavra repetida ("the the")
- "a" e "an" antes do som errado ("an test", "a hour")
- uma frase que começa com letra minúscula depois de um ponto
- "its" e "it's", "their" e "there", "your" e "you're", "then" e "than", e "lose" e "loose", quando as palavras à volta tornam o erro claro
- "could of" em vez de "could have"
- dois espaços seguidos dentro de uma frase
- um espaço antes de uma vírgula, de um ponto ou de outro sinal que pertence à palavra anterior
- falta de espaço depois do fim de uma frase
- "alot", e "everyday" em vez de "every day" ("almost everyday")
- verbos que não concordam com o sujeito em casos claros ("she don't", "they was", "it have", "everyone are", "there is many reasons")
- a forma errada de um verbo ("did went", "has went", "can't hardly", "don't have no")
- palavras confundidas ("who's car", "an affect on", "less people", "irregardless", "can't breath", "weather" em vez de "whether", "chose" em vez de "choose", "advise" em vez de "advice")
- "between you and I", "Me and him went", "more better" e "these thing"
- uma vírgula depois do ano numa data ("On June 5, 2020, we left"), uma vírgula depois de uma cidade e de um estado ("in Austin, Texas, the heat"), e um hífen num composto antes de um nome ("a well-known author")
- um "i" minúsculo para a palavra "I", e os dias e meses escritos com letra minúscula

Prefere deixar passar um erro a assinalar um texto que está certo, por isso uma frase sem linha azul não é garantia de que está correta.

Clique com o botão direito no problema. O menu mostra o que está errado e depois uma ou mais sugestões. Clique numa sugestão para a colocar no texto, e prima Ctrl+Z para a desfazer. **Ignorar Este Problema** remove a linha apenas neste sítio, até fechar o JeffWrite. As mesmas palavras noutro lugar mantêm a sua linha, e editar outra parte do parágrafo não a faz voltar. **Ignorar Tudo** remove a linha de todos os problemas com esta mensagem nestas palavras.

A verificação é feita no seu próprio computador, sem ligação à Internet, em segundo plano: a escrita nunca fica à espera, e um parágrafo é verificado pouco depois de deixar de escrever nele. Um parágrafo é verificado até aos seus primeiros 100 000 carateres. Um documento que exija mais verificação do que o limite deixa de ser verificado, e a barra de estado avisa uma vez; a verificação ortográfica continua a funcionar.

**Que idiomas são verificados.** A gramática só é verificada em inglês, em todas as variantes regionais (americano, britânico, canadiano, australiano e os restantes). O texto em qualquer outro idioma é verificado apenas quanto à ortografia e não recebe marcas gramaticais. Um parágrafo é verificado no idioma em que está marcado, e o texto sem idioma é verificado como inglês. Num parágrafo com mais de um idioma, só o inglês é verificado e o resto é ignorado. O texto que um ficheiro marca como "não verificar" também é ignorado, assim como as palavras que uma alteração controlada eliminou, o texto oculto e os resultados de campos (como números de página). A gramática é verificada no texto do documento, e ainda não nas tabelas, nos cabeçalhos, nos rodapés e nas notas.

Para a desativar, clique em **Rever > Verificar Gramática à Medida que Escreve**. A mesma opção está em **Ficheiro > Opções > Verificação**. É uma única opção para todas as aplicações do JeffOffice, e é igual em todas as janelas. O painel Ortografia (F7) percorre os problemas gramaticais depois da ortografia, quando esta opção está ativa.

**Escolher o que é verificado.** Clique em **Ficheiro > Opções > Verificação > Definições de gramática** para escolher os tipos de problemas: **Gramática** (verbos que não concordam, forma errada de um verbo, "a" e "an"), **Pontuação** (espaços, vírgulas e hífenes em excesso ou em falta), **Maiúsculas e minúsculas**, **Palavras confundidas** (palavras que soam parecidas), **Repetição** e **Estilo**. **Estilo** está desativado até o ativar. Sugere melhorias e não se refere a erros: frases com mais de 40 palavras, a voz passiva, três frases seguidas que começam com a mesma palavra e expressões prolixas ("in order to", "due to the fact that"). A escolha mantém-se quando clica em **OK** nas Opções. Aplica-se de imediato às linhas azuis e ao painel Ortografia (F7) nas janelas abertas desta aplicação, e às outras aplicações do JeffOffice na próxima vez que forem iniciadas.

**O que deteta.** Erros simples com uma correção clara, cada um com a correção como sugestão que pode aceitar com um clique. Uma palavra que precisa de apóstrofo ("dont", "isnt", "Im", "I cant"). Palavras confundidas ("it's" e "its" antes ou depois de um nome ou de um verbo, "your" e "you're", "their" e "they're", "It is to hot" em vez de "too hot", "apart of" em vez de "a part of"). Um verbo que não concorda ou tem a forma errada ("He do not know", "There was two cars", "I seen it", "could of" e "couldn't of" em vez de "could have", "suppose to"). Um número antes de um nome no singular ("two book"). Uma expressão com uma palavra errada ("bare with me", "wreck havoc"). Palavras juntas indevidamente ("eventhough", "infront"). Uma frase que faz uma pergunta mas termina com ponto ("What do you want."), uma letra minúscula depois de ponto de interrogação ou de exclamação, e uma palavra repetida numa quebra de linha. Com **Estilo** ativado, sugere também "anyway" em vez de "anyways" e "regarding" em vez de "in regards to". Assinala apenas casos claros, por isso deixa passar muitos erros, e pode enganar-se: quando uma sugestão não serve a sua frase, escolha Ignorar Este Problema. Não verifica os casos mais difíceis, como um verbo longe do seu sujeito.

## Idiomas

O JeffWrite verifica cada parte do texto no seu próprio idioma. Um ficheiro pode indicar em que idioma está o texto, até uma única palavra, e o JeffWrite lê essa indicação. O texto sem indicação é verificado no idioma do próprio documento. O ficheiro indica esse idioma para o documento inteiro, e um documento novo usa inglês americano.

O texto num idioma para o qual o JeffWrite não tem dicionário não é verificado. Também não é verificado o texto que um ficheiro marca como "não verificar a ortografia". Ainda não pode alterar o idioma do texto no JeffWrite, mas o programa mantém o que o ficheiro indicar.

Os 31 dicionários são: inglês (americano, britânico, canadiano e australiano), espanhol (21 regiões, incluindo México e Espanha), francês, alemão, italiano, neerlandês e português (Brasil e Portugal).

## O que ainda não é verificado

As linhas vermelhas aparecem no texto, nas células das tabelas e num cabeçalho, rodapé ou nota de rodapé enquanto o edita. Ainda não aparecem nas caixas de texto, mas o painel Ortografia percorre-as.

## Relacionados

- [Bem-vindo ao JeffWrite](start)
- [Imprimir](print)
