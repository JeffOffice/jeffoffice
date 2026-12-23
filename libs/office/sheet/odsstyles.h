#pragma once
// The styles of an OpenDocument spreadsheet, as the reader collects them from the XML (ods.cpp) and turns them into the model's: a cell style (with the named styles it follows) into a
// cell format with its font, fill, border, and alignment; a data style (number, percentage, currency, date, time, text) into a number format code; a column's or row's style into a
// size. Nothing here reads XML. An attribute is kept under a key made of the kind of properties it came from and its qualified name in the standard's own prefixes
// ("cell:fo:border-left", "text:fo:font-weight", "para:fo:text-align", "col:style:column-width", "row:style:row-height", "table:table:display"), whatever prefix the file chose.

#include "sheet/sheetreader.h"
#include "sheet/styles.h"

#include <QHash>
#include <QString>
#include <QVector>

#include <memory>

namespace jp::office::sheet::ods {

// A length ("2.5cm", "10pt", "0.5in", "12px", "1pc", "3mm") in points; false if it is none.
bool lengthPoints(const QString &text, double *points);
// "#rrggbb" as 0xRRGGBB; false for anything else (and for "transparent").
bool colorOf(const QString &text, quint32 *rgb);
// The short prefix the standard gives a namespace ("fo", "style", "svg", "number", "table", "text", "office", "draw", "config", "calcext"...); the local name alone for another.
QString canonicalName(const QString &namespaceUri, const QString &localName);

using Props = QHash<QString, QString>;

// The name a style has in the file ("style:name") for the name a person sees ("style:display-name"): each character a name cannot hold (and every underscore) is written as its code in
// hexadecimal between underscores ("Cell_1" is "Cell_5f_1", "Big total" is "Big_20_total"). The other program names a style in its conditional formats by the display name, in its
// maps by the stored one.
QString encodeStyleName(const QString &display);
// The name a person sees for a stored name: each "_5f_" form read back as its character.
QString decodeStyleName(const QString &stored);

struct StyleDef {
    QString family;       // "table-cell", "table-column", "table-row", "table", "text", "paragraph"
    QString name;
    QString displayName;  // style:display-name, when the style has one
    QString parent;
    QString dataStyle;    // a cell style's number format
    Props props;
};

// One thing a data style shows, in order.
struct DataPart {
    enum Kind : quint8 { Number, Scientific, Fraction, Text, CurrencySymbol, FillCharacter, Day, Month, Year, Era, DayOfWeek, WeekOfYear, Quarter, Hours, Minutes, Seconds, AmPm, TextContent, Boolean } kind = Text;
    QString text;                 // for Text, CurrencySymbol, and FillCharacter
    QChar blankWidth;             // Text: the first space of the text is as wide as this character (it stands for "_c")
    int decimals = 0;             // Number, Scientific; the digits of seconds
    int minDecimals = -1;         // Number: the decimals that are always shown (else all of `decimals`)
    int minInteger = 1;           // Number, Scientific, Fraction
    int minExponent = 1;          // Scientific
    int minNumerator = 1, minDenominator = 1, denominatorValue = 0;   // Fraction
    bool hasDecimals = true;      // Number: the decimal places are given (else the digits that are needed are shown)
    int maxBlank = 0;             // Number: how many of the leftmost integer digits show a space when they are zero
    bool forcedExponentSign = true;   // Scientific: the exponent always has its sign
    bool grouping = false;        // Number
    int displayFactor = 1;        // Number: shown divided by this
    bool longStyle = false;       // Day, Month, Year, DayOfWeek, Hours, Minutes, Seconds: two digits, or the full name
    bool textual = false;         // Month: the name
    struct Embedded {
        int position = 0;
        QString text;
    };
    QVector<Embedded> embedded;   // Number: text among the digits
};

struct DataStyle {
    QString name;
    QString kind;                 // "number", "percentage", "currency", "date", "time", "boolean", "text"
    QVector<DataPart> parts;
    quint32 color = 0xFFFFFFFF;   // the text color the style asks for (0xRRGGBB), else none
    bool truncateOnOverflow = true;   // a time style: false shows the hours (and minutes) as elapsed, past 24 and 60
    struct Map {
        QString condition;        // "value()>=0"
        QString applyStyle;
    };
    QVector<Map> maps;
    QString language, country;    // number:language and number:country of a date or time style ("de", "DE"), else empty
    QString writtenCode;          // jo:code, the code a JeffOffice writer had (kept when it reads the same as the style does)
};

class StyleStore {
public:
    void addFont(const QString &name, const QString &family) { m_fonts.insert(name, family); }
    void setDefault(const QString &family, const Props &props) { m_defaults.insert(family, props); }
    // A later definition of a name replaces an earlier (the automatic styles of content.xml come after the common styles of styles.xml).
    void addStyle(const StyleDef &def)
    {
        m_styles.insert(def.family + QLatin1Char('\n') + def.name, def);
        if (!def.displayName.isEmpty() && def.displayName != def.name) m_display.insert(def.family + QLatin1Char('\n') + def.displayName, def.name);
    }
    void addDataStyle(const DataStyle &style) { m_data.insert(style.name, style); }
    qint64 styleCount() const { return m_styles.size(); }

    // All the properties a style has, its parents' under its own (a parent that is not there, or a chain that loops or is longer than 32, ends it). For the family "table-cell" the
    // document's default is under all of them. An empty name is the default alone.
    Props resolve(const QString &family, const QString &name) const;
    bool hasStyle(const QString &family, const QString &name) const { return m_styles.contains(family + QLatin1Char('\n') + name); }
    // The stored name of the style a reference means (empty for none): the name itself, the style whose display name it is, or the name written (or read) the escaped way.
    QString styleNamed(const QString &family, const QString &reference) const;
    // The data style of a cell style (its own or a parent's), by name; empty for none.
    QString dataStyleOf(const QString &family, const QString &name) const;
    // The kind of a data style by name ("number", "percentage", "currency", "date", "time", "boolean", "text"); empty for one that is not there.
    QString dataStyleKind(const QString &name) const { return m_data.value(name).kind; }
    // The number format code a data style stands for ("General" for one that is not there).
    QString dataStyleCode(const QString &name) const;

    // The language the default cell style gives text ("fr-FR"); empty when it names none, names US English (the program's own), or marks text as not checked.
    QString defaultLanguage() const;

    // The font of a text's properties (cell or span).
    FontSpec fontOf(const Props &props) const;
    // The border of a cell style's properties (each side, and the diagonal).
    BorderSpec borderOf(const Props &props) const;

    // Makes the model's cell formats: the first is the document's default look, then one for each cell style in the document (the same look is one format). `xfOf` is told the format
    // of each style by name ("" for the default). False, with a message, if there are more formats than the limit.
    bool buildCellFormats(const Limits &limits, Styles *styles, QHash<QString, quint32> *xfOf, QString *error) const;

private:
    QString dataStyleCodeDepth(const QString &name, int depth) const;
    QHash<QString, QString> m_fonts;
    QHash<QString, Props> m_defaults;
    QHash<QString, StyleDef> m_styles;
    QHash<QString, QString> m_display;   // the stored name of a style by its family and display name
    QHash<QString, DataStyle> m_data;
    mutable QHash<QString, QString> m_codes;
};

} // namespace jp::office::sheet::ods
