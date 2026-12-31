// The view's pictures: selecting one, the handles that change its size, dragging it to another place, and the pictures that come in from the clipboard and from a drop. The work on
// the document is core/pictureops.h; what is here is the pointer, and the drawing of the handles.

#include "app/icons.h"
#include "app/pageview.h"
#include "app/settings.h"
#include "core/wrapoutline.h"
#include <QKeyEvent>
#include <QTimer>
#include "app/shapetextedit.h"
#include "core/document.h"
#include "core/spellcheck.h"
#include "core/barcodeitem.h"
#include "core/editops.h"
#include "core/wordformat.h"
#include "core/textboxops.h"
#include "core/trackpolicy.h"
#include "flow/paginator.h"
#include "core/mergeops.h"
#include "core/writeprops.h"
#include "text/textengine.h"
#include "text/textprops.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QJsonDocument>
#include <QTextDocument>
#include <QTextList>
#include <QFile>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QTextBlock>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <optional>

namespace jp::write {

namespace {

constexpr double kHandleSize = 8;      // pixels
constexpr double kDragStart = 3;       // pixels a drag must go before it is a drag and not a click

QString imageFileEnding(const QString &suffix)
{
    static const QStringList endings = {QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("gif"), QStringLiteral("bmp"), QStringLiteral("tif"),
                                        QStringLiteral("tiff"), QStringLiteral("webp"), QStringLiteral("svg")};
    return endings.contains(suffix.toLower()) ? suffix.toLower() : QString();
}

} // namespace

int PageView::selectedPicture() const
{
    if (!m_doc || m_cursor.isNull() || m_cursor.document() != m_doc->story() || !m_cursor.hasSelection()) return -1;
    const int from = m_cursor.selectionStart();
    if (m_cursor.selectionEnd() != from + 1) return -1;
    return isDrawnObjectAt(m_doc->story(), from) ? from : -1;
}

void PageView::selectPicture(int position)
{
    if (!m_doc || m_hf.active || m_note.active || !isDrawnObjectAt(m_doc->story(), position)) return;
    m_moreObjects.clear();
    m_cursor.setPosition(position);
    m_cursor.setPosition(position + 1, QTextCursor::KeepAnchor);
    caretMoved();
}

int PageView::selectedSidePicture() const
{
    if (!m_doc || !m_hf.active || m_cursor.isNull() || m_cursor.document() != m_hf.story || !m_cursor.hasSelection()) return -1;
    const int from = m_cursor.selectionStart();
    if (m_cursor.selectionEnd() != from + 1) return -1;
    return isDrawnObjectAt(m_hf.story, from) ? from : -1;
}

void PageView::selectSidePicture(int position)
{
    if (!m_doc || !m_hf.active || !isDrawnObjectAt(m_hf.story, position)) return;
    m_cursor.setPosition(position);
    m_cursor.setPosition(position + 1, QTextCursor::KeepAnchor);
    caretMoved();
}

// Where an inline picture of the header or footer being edited is drawn, in the window's pixels (the same way a picture in the text is placed on its line).
bool PageView::sidePictureRect(int position, QRectF *rect)
{
    if (!m_doc || !m_hf.active || !isDrawnObjectAt(m_hf.story, position)) return false;
    const PictureInfo info = pictureAt(*m_doc, m_hf.story, position);
    if (!info.valid) return false;
    if (info.floating) {
        QRectF onPage;
        if (!sideFloatingRect(position, &onPage) || sidePage() < 0 || sidePage() >= m_rects.size()) return false;
        const double s = scale();
        const QRectF pr = m_rects[sidePage()].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
        *rect = QRectF(pr.left() + onPage.left() * s, pr.top() + onPage.top() * s, onPage.width() * s, onPage.height() * s);
        return true;
    }
    int page = 0;
    QLineF line;
    if (!caretLine(position, &page, &line) || page < 0 || page >= m_rects.size()) return false;
    const double descent = QFontMetricsF(charFormatAt(m_hf.story, position).font()).descent();
    const double s = scale();
    const QRectF pr = m_rects[page].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
    *rect = QRectF(pr.left() + line.x1() * s, pr.top() + (line.y2() - descent - info.height) * s, info.width * s, info.height * s);
    return true;
}

int PageView::sidePictureAtPoint(const QPoint &pos)
{
    if (!m_doc || !m_hf.active || m_rects.isEmpty()) return -1;
    const Hit hit = hitAt(pos);
    if (hit.page < 0) return -1;
    if (const int floating = sideFloatingAt(hit); floating >= 0) return floating;
    const int at = positionAt(hit);
    for (const int p : {at, at - 1}) {
        QRectF r;
        if (p >= 0 && sidePictureRect(p, &r) && r.contains(pos)) return p;
    }
    return -1;
}

QVector<int> PageView::selectedObjects() const
{
    const int first = selectedPicture();
    if (first < 0) return {};
    QVector<int> out{first};
    if (m_doc && m_moreObjectsRevision == m_doc->story()->revision())
        for (const int p : m_moreObjects)
            if (p != first && isDrawnObjectAt(m_doc->story(), p)) out.push_back(p);
    return out;
}

bool PageView::toggleObjectInSelection(int position)
{
    const int first = selectedPicture();
    if (first < 0 || !m_doc || m_hf.active || m_note.active || !isDrawnObjectAt(m_doc->story(), position) || position == first) return false;
    QVector<int> now = selectedObjects();
    now.removeAll(first);
    if (now.contains(position)) now.removeAll(position);
    else now.push_back(position);
    std::sort(now.begin(), now.end());
    m_moreObjects = now;
    m_moreObjectsRevision = m_doc->story()->revision();
    viewport()->update();
    Q_EMIT caretChanged();
    return true;
}

void PageView::selectObjects(const QVector<int> &positions)
{
    if (positions.isEmpty()) return;
    selectPicture(positions.first());
    m_moreObjects = positions.mid(1);
    m_moreObjectsRevision = m_doc ? m_doc->story()->revision() : -1;
    viewport()->update();
}

void PageView::setSelectObjectsMode(bool on)
{
    if (m_selectObjectsMode == on) return;
    m_selectObjectsMode = on;
    m_marquee = Marquee();
    if (on) viewport()->setCursor(Qt::ArrowCursor);
    else viewport()->unsetCursor();
    viewport()->update();
    Q_EMIT selectObjectsModeChanged(on);
}

// Select Objects, Delete: the chosen objects go, in one step, as they do outside the mode.
bool PageView::deleteSelectedObjects()
{
    if (!m_doc || editsBlocked() || m_hf.active || m_note.active) return false;
    QVector<int> positions = selectedObjects();
    if (positions.isEmpty()) return false;
    std::sort(positions.begin(), positions.end(), std::greater<int>());
    QTextCursor group(m_doc->story());
    group.beginEditBlock();
    for (const int p : positions) {
        QTextCursor c(m_doc->story());
        c.setPosition(p);
        c.setPosition(p + 1, QTextCursor::KeepAnchor);
        removeSelection(*m_doc, c);
    }
    group.endEditBlock();
    m_moreObjects.clear();
    m_cursor.setPosition(std::min(positions.last(), m_doc->story()->characterCount() - 1));
    caretMoved();
    return true;
}

// Select Objects, Select All: every object set at a place on the page the window is on, or in line there.
void PageView::selectObjectsOfPage()
{
    if (!m_doc || m_hf.active || m_note.active || m_rects.isEmpty()) return;
    const QRectF page = m_rects[std::clamp(topPage(), 0, int(m_rects.size()) - 1)].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
    QVector<int> chosen;
    const QTextDocument *story = m_doc->story();
    int looked = 0;
    for (QTextBlock b = story->begin(); b.isValid() && looked < kMostSelectableObjects; b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd() && looked < kMostSelectableObjects; ++it) {
            const QTextFragment f = it.fragment();
            if (!f.charFormat().hasProperty(prop::Atom)) continue;
            for (int i = 0; i < int(f.length()) && looked < kMostSelectableObjects; ++i) {
                const int position = f.position() + i;
                if (!isDrawnObjectAt(story, position)) continue;
                ++looked;
                QRectF r;
                if (pictureRect(position, &r) && page.intersects(r)) chosen.push_back(position);
            }
        }
    if (chosen.isEmpty()) return;
    selectObjects(chosen);
}

// The rectangle was drawn (or the click made): the objects inside it are chosen together; a click chooses the one under it; nothing under it, and the choice is let go.
void PageView::finishMarquee()
{
    const QPoint from = m_marquee.from, to = m_marquee.to;
    m_marquee = Marquee();
    viewport()->update();
    if (!m_doc || m_hf.active || m_note.active) return;
    const QRect box = QRect(from, to).normalized();
    QVector<int> chosen;
    if (box.width() < 4 && box.height() < 4) {
        const int at = pictureAtPoint(to);
        if (at >= 0) chosen.push_back(at);
    } else {
        const QTextDocument *story = m_doc->story();
        int looked = 0;
        for (QTextBlock b = story->begin(); b.isValid() && looked < kMostSelectableObjects; b = b.next())
            for (QTextBlock::iterator it = b.begin(); !it.atEnd() && looked < kMostSelectableObjects; ++it) {
                const QTextFragment f = it.fragment();
                if (!f.charFormat().hasProperty(prop::Atom)) continue;
                for (int i = 0; i < int(f.length()) && looked < kMostSelectableObjects; ++i) {
                    const int position = f.position() + i;
                    if (!isDrawnObjectAt(story, position)) continue;
                    ++looked;
                    QRectF r;
                    if (pictureRect(position, &r) && box.contains(r.toAlignedRect())) chosen.push_back(position);
                }
            }
    }
    if (chosen.isEmpty()) {
        QTextCursor c(m_cursor);
        c.clearSelection();
        m_cursor = c;
        m_moreObjects.clear();
        caretMoved();
        return;
    }
    selectObjects(chosen);
}

bool PageView::distributeSelectedObjects(bool horizontal)
{
    if (!m_doc || editsBlockedAtSelection()) return false;
    const QVector<int> positions = selectedObjects();
    if (positions.size() < 3) {
        Q_EMIT notice(tr("Select three or more objects first: click one, then hold Ctrl and click the others."));
        return false;
    }
    QVector<std::pair<int, QRectF>> objects;
    int page = -1;
    for (const int p : positions) {
        QRectF onPage;
        int at = 0;
        if (!pictureAt(*m_doc, m_doc->story(), p).floating || !floatingPictureRect(p, &onPage, &at) || (page >= 0 && at != page)) {
            Q_EMIT notice(tr("Objects can be spread only when each is set at a place on the same page."));
            return false;
        }
        page = at;
        objects.push_back({p, onPage});
    }
    const bool changed = changeObjects([&](WriteDoc &d) { return distributeObjects(d, objects, horizontal); });
    if (changed) {
        selectPicture(positions.first());
        m_moreObjects = positions.mid(1);
        m_moreObjectsRevision = m_doc->story()->revision();
    }
    return changed;
}

bool PageView::nudgeSelectedObjects(int key, Qt::KeyboardModifiers modifiers)
{
    if (!m_doc || m_hf.active || m_note.active || m_shapeEditor || (modifiers & ~Qt::ControlModifier & ~Qt::KeypadModifier) || editsBlocked() || editsBlockedAtSelection()) return false;
    const QVector<int> picked = selectedObjects();
    if (picked.isEmpty() || !pictureAt(*m_doc, m_doc->story(), picked.first()).floating) return false;
    const bool fine = modifiers & Qt::ControlModifier;
    const double step = jp::nudgeStepSize(fine, 1.0 / scale(), Settings::get().nudge(), m_snap.snapGrid ? m_snap.spacing : 0);
    const QPointF delta(key == Qt::Key_Left ? -step : key == Qt::Key_Right ? step : 0, key == Qt::Key_Up ? -step : key == Qt::Key_Down ? step : 0);
    QVector<std::pair<int, QRectF>> objects;
    for (const int p : picked) {
        QRectF onPage;
        int page = 0;
        if (pictureAt(*m_doc, m_doc->story(), p).floating && floatingPictureRect(p, &onPage, &page)) objects.push_back({p, onPage});
    }
    if (objects.isEmpty()) return false;
    endTypedRun();
    if (m_nudgeKey != int(key | (fine ? Qt::ControlModifier : 0)) || m_nudgeObjects != picked || m_nudgeDoc != m_doc || m_nudgeStep != m_doc->lastStepSerial()) m_nudgeSession = 0;
    bool changed = false;
    {
        const WriteDoc::StepName name(*m_doc, tr("Move"));
        const WriteDoc::StepGroup step(*m_doc, m_nudgeSession);
        m_doc->pictureNotice.clear();
        QVector<std::pair<int, QRectF>> moved;
        for (const auto &o : objects) {
            const QRectF to = o.second.translated(delta);
            if (setPicturePlace(*m_doc, o.first, to.left(), to.top(), true)) {
                changed = true;
                moved.push_back({o.first, to});
            }
        }
        if (changed) rerouteGluedConnectors(moved);
    }
    if (!changed) {
        m_nudgeSession = 0;
        if (!m_doc->pictureNotice.isEmpty()) Q_EMIT notice(m_doc->pictureNotice);
        return true;
    }
    selectPicture(picked.first());
    m_moreObjects = picked.mid(1);
    m_moreObjectsRevision = m_doc->story()->revision();
    m_nudgeKey = int(key | (fine ? Qt::ControlModifier : 0));
    m_nudgeObjects = picked;
    m_nudgeDoc = m_doc;
    m_nudgeStep = m_doc->lastStepSerial();
    Q_EMIT contentChanged();
    viewport()->update();
    Q_EMIT caretChanged();
    return true;
}

bool PageView::groupSelectedObjects()
{
    return groupSelected(nullptr);
}

bool PageView::groupSelected(const std::shared_ptr<const GroupLook> &look)
{
    if (!m_doc || editsBlockedAtSelection()) return false;
    const QVector<int> positions = selectedObjects();
    if (positions.size() < 2) {
        Q_EMIT notice(tr("Select two or more objects first: click one, then hold Ctrl and click the others."));
        return false;
    }
    QVector<QRectF> rects;
    int page = -1;
    for (const int p : positions) {
        QRectF onPage;
        int at = 0;
        if (!pictureAt(*m_doc, m_doc->story(), p).floating || !floatingPictureRect(p, &onPage, &at)) {
            Q_EMIT notice(tr("An object in line with the text can't be grouped. Choose another wrap for it first."));
            return false;
        }
        if (page >= 0 && at != page) {
            Q_EMIT notice(tr("Objects on different pages can't be grouped."));
            return false;
        }
        page = at;
        rects.push_back(onPage);
    }
    m_doc->pictureNotice.clear();
    int made = -1;
    if (!groupObjects(*m_doc, positions, rects, &made, look)) {
        Q_EMIT notice(m_doc->pictureNotice.isEmpty() ? tr("These objects can't be grouped. A chart, a group, and an object in line with the text can't join a group.") : m_doc->pictureNotice);
        return false;
    }
    selectPicture(made);
    Q_EMIT contentChanged();
    viewport()->update();
    Q_EMIT caretChanged();
    return true;
}

bool PageView::connectSelectedObjects(const QString &preset)
{
    if (!m_doc || editsBlockedAtSelection()) return false;
    const QVector<int> positions = selectedObjects();
    if (positions.size() != 2) {
        Q_EMIT notice(tr("Select two shapes first: click one, then hold Ctrl and click the other."));
        return false;
    }
    QRectF rects[2];
    int pages[2] = {0, 0};
    for (int i = 0; i < 2; ++i)
        if (!pictureAt(*m_doc, m_doc->story(), positions[i]).floating || !floatingPictureRect(positions[i], &rects[i], &pages[i])) {
            Q_EMIT notice(tr("An object in line with the text can't be joined. Choose another wrap for it first."));
            return false;
        }
    if (pages[0] != pages[1]) {
        Q_EMIT notice(tr("Shapes on different pages can't be joined."));
        return false;
    }
    m_doc->pictureNotice.clear();
    int made = -1;
    if (connectObjects(*m_doc, positions[0], rects[0], positions[1], rects[1], preset, &made) != PictureResult::Ok) {
        Q_EMIT notice(m_doc->pictureNotice.isEmpty() ? tr("These can't be joined. A line, a chart, and an object in line with the text can't be joined.") : m_doc->pictureNotice);
        return false;
    }
    selectPicture(made);
    Q_EMIT contentChanged();
    viewport()->update();
    Q_EMIT caretChanged();
    return true;
}

void PageView::rerouteGluedConnectors(const QVector<std::pair<int, QRectF>> &moved)
{
    if (!m_doc || moved.isEmpty()) return;
    rerouteConnectors(*m_doc, moved, [this](int position, QRectF *rect) {
        int page = 0;
        return floatingPictureRect(position, rect, &page);
    });
}

bool PageView::ungroupSelectedObject()
{
    const int position = selectedPicture();
    if (!m_doc || editsBlockedAtSelection() || position < 0 || !isGroupAt(*m_doc, position)) return false;
    QRectF onPage;
    int page = 0;
    if (!floatingPictureRect(position, &onPage, &page)) return false;
    QVector<int> parts;
    m_doc->pictureNotice.clear();
    std::shared_ptr<const GroupLook> look;
    if (!ungroupObject(*m_doc, position, onPage.topLeft(), &parts, &look)) {
        Q_EMIT notice(tr("This group can't be taken apart: it is turned, or has another group in it."));
        return false;
    }
    m_regroupIds.clear();
    m_regroupDoc = m_doc;
    m_regroupLook = look;
    for (const int part : parts) m_regroupIds.push_back(objectIdAt(*m_doc, part));
    selectObjects(parts);
    Q_EMIT contentChanged();
    viewport()->update();
    Q_EMIT caretChanged();
    return true;
}

bool PageView::canRegroup()
{
    if (!m_doc || editsBlockedAtSelection() || m_regroupDoc != m_doc || m_regroupIds.size() < 2) return false;
    const QVector<int> where = objectPositionsOfIds(*m_doc, m_regroupIds);
    if (where.size() != m_regroupIds.size()) return false;
    for (const int p : where)
        if (p < 0 || !canGroupObject(*m_doc, p)) return false;
    return true;
}

bool PageView::regroupObjects()
{
    if (!m_doc || editsBlockedAtSelection()) return false;
    if (!canRegroup()) {
        Q_EMIT notice(tr("There is no group to put back. Regroup works after Ungroup, while its objects are still there."));
        return false;
    }
    selectObjects(objectPositionsOfIds(*m_doc, m_regroupIds));
    return groupSelected(m_regroupLook);
}

bool PageView::flipSelectedObjects(bool horizontal)
{
    if (!m_doc || editsBlockedAtSelection()) return false;
    if (m_hf.active) return changeSelectedPicture([horizontal](WriteDoc &d, int position) { return flipObject(d, position, horizontal); });   // (a shape of a header or footer is one object, in that story)
    const QVector<int> positions = selectedObjects();
    if (positions.isEmpty()) return false;
    const bool changed = changeObjects([&](WriteDoc &d) {
        QTextCursor block(d.story());
        block.beginEditBlock();
        bool any = false;
        for (const int p : positions) any = flipObject(d, p, horizontal) || any;
        block.endEditBlock();
        return any;
    });
    if (changed) {
        selectPicture(positions.first());
        m_moreObjects = positions.mid(1);
        m_moreObjectsRevision = m_doc->story()->revision();
    }
    return changed;
}

bool PageView::inlinePictureRect(int position, const PictureInfo &info, QRectF *rect)
{
    int page = 0;
    QLineF line;
    if (!caretLine(position, &page, &line) || page < 0 || page >= m_rects.size()) return false;
    const double descent = QFontMetricsF(charFormatAt(m_doc->story(), position).font()).descent();
    const double s = scale();
    const QRectF pr = m_rects[page].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
    *rect = QRectF(pr.left() + line.x1() * s, pr.top() + (line.y2() - descent - info.height) * s, info.width * s, info.height * s);
    return true;
}

namespace {
qint64 g_pictureRects = 0;
}

qint64 PageView::pictureRectsComputedForTest() { return g_pictureRects; }

bool PageView::pictureRect(int position, QRectF *rect)
{
    if (!m_doc || m_hf.active || m_note.active) return false;
    // The rectangle is worked out again when the picture, the text, the layout, the scroll, or the zoom changed (the pointer asks for it at every move).
    const RectKey key{m_doc, position, m_doc->story()->revision(), horizontalScrollBar()->value(), verticalScrollBar()->value(), m_zoom, m_layoutSerial, m_knownPages};
    if (m_rectCache.valid && m_rectCache.key == key) {
        *rect = m_rectCache.rect;
        return true;
    }
    ++g_pictureRects;
    m_rectCache.valid = false;
    if (!pictureRectUncached(position, rect)) return false;
    m_rectCache = {true, key, *rect};
    return true;
}

// ---- barcode fields: a DISPLAYBARCODE field is drawn as its bars, over the text its result is

namespace {
int g_barcodeScans = 0, g_barcodeBoxes = 0;
constexpr int kMostCachedBarcodes = 20000;
}

int PageView::barcodeScansForTest() { return g_barcodeScans; }
int PageView::barcodeBoxesForTest() { return g_barcodeBoxes; }

const QVector<mail::BarcodeField> &PageView::barcodeFieldList()
{
    static const QVector<mail::BarcodeField> none;
    if (!m_doc) return none;
    if (!m_barcodeList || m_barcodeDoc != m_doc || m_barcodeDirty) {
        if (m_barcodeDoc != m_doc) {
            QObject::disconnect(m_barcodeConnection);
            // An edit that does not touch a field (or its marks) only moves the places of the fields after it; one that does, or that puts a field mark in, finds them again. (An edit that takes away the
            // marks of a field that holds a barcode field is not told apart: that is a field inside a field, which is not listed.)
            QTextDocument *story = m_doc->story();
            m_barcodeConnection = connect(story, &QTextDocument::contentsChange, this, [this, story](int position, int removed, int added) {
                if (m_barcodeDirty || !m_barcodeList) return;
                if (added > 20000) {
                    m_barcodeDirty = true;
                    return;
                }
                for (int i = position; i < position + added; ++i)
                    if (story->characterAt(i) == QChar::ObjectReplacementCharacter) {
                        m_barcodeDirty = true;
                        return;
                    }
                for (const mail::BarcodeField &f : std::as_const(*m_barcodeList))
                    if (position <= f.to && position + removed >= f.begin) {
                        m_barcodeDirty = true;
                        return;
                    }
                const int delta = added - removed;
                if (!delta) return;
                for (mail::BarcodeField &f : *m_barcodeList)
                    if (f.begin > position) {
                        f.begin += delta;
                        f.from += delta;
                        f.to += delta;
                    }
            });
            m_barcodeDoc = m_doc;
        }
        ++g_barcodeScans;
        m_barcodeList = std::make_shared<QVector<mail::BarcodeField>>(mail::barcodeFields(*m_doc));
        m_barcodeLayouts = QVector<std::shared_ptr<void>>(m_barcodeList->size());
        m_barcodeDirty = false;
    }
    return *m_barcodeList;
}

// The bars of field `index`: made once for the field (and for any other with the same settings), not again at each paint.
std::shared_ptr<const void> PageView::barcodeBarsOf(int index)
{
    if (index < 0 || index >= m_barcodeLayouts.size()) return nullptr;
    if (!m_barcodeLayouts[index]) {
        const QJsonObject &settings = (*m_barcodeList)[index].settings;
        const QString key = QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));
        auto found = m_barcodeLayoutByJson.constFind(key);
        if (found == m_barcodeLayoutByJson.constEnd()) {
            if (m_barcodeLayoutByJson.size() >= kMostCachedBarcodes) m_barcodeLayoutByJson.clear();
            found = m_barcodeLayoutByJson.insert(key, std::make_shared<barcode::Layout>(barcodeLayout(settings)));
        }
        m_barcodeLayouts[index] = found.value();
    }
    return m_barcodeLayouts[index];
}

// The fields of the list that may be on a page: those whose place is on it or a page next to it (a position in a table or a frame can be drawn on the page before or after the one its text is on).
bool PageView::barcodeFieldsOnPage(int page, int *first, int *last)
{
    const QVector<mail::BarcodeField> &list = barcodeFieldList();
    if (list.isEmpty() || !m_doc) return false;
    flow::Paginator &pg = m_doc->pager();
    auto pageOf = [&](const mail::BarcodeField &f) { return pg.pageOfPosition(f.from); };
    const auto lo = std::partition_point(list.begin(), list.end(), [&](const mail::BarcodeField &f) { return pageOf(f) < page - 1; });
    const auto hi = std::partition_point(lo, list.end(), [&](const mail::BarcodeField &f) { return pageOf(f) <= page + 1; });
    *first = int(lo - list.begin());
    *last = int(hi - list.begin());
    return *first < *last;
}

bool PageView::barcodeFieldBox(const mail::BarcodeField &field, int *page, QRectF *rect)
{
    ++g_barcodeBoxes;
    int first = -1, last = -1;
    QLineF a, b;
    if (!caretLine(field.from, &first, &a) || !caretLine(field.to, &last, &b)) return false;
    if (first != last || std::abs(a.y1() - b.y1()) > 2 || b.x1() - a.x1() < 2) return false;   // (a result that goes over lines is left as the text it is)
    *page = first;
    *rect = QRectF(a.x1(), a.y1(), b.x1() - a.x1(), a.y2() - a.y1());
    return true;
}

void PageView::paintBarcodeFields(QPainter &p, int page)
{
    if (!m_doc || m_hf.active || m_note.active) return;
    int first = 0, last = 0;
    if (!barcodeFieldsOnPage(page, &first, &last)) return;
    for (int i = first; i < last; ++i) {
        const mail::BarcodeField &field = (*m_barcodeList)[i];
        int at = -1;
        QRectF box;
        if (!barcodeFieldBox(field, &at, &box) || at != page) continue;
        const auto bars = std::static_pointer_cast<const barcode::Layout>(barcodeBarsOf(i));
        if (!bars || !bars->error.isEmpty() || bars->size.isEmpty()) continue;
        const barcode::Layout &l = *bars;
        p.save();
        p.setClipRect(box);
        p.setRenderHint(QPainter::Antialiasing, false);
        p.fillRect(box, Qt::white);
        // A QR code stays square; a row of bars takes the width and the height of the line.
        double sx = box.width() / l.size.width(), sy = box.height() / l.size.height();
        if (field.settings.value(QLatin1String("type")).toInt() == int(barcode::Type::Qr)) sx = sy = std::min(sx, sy);
        p.translate(box.topLeft());
        p.scale(sx, sy);
        p.fillPath(barcodePath(l), Qt::black);
        p.restore();
    }
}

bool PageView::barcodeFieldRect(int begin, QRect *rect)
{
    const QVector<mail::BarcodeField> &list = barcodeFieldList();
    const auto it = std::lower_bound(list.begin(), list.end(), begin, [](const mail::BarcodeField &f, int b) { return f.begin < b; });
    if (it == list.end() || it->begin != begin) return false;
    int page = -1;
    QRectF box;
    if (!barcodeFieldBox(*it, &page, &box) || page >= m_rects.size()) return false;
    const double s = scale();
    const QRectF pr = m_rects[page].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
    *rect = QRectF(pr.left() + box.left() * s, pr.top() + box.top() * s, box.width() * s, box.height() * s).toAlignedRect();
    return true;
}

int PageView::barcodeFieldAtPoint(const QPoint &viewportPos)
{
    if (!m_doc || m_hf.active || m_note.active) return -1;
    // The page under the point, then only the fields of that page.
    for (int page = 0; page < m_rects.size(); ++page) {
        if (!m_rects[page].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value()).contains(viewportPos)) continue;
        int first = 0, last = 0;
        if (!barcodeFieldsOnPage(page, &first, &last)) return -1;
        for (int i = first; i < last; ++i) {
            QRect r;
            const int begin = (*m_barcodeList)[i].begin;
            if (barcodeFieldRect(begin, &r) && r.contains(viewportPos)) return begin;
        }
        return -1;
    }
    return -1;
}

bool PageView::pictureOnPage(int position, QRectF *onPage)
{
    int page = 0;
    if (m_doc && m_hf.active) return sideFloatingRect(position, onPage);   // (the place of a shape of a header or footer on the page)
    return m_doc && !m_note.active && floatingPictureRect(position, onPage, &page);
}

bool PageView::pictureRectUncached(int position, QRectF *rect)
{
    const PictureInfo info = pictureAt(*m_doc, m_doc->story(), position);
    if (!info.valid) return false;
    if (!info.floating) return inlinePictureRect(position, info, rect);
    QRectF onPage;
    int page = 0;
    if (!floatingPictureRect(position, &onPage, &page) || page >= m_rects.size()) return false;
    const double s = scale();
    const QRectF pr = m_rects[page].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
    *rect = QRectF(pr.left() + onPage.left() * s, pr.top() + onPage.top() * s, onPage.width() * s, onPage.height() * s);
    return true;
}

bool PageView::pictureHandlePoint(PictureHandle handle, QPointF *point)
{
    const int position = selectedPicture();
    QRectF r;
    if (position < 0) return false;
    if (m_pictureDrag.active) r = m_pictureDrag.now;
    else if (!pictureRect(position, &r)) return false;
    QPointF at;
    switch (handle) {
    case PictureHandle::TopLeft: at = r.topLeft(); break;
    case PictureHandle::Top: at = QPointF(r.center().x(), r.top()); break;
    case PictureHandle::TopRight: at = r.topRight(); break;
    case PictureHandle::Right: at = QPointF(r.right(), r.center().y()); break;
    case PictureHandle::BottomRight: at = r.bottomRight(); break;
    case PictureHandle::Bottom: at = QPointF(r.center().x(), r.bottom()); break;
    case PictureHandle::BottomLeft: at = r.bottomLeft(); break;
    case PictureHandle::Left: at = QPointF(r.left(), r.center().y()); break;
    case PictureHandle::Body: *point = r.center(); return true;
    default: return false;
    }
    const double turn = selectedTurn();
    *point = turn == 0 ? at : turnedAboutCenter(at, r, turn);
    return true;
}

double PageView::selectedTurn()
{
    if (m_pictureDrag.active) return m_pictureDrag.info.rotation;
    if (m_hf.active) {
        const int side = selectedSidePicture();
        return side >= 0 && m_doc ? pictureAt(*m_doc, m_hf.story, side).rotation : 0.0;
    }
    return selectedPicture() >= 0 ? shapeCache().info.rotation : 0.0;
}

Qt::CursorShape PageView::sizeCursorFor(PictureHandle handle, double degrees)
{
    double way = 0;   // (the way the handle points from the center, clockwise from the right, as the screen counts)
    switch (handle) {
    case PictureHandle::BottomRight: way = 45; break;
    case PictureHandle::Bottom: way = 90; break;
    case PictureHandle::BottomLeft: way = 135; break;
    case PictureHandle::Left: way = 180; break;
    case PictureHandle::TopLeft: way = 225; break;
    case PictureHandle::Top: way = 270; break;
    case PictureHandle::TopRight: way = 315; break;
    default: break;
    }
    const double a = std::fmod(std::fmod(way + degrees, 180.0) + 180.0, 180.0);
    switch (int(std::lround(a / 45.0)) % 4) {
    case 1: return Qt::SizeFDiagCursor;
    case 2: return Qt::SizeVerCursor;
    case 3: return Qt::SizeBDiagCursor;
    default: return Qt::SizeHorCursor;
    }
}

QPointF PageView::turnedAboutCenter(const QPointF &p, const QRectF &frame, double degrees) const
{
    const double a = degrees * M_PI / 180.0, cs = std::cos(a), sn = std::sin(a);
    const QPointF v = p - frame.center();
    return QPointF(frame.center().x() + v.x() * cs - v.y() * sn, frame.center().y() + v.x() * sn + v.y() * cs);
}

const PageView::ShapeCache &PageView::shapeCache() const
{
    // (The shape of a header or footer being edited is read from its own story.)
    const int position = selectedPictureForCommands();
    const QTextDocument *story = !m_doc ? nullptr : m_hf.active ? m_hf.story : m_doc->story();
    const int revision = story ? story->revision() : -1;
    ShapeCache &c = m_shapeCache;
    if (c.valid && c.position == position && c.revision == revision && c.story == story && c.editPoints == m_editPoints && c.editWrap == m_editWrap) return c;
    c = ShapeCache();
    c.valid = true;
    c.position = position;
    c.revision = revision;
    c.story = story;
    c.editPoints = m_editPoints;
    c.editWrap = m_editWrap;
    if (m_doc && position >= 0 && !editsBlockedAtSelection()) {
        c.info = pictureAt(*m_doc, m_hf.active ? m_hf.story : m_doc->story(), position);
        if (c.info.valid && c.info.editable && (c.info.kind == DrawnKind::Shape || c.info.kind == DrawnKind::TextBox)) {
            if (!m_editWrap) c.handles = shapeAdjustHandles(*m_doc, position);
            if (m_editPoints) c.points = shapePoints(*m_doc, position);
        }
        // The points of a tight wrap's outline, in points from the picture's corner.
        // (A square wrap shows the outline it would start with; it becomes a tight one with the first point that is moved, put in, or taken out, so that ending the mode with none leaves it as it was.)
        const bool wrapEdited = m_editWrap && !m_hf.active && c.info.valid && c.info.editable && hasWrapPoints(c.info.kind) && c.info.floating;
        if (wrapEdited) c.info.wrapOutline = startingWrapOutline(*m_doc, position, c.info);
        if (wrapEdited && (c.info.wrap == PictureWrap::Tight || c.info.wrap == PictureWrap::Square))
            for (const QPointF &p : c.info.wrapOutline) c.points.push_back(QPointF(p.x() * c.info.width, p.y() * c.info.height));
    }
    return c;
}

bool PageView::pointsActive() const
{
    // (The points of a shape are pulled in a header or footer too; the outline a wrap goes round is a body picture's.)
    return (m_editPoints || (m_editWrap && !m_hf.active)) && m_doc && !editsBlockedAtSelection() && !m_note.active && !shapeCache().points.isEmpty();
}

void PageView::setEditWrap(bool on)
{
    if (m_editWrap == on) return;
    m_editWrap = on;
    if (on && m_editPoints) {
        m_editPoints = false;   // (the outline the text goes round and the shape's own points are not edited together)
        Q_EMIT caretChanged();   // (the commands show which is on)
    }
    viewport()->update();
}

// Going into, between, or out of the header or footer ends Edit Points (its points belong to the shape of one story) and drops what was worked out for the shape of the other.
void PageView::endShapePointsForStoryChange()
{
    m_shapeCache = ShapeCache();
    m_pictureDrag = PictureDrag();
    if (!m_editPoints) return;
    m_editPoints = false;   // (the caller's own caretMoved tells the commands)
    viewport()->update();
}

void PageView::setEditPoints(bool on)
{
    m_editPoints = on;
    m_editPointsAt = on ? selectedPictureForCommands() : -1;
    if (on && m_editWrap) {
        m_editWrap = false;
        Q_EMIT caretChanged();
    }
    viewport()->update();
}

QVector<QPointF> PageView::pointViewPositions()
{
    QVector<QPointF> out;
    if (!pointsActive()) return out;
    const int position = selectedPictureForCommands();
    QRectF r;
    if (m_pictureDrag.active && m_pictureDrag.handle == PictureHandle::Body) r = m_pictureDrag.now;
    else if (!(m_hf.active ? sidePictureRect(position, &r) : pictureRect(position, &r))) return out;
    const double s = scale(), rotation = shapeCache().info.rotation;
    const QVector<QPointF> &points = shapeCache().points;
    for (int i = 0; i < points.size(); ++i) {
        QPointF at(r.left() + points[i].x() * s, r.top() + points[i].y() * s);
        if (m_pictureDrag.active && m_pictureDrag.handle == PictureHandle::Point && m_pictureDrag.adjust == i) at = turnedAboutCenter(m_pictureDrag.at, r, -rotation);
        out.push_back(turnedAboutCenter(at, r, rotation));
    }
    return out;
}

QVector<std::pair<int, QPointF>> PageView::adjustHandlePoints()
{
    QVector<std::pair<int, QPointF>> out;
    // (A shape of a header or footer being edited has its yellow handles too.)
    const int position = selectedPictureForCommands();
    if (!m_doc || position < 0 || editsBlockedAtSelection() || m_note.active) return out;
    PictureInfo info;
    QVector<ShapeHandle> handles;
    if (m_hf.active) {
        info = pictureAt(*m_doc, m_hf.story, position);
        if (info.valid && info.editable && (info.kind == DrawnKind::Shape || info.kind == DrawnKind::TextBox)) handles = shapeAdjustHandles(*m_doc, position);
    } else {
        info = shapeCache().info;
        handles = shapeCache().handles;
    }
    if (!info.valid || !info.editable || (info.kind != DrawnKind::Shape && info.kind != DrawnKind::TextBox)) return out;
    QRectF r;
    if (m_pictureDrag.active && (m_pictureDrag.handle == PictureHandle::Body || m_pictureDrag.handle == PictureHandle::Rotate)) r = m_pictureDrag.now;
    else if (!(m_hf.active ? sidePictureRect(position, &r) : pictureRect(position, &r))) return out;
    const double s = scale();
    for (const ShapeHandle &h : handles) {
        QPointF at(r.left() + h.at.x() * s, r.top() + h.at.y() * s);
        if (m_pictureDrag.active && m_pictureDrag.handle == PictureHandle::Adjust && m_pictureDrag.adjust == h.index) at = turnedAboutCenter(m_pictureDrag.at, r, -info.rotation);
        out.push_back({h.index, turnedAboutCenter(at, r, info.rotation)});
    }
    return out;
}

bool PageView::rotateHandlePoint(QPointF *point)
{
    const int position = selectedPictureForCommands();
    if (!m_doc || position < 0 || editsBlockedAtSelection() || m_note.active) return false;
    // (A shape of a header or footer being edited has its turning handle too.)
    const PictureInfo info = m_hf.active ? pictureAt(*m_doc, m_hf.story, position) : shapeCache().info;
    if (!info.valid || !info.editable || (info.kind != DrawnKind::Shape && info.kind != DrawnKind::TextBox)) return false;
    QRectF r;
    if (!(m_hf.active ? sidePictureRect(position, &r) : pictureRect(position, &r))) return false;
    *point = turnedAboutCenter(QPointF(r.center().x(), r.top() - 24), r, info.rotation);
    return true;
}

PageView::PictureHandle PageView::pictureHandleAt(const QPoint &pos)
{
    if (m_hf.active) {
        // (A picture of a header or footer: the eight handles of its size, and its body.)
        const int side = selectedSidePicture();
        QRectF r;
        if (side < 0 || !sidePictureRect(side, &r)) return PictureHandle::None;
        if (m_pictureDrag.active) r = m_pictureDrag.now;
        const double turn = selectedTurn();   // (a turned shape has its handles on its turned outline)
        if (pictureAt(*m_doc, m_hf.story, side).editable) {
            if (m_editPoints) {
                const QVector<QPointF> points = pointViewPositions();
                for (int i = 0; i < points.size(); ++i)
                    if (std::abs(pos.x() - points[i].x()) <= kHandleSize / 2 + 2 && std::abs(pos.y() - points[i].y()) <= kHandleSize / 2 + 2) {
                        m_adjustHandleHit = i;
                        return PictureHandle::Point;
                    }
            }
            for (const auto &h : adjustHandlePoints())
                if (std::abs(pos.x() - h.second.x()) <= kHandleSize / 2 + 2 && std::abs(pos.y() - h.second.y()) <= kHandleSize / 2 + 2) {
                    m_adjustHandleHit = h.first;
                    return PictureHandle::Adjust;
                }
            if (QPointF at; rotateHandlePoint(&at) && std::abs(pos.x() - at.x()) <= kHandleSize / 2 + 2 && std::abs(pos.y() - at.y()) <= kHandleSize / 2 + 2) return PictureHandle::Rotate;
            for (PictureHandle h : {PictureHandle::TopLeft, PictureHandle::TopRight, PictureHandle::BottomRight, PictureHandle::BottomLeft, PictureHandle::Top, PictureHandle::Right,
                                    PictureHandle::Bottom, PictureHandle::Left}) {
                const bool l = h == PictureHandle::Left || h == PictureHandle::TopLeft || h == PictureHandle::BottomLeft;
                const bool rt = h == PictureHandle::Right || h == PictureHandle::TopRight || h == PictureHandle::BottomRight;
                const bool t = h == PictureHandle::Top || h == PictureHandle::TopLeft || h == PictureHandle::TopRight;
                const bool b = h == PictureHandle::Bottom || h == PictureHandle::BottomLeft || h == PictureHandle::BottomRight;
                const QPointF at0(l ? r.left() : rt ? r.right() : r.center().x(), t ? r.top() : b ? r.bottom() : r.center().y());
                const QPointF at = turn == 0 ? at0 : turnedAboutCenter(at0, r, turn);
                if (std::abs(pos.x() - at.x()) <= kHandleSize / 2 + 1 && std::abs(pos.y() - at.y()) <= kHandleSize / 2 + 1) return h;
            }
        }
        return r.contains(turn == 0 ? QPointF(pos) : turnedAboutCenter(pos, r, -turn)) ? PictureHandle::Body : PictureHandle::None;
    }
    if (selectedPicture() < 0) return PictureHandle::None;
    if (m_editPoints || m_editWrap) {
        const QVector<QPointF> points = pointViewPositions();
        for (int i = 0; i < points.size(); ++i)
            if (std::abs(pos.x() - points[i].x()) <= kHandleSize / 2 + 2 && std::abs(pos.y() - points[i].y()) <= kHandleSize / 2 + 2) {
                m_adjustHandleHit = i;
                return PictureHandle::Point;
            }
    }
    for (const auto &h : adjustHandlePoints())
        if (std::abs(pos.x() - h.second.x()) <= kHandleSize / 2 + 2 && std::abs(pos.y() - h.second.y()) <= kHandleSize / 2 + 2) {
            m_adjustHandleHit = h.first;
            return PictureHandle::Adjust;
        }
    if (QPointF turn; rotateHandlePoint(&turn) && std::abs(pos.x() - turn.x()) <= kHandleSize / 2 + 2 && std::abs(pos.y() - turn.y()) <= kHandleSize / 2 + 2) return PictureHandle::Rotate;
    for (PictureHandle h : {PictureHandle::TopLeft, PictureHandle::TopRight, PictureHandle::BottomRight, PictureHandle::BottomLeft, PictureHandle::Top, PictureHandle::Right, PictureHandle::Bottom,
                            PictureHandle::Left}) {
        QPointF at;
        if (pictureHandlePoint(h, &at) && std::abs(pos.x() - at.x()) <= kHandleSize / 2 + 1 && std::abs(pos.y() - at.y()) <= kHandleSize / 2 + 1) return h;
    }
    QRectF r;
    if (pictureRect(selectedPicture(), &r) && r.contains(turnedAboutCenter(pos, r, -selectedTurn()))) return PictureHandle::Body;
    return PictureHandle::None;
}

int PageView::pictureAtPoint(const QPoint &pos)
{
    if (!m_doc || m_hf.active || m_note.active || m_rects.isEmpty()) return -1;
    const Hit hit = hitAt(pos);
    if (hit.page < 0) return -1;
    if (const int floating = floatingPictureAt(hit); floating >= 0) return floating;
    const int at = positionAt(hit);
    for (const int p : {at, at - 1}) {
        if (p < 0 || !isDrawnObjectAt(m_doc->story(), p)) continue;
        const PictureInfo info = pictureAt(*m_doc, m_doc->story(), p);
        QRectF r;
        if (info.valid && !info.floating && inlinePictureRect(p, info, &r) && r.contains(pos)) return p;
    }
    return -1;
}

bool PageView::beginSidePictureDrag(QMouseEvent *e)
{
    if (!m_doc || !m_hf.active || e->button() != Qt::LeftButton) return false;
    const QPoint pos = e->position().toPoint();
    if (e->modifiers() == Qt::ControlModifier && m_editPoints && pointsActive()) {
        // Ctrl+click on a point of the shape takes it away; on the outline, puts one in (each one step, kept in the header or footer).
        const int target = selectedSidePicture();
        QRectF frame;
        if (target < 0 || !sidePictureRect(target, &frame)) return false;
        const bool onPoint = pictureHandleAt(pos) == PictureHandle::Point;
        const int hit = m_adjustHandleHit;
        const double s = scale(), rotation = pictureAt(*m_doc, m_hf.story, target).rotation;
        const QPointF local = turnedAboutCenter(pos, frame, -rotation);
        changeSelectedPicture([&](WriteDoc &d, int at) {
            return onPoint ? deleteShapePoint(d, at, hit) : insertShapePoint(d, at, QPointF((local.x() - frame.left()) / s, (local.y() - frame.top()) / s), 6.0 / s);
        });
        m_pictureDrag = PictureDrag();
        return true;
    }
    if (e->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier)) return false;
    PictureHandle handle = pictureHandleAt(pos);
    // (A handle starts a size; the body of a floating object starts a move, as in the text. A press on any other picture selects it, as before.)
    if (handle == PictureHandle::None) {
        const int under = sidePictureAtPoint(pos);
        if (under < 0 || !pictureAt(*m_doc, m_hf.story, under).floating) return false;
        selectSidePicture(under);
        handle = PictureHandle::Body;
    } else if (handle == PictureHandle::Body && !pictureAt(*m_doc, m_hf.story, selectedSidePicture()).floating) {
        return false;
    }
    const int side = selectedSidePicture();
    QRectF r;
    if (side < 0 || editsBlockedAtSelection() || !sidePictureRect(side, &r)) return true;   // (a press on a handle keeps the picture selected)
    m_pictureDrag = PictureDrag();
    m_pictureDrag.active = true;
    m_pictureDrag.handle = handle;
    m_pictureDrag.at = pos;
    m_pictureDrag.from = pos;
    m_pictureDrag.position = side;
    m_pictureDrag.adjust = m_adjustHandleHit;
    m_pictureDrag.scrollAtStart = QPoint(horizontalScrollBar()->value(), verticalScrollBar()->value());
    m_pictureDrag.start = m_pictureDrag.now = r;
    m_pictureDrag.info = pictureAt(*m_doc, m_hf.story, side);
    m_pictureDrag.floating = m_pictureDrag.info.floating;
    m_pictureDragPage = m_pictureDrag.floating ? sidePage() : -1;
    return true;
}

bool PageView::beginPictureDrag(QMouseEvent *e)
{
    if (m_hf.active) return beginSidePictureDrag(e);
    if (!m_doc || editsBlockedAtSelection() || m_hf.active || m_note.active || e->button() != Qt::LeftButton) return false;
    const QPoint pos = e->position().toPoint();
    int target = selectedPicture();
    // Ctrl+click on another object adds it to the selection (or takes it out).
    if (target >= 0 && (e->modifiers() & Qt::ControlModifier)) {
        const int other = pictureAtPoint(pos);
        if (other >= 0 && other != target) {
            toggleObjectInSelection(other);
            m_pictureDrag = PictureDrag();
            return true;
        }
    }
    PictureHandle handle = target >= 0 ? pictureHandleAt(pos) : PictureHandle::None;
    if (target >= 0 && pointsActive() && (e->modifiers() & Qt::ControlModifier)) {
        // Ctrl+click on a point takes it away; on the outline, puts one in.
        QRectF frame;
        if (pictureRect(target, &frame)) {
            m_doc->pictureNotice.clear();
            const double s = scale(), rotation = pictureAt(*m_doc, m_doc->story(), target).rotation;
            bool changed = false;
            if (m_editWrap) {
                const PictureInfo now = shapeCache().info;
                QPolygonF outline;
                if (handle == PictureHandle::Point) {
                    outline = jp::wrapOutlineWithout(now.wrapOutline, m_adjustHandleHit);
                } else if (now.width > 0 && now.height > 0) {
                    const QPointF local = turnedAboutCenter(pos, frame, -rotation);
                    outline = jp::wrapOutlineWithPoint(now.wrapOutline, QPointF((local.x() - frame.left()) / s / now.width, (local.y() - frame.top()) / s / now.height), 6.0 / s, QSizeF(now.width, now.height));
                }
                changed = outline != now.wrapOutline && setPictureWrapOutline(*m_doc, target, outline);
            } else if (handle == PictureHandle::Point) {
                changed = deleteShapePoint(*m_doc, target, m_adjustHandleHit);
            } else {
                const QPointF local = turnedAboutCenter(pos, frame, -rotation);
                changed = insertShapePoint(*m_doc, target, QPointF((local.x() - frame.left()) / s, (local.y() - frame.top()) / s), 6.0 / s);
            }
            if (changed) {
                selectPicture(target);
                Q_EMIT contentChanged();
            } else if (!m_doc->pictureNotice.isEmpty()) {
                Q_EMIT notice(m_doc->pictureNotice);
            }
            m_pictureDrag = PictureDrag();
            return true;
        }
    }
    if (handle == PictureHandle::None) {
        target = pictureAtPoint(pos);
        if (target < 0) return false;
        if (e->modifiers() & Qt::ShiftModifier) return false;   // (a selection that goes on past the picture)
        selectPicture(target);
        handle = PictureHandle::Body;
    }
    QRectF r;
    const PictureInfo info = pictureAt(*m_doc, m_doc->story(), target);
    if (!pictureRect(target, &r)) return true;
    m_pictureDrag = PictureDrag();
    if (!info.editable) return true;   // (selected, not changed)
    m_pictureDrag.active = true;
    m_pictureDrag.handle = handle;
    m_pictureDrag.adjust = m_adjustHandleHit;
    m_pictureDrag.at = pos;
    m_pictureDrag.position = target;
    m_pictureDrag.from = pos;
    m_pictureDrag.scrollAtStart = QPoint(horizontalScrollBar()->value(), verticalScrollBar()->value());
    m_pictureDrag.start = m_pictureDrag.now = r;
    m_pictureDrag.floating = info.floating;
    m_pictureDrag.info = info;
    m_pictureDragPage = -1;
    if (info.floating) {
        QRectF onPage;
        floatingPictureRect(target, &onPage, &m_pictureDragPage);
    }
    return true;
}

void PageView::updatePictureDrag(const QPoint &pos, Qt::KeyboardModifiers modifiers)
{
    PictureDrag &d = m_pictureDrag;
    if (!d.active) return;
    QPointF delta = QPointF(pos) - d.from;
    const double turn = d.handle == PictureHandle::Body || d.info.rotation == 0 ? 0.0 : d.info.rotation;   // (a turned object is sized along its own sides)
    if (turn != 0) delta = turnedAboutCenter(delta, QRectF(), -turn);
    if (!d.moved && std::abs(delta.x()) < kDragStart && std::abs(delta.y()) < kDragStart) return;
    d.moved = true;
    const double s = scale(), least = kLeastPictureSize * s;
    QRectF r = d.start;
    d.at = pos;
    if (d.handle == PictureHandle::Adjust || d.handle == PictureHandle::Rotate || d.handle == PictureHandle::Point) {
        d.now = d.start;
        viewport()->update();
        return;
    }
    d.lines.clear();
    d.altHeld = modifiers & Qt::AltModifier;
    if (d.handle == PictureHandle::Body) {
        r.translate(delta);
        snapDragBox(d, &r, true, false, false, false, false, modifiers);
    } else {
        const bool left = d.handle == PictureHandle::Left || d.handle == PictureHandle::TopLeft || d.handle == PictureHandle::BottomLeft;
        const bool right = d.handle == PictureHandle::Right || d.handle == PictureHandle::TopRight || d.handle == PictureHandle::BottomRight;
        const bool top = d.handle == PictureHandle::Top || d.handle == PictureHandle::TopLeft || d.handle == PictureHandle::TopRight;
        const bool bottom = d.handle == PictureHandle::Bottom || d.handle == PictureHandle::BottomLeft || d.handle == PictureHandle::BottomRight;
        if ((left || right) && (top || bottom) && (d.info.kind == DrawnKind::Picture || (modifiers & Qt::ShiftModifier))) {
            // A corner keeps the picture's proportions: the side that moved the farther, in proportion, sets the size.
            const double kx = (d.start.width() + (right ? delta.x() : -delta.x())) / d.start.width();
            const double ky = (d.start.height() + (bottom ? delta.y() : -delta.y())) / d.start.height();
            double k = std::abs(kx - 1) > std::abs(ky - 1) ? kx : ky;
            const QPointF fixed(left ? d.start.right() : d.start.left(), top ? d.start.bottom() : d.start.top());
            auto grown = [&](double factor) {
                factor = std::max(factor, std::max(least / d.start.width(), least / d.start.height()));
                factor = std::min(factor, kMostPictureSize * s / std::max(d.start.width(), d.start.height()));   // (and no larger than a picture may be)
                const QSizeF size(d.start.width() * factor, d.start.height() * factor);
                return QRectF(QPointF(left ? fixed.x() - size.width() : fixed.x(), top ? fixed.y() - size.height() : fixed.y()), size);
            };
            r = grown(k);
            // The sides that move may go to the grid or a guide; the proportions stay, so the side that went takes the other with it.
            QRectF snapped = r;
            snapDragBox(d, &snapped, false, left, right, top, bottom, modifiers);
            if (snapped != r) {
                const double kw = snapped.width() / d.start.width(), kh = snapped.height() / d.start.height();
                const bool xChanged = std::abs(snapped.width() - r.width()) > 0.001, yChanged = std::abs(snapped.height() - r.height()) > 0.001;   // (points turned to pixels and back are not exact)
                const bool byX = xChanged && (!yChanged || std::abs(kw - k) <= std::abs(kh - k));
                r = grown(byX ? kw : kh);
                QVector<QLineF> kept;   // (only the line of the side that decided)
                for (const QLineF &l : d.lines)
                    if ((l.x1() == l.x2()) == byX) kept << l;
                d.lines = kept;
            }
        } else {
            // (A shape or text box is free to take any proportions at a corner too.)
            if (left) r.setLeft(std::max(std::min(d.start.left() + delta.x(), d.start.right() - least), d.start.right() - kMostPictureSize * s));
            if (right) r.setRight(std::min(std::max(d.start.right() + delta.x(), d.start.left() + least), d.start.left() + kMostPictureSize * s));
            if (top) r.setTop(std::max(std::min(d.start.top() + delta.y(), d.start.bottom() - least), d.start.bottom() - kMostPictureSize * s));
            if (bottom) r.setBottom(std::min(std::max(d.start.bottom() + delta.y(), d.start.top() + least), d.start.top() + kMostPictureSize * s));
            snapDragBox(d, &r, false, left, right, top, bottom, modifiers);
        }
    }
    if (turn != 0) {
        // (The sides that did not move stay where they were on the page: the frame is put about the turned place of the middle of the sized one.)
        r = QRectF(QPointF(), r.size()).translated(turnedAboutCenter(r.center(), d.start, turn) - QPointF(r.width() / 2, r.height() / 2));
    }
    d.now = r;
    viewport()->update();
}

void PageView::endPictureDrag(const QPoint &pos, Qt::KeyboardModifiers modifiers)
{
    if (!m_pictureDrag.active) return;
    const UntrackedGesture untrackedNote(m_doc);
    updatePictureDrag(pos, m_pictureDrag.altHeld ? (modifiers | Qt::AltModifier) : (modifiers & ~Qt::AltModifier));
    const PictureDrag d = m_pictureDrag;
    m_pictureDrag = PictureDrag();
    viewport()->update();
    if (!d.moved || !m_doc) return;
    const double s = scale();
    // (The step is named for what the drag did.)
    const WriteDoc::StepName stepName(*m_doc, d.handle == PictureHandle::Adjust ? tr("Adjust Shape") : d.handle == PictureHandle::Point ? (m_editWrap ? tr("Edit Wrap Points") : tr("Edit Points"))
                                              : d.handle == PictureHandle::Rotate ? tr("Rotate") : d.handle == PictureHandle::Body ? tr("Move") : tr("Resize"));
    if (m_hf.active) {
        // (A header or footer picture's size, or the place of a floating one, in one step; the picture stays selected. The anchor stays in its story: only the offsets change.)
        selectSidePicture(d.position);
        if (d.handle == PictureHandle::Body) {
            if (!d.floating || m_pictureDragPage < 0 || m_pictureDragPage >= m_rects.size()) return;
            const QRectF pr = m_rects[m_pictureDragPage].translated(-d.scrollAtStart.x(), -d.scrollAtStart.y());
            changeSelectedPicture([&](WriteDoc &doc, int position) { return setPicturePlace(doc, position, (d.now.left() - pr.left()) / s, (d.now.top() - pr.top()) / s); });
            return;
        }
        if (d.handle == PictureHandle::Rotate) {
            const QPointF v = d.at - d.start.center();
            double degrees = std::atan2(v.y(), v.x()) * 180.0 / M_PI + 90.0;
            if (modifiers & Qt::ShiftModifier) degrees = std::round(degrees / 15.0) * 15.0;
            degrees = std::fmod(std::fmod(degrees, 360.0) + 360.0, 360.0);
            changeSelectedPicture([&](WriteDoc &doc, int position) { return setShapeRotation(doc, position, degrees); });
            return;
        }
        if (d.handle == PictureHandle::Point) {
            const QPointF local = turnedAboutCenter(d.at, d.start, -d.info.rotation);
            changeSelectedPicture([&](WriteDoc &doc, int position) { return moveShapePoint(doc, position, d.adjust, QPointF((local.x() - d.start.left()) / s, (local.y() - d.start.top()) / s)); });
            return;
        }
        if (d.handle == PictureHandle::Adjust) {
            const QPointF local = turnedAboutCenter(d.at, d.start, -d.info.rotation);
            changeSelectedPicture([&](WriteDoc &doc, int position) { return setShapeAdjustment(doc, position, d.adjust, QPointF((local.x() - d.start.left()) / s, (local.y() - d.start.top()) / s)); });
            return;
        }
        // (A side that moves moves the place of a floating one too, as in the text.)
        std::optional<QPointF> place;
        const bool movesLeft = d.handle == PictureHandle::Left || d.handle == PictureHandle::TopLeft || d.handle == PictureHandle::BottomLeft;
        const bool movesTop = d.handle == PictureHandle::Top || d.handle == PictureHandle::TopLeft || d.handle == PictureHandle::TopRight;
        if (d.floating && (movesLeft || movesTop || d.info.rotation != 0) && m_pictureDragPage >= 0 && m_pictureDragPage < m_rects.size()) {
            const QRectF pr = m_rects[m_pictureDragPage].translated(-d.scrollAtStart.x(), -d.scrollAtStart.y());
            place = QPointF((d.now.left() - pr.left()) / s, (d.now.top() - pr.top()) / s);
        }
        changeSelectedPicture([&](WriteDoc &doc, int position) { return setPictureBox(doc, position, d.now.width() / s, d.now.height() / s, place); });
        return;
    }
    m_doc->pictureNotice.clear();
    bool changed = false;
    int selectAt = d.position;
    if (d.handle == PictureHandle::Adjust) {
        const QPointF local = turnedAboutCenter(d.at, d.start, -d.info.rotation);
        changed = setShapeAdjustment(*m_doc, d.position, d.adjust, QPointF((local.x() - d.start.left()) / s, (local.y() - d.start.top()) / s));
    } else if (d.handle == PictureHandle::Point) {
        const QPointF local = turnedAboutCenter(d.at, d.start, -d.info.rotation);
        if (m_editWrap) {
            const PictureInfo now = shapeCache().info;
            changed = now.width > 0 && now.height > 0
                      && setPictureWrapOutline(*m_doc, d.position, jp::wrapOutlineMoved(now.wrapOutline, d.adjust, QPointF((local.x() - d.start.left()) / s / now.width, (local.y() - d.start.top()) / s / now.height)));
        } else {
            changed = moveShapePoint(*m_doc, d.position, d.adjust, QPointF((local.x() - d.start.left()) / s, (local.y() - d.start.top()) / s));
        }
    } else if (d.handle == PictureHandle::Rotate) {
        const QPointF v = d.at - d.start.center();
        double degrees = std::atan2(v.y(), v.x()) * 180.0 / M_PI + 90.0;
        if (modifiers & Qt::ShiftModifier) degrees = std::round(degrees / 15.0) * 15.0;
        degrees = std::fmod(std::fmod(degrees, 360.0) + 360.0, 360.0);
        changed = setShapeRotation(*m_doc, d.position, degrees);
    } else if (d.handle == PictureHandle::Body) {
        if (d.floating) {
            if (m_pictureDragPage >= 0 && m_pictureDragPage < m_rects.size()) {
                const QRectF pr = m_rects[m_pictureDragPage].translated(-d.scrollAtStart.x(), -d.scrollAtStart.y());
                // The others selected with it move the same way, in the same step.
                const QVector<int> together = selectedObjects();
                QVector<std::pair<int, QRectF>> others;
                for (const int p : together) {
                    QRectF onPage;
                    int otherPage = 0;
                    if (p != d.position && pictureAt(*m_doc, m_doc->story(), p).floating && floatingPictureRect(p, &onPage, &otherPage)) others.push_back({p, onPage});
                }
                const WriteDoc::StepGroup step(*m_doc);
                const QRectF startOnPage((d.start.left() - pr.left()) / s, (d.start.top() - pr.top()) / s, d.start.width() / s, d.start.height() / s);
                changed = setPicturePlace(*m_doc, d.position, (d.now.left() - pr.left()) / s, (d.now.top() - pr.top()) / s, !others.isEmpty());
                const QPointF delta((d.now.left() - d.start.left()) / s, (d.now.top() - d.start.top()) / s);
                for (const auto &o : others) setPicturePlace(*m_doc, o.first, o.second.left() + delta.x(), o.second.top() + delta.y(), true);
                if (changed) {
                    QVector<std::pair<int, QRectF>> moved{{d.position, startOnPage.translated(delta)}};
                    for (const auto &o : others) moved.push_back({o.first, o.second.translated(delta)});
                    rerouteGluedConnectors(moved);
                }
                if (changed && !others.isEmpty()) {
                    QVector<int> keep = together;
                    keep.removeAll(d.position);
                    keep.push_front(d.position);
                    selectPicture(d.position);
                    m_moreObjects = keep.mid(1);
                    m_moreObjectsRevision = -2;   // (set again below, once the text has changed)
                }
            }
        } else {
            const int to = positionAt(hitAt(pos));
            if (to >= 0 && movePictureInText(*m_doc, d.position, to)) {
                changed = true;
                selectAt = to > d.position ? to - 1 : to;
            }
        }
    } else {
        std::optional<QPointF> place;
        const bool movesLeft = d.handle == PictureHandle::Left || d.handle == PictureHandle::TopLeft || d.handle == PictureHandle::BottomLeft;
        const bool movesTop = d.handle == PictureHandle::Top || d.handle == PictureHandle::TopLeft || d.handle == PictureHandle::TopRight;
        if (d.floating && (movesLeft || movesTop || d.info.rotation != 0) && m_pictureDragPage >= 0 && m_pictureDragPage < m_rects.size()) {
            const QRectF pr = m_rects[m_pictureDragPage].translated(-d.scrollAtStart.x(), -d.scrollAtStart.y());
            place = QPointF((d.now.left() - pr.left()) / s, (d.now.top() - pr.top()) / s);
        }
        const WriteDoc::StepGroup step(*m_doc);
        changed = setPictureBox(*m_doc, d.position, d.now.width() / s, d.now.height() / s, place);
        if (changed && d.floating && m_pictureDragPage >= 0 && m_pictureDragPage < m_rects.size()) {
            const QRectF pr = m_rects[m_pictureDragPage].translated(-d.scrollAtStart.x(), -d.scrollAtStart.y());
            rerouteGluedConnectors({{d.position, QRectF((d.now.left() - pr.left()) / s, (d.now.top() - pr.top()) / s, d.now.width() / s, d.now.height() / s)}});
        }
    }
    if (!changed && !m_doc->pictureNotice.isEmpty()) Q_EMIT notice(m_doc->pictureNotice);
    if (changed) {
        const bool keepOthers = m_moreObjectsRevision == -2;
        const QVector<int> others = m_moreObjects;
        selectPicture(selectAt);
        if (keepOthers) {
            m_moreObjects = others;
            m_moreObjectsRevision = m_doc->story()->revision();
        }
        Q_EMIT contentChanged();
    }
    m_moreObjectsRevision = m_moreObjectsRevision == -2 ? -1 : m_moreObjectsRevision;
    Q_EMIT caretChanged();
}

// ---- Crop With Handles

bool PageView::setCropMode(bool on)
{
    m_cropDrag = CropDrag();
    if (!on) {
        const bool was = m_cropMode;
        m_cropMode = false;
        m_cropPosition = -1;
        m_cropStory = nullptr;
        m_cropWhole = QImage();
        if (was) {
            viewport()->update();
            Q_EMIT caretChanged();
        }
        return true;
    }
    const int position = selectedPictureForCommands();
    if (!m_doc || position < 0 || m_note.active || editsBlockedAtSelection()) return false;
    const PictureInfo info = pictureAt(*m_doc, commandStory(), position);
    if (m_hf.active && info.floating) return false;   // (a picture set at a place in a header has no frame to pull there)
    if (!info.valid || !info.editable || info.kind != DrawnKind::Picture || std::abs(std::remainder(info.rotation, 360.0)) > 0.01 || info.flipH || info.flipV) return false;
    m_cropMode = true;
    m_cropPosition = position;
    m_cropStory = commandStory();
    m_cropWhole = pictureWholeImageAt(*m_doc, position);
    viewport()->update();
    Q_EMIT caretChanged();
    return true;
}

bool PageView::beginCropDrag(QMouseEvent *e)
{
    if (!cropOn() || e->button() != Qt::LeftButton) return false;
    const QPoint pos = e->position().toPoint();
    QRectF r;
    if (!commandPictureRect(m_cropPosition, &r)) return false;
    const PictureInfo info = pictureAt(*m_doc, commandStory(), m_cropPosition);
    jp::CropView view = jp::cropViewOf(r.size(), jp::CropShares{info.cropLeft, info.cropTop, info.cropRight, info.cropBottom});
    view.frame.translate(r.topLeft());
    view.image.translate(r.topLeft());
    int handle = -2;
    for (int i = 0; i < jp::kCropHandles && handle == -2; ++i) {
        const QPointF at = jp::cropHandlePoint(view.frame, i);
        if (std::abs(pos.x() - at.x()) <= kHandleSize / 2 + 2 && std::abs(pos.y() - at.y()) <= kHandleSize / 2 + 2) handle = i;
    }
    if (handle == -2 && r.contains(pos)) handle = -1;
    if (handle == -2) {
        setCropMode(false);   // a click away ends the crop, which stays; the click goes on
        return false;
    }
    m_cropDrag = CropDrag();
    m_cropDrag.active = true;
    m_cropDrag.handle = handle;
    m_cropDrag.position = m_cropPosition;
    m_cropDrag.from = pos;
    m_cropDrag.start = m_cropDrag.now = view;
    m_cropDrag.scrollAtStart = QPoint(horizontalScrollBar()->value(), verticalScrollBar()->value());
    m_cropDrag.floating = info.floating;
    if (info.floating) {
        QRectF onPage;
        floatingPictureRect(m_cropPosition, &onPage, &m_cropDrag.page);
    }
    return true;
}

void PageView::updateCropDrag(const QPoint &pos)
{
    CropDrag &d = m_cropDrag;
    if (!d.active) return;
    const QPointF delta = QPointF(pos) - d.from;
    if (!d.moved && std::abs(delta.x()) < kDragStart && std::abs(delta.y()) < kDragStart) return;
    d.moved = true;
    const jp::CropView next = d.handle >= 0 ? jp::cropByHandle(d.start, d.handle, QPointF(pos)) : jp::cropMoveImage(d.start, delta);
    if (jp::cropPlanOf(next).valid) d.now = next;   // (a cut that would leave none of the picture, or more room than the picture, is not followed)
    viewport()->update();
}

void PageView::endCropDrag(const QPoint &pos)
{
    if (!m_cropDrag.active) return;
    updateCropDrag(pos);
    const CropDrag d = m_cropDrag;
    m_cropDrag = CropDrag();
    viewport()->update();
    if (!d.moved || !m_doc || d.position != selectedPictureForCommands()) return;
    const jp::CropPlan plan = jp::cropPlanOf(d.now);
    if (!plan.valid) return;
    const WriteDoc::StepName stepName(*m_doc, tr("Crop"));
    const double s = scale();
    const bool movesLeft = d.handle == 0 || d.handle == 6 || d.handle == 7, movesTop = d.handle == 0 || d.handle == 1 || d.handle == 2;
    std::optional<QPointF> place;
    if (d.floating && (movesLeft || movesTop) && d.page >= 0 && d.page < m_rects.size()) {
        const QRectF pr = m_rects[d.page].translated(-d.scrollAtStart.x(), -d.scrollAtStart.y());
        place = QPointF((d.now.frame.left() - pr.left()) / s, (d.now.frame.top() - pr.top()) / s);
    }
    changeSelectedPicture([&](WriteDoc &doc, int position) {
        const WriteDoc::StepGroup step(doc);
        const bool done = setPictureCrop(doc, position, plan.shares.left, plan.shares.top, plan.shares.right, plan.shares.bottom);
        if (done && place) setPicturePlace(doc, position, place->x(), place->y());
        return done;
    });
}

void PageView::paintCropHandles(QPainter &p, const QRectF &frame)
{
    const int position = m_cropPosition;
    const PictureInfo info = pictureAt(*m_doc, commandStory(), position);
    jp::CropView view = m_cropDrag.active ? m_cropDrag.now : jp::cropViewOf(frame.size(), jp::CropShares{info.cropLeft, info.cropTop, info.cropRight, info.cropBottom});
    if (!m_cropDrag.active) {
        view.frame.translate(frame.topLeft());
        view.image.translate(frame.topLeft());
    }
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    // What the frame cuts off of the picture: the picture's own pixels, faded, whenever it was cut (as JeffDeck and JeffCrunch draw it); what shows is clear. A picture with no pixels to show is shaded.
    QPainterPath cut;
    cut.addRect(view.image);
    QPainterPath shows;
    shows.addRect(view.frame);
    const QPainterPath strips = cut.subtracted(shows);
    p.setPen(Qt::NoPen);
    if (!m_cropWhole.isNull()) {
        p.save();
        p.setClipPath(strips);
        p.fillRect(view.image, Qt::white);   // (what the page still draws there in a pull goes under the faded picture)
        p.setOpacity(0.45);
        p.drawImage(view.image, m_cropWhole);
        p.restore();
    } else {
        p.setBrush(QColor(0, 0, 0, 90));
        p.drawPath(strips);
    }
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(0x20, 0x20, 0x20), 1, Qt::DashLine));
    p.drawRect(view.image);
    p.setPen(QPen(Qt::black, 1.5));
    p.drawRect(view.frame);
    p.setBrush(Qt::black);
    p.setPen(QPen(Qt::white, 1));
    for (int i = 0; i < jp::kCropHandles; ++i) {
        const QPointF c = jp::cropHandlePoint(view.frame, i);
        p.drawRect(QRectF(c.x() - kHandleSize / 2, c.y() - kHandleSize / 2, kHandleSize, kHandleSize));
    }
    p.restore();
}

void PageView::paintPictureHandles(QPainter &p)
{
    if (m_hf.active) {
        // (A picture in line with the words of a header or footer: its outline and the eight handles of its size.)
        const int side = selectedSidePicture();
        QRectF r;
        if (side < 0 || !sidePictureRect(side, &r)) return;
        if (cropOn()) {
            paintCropHandles(p, r);
            return;
        }
        p.save();
        p.setRenderHint(QPainter::Antialiasing, false);
        const QColor accent = uiAccent();
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(accent, 1.5));
        // (A turned shape is outlined, and its handles are put, on its frame turned about the center.)
        const double turn = selectedTurn();
        auto outline = [&](const QRectF &box) {
            if (turn == 0) p.drawRect(box);
            else p.drawPolygon(QPolygonF({turnedAboutCenter(box.topLeft(), box, turn), turnedAboutCenter(box.topRight(), box, turn), turnedAboutCenter(box.bottomRight(), box, turn),
                                          turnedAboutCenter(box.bottomLeft(), box, turn)}));
        };
        if (turn != 0) p.setRenderHint(QPainter::Antialiasing, true);
        outline(r);
        if (m_pictureDrag.active && m_pictureDrag.moved) {
            p.setPen(QPen(accent, 1, Qt::DashLine));
            outline(m_pictureDrag.now);
            p.setPen(QPen(accent, 1.5));
        }
        if (pictureAt(*m_doc, m_hf.story, side).editable) {
            const QRectF b = m_pictureDrag.active ? m_pictureDrag.now : r;
            p.setBrush(Qt::white);
            p.setPen(QPen(accent, 1));
            for (const QPointF &c0 : {b.topLeft(), QPointF(b.center().x(), b.top()), b.topRight(), QPointF(b.right(), b.center().y()), b.bottomRight(), QPointF(b.center().x(), b.bottom()), b.bottomLeft(),
                                      QPointF(b.left(), b.center().y())}) {
                const QPointF c = turn == 0 ? c0 : turnedAboutCenter(c0, b, turn);
                p.drawRect(QRectF(c.x() - kHandleSize / 2, c.y() - kHandleSize / 2, kHandleSize, kHandleSize));
            }
            if (m_editPoints) {
                const QVector<QPointF> points = pointViewPositions();
                p.setRenderHint(QPainter::Antialiasing, true);
                p.setPen(QPen(accent, 1, Qt::DashLine));
                if (points.size() > 1) p.drawPolygon(QPolygonF(points));
                p.setPen(QPen(accent, 1));
                p.setBrush(QColor(0x20, 0x20, 0x20));
                for (const QPointF &pt : points) p.drawRect(QRectF(pt.x() - 3, pt.y() - 3, 6, 6));
                p.setBrush(Qt::white);
            }
            if (QPointF at; rotateHandlePoint(&at)) {
                p.setRenderHint(QPainter::Antialiasing, true);
                p.drawLine(turnedAboutCenter(QPointF(r.center().x(), r.top()), r, turn), at);
                p.drawEllipse(at, kHandleSize / 2.0, kHandleSize / 2.0);
            }
            p.setBrush(QColor(0xFF, 0xC0, 0x00));
            p.setPen(QPen(QColor(0x80, 0x60, 0x00), 1));
            for (const auto &h : adjustHandlePoints()) {
                const QPointF c = h.second;
                const double k = kHandleSize / 2.0 + 1;
                p.drawPolygon(QPolygonF({QPointF(c.x(), c.y() - k), QPointF(c.x() + k, c.y()), QPointF(c.x(), c.y() + k), QPointF(c.x() - k, c.y())}));
            }
        }
        p.restore();
        return;
    }
    const int position = selectedPicture();
    if (position < 0 || m_hf.active || m_note.active) return;
    QRectF r;
    if (!pictureRect(position, &r)) return;
    if (cropOn()) {
        paintCropHandles(p, r);
        return;
    }
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    const QColor accent = uiAccent();
    p.setBrush(Qt::NoBrush);
    const PictureInfo info = pictureAt(*m_doc, m_doc->story(), position);
    // (A turned object is outlined, and its handles are put, on its frame turned about the center.)
    const double turn = info.rotation;
    auto outline = [&](const QRectF &box) {
        if (turn == 0) p.drawRect(box);
        else p.drawPolygon(QPolygonF({turnedAboutCenter(box.topLeft(), box, turn), turnedAboutCenter(box.topRight(), box, turn), turnedAboutCenter(box.bottomRight(), box, turn),
                                      turnedAboutCenter(box.bottomLeft(), box, turn)}));
    };
    p.setPen(QPen(accent, 1.5));
    if (turn != 0) p.setRenderHint(QPainter::Antialiasing, true);
    outline(r);
    for (const int other : selectedObjects()) {
        QRectF o;
        if (other != position && pictureRect(other, &o)) p.drawRect(o);
    }
    if (m_pictureDrag.active && m_pictureDrag.moved) {
        p.setPen(QPen(accent, 1.5, Qt::DashLine));
        outline(m_pictureDrag.now);
        p.setPen(QPen(accent, 1.5));
    }
    if (info.editable) {
        const QRectF b = m_pictureDrag.active ? m_pictureDrag.now : r;
        p.setBrush(Qt::white);
        p.setPen(QPen(accent, 1));
        for (const QPointF &c0 : {b.topLeft(), QPointF(b.center().x(), b.top()), b.topRight(), QPointF(b.right(), b.center().y()), b.bottomRight(), QPointF(b.center().x(), b.bottom()), b.bottomLeft(),
                                  QPointF(b.left(), b.center().y())}) {
            const QPointF c = turn == 0 ? c0 : turnedAboutCenter(c0, b, turn);
            p.drawRect(QRectF(c.x() - kHandleSize / 2, c.y() - kHandleSize / 2, kHandleSize, kHandleSize));
        }
        if (m_editPoints || m_editWrap) {
            const QVector<QPointF> points = pointViewPositions();
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(QPen(accent, 1, Qt::DashLine));
            if (points.size() > 1) p.drawPolygon(QPolygonF(points));
            p.setPen(QPen(accent, 1));
            p.setBrush(QColor(0x20, 0x20, 0x20));
            for (const QPointF &pt : points) p.drawRect(QRectF(pt.x() - 3, pt.y() - 3, 6, 6));
            p.setBrush(Qt::white);
        }
        // The turning handle above the shape, and the yellow handles that change its form.
        if (QPointF turn; rotateHandlePoint(&turn)) {
            p.setRenderHint(QPainter::Antialiasing, true);
            const QPointF top = turnedAboutCenter(QPointF(r.center().x(), r.top()), r, info.rotation);
            p.drawLine(top, turn);
            p.drawEllipse(turn, kHandleSize / 2.0, kHandleSize / 2.0);
        }
        p.setBrush(QColor(0xFF, 0xC0, 0x00));
        p.setPen(QPen(QColor(0x80, 0x60, 0x00), 1));
        for (const auto &h : adjustHandlePoints()) {
            const QPointF c = h.second;
            const double k = kHandleSize / 2.0 + 1;
            p.drawPolygon(QPolygonF({QPointF(c.x(), c.y() - k), QPointF(c.x() + k, c.y()), QPointF(c.x(), c.y() + k), QPointF(c.x() - k, c.y())}));
        }
    }
    p.restore();
}

// ---- inserting

bool PageView::insertPictureBytes(const QByteArray &bytes, const QString &name, PictureWrap wrap)
{
    if (!m_doc) return false;
    m_doc->pictureNotice.clear();
    QTextCursor c = m_cursor;
    // (A picture put in with no wrap asked for takes the layout Set as Default Layout kept.)
    const PictureWrapDefault layout = pictureWrapDefault();
    const PictureResult result = insertPicture(*m_doc, c, bytes, name, wrap, QString(), wrap == PictureWrap::Inline && layout.wrap != PictureWrap::Inline ? &layout : nullptr);
    if (result == PictureResult::Ok) {
        m_cursor = c;
        if (m_hf.active) selectSidePicture(c.position() - 1);
        else selectPicture(c.position() - 1);
        Q_EMIT contentChanged();
        return true;
    }
    Q_EMIT notice(result == PictureResult::Unreadable ? QCoreApplication::translate("jp::write::Pictures", "That is not a picture JeffWrite can read.")
                  : result == PictureResult::External ? QCoreApplication::translate("jp::write::Pictures", "That SVG picture refers to files outside itself, so JeffWrite does not put it in a document.")
                  : result == PictureResult::TooLarge ? (m_doc->pictureNotice.isEmpty() ? QCoreApplication::translate("jp::write::Pictures", "That picture is too large to put in a document.") : m_doc->pictureNotice)
                                                      : m_doc->pictureNotice);
    return false;
}

bool PageView::insertBarcodeSettings(const QJsonObject &settings)
{
    if (!m_doc) return false;
    m_doc->pictureNotice.clear();
    QTextCursor c = m_cursor;
    const int at = c.hasSelection() ? c.selectionStart() : c.position();
    const PictureResult result = insertBarcode(*m_doc, c, settings);
    if (result == PictureResult::Ok) {
        m_cursor = c;
        selectPicture(at);
        Q_EMIT contentChanged();
        return true;
    }
    Q_EMIT notice(result == PictureResult::Unreadable ? QCoreApplication::translate("jp::write::Pictures", "That is not a barcode JeffWrite can draw.") : m_doc->pictureNotice);
    return false;
}

bool PageView::insertOnlinePictureBytes(const QByteArray &bytes, const QString &title, const QString &credit)
{
    if (!m_doc || editsBlockedAtSelection()) return false;
    m_doc->pictureNotice.clear();
    QTextCursor c = m_cursor;
    const int at = c.hasSelection() ? c.selectionStart() : c.position();
    const PictureResult result = insertOnlinePicture(*m_doc, c, bytes, title, credit);
    if (result == PictureResult::Ok) {
        m_cursor = c;
        if (m_hf.active) selectSidePicture(at);
        else selectPicture(at);
        Q_EMIT contentChanged();
        return true;
    }
    Q_EMIT notice(result == PictureResult::Unreadable ? QCoreApplication::translate("jp::write::Pictures", "That is not a picture JeffWrite can read.")
                  : result == PictureResult::TooLarge ? (m_doc->pictureNotice.isEmpty() ? QCoreApplication::translate("jp::write::Pictures", "That picture is too large to put in a document.") : m_doc->pictureNotice)
                                                      : m_doc->pictureNotice);
    return false;
}

bool PageView::insertPictureImage(const QImage &image, PictureWrap wrap)
{
    if (!m_doc || editsBlockedAtSelection()) return false;   // (a picture goes where the caret or the selection is: held text takes none)
    m_doc->pictureNotice.clear();
    QTextCursor c = m_cursor;
    const PictureWrapDefault layout = pictureWrapDefault();
    const PictureResult result = write::insertPictureImage(*m_doc, c, image, wrap, wrap == PictureWrap::Inline && layout.wrap != PictureWrap::Inline ? &layout : nullptr);
    if (result == PictureResult::Ok) {
        m_cursor = c;
        if (m_hf.active) selectSidePicture(c.position() - 1);
        else selectPicture(c.position() - 1);
        Q_EMIT contentChanged();
        return true;
    }
    Q_EMIT notice(result == PictureResult::Unreadable ? QCoreApplication::translate("jp::write::Pictures", "There is no picture on the clipboard that JeffWrite can read.")
                  : result == PictureResult::TooLarge ? (m_doc->pictureNotice.isEmpty() ? QCoreApplication::translate("jp::write::Pictures", "That picture is too large to put in a document.") : m_doc->pictureNotice)
                                                      : m_doc->pictureNotice);
    return false;
}

bool PageView::insertShapeObject(const QString &preset)
{
    if (!m_doc) return false;
    m_doc->pictureNotice.clear();
    QTextCursor c = m_cursor;
    if (m_hf.active && selectedSidePicture() >= 0) c.setPosition(c.selectionEnd());   // (one that is selected in a header or a footer is not put over)
    const PictureResult result = insertShape(*m_doc, c, preset);
    if (result == PictureResult::Ok) {
        m_cursor = c;
        if (m_hf.active) selectSidePicture(c.position() - 1);
        else selectPicture(c.position() - 1);
        Q_EMIT contentChanged();
        return true;
    }
    Q_EMIT notice(m_doc->pictureNotice.isEmpty() ? QCoreApplication::translate("jp::write::Pictures", "That shape can't be put here.") : m_doc->pictureNotice);
    return false;
}

bool PageView::insertIconObject(const QString &name)
{
    if (!m_doc) return false;
    m_doc->pictureNotice.clear();
    QTextCursor c = m_cursor;
    const PictureResult result = insertIcon(*m_doc, c, name);
    if (result == PictureResult::Ok) {
        m_cursor = c;
        selectPicture(c.position() - 1);
        Q_EMIT contentChanged();
        return true;
    }
    Q_EMIT notice(m_doc->pictureNotice.isEmpty() ? QCoreApplication::translate("jp::write::Pictures", "That icon can't be put here.") : m_doc->pictureNotice);
    return false;
}

bool PageView::insertDrawingCanvasObject()
{
    if (!m_doc) return false;
    m_doc->pictureNotice.clear();
    QTextCursor c = m_cursor;
    const PictureResult result = insertDrawingCanvas(*m_doc, c);
    if (result == PictureResult::Ok) {
        m_cursor = c;
        selectPicture(c.position() - 1);
        Q_EMIT contentChanged();
        return true;
    }
    Q_EMIT notice(m_doc->pictureNotice.isEmpty() ? QCoreApplication::translate("jp::write::Pictures", "A drawing canvas can't be put here.") : m_doc->pictureNotice);
    return false;
}

bool PageView::insertTextArtObject(const QString &styleId)
{
    if (!m_doc) return false;
    m_doc->pictureNotice.clear();
    QTextCursor c = m_cursor;
    TextArtSpec spec;
    spec.styleId = styleId;
    spec.text = QCoreApplication::translate("jp::write::Pictures", "Your Text Here");
    const PictureResult result = insertTextArt(*m_doc, c, spec);
    if (result == PictureResult::Ok) {
        m_cursor = c;
        selectPicture(c.position() - 1);
        Q_EMIT contentChanged();
        return true;
    }
    Q_EMIT notice(m_doc->pictureNotice.isEmpty() ? QCoreApplication::translate("jp::write::Pictures", "That Text Art can't be put here.") : m_doc->pictureNotice);
    return false;
}

bool PageView::insertTextBoxObject(const TextBoxDesign &design)
{
    if (!m_doc) return false;
    m_doc->pictureNotice.clear();
    QTextCursor c = m_cursor;
    if (m_hf.active && selectedSidePicture() >= 0) c.setPosition(c.selectionEnd());   // (one that is selected in a header or a footer is not put over)
    const PictureResult result = insertTextBox(*m_doc, c, design);
    if (result == PictureResult::Ok) {
        m_cursor = c;
        if (m_hf.active) selectSidePicture(c.position() - 1);
        else selectPicture(c.position() - 1);
        Q_EMIT contentChanged();
        return true;
    }
    Q_EMIT notice(m_doc->pictureNotice.isEmpty() ? QCoreApplication::translate("jp::write::Pictures", "A text box can't be put here.") : m_doc->pictureNotice);
    return false;
}

void PageView::beginTextBoxLink()
{
    const int from = selectedPicture();
    if (!m_doc || editsBlockedAtSelection() || from < 0 || !canLinkTextBoxFrom(*m_doc, from)) return;
    m_linkFrom = from;
    viewport()->setCursor(Qt::PointingHandCursor);
}

bool PageView::breakTextBoxLink()
{
    return changeSelectedPicture([](WriteDoc &doc, int position) { return unlinkTextBox(doc, position); });
}

bool PageView::insertChartObject(ChartForm form)
{
    if (!m_doc) return false;
    m_doc->pictureNotice.clear();
    m_doc->chartsLeftWorkbook = 0;
    QTextCursor c = m_cursor;
    const PictureResult result = insertChart(*m_doc, c, form);
    if (result == PictureResult::Ok) {
        m_cursor = c;
        selectPicture(c.position() - 1);
        Q_EMIT contentChanged();
        if (m_doc->chartsLeftWorkbook > 0) Q_EMIT notice(QCoreApplication::translate("jp::Editor", "%n chart(s) could not keep their workbook, so only the numbers the chart shows are kept.", nullptr, m_doc->chartsLeftWorkbook));
        return true;
    }
    Q_EMIT notice(m_doc->pictureNotice.isEmpty() ? QCoreApplication::translate("jp::write::Pictures", "A chart can't be put here.") : m_doc->pictureNotice);
    return false;
}

bool PageView::insertChartFromFile(const jp::ChartFile &file, int index, QString *problem)
{
    if (!m_doc) return false;
    m_doc->pictureNotice.clear();
    QTextCursor c = m_cursor;
    QStringList told;
    if (write::insertChartFromFile(*m_doc, c, file, index, &told, problem) != PictureResult::Ok) return false;
    m_cursor = c;
    selectPicture(c.position() - 1);
    Q_EMIT contentChanged();
    if (!told.isEmpty()) Q_EMIT notice(told.join(QLatin1Char(' ')));
    return true;
}

bool PageView::changeSelectedPicture(const std::function<bool(WriteDoc &, int)> &change)
{
    const int position = selectedPictureForCommands();
    if (position < 0 || !m_doc || editsBlockedAtSelection()) return false;
    m_doc->pictureNotice.clear();
    m_doc->chartsLeftWorkbook = 0;
    const bool changed = change(*m_doc, position);
    if (!changed && !m_doc->pictureNotice.isEmpty()) Q_EMIT notice(m_doc->pictureNotice);
    if (changed) {
        if (m_hf.active) selectSidePicture(position);
        else selectPicture(position);
        Q_EMIT contentChanged();
        if (m_doc->chartsLeftWorkbook > 0) Q_EMIT notice(QCoreApplication::translate("jp::Editor", "%n chart(s) could not keep their workbook, so only the numbers the chart shows are kept.", nullptr, m_doc->chartsLeftWorkbook));
    }
    viewport()->update();
    Q_EMIT caretChanged();
    return changed;
}

bool PageView::changeObjects(const std::function<bool(WriteDoc &)> &change)
{
    if (!m_doc || editsBlockedAtSelection()) return false;
    m_doc->pictureNotice.clear();
    const bool changed = change(*m_doc);
    if (!changed && !m_doc->pictureNotice.isEmpty()) Q_EMIT notice(m_doc->pictureNotice);
    if (changed) Q_EMIT contentChanged();
    viewport()->update();
    Q_EMIT caretChanged();
    return changed;
}

bool PageView::changePickedObjects(const std::function<bool(WriteDoc &, const QVector<int> &)> &change)
{
    const QVector<int> positions = selectedObjects();
    if (positions.size() < 2 || m_hf.active) return changeSelectedPicture([&](WriteDoc &d, int position) { return change(d, {position}); });
    const bool changed = changeObjects([&](WriteDoc &d) { return change(d, positions); });
    if (changed) {
        selectPicture(positions.first());
        m_moreObjects = positions.mid(1);
        m_moreObjectsRevision = m_doc->story()->revision();
    }
    return changed;
}

// ---- dropping picture files

namespace {
bool wantsDrop(const QMimeData *mime)
{
    if (!mime || !mime->hasUrls()) return false;
    for (const QUrl &u : mime->urls())
        if (u.isLocalFile() && !imageFileEnding(QFileInfo(u.toLocalFile()).suffix()).isEmpty()) return true;
    return false;
}
} // namespace

void PageView::dragEnterEvent(QDragEnterEvent *e)
{
    m_documentDrag = false;
    if (m_doc && ((!m_selectObjectsMode && wantsDrop(e->mimeData())) || wantsTextDrop(e->mimeData()))) {
        e->acceptProposedAction();
        return;
    }
    // (A document file is the window's to open.)
    m_documentDrag = !documentFilesIn(e->mimeData()).isEmpty();
    if (m_documentDrag) e->acceptProposedAction();
    else e->ignore();
}

QStringList PageView::documentFilesIn(const QMimeData *mime)
{
    static const QStringList kinds = {QStringLiteral("docx"), QStringLiteral("docm"), QStringLiteral("dotx"), QStringLiteral("dotm"), QStringLiteral("doc"), QStringLiteral("dot"), QStringLiteral("rtf")};
    QStringList out;
    if (!mime || !mime->hasUrls()) return out;
    for (const QUrl &u : mime->urls())
        if (u.isLocalFile() && kinds.contains(QFileInfo(u.toLocalFile()).suffix().toLower()) && out.size() < 20) out << u.toLocalFile();
    return out;
}

void PageView::dragMoveEvent(QDragMoveEvent *e)
{
    if (m_documentDrag) {
        e->acceptProposedAction();
        return;
    }
    if (!m_doc || !((!m_selectObjectsMode && wantsDrop(e->mimeData())) || wantsTextDrop(e->mimeData()))) {
        e->ignore();
        return;
    }
    if (rangesOpen() && !wantsDrop(e->mimeData())) {   // (text is dropped only where the protection leaves it editable)
        const int at = positionAt(hitAt(e->position().toPoint()));
        if (at < 0 || editsBlockedAt(m_doc->story(), at, at)) {
            e->ignore();
            return;
        }
    }
    e->acceptProposedAction();
    // Near the top or the bottom edge of the window the pages scroll, so that the text can be dropped farther along.
    if (wantsTextDrop(e->mimeData())) {
        const int y = e->position().toPoint().y(), edge = 28;
        if (y < edge) verticalScrollBar()->setValue(verticalScrollBar()->value() - verticalScrollBar()->singleStep());
        else if (y > viewport()->height() - edge) verticalScrollBar()->setValue(verticalScrollBar()->value() + verticalScrollBar()->singleStep());
    }
}

void PageView::dropEvent(QDropEvent *e)
{
    if (m_documentDrag) {
        m_documentDrag = false;
        e->acceptProposedAction();
        Q_EMIT documentsDropped(documentFilesIn(e->mimeData()));
        return;
    }
    if (dropText(e)) return;
    if (!m_doc || editsBlocked() || m_selectObjectsMode || !wantsDrop(e->mimeData())) {
        e->ignore();
        return;
    }
    const int at = positionAt(hitAt(e->position().toPoint()));
    if (at >= 0 && !m_hf.active && !m_note.active) {
        m_cursor.setPosition(at);
        caretMoved();
    }
    const WriteDoc::StepName stepName(*m_doc, tr("Picture"));
    bool any = false;
    int inserted = 0;
    for (const QUrl &u : e->mimeData()->urls()) {
        if (!u.isLocalFile() || imageFileEnding(QFileInfo(u.toLocalFile()).suffix()).isEmpty() || inserted >= 20) continue;
        QByteArray bytes;
        const PictureResult read = readPictureFile(u.toLocalFile(), &bytes);
        if (read != PictureResult::Ok) {
            Q_EMIT notice(read == PictureResult::TooLarge ? QCoreApplication::translate("jp::write::Pictures", "That picture is too large to put in a document.")
                                                          : QCoreApplication::translate("jp::write::Pictures", "%1 can't be opened as a picture.").arg(QFileInfo(u.toLocalFile()).fileName()));
            continue;
        }
        if (inserted == 0 && at >= 0 && putInPictureControl(at, bytes, QFileInfo(u.toLocalFile()).completeBaseName())) {   // (a picture control takes it)
            any = true;
            break;
        }
        any = insertPictureBytes(bytes, QFileInfo(u.toLocalFile()).completeBaseName()) || any;
        m_cursor.setPosition(m_cursor.selectionEnd());   // (the next one goes after this one)
        ++inserted;
    }
    if (any) e->acceptProposedAction();
    else e->ignore();
}

} // namespace jp::write

namespace jp::write {

bool PageView::beginShapeTextEdit(const QString &typed)
{
    const int position = selectedPictureForCommands();
    if (m_shapeEditor || !m_doc || editsBlockedAtSelection() || m_note.active || position < 0) return false;
    QTextDocument *in = commandStory();
    const PictureInfo info = pictureAt(*m_doc, in, position);
    if (!info.valid || !info.editable || (info.kind != DrawnKind::Shape && info.kind != DrawnKind::TextBox)) return false;
    bool tooBig = false;
    std::unique_ptr<QTextDocument> story = textBoxStory(*m_doc, position, &tooBig, false, in);
    if (!story) {
        if (tooBig) {
            Q_EMIT notice(tr("This text box holds too many paragraphs to be typed in here."));
            return false;
        }
        // (What the box holds is more than the editor takes: a table, or words linked on in other boxes.)
        if (textBoxText(*m_doc, position, in)) return false;
        Q_EMIT notice(tr("This text box holds more than words (a table, a picture, a field, or a list), so its words can't be edited here."));
        return false;
    }
    QRectF r;
    if (!commandPictureRect(position, &r)) return false;
    const TextBoxLook box = textBoxLook(*m_doc, position, in);
    ShapeTextLook look;
    look.anchor = box.anchor == QLatin1String("ctr") ? Qt::AlignVCenter : box.anchor == QLatin1String("b") ? Qt::AlignBottom : Qt::AlignTop;
    look.wrap = box.wrap;
    look.autofit = box.autofit;
    look.columns = box.columns;   // (the words are typed in the columns the page sets them in)
    look.columnGap = box.columnGap;
    look.zoom = m_zoom;
    look.shape = info.textRoomPreset;   // (the words sit in the outline's text rectangle, as the page sets them)
    look.adj = info.textRoomAdj;
    look.flipAcross = info.flipH;
    look.flipDown = info.flipV;
    look.angle = std::fmod(info.rotation, 360.0);   // (the shape's own turn: its words are typed turned as the page draws them)
    look.flipTurnsV = jp::Document::TextPolicy::sheet().shapeFlipVTurns && !info.wordsUpright;
    look.exactFrame = r;
    look.env = std::make_shared<const LayoutEnv>(m_doc->flow().env);   // (the lines are set as the page sets them)
    // (Words that run turned are typed turned: the editor lays them out and paints them as the page does, so they don't move when the edit ends.)
    const TextDirection direction = textBoxDirection(*m_doc, position, in);
    look.quarterTurns = direction == TextDirection::Rotate90 ? 1 : direction == TextDirection::Rotate270 ? 3 : 0;
    const double s = scale();
    look.insets = QMarginsF(box.insets.left() * s, box.insets.top() * s, box.insets.right() * s, box.insets.bottom() * s);
    m_shapeEditor = new ShapeTextEdit(viewport());
    m_shapeEditorAt = position;
    m_shapeEditorIn = in;
    SpellCheck *check = nullptr;
    if (m_spellOn) check = new SpellCheck(story.get(), m_shapeEditor);
    if (check && m_spell) check->setDefaultLanguage(m_spell->defaultLanguage());
    if (check) m_shapeEditor->setSpellCheck([check](QTextDocument *d) { return check->misspelledIn(0, d->characterCount()); });
    // (The lists are the document's own: its numbering gives the bullets, and writes them back.)
    WriteDoc *doc = m_doc;
    m_shapeEditor->setBulletMaker([doc](QTextCursor &c, bool on) {
        if (on) toggleList(*doc, c, false);
        else clearList(*doc, c);
    });
    // (The numbers of a list in the box can be picked by a click on one: the editor draws the markers and asks; the document's numbering holds their look.)
    ShapeTextEdit::NumberHooks numberHooks;
    numberHooks.markerLook = [doc](const QTextBlock &b, QTextCharFormat *look, QString *label) {
        const QTextBlockFormat bf = b.blockFormat();
        if (!bf.hasProperty(prop::NumId) || !b.textList()) return false;
        const office::wml::Level *l = doc->numbering().levelOf(bf.intProperty(prop::NumId), std::clamp(bf.intProperty(prop::NumLevel), 0, 8));
        if (!l || l->rPr == office::wml::RunProps()) return false;   // (a marker with no look of its own is the editor's)
        QTextCharFormat f = b.charFormat();
        if (const QTextBlock::iterator it = b.begin(); !it.atEnd()) f = it.fragment().charFormat();
        QTextCharFormat run = charFormatOf(l->rPr, doc->theme());
        run.clearProperty(QTextFormat::FontPointSize);
        if (l->rPr.size) run.setFontPointSize(*l->rPr.size / 2.0);
        f.merge(run);
        *look = f;
        const QTextListFormat lf = b.textList()->format();
        if (lf.hasProperty(tp::BulletChar)) *label = lf.stringProperty(tp::BulletChar);
        else if (lf.style() == QTextListFormat::ListDisc || lf.style() == QTextListFormat::ListCircle || lf.style() == QTextListFormat::ListSquare) *label = QString(QChar(0x2022));
        else *label = b.textList()->itemText(b);
        return true;
    };
    numberHooks.picked = [this, doc](const QTextBlock &b) {
        const write::WriteDoc::NumberSelection pick = doc->numberSelection();
        const QTextBlockFormat bf = b.blockFormat();
        return pick.numId > 0 && m_shapeEditor && pick.story == m_shapeEditor->document() && bf.hasProperty(prop::NumId) && bf.intProperty(prop::NumId) == pick.numId &&
               std::clamp(bf.intProperty(prop::NumLevel), 0, 8) == pick.level;
    };
    numberHooks.anyPicked = [this] { return boxNumbersPicked(); };
    numberHooks.release = [this] { releaseNumbers(); };
    numberHooks.pick = [this](const QTextBlock &b) { pickBoxNumbers(b); };
    m_shapeEditor->setNumberHooks(std::move(numberHooks));
    connect(m_shapeEditor, &ShapeTextEdit::formatChanged, this, &PageView::boxEditChanged);
    connect(m_shapeEditor, &ShapeTextEdit::finished, this, [this] { endShapeTextEdit(true); });
    connect(m_shapeEditor, &ShapeTextEdit::focusLeft, this, [this] {
        // (A click on the page puts the words in the shape; a click on a box or a button of the ribbon does not, since its command is for the words.)
        QTimer::singleShot(0, this, [this] {
            const QWidget *now = QApplication::focusWidget();
            if (m_shapeEditor && now && (now == this || now == viewport())) endShapeTextEdit(true);
        });
    });
    connect(m_shapeEditor, &ShapeTextEdit::formatChanged, this, &PageView::shapeTextLookChanged);
    m_shapeGrows = false;   // (the words grow the shape from the first change after the edit has begun, not the key that began it)
    m_shapeSession = 0;
    connect(m_shapeEditor, &ShapeTextEdit::formatChanged, this, &PageView::growShapeWithWords);
    // (the words are in the document before it is written to bytes: a save, a recovery copy, an export)
    m_doc->setFlushHook([this] { commitShapeText(false); });
    m_shapeEditor->begin(std::move(story), r.toRect(), look, typed);
    m_shapeWordsSize = m_shapeEditor->document()->size();
    m_shapeGrows = box.grows;
    Q_EMIT shapeTextLookChanged();
    return true;
}

bool PageView::endShapeTextEdit(bool keep)
{
    if (!m_shapeEditor) return true;
    ShapeTextEdit *editor = m_shapeEditor;
    const int position = m_shapeEditorAt;
    if (boxNumbersPicked()) releaseNumbers();   // (the numbers picked in the words go with the editor)
    if (keep && editor->changed() && m_doc && position >= 0 && m_shapeEditorIn && isDrawnObjectAt(m_shapeEditorIn, position)) {
        // (the words go in while the editor is open: if the box can't hold them, they are still there to be cut back)
        bool refused = false;
        m_doc->pictureNotice.clear();
        std::unique_ptr<QTextDocument> story = editor->snapshot();
        const WriteDoc::StepName stepName(*m_doc, tr("Typing"));
        quint64 none = 0;
        const WriteDoc::StepGroup session(*m_doc, m_shapeGrows ? m_shapeSession : none);
        if (setTextBoxStory(*m_doc, position, story.get(), &refused, nullptr, nullptr, true)) {
            if (m_hf.active) selectSidePicture(position);
            else selectPicture(position);
            Q_EMIT contentChanged();
        } else if (refused) {
            Q_EMIT notice(m_doc->pictureNotice.isEmpty() ? tr("This text box can't hold that many words (at most 50,000 letters in 2,000 paragraphs), so they are not put in it yet. Take some out, and press Esc again.") : m_doc->pictureNotice);
            return false;
        }
    }
    editor->setSpellCheck(nullptr);
    qDeleteAll(editor->findChildren<SpellCheck *>());
    editor->take();
    m_shapeEditor = nullptr;
    m_shapeEditorAt = -1;
    m_shapeEditorIn = nullptr;
    m_shapeGrows = false;
    m_shapeSession = 0;
    if (m_doc) m_doc->setFlushHook(nullptr);
    editor->disconnect(this);
    editor->deleteLater();
    setFocus(Qt::OtherFocusReason);
    viewport()->update();
    Q_EMIT shapeTextLookChanged();
    return true;
}

bool PageView::commitShapeText(bool close)
{
    if (!m_shapeEditor) return true;
    if (close) return endShapeTextEdit(true);
    if (!m_shapeEditor->changed() || !m_doc || m_shapeEditorAt < 0 || !m_shapeEditorIn || !isDrawnObjectAt(m_shapeEditorIn, m_shapeEditorAt)) return true;
    bool refused = false;
    m_doc->pictureNotice.clear();
    std::unique_ptr<QTextDocument> story = m_shapeEditor->snapshot();
    const WriteDoc::StepName stepName(*m_doc, tr("Typing"));
    quint64 none = 0;
    const WriteDoc::StepGroup session(*m_doc, m_shapeGrows ? m_shapeSession : none);
    if (setTextBoxStory(*m_doc, m_shapeEditorAt, story.get(), &refused, nullptr, nullptr, true)) {
        Q_EMIT contentChanged();
    } else if (refused) {
        // (A size made as the words are typed is told at the end of the edit, as it was: not at each new line)
        if (!m_growingShape) Q_EMIT notice(m_doc->pictureNotice.isEmpty() ? tr("This text box can't hold that many words (at most 50,000 letters in 2,000 paragraphs), so they are not put in it yet. Take some out, and press Esc again.") : m_doc->pictureNotice);
        return false;
    }
    return true;
}

void PageView::growShapeWithWords()
{
    if (!m_shapeEditor || !m_shapeGrows || m_growingShape || !m_shapeEditor->changed() || !m_doc) return;
    // (The shape's size follows the words' height, so only a change of it is worth the work: a letter that stays in its line, or a key that moves the caret, leaves the shape as it is.)
    const QSizeF size = m_shapeEditor->document()->size();
    if (size == m_shapeWordsSize) return;
    m_shapeWordsSize = size;
    m_growingShape = true;
    const int position = m_shapeEditorAt;
    if (commitShapeText(false)) {
        // (The shape's new size is in the document: the words are set in it, from where it is.)
        const PictureInfo info = pictureAt(*m_doc, m_doc->story(), position);
        QRectF r;
        if (info.valid && pictureRect(position, &r)) {
            const double s = scale();
            r.setSize(QSizeF(info.width * s, info.height * s));
            m_shapeEditor->setFrame(r.toRect(), r);
        }
    }
    m_growingShape = false;
}

bool PageView::showTextBoxWords(int position, int from, int to)
{
    if (!m_doc || !isDrawnObjectAt(m_doc->story(), position)) return false;
    if (m_shapeEditor && m_shapeEditorAt != position && !endShapeTextEdit(true)) return false;
    if (!m_shapeEditor) {
        QTextCursor c(m_doc->story());
        c.setPosition(position);
        c.setPosition(position + 1, QTextCursor::KeepAnchor);
        showCursor(c);
        if (!beginShapeTextEdit()) return false;
    }
    QTextDocument *words = m_shapeEditor->document();
    const int end = std::max(0, words->characterCount() - 1);
    QTextCursor sel(words);
    sel.setPosition(std::clamp(from, 0, end));
    sel.setPosition(std::clamp(to, 0, end), QTextCursor::KeepAnchor);
    m_shapeEditor->setTextCursor(sel);
    m_shapeEditor->ensureCursorVisible();
    return true;
}

void PageView::focusText()
{
    if (m_shapeEditor) m_shapeEditor->setFocus(Qt::OtherFocusReason);
    else setFocus(Qt::OtherFocusReason);
}

} // namespace jp::write
