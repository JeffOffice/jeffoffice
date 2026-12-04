// What the tests of a worksheet edited in place on a page (JeffWrite, JeffDeck, JeffPub) share: working in the grid of a visit as a person does, and the pictures taken when a folder is given.
#pragma once

#include "app/pagesheetedit.h"
#include "app/theme.h"
#include "grid/gridview.h"
#include "sheet/cellref.h"
#include "sheetedit/sheetpane.h"

#include <QApplication>
#include <QDir>
#include <QTest>
#include <QWidget>

namespace pagesheet {

inline void selectCell(jp::crunch::SheetPane *p, const QString &ref)
{
    quint32 r = 0, c = 0;
    jp::office::sheet::parseCellRef(ref, &r, &c);
    p->view()->selectCell(r, c);
}

// Types as a person does: the first character at the grid (which starts the entry), the rest into the cell's line, then Enter.
inline void typeCell(jp::crunch::SheetPane *p, const QString &ref, const QString &text)
{
    selectCell(p, ref);
    QTest::keyClick(p->view(), text.at(0).toLatin1());
    if (text.size() > 1) QTest::keyClicks(p->editor(), text.mid(1));
    QTest::keyClick(p->editor(), Qt::Key_Return);
}

inline QString shown(jp::crunch::SheetPane *p, const QString &ref)
{
    quint32 r = 0, c = 0;
    jp::office::sheet::parseCellRef(ref, &r, &c);
    const std::optional<jp::grid::Cell> cell = p->view()->sheet().cellAt(r, c);
    return cell ? p->view()->sheet().textOf(r, c, *cell) : QString();
}

// The work of a visit: a number and a formula that reads it.
inline void work(jp::PageSheetEdit *e)
{
    typeCell(e->pane(), QStringLiteral("D1"), QStringLiteral("40"));
    typeCell(e->pane(), QStringLiteral("D2"), QStringLiteral("=D1+2"));
}

// More work, in cells the first did not touch.
inline void moreWork(jp::PageSheetEdit *e) { typeCell(e->pane(), QStringLiteral("D3"), QStringLiteral("7")); }

// Esc in the grid (not in an entry): leaves the visit.
inline void leaveWithEsc(jp::PageSheetEdit *e) { QTest::keyClick(e->pane()->view(), Qt::Key_Escape); }

// A picture of `w` into the folder the environment names (PAGESHEET_SHOT_DIR), light and dark; false when no folder is given (the test then skips).
inline QString shotDir() { return qEnvironmentVariable("PAGESHEET_SHOT_DIR"); }
inline bool shoot(QWidget *w, const QString &stem)
{
    const QString dir = shotDir();
    if (dir.isEmpty()) return false;
    QDir().mkpath(dir);
    bool ok = true;
    for (const int theme : {1, 2}) {
        jp::applyUiTheme(theme);
        QCoreApplication::processEvents();
        ok = w->grab().save(QDir(dir).filePath(QStringLiteral("%1-%2.png").arg(stem, theme == 1 ? QStringLiteral("light") : QStringLiteral("dark")))) && ok;
    }
    jp::applyUiTheme(0);
    return ok;
}

} // namespace pagesheet
