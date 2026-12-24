#pragma once
// Dialog boxes for text, lists, symbols, links, fills, and tables that every
// app with pages shares (they work on an Editor).

#include "core/style.h"

#include <QImage>
#include <QKeySequence>
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>

class QWidget;

namespace jp {

class Editor;
class TextArtItem;

// longDash: whether the Underline list has Long dash (a file kind with no such underline leaves it out).
void fontDialog(QWidget *p, Editor *ed, bool longDash = true);
void paragraphDialog(QWidget *p, Editor *ed, int tab = 0);
void bulletsDialog(QWidget *p, Editor *ed, bool numbering);
void characterSpacingDialog(QWidget *p, Editor *ed);
void insertTableDialog(QWidget *p, Editor *ed);
// Symbols: insert one (in a font, or the text's own when empty) at the text
// cursor, remembering it; the recently used ones, newest first ("char\tfont").
bool insertSymbol(QWidget *p, Editor *ed, const QString &ch, const QString &font);
QStringList recentSymbols();
void symbolDialog(QWidget *p, Editor *ed);
// The same dialog for a program whose text is not an Editor's: `insertOne` puts the symbol in (true when it did), and calls rememberSymbol.
void rememberSymbol(const QString &ch, const QString &font);
void symbolDialog(QWidget *p, const std::function<bool(QWidget *, const QString &, const QString &)> &insertOne);
// A character the Special Characters tab lists: the characters for the dashes, spaces, hyphens, and quotation marks that text needs (named as the other programs name them).
struct SpecialCharacter {
    QString ch;
    QString name;
};
QList<SpecialCharacter> specialCharacters();
// What more the Symbol dialog can have, for a program that gives it: a Special Characters tab (`specials`, a character inserted as a symbol in no font), and a Shortcut Key button, and an AutoCorrect button.
// `keyOf` is the key a symbol has now (as text for the person; empty for none); `assignKey` gives the symbol a key (an empty key takes the symbol's key off) and is false, with the
// reason in `problem`, when it can't.
struct SymbolExtras {
    QList<SpecialCharacter> specials;
    std::function<QString(const QString &ch, const QString &font)> keyOf;
    std::function<bool(const QString &ch, const QString &font, const QKeySequence &key, QString *problem)> assignKey;
    // The language of the program's AutoCorrect list (a tag such as "en-US"), empty for a program that has none; with it the dialog has an AutoCorrect button, which adds the symbol to the list
    // as what some typed text becomes.
    QString autoCorrectLanguage;
};
void symbolDialog(QWidget *p, const std::function<bool(QWidget *, const QString &, const QString &)> &insertOne, const SymbolExtras &extras);
// Paste Special: a list of the forms the clipboard can go in as (source formatting, text only, picture); pastes the one chosen.
// With `themeChoice`, what was copied in another presentation (whose theme differs) can be pasted in this one's theme or kept as it was: Keep Source Formatting keeps the source theme, as the Paste Options button does.
void pasteSpecialDialog(QWidget *p, Editor *ed, bool themeChoice = false);
void dateTimeDialog(QWidget *p, Editor *ed);
void hyperlinkDialog(QWidget *p, Editor *ed);
QImage proceduralTexture(const QString &name, int size);   // built-in texture fills
bool fillEffectsDialog(QWidget *p, Editor *ed, Fill &fill, const QString &title = QString());
void wordCountDialog(QWidget *p, Editor *ed);
void tintsDialog(QWidget *p, Editor *ed, const std::function<void(const ColorRef &)> &apply);
void textArtTextDialog(QWidget *p, Editor *ed, const QString &itemId);
// The same box for a Text Art that is not a page's item: asks for the words, font, size, bold, and italic of `art` and sets them in it when the box is taken (false if cancelled).
bool askTextArtText(QWidget *p, TextArtItem *art);

} // namespace jp
