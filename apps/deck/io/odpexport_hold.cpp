#include "io/heldsave.h"

#include "core/animation.h"
#include "core/items.h"
#include "io/odpexport_p.h"
#include "io/odpimport.h"

#include <QCoreApplication>
#include <QHash>
#include <QSet>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <algorithm>

namespace jp::deck {

namespace {

qint64 lettersOf(const QTextDocument &d) { return d.characterCount() - d.blockCount(); }

// What the reader of this kind of file takes of one table, in its own order: the rows and columns, then as many rows as the cells go to.
struct TableCut {
    int rows = 0, cols = 0;
    bool smaller = false;
};

TableCut cutOf(const TableItem &t, const OdpLimits &lim)
{
    TableCut cut{std::min(t.rows, lim.tableSide), std::min(t.cols, lim.tableSide), false};
    if (qint64(cut.rows) * cut.cols > lim.tableCells) cut.rows = int(std::max<qint64>(1, lim.tableCells / cut.cols));
    cut.smaller = cut.rows < t.rows || cut.cols < t.cols;
    return cut;
}

void shrinkTable(TableItem &t, int rows, int cols)
{
    QVector<TableCell> kept;
    kept.reserve(rows * cols);
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            TableCell cell = t.cell(r, c);
            cell.colSpan = std::min(cell.colSpan, cols - c);
            cell.rowSpan = std::min(cell.rowSpan, rows - r);
            kept.push_back(cell);
        }
    t.cells = kept;
    t.colW.resize(cols);
    t.rowH.resize(rows);
    t.rows = rows;
    t.cols = cols;
    t.syncRect();
}

// Takes from a story what is past `paragraphs` and `letters`; whether it took any.
bool cutStory(QTextDocument &d, int paragraphs, qint64 letters)
{
    bool cut = false;
    auto dropFrom = [&](int position) {
        QTextCursor cursor(&d);
        cursor.setPosition(position);
        cursor.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);
        cursor.removeSelectedText();
        cut = true;
    };
    if (d.blockCount() > paragraphs) {
        const QTextBlock last = d.findBlockByNumber(std::max(0, paragraphs - 1));
        dropFrom(last.position() + last.length() - 1);
    }
    if (lettersOf(d) > letters) {
        qint64 seen = 0;
        for (QTextBlock b = d.begin(); b.isValid(); b = b.next()) {
            const qint64 here = b.length() - 1;
            if (seen + here > letters) {
                dropFrom(b.position() + int(letters - seen));
                break;
            }
            seen += here;
        }
    }
    return cut;
}

// The draw elements the writer makes of an object, which the reader counts one each (a group's own and its children's; a group with no children, and a table with no cells, are not written).
// An object the writer leaves out for reasons of its own (a picture that can't be read) is counted, so that this errs toward saying more, never less.
qint64 elementsOf(const ItemPtr &it, int depth = 0)
{
    if (it->type() == ItemType::Table) {
        const auto &t = static_cast<const TableItem &>(*it);
        return t.rows > 0 && t.cols > 0 && t.cells.size() == t.rows * t.cols && t.colW.size() >= t.cols && t.rowH.size() >= t.rows ? 1 : 0;
    }
    if (it->type() != ItemType::Group) return 1;
    const auto &g = static_cast<const GroupItem &>(*it);
    if (g.children.empty() || depth >= 64) return 0;
    qint64 n = 1;
    for (const ItemPtr &child : g.children) n += elementsOf(child, depth + 1);
    return n;
}

qint64 effectsOf(const AnimSequence &seq)
{
    qint64 n = seq.effects.size();
    for (const TriggerSeq &t : seq.triggers) n += t.effects.size();
    return n;
}

bool isHolderItem(const ItemPtr &it) { return it->role.startsWith(QLatin1String("ph:")); }

qint64 elementsOfList(const ItemList &items)
{
    qint64 n = 0;
    for (const ItemPtr &it : items) n += elementsOf(it);
    return n;
}

// The draw elements the writer puts on a master page: a slide master's objects, or a layout's own with the slide master's other than placeholders under them (as the writer does).
qint64 pageElements(const MasterPage *master, const MasterPage *layout)
{
    qint64 n = 0;
    if (master && (!layout || layout->showMasterItems))
        for (const ItemPtr &it : master->items)
            if (!isHolderItem(it) || !layout) n += elementsOf(it);
    if (layout) n += elementsOfList(layout->items);
    return n;
}

// The master pages the writer makes: the slide masters (one when there are none), then the layouts that have a page of their own.
struct WrittenPages {
    QVector<const MasterPage *> masters, layouts;
    qint64 count() const { return std::max<qsizetype>(1, masters.size()) + layouts.size(); }
};

WrittenPages writtenPagesOf(const Document &doc)
{
    WrittenPages w;
    for (const auto &m : doc.masters)
        if (isSlideMaster(*m)) w.masters << m.get();
    for (const auto &l : doc.masters)
        if (isLayout(*l) && odpw::layoutHasOwnPage(*l)) w.layouts << l.get();
    return w;
}

const MasterPage *masterOfLayout(const WrittenPages &w, const MasterPage &layout)
{
    for (const MasterPage *m : w.masters)
        if (m->id == layout.baseId) return m;
    return w.masters.isEmpty() ? nullptr : w.masters.first();
}

bool masterObjectsOver(const Document &doc, const OdpLimits &lim)
{
    const WrittenPages w = writtenPagesOf(doc);
    if (w.count() > lim.masters) return true;
    for (const MasterPage *m : w.masters)
        if (pageElements(m, nullptr) > lim.shapes) return true;
    for (const MasterPage *l : w.layouts)
        if (pageElements(masterOfLayout(w, *l), l) > lim.shapes) return true;
    return false;
}

// Keeps of a master page's objects what fits in `room` elements: the placeholders first, then the others, in their order; how many elements it left out.
qint64 cutToRoom(ItemList &items, qint64 room)
{
    QVector<bool> keep(items.size(), false);
    qint64 used = 0, left = 0;
    for (const bool holders : {true, false})
        for (qsizetype i = 0; i < items.size(); ++i) {
            if (isHolderItem(items[i]) != holders) continue;
            const qint64 n = elementsOf(items[i]);
            if (used + n > room) continue;
            used += n;
            keep[i] = true;
        }
    ItemList kept;
    for (qsizetype i = 0; i < items.size(); ++i) {
        if (keep[i]) kept.push_back(items[i]);
        else left += elementsOf(items[i]);
    }
    items = kept;
    return left;
}

} // namespace

std::unique_ptr<Document> holdToOdpReader(const Document &doc, QStringList *told)
{
    const OdpLimits &lim = odpLimits();
    // What is past a limit is found first, without a copy (a presentation under all of them is written as it is).
    bool over = int(doc.pages.size()) > lim.slides;
    for (const auto &page : doc.pages) {
        if (over) break;
        qint64 objects = 0;
        for (const ItemPtr &it : page->items) objects += elementsOf(it);
        walkItems(page->items, [&](const ItemPtr &it) {
            if (it->type() != ItemType::Table) return;
            const auto &t = static_cast<const TableItem &>(*it);
            over = over || cutOf(t, lim).smaller;
            qint64 chars = 0;
            for (const TableCell &cell : t.cells)
                if (const QTextDocument *d = cell.covered || cell.storyId.isEmpty() ? nullptr : doc.storyDoc(cell.storyId)) chars += lettersOf(*d);
            over = over || chars > lim.tableChars;
        });
        over = over || objects > lim.shapes || effectsOf(readAnimations(*page, &doc)) > lim.effects;
    }
    over = over || masterObjectsOver(doc, lim);
    if (!over)
        for (const QString &id : doc.storiesInUse()) {
            const QTextDocument *d = doc.storyDoc(id);
            over = over || (d && (d->blockCount() > lim.paragraphs || lettersOf(*d) > lim.letters));
        }
    if (!over) return nullptr;

    std::unique_ptr<Document> copy = heldCopyOf(doc);
    QStringList said;
    // Slides: the first of them, as a .pptx save's parts are.
    if (int(copy->pages.size()) > lim.slides) {
        copy->pages.resize(lim.slides);
        said << QCoreApplication::translate("OdpExport", "This kind of file keeps up to %1 slides, so the slides after slide %2 are left out.").arg(countText(lim.slides), countText(lim.slides));
        said += showsTold(doc, *copy);
        if (const int links = dropLinksPastSlides(*copy)) said << droppedLinksTold(links);
    }
    // Master pages: the first of them (a layout with a page of its own is one), and no more objects on each than the reader takes. A slide on one that is left out stands on one that is kept.
    qint64 pagesLeft = 0, masterObjectsLeft = 0;
    {
        const WrittenPages w = writtenPagesOf(*copy);
        QHash<QString, QString> fallback;
        QSet<const MasterPage *> gone;
        QVector<const MasterPage *> keptMasters = w.masters.mid(0, lim.masters), keptLayouts;
        const QString first = keptMasters.isEmpty() ? QString() : keptMasters.first()->id;
        QSet<QString> keptIds;
        for (const MasterPage *m : keptMasters) keptIds.insert(m->id);
        for (const MasterPage *m : w.masters)
            if (!keptIds.contains(m->id)) gone.insert(m), fallback.insert(m->id, first), ++pagesLeft;
        qint64 room = lim.masters - std::max<qsizetype>(1, keptMasters.size());
        for (const MasterPage *l : w.layouts) {
            const MasterPage *base = masterOfLayout(w, *l);
            const bool baseKept = !base || !gone.contains(base);
            if (baseKept && room > 0) {
                keptLayouts << l;
                --room;
                continue;
            }
            gone.insert(l);
            fallback.insert(l->id, baseKept ? l->baseId : first);
            ++pagesLeft;
        }
        // (layouts of a slide master that is left out, with no page of their own, go with it)
        for (const auto &m : copy->masters)
            if (isLayout(*m) && !gone.contains(m.get()) && gone.contains(masterOfLayout(w, *m))) gone.insert(m.get()), fallback.insert(m->id, first);
        if (!gone.isEmpty()) {
            copy->masters.erase(std::remove_if(copy->masters.begin(), copy->masters.end(), [&](const std::shared_ptr<MasterPage> &m) { return gone.contains(m.get()); }), copy->masters.end());
            for (auto &page : copy->pages)
                if (fallback.contains(page->masterId)) page->masterId = fallback.value(page->masterId);
        }
        for (const auto &m : copy->masters)
            if (isSlideMaster(*m) && keptIds.contains(m->id)) masterObjectsLeft += cutToRoom(m->items, lim.shapes);
        for (const auto &m : copy->masters) {
            if (!isLayout(*m) || !keptLayouts.contains(m.get())) continue;
            qint64 decor = 0;
            if (m->showMasterItems)
                for (const auto &base : copy->masters)
                    if (isSlideMaster(*base) && base->id == m->baseId)
                        for (const ItemPtr &it : base->items) decor += isHolderItem(it) ? 0 : elementsOf(it);
            masterObjectsLeft += cutToRoom(m->items, std::max<qint64>(0, lim.shapes - decor));
        }
    }
    qint64 objectsLeft = 0, tablesCut = 0, tablesBare = 0, textsCut = 0, effectsLeft = 0;
    // Objects of a slide, in the order of the slide; a group is kept whole or not at all.
    for (auto &page : copy->pages) {
        qint64 total = 0;
        ItemList kept;
        for (const ItemPtr &it : page->items) {
            const qint64 n = elementsOf(it);
            if (total + n > lim.shapes) {
                objectsLeft += n;
                continue;
            }
            total += n;
            kept.push_back(it);
        }
        page->items = kept;
    }
    // Text: each story is read to its own paragraphs and letters.
    for (const QString &id : copy->storiesInUse())
        if (QTextDocument *d = copy->storyDoc(id)) textsCut += cutStory(*d, lim.paragraphs, lim.letters);
    // Tables, and then what their cells hold (the cells that do not fit in a table's letters are written empty).
    for (auto &page : copy->pages)
        walkItems(page->items, [&](const ItemPtr &it) {
            if (it->type() != ItemType::Table) return;
            auto &t = static_cast<TableItem &>(*it);
            const TableCut cut = cutOf(t, lim);
            if (cut.smaller) {
                shrinkTable(t, cut.rows, cut.cols);
                ++tablesCut;
            }
            qint64 chars = 0;
            bool bare = false;
            for (const TableCell &cell : t.cells) {
                QTextDocument *d = cell.covered || cell.storyId.isEmpty() ? nullptr : copy->storyDoc(cell.storyId);
                const qint64 here = d ? lettersOf(*d) : 0;
                if (chars + here <= lim.tableChars) {
                    chars += here;
                } else if (here > 0) {
                    d->clear();
                    bare = true;
                }
            }
            tablesBare += bare;
        });
    // Effects of a slide: the first of them, and of the groups a click on an object starts what is left.
    for (auto &page : copy->pages) {
        AnimSequence seq = readAnimations(*page, copy.get());
        const qint64 count = effectsOf(seq);
        if (count <= lim.effects) continue;
        qint64 room = lim.effects;
        seq.effects.resize(int(std::min<qint64>(room, seq.effects.size())));
        room -= seq.effects.size();
        for (TriggerSeq &t : seq.triggers) {
            t.effects.resize(int(std::min<qint64>(room, t.effects.size())));
            room -= t.effects.size();
        }
        seq.triggers.erase(std::remove_if(seq.triggers.begin(), seq.triggers.end(), [](const TriggerSeq &t) { return t.effects.isEmpty(); }), seq.triggers.end());
        effectsLeft += count - lim.effects;
        setAnimations(*copy, *page, seq);
    }
    if (pagesLeft > 0)
        said << QCoreApplication::translate("OdpExport", "This kind of file keeps up to %1 master pages, and a layout with a page of its own is one. Master pages and layouts left out: %2.").arg(countText(lim.masters), countText(pagesLeft));
    if (masterObjectsLeft > 0)
        said << QCoreApplication::translate("OdpExport", "Some master pages and layouts hold more objects than this kind of file keeps (%1 on a page). Objects left out: %2.").arg(countText(lim.shapes), countText(masterObjectsLeft));
    if (objectsLeft > 0)
        said << QCoreApplication::translate("OdpExport", "Some slides hold more objects than this kind of file keeps (%1 on a slide). Objects left out: %2.").arg(countText(lim.shapes), countText(objectsLeft));
    if (tablesCut > 0)
        said << QCoreApplication::translate("OdpExport", "Some tables are larger than this kind of file keeps (%1 rows or columns, and %2 cells). Tables saved smaller: %3.")
                    .arg(countText(lim.tableSide), countText(lim.tableCells), countText(tablesCut));
    if (tablesBare > 0)
        said << QCoreApplication::translate("OdpExport", "Some tables hold more text than this kind of file keeps (%1 letters in a table). Tables saved without the text of their last cells: %2.")
                    .arg(countText(lim.tableChars), countText(tablesBare));
    if (textsCut > 0)
        said << QCoreApplication::translate("OdpExport", "Some text holds more than this kind of file keeps in one place (%1 paragraphs and %2 letters). Pieces of text cut short: %3.")
                    .arg(countText(lim.paragraphs), countText(lim.letters), countText(textsCut));
    if (effectsLeft > 0)
        said << QCoreApplication::translate("OdpExport", "Some slides hold more animation effects than this kind of file keeps (%1 on a slide). Effects left out: %2.").arg(countText(lim.effects), countText(effectsLeft));
    if (told) *told += said;
    return copy;
}

} // namespace jp::deck
