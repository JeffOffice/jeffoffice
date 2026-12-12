#include "app/textoptions.h"
#include "app/editor.h"

#include "core/textdirection.h"

#include <QCoreApplication>

#include <algorithm>

namespace jp {

namespace {

constexpr int kMostBoxColumns = 63;   // a text box's columns (a page layout's own limit); a shape's are the file format's 16
constexpr double kUsualColumnSpace = 18;   // points: the space between columns a box that had none starts with

} // namespace

QVector<Item *> textOptionTargets(Editor *ed)
{
    QVector<Item *> out;
    if (ed->isEditingText()) {
        if (Item *it = ed->doc()->item(ed->textTarget().itemId); it && (it->type() == ItemType::Text || it->type() == ItemType::Shape)) out << it;
        return out;
    }
    for (Item *it : ed->selectedItems())
        if (it->type() == ItemType::Text || it->type() == ItemType::Shape) out << it;
    return out;
}

office::TextBodyOptions textOptionsOf(const Item &it, bool bestFit)
{
    office::TextBodyOptions o;
    o.fit = office::TextBodyOptions::Fit(std::clamp(Editor::textFitOf(it, bestFit), 0, 3));
    if (it.type() == ItemType::Text) {
        const auto &t = static_cast<const TextItem &>(it);
        o.anchor = int(t.valign);
        o.wrap = !t.noWrap;
        o.insets = t.insets;
        o.columns = t.columns;
        o.columnSpacing = t.columnGap;
        o.centerBlock = t.centerBlock;
        o.direction = t.vertical ? (t.turnedBack ? 2 : 1) : 0;
    } else if (it.type() == ItemType::Shape) {
        const auto &s = static_cast<const ShapeItem &>(it);
        o.anchor = int(s.valign);
        o.wrap = !s.noWrap;
        o.insets = s.insets;
        o.columns = s.columns;
        o.columnSpacing = s.columnGap;
        o.centerBlock = s.centerBlock;
        o.direction = s.vertical ? (s.turnedBack ? 2 : 1) : 0;
    }
    // (a box with one column and no space between columns starts with the usual space, for the person who asks for more)
    if (o.columns <= 1 && o.columnSpacing <= 0) o.columnSpacing = kUsualColumnSpace;
    return o;
}

// What a text box or shape can take (the words of a shape are shrunk wherever the page's policy says so, as a text box's are; Best Fit is JeffPub's, for both).
static bool takesFit(const Editor *ed, const Item &it, int fit, bool bestFit)
{
    if (it.type() == ItemType::Text) return fit != 3 || bestFit;
    if (it.type() != ItemType::Shape) return false;
    return fit == 0 || fit == 2 || (fit == 1 && ed->doc()->shapesShrinkWords()) || (fit == 3 && bestFit && ed->doc()->shapesShrinkWords());
}

TextOptionsAbilities textOptionsAbilitiesFor(Editor *ed, const QVector<Item *> &boxes, bool bestFit)
{
    // A choice works when it works for at least one of the boxes picked, and is made for those (the others are left as they are).
    TextOptionsAbilities can;
    bool texts = false, shapes = false, best = false;
    for (const Item *it : boxes) {
        texts = texts || it->type() == ItemType::Text;
        shapes = shapes || it->type() == ItemType::Shape;
        best = best || takesFit(ed, *it, 3, bestFit);
    }
    can.shrink = TextOptionsWhy::None;
    can.grow = TextOptionsWhy::None;
    can.best = best ? TextOptionsWhy::None : TextOptionsWhy::BestFitPubOnly;
    can.direction = TextOptionsWhy::None;
    can.centerBlock = TextOptionsWhy::None;
    can.maxColumns = texts || !shapes ? kMostBoxColumns : office::kMaxBodyColumns;
    return can;
}

TextFitChoices textFitChoicesFor(Editor *ed, const QVector<Item *> &boxes, bool bestFit)
{
    TextFitChoices c;
    int current = -2;
    for (const Item *it : boxes) {
        for (int fit = 0; fit < 4; ++fit) c.can[fit] = c.can[fit] || takesFit(ed, *it, fit, bestFit);
        const int how = Editor::textFitOf(*it, bestFit);
        current = current == -2 || current == how ? how : -1;
    }
    c.current = current == -2 ? -1 : current;
    return c;
}

bool setTextFitOf(Editor *ed, const QVector<Item *> &boxes, int fit, bool bestFit)
{
    bool any = false;
    for (const Item *it : boxes) any = any || (takesFit(ed, *it, fit, bestFit) && Editor::textFitOf(*it, bestFit) != fit);
    if (!any) return false;
    ed->change(QCoreApplication::translate("jp::TextOptions", "Text Fit"), [&] {
        for (Item *it : boxes)
            if (takesFit(ed, *it, fit, bestFit) && Editor::textFitOf(*it, bestFit) != fit) ed->setTextFit(*it, fit);
    });
    return true;
}

QMenu *addTextFitMenu(QMenu *menu, Editor *ed, bool bestFit)
{
    const QVector<Item *> boxes = textOptionTargets(ed);
    if (boxes.isEmpty()) return nullptr;
    return addTextFitMenu(menu, textFitChoicesFor(ed, boxes, bestFit), [ed, bestFit](int fit) { setTextFitOf(ed, textOptionTargets(ed), fit, bestFit); });
}

void applyTextOptions(Editor *ed, Item &it, const office::TextBodyOptions &was, const office::TextBodyOptions &want)
{
    if (it.type() != ItemType::Text && it.type() != ItemType::Shape) return;
    if (want.fit != was.fit && takesFit(ed, it, int(want.fit), true)) ed->setTextFit(it, int(want.fit));
    auto margins = [&](QMarginsF &m) {
        if (want.insets.left() != was.insets.left()) m.setLeft(want.insets.left());
        if (want.insets.top() != was.insets.top()) m.setTop(want.insets.top());
        if (want.insets.right() != was.insets.right()) m.setRight(want.insets.right());
        if (want.insets.bottom() != was.insets.bottom()) m.setBottom(want.insets.bottom());
    };
    // (the space between columns is kept only while there are columns; a box asking for them with none has the usual space)
    const int mostColumns = it.type() == ItemType::Text ? kMostBoxColumns : office::kMaxBodyColumns;
    auto columns = [&](int &n, double &gap) {
        if (want.columns != was.columns) n = std::clamp(want.columns, 1, mostColumns);
        if (want.columnSpacing != was.columnSpacing) gap = want.columnSpacing;
        else if (n > 1 && gap <= 0) gap = kUsualColumnSpace;
    };
    if (it.type() == ItemType::Text) {
        auto &t = static_cast<TextItem &>(it);
        if (want.anchor != was.anchor) t.valign = VAlign(std::clamp(want.anchor, 0, 2));
        if (want.centerBlock != was.centerBlock) t.centerBlock = want.centerBlock;
        if (want.wrap != was.wrap) t.noWrap = !want.wrap;
        if (want.direction != was.direction) t.setDirection(TextDirection(std::clamp(want.direction, 0, 2)));
        margins(t.insets);
        columns(t.columns, t.columnGap);
        if (t.autofit == TextItem::GrowBox) ed->autoGrowText(&t);
    } else {
        auto &s = static_cast<ShapeItem &>(it);
        if (want.anchor != was.anchor) s.valign = VAlign(std::clamp(want.anchor, 0, 2));
        if (want.centerBlock != was.centerBlock) s.centerBlock = want.centerBlock;
        if (want.wrap != was.wrap) s.noWrap = !want.wrap;
        if (want.direction != was.direction) s.setDirection(TextDirection(std::clamp(want.direction, 0, 2)));
        margins(s.insets);
        columns(s.columns, s.columnGap);
        if (s.growsBox) ed->autoGrowShape(&s);
    }
}

void setTextOptionsOf(Editor *ed, Item &it, bool bestFit, const std::function<void(office::TextBodyOptions &)> &edit)
{
    const office::TextBodyOptions was = textOptionsOf(it, bestFit);
    office::TextBodyOptions want = was;
    edit(want);
    applyTextOptions(ed, it, was, want);
}

void applyTextFit(Editor *ed, Item &it, int fit)
{
    if (takesFit(ed, it, fit, true)) ed->setTextFit(it, fit);
}

void changeTextOptions(Editor *ed, const QVector<Item *> &boxes, const QString &label, const std::function<void(office::TextBodyOptions &)> &edit)
{
    if (boxes.isEmpty()) return;
    ed->change(label, [&] {
        for (Item *it : boxes) {
            const office::TextBodyOptions was = textOptionsOf(*it);
            office::TextBodyOptions want = was;
            edit(want);
            applyTextOptions(ed, *it, was, want);
        }
    });
}

namespace {

// The options of `it` with each choice in `fields` taken from `want`.
office::TextBodyOptions withChoices(const office::TextBodyOptions &now, const office::TextBodyOptions &want, TextOptionFields fields)
{
    office::TextBodyOptions o = now;
    if (fields & FieldAnchor) o.anchor = want.anchor;
    if (fields & FieldCenterBlock) o.centerBlock = want.centerBlock;
    if (fields & FieldDirection) o.direction = want.direction;
    if (fields & FieldFit) o.fit = want.fit;
    if (fields & FieldWrap) o.wrap = want.wrap;
    if (fields & FieldMarginLeft) o.insets.setLeft(want.insets.left());
    if (fields & FieldMarginTop) o.insets.setTop(want.insets.top());
    if (fields & FieldMarginRight) o.insets.setRight(want.insets.right());
    if (fields & FieldMarginBottom) o.insets.setBottom(want.insets.bottom());
    if (fields & FieldColumns) o.columns = want.columns;
    if (fields & FieldColumnSpacing) o.columnSpacing = want.columnSpacing;
    return o;
}

// The choices on which the boxes do not all say the same.
TextOptionFields mixedAmong(const QVector<Item *> &boxes, bool bestFit)
{
    TextOptionFields mixed = 0;
    const office::TextBodyOptions first = textOptionsOf(*boxes.first(), bestFit);
    for (const Item *it : boxes) {
        const office::TextBodyOptions o = textOptionsOf(*it, bestFit);
        if (o.anchor != first.anchor) mixed |= FieldAnchor;
        if (o.centerBlock != first.centerBlock) mixed |= FieldCenterBlock;
        if (o.direction != first.direction) mixed |= FieldDirection;
        if (o.fit != first.fit) mixed |= FieldFit;
        if (o.wrap != first.wrap) mixed |= FieldWrap;
        if (o.insets.left() != first.insets.left()) mixed |= FieldMarginLeft;
        if (o.insets.top() != first.insets.top()) mixed |= FieldMarginTop;
        if (o.insets.right() != first.insets.right()) mixed |= FieldMarginRight;
        if (o.insets.bottom() != first.insets.bottom()) mixed |= FieldMarginBottom;
        if (o.columns != first.columns) mixed |= FieldColumns;
        if (o.columnSpacing != first.columnSpacing) mixed |= FieldColumnSpacing;
    }
    return mixed;
}

} // namespace

bool editTextOptions(QWidget *parent, Editor *ed, bool bestFit)
{
    const QVector<Item *> boxes = textOptionTargets(ed);
    if (boxes.isEmpty()) return false;
    office::TextBodyOptions want = textOptionsOf(*boxes.first(), bestFit);
    TextOptionFields touched = 0;
    if (!textOptionsDialog(parent, &want, textOptionsAbilitiesFor(ed, boxes, bestFit), mixedAmong(boxes, bestFit), &touched)) return false;
    // A choice the person set goes to every box, even where it is what the first box has; the rest of each box stays as it was. Nothing that changes no box is a step.
    bool any = false;
    for (const Item *it : boxes) {
        const office::TextBodyOptions was = textOptionsOf(*it, bestFit);
        const office::TextBodyOptions to = withChoices(was, want, touched);
        if (!(to == was) || to.direction != was.direction || to.centerBlock != was.centerBlock) any = true;
    }
    if (!any) return false;
    ed->change(QCoreApplication::translate("jp::TextOptions", "Text Options"), [&] {
        for (Item *it : boxes) {
            const office::TextBodyOptions was = textOptionsOf(*it, bestFit);
            applyTextOptions(ed, *it, was, withChoices(was, want, touched));
        }
    });
    return true;
}

} // namespace jp
