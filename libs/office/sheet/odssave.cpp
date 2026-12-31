// A workbook written as an OpenDocument spreadsheet (.ods) the way the other spreadsheet program writes one: a package of content.xml (the sheets, with the styles the cells use as
// automatic styles, every property explicit), styles.xml (the default look), settings.xml (the cell each sheet was left on, frozen panes, the zoom), meta.xml, and the manifest.
// Formulas are written in OpenFormula with their results. The content is written as it is made, in pieces, so a large sheet takes the memory its package does and not the memory its
// XML would; a document is never made past the size the reader accepts.

#include "core/papersnap.h"
#include "sheet/oldsave.h"
#include "core/lossnotes.h"
#include "sheet/notes.h"
#include "sheet/odsprint.h"
#include "sheet/odspivot.h"
#include "sheet/odsnotes.h"
#include "sheet/odscondfmt.h"
#include "sheet/odsstyles.h"
#include "sheet/odsvalidation.h"

#include "calc/formula.h"
#include "calc/numfmt.h"
#include "io/zip.h"
#include "odt/odtcommon.h"
#include "sheet/drawing.h"
#include "sheet/entry.h"
#include "office/theme.h"
#include "sheet/odsdraw.h"
#include "sheet/odsformat.h"
#include "sheet/headerfooter.h"
#include "sheet/externalbooks.h"
#include "sheet/foreignbook.h"
#include "sheet/odsformula.h"
#include "sheet/odsforms.h"
#include "sheet/oldsavecommon.h"

#include <array>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QHash>
#include <QMap>
#include <QSet>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <set>
#include <optional>
#include <unordered_map>

namespace jp::office::sheet {

namespace {

std::atomic<qint64> g_coveredWork{0}, g_coveredLookups{0};

// The columns of a row that merged ranges cover, as separate stretches in order: a column is found by halving, never by going through the stretches. Every look at a stretch and every
// question is counted (for a test of cost), here and nowhere else, so that no search can be written beside this one and go uncounted.
class CoveredRuns {
public:
    void set(std::vector<std::pair<quint32, quint32>> stretches)
    {
        std::sort(stretches.begin(), stretches.end());
        m_runs.clear();
        for (const auto &c : stretches) {
            if (!m_runs.empty() && c.first <= m_runs.back().second + 1) m_runs.back().second = std::max(m_runs.back().second, c.second);
            else m_runs.push_back(c);
        }
    }
    const std::vector<std::pair<quint32, quint32>> &runs() const { return m_runs; }
    bool contains(quint32 col) const
    {
        ++g_coveredLookups;
        size_t lo = 0, hi = m_runs.size();   // the first stretch that ends at or after the column
        while (lo < hi) {
            ++g_coveredWork;
            const size_t mid = (lo + hi) / 2;
            if (m_runs[mid].second < col) lo = mid + 1;
            else hi = mid;
        }
        return lo < m_runs.size() && m_runs[lo].first <= col;
    }

private:
    std::vector<std::pair<quint32, quint32>> m_runs;
};

// The XML of the document body as it is made: kept deflated (lightly) in pieces of about a megabyte, so that a very large sheet does not hold its whole XML in memory (the document's
// head is not known until the sheets are done, and must come first), and written out to the file in the same pieces.
class Spool {
public:
    void add(const QByteArray &bytes)
    {
        if (bytes.isEmpty()) return;
        m_raw += bytes.size();
        m_pending += bytes;
        if (m_pending.size() >= (1 << 20)) seal();
    }
    qint64 size() const { return m_raw; }
    // Writes everything to the entry that is being streamed, and lets go of it as it goes.
    void writeTo(jp::ZipWriter *zip)
    {
        seal();
        while (!m_parts.isEmpty()) {
            const QByteArray raw = qUncompress(m_parts.takeFirst());
            zip->write(raw.constData(), raw.size());
        }
        m_raw = 0;
    }

private:
    void seal()
    {
        if (m_pending.isEmpty()) return;
        m_parts.append(qCompress(m_pending, 1));
        m_pending.clear();
    }
    QList<QByteArray> m_parts;
    QByteArray m_pending;
    qint64 m_raw = 0;
};

constexpr qint64 kMaxContentBytes = qint64(700) << 20;

QString esc(const QString &s)
{
    QString out;
    out.reserve(s.size() + 8);
    for (int i = 0; i < s.size(); ++i) {
        const QChar c = s[i];
        const ushort u = c.unicode();
        if (u == '&') out += QLatin1String("&amp;");
        else if (u == '<') out += QLatin1String("&lt;");
        else if (u == '>') out += QLatin1String("&gt;");
        else if (u == '"') out += QLatin1String("&quot;");
        else if (u < 0x20 && u != '\t' && u != '\n' && u != '\r') continue;   // (a control character cannot be in a document)
        else if (c.isHighSurrogate()) {
            if (i + 1 < s.size() && s[i + 1].isLowSurrogate()) {
                out += c;
                out += s[++i];
            }
        } else if (c.isLowSurrogate() || u == 0xFFFE || u == 0xFFFF) continue;
        else out += c;
    }
    return out;
}

// Text for the value of an attribute: a line end or a tab in it is written as a character reference, as a reader would turn the raw one into a space.
QString escAttr(const QString &s)
{
    QString out = esc(s);
    if (out.contains(QLatin1Char('\n')) || out.contains(QLatin1Char('\r')) || out.contains(QLatin1Char('\t'))) {
        out.replace(QLatin1Char('\n'), QLatin1String("&#10;"));
        out.replace(QLatin1Char('\r'), QLatin1String("&#13;"));
        out.replace(QLatin1Char('\t'), QLatin1String("&#9;"));
    }
    return out;
}

QString rgbText(quint32 rgb) { return QStringLiteral("#%1").arg(rgb & 0xFFFFFF, 6, 16, QLatin1Char('0')).toUpper(); }

// The widest digit of the default font in whole pixels: the same count as the reader's (odsstyles/ods.cpp digitWidthOf), so a column's width in characters comes back as it went.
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

// A sheet's name as it is written before the dot in a reference.
QString quoteSheet(const QString &name)
{
    bool plain = !name.isEmpty();
    for (const QChar c : name)
        if (!(c.isLetterOrNumber() || c == QLatin1Char('_'))) plain = false;   // (a dot, a space, or an apostrophe is quoted: the other programs read "A.B" as a sheet and a cell)
    if (plain && !name.at(0).isDigit()) return name;
    QString q = name;
    q.replace(QLatin1Char('\''), QLatin1String("''"));
    return QLatin1Char('\'') + q + QLatin1Char('\'');
}

const char *kNamespaces =
    " xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\""
    " xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\""
    " xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\" xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\""
    " xmlns:xlink=\"http://www.w3.org/1999/xlink\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:meta=\"urn:oasis:names:tc:opendocument:xmlns:meta:1.0\""
    " xmlns:number=\"urn:oasis:names:tc:opendocument:xmlns:datastyle:1.0\" xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\""
    " xmlns:of=\"urn:oasis:names:tc:opendocument:xmlns:of:1.2\" xmlns:config=\"urn:oasis:names:tc:opendocument:xmlns:config:1.0\""
    " xmlns:calcext=\"urn:org:documentfoundation:names:experimental:calc:xmlns:calcext:1.0\" xmlns:tableooo=\"http://openoffice.org/2009/table\""
    " xmlns:loext=\"urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0\""
    " xmlns:jo=\"urn:jeffoffice:odf-extension\"";

// A formula the standard cannot say is written as the model keeps it up to this many characters (real formulas are under 2,000; the .xlsx form allows 8,192).
constexpr qsizetype kMaxOwnFormChars = 8192;

class OdsWriter {
public:
    OdsWriter(const Workbook &book, CopyReport *report, const std::function<bool()> &cancelled) : m_book(book), m_theme(book.hasTheme() ? book.theme() : jp::office::Theme()), m_report(report), m_cancelled(cancelled), m_features(book, CopyKind::Ods) {}

    // meta.xml: every property the workbook holds that the format has a place for (what has none is said in the notes of the copy)
    QByteArray metaXml()
    {
        const office::PackageProps props = m_book.documentProperties();
        int customLeftOut = 0;
        const QByteArray custom = odt::userDefinedXml(props.custom, &customLeftOut);
        if (props.truncated) ++customLeftOut;   // (a part with more than is read: the rest is not known)
        if (m_report) {
            QStringList nameless;
            if (!props.category.isEmpty()) nameless << QCoreApplication::translate("Sheet", "category");
            if (!props.company.isEmpty()) nameless << QCoreApplication::translate("Sheet", "company");
            if (!props.manager.isEmpty()) nameless << QCoreApplication::translate("Sheet", "manager");
            if (!nameless.isEmpty()) m_report->notKept << QCoreApplication::translate("Sheet", "document properties this format has no place for (%1)").arg(nameless.join(QStringLiteral(", ")));
            if (customLeftOut > 0)
                m_report->notKept << QCoreApplication::translate("odt", "custom properties that can't be kept (a kind of value this format has no place for, such as a list, or more than %1): %2 left out").arg(odt::kMostCustomProperties).arg(customLeftOut);
        }
        return QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-meta") + kNamespaces + " office:version=\"1.2\"><office:meta><meta:generator>JeffCrunch</meta:generator>" + odt::metaElementsXml(props) + custom
               + "</office:meta></office:document-meta>";
    }

    bool run(QByteArray *out, QString *error)
    {
        m_written = oldsave::sheetsToWrite(m_book, kMaxSheets, 255, m_report);
        for (size_t i = 0; i < m_written.size(); ++i) {
            m_placeToWritten.insert(m_written[i].place, int(i));
            m_sheetNames << m_written[i].name;
            m_nameOfFormula.insert(m_written[i].formulaName, m_written[i].name);
        }
        m_digit = digitWidthOf(m_book.styles().font(0));
        jp::ZipWriter zip;
        zip.add(QStringLiteral("mimetype"), QByteArray("application/vnd.oasis.opendocument.spreadsheet"), false);
        // content.xml is written in pieces; its automatic styles are not known until the sheets have been read, so the sheets are written to a part of their own first
        const QString globalNames = names();
        if (!writeBody(error)) return false;
        QByteArray head;
        {
            QString h = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-content") + QLatin1String(kNamespaces) + (m_formNamespace ? QStringLiteral(" xmlns:form=\"urn:oasis:names:tc:opendocument:xmlns:form:1.0\"") : QString()) + QStringLiteral(" office:version=\"1.2\">");
            h += QStringLiteral("<office:scripts/>");
            h += fontFaces();
            h += QStringLiteral("<office:automatic-styles>") + m_dataStyles + m_styleXml + QStringLiteral("</office:automatic-styles>");
            h += QStringLiteral("<office:body><office:spreadsheet>");
            // (the tracked changes the file held, as they were: first in the body, where the standard puts them; carryHistoryToCopy gave them to this workbook only when they still fit the sheets)
            if (const auto history = m_book.keptHistory(); history && history->source == KeptHistory::Source::Ods && !history->odsXml.isEmpty()) h += QString::fromUtf8(history->odsXml);
            h += QStringLiteral("<table:calculation-settings table:case-sensitive=\"false\" table:search-criteria-must-apply-to-whole-cell=\"true\" table:automatic-find-labels=\"false\" table:use-regular-expressions=\"false\" table:use-wildcards=\"true\"") + (m_book.info().precisionAsShown ? QStringLiteral(" table:precision-as-shown=\"true\"") : QString()) + QStringLiteral(">");
            h += QStringLiteral("<table:null-date table:value-type=\"date\" table:date-value=\"%1\"/>").arg(m_book.info().dateSystem == jp::calc::DateSystem::Date1904 ? QStringLiteral("1904-01-01") : QStringLiteral("1899-12-30"));
            if (m_book.info().iterate)
                h += QStringLiteral("<table:iteration table:status=\"enable\" table:steps=\"%1\" table:maximum-difference=\"%2\"/>").arg(m_book.info().iterateCount).arg(QString::number(m_book.info().iterateDelta, 'g', QLocale::FloatingPointShortest));
            h += QStringLiteral("</table:calculation-settings>");
            if (!m_validationDefs.isEmpty()) h += QStringLiteral("<table:content-validations>") + m_validationDefs + QStringLiteral("</table:content-validations>");
            head = h.toUtf8();
        }
        // (the pivot tables, after the names: as the standard orders the elements of the body)
        std::vector<std::pair<int, QString>> placesWritten;
        for (const auto &w : m_written) placesWritten.push_back({w.place, w.name});
        const OdsPivotsOut pivotsOut = odsPivotsOf(m_book, placesWritten, true);
        QByteArray tail = globalNames.toUtf8() + (m_databaseRanges.isEmpty() ? QByteArray() : (QStringLiteral("<table:database-ranges>") + m_databaseRanges + QStringLiteral("</table:database-ranges>")).toUtf8()) + pivotsOut.xml.toUtf8() + "</office:spreadsheet></office:body></office:document-content>";
        zip.beginStream(QStringLiteral("content.xml"), true);
        zip.write(head.constData(), head.size());
        m_body.writeTo(&zip);
        zip.write(tail.constData(), tail.size());
        zip.endStream();
        for (const auto &picture : std::as_const(m_pictures)) zip.add(picture.first, picture.second, false);
        for (const auto &object : std::as_const(m_objectFiles)) zip.add(object.first, object.second, true);
        for (const ole::OdfOutPart &part : std::as_const(m_objectParts))
            if (!part.path.endsWith(QLatin1Char('/'))) zip.add(part.path, part.bytes, part.compress);
        zip.add(QStringLiteral("styles.xml"), stylesXml().toUtf8(), true);
        zip.add(QStringLiteral("settings.xml"), settingsXml().toUtf8(), true);
        zip.add(QStringLiteral("meta.xml"), metaXml(), true);
        zip.add(QStringLiteral("META-INF/manifest.xml"),
                QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.2\">"
                           "<manifest:file-entry manifest:full-path=\"/\" manifest:version=\"1.2\" manifest:media-type=\"application/vnd.oasis.opendocument.spreadsheet\"/>"
                           "<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/><manifest:file-entry manifest:full-path=\"styles.xml\" manifest:media-type=\"text/xml\"/>"
                           "<manifest:file-entry manifest:full-path=\"settings.xml\" manifest:media-type=\"text/xml\"/><manifest:file-entry manifest:full-path=\"meta.xml\" manifest:media-type=\"text/xml\"/>"
                           + pictureEntries() + "</manifest:manifest>"),
                true);
        *out = zip.finish();
        if (m_report) {
            m_report->notKept << m_features.result();   // (after what the choice of sheets said)
            if (m_formulasAsValues > 0) m_report->notKept << QCoreApplication::translate("Sheet", "%1 formulas the format cannot hold (they keep the value they came to)").arg(m_formulasAsValues);
            if (m_tablesAsValues > 0) m_report->notKept << oldsave::withWhere(QCoreApplication::translate("Sheet", "what-if data tables (their cells keep the numbers they hold)"), m_tablesAsValues, QStringList(), 0);
            m_report->formulas = m_formulas;
            m_report->formulasAsValues = m_formulasAsValues;
            m_report->cells = m_cells;
            m_report->sheets = qint64(m_written.size());
            m_report->trimmed << m_trimmed;
            m_report->trimmedMore += m_trimmedMore;
            m_report->formulaReasons = oldsave::topReasons(m_reasons);
            m_report->notKept << m_drawingNotes;
            if (m_controlsLeft) m_report->notKept << QCoreApplication::translate("jp::office::sheet::Save", "Some form controls were left out, because the workbook has more of them than this program keeps.");
            m_report->notKept.removeDuplicates();
            std::sort(m_report->notKept.begin(), m_report->notKept.end());
            jp::boundLossNotes(&m_report->notKept, &m_report->notKeptMore);
        }
        return true;
    }

private:
    const Workbook &m_book;
    const jp::office::Theme m_theme;   // (the theme in force now, which the drawings' colors and fonts follow)
    CopyReport *m_report;
    std::function<bool()> m_cancelled;
    Spool m_body;
    QSet<quint64> m_arraysAsValues;   // (the first cells of the arrays of this sheet that are written as values)
    int m_sinceLook = 0;
    bool m_stopped = false;
    // Whether the save is to stop: the caller is asked once in a few thousand cells, not only between rows.
    bool stopNow()
    {
        if (!m_cancelled) return false;
        if (m_stopped) return true;
        if (++m_sinceLook < 2048) return false;
        m_sinceLook = 0;
        m_stopped = m_cancelled();
        return m_stopped;
    }
    oldsave::Features m_features;
    // the drawing objects: the pictures (by their names in the package), the styles that go in styles.xml, and what could not be written
    QVector<QPair<QString, QByteArray>> m_pictures;
    QSet<QString> m_pictureNames;
    QString m_commonStyles;
    QSet<qint32> m_conditionalStyles;       // the looks of conditional formats written as common styles
    qint64 m_pictureBytes = 0, m_objects = 0, m_mathObjects = 0, m_mathBytes = 0;
    int m_chartNumber = 0;
    QVector<QPair<QString, QByteArray>> m_objectFiles;   // the documents of the charts (Object N/content.xml)
    QVector<ole::OdfOutPart> m_objectParts;              // the parts of the embedded objects of other kinds, and the folders (a slash at the end) that are in the manifest only
    ole::ObjectBudget m_objectBudget;                    // what they come to in all the sheets, against the object core's caps
    OleReadState m_oleRead;                              // the embedded objects of the sheets read from the sheets' own XML so far, against one budget
    quint32 m_lastObjectRow = 0;   // the last row an object of the sheet being written reaches
    QStringList m_drawingNotes;
    qint64 m_controlsKept = 0, m_controlChars = 0, m_controlNumber = 1;   // the form controls written so far, their labels' characters, and the number of the next one's id
    bool m_controlsLeft = false;                                         // a control was left out for the limits of a workbook
    bool m_formNamespace = false;                                        // a sheet has controls: the document declares the form namespace
    QString m_validationDefs;                 // the rules of data validation of every sheet written, as the standard's content-validations
    QHash<QString, QString> m_validationNames; // a rule's text (without its name) to the name it was given: a rule that is the same on several ranges or sheets is written once
    qint64 m_validationRules = 0;
    std::vector<oldsave::Written> m_written;
    QHash<int, int> m_placeToWritten;
    QStringList m_sheetNames;
    QHash<QString, QString> m_nameOfFormula;
    QStringList m_trimmed;
    qint64 m_trimmedMore = 0;
    QMap<QString, qint64> m_reasons;
    qint64 m_cells = 0, m_formulas = 0, m_formulasAsValues = 0, m_tablesAsValues = 0, m_textTotal = 0;
    bool m_printNames = false;
    int m_digit = 7;
    // the styles
    QString m_dataStyles, m_styleXml;
    QHash<QString, QString> m_dataStyleOfCode;   // the name of the data style for a format code ("" for none)
    QHash<quint32, QString> m_cellStyleOf;
    QHash<QString, QString> m_columnStyleOf, m_rowStyleOf;
    QStringList m_tableStyleXml;
    QStringList m_fonts;
    QHash<QString, int> m_fontSet;
    int m_dataCount = 0, m_badFormats = 0;
    qint64 m_cellsCut = 0;
    struct SheetViewInfo {
        QString name;
        SheetView view;
        int place = -1;
    };
    QVector<SheetViewInfo> m_views;

    void trim(const QString &what) { jp::addLossNote(&m_trimmed, what, &m_trimmedMore); }

    // ---- styles

    QString fontFaceFor(const QString &name)
    {
        if (!m_fontSet.contains(name)) {
            m_fontSet.insert(name, 1);
            m_fonts << name;
        }
        return name;
    }
    QString fontFaces() const
    {
        QString x = QStringLiteral("<office:font-face-decls>");
        for (const QString &f : m_fonts) x += QStringLiteral("<style:font-face style:name=\"%1\" svg:font-family=\"%1\"/>").arg(esc(f));
        return x + QStringLiteral("</office:font-face-decls>");
    }

    // The manifest's entries for the pictures of the drawing objects.
    QByteArray pictureEntries() const
    {
        QByteArray x;
        for (const auto &object : m_objectFiles) {
            const QString dir = object.first.left(object.first.indexOf(QLatin1Char('/')) + 1);
            if (object.first.endsWith(QLatin1String("/content.xml")))
                x += "<manifest:file-entry manifest:full-path=\"" + esc(dir).toUtf8() + "\" manifest:media-type=\"" + (object.second.left(512).contains("Math/MathML") ? "application/vnd.oasis.opendocument.formula" : "application/vnd.oasis.opendocument.chart") + "\"/>";
            x += "<manifest:file-entry manifest:full-path=\"" + esc(object.first).toUtf8() + "\" manifest:media-type=\"text/xml\"/>";
        }
        for (const ole::OdfOutPart &part : m_objectParts)
            x += "<manifest:file-entry manifest:full-path=\"" + esc(part.path).toUtf8() + "\" manifest:media-type=\"" + esc(part.mediaType).toUtf8() + "\"/>";
        for (const auto &picture : m_pictures) {
            const QString ext = picture.first.mid(picture.first.lastIndexOf(QLatin1Char('.')) + 1);
            const char *known = odt::contentTypeOf(ext);
            const QString type = known ? QString::fromLatin1(known) : QStringLiteral("application/octet-stream");
            x += "<manifest:file-entry manifest:full-path=\"" + esc(picture.first).toUtf8() + "\" manifest:media-type=\"" + type.toUtf8() + "\"/>";
        }
        return x;
    }

    // The sizes of the sheet's columns and rows in points, as this file writes them (a column is as wide as its characters of the default font's digit).
    odsdraw::Grid gridOf(const Sheet &sheet) const
    {
        const double defaultChars = sheet.format.defaultColWidth > 0 ? sheet.format.defaultColWidth : (sheet.format.baseColWidth > 0 ? sheet.format.baseColWidth + 0.71 : 8.43);
        auto widthPt = [&](double chars) { return chars * m_digit * 72.0 / 96.0; };
        QVector<odsdraw::Grid::Run> cols, rows;
        for (const ColumnSpan &c : sheet.columns) {
            if (c.first > 16383) continue;
            cols.append({c.first, std::min<quint32>(c.last, 16383), c.hidden ? 0.0 : widthPt(c.width >= 0 ? c.width : defaultChars)});
        }
        const double defaultHeight = sheet.format.defaultRowHeight > 0 ? sheet.format.defaultRowHeight : 15;
        for (const RowSpec &r : sheet.placedRowSpecs())
            if (r.row < 1048576 && (r.hidden || (r.height >= 0 && r.height != defaultHeight))) rows.append({r.row, r.row, r.hidden ? 0.0 : r.height});
        return odsdraw::Grid(cols, widthPt(defaultChars), rows, defaultHeight);
    }

    // The form controls of the sheet (read from an .ods): the office:forms that describes them, which is returned, and their draw:control shapes, which are put in `shapes` (the sheet's
    // table:shapes, or one made for them). What the workbook may hold of them in all is bounded as the .xlsx form's copy bounds it, and the rest is told. No macro or listener is written.
    QString controlsOf(const Sheet &sheet, QString *shapes, int place)
    {
        // (a workbook read from an .ods has them in the model of its sheet; any other, and the .xlsx a window's save makes for a copy, in its package, as they are now: a control taken away, moved, or made
        // there is as the window has it, and its place is the box its cells give)
        QVector<FormControl> now = sheet.importedControls;
        if (now.isEmpty() && place >= 0 && !m_book.isConverted() && m_book.package().isLazy() && m_book.info().sheets.value(place).kind == SheetKind::Worksheet) {
            now = readFormControls(m_book.package(), m_book.info().sheets.value(place).part);
            if (!now.isEmpty()) {
                const odsdraw::Grid grid = gridOf(sheet);
                for (FormControl &c : now) {
                    qint64 x = 0, y = 0, cx = 0, cy = 0;
                    grid.boxOf(c.anchor, &x, &y, &cx, &cy);
                    c.place = QRectF(double(std::max<qint64>(x, 0)) / 12700.0, double(std::max<qint64>(y, 0)) / 12700.0, double(cx) / 12700.0, double(cy) / 12700.0);
                }
            }
        }
        if (now.isEmpty()) return QString();
        QVector<FormControl> fit;
        for (const FormControl &c : now) {
            if (m_controlsKept >= kMaxControlsPerBook || m_controlChars + c.text.size() > kMaxControlTextPerBook) {
                m_controlsLeft = true;
                break;
            }
            m_controlChars += c.text.size();
            ++m_controlsKept;
            fit.push_back(c);
        }
        // (option buttons are in one group when they have one name, section 13.5.18: where the sheet marks where each group begins, the buttons of a group are given the name of it)
        bool marked = false;
        for (const FormControl &c : fit) marked = marked || (c.kind == ControlKind::Radio && c.firstButton);
        if (marked) {
            // (a group whose buttons already share a name that no other group has keeps it)
            QVector<QVector<int>> groups;
            for (int i = 0; i < fit.size(); ++i) {
                if (fit[i].kind != ControlKind::Radio) continue;
                if (fit[i].firstButton || groups.isEmpty()) groups.push_back({});
                groups.back().push_back(i);
            }
            QSet<QString> used;
            QVector<bool> keeps(groups.size(), false);
            for (int g = 0; g < groups.size(); ++g) {
                const QString name = fit[groups[g].first()].name;
                bool same = !name.isEmpty() && !used.contains(name);
                for (int i : groups[g]) same = same && fit[i].name == name;
                keeps[g] = same;
                if (same) used.insert(name);
            }
            int number = 0;
            for (int g = 0; g < groups.size(); ++g) {
                if (keeps[g]) continue;
                QString name;
                do name = QStringLiteral("Option group %1").arg(++number);
                while (used.contains(name));
                used.insert(name);
                for (int i : groups[g]) fit[i].name = name;
            }
        }
        QString formsXml, controlShapes;
        qint64 unplaced = 0;
        odsControlsXml(fit, m_controlNumber, escAttr, &formsXml, &controlShapes, &unplaced);
        m_controlNumber += fit.size();
        if (unplaced > 0) m_drawingNotes << QCoreApplication::translate("Sheet", "form controls with no place or size on the sheet");
        if (controlShapes.isEmpty()) return QString();
        m_formNamespace = true;
        const QLatin1String closing("</table:shapes>");
        if (shapes->endsWith(closing)) {
            shapes->chop(closing.size());
            *shapes += controlShapes + closing;
        } else {
            *shapes = QStringLiteral("<table:shapes>") + controlShapes + closing;
        }
        return formsXml;
    }

    // The sheet's drawing objects as the elements of its table:shapes (nothing for a workbook with no package of its own, or a sheet with no drawing), and then the embedded objects its own XML names
    // (an .xlsx keeps them in `oleObjects`, not in the drawing).
    QString shapesOf(const Sheet &sheet, const oldsave::Written &w, int index, int place)
    {
        m_lastObjectRow = 0;
        if (place < 0 || m_book.isConverted() || !m_book.package().isLazy()) return QString();
        const QString sheetPart = m_book.info().sheets.value(place).part;
        const QString part = drawingPartOf(m_book.package(), sheetPart);
        QString shapes;
        auto absorb = [&](const odsdraw::Written &drawn) {
            for (const auto &object : drawn.objects) m_objectFiles.push_back(object);
            m_objectParts += drawn.parts;
            m_styleXml += drawn.styles;
            m_commonStyles += drawn.commonStyles;
            for (const auto &picture : drawn.pictures)
                if (!m_pictureNames.contains(picture.first)) {
                    m_pictureNames.insert(picture.first);
                    m_pictures.push_back(picture);
                }
            for (const QString &n : drawn.notWritten) m_drawingNotes << n;
            m_lastObjectRow = std::max(m_lastObjectRow, drawn.lastRow);
            shapes += drawn.shapes;
        };
        if (!part.isEmpty()) {
            odsdraw::Written drawn;
            odsdraw::drawingToShapes(m_book.package(), m_book.mainPart(), part, gridOf(sheet), quoteSheet(w.name), index + 1, &drawn, &m_pictureBytes, &m_objects, &m_chartNumber, &m_mathObjects, &m_mathBytes, &m_objectBudget, m_book.hasTheme() ? &m_theme : nullptr);
            absorb(drawn);
        }
        // (a sheet that names no object is not read through)
        bool names = false;
        for (const Relationship &r : m_book.package().relationships(sheetPart))
            names = names || (!r.external && (r.type.endsWith(QLatin1String("/oleObject")) || r.type.endsWith(QLatin1String("/package"))));
        std::vector<SheetOleObject> found;
        if (names && m_book.info().sheets.value(place).kind == SheetKind::Worksheet && readSheetOleObjects(m_book.package(), sheetPart, &m_oleRead, &found) && !found.empty()) {
            odsdraw::Written drawn;
            // (its own style names: the drawing's, above, are numbered by the sheet)
            odsdraw::oleObjectsToShapes(m_book.package(), m_book.mainPart(), found, gridOf(sheet), quoteSheet(w.name), index + 1 + 100000, &drawn, &m_pictureBytes, &m_objects, &m_chartNumber, &m_objectBudget);
            absorb(drawn);
        }
        return shapes.isEmpty() ? QString() : QStringLiteral("<table:shapes>") + shapes + QStringLiteral("</table:shapes>");
    }

    // `personal`: the date is the short date of the person who opens the file, which the style says (number:automatic-order), so other programs put its parts in that person's order too.
    QString dataStyleFor(const QString &code, bool personal)
    {
        const QString key = personal ? QStringLiteral("personal ") + code : code;
        const auto it = m_dataStyleOfCode.constFind(key);
        if (it != m_dataStyleOfCode.cend()) return it.value();
        QString name;
        if (!code.isEmpty() && code != QLatin1String("General")) {
            OdfDataStyles styles;
            const QString base = QStringLiteral("N%1").arg(++m_dataCount);
            if (m_dataCount < 60000 && odfDataStyles(code, base, &styles)) {
                if (personal) styles.xml.replace(QLatin1String("<number:date-style "), QLatin1String("<number:date-style number:automatic-order=\"true\" "));
                m_dataStyles += styles.xml;
                name = styles.mainName;
            } else {
                ++m_badFormats;
            }
        }
        m_dataStyleOfCode.insert(key, name);
        return name;
    }

    static QString borderText(const BorderSide &s, const QString &color)
    {
        if (s.style == BorderStyle::None) return QStringLiteral("none");
        double width = 0.75;
        QString line = QStringLiteral("solid");
        switch (s.style) {
        case BorderStyle::Hair: width = 0.2; break;
        case BorderStyle::Thin: break;
        case BorderStyle::Medium: width = 1.5; break;
        case BorderStyle::Thick: width = 3; break;
        case BorderStyle::Double: width = 1.5; line = QStringLiteral("double"); break;
        case BorderStyle::Dotted: line = QStringLiteral("dotted"); break;
        case BorderStyle::Dashed: line = QStringLiteral("dashed"); break;
        case BorderStyle::MediumDashed: case BorderStyle::MediumDashDot: case BorderStyle::MediumDashDotDot: width = 1.5; line = QStringLiteral("dashed"); break;
        case BorderStyle::DashDot: case BorderStyle::DashDotDot: case BorderStyle::SlantDashDot: line = QStringLiteral("dashed"); break;
        default: break;
        }
        return QStringLiteral("%1pt %2 %3").arg(width).arg(line, color);
    }

    // Whether a cell format is the look a cell has when it names none: the workbook's usual font, no fill or border, nothing set for the alignment, and General.
    bool isPlain(const CellFormat &f) const
    {
        const Styles &st = m_book.styles();
        // (the style named Default gives the usual font's name and size only: see stylesXml. A base look nobody changed is written as it always was)
        const FontSpec &font = st.font(0);
        if (m_book.defaultLookChanged() && (font.bold || font.italic || font.strike || font.underline != Underline::None || font.vertAlign != 0 || st.resolve(font.color, 0) != 0)) return false;
        return f.font == 0 && st.fill(f.fill).pattern == PatternKind::None && st.border(f.border) == BorderSpec() && f.horizontal == HAlign::General && f.vertical == VAlign::Bottom && !f.wrap && !f.shrink
               && f.indent == 0 && f.rotation == 0 && f.locked && !f.formulaHidden && f.language.isEmpty() && !f.noProof && (f.numFmtId == 0 || st.fileFormatCode(quint32(&f - st.formats.constData())) == QLatin1String("General"));
    }

    // The automatic style for a cell format, made once (empty for the plain look).
    QString cellStyleFor(quint32 xf)
    {
        const auto it = m_cellStyleOf.constFind(xf);
        if (it != m_cellStyleOf.cend()) return it.value();
        const Styles &st = m_book.styles();
        const CellFormat &f = st.format(xf);
        if (xf == 0 && isPlain(f)) {
            m_cellStyleOf.insert(xf, QString());
            return QString();
        }
        const QString name = QStringLiteral("ce%1").arg(m_cellStyleOf.size());
        const QString code = st.fileFormatCode(xf);
        const QString data = dataStyleFor(code, (f.numFmtId == 14 || f.numFmtId == 22) && !st.numFmts.contains(f.numFmtId));
        QString x = QStringLiteral("<style:style style:name=\"%1\" style:family=\"table-cell\" style:parent-style-name=\"Default\"").arg(name);
        if (!data.isEmpty()) x += QStringLiteral(" style:data-style-name=\"%1\"").arg(data);
        x += QStringLiteral(">");
        // the cell
        const FillSpec &fill = st.fill(f.fill);
        const BorderSpec &b = st.border(f.border);
        QString cell;
        if (fill.pattern != PatternKind::None) {
            bool automatic = false;
            const quint32 rgb = st.resolve(fill.fg, 0xFFFFFFFFu);
            automatic = rgb == 0xFFFFFFFFu;
            if (!automatic) cell += QStringLiteral(" fo:background-color=\"%1\"").arg(rgbText(rgb));
        }
        auto color = [&](const BorderSide &s) {
            const quint32 rgb = st.resolve(s.color, 0xFFFFFFFFu);
            return rgbText(rgb == 0xFFFFFFFFu ? 0 : rgb);
        };
        cell += QStringLiteral(" fo:border-left=\"%1\" fo:border-right=\"%2\" fo:border-top=\"%3\" fo:border-bottom=\"%4\"")
                    .arg(borderText(b.left, color(b.left)), borderText(b.right, color(b.right)), borderText(b.top, color(b.top)), borderText(b.bottom, color(b.bottom)));
        if (b.diagonal.style != BorderStyle::None) {
            if (b.diagonalUp) cell += QStringLiteral(" style:diagonal-bl-tr=\"%1\"").arg(borderText(b.diagonal, color(b.diagonal)));
            if (b.diagonalDown) cell += QStringLiteral(" style:diagonal-tl-br=\"%1\"").arg(borderText(b.diagonal, color(b.diagonal)));
        }
        cell += f.vertical == VAlign::Top || f.vertical == VAlign::Justify ? QStringLiteral(" style:vertical-align=\"top\"")
                : f.vertical == VAlign::Center ? QStringLiteral(" style:vertical-align=\"middle\"") : QStringLiteral(" style:vertical-align=\"bottom\"");
        cell += f.wrap ? QStringLiteral(" fo:wrap-option=\"wrap\"") : QStringLiteral(" fo:wrap-option=\"no-wrap\"");
        if (f.shrink) cell += QStringLiteral(" style:shrink-to-fit=\"true\"");
        if (f.rotation == 255) cell += QStringLiteral(" style:direction=\"ttb\"");
        else if (f.rotation > 0 && f.rotation <= 90) cell += QStringLiteral(" style:rotation-angle=\"%1\" style:rotation-align=\"none\"").arg(f.rotation);
        else if (f.rotation > 90 && f.rotation <= 180) cell += QStringLiteral(" style:rotation-angle=\"%1\" style:rotation-align=\"none\"").arg(450 - f.rotation);
        cell += QStringLiteral(" style:cell-protect=\"%1\"").arg(f.locked ? (f.formulaHidden ? QStringLiteral("protected formula-hidden") : QStringLiteral("protected")) : (f.formulaHidden ? QStringLiteral("formula-hidden") : QStringLiteral("none")));
        cell += f.horizontal == HAlign::General ? QStringLiteral(" style:text-align-source=\"value-type\" style:repeat-content=\"false\"") : QStringLiteral(" style:text-align-source=\"fix\" style:repeat-content=\"false\"");
        x += QStringLiteral("<style:table-cell-properties%1/>").arg(cell);
        // the paragraph
        QString para;
        switch (f.horizontal) {
        case HAlign::Left: case HAlign::Fill: para += QStringLiteral(" fo:text-align=\"start\""); break;
        case HAlign::Center: case HAlign::CenterContinuous: para += QStringLiteral(" fo:text-align=\"center\""); break;
        case HAlign::Right: para += QStringLiteral(" fo:text-align=\"end\""); break;
        case HAlign::Justify: case HAlign::Distributed: para += QStringLiteral(" fo:text-align=\"justify\""); break;
        case HAlign::General: break;
        }
        if (f.indent > 0) para += QStringLiteral(" fo:margin-left=\"%1pt\"").arg(f.indent * 10);
        x += QStringLiteral("<style:paragraph-properties%1/>").arg(para);
        // the text
        const FontSpec &font = st.font(f.font);
        QString fn = st.fontNameOf(font);
        if (fn.isEmpty()) fn = QStringLiteral("Arial");
        fontFaceFor(fn);
        QString text = QStringLiteral(" style:font-name=\"%1\" fo:font-family=\"%1\" fo:font-size=\"%2pt\"").arg(esc(fn)).arg(font.size);
        text += font.bold ? QStringLiteral(" fo:font-weight=\"bold\"") : QStringLiteral(" fo:font-weight=\"normal\"");
        text += font.italic ? QStringLiteral(" fo:font-style=\"italic\"") : QStringLiteral(" fo:font-style=\"normal\"");
        if (font.underline != Underline::None) {
            text += QStringLiteral(" style:text-underline-style=\"solid\" style:text-underline-width=\"auto\" style:text-underline-color=\"font-color\"");
            if (font.underline == Underline::Double || font.underline == Underline::DoubleAccounting) text += QStringLiteral(" style:text-underline-type=\"double\"");
        }
        if (font.strike) text += QStringLiteral(" style:text-line-through-style=\"solid\"");
        if (font.vertAlign == 1) text += QStringLiteral(" style:text-position=\"super 58%\"");
        else if (font.vertAlign == 2) text += QStringLiteral(" style:text-position=\"sub 58%\"");
        const quint32 fc = st.resolve(font.color, 0xFFFFFFFFu);
        if (fc != 0xFFFFFFFFu) text += QStringLiteral(" fo:color=\"%1\"").arg(rgbText(fc));
        // the language of the text, and "zxx" (with no country) for text that is not checked
        if (f.noProof) text += QStringLiteral(" fo:language=\"zxx\" fo:country=\"none\"");
        else if (!f.language.isEmpty()) {
            text += QStringLiteral(" fo:language=\"%1\"").arg(esc(f.language.section(QLatin1Char('-'), 0, 0)));
            if (f.language.contains(QLatin1Char('-'))) text += QStringLiteral(" fo:country=\"%1\"").arg(esc(f.language.section(QLatin1Char('-'), 1, 1)));
        }
        x += QStringLiteral("<style:text-properties%1/>").arg(text);
        x += QStringLiteral("</style:style>");
        m_cellStyleOf.insert(xf, name);
        m_styleXml += x;
        return name;
    }

    QString columnStyleFor(double widthPoints, bool breakBefore = false)
    {
        const QString key = QString::number(widthPoints, 'f', 3) + (breakBefore ? QLatin1String("b") : QLatin1String(""));
        const auto it = m_columnStyleOf.constFind(key);
        if (it != m_columnStyleOf.cend()) return it.value();
        const QString name = QStringLiteral("co%1").arg(m_columnStyleOf.size() + 1);
        m_styleXml += QStringLiteral("<style:style style:name=\"%1\" style:family=\"table-column\"><style:table-column-properties fo:break-before=\"%3\" style:column-width=\"%2pt\"/></style:style>").arg(name, QString::number(widthPoints, 'f', 3), breakBefore ? QStringLiteral("page") : QStringLiteral("auto"));
        m_columnStyleOf.insert(key, name);
        return name;
    }

    QString rowStyleFor(double heightPoints, bool custom, bool breakBefore = false)
    {
        const QString key = QString::number(heightPoints, 'f', 3) + (custom ? QLatin1String("c") : QLatin1String("o")) + (breakBefore ? QLatin1String("b") : QLatin1String(""));
        const auto it = m_rowStyleOf.constFind(key);
        if (it != m_rowStyleOf.cend()) return it.value();
        const QString name = QStringLiteral("ro%1").arg(m_rowStyleOf.size() + 1);
        m_styleXml += QStringLiteral("<style:style style:name=\"%1\" style:family=\"table-row\"><style:table-row-properties style:row-height=\"%2pt\" fo:break-before=\"%4\" style:use-optimal-row-height=\"%3\"/></style:style>")
                          .arg(name, QString::number(heightPoints, 'f', 3), custom ? QStringLiteral("false") : QStringLiteral("true"), breakBefore ? QStringLiteral("page") : QStringLiteral("auto"));
        m_rowStyleOf.insert(key, name);
        return name;
    }

    // The language and country of a tag as attributes of text properties ("fr-FR": fo:language="fr" fo:country="FR"); US English for none.
    static QString languageAttributes(const QString &tag)
    {
        if (tag.isEmpty()) return QStringLiteral(" fo:language=\"en\" fo:country=\"US\"");
        QString text = QStringLiteral(" fo:language=\"%1\"").arg(esc(tag.section(QLatin1Char('-'), 0, 0)));
        if (tag.contains(QLatin1Char('-'))) text += QStringLiteral(" fo:country=\"%1\"").arg(esc(tag.section(QLatin1Char('-'), 1, 1)));
        return text;
    }

    QString stylesXml()
    {
        const Styles &st = m_book.styles();
        const FontSpec &font = st.font(0);
        QString fn = st.fontNameOf(font);
        if (fn.isEmpty()) fn = QStringLiteral("Arial");
        QString x = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-styles") + QLatin1String(kNamespaces) + QStringLiteral(" office:version=\"1.2\">");
        x += QStringLiteral("<office:font-face-decls><style:font-face style:name=\"%1\" svg:font-family=\"%1\"/></office:font-face-decls>").arg(esc(fn));
        x += QStringLiteral("<office:styles><style:default-style style:family=\"table-cell\"><style:table-cell-properties style:decimal-places=\"2\"/><style:paragraph-properties style:tab-stop-distance=\"36pt\"/>"
                            "<style:text-properties style:font-name=\"%1\" fo:font-size=\"%2pt\"%3/></style:default-style><style:style style:name=\"Default\" style:family=\"table-cell\"/>").arg(esc(fn)).arg(font.size).arg(languageAttributes(m_book.info().proofingLanguage));
        x += m_commonStyles + QStringLiteral("</office:styles><office:automatic-styles>") + m_pageLayouts + QStringLiteral("</office:automatic-styles><office:master-styles>") + m_masterPages + QStringLiteral("</office:master-styles></office:document-styles>");
        return x;
    }

    QString settingsXml() const
    {
        auto item = [](const QString &name, const char *type, const QString &value) { return QStringLiteral("<config:config-item config:name=\"%1\" config:type=\"%2\">%3</config:config-item>").arg(name, QLatin1String(type), esc(value)); };
        QString x = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-settings") + QLatin1String(kNamespaces)
                    + QStringLiteral(" office:version=\"1.2\"><office:settings><config:config-item-set config:name=\"ooo:view-settings\"><config:config-item-map-indexed config:name=\"Views\"><config:config-item-map-entry>");
        x += item(QStringLiteral("ViewId"), "string", QStringLiteral("view1"));
        x += QStringLiteral("<config:config-item-map-named config:name=\"Tables\">");
        // (the active sheet is numbered among all the book's: the first written at or after it, or the last)
        int active = std::max(0, int(m_views.size()) - 1);
        for (int i = 0; i < m_views.size(); ++i)
            if (m_views[i].place >= m_book.info().activeTab) {
                active = i;
                break;
            }
        for (const SheetViewInfo &v : m_views) {
            x += QStringLiteral("<config:config-item-map-entry config:name=\"%1\">").arg(esc(v.name));
            const SheetView &s = v.view;
            x += item(QStringLiteral("CursorPositionX"), "int", QString::number(s.activeCol));
            x += item(QStringLiteral("CursorPositionY"), "int", QString::number(s.activeRow));
            // (a split that is not held has its bars at a place in pixels, a twentieth of a point being a fifteenth of a pixel; the mode is 1 for it and 2 for held rows and columns)
            const bool cut = !s.frozen && s.split && (s.splitX > 0 || s.splitY > 0);
            x += item(QStringLiteral("HorizontalSplitMode"), "short", cut && s.splitX > 0 ? QStringLiteral("1") : s.frozen && s.frozenCols > 0 ? QStringLiteral("2") : QStringLiteral("0"));
            x += item(QStringLiteral("VerticalSplitMode"), "short", cut && s.splitY > 0 ? QStringLiteral("1") : s.frozen && s.frozenRows > 0 ? QStringLiteral("2") : QStringLiteral("0"));
            x += item(QStringLiteral("HorizontalSplitPosition"), "int", cut ? QString::number(s.splitX / 15) : s.frozen ? QString::number(s.leftCol + s.frozenCols) : QStringLiteral("0"));
            x += item(QStringLiteral("VerticalSplitPosition"), "int", cut ? QString::number(s.splitY / 15) : s.frozen ? QString::number(s.topRow + s.frozenRows) : QStringLiteral("0"));
            x += item(QStringLiteral("ActiveSplitRange"), "short", cut ? (s.splitX > 0 && s.splitY > 0 ? QStringLiteral("3") : s.splitY > 0 ? QStringLiteral("2") : QStringLiteral("1"))
                                                                     : s.frozen ? (s.frozenCols > 0 && s.frozenRows > 0 ? QStringLiteral("3") : s.frozenRows > 0 ? QStringLiteral("2") : QStringLiteral("1")) : QStringLiteral("2"));
            x += item(QStringLiteral("PositionLeft"), "int", QString::number(s.leftCol));
            x += item(QStringLiteral("PositionRight"), "int", QString::number(cut ? s.paneCol : s.frozen ? std::max(s.paneCol, s.leftCol + s.frozenCols) : 0));
            x += item(QStringLiteral("PositionTop"), "int", QString::number(s.topRow));
            x += item(QStringLiteral("PositionBottom"), "int", QString::number(cut ? s.paneRow : s.frozen ? std::max(s.paneRow, s.topRow + s.frozenRows) : 0));
            x += item(QStringLiteral("ZoomType"), "short", QStringLiteral("0"));
            x += item(QStringLiteral("ZoomValue"), "int", QString::number(std::max(10, std::min(400, s.normalZoom > 0 ? s.normalZoom : s.zoom))));
            x += item(QStringLiteral("ShowGrid"), "boolean", s.showGridLines ? QStringLiteral("true") : QStringLiteral("false"));
            x += item(QStringLiteral("HasColumnRowHeaders"), "boolean", s.showHeadings ? QStringLiteral("true") : QStringLiteral("false"));
            x += QStringLiteral("</config:config-item-map-entry>");
        }
        x += QStringLiteral("</config:config-item-map-named>");
        x += item(QStringLiteral("ActiveTable"), "string", m_views.isEmpty() ? QString() : m_views[active].name);
        x += item(QStringLiteral("ShowGrid"), "boolean", !m_views.isEmpty() && !m_views[active].view.showGridLines ? QStringLiteral("false") : QStringLiteral("true"));
        x += item(QStringLiteral("HasColumnRowHeaders"), "boolean", !m_views.isEmpty() && !m_views[active].view.showHeadings ? QStringLiteral("false") : QStringLiteral("true"));
        x += item(QStringLiteral("ShowZeroValues"), "boolean", !m_views.isEmpty() && !m_views[active].view.showZeros ? QStringLiteral("false") : QStringLiteral("true"));
        x += QStringLiteral("</config:config-item-map-entry></config:config-item-map-indexed></config:config-item-set>");
        // (the numbers the formulas of this file give to the workbooks they read, so that they are read back with the same numbers)
        const QStringList links = linkTargets();
        if (!links.isEmpty()) {
            x += QStringLiteral("<config:config-item-set config:name=\"jo:external-links\">");
            for (int i = 0; i < links.size(); ++i)
                if (!links[i].isEmpty()) x += item(QString::number(i + 1), "string", links[i]);
            x += QStringLiteral("</config:config-item-set>");
        }
        x += QStringLiteral("</office:settings></office:document-settings>");
        return x;
    }

    // ---- page styles

    static QString cm(double inches) { return QString::number(std::max(0.0, inches) * 2.54, 'f', 3) + QLatin1String("cm"); }
    // (a paper of a size of its own that is a quarter-point size, as a printer's is, is written to four decimals, so that the size read back is within 0.002 point of it)
    static QString cmOwn(double inches) { return QString::number(std::max(0.0, inches) * 2.54, 'f', 4) + QLatin1String("cm"); }

    // The paper in inches (width, height) for the format's paper numbers that are in common use; letter for any other.
    static void paperInches(int paper, double w, double h, double *width, double *height)
    {
        struct Paper { int id; double w, h; };
        static const Paper papers[] = {{1, 8.5, 11}, {2, 8.5, 11}, {3, 11, 17}, {5, 8.5, 14}, {7, 7.25, 10.5}, {8, 297 / 25.4, 420 / 25.4}, {9, 210 / 25.4, 297 / 25.4}, {10, 210 / 25.4, 297 / 25.4},
                                       {11, 148 / 25.4, 210 / 25.4}, {12, 250 / 25.4, 353 / 25.4}, {13, 182 / 25.4, 257 / 25.4}, {14, 8.5, 13}, {18, 8.5, 11}, {66, 420 / 25.4, 594 / 25.4}};
        *width = 8.5;
        *height = 11;
        for (const Paper &p : papers)
            if (p.id == paper) {
                *width = p.w;
                *height = p.h;
                return;
            }
        if (w > 0 && h > 0) {
            *width = w / 72.0;
            *height = h / 72.0;
        }
    }

    // One region of a header or footer: the paragraphs of a part, with its fields.
    static QString region(const HfPart &part, const QString &name)
    {
        if (part.isEmpty()) return QString();
        QString x = QStringLiteral("<style:%1>").arg(name);
        for (const HfLine &line : part.lines) {
            x += QStringLiteral("<text:p>");
            for (const HfRun &run : line) {
                switch (run.field) {
                case HfField::None: x += esc(run.text); break;
                case HfField::Page: x += QStringLiteral("<text:page-number>1</text:page-number>"); break;
                case HfField::Pages: x += QStringLiteral("<text:page-count>1</text:page-count>"); break;
                case HfField::Date: x += QStringLiteral("<text:date/>"); break;
                case HfField::Time: x += QStringLiteral("<text:time/>"); break;
                case HfField::File: x += QStringLiteral("<text:file-name text:display=\"name-and-extension\"/>"); break;
                case HfField::Path: x += QStringLiteral("<text:file-name text:display=\"path\"/>"); break;
                case HfField::Sheet: x += QStringLiteral("<text:sheet-name/>"); break;
                case HfField::Picture: break;
                }
            }
            x += QStringLiteral("</text:p>");
        }
        return x + QStringLiteral("</style:%1>").arg(name);
    }

    static QString headerOrFooter(const QString &code, const QString &tag)
    {
        const HfText t = parseHeaderFooter(code);
        if (t.isEmpty()) return QString();
        return QStringLiteral("<style:%1>").arg(tag) + region(t.left, QStringLiteral("region-left")) + region(t.center, QStringLiteral("region-center")) + region(t.right, QStringLiteral("region-right"))
               + QStringLiteral("</style:%1>").arg(tag);
    }

    // The package name of the picture behind a sheet's cells, put in the package once (empty for none, or a picture that is not of an allowed kind or would be past the total of pictures).
    QString backgroundFile(const jp::office::sheet::SheetBackground &bg)
    {
        if (bg.isEmpty() || !backgroundTypeAllowed(bg.extension) || !backgroundBytesMatch(bg.image, bg.extension)) return QString();
        const QString ext = bg.extension.toLower() == QLatin1String("jpeg") ? QStringLiteral("jpg") : bg.extension.toLower();
        const QString file = QStringLiteral("Pictures/bg") + QString::fromLatin1(QCryptographicHash::hash(bg.image, QCryptographicHash::Sha1).toHex().left(24)) + QLatin1Char('.') + ext;
        if (!m_pictureNames.contains(file)) {
            if (m_pictureBytes + bg.image.size() > odsdraw::kMaxPictureTotal) return QString();
            m_pictureBytes += bg.image.size();
            m_pictureNames.insert(file);
            m_pictures.push_back({file, bg.image});
        }
        return file;
    }

    // The master page (and its page layout) for how a sheet prints, made once for each distinct setup; its name.
    QString masterPageFor(const PageSetup &p)
    {
        double pw = 8.5, ph = 11;
        paperInches(p.paperSize, p.paperWidth, p.paperHeight, &pw, &ph);
        const bool own = !isKnownPaperSize(p.paperSize) && p.paperWidth > 0 && p.paperHeight > 0 && jp::nearQuarterPoint(p.paperWidth) && jp::nearQuarterPoint(p.paperHeight);
        const bool landscape = p.orientation == PageOrientation::Landscape;
        if (landscape) std::swap(pw, ph);
        const HeaderFooter &h = p.headerFooter;
        const QString header = headerOrFooter(h.oddHeader, QStringLiteral("header")), footer = headerOrFooter(h.oddFooter, QStringLiteral("footer"));
        const QString headerFirst = h.differentFirst ? headerOrFooter(h.firstHeader, QStringLiteral("header-first")) : QString(), footerFirst = h.differentFirst ? headerOrFooter(h.firstFooter, QStringLiteral("footer-first")) : QString();
        const QString headerEven = h.differentOddEven ? headerOrFooter(h.evenHeader, QStringLiteral("header-left")) : QString(), footerEven = h.differentOddEven ? headerOrFooter(h.evenFooter, QStringLiteral("footer-left")) : QString();
        const PageMargins &m = p.margins;
        QString layout = QStringLiteral("<style:page-layout-properties fo:page-width=\"%1\" fo:page-height=\"%2\" style:print-orientation=\"%3\"").arg(own ? cmOwn(pw) : cm(pw), own ? cmOwn(ph) : cm(ph), landscape ? QStringLiteral("landscape") : QStringLiteral("portrait"));
        const bool hasHeader = !header.isEmpty() || !headerFirst.isEmpty() || !headerEven.isEmpty(), hasFooter = !footer.isEmpty() || !footerFirst.isEmpty() || !footerEven.isEmpty();
        layout += QStringLiteral(" fo:margin-top=\"%1\" fo:margin-bottom=\"%2\" fo:margin-left=\"%3\" fo:margin-right=\"%4\"").arg(cm(hasHeader ? m.header : m.top), cm(hasFooter ? m.footer : m.bottom), cm(m.left), cm(m.right));
        if (p.fitToPage) layout += QStringLiteral(" style:scale-to-X=\"%1\" style:scale-to-Y=\"%2\"").arg(p.fitToWidth).arg(p.fitToHeight);
        else if (p.scale != 100) layout += QStringLiteral(" style:scale-to=\"%1%\"").arg(p.scale);
        layout += QStringLiteral(" style:table-centering=\"%1\"").arg(p.centerHorizontally && p.centerVertically ? QStringLiteral("both") : p.centerHorizontally ? QStringLiteral("horizontal") : p.centerVertically ? QStringLiteral("vertical") : QStringLiteral("none"));
        QString print = QStringLiteral("charts drawings objects zero-values");
        if (p.headings) print += QStringLiteral(" headers");
        if (p.gridLines) print += QStringLiteral(" grid");
        if (p.comments != PrintComments::None) print += QStringLiteral(" annotations");
        layout += QStringLiteral(" style:print=\"%1\" style:print-page-order=\"%2\"").arg(print, p.pageOrder == PageOrder::OverThenDown ? QStringLiteral("ltr") : QStringLiteral("ttb"));
        if (p.useFirstPageNumber) layout += QStringLiteral(" style:first-page-number=\"%1\"").arg(p.firstPageNumber);
        // the picture behind the cells: the page layout's background image, tiled (kept in the document; it is the one place the format has for it)
        const QString background = backgroundFile(p.background);
        if (background.isEmpty()) layout += QStringLiteral("/>");
        else layout += QStringLiteral("><style:background-image xlink:href=\"%1\" xlink:type=\"simple\" xlink:actuate=\"onLoad\" style:repeat=\"repeat\"/></style:page-layout-properties>").arg(esc(background));
        // (the header's height is what the top margin has beyond the header's own: the way the other program reads the margins of a sheet)
        // (a page with no header or footer still names them, empty: the other program gives a page that names none a header of its own height)
        layout += QStringLiteral("<style:header-style><style:header-footer-properties fo:min-height=\"%1\" fo:margin-left=\"0cm\" fo:margin-right=\"0cm\" fo:margin-bottom=\"0cm\"/></style:header-style>").arg(hasHeader ? cm(m.top - m.header) : QStringLiteral("0cm"));
        layout += QStringLiteral("<style:footer-style><style:header-footer-properties fo:min-height=\"%1\" fo:margin-left=\"0cm\" fo:margin-right=\"0cm\" fo:margin-top=\"0cm\"/></style:footer-style>").arg(hasFooter ? cm(m.bottom - m.footer) : QStringLiteral("0cm"));
        QString master = header + (headerEven.isEmpty() && h.differentOddEven ? QStringLiteral("<style:header-left style:display=\"false\"/>") : QString()) + headerEven + headerFirst
                         + footer + (footerEven.isEmpty() && h.differentOddEven ? QStringLiteral("<style:footer-left style:display=\"false\"/>") : QString()) + footerEven + footerFirst;
        if (!h.differentOddEven) master = header + headerFirst + footer + footerFirst;
        const QString key = layout + QLatin1Char('|') + master;
        const auto it = m_masterOf.constFind(key);
        if (it != m_masterOf.cend()) return it.value();
        const int n = m_masterOf.size() + 1;
        const QString name = n == 1 ? QStringLiteral("Default") : QStringLiteral("Master%1").arg(n);
        m_pageLayouts += QStringLiteral("<style:page-layout style:name=\"Mpm%1\">%2</style:page-layout>").arg(n).arg(layout);
        m_masterPages += QStringLiteral("<style:master-page style:name=\"%1\" style:page-layout-name=\"Mpm%2\">%3</style:master-page>").arg(name).arg(n).arg(master);
        m_masterOf.insert(key, name);
        return name;
    }
    QHash<QString, QString> m_masterOf;
    QString m_databaseRanges;   // the database range of each sheet that has a filter, written after the names
    QString m_pageLayouts, m_masterPages;

    // ---- names

    // A reference as the document writes it inside brackets.
    QString odfRef(const jp::calc::RefLit &r, const QString &s1, const QString &s2, bool hasSheet, bool area, bool external = false) const
    {
        auto sheetPart = [&](const QString &name) { return QLatin1Char('$') + quoteSheet(external ? name : m_nameOfFormula.value(name, name)) + QLatin1Char('.'); };
        auto cell = [&](quint32 row, quint32 col, bool rowAbs, bool colAbs) {
            return QString(colAbs ? QStringLiteral("$") : QString()) + jp::calc::columnLetters(col) + (rowAbs ? QStringLiteral("$") : QString()) + QString::number(row + 1);
        };
        QString out;
        const QString first = hasSheet ? sheetPart(s1) : QStringLiteral(".");
        if (r.flags & jp::calc::kRefWholeCols) {
            out = first + QString(r.flags & jp::calc::kRefCol1Abs ? QStringLiteral("$") : QString()) + jp::calc::columnLetters(r.col1) + QLatin1Char(':') + (hasSheet ? (s2.isEmpty() ? sheetPart(s1) : sheetPart(s2)) : QStringLiteral("."))
                  + QString(r.flags & jp::calc::kRefCol2Abs ? QStringLiteral("$") : QString()) + jp::calc::columnLetters(r.col2);
        } else if (r.flags & jp::calc::kRefWholeRows) {
            out = first + QString(r.flags & jp::calc::kRefRow1Abs ? QStringLiteral("$") : QString()) + QString::number(r.row1 + 1) + QLatin1Char(':') + (hasSheet ? (s2.isEmpty() ? sheetPart(s1) : sheetPart(s2)) : QStringLiteral("."))
                  + QString(r.flags & jp::calc::kRefRow2Abs ? QStringLiteral("$") : QString()) + QString::number(r.row2 + 1);
        } else {
            out = first + cell(r.row1, r.col1, r.flags & jp::calc::kRefRow1Abs, r.flags & jp::calc::kRefCol1Abs);
            if (area || !s2.isEmpty()) out += QLatin1Char(':') + (hasSheet ? (s2.isEmpty() ? sheetPart(s1) : sheetPart(s2)) : QStringLiteral(".")) + cell(r.row2, r.col2, r.flags & jp::calc::kRefRow2Abs, r.flags & jp::calc::kRefCol2Abs);
        }
        return out;
    }

    // The formula's text without the numbers of links in front of sheet names; where each reference that had one now starts, by the number.
    static QString withoutLinkNumbers(const QString &text, QHash<int, int> *at)
    {
        if (!text.contains(QLatin1Char('['))) return text;
        QString out;
        const int n = text.size();
        for (int i = 0; i < n;) {
            const QChar c = text[i];
            if (c == QLatin1Char('"')) {
                int j = i + 1;
                while (j < n && !(text[j] == QLatin1Char('"') && !(j + 1 < n && text[j + 1] == QLatin1Char('"')))) j += text[j] == QLatin1Char('"') ? 2 : 1;
                j = std::min(j + 1, n);
                out += text.mid(i, j - i);
                i = j;
                continue;
            }
            const bool quoted = c == QLatin1Char('\'') && i + 1 < n && text[i + 1] == QLatin1Char('[');
            const int open = quoted ? i + 1 : i;
            if (text[open] == QLatin1Char('[') && (quoted || i == 0 || !(text[i - 1].isLetterOrNumber() || text[i - 1] == QLatin1Char('_') || text[i - 1] == QLatin1Char('.') || text[i - 1] == QLatin1Char(']')))) {
                int j = open + 1;
                while (j < n && text[j].isDigit() && j - open < 6) ++j;
                if (j > open + 1 && j < n && text[j] == QLatin1Char(']') && j + 1 < n && (text[j + 1].isLetter() || text[j + 1] == QLatin1Char('_') || text[j + 1] == QLatin1Char('\'') || quoted)) {
                    at->insert(int(out.size()), text.mid(open + 1, j - open - 1).toInt());
                    if (quoted) {
                        // (the name goes on to its closing quote: kept whole, so that the quote is not taken for the start of another)
                        int k = j + 1;
                        while (k < n && !(text[k] == QLatin1Char('\'') && !(k + 1 < n && text[k + 1] == QLatin1Char('\'')))) k += text[k] == QLatin1Char('\'') ? 2 : 1;
                        k = std::min(k + 1, n);
                        out += QLatin1Char('\'') + text.mid(j + 1, k - j - 1);
                        i = k;
                    } else {
                        i = j + 1;
                    }
                    continue;
                }
            }
            if (c == QLatin1Char('\'') ) {
                // (a quoted name: kept as it is, up to its end)
                int j = i + 1;
                while (j < n && !(text[j] == QLatin1Char('\'') && !(j + 1 < n && text[j + 1] == QLatin1Char('\'')))) j += text[j] == QLatin1Char('\'') ? 2 : 1;
                j = std::min(j + 1, n);
                out += text.mid(i, j - i);
                i = j;
                continue;
            }
            out += c;
            ++i;
        }
        return out;
    }

    // The addresses of the workbooks the links (counted from 1) point to: those of the workbook read from an .ods file, or of an .xlsx one's own list.
    const QStringList &linkTargets() const
    {
        if (!m_externalsRead) {
            m_externalsRead = true;
            if (const std::shared_ptr<ExternalBooks> links = ExternalBooks::read(m_book, QString())) {
                for (int i = 1; i <= links->count(); ++i) m_linkTargets.append(links->target(i));
            }
        }
        return m_linkTargets;
    }
    QString linkTarget(int number) const { return linkTargets().value(number - 1); }
    mutable bool m_externalsRead = false;
    mutable QStringList m_linkTargets;

    // The formula in OpenFormula ("of:=..."): references in brackets, arguments joined by semicolons, the names of the standard's functions. False if the text has something it cannot say.
    bool toOpenFormula(const QString &written, QString *out) const
    {
        // A cell of another workbook is `[3]Sheet1!A1` (or `'[3]My Sheet'!A1`): the number is the workbook's place in the list of links. The numbers are taken out here and put back as the workbook's address.
        QHash<int, int> externalAt;
        const QString text = withoutLinkNumbers(written, &externalAt);
        int externalsWritten = 0;
        std::vector<jp::calc::ReferenceAt> refs;
        jp::calc::ParseOptions opts;
        opts.limits = jp::calc::ParseLimits::grid();
        if (!jp::calc::findReferences(text, opts, &refs, false)) return false;
        std::sort(refs.begin(), refs.end(), [](const jp::calc::ReferenceAt &a, const jp::calc::ReferenceAt &b) { return a.start < b.start; });
        QString res;
        size_t next = 0;
        int i = 0;
        // each '(' is a call of a function or a plain parenthesis; a comma in a plain one is the union of references
        QVector<bool> callStack;
        int brace = 0;
        const int n = text.size();
        while (i < n) {
            if (next < refs.size() && refs[next].start == i) {
                const jp::calc::ReferenceAt &r = refs[next++];
                if (r.afterWorkbook) return false;
                if (const auto link = externalAt.constFind(r.start); link != externalAt.cend()) {
                    ++externalsWritten;
                    const QString target = linkTarget(link.value());
                    if (target.isEmpty() || r.sheet1.isEmpty()) return false;
                    res += QStringLiteral("['") + odfLinkAddress(target).replace(QLatin1Char('\''), QStringLiteral("''")) + QStringLiteral("'#")
                           + odfRef(r.ref, r.sheet1, r.sheet2, true, r.ref.row1 != r.ref.row2 || r.ref.col1 != r.ref.col2 || (r.ref.flags & jp::calc::kRefArea), true) + QLatin1Char(']');
                    i = r.end;
                    continue;
                }
                res += QLatin1Char('[') + odfRef(r.ref, r.sheet1, r.sheet2, !r.sheet1.isEmpty(), r.ref.row1 != r.ref.row2 || r.ref.col1 != r.ref.col2 || (r.ref.flags & jp::calc::kRefArea)) + QLatin1Char(']');
                i = r.end;
                continue;
            }
            const QChar c = text[i];
            if (c == QLatin1Char('"')) {
                int j = i + 1;
                for (;;) {
                    if (j >= n) return false;
                    if (text[j] == QLatin1Char('"')) {
                        if (j + 1 < n && text[j + 1] == QLatin1Char('"')) {
                            j += 2;
                            continue;
                        }
                        break;
                    }
                    ++j;
                }
                res += text.mid(i, j - i + 1);
                i = j + 1;
            } else if (c == QLatin1Char('\'')) {
                return false;   // (a quoted name that is not a reference: a name of a sheet in a place this cannot follow)
            } else if (c.isLetter() || c == QLatin1Char('_') || c == QLatin1Char('\\')) {
                int j = i;
                while (j < n && (text[j].isLetterOrNumber() || text[j] == QLatin1Char('_') || text[j] == QLatin1Char('.') || text[j] == QLatin1Char('\\'))) ++j;
                const QString word = text.mid(i, j - i);
                if (word.startsWith(QLatin1String("_xlpm."), Qt::CaseInsensitive)) return false;   // (a name a LET or LAMBDA gives: the standard has no such form)
                if (j < n && text[j] == QLatin1Char('(')) {
                    // (the later additions of the .xlsx form carry its prefix in the model's text: the standard's form of the name has the other one)
                    QString plain = word;
                    while (plain.startsWith(QLatin1String("_xlfn."), Qt::CaseInsensitive) || plain.startsWith(QLatin1String("_xlws."), Qt::CaseInsensitive)) plain.remove(0, 6);
                    res += odfFunctionName(plain);
                } else if (word.compare(QLatin1String("TRUE"), Qt::CaseInsensitive) == 0 || word.compare(QLatin1String("FALSE"), Qt::CaseInsensitive) == 0) {
                    res += word.toUpper() + QStringLiteral("()");
                } else {
                    res += word;
                }
                i = j;
            } else if (c == QLatin1Char('(')) {
                const bool call = i > 0 && (text[i - 1].isLetterOrNumber() || text[i - 1] == QLatin1Char('_') || text[i - 1] == QLatin1Char('.'));
                callStack.append(call);
                res += c;
                ++i;
            } else if (c == QLatin1Char(')')) {
                if (!callStack.isEmpty()) callStack.removeLast();
                res += c;
                ++i;
            } else if (c == QLatin1Char('{')) {
                ++brace;
                res += c;
                ++i;
            } else if (c == QLatin1Char('}')) {
                --brace;
                res += c;
                ++i;
            } else if (c == QLatin1Char(',')) {
                if (brace > 0) res += QLatin1Char(';');
                else if (!callStack.isEmpty() && !callStack.last()) res += QLatin1Char('~');
                else res += QLatin1Char(';');
                ++i;
            } else if (c == QLatin1Char(';') && brace > 0) {
                res += QLatin1Char('|');
                ++i;
            } else if (c == QLatin1Char(' ')) {
                // a space between two references is their intersection
                int j = i;
                while (j < n && text[j] == QLatin1Char(' ')) ++j;
                const QChar before = res.isEmpty() ? QChar() : res[res.size() - 1];
                if ((before == QLatin1Char(']') || before == QLatin1Char(')')) && j < n && (text[j] == QLatin1Char('[') || next < refs.size())) res += QLatin1Char('!');
                i = j;
            } else if (c == QLatin1Char('[')) {
                return false;
            } else if (c == QLatin1Char('#') && !res.isEmpty() && (res[res.size() - 1] == QLatin1Char(']') || res[res.size() - 1] == QLatin1Char(')'))) {
                return false;   // (the spill range operator A1#: the standard has none)
            } else {
                res += c;
                ++i;
            }
        }
        if (externalsWritten != externalAt.size()) return false;   // (a link number in front of something that is not cells: a name of the other workbook)
        *out = QStringLiteral("of:=") + res;
        return true;
    }

    QString names()
    {
        // the names of the workbook, and those of one sheet (inside its table)
        QString global;
        QHash<int, QString> local;
        for (const DefinedName &d : m_book.info().definedNames) {
            if (d.name.startsWith(QLatin1String("_xlnm."), Qt::CaseInsensitive)) {
                if (d.name.compare(QLatin1String("_xlnm.Print_Titles"), Qt::CaseInsensitive) == 0) m_printNames = true;
                continue;
            }
            int writtenSheet = -1;
            if (d.localSheet >= 0) {
                const auto at = m_placeToWritten.constFind(d.localSheet);
                if (at == m_placeToWritten.cend()) continue;
                writtenSheet = at.value();
            }
            QString xml;
            const QString base = m_sheetNames.isEmpty() ? QString() : QLatin1Char('$') + quoteSheet(m_sheetNames[std::max(0, writtenSheet)]) + QStringLiteral(".$A$1");
            // a name for cells
            std::vector<jp::calc::ReferenceAt> refs;
            jp::calc::ParseOptions opts;
            opts.limits = jp::calc::ParseLimits::grid();
            bool isRange = false;
            if (jp::calc::findReferences(d.ref, opts, &refs, false) && refs.size() == 1 && refs[0].start == 0 && refs[0].end == d.ref.size() && !refs[0].sheet1.isEmpty() && !refs[0].afterWorkbook) {
                const jp::calc::ReferenceAt &r = refs[0];
                QString address = odfRef(r.ref, r.sheet1, r.sheet2, true, true);
                if (r.ref.row1 == r.ref.row2 && r.ref.col1 == r.ref.col2 && r.sheet2.isEmpty()) {
                    // (a cell: the address says the range of one cell, as the other program writes it)
                    address = odfRef(r.ref, r.sheet1, r.sheet2, true, false);
                }
                xml = QStringLiteral("<table:named-range table:name=\"%1\" table:base-cell-address=\"%2\" table:cell-range-address=\"%3\"/>").arg(esc(d.name), esc(base), esc(address));
                isRange = true;
            }
            if (!isRange) {
                QString f;
                if (!toOpenFormula(d.ref, &f)) continue;
                xml = QStringLiteral("<table:named-expression table:name=\"%1\" table:base-cell-address=\"%2\" table:expression=\"%3\"/>").arg(esc(d.name), esc(base), esc(f.mid(4)));
            }
            if (writtenSheet < 0) global += xml;
            else local[writtenSheet] += xml;
        }
        m_localNames = local;
        return global.isEmpty() ? QString() : QStringLiteral("<table:named-expressions>") + global + QStringLiteral("</table:named-expressions>");
    }
    QHash<int, QString> m_localNames;
    NoteReadContext m_noteContext;   // (a comments part that more than one sheet names is read once, and the characters of the notes are counted for the workbook)
    bool m_explicitDefault = false;     // the sheet being written gives some columns or rows a look of their own
    QHash<quint64, QString> m_linkOf;   // the address a cell of the sheet being written links to, by row and column
    QHash<quint64, QString> m_linkTipOf;   // and its screen tip

    // ---- the sheets

    bool writeBody(QString *error)
    {
        for (size_t i = 0; i < m_written.size(); ++i) {
            if (m_cancelled && m_cancelled()) {
                *error = QCoreApplication::translate("Sheet", "The save was stopped.");
                return false;
            }
            if (!writeSheet(int(i), &m_body, error)) return false;
            if (m_body.size() > kMaxContentBytes) {
                trim(QCoreApplication::translate("Sheet", "the sheets after %1 (the document would be larger than any program reads)").arg(m_written[i].name));
                break;
            }
        }
        if (m_badFormats > 0) trim(QCoreApplication::translate("Sheet", "%1 number formats OpenDocument can't say (they show as General)").arg(m_badFormats));
        if (m_cellsCut > 0) trim(QCoreApplication::translate("Sheet", "%1 cells past the limit on cells in a copy").arg(m_cellsCut));
        return true;
    }

    // ---- conditional formats

    // The common style that has the look a rule applies (written once, named by its place among the workbook's looks); "Default" for a rule that has none.
    QString conditionalStyle(qint32 dxf, bool *lostLook)
    {
        const Styles &st = m_book.styles();
        if (dxf < 0 || dxf >= st.dxfs.size()) return QStringLiteral("Default");
        const DifferentialFormat &d = st.dxfs[dxf];
        // (named in the formats by the name a person sees, as the other program does; the style itself has the stored form of the name)
        const QString name = QStringLiteral("ConditionalStyle_%1").arg(dxf + 1);
        if (m_conditionalStyles.contains(dxf)) return name;
        m_conditionalStyles.insert(dxf);
        QString cell, text;
        if (d.hasFill) {
            const ColorSpec &c = d.fill.bg.isSet() ? d.fill.bg : d.fill.fg;
            if (c.isSet()) cell = QStringLiteral(" fo:background-color=\"#%1\"").arg(QString::number(st.resolve(c, 0xFFFFFF) & 0xFFFFFF, 16).rightJustified(6, QLatin1Char('0')));
        }
        if (d.hasBorder) {
            const BorderSpec &b = d.border;
            auto color = [&](const BorderSide &side) { return rgbText(side.color.isSet() ? st.resolve(side.color, 0) : 0); };
            auto side = [&](const char *name, const BorderSide &sd) {
                if (sd.style != BorderStyle::None) cell += QStringLiteral(" fo:border-%1=\"%2\"").arg(QLatin1String(name), borderText(sd, color(sd)));
            };
            side("left", b.left);
            side("right", b.right);
            side("top", b.top);
            side("bottom", b.bottom);
            if (b.diagonal.style != BorderStyle::None) {
                if (b.diagonalUp) cell += QStringLiteral(" style:diagonal-bl-tr=\"%1\"").arg(borderText(b.diagonal, color(b.diagonal)));
                if (b.diagonalDown) cell += QStringLiteral(" style:diagonal-tl-br=\"%1\"").arg(borderText(b.diagonal, color(b.diagonal)));
            }
        }
        if (d.fontColor.isSet()) text += QStringLiteral(" fo:color=\"#%1\"").arg(QString::number(st.resolve(d.fontColor, 0) & 0xFFFFFF, 16).rightJustified(6, QLatin1Char('0')));
        if (d.bold) text += QStringLiteral(" fo:font-weight=\"%1\"").arg(*d.bold ? QStringLiteral("bold") : QStringLiteral("normal"));
        if (d.italic) text += QStringLiteral(" fo:font-style=\"%1\"").arg(*d.italic ? QStringLiteral("italic") : QStringLiteral("normal"));
        if (d.strike) text += QStringLiteral(" style:text-line-through-style=\"%1\"").arg(*d.strike ? QStringLiteral("solid") : QStringLiteral("none"));
        if (d.underline) {
            const bool none = *d.underline == Underline::None, dbl = *d.underline == Underline::Double || *d.underline == Underline::DoubleAccounting;
            text += QStringLiteral(" style:text-underline-style=\"%1\"").arg(none ? QStringLiteral("none") : QStringLiteral("solid"));
            if (!none) text += QStringLiteral(" style:text-underline-type=\"%1\" style:text-underline-width=\"auto\" style:text-underline-color=\"font-color\"").arg(dbl ? QStringLiteral("double") : QStringLiteral("single"));
        }
        if (d.numberFormat) *lostLook = true;
        m_commonStyles += QStringLiteral("<style:style style:name=\"%1\" style:display-name=\"%2\" style:family=\"table-cell\" style:parent-style-name=\"Default\">").arg(ods::encodeStyleName(name), name);
        if (!cell.isEmpty()) m_commonStyles += QStringLiteral("<style:table-cell-properties%1/>").arg(cell);
        if (!text.isEmpty()) m_commonStyles += QStringLiteral("<style:text-properties%1/>").arg(text);
        m_commonStyles += QStringLiteral("</style:style>");
        return name;
    }

    // The sheet's conditional formats as the other program's element (calcext:conditional-formats): the rules in the order of their priority, those with the same ranges that stop at each
    // other as the entries of one format (there the first true condition is the only one that applies), and what the form cannot say named in the copy's list.
    QString conditionalFormats(const Sheet &sheet, const QString &sheetName)
    {
        if (sheet.conditionalFormats.isEmpty()) return QString();
        std::vector<const CondRule *> order;
        for (const CondRule &r : sheet.conditionalFormats) order.push_back(&r);
        std::stable_sort(order.begin(), order.end(), [](const CondRule *a, const CondRule *b) { return a->priority < b->priority; });
        const OdsFormulaOut say = [&](const QString &text, QString *out) {
            QString f;
            if (text.isEmpty() || !toOpenFormula(text, &f)) return false;
            if (f.startsWith(QLatin1String("of:="))) f.remove(0, 4);
            else if (f.startsWith(QLatin1String("of:"))) f.remove(0, 3);
            *out = f;
            return true;
        };
        struct Group {
            QString target, entries;
            bool open = false;   // the last entry stops at the next, which may then join it
        };
        std::vector<Group> groups;
        bool lostLook = false;
        qint64 lostKind = 0, lostFormula = 0, lostRange = 0;   // (the rules and ranges, counted)
        for (const CondRule *r : order) {
            QString target;
            CellRange first;
            bool badRange = false;   // (a rule is counted once, whatever number of its ranges the file cannot say)
            for (const CellRange &range : r->ranges) {
                if (!range.valid || range.row2 > 1048575 || range.col2 > 16383) {
                    badRange = true;
                    continue;
                }
                if (!first.valid) first = range;
                const QString a = quoteSheet(sheetName) + QLatin1Char('.') + cellName(range.row1, range.col1);
                target += (target.isEmpty() ? QString() : QStringLiteral(" ")) + (range.row1 == range.row2 && range.col1 == range.col2 ? a : a + QLatin1Char(':') + quoteSheet(sheetName) + QLatin1Char('.') + cellName(range.row2, range.col2));
            }
            if (badRange || target.isEmpty()) ++lostRange;   // (a rule on whole columns or rows of an .xlsx file has no cells the model can name)
            if (target.isEmpty()) continue;
            const bool styled = r->type != CondRule::Type::ColorScale && r->type != CondRule::Type::DataBar && r->type != CondRule::Type::IconSet;
            const QString style = styled ? conditionalStyle(r->dxf, &lostLook) : QString();
            QString xml, lost;
            const QString base = quoteSheet(sheetName) + QLatin1Char('.') + cellName(first.row1, first.col1);
            if (!odsCondEntryXml(*r, style, base, m_book.styles(), say, &xml, &lost)) {
                if (lost.isEmpty()) ++lostFormula;
                else ++lostKind;
                continue;
            }
            if (!groups.empty() && styled && groups.back().open && groups.back().target == target) {
                groups.back().entries += xml;
            } else {
                groups.push_back({target, xml, false});
            }
            groups.back().open = styled && r->stopIfTrue;
        }
        if (lostKind) m_features.foundOn(QCoreApplication::translate("Sheet", "conditional formats of a kind this file cannot say (a rule of standard deviations, or a kind of date it has no name for)"), sheetName, lostKind);
        if (lostFormula) m_features.foundOn(QCoreApplication::translate("Sheet", "conditional formats whose formula this kind of file cannot write"), sheetName, lostFormula);
        if (lostRange) m_features.foundOn(QCoreApplication::translate("Sheet", "conditional formats set on whole columns or whole rows"), sheetName, lostRange);
        if (lostLook) m_features.foundOn(QCoreApplication::translate("Sheet", "number formats in the look of a conditional format"), sheetName);
        if (groups.empty()) return QString();
        QString out = QStringLiteral("<calcext:conditional-formats>");
        for (const Group &g : groups) out += QStringLiteral("<calcext:conditional-format calcext:target-range-address=\"%1\">%2</calcext:conditional-format>").arg(esc(g.target), g.entries);
        return out + QStringLiteral("</calcext:conditional-formats>");
    }

    // ---- data validation

    // The cells a rule is for: runs of columns (with the rule's name), for each band of rows that has the same ones.
    struct ValidatedRun {
        quint32 col1, col2;
        QString name;
        bool operator==(const ValidatedRun &o) const { return col1 == o.col1 && col2 == o.col2 && name == o.name; }
    };
    struct ValidatedBand {
        quint32 row1, row2;
        std::vector<ValidatedRun> runs;
    };

    // The standard's rule of the model's, written once to the definitions (the name it has there); an empty name for one that cannot be said, or has nothing to say.
    QString validationName(const Validation &v, const QString &sheetName, bool *lost)
    {
        if (v.type == Validation::Type::Any && !v.showInput && !v.showError) return QString();
        CellRange first;
        for (const CellRange &r : v.ranges)
            if (r.valid && r.row2 <= 1048575 && r.col2 <= 16383) {
                first = r;
                break;
            }
        if (!first.valid) return QString();
        QString condition;
        const OdsFormulaOut say = [&](const QString &text, QString *out) {
            QString f;
            if (text.isEmpty() || !toOpenFormula(text, &f)) return false;
            if (f.startsWith(QLatin1String("of:="))) f.remove(0, 4);
            else if (f.startsWith(QLatin1String("of:"))) f.remove(0, 3);
            *out = f;
            return true;
        };
        if (!odsConditionOf(v, say, &condition)) {
            *lost = true;
            return QString();
        }
        QString body;
        if (!condition.isEmpty()) body += QStringLiteral(" table:condition=\"%1\"").arg(esc(condition));
        body += QStringLiteral(" table:allow-empty-cell=\"%1\"").arg(v.allowBlank ? QStringLiteral("true") : QStringLiteral("false"));
        if (!v.dropDown) body += QStringLiteral(" table:display-list=\"no\"");   // (the standard says "none", and the other spreadsheet program does not read it: it reads the "no" it writes)
        body += QStringLiteral(" table:base-cell-address=\"%1.%2\"").arg(quoteSheet(sheetName), cellName(first.row1, first.col1));
        body += QLatin1Char('>');
        if (v.showInput || !v.prompt.isEmpty() || !v.promptTitle.isEmpty()) {
            body += QStringLiteral("<table:help-message") + (v.promptTitle.isEmpty() ? QString() : QStringLiteral(" table:title=\"%1\"").arg(esc(v.promptTitle)))
                    + QStringLiteral(" table:display=\"%1\"").arg(v.showInput ? QStringLiteral("true") : QStringLiteral("false"));
            body += v.prompt.isEmpty() ? QStringLiteral("/>") : QLatin1Char('>') + textParagraphs(v.prompt) + QStringLiteral("</table:help-message>");
        }
        if (v.showError || !v.error.isEmpty() || !v.errorTitle.isEmpty()) {
            const QString kind = v.style == Validation::Style::Warning ? QStringLiteral("warning") : v.style == Validation::Style::Information ? QStringLiteral("information") : QStringLiteral("stop");
            body += QStringLiteral("<table:error-message table:message-type=\"%1\"").arg(kind) + (v.errorTitle.isEmpty() ? QString() : QStringLiteral(" table:title=\"%1\"").arg(esc(v.errorTitle)))
                    + QStringLiteral(" table:display=\"%1\"").arg(v.showError ? QStringLiteral("true") : QStringLiteral("false"));
            body += v.error.isEmpty() ? QStringLiteral("/>") : QLatin1Char('>') + textParagraphs(v.error) + QStringLiteral("</table:error-message>");
        }
        body += QStringLiteral("</table:content-validation>");
        auto at = m_validationNames.constFind(body);
        if (at != m_validationNames.cend()) return *at;
        const QString name = QStringLiteral("val%1").arg(++m_validationRules);
        m_validationDefs += QStringLiteral("<table:content-validation table:name=\"%1\"").arg(name) + body;
        m_validationNames.insert(body, name);
        return name;
    }

    // The bands of rows of a sheet and the runs of columns in each that a rule is for (a cell two rules cover has the first's), found by sweeping down the rows: the work is counted against the
    // cells a copy may write, and a whole column is one band.
    std::vector<ValidatedBand> validatedBands(const Sheet &sheet, const QString &sheetName)
    {
        struct Entry {
            quint32 row1, row2, col1, col2;
            int rule;
        };
        std::vector<Entry> entries;
        std::vector<QString> names;
        bool lost = false;
        for (const Validation &v : sheet.validations) {
            const QString name = validationName(v, sheetName, &lost);
            if (name.isEmpty()) continue;
            names.push_back(name);
            for (const CellRange &r : v.ranges)
                if (r.valid && r.row2 <= 1048575 && r.col2 <= 16383) entries.push_back({r.row1, r.row2, r.col1, r.col2, int(names.size()) - 1});
        }
        if (lost) m_features.foundOn(QCoreApplication::translate("Sheet", "data validation rules that use a cell reference this kind of file cannot write"), sheetName);
        std::vector<ValidatedBand> bands;
        if (entries.empty()) return bands;
        std::vector<qint64> points;
        for (const Entry &e : entries) {
            points.push_back(e.row1);
            points.push_back(qint64(e.row2) + 1);
        }
        std::sort(points.begin(), points.end());
        points.erase(std::unique(points.begin(), points.end()), points.end());
        std::vector<size_t> starting(entries.size());
        for (size_t i = 0; i < entries.size(); ++i) starting[i] = i;
        std::stable_sort(starting.begin(), starting.end(), [&](size_t a, size_t b) { return entries[a].row1 < entries[b].row1; });
        std::set<size_t> active;
        size_t nextStart = 0;
        qint64 work = 0;
        for (size_t p = 0; p + 1 < points.size(); ++p) {
            const qint64 at = points[p];
            for (auto it = active.begin(); it != active.end();) it = entries[*it].row2 < at ? active.erase(it) : std::next(it);
            while (nextStart < starting.size() && entries[starting[nextStart]].row1 <= at) active.insert(starting[nextStart++]);
            if (active.empty()) continue;
            work += qint64(active.size());
            if (work > kMaxCopyCells) {
                m_drawingNotes << QCoreApplication::translate("Sheet", "data validation on cells past the most a copy can hold");
                break;
            }
            std::map<quint32, std::pair<quint32, int>> painted;   // first column -> last column and rule
            for (const size_t k : active) {
                const Entry &e = entries[k];
                quint64 cur = e.col1;
                while (cur <= e.col2) {
                    const auto it = painted.upper_bound(quint32(cur));
                    if (it != painted.begin() && std::prev(it)->second.first >= cur) {
                        cur = quint64(std::prev(it)->second.first) + 1;
                        continue;
                    }
                    const quint64 stop = it == painted.end() ? quint64(e.col2) : std::min<quint64>(e.col2, quint64(it->first) - 1);
                    painted[quint32(cur)] = {quint32(stop), e.rule};
                    cur = stop + 1;
                }
            }
            ValidatedBand band;
            band.row1 = quint32(at);
            band.row2 = quint32(points[p + 1] - 1);
            for (const auto &[c1, rest] : painted) {
                if (!band.runs.empty() && band.runs.back().col2 + 1 == c1 && band.runs.back().name == names[size_t(rest.second)]) band.runs.back().col2 = rest.first;
                else band.runs.push_back({c1, rest.first, names[size_t(rest.second)]});
            }
            if (!bands.empty() && bands.back().row2 + 1 == band.row1 && bands.back().runs == band.runs) bands.back().row2 = band.row2;
            else bands.push_back(std::move(band));
        }
        return bands;
    }

    // The cells from column `from` up to (not including) `to`: empty ones, with the rule's name where a run covers them.
    static QString validatedCells(const std::vector<ValidatedRun> &runs, quint32 from, quint32 to)
    {
        QString out;
        auto plain = [&](quint32 n) {
            if (n == 1) out += QStringLiteral("<table:table-cell/>");
            else if (n > 1) out += QStringLiteral("<table:table-cell table:number-columns-repeated=\"%1\"/>").arg(n);
        };
        quint32 col = from;
        for (const ValidatedRun &r : runs) {
            if (r.col2 < col) continue;
            if (r.col1 >= to) break;
            const quint32 a = std::max(r.col1, col), b = std::min<quint32>(r.col2 + 1, to);
            plain(a - col);
            out += QStringLiteral("<table:table-cell table:number-columns-repeated=\"%1\" table:content-validation-name=\"%2\"/>").arg(b - a).arg(r.name);
            col = b;
        }
        plain(to - col);
        return out;
    }

    // `count` covered cells from column `from`: split where the rule changes, as the other spreadsheet program writes them (a covered cell keeps the name of its rule).
    static QString coveredRunXml(const std::vector<ValidatedRun> *runs, quint32 from, quint32 count)
    {
        QString out;
        auto piece = [&](quint32 n, const QString &name) {
            out += QStringLiteral("<table:covered-table-cell");
            if (n > 1) out += QStringLiteral(" table:number-columns-repeated=\"%1\"").arg(n);
            if (!name.isEmpty()) out += QStringLiteral(" table:content-validation-name=\"%1\"").arg(name);
            out += QStringLiteral("/>");
        };
        if (!runs) {
            piece(count, QString());
            return out;
        }
        quint32 col = from;
        const quint32 end = from + count;
        for (const ValidatedRun &r : *runs) {
            if (r.col2 < col) continue;
            if (r.col1 >= end) break;
            const quint32 a = std::max(r.col1, col), b = std::min<quint32>(r.col2 + 1, end);
            if (a > col) piece(a - col, QString());
            piece(b - a, r.name);
            col = b;
        }
        if (col < end) piece(end - col, QString());
        return out;
    }

    static QString validationOf(const std::vector<ValidatedRun> *runs, quint32 col)
    {
        if (!runs) return QString();
        for (const ValidatedRun &r : *runs)
            if (r.col1 <= col && col <= r.col2) return r.name;
        return QString();
    }

    bool writeSheet(int index, Spool *spool, QString *error)
    {
        const oldsave::Written &w = m_written[size_t(index)];
        Sheet sheet;
        if (w.place >= 0) {
            m_book.readSheet(w.place, &sheet);
            if (!sheet.error.isEmpty() && sheet.cells.cellCount() == 0 && sheet.error.contains(QLatin1String("not in the file"))) {
                *error = oldsave::sheetNote(w.name, sheet.error);
                return false;
            }
            m_features.note(sheet, w.name);
        }
        QString shapes = shapesOf(sheet, w, index, w.place);
        const QString formsXml = controlsOf(sheet, &shapes, w.place);
        // the notes of the sheet, by cell (a workbook read from an OpenDocument file has them in the model of its sheet, any other in its package)
        std::map<quint64, NoteInfo> noteMap;
        if (w.place >= 0) {
            bool leftOut = false;
            noteMap = m_book.foreignBook() ? noteInfosOf(sheet, kMaxNotes, &leftOut, &m_noteContext) : readSheetNoteInfos(m_book, w.place, &leftOut, kMaxNotes, &m_noteContext);
            // (a conversation's person ids and mentions have no place in the file: the comments, their replies, and which are resolved are kept)
            const QString personsLost = QCoreApplication::translate("Sheet", "conversations of comments (each is kept as a plain note)");
            if (!m_drawingNotes.contains(personsLost))
                for (const auto &entry : noteMap) {
                    const NoteInfo &ni = entry.second;
                    if (!ni.threaded || !ni.thread) continue;
                    const bool held = std::any_of(ni.thread->begin(), ni.thread->end(), [](const ThreadComment &c) { return !c.personId.isEmpty() || !c.userId.isEmpty() || !c.providerId.isEmpty() || !c.extra.isEmpty(); });
                    if (held) {
                        m_drawingNotes << personsLost;
                        break;
                    }
                }
            if (leftOut && m_noteContext.exhausted) m_drawingNotes << noteBookLimitMessage();   // (the notes of all the sheets together are bounded as those of one workbook are)
        }
        std::optional<odsdraw::Grid> noteGrid;
        m_views.append({w.name, sheet.view, w.place});
        const SheetEntry entry = m_book.info().sheets.value(w.place);
        QString tableStyle = QStringLiteral("ta%1").arg(index + 1);
        {
            QString props;
            if (entry.state != SheetState::Visible) props += QStringLiteral(" table:display=\"false\"");
            if (sheet.view.rightToLeft) props += QStringLiteral(" style:writing-mode=\"rl-tb\"");
            if (sheet.tabColor.isSet()) {
                const quint32 rgb = m_book.styles().resolve(sheet.tabColor, 0xFFFFFFFFu);
                if (rgb != 0xFFFFFFFFu) props += QStringLiteral(" tableooo:tab-color=\"%1\"").arg(rgbText(rgb));
            }
            m_styleXml += QStringLiteral("<style:style style:name=\"%1\" style:family=\"table\" style:master-page-name=\"%3\"><style:table-properties%2/></style:style>").arg(tableStyle, props, masterPageFor(sheet.page));
        }
        QString head = QStringLiteral("<table:table table:name=\"%1\" table:style-name=\"%2\"").arg(esc(w.name), tableStyle);
        if (sheet.isProtected) head += QStringLiteral(" table:protected=\"true\"");
        head += QStringLiteral(">");
        // the used area
        qint64 cellsPastCap = 0;
        const std::vector<PlacedCell> cells = oldsave::sortedCells(sheet, std::max<qint64>(0, kMaxCopyCells - m_cells) + 2000000, &cellsPastCap);
        m_cellsCut += cellsPastCap;
        m_linkOf.clear();
        m_linkTipOf.clear();
        {
            qint64 spread = 0;
            for (const LinkSpec &l : sheet.links) {
                if (!l.range.valid || (l.target.isEmpty() && l.location.isEmpty()) || l.range.cellCount() > 10000 || spread + l.range.cellCount() > 200000) continue;
                spread += l.range.cellCount();
                QString href = odsLinkFromModel(l.target);
                if (l.target.isEmpty()) {
                    // a place in this workbook: "Sheet2!B5" is "#Sheet2.B5", and "'Bob''s data'!B5:C6" is "#$'Bob''s data'.B5:.C6"
                    QString loc = l.location;
                    const int bang = int(loc.lastIndexOf(QLatin1Char('!')));
                    if (bang >= 0) {
                        QString name = loc.left(bang);
                        if (name.size() >= 2 && name.startsWith(QLatin1Char('\'')) && name.endsWith(QLatin1Char('\''))) name = name.mid(1, name.size() - 2).replace(QLatin1String("''"), QLatin1String("'"));
                        QString ref = loc.mid(bang + 1);
                        ref.replace(QLatin1Char(':'), QLatin1String(":."));
                        const QString quoted = quoteSheet(name);
                        loc = (quoted == name ? QString() : QStringLiteral("$")) + quoted + QLatin1Char('.') + ref;
                    }
                    href = QLatin1Char('#') + loc;
                }
                for (quint32 r = l.range.row1; r <= l.range.row2; ++r)
                    for (quint32 c = l.range.col1; c <= l.range.col2; ++c) {
                        m_linkOf.insert((quint64(r) << 20) | c, href);
                        if (!l.tip.isEmpty()) m_linkTipOf.insert((quint64(r) << 20) | c, l.tip);
                    }
            }
        }
        quint32 lastCol = 0;
        for (const PlacedCell &pc : cells) lastCol = std::max(lastCol, pc.col);
        // the merged ranges
        std::vector<CellRange> merges;
        qint64 mergesDropped = 0, coveredCells = 0;
        for (const CellRange &m : sheet.merges) {
            if (!m.valid || m.cellCount() < 2) continue;
            if (m.cellCount() > 1000000 || coveredCells + m.cellCount() > 5000000) {
                ++mergesDropped;
                continue;
            }
            coveredCells += m.cellCount();
            merges.push_back(m);
        }
        std::sort(merges.begin(), merges.end(), [](const CellRange &a, const CellRange &b) { return a.row1 != b.row1 ? a.row1 < b.row1 : a.col1 < b.col1; });
        if (mergesDropped > 0) trim(oldsave::sheetNote(w.name, QCoreApplication::translate("Sheet", "%1 merged ranges too large to write").arg(mergesDropped)));
        for (const CellRange &m : merges) lastCol = std::max(lastCol, m.col2);
        // columns
        QString columns;
        {
            QVector<ColumnSpan> cols = sheet.columns;
            std::stable_sort(cols.begin(), cols.end(), [](const ColumnSpan &a, const ColumnSpan &b) { return a.first < b.first; });
            QSet<quint32> columnBreaks;
            for (const PageBreak &b : sheet.page.colBreaks)
                if (b.manual && b.before < 16384) {
                    columnBreaks.insert(b.before);
                    lastCol = std::max(lastCol, b.before);   // (the column a page begins at is written)
                }
            const double defaultChars = sheet.format.defaultColWidth > 0 ? sheet.format.defaultColWidth : (sheet.format.baseColWidth > 0 ? sheet.format.baseColWidth + 0.71 : 8.43);
            auto widthPt = [&](double chars) { return chars * m_digit * 72.0 / 96.0; };
            for (const ColumnSpan &c : cols) lastCol = std::max<quint32>(lastCol, std::min<quint32>(c.last, 16383));
            quint32 at = 0;
            // the columns printed again on every page are a group of their own: the spans and the gaps are cut where the group begins and ends
            const bool titleCols = sheet.page.titles.hasCols && sheet.page.titles.col2 < 16384 && sheet.page.titles.col1 <= sheet.page.titles.col2;
            const quint32 tc1 = sheet.page.titles.col1, tc2 = sheet.page.titles.col2;
            bool tcOpen = false, tcDone = false;
            if (titleCols) {
                lastCol = std::max(lastCol, tc2);
                for (const quint32 cut : {tc1, tc2 + 1}) {
                    for (qsizetype k = 0; k < cols.size(); ++k)
                        if (cols[k].first < cut && cols[k].last >= cut) {
                            ColumnSpan rest = cols[k];
                            rest.first = cut;
                            cols[k].last = cut - 1;
                            cols.insert(k + 1, rest);
                            break;
                        }
                }
            }
            auto openTitles = [&]() {
                if (titleCols && !tcOpen && !tcDone && at == tc1) {
                    columns += QStringLiteral("<table:table-header-columns>");
                    tcOpen = true;
                }
            };
            auto closeTitles = [&]() {
                if (tcOpen && at > tc2) {
                    columns += QStringLiteral("</table:table-header-columns>");
                    tcOpen = false;
                    tcDone = true;
                }
            };
            // the columns from `from` to `to` as pieces: each column a page begins at is a piece of its own (the style says so), and the columns between are pieces without it
            auto pieces = [&](quint32 from, quint32 to) {
                std::vector<std::array<quint32, 3>> out;   // first, last, 1 when a page begins at it
                quint32 start = from;
                for (quint32 c = from; c <= to; ++c) {
                    if (!columnBreaks.contains(c)) continue;
                    if (c > start) out.push_back({start, c - 1, 0});
                    out.push_back({c, c, 1});
                    start = c + 1;
                }
                if (start <= to) out.push_back({start, to, 0});
                return out;
            };
            // (the empty cells of a column with no format of its own have the workbook's base look, which is named only when it was changed and is not the plain one)
            const bool baseNamed = m_book.defaultLookChanged() && !cellStyleFor(0).isEmpty();
            auto cellStyleOfColumn = [&](quint32 xf) {
                const QString name = xf || baseNamed ? cellStyleFor(xf) : QString();
                return name.isEmpty() ? QString() : QStringLiteral(" table:default-cell-style-name=\"%1\"").arg(name);
            };
            auto gap = [&](quint32 until) {
                while (until > at) {
                    quint32 stop = until;
                    if (titleCols && at < tc1 && until > tc1) stop = tc1;
                    else if (titleCols && at <= tc2 && until > tc2 + 1) stop = tc2 + 1;
                    openTitles();
                    for (const auto &piece : pieces(at, stop - 1))
                        columns += QStringLiteral("<table:table-column table:style-name=\"%1\" table:number-columns-repeated=\"%2\"%3/>").arg(columnStyleFor(widthPt(defaultChars), piece[2] != 0)).arg(piece[1] - piece[0] + 1).arg(cellStyleOfColumn(0));
                    at = stop;
                    closeTitles();
                }
            };
            for (const ColumnSpan &c : cols) {
                if (c.first < at) continue;
                const quint32 last = std::min<quint32>(c.last, 16383);
                if (c.first > lastCol && c.first >= at && !(c.hidden || c.style)) continue;
                gap(c.first);
                // (a width is a positive length in the standard: a column of no width, hidden or not, is written with the sheet's width, and jo:zero-width says it is none)
                const double chars = c.width > 0 ? c.width : defaultChars;
                openTitles();
                for (const auto &piece : pieces(c.first, last)) {
                    QString x = QStringLiteral("<table:table-column table:style-name=\"%1\"").arg(columnStyleFor(widthPt(chars), piece[2] != 0));
                    if (piece[1] > piece[0]) x += QStringLiteral(" table:number-columns-repeated=\"%1\"").arg(piece[1] - piece[0] + 1);
                    if (c.hidden) x += QStringLiteral(" table:visibility=\"collapse\"");
                    if (c.width == 0) x += QStringLiteral(" jo:zero-width=\"true\"");
                    x += cellStyleOfColumn(c.style);
                    columns += x + QStringLiteral("/>");
                }
                at = last + 1;
                closeTitles();
            }
            gap(baseNamed ? 16384 : lastCol + 1);
            if (tcOpen) columns += QStringLiteral("</table:table-header-columns>");
        }
        // print areas: the ranges the sheet prints (the head of the table is complete with them, and goes out with the columns before the rows)
        {
            QString print;
            if (sheet.page.hasPrintArea()) {
                for (const CellRange &r : sheet.page.printArea) {
                    if (!r.valid || r.row2 > 1048575 || r.col2 > 16383) continue;
                    print += (print.isEmpty() ? QString() : QStringLiteral(" ")) + quoteSheet(w.name) + QLatin1Char('.') + cellName(r.row1, r.col1) + QLatin1Char(':') + quoteSheet(w.name) + QLatin1Char('.') + cellName(r.row2, r.col2);
                }
            }
            if (!print.isEmpty()) head.insert(head.size() - 1, QStringLiteral(" table:print-ranges=\"%1\"").arg(esc(print)));
        }
        if (sheet.autoFilter.valid()) {
            bool unheld = false;
            m_databaseRanges += odsDatabaseRangeXml(sheet.autoFilter, quoteSheet(w.name), QStringLiteral("__Anonymous_Sheet_DB__%1").arg(index), &unheld);
        }
        spool->add(head.toUtf8() + formsXml.toUtf8() + shapes.toUtf8() + columns.toUtf8() + conditionalFormats(sheet, w.name).toUtf8());
        QMap<quint32, RowSpec> specs;
        for (const RowSpec &s : sheet.placedRowSpecs()) specs.insert(s.row, s);
        m_explicitDefault = m_book.defaultLookChanged() && !cellStyleFor(0).isEmpty();
        for (const ColumnSpan &c : sheet.columns)
            if (c.style && !cellStyleFor(c.style).isEmpty()) m_explicitDefault = true;
        for (const RowSpec &r : specs)
            if (r.customFormat && !cellStyleFor(r.style).isEmpty()) m_explicitDefault = true;
        // the cells of a row, with the merged ranges in it
        std::map<quint64, int> regionOf;
        struct Region {
            CellRange range;
        };
        std::vector<Region> regions;
        qint64 regionCells = 0;
        m_arraysAsValues.clear();
        for (const PlacedCell &pc : cells) {
            if (!(pc.cell.flags & (ArrayFormula | DataTable | SpillFormula))) continue;
            const CellRange r = sheet.formulaRange(pc.cell);
            if ((pc.cell.flags & SpillFormula) && r.cellCount() <= 1) continue;   // (a formula that spills into no more than its own cell is a formula like any other)
            // (one array may have a million cells, and all of a sheet's together two million, as in the .xls copy; past that, or with no range of its own, it is written as the values it has)
            if (!r.valid || r.row1 != pc.row || r.col1 != pc.col || r.cellCount() > 1000000 || regionCells + r.cellCount() > 2000000) {
                if (pc.cell.flags & (ArrayFormula | SpillFormula)) {
                    m_arraysAsValues.insert((quint64(pc.row) << 16) | pc.col);
                    ++m_formulasAsValues;
                    ++m_reasons[QCoreApplication::translate("Sheet", "an array formula with more cells than a copy writes")];
                }
                continue;
            }
            regionCells += r.cellCount();
            regions.push_back({r});
            if (pc.cell.flags & DataTable) {
                ++m_tablesAsValues;
                regions.back().range.valid = false;
                continue;
            }
            for (quint32 rr = r.row1; rr <= r.row2; ++rr)
                for (quint32 cc = r.col1; cc <= r.col2; ++cc) regionOf[(quint64(rr) << 16) | cc] = int(regions.size()) - 1;
        }
        // the cells a rule of data validation is for, by band of rows
        const std::vector<ValidatedBand> vBands = w.place >= 0 && !sheet.validations.isEmpty() ? validatedBands(sheet, w.name) : std::vector<ValidatedBand>();
        auto runsAt = [&](quint32 row) -> const std::vector<ValidatedRun> * {
            const auto it = std::lower_bound(vBands.begin(), vBands.end(), row, [](const ValidatedBand &b, quint32 r) { return b.row2 < r; });
            return it != vBands.end() && it->row1 <= row ? &it->runs : nullptr;
        };
        bool validationBytesOver = false;
        // the rows
        QString rowsXml;
        bool wroteRow = false;
        const quint32 tr1 = sheet.page.titles.row1, tr2 = sheet.page.titles.row2;
        const bool titleRows = sheet.page.titles.hasRows && tr1 <= tr2 && tr2 - tr1 < kMaxOdsTitleRows && tr2 < 1048576;
        if (sheet.page.titles.hasRows && !titleRows) trim(oldsave::sheetNote(w.name, QCoreApplication::translate("Sheet", "the rows printed again on every page (more than %1 of them)").arg(kMaxOdsTitleRows)));
        bool trOpen = false, trDone = false;
        {
            // the rows that matter: those with cells, with a size, with part of a merged range, or at the top of a page
            QVector<quint32> rowList;
            QSet<quint32> rowBreakSet;
            {
                QSet<quint32> seen;
                for (const PlacedCell &pc : cells)
                    if (seen.size() < 20000000 && !seen.contains(pc.row)) {
                        seen.insert(pc.row);
                        rowList.append(pc.row);
                    }
                for (auto it = specs.cbegin(); it != specs.cend(); ++it)
                    if (!seen.contains(it.key())) {
                        seen.insert(it.key());
                        rowList.append(it.key());
                    }
                for (const CellRange &m : merges)
                    for (quint32 r = m.row1; r <= m.row2; ++r)
                        if (!seen.contains(r)) {
                            seen.insert(r);
                            rowList.append(r);
                        }
                // (a cell with a note is not an empty one: its row is written)
                for (const auto &n : noteMap) {
                    const quint32 noteRow = quint32(n.first >> 32);
                    if (noteRow < 1048576 && quint32(n.first & 0xffffffffu) < 16384 && !seen.contains(noteRow)) {
                        seen.insert(noteRow);
                        rowList.append(noteRow);
                    }
                }
                for (const PageBreak &b : sheet.page.rowBreaks)
                    if (b.manual && b.before < 1048576) {
                        rowBreakSet.insert(b.before);
                        if (!seen.contains(b.before)) {
                            seen.insert(b.before);
                            rowList.append(b.before);
                        }
                    }
                // (the rows down to the last an object reaches are there, with the sheet's height, so that a reader finds the heights the objects were placed by)
                if (m_lastObjectRow > 0 && !seen.contains(m_lastObjectRow)) {
                    seen.insert(m_lastObjectRow);
                    rowList.append(m_lastObjectRow);
                }
                // (the rows printed again on every page are a group of their own: all of them are written, so that the group is whole)
                if (titleRows)
                    for (quint32 r = tr1; r <= tr2; ++r)
                        if (!seen.contains(r)) {
                            seen.insert(r);
                            rowList.append(r);
                        }
                std::sort(rowList.begin(), rowList.end());
            }
            // the cells by row
            QHash<quint32, QPair<size_t, size_t>> spanOfRow;
            for (size_t i = 0; i < cells.size();) {
                size_t j = i;
                while (j < cells.size() && cells[j].row == cells[i].row) ++j;
                spanOfRow.insert(cells[i].row, {i, j});
                i = j;
            }
            const double defaultHeight = sheet.format.defaultRowHeight > 0 ? sheet.format.defaultRowHeight : 15;
            quint32 nextRow = 0;
            size_t mergeStart = 0;   // the merges that begin at or before the row being written, in order
            std::vector<size_t> active;
            auto emptyRows = [&](quint32 until) {
                while (until > nextRow) {
                    wroteRow = true;
                    const auto band = std::lower_bound(vBands.begin(), vBands.end(), nextRow, [](const ValidatedBand &b, quint32 r) { return b.row2 < r; });
                    if (validationBytesOver || band == vBands.end() || band->row1 >= until) {
                        rowsXml += QStringLiteral("<table:table-row table:style-name=\"%1\" table:number-rows-repeated=\"%2\"><table:table-cell/></table:table-row>").arg(rowStyleFor(defaultHeight, false)).arg(until - nextRow);
                        nextRow = until;
                        break;
                    }
                    if (band->row1 > nextRow) {
                        rowsXml += QStringLiteral("<table:table-row table:style-name=\"%1\" table:number-rows-repeated=\"%2\"><table:table-cell/></table:table-row>").arg(rowStyleFor(defaultHeight, false)).arg(band->row1 - nextRow);
                        nextRow = band->row1;
                    }
                    const quint32 end = std::min<quint32>(until, band->row2 + 1);
                    if (spool->size() + rowsXml.size() > kMaxContentBytes) {
                        validationBytesOver = true;
                        trim(oldsave::sheetNote(w.name, QCoreApplication::translate("Sheet", "data validation from row %1 down (the file would be too big for other programs to open)").arg(nextRow + 1)));
                        continue;
                    }
                    const quint32 n = end - nextRow;
                    rowsXml += QStringLiteral("<table:table-row table:style-name=\"%1\"").arg(rowStyleFor(defaultHeight, false)) + (n > 1 ? QStringLiteral(" table:number-rows-repeated=\"%1\"").arg(n) : QString())
                               + QLatin1Char('>') + validatedCells(band->runs, 0, band->runs.back().col2 + 1) + QStringLiteral("</table:table-row>");
                    nextRow = end;
                }
            };
            for (qsizetype ri = 0; ri < rowList.size(); ++ri) {
                if (m_cancelled && ri % 2048 == 0 && m_cancelled()) {
                    *error = QCoreApplication::translate("Sheet", "The save was stopped.");
                    return false;
                }
                const quint32 row = rowList[ri];
                if (rowsXml.size() > (1 << 19)) {
                    spool->add(rowsXml.toUtf8());
                    rowsXml.clear();
                }
                if (spool->size() > kMaxContentBytes) {
                    trim(oldsave::sheetNote(w.name, QCoreApplication::translate("Sheet", "the rows from %1 on (the document would be larger than any program reads)").arg(row + 1)));
                    break;
                }
                emptyRows(row);
                if (titleRows && !trOpen && !trDone && row == tr1) {
                    rowsXml += QStringLiteral("<table:table-header-rows>");
                    trOpen = true;
                }
                while (mergeStart < merges.size() && merges[mergeStart].row1 <= row) active.push_back(mergeStart++);
                active.erase(std::remove_if(active.begin(), active.end(), [&](size_t k) { return merges[k].row2 < row; }), active.end());
                // what the row has, in order of column: cells, and covered runs
                struct Item {
                    quint32 col;
                    const PlacedCell *cell;   // null for a covered run
                    quint32 span;             // the columns it covers
                    quint32 rowSpan;          // rows (a merged range's first cell)
                    quint32 colSpan;
                    bool member = false;      // a cell inside an array's matrix, other than its first
                    const NoteInfo *note = nullptr;   // the note on the cell
                };
                std::vector<Item> items;
                std::vector<std::pair<quint32, quint32>> covered;   // columns covered in this row
                std::map<quint32, const NoteInfo *> coveredNotes;   // the notes on covered cells of this row, by column
                for (size_t k : active) {
                    const CellRange &m = merges[k];
                    if (row == m.row1) {
                        if (m.col1 < m.col2) covered.push_back({m.col1 + 1, m.col2});
                    } else {
                        covered.push_back({m.col1, m.col2});
                    }
                }
                CoveredRuns coveredRuns;
                coveredRuns.set(covered);
                covered = coveredRuns.runs();
                auto isCovered = [&](quint32 col) { return coveredRuns.contains(col); };
                const auto sp = spanOfRow.constFind(row);
                if (sp != spanOfRow.cend())
                    for (size_t k = sp->first; k < sp->second; ++k) {
                        if (stopNow()) {
                            *error = QCoreApplication::translate("Sheet", "The save was stopped.");
                            return false;
                        }
                        const PlacedCell &pc = cells[k];
                        if (pc.col > 16383 || isCovered(pc.col)) continue;
                        if (m_cells >= kMaxCopyCells) {
                            ++m_cellsCut;
                            continue;
                        }
                        const Cell &c = pc.cell;
                        if (c.type == CellType::Empty && !c.hasFormula() && c.style == 0) continue;
                        const auto ro = regionOf.find((quint64(pc.row) << 16) | pc.col);
                        const bool member = ro != regionOf.end() && !(regions[size_t(ro->second)].range.row1 == pc.row && regions[size_t(ro->second)].range.col1 == pc.col);
                        items.push_back({pc.col, &pc, 1, 1, 1, member});
                    }
                for (size_t k : active) {
                    const CellRange &m = merges[k];
                    if (row != m.row1) continue;
                    // the first cell of a merged range: it may have no cell of its own
                    bool found = false;
                    for (Item &it : items)
                        if (it.col == m.col1) {
                            it.rowSpan = m.row2 - m.row1 + 1;
                            it.colSpan = m.col2 - m.col1 + 1;
                            found = true;
                        }
                    if (!found) items.push_back({m.col1, nullptr, 1, m.row2 - m.row1 + 1, m.col2 - m.col1 + 1, false});
                }
                // the notes of the row: each on its cell (made if the cell has none, so that a cell with only a note is not an empty one)
                if (!noteMap.empty()) {
                    auto from = noteMap.lower_bound(noteKey(row, 0)), to = noteMap.lower_bound(noteKey(row + 1, 0));
                    if (row == 1048575) to = noteMap.end();
                    if (from != to) {
                        std::unordered_map<quint32, size_t> itemAt;
                        for (size_t k = 0; k < items.size(); ++k) itemAt[items[k].col] = k;
                        for (; from != to; ++from) {
                            const quint32 noteCol = quint32(from->first & 0xffffffffu);
                            if (noteCol > 16383) continue;
                            if (isCovered(noteCol)) {
                                coveredNotes[noteCol] = &from->second;   // (a covered cell may hold content: it is written on its own, out of the run that covers it)
                                continue;
                            }
                            const auto at = itemAt.find(noteCol);
                            if (at != itemAt.end()) items[at->second].note = &from->second;
                            else items.push_back({noteCol, nullptr, 1, 1, 1, false, &from->second});
                        }
                    }
                }
                for (const auto &c : covered) {
                    quint32 from = c.first;
                    for (auto at = coveredNotes.lower_bound(c.first); at != coveredNotes.end() && at->first <= c.second; ++at) {
                        if (at->first > from) items.push_back({from, nullptr, 0, 0, at->first - from, false});
                        items.push_back({at->first, nullptr, 0, 0, 1, false, at->second});
                        from = at->first + 1;
                    }
                    if (from <= c.second) items.push_back({from, nullptr, 0, 0, c.second - from + 1, false});
                }
                std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return a.col < b.col; });
                // the row
                QString rx = QStringLiteral("<table:table-row");
                const auto spec = specs.constFind(row);
                if (spec != specs.cend()) {
                    const double h = spec->height >= 0 ? spec->height : defaultHeight;
                    rx += QStringLiteral(" table:style-name=\"%1\"").arg(rowStyleFor(h, spec->customHeight, rowBreakSet.contains(row)));
                    if (spec->hidden) rx += spec->filtered ? QStringLiteral(" table:visibility=\"filter\"") : QStringLiteral(" table:visibility=\"collapse\"");
                    if (spec->customFormat && !cellStyleFor(spec->style).isEmpty()) rx += QStringLiteral(" table:default-cell-style-name=\"%1\"").arg(cellStyleFor(spec->style));
                } else {
                    rx += QStringLiteral(" table:style-name=\"%1\"").arg(rowStyleFor(defaultHeight, false, rowBreakSet.contains(row)));
                }
                rx += QStringLiteral(">");
                quint32 col = 0;
                const std::vector<ValidatedRun> *rowRuns = runsAt(row);
                for (const Item &it : items) {
                    if (it.col < col) continue;
                    if (it.col > col) {
                        rx += rowRuns ? validatedCells(*rowRuns, col, it.col) : it.col - col == 1 ? QStringLiteral("<table:table-cell/>") : QStringLiteral("<table:table-cell table:number-columns-repeated=\"%1\"/>").arg(it.col - col);
                        col = it.col;
                    }
                    if (!it.cell && it.span == 0 && it.note) {
                        // (a covered cell with a note)
                        if (!noteGrid) noteGrid.emplace(gridOf(sheet));
                        const QString name = validationOf(rowRuns, it.col);
                        rx += QStringLiteral("<table:covered-table-cell") + (name.isEmpty() ? QString() : QStringLiteral(" table:content-validation-name=\"%1\"").arg(name)) + QLatin1Char('>')
                              + annotationXml(*it.note, row, it.col, *noteGrid) + QStringLiteral("</table:covered-table-cell>");
                        col += 1;
                        continue;
                    }
                    if (!it.cell && it.span == 0) {
                        rx += coveredRunXml(rowRuns, it.col, it.colSpan);
                        col += it.colSpan;
                        continue;
                    }
                    QString noteXml;
                    if (it.note) {
                        if (!noteGrid) noteGrid.emplace(gridOf(sheet));
                        noteXml = annotationXml(*it.note, row, it.col, *noteGrid);
                    }
                    const QString validation = validationOf(rowRuns, it.col);
                    rx += cellXml(sheet, it.cell, it.rowSpan, it.colSpan, it.member, noteXml, validation);
                    col += 1;
                }
                if (rowRuns && rowRuns->back().col2 >= col) rx += validatedCells(*rowRuns, col, rowRuns->back().col2 + 1);
                rx += QStringLiteral("</table:table-row>");
                wroteRow = true;
                rowsXml += rx;
                nextRow = row + 1;
                if (trOpen && row == tr2) {
                    rowsXml += QStringLiteral("</table:table-header-rows>");
                    trOpen = false;
                    trDone = true;
                }
            }
            if (trOpen) rowsXml += QStringLiteral("</table:table-header-rows>");
            // (the rows of validation after the last row that has anything else)
            if (!vBands.empty()) emptyRows(vBands.back().row2 + 1);
        }
        // (a table has at least one row in the standard: a sheet with no cell gets an empty one)
        if (!wroteRow) rowsXml += QStringLiteral("<table:table-row><table:table-cell/></table:table-row>");
        spool->add(rowsXml.toUtf8());
        QString tail;
        const QString localNames = m_localNames.value(index);
        if (!localNames.isEmpty()) tail += QStringLiteral("<table:named-expressions>") + localNames + QStringLiteral("</table:named-expressions>");
        spool->add(tail.toUtf8() + "</table:table>");
        return true;
    }

    // ---- cells

    static QString textParagraphs(const QString &text)
    {
        // each line a paragraph; runs of spaces and tabs as the standard writes them
        QString out;
        QString normal = text;
        normal.replace(QLatin1String("\r\n"), QLatin1String("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));   // (a line break is a new paragraph, whichever way the text had it)
        const QStringList lines = normal.split(QLatin1Char('\n'));
        for (const QString &line0 : lines) {
            QString line = line0;
            line.remove(QLatin1Char('\r'));
            QString p = QStringLiteral("<text:p>");
            int i = 0;
            while (i < line.size()) {
                const QChar c = line[i];
                if (c == QLatin1Char(' ')) {
                    int j = i;
                    while (j < line.size() && line[j] == QLatin1Char(' ')) ++j;
                    const int run = j - i;
                    if (i == 0 || run > 1) {
                        // the first of a run is a plain space unless the run is at the start
                        if (i > 0) {
                            p += QStringLiteral(" ");
                            if (run > 1) p += QStringLiteral("<text:s text:c=\"%1\"/>").arg(run - 1);
                        } else {
                            p += QStringLiteral("<text:s text:c=\"%1\"/>").arg(run);
                        }
                    } else {
                        p += QStringLiteral(" ");
                    }
                    i = j;
                } else if (c == QLatin1Char('\t')) {
                    p += QStringLiteral("<text:tab/>");
                    ++i;
                } else {
                    int j = i;
                    while (j < line.size() && line[j] != QLatin1Char(' ') && line[j] != QLatin1Char('\t')) ++j;
                    p += esc(line.mid(i, j - i));
                    i = j;
                }
            }
            out += p + QStringLiteral("</text:p>");
        }
        return out;
    }

    static QString errorName(int error) { return errorText(CellError(error)); }

    QString shownText(const Cell &c, quint32 xf) const
    {
        const Styles &st = m_book.styles();
        if (c.type == CellType::Bool) return c.number != 0 ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
        const QString code = st.fileFormatCode(xf);
        if (code.isEmpty() || code == QLatin1String("General")) return QString::number(c.number, 'g', 15);
        const jp::calc::NumberFormat f(code);
        if (!f.isValid()) return QString::number(c.number, 'g', 15);
        const jp::calc::Formatted r = f.format(c.number, m_book.info().dateSystem);
        return r.failed ? QString::number(c.number, 'g', 15) : r.text;
    }

    // A cell of the row: `covered` for a cell inside the matrix of an array formula (it holds a value and no formula).
    // A note as the standard's annotation: shown or not, its size and place (in points from the sheet's top left), who wrote it, and its text as paragraphs.
    QString annotationXml(const NoteInfo &note, quint32 row, quint32 col, const odsdraw::Grid &grid) const
    {
        QString x = QStringLiteral("<office:annotation office:display=\"%1\"").arg(note.shown ? QStringLiteral("true") : QStringLiteral("false"));
        double bx = 0, by = 0, bw = 0, bh = 0;
        if (noteBoxToOds(note.box, row, col, grid, &bx, &by, &bw, &bh))
            x += QStringLiteral(" svg:width=\"%1pt\" svg:height=\"%2pt\" svg:x=\"%3pt\" svg:y=\"%4pt\"").arg(bw, 0, 'f', 2).arg(bh, 0, 'f', 2).arg(bx, 0, 'f', 2).arg(by, 0, 'f', 2);
        // A conversation is one annotation, as it always was: the words of every comment in it (the other programs read one annotation to a cell), and, for this program, the comments
        // themselves in our own extension after the words (odfthread.h); `loext:resolved` says the whole conversation is resolved. A reader takes the comments only while the words are still those.
        const bool conversation = note.threaded && note.thread && !note.thread->empty() && threadWords(*note.thread) == note.text;
        if (conversation && threadResolved(*note.thread)) x += QStringLiteral(" loext:resolved=\"true\"");
        x += QStringLiteral(">");
        if (!note.author.isEmpty()) x += QStringLiteral("<dc:creator>") + esc(note.author) + QStringLiteral("</dc:creator>");
        if (!note.date.isEmpty()) x += QStringLiteral("<dc:date>") + esc(note.date) + QStringLiteral("</dc:date>");
        x += textParagraphs(note.text);
        if (conversation) {
            x += QStringLiteral("<jo:thread office:process-content=\"false\">");
            for (const ThreadComment &c : *note.thread) {
                x += QStringLiteral("<jo:comment jo:id=\"") + esc(c.id) + QLatin1Char('"');
                if (!c.parentId.isEmpty()) x += QStringLiteral(" jo:parent=\"") + esc(c.parentId) + QLatin1Char('"');
                if (!c.author.isEmpty()) x += QStringLiteral(" jo:author=\"") + esc(c.author) + QLatin1Char('"');
                if (!c.time.isEmpty()) x += QStringLiteral(" jo:date=\"") + esc(c.time) + QLatin1Char('"');
                if (c.done) x += QStringLiteral(" jo:resolved=\"true\"");
                x += QLatin1Char('>') + esc(c.text) + QStringLiteral("</jo:comment>");
            }
            x += QStringLiteral("</jo:thread>");
        }
        return x + QStringLiteral("</office:annotation>");
    }

    QString cellXml(const Sheet &sheet, const PlacedCell *pc, quint32 rowSpan, quint32 colSpan, bool covered, const QString &noteXml = QString(), const QString &validation = QString())
    {
        QString x = covered ? QStringLiteral("<table:covered-table-cell") : QStringLiteral("<table:table-cell");
        if (!validation.isEmpty()) x += QStringLiteral(" table:content-validation-name=\"%1\"").arg(validation);
        if (!pc) {
            if (rowSpan > 1) x += QStringLiteral(" table:number-rows-spanned=\"%1\"").arg(rowSpan);
            if (colSpan > 1) x += QStringLiteral(" table:number-columns-spanned=\"%1\"").arg(colSpan);
            return noteXml.isEmpty() ? x + QStringLiteral("/>") : x + QStringLiteral(">") + noteXml + QStringLiteral("</table:table-cell>");
        }
        const Cell &c = pc->cell;
        ++m_cells;
        const QString styleName = cellStyleFor(c.style);
        // (a cell with no style of its own takes the look of its column or row: one that is to be plain says so, where the sheet gives columns or rows a look)
        if (!styleName.isEmpty()) x += QStringLiteral(" table:style-name=\"%1\"").arg(styleName);
        else if (m_explicitDefault) x += QStringLiteral(" table:style-name=\"Default\"");
        if (rowSpan > 1) x += QStringLiteral(" table:number-rows-spanned=\"%1\"").arg(rowSpan);
        if (colSpan > 1) x += QStringLiteral(" table:number-columns-spanned=\"%1\"").arg(colSpan);
        // the formula
        if (covered) {
            // (a cell of an array's matrix has the value, and the formula is the first cell's)
        } else if ((c.flags & (ArrayFormula | SpillFormula)) && m_arraysAsValues.contains((quint64(pc->row) << 16) | pc->col)) {
            // (an array too large for the copy: its value only; counted when it was found)
        } else if (c.hasFormula() && !(c.flags & DataTable)) {
            QString f;
            const QString text = singleCalls(sheet.formulaText(c), SingleMode::CallDropped);   // (no such call there: the old rule is what a formula has)
            // (a formula the standard has no way to say is written as main writes it for other programs, the value alone, and our own attribute holds the model's text; a formula that names another
            // workbook by its number is not given one, as the number is only right beside the list of links of this file)
            const bool standard = !text.isEmpty() && toOpenFormula(text, &f);
            QHash<int, int> linkedAt;
            if (!standard && !text.isEmpty()) withoutLinkNumbers(text, &linkedAt);
            const bool own = !standard && !text.isEmpty() && text.size() <= kMaxOwnFormChars && linkedAt.isEmpty();
            if (!standard && !own) {
                ++m_reasons[text.isEmpty() ? QStringLiteral("no text") : QStringLiteral("a reference or name OpenFormula cannot say")];
                ++m_formulasAsValues;
            } else {
                if (standard) x += QStringLiteral(" table:formula=\"%1\"").arg(esc(f));
                else x += QStringLiteral(" jo:formula=\"%1\"").arg(esc(text));
                if (c.flags & (ArrayFormula | SpillFormula)) {
                    const CellRange r = sheet.formulaRange(c);
                    const QString cols = QString::number(r.col2 - r.col1 + 1), rows = QString::number(r.row2 - r.row1 + 1);
                    if (r.valid && standard && (!(c.flags & SpillFormula) || r.cellCount() > 1)) x += QStringLiteral(" table:number-matrix-columns-spanned=\"%1\" table:number-matrix-rows-spanned=\"%2\"").arg(cols, rows);
                    if (r.valid && own && (!(c.flags & SpillFormula) || r.cellCount() > 1)) x += QStringLiteral(" jo:matrix-columns=\"%1\" jo:matrix-rows=\"%2\"").arg(cols, rows);
                    if (r.valid && (c.flags & SpillFormula)) x += QStringLiteral(" jo:spill=\"true\"");   // (other programs read it as an array; ours spills again)
                }
                ++m_formulas;
            }
        } else if (c.flags & DataTable) {
            ++m_formulasAsValues;
        }
        // the value
        QString paragraphs;
        switch (c.type) {
        case CellType::Empty: break;
        case CellType::Number:
        case CellType::Date: {
            if (!std::isfinite(c.number)) {
                // (a number that is not one is the error the other form gives it)
                x += QStringLiteral(" office:value-type=\"string\" office:string-value=\"\" calcext:value-type=\"error\"");
                paragraphs = QStringLiteral("<text:p>#NUM!</text:p>");
                break;
            }
            const QString lit = QString::number(c.number, 'g', 17);
            x += QStringLiteral(" office:value-type=\"float\" office:value=\"%1\" calcext:value-type=\"float\"").arg(lit);
            paragraphs = QStringLiteral("<text:p>") + esc(shownText(c, c.style)) + QStringLiteral("</text:p>");
            break;
        }
        case CellType::Bool:
            x += QStringLiteral(" office:value-type=\"boolean\" office:boolean-value=\"%1\" calcext:value-type=\"boolean\"").arg(c.number != 0 ? QStringLiteral("true") : QStringLiteral("false"));
            paragraphs = QStringLiteral("<text:p>") + shownText(c, c.style) + QStringLiteral("</text:p>");
            break;
        case CellType::Error:
            x += QStringLiteral(" office:value-type=\"string\" office:string-value=\"\" calcext:value-type=\"error\"");
            paragraphs = QStringLiteral("<text:p>") + esc(errorName(int(c.number))) + QStringLiteral("</text:p>");
            break;
        case CellType::SharedString:
        case CellType::InlineString:
        case CellType::FormulaString: {
            bool cut = false;
            QString text = oldsave::cutText(oldsave::textOf(sheet, m_book.sharedStrings(), c), &cut);
            if (cut) ++m_textsCut;
            m_textTotal += text.size();
            if (m_textTotal > kMaxCopyTextTotal) text.clear();
            x += QStringLiteral(" office:value-type=\"string\" calcext:value-type=\"string\"");
            paragraphs = textParagraphs(text);
            break;
        }
        }
        if (!covered && !m_linkOf.isEmpty() && (c.type != CellType::Empty)) {
            const auto link = m_linkOf.constFind((quint64(pc->row) << 20) | pc->col);
            if (link != m_linkOf.cend()) {
                // the text of the cell is the text of the link
                const QString tip = m_linkTipOf.value((quint64(pc->row) << 20) | pc->col);
                const QString open = QStringLiteral("<text:a xlink:href=\"%1\" xlink:type=\"simple\"%2>").arg(esc(link.value()), tip.isEmpty() ? QString() : QStringLiteral(" office:title=\"%1\"").arg(esc(tip)));
                if (paragraphs.startsWith(QLatin1String("<text:p>"))) {
                    paragraphs.replace(QLatin1String("<text:p>"), QStringLiteral("<text:p>") + open);
                    paragraphs.replace(QLatin1String("</text:p>"), QStringLiteral("</text:a></text:p>"));
                }
            }
        }
        const QString closing = covered ? QStringLiteral("</table:covered-table-cell>") : QStringLiteral("</table:table-cell>");
        if (c.type == CellType::Empty) return noteXml.isEmpty() ? x + QStringLiteral("/>") : x + QStringLiteral(">") + noteXml + closing;
        return x + QStringLiteral(">") + noteXml + paragraphs + closing;
    }

public:
    qint64 m_textsCut = 0;
    QStringList textsTrimmed() const { return m_textsCut > 0 ? QStringList{QCoreApplication::translate("Sheet", "%1 texts cut to 32,767 characters").arg(m_textsCut)} : QStringList(); }
};

} // namespace

qint64 odsCoveredWorkForTest() { return g_coveredWork.load(); }
qint64 odsCoveredLookupsForTest() { return g_coveredLookups.load(); }

bool saveOds(const Workbook &book, QByteArray *out, CopyReport *report, QString *error, const std::function<bool()> &cancelled)
{
    QString message;
    OdsWriter w(book, report, cancelled);
    const bool ok = w.run(out, &message);
    if (ok && report) report->trimmed << w.textsTrimmed();
    if (error) *error = message;
    return ok && message.isEmpty();
}

} // namespace jp::office::sheet
