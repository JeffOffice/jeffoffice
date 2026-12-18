#include "core/layoutops.h"

#include "core/sectionrecord.h"
#include "wml/wml.h"

#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace jp::write {

using office::wml::ColumnDef;
using office::wml::RawChild;
using office::wml::SectionProps;

namespace {

// Takes the section's kept element of this name out (it is what the new one replaces).
void dropExtra(SectionProps *props, const char *name)
{
    const QRegularExpression head(QStringLiteral("^<(?:[\\w.-]+:)?%1\\b").arg(QLatin1String(name)));
    for (qsizetype i = props->extra.size() - 1; i >= 0; --i)
        if (head.match(QString::fromUtf8(props->extra[i].xml.left(64))).hasMatch()) props->extra.removeAt(i);
}

// The attributes of a kept element of this name, by local name (empty where there is none).
QHash<QString, QString> extraAttributes(const SectionProps &props, const char *name, QString *xml = nullptr)
{
    const QRegularExpression head(QStringLiteral("^<(?:[\\w.-]+:)?%1\\b([^>]*)>").arg(QLatin1String(name)));
    static const QRegularExpression attribute(QStringLiteral("\\s(?!xmlns)(?:[\\w.-]+:)?([\\w.-]+)\\s*=\\s*\"([^\"]*)\""));
    for (const RawChild &c : props.extra) {
        const QString text = QString::fromUtf8(c.xml);
        const QRegularExpressionMatch m = head.match(text.left(2000));
        if (!m.hasMatch()) continue;
        if (xml) *xml = text;
        QHash<QString, QString> at;
        auto it = attribute.globalMatch(QLatin1Char(' ') + m.captured(1));
        while (it.hasNext()) {
            const QRegularExpressionMatch a = it.next();
            at.insert(a.captured(1), a.captured(2));
        }
        return at;
    }
    return {};
}

int twips(double points) { return int(std::lround(points * 20)); }

} // namespace

ColumnSetup columnSetupOf(const SectionProps &p)
{
    ColumnSetup s;
    s.count = std::clamp(p.cols, 1, kMostColumnsSet);
    s.space = p.colSpace / 20.0;
    s.line = p.colSep;
    if (!p.colEqual && int(p.colDefs.size()) == p.cols && p.cols > 1) {
        s.equal = false;
        for (const ColumnDef &c : p.colDefs) {
            s.widths << c.width / 20.0;
            s.spaces << c.space / 20.0;
        }
    }
    return s;
}

ColumnSetup normalized(ColumnSetup s)
{
    s.count = std::clamp(s.count, 1, kMostColumnsSet);
    s.space = std::isfinite(s.space) ? std::clamp(s.space, 0.0, 1584.0) : 36.0;
    if (s.equal || s.count == 1 || int(s.widths.size()) != s.count) {
        s.equal = true;
        s.widths.clear();
        s.spaces.clear();
    } else {
        s.spaces.resize(s.count);
        for (double &w : s.widths) w = std::isfinite(w) ? std::clamp(w, 1.0, 1584.0) : 36.0;
        for (double &w : s.spaces) w = std::isfinite(w) ? std::clamp(w, 0.0, 1584.0) : 0.0;
    }
    return s;
}

void setColumnSetup(SectionProps *p, const ColumnSetup &in)
{
    const ColumnSetup s = normalized(in);
    p->cols = s.count;
    p->colSpace = twips(s.space);
    p->colSep = s.line && s.count > 1;
    p->colDefs.clear();
    p->colEqual = true;
    if (!s.equal) {
        p->colEqual = false;
        for (int i = 0; i < s.count; ++i) p->colDefs.push_back({std::max(1, twips(s.widths[i])), i + 1 < s.count ? twips(s.spaces[i]) : 0});
    }
    p->hasCols = true;
}

LineNumberSetup lineNumbersOf(const SectionProps &p)
{
    LineNumberSetup s;
    QString xml;
    const QHash<QString, QString> at = extraAttributes(p, "lnNumType", &xml);
    if (xml.isEmpty()) return s;
    s.countBy = std::clamp(at.value(QStringLiteral("countBy"), QStringLiteral("1")).toInt(), 1, 1000);
    s.start = std::clamp(at.value(QStringLiteral("start")).toInt(), 0, 32767) + 1;
    s.distance = std::clamp(at.value(QStringLiteral("distance")).toDouble() / 20.0, 0.0, 144.0);
    const QString restart = at.value(QStringLiteral("restart"));
    s.restart = restart == QLatin1String("newSection") ? LineNumberSetup::Restart::EachSection : restart == QLatin1String("continuous") ? LineNumberSetup::Restart::Continuous : LineNumberSetup::Restart::EachPage;
    return s;
}

void setLineNumbers(SectionProps *p, const LineNumberSetup &s)
{
    dropExtra(p, "lnNumType");
    if (s.countBy <= 0) return;
    QByteArray e = "<w:lnNumType w:countBy=\"" + QByteArray::number(std::clamp(s.countBy, 1, 1000)) + "\"";
    if (s.start != 1) e += " w:start=\"" + QByteArray::number(std::clamp(s.start, 1, 32768) - 1) + "\"";
    if (s.distance > 0) e += " w:distance=\"" + QByteArray::number(twips(std::clamp(s.distance, 0.0, 144.0))) + "\"";
    e += s.restart == LineNumberSetup::Restart::EachSection ? " w:restart=\"newSection\"" : s.restart == LineNumberSetup::Restart::Continuous ? " w:restart=\"continuous\"" : " w:restart=\"newPage\"";
    e += "/>";
    p->extra.push_back({office::wml::sectionChildRank("lnNumType"), e});
    std::stable_sort(p->extra.begin(), p->extra.end(), [](const RawChild &a, const RawChild &b) { return a.rank < b.rank; });
}

PageBorderSetup pageBordersOf(const SectionProps &p)
{
    PageBorderSetup s;
    QString xml;
    const QHash<QString, QString> root = extraAttributes(p, "pgBorders", &xml);
    if (xml.isEmpty()) return s;
    s.fromPage = root.value(QStringLiteral("offsetFrom")) == QLatin1String("page");
    s.display = root.value(QStringLiteral("display"), QStringLiteral("all"));
    s.shadowMark = root.value(QStringLiteral("shadow"));
    static const QRegularExpression side(QStringLiteral("<(?:[\\w.-]+:)?(top|left|bottom|right)\\b([^>]*?)/?>"));
    static const QRegularExpression attribute(QStringLiteral("\\s(?!xmlns)(?:[\\w.-]+:)?([\\w.-]+)\\s*=\\s*\"([^\"]*)\""));
    bool first = true;
    QSet<QString> kinds;
    auto it = side.globalMatch(xml);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        QHash<QString, QString> at;
        auto a = attribute.globalMatch(QLatin1Char(' ') + m.captured(2));
        while (a.hasNext()) {
            const QRegularExpressionMatch x = a.next();
            at.insert(x.captured(1), x.captured(2));
        }
        const QString val = at.value(QStringLiteral("val"));
        if (val.isEmpty() || val == QLatin1String("nil") || val == QLatin1String("none")) continue;
        const QString name = m.captured(1);
        (name == QLatin1String("top") ? s.top : name == QLatin1String("left") ? s.left : name == QLatin1String("bottom") ? s.bottom : s.right) = true;
        s.sideAttributes[name == QLatin1String("top") ? 0 : name == QLatin1String("left") ? 1 : name == QLatin1String("bottom") ? 2 : 3] = m.captured(2);
        const QString shadow = at.value(QStringLiteral("shadow"));
        s.shadow = s.shadow || shadow == QLatin1String("1") || shadow == QLatin1String("true") || shadow == QLatin1String("on");
        kinds.insert(val);
        if (first) {
            first = false;
            s.style = val;
            s.threeD = val == QLatin1String("threeDEmboss") || val == QLatin1String("threeDEngrave") || val == QLatin1String("outset") || val == QLatin1String("inset");
            s.width = std::clamp(at.value(QStringLiteral("sz"), QStringLiteral("4")).toDouble() / 8.0, 0.25, 12.0);
            s.space = std::clamp(at.value(QStringLiteral("space")).toDouble(), 0.0, 31.0);
            const QString color = at.value(QStringLiteral("color"));
            if (color.size() == 6 && QColor(QLatin1Char('#') + color).isValid()) s.color = QColor(QLatin1Char('#') + color);
        }
    }
    // (The Style box names the plain kinds; the 3-D kinds are the check box's own.)
    static const QStringList named = {QStringLiteral("single"), QStringLiteral("thick"), QStringLiteral("double"), QStringLiteral("dotted"), QStringLiteral("dashed")};
    s.kindHidden = kinds.size() > 1 || (kinds.size() == 1 && !s.threeD && !named.contains(*kinds.cbegin()));
    return s;
}

namespace {

// A start tag's attributes (the text after the name) with the one called `name` (in any prefix) set to `value`, or taken out when the value is null.
QString withAttribute(const QString &attributes, const QString &name, const QString &value)
{
    const QRegularExpression found(QStringLiteral("(\\s(?:[\\w.-]+:)?%1\\s*=\\s*)\"[^\"]*\"").arg(QRegularExpression::escape(name)));
    const QRegularExpressionMatch m = found.match(attributes);
    if (value.isNull()) return m.hasMatch() ? QString(attributes).remove(m.capturedStart(), m.capturedLength()) : attributes;
    if (!m.hasMatch()) return attributes + QStringLiteral(" w:%1=\"%2\"").arg(name, value);
    return attributes.left(m.capturedStart()) + m.captured(1) + QLatin1Char('"') + value + QLatin1Char('"') + attributes.mid(m.capturedEnd());
}

} // namespace

bool PageBorderSetup::shadowShows(bool onTop, bool onLeft, bool onBottom, bool onRight) const
{
    double x = 3, y = 3;
    const QStringList mark = shadowMark.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (mark.size() == 3) {
        bool okX = false, okY = false;
        const double mx = mark[1].toDouble(&okX), my = mark[2].toDouble(&okY);
        if (okX && okY) x = mx, y = my;
    }
    return (x > 0 && onRight) || (x < 0 && onLeft) || (y > 0 && onBottom) || (y < 0 && onTop);
}

void setPageBorders(SectionProps *p, const PageBorderSetup &s)
{
    dropExtra(p, "pgBorders");
    if (!s.any()) return;
    const QString color = s.color.name().mid(1).toUpper(), width = QString::number(std::clamp(int(std::lround(s.width * 8)), 2, 96)), space = QString::number(std::clamp(int(std::lround(s.space)), 0, 31));
    QByteArray e = "<w:pgBorders";
    if (s.fromPage) e += " w:offsetFrom=\"page\"";
    if (s.display != QLatin1String("all")) e += " w:display=\"" + s.display.toUtf8() + "\"";
    if (s.shadow && !s.shadowMark.isEmpty()) e += " xmlns:jwr=\"" + QByteArray(office::wml::kTableDecorativeNamespace) + "\" jwr:shadow=\"" + s.shadowMark.toUtf8() + "\"";
    e += ">";
    const bool on[4] = {s.top, s.left, s.bottom, s.right};
    static const char *const names[] = {"top", "left", "bottom", "right"};
    for (int i = 0; i < 4; ++i) {
        if (!on[i]) continue;
        // A side the file has keeps its own line but for what was changed; a new side is made from what the dialog shows.
        QString attributes = s.sideAttributes[i];
        if (attributes.isEmpty()) {
            attributes = QStringLiteral(" w:val=\"%1\" w:sz=\"%2\" w:space=\"%3\" w:color=\"%4\"").arg(s.style, width, space, color);
            if (s.shadow) attributes += QStringLiteral(" w:shadow=\"1\"");
        } else {
            if (s.styleChanged) attributes = withAttribute(attributes, QStringLiteral("val"), s.style);
            if (s.widthChanged) attributes = withAttribute(attributes, QStringLiteral("sz"), width);
            if (s.spaceChanged) attributes = withAttribute(attributes, QStringLiteral("space"), space);
            if (s.colorChanged) attributes = withAttribute(attributes, QStringLiteral("color"), color);
            if (s.shadowChanged) attributes = withAttribute(attributes, QStringLiteral("shadow"), s.shadow ? QStringLiteral("1") : QString());
        }
        e += "<w:" + QByteArray(names[i]) + attributes.toUtf8() + "/>";
    }
    e += "</w:pgBorders>";
    p->extra.push_back({office::wml::sectionChildRank("pgBorders"), e});
    std::stable_sort(p->extra.begin(), p->extra.end(), [](const RawChild &a, const RawChild &b) { return a.rank < b.rank; });
}

int applyToSections(WriteDoc &doc, int section, bool whole, const std::function<void(SectionProps *)> &change)
{
    const WriteDoc::StepGroup group(doc);
    int changed = 0;
    const int from = whole ? 0 : std::clamp(section, 0, doc.sectionCount() - 1), to = whole ? doc.sectionCount() : from + 1;
    for (int i = from; i < to; ++i) {
        const SectionProps before = doc.sectionProps(i);
        SectionProps after = before;
        change(&after);
        if (packSection(after) == packSection(before)) continue;
        recordSectionChange(doc, before, &after);
        doc.setSectionProps(i, after);
        ++changed;
    }
    return changed;
}

} // namespace jp::write
