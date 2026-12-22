#pragma once
// A zoom typed as a percent, the same in every app: the percent at the end of the status bar takes a click and opens a box for the number (the Custom Zoom command opens
// it too). Each app gives its own least and most.

#include "core/export.h"
#include <QLabel>

class QAction;

namespace jp {

// The percent in the status bar: a click on it runs `action` (the command that opens the box).
class JO_COMMON_EXPORT PercentLabel : public QLabel {
public:
    PercentLabel(const QString &text, QAction *action);

protected:
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

private:
    QAction *m_action;
};

// The box: a whole percent from `least` to `most`, opening at `now`. Returns the percent typed, or -1 when the box is cancelled or the percent is the one it opened at.
JO_COMMON_EXPORT int askZoomPercent(QWidget *parent, int now, int least, int most);

} // namespace jp
