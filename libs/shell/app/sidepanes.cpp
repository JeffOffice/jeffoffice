#include "app/sidepanes.h"

#include <QSplitter>
#include <QWidget>
#include <algorithm>

namespace jp {

namespace {

// One round of taking: the width the page lacks, from the last pane first. False when it lacks none.
bool takeFromPanes(QSplitter *split, int at, int least)
{
    QList<int> sizes = split->sizes();
    // (the dividers take a little of what the sizes say, so they are counted in)
    int lack = least + split->handleWidth() * split->count() - sizes.value(at);
    if (at < 0 || at >= sizes.size() || lack <= 0) return false;
    for (int i = int(sizes.size()) - 1; i >= 0 && lack > 0; --i) {
        const QWidget *w = split->widget(i);
        if (i == at || !w->isVisibleTo(split)) continue;
        const int spare = sizes[i] - std::max(w->minimumSizeHint().width(), w->minimumWidth());
        const int take = std::min(std::max(spare, 0), lack);
        sizes[i] -= take;
        sizes[at] += take;
        lack -= take;
    }
    split->setSizes(sizes);
    return true;
}

} // namespace

namespace {

int leastWidthOf(const QWidget *w) { return std::max(w->minimumSizeHint().width(), w->minimumWidth()); }

// What the splitter lacks for its visible widgets at their least widths, the page at `least`, leaving out the widgets in `shut`.
int lackingWithout(const QSplitter *split, const QWidget *page, int least, const QList<QWidget *> &shut)
{
    int need = 0, shown = 0;
    for (int i = 0; i < split->count(); ++i) {
        const QWidget *w = split->widget(i);
        if (!w->isVisibleTo(split) || shut.contains(const_cast<QWidget *>(w))) continue;
        need += w == page ? least : leastWidthOf(w);
        ++shown;
    }
    return need + split->handleWidth() * std::max(shown - 1, 0) - split->width();
}

} // namespace

int widthLacking(const QSplitter *split, const QWidget *page, int least) { return lackingWithout(split, page, least, {}); }

QList<QWidget *> panesToShut(const QSplitter *split, const QWidget *page, const QWidget *opened, const QList<QWidget *> &earlier, int least)
{
    QList<QWidget *> shut;
    for (QWidget *w : earlier) {
        if (lackingWithout(split, page, least, shut) <= 0) break;
        if (w != opened && w != page && w->isVisibleTo(split)) shut << w;
    }
    return shut;
}

void keepRoomForPage(QSplitter *split, QWidget *page, int least)
{
    // (the splitter fits what it is given to the panes' own least widths, so what it holds after is looked at again, a few times)
    const int at = split->indexOf(page);
    for (int pass = 0; pass < 3; ++pass) {
        const QList<int> before = split->sizes();
        if (!takeFromPanes(split, at, least) || split->sizes() == before) return;
    }
}

} // namespace jp
