// The keyboard, the mouse, the input method, and the clipboard in the page view.

#include "app/objects.h"
#include "render/pictureguard.h"
#include "app/clipboardhistory.h"
#include "app/pageview.h"
#include "app/pasteoffer.h"
#include "flow/borderpaint.h"
#include "app/shapetextedit.h"

#include "core/fieldops.h"
#include "core/autoops.h"
#include "core/proofops.h"
#include "core/contentcontrolops.h"
#include "core/cellspicture.h"
#include "core/editops.h"
#include "core/fieldops.h"
#include "core/formfieldops.h"
#include "core/linkops.h"
#include "app/settings.h"
#include "core/homeops.h"
#include "core/insertops.h"
#include <functional>
#include <optional>
#include <QMenu>
#include <QToolButton>
#include "core/refops.h"
#include "core/tableops.h"
#include "core/trackedmove.h"
#include "core/textboxops.h"
#include "core/writeprops.h"
#include "wml/htmlguard.h"

#include <QAccessible>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QDrag>
#include <QDateTime>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMimeData>
#include <QUuid>
#include <QPointer>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <algorithm>

namespace jp::write {

namespace {

// The copy made in this program (from any of its documents): pasting it again keeps every format, and carries pictures and hyperlinks over.
Clip s_copied;
QString s_copiedText;
const char kCutTokenMime[] = "application/x-jeffwrite-cut";   // (the token of a cut of whole paragraphs, on the clipboard with it)
bool s_copiedWhole = true;   // the words last copied from here were whole words (smart paste adds spaces only for those)

// Names the steps a route makes for the history lists, when the route is not a command of the window (one that is has named them already: the name is kept if it is set).
class RouteName {
public:
    RouteName(WriteDoc *doc, const QString &name)
    {
        if (doc) m_name.emplace(*doc, name);
    }

private:
    std::optional<WriteDoc::StepName> m_name;
};

} // namespace

// ---- the editing commands

void PageView::undo()
{
    m_formEntry = QTextCursor();
    if (editsBlocked() && !(rangesOpen() && formHistoryOpen(false))) return;   // (a search that is under way holds the text as it is)
    endTypedRun();
    if (m_shapeEditor) {
        if (m_shapeEditor->document()->isUndoAvailable()) {
            m_shapeEditor->undo();
            return;
        }
        // (nothing typed in the box is left to take back: the box is put away as the document has it, so that the step of the document that is taken back is not shown over or put in again)
        if (!endShapeTextEdit(m_shapeEditor->changed())) return;
    }
    if (!m_doc) return;
    m_pictureDrag = PictureDrag();   // (a drag of a picture is over: what it would have done is not done)
    viewport()->update();
    if (m_hf.active && m_doc->isPendingHeaderFooter(m_hf.story)) leaveHeaderFooter();   // (an empty one shown to be typed in has no step to take back)
    QTextCursor at;
    const int picture = selectedPictureForCommands();
    const QTextDocument *const of = m_cursor.document();
    if (QTextDocument *story = m_doc->undo(&at)) {
        followHistory(story, at);
        keepPictureSelected(picture, of);
    }
}

void PageView::redo()
{
    m_formEntry = QTextCursor();
    if (editsBlocked() && !(rangesOpen() && formHistoryOpen(true))) return;
    endTypedRun();
    if (m_shapeEditor) {
        if (m_shapeEditor->document()->isRedoAvailable()) {
            m_shapeEditor->redo();
            return;
        }
        if (!endShapeTextEdit(m_shapeEditor->changed())) return;
    }
    if (!m_doc) return;
    m_pictureDrag = PictureDrag();   // (a drag of a picture is over: what it would have done is not done)
    viewport()->update();
    if (m_hf.active && m_doc->isPendingHeaderFooter(m_hf.story)) leaveHeaderFooter();
    QTextCursor at;
    const int picture = selectedPictureForCommands();
    const QTextDocument *const of = m_cursor.document();
    if (QTextDocument *story = m_doc->redo(&at)) {
        followHistory(story, at);
        keepPictureSelected(picture, of);
    }
}

// A picture that was selected, in the text or in the header or footer being edited, stays selected through a step of Undo or Redo that changed it.
void PageView::keepPictureSelected(int picture, const QTextDocument *of)
{
    if (picture < 0 || m_cursor.document() != of || selectedPictureForCommands() >= 0 || m_cursor.position() < picture || m_cursor.position() > picture + 1) return;
    if (m_hf.active) selectSidePicture(picture);
    else selectPicture(picture);
}

// A table the selection held whole that goes as its words (and not as a table) is said, with why.
void PageView::sayTablesAreWords(const Clip &clip)
{
    if (clip.notesTooLarge) {
        Q_EMIT notice(tr("The notes in this selection are too long to copy or cut. Select less of the text, and try again."));
        return;
    }
    switch (clip.wholeAsWords) {
    case Clip::WholeAsWords::None: break;
    case Clip::WholeAsWords::Changes: Q_EMIT notice(tr("A table with changes tracked in it is copied as its words, not as a table. Accept or reject the changes to copy it as a table.")); break;
    case Clip::WholeAsWords::Control: Q_EMIT notice(tr("A table in a selection that holds only a part of a content control is copied as its words, not as a table.")); break;
    case Clip::WholeAsWords::Many: Q_EMIT notice(tr("This selection has more tables, or more cells, than a copy keeps as tables, so they are copied as their words.")); break;
    }
}

void PageView::copy() { copyToClipboard(); }

bool PageView::copyToClipboard(const QByteArray &cutToken)
{
    m_cutMove = CutMove();   // (a copy or a cut of anything else: the last cut is no longer what the clipboard holds)
    if (m_shapeEditor) {
        m_shapeEditor->copy();
        return true;
    }
    if (!m_doc || !m_cursor.hasSelection()) return true;
    const bool several = hasMoreRanges() && selectedRanges().size() > 1;
    const Clip clip = several ? copyRanges() : copySelection(*m_doc, m_cursor);
    sayTablesAreWords(clip);
    if (clip.notesTooLarge) return false;
    const QTextDocumentFragment &f = clip.fragment;
    auto *mime = new QMimeData;
    // (A field is the text it shows on the page being edited, or the one the caret is on.)
    FieldContext shown;
    shown.doc = m_doc->flow().fields;
    {
        flow::Paginator &pg = m_doc->pager();
        const int page = std::clamp(currentPage(), 0, std::max(0, pg.pagesKnown() - 1));
        shown.pageNumber = pg.pagesKnown() > 0 ? pg.page(page).number : 1;
        shown.pageCount = std::max(1, pg.pageCount());
    }
    const QString text = plainTextOf(f, &shown);
    mime->setText(text);
    mime->setHtml(f.toHtml());
    mime->setData(QStringLiteral("application/x-jeffwrite-fragment"), text.toUtf8());
    if (!cutToken.isEmpty()) mime->setData(QString::fromLatin1(kCutTokenMime), cutToken);
    stampPasteOrigin(mime, m_originId);
    // (one object of ours selected goes to the other apps as the object it is: they put it in with their From Clipboard and As Object)
    if (!several && std::abs(m_cursor.position() - m_cursor.anchor()) == 1) {
        if (auto object = objectAt(*m_doc, std::min(m_cursor.position(), m_cursor.anchor())); object && object->isOurs) {
            const auto kept = std::make_shared<office::ole::EmbeddedObject>(*object);
            mime = objects::withObject(mime, [kept]() -> std::optional<office::ole::EmbeddedObject> { return *kept; });
        }
    }
    s_copied = clip;
    s_copiedText = text;
    s_copiedWhole = !several && selectionIsWholeWords(m_cursor);
    QApplication::clipboard()->setMimeData(mime);
    return true;
}

// Set Default Paste: the forms Paste may take by default, by where the content came from. The numbers are the PasteKind of each.
QVector<PasteDefaultRow> PageView::pasteDefaultRows()
{
    const QVector<PasteDefaultChoice> choices{{QCoreApplication::translate("jp::write::PageView", "Keep Source Formatting"), int(PasteKind::Keep)},
                                              {QCoreApplication::translate("jp::write::PageView", "Merge Formatting"), int(PasteKind::Merge)},
                                              {QCoreApplication::translate("jp::write::PageView", "Keep Text Only"), int(PasteKind::TextOnly)}};
    return {PasteDefaultRow{PasteFrom::SameDocument, QCoreApplication::translate("jp::write::PageView", "Pasting within the same document"), QStringLiteral("edit/pasteDefaultSame"), choices, int(PasteKind::Keep)},
            PasteDefaultRow{PasteFrom::OtherDocument, QCoreApplication::translate("jp::write::PageView", "Pasting between documents"), QStringLiteral("edit/pasteDefaultOther"), choices, int(PasteKind::Keep)},
            PasteDefaultRow{PasteFrom::OtherProgram, QCoreApplication::translate("jp::write::PageView", "Pasting from other programs"), QStringLiteral("edit/pasteDefaultProgram"), choices, int(PasteKind::Keep)}};
}

// Paste, in the form that was set for where the content came from; a form this content cannot go in as (Merge Formatting for plain words with no formatting is the same as Keep) is Keep.
void PageView::pasteDefault()
{
    const QVector<PasteDefaultRow> rows = pasteDefaultRows();
    const PasteDefaultRow *row = PasteDefaultsSection::rowFor(rows, pasteOriginOf(QApplication::clipboard()->mimeData(), m_originId));
    const PasteKind kind = row ? PasteKind(PasteDefaultsSection::value(*row)) : PasteKind::Keep;
    if (kind != PasteKind::Keep && !m_shapeEditor && m_doc && canPaste(kind)) {
        pasteAs(kind);
        return;
    }
    // Keep Source Formatting: list items and spreadsheet cells go as the other settings say, where they fit.
    if (!m_shapeEditor && m_doc) {
        const std::optional<TablePaste> cells = pasteDefaultCells();
        if (cells && clipboardMayHaveCells() && clipboardHasCells() && canPasteCellsAs(*cells)) {
            pasteCellsAs(*cells);
            return;
        }
        if (const std::optional<ListPaste> lists = pasteDefaultLists()) {
            if (caretBesideList()) {
                pasteListAs(*lists);
                return;
            }
        }
    }
    paste();
}

std::optional<ListPaste> PageView::pasteDefaultLists()
{
    const int v = Settings::get().value(QStringLiteral("edit/pasteDefaultLists"), -1).toInt();
    if (v < int(ListPaste::Continue) || v > int(ListPaste::Merge)) return std::nullopt;
    return ListPaste(v);
}

bool PageView::cellsPasteAsWords()
{
    return Settings::get().value(QStringLiteral("edit/pasteDefaultCells"), kCellsWithTheirLook).toInt() == -1;
}

std::optional<TablePaste> PageView::pasteDefaultCells()
{
    const int v = Settings::get().value(QStringLiteral("edit/pasteDefaultCells"), -1).toInt();
    if (v < int(TablePaste::NewTable) || v > int(TablePaste::Overwrite)) return std::nullopt;
    return TablePaste(v);
}

// Smart cut and paste (Options > Advanced): on unless turned off.
bool PageView::smartCutPaste() { return Settings::get().value(QStringLiteral("edit/smartCutPaste"), true).toBool(); }

void PageView::cut()
{
    const RouteName routeName(m_doc, tr("Cut"));
    if (editsBlockedAtSelection()) return;
    if (m_shapeEditor) {
        m_shapeEditor->cut();
        return;
    }
    if (!m_doc || !m_cursor.hasSelection()) return;
    // (Whole paragraphs cut with changes tracked may be pasted as a move: the copy carries a token, and the paragraphs' places are kept.)
    const bool several = hasMoreRanges() && selectedRanges().size() > 1;
    const int from = m_cursor.selectionStart(), end = m_cursor.selectionEnd();
    const bool inBody = !several && m_doc->trackChanges() && m_cursor.document() == m_doc->story() && !m_hf.active && !m_note.active;   // (a header, a footer, or a note's offsets are not the body's)
    const bool wholeToEnd = inBody && wholeParagraphs(*m_doc, from, end, true) && !wholeParagraphs(*m_doc, from, end);
    const bool whole = inBody && (wholeToEnd || wholeParagraphs(*m_doc, from, end));
    const QByteArray token = whole ? QUuid::createUuid().toByteArray() : QByteArray();
    if (!copyToClipboard(token)) return;   // (the words are not cut when they could not be kept)
    if (replaceRanges(QString())) return;   // (several ranges: all are taken out, as one step)
    QTextCursor cutFrom(m_doc->story()), cutTo(m_doc->story());
    cutFrom.setPosition(from);
    cutTo.setPosition(end);
    cutFrom.setKeepPositionOnInsert(true);   // (the marks of a deletion are put where the paragraphs begin and end: the places stay outside what is put in at them)
    cutTo.setKeepPositionOnInsert(!wholeToEnd);   // (the end of the text is after the mark that ends the deletion)
    if (wholeToEnd) {
        // (The last paragraph's mark can't be taken out: the one before the paragraphs goes with them.)
        m_cursor.setPosition(from - 1);
        m_cursor.setPosition(end, QTextCursor::KeepAnchor);
        removeSelection(*m_doc, m_cursor);
    } else if (smartCutPaste()) smartRemoveSelection(*m_doc, m_cursor);
    else removeSelection(*m_doc, m_cursor);
    if (whole) m_cutMove = CutMove{token, m_doc->id(), cutFrom, cutTo, wholeToEnd, 0};
    caretMoved();
}

// The cuts on the Spike, oldest first: a program-wide list, so a cut in one window can be pasted in another.
static QVector<Clip> &spike()
{
    static QVector<Clip> clips;
    return clips;
}

int PageView::spikeCount() { return int(spike().size()); }
void PageView::emptySpike() { spike().clear(); }

// What the Spike holds may not grow past this many bytes (the words, and the bytes of the pictures): a cut that would take it past is refused.
static qint64 s_spikeLimit = 64 * 1024 * 1024;
void PageView::setSpikeByteLimit(qint64 bytes) { s_spikeLimit = bytes; }

static qint64 sizeOfClip(const Clip &clip)
{
    qint64 n = qint64(clip.fragment.toPlainText().size()) * 2;
    n += bytesKeptBy(clip);   // (the pictures, the packages of objects, and the charts with their workbooks)
    // The tables kept with it: what makes each again, a style's definition, and a mark for each paragraph in a cell.
    for (const CopiedTable &t : clip.tables) {
        n += t.open.size() + qint64(t.columns.size()) * qint64(sizeof(double));
        for (const CopiedTable::Row &r : t.rows) {
            n += r.open.size();
            for (const CopiedTable::Cell &cell : r.cells) n += cell.open.size() + qint64(sizeof(CopiedTable::Cell));
        }
    }
    for (const office::wml::Style &s : clip.tableStyles) n += s.raw.size() + s.tail.size() + s.id.size() * 2 + s.name.size() * 2;
    n += qint64(clip.cellMarks.size()) * qint64(sizeof(QTextCharFormat));
    if (!clip.fragmentForTables.isEmpty()) n += qint64(clip.fragmentForTables.toPlainText().size()) * 2;
    return n;
}

void PageView::cutToSpike()
{
    const RouteName routeName(m_doc, tr("Cut"));
    if (!m_doc || editsBlockedAtSelection() || m_shapeEditor || !m_cursor.hasSelection()) return;
    const Clip clip = copySelection(*m_doc, m_cursor);
    sayTablesAreWords(clip);
    if (clip.isEmpty()) return;
    // (A spike of at most 1000 cuts, and a limit of bytes: the cut after that is let be, rather than lost.)
    qint64 held = sizeOfClip(clip);
    for (const Clip &c : spike()) held += sizeOfClip(c);
    if (spike().size() >= 1000 || held > s_spikeLimit) {
        Q_EMIT notice(tr("The Spike is full. Paste it to empty it."));
        return;
    }
    bool removed = false;
    const QMetaObject::Connection watch = connect(m_cursor.document(), &QTextDocument::contentsChanged, this, [&removed] { removed = true; });
    if (smartCutPaste()) smartRemoveSelection(*m_doc, m_cursor);
    else removeSelection(*m_doc, m_cursor);
    disconnect(watch);
    // (Only what was taken out of the text is on the Spike: a cut that changed nothing, in paragraphs that show nothing, adds nothing.)
    if (removed) spike() << clip;
    caretMoved();
}

void PageView::pasteSpike()
{
    const RouteName routeName(m_doc, tr("Paste"));
    if (!m_doc || editsBlockedAtSelection() || m_shapeEditor || spike().isEmpty() || refusePasteAtRanges()) return;
    const QVector<Clip> clips = spike();
    // (All or nothing: when the charts and objects of the cuts do not all fit this document, none of them is pasted, the Spike is kept, and the person is told once.)
    m_doc->pictureNotice.clear();
    QVector<const Clip *> all;
    for (const Clip &clip : clips) all.push_back(&clip);
    if (const QString why = pasteRefusal(*m_doc, all); !why.isEmpty()) {
        Q_EMIT notice(why);
        return;
    }
    m_cursor.beginEditBlock();
    if (m_cursor.hasSelection()) removeSelection(*m_doc, m_cursor);
    bool landed = false;
    const QMetaObject::Connection watch = connect(m_cursor.document(), &QTextDocument::contentsChanged, this, [&landed] { landed = true; });
    for (int i = 0; i < clips.size(); ++i) {
        pasteClip(*m_doc, m_cursor, clips[i]);
        // Each cut is a paragraph of its own, unless it already ended one.
        if (i + 1 < clips.size() && !clips[i].fragment.toPlainText().endsWith(QLatin1Char('\n'))) pasteText(*m_doc, m_cursor, QStringLiteral("\n"));
    }
    m_cursor.endEditBlock();
    if (m_doc->endnoteSettlePending()) m_doc->settleEndnotes();   // (the references pasted are seen when the edit block ends: the notes are set for them then)
    disconnect(watch);
    // (The Spike is emptied when what it held is in the text: a paste that was refused keeps it.)
    if (landed) spike().clear();
    if (!m_doc->pictureNotice.isEmpty()) Q_EMIT notice(m_doc->pictureNotice);
    caretMoved();
}

namespace {
struct OwnCopyState {
    Clip clip;
    QString text;
    bool whole = true;
};
}

void PageView::beginPasteGroup()
{
    if (!m_doc || m_pasteGroup) return;
    m_pasteGroup = std::make_unique<QTextCursor>(m_cursor.document());
    m_pasteGroup->beginEditBlock();
}

void PageView::endPasteGroup()
{
    if (!m_pasteGroup) return;
    m_pasteGroup->endEditBlock();
    m_pasteGroup.reset();
    if (m_doc && m_doc->endnoteSettlePending()) m_doc->settleEndnotes();
}

void PageView::keepOwnCopiesInClipboardHistory()
{
    jp::ClipboardHistory::setOwnStateHooks(
        [](const QMimeData *mime) -> std::any {
            // (only a copy made by this file's copy(): its text is what the statics hold)
            if (!mime || !mime->hasFormat(QStringLiteral("application/x-jeffwrite-fragment")) || QString::fromUtf8(mime->data(QStringLiteral("application/x-jeffwrite-fragment"))) != s_copiedText || s_copied.isEmpty()) return {};
            return OwnCopyState{s_copied, s_copiedText, s_copiedWhole};
        },
        [](const std::any &state) {
            if (const auto *own = std::any_cast<OwnCopyState>(&state)) {
                s_copied = own->clip;
                s_copiedText = own->text;
                s_copiedWhole = own->whole;
            }
        });
    // (What a copy keeps of its charts, objects, and pictures counts against the history's one total; past it the oldest copies let go of those bytes and say so when they are pasted.)
    jp::ClipboardHistory::setOwnStateSizeHooks(
        [](const std::any &state) -> qint64 {
            const auto *own = std::any_cast<OwnCopyState>(&state);
            return own ? bytesKeptBy(own->clip) : 0;
        },
        [](const std::any &state) -> std::any {
            const auto *own = std::any_cast<OwnCopyState>(&state);
            if (!own) return state;
            OwnCopyState out = *own;
            out.clip = withoutKeptBytes(own->clip);
            return out;
        });
}

static const QString &fragmentFormat()
{
    static const QString f = QStringLiteral("application/x-jeffwrite-fragment");
    return f;
}

bool PageView::PasteSource::ours() const
{
    return mime && mime->hasFormat(fragmentFormat()) && QString::fromUtf8(mime->data(fragmentFormat())) == clipText && !clip.isEmpty();
}

// What the clipboard holds now, as a paste goes by it. (Not a copy: a paste that is made note of copies what it was made of.)
PageView::PasteSource PageView::clipboardSource() const
{
    PasteSource out;
    const QMimeData *mime = QApplication::clipboard()->mimeData();
    if (!mime) return out;
    out.mime = std::shared_ptr<const QMimeData>(mime, [](const QMimeData *) {});
    out.clip = s_copied;
    out.clipText = s_copiedText;
    out.clipWhole = s_copiedWhole;
    if (!m_clipCells || m_clipCellsOf != mime) {
        m_clipCells = std::make_shared<CellsOfClip>();
        m_clipCellsOf = mime;
    }
    out.cells = m_clipCells;
    if (!m_clipFetched || m_clipFetchedOf != mime) {
        m_clipFetched = std::make_shared<Fetched>();
        m_clipFetchedOf = mime;
    }
    out.fetched = m_clipFetched;
    return out;
}

const std::optional<office::wml::ClipTable> &PageView::cellsOf(const PasteSource &from) const
{
    static const std::optional<office::wml::ClipTable> none;
    if (!from.mime || !from.cells || from.mime->hasFormat(fragmentFormat())) return none;
    if (!from.cells->parsed) {
        from.cells->parsed = true;
        from.cells->cells = office::wml::clipTable(htmlOf(from), textOf(from));
    }
    return from.cells->cells;
}

const std::optional<Clip> &PageView::rtfOf(const PasteSource &from) const
{
    static const std::optional<Clip> none;
    if (!from.mime || !from.fetched || from.mime->hasFormat(fragmentFormat()) || !hasRtfFormat(from.mime.get())) return none;
    Fetched &f = *from.fetched;
    if (!f.rtfDone) {
        f.rtfDone = true;
        f.rtfBytes = rtfOfMime(from.mime.get());   // (read once, held to kMostPastedRtf before it is parsed)
        Clip clip;
        if (!f.rtfBytes.isEmpty() && clipFromRtf(f.rtfBytes, &clip)) f.clip = clip;
    }
    return f.clip;
}

const QString &PageView::htmlOf(const PasteSource &from) const
{
    static const QString none;
    if (!from.mime || !from.fetched || !from.mime->hasHtml()) return none;
    Fetched &f = *from.fetched;
    if (!f.htmlDone) {
        f.htmlDone = true;
        // (a mime object can't say how big a format is without reading it: the size is checked on the one read, before anything is converted or parsed)
        if (from.mime->data(QStringLiteral("text/html")).size() <= kMostPastedHtml) {
            // (what the parser is given is the guarded page, never the page as it came)
            const QString safe = safeClipHtml(from.mime->html());
            const office::wml::GuardedHtml guarded = office::wml::guardHtml(safe);
            if (guarded.refusal != office::wml::HtmlRefusal::None) f.htmlRefused = true;
            else {
                f.html = guarded.html;
                if (safe.contains(QLatin1String("<table"), Qt::CaseInsensitive)) {
                    if (safe.size() <= office::wml::kMostClipHtmlBytes) f.rawHtml = safe;
                    else f.tableTooLarge = true;
                }
            }
        }
    }
    return f.html;
}

bool PageView::tableMayBeMadeHere() const
{
    return m_doc && !m_shapeEditor && !m_hf.active && !m_note.active && m_cursor.document() == m_doc->story() && !inEndnoteWords(m_cursor) && !inTable(m_cursor.block());
}

const std::optional<Clip> &PageView::tableClipOf(const PasteSource &from) const
{
    static const std::optional<Clip> none;
    if (!m_doc || !from.mime || !from.fetched || from.mime->hasFormat(fragmentFormat())) return none;
    htmlOf(from);
    Fetched &f = *from.fetched;
    if (f.tableTooLarge) {
        f.tableLeftOut = clipTableTooLargeNote();
        return none;
    }
    if (f.rawHtml.isEmpty()) return none;
    // (the table is made to fit the place the caret is in: made again when that is another width)
    const int width = int(std::lround(textWidthAt(*m_doc, m_cursor.selectionStart()) * 20));
    if (!f.tableDone || f.tableWidth != width) {
        f.tableDone = true;
        f.tableWidth = width;
        f.table.reset();
        f.tableLeftOut.clear();
        Clip clip;
        QString left;
        if (clipFromHtmlTable(f.rawHtml, &clip, &left, width)) f.table = clip;
        f.tableLeftOut = left;
    }
    return f.table;
}

bool PageView::tableRouteFor(const PasteSource &src, bool placeAllows) const
{
    if (!placeAllows || src.ours()) return false;
    // (the box of Set Default Paste for spreadsheet cells says As words: a page that is only cells is its words, as it always was)
    if (cellsPasteAsWords() && cellsOf(src)) return false;
    // (formatted text from a word processor is read from its RTF, which keeps its tables; only a spreadsheet's cells are read from the page's table first)
    if (rtfOf(src) && !clipIsFromSpreadsheet(src.mime.get())) return false;
    return tableClipOf(src).has_value();
}

bool PageView::htmlRefusedOf(const PasteSource &from) const
{
    if (!from.mime || !from.fetched || !from.mime->hasHtml()) return false;
    htmlOf(from);
    return from.fetched->htmlRefused;
}

const QString &PageView::textOf(const PasteSource &from) const
{
    static const QString none;
    if (!from.mime || !from.fetched) return none;
    // (a page that is refused has no text of its own to offer: the words of its markup stand for it)
    if (!from.mime->hasText() && !htmlRefusedOf(from)) return none;
    Fetched &f = *from.fetched;
    if (!f.textDone) {
        f.textDone = true;
        f.text = from.mime->hasText() ? from.mime->text() : office::wml::htmlPlainText(from.mime->html());
    }
    return f.text;
}

PageView::PasteSource PageView::sourceOfDrop(const QMimeData *mime) const
{
    PasteSource out;
    out.mime = std::shared_ptr<const QMimeData>(mime, [](const QMimeData *) {});
    out.cells = std::make_shared<CellsOfClip>();
    out.fetched = std::make_shared<Fetched>();
    return out;
}

// What a paste puts in, by the order: this program's own copy, then spreadsheet cells as their words (Paste Options and Paste Special make a table of them), then RTF, then HTML, then the words.
std::function<void()> PageView::putOf(const PasteSource &src)
{
    const std::function<void(QTextCursor &)> at = putAtOf(src, tableMayBeMadeHere(), inTable(m_cursor.block()));
    if (!at) return {};
    return [this, at] { at(m_cursor); };
}

// (`tableHere`: a table can be made at the place; `inTableHere`: the place is in a table of the document.)
std::function<void(QTextCursor &)> PageView::putAtOf(const PasteSource &src, bool tableHere, bool inTableHere)
{
    const QMimeData *mime = src.mime.get();
    PageView *self = this;
    if (src.ours()) return [self, clip = src.clip](QTextCursor &c) { pasteClip(*self->m_doc, c, clip); };
    // A page with a table in it is a table in the document (with the look the page gave it), except where a table can't be made (in a table of the document, a header, a footer, or a note), where its cells are the words, a row to a paragraph with tabs between the cells.
    if (tableRouteFor(src, tableHere)) {
        const Clip clip = *tableClipOf(src);
        return [self, clip](QTextCursor &c) { pasteClip(*self->m_doc, c, clip); };
    }
    // (Where no table can be made and the page has none of its words as text, its cells are rows of words, tabs between the cells.)
    if (!mime->hasText() && !tableHere && !inTableHere)
        if (const auto &cells = cellsOf(src)) {
            QString text;
            for (const QStringList &row : cells->rows) text += row.join(QLatin1Char('\t')) + QLatin1Char('\n');
            text.chop(1);
            return [self, text](QTextCursor &c) { pasteText(*self->m_doc, c, text); };
        }
    // (A page with a table in it and an RTF of its own beside it is formatted text of a word processor: its RTF comes first, as it did before tables of a page were read; a spreadsheet's cells are not)
    if (!htmlOf(src).isEmpty() && (!src.fetched->rawHtml.isEmpty() || src.fetched->tableTooLarge) && !clipIsFromSpreadsheet(mime))
        if (const auto &rtf = rtfOf(src)) {
            const Clip clip = *rtf;
            return [self, clip](QTextCursor &c) { pasteClip(*self->m_doc, c, clip); };
        }
    const bool cells = mime->hasText() && office::wml::mayBeClipTable(htmlOf(src), textOf(src));
    if (!cells) {
        if (const auto &rtf = rtfOf(src)) {
            const Clip clip = *rtf;
            return [self, clip](QTextCursor &c) { pasteClip(*self->m_doc, c, clip); };
        }
        if (!htmlOf(src).isEmpty()) {
            const QTextDocumentFragment fragment = QTextDocumentFragment::fromHtml(htmlOf(src));
            return [self, fragment](QTextCursor &c) { pasteFragment(*self->m_doc, c, fragment); };
        }
    }
    if (mime->hasText() || htmlRefusedOf(src)) {
        const QString text = textOf(src);
        return [self, text](QTextCursor &c) { pasteText(*self->m_doc, c, text); };
    }
    return {};
}

// What Replace puts in for ^c: the clipboard read once, as a paste reads it. A picture alone is kept as PNG once; the rest is made into what puts it in (one for a place where a table can be made, one for the others), each made when first asked for.
struct PageView::ReplaceFill {
    PasteSource src;
    std::function<void(QTextCursor &)> put[2];
    bool made[2] = {false, false};
    write::PreparedImage picture;
    bool onlyAPicture = false;
};

std::shared_ptr<PageView::ReplaceFill> PageView::clipboardFillForReplace()
{
    if (!m_doc) return nullptr;
    auto fill = std::make_shared<ReplaceFill>();
    fill->src = clipboardSource();
    const QMimeData *mime = fill->src.mime.get();
    if (!mime) return nullptr;
    const bool ours = fill->src.ours();
    if (!ours && mime->hasImage() && !mime->hasText() && !mime->hasHtml() && !hasRtfFormat(mime)) {
        const QImage image = jp::pictureFromMimeWithinLimits(mime);
        if (image.isNull() || write::prepareImage(image, &fill->picture) != write::PictureResult::Ok) return nullptr;
        fill->onlyAPicture = true;
        return fill;
    }
    // (Only plain words: Replace puts them in as it always did, in the look of the match.)
    return ours || hasRtfFormat(mime) || mime->hasHtml() ? fill : nullptr;
}

bool PageView::fillIsOnlyAPicture(const ReplaceFill &fill) { return fill.onlyAPicture; }

bool PageView::fillWithClipboard(ReplaceFill &fill, QTextCursor &at)
{
    if (!m_doc || at.isNull()) return false;
    QTextDocument *story = at.document();
    if (story != m_doc->story() && !m_doc->isSideStory(story)) return false;   // (a text box's words are put in as words)
    const int chars = story->characterCount(), place = at.position(), selected = at.selectionEnd() - at.selectionStart();   // (an edit block that is open does not count its steps yet: the text and the cursor tell)
    m_doc->pictureNotice.clear();
    if (fill.onlyAPicture) {
        const PictureWrapDefault layout = pictureWrapDefault();
        return write::insertPreparedImage(*m_doc, at, fill.picture, PictureWrap::Inline, layout.wrap != PictureWrap::Inline ? &layout : nullptr) == write::PictureResult::Ok;
    }
    const bool tableHere = story == m_doc->story() && !inEndnoteWords(at) && !inTable(at.block());
    const int which = tableHere ? 1 : 0;
    if (!fill.made[which]) {
        fill.made[which] = true;
        fill.put[which] = putAtOf(fill.src, tableHere, !tableHere && story == m_doc->story() && inTable(at.block()));
    }
    if (!fill.put[which]) return false;
    fill.put[which](at);
    return story->characterCount() != chars || at.position() != place || at.selectionEnd() - at.selectionStart() != selected;   // (a place that took none of it, a content control that is held, say, is as it was)
}

// Whether this paste is of the whole paragraphs that were just cut in this document, put at the start of a paragraph of it with changes tracked: the one copy on the clipboard, and no selection to replace.
bool PageView::pasteIsAMove(const PasteSource &src) const
{
    if (m_cutMove.token.isEmpty() || !m_doc || m_cutMove.docId != m_doc->id() || !m_doc->trackChanges() || m_cursor.hasSelection() || m_cursor.document() != m_doc->story()) return false;
    if (m_cutMove.pastedStep != 0 && m_doc->isStepDone(m_cutMove.pastedStep)) return false;   // (a cut is pasted as a move once, as long as that paste stands: an undone one leaves the cut as it was)
    if (m_cutMove.from.document() != m_doc->story() || !src.ours() || !src.mime->hasFormat(QString::fromLatin1(kCutTokenMime))) return false;
    return src.mime->data(QString::fromLatin1(kCutTokenMime)) == m_cutMove.token;
}

// The paste and the drop both end here: smart paste, one step, the note for the Paste Options button.
bool PageView::pasteSource(const PasteSource &src)
{
    const RouteName routeName(m_doc, tr("Paste"));
    const int pasteFrom = m_cursor.selectionStart(), pasteSelectionEnd = m_cursor.selectionEnd();
    const bool startedInTable = inTable(m_cursor.block()), noTableHere = !tableMayBeMadeHere();
    std::function<void()> put = putOf(src);
    if (!put) return false;
    // (Whole paragraphs cut here and pasted here are one move: the paste makes the two halves of it as part of its own step.)
    const bool ofTheCut = !m_cutMove.token.isEmpty() && src.ours() && src.mime->data(QString::fromLatin1(kCutTokenMime)) == m_cutMove.token;
    if (pasteIsAMove(src)) {
        const QTextCursor cutFrom = m_cutMove.from, cutTo = m_cutMove.to;
        const bool toEnd = m_cutMove.toEnd;
        put = [this, put, cutFrom, cutTo, toEnd, &src] {
            const int at = m_cursor.position();
            if (toEnd && src.ours() && m_cursor.position() == m_cursor.block().position()) {
                // (Paragraphs that ended the document are put in as whole paragraphs, with a mark of their own for the last: only a paste that is their move makes it, so any other paste makes the same text as a cut with changes not tracked.)
                Clip whole = src.clip;
                endClipWithAParagraph(whole);
                pasteClip(*m_doc, m_cursor, whole);
            } else {
                put();
            }
            recordParagraphMove(*m_doc, cutFrom.position(), cutTo.position(), at, m_cursor.position(), toEnd);
        };
    }
    if (htmlRefusedOf(src)) Q_EMIT notice(office::wml::htmlPasteRefusedNote());
    const bool ours = src.ours();
    const quint64 firstStep = m_doc->nextStepSerial();
    runPaste(smartCutPaste() && (!ours || src.clipWhole), put, pasteFrom);
    // (A cut is pasted as a move once: while this paste stands, a later paste of the same copy is a copy. Undone, the cut is as it was.)
    if (ofTheCut && (m_cutMove.pastedStep == 0 || !m_doc->isStepDone(m_cutMove.pastedStep)) && m_doc->nextStepSerial() > firstStep) m_cutMove.pastedStep = firstStep;
    if (!noTableHere && !startedInTable && !ours && !src.fetched->tableLeftOut.isEmpty() && (tableRouteFor(src, true) || src.fetched->tableTooLarge)) Q_EMIT notice(src.fetched->tableLeftOut);
    notePaste(pasteFrom, pasteSelectionEnd, src, startedInTable, false, noTableHere);
    caretMoved();
    return true;
}

void PageView::paste()
{
    const RouteName routeName(m_doc, tr("Paste"));
    if (refusePasteAtRanges()) return;
    if (pasteIntoFormField()) return;
    if (editsBlockedAtSelection()) return;
    if (m_shapeEditor) {
        m_shapeEditor->paste();
        return;
    }
    if (!m_doc) return;
    const int pasteFrom = m_cursor.selectionStart(), pasteSelectionEnd = m_cursor.selectionEnd();
    const PasteSource src = source();
    const QMimeData *mime = src.mime.get();
    if (!mime) return;
    const bool startedInTable = inTable(m_cursor.block());
    // A choice of cells: the clipboard's table, put where the choice says (nothing, not even a note of a paste, when it does not fit).
    if (m_choice.table >= 0 || m_choice.columns) {
        const auto &cells = cellsOf(src);
        const TablePaste how = m_choice.columns ? TablePaste::Overwrite : TablePaste(m_choice.table);
        if (!cells || (!m_choice.columns && !canPasteCells(*m_doc, m_cursor, how))) return;
        const quint64 stepsBefore = m_doc->nextStepSerial();
        m_doc->trackNotice.clear();
        const bool done = m_choice.columns ? write::pasteCellsAsColumns(*m_doc, m_cursor, *cells) : pasteCells(*m_doc, m_cursor, *cells, how);   // (one step of its own; it looks at every limit first, and a refusal has changed nothing)
        if (!m_doc->tableNotice.isEmpty()) Q_EMIT notice(m_doc->tableNotice);
        if (!m_doc->trackNotice.isEmpty() && m_doc->nextStepSerial() > stepsBefore) m_doc->noteUntrackedChange();   // (new columns are not recorded as tracked changes)
        m_doc->trackNotice.clear();
        if (!done) return;
        notePaste(pasteFrom, pasteSelectionEnd, src, startedInTable, true);
        caretMoved();
        return;
    }
    // Picture of the Cells: the picture the copy carries beside the cells when it has one, else the cells drawn; it goes in as any picture does (one step, tracked when changes are).
    if (m_choice.picture) {
        const auto &cells = cellsOf(src);
        if (!cells || src.ours()) return;
        QImage image;
        if (mime->hasImage()) image = jp::pictureFromMimeWithinLimits(mime);
        if (image.isNull()) image = cellsPicture(htmlOf(src), *cells);   // (drawn smaller, whole, when it would pass kMostCellsPicturePixels)
        insertPictureImage(image);
        return;
    }
    // A picture on the clipboard (a screenshot, say) goes in as a picture.
    if (!src.ours() && mime->hasImage() && !mime->hasText() && !mime->hasHtml() && !hasRtfFormat(mime)) {
        const QImage image = jp::pictureFromMimeWithinLimits(mime);
        if (image.isNull()) {
            Q_EMIT notice(QCoreApplication::translate("WriteWindow", "The picture on the clipboard is too large to use."));
            return;
        }
        insertPictureImage(image);
        return;
    }
    pasteSource(src);
}

// One step: the paste, and then, when a list choice was made, what it makes of the list items the paste put in.
void PageView::runPaste(bool smart, const std::function<void()> &put, int from)
{
    const quint64 stepsBefore = m_doc->nextStepSerial();
    m_doc->trackNotice.clear();
    m_doc->pictureNotice.clear();
    m_cursor.beginEditBlock();
    if (smart) smartPaste(*m_doc, m_cursor, put);
    else put();
    if (m_choice.list) applyListPaste(*m_doc, m_cursor, from, m_cursor.position(), *m_choice.list);
    m_cursor.endEditBlock();
    if (m_doc->endnoteSettlePending()) m_doc->settleEndnotes();   // (the references pasted are seen when the edit block ends: the notes are set for them then)
    // (A paste that made a change that is not recorded as a tracked change, as new columns are, says so once the step is made.)
    if (!m_doc->trackNotice.isEmpty() && m_doc->nextStepSerial() > stepsBefore) m_doc->noteUntrackedChange();
    m_doc->trackNotice.clear();
    // (A picture or a chart the document has no room for is left out of the paste, and the paste says so.)
    if (!m_doc->pictureNotice.isEmpty()) Q_EMIT notice(m_doc->pictureNotice);
}

void PageView::pasteListAs(ListPaste how)
{
    m_choice.list = how;
    paste();
    m_choice = PasteChoice();
}

bool PageView::caretBesideList() const
{
    if (!m_doc || m_cursor.document() != m_doc->story()) return false;
    const QTextBlock b = m_cursor.block();
    return listKindOf(*m_doc, b) != ListKind::None || (b.previous().isValid() && listKindOf(*m_doc, b.previous()) != ListKind::None);
}

bool PageView::clipboardMayHaveCells() const
{
    const QMimeData *mime = QApplication::clipboard()->mimeData();
    if (!m_doc || !mime || mime->hasFormat(fragmentFormat())) return false;
    const PasteSource from = clipboardSource();   // (read once for as long as the clipboard is what it is)
    return office::wml::mayBeClipTable(htmlOf(from), textOf(from));
}

bool PageView::clipboardHasCells() const
{
    return m_doc && cellsOf(clipboardSource()).has_value();
}

bool PageView::clipboardHasStyledTable() const
{
    const QMimeData *mime = QApplication::clipboard()->mimeData();
    if (!m_doc || m_shapeEditor || !mime || mime->hasFormat(fragmentFormat()) || !mime->hasHtml() || !tableMayBeMadeHere()) return false;
    return tableRouteFor(clipboardSource(), true);
}

bool PageView::canPasteCellsAs(TablePaste how) const
{
    return m_doc && !m_shapeEditor && canPasteCells(*m_doc, m_cursor, how) && clipboardHasCells();
}

void PageView::pasteCellsAs(TablePaste how)
{
    m_choice.table = int(how);
    paste();
    m_choice = PasteChoice();
}

bool PageView::canPasteCellsAsPicture() const
{
    return m_doc && !m_shapeEditor && !editsBlockedAtSelection() && clipboardHasCells();
}

void PageView::pasteCellsAsPicture()
{
    m_choice.picture = true;
    paste();
    m_choice = PasteChoice();
}

QString PageView::columnsRefusal() const
{
    if (!m_doc || m_shapeEditor) return QCoreApplication::translate("jp::write::Tables", "To paste cells as new columns, click in a table that has room for them.");
    const auto &cells = cellsOf(clipboardSource());
    if (!cells || cells->rows.isEmpty()) return QCoreApplication::translate("jp::write::Tables", "There are no cells to paste.");
    return whyNotPasteCellsAsColumns(*m_doc, m_cursor, int(cells->rows[0].size()), int(cells->rows.size()));
}

bool PageView::canPasteCellsAsColumns() const
{
    return columnsRefusal().isEmpty();
}

void PageView::pasteCellsAsColumns()
{
    m_choice.columns = true;
    paste();
    m_choice = PasteChoice();
}

bool PageView::canPaste(PasteKind kind) const
{
    return m_doc && canPasteFrom(clipboardSource(), kind);
}

bool PageView::canPasteFrom(const PasteSource &from, PasteKind kind) const
{
    const QMimeData *mime = from.mime.get();
    if (!m_doc || !mime) return false;
    const bool ours = mime->hasFormat(fragmentFormat()) && !from.clip.isEmpty();
    const bool rtf = !ours && hasRtfFormat(mime);   // (the names of the formats only: nothing is read to find out)
    switch (kind) {
    case PasteKind::Keep: return ours || rtf || mime->hasText() || mime->hasHtml() || mime->hasImage();
    case PasteKind::Merge: return ours || rtf || mime->hasHtml();
    case PasteKind::TextOnly: return ours || rtf || mime->hasText() || mime->hasHtml();
    case PasteKind::Rtf: return rtf;
    case PasteKind::Picture: return mime->hasImage();
    case PasteKind::Html: return mime->hasHtml();
    }
    return false;
}

void PageView::pasteAs(PasteKind kind)
{
    const RouteName routeName(m_doc, tr("Paste"));
    if (refusePasteAtRanges()) return;
    if (pasteIntoFormField()) return;
    if (editsBlockedAtSelection()) return;
    const PasteSource src = source();
    if (!m_doc || !canPasteFrom(src, kind)) return;
    const int pasteFrom = m_cursor.selectionStart(), pasteSelectionEnd = m_cursor.selectionEnd();
    const bool startedInTable = inTable(m_cursor.block()), noTableHere = !tableMayBeMadeHere();
    const QMimeData *mime = src.mime.get();
    const bool ours = src.ours();
    // A page the parser is not given is pasted as its text, whatever way was asked for.
    const bool refused = !ours && !rtfOf(src) && htmlRefusedOf(src);
    if (refused) {
        if (kind == PasteKind::Merge || kind == PasteKind::Html) kind = PasteKind::TextOnly;
        Q_EMIT notice(office::wml::htmlPasteRefusedNote());
    }
    auto put = [this, ours, pasteFrom, &src](const std::function<void()> &what) { runPaste(smartCutPaste() && (!ours || src.clipWhole), what, pasteFrom); };
    switch (kind) {
    case PasteKind::Keep:
        paste();
        return;
    case PasteKind::Merge: {
        const QTextDocumentFragment fragment = ours ? src.clip.fragment : rtfOf(src) ? rtfOf(src)->fragment : QTextDocumentFragment::fromHtml(htmlOf(src));
        put([&] { pasteMerged(*m_doc, m_cursor, fragment); });
        break;
    }
    case PasteKind::TextOnly: {
        const QString text = ours ? plainTextOf(src.clip.fragment) : ((mime->hasText() || refused) ? textOf(src) : rtfOf(src) ? plainTextOf(rtfOf(src)->fragment) : QTextDocumentFragment::fromHtml(htmlOf(src)).toPlainText());
        put([&] { pasteText(*m_doc, m_cursor, text); });
        break;
    }
    case PasteKind::Picture: {
        const QImage image = jp::pictureFromMimeWithinLimits(mime);
        if (image.isNull()) {
            Q_EMIT notice(QCoreApplication::translate("WriteWindow", "The picture on the clipboard is too large to use."));
            return;
        }
        insertPictureImage(image);
        return;
    }
    case PasteKind::Html: {
        const QTextDocumentFragment fragment = QTextDocumentFragment::fromHtml(htmlOf(src));
        put([&] { pasteFragment(*m_doc, m_cursor, fragment); });
        break;
    }
    case PasteKind::Rtf: {
        if (!rtfOf(src)) return;
        const Clip clip = *rtfOf(src);
        put([&] { pasteClip(*m_doc, m_cursor, clip); });
        break;
    }
    }
    notePaste(pasteFrom, pasteSelectionEnd, src, startedInTable, false, noTableHere);
    caretMoved();
}

// Notes what was pasted (for the Paste Options button), with a copy of what it was made from: the choices that follow paste that, not what the clipboard holds then.
void PageView::notePaste(int from, int selectionEnd, const PasteSource &made, bool startedInTable, bool asCells, bool noTableHere)
{
    PasteSource kept = made;
    if (!m_pasteAgain && made.mime) {
        auto copy = std::make_shared<QMimeData>();
        const QMimeData *mime = made.mime.get();
        if (mime->hasText()) copy->setText(textOf(made));
        if (mime->hasHtml()) copy->setHtml(!made.fetched || made.fetched->rawHtml.isEmpty() ? htmlOf(made) : made.fetched->rawHtml);
        if (made.fetched && !made.fetched->rtfBytes.isEmpty()) copy->setData(QStringLiteral("text/rtf"), made.fetched->rtfBytes);
        if (mime->hasImage()) {
            const QImage image = jp::pictureFromMimeWithinLimits(mime);
            if (!image.isNull()) copy->setImageData(image);
        }
        if (mime->hasFormat(fragmentFormat())) copy->setData(fragmentFormat(), mime->data(fragmentFormat()));
        if (clipIsFromSpreadsheet(mime)) copy->setData(QStringLiteral("application/x-jeffcrunch-cells"), QByteArray("1"));   // (the copy still says where it came from)
        kept.mime = copy;
    }
    m_lastPaste = LastPaste{from, selectionEnd, m_cursor.position(), m_doc ? m_doc->story()->revision() : -1, m_doc ? m_doc->story() : nullptr, m_doc && listBesidePaste(*m_doc, from, m_cursor.position()), asCells, startedInTable, false, false, kept};
    m_lastPaste.styledTable = !startedInTable && !noTableHere && kept.mime && !kept.mime->hasFormat(fragmentFormat()) && tableRouteFor(kept, true);
    if (kept.mime && !kept.mime->hasFormat(fragmentFormat()))
        m_lastPaste.offersCells = asCells || office::wml::mayBeClipTable(htmlOf(kept), textOf(kept));
}

bool PageView::pasteOptionsAvailable() const
{
    return m_doc && !editsBlockedAtSelection() && m_lastPaste.story == m_doc->story() && m_cursor.document() == m_doc->story() && !m_cursor.hasSelection() && m_cursor.position() == m_lastPaste.to &&
           m_doc->story()->revision() == m_lastPaste.revision && m_lastPaste.to > m_lastPaste.from;
}

// Takes the last paste back and pastes it again the way `again` says (from what it was made of); when that does nothing (it does not fit), the paste stands.
bool PageView::redoLastPaste(const std::function<void()> &again)
{
    const int from = m_lastPaste.from, selectionEnd = m_lastPaste.selectionEnd, to = m_lastPaste.to;
    const std::optional<PasteSource> made = m_lastPaste.source;
    const int pasted = m_doc->story()->revision();
    undo();
    if (m_doc->story() != m_lastPaste.story || m_doc->story()->revision() == pasted) return false;   // (the paste was not taken back: nothing is done on top of it)
    const int taken = m_doc->story()->revision();
    QTextCursor back(m_doc->story());
    back.setPosition(from);
    back.setPosition(std::max(from, selectionEnd), QTextCursor::KeepAnchor);
    m_cursor = back;
    m_pasteAgain = made;
    again();
    m_pasteAgain.reset();
    if (m_doc->story()->revision() == taken) {
        redo();
        if (m_cursor.position() == to && !m_cursor.hasSelection()) {
            m_lastPaste.revision = m_doc->story()->revision();
            m_lastPaste.story = m_doc->story();
        }
        return false;
    }
    return true;
}

bool PageView::changeLastPaste(PasteKind kind)
{
    if (!pasteOptionsAvailable() || !m_lastPaste.source || !canPasteFrom(*m_lastPaste.source, kind)) return false;
    return redoLastPaste([this, kind] { pasteAs(kind); });
}

bool PageView::changeLastPasteList(ListPaste how)
{
    if (!pasteOptionsAvailable() || !m_lastPaste.source || !canPasteFrom(*m_lastPaste.source, PasteKind::Keep) || !m_lastPaste.lists) return false;
    return redoLastPaste([this, how] { pasteListAs(how); });
}

bool PageView::changeLastPasteCells(TablePaste how)
{
    if (!pasteOptionsAvailable() || !m_lastPaste.offersCells || !m_lastPaste.source || !cellsOf(*m_lastPaste.source)) return false;
    QTextCursor there(m_doc->story());
    there.setPosition(m_lastPaste.from);
    if (!canPasteCells(*m_doc, there, how)) return false;
    return redoLastPaste([this, how] { pasteCellsAs(how); });
}

bool PageView::changeLastPasteCellsPicture()
{
    if (!pasteOptionsAvailable() || !m_lastPaste.offersCells || !m_lastPaste.source || !cellsOf(*m_lastPaste.source)) return false;
    return redoLastPaste([this] { pasteCellsAsPicture(); });
}

bool PageView::changeLastPasteColumns()
{
    if (!pasteOptionsAvailable() || !m_lastPaste.offersCells || !m_lastPaste.source) return false;
    const auto &cells = cellsOf(*m_lastPaste.source);
    QTextCursor there(m_doc->story());
    there.setPosition(m_lastPaste.from);
    if (!cells || cells->rows.isEmpty() || !whyNotPasteCellsAsColumns(*m_doc, there, int(cells->rows[0].size()), int(cells->rows.size())).isEmpty()) return false;
    return redoLastPaste([this] { pasteCellsAsColumns(); });
}

// The choices the button offers for the paste just made: how its formatting is kept, and, when it brought list items or cells, what to make of them.
QVector<jp::PasteChoice> PageView::pasteOfferChoices()
{
    QVector<jp::PasteChoice> out;
    auto add = [&out](const char *text, const char *name, int id, const std::function<void()> &run, bool separator = false) {
        out.push_back({QCoreApplication::translate("jp::write::PageView", text), QStringLiteral("%1%2").arg(QLatin1String(name)).arg(id), run, separator});
    };
    // (The cells are parsed, once, when the menu opens: what may be cells is cells only when it parses.)
    const bool cells = m_lastPaste.cells || (m_lastPaste.offersCells && m_lastPaste.source && cellsOf(*m_lastPaste.source));
    // A table that keeps the look the page gave it: that look, the document's own table style over the words, or the words alone.
    if (m_lastPaste.styledTable) {
        add(QT_TRANSLATE_NOOP("jp::write::PageView", "Keep Source Formatting"), "pasteOption", int(PasteKind::Keep), [this] { changeLastPaste(PasteKind::Keep); });
        if (cells) add(QT_TRANSLATE_NOOP("jp::write::PageView", "Match Destination Table Style"), "pasteCells", int(TablePaste::NewTable), [this] { changeLastPasteCells(TablePaste::NewTable); });
        add(QT_TRANSLATE_NOOP("jp::write::PageView", "Merge Formatting"), "pasteOption", int(PasteKind::Merge), [this] { changeLastPaste(PasteKind::Merge); });
        add(QT_TRANSLATE_NOOP("jp::write::PageView", "Keep Text Only"), "pasteOption", int(PasteKind::TextOnly), [this] { changeLastPaste(PasteKind::TextOnly); });
        if (cells) add(QT_TRANSLATE_NOOP("jp::write::PageView", "Picture of the Cells"), "pasteCellsPicture", 0, [this] { changeLastPasteCellsPicture(); });
        return out;
    }
    if (!m_lastPaste.cells) {
        add(QT_TRANSLATE_NOOP("jp::write::PageView", "Keep Source Formatting"), "pasteOption", int(PasteKind::Keep), [this] { changeLastPaste(PasteKind::Keep); });
        add(QT_TRANSLATE_NOOP("jp::write::PageView", "Merge Formatting"), "pasteOption", int(PasteKind::Merge), [this] { changeLastPaste(PasteKind::Merge); });
    }
    add(QT_TRANSLATE_NOOP("jp::write::PageView", "Keep Text Only"), "pasteOption", int(PasteKind::TextOnly), [this] { changeLastPaste(PasteKind::TextOnly); });
    if (m_lastPaste.lists) {
        add(QT_TRANSLATE_NOOP("jp::write::PageView", "Continue List"), "pasteList", int(ListPaste::Continue), [this] { changeLastPasteList(ListPaste::Continue); }, true);
        add(QT_TRANSLATE_NOOP("jp::write::PageView", "New List"), "pasteList", int(ListPaste::New), [this] { changeLastPasteList(ListPaste::New); });
        add(QT_TRANSLATE_NOOP("jp::write::PageView", "Merge List"), "pasteList", int(ListPaste::Merge), [this] { changeLastPasteList(ListPaste::Merge); });
    }
    if (cells) {
        if (m_lastPaste.inTable) {
            add(QT_TRANSLATE_NOOP("jp::write::PageView", "Nest Table"), "pasteCells", int(TablePaste::Nest), [this] { changeLastPasteCells(TablePaste::Nest); }, true);
            add(QT_TRANSLATE_NOOP("jp::write::PageView", "Merge Table"), "pasteCells", int(TablePaste::Merge), [this] { changeLastPasteCells(TablePaste::Merge); });
            add(QT_TRANSLATE_NOOP("jp::write::PageView", "Insert as New Rows"), "pasteCells", int(TablePaste::NewRows), [this] { changeLastPasteCells(TablePaste::NewRows); });
            const office::wml::ClipTable *parsed = m_lastPaste.source && cellsOf(*m_lastPaste.source) ? &*cellsOf(*m_lastPaste.source) : nullptr;
            QTextCursor there(m_doc->story());
            there.setPosition(m_lastPaste.from);
            if (parsed && !parsed->rows.isEmpty() && whyNotPasteCellsAsColumns(*m_doc, there, int(parsed->rows[0].size()), int(parsed->rows.size())).isEmpty())
                add(QT_TRANSLATE_NOOP("jp::write::PageView", "Insert as New Columns"), "pasteColumns", 0, [this] { changeLastPasteColumns(); });
            add(QT_TRANSLATE_NOOP("jp::write::PageView", "Overwrite Cells"), "pasteCells", int(TablePaste::Overwrite), [this] { changeLastPasteCells(TablePaste::Overwrite); });
        } else {
            add(QT_TRANSLATE_NOOP("jp::write::PageView", "Table"), "pasteCells", int(TablePaste::NewTable), [this] { changeLastPasteCells(TablePaste::NewTable); }, true);
        }
        add(QT_TRANSLATE_NOOP("jp::write::PageView", "Picture of the Cells"), "pasteCellsPicture", 0, [this] { changeLastPasteCellsPicture(); });
    }
    return out;
}

void PageView::updatePasteButton()
{
    QRect r;
    if (!pasteOptionsAvailable() || !caretRect(&r)) {
        m_pasteOffer->hide();
        return;
    }
    m_pasteOffer->setDescription(QCoreApplication::translate("jp::write::PageView", "How the pasted content is kept. Tap the %1 key after a paste to open it.").arg(pasteOptionsKeyName()));
    m_pasteOffer->showAt(r);
}

void PageView::selectAll()
{
    if (m_shapeEditor) {
        m_shapeEditor->selectAll();
        return;
    }
    if (!m_doc) return;
    if (m_selectObjectsMode) {
        selectObjectsOfPage();
        return;
    }
    m_cursor.select(QTextCursor::Document);
    caretMoved();
}

void PageView::insertText(const QString &typed)
{
    if (!m_doc) return;
    QString text = typed;
    // (Words that arrive with a line or paragraph break or a tab, from an input method or typing from afar, go into a control of a protected form without them: the control holds the words of one paragraph.)
    if (m_formsOnly && m_cursor.document() == m_doc->story() && write::controlFillOpen(*m_doc, m_cursor.document(), m_cursor.selectionStart(), m_cursor.selectionEnd())) {
        QString kept;
        for (const QChar ch : typed)
            if (ch != QLatin1Char('\n') && ch != QLatin1Char('\r') && ch != QLatin1Char('\t') && ch != QChar(QChar::ParagraphSeparator) && ch != QChar(QChar::LineSeparator)) kept += ch;
        if (kept.isEmpty()) return;
        text = kept;
    }
    releaseNumbers();   // (typed text goes where the caret is: the picked numbers are let go first)
    {
        // (The place the letters land: the selection they replace, else the caret, with overtype as far as the letters it takes.)
        int from = m_cursor.selectionStart(), to = m_cursor.selectionEnd();
        if (m_cursor.hasSelection() && !m_typingReplaces) from = to;
        else if (m_overtype && !m_cursor.hasSelection()) {
            const QTextBlock b = m_cursor.block();
            to = from + std::max(0, std::min<int>(b.position() + b.length() - 1 - from, int(text.size())));
        }
        if (fillBlockedAt(m_cursor.document(), from, to)) return;
    }
    if (m_cursor.hasSelection() && !m_typingReplaces) {
        m_cursor.setPosition(m_cursor.selectionEnd());
    } else if (m_overtype && !m_cursor.hasSelection()) {
        // Overtype: the letters typed take the place of those after the caret, as far as the paragraph goes.
        const QTextBlock b = m_cursor.block();
        const int room = b.position() + b.length() - 1 - m_cursor.position();
        const int n = std::min<int>(room, int(text.size()));
        if (n > 0) m_cursor.setPosition(m_cursor.position() + n, QTextCursor::KeepAnchor);
    }
    Settings &st = Settings::get();
    write::AutoOptions auto_;
    auto_.correct = st.value(QStringLiteral("proof/autocorrect"), true).toBool();
    auto_.quotes = st.value(QStringLiteral("proof/smartQuotes"), true).toBool();
    auto_.format = st.value(QStringLiteral("proof/autoformat"), true).toBool();
    auto_.links = st.value(QStringLiteral("proof/autolink"), true).toBool();
    if (m_overtype) auto_ = write::AutoOptions{false, false, false, false, {}, nullptr};
    auto_.record = &m_autoFix;
    if (partsOpen()) auto_.blocked = [this](int from, int to) { return editsBlockedAt(m_cursor.document(), from, to); };   // (an automatic change reaches back over words already typed: each range is judged)
    const bool continues = m_typedOpen && !m_repeatingTyping && !m_cursor.hasSelection() && m_cursor.position() == m_typedEnd && m_cursor.document() == m_typedStory;
    const int from = m_cursor.hasSelection() ? m_cursor.selectionStart() : m_cursor.position();
    if (m_repeatingTyping) auto_ = write::AutoOptions{false, false, false, false, {}, nullptr};   // (the run holds what typing made of the words: they go in as they are)
    {
        const WriteDoc::StepName stepName(*m_doc, tr("Typing"));
        write::typeText(*m_doc, m_cursor, text, auto_);
    }
    noteAutoFix();
    if (!m_repeatingTyping) {
        m_typedEnd = m_cursor.position();
        m_typedStory = m_cursor.document();
        m_typedOpen = true;
        if (!continues) m_typedStart = from;
        // The run is kept as the text came out (a word the corrections changed is what they made it), so that Repeat puts it in as one edit.
        const bool had = !m_typedRun.isEmpty();
        if (!continues || had) {
            m_typedRun = typedText();
            if (!continues || m_typedRun.isEmpty()) Q_EMIT typedRunChanged();
        }
    }
    caretMoved();
}

QString PageView::typedText() const
{
    if (!m_typedStory || m_typedEnd <= m_typedStart || m_typedEnd - m_typedStart > kMaxTypedRun) return QString();
    QTextCursor t(m_typedStory);
    t.setPosition(m_typedStart);
    t.setPosition(m_typedEnd, QTextCursor::KeepAnchor);
    const QString words = t.selectedText();
    // (Only letters: a run with a paragraph break or a piece kept as XML in it is not kept.)
    if (words.size() != m_typedEnd - m_typedStart || words.contains(QChar::ParagraphSeparator) || words.contains(QChar::ObjectReplacementCharacter)) return QString();
    return words;
}

void PageView::endTypedRun()
{
    m_typedOpen = false;
    m_typedStory = nullptr;
}

void PageView::repeatTyping(const QString &run)
{
    if ((rangesOpen() ? m_searchBlocks > 0 : editsBlocked()) || !m_doc || run.isEmpty() || run.size() > kMaxTypedRun) return;   // (under protection for forms, insertText judges the place the run lands)
    if (m_shapeEditor) {   // (typing goes where the person is editing)
        m_shapeEditor->insertPlainText(run);
        return;
    }
    m_doc->startNewStep();
    {
        const WriteDoc::StepGroup group(*m_doc);
        m_repeatingTyping = true;
        insertText(run);
        m_repeatingTyping = false;
    }
    m_doc->startNewStep();
}

// ---- the keyboard

void PageView::typeKey(int key, Qt::KeyboardModifiers m)
{
    // (A Backspace at the end of the run takes letters off it; every other key ends it.)
    const bool shorten = key == Qt::Key_Backspace && !(m & Qt::ControlModifier) && !m_typedRun.isEmpty() && m_typedOpen && !m_cursor.hasSelection() && m_cursor.position() == m_typedEnd && m_cursor.document() == m_typedStory;
    const int runEnd = m_typedEnd;
    QTextDocument *runStory = m_typedStory;
    endTypedRun();
    // Enter with an object of another app selected edits it (what a double click does).
    if (m_doc && (key == Qt::Key_Return || key == Qt::Key_Enter) && !(m & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier)) && !m_hf.active && !m_note.active) {
        // (an object of another app is one character of the text: selected when that character, alone, is)
        const int selected = m_cursor.hasSelection() && m_cursor.document() == m_doc->story() && m_cursor.selectionEnd() == m_cursor.selectionStart() + 1 ? m_cursor.selectionStart() : -1;
        if (selected >= 0 && objectAt(*m_doc, selected)) {
            Q_EMIT editObjectWanted(selected);
            return;
        }
    }
    if (keyEditsBlocked(key, m, key == Qt::Key_Backspace || key == Qt::Key_Delete)) {   // (only the keys that move the caret)
        switch (key) {
        case Qt::Key_Left: case Qt::Key_Right: case Qt::Key_Up: case Qt::Key_Down: case Qt::Key_Home: case Qt::Key_End: case Qt::Key_PageUp: case Qt::Key_PageDown: break;
        default: return;
        }
    }
    if (!m_doc) return;
    if (m_extend) {   // (the keys that move the caret extend the selection, as with Shift)
        switch (key) {
        case Qt::Key_Left: case Qt::Key_Right: case Qt::Key_Up: case Qt::Key_Down: case Qt::Key_Home: case Qt::Key_End: case Qt::Key_PageUp: case Qt::Key_PageDown: m |= Qt::ShiftModifier; break;
        default: break;
        }
    }
    m_movedFrom = m_cursor.position();
    const bool shift = m & Qt::ShiftModifier, ctrl = m & Qt::ControlModifier;
    const QTextCursor::MoveMode mode = shift ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor;
    if (!shift && !ctrl && ((key == Qt::Key_Space || key == Qt::Key_Return || key == Qt::Key_Enter) || (key == Qt::Key_Down && (m & Qt::AltModifier)))) {
        QRect r;
        const QPoint where = caretRect(&r) ? viewport()->mapToGlobal(r.bottomLeft()) : QCursor::pos();
        if (activateControlAtCaret(key, where)) return;
    }
    switch (key) {
    case Qt::Key_Left:
        if (ctrl) m_cursor.movePosition(QTextCursor::PreviousWord, mode);
        else moveCursor(m_cursor, QTextCursor::PreviousCharacter, shift);
        caretMoved();
        break;
    case Qt::Key_Right:
        if (ctrl) m_cursor.movePosition(QTextCursor::NextWord, mode);
        else moveCursor(m_cursor, QTextCursor::NextCharacter, shift);
        caretMoved();
        break;
    case Qt::Key_Up:
    case Qt::Key_Down: {
        const int dir = key == Qt::Key_Up ? -1 : 1;
        if (ctrl) {
            m_cursor.movePosition(dir < 0 ? QTextCursor::PreviousBlock : QTextCursor::NextBlock, mode);
            caretMoved();
        } else {
            // Up from a note's first line and Down from its last leave it, for the text, just after its reference.
            if (m_note.active && !shift && !m_cursor.hasSelection() && noteLineAtEdge(dir)) {
                leaveNote(true);
                break;
            }
            const int to = moveVertical(m_cursor.position(), dir);
            // Up from the first line of an endnote and Down from its last leave it, for the text just after its reference.
            if (!m_note.active && !m_hf.active && !shift && !m_cursor.hasSelection()) {
                const EndnoteSpan span = endnoteSpanAt(m_doc->story(), m_cursor.position());
                int id = 0;
                if (span.valid && span.editable && (to < span.textFrom || to > span.textTo || to == m_cursor.position()) && m_doc->endnoteIdOf(m_doc->story()->findBlock(m_cursor.position()), &id)) {
                    leaveEndnote(id);
                    break;
                }
            }
            m_cursor.setPosition(to, mode);
            caretMoved(true);
        }
        break;
    }
    case Qt::Key_Home:
        if (ctrl) m_cursor.movePosition(QTextCursor::Start, mode);
        else m_cursor.setPosition(lineEdge(m_cursor.position(), false), mode);
        caretMoved();
        break;
    case Qt::Key_End:
        if (ctrl) m_cursor.movePosition(QTextCursor::End, mode);
        else m_cursor.setPosition(lineEdge(m_cursor.position(), true), mode);
        caretMoved();
        break;
    case Qt::Key_PageUp:
    case Qt::Key_PageDown: {
        const int dir = key == Qt::Key_PageUp ? -1 : 1;
        QRect r;
        if (!caretRect(&r)) break;
        const int step = std::max(40, viewport()->height() - 60);
        const int before = verticalScrollBar()->value();
        verticalScrollBar()->setValue(before + dir * step);
        const int moved = verticalScrollBar()->value() - before;
        // (The caret has moved up the window by what the window scrolled; it goes on by the rest of the step.)
        const Hit hit = hitAt(QPoint(r.x(), std::clamp(r.center().y() + dir * step - moved, 0, viewport()->height() - 1)));
        const int at = positionAt(hit);
        if (at >= 0) m_cursor.setPosition(at, mode);
        if (dir > 0 && moved == 0 && !pagesComplete()) paginateAll();
        caretMoved(true);
        break;
    }
    case Qt::Key_Backspace: {
        const WriteDoc::StepName stepName(*m_doc, tr("Delete"));
        deleteBack(*m_doc, m_cursor, ctrl);
        write::restoreEmptyPlaceholder(*m_doc, m_cursor.position());
        if (shorten) {
            const int gone = runEnd - m_cursor.position();
            if (gone > 0 && gone <= m_typedRun.size() && m_cursor.document() == runStory) {
                m_typedRun.chop(gone);
                m_typedEnd = m_cursor.position();
                m_typedStory = runStory;
                m_typedOpen = !m_typedRun.isEmpty();
                if (m_typedRun.isEmpty()) Q_EMIT typedRunChanged();
            }
        }
        caretMoved();
        break;
    }
    case Qt::Key_Delete: {
        const WriteDoc::StepName stepName(*m_doc, tr("Delete"));
        deleteForward(*m_doc, m_cursor, ctrl);
        write::restoreEmptyPlaceholder(*m_doc, m_cursor.position());
        caretMoved();
        break;
    }
    case Qt::Key_Return:
    case Qt::Key_Enter: {
        const WriteDoc::StepName stepName(*m_doc, ctrl ? tr("Page Break") : tr("Typing"));
        if (ctrl) insertPageBreak(*m_doc, m_cursor);
        else if (shift) write::insertText(*m_doc, m_cursor, QString(QChar(QChar::LineSeparator)));
        else {
            write::AutoOptions auto_;
            auto_.format = Settings::get().value(QStringLiteral("proof/autoformat"), true).toBool();
            if (partsOpen()) auto_.blocked = [this](int from, int to) { return editsBlockedAt(m_cursor.document(), from, to); };
            if (!write::enterAfterRule(*m_doc, m_cursor, auto_)) {
                insertParagraph(*m_doc, m_cursor);
                write::forgetAutomaticLanguage(*m_doc, m_cursor);   // (a paragraph made by Enter is not given a language the program guessed)
            }
        }
        caretMoved();
        break;
    }
    case Qt::Key_Tab: {
        const WriteDoc::StepName stepName(*m_doc, tr("Typing"));
        insertTab(*m_doc, m_cursor, false);
        caretMoved();
        break;
    }
    case Qt::Key_Backtab: {
        const WriteDoc::StepName stepName(*m_doc, tr("Typing"));
        insertTab(*m_doc, m_cursor, true);
        caretMoved();
        break;
    }
    case Qt::Key_Escape:
        if (m_hf.active) {
            leaveHeaderFooter();
            break;
        }
        if (m_note.active) {
            leaveNote(true);
            break;
        }
        if (int id = 0; !m_hf.active && !m_cursor.hasSelection() && inEndnoteWords(m_cursor) && m_doc->endnoteIdOf(m_doc->story()->findBlock(m_cursor.position()), &id)) {
            leaveEndnote(id);
            break;
        }
        if (m_cursor.hasSelection()) {
            m_cursor.clearSelection();
            caretMoved();
        }
        break;
    default:
        break;
    }
}

void PageView::setPasteOptionsKeyForTest(int key) { PasteOffer::setKeyForTest(key); }
int PageView::pasteOptionsKey() { return PasteOffer::key(); }

QString PageView::pasteOptionsKeyName()
{
    return pasteOptionsKey() == Qt::Key_Meta ? QCoreApplication::translate("jp::write::PageView", "Control") : QCoreApplication::translate("jp::write::PageView", "Ctrl");
}

bool PageView::event(QEvent *e)
{
    // A shortcut, or the window losing the keyboard, is something between the press of the key and its release.
    if (e->type() == QEvent::WindowDeactivate || e->type() == QEvent::FocusOut) m_pasteOffer->cancelTap();
    // Select Objects goes when the window or the view loses the keyboard (a menu opening does not take it).
    if (e->type() == QEvent::WindowDeactivate || (e->type() == QEvent::FocusOut && static_cast<QFocusEvent *>(e)->reason() != Qt::PopupFocusReason)) setSelectObjectsMode(false);
    if (e->type() == QEvent::ShortcutOverride) m_pasteOffer->shortcutOverride(static_cast<QKeyEvent *>(e));
    return QAbstractScrollArea::event(e);
}

bool PageView::openPasteOptions()
{
    if (!pasteOptionsAvailable() || !m_pasteOffer->isShown()) return false;
    Q_EMIT notice(tr("Paste Options. Use the arrow keys and Enter to choose, or Esc to leave them."));
    return m_pasteOffer->openMenu();
}

bool PageView::endPasteOptions()
{
    if (!pasteOptionsAvailable()) return false;
    m_lastPaste = LastPaste();
    updatePasteButton();
    return true;
}

void PageView::keyReleaseEvent(QKeyEvent *e)
{
    if (m_pasteOffer->wasTap(e) && openPasteOptions()) {
        e->accept();
        return;
    }
    QAbstractScrollArea::keyReleaseEvent(e);
}

void PageView::keyPressEvent(QKeyEvent *e)
{
    if (!m_doc) {
        e->ignore();
        return;
    }
    if (e->key() == Qt::Key_Escape && m_guideDrag.active) {
        cancelGuideDrag();
        e->accept();
        return;
    }
    // The menu of the picked picture, shape, or text box from the keyboard, where it is. (The platforms that send the Menu key on as a request of their own send it after this, and the window ignores
    // a request while its menu is open.)
    if ((e->key() == Qt::Key_Menu || (e->key() == Qt::Key_F10 && e->modifiers() == Qt::ShiftModifier)) && selectedPictureForCommands() >= 0 && !m_shapeEditor) {
        m_contextAt = -1;
        Q_EMIT contextMenuWanted(menuAnchor());
        e->accept();
        return;
    }
    // The Ctrl key tapped by itself after a paste opens the Paste Options (anything else between its press and release, and it is no tap); Esc ends the offer, and then does what it does besides.
    m_pasteOffer->keyPressed(e, pasteOptionsAvailable());
    if (e->key() == Qt::Key_Escape && e->modifiers() == Qt::NoModifier) endPasteOptions();
    if (e->key() == Qt::Key_Escape && e->modifiers() == Qt::NoModifier && m_extend) {
        leaveExtendMode();   // (the selection stays)
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape && e->modifiers() == Qt::NoModifier && m_selectObjectsMode) {
        setSelectObjectsMode(false);
        e->accept();
        return;
    }
    if (numbersPicked()) {
        // The numbers are picked out: Escape lets them go and does nothing else. Any other key lets them go first and then acts as it does at the caret (typing types, Delete deletes, an arrow moves);
        // a key that is only a modifier changes nothing. (The commands of the look of characters are the window's own, by their shortcuts.)
        if (e->key() == Qt::Key_Escape && e->modifiers() == Qt::NoModifier) {
            releaseNumbers();
            e->accept();
            return;
        }
        if (e->key() != Qt::Key_Shift && e->key() != Qt::Key_Control && e->key() != Qt::Key_Alt && e->key() != Qt::Key_Meta) releaseNumbers();
    }
    if (cropOn()) {
        // The crop frame is up: Esc and Enter are the crop's own, and the keys that only scroll or are only a modifier change nothing; any other key ends the crop first (it stays) and then acts as usual.
        const int k = e->key();
        const bool own = k == Qt::Key_Escape || k == Qt::Key_Return || k == Qt::Key_Enter || k == Qt::Key_PageUp || k == Qt::Key_PageDown || k == Qt::Key_Shift || k == Qt::Key_Control ||
                         k == Qt::Key_Alt || k == Qt::Key_Meta;
        if (!own) setCropMode(false);
    }
    if (m_selectObjectsMode) {
        // Select Objects: the keys work on the chosen objects, never on the words. Delete and Backspace remove the chosen objects (one step); Select All chooses the objects of the page; the rest do nothing
        // (a shortcut with Ctrl goes on to the window's commands, and each of them ends the mode).
        if (e->matches(QKeySequence::SelectAll)) selectAll();
        else if (e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace) deleteSelectedObjects();
        else if (e->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)) {
            e->ignore();
            return;
        }
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape && m_linkFrom >= 0) {
        m_linkFrom = -1;
        viewport()->unsetCursor();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape && m_editWrap) {
        setEditWrap(false);
        Q_EMIT caretChanged();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape && m_editPoints) {
        m_editPoints = false;
        viewport()->update();
        Q_EMIT caretChanged();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape && !m_shapeDraw.isEmpty()) {
        // (the shape tool is put down; a shape begun is let go)
        m_shapeDraw.clear();
        m_toolDrag = ToolDrag();
        m_hoverCursorShape = -1;
        viewport()->setCursor(Qt::IBeamCursor);
        viewport()->update();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape && m_tableTool != TableTool::None) {
        // (the pen or the eraser is put down; a line begun is let go)
        m_toolDrag = ToolDrag();
        setTableTool(TableTool::None);
        viewport()->update();
        e->accept();
        return;
    }
    if (cropOn() && (e->key() == Qt::Key_Escape || e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter)) {
        // (Esc in a pull lets the pull go and stays in the crop; otherwise Esc or Enter ends the crop, which stays as it was cropped)
        if (m_cropDrag.active && e->key() == Qt::Key_Escape) {
            m_cropDrag = CropDrag();
            viewport()->update();
        } else {
            setCropMode(false);
        }
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape && m_pictureDrag.active) {
        // (a pull of an object, or a size of it, is let go: it stays where it was, with no step to undo)
        m_pictureDrag = PictureDrag();
        viewport()->update();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape && m_tableMove.active) {
        // (a pull of the table by its move handle is let go: nothing is changed)
        m_tableMove = TableMove();
        viewport()->update();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape && m_columnDrag.active) {
        // (a pull of a border or of the table's handle is let go: nothing is changed)
        m_columnDrag.active = false;
        viewport()->update();
        e->accept();
        return;
    }
    if (formKey(e)) {
        e->accept();
        return;
    }
    if ((e->key() == Qt::Key_Left || e->key() == Qt::Key_Right || e->key() == Qt::Key_Up || e->key() == Qt::Key_Down) && nudgeSelectedObjects(e->key(), e->modifiers())) {
        e->accept();
        return;
    }
    if (e->key() != Qt::Key_Shift && e->key() != Qt::Key_Control && e->key() != Qt::Key_Alt && e->key() != Qt::Key_Meta) m_nudgeSession = 0;   // (any other key ends a run of arrow keys)
    const bool entersText = e->key() == Qt::Key_Backspace || e->key() == Qt::Key_Delete || (!e->text().isEmpty() && e->text()[0].isPrint() && !(e->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)));
    if (keyEditsBlocked(e->key(), e->modifiers(), entersText)) {
        // (only the keys that move the caret)
        switch (e->key()) {
        case Qt::Key_Left: case Qt::Key_Right: case Qt::Key_Up: case Qt::Key_Down: case Qt::Key_Home: case Qt::Key_End: case Qt::Key_PageUp: case Qt::Key_PageDown:
            typeKey(e->key(), e->modifiers());
            e->accept();
            return;
        default:
            e->ignore();
            return;
        }
    }
    // (AltGr is Ctrl and Alt together on some systems: a letter it makes is typed like any other.)
    const bool altGr = (e->modifiers() & Qt::ControlModifier) && (e->modifiers() & Qt::AltModifier) && !e->text().isEmpty() && e->text()[0].isPrint();
    if (hasMoreRanges() && (altGr || !(e->modifiers() & (Qt::ControlModifier | Qt::MetaModifier | Qt::AltModifier)))) {
        // Several ranges: Delete and Backspace take all of them out, and a letter typed takes the place of all of them, as one step.
        endTypedRun();
        if ((e->key() == Qt::Key_Backspace || e->key() == Qt::Key_Delete) && replaceRanges(QString())) {
            e->accept();
            return;
        }
        if (!e->text().isEmpty() && e->text()[0].isPrint() && replaceRanges(e->text())) {
            e->accept();
            return;
        }
    }
    if (keyOnSelectedShape(e, nullptr) == SelectedShapeKey::Begin && selectedPictureForCommands() >= 0 && beginShapeTextEdit()) {
        e->accept();
        return;
    }
    switch (e->key()) {
    case Qt::Key_Left: case Qt::Key_Right: case Qt::Key_Up: case Qt::Key_Down: case Qt::Key_Home: case Qt::Key_End: case Qt::Key_PageUp: case Qt::Key_PageDown:
    case Qt::Key_Backspace: case Qt::Key_Delete: case Qt::Key_Return: case Qt::Key_Enter: case Qt::Key_Tab: case Qt::Key_Backtab: case Qt::Key_Escape:
        typeKey(e->key(), e->modifiers());
        e->accept();
        return;
    default:
        break;
    }
    if (e->key() == Qt::Key_F3 && (e->modifiers() & Qt::ControlModifier) && !(e->modifiers() & (Qt::AltModifier | Qt::MetaModifier))) {
        if (e->modifiers() & Qt::ShiftModifier) pasteSpike();
        else cutToSpike();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Insert && m_insertKeyOvertype && !(e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier))) {
        m_overtype = !m_overtype;
        Q_EMIT notice(m_overtype ? tr("Overtype: typing replaces the letters after the caret. Press Insert to go back.") : tr("Insert: typing pushes the letters after the caret along."));
        e->accept();
        return;
    }
    // Text: not a shortcut (Ctrl alone), and not a control character.
    const QString text = e->text();
    const bool shortcut = (e->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)) && !(e->modifiers() & Qt::AltModifier);
    // A shape or text box that is selected takes the words typed: they go in it, in place.
    QString typedOnShape;
    if (!shortcut && keyOnSelectedShape(e, &typedOnShape) == SelectedShapeKey::BeginTyped && selectedPictureForCommands() >= 0 && beginShapeTextEdit(typedOnShape)) {
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Space && !(e->modifiers() & ~Qt::KeypadModifier) && activateControlAtCaret(Qt::Key_Space, QPoint())) {   // (Space flips a check box the caret is in)
        e->accept();
        return;
    }
    if (!text.isEmpty() && !shortcut && text[0].isPrint()) {
        insertText(text);
        e->accept();
        return;
    }
    e->ignore();
}

void PageView::inputMethodEvent(QInputMethodEvent *e)
{
    m_pasteOffer->cancelTap();
    if (!m_doc || m_selectObjectsMode) {
        if (m_composing.clear()) viewport()->update();
        return;
    }
    // What is still being composed is drawn at the caret, where it can be typed at all; the document changes when the input method commits.
    const auto keepComposing = [&](bool open) {
        const bool changed = m_composing.take(*e), refused = !open && m_composing.clear();
        if (!changed && !refused) return;
        viewport()->update();
        updateMicroFocus(Qt::ImCursorRectangle);
    };
    write::FormField entry;
    keepComposing(!e->preeditString().isEmpty() && (formEntryField(&entry) || !editsBlockedAtSelection()));
    if (write::FormField f; !e->commitString().isEmpty() && formEntryField(&f)) {   // (what an input method commits in a text field is a fill of it, protected or not)
        enterInFormField(f, -1, e->commitString());
        e->accept();
        return;
    }
    if (editsBlockedAtSelection()) return;
    if (!e->commitString().isEmpty() && replaceRanges(e->commitString())) {
        e->accept();
        return;
    }
    if (!e->commitString().isEmpty()) insertText(e->commitString());
    e->accept();
}

bool PageView::composingPlace(QRectF *caret, QRectF *bounds, ComposingText::Look *look)
{
    QRect r;
    if (!m_doc || !positionRect(m_cursor.selectionStart(), &r)) return false;
    *caret = r;
    *bounds = viewport()->rect();
    for (const QRectF &page : m_rects) {   // (on the paper it is typed on)
        const QRectF shown = page.translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
        if (shown.contains(r.center())) *bounds = shown.intersected(*bounds);
    }
    const QTextCharFormat f = write::typingFormat(m_cursor);
    look->font = f.font().resolve(m_doc->story()->defaultFont());
    const double points = look->font.pointSizeF();
    look->font.setPixelSize(std::max(1, int(std::lround(points > 0 ? std::min(points * scale(), double(r.height())) : r.height() * 0.75))));
    look->ink = f.foreground().style() == Qt::NoBrush ? QColor(Qt::black) : f.foreground().color();
    return true;
}

QVariant PageView::inputMethodQuery(Qt::InputMethodQuery q) const
{
    switch (q) {
    case Qt::ImEnabled: return m_doc != nullptr;
    case Qt::ImCursorRectangle: {
        QRect r;
        auto *view = const_cast<PageView *>(this);
        ComposingText::Look look;
        if (QRectF at, bounds; m_composing.active() && view->composingPlace(&at, &bounds, &look)) return m_composing.caretRect(at, bounds, look).toAlignedRect();
        if (view->caretRect(&r)) return r;
        return QRect();
    }
    case Qt::ImCursorPosition: return m_cursor.positionInBlock();
    case Qt::ImSurroundingText: return m_cursor.block().text();
    case Qt::ImCurrentSelection: return m_cursor.selectedText();
    default: return QVariant();
    }
}

// ---- the mouse

void PageView::mousePressEvent(QMouseEvent *e)
{
    if (!m_doc) return;
    setFocus(Qt::MouseFocusReason);
    m_composing.finish();
    if (e->button() == Qt::LeftButton && !m_guideDrag.active) {
        // A press on a guide takes it up (back on its ruler it is let go).
        bool horizontal = true;
        const int guide = guideAt(e->position().toPoint(), &horizontal);
        if (guide >= 0 && beginGuideDrag(horizontal, guide)) {
            m_guideDrag.byView = true;
            e->accept();
            return;
        }
    }
    m_movedFrom = -1;   // (a click has no way it went)
    m_nudgeSession = 0;
    if (m_extend && e->button() == Qt::LeftButton && !(e->modifiers() & Qt::ShiftModifier)) {
        // In extend mode a click goes on from where the selection began, as a click with Shift does.
        QMouseEvent shifted(e->type(), e->position(), e->globalPosition(), e->button(), e->buttons(), e->modifiers() | Qt::ShiftModifier);
        mousePressEvent(&shifted);
        e->accept();
        return;
    }
    if (m_selectObjectsMode && e->button() == Qt::LeftButton) {
        m_marquee.active = true;
        m_marquee.from = m_marquee.to = e->position().toPoint();
        e->accept();
        return;
    }
    if (m_linkFrom >= 0) {
        // Create Link is waiting for the box that follows: this click names it (or, on no box that can, leaves the link).
        const int from = m_linkFrom, to = pictureAtPoint(e->position().toPoint());
        m_linkFrom = -1;
        viewport()->unsetCursor();
        if (e->button() == Qt::LeftButton && to >= 0) {
            m_doc->pictureNotice.clear();
            const WriteDoc::StepName stepName(*m_doc, tr("Create Link"));
            if (linkTextBoxes(*m_doc, from, to) == PictureResult::Ok) {
                selectPicture(from);
                Q_EMIT contentChanged();
            } else {
                Q_EMIT notice(m_doc->pictureNotice.isEmpty() ? tr("A text box can be followed only by a text box that has no words and is in no chain yet.") : m_doc->pictureNotice);
            }
            e->accept();
            viewport()->update();
            return;
        }
    }
    if (!m_shapeDraw.isEmpty() && e->button() == Qt::LeftButton && !m_note.active && !toolsBlocked()) {
        // Insert > Shapes is waiting for a drag: it begins here, on the page, at a place of the text (or of the header or footer being edited).
        const Hit hit = hitAt(e->position().toPoint());
        const int at = positionAt(hit);
        QTextDocument *story = m_hf.active ? m_hf.story : m_doc->story();
        if (hit.page >= 0 && at >= 0 && !editsBlockedAt(story, at, at)) {   // (judged at the place the tool begins)
            m_toolDrag = {true, hit.page, at, hit.point, hit.point};
            viewport()->update();
            e->accept();
            return;
        }
    }
    if (e->button() == Qt::LeftButton && e->type() != QEvent::MouseButtonDblClick && cropOn() && beginCropDrag(e)) {
        e->accept();
        return;
    }
    if (e->button() == Qt::LeftButton && e->type() != QEvent::MouseButtonDblClick && beginPictureDrag(e)) {
        e->accept();
        return;
    }
    m_columnDrag.pending = false;
    // (the border painter works in the header or footer being edited as in the text; Draw Table and the eraser are for the text's tables only)
    if (m_tableTool != TableTool::None && e->button() == Qt::LeftButton && (!m_hf.active || m_tableTool == TableTool::PaintBorder) && !m_note.active && !toolsBlocked()) {
        const Hit hit = hitAt(e->position().toPoint());
        const int at = positionAt(hit);
        if (hit.page >= 0 && at >= 0 && !editsBlockedAt(m_hf.active ? m_hf.story : m_doc->story(), at, at)) {
            m_toolDrag = {true, hit.page, at, hit.point, hit.point, {hit.point}};
            viewport()->update();
            e->accept();
            return;
        }
    }
    if (e->button() == Qt::LeftButton && e->type() != QEvent::MouseButtonDblClick && m_hf.active && !m_note.active) {
        // A header's or a footer's table has its borders to pull (its corner handle and move handle are the text's tables' only).
        ColumnDrag border;
        if (columnBorderAt(e->position().toPoint(), &border)) {
            m_columnDrag = border;
            m_columnDrag.story = m_hf.active ? m_hf.story : m_doc->story();
            m_columnDrag.pending = true;
            m_columnDrag.startPx = e->position().toPoint();
        }
    }
    if (e->button() == Qt::LeftButton && e->type() != QEvent::MouseButtonDblClick && !m_hf.active && !m_note.active) {
        // The little triangle by a heading collapses or opens it.
        if (const int heading = headingAt(e->position().toPoint()); heading >= 0 && collapseMark(heading).adjusted(-4, -4, 4, 4).contains(e->position().toPoint())) {
            toggleHeadingCollapsed(heading);
            e->accept();
            return;
        }
        if (QRect mh; !editsBlockedAtSelection() && moveHandleInView(&mh) && mh.adjusted(-2, -2, 2, 2).contains(e->position().toPoint())) {
            QRectF box, table;
            int page = 0, position = 0;
            bool floating = false;
            flow::TableFragment::PlacedFrom from;
            if (moveHandle(&box, &page, &position, &table, &floating, &from)) {
                m_tableMove = TableMove();
                if (floating) {
                    // A table with text around it (the handle is only for one a pull can set) is pulled about its page, by its offsets.
                    QTextCursor at(m_doc->story());
                    at.setPosition(position);
                    const write::TableProps props = write::tablePropsAt(*m_doc, at);
                    if (!props.wrapAround || !props.canFloat) {
                        e->accept();
                        return;
                    }
                    const flow::Paginator::Page pg = m_doc->pager().page(page);
                    m_tableMove.floating = true;
                    m_tableMove.place = props.place;
                    m_tableMove.table = table;
                    m_tableMove.from = from;
                    // (Set from its paragraph, the layout moves a table that would reach past the foot of the text area: it is kept above it, by a little more than the twentieth of a point the place is kept to.)
                    m_tableMove.bound = QRectF(0, 0, pg.size.width(), props.place.down == flow::TableData::Place::From::Text ? std::min(pg.size.height(), pg.content.bottom() - 0.1) : pg.size.height());
                    m_tableMove.startOnPage = pointOnPage(e->position().toPoint(), page);
                }
                m_tableMove.active = true;
                m_tableMove.position = position;
                m_tableMove.page = page;
                m_tableMove.startPx = e->position().toPoint();
                m_tableMove.now = hitAt(m_tableMove.startPx).point;
                e->accept();
                return;
            }
        }
        if (tableHandleAt(e->position().toPoint(), &m_columnDrag)) {
            m_columnDrag.story = m_doc->story();
            m_columnDrag.active = true;
            viewport()->update();
            e->accept();
            return;
        }
        // A press on a border is a click (the caret goes there) until the pointer has moved a few pixels; then it is the pull of the border.
        ColumnDrag border;
        if (columnBorderAt(e->position().toPoint(), &border)) {
            m_columnDrag = border;
            m_columnDrag.story = m_hf.active ? m_hf.story : m_doc->story();
            m_columnDrag.pending = true;
            m_columnDrag.startPx = e->position().toPoint();
        }
    }
    if (e->button() == Qt::LeftButton && e->type() != QEvent::MouseButtonDblClick && !m_hf.active && !m_note.active && !m_shapeEditor && !m_readOnly && m_searchBlocks == 0 && !(e->modifiers() & Qt::ShiftModifier)) {
        // A click on a list's number or bullet picks out the numbers of its level (the commands of the look of characters are then for them).
        if (const int at = numberAt(e->position().toPoint()); at >= 0 && pickNumbers(at)) {
            e->accept();
            return;
        }
    }
    if (numbersPicked()) releaseNumbers();   // (a click anywhere else lets them go, and is a click in the text as before)
    const Hit hit = hitAt(e->position().toPoint());
    if (m_hf.active) {
        // A click in the text does nothing while a header or footer is edited (a double click leaves); one in a header's or a footer's area goes to it.
        const Area area = areaOf(hit);
        if (area == Area::Body || !takeFurnitureAt(hit, area == Area::Footer)) return;
    } else {
        // A click in a footnote's text puts the caret there, in the note; a click anywhere else is in the text, and leaves the note it was in.
        QTextDocument *noteStory = nullptr;
        int noteId = 0, noteNumber = 0;
        if (noteAt(hit, &noteStory, &noteId, &noteNumber)) {
            if (!enterNote(noteStory, noteId, hit.page, noteNumber)) return;
        } else if (m_note.active) {
            leaveNote();
        }
    }
    if (sideStory() && e->button() == Qt::LeftButton && e->type() != QEvent::MouseButtonDblClick && !m_shapeEditor && !m_readOnly && m_searchBlocks == 0 && !(e->modifiers() & Qt::ShiftModifier)) {
        // The same click on a number in the header, footer, or note being edited (a click in a note's words has just brought the caret into it).
        if (const int number = numberAt(e->position().toPoint()); number >= 0 && pickNumbers(number)) {
            e->accept();
            return;
        }
    }
    int at = positionAt(hit);
    if (at < 0) return;
    // A click in the second or a later copy of an endnote (which the pages show, and no more) is a click at the same place of its first copy, the note's own.
    if (!m_note.active && !m_hf.active && m_cursor.document() == m_doc->story()) at = placeInFirstCopy(at);
    if (e->button() == Qt::RightButton) {
        // A right click on a picture selects it (one that is picked stays so), and the menu is for it.
        if (const int picture = pictureAtPoint(e->position().toPoint()); picture >= 0) {
            if (picture != selectedPicture()) selectPicture(picture);
            m_contextAt = picture;
            return;
        }
        if (!m_cursor.hasSelection() || at < m_cursor.selectionStart() || at > m_cursor.selectionEnd()) {
            m_cursor.setPosition(at);
            caretMoved();
        }
        m_contextAt = at;   // (what the menu is for, whether or not the selection stayed)
        return;
    }
    if (e->button() != Qt::LeftButton) return;
    // A click on a picture in line with the words of a header or footer selects it (its size and alt text are then the Picture Format tab's).
    if (m_hf.active && !(e->modifiers() & Qt::ShiftModifier)) {
        if (const int picture = sidePictureAtPoint(e->position().toPoint()); picture >= 0) {
            selectSidePicture(picture);
            return;
        }
    }
    // Ctrl+click on a link inside the text (a reference or a table of contents line with its link, or a link to a bookmark) goes to what it names.
    if (((e->modifiers() & Qt::ControlModifier) || (!m_linkNeedsCtrl && !(e->modifiers() & Qt::ShiftModifier))) && followLinkAt(at)) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const bool again = now - m_lastClickTime < QApplication::doubleClickInterval() && (e->position().toPoint() - m_lastPos).manhattanLength() < 6;
    // (A double click event is the second press of a pair, whatever came before it.)
    m_clicks = again ? (m_clicks % 3) + 1 : e->type() == QEvent::MouseButtonDblClick ? 2 : 1;
    m_lastClickTime = now;
    m_lastPos = e->position().toPoint();
    if (m_clicks <= 2 && !(e->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier)) && clickInFormField(at, e->globalPosition().toPoint(), m_clicks)) return;
    if (m_clicks <= 2 && !(e->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier)) && clickInControl(at, e->position().toPoint(), e->globalPosition().toPoint(), m_clicks)) return;
    // A press inside the selection may begin a drag of its text: the selection stays until the pointer has moved (or the button is let go, which puts the caret there).
    if (m_clicks == 1 && m_textDragAllowed && m_dragTextOption && !editsBlockedAtSelection() && !(e->modifiers() & Qt::ShiftModifier) && m_cursor.hasSelection() && !m_hf.active && !m_note.active && m_cursor.document() == m_doc->story() &&
        at >= m_cursor.selectionStart() && at < m_cursor.selectionEnd() && !isLocked(m_cursor.block())) {
        m_textDrag.pending = true;
        m_textDrag.start = e->position().toPoint();
        return;
    }
    // A press with Ctrl keeps the selection there is and begins another; any other press leaves the ranges there were.
    endMoreRange();   // (one whose release was lost is over)
    if ((e->modifiers() & Qt::ControlModifier) && !(e->modifiers() & Qt::ShiftModifier) && !m_extend && canHaveMoreRanges()) beginMoreRange();
    else clearMoreRanges();
    if (m_clicks == 3) {
        m_cursor.setPosition(at);
        m_cursor.movePosition(QTextCursor::StartOfBlock);
        m_cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    } else if (m_clicks == 2) {
        m_cursor.setPosition(at);
        m_cursor.select(QTextCursor::WordUnderCursor);
    } else if (e->modifiers() & Qt::ShiftModifier) {
        // (Shift+click goes to whole words as a drag does, from where the selection began.)
        const int from = m_cursor.anchor();
        if ((m_selectWholeWord || m_smartParagraph) && m_cursor.document() == m_doc->story()) {
            const QPair<int, int> grown = grownSelection(from, at);
            m_cursor.setPosition(at < from ? grown.second : grown.first);
            m_cursor.setPosition(at < from ? grown.first : grown.second, QTextCursor::KeepAnchor);
        } else {
            m_cursor.setPosition(at, QTextCursor::KeepAnchor);
        }
    } else {
        m_cursor.setPosition(at);
    }
    m_pressAnchor = m_cursor.anchor();
    m_pressEnd = m_cursor.position();
    m_dragging = true;
    m_autoscroll.start();
    caretMoved();
}

// The selection between two places as the Options > Advanced choices make it: a stretch of more than one word goes to the whole words at both ends, and a stretch from the start of a paragraph to the end of its
// words takes the paragraph mark. (The start and the end, in order.)
QPair<int, int> PageView::grownSelection(int a, int b) const
{
    QTextDocument *doc = m_cursor.document();
    int lo = std::min(a, b), hi = std::max(a, b);
    const auto wordChar = [doc](int p) { const QChar c = doc->characterAt(p); return c.isLetterOrNumber() || c == QLatin1Char('_'); };
    bool several = false;
    for (int p = lo; p < hi && !several; ++p) several = !wordChar(p);
    if (m_selectWholeWord && several) {
        while (lo > 0 && wordChar(lo - 1) && wordChar(lo)) --lo;
        while (hi < doc->characterCount() - 1 && wordChar(hi - 1) && wordChar(hi)) ++hi;
    }
    if (m_smartParagraph && lo < hi) {
        const QTextBlock first = doc->findBlock(lo), last = doc->findBlock(hi);
        if (lo == first.position() && hi == last.position() + last.length() - 1 && last.next().isValid() && !inTable(first) && !inTable(last)) ++hi;
    }
    return {lo, hi};
}

void PageView::mouseMoveEvent(QMouseEvent *e)
{
    if (m_guideDrag.active && m_guideDrag.byView) {
        moveGuideDrag(e->position().toPoint());
        return;
    }
    if (m_marquee.active) {
        m_marquee.to = e->position().toPoint();
        viewport()->update();
        return;
    }
    if (m_toolDrag.active) {
        const Hit hit = hitAt(e->position().toPoint());
        if (hit.page == m_toolDrag.page) {
            m_toolDrag.to = hit.point;
            // (the border painter keeps the way the pointer went, a point for every two points of the page or so, and no more than the pieces that are looked at)
            if (m_tableTool == TableTool::PaintBorder && !m_toolDrag.path.empty() && int(m_toolDrag.path.size()) <= flow::kMostPaintPieces && QLineF(m_toolDrag.path.back(), hit.point).length() >= 2) m_toolDrag.path.push_back(hit.point);
        }
        viewport()->update();
        return;
    }
    if (m_tableMove.active) {
        if (!(e->buttons() & Qt::LeftButton)) {
            m_tableMove = TableMove();
        } else {
            if ((e->position().toPoint() - m_tableMove.startPx).manhattanLength() >= QApplication::startDragDistance()) m_tableMove.moved = true;
            const Hit hit = hitAt(e->position().toPoint());
            m_tableMove.now = hit.point;
            if (m_tableMove.floating) {
                m_tableMove.pull = write::keptTablePull(pointOnPage(e->position().toPoint(), m_tableMove.page) - m_tableMove.startOnPage, m_tableMove.table, m_tableMove.bound);
            } else {
                m_tableMove.target = m_tableMove.moved ? tableMoveTarget(hit) : -1;
            }
        }
        viewport()->update();
        return;
    }
    if (m_columnDrag.pending) {
        if (!(e->buttons() & Qt::LeftButton)) m_columnDrag.pending = false;
        else if ((e->position().toPoint() - m_columnDrag.startPx).manhattanLength() >= QApplication::startDragDistance()) {
            m_columnDrag.pending = false;
            m_columnDrag.active = true;
            m_dragging = false;
            m_autoscroll.stop();
        }
    }
    if (m_columnDrag.active) {
        const Hit hit = hitAt(e->position().toPoint());
        m_columnDrag.nowX = hit.point.x();
        m_columnDrag.nowY = hit.point.y();
        viewport()->update();
        return;
    }
    if (m_cropDrag.active) {
        updateCropDrag(e->position().toPoint());
        return;
    }
    if (m_pictureDrag.active) {
        updatePictureDrag(e->position().toPoint(), e->modifiers());
        return;
    }
    if (m_textDrag.pending) {
        if (!(e->buttons() & Qt::LeftButton)) m_textDrag.pending = false;
        else if ((e->position().toPoint() - m_textDrag.start).manhattanLength() >= QApplication::startDragDistance()) startTextDrag();
        return;
    }
    if (m_doc && !(e->buttons() & Qt::LeftButton)) {
        const int heading = headingAt(e->position().toPoint());
        if (heading != m_collapseHover) {
            m_collapseHover = heading;
            viewport()->update();
        }
    }
    if (m_doc && !m_dragging && m_tableTool == TableTool::None && !(e->buttons() & Qt::LeftButton)) {
        // The pointer says what a press on the selected picture would do, or that a press on a column's border would pull it.
        const PictureHandle h = pictureHandleAt(e->position().toPoint());
        ColumnDrag border;
        QRect moveBox;
        const int shape = h == PictureHandle::None && moveHandleInView(&moveBox) && moveBox.adjusted(-2, -2, 2, 2).contains(e->position().toPoint()) ? int(Qt::SizeAllCursor)
                          : h == PictureHandle::None && tableHandleAt(e->position().toPoint(), &border) ? int(Qt::SizeFDiagCursor)
                          : h == PictureHandle::None && columnBorderAt(e->position().toPoint(), &border) ? int(border.row ? Qt::SplitVCursor : Qt::SplitHCursor)
                          : h == PictureHandle::None ? int(Qt::IBeamCursor) : h == PictureHandle::Body ? int(Qt::SizeAllCursor)
                          : (h == PictureHandle::Rotate || h == PictureHandle::Adjust) ? int(Qt::PointingHandCursor)
                          : int(sizeCursorFor(h, selectedTurn()));
        if (shape != m_hoverCursorShape) {
            m_hoverCursorShape = shape;
            viewport()->setCursor(Qt::CursorShape(shape));
        }
    }
    if (m_dragging && !(e->buttons() & Qt::LeftButton)) {   // (the release was lost)
        m_dragging = false;
        m_autoscroll.stop();
        endMoreRange();
    }
    if (!m_doc || !m_dragging || !(e->buttons() & Qt::LeftButton)) return;
    const int at = positionAt(hitAt(e->position().toPoint()));
    if (at < 0) return;
    if (m_clicks == 2) {
        // By words.
        QTextCursor w(m_cursor.document());
        w.setPosition(at);
        w.select(QTextCursor::WordUnderCursor);
        // (the word that was double-clicked stays in the selection, forward or back)
        if (at >= m_pressAnchor) {
            m_cursor.setPosition(m_pressAnchor);
            m_cursor.setPosition(std::max(w.selectionEnd(), m_pressEnd), QTextCursor::KeepAnchor);
        } else {
            m_cursor.setPosition(m_pressEnd);
            m_cursor.setPosition(w.selectionStart(), QTextCursor::KeepAnchor);
        }
    } else if (m_clicks == 1 && m_pressAnchor >= 0 && (m_selectWholeWord || m_smartParagraph)) {
        const QPair<int, int> grown = grownSelection(m_pressAnchor, at);
        m_cursor.setPosition(at < m_pressAnchor ? grown.second : grown.first);
        m_cursor.setPosition(at < m_pressAnchor ? grown.first : grown.second, QTextCursor::KeepAnchor);
    } else {
        m_cursor.setPosition(at, QTextCursor::KeepAnchor);
    }
    m_movedFrom = m_cursor.anchor();   // (a drag goes on or back from where it began)
    caretMoved();
}

void PageView::setTableTool(TableTool tool)
{
    if (m_tableTool == tool) return;
    m_tableTool = tool;
    if (tool != TableTool::None) m_shapeDraw.clear();   // (one tool at a time: an armed shape or box is put down)
    m_toolDrag = ToolDrag();
    m_hoverCursorShape = -1;
    viewport()->setCursor(tool == TableTool::None ? Qt::IBeamCursor : Qt::CrossCursor);
    viewport()->update();
    Q_EMIT tableToolChanged();
}

void PageView::beginShapeDraw(const QString &preset)
{
    if (!m_doc || toolsBlocked()) return;
    setTableTool(TableTool::None);
    m_shapeDraw = preset;
    m_toolDrag = ToolDrag();
    m_hoverCursorShape = -1;
    viewport()->setCursor(Qt::CrossCursor);
    viewport()->update();
}

void PageView::finishShapeDraw(const QPoint &viewportPos, Qt::KeyboardModifiers modifiers)
{
    const ToolDrag d = m_toolDrag;
    const QString preset = m_shapeDraw;
    m_toolDrag = ToolDrag();
    m_shapeDraw.clear();
    m_hoverCursorShape = -1;
    viewport()->setCursor(Qt::IBeamCursor);
    viewport()->update();
    QTextDocument *story = m_doc ? (m_hf.active ? m_hf.story : m_doc->story()) : nullptr;
    if (!story || d.position < 0 || d.position >= story->characterCount() || editsBlockedAt(story, d.position, d.position)) return;
    const Hit hit = hitAt(viewportPos);
    const QPointF to = hit.page == d.page ? hit.point : d.to;
    QTextCursor c(story);
    c.setPosition(d.position);
    m_doc->pictureNotice.clear();
    // (Draw Text Box is the same drag with the Simple design's box: it is in front of the text, selected, and its words are typed at once.)
    const bool box = preset == QLatin1String("textbox");
    const WriteDoc::StepName stepName(*m_doc, box ? tr("Text Box") : tr("Shape"));
    const PictureResult result = box ? insertTextBoxAt(*m_doc, c, d.from, to, modifiers & Qt::ShiftModifier) : insertShapeAt(*m_doc, c, preset, d.from, to, modifiers & Qt::ShiftModifier);
    if (result == PictureResult::Ok) {
        m_cursor = c;
        if (m_hf.active) selectSidePicture(d.position);
        else selectPicture(d.position);
        Q_EMIT contentChanged();
        if (box && !m_hf.active) {
            refresh();
            beginShapeTextEdit();
        }
        return;
    }
    Q_EMIT notice(m_doc->pictureNotice.isEmpty() ? (box ? QCoreApplication::translate("jp::write::Pictures", "A text box can't be put here.") : QCoreApplication::translate("jp::write::Pictures", "That shape can't be put here.")) : m_doc->pictureNotice);
}

// Where a table pulled by its move handle would go if let go at `hit`: the start of the paragraph there, outside every table (-1: there is none).
int PageView::tableMoveTarget(const Hit &hit)
{
    if (!m_doc || hit.page < 0 || m_hf.active || m_note.active) return -1;
    const int at = positionAt(hit);
    if (at < 0 || at >= m_doc->story()->characterCount()) return -1;
    const QTextBlock b = m_doc->story()->findBlock(at);
    return b.isValid() && !inTable(b) ? b.position() : -1;
}

void PageView::setBorderPen(const flow::TableLine &line)
{
    m_borderPen = line;
    viewport()->update();
}

void PageView::finishTableTool(const QPoint &viewportPos)
{
    const ToolDrag d = m_toolDrag;
    m_toolDrag = ToolDrag();
    viewport()->update();
    if (m_tableTool == TableTool::PaintBorder) {
        finishBorderPaint(d);
        return;
    }
    if (!m_doc || d.position < 0 || d.position >= m_doc->story()->characterCount()) return;
    const Hit hit = hitAt(viewportPos);
    const QPointF delta = hit.page == d.page ? hit.point - d.from : QPointF();
    const int toPosition = hit.page == d.page ? positionAt(hit) : -1;
    QTextCursor c(m_doc->story());
    c.setPosition(d.position);
    m_doc->tableNotice.clear();
    bool changed = false;
    const WriteDoc::StepName stepName(*m_doc, m_tableTool == TableTool::Draw ? (inTable(c.block()) ? tr("Split Cells") : tr("Table")) : tr("Merge Cells"));
    if (m_tableTool == TableTool::Draw) {
        if (!inTable(c.block())) {
            // A rectangle drawn in the text: a table of one cell that size (as wide as drawn, at least as tall).
            if (std::abs(delta.x()) < 12 || std::abs(delta.y()) < 8) return;
            write::NewTable table;
            table.rows = table.columns = 1;
            table.columnWidth = std::min(std::abs(delta.x()), write::textWidthAt(*m_doc, d.position));
            if (write::insertTable(*m_doc, c, table)) {
                write::setRowHeight(*m_doc, c, std::abs(delta.y()), false);
                changed = true;
            }
        } else if (std::abs(delta.x()) >= 8 || std::abs(delta.y()) >= 8) {
            // A line drawn across a cell divides it: a line that goes across makes two rows, one that goes down makes two columns.
            changed = write::splitCells(*m_doc, c, std::abs(delta.x()) >= std::abs(delta.y()) ? 1 : 2, std::abs(delta.x()) >= std::abs(delta.y()) ? 2 : 1);
        }
    } else if (toPosition >= 0 && toPosition != d.position) {
        // The eraser rubs out the line between the cell it began in and the one it ended in.
        c.setPosition(toPosition, QTextCursor::KeepAnchor);
        if (inTable(m_doc->story()->findBlock(d.position)) && inTable(m_doc->story()->findBlock(toPosition))) changed = write::mergeCells(*m_doc, c);
    }
    if (!changed && !m_doc->tableNotice.isEmpty()) Q_EMIT notice(m_doc->tableNotice);
    if (changed) {
        m_cursor.setPosition(std::min(c.position(), m_doc->story()->characterCount() - 1));
        refresh();
        caretMoved();
    }
}

void PageView::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_guideDrag.active && m_guideDrag.byView) {
        moveGuideDrag(e->position().toPoint());
        endGuideDrag();
        return;
    }
    if (m_marquee.active) {
        m_marquee.to = e->position().toPoint();
        finishMarquee();
        return;
    }
    if (m_toolDrag.active && !m_shapeDraw.isEmpty()) {
        finishShapeDraw(e->position().toPoint(), e->modifiers());
        return;
    }
    if (m_toolDrag.active) {
        finishTableTool(e->position().toPoint());
        return;
    }
    if (m_tableMove.active) {
        const TableMove d = m_tableMove;
        m_tableMove = TableMove();
        viewport()->update();
        if (!m_doc || d.position < 0 || d.position >= m_doc->story()->characterCount()) return;
        QTextCursor c(m_doc->story());
        if (!d.moved) {
            // A click on the handle selects the whole table.
            c.setPosition(d.position);
            write::selectInTable(*m_doc, c, write::TableUnit::Table);
            m_cursor = c;
            caretMoved();
            viewport()->update();
            return;
        }
        if (d.floating) {
            if (editsBlockedAtSelection()) return;   // (Read Mode or protection was turned on during the pull: nothing is written)
            const QPointF by = pointOnPage(e->position().toPoint(), d.page) - d.startOnPage;
            const WriteDoc::StepName stepName(*m_doc, tr("Move Table"));
            if (write::setTablePlace(*m_doc, c, d.position, d.place, write::pulledTablePlace(d.place, by, d.table, d.bound, d.from))) {
                m_cursor = c;
                refresh();
                caretMoved();
                Q_EMIT contentChanged();
            }
            return;
        }
        const int target = tableMoveTarget(hitAt(e->position().toPoint()));
        if (target < 0) {
            Q_EMIT notice(QCoreApplication::translate("jp::write::PageView", "Drop the table between paragraphs, not inside a table."));
            return;
        }
        const WriteDoc::StepName stepName(*m_doc, tr("Move Table"));
        if (write::moveTable(*m_doc, c, d.position, target)) {
            m_cursor = c;
            refresh();
            caretMoved();
            Q_EMIT contentChanged();
        } else if (!m_doc->tableNotice.isEmpty()) {
            Q_EMIT notice(m_doc->tableNotice);
        }
        return;
    }
    if (m_columnDrag.active) {
        const Hit hit = hitAt(e->position().toPoint());
        const double width = std::max(6.0, m_columnDrag.width + (m_columnDrag.row ? hit.point.y() - m_columnDrag.startY : hit.point.x() - m_columnDrag.startX));
        const int at = m_columnDrag.position;
        const bool whole = m_columnDrag.whole;
        m_columnDrag.active = false;
        viewport()->update();
        // (in the header or footer being edited, the pull is of its story's table, the one every page that shows it has)
        QTextDocument *story = m_hf.active ? m_hf.story : m_doc->story();
        if (!story || m_columnDrag.story != story) return;   // (the header or footer it began in is no longer the one open: nothing changes)
        if (m_hf.active && (toolsBlocked() || m_note.active)) return;
        if (std::abs(width - m_columnDrag.width) >= 0.5 && at >= 0 && at < story->characterCount()) {
            QTextCursor c(story);
            c.setPosition(at);
            const WriteDoc::StepName stepName(*m_doc, whole ? tr("Table Width") : m_columnDrag.row ? tr("Row Height") : tr("Column Width"));
            if (whole) write::setTableWidth(*m_doc, c, width);
            else if (m_columnDrag.row) write::setRowHeight(*m_doc, c, width, false);
            else write::setColumnWidth(*m_doc, c, width);
            m_cursor.setPosition(std::min(at, story->characterCount() - 1));
            refresh();
            caretMoved();
        }
        return;
    }
    m_columnDrag.pending = false;
    if (m_cropDrag.active) {
        endCropDrag(e->position().toPoint());
        return;
    }
    if (m_pictureDrag.active) {
        endPictureDrag(e->position().toPoint(), e->modifiers());
        return;
    }
    if (m_textDrag.pending) {
        // A click inside the selection, without a pull, puts the caret there.
        m_textDrag.pending = false;
        const int at = positionAt(hitAt(e->position().toPoint()));
        if (at >= 0) {
            m_cursor.setPosition(at);
            caretMoved();
        }
        if (e->button() == Qt::LeftButton) Q_EMIT selectionMade();
        return;
    }
    m_dragging = false;
    m_autoscroll.stop();
    endMoreRange();
    if (e->button() == Qt::LeftButton) Q_EMIT selectionMade();
}

void PageView::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (m_selectObjectsMode) {
        // Select Objects: a double click on an object leaves the mode and does what it does outside it; on nothing, it does nothing (no word is chosen).
        const QPoint at = e->position().toPoint();
        if (e->button() != Qt::LeftButton || (pictureAtPoint(at) < 0 && objectAtPoint(at) < 0)) {
            e->accept();
            return;
        }
        setSelectObjectsMode(false);
    }
    // A barcode picture: a double click selects it and asks for its data again.
    if (m_doc && !editsBlocked() && e->button() == Qt::LeftButton && !m_hf.active && !m_note.active) {
        // A barcode field (shown as its bars): the same, on the field.
        if (const int field = barcodeFieldAtPoint(e->position().toPoint()); field >= 0) {
            QTextCursor c = m_cursor;
            c.setPosition(field);
            setCursor(c);
            Q_EMIT editBarcodeFieldWanted(field);
            e->accept();
            return;
        }
        if (const int picture = pictureAtPoint(e->position().toPoint()); picture >= 0 && !pictureAt(*m_doc, m_doc->story(), picture).barcode.isEmpty()) {
            selectPicture(picture);
            Q_EMIT editBarcodeWanted();
            e->accept();
            return;
        }
    }
    // An object of another app: a double click opens it in its own app.
    if (m_doc && e->button() == Qt::LeftButton && !m_hf.active && !m_note.active) {
        if (const int object = objectAtPoint(e->position().toPoint()); object >= 0) {
            selectPicture(object);
            Q_EMIT editObjectWanted(object);
            e->accept();
            return;
        }
    }
    if (m_doc && e->button() == Qt::LeftButton && !editsBlocked()) {
        // A double click on a shape or a text box edits its words, in place.
        if (const int object = m_hf.active ? sidePictureAtPoint(e->position().toPoint()) : pictureAtPoint(e->position().toPoint()); object >= 0) {
            const PictureInfo info = pictureAt(*m_doc, commandStory(), object);
            if (info.kind == DrawnKind::Shape || info.kind == DrawnKind::TextBox) {
                if (m_hf.active) selectSidePicture(object);
                else selectPicture(object);
                if (beginShapeTextEdit()) {
                    e->accept();
                    return;
                }
            }
        }
    }
    if (m_doc && e->button() == Qt::LeftButton) {
        const Hit hit = hitAt(e->position().toPoint());
        const Area area = areaOf(hit);
        if (m_hf.active && area == Area::Body) {
            // In the text of a page: the header or footer is left, and the caret goes where the click was.
            leaveHeaderFooter();
            const int at = positionAt(hit);
            if (at >= 0) {
                m_cursor.setPosition(at);
                caretMoved();
            }
            e->accept();
            return;
        }
        if (!m_hf.active && !m_note.active && area == Area::Body && !(e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier))) {
            // A footnote's mark: the note is edited where it stands.
            const int at = positionAt(hit);
            if (at >= 0 && openNoteAt(at)) {
                e->accept();
                return;
            }
        }
        if (!m_hf.active && !m_draft && !m_web && area != Area::Body && (leaveNote(), enterHeaderFooter(hit.page, area == Area::Footer))) {
            const int at = positionAt(hit);
            if (at >= 0) {
                m_cursor.setPosition(at);
                caretMoved();
            }
            e->accept();
            return;
        }
    }
    // (A double click is a second press: the press handler counts it.)
    mousePressEvent(e);
}

bool PageView::openNoteAt(int at)
{
    if (!m_doc || m_hf.active || m_cursor.document() != m_doc->story()) return false;
    const int id = footnoteReferenceAt(*m_doc, at);
    return id >= 0 && enterFootnote(id);
}

// The places the selection goes to in extend mode, from where the mode began: the word, the sentence (with the spaces after it), the paragraph (with its mark), and the story.
QPair<int, int> PageView::extendRange(int level) const
{
    QTextDocument *d = m_cursor.document();
    if (!d) return {0, 0};
    const int last = std::max(0, d->characterCount() - 1);
    const int origin = std::clamp(m_extendOrigin, 0, last);
    if (level >= 4) return {0, last};
    const QTextBlock block = d->findBlock(origin);
    if (level == 3) return {block.position(), std::min(last, block.position() + block.length())};
    if (level == 2) {
        const QString text = block.text();
        const int n = int(text.size()), at = std::clamp(origin - block.position(), 0, n);
        int from = 0, to = n;
        for (int i = 0; i < n; ++i) {
            if (text[i] != QLatin1Char('.') && text[i] != QLatin1Char('!') && text[i] != QLatin1Char('?')) continue;
            int j = i + 1;
            while (j < n && QStringLiteral(")]}\"'\u201D\u2019").contains(text[j])) ++j;
            if (j < n && !text[j].isSpace()) continue;
            while (j < n && text[j].isSpace()) ++j;
            if (j > at || j >= n) {
                if (j > at) to = j;
                break;
            }
            from = j;
        }
        return {block.position() + from, block.position() + to};
    }
    QTextCursor c(d);
    c.setPosition(origin);
    c.select(QTextCursor::WordUnderCursor);
    return c.hasSelection() ? QPair<int, int>{c.selectionStart(), c.selectionEnd()} : QPair<int, int>{origin, origin};
}

void PageView::showExtendLevel(int level)
{
    m_extendLevel = level;
    if (level <= 0) {
        m_cursor.setPosition(std::clamp(m_extendOrigin, 0, std::max(0, m_cursor.document()->characterCount() - 1)));
    } else {
        const QPair<int, int> r = extendRange(level);
        m_cursor.setPosition(r.first);
        m_cursor.setPosition(r.second, QTextCursor::KeepAnchor);
    }
    m_movedFrom = -1;
    caretMoved();
}

void PageView::extendSelection()
{
    if (!m_doc || !m_cursor.document()) return;
    clearMoreRanges();   // (the mode grows one selection)
    if (!m_extend) {
        m_extend = true;
        m_extendLevel = 0;
        m_extendOrigin = m_cursor.anchor();
        Q_EMIT extendModeChanged();
        return;
    }
    const QPair<int, int> now{m_cursor.selectionStart(), m_cursor.selectionEnd()};
    int level = m_extendLevel;
    while (level < 4) {
        ++level;
        if (extendRange(level) != now) break;
    }
    showExtendLevel(level);
}

void PageView::shrinkExtendedSelection()
{
    if (!m_doc || !m_extend || !m_cursor.document()) return;
    const QPair<int, int> now{m_cursor.selectionStart(), m_cursor.selectionEnd()};
    int level = std::min(m_extendLevel, 4);
    while (level > 0) {
        --level;
        if (level == 0 || extendRange(level) != now) break;
    }
    showExtendLevel(level);
}

void PageView::leaveExtendMode()
{
    if (!m_extend) return;
    m_extend = false;
    m_extendLevel = 0;
    Q_EMIT extendModeChanged();
}

bool PageView::inEndnote() const
{
    return m_doc && !m_hf.active && !m_note.active && m_cursor.document() == m_doc->story() && inEndnoteWords(m_cursor);
}

bool PageView::openEndnoteAt(int at)
{
    if (!m_doc || m_hf.active || m_note.active || m_cursor.document() != m_doc->story()) return false;
    const int id = endnoteReferenceAt(*m_doc, at);
    int from = 0, to = 0;
    if (id < 0 || !m_doc->endnoteWords(id, &from, &to)) return false;
    m_cursor.setPosition(from);
    m_movedFrom = -1;
    caretMoved();
    return true;
}

bool PageView::leaveEndnoteAtReference()
{
    int id = 0;
    if (!inEndnote() || !m_doc->endnoteIdOf(m_doc->story()->findBlock(m_cursor.position()), &id)) return false;
    leaveEndnote(id);
    return true;
}

const QVector<ControlMark> &PageView::controlMarks()
{
    QTextDocument *story = m_doc ? m_doc->story() : nullptr;
    if (!story) {
        m_controlMarks.clear();
        return m_controlMarks;
    }
    if (m_controlStory != story) {
        // (The marks follow the edits: after a change that moves them they are shifted, and only a change that touches a control's atoms, or adds atoms, has them found again.)
        QObject::disconnect(m_controlConnection);
        m_controlStory = story;
        m_controlsDirty = true;
        m_controlConnection = connect(story, &QTextDocument::contentsChange, this, [this, story](int pos, int removed, int added) {
            if (m_controlsDirty) return;
            bool atoms = false;
            if (added > 100000 || (removed > 0 && added > 0)) atoms = true;   // (a change of a paragraph's kept pieces, which is what a control round paragraphs is, is a change in place)
            for (int i = 0; i < added && !atoms; ++i) atoms = story->characterAt(pos + i) == QChar::ObjectReplacementCharacter;
            if (!atoms && removed > 0)
                for (const ControlMark &m : std::as_const(m_controlMarks))
                    if ((m.from >= pos && m.from < pos + removed) || (m.to >= pos && m.to < pos + removed)) {
                        atoms = true;
                        break;
                    }
            if (atoms) {
                m_controlsDirty = true;
                return;
            }
            const int delta = added - removed;
            if (delta == 0) return;
            for (ControlMark &m : m_controlMarks) {
                if (m.from >= pos + removed) m.from += delta;
                if (m.to >= pos + removed) m.to += delta;
            }
        });
    }
    if (m_controlsDirty) {
        m_controlsDirty = false;
        m_controlMarks.clear();
        for (const write::ContentControl &c : write::contentControls(*m_doc))
            if (c.props.kind != write::ControlKind::Other) m_controlMarks.push_back({c.start, c.end, false, false, c.props.title});
        for (const write::ContentControl &c : write::blockControls(*m_doc))
            if (c.editable && c.props.kind != write::ControlKind::Other) m_controlMarks.push_back({c.start, c.end - 1, false, c.props.kind == write::ControlKind::RepeatingSection, c.props.title});
        std::stable_sort(m_controlMarks.begin(), m_controlMarks.end(), [](const ControlMark &a, const ControlMark &b) { return a.from < b.from; });
    }
    // (The control the caret is in has the outline: the innermost that holds it. Only the caret's paragraph is looked at.)
    for (ControlMark &mark : m_controlMarks) mark.focus = false;
    if (!m_controlMarks.isEmpty() && m_cursor.document() == story) {
        const write::ContentControl here = write::controlAtCaret(*m_doc, m_cursor);
        if (here.valid())
            for (ControlMark &mark : m_controlMarks)
                if (mark.from == here.start && mark.to == (here.block ? here.end - 1 : here.end)) {
                    mark.focus = true;
                    break;
                }
    }
    return m_controlMarks;
}

const QVector<ControlMark> &PageView::fieldMarks()
{
    QTextDocument *story = m_doc ? m_doc->story() : nullptr;
    const int caret = m_cursor.document() == story ? m_cursor.position() : -1;
    if (!story || m_fieldShading == 0) {
        m_fieldMarks.clear();
        m_fieldStory = nullptr;
        return m_fieldMarks;
    }
    // (Made again when the text changes or, for the field the caret is in, when the caret moves; a caret with no field near it has no scan made.)
    if (m_fieldStory == story && m_fieldRevision == story->revision() && (m_fieldShading == 1 || m_fieldCaret == caret)) return m_fieldMarks;
    m_fieldStory = story;
    m_fieldRevision = story->revision();
    m_fieldCaret = caret;
    m_fieldMarks.clear();
    if (m_fieldShading == 2 && !write::fieldsNearSelection(story, m_cursor).any) return m_fieldMarks;
    const write::StoryScan scan = write::scanStory(story, false);
    if (m_fieldShading == 2) {
        int at = write::fieldContaining(scan, caret);
        while (at >= 0 && scan.fields[at].parent >= 0) at = scan.fields[at].parent;
        if (at >= 0) m_fieldMarks.push_back({scan.fields[at].begin, scan.fields[at].end, true, false, QString()});
        return m_fieldMarks;
    }
    for (const write::FieldPlace &f : scan.fields)
        if (f.parent < 0 && m_fieldMarks.size() < 20000) m_fieldMarks.push_back({f.begin, f.end, false, false, QString()});
    std::stable_sort(m_fieldMarks.begin(), m_fieldMarks.end(), [](const ControlMark &a, const ControlMark &b) { return a.from < b.from; });
    return m_fieldMarks;
}

write::ContentControl PageView::controlUnder(int at, const QPoint &viewportPos)
{
    // (A click on the first or last letter of a control gives the place before its first atom or after its last: those are asked too.)
    for (int p : {at, at + 1, at - 1}) {
        const write::ContentControl c = write::contentControlAt(*m_doc, p);
        if (!c.valid()) continue;
        QRect a, b;
        if (!positionRect(c.start + 1, &a) || !positionRect(c.end, &b)) continue;
        if (std::abs(a.center().y() - b.center().y()) > 2) {
            if (p == at) return c;   // (over lines: only what the place says)
            continue;
        }
        if (viewportPos.y() >= a.top() && viewportPos.y() <= a.bottom() && viewportPos.x() >= a.left() - 1 && viewportPos.x() <= b.left() + 1) return c;
    }
    return write::ContentControl();
}

bool PageView::clickOnAddItem(const QPoint &viewportPos)
{
    // (The button at the end of the repeating section the caret is in.)
    if (!m_doc || m_cursor.document() != m_doc->story() || m_cursor.hasSelection()) return false;
    write::ContentControl section;
    if (!write::repeatingItemAt(*m_doc, m_cursor.position(), &section).valid() || section.props.lockContents) return false;
    QRect r;
    if (!positionRect(section.end, &r)) return false;
    const double s = scale();
    const QRect button(r.right() + int(3 * s), r.top(), int(kAddButtonWidth * s) + 1, std::max(r.height(), int(kAddButtonWidth * s)));
    if (!button.contains(viewportPos)) return false;
    QString why;
    const WriteDoc::StepName stepName(*m_doc, tr("Add Item"));
    if (!write::addRepeatingItem(*m_doc, m_cursor.position(), &why) && !why.isEmpty()) Q_EMIT notice(why);
    caretMoved();
    return true;
}

bool PageView::putInPictureControl(int at, const QByteArray &bytes, const QString &name)
{
    if (!m_doc || editsBlockedAt(m_cursor.document(), at, at) || m_hf.active || m_note.active || m_cursor.document() != m_doc->story()) return false;
    const write::ContentControl c = write::contentControlAt(*m_doc, at);
    if (!c.valid() || !c.editable || c.props.kind != write::ControlKind::Picture) return false;
    if (c.props.lockContents) {
        Q_EMIT notice(tr("The contents of this picture control can't be edited."));
        return true;
    }
    const WriteDoc::StepName stepName(*m_doc, tr("Picture"));
    const write::PictureResult made = write::setControlPicture(*m_doc, c.start, bytes, name);
    if (made == write::PictureResult::TooLarge) Q_EMIT notice(tr("That picture is too large to put in a document."));
    else if (made != write::PictureResult::Ok) Q_EMIT notice(tr("%1 can't be opened as a picture.").arg(name.isEmpty() ? tr("The file") : name));
    return true;
}

bool PageView::clickInControl(int at, const QPoint &viewportPos, const QPoint &globalPos, int clicks)
{
    if (!m_doc || fillBlockedAt(m_cursor.document(), at, at) || m_hf.active || m_note.active || m_cursor.document() != m_doc->story() || at < 0) return false;
    if (clicks == 1 && clickOnAddItem(viewportPos)) return true;
    const write::ContentControl c = controlUnder(at, viewportPos);
    if (!c.valid() || !c.editable || (clicks > 1 && c.props.kind != write::ControlKind::CheckBox && c.props.kind != write::ControlKind::ComboBox)) return false;   // (a check box flips at each click, however quick; the others are a double click's word)
    switch (c.props.kind) {
    case write::ControlKind::CheckBox:
        if (!c.props.lockContents) {
            const WriteDoc::StepName stepName(*m_doc, tr("Check Box"));
            write::toggleControlCheck(*m_doc, c.start);
        }
        m_cursor.setPosition(std::min(write::contentControlAt(*m_doc, c.start + 1).end + 1, m_doc->story()->characterCount() - 1));
        break;
    case write::ControlKind::DropDown:
    case write::ControlKind::Date:
        if (c.placeholder) write::selectControlContents(m_cursor, c);
        else m_cursor.setPosition(std::clamp(at, c.start + 1, c.end));
        if (!c.props.lockContents) Q_EMIT controlChoiceWanted(c.start, globalPos);
        break;
    case write::ControlKind::PlainText:
    case write::ControlKind::RichText:
        if (!c.placeholder || c.props.lockContents) return false;
        write::selectControlContents(m_cursor, c);
        break;
    case write::ControlKind::ComboBox:
        if (c.props.lockContents) return false;
        if (clicks > 1) {
            m_cursor.setPosition(std::clamp(at, c.start + 1, c.end));
            Q_EMIT controlChoiceWanted(c.start, globalPos);
            break;
        }
        if (!c.placeholder) return false;
        write::selectControlContents(m_cursor, c);
        break;
    case write::ControlKind::Picture:
        if (c.props.lockContents) return false;
        m_cursor.setPosition(c.start + 1);
        Q_EMIT controlPictureWanted(c.start);
        break;
    default:
        return false;
    }
    m_dragging = false;
    caretMoved();
    return true;
}

bool PageView::activateControlAtCaret(int key, const QPoint &globalPos)
{
    if (!m_doc || fillBlockedAtSelection() || m_hf.active || m_note.active || m_cursor.document() != m_doc->story() || m_cursor.hasSelection()) return false;
    const write::ContentControl c = write::contentControlAt(*m_doc, m_cursor.position());
    if (!c.valid() || !c.editable || c.props.lockContents) return false;
    if (c.props.kind == write::ControlKind::CheckBox && key == Qt::Key_Space) {
        const WriteDoc::StepName stepName(*m_doc, tr("Check Box"));
        write::toggleControlCheck(*m_doc, c.start);
        caretMoved();
        return true;
    }
    if (c.props.kind == write::ControlKind::Picture && key != Qt::Key_Space) {
        Q_EMIT controlPictureWanted(c.start);
        return true;
    }
    if (c.props.kind == write::ControlKind::ComboBox && key == Qt::Key_Down) {
        Q_EMIT controlChoiceWanted(c.start, globalPos);
        return true;
    }
    if ((c.props.kind == write::ControlKind::DropDown || c.props.kind == write::ControlKind::Date) && key != Qt::Key_Space) {
        Q_EMIT controlChoiceWanted(c.start, globalPos);
        return true;
    }
    return false;
}

// ---- legacy form fields

void PageView::setFormsOnly(bool on)
{
    if (m_formsOnly == on) return;
    m_formsOnly = on;
    if (on && m_doc) m_doc->discardRedo();   // (a step taken back before the protection began is not done again under it)
    m_formFloor = m_doc ? m_doc->lastStepSerial() : 0;
}

// In a document protected for forms, Undo takes back the steps made since the protection began (the fills, and the edits in sections it leaves out), and Redo does again those it took back:
// the step Undo or Redo would work on is one made after the protection began.
bool PageView::formHistoryOpen(bool redo) const
{
    if (!m_doc || m_searchBlocks > 0) return false;
    return (redo ? (m_doc->canRedo() ? m_doc->lastRedoSerial() : 0) : (m_doc->canUndo() ? m_doc->lastStepSerial() : 0)) > m_formFloor;
}

// Whether the key would change text it must not: the place it lands is the selection, and, for Backspace and Delete with nothing selected, the character (or with Ctrl the words, held to the
// paragraph) that goes.
bool PageView::keyEditsBlocked(int key, Qt::KeyboardModifiers m, bool entry) const
{
    int from = m_cursor.selectionStart(), to = m_cursor.selectionEnd();
    if (!m_cursor.hasSelection()) {
        const QTextBlock b = m_cursor.block();
        const bool ctrl = m & Qt::ControlModifier;
        if (key == Qt::Key_Backspace) from = ctrl && from > b.position() ? b.position() : std::max(0, from - 1);
        else if (key == Qt::Key_Delete) to = ctrl && to < b.position() + b.length() - 1 ? b.position() + b.length() - 1 : to + 1;
    }
    return entry ? fillBlockedAt(m_cursor.document(), from, to) : editsBlockedAt(m_cursor.document(), from, to);
}

bool PageView::fillBlockedAt(QTextDocument *story, int from, int to) const
{
    if (!editsBlockedAt(story, from, to)) return false;
    return !(m_formsOnly && m_readOnly && m_searchBlocks == 0 && m_doc && story == m_doc->story() && !write::formStructureCut(story, from, to) && write::controlFillOpen(*m_doc, story, from, to));
}

void PageView::setPartsOpen(bool on)
{
    if (m_partsOpen == on) return;
    m_partsOpen = on;
    m_perm.valid = false;
    if (on && m_doc) m_doc->discardRedo();   // (a step taken back before the protection began is not done again under it)
    m_formFloor = m_doc ? m_doc->lastStepSerial() : 0;   // (as for forms: Undo goes back no further than the edits made since the parts were opened)
}

const write::PermRanges &PageView::permRanges() const
{
    QTextDocument *story = m_doc ? m_doc->story() : nullptr;
    if (m_perm.story != story) {
        QObject::disconnect(m_perm.link);
        m_perm.story = story;
        m_perm.valid = false;
        // (a text with no mark stays so, unless what was put in holds an object's character: typing there is not read again)
        if (story) m_perm.link = connect(story, &QTextDocument::contentsChange, this, [this, story](int at, int, int added) {
            bool keep = m_perm.valid && m_perm.ranges.marks.isEmpty() && !m_perm.ranges.tooMany && added <= 256;
            for (int k = 0; keep && k < added; ++k) keep = story->characterAt(at + k) != QChar::ObjectReplacementCharacter;
            if (!keep) m_perm.valid = false;
        });
    }
    if (!m_perm.valid) {
        m_perm.ranges = write::permRangesOf(story, m_doc);
        m_perm.valid = true;
    }
    return m_perm.ranges;
}

const QVector<ControlMark> &PageView::partMarks()
{
    m_partMarks.clear();
    if (!m_doc || m_partsOpen || !m_partsShaded) return m_partMarks;
    for (const write::PermPart &p : permRanges().open)
        if (p.to > p.from && m_partMarks.size() < 20000) m_partMarks.push_back({p.from, p.to - 1, false, false, QString()});
    return m_partMarks;
}

bool PageView::inOpenPart(int from, int to) const
{
    return m_partsOpen && m_doc && write::permRangeOpen(permRanges(), from, to);
}

bool PageView::editsBlockedAtParagraphs() const
{
    if (editsBlockedAtSelection()) return true;
    return m_partsOpen && m_doc && m_cursor.document() == m_doc->story() && !write::permParagraphsOpen(permRanges(), m_doc->story(), m_cursor.selectionStart(), m_cursor.selectionEnd());
}

bool PageView::editsBlockedAtTable() const
{
    if (editsBlockedAtParagraphs()) return true;
    if (!m_partsOpen || !m_doc || m_cursor.document() != m_doc->story()) return false;
    // The whole table: the paragraphs in cells that follow one another round the caret's (a table next to it counts too, which is the locked side).
    QTextBlock first = m_cursor.block(), last = first;
    if (!write::inTable(first)) return false;
    while (first.previous().isValid() && write::inTable(first.previous())) first = first.previous();
    while (last.next().isValid() && write::inTable(last.next())) last = last.next();
    return !write::permParagraphsOpen(permRanges(), m_doc->story(), first.position(), last.position());
}

bool PageView::editsBlockedAt(QTextDocument *story, int from, int to) const
{
    if (m_searchBlocks > 0) return true;
    if (!m_readOnly) return m_doc && story == m_doc->story() && write::formStructureCut(story, from, to);
    if (m_doc && story == m_doc->story() && write::formStructureCut(story, from, to)) return true;
    if (m_partsOpen && m_doc && story == m_doc->story() && write::permRangeOpen(permRanges(), from, to)) {
        // A change that takes a paragraph break joins two paragraphs: the second takes the first's look, so both must lie wholly in open parts.
        return story->findBlock(std::min(from, to)) != story->findBlock(std::max(from, to)) && !write::permParagraphsOpen(permRanges(), story, from, to);
    }
    return !(m_formsOnly && m_doc && write::formsRangeOpen(*m_doc, story, from, to));
}

namespace {

// Whether the character at a place is the begin mark of a form field (which keeps the field's data).
bool isFormMark(QTextDocument *story, int position)
{
    if (position < 0 || position >= story->characterCount() - 1) return false;
    QTextCursor c(story);
    c.setPosition(position + 1);
    const QTextCharFormat f = c.charFormat();
    return f.hasProperty(write::prop::Atom) && write::storedBytes(f, write::prop::Atom).contains("ffData");
}

} // namespace

bool PageView::clickInFormField(int at, const QPoint &globalPos, int clicks)
{
    if (!m_doc || (m_readOnly && !m_formsOnly) || m_searchBlocks > 0 || m_shapeEditor || at < 0) return false;
    QTextDocument *story = m_cursor.document();
    const int begin = isFormMark(story, at) ? at : isFormMark(story, at - 1) ? at - 1 : -1;
    if (begin < 0) return false;
    const write::FormField f = write::formFieldBeginningAt(story, begin);
    if (!f.valid() || !f.fillable()) return false;
    if (f.kind == write::FormKind::CheckBox) {
        write::setFormChecked(*m_doc, story, begin, !f.checked);
    } else if (f.kind == write::FormKind::DropDown) {
        if (clicks > 1) return true;
        Q_EMIT formChoiceWanted(begin, globalPos);
    } else {
        return false;
    }
    m_cursor.setPosition(std::min(begin + 1, story->characterCount() - 1));
    m_dragging = false;
    caretMoved();
    viewport()->update();
    return true;
}

// What a text field that was typed in holds is finished (a number or a date put in the picture the field has) once the caret is no longer in it, or with `wherever`, now.
void PageView::finishFormEntry(bool wherever)
{
    QTextDocument *story = m_formEntry.isNull() ? nullptr : m_formEntry.document();
    if (!story || !m_doc) return;
    const int begin = m_formEntry.position() - 1;
    if (!wherever && m_cursor.document() == story) {
        const write::FormField here = write::formFieldAtSelection(story, m_cursor.selectionStart(), m_cursor.selectionEnd());
        if (here.valid() && here.begin == begin) return;
    }
    m_formEntry = QTextCursor();
    const write::FormField f = write::formFieldBeginningAt(story, begin);
    if (!f.valid() || f.kind != write::FormKind::Text || !f.fillable() || f.separate < 0) return;
    bool fits = true;
    const QString finished = write::finishedFormText(f, f.result, &fits);
    if (!fits) Q_EMIT notice(tr("What you typed doesn't fit this field's format."));
    else write::fillFormText(*m_doc, story, f.begin, finished, true);
}

// Leaves the field the caret is in (a number or a date is finished in its picture) for the next one, or the one before it.
void PageView::goToFormField(const write::FormField &here, bool backward)
{
    QTextDocument *story = m_cursor.document();
    m_formEntry = QTextCursor();   // (the field is finished here, whether or not it was typed in)
    if (here.valid() && here.kind == write::FormKind::Text && here.fillable() && here.separate >= 0) {
        bool fits = true;
        const QString finished = write::finishedFormText(here, here.result, &fits);
        if (!fits) Q_EMIT notice(tr("What you typed doesn't fit this field's format."));
        else write::fillFormText(*m_doc, story, here.begin, finished, true);
    }
    // The places to go to: the form fields and the content controls that are filled in, in the order of the text.
    struct Stop {
        int at;
        write::FormField field;
        write::ContentControl control;
    };
    QVector<Stop> stops;
    // (Both lists are read once, and what is asked of a control is asked of the one in hand; at most kMostStops places are walked.)
    constexpr int kMostStops = 20000;
    for (const write::FormField &f : write::formFields(story)) {
        if (stops.size() >= kMostStops) break;
        if (f.fillable()) stops.push_back({f.begin, f, write::ContentControl()});
    }
    if (m_formsOnly && story == m_doc->story())
        for (const write::ContentControl &c : write::contentControls(*m_doc)) {
            if (stops.size() >= 2 * kMostStops) break;
            if (write::controlFillOpenFor(c)) stops.push_back({c.start, write::FormField(), c});
        }
    std::stable_sort(stops.begin(), stops.end(), [](const Stop &a, const Stop &b) { return a.at < b.at; });
    if (stops.isEmpty()) return;
    int ref = here.valid() ? here.begin : m_cursor.selectionStart() - 1;
    if (!here.valid() && m_formsOnly && story == m_doc->story()) {
        const write::ContentControl in = write::contentControlAt(*m_doc, m_cursor.selectionStart(), story);
        if (in.valid() && in.contains(m_cursor.selectionStart()) && write::controlFillOpen(*m_doc, story, in.start + 1, in.start + 1)) ref = in.start;
    }
    const Stop *next = nullptr;
    if (!backward) {
        for (const Stop &st : std::as_const(stops))
            if (st.at > ref) { next = &st; break; }
        if (!next) next = &stops.first();
    } else {
        for (int i = int(stops.size()) - 1; i >= 0; --i)
            if (stops[i].at < ref) { next = &stops[i]; break; }
        if (!next) next = &stops.last();
    }
    if (next->field.valid()) {
        write::selectFormField(m_cursor, next->field);
        const QString kind = next->field.kind == write::FormKind::CheckBox ? tr("check box") : next->field.kind == write::FormKind::DropDown ? tr("drop-down list") : tr("text");
        announceFormStop(next->field.name, kind);
    } else {
        const write::ContentControl &c = next->control;
        const bool text = c.props.kind == write::ControlKind::PlainText || c.props.kind == write::ControlKind::RichText || c.props.kind == write::ControlKind::ComboBox;
        if (text && c.end > c.start + 1) write::selectControlContents(m_cursor, c);
        else m_cursor.setPosition(c.start + 1);
        QString kind = tr("text");
        switch (c.props.kind) {
        case write::ControlKind::RichText: kind = tr("rich text"); break;
        case write::ControlKind::ComboBox: kind = tr("combo box"); break;
        case write::ControlKind::DropDown: kind = tr("drop-down list"); break;
        case write::ControlKind::Date: kind = tr("date"); break;
        case write::ControlKind::CheckBox: kind = tr("check box"); break;
        default: break;
        }
        announceFormStop(!c.props.title.isEmpty() ? c.props.title : c.props.tag, kind);
    }
    caretMoved();
    viewport()->update();
}

// The name of the place Tab came to (its title, else its tag, else only its kind) is given to a screen reader as an announcement.
void PageView::announceFormStop(const QString &name, const QString &kind)
{
    const QString said = name.isEmpty() ? kind : tr("%1, %2").arg(name, kind);
    QAccessibleAnnouncementEvent event(this, said);
    QAccessible::updateAccessibility(&event);
}

bool PageView::formKey(QKeyEvent *e)
{
    if (!m_doc || m_shapeEditor || m_searchBlocks > 0 || (m_readOnly && !m_formsOnly)) return false;
    const Qt::KeyboardModifiers mods = e->modifiers() & ~Qt::KeypadModifier;
    QTextDocument *story = m_cursor.document();
    const int key = e->key();
    // Tab and Shift+Tab go from field to field in a document protected for forms (the one left is finished: a number or a date in its picture).
    if (m_formsOnly && (key == Qt::Key_Tab || key == Qt::Key_Backtab) && !(mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
        const bool backward = key == Qt::Key_Backtab || (mods & Qt::ShiftModifier);
        const write::FormField here = write::formFieldAtSelection(story, m_cursor.selectionStart(), m_cursor.selectionEnd());
        // (In text the protection leaves out, and not in a field, Tab is the ordinary key: a tab, or the next cell.)
        if (!here.valid() && !editsBlockedAtSelection()) return false;
        goToFormField(here, backward);
        return true;
    }
    if (mods & (Qt::ControlModifier | Qt::MetaModifier)) return false;
    const bool typed = !e->text().isEmpty() && e->text()[0].isPrint() && !(mods & Qt::AltModifier);
    const bool editing = typed || key == Qt::Key_Backspace || key == Qt::Key_Delete;
    const bool acts = key == Qt::Key_Space || key == Qt::Key_Return || key == Qt::Key_Enter || (key == Qt::Key_Down && (mods & Qt::AltModifier)) || key == Qt::Key_F4;
    if (!editing && !acts) return false;
    if (!write::fieldsNearSelection(story, m_cursor).any) return false;
    const write::FormField f = write::formFieldAtSelection(story, m_cursor.selectionStart(), m_cursor.selectionEnd());
    if (!f.valid() || m_cursor.selectionEnd() > f.end) return false;
    // Enter in a text field never splits the paragraph: in a protected document it goes on to the next field, as Tab does; in any other it does nothing.
    if (f.kind == write::FormKind::Text && (key == Qt::Key_Return || key == Qt::Key_Enter) && !(mods & Qt::AltModifier)) {
        if (m_formsOnly) goToFormField(f, false);
        return true;
    }
    if (!f.fillable()) return m_formsOnly;   // (a field that can't be filled in: in a protected document the key is no edit of anything)
    if (f.kind == write::FormKind::CheckBox) {
        if (key == Qt::Key_Space && !(mods & Qt::AltModifier)) write::setFormChecked(*m_doc, story, f.begin, !f.checked);
        else if (!(m_formsOnly || key == Qt::Key_Space)) return false;
        caretMoved();
        viewport()->update();
        return true;
    }
    if (f.kind == write::FormKind::DropDown) {
        if (key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_F4 || (key == Qt::Key_Down && (mods & Qt::AltModifier))) {
            QRect r;
            Q_EMIT formChoiceWanted(f.begin, caretRect(&r) ? viewport()->mapToGlobal(r.bottomLeft()) : QCursor::pos());
        } else if (typed && !f.entries.isEmpty()) {
            // (A letter chooses the next entry that begins with it.)
            const QString letter = e->text().left(1);
            for (int k = 1; k <= f.entries.size(); ++k) {
                const int index = (std::max(f.chosen, 0) + k) % int(f.entries.size());
                if (f.entries.at(index).startsWith(letter, Qt::CaseInsensitive)) {
                    write::chooseFormEntry(*m_doc, story, f.begin, index);
                    break;
                }
            }
        } else if (!m_formsOnly) {
            return false;
        }
        caretMoved();
        viewport()->update();
        return true;
    }
    // A text field: the key edits its result, held to the field's longest text and case.
    if (!editing) return m_formsOnly;
    write::FormField entry;
    if (!formEntryField(&entry)) return m_formsOnly;   // (a document that tracks its changes tracks what is typed in the field: the ordinary edit; a result with marks inside is not edited a letter at a time)
    enterInFormField(entry, key, typed ? e->text() : QString());
    return true;
}

// The text field the selection is in when what is typed, pasted, or committed is to be a fill of it: one that can be filled in, whose result is plain text (no marks inside). In a document that
// tracks its changes and is not protected for forms the edit is the ordinary one, tracked (and held to no longest text).
bool PageView::formEntryField(write::FormField *out) const
{
    if (!m_doc || m_shapeEditor || m_searchBlocks > 0 || (m_readOnly && !m_formsOnly)) return false;
    QTextDocument *story = m_cursor.document();
    if (!write::fieldsNearSelection(story, m_cursor).any) return false;
    const write::FormField f = write::formFieldAtSelection(story, m_cursor.selectionStart(), m_cursor.selectionEnd());
    if (!f.valid() || m_cursor.selectionEnd() > f.end || f.kind != write::FormKind::Text || !f.fillable()) return false;
    if (!m_formsOnly && m_doc->trackChanges()) return false;
    if (f.separate < 0 || f.end - f.separate - 1 != f.result.size()) return false;
    *out = f;
    return true;
}

// What the selection of a text field's result becomes with `typedIn` in its place (Backspace and Delete, with none, take the character beside the caret), held to the field's longest text and
// case. Text from a paste or an input method is one paragraph: a line break in it is a space.
void PageView::enterInFormField(const write::FormField &f, int key, const QString &typedIn)
{
    QTextDocument *story = m_cursor.document();
    QString put = typedIn;
    put.replace(QStringLiteral("\r\n"), QStringLiteral(" "));
    for (const QChar br : {QChar(u'\n'), QChar(u'\r'), QChar(QChar::ParagraphSeparator), QChar(QChar::LineSeparator)}) put.replace(br, QLatin1Char(' '));
    const int start = f.separate + 1;
    int a = std::clamp(m_cursor.selectionStart(), start, f.end) - start, b = std::clamp(m_cursor.selectionEnd(), start, f.end) - start;
    QString text = f.result;
    if (put.isEmpty() && a == b && key == Qt::Key_Backspace && a > 0) --a;
    else if (put.isEmpty() && a == b && key == Qt::Key_Delete && b < text.size()) ++b;
    text.replace(a, b - a, put);
    QString shown;
    // (A key that goes on from the last one typed in this field, with nothing done since, is part of that key's step.)
    const int kind = put.isEmpty() ? key : key < 0 ? -1 : 0;   // (a paste or a commit, with no key: -1, and it is a step of its own)
    const bool joins = kind >= 0 && !m_cursor.hasSelection() && !m_formEntry.isNull() && m_formEntry.document() == story && m_formEntry.position() == f.begin + 1 && m_formTyped.kind == kind &&
                       m_formTyped.caret == m_cursor.position() && m_formTyped.undo == story->availableUndoSteps() && m_formTyped.revision == story->revision();
    const bool done = write::fillFormText(*m_doc, story, f.begin, text, false, &shown, joins);
    if (done) {   // (the field is finished when the caret leaves it)
        m_formEntry = QTextCursor(story);
        m_formEntry.setPosition(f.begin + 1);
        m_formEntry.setKeepPositionOnInsert(true);
    }
    const int caret = std::min<int>(a + int(put.size()), int(shown.size()));
    m_cursor.setPosition(start + caret);
    if (done) m_formTyped = {kind, m_cursor.position(), story->availableUndoSteps(), story->revision()};
    caretMoved();
    viewport()->update();
}

// Paste (the text of the clipboard) into a text field is a fill of it; false where the selection is in none.
bool PageView::pasteIntoFormField()
{
    write::FormField f;
    if (!formEntryField(&f)) return false;
    const QMimeData *mime = QApplication::clipboard()->mimeData();
    if (!mime || !mime->hasText() || mime->hasUrls()) return false;
    enterInFormField(f, -1, mime->text());
    return true;
}

bool PageView::followLinkAt(int at)
{
    if (!m_doc || m_hf.active || m_note.active || m_cursor.document() != m_doc->story()) return false;
    const Hyperlink link = hyperlinkAt(*m_doc, at);
    if (link.valid() && link.anchor.isEmpty() && !link.address.isEmpty()) {
        if (mayFollow(link.address) || isFileLink(link.address)) Q_EMIT linkFollowed(link.address, link.text);
        else Q_EMIT notice(tr("JeffWrite opens links to web addresses, email addresses, and documents or pictures on this computer only."));
        return true;
    }
    const int target = linkTargetAt(*m_doc, at);
    if (target < 0) return false;
    QTextCursor c(m_doc->story());
    c.setPosition(target);
    showCursor(c);
    return true;
}

void PageView::contextMenuEvent(QContextMenuEvent *e)
{
    if (!m_doc) return;
    if (e->reason() == QContextMenuEvent::Mouse) {
        e->accept();
        Q_EMIT contextMenuWanted(e->globalPos());
        m_contextAt = -1;
        return;
    }
    m_contextAt = -1;   // (from the keyboard it is the caret's)
    e->accept();
    Q_EMIT contextMenuWanted(menuAnchor());
}

// Where the menu opens when the keyboard asks for it, on the screen: below the picked picture, shape, or text box, else below the caret.
QPoint PageView::menuAnchor()
{
    QRectF box;
    if (const int picture = selectedPictureForCommands(); picture >= 0 && (m_hf.active ? sidePictureRect(picture, &box) : pictureRect(picture, &box))) {
        const QRect in = viewport()->rect().adjusted(0, 0, -1, -1);
        return viewport()->mapToGlobal(QPoint(std::clamp(int(box.center().x()), in.left(), in.right()), std::clamp(int(box.center().y()), in.top(), in.bottom())));
    }
    QRect r;
    caretRect(&r);
    return viewport()->mapToGlobal(r.bottomLeft());
}

void PageView::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ControlModifier) {
        const double steps = e->angleDelta().y() / 120.0;
        if (steps != 0) setZoom(std::round(m_zoom * 10 + steps) / 10);
        e->accept();
        return;
    }
    if (m_sideToSide && e->angleDelta().x() == 0 && e->angleDelta().y() != 0) {
        // (Pages side by side: the wheel turns them past.)
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - e->angleDelta().y());
        if (!pagesComplete() && horizontalScrollBar()->value() >= horizontalScrollBar()->maximum() - 2) startPagination();
        e->accept();
        return;
    }
    QAbstractScrollArea::wheelEvent(e);
    if (!pagesComplete() && verticalScrollBar()->value() >= verticalScrollBar()->maximum() - 2) startPagination();
}

// ---- dragging text

namespace {
constexpr char kTextDragMime[] = "application/x-jeffwrite-text";
}

QMimeData *PageView::prepareTextDrag()
{
    if (!m_doc || !m_cursor.hasSelection() || m_hf.active || m_note.active || m_cursor.document() != m_doc->story()) return nullptr;
    // (As with Cut, half a content control is not taken out.)
    if (splitsContentControl(m_cursor.document(), m_cursor.selectionStart(), m_cursor.selectionEnd())) return nullptr;
    m_textDrag.selection = m_cursor;
    m_textDrag.active = true;
    m_textDrag.done = false;
    auto *mime = new QMimeData;
    mime->setText(plainTextOf(selectionFragment(m_cursor)));
    mime->setData(QString::fromLatin1(kTextDragMime), QByteArray::number(qulonglong(m_doc->id())));
    return mime;
}

void PageView::startTextDrag()
{
    QPointer<PageView> self(this);
    m_textDrag.pending = false;
    std::unique_ptr<QMimeData> mime(prepareTextDrag());
    if (!mime) return;
    m_dragging = false;
    m_autoscroll.stop();
    auto *drag = new QDrag(viewport());
    drag->setMimeData(mime.release());
    const Qt::DropAction result = drag->exec(Qt::CopyAction | Qt::MoveAction, Qt::MoveAction);
    if (!self) return;
    // A target outside this view took the text as a move: it leaves here.
    if (result == Qt::MoveAction && !m_textDrag.done && m_doc && m_textDrag.selection.hasSelection() && m_textDrag.selection.document() == m_doc->story()) {
        QTextCursor cut = m_textDrag.selection;
        removeSelection(*m_doc, cut);
        m_cursor = cut;
        caretMoved();
    }
    m_textDrag = TextDrag();
}

bool PageView::wantsTextDrop(const QMimeData *mime) const
{
    // (Select Objects never changes the words: a drop of text is not taken while it is on.)
    return m_doc && !m_selectObjectsMode && m_searchBlocks == 0 && (!m_readOnly || rangesOpen()) && !m_hf.active && !m_note.active && mime && (mime->hasFormat(QString::fromLatin1(kTextDragMime)) || ((mime->hasText() || mime->hasHtml() || hasRtfFormat(mime)) && !mime->hasUrls()));
}

bool PageView::dropText(QDropEvent *e)
{
    const RouteName routeName(m_doc, tr("Drag and Drop"));
    const QMimeData *mime = e->mimeData();
    if (!wantsTextDrop(mime)) return false;
    const int at = positionAt(hitAt(e->position().toPoint()));
    // (The place the text lands, which is where the drop is: not where the caret is. A move also takes the text away from where it was.)
    if (at < 0 || editsBlockedAt(m_doc->story(), at, at)) {
        e->ignore();
        return true;
    }
    if (mime->hasFormat(QString::fromLatin1(kTextDragMime)) && m_textDrag.active && m_textDrag.selection.hasSelection()) {
        Qt::KeyboardModifiers copyKeys = Qt::ControlModifier;
#ifdef Q_OS_MACOS
        copyKeys |= Qt::AltModifier;
#endif
        const bool copy = (e->modifiers() & copyKeys) || e->possibleActions() == Qt::CopyAction;
        QTextCursor moved = m_textDrag.selection;
        if (!(!copy && editsBlockedAt(moved.document(), moved.selectionStart(), moved.selectionEnd())) && moveSelectedText(*m_doc, moved, at, copy)) {
            m_cursor = moved;
            caretMoved();
            m_textDrag.done = true;
            e->setDropAction(copy ? Qt::CopyAction : Qt::MoveAction);
            e->accept();
        } else {
            e->ignore();
        }
        return true;
    }
    // Text from another program goes in as a paste does (the same order of forms, smart paste, one step, the Paste Options button); nothing usable in it, the drop is refused.
    const QTextCursor before = m_cursor;
    m_cursor.setPosition(at);
    if (!pasteSource(sourceOfDrop(mime))) {
        m_cursor = before;
        e->ignore();
        return true;
    }
    e->acceptProposedAction();
    return true;
}

} // namespace jp::write
