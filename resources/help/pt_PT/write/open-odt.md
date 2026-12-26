# Abrir e guardar ficheiros OpenDocument
<!-- keywords: odt, fodt, ott, opendocument, open document, abrir, guardar, guardar como, formato, tipo de ficheiro, outros programas, partilhar documentos, compatibilidade, alterações controladas, deixados de fora, modelo -->

O JeffWrite abre e guarda texto OpenDocument, o tipo de ficheiro cujo nome termina em **.odt**. Muitos programas gratuitos leem e escrevem este formato, por isso é uma boa forma de partilhar um documento com alguém que não usa o JeffWrite.

## Abrir um ficheiro OpenDocument

Prima **Ctrl+O**, ou clique em **Ficheiro > Abrir**, e escolha um ficheiro:

- **.odt** é um documento.
- **.ott** é um modelo. Abre-se como um novo documento criado a partir dele, pelo que o modelo se mantém como está.
- **.fodt** é o mesmo tipo de documento, guardado num único ficheiro XML simples. O JeffWrite não escreve ficheiros .fodt: **Guardar** num destes ficheiros pede um novo nome e guarda-o como ficheiro .odt.

O JeffWrite identifica o tipo de um ficheiro pelo seu conteúdo, e não pelo nome, por isso um ficheiro com a terminação errada também se abre. Pode também indicar o nome de um ficheiro ao iniciar o JeffWrite, ou arrastá-lo para o programa a partir do gestor de ficheiros, tal como faz com um ficheiro .docx.

O JeffWrite lê o texto e o seu aspeto, títulos, estilos e os estilos em que se baseiam, listas com marcas e numeradas, tabelas (com células unidas, larguras de colunas, limites, sombreado e tabelas dentro de tabelas), secções e colunas, o tamanho, as margens e a direção da página, cabeçalhos e rodapés (da primeira página, da esquerda e da direita), notas de rodapé e notas de fim, campos (números de página, número total de páginas, título, autor, nome do ficheiro, referências cruzadas e números contados), marcadores, ligações, um índice, imagens, caixas de texto, posições de tabulação, comentários e alterações controladas, que aparecem como marcas que pode aceitar ou rejeitar.

Há coisas que o JeffWrite ainda não consegue mostrar: formas desenhadas sem texto, fórmulas, gráficos e outros objetos inseridos no texto. Se um ficheiro tiver algum destes elementos, o JeffWrite indica quais ao abri-lo. Nesse caso, não guarda por cima desse ficheiro: **Guardar** pede um novo nome, para que o original mantenha o que a cópia perdeu. Um documento protegido com palavra-passe não é aberto. Abra-o no programa que o criou e guarde uma cópia sem a palavra-passe.

## Guardar um ficheiro OpenDocument

Clique em **Ficheiro > Guardar como** e escolha **Texto OpenDocument (*.odt)** na lista de tipos de ficheiro. Depois disso, **Ctrl+S** guarda novamente no mesmo tipo.

O ficheiro contém o que está indicado acima, com os seus comentários e as suas alterações controladas: texto acrescentado e eliminado, aspetos alterados e quebras de parágrafo acrescentadas ou eliminadas. Para algumas coisas o formato não tem lugar, e o JeffWrite indica quais são depois de guardar: são guardadas tal como estão agora ou deixadas de fora. São elas as alterações controladas a tabelas, células unidas e divididas, colunas e configuração da página; as alterações controladas em cabeçalhos, rodapés e notas (guardadas tal como estão agora); os campos de formulário (guardados como o texto que mostram); as equações (guardadas como texto simples); e os desenhos, formas, gráficos e objetos incorporados que não podem ser mantidos. Se voltar a guardar depois de uma alteração que deixe de fora algo novo, o JeffWrite também o indica, e não repete o que já lhe tinha indicado.

Outros programas que leem OpenDocument abrem o ficheiro sem pedir que seja reparado.

## Ver também

- [Abrir, guardar, imprimir e exportar](open-save)
- [Controlar alterações, e aceitá-las ou rejeitá-las](track-changes)
- [Bem-vindo ao JeffWrite](start)
