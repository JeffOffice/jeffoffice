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
    }
    // (a box with one column and no space between columns starts with the usual space, for the person who asks for more)
    if (o.columns <= 1 && o.columnSpacing <= 0) o.columnSpacing = kUsualColumnSpace;
    return o;
}

TextOptionsAbilities textOptionsAbilitiesFor(Editor *ed, const QVector<Item *> &boxes, bool bestFit)
{
    TextOptionsAbilities can;
    can.shrink = TextOptionsWhy::None;
    can.grow = TextOptionsWhy::None;
    can.best = bestFit ? TextOptionsWhy::None : TextOptionsWhy::BestFitBoxesOnly;
    can.direction = TextOptionsWhy::None;
    can.centerBlock = TextOptionsWhy::None;
    can.maxColumns = kMostBoxColumns;
    for (const Item *it : boxes) {
        if (it->type() != ItemType::Shape) continue;
        // (a shape's words are shrunk where the page is a slide; the layout of a page keeps them as they are)
        if (!ed->doc()->slideText) can.shrink = TextOptionsWhy::ShapeNoShrink;
        can.best = TextOptionsWhy::BestFitBoxesOnly;
        can.direction = TextOptionsWhy::ShapeRunsAcross;
        can.maxColumns = std::min(can.maxColumns, office::kMaxBodyColumns);
    }
    return can;
}

void applyTextOptions(Editor *ed, Item &it, const office::TextBodyOptions &was, const office::TextBodyOptions &want)
{
    if (it.type() != ItemType::Text && it.type() != ItemType::Shape) return;
    if (want.fit != was.fit) ed->setTextFit(it, int(want.fit));
    auto margins = [&](QMarginsF &m) {
        if (want.insets.left() != was.insets.left()) m.setLeft(want.insets.left());
        if (want.insets.top() != was.insets.top()) m.setTop(want.insets.top());
        if (want.insets.right() != was.insets.right()) m.setRight(want.insets.right());
        if (want.insets.bottom() != was.insets.bottom()) m.setBottom(want.insets.bottom());
    };
    // (the space between columns is kept only while there are columns; a box asking for them with none has the usual space)
    auto columns = [&](int &n, double &gap) {
        if (want.columns != was.columns) n = std::clamp(want.columns, 1, kMostBoxColumns);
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
        margins(s.insets);
        columns(s.columns, s.columnGap);
        if (s.growsBox) ed->autoGrowShape(&s);
    }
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

bool editTextOptions(QWidget *parent, Editor *ed, bool bestFit)
{
    const QVector<Item *> boxes = textOptionTargets(ed);
    if (boxes.isEmpty()) return false;
    const office::TextBodyOptions was = textOptionsOf(*boxes.first(), bestFit);
    office::TextBodyOptions want = was;
    if (!textOptionsDialog(parent, &want, textOptionsAbilitiesFor(ed, boxes, bestFit))) return false;
    if (want == was && want.direction == was.direction && want.centerBlock == was.centerBlock) return false;
    ed->change(QCoreApplication::translate("jp::TextOptions", "Text Options"), [&] {
        for (Item *it : boxes) applyTextOptions(ed, *it, was, want);
    });
    return true;
}

} // namespace jp
