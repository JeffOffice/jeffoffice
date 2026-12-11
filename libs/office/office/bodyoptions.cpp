#include "office/bodyoptions.h"

#include <QDomDocument>
#include <QTextStream>

#include <algorithm>
#include <cmath>

namespace jp::office {

namespace {

constexpr double kEmuPerPoint = 12700.0;

QString localName(const QDomElement &e)
{
    return e.tagName().section(QLatin1Char(':'), -1);
}

QDomElement autofitOf(const QDomElement &bodyPr)
{
    for (QDomElement c = bodyPr.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
        const QString n = localName(c);
        if (n == QLatin1String("noAutofit") || n == QLatin1String("normAutofit") || n == QLatin1String("spAutoFit")) return c;
    }
    return QDomElement();
}

double lengthOf(const QDomElement &e, const char *name, double usual)
{
    const QString v = e.attribute(QString::fromLatin1(name));
    bool ok = false;
    const double emu = v.toDouble(&ok);
    return ok && std::isfinite(emu) ? std::clamp(emu / kEmuPerPoint, 0.0, kMaxBodyLength) : usual;
}

bool same(double a, double b) { return std::abs(a - b) < 0.005; }

} // namespace

bool TextBodyOptions::operator==(const TextBodyOptions &o) const
{
    return anchor == o.anchor && fit == o.fit && direction == o.direction && centerBlock == o.centerBlock && wrap == o.wrap && columns == o.columns && same(columnSpacing, o.columnSpacing) && same(insets.left(), o.insets.left()) && same(insets.top(), o.insets.top())
           && same(insets.right(), o.insets.right()) && same(insets.bottom(), o.insets.bottom());
}

TextBodyOptions readTextBodyOptions(const QDomElement &bodyPr)
{
    TextBodyOptions o;
    if (bodyPr.isNull()) return o;
    const QString anchor = bodyPr.attribute(QStringLiteral("anchor"));
    o.anchor = anchor == QLatin1String("ctr") ? 1 : anchor == QLatin1String("b") ? 2 : 0;
    o.wrap = bodyPr.attribute(QStringLiteral("wrap")) != QLatin1String("none");
    o.insets = QMarginsF(lengthOf(bodyPr, "lIns", 7.2), lengthOf(bodyPr, "tIns", 3.6), lengthOf(bodyPr, "rIns", 7.2), lengthOf(bodyPr, "bIns", 3.6));
    bool ok = false;
    const int columns = bodyPr.attribute(QStringLiteral("numCol")).toInt(&ok);
    o.columns = ok ? std::clamp(columns, 1, kMaxBodyColumns) : 1;
    o.columnSpacing = lengthOf(bodyPr, "spcCol", 0);
    const QDomElement fit = autofitOf(bodyPr);
    if (!fit.isNull()) o.fit = localName(fit) == QLatin1String("normAutofit") ? TextBodyOptions::Fit::Shrink : localName(fit) == QLatin1String("spAutoFit") ? TextBodyOptions::Fit::Grow : TextBodyOptions::Fit::None;
    return o;
}

bool applyTextBodyOptions(QDomElement &bodyPr, const TextBodyOptions &want, const std::function<QDomElement(const QString &)> &make)
{
    if (bodyPr.isNull()) return false;
    const TextBodyOptions now = readTextBodyOptions(bodyPr);
    if (now == want) return false;
    if (now.anchor != want.anchor) bodyPr.setAttribute(QStringLiteral("anchor"), want.anchor == 1 ? QStringLiteral("ctr") : want.anchor == 2 ? QStringLiteral("b") : QStringLiteral("t"));
    if (now.wrap != want.wrap) bodyPr.setAttribute(QStringLiteral("wrap"), want.wrap ? QStringLiteral("square") : QStringLiteral("none"));
    auto setLength = [&](const char *name, double was, double points) {
        if (!same(was, points)) bodyPr.setAttribute(QString::fromLatin1(name), qint64(std::llround(std::clamp(points, 0.0, kMaxBodyLength) * kEmuPerPoint)));
    };
    setLength("lIns", now.insets.left(), want.insets.left());
    setLength("tIns", now.insets.top(), want.insets.top());
    setLength("rIns", now.insets.right(), want.insets.right());
    setLength("bIns", now.insets.bottom(), want.insets.bottom());
    const int columns = std::clamp(want.columns, 1, kMaxBodyColumns);
    if (now.columns != columns) {
        if (columns == 1) bodyPr.removeAttribute(QStringLiteral("numCol"));
        else bodyPr.setAttribute(QStringLiteral("numCol"), columns);
    }
    // (the space between columns is only kept while there are columns: one column has none to keep)
    if (columns == 1) bodyPr.removeAttribute(QStringLiteral("spcCol"));
    else setLength("spcCol", now.columnSpacing, want.columnSpacing);
    if (now.fit != want.fit) {
        const QDomElement old = autofitOf(bodyPr);
        const char *name = want.fit == TextBodyOptions::Fit::Shrink || want.fit == TextBodyOptions::Fit::Best ? "normAutofit" : want.fit == TextBodyOptions::Fit::Grow ? "spAutoFit" : "noAutofit";
        QDomElement made = make(QString::fromLatin1(name));
        if (!old.isNull()) bodyPr.replaceChild(made, old);
        else {
            // (after the warp, when there is one: the schema puts the fit just there)
            QDomNode after;
            for (QDomElement c = bodyPr.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
                if (localName(c) == QLatin1String("prstTxWarp")) after = c;
            if (after.isNull()) bodyPr.insertBefore(made, bodyPr.firstChild());
            else bodyPr.insertAfter(made, after);
        }
    }
    return true;
}

TextBodyOptions readTextBodyOptionsFromXml(const QByteArray &element)
{
    QDomDocument doc;
    if (!doc.setContent(QByteArrayLiteral("<r>") + element + QByteArrayLiteral("</r>"), QDomDocument::ParseOption::Default)) return TextBodyOptions();
    return readTextBodyOptions(doc.documentElement().firstChildElement());
}

QByteArray applyTextBodyOptionsToXml(const QByteArray &element, const TextBodyOptions &want, const QByteArray &autofitPrefix)
{
    // (read without namespaces: the prefixes stay as the file wrote them, and the element goes back out as it came in but for what changed)
    QDomDocument doc;
    if (!doc.setContent(QByteArrayLiteral("<r>") + element + QByteArrayLiteral("</r>"), QDomDocument::ParseOption::Default)) return QByteArray();
    QDomElement body = doc.documentElement().firstChildElement();
    if (body.isNull() || localName(body) != QLatin1String("bodyPr") || !body.nextSiblingElement().isNull()) return QByteArray();
    const QString prefix = QString::fromLatin1(autofitPrefix);
    const bool changed = applyTextBodyOptions(body, want, [&](const QString &name) { return doc.createElement(prefix.isEmpty() ? name : prefix + QLatin1Char(':') + name); });
    if (!changed) return QByteArray();
    QString text;
    QTextStream ts(&text);
    body.save(ts, -1);
    return text.toUtf8();
}

} // namespace jp::office
