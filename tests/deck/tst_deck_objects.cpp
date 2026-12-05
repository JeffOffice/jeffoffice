// Tests of JeffDeck's objects of other apps (Insert > Object, Paste Special as an object, double-click to edit, the list). Every file is made here in code; no other program is started
// (the edit's opener is a stand-in that notes the path).
#include "../isolatesettings.h"
#include "../withdialog.h"
#include "../pagesheethelpers.h"
#include "../sheetvisittabs.h"
#include "app/pagesheetvisit.h"
#include "app/objects.h"
#include "app/ribbon.h"
#include "app/objectsdialog.h"
#include "app/worksheetgrid.h"
#include "app/theme.h"
#include "deckhelpers.h"
#include "io/pptxexport.h"
#include "io/zip.h"
#include "office/chart.h"
#include "office/chart_write.h"
#include "office/package.h"
#include "office/theme.h"

#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QWidgetAction>
#include <QMenu>
#include <QPushButton>
#include <QMessageBox>
#include <QScopeGuard>
#include <QScrollBar>
#include <QSignalSpy>
#include <QStatusBar>
#include <QTemporaryDir>

namespace ole = jp::office::ole;

namespace {

objects::Grid gridOf(const QStringList &texts, int columns)
{
    objects::Grid grid;
    for (int i = 0; i < texts.size(); i += columns) {
        QVector<objects::CellValue> row;
        for (int c = 0; c < columns && i + c < texts.size(); ++c) {
            objects::CellValue v;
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

QByteArray withChart(const QByteArray &zip)
{
    QMap<QString, QByteArray> parts;
    readZip(zip, parts);
    parts[QStringLiteral("xl/charts/chart1.xml")] = office::writeChartPart(office::blankChart(office::defaultTheme()));
    QByteArray types = parts.value(QStringLiteral("[Content_Types].xml"));
    types.replace("</Types>", "<Override PartName=\"/xl/charts/chart1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.drawingml.chart+xml\"/></Types>");
    parts[QStringLiteral("[Content_Types].xml")] = types;
    ZipWriter zw;
    for (auto it = parts.cbegin(); it != parts.cend(); ++it) zw.add(it.key(), it.value(), true);
    return zw.finish();
}

QByteArray docxOf(const QStringList &paragraphs)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    QByteArray body;
    for (const QString &p : paragraphs) body += "<w:p><w:r><w:t xml:space=\"preserve\">" + p.toUtf8() + "</w:t></w:r></w:p>";
    w.addPart(QStringLiteral("/word/document.xml"),
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body>") + body + "</w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

QString savedFile(const QTemporaryDir &dir, const QString &name, const QByteArray &bytes)
{
    const QString path = dir.filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return QString();
    f.write(bytes);
    return path;
}


std::unique_ptr<Document> sample()
{
    auto d = deck::newPresentation();
    deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
    return d;
}

QVector<QString> objectItems(const Document &d)
{
    QVector<QString> ids;
    for (const auto &page : d.pages)
        for (const QJsonValue &v : page->props.value(QStringLiteral("charts")).toArray())
            if (v.toObject().value(QStringLiteral("kind")).toString() == QLatin1String("object")) ids << v.toObject().value(QStringLiteral("item")).toString();
    return ids;
}

std::optional<ole::EmbeddedObject> objectOnSlide(const Document &d, int slide, const QString &item) { return deck::pageObjectOf(d, *d.pages[slide], item); }

} // namespace

class DeckObjectTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }

    void aRangeAChartAndAPageAreEachPutInWithAPicture()
    {
        QTemporaryDir dir;
        const QString book = savedFile(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"Name", "Total", "North", "12", "South", "30"}, 2)));
        const QString chart = savedFile(dir, QStringLiteral("chart.xlsx"), withChart(objects::rangePackage(gridOf({"a", "1"}, 2))));
        const QString page = savedFile(dir, QStringLiteral("page.docx"), docxOf({QStringLiteral("First page words")}));
        DeckWindow w;
        w.editor()->setDocument(sample());
        QVERIFY(w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("A1:B3")));
        QVERIFY(w.insertObjectFrom(objects::Source::Chart, chart, QString()));
        QVERIFY(w.insertObjectFrom(objects::Source::Page, page, QStringLiteral("1")));
        const QVector<QString> items = objectItems(*w.editor()->doc());
        QCOMPARE(items.size(), 3);
        QStringList kinds;
        for (const QString &id : items) {
            const auto o = objectOnSlide(*w.editor()->doc(), 0, id);
            QVERIFY(o && o->isOurs);
            QVERIFY(QImage::fromData(o->previewPng, "PNG").width() > 0);
            kinds << objects::kindWords(*o);
        }
        QCOMPARE(kinds, (QStringList{QStringLiteral("Spreadsheet range"), QStringLiteral("Chart"), QStringLiteral("Document page")}));
        // (A page past the end is said, and nothing is put in.)
        QVERIFY(!w.insertObjectFrom(objects::Source::Page, page, QStringLiteral("9")));
        QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("page")));
        QCOMPARE(objectItems(*w.editor()->doc()).size(), 3);
        // One step undoes an insert.
        w.editor()->undoStack()->undo();
        QCOMPARE(objectItems(*w.editor()->doc()).size(), 2);
    }

    void theObjectsSurviveSaveAndReopen()
    {
        QTemporaryDir dir;
        const QString book = savedFile(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"a", "1", "b", "2"}, 2)));
        const QString page = savedFile(dir, QStringLiteral("page.docx"), docxOf({QStringLiteral("Words")}));
        DeckWindow w;
        w.editor()->setDocument(sample());
        QVERIFY(w.insertObjectFrom(objects::Source::Range, book, QString()));
        QVERIFY(w.insertObjectFrom(objects::Source::Page, page, QStringLiteral("1")));
        const QVector<QString> before = objectItems(*w.editor()->doc());
        QCOMPARE(before.size(), 2);
        const auto first = objectOnSlide(*w.editor()->doc(), 0, before[0]);
        QVERIFY(first);
        const QString file = dir.filePath(QStringLiteral("out.pptx"));
        QVERIFY(w.saveTo(file));
        DeckWindow again;
        QVERIFY(again.openFile(file));
        const QVector<QString> after = objectItems(*again.editor()->doc());
        QCOMPARE(after.size(), 2);
        int sheets = 0, pages = 0;
        for (const QString &id : after) {
            const auto o = objectOnSlide(*again.editor()->doc(), 0, id);
            QVERIFY(o && o->isOurs);
            QVERIFY(!o->previewPng.isEmpty());
            sheets += o->kind() == ole::Kind::Sheet;
            pages += o->kind() == ole::Kind::Page;
            if (o->kind() == ole::Kind::Sheet) QCOMPARE(o->partBytes, first->partBytes);
        }
        QCOMPARE(sheets, 1);
        QCOMPARE(pages, 1);
    }

    void openingInTheOwnProgramAndASaveIsOneStep()
    {
        QTemporaryDir dir, temp;
        const QString book = savedFile(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"Name", "Total", "North", "12"}, 2)));
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        EmbeddedEdit *ed = w.objectEditor();
        ed->setTempRoot(temp.path());
        ed->setPollInterval(600000);
        QStringList opened;
        ed->setOpener([&](const QString &path, ole::Kind) {
            opened << path;
            return true;
        });
        QVERIFY(w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("A1:B2")));
        const QString item = objectItems(*w.editor()->doc()).first();
        const auto old = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(old);
        w.editor()->select(item);
        Item *shown = w.editor()->doc()->item(item);
        QVERIFY(shown);
        // (a double click edits a worksheet in place now; the program that made the object is the command the Objects list's Open runs)
        QVERIFY(w.editObject(item));
        QTRY_COMPARE(opened.size(), 1);
        QSignalSpy saves(ed, &EmbeddedEdit::objectSaved);
        const QByteArray changed = objects::rangePackage(gridOf({"Name", "Total", "North", "99", "West", "5"}, 2));
        {
            QFile f(opened.first());
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(changed);
        }
        QTRY_VERIFY((ed->pollNow(), saves.count() >= 1));
        const auto now = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(now);
        QCOMPARE(now->partBytes, changed);
        QVERIFY(now->previewPng != old->previewPng);
        // One step undoes it.
        w.editor()->undoStack()->undo();
        const auto undone = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(undone);
        QCOMPARE(undone->partBytes, old->partBytes);
        QCOMPARE(undone->previewPng, old->previewPng);
    }

    void aPastedCopyIsItsOwnObjectAndItsEditGoesToIt()
    {
        QTemporaryDir dir, temp;
        const QString book = savedFile(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"Name", "Total", "North", "12"}, 2)));
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        EmbeddedEdit *ed = w.objectEditor();
        ed->setTempRoot(temp.path());
        ed->setPollInterval(600000);
        QStringList opened;
        ed->setOpener([&](const QString &path, ole::Kind) {
            opened << path;
            return true;
        });
        QVERIFY(w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("A1:B2")));
        const QString first = objectItems(*w.editor()->doc()).first();
        const auto old = objectOnSlide(*w.editor()->doc(), 0, first);
        QVERIFY(old);
        w.editor()->select(first);
        w.editor()->copy();
        w.editor()->paste();
        const QVector<QString> items = objectItems(*w.editor()->doc());
        QCOMPARE(items.size(), 2);
        const QString second = items[0] == first ? items[1] : items[0];
        QVERIFY(second != first);
        QVERIFY(w.editObject(second));
        QCOMPARE(opened.size(), 1);
        QSignalSpy saves(ed, &EmbeddedEdit::objectSaved);
        const QByteArray changed = objects::rangePackage(gridOf({"Name", "Total", "North", "99", "West", "5"}, 2));
        {
            QFile f(opened.first());
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(changed);
        }
        QTRY_VERIFY((ed->pollNow(), saves.count() >= 1));
        QCOMPARE(objectOnSlide(*w.editor()->doc(), 0, second)->partBytes, changed);
        QCOMPARE(objectOnSlide(*w.editor()->doc(), 0, first)->partBytes, old->partBytes);   // (the one that was not edited is as it was)
    }

    void aDuplicateOfAnObjectIsAnObjectToo()
    {
        QTemporaryDir dir;
        const QString book = savedFile(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"Name", "Total"}, 2)));
        DeckWindow w;
        w.editor()->setDocument(sample());
        QVERIFY(w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("A1:B1")));
        w.editor()->duplicateSelection();
        const QVector<QString> items = objectItems(*w.editor()->doc());
        QCOMPARE(items.size(), 2);
        QVERIFY(items[0] != items[1]);
        QCOMPARE(objectOnSlide(*w.editor()->doc(), 0, items[1])->partBytes, objectOnSlide(*w.editor()->doc(), 0, items[0])->partBytes);
        // One step undoes the duplicate, entry and all.
        w.editor()->undoStack()->undo();
        QCOMPARE(objectItems(*w.editor()->doc()).size(), 1);
    }

    void aSaveFromTheOtherAppLeavesTheTypingBeing()
    {
        QTemporaryDir dir, temp;
        const QString book = savedFile(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"Name", "Total", "North", "12"}, 2)));
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        EmbeddedEdit *ed = w.objectEditor();
        ed->setTempRoot(temp.path());
        ed->setPollInterval(600000);
        QStringList opened;
        ed->setOpener([&](const QString &path, ole::Kind) {
            opened << path;
            return true;
        });
        QVERIFY(w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("A1:B2")));
        const QString item = objectItems(*w.editor()->doc()).first();
        QVERIFY(w.editObject(item));
        Editor *e = w.editor();
        auto *title = static_cast<TextItem *>(e->doc()->pages[0]->items[0].get());
        e->select(title->id);
        e->beginTextEdit(title->id, 0);
        QVERIFY(e->isEditingText());
        e->cursor().insertText(QStringLiteral("typed words"));
        e->textEdited();
        const int caret = e->cursor().position();
        QSignalSpy saves(ed, &EmbeddedEdit::objectSaved);
        const QByteArray changed = objects::rangePackage(gridOf({"Name", "Total", "North", "99", "West", "5"}, 2));
        {
            QFile f(opened.first());
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(changed);
        }
        QTRY_VERIFY((ed->pollNow(), saves.count() >= 1));
        QCOMPARE(objectOnSlide(*e->doc(), 0, item)->partBytes, changed);   // (the object is updated)
        QVERIFY(e->isEditingText());   // (and the typing is still going on, where it was)
        QCOMPARE(e->textTarget().itemId, title->id);
        QCOMPARE(e->cursor().position(), caret);
        QCOMPARE(e->editDoc()->toPlainText(), QStringLiteral("typed words"));
    }

    void aMissingProgramIsSaidInTheStatusBar()
    {
        QTemporaryDir dir, temp;
        const QString book = savedFile(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"a", "1"}, 2)));
        DeckWindow w;
        w.editor()->setDocument(sample());
        w.objectEditor()->setTempRoot(temp.path());
        w.objectEditor()->setOpener([](const QString &, ole::Kind) { return false; });
        QVERIFY(w.insertObjectFrom(objects::Source::Range, book, QString()));
        QVERIFY(!w.editObject(objectItems(*w.editor()->doc()).first()));
        QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("can't be opened")));
        QCOMPARE(w.objectEditor()->openCount(), 0);
    }

    void pasteSpecialAsObjectPutsAnObjectIn()
    {
        const auto object = objects::rangeObject(gridOf({"x", "1", "y", "2"}, 2));
        QVERIFY(object);
        DeckWindow w;
        w.editor()->setDocument(sample());
        auto *mime = new QMimeData;
        mime->setText(QStringLiteral("plain words"));
        QApplication::clipboard()->setMimeData(objects::withObject(mime, [object] { return object; }));
        QTRY_VERIFY(w.act(QStringLiteral("edit.pasteObject"))->isEnabled());
        // Plain paste stays as it was: no object.
        w.editor()->paste();
        QCOMPARE(objectItems(*w.editor()->doc()).size(), 0);
        w.act(QStringLiteral("edit.pasteObject"))->trigger();
        const QVector<QString> items = objectItems(*w.editor()->doc());
        QCOMPARE(items.size(), 1);
        const auto put = objectOnSlide(*w.editor()->doc(), 0, items.first());
        QVERIFY(put && put->isOurs);
        QCOMPARE(put->partBytes, object->partBytes);
    }

    void theListShowsWordsAndConvertLeavesAPictureWithNoPart()
    {
        QTemporaryDir dir;
        const QString book = savedFile(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"a", "1", "b", "2"}, 2)));
        const QString page = savedFile(dir, QStringLiteral("page.docx"), docxOf({QStringLiteral("Words")}));
        DeckWindow w;
        w.editor()->setDocument(sample());
        QVERIFY(w.insertObjectFrom(objects::Source::Range, book, QString()));
        QVERIFY(w.insertObjectFrom(objects::Source::Page, page, QStringLiteral("1")));
        const QVector<QString> items = objectItems(*w.editor()->doc());
        QCOMPARE(items.size(), 2);
        withDialog([&] { w.showObjects(); }, QStringLiteral("objectListDialog"), [&](QDialog *d) {
            auto *list = qobject_cast<objects::ObjectListDialog *>(d);
            QVERIFY(list);
            shotOf(d, QStringLiteral("deck-objects-list"));
            QCOMPARE(list->rowCount(), 2);
            QCOMPARE(list->textAt(0, 1), QStringLiteral("Spreadsheet range"));
            QCOMPARE(list->textAt(1, 1), QStringLiteral("Document page"));
            for (int i = 0; i < 2; ++i) {
                QVERIFY(!list->textAt(i, 2).isEmpty());
                QVERIFY(!list->textAt(i, 1).contains(QStringLiteral(".")));   // (no program ID)
            }
            list->select(0);
            d->findChild<QPushButton *>(QStringLiteral("objectConvert"))->click();
            QCOMPARE(list->rowCount(), 1);
        });
        // The first is a picture with no part now; the other is still an object.
        QCOMPARE(objectItems(*w.editor()->doc()).size(), 1);
        QVERIFY(w.editor()->doc()->item(items[0]));
        QVERIFY(!objectOnSlide(*w.editor()->doc(), 0, items[0]));
        // Saved, the file holds one package.
        const QString file = dir.filePath(QStringLiteral("out.pptx"));
        QVERIFY(w.saveTo(file));
        office::Package pkg;
        QVERIFY(pkg.readFile(file));
        int embeddings = 0;
        for (const QString &name : pkg.partNames())
            if (name.contains(QLatin1String("embeddings"))) ++embeddings;
        QCOMPARE(embeddings, 1);
        withDialog([&] { w.showObjects(); }, QStringLiteral("objectListDialog"), [&](QDialog *d) {
            d->findChild<QPushButton *>(QStringLiteral("objectDelete"))->click();
            QCOMPARE(qobject_cast<objects::ObjectListDialog *>(d)->rowCount(), 0);
        });
        QCOMPARE(objectItems(*w.editor()->doc()).size(), 0);
        QVERIFY(!w.editor()->doc()->item(items[1]));
    }

    // ---- a worksheet is edited in place on the slide (a double click, or Enter with it selected)

    // A window with one worksheet object on its slide, shown; the object's item.
    QString windowWithSheet(DeckWindow &w, const QTemporaryDir &dir, const QStringList &cells = {"Name", "Total", "North", "12"})
    {
        const QString book = savedFile(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf(cells, 2)));
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        if (!w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("A1:B2"))) return QString();
        const QString item = objectItems(*w.editor()->doc()).first();
        w.editor()->select(item);
        w.editor()->markSaved();
        return item;
    }

    QRect frameOf(DeckWindow &w, const QString &item)
    {
        const Item *it = w.editor()->doc()->item(item);
        return QRectF(w.canvas()->pageToView(it->rect.topLeft()), w.canvas()->pageToView(it->rect.bottomRight())).toRect();
    }

    void doubleClick(DeckWindow &w, const QString &item)
    {
        const QPoint at = frameOf(w, item).center();
        QTest::mouseDClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, at);
        if (QGuiApplication::mouseButtons() & Qt::LeftButton) QTest::mouseRelease(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, at);   // (the double click can leave the button down in the program's own record)
    }

    // ---- the window's ribbon while a worksheet is edited in place (Dec 5): the worksheet's tabs in place of its own, and its own back when the visit ends

    void theWorksheetsTabsShowWhileTheVisitIsOpen()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        w.editor()->select(item);
        doubleClick(w, item);
        sheetvisittabs::checkSwap(w.ribbon(), w.sheetVisit()->edit());
        sheetvisittabs::checkCommandsWork(w.ribbon(), w.sheetVisit()->edit());
        sheetvisittabs::checkKeys(w.sheetVisit()->edit());
    }

    void everyEndOfAVisitGivesTheTabsBackAsTheyWere()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        sheetvisittabs::checkEveryEndGivesTheTabsBack(
            w.ribbon(),
            [&]() -> PageSheetEdit * {
                w.editor()->select(item);
                doubleClick(w, item);
                return w.sheetVisit()->edit();
            },
            [&] { QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(2, 2)); });
    }

    void theProgramsContextTabsWaitBehindTheWorksheetsTabs()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        sheetvisittabs::checkWhatTheProgramAsksForWaits(w.ribbon(), [&]() -> PageSheetEdit * {
            w.editor()->select(item);
            doubleClick(w, item);
            return w.sheetVisit()->edit();
        });
    }

    void manyVisitsLeaveNothingBehind()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        sheetvisittabs::checkNothingLeaks(&w, w.ribbon(), [&]() -> PageSheetEdit * {
            w.editor()->select(item);
            doubleClick(w, item);
            return w.sheetVisit()->edit();
        });
    }

    // ---- after the first review of the tabs (Dec 5)

    void noTextOfTheWorksheetsTabsIsNew()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        sheetvisittabs::checkNoNewTexts(QStringLiteral(JD_SOURCE_DIR "/translations/jeffoffice.ts"), w.ribbon(), [&]() -> PageSheetEdit * {
            w.editor()->select(item);
            doubleClick(w, item);
            return w.sheetVisit()->edit();
        });
    }

    void everyShortcutOfTheWindowIsTheSheetsOrEndsTheVisitFirst()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        int toTheSheet = 0;
        QStringList ends, windows;
        sheetvisittabs::checkEveryWindowShortcut(
            &w,
            [&]() -> PageSheetEdit * {
                w.editor()->select(item);
                doubleClick(w, item);
                return w.sheetVisit()->edit();
            },
            [&] { return QStringLiteral("%1;%2;%3").arg(w.editor()->isModified()).arg(w.editor()->undoStack()->index()).arg(w.editor()->doc()->item(item) != nullptr); }, &toTheSheet, &ends, &windows);
        QVERIFY(toTheSheet > 30);
        QVERIFY2(ends.contains(QStringLiteral("F12")), "Save As (F12) ends the visit first");
    }

    void theClipboardButtonsOfTheWindowAreOffWhileTheVisitIsOpen()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        sheetvisittabs::checkClipboardButtonsAreOff(
            &w, w.ribbon(),
            [&]() -> PageSheetEdit * {
                w.editor()->select(item);
                doubleClick(w, item);
                return w.sheetVisit()->edit();
            },
            [&] { return QStringLiteral("%1;%2;%3").arg(w.editor()->isModified()).arg(w.editor()->undoStack()->index()).arg(w.editor()->doc()->item(item) != nullptr); });
    }

    void theWorksheetsTabsCutNothingShortAtTheNarrowestWindow()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        sheetvisittabs::checkNothingIsCutShortAtTheNarrowest(&w, w.ribbon(), [&]() -> PageSheetEdit * {
            w.editor()->select(item);
            doubleClick(w, item);
            return w.sheetVisit()->edit();
        });
    }

    void tenFormatCommandsWorkThroughTheirButtonsOnAWorkbookThatKeepsFormats()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        auto styled = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(styled);
        *styled = pagesheet::withStyles(*styled);
        QVERIFY(deck::setPageObject(*w.editor()->doc(), *w.editor()->doc()->pages[0], item, *styled));
        doubleClick(w, item);
        sheetvisittabs::checkFormatButtonsWork(w.ribbon(), w.sheetVisit()->edit(), [&] { return w.editor()->undoStack()->count(); });
    }

    void aFormatRefusalIsToldInTheStatusBar()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        doubleClick(w, item);
        sheetvisittabs::checkRefusalShowsInTheStatusBar(w.ribbon(), w.sheetVisit()->edit(), w.statusBar(), pagesheet::shotDir().isEmpty() ? QString() : QStringLiteral("deck-refusal"));
    }

    void picturesOfTheWorksheetsTabs()
    {
        if (pagesheet::shotDir().isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir, {"Name", "Total", "North", "12", "South", "30"});
        doubleClick(w, item);
        QVERIFY(w.sheetVisit()->isOpen());
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("deck-tabs-wide")));
        const QSize wide = w.size();
        w.resize(w.minimumSizeHint().width(), wide.height());
        QCoreApplication::processEvents();
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("deck-tabs-min")));
        w.resize(wide);
        w.sheetVisit()->end();
    }

    void theCollapsedStateAChangeDuringAVisitIsKept()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        sheetvisittabs::checkCollapsedStateIsKept(w.ribbon(), [&]() -> PageSheetEdit * {
            w.editor()->select(item);
            doubleClick(w, item);
            return w.sheetVisit()->edit();
        });
    }

    void aDoubleClickEditsTheWorksheetInPlaceAsOneStep()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        QVERIFY(!item.isEmpty());
        const auto old = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(old);
        const int steps = w.editor()->undoStack()->count();
        doubleClick(w, item);
        PageSheetEdit *visit = w.sheetVisit()->edit();
        QVERIFY(visit->isOpen());
        QCOMPARE(visit->gridRect(), frameOf(w, item));   // (the grid's cell area is the object's frame)
        QCOMPARE(w.sheetVisit()->edit()->pane()->session()->noFetchFunctions(), true);
        pagesheet::work(visit);
        QCOMPARE(pagesheet::shown(visit->pane(), QStringLiteral("B2")), QStringLiteral("42"));
        QCOMPARE(w.editor()->undoStack()->count(), steps);   // (nothing reaches the slide's undo while the grid is open)
        pagesheet::leaveWithEsc(visit);
        QVERIFY(!visit->isOpen());
        // one step for the visit: the bytes and the picture together
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);
        QVERIFY(w.editor()->isModified());
        const auto now = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(now && now->isOurs);
        QVERIFY(now->partBytes != old->partBytes);
        QVERIFY(now->previewPng != old->previewPng);
        w.editor()->undoStack()->undo();
        const auto undone = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(undone);
        QCOMPARE(undone->partBytes, old->partBytes);
        QCOMPARE(undone->previewPng, old->previewPng);
        w.editor()->undoStack()->redo();
        const auto again = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(again);
        QCOMPARE(again->partBytes, now->partBytes);
        QCOMPARE(again->previewPng, now->previewPng);
    }

    void enterWithTheObjectSelectedEditsItToo()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        QVERIFY(!item.isEmpty());
        w.canvas()->setFocus();
        QTest::keyClick(w.canvas(), Qt::Key_Return);
        QVERIFY(w.sheetVisit()->isOpen());
        w.sheetVisit()->end();
        QVERIFY(!w.sheetVisit()->isOpen());
    }

    void aVisitWithNoChangeMakesNoStepAndLeavesTheDocumentAlone()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        const int steps = w.editor()->undoStack()->count();
        doubleClick(w, item);
        QVERIFY(w.sheetVisit()->isOpen());
        pagesheet::leaveWithEsc(w.sheetVisit()->edit());
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        QVERIFY(!w.editor()->isModified());
        // typed and then undone inside the visit: still nothing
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
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        const int steps = w.editor()->undoStack()->count();
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        const QRect frame = frameOf(w, item);
        QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(frame.right() + 40, frame.bottom() + 40));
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

    void theGridFollowsAZoomAndAScroll()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        doubleClick(w, item);
        PageSheetEdit *visit = w.sheetVisit()->edit();
        QVERIFY(visit->isOpen());
        QCOMPARE(visit->gridRect(), frameOf(w, item));
        const double zoom = w.canvas()->zoom();
        w.canvas()->setZoom(zoom * 0.7);
        QTRY_VERIFY(visit->isOpen());
        QTRY_COMPARE(visit->gridRect(), frameOf(w, item));
        w.canvas()->setZoom(zoom * 1.3);
        QTRY_COMPARE(visit->gridRect(), frameOf(w, item));
        // a scroll moves the grid with the slide (or, when the object is scrolled out of sight, ends the visit)
        w.canvas()->setZoom(zoom * 2.5);
        QTRY_VERIFY(visit->isOpen());
        {
            QScrollBar *bar = w.canvas()->verticalScrollBar();
            QVERIFY(bar->maximum() > bar->minimum());
            const QRect before = visit->gridRect();
            bar->setValue(bar->value() + (bar->value() + 40 <= bar->maximum() ? 40 : -40));
            QTRY_VERIFY(visit->gridRect() != before);
            QCOMPARE(visit->gridRect(), frameOf(w, item));
        }
        w.sheetVisit()->end();
    }

    void eachRefusalIsToldAndChangesNothing()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        const int steps = w.editor()->undoStack()->count();
        auto refused = [&](const QString &word) {
            w.statusBar()->clearMessage();
            QString why;
            QVERIFY(w.sheetVisit()->start(item, &why) == PageSheetVisit::Start::Refused);
            QVERIFY2(why.contains(word), qPrintable(why));
            QVERIFY(!w.sheetVisit()->isOpen());
            QCOMPARE(w.editor()->undoStack()->count(), steps);
        };
        Item *it = w.editor()->doc()->item(item);
        it->rotation = 30;
        refused(QStringLiteral("turned"));
        it->rotation = 0;
        it->flipH = true;
        refused(QStringLiteral("flipped"));
        it->flipH = false;
        auto *pic = static_cast<PictureItem *>(it);
        const QRectF crop = pic->imgRect;
        pic->imgRect = crop.adjusted(-10, 0, 0, 0);
        refused(QStringLiteral("cropped"));
        pic->imgRect = crop;
        w.editor()->setReadOnly(true);
        refused(QStringLiteral("read-only"));
        w.editor()->setReadOnly(false);
        // (through the window: the words are in the status bar, and a double click on a turned one opens nothing)
        it->rotation = 30;
        doubleClick(w, item);
        QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("turned")));
        QVERIFY(!w.sheetVisit()->isOpen());
        it->rotation = 0;
        // a second visit while one is open
        doubleClick(w, item);
        QVERIFY(w.sheetVisit()->isOpen());
        QString why;
        QVERIFY(w.sheetVisit()->start(item, &why) == PageSheetVisit::Start::Refused);
        QVERIFY(why.contains(QStringLiteral("already")));
        w.sheetVisit()->end();
        QCOMPARE(w.editor()->undoStack()->count(), steps);
    }

    void aWorkbookOverThePageLimitsOpensInItsOwnProgramAsBefore()
    {
        QTemporaryDir dir, temp;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        // (a workbook of 30,000 cells, past the small limits of a page, put on the slide as the object)
        QString rows;
        for (int i = 0; i < 30000; i += 20) {
            rows += QStringLiteral("<row r=\"%1\">").arg(i / 20 + 1);
            for (int c = 0; c < 20 && i + c < 30000; ++c) rows += QStringLiteral("<c r=\"%1%2\"><v>%3</v></c>").arg(QChar('A' + c)).arg(i / 20 + 1).arg(i + c);
            rows += QStringLiteral("</row>");
        }
        const auto was = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(was);
        QByteArray big = objects::rangePackage(gridOf({"a", "1"}, 2));
        QMap<QString, QByteArray> parts;
        readZip(big, parts);
        QString sheet;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it)
            if (it.key().contains(QStringLiteral("worksheets/sheet1.xml"))) sheet = it.key();
        QVERIFY(!sheet.isEmpty());
        QByteArray xml = parts.value(sheet);
        const int from = xml.indexOf("<sheetData>"), to = xml.indexOf("</sheetData>");
        QVERIFY(from >= 0 && to > from);
        xml = xml.left(from) + "<sheetData>" + rows.toUtf8() + xml.mid(to);
        parts[sheet] = xml;
        ZipWriter zw;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) zw.add(it.key(), it.value(), true);
        ole::EmbeddedObject bigObject = *was;
        bigObject.partBytes = zw.finish();
        QVERIFY(deck::setPageObject(*w.editor()->doc(), *w.editor()->surface(), item, bigObject));
        EmbeddedEdit *ed = w.objectEditor();
        ed->setTempRoot(temp.path());
        ed->setPollInterval(600000);
        QStringList opened;
        ed->setOpener([&](const QString &path, ole::Kind) {
            opened << path;
            return true;
        });
        doubleClick(w, item);
        QVERIFY(!w.sheetVisit()->isOpen());
        QTRY_COMPARE(opened.size(), 1);
        ed->closeAll();
    }

    void theEditedWorksheetSurvivesSaveAndReopen()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        pagesheet::leaveWithEsc(w.sheetVisit()->edit());
        const auto edited = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(edited);
        const QString file = dir.filePath(QStringLiteral("out.pptx"));
        QVERIFY(w.saveTo(file));
        DeckWindow again;
        QVERIFY(again.openFile(file));
        const QVector<QString> items = objectItems(*again.editor()->doc());
        QCOMPARE(items.size(), 1);
        const auto reopened = objectOnSlide(*again.editor()->doc(), 0, items.first());
        QVERIFY(reopened && reopened->isOurs);
        QCOMPARE(reopened->partBytes, edited->partBytes);
        QCOMPARE(reopened->previewPng, edited->previewPng);
    }

    void aVisitIsEndedBeforeASave()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        const QString file = dir.filePath(QStringLiteral("mid.pptx"));
        QVERIFY(w.saveTo(file));
        QVERIFY(!w.sheetVisit()->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(w.ribbon()));
        DeckWindow again;
        QVERIFY(again.openFile(file));
        const auto saved = objectOnSlide(*again.editor()->doc(), 0, objectItems(*again.editor()->doc()).first());
        QVERIFY(saved);
        const auto live = objectOnSlide(*w.editor()->doc(), 0, item);
        QCOMPARE(saved->partBytes, live->partBytes);
    }

    void picturesOfAVisit()
    {
        if (pagesheet::shotDir().isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir, {"Name", "Total", "North", "12", "South", "30"});
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("deck-visit")));
        // (the tight case: the object moved to the top of the slide, so the name box and formula bar have no room above it)
        w.sheetVisit()->end();
        Item *it = w.editor()->doc()->item(item);
        it->rect.moveTop(0);
        w.canvas()->scrollToPage();
        w.editor()->select(item);
        doubleClick(w, item);
        QVERIFY(w.sheetVisit()->isOpen());
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("deck-visit-tight")));
        w.sheetVisit()->end();
    }

    // Pictures for the review (and the reference file): the Insert tab with the picker open, a worksheet just inserted, and the page after the work. Skipped unless the folders are given.
    void picturesOfInsertWorksheet()
    {
        if (pagesheet::shotDir().isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Insert")));
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("deck-insert-tab")));
        QMenu *menu = jp::makeWorksheetMenu(&w, {w.act(QStringLiteral("insert.worksheet")), w.act(QStringLiteral("insert.worksheet.clipboard")), w.act(QStringLiteral("insert.object.range"))}, [](int, int) {});
        auto *grid = qobject_cast<jp::WorksheetGrid *>(menu->findChild<QWidgetAction *>()->defaultWidget());
        QTest::keyClick(grid, Qt::Key_Right);
        for (int i = 0; i < 3; ++i) QTest::keyClick(grid, Qt::Key_Right);
        QTest::keyClick(grid, Qt::Key_Down);
        QTest::keyClick(grid, Qt::Key_Down);
        menu->show();
        QVERIFY(pagesheet::shoot(menu, QStringLiteral("deck-insert-picker")));
        delete menu;
        w.act(QStringLiteral("insert.worksheet"))->trigger();   // (the Blank Worksheet command, as a person uses it)
        QVERIFY(w.sheetVisit()->edit()->isOpen());
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("deck-inserted-visit")));
        pagesheet::insertWork(w.sheetVisit()->edit());
        pagesheet::leaveWithEsc(w.sheetVisit()->edit());
        QVERIFY(pagesheet::shoot(&w, QStringLiteral("deck-after-the-work")));
    }

    // The reference file: a presentation saved by the app with a worksheet inserted by the command (a number, a formula, a percent, and a bold cell) and a copied range put in by From Clipboard.
    void makeTheReferencePresentation()
    {
        const QString dir = qEnvironmentVariable("PAGESHEET_REF_DIR");
        if (dir.isEmpty()) QSKIP("PAGESHEET_REF_DIR is not set");
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        QVERIFY(w.insertWorksheet(7, 10));
        pagesheet::insertWork(w.sheetVisit()->edit());
        pagesheet::leaveWithEsc(w.sheetVisit()->edit());
        // (and a range copied in JeffCrunch, with a wide column and a tall row, put in by From Clipboard)
        const auto copied = pagesheet::wideTallRangeObject();
        QVERIFY(copied);
        QApplication::clipboard()->setMimeData(objects::withObject(new QMimeData, [copied] { return copied; }));
        w.act(QStringLiteral("insert.worksheet.clipboard"))->trigger();
        QVERIFY(w.sheetVisit()->edit()->isOpen());
        pagesheet::leaveWithEsc(w.sheetVisit()->edit());
        QApplication::clipboard()->clear();
        QVERIFY(w.saveTo(QDir(dir).filePath(QStringLiteral("inserted.pptx"))));
    }

    // ---- after the review (Dec 4)

    // Closing the window with a visit open puts the work in the presentation first and asks about it (Cancel keeps the window, the work, and one undo step): the work is not thrown away without a question.
    void closingTheWindowWithAVisitOpenAsksAboutTheWork()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        const auto old = objectOnSlide(*w.editor()->doc(), 0, item);
        const int steps = w.editor()->undoStack()->count();
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        QVERIFY(!w.editor()->isModified());   // (the work is in the grid only)
        pagesheet::BoxAnswerer answer(QMessageBox::Cancel);
        QVERIFY(!w.close());
        QCOMPARE(answer.answered(), 1);
        QVERIFY(!w.sheetVisit()->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(w.ribbon()));
        QVERIFY(w.editor()->isModified());
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);
        QVERIFY(objectOnSlide(*w.editor()->doc(), 0, item)->partBytes != old->partBytes);
    }

    // Save As with a visit open keeps the work in the file: the saved file, opened again by the program, has the new cells.
    void saveAsDuringAVisitSavesTheWork()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        const auto old = objectOnSlide(*w.editor()->doc(), 0, item);
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        const QString path = dir.filePath(QStringLiteral("saved.pptx"));
        QVERIFY(w.saveTo(path));
        QVERIFY(!w.sheetVisit()->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(w.ribbon()));
        const auto kept = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(kept->partBytes != old->partBytes);
        DeckWindow other;
        QVERIFY(other.openFile(path));
        const QVector<QString> items = objectItems(*other.editor()->doc());
        QCOMPARE(items.size(), 1);
        QCOMPARE(objectOnSlide(*other.editor()->doc(), 0, items.first())->partBytes, kept->partBytes);
    }

    // A picture of the selection, and the slides as pictures, are made after the visit ends (the work is in the slide, and the picture of the object is the new one).
    void outputsEndAVisitFirst()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        const int steps = w.editor()->undoStack()->count();
        QString where;
        w.setSavePathChooser([&](const QString &, const QString &) { return where; });
        where = dir.filePath(QStringLiteral("before.png"));
        w.saveSelectionAsPicture();
        QVERIFY(QFileInfo::exists(where));
        const QImage before(where);
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        where = dir.filePath(QStringLiteral("after.png"));
        w.saveSelectionAsPicture();
        QVERIFY(!w.sheetVisit()->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(w.ribbon()));
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);
        const QImage after(where);
        QVERIFY(!after.isNull());
        QVERIFY(after != before);   // (the picture the file got is of the new cells)
        w.editor()->select(item);
        doubleClick(w, item);
        pagesheet::moreWork(w.sheetVisit()->edit());
        deck::SlidePicturesOptions o;
        o.folder = dir.filePath(QStringLiteral("pictures"));
        QDir().mkpath(o.folder);
        QVERIFY(w.exportSlidePictures(o) > 0);
        QVERIFY(!w.sheetVisit()->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(w.ribbon()));
        QCOMPARE(w.editor()->undoStack()->count(), steps + 2);
    }

    // Starting the slide show with a visit open ends it and keeps the work.
    void startingTheShowEndsAVisitAndKeepsTheWork()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        const int steps = w.editor()->undoStack()->count();
        doubleClick(w, item);
        pagesheet::work(w.sheetVisit()->edit());
        w.startShow(0);
        QVERIFY(!w.sheetVisit()->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(w.ribbon()));
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);
        if (w.slideShow()) w.slideShow()->close();
    }

    // When the changes cannot be put on the slide (the file's caps), the visit stays open and says why; keeping editing works, and a visit that must end says it and ends without them.
    void aKeepThatTheFileCannotHoldLeavesTheVisitOpen()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        const auto old = objectOnSlide(*w.editor()->doc(), 0, item);
        const int steps = w.editor()->undoStack()->count();
        doubleClick(w, item);
        PageSheetEdit *visit = w.sheetVisit()->edit();
        QString big;
        for (int i = 0; i < 3000; ++i) big += QString::number(i * 7919) + QLatin1Char(' ');
        QVERIFY(visit->pane()->session()->type(0, 0, 3, big).ok);
        QStringList asked;
        visit->setFailureAsker([&](const QString &why, bool must) {
            asked << why + (must ? QStringLiteral("|must") : QStringLiteral("|ask"));
            return false;   // (keep editing)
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
        QVERIFY(!w.editor()->isModified());
        QCOMPARE(objectOnSlide(*w.editor()->doc(), 0, item)->partBytes, old->partBytes);
        // (the window closing: the words are said, and the visit ends without the changes)
        w.sheetVisit()->end();
        QCOMPARE(asked.size(), 2);
        QVERIFY(asked.last().endsWith(QStringLiteral("|must")));
        QVERIFY(!visit->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(w.ribbon()));   // (after Discard, the window's own)
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        QCOMPARE(objectOnSlide(*w.editor()->doc(), 0, item)->partBytes, old->partBytes);
    }

    // A worksheet with formulas shows their results in the live grid; a worksheet made from a copied range holds the words that were shown, so a formula there is text.
    void theGridShowsResultsOfFormulas()
    {
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        auto formulas = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(formulas);
        *formulas = pagesheet::withFormulas(*formulas);
        QVERIFY(deck::setPageObject(*w.editor()->doc(), *w.editor()->doc()->pages[0], item, *formulas));
        doubleClick(w, item);
        PageSheetEdit *visit = w.sheetVisit()->edit();
        QVERIFY(visit->isOpen());
        QCOMPARE(pagesheet::shown(visit->pane(), QStringLiteral("D2")), QStringLiteral("24"));
        QCOMPARE(pagesheet::shown(visit->pane(), QStringLiteral("D3")), QStringLiteral("21"));
        w.sheetVisit()->end();
    }

    // The pictures of the review fixes: a formula column showing results, the active cell at the far edge of the frame, at 100% and at 200% of the slide, and the message of a keep that failed.
    // ---- Insert > Worksheet

    // The command puts a new blank worksheet on the slide, its picture is not empty, the visit begins at once, the work is kept by the app's own save, and Undo and Redo go step by step.
    void insertWorksheetStartsAVisitAndTheWorkIsKept()
    {
        QTemporaryDir dir;
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        w.editor()->markSaved();
        const int steps = w.editor()->undoStack()->count();
        QVERIFY(w.insertWorksheet(4, 3));
        const QVector<QString> items = objectItems(*w.editor()->doc());
        QCOMPARE(items.size(), 1);
        const QString item = items.first();
        const auto first = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(first && first->isOurs);
        QVERIFY(!first->previewPng.isEmpty());
        QVERIFY(!QImage::fromData(first->previewPng).isNull());
        PageSheetEdit *visit = w.sheetVisit()->edit();
        QVERIFY(visit->isOpen());
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);   // (the insert is one step; the visit is a step of its own)
        pagesheet::insertWork(visit);
        pagesheet::leaveWithEsc(visit);
        QVERIFY(!visit->isOpen());
        QCOMPARE(w.editor()->undoStack()->count(), steps + 2);
        const auto edited = objectOnSlide(*w.editor()->doc(), 0, item);
        QVERIFY(edited && edited->previewPng != first->previewPng);
        QVERIFY(pagesheet::allKept(pagesheet::inspect(edited->partBytes)));
        const QString file = dir.filePath(QStringLiteral("inserted.pptx"));
        QVERIFY(w.saveTo(file));
        DeckWindow again;
        QVERIFY(again.openFile(file));
        const QVector<QString> reopenedItems = objectItems(*again.editor()->doc());
        QCOMPARE(reopenedItems.size(), 1);
        const auto reopened = objectOnSlide(*again.editor()->doc(), 0, reopenedItems.first());
        QVERIFY(reopened && reopened->isOurs);
        QVERIFY(pagesheet::allKept(pagesheet::inspect(reopened->partBytes)));
        QCOMPARE(reopened->previewPng, edited->previewPng);
        // Undo twice takes the work out and then the worksheet; Redo twice puts them back
        w.editor()->undoStack()->undo();
        QCOMPARE(objectOnSlide(*w.editor()->doc(), 0, item)->partBytes, first->partBytes);
        w.editor()->undoStack()->undo();
        QCOMPARE(objectItems(*w.editor()->doc()).size(), 0);
        w.editor()->undoStack()->redo();
        w.editor()->undoStack()->redo();
        QCOMPARE(objectOnSlide(*w.editor()->doc(), 0, item)->partBytes, edited->partBytes);
    }

    // The command is in the ribbon (Insert > Illustrations) and the search; a pick of the grid inserts that many columns and rows.
    void theWorksheetCommandIsReachable()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        QVERIFY(w.act(QStringLiteral("insert.worksheet")));
        QMenu *menu = jp::makeWorksheetMenu(&w, {}, [&w](int columns, int rows) { w.insertWorksheet(columns, rows); });
        auto *wa = menu->findChild<QWidgetAction *>();
        QVERIFY(wa);
        auto *grid = qobject_cast<jp::WorksheetGrid *>(wa->defaultWidget());
        QVERIFY(grid);
        QCOMPARE(grid->accessibleName(), QStringLiteral("Worksheet size"));
        QTest::keyClick(grid, Qt::Key_Right);   // (the first arrow chooses 1 by 1; the next ones grow it)
        QTest::keyClick(grid, Qt::Key_Right);
        QTest::keyClick(grid, Qt::Key_Down);
        QCOMPARE(grid->columns(), 2);
        QCOMPARE(grid->rows(), 2);
        QVERIFY(grid->accessibleName().startsWith(QLatin1String("Worksheet size: 2 column")) && grid->accessibleName().contains(QLatin1String(" by 2 row")));
        QTest::keyClick(grid, Qt::Key_Return);
        QCOMPARE(objectItems(*w.editor()->doc()).size(), 1);
        QVERIFY(w.sheetVisit()->edit()->isOpen());
        const auto object = objectOnSlide(*w.editor()->doc(), 0, objectItems(*w.editor()->doc()).first());
        QVERIFY(object);
        QCOMPARE(object->widthEmu, qint64(2 * 48) * ole::kEmuPerPoint);
        QCOMPARE(object->heightEmu, qint64(2 * 15) * ole::kEmuPerPoint);
        w.sheetVisit()->end();
        delete menu;
    }

    // A worksheet from the clipboard (what the other apps copy) is put in and visited; the app's own copy of one puts the object on the clipboard for the others.
    void aWorksheetTravelsThroughTheClipboard()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        const auto made = objects::blankSheetObject(3, 3);
        QVERIFY(made);
        QApplication::clipboard()->setMimeData(objects::withObject(new QMimeData, [made] { return made; }));
        QVERIFY(w.act(QStringLiteral("insert.worksheet.clipboard"))->isEnabled());
        w.act(QStringLiteral("insert.worksheet.clipboard"))->trigger();
        QVERIFY(w.sheetVisit()->edit()->isOpen());
        pagesheet::insertWork(w.sheetVisit()->edit());
        pagesheet::leaveWithEsc(w.sheetVisit()->edit());
        const QString item = objectItems(*w.editor()->doc()).first();
        w.editor()->select(item);
        w.editor()->copy();
        const auto copied = objects::objectOf(QApplication::clipboard()->mimeData());
        QVERIFY(copied && copied->kind() == ole::Kind::Sheet);
        QVERIFY(pagesheet::allKept(pagesheet::inspect(copied->partBytes)));
        QApplication::clipboard()->clear();
    }

    // The object caps of a file refuse one more worksheet in words and change nothing.
    void aWorksheetOverTheFileCapsIsRefusedInWords()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        ole::Limits tight = ole::limits();
        tight.objects = 1;
        ole::setLimits(tight);
        const auto restore = qScopeGuard([] { ole::resetLimits(); });
        QVERIFY(w.insertWorksheet(2, 2));
        w.sheetVisit()->end();
        QVERIFY(!w.insertWorksheet(2, 2));
        QCOMPARE(objectItems(*w.editor()->doc()).size(), 1);
        QVERIFY(w.statusBar()->currentMessage().contains(QLatin1String("as many objects")));
        QVERIFY(!w.insertWorksheet(objects::kMostBlankColumns + 1, 2));
    }

    // The same refusal when what a file may hold in all is the reason, not the count of objects.
    void aWorksheetOverTheFileBytesIsRefusedInWords()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        const auto sheet = objects::blankSheetObject(2, 2);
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
        QCOMPARE(objectItems(*w.editor()->doc()).size(), 1);
        QVERIFY(w.statusBar()->currentMessage().contains(QLatin1String("as much object data")));
    }

    // A read-only presentation takes no worksheet from the picker or From Clipboard, and says so in the words every refused change uses.
    void aReadOnlyPresentationTakesNoWorksheetAndSaysSo()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        const auto made = objects::blankSheetObject(2, 2);
        QApplication::clipboard()->setMimeData(objects::withObject(new QMimeData, [made] { return made; }));
        w.setReadOnly(true);
        w.refuseReadOnlyChange();
        const QString words = w.statusBar()->currentMessage();
        QVERIFY(!words.isEmpty());
        const int steps = w.editor()->undoStack()->count();
        w.statusBar()->clearMessage();
        QVERIFY(!w.insertWorksheet(3, 3));
        QCOMPARE(w.statusBar()->currentMessage(), words);
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        QCOMPARE(objectItems(*w.editor()->doc()).size(), 0);
        w.setReadOnly(false);
        QApplication::clipboard()->clear();
    }

    // While a slide master or layout is edited nothing is put on it (a worksheet there could not be edited): the picker and From Clipboard refuse in words and add nothing.
    void noWorksheetIsPutOnAMasterOrLayout()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        const auto made = objects::blankSheetObject(2, 2);
        QApplication::clipboard()->setMimeData(objects::withObject(new QMimeData, [made] { return made; }));
        QVERIFY(!w.editor()->doc()->masters.isEmpty());
        w.editor()->setMasterView(w.editor()->doc()->masters.first()->id);
        const int steps = w.editor()->undoStack()->count();
        const int onMaster = w.editor()->doc()->masters.first()->items.size();
        QVERIFY(!w.insertWorksheet(3, 3));
        QVERIFY(w.statusBar()->currentMessage().contains(QLatin1String("master or layout")));
        w.statusBar()->clearMessage();
        w.act(QStringLiteral("insert.worksheet.clipboard"))->trigger();
        QVERIFY(w.statusBar()->currentMessage().contains(QLatin1String("master or layout")));
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        QCOMPARE(w.editor()->doc()->masters.first()->props.value(QStringLiteral("charts")).toArray().size(), 0);
        QCOMPARE(w.editor()->doc()->masters.first()->items.size(), onMaster);
        w.editor()->setMasterView(QString());
        QCOMPARE(objectItems(*w.editor()->doc()).size(), 0);
        QApplication::clipboard()->clear();
    }

    // A visit that changes one cell of an object whose entry names fewer cells than the workbook uses keeps the entry and the cells outside it, and the picture and the saved entry are those cells and no others.
    // fails when off: yes (the picture drawn from every cell in use: the violet cells show)
    void aVisitNeverChangesTheCellsAnObjectShows()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        const auto made = pagesheet::objectWithCellsOutsideItsEntry();
        QVERIFY(made);
        QApplication::clipboard()->setMimeData(objects::withObject(new QMimeData, [made] { return made; }));
        w.act(QStringLiteral("insert.worksheet.clipboard"))->trigger();
        QVERIFY(w.sheetVisit()->edit()->isOpen());
        pagesheet::typeCell(w.sheetVisit()->edit()->pane(), QStringLiteral("A1"), QStringLiteral("5"));
        pagesheet::leaveWithEsc(w.sheetVisit()->edit());
        const QVector<QString> items = objectItems(*w.editor()->doc());
        QCOMPARE(items.size(), 1);
        const auto object = objectOnSlide(*w.editor()->doc(), 0, items.first());
        QVERIFY(object);
        pagesheet::checkTheEntryHidesTheRest(object->partBytes, object->previewPng, object->widthEmu, object->heightEmu);
        QApplication::clipboard()->clear();
    }


    // A range copied in JeffCrunch (a wide column and a tall row) is put in by From Clipboard with a frame as large as its cells are drawn, not larger: they fill it at natural size and a pixel less does not hold them.
    // fails when off: yes (the frame measured in 48 by 15 points to a cell: 1.5 times too large each way)
    void aCopiedRangeHasAFrameExactlyItsSize()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        const auto made = pagesheet::wideTallRangeObject();
        QVERIFY(made);
        QApplication::clipboard()->setMimeData(objects::withObject(new QMimeData, [made] { return made; }));
        w.act(QStringLiteral("insert.worksheet.clipboard"))->trigger();
        const QVector<QString> items = objectItems(*w.editor()->doc());
        QCOMPARE(items.size(), 1);
        const auto object = objectOnSlide(*w.editor()->doc(), 0, items.first());
        QVERIFY(object);
        QVERIFY(pagesheet::frameIsExactly(object->partBytes, object->widthEmu, object->heightEmu, 3, 4));
        QCOMPARE(object->widthEmu, qint64(pagesheet::wideTallFrameEmu().width()));
        QCOMPARE(object->heightEmu, qint64(pagesheet::wideTallFrameEmu().height()));
        w.sheetVisit()->end();
        QApplication::clipboard()->clear();
    }

    // Blank Worksheet puts in 7 columns by 10 rows, a frame as large as those cells are drawn (48 by 15 points each: 64 by 20 dots at 96 to the inch) (never scaled up to the slide).
    void aBlankWorksheetHasItsSizeAndNotTheSlides()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        w.act(QStringLiteral("insert.worksheet"))->trigger();
        const QVector<QString> items = objectItems(*w.editor()->doc());
        QCOMPARE(items.size(), 1);
        const auto object = objectOnSlide(*w.editor()->doc(), 0, items.first());
        QVERIFY(object);
        QCOMPARE(object->widthEmu, qint64(objects::kBlankWorksheetColumns * 48) * ole::kEmuPerPoint);
        QCOMPARE(object->heightEmu, qint64(objects::kBlankWorksheetRows * 15) * ole::kEmuPerPoint);
        QCOMPARE(objects::kBlankWorksheetColumns, 7);
        QCOMPARE(objects::kBlankWorksheetRows, 10);
        QCOMPARE(w.editor()->doc()->pages[0]->items.back()->rect.size(), QSizeF(7 * 48, 10 * 15));
        w.sheetVisit()->end();
    }

    void screenshotsAfterTheReview()
    {
        if (pagesheet::shotDir().isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        QTemporaryDir dir;
        DeckWindow w;
        const QString item = windowWithSheet(w, dir);
        auto formulas = objectOnSlide(*w.editor()->doc(), 0, item);
        *formulas = pagesheet::withFormulas(*formulas);
        QVERIFY(deck::setPageObject(*w.editor()->doc(), *w.editor()->doc()->pages[0], item, *formulas));
        const double base = w.canvas()->zoom();
        for (const double factor : {1.0, 2.0}) {
            w.canvas()->setZoom(base * factor);
            w.editor()->select(item);
            QVERIFY(w.activateObject(item));
            PageSheetEdit *visit = w.sheetVisit()->edit();
            pagesheet::selectCell(visit->pane(), QStringLiteral("D3"));
            QVERIFY(pagesheet::shoot(&w, QStringLiteral("deck-after-%1").arg(int(factor * 100))));
            if (factor == 1.0) {
                QString big;
                for (int i = 0; i < 3000; ++i) big += QString::number(i * 7919) + QLatin1Char(' ');
                QVERIFY(visit->pane()->session()->type(0, 0, 3, big).ok);
                ole::Limits tight = ole::limits();
                tight.objectBytes = formulas->partBytes.size();
                ole::setLimits(tight);
                pagesheet::shootNextBox(QStringLiteral("deck-keep-failed"), QStringLiteral("Keep Editing"));
                visit->end();
                QVERIFY(visit->isOpen());
                visit->setFailureAsker([](const QString &, bool) { return true; });   // (the end that follows is without the changes)
                w.sheetVisit()->end();
                ole::resetLimits();
            }
            w.sheetVisit()->end();
        }
    }

    void screenshotsOfTheInsertMenuAndTheList()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        QTemporaryDir files;
        const QString book = savedFile(files, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"Name", "Total", "North", "12", "South", "30"}, 2)));
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.editor()->setDocument(sample());
        QVERIFY(w.insertObjectFrom(objects::Source::Range, book, QString()));
        QMenu menu;
        for (const char *id : {"insert.object.range", "insert.object.chart", "insert.object.page"}) menu.addAction(w.act(QString::fromLatin1(id)));
        menu.show();
        QVERIFY(menu.grab().save(dir + QStringLiteral("/deck-insert-object-menu.png")));
        QVERIFY(w.grab().save(dir + QStringLiteral("/deck-window-with-object.png")));
    }
};

JP_TEST_CLASS(DeckObjectTests)
#include "tst_deck_objects.moc"
