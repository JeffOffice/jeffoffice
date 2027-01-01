#include "core/trackpolicy.h"

#include "core/editops.h"
#include "core/reviewops.h"

#include <QCoreApplication>
#include <QSet>
#include <QStringList>

namespace jp::write {

namespace {

bool startsWithAny(const QString &id, const QStringList &prefixes)
{
    for (const QString &p : prefixes)
        if (id.startsWith(p)) return true;
    return false;
}

QSet<QString> setOf(std::initializer_list<const char *> ids)
{
    QSet<QString> out;
    for (const char *id : ids) out.insert(QLatin1String(id));
    return out;
}

} // namespace

TrackPolicy trackPolicyOf(const QString &id, bool *known)
{
    if (known) *known = true;
    // Recorded as tracked changes (the probe in the review tests shows each makes marks, or is held by the code it calls): the look of characters and paragraphs, special characters, breaks,
    // styles of paragraphs, cut and paste, and the table commands (core/tableops.cpp turns down the ones it does not record). Insert Left and Insert Right (and the columns that pasting cells as
    // columns or merging a table puts in) record a cell put in each row and the grid as it was; Delete Columns and Delete Cells, Shift Left record a deleted cell in each cell they take out (they stay
    // until the change is accepted); Delete Cells, Shift Up, Merge, and Split are made as they are with Track Changes off, and say so.
    static const QStringList trackedPrefixes = {QStringLiteral("fmt."), QStringLiteral("ls."), QStringLiteral("insert.special."), QStringLiteral("para.border."), QStringLiteral("style.heading"),
                                                QStringLiteral("style.apply:"), QStringLiteral("symbol.insert:"), QStringLiteral("table."), QStringLiteral("insert.ready."),
                                                QStringLiteral("edit.pasteTable"), QStringLiteral("layout.sectionBreak"), QStringLiteral("insert.chart."), QStringLiteral("insert.textBox."),
                                                QStringLiteral("insert.object."),
                                                // the properties of a section that a person changes: page setup, margins, size, orientation, columns, line numbers, and page borders (core/sectionrecord.cpp)
                                                QStringLiteral("list.level."), QStringLiteral("layout.margins."), QStringLiteral("layout.size."), QStringLiteral("layout.columns."), QStringLiteral("layout.lineNumbers.")};
    static const QSet<QString> tracked = setOf({"review.thesaurus", "edit.cut", "edit.paste", "edit.pasteMerge", "edit.pasteText", "edit.pasteSpecial", "edit.pasteFormat", "edit.pasteListContinue", "edit.pasteListMerge",
        "edit.pasteListNew", "insert.pageBreak", "insert.blankPage", "insert.symbol", "layout.columnBreak", "para.horizontalLine", "para.bordersShading", "para.dialog", "para.frame", "para.insertFrame", "para.indentInc", "para.indentDec", "para.bullets", "para.numbers", "list.bulletNone", "list.numberNone", "list.defineBullet", "list.defineNumber", "list.defineMultilevel", "style.normal",
        "refs.footnote", "refs.endnote", "refs.addText.1", "refs.addText.2", "refs.addText.3", "refs.addText.none", "insert.cover.band", "insert.cover.classic", "insert.cover.plain", "review.noProof", "review.language",
        "insert.table", "insert.convertTextToTable", "layout.pageSetup", "layout.customMargins", "layout.moreSizes", "layout.landscape", "layout.portrait", "design.pageBorders", "outline.moveUp", "outline.moveDown", "outline.promote", "outline.demote", "outline.toHeading1", "outline.toBody",
        // drawings put in (a picture, an icon, a barcode, a canvas, a worksheet or other object): one inserted change, as a chart is
        "insert.picture", "insert.pictureClipboard", "insert.onlinePicture", "insert.icons", "insert.barcode", "insert.drawingCanvas", "edit.pastePicture", "edit.pasteObject", "insert.worksheet",
        "insert.worksheet.clipboard"});
    // Tracked in the text, but not yet in a table's cell.
    static const QSet<QString> inText = setOf({"insert.dropCap.dropped", "insert.dropCap.none", "insert.dropCap.options"});
    // Looking, finding, saving, opening, the way changes are shown, and settings of the document that are not edits of it (Insert Header and Footer too: nothing marks a new header or footer as
    // inserted, in the other program's files either; the words typed in it are recorded).
    static const QStringList neutralPrefixes = {QStringLiteral("ribbon"), QStringLiteral("_q_"), QStringLiteral("file."), QStringLiteral("view."), QStringLiteral("zoom."), QStringLiteral("win."),
                                                QStringLiteral("help."), QStringLiteral("find."), QStringLiteral("show."), QStringLiteral("review."), QStringLiteral("outline.level."),
                                                QStringLiteral("hf.go"), QStringLiteral("comment."), QStringLiteral("layout.hyphenation."), QStringLiteral("mail.recipients."),
                                                QStringLiteral("mail.finish."), QStringLiteral("mail.type.")};
    static const QSet<QString> neutral = setOf({"insert.header", "insert.footer", "edit.copy", "edit.copyFormat", "edit.repeat", "edit.find", "edit.clearHighlighting", "edit.formatPainter", "edit.goTo", "edit.lastPlace", "edit.selectAll", "edit.selectSimilar", "edit.extendSelection", "edit.shrinkSelection", "edit.selectObjects",
        "edit.clipboardPane", "edit.undo", "edit.redo", "edit.replace", "outline.close", "outline.collapse", "outline.expand", "outline.firstLineOnly", "outline.showFormatting", "outline.showLevel",
        "style.pane", "style.inspector", "style.inspectorPane", "style.manage", "style.modify", "style.new", "style.update", "refs.nextFootnote", "refs.previousFootnote", "refs.nextEndnote",
        "refs.previousEndnote", "refs.showNotes", "refs.citationStyle", "refs.manageSources", "hf.close", "hf.showDocumentText", "hf.previousSection", "hf.nextSection", "fields.toggleCode",
        "fields.toggleAllCodes", "insert.manageBlocks", "insert.saveBlock", "insert.cover.save", "insert.textBox.save", "design.themes.browse", "design.themes.save", "mail.preview",
        "mail.highlight", "mail.first", "mail.last", "mail.next", "mail.prev", "mail.find", "mail.check", "mail.editList", "mail.matchFields", "picture.lockAspect", "object.format", "shape.createLink",
        "shape.breakLink"});
    // Changes that are not recorded yet, each made as it is with Track Changes off, with a notice (see DESIGN: the slices that record them are listed there): the properties of sections that are left (a watermark, page numbering; page setup,
    // margins, size, orientation, columns, line numbers, and page borders are recorded by core/sectionrecord.cpp), the numbers' own look and list styles, generated tables and indexes, fields and links, content controls, what is put in a header or footer
    // other than words (a page number, a field), the
    // drawn objects and pictures and their properties, and what is made of the merge.
    static const QStringList untrackedPrefixes = {QStringLiteral("layout."), QStringLiteral("design."), QStringLiteral("list."), QStringLiteral("refs."), QStringLiteral("insert.control."),
                                                QStringLiteral("insert.equation"),
                                                QStringLiteral("insert.cover."), QStringLiteral("equation."), QStringLiteral("chart"), QStringLiteral("shape."),
                                                QStringLiteral("picture."), QStringLiteral("pic."), QStringLiteral("arrange"), QStringLiteral("graphics"), QStringLiteral("pn."),
                                                QStringLiteral("hf."), QStringLiteral("mail."), QStringLiteral("fields."), QStringLiteral("outline."), QStringLiteral("para.")};
    static const QSet<QString> untracked = setOf({"insert.field", "insert.bookmark", "insert.hyperlink", "insert.removeHyperlink", "insert.dateTime",
        "insert.expandShortcut", "insert.textFromFile", "edit.replaceFonts"});
    // (Delete Cells, Shift Up moves the words of the cells below up and empties the last ones: no record of a deleted cell says that, so it is made as it is with Track Changes off, and says so.)
    if (id == QLatin1String("table.deleteCellsUp")) return TrackPolicy::Untracked;
    // (A section's move is recorded as a tracked move; where it can't be, it is made as it is with Track Changes off, and says so.)
    if (id == QLatin1String("view.moveSectionUp") || id == QLatin1String("view.moveSectionDown")) return TrackPolicy::Tracked;
    // (Saving a text box design as a block changes nothing in the document.)
    if (id == QLatin1String("insert.textBox.save")) return TrackPolicy::Neutral;
    if (tracked.contains(id) || startsWithAny(id, trackedPrefixes)) return TrackPolicy::Tracked;
    if (inText.contains(id)) return TrackPolicy::TrackedInText;
    if (neutral.contains(id) || startsWithAny(id, neutralPrefixes)) return TrackPolicy::Neutral;
    if (untracked.contains(id) || startsWithAny(id, untrackedPrefixes)) return TrackPolicy::Untracked;
    // What is not named is Untracked too, and a command that is added later has to be put on one side.
    if (known) *known = false;
    return TrackPolicy::Untracked;
}

bool trackedMarksCanBeResolved(const WriteDoc &doc)
{
    const auto protection = doc.protection();
    if (!protection || !protection->enforced) return true;
    return !(protection->edit == QLatin1String("trackedChanges") || protection->edit == QLatin1String("readOnly") || protection->edit == QLatin1String("comments") || protection->edit == QLatin1String("forms"));
}

UntrackedGesture::UntrackedGesture(WriteDoc *doc) : m_doc(doc && doc->trackChanges() && !untrackedEditActive() ? doc : nullptr)
{
    if (!m_doc) return;
    m_steps = m_doc->nextStepSerial();
    m_marks = revisionCount(m_doc->story());
}

UntrackedGesture::~UntrackedGesture()
{
    // (A gesture that made a mark is a tracked one, and one that made no step changed nothing.)
    if (m_doc && m_doc->nextStepSerial() > m_steps && revisionCount(m_doc->story()) == m_marks) m_doc->noteUntrackedChange();
}

QString untrackedNoticeText() { return QCoreApplication::translate("jp::write::Tracking", "This change was not recorded as a tracked change."); }

QString trackedRowsText() { return QCoreApplication::translate("jp::write::Tracking", "This change was not made: it would take part of a row that has tracked changes. Accept or reject them first."); }

} // namespace jp::write
