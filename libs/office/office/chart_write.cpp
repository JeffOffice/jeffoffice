#include "office/chart_write.h"

#include "office/xml.h"

#include <QDomDocument>
#include <functional>
#include <QHash>
#include <QSet>
#include <QTextStream>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <algorithm>
#include <cmath>

namespace jp::office {

namespace {

const char kCNs[] = "http://schemas.openxmlformats.org/drawingml/2006/chart";
const char kC15Ns[] = "http://schemas.microsoft.com/office/drawing/2012/chart";
const char kANs[] = "http://schemas.openxmlformats.org/drawingml/2006/main";
const char kRNs[] = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";

// Text an XML 1.0 document can hold: control characters are left out.
QString clean(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (int i = 0; i < text.size(); ++i) {
        const ushort c = text[i].unicode();
        if (c == 0x9 || c == 0xA || c == 0xD || (c >= 0x20 && c < 0xD800) || (c >= 0xE000 && c < 0xFFFE)) out += text[i];
        else if (QChar::isHighSurrogate(c) && i + 1 < text.size() && QChar::isLowSurrogate(text[i + 1].unicode())) {
            out += text[i];
            out += text[++i];
        }
    }
    return out;
}

QString hex(const QColor &c) { return c.name(QColor::HexRgb).mid(1).toUpper(); }

QString number(double v)
{
    if (!std::isfinite(v)) return QStringLiteral("0");
    if (v == 0 && std::signbit(v)) return QStringLiteral("-0");
    // (The usual 15 digits when they read back as the same number; else the fewest more that do: a number the file holds to 17 digits is written to 17.)
    QString text = QString::number(v, 'g', 15);
    for (int digits = 16; digits <= 17 && text.toDouble() != v; ++digits) text = QString::number(v, 'g', digits);
    return text;
}

// A number format that shows days (a date's), with no time of day, no quotes, and no digit places.
bool isDayFormat(const QString &format)
{
    const QString f = format.toLower();
    return (f.contains(QLatin1Char('y')) || f.contains(QLatin1Char('d'))) && !f.contains(QLatin1Char('h')) && !f.contains(QLatin1Char('s')) && !f.contains(QLatin1Char('"')) &&
           !f.contains(QLatin1Char('0')) && !f.contains(QLatin1Char('#')) && !f.contains(QLatin1Char('['));
}

class Writer {
public:
    explicit Writer(const Chart &chart) : c(chart), w(&out)
    {
        w.setAutoFormatting(false);
    }

    QByteArray run()
    {
        w.writeStartDocument(QStringLiteral("1.0"), true);
        w.writeStartElement(QStringLiteral("c:chartSpace"));
        w.writeNamespace(QString::fromLatin1(kCNs), QStringLiteral("c"));
        w.writeNamespace(QString::fromLatin1(kANs), QStringLiteral("a"));
        w.writeNamespace(QString::fromLatin1(kRNs), QStringLiteral("r"));
        val("c:date1904", c.dateSystem == calc::DateSystem::Date1904 ? QStringLiteral("1") : QStringLiteral("0"));
        val("c:lang", QStringLiteral("en-US"));
        val("c:roundedCorners", QStringLiteral("0"));
        val("c:style", QString::number(std::clamp(c.style, 1, 48)));
        if (!c.pivotName.isEmpty()) {
            w.writeStartElement(QStringLiteral("c:pivotSource"));
            w.writeTextElement(QStringLiteral("c:name"), c.pivotName);
            val("c:fmtId", QString::number(c.pivotFmtId));
            if (c.pivotButtons.set || !c.pivotSourceExt.isEmpty()) {
                static const char kC14Ns[] = "http://schemas.microsoft.com/office/drawing/2007/8/2/chart";
                w.writeStartElement(QStringLiteral("c:extLst"));
                if (c.pivotButtons.set) {
                    w.writeStartElement(QStringLiteral("c:ext"));
                    w.writeAttribute(QStringLiteral("uri"), QStringLiteral("{781A3756-C4B2-4CAC-9D66-4F8BD8637D16}"));
                    w.writeNamespace(QString::fromLatin1(kC14Ns), QStringLiteral("c14"));
                    w.writeStartElement(QStringLiteral("c14:pivotOptions"));
                    // (an element the file did not write stays unwritten unless it is on now)
                    const struct { const char *name; bool on; } zones[5] = {{"c14:dropZoneFilter", c.pivotButtons.filter}, {"c14:dropZoneCategories", c.pivotButtons.categories},
                                                                            {"c14:dropZoneData", c.pivotButtons.data}, {"c14:dropZoneSeries", c.pivotButtons.series},
                                                                            {"c14:dropZonesVisible", c.pivotButtons.visible}};
                    for (int k = 0; k < 5; ++k) {
                        if (!zones[k].on && !(c.pivotButtons.present & (1 << k))) continue;
                        w.writeEmptyElement(QString::fromLatin1(zones[k].name));
                        w.writeAttribute(QStringLiteral("val"), zones[k].on ? QStringLiteral("1") : QStringLiteral("0"));
                    }
                    raw(c.pivotButtons.innerExtra);
                    w.writeEndElement();
                    raw(c.pivotButtons.extExtra);
                    w.writeEndElement();
                }
                raw(c.pivotSourceExt);
                w.writeEndElement();
            }
            w.writeEndElement();
        }
        chart();
        // the chart area
        shapeProps(c.background, c.backgroundNone && !c.background.isValid(), c.border, QColor(), 0, false, &c.backgroundKept);
        if (hasFont(c.font)) textProps(c.font, false, 0);
        if (!c.externalDataId.isEmpty()) {
            w.writeStartElement(QStringLiteral("c:externalData"));
            w.writeAttribute(QString::fromLatin1(kRNs), QStringLiteral("id"), c.externalDataId);
            flag("c:autoUpdate", c.externalAutoUpdate);
            w.writeEndElement();
        }
        if (!c.userShapesId.isEmpty()) {
            w.writeEmptyElement(QStringLiteral("c:userShapes"));
            w.writeAttribute(QString::fromLatin1(kRNs), QStringLiteral("id"), c.userShapesId);
        }
        w.writeEndElement();
        w.writeEndDocument();
        return out;
    }

private:
    const Chart &c;
    QByteArray out;
    QXmlStreamWriter w;
    int m_serial = 0;
    bool m_threeQuarters = false;   // a bubble's fill is written as 75 percent, not 191 of 255 (74902)
    bool m_formulaRefs = false;   // the series being written is one a filter leaves out of a radar

    void val(const char *name, const QString &v)
    {
        w.writeEmptyElement(QString::fromLatin1(name));
        w.writeAttribute(QStringLiteral("val"), v);
    }
    void flag(const char *name, bool v) { val(name, v ? QStringLiteral("1") : QStringLiteral("0")); }
    void text(const char *name, const QString &t)
    {
        w.writeTextElement(QString::fromLatin1(name), clean(t));
    }

    static bool hasFont(const ChartFont &f) { return f.size > 0 || f.bold >= 0 || f.italic >= 0 || f.color.isValid() || !f.family.isEmpty(); }

    void colorFill(const QColor &color)
    {
        w.writeStartElement(QStringLiteral("a:solidFill"));
        w.writeStartElement(QStringLiteral("a:srgbClr"));
        w.writeAttribute(QStringLiteral("val"), hex(color));
        if (color.alpha() < 255) {
            w.writeEmptyElement(QStringLiteral("a:alpha"));
            w.writeAttribute(QStringLiteral("val"), QString::number(m_threeQuarters && color.alpha() == 191 ? 75000 : int(std::lround(color.alphaF() * 100000))));
        }
        w.writeEndElement();
        w.writeEndElement();
    }

    void line(const ChartLine &l, const QColor &fallback = QColor(), double fallbackWidth = 0, bool round = false)
    {
        if (!l.set && !fallback.isValid()) return;
        w.writeStartElement(QStringLiteral("a:ln"));
        const double width = l.width > 0 ? l.width : fallbackWidth;
        if (width > 0) w.writeAttribute(QStringLiteral("w"), QString::number(qint64(std::llround(width * 12700))));
        if (round) w.writeAttribute(QStringLiteral("cap"), QStringLiteral("rnd"));
        if (l.none) {
            w.writeEmptyElement(QStringLiteral("a:noFill"));
        } else {
            const QColor color = l.color.isValid() ? l.color : fallback;
            if (color.isValid()) colorFill(color);
            if (!l.dash.isEmpty()) val("a:prstDash", l.dash);
            if (round) w.writeEmptyElement(QStringLiteral("a:round"));
        }
        w.writeEndElement();
    }

    // Markup the model kept as the file wrote it (one element, or several one after another).
    void raw(const QByteArray &xml)
    {
        if (xml.isEmpty()) return;
        QXmlStreamReader r(QByteArray("<k>") + xml + "</k>");
        int depth = 0;
        while (!r.atEnd()) {
            const QXmlStreamReader::TokenType t = r.readNext();
            if (t == QXmlStreamReader::StartDocument || t == QXmlStreamReader::EndDocument || t == QXmlStreamReader::Invalid) continue;
            if (t == QXmlStreamReader::StartElement && depth++ == 0) continue;
            if (t == QXmlStreamReader::EndElement && --depth == 0) continue;
            switch (t) {
            case QXmlStreamReader::StartElement:
                w.writeStartElement(r.qualifiedName().toString());
                for (const QXmlStreamNamespaceDeclaration &d : r.namespaceDeclarations()) {
                    const QString prefix = d.prefix().toString(), uri = d.namespaceUri().toString();
                    // (the part's own three are declared on its root)
                    if ((prefix == QLatin1String("c") && uri == QLatin1String(kCNs)) || (prefix == QLatin1String("a") && uri == QLatin1String(kANs)) || (prefix == QLatin1String("r") && uri == QLatin1String(kRNs))) continue;
                    w.writeNamespace(uri, prefix);
                }
                for (const QXmlStreamAttribute &attribute : r.attributes()) w.writeAttribute(attribute.qualifiedName().toString(), attribute.value().toString());
                break;
            case QXmlStreamReader::EndElement: w.writeEndElement(); break;
            case QXmlStreamReader::Characters: w.writeCharacters(r.text().toString()); break;
            default: break;
            }
        }
    }

    // c:spPr with a fill (invalid: none written; `noFill`: no fill) and a line; `kept` is what the file had of a gradient fill (written while the fill is the color the model took of it) and of effects.
    void shapeProps(const QColor &fill, bool noFill, const ChartLine &l, const QColor &lineFallback = QColor(), double lineWidth = 0, bool round = false, const ChartKept *kept = nullptr)
    {
        const bool keepFill = kept && !kept->fill.isEmpty() && !noFill && fill == kept->fillColor;
        const bool keepEffects = kept && !kept->effects.isEmpty();
        if (!fill.isValid() && !noFill && !l.set && !lineFallback.isValid() && !keepFill && !keepEffects) return;
        w.writeStartElement(QStringLiteral("c:spPr"));
        if (noFill) w.writeEmptyElement(QStringLiteral("a:noFill"));
        else if (keepFill) raw(kept->fill);
        else if (fill.isValid()) colorFill(fill);
        line(l, lineFallback, lineWidth, round);
        if (keepEffects) raw(kept->effects);
        w.writeEndElement();
    }

    void runProps(const char *element, const ChartFont &f, bool withLang)
    {
        w.writeStartElement(QString::fromLatin1(element));
        if (withLang) w.writeAttribute(QStringLiteral("lang"), QStringLiteral("en-US"));
        if (f.size > 0) w.writeAttribute(QStringLiteral("sz"), QString::number(int(std::lround(f.size * 100))));
        if (f.bold >= 0) w.writeAttribute(QStringLiteral("b"), f.bold ? QStringLiteral("1") : QStringLiteral("0"));
        if (f.italic >= 0) w.writeAttribute(QStringLiteral("i"), f.italic ? QStringLiteral("1") : QStringLiteral("0"));
        if (f.color.isValid()) colorFill(f.color);
        if (!f.family.isEmpty()) {
            w.writeEmptyElement(QStringLiteral("a:latin"));
            w.writeAttribute(QStringLiteral("typeface"), clean(f.family));
        }
        w.writeEndElement();
    }

    void bodyProps(bool hasRotation, double rotation)
    {
        w.writeEmptyElement(QStringLiteral("a:bodyPr"));
        if (hasRotation) {
            w.writeAttribute(QStringLiteral("rot"), QString::number(qint64(std::llround(rotation * 60000))));
            w.writeAttribute(QStringLiteral("vert"), QStringLiteral("horz"));
        }
    }

    void textProps(const ChartFont &f, bool hasRotation, double rotation)
    {
        w.writeStartElement(QStringLiteral("c:txPr"));
        bodyProps(hasRotation, rotation);
        w.writeEmptyElement(QStringLiteral("a:lstStyle"));
        w.writeStartElement(QStringLiteral("a:p"));
        w.writeStartElement(QStringLiteral("a:pPr"));
        runProps("a:defRPr", f, false);
        w.writeEndElement();
        w.writeEmptyElement(QStringLiteral("a:endParaRPr"));
        w.writeAttribute(QStringLiteral("lang"), QStringLiteral("en-US"));
        w.writeEndElement();
        w.writeEndElement();
    }

    void manualPlace(bool edge, double x, double y, double wd, double ht, const char *target = nullptr)
    {
        w.writeStartElement(QStringLiteral("c:layout"));
        w.writeStartElement(QStringLiteral("c:manualLayout"));
        if (target) val("c:layoutTarget", QString::fromLatin1(target));
        if (edge) {
            val("c:xMode", QStringLiteral("edge"));
            val("c:yMode", QStringLiteral("edge"));
        }
        val("c:x", number(x));
        val("c:y", number(y));
        if (wd > 0 && ht > 0) {
            val("c:w", number(wd));
            val("c:h", number(ht));
        }
        w.writeEndElement();
        w.writeEndElement();
    }

    void title(const ChartTitle &t, bool isAxis)
    {
        w.writeStartElement(QStringLiteral("c:title"));
        const bool own = !t.automatic && (!t.text.isEmpty() || !t.ref.isEmpty());
        if (own && !t.ref.isEmpty()) {
            w.writeStartElement(QStringLiteral("c:tx"));
            w.writeStartElement(QStringLiteral("c:strRef"));
            text("c:f", t.ref);
            w.writeStartElement(QStringLiteral("c:strCache"));
            val("c:ptCount", QStringLiteral("1"));
            w.writeStartElement(QStringLiteral("c:pt"));
            w.writeAttribute(QStringLiteral("idx"), QStringLiteral("0"));
            text("c:v", t.text);
            w.writeEndElement();
            w.writeEndElement();
            w.writeEndElement();
            w.writeEndElement();
        } else if (own) {
            w.writeStartElement(QStringLiteral("c:tx"));
            w.writeStartElement(QStringLiteral("c:rich"));
            // an axis title's usual turn (the value axis' runs up the side) is the reader's to decide; a turn the file said is written
            bodyProps(t.hasRotation, t.rotation);
            w.writeEmptyElement(QStringLiteral("a:lstStyle"));
            const QStringList lines = t.text.split(QLatin1Char('\n'));
            for (const QString &lineText : lines) {
                w.writeStartElement(QStringLiteral("a:p"));
                w.writeStartElement(QStringLiteral("a:pPr"));
                runProps("a:defRPr", t.font, false);
                w.writeEndElement();
                w.writeStartElement(QStringLiteral("a:r"));
                runProps("a:rPr", t.font, true);
                text("a:t", lineText);
                w.writeEndElement();
                w.writeEndElement();
            }
            w.writeEndElement();
            w.writeEndElement();
        }
        if (t.manual) manualPlace(true, t.x, t.y, 0, 0);
        flag("c:overlay", t.overlay);
        // (the look of a title that holds no words of its own, or follows a cell, rides on its text properties)
        if (!(own && t.ref.isEmpty()) && (hasFont(t.font) || t.hasRotation)) textProps(t.font, t.hasRotation, t.rotation);
        Q_UNUSED(isAxis);
        w.writeEndElement();
    }

    // A c:tx / c:cat / c:val with references and caches.
    void strCache(const QStringList &items)
    {
        w.writeStartElement(QStringLiteral("c:strCache"));
        val("c:ptCount", QString::number(items.size()));
        for (int i = 0; i < items.size(); ++i) {
            if (items[i].isEmpty()) continue;
            w.writeStartElement(QStringLiteral("c:pt"));
            w.writeAttribute(QStringLiteral("idx"), QString::number(i));
            text("c:v", items[i]);
            w.writeEndElement();
        }
        w.writeEndElement();
    }
    void numCache(const char *element, const QVector<double> &items, const QString &format)
    {
        w.writeStartElement(QString::fromLatin1(element));
        text("c:formatCode", format.isEmpty() ? QStringLiteral("General") : format);
        val("c:ptCount", QString::number(items.size()));
        for (int i = 0; i < items.size(); ++i) {
            if (std::isnan(items[i]) || !std::isfinite(items[i])) continue;
            w.writeStartElement(QStringLiteral("c:pt"));
            w.writeAttribute(QStringLiteral("idx"), QString::number(i));
            text("c:v", number(items[i]));
            w.writeEndElement();
        }
        w.writeEndElement();
    }

    void categoryData(const char *element, const ChartSeries &s)
    {
        const bool numeric = s.categoryRefNumeric && !s.categoryNumbers.isEmpty();
        if (s.categoryRef.isEmpty() && s.categories.isEmpty()) return;
        w.writeStartElement(QString::fromLatin1(element));
        if (!s.categoryRef.isEmpty()) {
            w.writeStartElement(QString::fromLatin1(numeric ? "c:numRef" : "c:strRef"));
            reference(s.categoryRef);
            if (numeric) numCache("c:numCache", s.categoryNumbers, s.categoryFormat);
            else strCache(s.categories);
            w.writeEndElement();
        } else {
            w.writeStartElement(QStringLiteral("c:strLit"));
            val("c:ptCount", QString::number(s.categories.size()));
            for (int i = 0; i < s.categories.size(); ++i) {
                if (s.categories[i].isEmpty()) continue;
                w.writeStartElement(QStringLiteral("c:pt"));
                w.writeAttribute(QStringLiteral("idx"), QString::number(i));
                text("c:v", s.categories[i]);
                w.writeEndElement();
            }
            w.writeEndElement();
        }
        w.writeEndElement();
    }

    void numberData(const char *element, const QString &ref, const QVector<double> &items, const QString &format)
    {
        if (ref.isEmpty() && items.isEmpty()) return;
        w.writeStartElement(QString::fromLatin1(element));
        if (!ref.isEmpty()) {
            w.writeStartElement(QStringLiteral("c:numRef"));
            reference(ref);
            numCache("c:numCache", items, format);
            w.writeEndElement();
        } else {
            numCache("c:numLit", items, format);
        }
        w.writeEndElement();
    }

    void marker(const ChartMarker &m, const QColor &seriesColor, bool bare)
    {
        // `bare`: markers are drawn by default; only a marker the model changes is written
        if (bare && m.symbol == ChartMarker::Auto && !m.fill.isValid() && !m.line.isValid() && !m.noFill && !m.noLine) return;
        static const char *names[] = {"auto", "none", "circle", "dash", "diamond", "dot", "plus", "square", "star", "triangle", "x"};
        w.writeStartElement(QStringLiteral("c:marker"));
        val("c:symbol", QString::fromLatin1(names[int(m.symbol)]));
        if (m.symbol != ChartMarker::None) {
            val("c:size", QString::number(int(std::lround(m.size))));
            const QColor fill = m.fill.isValid() ? m.fill : (m.symbol == ChartMarker::Auto ? QColor() : seriesColor);
            ChartLine ln;
            if (m.noLine) {
                ln.set = true;
                ln.none = true;
            } else if (m.line.isValid()) {
                ln.set = true;
                ln.color = m.line;
            }
            shapeProps(fill, m.noFill, ln);
        }
        w.writeEndElement();
    }

    // The properties of a leader line, as markup for raw(): a line of its own, with the fill of none left out.
    static QByteArray leaderProps(const ChartLine &l)
    {
        QByteArray x = "<c:spPr><a:ln";
        if (l.width > 0) x += " w=\"" + QByteArray::number(qint64(std::llround(std::min(l.width, 100.0) * 12700))) + "\"";
        x += ">";
        if (l.none) x += "<a:noFill/>";
        else {
            if (l.color.isValid()) x += "<a:solidFill><a:srgbClr val=\"" + l.color.name().mid(1).toUpper().toLatin1() + "\"/></a:solidFill>";
            if (!l.dash.isEmpty()) {
                QByteArray dash;
                for (const QChar c : l.dash)
                    if (c.isLetterOrNumber() && c.unicode() < 128 && dash.size() < 20) dash += char(c.unicode());
                if (!dash.isEmpty()) x += "<a:prstDash val=\"" + dash + "\"/>";
            }
        }
        return x + "</a:ln></c:spPr>";
    }

    void labels(const ChartDataLabels &l, bool pie)
    {
        if (!l.shown() && l.kept.isEmpty()) return;
        w.writeStartElement(QStringLiteral("c:dLbls"));
        for (const QByteArray &label : l.kept) raw(label);
        if (!l.format.isEmpty()) {
            w.writeEmptyElement(QStringLiteral("c:numFmt"));
            w.writeAttribute(QStringLiteral("formatCode"), clean(l.format));
            w.writeAttribute(QStringLiteral("sourceLinked"), QStringLiteral("0"));
        }
        if (hasFont(l.font)) textProps(l.font, false, 0);
        if (!l.position.isEmpty()) val("c:dLblPos", l.position);
        flag("c:showLegendKey", l.legendKey);
        flag("c:showVal", l.value);
        flag("c:showCatName", l.category);
        flag("c:showSerName", l.series);
        flag("c:showPercent", l.percent);
        flag("c:showBubbleSize", l.bubbleSize);
        if (!l.separator.isEmpty()) text("c:separator", l.separator);
        if (pie) {
            flag("c:showLeaderLines", l.leaderLines != 0);
            if (l.leaderLine.set) raw(QByteArray("<c:leaderLines xmlns:c=\"") + kCNs + "\" xmlns:a=\"" + kANs + "\">" + leaderProps(l.leaderLine) + "</c:leaderLines>");
        }
        // (a plot that is not a pie has the leader lines in the extension, after "value from cells")
        // (a look the file gave is in the extension kept, as it wrote it: written once, from there)
        const bool lookKept = l.ext.contains("leaderLines");
        const bool leaders = !pie && (l.leaderLines >= 0 || (l.leaderLine.set && !lookKept));
        if (l.cells || leaders) {
            // "value from cells" and the leader lines go first in the extensions the labels have
            QByteArray inner;
            if (l.cells) inner += "<c15:showDataLabelsRange val=\"1\"/>";
            if (leaders && l.leaderLines >= 0) inner += QByteArray("<c15:showLeaderLines val=\"") + (l.leaderLines ? "1" : "0") + "\"/>";
            if (leaders && l.leaderLine.set && !lookKept) inner += "<c15:leaderLines xmlns:a=\"" + QByteArray(kANs) + "\">" + leaderProps(l.leaderLine) + "</c15:leaderLines>";
            const QByteArray flagExt = QByteArray("<c:ext xmlns:c=\"") + kCNs + "\" uri=\"{CE6537A1-D6FC-4f65-9D91-7224C49458BB}\" xmlns:c15=\"" + kC15Ns + "\">" + inner + "</c:ext>";
            const int open = int(l.ext.indexOf('>'));
            if (l.ext.isEmpty() || open < 0) raw(QByteArray("<c:extLst xmlns:c=\"") + kCNs + "\">" + flagExt + "</c:extLst>");
            else raw(l.ext.left(open + 1) + flagExt + l.ext.mid(open + 1));
        } else {
            raw(l.ext);
        }
        w.writeEndElement();
    }

    // The name of the extension's list of filtered series for a kind of plot (c15:filteredBarSeries, ...); null for a kind that has none.
    static const char *filteredElement(ChartType t)
    {
        switch (t) {
        case ChartType::Bar: return "c15:filteredBarSeries";
        case ChartType::Line: return "c15:filteredLineSeries";
        case ChartType::Area: return "c15:filteredAreaSeries";
        case ChartType::Pie: return "c15:filteredPieSeries";
        case ChartType::Scatter: return "c15:filteredScatterSeries";
        case ChartType::Radar: return "c15:filteredRadarSeries";
        default: return nullptr;
        }
    }

    // The cells a name, categories, or values read: c:f, or for the series a radar's filter leaves out the extension that holds them in its place
    void reference(const QString &ref)
    {
        if (!m_formulaRefs) {
            text("c:f", ref);
            return;
        }
        w.writeStartElement(QStringLiteral("c:extLst"));
        w.writeStartElement(QStringLiteral("c:ext"));
        w.writeAttribute(QStringLiteral("uri"), QStringLiteral("{02D57815-91ED-43cb-92C2-25804820EDAC}"));
        w.writeStartElement(QStringLiteral("c15:formulaRef"));
        text("c15:sqref", ref);
        w.writeEndElement();
        w.writeEndElement();
        w.writeEndElement();
    }

    // A c:dPt written from the model alone.
    void freshPoint(const ChartPlot &plot, int at, const QColor &color, const ChartPointLook &look)
    {
        const bool slice = plot.type == ChartType::Pie || plot.type == ChartType::Doughnut;
        w.writeStartElement(QStringLiteral("c:dPt"));
        val("c:idx", QString::number(at));
        if (plot.type == ChartType::Bar) flag("c:invertIfNegative", false);
        if (look.hasMarker && (plot.type == ChartType::Line || plot.type == ChartType::Radar || (plot.type == ChartType::Scatter && !plot.bubbles))) marker(look.marker, QColor(), false);
        if (!slice && plot.type != ChartType::Radar) flag("c:bubble3D", false);
        if (look.hasExplosion && slice) val("c:explosion", QString::number(int(std::lround(std::clamp(look.explosion, 0.0, 400.0)))));
        shapeProps(color, look.noFill, look.line);
        w.writeEndElement();
    }

    static QDomElement childNamed(const QDomElement &parent, const char *name)
    {
        for (QDomElement e = parent.firstChildElement(); !e.isNull(); e = e.nextSiblingElement())
            if (e.localName() == QLatin1String(name)) return e;
        return QDomElement();
    }

    static void dropChildren(QDomElement parent, std::initializer_list<const char *> names)
    {
        for (const char *name : names)
            while (true) {
                const QDomElement e = childNamed(parent, name);
                if (e.isNull()) break;
                parent.removeChild(e);
            }
    }

    // `fresh` goes in before the first of the children named in `later` (the schema's order), or last.
    static void putBefore(QDomElement parent, const QDomElement &fresh, std::initializer_list<const char *> later)
    {
        for (QDomElement e = parent.firstChildElement(); !e.isNull(); e = e.nextSiblingElement())
            for (const char *name : later)
                if (e.localName() == QLatin1String(name)) {
                    parent.insertBefore(fresh, e);
                    return;
                }
        parent.appendChild(fresh);
    }

    static bool sameMarker(const ChartPointLook &a, const ChartPointLook &b)
    {
        return a.hasMarker == b.hasMarker && (!a.hasMarker || (a.marker.symbol == b.marker.symbol && a.marker.size == b.marker.size && a.marker.fill == b.marker.fill && a.marker.line == b.marker.line &&
                                                              a.marker.noFill == b.marker.noFill && a.marker.noLine == b.marker.noLine));
    }

    // The markup a point the file wrote has after the person's change: the file's own c:dPt with only the children that the model owns and that differ from what was read put in
    // (fill, outline, marker, pull-out); the rest (a gradient kept, effects, flags, extensions, unknown children) stays. Empty when the file's markup does not parse.
    QByteArray patchedPoint(const ChartPlot &plot, int at, const QColor &color, const ChartPointLook &look, const ChartSeries::KeptPoint &k) const
    {
        QDomDocument doc;
        if (!parseXml(k.xml, &doc)) return QByteArray();
        const QDomElement root = doc.documentElement();
        if (root.isNull() || root.localName() != QLatin1String("dPt")) return QByteArray();
        // what the model alone would write, for the pieces to take from
        QDomDocument freshDoc;
        {
            Writer scratch(c);
            scratch.w.writeStartElement(QStringLiteral("c:k"));
            scratch.w.writeNamespace(QString::fromLatin1(kCNs), QStringLiteral("c"));
            scratch.w.writeNamespace(QString::fromLatin1(kANs), QStringLiteral("a"));
            scratch.freshPoint(plot, at, color, look);
            scratch.w.writeEndElement();
            scratch.w.writeEndDocument();
            if (!parseXml(scratch.out, &freshDoc)) return QByteArray();
        }
        const QDomElement fresh = childNamed(freshDoc.documentElement(), "dPt");
        auto take = [&](const QDomElement &from) {
            QDomElement e = doc.importNode(from, true).toElement();
            e.setAttribute(QStringLiteral("xmlns:c"), QString::fromLatin1(kCNs));
            e.setAttribute(QStringLiteral("xmlns:a"), QString::fromLatin1(kANs));
            return e;
        };
        const ChartPointLook &was = k.look;
        QDomElement root2 = root;
        const QDomElement freshShape = childNamed(fresh, "spPr");
        // the marker and the pull-out
        if (!sameMarker(was, look)) {
            const QDomElement m = childNamed(fresh, "marker");
            if (!look.hasMarker || !m.isNull()) dropChildren(root2, {"marker"});
            if (!m.isNull()) putBefore(root2, take(m), {"bubble3D", "explosion", "spPr", "pictureOptions", "extLst"});
        }
        if (was.hasExplosion != look.hasExplosion || (look.hasExplosion && was.explosion != look.explosion)) {
            const QDomElement x = childNamed(fresh, "explosion");
            if (!look.hasExplosion || !x.isNull()) dropChildren(root2, {"explosion"});
            if (!x.isNull()) putBefore(root2, take(x), {"spPr", "pictureOptions", "extLst"});
        }
        // the fill and the outline
        const bool fillChanged = k.color != color || was.noFill != look.noFill;
        const ChartLine &lw = was.line, &ln = look.line;
        const bool lineChanged = lw.set != ln.set || lw.none != ln.none || lw.color != ln.color || lw.width != ln.width || lw.dash != ln.dash;
        if (!fillChanged && !lineChanged) return toBytes(root2);
        QDomElement shape = childNamed(root2, "spPr");
        if (shape.isNull()) {
            if (freshShape.isNull()) return toBytes(root2);
            shape = take(freshShape.cloneNode(false).toElement());
            putBefore(root2, shape, {"pictureOptions", "extLst"});
        }
        if (fillChanged) {
            dropChildren(shape, {"noFill", "solidFill", "gradFill", "blipFill", "pattFill", "grpFill"});
            const QDomElement f = freshShape.firstChildElement();
            if (!f.isNull() && (f.localName() == QLatin1String("solidFill") || f.localName() == QLatin1String("noFill"))) putBefore(shape, take(f), {"ln", "effectLst", "effectDag", "scene3d", "sp3d", "extLst"});
        }
        if (lineChanged) {
            const QDomElement freshLine = childNamed(freshShape, "ln");
            QDomElement line = childNamed(shape, "ln");
            if (!ln.set) {
                if (!line.isNull()) shape.removeChild(line);
            } else if (line.isNull()) {
                if (!freshLine.isNull()) putBefore(shape, take(freshLine), {"effectLst", "effectDag", "scene3d", "sp3d", "extLst"});
            } else {
                if (lw.width != ln.width) {
                    if (ln.width > 0) line.setAttribute(QStringLiteral("w"), QString::number(qint64(std::llround(ln.width * 12700))));
                    else line.removeAttribute(QStringLiteral("w"));
                }
                if (lw.none != ln.none || lw.color != ln.color) {
                    // (a color the person changed replaces the color and keeps what the file says of the line: its transparency, cap, join, and dash)
                    QDomElement alpha;
                    if (const QDomElement old = childNamed(line, "solidFill"); !old.isNull()) alpha = childNamed(old.firstChildElement(), "alpha");
                    dropChildren(line, {"noFill", "solidFill", "gradFill", "pattFill"});
                    const QDomElement f = freshLine.firstChildElement();
                    if (!f.isNull() && (f.localName() == QLatin1String("solidFill") || f.localName() == QLatin1String("noFill"))) {
                        QDomElement put = take(f);
                        if (!ln.none && !alpha.isNull() && put.firstChildElement().localName() == QLatin1String("srgbClr") && childNamed(put.firstChildElement(), "alpha").isNull())
                            put.firstChildElement().appendChild(alpha.cloneNode(true));
                        putBefore(line, put, {"prstDash", "custDash", "round", "bevel", "miter", "headEnd", "tailEnd", "extLst"});
                    }
                }
                if (lw.dash != ln.dash) {
                    dropChildren(line, {"prstDash", "custDash"});
                    if (const QDomElement d = childNamed(freshLine, "prstDash"); !d.isNull()) putBefore(line, take(d), {"round", "bevel", "miter", "headEnd", "tailEnd", "extLst"});
                }
            }
        }
        return toBytes(root2);
    }

    static QByteArray toBytes(const QDomElement &e)
    {
        QString text;
        QTextStream ts(&text);
        e.save(ts, -1);
        ts.flush();
        return text.toUtf8();
    }

    void series(const ChartPlot &plot, const ChartSeries &s, const char *element = "c:ser")
    {
        m_formulaRefs = plot.type == ChartType::Radar && QLatin1String(element) == QLatin1String("c15:ser");
        const bool stroked = plot.type == ChartType::Line || (plot.type == ChartType::Scatter && !plot.bubbles) || (plot.type == ChartType::Radar && !plot.filled);
        const bool scatter = plot.type == ChartType::Scatter;
        const int index = m_serial++;
        w.writeStartElement(QString::fromLatin1(element));
        val("c:idx", QString::number(index));
        val("c:order", QString::number(index));
        // its name
        w.writeStartElement(QStringLiteral("c:tx"));
        if (!s.nameRef.isEmpty()) {
            w.writeStartElement(QStringLiteral("c:strRef"));
            reference(s.nameRef);
            strCache(QStringList{s.name});
            w.writeEndElement();
        } else {
            text("c:v", s.name);
        }
        w.writeEndElement();
        // its look
        if (stroked) {
            ChartLine l = s.outline;
            if (scatter && !plot.lines) {
                l.set = true;
                l.none = true;
            }
            shapeProps(QColor(), false, l, s.color, 2.25, true, &s.kept);
        } else if (plot.bubbles) {
            // (a bubble's fill is its color at three quarters, with no outline unless the series has one)
            QColor fill = s.color;
            if (fill.isValid() && fill.alpha() == 255) fill.setAlpha(191);
            ChartLine l = s.outline;
            if (!l.set) l.set = l.none = true;
            m_threeQuarters = true;
            shapeProps(s.noFill ? QColor() : fill, s.noFill, l, QColor(), 0, false, &s.kept);
            m_threeQuarters = false;
        } else {
            shapeProps(s.noFill ? QColor() : s.color, s.noFill, s.outline, QColor(), 0, false, &s.kept);
        }
        if (stroked) {
            // (a plain radar's series each say the symbol is none: that is what tells it from the one with markers, which both are the style "marker")
            ChartMarker m = s.marker;
            if ((plot.type == ChartType::Radar && !plot.markers) || plot.stock) {
                if (m.symbol == ChartMarker::Auto) m.symbol = ChartMarker::None;   // (a stock chart's series have no mark unless one is said)
            }
            marker(m, s.color, true);
        }
        if (plot.type == ChartType::Pie || plot.type == ChartType::Doughnut) {
            if (s.explosion > 0) val("c:explosion", QString::number(int(std::lround(s.explosion))));
        } else if (plot.type == ChartType::Bar || plot.bubbles) {
            flag("c:invertIfNegative", false);
        }
        QList<int> places = s.pointColors.keys();
        for (auto it = s.keptPoints.cbegin(); it != s.keptPoints.cend(); ++it)
            if (!s.pointColors.contains(it.key())) places << it.key();
        for (auto it = s.pointLooks.cbegin(); it != s.pointLooks.cend(); ++it)
            if (!s.pointColors.contains(it.key()) && !s.keptPoints.contains(it.key())) places << it.key();
        std::sort(places.begin(), places.end());
        for (const int at : std::as_const(places)) {
            const QColor color = s.pointColors.value(at);
            const ChartPointLook look = s.pointLooks.value(at);
            const auto kept = s.keptPoints.constFind(at);
            const bool hasKept = kept != s.keptPoints.cend() && !kept->xml.isEmpty();
            // a point the file said more of than a color is written as the file wrote it while its color and look are the ones that were read
            if (hasKept && kept->color == color && kept->look == look) {
                raw(kept->earlier);
                raw(kept->xml);
                continue;
            }
            if (!s.pointColors.contains(at) && !look.any() && !hasKept) {   // (a point with no look of its own keeps only what the file held besides)
                if (kept != s.keptPoints.cend()) raw(kept->earlier);   // (earlier entries of the same place are still the file's)
                continue;
            }
            if (kept != s.keptPoints.cend()) raw(kept->earlier);
            // one the person changed keeps what the model has no place for: only what changed is put into what the file wrote
            if (hasKept) {
                const QByteArray patched = patchedPoint(plot, at, color, look, *kept);
                if (!patched.isEmpty()) {
                    raw(patched);
                    continue;
                }
            }
            freshPoint(plot, at, color, look);
        }
        for (auto it = s.farPoints.cbegin(); it != s.farPoints.cend(); ++it) raw(it.value());
        labels(s.labels, plot.type == ChartType::Pie || plot.type == ChartType::Doughnut);
        if (plot.type != ChartType::Pie && plot.type != ChartType::Doughnut && plot.type != ChartType::Radar)
            for (const ChartTrendline &t : s.trendlines) trendline(t);
        if (plot.type != ChartType::Pie && plot.type != ChartType::Doughnut && plot.type != ChartType::Radar)
            for (const ChartErrorBars &b : s.errorBars) errorBars(b, scatter);
        if (scatter) {
            numberData("c:xVal", s.xRef, s.xValues, s.categoryFormat);
            numberData("c:yVal", s.valueRef, s.values, s.format);
            if (plot.bubbles) {
                // (a series that has no sizes writes a list of 1s, one for each point, as a bubble chart needs sizes)
                if (!s.sizes.isEmpty() || !s.sizeRef.isEmpty()) numberData("c:bubbleSize", s.sizeRef, s.sizes, QStringLiteral("General"));
                else numberData("c:bubbleSize", QString(), QVector<double>(std::min<qsizetype>(s.values.size(), 100000), 1.0), QStringLiteral("General"));
                flag("c:bubble3D", s.bubble3D);
            }
        } else {
            categoryData("c:cat", s);
            numberData("c:val", s.valueRef, s.values, s.format);
        }
        if (stroked && plot.type != ChartType::Radar) flag("c:smooth", s.smooth);
        if (s.labels.cells && !s.labelCellsRef.isEmpty()) {
            w.writeStartElement(QStringLiteral("c:extLst"));
            w.writeStartElement(QStringLiteral("c:ext"));
            w.writeAttribute(QStringLiteral("uri"), QStringLiteral("{02D57815-91ED-43cb-92C2-25804820EDAC}"));
            w.writeNamespace(QString::fromLatin1(kC15Ns), QStringLiteral("c15"));
            w.writeStartElement(QStringLiteral("c15:datalabelsRange"));
            text("c15:f", s.labelCellsRef);
            w.writeStartElement(QStringLiteral("c15:dlblRangeCache"));
            val("c:ptCount", QString::number(s.labelCellsText.size()));
            for (int i = 0; i < s.labelCellsText.size(); ++i) {
                if (s.labelCellsText[i].isEmpty()) continue;
                w.writeStartElement(QStringLiteral("c:pt"));
                w.writeAttribute(QStringLiteral("idx"), QString::number(i));
                text("c:v", s.labelCellsText[i]);
                w.writeEndElement();
            }
            w.writeEndElement();
            w.writeEndElement();
            w.writeEndElement();
            w.writeEndElement();
        }
        w.writeEndElement();
    }

    void errorBars(const ChartErrorBars &b, bool scatter)
    {
        w.writeStartElement(QStringLiteral("c:errBars"));
        if (scatter) val("c:errDir", b.direction == QLatin1String("x") ? QStringLiteral("x") : QStringLiteral("y"));
        val("c:errBarType", b.barType);
        val("c:errValType", b.valueType);
        flag("c:noEndCap", b.noEndCap);
        if (b.valueType == QLatin1String("cust")) {
            if (b.barType != QLatin1String("minus")) numberData("c:plus", b.plusRef, b.plus, QStringLiteral("General"));
            if (b.barType != QLatin1String("plus")) numberData("c:minus", b.minusRef, b.minus, QStringLiteral("General"));
        } else if (b.valueType != QLatin1String("stdErr")) {
            val("c:val", number(b.value));
        }
        shapeProps(QColor(), false, b.line);
        w.writeEndElement();
    }

    void trendline(const ChartTrendline &t)
    {
        w.writeStartElement(QStringLiteral("c:trendline"));
        if (!t.name.isEmpty()) text("c:name", t.name);
        shapeProps(QColor(), false, t.line, QColor(), 0, true);
        val("c:trendlineType", t.type);
        if (t.type == QLatin1String("poly")) val("c:order", QString::number(std::clamp(t.order, 2, 6)));
        if (t.type == QLatin1String("movingAvg")) val("c:period", QString::number(std::clamp(t.period, 2, 255)));
        if (t.forward > 0) val("c:forward", number(t.forward));
        if (t.backward > 0) val("c:backward", number(t.backward));
        if (t.hasIntercept) val("c:intercept", number(t.intercept));
        flag("c:dispRSqr", t.dispRSqr);
        flag("c:dispEq", t.dispEq);
        raw(t.label);
        w.writeEndElement();
    }

    static const char *groupingName(const ChartPlot &p)
    {
        switch (p.grouping) {
        case ChartGrouping::Clustered: return "clustered";
        case ChartGrouping::Stacked: return "stacked";
        case ChartGrouping::PercentStacked: return "percentStacked";
        case ChartGrouping::Standard: return "standard";
        }
        return "standard";
    }

    void plot(const ChartPlot &p)
    {
        const char *element = "c:barChart";
        switch (p.type) {
        case ChartType::Bar: element = "c:barChart"; break;
        case ChartType::Line: element = p.stock ? "c:stockChart" : "c:lineChart"; break;
        case ChartType::Pie: element = "c:pieChart"; break;
        case ChartType::Doughnut: element = "c:doughnutChart"; break;
        case ChartType::Area: element = "c:areaChart"; break;
        case ChartType::Scatter: element = p.bubbles ? "c:bubbleChart" : "c:scatterChart"; break;
        case ChartType::Radar: element = "c:radarChart"; break;
        case ChartType::Other: element = "c:barChart"; break;
        }
        w.writeStartElement(QString::fromLatin1(element));
        switch (p.type) {
        case ChartType::Bar:
        case ChartType::Other:
            val("c:barDir", QString::fromLatin1(p.horizontal ? "bar" : "col"));
            val("c:grouping", QString::fromLatin1(p.grouping == ChartGrouping::Standard ? "clustered" : groupingName(p)));
            flag("c:varyColors", p.varyColors);
            break;
        case ChartType::Line:
        case ChartType::Area:
            if (p.stock) break;   // (a stock chart has neither)
            val("c:grouping", QString::fromLatin1(p.grouping == ChartGrouping::Clustered ? "standard" : groupingName(p)));
            flag("c:varyColors", p.varyColors);
            break;
        case ChartType::Scatter:
            if (!p.bubbles) {
                // (a markers-only plot and a straight-line one are the style "lineMarker": the first's series say their lines are none; a smooth one is "smoothMarker", with or without markers)
                bool smooth = p.lines && !p.series.isEmpty();
                for (const ChartSeries &s : p.series) smooth = smooth && s.smooth;
                val("c:scatterStyle", QString::fromLatin1(smooth ? "smoothMarker" : "lineMarker"));
            }
            flag("c:varyColors", p.varyColors);
            break;
        case ChartType::Radar:
            val("c:radarStyle", QString::fromLatin1(p.filled ? "filled" : "marker"));   // (the plain radar is the style "marker" too: its series each say the symbol is none)
            flag("c:varyColors", p.varyColors);
            break;
        case ChartType::Pie:
        case ChartType::Doughnut: flag("c:varyColors", true); break;
        }
        // a series a filter leaves out is written in the plot's extension (after the axes ids), where it keeps its place by its index
        const char *filteredName = filteredElement(p.type);
        QVector<int> hidden;
        for (int i = 0; i < p.series.size(); ++i) {
            if (p.stock && p.series[i].filtered) continue;   // (a stock chart's hidden series is not written: no extension for it is known to be read back, and the part is kept as it is unless it was edited)
            if (filteredName && p.series[i].filtered) {
                hidden << m_serial++;   // (the index it is written with, below)
                continue;
            }
            series(p, p.series[i]);
        }
        if (p.bubbles) {
            // (the plot's own labels, none of them on)
            w.writeStartElement(QStringLiteral("c:dLbls"));
            for (const char *name : {"c:showLegendKey", "c:showVal", "c:showCatName", "c:showSerName", "c:showPercent", "c:showBubbleSize"}) flag(name, false);
            w.writeEndElement();
        }
        // lines and bars between the series
        if ((p.type == ChartType::Line || p.type == ChartType::Area) && p.dropLines) {
            w.writeStartElement(QStringLiteral("c:dropLines"));
            shapeProps(QColor(), false, p.dropLine);
            w.writeEndElement();
        }
        if (p.type == ChartType::Line && p.hiLowLines) {
            w.writeStartElement(QStringLiteral("c:hiLowLines"));
            shapeProps(QColor(), false, p.hiLowLine);
            w.writeEndElement();
        }
        if (p.type == ChartType::Line && p.upDownBars) {
            w.writeStartElement(QStringLiteral("c:upDownBars"));
            val("c:gapWidth", QString::number(p.upDownGap));
            w.writeStartElement(QStringLiteral("c:upBars"));
            shapeProps(p.upBarFill, false, p.upBarLine);
            w.writeEndElement();
            w.writeStartElement(QStringLiteral("c:downBars"));
            shapeProps(p.downBarFill, false, p.downBarLine);
            w.writeEndElement();
            w.writeEndElement();
        }
        switch (p.type) {
        case ChartType::Bar:
        case ChartType::Other:
            val("c:gapWidth", QString::number(p.gapWidth));
            if (p.overlap != 0) val("c:overlap", QString::number(p.overlap));
            break;
        case ChartType::Line:
            if (!p.stock) flag("c:marker", p.markers);
            break;
        case ChartType::Pie: val("c:firstSliceAng", QString::number(p.firstSliceAngle)); break;
        case ChartType::Doughnut:
            val("c:firstSliceAng", QString::number(p.firstSliceAngle));
            val("c:holeSize", QString::number(p.holeSize));
            break;
        case ChartType::Scatter:
            if (p.bubbles) {
                // (as the programs that make these charts write them: a plot-level 3-D flag only when the chart had one, and the size as width only when it is, as the default is the area)
                if (p.bubble3D) flag("c:bubble3D", true);
                val("c:bubbleScale", QString::number(p.bubbleScale));
                flag("c:showNegBubbles", p.showNegBubbles);
                if (p.sizeAsWidth) val("c:sizeRepresents", QStringLiteral("w"));
            }
            break;
        default: break;
        }
        if (p.type != ChartType::Pie && p.type != ChartType::Doughnut) {
            val("c:axId", QString::number(p.axisIds[0]));
            val("c:axId", QString::number(p.axisIds[1]));
        }
        if (!hidden.isEmpty()) {
            w.writeStartElement(QStringLiteral("c:extLst"));
            w.writeStartElement(QStringLiteral("c:ext"));
            w.writeAttribute(QStringLiteral("uri"), QStringLiteral("{02D57815-91ED-43cb-92C2-25804820EDAC}"));
            w.writeNamespace(QString::fromLatin1(kC15Ns), QStringLiteral("c15"));
            w.writeStartElement(QString::fromLatin1(filteredName));
            int at = 0;
            for (const ChartSeries &s : p.series) {
                if (!s.filtered) continue;
                const int saved = m_serial;
                m_serial = hidden[at++];
                series(p, s, "c15:ser");
                m_serial = saved;
            }
            w.writeEndElement();
            w.writeEndElement();
            w.writeEndElement();
        }
        w.writeEndElement();
    }

    // A category axis that is left to choose its own kind, with days for the categories of its plots, is written as a date axis (what a person's chart of dates is, and what a reader of the file would make of it).
    bool datesAlong(const ChartAxis &a, QString *format = nullptr) const
    {
        if (a.kind != ChartAxis::Category || !a.autoKind || a.fromFile) return false;
        bool any = false;
        for (const ChartPlot &p : c.plots) {
            if (p.axisIds[0] != a.id || p.type == ChartType::Scatter || p.series.isEmpty()) continue;
            for (const ChartSeries &s : p.series) {
                if (!s.categoryRefNumeric || s.categoryNumbers.isEmpty() || !isDayFormat(s.categoryFormat)) return false;
                if (!any && format) *format = s.categoryFormat;
                any = true;
            }
        }
        return any;
    }

    void axis(const ChartAxis &a)
    {
        const bool value = a.kind == ChartAxis::Value;
        QString dayFormat;
        const bool date = a.kind == ChartAxis::Date || datesAlong(a, &dayFormat);
        w.writeStartElement(QString::fromLatin1(value ? "c:valAx" : date ? "c:dateAx" : "c:catAx"));
        val("c:axId", QString::number(a.id));
        w.writeStartElement(QStringLiteral("c:scaling"));
        if (a.logBase >= 2 && a.logBase <= 1000) val("c:logBase", number(a.logBase));
        val("c:orientation", QString::fromLatin1(a.reversed ? "maxMin" : "minMax"));
        if (!a.autoMax) val("c:max", number(a.max));
        if (!a.autoMin) val("c:min", number(a.min));
        w.writeEndElement();
        flag("c:delete", a.deleted);
        val("c:axPos", a.position);
        if (a.majorGridlines) {
            w.writeStartElement(QStringLiteral("c:majorGridlines"));
            shapeProps(QColor(), false, a.gridline);
            w.writeEndElement();
        }
        if (a.minorGridlines) w.writeEmptyElement(QStringLiteral("c:minorGridlines"));
        if (a.title.present) title(a.title, true);
        w.writeEmptyElement(QStringLiteral("c:numFmt"));
        w.writeAttribute(QStringLiteral("formatCode"), clean(!dayFormat.isEmpty() && a.formatLinked && (a.format.isEmpty() || a.format == QLatin1String("General")) ? dayFormat : a.format.isEmpty() ? QStringLiteral("General") : a.format));
        w.writeAttribute(QStringLiteral("sourceLinked"), a.formatLinked ? QStringLiteral("1") : QStringLiteral("0"));
        val("c:majorTickMark", a.majorTick);
        val("c:minorTickMark", a.minorTick);
        val("c:tickLblPos", a.labelPosition);
        shapeProps(QColor(), false, a.line, QColor(), 0, false, &a.lineKept);
        if (hasFont(a.font) || a.hasRotation) textProps(a.font, a.hasRotation, a.labelRotation);
        val("c:crossAx", QString::number(a.crossId));
        if (a.hasCrossesAt) val("c:crossesAt", number(a.crossesAt));
        else val("c:crosses", a.crosses);
        if (value) {
            val("c:crossBetween", QString::fromLatin1(a.between ? "between" : "midCat"));
            if (a.majorUnit > 0) val("c:majorUnit", number(a.majorUnit));
            if (a.minorUnit > 0) val("c:minorUnit", number(a.minorUnit));
            if (a.dispUnitFactor() != 1) {
                w.writeStartElement(QStringLiteral("c:dispUnits"));
                if (a.dispUnit == QLatin1String("custom")) val("c:custUnit", number(a.dispUnitCustom));
                else val("c:builtInUnit", a.dispUnit);
                if (a.dispUnitShowLabel) {
                    if (a.dispUnitsLabel.isEmpty()) w.writeEmptyElement(QStringLiteral("c:dispUnitsLbl"));
                    else raw(a.dispUnitsLabel);
                }
                w.writeEndElement();
            }
        } else {
            flag("c:auto", a.autoKind);
            if (!date) val("c:lblAlgn", QStringLiteral("ctr"));
            val("c:lblOffset", QStringLiteral("100"));
            if (date) {
                if (!a.baseTimeUnit.isEmpty() || a.kind != ChartAxis::Date) val("c:baseTimeUnit", a.baseTimeUnit.isEmpty() ? QStringLiteral("days") : a.baseTimeUnit);
                if (a.majorUnit > 0) val("c:majorUnit", number(a.majorUnit));
                if (!a.majorTimeUnit.isEmpty()) val("c:majorTimeUnit", a.majorTimeUnit);
                if (a.minorUnit > 0) val("c:minorUnit", number(a.minorUnit));
                if (!a.minorTimeUnit.isEmpty()) val("c:minorTimeUnit", a.minorTimeUnit);
            } else {
                if (a.labelSkip > 0) val("c:tickLblSkip", QString::number(a.labelSkip));
                if (a.tickMarkSkip > 0) val("c:tickMarkSkip", QString::number(a.tickMarkSkip));
                flag("c:noMultiLvlLbl", false);
            }
        }
        w.writeEndElement();
    }

    void legend(const ChartLegend &l)
    {
        w.writeStartElement(QStringLiteral("c:legend"));
        val("c:legendPos", l.position);
        for (const QByteArray &entry : l.entries) raw(entry);
        if (l.manual) manualPlace(l.edge, l.x, l.y, l.w, l.h);
        flag("c:overlay", l.overlay);
        shapeProps(l.fill, false, l.border, QColor(), 0, false, &l.kept);
        if (hasFont(l.font)) textProps(l.font, false, 0);
        w.writeEndElement();
    }

    void chart()
    {
        w.writeStartElement(QStringLiteral("c:chart"));
        if (c.title.present) title(c.title, false);
        flag("c:autoTitleDeleted", !c.title.present);
        raw(c.pivotFmts);
        w.writeStartElement(QStringLiteral("c:plotArea"));
        if (c.plotManual) manualPlace(true, c.plotX, c.plotY, c.plotW, c.plotH, c.plotInner ? "inner" : "outer");
        else w.writeEmptyElement(QStringLiteral("c:layout"));
        for (const ChartPlot &p : c.plots) plot(p);
        for (const ChartAxis &a : c.axes) axis(a);
        if (c.dataTable.present && chartAllowsDataTable(c)) {
            const ChartDataTable &t = c.dataTable;
            w.writeStartElement(QStringLiteral("c:dTable"));
            flag("c:showHorzBorder", t.horzBorder);
            flag("c:showVertBorder", t.vertBorder);
            flag("c:showOutline", t.outline);
            flag("c:showKeys", t.keys);
            shapeProps(t.fill, t.noFill, t.line, QColor(), 0, false, &t.kept);
            if (hasFont(t.font)) textProps(t.font, false, 0);
            w.writeEndElement();
        }
        shapeProps(c.plotFill, c.plotNone && !c.plotFill.isValid(), c.plotBorder, QColor(), 0, false, &c.plotKept);
        w.writeEndElement();
        if (c.legend.shown) legend(c.legend);
        flag("c:plotVisOnly", c.plotVisibleOnly);
        val("c:dispBlanksAs", c.blanksAs);
        flag("c:showDLblsOverMax", false);
        w.writeEndElement();
    }
};

} // namespace

QByteArray writeChartPart(const Chart &chart, bool drawnLooks)
{
    if (!drawnLooks) return Writer(chart).run();
    const Chart drawn = chartWithDrawnLooks(chart);
    return Writer(drawn).run();
}

Chart blankChart(const Theme &theme)
{
    static const QByteArray skeleton =
        "<c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart><c:plotArea><c:layout/></c:plotArea></c:chart></c:chartSpace>";
    Chart chart;
    readChart(skeleton, theme, ColorMap(), &chart);
    chart.title = ChartTitle();
    chart.style = 2;
    return chart;
}

namespace {

// Elements that say how a color is made: the model keeps the color that comes of them (and writes it plainly), so they are not lost.
const QSet<QString> &colorElements()
{
    static const QSet<QString> s = {"schemeClr", "sysClr", "prstClr", "scrgbClr", "hslClr", "lumMod", "lumOff", "alpha", "alphaMod", "alphaOff", "tint", "shade", "satMod", "satOff", "hueMod", "hue", "hueOff",
                                    "sat", "lum", "red", "green", "blue", "comp", "inv", "gray", "gamma", "invGamma"};
    return s;
}

// Elements and attributes that are only how a program that wrote the part set it up (fonts for scripts the chart's text is not in, the fit of text in its box, the joins of lines, a line's
// compound kind and alignment, proofing marks): nothing a person sees of a chart is in them.
bool isHarmlessElement(const QString &name)
{
    static const QSet<QString> s = {"ea", "cs", "sym", "normAutofit", "spAutoFit", "noAutofit", "miter", "round", "bevel", "printSettings", "headerFooter", "pageMargins", "pageSetup"};
    return s.contains(name) || colorElements().contains(name);
}
bool isHarmlessAttribute(const QString &name)
{
    // (the legacy index of a color that is given by its value; the format of a cached point, which the cells give again)
    static const QSet<QString> s = {"cmpd", "algn", "kern", "spc", "lang", "dirty", "altLang", "noProof", "smtClean", "err", "rtl", "anchor", "anchorCtr", "spcFirstLastPara", "vertOverflow", "horzOverflow",
                                    "wrap", "lIns", "tIns", "rIns", "bIns", "numCol", "spcCol", "upright", "forceAA", "compatLnSpc", "fromWordArt", "rotWithShape", "Ignorable", "id", "pos", "pitchFamily",
                                    "charset", "panose", "uri", "legacySpreadsheetColorIndex"};
    return s.contains(name);
}

// The names of the elements of a part, each with the names of the attributes it has anywhere (those of namespace declarations left out), looking into extension lists and the markup that
// offers a part another form only for what is plainly harmless there.
struct Shape {
    QHash<QString, QSet<QString>> elements;
    QString problem;
};

// An attribute with the value it has when it is not there (no strike through the text, no underline, no raising or lowering, no capitals, horizontal text): saying so adds nothing.
bool isUsualValue(const QString &name, const QString &value)
{
    return (name == QLatin1String("strike") && value == QLatin1String("noStrike")) || (name == QLatin1String("u") && value == QLatin1String("none")) || (name == QLatin1String("baseline") && value == QLatin1String("0")) ||
           (name == QLatin1String("cap") && (value == QLatin1String("none") || value == QLatin1String("flat"))) || (name == QLatin1String("vert") && value == QLatin1String("horz")) ||
           (name == QLatin1String("rot") && value == QLatin1String("-60000000"));   // (a flat end of a line; the turn that stands for "as the chart sees fit": the model keeps neither)
}

// An element with nothing in it that says nothing: an effect list with no effect (not a shadow the style would give, but there is none drawn of it), and the end of a paragraph with no properties.
bool isEmptyNothing(const QDomElement &e)
{
    const QString name = e.localName();
    return (name == QLatin1String("effectLst") || name == QLatin1String("endParaRPr")) && !e.hasChildNodes() && e.attributes().isEmpty();
}

// An element that is a flag, and false.
bool isOff(const QDomElement &e)
{
    const QString v = e.attribute(QStringLiteral("val"), QStringLiteral("1"));
    return v == QLatin1String("0") || v == QLatin1String("false");
}

// A set of data labels that draws none: all its flags off or the whole set deleted, and no label of its own (which may show one).
bool showsNothing(const QDomElement &labels)
{
    bool shown = false;
    for (QDomElement c = labels.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
        const QString n = c.localName();
        if (n == QLatin1String("dLbl")) return false;
        if (n == QLatin1String("delete") && !isOff(c)) return true;
        if (n.startsWith(QLatin1String("show")) && !isOff(c)) shown = true;
    }
    return !shown;
}

void collect(const QDomElement &e, Shape *out, int depth, QStringList &path)
{
    if (depth > 64) {
        out->problem = QStringLiteral("too deep");
        return;
    }
    const QString name = e.localName();
    if (name == QLatin1String("printSettings")) return;   // (how it is printed: not kept, not a chart's look)
    if (isEmptyNothing(e)) return;   // (kept where the model holds it, else left out when the part is written: no look is in it)
    if (name == QLatin1String("extLst") && (path.contains(QStringLiteral("dLbl")) || path.contains(QStringLiteral("dLbls")))) return;   // (a label of a point is kept as the file wrote it, extensions and all)
    if (name == QLatin1String("extLst")) {
        // extensions: only those that hold nothing but an identifier of the chart or of a series, or the series a filter leaves out (which are looked through like the others)
        for (QDomElement ext = e.firstChildElement(); !ext.isNull(); ext = ext.nextSiblingElement())
            for (QDomElement c = ext.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
                if (c.namespaceURI() == QLatin1String(kC15Ns) && c.localName() == QLatin1String("datalabelsRange")) continue;
                if (c.namespaceURI() == QLatin1String(kC15Ns) && c.localName() == QLatin1String("formulaRef")) continue;   // (where a hidden series reads its cells: the model holds it)   // (what "value from cells" reads: the model holds it)
                if (c.namespaceURI() == QLatin1String(kC15Ns) && c.localName().startsWith(QLatin1String("filtered")) && c.localName().endsWith(QLatin1String("Series")) && depth < 60) {
                    path.append(QStringLiteral("extLst"));
                    for (QDomElement ser = c.firstChildElement(); !ser.isNull(); ser = ser.nextSiblingElement())
                        for (QDomElement part = ser.firstChildElement(); !part.isNull(); part = part.nextSiblingElement()) collect(part, out, depth + 2, path);
                    path.removeLast();
                    continue;
                }
                // (a pivot chart's extensions: the field buttons are in the model, the rest is kept as the file wrote it; chartLosses checks that each one is written back)
                if (!path.isEmpty() && path.last() == QLatin1String("pivotSource")) continue;
                // (leader lines turned off draw nothing)
                if (c.localName() == QLatin1String("showLeaderLines") && isOff(c)) continue;
                if (c.localName() != QLatin1String("uniqueId")) out->problem = QStringLiteral("extLst (%1)").arg(c.localName());
            }
        return;
    }
    if (name == QLatin1String("bubble3D") && isOff(e)) return;
    if (name == QLatin1String("prstDash") && e.attribute(QStringLiteral("val")) == QLatin1String("solid")) return;   // (a solid line: the usual)
    if (name == QLatin1String("showLeaderLines") && isOff(e)) return;
    // no fill where the model has nothing to say it of (titles, labels, the legend's and the plot area's own fill, which are none when not said)
    if (name == QLatin1String("noFill")) {
        const bool inText = path.contains(QStringLiteral("title")) || path.contains(QStringLiteral("dLbls")) || path.contains(QStringLiteral("dLbl"));
        const QString parent = path.value(path.size() - 1), grand = path.value(path.size() - 2);
        if (inText || (parent == QLatin1String("spPr") && (grand == QLatin1String("plotArea") || grand == QLatin1String("legend")))) return;
    }   // (the usual: written by programs for every series, and it draws nothing)
    if (name == QLatin1String("dLbls") && showsNothing(e)) return;   // (labels that are all turned off, or deleted: a chart without labels has none to write)
    if (name == QLatin1String("AlternateContent")) {
        // the markup that gives the chart's style in a form newer programs read and, as a fallback, in the plain one: the plain one is the model's (the writer writes it); any other offer is not
        for (QDomElement choice = e.firstChildElement(); !choice.isNull(); choice = choice.nextSiblingElement()) {
            if (choice.localName() == QLatin1String("Choice")) {
                for (QDomElement c = choice.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
                    if (c.localName() != QLatin1String("style")) out->problem = QStringLiteral("AlternateContent (%1)").arg(c.localName());
            } else if (choice.localName() == QLatin1String("Fallback")) {
                for (QDomElement c = choice.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) collect(c, out, depth + 1, path);
            } else {
                out->problem = QStringLiteral("AlternateContent (%1)").arg(choice.localName());
            }
        }
        return;
    }
    QSet<QString> &attrs = out->elements[name];
    const QDomNamedNodeMap map = e.attributes();
    for (int i = 0; i < map.size(); ++i) {
        const QDomAttr a = map.item(i).toAttr();
        if (a.name().startsWith(QLatin1String("xmlns")) || a.prefix() == QLatin1String("xmlns") || a.prefix() == QLatin1String("mc")) continue;
        if (isUsualValue(a.localName(), a.value())) continue;
        attrs.insert(a.localName().isEmpty() ? a.name() : a.localName());
    }
    path.append(name);
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) collect(c, out, depth + 1, path);
    path.removeLast();
}

QStringList refsOf(const Chart &c)
{
    QStringList out;
    out << c.title.ref;
    for (const ChartAxis &a : c.axes) out << a.title.ref;
    for (const ChartPlot &p : c.plots)
        for (const ChartSeries &s : p.series) out << s.nameRef << s.categoryRef << s.valueRef << s.xRef << s.sizeRef << s.labelCellsRef;
    return out;
}

} // namespace

QStringList chartLosses(const QByteArray &chartPartXml, bool firstOnly)
{
    QStringList lost;
    auto no = [&](const QString &text) {
        lost << text;
        return firstOnly;   // (true: stop at the first)
    };
    if (chartPartXml.size() > 512 * 1024) {
        no(QStringLiteral("a part too large to be looked through"));
        return lost;
    }
    QDomDocument doc;
    QString problem;
    if (!parseXml(chartPartXml, &doc, &problem)) {
        no(problem);
        return lost;
    }
    const Theme theme = defaultTheme();
    Chart a;
    if (!readChart(chartPartXml, theme, ColorMap(), &a, &problem)) {
        no(problem);
        return lost;
    }
    // (a stock chart's hidden series have no extension that is known to be read back: the part is kept)
    for (const ChartPlot &p : a.plots)
        if (p.stock)
            for (const ChartSeries &s : p.series)
                if (s.filtered && no(QStringLiteral("a hidden series of a stock chart"))) return lost;
    // (a radar beside another radar, on a second pair of axes, is drawn on the first scale: the part is kept)
    {
        int radars = 0;
        for (const ChartPlot &p : a.plots) radars += p.type == ChartType::Radar;
        if (radars > 1 && no(QStringLiteral("a radar on a second pair of axes"))) return lost;
    }
    // what is written of what was read, read again
    const QByteArray written = writeChartPart(a);
    QDomDocument out;
    if (!parseXml(written, &out, &problem)) {
        no(problem);
        return lost;
    }
    Chart b;
    if (!readChart(written, theme, ColorMap(), &b, &problem)) {
        no(problem);
        return lost;
    }
    // every element of the part, and every attribute an element has, is in what is written (but what only says how a program set the part up)
    Shape was, now;
    QStringList path;
    collect(doc.documentElement(), &was, 0, path);
    collect(out.documentElement(), &now, 0, path);
    if (!was.problem.isEmpty() && no(was.problem)) return lost;
    QStringList names = was.elements.keys();
    names.sort();   // (the first thing missing, in the same order every time)
    for (const QString &name : std::as_const(names)) {
        if (isHarmlessElement(name)) continue;
        if (!now.elements.contains(name)) {
            if (no(name)) return lost;
            continue;
        }
        QStringList attrs = was.elements.value(name).values();
        attrs.sort();
        for (const QString &attr : std::as_const(attrs))
            if (!isHarmlessAttribute(attr) && !(name == QLatin1String("pt") && attr == QLatin1String("formatCode")) && !now.elements.value(name).contains(attr) && no(name + QLatin1Char('@') + attr)) return lost;
    }
    // the extensions of c:pivotSource are each written back, with what is in them
    {
        auto extensions = [](QDomDocument &d) {
            QStringList out;
            const QDomNodeList sources = d.elementsByTagNameNS(QString::fromLatin1(kCNs), QStringLiteral("pivotSource"));
            for (int i = 0; i < sources.size(); ++i)
                for (QDomElement l = sources.at(i).firstChildElement(); !l.isNull(); l = l.nextSiblingElement())
                    if (l.localName() == QLatin1String("extLst"))
                        for (QDomElement x = l.firstChildElement(); !x.isNull(); x = x.nextSiblingElement()) {
                            QStringList inner;
                            std::function<void(const QDomElement &)> walk = [&](const QDomElement &e) {
                                inner << e.namespaceURI() + QLatin1Char('|') + e.localName();
                                for (QDomElement k = e.firstChildElement(); !k.isNull(); k = k.nextSiblingElement()) walk(k);
                            };
                            walk(x);
                            out << inner.join(QLatin1Char(','));
                        }
            return out;
        };
        QStringList before = extensions(doc), after = extensions(out);
        before.sort();
        after.sort();
        if (before != after && no(QStringLiteral("pivotSource extensions"))) return lost;
    }
    // a value that is only written as the usual one
    const QDomNodeList over = doc.elementsByTagNameNS(QString::fromLatin1(kCNs), QStringLiteral("showDLblsOverMax"));
    for (int i = 0; i < over.size(); ++i) {
        const QString v = over.at(i).toElement().attribute(QStringLiteral("val"), QStringLiteral("1"));
        if (v != QLatin1String("0") && v != QLatin1String("false") && no(QStringLiteral("showDLblsOverMax"))) return lost;
    }
    // and what is read of it is what was read of the part: the same references, the same picture
    if (refsOf(a) != refsOf(b) && no(QStringLiteral("what the series read"))) return lost;
    if (chartSvg(a, QSizeF(480, 288)) != chartSvg(b, QSizeF(480, 288))) no(QStringLiteral("how the chart is drawn"));
    return lost;
}

bool chartIsFullyModeled(const QByteArray &chartPartXml, QString *why)
{
    const QStringList lost = chartLosses(chartPartXml, true);
    if (lost.isEmpty()) return true;
    if (why) *why = lost.first();
    return false;
}

} // namespace jp::office
