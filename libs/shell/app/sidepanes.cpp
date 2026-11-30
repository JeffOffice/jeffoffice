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
