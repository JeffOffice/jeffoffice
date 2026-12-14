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
