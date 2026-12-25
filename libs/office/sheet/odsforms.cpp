#include "sheet/odsforms.h"

#include "sheet/cellref.h"
#include "sheet/odsformula.h"

#include <QCoreApplication>
#include <QSet>

#include <algorithm>
#include <cmath>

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
    {"radio", ControlKind::Radio, true, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "option buttons")},
    {"listbox", ControlKind::List, true, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "list boxes")},
    {"combobox", ControlKind::Drop, true, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "combo boxes")},
    {"value-range", ControlKind::Scroll, true, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "spin buttons and scroll bars")},
    {"fixed-text", ControlKind::Label, true, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "labels")},
    {"frame", ControlKind::GroupBox, true, QT_TRANSLATE_NOOP("jp::office::sheet::Ods", "group boxes")},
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
            if (text[i] != QLatin1Char('\'')) {
                *sheet += text[i];
                continue;
            }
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

// A whole number from an attribute, kept to what a control may hold (as the .xlsx form's reader keeps it); `def` when there is none or it is no number.
int intOf(const QHash<QString, QString> &a, const char *name, int def)
{
    bool ok = false;
    const double d = a.value(QLatin1String(name)).trimmed().toDouble(&ok);
    return ok && std::isfinite(d) ? int(std::clamp(d, -1000000.0, 1000000.0)) : def;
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

bool odsControlOf(QStringView element, const QHash<QString, QString> &a, const QHash<QString, QString> &renames, OdsControl *out, qint64 *unread, qint64 *cut, qint64 *nameCut, qint64 *labelChars)
{
    const Kind *found = nullptr;
    for (const Kind &k : kKinds)
        if (element == QLatin1String(k.element) && k.held) found = &k;
    if (!found) return false;
    OdsControl c;
    c.kind = found->kind;
    QString name = a.value(QStringLiteral("name"));
    if (name.size() > kMaxControlName) {
        name.truncate(kMaxControlName);
        ++*nameCut;
    }
    if (*labelChars + name.size() > kMaxControlLabelTotal) {
        name.clear();
        ++*nameCut;
    }
    *labelChars += name.size();
    c.name = name;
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
    const QString element_ = element.toString();
    if (c.kind == ControlKind::Radio) c.checked = a.value(a.contains(QStringLiteral("current-selected")) ? QStringLiteral("current-selected") : QStringLiteral("selected")) == QLatin1String("true") ? 1 : 0;
    if (c.kind == ControlKind::List || c.kind == ControlKind::Drop) {
        if (a.contains(QStringLiteral("source-cell-range"))) {
            c.range = odsControlRef(a.value(QStringLiteral("source-cell-range")), true, renames);
            if (c.range.isEmpty()) ++*unread;
        }
        // (a list box that is a drop-down, and a combo box, are the drop-down the model has)
        if (element_ == QLatin1String("listbox")) c.kind = a.value(QStringLiteral("dropdown")) == QLatin1String("true") ? ControlKind::Drop : ControlKind::List;
        if (c.kind == ControlKind::List && a.value(QStringLiteral("multiple")) == QLatin1String("true")) c.selType = QStringLiteral("Multi");
    }
    if (element_ == QLatin1String("value-range")) {
        const QString impl = a.value(QStringLiteral("control-implementation"));
        c.kind = impl.contains(QLatin1String("SpinButton"), Qt::CaseInsensitive) ? ControlKind::Spin : ControlKind::Scroll;
        c.val = intOf(a, a.contains(QStringLiteral("current-value")) ? "current-value" : "value", 0);
        c.min = intOf(a, "min-value", 0);
        c.max = intOf(a, "max-value", 30000);
        c.inc = std::max(1, intOf(a, "step-size", 1));
        c.page = std::max(1, intOf(a, "page-step-size", 10));
        c.horizontal = a.value(QStringLiteral("orientation")) == QLatin1String("horizontal");
        c.val = std::clamp(c.val, std::min(c.min, c.max), std::max(c.min, c.max));
    }
    *out = c;
    return true;
}

QString odsControlAddress(const QString &ref)
{
    QString text = ref.trimmed();
    if (text.isEmpty()) return QString();
    QString sheet;
    qsizetype after = 0;
    bool hasSheet = false;
    if (text.startsWith(QLatin1Char('\''))) {
        qsizetype i = 1;
        for (; i < text.size(); ++i) {
            if (text[i] != QLatin1Char('\'')) {
                sheet += text[i];
                continue;
            }
            if (i + 1 < text.size() && text[i + 1] == QLatin1Char('\'')) {
                sheet += QLatin1Char('\'');
                ++i;
            } else break;
        }
        if (i + 1 >= text.size() || text[i + 1] != QLatin1Char('!')) return QString();
        after = i + 2;
        hasSheet = true;
    } else if (const qsizetype bang = text.indexOf(QLatin1Char('!')); bang >= 0) {
        sheet = text.left(bang);
        after = bang + 1;
        hasSheet = !sheet.isEmpty();
        if (!hasSheet) return QString();
    }
    QString first, second;
    splitRange(text.mid(after), &first, &second);
    quint32 row = 0, col = 0, row2 = 0, col2 = 0;
    if (!odfCellOf(first, &row, &col)) return QString();
    QString out = hasSheet ? QLatin1Char('$') + quotedSheet(sheet) : QString();
    out += QLatin1Char('.') + cellText(row, col);
    if (!second.isEmpty()) {
        if (!odfCellOf(second, &row2, &col2)) return QString();
        out += QStringLiteral(":.") + cellText(row2, col2);
    }
    return out;
}

namespace {

const char *elementOf(const FormControl &c)
{
    switch (c.kind) {
    case ControlKind::CheckBox: return "checkbox";
    case ControlKind::Radio: return "radio";
    case ControlKind::List:
    case ControlKind::Drop: return "listbox";
    case ControlKind::Spin:
    case ControlKind::Scroll: return "value-range";
    case ControlKind::GroupBox: return "frame";
    case ControlKind::Label: return "fixed-text";
    case ControlKind::Button: break;
    }
    return "button";
}

QString points(double pt) { return QString::number(pt, 'f', 6) + QStringLiteral("pt"); }

} // namespace

void odsControlsXml(const QVector<FormControl> &controls, qint64 firstNumber, QString (*esc)(const QString &), QString *forms, QString *shapes, qint64 *unplaced)
{
    forms->clear();
    shapes->clear();
    QString elements;
    for (qsizetype i = 0; i < controls.size(); ++i) {
        const FormControl &c = controls[i];
        const double w = c.place.width(), h = c.place.height();
        if (!(w > 0) || !(h > 0) || !std::isfinite(w) || !std::isfinite(h) || !std::isfinite(c.place.left()) || !std::isfinite(c.place.top())) {
            ++*unplaced;
            continue;
        }
        const QString id = QStringLiteral("control%1").arg(firstNumber + i);
        QString x = QStringLiteral("<form:") + QLatin1String(elementOf(c)) + QStringLiteral(" xml:id=\"") + id + QStringLiteral("\" form:id=\"") + id + QLatin1Char('"');
        if (!c.name.isEmpty()) x += QStringLiteral(" form:name=\"") + esc(c.name) + QLatin1Char('"');
        if (!c.prints) x += QStringLiteral(" form:printable=\"false\"");
        const bool pushed = c.kind == ControlKind::Button, captioned = pushed || c.kind == ControlKind::CheckBox || c.kind == ControlKind::Radio || c.kind == ControlKind::Label || c.kind == ControlKind::GroupBox;
        if (captioned && !c.text.isEmpty()) x += QStringLiteral(" form:label=\"") + esc(c.text) + QLatin1Char('"');
        if (pushed) x += QStringLiteral(" form:button-type=\"push\"");
        if (!c.link.isEmpty()) {
            const QString link = odsControlAddress(c.link);
            if (!link.isEmpty()) x += QStringLiteral(" form:linked-cell=\"") + esc(link) + QLatin1Char('"');
        }
        if (c.kind == ControlKind::CheckBox) {
            const QString state = c.checked == 1 ? QStringLiteral("checked") : c.checked == 2 ? QStringLiteral("unknown") : QStringLiteral("unchecked");
            if (c.checked == 2) x += QStringLiteral(" form:is-tristate=\"true\"");   // (section 19.281: the state "unknown" is only for a check box that has three)
            x += QStringLiteral(" form:current-state=\"") + state + QStringLiteral("\" form:state=\"") + state + QLatin1Char('"');
        }
        if (c.kind == ControlKind::Radio) {
            const QString on = c.checked == 1 ? QStringLiteral("true") : QStringLiteral("false");
            x += QStringLiteral(" form:current-selected=\"") + on + QStringLiteral("\" form:selected=\"") + on + QLatin1Char('"');
        }
        if (c.kind == ControlKind::List || c.kind == ControlKind::Drop) {
            if (!c.range.isEmpty()) {
                const QString range = odsControlAddress(c.range);
                if (!range.isEmpty()) x += QStringLiteral(" form:source-cell-range=\"") + esc(range) + QLatin1Char('"');
            }
            if (c.kind == ControlKind::Drop) x += QStringLiteral(" form:dropdown=\"true\"");
            else if (c.selType == QLatin1String("Multi")) x += QStringLiteral(" form:multiple=\"true\"");
        }
        if (c.kind == ControlKind::Spin || c.kind == ControlKind::Scroll) {
            x += c.kind == ControlKind::Spin ? QStringLiteral(" form:control-implementation=\"ooo:com.sun.star.form.component.SpinButton\"")
                                             : QStringLiteral(" form:control-implementation=\"ooo:com.sun.star.form.component.ScrollBar\"");
            x += QStringLiteral(" form:orientation=\"") + (c.horizontal ? QStringLiteral("horizontal") : QStringLiteral("vertical")) + QLatin1Char('"');
            x += QStringLiteral(" form:min-value=\"%1\" form:max-value=\"%2\" form:step-size=\"%3\" form:page-step-size=\"%4\" form:value=\"%5\" form:current-value=\"%5\"").arg(c.min).arg(c.max).arg(c.inc).arg(c.page).arg(c.val);
        }
        elements += x + QStringLiteral("/>");
        *shapes += QStringLiteral("<draw:control draw:control=\"") + id + QStringLiteral("\" svg:x=\"") + points(c.place.left()) + QStringLiteral("\" svg:y=\"") + points(c.place.top())
                   + QStringLiteral("\" svg:width=\"") + points(w) + QStringLiteral("\" svg:height=\"") + points(h) + QStringLiteral("\"/>");
    }
    if (!elements.isEmpty())
        *forms = QStringLiteral("<office:forms form:automatic-focus=\"false\" form:apply-design-mode=\"false\"><form:form form:name=\"Form\">") + elements + QStringLiteral("</form:form></office:forms>");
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
        // (a shape left of or above the sheet is put at its start, so that no place written is negative)
        x = std::max<qint64>(x, 0);
        y = std::max<qint64>(y, 0);
        FormControl c;
        c.kind = form->kind;
        c.shapeId = out.size() + 1;
        c.name = form->name;
        c.text = form->label;
        c.link = form->link;
        c.range = form->range;
        c.checked = form->checked;
        c.val = form->val;
        c.min = form->min;
        c.max = form->max;
        c.inc = form->inc;
        c.page = form->page;
        c.horizontal = form->horizontal;
        c.selType = form->selType;
        c.prints = form->prints;
        c.anchor.kind = AnchorKind::TwoCell;
        grid.columnAt(x, &c.anchor.from.col, &c.anchor.from.colOff);
        grid.rowAt(y, &c.anchor.from.row, &c.anchor.from.rowOff);
        grid.columnAt(x + cx, &c.anchor.to.col, &c.anchor.to.colOff);
        grid.rowAt(y + cy, &c.anchor.to.row, &c.anchor.to.rowOff);
        c.place = QRectF(double(x) / kEmuPerPoint, double(y) / kEmuPerPoint, double(cx) / kEmuPerPoint, double(cy) / kEmuPerPoint);
        out.push_back(c);
    }
    // (option buttons that share a name are a group, section 13.5.18: the first of each is where a group begins, as the .xlsx form says it)
    QString before;
    bool afterRadio = false;
    for (FormControl &c : out) {
        if (c.kind != ControlKind::Radio) continue;
        if (!c.name.isEmpty() && (!afterRadio || c.name != before)) c.firstButton = true;
        before = c.name;
        afterRadio = true;
    }
    if (used.size() < forms.size()) *notKept << QCoreApplication::translate("jp::office::sheet::Ods", "form controls that no shape places on the sheet");
    if (twice > 0) *notKept << QCoreApplication::translate("jp::office::sheet::Ods", "form controls that a second shape names (shown once)");
    if (unplaced > 0) *notKept << QCoreApplication::translate("jp::office::sheet::Ods", "form controls whose shape has no size");
    return out;
}

} // namespace jp::office::sheet
