// The expanded formula bar: the one-line bar is hidden and a box of several lines takes its place, showing and changing the same entry (Ctrl+Shift+U, or the arrow at the end of the bar). The one-line bar
// stays the model every command already works on; the box mirrors its text and cursor, hands the keyboard to it as its focus proxy (so a command that asks whether the bar has the focus is answered
// for the box), and says what is typed into it by the bar's own signal, so beginning, pointing, and finishing an entry are the code that serves the bar. Enter finishes the entry (Alt+Enter starts a new
// line in it), and Escape gives it up, as in the bar.

#include "app/crunchwindow.h"

#include "app/settings.h"
#include "app/crunchfilescreen.h"
#include "app/plaintext.h"

#include <QAction>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextCursor>
#include <QToolButton>

namespace jp {

namespace {
constexpr int kBoxLines = 4;   // (the lines the expanded bar shows)
}

void CrunchWindow::buildExpandedFormulaBar(QHBoxLayout *row)
{
    m_formulaBox = new QPlainTextEdit(m_formulaRow);
    m_formulaBox->setObjectName(QStringLiteral("formulaBarExpanded"));
    m_formulaBox->setAccessibleName(tr("Formula bar, expanded"));
    m_formulaBox->setAccessibleDescription(tr("What the selected cell holds, in several lines. Type here to change it, and press Enter. Alt+Enter starts a new line."));
    m_formulaBox->setTabChangesFocus(true);
    m_formulaBox->setFixedHeight(m_formulaBox->fontMetrics().lineSpacing() * kBoxLines + 14);
    m_formulaBox->hide();
    m_formulaBox->installEventFilter(this);
    row->addWidget(m_formulaBox, 1);
    row->setAlignment(m_formulaBox, Qt::AlignTop);
    m_expandButton = new QToolButton(m_formulaRow);
    m_expandButton->setObjectName(QStringLiteral("formulaBarExpand"));
    m_expandButton->setAutoRaise(true);
    m_expandButton->setFocusPolicy(Qt::NoFocus);   // (the cursor stays in what is being typed)
    m_expandButton->setArrowType(Qt::DownArrow);
    m_expandButton->setToolTip(jp::plainToolTip(tr("Expand Formula Bar")));
    m_expandButton->setAccessibleName(tr("Expand Formula Bar"));
    row->addWidget(m_expandButton);
    row->setAlignment(m_expandButton, Qt::AlignTop);
    connect(m_expandButton, &QToolButton::clicked, this, [this] { setFormulaBarExpanded(!formulaBarExpanded()); });
    // the bar is the model: what changes in it (a pointed cell, an inserted function, a cell chosen) shows in the box
    connect(m_formulaBar, &QLineEdit::textChanged, this, [this](const QString &text) {
        if (m_syncingBox || m_formulaBox->toPlainText() == text) return;
        m_syncingBox = true;
        m_formulaBox->setPlainText(text);
        m_syncingBox = false;
    });
    connect(m_formulaBar, &QLineEdit::cursorPositionChanged, this, [this](int, int at) {
        if (m_syncingBox || !formulaBarExpanded()) return;
        m_syncingBox = true;
        QTextCursor c = m_formulaBox->textCursor();
        c.setPosition(std::min(at, int(m_formulaBox->toPlainText().size())));
        m_formulaBox->setTextCursor(c);
        m_syncingBox = false;
    });
    // what is typed in the box is typed in the bar
    connect(m_formulaBox, &QPlainTextEdit::textChanged, this, [this] {
        if (m_syncingBox) return;
        const QString text = m_formulaBox->toPlainText();
        if (text == m_formulaBar->text()) return;
        m_syncingBox = true;
        m_formulaBar->setText(text);
        m_formulaBar->setCursorPosition(m_formulaBox->textCursor().position());
        m_syncingBox = false;
        Q_EMIT m_formulaBar->textEdited(text);
    });
    connect(m_formulaBox, &QPlainTextEdit::cursorPositionChanged, this, [this] {
        if (m_syncingBox) return;
        m_syncingBox = true;
        m_formulaBar->setCursorPosition(m_formulaBox->textCursor().position());
        m_syncingBox = false;
    });
}

bool CrunchWindow::formulaBarExpanded() const { return m_formulaBox && !m_formulaBox->isHidden(); }

void CrunchWindow::setFormulaBarExpanded(bool expanded, bool remember)
{
    if (!m_formulaBox) return;
    const bool had = m_formulaBox->hasFocus() || m_formulaBar->hasFocus();
    if (expanded) {
        m_syncingBox = true;
        m_formulaBox->setPlainText(m_formulaBar->text());
        m_syncingBox = false;
        m_boxLooked = false;
        m_formulaBar->hide();
        m_formulaBox->show();
        showEntryLooksInBox();
        m_formulaBar->setFocusProxy(m_formulaBox);
        if (had) m_formulaBox->setFocus(Qt::OtherFocusReason);
    } else {
        m_formulaBar->setFocusProxy(nullptr);
        m_formulaBox->hide();
        m_formulaBar->show();
        if (had) m_formulaBar->setFocus(Qt::OtherFocusReason);
    }
    const QString tip = expanded ? tr("Collapse Formula Bar") : tr("Expand Formula Bar");
    m_expandButton->setArrowType(expanded ? Qt::UpArrow : Qt::DownArrow);
    m_expandButton->setToolTip(jp::plainToolTip(tip));
    m_expandButton->setAccessibleName(tip);
    if (QAction *a = act(QStringLiteral("view.expandFormulaBar"))) {
        const QSignalBlocker block(a);
        a->setChecked(expanded);
    }
    if (remember) Settings::get().setValue(QStringLiteral("crunch/formulaBarExpanded"), expanded);
}

// Enter and Escape in the box do what they do in the bar; Alt+Enter is a new line in the entry.
bool CrunchWindow::boxKey(QKeyEvent *k)
{
    if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
        if (k->modifiers() & Qt::AltModifier) {
            m_formulaBox->insertPlainText(QStringLiteral("\n"));
            return true;
        }
        const bool asArray = (k->modifiers() & Qt::ControlModifier) && (k->modifiers() & Qt::ShiftModifier);
        if (m_edit.active) commitEdit(asArray ? CellEditor::Way::Array : (k->modifiers() & Qt::ShiftModifier) ? CellEditor::Way::ShiftEnter : CellEditor::Way::Enter);
        else m_view->setFocus(Qt::OtherFocusReason);
        return true;
    }
    if (k->key() == Qt::Key_Escape && !m_fileScreen->isVisible()) {
        if (m_edit.active) cancelEdit();
        else m_view->setFocus(Qt::OtherFocusReason);
        return true;
    }
    return false;
}

} // namespace jp
