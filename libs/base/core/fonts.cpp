#include "core/fonts.h"
#include "core/fonttables.h"
#include "core/workthread.h"
#include "core/syslocale.h"

#include <atomic>
#include <map>
#include <mutex>
#include <system_error>
#include <vector>

#include "core/appinfo.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFont>
#include "core/startuptrace.h"
#include <QFontDatabase>
#include <QFontInfo>
#include <QGuiApplication>
#include <QPair>
#include <QTextCharFormat>
#include <QSet>
#include <QHash>
#include <QImageReader>
#include <QThread>
#include <algorithm>
#include <cmath>

Q_GUI_EXPORT int qt_defaultDpiY();

// The built-in resources (the measured letter widths among them), for
// programs that use the core without registering them first (jpubtool).
static void initCoreResources() { Q_INIT_RESOURCE(resources); }

namespace jp {

double fontPointFactor()
{
    const int dpi = qt_defaultDpiY();
    return dpi > 0 ? 72.0 / dpi : 1.0;
}


static QStringList g_families;

QStringList bundledFontDirs()
{
    const QString app = QCoreApplication::applicationDirPath();
    // Beside the program (Windows), the Linux packages' share folder (the
    // suite's, which the apps share, or the app's own before 0.7.0), and a
    // macOS app's Resources folder.
    QStringList dirs{app + "/fonts", app + "/../share/jeffoffice/fonts", app + "/../share/" + appInfo().fileName + "/fonts", app + "/../fonts",
                     app + "/../Resources/fonts"};
#ifdef JP_SOURCE_DIR
    dirs << QStringLiteral(JP_SOURCE_DIR) + "/resources/fonts";
#endif
    return dirs;
}

// Every place that adds a font to the application's database or takes one away calls fontsChanged() after (the text engine remembers which families there are, and
// forgets when this number changes): addFontFile below, and the callers of QFontDatabase::addApplicationFont*/removeApplicationFont elsewhere.
static std::atomic<int> g_fontGeneration{0};
int fontGeneration() { return g_fontGeneration.load(); }
void fontsChanged() { ++g_fontGeneration; }

// Adds a font file; an italic face whose flags say upright is added from a
// copy with the flags right (only italic-named files are looked at, and
// mapped, so the fonts that are right are not read in full).
static int addFontFile(const QDir &dir, const QString &name)
{
    if (name.contains(QLatin1String("Italic"), Qt::CaseInsensitive) || name.contains(QLatin1String("Oblique"), Qt::CaseInsensitive)) {
        QByteArray fixed;
        {
            QFile file(dir.filePath(name));
            if (file.open(QIODevice::ReadOnly))
                if (uchar *map = file.map(0, file.size())) {
                    fixed = fontWithItalicFlags(QByteArray::fromRawData(reinterpret_cast<const char *>(map), file.size()));
                    file.unmap(map);
                }
        }
        if (!fixed.isEmpty()) {
            const int id = QFontDatabase::addApplicationFontFromData(fixed);
            fontsChanged();
            return id;
        }
    }
    const int id = QFontDatabase::addApplicationFont(dir.filePath(name));
    fontsChanged();
    return id;
}

int loadBundledFonts() { return loadFontsFrom(bundledFontDirs()); }

int loadFontsFrom(const QStringList &dirs)
{
#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
    // Qt keeps the font added last when two have a family and style. Fonts added before the database is first used are listed with the computer's own by
    // fontconfig, in an order that follows a hash of each file's path: so for a family both have (DejaVu Sans, Carlito, and Caladea, on many Linux computers) the winner
    // depended on the folder the fonts were in (an AppImage's changes at every start). Built first, the database has the computer's fonts before ours are added, as it does
    // when Qt rebuilds it after a font is removed, and ours come last, wherever they are.
    startupMark("fonts: before system db build");
    (void)QFontDatabase::families();
    startupMark("fonts: system db built");
#endif
    int n = 0;
    for (const QString &d : dirs) {
        QDir dir(d);
        if (!dir.exists()) continue;
        for (const QString &f : dir.entryList({"*.ttf", "*.otf"}, QDir::Files)) {
            const int id = addFontFile(dir, f);
            if (id < 0) continue;
            ++n;
            for (const QString &fam : QFontDatabase::applicationFontFamilies(id))
                if (!g_families.contains(fam)) g_families << fam;
        }
        if (n) break;
    }
    g_families.sort();
    return n;
}

QStringList bundledFamilies() { return g_families; }

// Metric-compatible replacements first; otherwise the closest open design.
static const QHash<QString, QString> &table()
{
    static const QHash<QString, QString> t{
        {"Arial", "Arimo"}, {"Helvetica", "Arimo"}, {"Arial Unicode MS", "Arimo"}, {"Liberation Sans", "Arimo"},
        {"Times New Roman", "Tinos"}, {"Times", "Tinos"}, {"Liberation Serif", "Tinos"},
        {"Courier New", "Cousine"}, {"Courier", "Cousine"}, {"Liberation Mono", "Cousine"}, {"Lucida Console", "Cousine"},
        {"Calibri", "Carlito"}, {"Calibri Light", "Carlito"}, {"Cambria", "Caladea"}, {"Georgia", "Gelasio"},
        {"Segoe UI", "Selawik"}, {"Segoe UI Light", "Selawik Light"}, {"Segoe UI Semilight", "Selawik Semilight"}, {"Segoe UI Semibold", "Selawik Semibold"}, {"Comic Sans MS", "Comic Relief"}, {"Garamond", "EB Garamond"},
        {"Book Antiqua", "TeX Gyre Pagella"}, {"Palatino Linotype", "TeX Gyre Pagella"}, {"Palatino", "TeX Gyre Pagella"},
        {"Bookman Old Style", "TeX Gyre Bonum"}, {"Century Schoolbook", "TeX Gyre Schola"}, {"Century Gothic", "TeX Gyre Adventor"},
        {"Gill Sans MT", "Cabin"}, {"Gill Sans", "Cabin"}, {"Abadi", "Cabin"}, {"Abadi MT Condensed Light", "Archivo Narrow"},
        {"Tw Cen MT", "Jost"}, {"Futura", "Jost"}, {"AG_Futura", "Jost"}, {"Futura Md BT", "Jost"}, {"Futura Bk BT", "Jost"},
        {"Franklin Gothic Book", "Libre Franklin"}, {"Franklin Gothic Medium", "Libre Franklin"}, {"Franklin Gothic Demi", "Libre Franklin"},
        {"Franklin Gothic Demi Cond", "Libre Franklin"}, {"Franklin Gothic Medium Cond", "Libre Franklin"}, {"Franklin Gothic Heavy", "Libre Franklin"},
        {"Arial Narrow", "Liberation Sans Narrow"}, {"Arial Black", "Archivo Black"}, {"Impact", "Anton"},
        {"Verdana", "DejaVu Sans"}, {"Tahoma", "DejaVu Sans"}, {"Trebuchet MS", "Open Sans"}, {"Corbel", "Carlito"}, {"Candara", "Cabin"},
        {"Constantia", "Gelasio"}, {"Sylfaen", "Gelasio"}, {"Consolas", "IBM Plex Mono"},
        {"Rockwell", "Arvo"}, {"Rockwell Condensed", "Roboto Slab"}, {"Rockwell Extra Bold", "Alfa Slab One"},
        {"Agency FB", "Archivo Narrow"}, {"Castellar", "Cinzel"}, {"Copperplate Gothic Bold", "Cinzel"}, {"Copperplate Gothic Light", "Cinzel"},
        {"Old English Text MT", "UnifrakturMaguntia"}, {"CloisterBlack BT", "UnifrakturMaguntia"}, {"Brush Script MT", "Kaushan Script"},
        {"Lucida Handwriting", "Merienda"}, {"Juice ITC", "Mountains of Christmas"}, {"Monotype Corsiva", "Dancing Script"}, {"Edwardian Script ITC", "Great Vibes"},
        {"Bodoni MT", "Playfair Display"}, {"Baskerville Old Face", "Tinos"}, {"Elephant", "Abril Fatface"},
        {"Bernard MT Condensed", "Abril Fatface"}, {"Haettenschweiler", "Anton"}, {"Gill Sans Ultra Bold", "Archivo Black"},
        {"Perpetua", "Crimson Text"}, {"Goudy Old Style", "Crimson Text"}, {"Lucida Sans", "DejaVu Sans"}, {"Lucida Sans Unicode", "DejaVu Sans"},
        {"Microsoft Sans Serif", "Arimo"}, {"MS Sans Serif", "Arimo"}, {"MS Serif", "Tinos"}, {"Script MT Bold", "Pacifico"},
        {"Imprint MT Shadow", "EB Garamond"}, {"OCR A Extended", "IBM Plex Mono"}, {"Kristen ITC", "Comic Relief"}, {"Papyrus", "Mountains of Christmas"},
        // Measured against each Windows font and Publisher's own test pages (Oct 8):
        // the nearest bundled face of the same kind.
        {"Algerian", "Cinzel"},
        {"Arial Rounded MT Bold", "Nunito"},
        {"Bahnschrift", "IBM Plex Sans"},
        {"Bahnschrift Condensed", "Archivo Narrow"},
        {"Bahnschrift Light", "IBM Plex Sans"},
        {"Bahnschrift Light Condensed", "Archivo Narrow"},
        {"Bahnschrift Light SemiCondensed", "Archivo Narrow"},
        {"Bahnschrift SemiBold", "IBM Plex Sans"},
        {"Bahnschrift SemiBold Condensed", "Archivo Narrow"},
        {"Bahnschrift SemiBold SemiCondensed", "Archivo Narrow"},
        {"Bahnschrift SemiCondensed", "Archivo Narrow"},
        {"Bahnschrift SemiLight", "IBM Plex Sans"},
        {"Bahnschrift SemiLight Condensed", "Archivo Narrow"},
        {"Bahnschrift SemiLight SemiCondensed", "Archivo Narrow"},
        {"Bauhaus 93", "Jost"},
        {"Bell MT", "Tinos"},
        {"Berlin Sans FB", "Jost"},
        {"Berlin Sans FB Demi", "Jost"},
        {"Blackadder ITC", "Great Vibes"},
        {"Bodoni MT Black", "Abril Fatface"},
        {"Bodoni MT Condensed", "Playfair Display"},
        {"Bodoni MT Poster Compressed", "Anton"},
        {"Bradley Hand ITC", "Comic Neue"},
        {"Britannic Bold", "Lato"},
        {"Broadway", "Abril Fatface"},
        {"Californian FB", "Crimson Text"},
        {"Calisto MT", "Tinos"},
        {"Cambria Math", "Caladea"},
        {"Candara Light", "Cabin"},
        {"Cascadia Code", "IBM Plex Mono"},
        {"Cascadia Code ExtraLight", "IBM Plex Mono"},
        {"Cascadia Code Light", "IBM Plex Mono"},
        {"Cascadia Code SemiBold", "IBM Plex Mono"},
        {"Cascadia Code SemiLight", "IBM Plex Mono"},
        {"Cascadia Mono", "IBM Plex Mono"},
        {"Cascadia Mono ExtraLight", "IBM Plex Mono"},
        {"Cascadia Mono Light", "IBM Plex Mono"},
        {"Cascadia Mono SemiBold", "IBM Plex Mono"},
        {"Cascadia Mono SemiLight", "IBM Plex Mono"},
        {"Centaur", "EB Garamond"},
        {"Century", "TeX Gyre Schola"},
        {"Chiller", "Mountains of Christmas"},
        {"Colonna MT", "Cormorant Garamond"},
        {"Cooper Black", "Fraunces"},
        {"Corbel Light", "Carlito"},
        {"Curlz MT", "Mountains of Christmas"},
        {"Dubai", "Carlito"},
        {"Dubai Light", "Carlito"},
        {"Dubai Medium", "Carlito"},
        {"Engravers MT", "Cinzel"},
        {"Eras Bold ITC", "Selawik"},
        {"Eras Demi ITC", "Selawik Semibold"},
        {"Eras Light ITC", "Selawik Light"},
        {"Eras Medium ITC", "Selawik"},
        {"Felix Titling", "Cinzel"},
        {"Footlight MT Light", "Cormorant Garamond"},
        {"Forte", "Lobster"},
        {"Freestyle Script", "Great Vibes"},
        {"French Script MT", "Great Vibes"},
        {"Gabriola", "Great Vibes"},
        {"Gigi", "Lobster"},
        {"Gill Sans MT Condensed", "Archivo Narrow"},
        {"Gill Sans MT Ext Condensed Bold", "Oswald"},
        {"Gill Sans Ultra Bold Condensed", "Anton"},
        {"Gloucester MT Extra Condensed", "EB Garamond"},
        {"Goudy Stout", "Alfa Slab One"},
        {"Harlow Solid Italic", "Lobster"},
        {"Harrington", "Playfair Display"},
        {"High Tower Text", "Crimson Text"},
        {"Informal Roman", "Dancing Script"},
        {"Ink Free", "Comic Neue"},
        {"Jokerman", "Permanent Marker"},
        {"Kunstler Script", "Great Vibes"},
        {"Lucida Bright", "Merriweather"},
        {"Lucida Calligraphy", "Merienda"},
        {"Lucida Fax", "Arvo"},
        {"Lucida Sans Typewriter", "Cousine"},
        {"Magneto", "Archivo Black"},
        {"Maiandra GD", "Selawik"},
        {"Matura MT Script Capitals", "Merienda"},
        {"Mistral", "Caveat"},
        {"Modern No. 20", "Tinos"},
        {"MS Reference Sans Serif", "DejaVu Sans"},
        {"MV Boli", "Comic Relief"},
        {"Niagara Engraved", "Anton"},
        {"Niagara Solid", "Anton"},
        {"Onyx", "Cormorant Garamond"},
        {"Palace Script MT", "Great Vibes"},
        {"Parchment", "Great Vibes"},
        {"Perpetua Titling MT", "Cinzel"},
        {"Playbill", "Anton"},
        {"Poor Richard", "EB Garamond"},
        {"Pristina", "Caveat"},
        {"Rage Italic", "Kaushan Script"},
        {"Ravie", "Bungee"},
        {"Segoe Print", "Comic Relief"},
        {"Segoe Script", "Merienda"},
        {"Segoe UI Black", "Libre Franklin"},
        {"Segoe UI Variable Display", "Selawik"},
        {"Segoe UI Variable Display Light", "Selawik Light"},
        {"Segoe UI Variable Display Semibold", "Selawik Semibold"},
        {"Segoe UI Variable Display Semilight", "Selawik Semilight"},
        {"Segoe UI Variable Small", "Selawik"},
        {"Segoe UI Variable Small Light", "Selawik Light"},
        {"Segoe UI Variable Small Semibold", "Selawik Semibold"},
        {"Segoe UI Variable Small Semilight", "Selawik Semilight"},
        {"Segoe UI Variable Text", "Selawik"},
        {"Segoe UI Variable Text Light", "Selawik Light"},
        {"Segoe UI Variable Text Semibold", "Selawik Semibold"},
        {"Segoe UI Variable Text Semilight", "Selawik Semilight"},
        {"Showcard Gothic", "Archivo Black"},
        {"Snap ITC", "Bungee"},
        {"Stencil", "Archivo Black"},
        {"Tempus Sans ITC", "Comic Neue"},
        {"Tw Cen MT Condensed", "Archivo Narrow"},
        {"Tw Cen MT Condensed Extra Bold", "Oswald"},
        {"Viner Hand ITC", "Kaushan Script"},
        {"Vivaldi", "Great Vibes"},
        {"Vladimir Script", "Great Vibes"},
        {"Wide Latin", "Alfa Slab One"},
    };
    return t;
}

// Condensed originals keep their width by scaling the substitute horizontally.
static const QHash<QString, int> &stretches()
{
    static const QHash<QString, int> t{
        {"Lucida Handwriting", 114}, {"Franklin Gothic Medium Cond", 75}, 
        {"Abadi MT Condensed Light", 85}, 
    };
    return t;
}

QString interchangeFontName(const QString &family)
{
    // Only the open fonts drawn to the same character widths as a standard
    // font; text laid out with one lays out the same with the other.
    static const QHash<QString, QString> t{
        {"Arimo", "Arial"}, {"Tinos", "Times New Roman"}, {"Cousine", "Courier New"},
        {"Carlito", "Calibri"}, {"Caladea", "Cambria"}, {"Gelasio", "Georgia"},
        {"Comic Relief", "Comic Sans MS"}, {"Selawik", "Segoe UI"}, {"Liberation Sans Narrow", "Arial Narrow"},
    };
    return t.value(family, family);
}

// Stand-ins drawn to the originals' widths, for each style (regular, bold,
// italic, bold italic; 0 where nothing was measured, which takes the
// regular or bold one): the letters narrowed or widened (percent) and the
// word space (ems). Measured from the character widths of the fonts embedded
// in Publisher's PDFs of 284 publications, weighted by how often each
// character appears in them, against the stand-ins (Oct 7): Cabin's letters
// run 5% wider than Gill Sans MT's and 10% narrower than its bold, and its
// spaces 24% narrower.
// They hold only for the stand-in they were measured with (macOS draws Gill
// Sans MT with its own Gill Sans, which needs none).
struct StandInWidths { const char *standIn; int stretch[4]; double space[4]; };
static const QHash<QString, StandInWidths> &standInWidths()
{
    static const QHash<QString, StandInWidths> t{
        {"Gill Sans MT", {"Cabin", {95, 109, 92, 103}, {0.278, 0.278, 0.278, 0.278}}},
        {"Franklin Gothic Book", {"Libre Franklin", {89, 0, 85, 0}, {0.25, 0, 0.25, 0}}},
        {"Franklin Gothic Demi", {"Libre Franklin", {89, 0, 88, 0}, {0.25, 0, 0.25, 0}}},
        // Heavy against Libre Franklin ExtraBold: 3.4% wider over a sample
        // of ordinary text (Oct 8, the Windows font's advances).
        {"Franklin Gothic Heavy", {"Libre Franklin", {97, 0, 0, 0}, {0, 0, 0, 0}}},
        // (Agency FB's letters stay: asked to narrow, its stand-in Saira
        // Condensed switches to a narrower face of its own instead.)
        {"Agency FB", {"Archivo Narrow", {85, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Garamond", {"EB Garamond", {0, 101, 88, 0}, {0.25, 0.25, 0.25, 0}}},
        {"Imprint MT Shadow", {"EB Garamond", {110, 0, 0, 0}, {0.25, 0, 0, 0}}},
        {"Castellar", {"Cinzel", {116, 0, 0, 0}, {0.36, 0, 0, 0}}},
        {"Arial Rounded MT Bold", {"Nunito", {103, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Abadi", {"Cabin", {0, 0, 0, 0}, {0.302, 0, 0, 0}}},
        // Measured with Qt against each Windows font's advances over a sample of
        // ordinary text (Oct 8).
        {"Algerian", {"Cinzel", {97, 95, 0, 0}, {0, 0, 0, 0}}},
        {"Bahnschrift", {"IBM Plex Sans", {0, 95, 0, 0}, {0, 0, 0, 0}}},
        {"Bahnschrift Condensed", {"Archivo Narrow", {90, 84, 0, 0}, {0, 0, 0, 0}}},
        {"Bahnschrift Light", {"IBM Plex Sans", {0, 95, 0, 0}, {0, 0, 0, 0}}},
        {"Bahnschrift Light Condensed", {"Archivo Narrow", {90, 84, 0, 0}, {0, 0, 0, 0}}},
        {"Bahnschrift Light SemiCondensed", {"Archivo Narrow", {106, 99, 0, 0}, {0, 0, 0, 0}}},
        {"Bahnschrift SemiBold", {"IBM Plex Sans", {95, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Bahnschrift SemiBold Condensed", {"Archivo Narrow", {84, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Bahnschrift SemiCondensed", {"Archivo Narrow", {106, 99, 0, 0}, {0, 0, 0, 0}}},
        {"Bahnschrift SemiLight", {"IBM Plex Sans", {0, 95, 0, 0}, {0, 0, 0, 0}}},
        {"Bahnschrift SemiLight Condensed", {"Archivo Narrow", {90, 84, 0, 0}, {0, 0, 0, 0}}},
        {"Bahnschrift SemiLight SemiCondensed", {"Archivo Narrow", {106, 99, 0, 0}, {0, 0, 0, 0}}},
        {"Baskerville Old Face", {"Tinos", {97, 92, 0, 0}, {0, 0, 0, 0}}},
        {"Bauhaus 93", {"Jost", {94, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Bell MT", {"Tinos", {0, 102, 94, 0}, {0, 0, 0, 0}}},
        {"Berlin Sans FB", {"Jost", {97, 101, 0, 0}, {0, 0, 0, 0}}},
        {"Berlin Sans FB Demi", {"Jost", {94, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Bernard MT Condensed", {"Abril Fatface", {84, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Blackadder ITC", {"Great Vibes", {107, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Bodoni MT", {"Playfair Display", {95, 90, 0, 102}, {0, 0, 0, 0}}},
        {"Bodoni MT Black", {"Abril Fatface", {112, 0, 119, 0}, {0, 0, 0, 0}}},
        {"Bodoni MT Condensed", {"Playfair Display", {64, 73, 67, 74}, {0, 0, 0, 0}}},
        {"Bodoni MT Poster Compressed", {"Anton", {60, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Broadway", {"Abril Fatface", {119, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Brush Script MT", {"Kaushan Script", {84, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Calibri Light", {"Carlito", {0, 96, 99, 0}, {0, 0, 0, 0}}},
        {"Californian FB", {"Crimson Text", {103, 99, 94, 0}, {0, 0, 0, 0}}},
        {"Calisto MT", {"Tinos", {105, 103, 94, 96}, {0, 0, 0, 0}}},
        {"Cambria", {"Caladea", {104, 102, 0, 0}, {0, 0, 0, 0}}},
        {"Cambria Math", {"Caladea", {104, 95, 0, 0}, {0, 0, 0, 0}}},
        {"Candara", {"Cabin", {0, 0, 104, 98}, {0, 0, 0, 0}}},
        {"Candara Light", {"Cabin", {0, 96, 103, 0}, {0, 0, 0, 0}}},
        {"Cascadia Code", {"IBM Plex Mono", {98, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Cascadia Code ExtraLight", {"IBM Plex Mono", {98, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Cascadia Code Light", {"IBM Plex Mono", {98, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Cascadia Code SemiBold", {"IBM Plex Mono", {98, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Cascadia Code SemiLight", {"IBM Plex Mono", {98, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Cascadia Mono", {"IBM Plex Mono", {98, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Cascadia Mono ExtraLight", {"IBM Plex Mono", {98, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Cascadia Mono Light", {"IBM Plex Mono", {98, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Cascadia Mono SemiBold", {"IBM Plex Mono", {98, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Cascadia Mono SemiLight", {"IBM Plex Mono", {98, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Centaur", {"EB Garamond", {96, 87, 0, 0}, {0, 0, 0, 0}}},
        {"Century", {"TeX Gyre Schola", {0, 89, 0, 0}, {0, 0, 0, 0}}},
        {"Chiller", {"Mountains of Christmas", {82, 79, 0, 0}, {0, 0, 0, 0}}},
        {"Colonna MT", {"Cormorant Garamond", {107, 105, 0, 0}, {0, 0, 0, 0}}},
        {"Consolas", {"IBM Plex Mono", {92, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Constantia", {"Gelasio", {98, 92, 93, 89}, {0, 0, 0, 0}}},
        {"Cooper Black", {"Fraunces", {104, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Copperplate Gothic Bold", {"Cinzel", {102, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Copperplate Gothic Light", {"Cinzel", {0, 98, 0, 0}, {0, 0, 0, 0}}},
        {"Corbel", {"Carlito", {0, 104, 98, 101}, {0, 0, 0, 0}}},
        {"Corbel Light", {"Carlito", {97, 95, 93, 0}, {0, 0, 0, 0}}},
        {"Curlz MT", {"Mountains of Christmas", {107, 102, 0, 0}, {0, 0, 0, 0}}},
        {"Dubai", {"Carlito", {0, 102, 0, 0}, {0, 0, 0, 0}}},
        {"Dubai Light", {"Carlito", {98, 95, 0, 0}, {0, 0, 0, 0}}},
        {"Dubai Medium", {"Carlito", {102, 99, 0, 0}, {0, 0, 0, 0}}},
        {"Edwardian Script ITC", {"Great Vibes", {91, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Elephant", {"Abril Fatface", {108, 0, 110, 0}, {0, 0, 0, 0}}},
        {"Engravers MT", {"Cinzel", {141, 138, 0, 0}, {0, 0, 0, 0}}},
        {"Eras Bold ITC", {"Selawik", {107, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Eras Demi ITC", {"Selawik Semibold", {102, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Eras Medium ITC", {"Selawik", {0, 93, 0, 0}, {0, 0, 0, 0}}},
        {"Felix Titling", {"Cinzel", {105, 103, 0, 0}, {0, 0, 0, 0}}},
        {"Footlight MT Light", {"Cormorant Garamond", {106, 104, 0, 0}, {0, 0, 0, 0}}},
        {"Forte", {"Lobster", {80, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Franklin Gothic Demi Cond", {"Libre Franklin", {78, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Franklin Gothic Medium", {"Libre Franklin", {90, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Freestyle Script", {"Great Vibes", {85, 0, 0, 0}, {0, 0, 0, 0}}},
        {"French Script MT", {"Great Vibes", {96, 0, 0, 0}, {0, 0, 0, 0}}},
        // Regular Gill Sans MT Condensed: its letters keep the font's own
        // advances (fontwidths.txt), so the stand-in is narrowed to the
        // letters' ink: a U 75 points wide at 233 pt in Publisher's picture
        // (the squeeze to the advances, 83%, drew it 90).
        {"Gill Sans MT Condensed", {"Archivo Narrow", {66, 78, 0, 0}, {0, 0, 0, 0}}},
        {"Gill Sans MT Ext Condensed Bold", {"Oswald", {60, 60, 0, 0}, {0, 0, 0, 0}}},
        {"Gill Sans Ultra Bold", {"Archivo Black", {115, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Gill Sans Ultra Bold Condensed", {"Anton", {112, 0, 0, 0}, {0, 0, 0, 0}}},
        // Drawn in the stand-in's ExtraBold face (substituteWeight), one
        // weight for both: its regular face at 72% carried 0.6 of the
        // original's ink, the bold at 62% 0.85, the ExtraBold at 62% 0.91
        // (line by line against Publisher's PDFs, Oct 10; capitals alone want
        // 60%, small letters 64%; wider carries more ink but scores worse).
        {"Gloucester MT Extra Condensed", {"EB Garamond", {62, 62, 0, 0}, {0, 0, 0, 0}}},
        {"Goudy Old Style", {"Crimson Text", {0, 95, 0, 0}, {0, 0, 0, 0}}},
        {"Goudy Stout", {"Alfa Slab One", {160, 160, 0, 0}, {0, 0, 0, 0}}},
        {"Haettenschweiler", {"Anton", {77, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Harrington", {"Playfair Display", {96, 94, 0, 0}, {0, 0, 0, 0}}},
        {"High Tower Text", {"Crimson Text", {107, 98, 0, 0}, {0, 0, 0, 0}}},
        {"Informal Roman", {"Dancing Script", {103, 100, 0, 0}, {0, 0, 0, 0}}},
        {"Ink Free", {"Comic Neue", {0, 97, 0, 0}, {0, 0, 0, 0}}},
        {"Jokerman", {"Permanent Marker", {97, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Juice ITC", {"Mountains of Christmas", {80, 76, 0, 0}, {0, 0, 0, 0}}},
        {"Kristen ITC", {"Comic Relief", {105, 99, 0, 0}, {0, 0, 0, 0}}},
        {"Kunstler Script", {"Great Vibes", {88, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Lucida Bright", {"Merriweather", {102, 0, 107, 110}, {0, 0, 0, 0}}},
        {"Lucida Calligraphy", {"Merienda", {109, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Lucida Fax", {"Arvo", {107, 105, 102, 103}, {0, 0, 0, 0}}},
        {"Lucida Sans", {"DejaVu Sans", {97, 88, 0, 0}, {0, 0, 0, 0}}},
        {"Lucida Sans Unicode", {"DejaVu Sans", {97, 83, 0, 0}, {0, 0, 0, 0}}},
        {"Maiandra GD", {"Selawik", {0, 94, 0, 0}, {0, 0, 0, 0}}},
        {"Matura MT Script Capitals", {"Merienda", {90, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Microsoft Sans Serif", {"Arimo", {0, 92, 0, 0}, {0, 0, 0, 0}}},
        {"Mistral", {"Caveat", {98, 96, 0, 0}, {0, 0, 0, 0}}},
        {"Modern No. 20", {"Tinos", {0, 93, 0, 0}, {0, 0, 0, 0}}},
        {"Monotype Corsiva", {"Dancing Script", {0, 97, 0, 0}, {0, 0, 0, 0}}},
        {"MS Reference Sans Serif", {"DejaVu Sans", {0, 87, 0, 0}, {0, 0, 0, 0}}},
        {"MV Boli", {"Comic Relief", {104, 98, 0, 0}, {0, 0, 0, 0}}},
        {"Niagara Engraved", {"Anton", {60, 60, 0, 0}, {0, 0, 0, 0}}},
        {"Niagara Solid", {"Anton", {60, 60, 0, 0}, {0, 0, 0, 0}}},
        {"Old English Text MT", {"UnifrakturMaguntia", {103, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Onyx", {"Cormorant Garamond", {60, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Palace Script MT", {"Great Vibes", {78, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Papyrus", {"Mountains of Christmas", {117, 111, 0, 0}, {0, 0, 0, 0}}},
        {"Parchment", {"Great Vibes", {63, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Perpetua", {"Crimson Text", {93, 99, 91, 104}, {0, 0, 0, 0}}},
        {"Perpetua Titling MT", {"Cinzel", {106, 114, 0, 0}, {0, 0, 0, 0}}},
        {"Playbill", {"Anton", {63, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Poor Richard", {"EB Garamond", {95, 86, 0, 0}, {0, 0, 0, 0}}},
        {"Pristina", {"Caveat", {96, 94, 0, 0}, {0, 0, 0, 0}}},
        {"Rage Italic", {"Kaushan Script", {91, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Ravie", {"Bungee", {113, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Rockwell", {"Arvo", {96, 0, 90, 92}, {0, 0, 0, 0}}},
        // Regular Rockwell Condensed is drawn in Roboto Slab Bold (its own
        // bold is wider, 86%, and drawn in the ExtraBold): Roboto Slab Regular
        // at 71% carried 0.85 of the original's ink, the bold at 60% 1.0; its
        // bold in the Bold at 86% 0.94, the ExtraBold 1.01 (Oct 10, as
        // Gloucester).
        {"Rockwell Condensed", {"Roboto Slab", {60, 86, 0, 0}, {0, 0, 0, 0}}},
        {"Rockwell Extra Bold", {"Alfa Slab One", {111, 0, 0, 0}, {0, 0, 0, 0}}},
        // Narrower than its advances ask (98): Pacifico's letters are wider and
        // heavier than the original's, and run into each other at 98.
        {"Script MT Bold", {"Pacifico", {86, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe Print", {"Comic Relief", {110, 103, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe Script", {"Merienda", {112, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe UI", {"Selawik", {0, 0, 98, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Black", {"Libre Franklin", {103, 105, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Light", {"Selawik Light", {0, 0, 98, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Semibold", {"Selawik Semibold", {98, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Semilight", {"Selawik Semilight", {0, 0, 98, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Variable Display", {"Selawik", {98, 91, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Variable Display Light", {"Selawik Light", {96, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Variable Display Semibold", {"Selawik Semibold", {97, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Variable Display Semilight", {"Selawik Semilight", {96, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Variable Small", {"Selawik", {104, 97, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Variable Small Light", {"Selawik Light", {105, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Variable Small Semibold", {"Selawik Semibold", {102, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Variable Small Semilight", {"Selawik Semilight", {105, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Variable Text", {"Selawik", {0, 93, 0, 0}, {0, 0, 0, 0}}},
        {"Segoe UI Variable Text Semibold", {"Selawik Semibold", {98, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Snap ITC", {"Bungee", {97, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Stencil", {"Archivo Black", {98, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Sylfaen", {"Gelasio", {96, 82, 0, 0}, {0, 0, 0, 0}}},
        {"Tahoma", {"DejaVu Sans", {85, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Tempus Sans ITC", {"Comic Neue", {0, 98, 0, 0}, {0, 0, 0, 0}}},
        {"Trebuchet MS", {"Open Sans", {98, 96, 105, 103}, {0, 0, 0, 0}}},
        // Regular Tw Cen MT is drawn in Jost Medium (substituteWeight): Jost
        // Regular at 94% carried 0.88 of the original's ink, the Medium at 85%
        // 1.0 (at 90%, its letters' own width, 1.05, and scored worse against
        // Publisher's pictures); italic keeps the Regular's 94% (Oct 10).
        {"Tw Cen MT", {"Jost", {85, 89, 94, 83}, {0, 0, 0, 0}}},
        {"Tw Cen MT Condensed", {"Archivo Narrow", {82, 90, 0, 0}, {0, 0, 0, 0}}},
        {"Tw Cen MT Condensed Extra Bold", {"Oswald", {94, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Viner Hand ITC", {"Kaushan Script", {117, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Vivaldi", {"Great Vibes", {108, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Vladimir Script", {"Great Vibes", {110, 0, 0, 0}, {0, 0, 0, 0}}},
        {"Wide Latin", {"Alfa Slab One", {157, 0, 0, 0}, {0, 0, 0, 0}}},
    };
    return t;
}

// The table's entry for a missing font when its stand-in is the one drawn.
static const StandInWidths *measuredStandIn(const QString &family)
{
    const auto w = standInWidths().constFind(family);
    if (w == standInWidths().constEnd()) return nullptr;
    static QHash<QString, bool> drawn;   // main thread only, like all layout
    static int drawnGeneration = -1;     // (what is drawn depends on which fonts there are: asked again when they change)
    if (drawnGeneration != fontGeneration()) {
        drawn.clear();
        drawnGeneration = fontGeneration();
    }
    auto it = drawn.constFind(family);
    if (it == drawn.constEnd()) {
        QFont f(family);
        f.setFamilies({family});
        it = drawn.insert(family, QFontInfo(f).family().compare(standInOnThisPlatform(QLatin1String(w->standIn)), Qt::CaseInsensitive) == 0);
    }
    return *it ? &*w : nullptr;
}

// Whether a family is installed or an application font. The font database
// takes about 0.2 ms to say, and layout asks it of every run: its answers are
// kept until fonts are added or removed.
// Every question goes through askDatabase(), which counts it. The font database (its first filling, its name lookups) is asked from the main thread
// only: workers read a copy of the family names (familyInstalled below).
static std::atomic<qint64> g_databaseAsked{0}, g_databaseAskedOffMain{0};
static std::atomic<QThread *> g_fontThread{nullptr};
qint64 fontDatabaseAskedForTest() { return g_databaseAsked.load(); }
qint64 fontDatabaseAskedOffMainForTest() { return g_databaseAskedOffMain.load(); }

static bool onFontThread() { return !g_fontThread.load() || QThread::currentThread() == g_fontThread.load(); }
// The font thread, known: what the unlocked caches below need (before initCore, in tools, two threads could both be "the" font thread).
QThread *setFontThreadForTest(QThread *thread) { return g_fontThread.exchange(thread); }
static bool onKnownFontThread() { const QThread *t = g_fontThread.load(); return t && QThread::currentThread() == t; }

namespace {
std::mutex g_overrideLock;
QHash<QString, int> g_override;   // (lowercase names; tests only)
std::atomic<bool> g_anyOverride{false};
}   // namespace

void overrideFamilyForTest(const QString &family, int installed)
{
    {
        std::lock_guard<std::mutex> lock(g_overrideLock);
        if (installed < 0) g_override.remove(family.toLower());
        else g_override.insert(family.toLower(), installed ? 1 : 0);
        g_anyOverride = !g_override.isEmpty();
    }
    fontsChanged();
}

int familyOverrideForTest(const QString &family)
{
    if (!g_anyOverride.load()) return -1;
    std::lock_guard<std::mutex> lock(g_overrideLock);
    return g_override.value(family.toLower(), -1);
}

namespace {
QHash<QString, QList<TestFace>> g_testFaces;   // (lowercase names; tests only; under g_overrideLock)
std::atomic<bool> g_anyTestFaces{false};
}   // namespace

void overrideFacesForTest(const QString &family, const QList<TestFace> &faces)
{
    {
        std::lock_guard<std::mutex> lock(g_overrideLock);
        if (faces.isEmpty()) g_testFaces.remove(family.toLower());
        else g_testFaces.insert(family.toLower(), faces);
        g_anyTestFaces = !g_testFaces.isEmpty();
    }
    fontsChanged();
}

// The faces a test gave a family (a copy), empty when it gave none.
static QList<TestFace> testFacesOf(const QString &family)
{
    if (!g_anyTestFaces.load()) return {};
    std::lock_guard<std::mutex> lock(g_overrideLock);
    return g_testFaces.value(family.toLower());
}

static bool askDatabase(const QString &family)
{
    ++g_databaseAsked;
    if (!onFontThread()) ++g_databaseAskedOffMain;
    if (const int set = familyOverrideForTest(family); set >= 0) return set == 1;
    if (g_anyTestFaces.load() && !testFacesOf(family).isEmpty()) return true;
    return QFontDatabase::hasFamily(family);
}

namespace {
std::mutex g_installedLock;
QSet<QString> g_installed;   // (lowercase names)
bool g_haveInstalled = false;
std::atomic<qint64> g_installedMisses{0};
}   // namespace

static QString installedKey(QString family)
{
    family = family.trimmed();
    if (family.endsWith(QLatin1Char(']'))) {   // "Name [Foundry]"
        const qsizetype open = family.lastIndexOf(QLatin1Char('['));
        if (open > 0) family = family.left(open).trimmed();
    }
    return family.toLower();
}

// (main thread)
static void refreshInstalledFamilies()
{
    QSet<QString> now;
    ++g_databaseAsked;
    for (const QString &f : QFontDatabase::families()) now.insert(installedKey(f));
    std::lock_guard<std::mutex> lock(g_installedLock);
    g_installed = std::move(now);
    g_haveInstalled = true;
}

bool familyInstalled(const QString &family)
{
    if (onFontThread()) return askDatabase(family);
    if (const int set = familyOverrideForTest(family); set >= 0) return set == 1;
    std::lock_guard<std::mutex> lock(g_installedLock);
    if (!g_haveInstalled) {
        ++g_installedMisses;
        return false;
    }
    return g_installed.contains(installedKey(family));
}

qint64 installedFamiliesMissedForTest() { return g_installedMisses.load(); }

static bool haveFamily(const QString &family)
{
    static QHash<QString, bool> cache;   // main thread only, like all layout
    static bool watching = false;
    if (!qGuiApp) return askDatabase(family);
    if (!watching) {
        QObject::connect(qGuiApp, &QGuiApplication::fontDatabaseChanged, qGuiApp, [] { cache.clear(); });
        watching = true;
    }
    auto it = cache.constFind(family);
    if (it == cache.constEnd()) {
        it = cache.insert(family, askDatabase(family));
    }
    return *it;
}

namespace {
// Answers about names a document gives, kept until fonts change (main thread only, like all layout).
struct DocumentFontCache {
    QHash<QString, DocumentFont> names;
    QHash<QString, bool> regular;
    int generation = -1;
    bool watching = false;
};
DocumentFontCache &documentFontCache()
{
    static DocumentFontCache c;
    if (c.generation != fontGeneration()) {
        c.names.clear();
        c.regular.clear();
        c.generation = fontGeneration();
    }
    if (!c.watching && qGuiApp) {
        QObject::connect(qGuiApp, &QGuiApplication::fontDatabaseChanged, qGuiApp, [] {
            documentFontCache().names.clear();
            documentFontCache().regular.clear();
        });
        c.watching = true;
    }
    return c;
}

QStringList stylesOfFamily(const QString &family)
{
    QStringList out;
    if (const QList<TestFace> faces = testFacesOf(family); !faces.isEmpty()) {
        for (const TestFace &f : faces) out << f.style;
        return out;
    }
    return QFontDatabase::styles(family);
}

// The weight and slant of a style of a family.
QPair<int, bool> faceOf(const QString &family, const QString &style)
{
    if (const QList<TestFace> faces = testFacesOf(family); !faces.isEmpty()) {
        for (const TestFace &f : faces)
            if (f.style.compare(style, Qt::CaseInsensitive) == 0) return {f.weight, f.italic};
        return {0, false};
    }
    return {QFontDatabase::weight(family, style), QFontDatabase::italic(family, style)};
}

DocumentFont findDocumentFont(const QString &name)
{
    DocumentFont d;
    d.family = name;
    if (askDatabase(name)) {
        d.installed = true;
        return d;
    }
    if (familyOverrideForTest(name) >= 0) return d;
    int tried = 0;
    for (qsizetype at = name.lastIndexOf(QLatin1Char(' ')); at > 0 && tried < kMostSplitPoints; at = at > 0 ? name.lastIndexOf(QLatin1Char(' '), at - 1) : -1, ++tried) {
        const QString base = name.left(at).trimmed(), rest = name.mid(at + 1).trimmed();
        if (base.isEmpty() || rest.isEmpty() || !askDatabase(base)) continue;
        for (const QString &style : stylesOfFamily(base))
            if (style.compare(rest, Qt::CaseInsensitive) == 0) {
                d.installed = true;
                d.family = base;
                d.style = style;
                const QStringList all = stylesOfFamily(base);
                const auto named = [&](const QString &words) {
                    for (const QString &other : all)
                        if (other.compare(style + QLatin1Char(' ') + words, Qt::CaseInsensitive) == 0) return other;
                    return QString();
                };
                d.bold = named(QStringLiteral("Bold"));
                d.italic = named(QStringLiteral("Italic"));
                if (d.italic.isEmpty()) d.italic = named(QStringLiteral("Oblique"));
                d.boldItalic = named(QStringLiteral("Bold Italic"));
                if (d.boldItalic.isEmpty()) d.boldItalic = named(QStringLiteral("Bold Oblique"));
                return d;
            }
    }
    return d;
}
}   // namespace

QString DocumentFont::styleFor(int weight, bool slanted) const
{
    if (style.isEmpty()) return {};
    if (weight == 400 && !slanted) return style;   // (QFont::Normal)
    if (weight != 400 && weight < 600) return {};
    const bool heavy = weight >= 600;
    return heavy ? (slanted ? boldItalic : bold) : italic;
}

void clearFontStyleName(QFont &font) { font.setStyleName(QString()); }
void clearFontStyleName(QTextCharFormat &format) { format.clearProperty(QTextFormat::FontStyleName); }

DocumentFont documentFont(const QString &name)
{
    if (name.isEmpty() || name.size() > kLongestFontName || !onKnownFontThread() || !qGuiApp) {
        DocumentFont d;
        d.family = name;
        d.installed = !name.isEmpty() && familyInstalled(name);
        return d;
    }
    DocumentFontCache &c = documentFontCache();
    const auto it = c.names.constFind(name);
    if (it != c.names.constEnd()) return *it;
    const DocumentFont d = findDocumentFont(name);
    if (c.names.size() >= kMostFontNames) c.names.clear();   // (a flood of names: start again, so the names in use now are kept)
    c.names.insert(name, d);
    return d;
}

bool plainFamilyGivesOtherFace(const QString &family)
{
    if (family.isEmpty() || family.size() > kLongestFontName || !onKnownFontThread() || !qGuiApp) return false;
    DocumentFontCache &c = documentFontCache();
    const auto it = c.regular.constFind(family);
    if (it != c.regular.constEnd()) return *it;
    bool other = false;
    if (askDatabase(family)) {
        QString regular, pick;
        const QStringList styles = stylesOfFamily(family);
        for (const QString &s : styles)
            if (regular.isEmpty() && s.compare(QLatin1String("Regular"), Qt::CaseInsensitive) == 0) regular = s;
        if (!regular.isEmpty()) {
            if (const QList<TestFace> faces = testFacesOf(family); !faces.isEmpty()) {
                for (const TestFace &f : faces)
                    if (pick.isEmpty() && f.weight == 400 && !f.italic) pick = f.style;
            } else {
                QFont f(family);
                f.setWeight(QFont::Normal);
                pick = QFontInfo(f).styleName();
            }
            const QPair<int, bool> r = faceOf(family, regular);
            const QPair<int, bool> p = pick.isEmpty() ? QPair<int, bool>(0, false) : faceOf(family, pick);
            other = !pick.isEmpty() && pick.compare(regular, Qt::CaseInsensitive) != 0 && r.first == 400 && !r.second && p.first == 400 && !p.second;
        }
    }
    if (c.regular.size() >= kMostFontNames) c.regular.clear();
    c.regular.insert(family, other);
    return other;
}

// A style's measured value: bold italic falls back to bold, then italic or
// bold to regular.
template <class T>
static T byStyle(const T (&v)[4], bool bold, bool italic)
{
    const int i = (bold ? 1 : 0) + (italic ? 2 : 0);
    if (v[i]) return v[i];
    if (i == 3 && v[1]) return v[1];
    return v[0];
}

int substituteStretch(const QString &family, bool bold, bool italic)
{
    if (fontReplacement(family).size()) return 100;
    if (haveFamily(family)) return 100;
    if (const StandInWidths *w = measuredStandIn(family))
        if (const int s = byStyle(w->stretch, bold, italic)) return s;
    return stretches().value(family, 100);
}

QList<StandInStretch> standInStretchesForTest()
{
    QList<StandInStretch> out;
    for (auto it = standInWidths().cbegin(); it != standInWidths().cend(); ++it) {
        StandInStretch s{it.key(), QString::fromLatin1(it->standIn), {}};
        for (int i = 0; i < 4; ++i) s.stretch[i] = it->stretch[i];
        out << s;
    }
    std::sort(out.begin(), out.end(), [](const StandInStretch &a, const StandInStretch &b) { return a.family < b.family; });
    return out;
}

double substituteSpaceEm(const QString &family, bool bold, bool italic)
{
    if (fontReplacement(family).size()) return 0;
    if (haveFamily(family)) return 0;
    if (const StandInWidths *w = measuredStandIn(family))
        if (const double em = byStyle(w->space, bold, italic); em > 0) return em;
    // AG_Futura's spaces are half an em (word gaps in reference PDFs of
    // book covers at 11, 16 and 36 pt); its stand-in Jost's are 0.3 em.
    if (family.compare(QLatin1String("AG_Futura"), Qt::CaseInsensitive) == 0) return 0.5;
    return 0;
}

// How much taller or shorter to draw a missing font's stand-in so its
// letters stand as high as the real font's: the real font's capital H,
// small x and ascender d (ink heights in the Windows fonts' outlines, read
// in place) over the stand-in's, their geometric mean, where all three
// differ the same way, within 10% of each other (one scale fits them all;
// Perpetua's ascenders differ from its capitals, so its stand-in is left
// alone), by 4% or more, kept within 0.8-1.25. Checked against
// Publisher's PDFs (its screen pictures place text differently). Only the
// drawing changes; widths, line breaks and spacing stay.
double substituteHeightScale(const QString &family, bool bold)
{
    if (fontReplacement(family).size()) return 1;
    struct Heights { const char *standIn; double regular, bold; };
    static const QHash<QString, Heights> t = {
        {"Arial Rounded MT Bold", {"Nunito", 1.042, 0}},
        {"Bell MT", {"Tinos", 0.95, 0}},
        {"Blackadder ITC", {"Great Vibes", 0.848, 0}},
        {"Bodoni MT Black", {"Abril Fatface", 0.892, 0}},
        {"Britannic Bold", {"Lato", 0.93, 0}},
        {"Californian FB", {"Crimson Text", 1.054, 1.045}},
        {"Candara", {"Cabin", 0.925, 0.919}},
        {"Candara Light", {"Cabin", 0.925, 0}},
        {"Centaur", {"EB Garamond", 0.944, 0}},
        {"Consolas", {"IBM Plex Mono", 0.932, 0.936}},
        {"Copperplate Gothic Bold", {"Cinzel", 0.924, 0}},
        {"Copperplate Gothic Light", {"Cinzel", 0.925, 0}},
        {"Courier New", {"Cousine", 0.837, 0.87}},
        // Capitals, small letters, and ascenders differ in Forte and Tw Cen MT
        // Condensed (read from Publisher's PDFs against the stand-ins: Lobster
        // 0.89, 0.94, 1.0; Archivo Narrow 0.89, 0.79, 0.90): the scale near their
        // geometric means that matched its pictures best.
        {"Forte", {"Lobster", 0.9, 0}},
        {"Franklin Gothic Book", {"Libre Franklin", 0.909, 0}},
        {"Franklin Gothic Demi", {"Libre Franklin", 0.909, 0}},
        {"Franklin Gothic Demi Cond", {"Libre Franklin", 0.909, 0}},
        {"Franklin Gothic Heavy", {"Libre Franklin", 0.911, 0}},
        {"Franklin Gothic Medium", {"Libre Franklin", 0.909, 0}},
        {"Franklin Gothic Medium Cond", {"Libre Franklin", 0.909, 0}},
        {"Garamond", {"EB Garamond", 0.95, 0.94}},
        {"Gill Sans MT", {"Cabin", 0.933, 0.935}},
        {"Gill Sans Ultra Bold", {"Archivo Black", 1.074, 0}},
        {"Gill Sans Ultra Bold Condensed", {"Anton", 0.844, 0}},
        {"Gloucester MT Extra Condensed", {"EB Garamond", 1.119, 0}},
        {"Haettenschweiler", {"Anton", 0.801, 0}},
        {"Impact", {"Anton", 0.908, 0}},
        {"Lucida Bright", {"Merriweather", 0.956, 0.959}},
        {"Lucida Sans Typewriter", {"Cousine", 1.054, 1.054}},
        {"Modern No. 20", {"Tinos", 0.952, 0}},
        {"OCR A Extended", {"IBM Plex Mono", 0.906, 0}},
        {"Perpetua", {"Crimson Text", 0, 0.895}},
        {"Rockwell", {"Arvo", 0.915, 0.915}},
        {"Rockwell Condensed", {"Roboto Slab", 0, 0.945}},
        {"Rockwell Extra Bold", {"Alfa Slab One", 0.866, 0}},
        // Pacifico's letters stand a quarter above Script MT Bold's (a W 220
        // points tall at 233 pt in Publisher's picture, 165 in the original).
        {"Script MT Bold", {"Pacifico", 0.8, 0}},
        {"Segoe Print", {"Comic Relief", 1.071, 0}},
        {"Segoe UI Black", {"Libre Franklin", 0.961, 0}},
        {"Sylfaen", {"Gelasio", 0.931, 0}},
        {"Tw Cen MT", {"Jost", 0.858, 0.887}},
        {"Tw Cen MT Condensed", {"Archivo Narrow", 0.857, 0.857}},
        {"Tw Cen MT Condensed Extra Bold", {"Oswald", 0.81, 0}},
        {"Wide Latin", {"Alfa Slab One", 0.872, 0}},
    };
    if (haveFamily(family)) return 1;
    const auto h = t.constFind(family);
    if (h == t.constEnd()) return 1;
    static QHash<QString, bool> drawn;   // main thread only, like all layout
    static int drawnGeneration = -1;
    if (drawnGeneration != fontGeneration()) {
        drawn.clear();
        drawnGeneration = fontGeneration();
    }
    auto it = drawn.constFind(family);
    if (it == drawn.constEnd()) {
        QFont f(family);
        f.setFamilies({family});
        it = drawn.insert(family, QFontInfo(f).family().compare(QLatin1String(h->standIn), Qt::CaseInsensitive) == 0);
    }
    if (!*it) return 1;
    const double s = bold && h->bold > 0 ? h->bold : h->regular;
    return s > 0 ? s : 1;
}

// Where the real font has no italic face for the weight a run asks, Publisher
// slants the font's upright face a third of a letter's height: every such run
// in its PDFs (Impact, Tw Cen MT Condensed, Franklin Gothic Medium Cond and
// Demi Cond, Eras ITC) has a text matrix with that shear. Garamond has an
// italic and a bold but no bold italic: its bold is slanted, where the
// stand-in's own bold italic has curled letters (EB Garamond's m and n).
double substituteItalicShear(const QString &family, bool bold)
{
    if (fontReplacement(family).size()) return 0;
    struct Lacks { bool regular, bold; };   // the italic of the family's regular face, of its bold one
    static const QHash<QString, Lacks> t = {
        {"Eras Bold ITC", {true, true}},
        {"Eras Demi ITC", {true, true}},
        {"Eras Light ITC", {true, true}},
        {"Eras Medium ITC", {true, true}},
        {"Franklin Gothic Demi Cond", {true, true}},
        {"Franklin Gothic Medium Cond", {true, true}},
        {"Garamond", {false, true}},
        {"Impact", {true, true}},
        {"Script MT Bold", {true, true}},
        {"Tw Cen MT Condensed", {true, true}},
        {"Tw Cen MT Condensed Extra Bold", {true, true}},
    };
    if (haveFamily(family)) return 0;
    const auto l = t.constFind(family);
    if (l == t.constEnd()) return 0;
    return (bold ? l->bold : l->regular) ? 1.0 / 3 : 0;
}

// Fonts whose names say nothing of the weight their stand-in is drawn at: the
// weight for a run that isn't bold and for one that is (0: the stand-in's own
// bold stays).
struct NamedWeights { int regular, bold; };
static const QHash<QString, NamedWeights> &weightsByName()
{
    static const QHash<QString, NamedWeights> t{
        {"arial rounded mt bold", {700, 0}},
        {"bauhaus 93", {700, 0}},
        {"britannic bold", {700, 0}},
        {"copperplate gothic bold", {700, 0}},
        {"eras bold itc", {700, 0}},
        {"gill sans mt ext condensed bold", {700, 0}},
        {"gloucester mt extra condensed", {800, 800}},
        {"rockwell condensed", {700, 800}},
        {"tw cen mt", {500, 0}},
        {"tw cen mt condensed extra bold", {700, 0}},
    };
    return t;
}

int substituteWeight(const QString &family, bool bold)
{
    if (fontReplacement(family).size()) return 0;
    static QHash<QString, int> cache;
    static int cacheGeneration = -1;
    if (cacheGeneration != fontGeneration()) {
        cache.clear();
        cacheGeneration = fontGeneration();
    }
    const QString key = family + (bold ? QStringLiteral("|1") : QStringLiteral("|0"));
    auto it = cache.constFind(key);
    if (it != cache.constEnd()) return *it;
    int w = 0;
    if (!QFontDatabase::hasFamily(family)) {
        const QString f = family.toLower();
        const auto o = weightsByName().constFind(f);
        // A bold run keeps its stand-in's bold unless the table names another.
        if (bold) w = o != weightsByName().constEnd() ? o->bold : 0;
        else if (o != weightsByName().constEnd()) w = o->regular;
        // Franklin Gothic's weights run heavy: its Medium looks like a SemiBold.
        else if (f.startsWith("franklin gothic") && f.contains("medium")) w = 600;
        else if (f.startsWith("franklin gothic") && f.contains("demi")) w = 700;
        else if (f.startsWith("franklin gothic") && f.contains("heavy")) w = 800;   // Libre Franklin ExtraBold
        else if (f.contains("black") || f.contains("heavy")) w = 900;
        else if (f.contains("extrabold") || f.contains("extra bold") || f.contains("ultra bold")) w = 800;
        else if (f.contains("demi") || f.contains("semibold") || f.contains("semi bold")) w = 600;
        else if (f.contains("medium")) w = 500;
        else if (f.contains("light")) w = 300;
        else if (f.contains("thin")) w = 100;
    }
    cache.insert(key, w);
    return w;
}

bool isSymbolFont(const QString &family)
{
    static const QStringList fonts = {QStringLiteral("Symbol"), QStringLiteral("Wingdings"), QStringLiteral("Wingdings 2"), QStringLiteral("Wingdings 3"),
                                      QStringLiteral("Webdings")};
    return fonts.contains(family, Qt::CaseInsensitive);
}

QString symbolToUnicode(const QString &family, uint code)
{
    if (code >= 0xF000 && code <= 0xF0FF) code -= 0xF000;
    // The pictures most used as bullets and check boxes.
    static const QHash<uint, uint> symbol = {
        {0xB7, 0x2022}, {0xA7, 0x2663}, {0xA8, 0x2666}, {0xA9, 0x2665}, {0xAA, 0x2660}, {0xAE, 0x2192}, {0xDE, 0x21D2},
        {0xB0, 0x00B0}, {0xD7, 0x22C5}, {0xE0, 0x25CA}, {0x2A, 0x2217}, {0xC4, 0x2297}, {0xC5, 0x2295}, {0x6F, 0x03BF}};
    static const QHash<uint, uint> wingdings = {
        {0x6C, 0x25CF}, {0x6E, 0x25A0}, {0x6F, 0x25A1}, {0x71, 0x2751}, {0x72, 0x2752}, {0x75, 0x25C6}, {0x76, 0x2756},
        {0x77, 0x2B25}, {0x9F, 0x2022}, {0xA1, 0x25CB}, {0xA7, 0x25AA}, {0xA8, 0x25FB}, {0xAB, 0x2605}, {0xD8, 0x27A2},
        {0xD7, 0x2B9C}, {0xE8, 0x2794}, {0xF0, 0x21E8}, {0xFB, 0x2718}, {0xFC, 0x2714}, {0xFD, 0x2612}, {0xFE, 0x2611}};
    // The second and third sets: the round and square bullets, triangles,
    // and tags that presentation themes use (as the fonts draw them).
    static const QHash<uint, uint> wingdings2 = {{0x96, 0x2022}, {0x97, 0x25CF}, {0xA0, 0x25AA}, {0xA1, 0x25A0}, {0xA8, 0x25A3}};
    static const QHash<uint, uint> wingdings3 = {{0x75, 0x25B6}, {0x7D, 0x25BA}, {0x84, 0x25B6}, {0xAD, 0x25AA}, {0xB4, 0x2B53}};
    // Webdings' triangles, pointing left, right, up, and down: the pictures that bullets and arrows use most. Other codes are left out
    // until their pictures are confirmed, and a code left out stays as it is.
    static const QHash<uint, uint> webdings = {{0x33, 0x25C2}, {0x34, 0x25B8}, {0x35, 0x25B4}, {0x36, 0x25BE}};
    const QString f = family.toLower();
    const QHash<uint, uint> *map = f == QLatin1String("symbol")        ? &symbol
                                   : f == QLatin1String("wingdings")   ? &wingdings
                                   : f == QLatin1String("wingdings 2") ? &wingdings2
                                   : f == QLatin1String("wingdings 3") ? &wingdings3
                                   : f == QLatin1String("webdings")    ? &webdings
                                                                       : nullptr;
    if (!map || !map->contains(code)) return {};
    return QString(QChar(char16_t(map->value(code))));
}

static QString symbolTextCharacter(const QString &family, uint code)
{
    if (code >= 0xF000 && code <= 0xF0FF) code -= 0xF000;
    const QString f = family.toLower();
    if (f == QLatin1String("symbol") && code >= 0x20 && code <= 0xFF) {
        // The Symbol font's letters and signs, from code 0x20 on, 16 to a row; 0 where it has none.
        static const char16_t symbol[] = {
            0x20, 0x21, 0x2200, 0x23, 0x2203, 0x25, 0x26, 0x220B, 0x28, 0x29, 0x2217, 0x2B, 0x2C, 0x2212, 0x2E, 0x2F,
            0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F,
            0x2245, 0x391, 0x392, 0x3A7, 0x394, 0x395, 0x3A6, 0x393, 0x397, 0x399, 0x3D1, 0x39A, 0x39B, 0x39C, 0x39D, 0x39F,
            0x3A0, 0x398, 0x3A1, 0x3A3, 0x3A4, 0x3A5, 0x3C2, 0x3A9, 0x39E, 0x3A8, 0x396, 0x5B, 0x2234, 0x5D, 0x22A5, 0x5F,
            0x203E, 0x3B1, 0x3B2, 0x3C7, 0x3B4, 0x3B5, 0x3C6, 0x3B3, 0x3B7, 0x3B9, 0x3D5, 0x3BA, 0x3BB, 0x3BC, 0x3BD, 0x3BF,
            0x3C0, 0x3B8, 0x3C1, 0x3C3, 0x3C4, 0x3C5, 0x3D6, 0x3C9, 0x3BE, 0x3C8, 0x3B6, 0x7B, 0x7C, 0x7D, 0x223C, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0x20AC, 0x3D2, 0x2032, 0x2264, 0x2044, 0x221E, 0x192, 0x2663, 0x2666, 0x2665, 0x2660, 0x2194, 0x2190, 0x2191, 0x2192, 0x2193,
            0xB0, 0xB1, 0x2033, 0x2265, 0xD7, 0x221D, 0x2202, 0x2022, 0xF7, 0x2260, 0x2261, 0x2248, 0x2026, 0x23D0, 0x23AF, 0x21B5,
            0x2135, 0x2111, 0x211C, 0x2118, 0x2297, 0x2295, 0x2205, 0x2229, 0x222A, 0x2283, 0x2287, 0x2284, 0x2282, 0x2286, 0x2208, 0x2209,
            0x2220, 0x2207, 0xAE, 0xA9, 0x2122, 0x220F, 0x221A, 0x22C5, 0xAC, 0x2227, 0x2228, 0x21D4, 0x21D0, 0x21D1, 0x21D2, 0x21D3,
            0x25CA, 0x2329, 0xAE, 0xA9, 0x2122, 0x2211, 0x239B, 0x239C, 0x239D, 0x23A1, 0x23A2, 0x23A3, 0x23A7, 0x23A8, 0x23A9, 0x23AA,
            0, 0x232A, 0x222B, 0x2320, 0x23AE, 0x2321, 0x239E, 0x239F, 0x23A0, 0x23A4, 0x23A5, 0x23A6, 0x23AB, 0x23AC, 0x23AD, 0};
        static_assert(sizeof(symbol) / sizeof(symbol[0]) == 0x100 - 0x20, "a place for each code from 0x20 to 0xFF");
        const char16_t u = symbol[code - 0x20];
        if (u) return QString(QChar(u));
    } else if (f == QLatin1String("wingdings")) {
        // The pointing hands, and the barbed arrow that is drawn thin.
        static const QHash<uint, char32_t> hands = {{0x41, 0x270C}, {0x42, 0x1F44C}, {0x43, 0x1F44D}, {0x44, 0x1F44E}, {0x45, 0x261C},
                                                    {0x46, 0x261E}, {0x47, 0x261D}, {0x48, 0x261F}, {0xE0, 0x2192}};
        if (const auto it = hands.constFind(code); it != hands.constEnd()) return QString::fromUcs4(&it.value(), 1);
        // The circled numbers: 0 to 10 outlined, then 0 to 10 in dark circles.
        if (code >= 0x80 && code <= 0x8A) return QString(QChar(char16_t(code == 0x80 ? 0x24EA : 0x2460 + (code - 0x81))));
        if (code == 0x8B) return QString(QChar(char16_t(0x24FF)));
        if (code >= 0x8C && code <= 0x95) return QString(QChar(char16_t(0x2776 + (code - 0x8C))));
    } else if (f == QLatin1String("wingdings 2")) {
        // The numbers 1 to 10 outlined (6A to 73), and in dark circles (75 to 7E): in the font's own order, read from reference pictures of files that count with them
        // (the outlined 1 to 4, and the dark ones).
        if (code >= 0x6A && code <= 0x73) return QString(QChar(char16_t(0x2460 + (code - 0x6A))));
        if (code >= 0x75 && code <= 0x7E) return QString(QChar(char16_t(0x2776 + (code - 0x75))));
    }
    return symbolToUnicode(family, code);
}

// The characters that have a picture of their own as emoji, among those the symbol fonts' pictures come to: a program that draws them as
// emoji draws them in color, where the symbol font had a plain glyph.
static bool hasEmojiPicture(char32_t c)
{
    switch (c) {
    case 0xA9: case 0xAE: case 0x2122: case 0x2194: case 0x2660: case 0x2663: case 0x2665: case 0x2666: case 0x261D: case 0x270C: case 0x2714:
    case 0x2611: case 0x25AA: case 0x25FB: case 0x25B6: case 0x1F44C: case 0x1F44D: case 0x1F44E:
        return true;
    default:
        return false;
    }
}

QString symbolTextToUnicode(const QString &family, uint code)
{
    QString out = symbolTextCharacter(family, code);
    // Where a character has an emoji picture, text presentation (U+FE0E) asks for the plain glyph.
    if (!out.isEmpty() && hasEmojiPicture(out.toUcs4().first())) out += QChar(0xFE0E);
    return out;
}

uint unicodeToSymbol(QChar c, QString *family)
{
    for (const QString &f : {QStringLiteral("Symbol"), QStringLiteral("Wingdings")})
        for (uint code = 0x20; code <= 0xFF; ++code)
            if (symbolToUnicode(f, code) == QString(c)) {
                if (family) *family = f;
                return 0xF000 + code;
            }
    return 0;
}

bool symbolBullet(const QString &family, uint code, SymbolBullet *out)
{
    if (code >= 0xF000 && code <= 0xF0FF) code -= 0xF000;
    const QString f = family.toLower();
    if (f == QLatin1String("symbol")) {
        if (code == 0xB7) *out = {QString(), 0.458, QRectF(0.052, 0.103, 0.355, 0.355)};                     // the round bullet
        else if (code == 0x2A) *out = {QStringLiteral("*"), 0.5, QRectF(0.070, 0.129, 0.360, 0.405)};        // an asterisk
        else if (code == 0x3E) *out = {QStringLiteral(">"), 0, QRectF(0.090, 0.030, 0.410, 0.440)};          // a greater-than sign
        else return false;
        return true;
    }
    if (f == QLatin1String("wingdings")) {
        if (code == 0xE8) *out = {QString(QChar(0x2794)), 1.067, QRectF(0.085, 0, 0.899, 0.723)};            // a heavy arrow
        else if (code == 0xD8) *out = {QString(QChar(0x27A2)), 0.795, QRectF(0.084, 0, 0.627, 0.724)};      // an arrowhead
        else return false;
        return true;
    }
    return false;
}

// The table's stand-in for a family, whatever the case of its name, or empty. Asked each time: the default family's stand-in (core/appinfo.h) is set after the table
// is built, and the app that sets it draws Helvetica in that stand-in.
static bool inTable(const QString &family)
{
    static const QHash<QString, QString> lower = [] {
        QHash<QString, QString> t;
        for (auto it = table().cbegin(); it != table().cend(); ++it) t.insert(it.key().toLower(), it.key());
        return t;
    }();
    return table().contains(family) || lower.contains(family.toLower());
}

static QString tableStandIn(const QString &family)
{
    static const QHash<QString, QString> lower = [] {
        QHash<QString, QString> t;
        for (auto it = table().cbegin(); it != table().cend(); ++it) t.insert(it.key().toLower(), it.value());
        return t;
    }();
    if (!appInfo().unknownFontStandIn.isEmpty() && family.compare(QLatin1String("Helvetica"), Qt::CaseInsensitive) == 0) return appInfo().unknownFontStandIn;
    const auto exact = table().constFind(family);
    return exact != table().constEnd() ? exact.value() : lower.value(family.toLower());
}

QString substituteFor(const QString &family)
{
    if (fontReplacement(family).size()) return {};   // (a font the person chose a stand-in for is treated as installed: the stand-in is drawn as it is)
    if (haveFamily(family)) return {};
    return standInOnThisPlatform(tableStandIn(family));
}

void standInForUnknownFamily(const QString &family)
{
    const QString wanted = appInfo().unknownFontStandIn;
    if (wanted.isEmpty() || family.trimmed().isEmpty()) return;
    static QSet<QString> done;   // (layout thread only, like haveFamily; forgotten when fonts come or go, so that a family is looked at again)
    static int seenGeneration = -1;
    if (seenGeneration != fontGeneration()) {
        done.clear();
        seenGeneration = fontGeneration();
    }
    const QString key = family.toLower();
    if (done.contains(key)) return;
    done.insert(key);
    if (inTable(family) || fontReplacement(family).size() || isSymbolFont(family) || haveFamily(family)) return;
    for (const bool bold : {false, true})
        for (const bool italic : {false, true})
            if (originalLetterWidths(family, bold, italic)) return;
    const QString standIn = standInOnThisPlatform(wanted);
    if (!haveFamily(standIn)) return;
    QFont::insertSubstitutions(family, QStringList{standIn});
}

int stretchToAsk(int percent, bool appliedTwice)
{
    if (!appliedTwice) return percent;
    // The whole number s whose square, (s/100)^2, is nearest percent/100.
    const int want = 100 * std::max(percent, 1);
    int s = std::clamp(int(std::lround(std::sqrt(double(want)))), 1, 4000);
    for (const int c : {s - 1, s + 1})
        if (c >= 1 && c <= 4000 && std::abs(c * c - want) < std::abs(s * s - want)) s = c;
    return s;
}

QString standInOnThisPlatform(const QString &standIn)
{
    if (haveFamily(standIn)) return standIn;
    for (QString base = standIn; base.contains(QLatin1Char(' '));) {
        base.truncate(base.lastIndexOf(QLatin1Char(' ')));
        if (haveFamily(base)) return base;
    }
    return standIn;
}

QString substituteStyleName(const QString &family, bool bold, bool italic)
{
    if (fontReplacement(family).size()) return {};
    if (haveFamily(family)) return {};
    const QString standIn = tableStandIn(family), here = standInOnThisPlatform(standIn);
    if (here.size() < standIn.size()) return standIn.mid(here.size()).trimmed();
    // A face of the stand-in's family drawn by weight (Jost Medium, Roboto
    // Slab ExtraBold) is named too, where the family lists it. An italic run
    // isn't: that name is the upright face.
    if (italic || !weightsByName().contains(family.toLower())) return {};
    static QHash<QString, QString> named;   // main thread only, like all layout
    static int namedGeneration = -1;
    if (namedGeneration != fontGeneration()) {
        named.clear();
        namedGeneration = fontGeneration();
    }
    const QString key = family + (bold ? QStringLiteral("|1") : QStringLiteral("|0"));
    auto it = named.constFind(key);
    if (it == named.constEnd()) {
        const int w = substituteWeight(family, bold);
        const QString style = w == 500 ? QStringLiteral("Medium") : w == 800 ? QStringLiteral("ExtraBold") : QString();
        it = named.insert(key, !style.isEmpty() && QFontDatabase::styles(here).contains(style, Qt::CaseInsensitive) ? style : QString());
    }
    return *it;
}

QByteArray fontWithItalicFlags(const QByteArray &font)
{
    const auto u16 = [&](qsizetype at) { return at >= 0 && at + 2 <= font.size() ? quint16(uchar(font[at]) << 8 | uchar(font[at + 1])) : quint16(0); };
    const auto u32 = [&](qsizetype at) { return quint32(u16(at)) << 16 | u16(at + 2); };
    // A TrueType or OpenType file: version, then a directory of 16-byte table records from byte 12.
    if (const quint32 version = u32(0); version != 0x00010000 && version != 0x74727565 && version != 0x4F54544F) return {};
    qsizetype os2 = -1, head = -1, post = -1;
    for (qsizetype i = 0, n = u16(4); i < n && 12 + 16 * (i + 1) <= font.size(); ++i) {
        const qsizetype record = 12 + 16 * i;
        const QByteArray tag = font.mid(record, 4);
        if (tag == "OS/2") os2 = record;
        else if (tag == "head") head = record;
        else if (tag == "post") post = record;
    }
    if (os2 < 0 || head < 0 || post < 0) return {};
    // A table is inside the file, all of the length its record claims (the checksums are summed over it), and holds the bytes read from it.
    const auto inside = [&](qsizetype record, qsizetype size) { return u32(record + 12) >= size && qsizetype(u32(record + 8)) + qsizetype(u32(record + 12)) <= font.size(); };
    if (!inside(os2, 64) || !inside(head, 54) || !inside(post, 8)) return {};
    const qsizetype os2At = u32(os2 + 8), headAt = u32(head + 8), postAt = u32(post + 8);
    // Flagged italic already, or its letters are upright (the post table's italic angle).
    const quint16 selection = u16(os2At + 62);
    if ((selection & 1) || u32(postAt + 4) == 0) return {};
    QByteArray out(font.constData(), font.size());
    const auto set16 = [&](qsizetype at, quint16 v) { out[at] = char(v >> 8); out[at + 1] = char(v & 0xFF); };
    const auto set32 = [&](qsizetype at, quint32 v) { set16(at, quint16(v >> 16)); set16(at + 2, quint16(v & 0xFFFF)); };
    // The sum of a table's 32-bit words, padded with zeros.
    const auto sum = [&](qsizetype at, qsizetype length) {
        const uchar *bytes = reinterpret_cast<const uchar *>(out.constData()) + at;
        quint32 total = 0;
        qsizetype i = 0;
        for (; i + 4 <= length; i += 4) total += quint32(bytes[i]) << 24 | quint32(bytes[i + 1]) << 16 | quint32(bytes[i + 2]) << 8 | bytes[i + 3];
        if (i < length) {
            quint32 word = 0;
            for (qsizetype k = 0; k < 4; ++k) word = word << 8 | (i + k < length ? bytes[i + k] : 0);
            total += word;
        }
        return total;
    };
    set16(os2At + 62, quint16((selection | 1) & ~64));   // italic, not regular
    set16(headAt + 44, quint16(u16(headAt + 44) | 2));   // macStyle: italic
    set32(headAt + 8, 0);
    set32(os2 + 4, sum(os2At, u32(os2 + 12)));
    set32(head + 4, sum(headAt, u32(head + 12)));
    set32(headAt + 8, 0xB1B0AFBAu - sum(0, out.size()));
    return out;
}

QStringList standInKeysForTest() { return table().keys(); }

QStringList standInFamiliesForTest()
{
    QStringList out = table().values();
    out.removeDuplicates();
    out.sort();
    return out;
}

// The names in the table that this computer has no font for. The font database is asked on this (the main) thread only: it takes about 0.2 ms for
// each name, and a database filled and searched by several threads at once is not something to rely on.
QStringList missingSubstituteKeys()
{
    QStringList out;
    for (const QString &key : table().keys())
        if (!askDatabase(key)) out << key;
    return out;
}

static void substitute(const QStringList &keys)
{
    for (const QString &key : keys) {
        const QString standIn = tableStandIn(key);
        QStringList subs{standInOnThisPlatform(standIn)};
        // Sensible generic fallbacks after the named substitute.
        subs << (standIn.contains("Mono") || standIn == "Cousine" ? QStringLiteral("Cousine") : QStringLiteral("Arimo"));
        QFont::insertSubstitutions(key, subs);
    }
}

void installFontSubstitutions() { substitute(missingSubstituteKeys()); }

static std::mutex &replacementLock()
{
    static std::mutex m;
    return m;
}

static QHash<QString, QString> &replacements()
{
    static QHash<QString, QString> r;   // (lowercase family -> the font drawn instead)
    return r;
}

QString fontReplacement(const QString &family)
{
    std::lock_guard<std::mutex> hold(replacementLock());
    return replacements().value(family.toLower());
}

// The substitutes a family had before any choice (the stand-in of the table), to put back; the lock is held.
static QHash<QString, QStringList> &substitutesBefore()
{
    static QHash<QString, QStringList> before;
    return before;
}

static void applyReplacement(const QString &family, const QString &replacement)
{
    const QString key = family.toLower();
    if (!substitutesBefore().contains(key)) substitutesBefore().insert(key, QFont::substitutes(family));
    QFont::removeSubstitutions(family);
    QStringList list = substitutesBefore().value(key);
    if (replacement.isEmpty()) {
        replacements().remove(key);
    } else {
        replacements().insert(key, replacement);
        list.removeAll(replacement);
        list.prepend(replacement);
    }
    if (!list.isEmpty()) QFont::insertSubstitutions(family, list);
}

void setFontReplacement(const QString &family, const QString &replacement)
{
    {
        std::lock_guard<std::mutex> hold(replacementLock());
        applyReplacement(family, replacement);
    }
    fontsChanged();
}

void setFontReplacements(const QList<QPair<QString, QString>> &choices)
{
    if (choices.isEmpty()) return;
    {
        std::lock_guard<std::mutex> hold(replacementLock());
        for (const auto &c : choices) applyReplacement(c.first, c.second);
    }
    fontsChanged();   // (once: the text engine drops what it remembers of the families a single time)
}

QString sameWidthStandIn(const QString &family)
{
    // The fonts that were drawn to the widths of the ones they stand in for (the first rows of table()): the Croscore fonts, Carlito, Caladea, Gelasio, Selawik,
    // Comic Relief, and Liberation Sans Narrow. Not Calibri Light (Carlito has no light weight) and not the look-alikes of the other rows.
    static const QSet<QString> made{
        QStringLiteral("Arial"), QStringLiteral("Helvetica"), QStringLiteral("Liberation Sans"), QStringLiteral("Times New Roman"), QStringLiteral("Times"),
        QStringLiteral("Liberation Serif"), QStringLiteral("Courier New"), QStringLiteral("Courier"), QStringLiteral("Liberation Mono"), QStringLiteral("Calibri"),
        QStringLiteral("Cambria"), QStringLiteral("Georgia"), QStringLiteral("Segoe UI"), QStringLiteral("Segoe UI Light"), QStringLiteral("Segoe UI Semilight"),
        QStringLiteral("Segoe UI Semibold"), QStringLiteral("Comic Sans MS"), QStringLiteral("Arial Narrow")};
    if (!made.contains(family) || fontReplacement(family).size()) return {};   // (a font the person chose something else for is drawn as that)
    const QString standIn = tableStandIn(family);
    return haveFamily(standIn) ? standIn : QString();
}

QString measuringFamily(const QString &family)
{
    // The family a text is measured in where the answer must be the same on every machine: the family when it is installed (or bundled), else the stand-in of the table above (or
    // the stand-in less its last words: "Selawik Light" without that weight), else Arimo, which has the standard widths of the sans-serif fonts the sheets of the world use.
    const QString fallback = QStringLiteral("Arimo");
    if (const QString chosen = fontReplacement(family); !chosen.isEmpty() && familyInstalled(chosen)) return chosen;
    if (!family.isEmpty() && familyInstalled(family)) return family;
    static const QHash<QString, QString> lower = [] {
        QHash<QString, QString> t;
        for (auto it = table().cbegin(); it != table().cend(); ++it) t.insert(it.key().toLower(), it.value());
        return t;
    }();
    for (QString standIn = lower.value(family.toLower()); !standIn.isEmpty();) {
        if (familyInstalled(standIn)) return standIn;
        if (!standIn.contains(QLatin1Char(' '))) break;
        standIn.truncate(standIn.lastIndexOf(QLatin1Char(' ')));
    }
    return fallback;
}

QString automaticStandIn(const QString &family)
{
    if (const QString standIn = standInOnThisPlatform(tableStandIn(family)); !standIn.isEmpty()) return standIn;
    std::lock_guard<std::mutex> hold(replacementLock());
    const QString key = family.toLower();
    const bool replaced = replacements().contains(key);
    if (replaced) {
        const QStringList before = substitutesBefore().value(key);
        if (!before.isEmpty()) return before.first();
        QFont::removeSubstitutions(family);   // (looked at without the choice, and put back)
    }
    const QString found = QFontInfo(QFont(family)).family();
    if (replaced) QFont::insertSubstitutions(family, QStringList{replacements().value(key)});
    return found;
}

} // namespace jp

namespace jp {

void initCore()
{
    static bool done = false;
    if (done) return;
    done = true;
    g_fontThread = QThread::currentThread();
    captureSystemLocale();   // (the main thread asks the system once; workers use the copy)
    QImageReader::setAllocationLimit(2048);   // megabytes; print covers carry 600 dpi photos
    startupMark("initCore: begin");
    loadBundledFonts();
    startupMark("initCore: bundled fonts loaded");
    installFontSubstitutions();
    refreshInstalledFamilies();
    if (qGuiApp) QObject::connect(qGuiApp, &QGuiApplication::fontDatabaseChanged, qGuiApp, [] { refreshInstalledFamilies(); });
}

bool familyMayBeBundled(const QString &family)
{
    const QString name = family.toLower().remove(QLatin1Char(' '));
    if (name.isEmpty()) return true;
    for (const QString &d : bundledFontDirs()) {
        const QDir dir(d);
        if (!dir.exists()) continue;
        for (const QString &f : dir.entryList({"*.ttf", "*.otf"}, QDir::Files))
            if (f.toLower().remove(QLatin1Char(' ')).startsWith(name)) return true;
    }
    return false;
}

const QHash<char16_t, double> *originalLetterWidths(const QString &family, bool bold, bool italic)
{
    // As for the kerning: the lines are told apart at first, and the widths of a face are read the first time it is asked for.
    struct Lazy {
        QVector<char16_t> chars;
        QHash<QString, QByteArray> widths;                        // "family|style" -> the text of its widths
        std::map<QString, QHash<char16_t, double>> read;           // (nodes stay where they are, so a pointer given out stays good)
        std::mutex lock;
    };
    static Lazy &table = *[] {
        auto *t = new Lazy;
        if (!QFile::exists(QStringLiteral(":/fontwidths.txt"))) initCoreResources();
        QFile f(QStringLiteral(":/fontwidths.txt"));
        if (!f.open(QIODevice::ReadOnly)) return t;
        const FontWidthText text = parseFontWidthText(f.readAll());
        t->chars = text.chars;
        t->widths = text.widths;
        return t;
    }();
    const QString fam = family.toLower() + QLatin1Char('|');
    const int style = (bold ? 1 : 0) + (italic ? 2 : 0);
    const std::lock_guard<std::mutex> guard(table.lock);
    for (int s : {style, style & 1, style & 2, 0}) {
        const QString key = fam + QString::number(s);
        const auto raw = table.widths.constFind(key);
        if (raw == table.widths.constEnd()) continue;
        auto it = table.read.find(key);
        if (it == table.read.end()) {
            QHash<char16_t, double> widths;
            const QList<QByteArray> ws = raw->split(',');
            for (int i = 0; i < std::min(ws.size(), qsizetype(table.chars.size())); ++i)
                if (const int w = ws[i].toInt(); w >= 0) widths.insert(table.chars[i], w / 2048.0);
            it = table.read.emplace(key, std::move(widths)).first;
        }
        return &it->second;
    }
    return nullptr;
}


const SymbolPictures *symbolPicturesOf(const QString &family)
{
    // (Made once for the five families, whenever it is first asked for: from any thread.)
    static const QHash<QString, SymbolPictures> tables = [] {
        // The pictures only the word processor knows, beside the shared ones: Wingdings' arrows left, up, and down (E7, E9, EA), and the solid block that
        // banners are made of in Webdings (67). The shared mapping is a publication's, a presentation's, and a metafile's, and stays as it was.
        static const struct { const char *family; uint code; char16_t picture; } more[] = {
            {"wingdings", 0xE7, 0x2B05}, {"wingdings", 0xE9, 0x2B06}, {"wingdings", 0xEA, 0x2B07}, {"webdings", 0x67, 0x2588}};
        QHash<QString, SymbolPictures> t;
        for (const QString &name : {QStringLiteral("Symbol"), QStringLiteral("Wingdings"), QStringLiteral("Wingdings 2"), QStringLiteral("Wingdings 3"), QStringLiteral("Webdings")}) {
            SymbolPictures p;
            for (uint code = 0x20; code <= 0xFF; ++code) {
                const QString shown = symbolTextToUnicode(name, code);
                p.picture[code - 0x20] = shown.size() == 1 || (shown.size() == 2 && shown[1] == QChar(0xFE0E)) ? shown[0] : QChar();
            }
            for (const auto &m : more)
                if (name.compare(QLatin1String(m.family), Qt::CaseInsensitive) == 0) p.picture[m.code - 0x20] = QChar(m.picture);
            t.insert(name.toLower(), p);
        }
        return t;
    }();
    const auto it = tables.constFind(family.toLower());
    return it == tables.constEnd() ? nullptr : &*it;
}

QChar symbolPictureOf(const QString &family, uint code)
{
    const SymbolPictures *t = symbolPicturesOf(family);
    return t ? t->of(code) : QChar();
}

const QHash<char16_t, double> *symbolFontLetterWidths(const QString &family)
{
    static QHash<QString, QHash<char16_t, double>> cache;   // main thread only, like all layout
    const QString key = family.toLower();
    if (const auto it = cache.constFind(key); it != cache.constEnd()) return it->isEmpty() ? nullptr : &*it;
    QHash<char16_t, double> widths;
    const SymbolPictures *pictures = symbolPicturesOf(family);
    if (const QHash<char16_t, double> *byCode = originalLetterWidths(family, false, false); byCode && pictures)
        for (uint code = 0x20; code <= 0xFF; ++code) {
            const auto w = byCode->constFind(char16_t(code));
            if (w == byCode->constEnd()) continue;
            const QChar picture = pictures->of(code);
            if (!picture.isNull() && picture.unicode() != code) {
                widths.insert(picture.unicode(), *w);
            } else {
                widths.insert(char16_t(code), *w);
                widths.insert(char16_t(0xF000 + code), *w);
            }
        }
    const auto it = cache.insert(key, widths);
    return it->isEmpty() ? nullptr : &*it;
}

const QHash<quint32, double> *originalKerning(const QString &family, bool bold, bool italic)
{
    // The table is big (about 1.8 MB) and a start needs the pairs of a few faces: the lines are only told apart at first, and the pairs of a face are read the first time it is asked for.
    struct Lazy {
        QHash<QString, QByteArray> pairs;                        // "family|style" -> the text of its pairs
        std::map<QString, QHash<quint32, double>> read;           // (nodes stay where they are, so a pointer given out stays good)
        std::mutex lock;
    };
    static Lazy &table = *[] {
        auto *t = new Lazy;
        if (!QFile::exists(QStringLiteral(":/fontkerning.txt"))) initCoreResources();
        QFile f(QStringLiteral(":/fontkerning.txt"));
        if (!f.open(QIODevice::ReadOnly)) return t;
        t->pairs = parseFontKerningText(f.readAll());
        return t;
    }();
    const QString fam = family.toLower() + QLatin1Char('|');
    const int style = (bold ? 1 : 0) + (italic ? 2 : 0);
    const std::lock_guard<std::mutex> guard(table.lock);
    for (int s : {style, style & 1, style & 2, 0}) {
        const QString key = fam + QString::number(s);
        const auto raw = table.pairs.constFind(key);
        if (raw == table.pairs.constEnd()) continue;
        auto it = table.read.find(key);
        if (it == table.read.end()) {
            QHash<quint32, double> pairs;
            for (const QByteArray &e : raw->split(',')) {
                const QList<QByteArray> v = e.split(':');
                if (v.size() == 3) pairs.insert(v[0].toUInt() << 16 | v[1].toUInt(), v[2].toInt() / 2048.0);
            }
            it = table.read.emplace(key, std::move(pairs)).first;
        }
        return &it->second;
    }
    return nullptr;
}

bool originalBoldAlwaysByHand(const QString &family)
{
    const QString f = family.toLower();
    return f == QLatin1String("arial black") || f == QLatin1String("rockwell extra bold");
}

bool originalBoldByHand(const QString &family, bool boldSet)
{
    const QString f = family.toLower();
    // These two are stroked whether or not bold is set (in all 85 runs of
    // them in Publisher's PDFs); a "Bold" font is already bold, and Lucida's
    // bold is its Demibold face.
    if (originalBoldAlwaysByHand(family)) return true;
    if (!boldSet || f == QLatin1String("script mt bold") || f.startsWith(QLatin1String("lucida"))) return false;
    // From the faces fontwidths.txt measures: a family listed with no bold
    // (or bold italic) one has none.
    static const QHash<QString, bool> faces = [] {
        QHash<QString, bool> t;
        if (!QFile::exists(QStringLiteral(":/fontwidths.txt"))) initCoreResources();
        QFile file(QStringLiteral(":/fontwidths.txt"));
        if (!file.open(QIODevice::ReadOnly)) return t;
        t = parseFontFaceStyles(file.readAll());
        return t;
    }();
    const auto it = faces.constFind(f);
    return it != faces.constEnd() && !*it;
}

} // namespace jp
