# O painel Formatar Forma e a guia Formato da Forma

<!-- keywords: formatar forma, formatar imagem, painel formatar, painel, formato da forma, ctrl+1, preenchimento, preenchimento sólido, gradiente, paradas de gradiente, parada, preenchimento com imagem, textura, lado a lado, padrão, linha, contorno, espessura, tipo composto, tipo de traço, tipo de extremidade, tipo de junção, setas, seta inicial, seta final, efeitos, sombra, reflexo, brilho, bordas suaves, tamanho, altura, rotação, escala, bloquear proporção, posição, caixa de texto, margens, alinhamento vertical, direção do texto, ajuste, reduzir texto no excesso, redimensionar forma para ajustar ao texto, quebra de texto, colunas, texto alternativo, título, descrição, decorativo, correções de imagem, brilho, contraste, recolorir, preto e branco, transparência, cortar, preenchimento da forma, contorno da forma, efeitos de forma, ferramentas de desenho, alterar forma, editar pontos, mesclar formas, união, combinar, subtrair, interseção, fragmentar, estilos de forma, estilos rápidos, estilo, cores do tema, destaque, estilos de texto artístico, preenchimento do texto, contorno do texto, efeitos de texto, transformar, letras -->

O **painel Formatar Forma** é um painel à direita da janela. Ele mostra como estão os objetos que você selecionou e permite alterá-los. Uma **forma**, uma **caixa de texto**, uma **linha** e uma **imagem** usam esse painel. Ele tem uma página para o preenchimento e a linha, uma para efeitos, uma para tamanho e posição e, para imagens, uma para as cores da imagem.

## Abrir e fechar

- Selecione um objeto e pressione **Ctrl+1**.
- Ou clique com o botão direito no objeto e escolha **Formatar Forma…**. (Para uma imagem, o comando é **Formatar Imagem…**.)
- Ou clique em **Painel Formatar** na guia **Formato da Forma**. Um segundo clique fecha o painel.
- Ou clique no pequeno botão no canto de um grupo da guia **Formato da Forma**. O canto de **Estilos de Forma** abre a página **Preenchimento e Linha**, e o canto de **Tamanho** abre a página **Tamanho e Propriedades**.

Para fechar o painel, clique no **×** no canto superior direito ou clique em **Painel Formatar** de novo. O JeffDeck lembra se o painel estava aberto, então ele abre do mesmo jeito na próxima vez que você iniciar o programa.

## Como o painel funciona

- **Ele acompanha a seleção.** Clique em outro objeto e o painel passa a mostrar esse objeto. Quando nada está selecionado, ele informa isso.
- **Vários objetos de uma vez.** Selecione mais de um e cada alteração vai para todos. Onde os valores são diferentes, a caixa fica em branco. Ao alterar a caixa, cada objeto recebe o seu valor. Cada objeto mantém tudo o que você não alterou. Por exemplo, três formas com três cores diferentes mantêm suas cores quando você muda a transparência.
- **Cada alteração é uma etapa.** **Ctrl+Z** desfaz uma alteração. Ao arrastar um controle deslizante, os objetos seguem o ponteiro, e o arrasto inteiro conta como uma etapa. Ela é registrada quando você solta o botão. Um número mantido pressionado com as setas do teclado funciona do mesmo jeito.
- **Um grupo** recebe um preenchimento, uma linha ou um efeito para tudo o que estiver dentro dele. Tamanho e posição são próprios do grupo.
- **Objetos bloqueados** mantêm tamanho e posição.

As guias aparecem como ícones no topo: **Preenchimento e Linha**, **Efeitos**, **Tamanho e Propriedades** e, quando você selecionou apenas imagens, **Imagem**. Aponte para um ícone para ver o nome dele. Cada página é uma coluna de **seções**. Clique no nome de uma seção para recolhê-la ou abri-la.

## Preenchimento e Linha

**Preenchimento** é a cor ou a imagem dentro de uma forma. Escolha um tipo:

- **Sem preenchimento** deixa o interior transparente.
- **Preenchimento sólido** é uma cor só. **Cor** abre as cores do tema. **Transparência** indica quanto aparece através do objeto: 0% oculta o que está atrás, e 100% deixa tudo visível.
- **Preenchimento com gradiente** mistura cores. **Tipo** pode ser **Linear** (ao longo de uma linha), **Radial** (a partir do centro), **Retangular** ou **Caminho** (ao longo do contorno). Um gradiente linear também tem **Ângulo**: 0° vai da esquerda para a direita, e 90° vai de cima para baixo.
  - A barra mostra as cores. Cada pequeno marcador abaixo dela é uma **parada**, um ponto em que a cor é exatamente a que você escolheu. Clique em um marcador para selecioná-lo e depois defina a **Cor**, a **Posição** de 0% a 100% e a **Transparência**.
  - Arraste um marcador, ou pressione as setas **Esquerda** e **Direita**, para movê-lo. Pressione **Cima** e **Baixo** para escolher outro marcador. **Adicionar Parada** cria uma nova no meio do caminho até a próxima. **Remover Parada**, ou a tecla **Delete**, elimina a selecionada. Um gradiente mantém pelo menos duas paradas. Você também pode clicar duas vezes na barra para adicionar uma parada onde clicou.
- **Preenchimento com imagem ou textura** cobre o interior com uma imagem de um arquivo. Clique em **Inserir…** e escolha um arquivo. Marque **Colocar imagem lado a lado como textura** para repetir a imagem por toda a forma, na **Escala** que você definir. Deixe a opção desmarcada para esticar a imagem até caber na forma. **Transparência** também funciona aqui.
- **Preenchimento com padrão** é uma pequena imagem que se repete, como listras ou pontos. Clique em um dos 13 padrões e escolha a cor de **Primeiro plano** (as linhas) e a cor de **Plano de fundo** (o espaço entre elas).

**Linha** é a borda de uma forma ou a própria linha. Escolha **Sem linha**, **Linha sólida** ou **Linha com gradiente**. Uma linha com gradiente mistura cores ao longo do seu comprimento. Depois defina:

- **Cor** e **Transparência**, ou as paradas do gradiente.
- **Espessura**, em pontos. Um ponto equivale a 1/72 de polegada.
- **Tipo composto**: uma linha simples, ou duas ou três linhas lado a lado, uma grossa e outra fina.
- **Tipo de traço**: sólido, pontos ou tracejado.
- **Tipo de extremidade**: a aparência da ponta de uma linha. **Plana** termina na ponta, **Redonda** acrescenta um semicírculo, e **Quadrada** acrescenta um meio quadrado.
- **Tipo de junção**: a aparência de um canto. **Redondo**, **Bisel** (cortado) ou **Malhete** (pontiagudo).
- **Tipo de seta inicial**, **Tamanho da seta inicial**, **Tipo de seta final** e **Tamanho da seta final**, para uma linha que tenha pontas. A borda de uma forma não tem pontas, então essas opções aparecem só quando uma linha está selecionada.

## Efeitos

Um **efeito** é um visual acrescentado ao redor de um objeto. Cada seção tem uma caixa para ativá-lo, uma lista de **Predefinições** para começar e caixas para ajustá-lo. Uma predefinição apenas preenche as caixas. Você pode alterar qualquer uma delas depois.

- **Sombra**: uma cópia escura atrás do objeto. **Cor** e **Transparência** funcionam como no preenchimento. **Tamanho** deixa a sombra maior ou menor que o objeto, a partir do centro dele. **Desfoque** suaviza a borda da sombra. **Ângulo** indica para onde ela cai (0° é para a direita, 90° é para baixo), e **Distância** indica o quanto ela se afasta.
- **Reflexo**: uma cópia esmaecida e invertida embaixo do objeto. **Transparência** é o quão tênue ela começa. **Tamanho** é até onde ela se apaga. **Distância** é o espaço entre o objeto e o reflexo. **Desfoque** suaviza o reflexo.
- **Brilho**: um halo suave de cor ao redor do objeto. **Cor**, **Tamanho** e **Transparência**.
- **Bordas Suaves**: esmaece a borda do objeto até o que está atrás dele. **Tamanho** é a largura do esmaecimento.

## Tamanho e Propriedades

**Tamanho**:

- **Altura** e **Largura** usam a unidade escolhida nas opções (centímetros, por exemplo). Você pode digitar outra unidade, como **5 cm** ou **2 pol.**.
- **Rotação** gira o objeto, em graus. **Mais Opções de Rotação**, no menu **Organizar**, abre esta página.
- **Redimensionar a partir de** escolhe o ponto do objeto que permanece no lugar quando você digita uma nova **Altura** ou **Largura**: um canto, o meio de um lado ou o **Centro**. Começa em **Superior esquerdo**. É uma escolha desta página e não é salva com o arquivo.
- **Altura da escala** e **Largura da escala** são porcentagens. Para uma imagem, 100% é o tamanho que a imagem tem no arquivo dela. Para os demais objetos, indicam 100% e aumentam ou diminuem o objeto na porcentagem que você digitar.
- **Bloquear proporção** mantém as proporções: uma nova largura altera a altura na mesma medida, e vice-versa. Uma imagem começa com essa opção ativada. Ela também define se arrastar um canto mantém as proporções. Mantenha **Shift** pressionado ao arrastar para fazer o contrário.

**Posição**: **Posição horizontal** e **Posição vertical** indicam onde o objeto está, medidas a partir do canto superior esquerdo do slide. **Posição a partir de** escolhe o que é medido: o **canto superior esquerdo** do objeto ou o seu **Centro**. Um número que você digitar coloca esse ponto no lugar indicado. A escolha altera apenas o que as caixas mostram; o objeto e o arquivo salvo são os mesmos em qualquer caso.

**Caixa de Texto** aparece para caixas de texto e formas:

- **Alinhamento vertical** coloca o texto no topo, no meio ou na base. As opções **Centralizado** também centralizam o bloco de texto no meio da caixa.
- **Direção do texto** gira todo o texto em um quarto de volta. É para caixas de texto.
- **Ajuste** define o que acontece quando há mais texto do que espaço. **Não ajustar** deixa o texto ultrapassar a caixa. **Reduzir texto no excesso** diminui as letras para caber. **Redimensionar forma para ajustar ao texto** deixa a caixa mais alta ou mais baixa para acomodar o texto. Essas duas últimas são para caixas de texto. O texto em uma forma mantém o tamanho.
- **Margem esquerda**, **Margem direita**, **Margem superior** e **Margem inferior** são o espaço entre a borda e o texto.
- **Quebra de texto na forma**: quando está ativada, uma linha de texto quebra na borda. Quando está desativada, a linha continua até você pressionar Enter.
- **Colunas** e **Espaçamento** definem o número de colunas de texto e a distância entre elas.

**Texto alternativo** é para pessoas que não enxergam o slide. Um leitor de tela o lê em voz alta.

- **Título** é um nome curto.
- **Descrição** diz o que o objeto mostra ou por que ele está ali. Pressione **Tab** ou clique fora para manter o que você digitou.
- **Marcar como decorativo** serve para objetos que apenas acrescentam efeitos visuais, como uma linha sob um título. O leitor de tela o ignora, e o JeffDeck não pede descrição para ele.

## Imagem

Quando apenas imagens estão selecionadas, a página **Imagem** mostra:

- **Brilho** e **Contraste** deixam a imagem mais clara ou mais escura, e aumentam ou diminuem a diferença entre as partes claras e escuras.
- **Recolorir** pode deixar a imagem em **Escala de cinza**, ou em **Preto e branco**. **Nível de preto e branco** define o quão clara uma área precisa ser para virar branca.
- **Saturação** deixa as cores mais fortes ou mais fracas: -100% é cinza, 0% mantém as cores como estão, e 100% é o máximo de intensidade.
- **Transparência** permite que o que está atrás da imagem apareça.
- **Cortar** mostra onde fica a imagem inteira em relação à moldura. **Largura da imagem** e **Altura da imagem** são o tamanho da imagem inteira. **Deslocamento X** e **Deslocamento Y** a movem a partir do centro da moldura. O que fica fora da moldura é cortado, mas não apagado. Para alças que você pode arrastar, use **Cortar** na guia **Formato da Imagem**.

Essas alterações nunca mexem nos dados da imagem. Elas são salvas ao lado dela.

## A guia Formato da Forma

A guia **Formato da Forma** aparece quando uma forma, uma caixa de texto, uma linha ou um grupo deles está selecionado. Ela some quando você seleciona uma imagem, uma tabela ou nada.

- **Formas** tem **Alterar Forma**. Ela troca as formas selecionadas por outra forma da lista em **Inserir > Formas**. O texto, o preenchimento, a linha, os efeitos, a posição e o tamanho continuam como estavam. As alças amarelas da forma voltam às da nova forma, e os pontos que você moveu à mão são substituídos. O comando serve apenas para formas, não para caixas de texto, linhas ou imagens. É uma única etapa, então **Ctrl+Z** restaura a forma anterior.
- **Estilos de Forma** começa com uma galeria de visuais prontos e tem **Preenchimento da Forma**, **Contorno da Forma** e **Efeitos de Forma**.
  - **A galeria** tem quatro linhas: **Somente contorno** (uma linha, sem preenchimento), **Efeito sutil**, **Efeito moderado** e **Efeito intenso** (cada um com preenchimento e linha, e os dois últimos com sombra, mais forte à medida que você desce). Cada linha tem seis miniaturas, uma para cada uma das seis cores de destaque do seu tema. Aponte para uma miniatura para ver o nome dela e clique para aplicar esse visual a todas as formas selecionadas. É uma única etapa.
  - Um estilo vem do tema: os preenchimentos, as linhas e as sombras são do próprio tema, na cor de destaque escolhida. A mesma miniatura muda em outro tema, e a miniatura mostra o que ela aplica no tema que você está usando. A forma guarda qual estilo ela tem. Um estilo também define a cor das palavras dentro da forma, exceto as palavras que você colorir manualmente.
  - **Preenchimento da Forma**, **Contorno da Forma** e **Efeitos de Forma** abrem cada um um menu com as opções acima, assim você não precisa do painel para as opções mais comuns. Eles alteram apenas uma parte de um estilo e mantêm o restante. A última opção de cada menu, como **Mais Opções de Preenchimento…**, abre o painel na página correspondente.
  - **Preenchimento da Forma**: as cores do tema, **Sem Preenchimento**, **Mais Cores de Preenchimento…**, **Imagem…** e **Gradiente** (seis visuais iniciais).
  - **Contorno da Forma**: as cores, **Sem Contorno**, **Espessura**, **Traços** e **Setas**.
  - **Efeitos de Forma**: **Sombra**, **Reflexo**, **Brilho** e **Bordas Suaves**, cada um com suas predefinições.
- **Estilos de Texto Artístico** altera as letras das palavras em uma forma ou em uma caixa de texto, e também no Texto Artístico. Enquanto você digita em uma caixa, ele altera as palavras selecionadas. Quando você seleciona a própria caixa, ele altera todas as suas palavras. Quando você seleciona um Texto Artístico, ele altera o Texto Artístico. Fica desativado para um objeto que não tem palavras.
  - **A galeria** tem os mesmos estilos de **Inserir > Texto Artístico**. Nas palavras de uma forma, um estilo dá às letras o seu preenchimento, o seu contorno e a sua sombra, e mantém a fonte. No Texto Artístico, ele aplica o estilo inteiro (a fonte e a curvatura também), mantendo as palavras e o tamanho.
  - **Preenchimento do Texto**: as cores do tema, **Sem Preenchimento** (letras transparentes, de modo que só o contorno aparece), **Mais Cores de Preenchimento…** e **Gradiente** (seis visuais iniciais, a partir da cor que as letras têm).
  - **Contorno do Texto**: as cores, **Sem Contorno**, **Mais Cores de Contorno…** e **Espessura**. Um contorno começa com um ponto de largura.
  - **Efeitos de Texto**: **Sombra**, **Reflexo** e **Brilho**, cada um com suas predefinições, e **Transformar**. Cada efeito que você acrescenta fica ao lado dos outros. **Transformar** curva o Texto Artístico em arco, círculo, onda e outras formas. As palavras em uma forma não são curvadas, então a opção fica desativada para elas.
- **Acessibilidade** tem **Texto Alternativo**. Ele abre o painel na seção **Texto Alternativo**, com o cursor na descrição.
- **Tamanho** tem as caixas **Altura** e **Largura**. Digite um número para alterar o tamanho de todos os objetos selecionados.
- **Formatar** tem **Painel Formatar**, que abre e fecha o painel.

Cada opção de um menu é uma etapa, como uma alteração no painel.

## Remodelar uma forma e mesclar formas

- **Editar Pontos** (em **Formas**) mostra um quadrado branco em cada ponto do contorno da forma selecionada. Arraste um ponto para movê-lo. **Ctrl** + clique em um ponto para excluí-lo, ou **Ctrl** + clique em uma borda para acrescentar um ponto. **Shift** + clique coloca um ponto seu na forma, para que conectores se prendam a ele, ou remove esse ponto. Pressione **Esc**, ou clique fora da forma, quando terminar; iniciar uma apresentação de slides ou o Modo de Exibição de Leitura também encerra a edição. A primeira alteração transforma a forma em uma forma livre. Cada alteração é uma etapa de Desfazer, e um furo na forma continua sendo um furo.
- **Mesclar Formas** (em **Formas**) transforma duas ou mais formas do slide em novas formas. **União** cria uma única forma com tudo o que elas cobrem. **Combinar** mantém o que apenas uma delas cobre e recorta onde elas se sobrepõem. **Subtrair** remove as outras da forma que você selecionou primeiro. **Interseção** mantém apenas o que todas cobrem. **Fragmentar** corta as formas em todas as partes que elas formam.

A nova forma tem o preenchimento, a linha, os efeitos, o link e as animações da forma que você selecionou primeiro, e fica no lugar das formas antigas. As formas antigas são removidas, e com elas as suas animações. O texto das formas é removido, e se mais de uma tiver texto, você será perguntado antes. Você pode mesclar até 64 formas de uma vez. Os comandos ficam desativados para formas dentro de um grupo (selecione o grupo inteiro) e para mais de 64 formas. Uma mesclagem que resultaria em mais de 256 partes, ou que levaria tempo demais, é recusada com uma mensagem. Uma mesclagem demorada roda em segundo plano, com uma caixa onde você pode clicar em **Cancelar**. Uma forma mesclada é uma forma livre, então **Editar Pontos** pode remodelá-la, e ela é salva em arquivos `.pptx` e `.odp` como qualquer outra forma.

## Usar com o teclado

- **Ctrl+1** abre o painel, e o teclado passa para as suas guias. Use as setas **Esquerda** e **Direita** para ir de guia em guia, e **Tab** para avançar para as seções e caixas.
- **Espaço** ou **Enter** no nome de uma seção a recolhe ou abre.
- Em uma caixa de número, **Cima** e **Baixo** alteram o número um pouco. Digite um número e pressione **Enter** para aplicá-lo.
- **Esc** devolve o teclado ao slide.

## Nos arquivos

Um arquivo .pptx guarda todas as configurações acima. Um arquivo .odp também as guarda, mas não tem lugar para algumas delas, então o JeffDeck as grava de uma forma que só o JeffDeck lê: uma linha com gradiente, uma linha de duas ou três pinceladas, um reflexo, o tamanho de uma sombra, a trava de proporção, as colunas, a marca de decorativo e o estilo que uma forma tem. Nas letras, são salvos o preenchimento com gradiente, o contorno, o brilho, o reflexo, o desfoque de uma sombra e as letras transparentes. Outro programa que abra esse .odp mostra a linha na sua primeira cor, como linha simples, e sem o reflexo, e mostra as letras simples, em uma só cor, com uma sombra sem desfoque. O JeffDeck restaura todos eles. Um preenchimento com padrão é salvo como a tramagem ou a cor sólida mais próxima, e o nível de preto e branco de uma imagem não é salvo em um arquivo .odp.

Um estilo é salvo em um arquivo .pptx da mesma forma que os outros programas o salvam. A forma indica qual dos visuais do tema ela usa (uma linha, um preenchimento, uma sombra e uma cor de texto, cada um em uma cor de destaque), e suas próprias configurações registram apenas o que você alterou depois. Assim, uma forma que você alterou mantém a sua alteração, e uma forma que você não alterou aparece do jeito que o tema a define, onde quer que o arquivo seja aberto. Uma forma em um arquivo que você abre mantém o estilo da mesma forma. O contorno e o preenchimento com gradiente das letras também são salvos em um arquivo .pptx.

## Veja também

- [Formas, imagens, tabelas e Texto Artístico](objects)
- [Digitar e formatar texto](text)
- [Guia Página Inicial](tab-home)
- [Usar o JeffDeck com o teclado](keyboard)
