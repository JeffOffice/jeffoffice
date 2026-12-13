#pragma once
// A test that puts the app's look on (jp::applyUiTheme: the style sheet, the palette, the color scheme) puts it back as it was when the test class ends, so that the tests run after it in the
// same program (a program runs every class in one application) see the look they were written for.
// What it gives back: the style sheet, the palette, the color scheme (not pinned), the dark and high contrast flags, the number boxes' margins, and a changed() to the windows that restyle on it.
// What stays: applyUiTheme installs the app's widget polish (installUiPolish: a tab-bar filter and the button-box style) once, and it is not taken out again: every real app installs it at start
// (main), so a test program that has it is the app, and the filters also name widgets that already exist.

#include "app/icons.h"
#include "app/theme.h"

#include <QApplication>
#include <QGuiApplication>
#include <QPalette>
#include <QString>
#include <QStyleHints>
#include <memory>

namespace jptest {

class AppLookGuard {
public:
    AppLookGuard()
    {
        if (auto *app = qobject_cast<QApplication *>(QCoreApplication::instance())) {
            m_sheet = app->styleSheet();
            m_palette = app->palette();
        }
        m_dark = jp::uiDark();
        m_contrast = jp::uiHighContrast();
    }
    ~AppLookGuard()
    {
        if (auto *app = qobject_cast<QApplication *>(QCoreApplication::instance())) {
            app->setStyleSheet(m_sheet);
            app->setPalette(m_palette);
        }
        // (applyUiTheme pins the scheme only for a light or a dark choice: the tests ask for the system's, so it is let go again. Whether a scheme was pinned before cannot be asked, and none is by a test.)
        QGuiApplication::styleHints()->unsetColorScheme();
        jp::setUiDark(m_dark);
        jp::setUiHighContrast(m_contrast);
        jp::updateNumberBoxInsets();
        Q_EMIT jp::UiTheme::instance()->changed();
    }

private:
    QString m_sheet;
    QPalette m_palette;
    bool m_dark = false, m_contrast = false;
};

} // namespace jptest
