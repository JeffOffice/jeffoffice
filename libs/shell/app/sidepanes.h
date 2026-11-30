#pragma once
// Room for the page when panes stand beside it: a window with the Find pane and the Format pane open would leave the page a sliver, so the
// panes give up room (the last first, down to the least each can be) until the page has the width asked for, or they have no more to give.

#include "core/export.h"

class QSplitter;
class QWidget;

namespace jp {

// The least width the page view keeps beside side panes.
constexpr int kLeastPageViewWidth = 320;

JO_COMMON_EXPORT void keepRoomForPage(QSplitter *split, QWidget *page, int least = kLeastPageViewWidth);

} // namespace jp
