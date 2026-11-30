#pragma once
// Room for the page when panes stand beside it: a window with the Find pane and the Format pane open would leave the page a sliver, so the
// panes give up room (the last first, down to the least each can be) until the page has the width asked for, or they have no more to give.
// And a window too narrow to hold them all at their least widths and the page's least width holds the one just opened: the earlier ones are
// shut (the app shuts them its own way, so each opens again by its usual command).

#include "core/export.h"

#include <QList>

class QSplitter;
class QWidget;

namespace jp {

// The least width the page view keeps beside side panes.
constexpr int kLeastPageViewWidth = 320;

// The widths the page and the panes beside it (the splitter's visible widgets) lack to stand at their least widths in the splitter: 0 or less when they fit.
JO_COMMON_EXPORT int widthLacking(const QSplitter *split, const QWidget *page, int least = kLeastPageViewWidth);

// The panes of `earlier` (those that are shown, in the order to shut them) that have to be shut for the page to keep `least` beside `opened`
// and the panes left: none when everything fits. Nothing is shut here.
JO_COMMON_EXPORT QList<QWidget *> panesToShut(const QSplitter *split, const QWidget *page, const QWidget *opened, const QList<QWidget *> &earlier, int least = kLeastPageViewWidth);

JO_COMMON_EXPORT void keepRoomForPage(QSplitter *split, QWidget *page, int least = kLeastPageViewWidth);

} // namespace jp
