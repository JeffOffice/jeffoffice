// Cells copied in JeffCrunch and pasted in JeffPub and JeffDeck (Editor::pasteHtmlTable of libs/page, which both use): a real copy's HTML read into a table.
#include "editwindow.h"
#include "savedok.h"

#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "grid/gridview.h"
#include "app/theme.h"

#include "app/editor.h"
#include "app/pastetable.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QMimeData>
#include <QSettings>
#include <QTemporaryDir>

#include "../testrunner.h"

using namespace crunchtest;

class CrunchPasteTableTests : public QObject {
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
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    }

    // What JeffPub and JeffDeck paste for a JeffCrunch copy (Editor::pasteHtmlTable, the one pasting of libs/page): a table with the fonts, fill, borders, and alignment the copy carries, and the text
    // the cells show for their numbers.
    void aCopyOfStyledCellsPastesAsATableWithItsLook()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=Total", "B1=1234.5", "A2=plain", "B2=0.25"})));
        auto run = [&](const char *id) {
            QAction *a = e.win.w.act(QString::fromLatin1(id));
            QVERIFY2(a && a->isEnabled(), id);
            a->trigger();
        };
        e.select(QStringLiteral("A1"));
        run("fmt.bold");
        run("fmt.underline");
        run("fmt.alignCenter");
        run("fmt.border.outside");
        auto *fill = e.win.w.findChild<ColorButton *>(QStringLiteral("fmt.fillColor"));
        auto *font = e.win.w.findChild<FontCombo *>(QStringLiteral("fmt.fontName"));
        QVERIFY(fill && font);
        fill->colorPicked(jp::ColorRef::rgb(QColor(0xFF, 0xFF, 0x00)));
        font->familyChosen(QStringLiteral("Archivo Black"));
        e.select(QStringLiteral("B1"));
        run("fmt.currency");
        e.select(QStringLiteral("B2"));
        run("fmt.percent");
        // (a window an earlier class left may still publish its own copy from a 0 ms timer: clear first, wait for this copy's own HTML, and read the clipboard once)
        QApplication::clipboard()->clear();
        copyRange(e, QStringLiteral("A1:B2"));
        QTRY_VERIFY(QApplication::clipboard()->mimeData()->html().contains(QLatin1String("Archivo Black")));
        QMimeData copied;
        copied.setHtml(QApplication::clipboard()->mimeData()->html());
        copied.setText(QApplication::clipboard()->mimeData()->text());
        const QByteArray html = copied.html().toUtf8();
        jp::Editor ed;
        QCOMPARE(ed.pasteHtmlTable(&copied), jp::PastedTableResult::Ok);
        auto *t = dynamic_cast<jp::TableItem *>(ed.doc()->pages[0]->items.back().get());
        QVERIFY(t);
        QCOMPARE(t->rows, 2);
        QCOMPARE(t->cols, 2);
        auto story = [&](int r, int c) { return ed.doc()->storyDoc(t->cell(r, c).storyId); };
        QCOMPARE(story(0, 0)->toPlainText(), QStringLiteral("Total"));
        QCOMPARE(story(0, 1)->toPlainText(), e.shownAt(QStringLiteral("B1")));
        QCOMPARE(story(1, 1)->toPlainText(), e.shownAt(QStringLiteral("B2")));
        QVERIFY(e.shownAt(QStringLiteral("B2")).contains(QLatin1Char('%')));
        QVERIFY2(t->cell(0, 0).fill.color == jp::ColorRef::rgb(QColor(0xFF, 0xFF, 0x00)), html.constData());
        QVERIFY2(t->cell(1, 0).fill.isNone(), html.constData());
        QCOMPARE(t->cell(0, 0).border.left.color, jp::ColorRef::rgb(QColor(Qt::black)));
        QCOMPARE(t->cell(0, 0).border.bottom.width, 0.75);
        QVERIFY(t->cell(1, 0).border.left.isNone());
        QTextCursor cur(story(0, 0));
        cur.setPosition(1);
        QVERIFY(cur.charFormat().fontWeight() >= QFont::Bold && cur.charFormat().fontUnderline());
        QCOMPARE(cur.charFormat().fontFamilies().toStringList().value(0), QStringLiteral("Archivo Black"));
        QCOMPARE(cur.blockFormat().alignment() & Qt::AlignHorizontal_Mask, Qt::AlignHCenter);
        QTextCursor nc(story(0, 1));
        nc.setPosition(1);
        QVERIFY(nc.blockFormat().alignment() & Qt::AlignRight);
    }
    // The cells of a styled range, as JeffCrunch copies them (the same range every test of JeffWrite's paste of cells uses): the copy's HTML and text are the files tests/data/crunch-copy/styled-range.html
    // and .txt, which tests/write/tst_write_home.cpp pastes (the two programs cannot be linked into one test: both have a link dialog of their own). With JO_MAKE_CRUNCH_COPY set, the files are made again
    // from this copy. JC_SHOT_DIR names a folder for the picture of the range.
    static void styleTheRange(EditWindow &e)
    {
        auto run = [&](const char *id) {
            QAction *a = e.win.w.act(QString::fromLatin1(id));
            QVERIFY2(a && a->isEnabled(), id);
            a->trigger();
        };
        auto *fill = e.win.w.findChild<ColorButton *>(QStringLiteral("fmt.fillColor"));
        auto *color = e.win.w.findChild<ColorButton *>(QStringLiteral("fmt.fontColor"));
        auto *font = e.win.w.findChild<FontCombo *>(QStringLiteral("fmt.fontName"));
        auto *size = e.win.w.findChild<SizeCombo *>(QStringLiteral("fmt.fontSize"));
        QVERIFY(fill && color && font && size);
        e.view()->selectRange(0, 0, 0, 2);   // A1:C1, the heading
        run("fmt.bold");
        run("fmt.alignCenter");
        run("fmt.border.bottom");
        fill->colorPicked(jp::ColorRef::rgb(QColor(0x13, 0x77, 0x3a)));
        color->colorPicked(jp::ColorRef::rgb(QColor(0xFF, 0xFF, 0xFF)));
        size->sizeChosen(14);
        e.view()->selectRange(1, 1, 2, 2);   // B2:C3, the money
        run("fmt.currency");
        e.select(QStringLiteral("C2"));
        run("fmt.italic");
        color->colorPicked(jp::ColorRef::rgb(QColor(0xC0, 0x00, 0x00)));
        e.select(QStringLiteral("A3"));
        font->familyChosen(QStringLiteral("Georgia"));
        run("fmt.underline");
        e.select(QStringLiteral("B3"));
        run("fmt.alignCenter");
        fill->colorPicked(jp::ColorRef::rgb(QColor(0xE2, 0xF0, 0xE6)));
    }

    void aCopyOfStyledCellsIsTheTableJeffWritePastes()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=Item", "B1=Q1", "C1=Q2", "A2=Rent", "B2=1234.5", "C2=99", "A3=Food", "B3=5", "C3=7"})));
        styleTheRange(e);
        QApplication::clipboard()->clear();
        copyRange(e, QStringLiteral("A1:C3"));
        QTRY_VERIFY(QApplication::clipboard()->mimeData() && QApplication::clipboard()->mimeData()->html().contains(QLatin1String("Georgia")));
        const QMimeData *md = QApplication::clipboard()->mimeData();
        const QString dir = QStringLiteral(JC_SOURCE_DIR "/tests/data/crunch-copy/");
        auto read = [](const QString &path) {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        if (qEnvironmentVariableIsSet("JO_MAKE_CRUNCH_COPY")) {
            QDir().mkpath(dir);
            QFile h(dir + QStringLiteral("styled-range.html")), t(dir + QStringLiteral("styled-range.txt"));
            QVERIFY(h.open(QIODevice::WriteOnly) && t.open(QIODevice::WriteOnly));
            h.write(md->html().toUtf8());
            t.write(md->text().toUtf8());
        }
        QVERIFY2(!read(dir + QStringLiteral("styled-range.html")).isEmpty(), "tests/data/crunch-copy/styled-range.html is missing (JO_MAKE_CRUNCH_COPY=1 makes it)");
        QCOMPARE(md->html().toUtf8(), read(dir + QStringLiteral("styled-range.html")));
        QCOMPARE(md->text().toUtf8(), read(dir + QStringLiteral("styled-range.txt")).replace("\r\n", "\n"));
        QVERIFY(md->html().contains(QLatin1String("$1,234.50")));
        QVERIFY(md->html().contains(QLatin1String("background:#13773a")));
        QApplication::clipboard()->clear();
    }

    void pictureOfTheStyledRange()
    {
        const QString dir = qEnvironmentVariable("JC_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JC_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=Item", "B1=Q1", "C1=Q2", "A2=Rent", "B2=1234.5", "C2=99", "A3=Food", "B3=5", "C3=7"})));
        styleTheRange(e);
        e.win.w.resize(900, 420);
        e.win.w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e.win.w));
        e.view()->selectRange(0, 0, 2, 2);
        QTest::qWait(200);
        QDir().mkpath(dir);
        QVERIFY(e.win.w.grab().save(dir + QStringLiteral("/crunch-styled-range.png")));
        jp::applyUiTheme(0);
    }
};

JP_TEST_CLASS(CrunchPasteTableTests)
#include "tst_crunch_pastetable.moc"
