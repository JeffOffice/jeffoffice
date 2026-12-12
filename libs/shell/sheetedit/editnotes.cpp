// The notes and the links of the cells: putting them on, changing them, and taking them off. One step of Undo each; the model they are kept in is core/anchors.h.
#include "sheetedit/editsession.h"

#include "sheet/cellref.h"
#include "sheet/textmatch.h"

#include <algorithm>
#include <map>

namespace jp::crunch {

using jp::office::sheet::CellRange;
using jp::office::sheet::LinkSpec;
using jp::office::sheet::NoteInfo;

namespace {

// The most characters of a note a cell can hold.
constexpr int kMaxNoteLength = 32767;

EditSession::Outcome refused(const QString &why)
{
    EditSession::Outcome o;
    o.ok = false;
    o.problem = why;
    return o;
}

} // namespace

bool EditSession::bookTakesNotes(QString *why) const
{
    // (a workbook read from a text or web page file has no notes in it to keep, and nothing to carry them to)
    if (const QString kind = m_book->book->convertedKind(); m_book->book->isConverted() && kind != QLatin1String(".xls") && kind != QLatin1String(".ods") && kind != QLatin1String(".fods")) {
        if (why) *why = tr("Notes can't be added to a workbook opened from this kind of file.");
        return false;
    }
    return true;
}

bool EditSession::canEditNotes(int sheet, QString *why) const
{
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return false;
    };
    if (!canEdit(why) || !canEditSheet(sheet, why)) return false;
    if (!bookTakesNotes(why)) return false;
    if (m_anchors.truncated(sheet)) return refuse(tr("This sheet has more notes than JeffCrunch changes (%1). It shows them, and keeps them, but doesn't put notes on it or take them off.").arg(jp::office::sheet::kMaxModelNotes));
    return true;
}

EditSession::Outcome EditSession::setNote(int sheet, quint32 row, quint32 col, const QString &text, const QString &author, bool shown, const QString &stepText)
{
    QString why;
    if (!canEditNotes(sheet, &why)) return refused(why);
    if (row >= jp::office::sheet::kMaxRows || col >= jp::office::sheet::kMaxColumns) return refused(tr("That cell is outside the sheet."));
    const jp::office::sheet::Sheet &model = m_book->calc->sheet(sheet);
    if (model.isProtected && model.protection.objects) return refused(tr("This sheet is protected, so its notes can't be changed. Take the protection off first."));
    if (text.isEmpty()) return refused(tr("A note needs some words. To take a note away, delete it."));
    if (text.size() > kMaxNoteLength) return refused(tr("A note can have up to %1 characters. Shorten it, and try again.").arg(kMaxNoteLength));
    const NoteInfo *was = m_anchors.noteAt(sheet, row, col);
    if (was && was->threaded) return refused(tr("This note is a conversation of comments. Change it with the commands in Comments, on the Review tab."));
    if (!was && qint64(m_anchors.notes(sheet).size()) >= jp::office::sheet::kMaxNotes) return refused(tr("A sheet can have up to %1 notes.").arg(jp::office::sheet::kMaxNotes));
    NoteInfo now;
    now.text = text;
    now.shown = shown;
    now.author = was ? was->author : author;
    if (was && was->text == text) now.date = was->date;   // (the date stays with the words it was written for)
    if (was) now.box = was->box;
    if (was) {
        // (the formatted text and the shape the note has in the file go on with it: they are written while the words are those they were read with)
        now.runs = was->runs;
        now.runsFor = was->runsFor;
        now.shape = was->shape;
    }
    if (was && *was == now) return Outcome();   // (nothing to change)
    SideEdit edit;
    edit.sheet = sheet;
    SideEdit::Note n;
    n.row = row;
    n.col = col;
    if (was) n.before = *was;
    n.after = now;
    edit.notes.push_back(std::move(n));
    Step step;
    step.sides.push_back(std::move(edit));
    pushNoGrowth(std::move(step), stepText);
    return Outcome();
}

EditSession::Outcome EditSession::replaceInNotes(const std::vector<CellSpot> &cells, const jp::office::sheet::TextPattern &pattern, const QString &with, ReplaceResult *result)
{
    if (result) *result = ReplaceResult();
    const jp::office::sheet::TextMatcher matcher(pattern);
    if (!matcher.valid()) return refused(tr("Type the text to look for."));
    if (qint64(cells.size()) > kMaxCellsPerEdit) return refused(tr("That is more cells than JeffCrunch changes at once (%1). Narrow the search, and replace again.").arg(QLocale().toString(kMaxCellsPerEdit)));
    std::map<int, SideEdit> sides;
    ReplaceResult done;
    for (const CellSpot &spot : cells) {
        QString why;
        if (!canEditNotes(spot.sheet, &why)) return refused(why);
        const jp::office::sheet::Sheet &model = m_book->calc->sheet(spot.sheet);
        if (model.isProtected && model.protection.objects) return refused(tr("This sheet is protected, so its notes can't be changed. Take the protection off first."));
        const NoteInfo *was = m_anchors.noteAt(spot.sheet, spot.row, spot.col);
        if (!was) continue;
        int count = 0;
        const QString text = matcher.replaced(was->text, with, &count);
        if (count == 0 || text == was->text) continue;
        const QString where = jp::office::sheet::cellName(spot.row, spot.col);
        if (was->threaded) {
            ++done.threadedLeft;   // (a conversation of comments is changed with the Review tab's commands: it is left as it is, and counted)
            continue;
        }
        if (text.isEmpty()) return refused(tr("Replacing in the note in %1 would leave it with no words. Nothing was replaced.").arg(where));
        if (text.size() > kMaxNoteLength) return refused(tr("Replacing in the note in %1 would make it longer than %2 characters. Nothing was replaced.").arg(where, QLocale().toString(kMaxNoteLength)));
        NoteInfo now = *was;
        now.text = text;
        now.date = NoteInfo().date;   // (the words changed, so the date they were written on is cleared, as when a note's words are edited)
        SideEdit &edit = sides[spot.sheet];
        edit.sheet = spot.sheet;
        SideEdit::Note n;
        n.row = spot.row;
        n.col = spot.col;
        n.before = *was;
        n.after = now;
        edit.notes.push_back(std::move(n));
        ++done.cells;
        done.occurrences += count;
    }
    if (result) *result = done;
    if (done.cells == 0) return Outcome();
    Step step;
    for (auto &entry : sides) step.sides.push_back(std::move(entry.second));
    pushNoGrowth(std::move(step), tr("Replace All"));
    return Outcome();
}

EditSession::Outcome EditSession::deleteNotes(int sheet, const std::vector<std::pair<quint32, quint32>> &cells, const QString &stepText)
{
    QString why;
    if (!canEditNotes(sheet, &why)) return refused(why);
    const jp::office::sheet::Sheet &model = m_book->calc->sheet(sheet);
    if (model.isProtected && model.protection.objects) return refused(tr("This sheet is protected, so its notes can't be changed. Take the protection off first."));
    SideEdit edit;
    edit.sheet = sheet;
    bool threaded = false;
    for (const auto &c : cells) {
        const NoteInfo *was = m_anchors.noteAt(sheet, c.first, c.second);
        if (!was) continue;
        if (was->threaded) {
            threaded = true;
            continue;
        }
        SideEdit::Note n;
        n.row = c.first;
        n.col = c.second;
        n.before = *was;
        edit.notes.push_back(std::move(n));
    }
    if (edit.notes.empty()) return threaded ? refused(tr("This note is a conversation of comments. Change it with the commands in Comments, on the Review tab.")) : Outcome();
    Step step;
    step.sides.push_back(std::move(edit));
    pushNoGrowth(std::move(step), stepText);
    return Outcome();
}

EditSession::Outcome EditSession::showNotes(int sheet, const std::vector<std::pair<quint32, quint32>> &cells, bool shown, const QString &stepText)
{
    QString why;
    if (!canEditNotes(sheet, &why)) return refused(why);
    SideEdit edit;
    edit.sheet = sheet;
    for (const auto &c : cells) {
        const NoteInfo *was = m_anchors.noteAt(sheet, c.first, c.second);
        if (!was || was->shown == shown) continue;
        SideEdit::Note n;
        n.row = c.first;
        n.col = c.second;
        n.before = *was;
        NoteInfo now = *was;
        now.shown = shown;
        n.after = now;
        edit.notes.push_back(std::move(n));
    }
    if (edit.notes.empty()) return Outcome();
    Step step;
    step.sides.push_back(std::move(edit));
    pushNoGrowth(std::move(step), stepText);
    return Outcome();
}

EditSession::Outcome EditSession::setNoteBox(int sheet, quint32 row, quint32 col, const jp::office::sheet::NoteBox &box, const QString &stepText)
{
    return changeNoteBox(sheet, row, col, box, stepText, false);
}

EditSession::Outcome EditSession::resetNoteBox(int sheet, quint32 row, quint32 col, const QString &stepText)
{
    return changeNoteBox(sheet, row, col, jp::office::sheet::NoteBox(), stepText, true);
}

EditSession::Outcome EditSession::changeNoteBox(int sheet, quint32 row, quint32 col, const jp::office::sheet::NoteBox &box, const QString &stepText, bool reset)
{
    QString why;
    if (!canEditNotes(sheet, &why)) return refused(why);
    const jp::office::sheet::Sheet &model = m_book->calc->sheet(sheet);
    if (model.isProtected && model.protection.objects) return refused(tr("This sheet is protected, so its notes can't be changed. Take the protection off first."));
    const NoteInfo *was = m_anchors.noteAt(sheet, row, col);
    if (!was) return refused(tr("There is no note on that cell."));
    if (!box.set && !reset) return refused(tr("Drag the note's box to where you want it on the sheet."));
    if (was->threaded) return refused(tr("This note is a conversation of comments. Change it with the commands in Comments, on the Review tab."));
    NoteInfo now = *was;
    now.box = box;
    if (*was == now) return Outcome();   // (nothing to change)
    SideEdit edit;
    edit.sheet = sheet;
    SideEdit::Note n;
    n.row = row;
    n.col = col;
    n.before = *was;
    n.after = now;
    edit.notes.push_back(std::move(n));
    Step step;
    step.sides.push_back(std::move(edit));
    pushNoGrowth(std::move(step), stepText);
    return Outcome();
}

EditSession::Outcome EditSession::checkLink(int sheet, const CellRange &range, const LinkSpec &link) const
{
    QString why;
    if (!canEditNotes(sheet, &why)) return refused(why);
    if (!range.valid || range.row2 >= jp::office::sheet::kMaxRows || range.col2 >= jp::office::sheet::kMaxColumns) return refused(tr("That cell is outside the sheet."));
    if (link.target.isEmpty() && link.location.isEmpty()) return refused(tr("A link needs an address or a place to go to."));
    if (link.target.size() > jp::office::sheet::kMaxLinkTarget || link.location.size() > jp::office::sheet::kMaxLinkTarget)
        return refused(tr("That address is longer than a link can hold (%1 characters).").arg(jp::office::sheet::kMaxLinkTarget));
    if (link.target.size() > jp::office::sheet::kMaxNewLinkAddress)
        return refused(tr("That address is longer than a link can hold in files other programs open (%1 characters).").arg(jp::office::sheet::kMaxNewLinkAddress));
    if (link.tip.size() > jp::office::sheet::kMaxNewLinkTip) return refused(tr("A screen tip can have up to %1 characters.").arg(jp::office::sheet::kMaxNewLinkTip));
    if (link.tip.size() > jp::office::sheet::kMaxLinkText || link.display.size() > jp::office::sheet::kMaxLinkText) return refused(tr("That text is too long for a link (up to %1 characters).").arg(jp::office::sheet::kMaxLinkText));
    if (jp::office::sheet::linkKind(link) == jp::office::sheet::LinkKind::Unsafe) return refused(tr("That kind of address runs a script or carries a page inside itself, so it can't be made a link."));
    const jp::office::sheet::Sheet &model = m_book->calc->sheet(sheet);
    if (model.isProtected) {
        if (!model.protection.allowInsertLinks) return refused(tr("This sheet is protected, so links can't be put on it. Take the protection off first (Review, Unprotect Sheet)."));
        return lockedCellsIn(sheet, range);
    }
    return Outcome();
}

// Not ok if a cell of the range is locked on a protected sheet (a cell that holds nothing has the lock of its row or its column), or if the range is more cells than are looked at.
EditSession::Outcome EditSession::lockedCellsIn(int sheet, const CellRange &range) const
{
    if (range.cellCount() > kMaxCellsLockLooked) return refused(tr("That is more cells (%1) than are looked at to see that none is locked. Select fewer cells.").arg(QLocale().toString(qint64(kMaxCellsLockLooked))));
    const jp::office::sheet::Sheet &model = m_book->calc->sheet(sheet);
    for (quint32 r = range.row1; r <= range.row2; ++r)
        for (quint32 c = range.col1; c <= range.col2; ++c) {
            const std::optional<jp::office::sheet::Cell> cell = model.cells.find(r, c);
            if (isLocked(sheet, cell ? cell->style : implicitStyle(sheet, r, c), r, c)) return refused(lockedMessage());
        }
    return Outcome();
}

EditSession::Outcome EditSession::setLink(int sheet, const CellRange &range, const LinkSpec &link, const QString &stepText)
{
    const Outcome checked = checkLink(sheet, range, link);
    if (!checked.ok) return checked;
    SideEdit edit;
    edit.sheet = sheet;
    for (const LinkSpec &l : m_anchors.links(sheet))
        if (l.range.row1 >= range.row1 && l.range.row2 <= range.row2 && l.range.col1 >= range.col1 && l.range.col2 <= range.col2) edit.linksRemoved.push_back(l);
    if (qint64(m_anchors.links(sheet).size()) - qint64(edit.linksRemoved.size()) >= jp::office::sheet::kMaxLinks) return refused(tr("A sheet can have up to %1 links.").arg(jp::office::sheet::kMaxLinks));
    LinkSpec now = link;
    now.range = range;
    now.relId.clear();
    if (edit.linksRemoved.size() == 1 && edit.linksRemoved[0] == now) return Outcome();   // (nothing to change)
    edit.linksAdded.push_back(std::move(now));
    Step step;
    step.sides.push_back(std::move(edit));
    pushNoGrowth(std::move(step), stepText);
    return Outcome();
}

EditSession::Outcome EditSession::removeLinks(int sheet, const CellRange &range, const QString &stepText)
{
    QString why;
    if (!canEditNotes(sheet, &why)) return refused(why);
    const jp::office::sheet::Sheet &model = m_book->calc->sheet(sheet);
    if (model.isProtected) {
        if (!model.protection.allowInsertLinks) return refused(tr("This sheet is protected, so its links can't be changed. Take the protection off first (Review, Unprotect Sheet)."));
        // (the links on the cells it may not change stay: every cell of the range is looked at)
        const Outcome locked = lockedCellsIn(sheet, range);
        if (!locked.ok) return locked;
    }
    SideEdit edit;
    edit.sheet = sheet;
    for (const LinkSpec &l : m_anchors.links(sheet))
        if (l.range.row1 <= range.row2 && l.range.row2 >= range.row1 && l.range.col1 <= range.col2 && l.range.col2 >= range.col1) edit.linksRemoved.push_back(l);
    if (edit.linksRemoved.empty()) return Outcome();
    Step step;
    step.sides.push_back(std::move(edit));
    pushNoGrowth(std::move(step), stepText);
    return Outcome();
}

SideEdit EditSession::notesAndLinksIn(int sheet, const CellRange &range, int *keptCut) const
{
    SideEdit edit;
    edit.sheet = sheet;
    for (const auto &n : m_anchors.notes(sheet)) {
        const quint32 row = quint32(n.first >> 32), col = quint32(n.first & 0xFFFFFFFFu);
        if (!range.contains(row, col)) continue;
        // (a thread with more comments than are read is not cleared: Undo could not bring back the comments that were never read)
        if (n.second.threadCut) {
            if (keptCut) ++*keptCut;
            continue;
        }
        SideEdit::Note note;
        note.row = row;
        note.col = col;
        note.before = n.second;
        edit.notes.push_back(std::move(note));
    }
    for (const LinkSpec &l : m_anchors.links(sheet))
        if (l.range.row1 <= range.row2 && l.range.row2 >= range.row1 && l.range.col1 <= range.col2 && l.range.col2 >= range.col1) edit.linksRemoved.push_back(l);
    return edit;
}

EditSession::Outcome EditSession::clearNotesAndLinks(int sheet, const CellRange &range, const QString &stepText)
{
    QString why;
    if (!canEditNotes(sheet, &why)) return refused(why);
    int keptCut = 0;
    SideEdit edit = notesAndLinksIn(sheet, range, &keptCut);
    if (edit.empty()) return keptCut ? refused(tr("The comments here have more replies than JeffCrunch reads (%1), so it doesn't clear them: an Undo could not bring back what it never read.").arg(jp::office::sheet::kMaxThreadComments)) : Outcome();
    Step step;
    step.sides.push_back(std::move(edit));
    pushNoGrowth(std::move(step), stepText);
    return Outcome();
}

} // namespace jp::crunch
