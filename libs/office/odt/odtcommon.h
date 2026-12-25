#pragma once
// What the OpenDocument reader and writer share: the names of the standard's namespaces, an element and attribute lookup by the standard's own prefixes (whatever prefix a file
// chose), and the conversions of lengths, colors, and names. Internal to libs/office/odt.

#include "office/customprop.h"
#include "office/packageprops.h"
#include "wml/xmltree.h"

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QString>

namespace jp::office::odt {

// The namespaces of an OpenDocument file, by the prefix the standard gives each.
extern const char *const kNsOffice, *const kNsStyle, *const kNsText, *const kNsTable, *const kNsDraw, *const kNsFo, *const kNsSvg, *const kNsXlink, *const kNsDc, *const kNsMeta,
    *const kNsNumber, *const kNsManifest, *const kNsLoext, *const kNsChart, *const kNsOf, *const kNsConfig;

// An XML tree looked at with OpenDocument's names: "text:p" is the element p of the text namespace, in the file's own prefix or none.
class Odf {
public:
    explicit Odf(const wml::XmlTree &tree);
    const wml::XmlTree &tree() const { return m_tree; }
    bool is(int n, const char *qname) const;
    bool has(int n, const char *qname) const;
    QString at(int n, const char *qname) const;
    int child(int n, const char *qname) const;
    // The standard's own "prefix:local" of an element or attribute.
    QString canonical(int ns, const QByteArray &local) const;
    QString nameOf(int n) const;   // of an element
private:
    int split(const char *qname, const char **local) const;   // the namespace number (-1 if the tree has none like it), and the local name
    const wml::XmlTree &m_tree;
    int m_ids[16] = {};   // the tree's namespace number of each of the standard's prefixes (in the order of the table in the .cpp)
    QHash<int, QByteArray> m_prefixes;
};

// A length ("2.5cm", "10pt", "0.5in") in points, twips, EMU; false (and 0) if it is none.
bool lengthToPoints(const QString &text, double *points);
qint64 lengthToTwips(const QString &text, bool *ok = nullptr);
qint64 lengthToEmu(const QString &text, bool *ok = nullptr);
// "#rrggbb" as "RRGGBB"; empty for anything else (and for "transparent").
QString colorHex(const QString &text);
// A length in inches written for the standard, from twips or EMU.
QString inchesFromTwips(double twips);
// A percentage "120%" as a number; false if it is none.
bool percentOf(const QString &text, double *value);

// The name an OpenDocument file gives a style (spaces written _20_) as the person sees it.
QString decodeStyleName(const QString &name);
// A name fit for an OpenDocument style: letters, digits, and _ . - only.
QString encodeStyleName(const QString &display);

// The most a length may be, in points (a file's 1e300pt would overflow what it is turned into).
constexpr double kMaxLengthPoints = 1e5;
// The most lines and letters of a drop cap (the limits of Insert > Drop Cap; real files use two to five lines and one to three letters).
constexpr int kMostDropCapLines = 10, kMostDropCapLetters = 10;
// A drop cap's length is a number of characters as a person sees them (ODF 1.3 part 3, 19.496 style:length), so a letter with its accents, a pair outside the basic plane,
// and a joined sequence count once, on both sides. The offset (in UTF-16 units) after the first `count` of them in `text`, or after the letters and digits when `word` is set (at most `count`); text.size() when it has fewer.
int dropCapEnd(const QString &text, int count, bool word = false);
// How many characters `letters` has.
int dropCapCharacters(const QString &letters);
double clampPoints(double points);
// A number out of a file's text made fit to be an integer (no overflow, nothing not finite).
qint64 clampedInt(double v);
// Text without the characters XML 1.0 has no place for (controls, U+FFFE and U+FFFF, a half of a surrogate pair).
QString xmlSafeText(const QString &text);
// Whether a code is one a symbol can have (one the writer writes and the reader takes): a 16-bit code, not a control (U+F000 to U+F0FF count as U+0000 to U+00FF), not half of a surrogate pair, not a noncharacter.
bool symbolCodeFits(uint code);
// Six hex digits in capitals, or empty.
QString hexColorOrEmpty(const QString &text);
// A name as an argument of a field's code: in quotes, with the quote and the backslash escaped, so it can't add a switch.
QString quoteFieldArgument(const QString &name);

// The content type of a picture file by its extension ("png", "jpg", ...), null if it is none of those a document holds; and the extension (the format's name) picture bytes show by their first bytes, empty if
// they are none of these.
const char *contentTypeOf(const QString &ext);
QString sniffExtension(const QByteArray &bytes);

// Text or an attribute value written into XML: what XML has no place for is left out, and & < > (and the quotes of an attribute) are escaped. For both directions.
QByteArray esc(const QString &text, bool attribute = true);

// The person's own properties of a document (meta:user-defined): the most kept (real files hold a handful), and the longest name and value kept. Both directions use them, so that what is written is read back whole.
constexpr int kMostCustomProperties = 1000;
constexpr int kLongestPropertyName = 255;
constexpr int kLongestPropertyValue = 32768;
// The most a meta.xml may hold, read at all: real ones are a few thousand bytes (a few hundred kilobytes with a thousand properties of ordinary length), so this is about 10 times more than
// those need. A larger one is not read, and its properties are left out.
constexpr qint64 kMaxMetaBytes = qint64(4) << 20;
// The most the start tag of a flat document's root may be, when the properties are taken from it (it declares the prefixes they use): real ones, with all their namespaces, are a few
// thousand bytes, so this is about 10 times more. A longer one means the properties are left out.
constexpr qint64 kMaxRootTagBytes = qint64(64) << 10;

// A date or date and time as the standard writes them (xsd:date, or xsd:dateTime with or without a zone): in UTC, a time with no zone taken as UTC, so that no time zone or daylight saving rule of this computer changes it. Invalid for what is neither.
QDateTime odfDateTime(const QString &text);

// A meta:user-defined element as a custom property (an empty name when it is not kept: no name, a name or value too long, or a name the program keeps for itself).
CustomProperty userDefinedProperty(const Odf &o, int node);
// The meta:user-defined elements for custom properties: a name, a kind of value the format has (text, number, true or false, date), and the value. `leftOut` (if given) is made the count
// of those the format has no place for (a kind of value it lacks, such as a list; a name or value longer than is read back; a number or date that is not one; more than are kept).
QByteArray userDefinedXml(const QVector<CustomProperty> &custom, int *leftOut);
// The standard properties of `p` as the elements of office:meta (title, description, subject, keywords, who made and last changed it, dates, revision, time spent, counts). Not in the
// format: the category, the company, the manager, the count of characters with spaces, and the count of lines.
QByteArray metaElementsXml(const PackageProps &p);
// The properties a meta.xml holds (empty for one that does not parse); `customLeftOut` (if given) is made the count of user-defined elements not kept, and `notAllRead` (if given) is made
// true when the part does not parse or a standard property in it is too long to keep.
PackageProps readMetaXml(const QByteArray &metaXml, int *customLeftOut = nullptr, bool *notAllRead = nullptr);
// The properties of a flat document (one XML document) as a document of their own for readMetaXml: the root's start tag (it declares the prefixes), the root's office:meta element, and the
// root's end tag. Empty when there is none. `tooLarge` is made true when the root's start tag is longer than kMaxRootTagBytes, or the element is longer than kMaxMetaBytes or does not end
// (the bytes are counted as the scan goes). By default the scan stops at the body, where the format has the element before it; `stopAtBody` false looks past it.
QByteArray flatMetaXml(const QByteArray &file, bool *tooLarge, bool stopAtBody = true);

} // namespace jp::office::odt
