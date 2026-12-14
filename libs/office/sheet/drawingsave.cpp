#include "sheet/drawingsave.h"

#include "office/barcodemarker.h"
#include "sheet/xmlscan.h"

#include <QDomDocument>
#include <QLocale>
#include <QTextStream>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <set>
#include <tuple>

namespace jp::office::sheet {

using xmlscan::Tag;

namespace {

// The end (after its closing tag) of the element whose open tag is `open`.
qsizetype elementEnd(const QByteArray &xml, const Tag &open)
{
    if (open.selfClosing) return open.end;
    int depth = 1;
    qsizetype pos = open.end;
    Tag t;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth == 0) return t.end;
        } else if (!t.selfClosing) {
            ++depth;
        }
    }
    return -1;
}

// The children of the root: where each starts and ends.
bool childrenOfRoot(const QByteArray &xml, std::vector<std::pair<qsizetype, qsizetype>> *out)
{
    Tag t;
    qsizetype pos = 0;
    bool haveRoot = false;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing) continue;
        haveRoot = true;
        break;
    }
    if (!haveRoot) return false;
    if (t.selfClosing) return true;
    int depth = 1;
    qsizetype childStart = -1;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (depth == 1 && !t.closing) {
            childStart = t.start;
            if (t.selfClosing) {
                out->emplace_back(childStart, t.end);
                continue;
            }
            depth = 2;
            continue;
        }
        if (t.closing) {
            if (--depth == 1) out->emplace_back(childStart, t.end);
            if (depth == 0) break;
        } else if (!t.selfClosing) {
            ++depth;
        }
    }
    return true;
}

const QRegularExpression &relAttributeRe()
{
    static const QRegularExpression re(QStringLiteral("\\b[A-Za-z_][\\w.-]*:(?:embed|link|id|pict|dm|lo|qs|cs)\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)')"));
    return re;
}

std::atomic<int> g_hiddenScanLimit{kMaxHiddenScanTags};

} // namespace

void setHiddenScanLimit(int tags) { g_hiddenScanLimit = tags > 0 ? tags : kMaxHiddenScanTags; }

QStringList namedRelationships(const QByteArray &xml)
{
    QStringList out;
    const QString text = QString::fromUtf8(xml);
    QRegularExpressionMatchIterator it = relAttributeRe().globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QString id = m.captured(1).isEmpty() ? m.captured(2) : m.captured(1);
        if (!id.isEmpty() && !out.contains(id)) out << id;
    }
    return out;
}

bool removeDrawingObjects(const QByteArray &xml, const std::vector<int> &ordinals, QByteArray *out, bool *changed, QStringList *relIds)
{
    *out = xml;
    *changed = false;
    if (ordinals.empty()) return true;
    const std::set<int> gone(ordinals.begin(), ordinals.end());
    std::vector<std::pair<qsizetype, qsizetype>> children;
    if (!childrenOfRoot(xml, &children)) return false;
    QByteArray result;
    qsizetype copied = 0;
    bool any = false;
    for (size_t i = 0; i < children.size(); ++i) {
        if (!gone.count(int(i))) continue;
        result += xml.mid(copied, children[i].first - copied);
        copied = children[i].second;
        any = true;
        if (relIds)
            for (const QString &id : namedRelationships(xml.mid(children[i].first, children[i].second - children[i].first)))
                if (!relIds->contains(id)) *relIds << id;
    }
    if (!any) return true;
    result += xml.mid(copied);
    *out = result;
    *changed = *out != xml;
    return true;
}

bool drawingHasNoChildren(const QByteArray &xml)
{
    std::vector<std::pair<qsizetype, qsizetype>> children;
    return childrenOfRoot(xml, &children) && children.empty();
}

QByteArray dropDrawingElement(const QByteArray &xml, const QString &relId)
{
    Tag t;
    qsizetype pos = 0;
    int depth = 0;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            --depth;
            continue;
        }
        if (depth == 1 && t.local == "drawing") {
            const QString open = QString::fromUtf8(xml.mid(t.start, t.end - t.start));
            static const QRegularExpression idRe(QStringLiteral("\\s[A-Za-z_][\\w.-]*:id\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)')"));
            const QRegularExpressionMatch m = idRe.match(open);
            if (m.hasMatch() && xmlscan::unescape(m.captured(m.capturedStart(1) >= 0 ? 1 : 2).toUtf8()) == relId) {
                const qsizetype end = t.selfClosing ? t.end : elementEnd(xml, t);
                if (end < 0) return xml;
                return xml.left(t.start) + xml.mid(end);
            }
        }
        if (!t.selfClosing) ++depth;
    }
    return xml;
}

HiddenInDrawing hiddenObjectsOf(const QByteArray &xml, int maxTags)
{
    static const QSet<QByteArray> objects = {"sp", "pic", "grpSp", "cxnSp", "graphicFrame", "contentPart"};
    struct Open {
        QByteArray local;
        qsizetype start = 0;
        bool hiddenObject = false;
        bool nestedOne = false;
    };
    if (maxTags <= 0) maxTags = g_hiddenScanLimit;
    HiddenInDrawing out;
    std::vector<Open> stack;
    int ordinal = -1, tags = 0;
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (++tags > maxTags) {
            out.complete = false;
            break;
        }
        if (t.closing) {
            if (stack.empty()) break;
            const Open top = stack.back();
            stack.pop_back();
            if (top.nestedOne) out.nested.push_back({ordinal, top.start, t.end});
            continue;
        }
        if (stack.size() == 1) ++ordinal;
        if (t.local == "cNvPr" && stack.size() >= 3) {
            bool found = false;
            const QByteArrayView value = xmlscan::attribute(QByteArrayView(xml).mid(t.start, t.end - t.start), "hidden", &found);
            const bool hidden = found && (value == "1" || value == "true");
            Open &object = stack[stack.size() - 2];
            if (hidden && objects.contains(object.local)) {
                bool outer = true, inGroup = false;
                for (size_t k = 1; k + 2 < stack.size(); ++k) {
                    if (stack[k].hiddenObject) outer = false;
                    if (stack[k].local == "grpSp") inGroup = true;
                }
                if (outer) {
                    object.hiddenObject = true;
                    if (inGroup) object.nestedOne = true;
                    else if (out.whole.empty() || out.whole.back() != ordinal) out.whole.push_back(ordinal);
                }
            }
        }
        if (!t.selfClosing) stack.push_back({QByteArray(t.local.toByteArray()), t.start, false, false});
    }
    // (what is inside a child of the root that is taken out whole is taken out with it)
    const std::set<int> whole(out.whole.begin(), out.whole.end());
    out.nested.erase(std::remove_if(out.nested.begin(), out.nested.end(), [&](const HiddenInDrawing::Nested &n) { return whole.count(n.ordinal) > 0; }), out.nested.end());
    return out;
}

bool removeNestedHiddenObjects(const QByteArray &xml, QByteArray *out, bool *changed, QStringList *relIds, int *removed)
{
    *out = xml;
    *changed = false;
    if (removed) *removed = 0;
    HiddenInDrawing found = hiddenObjectsOf(xml);
    if (found.nested.empty()) return true;
    // (the whole ones are not in this part's nested list only if they are taken out first: here every hidden object inside a group goes, and the rest of the part is not touched)
    std::sort(found.nested.begin(), found.nested.end(), [](const HiddenInDrawing::Nested &a, const HiddenInDrawing::Nested &b) { return a.begin < b.begin; });
    QByteArray result;
    qsizetype copied = 0;
    int n = 0;
    for (const HiddenInDrawing::Nested &h : found.nested) {
        if (h.begin < copied) continue;
        result += xml.mid(copied, h.begin - copied);
        copied = h.end;
        ++n;
        if (relIds)
            for (const QString &id : namedRelationships(xml.mid(h.begin, h.end - h.begin)))
                if (!relIds->contains(id)) *relIds << id;
    }
    result += xml.mid(copied);
    *out = result;
    *changed = *out != xml;
    if (removed) *removed = n;
    return true;
}

int legacyDrawingShapes(const QByteArray &vml, int maxTags)
{
    static const QSet<QByteArray> shapes = {"shape", "rect", "oval", "roundrect", "line", "polyline", "curve", "arc", "image"};
    struct Open {
        bool shape = false, note = false;
    };
    std::vector<Open> stack;
    if (maxTags <= 0) maxTags = g_hiddenScanLimit;
    int n = 0, tags = 0;
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(vml, pos, &t)) {
        pos = t.end;
        if (++tags > maxTags) break;
        if (t.closing) {
            if (stack.empty()) break;
            if (stack.back().shape && !stack.back().note) ++n;
            stack.pop_back();
            continue;
        }
        const bool shape = shapes.contains(t.local.toByteArray());
        if (t.local == "ClientData") {
            const QByteArrayView type = xmlscan::attribute(QByteArrayView(vml).mid(t.start, t.end - t.start), "ObjectType");
            if (type == "Note")
                for (size_t k = stack.size(); k-- > 0;)
                    if (stack[k].shape) {
                        stack[k].note = true;
                        break;
                    }
        }
        if (t.selfClosing) {
            if (shape) ++n;
        } else {
            stack.push_back({shape, false});
        }
    }
    return n;
}

bool reorderDrawingChildren(const QByteArray &xml, const std::vector<int> &order, QByteArray *out, bool *changed)
{
    *out = xml;
    *changed = false;
    std::vector<std::pair<qsizetype, qsizetype>> children;
    if (!childrenOfRoot(xml, &children) || children.size() != order.size()) return false;
    std::vector<char> seen(order.size(), 0);
    bool identity = true;
    for (size_t k = 0; k < order.size(); ++k) {
        const int at = order[k];
        if (at < 0 || size_t(at) >= order.size() || seen[size_t(at)]) return false;
        seen[size_t(at)] = 1;
        identity = identity && size_t(at) == k;
    }
    if (identity || children.empty()) return true;
    QByteArray result = xml.left(children.front().first);
    for (size_t k = 0; k < order.size(); ++k) {
        const auto &c = children[size_t(order[k])];
        result += xml.mid(c.first, c.second - c.first);
        if (k + 1 < children.size()) result += xml.mid(children[k].second, children[k + 1].first - children[k].second);
    }
    result += xml.mid(children.back().second);
    *out = result;
    *changed = *out != xml;
    return true;
}

namespace {

// `element[from, to)` with the name of its first cNvPr set; false (and `edit` untouched) if it has none.
bool attributeEdit(const QByteArray &element, qsizetype from, qsizetype to, const QString &attributeName, const QString &name, bool leaveOutIfEmpty, qsizetype *tagStart, qsizetype *tagEnd, QByteArray *replacement)
{
    qsizetype pos = from;
    Tag t;
    while (xmlscan::nextTag(element, pos, &t) && t.start < to) {
        pos = t.end;
        if (t.closing || t.local != "cNvPr") continue;
        QByteArray text = element.mid(t.start, t.end - t.start);
        const QRegularExpression attr(QStringLiteral("\\s") + attributeName + QStringLiteral("\\s*=\\s*(\"[^\"]*\"|'[^']*')"));
        const QString s = QString::fromUtf8(text);
        const QRegularExpressionMatch m = attr.match(s);
        const QString value = QStringLiteral("\"") + QString::fromUtf8(xmlscan::escapeAttribute(name)) + QStringLiteral("\"");
        QString now;
        if (m.hasMatch() && leaveOutIfEmpty && name.isEmpty()) now = s.left(m.capturedStart(0)) + s.mid(m.capturedEnd(0));
        else if (m.hasMatch()) now = s.left(m.capturedStart(1)) + value + s.mid(m.capturedEnd(1));
        else if (leaveOutIfEmpty && name.isEmpty()) now = s;
        else {
            const qsizetype at = s.indexOf(QLatin1String("cNvPr")) + 5;
            now = s.left(at) + QLatin1Char(' ') + attributeName + QStringLiteral("=") + value + s.mid(at);
        }
        *tagStart = t.start;
        *tagEnd = t.end;
        *replacement = now.toUtf8();
        return true;
    }
    return false;
}

bool nameEdit(const QByteArray &element, qsizetype from, qsizetype to, const QString &name, qsizetype *tagStart, qsizetype *tagEnd, QByteArray *replacement)
{
    return attributeEdit(element, from, to, QStringLiteral("name"), name, false, tagStart, tagEnd, replacement);
}

bool descriptionEdit(const QByteArray &element, qsizetype from, qsizetype to, const QString &text, qsizetype *tagStart, qsizetype *tagEnd, QByteArray *replacement)
{
    return attributeEdit(element, from, to, QStringLiteral("descr"), text, true, tagStart, tagEnd, replacement);
}

} // namespace

namespace {

// `element[from, to)` with the first clientData tag's fPrintsWithSheet set ("0" when the object does not print; the attribute left out when it does); false if it has no clientData.
bool printsEdit(const QByteArray &element, qsizetype from, qsizetype to, bool prints, qsizetype *tagStart, qsizetype *tagEnd, QByteArray *replacement)
{
    qsizetype pos = from;
    Tag t;
    while (xmlscan::nextTag(element, pos, &t) && t.start < to) {
        pos = t.end;
        if (t.closing || t.local != "clientData") continue;
        QString text = QString::fromUtf8(element.mid(t.start, t.end - t.start));
        static const QRegularExpression attr(QStringLiteral("\\sfPrintsWithSheet\\s*=\\s*(\"[^\"]*\"|'[^']*')"));
        const QRegularExpressionMatch m = attr.match(text);
        if (m.hasMatch()) text.remove(m.capturedStart(), m.capturedLength());
        if (!prints) {
            const qsizetype at = text.endsWith(QLatin1String("/>")) ? text.size() - 2 : text.size() - 1;
            text.insert(at, QStringLiteral(" fPrintsWithSheet=\"0\""));
        }
        *tagStart = t.start;
        *tagEnd = t.end;
        *replacement = text.toUtf8();
        return true;
    }
    return false;
}

} // namespace

namespace {

// Where the attribute `name` of a start tag (as text) is: from the white space before it to the end of its value; false if it has none. The tag is read attribute by attribute, so a value (a
// description, say) that holds text that looks like an attribute is not taken for one.
bool attributeSpan(const QString &tag, const char *name, qsizetype *from, qsizetype *to)
{
    qsizetype i = tag.indexOf(QLatin1Char('<')) + 1;
    while (i < tag.size() && !tag[i].isSpace() && tag[i] != QLatin1Char('>') && tag[i] != QLatin1Char('/')) ++i;   // (the tag's own name)
    for (;;) {
        const qsizetype blank = i;
        while (i < tag.size() && tag[i].isSpace()) ++i;
        if (i >= tag.size() || tag[i] == QLatin1Char('>') || tag[i] == QLatin1Char('/')) return false;
        const qsizetype nameStart = i;
        while (i < tag.size() && !tag[i].isSpace() && tag[i] != QLatin1Char('=') && tag[i] != QLatin1Char('>') && tag[i] != QLatin1Char('/')) ++i;
        const QStringView attribute = QStringView(tag).mid(nameStart, i - nameStart);
        while (i < tag.size() && tag[i].isSpace()) ++i;
        if (i >= tag.size() || tag[i] != QLatin1Char('=')) return false;
        ++i;
        while (i < tag.size() && tag[i].isSpace()) ++i;
        if (i >= tag.size() || (tag[i] != QLatin1Char('"') && tag[i] != QLatin1Char('\''))) return false;
        const QChar quote = tag[i];
        const qsizetype close = tag.indexOf(quote, i + 1);
        if (close < 0) return false;
        i = close + 1;
        if (attribute == QLatin1String(name)) {
            *from = blank;
            *to = i;
            return true;
        }
    }
}

} // namespace

QByteArray withFirstObjectId(const QByteArray &element, qint64 id)
{
    qsizetype pos = 0;
    Tag t;
    while (xmlscan::nextTag(element, pos, &t)) {
        pos = t.end;
        if (t.closing || t.local != "cNvPr") continue;
        QString text = QString::fromUtf8(element.mid(t.start, t.end - t.start));
        const QString value = QStringLiteral(" id=\"%1\"").arg(id);
        qsizetype a = 0, b = 0;
        if (attributeSpan(text, "id", &a, &b)) text.replace(a, b - a, value);
        else text.insert(text.indexOf(QLatin1String("cNvPr")) + 5, value);
        return element.left(t.start) + text.toUtf8() + element.mid(t.end);
    }
    return element;
}

QByteArray withFirstObjectPrints(const QByteArray &element, bool prints)
{
    qsizetype a = 0, b = 0;
    QByteArray r;
    if (!printsEdit(element, 0, element.size(), prints, &a, &b, &r)) return element;
    return element.left(a) + r + element.mid(b);
}

namespace {

// `element[from, to)` with the first clientData tag's fLocksWithSheet and the first cNvPr tag's hidden set; false if it has neither tag.
bool marksEdit(const QByteArray &element, qsizetype from, qsizetype to, const ObjectMarks &marks, std::vector<std::tuple<qsizetype, qsizetype, QByteArray>> *edits)
{
    qsizetype pos = from;
    Tag t;
    bool sawData = false, sawName = false;
    auto without = [](QString *text, const char *name) {
        qsizetype a = 0, b = 0;
        if (attributeSpan(*text, name, &a, &b)) text->remove(a, b - a);
    };
    auto withAttribute = [](QString *text, const QString &attribute) {
        const qsizetype at = text->endsWith(QLatin1String("/>")) ? text->size() - 2 : text->size() - 1;
        text->insert(at, attribute);
    };
    while (xmlscan::nextTag(element, pos, &t) && t.start < to) {
        pos = t.end;
        if (t.closing) continue;
        if (t.local == "clientData" && !sawData) {
            sawData = true;
            QString text = QString::fromUtf8(element.mid(t.start, t.end - t.start));
            without(&text, "fLocksWithSheet");
            if (!marks.locked) withAttribute(&text, QStringLiteral(" fLocksWithSheet=\"0\""));
            edits->emplace_back(t.start, t.end, text.toUtf8());
        } else if (t.local == "cNvPr" && !sawName) {
            sawName = true;
            QString text = QString::fromUtf8(element.mid(t.start, t.end - t.start));
            without(&text, "hidden");
            if (marks.hidden) withAttribute(&text, QStringLiteral(" hidden=\"1\""));
            edits->emplace_back(t.start, t.end, text.toUtf8());
        }
        if (sawData && sawName) break;
    }
    return sawData || sawName;
}

QByteArray applyEdits(const QByteArray &xml, std::vector<std::tuple<qsizetype, qsizetype, QByteArray>> edits)
{
    std::sort(edits.begin(), edits.end(), [](const auto &a, const auto &b) { return std::get<0>(a) < std::get<0>(b); });
    QByteArray result;
    qsizetype copied = 0;
    for (const auto &[a, b, text] : edits) {
        if (a < copied) continue;
        result += xml.mid(copied, a - copied) + text;
        copied = b;
    }
    return result + xml.mid(copied);
}

} // namespace

QByteArray withFirstObjectMarks(const QByteArray &element, const ObjectMarks &marks)
{
    std::vector<std::tuple<qsizetype, qsizetype, QByteArray>> edits;
    if (!marksEdit(element, 0, element.size(), marks, &edits)) return element;
    return applyEdits(element, std::move(edits));
}

bool setDrawingObjectMarks(const QByteArray &xml, const std::map<int, ObjectMarks> &marks, QByteArray *out, bool *changed)
{
    *out = xml;
    *changed = false;
    if (marks.empty()) return true;
    std::vector<std::pair<qsizetype, qsizetype>> children;
    if (!childrenOfRoot(xml, &children)) return false;
    std::vector<std::tuple<qsizetype, qsizetype, QByteArray>> edits;
    for (const auto &[ordinal, m] : marks)
        if (ordinal >= 0 && size_t(ordinal) < children.size()) marksEdit(xml, children[size_t(ordinal)].first, children[size_t(ordinal)].second, m, &edits);
    if (edits.empty()) return true;
    *out = applyEdits(xml, std::move(edits));
    *changed = *out != xml;
    return true;
}

QByteArray drawingChildXml(const QByteArray &xml, int ordinal)
{
    std::vector<std::pair<qsizetype, qsizetype>> children;
    if (ordinal < 0 || !childrenOfRoot(xml, &children) || size_t(ordinal) >= children.size()) return QByteArray();
    Tag root;
    if (!xmlscan::nextTag(xml, 0, &root) || root.closing) return QByteArray();
    const QString rootTag = QString::fromUtf8(xml.mid(root.start, root.end - root.start));
    QByteArray child = xml.mid(children[size_t(ordinal)].first, children[size_t(ordinal)].second - children[size_t(ordinal)].first);
    Tag open;
    if (!xmlscan::nextTag(child, 0, &open) || open.closing) return QByteArray();
    QString first = QString::fromUtf8(child.left(open.end));
    static const QRegularExpression declaration(QStringLiteral("\\sxmlns(?::(\\w+))?\\s*=\\s*(\"[^\"]*\"|'[^']*')"));
    QString add;
    auto it = declaration.globalMatch(rootTag);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QRegularExpression has(QStringLiteral("\\sxmlns") + (m.captured(1).isEmpty() ? QString() : QStringLiteral(":") + m.captured(1)) + QStringLiteral("\\s*="));
        if (!has.match(first).hasMatch()) add += m.captured(0);
    }
    const qsizetype at = first.endsWith(QLatin1String("/>")) ? first.size() - 2 : first.size() - 1;
    first.insert(at, add);
    return first.toUtf8() + child.mid(open.end);
}

bool setDrawingObjectPrints(const QByteArray &xml, const std::map<int, bool> &prints, QByteArray *out, bool *changed)
{
    *out = xml;
    *changed = false;
    if (prints.empty()) return true;
    std::vector<std::pair<qsizetype, qsizetype>> children;
    if (!childrenOfRoot(xml, &children)) return false;
    QByteArray result;
    qsizetype copied = 0;
    for (const auto &[ordinal, on] : prints) {
        if (ordinal < 0 || size_t(ordinal) >= children.size()) continue;
        qsizetype a = 0, b = 0;
        QByteArray r;
        if (!printsEdit(xml, children[size_t(ordinal)].first, children[size_t(ordinal)].second, on, &a, &b, &r) || a < copied) continue;
        result += xml.mid(copied, a - copied) + r;
        copied = b;
    }
    if (copied == 0) return true;
    result += xml.mid(copied);
    *out = result;
    *changed = *out != xml;
    return true;
}

QByteArray withFirstObjectName(const QByteArray &element, const QString &name)
{
    qsizetype a = 0, b = 0;
    QByteArray r;
    if (!nameEdit(element, 0, element.size(), name, &a, &b, &r)) return element;
    return element.left(a) + r + element.mid(b);
}

QByteArray withFirstObjectDescription(const QByteArray &element, const QString &text)
{
    qsizetype a = 0, b = 0;
    QByteArray r;
    if (!descriptionEdit(element, 0, element.size(), text, &a, &b, &r)) return element;
    return element.left(a) + r + element.mid(b);
}

bool setDrawingObjectDescriptions(const QByteArray &xml, const std::map<int, QString> &texts, QByteArray *out, bool *changed)
{
    *out = xml;
    *changed = false;
    if (texts.empty()) return true;
    std::vector<std::pair<qsizetype, qsizetype>> children;
    if (!childrenOfRoot(xml, &children)) return false;
    QByteArray result;
    qsizetype copied = 0;
    for (const auto &[ordinal, text] : texts) {
        if (ordinal < 0 || size_t(ordinal) >= children.size()) continue;
        qsizetype a = 0, b = 0;
        QByteArray r;
        if (!descriptionEdit(xml, children[size_t(ordinal)].first, children[size_t(ordinal)].second, text, &a, &b, &r) || a < copied) continue;
        result += xml.mid(copied, a - copied) + r;
        copied = b;
    }
    if (copied == 0) return true;
    result += xml.mid(copied);
    *out = result;
    *changed = *out != xml;
    return true;
}

namespace {

// `element[from, to)` with the barcode marker extension of its first cNvPr set to `ext` (an a:ext); false if it has no cNvPr.
bool markerEdit(const QByteArray &element, qsizetype from, qsizetype to, const QByteArray &ext, qsizetype *tagStart, qsizetype *tagEnd, QByteArray *replacement)
{
    qsizetype pos = from;
    Tag t;
    while (xmlscan::nextTag(element, pos, &t) && t.start < to) {
        pos = t.end;
        if (t.closing || t.local != "cNvPr") continue;
        QByteArray open = element.mid(t.start, t.end - t.start);
        if (t.selfClosing) {
            open.chop(2);
            *replacement = open + ">" + office::withBarcodeMarker(QByteArray(), ext, QByteArray()) + "</" + QByteArray(t.name) + ">";
            *tagStart = t.start;
            *tagEnd = t.end;
            return true;
        }
        const qsizetype end = elementEnd(element, t);
        if (end < 0 || end > to) return false;
        const qsizetype close = element.lastIndexOf("</", end - 1);
        if (close < t.end) return false;
        *replacement = open + office::withBarcodeMarker(element.mid(t.end, close - t.end), ext, QByteArray()) + element.mid(close, end - close);
        *tagStart = t.start;
        *tagEnd = end;
        return true;
    }
    return false;
}

} // namespace

QByteArray withFirstObjectBarcodeMarker(const QByteArray &element, const QByteArray &extXml)
{
    qsizetype a = 0, b = 0;
    QByteArray r;
    if (!markerEdit(element, 0, element.size(), extXml, &a, &b, &r)) return element;
    return element.left(a) + r + element.mid(b);
}

bool setDrawingObjectBarcodeMarkers(const QByteArray &xml, const std::map<int, QByteArray> &markers, QByteArray *out, bool *changed)
{
    *out = xml;
    *changed = false;
    if (markers.empty()) return true;
    std::vector<std::pair<qsizetype, qsizetype>> children;
    if (!childrenOfRoot(xml, &children)) return false;
    QByteArray result;
    qsizetype copied = 0;
    for (const auto &[ordinal, ext] : markers) {
        if (ordinal < 0 || size_t(ordinal) >= children.size()) continue;
        qsizetype a = 0, b = 0;
        QByteArray r;
        if (!markerEdit(xml, children[size_t(ordinal)].first, children[size_t(ordinal)].second, ext, &a, &b, &r) || a < copied) continue;
        result += xml.mid(copied, a - copied) + r;
        copied = b;
    }
    if (copied == 0) return true;
    result += xml.mid(copied);
    *out = result;
    *changed = *out != xml;
    return true;
}

namespace {

QString localNameOf(const QDomNode &n)
{
    const QString t = n.nodeName();
    const int c = t.indexOf(QLatin1Char(':'));
    return c < 0 ? t : t.mid(c + 1);
}

QDomElement childLocal(const QDomElement &e, const char *name)
{
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
        if (localNameOf(c) == QLatin1String(name)) return c;
    return QDomElement();
}

// The first xdr:sp at or under `e` (not far down).
QDomElement firstShape(const QDomElement &e, int depth = 0)
{
    if (localNameOf(e) == QLatin1String("sp")) return e;
    if (depth > 6) return QDomElement();
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
        const QDomElement f = firstShape(c, depth + 1);
        if (!f.isNull()) return f;
    }
    return QDomElement();
}

QString prefixOf(const QDomNode &n)
{
    const QString t = n.nodeName();
    const int c = t.indexOf(QLatin1Char(':'));
    return c < 0 ? QString() : t.left(c + 1);
}

// The prefix the drawing uses for its a: elements ("a:" if none is found).
// (the children of spPr and txBody are all DrawingML's: the first one says whether it has a prefix; none is the default namespace)
QString drawingPrefix(const QDomElement &sp)
{
    for (const char *name : {"txBody", "spPr"}) {
        const QDomElement c = childLocal(sp, name).firstChildElement();
        if (!c.isNull()) return prefixOf(c);
    }
    return QStringLiteral("a:");
}

QString runText(const QDomElement &p)
{
    QString out;
    for (QDomElement c = p.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
        const QString l = localNameOf(c);
        if (l == QLatin1String("br")) out += QLatin1Char('\n');
        else if (l == QLatin1String("r") || l == QLatin1String("fld"))
            for (QDomElement t = c.firstChildElement(); !t.isNull(); t = t.nextSiblingElement())
                if (localNameOf(t) == QLatin1String("t")) out += t.text();
    }
    return out;
}

QDomElement renamedCopy(QDomDocument doc, const QDomElement &from, const QString &name)
{
    QDomElement e = doc.createElement(name);
    const QDomNamedNodeMap attrs = from.attributes();
    for (int i = 0; i < attrs.size(); ++i) e.setAttribute(attrs.item(i).nodeName(), attrs.item(i).nodeValue());
    for (QDomNode c = from.firstChild(); !c.isNull(); c = c.nextSibling()) e.appendChild(c.cloneNode(true));
    return e;
}

} // namespace

bool validShapeLink(const QString &ref)
{
    const QString t = ref.trimmed();
    if (t.isEmpty() || t.size() > kMaxShapeLinkChars) return false;
    bool quoted = false;
    for (const QChar ch : t) {
        if (ch.unicode() < 32) return false;
        if (ch == QLatin1Char('\'')) quoted = !quoted;
        else if (!quoted && (ch == QLatin1Char(':') || ch == QLatin1Char(',') || ch == QLatin1Char(';') || ch == QLatin1Char('(') || ch == QLatin1Char(')') || ch == QLatin1Char(' ') || ch == QLatin1Char('+') || ch == QLatin1Char('*') || ch == QLatin1Char('&')))
            return false;
    }
    return !quoted;
}

QString shapeLinkStoredText(const QDomElement &sp)
{
    QStringList lines;
    for (QDomElement p = childLocal(sp, "txBody").firstChildElement(); !p.isNull(); p = p.nextSiblingElement())
        if (localNameOf(p) == QLatin1String("p")) lines << runText(p);
    return lines.join(QLatin1Char('\n'));
}

QString normalizedShapeLinkText(const QString &textIn)
{
    QString text = textIn;
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
    if (text.size() > kMaxShapeLinkText) text.truncate(kMaxShapeLinkText);
    return xmlscan::withoutIllegal(text);
}

void setShapeLinkText(QDomElement sp, const QString &textIn, bool *changed)
{
    if (changed) *changed = false;
    if (sp.isNull()) return;
    const QString text = normalizedShapeLinkText(textIn);
    QDomDocument doc = sp.ownerDocument();
    const QString a = drawingPrefix(sp);
    static const QString kA = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/main");
    QDomElement body = childLocal(sp, "txBody");
    if (body.isNull()) {
        body = doc.createElementNS(sp.namespaceURI(), prefixOf(sp) + QStringLiteral("txBody"));
        body.appendChild(doc.createElementNS(kA, a + QStringLiteral("bodyPr")));
        body.appendChild(doc.createElementNS(kA, a + QStringLiteral("lstStyle")));
        // (before the shape's style or anything else that follows the text body, as the file's order has it)
        QDomNode before;
        for (QDomElement c = sp.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
            const QString l = localNameOf(c);
            if (l == QLatin1String("extLst") || l == QLatin1String("txXfrm") || l == QLatin1String("clientData")) {
                before = c;
                break;
            }
        }
        if (before.isNull()) sp.appendChild(body);
        else sp.insertBefore(body, before);
    } else if (shapeLinkStoredText(sp) == text) {
        return;
    }
    QDomElement pPr, rPr;
    for (QDomElement p = body.firstChildElement(); !p.isNull() && rPr.isNull(); p = p.nextSiblingElement()) {
        if (localNameOf(p) != QLatin1String("p")) continue;
        if (pPr.isNull()) pPr = childLocal(p, "pPr");
        for (QDomElement r = p.firstChildElement(); !r.isNull() && rPr.isNull(); r = r.nextSiblingElement())
            if (localNameOf(r) == QLatin1String("r")) rPr = childLocal(r, "rPr");
        if (rPr.isNull()) rPr = childLocal(p, "endParaRPr");
    }
    // (kept to be copied after the paragraphs are taken out)
    const QDomElement pPrKeep = pPr.isNull() ? QDomElement() : pPr.cloneNode(true).toElement();
    const QDomElement rPrKeep = rPr.isNull() ? QDomElement() : rPr.cloneNode(true).toElement();
    for (QDomElement c = body.firstChildElement(); !c.isNull();) {
        const QDomElement next = c.nextSiblingElement();
        if (localNameOf(c) == QLatin1String("p")) body.removeChild(c);
        c = next;
    }
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        QDomElement p = doc.createElementNS(kA, a + QStringLiteral("p"));
        if (!pPrKeep.isNull()) p.appendChild(pPrKeep.cloneNode(true));
        if (!line.isEmpty()) {
            QDomElement r = doc.createElementNS(kA, a + QStringLiteral("r"));
            if (!rPrKeep.isNull()) r.appendChild(renamedCopy(doc, rPrKeep, a + QStringLiteral("rPr")));
            QDomElement t = doc.createElementNS(kA, a + QStringLiteral("t"));
            t.appendChild(doc.createTextNode(line));
            r.appendChild(t);
            p.appendChild(r);
        } else if (!rPrKeep.isNull()) {
            p.appendChild(renamedCopy(doc, rPrKeep, a + QStringLiteral("endParaRPr")));
        }
        body.appendChild(p);
    }
    if (changed) *changed = true;
}

QByteArray withFirstObjectTextLink(const QByteArray &element, const QString &ref, const QString &text, bool withText)
{
    QDomDocument doc;
    if (!doc.setContent(QByteArrayLiteral("<w>") + element + QByteArrayLiteral("</w>"))) return element;
    QDomElement sp = firstShape(doc.documentElement());
    if (sp.isNull()) return element;
    if (ref.isEmpty()) sp.removeAttribute(QStringLiteral("textlink"));
    else sp.setAttribute(QStringLiteral("textlink"), ref);
    if (withText) setShapeLinkText(sp, text);
    QString out;
    {
        QTextStream ts(&out);
        for (QDomNode c = doc.documentElement().firstChild(); !c.isNull(); c = c.nextSibling()) c.save(ts, -1);
    }
    return out.toUtf8();
}

bool setDrawingObjectTextLinks(const QByteArray &xml, const std::map<int, TextLinkWrite> &links, QByteArray *out, bool *changed)
{
    *out = xml;
    *changed = false;
    if (links.empty()) return true;
    std::vector<std::pair<qsizetype, qsizetype>> children;
    if (!childrenOfRoot(xml, &children)) return false;
    QByteArray result;
    qsizetype copied = 0;
    for (const auto &[ordinal, w] : links) {
        if (ordinal < 0 || size_t(ordinal) >= children.size()) continue;
        const qsizetype a = children[size_t(ordinal)].first, b = children[size_t(ordinal)].second;
        if (a < copied) continue;
        const QByteArray span = xml.mid(a, b - a);
        QDomDocument doc;
        if (!doc.setContent(QByteArrayLiteral("<w>") + span + QByteArrayLiteral("</w>"))) continue;
        const QDomElement sp = firstShape(doc.documentElement());
        if (sp.isNull()) continue;
        // (a shape that says so already is not written again)
        if (sp.attribute(QStringLiteral("textlink")) == w.ref && (!w.withText || shapeLinkStoredText(sp) == normalizedShapeLinkText(w.text))) continue;
        const QByteArray r = withFirstObjectTextLink(span, w.ref, w.text, w.withText);
        if (r == span) continue;
        result += xml.mid(copied, a - copied) + r;
        copied = b;
    }
    if (copied == 0) return true;
    result += xml.mid(copied);
    *out = result;
    *changed = *out != xml;
    return true;
}

bool setDrawingObjectNames(const QByteArray &xml, const std::map<int, QString> &names, QByteArray *out, bool *changed)
{
    *out = xml;
    *changed = false;
    if (names.empty()) return true;
    std::vector<std::pair<qsizetype, qsizetype>> children;
    if (!childrenOfRoot(xml, &children)) return false;
    QByteArray result;
    qsizetype copied = 0;
    for (const auto &[ordinal, name] : names) {
        if (ordinal < 0 || size_t(ordinal) >= children.size()) continue;
        qsizetype a = 0, b = 0;
        QByteArray r;
        if (!nameEdit(xml, children[size_t(ordinal)].first, children[size_t(ordinal)].second, name, &a, &b, &r) || a < copied) continue;
        result += xml.mid(copied, a - copied) + r;
        copied = b;
    }
    if (copied == 0) return true;
    result += xml.mid(copied);
    *out = result;
    *changed = *out != xml;
    return true;
}

bool setDrawingAnchors(const QByteArray &xml, const std::map<int, DrawingAnchor> &anchors, QByteArray *out, bool *changed)
{
    *out = xml;
    *changed = false;
    if (anchors.empty()) return true;
    std::vector<std::pair<qsizetype, qsizetype>> children;
    if (!childrenOfRoot(xml, &children)) return false;
    QByteArray result;
    qsizetype copied = 0;
    auto point = [](const QByteArray &prefix, const char *tag, const AnchorPoint &p) {
        return "<" + prefix + tag + "><" + prefix + "col>" + QByteArray::number(qulonglong(p.col)) + "</" + prefix + "col><" + prefix + "colOff>" + QByteArray::number(qlonglong(p.colOff)) + "</" + prefix + "colOff><" + prefix + "row>" +
               QByteArray::number(qulonglong(p.row)) + "</" + prefix + "row><" + prefix + "rowOff>" + QByteArray::number(qlonglong(p.rowOff)) + "</" + prefix + "rowOff></" + prefix + tag + ">";
    };
    for (const auto &[ordinal, anchor] : anchors) {
        if (ordinal < 0 || size_t(ordinal) >= children.size() || anchor.kind != AnchorKind::TwoCell) continue;
        const qsizetype from0 = children[size_t(ordinal)].first, to0 = children[size_t(ordinal)].second;
        if (from0 < copied) continue;
        // the first anchor of the child (a two-cell, one-cell, or absolute one); a stand-in pair (a slicer's frame and its fallback shape) has one in each branch, and both are written
        Tag t;
        qsizetype pos = from0;
        std::vector<Tag> opens;
        bool pair = false, first = true;
        while (xmlscan::nextTag(xml, pos, &t) && t.start < to0) {
            pos = t.end;
            if (t.closing) continue;
            if (first) pair = t.local == "AlternateContent";
            first = false;
            if (t.local == "twoCellAnchor" || t.local == "oneCellAnchor" || t.local == "absoluteAnchor") {
                opens.push_back(t);
                if (!pair) break;
                const qsizetype end = elementEnd(xml, t);
                if (end < 0) break;
                pos = end;
            }
        }
        for (const Tag &open : opens) {
        const qsizetype anchorEnd = elementEnd(xml, open);
        if (anchorEnd < 0) continue;
        const QByteArray prefix(xmlscan::prefixOf(open.name).data(), xmlscan::prefixOf(open.name).size());
        // what the anchor holds besides its places (the object, its client data...) is kept as it is; the places are written again
        QByteArray kept;
        qsizetype keepFrom = open.end, closeStart = anchorEnd;
        if (!open.selfClosing) {
            int depth = 1;
            Tag c;
            qsizetype at = open.end;
            qsizetype childStart = -1;
            while (xmlscan::nextTag(xml, at, &c) && c.start < anchorEnd) {
                at = c.end;
                if (c.closing) {
                    if (--depth == 0) {
                        closeStart = c.start;
                        break;
                    }
                    if (depth == 1 && childStart >= 0) {
                        const QByteArrayView l = c.local;
                        if (l == "from" || l == "to" || l == "pos" || l == "ext") {
                            kept += xml.mid(keepFrom, childStart - keepFrom);
                            keepFrom = c.end;
                        }
                        childStart = -1;
                    }
                    continue;
                }
                if (depth == 1) {
                    childStart = c.start;
                    const QByteArrayView l = c.local;
                    if (c.selfClosing && (l == "from" || l == "to" || l == "pos" || l == "ext")) {
                        kept += xml.mid(keepFrom, c.start - keepFrom);
                        keepFrom = c.end;
                        childStart = -1;
                    }
                }
                if (!c.selfClosing) ++depth;
            }
            kept += xml.mid(keepFrom, closeStart - keepFrom);
        }
        QByteArray tag = xml.mid(open.start, open.end - open.start);
        const bool selfClosed = open.selfClosing;
        if (selfClosed) {
            tag.chop(2);
            tag += ">";
        }
        // the element is a two-cell anchor, with what it does when cells change as `anchor` says
        const QByteArray oldName(open.name);
        const QByteArray newName = prefix + "twoCellAnchor";
        tag.replace(0, 1 + oldName.size(), "<" + newName);
        qsizetype vs = 0, ve = 0;
        if (xmlscan::attributeValue(tag, "editAs", &vs, &ve)) {
            // (the attribute and the space before it)
            qsizetype from = vs;
            while (from > 0 && tag[from - 1] != ' ' && tag[from - 1] != '\n' && tag[from - 1] != '\t' && tag[from - 1] != '\r') --from;
            while (from > 0 && (tag[from - 1] == ' ' || tag[from - 1] == '\n' || tag[from - 1] == '\t' || tag[from - 1] == '\r')) --from;
            tag.remove(from, ve + 1 - from);
        }
        if (anchor.editAs != AnchorKind::TwoCell) {
            const qsizetype at = tag.size() - 1;
            tag.insert(at, anchor.editAs == AnchorKind::OneCell ? " editAs=\"oneCell\"" : " editAs=\"absolute\"");
        }
        result += xml.mid(copied, open.start - copied) + tag + point(prefix, "from", anchor.from) + point(prefix, "to", anchor.to) + kept + "</" + newName + ">";
        copied = anchorEnd;
        }
    }
    if (copied == 0 && result.isEmpty()) return true;
    result += xml.mid(copied);
    *out = result;
    *changed = *out != xml;
    return true;
}

QStringList chartPartRefs(const QByteArray &xml)
{
    QStringList out;
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing || t.selfClosing || t.local != "f") continue;
        Tag close;
        if (!xmlscan::nextTag(xml, t.end, &close) || !close.closing || close.local != "f") continue;
        const QString ref = xmlscan::unescape(QByteArrayView(xml).sliced(t.end, close.start - t.end)).trimmed();
        if (!ref.isEmpty() && out.size() < 100000) out << ref;
        pos = close.end;
    }
    return out;
}

namespace {

// What a cache holds: its points by place, and how many places it says it has.
struct CacheContent {
    qint64 count = -1;
    std::map<qint64, QString> points;
    QString format;
};

// The cache element at [from, to) of the part: its points.
CacheContent readCache(const QByteArray &xml, qsizetype from, qsizetype to)
{
    CacheContent c;
    Tag t;
    qsizetype pos = from;
    qint64 idx = -1;
    bool inV = false, inFormat = false;
    qsizetype textStart = 0;
    while (xmlscan::nextTag(xml, pos, &t) && t.start < to) {
        pos = t.end;
        const QByteArrayView whole = QByteArrayView(xml).sliced(t.start, t.end - t.start);
        if (t.local == "ptCount" && !t.closing) {
            bool found = false;
            const qint64 n = xmlscan::attribute(whole, "val", &found).toLongLong();
            c.count = found ? n : -1;
        } else if (t.local == "pt" && !t.closing) {
            bool found = false;
            const qint64 n = xmlscan::attribute(whole, "idx", &found).toLongLong();
            idx = found ? n : -1;
        } else if (t.local == "v") {
            if (!t.closing) {
                inV = true;
                textStart = t.end;
            } else if (inV) {
                if (idx >= 0) c.points[idx] = xmlscan::unescape(QByteArrayView(xml).sliced(textStart, t.start - textStart));
                inV = false;
            }
        } else if (t.local == "formatCode") {
            if (!t.closing) {
                inFormat = true;
                textStart = t.end;
            } else if (inFormat) {
                c.format = xmlscan::unescape(QByteArrayView(xml).sliced(textStart, t.start - textStart));
                inFormat = false;
            }
        }
    }
    return c;
}

QString numberText(double v) { return QLocale::c().toString(v, 'g', QLocale::FloatingPointShortest); }

bool sameNumberText(const QString &a, const QString &b)
{
    bool okA = false, okB = false;
    const double x = a.toDouble(&okA), y = b.toDouble(&okB);
    if (!okA || !okB) return a == b;
    return x == y || std::abs(x - y) <= 1e-15 * std::max(std::abs(x), std::abs(y));
}

// Where the parts of a reference element are in the part: its formula's text, its cache, and its end.
struct RefPlace {
    qsizetype fText0 = -1, fText1 = -1, fEnd = -1;
    qsizetype cache0 = -1, cache1 = -1;
    qsizetype end = -1;
};

bool scanRef(const QByteArray &xml, const Tag &open, bool numeric, RefPlace *r)
{
    const QByteArrayView cacheName = numeric ? "numCache" : "strCache";
    int depth = 1;
    qsizetype pos = open.end;
    bool inF = false;
    Tag u;
    while (xmlscan::nextTag(xml, pos, &u)) {
        pos = u.end;
        if (u.closing) {
            --depth;
            if (depth == 1 && u.local == cacheName && r->cache0 >= 0 && r->cache1 < 0) r->cache1 = u.end;
            if (depth == 1 && inF && u.local == "f") {
                r->fText1 = u.start;
                r->fEnd = u.end;
                inF = false;
            }
            if (depth == 0) {
                r->end = u.end;
                return true;
            }
        } else {
            if (depth == 1 && u.local == "f" && !u.selfClosing && r->fText0 < 0) {
                inF = true;
                r->fText0 = u.end;
            }
            if (depth == 1 && u.local == cacheName && r->cache0 < 0) {
                r->cache0 = u.start;
                if (u.selfClosing) r->cache1 = u.end;
            }
            if (!u.selfClosing) ++depth;
        }
    }
    return false;
}

} // namespace

bool refreshChartCaches(const QByteArray &xml, const ChartCaches &caches, QByteArray *out, bool *changed)
{
    *out = xml;
    *changed = false;
    if (caches.empty()) return true;
    QByteArray result;
    qsizetype copied = 0, pos = 0;
    bool any = false;
    Tag t;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing || t.selfClosing || (t.local != "numRef" && t.local != "strRef")) continue;
        const bool numeric = t.local == "numRef";
        RefPlace r;
        if (!scanRef(xml, t, numeric, &r)) break;
        pos = r.end;
        if (r.fText0 < 0 || r.fText1 < 0) continue;
        const QString ref = xmlscan::unescape(QByteArrayView(xml).sliced(r.fText0, r.fText1 - r.fText0)).trimmed();
        const auto wanted = caches.find(ref);
        if (wanted == caches.end()) continue;
        const ChartRefData &data = wanted->second;
        // what the cells hold, as a cache holds it
        std::map<qint64, QString> points;
        for (qint64 i = 0; i < data.points.size(); ++i) {
            const ChartPoint &c = data.points[int(i)];
            if (c.empty) continue;
            if (numeric) {
                if (c.isNumber) points[i] = numberText(c.number);
            } else if (!c.text.isEmpty()) {
                points[i] = c.text;
            }
        }
        const bool haveCache = r.cache0 >= 0 && r.cache1 > r.cache0;
        CacheContent old;
        if (haveCache) {
            old = readCache(xml, r.cache0, r.cache1);
            if (old.count == qint64(data.points.size()) && old.points.size() == points.size()) {
                bool same = true;
                for (const auto &[i, text] : points) {
                    const auto it = old.points.find(i);
                    if (it == old.points.end() || (numeric ? !sameNumberText(it->second, text) : it->second != text)) {
                        same = false;
                        break;
                    }
                }
                if (same) continue;
            }
        }
        // the cache made again, with the prefix the reference is written with
        const QByteArrayView prefix = xmlscan::prefixOf(t.name);
        const QByteArray pre(prefix.data(), prefix.size());
        const QByteArray name = pre + (numeric ? "numCache" : "strCache");
        QByteArray fresh = "<" + name + ">";
        if (numeric) fresh += "<" + pre + "formatCode>" + xmlscan::escapeText(old.format.isEmpty() ? QStringLiteral("General") : old.format) + "</" + pre + "formatCode>";
        fresh += "<" + pre + "ptCount val=\"" + QByteArray::number(qint64(data.points.size())) + "\"/>";
        for (const auto &[i, text] : points) fresh += "<" + pre + "pt idx=\"" + QByteArray::number(i) + "\"><" + pre + "v>" + xmlscan::escapeText(text) + "</" + pre + "v></" + pre + "pt>";
        fresh += "</" + name + ">";
        if (haveCache) {
            result += xml.mid(copied, r.cache0 - copied) + fresh;
            copied = r.cache1;
        } else {
            result += xml.mid(copied, r.fEnd - copied) + fresh;
            copied = r.fEnd;
        }
        any = true;
    }
    if (!any) return true;
    result += xml.mid(copied);
    *out = result;
    *changed = *out != xml;
    return true;
}

} // namespace jp::office::sheet
