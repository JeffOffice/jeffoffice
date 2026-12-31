// The checks every app's window must pass, for JeffWrite (see appchecks.h): its first five minutes, its standard commands, and every command it has.
#include "app/objects.h"
#include <QMimeData>
#include "appchecks.h"
#include "../ownequationfolder.h"
#include "withdialog.h"
#include <QPushButton>
#include <QScopeGuard>
#include <QTreeWidget>
#include "core/pictureinsert.h"
#include "core/equationops.h"
#include "app/equationtab.h"
#include "app/theme.h"
#include "wml/wmlmathedit.h"
#include <QComboBox>
#include <QLineEdit>

#include "app/filescreen.h"
#include "app/pageview.h"
#include "app/ruler.h"
#include "app/ribbon.h"
#include "app/settings.h"
#include "app/stylespane.h"
#include "app/writeinfo.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/normaltemplate.h"
#include "office/package.h"
#include "core/fonts.h"
#include "core/pagesetup.h"
#include "core/commentops.h"
#include "core/dropcapops.h"
#include "core/pictureops.h"
#include "core/watermarkops.h"
#include "core/editops.h"
#include "core/fieldops.h"
#include "core/indexops.h"
#include "core/insertops.h"
#include "core/linkops.h"
#include "core/mergeops.h"
#include "core/tocops.h"
#include "core/pictureops.h"
#include "core/reviewops.h"
#include "core/rulerops.h"
#include "app/tabledialogs.h"
#include "app/writedialogs.h"
#include "app/controldialogs.h"
#include "app/maildialogs.h"
#include "core/contentcontrolops.h"
#include "core/citeops.h"
#include "core/styleops.h"
#include "app/widgets.h"
#include "core/tableops.h"
#include "core/writedoc.h"
#include "text/textprops.h"
#include "testrunner.h"

#include <QApplication>
#include <QBuffer>
#include <QImage>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QScrollBar>
#include <QTest>
#ifdef Q_OS_UNIX
#include <sys/stat.h>
#endif
#include <QCheckBox>
#include <QDockWidget>
#include <QListWidget>
#include <QLineEdit>
#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QSpinBox>
#include <QTimer>
#include <QCryptographicHash>
#include <QGuiApplication>
#include <QFileInfo>
#include <QLabel>
#include <QStatusBar>
#include <memory>

using namespace jp;
using namespace appchecks;

namespace {

WriteWindow *asWrite(AppWindow *w) { return static_cast<WriteWindow *>(w); }

// A table of three rows and three columns at the cursor, with the cursor in its first cell.
void tableAtCursor(WriteWindow *w)
{
    write::NewTable table;
    table.rows = 3;
    table.columns = 3;
    write::insertTable(*w->document(), w->view()->cursor(), table);
    w->view()->refresh();
    w->refreshNow();
}

WriteWindow *launchBlank()
{
    auto *w = new WriteWindow();
    w->resize(1000, 650);
    w->show();
    return w;
}

}

class WriteAppChecks : public QObject {
    Q_OBJECT

    Adapter m_app;

    // A window a command was run in, put back to how it was launched (the document replaced, the modes and panes put away, the review view and the read-only hold as they start). Only the screen
    // reader check uses it: in the check of every command, a window put back showed the cursor in a table for commands that were meant to do nothing there.
    void putBack(AppWindow *aw, bool fromFile)
    {
        auto *w = asWrite(aw);
        w->showNormal();
        w->resize(1000, 650);   // (a window command may have made it another size)
        w->setReadMode(false);
        w->setFocusMode(false);
        w->setSideBySide(false);
        w->setSplit(false);
        w->setDraftView(false);
        w->setWebView(false);
        w->setOutlineMode(false);
        w->hideFileScreen();
        for (QDockWidget *dock : w->findChildren<QDockWidget *>()) dock->hide();
        w->setReviewView(WriteWindow::ReviewView::AllMarkup);
        w->setReadOnly(false);
        if (fromFile) {
            QFile f(m_app.sampleFile);
            QString err;
            QStringList notes;
            w->setDocument(f.open(QIODevice::ReadOnly) ? write::WriteDoc::fromFile(f.readAll(), &err, &notes) : nullptr, m_app.sampleFile);
        } else {
            w->setDocument(write::newBlankDocument(), QString());
        }
        w->view()->setFocus();
    }

private Q_SLOTS:
    void initTestCase()
    {
        isolateSettings();
        (void)OwnGalleryFolder::redirected();   // (the saved equations of a test go to a folder of its own, never the person's)
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        initCore();
        Settings::get().setValue(QStringLiteral("proof/autocorrect"), false);   // (the typing check types lowercase words)
        m_app.name = QStringLiteral("JeffWrite");
        m_app.launch = [] { return static_cast<AppWindow *>(launchBlank()); };
        m_app.launchWith = [](const QString &path) -> AppWindow * {
            auto *w = launchBlank();
            if (!w->openFile(path)) {
                delete w;
                return nullptr;
            }
            return w;
        };
        m_app.type = [](AppWindow *w) { typeInto(asWrite(w)->view(), QStringLiteral("Some words")); };
        m_app.typedText = [](AppWindow *w) { return asWrite(w)->document() ? asWrite(w)->document()->story()->toPlainText() : QString(); };
        m_app.settle = [](AppWindow *w) {
            asWrite(w)->refreshNow();
            drain();
        };
        m_app.showPrint = [](AppWindow *w) -> QWidget * {
            w->act(QStringLiteral("file.print"))->trigger();
            return w->findChild<FileScreen *>();
        };
        m_app.reopen = [](const QString &path) -> QString {
            const QString ending = QFileInfo(path).suffix().toLower();
            if (ending != QLatin1String("docx") && ending != QLatin1String("dotx")) return {};
            QFile f(path);
            if (!f.open(QIODevice::ReadOnly)) return QStringLiteral("it can't be opened");
            QString err;
            QStringList notes;
            return write::WriteDoc::fromFile(f.readAll(), &err, &notes) ? QString() : err.isEmpty() ? QStringLiteral("it is not read") : err;
        };
        m_app.listen = [](AppWindow *w, Watch *watch) {
            asWrite(w)->setNotifier([watch](const QString &title, const QString &text) { watch->told << title + QLatin1String(": ") + text; });
            // (Save As and the exports ask the save dialog, which the watch stands in for)
        };
        m_app.docState = [](AppWindow *aw) {
            auto *w = asWrite(aw);
            QString s;
            if (w->document()) {
                s += zipDigest(w->document()->toDocx());
                s += QLatin1Char('|') + w->document()->story()->toPlainText();
                s += QLatin1Char('|') + QString::number(w->document()->canUndo()) + QString::number(w->document()->canRedo());
                s += QStringLiteral("|codes%1,%2").arg(w->document()->allFieldCodesShown()).arg(w->document()->shownFieldCodes().size());   // (Show Field Codes changes what the window shows, not the document)
            }
            const QTextCursor c = w->view()->cursor();
            s += QStringLiteral("|crop%1").arg(w->view()->cropMode());   // (Crop shows handles: what the window shows, not the document)
            s += QStringLiteral("|%1,%2|%3|%4|%5|%6|%7|%8|%9|%10").arg(c.position()).arg(c.anchor()).arg(w->view()->zoom()).arg(w->isModified()).arg(w->filePath()).arg(int(w->view()->zoomMode())).arg(w->view()->showMarks()).arg(w->view()->spellingEnabled()).arg(w->view()->pagesAcross()).arg(w->view()->grammarEnabled());
            return s;
        };
        // The sample: a few paragraphs, saved by the program itself.
        {
            std::unique_ptr<WriteWindow> w(launchBlank());
            typeInto(w->view(), QStringLiteral("A sample letter.\nIts second line has more words in it."));
            w->act(QStringLiteral("edit.selectAll"))->trigger();
            w->act(QStringLiteral("fmt.alignCenter"))->trigger();
            w->act(QStringLiteral("para.indentInc"))->trigger();
            w->view()->setZoom(1.0);
            w->setSavePathChooser([](const QString &, const QString &) { return tempFile(QStringLiteral("sample.docx")); });
            QVERIFY(w->saveAs());
        }
        m_app.sampleFile = tempFile(QStringLiteral("sample.docx"));
        QVERIFY(QFileInfo::exists(m_app.sampleFile));
        // Commands that end the program or leave it for another one.
        m_app.skipped = {};
        m_app.prepare = [this](AppWindow *w, const QString &id, bool fromFile) {
            // A zoom command has something to do when the window is not at that zoom.
            if (id == QLatin1String("zoom.100")) asWrite(w)->view()->setZoom(1.5);
            // Save has something to save once something was changed.
            if (id == QLatin1String("file.save") && fromFile) m_app.type(w);
            if (id == QLatin1String("edit.paste") || id == QLatin1String("edit.pasteText") || id == QLatin1String("edit.pasteSpecial")) QGuiApplication::clipboard()->setText(QStringLiteral("Pasted words"));
            if (id == QLatin1String("edit.pasteMerge")) {
                auto *mime = new QMimeData;
                mime->setText(QStringLiteral("Pasted words"));
                mime->setHtml(QStringLiteral("<p><b>Pasted</b> words</p>"));
                QGuiApplication::clipboard()->setMimeData(mime);
            }
            if (id == QLatin1String("insert.worksheet.clipboard")) {
                const auto sheet = objects::blankSheetObject(2, 2);
                QGuiApplication::clipboard()->setMimeData(objects::withObject(new QMimeData, [sheet] { return sheet; }));
            }
            if (id == QLatin1String("edit.pasteObject")) {
                objects::Grid grid;
                objects::CellValue v;
                v.text = QStringLiteral("a");
                grid.push_back({v});
                QGuiApplication::clipboard()->setMimeData(objects::withObject(new QMimeData, [grid] { return objects::rangeObject(grid); }));
            }
            if (id.startsWith(QLatin1String("edit.pasteList"))) QGuiApplication::clipboard()->setText(QStringLiteral("Pasted words"));
            if (id.startsWith(QLatin1String("edit.pasteTable")) || id == QLatin1String("edit.pasteTable")) {
                auto *mime = new QMimeData;
                mime->setText(QStringLiteral("a\tb\nc\td\n"));
                mime->setHtml(QStringLiteral("<table><tr><td>a</td><td>b</td></tr><tr><td>c</td><td>d</td></tr></table>"));
                QGuiApplication::clipboard()->setMimeData(mime);
                // The choices for a table in a table need the caret in one.
                if (id != QLatin1String("edit.pasteTable") && asWrite(w)->document()) {
                    QTextCursor at = asWrite(w)->view()->cursor();
                    jp::write::NewTable made;
                    if (jp::write::insertTable(*asWrite(w)->document(), at, made)) asWrite(w)->view()->setCursor(at);
                }
            }
            if (id == QLatin1String("edit.pastePicture")) {
                QImage image(40, 30, QImage::Format_ARGB32);
                image.fill(QColor(160, 10, 60));
                QGuiApplication::clipboard()->setImage(image);
            }
            // Insert Picture asks for a file, and From Clipboard needs a picture there.
            if (id == QLatin1String("insert.picture")) asWrite(w)->setPictureChooser([] { return pngFile(40, 30); });
            if (id == QLatin1String("insert.pictureClipboard")) {
                QImage image(40, 30, QImage::Format_ARGB32);
                image.fill(QColor(10, 160, 60));
                QGuiApplication::clipboard()->setImage(image);
            }
            // A format is for the words a person has selected.
            if (fromFile && (id.startsWith(QLatin1String("fmt.")) || id.startsWith(QLatin1String("para.")) || id.startsWith(QLatin1String("ls.")) || id.startsWith(QLatin1String("style."))))
                w->act(QStringLiteral("edit.selectAll"))->trigger();
        };
        // The places a person is in when a command is there to use: words selected, something to undo or to redo, a paragraph with an indent, and a header being edited.
        auto typed = [](AppWindow *w, bool fromFile) {
            if (!fromFile) typeInto(asWrite(w)->view(), QStringLiteral("Some words\nand a second line"));
        };
        m_app.contexts = {
            {QStringLiteral("words selected"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 w->act(QStringLiteral("edit.selectAll"))->trigger();
             }, false},
            {QStringLiteral("something to undo"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 typeInto(asWrite(w)->view(), QStringLiteral("more"));
             }, false},
            {QStringLiteral("something undone"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 typeInto(asWrite(w)->view(), QStringLiteral("more"));
                 asWrite(w)->refreshNow();
                 w->act(QStringLiteral("edit.undo"))->trigger();
             }, false},
            {QStringLiteral("a paragraph with an indent"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 w->act(QStringLiteral("edit.selectAll"))->trigger();
                 w->act(QStringLiteral("para.indentInc"))->trigger();
             }, false},
            {QStringLiteral("a centered paragraph"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 w->act(QStringLiteral("edit.selectAll"))->trigger();
                 w->act(QStringLiteral("fmt.alignCenter"))->trigger();
             }, false},
            {QStringLiteral("the header of a second section"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 w->act(QStringLiteral("layout.sectionBreak"))->trigger();
                 typeInto(asWrite(w)->view(), QStringLiteral("In the second section"));
                 asWrite(w)->view()->paginateAll();
                 asWrite(w)->view()->goToPage(asWrite(w)->view()->pageCount() - 1);
                 asWrite(w)->refreshNow();
                 w->act(QStringLiteral("insert.header"))->trigger();
             }, false},
            {QStringLiteral("the footer of a second section"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 w->act(QStringLiteral("layout.sectionBreak"))->trigger();
                 typeInto(asWrite(w)->view(), QStringLiteral("In the second section"));
                 asWrite(w)->view()->paginateAll();
                 asWrite(w)->view()->goToPage(asWrite(w)->view()->pageCount() - 1);
                 asWrite(w)->refreshNow();
                 w->act(QStringLiteral("insert.footer"))->trigger();
             }, false},
            {QStringLiteral("the header of a first section that another follows"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 w->act(QStringLiteral("layout.sectionBreak"))->trigger();
                 typeInto(asWrite(w)->view(), QStringLiteral("In the second section"));
                 asWrite(w)->view()->paginateAll();
                 asWrite(w)->view()->cursor().setPosition(0);
                 asWrite(w)->view()->goToPage(0);
                 asWrite(w)->refreshNow();
                 w->act(QStringLiteral("insert.header"))->trigger();
             }, false},
            {QStringLiteral("a header being edited"), [](AppWindow *w, bool) { w->act(QStringLiteral("insert.header"))->trigger(); }, false},
            {QStringLiteral("the Styles pane open"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 w->act(QStringLiteral("style.pane"))->trigger();
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("Copy Formatting on"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 w->act(QStringLiteral("edit.selectAll"))->trigger();
                 w->act(QStringLiteral("edit.formatPainter"))->trigger();
             }, false},
            {QStringLiteral("a format copied"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 w->act(QStringLiteral("edit.selectAll"))->trigger();
                 w->act(QStringLiteral("edit.copyFormat"))->trigger();
             }, false},
            {QStringLiteral("an equation beside the caret"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 w->act(QStringLiteral("insert.equation.design.0"))->trigger();
             }, false},
            {QStringLiteral("a picture selected"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 asWrite(w)->setPictureChooser([] { return pngFile(80, 60); });
                 w->act(QStringLiteral("insert.picture"))->trigger();
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("three floating pictures, the middle one selected"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 asWrite(w)->setPictureChooser([] { return pngFile(80, 60); });
                 for (int i = 0; i < 3; ++i) {
                     // (After the end of the text: a picture put in over a selected picture takes its place.)
                     QTextCursor end(asWrite(w)->document()->story());
                     end.movePosition(QTextCursor::End);
                     asWrite(w)->view()->setCursor(end);
                     w->act(QStringLiteral("insert.picture"))->trigger();
                     asWrite(w)->refreshNow();
                     w->act(QStringLiteral("picture.wrap.square"))->trigger();
                     asWrite(w)->refreshNow();
                 }
                 QList<int> at;
                 const QTextDocument *story = asWrite(w)->document()->story();
                 for (int p = 0; p + 1 < story->characterCount(); ++p)
                     if (write::isPictureAt(story, p)) at << p;
                 if (at.size() == 3) asWrite(w)->view()->selectPicture(at[1]);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("comments, the caret in the first"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 // (The later one first, so that the places of the earlier stay.)
                 QTextCursor c(doc->story());
                 c.setPosition(5);
                 c.setPosition(9, QTextCursor::KeepAnchor);
                 write::addComment(*doc, c, QStringLiteral("A later remark"));
                 c.setPosition(0);
                 c.setPosition(3, QTextCursor::KeepAnchor);
                 write::addComment(*doc, c, QStringLiteral("A remark"));
                 QTextCursor inside(doc->story());
                 inside.setPosition(2);
                 asWrite(w)->view()->setCursor(inside);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("comments, the caret in the last"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor c(doc->story());
                 c.setPosition(5);
                 c.setPosition(9, QTextCursor::KeepAnchor);
                 write::addComment(*doc, c, QStringLiteral("A later remark"));
                 c.setPosition(0);
                 c.setPosition(3, QTextCursor::KeepAnchor);
                 write::addComment(*doc, c, QStringLiteral("A remark"));
                 QTextCursor inside(doc->story());
                 inside.setPosition(11);   // (in the words of the later comment: the earlier one's three marks come before it)
                 asWrite(w)->view()->setCursor(inside);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("changes tracked in the text"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 doc->setReviewer(QStringLiteral("Checker"), QStringLiteral("C"));
                 doc->setTrackChanges(true);
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 c.setPosition(3, QTextCursor::KeepAnchor);
                 write::toggleBold(*doc, c);
                 c.setPosition(5);
                 c.setPosition(7, QTextCursor::KeepAnchor);
                 write::removeSelection(*doc, c);
                 c.setPosition(doc->story()->characterCount() - 1);
                 write::insertText(*doc, c, QStringLiteral("added"));
                 doc->setTrackChanges(false);
                 QTextCursor at(doc->story());
                 at.setPosition(1);
                 asWrite(w)->view()->setCursor(at);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("the caret in a field"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 QTextCursor c(asWrite(w)->document()->story());
                 c.movePosition(QTextCursor::End);
                 write::insertField(*asWrite(w)->document(), c, QStringLiteral("= 2 + 3"));
                 asWrite(w)->view()->setCursor(c);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a footnote and an endnote, the caret before them"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor n(doc->story());
                 n.setPosition(3);
                 write::insertFootnote(*doc, n);
                 asWrite(w)->view()->leaveNote();
                 QTextCursor e(doc->story());
                 e.setPosition(6);
                 write::insertEndnote(*doc, e);
                 asWrite(w)->view()->leaveNote();
                 QTextCursor at(doc->story());
                 at.setPosition(0);
                 asWrite(w)->view()->setCursor(at);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a footnote and an endnote, the caret after them"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor n(doc->story());
                 n.setPosition(3);
                 write::insertFootnote(*doc, n);
                 asWrite(w)->view()->leaveNote();
                 QTextCursor e(doc->story());
                 e.setPosition(6);
                 write::insertEndnote(*doc, e);
                 asWrite(w)->view()->leaveNote();
                 QTextCursor at(doc->story());
                 at.setPosition(doc->story()->characterCount() - 1);
                 asWrite(w)->view()->setCursor(at);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("the caret in a table of contents"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 write::insertTableOfContents(*doc, c, write::TocOptions());
                 asWrite(w)->view()->setCursor(c);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("the caret in an index"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 write::insertIndex(*doc, c, write::IndexOptions());
                 // (An entry marked after the index was made: its update has a change to show.)
                 QTextCursor mark(doc->story());
                 mark.setPosition(1);
                 write::IndexMark im;
                 im.main = QStringLiteral("Entry");
                 write::markIndexEntry(*doc, mark, im);
                 asWrite(w)->view()->setCursor(c);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("the caret in a table of authorities"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 write::insertTableOfAuthorities(*doc, c, write::AuthoritiesOptions());
                 // (A citation marked after the table was made: its update has a change to show.)
                 QTextCursor mark(doc->story());
                 mark.setPosition(1);
                 write::AuthorityMark am;
                 am.longCitation = QStringLiteral("Smith v. Jones");
                 write::markAuthority(*doc, mark, am);
                 asWrite(w)->view()->setCursor(c);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a field with a stale result"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor c(doc->story());
                 c.movePosition(QTextCursor::End);
                 write::insertField(*doc, c, QStringLiteral("NUMWORDS"));
                 QTextCursor start(doc->story());
                 start.setPosition(0);
                 write::insertText(*doc, start, QStringLiteral("a few more words "));
                 asWrite(w)->view()->setCursor(c);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("the caret in a locked field"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 QTextCursor c(asWrite(w)->document()->story());
                 c.movePosition(QTextCursor::End);
                 write::insertField(*asWrite(w)->document(), c, QStringLiteral("= 2 + 3"));
                 write::lockFields(*asWrite(w)->document(), c, true);
                 asWrite(w)->view()->setCursor(c);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("the cursor in a table"), [](AppWindow *w, bool) { tableAtCursor(asWrite(w)); }, false},
            {QStringLiteral("the cursor in the second row of a table"), [](AppWindow *w, bool) {
                 tableAtCursor(asWrite(w));
                 for (int i = 0; i < 8 && !write::canSplitTable(*asWrite(w)->document(), asWrite(w)->view()->cursor()); ++i) write::tabThroughCells(*asWrite(w)->document(), asWrite(w)->view()->cursor(), false);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("the cursor in the second cell of a row of a table"), [](AppWindow *w, bool) {
                 // (a cell with others left in its row: Delete Cells, Shift Left can take it out)
                 tableAtCursor(asWrite(w));
                 write::tabThroughCells(*asWrite(w)->document(), asWrite(w)->view()->cursor(), false);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("the cursor in a cell of turned text"), [](AppWindow *w, bool) {
                 tableAtCursor(asWrite(w));
                 write::setCellTextDirection(*asWrite(w)->document(), asWrite(w)->view()->cursor(), flow::CellDirection::BottomToTop);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("the whole table selected"), [](AppWindow *w, bool) {
                 tableAtCursor(asWrite(w));
                 write::selectInTable(*asWrite(w)->document(), asWrite(w)->view()->cursor(), write::TableUnit::Table);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a table with a wide column"), [](AppWindow *w, bool) {
                 tableAtCursor(asWrite(w));
                 write::setColumnWidth(*asWrite(w)->document(), asWrite(w)->view()->cursor(), 300);
                 asWrite(w)->view()->refresh();
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a merge with a list of recipients"), [](AppWindow *w, bool) {
                 // (the list is put in place as Select Recipients puts it, without its file dialog)
                 write::mail::State &state = write::mail::stateOf(*asWrite(w)->document());
                 state.settings.type = write::mail::kindValue(write::mail::Kind::Letters);
                 MergeSource m;
                 m.fields = {QStringLiteral("First Name"), QStringLiteral("Last Name"), QStringLiteral("City")};
                 m.rows << QStringList{QStringLiteral("Mara"), QStringLiteral("Fenwick"), QStringLiteral("Arlington")} << QStringList{QStringLiteral("Nora"), QStringLiteral("Pell"), QStringLiteral("Dover")};
                 m.include << true << true;
                 state.data = m;
                 state.loaded = true;
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a merged cell"), [](AppWindow *w, bool) {
                 tableAtCursor(asWrite(w));
                 write::selectInTable(*asWrite(w)->document(), asWrite(w)->view()->cursor(), write::TableUnit::Row);
                 write::mergeCells(*asWrite(w)->document(), asWrite(w)->view()->cursor());
                 asWrite(w)->view()->refresh();
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("the caret in a link"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 c.setPosition(3, QTextCursor::KeepAnchor);
                 write::insertHyperlink(*doc, c, QStringLiteral("https://example.com"), QString(), QString(), QString());
                 QTextCursor inside(doc->story());
                 inside.setPosition(2);
                 asWrite(w)->view()->setCursor(inside);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a cover page"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::insertCoverPage(*asWrite(w)->document(), write::CoverDesign::Classic);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a shape selected"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 write::insertShape(*doc, c, QStringLiteral("star5"));
                 asWrite(w)->view()->selectPicture(0);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a picture selected"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QImage image(160, 160, QImage::Format_RGB32);
                 image.fill(QColor(200, 30, 30));
                 QByteArray bytes;
                 QBuffer buffer(&bytes);
                 buffer.open(QIODevice::WriteOnly);
                 image.save(&buffer, "PNG");
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 write::insertPicture(*doc, c, bytes);
                 asWrite(w)->view()->selectPicture(0);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a picture with changes selected"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QImage image(160, 160, QImage::Format_RGB32);
                 image.fill(QColor(30, 30, 200));
                 QByteArray bytes;
                 QBuffer buffer(&bytes);
                 buffer.open(QIODevice::WriteOnly);
                 image.save(&buffer, "PNG");
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 write::insertPicture(*doc, c, bytes);
                 write::setPictureCorrections(*doc, 0, 0.3, 0.2);
                 write::setPictureCrop(*doc, 0, 0.1, 0.1, 0, 0);
                 write::setShapeLine(*doc, 0, QStringLiteral("202020"), 2, QStringLiteral("solid"));
                 asWrite(w)->view()->selectPicture(0);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a chart selected"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 write::insertChart(*doc, c, write::ChartForm::Column);
                 asWrite(w)->view()->selectPicture(0);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a text box selected"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 write::insertTextBox(*doc, c, write::textBoxDesigns().first());
                 asWrite(w)->view()->selectPicture(0);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a text box that has another linked after it, selected"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 write::insertTextBox(*doc, c, write::textBoxDesigns().first());
                 c.setPosition(1);
                 write::insertTextBox(*doc, c, write::textBoxDesigns().first());
                 write::setTextBoxText(*doc, 1, {QString()});
                 write::linkTextBoxes(*doc, 0, 1);
                 asWrite(w)->view()->selectPicture(0);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a text art selected"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 write::TextArtSpec spec;
                 spec.text = QStringLiteral("Art");
                 write::insertTextArt(*doc, c, spec);
                 asWrite(w)->view()->selectPicture(0);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("two shapes selected together"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 write::insertShape(*doc, c, QStringLiteral("rect"));
                 c.setPosition(1);
                 write::insertShape(*doc, c, QStringLiteral("ellipse"));
                 asWrite(w)->view()->selectObjects({0, 1});
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a group selected"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WriteDoc *doc = asWrite(w)->document();
                 QTextCursor c(doc->story());
                 c.setPosition(0);
                 write::insertShape(*doc, c, QStringLiteral("rect"));
                 c.setPosition(1);
                 write::insertShape(*doc, c, QStringLiteral("ellipse"));
                 write::groupObjects(*doc, {0, 1}, {QRectF(100, 100, 80, 60), QRectF(200, 150, 80, 60)});
                 asWrite(w)->view()->selectPicture(0);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a watermark"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::WatermarkSetup mark;
                 mark.text = QStringLiteral("DRAFT");
                 write::insertWatermark(*asWrite(w)->document(), mark);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a drop cap"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 write::DropCapSetup cap;
                 cap.lines = 3;
                 QTextCursor c(asWrite(w)->document()->story());
                 write::setDropCap(*asWrite(w)->document(), c, cap);
                 asWrite(w)->view()->setCursor(c);
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("automatic hyphenation on"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 w->act(QStringLiteral("layout.hyphenation.auto"))->trigger();
                 asWrite(w)->refreshNow();
             }, false},
            {QStringLiteral("a page color"), [typed](AppWindow *w, bool f) {
                 typed(w, f);
                 asWrite(w)->document()->setPageColor(QColor(0xFF, 0xF4, 0xD6));
                 asWrite(w)->refreshNow();
             }, false},
        };
        // The dialogs that no command opens by itself: a person reaches them from a control, a field, or another dialog, with the document set up (see Adapter::documentDialogs).
        auto withText = [](AppWindow *w) { typeInto(asWrite(w)->view(), QStringLiteral("Some words\nand a second line")); };
        m_app.documentDialogs = {
            {QStringLiteral("Content Control Properties"), QString(), [withText](AppWindow *w) {
                 withText(w);
                 write::WriteDoc *doc = asWrite(w)->document();
                 write::insertContentControl(*doc, asWrite(w)->view()->cursor(), write::ControlKind::DropDown);
                 asWrite(w)->refreshNow();
                 const int at = asWrite(w)->view()->cursor().position();
                 for (int p : {at, at - 1, at + 1}) {
                     const write::ContentControl ctl = write::contentControlAt(*doc, p);
                     if (!ctl.valid()) continue;
                     write::contentControlDialog(w, doc, ctl);
                     break;
                 }
             }},
            {QStringLiteral("Tabs"), QStringLiteral("words selected"), [](AppWindow *w) { write::tabsDialog(w, asWrite(w)->document(), &asWrite(w)->view()->cursor(), asWrite(w)->view()); }},
            {QStringLiteral("Edit Field"), QString(), [](AppWindow *w) { write::editFieldDialog(w, QStringLiteral("= 2 + 3")); }},
            {QStringLiteral("Add Source"), QString(), [](AppWindow *w) {
                 write::Source source;
                 write::sourceDialog(w, &source, {});
             }},
            {QStringLiteral("Export Styles"), QString(), [withText](AppWindow *w) {
                 withText(w);
                 write::exportStylesDialog(w, asWrite(w)->document());
             }},
            {QStringLiteral("Import Styles"), QString(), [withText](AppWindow *w) {
                 withText(w);
                 // (the styles of a document that has one of its own to offer)
                 const auto other = write::WriteDoc::fromDocx(asWrite(w)->document()->toDocx());
                 if (!other) return;
                 office::wml::Style def;
                 def.type = QStringLiteral("paragraph");
                 def.name = QStringLiteral("Pulled words");
                 def.basedOn = QStringLiteral("Normal");
                 def.rPr.bold = true;
                 QTextCursor c(other->story());
                 write::createStyle(*other, c, def);
                 write::importStylesDialog(w, asWrite(w)->document(), *other);
             }},
            {QStringLiteral("Merge Rule"), QString(), [](AppWindow *w) {
                 QString code;
                 write::ruleDialog(w, QStringLiteral("IF"), {QStringLiteral("Name"), QStringLiteral("City")}, &code);
             }},
            {QStringLiteral("Merge Message"), QString(), [](AppWindow *w) {
                 QString column, subject, folder;
                 write::messageDialog(w, {QStringLiteral("Name"), QStringLiteral("Email")}, &column, &subject, &folder);
             }},
        };
        m_app.quiet = {
            {QStringLiteral("chart.type.stockHighLowClose"), QStringLiteral("it needs the chart's series in the order the form asks for (the sample chart has two), and says so in a message when they are not; the chart and chart-maker tests run it with series that fit")},
            {QStringLiteral("chart.type.stockOpenHighLowClose"), QStringLiteral("it needs the chart's series in the order the form asks for (the sample chart has two), and says so in a message when they are not; the chart and chart-maker tests run it with series that fit")},
            {QStringLiteral("chart.type.stockVolumeHighLowClose"), QStringLiteral("it needs the chart's series in the order the form asks for (the sample chart has two), and says so in a message when they are not; the chart and chart-maker tests run it with series that fit")},
            {QStringLiteral("chart.type.stockVolumeOpenHighLowClose"), QStringLiteral("it needs the chart's series in the order the form asks for (the sample chart has two), and says so in a message when they are not; the chart and chart-maker tests run it with series that fit")},
            {QStringLiteral("review.autoCorrectOptions"), QStringLiteral("it opens the menu of the AutoCorrect Options button, which is there only after AutoCorrect changed a word as it was typed, and there is none; theAutoCorrectOptionsButtonIsSaidWhenItAppearsAndTheCommandOpensItsMenu types one and runs it")},
            {QStringLiteral("file.shrinkOnePage"), QStringLiteral("a document of one page has no page to take off, and it says so; shrinkByOnePageTakesOffAPageInOneStep and shrinkByOnePageRefusesForTheTrueReasonAndChangesNothing try it")},
            {QStringLiteral("win.cascade"), QStringLiteral("it places the open windows, and there is one")},
            {QStringLiteral("mail.highlight"), QStringLiteral("it chooses whether merge fields are shaded on the screen, which shows only where the document has them; the mail tests check the pixels")},
            {QStringLiteral("mail.check"), QStringLiteral("it only reports on the merge (here: no errors are found); the mail tests check what it says")},
            {QStringLiteral("insert.textBox.draw"), QStringLiteral("it arms the draw tool and changes nothing before the drag; theTextBoxGalleryStartsWithDrawTextBoxAndADragOnThePageDrawsABoxAndBeginsItsWords drags it")},
            {QStringLiteral("shape.createLink"), QStringLiteral("it waits for a click on the text box that the words go on in, and changes nothing before it; createLinkAndBreakLinkWorkFromTheShapeFormatTab clicks it")},
            {QStringLiteral("shape.effects"), QStringLiteral("it is the Shape Effects button, which opens the menu and does nothing itself; the Shape Effects menu tests (theShapeEffectsMenuDrawsEachEffectAndTheFileKeepsThem) run each entry")},
            {QStringLiteral("shape.editPoints"), QStringLiteral("it shows the points of the shape's outline for pulling and changes nothing itself; editPointsFromTheWindowDragsDeletesAndInsertsPointsInOneStepEach pulls them")},
            {QStringLiteral("picture.wrap.editPoints"), QStringLiteral("it shows the points of the wrap outline for pulling and changes nothing itself; editWrapPointsOnAShapeAndATextBoxMakeAnOutlineInOneStepAndEscLeavesNoStep and the picture's test pull them")},
            {QStringLiteral("picture.wrap.setDefault"), QStringLiteral("it keeps the selected picture's layout in the program's settings and says so in the status bar; setAsDefaultLayoutMakesTheWrapOfNewPicturesTheFileAndClipboardTake checks it")},
            {QStringLiteral("picture.lockAspect"), QStringLiteral("it is the setting the next change of a picture's width or height reads, and changes nothing by itself")},
            {QStringLiteral("edit.copyFormat"), QStringLiteral("it only holds the look of the selection for Paste Format; the paste is the change")},
            {QStringLiteral("edit.pasteFormat"), QStringLiteral("it puts the look held on the selection, which here has that look already, or nothing is held yet")},
            {QStringLiteral("edit.extendSelection"), QStringLiteral("the first press turns on extend mode, which the status bar shows and which changes no text or selection until a key or a click; f8TurnsOnExtendModeWhereTheKeysAndAClickExtendTheSelectionWithoutShift and f8AgainSelectsTheWordSentenceParagraphAndDocumentAndShiftF8GoesBack run it")},
            {QStringLiteral("edit.shrinkSelection"), QStringLiteral("it goes one step back in extend mode, which is off here, so it changes nothing; f8AgainSelectsTheWordSentenceParagraphAndDocumentAndShiftF8GoesBack runs it in the mode")},
            {QStringLiteral("edit.selectObjects"), QStringLiteral("it turns on a mode where the mouse chooses objects; the cursor and the window show nothing until a drag, and selectObjectsChoosesObjectsByClickAndByRectangle checks it")},
            {QStringLiteral("edit.formatPainter"), QStringLiteral("it picks up the look of the selection and waits for the next selection; the paint is the change, and the window's tests check it")},
            {QStringLiteral("view.printLayout"), QStringLiteral("the window begins in the print layout, and choosing it again changes nothing; the outline tests choose it from Outline view")},
            {QStringLiteral("review.show.comments"), QStringLiteral("it chooses whether the balloons for comments are painted in the pages' margin, which no control shows; the window's tests check the painting")},
            {QStringLiteral("hf.showDocumentText"), QStringLiteral("it covers or shows the text of the page under a header or footer being edited, and the places here have no text there; the window's tests check the painting")},
            {QStringLiteral("arrange.alignToPage"), QStringLiteral("it is the setting the next Align command reads, and changes nothing by itself; alignToPageDecidesWhatTheAlignCommandsLineUpWith runs both ways with a shape selected")},
            {QStringLiteral("table.draw"), QStringLiteral("it picks up the pen: the pointer and the mark change, and the drawing is made by a mouse drag; drawTableAndEraserCommandsPickUpTheToolsThatDrawAndJoin drags it in a window")},
            {QStringLiteral("table.eraser"), QStringLiteral("it picks up the eraser: the pointer and the mark change, and the join is made by a mouse drag; drawTableAndEraserCommandsPickUpTheToolsThatDrawAndJoin drags it in a window")},
            {QStringLiteral("table.paintBorder"), QStringLiteral("it picks up the border painter: the pointer and the mark change, and the borders are made by a mouse drag; draggingTheBorderPainterAlongALinePutsTheBorderOnBothSides drags along a line and checks the cells' borders")},
            {QStringLiteral("view.drawingGrid"), QStringLiteral("it paints dots over the pages on the screen, which the check cannot tell from the page, and nothing in the document changes; tests/write/tst_write_draw.cpp checks that the printed and PDF pages are the same with it on and off, and drags objects with it on and off")},
            {QStringLiteral("view.snapGrid"), QStringLiteral("it turns a preference on or off for the next drag of an object by the mouse; the drag tests of tst_write_draw.cpp run with it on and off")},
            {QStringLiteral("view.alignmentGuides"), QStringLiteral("it turns a preference on or off for the next drag of an object by the mouse; the drag tests of tst_write_draw.cpp run with it on and off")},
            {QStringLiteral("table.gridlines"), QStringLiteral("it draws the edges of the cells that have no line, and the tables the checks make have lines; the window's tests check the drawing")},
            {QStringLiteral("view.rulerGuides"), QStringLiteral("it shows or hides lines the person pulled out of the rulers, and the places here have none (it says so in the status bar); hiddenGuidesDoNotSnapAndAreNotPulledOrTaken in tst_write_draw.cpp runs it with a guide")},
            {QStringLiteral("view.clearRulerGuides"), QStringLiteral("it is dimmed until a document has a ruler guide, and the places here have none; clearRulerGuidesRemovesEveryGuideEvenOneBeyondThePage in tst_write_draw.cpp runs it with guides")},
            {QStringLiteral("review.show.formatting"), QStringLiteral("it chooses whether the bars for changes of formatting are painted in the pages' margin, which no control shows; the window's tests check the painting")},
        };
        m_app.neverRun = {
            {QStringLiteral("shape.arrows.none"), QStringLiteral("it is for a line, an arrow, or a connector, which these states have none of; theArrowsMenuSetsTheHeadsOfALineAndKeepsThemInBothFormats runs each entry")},
            {QStringLiteral("shape.arrows.end"), QStringLiteral("it is for a line, an arrow, or a connector, which these states have none of; theArrowsMenuSetsTheHeadsOfALineAndKeepsThemInBothFormats runs each entry")},
            {QStringLiteral("shape.arrows.start"), QStringLiteral("it is for a line, an arrow, or a connector, which these states have none of; theArrowsMenuSetsTheHeadsOfALineAndKeepsThemInBothFormats runs each entry")},
            {QStringLiteral("shape.arrows.both"), QStringLiteral("it is for a line, an arrow, or a connector, which these states have none of; theArrowsMenuSetsTheHeadsOfALineAndKeepsThemInBothFormats runs each entry")},
            {QStringLiteral("picture.changeClipboard"), QStringLiteral("it is on only with a picture picked and a picture on the clipboard, which no place here has together; ObjectMenuTests::changePictureFromTheClipboard runs it")},
            {QStringLiteral("list.selectNumbers"), QStringLiteral("it is on only with the caret in an item of a list, which no place here has; theSelectNumbersCommandPicksTheNumbersOfTheItemTheCaretIsInWithNoMouse runs it on one")},
            {QStringLiteral("edit.clearHighlighting"), QStringLiteral("it is on only while the Find pane is closed with its bands still shown, which no place here has; findHighlightsFollowTheViewAndEndWithThePane and keptFindHighlightsEndWithAnEditOrAReopenedPane run it there")},
            {QStringLiteral("table.moveDown"), QStringLiteral("it is on only with a paragraph after the table that is not in a table, which no place here has; moveTableUpAndDownGoPastOneParagraphEach runs it on a table with paragraphs after it")},
            {QStringLiteral("view.moveSectionUp"), QStringLiteral("it is on only with the caret in a heading or under one, and no document here has a heading; commandsMoveTheSectionTheCaretIsInPastItsNeighbor and theSectionCommandsAreOffWithTheReasonWhereTheyWouldRefuse run it")},
            {QStringLiteral("view.moveSectionDown"), QStringLiteral("it is on only with the caret in a heading or under one, and no document here has a heading; commandsMoveTheSectionTheCaretIsInPastItsNeighbor and theSectionCommandsAreOffWithTheReasonWhereTheyWouldRefuse run it")},
            {QStringLiteral("fmt.stopHighlighting"), QStringLiteral("it is on only while the pointer is highlighting, which no place here is; pointerHighlightingStaysOnUntilStopHighlightingOrEscapeAndEachSelectionIsOneStep runs it there")},
            {QStringLiteral("insert.expandShortcut"), QStringLiteral("it is on only when the library holds a Text Shortcut, which no place here has; aTextShortcutBecomesItsBlockWhereTheNameWasTyped runs it on one")},
            {QStringLiteral("insert.control.properties"), QStringLiteral("it is on only with the caret in a content control, which no place here has; thePropertiesBoxEditsTheControlInOneStep runs it on one")},
            {QStringLiteral("insert.control.addItem"), QStringLiteral("it is on only with the caret in a repeating section, which no place here has; theInsertMenuMakesTheNewControlsAndAddAndRemoveNeedASection runs it from the window")},
            {QStringLiteral("insert.control.removeItem"), QStringLiteral("it is on only with the caret in a repeating section, which no place here has; theInsertMenuMakesTheNewControlsAndAddAndRemoveNeedASection runs it from the window")},
            {QStringLiteral("insert.control.clearPicture"), QStringLiteral("it is on only with the caret in a picture control that holds a picture, which no place here has; aPictureControlTakesAPictureKeepsItsSizeAndIsCleared runs the same change")},
            {QStringLiteral("design.themes.reset"), QStringLiteral("it is on only once the theme differs from the one the document was opened with, which no place here changes; theDesignTabListsThemesColorsAndFontsAndTheyApplyInOneStep runs it after a change")},
            {QStringLiteral("arrange.regroup"), QStringLiteral("it needs a group that was just taken apart, which no place here has; regroupPutsBackTheLastGroupTakenApart runs the command from the window")},
            {QStringLiteral("arrange.distribute.h"), QStringLiteral("it needs three objects selected together, which no place here has; theEffectsMenuAndDistributeWorkFromTheWindowOneStepEach runs it on three")},
            {QStringLiteral("arrange.distribute.v"), QStringLiteral("it needs three objects selected together, which no place here has; distributeSpreadsThreeObjectsToEqualGapsInOneStep runs the down direction, and its twin is run from the window on three")},
            {QStringLiteral("graphics.convert"), QStringLiteral("it is on only with an SVG picture selected, which no place here has (the picture put in is a PNG); the Graphics Format tests in tst_write_draw run it on one")},
            {QStringLiteral("graphics.change.file"), QStringLiteral("it is on only with an SVG picture selected, which no place here has (the picture put in is a PNG); the Graphics Format tests in tst_write_draw run it on one")},
            {QStringLiteral("graphics.change.icons"), QStringLiteral("it is on only with an SVG picture selected, which no place here has (the picture put in is a PNG); the Graphics Format tests in tst_write_draw run it on one")},
            {QStringLiteral("pn.remove"), QStringLiteral("it works only where a header or footer has a page number, which no place here has; the page number tests run it on one")},
            {QStringLiteral("view.resetWindowPosition"), QStringLiteral("it works on two windows set side by side, which no place here has; the View > Window test runs it on a pair")},
            {QStringLiteral("mail.updateLabels"), QStringLiteral("it is for a sheet of labels that Mailings > Labels makes, which no place here has; the mail tests run it on one")},
            {QStringLiteral("outline.promote"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.demote"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.toHeading1"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.toBody"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.moveUp"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.moveDown"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.expand"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.collapse"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.close"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.showFormatting"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("list.setValue"), QStringLiteral("it is on only with the caret in a numbered list item, which no place here has; theListBoxesSetUpListsThroughTheWindow runs it in one")},
            {QStringLiteral("outline.firstLineOnly"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.level.all"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.level.1"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.level.2"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.level.3"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.level.4"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.level.5"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.level.6"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.level.7"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.level.8"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
            {QStringLiteral("outline.level.9"), QStringLiteral("it works only in Outline view, which no place here is in; the outline tests run it there")},
        };
    }

    // ---- 1. the first five minutes
    // A new window, and one from File > New, take typing without a click first.
    void typingNeedsNoClick()
    {
        const QStringList failed = checkTypingWithoutAClick(m_app);
        QVERIFY2(failed.isEmpty(), qPrintable(failed.join(QLatin1Char('\n'))));
    }

    void firstFiveMinutes()
    {
        Watch watch;
        std::unique_ptr<WriteWindow> w(launchBlank());
        QStringList told;
        w->setNotifier([&](const QString &title, const QString &text) { told << title + QLatin1String(": ") + text; });
        // A fresh document: its name in the title, nothing to save.
        QVERIFY2(w->windowTitle().startsWith(QLatin1String("Document")), qPrintable(w->windowTitle()));
        QVERIFY(w->windowTitle().contains(QLatin1String("JeffWrite")));
        QVERIFY(!w->isModified());

        // Typing goes into the document, and shows in the title.
        typeInto(w->view(), QStringLiteral("Hello there"));
        QCOMPARE(w->document()->story()->toPlainText(), QStringLiteral("Hello there"));
        QVERIFY(w->isModified());
        QVERIFY2(w->windowTitle().contains(QLatin1Char('*')), qPrintable(w->windowTitle()));
        QVERIFY2(!saysNotYet(w->statusBar()->currentMessage()), qPrintable(w->statusBar()->currentMessage()));

        // Undo takes it back, Redo puts it again.
        QAction *undo = w->act(QStringLiteral("edit.undo")), *redo = w->act(QStringLiteral("edit.redo"));
        QVERIFY(waitFor([&] { return undo->isEnabled(); }));
        for (int i = 0; i < 40 && undo->isEnabled(); ++i) undo->trigger();
        QCOMPARE(w->document()->story()->toPlainText(), QString());
        QVERIFY(waitFor([&] { return redo->isEnabled(); }));
        for (int i = 0; i < 40 && redo->isEnabled(); ++i) redo->trigger();
        QCOMPARE(w->document()->story()->toPlainText(), QStringLiteral("Hello there"));

        // Save As in the program's own format; the window takes the file's name.
        const QString path = tempFile(QStringLiteral("five.docx"));
        QFile::remove(path);
        w->setSavePathChooser([&](const QString &, const QString &) { return path; });
        w->act(QStringLiteral("file.saveAs"))->trigger();
        QVERIFY(QFileInfo::exists(path));
        QVERIFY(!w->isModified());
        QVERIFY2(w->windowTitle().startsWith(QLatin1String("five")), qPrintable(w->windowTitle()));
        QVERIFY2(!w->windowTitle().contains(QLatin1Char('*')), qPrintable(w->windowTitle()));
        QVERIFY2(told.isEmpty(), qPrintable(told.join('\n')));

        // The saved file is among the recent ones, on the File screen's Open page.
        QVERIFY(Settings::get().recentFiles().contains(path));
        w->showFileScreen(QStringLiteral("open"));
        QVERIFY(listsRecentFile(w->findChild<FileScreen *>(), path));
        w->hideFileScreen();

        // Closed (nothing changed since the save: no question), and opened again: the same text.
        const CloseResult closed = closeWindow(w.get(), watch);
        QVERIFY(closed.closed);
        QCOMPARE(closed.asked, 0);
        w.reset();
        std::unique_ptr<WriteWindow> again(static_cast<WriteWindow *>(m_app.launchWith(path)));
        QVERIFY(again);
        QCOMPARE(again->document()->story()->toPlainText(), QStringLiteral("Hello there"));
        QVERIFY(!again->isModified());
        QCOMPARE(again->filePath(), path);

        // File > New: a second window, with a blank document that takes typing.
        const int windows = AppWindow::windows().size();
        again->act(QStringLiteral("file.new"))->trigger();
        drain();
        QCOMPARE(AppWindow::windows().size(), windows + 1);
        WriteWindow *second = nullptr;
        for (AppWindow *other : AppWindow::windows())
            if (other != again.get()) second = asWrite(other);
        QVERIFY(second);
        QPointer<WriteWindow> guard(second);
        QVERIFY(second->windowTitle().startsWith(QLatin1String("Document")));
        typeInto(second->view(), QStringLiteral("Second"));
        QCOMPARE(second->document()->story()->toPlainText(), QStringLiteral("Second"));
        // (a changed document asks before it goes; here it is asked, and the answer is no)
        const CloseResult asked = closeWindow(second, watch);
        QCOMPARE(asked.asked, 1);
        QVERIFY(!asked.closed);
        second->setAttribute(Qt::WA_DeleteOnClose, false);
        delete second;

        // The print layout: the File screen's Print page, with the document's page drawn (not a blank one).
        QVERIFY2(previewShowsTheDocument(m_app, again.get()), "the print preview shows no more than a blank page");
        auto *screen = again->findChild<FileScreen *>();
        QVERIFY(screen);
        QCOMPARE(screen->currentPage(), QStringLiteral("print"));
        again->hideFileScreen();

        // An unchanged document goes without a question.
        const CloseResult plain = closeWindow(again.get(), watch);
        QVERIFY(plain.closed);
        QCOMPARE(plain.asked, 0);
        QVERIFY2(watch.warnings.isEmpty(), qPrintable(watch.warnings.join('\n')));
    }

    // The way these checks see a window does not change by itself: a call that does nothing is seen to do nothing (or every command would pass).
    void aCallThatDoesNothingChangesNothing()
    {
        Watch watch;
        for (bool fromFile : {false, true}) {
            std::unique_ptr<AppWindow> w(fromFile ? m_app.launchWith(m_app.sampleFile) : m_app.launch());
            QVERIFY(w);
            m_app.settle(w.get());
            const Outcome o = observe(m_app, w.get(), nullptr, watch, [] {}, false, 3000);
            QVERIFY2(!o.changed, qPrintable(o.how + o.detail));
        }
    }

    // And an effect that arrives late (a worker, a timer) is still seen: the wait ends when the change comes, and a call that changes nothing is waited for only to the ceiling.
    void aCallWhoseEffectComesLateIsSeen()
    {
        Watch watch;
        std::unique_ptr<AppWindow> w(m_app.launch());
        QVERIFY(w);
        m_app.settle(w.get());
        for (const int late : {300, 700}) {
            QElapsedTimer clock;
            clock.start();
            const Outcome o = observe(m_app, w.get(), nullptr, watch, [late] { QTimer::singleShot(late, [] { QGuiApplication::clipboard()->setText(QStringLiteral("late")); }); }, false, 3000);
            QVERIFY2(o.changed, qPrintable(QString::number(late)));
            QVERIFY(clock.elapsed() >= late - 50);
            QGuiApplication::clipboard()->clear();
        }
    }

    // Options > Customize > Keyboard lists this app's commands with their keys.
    void keyboardPageListsTheCommands() { checkKeyboardPage(m_app); }

    // The Keyboard page also lists the keys given to styles and symbols, in their own groups, and offers to add more.
    void keyboardPageListsKeysOfStylesAndSymbols()
    {
        const QScopeGuard clear([] { Settings::get().setValue(QStringLiteral("keys/custom"), QString()); });
        Settings::get().setValue(QStringLiteral("keys/custom"), QStringLiteral(R"({"style.apply:Heading 1":["Ctrl+Alt+Shift+F9"],"symbol.insert:U+1F600":["Ctrl+Alt+Shift+F10"]})"));
        std::unique_ptr<AppWindow> w(m_app.launch());
        QVERIFY(w);
        m_app.settle(w.get());
        QAction *options = w->act(QStringLiteral("file.options"));
        QVERIFY(options);
        withDialog([&] { options->trigger(); }, QStringLiteral("optionsDialog"), [&](QDialog *dlg) {
            QWidget *page = dlg->findChild<QWidget *>(QStringLiteral("keyboardPage"));
            QVERIFY(page);
            auto *tree = page->findChild<QTreeWidget *>(QStringLiteral("keyCommands"));
            QVERIFY(tree);
            QHash<QString, QString> groupOf;
            for (int i = 0; i < tree->topLevelItemCount(); ++i)
                for (int j = 0; j < tree->topLevelItem(i)->childCount(); ++j) groupOf.insert(tree->topLevelItem(i)->child(j)->data(0, Qt::UserRole).toString(), tree->topLevelItem(i)->text(0));
            QVERIFY(groupOf.contains(QStringLiteral("style.apply:Heading 1")) && groupOf.contains(QStringLiteral("symbol.insert:U+1F600")));
            QCOMPARE(groupOf.value(QStringLiteral("style.apply:Heading 1")), w->tr("Styles"));
            QCOMPARE(groupOf.value(QStringLiteral("symbol.insert:U+1F600")), w->tr("Symbols"));
            for (const char *name : {"keyExtra0", "keyExtra1", "keyExtra2"}) QVERIFY2(page->findChild<QPushButton *>(QString::fromLatin1(name)), name);
        }, false);
    }

    // Options > Customize > Ribbon lists this app's tabs and groups, and makes a tab of one's own.
    void ribbonPageListsTheTabs() { checkRibbonPage(m_app); }

    // Options > Customize > Quick Toolbar lists this app's quick toolbar and every command, adds commands and separators, and resets.
    void quickToolbarPageCustomizes() { checkQuickToolbarPage(m_app); }

    // Options has a Security page: macros kept and never run, a row for each kind of link the app has (the others say they do not apply), and programs always refused.
    void trustCenterPage() { checkTrustCenterPage(m_app); }

    // The ribbon's right-click menu: Add to and Remove from the quick toolbar, the Customize items, Collapse, and the menu key.
    void ribbonRightClickMenu() { checkRibbonContextMenu(m_app); }

    // ---- 2. the standard commands
    void standardCommands()
    {
        const QStringList fails = checkStandardCommands(m_app);
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }

    // ---- the modes and settings the command check cannot see work (they change what the next drag or command does)
    // Draw Table and Eraser: the commands pick up the pen and the eraser (the pointer changes, the mark shows), and the mouse then draws a table, divides a cell, and joins two cells.
    void drawTableAndEraserCommandsPickUpTheToolsThatDrawAndJoin()
    {
        std::unique_ptr<WriteWindow> w(launchBlank());
        typeInto(w->view(), QStringLiteral("Intro"));
        w->refreshNow();
        auto pagePoint = [&](double x, double y) {
            const QRect r = w->view()->pageRect(0);
            return QPoint(r.left() + int(x * 96 / 72 * w->view()->zoom()), r.top() + int(y * 96 / 72 * w->view()->zoom()));
        };
        auto drag = [&](const QPoint &from, const QPoint &to) {
            QTest::mousePress(w->view()->viewport(), Qt::LeftButton, Qt::NoModifier, from);
            QTest::mouseMove(w->view()->viewport(), to);
            QTest::mouseRelease(w->view()->viewport(), Qt::LeftButton, Qt::NoModifier, to);
            w->view()->refresh();
            w->refreshNow();
        };
        auto cells = [&] {
            QSet<int> keys;
            for (QTextBlock b = w->document()->story()->begin(); b.isValid(); b = b.next())
                if (write::inTable(b)) keys.insert(write::cellKeyOf(b));
            return int(keys.size());
        };
        // No table: the pen can be picked up (it draws one), the eraser can't (nothing to join).
        QVERIFY(w->act(QStringLiteral("table.draw"))->isEnabled());
        QVERIFY(!w->act(QStringLiteral("table.eraser"))->isEnabled());
        w->act(QStringLiteral("table.draw"))->trigger();
        QVERIFY(w->act(QStringLiteral("table.draw"))->isChecked());
        QCOMPARE(w->view()->tableTool(), write::PageView::TableTool::Draw);
        QCOMPARE(w->view()->viewport()->cursor().shape(), Qt::CrossCursor);
        drag(pagePoint(100, 80), pagePoint(260, 150));
        QCOMPARE(cells(), 1);
        QVERIFY(w->act(QStringLiteral("table.eraser"))->isEnabled());
        // A line across the cell divides it (the first cell's box is found from the page).
        QRectF box;
        auto firstCell = [&] {
            box = QRectF();
            const auto page = w->document()->pager().materialize(0);
            if (page && !page->tables.isEmpty()) page->tables[0]->forCellBoxes([&](const QRectF &b, int, int, int) {
                if (!box.isValid()) box = b;
            });
            return box.isValid();
        };
        QVERIFY(firstCell());
        drag(pagePoint(box.left() + 10, box.center().y()), pagePoint(box.right() - 10, box.center().y()));
        QCOMPARE(cells(), 2);
        // The eraser: picking it up lets the pen go (the marks follow), and a drag from one cell to the next joins them.
        w->act(QStringLiteral("table.eraser"))->trigger();
        QVERIFY(w->act(QStringLiteral("table.eraser"))->isChecked() && !w->act(QStringLiteral("table.draw"))->isChecked());
        QVERIFY(firstCell());
        QVector<QRectF> boxes;
        {
            const auto page = w->document()->pager().materialize(0);
            page->tables[0]->forCellBoxes([&](const QRectF &b, int, int, int) { boxes << b; });
        }
        QCOMPARE(boxes.size(), 2);
        drag(pagePoint(boxes[0].center().x(), boxes[0].center().y()), pagePoint(boxes[1].center().x(), boxes[1].center().y()));
        // (Cells joined down keep their paragraphs; the page shows one box for the joined cell.)
        QVERIFY(firstCell());
        {
            int shown = 0;
            const auto page = w->document()->pager().materialize(0);
            page->tables[0]->forCellBoxes([&](const QRectF &, int, int, int) { ++shown; });
            QCOMPARE(shown, 1);
        }
        // Triggering the eraser again puts it down.
        w->act(QStringLiteral("table.eraser"))->trigger();
        QCOMPARE(w->view()->tableTool(), write::PageView::TableTool::None);
    }

    // Align to Page is the setting the next Align command reads: with it on, Align lines the selected shape up with the page, and off, with the margins.
    void alignToPageDecidesWhatTheAlignCommandsLineUpWith()
    {
        std::unique_ptr<WriteWindow> w(launchBlank());
        typeInto(w->view(), QStringLiteral("Intro"));
        QTextCursor c(w->document()->story());
        c.setPosition(0);
        QVERIFY(write::insertShape(*w->document(), c, QStringLiteral("rect")) == write::PictureResult::Ok);
        w->view()->selectPicture(0);
        w->refreshNow();
        QVERIFY(w->act(QStringLiteral("arrange.alignToPage"))->isEnabled() && w->act(QStringLiteral("arrange.align.left"))->isEnabled());
        w->act(QStringLiteral("arrange.alignToPage"))->trigger();
        QVERIFY(w->act(QStringLiteral("arrange.alignToPage"))->isChecked());
        w->act(QStringLiteral("arrange.align.left"))->trigger();
        write::PictureInfo info = write::pictureAt(*w->document(), w->document()->story(), 0);
        QVERIFY(info.alignedToPage);
        QCOMPARE(info.alignAcross, QStringLiteral("left"));
        w->act(QStringLiteral("arrange.alignToPage"))->trigger();
        w->act(QStringLiteral("arrange.align.right"))->trigger();
        info = write::pictureAt(*w->document(), w->document()->story(), 0);
        QCOMPARE(info.alignAcross, QStringLiteral("right"));
        QVERIFY(!info.alignedToPage);   // (the margin is what the across direction is measured from now)
    }

    // ---- tables (beta wave B)
    // A table made in the window shows the Table Design and Table Layout tabs and turns its commands on; the commands change the table, undo, and the file saved opens the same.
    void tableCommandsOfTheWindowChangeTheTableUndoAndSaveAndOpenTheSame()
    {
        std::unique_ptr<WriteWindow> w(launchBlank());
        typeInto(w->view(), QStringLiteral("Intro"));
        w->refreshNow();
        auto tabShown = [&](const char *name) {
            for (int i = 0; i < w->ribbon()->tabCount(); ++i)
                if (w->ribbon()->tabName(i) == QLatin1String(name)) return w->ribbon()->tabVisible(i);
            return false;
        };
        auto cells = [&] {
            int n = 0;
            for (QTextBlock b = w->document()->story()->begin(); b.isValid(); b = b.next())
                if (write::inTable(b)) ++n;
            return n;
        };
        QVERIFY(w->act(QStringLiteral("insert.table")));
        QVERIFY(!tabShown("Table Layout") && !tabShown("Table Design"));
        QVERIFY(!w->act(QStringLiteral("table.merge"))->isEnabled() && !w->act(QStringLiteral("table.properties"))->isEnabled());
        tableAtCursor(w.get());
        QCOMPARE(cells(), 9);
        QVERIFY(tabShown("Table Layout") && tabShown("Table Design"));
        for (const char *id : {"table.insertBelow", "table.properties", "table.split", "table.bordersShading", "table.align.mc"}) QVERIFY2(w->act(QString::fromLatin1(id))->isEnabled(), id);
        w->act(QStringLiteral("table.insertBelow"))->trigger();
        QCOMPARE(cells(), 12);
        w->act(QStringLiteral("table.selectTable"))->trigger();
        w->refreshNow();
        QVERIFY(w->act(QStringLiteral("table.merge"))->isEnabled());
        w->act(QStringLiteral("table.merge"))->trigger();
        QCOMPARE(cells(), 4);   // (the first row's cell, and an empty paragraph in each row under it, which the join goes through)
        w->act(QStringLiteral("table.border.all"))->trigger();
        w->act(QStringLiteral("table.align.br"))->trigger();
        const QString merged = zipDigest(w->document()->toDocx());
        for (int i = 0; i < 3; ++i) {
            w->refreshNow();
            w->act(QStringLiteral("edit.undo"))->trigger();
        }
        QCOMPARE(cells(), 12);
        for (int i = 0; i < 3; ++i) {
            w->refreshNow();
            w->act(QStringLiteral("edit.redo"))->trigger();
        }
        QCOMPARE(cells(), 4);
        QCOMPARE(zipDigest(w->document()->toDocx()), merged);
        // Saved, and opened again: the same.
        const QString path = tempFile(QStringLiteral("table.docx"));
        QFile::remove(path);
        w->setSavePathChooser([&](const QString &, const QString &) { return path; });
        QVERIFY(w->saveAs());
        std::unique_ptr<WriteWindow> again(static_cast<WriteWindow *>(m_app.launchWith(path)));
        QVERIFY(again);
        QCOMPARE(again->document()->story()->toPlainText(), w->document()->story()->toPlainText());
        {
            // (the parts of the two files are the same)
            office::Package a, b;
            a.read(again->document()->toDocx());
            b.read(w->document()->toDocx());
            QCOMPARE(a.partNames(), b.partNames());
            for (const QString &name : a.partNames()) QVERIFY2(a.part(name) == b.part(name), qPrintable(name));
        }
        // Out of the table, the tabs go.
        w->view()->cursor().setPosition(0);
        w->refreshNow();
        QVERIFY(!tabShown("Table Layout") && !w->act(QStringLiteral("table.merge"))->isEnabled());
    }

    // The table dialogs ask for what they are for, give it back, and remember what they were told to: a dialog is answered from the event loop it runs in, by the names of its fields.
    static void answer(const std::function<void(QDialog *)> &fill, bool accept = true)
    {
        QTimer::singleShot(0, qApp, [fill, accept] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dlg) return;
            fill(dlg);
            if (accept) dlg->accept();
            else dlg->reject();
        });
    }

    void theInsertTableAndSplitCellsDialogsGiveWhatWasAskedFor()
    {
        write::NewTable table;
        answer([](QDialog *d) {
            d->findChild<QSpinBox *>(QStringLiteral("columns"))->setValue(5);
            d->findChild<QSpinBox *>(QStringLiteral("rows"))->setValue(4);
            d->findChild<QAbstractButton *>(QStringLiteral("fitWindow"))->setChecked(true);
            d->findChild<QCheckBox *>(QStringLiteral("remember"))->setChecked(true);
        });
        QVERIFY(write::insertTableDialog(nullptr, &table));
        QCOMPARE(table.columns, 5);
        QCOMPARE(table.rows, 4);
        QVERIFY(table.fit == write::TableFit::Window);
        // (remembered: the next one begins with them)
        write::NewTable next;
        answer([](QDialog *d) {
            QCOMPARE(d->findChild<QSpinBox *>(QStringLiteral("columns"))->value(), 5);
            QCOMPARE(d->findChild<QSpinBox *>(QStringLiteral("rows"))->value(), 4);
            QVERIFY(d->findChild<QAbstractButton *>(QStringLiteral("fitWindow"))->isChecked());
        }, false);
        QVERIFY(!write::insertTableDialog(nullptr, &next));
        int columns = 2, rows = 1;
        answer([](QDialog *d) {
            d->findChild<QSpinBox *>(QStringLiteral("columns"))->setValue(3);
            d->findChild<QSpinBox *>(QStringLiteral("rows"))->setValue(2);
        });
        QVERIFY(write::splitCellsDialog(nullptr, &columns, &rows, 50));
        QCOMPARE(columns, 3);
        QCOMPARE(rows, 2);
    }

    void theTablePropertiesAndBordersDialogsChangeTheTableInOneStep()
    {
        std::unique_ptr<WriteWindow> w(launchBlank());
        tableAtCursor(w.get());
        write::WriteDoc &doc = *w->document();
        QTextCursor &c = w->view()->cursor();
        const QByteArray before = doc.toDocx();
        answer([](QDialog *d) {
            d->findChild<QComboBox *>(QStringLiteral("alignment"))->setCurrentIndex(1);
            d->findChild<QCheckBox *>(QStringLiteral("headerRow"))->setChecked(true);
            d->findChild<QCheckBox *>(QStringLiteral("cantSplit"))->setChecked(true);
            d->findChild<QComboBox *>(QStringLiteral("verticalAlignment"))->setCurrentIndex(1);
        });
        QVERIFY(write::tablePropertiesDialog(nullptr, &doc, &c));
        const write::TableProps props = write::tablePropsAt(doc, c);
        QVERIFY(props.align == flow::TableData::Align::Center && props.header && props.cantSplit && props.valign == flow::CellAlign::Center);
        // Cancelled, nothing changes.
        const QByteArray now = doc.toDocx();
        answer([](QDialog *d) { d->findChild<QCheckBox *>(QStringLiteral("headerRow"))->setChecked(false); }, false);
        QVERIFY(!write::tablePropertiesDialog(nullptr, &doc, &c));
        QCOMPARE(doc.toDocx(), now);
        QVERIFY(now != before);
        // Borders and shading for the whole table: double lines, and a fill.
        answer([](QDialog *d) {
            d->findChild<QComboBox *>(QStringLiteral("lineStyle"))->setCurrentIndex(2);
            d->findChild<QComboBox *>(QStringLiteral("applyTo"))->setCurrentIndex(1);
            d->findChild<QCheckBox *>(QStringLiteral("insideH"))->setChecked(true);
            d->findChild<QCheckBox *>(QStringLiteral("insideV"))->setChecked(true);
        });
        QVERIFY(write::bordersShadingDialog(nullptr, &doc, &c));
        const flow::CellRecord *rec = doc.flow().tables.get(write::cellKeyOf(c.block()));
        QVERIFY(rec->cell.top && rec->cell.top->style == flow::TableLine::Style::Double && rec->cell.right && rec->cell.right->style == flow::TableLine::Style::Double);
        QVERIFY(doc.toDocx().size() > 0);
    }

    // The height and width fields of the Table Layout tab run a command only when the value was changed: a person who leaves the field as it was makes no step to undo and no change to save.
    void theSizeFieldsChangeNothingWhenTheValueIsTheSame()
    {
        std::unique_ptr<WriteWindow> w(launchBlank());
        tableAtCursor(w.get());
        write::setRowHeight(*w->document(), w->view()->cursor(), 30, false);
        w->view()->refresh();
        w->refreshNow();
        for (int i = 0; i < w->ribbon()->tabCount(); ++i)
            if (w->ribbon()->tabName(i) == QLatin1String("Table Layout")) w->ribbon()->showTab(w->ribbon()->tabPage(i));
        w->refreshNow();
        auto *height = w->findChild<MeasureSpin *>(QStringLiteral("tableRowHeightField"));
        auto *width = w->findChild<MeasureSpin *>(QStringLiteral("tableColumnWidthField"));
        QVERIFY(height && width);
        QVERIFY(qFuzzyCompare(height->value(), 30.0));
        w->document()->setModified(false);
        const QByteArray was = w->document()->toDocx();
        int steps = 0;
        while (w->document()->canUndo()) {
            w->document()->undo();
            ++steps;
        }
        for (int i = 0; i < steps; ++i) w->document()->redo();
        auto inTheTable = [&] {
            for (QTextBlock b = w->document()->story()->begin(); b.isValid(); b = b.next())
                if (write::inTable(b)) {
                    w->view()->cursor().setPosition(b.position());
                    break;
                }
        };
        inTheTable();
        Q_EMIT height->editingFinished();
        Q_EMIT width->editingFinished();
        QVERIFY(!w->document()->isModified());
        QCOMPARE(w->document()->toDocx(), was);
        int after = 0;
        while (w->document()->canUndo()) {
            w->document()->undo();
            ++after;
        }
        QCOMPARE(after, steps);
        for (int i = 0; i < after; ++i) w->document()->redo();
        inTheTable();
        // A changed value is a step.
        height->setValue(44);
        Q_EMIT height->editingFinished();
        QVERIFY(w->document()->isModified());
        QVERIFY(w->document()->toDocx() != was);
    }

    // ---- pictures, page setup, and the ruler (beta wave C)

    static QByteArray pngOf(int width, int height)
    {
        QImage image(width, height, QImage::Format_RGB32);
        image.fill(QColor(30, 120, 200));
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        return bytes;
    }

    static QString pngFile(int width, int height)
    {
        const QString path = tempFile(QStringLiteral("pic%1x%2.png").arg(width).arg(height));
        QFile f(path);
        if (f.open(QIODevice::WriteOnly)) f.write(pngOf(width, height));
        return path;
    }

    static bool tabShown(WriteWindow *w, const char *name)
    {
        for (int i = 0; i < w->ribbon()->tabCount(); ++i)
            if (w->ribbon()->tabName(i) == QLatin1String(name)) return w->ribbon()->tabVisible(i);
        return false;
    }

    static void settle(WriteWindow *w)
    {
        w->view()->paginateAll();
        w->view()->refresh();
        w->refreshNow();
    }

    static void drag(QWidget *target, QPoint from, QPoint to, int steps = 3)
    {
        QTest::mousePress(target, Qt::LeftButton, Qt::NoModifier, from);
        for (int i = 1; i <= steps; ++i) QTest::mouseMove(target, from + (to - from) * i / steps);
        QTest::mouseRelease(target, Qt::LeftButton, Qt::NoModifier, to);
    }

    // The Equation tab shows exactly while an equation is selected by itself; a structure button opens the equation's dialog with its text in the line; an equation no line of ours makes is
    // changed in UnicodeMath, and kept as the markup the dialog made.
    void theEquationTabShowsWhileAnEquationIsSelectedAndItsButtonsEdit()
    {
        const jp::EquationSyntax syntaxBefore = jp::equationSyntaxSetting();
        const auto restore = qScopeGuard([&] { jp::setEquationSyntaxSetting(syntaxBefore); });
        jp::setEquationSyntaxSetting(jp::EquationSyntax::Line);
        std::unique_ptr<WriteWindow> w(launchBlank());
        typeInto(w->view(), QStringLiteral("Some words around an equation. "));
        settle(w.get());
        QVERIFY(!tabShown(w.get(), "Equation"));
        QTextCursor c = w->view()->cursor();
        c.setPosition(5);
        QVERIFY(write::insertEquation(*w->document(), c, QStringLiteral("a/b")));
        auto select = [&](int from, int to) {
            QTextCursor sel(w->document()->story());
            sel.setPosition(from);
            sel.setPosition(to, QTextCursor::KeepAnchor);
            w->view()->setCursor(sel);
            settle(w.get());
        };
        select(5, 6);
        QVERIFY(tabShown(w.get(), "Equation"));
        select(0, 4);   // (words)
        QVERIFY(!tabShown(w.get(), "Equation"));
        select(5, 6);
        QVERIFY(tabShown(w.get(), "Equation"));
        withDialog([&] { w->act(QStringLiteral("equation.structure.script"))->trigger(); }, QStringLiteral("equationDialog"), [&](QDialog *d) {
            QCOMPARE(d->windowTitle(), QStringLiteral("Edit Equation"));
            auto *input = d->findChild<QLineEdit *>(QStringLiteral("equationInput"));
            QCOMPARE(input->text(), QStringLiteral("{a}/{b}x^n"));   // (the line the equation in the text says, and the structure at its end)
            input->setText(QStringLiteral("a/b^2"));
        });
        QCOMPARE(write::equationMarkupAt(*w->document(), 5), office::wml::equationMarkup(QStringLiteral("a/b^2")));
        // Equations no line of ours makes (a function with its argument) are changed in UnicodeMath and kept as the markup.
        const QByteArray noLine = "<m:oMath xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\"><m:func><m:fName><m:r><m:rPr><m:sty m:val=\"p\"/></m:rPr><m:t>sin</m:t></m:r></m:fName><m:e><m:r><m:t>x</m:t></m:r></m:e></m:func></m:oMath>";
        QVERIFY(!noLine.isEmpty() && office::wml::equationLinear(noLine).isEmpty());
        QVERIFY(write::replaceEquationMarkup(*w->document(), 5, noLine));
        QVERIFY(write::equationAt(*w->document(), 5).isEmpty());
        QCOMPARE(write::equationMarkupAt(*w->document(), 5), noLine);
        select(5, 6);
        QByteArray wanted;
        withDialog([&] { w->act(QStringLiteral("equation.edit"))->trigger(); }, QStringLiteral("equationDialog"), [&](QDialog *d) {
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("equationSyntax"))->currentIndex(), 1);
            auto *input = d->findChild<QLineEdit *>(QStringLiteral("equationInput"));
            QVERIFY(!input->text().isEmpty());
            input->setText(input->text() + QStringLiteral("+1"));
            wanted = office::wml::equationFromUnicodeMath(input->text());
        });
        QVERIFY(!wanted.isEmpty());
        QCOMPARE(write::equationMarkupAt(*w->document(), 5), wanted);
        // OK with nothing changed keeps the markup as it was.
        const QByteArray kept = write::equationMarkupAt(*w->document(), 5);
        withDialog([&] { w->act(QStringLiteral("equation.edit"))->trigger(); }, QStringLiteral("equationDialog"), [](QDialog *) {});
        QCOMPARE(write::equationMarkupAt(*w->document(), 5), kept);
        select(0, 0);
        QVERIFY(!tabShown(w.get(), "Equation"));
        // Professional and Linear, and the typing formats, are what the dialogs open in (this program shows an equation as a line and keeps no form of it).
        select(5, 6);
        w->act(QStringLiteral("equation.syntaxLatex"))->trigger();
        QCOMPARE(jp::equationSyntaxSetting(), jp::EquationSyntax::Latex);
        QVERIFY(w->act(QStringLiteral("equation.syntaxLatex"))->isChecked() && !w->act(QStringLiteral("equation.syntaxLine"))->isChecked());
    }

    // The window with the Equation tab shown, when JO_SHOT_DIR names a folder.
    void theWriteEquationTabPicture()
    {
        if (qEnvironmentVariableIsEmpty("JO_SHOT_DIR")) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        std::unique_ptr<WriteWindow> w(launchBlank());
        w->resize(1440, 900);
        w->show();
        typeInto(w->view(), QStringLiteral("The roots of a quadratic are "));
        QTextCursor c = w->view()->cursor();
        const int at = c.position();
        QVERIFY(write::insertEquation(*w->document(), c, QStringLiteral("x=(-b\\pm\\sqrt(b^2-4ac))/(2a)")));
        QTextCursor sel(w->document()->story());
        sel.setPosition(at);
        sel.setPosition(at + 1, QTextCursor::KeepAnchor);
        w->view()->setCursor(sel);
        settle(w.get());
        QVERIFY(tabShown(w.get(), "Equation"));
        w->ribbon()->showTab(w->ribbon()->tab(QStringLiteral("Equation")));
        QTest::qWait(200);
        w->grab().save(qEnvironmentVariable("JO_SHOT_DIR") + QStringLiteral("/equation-tab-write.png"));
    }

    // The Insert Picture command puts the file's picture in the text and selects it; the Picture Format tab, its Wrap Text choices, its size fields, and its handles change it in one step each;
    // and the file saved opens the same.
    void aPictureInsertedInTheWindowIsSelectedWrappedSizedAndMovedInOneStepEach()
    {
        std::unique_ptr<WriteWindow> w(launchBlank());
        typeInto(w->view(), QString(QStringLiteral("Some words that a picture will sit among, enough of them to fill several lines of the page. ")).repeated(8));
        for (const char *id : {"insert.picture", "insert.pictureClipboard", "picture.altText", "picture.wrap.square", "picture.lockAspect", "view.ruler", "layout.pageSetup"}) QVERIFY2(w->act(QString::fromLatin1(id)), id);
        settle(w.get());
        QVERIFY(!tabShown(w.get(), "Picture Format"));
        QVERIFY(!w->act(QStringLiteral("picture.altText"))->isEnabled());
        const QString file = pngFile(160, 160);
        w->setPictureChooser([file] { return file; });
        w->view()->cursor().setPosition(20);
        w->act(QStringLiteral("insert.picture"))->trigger();
        settle(w.get());
        const int at = w->view()->selectedPicture();
        QCOMPARE(at, 20);
        QVERIFY(tabShown(w.get(), "Picture Format"));
        QVERIFY(w->act(QStringLiteral("picture.wrap.inline"))->isChecked());
        QVERIFY(w->act(QStringLiteral("picture.altText"))->isEnabled());
        auto *height = w->findChild<MeasureSpin *>(QStringLiteral("pictureHeightField"));
        auto *width = w->findChild<MeasureSpin *>(QStringLiteral("pictureWidthField"));
        QVERIFY(height && width);
        QVERIFY(qFuzzyCompare(width->value(), 120.0) && qFuzzyCompare(height->value(), 120.0));
        const write::WriteDoc &doc = *w->document();
        auto info = [&] { return write::pictureAt(doc, doc.story(), at); };
        // Wrap Text: the picture is set at a place, with the text going round it; one Undo takes it back in line.
        const QString inLine = zipDigest(w->document()->toDocx());
        w->act(QStringLiteral("picture.wrap.square"))->trigger();
        settle(w.get());
        QVERIFY(info().floating && info().wrap == write::PictureWrap::Square);
        QVERIFY(w->act(QStringLiteral("picture.wrap.square"))->isChecked());
        QVERIFY(w->view()->selectedPicture() == at);
        w->act(QStringLiteral("edit.undo"))->trigger();
        settle(w.get());
        QCOMPARE(zipDigest(w->document()->toDocx()), inLine);
        QVERIFY(w->act(QStringLiteral("picture.wrap.inline"))->isChecked());
        w->act(QStringLiteral("edit.redo"))->trigger();
        settle(w.get());
        // The size fields keep the picture's proportions (Lock Aspect Ratio is on).
        width->setValue(60);
        Q_EMIT width->editingFinished();
        QCOMPARE(info().width, 60.0);
        QCOMPARE(info().height, 60.0);
        w->act(QStringLiteral("edit.undo"))->trigger();
        settle(w.get());
        QCOMPARE(info().width, 120.0);
        w->act(QStringLiteral("picture.lockAspect"))->trigger();
        height->setValue(30);
        Q_EMIT height->editingFinished();
        QCOMPARE(info().width, 120.0);
        QCOMPARE(info().height, 30.0);
        w->act(QStringLiteral("edit.undo"))->trigger();
        w->act(QStringLiteral("picture.lockAspect"))->trigger();
        settle(w.get());
        // The handles: dragging the bottom right corner makes it larger in the same proportions, in one step.
        const QString beforeDrag = zipDigest(w->document()->toDocx());
        QPointF corner;
        QVERIFY(w->view()->pictureHandlePoint(write::PageView::PictureHandle::BottomRight, &corner));
        QWidget *viewport = w->view()->viewport();
        QCOMPARE(w->view()->pictureHandleAt(corner.toPoint()), write::PageView::PictureHandle::BottomRight);
        const double scale = w->view()->zoom() * 96.0 / 72.0;
        drag(viewport, corner.toPoint(), corner.toPoint() + QPoint(int(60 * scale), int(10 * scale)));
        settle(w.get());
        QVERIFY2(std::abs(info().width - 180) < 1.5 && std::abs(info().width - info().height) < 0.5, qPrintable(QString::number(info().width)));
        QVERIFY(w->view()->selectedPicture() == at);
        w->act(QStringLiteral("edit.undo"))->trigger();
        settle(w.get());
        QCOMPARE(zipDigest(w->document()->toDocx()), beforeDrag);
        w->act(QStringLiteral("edit.redo"))->trigger();
        settle(w.get());
        // A side handle changes one side only.
        QPointF side;
        QVERIFY(w->view()->pictureHandlePoint(write::PageView::PictureHandle::Right, &side));
        drag(viewport, side.toPoint(), side.toPoint() - QPoint(int(90 * scale), 0));
        settle(w.get());
        QVERIFY2(std::abs(info().width - 90) < 1.5 && std::abs(info().height - 180) < 1.5, qPrintable(QString::number(info().width)));
        // Alt text: a dialog, one step.
        answer([](QDialog *d) { d->findChild<QPlainTextEdit *>(QStringLiteral("altText"))->setPlainText(QStringLiteral("A blue square")); });
        w->act(QStringLiteral("picture.altText"))->trigger();
        QCOMPARE(info().alt, QStringLiteral("A blue square"));
        // Moved: a picture in the line goes to the place in the text it is dropped at, in one step.
        w->act(QStringLiteral("picture.wrap.inline"))->trigger();
        settle(w.get());
        QVERIFY(!info().floating);
        const QString beforeMove = zipDigest(w->document()->toDocx());
        QRectF pic;
        QVERIFY(w->view()->pictureRect(at, &pic));
        w->view()->cursor().setPosition(60);
        QRect caret;
        QVERIFY(w->view()->caretRect(&caret));
        w->view()->selectPicture(at);
        QVERIFY(w->view()->pictureRect(at, &pic));
        drag(viewport, pic.center().toPoint(), QPoint(caret.x(), caret.center().y()), 4);
        settle(w.get());
        const int now = w->view()->selectedPicture();
        QVERIFY2(now > at, qPrintable(QString::number(now)));
        w->act(QStringLiteral("edit.undo"))->trigger();
        settle(w.get());
        QCOMPARE(zipDigest(w->document()->toDocx()), beforeMove);
        // A picture set at a place moves to the place it is dropped at.
        w->view()->selectPicture(at);
        settle(w.get());
        w->act(QStringLiteral("picture.wrap.square"))->trigger();
        settle(w.get());
        QVERIFY(w->view()->pictureRect(at, &pic));
        const QRectF startRect = pic;
        const QString beforePlace = zipDigest(w->document()->toDocx());
        drag(viewport, pic.center().toPoint(), pic.center().toPoint() + QPoint(int(100 * scale), int(80 * scale)));
        settle(w.get());
        QRectF moved;
        QVERIFY(w->view()->pictureRect(at, &moved));
        QVERIFY2(std::abs(moved.left() - startRect.left() - 100 * scale) < 3 && std::abs(moved.top() - startRect.top() - 80 * scale) < 3,
                 qPrintable(QStringLiteral("%1,%2 from %3,%4").arg(moved.left()).arg(moved.top()).arg(startRect.left()).arg(startRect.top())));
        QVERIFY(info().placeIsOffset);
        w->act(QStringLiteral("edit.undo"))->trigger();
        settle(w.get());
        QCOMPARE(zipDigest(w->document()->toDocx()), beforePlace);
        w->act(QStringLiteral("edit.redo"))->trigger();
        settle(w.get());
        // A click on the picture selects it, and a click in the text takes the selection away; the tab goes with it.
        w->view()->cursor().setPosition(3);
        settle(w.get());
        QVERIFY(w->view()->selectedPicture() < 0);
        QVERIFY(!tabShown(w.get(), "Picture Format"));
        QVERIFY(w->view()->pictureRect(at, &pic));
        QTest::mouseClick(viewport, Qt::LeftButton, Qt::NoModifier, pic.center().toPoint());
        settle(w.get());
        QCOMPARE(w->view()->selectedPicture(), at);
        QVERIFY(tabShown(w.get(), "Picture Format"));
        // Saved, and opened again: the picture, its wrap, size, place, and alt text.
        const QString path = tempFile(QStringLiteral("picture-window.docx"));
        QFile::remove(path);
        w->setSavePathChooser([&](const QString &, const QString &) { return path; });
        QVERIFY(w->saveAs());
        std::unique_ptr<WriteWindow> again(static_cast<WriteWindow *>(m_app.launchWith(path)));
        QVERIFY(again);
        const write::PictureInfo kept = write::pictureAt(*again->document(), again->document()->story(), at);
        QVERIFY(kept.valid && kept.floating);
        QCOMPARE(kept.alt, QStringLiteral("A blue square"));
        QCOMPARE(kept.width, info().width);
        QCOMPARE(kept.left, info().left);
        QCOMPARE(again->document()->story()->toPlainText(), w->document()->story()->toPlainText());
    }

    // A picture on the clipboard is pasted as a picture, and survives save and reopen; Insert > Pictures > From Clipboard does the same; with no picture there it says so.
    void aPictureFromTheClipboardSurvivesSaveAndReopen()
    {
        std::unique_ptr<WriteWindow> w(launchBlank());
        typeInto(w->view(), QStringLiteral("Before the picture: "));
        QImage image(64, 32, QImage::Format_ARGB32);
        image.fill(QColor(220, 40, 40));
        QGuiApplication::clipboard()->setImage(image);
        w->act(QStringLiteral("edit.paste"))->trigger();
        settle(w.get());
        const int at = 20;
        QCOMPARE(w->view()->selectedPicture(), at);
        QCOMPARE(write::pictureAt(*w->document(), w->document()->story(), at).width, 48.0);
        // One Undo takes it away.
        settle(w.get());
        w->act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(w->view()->selectedPicture() < 0);
        QCOMPARE(w->document()->story()->toPlainText(), QStringLiteral("Before the picture: "));
        settle(w.get());
        w->act(QStringLiteral("edit.redo"))->trigger();
        settle(w.get());
        // The menu's command.
        w->view()->cursor().setPosition(0);
        w->act(QStringLiteral("insert.pictureClipboard"))->trigger();
        QCOMPARE(w->view()->selectedPicture(), 0);
        // Saved, opened again: the pictures are there and are the pixels that were on the clipboard.
        const QString path = tempFile(QStringLiteral("clipboard-picture.docx"));
        QFile::remove(path);
        w->setSavePathChooser([&](const QString &, const QString &) { return path; });
        QVERIFY(w->saveAs());
        std::unique_ptr<WriteWindow> again(static_cast<WriteWindow *>(m_app.launchWith(path)));
        QVERIFY(again);
        QVERIFY(write::isPictureAt(again->document()->story(), 0));
        QVERIFY(write::isPictureAt(again->document()->story(), 21));
        office::Package pkg;
        QVERIFY(pkg.read(again->document()->toDocx()));
        QImage kept;
        QVERIFY(kept.loadFromData(pkg.part(QStringLiteral("/word/media/image1.png"))));
        QCOMPARE(kept.size(), image.size());
        QCOMPARE(kept.pixelColor(10, 10), QColor(220, 40, 40));
        // No picture on the clipboard: it says so, and nothing changes.
        QGuiApplication::clipboard()->setText(QStringLiteral("only words"));
        const QString digest = zipDigest(again->document()->toDocx());
        again->act(QStringLiteral("insert.pictureClipboard"))->trigger();
        QCOMPARE(zipDigest(again->document()->toDocx()), digest);
        QVERIFY(again->statusBar()->currentMessage().contains(QStringLiteral("no picture")));
    }

    // The Page Setup dialog: the margins, orientation, paper, and layout of the section or of every section, in one step.
    void thePageSetupDialogChangesTheSectionOrTheWholeDocumentInOneStep()
    {
        std::unique_ptr<WriteWindow> w(launchBlank());
        typeInto(w->view(), QStringLiteral("First section"));
        w->act(QStringLiteral("layout.sectionBreak"))->trigger();
        typeInto(w->view(), QStringLiteral("Second section"));
        settle(w.get());
        write::WriteDoc &doc = *w->document();
        QCOMPARE(doc.sectionCount(), 2);
        const QString original = zipDigest(doc.toDocx());
        QVERIFY(w->view()->cursorSection() == 1);
        // The second section only.
        answer([](QDialog *d) {
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("applyTo"))->currentIndex(), 0);
            d->findChild<QRadioButton *>(QStringLiteral("landscape"))->setChecked(true);   // (the page turns, and its margins with it)
            // (the page of the region's paper, turned)
            QVERIFY(d->findChild<MeasureSpin *>(QStringLiteral("paperWidth"))->value() > d->findChild<MeasureSpin *>(QStringLiteral("paperHeight"))->value());
            d->findChild<MeasureSpin *>(QStringLiteral("left"))->setValue(36);
            d->findChild<MeasureSpin *>(QStringLiteral("top"))->setValue(54);
        });
        w->act(QStringLiteral("layout.pageSetup"))->trigger();
        settle(w.get());
        const flow::Section second = doc.flow().section(1);
        QVERIFY(second.orientation == flow::Section::Orientation::Landscape);
        QVERIFY(doc.flow().section(0).orientation == flow::Section::Orientation::Portrait);
        QCOMPARE(second.margins.left(), 36.0);
        QCOMPARE(second.margins.top(), 54.0);
        w->act(QStringLiteral("edit.undo"))->trigger();
        settle(w.get());
        QCOMPARE(zipDigest(doc.toDocx()), original);
        // The whole document: A4, a different first page and odd and even pages, a continuous start.
        answer([](QDialog *d) {
            d->findChild<QComboBox *>(QStringLiteral("applyTo"))->setCurrentIndex(1);
            auto *size = d->findChild<QComboBox *>(QStringLiteral("paperSize"));
            size->setCurrentIndex(4);
            Q_EMIT size->activated(4);
            d->findChild<MeasureSpin *>(QStringLiteral("right"))->setValue(90);
            d->findChild<QComboBox *>(QStringLiteral("sectionStart"))->setCurrentIndex(1);
            d->findChild<QCheckBox *>(QStringLiteral("differentFirstPage"))->setChecked(true);
            d->findChild<QCheckBox *>(QStringLiteral("differentOddEven"))->setChecked(true);
        });
        w->act(QStringLiteral("layout.pageSetup"))->trigger();
        settle(w.get());
        for (int i = 0; i < 2; ++i) {
            const write::SectionSetup s = write::pageSetupOf(doc.sectionProps(i), doc.differentOddEven());
            QVERIFY(std::abs(s.paperWidth - 595.3) < 0.1 && std::abs(s.paperHeight - 841.9) < 0.1);
            QCOMPARE(s.right, 90.0);
            QVERIFY(s.start == QLatin1String("continuous") && s.differentFirstPage && s.differentOddEven);
        }
        w->act(QStringLiteral("edit.undo"))->trigger();
        settle(w.get());
        QCOMPARE(zipDigest(doc.toDocx()), original);
        QVERIFY(!doc.differentOddEven());
        // Cancelled: nothing changes.
        answer([](QDialog *d) { d->findChild<MeasureSpin *>(QStringLiteral("left"))->setValue(200); }, false);
        w->act(QStringLiteral("layout.pageSetup"))->trigger();
        QCOMPARE(zipDigest(doc.toDocx()), original);
    }

    // The Layout tab's Vertical alignment: Center and Bottom put the page's text there, each in one step that undoes (with JO_SHOT_DIR, pictures of the dialog and the pages).
    void thePageSetupDialogSetsTheVerticalAlignmentOfThePage()
    {
        const bool shots = !qEnvironmentVariableIsEmpty("JO_SHOT_DIR");
        if (shots) jp::applyUiTheme(1);
        std::unique_ptr<WriteWindow> w(launchBlank());
        w->resize(1200, 1400);
        if (shots) w->show();
        typeInto(w->view(), QStringLiteral("A title page"));
        settle(w.get());
        write::WriteDoc &doc = *w->document();
        const QString original = zipDigest(doc.toDocx());
        for (const auto &[index, name] : {std::pair<int, QString>{1, QStringLiteral("center")}, std::pair<int, QString>{3, QStringLiteral("bottom")}}) {
            answer([&, index = index, name = name](QDialog *d) {
                auto *combo = d->findChild<QComboBox *>(QStringLiteral("verticalAlignment"));
                QVERIFY(combo);
                QCOMPARE(combo->count(), 4);
                QCOMPARE(combo->currentIndex(), 0);
                combo->setCurrentIndex(index);
                if (auto *tabs = d->findChild<QTabWidget *>()) tabs->setCurrentIndex(tabs->count() - 1);
                shotOf(d, QStringLiteral("page-setup-vertical-") + name);
            });
            w->act(QStringLiteral("layout.pageSetup"))->trigger();
            settle(w.get());
            QVERIFY(doc.flow().section(0).pageAlign == flow::Section::PageAlign(index));
            const auto lines = doc.pager().lines(0);
            QVERIFY(!lines.isEmpty() && lines[0].rect.top() > 100);
            if (shots) {
                QTest::qWait(200);
                w->grab().save(qEnvironmentVariable("JO_SHOT_DIR") + QStringLiteral("/page-") + name + QStringLiteral(".png"));
            }
            w->act(QStringLiteral("edit.undo"))->trigger();
            settle(w.get());
            QCOMPARE(zipDigest(doc.toDocx()), original);
        }
    }

    // The ruler shows the margins, the indents of the paragraph the caret is in, and its tab stops; each marker is dragged, a click adds a tab stop, and each change is one step.
    void theRulerDragsIndentsMarginsAndTabsInOneStepEach()
    {
        Settings::get().setUnit(Unit::Inch);   // (the markers snap to the marks of the unit the person measures in)
        std::unique_ptr<WriteWindow> w(launchBlank());
        typeInto(w->view(), QStringLiteral("An indented paragraph of text for the ruler to show and change."));
        settle(w.get());
        write::Ruler *ruler = w->ruler();
        QVERIFY(ruler);
        QVERIFY(ruler->isVisible());
        QTRY_VERIFY(ruler->shows());
        const flow::Section page = w->document()->flow().section(0);
        QCOMPARE(ruler->textLeft(), page.margins.left());
        const double textWidth = page.pageSize().width() - page.margins.left() - page.margins.right();
        QCOMPARE(ruler->textWidth(), textWidth);
        const double scale = w->view()->zoom() * 96.0 / 72.0;
        auto format = [&] { return w->document()->story()->begin().blockFormat(); };
        auto marker = [&](write::Ruler::Marker m, int index = 0) {
            QPointF p;
            [&] { QVERIFY(ruler->markerPoint(m, index, &p)); }();
            return p.toPoint();
        };
        auto undoOnce = [&] {
            w->act(QStringLiteral("edit.undo"))->trigger();
            settle(w.get());
            ruler->sync();
        };
        const QString original = zipDigest(w->document()->toDocx());
        // The first line's marker: 36 points in.
        {
            const QPoint p = marker(write::Ruler::Marker::FirstLine);
            drag(ruler, p, p + QPoint(int(std::lround(36 * scale)), 0));
            settle(w.get());
            ruler->sync();
            QCOMPARE(format().textIndent(), 36.0);
            QCOMPARE(format().leftMargin(), 0.0);
            QVERIFY(zipDigest(w->document()->toDocx()) != original);
            undoOnce();
            QCOMPARE(zipDigest(w->document()->toDocx()), original);
            w->act(QStringLiteral("edit.redo"))->trigger();
            settle(w.get());
        }
        // The hanging indent moves the left indent and leaves the first line where it is.
        {
            ruler->sync();
            const QPoint p = marker(write::Ruler::Marker::Hanging);
            drag(ruler, p, p + QPoint(int(std::lround(72 * scale)), 0));
            settle(w.get());
            ruler->sync();
            QCOMPARE(format().leftMargin(), 72.0);
            QCOMPARE(format().textIndent(), 36.0 - 72.0);
        }
        // The left indent's box moves both.
        {
            ruler->sync();
            const QPoint p = marker(write::Ruler::Marker::LeftIndent);
            drag(ruler, p, p - QPoint(int(std::lround(36 * scale)), 0));
            settle(w.get());
            ruler->sync();
            QCOMPARE(format().leftMargin(), 36.0);
            QCOMPARE(format().textIndent(), -36.0);
        }
        // The right indent.
        {
            ruler->sync();
            const QPoint p = marker(write::Ruler::Marker::RightIndent);
            drag(ruler, p, p - QPoint(int(std::lround(54 * scale)), 0));
            settle(w.get());
            ruler->sync();
            QVERIFY2(std::abs(format().rightMargin() - 54.0) <= 2.3, qPrintable(QString::number(format().rightMargin())));   // (the marker snaps to the marks, counted from the left margin)
        }
        // Markers dragged far off the ruler are held to the text.
        {
            ruler->sync();
            const QPoint p = marker(write::Ruler::Marker::RightIndent);
            drag(ruler, p, QPoint(-5000, p.y()));
            settle(w.get());
            ruler->sync();
            QVERIFY(format().rightMargin() <= textWidth && format().rightMargin() >= 0);
            const QPoint f = marker(write::Ruler::Marker::FirstLine);
            drag(ruler, f, QPoint(50000, f.y()));
            settle(w.get());
            ruler->sync();
            QVERIFY(format().leftMargin() + format().textIndent() <= textWidth + 0.01);
        }
        // The margins: dragging the left margin in by 36 points.
        {
            ruler->sync();
            const QString before = zipDigest(w->document()->toDocx());
            const QPoint p = marker(write::Ruler::Marker::LeftMargin);
            drag(ruler, p, p + QPoint(int(std::lround(36 * scale)), 0));
            settle(w.get());
            ruler->sync();
            QCOMPARE(w->document()->flow().section(0).margins.left(), 108.0);
            QCOMPARE(ruler->textLeft(), 108.0);
            undoOnce();
            QCOMPARE(w->document()->flow().section(0).margins.left(), 72.0);
            QCOMPARE(zipDigest(w->document()->toDocx()), before);
            ruler->sync();
            const QPoint r = marker(write::Ruler::Marker::RightMargin);
            drag(ruler, r, r - QPoint(int(std::lround(36 * scale)), 0));
            settle(w.get());
            QVERIFY(std::abs(w->document()->flow().section(0).margins.right() - 108.0) <= 2.3);
            undoOnce();
            QCOMPARE(w->document()->flow().section(0).margins.right(), 72.0);
        }
        // Tab stops: a click adds one of the kind in the box at the ruler's left end; a drag moves it; a drag off the ruler takes it away.
        {
            w->document()->undo();   // (the indents above)
            while (w->document()->canUndo() && !format().tabPositions().isEmpty()) w->document()->undo();
            settle(w.get());
            ruler->sync();
            const QPoint zero = marker(write::Ruler::Marker::LeftMargin);
            QVERIFY(format().tabPositions().isEmpty());
            const QString before = zipDigest(w->document()->toDocx());
            QTest::mouseClick(ruler, Qt::LeftButton, Qt::NoModifier, QPoint(zero.x() + int(std::lround(144 * scale)), 13));
            settle(w.get());
            ruler->sync();
            QCOMPARE(ruler->tabStops().size(), 1);
            QCOMPARE(ruler->tabStops()[0].position, 144.0);
            QVERIFY(ruler->tabStops()[0].type == QTextOption::LeftTab);
            undoOnce();
            QCOMPARE(zipDigest(w->document()->toDocx()), before);
            w->act(QStringLiteral("edit.redo"))->trigger();
            settle(w.get());
            ruler->sync();
            // The kind is changed by a click on the box.
            QCOMPARE(int(ruler->tabKind()), int(QTextOption::LeftTab));
            QPointF box;
            QVERIFY(ruler->markerPoint(write::Ruler::Marker::TabKind, 0, &box));
            QTest::mouseClick(ruler, Qt::LeftButton, Qt::NoModifier, box.toPoint());
            QVERIFY(ruler->tabKind() == QTextOption::CenterTab);
            QTest::mouseClick(ruler, Qt::LeftButton, Qt::NoModifier, QPoint(zero.x() + int(std::lround(288 * scale)), 13));
            settle(w.get());
            ruler->sync();
            QCOMPARE(ruler->tabStops().size(), 2);
            QVERIFY(ruler->tabStops()[1].type == QTextOption::CenterTab);
            // Moved.
            const QPoint t = marker(write::Ruler::Marker::TabStop, 0);
            drag(ruler, t, t + QPoint(int(std::lround(36 * scale)), 0));
            settle(w.get());
            ruler->sync();
            QCOMPARE(ruler->tabStops()[0].position, 180.0);
            // Taken away.
            const QPoint u = marker(write::Ruler::Marker::TabStop, 1);
            drag(ruler, u, QPoint(u.x(), 200));
            settle(w.get());
            ruler->sync();
            QCOMPARE(ruler->tabStops().size(), 1);
        }
        // Saved, and opened again: the tab stop and the indents.
        const QString path = tempFile(QStringLiteral("ruler.docx"));
        QFile::remove(path);
        w->setSavePathChooser([&](const QString &, const QString &) { return path; });
        QVERIFY(w->saveAs());
        std::unique_ptr<WriteWindow> again(static_cast<WriteWindow *>(m_app.launchWith(path)));
        QVERIFY(again);
        QCOMPARE(write::tabStopsOf(again->document()->story()->begin().blockFormat()), write::tabStopsOf(format()));
        QCOMPARE(again->document()->story()->begin().blockFormat().rightMargin(), format().rightMargin());
        // The ruler goes and comes with View > Ruler.
        w->act(QStringLiteral("view.ruler"))->trigger();
        QVERIFY(!ruler->isVisible());
        w->act(QStringLiteral("view.ruler"))->trigger();
        QVERIFY(ruler->isVisible());
    }

    // ---- wave C review

    // A window with a floating picture of 120 by 60 points selected, among text that fills more than a page.
    static WriteWindow *windowWithAFloatingPicture(const QString &file)
    {
        auto *w = launchBlank();
        typeInto(w->view(), QString(QStringLiteral("Some words that a picture will sit among, enough of them to fill several lines of the page. ")).repeated(40));
        w->setPictureChooser([file] { return file; });
        w->view()->cursor().setPosition(20);
        w->act(QStringLiteral("insert.picture"))->trigger();
        settle(w);
        w->act(QStringLiteral("picture.wrap.square"))->trigger();
        settle(w);
        return w;
    }

    void aSizeThatKeepsItsRatioIsHeldToTheLimitsAsAWholeInTheWindow()
    {
        std::unique_ptr<WriteWindow> w(windowWithAFloatingPicture(pngFile(160, 80)));
        const int at = w->view()->selectedPicture();
        QVERIFY(at >= 0);
        auto info = [&] { return write::pictureAt(*w->document(), w->document()->story(), at); };
        QCOMPARE(info().width, 120.0);
        QCOMPARE(info().height, 60.0);
        auto *width = w->findChild<MeasureSpin *>(QStringLiteral("pictureWidthField"));
        QVERIFY(width);
        width->setValue(width->maximum());
        Q_EMIT width->editingFinished();
        QCOMPARE(info().width, write::kMostPictureSize);
        QCOMPARE(info().height, write::kMostPictureSize / 2);
        w->act(QStringLiteral("edit.undo"))->trigger();
        settle(w.get());
        // A corner dragged a great way out stops at the same ceiling, in the same proportions.
        QPointF corner;
        QVERIFY(w->view()->pictureHandlePoint(write::PageView::PictureHandle::BottomRight, &corner));
        drag(w->view()->viewport(), corner.toPoint(), corner.toPoint() + QPoint(100000, 100000));
        settle(w.get());
        QCOMPARE(info().width, write::kMostPictureSize);
        QCOMPARE(info().height, write::kMostPictureSize / 2);
    }

    // A drag keeps the scroll it began at: a wheel turned during it does not move the result; an Undo during it ends it with nothing done.
    void aPictureDragIsNotMovedByAScrollAndEndsWithAnUndo()
    {
        std::unique_ptr<WriteWindow> w(windowWithAFloatingPicture(pngFile(160, 80)));
        const int at = w->view()->selectedPicture();
        QVERIFY(at >= 0);
        auto info = [&] { return write::pictureAt(*w->document(), w->document()->story(), at); };
        QWidget *viewport = w->view()->viewport();
        const double scale = w->view()->zoom() * 96.0 / 72.0;
        QRectF pic;
        QVERIFY(w->view()->pictureRect(at, &pic));
        drag(viewport, pic.center().toPoint(), pic.center().toPoint() + QPoint(80, 60));   // (a place of its own on the page)
        settle(w.get());
        const double left = info().left, top = info().top;
        QVERIFY(info().placeIsOffset);
        QVERIFY(w->view()->pictureRect(at, &pic));
        const QPoint from = pic.center().toPoint();
        QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(viewport, from + QPoint(30, 20));
        QScrollBar *bar = w->view()->verticalScrollBar();
        QVERIFY(bar->maximum() > 100);
        bar->setValue(bar->value() + 100);
        QTest::mouseMove(viewport, from + QPoint(50, 40));
        QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, from + QPoint(50, 40));
        settle(w.get());
        QVERIFY2(std::abs(info().left - (left + 50 / scale)) < 1 && std::abs(info().top - (top + 40 / scale)) < 1,
                 qPrintable(QStringLiteral("%1,%2 from %3,%4 by %5,%6").arg(info().left).arg(info().top).arg(left).arg(top).arg(50 / scale).arg(40 / scale)));
        // Undo in the middle of a drag: the drag is over, and what it would have done is not done.
        QVERIFY(w->view()->pictureRect(at, &pic));
        const QPoint start = pic.center().toPoint();
        QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(viewport, start + QPoint(40, 40));
        w->refreshNow();
        w->act(QStringLiteral("edit.undo"))->trigger();
        const QString afterUndo = zipDigest(w->document()->toDocx());
        QTest::mouseMove(viewport, start + QPoint(70, 70));
        QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, start + QPoint(70, 70));
        settle(w.get());
        QCOMPARE(zipDigest(w->document()->toDocx()), afterUndo);
    }

    // The pointer moving over a picture that is selected does not work out where its handles are every time.
    void thePointerOverASelectedPictureDoesNotMeasureItEachTime()
    {
        std::unique_ptr<WriteWindow> w(windowWithAFloatingPicture(pngFile(160, 80)));
        QVERIFY(w->view()->selectedPicture() >= 0);
        QRectF pic;
        QVERIFY(w->view()->pictureRect(w->view()->selectedPicture(), &pic));
        QWidget *viewport = w->view()->viewport();
        QTest::mouseMove(viewport, pic.center().toPoint());   // (the first look)
        const qint64 before = write::PageView::pictureRectsComputedForTest();
        for (int i = 0; i < 200; ++i) QTest::mouseMove(viewport, QPoint(int(pic.left()) - 20 + i, int(pic.top()) + i / 2));
        QVERIFY2(write::PageView::pictureRectsComputedForTest() - before <= 4, qPrintable(QString::number(write::PageView::pictureRectsComputedForTest() - before)));
        // A change of the picture is seen: the handle is where the picture is now.
        const QPointF was = pic.bottomRight();
        QPointF corner;
        QVERIFY(w->view()->pictureHandlePoint(write::PageView::PictureHandle::BottomRight, &corner));
        QCOMPARE(corner, was);
        w->view()->changeSelectedPicture([](write::WriteDoc &d, int position) { return write::setPictureSize(d, position, 60, 30); });
        settle(w.get());
        QVERIFY(w->view()->pictureHandlePoint(write::PageView::PictureHandle::BottomRight, &corner));
        QVERIFY(std::abs(corner.x() - (pic.left() + 60 * w->view()->zoom() * 96 / 72)) < 2);
    }

#ifdef Q_OS_UNIX
    // A name that is a pipe or a file that never ends is not read: the command says so and returns.
    void aPictureNameThatIsAPipeIsRefusedWithoutWaiting()
    {
        std::unique_ptr<WriteWindow> w(launchBlank());
        typeInto(w->view(), QStringLiteral("text"));
        const QString fifo = tempFile(QStringLiteral("pipe.png"));
        QFile::remove(fifo);
        QVERIFY(::mkfifo(QFile::encodeName(fifo).constData(), 0600) == 0);
        w->setPictureChooser([fifo] { return fifo; });
        w->act(QStringLiteral("insert.picture"))->trigger();
        QCOMPARE(w->document()->story()->toPlainText(), QStringLiteral("text"));
        QVERIFY(!w->statusBar()->currentMessage().isEmpty());
    }
#endif

    // The handle rectangle of another document is not the cached one, though the text, the picture, and the place are the same.
    void theHandleRectangleIsWorkedOutAgainForAnotherDocument()
    {
        std::unique_ptr<WriteWindow> w(windowWithAFloatingPicture(pngFile(160, 80)));
        const int at = w->view()->selectedPicture();
        QVERIFY(at >= 0);
        QRectF r;
        QVERIFY(w->view()->pictureRect(at, &r));
        const qint64 before = write::PageView::pictureRectsComputedForTest();
        QVERIFY(w->view()->pictureRect(at, &r));
        QCOMPARE(write::PageView::pictureRectsComputedForTest(), before);   // (the same document: the cached one)
        w->setDocument(write::WriteDoc::fromDocx(w->document()->toDocx()), QString());
        w->view()->selectPicture(at);
        settle(w.get());
        QRectF again;
        QVERIFY(w->view()->pictureRect(at, &again));
        QVERIFY(write::PageView::pictureRectsComputedForTest() > before);
    }

    // Every tab of the ribbon, at two window widths: nothing cut, overlapping, or sticking out of its group.
    void ribbonLayout()
    {
        const QStringList fails = checkRibbonLayout(m_app);
        qInfo("ribbon layout: %lld failures", qint64(fails.size()));
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }

    // Screen reader basics: every control of the window, of each ribbon tab, and of every dialog a command opens has a name a screen reader can read.
    void screenReaderNames()
    {
        int total = 0;
        m_app.resetsPerWindow = 40;   // (its dialogs and panes stay as children of the window: after a few commands every walk of the window is slow)
        m_app.reset = [this](AppWindow *w, bool fromFile) { putBack(w, fromFile); };
        const QStringList fails = checkAccessibleNames(m_app, &total);
        m_app.reset = nullptr;
        m_app.resetsPerWindow = 0;
        qInfo("screen reader names: %d controls without a name", total);
        QVERIFY2(fails.isEmpty(), qPrintable(QString::number(total) + QStringLiteral(" controls without a name:\n") + fails.join('\n')));
    }

    // The tabs of the ribbon made as they are first shown (as the program does at its start) look and hold what they do when all are made at once.
    void ribbonTabsMadeLate()
    {
        const QStringList fails = checkLazyRibbon(m_app);
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }

    // Every command's picture draws something: a command named for a picture the program does not have shows only its word.
    void everyCommandPictureDraws()
    {
        const QStringList fails = checkCommandIcons(m_app);
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }

    // ---- 3. every command
    // The commands of wave D: Create Style, Modify Style, Update Style, Copy Formatting, Copy and Paste Format, Go To, and the Styles pane. Each is one step that undoes to the bytes before it,
    // and the style made saves and opens the same.
    void theStyleCommandsFormatPainterAndGoToOfTheWindowChangeTheDocumentUndoAndSaveAndOpenTheSame()
    {
        std::unique_ptr<WriteWindow> w(launchBlank());
        typeInto(w->view(), QStringLiteral("Alpha beta gamma\nSecond paragraph\nThird one"));
        settle(w.get());
        write::WriteDoc &doc = *w->document();
        auto select = [&](int from, int to) {
            QTextCursor c(doc.story());
            c.setPosition(from);
            c.setPosition(to, QTextCursor::KeepAnchor);
            w->view()->setCursor(c);
            settle(w.get());
        };
        // Create Style from the first paragraph, bold and centered.
        select(0, 16);
        w->act(QStringLiteral("fmt.bold"))->trigger();
        w->act(QStringLiteral("fmt.alignCenter"))->trigger();
        settle(w.get());
        const QString plainDigest = zipDigest(doc.toDocx());
        answer([](QDialog *d) { d->findChild<QLineEdit *>(QStringLiteral("styleName"))->setText(QStringLiteral("Pulled words")); });
        w->act(QStringLiteral("style.new"))->trigger();
        settle(w.get());
        QVERIFY(doc.styleSheet().find(QStringLiteral("Pulledwords")));
        QCOMPARE(doc.story()->begin().blockFormat().stringProperty(tp::StyleName), QStringLiteral("Pulledwords"));
        const QByteArray saved = doc.toDocx();
        QString error;
        QStringList notes;
        auto back = write::WriteDoc::fromDocx(saved, &error);
        QVERIFY2(back, qPrintable(error));
        QVERIFY(back->styleSheet().find(QStringLiteral("Pulledwords")));
        QCOMPARE(back->story()->begin().blockFormat().stringProperty(tp::StyleName), QStringLiteral("Pulledwords"));
        w->act(QStringLiteral("edit.undo"))->trigger();
        settle(w.get());
        QCOMPARE(zipDigest(doc.toDocx()), plainDigest);
        w->act(QStringLiteral("edit.redo"))->trigger();
        settle(w.get());
        QCOMPARE(zipDigest(doc.toDocx()), zipDigest(saved));
        // Modify Style, then Update Style to Match Selection (a size given by hand to the second paragraph's words).
        const QString madeDigest = zipDigest(doc.toDocx());
        select(0, 0);
        answer([](QDialog *d) { d->findChild<QComboBox *>(QStringLiteral("styleSize"))->setEditText(QStringLiteral("24")); });
        w->act(QStringLiteral("style.modify"))->trigger();
        settle(w.get());
        QCOMPARE(doc.styleSheet().find(QStringLiteral("Pulledwords"))->rPr.size, std::optional<int>(48));
        w->act(QStringLiteral("edit.undo"))->trigger();
        settle(w.get());
        QCOMPARE(zipDigest(doc.toDocx()), madeDigest);
        select(17, 23);
        w->act(QStringLiteral("fmt.italic"))->trigger();
        settle(w.get());
        const QString italicDigest = zipDigest(doc.toDocx());
        w->act(QStringLiteral("style.update"))->trigger();
        settle(w.get());
        QCOMPARE(doc.styleSheet().find(QStringLiteral("Normal")) ? doc.styleSheet().find(QStringLiteral("Normal"))->rPr.italic : std::optional<bool>(), std::optional<bool>(true));
        w->act(QStringLiteral("edit.undo"))->trigger();
        settle(w.get());
        QCOMPARE(zipDigest(doc.toDocx()), italicDigest);
        // Copy Format and Paste Format by their commands, then the painter by its command and a selection made with the mouse.
        select(0, 5);
        w->act(QStringLiteral("edit.copyFormat"))->trigger();
        select(24, 30);
        const QString beforePaste = zipDigest(doc.toDocx());
        w->act(QStringLiteral("edit.pasteFormat"))->trigger();
        settle(w.get());
        QVERIFY(zipDigest(doc.toDocx()) != beforePaste);
        w->act(QStringLiteral("edit.undo"))->trigger();
        settle(w.get());
        QCOMPARE(zipDigest(doc.toDocx()), beforePaste);
        select(0, 5);
        w->act(QStringLiteral("edit.formatPainter"))->trigger();
        QCOMPARE(asWrite(w.get())->painterMode(), WriteWindow::PainterMode::Once);
        QTest::keyClick(w->view(), Qt::Key_Escape);
        QCOMPARE(asWrite(w.get())->painterMode(), WriteWindow::PainterMode::Off);
        // Go To a page, and a place that is not there.
        select(30, 30);
        answer([](QDialog *d) {
            d->findChild<QListWidget *>(QStringLiteral("goToKinds"))->setCurrentRow(2);   // Line
            d->findChild<QLineEdit *>(QStringLiteral("goToWhat"))->setText(QStringLiteral("2"));
        });
        const QString beforeGo = zipDigest(doc.toDocx());
        w->act(QStringLiteral("edit.goTo"))->trigger();
        settle(w.get());
        QCOMPARE(w->view()->cursor().position(), 17);   // (the second paragraph's line)
        QCOMPARE(zipDigest(doc.toDocx()), beforeGo);
        // The Styles pane lists the style made.
        w->act(QStringLiteral("style.pane"))->trigger();
        settle(w.get());
        QVERIFY(asWrite(w.get())->stylesPane());
        QVERIFY(asWrite(w.get())->stylesPane()->rowOf(QStringLiteral("p:Pulledwords")) >= 0);
    }

    void everyCommandOnABlankDocument()
    {
        QStringList report;
        const QStringList fails = runEveryAction(m_app, false, &report);
        qInfo("%s", qPrintable(report.last()));
        if (qEnvironmentVariableIsSet("JP_CHECKS_REPORT")) qInfo("%s", qPrintable(report.join('\n')));
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }

    void everyCommandOnADocumentFromAFile()
    {
        QStringList report;
        const QStringList fails = runEveryAction(m_app, true, &report);
        qInfo("%s", qPrintable(report.last()));
        if (qEnvironmentVariableIsSet("JP_CHECKS_REPORT")) qInfo("%s", qPrintable(report.join('\n')));
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }
    // The commands that no test could enable in either state are named, each with the reason, and no more of them than the list says.
    void commandsNeverRun()
    {
        QStringList report;
        const QStringList fails = checkNeverRun(m_app, &report);
        qInfo("%s", qPrintable(report.first()));
        if (qEnvironmentVariableIsSet("JP_CHECKS_REPORT")) qInfo("%s", qPrintable(report.join('\n')));
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }
};

JP_TEST_CLASS(WriteAppChecks)
#include "tst_appchecks_write.moc"
