# Verificar a ortografia

<!-- keywords: ortografia, verificar ortografia, corretor ortográfico, palavra mal escrita, linha vermelha, linha ondulada, sugestões, ignorar, ignorar tudo, adicionar ao dicionário, dicionário personalizado, dicionário, idioma, verificação, f7, rever, verificar ortografia à medida que escreve, maiúsculas, números, gramática, verificar gramática, estilo, linha azul, linha pontilhada, verificar gramática à medida que escreve -->

O JeffWrite verifica a sua ortografia à medida que escreve. Uma palavra que não está no dicionário fica com uma linha vermelha ondulada por baixo. A verificação é feita no seu próprio computador, sem ligação à internet, e conhece 31 idiomas e variantes regionais.

## Enquanto escreve

- Uma linha vermelha ondulada significa que o dicionário não tem a palavra. A palavra pode, ainda assim, estar correta. Nomes e palavras novas costumam estar em falta. Os nomes das aplicações JeffOffice (JeffWrite, JeffPub, JeffDeck, JeffOffice, JeffCrunch, JeffDrive, JeffMail e JeffBase) e LLC nunca são assinalados, em nenhum idioma, com ou sem um "s" no fim.
- A palavra que está a escrever fica sem marcação até sair dela, por isso uma palavra a meio não pisca.
- As linhas são mostradas apenas no ecrã. Nunca são impressas nem aparecem num PDF.

Para corrigir uma palavra, clique com o botão direito do rato sobre ela. O menu mostra estas opções acima das habituais:

- Até seis **sugestões**, a melhor primeiro, em negrito. Clique numa delas para a substituir pela palavra. É uma única ação, por isso **Ctrl+Z** a desfaz.
- **Ignorar Tudo** deixa essa palavra em paz, em todo o lado, até fechar o JeffWrite.
- **Adicionar ao Dicionário** ensina ao JeffWrite a palavra de forma permanente. A palavra fica num pequeno ficheiro na sua própria pasta do JeffOffice, e todas as aplicações JeffOffice a usam. Para ver ou alterar a sua lista de palavras, consulte As suas próprias palavras, mais abaixo.

Se o dicionário não tiver nenhuma sugestão, o menu indica-o.

## Percorrer os erros ortográficos

Prima **F7** ou clique em **Rever > Ortografia**. O painel Ortografia abre-se à direita. Mostra a primeira palavra mal escrita depois do cursor, selecionada no texto, com a linha em que se encontra e uma lista de sugestões.

- **Alterar** substitui a palavra pela sugestão escolhida. Faça duplo clique numa sugestão para o mesmo efeito.
- **Alterar Tudo** faz isso para todas as cópias da palavra nos locais por onde o painel passa, indicados abaixo. É uma única ação, por isso **Ctrl+Z** as desfaz todas, em qualquer local onde estivessem. Quando termina, o painel indica quantas palavras alterou e em quantos locais. O texto, cada caixa de texto, cada nota e cada cabeçalho ou rodapé contam como um local cada.
- **Ignorar** deixa esta palavra passar. A sua linha vermelha mantém-se.
- **Ignorar Tudo** e **Adicionar ao Dicionário** funcionam como no menu do botão direito.

O painel começa onde está o cursor: no texto, ou na caixa de texto, nota de rodapé, cabeçalho ou rodapé que estiver a editar. Percorre primeiro o texto do documento, incluindo as tabelas, depois as caixas de texto, depois as notas de rodapé e, por fim, os cabeçalhos e rodapés. Quando uma palavra está numa caixa de texto, nota de rodapé, cabeçalho ou rodapé, o JeffWrite abre esse elemento para edição, como acontece na Localização, para que veja a palavra onde ela está. Um cabeçalho ou rodapé que nenhuma página mostra é ignorado, e **Alterar Tudo** também o deixa como está. A partir do cursor, o painel vai até ao fim desse local e continua pelos outros, por esta ordem, voltando depois ao início, até ao ponto onde começou. **Alterar** é uma ação que pode ser desfeita, e **Alterar Tudo** procura em todos os locais por onde o painel passa e também é uma única ação. Uma palavra numa nota de fim pode ser ignorada ou adicionada, mas não pode ser alterada. Quando não restarem mais, o painel indica que a verificação ortográfica está concluída. Quando a ortografia estiver terminada, passa aos problemas de gramática e de estilo (veja Verificar gramática, mais abaixo).

## Contar os erros na barra de estado

A barra de estado mostra quantos erros ortográficos e gramaticais tem o documento, por exemplo **3 erros de verificação**. Clique nela para selecionar o erro seguinte depois do cursor. Ao chegar ao último, um clique volta ao primeiro.

O JeffWrite conta enquanto trabalha, aos poucos, e volta a verificar apenas os parágrafos que alterar. Num documento longo, a contagem mostra um sinal de mais, como **120+ erros de verificação**, até todos os parágrafos terem sido verificados. Uma palavra que tanto a verificação ortográfica como a gramatical assinalam é contada duas vezes. Os erros gramaticais são contados nos parágrafos que a verificação gramatical já analisou, por isso esse número pode aumentar à medida que desloca o documento. A contagem fica oculta quando a verificação ortográfica e a gramatical estão ambas desativadas.

## As suas próprias palavras

Clique em **Ficheiro > Opções > Verificação > Dicionário Personalizado** para ver e alterar as suas palavras. A caixa de diálogo tem duas listas, cada uma com uma caixa **Localizar** para a filtrar:

- **Palavras Adicionadas** são palavras que ensinou ao JeffWrite. São aceites em todos os idiomas.
- **Palavras Excluídas** são palavras que quer ver assinaladas como erradas, mesmo que um dicionário as aceite, como uma palavra que escreve sempre mal. São assinaladas em qualquer lugar onde apareçam, com qualquer tipo de maiúsculas, e nunca são sugeridas como correção. Uma palavra excluída é apenas aquela palavra exata, e não as suas outras formas: excluir "casa" não assinala "casas". Adicionar uma palavra ao dicionário, a partir do painel, do menu do botão direito ou da caixa de diálogo, retira-a da lista de excluídas. **Ignorar Tudo** continua a funcionar numa palavra excluída até fechar o programa.

Escreva uma palavra e clique em **Adicionar**, ou selecione palavras e clique em **Remover**. Uma palavra está numa lista de cada vez: adicioná-la a uma delas retira-a da outra. **Importar** lê as palavras de um ficheiro de texto simples, com uma palavra por linha, e **Exportar** grava a lista no mesmo tipo de ficheiro (UTF-8). Uma linha que tenha um espaço ou um carácter de controlo, ou que tenha mais de 100 letras, é deixada de fora, e a caixa de diálogo indica quantas foram. Uma lista pode ter até 1 MB de texto. Nada muda até clicar em **OK**. As listas são suas, são as mesmas em todas as aplicações JeffOffice e nunca são guardadas num documento.

## Quando a Correção Automática altera uma palavra

Quando a Correção Automática altera uma palavra enquanto escreve, aparece um pequeno botão **Opções de Correção Automática** por baixo do cursor. Tem três opções. Um leitor de ecrã anuncia que há opções quando o botão aparece, e a descrição do botão indica como as abrir. Também pode premir **Alt+Shift+F10** para as abrir. É o comando **Menu Opções de Correção Automática**, por isso está na página Teclado das opções, junto dos outros comandos, e pode atribuir-lhe outra tecla aí.

- **Anular Correção Automática** repõe a palavra tal como a escreveu. É uma única ação, por isso **Refazer** volta a fazer a alteração.
- Uma opção que impede a alteração. Depende do que alterou a palavra: **Parar de Substituir** retira a entrada da sua lista de substituições, **Manter Como Escrito** acrescenta uma palavra com duas maiúsculas ("THursday") às palavras que as mantêm, e **Parar de Pôr em Maiúscula** desativa, em todo o lado, a maiúscula dos nomes dos dias, da primeira letra das frases ou da primeira letra das células de tabela, e não só nesta palavra, indicando-o. É o mesmo interruptor da caixa de diálogo Correção Automática. Também repõe a palavra tal como a escreveu.
- **Opções de Correção Automática...** abre a caixa de diálogo Correção Automática.

O separador **Símbolos Matemáticos** da caixa de diálogo Correção Automática tem um interruptor, **Substituir os nomes de símbolos matemáticos à medida que escreve**, que está desativado até o ativar. Com ele ativado, uma barra invertida seguida de um nome, como \alpha, passa a ser o símbolo (α) quando escreve um espaço ou um sinal a seguir. O nome tem de começar uma palavra, por isso um caminho de pasta como C:\temp\pi fica tal como o escreveu. O separador lista todos os nomes. Quando um nome foi substituído, a opção do botão é **Parar de Substituir Nomes Matemáticos**, que desativa o interruptor. O JeffDeck e o JeffPub também os alteram; o JeffCrunch não altera nada numa célula.

O botão desaparece quando escreve, edita ou move o cursor.

## Ativar ou desativar as linhas vermelhas

Clique em **Rever > Verificar Ortografia à Medida que Escreve**. A mesma opção está em **Ficheiro > Opções > Verificação**, e é a única opção que todas as aplicações JeffOffice partilham. Aí também pode escolher ignorar palavras em MAIÚSCULAS e palavras com números, como 3.º. Ambas são ignoradas por predefinição.

## Verificar gramática à medida que escreve

O JeffWrite também procura erros gramaticais e de estilo evidentes no texto. Um problema fica com uma linha azul pontilhada por baixo. A ortografia mantém a sua linha vermelha ondulada, e uma palavra mal escrita nunca é assinalada como problema gramatical. Estes são os erros que procura:

- uma palavra repetida ("the the")
- "a" e "an" antes do som errado ("an test", "a hour")
- uma frase que começa com letra minúscula depois de um ponto
- "its" e "it's", "their" e "there", "your" e "you're", "then" e "than", e "lose" e "loose", quando as palavras à volta tornam o erro claro
- "could of" em vez de "could have"
- dois espaços seguidos dentro de uma frase
- um espaço antes de uma vírgula, de um ponto ou de outro sinal que pertença à palavra anterior
- nenhum espaço depois do fim de uma frase
- "alot", e "everyday" em vez de "every day" ("almost everyday")
- verbos que não concordam com o sujeito, em casos claros ("she don't", "they was", "it have", "everyone are", "there is many reasons")
- a forma errada de um verbo ("did went", "has went", "can't hardly", "don't have no")
- palavras trocadas ("who's car", "an affect on", "less people", "irregardless", "can't breath", "weather" em vez de "whether", "chose" em vez de "choose", "advise" em vez de "advice")
- "between you and I", "Me and him went", "more better" e "these thing"
- uma vírgula depois do ano numa data ("On June 5, 2020, we left"), uma vírgula depois de uma cidade e um estado ("in Austin, Texas, the heat") e um hífen num composto antes de um nome ("a well-known author")
- um "i" minúsculo para a palavra "I", e os dias e os meses em letra minúscula

Prefere deixar passar um erro a assinalar um texto que está certo, por isso uma frase sem linha azul não é garantia de que esteja correta.

Clique com o botão direito do rato sobre o problema. O menu indica o que está errado e depois uma ou mais sugestões. Clique numa sugestão para a colocar no texto e prima Ctrl+Z para a desfazer. **Ignorar Este Problema** remove a linha apenas deste ponto, até fechar o JeffWrite. As mesmas palavras noutro lugar mantêm a sua linha, e editar outra parte do parágrafo não a volta a pôr. **Ignorar Tudo** remove a linha de todos os problemas com esta mensagem nestas palavras.

A verificação é feita no seu próprio computador, sem ligação à internet, em segundo plano: a escrita nunca fica à espera, e um parágrafo é verificado pouco depois de parar de escrever nele. Um parágrafo é verificado até aos seus primeiros 100 000 caracteres. Um documento que exija mais verificação do que o limite deixa de ser verificado, e a barra de estado avisa uma vez; a verificação ortográfica continua a funcionar.

**Que idiomas são verificados.** A gramática só é verificada em inglês, em todas as variantes regionais (americana, britânica, canadiana, australiana e as restantes). O texto em qualquer outro idioma é verificado apenas na ortografia e não recebe marcas gramaticais. Um parágrafo é verificado no idioma que lhe estiver atribuído, e o texto sem idioma é verificado como inglês. Num parágrafo com mais de um idioma, só o inglês é verificado e o resto é ignorado. O texto que um ficheiro marca como "não verificar" também é ignorado, tal como as palavras que uma alteração controlada eliminou, o texto oculto e os resultados de campos (como os números de página). A gramática é verificada no texto do documento, e ainda não nas tabelas, nos cabeçalhos, nos rodapés e nas notas.

Para a desativar, clique em **Rever > Verificar Gramática à Medida que Escreve**. A mesma opção está em **Ficheiro > Opções > Verificação**. É uma opção única para todas as aplicações JeffOffice, e é a mesma em todas as janelas. O painel Ortografia (F7) percorre os problemas gramaticais depois da ortografia, quando esta estiver ativa.

**Escolha o que procura.** Clique em **Ficheiro > Opções > Verificação > Definições de gramática** para escolher os tipos de problemas: **Gramática** (verbos que não concordam, forma errada de um verbo, "a" e "an"), **Pontuação** (espaços, vírgulas e hífenes em excesso ou em falta), **Maiúsculas e minúsculas**, **Palavras trocadas** (palavras que soam de forma parecida), **Repetição** e **Estilo**. **Estilo** está desativado até o ativar. Serve para sugerir, e não para assinalar erros: frases com mais de 40 palavras, a voz passiva, três frases seguidas que começam pela mesma palavra e expressões prolixas ("in order to", "due to the fact that"). A escolha mantém-se quando clica em **OK** nas Opções. Aplica-se de imediato às linhas azuis e ao painel Ortografia (F7) nas janelas abertas desta aplicação, e às outras aplicações JeffOffice na próxima vez que forem iniciadas.

**O que deteta.** Erros com uma correção clara, cada um com a correção como sugestão que pode aceitar com um clique. Uma palavra que precisa de apóstrofo ("dont", "isnt", "Im", "I cant"). Palavras trocadas ("it's" e "its" antes ou depois de um nome ou de um verbo, "your" e "you're", "their" e "they're", "It is to hot" em vez de "too hot", "apart of" em vez de "a part of"). Um verbo que não concorda ou tem a forma errada ("He do not know", "There was two cars", "I seen it", "could of" e "couldn't of" em vez de "could have", "suppose to"). Um número antes de um nome no singular ("two book"). Uma expressão com uma palavra errada ("bare with me", "wreck havoc"). Palavras juntas indevidamente ("eventhough", "infront"). Uma frase que faz uma pergunta mas termina com ponto ("What do you want."), uma letra minúscula depois de um ponto de interrogação ou de exclamação, e uma palavra repetida no fim de uma linha. Com **Estilo** ativado, sugere também "anyway" em vez de "anyways" e "regarding" em vez de "in regards to". Assinala apenas casos claros, por isso deixa passar muitos erros, e pode enganar-se: quando uma sugestão não serve a sua frase, escolha Ignorar Este Problema. Não verifica os casos mais difíceis, como um verbo distante do seu sujeito.

## Idiomas

O JeffWrite verifica cada parte do texto no seu próprio idioma. Um ficheiro pode indicar em que idioma está o texto, até uma única palavra, e o JeffWrite lê essa indicação. O texto que não indica nada é verificado no idioma do próprio documento. O ficheiro indica esse idioma para o documento inteiro, e um documento novo usa inglês (Estados Unidos).

O texto num idioma para o qual o JeffWrite não tem dicionário não é verificado. Nem o texto marcado como "não verificar ortografia".

**Defina o idioma você mesmo.** Selecione o texto e clique em **Rever > Idioma > Definir Idioma de Verificação…** (ou clique no idioma na barra de estado). Escolha um idioma e clique em **OK**. Selecione **Não verificar ortografia** para deixar nomes ou códigos sem verificação. Um ficheiro .docx guarda o idioma e a marca junto com o texto.

**Deixe o JeffWrite detetá-lo à medida que escreve.** Quando faz uma pausa depois de escrever frases num idioma diferente do documento, por exemplo frases em francês num documento em inglês, o JeffWrite marca essas frases com esse idioma, e a barra de estado indica-o durante alguns segundos e depois mostra o idioma onde está o cursor. As frases que escreveu antes delas, no idioma do documento, não são alteradas. Clique em **Anular** se ele adivinhou mal: o parágrafo fica então sem alterações enquanto o documento estiver aberto. Só analisa texto que não tem idioma próprio, por isso o texto que marcou, ou que está marcado como "não verificar ortografia", nunca é alterado. Um novo parágrafo iniciado com Enter fica no idioma do documento, e se voltar ao idioma do documento depois das frases marcadas, a marca sai do que escrever. Não faz nada enquanto o Controlo de Alterações estiver ativo, e nunca altera o inglês (Estados Unidos) para inglês (Reino Unido) nem o contrário. Usa apenas os dicionários que vêm com o JeffWrite, e nada é enviado para lado nenhum. Precisa de cerca de seis palavras diferentes para decidir. O idioma não é guardado em ficheiros .rtf, e ao guardar nesse formato o JeffWrite avisa-o. Para desativar, desmarque **Detetar o idioma à medida que escreve** em **Ficheiro > Opções > Avançadas**.

Os 31 dicionários são: inglês (americano, britânico, canadiano e australiano), espanhol (21 regiões, incluindo México e Espanha), francês, alemão, italiano, neerlandês e português (Brasil e Portugal).

## O que ainda não é verificado

As linhas vermelhas aparecem no texto, nas células das tabelas e num cabeçalho, rodapé ou nota de rodapé enquanto o edita. Ainda não aparecem nas caixas de texto, mas o painel Ortografia percorre-as.

## Relacionados

- [Bem-vindo ao JeffWrite](start)
- [Imprimir](print)
