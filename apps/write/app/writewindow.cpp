#include "app/uistyle.h"
#include "app/filetasks.h"
#include "app/clipboardpane.h"
#include "app/commandsearch.h"
#include "app/shapetextedit.h"
#include "app/keymap.h"
#include "app/ribboncustom.h"
#include "app/writewindow.h"
#include "core/frameops.h"
#include "core/langwatch.h"
#include "core/pagesetup.h"
#include "core/sectionrecord.h"
#include "core/trackpolicy.h"
#include "core/themeops.h"
#include "core/normaltemplate.h"
#include "core/pagenumberops.h"
#include "core/startuptrace.h"

#include "io/crypto.h"

#include "app/icons.h"
#include "app/keytips.h"
#include "app/writeoutlineview.h"
#include <QSplitter>
#include "app/pageview.h"
#include "app/reviewpane.h"
#include "app/ribbon.h"
#include "app/ribbonbuilder.h"
#include "app/ruler.h"
#include "app/settings.h"
#include "app/spellpane.h"
#include "core/proofops.h"
#include "app/stylespane.h"
#include "app/telemetry.h"
#include "app/widgets.h"
#include "app/writedialogs.h"
#include "app/writefilescreen.h"
#include "app/writefindpane.h"
#include "core/appinfo.h"
#include "core/commentops.h"
#include "core/editops.h"
#include "core/fieldops.h"
#include "core/refops.h"
#include "core/tableops.h"
#include "core/wordformat.h"
#include "core/writeprops.h"
#include "text/textprops.h"

#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QMimeData>
#include <QTimer>
#include <QUrl>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QSlider>
#include <QLocale>
#include <QStatusBar>
#include <QToolButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QTextBlock>
#include <QTextDocument>
#include <cmath>
#include <functional>
#include "app/plaintext.h"
#include "app/zoombox.h"

namespace jp {

namespace {
int s_untitledCount = 0;
}

WriteWindow::WriteWindow(QWidget *parent) : AppWindow(parent)
{
    setObjectName(QStringLiteral("writeWindow"));
    setAcceptDrops(true);
    // (a color button of the ribbon that is not given colors of its own offers the open file's)
    ColorButton::setSchemeSource(this, [this] { return m_doc ? m_doc->flow().env.colors : builtinColorSchemes().value(0); });
    setWindowIcon(drawnIcon([](QPainter *p, const QRectF &r) {
        p->setPen(Qt::NoPen);
        p->setBrush(appInfo().accent);
        p->drawRoundedRect(r.adjusted(1, 1, -1, -1), r.width() * 0.24, r.width() * 0.24);
        QFont f;
        f.setPixelSize(int(r.height() * 0.42));
        f.setWeight(QFont::DemiBold);
        p->setFont(f);
        p->setPen(Qt::white);
        p->drawText(r, Qt::AlignCenter, appInfo().badge);
    }));
    m_untitled = m_defaultUntitled = tr("Document%1").arg(++s_untitledCount);
    m_view = new write::PageView(this);
    connect(m_view, &write::PageView::documentsDropped, this, &WriteWindow::openDropped);
    m_view->setAccessibleName(tr("Document"));
    m_view->setAccessibleDescription(tr("The pages of the document. Type to write; the arrow keys move the caret."));
    m_ribbon = new Ribbon(this);
    setMenuWidget(m_ribbon);
    // The ruler is above the pages.
    auto *central = new QWidget(this);
    auto *column = new QVBoxLayout(central);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    m_ruler = new write::Ruler(m_view, central);
    column->addWidget(m_ruler);
    // The pages, with room below them for a second view of the same document (View > Split).
    m_splitter = new QSplitter(Qt::Vertical, central);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->addWidget(m_view);
    m_split = new write::PageView(m_splitter);
    m_split->setObjectName(QStringLiteral("splitView"));
    m_split->setAccessibleName(tr("Document, second pane"));
    m_split->setReadOnly(true);
    m_split->hide();
    m_splitter->addWidget(m_split);
    // The vertical ruler is left of the pages (off until View > Vertical Ruler turns it on).
    auto *body = new QHBoxLayout;
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);
    m_vruler = new write::VerticalRuler(m_view, central);
    m_vruler->hide();
    body->addWidget(m_vruler);
    body->addWidget(m_splitter, 1);
    column->addLayout(body, 1);
    m_pagesColumn = column;
    m_pagesBody = body;
    m_outline = new WriteOutlineView(central);
    m_outline->hide();
    column->addWidget(m_outline, 1);
    setCentralWidget(central);

    startupMark("win: widgets made");
    createActions();
    makeSavedKeyCommands();   // (the keys the person gave styles and symbols)
    startupMark("win: actions made");
    buildRibbon();
    startupMark("win: ribbon built");
    KeyMap::apply(this);   // (the keys the person chose in Options > Customize)
    RibbonCustom::apply(this);   // (and the tabs and groups the person shows, hides, and adds)
    buildStatusBar();
    describeForScreenReaders(m_view);
    describeForScreenReaders(statusBar());
    m_fileScreen = new WriteFileScreen(this);
    m_fileScreen->hide();
    connect(m_fileScreen, &WriteFileScreen::closeRequested, this, &WriteWindow::hideFileScreen);
    new KeyTips(this, m_ribbon, [this] { showFileScreen(); });   // Alt, F
    connect(m_ribbon, &Ribbon::fileClicked, this, [this] { showFileScreen(); });
    connect(m_ribbon, &Ribbon::leaveRequested, this, [this] { m_view->setFocus(Qt::OtherFocusReason); });
    new CommandSearchBox(this, QStringLiteral(":/write/cmdsearch.json"));

    m_reviewStateTimer.setSingleShot(true);
    m_reviewStateTimer.setInterval(400);
    connect(&m_reviewStateTimer, &QTimer::timeout, this, [this] {
        updateReviewState();
        refreshReviewUi();
    });
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(30);
    connect(&m_refreshTimer, &QTimer::timeout, this, &WriteWindow::refreshUi);
    auto queue = [this] { m_refreshTimer.start(); };
    connect(m_view, &write::PageView::caretChanged, this, queue);
    connect(m_view, &write::PageView::contentChanged, this, queue);
    connect(m_view, &write::PageView::shapeTextLookChanged, this, [this] { reflectShapeEditor(); });
    connect(m_view, &write::PageView::pagesChanged, this, queue);
    connect(m_view, &write::PageView::contextMenuWanted, this, &WriteWindow::showContextMenu);
    connect(m_view, &write::PageView::selectionMade, this, &WriteWindow::paintFormatNow);
    connect(m_view, &write::PageView::headerFooterModeChanged, this, &WriteWindow::headerFooterModeChanged);
    connect(m_view, &write::PageView::noteModeChanged, this, queue);
    connect(m_view, &write::PageView::extendModeChanged, this, [this] {
        if (m_extendLabel) m_extendLabel->setVisible(m_view->extendMode());
    });
    connect(m_view, &write::PageView::grammarStopped, this, [this] {
        statusBar()->showMessage(tr("This document is too large to check its grammar any further. The grammar check has stopped; spelling still works."), 15000);
    });
    connect(m_view, &write::PageView::zoomChanged, this, [this](double z) {
        m_zoomLabel->setText(QStringLiteral("%1%").arg(std::lround(z * 100)));
        const QSignalBlocker block(m_zoomSlider);
        m_zoomSlider->setValue(int(std::lround(std::log(z) / std::log(1.05))));
        act("zoom.100")->setChecked(std::abs(z - 1.0) < 0.005 && m_view->zoomMode() == write::PageView::ZoomMode::Percent);
    });
    m_wordTimer.setSingleShot(true);
    m_wordTimer.setInterval(500);
    connect(&m_wordTimer, &QTimer::timeout, this, &WriteWindow::updateWords);
    m_proofTimer.setSingleShot(true);
    m_proofTimer.setInterval(300);
    connect(&m_proofTimer, &QTimer::timeout, this, &WriteWindow::updateProofing);

    QString templateNote;
    setDocument(write::newBlankDocument(&templateNote), QString());
    authorNewDocument();
    applyDisplayDefaults();
    applyGridView();
    applyEditingDefaults();
    resize(1280, 800);
    updateTitle();
    startupMark("win: before first refresh");
    refreshUi();
    if (!templateNote.isEmpty()) statusBar()->showMessage(templateNote, 15000);
    startupMark("win: ctor end");
}

WriteWindow::~WriteWindow()
{
    // (No mode of the pointer goes on into a window that is going: nothing it listens to calls it again.)
    qApp->removeEventFilter(this);
    m_highlighting = false;
    m_painter = PainterMode::Off;
    m_view->disconnect(this);
    // (The pane's dock is taken down with the window's other children, after this: it must not reach the window's commands then.)
    if (m_navDock) m_navDock->disconnect(this);
    // (The find pane clears the view's highlights when hidden: hide it now, while this is still a WriteWindow, not in QWidget's close below.)
    if (m_find) m_find->hide();
    // (The view lets go of the document before the document goes.)
    m_view->setDocument(nullptr);
    crypto::wipe(m_filePassword);
}

QAction *WriteWindow::mk(const QString &id, const QString &text, const QString &iconName, const QKeySequence &key, const std::function<void()> &fn, bool checkable)
{
    auto *a = new QAction(jp::menuText(text), this);
    a->setObjectName(id);
    if (!iconName.isEmpty()) a->setIcon(icon(iconName));
    if (!key.isEmpty()) {
        a->setShortcut(key);
        a->setShortcutContext(Qt::WindowShortcut);
        a->setToolTip(jp::plainToolTip(tr("%1 (%2)").arg(jp::withoutMnemonic(text), key.toString(QKeySequence::NativeText))));
        addAction(a);
    }
    a->setCheckable(checkable);
    // Each command counts by its id for the usage statistics (when they're on).
    const QString label = jp::withoutMnemonic(text).remove(QChar(0x2026));
    connect(a, &QAction::triggered, this, [this, fn, id, label] {
        bool openHere = false;
        if (numbersLetGoBefore(id)) return;
        if (refuseCommand(id, &openHere)) return;
        telemetry::count(id);
        // (Select Objects ends when another command runs; Select All chooses the objects while it is on.)
        if (m_view && id != QLatin1String("edit.selectObjects") && id != QLatin1String("edit.selectAll")) m_view->setSelectObjectsMode(false);
        const quint64 document = m_repeat->document();
        const QPointer<WriteWindow> self(this);   // (a command may close the window)
        const quint64 stepsBefore = m_doc ? m_doc->nextStepSerial() : 0;
        const bool wasInTable = m_doc && cursorInTable();
        if (m_doc) m_doc->trackNotice.clear();
        {
            std::optional<write::WriteDoc::StepName> stepName;
            if (m_doc && id != QLatin1String("edit.repeat")) stepName.emplace(*m_doc, label);   // (a repeat is named for the command it does again)
            runWhereOpen(openHere, fn);
        }
        if (!self) return;
        showTrackNotice(id, stepsBefore, wasInTable);
        if (m_doc && (repeatableCommand(id) || m_testRepeatable.contains(id))) {
            // (A command that turns something on or off is repeated as the state it made, not as a toggle: bold on one word is bold on the next, whatever that has.)
            const std::optional<bool> made = toggleResult(id);
            recordRepeat(label, [this, id, fn, label, made] {
                bool openNow = false;   // (the same checks as when the command was given, at the place the repeat acts now)
                if (refuseCommand(id, &openNow) || refuseInBox(boxTakesCommand(id))) return;
                if (made) runRepeatStep(label, [this, id, made, openNow] { runWhereOpen(openNow, [this, id, made] { applyToggle(id, *made); }); });
                else runRepeatStep(label, [this, fn, openNow] { runWhereOpen(openNow, fn); });
            }, document);
        }
    });
    m_actions.insert(id, a);
    KeyMap::applyLater(this, a);
    return a;
}

bool WriteWindow::numbersLetGoBefore(const QString &id)
{
    // (Font, Size, Grow, Shrink, Bold, Italic, Underline, Clear Formatting, and the Font box change the numbers; Copy does nothing to them; Undo and Redo take steps back and forth; Select Numbers picks them.)
    static const QSet<QString> forNumbers = {QStringLiteral("fmt.bold"),      QStringLiteral("fmt.italic"),         QStringLiteral("fmt.underline"), QStringLiteral("fmt.grow"),
                                             QStringLiteral("fmt.shrink"),    QStringLiteral("fmt.clear"),          QStringLiteral("fmt.fontDialog"), QStringLiteral("edit.copy"),
                                             QStringLiteral("edit.undo"),     QStringLiteral("edit.redo"),          QStringLiteral("list.selectNumbers")};
    if (m_view && m_view->numbersPicked() && !forNumbers.contains(id)) m_view->releaseNumbers();
    // (The crop frame: the crop commands, Undo, Redo, and zoom belong to cropping; any other command first ends it, which keeps the crop, and then runs as usual.)
    if (m_view && m_view->cropMode() && !id.startsWith(QLatin1String("zoom.")) && id != QLatin1String("picture.cropHandles") && id != QLatin1String("picture.crop") &&
        id != QLatin1String("edit.undo") && id != QLatin1String("edit.redo"))
        m_view->setCropMode(false);
    return m_commandHookForTest && m_commandHookForTest(id, m_view && m_view->numbersPicked());
}

QAction *WriteWindow::act(const QString &id) const
{
    if (QAction *a = m_actions.value(id)) return a;
    // (The first Shape Effects entries of this app were a command each; they are the Shape Effects menu now. A ribbon group or a quick toolbar a person made with one keeps its place, as the menu.)
    static const QStringList retired = {QStringLiteral("shape.effect.none"),    QStringLiteral("shape.effect.shadow"),    QStringLiteral("shape.effect.glow"),
                                        QStringLiteral("shape.effect.reflection"), QStringLiteral("shape.effect.softEdges"), QStringLiteral("shape.effect.bevel")};
    return retired.contains(id) ? m_actions.value(QStringLiteral("shape.effects")) : nullptr;
}

void WriteWindow::showUntrackedNotice()
{
    // (Typing is one run: the notice stays up, and is not put up again by each key.)
    if (statusBar()->currentMessage() != write::untrackedNoticeText()) statusBar()->showMessage(write::untrackedNoticeText(), 6000);
}

void WriteWindow::showTrackNotice(const QString &id, quint64 stepsBefore, bool wasInTable)
{
    if (!m_doc) return;
    const bool flagged = !m_doc->trackNotice.isEmpty();
    m_doc->trackNotice.clear();
    if (!m_doc->trackChanges() || m_doc->nextStepSerial() <= stepsBefore) return;
    const write::TrackPolicy policy = id.isEmpty() ? write::TrackPolicy::Neutral : write::trackPolicyOf(id);
    if (flagged || policy == write::TrackPolicy::Untracked || (policy == write::TrackPolicy::TrackedInText && wasInTable)) showUntrackedNotice();
}

QStringList WriteWindow::actionIds() const
{
    QStringList ids = m_actions.keys();
    ids.sort();
    return ids;
}

// ---- the document

QString WriteWindow::displayName() const { return m_path.isEmpty() ? m_untitled : QFileInfo(m_path).completeBaseName(); }

QString WriteWindow::suggestedName() const
{
    if (!m_path.isEmpty() || m_untitled != m_defaultUntitled || !m_doc) return displayName();
    for (QTextBlock b = m_doc->story()->begin(); b.isValid(); b = b.next()) {
        if (b.text().trimmed().isEmpty()) continue;
        return fileNameFromText(b.text(), displayName());   // (the first paragraph with anything in it, and only that one)
    }
    return displayName();
}

bool WriteWindow::isModified() const { return (m_doc && m_doc->isModified()) || (m_view && m_view->shapeEditor() && m_view->shapeEditor()->changed()); }

// The palette of the font color: a tint or shade of a theme color is the one the file's theme reference comes to (the swatch, the drawn text, and the saved value are one color).
ColorScheme WriteWindow::fontColorScheme() const
{
    ColorScheme scheme = m_doc->flow().env.colors;
    scheme.shade = &write::pickerThemeShade;
    return scheme;
}

// The look of the words being typed in a shape, on the buttons and boxes of the ribbon.
void WriteWindow::reflectShapeEditor()
{
    ShapeTextEdit *e = m_view ? m_view->shapeEditor() : nullptr;
    if (!e) return;
    // (The words of a box are taken back by the box's own history, which Undo and Redo use while it is open.)
    act("edit.undo")->setEnabled(e->document()->isUndoAvailable() || m_doc->canUndo());
    act("edit.redo")->setEnabled(e->document()->isRedoAvailable() || m_doc->canRedo());
    const QTextBlock caretBlock = e->textCursor().block();
    act(QStringLiteral("list.selectNumbers"))->setEnabled(!m_view->readOnly() && caretBlock.textList() && caretBlock.blockFormat().hasProperty(write::prop::NumId));
    if (m_view->boxNumbersPicked()) {   // (the numbers picked out in the words are what the buttons and boxes show)
        const QTextCharFormat look = write::numbersLook(*m_doc);
        act("fmt.bold")->setChecked(look.fontWeight() >= QFont::DemiBold);
        act("fmt.italic")->setChecked(look.fontItalic());
        act("fmt.underline")->setChecked(look.underlineStyle() != QTextCharFormat::NoUnderline);
        QString numbersFont = look.fontFamilies().toStringList().value(0);
        if (numbersFont.isEmpty()) numbersFont = e->document()->defaultFont().family();
        for (FontCombo *f : m_fontCombos) f->setCurrentFamily(numbersFont);
        for (SizeCombo *s : m_sizeCombos) s->setSize(look.fontPointSize() > 0 ? look.fontPointSize() : 11);
        return;
    }
    const QTextCharFormat cf = e->charFormat();
    act("fmt.bold")->setChecked(cf.fontWeight() >= QFont::DemiBold);
    act("fmt.italic")->setChecked(cf.fontItalic());
    act("fmt.underline")->setChecked(cf.underlineStyle() != QTextCharFormat::NoUnderline);
    const Qt::Alignment al = e->textCursor().block().blockFormat().alignment() & Qt::AlignHorizontal_Mask;
    act("fmt.alignLeft")->setChecked(al == Qt::AlignLeft || al == 0 || al == Qt::AlignLeading);
    act("fmt.alignCenter")->setChecked(al == Qt::AlignHCenter);
    act("fmt.alignRight")->setChecked(al == Qt::AlignRight || al == Qt::AlignTrailing);
    act("fmt.justify")->setChecked(al == Qt::AlignJustify);
    act("para.bullets")->setChecked(e->hasBullets());
    const double size = e->fontSizePt();
    QString family = cf.fontFamilies().toStringList().value(0);
    if (family.isEmpty()) family = e->document()->defaultFont().family();
    for (FontCombo *f : m_fontCombos) f->setCurrentFamily(family);
    for (SizeCombo *s : m_sizeCombos) s->setSize(size > 0 ? size : 11);
}

// The words being typed in a shape are put in the document (the edit ends); false when the box refuses them.
bool WriteWindow::commitShapeText()
{
    endSheetEdit();   // (the document is whole before a save, an export, a print: a worksheet being edited on the page is in it)
    if (m_view) m_view->finishFormEntry(true);   // (the field being typed in is finished before a save, an export, or a print)
    return !m_view || m_view->commitShapeText(true);
}

void WriteWindow::authorNewDocument()
{
    if (!m_doc || Settings::get().userName().isEmpty()) return;
    office::PackageProps p = m_doc->packageProps();
    if (!p.creator.isEmpty() || p.truncated) return;   // (a file's own author is never overwritten)
    const bool modified = m_doc->isModified();
    p.creator = Settings::get().userName();
    m_doc->setPackageProps(p);
    m_doc->setModified(modified);
}

void WriteWindow::setDocument(std::unique_ptr<write::WriteDoc> doc, const QString &path)
{
    if (m_find) m_find->cancelSearch();   // (a search belongs to the document that goes)
    if (m_find) m_find->documentReplaced();   // (so do its bands)
    if (jp::ReadAloudBar *reading = jp::readAloudBarOf(this)) reading->documentChanged();   // (the text read is going: the reading ends)
    if (m_outlineOn) setOutlineMode(false);
    // (Highlighting and painting were for the document that goes: neither goes on into the next, and the format copied belonged to it.)
    stopHighlighting();
    setPainterMode(PainterMode::Off);
    m_brush = {};
    m_pageNumbersDoc = nullptr;
    m_split->setDocument(nullptr);
    m_view->setDocument(nullptr);
    delete m_langWatch;   // (it looks at the story that goes)
    m_langWatch = nullptr;
    m_doc = std::move(doc);
    m_path = path;
    if (m_repeat) m_repeat->setDocument(++m_documentCounter);
    if (m_doc) connect(m_doc.get(), &write::WriteDoc::untrackedChange, this, [this] { showUntrackedNotice(); });
    if (m_doc) connect(m_doc.get(), &write::WriteDoc::historyChanged, this, [this] { syncHistoryActions(); });   // (what was repeatable in the document that goes is not for this one)
    if (!m_mini) createMiniToolbar();
    if (m_doc) {
        m_doc->filePath = path;
        connect(m_doc.get(), &write::WriteDoc::modifiedChanged, this, [this] { updateTitle(); });
        connect(m_doc.get(), &write::WriteDoc::gridSpacingChanged, this, [this] { applyGridView(); });   // (the document's own grid: an Undo or Redo changes it too)
        connect(m_doc.get(), &write::WriteDoc::historyChanged, this, [this] {
            m_refreshTimer.start();
            if (m_outlineOn && !m_outlineBusy) m_outline->rebuild();
        });
        m_openedTheme = write::documentTheme(*m_doc);
        resetEditPlaces();
        connect(m_doc->story(), &QTextDocument::contentsChange, this, [this](int position, int removed, int added) { recordPlace(position + added, removed, added); });
    }
    m_view->setDocument(m_doc.get());
    act(QStringLiteral("view.rulerGuides"))->setChecked(true);   // (the view shows a new document's guides)
    if (m_doc) connect(m_doc.get(), &write::WriteDoc::rulerGuidesChanged, this, [this] { refreshGuidesUi(); });
    applyGridView();   // (the new document's own grid, when it has one)
    watchProofing();
    if (m_split->isVisible()) m_split->setDocument(m_doc.get());
    m_view->setZoomMode(write::PageView::ZoomMode::Percent);
    m_view->setZoom(1.0);
    if (m_doc) {
        // Who makes changes and comments here, and how the document shows them: a document with changes or comments opens showing its markup.
        m_doc->setReviewer(Settings::get().userName(), Settings::get().value(QStringLiteral("user/initials")).toString());
        connect(m_doc.get(), &write::WriteDoc::reviewChanged, this, [this] { applyProtection(); });
        if (m_reviewView == ReviewView::NoMarkup || m_reviewView == ReviewView::Original) {
            if (write::documentHasRevisions(*m_doc)) setReviewView(ReviewView::AllMarkup);
        }
        applyReviewView();
        if (m_review) m_review->refresh();
        applyProtection();
    }
    if (m_spellPane && m_spellDock->isVisible()) m_spellPane->start();
    updateTitle();
    refreshUi();
    m_wordTimer.start();
    if (m_doc) jp::checkMissingFonts(this, missingFontsHost());
}

void WriteWindow::updateTitle()
{
    // A document that came from an old binary file shows its whole name, so its kind is plain until it is saved as a .docx.
    const QString ending = QFileInfo(m_path).suffix().toLower();
    const QString shown = ending == QLatin1String("doc") || ending == QLatin1String("dot") || ending == QLatin1String("rtf") ? QFileInfo(m_path).fileName() : displayName();
    setWindowTitle(QStringLiteral("%1%5%2%4 - %3").arg(shown, isModified() ? QStringLiteral("*") : QString(), appInfo().name, isReadOnly() && !readOnlyOnlyForReadMode() ? (m_readOnlyByProtection ? tr(" (Protected)") : tr(" (Read-Only)")) : QString(), inCompatibilityMode() ? tr(" [Compatibility Mode]") : QString()));
}

// Whether the file is in an older program's layout rules, as the file itself says: a file with no setting, an .odt, an old binary file, and a text file say none.
bool WriteWindow::inCompatibilityMode() const
{
    if (!m_doc || !m_doc->inCompatibilityMode()) return false;
    const QString ending = QFileInfo(m_path).suffix().toLower();
    return ending == QLatin1String("docx") || ending == QLatin1String("docm") || ending == QLatin1String("dotx") || ending == QLatin1String("dotm");
}

// Convert: takes the newest layout rules on. The pages may change, and it can't be undone, so the person is asked first (`ask` false is for a test).
void WriteWindow::convertCompatibility(bool ask)
{
    if (!inCompatibilityMode() || refuseIfReadOnly()) return;
    if (ask && jp::plainQuestion(this, tr("Convert"), tr("The document will use the newest layout rules. Lines and pages may break in other places, and this can't be undone. Convert it?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    m_doc->convertToCurrentMode();
    updateTitle();
    statusBar()->showMessage(tr("The document now uses the newest layout rules."), 6000);
}

// ---- commands

void WriteWindow::createActions()
{
    createFileActions();
    createFormatActions();
    createLayoutActions();
    createViewActions();
    createReviewActions();
    createHelpActions();
    createEditingActions();
    createHeaderFooterActions();
    createNoteActions();
    createFieldActions();
    createRefsActions();
    createTableActions();
    createPictureActions();
    createShapeActions();
    createGridActions();
    createPictureAdjustActions();
    createInsertActions();
    createObjectActions();
    createControlActions();
    createLayoutExtraActions();
    createThemeActions();
    createViewExtraActions();
    createOutlineActions();
    createStyleActions();
    createHomeActions();
    createListActions();
    createProtectActions();
    createMailActions();
}

namespace {

// Runs a command on the document and the view's cursor, and puts the keyboard back in the text.
struct Edit {
    WriteWindow *w;
    bool allRanges = false;   // with several selections at once the command is made to each of them (as one step); else to the first
    bool byParagraph = false;   // (a command of paragraphs: a paragraph that holds several of them is changed once)
    void operator()(const std::function<void(write::WriteDoc &, QTextCursor &)> &fn) const
    {
        if (!w->document()) return;
        w->document()->takeFormattingRefused();
        const quint64 stepsBefore = w->document()->nextStepSerial();
        if (allRanges) w->view()->forEachRange([&](QTextCursor &c) { fn(*w->document(), c); }, byParagraph);
        else fn(*w->document(), w->view()->cursor());
        if (w->document()->takeFormattingRefused()) w->statusBar()->showMessage(QCoreApplication::translate("jp::WriteWindow", "Formatting is limited in this document. Only styles that are not locked can be used."), 6000);
        w->showTrackNotice(QString(), stepsBefore, false);
        w->view()->setFocus(Qt::OtherFocusReason);
        w->view()->viewport()->update();
    }
};

} // namespace

// Bold, italic, and the like on several selections at once: all have the look or none has, as the commands of one selection decide it, and the look is then given to all or taken from all.
static void toggleLookOfRanges(const Edit &editAll, write::PageView *v, write::CharToggle which)
{
    if (!v->hasMoreRanges()) {
        editAll([which](write::WriteDoc &d, QTextCursor &c) { write::toggleCharLook(d, c, which); });
        return;
    }
    const bool on = !v->everyRange([which](const QTextCursor &c) { return write::selectionHasLook(c, which); });
    editAll([which, on](write::WriteDoc &d, QTextCursor &c) { write::setCharToggle(d, c, which, on); });
}

// Bullets and Numbering the same way: all the ranges get the list, or all lose it, and their paragraphs are one list, numbered through.
static void toggleListOfRanges(const Edit &editParas, write::PageView *v, bool numbered)
{
    if (!v->hasMoreRanges()) {
        editParas([numbered](write::WriteDoc &d, QTextCursor &c) { write::toggleList(d, c, numbered); });
        return;
    }
    const write::ListKind want = numbered ? write::ListKind::Numbers : write::ListKind::Bullets;
    const bool on = !v->everyRange([v, want](const QTextCursor &c) {
        const QTextBlock last = c.document()->findBlock(c.selectionEnd());
        for (QTextBlock b = c.document()->findBlock(c.selectionStart()); b.isValid(); b = b.next()) {
            if (write::listKindOf(*v->document(), b) != want) return false;
            if (b == last) break;
        }
        return true;
    });
    write::ListJoin joined;
    editParas([numbered, on, &joined](write::WriteDoc &d, QTextCursor &c) { write::setList(d, c, numbered, on, &joined); });
}

void WriteWindow::createFormatActions()
{
    const Edit edit{this};
    const Edit editAll{this, true};
    const Edit editParas{this, true, true};
    write::PageView *v = m_view;
    createRepeatActions();
    mk("edit.undo", tr("Undo"), "undo-2", QKeySequence::Undo, [v] { v->undo(); });
    mk("edit.redo", tr("Redo"), "redo-2", QKeySequence::Redo, [v] { v->redo(); });
    mk("edit.cut", tr("Cut"), "scissors", QKeySequence::Cut, [v] { v->cut(); });
    mk("edit.copy", tr("Copy"), "copy", QKeySequence::Copy, [v] { v->copy(); });
    mk("edit.paste", tr("Paste"), "clipboard-paste", QKeySequence::Paste, [v] { v->pasteDefault(); });
    ClipboardHistory::startIfAsked();   // (collecting from the first copy when the person asked to keep collecting with the pane closed)
    write::PageView::keepOwnCopiesInClipboardHistory();
    mk("edit.clipboardPane", tr("Clipboard"), "clipboard-list", QKeySequence(), [this, v] {
        showClipboardPane(this, ClipboardPaneHost{[this] { act("edit.paste")->trigger(); }, [v] { v->setFocus(); }, [v] { v->beginPasteGroup(); }, [v] { v->endPasteGroup(); }});
    });
    mk("edit.selectAll", tr("Select All"), "", QKeySequence::SelectAll, [v] { v->selectAll(); });
    mk("edit.selectSimilar", tr("Select Text with Similar Formatting"), "", QKeySequence(), [v] { v->selectSimilarFormatting(); });
    mk("edit.extendSelection", tr("Extend Selection"), "", QKeySequence(Qt::Key_F8), [v] { v->extendSelection(); });
    mk("edit.shrinkSelection", tr("Shrink Selection"), "", QKeySequence(Qt::SHIFT | Qt::Key_F8), [v] { v->shrinkExtendedSelection(); });
    {
        QAction *selectObjects = mk("edit.selectObjects", tr("Select Objects"), "mouse-pointer-2", QKeySequence(), [this, v] { v->setSelectObjectsMode(act(QStringLiteral("edit.selectObjects"))->isChecked()); }, true);
        connect(v, &write::PageView::selectObjectsModeChanged, selectObjects, [selectObjects](bool on) {
            const QSignalBlocker block(selectObjects);
            selectObjects->setChecked(on);
        });
    }

    mk("fmt.bold", tr("Bold"), "bold", QKeySequence::Bold, [editAll, v] { if (auto *typing = v->typingEditor()) typing->toggleBold(); else toggleLookOfRanges(editAll, v, write::CharToggle::Bold); }, true);
    mk("fmt.italic", tr("Italic"), "italic", QKeySequence::Italic, [editAll, v] { if (auto *typing = v->typingEditor()) typing->toggleItalic(); else toggleLookOfRanges(editAll, v, write::CharToggle::Italic); }, true);
    mk("fmt.underline", tr("Underline"), "underline", QKeySequence::Underline, [editAll, v] { if (auto *typing = v->typingEditor()) typing->toggleUnderline(); else toggleLookOfRanges(editAll, v, write::CharToggle::Underline); }, true);
    mk("fmt.strike", tr("Strikethrough"), "strikethrough", QKeySequence(), [editAll, v] { toggleLookOfRanges(editAll, v, write::CharToggle::Strike); }, true);
    mk("fmt.subscript", tr("Subscript"), "subscript", QKeySequence(Qt::CTRL | Qt::Key_Equal), [editAll, v] { toggleLookOfRanges(editAll, v, write::CharToggle::Subscript); }, true);
    mk("fmt.superscript", tr("Superscript"), "superscript", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Equal), [editAll, v] { toggleLookOfRanges(editAll, v, write::CharToggle::Superscript); }, true);
    mk("fmt.charBorder", tr("Character Border"), "square", QKeySequence(), [edit] {
        edit([](write::WriteDoc &d, QTextCursor &c) {
            const bool on = !write::allSelected(c, [](const QTextCharFormat &f) { return f.hasProperty(tp::RunBorder); });
            write::setCharBorder(d, c, on);
        });
    }, true);
    mk("fmt.grow", tr("Increase Font Size"), "a-arrow-up", QKeySequence(Qt::CTRL | Qt::Key_BracketRight), [editAll, v] { if (auto *typing = v->typingEditor()) typing->growFont(1); else editAll([](write::WriteDoc &d, QTextCursor &c) { write::changeFontSize(d, c, 1); }); });
    mk("fmt.shrink", tr("Decrease Font Size"), "a-arrow-down", QKeySequence(Qt::CTRL | Qt::Key_BracketLeft), [editAll, v] { if (auto *typing = v->typingEditor()) typing->growFont(-1); else editAll([](write::WriteDoc &d, QTextCursor &c) { write::changeFontSize(d, c, -1); }); });
    mk("fmt.clear", tr("Clear All Formatting"), "remove-formatting", QKeySequence(Qt::CTRL | Qt::Key_Space), [editAll] { editAll([](write::WriteDoc &d, QTextCursor &c) { write::clearFormatting(d, c); }); });

    mk("fmt.alignLeft", tr("Align Left"), "align-left", QKeySequence(Qt::CTRL | Qt::Key_L), [editParas, v] { if (auto *typing = v->shapeEditor()) typing->setAlign(Qt::AlignLeft); else editParas([](write::WriteDoc &d, QTextCursor &c) { write::setAlignment(d, c, Qt::AlignLeft); }); }, true);
    mk("fmt.alignCenter", tr("Center"), "align-center", QKeySequence(Qt::CTRL | Qt::Key_E), [editParas, v] { if (auto *typing = v->shapeEditor()) typing->setAlign(Qt::AlignHCenter); else editParas([](write::WriteDoc &d, QTextCursor &c) { write::setAlignment(d, c, Qt::AlignHCenter); }); }, true);
    mk("fmt.alignRight", tr("Align Right"), "align-right", QKeySequence(Qt::CTRL | Qt::Key_R), [editParas, v] { if (auto *typing = v->shapeEditor()) typing->setAlign(Qt::AlignRight); else editParas([](write::WriteDoc &d, QTextCursor &c) { write::setAlignment(d, c, Qt::AlignRight); }); }, true);
    mk("fmt.justify", tr("Justify"), "align-justify", QKeySequence(Qt::CTRL | Qt::Key_J), [editParas, v] { if (auto *typing = v->shapeEditor()) typing->setAlign(Qt::AlignJustify); else editParas([](write::WriteDoc &d, QTextCursor &c) { write::setAlignment(d, c, Qt::AlignJustify); }); }, true);
    mk("para.bullets", tr("Bullets"), "list", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_L), [editParas, v] { if (auto *typing = v->shapeEditor()) typing->setBullets(!typing->hasBullets()); else toggleListOfRanges(editParas, v, false); }, true);
    mk("para.numbers", tr("Numbering"), "list-ordered", QKeySequence(), [editParas, v] { toggleListOfRanges(editParas, v, true); }, true);
    mk("para.indentInc", tr("Increase Indent"), "indent-increase", QKeySequence(Qt::CTRL | Qt::Key_M), [editParas, v] { if (auto *typing = v->shapeEditor()) typing->indent(1); else editParas([](write::WriteDoc &d, QTextCursor &c) { write::changeIndent(d, c, 36); }); });
    mk("para.indentDec", tr("Decrease Indent"), "indent-decrease", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_M), [editParas, v] { if (auto *typing = v->shapeEditor()) typing->indent(-1); else editParas([](write::WriteDoc &d, QTextCursor &c) { write::changeIndent(d, c, -36); }); });
    struct Spacing { const char *id; const char *text; double value; };
    for (const Spacing &s : {Spacing{"ls.1", "1.0", 1.0}, Spacing{"ls.1.15", "1.15", 1.15}, Spacing{"ls.1.5", "1.5", 1.5}, Spacing{"ls.2", "2.0", 2.0}, Spacing{"ls.2.5", "2.5", 2.5}, Spacing{"ls.3", "3.0", 3.0}}) {
        const double value = s.value;
        mk(QString::fromLatin1(s.id), QString::fromLatin1(s.text), "", QKeySequence(), [editParas, value] {
            editParas([value](write::WriteDoc &d, QTextCursor &c) { write::setLineSpacing(d, c, QTextBlockFormat::ProportionalHeight, value); });
        });
    }
    mk("fmt.fontDialog", tr("Font…"), "type", QKeySequence(Qt::CTRL | Qt::Key_D), [this] { showFontDialog(); });
    mk("para.dialog", tr("Paragraph…"), "pilcrow", QKeySequence(), [this] { showParagraphDialog(); });
    mk("insert.pageBreak", tr("Page Break"), "file-plus-2", QKeySequence(Qt::CTRL | Qt::Key_Return), [edit] { edit([](write::WriteDoc &d, QTextCursor &c) { write::insertPageBreak(d, c); }); });
    mk("layout.sectionBreak", tr("Section Break (Next Page)"), "section", QKeySequence(), [edit] { edit([](write::WriteDoc &d, QTextCursor &c) { write::insertSectionBreak(d, c); }); });

    // Styles by key: Normal, and Heading 1 to 3.
    mk("style.normal", tr("Normal"), "", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N), [editParas] { editParas([](write::WriteDoc &d, QTextCursor &c) { write::applyParagraphStyle(d, c, d.defaultParagraphStyle()); }); });
    for (int level = 1; level <= 3; ++level)
        mk(QStringLiteral("style.heading%1").arg(level), tr("Heading %1").arg(level), "", QKeySequence(Qt::CTRL | Qt::ALT | (Qt::Key_0 + level)), [editParas, level] {
            editParas([level](write::WriteDoc &d, QTextCursor &c) { write::applyParagraphStyle(d, c, QStringLiteral("Heading%1").arg(level)); });
        });
}

void WriteWindow::changeSection(const std::function<void(flow::Section &)> &change)
{
    if (!m_doc) return;
    const int index = m_view->cursorSection();
    office::wml::SectionProps props = m_doc->sectionProps(index);
    flow::Section s = m_doc->sectionAsFile(index);   // (the pages as the file has them, whatever the view)
    const flow::Section was = s;
    change(s);
    s.margins = QMarginsF(std::max(0.0, s.margins.left()), std::max(0.0, s.margins.top()), std::max(0.0, s.margins.right()), std::max(0.0, s.margins.bottom()));
    write::updateSectionProps(&props, s);
    Q_UNUSED(was);
    const office::wml::SectionProps before = m_doc->sectionProps(index);
    if (write::packSection(props) != write::packSection(before)) write::recordSectionChange(*m_doc, before, &props);
    m_doc->setSectionProps(index, props);
    m_view->setFocus(Qt::OtherFocusReason);
}

void WriteWindow::createLayoutActions()
{
    // (the numbers of the presets are core/pagesetup.h's, which the Print page uses too)
    struct Margins { const char *id; const char *text; };
    for (const Margins &m : {Margins{"normal", QT_TRANSLATE_NOOP("jp::WriteWindow", "Normal")}, Margins{"narrow", QT_TRANSLATE_NOOP("jp::WriteWindow", "Narrow")}, Margins{"moderate", QT_TRANSLATE_NOOP("jp::WriteWindow", "Moderate")},
                             Margins{"wide", QT_TRANSLATE_NOOP("jp::WriteWindow", "Wide")}}) {
        const write::MarginPreset *preset = write::marginPreset(QString::fromLatin1(m.id));
        const double t = preset->top, r = preset->right, b = preset->bottom, l = preset->left;
        mk(QStringLiteral("layout.margins.") + QLatin1String(m.id), QCoreApplication::translate("jp::WriteWindow", m.text), "", QKeySequence(), [this, t, r, b, l] {
            if (!m_doc) return;
            // (a preset that is not Mirrored takes the document's facing pages off, which Mirrored turned on: the same one step)
            const write::WriteDoc::StepGroup group(*m_doc);
            changeSection([=](flow::Section &s) { s.margins = QMarginsF(l, t, r, b); });
            if (m_doc->mirrorMargins()) {
                m_doc->setMirrorMargins(false);
                write::noteDocumentSettingChange(*m_doc);
            }
            refreshUi();
        });
    }
    auto orient = [this](bool landscape) {
        changeSection([landscape](flow::Section &s) {
            const bool now = s.orientation == flow::Section::Orientation::Landscape;
            if (now == landscape) return;
            const QMarginsF m = s.margins;
            // The margins turn with the page: the top becomes the left (to landscape), and back.
            s.margins = landscape ? QMarginsF(m.bottom(), m.left(), m.top(), m.right()) : QMarginsF(m.top(), m.right(), m.bottom(), m.left());
            s.orientation = landscape ? flow::Section::Orientation::Landscape : flow::Section::Orientation::Portrait;
        });
    };
    mk("layout.portrait", tr("Portrait"), "", QKeySequence(), [orient] { orient(false); }, true);
    mk("layout.landscape", tr("Landscape"), "", QKeySequence(), [orient] { orient(true); }, true);
    mk("layout.pageSetup", tr("Page Setup…"), "settings-2", QKeySequence(), [this] { showPageSetupDialog(); });
    for (int n = 1; n <= 3; ++n)
        mk(QStringLiteral("layout.columns.%1").arg(n), n == 1 ? tr("One") : n == 2 ? tr("Two") : tr("Three"), n == 1 ? "square" : n == 2 ? "columns-2" : "columns-3", QKeySequence(), [this, n] {
            changeSection([n](flow::Section &s) {
                s.columns = n;
                s.columnGap = 36;
                s.columnWidths.clear();
                s.columnSpaces.clear();
            });
        }, true);
    struct Paper { const char *id; const char *text; double w, h; };
    for (const Paper &p : {Paper{"letter", QT_TRANSLATE_NOOP("jp::WriteWindow", "Letter"), 612, 792}, Paper{"legal", QT_TRANSLATE_NOOP("jp::WriteWindow", "Legal"), 612, 1008}, Paper{"executive", QT_TRANSLATE_NOOP("jp::WriteWindow", "Executive"), 522, 756}, Paper{"a3", QT_TRANSLATE_NOOP("jp::WriteWindow", "A3"), 841.9, 1190.55},
                           Paper{"a4", QT_TRANSLATE_NOOP("jp::WriteWindow", "A4"), 595.3, 841.9}, Paper{"a5", QT_TRANSLATE_NOOP("jp::WriteWindow", "A5"), 419.55, 595.3}, Paper{"b5", QT_TRANSLATE_NOOP("jp::WriteWindow", "B5"), 498.95, 708.75},
                           Paper{"envelope10", QT_TRANSLATE_NOOP("jp::WriteWindow", "Envelope #10"), 297, 684}, Paper{"envelopeMonarch", QT_TRANSLATE_NOOP("jp::WriteWindow", "Envelope Monarch"), 279, 540},
                           Paper{"envelopeDL", QT_TRANSLATE_NOOP("jp::WriteWindow", "Envelope DL"), 311.81, 623.62}, Paper{"envelopeC5", QT_TRANSLATE_NOOP("jp::WriteWindow", "Envelope C5"), 459.21, 649.13}}) {
        const double w = p.w, h = p.h;
        mk(QStringLiteral("layout.size.") + QLatin1String(p.id), QCoreApplication::translate("jp::WriteWindow", p.text), "", QKeySequence(), [this, w, h] {
            changeSection([w, h](flow::Section &s) { s.paper = QSizeF(w, h); });
        }, true);
    }
}

void WriteWindow::createViewActions()
{
    write::PageView *v = m_view;
    // Print Layout is the other view: choosing it leaves the outline.
    mk("view.printLayout", tr("Print Layout"), "file-text", QKeySequence(), [this] {
        setOutlineMode(false);
        setDraftView(false);
        setWebView(false);
        act("view.printLayout")->setChecked(true);
    }, true)->setChecked(true);
    mk("view.marks", tr("Show/Hide ¶"), "pilcrow", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_8), [this] { m_view->setShowMarks(act("view.marks")->isChecked()); }, true);
    mk("view.ruler", tr("Ruler"), "ruler", QKeySequence(), [this] { m_ruler->setVisible(act("view.ruler")->isChecked()); }, true)->setChecked(true);
    mk("view.verticalRuler", tr("Vertical Ruler"), "ruler", QKeySequence(), [this] { syncVerticalRuler(); }, true);
    // (Like View Gridlines this is a choice of this window, not saved with the document; the guides themselves are the document's.)
    mk("view.rulerGuides", tr("Ruler Guides"), "ruler", QKeySequence(), [this] {
        const bool on = act("view.rulerGuides")->isChecked();
        m_view->setShowGuides(on);
        statusBar()->showMessage(on ? tr("Ruler Guides are shown. Drag from a ruler onto the page to make one.") : tr("Ruler Guides are hidden."), 6000);
    }, true)->setChecked(true);
    // (A guide that lies past a smaller page or section cannot be picked up there; this takes every one away, as one change.)
    mk("view.clearRulerGuides", tr("Clear Ruler Guides"), "ruler", QKeySequence(), [this] {
        if (!m_doc || m_view->readOnly() || m_doc->rulerGuides().isEmpty()) return;
        m_doc->setRulerGuides(office::wml::RulerGuideSet());
        statusBar()->showMessage(tr("All ruler guides were cleared."), 6000);
    });
    mk("zoom.in", tr("Zoom In"), "zoom-in", QKeySequence(), [v] { v->setZoom(std::round(v->zoom() * 10 + 1) / 10); });
    mk("zoom.out", tr("Zoom Out"), "zoom-out", QKeySequence(), [v] { v->setZoom(std::round(v->zoom() * 10 - 1) / 10); });
    for (int pct : {200, 150, 100, 75, 50, 25, 10}) {
        mk(QStringLiteral("zoom.%1").arg(pct), QStringLiteral("%1%").arg(pct), pct == 100 ? "zoom-in" : "", QKeySequence(), [v, pct] { v->setZoom(pct / 100.0); }, pct == 100);
    }
    act("zoom.100")->setText(tr("100%"));
    mk("zoom.onePage", tr("One Page"), "file", QKeySequence(), [v] { v->setZoomMode(write::PageView::ZoomMode::OnePage); });
    mk("zoom.multiplePages", tr("Multiple Pages"), "files", QKeySequence(), [v] { v->setZoomMode(write::PageView::ZoomMode::ManyPages, 2, 1); });
    mk("zoom.pageWidth", tr("Page Width"), "maximize-2", QKeySequence(), [v] { v->setZoomMode(write::PageView::ZoomMode::PageWidth); });
    mk("zoom.dialog", tr("Zoom…"), "zoom-in", QKeySequence(), [this] { showZoomDialog(); });
    mk("zoom.custom", tr("Custom Zoom…"), "zoom-in", QKeySequence(), [this] { showCustomZoom(); });
}

void WriteWindow::showFontDialog()
{
    if (!m_doc) return;
    write::fontDialog(this, m_doc.get(), &m_view->cursor(), m_view);
    m_view->setFocus(Qt::OtherFocusReason);
}

void WriteWindow::showParagraphDialog()
{
    if (!m_doc) return;
    write::paragraphDialog(this, m_doc.get(), &m_view->cursor(), m_view);
    m_view->setFocus(Qt::OtherFocusReason);
}

void WriteWindow::showZoomDialog()
{
    write::zoomDialog(this, m_view);
    m_view->setFocus(Qt::OtherFocusReason);
}

// A zoom typed as a percent, from the percent in the status bar (the same box as in the other apps).
void WriteWindow::showCustomZoom()
{
    const int least = int(std::lround(write::PageView::kLeastZoom * 100)), most = int(std::lround(write::PageView::kMostZoom * 100));
    const int typed = jp::askZoomPercent(this, std::clamp(int(std::lround(m_view->zoom() * 100)), least, most), least, most);
    if (typed > 0) m_view->setZoom(typed / 100.0);
    m_view->setFocus(Qt::OtherFocusReason);
}

void WriteWindow::showContextMenu(const QPoint &globalPos)
{
    if (m_menuOpen) return;   // the Menu key arrives twice on some systems
    refreshUi();   // what the commands may do is up to date, not as of the last timer tick
    QMenu menu(this);
    menu.setToolTipsVisible(true);   // (an entry that is off says why)
    fillContextMenu(menu);
    m_menuOpen = true;
    menu.exec(globalPos);
    m_menuOpen = false;
}

void WriteWindow::fillContextMenu(QMenu &menu)
{
    write::addSpellingSuggestions(menu, m_view);
    write::addGrammarSuggestions(menu, m_view);
    for (const char *id : {"edit.cut", "edit.copy", "edit.paste"}) menu.addAction(act(QString::fromLatin1(id)));
    // The ways to paste: with the source's formatting, merged into the text round it, or as text only.
    QMenu *paste = menu.addMenu(tr("Paste Options"));
    for (const char *id : {"edit.paste", "edit.pasteMerge", "edit.pasteText"}) paste->addAction(act(QString::fromLatin1(id)));
    paste->addSeparator();
    for (const char *id : {"edit.pasteListContinue", "edit.pasteListNew", "edit.pasteListMerge"}) paste->addAction(act(QString::fromLatin1(id)));
    paste->addSeparator();
    for (const char *id : {"edit.pasteTable", "edit.pasteTableNest", "edit.pasteTableMerge", "edit.pasteTableRows", "edit.pasteTableColumns", "edit.pasteTableOverwrite", "edit.pasteTablePicture"}) paste->addAction(act(QString::fromLatin1(id)));
    menu.addSeparator();
    menu.addAction(act("fmt.fontDialog"));
    menu.addAction(act("para.dialog"));
    // In a frame: the window for its settings.
    if (m_doc && m_view->cursor().document() == m_doc->story() && !write::frameOf(*m_doc, m_view->cursor().block()).raw.isEmpty()) menu.addAction(act("para.frame"));
    QMenu *lists = menu.addMenu(tr("Bullets and Numbering"));
    lists->addAction(act("para.bullets"));
    lists->addAction(act("para.numbers"));
    lists->addAction(act("list.selectNumbers"));
    menu.addAction(act("edit.selectAll"));
    addLinkFieldNoteContextMenu(menu);
    // On a picture: how the text goes round it, and its alt text.
    if (m_view->selectedPictureForCommands() >= 0) addPictureContextMenu(menu);
    // In a table: its rows and columns, merging, lines, size, and properties.
    if (cursorInTable()) addTableContextMenu(menu);
    addReviewContextMenu(menu);
}

// ---- keeping the controls in step with the text

void WriteWindow::refreshUi()
{
    updateStatus();
    refreshReviewUi();
    const bool has = m_doc != nullptr;
    if (m_styles && m_stylesDock->isVisible()) m_styles->refresh();
    if (m_inspector && !m_inspectorDock->isHidden()) refreshStyleInspector();
    refreshStyleGallery();
    Gallery::refreshChanged(m_ribbon);
    for (QAction *a : m_actions) {
        const QString id = a->objectName();
        if (id.startsWith(QLatin1String("fmt.")) || id.startsWith(QLatin1String("para.")) || id.startsWith(QLatin1String("ls.")) || id.startsWith(QLatin1String("layout.")) ||
            id.startsWith(QLatin1String("insert.")) || id.startsWith(QLatin1String("refs.")) || id.startsWith(QLatin1String("style.")) || id == QLatin1String("edit.formatPainter") || id == QLatin1String("edit.copyFormat") ||
            id == QLatin1String("edit.pasteFormat") || id == QLatin1String("edit.goTo"))
            a->setEnabled(has);
    }
    act(QStringLiteral("edit.selectSimilar"))->setEnabled(has && m_doc->story()->characterCount() > 1);
    if (!has) {
        updateRepeatActions();
        for (const char *id : {"refs.updateTable", "refs.removeTable", "refs.nextFootnote", "refs.previousFootnote", "refs.showNotes", "refs.nextEndnote", "refs.previousEndnote", "fields.update", "fields.unlink", "fields.lock", "fields.unlock", "fields.toggleCode", "fields.toggleAllCodes"}) act(QString::fromLatin1(id))->setEnabled(false);
        refreshTableUi();
        refreshPictureUi();
        refreshMailUi();
        refreshInsertUi();
        refreshControlUi();
        refreshLayoutUi();
        refreshViewUi();
        return;
    }
    QTextCursor &c = m_view->cursor();
    {   // (a box being typed in has its own history, which Undo and Redo use first)
        const ShapeTextEdit *typing = m_view->shapeEditor();
        act("edit.undo")->setEnabled(m_doc->canUndo() || (typing && typing->document()->isUndoAvailable()));
        act("edit.redo")->setEnabled(m_doc->canRedo() || (typing && typing->document()->isRedoAvailable()));
    }
    act(QStringLiteral("fmt.stopHighlighting"))->setEnabled(m_highlighting);
    m_repeat->setRedoAvailable(m_doc->canRedo());
    updateRepeatActions();
    for (const char *id : {"edit.cut", "edit.copy"}) act(QString::fromLatin1(id))->setEnabled(c.hasSelection());
    act(QStringLiteral("list.selectNumbers"))->setEnabled(!c.hasSelection() && (c.document() == m_doc->story() || (c.document() && m_doc->isSideStory(c.document()))) && c.block().textList() && c.block().blockFormat().hasProperty(write::prop::NumId) && !m_view->readOnly());
    // The look of the selection (of its start, when it is long): checked when all of it has it.
    const bool shortSelection = c.selectionEnd() - c.selectionStart() < 20000;
    auto all = [&](const std::function<bool(const QTextCharFormat &)> &test) {
        if (m_view->numbersPicked()) return test(write::numbersLook(*m_doc));   // (the numbers picked out are what the boxes show)
        return shortSelection ? write::allSelected(c, test) : test(c.charFormat());
    };
    act("fmt.bold")->setChecked(all([](const QTextCharFormat &f) { return f.fontWeight() >= QFont::DemiBold; }));
    act("fmt.italic")->setChecked(all([](const QTextCharFormat &f) { return f.fontItalic(); }));
    act("fmt.underline")->setChecked(all([](const QTextCharFormat &f) { return f.underlineStyle() != QTextCharFormat::NoUnderline; }));
    act("fmt.strike")->setChecked(all([](const QTextCharFormat &f) { return f.fontStrikeOut(); }));
    act("fmt.subscript")->setChecked(all([](const QTextCharFormat &f) { return f.verticalAlignment() == QTextCharFormat::AlignSubScript; }));
    act("fmt.charBorder")->setChecked(all([](const QTextCharFormat &f) { return f.hasProperty(tp::RunBorder); }));
    act("fmt.superscript")->setChecked(all([](const QTextCharFormat &f) { return f.verticalAlignment() == QTextCharFormat::AlignSuperScript; }));
    const QTextBlock block = c.block();
    const Qt::Alignment al = block.blockFormat().alignment() & Qt::AlignHorizontal_Mask;
    act("fmt.alignLeft")->setChecked(al == Qt::AlignLeft || al == 0 || al == Qt::AlignLeading);
    act("fmt.alignCenter")->setChecked(al == Qt::AlignHCenter);
    act("fmt.alignRight")->setChecked(al == Qt::AlignRight || al == Qt::AlignTrailing);
    act("fmt.justify")->setChecked(al == Qt::AlignJustify);
    const write::ListKind kind = write::listKindOf(*m_doc, block);
    act("para.bullets")->setChecked(kind == write::ListKind::Bullets);
    act("para.numbers")->setChecked(kind == write::ListKind::Numbers);
    // (It sets the number of a numbered item: of one of the ranges, with several selected.)
    act("list.setValue")->setEnabled(kind == write::ListKind::Numbers
                                     || (m_view->hasMoreRanges() && !m_view->everyRange([this](const QTextCursor &r) { return write::listKindOf(*m_doc, write::selectedBlocks(r).first()) != write::ListKind::Numbers; })));

    // The font and size boxes, and the colors the pickers offer.
    QTextCharFormat cf = c.charFormat();
    if (write::isAtom(cf) || cf.fontPointSize() <= 0) cf = block.charFormat();
    if (m_view->numbersPicked()) cf = write::numbersLook(*m_doc);   // (the numbers picked out are what the boxes show)
    const FontScheme &fonts = m_doc->flow().env.fonts;
    QString family;
    if (cf.hasProperty(QTextFormat::FontFamilies) && !cf.fontFamilies().toStringList().isEmpty()) family = cf.fontFamilies().toStringList().first();
    else family = cf.stringProperty(tp::ThemeFont) == QLatin1String("major") ? fonts.heading : fonts.body;
    for (FontCombo *f : m_fontCombos) {
        f->setSchemeFonts(fonts.heading, fonts.body);
        f->setCurrentFamily(family);
    }
    for (SizeCombo *s : m_sizeCombos) s->setSize(cf.fontPointSize() > 0 ? cf.fontPointSize() : 11);
    for (ColorButton *b : m_colorButtons) b->setScheme(m_fontColorButtons.contains(b) ? fontColorScheme() : m_doc->flow().env.colors);
    if (m_view->shapeEditor() && !m_view->numbersPicked()) reflectShapeEditor();   // (what the words being typed in a shape have, not the body's)

    // Page setup of the section the caret is in.
    const int section = m_view->cursorSection();
    const flow::Section s = m_doc->flow().section(section);
    act("layout.portrait")->setChecked(s.orientation == flow::Section::Orientation::Portrait);
    act("layout.landscape")->setChecked(s.orientation == flow::Section::Orientation::Landscape);
    for (int n = 1; n <= 3; ++n) act(QStringLiteral("layout.columns.%1").arg(n))->setChecked(s.columns == n);
    for (const char *id : {"letter", "legal", "executive", "a3", "a4", "a5", "b5", "envelope10", "envelopeMonarch", "envelopeDL", "envelopeC5"}) {
        QAction *a = act(QStringLiteral("layout.size.") + QLatin1String(id));
        const QSizeF paper = s.paper;
        // (Each size by its paper, to a point.)
        static const QHash<QString, QSizeF> sizes = {{"letter", QSizeF(612, 792)}, {"legal", QSizeF(612, 1008)}, {"executive", QSizeF(522, 756)}, {"a3", QSizeF(841.9, 1190.55)},
                                                     {"a4", QSizeF(595.3, 841.9)}, {"a5", QSizeF(419.55, 595.3)}, {"b5", QSizeF(498.95, 708.75)},
                                                     {"envelope10", QSizeF(297, 684)}, {"envelopeMonarch", QSizeF(279, 540)}, {"envelopeDL", QSizeF(311.81, 623.62)}, {"envelopeC5", QSizeF(459.21, 649.13)}};
        const QSizeF want = sizes.value(QString::fromLatin1(id));
        a->setChecked(std::abs(paper.width() - want.width()) < 2 && std::abs(paper.height() - want.height()) < 2);
    }
    m_updatingFields = true;
    if (m_indentFields.size() >= 4) {
        const QTextBlockFormat bf = block.blockFormat();
        m_indentFields[0]->setPoints(bf.leftMargin());
        m_indentFields[1]->setPoints(bf.rightMargin());
        m_indentFields[2]->setPoints(bf.topMargin());
        m_indentFields[3]->setPoints(bf.bottomMargin());
    }
    m_updatingFields = false;
    // The Header & Footer tab: its options for the section and the slot being edited.
    {
        const bool editing = m_view->inHeaderFooter();
        const write::PageView::HeaderFooterEdit &e = m_view->headerFooterEdit();
        for (const char *id : {"hf.close", "hf.pageNumber", "hf.pageNumberFormat", "hf.alignmentTab", "hf.dateTime", "hf.field", "hf.removeHeader", "hf.removeFooter", "hf.differentFirst", "hf.differentOddEven", "hf.showDocumentText"}) act(QString::fromLatin1(id))->setEnabled(editing);
        if (m_pageNumbersDoc != m_doc.get() || m_pageNumbersEpoch != m_doc->headerEpoch()) {
            m_pageNumbersMarked = write::hasPageNumbers(*m_doc);
            m_pageNumbersDoc = m_doc.get();
            m_pageNumbersEpoch = m_doc->headerEpoch();
        }
        act(QStringLiteral("pn.remove"))->setEnabled(m_pageNumbersMarked);
        // (A header, a footer, or a note takes no break of a page or a section.)
        if (editing || m_view->inNote())
            for (const char *id : {"insert.pageBreak", "layout.sectionBreak"}) act(QString::fromLatin1(id))->setEnabled(false);
        // (And no note.)
        const bool inNoteWords = write::inEndnoteWords(c);
        const bool noteAllowed = !editing && !m_view->inNote() && !inNoteWords;
        // (A document with the most notes it holds: the commands are off, and the status bar says why.)
        const bool footnoteRoom = !noteAllowed || m_doc->roomForFootnote(), endnoteRoom = !noteAllowed || m_doc->roomForEndnote();
        const QString full = tr("This document has the most notes JeffWrite can hold (%1), so no more can be added.").arg(QLocale().toString(write::kMostNoteStories));
        // (The commands for the fields have a field to work on: one the caret is in, or the selection takes in; Alt+F9, a field in the text.)
        {
            const bool inText = !editing && !m_view->inNote();
            const write::FieldsNear near = inText ? write::fieldsNearSelection(m_doc->story(), c) : write::FieldsNear();
            act("fields.unlink")->setEnabled(near.any);
            act("fields.toggleCode")->setEnabled(near.any);
            act("refs.updateTable")->setEnabled(near.toc);
            act("refs.removeTable")->setEnabled(near.toc);
            act("refs.updateIndex")->setEnabled(near.index);
            act("refs.updateAuthorities")->setEnabled(near.authorities);
            for (const char *id : {"refs.tocAutomatic1", "refs.tocAutomatic2", "refs.tocManual", "refs.addText.none", "refs.addText.1", "refs.addText.2", "refs.addText.3", "refs.markTocEntry", "refs.insertCaption",
                                   "refs.tableOfFigures", "refs.insertCitation", "refs.bibliography.bibliography", "refs.bibliography.references", "refs.bibliography.worksCited", "refs.markEntry", "refs.insertIndex",
                                   "refs.markCitation", "refs.insertAuthorities"})
                act(QString::fromLatin1(id))->setEnabled(inText);
            // (The ones that make paragraphs of their own put them in the text, not between the words of a note.)
            if (inNoteWords)
                for (const char *id : {"refs.tocAutomatic1", "refs.tocAutomatic2", "refs.tocManual", "refs.insertCaption", "refs.tableOfFigures", "refs.bibliography.bibliography", "refs.bibliography.references",
                                       "refs.bibliography.worksCited", "refs.insertIndex", "refs.insertAuthorities"})
                    act(QString::fromLatin1(id))->setEnabled(false);
            act("fields.lock")->setEnabled(near.unlocked);
            act("fields.unlock")->setEnabled(near.locked);
            act("fields.toggleAllCodes")->setEnabled(inText && m_doc->mayHaveFields());
            // (In a header or a footer it has a field to work on: one the caret is in, or the selection takes in.)
            act("fields.update")->setEnabled(inText ? m_doc->mayHaveFields() : m_view->inHeaderFooter() && !m_view->inNote() && write::fieldsNearSelection(c.document(), c).any);
            // (Next and Previous Footnote and Endnote have a note to go to in that direction.)
            const int here = c.position();
            act("refs.nextFootnote")->setEnabled(inText && write::nextNoteReference(*m_doc, here, true, false) >= 0);
            act("refs.previousFootnote")->setEnabled(inText && write::nextNoteReference(*m_doc, here, false, false) >= 0);
            act("refs.showNotes")->setEnabled(m_view->inNote() || m_view->inEndnote() || (inText && (write::nextNoteReference(*m_doc, here, true, false) >= 0 || write::nextNoteReference(*m_doc, here, false, false) >= 0 || write::nextNoteReference(*m_doc, here, true, true) >= 0 || write::nextNoteReference(*m_doc, here, false, true) >= 0)));
            act("refs.nextEndnote")->setEnabled(inText && write::nextNoteReference(*m_doc, here, true, true) >= 0);
            act("refs.previousEndnote")->setEnabled(inText && write::nextNoteReference(*m_doc, here, false, true) >= 0);
        }
        act("refs.footnote")->setEnabled(noteAllowed && footnoteRoom);
        act("refs.endnote")->setEnabled(noteAllowed && endnoteRoom);
        act("refs.footnote")->setStatusTip(jp::plainToolTip(footnoteRoom ? QString() : full));
        act("refs.endnote")->setStatusTip(jp::plainToolTip(endnoteRoom ? QString() : full));
        act("refs.footnote")->setToolTip(jp::plainToolTip(footnoteRoom ? QString() : full));
        act("refs.endnote")->setToolTip(jp::plainToolTip(endnoteRoom ? QString() : full));
        if (!footnoteRoom || !endnoteRoom) {
            if (!m_noteLimitShown) statusBar()->showMessage(full, 8000);
            m_noteLimitShown = true;
        } else {
            m_noteLimitShown = false;
        }
        act("hf.differentFirst")->setChecked(editing && m_doc->differentFirstPage(e.section));
        act("hf.differentOddEven")->setChecked(m_doc->differentOddEven());
        act("hf.previousSection")->setEnabled(editing && e.section > 0);
        act("hf.nextSection")->setEnabled(editing && e.section < m_doc->sectionCount() - 1);
        act("hf.goToHeader")->setEnabled(editing && e.footer);
        act("hf.goToFooter")->setEnabled(editing && !e.footer);
        act("hf.linkPrevious")->setEnabled(editing && e.section > 0);
        act("hf.linkPrevious")->setChecked(editing && m_doc->linkedToPrevious(e.section, e.footer, e.slot));
        if (editing && m_hfFields.size() >= 2) {
            const office::wml::SectionProps sp = m_doc->sectionProps(e.section);
            m_updatingFields = true;
            m_hfFields[0]->setPoints(sp.header / 20.0);
            m_hfFields[1]->setPoints(sp.footer / 20.0);
            m_updatingFields = false;
        }
    }
    refreshTableUi();
    refreshPictureUi();
    refreshMailUi();
    refreshInsertUi();
    refreshControlUi();
    refreshLayoutUi();
    refreshViewUi();
}

void WriteWindow::updateStatus()
{
    if (!m_pageLabel) return;
    const int pages = m_view->pageCount();
    const QString total = m_view->pagesComplete() ? QString::number(pages) : QStringLiteral("%1+").arg(pages);
    m_pageLabel->setText(tr("Page %1 of %2").arg(m_doc ? m_view->currentPage() + 1 : 0).arg(total));
    if (m_sectionLabel) {
        const bool several = m_doc && m_doc->sectionCount() > 1;
        m_sectionLabel->setVisible(several);
        if (several) m_sectionLabel->setText(tr("Section %1").arg(m_view->cursorSection() + 1));
    }
    updateLanguage();
    updateCaretPlace();
    if (m_doc && !m_wordTimer.isActive()) m_wordTimer.start();
}

// The words, counted after typing has paused (a very long document is not counted: its count would hold up the typing).
void WriteWindow::updateWords()
{
    if (!m_wordLabel) return;
    if (!m_doc || m_doc->story()->characterCount() > 400000) {
        m_wordLabel->clear();
        return;
    }
    // (Text that is hidden is not counted: what a tracked change deleted is hidden in every view.)
    QString text;
    for (QTextBlock b = m_doc->story()->begin(); b.isValid(); b = b.next()) {
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it)
            if (!it.fragment().charFormat().boolProperty(tp::HiddenText)) text += it.fragment().text();
        text += QLatin1Char('\n');
    }
    text.remove(QChar::ObjectReplacementCharacter);
    int words = 0;
    bool in = false;
    for (const QChar c : std::as_const(text)) {
        const bool space = c.isSpace();
        if (!space && !in) ++words;
        in = !space;
    }
    // With words selected: "12 of 340 words".
    const QTextCursor sel = m_view->cursor();
    if (sel.hasSelection() && sel.document() == m_doc->story()) {
        const int selected = write::countWordsIn(sel.document(), sel.selectionStart(), sel.selectionEnd(), false).words;
        if (selected > 0) {
            m_wordLabel->setText(tr("%1 of %n word(s)", nullptr, words).arg(selected));
            return;
        }
    }
    m_wordLabel->setText(tr("%n word(s)", nullptr, words));
}

// ---- the File screen

void WriteWindow::showFileScreen(const QString &page)
{
    endSheetEdit();   // (Print, its preview, and every export are made from the document: a worksheet being edited is in it first)
    m_view->setFocus();
    m_fileScreen->setGeometry(rect());
    m_fileScreen->showPage(page.isEmpty() ? QStringLiteral("open") : page);
    m_fileScreen->show();
    m_fileScreen->raise();
    m_fileScreen->setFocus();
    qApp->installEventFilter(this);
}

FileScreen *WriteWindow::fileScreen() const { return m_fileScreen; }

QStringList WriteWindow::optionsPageTitles() const
{
    return {QCoreApplication::translate("Dialogs", "Save"), QCoreApplication::translate("Dialogs", "Display"), QCoreApplication::translate("Dialogs", "Advanced")};
}

void WriteWindow::hideFileScreen()
{
    if (!m_fileScreen->isVisible()) return;
    qApp->removeEventFilter(this);
    m_fileScreen->hide();
    m_view->setFocus();
}

void WriteWindow::resizeEvent(QResizeEvent *e)
{
    AppWindow::resizeEvent(e);
    if (m_fileScreen) m_fileScreen->setGeometry(rect());
}

bool WriteWindow::eventFilter(QObject *o, QEvent *e)
{
    // A double click on the Copy Formatting button keeps it on; Esc turns it off.
    if (e->type() == QEvent::MouseButtonDblClick) {
        auto *button = qobject_cast<QToolButton *>(o);
        if (button && button->defaultAction() && button->defaultAction() == act(QStringLiteral("edit.formatPainter")) && button->window() == this) {
            setPainterMode(PainterMode::Locked);
            return true;
        }
    }
    if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape && m_painter != PainterMode::Off) {
        auto *w = qobject_cast<QWidget *>(o);
        if (w && w->window() == this) {
            setPainterMode(PainterMode::Off);
            return true;
        }
    }
    // Esc stops highlighting with the pointer.
    if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape && m_highlighting) {
        auto *w = qobject_cast<QWidget *>(o);
        if (w && w->window() == this) {
            stopHighlighting();
            return true;
        }
    }
    // Read Mode: the arrow keys and Page Up and Page Down turn the pages (nothing is typed).
    if (m_readMode && e->type() == QEvent::KeyPress && o == m_view) {
        const auto *k = static_cast<QKeyEvent *>(e);
        if (k->modifiers() == Qt::NoModifier || k->modifiers() == Qt::KeypadModifier) {
            const int key = k->key();
            if (key == Qt::Key_Left || key == Qt::Key_PageUp || key == Qt::Key_Right || key == Qt::Key_PageDown) {
                readPage(key == Qt::Key_Left || key == Qt::Key_PageUp ? -1 : 1);
                return true;
            }
        }
    }
    // Escape leaves Focus mode.
    if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape && m_focusMode) {
        auto *w = qobject_cast<QWidget *>(o);
        if (w && w->window() == this) {
            setFocusMode(false);
            return true;
        }
    }
    // Escape closes the File screen from anywhere in the window.
    if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape && m_fileScreen->isVisible()) {
        auto *w = qobject_cast<QWidget *>(o);
        if (w && w->window() == this) {
            hideFileScreen();
            return true;
        }
    }
    return AppWindow::eventFilter(o, e);
}

bool WriteWindow::maybeSave()
{
    endSheetEdit();   // (a worksheet being edited on the page is put in the document first, so that it is asked about and saved)
    if (!isModified()) return true;
    const QMessageBox::StandardButton answer = jp::askSaveChanges(this, displayName());
    if (answer == QMessageBox::Save) return save();
    if (answer != QMessageBox::Discard) return false;
    dropRecoveryCopy();
    return true;
}

void WriteWindow::dragEnterEvent(QDragEnterEvent *e)
{
    if (!write::PageView::documentFilesIn(e->mimeData()).isEmpty()) e->acceptProposedAction();
    else e->ignore();
}

void WriteWindow::dropEvent(QDropEvent *e)
{
    const QStringList paths = write::PageView::documentFilesIn(e->mimeData());
    if (paths.isEmpty()) {
        e->ignore();
        return;
    }
    e->acceptProposedAction();
    openDropped(paths);
}

void WriteWindow::openDropped(const QStringList &paths)
{
    // (After the drop is over: opening can show a message, which must not run inside the drag.)
    QTimer::singleShot(0, this, [this, paths] {
        for (const QString &p : paths) openFile(p);
    });
}

void WriteWindow::closeEvent(QCloseEvent *e)
{
    if (!maybeSave()) {
        e->ignore();
        return;
    }
    stopHighlighting();
    setPainterMode(PainterMode::Off);
    rememberPlace();
    if (m_view) m_view->cancelMerge();
    e->accept();
}

} // namespace jp
