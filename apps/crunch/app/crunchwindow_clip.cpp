// Cut, Copy, and Paste: the cells go on the clipboard as text, as an HTML table, and whole (see core/clipdata.h), and come back from it, from this program and from others. A cut and
// paste moves the cells; Paste Special asks what to paste and what to do with it.
#include "app/clipboardpane.h"
#include "app/crunchwindow.h"
#include "app/objects.h"
#include "app/plaintext.h"
#include "app/settings.h"

#include "app/textimportdialog.h"
#include "sheetedit/rtftable.h"
#include "core/printjob.h"
#include "sheet/cellref.h"

#include <QAction>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QPainter>
#include <QRadioButton>
#include <QVBoxLayout>

#include <algorithm>
#include <atomic>
#include <cmath>

namespace jp {

using crunch::ClipData;
using jp::office::sheet::CellRange;

void CrunchWindow::createClipboardActions()
{
    mk("edit.copy", tr("Copy"), "copy", QKeySequence::Copy, [this] { copySelection(); });
    mk("edit.cut", tr("Cut"), "scissors", QKeySequence::Cut, [this] { cutSelection(); });
    // (no key of its own: Ctrl+Plus, Ctrl+Shift+Plus, and the Insert button do this when cells are cut, or copied and nothing was changed since, see insertCommand)
    mk("edit.insertClip", tr("Insert Cut or Copied Cells"), "", QKeySequence(), [this] { insertClipCells(); }, false, false);
    using Options = crunch::EditSession::PasteOptions;
    mk("edit.paste", tr("Paste"), "clipboard-paste", QKeySequence::Paste, [this] {
        // (cells that were copied here or in another JeffCrunch window are pasted as the default says for where they came from, once they are read; text from other programs is only text)
        Options o;
        o.useDefault = true;
        pasteClipboard(o);
    });
    ClipboardHistory::startIfAsked();   // (collecting from the first copy when the person asked to keep collecting with the pane closed)
    mk("edit.clipboardPane", tr("Clipboard"), "clipboard-list", QKeySequence(), [this] {
        showClipboardPane(this, ClipboardPaneHost{[this] { act("edit.paste")->trigger(); }, [this] { m_view->setFocus(Qt::OtherFocusReason); },
            [this] { m_session->undoStack()->beginMacro(QCoreApplication::translate("jp::ClipboardPane", "Paste All")); }, [this] { m_changesNoted = m_loader.changesMade(); endPasteSteps(m_session->undoStack()); }});
    });
    mk("paste.values", tr("Values"), "", QKeySequence(), [this] {
        Options o;
        o.what = Options::What::Values;
        pasteClipboard(o);
    });
    mk("paste.formulas", tr("Formulas"), "", QKeySequence(), [this] {
        Options o;
        o.what = Options::What::Formulas;
        pasteClipboard(o);
    });
    mk("paste.formats", tr("Formatting"), "", QKeySequence(), [this] {
        Options o;
        o.what = Options::What::Formats;
        pasteClipboard(o);
    });
    mk("paste.transpose", tr("Transpose"), "", QKeySequence(), [this] {
        Options o;
        o.transpose = true;
        pasteClipboard(o);
    });
    // the rest of the Paste menu: each of Paste Special's choices, made at once
    auto gallery = [&](const char *id, const QString &text, Options::What what) {
        mk(QString::fromLatin1(id), text, "", QKeySequence(), [this, what] {
            Options o;
            o.what = what;
            pasteClipboard(o);
        });
        m_opsActions << QString::fromLatin1(id);
    };
    gallery("paste.exceptBorders", tr("No Borders"), Options::What::AllExceptBorders);
    gallery("paste.formulaFormats", tr("Formulas and Number Formatting"), Options::What::FormulasAndNumberFormats);
    gallery("paste.valueFormats", tr("Values and Number Formatting"), Options::What::ValuesAndNumberFormats);
    gallery("paste.widths", tr("Keep Source Column Widths"), Options::What::ColumnWidths);
    gallery("paste.notes", tr("Comments and Notes"), Options::What::Comments);
    gallery("paste.validation", tr("Validation"), Options::What::Validation);
    gallery("paste.matchTheme", tr("Match Destination Theme"), Options::What::MatchDestinationTheme);
    mk("paste.formattedText", tr("Formatted Text"), "", QKeySequence(), [this] {
        Options o;
        o.richText = true;
        pasteClipboard(o);
    });
    m_opsActions << QStringLiteral("paste.formattedText");
    mk("edit.copyPicture", tr("Copy as Picture"), "image", QKeySequence(), [this] { copyAsPicture(false); });
    mk("edit.copyBitmap", tr("Copy as Bitmap"), "image", QKeySequence(), [this] { copyAsPicture(true); });
    mk("edit.copyPicturePrinted", tr("Copy as Printed Picture"), "image", QKeySequence(), [this] { copyAsPicture(false, true); });
    m_opsActions << QStringLiteral("edit.copyPicture") << QStringLiteral("edit.copyBitmap") << QStringLiteral("edit.copyPicturePrinted");
    mk("paste.textImport", tr("Paste Text Import…"), "", QKeySequence(), [this] { pasteTextImport(); });
    mk("paste.link", tr("Paste Link"), "", QKeySequence(), [this] { pasteLink(); });
    mk("paste.hyperlink", tr("Paste as Hyperlink"), "", QKeySequence(), [this] { pasteAsHyperlinks(); });
    for (const char *id : {"paste.textImport", "paste.link", "paste.hyperlink"}) m_opsActions << QString::fromLatin1(id);
    mk("paste.setDefault", tr("Set Default Paste…"), "", QKeySequence(), [this] { setDefaultPaste(); });
    m_opsActions << QStringLiteral("paste.setDefault");
    mk("paste.special", tr("Paste Special…"), "", QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_V), [this] { pasteSpecial(); });
    for (const char *id : {"edit.cut", "edit.paste", "paste.values", "paste.formulas", "paste.formats", "paste.transpose", "paste.special"}) m_opsActions << QString::fromLatin1(id);
    connect(m_view, &grid::GridView::copyBorderCleared, this, [this] { forgetClip(); });
    connect(m_view, &grid::GridView::selectionChanged, this, [this] { updateInsertClipAction(); });
    connect(QApplication::clipboard(), &QClipboard::dataChanged, this, [this] { onClipboardChanged(); });
    createPasteOffer();
    updateEditActions();
}

// Copy as Picture and Copy as Bitmap: the selected cells as the grid draws them (the screen's gridlines, no selection tint), cut from the page the print job lays them on, as an image on the
// clipboard (the picture at twice the screen's resolution, the bitmap at the screen's). A block that does not go on one page is told, and nothing is copied.
void CrunchWindow::copyAsPicture(bool bitmap, bool printed)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !m_session || m_sheet < 0 || m_chartSheetShown) return;
    const CellRange r = selectedRange();
    crunch::PrintJobOptions o;
    o.what = crunch::PrintWhat::Selection;
    o.selection = r;
    o.ignorePrintArea = true;
    o.setMargins = true;
    o.margins = jp::office::sheet::PageMargins();
    o.margins.left = o.margins.right = o.margins.top = o.margins.bottom = o.margins.header = o.margins.footer = 0;
    o.scaling = crunch::PrintScaling::NoScaling;
    QString why;
    const std::unique_ptr<crunch::PrintJob> job = makePrintJob(o, &why);
    if (!job) {
        notice(tr("Copy as Picture"), why.isEmpty() ? tr("There is nothing to make a picture of.") : why);
        return;
    }
    QRectF box;
    if (job->pageCount() != 1 || !job->rangeRect(0, r.row1, r.col1, r.row2, r.col2, &box) || box.isEmpty()) {
        notice(tr("Copy as Picture"), tr("These cells do not fit in one picture. Select fewer cells, and try again."));
        return;
    }
    if (!printed) job->setScreenMarks(act(QStringLiteral("view.gridlines"))->isChecked(), false);
    const double scale = (bitmap ? 96.0 : 192.0) / 72.0;
    const QSizeF paper = job->pageSize(0);
    const QSize pixels(int(std::ceil(paper.width() * scale)), int(std::ceil(paper.height() * scale)));
    if (pixels.isEmpty() || qint64(pixels.width()) * pixels.height() > crunch::kMaxPreviewPixels) {
        notice(tr("Copy as Picture"), tr("These cells do not fit in one picture. Select fewer cells, and try again."));
        return;
    }
    QImage page(pixels, QImage::Format_ARGB32);
    page.fill(Qt::white);
    {
        QPainter p(&page);
        p.setRenderHint(QPainter::TextAntialiasing);
        p.scale(scale, scale);
        job->paint(&p, 0);
    }
    const QRect cut = QRectF(box.x() * scale, box.y() * scale, box.width() * scale, box.height() * scale).toAlignedRect().intersected(page.rect());
    QApplication::clipboard()->setImage(page.copy(cut));
}

// The clipboard was changed by someone: if it is not the copy made here that it holds, the border of the cells goes.
void CrunchWindow::onClipboardChanged()
{
    if (m_settingClipboard || !m_clip.valid()) return;
    const QMimeData *md = QApplication::clipboard()->mimeData();
    ClipData held;
    if (md && md->hasFormat(QLatin1String(crunch::kClipMime)) && ClipData::fromBytes(md->data(QLatin1String(crunch::kClipMime)), &held) && held.token == m_clip.token && held.serial == m_clip.serial) return;
    forgetClip();
    m_view->clearCopyBorder();
}

void CrunchWindow::forgetClip()
{
    if (m_clip.valid()) {
        // (what is on the clipboard of the copy made here goes with its border)
        const QMimeData *md = QApplication::clipboard()->mimeData();
        ClipData held;
        if (md && md->hasFormat(QLatin1String(crunch::kClipMime)) && ClipData::fromBytes(md->data(QLatin1String(crunch::kClipMime)), &held) && held.token == m_clip.token && held.serial == m_clip.serial) {
            m_settingClipboard = true;
            QApplication::clipboard()->clear();
            m_settingClipboard = false;
        }
    }
    m_clip = ClipData();
    updateInsertClipAction();
}

// An edit made while cells are cut (typing, anything that moves or sizes cells, an Undo) ends the cut, as in the programs people know: its border goes, and the cells are no longer ready to
// be pasted. (The paste of the cut is an edit too, and it ends the cut it moves.)
void CrunchWindow::cancelCut()
{
    if (m_pendingClip.valid() && m_pendingClip.cut) {
        m_copy.reset();
        m_copyTimer.stop();
        m_pendingClip = ClipData();
        m_pendingHtml.clear();
        m_view->clearCopyBorder();
        if (!m_calculating && !m_loading) setStatus(tr("Ready"));
    }
    if (m_clip.valid() && m_clip.cut) {
        forgetClip();
        m_view->clearCopyBorder();
    }
    updateInsertClipAction();
}

void CrunchWindow::copySelection() { copyOrCut(false); }
void CrunchWindow::cutSelection() { copyOrCut(true); }

// An HTML table of the cells, with the look of each (alignment, bold, italic, colors) for the programs that read it.
QString CrunchWindow::htmlOfClip(const ClipData &clip) const
{
    if (!clip.valid()) return QString();
    const grid::GridSheet &gs = m_view->sheet();
    const grid::GridLayout &L = gs.layout();
    QString html = QStringLiteral("<html><body><table>");
    for (quint32 r = 0; r < clip.rows; ++r) {
        const quint32 row = clip.sourceRow(r);
        if (L.rows.size(row) == 0) continue;
        html += QStringLiteral("<tr>");
        for (quint32 c = 0; c < clip.cols; ++c) {
            const quint32 col = clip.source.col1 + c;
            if (L.cols.size(col) == 0) continue;
            const std::optional<grid::Cell> cell = gs.cellAt(row, col);
            QString text, style;
            if (cell) {
                text = gs.textOf(row, col, *cell).toHtmlEscaped();
                text.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
                const grid::CellLook &look = gs.looks().look(cell->style);
                if (gs.valueOf(row, col, *cell).isNumber()) style += QStringLiteral("text-align:right;");
                if (look.bold) style += QStringLiteral("font-weight:bold;");
                if (look.italic) style += QStringLiteral("font-style:italic;");
                if (look.pattern == jp::office::sheet::PatternKind::Solid) style += QStringLiteral("background:%1;").arg(QColor::fromRgba(look.fg).name());
                if (look.textColor != 0xFF000000) style += QStringLiteral("color:%1;").arg(QColor::fromRgba(look.textColor).name());
                // (what the sheet's usual cell does not have: its font, the lines on the text, how the text sits, and the borders)
                const grid::CellLook &usual = gs.looks().look(0);
                if (look.family != usual.family && !look.family.isEmpty()) style += QStringLiteral("font-family:'%1';").arg(QString(look.family).remove(QLatin1Char('\'')).toHtmlEscaped());
                if (look.pointSize != usual.pointSize) style += QStringLiteral("font-size:%1pt;").arg(look.pointSize);
                const bool under = look.underline != jp::office::sheet::Underline::None;
                if (under || look.strike) style += QStringLiteral("text-decoration:%1;").arg(under && look.strike ? QStringLiteral("underline line-through") : under ? QStringLiteral("underline") : QStringLiteral("line-through"));
                using HA = jp::office::sheet::HAlign;
                if (look.horizontal == HA::Left || look.horizontal == HA::Center || look.horizontal == HA::Right)
                    style += QStringLiteral("text-align:%1;").arg(look.horizontal == HA::Left ? QStringLiteral("left") : look.horizontal == HA::Center ? QStringLiteral("center") : QStringLiteral("right"));
                if (look.vertical == jp::office::sheet::VAlign::Top) style += QStringLiteral("vertical-align:top;");
                else if (look.vertical == jp::office::sheet::VAlign::Center) style += QStringLiteral("vertical-align:middle;");
                const std::pair<const char *, const grid::LineLook *> sides[] = {{"left", &look.left}, {"right", &look.right}, {"top", &look.top}, {"bottom", &look.bottom}};
                for (const auto &side : sides) {
                    using BS = jp::office::sheet::BorderStyle;
                    const BS bs = side.second->style;
                    if (bs == BS::None) continue;
                    const int width = bs == BS::Thick ? 3 : (bs == BS::Medium || bs == BS::MediumDashed || bs == BS::MediumDashDot || bs == BS::MediumDashDotDot || bs == BS::Double) ? 2 : 1;
                    const QString kind = bs == BS::Double ? QStringLiteral("double") : (bs == BS::Dashed || bs == BS::MediumDashed) ? QStringLiteral("dashed") : (bs == BS::Dotted || bs == BS::Hair) ? QStringLiteral("dotted") : QStringLiteral("solid");
                    style += QStringLiteral("border-%1:%2px %3 %4;").arg(QLatin1String(side.first)).arg(bs == BS::Double ? 3 : width).arg(kind, QColor::fromRgba(side.second->color).name());
                }
            }
            html += QStringLiteral("<td") + (style.isEmpty() ? QString() : QStringLiteral(" style=\"%1\"").arg(style)) + QLatin1Char('>') + text + QStringLiteral("</td>");
        }
        html += QStringLiteral("</tr>");
    }
    return html + QStringLiteral("</table></body></html>");
}

void CrunchWindow::copyOrCut(bool cut)
{
    // in a line of text (the cell's, the formula bar's, the name box) the keys are the line's
    if (auto *line = qobject_cast<QLineEdit *>(QApplication::focusWidget())) {
        if (cut) line->cut();
        else line->copy();
        return;
    }
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active) return;
    if (pickedObject() >= 0) {   // (an object over the cells is picked: it is what is copied, if it can be)
        copyObject(cut);
        return;
    }
    m_copy = m_view->copyWalk();
    m_pendingClip = ClipData();
    if (m_copy && m_copy->tooMany()) {
        m_copy.reset();
        notice(tr("Copy"), tr("That is more than a million cells, which JeffCrunch doesn't copy as text. Select fewer cells."), false);
        return;
    }
    // the cells whole (when there are not too many), and the border that shows what is copied
    static std::atomic<qint64> serial{0};
    const grid::GridRange sel = m_view->selection().range;
    if (m_session && cut && !editingAllowed()) {
        m_copy.reset();
        return;
    }
    if (!m_copy) {
        // (cells with nothing to show: a copy that clears what it is pasted over)
        m_copy = std::make_unique<grid::TextWalk>(&m_view->sheet(), grid::GridRange{0, 0, -1, -1});
    }
    if (m_session) {
        m_pendingClip = m_session->copyCells(m_sheet, selectedRange(), cut);
        m_clipEdited = false;
        m_pendingClip.serial = ++serial;
        if (m_pendingClip.valid()) m_pendingHtml = htmlOfClip(m_pendingClip);
    }
    m_pendingBorder = sel;
    m_view->setCopyBorder(sel);
    // (a large selection is turned to text a few milliseconds at a time, and put on the clipboard when it is all text)
    setStatus(cut ? tr("Cutting…") : tr("Copying…"));
    m_copyTimer.start(0);
}

void CrunchWindow::copyStep()
{
    if (!m_copy) return;
    QElapsedTimer t;
    t.start();
    bool done = false;
    while (!done && t.elapsed() < 4) done = m_copy->step(20000);
    if (!done) {
        m_copyTimer.start(0);
        return;
    }
    if (m_copy->tooLarge()) {
        m_copy.reset();
        m_view->clearCopyBorder();
        notice(tr("Copy"), tr("That is more text than JeffCrunch copies at once. Select fewer cells."), false);
        if (!m_calculating && !m_loading) setStatus(tr("Ready"));
        return;
    }
    publishClipboard(m_copy->text());
    m_copy.reset();
    if (!m_calculating && !m_loading) setStatus(tr("Ready"));
    // (said once, as the copy is made: a range with more cells than a page's worksheet holds goes onto a page as its text, with no look)
    if (m_pendingBorder.rows() * m_pendingBorder.cols() > office::sheet::kMostRangeCells)
        setStatus(tr("This range has more cells than a worksheet on a page holds, so it goes onto a page as text only, with no look, and no more than %1 rows and %2 columns.").arg(objects::kMostRows).arg(objects::kMostColumns));
}

void CrunchWindow::publishClipboard(const QString &text)
{
    auto *md = new QMimeData;
    md->setText(text);
    if (m_pendingClip.valid()) {
        md->setHtml(m_pendingHtml);
        md->setData(QLatin1String(crunch::kClipMime), m_pendingClip.toBytes());
    }
    // (What was copied can also be put in another program as an object: made only when that is asked for.)
    {
        const auto shown = std::make_shared<QString>(text.left(1 << 20));
        // (with the look of its cells: the book is made now, from the cells copied, as the sheet is when it is copied; one too large for a page's worksheet is the text of its cells)
        const auto book = std::make_shared<office::sheet::RangeBook>(m_pendingClip.valid() && m_session ? m_session->rangeBookOf(m_pendingClip) : office::sheet::RangeBook());
        md = static_cast<QMimeData *>(objects::withObject(md, [shown, book]() -> std::optional<office::ole::EmbeddedObject> {
            if (!book->cells.empty()) {
                if (auto object = objects::rangeObjectFromBook(*book)) return object;
            }
            return objects::rangeObject(objects::gridFromText(*shown));
        }));
    }
    m_settingClipboard = true;
    QApplication::clipboard()->setMimeData(md);
    m_settingClipboard = false;
    m_clip = m_pendingClip;
    updateInsertClipAction();
    if (!m_clip.valid()) m_view->clearCopyBorder();
    m_pendingClip = ClipData();
    m_pendingHtml.clear();
}

void CrunchWindow::pasteSpecial()
{
    using Options = crunch::EditSession::PasteOptions;
    Options o;
    if (m_pasteOptionsAsker) {
        if (!m_pasteOptionsAsker(&o)) return;
    } else {
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Paste Special"));
        auto *layout = new QVBoxLayout(&dialog);
        auto *what = new jp::Section(tr("Paste"));
        auto *whatLayout = new QVBoxLayout(what);
        auto *whatGroup = new QButtonGroup(&dialog);
        const QStringList whatNames = {tr("All"), tr("Formulas"), tr("Values"), tr("Formats"), tr("All Except Borders"), tr("Formulas and Number Formats"), tr("Values and Number Formats"), tr("Column Widths"), tr("Comments and Notes"), tr("Validation"), tr("Match Destination Theme"), tr("Formatted Text")};
        for (int i = 0; i < whatNames.size(); ++i) {
            auto *b = new QRadioButton(whatNames[i]);
            b->setChecked(i == 0);
            whatGroup->addButton(b, i);
            whatLayout->addWidget(b);
        }
        layout->addWidget(what);
        auto *op = new jp::Section(tr("Operation"));
        auto *opLayout = new QVBoxLayout(op);
        auto *opGroup = new QButtonGroup(&dialog);
        const QStringList opNames = {tr("None"), tr("Add"), tr("Subtract"), tr("Multiply"), tr("Divide")};
        for (int i = 0; i < opNames.size(); ++i) {
            auto *b = new QRadioButton(opNames[i]);
            b->setChecked(i == 0);
            opGroup->addButton(b, i);
            opLayout->addWidget(b);
        }
        layout->addWidget(op);
        auto *blanks = new QCheckBox(tr("Skip blanks"));
        auto *transpose = new QCheckBox(tr("Transpose"));
        layout->addWidget(blanks);
        layout->addWidget(transpose);
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return;
        // (the last choice is the table another program put on the clipboard as Rich Text Format: a paste of everything, from it)
        o.richText = whatGroup->checkedId() >= whatNames.size() - 1;
        o.what = Options::What(o.richText ? 0 : whatGroup->checkedId());
        o.operation = Options::Operation(opGroup->checkedId());
        o.skipBlanks = blanks->isChecked();
        o.transpose = transpose->isChecked();
    }
    pasteClipboard(o);
}

// Paste Text Import: the text on the clipboard is split as the person chooses in the Text Import dialog (the separators, the quote, the first row, how each column is read), then entered as if typed.
bool CrunchWindow::setDefaultPaste()
{
    using What = crunch::EditSession::PasteOptions::What;
    int what = std::clamp(Settings::get().value(QStringLiteral("crunch/defaultPaste"), 0).toInt(), 0, int(What::MatchDestinationTheme));
    const struct {
        What what;
        QString text;
    } kinds[] = {{What::All, tr("All")}, {What::Formulas, tr("Formulas")}, {What::Values, tr("Values")}, {What::Formats, tr("Formatting")}, {What::AllExceptBorders, tr("No Borders")},
                 {What::FormulasAndNumberFormats, tr("Formulas and Number Formatting")}, {What::ValuesAndNumberFormats, tr("Values and Number Formatting")}, {What::Comments, tr("Comments and Notes")}, {What::Validation, tr("Validation")}, {What::MatchDestinationTheme, tr("Match Destination Theme")}};
    if (m_defaultPasteAsker) {
        if (!m_defaultPasteAsker(&what)) return false;
    } else {
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Set Default Paste"));
        auto *layout = new QVBoxLayout(&dialog);
        layout->addWidget(plainLabel(new QLabel(tr("When you click Paste or press Ctrl+V with cells copied, put in"))));
        auto *box = new QComboBox;
        box->setAccessibleName(tr("Default paste"));
        for (const auto &k : kinds) box->addItem(k.text, int(k.what));
        box->setCurrentIndex(std::max(0, box->findData(what)));
        layout->addWidget(box);
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return false;
        what = box->currentData().toInt();
    }
    Settings::get().setValue(QStringLiteral("crunch/defaultPaste"), std::clamp(what, 0, int(What::MatchDestinationTheme)));
    return true;
}

void CrunchWindow::pasteTextImport()
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !m_session || !editingAllowed()) return;
    const QMimeData *md = QApplication::clipboard()->mimeData();
    if (!md || !md->hasText() || md->text().isEmpty()) {
        notice(tr("Paste Text Import"), tr("The clipboard has no text to split. Copy some text, and try again."));
        return;
    }
    importPastedText(md->text(), true);
}

// The text asked about in the import window (the one that opens a .csv): its dialect guessed from the text (the tabs of text copied from a sheet, else the commas, semicolons, or bars, or the
// columns of fixed width it has, else a comma), the choices put to the person, and the fields entered as if typed, one step of Undo. False when the person cancelled or nothing was entered.
bool CrunchWindow::importPastedText(const QString &text, bool any)
{
    if (text.size() > crunch::kMostPastedChars) {
        notice(tr("Paste Text Import"), tr("That text is too long to split. Copy less of it, and try again."));
        return true;
    }
    TextImportRequest req;
    req.locale = QLocale();
    req.guessKinds = true;   // (the person sees the preview before the text goes in)
    req.marks = false;   // (the text is entered as if typed, in the person's own marks: the boxes would promise what the paste does not do)
    const QByteArray utf8 = text.toUtf8();   // (once)
    req.head = utf8.left(jp::office::sheet::kCsvPreviewBytes);
    req.size = utf8.size();
    req.choices.encodingSet = true;
    if (!crunch::guessDelimitedText(text, &req.choices, !any)) {
        if (!any) return false;
        req.choices.separators = text.contains(QLatin1Char('\t')) ? QStringLiteral("\t") : QStringLiteral(",");
    }
    if (m_anchorHooks.textImportAsker) {
        if (!m_anchorHooks.textImportAsker(&req)) return true;
    } else {
        TextImportDialog dialog(req, this);
        if (dialog.exec() != QDialog::Accepted) return true;
        req.choices = dialog.choices();
    }
    const QVector<QStringList> table = crunch::splitDelimitedText(text, req.choices);
    if (table.isEmpty()) return true;
    const qint64 before = m_loader.changesMade();
    const crunch::EditSession::Outcome o = m_session->pasteText(m_sheet, selectedRange(), table, crunch::EditSession::PasteOptions());
    if (!o.ok) {
        if (!o.confirm) notice(tr("Paste Text Import"), o.problem);
        return true;
    }
    if (m_loader.changesMade() != before) m_calculating = true;
    if (o.range.valid) {
        widenForCells(m_sheet, o.range);
        m_view->selectRange(o.range.row1, o.range.col1, o.range.row2, o.range.col2);
    }
    return true;
}

// Text dropped from another program: as a paste is (cells of tab-separated text go straight in; clearly delimited text asks in the import window), at the selected cell.
void CrunchWindow::dropText(const QString &text)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !m_session || !editingAllowed() || text.isEmpty()) return;
    if (importPastedText(text, false)) return;
    const QVector<QStringList> table = crunch::parseTabSeparated(text);
    if (table.isEmpty()) return;
    const qint64 before = m_loader.changesMade();
    const crunch::EditSession::Outcome o = m_session->pasteText(m_sheet, selectedRange(), table, crunch::EditSession::PasteOptions());
    if (!o.ok) {
        if (!o.confirm) notice(tr("Paste"), o.problem);
        return;
    }
    if (m_loader.changesMade() != before) m_calculating = true;
    if (o.range.valid) {
        widenForCells(m_sheet, o.range);
        m_view->selectRange(o.range.row1, o.range.col1, o.range.row2, o.range.col2);
    }
}

// The block of cells this workbook has on the clipboard (a copy made here): false, with the person told, if it is not.
bool CrunchWindow::ownClipboardBlock(ClipData *clip, const QString &title)
{
    const QMimeData *md = QApplication::clipboard()->mimeData();
    if (md && md->hasFormat(QLatin1String(crunch::kClipMime)) && ClipData::fromBytes(md->data(QLatin1String(crunch::kClipMime)), clip) && clip->valid() && m_session && clip->token == m_session->token()
        && clip->sheet >= 0 && clip->sheet < m_loaded->book->info().sheets.size())
        return true;
    notice(title, tr("Copy some cells of this workbook first, and try again."));
    return false;
}

// Paste Link: each cell pasted is a formula that points at the cell it was copied from, so it follows it.
void CrunchWindow::pasteLink()
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !m_session || !editingAllowed()) return;
    ClipData clip;
    if (!ownClipboardBlock(&clip, tr("Paste Link"))) return;
    const QString name = m_loaded->book->info().sheets[clip.sheet].name;
    QVector<QStringList> table;
    for (quint32 r = 0; r < clip.rows; ++r) {
        QStringList row;
        for (quint32 c = 0; c < clip.cols; ++c) row << QLatin1Char('=') + jp::office::sheet::chartRef(name, CellRange{clip.sourceRow(r), clip.source.col1 + c, clip.sourceRow(r), clip.source.col1 + c, true});
        table << row;
    }
    const qint64 before = m_loader.changesMade();
    const crunch::EditSession::Outcome o = m_session->pasteText(m_sheet, selectedRange(), table, crunch::EditSession::PasteOptions());
    if (!o.ok) {
        if (!o.confirm) notice(tr("Paste Link"), o.problem);
        return;
    }
    if (m_loader.changesMade() != before) m_calculating = true;
    if (o.range.valid) m_view->selectRange(o.range.row1, o.range.col1, o.range.row2, o.range.col2);
}

// Paste as Hyperlink: each cell pasted shows what the copied cell showed and is a link to it.
void CrunchWindow::pasteAsHyperlinks()
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !m_session || !editingAllowed()) return;
    ClipData clip;
    if (!ownClipboardBlock(&clip, tr("Paste as Hyperlink"))) return;
    if (qint64(clip.rows) * clip.cols > 2000) {
        notice(tr("Paste as Hyperlink"), tr("That is more than 2,000 cells. Copy fewer cells, and try again."));
        return;
    }
    QString why;
    if (!m_session->canEditNotes(m_sheet, &why)) {
        notice(tr("Paste as Hyperlink"), why);
        return;
    }
    const QString name = m_loaded->book->info().sheets[clip.sheet].name;
    QVector<QStringList> table;
    for (quint32 r = 0; r < clip.rows; ++r) {
        QStringList row;
        for (quint32 c = 0; c < clip.cols; ++c) row << QLatin1Char('\'') + m_session->displayText(clip.sheet, clip.sourceRow(r), clip.source.col1 + c);
        table << row;
    }
    for (QStringList &row : table)
        for (QString &f : row)
            if (f == QLatin1String("'")) f.clear();
    QUndoStack *u = undoStack();
    u->beginMacro(tr("Paste as Hyperlink"));
    const CellRange target = selectedRange();
    crunch::EditSession::Outcome o = m_session->pasteText(m_sheet, target, table, crunch::EditSession::PasteOptions());
    const CellRange pasted = o.range;
    if (o.ok && pasted.valid) {
        for (quint32 r = 0; r < clip.rows && o.ok; ++r)
            for (quint32 c = 0; c < clip.cols && o.ok; ++c) {
                jp::office::sheet::LinkSpec link;
                const quint32 row = pasted.row1 + r, col = pasted.col1 + c;
                link.range = CellRange{row, col, row, col, true};
                const QString at = jp::office::sheet::chartRef(name, CellRange{clip.sourceRow(r), clip.source.col1 + c, clip.sourceRow(r), clip.source.col1 + c, true});
                link.location = QString(at).remove(QLatin1Char('$'));
                o = m_session->setLink(m_sheet, link.range, link, tr("Paste as Hyperlink"));
            }
        if (o.ok) m_session->applyStyleNamed(m_sheet, pasted, QStringLiteral("Hyperlink"), tr("Paste as Hyperlink"));
    }
    u->endMacro();
    if (!o.ok) {
        if (!o.confirm) notice(tr("Paste as Hyperlink"), o.problem);
        return;
    }
    m_calculating = true;
    if (pasted.valid) m_view->selectRange(pasted.row1, pasted.col1, pasted.row2, pasted.col2);
}

// Paste: what the clipboard holds goes in at the selected cell. The cells this program copied or cut go in whole (a cut moves them), and text or an HTML table from another program is entered
// cell by cell as if typed.
void CrunchWindow::pasteClipboard(const crunch::EditSession::PasteOptions &given)
{
    crunch::EditSession::PasteOptions options = given;
    if (auto *line = qobject_cast<QLineEdit *>(QApplication::focusWidget())) {
        line->paste();
        return;
    }
    if (pasteEmbed()) return;    // (an object was copied: it is put back as an object of its own)
    if (pasteObject()) return;   // (a chart was copied: it is what is pasted)
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return;
    const QMimeData *md = QApplication::clipboard()->mimeData();
    if (!md) return;
    if (!m_repasting) endPasteOffer();
    const CellRange target = selectedRange();
    const qint64 before = m_loader.changesMade();
    ClipData clip;
    using Options = crunch::EditSession::PasteOptions;
    const bool rich = md->hasFormat(QLatin1String(crunch::kClipMime)) && ClipData::fromBytes(md->data(QLatin1String(crunch::kClipMime)), &clip) && clip.valid();
    if (options.useDefault) options = defaultPasteOptions(rich ? &clip : nullptr);
    QVector<QStringList> table;
    jp::office::sheet::CsvImport guessed;
    // A table another program puts on the clipboard as Rich Text Format is read as one (its cells, merges, and look). Where HTML is offered too, the HTML is what is read, as it was before Rich Text
    // Format was; Paste Special > Formatted Text reads the Rich Text Format whatever else is offered.
    crunch::RichTable richTable;
    bool richRead = false;
    bool rtfTooBig = false;
    if (!rich && (!md->hasHtml() || options.richText)) {
        const QByteArray bytes = crunch::rtfOfClipboard(md);   // (read once)
        rtfTooBig = bytes.isEmpty() && crunch::rtfTooLarge(md);
        richRead = !bytes.isEmpty() && crunch::parseRtfTable(bytes, &richTable);
        if (richRead && (richTable.fromTable || options.richText)) table = richTable.rows;
    }
    const bool richTableHere = richRead && !table.isEmpty();
    bool fromRich = richTableHere;
    // What is told when the Rich Text Format is not what got pasted as cells (the reader's limits, or its refusal, left the table out): never a paste of nothing that says nothing.
    auto rtfNotPasted = [&](bool textPasted) {
        QString told;
        if (rtfTooBig) {
            told = tr("The formatted copy is larger than JeffCrunch can paste, so it was not pasted.") + QLatin1Char(' ')
                   + (textPasted ? tr("Its plain text was pasted instead.") : tr("Nothing was pasted."));
        }
        if (richTable.refused) {
            told = tr("The copied table is larger than JeffCrunch can paste as cells, or is in a form it cannot read, so it was not pasted as a table.") + QLatin1Char(' ')
                   + (textPasted ? tr("Its text was pasted as rows instead.") : tr("Nothing was pasted."));
        }
        if (!richTable.limitNotes.isEmpty() && !richTable.refused) told = richTable.limitNotes.join(QLatin1Char(' '));
        return told;
    };
    if (!rich && !richTableHere) {
        const QString text = md->hasText() ? md->text() : QString();   // (read once)
        // Text that is clearly commas, semicolons, bars, or columns of fixed width asks in the import window; a plain Paste only (Paste Special keeps its choice), and a tab in the
        // text keeps it going straight into cells.
        const bool plain = options.what == Options::What::All && options.operation == Options::Operation::None && !options.skipBlanks && !options.transpose;
        if (plain && !text.isEmpty() && text.size() <= crunch::kMostPastedChars && crunch::guessDelimitedText(text, &guessed, true)) {
            const QString cut = rtfNotPasted(true);
            if (!cut.isEmpty()) notice(tr("Paste"), cut);
            importPastedText(text, false);
            return;
        }
        if (!text.isEmpty()) table = crunch::parseTabSeparated(text);
        if (table.isEmpty() && md->hasHtml()) table = crunch::parseHtmlTable(md->html());
        if (table.isEmpty() && richRead) {
            table = richTable.rows;   // (paragraphs of Rich Text Format and no other words: a row each)
            fromRich = true;
        }
        if (table.isEmpty()) {
            const QString cut = rtfNotPasted(false);
            if (!cut.isEmpty()) notice(tr("Paste"), cut);
            return;
        }
    }
    auto run = [&](const Options &opt) {
        crunch::EditSession::Outcome result;
        if (!rich) return m_session->pasteText(m_sheet, target, table, opt, fromRich ? &richTable : nullptr);
        const bool plain = opt.what == Options::What::All && opt.operation == Options::Operation::None && !opt.skipBlanks && !opt.transpose;
        const bool mine = clip.token == m_session->token() && m_clip.valid() && clip.serial == m_clip.serial;
        if (clip.cut && mine && plain) {
            // a cut and paste moves the cells
            result = doStructural([&] { return m_session->moveCells(clip.sheet, clip.source, m_sheet, target.row1, target.col1); });
            if (result.ok) {
                result.range = clip.source;
                result.range.row2 = target.row1 + (clip.source.row2 - clip.source.row1);
                result.range.col2 = target.col1 + (clip.source.col2 - clip.source.col1);
                result.range.row1 = target.row1;
                result.range.col1 = target.col1;
                m_settingClipboard = true;
                QApplication::clipboard()->clear();
                m_settingClipboard = false;
                m_clip = ClipData();
                updateInsertClipAction();
                m_view->clearCopyBorder();
            }
            return result;
        }
        return m_session->paste(m_sheet, target, clip, opt);
    };
    crunch::EditSession::Outcome o = run(options);
    if (!o.ok) {
        if (!o.confirm) notice(tr("Paste"), o.problem);
        return;
    }
    if (!rich && !fromRich) {
        const QString cut = rtfNotPasted(true);
        if (!cut.isEmpty()) o.problem = o.problem.isEmpty() ? cut : o.problem + QLatin1Char(' ') + cut;
    }
    if (!o.problem.isEmpty()) notice(tr("Paste"), o.problem);   // (done, but the threads past the limit are not pasted)
    if (m_loader.changesMade() != before) m_calculating = true;
    if (o.range.valid) {
        widenForCells(m_sheet, o.range);
        m_view->selectRange(o.range.row1, o.range.col1, o.range.row2, o.range.col2);
        if (rich && !clip.cut) notePaste(o.range, options);   // (cells copied: the button offers the other forms of the paste)
    }
}

// The command that puts the cut or copied cells between others: on when this window holds cells to put (it says which, in its name).
void CrunchWindow::updateInsertClipAction()
{
    QAction *a = act(QStringLiteral("edit.insertClip"));
    if (!a) return;
    const bool open = m_session && !m_saving && !isReadOnly() && !m_argsDialog && m_loaded && m_loaded->problem.isEmpty() && !m_chartSheetShown;
    a->setText(!m_clip.valid() ? tr("Insert Cut or Copied Cells") : m_clip.cut ? tr("Insert Cut Cells") : tr("Insert Copied Cells"));
    // (whole rows or columns selected have their own Insert: the cells are put in only where one cell, or a block of cells, is selected)
    a->setEnabled(open && m_clip.valid() && m_view->selection().whole == grid::Selection::Whole::None);
}

// Whether Insert (its keys and its button) puts the cut or copied cells in, as against blank cells: when cells are cut and the cut is still waiting on the sheet they came from, or when cells
// were copied and nothing has been changed since (an edit, an Undo, or a Redo). Anything else is the Insert people had before; the command in the menu works whenever cells are cut or copied.
bool CrunchWindow::clipGoesInByKey() const
{
    const QAction *a = act(QStringLiteral("edit.insertClip"));
    if (!a || !a->isEnabled() || !m_clip.valid()) return false;
    return m_clip.cut ? m_clip.sheet == m_sheet : !m_clipEdited;
}

// What a plain Paste of cells copied here does: as the default says.
crunch::EditSession::PasteOptions CrunchWindow::defaultPasteOptions(const crunch::ClipData *clip) const
{
    using Options = crunch::EditSession::PasteOptions;
    Options o;
    if (!clip) return o;   // (text from another program is only text)
    const QVector<PasteDefaultRow> rows = pasteDefaultRows();
    const PasteDefaultRow *row = PasteDefaultsSection::rowFor(rows, clip->token == m_session->token() ? PasteFrom::SameDocument : PasteFrom::OtherDocument);
    o.what = Options::What(std::clamp(row ? PasteDefaultsSection::value(*row) : 0, 0, int(Options::What::MatchDestinationTheme)));
    return o;
}

// Insert Cut Cells and Insert Copied Cells: the cells that were cut or copied here go in at the selected cell, and the cells that were there move down, or right (asked in the small box
// Insert has). A cut moves its cells as a Shift drag does (all or nothing); a copy makes room and pastes, as one step.
void CrunchWindow::insertClipCells()
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed() || !m_session || m_sheet < 0) return;
    if (!m_clip.valid()) {
        notice(tr("Insert"), tr("Cut or copy some cells first."));
        return;
    }
    const ClipData clip = m_clip;
    if (clip.cut && clip.sheet != m_sheet) {
        notice(tr("Insert"), tr("Cut cells can be put between others only on the sheet they came from. To move them to another sheet, use Paste."));
        return;
    }
    ShiftRequest request;
    request.inserting = true;
    request.cellsOnly = true;
    request.way = ShiftRequest::Way::Down;
    if (!askShift(&request)) return;
    const bool down = request.way != ShiftRequest::Way::Right;
    const CellRange at = selectedRange();
    const qint64 before = m_loader.changesMade();
    const crunch::EditSession::Outcome o = doStructural([&] {
        return clip.cut ? m_session->moveCellsInserting(m_sheet, clip.source, at.row1, at.col1, down) : m_session->insertCellsPasting(m_sheet, at.row1, at.col1, clip, down, defaultPasteOptions(&clip));
    });
    if (!o.ok) {
        if (!o.confirm) notice(tr("Insert"), o.problem);
        return;
    }
    if (!o.problem.isEmpty()) notice(tr("Insert"), o.problem);
    if (m_loader.changesMade() != before) m_calculating = true;
    CellRange placed;
    if (clip.cut) {
        // (the cut is used up, as a Paste of it uses it up)
        placed.valid = true;
        placed.row1 = at.row1;
        placed.col1 = at.col1;
        placed.row2 = at.row1 + (clip.source.row2 - clip.source.row1);
        placed.col2 = at.col1 + (clip.source.col2 - clip.source.col1);
        m_settingClipboard = true;
        QApplication::clipboard()->clear();
        m_settingClipboard = false;
        m_clip = ClipData();
        updateInsertClipAction();
        m_view->clearCopyBorder();
    } else {
        placed = o.range;
    }
    if (placed.valid) {
        widenForCells(m_sheet, placed);
        m_view->selectRange(placed.row1, placed.col1, placed.row2, placed.col2);
    }
}

// Numbers just put in columns that have the width they began with widen them to show the numbers (in the step of the entry).
void CrunchWindow::widenForCells(int sheet, const CellRange &cells)
{
    if (sheet != m_sheet || !m_session || !cells.valid) return;
    const int mdw = std::max(1, m_view->sheet().looks().maxDigitWidth());
    const quint32 lastCol = std::min<quint32>(cells.col2, cells.col1 + 255);
    for (quint32 col = cells.col1; col <= lastCol; ++col) {
        double need = 0;
        qint64 seen = 0;
        m_view->sheet().data().sheet->cells.forEachInRange(cells.row1, col, cells.row2, col, [&](quint32 cellRow, quint32 cellCol, const jp::office::sheet::Cell &c) {
            if (++seen > 20000) return false;
            if (c.hasFormula() || !m_view->sheet().valueOf(cellRow, cellCol, c).isNumber()) return true;
            need = std::max(need, m_view->sheet().fitWidthOfCell(cellRow, cellCol));
            return true;
        });
        if (need > 0 && need * mdw > m_view->sheet().columnWidth(col) + 0.5) m_session->widenColumnWithEntry(sheet, col, need);
    }
}

} // namespace jp
