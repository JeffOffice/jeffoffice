// JeffWrite's objects of other apps: Insert > Object (a range or chart of a workbook, a page of a document), Paste Special as an object, double-clicking one to edit it in its own app, and the list of the
// document's objects in File > Info. The picture, the package, and the box that asks where an object comes from are libs/shell/app/objects.h; the work on the document is
// core/pictureops.h.

#include "app/writewindow.h"

#include "app/pageview.h"
#include "app/pagesheetedit.h"

#include <QApplication>
#include <QClipboard>
#include <QFileInfo>
#include <QMimeData>
#include <QStatusBar>

namespace jp {

namespace {

office::ole::Kind kindOfSource(objects::Source source) { return source == objects::Source::Page ? office::ole::Kind::Page : office::ole::Kind::Sheet; }

} // namespace

void WriteWindow::createObjectActions()
{
    mk("insert.object.range", tr("From JeffCrunch Range…"), "table", QKeySequence(), [this] { insertObjectFromAsk(objects::Source::Range); });
    mk("insert.object.chart", tr("From JeffCrunch Chart…"), "chart-column", QKeySequence(), [this] { insertObjectFromAsk(objects::Source::Chart); });
    mk("insert.object.page", tr("From JeffWrite Page…"), "file-text", QKeySequence(), [this] { insertObjectFromAsk(objects::Source::Page); });
    mk("edit.pasteObject", tr("As Object"), "box", QKeySequence(), [this] {
        if (!m_doc || refuseIfReadOnly()) return;
        if (!insertObjectFromCopy()) statusBar()->showMessage(tr("What was copied can't be put in as an object."), 6000);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    connect(m_view, &write::PageView::editObjectWanted, this, [this](int position) { activateObjectAt(position); });
    mk("file.objects", tr("Objects…"), "boxes", QKeySequence(), [this] { showObjects(); });
    connect(QApplication::clipboard(), &QClipboard::dataChanged, this, [this] {
        if (m_view) refreshObjectUi();
    });
}

void WriteWindow::refreshObjectUi()
{
    const bool can = m_doc && !m_view->inHeaderFooter() && !m_view->inNote();
    act("insert.object.range")->setEnabled(can);
    act("insert.object.chart")->setEnabled(can);
    act("insert.object.page")->setEnabled(can);
    act("edit.pasteObject")->setEnabled(can && objects::hasObject(QApplication::clipboard()->mimeData()));
}

EmbeddedEdit *WriteWindow::objectEditor()
{
    if (!m_objectEdit) {
        m_objectEdit = new EmbeddedEdit(this);
        objects::usePictures(m_objectEdit);
        m_objectEdit->setOpener(objects::openInOwnApp);
        connect(m_objectEdit, &EmbeddedEdit::objectSaved, this, &WriteWindow::objectSaved);
    }
    return m_objectEdit;
}

bool WriteWindow::insertObjectFrom(objects::Source source, const QString &path, const QString &detail)
{
    if (!m_doc || refuseIfReadOnly()) return false;
    QString why;
    std::optional<office::ole::EmbeddedObject> object;
    if (source == objects::Source::Range) object = objects::rangeObjectFromFile(path, detail, &why);
    else if (source == objects::Source::Chart) object = objects::chartObjectFromFile(path, &why);
    else object = objects::pageObjectFromFile(path, detail.toInt(), &why);
    if (!object) {
        statusBar()->showMessage(why, 8000);
        return false;
    }
    const bool put = m_view->insertObjectAtCaret(*object);
    m_view->setFocus(Qt::OtherFocusReason);
    return put;
}

bool WriteWindow::insertObjectFromCopy()
{
    const auto object = objects::objectOf(QApplication::clipboard()->mimeData());
    if (!object) return false;
    const bool put = m_view->insertObjectAtCaret(*object);
    m_view->setFocus(Qt::OtherFocusReason);
    return put;
}

void WriteWindow::insertObjectFromAsk(objects::Source source)
{
    if (!m_doc || refuseIfReadOnly()) return;
    const auto copied = objects::objectOf(QApplication::clipboard()->mimeData());
    const bool copiedFits = copied && copied->kind() == kindOfSource(source) && (source == objects::Source::Chart) == objects::packageHasChart(copied->partBytes);
    objects::SourceChoice choice;
    if (m_objectAsker) {
        if (!m_objectAsker(source, copiedFits, &choice)) return;
    } else if (!objects::askSource(this, source, copiedFits, &choice)) {
        return;
    }
    if (choice.copied && copiedFits) {
        insertObjectFromCopy();
        return;
    }
    insertObjectFrom(source, choice.path, choice.detail);
}

bool WriteWindow::activateObjectAt(int position)
{
    if (!m_doc) return false;
    if (m_sheetEdit && m_sheetEdit->isOpen()) {
        statusBar()->showMessage(tr("A worksheet is already being edited."), 8000);
        return false;
    }
    const auto object = write::objectAt(*m_doc, position);
    if (!object || !object->isOurs || object->kind() != office::ole::Kind::Sheet || objects::packageHasChart(object->partBytes)) return editObjectAt(position);
    auto refuse = [&](const QString &words) {
        statusBar()->showMessage(words, 8000);
        return false;
    };
    if (m_view->editsBlocked()) return refuse(tr("This document is read-only, so the worksheet can't be edited."));
    const write::PictureInfo shape = write::pictureAt(*m_doc, m_doc->story(), position);
    if (shape.rotation != 0 || shape.flipH || shape.flipV) return refuse(tr("A turned or flipped worksheet can't be edited here. Set it upright first."));
    if (shape.cropLeft != 0 || shape.cropTop != 0 || shape.cropRight != 0 || shape.cropBottom != 0) return refuse(tr("A cropped worksheet can't be edited here. Remove the crop first."));
    QRectF rect;
    if (!m_view->objectRect(position, &rect)) return refuse(tr("This worksheet can't be edited here."));
    if (!m_sheetEdit) {
        m_sheetEdit = new PageSheetEdit(this);
        connect(m_sheetEdit, &PageSheetEdit::said, this, [this](const QString &words) { statusBar()->showMessage(words, 8000); });
        connect(m_sheetEdit, &PageSheetEdit::finished, this, [this](const PageSheetEdit::Result &r) {
            const int at = m_sheetEditAt;
            m_sheetEditAt = -1;
            if (!r.changed) {
                if (!r.why.isEmpty()) statusBar()->showMessage(r.why, 8000);
                return;
            }
            auto current = m_doc ? write::objectAt(*m_doc, at) : std::nullopt;
            if (!current || current->origin != m_sheetEditOrigin) {
                statusBar()->showMessage(tr("The changes to the worksheet could not be put in the document."), 8000);
                return;
            }
            office::ole::SavedObject saved;
            saved.partBytes = r.bytes;
            saved.previewPng = r.png;
            office::ole::applySave(*current, saved);
            // (one step of the document's undo: the bytes and the picture together)
            if (!m_view->replaceObject(at, *current)) statusBar()->showMessage(tr("The changes to the worksheet could not be put in the document."), 8000);
        });
        connect(m_view, &write::PageView::zoomChanged, m_sheetEdit, [this] { m_sheetEdit->relocate(); });
    }
    m_sheetEditAt = position;
    m_sheetEditOrigin = object->origin;
    m_sheetEdit->setLocator([this](PageSheetEdit::Frame *f) {
        QRectF r;
        if (m_sheetEditAt < 0 || !m_doc || !m_view->objectRect(m_sheetEditAt, &r)) return false;
        f->rect = r.toRect();
        f->zoom = m_view->pixelsPerPoint();
        return true;
    });
    PageSheetEdit::Frame frame;
    frame.rect = rect.toRect();
    frame.zoom = m_view->pixelsPerPoint();
    QString why;
    if (!m_sheetEdit->begin(m_view->viewport(), object->partBytes, object->widthEmu, object->heightEmu, frame, &why)) {
        m_sheetEditAt = -1;
        // (a workbook over the limits of a page opens in its own program, as before; a refusal about the place is said)
        if (m_sheetEdit->workbookRefused()) return editObjectAt(position);
        return refuse(why);
    }
    return true;
}

void WriteWindow::endSheetEdit()
{
    if (m_sheetEdit) m_sheetEdit->end();
}

bool WriteWindow::editObjectAt(int position)
{
    if (!m_doc) return false;
    auto object = write::objectAt(*m_doc, position);
    if (!object) return false;
    if (!object->isOurs) {
        statusBar()->showMessage(tr("This object was made in another program, so it can't be edited here."), 8000);
        return false;
    }
    // A copy of an object has the package of the one it was copied from, so an edit would go to whichever the text has first: this one is given a package of its own first.
    if (write::objectsOfPackage(*m_doc, object->origin).size() > 1) {
        if (!m_view->replaceObject(position, *object)) return false;
        object = write::objectAt(*m_doc, position);
        if (!object) return false;
    }
    const int id = objectEditor()->start(this, object->origin, *object);
    if (id == 0) {
        statusBar()->showMessage(object->kind() == office::ole::Kind::Page ? tr("JeffWrite can't be opened here, so this object can't be edited.") : tr("JeffCrunch can't be opened here, so this object can't be edited."), 8000);
        return false;
    }
    m_objectEdits.insert(id, object->origin);
    statusBar()->showMessage(tr("Editing the object. Save it in its own window to update it here."), 8000);
    return true;
}

void WriteWindow::objectSaved(int editId, const QByteArray &part, const QByteArray &png, bool stale)
{
    if (!m_doc || !m_objectEdits.contains(editId)) return;
    const QString origin = m_objectEdits.value(editId);
    int position = -1;
    std::optional<office::ole::EmbeddedObject> now;
    for (const int at : write::objectsOfPackage(*m_doc, origin)) {
        if (const auto o = write::objectAt(*m_doc, at); o && o->origin == origin) {
            position = at;
            now = o;
            break;
        }
    }
    if (position < 0) return;
    office::ole::SavedObject saved;
    saved.partBytes = part;
    saved.previewPng = png;
    saved.pictureStale = stale;
    office::ole::applySave(*now, saved);
    if (!m_view->replaceObject(position, *now)) {
        statusBar()->showMessage(tr("The changes to the object could not be put in the document."), 8000);
        return;
    }
    if (const auto after = write::objectAt(*m_doc, position)) m_objectEdits[editId] = after->origin;
    statusBar()->showMessage(tr("The object was updated."), 4000);
}

void WriteWindow::showObjects()
{
    if (!m_doc) return;
    objects::ListHost host;
    host.rows = [this] {
        QVector<objects::ObjectRow> rows;
        for (const int at : m_view->objectPositions()) {
            const auto o = write::objectAt(*m_doc, at);
            if (!o) continue;
            rows.push_back({at, tr("Object %1").arg(rows.size() + 1), objects::kindWords(*o), objects::sizeWords(o->widthEmu, o->heightEmu), !o->previewPng.isEmpty()});
        }
        return rows;
    };
    host.open = [this](int at) { editObjectAt(at); };
    host.convertToPicture = [this](int at) { return !refuseIfReadOnly() && m_view->convertObjectToPicture(at); };
    host.remove = [this](int at) { return !refuseIfReadOnly() && m_view->deleteObject(at); };
    objects::ObjectListDialog dialog(host, this);
    dialog.exec();
}

} // namespace jp
