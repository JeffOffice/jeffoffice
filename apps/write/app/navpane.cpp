#include "app/navpane.h"

#include "app/icons.h"
#include "app/pageview.h"
#include "app/writewindow.h"
#include "core/editops.h"
#include "core/gotoops.h"
#include "core/blockmove.h"
#include "core/sectionmove.h"
#include "core/writedoc.h"
#include "core/writeprops.h"

#include <QApplication>
#include <QComboBox>
#include <QFrame>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QStatusBar>
#include <QComboBox>
#include <QCoreApplication>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPixmap>
#include <QScrollBar>
#include <QTabWidget>
#include <QTimer>
#include <QTextBlock>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>

namespace jp {

namespace {

constexpr int kPositionRole = Qt::UserRole, kLevelRole = Qt::UserRole + 1, kLengthRole = Qt::UserRole + 2;
constexpr int kMostThumbnails = 60, kThumbnailWidth = 96;


} // namespace

NavigationPane::NavigationPane(WriteWindow *win, QWidget *parent) : QWidget(parent), m_win(win)
{
    setObjectName(QStringLiteral("navigationPane"));
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    m_tabs = new QTabWidget(this);
    m_tabs->setObjectName(QStringLiteral("navigationTabs"));
    v->addWidget(m_tabs);

    m_headings = new QTreeWidget(this);
    m_headings->setObjectName(QStringLiteral("navigationHeadings"));
    m_headings->setHeaderHidden(true);
    m_headings->setAccessibleName(tr("Headings"));
    m_headings->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tabs->addTab(m_headings, tr("Headings"));
    m_line = new QFrame(m_headings->viewport());
    m_line->setObjectName(QStringLiteral("navigationDropLine"));
    m_line->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_line->setFixedHeight(2);   // (the accent color, two pixels: the line of a table that is moved)
    m_line->hide();
    m_headings->viewport()->installEventFilter(this);
    m_headings->installEventFilter(this);
    connect(m_headings, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) { goToHeading(item); });
    connect(m_headings, &QWidget::customContextMenuRequested, this, [this](const QPoint &at) {
        QTreeWidgetItem *item = m_headings->itemAt(at);
        QMenu menu(this);
        if (item) {
            connect(menu.addAction(tr("Promote")), &QAction::triggered, this, [this, item] { moveHeadingLevel(item, -1); });
            connect(menu.addAction(tr("Demote")), &QAction::triggered, this, [this, item] { moveHeadingLevel(item, 1); });
            menu.addSeparator();
            connect(menu.addAction(tr("Move Section Up")), &QAction::triggered, this, [this, item] { moveSectionBy(item, true); });
            connect(menu.addAction(tr("Move Section Down")), &QAction::triggered, this, [this, item] { moveSectionBy(item, false); });
            menu.addSeparator();
        }
        connect(menu.addAction(tr("Expand All")), &QAction::triggered, m_headings, &QTreeWidget::expandAll);
        connect(menu.addAction(tr("Collapse All")), &QAction::triggered, m_headings, &QTreeWidget::collapseAll);
        menu.exec(m_headings->viewport()->mapToGlobal(at));
    });

    m_pages = new QListWidget(this);
    m_pages->setObjectName(QStringLiteral("navigationPages"));
    m_pages->setAccessibleName(tr("Pages"));
    m_pages->setViewMode(QListView::IconMode);
    m_pages->setResizeMode(QListView::Adjust);
    m_pages->setMovement(QListView::Static);
    m_pages->setIconSize(QSize(kThumbnailWidth, kThumbnailWidth * 4 / 3));
    m_tabs->addTab(m_pages, tr("Pages"));
    connect(m_pages, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) { m_win->view()->goToPage(item->data(kPositionRole).toInt()); });

    auto *resultsPage = new QWidget(this);
    auto *rv = new QVBoxLayout(resultsPage);
    m_search = new QLineEdit(resultsPage);
    m_search->setObjectName(QStringLiteral("navigationSearch"));
    m_search->setPlaceholderText(tr("Search document"));
    m_search->setClearButtonEnabled(true);
    m_group = new QComboBox(resultsPage);
    m_group->setObjectName(QStringLiteral("navigationGroup"));
    m_group->setAccessibleName(tr("Show results"));
    m_group->addItem(tr("As text"));
    m_group->addItem(tr("By heading"));
    m_group->addItem(tr("By page"));
    m_results = new QListWidget(resultsPage);
    m_results->setObjectName(QStringLiteral("navigationResults"));
    m_results->setAccessibleName(tr("Results"));
    rv->addWidget(m_search);
    rv->addWidget(m_group);
    rv->addWidget(m_results, 1);
    m_tabs->addTab(resultsPage, tr("Results"));
    connect(m_search, &QLineEdit::returnPressed, this, &NavigationPane::search);
    connect(m_group, &QComboBox::currentIndexChanged, this, [this] { search(); });
    connect(m_results, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (!m_win->document() || !item->data(kPositionRole).isValid()) return;
        QTextCursor c(m_win->document()->story());
        const int at = item->data(kPositionRole).toInt(), length = item->data(kLengthRole).toInt();
        c.setPosition(std::clamp(at, 0, write::editableEnd(m_win->document()->story())));
        c.setPosition(std::clamp(at + length, 0, write::editableEnd(m_win->document()->story())), QTextCursor::KeepAnchor);
        m_win->view()->showCursor(c);
        m_win->view()->setFocus(Qt::OtherFocusReason);
    });
    connect(m_tabs, &QTabWidget::currentChanged, this, [this] { refresh(); });
    m_timer.setSingleShot(true);
    m_timer.setInterval(kPause);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        scanHeadings();
        markCaretHeading();
    });
    connect(m_pages->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { fillThumbnails(); });
}

NavigationPane::~NavigationPane()
{
    m_dying = true;   // (the window has let go of its document by the time the panes it owns are taken down)
}

void NavigationPane::refresh()
{
    if (m_dying) return;
    if (!m_win->document()) {
        m_headings->clear();
        m_pages->clear();
        m_results->clear();
        m_items.clear();
        m_positions.clear();
        m_shown.clear();
        m_headingsOf = m_pagesOf = 0;
        return;
    }
    write::WriteDoc *doc = m_win->document();
    const int index = m_tabs->currentIndex();
    if (index == 0) {
        if (m_headingsOf != doc->id()) {
            scanHeadings();   // (a document not seen yet: made at once, once)
        } else if (m_revision != doc->story()->revision()) {
            m_timer.start();   // (an edit: looked at when the typing has paused, not at each key)
        }
        markCaretHeading();
    } else if (index == 1) {
        rebuildPages();
    }
}

// The headings of the text, found once and put in the tree if they are not the ones it shows (their words and levels): an edit that moves them only (text typed above them) changes
// where each is and nothing the tree shows.
void NavigationPane::scanHeadings()
{
    write::WriteDoc *doc = m_win->document();
    if (!doc || m_dying) return;
    m_timer.stop();
    ++m_scanCount;
    m_headingsOf = doc->id();
    m_revision = doc->story()->revision();
    QVector<std::pair<QString, int>> now;
    QVector<int> positions;
    for (const write::GoToItem &h : write::goToItems(*doc, write::GoToKind::Heading)) {
        now.push_back({h.label, std::clamp(doc->story()->findBlock(h.position).blockFormat().intProperty(write::prop::Outline), 0, 8)});
        positions.push_back(h.position);
    }
    m_positions = positions;
    if (now == m_shown) return;
    m_shown = now;
    ++m_rebuildCount;
    // (What was collapsed stays collapsed: the headings are found again by their text and level.)
    QSet<QString> collapsed;
    for (QTreeWidgetItemIterator it(m_headings); *it; ++it)
        if (!(*it)->isExpanded() && (*it)->childCount() > 0) collapsed.insert((*it)->text(0) + QLatin1Char('\t') + QString::number((*it)->data(0, kLevelRole).toInt()));
    m_headings->setUpdatesEnabled(false);
    m_headings->clear();
    m_items.clear();
    QVector<QTreeWidgetItem *> open;   // the last heading of each level
    for (int i = 0; i < now.size(); ++i) {
        const int level = now[i].second;
        while (!open.isEmpty() && open.last()->data(0, kLevelRole).toInt() >= level) open.removeLast();
        auto *item = open.isEmpty() ? new QTreeWidgetItem(m_headings) : new QTreeWidgetItem(open.last());
        item->setText(0, now[i].first);
        item->setData(0, kPositionRole, i);   // (the heading's number: its place is m_positions[i], which is kept up to date)
        item->setData(0, kLevelRole, level);
        m_items.push_back(item);
        open.push_back(item);
    }
    m_headings->expandAll();
    for (QTreeWidgetItemIterator it(m_headings); *it; ++it)
        if (collapsed.contains((*it)->text(0) + QLatin1Char('\t') + QString::number((*it)->data(0, kLevelRole).toInt()))) (*it)->setExpanded(false);
    m_headings->setUpdatesEnabled(true);
}

void NavigationPane::markCaretHeading()
{
    // The heading the caret is under: the last one at or before it (the places are in order: a binary search).
    const int caret = m_win->view()->cursor().position();
    const auto after = std::upper_bound(m_positions.cbegin(), m_positions.cend(), caret);
    const int found = int(after - m_positions.cbegin()) - 1;
    QSignalBlocker block(m_headings);
    m_headings->setCurrentItem(found >= 0 && found < m_items.size() ? m_items[found] : nullptr);
}

// The number (in the order of the text) of the heading of a row, with the headings looked for again first if the text has changed since (which may make the tree again, and the row
// is not used after this); -1 where there is none.
int NavigationPane::numberOf(QTreeWidgetItem *item)
{
    if (!item || !m_win->document()) return -1;
    const int number = item->data(0, kPositionRole).toInt();
    if (m_revision != m_win->document()->story()->revision()) scanHeadings();
    return number >= 0 && number < m_positions.size() ? number : -1;
}

void NavigationPane::goToHeading(QTreeWidgetItem *item)
{
    const int number = numberOf(item);
    if (number < 0) return;
    QTextCursor c(m_win->document()->story());
    c.setPosition(std::clamp(m_positions[number], 0, write::editableEnd(m_win->document()->story())));
    m_win->view()->showCursor(c);
    m_win->view()->setFocus(Qt::OtherFocusReason);
}

bool NavigationPane::moveHeadingLevel(QTreeWidgetItem *item, int by)
{
    write::WriteDoc *doc = m_win->document();
    const int number = numberOf(item);
    if (number < 0 || number >= m_shown.size() || !m_win->mayEdit()) return false;
    const int start = m_positions[number];
    // The heading and those under it (to the next of the same or a higher level): found in the text, each by its block.
    QVector<int> blocks;
    int most = 0, least = 8;
    const int level = m_shown[number].second;
    for (QTextBlock b = doc->story()->findBlock(start); b.isValid(); b = b.next()) {
        const QTextBlockFormat bf = b.blockFormat();
        if (!bf.hasProperty(write::prop::Outline) || bf.intProperty(write::prop::Outline) >= 9) continue;
        const int l = bf.intProperty(write::prop::Outline);
        if (!blocks.isEmpty() && l <= level) break;
        blocks << b.position();
        most = std::max(most, l);
        least = std::min(least, l);
    }
    if (blocks.isEmpty() || least + by < 0 || most + by > 8) return false;
    const write::WriteDoc::StepGroup group(*doc);
    const write::WriteDoc::StepName stepName(*doc, by > 0 ? tr("Demote") : tr("Promote"));
    for (const int position : blocks) {
        QTextCursor c(doc->story());
        c.setPosition(position);
        const int l = c.block().blockFormat().intProperty(write::prop::Outline);
        write::applyParagraphStyle(*doc, c, QStringLiteral("Heading%1").arg(l + by + 1));
    }
    scanHeadings();
    return true;
}

// Whether the rows are those of the text now: an edit the pane has not looked at yet (it waits for a pause) means a row's number may name another heading, so nothing is moved by one. The
// headings are looked at again, and the person is told.
bool NavigationPane::rowsAreStale()
{
    if (m_revision == m_win->document()->story()->revision()) return false;
    scanHeadings();
    markCaretHeading();
    m_win->statusBar()->showMessage(tr("The headings changed, so the list was updated. Choose the heading again."), 6000);
    return true;
}

// After a move: the caret and the selection are where they were in the text, which has moved under them.
void NavigationPane::keepCaret(const QPair<int, int> &was, const write::SectionRange &range, int movedTo)
{
    write::WriteDoc *doc = m_win->document();
    m_win->view()->showCursor(write::cursorAfterMove(doc->story(), was.first, was.second, range.first, range.end - range.first, movedTo));
}

bool NavigationPane::moveSectionTo(QTreeWidgetItem *item, int before)
{
    write::WriteDoc *doc = m_win->document();
    if (!item || !doc) return false;
    if (m_win->refuseIfReadOnly()) return false;
    if (rowsAreStale()) return false;
    const int number = numberOf(item);
    if (number < 0) return false;
    const int position = m_positions[number];
    const int target = before >= 0 && before < m_positions.size() ? m_positions[before] : -1;
    const QPair<int, int> was(m_win->view()->cursor().anchor(), m_win->view()->cursor().position());   // (numbers: a cursor follows the edit, and the move collapses it)
    write::SectionRange range;
    if (!write::sectionAt(*doc, position, &range)) range = write::SectionRange();
    QString why;
    int movedTo = -1;
    const write::WriteDoc::StepName stepName(*doc, tr("Move Section"));
    bool recorded = false;
    const write::RunPlace anchorPlace = write::placeInRun(doc->story(), was.first, range.first, range.end), caretPlace = write::placeInRun(doc->story(), was.second, range.first, range.end);
    const bool moved = write::moveSection(*doc, position, target, &why, &movedTo, &recorded);
    m_dropWork = write::moveBlocksWorkForTest();
    if (!moved) {
        if (!why.isEmpty()) m_win->statusBar()->showMessage(why, 6000);
        return false;
    }
    scanHeadings();
    if (!recorded) keepCaret(was, range, movedTo);
    else if (movedTo >= 0) m_win->view()->showCursor(write::cursorInCopy(doc->story(), anchorPlace, caretPlace, movedTo));
    markCaretHeading();
    return true;
}

bool NavigationPane::moveSectionBy(QTreeWidgetItem *item, bool up)
{
    write::WriteDoc *doc = m_win->document();
    if (!item || !doc) return false;
    if (m_win->refuseIfReadOnly()) return false;
    if (rowsAreStale()) return false;
    const int number = numberOf(item);
    if (number < 0) return false;
    const QPair<int, int> was(m_win->view()->cursor().anchor(), m_win->view()->cursor().position());   // (numbers: a cursor follows the edit, and the move collapses it)
    write::SectionRange range;
    if (!write::sectionAt(*doc, m_positions[number], &range)) range = write::SectionRange();
    QString why;
    int movedTo = -1;
    bool recorded = false;
    const write::RunPlace anchorPlace = write::placeInRun(doc->story(), was.first, range.first, range.end), caretPlace = write::placeInRun(doc->story(), was.second, range.first, range.end);
    const write::WriteDoc::StepName stepName(*doc, tr("Move Section"));
    if (!write::moveSectionBy(*doc, m_positions[number], up, &why, &movedTo, &recorded)) {
        m_dropWork = write::moveBlocksWorkForTest();
        if (!why.isEmpty()) m_win->statusBar()->showMessage(why, 6000);
        return false;
    }
    m_dropWork = write::moveBlocksWorkForTest();
    scanHeadings();
    if (!recorded) keepCaret(was, range, movedTo);
    else if (movedTo >= 0) m_win->view()->showCursor(write::cursorInCopy(doc->story(), anchorPlace, caretPlace, movedTo));
    markCaretHeading();
    return true;
}

void NavigationPane::rescan()
{
    if (m_dying || !m_win->document()) return;
    scanHeadings();
    markCaretHeading();
}

// Dragging a heading: the press, the moves, and the release of the pointer on the tree are watched here (not Qt's own drag, which holds the program in a loop of its own). A move looks only at the
// row under the pointer and the one below it: the place the line shows is the heading of the row that follows it, and what is not a place (the section itself, what is inside it, and where it
// already is) shows no line. The drop is one edit.
bool NavigationPane::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_headings && m_dragFrom >= 0 && (event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride)) {
        auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Escape) {
            event->accept();
            if (event->type() == QEvent::KeyPress) endDrag(QPoint(), false);
            return true;
        }
    }
    if (watched != m_headings->viewport()) return QWidget::eventFilter(watched, event);
    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        auto *e = static_cast<QMouseEvent *>(event);
        m_pressed = -1;
        m_swallowRelease = false;
        if (e->button() != Qt::LeftButton) break;
        if (QTreeWidgetItem *item = m_headings->itemAt(e->position().toPoint())) m_pressed = item->data(0, kPositionRole).toInt();
        m_pressAt = e->position().toPoint();
        break;
    }
    case QEvent::MouseMove: {
        auto *e = static_cast<QMouseEvent *>(event);
        if (!(e->buttons() & Qt::LeftButton) || m_pressed < 0 || m_pressed >= m_items.size()) break;
        if (m_dragFrom < 0 && !m_swallowRelease) {
            if ((e->position().toPoint() - m_pressAt).manhattanLength() < QApplication::startDragDistance()) break;
            if (m_win->refuseIfReadOnly()) {
                m_swallowRelease = true;
                return true;
            }
            m_dragFrom = m_pressed;
            m_dragEnd = m_dragFrom + 1;
            while (m_dragEnd < m_shown.size() && m_shown[m_dragEnd].second > m_shown[m_dragFrom].second) ++m_dragEnd;
            m_dropBefore = -1;
        }
        if (m_dragFrom >= 0) {
            dragMoved(e->position().toPoint());
            return true;
        }
        break;
    }
    case QEvent::MouseButtonRelease: {
        auto *e = static_cast<QMouseEvent *>(event);
        if (e->button() != Qt::LeftButton) break;
        if (m_dragFrom >= 0) {
            endDrag(e->position().toPoint(), true);
            return true;
        }
        if (m_swallowRelease) {
            m_swallowRelease = false;
            return true;
        }
        break;
    }
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

void NavigationPane::dragMoved(const QPoint &at)
{
    ++m_dragMoves;
    QWidget *view = m_headings->viewport();
    // (Near the top or the bottom edge the list scrolls a step with each move.)
    if (at.y() < 14) m_headings->verticalScrollBar()->setValue(m_headings->verticalScrollBar()->value() - m_headings->verticalScrollBar()->singleStep());
    else if (at.y() > view->height() - 14) m_headings->verticalScrollBar()->setValue(m_headings->verticalScrollBar()->value() + m_headings->verticalScrollBar()->singleStep());
    m_dropBefore = -1;
    int lineY = -1;
    QTreeWidgetItem *row = view->rect().contains(at) ? m_headings->itemAt(at) : nullptr;
    ++m_dragRows;
    if (row) {
        const QRect box = m_headings->visualItemRect(row);
        const bool upper = at.y() < box.center().y();
        const int number = row->data(0, kPositionRole).toInt();
        if (upper) {
            m_dropBefore = number;
            lineY = box.top();
        } else {
            QTreeWidgetItem *below = m_headings->itemBelow(row);
            ++m_dragRows;
            m_dropBefore = below ? below->data(0, kPositionRole).toInt() : int(m_shown.size());
            lineY = box.bottom() + 1;
        }
        if (m_dropBefore >= m_dragFrom && m_dropBefore <= m_dragEnd) m_dropBefore = -1;   // (in the section, or where it is)
    } else if (view->rect().contains(at) && !m_items.isEmpty() && at.y() > m_headings->visualItemRect(m_items.last()).bottom()) {
        // Below the last row (the list may end in collapsed rows: the last visible one is what the line goes under).
        QTreeWidgetItem *last = m_headings->topLevelItem(m_headings->topLevelItemCount() - 1);
        while (last && last->isExpanded() && last->childCount() > 0) last = last->child(last->childCount() - 1);
        ++m_dragRows;
        if (last) {
            m_dropBefore = int(m_shown.size());
            lineY = m_headings->visualItemRect(last).bottom() + 1;
            if (m_dropBefore <= m_dragEnd) m_dropBefore = -1;
        }
    }
    if (m_dropBefore < 0) {
        m_line->hide();
        view->setCursor(Qt::ForbiddenCursor);
        return;
    }
    view->setCursor(Qt::ArrowCursor);
    if (uiAccent() != m_lineColor) {
        m_lineColor = uiAccent();
        m_line->setStyleSheet(QStringLiteral("QFrame#navigationDropLine { background-color: %1; border: none; }").arg(m_lineColor.name()));
    }
    m_line->setGeometry(0, lineY - 1, view->width(), 2);
    m_line->show();
    m_line->raise();
}

void NavigationPane::endDrag(const QPoint &at, bool drop)
{
    const int from = m_dragFrom, before = m_dropBefore;
    m_dragFrom = m_pressed = -1;
    m_dropBefore = -1;
    m_line->hide();
    m_headings->viewport()->unsetCursor();
    if (!drop || from < 0 || before < 0 || !m_headings->viewport()->rect().contains(at)) return;
    if (from >= m_items.size()) return;
    // (The headings are looked for again if the text changed since the press: a drag that was begun on rows that are not those any more does nothing.)
    if (m_revision != m_win->document()->story()->revision()) return;
    moveSectionTo(m_items[from], before);
}

// The pages as small pictures: the list has a place for each page, and a picture is made for a page when its place is in view (as the list is shown, and as it is scrolled).
void NavigationPane::rebuildPages()
{
    write::WriteDoc *doc = m_win->document();
    write::PageView *view = m_win->view();
    const int pages = std::min(view->pageCount(), kMostThumbnails);
    if (m_pagesOf == doc->id() && m_pageRevision == doc->story()->revision() && m_pages->count() == pages) {
        fillThumbnails();
        return;
    }
    m_pagesOf = doc->id();
    m_pageRevision = doc->story()->revision();
    m_pages->clear();
    QPixmap blank(m_pages->iconSize());
    blank.fill(QColor(0xF4, 0xF4, 0xF4));
    for (int i = 0; i < pages; ++i) {
        auto *item = new QListWidgetItem(QIcon(blank), QString::number(i + 1), m_pages);
        item->setData(kPositionRole, i);
        item->setTextAlignment(Qt::AlignHCenter);
    }
    QTimer::singleShot(0, this, [this] { fillThumbnails(); });
}

void NavigationPane::fillThumbnails()
{
    if (m_dying || !m_win->document() || m_tabs->currentIndex() != 1) return;
    const QRect shown = m_pages->viewport()->rect();
    for (int i = 0; i < m_pages->count(); ++i) {
        QListWidgetItem *item = m_pages->item(i);
        if (item->data(kLengthRole).toBool() || !m_pages->visualItemRect(item).intersects(shown)) continue;
        item->setData(kLengthRole, true);
        ++m_thumbnailsMade;
        item->setIcon(QIcon(QPixmap::fromImage(m_win->view()->pageImage(i, kThumbnailWidth * 2))));
    }
}

void NavigationPane::search()
{
    m_results->clear();
    write::WriteDoc *doc = m_win->document();
    const QString what = m_search->text().trimmed();
    if (!doc || what.isEmpty()) return;
    const QTextDocument *story = doc->story();
    const int end = write::editableEnd(story);
    struct Hit {
        int at, length;
        QString context;
    };
    QVector<Hit> hits;
    QTextCursor found = story->find(what, 0);
    while (!found.isNull() && found.selectionEnd() <= end && hits.size() < kMostResults) {
        const QTextBlock b = found.block();
        const int from = std::max(0, found.selectionStart() - b.position() - 24), to = std::min(b.length(), found.selectionEnd() - b.position() + 24);
        QString context = b.text().mid(from, to - from).simplified();
        if (from > 0) context.prepend(QChar(0x2026));
        if (to < b.length() - 1) context.append(QChar(0x2026));
        hits.push_back({found.selectionStart(), int(found.selectionEnd() - found.selectionStart()), context});
        found = story->find(what, found.selectionEnd());
    }
    const int grouping = m_group->currentIndex();
    // The headings the places are under (the last at or before each), and the page each is on.
    if (grouping == 1 && (m_headingsOf != doc->id() || m_revision != doc->story()->revision())) scanHeadings();
    QString lastGroup;
    bool grouped = false;
    for (const Hit &h : std::as_const(hits)) {
        if (grouping != 0) {
            QString group;
            if (grouping == 1) {
                const auto after = std::upper_bound(m_positions.cbegin(), m_positions.cend(), h.at);
                const int heading = int(after - m_positions.cbegin()) - 1;
                group = heading >= 0 && heading < m_shown.size() ? m_shown[heading].first : tr("Before the first heading");
            } else {
                group = tr("Page %1").arg(doc->pager().pageOfPosition(h.at) + 1);
            }
            // (Two headings with the same words, one after the other, are two groups: a group is told by the heading it is under.)
            const QString key = grouping == 1 ? QString::number(std::upper_bound(m_positions.cbegin(), m_positions.cend(), h.at) - m_positions.cbegin()) : group;
            if (!grouped || key != lastGroup) {
                auto *header = new QListWidgetItem(group, m_results);
                QFont bold = header->font();
                bold.setBold(true);
                header->setFont(bold);
                header->setFlags(Qt::ItemIsEnabled);
                lastGroup = key;
                grouped = true;
            }
        }
        auto *item = new QListWidgetItem(h.context, m_results);
        item->setData(kPositionRole, h.at);
        item->setData(kLengthRole, h.length);
    }
    if (m_results->count() == 0) m_results->addItem(tr("No results"));
}

} // namespace jp
