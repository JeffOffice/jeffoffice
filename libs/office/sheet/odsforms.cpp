#include "sheet/odsforms.h"

#include "sheet/cellref.h"
#include "sheet/odsformula.h"

#include <QCoreApplication>
#include <QSet>

#include <algorithm>

namespace jp::office::sheet {

namespace {

constexpr double kEmuPerPoint = 12700;

// The form elements a person sees as controls: the kind the model holds for each (held), and the words that name a kind it does not.
struct Kind {
    const char *element;
    ControlKind kind;
    bool held;
    const char *word;
};
const Kind kKinds[] = {
    {"button", ControlKind::Button, true, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "buttons")},
    {"checkbox", ControlKind::CheckBox, true, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "check boxes")},
    {"radio", ControlKind::Radio, false, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "option buttons")},
    {"listbox", ControlKind::List, false, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "list boxes")},
    {"combobox", ControlKind::Drop, false, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "combo boxes")},
    {"value-range", ControlKind::Scroll, false, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "spin buttons and scroll bars")},
    {"fixed-text", ControlKind::Label, false, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "labels")},
    {"frame", ControlKind::GroupBox, false, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "group boxes")},
};

// The part of an address before its first ':' that is not in quotes, and the rest.
void splitRange(const QString &text, QString *first, QString *second)
{
    bool quoted = false;
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text[i] == QLatin1Char('\'')) quoted = !quoted;
        else if (text[i] == QLatin1Char(':') && !quoted) {
            *first = text.left(i);
            *second = text.mid(i + 1);
            return;
        }
    }
    *first = text;
    second->clear();
}

// One cell of an address: the sheet's name (empty for none) and the cell.
bool oneCell(QString text, QString *sheet, quint32 *row, quint32 *col)
{
    text = text.trimmed();
    if (text.startsWith(QLatin1Char('$'))) text.remove(0, 1);
    sheet->clear();
    qsizetype dot = -1;
    if (text.startsWith(QLatin1Char('\''))) {
        qsizetype i = 1;
        for (; i < text.size(); ++i) {
            if (text[i] != QLatin1Char('\'')) continue;
            if (i + 1 < text.size() && text[i + 1] == QLatin1Char('\'')) {
                *sheet += QLatin1Char('\'');
                ++i;
            } else break;
        }
        if (i + 1 >= text.size() || text[i + 1] != QLatin1Char('.')) return false;
        dot = i + 1;
    } else {
        dot = text.indexOf(QLatin1Char('.'));
        if (dot >= 0) *sheet = text.left(dot);
    }
    return odfCellOf(dot >= 0 ? text.mid(dot + 1) : text, row, col);
}

QString quotedSheet(const QString &name)
{
    bool plain = !name.isEmpty();
    for (const QChar c : name) plain = plain && (c.isLetterOrNumber() || c == QLatin1Char('_'));
    if (plain && !name[0].isDigit()) return name;
    QString q = name;
    q.replace(QLatin1Char('\''), QStringLiteral("''"));
    return QLatin1Char('\'') + q + QLatin1Char('\'');
}

QString cellText(quint32 row, quint32 col) { return QLatin1Char('$') + columnName(col) + QLatin1Char('$') + QString::number(row + 1); }

} // namespace

bool odsControlHeld(QStringView element)
{
    for (const Kind &k : kKinds)
        if (element == QLatin1String(k.element)) return k.held;
    return false;
}

QString odsControlKindName(QStringView element)
{
    using QL = QLatin1String;
    for (const Kind &k : kKinds)
        if (element == QL(k.element)) return k.held ? QString() : QCoreApplication::translate("jp::office::sheet::Ods", k.word);
    if (element == QL("text") || element == QL("textarea") || element == QL("password")) return QCoreApplication::translate("jp::office::sheet::Ods", "text boxes");
    if (element == QL("formatted-text") || element == QL("number") || element == QL("date") || element == QL("time")) return QCoreApplication::translate("jp::office::sheet::Ods", "entry fields");
    if (element == QL("file") || element == QL("image") || element == QL("image-frame") || element == QL("grid") || element == QL("generic-control"))
        return QCoreApplication::translate("jp::office::sheet::Ods", "file, picture, and table controls");
    return QString();   // (no control a person sees: a hidden value, a sub-form, a property)
}

QString odsControlRef(const QString &address, bool range, const QHash<QString, QString> &renames)
{
    QString a, b, sheet, other;
    splitRange(address, &a, &b);
    quint32 row = 0, col = 0, row2 = 0, col2 = 0;
    if (!oneCell(a, &sheet, &row, &col)) return QString();
    QString out = sheet.isEmpty() ? QString() : quotedSheet(renames.value(sheet, sheet)) + QLatin1Char('!');
    out += cellText(row, col);
    if (!range) return b.isEmpty() ? out : QString();
    if (!b.isEmpty()) {
        if (!oneCell(b, &other, &row2, &col2)) return QString();
        out += QLatin1Char(':') + cellText(row2, col2);
    }
    return out;
}

bool odsControlOf(QStringView element, const QHash<QString, QString> &a, const QHash<QString, QString> &renames, OdsControl *out, qint64 *unread, qint64 *cut, qint64 *labelChars)
{
    const Kind *found = nullptr;
    for (const Kind &k : kKinds)
        if (element == QLatin1String(k.element) && k.held) found = &k;
    if (!found) return false;
    OdsControl c;
    c.kind = found->kind;
    c.name = a.value(QStringLiteral("name"));
    c.prints = a.value(QStringLiteral("printable")) != QLatin1String("false");
    QString label = a.value(QStringLiteral("label"));
    if (label.size() > kMaxControlLabel) {
        label.truncate(kMaxControlLabel);
        ++*cut;
    }
    if (*labelChars + label.size() > kMaxControlLabelTotal) {
        label.clear();
        ++*cut;
    }
    *labelChars += label.size();
    c.label = label;
    if (a.contains(QStringLiteral("linked-cell"))) {
        c.link = odsControlRef(a.value(QStringLiteral("linked-cell")), false, renames);
        if (c.link.isEmpty()) ++*unread;
    }
    if (c.kind == ControlKind::CheckBox) {
        const QString state = a.contains(QStringLiteral("current-state")) ? a.value(QStringLiteral("current-state")) : a.value(QStringLiteral("state"));
        c.checked = state == QLatin1String("checked") ? 1 : state == QLatin1String("unknown") ? 2 : 0;
    }
    *out = c;
    return true;
}

QVector<FormControl> odsPlaceControls(const QVector<odsdraw::SheetShape> &shapes, const QHash<QString, OdsControl> &forms, const odsdraw::Grid &grid, QStringList *notKept)
{
    QVector<FormControl> out;
    QSet<QString> used;
    qint64 twice = 0, unplaced = 0;
    for (const odsdraw::SheetShape &s : shapes) {
        if (!s.node || s.node->name != QLatin1String("draw:control")) continue;
        const QString id = s.node->attrs.value(QStringLiteral("draw:control"));
        const auto form = forms.constFind(id);
        if (form == forms.constEnd()) continue;   // (a shape with no description: the notice of the document names it)
        if (used.contains(id)) {
            ++twice;
            continue;
        }
        used.insert(id);
        qint64 x = 0, y = 0, cx = 0, cy = 0;
        if (!odsdraw::lengthEmu(s.node->attrs.value(QStringLiteral("svg:width")), &cx) || !odsdraw::lengthEmu(s.node->attrs.value(QStringLiteral("svg:height")), &cy) || cx <= 0 || cy <= 0) {
            ++unplaced;
            continue;
        }
        odsdraw::lengthEmu(s.node->attrs.value(QStringLiteral("svg:x")), &x);
        odsdraw::lengthEmu(s.node->attrs.value(QStringLiteral("svg:y")), &y);
        if (s.inCell) {
            x += grid.columnStart(s.col);
            y += grid.rowStart(s.row);
        }
        FormControl c;
        c.kind = form->kind;
        c.shapeId = out.size() + 1;
        c.name = form->name;
        c.text = form->label;
        c.link = form->link;
        c.range = form->range;
        c.checked = form->checked;
        c.prints = form->prints;
        c.anchor.kind = AnchorKind::TwoCell;
        grid.columnAt(x, &c.anchor.from.col, &c.anchor.from.colOff);
        grid.rowAt(y, &c.anchor.from.row, &c.anchor.from.rowOff);
        grid.columnAt(x + cx, &c.anchor.to.col, &c.anchor.to.colOff);
        grid.rowAt(y + cy, &c.anchor.to.row, &c.anchor.to.rowOff);
        c.place = QRectF(double(x) / kEmuPerPoint, double(y) / kEmuPerPoint, double(cx) / kEmuPerPoint, double(cy) / kEmuPerPoint);
        out.push_back(c);
    }
    if (used.size() < forms.size()) *notKept << QCoreApplication::translate("jp::office::sheet::Ods", "form controls that no shape places on the sheet");
    if (twice > 0) *notKept << QCoreApplication::translate("jp::office::sheet::Ods", "form controls that a second shape names (shown once)");
    if (unplaced > 0) *notKept << QCoreApplication::translate("jp::office::sheet::Ods", "form controls whose shape has no size");
    return out;
}

} // namespace jp::office::sheet
