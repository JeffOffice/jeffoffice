# Ouvrir les classeurs protégés par un mot de passe
<!-- keywords: mot de passe, protégé, chiffré, chiffrement, ouvrir, verrouillé, mot de passe incorrect, annuler, xlsx, xls, ods, protection du fichier, mot de passe par défaut, privé -->

Certains classeurs sont protégés par un mot de passe à l'enregistrement : sans ce mot de passe, aucun programme ne peut lire le contenu du fichier. Ce n'est pas la même chose que **Protéger la feuille** et **Protéger le classeur** (voir [Protéger une feuille ou le classeur](protect)), qui empêchent seulement les modifications. Un classeur protégé par un mot de passe ne peut pas être ouvert tant que le mot de passe n'a pas été saisi. Cette page explique comment ouvrir un tel classeur et comment en créer un.

## Ouvrir un classeur

Ouvrez le fichier comme vous ouvrez n'importe quel autre : appuyez sur **{key:Open}**, choisissez-le, ou faites-le glisser dans la fenêtre. JeffCrunch détecte que le fichier est protégé et demande le mot de passe avant de lire quoi que ce soit :

1. Saisissez le mot de passe dans la zone **Ce fichier est protégé par un mot de passe.** Les caractères apparaissent sous forme de points.
2. Cliquez sur **Ouvrir**.

Si le mot de passe n'est pas le bon, JeffCrunch l'indique et demande à nouveau, autant de fois que nécessaire. Cliquez sur **Annuler** pour arrêter : rien n'est ouvert, et les classeurs déjà ouverts restent tels quels. Les mots de passe sont exacts : les majuscules, les espaces et les accents comptent.

JeffCrunch n'écrit le mot de passe nulle part. Il le conserve en mémoire pendant que le classeur est ouvert, afin que **Enregistrer** puisse protéger à nouveau le fichier, puis l'efface à la fermeture du classeur. La prochaine fois que vous ouvrirez le fichier, le programme le redemandera.

## Ce qui peut être ouvert

- **Classeurs .xlsx et .xlsm** protégés de l'une des deux manières utilisées par le programme d'origine depuis 2007 : la plus récente (la clé fait 128, 192 ou 256 bits, et JeffCrunch vérifie en outre que personne n'a modifié le fichier après sa protection) et l'ancienne (AES avec une clé de 128, 192 ou 256 bits).
- **Classeurs .xls** protégés de l'une des trois manières de ce format : le brouillage simple des fichiers les plus anciens, celui sur 40 bits, et le plus robuste, qui utilise le service de clés de l'ordinateur.
- **Feuilles de calcul .ods** protégées par un mot de passe, selon les trois méthodes utilisées par les autres programmes : la plus récente (les versions récentes verrouillent tout le fichier avec une clé de 256 bits et dérivent la clé du mot de passe par une méthode volontairement lente et gourmande en mémoire ; l'ouverture d'un tel fichier prend donc un peu plus de temps), celle à 256 bits des versions antérieures, et la plus ancienne.

Les fichiers .xls anciens ont des limites concernant le mot de passe lui-même. Le brouillage simple des fichiers les plus anciens n'utilise que les 15 premiers caractères d'un mot de passe et ne peut contenir que des lettres, des chiffres et des signes du jeu de caractères occidental (Latin-1) : un mot de passe comportant d'autres lettres (grecques ou chinoises, par exemple) n'y est jamais accepté. Le format sur 40 bits accepte toutes les lettres, mais seulement les 16 premiers caractères. JeffCrunch écrit une copie .xls protégée par un mot de passe selon la méthode la plus robuste (celle qui utilise le service de clés de l'ordinateur, avec une clé de 128 bits), car les deux autres sont plus faibles. Cette méthode utilise les 255 premiers caractères du mot de passe, qui peuvent être de n'importe quelles lettres.

Certains fichiers sont verrouillés avec un mot de passe que tout le monde connaît, afin de pouvoir être ouverts par n'importe qui sans être modifiés par erreur. JeffCrunch les ouvre sans rien demander.

## Quand un fichier ne peut pas être ouvert

- **« Le mot de passe n'est pas correct. »** Le mot de passe saisi n'est pas celui avec lequel le fichier a été protégé. Réessayez en faisant attention aux majuscules et aux espaces ; JeffCrunch ne peut pas récupérer un mot de passe perdu.
- **« Ce fichier est protégé d'une manière que ce programme ne peut pas ouvrir. »** Le fichier est verrouillé par autre chose qu'un mot de passe (une clé détenue dans un certificat, par exemple), ou dans une forme que JeffCrunch ne sait pas lire.
- **« La protection par mot de passe de ce fichier demande plus de mémoire ou de temps que ce programme ne l'autorise, il n'est donc pas ouvert. »** Un fichier créé par une version récente du programme fixe la quantité de mémoire et de temps nécessaire à la vérification du mot de passe. JeffCrunch accepte jusqu'à dix fois ce que fixe le programme qui l'a créé (640 Mio de mémoire), afin qu'un fichier conçu pour monopoliser votre ordinateur ne puisse pas l'être. Un fichier créé par ce même programme reste bien en deçà de cette limite.
- **« Le fichier est endommagé, ou il a été modifié après sa protection. »** Le mot de passe était bon, mais le contenu du fichier n'est pas celui qui a été verrouillé : il a été tronqué, endommagé ou modifié par un autre programme. Copiez-le à nouveau depuis l'original.

## Enregistrer avec un mot de passe

Cliquez sur **Fichier**, puis sur **Protéger par mot de passe** (ou **Révision > Protéger par mot de passe**), saisissez le mot de passe deux fois, puis cliquez sur **Protéger**. Le classeur est écrit protégé lors de votre prochain enregistrement : quiconque ouvre le fichier doit saisir le mot de passe. Pour changer de mot de passe, utilisez la même commande et saisissez-en un nouveau ; pour le supprimer, cliquez sur **Supprimer le mot de passe**, puis enregistrez.

Un classeur ouvert avec un mot de passe le conserve pendant qu'il est ouvert : **Enregistrer** réécrit donc le fichier protégé avec le même mot de passe. JeffCrunch ne conserve le mot de passe en mémoire que jusqu'à la fermeture du classeur, puis l'efface. Le fichier ouvert avec le mot de passe n'est pas laissé sans protection par mégarde : une copie enregistrée au format .xls est protégée par le même mot de passe selon la méthode plus robuste du .xls, et une copie enregistrée au format .ods ou .ots est protégée selon la méthode décrite par la norme OpenDocument, de sorte que les autres programmes qui suivent ces normes peuvent ouvrir la copie avec le mot de passe. Une copie en texte brut ne peut pas être protégée : JeffCrunch vous le signale d'abord, et vous pouvez annuler.

Choisissez un mot de passe long, et conservez-le en lieu sûr : personne, nous compris, ne peut ouvrir le fichier sans lui.
