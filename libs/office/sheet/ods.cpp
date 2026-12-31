#include "sheet/ods.h"
#include "office/odfcrypt.h"
#include "office/odfthread.h"
#include "sheet/sheetcrypt.h"
#include "sheet/trackedchanges.h"

#include "calc/dates.h"
#include "io/zipindex.h"
#include "office/mathobject.h"
#include "odt/odtcommon.h"
#include "office/package.h"
#include "office/xmlstream.h"
#include "sheet/cellref.h"
#include "office/chart_write.h"
#include "sheet/odschart.h"
#include "sheet/odsdraw.h"
#include "sheet/odsformula.h"
#include "sheet/odsforms.h"
#include "sheet/odsnotes.h"
#include "sheet/notes.h"
#include "sheet/odsstyles.h"
#include "sheet/odscondfmt.h"
#include "sheet/odsprint.h"
#include "sheet/odsvalidation.h"
#include "sheet/validationfit.h"
#include "sheet/links.h"
#include "sheet/xlsformula.h"
#include "sheet/refshift.h"
#include "sheet/xmlscan.h"
#include "core/syslocale.h"

#include <QBuffer>
#include <QDate>
#include <QCoreApplication>
#include <QMutex>
#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamReader>

#include <algorithm>
#include <cmath>
#include <vector>

namespace jp::office::sheet {

namespace {

// The most pivot tables of a document that are counted for the notice of what is not kept (workbooks have a handful: this is over a thousand times that).
constexpr qint64 kMaxPivotsCounted = 10000;
constexpr QLatin1String NS_JO("urn:jeffoffice:odf-extension");
constexpr QLatin1String NS_JO_OLD("urn:jeffoffice:names:extension:1.0");   // (the URI the charts of earlier files declared for the same prefix)
constexpr QLatin1String NS_TABLE("urn:oasis:names:tc:opendocument:xmlns:table:1.0");
constexpr QLatin1String NS_OFFICE("urn:oasis:names:tc:opendocument:xmlns:office:1.0");
constexpr QLatin1String NS_TEXT("urn:oasis:names:tc:opendocument:xmlns:text:1.0");
constexpr QLatin1String NS_STYLE("urn:oasis:names:tc:opendocument:xmlns:style:1.0");
constexpr QLatin1String NS_FO("urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0");
constexpr QLatin1String NS_NUMBER("urn:oasis:names:tc:opendocument:xmlns:datastyle:1.0");
constexpr QLatin1String NS_SVG("urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0");
constexpr QLatin1String NS_DC("http://purl.org/dc/elements/1.1/");
constexpr QLatin1String NS_DRAW("urn:oasis:names:tc:opendocument:xmlns:drawing:1.0");
constexpr QLatin1String NS_CONFIG("urn:oasis:names:tc:opendocument:xmlns:config:1.0");
constexpr QLatin1String NS_FORM("urn:oasis:names:tc:opendocument:xmlns:form:1.0");
constexpr QLatin1String NS_SCRIPT("urn:oasis:names:tc:opendocument:xmlns:script:1.0");
constexpr QLatin1String NS_CALCEXT("urn:org:documentfoundation:names:experimental:calc:xmlns:calcext:1.0");
constexpr QLatin1String NS_XLINK("http://www.w3.org/1999/xlink");
constexpr QLatin1String NS_TABLEOOO("http://openoffice.org/2009/table");
constexpr QLatin1String NS_LOEXT("urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0");

// The most bytes of XML in one piece the parser is given (a text, a tag with its attributes): a document's consolidation of cells has been found with 11 MB in one attribute.
constexpr qint64 kMaxOdsTokenBytes = qint64(64) << 20;

// The most characters of one note's text that are read (a note in a real file is a few hundred; the most another program lets one have is 32,767).
constexpr qint64 kMaxOdsNoteChars = 100000;

// A note's date as the file wrote it (the standard's date and time), or nothing for text that is not one (only what such a date is made of, at most 64 characters).
QString odsDateText(const QString &text)
{
    const QString s = text.trimmed();
    if (s.isEmpty() || s.size() > 64 || !s[0].isDigit()) return QString();
    for (const QChar c : s)
        if (!(c.isDigit() || c == QLatin1Char('-') || c == QLatin1Char(':') || c == QLatin1Char('T') || c == QLatin1Char('.') || c == QLatin1Char('+') || c == QLatin1Char('Z'))) return QString();
    return s;
}

// The cells all the spilling formulas of a sheet may fill when a file marks them (real files have blocks of tens of cells; the engine marks one array of up to this many).
constexpr qint64 kMaxSpillCells = 1000000;

const char kMimeSpreadsheet[] = "application/vnd.oasis.opendocument.spreadsheet";

QString attr(const QXmlStreamAttributes &a, QLatin1String ns, QLatin1String name) { return a.value(ns, name).toString(); }
// An attribute of our own extension, under either URI a file may declare for it.
QString attrJo(const QXmlStreamAttributes &a, QLatin1String name)
{
    QString v = a.value(NS_JO, name).toString();
    return v.isEmpty() ? a.value(NS_JO_OLD, name).toString() : v;
}
bool hasAttr(const QXmlStreamAttributes &a, QLatin1String ns, QLatin1String name) { return a.hasAttribute(ns, name); }

QString guardMessage(const jp::office::XmlGuardDevice &guard)
{
    if (guard.crowded()) return QCoreApplication::translate("jp::office::sheet::Ods", "Part of the file has more settings on one item than any real file has, so it can't be read.");
    if (guard.tooLong()) return QCoreApplication::translate("jp::office::sheet::Ods", "Part of the file is longer than any real file's, so it can't be read.");
    if (guard.notUtf8()) return QCoreApplication::translate("jp::office::sheet::Ods", "The file is not written in a form this program can read.");
    if (guard.doctype()) return QCoreApplication::translate("jp::office::sheet::Ods", "The file begins with instructions that this program does not allow, so it can't be read.");
    if (guard.malformed()) return QCoreApplication::translate("jp::office::sheet::Ods", "The file is damaged: it is not written as a spreadsheet file should be.");
    if (guard.sourceFailed()) return QCoreApplication::translate("jp::office::sheet::Ods", "The file is damaged, or its parts come to more than this program reads.");
    return QString();
}

// ---- what the first pass finds

struct TableInfo {
    QString name;
    QString styleName;
    bool isProtected = false;
    QString printRanges;   // table:print-ranges, as written
    bool noPrint = false;  // table:print="false": the sheet is not printed
};

struct NamedItem {
    QString name;
    QString text;    // the address of a range, or the expression
    bool isRange = false;
    int sheet = -1;
};

struct Found {
    ods::StyleStore store;
    QVector<TableInfo> tables;
    QString tableQName;
    QVector<NamedItem> names;
    QHash<QString, QHash<QString, QString>> sheetViews;   // by sheet name: the items of its view settings
    QMap<int, QString> externalLinks;                    // the workbooks the formulas read, by their numbers (the settings of a file of ours keep them)
    QHash<QString, QString> viewItems;                    // the view's own (ActiveTable, ShowGrid)
    qint64 oleObjectCount = 0;   // the draw:object-ole elements of the document
    QHash<QString, OdsRule> validations;   // the rules of data validation, by name (at most kMaxValidations)
    qint64 validationsOver = 0;           // the rules past that
    std::shared_ptr<KeptHistory> history;   // the tracked-changes element, as it was
    qint64 trackedRecords = 0;   // the records under table:tracked-changes (cell content changes, insertions, deletions, and movements)
    qint64 pivotCount = 0;   // the data-pilot-table elements of the document, counted to kMaxPivotsCounted (real workbooks have a handful)
    QHash<QString, bool> controlForms;   // the form controls of the document by id: whether this program holds the kind (counted to kMaxControlIdsCounted)
    QSet<QString> controlShapes;         // the ids the draw:control shapes name
    QSet<QString> controlKindsLeftOut;   // the kinds of control it has no kind for, in words
    bool charts = false, oleObjects = false, drawings = false, comments = false, macros = false, buttonLinks = false, conditional = false, styleMaps = false, validation = false;
    OdsPageDefs pages;   // the page styles, the print setup, and the database ranges (odsprint.h)
    QString nullDate = QStringLiteral("1899-12-30");
    bool iterate = false;
    int iterateCount = 100;
    double iterateDelta = 0.001;
    bool precisionAsShown = false;
    // What a style may have of one thing at the most (4,000 settings; 1,000 parts of a number format) and the document had more of: said in the notice, not dropped without a word.
    qint64 settingsLeftOut = 0, dataPartsLeftOut = 0;
};

class DocumentParser {
public:
    DocumentParser(Found *found, const Limits &limits) : m_f(*found), m_limits(limits), m_pages(&found->pages) {}

    bool parse(QIODevice *device, QString *error)
    {
        jp::office::XmlGuardDevice guard(device, kMaxOdsTokenBytes);
        guard.open(QIODevice::ReadOnly);
        QXmlStreamReader xml(&guard);
        while (!xml.atEnd()) {
            // (the person can stop the read of a document of millions of styles)
            if ((++m_events & 1023) == 0 && m_limits.cancelled && m_limits.cancelled()) return fail(error, QCoreApplication::translate("jp::office::sheet::Ods", "The read was stopped."));
            switch (xml.readNext()) {
            case QXmlStreamReader::StartElement:
                if (++m_depth > kMaxOdsDepth) return fail(error, QCoreApplication::translate("jp::office::sheet::Ods", "The file has items inside items more deeply than any real file has."));
                if (!start(xml, error)) return false;
                if (m_trackedDepth > 0 && !m_historyDone) m_historyTee.start(xml.namespaceUri(), xml.name(), xml.attributes());
                break;
            case QXmlStreamReader::EndElement:
                if (m_trackedDepth > 0 && !m_historyDone) {
                    m_historyTee.end();
                    if (m_depth == m_trackedDepth) {
                        m_historyDone = true;
                        m_f.history = m_historyTee.finish();
                    }
                }
                end(xml);
                --m_depth;
                break;
            case QXmlStreamReader::Characters:
                if (m_trackedDepth > 0 && !m_historyDone) m_historyTee.text(xml.text());
                if (m_capture && m_text.size() < 65536) m_text += xml.text();
                m_pages.text(xml.text());
                if (m_message && m_messageParagraph > 0) addMessageText(xml.text());
                break;
            case QXmlStreamReader::DTD:
            case QXmlStreamReader::EntityReference: return fail(error, QCoreApplication::translate("jp::office::sheet::Ods", "The file begins with instructions that this program does not allow, so it can't be read."));
            default: break;
            }
        }
        if (guard.refused()) return fail(error, guardMessage(guard));
        if (xml.hasError()) return fail(error, QCoreApplication::translate("jp::office::sheet::Ods", "The file is damaged."));
        return true;
    }

private:
    bool fail(QString *error, const QString &message)
    {
        if (error) *error = message;
        return false;
    }

    // The words of a message of a rule, up to one more than a message keeps (the one more says it was cut).
    void addMessageText(QStringView text)
    {
        const qsizetype room = kMaxValidationMessage + 1 - m_messageText.size();
        if (room > 0) m_messageText += text.left(room);
    }

    bool start(const QXmlStreamReader &x, QString *error)
    {
        const QStringView ns = x.namespaceUri(), name = x.name();
        if (ns == NS_STYLE || ns == NS_TEXT || ns == NS_TABLE || ns == NS_DRAW) m_pages.start(ns, name, x.attributes());
        if (ns == NS_TEXT) {
            if (m_message) {
                // (only the words inside a paragraph are the message's: the white space a pretty-printed document puts between them is not)
                if (name == QLatin1String("p") || name == QLatin1String("h")) {
                    if (m_messageParagraphs++ > 0) addMessageText(QStringLiteral("\n"));
                    m_messageParagraph = m_depth;
                } else if (m_messageParagraph > 0 && name == QLatin1String("s")) {
                    bool good = false;
                    const int count = attr(x.attributes(), NS_TEXT, QLatin1String("c")).toInt(&good);
                    addMessageText(QString(good ? std::clamp<qsizetype>(count, 1, kMaxValidationMessage + 1) : 1, QLatin1Char(' ')));
                } else if (m_messageParagraph > 0 && name == QLatin1String("tab")) {
                    addMessageText(QStringLiteral("\t"));
                } else if (m_messageParagraph > 0 && name == QLatin1String("line-break")) {
                    addMessageText(QStringLiteral("\n"));
                }
            }
            return true;
        }
        const QXmlStreamAttributes a = x.attributes();
        if (ns == NS_TABLE) return startTable(x, a, name, error);
        if (ns == NS_STYLE) return startStyle(a, name, error);
        if (ns == NS_NUMBER) {
            startDataStyle(a, name);
            if (m_overStyles) return fail(error, QCoreApplication::translate("jp::office::sheet::Ods", "The file has more styles than any real file has."));
            if (m_overParts) return fail(error, QCoreApplication::translate("jp::office::sheet::Ods", "The file has number formats made of more parts than any real file has."));
            return true;
        }
        if (ns == NS_OFFICE) {
            if (name == QLatin1String("spreadsheet")) m_spreadsheetDepth = m_depth;
            else if (name == QLatin1String("annotation")) m_f.comments = true;
            else if (name == QLatin1String("scripts")) m_inScripts = m_depth;
            else if (name == QLatin1String("font-face-decls")) return true;
            if (m_inScripts && m_depth > m_inScripts) m_f.macros = true;
            return true;
        }
        if (ns == NS_DRAW) {
            if (name == QLatin1String("object")) m_f.charts = true;
            else if (name == QLatin1String("object-ole")) {
                m_f.oleObjects = true;
                ++m_f.oleObjectCount;
            }
            else if (name == QLatin1String("control")) {
                // (a form control's shape: told of when its id names no control that is read, or a control that another shape names)
                const QString id = attr(a, NS_DRAW, QLatin1String("control"));
                if (m_spreadsheetDepth > 0 && (id.isEmpty() || m_f.controlShapes.size() >= kMaxControlIdsCounted || m_f.controlShapes.contains(id))) m_f.drawings = true;
                else if (m_spreadsheetDepth > 0) m_f.controlShapes.insert(id);
            }
            else if (m_spreadsheetDepth > 0 && !isReadDrawingElement(name))
                m_f.drawings = true;   // (a drawing element that is not read: a form control, a freehand shape, a callout)
            return true;
        }
        if (ns == NS_CONFIG) return startConfig(a, name);
        if (ns == NS_CALCEXT) {
            if (name == QLatin1String("conditional-format") || name == QLatin1String("conditional-formats")) m_f.conditional = true;
            return true;
        }
        if (ns == NS_SCRIPT) m_f.macros = true;
        if (ns == NS_FORM) startForm(a, name);
        return true;
    }

    // A form element: a form (which holds controls), or a control inside one, which is noted by its id.
    void startForm(const QXmlStreamAttributes &a, QStringView name)
    {
        if (name == QLatin1String("form")) {
            m_formDepths.push_back(m_depth);
            return;
        }
        if (m_formDepths.isEmpty() || m_depth != m_formDepths.last() + 1) return;
        const QString kind = odsControlKindName(name);
        const bool held = odsControlHeld(name);
        if (!held && kind.isEmpty()) return;
        if (name == QLatin1String("button") && (!attr(a, NS_FORM, QLatin1String("target-location")).isEmpty() || !attr(a, QLatin1String("http://www.w3.org/1999/xlink"), QLatin1String("href")).isEmpty())) m_f.buttonLinks = true;
        if (!held) m_f.controlKindsLeftOut.insert(kind);
        QString id = attr(a, QLatin1String("http://www.w3.org/XML/1998/namespace"), QLatin1String("id"));
        if (id.isEmpty()) id = attr(a, NS_FORM, QLatin1String("id"));
        if (!id.isEmpty() && m_f.controlForms.size() < kMaxControlIdsCounted) m_f.controlForms.insert(id, held);
        else m_f.drawings = true;   // (no id, or too many to check that each shape has its description)
    }

    bool startTable(const QXmlStreamReader &x, const QXmlStreamAttributes &a, QStringView name, QString *error)
    {
        if (name == QLatin1String("table-cell") || name == QLatin1String("table-row") || name == QLatin1String("covered-table-cell") || name == QLatin1String("table-column")) return true;
        // (the records of the tracked changes are counted where they stand, as children of the list; what is inside a record is not looked at)
        if (name == QLatin1String("tracked-changes")) {
            if (m_spreadsheetDepth > 0 && m_depth == m_spreadsheetDepth + 1) m_trackedDepth = m_depth;
            return true;
        }
        if (m_trackedDepth > 0 && m_depth == m_trackedDepth + 1 && (name == QLatin1String("cell-content-change") || name == QLatin1String("insertion") || name == QLatin1String("deletion") || name == QLatin1String("movement"))) {
            ++m_f.trackedRecords;
            return true;
        }
        if (name == QLatin1String("table")) {
            if (m_spreadsheetDepth == 0 || m_depth != m_spreadsheetDepth + 1) return true;
            if (m_f.tables.size() >= m_limits.sheets) return fail(error, QCoreApplication::translate("jp::office::sheet::Ods", "The workbook has more sheets than any real file has."));
            TableInfo t;
            t.name = attr(a, NS_TABLE, QLatin1String("name"));
            t.styleName = attr(a, NS_TABLE, QLatin1String("style-name"));
            t.isProtected = attr(a, NS_TABLE, QLatin1String("protected")) == QLatin1String("true");
            t.noPrint = attr(a, NS_TABLE, QLatin1String("print")) == QLatin1String("false");
            t.printRanges = a.value(NS_TABLE, QLatin1String("print-ranges")).toString().left(1 << 20);
            if (m_f.tables.isEmpty()) m_f.tableQName = x.qualifiedName().toString();
            m_f.tables.append(t);
            m_inTable = true;
        } else if (name == QLatin1String("named-range") || name == QLatin1String("named-expression")) {
            if (m_f.names.size() >= m_limits.definedNames) return fail(error, QCoreApplication::translate("jp::office::sheet::Ods", "The workbook has more names than any real file has."));
            NamedItem n;
            n.name = attr(a, NS_TABLE, QLatin1String("name"));
            n.isRange = name == QLatin1String("named-range");
            n.text = n.isRange ? attr(a, NS_TABLE, QLatin1String("cell-range-address")) : attr(a, NS_TABLE, QLatin1String("expression"));
            n.sheet = m_inTable ? int(m_f.tables.size()) - 1 : -1;
            if (!n.name.isEmpty()) m_f.names.append(n);
        } else if (name == QLatin1String("calculation-settings")) {
            m_f.precisionAsShown = attr(a, NS_TABLE, QLatin1String("precision-as-shown")) == QLatin1String("true");
        } else if (name == QLatin1String("null-date")) {
            const QString d = attr(a, NS_TABLE, QLatin1String("date-value"));
            if (!d.isEmpty()) m_f.nullDate = d;
        } else if (name == QLatin1String("iteration")) {
            m_f.iterate = attr(a, NS_TABLE, QLatin1String("status")) == QLatin1String("enable");
            bool okCount = false, okDelta = false;
            const int steps = attr(a, NS_TABLE, QLatin1String("steps")).toInt(&okCount);
            const double difference = attr(a, NS_TABLE, QLatin1String("maximum-difference")).toDouble(&okDelta);
            if (okCount) m_f.iterateCount = std::clamp(steps, 1, 32767);
            if (okDelta && difference >= 0 && difference < 1e300) m_f.iterateDelta = difference;
        } else if (name == QLatin1String("content-validations")) {
            m_f.validation = true;
        } else if (name == QLatin1String("content-validation")) {
            m_f.validation = true;
            m_inRule = false;
            if (m_spreadsheetDepth > 0 && !attr(a, NS_TABLE, QLatin1String("name")).isEmpty()) {
                if (qint64(m_f.validations.size()) >= kMaxValidations) {
                    ++m_f.validationsOver;
                } else {
                    m_rule = OdsRule();
                    m_rule.name = attr(a, NS_TABLE, QLatin1String("name"));
                    const QString condition = attr(a, NS_TABLE, QLatin1String("condition"));
                    // (a condition longer than two formulas of the most characters a formula may have, and a little more, cannot be one the model holds: it is not kept, so that rules do not take the memory of the file)
                    if (qint64(condition.size()) > 2 * m_limits.formulaChars + 1024) m_rule.unreadable = true;
                    else m_rule.condition = condition;
                    m_rule.baseCell = attr(a, NS_TABLE, QLatin1String("base-cell-address")).left(256);
                    m_rule.allowEmpty = attr(a, NS_TABLE, QLatin1String("allow-empty-cell")) != QLatin1String("false");
                    // (the standard says "none"; another program writes "no")
                    const QString list = attr(a, NS_TABLE, QLatin1String("display-list"));
                    m_rule.listButton = list != QLatin1String("none") && list != QLatin1String("no");
                    m_inRule = true;
                }
            }
        } else if (m_inRule && (name == QLatin1String("help-message") || name == QLatin1String("error-message"))) {
            const bool help = name == QLatin1String("help-message");
            const bool shown = attr(a, NS_TABLE, QLatin1String("display")) != QLatin1String("false");
            if (help) {
                m_rule.hasHelp = true;
                m_rule.helpShown = shown;
                m_rule.helpTitle = attr(a, NS_TABLE, QLatin1String("title")).left(kMaxValidationTitle + 1);
            } else {
                m_rule.hasError = true;
                m_rule.errorShown = shown;
                m_rule.errorTitle = attr(a, NS_TABLE, QLatin1String("title")).left(kMaxValidationTitle + 1);
                m_rule.errorKind = attr(a, NS_TABLE, QLatin1String("message-type"));
            }
            m_message = help ? 1 : 2;
            m_messageText.clear();
            m_messageParagraphs = 0;
            m_messageParagraph = 0;
        } else if (name == QLatin1String("data-pilot-table")) {
            if (m_f.pivotCount < kMaxPivotsCounted) ++m_f.pivotCount;
        } else if (name == QLatin1String("conditional-format") || name == QLatin1String("conditional-formats")) {
            m_f.conditional = true;
        }
        return true;
    }

    // The drawing elements that are read (odsdraw.h): the pictures, shapes, text boxes, Text Art, lines, and groups of a sheet, and what is inside them.
    static bool isReadDrawingElement(QStringView name)
    {
        static const QSet<QString> read = {QStringLiteral("frame"), QStringLiteral("image"), QStringLiteral("text-box"), QStringLiteral("custom-shape"), QStringLiteral("enhanced-geometry"),
                                           QStringLiteral("rect"), QStringLiteral("ellipse"), QStringLiteral("circle"), QStringLiteral("line"), QStringLiteral("g"), QStringLiteral("connector"),
                                           QStringLiteral("equation"), QStringLiteral("handle"), QStringLiteral("glue-point"), QStringLiteral("a"), QStringLiteral("contour-polygon"), QStringLiteral("contour-path"),
                                           QStringLiteral("image-map")};
        return read.contains(name.toString());
    }

    // ---- styles

    static QString propertyPrefix(QStringView name)
    {
        if (name == QLatin1String("table-cell-properties")) return QStringLiteral("cell");
        if (name == QLatin1String("text-properties")) return QStringLiteral("text");
        if (name == QLatin1String("paragraph-properties")) return QStringLiteral("para");
        if (name == QLatin1String("table-column-properties")) return QStringLiteral("col");
        if (name == QLatin1String("table-row-properties")) return QStringLiteral("row");
        if (name == QLatin1String("chart-properties")) return QStringLiteral("chart");
        if (name == QLatin1String("graphic-properties")) return QStringLiteral("graphic");
        if (name == QLatin1String("table-properties")) return QStringLiteral("table");
        return QString();
    }

    // False when the properties of all the styles are more than the limit.
    bool addProperties(const QXmlStreamAttributes &a, const QString &prefix, ods::Props *props)
    {
        for (const QXmlStreamAttribute &at : a) {
            if (++m_properties > m_limits.odsProperties) return false;
            if (props->size() > 4000) {
                ++m_f.settingsLeftOut;
                continue;
            }
            props->insert(prefix + QLatin1Char(':') + ods::canonicalName(at.namespaceUri().toString(), at.name().toString()), at.value().toString());
        }
        return true;
    }

    bool startStyle(const QXmlStreamAttributes &a, QStringView name, QString *error)
    {
        if (name == QLatin1String("style") || name == QLatin1String("default-style")) {
            m_style = ods::StyleDef();
            m_style.family = attr(a, NS_STYLE, QLatin1String("family"));
            m_style.name = attr(a, NS_STYLE, QLatin1String("name"));
            m_style.displayName = attr(a, NS_STYLE, QLatin1String("display-name"));
            m_style.parent = attr(a, NS_STYLE, QLatin1String("parent-style-name"));
            m_style.dataStyle = attr(a, NS_STYLE, QLatin1String("data-style-name"));
            m_isDefaultStyle = name == QLatin1String("default-style");
            m_inStyle = true;
            if (m_f.store.styleCount() >= m_limits.odsStyles) return fail(error, QCoreApplication::translate("jp::office::sheet::Ods", "The file has more styles than any real file has."));
            return true;
        }
        if (name == QLatin1String("font-face")) {
            const QString face = attr(a, NS_STYLE, QLatin1String("name"));
            QString family = attr(a, NS_SVG, QLatin1String("font-family"));
            if (!face.isEmpty()) {
                if (++m_fonts > m_limits.odsFonts) return fail(error, QCoreApplication::translate("jp::office::sheet::Ods", "The file names more fonts than any real file does."));
                m_f.store.addFont(face, family.isEmpty() ? face : family);
            }
            return true;
        }
        if (name == QLatin1String("map") && m_inStyle && !m_inData && m_style.family == QLatin1String("table-cell")) m_f.styleMaps = true;   // (the older form of conditional formats: set on cell styles)
        if (name == QLatin1String("map") && m_inData) {
            ods::DataStyle::Map map;
            map.condition = attr(a, NS_STYLE, QLatin1String("condition"));
            map.applyStyle = attr(a, NS_STYLE, QLatin1String("apply-style-name"));
            if (m_data.maps.size() < 8) m_data.maps.append(map);
            return true;
        }
        if (name == QLatin1String("text-properties") && m_inData) {
            quint32 rgb = 0;
            if (ods::colorOf(attr(a, NS_FO, QLatin1String("color")), &rgb)) m_data.color = rgb;
            return true;
        }
        // (a text frame's columns: a child of its graphic properties)
        if (name == QLatin1String("columns") && m_inStyle && !m_inData && m_style.family == QLatin1String("graphic")) {
            m_style.props.insert(QStringLiteral("graphic:columns:count"), attr(a, NS_FO, QLatin1String("column-count")));
            m_style.props.insert(QStringLiteral("graphic:columns:gap"), attr(a, NS_FO, QLatin1String("column-gap")));
            return true;
        }
        const QString prefix = propertyPrefix(name);
        if (!prefix.isEmpty() && m_inStyle && !addProperties(a, prefix, &m_style.props)) return fail(error, QCoreApplication::translate("jp::office::sheet::Ods", "The file has more styles than any real file has."));
        return true;
    }

    // ---- data styles

    void startDataStyle(const QXmlStreamAttributes &a, QStringView name)
    {
        using ods::DataPart;
        if (name.endsWith(QLatin1String("-style")) && !m_inData) {
            m_data = ods::DataStyle();
            m_data.name = attr(a, NS_STYLE, QLatin1String("name"));
            m_data.kind = name.left(name.size() - 6).toString();
            m_data.truncateOnOverflow = attr(a, NS_NUMBER, QLatin1String("truncate-on-overflow")) != QLatin1String("false");
            m_data.language = attr(a, NS_NUMBER, QLatin1String("language")).left(8);
            m_data.country = attr(a, NS_NUMBER, QLatin1String("country")).left(8);
            m_data.writtenCode = attrJo(a, QLatin1String("code")).left(1000);
            m_inData = true;
            if (++m_dataStyles > m_limits.odsStyles) m_overStyles = true;
            return;
        }
        if (!m_inData) return;
        if (m_data.parts.size() > 1000) {
            ++m_f.dataPartsLeftOut;
            return;
        }
        if (++m_dataParts > m_limits.odsDataParts) {
            m_overParts = true;
            return;
        }
        auto integer = [&](const char *n, int fallback) {
            bool ok = false;
            const int v = attr(a, NS_NUMBER, QLatin1String(n)).toInt(&ok);
            return ok ? std::max(0, std::min(v, 100)) : fallback;
        };
        auto isLong = [&] { return attr(a, NS_NUMBER, QLatin1String("style")) == QLatin1String("long"); };
        DataPart p;
        if (name == QLatin1String("number")) {
            p.kind = DataPart::Number;
            p.hasDecimals = hasAttr(a, NS_NUMBER, QLatin1String("decimal-places"));
            p.decimals = integer("decimal-places", 0);
            bool blankOk = false;
            const int blank = attr(a, NS_LOEXT, QLatin1String("max-blank-integer-digits")).toInt(&blankOk);
            p.maxBlank = blankOk ? std::max(0, std::min(blank, 30)) : 0;
            p.minDecimals = hasAttr(a, NS_NUMBER, QLatin1String("min-decimal-places")) ? integer("min-decimal-places", 0) : -1;
            p.minInteger = integer("min-integer-digits", 1);
            p.grouping = attr(a, NS_NUMBER, QLatin1String("grouping")) == QLatin1String("true");
            bool ok = false;
            const int factor = attr(a, NS_NUMBER, QLatin1String("display-factor")).toInt(&ok);
            p.displayFactor = ok && factor >= 1 ? factor : 1;
        } else if (name == QLatin1String("scientific-number")) {
            p.kind = DataPart::Scientific;
            p.decimals = integer("decimal-places", 0);
            p.minInteger = integer("min-integer-digits", 1);
            p.minExponent = integer("min-exponent-digits", 1);
            p.forcedExponentSign = attr(a, NS_NUMBER, QLatin1String("forced-exponent-sign")) != QLatin1String("false");
        } else if (name == QLatin1String("fraction")) {
            p.kind = DataPart::Fraction;
            p.minInteger = integer("min-integer-digits", 0);
            p.minNumerator = integer("min-numerator-digits", 1);
            p.minDenominator = integer("min-denominator-digits", 1);
            p.denominatorValue = integer("denominator-value", 0);
        } else if (name == QLatin1String("text") || name == QLatin1String("currency-symbol") || name == QLatin1String("fill-character")) {
            p.kind = name == QLatin1String("text") ? DataPart::Text : name == QLatin1String("fill-character") ? DataPart::FillCharacter : DataPart::CurrencySymbol;
            const QString blank = attr(a, NS_LOEXT, QLatin1String("blank-width-char"));
            if (!blank.isEmpty()) p.blankWidth = blank[0];
            m_capture = true;
            m_text.clear();
            m_pendingText = true;
            m_data.parts.append(p);
            return;
        } else if (name == QLatin1String("embedded-text")) {
            m_capture = true;
            m_text.clear();
            m_embeddedAt = integer("position", 0);
            m_pendingEmbedded = true;
            return;
        } else if (name == QLatin1String("day")) {
            p.kind = DataPart::Day;
            p.longStyle = isLong();
        } else if (name == QLatin1String("month")) {
            p.kind = DataPart::Month;
            p.longStyle = isLong();
            p.textual = attr(a, NS_NUMBER, QLatin1String("textual")) == QLatin1String("true");
        } else if (name == QLatin1String("year")) {
            p.kind = DataPart::Year;
            p.longStyle = isLong();
        } else if (name == QLatin1String("era")) {
            p.kind = DataPart::Era;
        } else if (name == QLatin1String("day-of-week")) {
            p.kind = DataPart::DayOfWeek;
            p.longStyle = isLong();
        } else if (name == QLatin1String("week-of-year")) {
            p.kind = DataPart::WeekOfYear;
        } else if (name == QLatin1String("quarter")) {
            p.kind = DataPart::Quarter;
        } else if (name == QLatin1String("hours")) {
            p.kind = DataPart::Hours;
            p.longStyle = isLong();
        } else if (name == QLatin1String("minutes")) {
            p.kind = DataPart::Minutes;
            p.longStyle = isLong();
        } else if (name == QLatin1String("seconds")) {
            p.kind = DataPart::Seconds;
            p.longStyle = isLong();
            p.decimals = integer("decimal-places", 0);
        } else if (name == QLatin1String("am-pm")) {
            p.kind = DataPart::AmPm;
        } else if (name == QLatin1String("text-content")) {
            p.kind = DataPart::TextContent;
        } else if (name == QLatin1String("boolean")) {
            p.kind = DataPart::Boolean;
        } else {
            return;
        }
        m_data.parts.append(p);
    }

    // ---- settings

    bool startConfig(const QXmlStreamAttributes &a, QStringView name)
    {
        const QString cname = attr(a, NS_CONFIG, QLatin1String("name"));
        if (name == QLatin1String("config-item-set") || name == QLatin1String("config-item-map-indexed") || name == QLatin1String("config-item-map-named") || name == QLatin1String("config-item-map-entry")) {
            if (m_config.size() < 16) m_config.append({name.toString(), cname});
            else m_config.append({QString(), QString()});
            return true;
        }
        if (name == QLatin1String("config-item")) {
            m_configItem = cname;
            m_capture = true;
            m_text.clear();
            m_inConfigItem = true;
        }
        return true;
    }

    // The sheet whose view settings the path is in ("" outside the Tables of a view).
    QString configSheet() const
    {
        bool inView = false, inTables = false;
        QString sheet;
        for (const auto &e : m_config) {
            if (e.first == QLatin1String("config-item-set")) inView = e.second == QLatin1String("ooo:view-settings");
            else if (e.first == QLatin1String("config-item-map-named") && inView) inTables = e.second == QLatin1String("Tables");
            else if (e.first == QLatin1String("config-item-map-entry") && inTables) sheet = e.second;
        }
        return sheet;
    }
    bool configInViewEntry() const
    {
        bool inView = false;
        int entries = 0;
        for (const auto &e : m_config) {
            if (e.first == QLatin1String("config-item-set")) inView = e.second == QLatin1String("ooo:view-settings");
            else if (e.first == QLatin1String("config-item-map-entry") && inView) ++entries;
        }
        return inView && entries == 1;
    }

    void end(const QXmlStreamReader &x)
    {
        const QStringView ns = x.namespaceUri(), name = x.name();
        if (ns == NS_STYLE || ns == NS_TEXT || ns == NS_TABLE || ns == NS_DRAW) m_pages.end(ns, name);
        if (ns == NS_FORM && name == QLatin1String("form") && !m_formDepths.isEmpty() && m_formDepths.last() == m_depth) m_formDepths.pop_back();
        if (m_trackedDepth > 0 && m_depth == m_trackedDepth && ns == NS_TABLE && name == QLatin1String("tracked-changes")) m_trackedDepth = 0;
        if (ns == NS_TEXT) {
            if (m_messageParagraph > 0 && m_messageParagraph == m_depth) m_messageParagraph = 0;
        } else if (ns == NS_STYLE) {
            if ((name == QLatin1String("style") || name == QLatin1String("default-style")) && m_inStyle) {
                if (m_isDefaultStyle) {
                    ods::Props p = m_style.props;
                    if (!m_style.dataStyle.isEmpty()) p.insert(QStringLiteral("data-style"), m_style.dataStyle);
                    m_f.store.setDefault(m_style.family, p);
                } else if (!m_style.name.isEmpty()) {
                    m_f.store.addStyle(m_style);
                }
                m_inStyle = false;
            }
        } else if (ns == NS_NUMBER) {
            if (m_pendingText && (name == QLatin1String("text") || name == QLatin1String("currency-symbol") || name == QLatin1String("fill-character"))) {
                if (!m_data.parts.isEmpty()) m_data.parts.last().text = m_text;
                m_pendingText = false;
                m_capture = false;
            } else if (m_pendingEmbedded && name == QLatin1String("embedded-text")) {
                if (!m_data.parts.isEmpty() && m_data.parts.last().kind == ods::DataPart::Number && m_data.parts.last().embedded.size() < 16 && m_embeddedAt >= 0 && m_embeddedAt <= 40)
                    m_data.parts.last().embedded.append({m_embeddedAt, m_text});
                m_pendingEmbedded = false;
                m_capture = false;
            } else if (m_inData && name.endsWith(QLatin1String("-style"))) {
                if (!m_data.name.isEmpty()) m_f.store.addDataStyle(m_data);
                m_inData = false;
            }
        } else if (ns == NS_CONFIG) {
            if (name == QLatin1String("config-item")) {
                if (m_inConfigItem) {
                    const QString sheet = configSheet();
                    bool inLinks = false;
                    for (const auto &e : m_config) inLinks = inLinks || (e.first == QLatin1String("config-item-set") && e.second == QLatin1String("jo:external-links"));
                    if (inLinks) {
                        const int number = m_configItem.toInt();
                        if (number >= 1 && number <= 4000 && m_f.externalLinks.size() < 4000 && m_text.size() < 8192) m_f.externalLinks.insert(number, m_text);
                    } else if (!sheet.isEmpty() && (m_f.sheetViews.size() < 4000 || m_f.sheetViews.contains(sheet))) {
                        auto &items = m_f.sheetViews[sheet];
                        if (items.size() < 200) items.insert(m_configItem, m_text);
                    } else if (configInViewEntry() && m_f.viewItems.size() < 200) {
                        m_f.viewItems.insert(m_configItem, m_text);
                    }
                }
                m_inConfigItem = false;
                m_capture = false;
            } else if ((name == QLatin1String("config-item-set") || name == QLatin1String("config-item-map-indexed") || name == QLatin1String("config-item-map-named")
                        || name == QLatin1String("config-item-map-entry"))
                       && !m_config.isEmpty()) {
                m_config.removeLast();
            }
        } else if (ns == NS_TABLE) {
            if (name == QLatin1String("table") && m_inTable && m_depth == m_spreadsheetDepth + 1) m_inTable = false;
            else if (m_message && (name == QLatin1String("help-message") || name == QLatin1String("error-message"))) {
                (m_message == 1 ? m_rule.helpText : m_rule.errorText) = m_messageText;
                m_message = 0;
            } else if (m_inRule && name == QLatin1String("content-validation")) {
                m_f.validations.insert(m_rule.name, m_rule);
                m_inRule = false;
            }
        } else if (ns == NS_OFFICE) {
            if (name == QLatin1String("scripts")) m_inScripts = 0;
            else if (name == QLatin1String("spreadsheet")) m_spreadsheetDepth = 0;
        }
    }

    Found &m_f;
    Limits m_limits;
    OdsPageReader m_pages;
    int m_depth = 0;
    qint64 m_events = 0;
    int m_spreadsheetDepth = 0;
    OdsHistoryTee m_historyTee;
    bool m_historyDone = false;   // the first tracked-changes element has been taken
    int m_trackedDepth = 0;   // the depth of table:tracked-changes while inside it (0: not inside)
    int m_inScripts = 0;
    QVector<int> m_formDepths;   // the depths of the forms that are open
    bool m_inTable = false;
    bool m_capture = false;
    OdsRule m_rule;   // the rule of data validation being read
    bool m_inRule = false;
    int m_message = 0, m_messageParagraphs = 0;   // inside a help (1) or an error (2) message, and the paragraphs it has had
    int m_messageParagraph = 0;                   // the depth of the paragraph of the message being read, or 0 when none is open
    QString m_messageText;
    QString m_text;
    // a style being read
    ods::StyleDef m_style;
    bool m_inStyle = false, m_isDefaultStyle = false;
    qint64 m_properties = 0;   // all the properties of all the styles
    qint64 m_dataStyles = 0;
    qint64 m_fonts = 0, m_dataParts = 0;   // the fonts a document names, and the parts of all its number formats
    bool m_overStyles = false, m_overParts = false;
    // a data style being read
    ods::DataStyle m_data;
    bool m_inData = false, m_pendingText = false, m_pendingEmbedded = false;
    int m_embeddedAt = 0;
    // the settings path
    QVector<QPair<QString, QString>> m_config;
    QString m_configItem;
    bool m_inConfigItem = false;
};

// ---- where each sheet is in content.xml

struct Range {
    qsizetype from = 0, to = 0;
};

// The addresses of the workbooks that the formulas in a piece of content.xml read, in the order they are met: each formula that has one (`['file:///x.xlsx'#$Sheet1.A1]`) is
// handed to `register` as the reading of a cell is (so that what is found here is what the reading finds).
void scanLinks(QByteArrayView piece, const std::function<int(const QString &)> &registerAddress, const QHash<QString, QString> *renames)
{
    qsizetype at = 0;
    while (true) {
        at = piece.indexOf("formula=", at);
        if (at < 0) return;
        at += 8;
        if (at >= piece.size()) return;
        const char quote = piece[at];
        if (quote != '"' && quote != '\'') continue;
        const qsizetype end = piece.indexOf(quote, at + 1);
        if (end < 0) return;
        const QByteArrayView value = piece.mid(at + 1, end - at - 1);
        at = end + 1;
        if (value.indexOf("'#") < 0 && value.indexOf("&apos;#") < 0 && value.indexOf("&#39;#") < 0) continue;
        bool ok = false;
        odfFormulaToText(xmlscan::unescape(value), &ok, renames, &registerAddress);
    }
}


// The byte ranges of the elements of this name that are not inside one another, in the XML held whole: found by searching, so that a sheet is read by itself, from a piece of the
// bytes, with no need to read the sheets before it again. Empty, with `ok` false, if the start tags and end tags do not pair up.
QVector<Range> findElements(const QByteArray &data, const QByteArray &qname, bool *ok)
{
    QVector<Range> ranges;
    *ok = true;
    const QByteArray startNeedle = "<" + qname, endNeedle = "</" + qname;
    qsizetype pos = 0, nextStart = -2, nextEnd = -2, rangeStart = 0;
    int depth = 0;
    const QByteArrayView view(data);
    auto boundary = [&](qsizetype at, qsizetype len) {
        if (at + len >= data.size()) return false;
        const char c = data[at + len];
        return c == ' ' || c == '>' || c == '/' || c == '\n' || c == '\r' || c == '\t';
    };
    for (;;) {
        if (nextStart != -1 && nextStart < pos) {
            nextStart = view.indexOf(startNeedle, pos);
            while (nextStart >= 0 && !boundary(nextStart, startNeedle.size())) nextStart = view.indexOf(startNeedle, nextStart + 1);
        }
        if (nextEnd != -1 && nextEnd < pos) {
            nextEnd = view.indexOf(endNeedle, pos);
            while (nextEnd >= 0 && !boundary(nextEnd, endNeedle.size())) nextEnd = view.indexOf(endNeedle, nextEnd + 1);
        }
        if (nextStart < 0 && nextEnd < 0) break;
        if (nextStart >= 0 && (nextEnd < 0 || nextStart < nextEnd)) {
            const qsizetype te = xmlscan::tagEnd(view, nextStart);
            if (te < 0) {
                *ok = false;
                return {};
            }
            const bool selfClosing = data[te - 2] == '/';
            if (depth == 0) rangeStart = nextStart;
            if (selfClosing) {
                if (depth == 0) ranges.append({rangeStart, te});
            } else {
                ++depth;
            }
            pos = te;
        } else {
            const qsizetype te = xmlscan::tagEnd(view, nextEnd);
            if (te < 0 || depth == 0) {
                *ok = false;
                return {};
            }
            if (--depth == 0) ranges.append({rangeStart, te});
            pos = te;
        }
    }
    if (depth != 0) *ok = false;
    return ranges;
}

// The sheets found by searching for their tags in the XML held whole, when it is written as the standard's own programs write it: `<table:table ` to `</table:table>`. A start tag
// or an end tag in any other form (a line break after the name, a space in the end tag) is not found, and if that leaves the tags that are found not in pairs this gives false, so that the
// whole document is read by the parser instead.
bool findTablesFast(const QByteArray &data, QVector<Range> *ranges)
{
    const QByteArrayView view(data);
    qsizetype pos = 0, rangeStart = 0;
    int depth = 0;
    qsizetype nextStart = -2, nextEnd = -2;
    const QByteArrayView startNeedle("<table:table "), endNeedle("</table:table>");
    for (;;) {
        if (nextStart != -1 && nextStart < pos) nextStart = view.indexOf(startNeedle, pos);
        if (nextEnd != -1 && nextEnd < pos) nextEnd = view.indexOf(endNeedle, pos);
        if (nextStart < 0 && nextEnd < 0) break;
        if (nextStart >= 0 && (nextEnd < 0 || nextStart < nextEnd)) {
            const qsizetype te = xmlscan::tagEnd(view, nextStart);
            if (te < 0) return false;
            if (depth == 0) rangeStart = nextStart;
            if (data[te - 2] == '/') {
                if (depth == 0) ranges->append({rangeStart, te});
            } else {
                ++depth;
            }
            pos = te;
        } else {
            if (depth == 0) return false;
            pos = nextEnd + endNeedle.size();
            if (--depth == 0) ranges->append({rangeStart, pos});
        }
    }
    return depth == 0;
}

// What a sheet's bytes say of its form controls and their shapes, as the elements the first pass counts: a form with an element for each control (its id, and its name, which gives the kind), an
// element for each shape (the id it names), and one event listener if there are any. Counted to kMaxControlIdsCounted in all; past that a shape with no id says the rest are not checked.
void controlMarks(QByteArrayView inside, QByteArray *out, qint64 *counted, bool draw, bool form, bool script)
{
    // (each mark is made only where the namespace it is in is declared: what the document does not declare is not read, and is told of as before)
    if (script && inside.indexOf(QByteArrayView("<script:event-listener")) >= 0) out->append("<script:event-listener/>");
    auto idOf = [](QByteArrayView tag, const char *name) {
        bool found = false;
        const QByteArrayView id = xmlscan::attribute(tag, QByteArray(name), &found);
        return found && id.indexOf('"') < 0 ? QByteArray(" ") + name + "=\"" + QByteArray(id) + "\"" : QByteArray();
    };
    QByteArray controls;
    for (qsizetype at = 0; form && (at = inside.indexOf(QByteArrayView("<form:"), at)) >= 0;) {
        const qsizetype end = xmlscan::tagEnd(inside, at);
        const QByteArrayView tag = inside.mid(at, end - at);
        at = std::max(end, at + 1);
        qsizetype n = 6;
        while (n < tag.size() && tag[n] != ' ' && tag[n] != '>' && tag[n] != '/' && tag[n] != '\t' && tag[n] != '\n' && tag[n] != '\r') ++n;
        const QString name = QString::fromLatin1(tag.mid(6, n - 6));
        if (name == QLatin1String("form") || (!odsControlHeld(name) && odsControlKindName(name).isEmpty())) continue;
        if (++*counted > kMaxControlIdsCounted) break;
        QByteArray id = idOf(tag, "xml:id");
        if (id.isEmpty()) id = idOf(tag, "form:id");
        // (a button's address is marked, so that the first pass tells of it)
        bool linked = false;
        if (name == QLatin1String("button")) {
            const QByteArrayView target = xmlscan::attribute(tag, "form:target-location", &linked);
            linked = linked && !target.isEmpty() && target.indexOf('"') < 0;
            if (!linked) {
                bool href = false;
                const QByteArrayView h = xmlscan::attribute(tag, "xlink:href", &href);
                linked = href && !h.isEmpty();
            }
        }
        controls += "<form:" + name.toLatin1() + id + (linked ? " form:target-location=\"x\"" : "") + "/>";
    }
    if (!controls.isEmpty()) out->append("<form:form>" + controls + "</form:form>");
    for (qsizetype at = 0; draw && (at = inside.indexOf(QByteArrayView("<draw:control"), at)) >= 0;) {
        const qsizetype end = xmlscan::tagEnd(inside, at);
        const QByteArrayView tag = inside.mid(at, end - at);
        at = std::max(end, at + 1);
        if (tag.size() < 14 || (tag[13] != ' ' && tag[13] != '>' && tag[13] != '/' && tag[13] != '\t' && tag[13] != '\n' && tag[13] != '\r')) continue;
        if (++*counted > kMaxControlIdsCounted) {
            out->append("<draw:control/>");
            break;
        }
        out->append("<draw:control" + idOf(tag, "draw:control") + "/>");
    }
}

// The document with every sheet cut down to its start tag and what the first pass needs of it: the names defined inside it and a mark for each thing the program does not read that it
// holds (a drawing, a note, a pivot table, a validation, a conditional format). The first pass reads the styles and the head and tail of the document with the parser, and does not read
// the million rows of a large sheet, which are read when the sheet is.
bool skeletonOf(const QByteArray &data, QByteArrayView rootTag, const QVector<Range> &ranges, QByteArray *out)
{
    auto declares = [&](const char *prefix, QLatin1String uri) {
        bool found = false;
        const QByteArrayView value = xmlscan::attribute(rootTag, QByteArray("xmlns:") + prefix, &found);
        return found && QLatin1String(value.constData(), value.size()) == uri;
    };
    // (the marks are looked for by the usual prefixes: a document that names these spaces otherwise, or names a space inside the document, is read whole)
    const QByteArrayView rootView = rootTag;
    const struct { const char *prefix; QLatin1String uri; } spaces[] = {{"draw", NS_DRAW}, {"office", NS_OFFICE}, {"text", NS_TEXT}, {"calcext", NS_CALCEXT}, {"form", NS_FORM}, {"script", NS_SCRIPT}};
    for (const auto &s : spaces) {
        if (rootView.indexOf(QByteArrayView(s.uri.data(), s.uri.size())) >= 0 && !declares(s.prefix, s.uri)) return false;
    }
    const qsizetype afterRoot = (rootTag.constData() - data.constData()) + rootTag.size();
    if (QByteArrayView(data).mid(afterRoot).indexOf(QByteArrayView("xmlns")) >= 0) return false;
    struct Mark {
        const char *needle;
        const char *element;
        bool usable;
        bool seen;
    };
    Mark marks[] = {{"<draw:object", "<draw:object/>", declares("draw", NS_DRAW), false},
                    {"<draw:polygon", "<draw:polygon/>", declares("draw", NS_DRAW), false},
                    {"<draw:polyline", "<draw:polygon/>", declares("draw", NS_DRAW), false},
                    {"<draw:path", "<draw:polygon/>", declares("draw", NS_DRAW), false},
                    {"<draw:caption", "<draw:polygon/>", declares("draw", NS_DRAW), false},
                    {"<draw:measure", "<draw:polygon/>", declares("draw", NS_DRAW), false},
                    {"<draw:regular-polygon", "<draw:polygon/>", declares("draw", NS_DRAW), false},
                    {"<draw:plugin", "<draw:polygon/>", declares("draw", NS_DRAW), false},
                    {"<draw:applet", "<draw:polygon/>", declares("draw", NS_DRAW), false},
                    {"<draw:floating-frame", "<draw:polygon/>", declares("draw", NS_DRAW), false},
                    {"<draw:page-thumbnail", "<draw:polygon/>", declares("draw", NS_DRAW), false},
                    // (the drawing elements that are read are not marked: they are read with the sheet; the others are said to be left out, as the other things are)
                    {"<text:a ", "<text:a/>", declares("text", NS_TEXT), false},
                    {"<office:annotation", "<office:annotation/>", declares("office", NS_OFFICE), false},
                    {"<table:content-validation", "<table:content-validation/>", true, false},
                    {"<table:conditional-format", "<table:conditional-format/>", true, false},
                    {"<calcext:conditional-format", "<calcext:conditional-format/>", declares("calcext", NS_CALCEXT), false}};
    const QByteArrayView view(data);
    qsizetype pos = 0;
    qint64 pivotsSeen = 0, controlsCounted = 0;
    out->reserve(data.size() / 16 + 1024);
    for (const Range &r : ranges) {
        out->append(data.constData() + pos, r.from - pos);
        const qsizetype te = xmlscan::tagEnd(view, r.from);
        out->append(data.constData() + r.from, te - r.from);
        if (data[te - 2] != '/') {
            const QByteArrayView inside = view.mid(te, r.to - te);
            const qsizetype names = inside.indexOf(QByteArrayView("<table:named-expressions"));
            if (names >= 0) {
                const qsizetype endNames = inside.indexOf(QByteArrayView("</table:named-expressions>"), names);
                if (endNames >= 0) out->append(inside.constData() + names, endNames + qsizetype(qstrlen("</table:named-expressions>")) - names);
            }
            // (each pivot table is counted, to the most the count goes to: the first pass counts the elements it is given)
            for (qsizetype at = 0; pivotsSeen < kMaxPivotsCounted && (at = inside.indexOf(QByteArrayView("<table:data-pilot-table"), at)) >= 0;) {
                at += qsizetype(qstrlen("<table:data-pilot-table"));
                if (at < inside.size() && (inside[at] == ' ' || inside[at] == '>' || inside[at] == '/' || inside[at] == '\t' || inside[at] == '\n' || inside[at] == '\r')) {
                    out->append("<table:data-pilot-table/>");
                    ++pivotsSeen;
                }
            }
            controlMarks(inside, out, &controlsCounted, declares("draw", NS_DRAW), declares("form", NS_FORM), declares("script", NS_SCRIPT));
            for (Mark &m : marks)
                if (m.usable && !m.seen && inside.indexOf(QByteArrayView(m.needle)) >= 0) {
                    m.seen = true;
                    out->append(m.element);
                }
            out->append("</table:table>");
        }
        pos = r.to;
    }
    out->append(data.constData() + pos, data.size() - pos);
    return true;
}

// A device that gives three pieces of bytes one after another, with no copy: the root's start tag, one sheet's element, and the root's end tag.
class SliceDevice : public QIODevice {
public:
    SliceDevice(const QByteArray &head, QByteArrayView body, const QByteArray &tail) : m_head(head), m_body(body), m_tail(tail) { open(QIODevice::ReadOnly); }
    bool isSequential() const override { return true; }

protected:
    qint64 readData(char *data, qint64 maxlen) override
    {
        qint64 done = 0;
        auto take = [&](QByteArrayView piece, qint64 &at) {
            const qint64 n = std::min<qint64>(maxlen - done, piece.size() - at);
            if (n > 0) {
                memcpy(data + done, piece.constData() + at, size_t(n));
                at += n;
                done += n;
            }
        };
        take(m_head, m_headAt);
        if (m_headAt >= m_head.size()) take(m_body, m_bodyAt);
        if (m_headAt >= m_head.size() && m_bodyAt >= m_body.size()) take(m_tail, m_tailAt);
        return done;
    }
    qint64 writeData(const char *, qint64) override { return -1; }

private:
    QByteArrayView m_head, m_body, m_tail;
    qint64 m_headAt = 0, m_bodyAt = 0, m_tailAt = 0;
};

// The day number of an ISO date or date and time (2024-03-15, 2024-03-15T10:30:00.5), counted from the document's null date: what the document means by the number, in whatever
// calendar the date is in, so that its day 0 (1899-12-30) is 0.
bool dateSerialFrom(const QString &text, const QDate &nullDate, double *serial)
{
    static const QRegularExpression re(QStringLiteral("^(-?[0-9]{4,6})-([0-9]{2})-([0-9]{2})(?:T([0-9]{2}):([0-9]{2}):([0-9]{2})(\\.[0-9]+)?)?(?:Z|[+-][0-9]{2}:[0-9]{2})?$"));
    const QRegularExpressionMatch m = re.match(text.trimmed());
    if (!m.hasMatch()) return false;
    const QDate date(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
    if (!date.isValid() || !nullDate.isValid()) return false;
    double day = double(date.toJulianDay() - nullDate.toJulianDay());
    if (m.hasCaptured(4)) day += (m.captured(4).toInt() * 3600.0 + m.captured(5).toInt() * 60.0 + m.captured(6).toDouble() + m.captured(7).toDouble()) / 86400.0;
    *serial = day;
    return true;
}

struct ColProps {
    double widthPt = -1;
};
struct RowProps {
    double heightPt = -1;
    bool optimal = false;
};

struct SheetShape {
    QString name;
    SheetState state = SheetState::Visible;
    bool isProtected = false;
    bool rightToLeft = false;
    ColorSpec tabColor;
};

} // namespace

struct OdsBook::Impl {
    QByteArray content, head, tail;
    QVector<Range> slices;
    Found found;
    QVector<SheetShape> shapes;
    QHash<QString, quint32> xfOf;
    QHash<quint32, QString> nameOfXf;   // a style that has the format (any one)
    DateSystem dateSystem = DateSystem::Date1900;
    QDate nullDate = QDate(1899, 12, 30);
    QDate epoch = QDate(1899, 12, 30);   // the day the model's numbers count from (1904-01-01 in the 1904 system)
    double nullShift = 0;                // days to add to a number shown as a date, when the document counts from another null date
    QSet<quint32> dateXf;                // the cell formats that show a date or a time
    std::vector<OdsPivotDef> pivotDefs;        // the pivot tables the document holds, read when it is opened (a table the model can hold becomes one when the pivot tables are first asked for)
    QHash<QString, QString> renames;     // the sheets whose names were changed to be valid in the .xlsx form, by the name the document gave
    // The workbooks formulas read, numbered (made once, before any sheet is read).
    OdsLinkTable links;
    int linkNumber(const QString &address) const { return links.numberOf(address); }
    int renamedSheets = 0;
    int droppedNames = 0;                // the names whose expression could not be converted: they are left out
    mutable QMutex lock;                       // (the count below is set by whatever thread reads a sheet)
    mutable QVector<qint64> unconverted;       // by sheet: the formulas that could not be converted, when the sheet has been read whole (else -1)
    mutable QVector<qint64> mergesLeftOut;     // by sheet: the merged ranges past the most a sheet keeps, when the sheet has been read whole (else 0)
    mutable QSet<QString> validationsUnheld, validationsCut;   // the rules (by name) the sheets read could not keep, and the ones whose words were cut
    mutable bool validationsOver = false;      // a sheet had more rules, or more cells that name them, than it keeps
    qint64 styleScanBytes = 0;                 // the bytes of the content searched for the names of the styles of conditional formats (none for a file with no such formats)
    QHash<QString, qint32> dxfOf;              // the place in the styles' differential formats of each cell style a conditional format applies (-1: the style has no look to apply), made when the file is opened
    mutable QHash<int, qint64> condLeftOut;    // by sheet: the conditional format rules the sheet could not keep (a kind this program has no rule for, a style or a number or a formula it cannot read), when it has been read
    mutable QHash<int, qint64> condPast;       // by sheet: the rules or ranges past the most a sheet keeps, left out
    mutable QVector<signed char> hasNotes;     // by sheet: 1 if the sheet read whole has a note, 0 if it has none, -1 if it is not known (not read whole yet)
    mutable QVector<qint64> drawnObjects, drawnBytes, drawnCharts, drawnFormulas, drawnFormulaBytes, drawnOle, drawnOleBytes, drawnOleBinary;   // by sheet: the drawing objects and the picture bytes it holds, when it has been read whole (a sheet read again is counted once)
    office::PackageProps props;                // the document properties of meta.xml
    int propsLeftOut = 0;                      // the user-defined properties it held that are not kept
    bool propsNotAllRead = false;              // meta.xml was too large, did not parse, or held a standard property too long to keep
    std::shared_ptr<Package> package;          // (the pictures of the sheets' drawings are in it)
    QHash<QString, QString> manifestTypes;     // the media types the package's manifest gives its parts (the other embedded objects are told apart by them)
    bool chartDocuments = false;               // the package has documents of embedded objects (the charts)
    int maxDigitWidth = 7;
    Limits limits;
    QVector<PageSetup> pages;                  // by sheet: the paper, margins, headers and footers, and print ranges the file gives it (the rows and columns repeated are read with the sheet)
    QVector<AutoFilter> filters;               // by sheet: the filter and sort of its range with buttons
    QVector<bool> scaleTotal;                  // by sheet: its page style says how many pages in all to fit it to (the model has a pair, wide and tall, and holds one wide)
    bool sheetNotPrinted = false;              // a sheet that is marked not to print (the model has no word for it)
    mutable bool linksChanged = false;         // a link with no text, or around only a part of a cell's text: left out, or kept for the whole cell
    mutable bool breaksOver = false;           // page breaks past the most a sheet keeps: left out
    qint64 printLeft = 0;                      // print ranges that are not kept (another sheet's, whole rows or columns, past the most a sheet keeps)
    bool filtersUnheld = false;                // a filter or a sort the model has no place for was left out
    mutable bool linksOver = false;            // links past the most a sheet or the workbook keeps, or a second link in one cell: left out
    mutable QHash<int, qint64> linkBytes;      // by sheet: what its links hold, against the workbook's budget
};

OdsBook::OdsBook() = default;

QStringList OdsBook::externalTargets() const
{
    return m->links.targets();
}
OdsBook::~OdsBook() = default;

std::vector<OdsPivotDef> OdsBook::pivotDefinitions() const { return m->pivotDefs; }

qint64 OdsBook::pivotTotal(bool *least) const
{
    if (least) *least = m->found.pivotCount >= kMaxPivotsCounted;
    return m->found.pivotCount;
}

qint64 OdsBook::styleScanBytes() const { return m->styleScanBytes; }

bool looksLikeOpenDocumentZip(const QByteArray &zip)
{
    QVector<jp::ZipEntry> entries;
    if (!jp::readZipDirectory(zip, &entries)) return false;
    bool content = false;
    for (const jp::ZipEntry &e : std::as_const(entries)) {
        if (e.name == QLatin1String("[Content_Types].xml")) return false;
        if (e.name == QLatin1String("content.xml") || e.name == QLatin1String("encrypted-package")) content = true;   // (the newest protected files hold the whole package enciphered as one part)
    }
    return content;
}

bool looksLikeFlatOpenDocument(const QByteArray &head)
{
    QByteArray h = head.left(16384);
    if (h.startsWith("\xEF\xBB\xBF")) h.remove(0, 3);
    const qsizetype root = h.indexOf("<office:document");
    if (root < 0 || h.indexOf("<office:document-content") == root) return false;
    return h.indexOf("opendocument.spreadsheet", root) >= 0;
}

namespace {

// The widest digit of the default font, in whole pixels, as the grid counts a column's width in characters (look.cpp).
int digitWidthOf(const FontSpec &f)
{
    const QString n = f.name.toLower();
    auto has = [&](const char *part) { return n.contains(QLatin1String(part)); };
    double factor = 0.55;
    if (has("calibri") || has("carlito")) factor = 0.507;
    else if (has("verdana")) factor = 0.636;
    else if (has("tahoma")) factor = 0.546;
    else if (has("courier") || has("mono")) factor = 0.6;
    else if (has("consolas")) factor = 0.55;
    else if (has("arial") || has("helvetica") || has("liberation sans") || has("arimo")) factor = 0.556;
    else if (has("times") || has("liberation serif") || has("tinos")) factor = 0.5;
    const double em = f.size * 96.0 / 72.0;
    return int(std::min(64L, std::max(3L, std::lround(em * factor))));
}

} // namespace

namespace {

// A sheet's name as the .xlsx form allows it: at most 31 characters, none of [ ] : * ? / \, no apostrophe at either end, not empty, and not the name the form keeps ("History").
QString validSheetName(const QString &original, int number)
{
    QString name = original;
    for (QChar &c : name)
        if (QStringLiteral("[]:*?/\\").contains(c) || c.unicode() < 32) c = QLatin1Char('_');
    while (name.startsWith(QLatin1Char('\''))) name.remove(0, 1);
    while (name.endsWith(QLatin1Char('\''))) name.chop(1);
    name = name.left(31);
    if (!name.isEmpty() && name.back().isHighSurrogate()) name.chop(1);   // (not in the middle of a letter written with two code units)
    while (name.endsWith(QLatin1Char('\''))) name.chop(1);
    if (name.trimmed().isEmpty()) name = QStringLiteral("Sheet%1").arg(number);   // (a name keeps the spaces at its ends, as a workbook of the XML form may have them; one of nothing else is unnamed)
    if (name.compare(QLatin1String("History"), Qt::CaseInsensitive) == 0) name += QLatin1Char('_');
    return name;
}

} // namespace

std::shared_ptr<const OdsBook> OdsBook::open(const QByteArray &file, bool flat, const Limits &limits, WorkbookInfo *info, SharedStrings *shared, Styles *styles, QString *error)
{
    auto fail = [&](const QString &message) -> std::shared_ptr<const OdsBook> {
        if (error) *error = message;
        return nullptr;
    };
    std::shared_ptr<OdsBook> book(new OdsBook);
    book->m_flat = flat;
    book->m = std::make_shared<Impl>();
    Impl &m = *book->m;
    m.limits = limits;
    Package package;
    if (flat) {
        m.content = file;
    } else {
        QString why;
        if (!package.readLazyOpenDocument(file, &why)) return fail(why);
        // (no part is read that is larger than the limit: the manifest and the type are small, the styles and the settings are capped as the content is)
        for (const QString &name : {QStringLiteral("/META-INF/manifest.xml"), QStringLiteral("/mimetype"), QStringLiteral("/styles.xml"), QStringLiteral("/settings.xml"), QStringLiteral("/content.xml")})
            if (package.partSize(name) > limits.odsContentBytes) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The spreadsheet is larger than this program reads."));
        // a document that is encrypted holds parts that are not XML
        const QByteArray manifest = package.part(QStringLiteral("/META-INF/manifest.xml"));
        if (manifest.contains("encryption-data")) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "This spreadsheet is protected with a password. Open it in the program that made it, save a copy without the password, and open that."));
        const QByteArray mime = package.part(QStringLiteral("/mimetype")).trimmed();
        if (mime.contains("vnd.sun.xml.calc")) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "This file is in an old spreadsheet form (.sxc) that this program does not open. Open it in the program that made it and save it as .ods or .xlsx."));
        if (!mime.isEmpty() && mime != kMimeSpreadsheet && mime != QByteArray(kMimeSpreadsheet) + "-template") {
            if (mime.contains("opendocument.text")) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "This file is an OpenDocument text document, not a spreadsheet."));
            if (mime.contains("opendocument.presentation")) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "This file is an OpenDocument presentation, not a spreadsheet."));
            if (mime.contains("opendocument.graphics")) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "This file is an OpenDocument drawing, not a spreadsheet."));
            return fail(QCoreApplication::translate("jp::office::sheet::Ods", "This file is an OpenDocument file, but not a spreadsheet."));
        }
        if (!package.hasPart(QStringLiteral("/content.xml"))) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file has no sheets in it."));
        m.content = package.part(QStringLiteral("/content.xml"));
        if (m.content.isEmpty()) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file is damaged, or its parts come to more than this program reads."));
        for (const QString &name : {QStringLiteral("/Scripts/"), QStringLiteral("/Basic/")}) {
            for (const QString &p : package.partNames())
                if (p.startsWith(name)) {
                    m.found.macros = true;
                    break;
                }
        }
        for (const QString &p : package.partNames()) {
            if (p.endsWith(QLatin1String("/content.xml")) && p != QLatin1String("/content.xml")) m.chartDocuments = true;
        }
    }
    if (!flat) m.package = std::make_shared<Package>(package);
    // (the properties: a meta.xml larger than a real one could be is not read)
    if (!flat && package.hasPart(QStringLiteral("/meta.xml"))) {
        if (package.partSize(QStringLiteral("/meta.xml")) <= odt::kMaxMetaBytes) m.props = odt::readMetaXml(package.part(QStringLiteral("/meta.xml")), &m.propsLeftOut, &m.propsNotAllRead);
        else m.propsNotAllRead = true;
    }
    // (the flat form: the same element, in a document of its own, read by the same function)
    if (flat) {
        bool tooLarge = false;
        const QByteArray meta = odt::flatMetaXml(file, &tooLarge);
        if (tooLarge) m.propsNotAllRead = true;
        else if (!meta.isEmpty()) m.props = odt::readMetaXml(meta, &m.propsLeftOut, &m.propsNotAllRead);
    }
    if (!flat && package.hasPart(QStringLiteral("/META-INF/manifest.xml")) && package.partSize(QStringLiteral("/META-INF/manifest.xml")) <= (qint64(16) << 20))
        m.manifestTypes = ole::odfManifestTypes(package.part(QStringLiteral("/META-INF/manifest.xml")));
    // ---- the first pass: styles, settings, and content (the sheets' names, the names, the notes of what is skipped)
    DocumentParser parser(&m.found, limits);
    if (!flat) {
        for (const QString &name : {QStringLiteral("/styles.xml"), QStringLiteral("/settings.xml")}) {
            if (!package.hasPart(name)) continue;
            // (as a stream: the part is not held whole, and the read can be stopped while it goes)
            const std::unique_ptr<QIODevice> stream = package.openPart(name);
            if (!stream || !stream->isOpen()) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file is damaged, or its parts come to more than this program reads."));
            QString why;
            if (!parser.parse(stream.get(), &why)) return fail(why);
        }
    }
    // (the document's root, and the sheets: when the XML is written as the standard's own programs write it, each sheet is found by its tags and read by itself, when it is asked for)
    xmlscan::Tag root;
    if (!xmlscan::nextTag(m.content, 0, &root) || root.closing || root.selfClosing) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file is damaged: it has no document in it."));
    {
        const QByteArrayView rootTag = QByteArrayView(m.content).mid(root.start, root.end - root.start);
        bool tableNs = false;
        const QByteArrayView prefixTable = xmlscan::attribute(rootTag, "xmlns:table", &tableNs);
        QVector<Range> found;
        QByteArray skeleton;
        const bool fast = tableNs && QLatin1String(prefixTable.constData(), prefixTable.size()) == NS_TABLE && findTablesFast(m.content, &found) && skeletonOf(m.content, rootTag, found, &skeleton);
        QBuffer buffer;
        buffer.setData(fast ? skeleton : m.content);
        buffer.open(QIODevice::ReadOnly);
        QString why;
        if (!parser.parse(&buffer, &why)) return fail(why);
        if (fast) m.slices = found;
    }
    if (m.found.tables.isEmpty()) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file has no sheets in it."));
    // ---- where each sheet is
    {
        const QByteArray qname = m.found.tableQName.toUtf8();
        if (m.slices.isEmpty()) {
            bool ok = false;
            m.slices = findElements(m.content, qname, &ok);
            if (!ok) m.slices.clear();
        }
        if (m.slices.size() != m.found.tables.size()) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file is damaged: its sheets cannot be told apart."));
        m.head = m.content.mid(root.start, root.end - root.start);
        m.tail = "</" + QByteArray(root.name.constData(), root.name.size()) + ">";
        // (the sheet's own name, as the element has it, must be the one the parser found)
        for (int i = 0; i < m.slices.size(); ++i) {
            const qsizetype te = xmlscan::tagEnd(m.content, m.slices[i].from);
            const QByteArrayView tag = QByteArrayView(m.content).mid(m.slices[i].from, te - m.slices[i].from);
            bool found = false;
            const QByteArrayView name = xmlscan::attribute(tag, QByteArray(m.found.tableQName.left(m.found.tableQName.indexOf(QLatin1Char(':')) + 1).toUtf8() + "name"), &found);
            if (found && xmlscan::unescape(name) != m.found.tables[i].name) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file is damaged: its sheets cannot be told apart."));
        }
    }
    // ---- the workbook
    *info = WorkbookInfo();
    *shared = SharedStrings();
    *styles = Styles();
    const ods::StyleStore &store = m.found.store;
    {
        QString why;
        if (!store.buildCellFormats(limits, styles, &m.xfOf, &why)) return fail(why);
    }
    m.maxDigitWidth = styles->fonts.isEmpty() ? 7 : digitWidthOf(styles->fonts[0]);
    for (auto it = m.xfOf.cbegin(); it != m.xfOf.cend(); ++it) {
        const auto old = m.nameOfXf.constFind(it.value());
        if (old == m.nameOfXf.constEnd() || it.key() < old.value()) m.nameOfXf.insert(it.value(), it.key());
    }
    // the cell styles the conditional formats apply, as differential formats (only the looks a style gives: a fill, a font color, bold, italic, underline, strike-through, a border, and a number format)
    // (the content is searched for the names only when the document has the formats of the newer kind: a file with none is not read a second time)
    {
        QSet<QString> names;
        if (m.found.conditional) {
            const QByteArrayView all(m.content);
            struct Needle {
                const char *text;
                bool notAfterStyle;   // (the older form's maps name styles too, with the prefix style:)
            };
            for (const Needle &needle : {Needle{"apply-style-name=\"", true}, Needle{"calcext:style=\"", false}}) {
                const QByteArrayView n(needle.text);
                qsizetype at = 0;
                m.styleScanBytes += all.size();
                while (names.size() < 2000 && (at = all.indexOf(n, at)) >= 0) {
                    const qsizetype from = at + n.size();
                    at = from;
                    if (needle.notAfterStyle && (at - n.size() >= 6) && all.mid(at - n.size() - 6, 6) == QByteArrayView("style:")) continue;
                    const qsizetype end = all.indexOf('"', from);
                    if (end < 0 || end - from > 512) continue;
                    names.insert(xmlscan::unescape(all.mid(from, end - from)));
                }
            }
        }
        const QString defaultData = store.dataStyleOf(QStringLiteral("table-cell"), QString());
        for (const QString &name : std::as_const(names)) {
            const QString stored = store.styleNamed(QStringLiteral("table-cell"), name);
            if (stored.isEmpty()) continue;
            const ods::Props p = store.resolve(QStringLiteral("table-cell"), stored);
            DifferentialFormat d;
            quint32 rgb = 0;
            if (ods::colorOf(p.value(QStringLiteral("text:fo:color")), &rgb)) d.fontColor = ColorSpec::fromRgb(rgb);
            if (ods::colorOf(p.value(QStringLiteral("cell:fo:background-color")), &rgb)) {
                d.hasFill = true;
                d.fill.pattern = PatternKind::Solid;
                d.fill.fg = ColorSpec::fromRgb(rgb);
                d.fill.bg = d.fill.fg;
            }
            const FontSpec font = store.fontOf(p);
            if (font.bold) d.bold = true;
            if (font.italic) d.italic = true;
            if (font.strike) d.strike = true;
            if (font.underline != Underline::None) d.underline = font.underline;
            const BorderSpec border = store.borderOf(p);
            if (border != BorderSpec()) {
                d.hasBorder = true;
                d.border = border;
            }
            const QString data = store.dataStyleOf(QStringLiteral("table-cell"), stored);
            if (!data.isEmpty() && data != defaultData) d.numberFormat = store.dataStyleCode(data);
            if (d.isEmpty()) {
                m.dxfOf.insert(name, -1);
            } else {
                m.dxfOf.insert(name, qint32(styles->dxfs.size()));
                styles->dxfs.append(d);
            }
        }
    }
    // the date system: the day the numbers count from
    const QString nullDate = m.found.nullDate.left(10);
    m.dateSystem = nullDate == QLatin1String("1904-01-01") ? DateSystem::Date1904 : DateSystem::Date1900;
    const QDate parsedNull = QDate::fromString(nullDate, QStringLiteral("yyyy-MM-dd"));
    if (parsedNull.isValid()) m.nullDate = parsedNull;
    m.epoch = m.dateSystem == DateSystem::Date1904 ? QDate(1904, 1, 1) : QDate(1899, 12, 30);
    m.nullShift = m.dateSystem == DateSystem::Date1904 ? 0 : double(m.nullDate.toJulianDay() - m.epoch.toJulianDay());
    if (m.nullShift != 0) {
        for (auto it = m.xfOf.cbegin(); it != m.xfOf.cend(); ++it) {
            const QString kind = store.dataStyleKind(store.dataStyleOf(QStringLiteral("table-cell"), it.key()));
            if (kind == QLatin1String("date") || kind == QLatin1String("time")) m.dateXf.insert(it.value());
        }
    }
    info->dateSystem = m.dateSystem;
    info->iterate = m.found.iterate;
    info->iterateCount = m.found.iterateCount;
    info->iterateDelta = m.found.iterateDelta;
    info->precisionAsShown = m.found.precisionAsShown;
    info->proofingLanguage = store.defaultLanguage();
    QSet<QString> usedNames;
    for (int i = 0; i < m.found.tables.size(); ++i) {
        const TableInfo &t = m.found.tables[i];
        SheetEntry e;
        const QString original = t.name.isEmpty() ? QStringLiteral("Sheet%1").arg(i + 1) : t.name.left(kMaxSheetNameChars);
        // (the name the .xlsx form allows, and different from the others in any case; the formulas and names that use the old one are written with the new)
        QString valid = validSheetName(original, i + 1);
        for (int n = 2; usedNames.contains(valid.toLower()); ++n) {
            const QString suffix = QStringLiteral(" (%1)").arg(n);
            QString stem = validSheetName(original, i + 1).left(31 - suffix.size());
            if (!stem.isEmpty() && stem.back().isHighSurrogate()) stem.chop(1);
            valid = stem.trimmed() + suffix;
        }
        usedNames.insert(valid.toLower());
        if (valid != original) {
            m.renames.insert(original, valid);
            ++m.renamedSheets;
        }
        e.name = valid;
        e.sheetId = i + 1;
        m.unconverted.append(-1);
        m.mergesLeftOut.append(0);
        m.hasNotes.append(-1);
        m.drawnObjects.append(0);
        m.drawnBytes.append(0);
        m.drawnCharts.append(0);
        m.drawnFormulas.append(0);
        m.drawnFormulaBytes.append(0);
        m.drawnOle.append(0);
        m.drawnOleBytes.append(0);
        m.drawnOleBinary.append(0);
        SheetShape shape;
        shape.name = original;   // (the settings of the sheet are kept by the name the document gave)
        shape.isProtected = t.isProtected;
        const ods::Props p = store.resolve(QStringLiteral("table"), t.styleName);
        if (p.value(QStringLiteral("table:table:display")) == QLatin1String("false")) e.state = SheetState::Hidden;
        shape.state = e.state;
        shape.rightToLeft = p.value(QStringLiteral("table:style:writing-mode")).startsWith(QLatin1String("rl"));
        quint32 rgb = 0;
        if (ods::colorOf(p.value(QStringLiteral("table:tableooo:tab-color")), &rgb)) {
            shape.tabColor.kind = ColorSpec::Kind::Rgb;
            shape.tabColor.rgb = rgb;
        }
        info->sheets.append(e);
        m.shapes.append(shape);
    }
    // the page setup of each sheet (its master page, and the print ranges), and the filter and sort of its range with buttons
    {
        const OdsPageDefs &defs = m.found.pages;
        m.pages.resize(m.found.tables.size());
        m.filters.resize(m.found.tables.size());
        m.scaleTotal.fill(false, m.found.tables.size());
        for (int i = 0; i < m.found.tables.size(); ++i) {
            const TableInfo &t = m.found.tables[i];
            QString masterName = defs.masterOfTableStyle.value(t.styleName);
            if (masterName.isEmpty() || !defs.masters.contains(masterName)) masterName = QStringLiteral("Default");   // (a sheet that names none has the page style called Default)
            const auto master = defs.masters.constFind(masterName);
            if (master != defs.masters.cend()) m.pages[i] = odsPageSetupOf(defs.layouts.value(master->layout), *master);
            if (master != defs.masters.cend() && master->formatted) m.found.pages.formattedHeaders = true;   // (only the page styles the sheets use are told: a file has others for programs' own uses)
            m.pages[i].printArea = odsPrintRanges(t.printRanges, t.name, &m.printLeft);
            if (t.noPrint) m.sheetNotPrinted = true;
            m.scaleTotal[i] = master != defs.masters.cend() && odsScaleIsTotal(defs.layouts.value(master->layout));
        }
        for (const OdsDbRange &db : defs.dbRanges) {
            QString sheet;
            CellRange range;
            const bool wanted = db.buttons || db.hasFilter || db.hasSort;
            if (!wanted) continue;
            int at = -1;
            if (odsParseRange(db.target, &sheet, &range))
                for (int i = 0; i < m.found.tables.size() && at < 0; ++i)
                    if (m.found.tables[i].name == sheet) at = i;
            OdsFilterRead read;
            if (at < 0 || !odsFilterOf(db, range, &read) || m.filters[at].valid()) {
                m.filtersUnheld = true;   // (more than one on a sheet, a range with no filter buttons, or one the model has no place for)
                continue;
            }
            m.filters[at] = read.filter;
            if (read.columnsUnheld || read.sortUnheld) m.filtersUnheld = true;
        }
        if (defs.dbRangesOver > 0) m.filtersUnheld = true;
    }
    // names
    // (the workbooks the formulas read are numbered here, before any sheet is read: the numbers the file gave them, then the others in the order the sheets are, and the names after them)
    {
        for (auto it = m.found.externalLinks.cbegin(); it != m.found.externalLinks.cend(); ++it) m.links.addNumbered(it.key(), it.value(), odfLinkAddress(it.value()));
        const std::function<int(const QString &)> make = [&m](const QString &address) { return m.links.add(address, address); };
        for (const Range &r : std::as_const(m.slices)) scanLinks(QByteArrayView(m.content).mid(r.from, r.to - r.from), make, &m.renames);
        for (const NamedItem &n : std::as_const(m.found.names)) {
            bool ok = false;
            if (!n.isRange && n.text.contains(QLatin1String("'#"))) odfFormulaToText(n.text, &ok, &m.renames, &make);
        }
    }
    const std::function<int(const QString &)> links = [&m](const QString &address) { return m.linkNumber(address); };
    for (const NamedItem &n : std::as_const(m.found.names)) {
        bool ok = false;
        const QString ref = n.isRange ? odfRangeToText(n.text, &ok, &m.renames) : odfFormulaToText(n.text, &ok, &m.renames, &links);
        if (!ok) {
            ++m.droppedNames;
            continue;
        }
        DefinedName d;
        d.name = n.name;
        d.ref = ref;
        d.localSheet = n.sheet;
        info->definedNames.append(d);
    }
    // the sheet that was open
    const QString active = m.found.viewItems.value(QStringLiteral("ActiveTable"));
    for (int i = 0; i < info->sheets.size(); ++i)
        if (m.shapes[i].name == active) info->activeTab = i;
    if (info->activeTab < info->sheets.size() && info->sheets[info->activeTab].state != SheetState::Visible) info->activeTab = 0;
    // what is not read
    // (a chart is read when the file holds its document; a chart object with none, and an object of another kind, is said not to be)
    // (an object of another kind that is kept is not left out: the objects kept are counted by the sheets that read them)
    qint64 keptObjects = 0, keptBinary = 0;
    for (const qint64 n : std::as_const(m.drawnOle)) keptObjects += n;
    for (const qint64 n : std::as_const(m.drawnOleBinary)) keptBinary += n;
    // (the binary objects kept are counted against the draw:object-ole elements the document has: like for like)
    if ((m.found.charts && !m.chartDocuments && keptObjects == 0) || (m.found.oleObjects && keptBinary < m.found.oleObjectCount)) book->m_skipped << QCoreApplication::translate("jp::office::sheet::Ods", "charts");
    // (a control shape whose id names no control this program reads is a form control left out; a control of a kind it has no kind for is named by the kind)
    for (const QString &id : std::as_const(m.found.controlShapes))
        if (!m.found.controlForms.contains(id)) m.found.drawings = true;
    if (m.found.drawings) book->m_skipped << QCoreApplication::translate("jp::office::sheet::Ods", "form controls, freehand shapes, and callouts");
    if (!m.found.controlKindsLeftOut.isEmpty()) {
        QStringList kinds = m.found.controlKindsLeftOut.values();
        kinds.sort();
        book->m_skipped << QCoreApplication::translate("jp::office::sheet::Ods", "form controls of kinds this program does not hold (%1)").arg(kinds.join(QStringLiteral(", ")));
    }
    // (the pivot tables are read now; those that can be held are made when the workbook's pivot tables are first asked for, and what is left is said then: Workbook::skippedFeatures)
    if (m.found.pivotCount > 0) m.pivotDefs = readOdsPivotDefs(m.content, m.head, m.tail, m.renames);
    if (m.found.macros) book->m_skipped << QCoreApplication::translate("jp::office::sheet::Ods", "macros");
    if (m.found.buttonLinks) book->m_skipped << QCoreApplication::translate("jp::office::sheet::Ods", "what buttons open (a web address, a file, or a program)");
    // (the tracked changes are counted, and held as they are for a copy that is an .ods again; a copy of another kind does not have them, and says so)
    info->trackedChanges.records = m.found.trackedRecords;
    if (m.found.trackedRecords > 0) {
        book->m_skipped << trackedChangesNotKeptText();
        if (m.found.history) {
            auto history = m.found.history;
            history->sheets = sheetNamesOf(*info);
            book->m_history = history;
        }
    }
    // (the form on the cell styles is the older one: it is read only where the file has no other, and a file written by the other program has both)
    if (m.found.styleMaps && !m.found.conditional) book->m_skipped << QCoreApplication::translate("jp::office::sheet::Ods", "conditional formats saved the older way (inside each cell's style)");
    return book;
}

// ---- one sheet

namespace {

struct Proto {
    quint32 repeat = 1;
    quint32 xf = 0;
    bool styled = false;   // the cell names a style of its own (else it has the look of the column it is in, which differs from one column to the next of a repeat)
    CellType type = CellType::Empty;
    double number = 0;
    QString text;
    QVector<QPair<qsizetype, QString>> spans;   // where the style of the text changes: the character, and the text style from there
    QString formula;
    bool hasFormula = false;
    bool formulaFailed = false;
    quint32 colSpan = 1, rowSpan = 1;
    quint32 matrixCols = 0, matrixRows = 0;
    bool spill = false;   // jo:spill: the array formula is a dynamic array (its block is what it fills now)
    bool covered = false;
    QString validation;   // the rule of data validation the cell names
    QString link, linkTip;   // the address the cell's text links to (xlink:href), and the screen tip (office:title)
    qint32 textIndex = -1;       // once its text is in the sheet
    qint32 formulaTextIndex = -1;
    bool hasValue() const { return type != CellType::Empty || hasFormula; }
};

struct ColRun {
    quint32 first = 0, count = 0;
    QString style;
    quint32 xf = 0;
    bool hidden = false;
    bool zeroWidth = false;   // jo:zero-width: ours; the style has the sheet's width, the column has none
};

struct RowRun {
    quint32 first = 0, count = 0;
    QString style;
    bool hidden = false;
    bool byFilter = false;   // visibility="filter" (hidden by a filter; "collapse" is hidden by hand)
    bool hasXf = false;
    quint32 xf = 0;
};

class SheetReader {
public:
    SheetReader(const OdsBook::Impl &m, int index, const Limits &limits, const std::function<bool(qint64)> &progress, qint64 stopAfterRow, qint64 screenRows, Sheet *out)
        : m_m(m), m_index(index), m_limits(limits), m_progress(progress), m_s(*out)
    {
        m_stopAfter = stopAfterRow;
        if (screenRows > 0 && (m_stopAfter < 0 || screenRows - 1 < m_stopAfter)) m_stopAfter = screenRows - 1;
    }

    bool run()
    {
        const Range range = m_m.slices[m_index];
        SliceDevice slice(m_m.head, QByteArrayView(m_m.content).mid(range.from, range.to - range.from), m_m.tail);
        jp::office::XmlGuardDevice guard(&slice, kMaxOdsTokenBytes);
        guard.open(QIODevice::ReadOnly);
        QXmlStreamReader xml(&guard);
        m_xml = &xml;
        m_guard = &guard;
        if (m_index < m_m.pages.size()) m_s.page = m_m.pages[m_index];
        // (what a copy cannot keep of the print setup is named before it is written)
        if (m_index < m_m.found.tables.size() && m_m.found.tables[m_index].noPrint)
            m_s.notKept << QCoreApplication::translate("jp::office::sheet::Ods", "a sheet marked not to print (it prints in the copy)");
        if (m_index < m_m.scaleTotal.size() && m_m.scaleTotal[m_index])
            m_s.notKept << QCoreApplication::translate("jp::office::sheet::Ods", "a page count to fit a sheet to in all (the copy fits it one page wide)");
        if (m_index < m_m.filters.size()) m_s.autoFilter = m_m.filters[m_index];
        bool ok = read();
        if (ok && guard.refused()) ok = fail(guardMessage(guard));
        if (ok && !m_stopped && xml.hasError()) ok = fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file is damaged."));
        finish();
        return ok && m_s.error.isEmpty();
    }

private:
    bool fail(const QString &message)
    {
        if (m_s.error.isEmpty()) m_s.error = message;
        return false;
    }
    // The document ends where it should not: the guard says why, if it ended it.
    bool damaged() { return fail(m_guard && m_guard->refused() ? guardMessage(*m_guard) : QCoreApplication::translate("jp::office::sheet::Ods", "The file is damaged.")); }

    static bool is(QStringView ns, QStringView name, QLatin1String wantNs, QLatin1String wantName) { return ns == wantNs && name == wantName; }

    // Skips the element just begun, to its end, with its nesting bounded.
    bool skipElement()
    {
        int depth = 1;
        while (depth > 0 && !m_xml->atEnd()) {
            switch (m_xml->readNext()) {
            case QXmlStreamReader::StartElement:
                if (++depth + m_depth > kMaxOdsDepth) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file has items inside items more deeply than any real file has."));
                break;
            case QXmlStreamReader::EndElement: --depth; break;
            default: break;
            }
        }
        return depth == 0;
    }

    bool read()
    {
        QXmlStreamReader &xml = *m_xml;
        m_depth = 0;
        bool inTable = false;
        while (!xml.atEnd()) {
            const QXmlStreamReader::TokenType t = xml.readNext();
            if (t == QXmlStreamReader::EndElement) {
                // (the rows and the columns a group of headers holds are the ones printed again on every page)
                if (m_titleRowsDepth && m_depth == m_titleRowsDepth) {
                    if (m_nextRow > m_titleRowFirst && !m_s.page.titles.hasRows) {
                        m_s.page.titles.hasRows = true;
                        m_s.page.titles.row1 = quint32(m_titleRowFirst);
                        m_s.page.titles.row2 = quint32(std::min<qint64>(m_nextRow, kMaxRows) - 1);
                    }
                    m_titleRowsDepth = 0;
                } else if (m_titleColsDepth && m_depth == m_titleColsDepth) {
                    if (m_nextCol > m_titleColFirst && !m_s.page.titles.hasCols) {
                        m_s.page.titles.hasCols = true;
                        m_s.page.titles.col1 = m_titleColFirst;
                        m_s.page.titles.col2 = std::min<quint32>(m_nextCol, kMaxColumns) - 1;
                    }
                    m_titleColsDepth = 0;
                }
                --m_depth;
                continue;
            }
            if (t == QXmlStreamReader::DTD || t == QXmlStreamReader::EntityReference) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file begins with instructions that this program does not allow, so it can't be read."));
            if (t != QXmlStreamReader::StartElement) continue;
            if (++m_depth > kMaxOdsDepth) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file has items inside items more deeply than any real file has."));
            const QStringView ns = xml.namespaceUri(), name = xml.name();
            if (inTable && ns == NS_TABLE && name == QLatin1String("table-header-rows") && !m_titleRowsDepth) {
                m_titleRowsDepth = m_depth;
                m_titleRowFirst = m_nextRow;
                continue;
            }
            if (inTable && ns == NS_TABLE && name == QLatin1String("table-header-columns") && !m_titleColsDepth) {
                m_titleColsDepth = m_depth;
                m_titleColFirst = m_nextCol;
                continue;
            }
            if (ns == NS_TABLE && name == QLatin1String("table") && !inTable) {
                inTable = true;
                continue;
            }
            if (!inTable) continue;
            if (ns == NS_CALCEXT && name == QLatin1String("conditional-formats")) {
                if (!conditionalFormats()) return false;
                continue;
            }
            if (ns == NS_OFFICE && name == QLatin1String("forms")) {
                if (!forms()) return false;
                continue;
            }
            if (ns != NS_TABLE) {
                // (a shape directly in the table is kept; the forms are read above, and the notes of the sheet are not read)
                if (ns == NS_DRAW ? !captureShape(false, 0, 0) : !skipElementCounted()) return false;
                continue;
            }
            if (name == QLatin1String("table-column")) {
                if (!column(xml.attributes())) return false;
                if (!skipElementCounted()) return false;
            } else if (name == QLatin1String("table-row")) {
                if (!row()) return false;
                if (m_stopped) return true;
            } else if (name == QLatin1String("shapes")) {
                if (!shapes()) return false;
            } else if (name == QLatin1String("table-columns") || name == QLatin1String("table-header-columns") || name == QLatin1String("table-column-group") || name == QLatin1String("table-header-rows")
                       || name == QLatin1String("table-rows") || name == QLatin1String("table-row-group")) {
                continue;   // (a group: its columns and rows are the sheet's)
            } else {
                if (!skipElementCounted()) return false;
            }
        }
        return true;
    }

    // The conditional formats of the sheet (calcext:conditional-formats): each format with its entries, kept to be turned into rules when the sheet's cells are known (conditionalRules).
    // What is past the most a sheet keeps is read and left out.
    bool conditionalFormats()
    {
        QXmlStreamReader &xml = *m_xml;
        int level = 0;
        OdsCondFormat format;
        OdsCondEntry entry;
        bool keepFormat = false, keepEntry = false;
        for (;;) {
            if (xml.atEnd()) return damaged();
            const QXmlStreamReader::TokenType t = xml.readNext();
            if (t == QXmlStreamReader::DTD || t == QXmlStreamReader::EntityReference) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file begins with instructions that this program does not allow, so it can't be read."));
            if (t == QXmlStreamReader::EndElement) {
                --m_depth;
                if (level == 0) return true;
                if (level == 2 && keepEntry) {
                    format.entries.append(entry);
                    keepEntry = false;
                } else if (level == 1 && keepFormat) {
                    if (!format.entries.isEmpty()) m_condFormats.push_back(format);   // (a format with no entry has nothing to keep)
                    keepFormat = false;
                }
                --level;
                continue;
            }
            if (t != QXmlStreamReader::StartElement) continue;
            if (++m_depth > kMaxOdsDepth) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file has items inside items more deeply than any real file has."));
            ++level;
            const QXmlStreamAttributes a = xml.attributes();
            const QStringView ns = xml.namespaceUri(), name = xml.name();
            if (level == 1) {
                if (ns != NS_CALCEXT || name != QLatin1String("conditional-format")) {
                    --level;
                    if (!skipElementCounted()) return false;
                    continue;
                }
                format = OdsCondFormat();
                format.target = attr(a, NS_CALCEXT, QLatin1String("target-range-address")).left(200000);
                keepFormat = true;
            } else if (level == 2 && keepFormat) {
                // (the entries of all the formats together are at most the most a sheet keeps: one limit for the whole sheet, the rest are read past and counted)
                if (m_condEntries >= kMaxCondRules) {
                    ++m_condPastEntries;
                    --level;
                    if (!skipElementCounted()) return false;
                    continue;
                }
                entry = OdsCondEntry();
                keepEntry = true;
                ++m_condEntries;
                if (ns != NS_CALCEXT) {
                    entry.unreadable = true;
                } else if (name == QLatin1String("condition")) {
                    const QString value = attr(a, NS_CALCEXT, QLatin1String("value"));
                    entry.value = value;
                    entry.style = attr(a, NS_CALCEXT, QLatin1String("apply-style-name")).left(256);
                    entry.base = attr(a, NS_CALCEXT, QLatin1String("base-cell-address")).left(256);
                } else if (name == QLatin1String("date-is")) {
                    entry.kind = OdsCondEntry::Kind::Date;
                    entry.value = attr(a, NS_CALCEXT, QLatin1String("date")).left(64);
                    entry.style = attr(a, NS_CALCEXT, QLatin1String("style")).left(256);
                } else if (name == QLatin1String("color-scale")) {
                    entry.kind = OdsCondEntry::Kind::ColorScale;
                } else if (name == QLatin1String("data-bar") || name == QLatin1String("icon-set")) {
                    entry.kind = name == QLatin1String("data-bar") ? OdsCondEntry::Kind::DataBar : OdsCondEntry::Kind::IconSet;
                    int kept = 0;
                    for (const QXmlStreamAttribute &at : a)
                        if (at.namespaceUri() == NS_CALCEXT && ++kept <= 32) entry.attributes.insert(at.name().toString(), at.value().toString().left(64));
                } else {
                    entry.unreadable = true;
                }
            } else if (level == 3 && keepEntry) {
                if (entry.stops.size() >= kMaxOdsCondStops) {
                    entry.unreadable = true;
                } else if (ns == NS_CALCEXT && (name == QLatin1String("color-scale-entry") || name == QLatin1String("formatting-entry"))) {
                    OdsCondEntry::Stop stop;
                    stop.type = attr(a, NS_CALCEXT, QLatin1String("type")).left(32);
                    stop.value = attr(a, NS_CALCEXT, QLatin1String("value")).left(2 * m_limits.formulaChars + 1024);
                    stop.color = attr(a, NS_CALCEXT, QLatin1String("color")).left(16);
                    entry.stops.append(stop);
                }
            }
            if (level >= 4) {
                --level;
                if (!skipElementCounted()) return false;
            }
        }
    }

    // The rules of the sheet from its conditional formats: one for each entry, in the order of the file (the priority), for the ranges of the format (at most as many to a rule as the .xlsx
    // reader keeps, and all the sheet's together at most the limit); what the model cannot hold is left out and counted, and said when the file opens.
    void conditionalRules()
    {
        if (m_condFormats.empty() && m_condPastEntries == 0) return;
        const std::function<int(const QString &)> links = [this](const QString &address) { return m_m.linkNumber(address); };
        const OdsFormulaIn convert = [&](const QString &text, QString *out) {
            bool good = false;
            const QString converted = odfFormulaToText(text, &good, &m_m.renames, &links);
            if (!good || qint64(converted.size()) > m_limits.formulaChars) return false;
            *out = converted;
            return true;
        };
        auto quoted = [](const QString &text) {
            QString q = text;
            q.replace(QLatin1Char('"'), QLatin1String("\"\""));
            return QLatin1Char('"') + q + QLatin1Char('"');
        };
        qint64 leftOut = 0, past = m_condPastEntries, ranges = 0;
        int priority = 0;
        for (const OdsCondFormat &format : m_condFormats) {
            bool over = false, bad = false;
            const QVector<CellRange> where = odsCondRanges(format.target, kMaxCondRanges, &over, &bad);
            if (over) ++past;
            if (bad && !where.isEmpty()) ++leftOut;   // (a piece of the target that is no range: the others are kept)
            if (where.isEmpty()) {
                leftOut += format.entries.size();
                continue;
            }
            const CellRange &first = where[0];
            const QString firstName = cellName(first.row1, first.col1);
            qsizetype entryAt = -1;
            for (const OdsCondEntry &entry : format.entries) {
                ++entryAt;
                CondRule rule;
                bool ok = odsCondEntryToRule(entry, convert, &rule);
                if (ok && (entry.kind == OdsCondEntry::Kind::Condition || entry.kind == OdsCondEntry::Kind::Date)) {
                    const auto at = m_m.dxfOf.constFind(entry.style);
                    if (at == m_m.dxfOf.cend()) ok = false;
                    else rule.dxf = *at;
                }
                if (!ok) {
                    ++leftOut;
                    continue;
                }
                // (the ranges of all the entries together are bounded, each entry holding all those of its format)
                if (ranges + where.size() > m_limits.condRanges) {
                    past += format.entries.size() - entryAt;
                    break;
                }
                // (the references of the condition are counted from the entry's base cell; the model counts them from the first cell of the first range)
                quint32 baseRow = 0, baseCol = 0;
                const qsizetype dot = entry.base.lastIndexOf(QLatin1Char('.'));
                if (odfCellOf(dot >= 0 ? entry.base.mid(dot + 1) : entry.base, &baseRow, &baseCol) && (first.row1 != baseRow || first.col1 != baseCol)) {
                    const qint32 dRow = qint32(first.row1) - qint32(baseRow), dCol = qint32(first.col1) - qint32(baseCol);
                    if (!rule.formula1.isEmpty()) rule.formula1 = offsetFormula(rule.formula1, dRow, dCol);
                    if (!rule.formula2.isEmpty()) rule.formula2 = offsetFormula(rule.formula2, dRow, dCol);
                    for (CondValue &v : rule.values)
                        if (v.type == CondValue::Type::Formula) v.value = offsetFormula(v.value, dRow, dCol);
                }
                using T = CondRule::Type;
                switch (rule.type) {
                case T::ContainsText: rule.formula1 = QStringLiteral("NOT(ISERROR(SEARCH(%1,%2)))").arg(quoted(rule.text), firstName); break;
                case T::NotContainsText: rule.formula1 = QStringLiteral("ISERROR(SEARCH(%1,%2))").arg(quoted(rule.text), firstName); break;
                case T::BeginsWith: rule.formula1 = QStringLiteral("LEFT(%2,LEN(%1))=%1").arg(quoted(rule.text), firstName); break;
                case T::EndsWith: rule.formula1 = QStringLiteral("RIGHT(%2,LEN(%1))=%1").arg(quoted(rule.text), firstName); break;
                case T::ContainsErrors: rule.formula1 = QStringLiteral("ISERROR(%1)").arg(firstName); break;
                case T::NotContainsErrors: rule.formula1 = QStringLiteral("NOT(ISERROR(%1))").arg(firstName); break;
                default: break;
                }
                // (the other program applies the first condition that is true, within a format and between the formats that share cells, and that look alone: that is "stop if true" here)
                rule.stopIfTrue = entry.kind == OdsCondEntry::Kind::Condition || entry.kind == OdsCondEntry::Kind::Date;
                rule.priority = ++priority;
                rule.ranges = where;
                m_held += 160 + 2 * (rule.formula1.size() + rule.formula2.size() + rule.text.size()) + 32 * qint64(where.size()) + 64 * qint64(rule.values.size());
                if (m_held > m_limits.sheetBytes) {
                    past += format.entries.size() - entryAt;
                    break;
                }
                ranges += where.size();
                m_s.conditionalFormats.append(rule);
            }
        }
        QMutexLocker locker(&m_m.lock);
        m_m.condLeftOut.insert(m_index, leftOut);
        m_m.condPast.insert(m_index, past);
    }

    // The controls of the sheet's forms (office:forms), by their ids: each control element is read whole, and what is in it (its items, properties, and event listeners) is not.
    bool forms()
    {
        QXmlStreamReader &xml = *m_xml;
        int level = 0;
        for (;;) {
            if (xml.atEnd()) return damaged();
            const QXmlStreamReader::TokenType t = xml.readNext();
            if (t == QXmlStreamReader::EndElement) {
                --m_depth;
                if (level == 0) return true;
                --level;
                continue;
            }
            if (t == QXmlStreamReader::DTD || t == QXmlStreamReader::EntityReference) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file begins with instructions that this program does not allow, so it can't be read."));
            if (t != QXmlStreamReader::StartElement) continue;
            if (++m_depth > kMaxOdsDepth) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file has items inside items more deeply than any real file has."));
            const QStringView name = xml.name();
            if (xml.namespaceUri() != NS_FORM) {
                if (!skipElementCounted()) return false;
            } else if (name == QLatin1String("form")) {
                if (level >= kMaxFormNesting) {
                    m_formsDeep = true;
                    if (!skipElementCounted()) return false;
                } else ++level;
            } else {
                if (!control(xml.attributes(), name)) return false;
                if (!skipElementCounted()) return false;
            }
        }
    }

    // One control element of a form, kept by its id when this program holds its kind.
    bool control(const QXmlStreamAttributes &attributes, QStringView element)
    {
        if (!odsControlHeld(element)) return true;
        if (m_forms.size() >= kMaxFormControls) {
            m_formsOver = true;
            return true;
        }
        QString id = attr(attributes, QLatin1String("http://www.w3.org/XML/1998/namespace"), QLatin1String("id"));
        if (id.isEmpty()) id = attr(attributes, NS_FORM, QLatin1String("id"));
        QHash<QString, QString> values;
        for (const QXmlStreamAttribute &x : attributes)
            if (x.namespaceUri() == NS_FORM) values.insert(x.name().toString(), x.value().toString());
        OdsControl c;
        if (!id.isEmpty() && m_forms.contains(id)) ++m_formsTwice;
        else if (!id.isEmpty() && odsControlOf(element, values, m_m.renames, &c, &m_formsUnread, &m_labelsCut, &m_namesCut, &m_labelChars)) m_forms.insert(id, c);
        return true;
    }

    // The shapes of the sheet (table:shapes): each is kept whole, to be read when the sheet's sizes are known.
    bool shapes()
    {
        QXmlStreamReader &xml = *m_xml;
        for (;;) {
            if (xml.atEnd()) return damaged();
            const QXmlStreamReader::TokenType t = xml.readNext();
            if (t == QXmlStreamReader::EndElement) {
                --m_depth;
                return true;
            }
            if (t == QXmlStreamReader::DTD || t == QXmlStreamReader::EntityReference) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file begins with instructions that this program does not allow, so it can't be read."));
            if (t != QXmlStreamReader::StartElement) continue;
            if (++m_depth > kMaxOdsDepth) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file has items inside items more deeply than any real file has."));
            if (xml.namespaceUri() == NS_DRAW) {
                if (!captureShape(false, 0, 0)) return false;
            } else if (!skipElementCounted()) {
                return false;
            }
        }
    }

    // Keeps the shape just begun to its end (its start was counted in m_depth, and its end is counted here), and where it is; what is past the limits is read and left out.
    bool captureShape(bool inCell, quint32 row, quint32 col)
    {
        if (m_shapes.size() >= 2 * kMaxDrawingAnchors) {
            m_shapesOver = true;
            return skipElementCounted();
        }
        odsdraw::NodePtr node;
        if (!odsdraw::readNode(*m_xml, kMaxOdsDepth - m_depth + 1, &m_drawCounters, &node)) return damaged();
        --m_depth;
        if (node) m_shapes.push_back({node, inCell, row, col});
        return true;
    }

    // The note just begun (an annotation in a cell: its start was counted in m_depth, and its end is counted here): its text, author, whether it is shown, and the four lengths of its box,
    // kept to be made into a box when the sheet's sizes are known. Only the first note of a cell is kept; what is past the limits is read and left out.
    bool readAnnotation(const QXmlStreamAttributes &a, bool *noted)
    {
        QXmlStreamReader &xml = *m_xml;
        if (m_cellBeyond) return skipElementCounted();   // (a cell past the sheet's last column is not one)
        const QString nameOf = attr(a, NS_OFFICE, QLatin1String("name")).left(odfthread::kMaxNameChars), parentOf = attr(a, NS_LOEXT, QLatin1String("parent-name"));
        const QString resolvedOf = attr(a, NS_LOEXT, QLatin1String("resolved"));
        const bool marked = !parentOf.isEmpty() || odfthread::isResolved(resolvedOf);
        // (a later annotation of a cell is a reply when the conversation is marked, by it or by the first: the standard has one annotation to a cell, and other readers keep the first)
        const bool reply = *noted && !m_s.importedNotes.isEmpty() && m_s.importedNotes.last().row == m_cellRow && m_s.importedNotes.last().col == m_cellCol && (marked || m_s.importedNotes.last().marked);
        if (reply) {
            if (m_s.importedNotes.last().replies.size() + 1 >= kMaxThreadComments || m_noteChars >= kMaxNoteChars) {
                m_threadsOver = true;
                return skipElementCounted();
            }
        }
        const bool keep = reply || (!*noted && qint64(m_s.importedNotes.size()) < kMaxNotes && m_noteChars < kMaxNoteChars);
        if (!*noted && !keep) m_notesOver = true;
        if (!keep) return skipElementCounted();
        *noted = true;
        ImportedNote n;
        n.name = nameOf;
        n.parent = parentOf.left(odfthread::kMaxNameChars + 1);
        n.resolved = odfthread::isResolved(resolvedOf);
        n.marked = marked;
        n.row = m_cellRow;
        n.col = m_cellCol;
        n.shown = attr(a, NS_OFFICE, QLatin1String("display")) == QLatin1String("true");
        NoteRaw raw;
        {
            double x = 0, y = 0, w = 0, h = 0;
            raw.ok = odsLengthPoints(attr(a, NS_SVG, QLatin1String("x")), &x) && odsLengthPoints(attr(a, NS_SVG, QLatin1String("y")), &y) && odsLengthPoints(attr(a, NS_SVG, QLatin1String("width")), &w)
                     && odsLengthPoints(attr(a, NS_SVG, QLatin1String("height")), &h);
            raw.x = x;
            raw.y = y;
            raw.w = w;
            raw.h = h;
        }
        QString text, author, date;
        int depth = 1, paragraphs = 0, paragraphDepth = 0, authorDepth = 0, dateDepth = 0, extDepth = 0;
        bool inParagraph = false, inAuthor = false, inDate = false, cut = false;
        // our extension: the thread the annotation's words were made from (odfthread.h); `extOver` when it has more than is read
        QVector<ImportedNote::Reply> ext;
        bool extFound = false, extOver = false, inExt = false;
        qint64 extChars = 0;
        // (what fits is kept, and the rest of the note's characters are left out: the text is never longer than a note may be, however many characters the file stands for)
        auto room = [&] { return std::min<qint64>(kMaxOdsNoteChars - text.size(), kMaxNoteChars - m_noteChars - text.size()); };
        auto add = [&](QStringView part) {
            const qint64 fits = std::max<qint64>(0, room());
            if (qint64(part.size()) > fits) cut = true;
            text += part.left(qsizetype(std::min<qint64>(part.size(), fits)));
        };
        auto fill = [&](QChar c, qint64 count) {
            const qint64 fits = std::max<qint64>(0, room());
            if (count > fits) cut = true;
            text += QString(int(std::min(count, fits)), c);
        };
        for (;;) {
            if (xml.atEnd()) return damaged();
            const QXmlStreamReader::TokenType t = xml.readNext();
            if (t == QXmlStreamReader::StartElement) {
                ++depth;
                if (++m_depth > kMaxOdsDepth) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file has items inside items more deeply than any real file has."));
                const QStringView ns = xml.namespaceUri(), name = xml.name();
                if (ns == NS_TEXT && (name == QLatin1String("p") || name == QLatin1String("h"))) {
                    if (paragraphs++ > 0) fill(QLatin1Char('\n'), 1);
                    inParagraph = true;
                    paragraphDepth = depth;
                } else if (ns == NS_TEXT && name == QLatin1String("s")) {
                    bool good = false;
                    const int count = attr(xml.attributes(), NS_TEXT, QLatin1String("c")).toInt(&good);
                    if (inParagraph) fill(QLatin1Char(' '), good ? std::max(1, count) : 1);
                } else if (ns == NS_TEXT && name == QLatin1String("tab")) {
                    if (inParagraph) fill(QLatin1Char('\t'), 1);
                } else if (ns == NS_TEXT && name == QLatin1String("line-break")) {
                    if (inParagraph) fill(QLatin1Char('\n'), 1);
                } else if (ns == NS_JO && name == QLatin1String("thread")) {
                    extFound = true;
                } else if (ns == NS_JO && name == QLatin1String("comment") && extFound && !reply) {
                    if (ext.size() >= kMaxThreadComments) {
                        extOver = true;
                    } else {
                        const QXmlStreamAttributes ca = xml.attributes();
                        ImportedNote::Reply c;
                        c.name = attr(ca, NS_JO, QLatin1String("id")).left(odfthread::kMaxNameChars);
                        c.parent = attr(ca, NS_JO, QLatin1String("parent")).left(odfthread::kMaxNameChars + 1);
                        c.author = attr(ca, NS_JO, QLatin1String("author")).left(kMaxPersonChars * 5);
                        c.date = attr(ca, NS_JO, QLatin1String("date")).left(64);
                        c.resolved = odfthread::isResolved(attr(ca, NS_JO, QLatin1String("resolved")));
                        ext.push_back(c);
                        inExt = true;
                        extDepth = depth;
                    }
                } else if (ns == NS_DC && name == QLatin1String("creator")) {
                    inAuthor = true;
                    authorDepth = depth;
                } else if (ns == NS_DC && name == QLatin1String("date")) {
                    inDate = true;
                    dateDepth = depth;
                }
            } else if (t == QXmlStreamReader::EndElement) {
                --m_depth;
                if (--depth == 0) break;
                if (inExt && depth == extDepth - 1) inExt = false;
                if (inParagraph && depth == paragraphDepth - 1) inParagraph = false;
                if (inAuthor && depth == authorDepth - 1) inAuthor = false;
                if (inDate && depth == dateDepth - 1) inDate = false;
            } else if (t == QXmlStreamReader::Characters) {
                if (inExt) {
                    if (extChars + xml.text().size() > kMaxOdsNoteChars) extOver = true;
                    else {
                        ext.last().text += xml.text();
                        extChars += xml.text().size();
                    }
                } else if (inAuthor) {
                    if (author.size() < kMaxPersonChars * 5) author += xml.text();
                } else if (inDate) {
                    if (date.size() < 64) date += xml.text();
                } else if (inParagraph) {
                    add(xml.text());
                }
            } else if (t == QXmlStreamReader::DTD || t == QXmlStreamReader::EntityReference) {
                return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file begins with instructions that this program does not allow, so it can't be read."));
            }
        }
        if (cut) ++m_notesCut;
        n.text = text;
        n.author = author.trimmed();
        n.date = odsDateText(date);
        if (extFound && !reply) {
            // (the thread is restored only while the words the annotation shows are still those it was made from: another program that changed them has the last word)
            ThreadList words;
            for (const ImportedNote::Reply &c : ext) {
                ThreadComment tc;
                tc.author = c.author;
                tc.text = c.text;
                words.push_back(std::move(tc));
            }
            if (!extOver && !ext.isEmpty() && threadWords(words) == text) {
                n.thread = ext;
                n.marked = true;
            } else {
                n.marked = false;
                n.resolved = false;
                m_threadsOver = m_threadsOver || extOver;
            }
        }
        m_noteChars += text.size() + n.author.size() + 16;
        if (reply) {
            m_s.importedNotes.last().replies.append({n.name, n.parent, n.author, n.text, n.date, n.resolved});
            return true;
        }
        m_s.importedNotes.append(n);
        m_noteRaw.push_back(raw);
        return true;
    }

    // Skips the element just begun (its start was counted in m_depth, and its end is counted here).
    bool skipElementCounted()
    {
        const bool ok = skipElement();
        --m_depth;
        return ok;
    }

    // ---- manual page breaks

    // A style that says a page begins at its column or row (fo:break-before="page"): `count` places from `first`, one break before each, kept to the most the .xlsx reader keeps.
    void addBreaks(bool rows, quint32 first, quint32 count, const QString &style)
    {
        if (style.isEmpty()) return;
        QHash<QString, bool> &known = rows ? m_rowBreakStyle : m_colBreakStyle;
        auto at = known.constFind(style);
        if (at == known.cend()) {
            const ods::Props p = m_m.found.store.resolve(rows ? QStringLiteral("table-row") : QStringLiteral("table-column"), style);
            at = known.insert(style, p.value(rows ? QStringLiteral("row:fo:break-before") : QStringLiteral("col:fo:break-before")) == QLatin1String("page"));
        }
        if (!*at) return;
        QVector<PageBreak> &list = rows ? m_s.page.rowBreaks : m_s.page.colBreaks;
        for (quint32 k = 0; k < count; ++k) {
            if (first + k == 0) continue;   // (a page cannot begin before the first row or column)
            if (list.size() >= kMaxPageBreaks) {
                m_breaksOver = true;
                return;
            }
            PageBreak b;
            b.before = first + k;
            b.manual = true;
            list.append(b);
        }
    }

    // ---- columns

    bool column(const QXmlStreamAttributes &a)
    {
        bool ok = false;
        qint64 repeat = attr(a, NS_TABLE, QLatin1String("number-columns-repeated")).toLongLong(&ok);
        if (!ok || repeat < 1) repeat = 1;
        if (m_nextCol >= kMaxColumns) return true;
        ColRun run;
        run.first = m_nextCol;
        run.count = quint32(std::min<qint64>(repeat, qint64(kMaxColumns) - m_nextCol));
        run.style = attr(a, NS_TABLE, QLatin1String("style-name"));
        const QString vis = attr(a, NS_TABLE, QLatin1String("visibility"));
        run.hidden = vis == QLatin1String("collapse") || vis == QLatin1String("filter");
        run.zeroWidth = attrJo(a, QLatin1String("zero-width")) == QLatin1String("true");
        const QString cell = attr(a, NS_TABLE, QLatin1String("default-cell-style-name"));
        run.xf = cell.isEmpty() ? m_m.xfOf.value(QString()) : m_m.xfOf.value(cell, m_m.xfOf.value(QString()));
        addBreaks(false, run.first, run.count, run.style);
        m_nextCol += run.count;
        if (qint64(m_colRuns.size()) >= m_limits.columnSpans) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The sheet has more columns defined than any real file has."));
        m_colRuns.push_back(run);
        return true;
    }

    void ensureColumnTable()
    {
        if (!m_colXf.isEmpty()) return;
        m_colXf.fill(m_m.xfOf.value(QString()), int(kMaxColumns));
        for (const ColRun &r : m_colRuns)
            for (quint32 c = r.first; c < r.first + r.count; ++c) m_colXf[int(c)] = r.xf;
    }

    // ---- rows

    bool row()
    {
        QXmlStreamReader &xml = *m_xml;
        const QXmlStreamAttributes a = xml.attributes();
        ensureColumnTable();
        bool ok = false;
        qint64 repeat = attr(a, NS_TABLE, QLatin1String("number-rows-repeated")).toLongLong(&ok);
        if (!ok || repeat < 1) repeat = 1;
        const QString style = attr(a, NS_TABLE, QLatin1String("style-name"));
        const QString vis = attr(a, NS_TABLE, QLatin1String("visibility"));
        const bool hidden = vis == QLatin1String("collapse") || vis == QLatin1String("filter");
        const bool byFilter = vis == QLatin1String("filter");
        const qint64 rowIndex = m_nextRow;
        if (rowIndex >= qint64(kMaxRows)) return skipElementCounted();   // (a row past the last a sheet has is not read)
        repeat = std::min<qint64>(repeat, qint64(kMaxRows) - rowIndex);
        addBreaks(true, quint32(rowIndex), quint32(repeat), style);
        // the cells of the row
        m_row.clear();
        quint32 col = 0;
        for (;;) {
            if (xml.atEnd()) return damaged();
            const QXmlStreamReader::TokenType t = xml.readNext();
            if (t == QXmlStreamReader::EndElement) {
                --m_depth;
                break;
            }
            if (t != QXmlStreamReader::StartElement) continue;
            if (++m_depth > kMaxOdsDepth) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file has items inside items more deeply than any real file has."));
            const QStringView ns = xml.namespaceUri(), name = xml.name();
            if (ns == NS_TABLE && (name == QLatin1String("table-cell") || name == QLatin1String("covered-table-cell"))) {
                Proto p;
                m_cellRow = quint32(std::min<qint64>(rowIndex, kMaxRows - 1));
                m_cellCol = std::min<quint32>(col, kMaxColumns - 1);
                m_cellBeyond = col >= kMaxColumns;
                if (!cell(name == QLatin1String("covered-table-cell"), col, &p)) return false;
                const quint32 here = col;
                if (!p.validation.isEmpty() && !m_cellBeyond) addValidated(p.validation, quint32(rowIndex), quint32(rowIndex + repeat - 1), here, std::min<quint32>(here + p.repeat - 1, kMaxColumns - 1));
                col = quint32(std::min<quint64>(quint64(col) + p.repeat, quint64(kMaxColumns) + 1));   // (a row of more cells than a sheet has stops counting at its edge)
                if (here < kMaxColumns) m_row.push_back(std::move(p));
            } else if (!skipElementCounted()) {
                return false;
            }
        }
        m_nextRow = rowIndex + repeat;
        return finishRow(rowIndex, repeat, style, hidden, byFilter);
    }

    // The row (and its repeats) is over: its cells go into the sheet.
    bool finishRow(qint64 rowIndex, qint64 repeat, const QString &style, bool hidden, bool byFilter)
    {
        // cells that are only a look, in a run that reaches the end of the row, are the look of the row
        RowRun run;
        run.first = quint32(rowIndex);
        run.count = quint32(repeat);
        run.style = style;
        run.hidden = hidden;
        run.byFilter = byFilter;
        quint32 col = 0;
        // (the columns each prototype covers)
        std::vector<std::pair<quint32, Proto *>> placed;
        placed.reserve(m_row.size());
        for (Proto &p : m_row) {
            placed.push_back({col, &p});
            col += p.repeat;
        }
        qint64 rowsToMake = repeat;
        bool stopHere = false;
        if (m_stopAfter >= 0 && rowIndex + repeat - 1 >= m_stopAfter) {
            rowsToMake = std::max<qint64>(0, m_stopAfter - rowIndex + 1);
            stopHere = true;
        }
        // the cells that are made for each row
        struct Piece {
            quint32 col;
            Proto *p;
            quint32 count;
        };
        std::vector<Piece> pieces;
        for (const auto &[first, p] : placed) {
            if (first >= kMaxColumns) break;
            const quint32 count = std::min<quint32>(p->repeat, kMaxColumns - first);
            if (!p->hasValue() && p->colSpan <= 1 && p->rowSpan <= 1) {
                // an empty cell has the look of its column unless it says otherwise; a run of them to the end of the row is the row's look
                if (!p->styled) continue;
                if (first + count >= kMaxColumns && count >= 64) {
                    if (!run.hasXf && p->xf != 0) {
                        run.hasXf = true;
                        run.xf = p->xf;
                    }
                    continue;
                }
                bool differs = false;
                for (quint32 c = first; c < first + count && !differs; ++c) differs = m_colXf[int(c)] != p->xf;
                if (!differs) continue;
            }
            pieces.push_back({first, p, count});
        }
        if (qint64(m_rowRuns.size()) < m_limits.rowSpecs + 1) m_rowRuns.push_back(run);
        for (qint64 r = 0; r < rowsToMake && !pieces.empty(); ++r) {
            for (const Piece &piece : pieces)
                if (!emit(quint32(rowIndex + r), piece.col, *piece.p, piece.count, quint32(r))) return false;
        }
        if (stopHere) {
            m_stopped = true;
            m_s.partial = true;
        }
        return true;
    }

    // ---- cells

    bool cell(bool covered, quint32 col, Proto *out)
    {
        QXmlStreamReader &xml = *m_xml;
        const QXmlStreamAttributes a = xml.attributes();
        Proto &p = *out;
        p.covered = covered;
        bool ok = false;
        qint64 repeat = attr(a, NS_TABLE, QLatin1String("number-columns-repeated")).toLongLong(&ok);
        if (!ok || repeat < 1) repeat = 1;
        p.repeat = quint32(std::min<qint64>(repeat, 1 << 20));
        const QString styleName = attr(a, NS_TABLE, QLatin1String("style-name"));
        p.validation = attr(a, NS_TABLE, QLatin1String("content-validation-name"));
        if (!p.validation.isEmpty() && !m_m.found.validations.contains(p.validation)) p.validation.clear();
        const quint32 colDefault = m_colXf[int(std::min<quint32>(col, kMaxColumns - 1))];
        p.styled = !styleName.isEmpty();
        p.xf = p.styled ? m_m.xfOf.value(styleName, m_m.xfOf.value(QString())) : colDefault;
        if (!covered) {
            const qint64 cs = attr(a, NS_TABLE, QLatin1String("number-columns-spanned")).toLongLong(), rs = attr(a, NS_TABLE, QLatin1String("number-rows-spanned")).toLongLong();
            p.colSpan = quint32(std::max<qint64>(1, std::min<qint64>(cs, kMaxColumns)));
            p.rowSpan = quint32(std::max<qint64>(1, std::min<qint64>(rs, kMaxRows)));
        }
        const QString formula = attr(a, NS_TABLE, QLatin1String("formula"));
        // (our own attribute holds the model's text of a formula the standard cannot say; a cell another program edited has table:formula too, and that one is read. If the value was changed by
        // another program while jo:formula stayed, we cannot tell: the formula is worked out again from its own text, so the value shown is the formula's.)
        const QString ownFormula = formula.isEmpty() ? attrJo(a, QLatin1String("formula")) : QString();
        const bool hasFormulaAttr = !formula.isEmpty() || !ownFormula.isEmpty();
        const QString valueType = attr(a, NS_OFFICE, QLatin1String("value-type"));
        const QString calcType = attr(a, NS_CALCEXT, QLatin1String("value-type"));
        // the text of the cell, and its runs
        QString text;
        QVector<QString> spanStack;
        QVector<QPair<qsizetype, QString>> spans;
        bool noted = false;
        int paragraphs = 0, depth = 0, skipDepth = 0;
        bool inParagraph = false, tooLong = false;
        int paragraphDepth = 0;
        int linkDepth = 0;
        qsizetype linkStart = 0, linkEnd = -1;   // where the text of the cell's link begins and ends in the cell's text
        // (everything that stands for characters, spaces and tabs and breaks as well as text, goes through these: a text is never made longer than a string may be, so that a few
        // kilobytes of `text:s` cannot stand for gigabytes)
        auto appendText = [&](QStringView part) {
            if (tooLong) return;
            if (qint64(part.size()) > m_limits.stringChars - text.size()) {
                tooLong = true;
                return;
            }
            text += part;
        };
        auto appendFill = [&](QChar c, qint64 n) {
            if (tooLong) return;
            if (n > m_limits.stringChars - text.size()) {
                tooLong = true;
                return;
            }
            text += QString(int(n), c);
        };
        for (;;) {
            if (xml.atEnd()) return damaged();
            const QXmlStreamReader::TokenType t = xml.readNext();
            if (t == QXmlStreamReader::StartElement) {
                ++depth;
                if (++m_depth > kMaxOdsDepth) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file has items inside items more deeply than any real file has."));
                if (skipDepth) continue;
                const QStringView ns = xml.namespaceUri(), name = xml.name();
                if (ns == NS_TEXT) {
                    if (name == QLatin1String("p") || name == QLatin1String("h")) {
                        if (paragraphs++ > 0) appendFill(QLatin1Char('\n'), 1);
                        inParagraph = true;
                        paragraphDepth = depth;
                    } else if (name == QLatin1String("a")) {
                        // (the first link of a cell is the cell's: the model has one address for a cell)
                        const QString href = attr(xml.attributes(), NS_XLINK, QLatin1String("href"));
                        if (!href.isEmpty()) {
                            if (p.link.isEmpty()) {
                                linkDepth = depth;
                                linkStart = text.size();
                                linkEnd = -1;
                                p.link = href;
                                p.linkTip = attr(xml.attributes(), NS_OFFICE, QLatin1String("title"));
                            } else if (href != p.link) {
                                m_linksOver = true;
                            }
                        }
                    } else if (name == QLatin1String("span")) {
                        spanStack.append(attr(xml.attributes(), NS_TEXT, QLatin1String("style-name")));
                        if (spans.size() < 100000) spans.append({text.size(), spanStack.last()});
                    } else if (name == QLatin1String("s")) {
                        bool good = false;
                        const int n = attr(xml.attributes(), NS_TEXT, QLatin1String("c")).toInt(&good);
                        appendFill(QLatin1Char(' '), good ? std::max(1, n) : 1);
                    } else if (name == QLatin1String("tab")) {
                        appendFill(QLatin1Char('\t'), 1);
                    } else if (name == QLatin1String("line-break")) {
                        appendFill(QLatin1Char('\n'), 1);
                    } else if (name == QLatin1String("note") || name == QLatin1String("note-body")) {
                        skipDepth = depth;
                    }
                } else if (ns == NS_OFFICE && name == QLatin1String("annotation")) {
                    if (!readAnnotation(xml.attributes(), &noted)) return false;
                    --depth;
                } else if (ns == NS_DRAW) {
                    // (a shape anchored to the cell: kept whole, and read with the sheet's other shapes)
                    if (!captureShape(true, m_cellRow, m_cellCol)) return false;
                    --depth;
                } else {
                    skipDepth = depth;   // (a note, or anything else in the cell is not read)
                }
            } else if (t == QXmlStreamReader::EndElement) {
                --m_depth;
                if (depth == 0) break;
                if (skipDepth) {
                    if (depth == skipDepth) skipDepth = 0;
                } else if (xml.namespaceUri() == NS_TEXT) {
                    if (xml.name() == QLatin1String("span") && !spanStack.isEmpty()) {
                        spanStack.removeLast();
                        if (spans.size() < 100000) spans.append({text.size(), spanStack.isEmpty() ? QString() : spanStack.last()});
                    } else if ((xml.name() == QLatin1String("p") || xml.name() == QLatin1String("h")) && depth == paragraphDepth) {
                        inParagraph = false;
                    } else if (xml.name() == QLatin1String("a") && linkDepth > 0 && depth == linkDepth) {
                        linkEnd = text.size();
                        linkDepth = 0;
                    }
                }
                --depth;
            } else if (t == QXmlStreamReader::Characters) {
                if (!skipDepth && inParagraph && !tooLong) {
                    appendText(xml.text());
                }
            } else if (t == QXmlStreamReader::DTD || t == QXmlStreamReader::EntityReference) {
                return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The file begins with instructions that this program does not allow, so it can't be read."));
            }
        }
        m_s.stats.longestString = std::max<qint64>(m_s.stats.longestString, text.size());
        if (!p.link.isEmpty()) {
            // (the model links a whole cell: a link around nothing, or around a part of the text, is not what it holds)
            const QStringView linked = QStringView(text).mid(linkStart, linkEnd < 0 ? -1 : linkEnd - linkStart).trimmed();
            if (linked.isEmpty() || linked != QStringView(text).trimmed()) m_linksChanged = true;
        }
        if (tooLong) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "A text in this file is longer than any real file's."));
        // ---- the value
        auto number = [&](const QString &v, double *x) {
            bool good = false;
            *x = v.toDouble(&good);
            return good;
        };
        if (calcType == QLatin1String("error")) {
            p.type = CellType::Error;
            bool known = false;
            CellError e = errorFromText(text.trimmed(), &known);
            if (!known) e = CellError::Value;   // (an error the model does not name, such as another program's Err:509, is a #VALUE!)
            p.number = double(int(e));
        } else if (valueType == QLatin1String("float") || valueType == QLatin1String("percentage") || valueType == QLatin1String("currency")) {
            double v = 0;
            if (number(attr(a, NS_OFFICE, QLatin1String("value")), &v)) {
                if (std::isfinite(v)) {
                    p.type = CellType::Number;
                    // (a number shown as a date counts days from the document's null date: the model counts from its own, so the date is the same date)
                    p.number = m_m.nullShift != 0 && m_m.dateXf.contains(p.xf) ? v + m_m.nullShift : v;
                } else {
                    p.type = CellType::Error;
                    p.number = double(int(CellError::Num));
                }
            }
        } else if (valueType == QLatin1String("date")) {
            double serial = 0;
            if (dateSerialFrom(attr(a, NS_OFFICE, QLatin1String("date-value")), m_m.epoch, &serial)) {
                p.type = CellType::Number;
                p.number = serial;
            } else {
                p.type = CellType::InlineString;
                p.text = attr(a, NS_OFFICE, QLatin1String("date-value"));
            }
        } else if (valueType == QLatin1String("time")) {
            static const QRegularExpression re(QStringLiteral("^(-)?P(?:([0-9]+)D)?(?:T(?:([0-9]+)H)?(?:([0-9]+)M)?(?:([0-9]+(?:\\.[0-9]*)?)S)?)?$"));
            const QRegularExpressionMatch m = re.match(attr(a, NS_OFFICE, QLatin1String("time-value")));
            if (m.hasMatch()) {
                const double days = m.captured(2).toDouble(), h = m.captured(3).toDouble(), mi = m.captured(4).toDouble(), s = m.captured(5).toDouble();
                p.type = CellType::Number;
                p.number = (m.captured(1).isEmpty() ? 1 : -1) * (days + h / 24 + mi / 1440 + s / 86400);
            }
        } else if (valueType == QLatin1String("boolean")) {
            const QString v = attr(a, NS_OFFICE, QLatin1String("boolean-value"));
            p.type = CellType::Bool;
            p.number = v == QLatin1String("true") ? 1 : 0;
        } else if (valueType == QLatin1String("string") || (valueType.isEmpty() && !text.isEmpty())) {
            p.type = CellType::InlineString;
            p.text = hasAttr(a, NS_OFFICE, QLatin1String("string-value")) ? attr(a, NS_OFFICE, QLatin1String("string-value")) : text;
            if (p.text.size() > m_limits.stringChars) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "A text in this file is longer than any real file's."));
            if (p.text.isEmpty() && !hasFormulaAttr) p.type = CellType::Empty;
            else if (hasFormulaAttr) p.type = CellType::FormulaString;
            // (the runs of formatting inside the text, if it is the text of the cell)
            if (!hasAttr(a, NS_OFFICE, QLatin1String("string-value"))) p.spans = spans;
        }
        if (p.text.size() > m_limits.stringChars) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "A text in this file is longer than any real file's."));
        // ---- the formula
        if (hasFormulaAttr) {
            bool good = false;
            const std::function<int(const QString &)> links = [this](const QString &address) { return m_m.linkNumber(address); };
            const QString converted = formula.isEmpty() ? (ownFormula.size() <= m_limits.formulaChars ? ownFormulaToText(ownFormula, &good, &m_m.renames) : QString()) : odfFormulaToText(formula, &good, &m_m.renames, &links);
            if (good && qint64(converted.size()) <= m_limits.formulaChars) {
                p.hasFormula = true;
                p.formula = converted;
                if (p.type == CellType::InlineString) p.type = CellType::FormulaString;
                if (p.type == CellType::Empty && valueType == QLatin1String("string")) p.type = CellType::FormulaString;
                // (the block of an array: the standard's attributes, or ours beside jo:formula, which the standard's form has no place for)
                const bool own = formula.isEmpty();
                p.matrixCols = quint32(std::max<qint64>(0, attr(a, own ? NS_JO : NS_TABLE, QLatin1String(own ? "matrix-columns" : "number-matrix-columns-spanned")).toLongLong()));
                p.matrixRows = quint32(std::max<qint64>(0, attr(a, own ? NS_JO : NS_TABLE, QLatin1String(own ? "matrix-rows" : "number-matrix-rows-spanned")).toLongLong()));
                if (attrJo(a, QLatin1String("spill")) == QLatin1String("true")) {
                    // (a spill whose block is one cell has no array attributes of the standard)
                    if (p.matrixCols == 0 || p.matrixRows == 0) p.matrixCols = p.matrixRows = 1;
                    // (the blocks of all the marked spills of a sheet are held to what the engine marks for one: past that the formula is a fixed array, and the sheet says so)
                    const qint64 area = qint64(p.matrixCols) * qint64(p.matrixRows);
                    if (m_spillCells + area <= kMaxSpillCells) {
                        m_spillCells += area;
                        p.spill = true;
                    } else {
                        m_spillsOver = true;
                    }
                }
            } else {
                p.formulaFailed = true;
                ++m_s.stats.unreadFormulas;
            }
        }
        return true;
    }

    // ---- making cells

    // The place a link names inside the workbook ("#Sheet2.B5", "#$'My Sheet'.A1:.B2", a defined name) as the .xlsx form writes it ("Sheet2!B5").
    QString placeOf(const QString &text) const
    {
        QString sheet;
        CellRange r;
        if (!odsParseRange(text, &sheet, &r)) return text;
        const QString renamed = m_m.renames.value(sheet, sheet);
        const QString ref = r.cellCount() == 1 ? cellName(r.row1, r.col1) : rangeName(r);
        return sheet.isEmpty() ? ref : quoteSheetName(renamed) + QLatin1Char('!') + ref;
    }

    void addLink(quint32 row, quint32 col, const Proto &p)
    {
        if (m_s.links.size() >= kMaxLinks || p.link.size() > kMaxLinkTarget) {
            m_linksOver = true;
            return;
        }
        LinkSpec l;
        l.range.row1 = l.range.row2 = row;
        l.range.col1 = l.range.col2 = col;
        l.range.valid = true;
        if (p.link.startsWith(QLatin1Char('#'))) l.location = placeOf(p.link.mid(1));
        else l.target = odsLinkToModel(p.link);
        l.tip = p.linkTip.left(kMaxLinkText);
        m_s.links.push_back(std::move(l));
    }

    bool add(quint32 row, quint32 col, Cell c, qint64 extra)
    {
        if (++m_cells > m_limits.cellsPerSheet) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The sheet has more cells than any real file has."));
        m_held += 32 + extra;
        if (m_held > m_limits.sheetBytes) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The sheet is larger than any real file's."));
        m_s.cells.add(row, col, c);
        m_s.extentRows = std::max(m_s.extentRows, row + 1);
        m_s.extentCols = std::max(m_s.extentCols, col + 1);
        if (m_progress && m_cells % 4096 == 0 && !m_progress(m_cells)) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The read was stopped."));
        return true;
    }

    qint32 richFontIndex(const FontSpec &f)
    {
        for (int i = 0; i < m_s.richFonts.size(); ++i) {
            const FontSpec &g = m_s.richFonts[i];
            if (g.name == f.name && g.size == f.size && g.bold == f.bold && g.italic == f.italic && g.strike == f.strike && g.underline == f.underline && g.vertAlign == f.vertAlign
                && g.color.kind == f.color.kind && g.color.rgb == f.color.rgb)
                return i;
        }
        m_s.richFonts.append(f);
        return qint32(m_s.richFonts.size() - 1);
    }

    // The text of a prototype in the sheet's texts (once, however many cells it makes), with the runs of formatting it has.
    void putText(Proto *p)
    {
        if (p->textIndex >= 0) return;
        p->textIndex = qint32(m_s.texts.size());
        m_s.texts.append(p->text);
        m_s.stats.longestString = std::max<qint64>(m_s.stats.longestString, p->text.size());
        if (p->spans.isEmpty()) return;
        // the runs: the font of each stretch of the text, if it differs from the cell's
        const ods::StyleStore &store = m_m.found.store;
        RichRuns runs;
        bool differs = false;
        const ods::Props cellProps = store.resolve(QStringLiteral("table-cell"), m_m.nameOfXf.value(p->xf));
        const FontSpec cellFont = store.fontOf(cellProps);
        if (p->spans.first().first > 0) runs.append({0, RichRun::kCellFont});
        for (const auto &span : std::as_const(p->spans)) {
            RichRun r;
            r.start = quint32(span.first);
            if (span.second.isEmpty()) {
                r.font = RichRun::kCellFont;
            } else {
                ods::Props merged = cellProps;
                const ods::Props sp = store.resolve(QStringLiteral("text"), span.second);
                for (auto it = sp.cbegin(); it != sp.cend(); ++it) merged.insert(it.key(), it.value());
                const FontSpec f = store.fontOf(merged);
                if (f.name == cellFont.name && f.size == cellFont.size && f.bold == cellFont.bold && f.italic == cellFont.italic && f.strike == cellFont.strike && f.underline == cellFont.underline
                    && f.vertAlign == cellFont.vertAlign && f.color.rgb == cellFont.color.rgb && f.color.kind == cellFont.color.kind) {
                    r.font = RichRun::kCellFont;
                } else {
                    r.font = quint32(richFontIndex(f));
                    differs = true;
                }
            }
            if (!runs.isEmpty() && runs.last().start == r.start) runs.last() = r;
            else runs.append(r);
        }
        if (differs && m_s.richTexts.size() < 200000) m_s.richTexts.insert(p->textIndex, runs);
    }

    // The cells a prototype makes in a row: `count` of them from `col` (its repeats), in the row `row`, which is the `rowCopy`-th copy of a repeated row.
    bool emit(quint32 row, quint32 col, Proto &p, quint32 count, quint32 rowCopy)
    {
        for (quint32 k = 0; k < count; ++k) {
            Cell c;
            c.style = p.styled ? p.xf : m_colXf[int(std::min<quint32>(col + k, kMaxColumns - 1))];
            qint64 extra = 0;
            switch (p.type) {
            case CellType::InlineString:
            case CellType::FormulaString: {
                const bool first = p.textIndex < 0;
                putText(&p);
                c.type = p.type;
                c.number = double(p.textIndex);
                if (first) extra = 32 + p.text.size() * 2;
                break;
            }
            case CellType::Empty: break;
            default:
                c.type = p.type;
                c.number = p.number;
                break;
            }
            if (p.hasFormula) {
                c.flags |= HasFormula;
                const quint32 copy = rowCopy + k;
                if (p.formulaTextIndex < 0) {
                    p.formulaTextIndex = qint32(m_s.formulaTexts.size());
                    m_s.formulaTexts.append(p.formula);
                    m_s.stats.longestFormula = std::max<qint64>(m_s.stats.longestFormula, p.formula.size());
                }
                Formula f;
                f.text = p.formulaTextIndex;
                f.dRow = qint32(rowCopy);
                f.dCol = qint32(k);
                if (p.matrixCols > 0 && p.matrixRows > 0 && k == 0 && rowCopy == 0) {
                    c.flags |= p.spill ? SpillFormula : ArrayFormula;
                    CellRange range;
                    range.row1 = row;
                    range.col1 = col;
                    range.row2 = std::min<quint32>(row + p.matrixRows - 1, kMaxRows - 1);
                    range.col2 = std::min<quint32>(col + p.matrixCols - 1, kMaxColumns - 1);
                    range.valid = true;
                    m_s.ranges.append(range);
                    f.range = qint32(m_s.ranges.size() - 1);
                } else if (copy > 0) {
                    c.flags |= SharedFormula;
                }
                m_s.formulas.append(f);
                c.formula = qint32(m_s.formulas.size() - 1);
                ++m_s.formulaCells;
                if (c.type != CellType::Empty) ++m_s.storedResults;
                extra += 48;
            }
            if (!add(row, col + k, c, extra)) return false;
            if (!p.link.isEmpty() && !p.covered && c.type != CellType::Empty) addLink(row, col + k, p);
            // a merged cell: for each of its copies (the copies of a row, and the repeats in a row); the copies of a cell that spans more than one place are placed one span apart, so that none overlaps another
            if ((p.colSpan > 1 || p.rowSpan > 1) && k % p.colSpan == 0 && rowCopy % p.rowSpan == 0 && !p.covered) {
                CellRange r;
                r.row1 = row;
                r.col1 = col + k;
                r.row2 = std::min<quint32>(row + p.rowSpan - 1, kMaxRows - 1);
                r.col2 = std::min<quint32>(col + k + p.colSpan - 1, kMaxColumns - 1);
                r.valid = true;
                ++m_s.mergeCount;
                if (m_s.merges.size() < m_limits.merges) m_s.merges.append(r);
            }
        }
        return true;
    }

    // ---- the end of the sheet

    void finish()
    {
        m_s.cells.finish();
        // columns: the width most of them have is the sheet's, the others have their own
        {
            QHash<qint64, qint64> widths;
            for (const ColRun &r : m_colRuns) widths[qint64(std::llround(widthOf(r) * 100))] += r.count;
            qint64 best = -1, bestCount = 0;
            for (auto it = widths.cbegin(); it != widths.cend(); ++it)
                if (it.value() > bestCount) {
                    bestCount = it.value();
                    best = it.key();
                }
            const double defaultPt = best >= 0 ? double(best) / 100 : -1;
            if (defaultPt > 0) m_s.format.defaultColWidth = defaultPt * 96.0 / 72.0 / m_m.maxDigitWidth;
            for (const ColRun &r : m_colRuns) {
                const double w = widthOf(r);
                const bool differs = w > 0 && std::abs(w - defaultPt) > 0.01;
                if (!differs && !r.hidden && r.xf == 0 && !r.zeroWidth) continue;
                ColumnSpan span;
                span.first = r.first;
                span.last = r.first + r.count - 1;
                span.hidden = r.hidden;
                span.style = r.xf;
                if (r.zeroWidth) {
                    // (ours: a column of no width, written with the sheet's width because the standard's width is a positive length)
                    span.width = 0;
                    span.customWidth = true;
                } else if (w > 0) {
                    span.width = w * 96.0 / 72.0 / m_m.maxDigitWidth;
                    span.customWidth = true;
                } else if (r.hidden && hasZeroWidth(r)) {
                    // (a column hidden by a width of nothing is a column with that width: the form of the other format)
                    span.width = 0;
                    span.customWidth = true;
                }
                if (!m_s.columns.isEmpty()) {
                    ColumnSpan &last = m_s.columns.last();
                    if (last.last + 1 == span.first && last.hidden == span.hidden && last.style == span.style && last.width == span.width && last.customWidth == span.customWidth) {
                        last.last = span.last;
                        continue;
                    }
                }
                m_s.columns.append(span);
            }
        }
        // rows: the height most have is the sheet's
        {
            QHash<qint64, qint64> heights;
            for (const RowRun &r : m_rowRuns) heights[qint64(std::llround(heightOf(r) * 100))] += r.count;
            qint64 best = -1, bestCount = 0;
            for (auto it = heights.cbegin(); it != heights.cend(); ++it)
                if (it.value() > bestCount && it.key() > 0) {
                    bestCount = it.value();
                    best = it.key();
                }
            const double defaultPt = best > 0 ? double(best) / 100 : 12.816;   // (the standard's own default: 0.178 inch)
            m_s.format.defaultRowHeight = defaultPt;
            for (const RowRun &r : m_rowRuns) {
                const double h = heightOf(r);
                const bool differs = h > 0 && std::abs(h - defaultPt) > 0.01;
                if (!differs && !r.hidden && !(r.hasXf && r.xf != 0)) continue;
                for (quint32 k = 0; k < r.count; ++k) {
                    if (qint64(m_s.rowSpecs.size()) >= m_limits.rowSpecs) {
                        fail(QCoreApplication::translate("jp::office::sheet::Ods", "The sheet has more rows set apart than any real file has."));
                        break;
                    }
                    RowSpec spec;
                    spec.row = r.first + k;
                    spec.hidden = r.hidden;
                    spec.filtered = r.hidden && r.byFilter;   // (a row the filter hid; one hidden by hand has `hand` set below)
                    if (h > 0) {
                        spec.height = h;
                        spec.customHeight = !optimalHeight(r);
                    }
                    if (r.hasXf && r.xf != 0) {
                        spec.customFormat = true;
                        spec.style = r.xf;
                    }
                    m_s.rowSpecs.append(spec);
                }
            }
        }
        // (a row the file says a filter hid, inside a filter that has conditions, was hidden by the filter; a row hidden by hand stays so)
        if (m_s.autoFilter.valid() && m_s.autoFilter.active()) {
            const AutoFilter &f = m_s.autoFilter;
            for (RowSpec &spec : m_s.rowSpecs)
                if (spec.hidden && spec.row > f.ref.row1 && spec.row <= f.ref.row2) {
                    spec.hand = !spec.filtered;
                }
        }
        // (outside a filter's rows nothing is filtered)
        for (RowSpec &spec : m_s.rowSpecs)
            if (spec.filtered && !(m_s.autoFilter.valid() && m_s.autoFilter.active() && spec.row > m_s.autoFilter.ref.row1 && spec.row <= m_s.autoFilter.ref.row2)) {
                spec.filtered = false;
                spec.hand = true;
            }
        if (m_s.extentRows > 0) {
            m_s.dimension.row1 = 0;
            m_s.dimension.col1 = 0;
            m_s.dimension.row2 = m_s.extentRows - 1;
            m_s.dimension.col2 = m_s.extentCols - 1;
            m_s.dimension.valid = true;
        }
        m_s.isProtected = m_m.shapes[m_index].isProtected;
        m_s.tabColor = m_m.shapes[m_index].tabColor;
        m_s.view.rightToLeft = m_m.shapes[m_index].rightToLeft;
        view();
        notes();
        validations();
        conditionalRules();
        drawing();
        m_s.stats.heldBytes = m_held;
        m_s.stats.xmlBytes = 0;
    }

    // Where the columns and rows read so far are (in points).
    odsdraw::Grid gridNow() const
    {
        const double defaultCol = m_s.format.defaultColWidth > 0 ? m_s.format.defaultColWidth * m_m.maxDigitWidth * 72.0 / 96.0 : 64.0;
        const double defaultRow = m_s.format.defaultRowHeight > 0 ? m_s.format.defaultRowHeight : 15.0;
        QVector<odsdraw::Grid::Run> cols, rows;
        for (const ColRun &r : m_colRuns) {
            const double w = widthOf(r);
            cols.append({r.first, r.first + r.count - 1, r.hidden || r.zeroWidth ? 0.0 : (w > 0 ? w : defaultCol)});
        }
        for (const RowRun &r : m_rowRuns) {
            const double h = heightOf(r);
            rows.append({r.first, r.first + r.count - 1, r.hidden ? 0.0 : (h > 0 ? h : defaultRow)});
        }
        return odsdraw::Grid(cols, defaultCol, rows, defaultRow);
    }

    // The cells that name a rule of data validation, as ranges: one that goes on in the next row with the same columns, or in the next columns of the same rows, is one range.
    struct ValidatedRanges {
        QString name;
        QVector<CellRange> ranges;
        QHash<quint64, qsizetype> byColumns;   // the latest range of each pair of first and last column
        qsizetype last = -1;
    };
    void addValidated(const QString &name, quint32 row1, quint32 row2, quint32 col1, quint32 col2)
    {
        auto at = m_validatedAt.constFind(name);
        if (at == m_validatedAt.cend()) {
            at = m_validatedAt.insert(name, m_validated.size());
            m_validated.push_back(ValidatedRanges());
            m_validated.back().name = name;
        }
        ValidatedRanges &v = m_validated[*at];
        const quint64 key = (quint64(col1) << 32) | col2;
        const auto above = v.byColumns.constFind(key);
        if (above != v.byColumns.cend() && v.ranges[*above].row2 + 1 == row1) {
            v.ranges[*above].row2 = row2;
            return;
        }
        if (v.last >= 0) {
            CellRange &r = v.ranges[v.last];
            if (r.row1 == row1 && r.row2 == row2 && r.col2 + 1 == col1) {
                v.byColumns.remove((quint64(r.col1) << 32) | r.col2);
                r.col2 = col2;
                v.byColumns.insert((quint64(r.col1) << 32) | r.col2, v.last);
                return;
            }
        }
        if (m_validatedRanges >= m_limits.validationRanges) {   // (across all the rules: the most the rules a sheet keeps could have)
            m_validationsOver = true;
            return;
        }
        ++m_validatedRanges;
        CellRange r;
        r.row1 = row1;
        r.row2 = row2;
        r.col1 = col1;
        r.col2 = col2;
        r.valid = true;
        v.ranges.push_back(r);
        v.last = v.ranges.size() - 1;
        v.byColumns.insert(key, v.last);
    }

    // The rules of the sheet: each rule the cells name, with the ranges they make (at most as many to a rule as the .xlsx reader keeps; a rule with more is made again for the rest), what the
    // model cannot hold left out, and said.
    void validations()
    {
        const std::function<int(const QString &)> links = [this](const QString &address) { return m_m.linkNumber(address); };
        const OdsFormulaIn convert = [&](const QString &text, QString *out) {
            bool good = false;
            const QString converted = odfFormulaToText(text, &good, &m_m.renames, &links);
            if (!good || qint64(converted.size()) > m_limits.formulaChars) return false;
            *out = converted;
            return true;
        };
        for (const ValidatedRanges &v : std::as_const(m_validated)) {
            const OdsRule &rule = m_m.found.validations.value(v.name);
            Validation model;
            bool cut = false;
            const bool held = odsRuleToValidation(rule, convert, &model, &cut);
            {
                QMutexLocker locker(&m_m.lock);
                if (!held) m_m.validationsUnheld.insert(v.name);
                else if (cut) m_m.validationsCut.insert(v.name);
            }
            if (!held) continue;
            // (the references of the condition are counted from the rule's base cell; the model counts them from the first cell of the first range)
            quint32 baseRow = 0, baseCol = 0;
            bool hasBase = false;
            {
                const qsizetype dot = rule.baseCell.lastIndexOf(QLatin1Char('.'));
                hasBase = odfCellOf(dot >= 0 ? rule.baseCell.mid(dot + 1) : rule.baseCell, &baseRow, &baseCol);
            }
            for (qsizetype from = 0; from < v.ranges.size(); from += kMaxValidationRanges) {
                // (what the rules hold counts against the sheet's bytes, as its cells do)
                m_held += 64 + 2 * (model.formula1.size() + model.formula2.size() + model.prompt.size() + model.error.size() + model.promptTitle.size() + model.errorTitle.size()) + 32 * qint64(std::min<qsizetype>(kMaxValidationRanges, v.ranges.size() - from));
                if (m_s.validations.size() >= kMaxValidations || m_held > m_limits.sheetBytes) {
                    m_validationsOver = true;
                    break;
                }
                Validation one = model;
                one.ranges = v.ranges.mid(from, kMaxValidationRanges);
                if (hasBase) moveRuleFormulas(&one, qint32(one.ranges[0].row1) - qint32(baseRow), qint32(one.ranges[0].col1) - qint32(baseCol));
                m_s.validations.append(one);
            }
        }
        // (what was left out is told at open, once for the workbook: OdsBook::changed)
        if (m_validationsOver || m_m.found.validationsOver > 0) {
            QMutexLocker locker(&m_m.lock);
            m_m.validationsOver = true;
        }
    }

    // The boxes of the notes read, now that the sizes of the columns and rows are known, and what was left out of them said.
    void notes()
    {
        // (a sheet read only as far as a row has its notes but no boxes: its row heights are not all known)
        if (!m_s.importedNotes.isEmpty() && !m_s.partial) {
            const odsdraw::Grid grid = gridNow();
            for (qsizetype i = 0; i < m_s.importedNotes.size(); ++i) {
                ImportedNote &n = m_s.importedNotes[i];
                const NoteRaw &raw = m_noteRaw[size_t(i)];
                if (raw.ok) n.box = noteBoxFromOds(raw.x, raw.y, raw.w, raw.h, n.row, n.col, grid);
            }
        }
        if (m_threadsOver) m_s.notKept << QCoreApplication::translate("jp::office::sheet::Ods", "Only the first %1 comments of a conversation on a cell are kept.").arg(jp::systemLocale().toString(qint64(kMaxThreadComments)));
        if (m_spillsOver) m_s.notKept << QCoreApplication::translate("jp::office::sheet::Ods", "Formulas that fill a block past the first %1 cells of a sheet are kept as fixed arrays.").arg(jp::systemLocale().toString(kMaxSpillCells));
        if (m_notesOver) m_s.notKept << QCoreApplication::translate("jp::office::sheet::Ods", "Only the first %1 notes on a sheet are kept.").arg(jp::systemLocale().toString(qint64(kMaxNotes)));
        const int cut = int(qMin(m_notesCut, qint64(1000000000)));
        if (cut > 0) m_s.notKept << QCoreApplication::translate("jp::office::sheet::Ods", "%n note(s) cut to %1 characters", nullptr, cut).arg(jp::systemLocale().toString(qint64(kMaxOdsNoteChars)));
    }

    // The form controls the shapes place (odsforms.h), and what of them was left out.
    void controls()
    {
        QStringList left;
        m_s.importedControls = odsPlaceControls(m_shapes, m_forms, gridNow(), &left);
        if (m_formsOver) left << QCoreApplication::translate("jp::office::sheet::Ods", "form controls past the %1 a sheet may have").arg(jp::systemLocale().toString(qint64(kMaxFormControls)));
        if (m_formsDeep) left << QCoreApplication::translate("jp::office::sheet::Ods", "forms inside more than %1 other forms").arg(kMaxFormNesting);
        if (m_formsUnread > 0) left << QCoreApplication::translate("jp::office::sheet::Ods", "links of form controls to cells that could not be read");
        if (m_labelsCut > 0) left << QCoreApplication::translate("jp::office::sheet::Ods", "labels of form controls cut to %1 characters").arg(jp::systemLocale().toString(qint64(kMaxControlLabel)));
        if (m_namesCut > 0) left << QCoreApplication::translate("jp::office::sheet::Ods", "names of form controls cut to %1 characters").arg(jp::systemLocale().toString(qint64(kMaxControlName)));
        if (m_formsTwice > 0) left << QCoreApplication::translate("jp::office::sheet::Ods", "form controls that share an id with an earlier control (only the first is kept)");
        for (const QString &note : std::as_const(left)) m_s.notKept << note;
    }

    // The drawing objects of the sheet, from the shapes kept, now that the sizes of its columns and rows are known (a sheet read only as far as a row has no drawing: its rows are not all read).
    void drawing()
    {
        if (m_s.partial) return;
        if (!m_forms.isEmpty() || m_formsOver || m_formsDeep) controls();
        if (m_shapes.isEmpty() && !m_shapesOver) return;
        const odsdraw::Grid grid = gridNow();
        odsdraw::Budget budget;
        {
            QMutexLocker locker(&m_m.lock);
            for (int i = 0; i < m_m.drawnObjects.size(); ++i)
                if (i != m_index) {
                    budget.objects += m_m.drawnObjects[i];
                    budget.pictureBytes += m_m.drawnBytes[i];
                    budget.charts += m_m.drawnCharts[i];
                    budget.formulas += m_m.drawnFormulas[i];
                    budget.formulaBytes += m_m.drawnFormulaBytes[i];
                    budget.oleObjects += m_m.drawnOle[i];
                    budget.oleBytes += m_m.drawnOleBytes[i];
                    budget.oleBinary += m_m.drawnOleBinary[i];
                }
        }
        const qint64 objectsBefore = budget.objects.load(), bytesBefore = budget.pictureBytes.load(), chartsBefore = budget.charts.load(), formulasBefore = budget.formulas.load(), formulaBytesBefore = budget.formulaBytes.load(),
                     oleBefore = budget.oleObjects.load(), oleBytesBefore = budget.oleBytes.load(), oleBinaryBefore = budget.oleBinary.load();
        const odsdraw::StyleLookup styles = [this](const QString &family, const QString &name) { return m_m.found.store.resolve(family, name); };
        const std::function<QByteArray(const QString &)> parts = [this](const QString &name) {
            if (!m_m.package) return QByteArray();
            QMutexLocker locker(&m_m.lock);
            const QString part = QLatin1Char('/') + name;
            if (!m_m.package->hasPart(part) || m_m.package->partSize(part) > odsdraw::kMaxPictureBytes) return QByteArray();
            ++odsdraw::testHooks().pictureReads;
            return m_m.package->part(part);
        };
        const odsdraw::PartPeek peek = [this](const QString &name, qint64 *size) {
            *size = -1;
            if (!m_m.package) return QByteArray();
            QMutexLocker locker(&m_m.lock);
            const QString part = QLatin1Char('/') + name;
            if (!m_m.package->hasPart(part)) return QByteArray();
            *size = m_m.package->partSize(part);
            const std::unique_ptr<QIODevice> stream = m_m.package->openPart(part);
            return stream && stream->isOpen() ? stream->read(4096) : QByteArray();
        };
        // (a chart's document: its styles are read as the spreadsheet's are, and it is made into a chart part)
        const odsdraw::ChartMaker charts = [this](const QByteArray &content, QByteArray *part, QString *error, QStringList *notes) {
            ods::StyleStore store;
            if (!odschart::parseStyles(content, m_limits, &store, error)) return false;
            jp::office::Chart chart;
            if (!odschart::chartFromOdf(content, store, &m_m.renames, &chart, error, notes)) return false;
            chart.dateSystem = m_m.dateSystem;
            *part = jp::office::writeChartPart(chart, false);   // (as the file has it: no look it did not give)
            return !part->isEmpty();
        };
        // (the other embedded objects: the package's parts as the file names them, each read once)
        ole::OdfSource source;
        if (m_m.package) {
            source.names = [this] {
                QMutexLocker locker(&m_m.lock);
                QStringList names;
                for (const QString &n : m_m.package->partNames()) names << (n.startsWith(QLatin1Char('/')) ? n.mid(1) : n);
                return names;
            };
            source.size = [this](const QString &name) {
                QMutexLocker locker(&m_m.lock);
                return m_m.package->partSize(QLatin1Char('/') + name);
            };
            source.bytes = [this](const QString &name) {
                ++ole::odfObjectTestHooks().inflatedParts;
                QMutexLocker locker(&m_m.lock);
                return m_m.package->part(QLatin1Char('/') + name);
            };
            source.head = [this](const QString &name) {
                QMutexLocker locker(&m_m.lock);
                return peekPart(*m_m.package, QLatin1Char('/') + name);
            };
            source.types = m_m.manifestTypes;
        }
        ole::OdfObjectReader objectReader(source);
        odsdraw::shapesToDrawing(m_shapes, m_drawCounters, grid, styles, parts, charts, &budget, &m_s.importedDrawing, peek, m_m.package ? &objectReader : nullptr);
        if (m_shapesOver) m_s.importedDrawing.notRead << QCoreApplication::translate("jp::office::sheet::Ods", "drawing objects past the %1 a sheet may have").arg(kMaxDrawingAnchors);
        {
            QMutexLocker locker(&m_m.lock);
            if (m_index < m_m.drawnObjects.size()) {
                m_m.drawnObjects[m_index] = budget.objects.load() - objectsBefore;
                m_m.drawnBytes[m_index] = budget.pictureBytes.load() - bytesBefore;
                m_m.drawnCharts[m_index] = budget.charts.load() - chartsBefore;
                m_m.drawnFormulas[m_index] = budget.formulas.load() - formulasBefore;
                m_m.drawnFormulaBytes[m_index] = budget.formulaBytes.load() - formulaBytesBefore;
                m_m.drawnOle[m_index] = budget.oleObjects.load() - oleBefore;
                m_m.drawnOleBytes[m_index] = budget.oleBytes.load() - oleBytesBefore;
                m_m.drawnOleBinary[m_index] = budget.oleBinary.load() - oleBinaryBefore;
            }
        }
        m_s.importedDrawing.notRead.removeDuplicates();
        for (const QString &note : std::as_const(m_s.importedDrawing.notRead)) m_s.notKept << note;
        m_shapes.clear();
    }

    double widthOf(const ColRun &r) const
    {
        double pt = -1;
        const ods::Props p = m_m.found.store.resolve(QStringLiteral("table-column"), r.style);
        if (ods::lengthPoints(p.value(QStringLiteral("col:style:column-width")), &pt) && pt > 0) return std::min(pt, odsdraw::kMaxSizePoints);
        return -1;
    }

    bool hasZeroWidth(const ColRun &r) const
    {
        double pt = -1;
        const ods::Props p = m_m.found.store.resolve(QStringLiteral("table-column"), r.style);
        return ods::lengthPoints(p.value(QStringLiteral("col:style:column-width")), &pt) && pt == 0;
    }

    double heightOf(const RowRun &r) const
    {
        double pt = -1;
        const ods::Props p = m_m.found.store.resolve(QStringLiteral("table-row"), r.style);
        if (ods::lengthPoints(p.value(QStringLiteral("row:style:row-height")), &pt) && pt > 0) return std::min(pt, odsdraw::kMaxSizePoints);
        return -1;
    }

    bool optimalHeight(const RowRun &r) const
    {
        return m_m.found.store.resolve(QStringLiteral("table-row"), r.style).value(QStringLiteral("row:style:use-optimal-row-height")) == QLatin1String("true");
    }

    // How the sheet was left on the screen, from the settings.
    void view()
    {
        SheetView &v = m_s.view;
        const QHash<QString, QString> items = m_m.found.sheetViews.value(m_m.shapes[m_index].name);
        auto integer = [&](const char *name, qint64 fallback) {
            bool ok = false;
            const qint64 x = items.value(QLatin1String(name)).toLongLong(&ok);
            return ok ? x : fallback;
        };
        v.tabSelected = m_m.found.viewItems.value(QStringLiteral("ActiveTable")) == m_m.shapes[m_index].name;
        const qint64 zoom = integer("ZoomValue", 100);
        v.zoom = int(std::max<qint64>(10, std::min<qint64>(400, zoom)));
        v.activeCol = quint32(std::max<qint64>(0, std::min<qint64>(integer("CursorPositionX", 0), kMaxColumns - 1)));
        v.activeRow = quint32(std::max<qint64>(0, std::min<qint64>(integer("CursorPositionY", 0), kMaxRows - 1)));
        const qint64 left = std::max<qint64>(0, integer("PositionLeft", 0)), top = std::max<qint64>(0, integer("PositionTop", 0));
        v.leftCol = quint32(std::min<qint64>(left, kMaxColumns - 1));
        v.topRow = quint32(std::min<qint64>(top, kMaxRows - 1));
        const bool hFixed = integer("HorizontalSplitMode", 0) == 2, vFixed = integer("VerticalSplitMode", 0) == 2;
        if (hFixed || vFixed) {
            const qint64 cols = hFixed ? std::max<qint64>(0, integer("HorizontalSplitPosition", 0) - left) : 0;
            const qint64 rows = vFixed ? std::max<qint64>(0, integer("VerticalSplitPosition", 0) - top) : 0;
            if (cols > 0 || rows > 0) {
                v.frozen = true;
                v.frozenCols = quint32(std::min<qint64>(cols, kMaxColumns - 1));
                v.frozenRows = quint32(std::min<qint64>(rows, kMaxRows - 1));
                v.paneCol = quint32(std::min<qint64>(std::max<qint64>(integer("PositionRight", left + cols), left + cols), kMaxColumns - 1));
                v.paneRow = quint32(std::min<qint64>(std::max<qint64>(integer("PositionBottom", top + rows), top + rows), kMaxRows - 1));
            }
        }
        // (a split that is not held: the bars are at a place in pixels, and the part that scrolls begins at the cell the right and bottom positions name)
        const bool hSplit = integer("HorizontalSplitMode", 0) == 1, vSplit = integer("VerticalSplitMode", 0) == 1;
        if (!v.frozen && (hSplit || vSplit)) {
            const qint64 wide = hSplit ? std::max<qint64>(0, integer("HorizontalSplitPosition", 0)) : 0, tall = vSplit ? std::max<qint64>(0, integer("VerticalSplitPosition", 0)) : 0;
            if (wide > 0 || tall > 0) {
                v.split = true;
                v.splitX = quint32(std::min<qint64>(wide, 60000) * 15);
                v.splitY = quint32(std::min<qint64>(tall, 60000) * 15);
                v.paneCol = wide > 0 ? quint32(std::min<qint64>(std::max<qint64>(integer("PositionRight", left), left), kMaxColumns - 1)) : v.leftCol;
                v.paneRow = tall > 0 ? quint32(std::min<qint64>(std::max<qint64>(integer("PositionBottom", top), top), kMaxRows - 1)) : v.topRow;
            }
        }
        // (gridlines and headings: the sheet's own, else the view's, as older files have only those)
        auto shown = [&](const QString &name) { return items.value(name, m_m.found.viewItems.value(name)) != QLatin1String("false"); };
        v.showGridLines = shown(QStringLiteral("ShowGrid"));
        v.showHeadings = shown(QStringLiteral("HasColumnRowHeaders"));
        v.showZeros = m_m.found.viewItems.value(QStringLiteral("ShowZeroValues")) != QLatin1String("false");
    }

    const OdsBook::Impl &m_m;
    int m_index;
    Limits m_limits;
    std::function<bool(qint64)> m_progress;
    Sheet &m_s;
    QXmlStreamReader *m_xml = nullptr;
    jp::office::XmlGuardDevice *m_guard = nullptr;
    qint64 m_stopAfter = -1;
    bool m_stopped = false;
    int m_depth = 0;
    quint32 m_nextCol = 0;
    qint64 m_nextRow = 0;
    qint64 m_cells = 0, m_held = 0, m_spillCells = 0;
    bool m_spillsOver = false;
    std::vector<ColRun> m_colRuns;
    std::vector<RowRun> m_rowRuns;
    QVector<quint32> m_colXf;
    std::vector<Proto> m_row;
    // the drawing objects: the shapes of the sheet kept whole, and where the cell is that the one being read is in
    QVector<odsdraw::SheetShape> m_shapes;
    QHash<QString, OdsControl> m_forms;   // the form controls of the sheet by id (at most kMaxFormControls)
    bool m_formsOver = false, m_formsDeep = false;
    qint64 m_formsUnread = 0, m_labelsCut = 0, m_namesCut = 0, m_formsTwice = 0, m_labelChars = 0;
    odsdraw::Counters m_drawCounters;
    bool m_shapesOver = false;
    struct NoteRaw {
        bool ok = false;
        double x = 0, y = 0, w = 0, h = 0;
    };
    std::vector<NoteRaw> m_noteRaw;   // the lengths of each note of m_s.importedNotes
    qint64 m_noteChars = 0, m_notesCut = 0;
    bool m_notesOver = false, m_threadsOver = false;
    std::vector<ValidatedRanges> m_validated;   // by rule, in the order the cells first named them
    QHash<QString, qsizetype> m_validatedAt;
    std::vector<OdsCondFormat> m_condFormats;   // the conditional formats of the sheet, in the order of the file
    qint64 m_condEntries = 0;                   // their entries, counted against the most a sheet keeps
    qint64 m_condPastEntries = 0;               // the entries past the most a sheet keeps (read and left out)
    bool m_validationsOver = false;
    int m_titleRowsDepth = 0, m_titleColsDepth = 0;   // the depth of the group of header rows (columns) being read, or 0
    qint64 m_titleRowFirst = 0;
    quint32 m_titleColFirst = 0;
    bool m_linksOver = false;   // a link past the most a sheet keeps, or a second one in a cell
    bool m_linksChanged = false;   // a link with no text, or around only a part of a cell's text
    bool m_breaksOver = false;     // page breaks past the most a sheet keeps
    QHash<QString, bool> m_rowBreakStyle, m_colBreakStyle;   // by style name: whether it puts a page break before
public:
    bool linksOver() const { return m_linksOver; }
    bool linksChanged() const { return m_linksChanged; }
    bool breaksOver() const { return m_breaksOver; }
private:
    qint64 m_validatedRanges = 0;   // the ranges of all the rules so far
    quint32 m_cellRow = 0, m_cellCol = 0;
    bool m_cellBeyond = false;   // the cell being read is past the last column a sheet has
};

} // namespace

bool OdsBook::readSheet(int index, const Limits &limits, const std::function<bool(qint64)> &progress, qint64 stopAfterRow, qint64 screenRows, Sheet *out) const
{
    *out = Sheet();
    if (index < 0 || index >= m->slices.size()) {
        out->error = QCoreApplication::translate("jp::office::sheet::Ods", "There is no such sheet.");
        return false;
    }
    out->format.defaultRowHeight = 15;
    ++odsdraw::testHooks().sheetReads;
    SheetReader reader(*m, index, limits, progress, stopAfterRow, screenRows, out);
    const bool done = reader.run();
    // (the links of all the sheets are held to one budget, as the .xlsx reader holds them)
    {
        QMutexLocker locker(&m->lock);
        if (reader.linksOver()) m->linksOver = true;
        if (reader.linksChanged()) m->linksChanged = true;
        if (reader.breaksOver()) m->breaksOver = true;
        if (!out->links.empty()) {
            qint64 others = 0;
            for (auto it = m->linkBytes.cbegin(); it != m->linkBytes.cend(); ++it)
                if (it.key() != index) others += it.value();
            qint64 mine = 0;
            QVector<LinkSpec> within;
            for (LinkSpec &link : out->links) {
                const qint64 cost = qint64(link.target.size() + link.location.size() + link.display.size() + link.tip.size()) * 2 + 64;
                if (others + mine + cost > limits.linkBytes) {
                    m->linksOver = true;
                    continue;
                }
                mine += cost;
                within.push_back(std::move(link));
            }
            m->linkBytes[index] = mine;
            out->links = std::move(within);
        }
    }
    // (the formulas that could not be converted are known for a sheet that was read whole; a sheet read again is counted once)
    if (done && !out->partial) {
        QMutexLocker locker(&m->lock);
        if (index < m->unconverted.size()) m->unconverted[index] = out->stats.unreadFormulas;
        if (index < m->mergesLeftOut.size()) m->mergesLeftOut[index] = std::max<qint64>(0, out->mergeCount - qint64(out->merges.size()));
        if (index < m->hasNotes.size()) m->hasNotes[index] = out->importedNotes.isEmpty() ? 0 : 1;
    }
    return done;
}

bool odschart::parseStyles(const QByteArray &content, const Limits &limits, ods::StyleStore *store, QString *error)
{
    Found found;
    DocumentParser parser(&found, limits);
    QBuffer buffer;
    buffer.setData(content);
    buffer.open(QIODevice::ReadOnly);
    if (!parser.parse(&buffer, error)) return false;
    *store = found.store;
    return true;
}

bool OdsBook::mayHaveDrawings(int index) const
{
    if (index < 0 || index >= m->slices.size()) return false;
    const Range r = m->slices[index];
    return QByteArrayView(m->content).mid(r.from, r.to - r.from).indexOf(QByteArrayView("draw:")) >= 0;
}

bool OdsBook::mayHaveNotes(int index) const
{
    if (index < 0 || index >= m->slices.size()) return false;
    {
        // (a sheet that has been read whole knows: its annotations were found as it was read, and a cell's text that says the word is not one)
        QMutexLocker locker(&m->lock);
        if (index < m->hasNotes.size() && m->hasNotes[index] >= 0) return m->hasNotes[index] > 0;
    }
    const Range r = m->slices[index];
    return QByteArrayView(m->content).mid(r.from, r.to - r.from).indexOf(QByteArrayView("annotation")) >= 0;
}

office::PackageProps OdsBook::properties() const
{
    return m->props;
}

QStringList OdsBook::changed() const
{
    QStringList out;
    if (m->propsNotAllRead) out << QCoreApplication::translate("jp::office::sheet::Ods", "document properties that could not be read (the file's list of them is too large or damaged, or a value in it is too long): left out");
    if (m->propsLeftOut > 0)
        out << QCoreApplication::translate("odt", "custom properties that can't be kept (too many, with no name or a name or value that is too long, or with a name this program keeps for itself): %1 left out").arg(m->propsLeftOut);
    if (m->renamedSheets > 0)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "%n sheet name(s), made valid for an .xlsx file", nullptr, m->renamedSheets);
    if (m->droppedNames > 0)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "%n name(s) the program could not convert, which are left out", nullptr, m->droppedNames);
    // (the counts are made before the messages: the tool that gathers the messages for translation does not read a template argument inside the call)
    auto capped = [](qint64 n) { return int(std::min<qint64>(n, 1000000000)); };
    qint64 formulas = 0, merges = 0;
    {
        QMutexLocker locker(&m->lock);
        for (const qint64 n : std::as_const(m->unconverted))
            if (n > 0) formulas += n;
        for (const qint64 n : std::as_const(m->mergesLeftOut)) merges += n;
    }
    const int formulaCount = capped(formulas), mergeCount = capped(merges), settingCount = capped(m->found.settingsLeftOut), partCount = capped(m->found.dataPartsLeftOut);
    if (formulas > 0)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "%n formula(s) the program could not convert, which keep the value the file stored", nullptr, formulaCount);
    if (merges > 0)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "%n merged range(s), past the most a sheet keeps, which are left out", nullptr, mergeCount);
    if (m->found.settingsLeftOut > 0)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "%n setting(s) of cell styles, past the most one style keeps, which are left out", nullptr, settingCount);
    if (m->found.dataPartsLeftOut > 0)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "%n part(s) of number formats, past the most one format keeps, which are left out", nullptr, partCount);
    bool unheld = false, cut = false, over = false;
    {
        QMutexLocker locker(&m->lock);
        unheld = !m->validationsUnheld.isEmpty();
        cut = !m->validationsCut.isEmpty();
        over = m->validationsOver || m->found.validationsOver > 0;
    }
    if (unheld)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "data validation rules this program cannot keep (for example a limit with no number, or a typed list with a comma in an item), which are left out");
    if (over)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "data validation rules after the first %1 on a sheet, or on cells past the most a sheet keeps, which are left out").arg(jp::systemLocale().toString(qint64(kMaxValidations)));
    qint64 condLeft = 0, condPast = 0;
    {
        QMutexLocker locker(&m->lock);
        for (const qint64 n : std::as_const(m->condLeftOut)) condLeft += n;
        for (const qint64 n : std::as_const(m->condPast)) condPast += n;
    }
    if (condLeft > 0)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "conditional format rules this program cannot keep (for example a kind of rule it does not have, a style it cannot find, or a formula it cannot convert), which are left out");
    if (condPast > 0)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "conditional formats beyond the number a sheet can hold, which are left out");
    bool linksOver = false, linksChanged = false, breaksOver = false;
    {
        QMutexLocker locker(&m->lock);
        linksOver = m->linksOver;
        linksChanged = m->linksChanged;
        breaksOver = m->breaksOver;
    }
    if (m->sheetNotPrinted)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "sheets marked not to print, which print in this program");
    for (const bool total : std::as_const(m->scaleTotal))
        if (total) {
            out << QCoreApplication::translate("jp::office::sheet::Ods", "page counts to fit a sheet to in all, which are held as fit to one page wide");
            break;
        }
    if (m->printLeft > 0)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "print ranges this program cannot keep (for example whole rows or columns, or more than the most a sheet keeps), which are left out");
    if (m->found.pages.formattedHeaders || m->found.pages.pageStylesOver > 0)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "page headers and footers this program cannot keep (for example text styles, pictures, or page styles past the most a file keeps), which are left out");
    if (m->filtersUnheld)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "sorts and filters this program cannot keep (for example more than one on a sheet, a range with no filter buttons, or a condition it has no word for), which are left out");
    if (linksOver)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "links past the most a sheet or a workbook keeps, or a second link in one cell, which are left out");
    if (linksChanged)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "links around none or only a part of a cell's text, which link the whole cell (or nothing, for a cell with no text)");
    if (breaksOver)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "page breaks past the most a sheet keeps, which are left out");
    if (cut)
        out << QCoreApplication::translate("jp::office::sheet::Ods", "data validation rules with a message longer than a rule keeps (a title keeps its first %1 characters, a message its first %2), which are cut")
                   .arg(jp::systemLocale().toString(qint64(kMaxValidationTitle)), jp::systemLocale().toString(qint64(kMaxValidationMessage)));
    return out;
}

bool Workbook::openOpenDocument(const QByteArray &given, bool flat, QString *error, const Limits &limits)
{
    *this = Workbook();
    m_limits = limits;
    m_limits.password.clear();
    m_limits.passwordNeed = nullptr;
    m_limits.usedDefaultPassword = nullptr;
    QByteArray file = given;
    bool decrypted = false;
    // (a package with parts protected by a password is read as the package of those parts, plain)
    if (!flat && odfEncrypted(file)) {
        QByteArray plain;
        if (!passwordGate(limits, error, [&](const QString &password) { return decryptOdf(file, password, limits.fileBytes, false, &plain, limits.cancelled); })) {
            *this = Workbook();
            return false;
        }
        file = plain;
        decrypted = true;
    }
    const auto book = OdsBook::open(file, flat, limits, &m_info, &m_shared, &m_styles, error);
    if (!book) {
        *this = Workbook();
        return false;
    }
    m_foreign = book;
    m_protected = decrypted;
    nameBaseParts();
    return true;
}

} // namespace jp::office::sheet
