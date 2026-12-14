// JeffCrunch's menu of a picture on a sheet (a right click, and the menu key), and Change Picture > From Clipboard. The picture is made in code; the pixels are read off the window as it draws them.

#include "../isolatesettings.h"
#include "crunchwindowhelpers.h"
#include "grid/gridview.h"
#include "grid/objectlayer.h"
#include "core/sheetobjects.h"

#include "app/theme.h"
#include <QAction>
#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QRandomGenerator>
#include <QMenu>
#include <QMimeData>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>

using namespace jp;
using namespace crunchtest;

namespace {

const QColor kRed(220, 20, 20), kBlue(20, 20, 220);

struct Seen {
    bool opened = false;
    QStringList texts;
    QList<QAction *> actions;
};

void gather(const QMenu *menu, Seen *seen)
{
    for (QAction *a : menu->actions()) {
        if (a->isSeparator()) continue;
        seen->texts << a->text();
        seen->actions << a;
        if (a->menu()) gather(a->menu(), seen);
    }
}

// The menu that is up now (it is shown without a loop of its own), as it is; then it is closed.
Seen takeMenu(const QString &shot = QString())
{
    Seen seen;
    for (int tries = 0; tries < 250 && !qobject_cast<QMenu *>(QApplication::activePopupWidget()); ++tries) QTest::qWait(20);
    if (auto *m = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
        seen.opened = true;
        gather(m, &seen);
        if (!shot.isEmpty()) m->grab().save(shot);
        m->close();
    }
    return seen;
}

QByteArray pngOf(int w, int h, QColor color)
{
    QImage image(w, h, QImage::Format_RGB32);
    image.fill(color);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

QRect boxOf(const QImage &image, QColor color)
{
    int x0 = image.width(), y0 = image.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x) {
            const QColor c = image.pixelColor(x, y);
            if (std::abs(c.red() - color.red()) < 30 && std::abs(c.green() - color.green()) < 30 && std::abs(c.blue() - color.blue()) < 30) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = std::max(y1, y);
            }
        }
    return x1 < 0 ? QRect() : QRect(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
}

struct ClipboardGuard {
    QMimeData *saved = new QMimeData;
    ClipboardGuard()
    {
        const QMimeData *now = QApplication::clipboard()->mimeData();
        if (now)
            for (const QString &f : now->formats()) saved->setData(f, now->data(f));
    }
    ~ClipboardGuard() { QApplication::clipboard()->setMimeData(saved); }
};

}

class CrunchObjectMenuTests : public QObject {
    Q_OBJECT

    static bool pictureOn(Window &win, const QTemporaryDir &dir, QColor color)
    {
        const QString path = dir.filePath(QStringLiteral("picture.png"));
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(pngOf(240, 120, color)) < 0) return false;
        f.close();
        return win.w.insertPictureFile(path);
    }

private Q_SLOTS:
    // A right click on a picture that is not picked picks it, and its menu has Cut, Copy, Paste, the four order commands, and Properties (this program's window for the size and the place).
    void aRightClickOnAnUnpickedPictureOffersTheObjectMenu()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Window win;
        QVERIFY(win.openBlank());
        QVERIFY(pictureOn(win, dir, kRed));
        crunch::SheetObjects *o = win.w.objects();
        const int id = o->layer()->selectedId();
        QVERIFY(id >= 0);
        QTRY_VERIFY(!o->layer()->deviceRect(id, grid::Pane::Body).isEmpty());
        o->layer()->select(-1);
        QVERIFY(o->layer()->selectedId() < 0);
        const QRect r = o->layer()->deviceRect(id, grid::Pane::Body);
        QTest::mouseClick(win.w.view()->viewport(), Qt::RightButton, Qt::NoModifier, r.center());
        QCOMPARE(o->layer()->selectedId(), id);
        const Seen seen = takeMenu();
        QVERIFY(seen.opened);
        for (const char *name : {"edit.cut", "edit.paste", "object.front", "object.forward", "object.backward", "object.back", "object.properties"}) {
            QAction *want = win.w.act(QString::fromLatin1(name));
            QVERIFY(want);
            QVERIFY2(seen.actions.contains(want), name);
        }
        QVERIFY(seen.texts.contains(QStringLiteral("Copy")));
        // (the entries are the window's own commands: each is off exactly when the ribbon's is)
        for (QAction *a : seen.actions)
            if (a->objectName().startsWith(QLatin1String("object.")) || a->objectName().startsWith(QLatin1String("edit."))) QCOMPARE(a->isEnabled(), win.w.act(a->objectName())->isEnabled());
    }

    // The menu key opens the same menu, where the picture is.
    void theMenuKeyOpensTheSameMenu()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Window win;
        QVERIFY(win.openBlank());
        QVERIFY(pictureOn(win, dir, kRed));
        crunch::SheetObjects *o = win.w.objects();
        const int id = o->layer()->selectedId();
        QVERIFY(id >= 0);
        QTRY_VERIFY(!o->layer()->deviceRect(id, grid::Pane::Body).isEmpty());
        win.w.view()->setFocus();
        QTRY_VERIFY(win.w.view()->hasFocus());
        o->layer()->select(id);   // (the person picked it with the grid in focus)
        QTest::keyClick(win.w.view(), Qt::Key_Menu);
        const Seen byKey = takeMenu();
        QVERIFY(byKey.opened);
        QVERIFY(byKey.actions.contains(win.w.act(QStringLiteral("object.properties"))));
        o->layer()->select(-1);
        QTest::mouseClick(win.w.view()->viewport(), Qt::RightButton, Qt::NoModifier, o->layer()->deviceRect(id, grid::Pane::Body).center());
        const Seen byMouse = takeMenu();
        QVERIFY(byMouse.opened);
        QCOMPARE(byKey.texts, byMouse.texts);
    }

    // Change Picture > From Clipboard: off while the clipboard holds no picture; with one, the picture is replaced where it is (the same box) as one step.
    void changePictureFromTheClipboard()
    {
        ClipboardGuard guard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Window win;
        QVERIFY(win.openBlank());
        QVERIFY(pictureOn(win, dir, kRed));
        crunch::SheetObjects *o = win.w.objects();
        const int id = o->layer()->selectedId();
        QVERIFY(id >= 0);
        QRect red;
        QTRY_VERIFY(!(red = boxOf(win.w.view()->viewport()->grab().toImage(), kRed)).isEmpty());
        QTRY_VERIFY(!o->layer()->deviceRect(id, grid::Pane::Body).isEmpty());
        const grid::ObjectBox box = o->layer()->boxNow(id);
        QApplication::clipboard()->setText(QStringLiteral("only words"));
        win.w.view()->selectCell(0, 0);
        o->layer()->select(id);
        QTRY_VERIFY(win.w.act(QStringLiteral("object.changePicture"))->isEnabled());
        QTRY_VERIFY(!win.w.act(QStringLiteral("object.changePictureClipboard"))->isEnabled());
        QImage blue(240, 120, QImage::Format_RGB32);
        blue.fill(kBlue);
        QApplication::clipboard()->setImage(blue);
        QTRY_VERIFY(win.w.act(QStringLiteral("object.changePictureClipboard"))->isEnabled());
        const int steps = win.w.undoStack()->count();
        win.w.act(QStringLiteral("object.changePictureClipboard"))->trigger();
        QCOMPARE(win.w.undoStack()->count(), steps + 1);
        const int now = o->layer()->selectedId();
        QVERIFY(now >= 0);
        QCOMPARE(o->layer()->boxNow(now).w, box.w);
        QCOMPARE(o->layer()->boxNow(now).h, box.h);
        QApplication::processEvents();
        QTRY_VERIFY(!boxOf(win.w.view()->viewport()->grab().toImage(), kBlue).isEmpty());
        const QImage after = win.w.view()->viewport()->grab().toImage();
        QVERIFY(boxOf(after, kRed).isEmpty());
        // (the same box, to the pixel its edge may fall on)
        const QRect shown = boxOf(after, kBlue);
        QVERIFY2(std::abs(shown.x() - red.x()) <= 2 && std::abs(shown.y() - red.y()) <= 2 && std::abs(shown.width() - red.width()) <= 3 && std::abs(shown.height() - red.height()) <= 3, "the same box");
        win.w.undoStack()->undo();
        QApplication::processEvents();
        QTRY_VERIFY(!boxOf(win.w.view()->viewport()->grab().toImage(), kRed).isEmpty());
        QVERIFY(boxOf(win.w.view()->viewport()->grab().toImage(), kBlue).isEmpty());
    }

    // A picture on the clipboard that would be longer than a workbook keeps (as a PNG) is refused with the notice the other routes of a picture give, and nothing changes.
    void aLargeClipboardPictureIsRefused()
    {
        ClipboardGuard guard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Window win;
        QVERIFY(win.openBlank());
        QVERIFY(pictureOn(win, dir, kRed));
        crunch::SheetObjects *o = win.w.objects();
        const int id = o->layer()->selectedId();
        QVERIFY(id >= 0);
        QTRY_VERIFY(!o->layer()->deviceRect(id, grid::Pane::Body).isEmpty());
        QImage noise(2400, 2400, QImage::Format_RGB32);   // (noise does not pack: its PNG is about 17 MB)
        QRandomGenerator rng(7);
        rng.fillRange(reinterpret_cast<quint32 *>(noise.bits()), noise.sizeInBytes() / 4);
        QApplication::clipboard()->setImage(noise);
        win.w.view()->selectCell(0, 0);
        o->layer()->select(id);
        QTRY_VERIFY(win.w.act(QStringLiteral("object.changePictureClipboard"))->isEnabled());
        const int steps = win.w.undoStack()->count();
        win.told.clear();
        win.w.act(QStringLiteral("object.changePictureClipboard"))->trigger();
        QCOMPARE(win.w.undoStack()->count(), steps);
        QCOMPARE(win.told.size(), 1);
        QVERIFY2(win.told.first().contains(QStringLiteral("larger than 16 MB")), qPrintable(win.told.first()));
    }

    // With JO_SHOT_DIR set: the menu of a picture, for looking at; skipped otherwise.
    void pictureOfTheMenu()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });   // (the theme the run started with)
        QTemporaryDir files;
        QVERIFY(files.isValid());
        Window win;
        QVERIFY(win.openBlank());
        QVERIFY(pictureOn(win, files, kRed));
        crunch::SheetObjects *o = win.w.objects();
        const int id = o->layer()->selectedId();
        QTRY_VERIFY(!o->layer()->deviceRect(id, grid::Pane::Body).isEmpty());
        QTest::mouseClick(win.w.view()->viewport(), Qt::RightButton, Qt::NoModifier, o->layer()->deviceRect(id, grid::Pane::Body).center());
        const Seen seen = takeMenu(dir + QStringLiteral("/crunch-object-menu.png"));
        QVERIFY(seen.opened);
    }
};

QTEST_MAIN(CrunchObjectMenuTests)
#include "tst_crunch_objmenu.moc"
