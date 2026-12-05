# Inserir e ajustar imagens
<!-- keywords: efeitos de imagem, sombra, reflexo, brilho, bordas suaves, bisel, rotação 3D, redefinir imagem e tamanho, foto, imagem, inserir imagem, cortar, clip-art, página de PDF, jpg, png, svg, recolorir, texto alternativo, legenda, espaço reservado, gerenciador de elementos gráficos, imagens online, vincular a arquivo, imagem vinculada, inserir e vincular, incorporar, imagem ausente, vincular novamente -->

Uma imagem fica dentro de uma moldura. Você pode cortar a imagem e mover ou redimensionar a moldura.

## Inserir uma imagem de um arquivo

1. Clique em **Inserir > Ilustrações > Imagens**.
2. Na janela **Inserir Imagem**, escolha um arquivo. O JeffPub abre arquivos PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO e PDF.
3. Escolha **Inserir**, **Vincular ao Arquivo** ou **Inserir e Vincular** na caixa **Inserir como**, que fica junto da lista de arquivos e pode ser acessada com a tecla Tab. **Inserir** é a opção marcada sempre que a janela é aberta. Veja "Vincular uma imagem ao seu arquivo", mais abaixo.
4. Clique em **Abrir**.

A imagem aparece no centro da página. Você também pode arrastar um arquivo de imagem para a página, e nesse caso sempre é usada a opção **Inserir**.

O JeffPub lê arquivos de imagem de até 256 MB. Um arquivo maior é recusado, o mesmo acontece com um arquivo vazio ou com algo que não seja um arquivo comum no disco, como um dispositivo ou um pipe. A mensagem diz que o JeffPub não consegue ler o arquivo como imagem.

Se você escolher várias imagens de uma vez, elas aparecem alinhadas como miniaturas na área de rascunho, o espaço cinza ao lado da página. Arraste para a página as que você quiser.

Se um PDF tiver mais de uma página, a janela **Inserir Página de PDF** mostra cada página. Escolha uma e clique em **OK**.

Um desenho (SVG) ou uma página de PDF que levaria mais de alguns segundos para o JeffPub desenhar, como um com um número muito grande de sombras suaves ou camadas transparentes, não é desenhado. No lugar dele aparece uma caixa cinza com as palavras "This picture is too complex to draw.", tanto na impressão quanto nos arquivos exportados, e o JeffPub informa isso uma vez na barra de status. A imagem em si não se perde: ela continua na publicação, e salvar mantém tudo exatamente como estava. Desenhos que demoram, mas são desenhados, ficam guardados depois de desenhados, então exibi-los de novo é rápido. O Verificador de design lista cada um deles ("A picture is too complex to draw and will print as a gray box."). Antes de imprimir ou exportar, o JeffPub pergunta uma vez, informando quantos são, para que você possa cancelar ou continuar. Em uma moldura pequena demais para as palavras, só aparece o ícone da imagem. Uma foto JPEG que levaria muito mais tempo para abrir do que uma foto real, por estar salva em tantas passagens (varreduras) ou por ser em grande parte um arquivo muito grande, é tratada da mesma forma: é mantida como está, aparece como a mesma caixa cinza e não é aberta. Uma foto real está bem abaixo desse limite: uma foto de 100 megapixels salva em 10 passagens, em um arquivo de 40 MB, abre normalmente, e também abrem fotos de 24 e de 50 megapixels como ela (o arquivo mais lento que é aceito abre em cerca de 3 segundos). Uma foto em uma página de PDF é avaliada do mesmo jeito: uma página com uma foto com esse número de passagens não é desenhada e aparece como a caixa cinza. Uma foto colorida de mais de cerca de 100 megapixels, salva em várias passagens, precisaria de mais de 1 GB de memória para abrir, por isso também não é aberta. A maior quantidade de passagens usada por qualquer uma das fotos testadas foi 14, e nenhuma delas foi recusada.

## Vincular uma imagem ao seu arquivo

**Inserir** coloca uma cópia da imagem dentro da publicação. Essa cópia vai para onde a publicação for, mas uma publicação com muitas fotos grandes também fica grande. Um vínculo mantém as fotos em seus próprios arquivos.

- **Inserir** copia a imagem para dentro da publicação. É a escolha habitual.
- **Vincular ao Arquivo** guarda apenas o local do arquivo e uma pequena visualização, de no máximo 512 pixels no lado mais longo. A imagem na página, e na impressão, no PDF ou no e-book, vem do arquivo em qualidade total. Se o arquivo for movido ou excluído, a página passa a mostrar a visualização pequena.
- **Inserir e Vincular** faz as duas coisas. A publicação guarda a imagem inteira e também o vínculo. Quando você abre a publicação e o arquivo mudou, o JeffPub lê o arquivo de novo e substitui a cópia dele.

O JeffPub guarda o local completo do arquivo e também a posição dele em relação à publicação, como "a pasta Fotos ao lado dela". Se você mover a publicação e as imagens juntas, a segunda informação prevalece, e assim as imagens são encontradas novamente. Mantenha as pastas como estavam.

O JeffPub abre sozinho o arquivo de uma imagem vinculada somente quando ele está na pasta da publicação ou em uma pasta dentro dela. Uma imagem vinculada a um arquivo em qualquer outro lugar mostra a visualização salva, com aspecto borrado, e é marcada como **Não atualizada**, até que você a selecione e clique em **Atualizar Vínculo** no Gerenciador de Elementos Gráficos. Isso impede que uma publicação enviada por outra pessoa acesse o seu computador. Para que as imagens carreguem sozinhas, mantenha-as na pasta da publicação.

O **Gerenciador de Elementos Gráficos** mostra se cada imagem está **Inserida**, **Vinculada**, **Ausente**, **Modificada** ou **Não atualizada**, e tem botões para atualizar um vínculo, apontá-lo para outro arquivo ou transformá-lo em uma cópia. Veja [Gerenciador de Elementos Gráficos](graphics-manager).

Quando você salva uma publicação como arquivo `.pub`, cria um arquivo Pack and Go ou a envia por e-mail, o JeffPub grava cada imagem vinculada inteira dentro do arquivo, para que ele não dependa de arquivos que ficam para trás. Se um arquivo vinculado estiver ausente nesse momento, ou se a imagem estiver **Não atualizada**, entra no lugar dela a sua pequena visualização. Um arquivo `.pub` que você abre nunca tem vínculos: as imagens dele entram como cópias.

## Adicionar um espaço reservado para imagem

Um espaço reservado é uma moldura vazia que guarda o lugar de uma imagem. Clique em **Inserir > Ilustrações > Espaço Reservado para Imagem**, depois clique duas vezes na moldura e escolha um arquivo. A imagem preenche a moldura, e as bordas que ficam para fora são ocultadas. Um espaço reservado vazio não é impresso.

## Encontrar imagens gratuitas na internet

Clique em **Inserir > Ilustrações > Imagens Online**. O painel **Imagens Online** pesquisa duas bibliotecas gratuitas de imagens com licença aberta: o Openverse, que reúne muitas coleções, e o Wikimedia Commons, a biblioteca de imagens da Wikipédia.

1. Escolha uma biblioteca, digite o que procura, por exemplo "celeiro vermelho", e pressione Enter.
2. Clique em uma imagem para ver quem a criou e a licença dela. A licença é o conjunto de regras para usar a imagem. A maioria pede que você cite o autor.
3. Clique em **Inserir**. O JeffPub coloca a imagem na página e usa o título dela como texto alternativo. Com a opção **Adicionar crédito abaixo da imagem** marcada, uma linha como "Celeiro vermelho" de Pat Lee, CC BY 2.0 aparece embaixo dela.

As palavras da sua pesquisa são enviadas à biblioteca que você escolheu. Confira se a licença de cada imagem serve para o uso que você pretende fazer.

Uma pesquisa mostra até 24 imagens. O JeffPub usa apenas endereços da web seguros (https) de uma biblioteca e deixa de fora uma imagem cujo endereço não seja seguro. No Wikimedia Commons, uma imagem com mais de 1.920 pixels de largura é trazida como uma cópia dessa largura, e não como o original enviado. Um download de mais de 50 MB, ou que demore demais, é interrompido, e o painel informa que a imagem não pôde ser baixada nem carregada.

## Cortar uma imagem

Cortar oculta as bordas de uma imagem.

1. Clique na imagem e depois clique em **Formato da Imagem > Cortar > Cortar**.
2. Arraste uma alça para ocultar parte da imagem. Arraste a imagem para deslizá-la dentro da moldura.
3. Clique em **Cortar** de novo, ou pressione **Esc**.

Também no grupo **Cortar**: **Proporção** corta a moldura em um formato como quadrado, 4 de largura por 3 de altura, ou 16 por 9, em torno do centro (a imagem continua no mesmo lugar da página). **Ajustar** mostra a imagem inteira dentro da moldura. **Preencher** preenche a moldura. **Cortar para Forma** recorta a imagem em um formato como oval, e **Limpar Corte** mostra a imagem inteira de novo.

## Mudar a aparência de uma imagem

Na guia **Formato da Imagem**, use o grupo **Ajustar**:

- **Remover Fundo**: retira o fundo de uma imagem, como a parede lisa atrás de uma pessoa ou o branco em volta de um logotipo. Clique na imagem e depois em **Remover Fundo**. O JeffPub identifica as cores ao longo das bordas da imagem e tinge de rosa o que parece ser fundo. Se ele removeu demais ou de menos, clique em **Marcar Áreas a Manter** ou **Marcar Áreas a Remover** na guia **Remoção de Fundo** e arraste sobre a imagem. Onde duas marcas se encontram, vale a que você desenhou por último. **Manter Alterações** (ou Enter) encerra a operação e mantém o resultado, e **Descartar Todas as Alterações** (ou Esc) devolve tudo ao estado original. A sessão inteira conta como uma única etapa para desfazer. A imagem nunca é cortada: clique em **Remover Fundo** de novo para continuar marcando, ou em **Redefinir Imagem** para trazer a imagem inteira de volta. Uma imagem muito grande mostra uma caixa com **Cancelar** enquanto o JeffPub trabalha. Desenhos feitos de linhas e formas (SVG) e imagens animadas não podem ter o fundo removido. Um arquivo .jpub guarda a remoção, para que você possa editá-la de novo. **Redefinir Imagem** desfaz a remoção feita aqui. **Alterar Imagem** não está disponível enquanto você marca. Ir para outra página, excluir a imagem ou salvar encerra a Remoção de Fundo e mantém o que você marcou. Um arquivo .pub, um PDF, uma página da web ou um e-book guardam apenas a imagem final, e o **Verificar Compatibilidade** avisa isso para arquivos .pub. A imagem final é salva no tamanho em que aparece, por isso pode ficar com aspecto suave se outro programa a ampliar, e o JeffPub a refaz a partir do original sempre que você salva aqui.
- **Correções**: escolha um par de brilho e contraste, de menos 40 a mais 40 por cento, ou **Aguçar** ou **Suavizar** (25% e 50% em cada sentido). **Formatar Objeto…**, no fim do menu, tem controles deslizantes.
- **Recolorir** também tem cinco opções de **Temperatura**: negativa deixa a imagem mais fria e azulada, positiva a deixa mais quente e avermelhada.
- **Efeitos Artísticos**: mostra uma pequena amostra da sua imagem com cada efeito (**Desfoque**, **Lápis em Escala de Cinza**, **Bordas Luminosas** e **Mosaico**). Escolha um para usá-lo, ou **Nenhum Efeito Artístico** para retirá-lo. Cada escolha é uma etapa para desfazer, e **Redefinir Imagem** a retira. A imagem original nunca é alterada. Em um arquivo .pub, a imagem final é salva, e o **Verificar Compatibilidade** informa que o efeito não pode ser alterado ali. Um efeito não remove a imagem original do arquivo: **Desfoque** e **Mosaico** não ocultam nada de quem recebe o arquivo, porque o original continua nele. Para retirar o original, escolha **Arquivo**, depois **Informações**, depois **Inspecionar publicação**, e clique em **Remover Originais** ao lado de **Imagens originais mantidas sob efeitos de imagem**. A imagem passa a guardar apenas o aspecto final, e **Redefinir Imagem** não consegue mais trazer o original de volta. A mesma lista tem **Partes cortadas de imagens**: uma imagem cortada ainda guarda as partes que você cortou e que não aparecem. **Remover Partes Cortadas** reduz cada imagem ao que aparece, de modo que a página fica exatamente como antes. (Uma imagem com efeito é primeiro transformada na sua imagem final, e uma imagem desenhada menor do que está armazenada é deixada como está; a lista informa isso.) Enquanto um efeito ainda está sendo calculado, uma imagem com **Desfoque** ou **Mosaico** aparece como uma mancha lisa com a cor média, nunca como a imagem que ela oculta, e a apresentação de slides, a impressão e o salvamento esperam até que termine.
- **Recolorir**: deixa a imagem em **Escala de Cinza**, **Sépia**, **Desbotado**, **Preto e Branco** ou com um tom de destaque. **Definir Cor Transparente** torna transparente a cor do canto superior esquerdo da imagem.
- **Transparência…**: deixa a imagem inteira mais esmaecida.
- **Redefinir Imagem**: retira todas as alterações desta lista, além da borda, do formato e dos efeitos da imagem. O corte também é retirado, de modo que a moldura passa a mostrar a imagem inteira. Clique na seta ao lado dele para **Redefinir Imagem e Tamanho**, que também devolve a imagem ao tamanho que ela tem no arquivo.
- **Compactar Imagens…**: reduz o arquivo diminuindo o detalhe para 300, 220 ou 96 ppi (pixels por polegada). Por padrão, altera todas as imagens e exclui as áreas cortadas.
- **Converter em Formas**: transforma uma imagem SVG (um desenho feito de linhas e formas) em formas que você pode editar, recortadas onde o desenho as corta. Textos e imagens dentro dele não são incluídos.

## Estilos, bordas e efeitos de imagem

Use o grupo **Estilos de Imagem** na guia **Formato da Imagem**:

- A **galeria** mostra cerca de duas dezenas de aparências prontas: molduras, sombras, reflexos, bordas suaves, formas arredondadas e ovais, um giro no espaço, um brilho e biséis. Um bisel é uma borda inclinada que faz a imagem parecer elevada. Cada miniatura mostra as suas cores. Clique em uma delas para aplicar essa aparência à imagem. Um estilo define o formato, a borda e os efeitos ao mesmo tempo, e substitui os que a imagem tinha. O corte, o tamanho e as cores são mantidos.
- **Borda da Imagem** define a cor, a **Espessura** (a grossura da linha) e os **Traços** (linha contínua, pontilhada ou tracejada). **Sem Contorno** remove a borda.
- **Efeitos de Imagem** abre **Sombra**, **Reflexo**, **Brilho**, **Bordas Suaves**, **Bisel** e **Rotação 3D**. Cada um tem opções prontas. Escolha uma para adicioná-la. Os outros efeitos continuam. Escolha a primeira entrada, como **Sem Sombra**, para retirar um efeito. **Mais Opções de Efeitos…** abre **Formatar Objeto**.

Cada uma dessas ações é uma etapa para desfazer.

## Legenda, texto alternativo e troca

- **Formato da Imagem > Estilos de Imagem > Legenda** adiciona uma caixa de texto embaixo da imagem.
- O texto alternativo é uma descrição curta para pessoas que não conseguem ver a imagem, como usuários de leitores de tela. Clique com o botão direito na imagem, escolha **Formatar Objeto…**, abra a guia **Texto Alternativo** e digite em **Texto alternativo**.
- **Formato da Imagem > Inserir > Alterar Imagem** coloca outro arquivo na mesma moldura. A moldura mantém o tamanho, o lugar e a aparência: a borda, o formato, os efeitos e as alterações de cor. Se a nova imagem tiver o mesmo formato da antiga, o corte também é mantido. Se o formato for diferente, a nova imagem preenche a moldura.
- Para trocar duas imagens, arraste uma sobre a outra. Quando a dica disser **Solte para trocar as imagens**, solte o botão: as imagens trocam de moldura, e a moldura que você arrastou volta ao lugar onde estava. Ou mantenha Shift pressionado, clique nas duas e clique em **Trocar**. Mantenha Ctrl pressionado ao arrastar para copiar a imagem. Uma cópia solta sobre outra imagem permanece onde você a colocou, e nada é trocado.

## Editar uma planilha na página

Uma planilha colada na página como objeto (a partir do JeffDeck ou do JeffWrite) abre exatamente no lugar onde está. Clique duas vezes nela, ou selecione-a e pressione **Enter**, e as células aparecem sobre a página, com a caixa de nome e a barra de fórmulas acima delas. Clique em uma célula e digite. Para encerrar, pressione **Esc**, clique em qualquer lugar fora da planilha ou escolha um comando da página (Salvar, Imprimir e os outros comandos de arquivo encerram a edição antes). A página mantém o que você fez, como uma única etapa que você pode desfazer. Enquanto a planilha está aberta, a faixa de opções mostra a guia **Página Inicial** da própria planilha, com os grupos **Fonte**, **Alinhamento**, **Número**, **Células** e **Edição**, no lugar das guias habituais, e essas guias voltam como estavam quando você encerra. Recortar, Copiar e Colar da janela ficam desativados nesse meio-tempo, porque atuam sobre a página. Pressione **Esc** antes para usá-los ali. Enquanto você digita em uma célula, **Esc** desfaz essa entrada e deixa a planilha aberta, e qualquer outra forma de encerrar mantém a entrada. Se as alterações não puderem ser mantidas (o arquivo ficaria grande demais), o JeffPub informa isso e permite continuar editando ou encerrar sem elas. Uma planilha girada, invertida ou cortada, uma que esteja em uma página mestra e uma que esteja em um grupo não podem ser editadas desse modo, e o JeffPub informa qual é o caso. O JeffPub ainda não tem o comando Inserir Objeto para planilhas, e um arquivo .pub guarda apenas a imagem da planilha.

## Ver todas as imagens

Clique em **Exibir > Mostrar > Gerenciador de Elementos Gráficos** para listar todas as imagens no painel **Gerenciador de Elementos Gráficos**. Selecione uma delas e clique em **Ir Para** para ir até ela, em **Salvar Como…** para salvar uma cópia, ou em **Substituir…** para escolher outro arquivo. Para imagens vinculadas, o painel também tem **Atualizar Vínculo**, **Alterar Vínculo…** e **Inserir Imagem**. Veja [Gerenciador de Elementos Gráficos](graphics-manager).

## Veja também

- [Gerenciador de Elementos Gráficos](graphics-manager)
- [Desenhar formas e linhas](shapes)
- [Mover, alinhar, agrupar e organizar objetos em camadas](arrange)
- [A guia Formato da Imagem](tab-picture-format)
