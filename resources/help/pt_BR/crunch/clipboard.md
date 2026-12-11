# Recortar, copiar e colar

<!-- keywords: recortar, copiar, colar, área de transferência, mover, duplicar, colar especial, valores, fórmulas, formatos, transpor, ignorar em branco, somar, subtrair, multiplicar, dividir, operação, mesclada, texto, tabulação, html, página da web, outro programa, Esc, bordas, larguras de coluna, anotações, comentários, formatos de número, todas exceto bordas, imagem, bitmap, copiar como imagem, imagem impressa, como impresso, colar vínculo, hiperlink, importação de texto, texto delimitado, soltar texto, vírgula, ponto e vírgula, csv, separador, definir colagem padrão, colagem padrão, largura fixa -->

**Copiar** (**{key:Copy}**) coloca uma cópia das células selecionadas na área de transferência, um espaço que o computador mantém para uma coisa de cada vez. **Colar** (**{key:Paste}**) coloca o conteúdo da área de transferência nas células, a partir da célula selecionada. **Recortar** (**{key:Cut}**) funciona como copiar, mas, ao colar, as células são movidas e o local original fica vazio.

Uma borda tracejada em movimento mostra as células copiadas ou recortadas. Pressione **Esc** para remover a borda; as células então deixam de estar prontas para colar. As células recortadas também são liberadas quando você faz outra alteração antes de colá-las (digitar, inserir, desfazer): recorte-as novamente se ainda quiser movê-las.

## Colar dentro do JeffCrunch

Tudo é trazido: os valores, as fórmulas, os formatos e as células mescladas. Uma fórmula continua apontando para os mesmos lugares *em relação à sua posição*. Exemplo: copie **=A1*2** de B1 e cole em B5, e ela passa a ser **=A5*2**. Uma parte com cifrão, como **$A$1**, permanece como está. Se você selecionar um bloco que seja um número inteiro de vezes o tamanho do que foi copiado, a cópia se repete até preenchê-lo: copie uma célula, selecione vinte células, cole, e todas as vinte recebem o conteúdo.

Um número colado que seja largo demais para uma coluna que ainda tem sua primeira largura amplia a coluna.

## Recortar move células

Quando você recorta células e as cola, elas realmente se movem. Toda fórmula que apontava para elas passa a apontar para elas no novo lugar. Exemplo: B1 tem **=A1+A2**. Recorte A1:A2 e cole em E4, e B1 passa a ser **=E4+E5**. O que estava nas células sobre as quais você colou desaparece (**Desfazer** o traz de volta), e uma fórmula que lia uma dessas células mostra **#REF!**, porque a célula que ela lia não existe mais. Se as células recortadas forem apenas parte de uma célula mesclada, ou se você colar sobre apenas parte de uma delas, nada é movido: selecione a célula mesclada inteira. Quando você recorta células para outra planilha, as fórmulas continuam lendo as células que liam antes (elas indicam a planilha). A área de transferência é esvaziada depois de um recorte e colagem.

## Colar Especial

**Ctrl+Alt+V**, ou a seta sob **Colar** na guia Página Inicial, permite escolher o que colar:

- **Tudo**, **Fórmulas**, **Valores** ou **Formatos**. *Valores* transforma uma fórmula no número ou texto que ela mostra. Células copiadas de outra pasta de trabalho trazem sua aparência (fontes, cores, preenchimentos, bordas, alinhamento e formatos de número), como apareciam ali, para que uma tabela copiada entre duas pastas de trabalho fique igual nas duas. Células mescladas e formatações condicionais que estão dentro das células copiadas também vêm (uma formatação condicional cobre apenas as células copiadas e substitui as que existiam nas células onde você colou). Uma que lê outra planilha ou outra pasta de trabalho é deixada de fora, e o JeffCrunch avisa você. Os vínculos e as anotações das células copiadas também vêm, com **Tudo** (os vínculos que as células de destino tinham são substituídos). Um vínculo para um local em uma pasta de trabalho da qual você copiou é deixado de fora quando esta pasta de trabalho não tem essa planilha, e o JeffCrunch avisa você. Colar **Valores** ou **Fórmulas** não traz nada disso.
- **Correspондер ao Tema de Destino**: tudo, mas as cores e fontes que vêm do tema da pasta de trabalho (como *Ênfase 1* ou a fonte do corpo) passam a seguir a pasta de trabalho em que você cola, em vez de manter as cores e fontes que mostravam na pasta de trabalho de origem. Exemplo: uma célula preenchida com *Ênfase 1*, que é azul na primeira pasta de trabalho e verde na segunda, fica verde. Quando as duas pastas de trabalho têm o mesmo tema, não faz diferença.
- **Todas Exceto Bordas**: tudo, mas as células mantêm as bordas que tinham.
- **Fórmulas e Formatos de Número**, ou **Valores e Formatos de Número**: as fórmulas (ou os valores) vêm com a forma como os números são exibidos, como porcentagem ou data, mas não as cores, fontes ou bordas. As células mantêm a aparência que tinham.
- **Larguras de Coluna**: as colunas em que você cola recebem as larguras das colunas copiadas.
- **Comentários e Anotações**: as anotações das células copiadas são colocadas nas células em que você cola. Nenhum valor de célula muda.
- Uma **operação**: **Somar**, **Subtrair**, **Multiplicar** ou **Dividir**. Os números copiados são combinados com os números que já estão nas células. Exemplo: as células contêm 10 e 20, você copiou 5 e escolheu *Multiplicar*: elas passam a ser 50 e 100.
- **Ignorar em branco**: células vazias na cópia deixam as células de destino como estavam.
- **Transpor**: linhas viram colunas e colunas viram linhas.

## O botão Opções de Colagem

Logo depois de colar células copiadas no JeffCrunch, um pequeno botão **Opções de Colagem** aparece junto da última célula colada. Clique nele para escolher outra forma de colocar as mesmas células: **Manter Formatação da Origem** (tudo), **Valores**, **Fórmulas**, **Formatação**, **Sem Bordas**, **Corresponder ao Tema de Destino**, **Fórmulas e Formatos de Número**, **Valores e Formatos de Número**, **Manter Larguras de Coluna da Origem** ou **Transpor**. O JeffCrunch desfaz a colagem e a refaz desse jeito. A mudança é uma única etapa: um único **Desfazer** desfaz a colagem inteira, não importa quantas vezes você mude de ideia. Exemplo: copie A1:B2, em que B1 é **=A1*2**, e cole em F5. Escolha **Valores** e G5 passa a conter o número 2 em vez de **=F5*2**; escolha **Manter Formatação da Origem** e a fórmula volta.

Pelo teclado, toque na tecla **Ctrl** (a tecla **Control** em um Mac) depois de uma colagem para abrir o menu do botão, e então use as setas e **Enter** para escolher. O botão some quando você altera uma célula ou qualquer outra coisa na pasta de trabalho, copia outra coisa, pressiona **Esc** ou rola a última célula colada para fora da tela (ele volta quando você rola de volta). Ele não é oferecido depois de recortar e colar, nem para texto de outro programa.

## Colar Vínculo, Colar como Hiperlink e Colar Importação de Texto

Três outras opções estão na seta sob **Colar**. Elas funcionam com células copiadas na mesma pasta de trabalho, exceto a última.

- **Colar Vínculo** coloca em cada célula uma fórmula que aponta para a célula copiada. Exemplo: copie A1:B2, selecione D4 e use **Colar Vínculo**: D4 passa a ser **=Planilha1!$A$1**. Quando A1 muda, D4 muda junto. Uma célula copiada que está vazia mostra 0.
- **Colar como Hiperlink** coloca nas células as mesmas palavras que a célula copiada mostra, e transforma cada uma em um link para a célula copiada. Mantenha **Ctrl** pressionado e clique em uma delas para ir até essa célula. Funciona com até 2.000 células por vez.
- **Colar Importação de Texto** serve para texto de outro programa. Abre a mesma janela de abertura de arquivo de texto: você informa o que separa os pedaços (vírgula, tabulação, espaço, ponto e vírgula, barra vertical ou outro caractere), o que delimita um pedaço (aspas), a primeira linha a usar e como ler cada coluna (como digitada, como texto, como data ou ignorada). Alguns textos alinham seus pedaços em colunas de mesma largura, com espaços entre elas. Marque **As colunas têm largura fixa** e indique onde começa cada coluna: cada linha é cortada nesses pontos, e os espaços em volta de cada pedaço são removidos. Escolha *texto* para uma coluna de códigos, como 007, para que os zeros sejam mantidos. Os pedaços são colocados nas células, a partir da célula selecionada, em uma única etapa que pode ser desfeita.

## Texto com vírgulas, ponto e vírgula ou colunas

Quando o texto que você cola de outro programa é claramente uma tabela, o JeffCrunch abre a mesma janela de abertura de arquivo de texto, para que você confira como ele está separado antes de qualquer coisa ir para as células. Isso acontece apenas com **Colar** comum (**{key:Paste}**), nunca com **Colar Especial** ou uma de suas opções. Acontece quando o texto tem pelo menos duas linhas e nenhuma tabulação, e ou todas as linhas têm o mesmo número de pedaços, pelo menos três, separados por vírgulas, ponto e vírgula ou barras, com algo em cada coluna (um pedaço entre aspas pode conter vírgula); ou os pedaços estão alinhados em colunas de mesma largura, com os mesmos espaçamentos em todas as linhas (pelo menos três linhas e pelo menos dois espaçamentos). Números com separador de milhar, como 1.234, e linhas de código ou listas que terminam em vírgula ou ponto e vírgula não são tomados como tabela. A janela começa com a forma de separação que foi identificada no texto. Se os números tiverem vírgulas e os pedaços forem separados por ponto e vírgula, a vírgula é o separador decimal. Clique em **OK** para colocar os pedaços, ou em **Cancelar** para não colocar nada.

Exemplo: copie estas linhas de um e-mail.

    nome,qtd,preço
    Maçã,12,1.50
    Pera,3,0.25

Cole-as com uma terceira coluna, como um preço, e a janela mostra três colunas, com **Vírgula** marcada. Uma frase em uma só linha, linhas com quantidades diferentes de vírgulas ou com apenas dois pedaços por linha são coladas como palavras, sem janela. Texto com tabulações vai direto para as células, como sempre foi. Para abrir a janela para qualquer texto, escolha **Colar Importação de Texto** (acima).

O mesmo acontece quando você arrasta texto de outro programa e o solta na grade: ele entra na célula selecionada. Uma soltura em qualquer outro lugar da janela não faz nada.

## Definir Colagem Padrão

**Definir Colagem Padrão** é a última opção na seta sob **Colar**. Ela decide o que o botão **Colar** e **{key:Paste}** colocam quando você copiou células: tudo (no início), ou só os valores, só as fórmulas, só a formatação e assim por diante. Exemplo: escolha *Valores*, e uma fórmula copiada chega como o número que mostra. A escolha fica guardada para a próxima vez. Ela não altera **Colar Especial** nem as opções do menu, e o texto de outros programas é colado como está. Escolha *Tudo* para voltar ao normal.

A mesma escolha está na página **Edição** de **Opções**, em duas caixas: uma para células copiadas nesta pasta de trabalho e outra para células copiadas em outra pasta de trabalho. Até você escolher uma para outra pasta de trabalho, ela segue a primeira.

## O menu Colar e imagens

A seta sob **Colar** lista as opções habituais e também **Sem Bordas**, **Corresponder ao Tema de Destino**, **Fórmulas e Formatos de Número**, **Valores e Formatos de Número**, **Manter Larguras de Coluna da Origem** e **Comentários e Anotações**. São as mesmas opções do Colar Especial, um clique cada.

A seta ao lado de **Copiar** tem **Copiar como Imagem** e **Copiar como Bitmap**. Cada uma coloca na área de transferência uma imagem das células selecionadas, desenhada como você as vê, com as linhas de grade. Um bitmap tem o tamanho da tela. Uma imagem tem o dobro de pontos, por isso continua nítida quando ampliada. **Copiar como Imagem Impressa** desenha as células como o papel as mostraria: as linhas de grade aparecem apenas se a configuração de página as imprimir. Cole no JeffWrite ou no JeffDeck como imagem. Se as células não couberem em uma imagem, selecione menos células.

## Entre programas

Quando você copia, o JeffCrunch também coloca as células na área de transferência como texto (células separadas por tabulações, uma linha por registro) e como tabela para páginas da web, para que outros programas possam recebê-las. Quando você cola algo que não veio do JeffCrunch, texto com tabulações ou uma tabela de uma página da web ou de outra planilha, cada pedaço vai para a sua própria célula e é lido como se você o tivesse digitado: números, datas e fórmulas que começam com sinal de igual. Copiar de outra pasta de trabalho aberta no JeffCrunch traz valores, fórmulas e a aparência das células (formatos de número, fontes, preenchimentos, bordas e alinhamento). Cole-as no JeffDeck ou no JeffPub, e elas entram como uma tabela que mantém as fontes, os sombreamentos, as bordas e os números como são exibidos (veja **Colar células como tabela** na Ajuda deles).

## O que não pode ser colado

O JeffCrunch informa e não altera nada quando a colagem atingiria parte de uma **fórmula de matriz**, a linha de nomes de colunas de uma **tabela**, células bloqueadas de uma **planilha protegida**, além do fim da planilha ou em mais de 100.000 células. Uma **fórmula de matriz** inteira pode ser recortada e movida (selecione todas as suas células); parte dela, uma tabela de dados ou a linha de nomes de uma tabela não podem.

## O painel Área de Transferência

O painel Área de Transferência guarda as últimas 24 coisas que você copiou ou recortou neste programa, para que você possa colar uma mais antiga sem copiá-la de novo. Clique na pequena seta no canto do grupo **Área de Transferência** na guia **Página Inicial** (ou pressione **Alt**, depois **H**, depois **FO**) para abri-lo. Um painel aparece ao lado da página.

Cada item mostra uma pequena prévia e o tipo de conteúdo: texto, texto formatado, células, uma imagem, formas ou slides. O mais recente fica no topo. Clique em um item para colá-lo onde estiverem o cursor ou a seleção. Ele é colado como qualquer outra colagem: uma etapa de **Desfazer** o desfaz, e o botão Opções de Colagem aparece como de costume.

- **Colar Tudo** cola todos os itens, do mais antigo para o mais recente, para que apareçam na ordem em que você os copiou.
- **Excluir** remove o item escolhido. **Limpar Tudo** remove todos.
- O painel só coleta enquanto está aberto. Para continuar coletando depois de fechá-lo, marque **Continuar coletando quando este painel for fechado**. A escolha fica guardada, e a coleta começa quando o programa é iniciado, antes de você abrir o painel.
- Para coletar também o que você copia em outros programas, marque **Coletar também o que for copiado em outros programas**. Só texto simples e imagens são guardados, e essa opção é desligada de novo toda vez que você abre o programa. Com ela ativada, uma cópia feita em outro programa é lida por completo antes que este programa decida se a guarda, de modo que uma cópia muito grande pode fazer este programa pausar por um instante e usar tanta memória quanto o tamanho da cópia. Só uma forma dela é lida: seu texto, quando há texto, caso contrário uma imagem. Com a opção desligada, nada copiado em outros programas é lido.

Os itens são mantidos apenas na memória do programa. Nada é salvo em arquivo, e a lista é esvaziada quando você fecha a última janela do programa. Um item permanece na lista mesmo depois de o documento de origem ser fechado. Um item maior que 8 MB não é guardado, e o painel avisa quando isso acontece; uma imagem conta 4 bytes por ponto (pixel), de modo que uma imagem com mais de cerca de 2 milhões de pixels é grande demais. Todos os itens juntos são limitados a 64 MB, e os mais antigos saem primeiro. Qualquer coisa que um gerenciador de senhas marque como secreta nunca é guardada.
