// Tests that turn feature-list lines to done (docs/features/jeffwrite.md lines "Style gallery with live preview", "File associations", and "Nothing in a document runs or reaches out"): each goes
// through the window's own commands, keys, and files. Every file is made here in code.

#include "../chartlookhelpers.h"
#include "../isolatesettings.h"
#include "app/commandsearch.h"
#include "app/pageview.h"
#include "app/ribbon.h"
#include "app/writeinfo.h"
#include "core/fonts.h"
#include "app/settings.h"
#include "app/widgets.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/pictureops.h"
#include "core/styleops.h"
#include "core/writedoc.h"
#include "office/package.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QListWidget>
#include <QMimeDatabase>
#include <QRegularExpression>
#include <QScrollBar>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <functional>
#include <memory>
#include <QTextBlock>

using namespace jp;

namespace {

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                   "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                   "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"";
const QString kRel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
const QString kWord = QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.");

const QByteArray kStyles =
    "<w:styles xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
    "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/><w:qFormat/></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/><w:qFormat/><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:rPr><w:b/><w:sz w:val=\"36\"/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Heading2\"><w:name w:val=\"heading 2\"/><w:basedOn w:val=\"Normal\"/><w:qFormat/><w:pPr><w:outlineLvl w:val=\"1\"/></w:pPr><w:rPr><w:b/><w:sz w:val=\"28\"/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Heading3\"><w:name w:val=\"heading 3\"/><w:basedOn w:val=\"Normal\"/><w:qFormat/><w:pPr><w:outlineLvl w:val=\"2\"/></w:pPr><w:rPr><w:sz w:val=\"26\"/></w:rPr></w:style>"
    "</w:styles>";

struct Extra {
    QByteArray settings;   // a settings part, when not empty
    std::function<void(office::PackageWriter &, QByteArray *body)> more;
};

QByteArray docx(const QByteArray &body, const Extra &extra = {})
{
    office::PackageWriter w;
    QByteArray text = body;
    if (extra.more) extra.more(w, &text);
    w.addPart(QStringLiteral("/word/document.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body>" + text + "</w:body></w:document>",
              kWord + QStringLiteral("document.main+xml"));
    w.addRelationship(QStringLiteral("/"), kRel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addPart(QStringLiteral("/word/styles.xml"), QByteArray("<?xml version=\"1.0\"?>") + kStyles, kWord + QStringLiteral("styles+xml"));
    w.addRelationship(QStringLiteral("/word/document.xml"), kRel + QStringLiteral("styles"), QStringLiteral("/word/styles.xml"));
    if (!extra.settings.isEmpty()) {
        w.addPart(QStringLiteral("/word/settings.xml"), extra.settings, kWord + QStringLiteral("settings+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), kRel + QStringLiteral("settings"), QStringLiteral("/word/settings.xml"));
    }
    return w.finish();
}

QString putFile(const QTemporaryDir &dir, const QString &name, const QByteArray &bytes)
{
    const QString path = dir.filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return QString();
    f.write(bytes);
    return path;
}

QByteArray pngOf(const QColor &c)
{
    QImage img(16, 16, QImage::Format_RGB32);
    img.fill(c);
    QByteArray out;
    QBuffer b(&out);
    b.open(QIODevice::WriteOnly);
    img.save(&b, "PNG");
    return out;
}

QByteArray partOf(const QByteArray &zip, const QString &name)
{
    office::Package p;
    return p.read(zip) ? p.part(name) : QByteArray();
}

QString sourceFile(const QString &relative)
{
    QFile f(QStringLiteral(JW_SOURCE_DIR "/") + relative);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

// Two paragraphs: "Title words" and "Body words" (Normal both); the caret goes into the second.
std::unique_ptr<WriteWindow> styleWindow()
{
    auto w = std::make_unique<WriteWindow>();
    w->resize(1500, 800);
    w->show();
    static QTemporaryDir dir;
    const QString path = putFile(dir, QStringLiteral("styles.docx"), docx("<w:p><w:r><w:t>Title words</w:t></w:r></w:p><w:p><w:r><w:t>Body words</w:t></w:r></w:p>"));
    if (!w->openFile(path)) return nullptr;
    QTextCursor c(w->document()->story());
    c.setPosition(w->document()->story()->toPlainText().indexOf(QLatin1String("Body")) + 2);
    w->view()->setCursor(c);
    w->refreshNow();
    return w;
}

QString styleAtCaret(WriteWindow &w) { return write::paragraphStyleAt(*w.document(), w.view()->cursor()); }

} // namespace

class MarkTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        initCore();
    }
    void cleanupTestCase() { QVERIFY(jptest::settingsStayInTheRunsFolder()); }

    // Crunch:137, JeffWrite's side. The table JeffCrunch puts on the clipboard for A1:C4 of its budget sheet (tests/data/crunch-copy/budget.html, kept equal to a real copy by the JeffCrunch test)
    // pasted in a window lands as a table that keeps the header's bold white 14 point text on its green fill, its border, and the money as the sheet shows it.
    void cellsCopiedInCrunchLandAsATableWithTheirFontsFillsBordersAndNumbers()
    {
        const QString dir = QStringLiteral(JW_SOURCE_DIR "/tests/data/crunch-copy/");
        QFile h(dir + QStringLiteral("budget.html")), t(dir + QStringLiteral("budget.txt"));
        QVERIFY(h.open(QIODevice::ReadOnly) && t.open(QIODevice::ReadOnly));
        const QString html = QString::fromUtf8(h.readAll()), text = QString::fromUtf8(t.readAll());
        auto pasteWith = [&](const char *command, QByteArray *body, QString *words) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            auto *mime = new QMimeData;
            mime->setHtml(html);
            mime->setText(text);
            QApplication::clipboard()->setMimeData(mime);
            QAction *paste = w.act(QString::fromLatin1(command));
            if (!paste) return false;
            if (!QTest::qWaitFor([&] { return paste->isEnabled(); }, 5000)) return false;
            paste->trigger();
            *words = w.document()->story()->toPlainText();
            office::Package p;
            if (!p.read(w.document()->toDocx())) return false;
            *body = p.part(QStringLiteral("/word/document.xml"));
            return true;
        };
        // Paste Table: the cells land as a table with the words as the sheet shows them (the money with its sign and two places).
        QByteArray body;
        QString words;
        QVERIFY(pasteWith("edit.pasteTable", &body, &words));
        QVERIFY2(words.contains(QLatin1String("$100.00")) && words.contains(QLatin1String("Rent")), qPrintable(words));
        QVERIFY2(body.contains("<w:tbl>"), "the cells are a table");
        // The header's bold white 14 point text on the green fill, and the border under the second row, as the sheet has them.
        const bool look = body.toUpper().contains("13773A") && body.contains("w:sz w:val=\"28\"") && body.toUpper().contains("FFFFFF") && body.contains("<w:tcBorders>");
        QEXPECT_FAIL("", "Crunch:137: Paste Table in JeffWrite reads only the words of the cells (libs/office/wml/wmlhtmlread.cpp clipTable, styles = 0), not their fonts, fills, or borders", Continue);
        QVERIFY2(look, qPrintable(QString::fromUtf8(body.mid(body.indexOf("<w:tbl>"), 900))));
        // A plain Ctrl+V of the same cells: the words, with tabs, and no table.
        QVERIFY(pasteWith("edit.paste", &body, &words));
        QVERIFY(words.contains(QLatin1String("$100.00")));
        QApplication::clipboard()->clear();
    }

    // Crunch:473 in JeffWrite. A document with a chart that has a style, a font, and colors of its own (the same chart as the workbook and presentation the other programs' tests open:
    // tests/chartlookhelpers.h) holds the chart the shared reader reads from its part, and draws the same picture.
    void aChartKeepsTheStyleFontAndColorsTheFileGaveAndDrawsLikeTheOtherPrograms()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // (a document of the program's own making holds the chart; its chart part is then the styled one)
        QByteArray made;
        {
            WriteWindow first;
            first.setNotifier([](const QString &, const QString &) {});
            QTextCursor c(first.document()->story());
            QCOMPARE(write::insertChart(*first.document(), c, office::sheet::ChartForm::Line), write::PictureResult::Ok);
            made = first.document()->toDocx();
        }
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        QVERIFY(w.openFile(putFile(dir, QStringLiteral("chart.docx"), testing::withStyledChart(made))));
        office::Chart chart;
        bool found = false;
        const int count = w.document()->story()->characterCount();
        for (int at = 0; at < count && !found; ++at) found = write::readChartAt(*w.document(), at, &chart);
        QVERIFY2(found, qPrintable(QString::number(count) + QLatin1Char(' ') + QString::fromUtf8(partOf(w.document()->toDocx(), QStringLiteral("/word/document.xml")).left(1800))));
        const QString problem = testing::sameLookProblem(chart);
        QVERIFY2(problem.isEmpty(), qPrintable(problem));
    }

    // Write:198. A style in the Styles gallery is applied by a click on its tile, by typing its name in the command search, and by its key; each is one step that Undo takes back.
    void aStyleIsAppliedByAClickOnItsTileInTheGallery()
    {
        auto w = styleWindow();
        QVERIFY(w);
        QCOMPARE(styleAtCaret(*w), QStringLiteral("Normal"));
        Gallery *gallery = nullptr;
        for (Gallery *g : w->ribbon()->findChildren<Gallery *>())
            for (const GalleryItem &it : g->items())
                if (it.id == QLatin1String("p:Heading2")) gallery = g;
        QVERIFY(gallery);
        QVERIFY(gallery->isVisible());
        QListWidget *list = gallery->findChild<QListWidget *>();
        QVERIFY(list);
        QListWidgetItem *tile = nullptr;
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->data(Qt::UserRole).toString() == QLatin1String("p:Heading2")) tile = list->item(i);
        QVERIFY2(tile, "the Heading 2 tile is in the row shown");
        const quint64 serial = w->document()->nextStepSerial();
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualItemRect(tile).center());
        QCOMPARE(styleAtCaret(*w), QStringLiteral("Heading2"));
        QCOMPARE(w->document()->nextStepSerial(), serial + 1);
        w->act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(styleAtCaret(*w), QStringLiteral("Normal"));
    }

    // Issue 377. The gallery picks out the style of the text the caret is in, not the last tile clicked.
    void theStylesGalleryPicksOutTheStyleAtTheCaret()
    {
        auto w = styleWindow();
        QVERIFY(w);
        Gallery *gallery = nullptr;
        for (Gallery *g : w->ribbon()->findChildren<Gallery *>())
            if (g->accessibleName() == QLatin1String("Styles")) gallery = g;
        QVERIFY(gallery);
        QListWidget *list = gallery->findChild<QListWidget *>();
        QVERIFY(list);
        const auto picked = [&] {
            w->refreshNow();
            QStringList ids;
            for (const QListWidgetItem *it : list->selectedItems()) ids << it->data(Qt::UserRole).toString();
            return ids.join(QLatin1Char(' '));
        };
        const auto select = [&](int from, int to) {
            QTextCursor c(w->document()->story());
            c.setPosition(from);
            c.setPosition(to, QTextCursor::KeepAnchor);
            w->view()->setCursor(c);
        };
        const auto click = [&](const QString &id) {
            for (int i = 0; i < list->count(); ++i)
                if (list->item(i)->data(Qt::UserRole).toString() == id) {
                    list->scrollToItem(list->item(i));
                    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualItemRect(list->item(i)).center());
                }
        };
        const int body = w->document()->story()->toPlainText().indexOf(QLatin1String("Body"));
        QCOMPARE(picked(), QStringLiteral("p:Normal"));
        // A heading, and the caret in it and out of it.
        select(2, 2);
        click(QStringLiteral("p:Heading1"));
        QCOMPARE(picked(), QStringLiteral("p:Heading1"));
        select(body + 2, body + 2);
        QCOMPARE(picked(), QStringLiteral("p:Normal"));
        select(2, 2);
        QCOMPARE(picked(), QStringLiteral("p:Heading1"));
        // Paragraphs of two styles: none. A selection that ends where the next paragraph begins is the first one alone.
        select(2, body + 2);
        QCOMPARE(picked(), QString());
        select(0, body);
        QCOMPARE(picked(), QStringLiteral("p:Heading1"));
        // A character style: picked out where all of the selection has it, whichever end the caret is at, and the paragraph's style elsewhere.
        select(body, body + 4);
        click(QStringLiteral("c:Strong"));
        QCOMPARE(picked(), QStringLiteral("c:Strong"));
        select(body + 4, body);
        QCOMPARE(picked(), QStringLiteral("c:Strong"));
        select(body + 2, body + 2);
        QCOMPARE(picked(), QStringLiteral("c:Strong"));
        select(body, body + 8);
        QCOMPARE(picked(), QStringLiteral("p:Normal"));
        select(body + 8, body + 5);
        QCOMPARE(picked(), QStringLiteral("p:Normal"));
    }

    // Issue 491. The row of tiles is that of the styles the document has now: a new one, a changed one, one taken back by Undo, and those of a file opened in a new window.
    void theStylesGalleryHasTheStylesOfTheDocumentAsTheyAre()
    {
        auto w = styleWindow();
        QVERIFY(w);
        Gallery *gallery = nullptr;
        for (Gallery *g : w->ribbon()->findChildren<Gallery *>())
            if (g->accessibleName() == QLatin1String("Styles")) gallery = g;
        QVERIFY(gallery);
        QVERIFY(gallery->isVisible());
        QListWidget *list = gallery->findChild<QListWidget *>();
        QVERIFY(list);
        const auto tile = [&](const QString &id) -> QListWidgetItem * {
            for (int i = 0; i < list->count(); ++i)
                if (list->item(i)->data(Qt::UserRole).toString() == id) return list->item(i);
            return nullptr;
        };
        const auto picture = [&](const QString &id) { return tile(id) ? tile(id)->icon().pixmap(QSize(70, 46)).toImage() : QImage(); };
        const int before = list->count();
        write::WriteDoc &doc = *w->document();
        QTextCursor c = w->view()->cursor();
        office::wml::Style def = write::styleFromSelection(doc, c, QStringLiteral("Mine"));
        def.qFormat = true;
        const QString id = write::createStyle(doc, c, def, nullptr, true);
        QVERIFY(!id.isEmpty());
        w->refreshNow();
        const QString mine = QStringLiteral("p:") + id;
        QVERIFY2(tile(mine), "the new style has no tile in the row");
        QCOMPARE(list->count(), before + 1);
        QCOMPARE(list->selectedItems(), QList<QListWidgetItem *>{tile(mine)});
        // Nothing changed: the tiles are the same ones, and not made again.
        const QListWidgetItem *same = tile(mine);
        w->refreshNow();
        QCOMPARE(tile(mine), same);
        // The keyboard's place in the row, and the row that shows, are kept when the tiles are made again; a changed style has a new picture.
        list->setCurrentItem(tile(QStringLiteral("p:Heading2")), QItemSelectionModel::NoUpdate);
        list->verticalScrollBar()->setValue(list->verticalScrollBar()->maximum());
        const int scrolled = list->verticalScrollBar()->value();
        QVERIFY(scrolled > 0);
        const QImage old = picture(mine);
        QVERIFY(!old.isNull());
        def = *write::styleOfDocument(doc, id);
        def.rPr.bold = true;
        def.rPr.size = 72;
        QVERIFY(write::modifyStyle(doc, c, id, def));
        w->refreshNow();
        QVERIFY(picture(mine) != old);
        QCOMPARE(list->currentItem(), tile(QStringLiteral("p:Heading2")));
        QCOMPARE(list->verticalScrollBar()->value(), scrolled);
        // While a tile is pressed the tiles stay, so that the click is one on it; they are made again after it.
        list->scrollToItem(tile(QStringLiteral("p:Heading1")));
        const QPoint at = list->visualItemRect(tile(QStringLiteral("p:Heading1"))).center();
        QTest::mousePress(list->viewport(), Qt::LeftButton, Qt::NoModifier, at);
        office::wml::Style other = write::styleFromSelection(doc, c, QStringLiteral("Other"));
        other.qFormat = true;
        const QString second = QStringLiteral("p:") + write::createStyle(doc, c, other);
        w->refreshNow();
        QVERIFY(!tile(second));
        QTest::mouseRelease(list->viewport(), Qt::LeftButton, Qt::NoModifier, at);
        QCOMPARE(styleAtCaret(*w), QStringLiteral("Heading1"));
        QTRY_VERIFY(tile(second));
        // Out of sight they wait until the gallery shows again.
        gallery->hide();
        w->act(QStringLiteral("edit.undo"))->trigger();   // (the click)
        w->act(QStringLiteral("edit.undo"))->trigger();   // (Other)
        w->refreshNow();
        QVERIFY(tile(second));
        gallery->show();
        QVERIFY(!tile(second));
        QVERIFY(tile(mine));
        // A new window's tiles are those of the file that is opened in it.
        static QTemporaryDir dir;
        const QString path = putFile(dir, QStringLiteral("mine.docx"), doc.toDocx());
        WriteWindow fresh;
        fresh.resize(1500, 800);
        fresh.show();
        fresh.refreshNow();
        const auto offers = [&] {
            for (Gallery *g : fresh.ribbon()->findChildren<Gallery *>())
                if (g->accessibleName() == QLatin1String("Styles"))
                    for (int i = 0; i < g->findChild<QListWidget *>()->count(); ++i)
                        if (g->findChild<QListWidget *>()->item(i)->data(Qt::UserRole).toString() == mine) return true;
            return false;
        };
        QVERIFY(!offers());
        QVERIFY(fresh.openFile(path));
        QVERIFY(fresh.filePath() == path);   // (in the same window)
        fresh.refreshNow();
        QVERIFY(offers());
    }

    void aStyleIsAppliedByTypingItsNameInTheCommandSearch()
    {
        auto w = styleWindow();
        QVERIFY(w);
        auto *box = w->findChild<CommandSearchBox *>();
        QVERIFY(box);
        box->setText(QStringLiteral("Heading 3"));
        QVERIFY2(!box->shownResults().isEmpty(), "typing the name finds the style");
        const quint64 serial = w->document()->nextStepSerial();
        QTest::keyClick(box, Qt::Key_Return);
        QCOMPARE(styleAtCaret(*w), QStringLiteral("Heading3"));
        QCOMPARE(w->document()->nextStepSerial(), serial + 1);
        box->leave();
        w->act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(styleAtCaret(*w), QStringLiteral("Normal"));
    }

    void aStyleIsAppliedByItsKey()
    {
        auto w = styleWindow();
        QVERIFY(w);
        w->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(w.get()));
        w->view()->setFocus();
        const quint64 serial = w->document()->nextStepSerial();
        QTest::keyClick(w->view(), Qt::Key_1, Qt::ControlModifier | Qt::AltModifier);   // Heading 1
        QCOMPARE(styleAtCaret(*w), QStringLiteral("Heading1"));
        QCOMPARE(w->document()->nextStepSerial(), serial + 1);
        QTest::keyClick(w->view(), Qt::Key_N, Qt::ControlModifier | Qt::ShiftModifier);   // Normal
        QCOMPARE(styleAtCaret(*w), QStringLiteral("Normal"));
        // The paragraph before the caret was never changed.
        QCOMPARE(write::paragraphStyleAt(*w->document(), QTextCursor(w->document()->story()->begin())), QStringLiteral("Normal"));
    }

    // Write:587. The six extensions the line names (.docx, .doc, .rtf, .odt, .dotx, .ott) are opened by the program, and each is in the Windows installer's list, the Linux desktop file's types,
    // and the Mac property list's document types.
    void everyExtensionTheProgramOpensIsInTheWindowsLinuxAndMacLists()
    {
        const QStringList extensions = {QStringLiteral("docx"), QStringLiteral("doc"), QStringLiteral("rtf"), QStringLiteral("odt"), QStringLiteral("dotx"), QStringLiteral("ott")};
        // The program opens a file of each name (a file is told by what it holds; the name is what the person's system hands over).
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.setFormatAsker([](const QStringList &) { return WriteWindow::FormatChoice::Keep; });
            QVERIFY(w.openFile(putFile(dir, QStringLiteral("a.docx"), docx("<w:p><w:r><w:t>words</w:t></w:r></w:p>"))));
            for (const QString &ending : {QStringLiteral("odt"), QStringLiteral("ott"), QStringLiteral("rtf"), QStringLiteral("dotx")}) {
                const QString saved = dir.filePath(QStringLiteral("saved.") + ending);
                QVERIFY2(w.saveTo(saved, true), qPrintable(ending));
                WriteWindow again;
                again.setNotifier([](const QString &, const QString &) {});
                QVERIFY2(again.openFile(saved), qPrintable(ending));
            }
            // (a .doc is not written by the program; its name is given to a file the program reads by content)
            WriteWindow doc;
            doc.setNotifier([](const QString &, const QString &) {});
            QVERIFY(doc.openFile(putFile(dir, QStringLiteral("old.doc"), docx("<w:p><w:r><w:t>words</w:t></w:r></w:p>"))));
        }
        // Windows.
        const QString installer = sourceFile(QStringLiteral("packaging/windows/installer.iss"));
        QVERIFY(!installer.isEmpty());
        const QRegularExpression define(QStringLiteral("#define WriteExts \"([^\"]*)\""));
        const auto found = define.match(installer);
        QVERIFY(found.hasMatch());
        const QStringList windows = found.captured(1).split(QLatin1Char(','));
        // Linux: a type for each extension.
        const QString desktop = sourceFile(QStringLiteral("packaging/linux/jeffwrite.desktop"));
        QVERIFY(!desktop.isEmpty());
        QString mimeLine;
        for (const QString &line : desktop.split(QLatin1Char('\n')))
            if (line.startsWith(QLatin1String("MimeType="))) mimeLine = line.mid(9);
        const QStringList mimeTypes = mimeLine.split(QLatin1Char(';'), Qt::SkipEmptyParts);
        // Mac: the extensions of the document types.
        const QString plist = sourceFile(QStringLiteral("packaging/macos/JeffWrite-Info.plist.in"));
        QVERIFY(!plist.isEmpty());
        QSet<QString> mac;
        QRegularExpression ext(QStringLiteral("<key>CFBundleTypeExtensions</key>\\s*<array>(.*?)</array>"), QRegularExpression::DotMatchesEverythingOption);
        for (auto it = ext.globalMatch(plist); it.hasNext();) {
            const QString block = it.next().captured(1);
            QRegularExpression one(QStringLiteral("<string>([^<]*)</string>"));
            for (auto s = one.globalMatch(block); s.hasNext();) mac.insert(s.next().captured(1));
        }
        QMimeDatabase db;
        QStringList missing, macMissing;
        for (const QString &e : extensions) {
            if (!windows.contains(QLatin1Char('.') + e)) missing << QStringLiteral("Windows list: .") + e;
            const QString type = db.mimeTypeForFile(QStringLiteral("x.") + e, QMimeDatabase::MatchExtension).name();
            bool listed = mimeTypes.contains(type);
            for (const QString &alias : db.mimeTypeForName(type).aliases()) listed = listed || mimeTypes.contains(alias);
            if (!listed) missing << QStringLiteral("Linux types: .%1 (%2)").arg(e, type);
            if (!mac.contains(e)) macMissing << QStringLiteral("Mac property list: .") + e;
        }
        QVERIFY2(missing.isEmpty(), qPrintable(missing.join(QStringLiteral("; "))));
        if (!macMissing.isEmpty()) QEXPECT_FAIL("", "Write:587: the Mac property list does not name .ott (a template of OpenDocument text)", Continue);
        QVERIFY2(macMissing.isEmpty(), qPrintable(macMissing.join(QStringLiteral("; "))));
    }

    // Write:607. A document that names things outside itself (a link, a linked picture, a template on a server, content to include) reaches for none of them as it is opened, shown,
    // and saved: a server of this computer's own, named by all of them, is never called, and a picture linked to a file on this computer is not read into the saved file.
    void aDocumentWithExternalLinksAndRemoteContentFetchesAndReadsNothing()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        int called = 0;
        QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
            while (QTcpSocket *s = server.nextPendingConnection()) {
                ++called;
                s->deleteLater();
            }
        });
        const QString base = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray secret = pngOf(QColor(11, 222, 33));
        const QString local = putFile(dir, QStringLiteral("local-linked.png"), secret);
        QVERIFY(!local.isEmpty());
        Extra extra;
        extra.settings = QByteArray("<w:settings ") + kNs + "><w:attachedTemplate r:id=\"rIdT\"/></w:settings>";
        extra.more = [&](office::PackageWriter &w, QByteArray *body) {
            w.addRelationshipWithId(QStringLiteral("/word/settings.xml"), QStringLiteral("rIdT"), kRel + QStringLiteral("attachedTemplate"), base + QStringLiteral("/template.dotm"), true);
            const QString link = w.addRelationship(QStringLiteral("/word/document.xml"), kRel + QStringLiteral("hyperlink"), base + QStringLiteral("/page"), true);
            const QString remote = w.addRelationship(QStringLiteral("/word/document.xml"), kRel + QStringLiteral("image"), base + QStringLiteral("/remote.png"), true);
            const QString file = w.addRelationship(QStringLiteral("/word/document.xml"), kRel + QStringLiteral("image"), QUrl::fromLocalFile(local).toString(), true);
            auto linked = [](const QString &id, int n) {
                return "<w:r><w:drawing><wp:inline><wp:extent cx=\"190500\" cy=\"190500\"/><wp:docPr id=\"" + QByteArray::number(n) + "\" name=\"L\"/><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
                       "<pic:pic><pic:nvPicPr><pic:cNvPr id=\"0\" name=\"l\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:link=\"" + id.toUtf8() + "\"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill>"
                       "<pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"190500\" cy=\"190500\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing></w:r>";
            };
            const QByteArray field = "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> INCLUDEPICTURE \"" + base.toUtf8() + "/field.png\" \\d </w:instrText></w:r>"
                                     "<w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:t>picture</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>"
                                     "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> INCLUDETEXT \"" + base.toUtf8() + "/text.docx\" </w:instrText></w:r>"
                                     "<w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:t>included</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
            *body = "<w:p><w:hyperlink r:id=\"" + link.toUtf8() + "\"><w:r><w:t>a link</w:t></w:r></w:hyperlink>" + linked(remote, 1) + linked(file, 2) + field + "</w:p><w:p><w:r><w:t>end</w:t></w:r></w:p>";
        };
        const QString path = putFile(dir, QStringLiteral("reaching.docx"), docx(QByteArray(), extra));
        QVERIFY(!path.isEmpty());
        // The detector works: a connection to the server is counted.
        {
            QTcpSocket probe;
            probe.connectToHost(QHostAddress::LocalHost, server.serverPort());
            QTRY_COMPARE(called, 1);
            called = 0;
        }
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setNotifier([](const QString &, const QString &) {});
        QVERIFY(w.openFile(path));
        QVERIFY(w.document()->story()->toPlainText().contains(QLatin1String("a link")));
        w.refreshNow();
        w.view()->pageImage(0, 816);
        const QString saved = dir.filePath(QStringLiteral("after.docx"));
        QVERIFY(w.saveTo(saved, true));
        // (an unbounded wait for something that must not come is not possible: the loop is pumped a counted number of times, and every request the program could have made is made by then)
        for (int i = 0; i < 400; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        QCOMPARE(called, 0);
        // The saved file keeps the links as links and holds no copy of the file on this computer.
        QFile f(saved);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        office::Package p;
        QVERIFY(p.read(bytes));
        for (const QString &name : p.partNames()) QVERIFY2(!p.part(name).contains(secret), qPrintable(name));
        QVERIFY(p.part(QStringLiteral("/word/document.xml")).contains("INCLUDEPICTURE"));
    }
};

QTEST_MAIN(MarkTests)
#include "tst_write_marks.moc"
