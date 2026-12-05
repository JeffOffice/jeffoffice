// What the tests of a worksheet edited in place share about the window's ribbon: while the visit is open the worksheet's tabs are the ribbon's tabs, and when it ends the window's own tabs are back as they were.
#pragma once

#include "app/pagesheetedit.h"
#include "app/ribbon.h"
#include "app/sheetvisitribbon.h"
#include "sheetedit/sheetcommands.h"
#include "sheetedit/sheetpane.h"
#include "sheetedit/editsession.h"

#include "pagesheethelpers.h"
#include "grid/gridview.h"
#include "sheet/cellref.h"

#include <QAction>
#include <QKeyEvent>
#include <QClipboard>
#include <QGuiApplication>
#include <QKeySequence>
#include <QFile>
#include <QXmlStreamReader>
#include <functional>
#include <QApplication>
#include <QMenu>
#include <QSet>
#include <algorithm>
#include <cstdio>
#include <QStringList>
#include <QTest>
#include <QStatusBar>
#include <QToolButton>
#include <QUndoStack>
#include <QWidget>

namespace sheetvisittabs {

// What shows of the ribbon, in words: the tabs that show (in order), the tab that is current, the collapsed state, and the tab count.
inline QString state(const jp::Ribbon *r)
{
    QStringList shown;
    for (int i = 0; i < r->tabCount(); ++i)
        if (r->tabVisible(i) && r->tabContextGroup(i).isEmpty()) shown << r->tabName(i);   // (a tab for the page's selection comes and goes with the program's own)
    return QStringLiteral("shown=%1;current=%2;minimized=%3;count=%4").arg(shown.join(QLatin1Char(',')), r->current() ? r->current()->objectName() + QString::number(quintptr(r->current())) : QString(), r->isMinimized() ? QStringLiteral("1") : QStringLiteral("0")).arg(r->tabCount());
}

inline QString currentName(const jp::Ribbon *r)
{
    for (int i = 0; i < r->tabCount(); ++i)
        if (r->tabPage(i) == r->current()) return r->tabName(i);
    return QString();
}

inline bool swapped(const jp::Ribbon *r)
{
    if (!r->tabsHeld()) return false;
    for (int i = 0; i < r->tabCount(); ++i)
        if (r->tabVisible(i) != r->tabName(i).startsWith(QStringLiteral("sheetvisit:"))) return false;
    return true;
}

inline void collectActions(QWidget *root, QSet<QString> *ids)
{
    std::function<void(QMenu *)> menu = [&](QMenu *m) {
        for (QAction *a : m->actions()) {
            if (a->menu()) menu(a->menu());
            else if (!a->objectName().isEmpty()) ids->insert(a->objectName());
        }
    };
    for (QToolButton *b : root->findChildren<QToolButton *>()) {
        if (b->defaultAction() && !b->defaultAction()->objectName().isEmpty()) ids->insert(b->defaultAction()->objectName());
        if (b->menu()) menu(b->menu());
    }
}

// The button of a command in the shown tab (null when there is none).
inline QToolButton *buttonOf(jp::Ribbon *r, const QString &id)
{
    for (QToolButton *b : r->tab(QStringLiteral("sheetvisit:Home"))->findChildren<QToolButton *>())
        if (b->defaultAction() && b->defaultAction()->objectName() == id) return b;
    return nullptr;
}

// Lets what was asked to be deleted go (a visit's grid and the commands of its session).
inline void settle()
{
    for (int i = 0; i < 3; ++i) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
    }
}

// ---- the checks each program runs with its own way of starting a visit

using Begin = std::function<jp::PageSheetEdit *()>;

// While the visit is open: only the worksheet's tabs show, the first is current, every command of the session is on them (and nothing else), no group or menu is empty, and every button is named.
inline void checkSwap(jp::Ribbon *r, jp::PageSheetEdit *visit)
{
    QVERIFY(visit && visit->isOpen());
    QVERIFY(swapped(r));
    QCOMPARE(currentName(r), QStringLiteral("sheetvisit:Home"));
    for (int i = 0; i < r->tabCount(); ++i)
        if (!r->tabName(i).startsWith(QStringLiteral("sheetvisit:"))) QVERIFY2(!r->tabPage(i)->isVisible(), qPrintable(r->tabName(i)));
    jp::RibbonTab *page = r->tab(QStringLiteral("sheetvisit:Home"));
    QVERIFY(page);
    const QStringList ids = visit->pane()->controller()->commands()->ids();
    QCOMPARE(ids.size(), 81);
    QSet<QString> placed;
    collectActions(page, &placed);
    for (const QString &id : QSet<QString>(placed)) {
        if (id.startsWith(QStringLiteral("ribbon."))) placed.remove(id);   // (the buttons that only open a menu)
    }
    QCOMPARE(placed, QSet<QString>(ids.begin(), ids.end()));
    const QStringList inFile = jp::SheetVisitRibbon::placedIds();
    QCOMPARE(QSet<QString>(inFile.begin(), inFile.end()), QSet<QString>(ids.begin(), ids.end()));
    QCOMPARE(page->groups().size(), 5);
    for (jp::RibbonGroup *g : page->groups()) QVERIFY2(!g->controls().isEmpty(), qPrintable(g->title()));
    for (QToolButton *b : page->findChildren<QToolButton *>())
        QVERIFY2(!b->accessibleName().isEmpty() || !b->text().isEmpty() || (b->defaultAction() && !b->defaultAction()->text().isEmpty()) || b->menu(), qPrintable(b->objectName()));
}

// A command of the tab, used with the mouse, works on the cells and leaves the visit open with the keyboard back in the grid (Clear, then Undo: the workbook of the tests keeps no formats).
inline void checkCommandsWork(jp::Ribbon *r, jp::PageSheetEdit *visit)
{
    QVERIFY(visit->isOpen());
    jp::crunch::SheetPane *pane = visit->pane();
    pagesheet::selectCell(pane, QStringLiteral("A1"));
    const QString was = pagesheet::shown(pane, QStringLiteral("A1"));
    QVERIFY(!was.isEmpty());
    QToolButton *clear = buttonOf(r, QStringLiteral("edit.clear"));
    QVERIFY2(clear, "the Clear button");
    QVERIFY(clear->isEnabled());
    QTest::mouseClick(clear, Qt::LeftButton);
    QVERIFY(visit->isOpen());   // (a click on the worksheet's own tab is a click in the visit)
    QCOMPARE(pagesheet::shown(pane, QStringLiteral("A1")), QString());
    QTRY_VERIFY(pane->view()->hasFocus());
    QToolButton *undo = buttonOf(r, QStringLiteral("edit.undo"));
    QVERIFY(undo);
    QTest::mouseClick(undo, Qt::LeftButton);
    QVERIFY(visit->isOpen());
    QCOMPARE(pagesheet::shown(pane, QStringLiteral("A1")), was);
}

// Ten commands of the Home tab used with the mouse on a workbook that keeps its formats: the cells change, the command's own state is lit on a cell that has it, the keyboard is back in the grid, each is one step of the
// sheet's own undo (and none reaches the page's), and a second click or the undo takes it back. The tab of a workbook that keeps none says so in words: that refusal shows in the window's status bar.
inline void checkFormatButtonsWork(jp::Ribbon *r, jp::PageSheetEdit *visit, const std::function<int()> &pageSteps)
{
    QVERIFY(visit && visit->isOpen());
    jp::crunch::SheetPane *pane = visit->pane();
    QUndoStack *undo = pane->session()->undoStack();
    const int pageBefore = pageSteps();
    struct Case {
        const char *id;
        bool changesWords;   // the cell's words change (a number format), or its state lights (a look)
    };
    const Case cases[] = {{"fmt.bold", false}, {"fmt.italic", false}, {"fmt.strike", false}, {"fmt.wrap", false}, {"fmt.alignCenter", false}, {"fmt.percent", true}, {"fmt.comma", true}, {"fmt.decimalInc", true}, {"fmt.currency", true}, {"fmt.alignRight", false}};
    for (const Case &c : cases) {
        const QString id = QString::fromLatin1(c.id);
        pagesheet::selectCell(pane, QStringLiteral("B2"));
        const QString was = pagesheet::shown(pane, QStringLiteral("B2"));
        QToolButton *button = buttonOf(r, id);
        QVERIFY2(button, c.id);
        QAction *action = button->defaultAction();
        const bool lit = action->isCheckable() && action->isChecked();
        const int steps = undo->index();
        pane->view()->clearFocus();
        QTest::mouseClick(button, Qt::LeftButton);
        QVERIFY2(visit->isOpen(), c.id);
        QVERIFY2(undo->index() == steps + 1, c.id);   // (one step of the sheet's undo)
        if (c.changesWords) QVERIFY2(pagesheet::shown(pane, QStringLiteral("B2")) != was, c.id);
        else QVERIFY2(action->isChecked() != lit, c.id);   // (lit on a cell that has it, off on one that has not)
        QTRY_VERIFY2(visit->isOpen() && visit->pane() && visit->pane()->view()->hasFocus(), c.id);
        QCOMPARE(pageSteps(), pageBefore);   // (nothing reaches the page's undo while the grid is open)
        undo->undo();
        QCOMPARE(pagesheet::shown(pane, QStringLiteral("B2")), was);
        QVERIFY2(undo->index() == steps, c.id);
    }
}

// A format command on a protected sheet that does not allow formatting is refused in words, and the words show in the window's status bar (the same place as every other sentence of the visit), the visit stays open, and
// nothing is done.
inline void checkRefusalShowsInTheStatusBar(jp::Ribbon *r, jp::PageSheetEdit *visit, QStatusBar *bar, const QString &shot = QString())
{
    QVERIFY(visit && visit->isOpen());
    jp::crunch::SheetPane *pane = visit->pane();
    pagesheet::selectCell(pane, QStringLiteral("B2"));
    QUndoStack *undo = pane->session()->undoStack();
    jp::office::sheet::SheetProtection protection;
    protection.enabled = true;
    QVERIFY(pane->session()->setSheetProtection(pane->controller()->sheet(), protection, QStringLiteral("Protect")).ok);
    const int steps = undo->count();
    bar->clearMessage();
    QToolButton *button = buttonOf(r, QStringLiteral("fmt.bold"));
    QVERIFY(button);
    QTest::mouseClick(button, Qt::LeftButton);
    QVERIFY(visit->isOpen());
    QCOMPARE(undo->count(), steps);
    QTRY_VERIFY2(bar->currentMessage().contains(QStringLiteral("doesn't allow formatting cells")), qPrintable(bar->currentMessage()));
    QVERIFY(bar->isVisible());
    if (!shot.isEmpty()) QVERIFY(pagesheet::shoot(bar->window(), shot));
}

// The keys of the window never reach the page behind the grid: a function key is the grid's, the file keys end the visit first, and Help, Alt, and F6 are the window's.
inline void checkKeys(jp::PageSheetEdit *visit)
{
    QWidget *view = visit->pane()->view();
    auto overridden = [&](int key, Qt::KeyboardModifiers mods) {
        QKeyEvent e(QEvent::ShortcutOverride, key, mods);
        e.ignore();
        QCoreApplication::sendEvent(view, &e);
        return e.isAccepted();
    };
    for (const int key : {Qt::Key_F2, Qt::Key_F3, Qt::Key_F5, Qt::Key_F7, Qt::Key_F9, Qt::Key_F11})   // (F12: the window's Save As where it has one: checkEveryWindowShortcut) QVERIFY2(overridden(key, Qt::NoModifier), qPrintable(QString::number(key, 16)));
    QVERIFY(overridden(Qt::Key_B, Qt::ControlModifier));
    QVERIFY(overridden(Qt::Key_Delete, Qt::NoModifier));
    for (const int key : {Qt::Key_F1, Qt::Key_F6, Qt::Key_F10}) QVERIFY2(!overridden(key, Qt::NoModifier), qPrintable(QString::number(key, 16)));
    QVERIFY(overridden(Qt::Key_F, Qt::AltModifier));   // (an Alt chord is the sheet's too: only a tapped Alt is the ribbon's)
    QVERIFY(overridden(Qt::Key_1, Qt::ControlModifier | Qt::AltModifier));
    QVERIFY(!overridden(Qt::Key_Alt, Qt::AltModifier));
    QVERIFY(visit->isOpen());
    const QKeyCombination save = QKeySequence(QKeySequence::Save)[0];
    QVERIFY(!overridden(save.key(), save.keyboardModifiers()));   // (the window saves, and the visit has ended first)
    QVERIFY(!visit->isOpen());
}

// At the narrowest the window can be, the worksheet's tab still shows each group as a whole button: none is squeezed below its own width (which cuts its words short), none lies over another, and the tab
// scrolls when the window is narrower than they need.
inline void checkNothingIsCutShortAtTheNarrowest(QWidget *window, jp::Ribbon *r, const Begin &begin, int floor = 0)
{
    jp::PageSheetEdit *visit = begin();
    QVERIFY(visit && visit->isOpen());
    const QSize wide = window->size();
    window->resize(std::max(window->minimumSizeHint().width(), floor), wide.height());   // (a floor for a window whose own minimum ends the visit: the page it is on is gone)
    for (int i = 0; i < 4; ++i) {
        QCoreApplication::processEvents();
        settle();
    }
    jp::RibbonTab *page = r->tab(QStringLiteral("sheetvisit:Home"));
    QVERIFY2(page && page->isVisible(), qPrintable(QStringLiteral("open=%1 window=%2x%3 ribbon=%4x%5 min=%6").arg(visit->isOpen()).arg(window->width()).arg(window->height()).arg(r->width()).arg(r->height()).arg(r->isMinimized())));
    QVERIFY2(page->collapsedCount() >= 1, "at the narrowest some groups are folded into buttons");
    QList<QRect> placed;
    int whole = 0;
    for (int i = 0; i < page->groups().size(); ++i) {
        QToolButton *b = page->collapsedButton(i);
        if (!b || !b->isVisible()) continue;
        ++whole;
        QVERIFY2(b->width() >= b->sizeHint().width(), qPrintable(QStringLiteral("%1 is %2 wide, wants %3").arg(b->text()).arg(b->width()).arg(b->sizeHint().width())));
        const QRect at(b->mapTo(page, QPoint(0, 0)), b->size());
        for (const QRect &other : placed) QVERIFY2(!at.intersects(other), qPrintable(b->text()));
        placed << at;
    }
    QCOMPARE(whole, page->collapsedCount());
    window->resize(wide);
    visit->endNow();
}

// What the window's own tabs are, once a visit has ended: none held, none of the worksheet's left, and the tab that shows is one of the window's.
inline bool tabsAreBack(const jp::Ribbon *r)
{
    if (r->tabsHeld()) return false;
    for (int i = 0; i < r->tabCount(); ++i)
        if (r->tabName(i).startsWith(QStringLiteral("sheetvisit:"))) return false;
    return true;
}

// The texts that the ribbon's own translations already have (the source texts of the file's "Ribbon" context).
inline QSet<QString> ribbonSources(const QString &tsPath)
{
    QSet<QString> sources;
    QFile f(tsPath);
    if (!f.open(QIODevice::ReadOnly)) return sources;
    QXmlStreamReader xml(&f);
    bool inRibbon = false;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == QLatin1String("context")) inRibbon = false;
        else if (xml.isStartElement() && xml.name() == QLatin1String("name") && !inRibbon) {
            const QString name = xml.readElementText();
            if (name == QLatin1String("Ribbon")) inRibbon = true;
        } else if (xml.isStartElement() && xml.name() == QLatin1String("source") && inRibbon) sources.insert(xml.readElementText());
    }
    return sources;
}

// The visit adds no text that the translations do not have: every text its file asks for, and every group title and menu section the tabs show, is a source of the "Ribbon" context already (so a heading never
// breaks across lines into a text nobody has translated).
inline void checkNoNewTexts(const QString &tsPath, jp::Ribbon *r, const Begin &begin)
{
    const QSet<QString> sources = ribbonSources(tsPath);
    QVERIFY2(sources.contains(QStringLiteral("Accounting Number Format")), "the source list was not read");
    for (const QString &text : jp::SheetVisitRibbon::translatedTexts()) QVERIFY2(sources.contains(text), qPrintable(text));
    jp::PageSheetEdit *visit = begin();
    QVERIFY(visit && visit->isOpen());
    jp::RibbonTab *page = r->tab(QStringLiteral("sheetvisit:Home"));
    QVERIFY(page);
    for (jp::RibbonGroup *g : page->groups()) QVERIFY2(sources.contains(g->title()), qPrintable(g->title()));
    int sections = 0;
    std::function<void(QMenu *)> menu = [&](QMenu *m) {
        for (QAction *a : m->actions()) {
            if (a->menu()) menu(a->menu());
            else if (a->isSeparator() && !a->text().isEmpty()) {
                ++sections;
                QVERIFY2(sources.contains(a->text()), qPrintable(a->text()));
            }
        }
    };
    for (QToolButton *b : page->findChildren<QToolButton *>())
        if (b->menu()) menu(b->menu());
    QCOMPARE(sections, 1);   // (the heading above the accounting formats)
    visit->endNow();
}

// What a person can do from the keyboard with the window's own shortcuts while a visit is open and the keyboard is in the grid. Every shortcut of every command of the window is tried as the key itself: it goes to
// the sheet (the visit stays open, and the document is as it was), or it ends the visit first (the file keys, and F12 where the window has a command on it), or it is the ribbon's or Help's (a tapped Alt is no shortcut;
// F1, F6, F10): nothing else may happen, and nothing that changes the document does.
inline void checkEveryWindowShortcut(QWidget *window, const Begin &begin, const std::function<QString()> &documentNow, int *toTheSheet = nullptr, QStringList *ends = nullptr, QStringList *windows = nullptr)
{
    QList<QKeyCombination> keys;
    QSet<int> seen;
    for (QAction *a : window->findChildren<QAction *>())
        for (const QKeySequence &ks : a->shortcuts())
            if (ks.count() >= 1 && ks[0].key() != Qt::Key_unknown && !seen.contains(ks[0].toCombined())) {
                seen.insert(ks[0].toCombined());
                keys << ks[0];
            }
    QVERIFY2(keys.size() > 20, "the window's shortcuts were not found");
    auto standard = [](QKeyCombination k) {
        for (const QKeySequence::StandardKey s : {QKeySequence::Save, QKeySequence::Open, QKeySequence::New, QKeySequence::Close, QKeySequence::Quit, QKeySequence::Print, QKeySequence::SaveAs})
            for (const QKeySequence &ks : QKeySequence::keyBindings(s))
                if (ks.count() == 1 && ks[0] == k) return true;
        return false;
    };
    const QKeyCombination f12(Qt::Key_F12);
    jp::PageSheetEdit *visit = begin();
    QVERIFY(visit && visit->isOpen());
    const QString before = documentNow();
    int sheet = 0, tips = 0;
    for (const QKeyCombination &k : keys) {
        const QString name = QKeySequence(k).toString(QKeySequence::PortableText);
        if (!visit || !visit->isOpen()) visit = begin();
        QVERIFY2(visit && visit->isOpen(), qPrintable(name));
        QWidget *view = visit->pane()->view();
        view->setFocus(Qt::OtherFocusReason);
        QKeyEvent probe(QEvent::ShortcutOverride, k.key(), k.keyboardModifiers());
        probe.ignore();
        QCoreApplication::sendEvent(view, &probe);
        if (!probe.isAccepted()) {
            const bool ribbonKey = (k == QKeyCombination(Qt::Key_F1) || k == QKeyCombination(Qt::Key_F6) || k == QKeyCombination(Qt::Key_F10) || k == QKeyCombination(Qt::ShiftModifier, Qt::Key_F6));
            if (ribbonKey) {
                QVERIFY2(visit->isOpen(), qPrintable(name));
                if (windows) *windows << name;
            } else {
                QVERIFY2(standard(k) || k == f12, qPrintable(QStringLiteral("%1 reaches the window with the visit open").arg(name)));   // (a file key: the visit ended first)
                QVERIFY2(!visit->isOpen(), qPrintable(name));
                if (ends) *ends << name;
            }
            continue;
        }
        QVERIFY2(!standard(k), qPrintable(name));
        // (Alt with a letter or a digit, held down, is the ribbon's key tips whatever the sheet says: pressed as keys it would open the File page or a command by its tip, so it is not sent)
        const Qt::KeyboardModifiers mods = k.keyboardModifiers();
        const bool keyTip = (mods & Qt::AltModifier) && !(mods & (Qt::ControlModifier | Qt::MetaModifier)) && ((k.key() >= Qt::Key_A && k.key() <= Qt::Key_Z) || (k.key() >= Qt::Key_0 && k.key() <= Qt::Key_9));
        if (keyTip) {
            ++tips;
            continue;
        }
        QTest::keyClick(view, k.key(), mods);
        settle();
        QVERIFY2(visit->isOpen(), qPrintable(QStringLiteral("%1 ended the visit").arg(name)));
        QVERIFY2(documentNow() == before, qPrintable(QStringLiteral("%1 changed the document: %2 after, %3 before").arg(name, documentNow(), before)));
        ++sheet;
    }
    bool f12Command = false;
    for (QAction *a : window->findChildren<QAction *>()) f12Command = f12Command || a->shortcuts().contains(QKeySequence(Qt::Key_F12));
    if (!f12Command) {   // (no command on F12: it is the sheet's like the other function keys)
        visit = visit && visit->isOpen() ? visit : begin();
        QKeyEvent probe(QEvent::ShortcutOverride, Qt::Key_F12, Qt::NoModifier);
        probe.ignore();
        QCoreApplication::sendEvent(visit->pane()->view(), &probe);
        QVERIFY(probe.isAccepted());
    }
    QVERIFY2(tips < keys.size() / 2, "most shortcuts were sent");
    if (toTheSheet) *toTheSheet = sheet;
    if (visit && visit->isOpen()) visit->endNow();
    if (qEnvironmentVariableIsSet("JO_SHORTCUT_TABLE")) {
        std::fprintf(stderr, "SHORTCUTS to the sheet: %d; end the visit first: %s; the window's: %s\n", sheet, qPrintable((ends ? *ends : QStringList()).join(QLatin1Char(' '))), qPrintable((windows ? *windows : QStringList()).join(QLatin1Char(' '))));
    }
}

// Cut, Copy, and Paste of the window act on the page, and the worksheet has none of its own: during a visit each is off with its reason, whatever the program asks of it, a click on it does nothing to the page (the
// object stays, the clipboard is as it was, the visit stays open), and they are given back as they were when it ends.
inline void checkClipboardButtonsAreOff(QWidget *window, jp::Ribbon *r, const Begin &begin, const std::function<QString()> &documentNow)
{
    QGuiApplication::clipboard()->setText(QStringLiteral("kept as it is"));
    QHash<QAction *, bool> was;   // (the commands are on, as they are with the object selected: the program turns them on and off as the selection changes)
    for (const QString &id : {QStringLiteral("edit.cut"), QStringLiteral("edit.copy"), QStringLiteral("edit.paste")})
        for (QAction *a : window->findChildren<QAction *>(id)) {
            a->setEnabled(true);
            was.insert(a, true);
        }
    jp::PageSheetEdit *visit = begin();
    QVERIFY(visit && visit->isOpen());
    const QString before = documentNow();
    int buttons = 0;
    for (auto it = was.begin(); it != was.end(); ++it) {
        QAction *a = it.key();
        QVERIFY2(!a->isEnabled(), qPrintable(a->objectName()));
        QVERIFY2(a->toolTip().contains(QStringLiteral("worksheet")), qPrintable(a->toolTip()));
        a->setEnabled(true);   // (the program turns it on as the page's selection changes)
        QVERIFY2(!a->isEnabled(), qPrintable(a->objectName()));
    }
    for (QToolButton *b : window->findChildren<QToolButton *>()) {
        if (!b->defaultAction() || !was.contains(b->defaultAction()) || !b->isVisible()) continue;
        ++buttons;
        QVERIFY2(b->toolTip().contains(QStringLiteral("worksheet")), qPrintable(b->toolTip()));
        QTest::mouseClick(b, Qt::LeftButton);
        QVERIFY2(visit->isOpen(), qPrintable(b->defaultAction()->objectName()));
        QCOMPARE(documentNow(), before);
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("kept as it is"));
        QVERIFY(swapped(r));
    }
    QVERIFY2(buttons >= 2, "the quick toolbar's buttons were not found");
    visit->endNow();
    for (auto it = was.begin(); it != was.end(); ++it)
        if (it.key()->objectName() != QLatin1String("edit.paste")) QVERIFY2(it.key()->isEnabled(), qPrintable(it.key()->objectName()));   // (as the program had asked; Paste goes with the clipboard)
}

// What a person does to the collapsed state while a visit is open stays after it (both ways).
inline void checkCollapsedStateIsKept(jp::Ribbon *r, const Begin &begin)
{
    for (const bool minimize : {true, false}) {
        r->setMinimized(!minimize);
        jp::PageSheetEdit *visit = begin();
        QVERIFY(visit && visit->isOpen());
        r->setMinimized(minimize);
        visit->endNow();
        QVERIFY(tabsAreBack(r));
        QCOMPARE(r->isMinimized(), minimize);
    }
    r->setMinimized(false);
}

// Every way a visit ends gives the window's tabs back exactly: the tabs that show, the one that is current, the collapsed state, and the count.
inline void checkEveryEndGivesTheTabsBack(jp::Ribbon *r, const Begin &begin, const std::function<void()> &clickOutside)
{
    r->showTab(r->tabPage(1));
    begin()->endNow();   // (the program settles what it shows for the page's own selection)
    r->showTab(r->tabPage(1));
    for (const bool minimized : {false, true}) {
        r->setMinimized(minimized);
        const QString before = state(r);
        const int ways = 4;
        for (int way = 0; way < ways; ++way) {
            jp::PageSheetEdit *visit = begin();
            QVERIFY2(visit && visit->isOpen(), qPrintable(QString::number(way)));
            QVERIFY(swapped(r));
            QCOMPARE(r->isMinimized(), minimized);
            if (way == 0) QTest::keyClick(visit->pane()->view(), Qt::Key_Escape);
            else if (way == 1) clickOutside();
            else if (way == 2) visit->end();
            else visit->endNow();
            QTRY_VERIFY2(!visit->isOpen(), qPrintable(QString::number(way)));
            QVERIFY2(!r->tabsHeld(), qPrintable(QString::number(way)));
            QCOMPARE(state(r), before);
            for (int i = 0; i < r->tabCount(); ++i) QVERIFY(!r->tabName(i).startsWith(QStringLiteral("sheetvisit:")));
        }
    }
    r->setMinimized(false);
}

// The context tabs the program shows during a visit wait behind the worksheet's tabs and show when it ends (a program says what it wants, and the ribbon keeps it).
inline void checkWhatTheProgramAsksForWaits(jp::Ribbon *r, const Begin &begin)
{
    QString group;
    for (int i = 0; i < r->tabCount() && group.isEmpty(); ++i)
        if (!r->tabContextGroup(i).isEmpty() && !r->tabVisible(i)) group = r->tabContextGroup(i);
    QVERIFY(!group.isEmpty());
    jp::PageSheetEdit *visit = begin();
    QVERIFY(visit && visit->isOpen());
    r->setContextVisible(group, true, true);
    QVERIFY(swapped(r));
    QCOMPARE(currentName(r), QStringLiteral("sheetvisit:Home"));
    for (int i = 0; i < r->tabCount(); ++i)
        if (r->tabContextGroup(i) == group) QVERIFY(!r->tabVisible(i));
    visit->endNow();
    QVERIFY(!r->tabsHeld());
    QVERIFY(!currentName(r).startsWith(QStringLiteral("sheetvisit:")));
    r->setContextVisible(group, false);
}

// Nothing is left by many visits: after one (which makes what is made once), fifty more leave the same number of objects in the window and the same number of actions.
inline void checkNothingLeaks(QWidget *window, jp::Ribbon *r, const Begin &begin)
{
    auto count = [&] {
        settle();
        return window->findChildren<QObject *>().size() * 1000 + window->findChildren<QAction *>().size();
    };
    // (what a program makes on its first visits and keeps: visits are made until two in a row leave the same count)
    int before = -1;
    for (int warm = 0; warm < 12; ++warm) {
        jp::PageSheetEdit *first = begin();
        QVERIFY(first);
        first->endNow();
        const int now = count();
        if (now == before) break;
        before = now;
    }
    for (int i = 0; i < 50; ++i) {
        jp::PageSheetEdit *visit = begin();
        QVERIFY(visit && visit->isOpen());
        QVERIFY(swapped(r));
        visit->endNow();
    }
    QVERIFY2(count() <= before, qPrintable(QStringLiteral("%1 after, %2 before").arg(count()).arg(before)));   // (something the program frees late may make it fewer, never more)
}

} // namespace sheetvisittabs
