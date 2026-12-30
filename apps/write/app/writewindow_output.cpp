// Printing and exporting from JeffWrite's window: Export to PDF, and the printing the File screen's Print page asks for.

#include "app/grayboxes.h"
#include "app/printerpapers.h"
#include "app/writewindow.h"
#include "office/macroparts.h"
#include "app/papertray.h"
#include "app/printsides.h"
#include "app/pdfproperties.h"
#include "app/printpage.h"
#include "app/settings.h"
#include "app/reviewpane.h"
#include "core/commentops.h"
#include "core/labelops.h"
#include "core/shrinkops.h"

#include "app/filedialogs.h"
#include "app/pageoutput.h"
#include "app/pagepaint.h"
#include "app/pdfprotection.h"
#include "app/writetags.h"
#include "core/booklet.h"
#include "io/pdftags.h"
#include "io/pdftransparency.h"
#include "core/editops.h"
#include "core/fieldops.h"
#include "core/epubexport.h"
#include "app/pageview.h"
#include "core/appinfo.h"
#include "app/emailops.h"
#include "core/pdfbookmarks.h"
#include "core/printing.h"
#include "app/privacy.h"
#include "odt/odt.h"
#include "office/officecrypt.h"
#include "office/privacy.h"
#include "office/packageprops.h"

#include <QApplication>
#include <QBuffer>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QPageLayout>
#include <QProgressDialog>
#include <QUuid>
#include <QPageSize>
#include <QPdfWriter>
#include <QScopeGuard>
#include <QPainter>
#include <QPrinter>
#include <QSaveFile>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QLabel>
#include <QVBoxLayout>
#include <QStandardPaths>
#include <algorithm>
#include <limits>
#include <QStatusBar>
#include <QTemporaryFile>
#include <memory>
#include "app/plaintext.h"

namespace jp {

namespace {
// Hidden text shown on the screen, the web view, and the paragraphs that collapsed headings hide are laid out without for the paper and the file (every paragraph is there), and as they were after.
// What a job prints besides the text is set for as long as this lives (and put back after): hidden text as the job says, and the markup as the screen shows it or not at all (core/printing.h).
struct HiddenTextOff {
    explicit HiddenTextOff(write::WriteDoc *doc, write::PageView *view = nullptr, const WriteOutputOptions *options = nullptr, bool paper = true)
        : m_doc(doc), m_view(view), m_was(doc && doc->showsHiddenText()), m_revisionView(doc ? doc->revisionView() : 0), m_marks(view ? view->reviewMarks() : write::PageView::ReviewMarks()),
          m_codesAll(doc && doc->allFieldCodesShown()), m_codeIds(doc ? doc->shownFieldCodes() : QSet<int>())
    {
        if (!doc) return;
        // (every field's code, or every field's result: the view of the fields is the job's; the document itself is not changed)
        if (options && options->fieldCodes.has_value() && (*options->fieldCodes != m_codesAll || !m_codeIds.isEmpty())) m_doc->setFieldCodes(*options->fieldCodes, {});
        const bool hidden = options ? options->hidden : false;
        if (m_was != hidden && (paper || options)) m_doc->setShowHiddenText(hidden);
        if (options && !options->markup) {
            m_doc->setRevisionView(write::printRevisionView(false, m_revisionView));
            if (m_view) m_view->setReviewMarks(write::PageView::ReviewMarks());
        }
        if (paper) m_print = std::make_unique<write::WriteDoc::PrintLayout>(*doc);
    }
    ~HiddenTextOff()
    {
        m_print.reset();
        if (!m_doc) return;
        if (m_doc->allFieldCodesShown() != m_codesAll || m_doc->shownFieldCodes() != m_codeIds) m_doc->setFieldCodes(m_codesAll, m_codeIds);
        if (m_doc->revisionView() != m_revisionView) m_doc->setRevisionView(m_revisionView);
        if (m_view && !(m_view->reviewMarks() == m_marks)) m_view->setReviewMarks(m_marks);
        if (m_doc->showsHiddenText() != m_was) m_doc->setShowHiddenText(m_was);
    }
    write::WriteDoc *m_doc;
    write::PageView *m_view;
    bool m_was;
    int m_revisionView;
    write::PageView::ReviewMarks m_marks;
    bool m_codesAll;
    QSet<int> m_codeIds;
    std::unique_ptr<write::WriteDoc::PrintLayout> m_print;   // (Web Layout and collapsed headings are for the screen too)
};
} // namespace

namespace {
// What a printer or a PDF shows of a header that is being edited is what the pages have: its fields that show a heading's text are worked out for each page, as they are for any header.
struct EditedStoryHeld {
    flow::Paginator &pager;
    const QTextDocument *story;
    EditedStoryHeld(flow::Paginator &p, const QTextDocument *s) : pager(p), story(s) { pager.setEditedStory(nullptr); }
    ~EditedStoryHeld() { pager.setEditedStory(story); }
};

// Book fold: the pages in booklet order, two to a side (a side is a sheet of the printer's: the left page, then the right; -1 is a blank), in booklets of `perBooklet` pages (0: one).
QVector<int> bookFoldPages(const QVector<int> &pages, int perBooklet)
{
    QVector<int> out;
    for (const QVector<int> &side : jp::bookletOrder(int(pages.size()), perBooklet))
        for (int i : side) out << (i < 0 ? -1 : pages[i]);
    return out;
}
} // namespace

write::PrintLook WriteWindow::printLook(const WriteOutputOptions &options, const write::WriteDoc &source) const
{
    write::PrintLook look;
    look.markup = options.markup;
    look.hidden = options.hidden;
    look.background = options.background;
    look.drawings = options.drawings;
    look.flatten = options.pdfArchive;
    // (the marks are the window's: what its page view shows, for the document it holds)
    if (options.markup && m_doc.get() == &source) {
        const write::PageView::ReviewMarks shown = m_view->reviewMarks();
        look.marks = {shown.changeBars, shown.formatBars, shown.comments, shown.deletions, shown.carets};
    }
    return look;
}

// The pages of the printed view: counted once for each choice of markup and hidden text, and kept until a choice, the text, the caret, or the way the changes are shown changes.
WriteWindow::PrintedView &WriteWindow::printedView(const WriteOutputOptions &options)
{
    const write::PageView::ReviewMarks marks = m_view->reviewMarks();
    QString key = QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9|%10|%11|%12").arg(quintptr(m_doc.get())).arg(m_doc ? m_doc->story()->revision() : -1).arg(options.markup + 2 * options.markupList).arg(options.hidden)
                            .arg(m_doc ? m_doc->revisionView() : 0).arg(marks.changeBars + 2 * marks.formatBars + 4 * marks.comments + 8 * marks.deletions + 16 * marks.carets)
                            .arg(m_doc && m_doc->showsHiddenText()).arg(m_view->cursor().position()).arg(m_view->currentPage())
                            .arg(options.fieldCodes.has_value() ? int(*options.fieldCodes) : 2 + (m_doc && m_doc->allFieldCodesShown())).arg(options.drawings).arg(m_doc ? m_doc->shownFieldCodes().size() : 0);
    // (the properties page: asked for or not, and the properties it would list, which a change of them does not show in the text's revision)
    if (options.docProperties && m_doc) {
        const office::PackageProps props = m_doc->packageProps();
        key += QStringLiteral("|P%1").arg(qHash(QStringList{displayName(), props.title, props.subject, props.creator, props.keywords, props.comments, props.lastModifiedBy, props.created.toString(Qt::ISODate), props.modified.toString(Qt::ISODate)}.join(QLatin1Char('\x1f'))));
    }
    if (m_printedView.key == key || !m_doc) return m_printedView;
    ++m_printedLayouts;
    m_printedView = PrintedView();
    HiddenTextOff held(m_doc.get(), m_view, &options);
    m_view->paginateAll();
    PrintedView &v = m_printedView;
    v.count = m_view->pageCount();
    v.current = std::clamp(m_view->currentPage(), 0, std::max(0, v.count - 1));
    for (int i = 0; i < v.count; ++i) {
        v.sections << m_doc->pager().page(i).start.section;
        v.sizes << m_doc->pager().page(i).size;
    }
    v.own = v.count;
    const bool whole = options.range != WriteOutputOptions::Range::Selection;
    // The list of the markup is printed in place of the document's pages (the page numbers in it are the document's): its pages are the tail, and none of the document's own are.
    if (options.markupList && whole) {
        v.tail = markupListPages();
        v.count = v.own = v.current = 0;
        v.sections.clear();
        v.sizes.clear();
    }
    // The page or pages of the properties come after the document's own (or after the list): they are counted, sized, and drawn like the others.
    if (options.docProperties && whole) v.tail = propertiesPages(std::max(1, m_view->pageCount()), v.tail);
    if (v.tail) {
        for (int i = 0, n = v.tail->pager().pageCount(); i < n; ++i) {
            v.sections << -1;
            v.sizes << v.tail->pager().page(i).size;
            ++v.count;
        }
    }
    // (the key of the view as the live window has it, which is what the next ask comes with)
    v.key = key;
    return v;
}

// A document for the pages that follow (or replace) the document's own: the first section's paper and margins, the document's default font, and no header or footer.
std::shared_ptr<write::WriteDoc> WriteWindow::blankTail()
{
    if (!m_doc) return nullptr;
    auto tail = write::WriteDoc::blank();
    if (!tail) return nullptr;
    const office::wml::SectionProps first = m_doc->sectionProps(0);
    office::wml::SectionProps props = tail->sectionProps(0);
    props.pageW = first.pageW;
    props.pageH = first.pageH;
    props.orient = first.orient;
    props.top = first.top;
    props.bottom = first.bottom;
    props.left = first.left;
    props.right = first.right;
    props.gutter = 0;
    tail->setSectionProps(0, props);
    tail->putFontParts(m_doc->fontParts());
    return tail;
}

// The page or pages that list the document's properties: its name for a heading, then each property that has a value, with the labels the Info page has. Plain text in the
// document's own default font, on paper of the first section's size; no header or footer, no page number. With `after`, they are added to those pages, from a new page.
std::shared_ptr<write::WriteDoc> WriteWindow::propertiesPages(int ownPages, std::shared_ptr<write::WriteDoc> after)
{
    if (!m_doc) return nullptr;
    auto tail = after ? after : blankTail();
    if (!tail) return nullptr;
    const office::PackageProps p = m_doc->packageProps();
    auto date = [](const QDateTime &d) { return d.isValid() ? QLocale().toString(d.toLocalTime(), QStringLiteral("MMM d, yyyy h:mm AP")) : QString(); };
    const write::WriteDoc::TextCounts counts = m_doc->textCounts();
    const QVector<QPair<QString, QString>> rows = {
        {QCoreApplication::translate("jp::InfoPage", "Title"), p.title}, {QCoreApplication::translate("jp::InfoPage", "Subject"), p.subject}, {QCoreApplication::translate("jp::InfoPage", "Author"), p.creator}, {QCoreApplication::translate("jp::InfoPage", "Keywords"), p.keywords}, {QCoreApplication::translate("jp::InfoPage", "Comments"), p.comments},
        {QCoreApplication::translate("jp::InfoPage", "Created"), date(p.created)}, {QCoreApplication::translate("jp::InfoPage", "Last modified"), date(p.modified)}, {QCoreApplication::translate("jp::InfoPage", "Last modified by"), p.lastModifiedBy},
        {tr("Pages"), QLocale().toString(std::max(1, ownPages))}, {tr("Words"), QLocale().toString(counts.words)}};
    QTextCursor c(tail->story());
    c.movePosition(QTextCursor::End);
    QTextCharFormat bold;
    bold.setFontWeight(QFont::Bold);
    QTextBlockFormat plain = c.blockFormat();
    plain.setPageBreakPolicy(QTextFormat::PageBreak_Auto);
    if (after) {
        QTextBlockFormat fresh = plain;
        fresh.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
        c.insertBlock(fresh);
    }
    c.insertText(displayName(), bold);
    for (const auto &row : rows) {
        if (row.second.trimmed().isEmpty()) continue;
        c.insertBlock(plain);
        c.insertText(row.first + QStringLiteral(": "), bold);
        c.insertText(row.second, QTextCharFormat());
    }
    return tail;
}

// The list of the markup: a heading, then an entry for each tracked change and each comment, in the order they come in the document, each with its page, its kind (the words the
// Reviewing pane has), the person, the date, and the words concerned (cut short when long). Pages are those of the document as it is laid out now (with its markup).
std::shared_ptr<write::WriteDoc> WriteWindow::markupListPages()
{
    if (!m_doc) return nullptr;
    auto tail = blankTail();
    if (!tail) return nullptr;
    struct Entry {
        qint64 place;   // where in the document: a place in the text, or past it for the notes, headers, and footers
        int page;       // from 0; -1 where the entry is not in the text
        QString kind, who, when, words;
    };
    auto cut = [](QString words) {
        constexpr int kMostWords = 160;   // (characters of the words an entry quotes)
        words = words.simplified();
        return words.size() > kMostWords ? words.left(kMostWords).trimmed() + QChar(0x2026) : words;
    };
    auto dateText = [](const QDateTime &d) { return d.isValid() ? QLocale().toString(d.toLocalTime(), QLocale::ShortFormat) : QString(); };
    auto pageAt = [this](int position) { return std::max(0, m_doc->pager().pageOfPosition(position)); };
    QVector<Entry> entries;
    for (const write::StoryRevision &sr : write::documentRevisions(*m_doc, write::kMostMarkupListed + 1)) {
        const write::Revision &r = sr.revision;
        if (r.partner) continue;   // (a move is one entry)
        Entry e{std::numeric_limits<qint64>::max(), -1, revisionKindName(r), r.author, dateText(r.date), cut(write::revisionText(sr.story, r, 200))};
        int at = -1;
        if (sr.container == QLatin1String("body")) at = r.from;
        else if (sr.container.startsWith(QLatin1String("box:"))) at = sr.container.mid(4).toInt();
        if (at >= 0) {
            e.place = at;
            e.page = pageAt(at);
        }
        entries << e;
    }
    for (const write::Comment &cm : write::comments(*m_doc)) {
        if (entries.size() > 2 * write::kMostMarkupListed) break;
        const int at = cm.from >= 0 ? cm.from : cm.reference;
        entries << Entry{at >= 0 ? at : std::numeric_limits<qint64>::max(), at >= 0 ? pageAt(at) : -1, tr("Comment"), cm.author, dateText(cm.date), cut(cm.text)};
    }
    std::stable_sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) { return a.place < b.place; });
    const bool more = entries.size() > write::kMostMarkupListed;
    if (more) entries.resize(write::kMostMarkupListed);
    QTextCursor c(tail->story());
    QTextCharFormat bold;
    bold.setFontWeight(QFont::Bold);
    QTextBlockFormat plain = c.blockFormat();
    c.insertText(tr("List of Markup"), bold);
    if (entries.isEmpty()) {
        c.insertBlock(plain);
        c.insertText(tr("This document has no tracked changes or comments."), QTextCharFormat());
        return tail;
    }
    for (const Entry &e : std::as_const(entries)) {
        c.insertBlock(plain);
        QStringList head;
        if (e.page >= 0) head << tr("Page %1").arg(e.page + 1);
        head << e.kind;
        if (!e.who.isEmpty()) head << e.who;
        if (!e.when.isEmpty()) head << e.when;
        c.insertText(head.join(QStringLiteral(", ")), bold);
        if (!e.words.isEmpty()) {
            c.insertText(QString(QChar::LineSeparator), QTextCharFormat());
            c.insertText(e.words, QTextCharFormat());
        }
    }
    if (more) {
        c.insertBlock(plain);
        c.insertText(tr("The list stops here: more changes and comments were left out."), QTextCharFormat());
    }
    return tail;
}

QVector<int> WriteWindow::outputPages(const WriteOutputOptions &options)
{
    QVector<int> out;
    if (options.pagesGiven) return options.pageList;
    if (!m_doc) return out;
    const PrintedView &printed = printedView(options);
    const int count = printed.count;
    if (options.range == WriteOutputOptions::Range::Selection) {
        // The pages of a copy that holds the selection alone.
        m_selectionDoc = selectionDocument();
        if (!m_selectionDoc) return out;
        for (int i = 0, n = m_selectionDoc->pager().pageCount(); i < n; ++i) out << i;
    } else if (options.range == WriteOutputOptions::Range::Current) {
        out << std::clamp(printed.current, 0, std::max(0, count - 1));
    } else if (options.range == WriteOutputOptions::Range::All) {
        for (int i = 0; i < count; ++i) out << i;
    } else {
        QVector<int> sections;
        sections = printed.sections;
        out = write::parsePageRange(options.pages, count, sections);
    }
    // (the pages whose numbers are odd or even: the page counted from 1 is the page number the person means)
    if (options.sides != WriteOutputOptions::Sides::All) {
        const bool odd = options.sides == WriteOutputOptions::Sides::Odd;
        out.erase(std::remove_if(out.begin(), out.end(), [odd](int index) { return ((index + 1) % 2 == 1) != odd; }), out.end());
    }
    if (options.reverse) std::reverse(out.begin(), out.end());
    return out;
}

std::unique_ptr<write::WriteDoc> WriteWindow::selectionDocument()
{
    if (!m_doc) return nullptr;
    const QTextCursor &c = m_view->cursor();
    if (!c.hasSelection() || c.document() != m_doc->story()) return nullptr;
    const int from = c.selectionStart(), to = c.selectionEnd();
    QString err;
    const QByteArray bytes = m_doc->toDocx(&err);
    if (bytes.isEmpty()) return nullptr;
    auto copy = write::WriteDoc::fromDocx(bytes, &err, nullptr);
    if (!copy) return nullptr;
    // What follows the selection goes first, so that the positions before it stay where they were.
    QTextDocument *story = copy->story();
    const int end = std::max(0, story->characterCount() - 1);
    if (to < end) {
        QTextCursor tail(story);
        tail.setPosition(std::min(to, end));
        tail.setPosition(end, QTextCursor::KeepAnchor);
        write::removeSelection(*copy, tail);
    }
    if (from > 0) {
        QTextCursor head(story);
        head.setPosition(0);
        head.setPosition(std::min(from, std::max(0, story->characterCount() - 1)), QTextCursor::KeepAnchor);
        write::removeSelection(*copy, head);
    }
    return copy;
}

namespace {

// Whether the pages of a print are put on sheets together (several to a sheet, scaled to a paper, or a sheet turned): a page is then not turned for the way it is fed.
bool sheetsShared(const WriteOutputOptions &options, bool bookFold)
{
    return bookFold || options.perSheet > 1 || (options.scaleTo.width() > 0 && options.scaleTo.height() > 0) || options.turn != PrintTurn::AsSet;
}

} // namespace

int WriteWindow::outputPageTurn(const WriteOutputOptions &options, int index)
{
    if (!m_doc || sheetsShared(options, m_doc->bookFold() && options.range != WriteOutputOptions::Range::Selection)) return 0;
    QVector<int> sections;
    write::WriteDoc *doc = m_doc.get();
    if (options.range == WriteOutputOptions::Range::Selection) {
        if (!m_selectionDoc) return 0;
        doc = m_selectionDoc.get();
        for (int i = 0, n = doc->pager().pageCount(); i < n; ++i) sections << doc->pager().page(i).start.section;
    } else {
        sections = printedView(options).sections;
    }
    if (index < 0 || index >= sections.size()) return 0;
    return write::mail::envelopeTurns(*doc, sections).value(sections[index], 0);
}

bool WriteWindow::outputLeavesEnvelopeUnturned(const WriteOutputOptions &options)
{
    if (!m_doc || !sheetsShared(options, m_doc->bookFold() && options.range != WriteOutputOptions::Range::Selection)) return false;
    if (options.range == WriteOutputOptions::Range::Selection) return false;
    return !write::mail::envelopeTurns(*m_doc, printedView(options).sections).isEmpty();
}

QSizeF WriteWindow::outputPageSize(const WriteOutputOptions &options, int index)
{
    QSizeF size;
    if (options.range == WriteOutputOptions::Range::Selection && m_selectionDoc) size = m_selectionDoc->pager().page(index).size;
    else if (m_doc) size = printedView(options).sizes.value(index);
    if (outputPageTurn(options, index) % 180 != 0) size.transpose();   // (an envelope fed sideways: its sheet has the sides exchanged)
    return turnedSheet(size, options.turn);   // (the sheet: the page's own size unless the paper is turned)
}

QImage WriteWindow::outputPageImage(const WriteOutputOptions &options, int index, int width)
{
    // The page as it comes out: on a sheet that is turned (the page scaled to fit it), and gray when that is asked for.
    const bool ofSelection = options.range == WriteOutputOptions::Range::Selection;
    // (a page the printed view does not have is no picture)
    if (!ofSelection && (!m_doc || index < 0 || index >= printedView(options).count)) return QImage();
    const QSizeF page = ofSelection && m_selectionDoc ? m_selectionDoc->pager().page(index).size
                        : m_doc ? printedView(options).sizes.value(index) : QSizeF();
    const QSizeF sheet = turnedSheet(page, options.turn);
    const bool turned = sheet != page;
    // (an envelope fed another way: the page is drawn upright and the picture turned, so the sheet is the page's with its sides exchanged for 90 and 270)
    const int feed = outputPageTurn(options, index);
    const bool sideways = feed % 180 != 0 && page.width() > 0 && page.height() > 0;
    double fit = 1;
    if (turned && page.width() > 0 && page.height() > 0) fit = std::min(sheet.width() / page.width(), sheet.height() / page.height());
    const int pageWidth = turned && sheet.width() > 0 ? std::max(1, int(std::lround(width * fit * page.width() / sheet.width()))) : sideways ? std::max(1, int(std::lround(width * page.width() / page.height()))) : width;
    QImage image;
    if (!ofSelection) {
        // (the page as the print will have it: its markup, its hidden text; laid out and drawn once, and kept)
        PrintedView &printed = printedView(options);
        const QPair<int, int> at(index, pageWidth);
        if (!printed.images.contains(at) && index >= printed.own && printed.tail) {
            ++m_printedLayouts;
            const auto materialized = printed.tail->pager().materialize(index - printed.own);
            if (materialized && materialized->size.width() > 0) {
                QImage made(pageWidth, std::max(1, int(std::lround(pageWidth * materialized->size.height() / materialized->size.width()))), QImage::Format_RGB32);
                made.fill(Qt::white);
                QPainter p(&made);
                p.setRenderHint(QPainter::Antialiasing);
                p.scale(pageWidth / materialized->size.width(), pageWidth / materialized->size.width());
                LayoutCache cache;
                write::paintPage(&p, *materialized, &cache, write::PageDrawing());
                p.end();
                printed.images.insert(at, made);
            }
        } else if (!printed.images.contains(at)) {
            ++m_printedLayouts;
            HiddenTextOff held(m_doc.get(), m_view, &options, false);
            printed.images.insert(at, m_view->pageImage(index, pageWidth, options.drawings));
        }
        image = printed.images.value(at);
    } else if (m_selectionDoc) {
        const auto materialized = m_selectionDoc->pager().materialize(index);
        if (materialized && materialized->size.width() > 0) {
            image = QImage(pageWidth, std::max(1, int(std::lround(pageWidth * materialized->size.height() / materialized->size.width()))), QImage::Format_RGB32);
            image.fill(Qt::white);
            QPainter p(&image);
            p.setRenderHint(QPainter::Antialiasing);
            p.scale(pageWidth / materialized->size.width(), pageWidth / materialized->size.width());
            LayoutCache cache;
            write::paintPage(&p, *materialized, &cache, write::PageDrawing());
        }
    }
    if (image.isNull()) return image;
    if (feed != 0) image = image.transformed(QTransform().rotate(feed));
    if (turned) {
        QImage onSheet(width, std::max(1, int(std::lround(width * sheet.height() / sheet.width()))), QImage::Format_RGB32);
        onSheet.fill(Qt::white);
        QPainter p(&onSheet);
        p.drawImage((onSheet.width() - image.width()) / 2, (onSheet.height() - image.height()) / 2, image);
        image = onSheet;
    }
    if (options.grayscale) image = image.convertToFormat(QImage::Format_Grayscale8).convertToFormat(QImage::Format_RGB32);
    return image;
}

QString WriteWindow::pdfPathToWrite(const QString &title)
{
    const QString dir = m_path.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) : QFileInfo(m_path).absolutePath();
    const QString filter = tr("PDF (*.pdf)");
    const QString suggested = dir + QLatin1Char('/') + displayName() + QStringLiteral(".pdf");
    QString path = m_pathChooser ? m_pathChooser(suggested, filter) : askSavePath(this, title, suggested, filter);
    if (!path.isEmpty() && QFileInfo(path).suffix().compare(QLatin1String("pdf"), Qt::CaseInsensitive) != 0) path += QStringLiteral(".pdf");
    return path;
}

QByteArray WriteWindow::pdfBytes(const QVector<int> &pages, QString *error, bool archive)
{
    WriteOutputOptions options;
    options.pdfArchive = archive;
    return pdfBytes(pages, error, options);
}

QByteArray WriteWindow::pdfBytes(const QVector<int> &pages, QString *error, const WriteOutputOptions &options, QString *notTagged)
{
    if (!m_doc || pages.isEmpty()) {
        if (error) *error = tr("The pages can't be made.");
        return {};
    }
    HiddenTextOff noHidden(m_doc.get(), m_view, &options);
    EditedStoryHeld held(m_doc->pager(), m_view->inHeaderFooter() ? m_view->headerFooterEdit().story : nullptr);
    return pdfSheets(*m_doc, m_view->pageCount(), pages, write::SheetLayout(), false, options, error, notTagged);
}

QByteArray WriteWindow::pdfSheets(write::WriteDoc &source, int sourcePages, const QVector<int> &sheets, const write::SheetLayout &layout, bool grayscale, const WriteOutputOptions &options, QString *error, QString *notTagged)
{
    // The pages are made in memory: the bookmarks from the headings are added to the finished file.
    QBuffer made;
    made.open(QIODevice::WriteOnly);
    bool ok = false;
    // (what the file says of itself is worked out once, so that its information and its metadata agree)
    const PdfInfo info = pdfInfo(options.pdfProperties);
    // (a sheet of several pages is one page of the PDF: its pages are tagged one after the other, in the order they are laid out on it, which is the order they are read in)
    write::WriteTagger tagger;
    const bool tagging = options.pdfTags;
    {
        QPdfWriter pdf(&made);
        pdf.setCreator(appInfo().name);
        // PDF/A-1b: that is the file Qt makes (its output intent names PDF/A-1), so the metadata below names part 1
        if (options.pdfArchive) pdf.setPdfVersion(QPdfWriter::PdfVersion_A1b);
        pdf.setTitle(info.title);
        if (options.pdfProperties || options.pdfArchive) pdf.setDocumentXmpMetadata(pdfInfoXmp(info, options.pdfArchive, 1));
        pdf.setResolution(1200);
        pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
        const write::PrintLook look = printLook(options, source);
        ok = write::paintSheets(source, &pdf, sheets, sourcePages, grayscale, layout, options.pdfMinimum ? 150 : 0, tagging ? &tagger : nullptr, &look);
    }
    if (!ok) {
        if (error) *error = tr("The pages can't be made.");
        return {};
    }
    QByteArray bytes = made.data();
    // PDF/A-1 allows no transparency: what could not be flattened is not made into a file that claims to be one.
    if (options.pdfArchive) {
        const PdfTransparency clear = pdfTransparency(bytes);
        if (clear.refused()) {
            // (a PDF page is a sheet: the document's pages on it are named)
            const QVector<int> sheetOf = write::sheetOfPages(source, sheets, layout);
            if (error) *error = pdfTransparencyRefusal(clear, QStringLiteral("PDF/A"), [&](int pdfPage) {
                QStringList on;
                for (int i = 0; i < sheetOf.size() && i < sheets.size(); ++i)
                    if (sheetOf[i] == pdfPage - 1) on << QString::number(sheets[i] + 1);
                return on.isEmpty() ? QString() : on.size() == 1 ? tr("page %1").arg(on.first()) : tr("pages %1").arg(on.join(QStringLiteral(", ")));
            });
            return {};
        }
    }
    if (tagging) {
        QString language = source.proofingLanguage();
        language.replace(QLatin1Char('_'), QLatin1Char('-'));
        const PdfTagResult result = tagPdf(bytes, tagger.tags(), {language.isEmpty() ? QStringLiteral("en-US") : language, info.title});
        if (result.pdf.isEmpty()) {
            // The marks could not be taken out: the pages are made again, without them.
            WriteOutputOptions again = options;
            again.pdfTags = false;
            if (notTagged) *notTagged = result.why;
            return pdfSheets(source, sourcePages, sheets, layout, grayscale, again, error, nullptr);
        }
        bytes = result.pdf;
        if (!result.tagged && notTagged) *notTagged = result.why;
    }
    if (options.pdfBookmarks) {
        QVector<PdfBookmark> marks = write::headingBookmarks(source, sheets);
        const QVector<int> sheetOf = write::sheetOfPages(source, sheets, layout);
        for (PdfBookmark &m : marks) m.page = m.page >= 0 && m.page < sheetOf.size() ? sheetOf[m.page] : -1;
        bytes = write::addPdfBookmarks(bytes, marks);
    }
    // The links are clickable: over the words on the sheet, where the page's place on its sheet puts them (several pages to a sheet, or scaled to a paper).
    bytes = addPdfLinks(bytes, write::sheetLinks(source, sheets, layout));
    return setPdfInfo(bytes, info);
}

// "Open the PDF after saving": when the system won't open the file, the status bar says so (the file is saved all the same).
void WriteWindow::reportOpening(const QString &path)
{
    if (!openSavedPdf(path)) statusBar()->showMessage(tr("%1 is saved, but your computer would not open it.").arg(QFileInfo(path).fileName()), 8000);
}

PdfInfo WriteWindow::pdfInfo(bool properties) const
{
    // (the document's own properties, as the Info page holds them; with them off, only the program and the date)
    PdfInfo info = properties ? pdfDocumentInfo(m_doc->packageProps(), displayName(), m_personalInfoRemoved) : PdfInfo();
    if (!properties) {
        info.program = appInfo().name;
        info.created = QDateTime::currentDateTimeUtc();
    }
    return info;
}

bool WriteWindow::exportPdf()
{
    return exportPdfPages(WriteOutputOptions());
}

bool WriteWindow::exportPdfAsk()
{
    if (!m_doc) return false;
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("pdfDialog"));
    dialog.setWindowTitle(tr("Export to PDF"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *which = new QComboBox(&dialog);
    which->setObjectName(QStringLiteral("pdfRange"));
    which->addItem(tr("All pages"), int(WriteOutputOptions::Range::All));
    which->addItem(tr("Current page"), int(WriteOutputOptions::Range::Current));
    which->addItem(tr("Pages:"), int(WriteOutputOptions::Range::Pages));
    auto *text = new QLineEdit(&dialog);
    text->setObjectName(QStringLiteral("pdfPages"));
    text->setPlaceholderText(tr("1-3, 5, p2s3"));
    text->setEnabled(false);
    connect(which, &QComboBox::currentIndexChanged, &dialog, [which, text] { text->setEnabled(which->currentData().toInt() == int(WriteOutputOptions::Range::Pages)); });
    auto *form = new QFormLayout;
    form->addRow(tr("Pages to include"), which);
    form->addRow(QString(), text);
    auto *note = new QLabel(tr("Type page numbers and ranges, separated by commas. p2s3 is the second page of section 3, and s3 is all of section 3."), &dialog);
    note->setObjectName(QStringLiteral("pdfPagesHelp"));
    note->setWordWrap(true);
    form->addRow(QString(), note);
    layout->addLayout(form);
    auto *size = new QComboBox(&dialog);
    size->setObjectName(QStringLiteral("pdfSize"));
    size->addItem(tr("Standard (for publishing online and printing)"), false);
    size->addItem(tr("Minimum size (for publishing online)"), true);
    size->setToolTip(tr("Minimum size makes the pictures no finer than 150 pixels to the inch, so that the file is smaller."));
    form->addRow(tr("Optimize for"), size);
    auto *properties = new QCheckBox(tr("Include document properties"), &dialog);
    properties->setObjectName(QStringLiteral("pdfProperties"));
    properties->setChecked(true);
    layout->addWidget(properties);
    auto *bookmarks = new QCheckBox(tr("Create bookmarks from headings"), &dialog);
    bookmarks->setObjectName(QStringLiteral("pdfBookmarks"));
    bookmarks->setChecked(true);
    layout->addWidget(bookmarks);
    auto *tags = new QCheckBox(tr("Document structure tags for accessibility"), &dialog);
    tags->setObjectName(QStringLiteral("pdfTags"));
    tags->setChecked(true);
    tags->setToolTip(tr("Tags the headings, paragraphs, lists, tables, and pictures (with their alternative text), so that a screen reader reads the PDF in order."));
    layout->addWidget(tags);
    auto *archive = new QCheckBox(tr("PDF/A, for keeping for a long time"), &dialog);
    archive->setObjectName(QStringLiteral("pdfArchive"));
    archive->setToolTip(tr("Makes a PDF/A-1b file: every font is in the file, so it looks the same in years."));
    layout->addWidget(archive);
    auto *openAfter = makeOpenPdfBox(&dialog, QStringLiteral("pdfOpenAfter"));
    layout->addWidget(openAfter);
    auto *protect = new jp::PdfProtectionRow(&dialog);
    protect->forbiddenBy({archive}, tr("PDF/A is turned off, because a PDF with a password can't be a PDF/A file."));
    layout->addWidget(protect);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted) return false;
    WriteOutputOptions o;
    const auto wipePasswords = qScopeGuard([&o] { o.pdfProtect.wipe(); });
    o.pdfProtect = protect->protection();
    o.pdfArchive = archive->isChecked() && !o.pdfProtect.isSet();
    o.pdfMinimum = size->currentData().toBool();
    o.pdfProperties = properties->isChecked();
    o.pdfBookmarks = bookmarks->isChecked();
    o.pdfTags = tags->isChecked();
    o.openAfter = openAfter->isChecked();
    o.range = static_cast<WriteOutputOptions::Range>(which->currentData().toInt());
    o.pages = text->text();
    if (o.range == WriteOutputOptions::Range::Pages && outputPages(o).isEmpty()) {
        notice(tr("Export to PDF"), tr("None of those numbers is a page of the document. Type page numbers such as 1-3, 5."), true);
        return false;
    }
    return exportPdfPages(o);
}

bool WriteWindow::exportPdfPages(const WriteOutputOptions &options)
{
    if (!m_doc || !commitShapeText()) return false;
    updateFieldsBeforePrinting();
    HiddenTextOff noHidden(m_doc.get(), m_view, &options);
    EditedStoryHeld held(m_doc->pager(), m_view->inHeaderFooter() ? m_view->headerFooterEdit().story : nullptr);
    const QVector<int> pages = outputPages(options);
    if (pages.isEmpty()) return false;
    const QString path = pdfPathToWrite(tr("Export to PDF"));
    if (path.isEmpty() || !jp::askGrayBoxes(this, write::graphicsTooComplexToDraw(*m_doc), jp::GrayBoxJob::Export)) return false;
    QString err;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    WriteOutputOptions made = options;
    made.pdfArchive = options.pdfArchive && !options.pdfProtect.isSet();
    QString notTagged;
    QByteArray bytes = pdfBytes(pages, &err, made, &notTagged);
    bool ok = !bytes.isEmpty();
    // With a password, the file is written once, encrypted: the plain PDF stays in memory.
    if (ok && options.pdfProtect.isSet()) {
        bytes = jp::encryptPdf(bytes, options.pdfProtect, &err);
        ok = !bytes.isEmpty();
    }
    if (ok) {
        QSaveFile file(path);
        ok = file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
        if (!ok) err = file.errorString();
    }
    QApplication::restoreOverrideCursor();
    if (!ok) {
        jp::plainWarning(this, tr("Export to PDF"), tr("%1 couldn't export \"%2\".\n%3%4").arg(appInfo().name, QFileInfo(path).fileName(), err, saveFailureHint(err)));
        return false;
    }
    statusBar()->showMessage(tr("Exported %1").arg(QFileInfo(path).fileName()) + (notTagged.isEmpty() ? QString() : QLatin1Char(' ') + tr("(not tagged for screen readers: %1)").arg(notTagged)), notTagged.isEmpty() ? 5000 : 8000);
    if (options.openAfter) reportOpening(path);
    return true;
}

bool WriteWindow::exportEmail(EmailWhat what, const jp::PdfProtection &protect)
{
    endSheetEdit();
    if (!m_doc) return false;
    constexpr int kMostPages = 30;   // (the pages of a message are pictures: a long document would make a message no mail program takes)
    const QString name = displayName();
    const office::PackageProps props = m_doc->packageProps();
    const QString subject = props.title.isEmpty() ? name : props.title;
    if (what != EmailWhat::Document && !jp::askGrayBoxes(this, write::graphicsTooComplexToDraw(*m_doc), jp::GrayBoxJob::Export)) return false;
    QString err;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QVector<write::EmailPart> attachments, pictures;
    QString text = tr("The document \"%1\" is attached.").arg(name), html;
    bool ok = true;
    const QVector<int> pages = outputPages(WriteOutputOptions());
    if (what == EmailWhat::Document) {
        // (a document with a macro project is sent with it, as the macro-enabled kind it is saved as)
        const bool macros = m_doc->hadMacros();
        QByteArray bytes = m_doc->toDocx(&err, false, macros);
        if (!bytes.isEmpty()) bytes = office::odt::docxWithoutOdfObjects(bytes);
        // (Options > Save: the names stay out of a file that is sent away)
        QStringList namesProblems;
        if (privacy::removeOnSave() && !bytes.isEmpty()) bytes = office::removePersonalFromPackage(bytes, nullptr, &namesProblems);
        if (!namesProblems.isEmpty()) notice(tr("Email"), privacy::notTakenOutMessage(namesProblems), true);
        // (a document with a password is sent with it)
        if (m_fileProtected && !bytes.isEmpty()) bytes = office::encryptPackage(bytes, m_filePassword);
        ok = !bytes.isEmpty();
        using office::MacroKind;
        using office::MacroProgram;
        attachments.push_back(macros ? write::EmailPart{name + QLatin1Char('.') + office::macroFileEnding(MacroProgram::Document, MacroKind::Plain), office::macroMediaType(MacroProgram::Document, MacroKind::Plain), bytes, QString()}
                                     : write::EmailPart{name + QStringLiteral(".docx"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document"), bytes, QString()});
    } else if (what == EmailWhat::Pdf) {
        QByteArray bytes = pdfBytes(pages, &err, false);
        ok = !bytes.isEmpty();
        // (a PDF with a password is sent with it)
        if (ok && protect.isSet()) {
            bytes = jp::encryptPdf(bytes, protect, &err);
            ok = !bytes.isEmpty();
        }
        attachments.push_back({name + QStringLiteral(".pdf"), QStringLiteral("application/pdf"), bytes, QString()});
        text = tr("The document \"%1\" is attached as a PDF.").arg(name);
    } else {
        html = QStringLiteral("<html><body>");
        const int count = std::min<int>(pages.size(), kMostPages);
        for (int i = 0; i < count && ok; ++i) {
            const QImage image = m_view->pageImage(pages[i], 900);
            QByteArray png;
            QBuffer buffer(&png);
            buffer.open(QIODevice::WriteOnly);
            ok = !image.isNull() && image.save(&buffer, "PNG");
            const QString id = QStringLiteral("page%1").arg(i + 1);
            pictures.push_back({id + QStringLiteral(".png"), QStringLiteral("image/png"), png, id});
            html += QStringLiteral("<p><img src=\"cid:%1\" alt=\"%2\" style=\"max-width:100%\"></p>").arg(id, tr("Page %1").arg(i + 1));
        }
        html += QStringLiteral("</body></html>");
        text = tr("The pages of \"%1\" are shown as pictures in this message.").arg(name);
        if (pages.isEmpty()) ok = false;
        if (!ok && err.isEmpty()) err = tr("The pages can't be made.");
    }
    QApplication::restoreOverrideCursor();
    if (!ok) {
        jp::plainWarning(this, tr("Email"), tr("%1 couldn't make the message.\n%2").arg(appInfo().name, err));
        return false;
    }
    const QString dir = m_path.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) : QFileInfo(m_path).absolutePath();
    const QString filter = tr("Email Message (*.eml)");
    const QString suggested = dir + QLatin1Char('/') + name + QStringLiteral(".eml");
    QString path = m_pathChooser ? m_pathChooser(suggested, filter) : askSavePath(this, tr("Save Email"), suggested, filter);
    if (path.isEmpty()) return false;
    if (QFileInfo(path).suffix().compare(QLatin1String("eml"), Qt::CaseInsensitive) != 0) path += QStringLiteral(".eml");
    const QByteArray message = write::emailMessage(subject, text, attachments, html, pictures);
    QSaveFile file(path);
    if (!(file.open(QIODevice::WriteOnly) && file.write(message) == message.size() && file.commit())) {
        err = file.errorString();
        jp::plainWarning(this, tr("Email"), tr("%1 couldn't save \"%2\".\n%3%4").arg(appInfo().name, QFileInfo(path).fileName(), err, saveFailureHint(err)));
        return false;
    }
    if (what == EmailWhat::Pages && pages.size() > kMostPages) notice(tr("Email"), tr("Only the first %1 pages are in the message. Send the document or a PDF to share all of it.").arg(kMostPages));
    statusBar()->showMessage(tr("Saved %1. Open it in your email program, add who it is for, and send it.").arg(QFileInfo(path).fileName()), 8000);
    return true;
}

bool WriteWindow::exportText(const QString &path, write::TextEncoding encoding, write::LineEnds ends, int codePage, bool lineBreaks)
{
    endSheetEdit();
    if (!m_doc || path.isEmpty()) return false;
    int lost = 0;
    bool pagesCut = false;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const QByteArray bytes = write::plainTextFile(*m_doc, encoding, ends, &lost, codePage, lineBreaks, &pagesCut);
    QApplication::restoreOverrideCursor();
    QSaveFile file(path);
    QString err;
    bool ok = file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
    if (!ok) err = file.errorString();
    if (!ok) {
        jp::plainWarning(this, tr("Save as Plain Text"), tr("%1 couldn't export \"%2\".\n%3%4").arg(appInfo().name, QFileInfo(path).fileName(), err, saveFailureHint(err)));
        return false;
    }
    if (lost > 0) notice(tr("Save as Plain Text"), tr("Some characters couldn't be saved in this encoding (%1 in all). They were saved as question marks.").arg(lost), true);
    if (pagesCut) notice(tr("Save as Plain Text"), tr("Line breaks were put in for the first %1 pages only. The rest of the file has a line break at the end of each paragraph.").arg(write::kMostLinePages), true);
    if (const write::LeftOutOfText left = write::leftOutOfText(*m_doc); left.any()) {
        QStringList names;
        if (left.footnotes) names << tr("footnotes");
        if (left.headersAndFooters) names << tr("headers and footers");
        if (left.textBoxes) names << tr("text boxes");
        if (left.comments) names << tr("comments");
        notice(tr("Save as Plain Text"), tr("The text file has the words of the document's main text only. These are not in it: %1.").arg(QLocale().createSeparatedList(names)), true);
    }
    statusBar()->showMessage(tr("Exported %1").arg(QFileInfo(path).fileName()), 5000);
    return true;
}

bool WriteWindow::exportWeb(const QString &path, bool singleFile)
{
    endSheetEdit();
    if (!m_doc || path.isEmpty()) return false;
    const QString what = singleFile ? tr("Save as Web Page") : tr("Save as Filtered Web Page");
    const office::PackageProps props = m_doc->packageProps();
    const QByteArray bytes = m_doc->toHtml(singleFile, props.title.isEmpty() ? displayName() : props.title, QLocale().bcp47Name());
    QSaveFile file(path);
    QString err;
    const bool ok = !bytes.isEmpty() && file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
    if (!ok) {
        err = bytes.isEmpty() ? tr("The document could not be made into a page.") : file.errorString();
        jp::plainWarning(this, what, tr("%1 couldn't export \"%2\".\n%3%4").arg(appInfo().name, QFileInfo(path).fileName(), err, saveFailureHint(err)));
        return false;
    }
    statusBar()->showMessage(tr("Exported %1").arg(QFileInfo(path).fileName()), 5000);
    return true;
}

bool WriteWindow::exportWebAsk(bool singleFile)
{
    if (!m_doc) return false;
    const QString dir = m_path.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) : QFileInfo(m_path).absolutePath();
    const QString filter = tr("Web Page (*.html *.htm)");
    const QString title = singleFile ? tr("Save as Web Page") : tr("Save as Filtered Web Page");
    const QString suggested = dir + QLatin1Char('/') + displayName() + QStringLiteral(".html");
    QString path = m_pathChooser ? m_pathChooser(suggested, filter) : askSavePath(this, title, suggested, filter);
    if (path.isEmpty()) return false;
    if (QFileInfo(path).suffix().isEmpty()) path += QStringLiteral(".html");
    return exportWeb(path, singleFile);
}

bool WriteWindow::exportEpub(const QString &path, const QString &title, const QString &author, bool cover)
{
    if (!m_doc || path.isEmpty() || !commitShapeText()) return false;
    const QString what = tr("Save as E-book");
    const office::PackageProps props = m_doc->packageProps();
    write::EpubExportOptions options;
    options.title = !title.isEmpty() ? title : props.title.isEmpty() ? displayName() : props.title;
    options.author = author;   // (what the box says: emptied, the book has no author)
    options.cover = cover;
    // The same document is the same book each time it is exported, so a reader keeps its place: the identifier comes from where the document is saved (none yet: a new one each time).
    if (!m_path.isEmpty()) options.identifier = QStringLiteral("urn:uuid:") + QUuid::createUuidV5(QUuid(QStringLiteral("{6ba7b811-9dad-11d1-80b4-00c04fd430c8}")), QFileInfo(m_path).absoluteFilePath().toUtf8()).toString(QUuid::WithoutBraces);
    QProgressDialog progress(tr("Making the e-book..."), tr("Cancel"), 0, 100, this);
    progress.setObjectName(QStringLiteral("epubProgress"));
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(500);
    progress.setValue(0);
    bool cancelled = false;   // (said by the callback: the box forgets it when it is reset)
    options.progress = [&progress, &cancelled](int done, int total) {
        progress.setMaximum(std::max(1, total));
        progress.setValue(done);
        QCoreApplication::processEvents();
        if (progress.wasCanceled()) cancelled = true;
        return !cancelled;
    };
    office::wml::Document snapshot;
    QString err;
    QByteArray bytes;
    if (m_doc->docxSnapshot(&snapshot)) bytes = write::epubFromDocument(snapshot, options, &err);
    progress.reset();
    if (cancelled) return false;   // (cancelled: no warning, no file)
    QSaveFile file(path);
    const bool ok = !bytes.isEmpty() && file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
    if (!ok) {
        if (err.isEmpty()) err = bytes.isEmpty() ? tr("The document could not be made into an e-book.") : file.errorString();
        jp::plainWarning(this, what, tr("%1 couldn't export \"%2\".\n%3%4").arg(appInfo().name, QFileInfo(path).fileName(), err, saveFailureHint(err)));
        return false;
    }
    statusBar()->showMessage(tr("Exported %1").arg(QFileInfo(path).fileName()), 5000);
    return true;
}

bool WriteWindow::exportEpubAsk()
{
    if (!m_doc) return false;
    const office::PackageProps props = m_doc->packageProps();
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("epubDialog"));
    dialog.setWindowTitle(tr("Save as E-book"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *intro = new QLabel(tr("Makes an EPUB book that readers and stores open. Each Heading 1 starts a new chapter, and the contents list Heading 1 to Heading 3."), &dialog);
    intro->setWordWrap(true);
    intro->setTextFormat(Qt::PlainText);
    layout->addWidget(intro);
    auto *form = new QFormLayout;
    auto *title = new QLineEdit(props.title.isEmpty() ? displayName() : props.title, &dialog);
    title->setObjectName(QStringLiteral("epubTitle"));
    form->addRow(tr("Title"), title);
    auto *author = new QLineEdit(m_personalInfoRemoved ? QString() : props.creator, &dialog);
    author->setObjectName(QStringLiteral("epubAuthor"));
    form->addRow(tr("Author"), author);
    layout->addLayout(form);
    auto *cover = new QCheckBox(tr("Use the first picture as the cover"), &dialog);
    cover->setObjectName(QStringLiteral("epubCover"));
    layout->addWidget(cover);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted) return false;
    const QString dir = m_path.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) : QFileInfo(m_path).absolutePath();
    const QString suggested = dir + QLatin1Char('/') + displayName() + QStringLiteral(".epub");
    const QString filter = tr("E-book (*.epub)");
    QString path = m_pathChooser ? m_pathChooser(suggested, filter) : askSavePath(this, tr("Save as E-book"), suggested, filter);
    if (path.isEmpty()) return false;
    if (QFileInfo(path).suffix().isEmpty()) path += QStringLiteral(".epub");
    return exportEpub(path, title->text().trimmed(), author->text().trimmed(), cover->isChecked());
}

QString WriteWindow::emailMacrosNote() const
{
    if (!m_doc || !m_doc->hadMacros()) return QString();
    return tr("The document keeps its macros. It is attached as \"%1\".").arg(displayName() + QLatin1Char('.') + office::macroFileEnding(office::MacroProgram::Document, office::MacroKind::Plain));
}

bool WriteWindow::exportEmailAsk()
{
    if (!m_doc) return false;
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("emailDialog"));
    dialog.setWindowTitle(tr("Make an Email"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *intro = new QLabel(tr("This makes a message file. Nothing is sent. Open the file in your email program, add who it is for, and send it."), &dialog);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    auto *what = new QComboBox(&dialog);
    what->setObjectName(QStringLiteral("emailWhat"));
    what->addItem(tr("The document, as a file"), int(EmailWhat::Document));
    what->addItem(tr("The document, as a PDF"), int(EmailWhat::Pdf));
    what->addItem(tr("The pages, shown in the message"), int(EmailWhat::Pages));
    auto *form = new QFormLayout;
    form->addRow(tr("Put in the message"), what);
    layout->addLayout(form);
    // A password for a PDF (a document as a file keeps its own password).
    auto *protect = new jp::PdfProtectionRow(&dialog);
    // (a file that keeps macros says so before the message is saved: what the attachment is named, and that it holds them)
    auto *macrosNote = new QLabel(emailMacrosNote(), &dialog);
    macrosNote->setObjectName(QStringLiteral("emailMacrosNote"));
    macrosNote->setWordWrap(true);
    macrosNote->setTextFormat(Qt::PlainText);
    layout->addWidget(macrosNote);
    layout->addWidget(protect);
    auto syncProtect = [what, protect, macrosNote] {
        protect->setEnabled(what->currentData().toInt() == int(EmailWhat::Pdf));
        macrosNote->setVisible(what->currentData().toInt() == int(EmailWhat::Document) && !macrosNote->text().isEmpty());
    };
    connect(what, &QComboBox::currentIndexChanged, &dialog, syncProtect);
    syncProtect();
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted) return false;
    const EmailWhat chosen = static_cast<EmailWhat>(what->currentData().toInt());
    jp::PdfProtection locked = chosen == EmailWhat::Pdf ? protect->protection() : jp::PdfProtection();
    const auto wipe = qScopeGuard([&locked] { locked.wipe(); });
    return exportEmail(chosen, locked);
}

bool WriteWindow::askTextForm(const QString &title, const QString &intro, write::TextForm *form, const QByteArray *sample)
{
    if (m_textFormChooser) return m_textFormChooser(form, sample);
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("textExportDialog"));
    dialog.setWindowTitle(title);
    auto *layout = new QVBoxLayout(&dialog);
    auto *text = new QLabel(intro, &dialog);
    text->setWordWrap(true);
    text->setTextFormat(Qt::PlainText);
    text->setMinimumWidth(420);
    layout->addWidget(text);
    auto *rows = new QFormLayout;
    auto *encoding = new QComboBox(&dialog);
    encoding->setObjectName(QStringLiteral("textEncoding"));
    encoding->setAccessibleName(tr("Text encoding"));
    // (the data: a code page's number, or the minus of the encoding's number plus one)
    auto add = [&](const QString &label, write::TextEncoding e) { encoding->addItem(label, -(int(e) + 1)); };
    add(tr("Unicode (UTF-8)"), write::TextEncoding::Utf8);
    add(tr("Unicode (UTF-8 with mark)"), write::TextEncoding::Utf8WithMark);
    add(tr("Unicode (UTF-16, little end first)"), write::TextEncoding::Utf16);
    add(tr("Unicode (UTF-16, big end first)"), write::TextEncoding::Utf16Be);
    add(tr("Western European (ISO 8859-1)"), write::TextEncoding::Latin1);
    add(tr("US ASCII"), write::TextEncoding::Ascii);
    for (const write::TextCodePage &page : write::textCodePages())
        if (page.number != 28591 && (sample || write::canWriteCodePage(page.number))) encoding->addItem(QCoreApplication::translate("jp::write::TextFile", page.label), page.number);
    encoding->setCurrentIndex(std::max(0, encoding->findData(form->encoding == write::TextEncoding::CodePage ? form->codePage : -(int(form->encoding) + 1))));
    rows->addRow(tr("Encoding"), encoding);
    auto *ends = new QComboBox(&dialog);
    ends->setObjectName(QStringLiteral("textLineEnds"));
    ends->setAccessibleName(tr("Line ends"));
    ends->addItem(tr("Windows (CR LF)"), int(write::LineEnds::Windows));
    ends->addItem(tr("macOS and Linux (LF)"), int(write::LineEnds::Unix));
    ends->addItem(tr("Older Mac (CR)"), int(write::LineEnds::ClassicMac));
    ends->setCurrentIndex(std::max(0, ends->findData(int(form->ends))));
    rows->addRow(tr("Line ends"), ends);
    // (a file being opened is only read: it has no line breaks to put in)
    QCheckBox *lineBreaks = nullptr;
    if (!sample) {
        lineBreaks = new QCheckBox(tr("Insert line breaks"), &dialog);
        lineBreaks->setObjectName(QStringLiteral("textLineBreaks"));
        lineBreaks->setToolTip(tr("Put a line break at the end of each line as the page sets it, not only at the end of each paragraph."));
        lineBreaks->setChecked(form->lineBreaks);
        rows->addRow(QString(), lineBreaks);
    }
    layout->addLayout(rows);
    QLabel *preview = nullptr;
    auto current = [&] {
        write::TextForm f;
        f.lineBreaks = lineBreaks && lineBreaks->isChecked();
        const int data = encoding->currentData().toInt();
        f.encoding = data > 0 ? write::TextEncoding::CodePage : static_cast<write::TextEncoding>(-data - 1);
        f.codePage = data > 0 ? data : form->codePage;
        f.ends = static_cast<write::LineEnds>(ends->currentData().toInt());
        return f;
    };
    if (sample) {
        // What the first lines read as in the encoding chosen, so that the right one is seen before the file is opened.
        preview = new QLabel(&dialog);
        preview->setObjectName(QStringLiteral("textPreview"));
        preview->setTextFormat(Qt::PlainText);
        jp::softPanel(preview);
        preview->setMinimumHeight(80);
        preview->setAlignment(Qt::AlignTop | Qt::AlignLeft);
        layout->addWidget(preview);
        auto refresh = [&, sample] {
            const QString all = write::decodeTextFile(sample->left(4000), current());
            preview->setText(all.split(QLatin1Char('\n')).mid(0, 5).join(QLatin1Char('\n')));
        };
        connect(encoding, &QComboBox::currentIndexChanged, &dialog, refresh);
        refresh();
    }
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted) return false;
    *form = current();
    return true;
}

bool WriteWindow::exportTextAsk()
{
    if (!m_doc) return false;
    write::TextForm form;
    form.ends =
#ifdef Q_OS_WIN
        write::LineEnds::Windows;
#else
        write::LineEnds::Unix;
#endif
    if (!askTextForm(tr("Save as Plain Text"),
                     tr("The file will hold the words of the document and nothing else: no fonts, pictures, or tables' borders. Choose how the characters and line ends are written. A line break comes at the end of each paragraph, and at the end of each line of the page if you choose Insert line breaks. A character the encoding can't hold is saved as a question mark."),
                     &form))
        return false;
    const QString dir = m_path.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) : QFileInfo(m_path).absolutePath();
    const QString filter = tr("Text (*.txt)");
    const QString suggested = dir + QLatin1Char('/') + displayName() + QStringLiteral(".txt");
    QString path = m_pathChooser ? m_pathChooser(suggested, filter) : askSavePath(this, tr("Save as Plain Text"), suggested, filter);
    if (path.isEmpty()) return false;
    if (QFileInfo(path).suffix().isEmpty()) path += QStringLiteral(".txt");
    return exportText(path, form.encoding, form.ends, form.codePage, form.lineBreaks);
}

QVector<WriteOutputOptions> WriteWindow::handDuplexRuns(const WriteOutputOptions &options)
{
    // The pages the job prints, in order, are cut into the physical sheets (a sheet holds `perSheet` pages; the last may be short and is padded with -1). The first run is the
    // first, third, ... sheets; the second is the others last first, with a blank sheet first when the last front has no back, so each back lands behind its front.
    WriteOutputOptions all = options;
    all.byHand = false;
    all.sides = WriteOutputOptions::Sides::All;
    all.reverse = false;
    all.pagesGiven = false;
    // (book fold: the pages in booklet order, two to a sheet)
    const bool fold = m_doc->bookFold() && options.range != WriteOutputOptions::Range::Selection;
    const QVector<int> pages = fold ? bookFoldPages(outputPages(all), m_doc->bookFoldSheets()) : outputPages(all);
    if (fold) all.perSheet = 2;
    const QSize grid = write::sheetGrid(all.perSheet);
    const int per = grid.width() * grid.height();
    QVector<QVector<int>> sheets;
    for (qsizetype i = 0; i < pages.size(); i += per) {
        QVector<int> sheet = pages.mid(i, per);
        while (sheet.size() < per) sheet << -1;
        sheets.push_back(sheet);
    }
    const HandRuns<QVector<int>> shared = handRuns(sheets, QVector<int>(per, -1));
    QVector<WriteOutputOptions> runs;
    for (const QVector<QVector<int>> &part : {shared.first, shared.second}) {
        WriteOutputOptions run = all;
        run.pagesGiven = true;
        run.pageList.clear();
        for (const QVector<int> &sheet : part) run.pageList += sheet;
        runs.push_back(run);
    }
    return runs;
}

bool WriteWindow::shrinkByOnePage()
{
    if (!m_doc || refuseIfReadOnly() || !commitShapeText()) return false;
    const QString title = tr("Shrink by One Page");
    m_view->paginateAll();
    const int pages = m_doc->pager().pageCount();
    if (pages <= 1) {
        notice(title, tr("The document is one page long already."));
        return false;
    }
    if (pages > write::kMostShrinkPages) {
        notice(title, tr("The document is longer than %1 pages, which is too long to shrink by one page without the window stopping. Make the text of a part of it smaller by hand.").arg(write::kMostShrinkPages), true);
        return false;
    }
    const write::ShrinkLook look = write::shrinkLook(*m_doc);
    if (m_doc->formattingLimited() || look.locked) {
        notice(title, tr("Parts of this document are locked, so its text can't be made smaller."), true);
        return false;
    }
    if (pages <= look.forcedBreaks + 1) {
        notice(title, tr("A page break or a section break keeps the pages apart, so smaller text can't bring them together. Take the break out first."), true);
        return false;
    }
    const QString tooSmall = tr("The text can't be made smaller than %1 points to take a page off, so nothing was changed.").arg(int(write::kShrinkLeastSize));
    if (look.steps <= 0) {
        notice(title, tooSmall, true);
        return false;
    }
    // The steps are tried on a copy of the document made in memory, each followed by a count of its pages: the document's own history is not touched by the trial. When a page comes off,
    // the steps are made on the document as one step of the history; when none does, nothing was done to it.
    int steps = 0, droppedPages = 0;
    bool measured = true;
    {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const auto waitOver = qScopeGuard([] { QApplication::restoreOverrideCursor(); });
        QString error;
        const QByteArray bytes = m_doc->toDocx(&error);
        std::unique_ptr<write::WriteDoc> trial = bytes.isEmpty() ? nullptr : write::WriteDoc::fromDocx(bytes, &error, nullptr);
        if (trial) trial->pager().paginate(-1);
        measured = trial && trial->pager().pageCount() == pages;   // (a copy that sets the pages differently is no measure of the document)
        for (int i = 1; measured && i <= look.steps && !steps; ++i) {
            if (!write::shrinkBy(*trial, 1)) break;
            trial->pager().paginate(-1);
            if (trial->pager().pageCount() < pages) {
                steps = i;
                droppedPages = pages - trial->pager().pageCount();
            }
        }
        trial.reset();
        if (steps) {
            const write::WriteDoc::StepGroup group(*m_doc);
            QTextCursor joined(m_doc->story());   // (the text and the boxes in it are one edit of the story: one entry of the history, whatever the number of paragraphs)
            joined.beginEditBlock();
            write::shrinkBy(*m_doc, steps);
            write::shrinkTextBoxes(*m_doc, steps);
            joined.endEditBlock();
            m_view->paginateAll();
            if (m_doc->pager().pageCount() >= pages) {
                // (the document came out otherwise than its copy: what was done is taken back)
                m_view->undo();
                steps = 0;
                m_view->paginateAll();
            }
            refreshUi();
        }
    }
    if (!steps) {
        notice(title, measured ? tooSmall : tr("The document could not be measured, so nothing was changed."), true);
        return false;
    }
    m_view->viewport()->update();
    statusBar()->showMessage(droppedPages > 1 ? tr("Made the text a little smaller, so the document is %1 pages shorter.").arg(droppedPages) : tr("Made the text a little smaller, so the document is one page shorter."), 6000);
    return true;
}

QPrinter &WriteWindow::printer()
{
    if (!m_printer) {
        const PrinterQuery gate;   // (making a printer asks the system's printer)
        m_printer = std::make_unique<QPrinter>(QPrinter::HighResolution);
    }
    return *m_printer;
}

// Options > Display > Update fields before printing: the fields of the text are worked out again, as one step of the history, before pages go to a printer or a PDF file.
void WriteWindow::updateFieldsBeforePrinting()
{
    if (!m_doc || isReadOnly() || !Settings::get().value(QStringLiteral("print/updateFields"), false).toBool()) return;
    write::updateFields(*m_doc);
}

bool WriteWindow::printOutput(const WriteOutputOptions &options, bool asked)
{
    if (!commitShapeText()) return false;
    if (!m_doc) return false;
    if (!asked && !jp::askGrayBoxes(this, write::graphicsTooComplexToDraw(*m_doc), options.toFile ? jp::GrayBoxJob::Export : jp::GrayBoxJob::Print)) return false;
    updateFieldsBeforePrinting();
    // Both sides by hand (a file has no sides): the odd pages, the stack turned over, then the even pages.
    if (options.byHand && !options.toFile) {
        const QVector<WriteOutputOptions> runs = handDuplexRuns(options);
        if (!printOutput(runs[0], true)) return false;
        if (outputPages(runs[1]).isEmpty()) return true;
        return askToTurnStack(this, m_stackTurner) && printOutput(runs[1], true);
    }
    // Book fold: the pages are put in booklet order, two to a side, and printed as the pages of the job (a sheet each of two).
    if (m_doc->bookFold() && !options.pagesGiven && options.range != WriteOutputOptions::Range::Selection) {
        WriteOutputOptions folded = options;
        folded.reverse = false;
        folded.pageList = bookFoldPages(outputPages(folded), m_doc->bookFoldSheets());
        folded.pagesGiven = true;
        folded.perSheet = 2;
        folded.reverse = options.reverse;
        return printOutput(folded, true);
    }
    HiddenTextOff noHidden(m_doc.get(), m_view, &options);
    EditedStoryHeld held(m_doc->pager(), m_view->inHeaderFooter() ? m_view->headerFooterEdit().story : nullptr);
    // (the pages in their own order: the sheets are put in order below, last sheet first when asked, so that a sheet of several pages, or a front and its back, stays whole)
    WriteOutputOptions forward = options;
    forward.reverse = false;
    const QVector<int> pages = outputPages(forward);
    if (pages.isEmpty()) return false;
    if (!options.toFile && !options.printer.isEmpty() && !m_printerPreparer && !printerExists(options.printer)) {
        printNotice(this, tr("Print"), tr("The printer \"%1\" is not there any more. Choose another printer.").arg(options.printer));
        return false;
    }
    // (the selection prints from the copy that holds it alone)
    write::WriteDoc *source = options.range == WriteOutputOptions::Range::Selection ? m_selectionDoc.get() : m_doc.get();
    const int sourcePages = options.range == WriteOutputOptions::Range::Selection ? m_selectionDoc->pager().pageCount() : m_view->pageCount();
    QPrinter &printer = this->printer();
    // (a PDF file is named as its properties name it: with personal information out, not for the file)
    const PdfInfo fileInfo = pdfInfo(true);
    printer.setDocName(options.toFile ? fileInfo.title : displayName());
    QString path;
    // A PDF file is made in a temporary file and put in place when it is whole, as the export does, so that a file that is there is not lost to one that fails.
    std::unique_ptr<QTemporaryFile> made;
    if (options.toFile) {
        path = pdfPathToWrite(tr("Save as PDF"));
        if (path.isEmpty()) return false;
        made = std::make_unique<QTemporaryFile>(QDir::tempPath() + QStringLiteral("/jeffwrite-XXXXXX.pdf"));
        if (!made->open()) {
            jp::plainWarning(this, tr("Save as PDF"), tr("%1 couldn't make \"%2\".\n%3").arg(appInfo().name, QFileInfo(path).fileName(), made->errorString()));
            return false;
        }
        made->close();
        printer.setOutputFormat(QPrinter::PdfFormat);
        printer.setOutputFileName(made->fileName());
    } else {
        // (the printer is kept from job to job: one that made a file before is not told to again)
        printer.setOutputFileName(QString());
        useNativeOutput(printer);
        useNamedPrinter(printer, options.printer);
    }
    if (!options.toFile) setPrinterDuplex(&printer, options.duplex);
    printer.setCopyCount(std::max(1, options.copies));
    printer.setCollateCopies(options.collate);
    {
        const PrinterQuery gate;
        printer.setColorMode(options.grayscale ? QPrinter::GrayScale : QPrinter::Color);
    }
    if (m_printerPreparer) m_printerPreparer(printer);
    // A printer that can't make copies is sent the pages again, in the order the copies are to come out.
    const bool again = !options.toFile && !printerMakesCopies(printer);
    const int sent = again ? std::max(1, options.copies) : 1;
    const QSize grid = write::sheetGrid(options.perSheet);
    const int per = grid.width() * grid.height();
    QVector<QVector<int>> logical;
    for (qsizetype i = 0; i < pages.size(); i += per) {
        QVector<int> sheet = pages.mid(i, per);
        while (sheet.size() < per) sheet << -1;
        logical.push_back(sheet);
    }
    if (tooManyToSend(logical.size(), sent)) {
        printNotice(this, tr("Print"), tr("That is more pages than one job can send. Print fewer pages or fewer copies."));
        return false;
    }
    QVector<int> sheets;
    for (const QVector<int> &sheet : sheetSequence(logical, QVector<int>(per, -1), options.reverse, !options.toFile && options.duplex != QPrinter::DuplexNone, sent, options.collate)) sheets += sheet;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const write::PrintLook look = printLook(options, *source);
    write::SheetLayout layout;
    layout.perSheet = options.perSheet;
    layout.paper = options.scaleTo;
    layout.turn = options.turn;
    if (options.range != WriteOutputOptions::Range::Selection) {
        const PrintedView &printed = printedView(options);
        layout.tail = printed.tail;
        layout.ownPages = printed.own;
    }
    // An envelope that goes into the printer another way than its page is laid is turned on its sheet to match (each envelope page by the feed mark of its own section).
    {
        QVector<int> sectionOfPage;
        for (int i = 0; i < sourcePages; ++i) sectionOfPage << source->pager().page(i).start.section;
        const QHash<int, int> turns = write::mail::envelopeTurns(*source, sectionOfPage);
        if (!turns.isEmpty()) layout.turnOf = [turns](const flow::MaterializedPage &page) { return turns.value(page.section, 0); };
    }
    // The trays: asked for each sheet where the system's printing can choose one for each page; else the first section's other pages' tray for the whole job (none is asked of a file).
    if (!options.toFile && trayReach() == TrayReach::PerPage) {
        layout.trays = true;
    } else if (!options.toFile) {
        const flow::Section &first = source->flow().section(0);
        if (first.firstPageTray || first.otherPageTray) setPrinterTray(&printer, first.otherPageTray);
    }
    // (a PDF file is tagged as the export's is)
    write::WriteTagger tagger;
    const bool tagging = options.toFile;
    bool ok = write::paintSheets(*source, &printer, sheets, sourcePages, printer.colorMode() == QPrinter::GrayScale, layout, 0, tagging ? &tagger : nullptr, &look);
    QString err;
    if (ok && made) {
        QFile whole(made->fileName());
        ok = whole.open(QIODevice::ReadOnly);
        QByteArray bytes = ok ? whole.readAll() : QByteArray();
        if (ok && tagging) {
            QString language = source->proofingLanguage();
            language.replace(QLatin1Char('_'), QLatin1Char('-'));
            const PdfTagResult result = tagPdf(bytes, tagger.tags(), {language.isEmpty() ? QStringLiteral("en-US") : language, fileInfo.title});
            ok = !result.pdf.isEmpty();
            if (!ok) err = result.why;
            else bytes = result.pdf;
        }
        if (ok) {
            // (the bookmarks and the links go to the sheet their page is on)
            QVector<PdfBookmark> marks = write::headingBookmarks(*source, sheets);
            const QVector<int> sheetOf = write::sheetOfPages(*source, sheets, layout);
            for (PdfBookmark &m : marks) m.page = m.page >= 0 && m.page < sheetOf.size() ? sheetOf[m.page] : -1;
            bytes = write::addPdfBookmarks(bytes, marks);
            bytes = addPdfLinks(bytes, write::sheetLinks(*source, sheets, layout));
            bytes = setPdfInfo(bytes, fileInfo);
        }
        if (ok) {
            QSaveFile file(path);
            ok = file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
            if (!ok) err = file.errorString();
        } else if (err.isEmpty()) {
            err = whole.errorString();
        }
    }
    QApplication::restoreOverrideCursor();
    if (!ok) {
        if (made && !err.isEmpty()) printNotice(this, tr("Save as PDF"), tr("%1 couldn't save \"%2\".\n%3%4").arg(appInfo().name, QFileInfo(path).fileName(), err, saveFailureHint(err)));
        else printNotice(this, tr("Print"), tr("Couldn't print \"%1\" to %2.").arg(displayName(), options.toFile ? QFileInfo(path).fileName() : options.printer.isEmpty() ? printer.printerName() : options.printer));
        return false;
    }
    statusBar()->showMessage(options.toFile ? tr("Saved %1").arg(QFileInfo(path).fileName()) : tr("Sent %1 to the printer").arg(displayName()), 5000);
    if (options.toFile && options.openAfter) reportOpening(path);
    return true;
}

} // namespace jp
