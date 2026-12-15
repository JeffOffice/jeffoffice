# Adicionar e ajustar imagens
<!-- keywords: efeitos de imagem, sombra, reflexo, brilho, bordas suaves, bisel, rotação 3D, redefinir imagem e tamanho, foto, figura, inserir imagem, cortar, clip art, página de PDF, jpg, png, svg, recolorir, texto alternativo, legenda, espaço reservado, gerenciador de elementos gráficos, imagens online, vincular ao arquivo, imagem vinculada, inserir e vincular, incorporar, imagem ausente, vincular novamente -->

Uma imagem fica dentro de uma moldura. Você pode cortar a imagem e mover ou redimensionar a moldura.

## Inserir uma imagem de um arquivo

1. Clique em **Inserir > Ilustrações > Imagens**.
2. Na janela **Inserir Imagem**, escolha um arquivo. O JeffPub abre arquivos PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO e PDF.
3. Escolha **Inserir**, **Vincular ao Arquivo** ou **Inserir e Vincular** na caixa **Inserir como**, que fica junto à lista de arquivos e pode ser acessada com a tecla Tab. **Inserir** vem selecionada sempre que a janela é aberta. Veja "Vincular uma imagem ao seu arquivo", a seguir.
4. Clique em **Abrir**.

A imagem aparece no meio da página. Você também pode arrastar um arquivo de imagem para a página, o que sempre usa **Inserir**.

O JeffPub lê arquivos de imagem de até 256 MB. Um arquivo maior é recusado, assim como um arquivo vazio ou qualquer coisa que não seja um arquivo comum no disco, como um dispositivo ou um pipe. A mensagem informa que o JeffPub não consegue ler o arquivo como imagem.

Se você escolher várias imagens de uma vez, elas são organizadas como miniaturas na área de rascunho, o espaço cinza ao lado da página. Arraste para a página as que quiser.

Se um PDF tiver mais de uma página, a janela **Inserir Página de PDF** mostra cada página. Escolha uma e clique em **OK**.

Um desenho (SVG) ou uma página de PDF que levaria ao JeffPub mais de alguns segundos para desenhar, como uma com um número muito grande de sombras suaves ou camadas transparentes, não é desenhada. Em seu lugar aparece uma caixa cinza com as palavras "Esta imagem é complexa demais para ser desenhada.", inclusive na impressão e nos arquivos exportados, e o JeffPub informa isso uma vez na barra de status. A imagem em si não se perde: ela continua na publicação, e salvar a mantém exatamente como era. Desenhos que demoram, mas são desenhados, ficam guardados depois de desenhados, então exibi-los de novo é rápido. O Verificador de Design lista cada um ("Uma imagem é complexa demais para ser desenhada e será impressa como uma caixa cinza."), e antes de imprimir ou exportar, o JeffPub pergunta uma vez, informando quantos são, para que você possa cancelar ou continuar. Em uma moldura pequena demais para as palavras, só aparece a marca de imagem. Uma foto JPEG que levaria muito mais tempo para abrir do que uma foto real, por ter sido salva em tantas passagens (varreduras) ou por ser um arquivo muito grande, é tratada da mesma forma: é mantida como está, aparece como a mesma caixa cinza e não é aberta. Uma foto real está muito abaixo desse limite: uma foto de 100 megapixels salva em 10 passagens, em um arquivo de 40 MB, abre, assim como fotos de 24 e 50 megapixels semelhantes (o arquivo mais lento que é aceito abre em cerca de 3 segundos). Uma foto em uma página de PDF conta da mesma forma: uma página com foto com essa quantidade de passagens não é desenhada e aparece como a caixa cinza. Uma foto colorida de mais de cerca de 100 megapixels, salva em várias passagens, precisaria de mais de 1 GB de memória para abrir, então também não é aberta. A maior quantidade de passagens usada entre as fotos que testamos foi 14, e nenhuma delas foi recusada.

## Vincular uma imagem ao seu arquivo

**Inserir** coloca uma cópia da imagem dentro da publicação. Essa cópia vai aonde a publicação for, mas uma publicação com muitas fotos grandes também fica grande. Um vínculo mantém as fotos em seus próprios arquivos.

- **Inserir** copia a imagem para dentro da publicação. É a escolha usual.
- **Vincular ao Arquivo** guarda apenas a localização do arquivo e uma pequena visualização, de no máximo 512 pixels no seu lado mais longo. A imagem na página, e na impressão, num PDF ou num e-book, vem do arquivo com qualidade total. Se o arquivo for movido ou excluído, a página passa a mostrar a pequena visualização.
- **Inserir e Vincular** faz as duas coisas. A publicação guarda a imagem inteira e o vínculo. Ao abrir a publicação, se o arquivo tiver mudado, o JeffPub lê o arquivo de novo e substitui a sua cópia.

O JeffPub guarda o caminho completo do arquivo e também a posição dele em relação à publicação, como "a pasta Fotos ao lado dela". Se você mover a publicação e as imagens juntas, a segunda informação prevalece, e as imagens são encontradas novamente. Mantenha as pastas como estavam.

O JeffPub só abre sozinho o arquivo de uma imagem vinculada quando ele está na pasta da publicação ou em uma pasta dentro dela. Uma imagem vinculada a um arquivo em qualquer outro lugar mostra a visualização salva, borrada, e é marcada como **Não atualizada**, até que você a selecione e clique em **Atualizar Vínculo** no Gerenciador de Elementos Gráficos. Isso impede que uma publicação enviada por outra pessoa acesse o seu computador. Para que as imagens carreguem sozinhas, mantenha-as na pasta da publicação.

O **Gerenciador de Elementos Gráficos** mostra se cada imagem está **Incorporada**, **Vinculada**, **Ausente**, **Modificada** ou **Não atualizada**, e tem botões para atualizar um vínculo, apontá-lo para outro arquivo ou transformá-lo em uma cópia. Veja [Gerenciador de Elementos Gráficos](graphics-manager).

Ao salvar uma publicação como arquivo `.pub`, criar um arquivo Pack and Go ou enviá-la por e-mail, o JeffPub grava cada imagem vinculada inteira dentro do arquivo, para que ela não dependa de arquivos que ficam para trás. Se um arquivo vinculado estiver ausente nesse momento, ou se a imagem estiver **Não atualizada**, entra no lugar a sua pequena visualização. Um arquivo `.pub` que você abre nunca tem vínculos: as imagens entram como cópias.

## Adicionar um espaço reservado para imagem

Um espaço reservado é uma moldura vazia que guarda o lugar de uma imagem. Clique em **Inserir > Ilustrações > Espaço Reservado para Imagem**, depois dê um clique duplo na moldura e escolha um arquivo. A imagem preenche a moldura, e as bordas que sobram ficam ocultas. Um espaço reservado vazio não é impresso.

## Encontrar imagens gratuitas online

Clique em **Inserir > Ilustrações > Imagens Online**. O painel **Imagens Online** pesquisa duas bibliotecas gratuitas de imagens com licença aberta: a Openverse, que reúne muitas coleções, e a Wikimedia Commons, a biblioteca de imagens da Wikipédia.

1. Escolha uma biblioteca, digite o que procura, como "celeiro vermelho", e pressione Enter.
2. Clique em uma imagem para ver quem a fez e a sua licença. Licença é o conjunto de regras para usar a imagem. A maioria pede que você cite o autor.
3. Clique em **Inserir**. O JeffPub coloca a imagem na página e usa o título dela como texto alternativo. Com **Adicionar um crédito abaixo da imagem** marcado, uma linha como "Celeiro vermelho" de Pat Lee, CC BY 2.0 aparece abaixo dela.

Suas palavras de busca vão para a biblioteca escolhida. Confira se a licença de cada imagem se adapta ao modo como você vai usá-la.

Uma pesquisa mostra até 24 imagens. O JeffPub usa apenas endereços da web seguros (https) de uma biblioteca e deixa de fora qualquer imagem cujo endereço não seja assim. Da Wikimedia Commons, uma imagem com mais de 1.920 pixels de largura é trazida como uma cópia com essa largura, não o original enviado. Um download com mais de 50 MB, ou que demore demais, é interrompido, e o painel informa que a imagem não pôde ser baixada ou carregada.

## Cortar uma imagem

Cortar oculta as bordas de uma imagem.

1. Clique na imagem e depois em **Formato da Imagem > Cortar > Cortar**.
2. Arraste uma alça para ocultar parte da imagem. Arraste a imagem para deslizá-la dentro da moldura.
3. Clique em **Cortar** de novo, ou pressione **Esc**.

Também no grupo **Cortar**: **Proporção** recorta a moldura em um formato como quadrado, 4 de largura por 3 de altura, ou 16 por 9, em torno do centro (a imagem continua onde está na página); **Ajustar** mostra a imagem inteira dentro da moldura; **Preencher** preenche a moldura; **Cortar para Forma** recorta em uma forma como um oval; e **Limpar Corte** mostra a imagem inteira de novo.

## Alterar a aparência de uma imagem

Na guia **Formato da Imagem**, use o grupo **Ajustar**:

- **Remover Fundo**: retira o fundo de uma imagem, como a parede lisa atrás de uma pessoa ou o branco em volta de um logotipo. Clique na imagem e depois em **Remover Fundo**. O JeffPub identifica as cores ao longo das bordas da imagem e tinge de rosa o que parece ser fundo. Se ele removeu demais ou de menos, clique em **Marcar Áreas a Manter** ou **Marcar Áreas a Remover** na guia **Remoção de Fundo** e arraste sobre a imagem; onde duas marcas se encontram, vale a última que você desenhou. **Manter Alterações** (ou Enter) encerra e mantém o resultado, e **Descartar Todas as Alterações** (ou Esc) desfaz tudo. A sessão inteira é uma única etapa para desfazer. A imagem nunca é cortada: clique em **Remover Fundo** de novo para continuar marcando, ou em **Redefinir Imagem** para trazer a imagem inteira de volta. Uma imagem muito grande mostra uma caixa com **Cancelar** enquanto o JeffPub trabalha. Desenhos feitos de linhas e formas (SVG) e imagens animadas não podem ter o fundo removido. Um arquivo .jpub guarda a remoção para que você possa editá-la de novo. **Redefinir Imagem** retira a remoção feita aqui; **Alterar Imagem** não fica disponível enquanto você marca. Ir para outra página, excluir a imagem ou salvar encerra a Remoção de Fundo e mantém o que você marcou. Um arquivo .pub, um PDF, uma página da web ou um e-book guardam apenas a imagem final, e a Verificação de Compatibilidade informa isso para arquivos .pub. A imagem final é salva no tamanho em que aparece, então pode ficar suave se outro programa a ampliar, e o JeffPub a reconstrói a partir do original cada vez que você salva aqui.
- **Correções**: escolha um par de brilho e contraste, de menos 40 a mais 40 por cento, ou **Aguçar** ou **Suavizar** (25% e 50% em cada sentido). **Formatar Objeto…**, no fim do menu, tem controles deslizantes.
- **Recolorir** também tem cinco opções de **Temperatura**: negativa deixa a imagem mais fria e azulada; positiva, mais quente e avermelhada.
- **Efeitos Artísticos**: mostra uma pequena amostra da sua imagem em cada efeito (**Desfoque**, **Lápis em Escala de Cinza**, **Bordas Luminosas** e **Mosaico**). Escolha um para usá-lo, ou **Nenhum Efeito Artístico** para retirá-lo. Cada escolha é uma etapa para desfazer, e **Redefinir Imagem** retira o efeito. A imagem em si nunca é alterada. Em um arquivo .pub, a imagem final é salva, e a **Verificação de Compatibilidade** informa que o efeito não pode ser alterado ali. Um efeito não tira a imagem original do arquivo: **Desfoque** e **Mosaico** não escondem nada de quem receber o arquivo, pois o original continua nele. Para remover o original, escolha **Arquivo**, depois **Informações**, depois **Inspecionar Publicação**, e clique em **Remover Originais** ao lado de **Imagens originais mantidas sob efeitos de imagem**. A imagem passa a guardar apenas o aspecto final, e **Redefinir Imagem** não consegue mais trazer o original. A mesma lista tem **Partes cortadas de imagens**: uma imagem cortada ainda guarda as partes que você cortou e deixou fora de vista, e **Remover Partes Cortadas** reduz cada imagem ao que aparece, de modo que a página fica exatamente como antes (uma imagem com efeito é antes transformada na imagem final, e uma imagem desenhada menor do que está armazenada fica como está; a lista informa isso). Enquanto um efeito ainda está sendo calculado, uma imagem com **Desfoque** ou **Mosaico** aparece como uma mancha lisa com a cor média, nunca como a imagem que ela esconde, e a apresentação de slides, a impressão e o salvamento esperam até que ele termine.
- **Recolorir**: deixe a imagem em Escala de Cinza, Sépia, Desbotado, Preto e Branco, ou com um tom de destaque. **Definir Cor Transparente** torna transparente a cor do canto superior esquerdo da imagem.
- **Transparência…**: esmaece a imagem inteira.
- **Redefinir Imagem**: retira todas as alterações desta lista, além da borda, da forma e dos efeitos da imagem. O corte também sai, e a moldura passa a mostrar a imagem inteira. Clique na seta ao lado para **Redefinir Imagem e Tamanho**, que também devolve a imagem ao tamanho que ela tem no arquivo.
- **Compactar Imagens…**: reduz o arquivo diminuindo o detalhe para 300, 220 ou 96 ppi (pixels por polegada). Por padrão, altera todas as imagens e exclui as áreas cortadas.
- **Converter em Formas**: transforma uma imagem SVG (um desenho feito de linhas e formas) em formas que você pode editar, recortadas onde o desenho as corta. Textos e imagens dentro dele não são incluídos.

## Estilos, bordas e efeitos de imagem

Use o grupo **Estilos de Imagem** na guia **Formato da Imagem**:

- A **galeria** mostra cerca de duas dúzias de aparências prontas: molduras, sombras, reflexos, bordas suaves, cantos arredondados e ovais, um giro no espaço, um brilho e biséis. Um bisel é uma borda inclinada que faz a imagem parecer elevada. Cada miniatura mostra as suas cores. Clique em uma para dar à imagem essa aparência. Um estilo define a forma, a borda e os efeitos de uma vez, e substitui os que a imagem tinha. O corte, o tamanho e as cores são mantidos.
- **Borda da Imagem** define a cor, a **Espessura** (a grossura da linha) e os **Traços** (uma linha sólida, pontilhada ou tracejada). **Sem Contorno** retira a borda.
- **Efeitos de Imagem** abre **Sombra**, **Reflexo**, **Brilho**, **Bordas Suaves**, **Bisel** e **Rotação 3D**. Cada um tem opções prontas. Escolha uma para adicioná-la. Os outros efeitos permanecem. Escolha a primeira entrada, como **Nenhuma Sombra**, para retirar um deles. **Mais Opções de Efeitos…** abre **Formatar Objeto**.

Cada ação é uma etapa para desfazer.

## Legenda, texto alternativo e troca

- **Formato da Imagem > Estilos de Imagem > Legenda** adiciona uma caixa de texto abaixo da imagem.
- O texto alternativo é uma descrição curta para pessoas que não podem ver a imagem, como usuários de leitores de tela. Clique com o botão direito na imagem, escolha **Formatar Objeto…**, abra a guia **Texto Alternativo** e digite em **Texto alternativo**.
- **Formato da Imagem > Inserir > Alterar Imagem** coloca outro arquivo na mesma moldura. A moldura mantém o tamanho, o lugar e a aparência: a borda, a forma, os efeitos e as alterações de cor. Se a nova imagem tiver a mesma forma da antiga, o corte também continua. Se tiver outra forma, ela preenche a moldura. Clique na seta ao lado de **Alterar Imagem** e escolha **Da Área de Transferência** para usar a imagem que você copiou em vez de um arquivo; a ação é a mesma, e fica desativada quando a área de transferência não tem imagem.
- Para trocar duas imagens, arraste uma sobre a outra. Quando a dica disser **Solte para trocar as imagens**, solte: as imagens mudam de moldura, e a moldura que você arrastou volta ao lugar original. Ou mantenha Shift pressionado, clique nas duas e clique em **Trocar**. Mantenha Ctrl pressionado ao arrastar para copiar uma imagem. Uma cópia solta sobre outra imagem fica onde você a colocou, e nada é trocado.

## Inserir uma planilha

Uma planilha é uma pequena grade de células, com números, textos e fórmulas, que fica sobre uma página. Para adicionar uma, clique em **Inserir > Tabelas > Planilha** e, em seguida, aponte para a grade para escolher quantas colunas e linhas ela terá; depois clique. Você também pode usar as setas do teclado para escolher e pressionar **Enter**. A planilha é colocada no meio da página e abre na hora, para que você possa começar a digitar. O máximo que a grade oferece é 10 colunas por 8 linhas; você pode digitar além disso depois que a planilha estiver inserida.

As outras opções do menu **Planilha** são **Planilha em Branco**, que cria uma com 7 colunas por 10 linhas, e **Da Área de Transferência**, que coloca uma planilha copiada do JeffWrite, do JeffDeck ou do JeffCrunch. O JeffPub guarda a planilha no próprio arquivo. Um arquivo .pub guarda apenas a imagem dela. A inserção e a digitação que vem depois são duas etapas na lista de desfazer: desfaça uma vez para retirar a digitação, e outra vez para retirar a planilha.

Para manter a aparência de uma planilha, copie um intervalo no JeffCrunch e use **Da Área de Transferência**: fontes, cores, bordas, formatos de número, larguras de coluna, alturas de linha e células mescladas são mantidos. As fórmulas são coladas como seus valores. Uma planilha mantém o que você digita e as formatações que aplica a ela quando você salva o arquivo. Um tipo de arquivo que não pode guardar uma planilha mantém apenas a imagem dela, e a **Verificação de Compatibilidade** informa isso.

## Editar uma planilha na página

Uma planilha que foi colada na página como objeto (a partir do JeffDeck ou do JeffWrite) abre exatamente onde está. Dê um clique duplo nela, ou selecione-a e pressione **Enter**, e as células aparecem sobre a página, com a caixa de nome e a barra de fórmulas acima delas. Clique em uma célula e digite. Para terminar, pressione **Esc**, clique em qualquer lugar fora da planilha ou escolha um comando da página (Salvar, Imprimir e os outros comandos de arquivo encerram a edição antes): a página guarda o que você fez, como uma etapa que pode ser desfeita. Enquanto a planilha está aberta, a faixa de opções mostra a guia **Página Inicial** da própria planilha, com os grupos **Fonte**, **Alinhamento**, **Número**, **Células** e **Edição**, no lugar das guias habituais, e as guias habituais voltam como estavam quando você termina. Recortar, Copiar e Colar da janela ficam desativados nesse meio tempo, porque funcionam na página; pressione **Esc** primeiro para usá-los ali. Enquanto você digita em uma célula, **Esc** descarta essa entrada e deixa a planilha aberta; qualquer outra forma de encerrar mantém a entrada. Se as alterações não puderem ser mantidas (o arquivo ficaria grande demais), o JeffPub avisa e permite continuar editando ou encerrar sem elas. Uma planilha que esteja girada, invertida ou cortada, uma que esteja em uma página mestra e uma que esteja em um grupo não podem ser editadas dessa forma, e o JeffPub informa qual é o caso. O JeffPub ainda não tem o comando Inserir Objeto para planilhas, e um arquivo .pub guarda apenas a imagem da planilha.

## Ver todas as imagens

Clique em **Exibir > Mostrar > Gerenciador de Elementos Gráficos** para listar todas as imagens no painel **Gerenciador de Elementos Gráficos**. Selecione uma delas e clique em **Ir para** para ir até ela, em **Salvar Como…** para salvar uma cópia, ou em **Substituir…** para escolher outro arquivo. Para imagens vinculadas, há também **Atualizar Vínculo**, **Alterar Vínculo…** e **Incorporar Imagem**. Veja [Gerenciador de Elementos Gráficos](graphics-manager).

## Veja também

- [Gerenciador de Elementos Gráficos](graphics-manager)
- [Desenhar formas e linhas](shapes)
- [Mover, alinhar, agrupar e organizar em camadas objetos](arrange)
- [A guia Formato da Imagem](tab-picture-format)
