#pragma once
// Bundled open fonts and substitutions for common proprietary fonts that
// are missing on Linux. A substitute is used only when the named font is absent.

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QRectF>
#include <QString>
#include <QStringList>

class QFont;
class QTextCharFormat;
class QThread;

namespace jp {

QStringList bundledFontDirs();                // where the fonts that ship with JeffPub are
int loadBundledFonts();                      // returns number of font files loaded
int loadFontsFrom(const QStringList &dirs);  // the same from the first of these folders that has fonts (for the test of which fonts win)
// A number that changes whenever fonts are added to or taken from the application's font database, for what is worked out from which families there are (the answer
// to "is this family here" is asked for every run of text a document has, and is not cheap).
int fontGeneration();
void fontsChanged();
void installFontSubstitutions();
// The names of the substitution table that this computer has no font for (in the table's order); what installFontSubstitutions() gives a stand-in.
QStringList missingSubstituteKeys();
QStringList standInKeysForTest();   // every name the table has a stand-in for
QString substituteFor(const QString &family); // empty if none / font available
// For a family a document names: where the running app has an unknownFontStandIn (core/appinfo.h) and the family is missing here, is in no stand-in
// table, and has no measured widths, the system is told to draw it in that stand-in. The name itself is never changed. Layout thread only.
void standInForUnknownFamily(const QString &family);
// The font the person chose to be drawn in place of a font this computer lacks (the missing-fonts dialog): display and PDF only, the document keeps the name. Empty when none was chosen;
// a font with a choice is treated by every substitute* function below as an installed one, so the choice is drawn as it is. Setting an empty one takes the choice away.
QString fontReplacement(const QString &family);
void setFontReplacement(const QString &family, const QString &replacement);
// Many at once (family, replacement): the text engine is told of the change one time.
void setFontReplacements(const QList<QPair<QString, QString>> &choices);
// What is drawn for a font this computer lacks when the person has made no choice: the table's stand-in, else the font the system picks.
QString automaticStandIn(const QString &family);
// The font this program brings that sets `family` at the same widths, so that no line or page breaks elsewhere (Carlito for Calibri, Arimo for Arial), or empty: only
// the pairs made to have the same widths, and only when the stand-in is loaded. The other stand-ins of the table are the closest open designs, drawn as wide on
// average, and letters and breaks can differ. (The bar that says a document's fonts are missing is not shown for fonts that have one of these.)
QString sameWidthStandIn(const QString &family);
int substituteStretch(const QString &family, bool bold = false, bool italic = false);
// The stretch (percent) to give Qt so text is drawn that wide. Qt's macOS text
// engine applies a font's stretch twice (to the advances and again to the
// letters), so there it is the whole number whose square is nearest.
#ifdef Q_OS_MACOS
constexpr bool kStretchAppliedTwice = true;
#else
constexpr bool kStretchAppliedTwice = false;
#endif
int stretchToAsk(int percent, bool appliedTwice = kStretchAppliedTwice);
// A stand-in's name as this platform has it: the name itself, or the family it
// is a style of ("Selawik Light" is the style Light of Selawik on Windows and
// the Mac, a family of its own on Linux).
QString standInOnThisPlatform(const QString &standIn);
// The style to ask for in that family ("Light"), empty when the stand-in is a
// family of its own or the font is installed. A face asked for by weight is
// named too ("ExtraBold"), so font matching can't take the bold beside it.
QString substituteStyleName(const QString &family, bool bold = false, bool italic = false);
// A font file with its italic flags set when its letters slant but its flags
// say upright (Libre Franklin ExtraBold Italic: DirectWrite can't tell it from
// ExtraBold); empty when the file needs no change.
QByteArray fontWithItalicFlags(const QByteArray &font);
// The stretches (percent; regular, bold, italic, bold italic; 0 = none) the
// table of measured stand-in widths holds, whether or not this platform uses
// them, for the test that shows how the platform draws them.
struct StandInStretch { QString family, standIn; int stretch[4]; };
QList<StandInStretch> standInStretchesForTest();
// How many times the font database has been asked whether a family is installed, since the program began (the answers are kept): a count for tests of cost.
qint64 fontDatabaseAskedForTest();
// How many of those questions came from a thread other than the one that ran initCore(): none, in a program that follows the rule below.
qint64 fontDatabaseAskedOffMainForTest();
// Whether a family is installed, for code that may run on a worker thread. The font database is asked from the main thread only: there this asks it;
// on any other thread this reads the names listed on the main thread (case-insensitive, "[Foundry]" dropped; a name the database would only
// find through an alias is not found), and says no before initCore() has listed them (counted by the next function).
bool familyInstalled(const QString &family);
qint64 installedFamiliesMissedForTest();
// For tests: answer for a family as installed (1) or missing (0) whatever the font database says, or as it says (-1), so that a test of what is drawn
// where a font is missing runs on a computer that has it, and the other way round. Changes the font generation, so what was remembered is asked again.
void overrideFamilyForTest(const QString &family, int installed);
// The answer set for a family, or -1.
int familyOverrideForTest(const QString &family);
// For tests: the thread taken as the font thread (null: none is known yet, as before initCore); gives back the one that was, to be put back when the test ends.
QThread *setFontThreadForTest(QThread *thread);
// A face as a table for tests lists it: its style name, weight, and whether it slants.
struct TestFace { QString style; int weight = 400; bool italic = false; };
// For tests: make a family exist with exactly these faces (in the order the system would list them; the first upright face of weight 400 is the one the plain family
// gives), so that the way a name is split into a family and a style runs on every platform. An empty list takes the family back. Changes the font generation.
void overrideFacesForTest(const QString &family, const QList<TestFace> &faces);
// Limits for a name a document gives (names come from files; real ones are under 60 characters and have up to 4 words).
constexpr int kLongestFontName = 256;   // a longer name is asked of the system as it is, and never split
constexpr int kMostSplitPoints = 8;     // spaces tried as the end of the family, the last first
constexpr int kMostFontNames = 4096;    // names whose answers are kept (cleared when fonts change)
// A font a document names, as this computer has it. Some systems list a face that has a family name of its own in its file ("Testa Display") only as a style of the larger family
// ("Display" of "Testa"): `installed` is then true with `family` "Testa" and `style` "Display". A name that is a family is `family` itself with an empty `style`. The longest family the
// name starts with that has the rest as a style is taken; a family whose own name has a space that the face's name lacks is not found (it stays missing). One answer for
// layout, the missing-fonts count, and the font replace list. Kept per name; on a thread that may not ask the font database, the plain family answer (no split).
// `bold`, `italic`, and `boldItalic` are the family's styles that are `style` with those words added ("Display Bold"), empty where it has none.
struct DocumentFont {
    bool installed = false;
    QString family, style, bold, italic, boldItalic;
    // The style a run of this weight and slant asks for: `style` for regular upright, the matching one of the three above for bold and/or italic, and none otherwise. A font that has
    // a style name ignores the weight and slant set on it later, so a bold or slanted run with no style of its own asks for the family alone.
    QString styleFor(int weight, bool italic) const;
};
DocumentFont documentFont(const QString &name);
// Takes the style name off a font (or a run's format) that came from a resolved run, to be done before its weight or slant is changed: a font that has a style name ignores both.
void clearFontStyleName(QFont &font);
void clearFontStyleName(QTextCharFormat &format);
// Whether the plain family, asked for at regular weight and upright, gives a face other than the one styled "Regular" while a "Regular" face of that weight exists (a family with
// two upright faces of weight 400, as "Display" beside "Regular"): text then asks for the style "Regular" by name. Main thread; kept per family.
bool plainFamilyGivesOtherFace(const QString &family);
// Every family the table of stand-ins names, sorted, for the same test.
QStringList standInFamiliesForTest();
// The name to write in files other programs read: a bundled font that is
// metric-compatible with a standard one (Arimo, Carlito...) is written as
// that standard font, which every Windows computer has.
QString interchangeFontName(const QString &family);  // horizontal scale (percent) to imitate a condensed original, 100 if none
// Weight a missing font's name implies ("Franklin Gothic Medium" -> 500), so its
// substitute is set in that weight; 0 when the font is installed or no hint.
// For a bold run, the weight its stand-in's bold is replaced by (Roboto Slab
// ExtraBold for Rockwell Condensed), 0 where the bold face stays.
int substituteWeight(const QString &family, bool bold = false);
// The width (ems) of a space in a missing font whose stand-in's spaces are
// narrower or wider; 0 when the font is installed or the stand-in matches.
double substituteSpaceEm(const QString &family, bool bold = false, bool italic = false);
// How much taller (over 1) or shorter to draw a missing font's stand-in so
// its letters stand as high as the real font's; 1 when installed or alike.
double substituteHeightScale(const QString &family, bool bold = false);
// For an italic run of a missing font that has no italic face of its own for
// the weight: how far to slant its upright stand-in (the shear, as Publisher
// slants the real font's upright face); 0 when installed or it has the italic.
double substituteItalicShear(const QString &family, bool bold);
// A stock font's measured advance width for each character it has (em), from
// resources/fontwidths.txt: the face asked for, else the nearest the family
// has. Null when JeffPub has no measurements of the family.
const QHash<char16_t, double> *originalLetterWidths(const QString &family, bool bold, bool italic);
// The one character that shows each character of a symbol font (code 0x20-0xFF, or 0xF020-0xF0FF) where the font is missing, for the word processor: what
// symbolTextToUnicode gives, without its variation selector, and a few pictures only it knows (Wingdings E7, E9, and EA, the arrows left, up, and down; Webdings 67,
// the solid block); a null character where there is none or it is more than one character (a picture outside the Basic Multilingual Plane). The table of a family
// is made once; null for a family that is no symbol font. (The mapping above, which a publication, a presentation, and a metafile read, is not this one.)
struct SymbolPictures {
    QChar picture[224];
    QChar of(uint code) const { return code >= 0xF020 && code <= 0xF0FF ? picture[code - 0xF020] : code >= 0x20 && code <= 0xFF ? picture[code - 0x20] : QChar(); }
};
const SymbolPictures *symbolPicturesOf(const QString &family);
QChar symbolPictureOf(const QString &family, uint code);
// A symbol font's measured advance widths (em) for the characters that stand for its pictures where the font is missing: keyed by what
// symbolTextToUnicode gives for each code (a picture with none, by its own code or its 0xF020-0xF0FF one). Null when there are none.
const QHash<char16_t, double> *symbolFontLetterWidths(const QString &family);
// The same fonts' pair kerning (em), keyed first << 16 | second, from
// resources/fontkerning.txt. Null when JeffPub has none for the family.
const QHash<quint32, double> *originalKerning(const QString &family, bool bold, bool italic);
// Whether Publisher draws a font's text bold by hand (it does so for bold set
// on a measured font with no bold face, such as Franklin Gothic Demi or
// Forte, and for Arial Black and Rockwell Extra Bold whether or not bold is
// set). How wide the letters' extra stroke is depends on where they are drawn
// (see StoryLayout::paint).
bool originalBoldByHand(const QString &family, bool boldSet);
// The fonts drawn by hand whether or not bold is set: Arial Black and Rockwell Extra Bold.
bool originalBoldAlwaysByHand(const QString &family);
QStringList bundledFamilies();

// Symbol fonts (Symbol, Wingdings) give their pictures their own character
// codes, either 0x20-0xFF or 0xF020-0xF0FF. When such a font is missing,
// this is the same picture as a Unicode character, or an empty string.
bool isSymbolFont(const QString &family);
QString symbolToUnicode(const QString &family, uint code);
// A character of running text in a symbol font (a Greek letter or a sign set in Symbol, a hand or a number in a circle set in Wingdings) as
// the Unicode character that looks like it, or an empty string: what symbolToUnicode gives for a bullet, and the rest of the letters and
// signs the fonts hold that it leaves out. The code may be 0x20-0xFF or 0xF020-0xF0FF.
QString symbolTextToUnicode(const QString &family, uint code);
// The other way: the symbol font and code (0xF020-0xF0FF) for a Unicode
// picture, or 0 when no symbol font has it.
uint unicodeToSymbol(QChar c, QString *family);

// A bullet from a symbol font, as Publisher draws it. Measured in Publisher's
// PDFs, which hold the real glyphs (SymbolMT, Wingdings-Regular): the glyph's
// advance and the box its ink fills, in ems, from the pen's origin with y up
// from the baseline. When the font is missing the bullet is drawn from a
// stand-in glyph fitted to that box (an empty stand-in is a circle), so its
// size and place don't depend on which font the stand-in comes from.
// `standIn` alone, the other two empty: the glyph as it comes, no box known.
struct SymbolBullet {
    QString standIn;
    double advance = 0;
    QRectF ink;
};
bool symbolBullet(const QString &family, uint code, SymbolBullet *out);

// Qt measures a QFont's point size at the platform's logical DPI (96 on most
// systems), but publication geometry is in points. Multiply a document point
// size by this before handing it to Qt so 1 layout unit = 1 point everywhere.
double fontPointFactor();

// The family to measure a text in when the answer must not depend on the machine: the family itself when it is installed or bundled, else the table's stand-in for it, else Arimo
// (never the system's own pick, which is a different font, with other widths, on every machine).
QString measuringFamily(const QString &family);

// One-time setup shared by the app, tools and tests: fonts, substitutions,
// and room for the very large pictures print publications use.
void initCore();
// Whether a family might be one of the bundled fonts (a file of the fonts folder starts with its name, spaces left out). A window built before the bundled fonts are
// added gets the same sizes only if the program's own font is not one of them.
bool familyMayBeBundled(const QString &family);

} // namespace jp
