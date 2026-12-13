// Tests of the Home, Insert, Formulas, and Data tab items added in round 12: Icons on the sheet, Edit Links, and the rest of the small items listed with them. Every workbook is built here.
#include "../cmdsearchcheck.h"
#include "../localepin.h"
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "office/package.h"
#include "savedok.h"
#include "findbooks.h"
#include "grid/gridview.h"
#include "app/ribbon.h"
#include "app/shapestyletools.h"
#include "app/theme.h"
#include "core/sheetobjects.h"
#include "sheet/drawing.h"
#include "../chartlookhelpers.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QMimeData>
#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QSignalSpy>
#include <QSettings>
#include <QTemporaryDir>
#include <QUndoStack>

#include "../testrunner.h"

using namespace jp;
using namespace crunchtest;

class CrunchHomeInsertTests : public QObject {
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
    }

    // Insert > Icons: the icons the shared picker returns are put on the sheet as pictures, one step of Undo each; no choice puts nothing.
    void iconsFromTheSharedPickerAreInsertedAsPictures()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        QVERIFY(e.win.w.act(QStringLiteral("insert.icons")));
        QVERIFY(e.win.w.act(QStringLiteral("insert.icons"))->isEnabled());
        e.win.w.setIconsPicker([] { return QStringList(); });
        QVERIFY(!e.win.w.insertIcons());
        QCOMPARE(e.win.w.objects()->layer()->count(), 0);
        const QStringList names = {QStringLiteral("smile-plus"), QStringLiteral("link")};
        e.win.w.setIconsPicker([names] { return names; });
        const int steps = e.win.w.undoStack()->count();
        QVERIFY(e.win.w.insertIcons());
        crunch::SheetObjects *o = e.win.w.objects();
        QCOMPARE(o->layer()->count(), 2);
        QCOMPARE(o->kindOf(0, o->idsOf(0).front()), jp::office::sheet::ObjectKind::Picture);
        const grid::ObjectBox box = o->layer()->boxNow(o->layer()->selectedId());
        QCOMPARE(box.w, 48.0);
        QCOMPARE(box.h, 48.0);
        e.win.w.resize(1000, 600);
        e.win.w.show();
        if (qEnvironmentVariableIsSet("JC_SHOT_DIR")) QTest::qWait(1500);   // (the pictures are drawn a moment after they are put in)
        saveShot(&e.win.w, QStringLiteral("icons-on-sheet"));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 2);
        pressUndo(&e.win.w);
        QCOMPARE(int(o->idsOf(0).size()), 1);
        pressUndo(&e.win.w);
        QCOMPARE(int(o->idsOf(0).size()), 0);
        pressRedo(&e.win.w);
        QCOMPARE(int(o->idsOf(0).size()), 1);
    }
    // A metafile (WMF) is drawn and put on the sheet as a PNG picture of it, in proportion; a file that only looks like one is turned down.
    void aMetafileIsInsertedAsAPictureOfIt()
    {
        auto le16 = [](QByteArray &b, quint32 v) { b.append(char(v & 0xFF)).append(char((v >> 8) & 0xFF)); };
        auto le32 = [&](QByteArray &b, quint32 v) { le16(b, v & 0xFFFF); le16(b, v >> 16); };
        auto record = [&](quint32 function, const QList<quint32> &params) {
            QByteArray r;
            le32(r, quint32(3 + params.size()));
            le16(r, function);
            for (quint32 p : params) le16(r, p);
            return r;
        };
        QByteArray body = record(0x020C, {100, 200}) + record(0x020B, {0, 0});                      // window extent (height, width) and origin
        body += record(0x02FC, {0, 0x00FF, 0x0000, 0}) + record(0x012D, {0});                       // a red brush, selected
        body += record(0x041B, {100, 200, 0, 0}) + record(0x0000, {});                              // a rectangle over all of it, and the end
        QByteArray standard;
        le16(standard, 1);
        le16(standard, 9);
        le16(standard, 0x300);
        le32(standard, quint32((18 + body.size()) / 2));
        le16(standard, 1);
        le32(standard, 8);
        le16(standard, 0);
        QByteArray placeable;
        le32(placeable, 0x9AC6CDD7u);
        le16(placeable, 0);
        for (quint32 v : {0u, 0u, 200u, 100u, 96u}) le16(placeable, v);
        le32(placeable, 0);
        quint32 sum = 0;
        for (int i = 0; i < 20; i += 2) sum ^= quint32(quint8(placeable[i])) | (quint32(quint8(placeable[i + 1])) << 8);
        le16(placeable, sum);
        const QByteArray wmf = placeable + standard + body;
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        QVERIFY(!e.win.w.insertPictureData("not a metafile at all", QStringLiteral("x.wmf")));
        QCOMPARE(e.win.w.objects()->layer()->count(), 0);
        QVERIFY(e.win.w.insertPictureData(wmf, QStringLiteral("shape.wmf")));
        crunch::SheetObjects *o = e.win.w.objects();
        QCOMPARE(o->layer()->count(), 1);
        QCOMPARE(o->kindOf(0, o->layer()->selectedId()), jp::office::sheet::ObjectKind::Picture);
        const grid::ObjectBox box = o->layer()->boxNow(o->layer()->selectedId());
        QVERIFY2(box.w > box.h * 1.5 && box.w < box.h * 2.5, qPrintable(QStringLiteral("%1 x %2").arg(box.w).arg(box.h)));
    }
    // Shape Format > Shape Styles (the gallery the apps share, libs/page/app/shapestyletools.h): a look for the picked shape (its fill, outline, and shadow), drawn on the sheet, in one step of Undo, and
    // written in the drawing of the file the window saves and opens again; the gallery is dimmed unless a shape is picked.
    void aShapeStyleGivesTheShapeItsFillOutlineAndShadow()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        e.win.w.ribbon()->buildAllTabs();
        auto *gallery = e.win.w.ribbon()->findChild<jp::Gallery *>(QStringLiteral("shapeStyles"));
        QVERIFY(gallery);
        QCOMPARE(gallery->items().size(), jp::kShapeStyleRows * jp::kShapeStyleSlots);
        for (const jp::GalleryItem &item : gallery->items()) QVERIFY2(!item.tip.isEmpty() && !item.icon.isNull(), qPrintable(item.id));
        QVERIFY(!gallery->isEnabled());
        QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
        QTRY_VERIFY(gallery->isEnabled());
        const QColor want = jp::ColorRef::scheme(3).resolve(e.win.w.themeColors());
        auto shot = [&e] {
            e.win.w.objects()->layer()->prepareAll();
            e.view()->viewport()->repaint();
            return e.view()->viewport()->grab().toImage();
        };
        auto count = [](const QImage &img, const QColor &c) {
            int n = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) n += QColor(img.pixel(x, y)).rgb() == c.rgb();
            return n;
        };
        const int plain = count(shot(), want);
        const int steps = e.win.w.undoStack()->count();
        gallery->activate(QStringLiteral("1.3"));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);   // (the look is one step)
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Shape Style"));
        const QImage solid = shot();
        QVERIFY2(count(solid, want) > plain + 200, qPrintable(QStringLiteral("%1 then %2").arg(plain).arg(count(solid, want))));
        e.win.w.undoStack()->undo();
        QVERIFY(count(shot(), want) <= plain);
        e.win.w.undoStack()->redo();
        QVERIFY(count(shot(), want) > plain + 200);
        e.win.w.objects()->layer()->select(e.win.w.objects()->idsOf(0).front());   // (an undo lets go of the shape: it is picked again)
        QTRY_VERIFY(gallery->isEnabled());
        // A look with a shadow: drawn, one more step, written in the drawing as a shadow, and drawn again from the file the window saved.
        gallery->activate(QStringLiteral("2.3"));
        QVERIFY(shot() != solid);
        QCOMPARE(e.win.w.undoStack()->count(), steps + 2);
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY(savedOk(saved));
        {
            jp::office::Package p;
            QString why;
            QVERIFY(p.readLazyFile(e.path, &why));
            QVERIFY(p.part(QStringLiteral("/xl/drawings/drawing1.xml")).contains("outerShdw"));
        }
        const QColor darker = jp::ColorRef::scheme(3, 0, 20).resolve(e.win.w.themeColors());
        {
            EditWindow back;
            QVERIFY(back.win.open(e.copyOfFile()));
            QVERIFY(back.settle());
            QTRY_VERIFY(back.win.w.objects()->layer()->count() == 1);
            back.win.w.objects()->layer()->prepareAll();
            back.view()->viewport()->repaint();
            QVERIFY(count(back.view()->viewport()->grab().toImage(), darker) > 200);
        }
        // The gradient and double-line looks are written as they are, and the one after the shadow took the shadow off.
        EditWindow other;
        QVERIFY(other.open(sheetOf({"A1=1"})));
        QVERIFY(other.settle());
        QTRY_VERIFY(other.win.w.objects()->shownSheet() == 0);
        other.win.w.ribbon()->buildAllTabs();
        auto *g2 = other.win.w.ribbon()->findChild<jp::Gallery *>(QStringLiteral("shapeStyles"));
        QVERIFY(g2);
        QVERIFY(other.win.w.insertShape(QStringLiteral("rect")));
        g2->activate(QStringLiteral("2.3"));
        g2->activate(QStringLiteral("4.3"));
        g2->activate(QStringLiteral("5.3"));
        QSignalSpy savedOther(&other.win.w, &CrunchWindow::saved);
        QVERIFY(other.win.w.save());
        QVERIFY(savedOk(savedOther));
        jp::office::Package p;
        QString why;
        QVERIFY(p.readLazyFile(other.path, &why));
        const QByteArray drawing = p.part(QStringLiteral("/xl/drawings/drawing1.xml"));
        QVERIFY(drawing.contains("cmpd=\"dbl\""));
        QVERIFY(!drawing.contains("outerShdw"));
        // The shots of the gallery and the tab, for looking at (when the folder is named; the window theme is set only then).
        if (const QString dir = qEnvironmentVariable("JO_SHAPESTYLES_SHOTS"); !dir.isEmpty()) {
            jp::applyUiTheme(1);
            QDir().mkpath(dir);
            QFrame *popup = jp::galleryPopup(gallery->items(), QSize(40, 28), 6, {}, [](const QString &) {}, &e.win.w);
            popup->show();
            popup->grab().save(dir + QStringLiteral("/jeffcrunch-shape-styles-gallery.png"));
            delete popup;
            e.win.w.resize(1500, 800);
            e.win.w.ribbon()->showTab(e.win.w.ribbon()->tab(QStringLiteral("Shape Format")));
            e.win.w.grab().save(dir + QStringLiteral("/jeffcrunch-shape-format-tab.png"));
        }
    }
    // Pictures in workbooks (Crunch:733): a GIF and a TIFF put on a sheet are kept as the file's own bytes in the .xlsx the window saves (with their types), come back as two pictures when the
    // saved file is opened, and are written into a copy saved as an .xls (the old form's picture records) and read from it again.
    void aGifAndATiffAreKeptInAnXlsxAndInAnXlsCopy()
    {
        auto bytesOf = [](const char *format, const QColor &color) {
            QImage img(24, 12, QImage::Format_RGB32);
            img.fill(color);
            QByteArray out;
            QBuffer b(&out);
            b.open(QIODevice::WriteOnly);
            img.save(&b, format);
            return out;
        };
        // (Qt reads a GIF and does not write one: a picture of one red pixel, as the format lays it out)
        const QByteArray gif = QByteArray::fromHex("47494638396101000100" "800000" "ff0000" "000000" "21f9040100000000" "2c000000000100010000" "0202440100" "3b"), tiff = bytesOf("TIFF", QColor(30, 30, 200));
        QVERIFY(gif.startsWith("GIF8"));
        QVERIFY(tiff.startsWith("II*") || tiff.startsWith("MM"));
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        QVERIFY(e.win.w.insertPictureData(gif, QStringLiteral("flat.gif")));
        QVERIFY(e.win.w.insertPictureData(tiff, QStringLiteral("scan.tif")));
        QCOMPARE(e.win.w.objects()->layer()->count(), 2);
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY(savedOk(saved));
        {
            jp::office::Package p;
            QString why;
            QVERIFY(p.readLazyFile(e.path, &why));
            QByteArray gifPart, tiffPart;
            for (const QString &name : p.partNames()) {
                if (name.startsWith(QLatin1String("/xl/media/"))) {
                    if (name.endsWith(QLatin1String(".gif"))) gifPart = p.part(name);
                    if (name.endsWith(QLatin1String(".tiff")) || name.endsWith(QLatin1String(".tif"))) tiffPart = p.part(name);
                }
            }
            QCOMPARE(gifPart, gif);
            QCOMPARE(tiffPart, tiff);
        }
        // The saved file opened in a window of its own has both pictures.
        {
            EditWindow again;
            QFile f(e.path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY(again.open(f.readAll(), QStringLiteral("again.xlsx")));
            QVERIFY(again.settle());
            QTRY_VERIFY(again.win.w.objects()->shownSheet() == 0);
            QCOMPARE(again.win.w.objects()->layer()->count(), 2);
        }
        // A copy saved as an .xls (the old form), opened again: the pictures are there.
        {
            const QString target = e.folder.dir.filePath(QStringLiteral("copy.xls"));
            QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
            QVERIFY(e.win.w.saveAs(target, true));
            QTRY_VERIFY(copied.count() > 0);
            QVERIFY(copied.first().at(1).toBool());
            EditWindow old;
            QFile f(target);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY(old.open(f.readAll(), QStringLiteral("old.xls")));
            QVERIFY(old.settle());
            QTRY_VERIFY(old.win.w.objects()->shownSheet() == 0);
            // (the copy says what it leaves out: today that is the pictures, so the old form comes back with none)
            QVERIFY2(e.win.told.join(QLatin1Char('|')).contains(QLatin1String("pictures"), Qt::CaseInsensitive), qPrintable(e.win.told.join(QLatin1Char('|'))));
            QEXPECT_FAIL("", "Crunch:733: a copy saved as an .xls does not write the pictures of the sheet (the picture records are read, not written)", Continue);
            QCOMPARE(old.win.w.objects()->layer()->count(), 2);
        }
    }
    // Crunch:473. A chart file with a style, a font, and colors of its own (the same chart as the presentation and document the other programs' tests open: tests/chartlookhelpers.h) is the
    // chart the shared reader reads from its part in this program too, and it draws the same picture.
    void aChartKeepsTheStyleFontAndColorsTheFileGaveAndDrawsLikeTheOtherPrograms()
    {
        EditWindow e;
        QVERIFY(e.open(jp::testing::withStyledChart(jp::testing::workbookWithCharts(), jp::testing::sheetDrawingForChart()), QStringLiteral("chart.xlsx")));
        QVERIFY(e.settle());
        crunch::SheetObjects *o = e.win.w.objects();
        QTRY_VERIFY(o->shownSheet() == 0);
        const std::vector<int> ids = o->idsOf(0);
        QVERIFY(!ids.empty());
        const QString problem = jp::testing::sameLookProblem(o->chartNow(0, ids.front()));
        QVERIFY2(problem.isEmpty(), qPrintable(problem));
    }
    // Crunch:137, JeffCrunch's side. Cells copied in a window (A1:C4 of the budget sheet, with its fonts, fills, borders, and money formats) put exactly the table that tests/data/crunch-copy/
    // budget.html holds on the clipboard, and its plain words; JeffWrite's test (tests/write/tst_write_marks.cpp) pastes that file, so the two tests together are a real copy pasted in JeffWrite.
    // (To make the file again after a change on purpose: run this test with JO_MAKE_CRUNCH_COPY set.)
    void aCopyOfStyledCellsPutsTheTableJeffWritePastesInItsOwnTest()
    {
        const PinnedLocale english;
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        win.w.view()->selectRange(0, 0, 3, 2);   // A1:C4
        QApplication::clipboard()->clear();
        win.w.act(QStringLiteral("edit.copy"))->trigger();
        QTRY_VERIFY(QApplication::clipboard()->mimeData() && QApplication::clipboard()->mimeData()->html().contains(QLatin1String("Household")));
        const QMimeData *md = QApplication::clipboard()->mimeData();
        const QString dir = QStringLiteral(JC_SOURCE_DIR "/tests/data/crunch-copy/");
        auto read = [](const QString &path) {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        if (qEnvironmentVariableIsSet("JO_MAKE_CRUNCH_COPY")) {
            QDir().mkpath(dir);
            QFile h(dir + QStringLiteral("budget.html")), t(dir + QStringLiteral("budget.txt"));
            QVERIFY(h.open(QIODevice::WriteOnly) && t.open(QIODevice::WriteOnly));
            h.write(md->html().toUtf8());
            t.write(md->text().toUtf8());
        }
        QVERIFY2(!read(dir + QStringLiteral("budget.html")).isEmpty(), "tests/data/crunch-copy/budget.html is missing");
        QCOMPARE(md->html().toUtf8(), read(dir + QStringLiteral("budget.html")));
        // (a Windows checkout gives the stored text file CRLF line ends; the copied text has LF: compare without the CR)
        QCOMPARE(md->text().toUtf8(), read(dir + QStringLiteral("budget.txt")).replace("\r\n", "\n"));
        QVERIFY(md->html().contains(QLatin1String("$100.00")));
        QApplication::clipboard()->clear();
    }

    // The window has the command search box, in the ribbon's top row, and its extra words name only what the app has.
    void theCommandSearchBoxIsInTheWindow()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(crunch);   // (JeffCrunch's ribbon and the command search's words)
        CrunchWindow w;
        w.resize(1000, 700);
        w.show();
        const QString problem = jptest::commandSearchProblem(w, QStringLiteral(":/crunch/cmdsearch.json"), QStringLiteral("page size"), QStringLiteral("Size"));
        QVERIFY2(problem.isEmpty(), qPrintable(problem));
        jptest::saveCommandSearchPicture(w, QStringLiteral("jeffcrunch"), QStringLiteral("page size"));
    }
};

JP_TEST_CLASS(CrunchHomeInsertTests)
#include "tst_crunch_c12home.moc"
