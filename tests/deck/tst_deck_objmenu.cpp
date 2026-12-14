// JeffDeck's menu of a picture, shape, or text box (a right click, and the menu key), and Change Picture > From Clipboard. The picture is made in code; the pixels are read off the slide as the
// window draws it.

#include "../isolatesettings.h"
#include "app/deckcanvas.h"
#include "app/deckwindow.h"
#include "app/editor.h"

#include "app/theme.h"
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QMenu>
#include <QMimeData>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

using namespace jp;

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



}

class DeckObjectMenuTests : public QObject {
    Q_OBJECT

    static PictureItem *pictureOn(DeckWindow &w, const QTemporaryDir &dir, QColor color)
    {
        QImage image(200, 100, QImage::Format_RGB32);
        image.fill(color);
        const QString path = dir.filePath(QStringLiteral("picture.png"));
        if (!image.save(path) || !w.insertPicture(path)) return nullptr;
        return dynamic_cast<PictureItem *>(w.editor()->single());
    }

private Q_SLOTS:
    // A right click on a picture that is not picked picks it, and its menu has Cut, Copy, Paste, the four order commands, Size and Position, and Format, each the window's own command.
    void aRightClickOnAnUnpickedPictureOffersTheObjectMenu()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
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
        for (const char *name : {"edit.cut", "edit.copy", "edit.paste", "arr.front", "arr.forward", "arr.backward", "arr.back", "shape.sizePos", "shape.format"}) {
            QAction *want = w.act(QString::fromLatin1(name));
            QVERIFY(want);
            QVERIFY2(seen.actions.contains(want), name);
        }
    }

    // The menu key opens the same menu, where the picture is.
    void theMenuKeyOpensTheSameMenu()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        PictureItem *pic = pictureOn(w, dir, kRed);
        QVERIFY(pic);
        Canvas *cv = w.canvas();
        cv->setFocus();
        QTRY_VERIFY(cv->hasFocus());
        const Seen byKey = menuSeenWhile([&] { QTest::keyClick(cv, Qt::Key_Menu); });
        QVERIFY(byKey.opened);
        QVERIFY(byKey.actions.contains(w.act(QStringLiteral("shape.sizePos"))));
        const QPoint at = cv->pageToView(pic->rect.center()).toPoint();
        const Seen byMouse = menuSeenWhile([&] { rightClick(cv->viewport(), at); });
        QVERIFY(byMouse.opened);
        QVERIFY2(byKey.texts == byMouse.texts, qPrintable(byKey.texts.join(QLatin1Char('|')) + QStringLiteral("\n--\n") + byMouse.texts.join(QLatin1Char('|'))));
        // (Shift+F10 is the same request)
        const Seen byShiftF10 = menuSeenWhile([&] { QTest::keyClick(cv, Qt::Key_F10, Qt::ShiftModifier); });
        QVERIFY(byShiftF10.opened);
        QCOMPARE(byShiftF10.texts, byMouse.texts);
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
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        PictureItem *pic = pictureOn(w, files, kRed);
        QVERIFY(pic);
        Canvas *cv = w.canvas();
        const Seen seen = menuSeenWhile([&] { rightClick(cv->viewport(), cv->pageToView(pic->rect.center()).toPoint()); }, dir + QStringLiteral("/deck-object-menu.png"));
        QVERIFY(seen.opened);
    }
};

QTEST_MAIN(DeckObjectMenuTests)
#include "tst_deck_objmenu.moc"
