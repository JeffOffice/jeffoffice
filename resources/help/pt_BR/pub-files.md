# Trabalhar com arquivos .pub

<!-- keywords: pub, .pub, arquivo pub, abrir pub, salvar pub, converter, compatibilidade, importar, publicações antigas, outros programas, jpub, formato, fontes ausentes, backup do original, formato de arquivo -->

Um arquivo .pub é uma publicação feita em outros programas de editoração eletrônica. O JeffPub abre arquivos .pub criados desde 1998. Ele também pode salvar o seu trabalho como arquivo .pub. O formato próprio do JeffPub é o .jpub.

## Abrir um arquivo .pub

1. Pressione Ctrl+O ou clique em **Arquivo > Abrir**.
2. Clique em **Procurar**, escolha o arquivo .pub e clique em **Abrir**.

Você também pode arrastar o arquivo até a página. Textos, imagens, formas e tabelas são trazidos junto com as caixas de texto vinculadas. A maioria das páginas fica muito parecida com o original, mas nem todos os detalhes correspondem ainda. Algumas caixas de texto podem terminar uma ou duas palavras antes ou depois de como estavam antes.

Um arquivo .pub pode armazenar as fontes em que o texto está composto. O JeffPub as lê ao abrir o arquivo e as usa para desenhar o texto, de modo que uma fonte que não está instalada no seu computador continua aparecendo como o autor a criou. Elas são usadas apenas nessa publicação, enquanto ela estiver aberta. Nunca são instaladas no seu computador, e deixam de existir quando você fecha a publicação. O JeffPub mantém as fontes armazenadas e as grava de volta quando você salva a publicação como arquivo .pub ou .jpub. Se uma fonte estiver no seu computador, o JeffPub usa a sua própria cópia. O JeffPub não usa uma fonte armazenada cuja licença do fabricante proíba incorporá-la, uma fonte danificada, ou uma fonte grande demais ou acima do limite para um arquivo. Para essas fontes, e para uma fonte que não está armazenada no arquivo nem no seu computador, o JeffPub usa uma fonte aberta semelhante. Se o JeffPub tiver algo a informar após a abertura, um aviso aparece na barra de status, na parte inferior da janela.

Se o arquivo não abrir, o JeffPub informa que ele pode estar danificado ou usar recursos que ele ainda não consegue ler. O mesmo vale para um arquivo que contém textos ou formas, mas nenhum que o JeffPub consiga posicionar em uma página: ele não é aberto como páginas em branco, para que você não o sobrescreva por engano, e o arquivo permanece como estava.

## Verificar o resultado

Abrir um arquivo é uma conversão, então confira todas as páginas. Verifique as quebras de linha, as fontes e as imagens. Use o [Verificador de design](design-checker) para encontrar textos que não cabem.

## Salvar como arquivo .pub

- Clique em **Arquivo > Exportar** e depois em **Salvar como Arquivo .pub**.
- Ou clique em **Arquivo > Salvar Como** e escolha **Arquivos de Publicação .pub (*.pub)** em **Salvar como tipo**.

Ao salvar um arquivo .pub, o JeffPub pode gravar páginas, caixas de texto e caixas de texto vinculadas, formatação de texto, formas, linhas, imagens, tabelas, preenchimentos, sombras, Texto Artístico, estilos, livretos, cartões dobrados, envelopes, números de página e links. Se algo não tiver forma em .pub, o JeffPub informa quantos objetos deixou de fora. Esses objetos continuam na sua publicação e são mantidos quando você salva como arquivo .jpub. Os comentários também não têm forma em .pub: o JeffPub avisa que os deixou de fora, e eles são mantidos apenas em arquivos .jpub. O tópico Comentários desta Ajuda traz mais informações.

## Proteger o original

Ao abrir um arquivo .pub e pressionar Ctrl+S, o JeffPub grava as alterações nesse mesmo arquivo .pub. Para manter o original seguro:

- Ative **Sempre criar cópia de backup** em **Arquivo > Opções**, na guia **Salvar**. Assim, o JeffPub mantém o arquivo anterior com "Backup de" seguido do nome dele.
- Ou comece com **Arquivo > Salvar Como** e salve um arquivo .jpub. Um arquivo .jpub mantém tudo.

Guarde seus arquivos originais até ter certeza de que os novos estão corretos.

## Relacionados

- [Abrir e salvar publicações](open-save)
- [Salvar como imagem, página da Web ou e-book](export)
- [Alterar as configurações do JeffPub](options)
