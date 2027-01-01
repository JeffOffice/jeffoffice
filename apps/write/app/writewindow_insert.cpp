// JeffWrite's Insert tab, the parts that are not pictures, tables, notes, or fields: symbols and special characters, and the pages and breaks (the work on the document is
// core/insertops.h and core/editops.h).

#include "app/writewindow.h"

#include "app/icons.h"
#include "app/plaintext.h"
#include "app/settings.h"
#include "app/pageview.h"
#include "app/ribbon.h"
#include "app/ribbonbuilder.h"
#include "app/textdialogs.h"
#include "app/framedialog.h"
#include "app/reviewpane.h"
#include "core/dropcapops.h"
#include "core/frameops.h"
#include "core/editops.h"
#include "core/insertops.h"
#include "core/linkops.h"
#include "text/textprops.h"
#include "app/writedialogs.h"
#include "app/blockgallery.h"
#include "app/pagepaint.h"
#include "core/blockops.h"

#include <QAction>
#include <QMessageBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QPainter>
#include <QStandardPaths>
#include <QStatusBar>
#include <QDesktopServices>
#include <QUrl>
#include <QGridLayout>
#include <QMenu>
#include <QToolButton>
#include <QWidgetAction>

namespace jp {

namespace {

// A block drawn the way a page of it is: its first page, from just inside the margins, at the size of a gallery cell.
QImage blockPreviewImage(const jp::BlockEntry &e, const QSize &size, qreal dpr)
{
    const auto doc = write::WriteDoc::fromDocx(e.data);
    if (!doc) return QImage();
    const auto page = doc->pager().materialize(0);
    if (!page) return QImage();
    QImage img(QSize(qRound(size.width() * dpr), qRound(size.height() * dpr)), QImage::Format_RGB32);
    img.fill(Qt::white);
    img.setDevicePixelRatio(dpr);
    QPainter p(&img);
    const double k = size.width() / 250.0;
    p.scale(k, k);
    p.translate(-62, -62);
    LayoutCache cache;
    write::paintPage(&p, *page, &cache, write::PageDrawing());
    return img;
}

} // namespace

bool WriteWindow::insertSavedBlock(const jp::BlockInfo &info, const QByteArray &data)
{
    if (!m_doc || refuseIfReadOnly()) return false;
    if (m_view->inNote()) {
        statusBar()->showMessage(tr("A saved block can be put in the text of the document, or in a header or a footer, not in a note."), 6000);
        return false;
    }
    QTextCursor c = m_view->cursor();
    QString why;
    const write::WriteDoc::StepName stepName(*m_doc, tr("Saved Block"));
    // (A header or a footer takes no page break: insertPageBreak leaves one out there, so a block set on a page of its own goes in as a paragraph of its own.)
    if (!write::insertBlock(*m_doc, c, data, info.insertAs, &why)) {
        statusBar()->showMessage(why, 6000);
        return false;
    }
    m_view->showCursor(c);
    m_view->setFocus(Qt::OtherFocusReason);
    return true;
}

void WriteWindow::saveSelectionAsBlock()
{
    if (!m_doc) return;
    const QTextCursor sel = m_view->cursor();
    QString why;
    QStringList leftOut;
    const QByteArray bytes = write::blockFromSelection(*m_doc, sel, &why, &leftOut);
    if (bytes.isEmpty()) {
        statusBar()->showMessage(why, 6000);
        return;
    }
    if (!leftOut.isEmpty() && plainQuestion(this, tr("Save as a Block"), leftOut.join(QLatin1Char(' ')) + QStringLiteral("\n\n") + tr("Save the block anyway?")) != QMessageBox::Yes) return;
    jp::BlockInfo info;
    info.name = write::suggestedBlockName(sel);
    info.gallery = jp::kBlocksGallery;
    info.format = QStringLiteral("docx");
    if (!jp::saveBlockBox(this, &info)) return;
    if (jp::saveBlock(this, info, bytes)) statusBar()->showMessage(tr("Saved \"%1\" to %2.").arg(info.name, jp::blockGalleryName(info.gallery)), 5000);
    m_view->setFocus(Qt::OtherFocusReason);
}

// A cover page, a table, or a text box saved from the document: what is selected (a text box selected as an object is taken by the mark of it in the text; with a cover page and no selection, the
// cover page the document has) goes to the gallery of its kind, under the name the person gives.
bool WriteWindow::saveToOwnGallery(const QString &gallery)
{
    if (!m_doc) return false;
    QTextCursor sel = m_view->cursor();
    const bool cover = gallery == jp::kCoverPagesGallery, table = gallery == jp::kTablesGallery;
    if (!table && !cover && !sel.hasSelection()) {
        const int object = m_view->selectedPicture();
        if (object >= 0) {
            sel.setPosition(object);
            sel.setPosition(object + 1, QTextCursor::KeepAnchor);
        }
    }
    if (cover && !sel.hasSelection() && !write::selectCoverPage(*m_doc, &sel)) {
        statusBar()->showMessage(tr("Select the cover page first, with its page break."), 6000);
        return false;
    }
    if (table && !write::selectionHoldsTable(sel)) {
        statusBar()->showMessage(tr("Select a table first."), 6000);
        return false;
    }
    if (gallery == jp::kTextBoxesGallery && !write::selectionHoldsTextBox(sel)) {
        statusBar()->showMessage(tr("Select a text box first."), 6000);
        return false;
    }
    QString why;
    QStringList leftOut;
    const QByteArray bytes = write::blockFromSelection(*m_doc, sel, &why, &leftOut);
    if (bytes.isEmpty()) {
        statusBar()->showMessage(why, 6000);
        return false;
    }
    if (!leftOut.isEmpty() && plainQuestion(this, tr("Save as a Block"), leftOut.join(QLatin1Char(' ')) + QStringLiteral("\n\n") + tr("Save the block anyway?")) != QMessageBox::Yes) return false;
    jp::BlockInfo info;
    info.name = write::suggestedBlockName(sel);
    info.gallery = gallery;
    info.format = QStringLiteral("docx");
    info.insertAs = cover ? jp::BlockInsert::Page : jp::BlockInsert::Content;
    if (!jp::saveBlockBox(this, &info)) return false;
    const bool saved = jp::saveBlock(this, info, bytes);
    if (saved) statusBar()->showMessage(tr("Saved \"%1\" to %2.").arg(info.name, jp::blockGalleryName(info.gallery)), 5000);
    m_view->setFocus(Qt::OtherFocusReason);
    return saved;
}

bool WriteWindow::insertOwnBlock(const jp::BlockInfo &info, const QByteArray &data)
{
    if (info.gallery != jp::kCoverPagesGallery) return insertSavedBlock(info, data);
    if (!m_doc || refuseIfReadOnly()) return false;
    QString why;
    const write::WriteDoc::StepName stepName(*m_doc, tr("Cover Page"));
    m_view->leaveHeaderFooter();
    m_view->leaveNote();
    const bool ok = write::insertCoverPageBlock(*m_doc, data, &why);
    if (!ok) statusBar()->showMessage(why, 8000);
    m_view->setFocus(Qt::OtherFocusReason);
    return ok;
}

// The list of the person's own blocks of one gallery, a submenu under the built-in designs, with the command that saves one.
QMenu *WriteWindow::ownBlocksMenu(QWidget *owner, const QString &gallery, const QString &title, QAction *save)
{
    QMenu *menu = jp::blocksMenu(owner, gallery, QStringLiteral("docx"), blockPreviewImage, [this](const jp::BlockInfo &info, const QByteArray &data) { insertOwnBlock(info, data); },
                                 {save, act("insert.manageBlocks")});
    menu->setTitle(title);
    return menu;
}

// F3: the Text Shortcut typed before the caret becomes its block.
void WriteWindow::expandTextShortcut()
{
    if (!m_doc || refuseIfReadOnly() || m_view->inHeaderFooter() || m_view->inNote()) return;
    jp::BlockLibrary &lib = jp::BlockLibrary::shared();
    lib.load();
    QTextCursor c = m_view->cursor();
    QString why;
    if (write::expandShortcut(*m_doc, c, lib, &why)) m_view->showCursor(c);
    else statusBar()->showMessage(why.isEmpty() ? tr("No Text Shortcut ends just before the cursor.") : why, 5000);
}

void WriteWindow::createInsertActions()
{
    auto edit = [this](const std::function<void(write::WriteDoc &, QTextCursor &)> &fn) {
        if (!m_doc) return;
        fn(*m_doc, m_view->cursor());
        m_view->setFocus(Qt::OtherFocusReason);
        m_view->viewport()->update();
    };
    mk("insert.symbol", tr("Symbol…"), "omega", QKeySequence(), [this] {
        SymbolExtras extras;
        extras.keyOf = [this](const QString &ch, const QString &font) { return symbolKeyOf(ch, font); };
        extras.assignKey = [this](const QString &ch, const QString &font, const QKeySequence &key, QString *problem) { return assignSymbolKey(ch, font, key, problem); };
        const QString own = m_doc ? m_view->cursor().charFormat().stringProperty(tp::Language) : QString();
        extras.autoCorrectLanguage = !own.isEmpty() ? own : m_doc && !m_doc->proofingLanguage().isEmpty() ? m_doc->proofingLanguage() : QStringLiteral("en-US");
        symbolDialog(this, [this](QWidget *, const QString &ch, const QString &font) {
            if (!m_doc || refuseIfReadOnly()) return false;
            write::insertSymbol(*m_doc, m_view->cursor(), ch, font);
            rememberSymbol(ch, font);
            return true;
        }, extras);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    struct Special {
        const char *id;
        const char *text;
        ushort ch;
        const char *icon;
        Qt::Key key;
        int mods;
    };
    // (A tab and a paragraph mark are typed, not inserted from here.)
    static const Special specials[] = {
        {"nbsp", QT_TR_NOOP("Nonbreaking Space"), 0x00A0, "space", Qt::Key_Space, int(Qt::CTRL | Qt::SHIFT)},
        {"nbHyphen", QT_TR_NOOP("Nonbreaking Hyphen"), 0x2011, "minus", Qt::Key_Minus, int(Qt::CTRL | Qt::SHIFT)},
        {"optHyphen", QT_TR_NOOP("Optional Hyphen"), 0x00AD, "minus", Qt::Key_Minus, int(Qt::CTRL)},
        {"enDash", QT_TR_NOOP("En Dash"), 0x2013, "minus", Qt::Key(0), 0},
        {"emDash", QT_TR_NOOP("Em Dash"), 0x2014, "minus", Qt::Key(0), 0},
        {"enSpace", QT_TR_NOOP("En Space"), 0x2002, "space", Qt::Key(0), 0},
        {"emSpace", QT_TR_NOOP("Em Space"), 0x2003, "space", Qt::Key(0), 0},
        {"openDouble", QT_TR_NOOP("Opening Double Quotation Mark"), 0x201C, "quote", Qt::Key(0), 0},
        {"closeDouble", QT_TR_NOOP("Closing Double Quotation Mark"), 0x201D, "quote", Qt::Key(0), 0},
        {"openSingle", QT_TR_NOOP("Opening Single Quotation Mark"), 0x2018, "quote", Qt::Key(0), 0},
        {"closeSingle", QT_TR_NOOP("Closing Single Quotation Mark"), 0x2019, "quote", Qt::Key(0), 0},
        {"lineBreak", QT_TR_NOOP("Line Break"), 0x2028, "corner-down-left", Qt::Key(0), 0},
        {"noWidthBreak", QT_TR_NOOP("No-Width Optional Break"), 0x200B, "scissors", Qt::Key(0), 0},
        {"noWidthNoBreak", QT_TR_NOOP("No-Width Nonbreak"), 0x2060, "link", Qt::Key(0), 0},
    };
    for (const Special &s : specials) {
        const QString ch(QChar(s.ch));
        const QKeySequence key = s.key == Qt::Key(0) ? QKeySequence() : QKeySequence(s.mods | int(s.key));
        mk(QStringLiteral("insert.special.") + QLatin1String(s.id), QCoreApplication::translate("jp::WriteWindow", s.text), s.icon, key, [edit, ch] {
            edit([ch](write::WriteDoc &d, QTextCursor &c) { write::insertText(d, c, ch); });
        });
    }
    struct Cover {
        const char *id;
        const char *text;
        write::CoverDesign design;
    };
    static const Cover covers[] = {{"classic", QT_TR_NOOP("Classic"), write::CoverDesign::Classic}, {"band", QT_TR_NOOP("Band"), write::CoverDesign::Band},
                                   {"plain", QT_TR_NOOP("Plain"), write::CoverDesign::Plain}};
    for (const Cover &cover : covers) {
        const write::CoverDesign design = cover.design;
        mk(QStringLiteral("insert.cover.") + QLatin1String(cover.id), QCoreApplication::translate("jp::WriteWindow", cover.text), "file-text", QKeySequence(), [this, design] {
            if (!m_doc || refuseIfReadOnly()) return;
            QString why;
            m_view->leaveHeaderFooter();
            m_view->leaveNote();
            if (!write::insertCoverPage(*m_doc, design, &why)) statusBar()->showMessage(why, 8000);
            m_view->setFocus(Qt::OtherFocusReason);
        });
    }
    mk("insert.cover.remove", tr("Remove Current Cover Page"), "trash-2", QKeySequence(), [this] {
        if (!m_doc || refuseIfReadOnly()) return;
        write::removeCoverPage(*m_doc);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("insert.dropCap.none", tr("None"), "circle-slash", QKeySequence(), [this] {
        if (!m_doc || refuseIfReadOnly()) return;
        write::setDropCap(*m_doc, m_view->cursor(), write::DropCapSetup());
        m_view->setFocus(Qt::OtherFocusReason);
    }, true);
    mk("insert.dropCap.dropped", tr("Dropped"), "letter-text", QKeySequence(), [this] {
        if (!m_doc || refuseIfReadOnly()) return;
        write::DropCapSetup s = write::dropCapOf(m_view->cursor().block());
        if (s.lines <= 0) s.lines = 3;
        write::setDropCap(*m_doc, m_view->cursor(), s);
        m_view->setFocus(Qt::OtherFocusReason);
    }, true);
    mk("insert.dropCap.options", tr("Drop Cap Options…"), "type", QKeySequence(), [this] {
        if (!m_doc || refuseIfReadOnly()) return;
        write::dropCapDialog(this, m_doc.get(), &m_view->cursor());
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("para.frame", tr("Frame…"), "frame", QKeySequence(), [this] {
        if (!m_doc || refuseIfReadOnly()) return;
        QString report;
        write::frameDialog(this, m_doc.get(), &m_view->cursor(), &report);
        m_view->refresh();
        if (!report.isEmpty()) statusBar()->showMessage(report, 8000);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("para.insertFrame", tr("Insert Frame"), "frame", QKeySequence(), [this] {
        if (!m_doc || refuseIfReadOnly()) return;
        write::insertFrame(*m_doc, m_view->cursor());
        m_view->refresh();
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("insert.dateTime", tr("Date & Time…"), "calendar-clock", QKeySequence(), [this] {
        if (!m_doc || refuseIfReadOnly()) return;
        write::dateTimeDialog(this, m_doc.get(), m_view);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("insert.textFromFile", tr("Text from File…"), "file-input", QKeySequence(), [this] {
        if (!m_doc || refuseIfReadOnly()) return;
        QString path;
        if (m_textFileChooser) {
            path = m_textFileChooser();
        } else {
            const QString dir = Settings::get().value(QStringLiteral("dirs/open"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).toString();
            path = QFileDialog::getOpenFileName(this, tr("Insert Text from File"), dir,
                                                tr("Documents and text (*.docx *.docm *.doc *.rtf *.odt *.txt)") + QStringLiteral(";;") + tr("All Files (*)"));
        }
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly) || f.size() > write::kMostInsertedFile) {
            statusBar()->showMessage(tr("%1 can't be opened as text for the document.").arg(QFileInfo(path).fileName()), 8000);
            return;
        }
        QString why;
        if (!write::insertTextFromFile(*m_doc, m_view->cursor(), f.readAll(), &why)) statusBar()->showMessage(why, 8000);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("insert.saveBlock", tr("Save Selection as a Block…"), "package-plus", QKeySequence(), [this] { saveSelectionAsBlock(); });
    mk("insert.cover.save", tr("Save Selection to Cover Page Gallery…"), "package-plus", QKeySequence(), [this] { saveToOwnGallery(jp::kCoverPagesGallery); });
    mk("insert.ready.save", tr("Save Selection to Table Gallery…"), "package-plus", QKeySequence(), [this] { saveToOwnGallery(jp::kTablesGallery); });
    mk("insert.textBox.save", tr("Save Selection to Text Box Gallery…"), "package-plus", QKeySequence(), [this] { saveToOwnGallery(jp::kTextBoxesGallery); });
    mk("insert.manageBlocks", tr("Manage Saved Blocks…"), "package-open", QKeySequence(), [this] {
        jp::manageBlocksBox(this, QStringLiteral("docx"), blockPreviewImage, {jp::kCoverPagesGallery, jp::kTablesGallery, jp::kTextBoxesGallery});
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("insert.expandShortcut", tr("Expand Text Shortcut"), "zap", QKeySequence(Qt::Key_F3), [this] { expandTextShortcut(); });
    mk("insert.hyperlink", tr("Link…"), "link", QKeySequence(Qt::CTRL | Qt::Key_K), [this] {
        if (!m_doc) return;
        write::linkDialog(this, m_doc.get(), m_view);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("insert.removeHyperlink", tr("Remove Link"), "unlink", QKeySequence(), [this] {
        if (!m_doc) return;
        write::removeHyperlink(*m_doc, m_view->cursor().position());
        m_view->setFocus(Qt::OtherFocusReason);
    });
    connect(m_view, &write::PageView::linkFollowed, this, [this](const QString &address, const QString &shown) {
        if (write::linkNeedsAsking(address, shown)) {
            const QString question = tr("Open %1?").arg(address);
            const bool yes = m_linkAsker ? m_linkAsker(question) : plainQuestion(this, tr("Open Link"), question) == QMessageBox::Yes;
            if (!yes) return;
        }
        if (m_linkOpener) m_linkOpener(address);
        else QDesktopServices::openUrl(QUrl(address, QUrl::TolerantMode));
    });
    mk("insert.blankPage", tr("Blank Page"), "file", QKeySequence(), [edit] { edit([](write::WriteDoc &d, QTextCursor &c) { write::insertBlankPage(d, c); }); });
    mk("layout.columnBreak", tr("Column"), "columns-2", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Return), [edit] {
        edit([](write::WriteDoc &d, QTextCursor &c) { write::insertText(d, c, QString(flow::kColumnBreak)); });
    });
    struct Kind {
        const char *id;
        const char *text;
        const char *type;
    };
    static const Kind kinds[] = {{"continuous", QT_TR_NOOP("Continuous"), "continuous"}, {"evenPage", QT_TR_NOOP("Even Page"), "evenPage"}, {"oddPage", QT_TR_NOOP("Odd Page"), "oddPage"}};
    for (const Kind &k : kinds) {
        const QString type = QString::fromLatin1(k.type);
        mk(QStringLiteral("layout.sectionBreak.") + QLatin1String(k.id), QCoreApplication::translate("jp::WriteWindow", k.text), "section", QKeySequence(),
           [edit, type] { edit([type](write::WriteDoc &d, QTextCursor &c) { write::insertSectionBreak(d, c, type); }); });
    }
}

void WriteWindow::insertRibbonParts(RibbonParts &parts)
{
    parts.menus[QStringLiteral("savedBlocks")] = [this](QWidget *owner) {
        return jp::blocksMenu(owner, jp::kBlocksGallery, QStringLiteral("docx"), blockPreviewImage,
                              [this](const jp::BlockInfo &info, const QByteArray &data) { insertSavedBlock(info, data); },
                              {act("insert.saveBlock"), act("insert.manageBlocks"), act("insert.expandShortcut")});
    };
    // Saved blocks go in at the caret in the header or footer as they do in the text (a block set on a page of its own goes in as a paragraph of its own).
    parts.menus[QStringLiteral("headerBlocks")] = [this](QWidget *owner) {
        return jp::blocksMenu(owner, jp::kBlocksGallery, QStringLiteral("docx"), blockPreviewImage, [this](const jp::BlockInfo &info, const QByteArray &data) { insertSavedBlock(info, data); },
                              {act("insert.saveBlock"), act("insert.manageBlocks")});
    };
    // The built-in cover pages and text boxes, then the person's own.
    parts.menus[QStringLiteral("coverPages")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        for (const char *id : {"insert.cover.classic", "insert.cover.band", "insert.cover.plain"}) m->addAction(act(QString::fromLatin1(id)));
        m->addSeparator();
        m->addMenu(ownBlocksMenu(m, jp::kCoverPagesGallery, tr("Your Cover Pages"), act("insert.cover.save")));
        m->addSeparator();
        m->addAction(act("insert.cover.remove"));
        return m;
    };
    parts.menus[QStringLiteral("textBoxes")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        m->addAction(act("insert.textBox.draw"));
        m->addSeparator();
        for (const char *id : {"insert.textBox.simple", "insert.textBox.plain"}) m->addAction(act(QString::fromLatin1(id)));
        m->addSeparator();
        for (const char *id : {"insert.textBox.sidebar", "insert.textBox.quote", "insert.textBox.band", "insert.textBox.note"}) m->addAction(act(QString::fromLatin1(id)));
        m->addSeparator();
        m->addMenu(ownBlocksMenu(m, jp::kTextBoxesGallery, tr("Your Text Boxes"), act("insert.textBox.save")));
        return m;
    };
    // Symbol: the symbols used lately to click, then More Symbols.
    parts.menus[QStringLiteral("symbolMenu")] = [this](QWidget *owner) {
        auto *sm = new QMenu(owner);
        connect(sm, &QMenu::aboutToShow, this, [this, sm] {
            sm->clear();
            const QStringList recents = recentSymbols();
            if (!recents.isEmpty()) {
                auto *panel = new QWidget(sm);
                auto *grid = new QGridLayout(panel);
                grid->setContentsMargins(6, 6, 6, 6);
                grid->setSpacing(2);
                for (int i = 0; i < recents.size() && i < 20; ++i) {
                    const QString ch = recents[i].section(QLatin1Char('\t'), 0, 0), family = recents[i].section(QLatin1Char('\t'), 1);
                    auto *b = new QToolButton(panel);
                    b->setText(ch);
                    QFont f = b->font();
                    if (!family.isEmpty()) f.setFamily(family);
                    f.setPointSize(13);
                    b->setFont(f);
                    b->setFixedSize(30, 30);
                    b->setAutoRaise(true);
                    connect(b, &QToolButton::clicked, this, [this, sm, ch, family] {
                        sm->close();
                        if (!m_doc || refuseIfReadOnly()) return;
                        write::insertSymbol(*m_doc, m_view->cursor(), ch, family);
                        rememberSymbol(ch, family);
                        m_view->setFocus(Qt::OtherFocusReason);
                    });
                    grid->addWidget(b, i / 5, i % 5);
                }
                auto *wa = new QWidgetAction(sm);
                wa->setDefaultWidget(panel);
                sm->addAction(wa);
                sm->addSeparator();
            }
            sm->addAction(act("insert.symbol"));
        });
        return sm;
    };
}

// The most paragraphs that are looked at to say whether a selection is in a frame already (a selection of a whole long document is not read each time the caret moves); Insert Frame looks at all.
static constexpr int kMostFrameParagraphsLooked = 400;

QString WriteWindow::frameBlocker(bool inserting) const
{
    if (!m_doc) return QString();
    if (isReadOnly()) return QCoreApplication::translate("AppWindow", "This file is open for reading only. Use Save a Copy, or Save As, to make a copy you can change.");
    const bool inComment = m_review && focusWidget() && m_review->isAncestorOf(focusWidget());
    const QVector<QTextBlock> blocks = inComment || m_view->inHeaderFooter() || m_view->inNote() || m_view->editingShapeText() ? QVector<QTextBlock>() : write::frameableBlocks(*m_doc, m_view->cursor());
    if (blocks.isEmpty())
        return tr("A frame can be set only on paragraphs in the text of the document, not in a header, footer, note, table cell, text box, or comment. Put the caret in a paragraph of the text.");
    if (inserting) {
        for (int i = 0; i < blocks.size() && i < kMostFrameParagraphsLooked; ++i)
            if (!write::frameOf(*m_doc, blocks[i]).raw.isEmpty()) return tr("These paragraphs are already in a frame. Choose Frame to change it.");
    }
    return QString();
}

void WriteWindow::refreshFrameUi()
{
    for (const bool inserting : {false, true}) {
        QAction *a = act(inserting ? QStringLiteral("para.insertFrame") : QStringLiteral("para.frame"));
        if (!a) continue;
        const QString why = frameBlocker(inserting);
        a->setEnabled(m_doc && why.isEmpty());
        a->setToolTip(jp::plainToolTip(why.isEmpty() ? jp::withoutMnemonic(a->text()) : why));
        a->setStatusTip(jp::plainToolTip(why));
    }
}

void WriteWindow::refreshInsertUi()
{
    refreshFrameUi();
    // A header, a footer, or a note has no pages to break (nor a blank page); the characters go in any text.
    const bool pages = m_doc && !m_view->inHeaderFooter() && !m_view->inNote();
    for (const char *id : {"insert.cover.classic", "insert.cover.band", "insert.cover.plain"}) act(QString::fromLatin1(id))->setEnabled(m_doc != nullptr);
    act("insert.cover.save")->setEnabled(m_doc != nullptr);
    act("insert.cover.remove")->setEnabled(m_doc && write::hasCoverPage(*m_doc));
    {
        const bool inText = m_doc && !m_view->inHeaderFooter() && !m_view->inNote();
        const QTextBlock here = m_doc ? m_view->cursor().block() : QTextBlock();
        const write::DropCapSetup now = write::dropCapOf(here);
        const bool own = here.isValid() && here.blockFormat().intProperty(tp::DropCapLines) > 0;
        act("insert.dropCap.none")->setEnabled(inText && own);
        act("insert.dropCap.dropped")->setEnabled(inText && write::canHaveDropCap(here));
        act("insert.dropCap.options")->setEnabled(inText && (own || write::canHaveDropCap(here)));
        act("insert.dropCap.none")->setChecked(inText && now.lines <= 0);
        act("insert.dropCap.dropped")->setChecked(inText && now.lines > 0);
    }
    refreshObjectUi();
    act("insert.dateTime")->setEnabled(m_doc && !m_view->inHeaderFooter() && !m_view->inNote());
    act("insert.textFromFile")->setEnabled(m_doc && !m_view->inHeaderFooter() && !m_view->inNote());
    act("insert.saveBlock")->setEnabled(m_doc && m_view->cursor().hasSelection());
    // (F3 is on only where a Text Shortcut could be: the library file is there, and once it is read, it holds one. The file is not read just to show a command.)
    {
        const jp::BlockLibrary &lib = jp::BlockLibrary::shared();
        const bool any = lib.loaded() ? lib.count(jp::kShortcutsGallery) > 0 : QFileInfo::exists(lib.path());
        act("insert.expandShortcut")->setEnabled(m_doc && !m_view->inHeaderFooter() && !m_view->inNote() && any);
    }
    act("insert.hyperlink")->setEnabled(m_doc && !m_view->inHeaderFooter() && !m_view->inNote());
    act("insert.removeHyperlink")->setEnabled(m_doc && !m_view->inHeaderFooter() && !m_view->inNote() && write::hyperlinkAt(*m_doc, m_view->cursor().position()).valid());
    for (const char *id : {"insert.blankPage", "layout.columnBreak", "layout.sectionBreak.continuous", "layout.sectionBreak.evenPage", "layout.sectionBreak.oddPage"})
        act(QString::fromLatin1(id))->setEnabled(pages);
}

} // namespace jp
