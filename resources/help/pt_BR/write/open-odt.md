# Abrir e salvar arquivos OpenDocument
<!-- keywords: odt, fodt, ott, opendocument, open document, abrir, salvar, salvar como, formato, tipo de arquivo, outros programas, documentos de trabalho, compartilhar, compatibilidade, alterações controladas, deixados de fora, modelo -->

O JeffWrite abre e salva texto no formato OpenDocument, o tipo de arquivo cujo nome termina em **.odt**. Muitos programas gratuitos leem e gravam esse formato, por isso ele é uma boa forma de trocar um documento com alguém que não usa o JeffWrite.

## Abrir um arquivo OpenDocument

Pressione **Ctrl+O**, ou clique em **Arquivo > Abrir**, e escolha um arquivo:

- **.odt** é um documento.
- **.ott** é um modelo. Ele abre como um novo documento feito a partir dele, então o modelo permanece como está.
- **.fodt** é o mesmo tipo de documento, guardado em um único arquivo XML de texto simples. O JeffWrite não grava arquivos .fodt: **Salvar** em um deles pede um novo nome e o salva como arquivo .odt.

O JeffWrite identifica o tipo de um arquivo pelo seu conteúdo, e não pelo nome, por isso um arquivo com a extensão errada também é aberto. Você também pode informar o nome de um arquivo ao iniciar o JeffWrite, ou arrastá-lo para o programa a partir do gerenciador de arquivos, como faz com um arquivo .docx.

O JeffWrite lê o texto e sua aparência, títulos, estilos e os estilos em que eles se baseiam, listas com marcadores e numeradas, tabelas (com células mescladas, larguras de coluna, bordas, sombreamento e tabelas dentro de tabelas), seções e colunas, tamanho, margens e direção da página, cabeçalhos e rodapés (primeira página, esquerda e direita), notas de rodapé e notas de fim, campos (números de página, contagem de páginas, título, autor, nome do arquivo, referências cruzadas e números contados), indicadores, links, um sumário, imagens, caixas de texto, paradas de tabulação, comentários e alterações controladas, que aparecem como marcas que você pode aceitar ou rejeitar.

Alguns itens o JeffWrite ainda não consegue exibir: formas desenhadas que não contêm texto, fórmulas, gráficos e outros objetos inseridos no texto. Se um arquivo tiver algum deles, o JeffWrite informa quais ao abri-lo. Nesse caso, ele não sobrescreve esse arquivo: **Salvar** pede um novo nome, para que o original mantenha o que a cópia perdeu. Um documento protegido com senha não é aberto. Abra-o no programa que o criou e salve uma cópia sem a senha.

## Salvar um arquivo OpenDocument

Clique em **Arquivo > Salvar como** e escolha **Texto OpenDocument (*.odt)** na lista de tipos de arquivo. Depois disso, **Ctrl+S** salva no mesmo formato novamente.

O arquivo guarda o que está listado acima, com seus comentários e suas alterações controladas: texto adicionado e excluído, aparências alteradas e quebras de parágrafo adicionadas ou excluídas. Para algumas coisas, o formato não tem onde guardá-las, e o JeffWrite informa quais são depois que você salva: elas são salvas como estão agora ou deixadas de fora. São elas: alterações controladas em tabelas, células mescladas e divididas, colunas e configuração de página; alterações controladas em cabeçalhos, rodapés e notas (salvas como estão agora); campos de formulário (salvos como o texto que exibem); equações (salvas como texto simples); e desenhos, formas, gráficos e objetos inseridos que não podem ser mantidos. Se você salvar novamente após uma alteração que deixe de fora algo novo, o JeffWrite também informa isso, e não repete o que já informou.

Outros programas que leem o formato OpenDocument abrem o arquivo sem pedir para repará-lo.

## Veja também

- [Abrir, salvar, imprimir e exportar](open-save)
- [Controlar alterações, e aceitá-las ou rejeitá-las](track-changes)
- [Bem-vindo ao JeffWrite](start)
