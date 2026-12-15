# Abrir e guardar apresentações
<!-- keywords: macros, macro-enabled, pptm, potm, ppsm, abrir, guardar, guardar como, otp, libreoffice, deixados de fora, fechar, novo, ficheiros recentes, afixados, tipos de ficheiro, pptx, potx, ppsx, ppt, odp, modelo, apresentação de diapositivos, mudar o nome, Ctrl+S, cópia de segurança, formatos de ficheiro, ficheiros antigos, documento OpenDocument, mantidos, não mostrados, tipos de letra, incorporar tipos de letra, tipos de letra incorporados, tipo de letra em falta, guardar uma cópia, só de leitura, abrir como cópia, nova janela, cópia de segurança, Os Meus Modelos, guardar como modelo, reparar, abrir e reparar, danificado -->

O JeffDeck guarda o seu trabalho em ficheiros .pptx e em ficheiros .odp, e abre vários tipos de ficheiros de apresentação.

## Iniciar uma nova apresentação

Prima Ctrl+N. Abre-se uma nova janela com uma apresentação em branco. Ou clique em **Ficheiro > Novo** e depois em **Apresentação em Branco**. Se a janela em que está contiver uma apresentação nova que ninguém alterou, a apresentação em branco substitui-a. Caso contrário, abre-se numa janela própria.

## Guardar

Prima Ctrl+S, ou clique em **Ficheiro > Guardar**. Da primeira vez, o JeffDeck pede um nome e um local. Depois disso, Guardar substitui o ficheiro pelo seu trabalho mais recente. Uma mensagem na parte inferior diz "Guardado" e o nome do ficheiro.

Um asterisco (*) depois do nome na barra de título indica que tem alterações que ainda não guardou. Guarde com frequência. Se o JeffDeck parar inesperadamente, consulte [Recuperar trabalho não guardado](recover).

Se uma mensagem disser que alguns objetos "não podem ser guardados neste tipo de ficheiro ainda", o ficheiro é guardado, mas o JeffDeck não tinha forma de escrever esses objetos. Guarde também o ficheiro original. Ao guardar um ficheiro .odp, a mensagem indica o que esse tipo de ficheiro não consegue conter. A secção "Guardar como um ficheiro .odp" abaixo explica o que não pode ser contido.

## Guardar com um novo nome ou tipo

Clique em **Ficheiro > Guardar Como**, ou prima F12. Escreva um nome, escolha o tipo e clique em **Guardar**. As opções são:

- **Apresentação (*.pptx)** é a escolha normal.
- **Modelo (*.potx)** guarda os diapositivos como padrão para começar novas apresentações.
- **Apresentação de diapositivos (*.ppsx)** guarda uma apresentação para ser reproduzida.
- **Apresentação com Macros (*.pptm)**, **Modelo com Macros (*.potm)** e **Apresentação de Diapositivos com Macros (*.ppsm)** são os mesmos três tipos para uma apresentação que contém **macros**. Uma macro é um pequeno programa que acompanha um ficheiro. O JeffDeck nunca executa macros, e nunca as lê nem as mostra. Se abrir um destes ficheiros e o guardar com o mesmo tipo, as macros são mantidas exatamente como estavam. Se o guardar como .pptx, .potx ou .ppsx, as macros são deixadas de fora, e o JeffDeck avisa-o. Uma apresentação sem macros também pode ser guardada com estes tipos, mas não tem macros para manter. Se as macros de um ficheiro forem demasiado grandes para serem mantidas (mais de 32 MB numa parte, ou 64 MB no total), o JeffDeck deixa-as de fora e avisa-o ao abrir o ficheiro.
- **Apresentação OpenDocument (*.odp)** guarda os diapositivos no tipo de ficheiro usado pelo LibreOffice e por outros programas gratuitos.
- **Modelo de Apresentação OpenDocument (*.otp)** é a forma de modelo deste tipo.

Se omitir a extensão, o JeffDeck acrescenta a que corresponde ao tipo. Depois de guardar, a barra de título mostra o novo nome, e continua a trabalhar no novo ficheiro.

Uma apresentação aberta a partir de um modelo é guardada como nova apresentação: **Guardar** pede um nome, para que o modelo fique como estava. O mesmo acontece com uma apresentação aberta a partir de um ficheiro .ppt, .pps ou .pot antigo. Uma apresentação aberta a partir de um ficheiro .odp é guardada novamente como ficheiro .odp, no mesmo ficheiro.

## Guardar uma cópia

Clique em **Ficheiro > Guardar uma Cópia** e escolha um nome. O JeffDeck grava a apresentação nesse ficheiro, e continua a trabalhar no que tinha aberto. O nome e as alterações não guardadas mantêm-se como estavam.

## Manter uma cópia de segurança

Clique em **Ficheiro > Opções** e, no separador **Geral**, ative **Criar sempre cópia de segurança**. Sempre que guardar, o JeffDeck copia primeiro o ficheiro antigo para outro com o nome "Cópia de segurança de" seguido do nome do ficheiro, na mesma pasta. Se a cópia não puder ser feita, a aplicação pergunta se deve guardar sem ela. A resposta é Não, a menos que diga Sim, e o ficheiro mantém-se como estava.

## Guardar como modelo

Um modelo é uma apresentação que usa como ponto de partida. Clique em **Ficheiro > Guardar como Modelo** e escreva um nome. O modelo (um ficheiro **.potx**) é colocado em **Os Meus Modelos**, e a sua apresentação não é alterada. Para começar uma nova apresentação a partir dele, clique em **Ficheiro > Novo** e clique no modelo em **Os Meus Modelos**. A nova apresentação ainda não tem ficheiro próprio, por isso o modelo não é alterado. Para remover um modelo da lista, clique com o botão direito nele e escolha **Remover de Os Meus Modelos**.

## Abrir

Prima Ctrl+O para escolher um ficheiro de imediato. Ou clique em **Ficheiro > Abrir**, e depois em **Procurar**, ou num nome em **Afixados** ou **Apresentações Recentes**.

O ficheiro abre-se nesta janela se contiver uma apresentação nova que ninguém alterou. Caso contrário, abre-se numa janela própria.

Clique com o botão direito num nome da lista para **Afixar na lista** (fica no topo), **Desafixar da lista** ou **Remover da lista**. Um nome a cinzento significa que o JeffDeck não consegue encontrar esse ficheiro neste momento.

## Outras formas de abrir um ficheiro

Na página **Abrir**, clique em **Mais Formas de Abrir**. Também pode clicar com o botão direito num nome da lista Recentes.

- **Abrir Só de Leitura** abre a apresentação apenas para leitura. Pode ver, percorrer os diapositivos e copiar, mas não pode alterar nada. A barra de título diz "Só de Leitura". Se premir **Guardar**, o JeffDeck pede um novo nome, para que o ficheiro aberto não seja alterado.
- **A barra no topo de um ficheiro aberto só para leitura** indica o motivo, numa frase, e o que fazer a seguir. Começa por **Só de Leitura** e tem um botão **Guardar uma Cópia**. A frase é uma destas:
  - "Abriu este ficheiro com Abrir Só de Leitura. Para fazer alterações, use Guardar uma Cópia."
  - "Este ficheiro veio da Internet ou de outro computador. Se confia nele, escolha Ativar Edição." A barra tem também um botão **Ativar Edição**.
  - "O autor marcou este ficheiro como final. Para fazer alterações, vá a Ficheiro, Informações e escolha Marcado como Final."
  - "Este ficheiro está definido para abrir sempre só para leitura. Para fazer alterações, vá a Ficheiro, Informações e escolha Abre Sempre Só para Leitura."
  - "Este ficheiro não pode ser alterado aqui. Para fazer alterações, use Guardar uma Cópia."
- **Abrir como Cópia** abre os diapositivos como uma nova apresentação sem ficheiro próprio. **Guardar** pergunta onde a colocar.
- **Abrir numa Nova Janela** abre o ficheiro numa janela própria, mesmo quando a janela em que está estiver vazia.
- **Abrir e Reparar** destina-se a um ficheiro .pptx ou .ppt danificado, por exemplo um que foi cortado ao ser copiado. O JeffDeck recupera o máximo que consegue: lê cada parte que pode, mantém uma parte que parou a meio até ao ponto onde parou, e deixa de fora uma parte que não consegue ler. Num ficheiro .ppt antigo, encontra os diapositivos pelo conteúdo, quando as listas que indicam onde estão guardados estão danificadas ou perdidas. Quando as listas que indicam como as partes do ficheiro se ligam estão danificadas, o programa toma cada parte como seguimento da anterior, e mostra o que encontra. Essa parte pode pertencer a uma cópia mais antiga da apresentação ou a outra parte do ficheiro, por isso a mensagem indica o diapositivo onde começa e pede que a compare com uma cópia de segurança, se tiver uma. Se a suposição surgir antes do primeiro diapositivo, a mensagem indica que a apresentação inteira foi recomposta. Se não foi possível recuperar totalmente as imagens, a mensagem di-lo. Se a lista que dá a ordem dos diapositivos estiver perdida, os diapositivos surgem na ordem em que foram guardados, que pode não ser a ordem original. Um ficheiro com palavra-passe não pode ser reparado. Os diapositivos reparados abrem-se como cópia chamada "Reparado" seguido do nome, e uma mensagem indica o que foi feito. O ficheiro danificado não é alterado.

## Ficheiros com palavra-passe

Um ficheiro .pptx ou .odp que pede uma palavra-passe abre-se como de costume: o JeffDeck pede a palavra-passe, e pode tentar de novo se não estiver correta, ou clicar em **Cancelar**. O ficheiro continua protegido ao ser guardado. Para alterar ou remover a palavra-passe, use **Ficheiro > Informações > Cifrar com Palavra-passe** (consulte O ecrã Ficheiro). Uma cópia guardada como ficheiro .odp mantém também a palavra-passe.

## Tipos de letra no ficheiro

Um tipo de letra é o desenho das letras. Nem todos os computadores têm todos os tipos de letra. Se um computador não tiver um tipo de letra que os seus diapositivos usam, desenha as letras noutro tipo de letra. Nesse caso, os diapositivos podem ter outro aspeto.

O JeffDeck pode colocar dentro do ficheiro os tipos de letra usados pelos diapositivos. Assim, os diapositivos têm o mesmo aspeto em qualquer computador. Isto chama-se incorporar. O JeffDeck faz isto de cada vez que guarda. Para o desativar, clique em **Ficheiro > Opções**, abra o separador **Guardar** e desmarque **Incorporar tipos de letra no ficheiro**.

- O JeffDeck inclui apenas os tipos de letra que vêm com ele, como Fraunces, Lato e Open Sans. Outros computadores não os têm. Nunca inclui um tipo de letra que todos os computadores têm, como Calibri ou Arial. Deixa de fora um tipo de letra cuja licença diz que não pode ser copiado para um ficheiro.
- O JeffDeck inclui cada estilo usado nos diapositivos: normal, negrito, itálico e negrito itálico. Se os diapositivos usarem apenas o estilo normal, só esse é incluído.
- O JeffDeck inclui todos os carateres de cada tipo de letra, e não apenas os que usou. Assim, quem abrir o ficheiro pode continuar a alterar as palavras.
- O ficheiro fica maior. Cada estilo de um tipo de letra acrescenta cerca de 40 a 700 KB (um KB são mil bytes). O ficheiro é comprimido ao ser guardado, por isso cresce cerca de metade desse valor.

Quando abre um ficheiro que tem tipos de letra incorporados, o JeffDeck usa-os enquanto a apresentação está aberta. Os diapositivos têm o aspeto que tinham onde foram criados. O JeffDeck não instala os tipos de letra no seu computador, e não os copia para lado nenhum. Pertencem apenas a essa apresentação: não aparecem nas suas listas de tipos de letra, e nenhuma outra apresentação os usa. Desaparecem ao fechar a apresentação. Se o seu computador já tiver um tipo de letra, o JeffDeck usa a sua própria cópia.

O JeffDeck lê tipos de letra de ficheiros .pptx criados por outros programas de apresentação, mesmo quando esses programas os comprimiram. Também lê tipos de letra de ficheiros .odp.

Um ficheiro pode conter um tipo de letra que o JeffDeck não tem. Ao guardar, o JeffDeck volta a colocar esse tipo de letra no ficheiro, desde que os diapositivos ainda o usem. Faz isto quer **Incorporar tipos de letra no ficheiro** esteja ativado, quer não. Se um tipo de letra de um ficheiro estiver danificado ou não puder ser lido, a mensagem que vê ao abrir o ficheiro indica-o.

## Tipos de ficheiro que o JeffDeck lê

- **.pptx, .potx e .ppsx** são um formato em três versões: apresentação, modelo e apresentação de diapositivos. O JeffDeck lê e escreve as três.
- **.ppt, .pps e .pot** são o tipo mais antigo. O JeffDeck lê-os, mas não os consegue escrever, por isso **Guardar** pede um novo nome e guarda um .pptx (um .ppsx para um .pps). Nunca sobrescreve o original. Um ficheiro antigo pode conter animações, sons, filmes, gráficos e outros objetos incorporados que o JeffDeck ainda não lê. Quando abre um que os tenha, o JeffDeck indica quais os tipos que encontrou, para saber o que os diapositivos mostrarão sem eles.
- **.odp e .otp** são apresentações em formato OpenDocument e os respetivos modelos. O JeffDeck lê e escreve ambos. Um .odp aberto aqui é guardado como .odp. Um .otp é um modelo, por isso **Guardar** pede um novo nome e sugere um .odp.

Se parte de um ficheiro não puder ser lida, o JeffDeck abre o resto e indica o que deixou de fora. Se o ficheiro inteiro não puder ser lido, diz porquê.

## Guardar como um ficheiro .odp

Um ficheiro .odp abre-se no LibreOffice Impress com os seus diapositivos, modelos globais, imagens, notas e comentários, e com o aspeto que o JeffDeck mostra. Contém animações, transições de diapositivos, apresentações personalizadas e as definições da apresentação de diapositivos também. O tipo de letra de cada palavra é guardado pelo nome, pelo que um computador que não tenha o tipo de letra mostra outro.

Quando abre um ficheiro .odp guardado pelo JeffDeck, os comentários com as respetivas respostas, as animações de um tipo padrão (efeitos de entrada, saída e ênfase, com o início, o atraso, a duração, os valores e o ocultar após o efeito), os efeitos próprios que não são de um tipo padrão (mantidos com a sua temporização, para que se reproduzam da mesma forma), os sons que os efeitos reproduzem, as construções de efeitos palavra a palavra e letra a letra, as trajetórias de movimento (uma trajetória desenhada é mantida com quatro casas decimais no diapositivo, e uma trajetória que também roda ou aumenta também é mantida), os efeitos que começam ao clicar num objeto, os efeitos em parágrafos isolados, as apresentações personalizadas e a forma como a apresentação é reproduzida voltam como estavam: num apresentador, numa janela ou num quiosque, em ciclo, com animações e temporizações ativadas ou desativadas, o primeiro diapositivo a mostrar e uma apresentação personalizada a reproduzir. Algumas coisas não voltam, e o JeffDeck indica quais ao guardar: efeitos que alteram uma cor, as cores da caneta e do ponteiro laser, as opções de narração e de barra de deslocamento, o último diapositivo de um intervalo e a marca "concluído" num comentário. Quando abre um ficheiro de outro programa, o JeffDeck mantém as animações para as quais tem correspondência, e a mensagem após a abertura conta as que deixou de fora.

Um ficheiro .odp não tem lugar para algumas coisas. O JeffDeck indica-as após guardar, na mensagem na parte inferior da janela:

- **Gráficos, diagramas e equações são guardados como imagens.** Pode vê-los, mas não pode editar os seus números ou partes no ficheiro .odp.
- **Secções não são guardadas.**
- **Biséis e sombras interiores são deixados de fora**, o mesmo acontecendo com brilhos e reflexos em texto. Uma sombra em texto é mantida. Um reflexo numa forma, uma linha com gradação, uma linha de dois ou três traços e o tamanho de uma sombra são mantidos de uma forma que só o JeffDeck lê. Outro programa mostra a forma sem o reflexo, a linha na sua primeira cor, um traço único e a sombra à dimensão do objeto.
- **Efeitos de animação que alteram uma cor são deixados de fora.** A cor para a qual um objeto fica esbatido após o efeito também é deixada de fora: o efeito mantém-se, e o objeto conserva a sua própria cor. Um clique num filme, para o pausar ou reproduzir de novo, é mantido. Também são mantidos os sons que os efeitos reproduzem, e o texto animado por palavra ou por letra.
- **Um filme ou som ligado a partir de outro ficheiro**, e não guardado na apresentação, mantém o seu endereço e a sua imagem no ficheiro .odp. O LibreOffice reproduz-no se conseguir encontrar o ficheiro. Filmes e sons que estão na apresentação são guardados no ficheiro .odp e reproduzem-se.

Guarde também o seu ficheiro .pptx, se precisar destes elementos de volta.

## O que é mantido mas não mostrado

Algumas partes de um ficheiro são coisas que o JeffDeck ainda não consegue mostrar ou alterar. Mantém-nas com os respetivos diapositivos e volta a escrevê-las ao guardar, para que não se percam. Incluem animações, que se reproduzem na apresentação, filmes e sons, que ainda não se reproduzem, e um efeito de transição para o qual o JeffDeck não tem forma, que se reproduz como desvanecimento. Os gráficos e diagramas são apresentados como foram guardados. Consulte [Bem-vindo ao JeffDeck](start).

## Ver também

- [Recuperar trabalho não guardado](recover)
- [O ecrã Ficheiro](file-screen)
- [Reutilizar diapositivos de outra apresentação](reuse)
- [Imprimir, PDF e imagens de diapositivos](printing)
