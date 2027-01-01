#pragma once
// Fonts a document uses that this computer lacks (the same in all four programs): a quiet bar when a document opens ("This document uses fonts that aren't on this computer") with a
// Details button; the dialog lists each missing font, what is drawn in its place, and where the document uses it, and lets the person choose another stand-in (shown, and written to PDF,
// but the file keeps the font's name) or put one in the document for good ("Replace in Document", which the program does as one change that undoes). The choices are kept for each font name,
// for every document. A program supplies only where its fonts are used (a FontUsage) and how it changes them (a MissingFontsHost).

#include "core/export.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>

class QMainWindow;
class QTextBlock;
class QTextCharFormat;
class QTextDocument;
class QWidget;

namespace jp {

// Where a document uses each font: the family, and the places the person knows it by ("Body text", "Slide 3", "Sheet1").
class JO_COMMON_EXPORT FontUsage {
public:
    void add(const QString &family, const QString &place);
    // The families of the text of `doc` (the document's own font for text that names none), all in the place `place`, or the place `placeOf` gives for the paragraph. Text with a list of
    // families that has one this computer has is not counted (that one is drawn); the fonts of paragraph marks, list marks, and table cells are looked at too.
    // Text that follows the theme's font (tp::ThemeFont) is counted in the theme's heading font or its body font when `theme` gives it (counted only when some text takes it).
    struct ThemeFonts {
        QString heading, body;
    };
    void addDocument(const QTextDocument *doc, const QString &place, const std::function<QString(const QTextBlock &)> &placeOf = {}, const ThemeFonts &theme = {});
    // One character format that is not in a text (a text style's, say): counted by its first family unless one of its families is on this computer, or, when it names none and follows the
    // theme's font, in the theme's heading or body font. Nothing when it names and follows none.
    void addFormat(const QTextCharFormat &format, const QString &place, const ThemeFonts &theme = {});
    // The most names kept (a hostile file may name thousands of fonts).
    static constexpr int kMostFamilies = 100000;
    QStringList families() const { return m_order; }
    QStringList places(const QString &family) const { return m_places.value(family); }
    bool isEmpty() const { return m_order.isEmpty(); }

private:
    QStringList m_order;
    QHash<QString, QStringList> m_places;
    QHash<QString, bool> m_installed;   // (addFormat's answers, so a family is asked about once)
};

struct MissingFont {
    QString family;
    QString inPlace;       // what is drawn in its place now: the person's choice, the table's stand-in, or the system's pick
    QString automatic;     // what would be drawn without a choice
    bool chosen = false;   // inPlace is the person's choice
    QStringList places;
};

// Whether this computer has a font for the family (a test gives its own answer).
using FontInstalled = std::function<bool(const QString &family)>;
JO_COMMON_EXPORT bool fontIsInstalled(const QString &family);

// The fonts of `usage` that are not installed, in the order the document first uses them. With `limit` (not negative), only the first that many are worked out (what stands in for a font
// takes a moment to find), and `total` gets how many there are.
JO_COMMON_EXPORT QList<MissingFont> missingFonts(const FontUsage &usage, const FontInstalled &installed = {}, int limit = -1, int *total = nullptr);

// The person's choice of a stand-in for a font (kept for every document and every run; empty when there is none), and the making of one. An empty replacement takes the choice away.
JO_COMMON_EXPORT QString fontChoice(const QString &family);
JO_COMMON_EXPORT void setFontChoice(const QString &family, const QString &replacement);
// Puts the remembered choices of these families in force (what a document that has just opened needs). True when one was.
JO_COMMON_EXPORT bool applyFontChoices(const QStringList &families);

struct MissingFontsHost {
    std::function<FontUsage()> usage;
    // Whether the document itself supplies a font for the family (a font its file carries): such a family is not missing, whatever this computer has. Optional.
    std::function<bool(const QString &family)> carried;
    // Puts `to` in the document for every use of `from`, as one change that undoes; how many places changed (0: nothing in the document uses it), or -1 when the program refused (a
    // read-only document). Text that names no font and is set in the document's own (default) font counts as a use of that font.
    std::function<int(const QString &from, const QString &to)> replace;
    // Draws the document again (a choice changes the widths of the text).
    std::function<void()> refresh;
};

// Looks at the fonts of the document the window holds (after it opened): puts the remembered choices in force, and shows the bar at the top of the window when a font is missing, or takes it away.
JO_COMMON_EXPORT void checkMissingFonts(QMainWindow *win, const MissingFontsHost &host, const FontInstalled &installed = {});
// The dialog the bar's Details button opens. The families it offers are the installed ones.
JO_COMMON_EXPORT void showMissingFontsDialog(QWidget *parent, const MissingFontsHost &host, const FontInstalled &installed = {});

} // namespace jp
