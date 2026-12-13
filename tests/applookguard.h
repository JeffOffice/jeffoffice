#pragma once
// A test that puts the app's look on (jp::applyUiTheme: the style sheet, the palette, the color scheme) puts it back as it was when the test class ends, so that the tests run after it in the
// same program (a program runs every class in one application) see the look they were written for.

#include "app/icons.h"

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
        m_scheme = QGuiApplication::styleHints()->colorScheme();
        m_dark = jp::uiDark();
        m_contrast = jp::uiHighContrast();
    }
    ~AppLookGuard()
    {
        if (auto *app = qobject_cast<QApplication *>(QCoreApplication::instance())) {
            app->setStyleSheet(m_sheet);
            app->setPalette(m_palette);
        }
        // (applyUiTheme pins the scheme only for a light or a dark choice: the tests ask for the system's, so it is unset again.)
        QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Unknown);
        jp::setUiDark(m_dark);
        jp::setUiHighContrast(m_contrast);
        jp::updateNumberBoxInsets();
    }

private:
    QString m_sheet;
    QPalette m_palette;
    Qt::ColorScheme m_scheme = Qt::ColorScheme::Unknown;
    bool m_dark = false, m_contrast = false;
};

} // namespace jptest
