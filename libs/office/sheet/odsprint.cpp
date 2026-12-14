#include "sheet/odsprint.h"
#include "core/papersnap.h"

#include "sheet/headerfooter.h"
#include "sheet/odsformula.h"

#include <QMap>
#include <QRegularExpression>
#include <QXmlStreamReader>

#include <algorithm>
#include <cmath>
#include <functional>

namespace jp::office::sheet {

namespace {

constexpr QLatin1String NS_TABLE("urn:oasis:names:tc:opendocument:xmlns:table:1.0");
constexpr QLatin1String NS_TEXT("urn:oasis:names:tc:opendocument:xmlns:text:1.0");
constexpr QLatin1String NS_STYLE("urn:oasis:names:tc:opendocument:xmlns:style:1.0");
constexpr QLatin1String NS_FO("urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0");
constexpr QLatin1String NS_DRAW("urn:oasis:names:tc:opendocument:xmlns:drawing:1.0");

QString at(const QXmlStreamAttributes &a, QLatin1String ns, const char *name) { return a.value(ns, QLatin1String(name)).toString().left(kMaxOdsPageText); }

// A length of the file ("2.54cm", "0.7in", "10mm", "36pt") in inches; false for one that is not a length.
bool lengthInches(const QString &text, double *inches)
{
    const QString t = text.trimmed();
    int n = 0;
    while (n < t.size() && (t[n].isDigit() || t[n] == QLatin1Char('.') || t[n] == QLatin1Char('-') || t[n] == QLatin1Char('+') || t[n] == QLatin1Char('e') || t[n] == QLatin1Char('E'))) ++n;
    bool ok = false;
    const double v = t.left(n).toDouble(&ok);
    if (!ok || !std::isfinite(v)) return false;
    const QString unit = t.mid(n).trimmed().toLower();
    double per = 0;
    if (unit == QLatin1String("in")) per = 1;
    else if (unit == QLatin1String("cm")) per = 1 / 2.54;
    else if (unit == QLatin1String("mm")) per = 1 / 25.4;
    else if (unit == QLatin1String("pt")) per = 1 / 72.0;
    else if (unit == QLatin1String("pc")) per = 1 / 6.0;
    else if (unit.isEmpty()) per = 1 / 2.54;
    else return false;
    *inches = v * per;
    return true;
}

double boundedMargin(const QString &text, double fallback)
{
    double v = 0;
    if (!lengthInches(text, &v)) return fallback;
    return std::clamp(v, 0.0, kMaxMarginInches);
}

// A number at the start of a text such as "75%" or "3".
bool wholeNumber(const QString &text, int *out)
{
    QString t = text.trimmed();
    if (t.endsWith(QLatin1Char('%'))) t.chop(1);
    bool ok = false;
    const double v = t.toDouble(&ok);
    if (!ok || !std::isfinite(v) || v < 0 || v > 1e9) return false;
    *out = int(std::lround(v));
    return true;
}

bool isField(QStringView name)
{
    return name == QLatin1String("page-number") || name == QLatin1String("page-count") || name == QLatin1String("date") || name == QLatin1String("time") || name == QLatin1String("file-name")
           || name == QLatin1String("sheet-name") || name == QLatin1String("title") || name == QLatin1String("subject") || name == QLatin1String("initial-creator") || name == QLatin1String("creator")
           || name == QLatin1String("description") || name == QLatin1String("keywords") || name == QLatin1String("author-name") || name == QLatin1String("page-continuation") || name == QLatin1String("sequence");
}

} // namespace

// ---- the first pass

void OdsPageReader::start(QStringView ns, QStringView name, const QXmlStreamAttributes &a)
{
    ++m_elementDepth;
    if (ns == NS_STYLE) {
        if (name == QLatin1String("style")) {
            const QString master = at(a, NS_STYLE, "master-page-name");
            if (!master.isEmpty() && m_defs.masterOfTableStyle.size() < 4 * kMaxOdsPageStyles) m_defs.masterOfTableStyle.insert(at(a, NS_STYLE, "name"), master);
        } else if (name == QLatin1String("page-layout")) {
            m_layout = OdsPageLayout();
            m_layoutName = at(a, NS_STYLE, "name");
            m_inLayout = true;
            m_headerStyle = 0;
            if (m_defs.layouts.size() >= kMaxOdsPageStyles && !m_defs.layouts.contains(m_layoutName)) {
                ++m_defs.pageStylesOver;
                m_inLayout = false;
            }
        } else if (name == QLatin1String("page-layout-properties") && m_inLayout) {
            m_layout.width = at(a, NS_FO, "page-width");
            m_layout.height = at(a, NS_FO, "page-height");
            m_layout.orientation = at(a, NS_STYLE, "print-orientation");
            m_layout.marginTop = at(a, NS_FO, "margin-top");
            m_layout.marginBottom = at(a, NS_FO, "margin-bottom");
            m_layout.marginLeft = at(a, NS_FO, "margin-left");
            m_layout.marginRight = at(a, NS_FO, "margin-right");
            m_layout.scaleTo = at(a, NS_STYLE, "scale-to");
            m_layout.scaleX = at(a, NS_STYLE, "scale-to-X");
            m_layout.scaleY = at(a, NS_STYLE, "scale-to-Y");
            m_layout.scalePages = at(a, NS_STYLE, "scale-to-pages");
            m_layout.centering = at(a, NS_STYLE, "table-centering");
            m_layout.print = a.value(NS_STYLE, QLatin1String("print")).toString().left(kMaxOdsPageText);
            m_layout.order = at(a, NS_STYLE, "print-page-order");
            m_layout.firstNumber = at(a, NS_STYLE, "first-page-number");
        } else if (name == QLatin1String("header-style") && m_inLayout) {
            m_headerStyle = 1;
        } else if (name == QLatin1String("footer-style") && m_inLayout) {
            m_headerStyle = 2;
        } else if (name == QLatin1String("header-footer-properties") && m_inLayout && m_headerStyle) {
            if (m_headerStyle == 1) {
                m_layout.headerHeight = at(a, NS_FO, "min-height");
                m_layout.headerGap = at(a, NS_FO, "margin-bottom");
            } else {
                m_layout.footerHeight = at(a, NS_FO, "min-height");
                m_layout.footerGap = at(a, NS_FO, "margin-top");
            }
        } else if (name == QLatin1String("master-page")) {
            m_master = OdsMasterPage();
            m_masterName = at(a, NS_STYLE, "name");
            m_master.layout = at(a, NS_STYLE, "page-layout-name");
            m_inMaster = true;
            m_place = -1;
            if (m_defs.masters.size() >= kMaxOdsPageStyles && !m_defs.masters.contains(m_masterName)) {
                ++m_defs.pageStylesOver;
                m_inMaster = false;
            }
        } else if (m_inMaster) {
            startHeader(name, a);
        }
        return;
    }
    if (m_place >= 0 && m_inMaster) {
        if (ns == NS_TEXT) {
            if (isField(name)) {
                ++m_fieldDepth;
                if (!m_inParagraph) return;
                QString &r = m_regions[m_region];
                if (name == QLatin1String("page-number")) r += QLatin1String("&P");
                else if (name == QLatin1String("page-count")) r += QLatin1String("&N");
                else if (name == QLatin1String("date")) r += QLatin1String("&D");
                else if (name == QLatin1String("time")) r += QLatin1String("&T");
                else if (name == QLatin1String("sheet-name")) r += QLatin1String("&A");
                else if (name == QLatin1String("file-name")) {
                    const QString display = at(a, NS_TEXT, "display");
                    if (display == QLatin1String("path")) r += QLatin1String("&Z");
                    else if (display == QLatin1String("full")) r += QLatin1String("&Z&F");
                    else r += QLatin1String("&F");
                } else {
                    m_master.formatted = true;   // (a field this program has no word for: the words it works out are not kept)
                }
            } else if (name == QLatin1String("p") || name == QLatin1String("h")) {
                if (m_lines[m_region]++ > 0 && m_lines[m_region] <= kMaxHeaderFooterLines) m_regions[m_region] += QLatin1Char('\n');
                m_inParagraph = true;
            } else if (name == QLatin1String("span") && !at(a, NS_TEXT, "style-name").isEmpty()) {
                m_master.formatted = true;
            } else if (m_inParagraph && m_fieldDepth == 0 && name == QLatin1String("s")) {
                bool ok = false;
                const int n = a.value(NS_TEXT, QLatin1String("c")).toInt(&ok);
                if (m_regions[m_region].size() < kMaxHeaderFooterChars) m_regions[m_region] += QString(ok ? std::clamp(n, 1, 256) : 1, QLatin1Char(' '));
            } else if (m_inParagraph && m_fieldDepth == 0 && name == QLatin1String("tab")) {
                m_regions[m_region] += QLatin1Char('\t');
            } else if (m_inParagraph && m_fieldDepth == 0 && name == QLatin1String("line-break")) {
                m_regions[m_region] += QLatin1Char('\n');
            }
        } else if (ns == NS_DRAW) {
            m_master.formatted = true;   // (a picture or a shape)
        }
        return;
    }
    if (ns == NS_TABLE) startDb(name, a);
}

void OdsPageReader::startHeader(QStringView name, const QXmlStreamAttributes &a)
{
    int place = -1;
    if (name == QLatin1String("header")) place = 0;
    else if (name == QLatin1String("footer")) place = 1;
    else if (name == QLatin1String("header-left")) place = 2;
    else if (name == QLatin1String("footer-left")) place = 3;
    else if (name == QLatin1String("header-first")) place = 4;
    else if (name == QLatin1String("footer-first")) place = 5;
    if (place >= 0) {
        m_place = place;
        m_region = 1;
        for (int i = 0; i < 3; ++i) {
            m_regions[i].clear();
            m_lines[i] = 0;
        }
        m_master.shown[place] = at(a, NS_STYLE, "display") != QLatin1String("false");
        m_fieldDepth = 0;
        m_inParagraph = false;
    } else if (m_place >= 0) {
        if (name == QLatin1String("region-left")) m_region = 0;
        else if (name == QLatin1String("region-center")) m_region = 1;
        else if (name == QLatin1String("region-right")) m_region = 2;
    }
}

void OdsPageReader::closeParagraph() { m_inParagraph = false; }

void OdsPageReader::text(QStringView t)
{
    if (m_place < 0 || !m_inMaster || !m_inParagraph || m_fieldDepth > 0) return;
    QString &r = m_regions[m_region];
    if (r.size() >= kMaxHeaderFooterChars) return;
    r += escapeHeaderFooterText(t.left(kMaxHeaderFooterChars - r.size()).toString());
}

void OdsPageReader::end(QStringView ns, QStringView name)
{
    --m_elementDepth;
    if (ns == NS_STYLE) {
        if (name == QLatin1String("page-layout")) {
            if (m_inLayout) m_defs.layouts.insert(m_layoutName, m_layout);
            m_inLayout = false;
            m_headerStyle = 0;
        } else if (name == QLatin1String("header-style") || name == QLatin1String("footer-style")) {
            m_headerStyle = 0;
        } else if (name == QLatin1String("master-page")) {
            if (m_inMaster) m_defs.masters.insert(m_masterName, m_master);
            m_inMaster = false;
            m_place = -1;
        } else if (m_inMaster && m_place >= 0) {
            const bool header = name == QLatin1String("header") || name == QLatin1String("footer") || name == QLatin1String("header-left") || name == QLatin1String("footer-left")
                                || name == QLatin1String("header-first") || name == QLatin1String("footer-first");
            if (header) {
                m_master.text[m_place] = composeHeaderFooter(m_regions[0], m_regions[1], m_regions[2]).left(kMaxHeaderFooterChars);
                m_place = -1;
            } else if (name.startsWith(QLatin1String("region-"))) {
                m_region = 1;
            }
        }
        return;
    }
    if (ns == NS_TEXT && m_place >= 0) {
        if (isField(name) && m_fieldDepth > 0) --m_fieldDepth;
        else if (name == QLatin1String("p") || name == QLatin1String("h")) closeParagraph();
        return;
    }
    if (ns == NS_TABLE && m_inDb) endDb(name);
}

void OdsPageReader::startDb(QStringView name, const QXmlStreamAttributes &a)
{
    if (name == QLatin1String("database-range")) {
        m_db = OdsDbRange();
        m_db.name = at(a, NS_TABLE, "name");
        m_db.target = a.value(NS_TABLE, QLatin1String("target-range-address")).toString().left(1024);
        m_db.buttons = at(a, NS_TABLE, "display-filter-buttons") == QLatin1String("true");
        m_db.header = at(a, NS_TABLE, "contains-header") != QLatin1String("false");
        m_db.byRows = at(a, NS_TABLE, "orientation") == QLatin1String("row");
        m_inDb = true;
        m_filterDepth = 0;
        m_nodeStack.clear();
        m_keepDb = m_defs.dbRanges.size() < size_t(kMaxOdsDbRanges);
        if (!m_keepDb) ++m_defs.dbRangesOver;
        return;
    }
    if (!m_inDb) return;
    if (name == QLatin1String("filter")) {
        m_db.hasFilter = true;
        if (!a.value(NS_TABLE, QLatin1String("condition-source-range-address")).isEmpty() || !a.value(NS_TABLE, QLatin1String("target-range-address")).isEmpty()
            || at(a, NS_TABLE, "display-duplicates") == QLatin1String("false"))
            m_db.filterElsewhere = true;
        m_filterDepth = 1;
    } else if (m_filterDepth > 0 && (name == QLatin1String("filter-and") || name == QLatin1String("filter-or") || name == QLatin1String("filter-condition"))) {
        const bool leaf = name == QLatin1String("filter-condition");
        int place = -2;
        if (m_db.nodes.size() < size_t(kMaxOdsFilterNodes)) {
            OdsDbNode n;
            n.kind = leaf ? OdsDbNode::Condition : name == QLatin1String("filter-and") ? OdsDbNode::And : OdsDbNode::Or;
            n.parent = m_nodeStack.empty() ? -1 : m_nodeStack.back();
            if (leaf) {
                n.field = a.value(NS_TABLE, QLatin1String("field-number")).toLongLong();
                n.op = at(a, NS_TABLE, "operator");
                n.value = a.value(NS_TABLE, QLatin1String("value")).toString().left(kMaxOdsPageText * 4);
                n.dataType = at(a, NS_TABLE, "data-type");
                n.caseSensitive = at(a, NS_TABLE, "case-sensitive") == QLatin1String("true");
            }
            m_db.nodes.push_back(n);
            place = int(m_db.nodes.size()) - 1;
        } else {
            m_db.nodesOver = true;
        }
        if (!leaf) m_nodeStack.push_back(place);
    } else if (name == QLatin1String("sort")) {
        m_db.hasSort = true;
        if (!a.value(NS_TABLE, QLatin1String("target-range-address")).isEmpty()) m_db.sortElsewhere = true;
        m_db.caseSensitiveSort = at(a, NS_TABLE, "case-sensitive") == QLatin1String("true");
    } else if (name == QLatin1String("sort-by")) {
        if (m_db.sorts.size() < 64) {
            OdsDbSortKey k;
            k.field = a.value(NS_TABLE, QLatin1String("field-number")).toLongLong();
            k.descending = at(a, NS_TABLE, "order") == QLatin1String("descending");
            const QString type = at(a, NS_TABLE, "data-type");
            k.userList = !(type.isEmpty() || type == QLatin1String("automatic") || type == QLatin1String("number") || type == QLatin1String("text"));
            m_db.sorts.push_back(k);
        } else {
            m_db.sortElsewhere = true;
        }
    }
}

void OdsPageReader::endDb(QStringView name)
{
    if (name == QLatin1String("database-range")) {
        if (m_keepDb) m_defs.dbRanges.push_back(m_db);
        m_db = OdsDbRange();
        m_inDb = false;
    } else if (name == QLatin1String("filter")) {
        m_filterDepth = 0;
        m_nodeStack.clear();
    } else if (m_filterDepth > 0 && (name == QLatin1String("filter-and") || name == QLatin1String("filter-or"))) {
        if (!m_nodeStack.empty()) m_nodeStack.pop_back();
    }
}

// ---- the page setup

PageSetup odsPageSetupOf(const OdsPageLayout &l, const OdsMasterPage &m)
{
    PageSetup p;
    double w = 0, h = 0;
    const bool landscape = l.orientation == QLatin1String("landscape");
    if (lengthInches(l.width, &w) && lengthInches(l.height, &h) && w > 0.5 && h > 0.5 && w <= 200 && h <= 200) {
        if (landscape) std::swap(w, h);   // (the file gives the paper turned as it prints: the setup keeps the paper upright and says how it is turned)
        const double wp = w * 72, hp = h * 72;
        p.paperSize = 0;
        // (the sizes the common ones are in the .xlsx form's numbers; any other size is kept in points)
        for (const int id : {1, 5, 7, 3, 8, 9, 11, 12, 13, 14, 66}) {
            double pw = 0, ph = 0;
            paperSizePoints(id, &pw, &ph);
            if (std::abs(pw - wp) < 2 && std::abs(ph - hp) < 2) {
                p.paperSize = id;
                break;
            }
        }
        if (p.paperSize == 0) {
            p.paperWidth = jp::snapToQuarterPoint(wp);
            p.paperHeight = jp::snapToQuarterPoint(hp);
        }
    }
    if (landscape) p.orientation = PageOrientation::Landscape;
    else if (l.orientation == QLatin1String("portrait")) p.orientation = PageOrientation::Portrait;
    PageMargins &mg = p.margins;
    mg.left = boundedMargin(l.marginLeft, mg.left);
    mg.right = boundedMargin(l.marginRight, mg.right);
    const bool hasHeader = m.shown[0] || m.shown[2] || m.shown[4], hasFooter = m.shown[1] || m.shown[3] || m.shown[5];
    // (the page's margin is where the header begins; the cells begin below the header and the space under it)
    const double top = boundedMargin(l.marginTop, mg.top), bottom = boundedMargin(l.marginBottom, mg.bottom);
    if (hasHeader) {
        mg.header = top;
        mg.top = std::min(kMaxMarginInches, top + boundedMargin(l.headerHeight, 0) + boundedMargin(l.headerGap, 0));
    } else {
        mg.top = top;
    }
    if (hasFooter) {
        mg.footer = bottom;
        mg.bottom = std::min(kMaxMarginInches, bottom + boundedMargin(l.footerHeight, 0) + boundedMargin(l.footerGap, 0));
    } else {
        mg.bottom = bottom;
    }
    int n = 0;
    if (!l.scaleTo.isEmpty() && wholeNumber(l.scaleTo, &n)) {
        p.scale = std::clamp(n, kMinPageScale, kMaxPageScale);
    } else {
        int x = 0, y = 0, pages = 0;
        if (!l.scaleX.isEmpty() || !l.scaleY.isEmpty()) {
            p.fitToPage = true;
            p.fitToWidth = l.scaleX.isEmpty() ? 0 : (wholeNumber(l.scaleX, &x) ? std::clamp(x, 0, kMaxFitPages) : 1);
            p.fitToHeight = l.scaleY.isEmpty() ? 0 : (wholeNumber(l.scaleY, &y) ? std::clamp(y, 0, kMaxFitPages) : 1);
        } else if (wholeNumber(l.scalePages, &pages) && pages > 0) {
            p.fitToPage = true;
            p.fitToWidth = 1;   // (one page in all is one wide and one tall; more has no place in the model: the sheet is fitted one page wide, and told)
            p.fitToHeight = pages == 1 ? 1 : 0;
        }
    }
    p.centerHorizontally = l.centering == QLatin1String("horizontal") || l.centering == QLatin1String("both");
    p.centerVertically = l.centering == QLatin1String("vertical") || l.centering == QLatin1String("both");
    const QStringList print = l.print.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    p.headings = print.contains(QLatin1String("headers"));
    p.gridLines = print.contains(QLatin1String("grid"));
    if (print.contains(QLatin1String("annotations"))) p.comments = PrintComments::AsDisplayed;
    if (l.order == QLatin1String("ltr")) p.pageOrder = PageOrder::OverThenDown;
    if (wholeNumber(l.firstNumber, &n) && n > 0 && n < 100000) {
        p.useFirstPageNumber = true;
        p.firstPageNumber = n;
    }
    HeaderFooter &hf = p.headerFooter;
    if (m.shown[0]) hf.oddHeader = m.text[0];
    if (m.shown[1]) hf.oddFooter = m.text[1];
    if (m.shown[2]) hf.evenHeader = m.text[2];
    if (m.shown[3]) hf.evenFooter = m.text[3];
    if (m.shown[4]) hf.firstHeader = m.text[4];
    if (m.shown[5]) hf.firstFooter = m.text[5];
    hf.differentOddEven = m.shown[2] || m.shown[3];
    hf.differentFirst = m.shown[4] || m.shown[5];
    return p;
}

bool odsScaleIsTotal(const OdsPageLayout &l)
{
    int n = 0, pages = 0;
    if ((!l.scaleTo.isEmpty() && wholeNumber(l.scaleTo, &n)) || !l.scaleX.isEmpty() || !l.scaleY.isEmpty()) return false;
    return wholeNumber(l.scalePages, &pages) && pages > 1;
}

// ---- addresses

namespace {

// The sheet name at the start of one end of an address, and what follows its dot ("$'My Sheet'.$A$1", "S.A1", ".B2"); false if the end has no cell.
bool splitEnd(const QString &end, QString *sheet, QString *cell)
{
    QString t = end.trimmed();
    if (t.startsWith(QLatin1Char('$'))) t.remove(0, 1);
    sheet->clear();
    if (t.startsWith(QLatin1Char('\''))) {
        int i = 1;
        while (i < t.size()) {
            if (t[i] == QLatin1Char('\'')) {
                if (i + 1 < t.size() && t[i + 1] == QLatin1Char('\'')) {
                    *sheet += QLatin1Char('\'');
                    i += 2;
                    continue;
                }
                break;
            }
            *sheet += t[i++];
        }
        if (i + 1 >= t.size() || t[i + 1] != QLatin1Char('.')) return false;
        *cell = t.mid(i + 2);
        return true;
    }
    const qsizetype dot = t.lastIndexOf(QLatin1Char('.'));
    if (dot < 0) {
        *cell = t;
        return true;
    }
    *sheet = t.left(dot);
    *cell = t.mid(dot + 1);
    return true;
}

} // namespace

bool odsParseRange(const QString &address, QString *sheet, CellRange *range)
{
    // (a colon inside a quoted name is not the range's)
    qsizetype colon = -1;
    bool quoted = false;
    for (qsizetype i = 0; i < address.size(); ++i) {
        if (address[i] == QLatin1Char('\'')) quoted = !quoted;
        else if (address[i] == QLatin1Char(':') && !quoted) {
            colon = i;
            break;
        }
    }
    QString s1, c1, s2, c2;
    if (!splitEnd(colon < 0 ? address : address.left(colon), &s1, &c1)) return false;
    if (colon < 0) {
        c2 = c1;
        s2 = s1;
    } else if (!splitEnd(address.mid(colon + 1), &s2, &c2)) {
        return false;
    }
    quint32 r1 = 0, k1 = 0, r2 = 0, k2 = 0;
    if (!odfCellOf(c1, &r1, &k1) || !odfCellOf(c2, &r2, &k2)) return false;
    if (!s2.isEmpty() && s2 != s1) return false;
    *sheet = s1;
    CellRange r;
    r.row1 = std::min(r1, r2);
    r.row2 = std::max(r1, r2);
    r.col1 = std::min(k1, k2);
    r.col2 = std::max(k1, k2);
    r.valid = true;
    *range = r;
    return true;
}

QVector<CellRange> odsPrintRanges(const QString &attribute, const QString &sheet, qint64 *left)
{
    QVector<CellRange> out;
    // the blocks are told apart by spaces outside quotes
    QStringList parts;
    QString cur;
    bool quoted = false;
    for (const QChar c : attribute.left(1 << 20)) {
        if (c == QLatin1Char('\'')) quoted = !quoted;
        if (c == QLatin1Char(' ') && !quoted) {
            if (!cur.isEmpty()) parts << cur;
            cur.clear();
            if (parts.size() > 4 * kMaxPrintAreas) break;
        } else {
            cur += c;
        }
    }
    if (!cur.isEmpty()) parts << cur;
    for (const QString &part : parts) {
        QString on;
        CellRange r;
        if (!odsParseRange(part, &on, &r) || (!on.isEmpty() && on != sheet) || r.row2 >= kMaxRows || r.col2 >= kMaxColumns) {
            if (left) ++*left;
            continue;
        }
        if (out.size() >= kMaxPrintAreas) {
            if (left) ++*left;
            continue;
        }
        out.append(r);
    }
    return out;
}

// ---- the filter

namespace {

struct Cond {
    QString op, value;
    bool number = false;
};

// The model's condition for a comparison of the file's: false if the model has none.
bool customOf(const OdsDbNode &n, FilterColumn::Condition *out)
{
    const QString &o = n.op;
    using Op = FilterColumn::Op;
    out->value = n.value;
    if (o == QLatin1String("=")) out->op = Op::Equal;
    else if (o == QLatin1String("!=")) out->op = Op::NotEqual;
    else if (o == QLatin1String("<")) out->op = Op::Less;
    else if (o == QLatin1String("<=")) out->op = Op::LessEqual;
    else if (o == QLatin1String(">")) out->op = Op::Greater;
    else if (o == QLatin1String(">=")) out->op = Op::GreaterEqual;
    else if (o == QLatin1String("contains")) { out->op = Op::Equal; out->value = QLatin1Char('*') + n.value + QLatin1Char('*'); }
    else if (o == QLatin1String("!contains")) { out->op = Op::NotEqual; out->value = QLatin1Char('*') + n.value + QLatin1Char('*'); }
    else if (o == QLatin1String("begins-with")) { out->op = Op::Equal; out->value = n.value + QLatin1Char('*'); }
    else if (o == QLatin1String("!begins-with")) { out->op = Op::NotEqual; out->value = n.value + QLatin1Char('*'); }
    else if (o == QLatin1String("ends-with")) { out->op = Op::Equal; out->value = QLatin1Char('*') + n.value; }
    else if (o == QLatin1String("!ends-with")) { out->op = Op::NotEqual; out->value = QLatin1Char('*') + n.value; }
    else if (o == QLatin1String("!empty")) { out->op = Op::NotEqual; out->value.clear(); }
    else return false;
    return true;
}

// The model's column for the conditions of one column: `together` says how two are joined (and, or; or a group of them). False when the model has no column like it.
bool columnOf(const QVector<const OdsDbNode *> &conds, bool orJoined, FilterColumn *col)
{
    for (const OdsDbNode *n : conds)
        if (n->caseSensitive) return false;
    if (conds.size() == 1) {
        const OdsDbNode &n = *conds[0];
        if (n.op == QLatin1String("=")) {
            col->kind = FilterColumn::Kind::Values;
            if (n.value.isEmpty()) col->blank = true;
            else col->values << n.value;
            return true;
        }
        if (n.op == QLatin1String("empty")) {
            col->kind = FilterColumn::Kind::Values;
            col->blank = true;
            return true;
        }
        const bool top = n.op == QLatin1String("top values") || n.op == QLatin1String("top percent"), bottom = n.op == QLatin1String("bottom values") || n.op == QLatin1String("bottom percent");
        if (top || bottom) {
            bool ok = false;
            const double v = n.value.toDouble(&ok);
            if (!ok || !std::isfinite(v) || v < 1 || v > 1e6) return false;
            col->kind = FilterColumn::Kind::Top10;
            col->top = top;
            col->percent = n.op.endsWith(QLatin1String("percent"));
            col->count = v;
            return true;
        }
        FilterColumn::Condition c;
        if (!customOf(n, &c)) return false;
        col->kind = FilterColumn::Kind::Custom;
        col->conditions << c;
        return true;
    }
    if (conds.size() < 2) return false;
    bool allEqual = true;
    for (const OdsDbNode *n : conds) allEqual = allEqual && n->op == QLatin1String("=");
    if (orJoined && allEqual) {
        col->kind = FilterColumn::Kind::Values;
        for (const OdsDbNode *n : conds) {
            if (n->value.isEmpty()) col->blank = true;
            else col->values << n->value;
        }
        return true;
    }
    if (conds.size() != 2) return false;
    col->kind = FilterColumn::Kind::Custom;
    col->both = !orJoined;
    for (const OdsDbNode *n : conds) {
        FilterColumn::Condition c;
        if (!customOf(*n, &c)) return false;
        col->conditions << c;
    }
    return true;
}

} // namespace

bool odsFilterOf(const OdsDbRange &db, const CellRange &range, OdsFilterRead *out)
{
    *out = OdsFilterRead();
    if (!db.buttons || !range.valid || db.byRows || !db.header) return false;
    AutoFilter &f = out->filter;
    f.ref = range;
    const quint32 width = range.col2 - range.col1 + 1;
    // ---- the conditions, as the model has them: one column holds one kind of condition
    if (db.hasFilter) {
        bool unheld = db.filterElsewhere || db.nodesOver;
        struct Group {
            QVector<const OdsDbNode *> conds;
            bool orJoined = false, set = false;
        };
        QMap<quint32, Group> columns;
        auto field = [&](const OdsDbNode &n, quint32 *c) {
            if (n.field < 0 || n.field >= qint64(width)) return false;
            *c = quint32(n.field);
            return true;
        };
        // (the filter's own children, and, inside an and, those of an or that are all of one column)
        std::vector<int> roots;
        for (size_t i = 0; i < db.nodes.size(); ++i)
            if (db.nodes[i].parent == -1) roots.push_back(int(i));
        auto addCondition = [&](int i) {
            quint32 c = 0;
            if (!field(db.nodes[size_t(i)], &c)) return false;
            Group &g = columns[c];
            if (g.set && g.orJoined) return false;
            g.conds.append(&db.nodes[size_t(i)]);
            g.set = true;
            return true;
        };
        auto addOr = [&](int i) {
            quint32 c = 0;
            bool first = true;
            Group g;
            for (size_t k = 0; k < db.nodes.size(); ++k) {
                if (db.nodes[k].parent != i) continue;
                if (db.nodes[k].kind != OdsDbNode::Condition) return false;
                quint32 here = 0;
                if (!field(db.nodes[k], &here) || (!first && here != c)) return false;
                c = here;
                first = false;
                g.conds.append(&db.nodes[k]);
            }
            if (columns.contains(c) && columns[c].set) return false;
            g.orJoined = true;
            g.set = true;
            if (!g.conds.isEmpty()) columns[c] = g;
            return true;
        };
        std::function<bool(int)> addAnd = [&](int i) {
            for (size_t k = 0; k < db.nodes.size(); ++k) {
                if (db.nodes[k].parent != i) continue;
                const int ki = int(k);
                if (db.nodes[k].kind == OdsDbNode::Condition) {
                    if (!addCondition(ki)) return false;
                } else if (db.nodes[k].kind == OdsDbNode::Or) {
                    if (!addOr(ki)) return false;
                } else if (!addAnd(ki)) {
                    return false;
                }
            }
            return true;
        };
        if (!unheld) {
            if (roots.size() > 1) {
                unheld = true;
            } else if (roots.size() == 1) {
                const OdsDbNode &r = db.nodes[size_t(roots[0])];
                if (r.kind == OdsDbNode::Condition) unheld = !addCondition(roots[0]);
                else if (r.kind == OdsDbNode::Or) unheld = !addOr(roots[0]);
                else unheld = !addAnd(roots[0]);
            }
        }
        if (!unheld) {
            for (auto it = columns.cbegin(); it != columns.cend(); ++it) {
                FilterColumn col;
                col.column = it.key();
                if (!columnOf(it.value().conds, it.value().orJoined, &col)) {
                    unheld = true;
                    break;
                }
                f.columns.append(col);
            }
        }
        if (unheld) {
            f.columns.clear();
            out->columnsUnheld = true;
        }
    }
    // ---- the sort: a state the .xlsx form keeps inside its filter
    if (db.hasSort) {
        if (db.sortElsewhere || db.sorts.isEmpty()) out->sortUnheld = true;
        QString state;
        bool any = false;
        const quint32 first = range.row1 + 1;
        for (const OdsDbSortKey &k : db.sorts) {
            if (k.field < 0 || k.field >= qint64(width) || k.userList) {
                out->sortUnheld = true;
                continue;
            }
            const QString col = columnName(range.col1 + quint32(k.field));
            state += QStringLiteral("<sortCondition ref=\"%1%2:%1%3\"%4/>").arg(col).arg(first + 1).arg(range.row2 + 1).arg(k.descending ? QStringLiteral(" descending=\"1\"") : QString());
            any = true;
        }
        CellRange statedRange = range;
        statedRange.row1 = first;
        if (any && first <= range.row2)
            f.sortState = QStringLiteral("<sortState ref=\"%1\"%2>").arg(rangeName(statedRange), db.caseSensitiveSort ? QStringLiteral(" caseSensitive=\"1\"") : QString()) + state
                          + QStringLiteral("</sortState>");
    }
    return true;
}

// ---- writing

namespace {

QString xmlEscape(const QString &s) { return s.toHtmlEscaped().replace(QLatin1Char('"'), QLatin1String("&quot;")); }

QString conditionXml(quint32 field, const QString &op, const QString &value)
{
    bool number = false;
    value.toDouble(&number);
    return QStringLiteral("<table:filter-condition table:field-number=\"%1\" table:value=\"%2\" table:operator=\"%3\"%4/>")
        .arg(field)
        .arg(xmlEscape(value), op, number && !value.isEmpty() ? QStringLiteral(" table:data-type=\"number\"") : QString());
}

// The file's comparison for a model's condition: wildcards at the ends of a text say contains, begins with, and ends with.
QString comparisonXml(quint32 field, const FilterColumn::Condition &c)
{
    using Op = FilterColumn::Op;
    QString v = c.value;
    const bool equal = c.op == Op::Equal, notEqual = c.op == Op::NotEqual;
    if ((equal || notEqual) && v.size() >= 2 && v.startsWith(QLatin1Char('*')) && v.endsWith(QLatin1Char('*')) && !v.mid(1, v.size() - 2).contains(QRegularExpression(QStringLiteral("[*?~]"))))
        return conditionXml(field, notEqual ? QStringLiteral("!contains") : QStringLiteral("contains"), v.mid(1, v.size() - 2));
    if ((equal || notEqual) && v.size() >= 2 && v.endsWith(QLatin1Char('*')) && !v.chopped(1).contains(QRegularExpression(QStringLiteral("[*?~]"))))
        return conditionXml(field, notEqual ? QStringLiteral("!begins-with") : QStringLiteral("begins-with"), v.chopped(1));
    if ((equal || notEqual) && v.size() >= 2 && v.startsWith(QLatin1Char('*')) && !v.mid(1).contains(QRegularExpression(QStringLiteral("[*?~]"))))
        return conditionXml(field, notEqual ? QStringLiteral("!ends-with") : QStringLiteral("ends-with"), v.mid(1));
    if (notEqual && v.isEmpty()) return conditionXml(field, QStringLiteral("!empty"), QString());
    QString op;
    switch (c.op) {
    case Op::Equal: op = QStringLiteral("="); break;
    case Op::NotEqual: op = QStringLiteral("!="); break;
    case Op::Greater: op = QStringLiteral("&gt;"); break;
    case Op::GreaterEqual: op = QStringLiteral("&gt;="); break;
    case Op::Less: op = QStringLiteral("&lt;"); break;
    case Op::LessEqual: op = QStringLiteral("&lt;="); break;
    }
    return conditionXml(field, op, v);
}

} // namespace

QString odsDatabaseRangeXml(const AutoFilter &f, const QString &sheet, const QString &name, bool *unheld)
{
    if (!f.ref.valid) return QString();
    QString filter, sort;
    for (const FilterColumn &c : f.columns) {
        const quint32 field = c.column;
        switch (c.kind) {
        case FilterColumn::Kind::None: break;
        case FilterColumn::Kind::Values: {
            if (!c.dates.isEmpty()) *unheld = true;
            QStringList each;
            for (const QString &v : c.values) each << conditionXml(field, QStringLiteral("="), v);
            if (c.blank) each << conditionXml(field, QStringLiteral("empty"), QString());
            if (each.size() == 1) filter += each[0];
            else if (each.size() > 1) filter += QStringLiteral("<table:filter-or>") + each.join(QString()) + QStringLiteral("</table:filter-or>");
            else if (!c.dates.isEmpty()) {}
            break;
        }
        case FilterColumn::Kind::Custom: {
            QStringList each;
            for (const FilterColumn::Condition &k : c.conditions) each << comparisonXml(field, k);
            if (each.size() == 1 || c.both) filter += each.join(QString());
            else if (each.size() > 1) filter += QStringLiteral("<table:filter-or>") + each.join(QString()) + QStringLiteral("</table:filter-or>");
            break;
        }
        case FilterColumn::Kind::Top10:
            filter += conditionXml(field, c.top ? (c.percent ? QStringLiteral("top percent") : QStringLiteral("top values")) : (c.percent ? QStringLiteral("bottom percent") : QStringLiteral("bottom values")),
                                   QString::number(c.count, 'g', 15));
            break;
        default: *unheld = true; break;
        }
    }
    if (!f.sortState.isEmpty()) {
        QXmlStreamReader r(f.sortState);
        bool ok = true;
        QStringList keys;
        while (!r.atEnd()) {
            if (r.readNext() != QXmlStreamReader::StartElement || r.name() != QLatin1String("sortCondition")) continue;
            const QXmlStreamAttributes a = r.attributes();
            const QString by = a.value(QLatin1String("sortBy")).toString();
            CellRange cr;
            if ((!by.isEmpty() && by != QLatin1String("value")) || !a.value(QLatin1String("customList")).toString().isEmpty() || !parseRangeRef(a.value(QLatin1String("ref")), &cr) || cr.col1 < f.ref.col1 || keys.size() >= 64) {
                ok = false;
                continue;
            }
            const bool down = a.value(QLatin1String("descending")).toString() == QLatin1String("1") || a.value(QLatin1String("descending")).toString() == QLatin1String("true");
            keys << QStringLiteral("<table:sort-by table:field-number=\"%1\" table:data-type=\"automatic\" table:order=\"%2\"/>").arg(cr.col1 - f.ref.col1).arg(down ? QStringLiteral("descending") : QStringLiteral("ascending"));
        }
        if (r.hasError()) ok = false;
        if (!ok) *unheld = true;
        if (!keys.isEmpty()) sort = QStringLiteral("<table:sort table:bind-styles-to-content=\"false\">") + keys.join(QString()) + QStringLiteral("</table:sort>");
    }
    const QString target = sheet + QLatin1Char('.') + cellName(f.ref.row1, f.ref.col1) + QLatin1Char(':') + sheet + QLatin1Char('.') + cellName(f.ref.row2, f.ref.col2);
    QString x = QStringLiteral("<table:database-range table:name=\"%1\" table:target-range-address=\"%2\" table:display-filter-buttons=\"true\">").arg(xmlEscape(name), xmlEscape(target));
    if (!filter.isEmpty()) x += QStringLiteral("<table:filter><table:filter-and>") + filter + QStringLiteral("</table:filter-and></table:filter>");
    return x + sort + QStringLiteral("</table:database-range>");
}

// ---- links to files

namespace {

// An address that names a file by a path from the workbook's own folder: no scheme or drive (no colon before the first slash), no leading slash, and not a place in a workbook.
bool isRelativeFile(const QString &a)
{
    if (a.isEmpty() || a.startsWith(QLatin1Char('#')) || a.startsWith(QLatin1Char('/')) || a.startsWith(QLatin1Char('\\'))) return false;
    for (const QChar c : a) {
        if (c == QLatin1Char('/') || c == QLatin1Char('\\') || c == QLatin1Char('?')) break;
        if (c == QLatin1Char(':')) return false;
    }
    return true;
}

} // namespace

QString odsLinkToModel(const QString &href)
{
    if (isRelativeFile(href) && href.startsWith(QLatin1String("../"))) return href.mid(3);
    return href;
}

QString odsLinkFromModel(const QString &target)
{
    if (isRelativeFile(target)) return QLatin1String("../") + target;
    return target;
}

} // namespace jp::office::sheet
