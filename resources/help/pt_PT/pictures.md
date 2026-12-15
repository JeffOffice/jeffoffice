# Adicionar e ajustar imagens
<!-- keywords: efeitos de imagem, sombra, reflexo, brilho, limites suaves, bisel, rotação 3D, repor imagem e tamanho, fotografia, imagem, inserir imagem, recortar, imagem de arquivo, página PDF, jpg, png, svg, recolorir, texto alternativo, legenda, marcador de posição, gestor de gráficos, imagens online, ligar a ficheiro, imagem ligada, inserir e ligar, incorporar, imagem em falta, religar -->

Uma imagem fica dentro de uma moldura. Pode recortar a imagem e mover ou redimensionar a moldura.

## Inserir uma imagem a partir de um ficheiro

1. Clique em **Inserir > Ilustrações > Imagens**.
2. Na janela **Inserir Imagem**, escolha um ficheiro. O JeffPub abre ficheiros PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO e PDF.
3. Escolha **Inserir**, **Ligar ao Ficheiro** ou **Inserir e Ligar** na caixa **Inserir como**, que fica junto à lista de ficheiros e pode ser alcançada com a tecla Tab. **Inserir** fica escolhido sempre que a janela abre. Veja "Ligar uma imagem ao respetivo ficheiro", mais abaixo.
4. Clique em **Abrir**.

A imagem fica no meio da página. Também pode arrastar um ficheiro de imagem para a página, o que usa sempre **Inserir**.

O JeffPub lê ficheiros de imagem até 256 MB. Um ficheiro maior é recusado, o mesmo acontecendo com um ficheiro vazio ou com algo que não seja um ficheiro normal no disco, como um dispositivo ou um canal. A mensagem diz que o JeffPub não consegue ler o ficheiro como imagem.

Se escolher várias imagens de uma vez, elas são dispostas como miniaturas na área de rascunho, o espaço cinzento ao lado da página. Arraste para a página as que quiser.

Se um PDF tiver mais de uma página, a janela **Inserir Página PDF** mostra cada página. Escolha uma e clique em **OK**.

Um desenho (SVG) ou uma página PDF que levasse o JeffPub mais do que alguns segundos a desenhar, como uma com um número muito grande de sombras suaves ou camadas transparentes, não é desenhado. Aparece no seu lugar uma caixa cinzenta com as palavras "Esta imagem é demasiado complexa para desenhar.", também na impressão e nos ficheiros exportados, e o JeffPub indica-o uma vez na barra de estado. A imagem em si não se perde: continua na publicação, e guardar mantém-na exatamente como estava. Os desenhos que demoram mas são desenhados ficam guardados depois de desenhados, pelo que voltar a mostrá-los é rápido. O Verificador de Estrutura lista cada um ("Uma imagem é demasiado complexa para desenhar e será impressa como uma caixa cinzenta."), e antes de imprimir ou exportar o JeffPub pergunta uma vez, indicando quantas são, para que possa cancelar ou continuar. Numa moldura demasiado pequena para as palavras, só aparece a marca de imagem. Uma fotografia JPEG que levaria muito mais tempo a abrir do que uma fotografia real, por ter sido guardada em tantas passagens (análises) ou por ser sobretudo um ficheiro muito grande, é tratada da mesma forma: fica como está, aparece como a mesma caixa cinzenta e não é aberta. Uma fotografia real está muito longe do limite: uma fotografia de 100 megapíxeis guardada em 10 passagens num ficheiro de 40 MB abre-se, e abrem-se também as fotografias de 24 e 50 megapíxeis semelhantes (o ficheiro mais lento que é admitido abre-se em cerca de 3 segundos). Uma fotografia numa página PDF conta da mesma forma: uma página com uma fotografia com tantas passagens não é desenhada e aparece como a caixa cinzenta. Uma fotografia a cores completas de mais de cerca de 100 megapíxeis guardada em várias passagens precisaria de mais de 1 GB de memória para abrir, por isso também não é aberta. A maior utilização de passagens entre as fotografias que testámos foi de 14, e nenhuma foi recusada.

## Ligar uma imagem ao respetivo ficheiro

**Inserir** coloca uma cópia da imagem dentro da publicação. Essa cópia segue para onde a publicação for, mas uma publicação com muitas fotografias grandes também fica grande. Uma ligação mantém as fotografias nos respetivos ficheiros.

- **Inserir** copia a imagem para dentro da publicação. É a escolha habitual.
- **Ligar ao Ficheiro** guarda apenas a localização do ficheiro e uma pequena pré-visualização, com no máximo 512 píxeis no lado mais comprido. A imagem na página, e na impressão, num PDF ou num livro eletrónico, vem do ficheiro com qualidade total. Se o ficheiro for movido ou eliminado, a página mostra a pequena pré-visualização.
- **Inserir e Ligar** faz as duas coisas. A publicação guarda a imagem completa e a ligação. Quando abre a publicação e o ficheiro mudou, o JeffPub lê-o de novo e substitui a sua cópia.

O JeffPub lembra-se da localização completa do ficheiro, e também de onde ele está em relação à publicação, como "a pasta Fotografias ao lado dela". Se mover a publicação e as imagens juntas, a segunda opção prevalece, pelo que as imagens voltam a ser encontradas. Mantenha as pastas como estavam.

O JeffPub só abre por si o ficheiro de uma imagem ligada quando o ficheiro está na pasta da publicação ou numa pasta dentro dela. Uma imagem ligada a um ficheiro noutro lado mostra a pré-visualização guardada, desfocada, e fica marcada como **Não atualizada**, até a selecionar e clicar em **Atualizar Ligação** no Gestor de Gráficos. Isto evita que uma publicação que alguém lhe envie aceda ao seu computador. Para que as imagens carreguem sozinhas, guarde-as na pasta da publicação.

O **Gestor de Gráficos** mostra se cada imagem está **Incorporada**, **Ligada**, **Em falta**, **Modificada** ou **Não atualizada**, e tem botões para atualizar uma ligação, apontá-la para outro ficheiro ou transformá-la numa cópia. Veja [Gestor de Gráficos](graphics-manager).

Ao guardar uma publicação como ficheiro `.pub`, criar um ficheiro Pack and Go ou enviá-la por correio eletrónico, o JeffPub coloca cada imagem ligada completa no ficheiro, para que não dependa de ficheiros que ficam para trás. Se um ficheiro ligado estiver em falta nessa altura, ou a imagem estiver **Não atualizada**, entra no seu lugar a pequena pré-visualização. Um ficheiro `.pub` que abre nunca tem ligações: as imagens entram como cópias.

## Adicionar um marcador de posição de imagem

Um marcador de posição é uma moldura vazia que reserva um espaço para uma imagem. Clique em **Inserir > Ilustrações > Marcador de Posição de Imagem**, depois faça duplo clique na moldura e escolha um ficheiro. A imagem preenche a moldura, e as arestas que sobressaem ficam ocultas. Um marcador de posição vazio não é impresso.

## Encontrar imagens gratuitas online

Clique em **Inserir > Ilustrações > Imagens online**. O painel **Imagens online** pesquisa duas bibliotecas gratuitas de imagens com licença aberta: a Openverse, que abrange muitas coleções, e a Wikimedia Commons, a biblioteca de imagens da Wikipédia.

1. Escolha uma biblioteca, escreva o que procura, como "celeiro vermelho", e prima Enter.
2. Clique numa imagem para ver quem a fez e a respetiva licença. Uma licença é o conjunto de regras para usar a imagem. A maioria pede que indique o autor.
3. Clique em **Inserir**. O JeffPub coloca a imagem na página e usa o título dela como texto alternativo. Com **Adicionar um crédito por baixo da imagem** marcado, uma linha como "Celeiro vermelho" de Pat Lee, CC BY 2.0 fica por baixo dela.

As palavras da pesquisa seguem para a biblioteca que escolheu. Verifique se a licença de cada imagem corresponde à forma como a vai usar.

Uma pesquisa mostra até 24 imagens. O JeffPub usa apenas endereços Web seguros (https) de uma biblioteca e deixa de fora uma imagem cujo endereço não seja um deles. Da Wikimedia Commons, uma imagem com mais de 1920 píxeis de largura chega como cópia dessa largura, e não como o original carregado. Um transferência com mais de 50 MB, ou que demore demasiado, é interrompida, e o painel indica que a imagem não pôde ser transferida nem carregada.

## Recortar uma imagem

Recortar oculta as margens de uma imagem.

1. Clique na imagem e depois em **Formato da Imagem > Recortar > Recortar**.
2. Arraste uma alça para ocultar parte da imagem. Arraste a imagem para a deslocar dentro da moldura.
3. Clique novamente em **Recortar** ou prima **Esc**.

Também no grupo **Recortar**: **Proporção** corta a moldura a uma forma como um quadrado, 4 de largura por 3 de altura, ou 16 por 9, em torno do centro (a imagem mantém-se onde está na página); **Ajustar** mostra a imagem inteira na moldura; **Preencher** preenche a moldura; **Recortar para Forma** corta para uma forma como uma elipse; e **Limpar Recorte** volta a mostrar a imagem inteira.

## Alterar o aspeto de uma imagem

No separador **Formato da Imagem**, use o grupo **Ajustar**:

- **Remoção de Fundo**: retira o fundo de uma imagem, como a parede lisa atrás de uma pessoa ou o branco à volta de um logótipo. Clique na imagem e depois em **Remover Fundo**. O JeffPub encontra as cores ao longo das arestas da imagem e tinge de rosa o que parece ser fundo. Se retirou demasiado ou muito pouco, clique em **Marcar Áreas a Manter** ou **Marcar Áreas a Remover** no separador **Remoção de Fundo** e arraste sobre a imagem; onde duas marcas se encontram, ganha a que desenhou por último. **Manter Alterações** (ou Enter) termina e mantém o resultado, e **Descartar Todas as Alterações** (ou Esc) repõe tudo. A sessão inteira é um passo a anular. A imagem nunca é cortada: clique novamente em **Remover Fundo** para continuar a marcar, ou em **Repor Imagem** para trazer de volta a imagem inteira. Uma imagem muito grande mostra uma caixa com **Cancelar** enquanto o JeffPub trabalha. Desenhos feitos de linhas e formas (SVG) e imagens animadas não podem ter o fundo removido. Um ficheiro .jpub guarda a remoção para que a possa editar de novo. **Repor Imagem** retira a remoção feita aqui; **Alterar Imagem** não está disponível enquanto marca. Ir para outra página, eliminar a imagem ou guardar termina a Remoção de Fundo e mantém o que marcou. Um ficheiro .pub, um PDF, uma página Web ou um livro eletrónico guardam apenas a imagem final, e a **Verificar Compatibilidade** indica-o para .pub. A imagem final é guardada com o tamanho em que é mostrada, por isso pode parecer suave se outro programa a ampliar, e o JeffPub reconstrói-a a partir do original sempre que guarda aqui.
- **Correções**: escolha um par de luminosidade e contraste, de menos 40 a mais 40 por cento, ou **Aguçar** ou **Suavizar** (25% e 50% em cada sentido). **Formatar Objeto…**, no fim do menu, tem cursores.
- **Recolorir** também tem cinco opções de **Temperatura**: negativa é mais fria e azulada, positiva é mais quente e avermelhada.
- **Efeitos Artísticos**: mostra uma pequena amostra da imagem em cada efeito (**Desfocagem**, **Lápis em Escala de Cinzentos**, **Realçar Contornos** e **Mosaico**). Escolha um para o usar, ou **Sem Efeito Artístico** para o retirar. Cada escolha é um passo de anulação, e **Repor Imagem** retira-o. A própria imagem nunca é alterada. Num ficheiro .pub a imagem final é guardada, e a **Verificar Compatibilidade** indica que o efeito não pode ser alterado aí. Um efeito não retira a imagem original do ficheiro: **Desfocagem** e **Mosaico** não escondem nada de quem receber o ficheiro, porque o original continua nele. Para retirar o original, escolha **Ficheiro**, depois **Informações**, depois **Inspecionar Publicação**, e clique em **Remover Originais** ao lado de **Imagens originais mantidas sob efeitos de imagem**. A imagem passa a guardar apenas o seu aspeto final, e **Repor Imagem** já não consegue trazer o original de volta. A mesma lista tem **Partes recortadas de imagens**: uma imagem recortada ainda guarda as partes que cortou e que ficaram fora de vista, e **Remover Partes Recortadas** reduz cada imagem ao que se vê, para que a página fique exatamente igual (uma imagem com efeito é primeiro transformada na imagem final, e uma imagem desenhada mais pequena do que está guardada fica como está, o que a lista indica). Enquanto um efeito ainda está a ser calculado, uma imagem **Desfocagem** ou **Mosaico** aparece como uma mancha lisa da cor média, nunca como a imagem que esconde, e a apresentação de diapositivos, a impressão e a gravação esperam até terminar.
- **Recolorir**: torna a imagem em Escala de Cinzentos, Sépia, Desvanecido, Preto e Branco, ou numa tonalidade de destaque. **Definir Cor Transparente** torna transparente a cor do canto superior esquerdo da imagem.
- **Transparência…**: desvanece a imagem inteira.
- **Repor Imagem**: retira todas as alterações desta lista, bem como o contorno, a forma e os efeitos da imagem. O recorte também é retirado, pelo que a moldura mostra a imagem inteira. Clique na seta ao lado para **Repor Imagem e Tamanho**, que também devolve a imagem ao tamanho que tem no ficheiro.
- **Comprimir Imagens…**: reduz o ficheiro baixando o detalhe para 300, 220 ou 96 ppp (píxeis por polegada). Por omissão, altera todas as imagens e elimina as áreas recortadas.
- **Converter em Formas**: transforma uma imagem SVG (um desenho feito de linhas e formas) em formas editáveis, cortadas onde o desenho as recorta. O texto e as imagens que estão dentro dela ficam de fora.

## Estilos, limites e efeitos de imagem

Use o grupo **Estilos de Imagem** no separador **Formato da Imagem**:

- A **galeria** mostra cerca de duas dezenas de aspetos prontos: molduras, sombras, reflexos, limites suaves, formas arredondadas e ovais, uma rotação no espaço, um brilho e biséis. Um bisel é uma aresta inclinada que faz a imagem parecer elevada. Cada miniatura mostra as suas cores. Clique numa para dar à imagem esse aspeto. Um estilo define a forma, o limite e os efeitos em conjunto, e substitui os que a imagem tinha. O recorte, o tamanho e as cores mantêm-se.
- **Contorno da Imagem** define a cor, a **Espessura** (a largura da linha) e os **Tracejados** (uma linha contínua, pontilhada ou tracejada). **Sem Contorno** retira o limite.
- **Efeitos da Imagem** abre **Sombra**, **Reflexo**, **Brilho**, **Limites Suaves**, **Bisel** e **Rotação 3D**. Cada um tem opções prontas. Escolha uma para a adicionar. Os outros efeitos mantêm-se. Escolha a primeira entrada, como **Sem Sombra**, para retirar um. **Mais Opções de Efeitos…** abre **Formatar Objeto**.

Cada uma destas ações é um passo a anular.

## Legenda, texto alternativo e troca

- **Formato da Imagem > Estilos de Imagem > Legenda** adiciona uma caixa de texto por baixo da imagem.
- O texto alternativo é uma breve descrição para pessoas que não veem a imagem, como os utilizadores de leitores de ecrã. Clique com o botão direito na imagem, escolha **Formatar Objeto…**, abra o separador **Texto Alternativo** e escreva em **Texto alternativo**.
- **Formato da Imagem > Inserir > Alterar Imagem** coloca outro ficheiro na mesma moldura. A moldura mantém o tamanho, a posição e o aspeto: o limite, a forma, os efeitos e as alterações de cor. Se a nova imagem tiver a mesma forma que a antiga, o recorte também se mantém. Se tiver outra forma, preenche a moldura. Clique na seta ao lado de **Alterar Imagem** e escolha **Da Área de Transferência** para usar a imagem que copiou em vez de um ficheiro; funciona da mesma forma e fica desativado quando a área de transferência não tem nenhuma imagem.
- Para trocar duas imagens, arraste uma sobre a outra. Quando a indicação disser **Solte para trocar as imagens**, largue: as imagens trocam de moldura, e a moldura que arrastou volta ao sítio onde estava. Ou mantenha Shift premido, clique nas duas e clique em **Trocar**. Mantenha Ctrl premido ao arrastar para copiar uma imagem. Uma cópia largada sobre outra imagem fica onde a largou, e nada é trocado.

## Inserir uma folha de cálculo

Uma folha de cálculo é uma pequena grelha de células, com números, texto e fórmulas, que fica numa página. Para a adicionar, clique em **Inserir > Tabelas > Folha de Cálculo** e, depois, aponte para a grelha para escolher quantas colunas e linhas mostra, e clique. Também pode usar as teclas de seta para escolher e premir **Enter**. A folha de cálculo é colocada no meio da página e abre-se de imediato, para que possa começar a escrever. A grelha oferece no máximo 10 colunas por 8 linhas; pode escrever para além disso depois de a folha estar inserida.

As outras escolhas do menu **Folha de Cálculo** são **Folha de Cálculo em Branco**, que cria uma com 7 colunas por 10 linhas, e **Da Área de Transferência**, que coloca uma folha de cálculo copiada do JeffWrite, do JeffDeck ou do JeffCrunch. O JeffPub guarda uma folha de cálculo no seu próprio ficheiro. Um ficheiro .pub guarda apenas a respetiva imagem. A inserção e a escrita que se segue são dois passos na lista de anulação: anule uma vez para retirar a escrita, e outra vez para retirar a folha de cálculo.

Para manter o aspeto de uma folha de cálculo, copie um intervalo no JeffCrunch e use **Da Área de Transferência**: os tipos de letra, cores, limites, formatos de número, larguras de colunas, alturas de linhas e células unidas vêm todos com ela. As fórmulas são coladas como os seus valores. Uma folha de cálculo mantém o que escreve e os formatos que aplica quando guarda o ficheiro. Um tipo de ficheiro que não consiga guardar uma folha de cálculo guarda apenas a respetiva imagem, e a **Verificar Compatibilidade** indica-o.

## Editar uma folha de cálculo na página

Uma folha de cálculo colada na página como objeto (a partir do JeffDeck ou do JeffWrite) abre-se no sítio onde está. Faça duplo clique nela, ou selecione-a e prima **Enter**, e as suas células aparecem por cima da página, com a caixa de nome e a barra de fórmulas acima delas. Clique numa célula e escreva. Para terminar, prima **Esc**, clique em qualquer ponto fora da folha de cálculo, ou escolha um comando da página (Guardar, Imprimir e os outros comandos de ficheiro terminam-na primeiro): a página mantém o que fez, como um passo que pode anular. Enquanto a folha de cálculo está aberta, o friso mostra o separador **Base** próprio da folha de cálculo, com os grupos **Tipo de Letra**, **Alinhamento**, **Número**, **Células** e **Edição**, no lugar dos separadores habituais, e os separadores habituais voltam como estavam quando termina. Entretanto, Cortar, Copiar e Colar da janela ficam desativados, porque funcionam sobre a página; prima **Esc** primeiro para os usar aí. Enquanto escreve numa célula, **Esc** descarta essa entrada e deixa a folha de cálculo aberta, e todas as outras formas de terminar mantêm a entrada. Se as alterações não puderem ser mantidas (o ficheiro ficaria demasiado grande), o JeffPub indica-o e deixa escolher entre continuar a editar ou terminar sem elas. Uma folha de cálculo que seja rodada, invertida ou recortada, uma que esteja numa página modelo e uma que esteja num grupo não podem ser editadas desta forma, e o JeffPub indica qual é o caso. O JeffPub ainda não tem um comando Inserir Objeto para folhas de cálculo, e um ficheiro .pub guarda apenas a imagem da folha de cálculo.

## Ver todas as imagens

Clique em **Ver > Mostrar > Gestor de Gráficos** para listar todas as imagens no painel **Gestor de Gráficos**. Selecione uma e clique em **Ir para** para saltar até ela, em **Guardar Como…** para guardar uma cópia, ou em **Substituir…** para escolher outro ficheiro. Para imagens ligadas, o painel tem também **Atualizar Ligação**, **Alterar Ligação…** e **Incorporar Imagem**. Veja [Gestor de Gráficos](graphics-manager).

## Relacionados

- [Gestor de Gráficos](graphics-manager)
- [Desenhar formas e linhas](shapes)
- [Mover, alinhar, agrupar e sobrepor objetos](arrange)
- [O separador Formato da Imagem](tab-picture-format)
