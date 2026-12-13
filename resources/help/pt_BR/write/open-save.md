# Abrir, salvar, imprimir e exportar

<!-- keywords: fontes no arquivo, fontes incorporadas, fonte ausente, e-book, ebook, epub, leitor de e-book, capítulos, sumário, página da web, html, salvar como página da web, página da web filtrada, email, eml, indicadores, marcadores do pdf, shift+f5, última edição, onde parou, modelos integrados, galeria, carta, carta de apresentação, carta comercial, currículo, fatura, pauta de reunião, ata de reunião, panfleto, relatório, resumo, manuscrito, boletim informativo, abrir, salvar, salvar como, docx, doc, dot, odt, opendocument, rtf, arquivos antigos, modelo, dotx, recentes, fixar, novo, fechar, imprimir, pdf, exportar, recuperar, recuperação automática, não salvo, travamento, tela de arquivo, formatos de arquivo, salvar uma cópia, somente leitura, abrir como cópia, nova janela, cópia de backup, meus modelos, salvar como modelo, ott, reparar, abrir e reparar, danificado, senha, criptografar, proteger com senha -->

Clique em **Arquivo** no canto superior esquerdo para ver a tela Arquivo. Ela tem páginas para Novo, Abrir, Imprimir e Exportar, e comandos para Salvar e Salvar Como. Pressione **Esc** para voltar ao documento.

## Iniciar um novo documento

Pressione **Ctrl+N**, ou clique em **Arquivo > Novo** e depois em **Documento em Branco**. Um novo documento abre em uma janela própria. Se a janela em que você está estiver vazia e nunca tiver sido salva, o novo documento ocupa o lugar dela.

## Abrir um documento

Pressione **Ctrl+O**, ou clique em **Arquivo > Abrir**. Clique em **Procurar** para escolher um arquivo. O JeffWrite abre estes tipos de arquivo:

- **.docx** é um documento.
- **.dotx** é um modelo. Um modelo abre como um novo documento feito a partir dele, de modo que o modelo permanece como está.
- **.docm** e **.dotm** são um documento e um modelo que podem conter **macros**, pequenos programas que acompanham um arquivo. O JeffWrite nunca as executa, e as mantém como estavam quando você salva como .docm ou .dotm. Se você salvar como .docx ou .odt, as macros são deixadas de fora, e o JeffWrite avisa você.
- **.txt** é texto simples, apenas as palavras. Ao abrir um, o JeffWrite o lê imediatamente se for ASCII simples ou Unicode. Se não for, o JeffWrite pergunta em qual codificação ler e mostra as primeiras linhas, para que você veja se as letras estão corretas. Uma **codificação** é a forma como um arquivo armazena as letras, como UTF-8 ou Windows 1252. Ao salvar como .txt, você escolhe a codificação e os finais de linha, e o arquivo guarda apenas as palavras: sem fontes, imagens ou linhas de tabela.
- **.html** e **.htm** são páginas da web. O JeffWrite lê as palavras, os títulos, o negrito, o itálico, o sublinhado, as cores, as listas e as tabelas. Os marcadores e números das listas entram como marcas digitadas, e imagens e links são deixados de fora. Ele nunca busca nada na internet e ignora scripts. Uma página da web nunca é sobrescrita: **Salvar** pede um novo nome e salva um arquivo .docx. Para criar uma página da web, veja **Salvar como página da web** abaixo.
- **.doc** e **.dot** são os tipos antigos de documento e modelo. O JeffWrite os lê, e salva o que você fizer com eles como um novo arquivo .docx.
- **.odt**, **.ott** e **.fodt** são arquivos OpenDocument. O JeffWrite lê os três. Ele salva arquivos .odt, e salva o que você fizer com um arquivo .ott ou .fodt como um novo arquivo .odt. Veja [Abrir e salvar arquivos OpenDocument](open-odt).
- **.rtf** é Rich Text Format. O JeffWrite o lê e o salva. Veja [Abrir arquivos RTF](open-rtf).

A página **Abrir** também lista os documentos que você abriu ou salvou recentemente. Clique em um para abri-lo. Clique com o botão direito em um para fixá-lo no topo da lista, ou para removê-lo da lista.

Se um arquivo tiver partes que o JeffWrite ainda não pode editar, como o layout de uma tabela ou um cabeçalho, ele as mantém. Veja [Bem-vindo ao JeffWrite](start). Se uma parte do arquivo não puder ser lida de jeito nenhum, o JeffWrite informa o que deixou de fora. Então ele não salva por cima desse arquivo: Salvar pede um novo nome, para que o original preserve o que a cópia perdeu.

## Salvar um documento

Pressione **Ctrl+S** para salvar. Na primeira vez, o JeffWrite pede um nome. **Salvar Como** (F12) salva uma cópia com um novo nome. Escolha **Modelo (*.dotx)** para salvar um modelo, **Documento com Macros (*.docm)** para manter macros, **Texto Simples (*.txt)** para apenas as palavras, ou **Rich Text Format (*.rtf)** para um arquivo que outros programas possam ler. Um arquivo que veio de um tipo antigo é sempre salvo com um novo nome, para que o arquivo antigo nunca seja sobrescrito.

## Salvar uma cópia

Clique em **Arquivo > Salvar uma Cópia**. Escolha um nome. O JeffWrite grava o documento nesse arquivo, e você continua trabalhando no documento que tinha aberto. O nome dele e as alterações não salvas permanecem como estavam. Isso é útil quando você quer enviar uma versão a alguém e continuar escrevendo.

## Manter uma cópia de backup

Clique em **Arquivo > Opções** e, na página **Geral**, ative **Sempre criar cópia de backup**. Cada vez que você salvar, o JeffWrite primeiro copia o arquivo antigo para outro chamado "Backup de" seguido do nome dele, na mesma pasta. Se a cópia não puder ser feita, o JeffWrite pergunta se deve salvar sem ela. A resposta é Não, a menos que você diga Sim, e o arquivo permanece como estava. Assim você pode voltar à última versão salva.

## Salvar como modelo

Um modelo é um documento que você usa como ponto de partida. Clique em **Arquivo > Salvar como Modelo** e digite um nome. O modelo vai para **Meus Modelos**, e o documento que você está escrevendo não é alterado. Em **Salvar Como**, você também pode escolher **Modelo (*.dotx)** ou **Modelo de Texto OpenDocument (*.ott)** para salvar um arquivo de modelo onde preferir.

Para iniciar um novo documento a partir do seu modelo, clique em **Arquivo > Novo**. Seus modelos aparecem em **Meus Modelos**. Clique em um deles. Um novo documento abre com o texto e os estilos do modelo. Para remover um modelo da lista, clique com o botão direito nele e escolha **Remover de Meus Modelos**.

## Outras formas de abrir um arquivo

Na página **Abrir**, clique em **Mais Formas de Abrir**. Você também pode clicar com o botão direito em um nome na lista de Recentes. Cada forma pede um arquivo, ou usa aquele em que você clicou:

- **Abrir Somente Leitura** abre o arquivo apenas para leitura. Você pode ler, rolar, pesquisar e copiar, mas não pode alterar nada. A barra de título mostra "Somente Leitura". Se você pressionar **Salvar**, o JeffWrite pede um novo nome, de modo que o arquivo aberto não é alterado.
- **A barra no topo de um arquivo aberto somente para leitura** informa o motivo, em uma frase, e o que fazer em seguida. Ela começa com **Somente Leitura** e tem um botão **Salvar uma Cópia**. A frase é uma destas:
  - "Você abriu este arquivo com Abrir Somente Leitura. Para fazer alterações, use Salvar uma Cópia."
  - "Este arquivo veio da internet ou de outro computador. Se você confia nele, escolha Habilitar Edição." A barra também tem um botão **Habilitar Edição**.
  - "O autor marcou este arquivo como final. Para fazer alterações, vá em Arquivo, Informações e escolha Marcar como Final."
  - "Este arquivo está configurado para sempre abrir somente para leitura. Para fazer alterações, vá em Arquivo, Informações e escolha Sempre Abre como Somente Leitura."
  - "Este arquivo está protegido contra alterações. Para fazer alterações, vá em Revisão, Restringir Edição e escolha Interromper Proteção." Você pode precisar da senha.
  - "Este arquivo não pode ser alterado aqui. Para fazer alterações, use Salvar uma Cópia."
- **Abrir como Cópia** abre um novo documento com o texto do arquivo. Ele não tem arquivo próprio, então **Salvar** pergunta onde colocá-lo. O arquivo que você abriu nunca é alterado.
- **Abrir em Nova Janela** abre o arquivo em uma janela própria, mesmo quando a janela em que você está estiver vazia.
- **Abrir e Reparar** serve para um arquivo .docx ou .doc danificado, por exemplo um que foi interrompido ao ser copiado. Veja abaixo.

## Abrir e Reparar

Às vezes um arquivo .docx ou .doc é danificado. Uma cópia parou no meio, ou um disco cometeu erros. Um arquivo .docx é um conjunto de partes menores, como o texto, os estilos e as imagens. **Abrir e Reparar** lê cada parte que consegue. Uma parte interrompida no meio é mantida até o ponto em que parou. Uma parte que não pode ser lida é deixada de fora. Se a lista de partes ou as ligações entre elas tiverem sumido, o JeffWrite as recria.

Um arquivo .doc antigo é um grande invólucro com alguns fluxos de dados dentro. Um fluxo guarda o texto, e outro guarda a tabela que indica onde está cada trecho de texto e como ele é formatado. Se o invólucro estiver interrompido ou suas listas danificadas, **Abrir e Reparar** localiza esses fluxos pelo conteúdo e recupera o máximo possível. Quando as listas que dizem como os trechos se encaixam estão danificadas, o programa toma cada trecho para seguir o anterior, e mostra o que encontra ali. Esse texto pode pertencer a uma cópia antiga do documento ou a outra parte do arquivo, por isso a mensagem indica o parágrafo onde ele começa e pede que você compare com um backup, se tiver um. Se a suposição vier antes do texto, a mensagem diz que o documento inteiro foi remontado; se vier depois do texto, diz que a formatação foi remontada. Se as imagens não puderam ser totalmente recuperadas, a mensagem informa isso. Se a tabela estiver perdida, o texto é mantido como parágrafos simples, sem estilos, listas, tabelas ou imagens. Um arquivo .doc com senha não pode ser reparado.

O documento reparado abre como uma cópia com um nome como "Carta reparada". Uma mensagem informa o que foi mantido até uma interrupção e o que foi deixado de fora. O arquivo danificado não é alterado. Salve a cópia reparada com um nome próprio e confira-a antes de confiar nela.

## Recuperar trabalho não salvo

O JeffWrite salva uma cópia reserva do trabalho não salvo a cada poucos minutos, como um arquivo em uma pasta própria. Se o programa fechar inesperadamente, ele oferece essas cópias na próxima vez que você o iniciar. Clique em **Arquivo > Abrir > Recuperar Trabalho Não Salvo** para vê-las depois. Você pode escolher quais abrir, e pode salvar cada uma onde quiser.

## Começar a partir de um modelo

**Arquivo > Novo** mostra o **Documento em Branco** e um conjunto de modelos que vêm com o JeffWrite, agrupados por tipo: cartas (uma carta pessoal, uma carta de apresentação e uma carta comercial), relatórios (um relatório, um relatório com página de rosto e sumário, e um resumo), um manuscrito, publicações (um boletim informativo e um panfleto), currículos (um clássico e um com coluna lateral) e documentos comerciais (uma fatura, uma pauta de reunião e uma ata de reunião). Aponte para uma imagem para ver para que serve o modelo. Cada imagem é a primeira página do documento que você recebe. Um **modelo** é um documento já configurado, com seus estilos, margens e textos de exemplo. Clique em um, e substitua os textos de exemplo pelos seus. Os modelos que você salvou em casa aparecem em **Meus Modelos**.

## Continuar de onde você parou

O JeffWrite lembra onde estava o cursor quando você salvou ou fechou um arquivo. Na próxima vez que você abrir o arquivo, o cursor estará ali. Pressione **Shift+F5** para ir aos lugares que você editou por último. Cada pressionamento vai ao anterior: os últimos três lugares e depois volta ao primeiro.

## Salvar como .odt

Um arquivo .odt não comporta tudo o que um arquivo .docx comporta. Ao salvar como .odt, o JeffWrite primeiro lista o que seria perdido, e permite salvar um arquivo .docx. Veja [Informações](info).

## Imprimir

Pressione **Ctrl+P**, ou clique em **Arquivo > Imprimir**. Escolha uma impressora, as cópias e as páginas, veja cada página na visualização, e clique em **Imprimir**. Veja [Imprimir](print).

## Criar um PDF

Clique em **Arquivo > Exportar > Exportar para PDF**. O PDF leva o título, o autor, o assunto e as palavras-chave do documento a partir de **Arquivo > Informações** (com **Incluir propriedades do documento** ativado), a data em que foi criado e o JeffWrite como o programa que o criou; o autor e um título feito a partir do nome do arquivo ficam de fora quando as informações pessoais são removidas. Cada um deles é mantido inteiro até 4.000 caracteres. Marque **Abrir o PDF após salvar** para que o arquivo seja aberto no programa de PDF do seu computador quando for salvo. Essa opção fica desativada até você marcá-la. Se o seu computador não abrir o arquivo, a barra de status informa isso (o arquivo é salvo do mesmo jeito). Escolha quais páginas incluir: todas, a página atual ou um intervalo como 1-3, 5 (p2s3 e s3 também funcionam aqui). Depois escolha como o PDF será feito:

- **Otimizar para** tem **Padrão**, que mantém suas imagens como estão, e **Tamanho mínimo**, que faz cada imagem não mais nítida que 150 pixels por polegada, para que o arquivo fique menor. Use Tamanho mínimo para um PDF que você vai colocar em uma página da web ou enviar por email.
- **Incluir propriedades do documento** coloca o título, o autor, o assunto e as palavras-chave do documento no PDF.
- **Criar indicadores a partir dos títulos** transforma cada título em um **indicador**, uma entrada na lista que um leitor de PDF mostra ao lado das páginas. Clique em um indicador para ir à página dele.
- **Marcas de estrutura do documento para acessibilidade** marca os títulos, parágrafos, listas, tabelas (com suas linhas de cabeçalho) e imagens (com seu texto alternativo), e informa o idioma, para que um leitor de tela leia o PDF na ordem certa.

Em seguida, escolha um nome. O PDF tem a mesma aparência em qualquer computador, porque as fontes ficam dentro dele. O PDF que **Imprimir** cria ao escolher um arquivo PDF também tem os indicadores e as marcas. Quando ele coloca várias páginas em uma folha, cada indicador e cada link vai para a folha que contém a sua página, e as páginas de uma folha são lidas na ordem em que estão dispostas nela: da esquerda para a direita, depois de cima para baixo.

## Salvar como página da web

Clique em **Arquivo > Exportar** e escolha um de dois tipos de página da web. Uma **página da web** é um arquivo que você pode abrir em qualquer navegador.

- **Salvar como Página da Web** cria um único arquivo .html que contém suas palavras, a aparência delas e suas imagens. Você pode enviar esse único arquivo sozinho. A aparência mantida inclui a fonte, o tamanho, a cor, o realce, o negrito, o itálico, o sublinhado, o alinhamento e o espaço entre parágrafos.
- **Salvar como Página da Web Filtrada** cria um pequeno arquivo .html apenas com a estrutura: títulos, negrito e itálico, listas, tabelas, links e imagens. Ele não tem fontes, tamanhos nem cores, para que você possa definir sua própria aparência depois.

Ambos mantêm títulos, listas com marcadores e numeradas, tabelas com células mescladas, links e imagens. Texto oculto, as palavras que uma alteração controlada excluiu, comentários, cabeçalhos, rodapés e notas são deixados de fora. Um link que iniciaria um programa ou executaria um script é salvo como texto simples.

## Salvar como e-book

Um **e-book** é um livro que você lê em um leitor de e-book, um celular ou um tablet. O arquivo é um **EPUB**. As palavras se ajustam a qualquer tela, e o leitor pode aumentar ou diminuir as letras.

1. Clique em **Arquivo > Exportar > Salvar como E-book (EPUB)**.
2. Confira o **Título** e o **Autor**. Eles começam com o título e o autor nas propriedades do seu documento (**Arquivo > Informações**). Você pode alterá-los apenas para este livro.
3. Ative **Usar a primeira imagem como capa** se quiser que a primeira imagem do documento seja a capa. Sem isso, o livro não terá capa.
4. Clique em **OK** e depois escolha onde salvar o arquivo.

Como o livro é feito:

- Cada **Título 1** inicia um novo capítulo. As palavras antes do primeiro Título 1 formam um capítulo próprio.
- A lista de **sumário** mostra todos os Títulos 1, 2 e 3, e o leitor pode ir diretamente a cada um. Títulos menores ficam no livro, mas não no sumário.
- Imagens e tabelas ficam onde você as colocou. O texto alternativo de uma imagem vai junto com ela, para que um leitor de tela possa dizer o que ela mostra.
- Notas de rodapé e notas de fim são colocadas no fim do capítulo em que estão. Cada nota tem um link de volta ao ponto do texto, e cada número no texto é um link para a sua nota.

Um livro tem limites, para que um arquivo danificado não gere um livro enorme: até 500 capítulos, 4.000 linhas no sumário, 1.000 imagens (nenhuma com mais de 32 MB) e 20.000 notas. O que passar de um limite fica no último capítulo, ou vira texto simples, e suas palavras nunca são descartadas: uma imagem além do limite é substituída pelo seu texto alternativo, e uma nota além do limite não tem formatação. Uma imagem que o leitor não consegue mostrar (um metarquivo, um bitmap ou um TIFF) é convertida em PNG. Exportar o mesmo documento salvo novamente gera o mesmo livro, para que o leitor mantenha o seu lugar.

## Proteger um PDF com senha

Na caixa **Exportar para PDF**, clique em **Criptografar com senha…**. Digite a senha duas vezes. Quem abrir o PDF terá de digitá-la. A senha realmente protege o arquivo: as páginas são embaralhadas com criptografia forte (AES-256), e ninguém consegue lê-las sem ela.

Você também pode marcar **Restringir impressão, cópia e edição**, informar uma segunda senha e escolher o que é permitido. Essas restrições são apenas um pedido. A maioria dos leitores de PDF as respeita, mas elas não impedem quem queira contorná-las, então não conte com elas para manter um arquivo privado.

Uma senha esquecida não pode ser recuperada, por isso guarde-a em um lugar seguro. A senha vale apenas para esse PDF e nunca é salva. A caixa desativa **PDF/A** enquanto uma senha estiver definida, porque um arquivo PDF/A não pode ter senha.

## Criar um PDF/A

Na caixa **Exportar para PDF**, marque **PDF/A, para guardar por muito tempo**. Um arquivo PDF/A (PDF/A-1b) contém todas as fontes que usa, nomeia suas cores e segue um padrão criado para guardar arquivos por muitos anos. Ele pode ter marcações para leitores de tela, e não pode ter senha.

## Criar um email

Clique em **Arquivo > Exportar > Criar um Email** para criar um arquivo de mensagem (.eml). Nada é enviado. Você escolhe o que vai na mensagem: o documento, o documento em PDF, ou as páginas exibidas como imagens na mensagem (as primeiras 30 páginas). Abra o arquivo no seu programa de email, informe o destinatário e envie. Para um PDF, você pode clicar em **Criptografar com senha…** na caixa; informe a senha à pessoa por outro meio que não a própria mensagem.

## Fontes no arquivo

Um arquivo .docx pode trazer as fontes em que o texto está composto, para que o documento tenha a aparência que o autor lhe deu, mesmo em um computador que não tenha essas fontes. O JeffWrite as lê quando abre o arquivo. Elas são usadas apenas por esse documento, enquanto ele estiver aberto. Nunca são instaladas no seu computador, nenhum outro documento ou programa as enxerga, e desaparecem quando você fecha o documento. Uma fonte que o arquivo traz não é considerada uma fonte ausente.

O JeffWrite não usa uma fonte cuja licença do fabricante proíba a incorporação, uma fonte danificada, nem nenhuma fonte além das primeiras 64 em um mesmo arquivo. Quando isso acontece, a mensagem que você vê ao abrir o arquivo informa, e o texto é mostrado em uma fonte semelhante. O arquivo mantém as fontes como estavam quando você o salvar.

Para colocar as fontes usadas no seu texto nos arquivos que você salva, clique em **Arquivo > Opções**, abra a página **Salvar** e ative **Salvar fontes no arquivo**. Essa opção vem desativada. Ao salvar um arquivo .docx, o JeffWrite então inclui as fontes que vêm com ele e que o texto usa, em cada estilo que o documento utiliza. Ele nunca inclui uma fonte cuja licença não permita, e quando deixa uma de fora, a mensagem após o salvamento informa seu nome. Isso aumenta o tamanho do arquivo, e no máximo 64 fontes e 256 MB entram em um mesmo arquivo.

## Veja também

- [Bem-vindo ao JeffWrite](start)
- [Imprimir](print)
- [Usar o JeffWrite com o teclado](keyboard)
