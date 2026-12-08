#include "sheet/odspivot.h"

#include "calc/numfmt.h"
#include "calc/value.h"
#include "core/syslocale.h"
#include "office/xmlstream.h"
#include "sheet/cellref.h"
#include "sheet/odsformula.h"
#include "sheet/pivot.h"
#include "sheet/pivotbook.h"
#include "sheet/sheetreader.h"
#include "sheet/styles.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QLocale>
#include <QSet>
#include <QXmlStreamReader>

#include <algorithm>
#include <memory>

namespace jp::office::sheet {

namespace {

constexpr QLatin1String NS_TABLE("urn:oasis:names:tc:opendocument:xmlns:table:1.0");

// "Sheet1!$A$1:$B$2" (what odfRangeToText gives) as the sheet's name and the cells.
bool splitSheetRange(const QString &text, QString *sheet, CellRange *range)
{
    const qsizetype bang = text.lastIndexOf(QLatin1Char('!'));
    if (bang <= 0) return false;
    QString name = text.left(bang);
    if (name.size() > 1 && name.startsWith(QLatin1Char('\'')) && name.endsWith(QLatin1Char('\''))) name = name.mid(1, name.size() - 2).replace(QLatin1String("''"), QLatin1String("'"));
    QString ref = text.mid(bang + 1);
    ref.remove(QLatin1Char('$'));
    if (!parseRangeRef(ref, range) || !range->valid) return false;
    *sheet = name;
    return true;
}

bool addressOf(const QString &odfAddress, const QHash<QString, QString> &renames, QString *sheet, CellRange *range)
{
    bool ok = false;
    const QString text = odfRangeToText(odfAddress, &ok, &renames);
    return ok && splitSheetRange(text, sheet, range);
}

// ---- reading the elements

class DefReader {
public:
    DefReader(const QHash<QString, QString> &renames) : m_renames(renames) {}

    // `bytes`: the root's start tag, one table's element, the root's end tag.
    OdsPivotDef read(const QByteArray &bytes)
    {
        OdsPivotDef def;
        QBuffer buffer;
        buffer.setData(bytes);
        buffer.open(QIODevice::ReadOnly);
        jp::office::XmlGuardDevice guard(&buffer, qint64(1) << 20);
        guard.open(QIODevice::ReadOnly);
        QXmlStreamReader x(&guard);
        qint64 members = 0, depth = 0;
        OdsPivotField *field = nullptr;
        bool inSubtotals = false, inMembers = false;
        while (!x.atEnd()) {
            const QXmlStreamReader::TokenType token = x.readNext();
            if (token == QXmlStreamReader::EndElement) {
                --depth;
                const QStringView n = x.name();
                if (x.namespaceUri() == NS_TABLE) {
                    if (n == QLatin1String("data-pilot-field")) field = nullptr;
                    else if (n == QLatin1String("data-pilot-subtotals")) inSubtotals = false;
                    else if (n == QLatin1String("data-pilot-members")) inMembers = false;
                }
                continue;
            }
            if (token != QXmlStreamReader::StartElement) continue;
            if (++depth > 64) {
                fail(&def, QCoreApplication::translate("jp::office::sheet::OdsPivot", "a setup nested deeper than any real one"));
                break;
            }
            if (x.namespaceUri() != NS_TABLE) continue;
            const QStringView n = x.name();
            const QXmlStreamAttributes a = x.attributes();
            auto at = [&](const char *name) { return a.value(NS_TABLE, QLatin1String(name)).toString(); };
            if (n == QLatin1String("data-pilot-table")) {
                if (depth > 2) continue;
                def.name = at("name").left(kMaxOdsPivotName);
                const QString grand = at("grand-total");
                if (!grand.isEmpty() && grand != QLatin1String("both")) {
                    def.grandRows = grand == QLatin1String("row");
                    def.grandColumns = grand == QLatin1String("column");
                }
                if (!addressOf(at("target-range-address"), m_renames, &def.targetSheet, &def.target)) fail(&def, QCoreApplication::translate("jp::office::sheet::OdsPivot", "a place that can't be read"));
            } else if (n == QLatin1String("source-cell-range")) {
                if (!addressOf(at("cell-range-address"), m_renames, &def.sourceSheet, &def.source)) fail(&def, QCoreApplication::translate("jp::office::sheet::OdsPivot", "data that can't be read"));
            } else if (n == QLatin1String("filter") || n == QLatin1String("source-filter")) {
                fail(&def, QCoreApplication::translate("jp::office::sheet::OdsPivot", "a filter on the data"));
            } else if (n == QLatin1String("database-source-table") || n == QLatin1String("database-source-query") || n == QLatin1String("database-source-sql")
                       || n == QLatin1String("source-service") || n == QLatin1String("source-named-range")) {
                fail(&def, QCoreApplication::translate("jp::office::sheet::OdsPivot", "data from outside the workbook"));
            } else if (n == QLatin1String("data-pilot-field")) {
                if (qint64(def.fields.size()) >= kMaxOdsPivotFields) {
                    fail(&def, QCoreApplication::translate("jp::office::sheet::OdsPivot", "more fields than are kept"));
                    break;
                }
                def.fields.emplace_back();
                field = &def.fields.back();
                field->source = at("source-field-name");
                field->orientation = at("orientation");
                field->function = at("function");
                field->dataLayout = at("is-data-layout-field") == QLatin1String("true");
                field->hasSelectedPage = a.hasAttribute(NS_TABLE, QLatin1String("selected-page"));
                field->selectedPage = at("selected-page");
                if (a.value(QLatin1String("urn:org:documentfoundation:names:experimental:loext:xmlns"), QLatin1String("ignore-selected-page")) == QLatin1String("true")) field->hasSelectedPage = false;
                for (const QXmlStreamAttribute &attribute : a)
                    if (attribute.name() == QLatin1String("display-name")) field->displayName = attribute.value().toString().left(kMaxOdsPivotName);
            } else if (!field) {
                continue;
            } else if (n == QLatin1String("data-pilot-subtotals")) {
                inSubtotals = true;
                field->subtotalsGiven = true;
            } else if (n == QLatin1String("data-pilot-subtotal") && inSubtotals) {
                if (field->subtotals.size() < kPivotMaxSubtotalKinds * 2) field->subtotals << at("function");
            } else if (n == QLatin1String("data-pilot-members")) {
                inMembers = true;
            } else if (n == QLatin1String("data-pilot-member") && inMembers) {
                if (++members > kMaxOdsPivotMembers) {
                    fail(&def, QCoreApplication::translate("jp::office::sheet::OdsPivot", "more members than are kept"));
                    break;
                }
                if (at("display") == QLatin1String("false")) field->hiddenMembers << at("name");
                if (at("show-details") == QLatin1String("false")) field->collapsedMembers << at("name");
            } else if (n == QLatin1String("data-pilot-sort-info")) {
                field->sortMode = at("sort-mode");
                field->sortOrder = at("order");
                field->sortDataField = at("data-field");
            } else if (n == QLatin1String("data-pilot-display-info")) {
                if (at("enabled") != QLatin1String("false")) fail(&def, QCoreApplication::translate("jp::office::sheet::OdsPivot", "the top or bottom items"));
            } else if (n == QLatin1String("data-pilot-layout-info")) {
                field->addEmptyLines = at("add-empty-lines") == QLatin1String("true");
            } else if (n == QLatin1String("data-pilot-field-reference")) {
                field->reference = at("type");
                field->referenceField = at("field-name");
                field->referenceMember = at("member-name");
                field->referenceMemberType = at("member-type");
            } else if (n == QLatin1String("data-pilot-groups") || n == QLatin1String("data-pilot-group")) {
                fail(&def, QCoreApplication::translate("jp::office::sheet::OdsPivot", "grouping"));
            }
        }
        if (x.hasError() || guard.refused()) fail(&def, QCoreApplication::translate("jp::office::sheet::OdsPivot", "a setup that can't be read"));
        if (def.sourceSheet.isEmpty() && def.whyNot.isEmpty()) fail(&def, QCoreApplication::translate("jp::office::sheet::OdsPivot", "data from outside the workbook"));
        return def;
    }

private:
    static void fail(OdsPivotDef *def, const QString &why)
    {
        if (!def->whyNot.contains(why)) def->whyNot << why;
    }
    const QHash<QString, QString> &m_renames;
};

} // namespace

std::vector<OdsPivotDef> readOdsPivotDefs(const QByteArray &content, const QByteArray &head, const QByteArray &tail, const QHash<QString, QString> &sheetNames)
{
    std::vector<OdsPivotDef> out;
    static const QByteArrayView open("<table:data-pilot-table"), close("</table:data-pilot-table>");
    const QByteArrayView view(content);
    DefReader reader(sheetNames);
    qsizetype pos = 0;
    while (qint64(out.size()) < kMaxOdsPivotsRead) {
        const qsizetype at = view.indexOf(open, pos);
        if (at < 0) break;
        pos = at + open.size();
        if (pos >= view.size()) break;
        const char next = view[pos];
        if (next != ' ' && next != '>' && next != '/' && next != '\t' && next != '\n' && next != '\r') continue;   // (the container, data-pilot-tables)
        // the end of the start tag (a ">" inside an attribute's value does not end it), then of the element
        qsizetype te = pos;
        char quote = 0;
        for (; te < view.size(); ++te) {
            const char c = view[te];
            if (quote) {
                if (c == quote) quote = 0;
            } else if (c == '"' || c == '\'') {
                quote = c;
            } else if (c == '>') {
                break;
            }
        }
        if (te >= view.size()) break;
        qsizetype end = te + 1;
        if (view[te - 1] != '/') {
            const qsizetype c = view.indexOf(close, te);
            if (c < 0) break;
            end = c + close.size();
        }
        const qsizetype size = end - at;
        if (size > kMaxOdsPivotBytes) {
            OdsPivotDef def;
            def.whyNot << QCoreApplication::translate("jp::office::sheet::OdsPivot", "a setup bigger than any real one");
            out.push_back(def);
        } else {
            QByteArray bytes = head;
            bytes.append(view.mid(at, size).data(), size);
            bytes.append(tail);
            out.push_back(reader.read(bytes));
        }
        pos = end;
    }
    return out;
}

// ---- making the model's tables

namespace {

struct HeldSheet {
    Sheet sheet;
    QHash<quint32, bool> dateStyle;
};

QString dataSubtotal(const QString &odf)
{
    if (odf == QLatin1String("sum")) return QStringLiteral("sum");
    if (odf == QLatin1String("count")) return QStringLiteral("count");
    if (odf == QLatin1String("countnums")) return QStringLiteral("countNums");
    if (odf == QLatin1String("average")) return QStringLiteral("average");
    if (odf == QLatin1String("max")) return QStringLiteral("max");
    if (odf == QLatin1String("min")) return QStringLiteral("min");
    if (odf == QLatin1String("product")) return QStringLiteral("product");
    if (odf == QLatin1String("stdev")) return QStringLiteral("stdDev");
    if (odf == QLatin1String("stdevp")) return QStringLiteral("stdDevp");
    if (odf == QLatin1String("var")) return QStringLiteral("var");
    if (odf == QLatin1String("varp")) return QStringLiteral("varp");
    return QString();
}

QString lineSubtotal(const QString &odf)
{
    if (odf == QLatin1String("sum")) return QStringLiteral("sum");
    if (odf == QLatin1String("count")) return QStringLiteral("countA");
    if (odf == QLatin1String("countnums")) return QStringLiteral("count");
    if (odf == QLatin1String("average")) return QStringLiteral("avg");
    if (odf == QLatin1String("max")) return QStringLiteral("max");
    if (odf == QLatin1String("min")) return QStringLiteral("min");
    if (odf == QLatin1String("product")) return QStringLiteral("product");
    if (odf == QLatin1String("stdev")) return QStringLiteral("stdDev");
    if (odf == QLatin1String("stdevp")) return QStringLiteral("stdDevP");
    if (odf == QLatin1String("var")) return QStringLiteral("var");
    if (odf == QLatin1String("varp")) return QStringLiteral("varP");
    return QString();
}

QString odfOfDataSubtotal(const QString &fn)
{
    static const QHash<QString, QString> names = {{"sum", "sum"}, {"count", "count"}, {"countNums", "countnums"}, {"average", "average"}, {"max", "max"}, {"min", "min"}, {"product", "product"},
                                                  {"stdDev", "stdev"}, {"stdDevp", "stdevp"}, {"var", "var"}, {"varp", "varp"}};
    return names.value(fn);
}

QString odfOfLineSubtotal(const QString &fn)
{
    static const QHash<QString, QString> names = {{"sum", "sum"}, {"countA", "count"}, {"count", "countnums"}, {"avg", "average"}, {"max", "max"}, {"min", "min"}, {"product", "product"},
                                                  {"stdDev", "stdev"}, {"stdDevP", "stdevp"}, {"var", "var"}, {"varP", "varp"}};
    return names.value(fn);
}

QString showAsOfReference(const QString &type)
{
    if (type.isEmpty() || type == QLatin1String("none")) return QStringLiteral("normal");
    if (type == QLatin1String("row-percentage")) return QStringLiteral("percentOfRow");
    if (type == QLatin1String("column-percentage")) return QStringLiteral("percentOfCol");
    if (type == QLatin1String("total-percentage")) return QStringLiteral("percentOfTotal");
    if (type == QLatin1String("index")) return QStringLiteral("index");
    return QString();
}

QString referenceOfShowAs(const QString &as)
{
    if (as == QLatin1String("percentOfRow")) return QStringLiteral("row-percentage");
    if (as == QLatin1String("percentOfCol")) return QStringLiteral("column-percentage");
    if (as == QLatin1String("percentOfTotal")) return QStringLiteral("total-percentage");
    if (as == QLatin1String("index")) return QStringLiteral("index");
    return QString();
}

// Whether an item of a field is the one a member of the document names (the member is named as the cell shows: a number as it is written).
bool memberIs(const PivotValue &v, const QString &name)
{
    switch (v.kind) {
    case PivotValue::Text:
    case PivotValue::Error: return v.text == name || v.text.compare(name, Qt::CaseInsensitive) == 0;
    case PivotValue::Number:
    case PivotValue::Date: {
        bool ok = false;
        const double d = name.toDouble(&ok);
        return ok && d == v.number;
    }
    case PivotValue::Bool: return name.compare(v.number != 0 ? QLatin1String("true") : QLatin1String("false"), Qt::CaseInsensitive) == 0;
    case PivotValue::Missing: return name.isEmpty();
    }
    return false;
}

QString memberText(const PivotValue &v)
{
    switch (v.kind) {
    case PivotValue::Text:
    case PivotValue::Error: return v.text;
    case PivotValue::Number:
    case PivotValue::Date: return QString::number(v.number, 'g', 15);
    case PivotValue::Bool: return v.number != 0 ? QStringLiteral("true") : QStringLiteral("false");
    case PivotValue::Missing: return QString();
    }
    return QString();
}

int sheetPlace(const WorkbookInfo &info, const QString &name)
{
    for (int s = 0; s < info.sheets.size(); ++s)
        if (!info.sheets[s].deleted && info.sheets[s].kind == SheetKind::Worksheet && info.sheets[s].name.compare(name, Qt::CaseInsensitive) == 0) return s;
    return -1;
}

} // namespace

OdsPivotReport addOdsPivots(const Workbook &book, const std::vector<OdsPivotDef> &defs, qint64 total, qint64 maxSourceCells)
{
    OdsPivotReport report;
    report.total = total;
    auto note = [&](const QString &why) {
        if (!report.reasons.contains(why)) report.reasons << why;
    };
    PivotBook &pb = book.pivots();
    const WorkbookInfo &info = book.info();
    QHash<int, std::shared_ptr<HeldSheet>> sheets;
    qint64 cells = 0;
    QSet<QString> names;
    struct Held { std::shared_ptr<PivotCache> cache; int index = -1; };
    QHash<QString, Held> caches;
    for (const OdsPivotDef &def : defs) {
        if (!def.whyNot.isEmpty()) {
            for (const QString &w : def.whyNot) note(w);
            continue;
        }
        if (report.held >= kMaxOdsPivotsHeld) {
            note(QCoreApplication::translate("jp::office::sheet::OdsPivot", "more tables than are kept"));
            continue;
        }
        const int srcSheet = sheetPlace(info, def.sourceSheet), dstSheet = sheetPlace(info, def.targetSheet);
        const CellRange range = def.source;
        if (srcSheet < 0 || dstSheet < 0 || range.row2 <= range.row1 || range.row2 >= 1048576 || range.col2 >= 16384) {
            note(QCoreApplication::translate("jp::office::sheet::OdsPivot", "data that can't be read"));
            continue;
        }
        // (a table whose place is on its own data would write over the data when it is worked out again)
        if (srcSheet == dstSheet && def.target.row1 <= range.row2 && def.target.row2 >= range.row1 && def.target.col1 <= range.col2 && def.target.col2 >= range.col1) {
            note(QCoreApplication::translate("jp::office::sheet::OdsPivot", "a place on its own data"));
            continue;
        }
        // (nor may it be on the data another table is made from: that would be written over too; the tables read are at most kMaxOdsPivotsRead)
        const bool onOthers = std::any_of(defs.begin(), defs.end(), [&](const OdsPivotDef &o) {
            return &o != &def && o.whyNot.isEmpty() && o.sourceSheet.compare(def.targetSheet, Qt::CaseInsensitive) == 0 && def.target.row1 <= o.source.row2 && def.target.row2 >= o.source.row1 && def.target.col1 <= o.source.col2 && def.target.col2 >= o.source.col1;
        });
        if (onOthers) {
            note(QCoreApplication::translate("jp::office::sheet::OdsPivot", "a place on the data of another table"));
            continue;
        }
        const qint64 area = qint64(range.row2 - range.row1) * qint64(range.col2 - range.col1 + 1);
        // (tables over the same cells share the one cache, as the .xlsx ones do: it is made once, and its cells are counted once)
        const QString key = QString::number(srcSheet) + QLatin1Char(':') + rangeName(range);
        auto sharedCache = caches.find(key);
        std::shared_ptr<PivotCache> cache;
        QString why;
        if (sharedCache != caches.end()) {
            cache = sharedCache->cache;
        } else {
            if (range.col2 - range.col1 + 1 > quint32(kPivotMaxFields) || range.row2 - range.row1 > quint32(kPivotMaxRecords) || area > kPivotMaxCreateCells || cells + area > maxSourceCells) {
                note(QCoreApplication::translate("jp::office::sheet::OdsPivot", "too much data"));
                continue;
            }
            // the cells of the source, from the sheet read (once for each sheet)
            std::shared_ptr<HeldSheet> held = sheets.value(srcSheet);
            if (!held) {
                held = std::make_shared<HeldSheet>();
                if (!book.readSheet(srcSheet, &held->sheet)) {
                    note(QCoreApplication::translate("jp::office::sheet::OdsPivot", "data that can't be read"));
                    continue;
                }
                sheets.insert(srcSheet, held);
            }
            PivotSource ps;
            ps.row1 = range.row1;
            ps.col1 = range.col1;
            ps.row2 = range.row2;
            ps.col2 = range.col2;
            ps.dates = info.dateSystem;
            for (quint32 c = range.col1; c <= range.col2; ++c) {
                const std::optional<Cell> first = held->sheet.cells.find(range.row1 + 1, c);
                ps.numFmtIds.append(first ? int(book.styles().numFmtId(first->style)) : 0);
            }
            const Workbook *bp = &book;
            ps.cell = [held, bp](quint32 r, quint32 c) {
                PivotValue pv;
                const std::optional<Cell> cell = held->sheet.cells.find(r, c);
                if (!cell) return pv;
                switch (cell->type) {
                case CellType::Empty: break;
                case CellType::Number:
                case CellType::Date: {
                    bool date = cell->type == CellType::Date;
                    if (!date) {
                        auto it = held->dateStyle.find(cell->style);
                        if (it == held->dateStyle.end()) it = held->dateStyle.insert(cell->style, jp::calc::NumberFormat(bp->styles().formatCode(cell->style, QLocale::c())).kind() == jp::calc::FormatKind::Date);
                        date = it.value();
                    }
                    pv.kind = date ? PivotValue::Date : PivotValue::Number;
                    pv.number = cell->number;
                    break;
                }
                case CellType::SharedString:
                    pv.kind = PivotValue::Text;
                    pv.text = bp->sharedStrings().at(cell->textIndex());
                    break;
                case CellType::InlineString:
                case CellType::FormulaString:
                    pv.kind = PivotValue::Text;
                    pv.text = held->sheet.texts.value(cell->textIndex());
                    break;
                case CellType::Bool: pv.kind = PivotValue::Bool; pv.number = cell->number != 0 ? 1 : 0; break;
                case CellType::Error: pv.kind = PivotValue::Error; pv.text = jp::calc::errorKindText(jp::calc::ErrorKind(std::max(0, std::min(int(jp::calc::ErrorKind::Unknown), int(cell->number))))); break;
                }
                return pv;
            };
            cache = std::make_shared<PivotCache>();
            if (!buildPivotCache(ps, PivotCache(), cache.get(), &why)) {
                note(QCoreApplication::translate("jp::office::sheet::OdsPivot", "data that can't be read"));
                continue;
            }
            cache->sourceType = QStringLiteral("worksheet");
            caches.insert(key, {cache, -1});
        }
        // the table, as the editor makes an empty one and reads it back
        const QString baseName = def.name.isEmpty() ? QStringLiteral("Pivot") : def.name;   // (a table the file gave no name)
        QString name = baseName;
        for (int n = 2; names.contains(name.toLower()); ++n) name = baseName + QStringLiteral(" (%1)").arg(n);
        const QString ns = QStringLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");
        QString fieldsXml;
        for (int f = 0; f < cache->fields.size(); ++f) fieldsXml += QStringLiteral("<pivotField showAll=\"0\"/>");
        const QString tableXml = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotTableDefinition xmlns=\"%1\" name=\"%2\" cacheId=\"@CACHEID@\" applyNumberFormats=\"0\" applyBorderFormats=\"0\" "
                                                "applyFontFormats=\"0\" applyPatternFormats=\"0\" applyAlignmentFormats=\"0\" applyWidthHeightFormats=\"1\" dataCaption=\"Values\" updatedVersion=\"6\" minRefreshableVersion=\"3\" "
                                                "useAutoFormatting=\"1\" itemPrintTitles=\"1\" createdVersion=\"6\" indent=\"0\" outline=\"1\" outlineData=\"1\" multipleFieldFilters=\"0\"><location ref=\"%3\" firstHeaderRow=\"1\" "
                                                "firstDataRow=\"1\" firstDataCol=\"1\"/><pivotFields count=\"%4\">%5</pivotFields><pivotTableStyleInfo name=\"PivotStyleLight16\" showRowHeaders=\"1\" showColHeaders=\"1\" "
                                                "showRowStripes=\"0\" showColStripes=\"0\" showLastColumn=\"1\"/></pivotTableDefinition>")
                                    .arg(ns, name.toHtmlEscaped().replace(QLatin1Char('"'), QLatin1String("&quot;")), rangeName(def.target)).arg(cache->fields.size()).arg(fieldsXml);
        auto table = std::make_shared<PivotTable>();
        {
            QByteArray readable = tableXml.toUtf8();
            readable.replace("@CACHEID@", "0");
            if (!readPivotTable(readable, table.get(), &why)) {
                note(QCoreApplication::translate("jp::office::sheet::OdsPivot", "a setup that can't be held"));
                continue;
            }
        }
        PivotTable &t = *table;
        t.compact = false;
        t.outline = false;
        for (PivotField &pf : t.fields) {
            pf.compact = false;
            pf.outline = false;
        }
        t.rowGrandTotals = def.grandRows;   // (the grand total of the rows axis is the line at the bottom; that of the columns axis is the column at the right)
        t.colGrandTotals = def.grandColumns;
        // the fields and what each is for
        auto fieldOf = [&](const QString &fieldName) {
            for (int f = 0; f < cache->fields.size(); ++f)
                if (cache->fields[f].name == fieldName) return f;
            for (int f = 0; f < cache->fields.size(); ++f)
                if (cache->fields[f].name.compare(fieldName, Qt::CaseInsensitive) == 0) return f;
            return -1;
        };
        bool good = true;
        QString problem;
        QSet<int> used;
        struct Pending { int field; const OdsPivotField *of; };
        std::vector<Pending> axes;
        QHash<QString, int> dataOfSource;
        QHash<QString, int> dataOfShown;   // (the names a value is told by: the file's own name for it, and "Sum - Amount", as the other suite writes the data field of a sort)
        for (const OdsPivotField &of : def.fields) {
            if (of.orientation == QLatin1String("hidden")) continue;
            if (of.dataLayout) {
                if (of.orientation == QLatin1String("row")) t.rowFields.append(-2);
                else if (of.orientation == QLatin1String("column")) t.colFields.append(-2);
                continue;
            }
            const int f = fieldOf(of.source);
            if (f < 0) {
                good = false;
                problem = QCoreApplication::translate("jp::office::sheet::OdsPivot", "a field that is not in the data");
                break;
            }
            if (of.orientation == QLatin1String("data")) {
                const QString fn = of.function.isEmpty() || of.function == QLatin1String("auto") ? QStringLiteral("sum") : dataSubtotal(of.function);
                const QString as = showAsOfReference(of.reference);
                if (fn.isEmpty() || as.isEmpty()) {
                    good = false;
                    problem = QCoreApplication::translate("jp::office::sheet::OdsPivot", "values shown against other items");
                    break;
                }
                if (t.dataFields.size() >= kPivotMaxDataFields) {
                    good = false;
                    problem = QCoreApplication::translate("jp::office::sheet::OdsPivot", "more fields than are kept");
                    break;
                }
                PivotDataField d;
                d.fld = f;
                d.subtotal = fn;
                d.showDataAs = as;
                d.name = of.displayName;
                t.dataFields.append(d);
                const int place = int(t.dataFields.size()) - 1;
                if (!dataOfSource.contains(of.source)) dataOfSource.insert(of.source, place);
                if (!of.displayName.isEmpty()) dataOfShown.insert(of.displayName.toLower(), place);
                static const QHash<QString, QString> functionWords = {{"sum", "Sum"}, {"count", "Count"}, {"countnums", "Count"}, {"average", "Average"}, {"max", "Max"}, {"min", "Min"}, {"product", "Product"},
                                                                       {"stdev", "StdDev"}, {"stdevp", "StdDevP"}, {"var", "Var"}, {"varp", "VarP"}};
                const QString word = functionWords.value(of.function.isEmpty() || of.function == QLatin1String("auto") ? QStringLiteral("sum") : of.function);
                if (!word.isEmpty()) dataOfShown.insert((word + QLatin1String(" - ") + of.source).toLower(), place);
                continue;
            }
            if (used.contains(f)) {
                good = false;
                problem = QCoreApplication::translate("jp::office::sheet::OdsPivot", "a field used twice");
                break;
            }
            used.insert(f);
            if (of.orientation == QLatin1String("row")) t.rowFields.append(f);
            else if (of.orientation == QLatin1String("column")) t.colFields.append(f);
            else if (of.orientation == QLatin1String("page")) t.pageFields.append({f, -1});
            else {
                good = false;
                problem = QCoreApplication::translate("jp::office::sheet::OdsPivot", "a setup that can't be held");
                break;
            }
            axes.push_back({f, &of});
        }
        if (!good) {
            note(problem);
            continue;
        }
        pivotSyncRoles(&t);
        pivotNormalizeLayout(&t);
        pivotPrepareFields(&t, cache.get());
        pivotKeepNumericFlags(cache.get());
        for (PivotDataField &d : t.dataFields)
            if (d.name.isEmpty()) d.name = pivotDataFieldName(t, *cache, d.fld, d.subtotal);
        // subtotal lines, sort, hidden and collapsed items, the selected item of a page field
        for (const Pending &p : axes) {
            PivotField &pf = t.fields[p.field];
            const OdsPivotField &of = *p.of;
            // (the lines of the subtotals the file gives are the field's, whatever items the table was first made with: the items are what the grid and the saved parts follow)
            pf.defaultSubtotal = false;
            pf.subtotals.clear();
            QVector<PivotTableItem> kept;
            for (const PivotTableItem &it : pf.items)
                if (it.t.isEmpty()) kept.append(it);
            for (const QString &s : of.subtotals) {
                PivotTableItem line;
                if (s == QLatin1String("auto")) {
                    if (pf.defaultSubtotal) continue;
                    pf.defaultSubtotal = true;
                    line.t = QStringLiteral("default");
                } else {
                    const QString m = lineSubtotal(s);
                    if (m.isEmpty()) {
                        good = false;
                        problem = QCoreApplication::translate("jp::office::sheet::OdsPivot", "a setup that can't be held");
                        continue;
                    }
                    if (pf.subtotals.contains(m) || pf.subtotals.size() >= kPivotMaxSubtotalKinds) continue;
                    pf.subtotals << m;
                    line.t = m;
                }
                kept.append(line);
            }
            pf.items = kept;
            pf.insertBlankRow = of.addEmptyLines;
            const PivotCacheField &cf = cache->fields[p.field];
            auto itemFor = [&](const QString &member) -> int {
                for (int k = 0; k < pf.items.size(); ++k)
                    if (pf.items[k].t.isEmpty() && pf.items[k].x >= 0 && pf.items[k].x < cf.items.size() && memberIs(cf.items[pf.items[k].x], member)) return k;
                return -1;
            };
            for (const QString &m : of.hiddenMembers) {
                const int k = itemFor(m);
                if (k < 0) {
                    good = false;
                    problem = QCoreApplication::translate("jp::office::sheet::OdsPivot", "a filter this program can't match to the items");
                } else {
                    pf.items[k].hidden = true;
                }
            }
            for (const QString &m : of.collapsedMembers) {
                const int k = itemFor(m);
                if (k >= 0) pf.items[k].showDetails = false;
            }
            if (of.orientation == QLatin1String("page") && of.hasSelectedPage && !of.selectedPage.isEmpty()) {
                const int k = itemFor(of.selectedPage);
                if (k < 0) {
                    good = false;
                    problem = QCoreApplication::translate("jp::office::sheet::OdsPivot", "a filter this program can't match to the items");
                } else {
                    for (PivotPageField &pg : t.pageFields)
                        if (pg.fld == p.field) pg.item = k;
                }
            }
            if (of.sortMode == QLatin1String("name")) {
                pivotSortField(&t, *cache, p.field, of.sortOrder == QLatin1String("descending") ? PivotSort::Descending : PivotSort::Ascending);
            } else if (of.sortMode == QLatin1String("data")) {
                int d = dataOfSource.value(of.sortDataField, -1);
                if (d < 0) d = dataOfShown.value(of.sortDataField.toLower(), -1);
                if (d < 0 || !pivotSortFieldByValue(&t, p.field, d, of.sortOrder == QLatin1String("descending"))) {
                    good = false;
                    problem = QCoreApplication::translate("jp::office::sheet::OdsPivot", "a sort this program can't hold");
                }
            }
        }
        if (!good) {
            note(problem);
            continue;
        }
        // where it is, and the lines it has
        const int pages = int(t.pageFields.size());
        t.rowPageCount = pages;
        t.colPageCount = pages > 0 ? 1 : 0;
        PivotGrid grid;
        if (!computePivot(t, *cache, &grid, &why)) {
            note(QCoreApplication::translate("jp::office::sheet::OdsPivot", "a setup that can't be held"));
            continue;
        }
        const quint32 originRow = def.target.row1 + (pages > 0 ? quint32(pages) + 1 : 0);
        if (qint64(originRow) + grid.rows >= 1048576 || qint64(def.target.col1) + grid.cols >= 16384) {
            note(QCoreApplication::translate("jp::office::sheet::OdsPivot", "a place that can't be read"));
            continue;
        }
        pivotApplyGrid(&t, grid, originRow, def.target.col1);
        t.coverRef = rangeName(def.target);   // (the file's table may take more cells than the grid laid here: the first work-out clears them all)
        names.insert(name.toLower());
        t.name = name;
        const QString definitionXml = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheDefinition xmlns=\"%1\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                                                      "r:id=\"rId1\" refreshedBy=\"JeffCrunch\" refreshedDate=\"0\" createdVersion=\"6\" refreshedVersion=\"6\" minRefreshableVersion=\"3\" recordCount=\"0\"><cacheSource type=\"worksheet\">"
                                                      "<worksheetSource ref=\"A1:A2\" sheet=\"Sheet1\"/></cacheSource><cacheFields count=\"0\"/></pivotCacheDefinition>")
                                          .arg(ns);
        Held &h = caches[key];
        if (h.index < 0) {
            h.index = pb.addCache(cache, range, srcSheet, QString(), definitionXml.toUtf8(), info.sheets[srcSheet].name);
            cells += area;
        }
        const int ci = h.index;
        pb.addTable(dstSheet, table, ci, tableXml.toUtf8());
        ++report.held;
    }
    return report;
}

QString odsPivotNotice(const OdsPivotReport &report)
{
    const qint64 left = report.total - report.held;
    if (left <= 0) return QString();
    QString why;
    if (report.reasons.size() == 1) why = QCoreApplication::translate("jp::office::sheet::OdsPivot", "because of %1").arg(report.reasons.first()) + QStringLiteral("; ");
    else if (report.reasons.size() > 1) why = QCoreApplication::translate("jp::office::sheet::OdsPivot", "because of %1 and other things").arg(report.reasons.first()) + QStringLiteral("; ");
    if (report.totalIsLeast)
        return QCoreApplication::translate("jp::office::sheet::Ods", "the setup of pivot tables (the file has at least %1; %2their cells stay as ordinary cells)").arg(jp::systemLocale().toString(report.total), why);
    if (report.held == 0 && report.total == 1)
        return QCoreApplication::translate("jp::office::sheet::Ods", "the setup of the pivot table in the file (%1its cells stay as ordinary cells)").arg(why);
    if (report.held == 0)
        return QCoreApplication::translate("jp::office::sheet::Ods", "the setup of all %1 pivot tables in the file (%2their cells stay as ordinary cells)").arg(QString::number(report.total), why);
    return QCoreApplication::translate("jp::office::sheet::Ods", "the setup of %1 of the %2 pivot tables in the file (%3their cells stay as ordinary cells)").arg(QString::number(left), QString::number(report.total), why);
}

// ---- writing

namespace {

QString xmlText(const QString &v) { return v.toHtmlEscaped().replace(QLatin1Char('"'), QLatin1String("&quot;")); }

QString odfSheet(const QString &name)
{
    bool plain = !name.isEmpty();
    for (const QChar c : name)
        if (!(c.isLetterOrNumber() || c == QLatin1Char('_'))) plain = false;
    if (plain && !name.at(0).isDigit()) return name;
    QString q = name;
    return QLatin1Char('\'') + q.replace(QLatin1Char('\''), QLatin1String("''")) + QLatin1Char('\'');
}

QString odfRange(const QString &sheet, const CellRange &r)
{
    const QString s = odfSheet(sheet);
    return s + QLatin1Char('.') + columnName(r.col1) + QString::number(r.row1 + 1) + QLatin1Char(':') + s + QLatin1Char('.') + columnName(r.col2) + QString::number(r.row2 + 1);
}

} // namespace

OdsPivotsOut odsPivotsOf(const Workbook &book, const std::vector<std::pair<int, QString>> &written, bool makeXml)
{
    OdsPivotsOut out;
    PivotBook &pb = book.pivots();
    if (pb.tableCount() == 0) return out;
    QHash<int, QString> nameOfPlace;
    for (const auto &w : written) nameOfPlace.insert(w.first, w.second);
    QString xml;
    for (int i = 0; i < pb.tableCount(); ++i) {
        const PivotTableEntry &te = pb.table(i);
        if (!nameOfPlace.contains(te.sheet)) continue;   // (on a sheet that is not written: the copy says so for the sheet)
        auto no = [&] { ++out.notWritten; };
        if (!te.table || te.cache < 0 || !te.table->unsupported.isEmpty()) { no(); continue; }
        const PivotCacheEntry &ce = pb.cache(te.cache);
        if (!ce.cache || ce.external || ce.cache->externalSource || !ce.cache->unsupported.isEmpty() || !ce.cache->calcItems.isEmpty() || ce.cache->sourceType != QLatin1String("worksheet")) { no(); continue; }
        int srcSheet = ce.sourceSheet;
        CellRange src = ce.source;
        if (!ce.sourceName.isEmpty() && !pivotNameSource(book, ce.sourceName, &srcSheet, &src)) { no(); continue; }
        if (srcSheet < 0 || !src.valid || !nameOfPlace.contains(srcSheet)) { no(); continue; }
        const PivotTable &t = *te.table;
        const PivotCache &c = *ce.cache;
        CellRange where;
        if (!parseRangeRef(t.ref, &where) || !where.valid) { no(); continue; }
        bool fine = true;
        for (const PivotCacheField &f : c.fields)
            if (f.group.kind != PivotFieldGroup::None || f.isCalculated() || f.hasRaw) fine = false;
        for (const PivotDataField &d : t.dataFields)
            if (odfOfDataSubtotal(d.subtotal).isEmpty() || (d.showDataAs != QLatin1String("normal") && referenceOfShowAs(d.showDataAs).isEmpty())) fine = false;
        for (const PivotField &pf : t.fields) {
            for (const QString &s : pf.subtotals)
                if (odfOfLineSubtotal(s).isEmpty()) fine = false;
            for (const PivotTableItem &it : pf.items)
                if (!it.n.isEmpty()) out.namesLost = true;
        }
        if (t.fields.size() > c.fields.size() || !fine) { no(); continue; }
        {
            PivotTable bare = t;   // (the name a value is given by default is made different from the others': without them)
            bare.dataFields.clear();
            for (const PivotDataField &d : t.dataFields)
                if (d.name.trimmed() != pivotDataFieldName(bare, c, d.fld, d.subtotal).trimmed()) out.namesLost = true;
        }
        ++out.written;
        if (!makeXml) continue;
        const QString grand = t.rowGrandTotals && t.colGrandTotals ? QStringLiteral("both") : t.rowGrandTotals ? QStringLiteral("row") : t.colGrandTotals ? QStringLiteral("column") : QStringLiteral("none");
        // (the page fields sit in the rows above the table: the standard's range holds them)
        CellRange target = where;
        if (!t.pageFields.isEmpty() && target.row1 > quint32(t.pageFields.size())) target.row1 -= quint32(t.pageFields.size()) + 1;
        xml += QStringLiteral("<table:data-pilot-table table:name=\"%1\" table:application-data=\"\" table:target-range-address=\"%2\" table:grand-total=\"%3\"><table:source-cell-range table:cell-range-address=\"%4\"/>")
                   .arg(xmlText(t.name), odfRange(nameOfPlace.value(te.sheet), target), grand, odfRange(nameOfPlace.value(srcSheet), src));
        auto fieldXml = [&](int f, const QString &orientation, const QString &function, const QString &reference, int pageItem) {
            const PivotField &pf = t.fields[f];
            QString level;
            if (orientation != QLatin1String("data")) {
                // (always said: a table with no subtotal lines has the element with nothing in it, and one without the element is read as having none)
                level += QStringLiteral("<table:data-pilot-subtotals>");
                if (pf.defaultSubtotal) level += QStringLiteral("<table:data-pilot-subtotal table:function=\"auto\"/>");
                for (const QString &s : pf.subtotals) level += QStringLiteral("<table:data-pilot-subtotal table:function=\"%1\"/>").arg(odfOfLineSubtotal(s));
                level += QStringLiteral("</table:data-pilot-subtotals>");
                QString members;
                for (const PivotTableItem &it : pf.items) {
                    if (!it.t.isEmpty() || it.x < 0 || it.x >= c.fields[f].items.size() || (!it.hidden && it.showDetails)) continue;
                    members += QStringLiteral("<table:data-pilot-member table:name=\"%1\" table:display=\"%2\" table:show-details=\"%3\"/>")
                                   .arg(xmlText(memberText(c.fields[f].items[it.x])), it.hidden ? QStringLiteral("false") : QStringLiteral("true"), it.showDetails ? QStringLiteral("true") : QStringLiteral("false"));
                }
                if (!members.isEmpty()) level += QStringLiteral("<table:data-pilot-members>") + members + QStringLiteral("</table:data-pilot-members>");
                if (pf.sortByData >= 0 && pf.sortByData < t.dataFields.size())
                    level += QStringLiteral("<table:data-pilot-sort-info table:sort-mode=\"data\" table:data-field=\"%1\" table:order=\"%2\"/>")
                                 .arg(xmlText(c.fields[t.dataFields[pf.sortByData].fld].name), pf.sortType == QLatin1String("descending") ? QStringLiteral("descending") : QStringLiteral("ascending"));
                else if (pf.sortType == QLatin1String("ascending") || pf.sortType == QLatin1String("descending"))
                    level += QStringLiteral("<table:data-pilot-sort-info table:sort-mode=\"name\" table:order=\"%1\"/>").arg(pf.sortType);
                if (pf.insertBlankRow) level += QStringLiteral("<table:data-pilot-layout-info table:layout-mode=\"tabular-layout\" table:add-empty-lines=\"true\"/>");
            }
            QString selected;
            if (orientation == QLatin1String("page") && pageItem >= 0 && pageItem < pf.items.size() && pf.items[pageItem].x >= 0 && pf.items[pageItem].x < c.fields[f].items.size())
                selected = QStringLiteral(" table:selected-page=\"%1\"").arg(xmlText(memberText(c.fields[f].items[pf.items[pageItem].x])));
            else if (orientation == QLatin1String("page"))
                selected = QStringLiteral(" table:selected-page=\"\"");
            QString e = QStringLiteral("<table:data-pilot-field table:source-field-name=\"%1\" table:orientation=\"%2\" table:used-hierarchy=\"-1\" table:function=\"%3\"%4>")
                            .arg(xmlText(c.fields[f].name), orientation, function, selected);
            e += level.isEmpty() ? QStringLiteral("<table:data-pilot-level/>") : QStringLiteral("<table:data-pilot-level>") + level + QStringLiteral("</table:data-pilot-level>");
            if (!reference.isEmpty()) e += QStringLiteral("<table:data-pilot-field-reference table:type=\"%1\" table:member-type=\"named\" table:member-name=\"\"/>").arg(reference);
            return e + QStringLiteral("</table:data-pilot-field>");
        };
        auto layoutField = [&](const QString &orientation) {
            return QStringLiteral("<table:data-pilot-field table:source-field-name=\"Data\" table:orientation=\"%1\" table:is-data-layout-field=\"true\" table:used-hierarchy=\"-1\" table:function=\"auto\"><table:data-pilot-level/></table:data-pilot-field>").arg(orientation);
        };
        for (const int f : t.rowFields) xml += f == -2 ? layoutField(QStringLiteral("row")) : f >= 0 && f < c.fields.size() ? fieldXml(f, QStringLiteral("row"), QStringLiteral("auto"), QString(), -1) : QString();
        for (const int f : t.colFields) xml += f == -2 ? layoutField(QStringLiteral("column")) : f >= 0 && f < c.fields.size() ? fieldXml(f, QStringLiteral("column"), QStringLiteral("auto"), QString(), -1) : QString();
        for (const PivotPageField &p : t.pageFields)
            if (p.fld >= 0 && p.fld < c.fields.size()) xml += fieldXml(p.fld, QStringLiteral("page"), QStringLiteral("auto"), QString(), p.item);
        for (const PivotDataField &d : t.dataFields)
            if (d.fld >= 0 && d.fld < c.fields.size()) xml += fieldXml(d.fld, QStringLiteral("data"), odfOfDataSubtotal(d.subtotal), referenceOfShowAs(d.showDataAs), -1);
        xml += QStringLiteral("</table:data-pilot-table>");
    }
    if (!xml.isEmpty()) out.xml = QStringLiteral("<table:data-pilot-tables>") + xml + QStringLiteral("</table:data-pilot-tables>");
    return out;
}

QStringList odsPivotCopyNotes(const OdsPivotsOut &out)
{
    QStringList notes;
    if (out.notWritten > 0) notes << QCoreApplication::translate("Sheet", "the setup of pivot tables that use grouping, calculated fields, or data from outside the workbook (their cells are kept as ordinary cells)");
    if (out.namesLost) notes << QCoreApplication::translate("Sheet", "the names given to the values and items of pivot tables (the copy names them as it does by default)");
    return notes;
}

} // namespace jp::office::sheet
