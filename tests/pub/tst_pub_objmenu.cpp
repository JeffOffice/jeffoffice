// JeffPub's menu of a picture, shape, or text box (a right click, and the menu key), and Change Picture > From Clipboard. The picture is made in code; the pixels are read off the slide as the
// window draws it.

#include "../isolatesettings.h"
#include "canvas/canvas.h"
#include "app/editor.h"
#include "app/picturetools.h"
#include "app/mainwindow.h"
#include "core/fonts.h"

#include "app/theme.h"
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QGuiApplication>
#include <QRandomGenerator>
#include <QContextMenuEvent>
#include <QMenu>
#include <QMimeData>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

using namespace jp;

// The clipboard belongs to the person where the platform is a real one: these tests run on the offscreen platform, whose clipboard is the program's own.
#define SKIP_UNLESS_OFFSCREEN() \
    if (QGuiApplication::platformName() != QLatin1String("offscreen")) QSKIP("the clipboard is the person's own unless the platform is offscreen")

namespace {

const QColor kRed(220, 20, 20), kBlue(20, 20, 220);

struct Seen {
    bool opened = false;
    QStringList texts;
    QList<QAction *> actions;
};

// A rectangle of the page as it is on the screen.
QRect onScreenRect(Canvas *cv, const QRectF &page)
{
    const QPoint a = cv->pageToView(page.topLeft()).toPoint(), b = cv->pageToView(page.bottomRight()).toPoint();
    return QRect(cv->viewport()->mapToGlobal(a), cv->viewport()->mapToGlobal(b)).normalized();
}

void gather(const QMenu *menu, Seen *seen)
{
    for (QAction *a : menu->actions()) {
        if (a->isSeparator()) continue;
        seen->texts << a->text();
        seen->actions << a;
        if (a->menu()) gather(a->menu(), seen);
    }
}

template <class F>
Seen menuSeenWhile(F open, const QString &shot = QString())
{
    Seen seen;
    int tries = 0;
    QTimer timer;
    timer.setInterval(20);
    QObject::connect(&timer, &QTimer::timeout, &timer, [&] {
        if (auto *m = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
            seen.opened = true;
            gather(m, &seen);
            if (!shot.isEmpty()) m->grab().save(shot);
            m->close();
            timer.stop();
        } else if (++tries > 250) {
            timer.stop();
        }
    });
    timer.start();
    open();
    return seen;
}

void rightClick(QWidget *viewport, const QPoint &at)
{
    QTest::mousePress(viewport, Qt::RightButton, Qt::NoModifier, at);
    QContextMenuEvent ask(QContextMenuEvent::Mouse, at, viewport->mapToGlobal(at));
    QApplication::sendEvent(viewport, &ask);
    QTest::mouseRelease(viewport, Qt::RightButton, Qt::NoModifier, at);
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

class PubObjectMenuTests : public QObject {
    Q_OBJECT

    static PictureItem *pictureOn(MainWindow &w, const QTemporaryDir &dir, QColor color)
    {
        w.editor()->setDocument(Document::blank(QSizeF(612, 792)));
        QImage image(200, 100, QImage::Format_RGB32);
        image.fill(color);
        const QString path = dir.filePath(QStringLiteral("picture.png"));
        if (!image.save(path)) return nullptr;
        w.insertFiles({path}, QPointF(-1, -1));
        return dynamic_cast<PictureItem *>(w.editor()->single());
    }

    void initTestCase() { initCore(); }

private Q_SLOTS:
    // A right click on a picture that is not picked picks it, and its menu has Cut, Copy, Paste, the four order commands, Size and Position, and Format, each the window's own command.
    void aRightClickOnAnUnpickedPictureOffersTheObjectMenu()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MainWindow w;
        w.resize(1440, 900);
        w.show();
        PictureItem *pic = pictureOn(w, dir, kRed);
        QVERIFY(pic);
        const QString id = pic->id;
        w.editor()->clearSelection();
        QVERIFY(w.editor()->selection().isEmpty());
        Canvas *cv = w.canvas();
        const QPoint at = cv->pageToView(pic->rect.center()).toPoint();
        const Seen seen = menuSeenWhile([&] { rightClick(cv->viewport(), at); });
        QVERIFY(seen.opened);
        QCOMPARE(w.editor()->selection(), QStringList{id});
        for (const char *name : {"edit.cut", "edit.copy", "edit.paste", "arr.front", "arr.forward", "arr.backward", "arr.back", "obj.sizePos", "obj.format", "pic.change", "pic.changeClipboard"}) {
            QAction *want = w.act(QString::fromLatin1(name));
            QVERIFY(want);
            QVERIFY2(seen.actions.contains(want), name);
        }
        // (the entries are the window's own commands, each as up to date as the ribbon's: a picked picture can be cut, copied, and moved in the order)
        for (const char *name : {"edit.cut", "edit.copy", "arr.front", "arr.back", "obj.sizePos", "obj.format"}) QVERIFY2(w.act(QString::fromLatin1(name))->isEnabled(), name);
    }

    // The menu key opens the same menu, where the picture is.
    void theMenuKeyOpensTheSameMenu()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MainWindow w;
        w.resize(1440, 900);
        w.show();
        PictureItem *pic = pictureOn(w, dir, kRed);
        QVERIFY(pic);
        Canvas *cv = w.canvas();
        cv->setFocus();
        QTRY_VERIFY(cv->hasFocus());
        QSignalSpy asked(cv, &Canvas::contextMenuWanted);
        const Seen byKey = menuSeenWhile([&] { QTest::keyClick(cv, Qt::Key_Menu); });
        QVERIFY(byKey.opened);
        QVERIFY(byKey.actions.contains(w.act(QStringLiteral("obj.sizePos"))));
        const QPoint at = cv->pageToView(pic->rect.center()).toPoint();
        // The menu is asked for on the picture (where the menu's own corner lands is the screen's to say).
        const QRect onScreen = onScreenRect(cv, pic->rect);
        QCOMPARE(asked.count(), 1);
        const QPoint P = asked.last().first().toPoint();
        QVERIFY2(onScreen.adjusted(-1, -1, 1, 1).contains(P), qPrintable(QStringLiteral("%1,%2 not in %3,%4 %5x%6").arg(P.x()).arg(P.y()).arg(onScreen.x()).arg(onScreen.y()).arg(onScreen.width()).arg(onScreen.height())));
        const Seen byMouse = menuSeenWhile([&] { rightClick(cv->viewport(), at); });
        QVERIFY(byMouse.opened);
        QVERIFY2(byKey.texts == byMouse.texts, qPrintable(byKey.texts.join(QLatin1Char('|')) + QStringLiteral("\n--\n") + byMouse.texts.join(QLatin1Char('|'))));
        // (Shift+F10 is the same request)
        const Seen byShiftF10 = menuSeenWhile([&] { QTest::keyClick(cv, Qt::Key_F10, Qt::ShiftModifier); });
        QVERIFY(byShiftF10.opened);
        QCOMPARE(byShiftF10.texts, byMouse.texts);
        QCOMPARE(asked.count(), 3);   // (the key, the click, Shift+F10)
        QVERIFY(onScreen.adjusted(-1, -1, 1, 1).contains(asked.last().first().toPoint()));
    }

    // Change Picture > From Clipboard: off while the clipboard holds no picture; with one, the picture shows in the frame the old one had, with its look, as one step.
    void changePictureFromTheClipboard()
    {
        SKIP_UNLESS_OFFSCREEN();
        ClipboardGuard guard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MainWindow w;
        w.resize(1440, 900);
        w.show();
        PictureItem *pic = pictureOn(w, dir, kRed);
        QVERIFY(pic);
        const QString id = pic->id;
        Editor *ed = w.editor();
        auto picture = [&] { return static_cast<PictureItem *>(ed->doc()->item(id)); };
        ed->beginChange(QStringLiteral("Dress"));
        picture()->maskShape = QStringLiteral("ellipse");
        picture()->altText = QStringLiteral("A red picture");
        ed->endChange();
        const QRectF frame = picture()->rect;
        const QString old = picture()->imageId;
        Canvas *cv = w.canvas();
        QApplication::processEvents();
        const QRect red = boxOf(cv->viewport()->grab().toImage(), kRed);
        QVERIFY(!red.isEmpty());
        QApplication::clipboard()->setText(QStringLiteral("only words"));
        QTRY_VERIFY(w.act(QStringLiteral("pic.change"))->isEnabled());
        QTRY_VERIFY(!w.act(QStringLiteral("pic.changeClipboard"))->isEnabled());
        QImage blue(200, 100, QImage::Format_RGB32);
        blue.fill(kBlue);
        QApplication::clipboard()->setImage(blue);
        QTRY_VERIFY(w.act(QStringLiteral("pic.changeClipboard"))->isEnabled());
        const int steps = ed->undoStack()->count();
        w.act(QStringLiteral("pic.changeClipboard"))->trigger();
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QVERIFY(picture()->imageId != old);
        QCOMPARE(picture()->rect, frame);
        QCOMPARE(picture()->maskShape, QStringLiteral("ellipse"));
        QCOMPARE(picture()->altText, QStringLiteral("A red picture"));
        QApplication::processEvents();
        const QImage after = cv->viewport()->grab().toImage();
        QVERIFY(boxOf(after, kRed).isEmpty());
        QVERIFY(!boxOf(after, kBlue).isEmpty());   // (the frame is the same one: its rectangle, in points, is compared above)
        ed->undo();
        QApplication::processEvents();
        QCOMPARE(picture()->imageId, old);
        QCOMPARE(picture()->rect, frame);
        QVERIFY(!boxOf(cv->viewport()->grab().toImage(), kRed).isEmpty());
    }

    // A picture on the clipboard longer than the limit (as a PNG) is refused as a picture from a file is, with the reason, and nothing changes; the same picture put in twice is one picture of the
    // publication.
    void aClipboardPictureIsHeldToTheByteLimitAndAddedOnce()
    {
        SKIP_UNLESS_OFFSCREEN();
        ClipboardGuard guard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MainWindow w;
        w.resize(1440, 900);
        w.show();
        PictureItem *pic = pictureOn(w, dir, kRed);
        QVERIFY(pic);
        const QString id = pic->id;
        Editor *ed = w.editor();
        const QString old = static_cast<PictureItem *>(ed->doc()->item(id))->imageId;
        QImage noise(120, 120, QImage::Format_RGB32);
        QRandomGenerator rng(7);
        for (int y = 0; y < noise.height(); ++y)
            for (int x = 0; x < noise.width(); ++x) noise.setPixel(x, y, rng.generate() | 0xff000000u);
        QApplication::clipboard()->setImage(noise);
        QString why;
        const int steps = ed->undoStack()->count();
        QVERIFY(!changePictureFromClipboard(ed, id, &why, 1000));   // (a limit of a thousand bytes: the picture's PNG is tens of thousands)
        QCOMPARE(why, QStringLiteral("The picture on the clipboard is too large to use."));
        QCOMPARE(ed->undoStack()->count(), steps);
        QCOMPARE(static_cast<PictureItem *>(ed->doc()->item(id))->imageId, old);
        // Within the limit, twice: one image more in the publication, not two.
        const int images = ed->doc()->images.size();
        QVERIFY(changePictureFromClipboard(ed, id, &why));
        const QString first = static_cast<PictureItem *>(ed->doc()->item(id))->imageId;
        QCOMPARE(ed->doc()->images.size(), images + 1);
        QVERIFY(changePictureFromClipboard(ed, id, &why));
        QCOMPARE(static_cast<PictureItem *>(ed->doc()->item(id))->imageId, first);
        QCOMPARE(ed->doc()->images.size(), images + 1);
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
        MainWindow w;
        w.resize(1440, 900);
        w.show();
        PictureItem *pic = pictureOn(w, files, kRed);
        QVERIFY(pic);
        Canvas *cv = w.canvas();
        const Seen seen = menuSeenWhile([&] { rightClick(cv->viewport(), cv->pageToView(pic->rect.center()).toPoint()); }, dir + QStringLiteral("/pub-object-menu.png"));
        QVERIFY(seen.opened);
    }
};

QTEST_MAIN(PubObjectMenuTests)
#include "tst_pub_objmenu.moc"
