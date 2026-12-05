// Tests of a worksheet that is an object on a JeffPub page (pasted from another app) edited in place: a double click or Enter, one undo step, the refusals, save and reopen. Every file is made here in code.
#include "pubhelpers.h"
#include "../isolatesettings.h"
#include "../pagesheethelpers.h"
#include "../sheetvisittabs.h"
#include "app/mainwindow.h"
#include "app/objects.h"
#include "app/ribbon.h"
#include "app/pagesheetvisit.h"
#include "app/worksheetgrid.h"
#include "io/importers.h"
#include "canvas/canvas.h"
#include "core/pageobject.h"
#include "io/zip.h"

#include <QClipboard>
#include <QJsonArray>
#include <QWidgetAction>
#include <QMimeData>
#include <QMenu>
#include <QImage>
#include <QJsonObject>
#include <QMessageBox>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStatusBar>
#include <QTemporaryDir>

namespace ole = jp::office::ole;

namespace {

jp::objects::Grid gridOf(const QStringList &texts, int columns)
{
    jp::objects::Grid grid;
    for (int i = 0; i < texts.size(); i += columns) {
        QVector<jp::objects::CellValue> row;
        for (int c = 0; c < columns && i + c < texts.size(); ++c) {
            jp::objects::CellValue v;
            v.text = texts[i + c];
            bool number = false;
            v.value = v.text.toDouble(&number);
            v.number = number;
            row.push_back(v);
        }
        grid.push_back(row);
    }
    return grid;
}

// An object of ours on the page as a picture that shows it, with its package kept in the page's "charts" (the form a pasted one has).
QString putObject(jp::Document &doc, jp::PageBase &page, const ole::EmbeddedObject &object, const QRectF &rect)
{
    const QString image = doc.addImage(object.previewPng, QStringLiteral("png"));
    auto pic = std::make_shared<jp::PictureItem>();
    pic->rect = rect;
    pic->imgRect = QRectF(QPointF(0, 0), rect.size());
    pic->wrap.mode = jp::Wrap::None;
    pic->imageId = image;
    page.items.push_back(pic);
    QJsonArray charts = page.props.value(QStringLiteral("charts")).toArray();
    charts.append(QJsonObject{{"item", pic->id}, {"kind", "object"}, {"progId", object.progId}, {"ext", ole::extensionOf(object.kind())},
                              {"type", QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet")},
                              {"relType", QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/package")}, {"data", QString::fromLatin1(object.partBytes.toBase64())}});
    page.props[QStringLiteral("charts")] = charts;
    return pic->id;
}

QRect frameOf(jp::MainWindow &w, const QString &item)
{
    const jp::Item *it = w.editor()->doc()->item(item);
    return QRectF(w.canvas()->pageToView(it->rect.topLeft()), w.canvas()->pageToView(it->rect.bottomRight())).toRect();
}

void doubleClick(jp::MainWindow &w, const QString &item)
{
    const QPoint at = frameOf(w, item).center();
    QTest::mouseDClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    if (QGuiApplication::mouseButtons() & Qt::LeftButton) QTest::mouseRelease(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, at);
}

std::optional<ole::EmbeddedObject> objectOf(jp::MainWindow &w, const QString &item) { return jp::pageobject::of(*w.editor()->doc(), *w.editor()->doc()->pages[0], item); }

// A window, shown, with one worksheet object on the first page, selected.
QString windowWithSheet(jp::MainWindow &w, const QStringList &cells = {"Name", "Total", "North", "12"})
{
    w.resize(1280, 800);
    w.show();
    QString why;
    const auto object = jp::objects::rangeObject(gridOf(cells, 2), &why);
    if (!object) return QString();
    const QString item = putObject(*w.editor()->doc(), *w.editor()->doc()->pages[0], *object, QRectF(150, 200, 240, 120));
    w.editor()->notifyLive();
    w.editor()->select(item);
    w.editor()->markSaved();
    return item;
}

} // namespace

class PubSheetVisitTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase() { initPubTestCase(); }

    void aDoubleClickEditsTheWorksheetInPlaceAsOneStep()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        QVERIFY(!item.isEmpty());
        const auto old = objectOf(w, item);
        QVERIFY(old && old->isOurs);
        const int steps = w.editor()->undoStack()->count();
        doubleClick(w, item);
        jp::PageSheetEdit *visit = w.sheetVisit()->edit();
        QVERIFY(visit->isOpen());
        QCOMPARE(visit->gridRect(), frameOf(w, item));   // (the grid's cell area is the object's frame)
        pagesheet::work(visit);
        QCOMPARE(pagesheet::shown(visit->pane(), QStringLiteral("B2")), QStringLiteral("42"));
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        pagesheet::leaveWithEsc(visit);
        QVERIFY(!visit->isOpen());
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);   // (one step for the visit)
        const auto now = objectOf(w, item);
        QVERIFY(now && now->isOurs);
        QVERIFY(now->partBytes != old->partBytes);
        QVERIFY(now->previewPng != old->previewPng);
        w.editor()->undoStack()->undo();
        const auto undone = objectOf(w, item);
        QVERIFY(undone);
        QCOMPARE(undone->partBytes, old->partBytes);
        QCOMPARE(undone->previewPng, old->previewPng);
        w.editor()->undoStack()->redo();
        const auto again = objectOf(w, item);
        QVERIFY(again);
        QCOMPARE(again->partBytes, now->partBytes);
        QCOMPARE(again->previewPng, now->previewPng);
    }

    void enterWithTheObjectSelectedEditsItToo()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        QVERIFY(!item.isEmpty());
        w.canvas()->setFocus();
        QTest::keyClick(w.canvas(), Qt::Key_Return);
        QVERIFY(w.sheetVisit()->isOpen());
        w.sheetVisit()->end();
    }

    void aVisitWithNoChangeMakesNoStepAndLeavesTheDocumentAlone()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        const int steps = w.editor()->undoStack()->count();
        doubleClick(w, item);
        QVERIFY(w.sheetVisit()->isOpen());
        pagesheet::leaveWithEsc(w.sheetVisit()->edit());
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        QVERIFY(!w.editor()->isModified());
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        pagesheet::pressUndo(w.sheetVisit()->edit()->pane()->view());
        pagesheet::pressUndo(w.sheetVisit()->edit()->pane()->view());
        QVERIFY(!w.sheetVisit()->edit()->changed());
        w.sheetVisit()->end();
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        QVERIFY(!w.editor()->isModified());
    }

    void aClickOutsideAndFocusLeavingEndTheVisitKeepingTheWork()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        const int steps = w.editor()->undoStack()->count();
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        const QRect frame = frameOf(w, item);
        QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(frame.right() + 60, frame.bottom() + 60));
        QVERIFY(!w.sheetVisit()->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(w.ribbon()));
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);
        w.editor()->select(item);
        doubleClick(w, item);
        pagesheet::moreWork(w.sheetVisit()->edit());
        w.canvas()->setFocus(Qt::OtherFocusReason);
        QTRY_VERIFY(!w.sheetVisit()->isOpen());
        QCOMPARE(w.editor()->undoStack()->count(), steps + 2);
    }

    void theGridFollowsAZoom()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        doubleClick(w, item);
        jp::PageSheetEdit *visit = w.sheetVisit()->edit();
        QVERIFY(visit->isOpen());
        const double zoom = w.canvas()->zoom();
        w.canvas()->setZoom(zoom * 0.7);
        QTRY_VERIFY(visit->isOpen());
        QTRY_COMPARE(visit->gridRect(), frameOf(w, item));
        w.canvas()->setZoom(zoom * 1.3);
        QTRY_COMPARE(visit->gridRect(), frameOf(w, item));
        w.sheetVisit()->end();
    }

    void eachRefusalIsToldAndChangesNothing()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        const int steps = w.editor()->undoStack()->count();
        auto refused = [&](const QString &word) {
            QString why;
            QVERIFY(w.sheetVisit()->start(item, &why) == jp::PageSheetVisit::Start::Refused);
            QVERIFY2(why.contains(word), qPrintable(why));
            QVERIFY(!w.sheetVisit()->isOpen());
            QCOMPARE(w.editor()->undoStack()->count(), steps);
        };
        jp::Item *it = w.editor()->doc()->item(item);
        it->rotation = 30;
        refused(QStringLiteral("turned"));
        it->rotation = 0;
        it->flipV = true;
        refused(QStringLiteral("flipped"));
        it->flipV = false;
        auto *pic = static_cast<jp::PictureItem *>(it);
        const QRectF crop = pic->imgRect;
        pic->imgRect = crop.adjusted(0, -5, 0, 0);
        refused(QStringLiteral("cropped"));
        pic->imgRect = crop;
        w.editor()->setReadOnly(true);
        refused(QStringLiteral("read-only"));
        w.editor()->setReadOnly(false);
        it->rotation = 30;
        doubleClick(w, item);
        QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("turned")));
        QVERIFY(!w.sheetVisit()->isOpen());
        it->rotation = 0;
        doubleClick(w, item);
        QVERIFY(w.sheetVisit()->isOpen());
        QString why;
        QVERIFY(w.sheetVisit()->start(item, &why) == jp::PageSheetVisit::Start::Refused);
        QVERIFY(why.contains(QStringLiteral("already")));
        w.sheetVisit()->end();
        QCOMPARE(w.editor()->undoStack()->count(), steps);
    }

    void theEditedWorksheetSurvivesSaveAndReopen()
    {
        QTemporaryDir dir;
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        const QString file = dir.filePath(QStringLiteral("out.jpub"));
        QVERIFY(w.saveTo(file));   // (a save in the middle of a visit ends it first, so the file has the work)
        QVERIFY(!w.sheetVisit()->isOpen());
        const auto edited = objectOf(w, item);
        QVERIFY(edited);
        jp::MainWindow again;
        QVERIFY(again.openFile(file));
        const QJsonArray charts = again.editor()->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray();
        QCOMPARE(charts.size(), 1);
        const QString id = charts[0].toObject().value(QStringLiteral("item")).toString();
        const auto reopened = jp::pageobject::of(*again.editor()->doc(), *again.editor()->doc()->pages[0], id);
        QVERIFY(reopened && reopened->isOurs);
        QCOMPARE(reopened->partBytes, edited->partBytes);
        QCOMPARE(reopened->previewPng, edited->previewPng);
    }

    // ---- Insert > Worksheet

    // The command puts a new blank worksheet on the page, with a picture, begins the visit, keeps the work through the app's own save and open (.jpub), and goes through Undo and Redo step by step.
    void insertWorksheetStartsAVisitAndTheWorkIsKept()
    {
        QTemporaryDir dir;
        jp::MainWindow w;
        w.resize(1280, 800);
        w.show();
        w.editor()->markSaved();
        const int steps = w.editor()->undoStack()->count();
        QVERIFY(w.insertWorksheet(4, 3));
        const QJsonArray charts = w.editor()->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray();
        QCOMPARE(charts.size(), 1);
        const QString item = charts[0].toObject().value(QStringLiteral("item")).toString();
        const auto first = objectOf(w, item);
        QVERIFY(first && first->isOurs);
        QVERIFY(!QImage::fromData(first->previewPng).isNull());
        jp::PageSheetEdit *visit = w.sheetVisit()->edit();
        QVERIFY(visit->isOpen());
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);
        pagesheet::insertWork(visit);
        pagesheet::leaveWithEsc(visit);
        QCOMPARE(w.editor()->undoStack()->count(), steps + 2);
        const auto edited = objectOf(w, item);
        QVERIFY(edited && edited->previewPng != first->previewPng);
        QVERIFY(pagesheet::allKept(pagesheet::inspect(edited->partBytes)));
        const QString file = dir.filePath(QStringLiteral("inserted.jpub"));
        QVERIFY(w.saveTo(file));
        jp::MainWindow again;
        QVERIFY(again.openFile(file));
        const QJsonArray kept = again.editor()->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray();
        QCOMPARE(kept.size(), 1);
        const auto reopened = jp::pageobject::of(*again.editor()->doc(), *again.editor()->doc()->pages[0], kept[0].toObject().value(QStringLiteral("item")).toString());
        QVERIFY(reopened && reopened->isOurs);
        QVERIFY(pagesheet::allKept(pagesheet::inspect(reopened->partBytes)));
        QCOMPARE(reopened->previewPng, edited->previewPng);
        w.editor()->undoStack()->undo();
        QCOMPARE(objectOf(w, item)->partBytes, first->partBytes);
        w.editor()->undoStack()->undo();
        QCOMPARE(w.editor()->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray().size(), 0);
        w.editor()->undoStack()->redo();
        w.editor()->undoStack()->redo();
        QCOMPARE(objectOf(w, item)->partBytes, edited->partBytes);
    }

    // The grid of the picker is used by the keyboard; a pick inserts that many columns and rows.
    void theWorksheetPickerWorksByKeyboard()
    {
        jp::MainWindow w;
        w.resize(1280, 800);
        w.show();
        QMenu *menu = jp::makeWorksheetMenu(&w, {}, [&w](int columns, int rows) { w.insertWorksheet(columns, rows); });
        auto *grid = qobject_cast<jp::WorksheetGrid *>(menu->findChild<QWidgetAction *>()->defaultWidget());
        QVERIFY(grid);
        QTest::keyClick(grid, Qt::Key_Right);
        QTest::keyClick(grid, Qt::Key_Right);
        QTest::keyClick(grid, Qt::Key_Down);
        QTest::keyClick(grid, Qt::Key_Return);
        const QJsonArray charts = w.editor()->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray();
        QCOMPARE(charts.size(), 1);
        const auto object = objectOf(w, charts[0].toObject().value(QStringLiteral("item")).toString());
        QVERIFY(object);
        QCOMPARE(object->widthEmu, qint64(2 * 48) * ole::kEmuPerPoint);
        QCOMPARE(object->heightEmu, qint64(2 * 15) * ole::kEmuPerPoint);
        w.sheetVisit()->end();
        delete menu;
    }

    // From Clipboard puts in what another app copied; Copy puts the object on the clipboard for the others.
    void aWorksheetTravelsThroughTheClipboard()
    {
        jp::MainWindow w;
        w.resize(1280, 800);
        w.show();
        const auto made = jp::objects::blankSheetObject(3, 3);
        QVERIFY(made);
        QApplication::clipboard()->setMimeData(jp::objects::withObject(new QMimeData, [made] { return made; }));
        w.act(QStringLiteral("ins.worksheetClipboard"))->trigger();
        QVERIFY(w.sheetVisit()->edit()->isOpen());
        pagesheet::insertWork(w.sheetVisit()->edit());
        pagesheet::leaveWithEsc(w.sheetVisit()->edit());
        const QString item = w.editor()->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray()[0].toObject().value(QStringLiteral("item")).toString();
        w.editor()->select(item);
        w.editor()->copy();
        const auto copied = jp::objects::objectOf(QApplication::clipboard()->mimeData());
        QVERIFY(copied && copied->kind() == ole::Kind::Sheet);
        QVERIFY(pagesheet::allKept(pagesheet::inspect(copied->partBytes)));
        QApplication::clipboard()->clear();
    }

    // The other formats: a .pub file keeps the picture and the Check Compatibility list says so, once; a publication with no worksheet says nothing of it.
    void aPubFileKeepsThePictureAndTheListSaysSo()
    {
        jp::MainWindow w;
        w.resize(1280, 800);
        w.show();
        const auto none = jp::publisherLosses(*w.editor()->doc());
        for (const QString &line : none) QVERIFY(!line.contains(QLatin1String("worksheets")));
        QVERIFY(w.insertWorksheet(3, 3));
        w.sheetVisit()->end();
        const QStringList lost = jp::publisherLosses(*w.editor()->doc());
        int said = 0;
        for (const QString &line : lost)
            if (line.contains(QLatin1String("orksheets and other embedded objects"))) ++said;
        QCOMPARE(said, 1);
        QTemporaryDir dir;
        QString error;
        QVERIFY2(jp::exportPublisher(*w.editor()->doc(), dir.filePath(QStringLiteral("out.pub")), &error, QImage()), qPrintable(error));
    }

    // The caps of a file refuse one more worksheet in words and change nothing.
    void aWorksheetOverTheFileCapsIsRefusedInWords()
    {
        jp::MainWindow w;
        w.resize(1280, 800);
        w.show();
        ole::Limits tight = ole::limits();
        tight.objects = 1;
        ole::setLimits(tight);
        const auto restore = qScopeGuard([] { ole::resetLimits(); });
        QVERIFY(w.insertWorksheet(2, 2));
        w.sheetVisit()->end();
        QVERIFY(!w.insertWorksheet(2, 2));
        QCOMPARE(w.editor()->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray().size(), 1);
        QVERIFY(w.statusBar()->currentMessage().contains(QLatin1String("as many objects")));
        QVERIFY(!w.insertWorksheet(jp::objects::kMostBlankColumns + 1, 2));
    }

    // The same refusal when what a file may hold in all is the reason, not the count of objects.
    void aWorksheetOverTheFileBytesIsRefusedInWords()
    {
        jp::MainWindow w;
        w.resize(1280, 800);
        w.show();
        const auto sheet = jp::objects::blankSheetObject(2, 2);
        QVERIFY(sheet);
        ole::Limits tight = ole::limits();
        tight.totalBytes = sheet->partBytes.size() + sheet->previewPng.size() + 1;
        ole::setLimits(tight);
        const auto restore = qScopeGuard([] { ole::resetLimits(); });
        QVERIFY(w.insertWorksheet(2, 2));
        w.sheetVisit()->end();
        const int steps = w.editor()->undoStack()->count();
        QVERIFY(!w.insertWorksheet(2, 2));
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        QCOMPARE(w.editor()->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray().size(), 1);
        QVERIFY(w.statusBar()->currentMessage().contains(QLatin1String("as much object data")));
    }

    // A read-only publication takes no worksheet, from either command, and says so in the words every refused change uses.
    void aReadOnlyPublicationTakesNoWorksheetAndSaysSo()
    {
        jp::MainWindow w;
        w.resize(1280, 800);
        w.show();
        const auto made = jp::objects::blankSheetObject(2, 2);
        QApplication::clipboard()->setMimeData(jp::objects::withObject(new QMimeData, [made] { return made; }));
        w.setReadOnly(true);
        w.refuseReadOnlyChange();
        const QString words = w.statusBar()->currentMessage();
        QVERIFY(!words.isEmpty());
        const int steps = w.editor()->undoStack()->count();
        w.statusBar()->clearMessage();
        QVERIFY(!w.insertWorksheet(3, 3));
        QCOMPARE(w.statusBar()->currentMessage(), words);
        w.statusBar()->clearMessage();
        QVERIFY(!w.insertWorksheetFromClipboard());
        QCOMPARE(w.statusBar()->currentMessage(), words);
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        QCOMPARE(w.editor()->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray().size(), 0);
        w.setReadOnly(false);
        QApplication::clipboard()->clear();
    }

    // While a master page is edited nothing is put on it (a worksheet there could not be edited): both commands refuse in words and add nothing.
    void noWorksheetIsPutOnAMasterPage()
    {
        jp::MainWindow w;
        w.resize(1280, 800);
        w.show();
        const auto made = jp::objects::blankSheetObject(2, 2);
        QApplication::clipboard()->setMimeData(jp::objects::withObject(new QMimeData, [made] { return made; }));
        QVERIFY(!w.editor()->doc()->masters.isEmpty());
        w.editor()->setMasterView(w.editor()->doc()->masters.first()->id);
        const int steps = w.editor()->undoStack()->count();
        QVERIFY(!w.insertWorksheet(3, 3));
        QVERIFY(w.statusBar()->currentMessage().contains(QLatin1String("master page")));
        w.statusBar()->clearMessage();
        QVERIFY(!w.insertWorksheetFromClipboard());
        QVERIFY(w.statusBar()->currentMessage().contains(QLatin1String("master page")));
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        QCOMPARE(w.editor()->doc()->masters.first()->props.value(QStringLiteral("charts")).toArray().size(), 0);
        w.editor()->setMasterView(QString());
        QVERIFY(w.insertWorksheet(3, 3));
        w.sheetVisit()->end();
        QApplication::clipboard()->clear();
    }

    // A visit that changes one cell of an object whose entry names fewer cells than the workbook uses keeps the entry and the cells outside it, and the picture and the saved entry are those cells and no others.
    // fails when off: yes (the picture drawn from every cell in use: the violet cells show)
    void aVisitNeverChangesTheCellsAnObjectShows()
    {
        jp::MainWindow w;
        w.resize(1280, 800);
        w.show();
        const auto made = pagesheet::objectWithCellsOutsideItsEntry();
        QVERIFY(made);
        QApplication::clipboard()->setMimeData(jp::objects::withObject(new QMimeData, [made] { return made; }));
        w.act(QStringLiteral("ins.worksheetClipboard"))->trigger();
        QVERIFY(w.sheetVisit()->edit()->isOpen());
        pagesheet::typeCell(w.sheetVisit()->edit()->pane(), QStringLiteral("A1"), QStringLiteral("5"));
        pagesheet::leaveWithEsc(w.sheetVisit()->edit());
        const QJsonArray charts = w.editor()->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray();
        QCOMPARE(charts.size(), 1);
        const auto object = objectOf(w, charts[0].toObject().value(QStringLiteral("item")).toString());
        QVERIFY(object);
        pagesheet::checkTheEntryHidesTheRest(object->partBytes, object->previewPng, object->widthEmu, object->heightEmu);
        QApplication::clipboard()->clear();
    }


    // A range copied in JeffCrunch (a wide column and a tall row) is put in by From Clipboard with a frame as large as its cells are drawn, not larger.
    // fails when off: yes (the frame measured in 48 by 15 points to a cell: 1.5 times too large each way)
    void aCopiedRangeHasAFrameExactlyItsSize()
    {
        jp::MainWindow w;
        w.resize(1280, 800);
        w.show();
        const auto made = pagesheet::wideTallRangeObject();
        QVERIFY(made);
        QApplication::clipboard()->setMimeData(jp::objects::withObject(new QMimeData, [made] { return made; }));
        w.act(QStringLiteral("ins.worksheetClipboard"))->trigger();
        const QJsonArray charts = w.editor()->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray();
        QCOMPARE(charts.size(), 1);
        const auto object = objectOf(w, charts[0].toObject().value(QStringLiteral("item")).toString());
        QVERIFY(object);
        QVERIFY(pagesheet::frameIsExactly(object->partBytes, object->widthEmu, object->heightEmu, 3, 4));
        QCOMPARE(object->widthEmu, qint64(pagesheet::wideTallFrameEmu().width()));
        QCOMPARE(object->heightEmu, qint64(pagesheet::wideTallFrameEmu().height()));
        w.sheetVisit()->end();
        QApplication::clipboard()->clear();
    }

    // From Clipboard is on only while a worksheet is on the clipboard; Blank Worksheet puts in 7 columns by 10 rows, a frame as large as those cells are drawn (48 by 15 points each: 64 by 20 dots at 96 to the inch).
    void fromClipboardFollowsTheClipboardAndABlankWorksheetHasItsSize()
    {
        jp::MainWindow w;
        w.resize(1280, 800);
        w.show();
        QApplication::clipboard()->clear();
        w.refreshWorksheetClipboard();
        QVERIFY(!w.act(QStringLiteral("ins.worksheetClipboard"))->isEnabled());
        QApplication::clipboard()->setText(QStringLiteral("words"));
        w.refreshWorksheetClipboard();
        QVERIFY(!w.act(QStringLiteral("ins.worksheetClipboard"))->isEnabled());
        const auto made = jp::objects::blankSheetObject(2, 2);
        QApplication::clipboard()->setMimeData(jp::objects::withObject(new QMimeData, [made] { return made; }));
        QVERIFY(w.act(QStringLiteral("ins.worksheetClipboard"))->isEnabled());   // (the clipboard's own signal turned it on)
        QApplication::clipboard()->clear();
        w.act(QStringLiteral("ins.worksheet"))->trigger();
        const QJsonArray charts = w.editor()->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray();
        QCOMPARE(charts.size(), 1);
        const auto object = objectOf(w, charts[0].toObject().value(QStringLiteral("item")).toString());
        QVERIFY(object);
        QCOMPARE(object->widthEmu, qint64(jp::objects::kBlankWorksheetColumns * 48) * ole::kEmuPerPoint);
        QCOMPARE(object->heightEmu, qint64(jp::objects::kBlankWorksheetRows * 15) * ole::kEmuPerPoint);
        QCOMPARE(jp::objects::kBlankWorksheetColumns, 7);
        QCOMPARE(jp::objects::kBlankWorksheetRows, 10);
        QCOMPARE(w.editor()->doc()->pages[0]->items.back()->rect.size(), QSizeF(7 * 48, 10 * 15));
        w.sheetVisit()->end();
    }

    // Pictures for the review: the Insert tab with the picker open, a worksheet just inserted, and the page after the work. Skipped unless the folder is given.
    void picturesOfInsertWorksheet()
    {
        if (pagesheet::shotDir().isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        jp::MainWindow w;
        w.resize(1280, 800);
        w.show();
        w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Insert")));
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("pub-insert-tab")));
        QMenu *menu = jp::makeWorksheetMenu(&w, {w.act(QStringLiteral("ins.worksheet")), w.act(QStringLiteral("ins.worksheetClipboard"))}, [](int, int) {});
        auto *grid = qobject_cast<jp::WorksheetGrid *>(menu->findChild<QWidgetAction *>()->defaultWidget());
        QTest::keyClick(grid, Qt::Key_Right);
        for (int i = 0; i < 3; ++i) QTest::keyClick(grid, Qt::Key_Right);
        QTest::keyClick(grid, Qt::Key_Down);
        QTest::keyClick(grid, Qt::Key_Down);
        menu->show();
        QVERIFY(pagesheet::shoot(menu, QStringLiteral("pub-insert-picker")));
        delete menu;
        w.act(QStringLiteral("ins.worksheet"))->trigger();   // (the Blank Worksheet command, as a person uses it)
        QVERIFY(w.sheetVisit()->edit()->isOpen());
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("pub-inserted-visit")));
        pagesheet::insertWork(w.sheetVisit()->edit());
        pagesheet::leaveWithEsc(w.sheetVisit()->edit());
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("pub-after-the-work")));
    }

    void picturesOfAVisit()
    {
        if (pagesheet::shotDir().isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        jp::MainWindow w;
        const QString item = windowWithSheet(w, {"Name", "Total", "North", "12", "South", "30"});
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("pub-visit")));
        w.sheetVisit()->end();
        jp::Item *it = w.editor()->doc()->item(item);
        it->rect.moveTop(0);
        w.canvas()->scrollToPage();
        w.editor()->select(item);
        doubleClick(w, item);
        QVERIFY(w.sheetVisit()->isOpen());
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("pub-visit-tight")));
        w.sheetVisit()->end();
    }

    // ---- the window's ribbon while a worksheet is edited in place (Dec 5): the worksheet's tabs in place of its own, and its own back when the visit ends

    void theWorksheetsTabsShowWhileTheVisitIsOpen()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        w.editor()->select(item);
        doubleClick(w, item);
        sheetvisittabs::checkSwap(w.ribbon(), w.sheetVisit()->edit());
        sheetvisittabs::checkCommandsWork(w.ribbon(), w.sheetVisit()->edit());
        sheetvisittabs::checkKeys(w.sheetVisit()->edit());
    }

    void everyEndOfAVisitGivesTheTabsBackAsTheyWere()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        sheetvisittabs::checkEveryEndGivesTheTabsBack(
            w.ribbon(),
            [&]() -> jp::PageSheetEdit * {
                w.editor()->select(item);
                doubleClick(w, item);
                return w.sheetVisit()->edit();
            },
            [&] { QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(2, 2)); });
    }

    void theProgramsContextTabsWaitBehindTheWorksheetsTabs()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        sheetvisittabs::checkWhatTheProgramAsksForWaits(w.ribbon(), [&]() -> jp::PageSheetEdit * {
            w.editor()->select(item);
            doubleClick(w, item);
            return w.sheetVisit()->edit();
        });
    }

    void picturesOfTheWorksheetsTabs()
    {
        if (pagesheet::shotDir().isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        jp::MainWindow w;
        const QString item = windowWithSheet(w, {"Name", "Total", "North", "12", "South", "30"});
        doubleClick(w, item);
        QVERIFY(w.sheetVisit()->isOpen());
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("pub-tabs-wide")));
        const QSize wide = w.size();
        w.resize(w.minimumSizeHint().expandedTo(QSize(640, 600)));
        QCoreApplication::processEvents();
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("pub-tabs-narrow")));
        w.resize(w.minimumSizeHint().width(), wide.height());
        QCoreApplication::processEvents();
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("pub-tabs-min")));
        w.resize(wide);
        w.sheetVisit()->end();
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("pub-tabs-after")));
    }

    void manyVisitsLeaveNothingBehind()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        sheetvisittabs::checkNothingLeaks(&w, w.ribbon(), [&]() -> jp::PageSheetEdit * {
            w.editor()->select(item);
            doubleClick(w, item);
            return w.sheetVisit()->edit();
        });
    }

    // ---- after the first review of the tabs (Dec 5)

    void noTextOfTheWorksheetsTabsIsNew()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        sheetvisittabs::checkNoNewTexts(QStringLiteral(JP_TEST_DATA "/../../translations/jeffoffice.ts"), w.ribbon(), [&]() -> jp::PageSheetEdit * {
            w.editor()->select(item);
            doubleClick(w, item);
            return w.sheetVisit()->edit();
        });
    }

    void everyShortcutOfTheWindowIsTheSheetsOrEndsTheVisitFirst()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        int toTheSheet = 0;
        QStringList ends, windows;
        sheetvisittabs::checkEveryWindowShortcut(
            &w,
            [&]() -> jp::PageSheetEdit * {
                w.editor()->select(item);
                doubleClick(w, item);
                return w.sheetVisit()->edit();
            },
            [&] { return QStringLiteral("%1;%2;%3").arg(w.editor()->isModified()).arg(w.editor()->undoStack()->index()).arg(objectOf(w, item).has_value()); }, &toTheSheet, &ends, &windows);
        QVERIFY(toTheSheet > 30);
        QVERIFY2(ends.contains(QStringLiteral("F12")), "Save As (F12) ends the visit first");
    }

    void theClipboardButtonsOfTheWindowAreOffWhileTheVisitIsOpen()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        sheetvisittabs::checkClipboardButtonsAreOff(
            &w, w.ribbon(),
            [&]() -> jp::PageSheetEdit * {
                w.editor()->select(item);
                doubleClick(w, item);
                return w.sheetVisit()->edit();
            },
            [&] { return QStringLiteral("%1;%2;%3").arg(w.editor()->isModified()).arg(w.editor()->undoStack()->index()).arg(objectOf(w, item).has_value()); });
    }

    void theWorksheetsTabsCutNothingShortAtTheNarrowestWindow()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        sheetvisittabs::checkNothingIsCutShortAtTheNarrowest(&w, w.ribbon(), [&]() -> jp::PageSheetEdit * {
            w.editor()->select(item);
            doubleClick(w, item);
            return w.sheetVisit()->edit();
        });
    }

    void tenFormatCommandsWorkThroughTheirButtonsOnAWorkbookThatKeepsFormats()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        auto styled = objectOf(w, item);
        *styled = pagesheet::withStyles(*styled);
        QVERIFY(jp::pageobject::set(*w.editor()->doc(), *w.editor()->doc()->pages[0], item, *styled));
        doubleClick(w, item);
        sheetvisittabs::checkFormatButtonsWork(w.ribbon(), w.sheetVisit()->edit(), [&] { return w.editor()->undoStack()->count(); });
    }

    void aFormatRefusalIsToldInTheStatusBar()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        doubleClick(w, item);
        sheetvisittabs::checkRefusalShowsInTheStatusBar(w.ribbon(), w.sheetVisit()->edit(), w.statusBar(), pagesheet::shotDir().isEmpty() ? QString() : QStringLiteral("pub-refusal"));
    }

    void theCollapsedStateAChangeDuringAVisitIsKept()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        sheetvisittabs::checkCollapsedStateIsKept(w.ribbon(), [&]() -> jp::PageSheetEdit * {
            w.editor()->select(item);
            doubleClick(w, item);
            return w.sheetVisit()->edit();
        });
    }

    // ---- after the review (Dec 4)

    void closingTheWindowWithAVisitOpenAsksAboutTheWork()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        const auto old = objectOf(w, item);
        const int steps = w.editor()->undoStack()->count();
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        QVERIFY(!w.editor()->isModified());
        pagesheet::BoxAnswerer answer(QMessageBox::Cancel);
        QVERIFY(!w.close());
        QCOMPARE(answer.answered(), 1);
        QVERIFY(!w.sheetVisit()->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(w.ribbon()));
        QVERIFY(w.editor()->isModified());
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);
        QVERIFY(objectOf(w, item)->partBytes != old->partBytes);
    }

    // Every way of making a file or a printout from the page (a web page, pictures as SVG, an e-book, a PDF) ends a visit first and keeps the work.
    void everyOutputEndsAVisitFirst()
    {
        QTemporaryDir dir;
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        const int expected = w.editor()->undoStack()->index();
        const QStringList kinds = {QStringLiteral("html"), QStringLiteral("svg"), QStringLiteral("pdf"), QStringLiteral("epub")};
        for (const QString &kind : kinds) {
            w.editor()->select(item);
            doubleClick(w, item);
            QVERIFY2(w.sheetVisit()->isOpen(), qPrintable(kind));
            pagesheet::work(w.sheetVisit()->edit());
            const QString path = dir.filePath(QStringLiteral("out.") + kind);
            QString error;
            if (kind == QLatin1String("html")) QVERIFY(w.exportHtmlTo(path));
            else if (kind == QLatin1String("svg")) QVERIFY2(w.exportSvgTo(path, &error), qPrintable(error));
            else if (kind == QLatin1String("pdf")) QVERIFY(w.exportPdfTo(path, jp::MainWindow::PdfSettings()));
            else QVERIFY2(w.exportEpubTo(path, QStringLiteral("t"), QStringLiteral("a"), false, &error), qPrintable(error));
            QVERIFY2(!w.sheetVisit()->isOpen(), qPrintable(kind));
            QVERIFY(sheetvisittabs::tabsAreBack(w.ribbon()));
            QCOMPARE(w.editor()->undoStack()->index(), expected + 1);   // (one step for the visit)
            w.editor()->undoStack()->undo();   // (so that the next visit has something to change again)
            QCOMPARE(w.editor()->undoStack()->index(), expected);
        }
    }

    void saveAsDuringAVisitSavesTheWork()
    {
        QTemporaryDir dir;
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        const auto old = objectOf(w, item);
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        const QString path = dir.filePath(QStringLiteral("saved.jpub"));
        QVERIFY(w.saveTo(path));
        QVERIFY(!w.sheetVisit()->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(w.ribbon()));
        const auto kept = objectOf(w, item);
        QVERIFY(kept->partBytes != old->partBytes);
        jp::MainWindow other;
        other.openFile(path);
        const auto reopened = jp::pageobject::of(*other.editor()->doc(), *other.editor()->doc()->pages[0], item);
        QVERIFY(reopened);
        QCOMPARE(reopened->partBytes, kept->partBytes);
    }

    void aKeepThatTheFileCannotHoldLeavesTheVisitOpen()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        const auto old = objectOf(w, item);
        const int steps = w.editor()->undoStack()->count();
        doubleClick(w, item);
        jp::PageSheetEdit *visit = w.sheetVisit()->edit();
        QString big;
        for (int i = 0; i < 3000; ++i) big += QString::number(i * 7919) + QLatin1Char(' ');
        QVERIFY(visit->pane()->session()->type(0, 0, 3, big).ok);
        QStringList asked;
        visit->setFailureAsker([&](const QString &why, bool must) {
            asked << why + (must ? QStringLiteral("|must") : QStringLiteral("|ask"));
            return false;
        });
        ole::Limits tight = ole::limits();
        tight.objectBytes = old->partBytes.size();
        ole::setLimits(tight);
        const auto reset = qScopeGuard([] { ole::resetLimits(); });
        visit->end();
        QCOMPARE(asked.size(), 1);
        QVERIFY2(asked.first().contains(QStringLiteral("too large")), qPrintable(asked.first()));
        QVERIFY(visit->isOpen());
        QVERIFY(sheetvisittabs::swapped(w.ribbon()));   // (a keep that failed leaves the visit open, and the worksheet's tabs are still the ribbon's)
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        QCOMPARE(objectOf(w, item)->partBytes, old->partBytes);
        w.sheetVisit()->end();
        QCOMPARE(asked.size(), 2);
        QVERIFY(asked.last().endsWith(QStringLiteral("|must")));
        QVERIFY(!visit->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(w.ribbon()));   // (after Discard, the window's own)
        QCOMPARE(objectOf(w, item)->partBytes, old->partBytes);
    }

    // A workbook over the limits says so in the workbook's own words (which name the limit); a damaged one says it cannot be read: not "too large".
    void aRefusedWorkbookSaysWhyAndADamagedOneIsNotCalledLarge()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        auto damaged = objectOf(w, item);
        jp::ZipWriter z;   // (a package, but not a workbook)
        z.add(QStringLiteral("note.txt"), QByteArray("hello"), true);
        damaged->partBytes = z.finish();
        QVERIFY(jp::pageobject::set(*w.editor()->doc(), *w.editor()->doc()->pages[0], item, *damaged));
        w.statusBar()->clearMessage();
        w.editSheetObject(item);
        const QString said = w.statusBar()->currentMessage();
        QVERIFY(!w.sheetVisit()->isOpen());
        QVERIFY2(!said.isEmpty(), "a refusal is said");
        QVERIFY2(!said.contains(QStringLiteral("too large")), qPrintable(said));
    }

    void theGridShowsResultsOfFormulas()
    {
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        auto formulas = objectOf(w, item);
        *formulas = pagesheet::withFormulas(*formulas);
        QVERIFY(jp::pageobject::set(*w.editor()->doc(), *w.editor()->doc()->pages[0], item, *formulas));
        doubleClick(w, item);
        jp::PageSheetEdit *visit = w.sheetVisit()->edit();
        QVERIFY(visit->isOpen());
        QCOMPARE(pagesheet::shown(visit->pane(), QStringLiteral("D2")), QStringLiteral("24"));
        QCOMPARE(pagesheet::shown(visit->pane(), QStringLiteral("D3")), QStringLiteral("21"));
        w.sheetVisit()->end();
    }

    void screenshotsAfterTheReview()
    {
        if (pagesheet::shotDir().isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        jp::MainWindow w;
        const QString item = windowWithSheet(w);
        auto formulas = objectOf(w, item);
        *formulas = pagesheet::withFormulas(*formulas);
        QVERIFY(jp::pageobject::set(*w.editor()->doc(), *w.editor()->doc()->pages[0], item, *formulas));
        const double base = w.canvas()->zoom();
        for (const double factor : {1.0, 2.0}) {
            w.canvas()->setZoom(base * factor);
            w.editor()->select(item);
            QVERIFY(w.editSheetObject(item));
            jp::PageSheetEdit *visit = w.sheetVisit()->edit();
            QVERIFY(visit->isOpen());
            pagesheet::selectCell(visit->pane(), QStringLiteral("D3"));
            QVERIFY(pagesheet::shoot(&w, QStringLiteral("pub-after-%1").arg(int(factor * 100))));
            w.sheetVisit()->end();
        }
    }
};

JP_TEST_CLASS(PubSheetVisitTests)
#include "tst_pub_sheetvisit.moc"
