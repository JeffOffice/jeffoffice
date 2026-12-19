// Tests of the File, Review, and View items of round 12: Check Accessibility's blank layout cells and reading order, and the others as they were added. Every workbook is built here.
#include <QScopeGuard>
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "app/sheettabs.h"
#include "app/settings.h"
#include "app/anchordialogs.h"
#include "core/accesscheck.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "core/printjob.h"
#include "sheet/calculation.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "office/package.h"
#include "savedok.h"
#include "sheet/protection.h"
#include "sheet/sheetreader.h"
#include "../localepin.h"
#include "../withdialog.h"
#include "../optionschecks.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QTimer>
#include <QDir>
#include <QFileDialog>
#include <QMenu>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpression>
#include <QPointer>
#include <QSignalSpy>
#include <QUndoStack>
#include <QScrollBar>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>
#include <memory>

using namespace jp;
using namespace crunchtest;
using jp::office::sheet::EditRange;

namespace {
// Opens File > Options, lets `change` work on the dialog once it is up (the Formulas page is the one that is looked for), and presses OK.
void answerFormulasOptions(CrunchWindow &w, const std::function<void(QWidget *)> &change)
{
    auto *watch = new QTimer(&w);
    watch->setInterval(10);
    QObject::connect(watch, &QTimer::timeout, watch, [watch, change] {
        QWidget *dialog = QApplication::activeModalWidget();
        if (!dialog || dialog->findChildren<QComboBox *>(QStringLiteral("optionCalcMode")).isEmpty()) return;
        watch->stop();
        change(dialog);
        if (auto *buttons = dialog->findChild<QDialogButtonBox *>()) buttons->button(QDialogButtonBox::Ok)->click();
    });
    watch->start();
    w.act(QStringLiteral("file.options"))->trigger();
}

// A1:C4 hold numbers, all locked; the sheet is protected, with an open range A1:A2 ("Open"), and one with the password "test" at C1:C2 ("Secret").
QByteArray rangesBook()
{
    QString rows;
    for (int r = 1; r <= 4; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><v>2</v></c><c r=\"C%1\"><v>3</v></c></row>").arg(r);
    return buildXlsx({worksheet(rows, QStringLiteral("<sheetProtection sheet=\"1\" objects=\"1\" scenarios=\"1\"/><protectedRanges><protectedRange sqref=\"A1:A2\" name=\"Open\"/>"
                                                    "<protectedRange password=\"CBEB\" sqref=\"C1:C2\" name=\"Secret\"/></protectedRanges>"))});
}
QByteArray savedPart(const QString &path, const QString &part)
{
    QFile f(path);
    f.open(QIODevice::ReadOnly);
    QMap<QString, QByteArray> parts;
    jp::readZip(f.readAll(), parts);
    return parts.value(part);
}
}

class CrunchC12FileTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        static QTemporaryDir settings;
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, settings.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(crunch);
        setAppInfo(crunchAppInfo());
        initCore();
        m_localeBefore = QLocale();
        m_pin = std::make_unique<PinnedLocale>();
    }

    // Where the window system places the windows itself, Arrange All and Cascade are off, with the reason for a tooltip.
    void windowPlacementCommandsAreOffWhereTheWindowSystemPlacesWindows()
    {
        const auto back = qScopeGuard([] { AppWindow::forceWindowPlacementForTest(-1); });
        AppWindow::forceWindowPlacementForTest(0);
        CrunchWindow w;
        for (const char *id : {"win.arrange", "win.cascade"}) {
            QVERIFY(!w.act(QLatin1String(id))->isEnabled());
            QCOMPARE(w.act(QLatin1String(id))->toolTip(), AppWindow::windowPlacementNote());
        }
        QVERIFY(!AppWindow::windowPlacementNote().isEmpty());
        AppWindow::forceWindowPlacementForTest(1);
        CrunchWindow other;
        QVERIFY(other.act(QStringLiteral("win.arrange"))->isEnabled() && other.act(QStringLiteral("win.cascade"))->isEnabled());
        QVERIFY(AppWindow::windowPlacementNote().isEmpty());
    }

    void cleanupTestCase()
    {
        m_pin.reset();
        QCOMPARE(QLocale().name(), m_localeBefore.name());
    }

    // Check Accessibility: a blank row or column between cells that hold data is a layout trick a screen reader reads as the end of the table; the first row and column, and the edges, are not.
    void checkAccessibilityFindsBlankRowsAndColumnsUsedForLayout()
    {
        // data in rows 1, 2, 4, and 5 (row 3 is blank) and in columns A, B, and D (column C is blank)
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><v>2</v></c><c r=\"D1\"><v>9</v></c></row>"
                                            "<row r=\"2\"><c r=\"A2\"><v>3</v></c><c r=\"B2\"><v>4</v></c><c r=\"D2\"><v>9</v></c></row>"
                                            "<row r=\"4\"><c r=\"A4\"><v>5</v></c><c r=\"B4\"><v>6</v></c><c r=\"D4\"><v>9</v></c></row>"
                                            "<row r=\"5\"><c r=\"A5\"><v>7</v></c><c r=\"B5\"><v>8</v></c><c r=\"D5\"><v>9</v></c></row>");
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), QByteArray(), {QStringLiteral("Budget")})));
        QVERIFY(e.settle());
        const auto issues = crunch::checkAccessibility(*e.win.w.session(), nullptr);
        QStringList where;
        for (const auto &i : issues)
            if (i.kind == crunch::AccessIssue::BlankLayoutCells) where << QStringLiteral("%1,%2").arg(i.row).arg(i.col);
        QCOMPARE(where, (QStringList{QStringLiteral("2,0"), QStringLiteral("0,2")}));
    }

    // Reading order: objects listed (stacked) in another order than their places on the sheet.
    void objectsStackedAgainstTheReadingOrderAreFound()
    {
        using P = std::pair<quint32, quint32>;
        QCOMPARE(crunch::firstObjectOutOfReadingOrder({}), -1);
        QCOMPARE(crunch::firstObjectOutOfReadingOrder({P{1, 1}, P{1, 5}, P{4, 0}}), -1);
        QCOMPARE(crunch::firstObjectOutOfReadingOrder({P{1, 1}, P{4, 0}, P{1, 5}}), 2);
        QCOMPARE(crunch::firstObjectOutOfReadingOrder({P{4, 0}, P{1, 5}}), 1);
    }

    // View > New Window shows the file in a second window that can't change it; Arrange All sets the windows in columns; Side by Side puts two on halves of the screen and ties their scrolling.
    void newWindowArrangeAllAndSideBySideWork()
    {
        EditWindow e;
        QString rows;
        for (int r = 1; r <= 300; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c></row>").arg(r);
        QVERIFY(e.open(buildXlsx({worksheet(rows)})));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        const int before = CrunchWindow::crunchWindows().size();
        w.act(QStringLiteral("win.new"))->trigger();
        QTRY_COMPARE(CrunchWindow::crunchWindows().size(), before + 1);
        CrunchWindow *second = nullptr;
        for (CrunchWindow *c : CrunchWindow::crunchWindows())
            if (c != &w && c->filePath() == e.path) second = c;
        QVERIFY(second);
        QPointer<CrunchWindow> guard(second);
        QTRY_VERIFY(second->hasWorkbook());
        QVERIFY(second->isReadOnly());
        // Arrange All: the two windows each have their own column
        w.act(QStringLiteral("win.arrange"))->trigger();
        QVERIFY(w.geometry().right() < second->geometry().left() || second->geometry().right() < w.geometry().left());
        // Side by Side: each is half the screen, and scrolling one scrolls the other
        w.act(QStringLiteral("view.sideBySide"))->trigger();
        QCOMPARE(w.sideBySidePartner(), second);
        QCOMPARE(second->sideBySidePartner(), &w);
        QScrollBar *bar = w.view()->verticalScrollBar();
        QTRY_VERIFY(second->view()->verticalScrollBar()->maximum() > 0 && bar->maximum() > 0);
        bar->setValue(7);
        QCOMPARE(second->view()->verticalScrollBar()->value(), 7);
        // with Synchronous Scrolling off the other stays
        w.act(QStringLiteral("view.syncScroll"))->trigger();
        bar->setValue(12);
        QCOMPARE(second->view()->verticalScrollBar()->value(), 7);
        w.act(QStringLiteral("view.sideBySide"))->trigger();
        QVERIFY(!w.sideBySidePartner());
        QVERIFY(!second->sideBySidePartner());
        second->close();
        QTRY_VERIFY(guard.isNull());
    }

    // Hide Window takes a window off the screen with its workbook open (never the only one in view), and Unhide Window brings it back; the last window in view closing brings the hidden ones
    // back too, so no workbook is left that nothing on the screen can reach.
    void hideAndUnhideWindowWork()
    {
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"))})));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        w.show();
        QVERIFY(w.isVisible());
        // (the only window: refused in words)
        const int told = e.win.told.size();
        w.act(QStringLiteral("win.hide"))->trigger();
        QVERIFY(w.isVisible());
        QCOMPARE(e.win.told.size(), told + 1);
        w.act(QStringLiteral("win.unhide"))->trigger();   // (and nothing is hidden: said in the status bar)
        QVERIFY(w.statusText().contains(QStringLiteral("No window is hidden")));
        w.act(QStringLiteral("win.new"))->trigger();
        CrunchWindow *second = nullptr;
        QTRY_VERIFY((second = [&] {
            for (CrunchWindow *c : CrunchWindow::crunchWindows())
                if (c != &w) return c;
            return static_cast<CrunchWindow *>(nullptr);
        }()) != nullptr);
        QPointer<CrunchWindow> guard(second);
        w.act(QStringLiteral("win.hide"))->trigger();
        QVERIFY(!w.isVisible());
        QVERIFY(!CrunchWindow::crunchWindows().contains(&w));
        QVERIFY(second->statusText().contains(QStringLiteral("is hidden")));
        // (the workbook is still open in it)
        QVERIFY(w.hasWorkbook());
        second->act(QStringLiteral("win.unhide"))->trigger();
        QVERIFY(w.isVisible());
        QVERIFY(CrunchWindow::crunchWindows().contains(&w));
        // (hide again, and close the window in view: the hidden one comes back)
        w.act(QStringLiteral("win.hide"))->trigger();
        QVERIFY(!w.isVisible());
        second->close();
        QTRY_VERIFY(guard.isNull());
        QVERIFY(w.isVisible());
    }

    // Switch Windows and the words about a hidden window name a window as its title bar does: the modified mark is a star, never Qt's placeholder "[*]".
    void switchWindowsShowsTheTitleAsTheTitleBarDoes()
    {
        EditWindow e;
        QVERIFY(e.openBlank());
        CrunchWindow &w = e.win.w;
        w.show();
        QVERIFY(w.windowTitle().contains(QStringLiteral("[*]")));
        auto listed = [&] {
            std::unique_ptr<QMenu> menu(AppWindow::switchWindowsMenu(&w, CrunchWindow::staticMetaObject));
            Q_EMIT menu->aboutToShow();
            QStringList out;
            for (QAction *a : menu->actions()) out << a->text();
            return out;
        };
        w.setWindowModified(false);
        QStringList plain = listed();
        QCOMPARE(plain.size(), 1);
        QVERIFY2(!plain[0].contains(QLatin1Char('[')), qPrintable(plain[0]));
        QVERIFY(plain[0].endsWith(QStringLiteral(" - ") + jp::appInfo().name));
        w.setWindowModified(true);
        const QStringList marked = listed();
        QVERIFY2(!marked[0].contains(QLatin1Char('[')), qPrintable(marked[0]));
#ifdef Q_OS_MACOS
        QCOMPARE(marked[0], plain[0]);   // (the title bar there marks a window with unsaved work by a dot in its close button)
#else
        QCOMPARE(marked[0], plain[0].left(plain[0].size() - (QStringLiteral(" - ") + jp::appInfo().name).size()) + QStringLiteral("* - ") + jp::appInfo().name);
#endif
        // (and the words said when a window is hidden and brought back)
        w.setWindowModified(true);
        EditWindow other;
        QVERIFY(other.open(editBook()));
        CrunchWindow &second = other.win.w;
        second.show();
        w.act(QStringLiteral("win.hide"))->trigger();
        QVERIFY(!w.isVisible());
        QVERIFY(second.statusText().contains(QStringLiteral("is hidden")));
#ifndef Q_OS_MACOS
        QVERIFY2(second.statusText().contains(QStringLiteral("* - ")), qPrintable(second.statusText()));
#endif
        second.act(QStringLiteral("win.unhide"))->trigger();
        QVERIFY(w.isVisible());
        QVERIFY2(!w.statusText().contains(QLatin1Char('[')), qPrintable(w.statusText()));
#ifndef Q_OS_MACOS
        QVERIFY2(w.statusText().contains(QStringLiteral("* - ")), qPrintable(w.statusText()));
#endif
        w.setWindowModified(false);
    }

    // A picture asked for in a workbook that was never saved is looked for in the Pictures folder (the one the person last took a picture from), never where the program happens to have been started.
    void pictureDialogsOpenInThePicturesFolder()
    {
        EditWindow e;
        QVERIFY(e.openBlank());
        CrunchWindow &w = e.win.w;
        w.show();
        QTemporaryDir pictures;
        QVERIFY(pictures.isValid());
        const QString was = Settings::get().value(QStringLiteral("dirs/pictures")).toString();
        auto restore = qScopeGuard([&] {
            if (was.isEmpty()) Settings::get().remove(QStringLiteral("dirs/pictures"));
            else Settings::get().setValue(QStringLiteral("dirs/pictures"), was);
        });
        Settings::get().setValue(QStringLiteral("dirs/pictures"), pictures.path());
        const QString want = QDir(pictures.path()).canonicalPath();
        for (const char *id : {"insert.picture", "page.background"}) {
            QString opened;
            withDialog([&] { w.act(QString::fromLatin1(id))->trigger(); }, QStringLiteral("QFileDialog"), [&](QDialog *dlg) {
                if (auto *chooser = qobject_cast<QFileDialog *>(dlg)) opened = QDir(chooser->directory().absolutePath()).canonicalPath();
            }, false);
            QVERIFY2(opened == want, id);
        }
        // (with no folder remembered: the Pictures folder of this computer when it is there, else the default folder; never the folder the program started in)
        Settings::get().remove(QStringLiteral("dirs/pictures"));
        const QString standard = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
        QCOMPARE(jp::picturesFolder(), !standard.isEmpty() && QDir(standard).exists() ? standard : jp::defaultFolder());
        QVERIFY(!jp::picturesFolder().isEmpty());
        // (a picture taken from a folder is remembered for the next one)
        jp::rememberPicturesFolder(pictures.filePath(QStringLiteral("a.png")));
        QCOMPARE(jp::picturesFolder(), pictures.path());
    }

    // With several windows hidden, Unhide Window asks which one, and brings back that one only.
    void unhideWindowAsksWhichOfSeveral()
    {
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"))})));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        w.show();
        w.act(QStringLiteral("win.new"))->trigger();
        w.act(QStringLiteral("win.new"))->trigger();
        QTRY_COMPARE(CrunchWindow::crunchWindows().size(), 3);
        QList<CrunchWindow *> others;
        for (CrunchWindow *c : CrunchWindow::crunchWindows())
            if (c != &w) others << c;
        QPointer<CrunchWindow> a(others[0]), b(others[1]);
        QTRY_VERIFY(a->hasWorkbook() && b->hasWorkbook());
        a->act(QStringLiteral("win.hide"))->trigger();
        b->act(QStringLiteral("win.hide"))->trigger();
        QVERIFY(!a->isVisible() && !b->isVisible());
        QStringList offered;
        w.setWindowPicker([&](const QStringList &titles) {
            offered = titles;
            return int(titles.size()) - 1;
        });
        w.act(QStringLiteral("win.unhide"))->trigger();
        QCOMPARE(offered.size(), 2);
        QVERIFY(offered[0] != offered[1]);   // (two views of one file: each can be told from the other)
        QVERIFY(!a->isVisible());
        QVERIFY(b->isVisible());
        w.setWindowPicker([](const QStringList &) { return -1; });
        // (a window shown again by hand is not offered)
        b->act(QStringLiteral("win.hide"))->trigger();
        QVERIFY(!b->isVisible());
        w.act(QStringLiteral("win.unhide"))->trigger();   // (the picker is cancelled: nothing comes back)
        QVERIFY(!a->isVisible() && !b->isVisible());
        a->close();
        b->close();
        QTRY_VERIFY(a.isNull() && b.isNull());
    }

    // The program quitting (the system's quit command, or the updater) must not lose work in a window that is hidden: it comes back into view and asks as a closing window does, Cancel there
    // cancels the quit and leaves the window shown, and a hidden window with nothing unsaved is not asked about.
    void quittingAsksAboutAHiddenWindowsUnsavedWork()
    {
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"))})));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        w.show();
        w.act(QStringLiteral("win.new"))->trigger();
        QTRY_COMPARE(CrunchWindow::crunchWindows().size(), 2);
        CrunchWindow *second = nullptr;
        for (CrunchWindow *c : CrunchWindow::crunchWindows())
            if (c != &w) second = c;
        QPointer<CrunchWindow> guard(second);
        QTRY_VERIFY(second->hasWorkbook());
        int asked = 0;
        CrunchWindow::Answer answer = CrunchWindow::Answer::Cancel;
        w.setAsker([&](const QString &, const QString &) {
            ++asked;
            return answer;
        });
        // (nothing unsaved: hidden, it is not asked about, and the quit goes on)
        w.act(QStringLiteral("win.hide"))->trigger();
        QVERIFY(!w.isVisible());
        QVERIFY(AppWindow::hiddenWindowsReadyToQuit());
        QCOMPARE(asked, 0);
        QVERIFY(!w.isVisible());
        // (a change made, then hidden: the window is hidden with it, as it always could be)
        w.act(QStringLiteral("win.unhide"))->trigger();
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("5"));
        QVERIFY(e.settle());
        QVERIFY(w.session()->isModified());
        w.act(QStringLiteral("win.hide"))->trigger();
        QVERIFY(!w.isVisible());
        // the quit command: the hidden window is shown and asks; Cancel cancels the quit
        QEvent quit(QEvent::Quit);
        QCoreApplication::sendEvent(qApp, &quit);
        QVERIFY(!quit.isAccepted());
        QCOMPARE(asked, 1);
        QVERIFY(w.isVisible());
        QVERIFY(w.session()->isModified());
        QVERIFY(CrunchWindow::crunchWindows().contains(&w));
        // (hidden again, and the answer is Discard: the quit may go on, and the window has closed)
        w.act(QStringLiteral("win.hide"))->trigger();
        QVERIFY(!w.isVisible());
        answer = CrunchWindow::Answer::Discard;
        QVERIFY(AppWindow::hiddenWindowsReadyToQuit());
        QCOMPARE(asked, 2);
        QVERIFY(!w.isVisible());
        second->close();
        QTRY_VERIFY(guard.isNull());
    }

    // Allow Edit Ranges: a range with no password lets its cells be changed on a protected sheet; one with a password does once the password is given; the rest stay locked.
    void aProtectedSheetLeavesItsEditRangesOpen()
    {
        EditWindow e;
        QVERIFY(e.open(rangesBook()));
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(s->protectionOf(0).editRanges.size(), 2);
        QCOMPARE(s->protectionOf(0).editRanges[1].title, QStringLiteral("Secret"));
        QCOMPARE(s->protectionOf(0).editRanges[1].password.legacy, QStringLiteral("CBEB"));
        QVERIFY(s->canEditCell(0, 0, 0));      // A1: in "Open"
        QVERIFY(!s->canEditCell(0, 0, 1));     // B1: locked
        QVERIFY(!s->canEditCell(0, 0, 2));     // C1: "Secret" is closed
        QCOMPARE(s->passwordRangeAt(0, 0, 2), QStringLiteral("Secret"));
        QVERIFY(s->passwordRangeAt(0, 0, 1).isEmpty());
        QVERIFY(s->openEditRange(0, QStringLiteral("Secret")));
        QVERIFY(s->canEditCell(0, 0, 2));
        QVERIFY(s->type(0, 0, 0, QStringLiteral("7")).ok);
        QVERIFY(!s->type(0, 0, 1, QStringLiteral("7")).ok);
    }

    // The dialog's ranges go in as one step of Undo, a typed password is kept only as its hash, the file holds them right after the sheet's protection, and a range left alone keeps what the file had.
    void editRangesAreKeptWithTheirHashAndRoundTrip()
    {
        EditWindow e;
        QVERIFY(e.open(rangesBook()));
        e.win.w.anchorHooks().editRangesAsker = [](EditRangesRequest *r) {
            EditRange mine;
            mine.title = QStringLiteral("Mine");
            mine.sqref = QStringLiteral("B1:B2");
            r->ranges.append(mine);
            r->passwords.insert(QStringLiteral("Mine"), QStringLiteral("correct horse"));
            return true;
        };
        e.win.w.act(QStringLiteral("protect.editRanges"))->trigger();
        crunch::EditSession *s = e.win.w.session();
        QTRY_COMPARE_WITH_TIMEOUT(s->protectionOf(0).editRanges.size(), 3, 60000);   // (a SHA-512 password hash: over 5 s on a busy Windows runner, Nov 15)
        const EditRange mine = s->protectionOf(0).editRanges[2];
        QCOMPARE(mine.password.algorithm, QStringLiteral("SHA-512"));
        QVERIFY(!mine.password.hash.isEmpty());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        const QByteArray xml = savedPart(e.path, QStringLiteral("xl/worksheets/sheet1.xml"));
        const int prot = xml.indexOf("<sheetProtection"), ranges = xml.indexOf("<protectedRanges"), after = xml.indexOf("</protectedRanges>");
        QVERIFY2(prot >= 0 && ranges > prot && after > ranges, xml.constData());
        QVERIFY(!xml.contains("correct horse"));
        QVERIFY(xml.contains("password=\"CBEB\"") && xml.contains("name=\"Mine\"") && xml.contains("algorithmName=\"SHA-512\""));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QCOMPARE(second.w.session()->protectionOf(0).editRanges.size(), 3);
        QVERIFY(second.w.session()->protectionOf(0).editRanges[2] == mine);
        QVERIFY(second.w.session()->protectionOf(0).editRanges[0].password.legacy.isEmpty());
        // Undo puts the file's ranges back
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QTRY_COMPARE_WITH_TIMEOUT(s->protectionOf(0).editRanges.size(), 2, 60000);
    }

    // Typing in a cell of a range that has a password asks for it; the right one opens the range for the rest of the session, a wrong one leaves it closed.
    void aCellOfARangeWithAPasswordAsksForIt()
    {
        EditWindow e;
        QVERIFY(e.open(rangesBook()));
        QString answer = QStringLiteral("nope");
        int asked = 0;
        e.win.w.anchorHooks().passwordAsker = [&](PasswordRequest *r) {
            ++asked;
            r->password = answer;
            return true;
        };
        e.select(QStringLiteral("C1"));
        e.type(QStringLiteral("9"));
        QTRY_COMPARE(asked, 1);
        QTRY_VERIFY(!e.win.told.isEmpty());   // (the password was wrong)
        QVERIFY(!e.win.w.session()->canEditCell(0, 0, 2));
        answer = QStringLiteral("test");
        e.type(QStringLiteral("9"));
        QTRY_VERIFY(e.win.w.session()->canEditCell(0, 0, 2));
        QCOMPARE(asked, 2);
        QTRY_VERIFY(e.win.w.isEditing());
    }

    // Print scaled to a paper size: every sheet of the job is that paper (turned the way the page lies), with the page shrunk or grown to fit it; the preview and the PDF both show it.
    void pagesCanBeScaledToAPaperSize()
    {
        QString rows;
        for (int r = 1; r <= 100; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c></row>").arg(r);
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rows)})));
        QString why;
        crunch::PrintJobOptions options;
        std::unique_ptr<crunch::PrintJob> plain = e.win.w.makePrintJob(options, &why);
        QVERIFY2(plain, qPrintable(why));
        QCOMPARE(plain->sheetFor({0}, 1), QSizeF(612, 792));
        options.scaleToPaper = 9;   // A4
        std::unique_ptr<crunch::PrintJob> job = e.win.w.makePrintJob(options, &why);
        QVERIFY2(job, qPrintable(why));
        double w = 0, h = 0;
        jp::office::sheet::paperSizePoints(9, &w, &h);
        QCOMPARE(job->sheetFor({0}, 1), QSizeF(w, h));
        QCOMPARE(job->pageSize(0), QSizeF(612, 792));   // (the page itself is as it was)
        const QImage sheet = job->previewSheet({0}, 1, 300);
        QVERIFY(!sheet.isNull());
        QCOMPARE(sheet.height(), int(std::lround(300 * h / w)));
        // the page is put in the middle, a little smaller than the sheet is wide: the strip at the left edge is white and the text is inside
        bool inkAtEdge = false, inkInside = false;
        for (int y = 0; y < sheet.height(); ++y) {
            if (qGray(sheet.pixel(0, y)) < 200) inkAtEdge = true;
            for (int x = 20; x < 280; ++x)
                if (qGray(sheet.pixel(x, y)) < 100) inkInside = true;
        }
        QVERIFY(!inkAtEdge);
        QVERIFY(inkInside);
    }

    // The Print screen: Scale to paper writes a PDF whose sheets are that paper, and with several pages on a sheet the preview is of the sheet and counts sheets.
    void thePrintScreenScalesToPaperAndPreviewsTheSheet()
    {
        QString rows;
        for (int r = 1; r <= 100; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c></row>").arg(r);
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rows)})));
        CrunchWindow &w = e.win.w;
        const QString target = e.folder.dir.filePath(QStringLiteral("scaled.pdf"));
        w.setSavePicker([&](const QString &, const QString &) { return target; });
        w.act(QStringLiteral("file.print"))->trigger();
        QComboBox *printer = w.findChild<QComboBox *>(QStringLiteral("printPrinter"));
        printer->setCurrentIndex(printer->count() - 1);
        QComboBox *scale = w.findChild<QComboBox *>(QStringLiteral("printScaleToPaper"));
        QVERIFY(scale);
        QComboBox *per = w.findChild<QComboBox *>(QStringLiteral("printPerSheet"));
        QLabel *page = w.findChild<QLabel *>(QStringLiteral("printPage"));
        QTRY_COMPARE(page->text(), QStringLiteral("Page 1 of 3"));
        per->setCurrentIndex(per->findData(2));
        QTRY_COMPARE(page->text(), QStringLiteral("Sheet 1 of 2"));
        per->setCurrentIndex(per->findData(1));
        scale->setCurrentIndex(scale->findData(9));
        QTRY_COMPARE(page->text(), QStringLiteral("Sheet 1 of 3"));
        w.findChild<QPushButton *>(QStringLiteral("printButton"))->click();
        QFile f(target);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray pdf = f.readAll();
        QVERIFY(pdf.startsWith("%PDF-"));
        QVERIFY2(QRegularExpression("/MediaBox \\[0 0 59[45]").match(QString::fromLatin1(pdf)).hasMatch(), "the sheets are not A4");
    }

    // A web page opens as a workbook: each table is a sheet; a cell a neighbor spans over is blank, not shifted; a cell that reads as a formula stays text; the text outside the tables is not read.
    void aWebPageOpensAsAWorkbookOfItsTables()
    {
        const QByteArray page = "<html><head><title>Report</title></head><body><p>Intro</p><table><tr><th>Name</th><th>Qty</th><th>Note</th></tr>"
                                "<tr><td rowspan=\"2\">Apples</td><td>3</td><td>=1+1</td></tr><tr><td>4</td><td>x &amp; y</td></tr></table>"
                                "<p>Then</p><table><tr><td>Only</td><td>1,250.5</td></tr></table></body></html>";
        EditWindow e;
        QVERIFY(e.open(page, QStringLiteral("report.html")));
        QVERIFY(e.settle());
        const auto &sheets = e.win.w.session()->workbook()->info().sheets;
        QCOMPARE(int(sheets.size()), 2);
        QCOMPARE(sheets[0].name, QStringLiteral("Table1"));
        QCOMPARE(sheets[1].name, QStringLiteral("Table2"));
        QCOMPARE(e.shownAt(QStringLiteral("A1")), QStringLiteral("Name"));
        QCOMPARE(e.shownAt(QStringLiteral("A2")), QStringLiteral("Apples"));
        QCOMPARE(e.shownAt(QStringLiteral("B2")), QStringLiteral("3"));
        QVERIFY(e.shownAt(QStringLiteral("A3")).isEmpty());
        QCOMPARE(e.shownAt(QStringLiteral("B3")), QStringLiteral("4"));
        QCOMPARE(e.shownAt(QStringLiteral("C3")), QStringLiteral("x & y"));
        QVERIFY(!e.win.w.session()->calculation()->content(0, 1, 2, false).isFormula);
        // a page with no table is said not to be a workbook
        const QString plain = e.folder.write(QStringLiteral("plain.html"), QByteArray("<html><body><p>No table here</p></body></html>"));
        jp::office::sheet::Workbook book;
        QString why;
        QVERIFY(!book.openFile(plain, &why));
        QVERIFY2(why.contains(QStringLiteral("no table")), qPrintable(why));
    }

    // Options > General: the settings use the page, not only its top third (the dialog JeffWrite, JeffDeck, and JeffPub show too).
    void theGeneralPageOfOptionsFillsTheDialog()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        CrunchWindow &w = e.win.w;
        withDialog([&] { w.act(QStringLiteral("file.options"))->trigger(); }, QStringLiteral("optionsDialog"), [](QDialog *d) { optionschecks::checkTheGeneralPageFillsTheDialog(d); }, false);
    }

    // Options: Editing has "edit directly in cells" (off: the entry goes to the formula bar), Display has the gridline color, the zoom of a new workbook, and the standard width of the sheet's columns,
    // and Privacy takes the names out of the properties on save.
    void theOptionsKeepEditInCellGridColorZoomWidthAndPrivacy()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        CrunchWindow &w = e.win.w;
        QVERIFY(w.editInCell());
        auto *watch = new QTimer(&w);
        watch->setInterval(10);
        connect(watch, &QTimer::timeout, watch, [watch] {
            QWidget *dialog = QApplication::activeModalWidget();
            if (!dialog || dialog->findChildren<QCheckBox *>(QStringLiteral("optionEditInCell")).isEmpty()) return;
            watch->stop();
            dialog->findChild<QCheckBox *>(QStringLiteral("optionEditInCell"))->setChecked(false);
            dialog->findChild<QPushButton *>(QStringLiteral("optionGridColor"))->setProperty("color", QColor(0x33, 0x66, 0x99));
            dialog->findChild<QSpinBox *>(QStringLiteral("optionDefaultZoom"))->setValue(150);
            dialog->findChild<QDoubleSpinBox *>(QStringLiteral("optionStandardWidth"))->setValue(20);
            dialog->findChild<QCheckBox *>(QStringLiteral("optionRemovePersonal"))->setChecked(true);
            if (auto *buttons = dialog->findChild<QDialogButtonBox *>()) buttons->button(QDialogButtonBox::Ok)->click();
        });
        watch->start();
        w.act(QStringLiteral("file.options"))->trigger();
        QVERIFY(!w.editInCell());
        QCOMPARE(w.gridlineColor(), QColor(0x33, 0x66, 0x99));
        QCOMPARE(w.defaultZoom(), 150);
        QVERIFY(w.removePersonalOnSave());
        QCOMPARE(Settings::get().value(QStringLiteral("crunch/gridColor")).toString(), QStringLiteral("#336699"));
        // the standard width is the sheet's: 20 characters
        const double standard = w.session()->calculation()->sheet(0).format.defaultColWidth;
        QVERIFY2(standard > 20 && standard < 21.5, qPrintable(QString::number(standard)));
        // typing in a cell now goes to the formula bar
        e.select(QStringLiteral("E1"));
        QTest::keyClick(e.view(), '5');
        QVERIFY(w.isEditing());
        QVERIFY(w.editingInFormulaBar());
        e.key(Qt::Key_Escape);
        // a new workbook starts at the zoom
        EditWindow fresh;
        QVERIFY(fresh.openBlank());
        QCOMPARE(int(std::lround(fresh.view()->zoom() * 100)), 150);
        w.setEditInCell(true);
        w.setRemovePersonalOnSave(false);
    }

    // Options > Display shows or hides the sheet tabs and the scroll bars (kept for the person), and offers the choice of how notes are shown.
    void theDisplayOptionsHideTheSheetTabsAndTheScrollBars()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        CrunchWindow &w = e.win.w;
        // (the three choices are the program's, kept in its settings: put back on every exit, so that a failure leaves none behind)
        struct Restore {
            CrunchWindow &w;
            ~Restore()
            {
                w.setSheetTabsShown(true);
                w.setScrollBarsShown(true);
                w.setNoteDisplay(0);
            }
        } restore{w};
        w.setSheetTabsShown(true);
        w.setScrollBarsShown(true);
        w.setNoteDisplay(0);
        QVERIFY(!w.sheetTabs()->parentWidget()->isHidden());
        auto *watch = new QTimer(&w);
        watch->setInterval(10);
        connect(watch, &QTimer::timeout, watch, [watch] {
            QWidget *dialog = QApplication::activeModalWidget();
            if (!dialog || dialog->findChildren<QCheckBox *>(QStringLiteral("optionSheetTabs")).isEmpty()) return;
            watch->stop();
            dialog->findChild<QCheckBox *>(QStringLiteral("optionSheetTabs"))->setChecked(false);
            dialog->findChild<QCheckBox *>(QStringLiteral("optionScrollBars"))->setChecked(false);
            auto *notes = dialog->findChild<QComboBox *>(QStringLiteral("optionNoteDisplay"));
            notes->setCurrentIndex(notes->findData(1));
            if (auto *buttons = dialog->findChild<QDialogButtonBox *>()) buttons->button(QDialogButtonBox::Ok)->click();
        });
        watch->start();
        w.act(QStringLiteral("file.options"))->trigger();
        QVERIFY(!w.sheetTabsShown());
        QVERIFY(!w.scrollBarsShown());
        QVERIFY(w.sheetTabs()->parentWidget()->isHidden());
        QCOMPARE(e.view()->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
        QCOMPARE(e.view()->verticalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
        QCOMPARE(w.noteDisplay(), 1);
        QCOMPARE(Settings::get().value(QStringLiteral("crunch/showSheetTabs")).toBool(), false);
        // (a workbook opened later in the window keeps the tabs hidden)
        EditWindow again;
        QVERIFY(again.open(editBook()));
        QVERIFY(again.win.w.sheetTabs()->parentWidget()->isHidden());
        QCOMPARE(again.view()->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
        w.setSheetTabsShown(true);
        w.setScrollBarsShown(true);
        w.setNoteDisplay(0);
        QVERIFY(!w.sheetTabs()->parentWidget()->isHidden());
        QCOMPARE(e.view()->horizontalScrollBarPolicy(), Qt::ScrollBarAsNeeded);
    }

    // Options > Formulas sets how the open workbook works out its formulas (calculation by hand, the rounds of going round a circular formula): one step of Undo, nothing when nothing was
    // changed, and the file the window saves holds it and opens with it.
    void theFormulasOptionsSetTheCalculationOfTheWorkbookAndAreSaved()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        // (nothing changed: no step of Undo)
        const int steps = w.undoStack()->count();
        answerFormulasOptions(w, [](QWidget *) {});
        QCOMPARE(w.undoStack()->count(), steps);
        answerFormulasOptions(w, [](QWidget *dialog) {
            auto *mode = dialog->findChild<QComboBox *>(QStringLiteral("optionCalcMode"));
            mode->setCurrentIndex(mode->findData(int(jp::office::sheet::CalcMode::Manual)));
            dialog->findChild<QCheckBox *>(QStringLiteral("optionCalcBeforeSave"))->setChecked(false);
            dialog->findChild<QCheckBox *>(QStringLiteral("optionIterate"))->setChecked(true);
            dialog->findChild<QSpinBox *>(QStringLiteral("optionIterations"))->setValue(50);
            dialog->findChild<QLineEdit *>(QStringLiteral("optionIterationChange"))->setText(QLocale().toString(0.01));
        });
        QCOMPARE(w.undoStack()->count(), steps + 1);
        crunch::CalcSettings s = w.session()->calcSettings();
        QVERIFY(s.mode == jp::office::sheet::CalcMode::Manual && !s.calcOnSave && s.iterate && s.count == 50 && s.delta == 0.01);
        QVERIFY(w.act(QStringLiteral("formulas.calcManual"))->isChecked());
        // (the file the window saves holds it, and a window that opens the file has it)
        QSignalSpy saved(&w, &CrunchWindow::saved);
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        jp::office::Package pk;
        QString why;
        QVERIFY(pk.readLazyFile(e.path, &why));
        const QByteArray book = pk.part(QStringLiteral("xl/workbook.xml"));
        QVERIFY2(book.contains("calcMode=\"manual\"") && book.contains("iterate=\"1\"") && book.contains("iterateCount=\"50\""), book.constData());
        w.undoStack()->undo();
        QVERIFY(w.session()->calcSettings().mode == jp::office::sheet::CalcMode::Auto);
        QVERIFY(w.act(QStringLiteral("formulas.calcAuto"))->isChecked());
    }

    // A maximum change a workbook has that is smaller than the page's old six decimals (1e-7) is shown whole, and pressing OK with nothing changed writes nothing: no step of Undo, and the
    // workbook is not marked as changed. The page says that the settings belong to the workbook.
    void aSmallMaximumChangeIsShownWholeAndKeptWhenNothingIsChanged()
    {
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"))}, QByteArray(), QString(), QStringLiteral("iterate=\"1\" iterateCount=\"20\" iterateDelta=\"1e-7\""))));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        QCOMPARE(w.session()->calcSettings().delta, 1e-7);
        const int steps = w.undoStack()->count();
        QVERIFY(!w.session()->isModified());
        double shown = -1;
        bool belongs = false;
        answerFormulasOptions(w, [&](QWidget *dialog) {
            bool ok = false;
            shown = QLocale().toDouble(dialog->findChild<QLineEdit *>(QStringLiteral("optionIterationChange"))->text(), &ok);
            if (!ok) shown = -2;
            for (QLabel *label : dialog->findChildren<QLabel *>())
                if (label->text().contains(QLatin1String("belong to this workbook"))) belongs = true;
        });
        QCOMPARE(shown, 1e-7);
        QVERIFY(belongs);
        QCOMPARE(w.undoStack()->count(), steps);
        QVERIFY(!w.session()->isModified());
        QCOMPARE(w.session()->calcSettings().delta, 1e-7);
        // (a change to another field leaves the small value as it is)
        answerFormulasOptions(w, [](QWidget *dialog) { dialog->findChild<QSpinBox *>(QStringLiteral("optionIterations"))->setValue(30); });
        QCOMPARE(w.undoStack()->count(), steps + 1);
        QCOMPARE(w.session()->calcSettings().count, 30);
        QCOMPARE(w.session()->calcSettings().delta, 1e-7);
        // (and a value typed in the scientific form is taken)
        answerFormulasOptions(w, [](QWidget *dialog) { dialog->findChild<QLineEdit *>(QStringLiteral("optionIterationChange"))->setText(QLocale().toString(2.5e-9, 'g')); });
        QCOMPARE(w.session()->calcSettings().delta, 2.5e-9);
    }

    // The settings are saved through every format the app writes, and read back by the app: the newer format and the old binary one keep all of them; the open-document one keeps the rounds and the
    // change but has no place for calculating by hand, and the copy's report says so.
    void theFormulasSettingsSurviveEveryFormatTheAppWrites()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        answerFormulasOptions(w, [](QWidget *dialog) {
            auto *mode = dialog->findChild<QComboBox *>(QStringLiteral("optionCalcMode"));
            mode->setCurrentIndex(mode->findData(int(jp::office::sheet::CalcMode::Manual)));
            dialog->findChild<QCheckBox *>(QStringLiteral("optionCalcBeforeSave"))->setChecked(false);
            dialog->findChild<QCheckBox *>(QStringLiteral("optionIterate"))->setChecked(true);
            dialog->findChild<QSpinBox *>(QStringLiteral("optionIterations"))->setValue(50);
            dialog->findChild<QLineEdit *>(QStringLiteral("optionIterationChange"))->setText(QLocale().toString(1e-7, 'g'));
        });
        const crunch::CalcSettings set = w.session()->calcSettings();
        QVERIFY(set.mode == jp::office::sheet::CalcMode::Manual && !set.calcOnSave && set.iterate && set.count == 50 && set.delta == 1e-7);
        // (a window that opens a file the app wrote: the settings it has)
        auto reopened = [&](const QString &path) {
            auto again = std::make_unique<Window>();
            if (!again->open(path)) again.reset();
            return again;
        };
        {
            QSignalSpy saved(&w, &CrunchWindow::saved);
            QVERIFY(w.save());
            QVERIFY2(savedOk(saved), "the save failed");
            const auto again = reopened(e.copyOfFile());
            QVERIFY(again);
            QVERIFY(again->w.session()->calcSettings() == set);
        }
        for (const QString &kind : {QStringLiteral("xls"), QStringLiteral("ods")}) {
            e.win.told.clear();
            const QString copy = e.folder.dir.filePath(QStringLiteral("copy.") + kind);
            QSignalSpy exported(&w, &CrunchWindow::copyExported);
            QVERIFY(w.saveAs(copy, true));
            QVERIFY(exported.count() > 0 || exported.wait(20000));
            QVERIFY2(exported.first().at(1).toBool(), qPrintable(e.win.told.join(QLatin1Char('|'))));
            const auto again = reopened(copy);
            QVERIFY(again);
            const crunch::CalcSettings got = again->w.session()->calcSettings();
            QVERIFY(got.iterate && got.count == 50 && got.delta == 1e-7);
            const bool noteTold = e.win.told.join(QLatin1Char('|')).contains(QLatin1String("calculation set by hand or without data tables"));
            if (kind == QLatin1String("xls")) {
                QVERIFY(got.mode == jp::office::sheet::CalcMode::Manual && !got.calcOnSave);
                QVERIFY2(!noteTold, qPrintable(e.win.told.join(QLatin1Char('|'))));
            } else {
                QVERIFY(got.mode == jp::office::sheet::CalcMode::Auto);
                QVERIFY2(noteTold, qPrintable(e.win.told.join(QLatin1Char('|'))));
            }
        }
    }

    // Edit ranges move with inserted and deleted rows and columns, as one step of Undo with the edit; a range cut by a deleted column shrinks, one taken out whole is gone, and the file holds the new cells.
    void editRangesFollowInsertedAndDeletedLines()
    {
        QString rows;
        for (int r = 1; r <= 4; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>1</v></c><c r=\"B%1\"><v>2</v></c><c r=\"C%1\"><v>3</v></c></row>").arg(r);
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rows, QStringLiteral("<protectedRanges><protectedRange sqref=\"A1:A2\" name=\"Open\"/>"
                                                                "<protectedRange sqref=\"B1:D4\" name=\"Wide\"/></protectedRanges>"))})));
        crunch::EditSession *s = e.win.w.session();
        auto cells = [&] {
            QStringList out;
            for (const EditRange &r : s->protectionOf(0).editRanges) out << r.title + QLatin1Char('=') + r.sqref;
            return out.join(QLatin1Char(' '));
        };
        QCOMPARE(cells(), QStringLiteral("Open=A1:A2 Wide=B1:D4"));
        QVERIFY(s->insertRows(0, 0, 1).ok);   // a row above both
        QCOMPARE(cells(), QStringLiteral("Open=A2:A3 Wide=B2:D5"));
        QVERIFY(s->deleteColumns(0, 2, 1).ok);   // column C, inside "Wide"
        QCOMPARE(cells(), QStringLiteral("Open=A2:A3 Wide=B2:C5"));
        QVERIFY(s->deleteColumns(0, 0, 1).ok);   // column A: "Open" is gone, "Wide" moves left
        QTRY_COMPARE(cells(), QStringLiteral("Wide=A2:B5"));
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QTRY_COMPARE(cells(), QStringLiteral("Open=A2:A3 Wide=B2:C5"));
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QTRY_COMPARE(cells(), QStringLiteral("Open=A2:A3 Wide=B2:D5"));
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QTRY_COMPARE(cells(), QStringLiteral("Open=A1:A2 Wide=B1:D4"));
        e.win.w.act(QStringLiteral("edit.redo"))->trigger();
        e.win.w.act(QStringLiteral("edit.redo"))->trigger();
        QTRY_COMPARE(cells(), QStringLiteral("Open=A2:A3 Wide=B2:C5"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        const QByteArray xml = savedPart(e.path, QStringLiteral("xl/worksheets/sheet1.xml"));
        QVERIFY2(xml.contains("sqref=\"A2:A3\"") && xml.contains("sqref=\"B2:C5\""), xml.constData());
    }

    // Insert and Delete Cells (shift down, up, right, left) move the edit ranges as other references move, in the edit's own step of Undo, and the file holds them.
    void editRangesFollowInsertedAndDeletedCells()
    {
        QString rows;
        for (int r = 1; r <= 6; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>1</v></c><c r=\"B%1\"><v>2</v></c><c r=\"C%1\"><v>3</v></c></row>").arg(r);
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rows, QStringLiteral("<protectedRanges><protectedRange sqref=\"A3:A4\" name=\"Down\"/>"
                                                                "<protectedRange sqref=\"B2:C2\" name=\"Right\"/></protectedRanges>"))})));
        crunch::EditSession *s = e.win.w.session();
        auto cells = [&] {
            QStringList out;
            for (const EditRange &r : s->protectionOf(0).editRanges) out << r.title + QLatin1Char('=') + r.sqref;
            return out.join(QLatin1Char(' '));
        };
        QVERIFY(s->insertCells(0, rangeOf(QStringLiteral("A1:A2")), true).ok);   // two cells down in column A
        QTRY_COMPARE(cells(), QStringLiteral("Down=A5:A6 Right=B2:C2"));
        QVERIFY(s->insertCells(0, rangeOf(QStringLiteral("A2:A2")), false).ok);   // one cell right in row 2: "Right" is whole inside that row, so it moves
        QTRY_COMPARE(cells(), QStringLiteral("Down=A5:A6 Right=C2:D2"));
        QVERIFY(s->deleteCells(0, rangeOf(QStringLiteral("A1:A2")), true).ok);   // shift up: back
        QTRY_COMPARE(cells(), QStringLiteral("Down=A3:A4 Right=C2:D2"));
        QVERIFY(s->deleteCells(0, rangeOf(QStringLiteral("A1:A1")), true).ok);
        QTRY_COMPARE(cells(), QStringLiteral("Down=A2:A3 Right=C2:D2"));
        QVERIFY(s->insertCells(0, rangeOf(QStringLiteral("A2:C2")), false).ok);   // a whole row of cells shifted right: "Right" moves
        QTRY_COMPARE(cells(), QStringLiteral("Down=A2:A3 Right=F2:G2"));
        QVERIFY(s->deleteCells(0, rangeOf(QStringLiteral("A2:C2")), false).ok);   // shift left: back
        QTRY_COMPARE(cells(), QStringLiteral("Down=A2:A3 Right=C2:D2"));
        QVERIFY(s->deleteCells(0, rangeOf(QStringLiteral("C2:C2")), false).ok);   // one cell of "Right" taken out: it shrinks
        QTRY_COMPARE(cells(), QStringLiteral("Down=A2:A3 Right=C2"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        const QByteArray xml = savedPart(e.path, QStringLiteral("xl/worksheets/sheet1.xml"));
        QVERIFY2(xml.contains("sqref=\"A2:A3\"") && xml.contains("sqref=\"C2\""), xml.constData());
    }

    // Undo of an edit of cells brings the ranges back with it.
    void undoOfAnEditOfCellsBringsTheEditRangesBack()
    {
        QString rows;
        for (int r = 1; r <= 6; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>1</v></c></row>").arg(r);
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rows, QStringLiteral("<protectedRanges><protectedRange sqref=\"A3:A4\" name=\"Down\"/></protectedRanges>"))})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->insertCells(0, rangeOf(QStringLiteral("A1:A2")), true).ok);
        QTRY_COMPARE(s->protectionOf(0).editRanges[0].sqref, QStringLiteral("A5:A6"));
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QTRY_COMPARE(s->protectionOf(0).editRanges[0].sqref, QStringLiteral("A3:A4"));
    }

    // An edit range's password is kept as its salted hash (never the text), and one the file holds in the older form is still checked.
    void anEditRangePasswordIsHashedAndTheOlderFormIsChecked()
    {
        const EditRange legacy = [] { EditRange r; r.password.legacy = QStringLiteral("CBEB"); return r; }();
        QCOMPARE(jp::office::sheet::checkPassword(legacy.password, QStringLiteral("test")), jp::office::sheet::PasswordResult::Match);
        QCOMPARE(jp::office::sheet::checkPassword(legacy.password, QStringLiteral("nope")), jp::office::sheet::PasswordResult::Wrong);
        EditRange made;
        QVERIFY(jp::office::sheet::makePasswordHash(QStringLiteral("correct horse"), &made.password));
        made.title = QStringLiteral("T");
        made.sqref = QStringLiteral("A1");
        jp::office::sheet::SheetProtection p;
        p.editRanges.append(made);
        const QByteArray xml = jp::office::sheet::protectedRangesElement(p, QByteArray());
        QVERIFY2(xml.contains("algorithmName=\"SHA-512\"") && xml.contains("hashValue=\"") && xml.contains("saltValue=\"") && xml.contains("spinCount=\"100000\""), xml.constData());
        QVERIFY(!xml.contains("correct horse") && !xml.contains(" password="));
        QCOMPARE(jp::office::sheet::checkPassword(made.password, QStringLiteral("correct horse")), jp::office::sheet::PasswordResult::Match);
    }

private:
    QLocale m_localeBefore;
    std::unique_ptr<PinnedLocale> m_pin;
};

JP_TEST_CLASS(CrunchC12FileTests)
#include "tst_crunch_c12file.moc"
