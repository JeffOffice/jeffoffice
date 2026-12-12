# Alterar maiúsculas e minúsculas, ordenar e colar de outras formas

<!-- keywords: botão opções de colagem, recortar e colar inteligente, espaços ao colar, linha horizontal, régua, mostrar formatação, inspetor de estilos, shift+f1, tabulações, posições de tabulação, barra de tabulação, carácter de barra, posições de tabulação predefinidas, distância de tabulação, carácter de preenchimento, manter com o seguinte, manter linhas juntas, quebra de página antes, linhas isoladas, órfãs, nível de contorno, quebras de linha e de página, alterar maiúsculas e minúsculas, maiúsculas, minúsculas, maiúscula inicial, capitalizar, inverter maiúsculas, shift+f3, ordenar, ordenar parágrafos, alfabética, ordem, colar, colar especial, continuar lista, nova lista, unir lista, aninhar tabela, células da folha de cálculo, manter apenas texto, unir formatação, rtf, texto formatado, texto enriquecido, arrastar texto, texto sem formatação, imagem, área de transferência -->

Estas ferramentas estão no separador **Base**. Atuam sobre o texto que seleciona.

## Alterar as maiúsculas e minúsculas das letras

As **maiúsculas e minúsculas** de uma letra indicam se é uma letra maiúscula (A) ou minúscula (a).

1. Selecione o texto. Se não selecionar nada, o JeffWrite altera a palavra onde está o cursor.
2. No grupo **Tipo de Letra**, clique em **Alterar Maiúsculas/Minúsculas**.
3. Escolha uma opção:
   - **Maiúscula inicial da frase** põe em maiúscula a primeira letra de cada frase. As restantes ficam em minúsculas.
   - **minúsculas** põe todas as letras em minúsculas.
   - **MAIÚSCULAS** põe todas as letras em maiúsculas.
   - **Maiúscula Inicial das Palavras** põe em maiúscula a primeira letra de cada palavra.
   - **aLTERNAR mAIÚSCULAS** transforma cada maiúscula em minúscula, e cada minúscula em maiúscula.

Prima **Shift+F3** para percorrer três destas opções por ordem: **Maiúscula Inicial das Palavras**, depois **MAIÚSCULAS**, depois **minúsculas**.

O aspeto das letras mantém-se. O negrito continua a ser negrito. Prima **Ctrl+Z** para anular a alteração num só passo. Se o Controlo de Alterações estiver ativado, a alteração aparece como uma eliminação e uma inserção.

## Ordenar parágrafos

Ordenar coloca os parágrafos por ordem, como de A a Z. Use para uma lista de nomes ou para linhas de uma tabela feita com tabulações ou vírgulas.

1. Selecione dois ou mais parágrafos.
2. No grupo **Parágrafo**, clique em **Ordenar**.
3. Escolha o critério de ordenação. Cada escolha tem um **campo**, um **tipo** e uma **ordem**.
   - O **campo** é uma parte do parágrafo. O campo 1 é a primeira parte. Digamos que as partes estão separadas por vírgulas ou tabulações, na caixa abaixo das chaves. Se o deixar como **Parágrafos**, o parágrafo inteiro é o único campo.
   - O **tipo** é **Texto**, **Número** ou **Data**. Um número ordena-se pelo seu valor, por isso 9 vem antes de 10.
   - A **ordem** é **Crescente** (de A a Z, do menor para o maior, do mais antigo para o mais recente) ou **Decrescente**.
4. Use **Depois por** para desempatar.
5. Marque **O primeiro parágrafo é um cabeçalho** para o deixar no lugar.
6. Clique em **OK**.

Cada parágrafo mantém o seu próprio aspeto. Enquanto o Controlo de Alterações estiver ativado, a ordenação é feita como de costume, sem registo, e a barra de estado indica que não foi registada como alteração controlada. Não é possível ordenar as linhas de uma tabela que tenha uma linha inserida ou eliminada: aceite ou rejeite primeiro essas alterações.

## Colar de outras formas

Clique na pequena seta por baixo de **Colar** para ver mais opções:

- Quando o texto vem de outro programa que coloca texto formatado (RTF) na área de transferência, **Ctrl+V** mantém o seu aspeto: tipos de letra, tamanhos, cores, negrito, listas, tabelas, ligações e imagens. Se o programa não deu texto formatado, o JeffWrite usa a forma de página Web (HTML) e, depois, apenas as palavras. Texto formatado com mais de 16 MB não é lido, e a colagem usa a forma seguinte. Arrastar texto formatado de outro programa para a página faz o mesmo.
- **Unir Formatação** cola o texto com o aspeto do local para onde vai. Só o negrito, o itálico, o sublinhado e o rasurado são mantidos.
- **Manter Apenas Texto** cola as palavras sem qualquer aspeto.
- **Imagem** cola uma imagem da área de transferência. Fica desativada quando a área de transferência não tem nenhuma imagem.
- **Colar Especial** (**Ctrl+Alt+V**) lista todas as formas como a área de transferência pode ser colada neste momento, e permite escolher uma, como **Texto formatado (RTF)**, **Texto sem formatação** ou **HTML**.

Uma opção fica desativada quando a área de transferência não tem nada que possa usar.

Logo após colar, aparece um pequeno botão **Opções de Colagem** junto ao cursor. Clique nele para escolher **Manter Formatação de Origem**, **Unir Formatação** ou **Manter Apenas Texto**. O JeffWrite desfaz a colagem e refaz-na dessa forma. A alteração é um só passo: um único **Anular** desfaz toda a colagem, por mais vezes que mude de ideias. Pelo teclado, prima a tecla **Ctrl** (a tecla **Control** num Mac) depois de colar para abrir o menu do botão e, depois, use as teclas de seta e **Enter** para escolher. O botão desaparece assim que escrever, mover o cursor ou premir **Esc**, e não é oferecido num documento que não possa alterar.

**Definir Colagem Predefinida** está na página **Avançadas** de **Opções**. Tem uma caixa para colar dentro do mesmo documento, outra para colar entre documentos e outra para colar de outros programas. Cada uma pode ser **Manter Formatação de Origem** (como era antes), **Unir Formatação** ou **Manter Apenas Texto**, e **Colar** (**{key:Paste}**) faz o que estiver definido para a origem do conteúdo. Exemplo: defina a colagem de outros programas como **Manter Apenas Texto**, e as palavras copiadas de uma página Web ficam com a formatação do local onde são colocadas. Pode sempre escolher outra forma para uma colagem específica com o botão **Opções de Colagem**.

Mais duas caixas nessa página definem o que **Colar** faz com itens de lista colados junto a uma lista (**Como chegam**, **Continuar Lista**, **Nova Lista** ou **Unir Lista**) e com células de folha de cálculo (**Com o seu aspeto**, **Como palavras**, **Tabela**, **Aninhar Tabela**, **Unir Tabela**, **Inserir como Novas Linhas** ou **Substituir Células**). Uma escolha só é usada quando se aplica: **Aninhar Tabela** com o cursor fora de uma tabela, por exemplo, cola as células com o seu aspeto. Se escolheu **Como palavras** nessa caixa, as células de folha de cálculo são sempre coladas como palavras, com tabulações entre as células.

Quando a colagem trouxe parágrafos de lista junto a uma lista, o botão também oferece **Continuar Lista** (a numeração continua a partir da lista ao lado), **Nova Lista** (a numeração recomeça em 1) e **Unir Lista** (os itens juntam-se à lista ao lado e tomam o seu aspeto). O **Ctrl+V** simples coloca os itens como chegaram, e uma escolha altera isso. As mesmas opções são comandos no menu Colar do separador Base e em **Colar Especial**, por isso também estão acessíveis pelo teclado.

Quando a área de transferência tem células de folha de cálculo (copiadas do JeffCrunch ou de outro programa como tabela ou como linhas com tabulações entre as células), o **Ctrl+V** simples cola-as como uma tabela com o aspeto que as células tinham: os tipos de letra, tamanhos, cores, sombreados, limites e alinhamento de cada célula, as células unidas e as larguras das colunas, quando o outro programa as indica. A tabela nunca é mais larga do que o local onde fica (a área de texto da página, ou uma coluna de uma página com colunas), e as tabelas largas são reduzidas com as colunas nas mesmas proporções. Uma imagem numa célula é omitida, e uma mensagem informa disso. Fora de uma tabela, o botão oferece então **Manter Formatação de Origem** (a tabela como chegou), **Corresponder ao Estilo da Tabela de Destino** (as palavras no estilo de tabela do seu documento), **Unir Formatação** (as palavras, com o negrito e as ligações, e sem tabela) e **Manter Apenas Texto** (as palavras com tabulações entre elas); **Colar Especial** lista as mesmas opções. Num cabeçalho, num rodapé ou numa nota, que não contêm tabelas, as células chegam como palavras, uma linha por parágrafo, com tabulações entre as células. O texto formatado de um processador de texto, que traz o seu próprio RTF com a tabela, é lido primeiro a partir desse RTF. Com o cursor dentro de uma tabela, o **Ctrl+V** simples cola as palavras, e as opções abaixo colocam as células como células. Uma página Web com texto e uma tabela é colada como palavras e como tabela, com todas as palavras das suas células; uma demasiado grande para ser uma tabela é colada como palavras, e uma mensagem informa disso. Com o cursor dentro de uma tabela, o botão oferece **Aninhar Tabela** (uma tabela dentro da célula), **Unir Tabela** (as células juntam-se à tabela, que recebe as colunas de que precisa), **Inserir como Novas Linhas**, **Inserir como Novas Colunas** (as células ficam em novas colunas depois da célula do cursor, a partir da sua linha para baixo; uma tabela pode ter no máximo 256 colunas e 50 000 células, e a operação é recusada, com uma mensagem, quando uma célula unida atravessa o local destinado às colunas) e **Substituir Células** (as células substituem as da tabela, a partir da célula do cursor). Uma tabela colada tem no máximo 500 linhas e 63 colunas, e as tabelas de uma página no máximo 31 500 células; uma célula de células coladas com a opção **Tabela** tem no máximo 4000 carateres, e o que exceder fica de fora, com uma mensagem a informar. Uma tabela dentro de outra pode ter no máximo 8 níveis de profundidade, e uma tabela aninhada cujas colunas ficariam demasiado estreitas para a célula é recusada. Cada colagem é um só passo: Anular desfaz tudo, e Refazer volta a colocá-lo.

**A colagem inteligente e o recorte** mantêm os espaços corretos ao mover palavras. Se recortar palavras inteiras que estão entre dois espaços, o JeffWrite também retira um desses espaços, para não ficar com dois espaços seguidos. Se colar uma palavra encostada a outra, acrescenta um espaço entre elas. Não altera o interior de uma palavra. Para o desativar, clique em **Ficheiro > Opções > Avançadas** e desmarque **Recortar e colar inteligente**.

## Quebras de linha e de página, e tabulações

Clique no pequeno botão no canto do grupo **Parágrafo** para abrir a caixa **Parágrafo**. Por baixo das opções de espaçamento estão estas:

- **Controlo de linhas isoladas e órfãs** impede que uma linha sozinha de um parágrafo fique isolada no topo ou na base de uma página.
- **Manter com o seguinte** mantém o parágrafo na mesma página que o seguinte. Use para um título.
- **Manter linhas juntas** mantém todas as linhas do parágrafo numa só página.
- **Suprimir números de linha** deixa este parágrafo de fora quando as páginas numeram as suas linhas (veja Esquema > Números de Linha).
- **Quebra de página antes** começa o parágrafo numa nova página.
- **Não hifenizar** impede que as palavras do parágrafo sejam divididas com um hífen no fim de uma linha.
- **Não adicionar espaço entre parágrafos do mesmo estilo** remove o espaço entre dois parágrafos que têm o mesmo estilo.
- **Nível de contorno** indica onde está o parágrafo no contorno do documento: **Texto normal**, ou um nível de 1 a 9.

Clique em **Tabulações** na caixa para definir posições de tabulação. Uma posição de tabulação é um sítio para onde o texto salta quando prime **Tab**. Escreva a sua posição, escolha como o texto se alinha ali (à esquerda, ao centro, à direita ou decimal) e escolha um carácter de preenchimento. Um carácter de preenchimento é a fila de pontos, traços ou uma linha que preenche o espaço antes da posição. Clique em **Definir** para a acrescentar. Para remover uma, selecione-a na lista e clique em **Limpar**. **Limpar Tudo** remove todas.

Escolha **Barra** para definir uma barra. Uma barra não interrompe o texto. Desenha uma linha fina e vertical, de cima a baixo, nesse ponto em todas as linhas do parágrafo. É uma forma de pôr um separador entre colunas de texto. Uma barra não tem carácter de preenchimento. A régua não mostra as barras. Um parágrafo mantém até 64 barras. Ainda não: num parágrafo que se lê da direita para a esquerda, as barras continuam a ser medidas a partir da margem esquerda. Defina e limpe-as na caixa **Tabulações**.

**Posições de tabulação predefinidas** é a distância entre as posições que um parágrafo recebe quando não tem nenhuma própria, e para além da última que tem. A distância habitual é de meia polegada, ou seja, 1,25 cm. Esta definição aplica-se ao documento inteiro, e não apenas ao parágrafo onde está. A nova distância aplica-se a todos os parágrafos assim que clicar em **OK**.

## Limites e sombreado para parágrafos

Selecione um ou mais parágrafos. No grupo **Parágrafo**, o botão **Limites** tem as escolhas rápidas: **Limite Inferior**, **Limite Superior**, **Limite Esquerdo**, **Limite Direito**, **Todos os Limites** e **Sem Limites**. Uma escolha rápida desenha uma única linha, com meio ponto de espessura, a um ponto do texto. Uma escolha para um lado deixa os outros lados como estavam.

**Limites e Sombreado**, no fim dessa lista, abre uma caixa. Marque os lados que recebem uma linha, ou clique em **Caixa** ou **Nenhum**. Marque **Entre** para pôr uma linha entre os parágrafos selecionados que têm os mesmos limites. Depois escolha o **Estilo** (simples, duplo, grosso, pontilhado, tracejado, traços curtos, traço-ponto ou traço-ponto-ponto), a **Espessura**, a **Cor** e a **Distância do texto**. **Sombreado** preenche os parágrafos com uma cor. O botão **Sombreado**, ao lado de **Limites**, define apenas o preenchimento, com as mesmas cores de **Cor do tipo de letra**.

As linhas e o preenchimento são um só passo que **Anular** desfaz, e mantêm-se ao guardar um ficheiro .docx ou .odt. Se um parágrafo veio de um ficheiro com limite ou preenchimento próprio, a sua escolha substitui-os.

## Desenhar uma linha horizontal

Clique em **Linha Horizontal** no grupo **Parágrafo**. O JeffWrite acrescenta um parágrafo próprio com uma linha fina por baixo, depois do parágrafo onde está o cursor. O cursor passa para um parágrafo simples abaixo da linha. Para retirar a linha, selecione o seu parágrafo e elimine-o.

## Ver o que está definido onde está o cursor

Prima **Shift+F1**, ou use **Mostrar Formatação**. Uma caixa lista os estilos, o tipo de letra, o tamanho, o aspeto das letras, a cor, e o alinhamento, os avanços e o espaçamento do parágrafo no cursor. Apenas os mostra. Para os alterar, use as caixas **Tipo de Letra** e **Parágrafo**.

## O painel Área de Transferência

O painel Área de Transferência guarda os últimos 24 itens que copiou ou recortou neste programa, para poder colar um mais antigo sem o copiar de novo. Clique na pequena seta no canto do grupo **Área de Transferência** no separador **Base** (ou prima **Alt**, depois **H**, depois **FO**) para o abrir. Aparece um painel ao lado da página.

Cada item mostra uma pequena pré-visualização e o tipo de coisa que é: texto, texto formatado, células, uma imagem, formas ou diapositivos. O mais recente está no topo. Clique num item para o colar onde estão o cursor ou a seleção. Cola-se como qualquer outra colagem: um passo de **Anular** desfaz-o, e o botão Opções de Colagem aparece como de costume.

- **Colar Tudo** cola todos os itens, do mais antigo para o mais recente, para que fiquem na ordem em que os copiou.
- **Eliminar** remove o item escolhido. **Limpar Tudo** remove todos.
- O painel só recolhe itens enquanto estiver aberto. Para continuar a recolher depois de o fechar, marque **Continuar a recolher quando este painel for fechado**. A escolha fica guardada, e a recolha começa quando o programa arranca, antes de abrir o painel.
- Para recolher também o que copia noutros programas, marque **Recolher também o que é copiado noutros programas**. Só se guardam texto simples e imagens, e isto recomeça de cada vez que abre o programa. Com esta opção ativa, uma cópia feita noutro programa é lida por inteiro antes de este programa decidir se a guarda, por isso uma cópia muito grande pode fazer este programa parar por um momento e usar tanta memória quanto o tamanho da cópia. Só é lida uma forma: o seu texto, quando o tem, senão uma imagem. Com esta opção desativada, nada copiado noutros programas é lido.

Os itens são guardados apenas na memória do programa. Nada é gravado num ficheiro, e a lista é esvaziada quando fecha a última janela do programa. Um item permanece na lista depois de o documento de onde veio ser fechado. Um item com mais de 8 MB não é guardado, e o painel avisa quando isso acontece; uma imagem conta 4 bytes por cada ponto (píxel), por isso uma imagem com mais de cerca de 2 milhões de píxeis é demasiado grande. Todos os itens juntos ficam limitados a 64 MB, e os mais antigos saem primeiro. Tudo o que um gestor de palavras-passe marque como secreto nunca é guardado.
