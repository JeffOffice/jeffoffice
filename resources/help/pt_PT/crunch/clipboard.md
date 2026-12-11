# Cortar, copiar e colar

<!-- keywords: cortar, copiar, colar, área de transferência, mover, duplicar, colar especial, valores, fórmulas, formatos, transpor, ignorar células em branco, somar, subtrair, multiplicar, dividir, operação, unidas, texto, tabulação, html, página web, outro programa, Esc, formigas em marcha, limite, larguras das colunas, notas, comentários, formatos de número, tudo exceto limites, imagem, mapa de bits, copiar como imagem, imagem impressa, como impresso, colar ligação, hiperligação, importação de texto, texto delimitado, soltar texto, vírgula, ponto e vírgula, csv, separador, definir colagem predefinida, colagem predefinida, largura fixa -->

**Copiar** (**{key:Copy}**) coloca uma cópia das células selecionadas na área de transferência, um espaço que o computador guarda para uma coisa de cada vez. **Colar** (**{key:Paste}**) coloca o que está na área de transferência nas células, a começar na célula selecionada. **Cortar** (**{key:Cut}**) é como copiar, mas, ao colar, as células são movidas e o local antigo fica vazio.

Um contorno tracejado em movimento mostra as células que foram copiadas ou cortadas. Prima **Esc** para retirar o contorno; as células deixam então de estar prontas para colar. As células cortadas também são libertadas se fizer qualquer outra alteração antes de as colar (escrever, inserir, anular): corte-as de novo se ainda quiser movê-las.

## Colar dentro do JeffCrunch

Vem tudo: os valores, as fórmulas, os formatos e as células unidas. Uma fórmula continua a apontar para os mesmos locais *em relação à posição em que está*. Exemplo: copie **=A1*2** da célula B1 e cole-a em B5, e passa a ser **=A5*2**. Uma parte com um sinal de dólar, como **$A$1**, mantém-se tal como está. Se selecionar um bloco que seja um número inteiro de vezes o tamanho do que copiou, a cópia é repetida até o preencher: copie uma célula, selecione vinte células, cole, e todas as vinte recebem o conteúdo.

Um número colado que seja demasiado largo para uma coluna que ainda tenha a sua primeira largura alarga a coluna.

## Cortar move células

Quando corta células e as cola, as células são mesmo movidas. Todas as fórmulas que apontavam para elas passam a apontar para a sua nova posição. Exemplo: B1 tem **=A1+A2**. Corte A1:A2 e cole em E4, e B1 passa a ser **=E4+E5**. Tudo o que estava nas células onde colou é perdido (**Anular** repõe-no), e uma fórmula que lia uma dessas células mostra **#REF!**, porque a célula que lia já não existe. Se as células cortadas forem apenas parte de uma célula unida, ou se colar sobre apenas parte de uma, nada é movido: selecione a célula unida inteira. Quando corta células para outra folha, as fórmulas continuam a ler as células que liam antes (indicam a folha). A área de transferência fica vazia depois de um corte e colagem.

## Colar Especial

**Ctrl+Alt+V**, ou a seta por baixo de **Colar** no separador Base, permite escolher o que colar:

- **Tudo**, **Fórmulas**, **Valores** ou **Formatos**. *Valores* transforma uma fórmula no número ou texto que ela mostra. As células copiadas noutro livro trazem o seu aspeto (tipos de letra, cores, preenchimentos, limites, alinhamento e formatos de número), tal como apareciam lá, para que uma tabela copiada entre dois livros tenha o mesmo aspeto nos dois. As células unidas e as formatações condicionais que estão dentro das células copiadas também vêm (uma formatação condicional abrange apenas as células copiadas e substitui as que as células onde colou já tinham). Uma que lê outra folha, ou outro livro, fica de fora, e o JeffCrunch avisa. As ligações e as notas das células copiadas também vêm, com **Tudo** (as ligações que as células onde colou tinham são substituídas). Uma ligação a um local num livro a partir do qual copiou fica de fora quando este livro não tem essa folha, e o JeffCrunch avisa. Colar **Valores** ou **Fórmulas** não traz nada disto.
- **Corresponder ao Tema de Destino**: tudo, mas as cores e os tipos de letra que vêm do tema do livro (como *Destaque 1* ou o tipo de letra do corpo) seguem o livro onde cola, em vez de manter as cores e os tipos de letra que tinham no livro de onde copiou. Exemplo: uma célula preenchida com *Destaque 1*, que é azul no primeiro livro e verde no segundo, fica verde. Quando os dois livros têm o mesmo tema, não há diferença.
- **Tudo Exceto Limites**: tudo, mas as células mantêm os limites que tinham.
- **Fórmulas e Formatos de Número**, ou **Valores e Formatos de Número**: as fórmulas (ou os valores) vêm com a forma como os números são mostrados, como percentagem ou data, mas não as cores, os tipos de letra ou os limites. As células mantêm o aspeto que tinham.
- **Larguras das Colunas**: as colunas onde cola recebem as larguras das colunas que copiou.
- **Comentários e Notas**: as notas das células copiadas são colocadas nas células onde colou. Nenhum valor de célula muda.
- Uma **operação**: **Somar**, **Subtrair**, **Multiplicar** ou **Dividir**. Os números que copiou são combinados com os números que já estão nas células. Exemplo: as células têm 10 e 20, copiou 5, e escolheu *Multiplicar*: passam a ser 50 e 100.
- **Ignorar células em branco**: as células vazias na cópia deixam as células onde caem tal como estavam.
- **Transpor**: as linhas passam a colunas e as colunas passam a linhas.

## O botão Opções de Colagem

Logo a seguir a colar células copiadas no JeffCrunch, aparece um pequeno botão **Opções de Colagem** junto à última célula colada. Clique nele para escolher outra forma de colocar as mesmas células: **Manter Formatação de Origem** (tudo), **Valores**, **Fórmulas**, **Formatação**, **Sem Limites**, **Corresponder ao Tema de Destino**, **Fórmulas e Formatação de Número**, **Valores e Formatação de Número**, **Manter Larguras das Colunas de Origem** ou **Transpor**. O JeffCrunch desfaz a colagem e refaz a operação dessa forma. A alteração conta como um só passo: um único **Anular** desfaz toda a colagem, por muitas vezes que mude de ideias. Exemplo: copie A1:B2, onde B1 é **=A1*2**, e cole em F5. Escolha **Valores** e G5 passa a conter o número 2 em vez de **=F5*2**; escolha **Manter Formatação de Origem** e a fórmula volta.

No teclado, prima a tecla **Ctrl** (a tecla **Control** num Mac) depois de colar para abrir o menu do botão, e depois use as teclas de seta e **Enter** para escolher. O botão desaparece quando altera uma célula ou outra coisa no livro, copia outra coisa, prima **Esc**, ou quando a última célula colada sai do ecrã ao deslocar (volta quando voltar a deslocar). Não é oferecido depois de um corte e colagem, nem para texto de outro programa.

## Colar Ligação, Colar como Hiperligação e Colar Importação de Texto

Há mais três opções na seta por baixo de **Colar**. Funcionam com células copiadas no mesmo livro, exceto a última.

- **Colar Ligação** coloca uma fórmula em cada célula que aponta para a célula copiada. Exemplo: copie A1:B2, selecione D4 e use **Colar Ligação**: D4 passa a ser **=Folha1!$A$1**. Quando A1 muda, D4 muda com ela. Uma célula copiada que esteja vazia mostra 0.
- **Colar como Hiperligação** coloca em cada célula as mesmas palavras que a célula copiada mostra, e transforma cada uma numa ligação para a célula copiada. Mantenha **Ctrl** premido e clique numa delas para ir a essa célula. Funciona com até 2000 células de cada vez.
- **Colar Importação de Texto** serve para texto vindo de outro programa. Abre a mesma janela que ao abrir um ficheiro de texto: indica o que separa as partes (uma vírgula, um tabulador, um espaço, um ponto e vírgula, uma barra vertical ou outra coisa), com que aspas uma parte está delimitada, a primeira linha a usar e como ler cada coluna (tal como escrita, como texto, como data, ou omitida). Algum texto tem os elementos alinhados em colunas de largura igual, com espaços entre eles. Marque **As colunas têm uma largura fixa** e indique onde começa cada coluna: cada linha é cortada nesses pontos, e os espaços à volta de cada parte são retirados. Escolha *texto* para uma coluna de códigos como 007, para que os zeros se mantenham. As partes são colocadas nas células, a começar na célula selecionada, como um único passo que pode anular.

## Texto com vírgulas, pontos e vírgulas ou colunas

Quando o texto que cola de outro programa é claramente uma tabela, o JeffCrunch abre a mesma janela que ao abrir um ficheiro de texto, para que possa verificar como o texto é separado antes de qualquer coisa ir para as células. Isto acontece apenas com **Colar** normal (**{key:Paste}**), nunca com Colar Especial ou uma das suas opções. Acontece quando o texto tem pelo menos duas linhas e nenhum tabulador, e ou todas as linhas têm o mesmo número de partes, pelo menos três, separadas por vírgulas, pontos e vírgulas ou barras, com algo em cada coluna (uma parte entre aspas pode conter uma vírgula); ou as partes estão alinhadas em colunas de largura igual, com os mesmos intervalos de espaços em todas as linhas (pelo menos três linhas e pelo menos dois intervalos). Números com separadores de milhares, como 1,234, e linhas de código ou listas que terminam em vírgula ou ponto e vírgula não são tomados como tabela. A janela começa com a forma como foi detetado que o texto está separado. Se os números tiverem vírgulas e as partes estiverem separadas por pontos e vírgulas, a vírgula é o separador decimal. Clique em **OK** para colocar as partes, ou em **Cancelar** para não colocar nada.

Exemplo: copie estas linhas de um correio eletrónico.

    name,qty,price
    Apple,12,1.50
    Pear,3,0.25

Cole-as com uma terceira coluna, como um preço, e a janela mostra três colunas, com **Vírgula** marcada. Uma frase numa só linha, linhas com números diferentes de vírgulas, ou apenas duas partes por linha são coladas como palavras, sem janela. O texto com tabuladores vai diretamente para as células, como sempre. Para abrir a janela para qualquer texto, escolha **Colar Importação de Texto** (acima).

O mesmo acontece quando arrasta texto de outro programa e o larga na grelha: entra na célula selecionada. Um largar em qualquer outro ponto da janela não faz nada.

## Definir Colagem Predefinida

**Definir Colagem Predefinida** é a última opção na seta por baixo de **Colar**. Decide o que o botão **Colar** e **{key:Paste}** colocam quando copiou células: tudo (no início), ou apenas os valores, apenas as fórmulas, apenas a formatação, e assim por diante. Exemplo: escolha *Valores*, e uma fórmula copiada passa a ser o número que mostra. A escolha fica memorizada para a próxima vez. Não altera o **Colar Especial** nem as opções do menu, e o texto de outros programas é colado tal como está. Escolha *Tudo* para voltar ao início.

A mesma escolha está na página **Edição** de **Opções**, em duas caixas: uma para as células copiadas neste livro, e outra para as células copiadas noutro livro. Até escolher uma para outro livro, segue a primeira.

## O menu Colar e as imagens

A seta por baixo de **Colar** lista as opções habituais, e também **Sem Limites**, **Corresponder ao Tema de Destino**, **Fórmulas e Formatação de Número**, **Valores e Formatação de Número**, **Manter Larguras das Colunas de Origem** e **Comentários e Notas**. São as mesmas opções de Colar Especial, com um clique cada.

A seta ao lado de **Copiar** tem **Copiar como Imagem** e **Copiar como Mapa de Bits**. Cada uma coloca na área de transferência uma imagem das células selecionadas, desenhada como as vê, com as linhas de grelha. Um mapa de bits tem o tamanho do ecrã. Uma imagem tem o dobro dos pontos, por isso mantém-se nítida quando é ampliada. **Copiar como Imagem Impressa** desenha as células tal como o papel as mostraria: as linhas de grelha só aparecem se a configuração da página as imprimir. Cole-a no JeffWrite ou no JeffDeck como imagem. Se as células não couberem numa só imagem, selecione menos.

## Entre programas

Quando copia, o JeffCrunch coloca também as células na área de transferência como texto (células separadas por tabuladores, uma linha por linha) e como tabela para páginas Web, para que outros programas as possam usar. Quando cola algo que não veio do JeffCrunch, texto com tabuladores, ou uma tabela de uma página Web ou de outra folha de cálculo, cada parte vai para a sua própria célula e é lida como se a tivesse escrito: números, datas e fórmulas que começam com um sinal de igual. Copiar de outro livro aberto no JeffCrunch traz os valores, as fórmulas e o aspeto das células (formatos de número, tipos de letra, preenchimentos, limites e alinhamento). Cole-os no JeffDeck ou no JeffPub, e ficam como uma tabela que mantém os tipos de letra, os sombreados, os limites e os números tal como são mostrados (veja Colar células como tabela na respetiva Ajuda).

## O que não pode ser colado

O JeffCrunch avisa e não altera nada quando a colagem atingiria parte de uma **fórmula matricial**, sobre a linha com os nomes das colunas de uma **tabela**, em células bloqueadas de uma **folha protegida**, para lá do fim da folha, ou em mais de 100 000 células. Uma **fórmula matricial** inteira pode ser cortada e movida (selecione todas as suas células); parte dela, uma tabela de dados ou a linha de nomes de uma tabela não podem.

## O painel Área de Transferência

O painel Área de Transferência memoriza as últimas 24 coisas que copiou ou cortou neste programa, para que possa colar uma mais antiga sem a copiar de novo. Clique na pequena seta no canto do grupo **Área de Transferência** no separador **Base** (ou prima **Alt**, depois **H**, depois **FO**) para o abrir. Um painel aparece ao lado da página.

Cada item mostra uma pequena antevisão e que tipo de coisa é: texto, texto formatado, células, uma imagem, formas ou diapositivos. O mais recente está no topo. Clique num item para o colar onde estiver o cursor ou a seleção. Cola-se como qualquer outra colagem: um passo de **Anular** desfaz-a, e o botão Opções de Colagem aparece como habitualmente.

- **Colar Tudo** cola todos os itens, do mais antigo para o mais recente, para que fiquem na ordem em que os copiou.
- **Eliminar** remove o item escolhido. **Limpar Tudo** remove todos.
- O painel só recolhe enquanto estiver aberto. Para continuar a recolher depois de o fechar, marque **Continuar a recolher quando este painel for fechado**. A escolha fica memorizada, e a recolha começa quando o programa arranca, antes de abrir o painel.
- Para recolher também o que copia noutros programas, marque **Recolher também o que é copiado noutros programas**. Só texto simples e imagens são guardados, e isto recomeça desligado sempre que abre o programa. Com esta opção ativa, uma cópia feita noutro programa é lida por completo antes de este programa decidir se a guarda, por isso uma cópia muito grande pode fazer este programa parar por um momento e usar tanta memória quanto o tamanho da cópia. Só uma forma dela é lida: o seu texto, quando tem texto, caso contrário uma imagem. Com esta opção desligada, nada copiado noutros programas é lido.

Os itens são guardados apenas na memória do programa. Nada é gravado num ficheiro, e a lista é esvaziada quando fecha a última janela do programa. Um item mantém-se na lista depois de o documento de onde veio ser fechado. Um item maior do que 8 MB não é guardado, e o painel avisa quando isso acontece; uma imagem conta 4 bytes por cada ponto (píxel), por isso uma imagem com mais de cerca de 2 milhões de píxeis é demasiado grande. Todos os itens juntos são limitados a 64 MB, e os mais antigos saem primeiro. Qualquer coisa que um gestor de palavras-passe marque como secreta nunca é guardada.
