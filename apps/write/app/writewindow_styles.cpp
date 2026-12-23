// JeffWrite's styles and the tools beside them: the Styles pane, Create Style and Modify Style, Update Style to Match Selection, the Copy Formatting, and Go To (the work on the
// document is core/styleops.h and core/gotoops.h).

#include "app/writewindow.h"
#include "app/writeoutlineview.h"

#include "app/pageview.h"
#include "app/appliedformatpane.h"
#include "app/stylespane.h"
#include "core/styleinspect.h"
#include "app/writedialogs.h"
#include "core/editops.h"
#include "core/styleops.h"

#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDockWidget>
#include <QListWidget>
#include <QStatusBar>

#include <algorithm>

namespace jp {

void WriteWindow::createStyleActions()
{
    mk("style.pane", tr("Styles Pane"), "palette", QKeySequence(Qt::CTRL | Qt::ALT | Qt::SHIFT | Qt::Key_S), [this] { showStylesPane(); });
    mk("style.inspectorPane", tr("Style Inspector"), "search", QKeySequence(), [this] { showStyleInspector(); });
    mk("style.new", tr("Create a Style…"), "plus", QKeySequence(), [this] { showStyleDialog(true); });
    mk("style.manage", tr("Manage Styles…"), "settings-2", QKeySequence(), [this] {
        if (!m_doc) return;
        m_view->leaveHeaderFooter();
        m_view->leaveNote();
        write::manageStylesDialog(this, m_doc.get());
        m_view->setFocus(Qt::OtherFocusReason);
        refreshUi();
    });
    mk("style.modify", tr("Modify Style…"), "pen-line", QKeySequence(), [this] { showStyleDialog(false); });
    mk("style.update", tr("Update Style to Match Selection"), "refresh-ccw", QKeySequence(), [this] {
        if (!m_doc) return;
        m_view->leaveHeaderFooter();
        m_view->leaveNote();
        QString why;
        if (!write::updateStyleToSelection(*m_doc, m_view->cursor(), &why) && !why.isEmpty()) statusBar()->showMessage(why, 8000);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    QAction *painter = mk("edit.formatPainter", tr("Copy Formatting"), "paintbrush", QKeySequence(), [this] {
        // A second click within the time of a double click keeps the painter on (a double click on the button does the same through its own event).
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (m_painter == PainterMode::Once && now - m_painterPicked < QApplication::doubleClickInterval()) {
            setPainterMode(PainterMode::Locked);
        } else if (m_painter != PainterMode::Off) {
            setPainterMode(PainterMode::Off);
        } else {
            setPainterMode(PainterMode::Once);
            m_painterPicked = now;
        }
        act(QStringLiteral("edit.formatPainter"))->setChecked(m_painter != PainterMode::Off);
    }, true);
    painter->setToolTip(tr("Copy Formatting: click to paint once, double-click to keep painting, and press Esc to stop."));
    mk("fmt.stopHighlighting", tr("Stop Highlighting"), "", QKeySequence(), [this] { stopHighlighting(); });
    act(QStringLiteral("fmt.stopHighlighting"))->setEnabled(false);
    mk("edit.copyFormat", tr("Copy Format"), "", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C), [this] {
        if (!m_doc) return;
        m_brush = write::copyFormat(*m_doc, m_view->cursor());
        if (m_brush.valid) statusBar()->showMessage(tr("Format copied. Select text and press Ctrl+Shift+V to paste it."), 8000);
    });
    mk("edit.pasteFormat", tr("Paste Format"), "", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_V), [this] {
        if (!m_doc) return;
        if (!m_brush.valid) {
            statusBar()->showMessage(tr("There is no format to paste yet. Select text and press Ctrl+Shift+C to copy its format."), 8000);
            return;
        }
        write::pasteFormat(*m_doc, m_view->cursor(), m_brush);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("edit.goTo", tr("Go To…"), "locate-fixed", QKeySequence(Qt::CTRL | Qt::Key_G), [this] {
        if (!m_doc) return;
        m_view->leaveHeaderFooter();
        m_view->leaveNote();
        write::goToDialog(this, m_doc.get(), m_view);
        m_view->setFocus(Qt::OtherFocusReason);
    });
}

void WriteWindow::showStylesPane()
{
    if (!m_styles) {
        m_stylesDock = new QDockWidget(tr("Styles"), this);
        m_stylesDock->setObjectName(QStringLiteral("stylesDock"));
        m_stylesDock->setFeatures(QDockWidget::DockWidgetClosable);
        m_styles = new StylesPane(this, m_stylesDock);
        m_stylesDock->setWidget(m_styles);
        addDockWidget(Qt::RightDockWidgetArea, m_stylesDock);
        resizeDocks({m_stylesDock}, {260}, Qt::Horizontal);
    }
    m_stylesDock->show();
    m_stylesDock->raise();
    m_styles->refresh();
    m_styles->list()->setFocus();
}

void WriteWindow::showStyleInspector()
{
    if (!m_inspector) {
        m_inspectorDock = new QDockWidget(tr("Style Inspector"), this);
        m_inspectorDock->setObjectName(QStringLiteral("styleInspectorDock"));
        m_inspectorDock->setFeatures(QDockWidget::DockWidgetClosable);
        m_inspector = new AppliedFormatPane({tr("Paragraph style"), tr("Character style"), tr("Text formatting")},
                                            {tr("Clear Paragraph Formatting"), tr("Clear Character Style"), tr("Clear Character Formatting")}, m_inspectorDock);
        m_inspectorDock->setWidget(m_inspector);
        addDockWidget(Qt::RightDockWidgetArea, m_inspectorDock);
        resizeDocks({m_inspectorDock}, {260}, Qt::Horizontal);
        // (The buttons act on the text the pane describes, wherever the caret is: in the text, a header, a footer, a note, or a text box. At a caret that is the run of letters around it.)
        connect(m_inspector, &AppliedFormatPane::clearRequested, this, [this](int section) {
            if (!m_doc || refuseIfReadOnly()) return;
            QTextCursor &c = m_view->cursor();
            if (section == 0) {
                write::clearDirectParagraphFormatting(*m_doc, c);
            } else {
                QTextCursor range = write::inspectedRange(c);
                if (section == 1) write::clearDirectCharacterStyles(*m_doc, range);
                else write::clearDirectCharacterFormatting(*m_doc, range);
            }
            m_view->setFocus(Qt::OtherFocusReason);
            refreshUi();
        });
    }
    m_inspectorDock->show();
    m_inspectorDock->raise();
    refreshStyleInspector();
}

void WriteWindow::refreshStyleInspector()
{
    if (!m_inspector) return;
    if (!m_doc) {
        for (int i = 0; i < m_inspector->sectionCount(); ++i) m_inspector->setSection(i, QString(), {}, false);
        return;
    }
    const write::AppliedFormatting a = write::appliedFormattingAt(*m_doc, m_view->cursor());
    const QString several = tr("Several styles in the selection");
    QString paragraph = a.mixedParagraphStyle ? several : a.paragraphStyleName;
    if (!a.tableStyleName.isEmpty()) paragraph += QLatin1Char('\n') + tr("Table style: %1").arg(a.tableStyleName);
    m_inspector->setSection(0, paragraph, a.paragraphDirect, !a.paragraphDirect.isEmpty());
    m_inspector->setSection(1, a.mixedCharacterStyle ? several : a.characterStyleName, {}, a.mixedCharacterStyle || !a.characterStyle.isEmpty(), tr("(none)"));
    m_inspector->setSection(2, a.mixedLook ? tr("Several looks in the selection") + QStringLiteral(": ") + a.characterDirect.join(QStringLiteral(", ")) : a.characterDirect.join(QStringLiteral(", ")), {}, !a.characterDirect.isEmpty(), tr("(nothing of its own)"));
}

// The Styles gallery picks out the style of the text at the caret or selected: the character style all of it has, where the gallery offers that one, else the style its paragraphs have.
// Nothing is picked out when the paragraphs have several, or while the words of a shape are typed in (the gallery is about the text of the document).
void WriteWindow::refreshStyleGallery()
{
    auto *gallery = qobject_cast<Gallery *>(m_styleGallery);
    if (!gallery) return;
    // (the tiles are made again only when the styles, or the document, are not those they were made of)
    if (m_galleryDoc != m_doc.get() || (m_doc && m_galleryStyles != m_doc->styleSheetRevision())) {
        m_galleryDoc = m_doc.get();
        m_galleryStyles = m_doc ? m_doc->styleSheetRevision() : 0;
        gallery->refresh();
    }
    QString id;
    if (m_doc && !m_view->shapeEditor()) {
        QTextCursor letter(m_view->cursor());   // (a cursor's format is that of the letter before it: the first one selected, not the one before the selection)
        if (letter.hasSelection()) letter.setPosition(letter.selectionStart() + 1);
        const QString character = letter.charFormat().stringProperty(tp::CharStyle);
        if (!character.isEmpty()) {
            const QVector<write::StyleEntry> entries = m_doc->styleEntries();
            const bool offered = std::any_of(entries.begin(), entries.end(), [&](const write::StyleEntry &e) { return e.character && e.quick && e.id == character; });
            const auto has = [&](const QTextCharFormat &f) { return f.stringProperty(tp::CharStyle) == character; };
            if (offered && m_view->everyRange([&](const QTextCursor &r) { return write::allSelected(r, has); })) id = QStringLiteral("c:") + character;
        }
        if (id.isEmpty()) {
            QTextCursor first(m_view->cursor());   // (a selection made downward can end where the next paragraph begins, which is not part of it)
            first.setPosition(first.selectionStart());
            const QString paragraph = write::paragraphStyleAt(*m_doc, first);
            const bool one = m_view->everyRange([&](const QTextCursor &r) {
                QTextCursor at(r);
                for (QTextBlock b = r.document()->findBlock(r.selectionStart()); b.isValid() && (b.position() < r.selectionEnd() || b.position() <= r.selectionStart()); b = b.next()) {
                    at.setPosition(b.position());
                    if (write::paragraphStyleAt(*m_doc, at) != paragraph) return false;
                }
                return true;
            });
            if (one) id = QStringLiteral("p:") + paragraph;
        }
    }
    gallery->setCurrent(id);
}

void WriteWindow::showStyleDialog(bool create, const QString &styleId)
{
    if (!m_doc) return;
    // (The styles are the text's: a header, footer, or note being edited is left first.)
    m_view->leaveHeaderFooter();
    m_view->leaveNote();
    const QString id = create ? QString() : !styleId.isEmpty() ? styleId : (m_styles && m_styles->isVisible() ? m_styles->chosenId() : write::paragraphStyleAt(*m_doc, m_view->cursor()));
    if (!create)
        for (const write::WriteDoc::ListStyleEntry &e : m_doc->listStyleEntries())
            if (e.id == id) {
                modifyListStyleDialog(id);
                return;
            }
    write::styleDialog(this, m_doc.get(), &m_view->cursor(), id);
    m_view->setFocus(Qt::OtherFocusReason);
    refreshUi();
}

void WriteWindow::setPainterMode(PainterMode mode)
{
    if (mode == m_painter) return;
    if (mode != PainterMode::Off && m_painter == PainterMode::Off) {
        // The look to paint is that of the selection (or of the paragraph the caret is in) when the painter is picked up.
        if (!m_doc) return;
        m_brush = write::copyFormat(*m_doc, m_view->cursor());
        if (!m_brush.valid) return;
        stopHighlighting();   // (highlighting and painting are not on together)
    }
    m_painter = mode;
    act(QStringLiteral("edit.formatPainter"))->setChecked(mode != PainterMode::Off);
    m_view->setTextDragAllowed(mode == PainterMode::Off && !m_highlighting);
    if (mode == PainterMode::Off) statusBar()->clearMessage();
    else statusBar()->showMessage(tr("Copy Formatting: select the text to paint. Press Esc to stop."));
}

void WriteWindow::startHighlighting(const QString &name)
{
    if (!m_doc) return;
    if (m_painter != PainterMode::Off) setPainterMode(PainterMode::Off);
    m_highlighting = true;
    m_highlightName = name;
    act(QStringLiteral("fmt.stopHighlighting"))->setEnabled(true);
    m_view->setTextDragAllowed(false);
    statusBar()->showMessage(tr("Highlighting: select the text to highlight. Choose Stop Highlighting or press Esc to stop."));
}

void WriteWindow::stopHighlighting()
{
    if (!m_highlighting) return;
    m_highlighting = false;
    m_highlightName.clear();
    act(QStringLiteral("fmt.stopHighlighting"))->setEnabled(false);
    m_view->setTextDragAllowed(m_painter == PainterMode::Off);
    statusBar()->clearMessage();
}

void WriteWindow::paintFormatNow()
{
    if (m_highlighting && m_doc && m_view->cursor().hasSelection() && !refuseIfReadOnly()) {
        const write::WriteDoc::StepName stepName(*m_doc, tr("Highlight"));
        write::setHighlight(*m_doc, m_view->cursor(), m_highlightName);
        m_view->setFocus(Qt::OtherFocusReason);
        return;
    }
    if (m_painter == PainterMode::Off || !m_doc) return;
    const write::WriteDoc::StepName stepName(*m_doc, tr("Paste Format"));
    write::pasteFormat(*m_doc, m_view->cursor(), m_brush);
    if (m_painter == PainterMode::Once) setPainterMode(PainterMode::Off);
    m_view->setFocus(Qt::OtherFocusReason);
}

// A double click on a style's name in the style area: the paragraph is selected, and the box that changes its style opens (the Styles pane's choice does not matter here).
void WriteWindow::styleNameActivated(int position)
{
    if (!m_doc || isReadOnly()) return;
    m_view->selectParagraphAt(position);
    showStyleDialog(false, write::paragraphStyleAt(*m_doc, m_view->cursor()));
    if (m_outlineOn) {
        m_outline->rebuild();
        m_outline->selectParagraphAt(position);
        m_outline->setFocus(Qt::OtherFocusReason);
    }
}

} // namespace jp
