# Abrir, guardar, imprimir e exportar
<!-- keywords: tipos de letra no ficheiro, tipos de letra incorporados, tipo de letra em falta, livro eletrónico, e-book, epub, leitor de e-books, capítulos, índice, página web, html, guardar como página web, página web filtrada, correio eletrónico, eml, marcadores, marcadores pdf, shift+f5, última edição, onde parou, modelos incorporados, galeria, carta, carta de apresentação, carta comercial, currículo, fatura, ordem de trabalhos, notas da reunião, folheto, relatório, resumo, manuscrito, boletim informativo, abrir, guardar, guardar como, docx, doc, dot, odt, opendocument, rtf, ficheiros antigos, modelo, dotx, recentes, afixar, novo, fechar, imprimir, pdf, exportar, recuperar, recuperação automática, não guardado, falha, ecrã de ficheiro, formatos de ficheiro, guardar uma cópia, só de leitura, abrir como cópia, nova janela, cópia de segurança, os meus modelos, guardar como modelo, ott, reparar, abrir e reparar, danificado, palavra-passe, encriptar, proteger com palavra-passe -->

Clique em **Ficheiro**, no canto superior esquerdo, para ver o ecrã Ficheiro. Tem páginas para **Novo**, **Abrir**, **Imprimir** e **Exportar**, e comandos para **Guardar** e **Guardar como**. Prima **Esc** para voltar ao seu documento.

## Iniciar um novo documento

Prima **Ctrl+N**, ou clique em **Ficheiro > Novo** e depois em **Documento em Branco**. Um novo documento abre numa janela própria. Se a janela em que está estiver vazia e nunca tiver sido guardada, o novo documento ocupa o seu lugar.

## Abrir um documento

Prima **Ctrl+O**, ou clique em **Ficheiro > Abrir**. Clique em **Procurar** para escolher um ficheiro. O JeffWrite abre estes tipos de ficheiro:

- **.docx** é um documento.
- **.dotx** é um modelo. Um modelo abre como um novo documento feito a partir dele, pelo que o modelo se mantém como está.
- **.docm** e **.dotm** são um documento e um modelo que podem conter **macros**, pequenos programas que vêm com um ficheiro. O JeffWrite nunca as executa. Mantém-nas como estavam quando guarda como .docm ou .dotm. Se guardar como .docx ou .odt, as macros são omitidas, e o JeffWrite informa-o.
- **.txt** é texto simples, apenas as palavras. Ao abri-lo, o JeffWrite lê-o de imediato se for ASCII ou Unicode simples. Se não for, o JeffWrite pergunta em que **codificação** deve ler o ficheiro e mostra as primeiras linhas, para que veja se as letras estão corretas. Uma **codificação** é a forma como um ficheiro guarda as letras, como UTF-8 ou Windows 1252. Ao guardar como .txt, escolhe a codificação e o fim de linha, e o ficheiro guarda apenas as palavras: sem tipos de letra, imagens ou linhas de tabela.
- **.html** e **.htm** são páginas web. O JeffWrite lê as palavras, os títulos, o negrito, o itálico, o sublinhado, as cores, as listas e as tabelas. As marcas das listas com marcas e números entram como marcas escritas, e as imagens e as ligações são omitidas. Nunca transfere nada da Internet e ignora os scripts. Uma página web nunca é substituída: **Guardar** pede um novo nome e guarda um ficheiro .docx. Para criar uma página web, veja **Guardar como página web** mais abaixo.
- **.doc** e **.dot** são os tipos mais antigos de documento e modelo. O JeffWrite lê-os e guarda o que faz com eles como um novo ficheiro .docx.
- **.odt**, **.ott** e **.fodt** são ficheiros OpenDocument. O JeffWrite lê os três. Guarda ficheiros .odt, e guarda o que faz com um ficheiro .ott ou .fodt como um novo ficheiro .odt. Veja [Abrir e guardar ficheiros OpenDocument](open-odt).
- **.rtf** é Rich Text Format. O JeffWrite lê-o e guarda-o. Veja [Abrir ficheiros RTF](open-rtf).

A página **Abrir** também lista os documentos que abriu ou guardou recentemente. Clique num para o abrir. Clique com o botão direito num para o afixar no topo da lista, ou para o retirar da lista.

Se um ficheiro tiver partes que o JeffWrite ainda não consegue editar, como o esquema de uma tabela ou um cabeçalho, mantém-nas. Veja [Bem-vindo ao JeffWrite](start). Se uma parte do ficheiro não puder ser lida, o JeffWrite diz-lhe o que deixou de fora. Nesse caso, não guarda por cima desse ficheiro: **Guardar** pede um novo nome, para que o original mantenha o que a cópia perderia.

## Guardar um documento

Prima **Ctrl+S** para guardar. Na primeira vez, o JeffWrite pede um nome. **Guardar como** (F12) guarda uma cópia com um novo nome. Escolha **Modelo (*.dotx)** para guardar um modelo, **Documento com Macros (*.docm)** para manter as macros, **Texto Simples (*.txt)** para guardar apenas as palavras, ou **Formato de Texto Enriquecido (*.rtf)** para um ficheiro que outros programas possam ler. Um ficheiro que veio de um tipo mais antigo é sempre guardado com um novo nome, para que o ficheiro antigo nunca seja substituído.

## Guardar uma cópia

Clique em **Ficheiro > Guardar uma Cópia**. Escolha um nome. O JeffWrite grava o documento nesse ficheiro, e continua a trabalhar no documento que tinha. O nome e as alterações por guardar mantêm-se como estavam. Isto é útil quando quer enviar uma versão a alguém e continuar a escrever.

## Manter uma cópia de segurança

Clique em **Ficheiro > Opções** e, na página **Geral**, ative **Criar sempre cópia de segurança**. Sempre que guardar, o JeffWrite copia primeiro o ficheiro antigo para outro com o nome "Cópia de" seguido do nome do ficheiro, na mesma pasta. Se a cópia não puder ser feita, o JeffWrite pergunta se deve guardar sem ela. A resposta é Não, a menos que diga Sim, e o ficheiro mantém-se como estava. Assim, pode voltar à última versão guardada.

## Guardar como modelo

Um modelo é um documento que usa como ponto de partida. Clique em **Ficheiro > Guardar como Modelo** e escreva um nome. O modelo fica em **Os Meus Modelos**, e o documento que está a escrever não é alterado. Em **Guardar como**, pode também escolher **Modelo (*.dotx)**, ou **Modelo de Texto OpenDocument (*.ott)**, para guardar um ficheiro de modelo onde preferir.

Para iniciar um novo documento a partir do seu modelo, clique em **Ficheiro > Novo**. Os seus modelos estão listados em **Os Meus Modelos**. Clique num deles. Abre-se um novo documento com o texto e os estilos do modelo. Para retirar um modelo da lista, clique com o botão direito nele e escolha **Remover de Os Meus Modelos**.

## Outras formas de abrir um ficheiro

Na página **Abrir**, clique em **Mais Formas de Abrir**. Também pode clicar com o botão direito num nome da lista de Recentes. Cada forma pede um ficheiro, ou usa o que clicou:

- **Abrir Só para Leitura** abre o ficheiro apenas para leitura. Pode ver, deslocar, pesquisar e copiar, mas não pode alterar nada. A barra de título diz "Só de Leitura". Se premir **Guardar**, o JeffWrite pede um novo nome, pelo que o ficheiro que abriu não é alterado.
- **A barra no topo de um ficheiro aberto só para leitura** diz porquê, numa frase, e o que fazer a seguir. Começa por **Só de Leitura** e tem um botão **Guardar uma Cópia**. A frase é uma destas:
  - "Abriu este ficheiro com Abrir Só para Leitura. Para fazer alterações, use Guardar uma Cópia."
  - "Este ficheiro veio da Internet ou de outro computador. Se confiar nele, escolha Ativar Edição." A barra tem também um botão **Ativar Edição**.
  - "O autor marcou este ficheiro como final. Para fazer alterações, vá a Ficheiro, Informações, e escolha Marcar como Final."
  - "Este ficheiro está definido para abrir sempre apenas para leitura. Para fazer alterações, vá a Ficheiro, Informações, e escolha Abrir Sempre Só para Leitura."
  - "Este ficheiro está protegido contra alterações. Para fazer alterações, vá a Rever, Restringir Edição, e escolha Parar Proteção." Pode precisar da palavra-passe.
  - "Este ficheiro não pode ser alterado aqui. Para fazer alterações, use Guardar uma Cópia."
- **Abrir como Cópia** abre um novo documento com o texto do ficheiro. Não tem ficheiro próprio, por isso **Guardar** pergunta onde o colocar. O ficheiro que abriu nunca é alterado.
- **Abrir numa Nova Janela** abre o ficheiro numa janela própria, mesmo quando a janela em que está estiver vazia.
- **Abrir e Reparar** destina-se a um ficheiro .docx ou .doc danificado, por exemplo um que foi cortado ao ser copiado. Veja mais abaixo.

## Abrir e Reparar

Por vezes um ficheiro .docx ou .doc fica danificado. Uma cópia pode ter parado a meio, ou um disco pode ter cometido erros. Um ficheiro .docx é um conjunto de partes mais pequenas, como o texto, os estilos e as imagens. **Abrir e Reparar** lê todas as partes que consegue. Uma parte interrompida é mantida até ao ponto onde parou. Uma parte que não pode ser lida é omitida. Se a lista das partes ou as ligações entre elas tiverem desaparecido, o JeffWrite recria-as.

Um ficheiro .doc antigo é um grande contentor com alguns fluxos de dados dentro. Um fluxo contém o texto, e outro contém a tabela que indica onde está cada pedaço de texto e como é apresentado. Se o contentor estiver cortado ou as listas estiverem danificadas, **Abrir e Reparar** encontra esses fluxos pelo conteúdo e recupera o máximo que consegue. Quando as listas que indicam como as partes se encaixam estão danificadas, o programa segue cada parte a partir da anterior e mostra o que encontra. Esse texto pode pertencer a uma cópia mais antiga do documento ou a outra parte do ficheiro, por isso a mensagem indica o parágrafo onde começa e pede que o compare com uma cópia de segurança, se tiver uma. Se a suposição surgir antes do texto, a mensagem diz que o documento inteiro foi recomposto, e se surgir depois do texto, diz que a formatação foi recomposta. Se as imagens não puderem ser totalmente recuperadas, a mensagem di-lo. Se a tabela se perder, o texto é mantido como parágrafos simples, sem estilos, listas, tabelas ou imagens. Um ficheiro .doc com palavra-passe não pode ser reparado.

O documento reparado abre como uma cópia com um nome como "Carta reparada". Uma mensagem indica o que foi mantido até uma interrupção e o que foi omitido. O ficheiro danificado não é alterado. Guarde a cópia reparada com um nome próprio, e verifique-a antes de confiar nela.

## Recuperar trabalho não guardado

O JeffWrite guarda uma cópia de reserva do trabalho não guardado a cada poucos minutos, num ficheiro na sua própria pasta. Se o programa fechar inesperadamente, oferece essas cópias na próxima vez que o iniciar. Clique em **Ficheiro > Abrir > Recuperar trabalho não guardado** para as ver mais tarde. Pode escolher quais abrir, e guardar cada uma onde quiser.

## Começar a partir de um modelo

**Ficheiro > Novo** mostra o **Documento em Branco** e um conjunto de modelos incluídos no JeffWrite, agrupados por tipo: cartas (uma carta pessoal, uma carta de apresentação e uma carta comercial), relatórios (um relatório, um relatório com página de rosto e índice, e um resumo), um manuscrito, publicações (um boletim informativo e um folheto), currículos (um clássico e um com coluna lateral) e documentos de negócio (uma fatura, uma ordem de trabalhos e notas da reunião). Aponte para uma imagem para ver para que serve o modelo. Cada imagem é a primeira página do documento que obtém. Um **modelo** é um documento já preparado, com os seus estilos, margens e texto de exemplo. Clique num, e substitua o texto de exemplo pelo seu. Os modelos que guardou você próprio aparecem em **Os Meus Modelos**.

## Retomar onde parou

O JeffWrite lembra-se de onde estava o cursor quando guardou ou fechou um ficheiro. Da próxima vez que abrir o ficheiro, o cursor estará nesse ponto. Prima **Shift+F5** para ir aos locais que editou por último. Cada toque vai ao anterior: os últimos três locais e, depois, volta ao primeiro.

## Guardar como .odt

Um ficheiro .odt não pode conter tudo o que um ficheiro .docx pode. Ao guardar como .odt, o JeffWrite primeiro lista o que se perderia, e permite-lhe guardar um ficheiro .docx em vez disso. Veja [Informações](info).

## Imprimir

Prima **Ctrl+P**, ou clique em **Ficheiro > Imprimir**. Escolha uma impressora, as cópias e as páginas, veja cada página na pré-visualização e clique em **Imprimir**. Veja [Imprimir](print).

## Criar um PDF

Clique em **Ficheiro > Exportar > Exportar para PDF**. O PDF inclui o título, o autor, o assunto e as palavras-chave do documento, a partir de **Ficheiro > Informações** (com **Incluir propriedades do documento** ativado), a data de criação e o JeffWrite como o programa que o criou. O autor e um título criado a partir do nome do ficheiro ficam de fora quando as informações pessoais são removidas. Cada um destes campos é mantido por inteiro até 4000 carateres. Marque **Abrir o PDF após guardar** para que o ficheiro seja aberto no programa de PDF do seu computador ao ser guardado. Está desativado até o marcar. Se o computador não conseguir abrir o ficheiro, a barra de estado indica-o (o ficheiro é guardado na mesma). Escolha as páginas a incluir: todas, a página atual, ou um intervalo como 1-3, 5 (p2s3 e s3 também funcionam aqui). Depois escolha como é feito:

- **Otimizar para** tem **Padrão**, que mantém as imagens como estão, e **Tamanho mínimo**, que faz com que cada imagem não tenha mais de 150 píxeis por polegada, para que o ficheiro seja mais pequeno. Use Tamanho mínimo para um PDF que vá colocar numa página web ou enviar por correio eletrónico.
- **Incluir propriedades do documento** coloca no PDF o título, o autor, o assunto e as palavras-chave do documento.
- **Criar marcadores a partir dos títulos** transforma cada título num **marcador**, uma entrada da lista que um leitor de PDF mostra ao lado das páginas. Clique num marcador para saltar para a sua página.
- **Etiquetas de estrutura do documento para acessibilidade** marca os títulos, parágrafos, listas, tabelas (com as suas linhas de cabeçalho) e imagens (com o seu texto alternativo), e indica o idioma, para que um leitor de ecrã leia o PDF pela ordem correta.

Depois escolha um nome. O PDF tem o mesmo aspeto em qualquer computador, porque os tipos de letra ficam incluídos. O PDF que **Imprimir** cria ao escolher um ficheiro PDF também tem os marcadores e as etiquetas. Quando coloca várias páginas numa só folha, cada marcador e cada ligação vai para a folha que contém a sua página, e as páginas numa folha são lidas pela ordem em que estão dispostas: da esquerda para a direita, e depois de cima para baixo.

## Guardar como página web

Clique em **Ficheiro > Exportar** e escolha um de dois tipos de página web. Uma **página web** é um ficheiro que pode abrir em qualquer navegador.

- **Guardar como Página Web** cria um único ficheiro .html que contém as suas palavras, o respetivo aspeto e as suas imagens. Pode enviar esse ficheiro sozinho. O aspeto que mantém é o tipo de letra, o tamanho, a cor, o realce, o negrito, o itálico, o sublinhado, o alinhamento e o espaço à volta dos parágrafos.
- **Guardar como Página Web Filtrada** cria um pequeno ficheiro .html apenas com a estrutura: títulos, negrito e itálico, listas, tabelas, ligações e imagens. Não tem tipos de letra, tamanhos nem cores, para que possa dar-lhe depois o seu próprio aspeto.

Ambos mantêm títulos, listas com marcas e numeradas, tabelas com células unidas, ligações e imagens. O texto oculto, as palavras que uma alteração controlada eliminou, os comentários, os cabeçalhos, os rodapés e as notas são omitidos. Uma ligação que iniciaria um programa ou executaria um script é guardada apenas como texto.

## Guardar como livro eletrónico

Um **livro eletrónico** é um livro que lê num leitor de e-books, num telemóvel ou num tablet. O ficheiro é um **EPUB**. O texto ajusta-se a qualquer ecrã, pelo que o leitor pode aumentar ou diminuir as letras.

1. Clique em **Ficheiro > Exportar > Guardar como Livro Eletrónico (EPUB)**.
2. Verifique o **Título** e o **Autor**. Começam com o título e o autor das propriedades do documento (**Ficheiro > Informações**). Pode alterá-los apenas para este livro.
3. Ative **Usar a primeira imagem como capa** se quiser que a primeira imagem do documento seja a capa. Sem esta opção, o livro não tem capa.
4. Clique em **OK** e depois escolha onde guardar o ficheiro.

Como o livro é feito:

- Cada **Título 1** inicia um novo capítulo. As palavras antes do primeiro Título 1 formam um capítulo próprio.
- A lista de **índice** mostra todos os Títulos 1, 2 e 3, e o leitor pode ir diretamente a cada um. Os títulos menores estão no livro, mas não no índice.
- As imagens e as tabelas ficam onde as colocou. O texto alternativo de uma imagem acompanha-a, para que um leitor de ecrã possa dizer o que ela mostra.
- As notas de rodapé e as notas de fim são colocadas no fim do capítulo em que estão. Cada nota tem uma ligação de volta ao local do texto, e cada número no texto é uma ligação para a sua nota.

Um livro está sujeito a limites para que um ficheiro danificado não gere um livro enorme: até 500 capítulos, 4000 linhas no índice, 1000 imagens (nenhuma com mais de 32 MB) e 20 000 notas. O que ultrapassar um limite fica no último capítulo ou passa a texto simples, e as suas palavras nunca são eliminadas: uma imagem além do limite é substituída pelo seu texto alternativo, e uma nota além do limite não tem aspeto. Uma imagem que um leitor não consegue mostrar (um metaficheiro, um mapa de bits ou um TIFF) é convertida em PNG. Exportar novamente o mesmo documento guardado gera o mesmo livro, para que um leitor mantenha o seu lugar.

## Proteger um PDF com palavra-passe

Na caixa **Exportar para PDF**, clique em **Encriptar com uma palavra-passe…**. Escreva a palavra-passe duas vezes. Quem abrir o PDF terá de a escrever. A palavra-passe protege mesmo o ficheiro: as páginas são cifradas com encriptação forte (AES-256), e ninguém as consegue ler sem ela.

Também pode marcar **Restringir impressão, cópia e edição**, indicar uma segunda palavra-passe e escolher o que é permitido. Estas restrições são apenas um pedido. A maioria dos leitores de PDF respeita-as, mas não impedem quem queira contorná-las, por isso não confie nelas para manter um ficheiro privado.

Uma palavra-passe esquecida não pode ser recuperada, por isso guarde-a num local seguro. A palavra-passe serve apenas para esse PDF e nunca é guardada. Enquanto houver uma palavra-passe, a caixa desativa **PDF/A**, porque um ficheiro PDF/A não pode ter palavra-passe.

## Criar um PDF/A

Na caixa **Exportar para PDF**, marque **PDF/A, para conservação a longo prazo**. Um ficheiro PDF/A (PDF/A-1b) inclui todos os tipos de letra que usa, indica as suas cores e segue uma norma criada para conservar ficheiros durante muitos anos. Pode ser marcado para leitores de ecrã, e não pode ter palavra-passe.

## Criar um correio eletrónico

Clique em **Ficheiro > Exportar > Criar Correio Eletrónico** para criar um ficheiro de mensagem (.eml). Nada é enviado. Escolhe o que entra na mensagem: o documento, o documento como PDF, ou as páginas apresentadas como imagens na mensagem (as primeiras 30 páginas). Abra o ficheiro no seu programa de correio eletrónico, acrescente o destinatário e envie-o. Para um PDF, pode clicar em **Encriptar com uma palavra-passe…** na caixa; transmita a palavra-passe ao destinatário por outro meio que não a própria mensagem.

## Tipos de letra no ficheiro

Um ficheiro .docx pode conter os tipos de letra em que o seu texto está composto, para que o documento tenha o aspeto que o autor lhe deu, mesmo num computador que não tenha esses tipos de letra. O JeffWrite lê-os quando abre o ficheiro. São usados apenas para esse documento, enquanto estiver aberto. Nunca são instalados no seu computador, nenhum outro documento ou programa os vê, e desaparecem quando fecha o documento. Um tipo de letra que o ficheiro contém não conta como tipo de letra em falta.

O JeffWrite não usa um tipo de letra cuja licença do criador não permita a incorporação, um tipo de letra danificado, nem qualquer tipo de letra além dos primeiros 64 de um mesmo ficheiro. Quando isso acontece, a mensagem que vê ao abrir o ficheiro indica-o, e o texto é mostrado num tipo de letra semelhante. O ficheiro mantém os seus tipos de letra tal como estavam quando o guarda.

Para incluir nos ficheiros que guarda os tipos de letra usados no seu texto, clique em **Ficheiro > Opções**, abra a página **Guardar** e ative **Guardar tipos de letra no ficheiro**. Está desativado inicialmente. Ao guardar um ficheiro .docx, o JeffWrite inclui então os tipos de letra que vêm com ele e que o texto usa, em cada estilo usado no documento. Nunca inclui um tipo de letra cuja licença não o permita, e quando deixa algum de fora, a mensagem após a gravação indica-o pelo nome. O ficheiro fica maior, e no máximo entram 64 tipos de letra e 256 MB num só ficheiro.

## Consulte também

- [Bem-vindo ao JeffWrite](start)
- [Imprimir](print)
- [Usar o JeffWrite com o teclado](keyboard)
