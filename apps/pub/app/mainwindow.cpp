#include "core/fonts.h"
#include "core/chartobject.h"
#include "app/printerpapers.h"
#include <QScopeGuard>
#include "app/objectmenu.h"
#include "app/commandsearch.h"
#include "app/uistyle.h"
#include "app/keymap.h"
#include "app/textoptions.h"
#include "app/sidepanes.h"
#include "app/ribboncustom.h"
#include "app/mainwindow.h"
#include "app/pagesheetvisit.h"
#include "app/objects.h"
#include "app/worksheetgrid.h"
#include "core/pageobject.h"
#include "canvas/editorminitoolbar.h"
#include "app/picturetools.h"
#include "core/comments.h"
#include "core/version.h"
#include "core/startuptrace.h"
#include "templates/changetemplate.h"
#include "app/help.h"
#include "app/lossywarning.h"
#include "app/recovery.h"
#include "app/keytips.h"
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QLineEdit>
#include <QLocale>
#include <QDateTime>
#include <QCheckBox>
#include <QRadioButton>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QSpinBox>

#include "io/importers.h"
#include "io/pdfspots.h"
#include "app/pdfprotection.h"
#include "io/crypto.h"
#include "office/embeddedfonts.h"
#include "office/officecrypt.h"
#include "app/passworddialogs.h"
#include "io/pdfx.h"
#include "app/appfuncs.h"
#include "app/backstage.h"
#include "app/dialogs.h"
#include "app/icons.h"
#include "app/pagespane.h"
#include "app/proofingdialogs.h"
#include "app/ribbon.h"
#include "app/ribbonbuilder.h"
#include "app/privacy.h"
#include "app/settings.h"
#include "app/equationdialog.h"
#include "app/equationtab.h"
#include "app/equationedit.h"
#include "wml/wmlmathedit.h"
#include "app/taskpane.h"
#include "app/telemetry.h"
#include "app/widgets.h"
#include "render/svgexport.h"
#include "io/epub.h"
#include "canvas/canvas.h"
#include "io/jpubfile.h"
#include "io/pubimport.h"
#include "render/metafile.h"
#include "render/pdfpage.h"
#include "app/grayboxes.h"
#include "text/storyio.h"
#include "text/textprops.h"

#include <QAction>
#include <QApplication>
#include <QPushButton>
#include <QSet>
#include <QTextBlock>
#include <QFontDatabase>
#include <QFileOpenEvent>
#include <QUrl>
#include <QGuiApplication>
#include <QDesktopServices>
#include <QSaveFile>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QVBoxLayout>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QShortcut>
#include <QDialog>
#include <QPainter>
#include <QPdfWriter>
#include <QUuid>
#include "io/pdfbookmarks.h"
#include "io/pdftags.h"
#include "io/pdftransparency.h"
#include "render/pagetags.h"
#include <QPrintDialog>
#include "app/filedialogs.h"
#include "app/filetasks.h"
#include "office/package.h"
#include "office/repair.h"
#include <QPrinter>
#include <QSlider>
#include <QSplitter>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QToolButton>
#include <QBuffer>
#include <QColorSpace>
#include <QCryptographicHash>
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPdfOutputIntent>
#include <QProgressDialog>
#include "app/plaintext.h"
#include "app/trust.h"
#include "text/textengine.h"

namespace jp {

MainWindow::MainWindow(QWidget *parent) : AppWindow(parent)
{
    // (every color button of the window offers the colors of the publication shown, whichever it is and however they change)
    ColorButton::setSchemeSource(this, [this] { return m_ed && m_ed->doc() ? m_ed->doc()->colors : builtinColorSchemes().first(); });
    setWindowIcon(drawnIcon([](QPainter *p, const QRectF &r) {
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(0x9E, 0x1F, 0x63));
        p->drawRoundedRect(r.adjusted(1, 1, -1, -1), r.width() * 0.18, r.width() * 0.18);
        const QColor dots[4] = {QColor(0, 163, 224), QColor(229, 0, 126), QColor(255, 212, 0), QColor(255, 255, 255)};
        for (int i = 0; i < 4; ++i) {
            p->setBrush(dots[i]);
            p->drawEllipse(QPointF(r.left() + r.width() * (0.3 + 0.4 * (i % 2)), r.top() + r.height() * (0.3 + 0.4 * (i / 2))), r.width() * 0.12, r.width() * 0.12);
        }
    }));
    m_ed = new Editor(this);
    // The color drop-downs offer this publication's spot colors.
    setSpotColorSource([ed = QPointer<Editor>(m_ed)] {
        QVector<QPair<QString, QColor>> out;
        if (!ed || !ed->doc() || !ed->doc()->print.usesSpots()) return out;
        const PrintInfo &pi = ed->doc()->print;
        for (int i = 0; i < pi.spotColors.size(); ++i) out << qMakePair(pi.spotName(i), pi.spotColors[i]);
        return out;
    });
    m_canvas = new Canvas(m_ed, this);
    m_ribbon = new Ribbon(this);
    m_pages = new PagesPane(m_ed, this);
    m_task = new TaskPane(this);
    m_task->hide();

    setMenuWidget(m_ribbon);
    m_split = new QSplitter(Qt::Horizontal, this);
    m_split->addWidget(m_pages);
    m_split->addWidget(m_canvas);
    m_split->addWidget(m_task);
    m_split->setStretchFactor(1, 1);
    m_split->setCollapsible(1, false);
    m_split->setSizes({150, 900, 280});
    setCentralWidget(m_split);

    createActions();
    createChartActions();
    startupMark("win: before ribbon");
    buildRibbon();
    startupMark("win: ribbon built");
    // The mini toolbar by words selected with the mouse: the ribbon's own commands, on the text being typed in.
    {
        auto target = std::make_unique<FunctionMiniTarget>();
        target->actionFor = [this](MiniTarget::Command c) {
            using C = MiniTarget::Command;
            switch (c) {
            case C::Bold: return act("fmt.bold");
            case C::Italic: return act("fmt.italic");
            case C::Underline: return act("fmt.underline");
            case C::Shrink: return act("fmt.shrink");
            case C::Grow: return act("fmt.grow");
            case C::AlignLeft: return act("para.left");
            case C::AlignCenter: return act("para.center");
            case C::AlignRight: return act("para.right");
            case C::Bullets: return act("para.bullets");
            case C::Numbering: return act("para.numbers");
            }
            return static_cast<QAction *>(nullptr);
        };
        target->setFont = [this](const QString &f) {
            m_ed->setFontFamily(f);
            m_canvas->setFocus();
        };
        target->setColor = [this](const ColorRef &c) {
            m_ed->setTextColor(c);
            m_canvas->setFocus();
        };
        auto *tints = new QAction(tr("Tints…"), this);
        connect(tints, &QAction::triggered, this, [this] { tintsDialog(this, m_ed, [this](const ColorRef &c) { m_ed->setTextColor(c); }); });
        target->extras = {tints};
        auto *mini = new EditorMiniToolbar(m_canvas, std::move(target), [this] { return isReadOnly(); }, [this] { refreshUi(); });
        m_fontCombos << mini->bar()->fontBox();
        m_colorButtons << mini->bar()->colorButton();
    }
    KeyMap::apply(this);   // (the keys the person chose in Options > Customize)
    RibbonCustom::apply(this);   // (and the tabs and groups the person shows, hides, and adds)
    makeOvertypeIndicator(m_ed, statusBar());   // (the first at the right of the bar, before the buttons)
    buildStatusBar();
    describeForScreenReaders(m_split);   // the pages, the page, and the panes
    describeForScreenReaders(statusBar());

    m_backstage = new Backstage(this);
    m_backstage->hide();
    connect(m_backstage, &Backstage::closeRequested, this, &MainWindow::hideBackstage);
    m_keyTips = new KeyTips(this, m_ribbon, [this] { showBackstage(); });
    connect(m_ribbon, &Ribbon::fileClicked, this, [this] { showBackstage(); });
    connect(m_ribbon, &Ribbon::helpClicked, this, [this] { act(QStringLiteral("help.show"))->trigger(); });
    connect(m_ribbon, &Ribbon::leaveRequested, this, [this] { m_canvas->setFocus(Qt::OtherFocusReason); });
    new CommandSearchBox(this, QStringLiteral(":/cmdsearch.json"));
    // F6 and Shift+F6 move the keyboard between the window's parts: the
    // ribbon, the page thumbnails, and the page.
    auto cycle = [this](int dir) {
        QWidget *f = QApplication::focusWidget();
        int at = m_ribbon->isAncestorOf(f) ? 0 : (f == m_pages || m_pages->isAncestorOf(f)) ? 1 : 2;
        int next = (at + dir + 3) % 3;
        if (next == 1 && !m_pages->isVisible()) next = (next + dir + 3) % 3;
        if (next == 0) m_ribbon->focusCurrentTab();
        else if (next == 1) m_pages->setFocus(Qt::TabFocusReason);
        else m_canvas->setFocus(Qt::TabFocusReason);
    };
    auto *f6 = new QShortcut(QKeySequence(Qt::Key_F6), this);
    connect(f6, &QShortcut::activated, this, [cycle] { cycle(1); });
    auto *sf6 = new QShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F6), this);
    connect(sf6, &QShortcut::activated, this, [cycle] { cycle(-1); });
    connect(m_task, &TaskPane::closed, this, &MainWindow::hideTaskPane);

    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(30);
    connect(&m_refreshTimer, &QTimer::timeout, this, &MainWindow::refreshUi);
    auto queue = [this] { m_refreshTimer.start(); };
    connect(m_ed, &Editor::changed, this, queue);
    // (what a save would lose is worked out again after any change)
    connect(m_ed, &Editor::changed, this, [this] { m_lossCache.bump(); });
    connect(m_ed, &Editor::documentReplaced, this, [this] { m_lossCache.bump(); });
    connect(m_ed->undoStack(), &QUndoStack::indexChanged, this, [this] { m_lossCache.bump(); });
    connect(m_ed, &Editor::selectionChanged, this, [this, queue] { updateContextTabs(); queue(); });
    connect(m_ed, &Editor::textCursorChanged, this, queue);
    connect(m_ed, &Editor::pageChanged, this, [this, queue] { m_pages->refresh(); queue(); });
    connect(m_ed, &Editor::viewChanged, this, queue);
    connect(m_ed, &Editor::documentReplaced, this, [this] { m_pages->refresh(); updateTitle(); refreshUi(); });
    connect(m_ed, &Editor::modifiedChanged, this, &MainWindow::updateTitle);
    connect(m_ed, &Editor::status, this, [this](const QString &m) { statusBar()->showMessage(m, 6000); });
    connect(m_ed, &Editor::changed, m_pages, [this] { m_pages->refresh(true); });
    connect(m_canvas, &Canvas::contextMenuWanted, this, &MainWindow::contextMenu);
    connect(m_canvas, &Canvas::insertPictureWanted, this, [this](const QString &id) { insertPictureFromFile(id); });
    connect(m_canvas, &Canvas::editTextArtWanted, this, &MainWindow::editTextArt);
    connect(m_canvas, &Canvas::editEquationWanted, this, &MainWindow::editEquation);
    connect(m_canvas, &Canvas::editBarcodeWanted, this, [this] { barcodeDialog(this, m_ed); });
    connect(m_canvas, &Canvas::tabsDialogWanted, this, [this] { paragraphDialog(this, m_ed, 2); });
    connect(m_canvas, &Canvas::openFileWanted, this, [this](const QString &f) { if (maybeSave()) openFile(f); });
    connect(m_canvas, &Canvas::insertFilesWanted, this, [this](const QStringList &paths, const QPointF &at) { insertFiles(paths, at); });
    // A worksheet that is an object on the page (pasted from another app) is edited in place: a double click, or Enter with it selected.
    connect(m_canvas, &Canvas::pictureTabWanted, this, [this] {
        if (Item *one = m_ed->single(); one && editSheetObject(one->id)) return;
        if (RibbonTab *t = m_ribbon->tab("Picture Format")) m_ribbon->showTab(t);
    });
    connect(m_canvas, &Canvas::pictureActivated, this, [this](const QString &itemId) { editSheetObject(itemId); });
    connect(m_canvas, &Canvas::mouseMovedPage, this, [this](const QPointF &p) {
        m_posLabel->setText(positionText(p));
    });
    connect(m_canvas, &Canvas::zoomChanged, this, [this](double z) {
        m_zoomLabel->setText(QStringLiteral("%1%").arg(std::lround(z * 100)));
        const QSignalBlocker b(m_zoomSlider);
        m_zoomSlider->setValue(int(std::lround(std::log(z) / std::log(1.05))));
    });

    static quint64 s_windows = 0;
    m_serial = ++s_windows;
    recovery::followInterval(m_recoverTimer, this);
    connect(&m_recoverTimer, &QTimer::timeout, this, &MainWindow::autoRecover);
    m_recoverTimer.start();
    // A copy is only for work that isn't saved: it goes once the document
    // is saved, replaced, or closed.
    connect(m_ed, &Editor::documentReplaced, this, [this] {
        dropRecoveryCopy();
        m_recoveredFrom.clear();
        m_recovered = false;
        m_personalInfoRemoved = false;
    });
    connect(m_ed, &Editor::modifiedChanged, this, [this](bool modified) {
        if (!modified) dropRecoveryCopy();
    });

    // The size, place and state (maximized...) the last window had when it
    // closed; a window opened while another shows sits a little lower right.
    resize(1400, 900);
    const QByteArray geometry = Settings::get().value(QStringLiteral("ui/windowGeometry")).toByteArray();
    if (!geometry.isEmpty() && restoreGeometry(geometry))
        for (QWidget *w : QApplication::topLevelWidgets())
            if (w != this && w->inherits("jp::MainWindow") && w->isVisible()) {
                move(pos() + QPoint(32, 32));
                break;
            }
    updateTitle();
    m_pages->refresh();
    refreshUi();
    updateContextTabs();
    if (Settings::get().value(QStringLiteral("view/formatPane"), false).toBool()) showFormatPane(true);
    m_canvas->setFocus();
    qApp->installEventFilter(this);
}

MainWindow::~MainWindow()
{
    // Children (the editor, panes, the ribbon) are destroyed after this body,
    // when only the QWidget part of this window is left: a signal they send
    // while going (the undo stack emits cleanChanged as it is destroyed)
    // would call this window's slots on a half-destroyed object. Cut those
    // connections, and the application-wide event filter, while whole.
    qApp->removeEventFilter(this);
    for (QObject *child : findChildren<QObject *>()) child->disconnect(this);
}

QAction *MainWindow::act(const QString &id) const
{
    QAction *a = m_actions.value(id);
    if (!a) qWarning("JeffPub: unknown action %s", qPrintable(id));
    return a;
}

QAction *MainWindow::mk(const QString &id, const QString &text, const QString &iconName, const QKeySequence &key,
                        const std::function<void()> &fn, bool checkable)
{
    auto *a = new QAction(jp::menuText(text), this);
    a->setObjectName(id);   // the command's id (KeyTips, automation, tests)
    if (!iconName.isEmpty()) a->setIcon(icon(iconName));
    if (!key.isEmpty()) {
        a->setShortcut(key);
        a->setShortcutContext(Qt::WindowShortcut);
        a->setToolTip(jp::plainToolTip(tr("%1 (%2)").arg(jp::withoutMnemonic(text), key.toString(QKeySequence::NativeText))));
    }
    a->setCheckable(checkable);
    // Each command counts by its id for the usage statistics (when they're on).
    connect(a, &QAction::triggered, this, [this, fn, id] {
        if (m_ed->numbersLetGoBefore(id)) return;
        if (isReadOnly() && !commandAllowedReadOnly(id)) {
            refuseReadOnlyChange();
            return;
        }
        telemetry::count(id);
        fn();
    });
    addAction(a);
    m_actions.insert(id, a);
    KeyMap::applyLater(this, a);   // (a command made after the window is up takes its saved keys)
    return a;
}

void MainWindow::updateTitle()
{
    // Recovered work says so until it's saved; the publication's own title
    // (saved in it, and in its PDFs) stays as its author set it.
    const QString name = m_recovered && m_ed->filePath().isEmpty() ? tr("%1 (Recovered)").arg(m_ed->displayName()) : m_ed->displayName();
    setWindowTitle(tr("%1%2 - JeffPub").arg(name, m_ed->isModified() ? QStringLiteral("*") : QString()) + (isReadOnly() ? tr(" (Read-Only)") : QString()));
}

void MainWindow::resizeEvent(QResizeEvent *e)
{
    QMainWindow::resizeEvent(e);
    if (m_backstage) m_backstage->setGeometry(rect());
}

bool MainWindow::eventFilter(QObject *o, QEvent *e)
{
    // Insert, in the publication's text: overtype mode on and off (when Options lets the key do it).
    if (e->type() == QEvent::KeyPress && o == m_canvas && m_ed->handleInsertKey(static_cast<QKeyEvent *>(e))) return true;
    // Escape closes the backstage from anywhere.
    if (e->type() == QEvent::KeyPress && m_backstage && m_backstage->isVisible()) {
        auto *ke = static_cast<QKeyEvent *>(e);
        if (ke->key() == Qt::Key_Escape) { hideBackstage(); return true; }
    }
    // Escape leaves Full Screen, unless the canvas has something to put away first.
    if (e->type() == QEvent::KeyPress && isFullScreen()) {
        const bool canvasWants = m_ed->isEditingText() || !m_ed->selection().isEmpty() || m_ed->tool() != Tool::Select || !m_ed->cropItem.isEmpty() || !m_ed->pointsItem.isEmpty() || !m_ed->wrapItem.isEmpty()
                                 || m_ed->hasCellBlock() || (m_keyTips && m_keyTips->level() != KeyTips::Off);
        if (escapeLeavesFullScreen(o, e, canvasWants)) return true;
    }
    // F1 in one of this window's dialogs: help on that dialog. (The window's
    // own F1 is a command, which a dialog holding the window keeps from it.)
    if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->matches(QKeySequence::HelpContents)) {
        auto *w = qobject_cast<QWidget *>(o);
        QWidget *dlg = w ? w->window() : nullptr;
        if (dlg && dlg != this && qobject_cast<QDialog *>(dlg) && !qobject_cast<HelpWindow *>(dlg)) {
            bool ours = false;
            for (QWidget *p = dlg->parentWidget(); p; p = p->parentWidget()) ours |= p == this;
            if (ours) {
                QString title = dlg->windowTitle();
                title.remove(QStringLiteral(" - JeffPub"));
                QString topic = help::contextTopic(QStringLiteral("dialog:") + title);
                if (topic.isEmpty()) topic = help::searchTopics(title).value(0);
                showHelpOver(dlg, topic);
                return true;
            }
        }
    }
    return QMainWindow::eventFilter(o, e);
}

void MainWindow::settingsChanged()
{
    const int ms = std::max(1, Settings::get().autoRecoverMinutes()) * 60 * 1000;
    if (m_recoverTimer.interval() != ms) m_recoverTimer.start(ms);
    m_ed->syncOvertypeOption();
}

HelpView *MainWindow::helpView() const { return m_task->findChild<HelpView *>(); }

void MainWindow::showHelp(const QString &topicIn)
{
    const QString topic = topicIn.isEmpty() ? QStringLiteral("index") : topicIn;
    if (m_backstage->isVisible()) {
        showHelpOver(this, topic);
        return;
    }
    showTaskPane(QStringLiteral("help"));
    if (HelpView *v = helpView()) {
        v->showTopic(topic);
        v->focusTopic();
    }
}

HelpWindow *MainWindow::showHelpOver(QWidget *owner, const QString &topic)
{
    // One per owner, reused while it's open.
    auto *w = owner->findChild<HelpWindow *>(QString(), Qt::FindDirectChildrenOnly);
    if (!w) w = new HelpWindow(this, owner);
    w->view()->showTopic(topic.isEmpty() ? QStringLiteral("index") : topic);
    w->show();
    w->raise();
    w->activateWindow();
    w->view()->focusTopic();
    return w;
}

QString MainWindow::helpContext() const
{
    QWidget *f = QApplication::focusWidget();
    auto inside = [f](const QWidget *w) { return f && w && (f == w || w->isAncestorOf(f)); };
    QString key;
    if (m_backstage->isVisible()) key = QStringLiteral("file:") + m_backstage->currentPage();
    else if (inside(m_ribbon)) {
        for (int i = 0; i < m_ribbon->tabCount(); ++i)
            if (m_ribbon->tabPage(i) == m_ribbon->current()) key = QStringLiteral("tab:") + m_ribbon->tabName(i);
    } else if (inside(m_task) && m_task->isVisible()) key = QStringLiteral("pane:") + m_task->current();
    else if (inside(m_formatPane)) key = QStringLiteral("pane:format");
    else if (const Item *it = m_ed->single()) {
        // (a switch, not a list by number: a kind of object added later is a compiler warning here)
        const char *kind = "";
        switch (it->type()) {
        case ItemType::Text: kind = "text"; break;
        case ItemType::Picture: kind = "picture"; break;
        case ItemType::Shape: kind = "shape"; break;
        case ItemType::Line: kind = "line"; break;
        case ItemType::Table: kind = "table"; break;
        case ItemType::TextArt: kind = "textart"; break;
        case ItemType::Group: kind = "group"; break;
        case ItemType::Equation: kind = "equation"; break;
        }
        key = QStringLiteral("item:") + QLatin1String(kind);
    } else if (!m_ed->selection().isEmpty()) key = QStringLiteral("item:several");
    return key.isEmpty() ? QString() : help::contextTopic(key);
}

FileScreen *MainWindow::fileScreen() const { return m_backstage; }

QStringList MainWindow::optionsPageTitles() const
{
    return {QCoreApplication::translate("Dialogs", "Save"), QCoreApplication::translate("Dialogs", "Advanced")};
}

void MainWindow::showBackstage(const QString &page)
{
    m_ed->endTextEdit();
    m_backstage->setGeometry(rect());
    m_backstage->showPage(page.isEmpty() ? QStringLiteral("info") : page);
    m_backstage->show();
    m_backstage->raise();
    m_backstage->setFocus();
}

void MainWindow::beginStartScreen(const QString &page)
{
    m_backstage->holdThumbnails(true);
    m_ed->endTextEdit();
    m_backstage->setGeometry(rect());
    m_backstage->showPageFrame(page.isEmpty() ? QStringLiteral("info") : page);
    m_backstage->show();
    m_backstage->raise();
    m_backstage->setFocus();
}

void MainWindow::fillStartScreen() { m_backstage->makeCurrentPage(); }

void MainWindow::endStartScreen() { m_backstage->holdThumbnails(false); }

int MainWindow::backstageThumbnailCount() const { return m_backstage->thumbnailCount(); }

int MainWindow::backstageHeldThumbnailTicks() const { return m_backstage->heldThumbnailTicks(); }

void MainWindow::hideBackstage()
{
    m_backstage->hide();
    m_canvas->setFocus();
}

void MainWindow::showTaskPane(const QString &name)
{
    m_task->open(name);
    m_task->show();
    // (a window too narrow for the page and both panes keeps the one just opened)
    if (m_formatPane && m_formatPane->isVisibleTo(this) && !panesToShut(m_split, m_canvas, m_task, {m_formatPane}).isEmpty()) showFormatPane(false);
    QList<int> sz = m_split->sizes();
    const int at = m_split->indexOf(m_task);
    if (sz.value(at) < 200) {
        sz[at] = 300;
        m_split->setSizes(sz);
    }
    keepRoomForPage(m_split, m_canvas);
}

void MainWindow::showAccessibilityPane()
{
    if (!m_accessPane) m_accessPane = new PageAccessibilityPane(m_ed, false, {}, this);
    m_accessPane->recheck();
    m_accessPane->show();
    m_accessPane->raise();
}

void MainWindow::hideTaskPane() { m_task->hide(); }
QString MainWindow::currentTaskPane() const { return m_task->isVisible() ? m_task->current() : QString(); }

// ---------------- files ----------------
void MainWindow::newPublication(std::unique_ptr<Document> doc)
{
    crypto::wipe(m_filePassword);
    m_fileProtected = false;
    m_versions.reset();
    m_ed->setDocument(std::move(doc));
    hideBackstage();
}

MainWindow *MainWindow::changeTemplate(std::unique_ptr<Document> design, bool toNewWindow)
{
    ChangeReport report;
    MainWindow *target = this;
    if (toNewWindow) {
        target = new MainWindow();
        target->setAttribute(Qt::WA_DeleteOnClose);
        // (the content of a protected publication goes into the new window protected: its saves and recovery copies follow the password)
        target->m_fileProtected = m_fileProtected;
        target->m_filePassword = m_filePassword;
        target->m_ed->setDocument(applyDesign(*m_ed->doc(), std::move(design), &report));
        target->m_ed->markUnsaved();
        target->show();
    } else {
        applyTemplate(m_ed, std::move(design), &report);
    }
    hideBackstage();
    target->hideBackstage();
    const int extra = report.extraStories + report.extraPictures + report.extraObjects;
    QString said = extra ? tr("Moved your text and pictures into the new design. What had no place is in Extra Content.")
                         : tr("Moved your text and pictures into the new design.");
    // (Extra Content and the scratch area keep no workbooks)
    if (report.chartsLeftWorkbook > 0) said += QLatin1Char(' ') + Editor::workbooksLeftText(report.chartsLeftWorkbook);
    target->statusBar()->showMessage(said, 8000);
    if (extra) target->showTaskPane(QStringLiteral("extra"));
    return target;
}

void MainWindow::browseAndOpen(OpenHow how)
{
    if (how != OpenHow::NewWindow && !maybeSave()) return;
    const QString p = QFileDialog::getOpenFileName(this, openHowText(how), openFolder(),
                                                   tr("Publications (*.jpub *.pub)") + QStringLiteral(";;") + tr("JeffPub Publications (*.jpub)") + QStringLiteral(";;") + tr(".pub Publication Files (*.pub)") + QStringLiteral(";;") + tr("All Files (*)"));
    if (p.isEmpty()) return;
    Settings::get().setValue("dirs/open", QFileInfo(p).absolutePath());
    openFile(p, how);
}

void MainWindow::setReadOnly(bool on)
{
    AppWindow::setReadOnly(on);
    m_ed->setReadOnly(on);
    // The commands that change the document are turned off (and refused if something still runs one).
    for (const QString &id : actionIds())
        if (QAction *a = act(id); a && !commandAllowedReadOnly(id)) a->setEnabled(!on);
    // The Format pane is not shown for a publication open for reading only (its boxes change the page); the remembered open state is kept, and the pane comes back when the publication can be changed.
    if (on) {
        if (m_formatPane) m_formatPane->hide();
        if (QAction *a = act("obj.formatPane")) {
            const QSignalBlocker block(a);
            a->setChecked(false);
            a->setEnabled(true);   // (so the entry can say why it does nothing)
        }
    } else if (Settings::get().value(QStringLiteral("view/formatPane"), false).toBool() && !(m_formatPane && m_formatPane->isVisibleTo(this))) {
        showFormatPane(true);
    }
    updateCommentActions();
    updateTitle();
}

bool MainWindow::openFile(const QString &path, OpenHow how)
{
    if (how == OpenHow::NewWindow) {
        auto *w = new MainWindow();
        w->setAttribute(Qt::WA_DeleteOnClose);
        if (!w->openFile(path)) {
            delete w;
            return false;
        }
        w->show();
        hideBackstage();
        return true;
    }
    // A file kept in My Templates is the start of a new publication that has no file yet (Save asks for a name), never one to change.
    how = openHowForTemplate(path, how);
    // A file from the internet or another computer opens for reading first (Options > Security).
    bool heldBack = false;
    how = trust::openHowFor(path, how, &heldBack);
    // (a file larger than the apps open is refused before it is read: it would all be held at once)
    QByteArray bytes;
    QString err;
    if (!office::readWholeFile(path, &bytes, &err)) {
        jp::plainWarning(this, tr("Open"), tr("JeffPub can't open \"%1\".\n%2").arg(QFileInfo(path).fileName(), err));
        return false;
    }
    err.clear();
    std::unique_ptr<Document> doc;
    bool fromPub = false;
    // A .jpub file protected with a password is a compound file holding the package: it is opened with the password, asked for until it opens or the person cancels. (A .pub file is a compound
    // file too, and is left as it is.)
    QString openedWith;
    bool wasProtected = false;
    if (how != OpenHow::Repair && bytes.startsWith(QByteArray::fromHex("D0CF11E0A1B11AE1"))) {
        const PackageUnlock unlocked = unlockProtectedPackage(this, QFileInfo(path).fileName(), &bytes, &openedWith, &wasProtected, &err);
        if (unlocked == PackageUnlock::WindowGone || unlocked == PackageUnlock::Cancelled) {
            crypto::wipe(openedWith);
            return false;
        }
        if (unlocked == PackageUnlock::Failed) {
            crypto::wipe(openedWith);
            notice(tr("Open"), tr("JeffPub can't open \"%1\".\n%2").arg(QFileInfo(path).fileName(), err), true);
            return false;
        }
    }
    // Open and Repair: what can be read of a damaged .jpub (its entries that are whole) is made into a file that opens, and what was left out is said.
    office::RepairReport repair;
    const bool repairing = how == OpenHow::Repair;
    if (repairing) {
        if (bytes.startsWith(QByteArray::fromHex("D0CF11E0A1B11AE1"))) {
            QByteArray info, package;
            if (office::splitProtectedPackage(bytes, &info, &package)) {
                notice(tr("Open and Repair"), tr("\"%1\" has a password, and a file with a password can't be repaired. Open it with its password instead.").arg(QFileInfo(path).fileName()), true);
                return false;
            }
        }
        bytes = office::repairZip(bytes, &err, &repair);
        if (bytes.isEmpty()) {
            jp::plainWarning(this, tr("Open and Repair"), tr("JeffPub can't repair \"%1\".\n%2").arg(QFileInfo(path).fileName(), err));
            return false;
        }
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    PubImportReport rep;
    if (isPublisherFile(bytes)) {
        doc = importPublisher(bytes, &err, &rep);
        fromPub = true;
    } else {
        // The linked pictures in the publication's own folder are read when it opens, as they always were (Options > Security: "Update them"); with "Never" none is read, and each shows what the
        // publication stored until Update Link. No question is asked: nothing else is ever read for a link.
        doc = publicationFromBytes(bytes, &err, QFileInfo(path).absolutePath(), trust::linkedFiles() != trust::Choice::Never);
    }
    QApplication::restoreOverrideCursor();
    if (!doc) {
        crypto::wipe(openedWith);
        notice(tr("Open"), tr("JeffPub can't open \"%1\".\n%2").arg(QFileInfo(path).fileName(), err), true);
        return false;
    }
    if (doc->props.title.isEmpty()) doc->props.title = QFileInfo(path).completeBaseName();
    const int chartsAsPictures = doc->chartsKeptAsPictures;
    const int equationsLeftOut = doc->equationsLeftOut;
    const int workbooksNotKept = doc->chartWorkbooksNotKept;
    const int commentsLeftOut = doc->commentsLeftOut;
    setReadOnly(false);
    m_readOnlyByChoice = false;
    // (a copy of a protected publication is protected too)
    crypto::wipe(m_filePassword);
    m_fileProtected = wasProtected;
    if (wasProtected) m_filePassword = openedWith;
    m_versions.reset(wasProtected ? openedWith : QString());
    crypto::wipe(openedWith);
    // The fonts the file carries are the publication's own while it exists: they go with it (core/document.cpp).
    keepStoredFonts(*doc, rep);
    if (how == OpenHow::Copy || repairing) {
        // The file's contents as a new publication that has no file yet (Save asks where); the file is never written.
        m_ed->setDocument(std::move(doc));
        m_ed->setUntitledName((repairing ? tr("Repaired %1") : tr("Copy of %1")).arg(QFileInfo(path).completeBaseName()));
        m_ed->markUnsaved();
        updateTitle();
    } else {
        m_ed->setDocument(std::move(doc), path);
        if (how == OpenHow::ReadOnly) {
            setReadOnlyWhy(ReadOnlyWhy::Chosen);
            setReadOnly(true);
            if (heldBack) showHeldBack(path);
        }
        // A publication marked as final opens for reading only (the Info page lets it be edited again).
        else if (how == OpenHow::Normal && markedAsFinal()) {
            setReadOnlyWhy(ReadOnlyWhy::Final);
            setReadOnly(true);
            statusBar()->showMessage(tr("Marked as final: this publication is open for reading only. Open File > Info and choose Marked as Final to edit it."), 12000);
        }
        // A publication set to always open for reading only does (the Info page lets it be edited).
        else if (how == OpenHow::Normal && alwaysOpensReadOnly()) {
            setReadOnlyWhy(ReadOnlyWhy::ByChoice);
            setReadOnly(true);
            m_readOnlyByChoice = true;
            statusBar()->showMessage(tr("This publication is open for reading only, as you chose. Open File > Info and choose Always Opens Read-Only to edit it."), 12000);
        }
    }
    if (keepInRecent(path)) Settings::get().addRecentFile(path);
    telemetry::count(fromPub ? QStringLiteral("file.open.pub") : QStringLiteral("file.open.jpub"));
    hideBackstage();
    if (repairing) {
        const QString text = tr("\"%1\" was opened as a repaired copy. Save it under a name of its own.\n\n%2").arg(QFileInfo(path).fileName(), office::repairSummary(repair));
        if (m_notifier) m_notifier(tr("Open and Repair"), text);
        else jp::plainInformation(this, tr("Open and Repair"), text);
    }
    if (equationsLeftOut > 0) {
        const QString text = tr("\"%1\" has more equations than JeffPub keeps (%2, or %3 MB of them), so the equations past that were left out.").arg(QFileInfo(path).fileName()).arg(Document::kMaxEquations).arg(Document::kMaxEquationMarkupBytes >> 20);
        if (m_notifier) m_notifier(tr("Open"), text);
        else jp::plainInformation(this, tr("Open"), text);
    }
    if (workbooksNotKept > 0) {
        const QString text = tr("\"%1\" has more chart workbooks than JeffPub keeps (%2 in all, or %3 MB of them), so %n chart(s) past that keep only the numbers they show.", nullptr, workbooksNotKept)
                                 .arg(QFileInfo(path).fileName()).arg(keptChartLimits().workbooks).arg(keptChartLimits().bytes >> 20);
        if (m_notifier) m_notifier(tr("Open"), text);
        else jp::plainInformation(this, tr("Open"), text);
    }
    if (commentsLeftOut > 0) {
        const QString text = tr("\"%1\" has more comments than JeffPub keeps (%2 threads in all, and %3 replies to each), so %4 past that were left out.").arg(QFileInfo(path).fileName()).arg(comments::kMaxComments).arg(comments::kMaxReplies).arg(commentsLeftOut);
        if (m_notifier) m_notifier(tr("Open"), text);
        else jp::plainInformation(this, tr("Open"), text);
    }
    if (fromPub && !rep.warnings.isEmpty())
        statusBar()->showMessage(tr("Opened .pub file. %1").arg(rep.warnings.first()), 8000);
    if (chartsAsPictures > 0)
        statusBar()->showMessage(tr("A file holds only so many charts that can be changed, so the charts past them (%1 in all) are kept as pictures only.").arg(chartsAsPictures), 12000);
    return true;
}

bool MainWindow::save()
{
    // A publication open for reading only is saved under a new name.
    if (isReadOnly()) {
        statusBar()->showMessage(tr("This publication is open for reading only, so it is saved under a new name."), 6000);
        return saveAs();
    }
    const QString p = m_ed->filePath();
    if (p.isEmpty()) return saveAs();
    return saveTo(p);
}

PageSheetVisit *MainWindow::sheetVisit()
{
    if (!m_sheetVisit) {
        PageSheetVisit::Hooks hooks;
        hooks.read = [](const Document &d, const PageBase &page, const QString &id) { return pageobject::of(d, page, id); };
        hooks.write = [](Document &d, PageBase &page, const QString &id, const office::ole::EmbeddedObject &o) { return pageobject::set(d, page, id, o); };
        m_sheetVisit = new PageSheetVisit(m_canvas, m_ed, hooks, this);
        connect(m_sheetVisit, &PageSheetVisit::said, this, [this](const QString &words) { statusBar()->showMessage(words, 8000); });
    }
    return m_sheetVisit;
}

// True when the picture is a worksheet object and the visit began, or was refused in words (nothing else to do with it); false when it is not one (the caller goes on as for any picture).
bool MainWindow::editSheetObject(const QString &itemId)
{
    if (!m_ed->surface() || !m_ed->doc() || !pageobject::of(*m_ed->doc(), *m_ed->surface(), itemId)) return false;
    QString why;
    bool tooLarge = false;
    switch (sheetVisit()->start(itemId, &why, &tooLarge)) {
    case PageSheetVisit::Start::Began: return true;
    case PageSheetVisit::Start::Refused:
        statusBar()->showMessage(why, 8000);
        return true;
    case PageSheetVisit::Start::OtherWay:
        if (tooLarge) {
            // (the workbook's own sentence says which: over the limits of a page, or one that cannot be read)
            statusBar()->showMessage(why.isEmpty() ? tr("This worksheet can't be edited here.") : why, 8000);
            return true;
        }
        return false;
    }
    return false;
}

// A worksheet object put in the middle of the page, at the size its cells have (no more than 90 of 100 of the page either way), selected, with the visit begun.
static bool putWorksheet(MainWindow *window, Editor *ed, const office::ole::EmbeddedObject &object, const std::function<void(const QString &)> &say, const std::function<bool(const QString &)> &visit)
{
    Q_UNUSED(window)
    Document *d = ed->doc();
    if (!d || !ed->surface()) return false;
    const QSizeF ps = d->pageSize();
    const double w = double(object.widthEmu) / office::ole::kEmuPerPoint, h = double(object.heightEmu) / office::ole::kEmuPerPoint;
    const double fit = std::min({1.0, ps.width() * 0.9 / std::max(w, 1.0), ps.height() * 0.9 / std::max(h, 1.0)});
    const QSizeF size(w * fit, h * fit);
    ed->endTextEdit();
    ed->beginChange(QCoreApplication::translate("jp::MainWindow", "Insert Worksheet"));
    const ItemPtr put = pageobject::add(*d, *ed->surface(), object, QRectF(QPointF((ps.width() - size.width()) / 2, (ps.height() - size.height()) / 2), size));
    if (put) ed->endChange();
    else ed->cancelChange();
    if (!put) {
        say(QCoreApplication::translate("jp::MainWindow", "The publication already holds as many objects, or as much object data, as a file can keep."));
        return false;
    }
    ed->select(put->id);
    visit(put->id);
    return true;
}

bool MainWindow::refuseOnMaster()
{
    if (m_ed->masterView().isEmpty()) return false;
    statusBar()->showMessage(tr("A worksheet can't be added while a master page is being edited. Go back to a page to add one."), 8000);
    return true;
}

void MainWindow::refreshWorksheetClipboard()
{
    const auto copied = objects::objectOf(QApplication::clipboard()->mimeData());
    act(QStringLiteral("ins.worksheetClipboard"))->setEnabled(copied && copied->kind() == office::ole::Kind::Sheet && !objects::packageHasChart(copied->partBytes));
}

bool MainWindow::insertWorksheet(int columns, int rows)
{
    if (refuseIfReadOnly() || refuseOnMaster()) return false;
    QString why;
    const auto object = objects::blankSheetObject(columns, rows, &why);
    if (!object) {
        statusBar()->showMessage(why, 8000);
        return false;
    }
    return putWorksheet(this, m_ed, *object, [this](const QString &words) { statusBar()->showMessage(words, 8000); }, [this](const QString &id) { return editSheetObject(id); });
}

bool MainWindow::insertWorksheetFromClipboard()
{
    if (refuseIfReadOnly() || refuseOnMaster()) return false;
    const auto object = objects::objectOf(QApplication::clipboard()->mimeData());
    if (!object || object->kind() != office::ole::Kind::Sheet || objects::packageHasChart(object->partBytes)) {
        statusBar()->showMessage(tr("There is no worksheet on the clipboard."), 6000);
        return false;
    }
    return putWorksheet(this, m_ed, *object, [this](const QString &words) { statusBar()->showMessage(words, 8000); }, [this](const QString &id) { return editSheetObject(id); });
}

bool MainWindow::saveTo(const QString &pathIn, bool asCopy)
{
    QString path = pathIn;
    // (the file's name is as it will be written: an ending is added to one that has none)
    if (!path.endsWith(QLatin1String(".pub"), Qt::CaseInsensitive) && !path.endsWith(QLatin1String(".jpub"), Qt::CaseInsensitive)) path += QStringLiteral(".jpub");
    // A publication open for reading only is never written over its own file, and a copy is never saved over the file this window has open (it would be the same as saving).
    if (asCopy ? sameFile(path, m_ed->filePath()) : isReadOnly() && sameFile(path, m_ed->filePath())) {
        const QString text = asCopy ? tr("A copy can't be saved over \"%1\". Choose another name.").arg(QFileInfo(path).fileName()) : tr("This publication is open for reading only. Choose another name for it.");
        if (m_notifier) m_notifier(tr("Save"), text);
        else jp::plainWarning(this, tr("Save"), text);
        return false;
    }
    const bool toPub = path.endsWith(QLatin1String(".pub"), Qt::CaseInsensitive);
    // A .pub file can't keep a password, a hidden object, every list, or the mark that it is final, and more: what would be lost (the writer's own list) is named in one box, and the person chooses
    // to save anyway, to save as a .jpub instead, or to cancel. (With neither a stand-in nor a window that says things itself, as a test has, nothing is asked.)
    m_ed->endRemoveBackground(true);   // (what is written has the last stroke in, and the mode's step is made first)
    QStringList lostNow;
    if (toPub) {
        m_ed->endTextEdit();
        lostNow = pubLosses();
        if (lossyStandInSet() || !m_notifier) {
            const LossyChoice choice = askLossy(this, {path, tr("publication"), QStringLiteral(".pub"), QStringLiteral(".jpub"), lostNow});
            if (choice == LossyChoice::Cancel) return false;
            if (choice == LossyChoice::SaveOwnFormat) return saveTo(lossyOwnFormatPath(path, QStringLiteral(".jpub")), asCopy);
        }
    }
    const QString password = m_fileProtected && !toPub ? m_filePassword : QString();
    QString err, leftOut;
    const QImage thumb = pageThumbnail(0, 256);
    m_ed->endTextEdit();
    // Options > Save > Remove personal information: the names in the properties (the author, who saved last, the company, and the manager) are left out of the file that is written; the open
    // publication keeps them, and nothing of it changes.
    NamesOutScope namesOut(m_ed->doc()->props, privacy::removeOnSave());
    // The mark that a publication is final is a property a .pub file does not keep: it was said in the list before, and the file is saved without it.
    if (path.endsWith(QLatin1String(".pub"), Qt::CaseInsensitive) && markedAsFinal() && !asCopy) m_ed->doc()->props.custom = office::withMarkAsFinal(m_ed->doc()->props.custom, false);
    // The choice to always open for reading only is one a .pub file does not keep either: the window stops saying it is kept.
    if (path.endsWith(QLatin1String(".pub"), Qt::CaseInsensitive) && alwaysOpensReadOnly() && !asCopy) {
        m_ed->doc()->props.custom = office::withAlwaysOpenReadOnly(m_ed->doc()->props.custom, false);
        m_readOnlyByChoice = false;
    }
    // Options > "Always create backup copy": the file as it was before this save is kept as "Backup of <name>".
    if (!backupBeforeSave(this, path, password)) return false;
    if (path.endsWith(QLatin1String(".pub"), Qt::CaseInsensitive)) {
        if (!exportPublisher(*m_ed->doc(), path, &err, pageThumbnail(0, 160))) {
            jp::plainWarning(this, tr("Save"), err);
            return false;
        }
        leftOut = lostNow.join(QStringLiteral("; "));   // (said in the status bar below: the box may have been switched off for this file)
    } else {
        if (!path.endsWith(QLatin1String(".jpub"), Qt::CaseInsensitive)) path += QStringLiteral(".jpub");
        // (a copy has the time and the author a save gives, and the publication open here keeps its own)
        const QDateTime modifiedBefore = m_ed->doc()->props.modified;
        const QString authorBefore = m_ed->doc()->props.author;
        const auto restoreProperties = qScopeGuard([&] {
            if (asCopy) {
                m_ed->doc()->props.modified = modifiedBefore;
                m_ed->doc()->props.author = authorBefore;
            }
        });
        m_ed->doc()->props.modified = QDateTime::currentDateTime();
        if (m_ed->doc()->props.author.isEmpty() && !m_personalInfoRemoved && !namesOut.active()) m_ed->doc()->props.author = Settings::get().userName();
        // (Remove personal information when saving: the comments' authors are left out of the file, and stay in the window)
        comments::NamesOutScope commentNamesOut(*m_ed->doc(), privacy::removeOnSave());
        if (!savePublication(*m_ed->doc(), path, thumb, &err, false, QString(), password)) {
            jp::plainWarning(this, tr("Save"), tr("JeffPub couldn't save \"%1\".\n%2%3").arg(QFileInfo(path).fileName(), err, saveFailureHint(err)));
            return false;
        }
        // (what came with a .pub file and a .jpub file does not keep is said the same way)
        leftOut = publisherFileLosses(*m_ed->doc(), QStringLiteral(".jpub")).join(QStringLiteral("; "));
    }
    if (!asCopy) {
        if (toPub && m_fileProtected) {
            // (saved without it: the window is no longer protected)
            crypto::wipe(m_filePassword);
            m_fileProtected = false;
        }
        m_ed->setFilePath(path);
        m_ed->markSaved();
        if (isReadOnly()) setReadOnly(false);
        // (the versions kept follow the password the file has now)
        if (m_versions.follow(path, QStringLiteral(".jpub"), password) > 0)
            notice(tr("Version History"), tr("Some versions kept before couldn't be given the new password, and stay as they were."), true);
    }
    noteSaved(path);   // (a file whose editing was enabled loses its download mark)
    if (keepInRecent(path)) Settings::get().addRecentFile(path);
    telemetry::count(path.endsWith(QLatin1String(".pub"), Qt::CaseInsensitive) ? QStringLiteral("file.save.pub") : QStringLiteral("file.save.jpub"));
    updateTitle();
    if (asCopy) {
        if (!leftOut.isEmpty()) statusBar()->showMessage(tr("Saved a copy as %1. Left out, as this kind of file can't hold it: %2").arg(QFileInfo(path).fileName(), leftOut), 15000);
        else statusBar()->showMessage(tr("Saved a copy as %1").arg(QFileInfo(path).fileName()), 4000);
        return true;
    }
    if (!leftOut.isEmpty()) statusBar()->showMessage(tr("Saved %1. Left out, as this kind of file can't hold it: %2").arg(QFileInfo(path).fileName(), leftOut), 15000);
    else statusBar()->showMessage(tr("Saved %1").arg(QFileInfo(path).fileName()), 4000);
    return true;
}

bool MainWindow::saveCopy(const QString &pathIn)
{
    QString path = pathIn;
    if (path.isEmpty()) {
        const QString from = m_ed->filePath().isEmpty() ? m_recoveredFrom : m_ed->filePath();
        const QString dir = from.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) : QFileInfo(from).absolutePath();
        const QString name = tr("%1 copy").arg(from.isEmpty() ? m_ed->displayName() : QFileInfo(from).completeBaseName());
        const QString jpubFilter = tr("JeffPub Publication (*.jpub)"), pubFilter = tr(".pub Publication Files (*.pub)");
        QString selected = QFileInfo(from).suffix().compare(QLatin1String("pub"), Qt::CaseInsensitive) == 0 ? pubFilter : jpubFilter;
        path = askSavePath(this, tr("Save a Copy"), dir + QLatin1Char('/') + name, jpubFilter + QStringLiteral(";;") + pubFilter, &selected);
        if (path.isEmpty()) return false;
        if (selected == pubFilter && !path.endsWith(QLatin1String(".pub"), Qt::CaseInsensitive)) path += QStringLiteral(".pub");
    }
    return saveTo(path, true);
}

namespace {
// The most pages, and the most objects in all, looked through for the first text box (a name comes from the top of the first page; a real first box is among its first few objects), and how
// deep in groups.
constexpr int kMostNamePages = 10, kMostNameObjects = 500, kMostNameGroupDepth = 8;

// The name made from the first line of the first text box whose words can be a name, pages in order and each page's objects in their stacking order (as JeffDeck takes its first title); the master
// pages are not looked at. `budget` counts the objects looked at.
QString firstNameIn(const Document &d, const ItemList &items, int depth, int *budget)
{
    for (const auto &it : items) {
        if (--*budget < 0) return QString();
        if (it->type() == ItemType::Group && depth < kMostNameGroupDepth) {
            const QString inner = firstNameIn(d, static_cast<const GroupItem *>(it.get())->children, depth + 1, budget);
            if (!inner.isEmpty()) return inner;
        } else if (it->type() == ItemType::Text) {
            const QTextDocument *sd = d.storyDoc(static_cast<const TextItem *>(it.get())->storyId);
            int blocks = 0;
            for (QTextBlock b = sd ? sd->begin() : QTextBlock(); b.isValid() && ++blocks <= 50; b = b.next())
                if (!b.text().trimmed().isEmpty()) {
                    const QString name = fileNameFromText(b.text());
                    if (!name.isEmpty()) return name;
                    break;
                }
        }
    }
    return QString();
}
} // namespace

QString MainWindow::suggestedName() const
{
    const QString shown = m_ed->displayName();
    if (!m_ed->filePath().isEmpty() || !m_ed->untitledName().isEmpty() || !m_ed->doc()->props.title.isEmpty()) return shown;
    int budget = kMostNameObjects;
    for (int p = 0; p < m_ed->doc()->pages.size() && p < kMostNamePages && budget > 0; ++p) {
        const QString name = firstNameIn(*m_ed->doc(), m_ed->doc()->pages[p]->items, 0, &budget);
        if (!name.isEmpty()) return name;
    }
    return shown;
}

bool MainWindow::saveAs(const QString &format)
{
    const QString from = m_ed->filePath().isEmpty() ? m_recoveredFrom : m_ed->filePath();
    // (a publication open for reading only is offered a name of its own, not the file's)
    const QString copyOf = isReadOnly() ? tr("%1 copy") : QStringLiteral("%1");
    QString dir = from.isEmpty() ? defaultFolder() + "/" + copyOf.arg(suggestedName())
                                 : QFileInfo(from).absolutePath() + "/" + copyOf.arg(QFileInfo(from).completeBaseName());
    // The dialog hands back the filter text it showed, so the choice is
    // recognized by comparing with these same (translated) texts.
    const QString jpubFilter = tr("JeffPub Publication (*.jpub)"), pubFilter = tr(".pub Publication Files (*.pub)");
    const QString pdfFilter = tr("PDF (*.pdf)"), templateFilter = tr("JeffPub Template (*.jpub)");
    QString filters = jpubFilter + QStringLiteral(";;") + pubFilter + QStringLiteral(";;") + pdfFilter + QStringLiteral(";;") + templateFilter;
    // (a publication with no file yet starts on the kind Options > Save names)
    QString selected = format == QLatin1String("pub") || (format.isEmpty() && from.isEmpty() && defaultSaveFormat() == QLatin1String("pub")) ? pubFilter : jpubFilter;
    QString path = askSavePath(this, tr("Save As"), dir, filters, &selected);
    if (path.isEmpty()) return false;
    if (selected == pdfFilter) {
        if (!path.endsWith(".pdf", Qt::CaseInsensitive)) path += ".pdf";
        exportPdf(path);
        return true;
    }
    if (selected == pubFilter && !path.endsWith(".pub", Qt::CaseInsensitive)) path += ".pub";
    if (selected == templateFilter) {
        const QString tdir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/Templates";
        QDir().mkpath(tdir);
        QString err;
        // (a template of a protected publication is protected too: it is a file somebody can read)
        NamesOutScope templateNamesOut(m_ed->doc()->props, privacy::removeOnSave());
        comments::NamesOutScope templateCommentNamesOut(*m_ed->doc(), privacy::removeOnSave());
        const QString templatePath = tdir + "/" + QFileInfo(path).completeBaseName() + ".jpub";
        if (!confirmReplaceMyTemplate(this, templatePath)) return false;   // (a template of that name is only replaced when the person says so)
        if (!savePublication(*m_ed->doc(), templatePath, pageThumbnail(0, 256), &err, true, QString(), m_fileProtected ? m_filePassword : QString()))
            jp::plainWarning(this, tr("Save as Template"), err);
        else statusBar()->showMessage(tr("Saved to My Templates."), 4000);
        return true;
    }
    return saveTo(path);
}

bool MainWindow::maybeSave()
{
    if (m_sheetVisit) m_sheetVisit->end();   // (a worksheet being edited on the page is put in the publication first, so that it is asked about and saved)
    m_ed->flushTyping();
    m_ed->endRemoveBackground(true);   // (Remove Background is a change to ask about, and to save)
    if (!m_ed->isModified()) return true;
    const auto r = jp::askSaveChanges(this, m_ed->displayName());
    if (r == QMessageBox::Cancel) return false;
    if (r == QMessageBox::Save) return save();
    return true;
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    if (!maybeSave()) {
        e->ignore();
        return;
    }
    Settings::get().setValue(QStringLiteral("ui/windowGeometry"), saveGeometry());
    dropRecoveryCopy();
    e->accept();
}

void MainWindow::autoRecover()
{
    m_ed->flushTyping();
    if (!m_ed->isModified()) return;
    // A publication protected with a password is never written out in the clear: no copy is kept for it, and the person is told.
    if (m_fileProtected) {
        // (a copy written before the publication was protected holds its text in the clear: it goes)
        dropRecoveryCopy();
        if (!m_protectionNoted) {
            m_protectionNoted = true;
            statusBar()->showMessage(tr("This publication is protected with a password, so no recovery copy is kept of it. Save it to keep your work."), 10000);
        }
        return;
    }
    // Named for the document as it is now (Save As moves it).
    const QString copy = recovery::copyPath(m_ed->filePath(), m_ed->displayName(), m_serial);
    const QString older = m_recoveryCopy;   // (kept until the new copy is written)
    QString err;
    if (saveRecoveryCopy(*m_ed->doc(), copy, m_ed->filePath().isEmpty() ? m_recoveredFrom : m_ed->filePath(), m_ed->displayName(), &err)) {
        m_recoveryCopy = copy;
        if (!older.isEmpty() && older != copy) recovery::remove(older);
    }
}

void MainWindow::dropRecoveryCopy()
{
    recovery::remove(m_recoveryCopy);
    m_recoveryCopy.clear();
}

void MainWindow::offerRecovery(bool askIfNone)
{
    const QVector<recovery::Recovered> found = recovery::orphans();
    if (found.isEmpty()) {
        if (askIfNone) jp::plainInformation(this, tr("Recover Unsaved Work"), tr("There's no unsaved work to recover."));
        return;
    }
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Recover Unsaved Work"));
    auto *v = new QVBoxLayout(&dlg);
    auto *intro = new QLabel(tr("JeffPub didn't close normally, and saved copies of your unsaved work. "
                                "Choose which to open; you can save each one where you like."),
                             &dlg);
    intro->setWordWrap(true);
    v->addWidget(intro);
    auto *list = new QListWidget(&dlg);
    list->setAccessibleName(tr("Recovered publications"));
    const QLocale loc;
    for (const auto &r : found) {
        const QString where = r.source.isEmpty() ? tr("never saved") : QDir::toNativeSeparators(r.source);
        auto *it = new QListWidgetItem(tr("%1\n%2, saved %3").arg(r.title, where, loc.toString(r.saved, QLocale::ShortFormat)), list);
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(Qt::Checked);
        it->setIcon(icon(QStringLiteral("life-buoy")));
    }
    list->setMinimumSize(480, 180);
    v->addWidget(list);
    auto *buttons = new jp::ButtonBox(&dlg);
    QPushButton *open = buttons->addButton(tr("Open"), QDialogButtonBox::AcceptRole);
    QPushButton *del = buttons->addButton(tr("Delete"), QDialogButtonBox::DestructiveRole);
    buttons->addButton(tr("Not Now"), QDialogButtonBox::RejectRole);
    v->addWidget(buttons);
    open->setDefault(true);
    int choice = 0;
    connect(open, &QPushButton::clicked, &dlg, [&] { choice = 1; dlg.accept(); });
    connect(del, &QPushButton::clicked, &dlg, [&] {
        if (jp::plainQuestion(&dlg, tr("Delete"), tr("Delete the checked copies? Their unsaved work can't be brought back.")) != QMessageBox::Yes)
            return;
        choice = 2;
        dlg.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return;
    for (int i = 0; i < found.size(); ++i) {
        if (list->item(i)->checkState() != Qt::Checked) continue;
        const recovery::Recovered &r = found[i];
        if (choice == 2) {
            recovery::discard(r);
            continue;
        }
        QString err;
        if (!openRecovered(r, &err))
            jp::plainWarning(this, tr("Recover Unsaved Work"), tr("JeffPub can't open the copy of \"%1\".\n%2").arg(r.title, err));
    }
}

MainWindow *MainWindow::openRecovered(const recovery::Recovered &r, QString *error)
{
    // As if in the folder of the file it was made from: the pictures linked there load as usual.
    // (Work never saved has no such folder, and no link is followed.)
    QByteArray bytes;
    {
        // Closed before the old copy is discarded below: Windows can't delete an open file.
        QFile copy(r.file);
        if (!copy.open(QIODevice::ReadOnly)) {
            if (error) *error = copy.errorString();
            return nullptr;
        }
        bytes = copy.readAll();
    }
    auto doc = publicationFromBytes(bytes, error, r.source.isEmpty() ? QString() : QFileInfo(r.source).absolutePath());
    if (!doc) return nullptr;
    MainWindow *target = this;
    if (!m_ed->filePath().isEmpty() || m_ed->isModified()) {
        target = new MainWindow();
        target->setAttribute(Qt::WA_DeleteOnClose);
        target->show();
    }
    target->m_ed->setDocument(std::move(doc));
    target->m_ed->setUntitledName(r.title);
    target->m_recoveredFrom = r.source;
    target->m_recovered = true;
    target->m_ed->markUnsaved();
    target->hideBackstage();
    target->updateTitle();
    // This run keeps its own copy before the old one goes.
    target->autoRecover();
    if (!target->m_recoveryCopy.isEmpty()) recovery::discard(r);
    return target;
}

QImage MainWindow::pageThumbnail(int page, int maxSide)
{
    const Document *d = m_ed->doc();
    if (page < 0 || page >= d->pages.size()) return {};
    PaintContext ctx;
    ctx.doc = d;
    ctx.cache = &m_ed->cache();
    ctx.opt.output = true;
    ctx.opt.mergeRecord = m_ed->mergeRecord();
    const QSizeF ps = d->pageSize();
    const double s = maxSide / std::max(ps.width(), ps.height());
    return Renderer::renderToImage(ctx, page, s);
}

void MainWindow::exportPdf(const QString &pathIn, bool merged, bool archival)
{
    m_ed->endTextEdit();
    QString path = pathIn;
    if (path.isEmpty()) {
        path = askSavePath(this, archival ? tr("Export PDF/A") : tr("Export PDF"),
                                            (m_ed->filePath().isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/" + m_ed->displayName()
                                                                        : QFileInfo(m_ed->filePath()).absolutePath() + "/" + QFileInfo(m_ed->filePath()).completeBaseName()) + ".pdf",
                                            tr("PDF (*.pdf)"));
        if (path.isEmpty()) return;
    }
    if (!jp::askGrayBoxes(this, m_ed->doc()->tooComplexPictureCount(), jp::GrayBoxJob::Export)) return;
    PdfSettings s;
    s.merged = merged;
    s.archival = archival;
    exportPdfTo(path, s);
}

// What a printer would object to, checked before a PDF/X is made (the
// Design Checker's final publishing checks): pictures under 150 ppi at their
// printed size, and fonts this computer doesn't have (another stands in).
// Transparency needs no warning: PDF/X flattens it.
QStringList pressProblems(const Document &d)
{
    QStringList out;
    QSet<QString> fonts;
    for (int p = 0; p < d.pages.size(); ++p)
        walkItems(d.pages[p]->items, [&](const ItemPtr &it) {
            if (it->type() == ItemType::Picture) {
                auto *pic = static_cast<PictureItem *>(it.get());
                const QSize px = pic->imageId.isEmpty() ? QSize() : d.imageSize(pic->imageId);
                const QString fmt = d.images.value(pic->imageId).format;
                if (px.isValid() && fmt != QLatin1String("svg") && fmt != QLatin1String("wmf") && fmt != QLatin1String("emf") && pic->imgRect.width() > 0 &&
                    pic->imgRect.height() > 0) {
                    const double ppi = std::min(px.width() / (pic->imgRect.width() / 72.0), px.height() / (pic->imgRect.height() / 72.0));
                    if (ppi < 150) out << QCoreApplication::translate("MainWindow", "A picture on page %1 has low resolution (%2 ppi; printers ask for 300).").arg(p + 1).arg(int(ppi));
                }
            }
            if (it->type() == ItemType::Text)
                if (QTextDocument *sd = d.storyDoc(static_cast<TextItem *>(it.get())->storyId))
                    for (QTextBlock b = sd->begin(); b.isValid(); b = b.next())
                        for (auto f = b.begin(); !f.atEnd(); ++f) {
                            const QStringList fams = f.fragment().charFormat().fontFamilies().toStringList();
                            if (!fams.isEmpty() && !jp::documentFont(fams.first()).installed && !fonts.contains(fams.first())) {
                                fonts.insert(fams.first());
                                out << QCoreApplication::translate("MainWindow", "The font \"%1\" isn't on this computer; another font stands in.").arg(fams.first());
                            }
                        }
        });
    return out;
}

void MainWindow::exportPdfWithOptions()
{
    m_ed->endTextEdit();
    const Document *d = m_ed->doc();
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Create PDF"));
    dlg.setObjectName(QStringLiteral("pdfDialog"));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout();
    auto *preset = new QComboBox(&dlg);
    preset->addItems({tr("Minimum size (online viewing, pictures at 96 dpi)"), tr("Standard (online distribution, pictures at 150 dpi)"),
                      tr("High quality printing (desktop printers, pictures at 300 dpi)"), tr("Commercial press (full-resolution pictures, marks and bleeds)")});
    preset->setCurrentIndex(Settings::get().value(QStringLiteral("pdf/preset"), 2).toInt());
    form->addRow(tr("Optimize for"), preset);
    auto *range = new QComboBox(&dlg);
    range->addItems({tr("All pages"), tr("Current page"), tr("Pages from:")});
    auto *fromBox = new QSpinBox(&dlg), *toBox = new QSpinBox(&dlg);
    fromBox->setAccessibleName(jp::fieldName(tr("Pages from:")));
    toBox->setAccessibleName(QCoreApplication::translate("ScreenReader", "Pages to"));
    fromBox->setRange(1, d->pages.size());
    toBox->setRange(1, d->pages.size());
    toBox->setValue(d->pages.size());
    auto *rh = new QHBoxLayout();
    rh->addWidget(range, 1);
    rh->addWidget(fromBox);
    rh->addWidget(new QLabel(tr("to"), &dlg));
    rh->addWidget(toBox);
    auto syncRange = [=] { fromBox->setEnabled(range->currentIndex() == 2); toBox->setEnabled(range->currentIndex() == 2); };
    QObject::connect(range, &QComboBox::currentIndexChanged, &dlg, syncRange);
    syncRange();
    form->addRow(tr("Pages"), rh);
    auto *props = new QCheckBox(tr("Include document properties (title, author, subject, keywords)"), &dlg);
    props->setChecked(true);
    auto *tagsBox = new QCheckBox(tr("Document structure tags for accessibility"), &dlg);
    tagsBox->setObjectName(QStringLiteral("pdfTags"));
    tagsBox->setChecked(true);
    auto *bookmarksBox = new QCheckBox(tr("Create bookmarks"), &dlg);
    bookmarksBox->setObjectName(QStringLiteral("pdfBookmarks"));
    bookmarksBox->setChecked(true);
    auto *pdfa = new QCheckBox(tr("PDF/A for long-term archiving"), &dlg);
    auto *pdfx = new QCheckBox(tr("PDF/X for a commercial printer"), &dlg);
    auto *condition = new QComboBox(&dlg);
    // PDF/X-1a flattens transparency; PDF/X-4 keeps it and carries the
    // condition's color profile (ECI's, or the printer's own file).
    QString ownProfile = Settings::get().value(QStringLiteral("pdf/pdfxProfile")).toString();
    auto conditionText = [&ownProfile](const PdfXCondition &c) {
        QString t = (c.x4 ? tr("PDF/X-4: %1") : tr("PDF/X-1a: %1")).arg(c.name);
        if (c.ownProfile && QFileInfo::exists(ownProfile)) t = tr("PDF/X-4: Your printer's color profile (%1)").arg(QFileInfo(ownProfile).fileName());
        return t;
    };
    for (const PdfXCondition &c : pdfXConditions()) condition->addItem(conditionText(c));
    condition->setCurrentIndex(std::clamp(Settings::get().value(QStringLiteral("pdf/pdfxCondition"), 0).toInt(), 0, condition->count() - 1));
    auto lastCondition = std::make_shared<int>(condition->currentIndex());
    QObject::connect(condition, &QComboBox::activated, &dlg, [&, condition, lastCondition](int i) {
        const PdfXCondition c = pdfXConditions().value(i);
        if (!c.ownProfile) {
            *lastCondition = i;
            return;
        }
        // The printer's own profile: chosen now, and checked to be one for
        // printing in CMYK.
        const QString file = QFileDialog::getOpenFileName(&dlg, tr("Your Printer's Color Profile"),
                                                          QFileInfo(ownProfile).absolutePath(), tr("Color profiles (*.icc *.icm)") + QStringLiteral(";;") + tr("All Files (*)"));
        QFile f(file);
        const QColorSpace cs = !file.isEmpty() && f.open(QIODevice::ReadOnly) ? QColorSpace::fromIccProfile(f.read(64 << 20)) : QColorSpace();
        if (!cs.isValid() || cs.colorModel() != QColorSpace::ColorModel::Cmyk) {
            if (!file.isEmpty())
                jp::plainWarning(&dlg, tr("Create PDF"), tr("\"%1\" isn't a color profile for printing in CMYK.").arg(QFileInfo(file).fileName()));
            condition->setCurrentIndex(*lastCondition);
            return;
        }
        ownProfile = file;
        Settings::get().setValue(QStringLiteral("pdf/pdfxProfile"), file);
        condition->setItemText(i, conditionText(c));
        *lastCondition = i;
    });
    pdfx->setChecked(Settings::get().value(QStringLiteral("pdf/pdfx"), false).toBool());
    // One or the other: PDF/A keeps screen (RGB) color, PDF/X prints in ink.
    // Neither takes a password: a PDF with one is no PDF/A or PDF/X.
    auto *protect = new jp::PdfProtectionRow(&dlg);
    protect->forbiddenBy({pdfa, pdfx}, tr("PDF/A and PDF/X are turned off, because a PDF with a password can't follow those standards."));
    auto syncStandards = [=] {
        condition->setEnabled(pdfx->isChecked() && !protect->isProtected());
        pdfa->setEnabled(!pdfx->isChecked() && !protect->isProtected());
        tagsBox->setEnabled(!pdfx->isChecked());
        if (pdfx->isChecked()) pdfa->setChecked(false);
    };
    QObject::connect(pdfx, &QCheckBox::toggled, &dlg, syncStandards);
    QObject::connect(protect, &jp::PdfProtectionRow::protectionChanged, &dlg, syncStandards);
    syncStandards();
    auto *openAfter = new QCheckBox(tr("Open the PDF after saving it"), &dlg);
    openAfter->setChecked(openPdfAfterSaving());
    auto *booklet = new QCheckBox(tr("Booklet sheets (two pages to a side, in folding order)"), &dlg);
    booklet->setChecked(true);
    booklet->setVisible(d->setup.layout == PageSetup::Booklet);
    form->addRow(booklet);
    form->addRow(props);
    form->addRow(tagsBox);
    form->addRow(bookmarksBox);
    form->addRow(pdfa);
    form->addRow(pdfx);
    form->addRow(tr("Printing condition"), condition);
    form->addRow(protect);
    form->addRow(openAfter);
    v->addLayout(form);
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Cancel, &dlg);
    bb->addButton(tr("Save PDF…"), QDialogButtonBox::AcceptRole);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    v->addWidget(bb);
    if (dlg.exec() != QDialog::Accepted) return;
    Settings::get().setValue(QStringLiteral("pdf/preset"), preset->currentIndex());
    setOpenPdfAfterSaving(openAfter->isChecked());
    PdfSettings s;
    const auto wipePasswords = qScopeGuard([&s] { s.protect.wipe(); });
    s.preset = PdfSettings::Preset(preset->currentIndex());
    s.properties = props->isChecked();
    s.tags = tagsBox->isChecked();
    s.bookmarks = bookmarksBox->isChecked();
    s.archival = pdfa->isChecked();
    s.pdfx = pdfx->isChecked();
    s.pdfxCondition = condition->currentIndex();
    s.pdfxProfile = ownProfile;
    s.booklet = booklet->isChecked();
    s.protect = protect->protection();
    // (a password turns PDF/X off for this PDF only: the choice kept is the one made before)
    if (!s.protect.isSet()) Settings::get().setValue(QStringLiteral("pdf/pdfx"), s.pdfx);
    Settings::get().setValue(QStringLiteral("pdf/pdfxCondition"), s.pdfxCondition);
    if (range->currentIndex() == 1) s.from = s.to = m_ed->currentPage();
    else if (range->currentIndex() == 2) { s.from = fromBox->value() - 1; s.to = std::max(s.from, toBox->value() - 1); }
    // Before a file for a printer: what the printer would object to.
    if (s.pdfx) {
        const QStringList problems = pressProblems(*d);
        if (!problems.isEmpty()) {
            jp::MessageBox box(QMessageBox::Warning, tr("Create PDF"),
                            tr("Before you send this to a printer:"), QMessageBox::NoButton, this);
            box.setTextFormat(Qt::PlainText);
            box.setInformativeText(QStringLiteral("• ") + problems.mid(0, 8).join(QStringLiteral("\n• ")) +
                                   (problems.size() > 8 ? QStringLiteral("\n• ") + tr("…and %1 more").arg(problems.size() - 8) : QString()));
            QPushButton *anyway = box.addButton(tr("Create PDF Anyway"), QMessageBox::AcceptRole);
            QPushButton *check = box.addButton(tr("Open Design Checker"), QMessageBox::ActionRole);
            box.addButton(QMessageBox::Cancel);
            box.exec();
            if (box.clickedButton() == check) showTaskPane(QStringLiteral("designchecker"));
            if (box.clickedButton() != anyway) return;
        }
    }
    const QString path = askSavePath(this, tr("Create PDF"),
                                     (m_ed->filePath().isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/" + m_ed->displayName()
                                                                 : QFileInfo(m_ed->filePath()).absolutePath() + "/" + QFileInfo(m_ed->filePath()).completeBaseName()) + ".pdf",
                                     tr("PDF (*.pdf)"));
    if (path.isEmpty() || !jp::askGrayBoxes(this, m_ed->doc()->tooComplexPictureCount(), jp::GrayBoxJob::Export)) return;
    exportPdfTo(path, s);
}

// A PDF/X-4 printing condition's color profile: the printer's own, or
// ECI's, downloaded once (after asking) and kept with JeffPub's other
// downloads. Empty, with the reason, when there's none to be had; with no
// window to ask from (the command line) nothing is downloaded.
static QByteArray pdfX4Profile(QWidget *parent, const PdfXCondition &c, const QString &ownProfile, QString *error)
{
    if (c.ownProfile) {
        QFile f(ownProfile);
        if (ownProfile.isEmpty() || !f.open(QIODevice::ReadOnly)) {
            *error = QCoreApplication::translate("MainWindow", "choose your printer's color profile (an .icc file) first");
            return {};
        }
        return f.read(64 << 20);
    }
    const QString saved = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/profiles/") + c.profileFile;
    QFile f(saved);
    if (f.open(QIODevice::ReadOnly)) {
        const QByteArray icc = f.read(64 << 20);
        if (QCryptographicHash::hash(icc, QCryptographicHash::Sha256).toHex() == c.profileSha256) return icc;
    }
    if (!parent || QGuiApplication::platformName() == QLatin1String("offscreen")) {
        *error = QCoreApplication::translate("MainWindow", "its color profile, %1, hasn't been downloaded yet").arg(c.info);
        return {};
    }
    const QUrl url(c.profileUrl);
    if (jp::plainQuestion(parent, QCoreApplication::translate("MainWindow", "Create PDF"),
                              QCoreApplication::translate("MainWindow", "A PDF/X-4 file carries the color profile of its printing condition, \"%1\". The European Color Initiative, "
                                                                        "which makes it, lets anyone use it and put it in PDFs but not pass it on, so it doesn't come with JeffPub.\n\n"
                                                                        "Download it from %2 now? (%3, once.)")
                                  .arg(c.info, url.host(), c.profileSize),
                              QMessageBox::Yes | QMessageBox::Cancel) != QMessageBox::Yes) {
        *error = QCoreApplication::translate("MainWindow", "its color profile wasn't downloaded");
        return {};
    }
    QNetworkAccessManager net;
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("JeffPub/%1").arg(jp::versionText()));
    QNetworkReply *r = net.get(req);
    QProgressDialog progress(QCoreApplication::translate("MainWindow", "Downloading %1…").arg(c.info), QCoreApplication::translate("MainWindow", "Cancel"), 0, 0, parent);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(400);
    QObject::connect(r, &QNetworkReply::downloadProgress, &progress, [&progress](qint64 got, qint64 total) {
        if (total <= 0) return;
        progress.setMaximum(int(total / 1024));
        progress.setValue(int(got / 1024));
    });
    QObject::connect(&progress, &QProgressDialog::canceled, r, &QNetworkReply::abort);
    QEventLoop loop;
    QObject::connect(r, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    if (!r->isFinished()) loop.exec();
    progress.close();
    const QByteArray zip = r->error() == QNetworkReply::NoError ? r->read(32 << 20) : QByteArray();
    if (zip.isEmpty()) {
        *error = QCoreApplication::translate("MainWindow", "the download didn't finish (%1)").arg(r->errorString());
        return {};
    }
    const QByteArray icc = pdfXProfileFromZip(c, zip, error);
    if (icc.isEmpty()) return {};
    QDir().mkpath(QFileInfo(saved).path());
    QSaveFile out(saved);
    if (out.open(QIODevice::WriteOnly)) {
        out.write(icc);
        out.commit();
    }
    return icc;
}

static QByteArray pdfXmp(const DocProps &pr, const QString &title)
{
    auto esc = [](const QString &t) { return t.toHtmlEscaped().toUtf8(); };
    QByteArray x = "<?xpacket begin=\"\xEF\xBB\xBF\" id=\"W5M0MpCehiHzreSzNTczkc9d\"?>\n"
                   "<x:xmpmeta xmlns:x=\"adobe:ns:meta/\"><rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\">\n"
                   "<rdf:Description rdf:about=\"\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:pdf=\"http://ns.adobe.com/pdf/1.3/\" "
                   "xmlns:xmp=\"http://ns.adobe.com/xap/1.0/\">\n";
    x += "<dc:title><rdf:Alt><rdf:li xml:lang=\"x-default\">" + esc(title) + "</rdf:li></rdf:Alt></dc:title>\n";
    if (!pr.author.isEmpty()) x += "<dc:creator><rdf:Seq><rdf:li>" + esc(pr.author) + "</rdf:li></rdf:Seq></dc:creator>\n";
    if (!pr.subject.isEmpty()) x += "<dc:description><rdf:Alt><rdf:li xml:lang=\"x-default\">" + esc(pr.subject) + "</rdf:li></rdf:Alt></dc:description>\n";
    if (!pr.keywords.isEmpty()) x += "<pdf:Keywords>" + esc(pr.keywords) + "</pdf:Keywords>\n";
    x += "<xmp:CreatorTool>JeffPub</xmp:CreatorTool>\n</rdf:Description>\n</rdf:RDF></x:xmpmeta>\n<?xpacket end=\"w\"?>";
    return x;
}

// What a page links to, for a PDF: each linked object's box, and each line fragment of linked text, in the page's own units from its top left. A link is a web address, an email address,
// or "#pageN" (a page of the publication, in `toPage` counted from 0); any other is left out.
struct PageLink {
    QRectF rect;
    QString uri;
    int toPage = -1;
};

static QVector<PageLink> pageLinks(Document *d, LayoutCache &cache, const RenderOptions &opt, int pageIndex)
{
    QVector<PageLink> out;
    auto add = [&](const QRectF &r, const QString &hrefIn) {
        const QString href = hrefIn.trimmed();
        if (r.isEmpty() || href.isEmpty()) return;
        if (href.startsWith(QLatin1String("#page"))) {
            bool ok = false;
            const int n = href.mid(5).toInt(&ok);
            if (ok && n >= 1 && n <= d->pages.size()) out.push_back({r, QString(), n - 1});
        } else if (href.startsWith(QLatin1String("http://"), Qt::CaseInsensitive) || href.startsWith(QLatin1String("https://"), Qt::CaseInsensitive) ||
                   href.startsWith(QLatin1String("mailto:"), Qt::CaseInsensitive))
            out.push_back({r, href, -1});
    };
    walkItems(d->pages[pageIndex]->items, [&](const ItemPtr &it) {
        if (it->hidden) return;
        add(it->bounds(), it->hyperlink);
        if (it->type() != ItemType::Text) return;
        auto *t = static_cast<TextItem *>(it.get());
        QTextDocument *td = d->storyDoc(t->storyId);
        if (!td) return;
        const auto fl = cache.textFrame(*d, *t, pageIndex + 1, opt);
        if (!fl.layout) return;
        for (QTextBlock b = td->begin(); b.isValid(); b = b.next())
            for (auto f = b.begin(); !f.atEnd(); ++f) {
                const QTextCharFormat cf = f.fragment().charFormat();
                if (!cf.isAnchor() || cf.anchorHref().isEmpty()) continue;
                for (const QRectF &r : fl.layout->rangeRects(fl.frame, f.fragment().position(), f.fragment().position() + f.fragment().length()))
                    add(t->transform().mapRect(r), cf.anchorHref());
            }
    });
    return out;
}

bool MainWindow::exportPdfTo(const QString &path, const PdfSettings &sIn)
{
    m_ed->endTextEdit();
    Document *d = m_ed->doc();
    const bool usedPreviews = d->previewLinkCount() > 0;
    PdfSettings s = sIn;
    const auto wipePasswords = qScopeGuard([&s] { s.protect.wipe(); });
    // A PDF with a password is made in memory, and the file is written once, encrypted: the plain PDF is never on the disk.
    const bool encrypted = s.protect.isSet();
    if (encrypted) s.archival = s.pdfx = false;
    // A catalog makes a PDF of its merged pages: a record in each cell.
    std::unique_ptr<Document> catalogPages;
    if (s.merged && d->catalog.isActive() && !d->merge.isEmpty()) {
        catalogPages = mergeToNewPublication(*d);
        d = catalogPages.get();
        s.merged = false;
        s.from = 0;
        s.to = -1;
    }
    const bool press = s.preset == PdfSettings::CommercialPress;
    const bool tagging = s.tags && !s.pdfx;
    const double margin = press ? kMarksMargin : 0;
    double mediaHeight = 0;   // of the PDF's pages, for the links
    // PDF/X-4 needs its printing condition's color profile before anything.
    const PdfXCondition &xcond = pdfXConditions().value(s.pdfxCondition, pdfXConditions().first());
    const bool x4 = s.pdfx && xcond.x4;
    QColorSpace x4Profile;
    if (x4) {
        QString why;
        const QByteArray icc = pdfX4Profile(isVisible() ? this : nullptr, xcond, s.pdfxProfile, &why);
        if (!icc.isEmpty()) {
            x4Profile = QColorSpace::fromIccProfile(icc);
            if (!x4Profile.isValid() || x4Profile.colorModel() != QColorSpace::ColorModel::Cmyk) why = tr("the color profile isn't one for printing in CMYK");
        }
        if (!why.isEmpty()) {
            if (isVisible()) jp::plainWarning(this, tr("Create PDF"), tr("JeffPub couldn't make the PDF/X-4: %1.").arg(why));
            else qWarning("Create PDF: no PDF/X-4: %s", qPrintable(why));
            return false;
        }
    }
    // PDF/A-1 and PDF/X-1a allow no transparency: that file is made beside the one asked for and checked, and only a file that passes takes the place of what is there.
    const bool checked = !encrypted && ((s.archival && !s.pdfx) || (s.pdfx && !x4));
    const QFileInfo target(path);
    const QString work = checked ? target.absoluteDir().filePath(QStringLiteral(".%1.%2.part").arg(target.fileName(), QUuid::createUuid().toString(QUuid::Id128))) : path;
    const auto dropWork = qScopeGuard([&] { if (checked) QFile::remove(work); });
    QBuffer memory;
    memory.open(QIODevice::WriteOnly);
    const auto pdfOwner = encrypted ? std::make_unique<QPdfWriter>(&memory) : std::make_unique<QPdfWriter>(work);
    QPdfWriter &pdf = *pdfOwner;
    pdf.setCreator(QStringLiteral("JeffPub"));
    const QString title = d->props.title.isEmpty() ? m_ed->displayName() : d->props.title;
    pdf.setTitle(title);
    if (s.pdfx) s.archival = false;
    if (x4) {
        // PDF/X-4: Qt writes the output intent with the profile in it, and
        // the identification and document ID in the XMP metadata (its own,
        // so not the properties' version below).
        pdf.setPdfVersion(QPagedPaintDevice::PdfVersion_X4);
        QPdfOutputIntent intent;
        intent.setOutputConditionIdentifier(xcond.identifier);
        intent.setOutputCondition(xcond.ownProfile ? x4Profile.description() : xcond.condition);
        if (!xcond.ownProfile) intent.setRegistryName(QUrl(QStringLiteral("http://www.color.org")));
        intent.setOutputProfile(x4Profile);
        pdf.setOutputIntent(intent);
    }
    // PDF/A-1b: Qt embeds every font, writes the XMP identification and an sRGB
    // output intent, and leaves out transparency.
    else if (s.archival) pdf.setPdfVersion(QPagedPaintDevice::PdfVersion_A1b);
    else if (s.properties) pdf.setDocumentXmpMetadata(pdfXmp(d->props, title));
    // A publication set up for process-color printing (Commercial Print
    // Information) makes a CMYK PDF: colors given as ink amounts keep them.
    std::optional<InkOutput> inks;   // process colors give their inks
    if (s.pdfx || (!s.archival && (d->print.model == PrintInfo::ProcessCMYK || d->print.usesSpots()))) {
        pdf.setColorModel(QPdfWriter::ColorModel::CMYK);
        inks.emplace();
    }
    const QSizeF ps = d->pageSize();
    // A whole booklet (not for a press, which imposes its own) goes out as
    // its printed sheets: side by side, or one above the other for wide pages.
    const bool impose = s.booklet && d->setup.layout == PageSetup::Booklet && s.from <= 0 && s.to < 0 && !press && !s.pdfx && d->pages.size() > 1;
    const bool topFold = ps.width() > ps.height();
    pdf.setPageSize(QPageSize(impose ? (topFold ? QSizeF(ps.width(), 2 * ps.height()) : QSizeF(2 * ps.width(), ps.height())) : ps + QSizeF(2 * margin, 2 * margin),
                              QPageSize::Point, QString(), QPageSize::ExactMatch));
    mediaHeight = impose ? (topFold ? 2 * ps.height() : ps.height()) : ps.height() + 2 * margin;
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
    pdf.setResolution(1200);
    QPainter p;
    if (!p.begin(&pdf)) {
        jp::plainWarning(this, tr("Create PDF"), tr("JeffPub couldn't write \"%1\".%2").arg(path, saveFailureHint(QStringLiteral("access denied"))));
        return false;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const double scale = 1200.0 / 72.0;
    PaintContext ctx;
    ctx.doc = d;
    ctx.cache = &m_ed->cache();
    ctx.opt.output = true;
    ctx.opt.textOutput = TextOutput::Pdf;
    ctx.opt.flattenTransparency = s.archival || (s.pdfx && !x4);   // PDF/A-1 and PDF/X-1a allow no transparency
    ctx.opt.maxImageDpi = s.preset == PdfSettings::Minimum ? 96 : s.preset == PdfSettings::Standard ? 150 : s.preset == PdfSettings::HighQuality ? 300 : 0;
    PdfTagger tagger;
    PageTagger pageTags(&tagger, [](const Item &it) { return it.role == role::Title; });
    if (tagging) pageTags.install(&ctx);
    QVector<PdfBookmark> bookmarks;   // a page's, by the number of the PDF page it is on
    int pdfPage = -1;
    QVector<QVector<int>> sourcePages;   // the publication's pages that are on each PDF page (a refusal names them)
    // The links of the pages (PDF/X has no annotations; a catalog's merged pages are not given any).
    QVector<PdfLink> links;
    QVector<int> internalTarget;                  // of each link: the publication's page it goes to, or -1
    QVector<int> pdfPageOfPage(d->pages.size(), -1);
    auto linkPage = [&](int page, const QPointF &at) {
        pdfPageOfPage[page] = pdfPage;
        if (s.pdfx || catalogPages || s.merged) return;
        for (const PageLink &l : pageLinks(d, m_ed->cache(), ctx.opt, page)) {
            PdfLink k;
            k.page = pdfPage;
            const QRectF r = l.rect.translated(at);
            k.rect = QRectF(QPointF(r.left(), mediaHeight - r.bottom()), QPointF(r.right(), mediaHeight - r.top()));
            k.uri = l.uri;
            links.push_back(k);
            internalTarget.push_back(l.toPage);
        }
    };
    auto bookmarkPage = [&](int page) {
        const QString name = d->pages[page]->title.trimmed();
        bookmarks.push_back({name.isEmpty() ? tr("Page %1").arg(page + 1) : name, 0, pdfPage});
    };
    PrinterMarks marks;
    marks.crop = marks.bleed = marks.registration = marks.colorBars = marks.jobInfo = press;
    const QString stamp = QLocale().toString(QDateTime::currentDateTime(), QLocale::ShortFormat);
    const int from = std::clamp(s.from, 0, int(d->pages.size()) - 1);
    const int to = s.to < 0 ? d->pages.size() - 1 : std::clamp(s.to, from, int(d->pages.size()) - 1);
    QVector<int> records{catalogPages ? -1 : m_ed->mergeRecord()};
    if (s.merged && !d->merge.isEmpty()) records = d->merge.includedRows();
    bool first = true;
    for (int rec : records) {
        ctx.opt.mergeRecord = rec;
        if (impose) {
            for (const QVector<int> &side : bookletOrder(int(d->pages.size()))) {
                if (!first) pdf.newPage();
                first = false;
                ++pdfPage;
                sourcePages << QVector<int>();
                for (int k = 0; k < 2; ++k) {
                    if (side[k] >= 0) sourcePages.last() << side[k];
                    if (side[k] < 0) continue;
                    bookmarkPage(side[k]);
                    linkPage(side[k], QPointF(topFold ? 0 : k * ps.width(), topFold ? k * ps.height() : 0));
                    if (tagging) pageTags.beginSection();
                    p.save();
                    p.scale(scale, scale);
                    p.translate(topFold ? 0 : k * ps.width(), topFold ? k * ps.height() : 0);
                    p.setClipRect(QRectF(QPointF(0, 0), ps));
                    Renderer::paintPage(&p, ctx, side[k]);
                    p.restore();
                }
            }
            continue;
        }
        for (int i = from; i <= to; ++i) {
            if (!first) pdf.newPage();
            first = false;
            ++pdfPage;
            sourcePages << QVector<int>{i};
            bookmarkPage(i);
            linkPage(i, QPointF(margin, margin));
            if (tagging) pageTags.beginSection();
            p.save();
            p.scale(scale, scale);
            p.translate(margin, margin);
            if (press) p.setClipRect(QRectF(-marks.bleedSize, -marks.bleedSize, ps.width() + 2 * marks.bleedSize, ps.height() + 2 * marks.bleedSize));
            Renderer::paintPage(&p, ctx, i);
            p.restore();
            if (press) {
                p.save();
                p.scale(scale, scale);
                ArtifactSpan decoration(tagging ? &pageTags : nullptr, &p);
                drawPrinterMarks(&p, QRectF(QPointF(margin, margin), ps), marks,
                                 QStringLiteral("%1  ·  Page %2 of %3  ·  %4").arg(m_ed->displayName()).arg(i + 1).arg(d->pages.size()).arg(stamp));
                p.restore();
            }
        }
    }
    p.end();
    // Spot colors become Separation colors named for their inks.
    if (!s.archival && d->print.usesSpots() && !d->print.spotColors.isEmpty()) {
        QStringList names;
        for (int k2 = 0; k2 < d->print.spotColors.size(); ++k2) names << d->print.spotName(k2);
        QString spotErr;
        if (encrypted) {
            const QByteArray spotted = addPdfSpotColors(memory.data(), d->print.spotColors, names, &spotErr);
            if (spotted.isEmpty())
                jp::plainWarning(this, tr("Create PDF"), tr("The PDF was made, but its spot colors are process colors: %1").arg(spotErr));
            else
                memory.buffer() = spotted;
        } else if (!addPdfSpotColors(work, d->print.spotColors, names, &spotErr))
            jp::plainWarning(this, tr("Create PDF"), tr("The PDF was made, but its spot colors are process colors: %1").arg(spotErr));
    }
    // What could not be flattened is not left as a file that claims to be one: nothing is written over the file that was there.
    if (checked) {
        QFile in(work);
        const PdfTransparency clear = in.open(QIODevice::ReadOnly) ? pdfTransparency(in.readAll()) : PdfTransparency{false, true, {}};
        in.close();
        if (clear.refused()) {
            QApplication::restoreOverrideCursor();
            jp::plainWarning(this, tr("Create PDF"), pdfTransparencyRefusal(clear, s.pdfx ? QStringLiteral("PDF/X-1a") : QStringLiteral("PDF/A"), [&](int pdfPage1) {
                const QVector<int> on = pdfPage1 >= 1 && pdfPage1 <= sourcePages.size() ? sourcePages[pdfPage1 - 1] : QVector<int>();
                return on.size() == 1 ? tr("page %1").arg(on[0] + 1) : on.size() == 2 ? tr("pages %1 and %2").arg(on[0] + 1).arg(on[1] + 1) : QString();
            }));
            return false;
        }
    }
    // PDF/X: pictures in CMYK, the page's trim and bleed, and (PDF/X-1a)
    // the printing condition.
    if (s.pdfx) {
        PdfXOptions xo;
        xo.condition = s.pdfxCondition;
        xo.overprint = d->print.overprint;
        const QSizeF media = ps + QSizeF(2 * margin, 2 * margin);
        // PDF boxes count from the bottom left; the page sits margin in.
        xo.trim = QRectF(margin, media.height() - margin - ps.height(), ps.width(), ps.height());
        const double bleed = press ? std::min(marks.bleedSize, margin) : 0;
        xo.bleed = xo.trim.adjusted(-bleed, -bleed, bleed, bleed);
        QString xErr;
        if (!(x4 ? makePdfX4(work, xo, &xErr) : makePdfX1a(work, xo, &xErr))) {
            QApplication::restoreOverrideCursor();
            jp::plainWarning(this, tr("Create PDF"), tr("The PDF was made, but it isn't PDF/X: %1.").arg(xErr));
            return false;
        }
    }
    QString notTagged;   // why a PDF that was to be tagged is not
    // The bookmarks and the tags are added to the finished file (as Qt's writer makes neither).
    for (int k = 0; k < links.size(); ++k)
        if (internalTarget[k] >= 0) links[k].toPage = pdfPageOfPage[internalTarget[k]];
    links.erase(std::remove_if(links.begin(), links.end(), [](const PdfLink &l) { return l.uri.isEmpty() && l.toPage < 0; }), links.end());
    if (!s.pdfx && ((s.bookmarks && !bookmarks.isEmpty()) || tagging || !links.isEmpty())) {
        QByteArray bytes = encrypted ? memory.data() : QByteArray();
        if (!encrypted) {
            QFile in(work);
            if (in.open(QIODevice::ReadOnly)) bytes = in.readAll();
        }
        if (!bytes.isEmpty()) {
            if (tagging) {
                PdfTagResult made = tagPdf(bytes, tagger, {documentLanguage(*d), title});
                if (made.pdf.isEmpty()) {
                    // The marks could not be taken out: the pages are made again, without them.
                    QApplication::restoreOverrideCursor();
                    PdfSettings again = sIn;
                    again.tags = false;
                    const bool ok = exportPdfTo(path, again);
                    if (ok) statusBar()->showMessage(tr("Exported %1 (not tagged for screen readers: %2)").arg(QFileInfo(path).fileName(), made.why), 8000);
                    return ok;
                }
                bytes = made.pdf;
                if (!made.tagged) notTagged = made.why;
            }
            if (s.bookmarks) bytes = addPdfBookmarks(bytes, bookmarks);
            bytes = addPdfLinks(bytes, links);
            if (encrypted) memory.buffer() = bytes;
            else {
                QSaveFile out(work);
                if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit())
                    qWarning("Create PDF: the bookmarks and tags could not be added: %s", qPrintable(out.errorString()));
            }
        }
    }
    if (checked) {
        // The file passed: it takes the place of the one that was there, all at once.
        QFile made(work);
        QSaveFile out(path);
        bool ok = made.open(QIODevice::ReadOnly) && out.open(QIODevice::WriteOnly);
        while (ok && !made.atEnd()) {
            const QByteArray chunk = made.read(1 << 20);
            ok = !chunk.isEmpty() && out.write(chunk) == chunk.size();
        }
        if (!ok || !out.commit()) {
            const QString why = out.errorString();
            QApplication::restoreOverrideCursor();
            jp::plainWarning(this, tr("Create PDF"), tr("JeffPub couldn't write \"%1\".\n%2%3").arg(path, why, saveFailureHint(why)));
            return false;
        }
    }
    if (encrypted) {
        QString why;
        const QByteArray locked = jp::encryptPdf(memory.data(), s.protect, &why);
        if (!locked.isEmpty()) {
            QSaveFile out(path);
            if (!out.open(QIODevice::WriteOnly) || out.write(locked) != locked.size() || !out.commit()) why = out.errorString();
            else why.clear();
        } else if (why.isEmpty())
            why = tr("The PDF can't be protected.");
        if (!why.isEmpty()) {
            QApplication::restoreOverrideCursor();
            jp::plainWarning(this, tr("Create PDF"), tr("JeffPub couldn't write \"%1\".\n%2%3").arg(path, why, saveFailureHint(why)));
            return false;
        }
    }
    QApplication::restoreOverrideCursor();
    statusBar()->showMessage(tr("Exported %1%2").arg(QFileInfo(path).fileName(), s.pdfx ? (x4 ? QStringLiteral(" (PDF/X-4)") : QStringLiteral(" (PDF/X-1a)")) : s.archival ? QStringLiteral(" (PDF/A)") : QString()) +
                             (notTagged.isEmpty() ? QString() : QLatin1Char(' ') + tr("(not tagged for screen readers: %1)").arg(notTagged)) +
                             (usedPreviews ? QLatin1Char(' ') + tr("Some linked pictures were not updated, so their previews are used in the PDF. Use Update Link first for the whole pictures.") : QString()),
                             notTagged.isEmpty() && !usedPreviews ? 5000 : 12000);
    // Not for exports from the command line, which show no window.
    if (openPdfAfterSaving() && isVisible() && openFileHook) openFileHook(path);
    return true;
}

bool MainWindow::openPdfAfterSaving() { return Settings::get().value(QStringLiteral("pdf/openAfter"), true).toBool(); }
void MainWindow::setOpenPdfAfterSaving(bool on) { Settings::get().setValue(QStringLiteral("pdf/openAfter"), on); }
std::function<bool(const QString &)> MainWindow::openFileHook = [](const QString &path) {
    if (QGuiApplication::platformName() == QLatin1String("offscreen")) return false;
    return QDesktopServices::openUrl(QUrl::fromLocalFile(path));
};

void MainWindow::exportImages()
{
    m_ed->endTextEdit();
    const QString base = m_ed->filePath().isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + "/" + m_ed->displayName()
                                                    : QFileInfo(m_ed->filePath()).absolutePath() + "/" + QFileInfo(m_ed->filePath()).completeBaseName();
    QString selected;
    const QString path = askSavePath(this, tr("Save as Picture"), base + ".png",
                                                      tr("PNG (*.png)") + QStringLiteral(";;") + tr("JPEG (*.jpg)") + QStringLiteral(";;") + tr("GIF (*.gif)") + QStringLiteral(";;") +
                                                      tr("TIFF (*.tif)") + QStringLiteral(";;") + tr("Bitmap (*.bmp)") + QStringLiteral(";;") + tr("SVG vector drawing (*.svg)"), &selected);
    if (path.isEmpty() || !jp::askGrayBoxes(this, m_ed->doc()->tooComplexPictureCount(), jp::GrayBoxJob::Export)) return;
    // A vector drawing has no resolution to ask for.
    if (QFileInfo(path).suffix().compare(QLatin1String("svg"), Qt::CaseInsensitive) == 0) {
        QString error;
        if (exportSvgTo(path, &error)) statusBar()->showMessage(tr("Saved %n drawing(s).", nullptr, int(m_ed->doc()->pages.size())), 5000);
        else jp::plainWarning(this, tr("Save as Picture"), tr("The drawing couldn't be saved: %1").arg(error));
        return;
    }
    bool ok = false;
    const int dpi = QInputDialog::getItem(this, tr("Save as Picture"), tr("Resolution (dots per inch):"),
                                          {"96", "150", "300", "600"}, 2, false, &ok).toInt();
    if (!ok) return;
    const QFileInfo fi(path);
    PaintContext ctx;
    ctx.doc = m_ed->doc();
    ctx.cache = &m_ed->cache();
    ctx.opt.output = true;
    ctx.opt.mergeRecord = m_ed->mergeRecord();
    const int n = m_ed->doc()->pages.size();
    for (int i = 0; i < n; ++i) {
        const bool transparent = fi.suffix().compare("png", Qt::CaseInsensitive) == 0 && false;
        QImage img = Renderer::renderToImage(ctx, i, dpi / 72.0, transparent);
        img.setDotsPerMeterX(int(dpi / 0.0254));
        img.setDotsPerMeterY(int(dpi / 0.0254));
        const QString out = n == 1 ? path : fi.absolutePath() + "/" + fi.completeBaseName() + QStringLiteral("-%1.").arg(i + 1) + fi.suffix();
        img.save(out);
    }
    statusBar()->showMessage(tr("Saved %n picture(s).", nullptr, n), 5000);
}

bool MainWindow::exportSvgTo(const QString &path, QString *error)
{
    m_ed->endTextEdit();
    const QFileInfo fi(path);
    PaintContext ctx;
    ctx.doc = m_ed->doc();
    ctx.cache = &m_ed->cache();
    ctx.opt.output = true;
    ctx.opt.mergeRecord = m_ed->mergeRecord();
    const int n = int(m_ed->doc()->pages.size());
    for (int i = 0; i < n; ++i) {
        const QString out = n == 1 ? path : fi.absolutePath() + "/" + fi.completeBaseName() + QStringLiteral("-%1.").arg(i + 1) + fi.suffix();
        const QString title = n == 1 ? m_ed->displayName() : QStringLiteral("%1, page %2").arg(m_ed->displayName()).arg(i + 1);
        if (!writePageSvg(ctx, i, out, title, error)) return false;
    }
    return true;
}

void MainWindow::exportEpub()
{
    m_ed->endTextEdit();
    Document *d = m_ed->doc();
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Save as E-book"));
    auto *v = new QVBoxLayout(&dlg);
    auto *about = new QLabel(tr("An EPUB e-book. Its contents list comes from the Heading 1-3 paragraphs."), &dlg);
    about->setWordWrap(true);
    v->addWidget(about);
    // Two kinds: text that flows to the reader's screen (novels, reports),
    // or each page as designed (picture books, magazines, comics).
    auto *flowing = new QRadioButton(tr("Text that flows to fit the screen (chapters start at each Heading 1)"), &dlg);
    auto *fixed = new QRadioButton(tr("Each page exactly as designed (fixed layout)"), &dlg);
    flowing->setObjectName(QStringLiteral("flowing"));
    fixed->setObjectName(QStringLiteral("fixed"));
    flowing->setChecked(true);
    v->addWidget(flowing);
    v->addWidget(fixed);
    auto *form = new QFormLayout();
    auto *title = new QLineEdit(d->props.title.isEmpty() ? QFileInfo(m_ed->displayName()).completeBaseName() : d->props.title, &dlg);
    auto *author = new QLineEdit(d->props.author, &dlg);
    form->addRow(tr("Title"), title);
    form->addRow(tr("Author"), author);
    v->addLayout(form);
    auto *cover = new QCheckBox(tr("Use the first page as the cover"), &dlg);
    cover->setChecked(true);
    v->addWidget(cover);
    connect(fixed, &QRadioButton::toggled, cover, [cover](bool on) { cover->setEnabled(!on); });   // page 1 is the cover there
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    v->addWidget(bb);
    dlg.resize(460, dlg.sizeHint().height());
    if (dlg.exec() != QDialog::Accepted) return;
    const QString base = m_ed->filePath().isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/" + m_ed->displayName()
                                                    : QFileInfo(m_ed->filePath()).absolutePath() + "/" + QFileInfo(m_ed->filePath()).completeBaseName();
    const QString path = askSavePath(this, tr("Save as E-book"), QFileInfo(base).absolutePath() + "/" + QFileInfo(base).completeBaseName() + ".epub",
                                     tr("EPUB e-book (*.epub)"));
    if (path.isEmpty() || !jp::askGrayBoxes(this, m_ed->doc()->tooComplexPictureCount(), jp::GrayBoxJob::Export)) return;
    QString error;
    const bool ok = fixed->isChecked() ? exportFixedEpubTo(path, title->text().trimmed(), author->text().trimmed(), &error)
                                       : exportEpubTo(path, title->text().trimmed(), author->text().trimmed(), cover->isChecked(), &error);
    if (ok)
        statusBar()->showMessage(tr("Saved the e-book."), 5000);
    else
        jp::plainWarning(this, tr("Save as E-book"), tr("The e-book couldn't be saved: %1").arg(error));
}

bool MainWindow::exportEpubTo(const QString &path, const QString &title, const QString &author, bool cover, QString *error)
{
    m_ed->endTextEdit();
    EpubOptions opt;
    opt.title = title;
    opt.author = author;
    if (cover && !m_ed->doc()->pages.isEmpty()) {
        // About what e-book stores ask for: 1,600 pixels tall.
        PaintContext ctx;
        ctx.doc = m_ed->doc();
        ctx.cache = &m_ed->cache();
        ctx.opt.output = true;
        opt.cover = Renderer::renderToImage(ctx, 0, 1600 / std::max(1.0, m_ed->doc()->pageSize().height()));
    }
    return jp::exportEpub(*m_ed->doc(), path, opt, error);
}

bool MainWindow::exportFixedEpubTo(const QString &path, const QString &title, const QString &author, QString *error)
{
    m_ed->endTextEdit();
    Document *d = m_ed->doc();
    FixedEpubOptions opt;
    opt.title = title;
    opt.author = author;
    opt.pageSize = d->pageSize();
    opt.spreads = d->setup.layout == PageSetup::Booklet || m_ed->twoPageSpread();
    PaintContext ctx;
    ctx.doc = d;
    ctx.cache = &m_ed->cache();
    ctx.opt.output = true;
    if (!d->pages.isEmpty()) opt.cover = Renderer::renderToImage(ctx, 0, 1600 / std::max(1.0, d->pageSize().height()));
    QVector<FixedPage> pages;
    for (int i = 0; i < d->pages.size(); ++i) {
        FixedPage fp;
        fp.svg = pageSvg(ctx, i, title);
        // The page's words in reading order: its text boxes top to bottom,
        // left to right, each with the part of its story it shows.
        QVector<const Item *> boxes;
        walkItems(d->pages[i]->items, [&](const ItemPtr &it) {
            if (it->type() == ItemType::Text || it->type() == ItemType::Shape || it->type() == ItemType::Table) boxes << it.get();
        });
        std::stable_sort(boxes.begin(), boxes.end(), [](const Item *a, const Item *b) {
            return std::abs(a->bounds().top() - b->bounds().top()) > 6 ? a->bounds().top() < b->bounds().top() : a->bounds().left() < b->bounds().left();
        });
        auto take = [&](QTextDocument *sd, int from, int to) {
            if (!sd) return;
            for (QTextBlock b = sd->findBlock(std::max(0, from)); b.isValid() && b.position() < to; b = b.next()) {
                const int s0 = std::max(from, b.position()), e0 = std::min(to, b.position() + b.length() - 1);
                const QString part = b.text().mid(s0 - b.position(), std::max(0, e0 - s0)).replace(QChar(QChar::LineSeparator), QLatin1Char(' ')).remove(QChar::ObjectReplacementCharacter);
                fp.text += part + QLatin1Char('\n');
                const QString style = b.blockFormat().stringProperty(tp::StyleName);
                if (b.position() >= from && style.size() == 9 && style.startsWith(QLatin1String("Heading ")) && style[8] >= QLatin1Char('1') && style[8] <= QLatin1Char('3') && !part.trimmed().isEmpty())
                    fp.headings.push_back({style[8].digitValue(), part.trimmed()});
            }
        };
        for (const Item *it : boxes) {
            if (it->type() == ItemType::Text) {
                const auto fl = m_ed->cache().textFrame(*d, static_cast<const TextItem &>(*it), i + 1, RenderOptions());
                if (fl.layout && fl.layout->firstPosition(fl.frame) >= 0)
                    take(d->storyDoc(static_cast<const TextItem *>(it)->storyId), fl.layout->firstPosition(fl.frame), fl.layout->lastPosition(fl.frame) + 1);
            } else if (it->type() == ItemType::Shape) {
                if (QTextDocument *sd = d->storyDoc(static_cast<const ShapeItem *>(it)->storyId)) take(sd, 0, sd->characterCount());
            } else
                for (const auto &c : static_cast<const TableItem *>(it)->cells)
                    for (const QString &story : {c.storyId, c.storyId2})
                        if (QTextDocument *sd = d->storyDoc(story); sd && !c.covered) take(sd, 0, sd->characterCount());
        }
        pages << fp;
    }
    return jp::exportFixedEpub(*d, path, pages, opt, error);
}

void MainWindow::exportHtml()
{
    m_ed->endTextEdit();
    const QString path = askSavePath(this, tr("Save as Web Page"),
                                                      QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/" + m_ed->displayName() + ".html",
                                                      tr("Web Page (*.html)"));
    if (path.isEmpty() || !jp::askGrayBoxes(this, m_ed->doc()->tooComplexPictureCount(), jp::GrayBoxJob::Export)) return;
    exportHtmlTo(path);
}

bool MainWindow::exportHtmlTo(const QString &path)
{
    m_ed->endTextEdit();
    // Single-file page: each publication page as an embedded image with its text in alt text.
    PaintContext ctx;
    ctx.doc = m_ed->doc();
    ctx.cache = &m_ed->cache();
    ctx.opt.output = true;
    QString html = QStringLiteral("<!doctype html><html><head><meta charset=\"utf-8\"><title>%1</title><style>body{background:#e8e8e8;margin:0;padding:24px;font-family:sans-serif}"
                                  "img{display:block;margin:0 auto 24px;max-width:100%;height:auto;box-shadow:0 2px 8px rgba(0,0,0,.25);background:#fff}</style></head><body>")
                       .arg(m_ed->displayName().toHtmlEscaped());
    for (int i = 0; i < m_ed->doc()->pages.size(); ++i) {
        const QImage img = Renderer::renderToImage(ctx, i, 2.0);
        QByteArray png;
        QBuffer b(&png);
        b.open(QIODevice::WriteOnly);
        img.save(&b, "PNG");
        // The page's words (and pictures' alt text) for the description, and
        // its links as clickable areas: objects with a link, and linked text.
        QStringList text;
        QString areas;
        const double px = 2.0;   // image pixels per point
        auto area = [&](const QRectF &r, const QString &href) {
            if (href.isEmpty() || r.isEmpty()) return;
            areas += QStringLiteral("<area shape=\"rect\" coords=\"%1,%2,%3,%4\" href=\"%5\" alt=\"%5\">")
                         .arg(int(r.left() * px)).arg(int(r.top() * px)).arg(int(std::ceil(r.right() * px))).arg(int(std::ceil(r.bottom() * px)))
                         .arg(href.toHtmlEscaped());
        };
        walkItems(m_ed->doc()->pages[i]->items, [&](const ItemPtr &it) {
            area(it->bounds(), it->hyperlink);
            if (it->type() == ItemType::Picture && !it->altText.isEmpty()) text << it->altText;
            if (it->type() != ItemType::Text) return;
            auto *t = static_cast<TextItem *>(it.get());
            QTextDocument *td = m_ed->doc()->storyDoc(t->storyId);
            if (!td) return;
            if (!m_ed->doc()->prevFrame(t->id)) text << td->toPlainText();
            const auto fl = m_ed->cache().textFrame(*m_ed->doc(), *t, i + 1, ctx.opt);
            if (!fl.layout) return;
            for (QTextBlock b = td->begin(); b.isValid(); b = b.next())
                for (auto f = b.begin(); !f.atEnd(); ++f) {
                    const QTextCharFormat cf = f.fragment().charFormat();
                    if (!cf.isAnchor() || cf.anchorHref().isEmpty()) continue;
                    for (const QRectF &r : fl.layout->rangeRects(fl.frame, f.fragment().position(), f.fragment().position() + f.fragment().length()))
                        area(t->transform().mapRect(r), cf.anchorHref());
                }
        });
        const QString map = areas.isEmpty() ? QString() : QStringLiteral("p%1").arg(i + 1);
        html += QStringLiteral("<img alt=\"%1\" src=\"data:image/png;base64,%2\"%3>").arg(text.join(' ').left(2000).toHtmlEscaped(), QString::fromLatin1(png.toBase64()),
                                                                                         map.isEmpty() ? QString() : QStringLiteral(" usemap=\"#%1\"").arg(map));
        if (!map.isEmpty()) html += QStringLiteral("<map name=\"%1\">%2</map>").arg(map, areas);
    }
    html += "</body></html>";
    QSaveFile f(path);
    const QByteArray out = html.toUtf8();
    if (!f.open(QIODevice::WriteOnly) || f.write(out) != out.size() || !f.commit()) return false;
    statusBar()->showMessage(tr("Saved %1").arg(QFileInfo(path).fileName()), 5000);
    return true;
}

void MainWindow::printPublication()
{
    m_ed->endTextEdit();
    if (m_ed->doc()->previewLinkCount() > 0) statusBar()->showMessage(tr("Some linked pictures were not updated, so their previews are printed. Use Update Link first for the whole pictures."), 12000);
    const auto printerOwner = [] {
        const PrinterQuery gate;   // (making a printer asks the system's printer)
        return std::make_unique<QPrinter>(QPrinter::HighResolution);
    }();
    QPrinter &printer = *printerOwner;
    printer.setDocName(m_ed->displayName());
    {
        const PrinterQuery gate;
        printer.setPageSize(QPageSize(m_ed->doc()->setup.sheet, QPageSize::Point));
        printer.setFullPage(true);
    }
    printer.setFromTo(1, m_ed->doc()->pages.size());
    const auto made = [&] {
        const PrinterQuery gate;
        return std::make_unique<QPrintDialog>(&printer, this);
    }();
    QPrintDialog &dlg = *made;
    dlg.setOption(QAbstractPrintDialog::PrintPageRange);
    dlg.setOption(QAbstractPrintDialog::PrintCurrentPage);
    if (execPrintDialog(dlg) != QDialog::Accepted) return;
    if (!jp::askGrayBoxes(this, m_ed->doc()->tooComplexPictureCount(), jp::GrayBoxJob::Print)) return;
    printDocument(m_ed, &printer, QJsonObject());
}

// ---------------- pictures ----------------
static QString imageFilter()
{
    return QCoreApplication::translate("MainWindow", "All Pictures (*.png *.jpg *.jpeg *.gif *.bmp *.tif *.tiff *.webp *.svg *.wmf *.emf *.ico *.pdf)") + QStringLiteral(";;") +
           QCoreApplication::translate("MainWindow", "All Files (*)");
}

// Which page of a PDF to place: the only one, or the one chosen from
// pictures of them all. -1 when cancelled.
static int choosePdfPage(QWidget *parent, const PdfDocument &pdf, const QString &name)
{
    const int pages = pdf.pageCount();
    if (pages <= 1) return pages == 1 ? 0 : -1;
    QDialog dlg(parent);
    dlg.setWindowTitle(QCoreApplication::translate("MainWindow", "Insert PDF Page"));
    auto *lay = new QVBoxLayout(&dlg);
    lay->addWidget(plainLabel(new QLabel(QCoreApplication::translate("MainWindow", "%1 has %2 pages. Choose the page to insert.").arg(name).arg(pages))));
    auto *list = new QListWidget;
    list->setViewMode(QListView::IconMode);
    list->setIconSize(QSize(120, 120));
    list->setResizeMode(QListView::Adjust);
    list->setMovement(QListView::Static);
    list->setMinimumSize(560, 380);
    // Pictures for the first 200 pages; the rest by number.
    for (int i = 0; i < pages; ++i) {
        QIcon icon;
        if (i < 200) {
            const QSizeF pt = pdf.pageSize(i);
            QSize px = pt.scaled(120, 120, Qt::KeepAspectRatio).toSize().expandedTo(QSize(1, 1));
            QImage img(px, QImage::Format_ARGB32_Premultiplied);
            img.fill(Qt::white);
            QPainter p(&img);
            p.drawImage(0, 0, pdf.render(i, px));
            p.setPen(QColor(160, 160, 160));
            p.drawRect(img.rect().adjusted(0, 0, -1, -1));
            p.end();
            icon = QIcon(QPixmap::fromImage(img));
        }
        auto *item = new QListWidgetItem(icon, QCoreApplication::translate("MainWindow", "Page %1").arg(i + 1));
        item->setData(Qt::UserRole, i);
        list->addItem(item);
    }
    list->setCurrentRow(0);
    lay->addWidget(list);
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    lay->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(list, &QListWidget::itemDoubleClicked, &dlg, &QDialog::accept);
    if (dlg.exec() != QDialog::Accepted || !list->currentItem()) return -1;
    return list->currentItem()->data(Qt::UserRole).toInt();
}

static bool readPicture(QWidget *parent, const QString &path, QByteArray *bytes, QString *fmt, QSize *px, int *page = nullptr, QByteArray *hash = nullptr, QString *passwordOut = nullptr)
{
    *bytes = readPictureBytes(path);
    if (bytes->isEmpty()) return false;
    int pdfPage = 0;
    QString pdfPassword;
    const auto wipePassword = qScopeGuard([&pdfPassword] { jp::crypto::wipe(pdfPassword); });
    if (QFileInfo(path).suffix().compare(QLatin1String("pdf"), Qt::CaseInsensitive) == 0 || PdfDocument::looksLikePdf(*bytes)) {
        // A PDF with a password asks for it first (a wrong one asks again, and Cancel stops).
        if (jp::unlockPdf(parent, QFileInfo(path).fileName(), *bytes, &pdfPassword) != jp::PdfUnlock::Opened) return false;
        const PdfDocument pdf(*bytes, pdfPassword);
        // The owner of the PDF asks that it not be copied: a request, so it is placed, with a note.
        if (pdf.isValid() && pdf.asksNotToBeCopied())
            if (auto *window = qobject_cast<QMainWindow *>(parent ? parent->window() : nullptr))
                window->statusBar()->showMessage(QCoreApplication::translate("MainWindow", "%1 asks not to be copied. It is placed all the same.").arg(QFileInfo(path).fileName()), 8000);
        if (passwordOut) *passwordOut = QString(pdfPassword.constData(), pdfPassword.size());
        pdfPage = pdf.isValid() ? choosePdfPage(parent, pdf, QFileInfo(path).fileName()) : -1;
        if (pdfPage < 0) return false;
    }
    if (page) *page = pdfPage;
    return readPictureFile(path, pdfPage, bytes, fmt, px, hash, pdfPassword);
}

// A picture file as an image of the publication: copied in, linked to its
// file, or both.
static QString addPicture(Document *d, const QString &path, const QByteArray &bytes, const QString &fmt, int page, PictureInsert how, const QByteArray &hash)
{
    if (how == PictureInsert::Embed) return d->addImage(bytes, fmt, path);
    return d->addLinkedImage(bytes, fmt, path, how == PictureInsert::EmbedAndLink, page, QImage(), hash);
}

void MainWindow::insertPictureFromFile(const QString &replaceItemId, const QPointF &at)
{
    PictureInsert how = PictureInsert::Embed;
    const QStringList paths = askPicturePaths(this, replaceItemId.isEmpty() ? tr("Insert Picture") : tr("Change Picture"),
                                              Settings::get().value("dirs/pictures", QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).toString(),
                                              imageFilter(), replaceItemId.isEmpty(), &how);
    if (paths.isEmpty()) return;
    Settings::get().setValue("dirs/pictures", QFileInfo(paths.first()).absolutePath());
    if (!replaceItemId.isEmpty()) {
        auto *pic = dynamic_cast<PictureItem *>(m_ed->doc()->item(replaceItemId));
        QByteArray bytes, hash;
        QString fmt;
        QSize px;
        int page = 0;
        if (!pic || !readPicture(this, paths.first(), &bytes, &fmt, &px, &page, &hash)) return;
        // (The picture keeps its size, place, crop, shape, border, effects, and colors; see changePictureTo.)
        const QString imageId = addPicture(m_ed->doc(), paths.first(), bytes, fmt, page, how, hash);
        changePictureTo(m_ed, pic->id, imageId);
        return;
    }
    insertFiles(paths, at, how);
}

// Graphics Manager > Change Link: the picture is tied to another file.
void MainWindow::changePictureLink(const QString &pictureId)
{
    auto *pic = dynamic_cast<PictureItem *>(m_ed->doc()->item(pictureId));
    if (!pic) return;
    // (The old file's folder is looked at only when its link is followed.)
    const ImageData old = m_ed->doc()->images.value(pic->imageId);
    const QString from = old.followed ? QFileInfo(old.sourcePath).absolutePath() : QString();
    const QStringList paths = askPicturePaths(this, tr("Change Link"),
                                              !from.isEmpty() && QDir(from).exists() ? from : Settings::get().value("dirs/pictures", QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).toString(),
                                              imageFilter(), false, nullptr);
    if (paths.isEmpty()) return;
    Settings::get().setValue("dirs/pictures", QFileInfo(paths.first()).absolutePath());
    QByteArray bytes;
    QString fmt;
    QSize px;
    int page = 0;
    QString password;
    const auto wipePassword = qScopeGuard([&password] { jp::crypto::wipe(password); });
    if (readPicture(this, paths.first(), &bytes, &fmt, &px, &page, nullptr, &password)) m_ed->changeLink(pictureId, paths.first(), page, nullptr, password);
}

void MainWindow::insertFiles(const QStringList &paths, const QPointF &atIn, PictureInsert how)
{
    Document *d = m_ed->doc();
    const QSizeF ps = d->pageSize();
    QPointF at = atIn;
    m_ed->beginChange(tr("Insert Picture"));
    QStringList made, problems, notes;
    // Several pictures at once go to the picture tray on the scratch area.
    int pictures = 0;
    for (const QString &path : paths) {
        const QString suffix = QFileInfo(path).suffix().toLower();
        pictures += !isInsertableTextSuffix(suffix);
    }
    const bool toTray = pictures > 1 && atIn.x() < 0 && m_ed->view.scratch && m_ed->masterView().isEmpty();
    for (const QString &path : paths) {
        const QString suffix = QFileInfo(path).suffix().toLower();
        if (isInsertableTextSuffix(suffix)) {
            auto t = std::static_pointer_cast<TextItem>(m_ed->newTextBox(QRectF(at.x() < 0 ? ps.width() * 0.15 : at.x(), at.y() < 0 ? ps.height() * 0.2 : at.y(), ps.width() * 0.7, ps.height() * 0.5)));
            QString problem;
            QString note;
            if (!loadTextFileInto(d->storyDoc(t->storyId), path, &problem, &note)) {
                d->removeStory(t->storyId);
                problems << problem;
                continue;
            }
            if (!note.isEmpty()) notes << note;
            m_ed->surfaceItems().push_back(t);
            made << t->id;
            continue;
        }
        QByteArray bytes, hash;
        QString fmt;
        QSize px;
        int page = 0;
        if (!readPicture(this, path, &bytes, &fmt, &px, &page, &hash)) continue;
        auto pic = std::make_shared<PictureItem>();
        pic->imageId = addPicture(d, path, bytes, fmt, page, how, hash);
        // Natural size from the picture's resolution (96 dpi if unknown), limited to the page.
        double dpi = 96;
        if (fmt != "svg" && fmt != "wmf" && fmt != "emf" && fmt != "pdf") {
            // The resolution is read from the header; no pixel is decoded for it. (A kind whose header doesn't hold it gives it from the picture the publication draws, decoded once and kept.)
            int dpm = 0;
            if (!pictureHeaderResolution(bytes, &dpm)) dpm = d->image(pic->imageId).dotsPerMeterX();
            else if (dpm <= 0) dpm = QImage(1, 1, QImage::Format_Mono).dotsPerMeterX();   // none in the file: what a picture read without one has
            if (dpm > 0) dpi = dpm * 0.0254;
            if (dpi < 30 || dpi > 2400) dpi = 96;
        }
        QSizeF sz(px.width() * 72.0 / dpi, px.height() * 72.0 / dpi);
        if (sz.isEmpty()) sz = QSizeF(144, 144);
        const QSizeF maxSz = ps * 0.8;
        if (sz.width() > maxSz.width() || sz.height() > maxSz.height()) sz.scale(maxSz, Qt::KeepAspectRatio);
        QPointF tl = at.x() < 0 ? QPointF((ps.width() - sz.width()) / 2, (ps.height() - sz.height()) / 2) : at;
        pic->rect = QRectF(tl, sz);
        pic->imgRect = QRectF(QPointF(0, 0), sz);
        if (toTray) d->scratch.push_back(pic);
        else m_ed->surfaceItems().push_back(pic);
        made << pic->id;
        if (at.x() >= 0) at += QPointF(18, 18);
    }
    m_ed->endChange();
    if (toTray) {
        m_ed->arrangeThumbnails();
        Q_EMIT m_ed->status(tr("%1 pictures are on the scratch area beside the page. Drag them onto the page, or onto a picture to swap.").arg(pictures));
    }
    m_ed->select(made);
    if (!problems.isEmpty()) notice(tr("Insert File"), problems.join(QStringLiteral("\n\n")), true);
    if (!notes.isEmpty()) notice(tr("Insert File"), notes.join(QStringLiteral("\n\n")), false);
}

void MainWindow::insertTextFile(const QString &path)
{
    QString note;
    const QString problem = jp::insertTextFile(this, m_ed, path, &note);
    if (!problem.isEmpty()) notice(tr("Insert File"), problem, true);
    else if (!note.isEmpty()) notice(tr("Insert File"), note, false);
}

void MainWindow::editTextArt(const QString &id) { textArtTextDialog(this, m_ed, id); }

// Insert > Equation: the line is typed in the dialog the other programs have, and the equation is put in the middle of the page.
void MainWindow::insertEquationDialog() { equationDialog(QString()); }

void MainWindow::equationDialog(const QString &pick)
{
    // (an equation that is selected by itself is changed)
    if (Item *one = m_ed->single(); one && one->type() == ItemType::Equation) {
        editEquationWith(one->id, pick);
        return;
    }
    QString line;
    QByteArray markup;
    EquationForm form = equationLinearSetting() ? EquationForm::Linear : EquationForm::Professional;
    if (!askEquationMarkup(this, tr("Insert Equation"), &line, &markup, &form, pick)) return;
    if (jp::insertEquationMarkup(m_ed, markup, line, form == EquationForm::Linear).isEmpty()) statusBar()->showMessage(tr("An equation can't be put here."), 6000);
}

// An equation is changed in the same dialog, from the markup it has (one a file brought is written in UnicodeMath or LaTeX there).
void MainWindow::editEquation(QString id) { editEquationWith(id, QString()); }

void MainWindow::editEquationWith(QString id, const QString &pick)
{
    auto *w = dynamic_cast<EquationItem *>(m_ed->doc()->item(id));
    if (!w) return;
    QString line = w->linear;
    QByteArray markup = w->markup;
    EquationForm form = w->linearForm ? EquationForm::Linear : EquationForm::Professional;
    const QString before = w->linear;
    const QByteArray beforeMarkup = w->markup;
    const bool beforeLinear = w->linearForm;
    if (!askEquationMarkup(this, tr("Edit Equation"), &line, &markup, &form, pick)) return;
    if (!changeEquationMarkup(m_ed, id, markup, line, form == EquationForm::Linear) && !(markup == beforeMarkup && line.trimmed() == before.trimmed() && (form == EquationForm::Linear) == beforeLinear))
        statusBar()->showMessage(tr("This equation can't be changed."), 6000);
}

// ---------------- context menu ----------------
void MainWindow::contextMenu(const QPoint &global)
{
    if (m_menuOpen) return;   // the Menu key arrives twice on some systems
    refreshUi();   // what the commands may do is up to date, not as of the last timer tick
    QMenu menu(this);
    const QString kind = m_ed->selectionKind();
    if (m_ed->isEditingText()) {
        // Spelling suggestions for the misspelled word under the caret.
        addSpellingSuggestions(menu, m_ed);
        addGrammarSuggestions(menu, m_ed);
        menu.addAction(act("edit.cut"));
        menu.addAction(act("edit.copy"));
        menu.addAction(act("edit.paste"));
        menu.addAction(act("edit.pasteText"));
        menu.addAction(act("edit.pasteCells"));
        menu.addSeparator();
        menu.addAction(act("fmt.fontDialog"));
        menu.addAction(act("para.dialog"));
        menu.addAction(act("para.bulletsDialog"));
        menu.addAction(act("list.selectNumbers"));
        menu.addSeparator();
        menu.addAction(act("ins.link"));
        menu.addAction(act("rev.thesaurus"));
        menu.addAction(act("shape.textOptions"));
        jp::addTextFitMenu(&menu, m_ed, true);
        menu.addSeparator();
        menu.addAction(act(dynamic_cast<TableItem *>(m_ed->doc()->item(m_ed->textTarget().itemId)) ? "tbl.format" : "obj.format"));
    } else if (!kind.isEmpty()) {
        menu.addAction(act("edit.cut"));
        menu.addAction(act("edit.copy"));
        menu.addAction(act("edit.paste"));
        menu.addAction(act("edit.duplicate"));
        menu.addAction(act("edit.duplicateMany"));
        menu.addAction(act("edit.delete"));
        menu.addSeparator();
        if (kind == "multi") menu.addAction(act("arr.group"));
        if (kind == "group") menu.addAction(act("arr.ungroup"));
        if (m_ed->canRegroup()) menu.addAction(act("arr.regroup"));
        QMenu *order = menu.addMenu(icon("layers"), tr("Order"));
        order->addAction(act("arr.front"));
        order->addAction(act("arr.forward"));
        order->addAction(act("arr.backward"));
        order->addAction(act("arr.back"));
        QMenu *wrap = menu.addMenu(icon("wrap-text"), tr("Wrap Text"));
        for (const char *id : {"wrap.none", "wrap.square", "wrap.tight", "wrap.through", "wrap.topBottom", "wrap.inline"}) wrap->addAction(act(id));
        if (kind == "picture") {
            menu.addSeparator();
            jp::addChangePictureMenu(&menu, tr("Change Picture"), act("pic.change"), act("pic.changeClipboard"));
            menu.addAction(act("pic.crop"));
            menu.addAction(act("pic.saveAs"));
            menu.addAction(act("pic.caption"));
            if (act("pic.toShapes")->isEnabled()) menu.addAction(act("pic.toShapes"));
        }
        if (kind == "text") {
            menu.addSeparator();
            menu.addAction(act("tb.link"));
            menu.addAction(act("tb.break"));
        }
        if (kind == "text" || kind == "shape") {
            menu.addAction(act("shape.textOptions"));
            jp::addTextFitMenu(&menu, m_ed, true);
        }
        if (kind == "shape") menu.addAction(act("shape.addText"));
        if (kind == "textart") menu.addAction(act("wa.edit"));
        menu.addSeparator();
        menu.addAction(act("obj.lock"));
        menu.addAction(act("obj.saveBlock"));
        menu.addAction(act("obj.formatPane"));
        menu.addAction(act(kind == "table" ? "tbl.format" : "obj.format"));
        menu.addAction(act("ins.link"));
        menu.addAction(act("comment.new"));
        // What the menu of an object has in every program, and this one lacked: Size and Position.
        jp::ObjectMenuActions entries;
        entries.cut = act("edit.cut");
        entries.copy = act("edit.copy");
        entries.paste = act("edit.paste");
        entries.front = act("arr.front");
        entries.forward = act("arr.forward");
        entries.backward = act("arr.backward");
        entries.back = act("arr.back");
        entries.sizePosition = act("obj.sizePos");
        entries.format = act(kind == "table" ? "tbl.format" : "obj.format");
        jp::completeObjectMenu(&menu, entries);
    } else {
        menu.addAction(act("edit.paste"));
        menu.addSeparator();
        menu.addAction(act("comment.new"));
        menu.addSeparator();
        menu.addAction(act("page.insert"));
        menu.addAction(act("page.insertDup"));
        menu.addAction(act("page.delete"));
        menu.addSeparator();
        menu.addAction(act("pd.pageSetup"));
        menu.addAction(act("pd.guidesDialog"));
        QMenu *zoom = menu.addMenu(icon("zoom-in"), tr("Zoom"));
        zoom->addAction(act("zoom.page"));
        zoom->addAction(act("zoom.width"));
        zoom->addAction(act("zoom.100"));
    }
    m_menuOpen = true;
    menu.exec(global);
    m_menuOpen = false;
}

void MainWindow::screenshotTo(const QString &path)
{
    refreshUi();
    grab().save(path);
}

namespace {
class FileOpener : public QObject {
public:
    using QObject::QObject;
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() != QEvent::FileOpen) return QObject::eventFilter(o, e);
        const QString path = static_cast<QFileOpenEvent *>(e)->file();
        if (path.isEmpty()) return false;
        // Into a window that is still empty, else a new one.
        MainWindow *target = nullptr;
        for (QWidget *top : QApplication::topLevelWidgets())
            if (auto *mw = qobject_cast<MainWindow *>(top))
                if (mw->isVisible() && mw->editor()->filePath().isEmpty() && !mw->editor()->isModified()) target = mw;
        if (!target) {
            target = new MainWindow();
            target->setAttribute(Qt::WA_DeleteOnClose);
            target->show();
        }
        target->openFile(path);
        target->raise();
        target->activateWindow();
        return true;
    }
};
} // namespace

void installFileOpenHandler(QObject *app) { app->installEventFilter(new FileOpener(app)); }

} // namespace jp
