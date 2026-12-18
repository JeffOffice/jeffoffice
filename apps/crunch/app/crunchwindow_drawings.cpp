// The charts, pictures, and shapes over the cells in JeffCrunch's window: made for the sheet in view when it is shown, drawn again when a cell a chart reads changes, moved when rows or
// columns are inserted or deleted. The work is core/sheetobjects.h's; this joins it to the window (the sheet in view, the editing session's signals, the calculation).

#include "app/crunchwindow.h"

#include "app/objectpicker.h"
#include "core/sheetobjects.h"

#include <QFileInfo>
#include <QMetaObject>
#include <QUndoStack>
#include <QUuid>

namespace jp {

void CrunchWindow::setupObjects()
{
    m_objects = std::make_unique<crunch::SheetObjects>();
    // a pivot chart made here is named from its table's name, its sheet's, and the file's, as they are when a save is made
    m_objects->setPivotNamer([this](const jp::office::Chart &c) {
        if (!m_session || !m_loaded || c.pivotTable < 0 || c.pivotTable >= m_session->workbook()->pivots().tableCount()) return c.pivotName;
        const auto &pb = m_session->workbook()->pivots();
        const int sheet = pb.sheetOfTable(c.pivotTable);
        const auto &sheets = m_loaded->book->info().sheets;
        if (!pb.table(c.pivotTable).table || sheet < 0 || sheet >= sheets.size()) return c.pivotName;
        const QString file = !m_saveFileName.isEmpty() ? m_saveFileName : m_path.isEmpty() ? QStringLiteral("Book1.xlsx") : QFileInfo(m_path).fileName();
        return QStringLiteral("[%1]%2!%3").arg(file, sheets[sheet].name, pb.table(c.pivotTable).table->name);
    });
    // the buttons of a pivot chart carry the names of its table's fields
    m_objects->setPivotFielder([this](jp::office::Chart *c, int ownSheet) {
        if (!m_session || !m_loaded) return;
        const auto &pb = m_session->workbook()->pivots();
        const auto &sheets = m_loaded->book->info().sheets;
        // "[Book.xlsx]Sheet1!Table1": the sheet (maybe quoted) and the table; a name with no sheet in it is a table of the chart's own sheet
        QString text = c->pivotName;
        if (text.startsWith(QLatin1Char('['))) text = text.mid(text.indexOf(QLatin1Char(']')) + 1);
        const int bang = int(text.lastIndexOf(QLatin1Char('!')));
        const QString name = text.mid(bang + 1);
        QString sheetName = bang > 0 ? text.left(bang) : QString();
        if (sheetName.size() > 1 && sheetName.startsWith(QLatin1Char('\'')) && sheetName.endsWith(QLatin1Char('\''))) sheetName = sheetName.mid(1, sheetName.size() - 2).replace(QStringLiteral("''"), QStringLiteral("'"));
        for (int t = 0; t < pb.tableCount(); ++t) {
            const auto &entry = pb.table(t);
            if (!entry.table || entry.cache < 0) continue;
            const int tableSheet = pb.sheetOfTable(t);
            if (tableSheet < 0 || tableSheet >= sheets.size()) continue;
            // (a chart made here knows its table's place; one a file holds is found by the table's name and its sheet's)
            if (c->pivotTable >= 0) {
                if (t != c->pivotTable) continue;
            } else if (entry.table->name != name || (sheetName.isEmpty() ? tableSheet != ownSheet : sheets[tableSheet].name.compare(sheetName, Qt::CaseInsensitive) != 0)) {
                continue;
            }
            const auto &cache = pb.cache(entry.cache).cache;
            if (!cache) return;
            const jp::office::sheet::PivotTable &pt = *entry.table;
            auto fieldName = [&](int f) {
                if (f == -2) return pt.dataCaption;
                if (f < 0 || f >= pt.fields.size()) return QString();
                if (!pt.fields[f].name.isEmpty()) return pt.fields[f].name;
                return f < cache->fields.size() ? cache->fields[f].name : QString();
            };
            jp::office::Chart::PivotButtons &b = c->pivotButtons;
            b.filterNames.clear();
            b.categoryNames.clear();
            b.seriesNames.clear();
            b.dataNames.clear();
            for (const auto &p : pt.pageFields) b.filterNames << fieldName(p.fld);
            for (int f : pt.rowFields) b.categoryNames << fieldName(f);
            for (int f : pt.colFields) b.seriesNames << fieldName(f);
            for (const auto &d : pt.dataFields) b.dataNames << (d.name.isEmpty() ? fieldName(d.fld) : d.name);
            for (QStringList *l : {&b.filterNames, &b.categoryNames, &b.seriesNames, &b.dataNames}) l->removeAll(QString());
            return;
        }
        // (no such table: no names, so no buttons)
        c->pivotButtons.filterNames.clear();
        c->pivotButtons.categoryNames.clear();
        c->pivotButtons.seriesNames.clear();
        c->pivotButtons.dataNames.clear();
    });
    m_objects->layer()->attach(&m_view->sheet().layout());
    applySnapChoices(false, QString());
    m_picker = new ObjectPicker(m_objects->layer(), this);
    m_view->setOverlay(m_picker);
    // (the layer asks for its own repaints: the view has set its hook on the picker)
    m_objects->layer()->setRepaintHook([this](const QRect &) { m_view->viewport()->update(); });
    connect(m_picker, &ObjectPicker::pickedChanged, this, [this] {
        if (m_shapeEditor && pickedObject() != m_shapeEditorId) endShapeTextEdit(true);
        updateChartState();
        updateArrangeActions();
    });
    connect(m_picker, &ObjectPicker::deleteRequested, this, [this] {
        const std::vector<int> ids = pickedObjects();
        if (ids.size() < 2 || !m_session || m_edit.active || m_saving) return;
        // (a locked one on a protected sheet that keeps its objects is refused, and so is one the file keeps together with others: when all are, nothing is begun, so
        // Undo has no empty step; the refusal is told once)
        bool any = false;
        QString refused;
        for (const int id : ids) {
            if (m_objects && m_objects->stateOf(m_sheet, id).locked != 0 && !m_session->allows(m_sheet, crunch::EditSession::Allow::Objects, &refused)) continue;
            if (m_objects && !m_objects->canDelete(m_sheet, id, &refused)) continue;
            any = true;
            break;
        }
        if (!any) {
            notice(tr("Delete"), refused);
            return;
        }
        QUndoStack *stack = m_session->undoStack();
        stack->beginMacro(tr("Delete Objects"));
        for (const int id : ids) deleteObject(id);
        stack->endMacro();
    });
    connect(m_picker, &ObjectPicker::cropDragged, this, [this](int id, const jp::CropShares &shares, const QRectF &frame) { applyCropDrag(id, shares, frame); });
    m_objects->layer()->setDeleteHook([this](int id) { deleteObject(id); });
    m_objects->layer()->setTextEditHook([this](int id, const QString &typed) {
        m_shapeTextRefused = false;
        return beginShapeTextEdit(id, typed) || m_shapeTextRefused;
    });
    m_objects->setSaveNote([this](const QString &text) { notice(tr("Save"), text); });
    // the person moves or sizes an object, picks one, or asks for its menu
    connect(m_objects->layer(), &jp::grid::ObjectLayer::objectMoved, this, [this](int id, const jp::office::sheet::DrawingAnchor &anchor) { moveObject(id, anchor); });
    connect(m_objects->layer(), &jp::grid::ObjectLayer::boxDrawn, this, [this](const QRectF &box) { drawTextBox(box); });
    connect(m_objects->layer(), &jp::grid::ObjectLayer::contextMenuRequested, this, [this](int id, const QPoint &global) { objectContextMenu(id, global); });
    connect(m_objects->layer(), &jp::grid::ObjectLayer::objectActivated, this, [this](int id) {
        if (crunch::isEmbedId(id)) {   // (an object of another app opens in it)
            editObject(m_sheet, id);
            return;
        }
        QString line;
        if (m_objects->equationOf(m_sheet, id, &line, nullptr)) insertEquationDialog();   // (an equation opens its editor)
        else if (!beginShapeTextEdit(id)) propertiesDialog();   // (a shape or text box: its words are typed in place)
    });
    connect(m_objects->layer(), &jp::grid::ObjectLayer::selectionChanged, this, [this](int) {
        updateChartState();
        showObjectLink();
    });
    connect(m_view, &grid::GridView::viewChanged, this, [this] { m_chartButtonsTimer.start(); });
    connect(m_view, &grid::GridView::zoomChanged, this, [this] { m_chartButtonsTimer.start(); });
}

// The workbook is open (its first rows are read): the objects are its.
void CrunchWindow::openObjects()
{
    if (!m_objects || !m_loaded) return;
    m_objects->open(m_loaded->book);
    m_workbookId = QUuid::createUuid().toString(QUuid::WithoutBraces);   // (128 random bits: no other program, and no other opening of the same file, has it)
    m_objects->setEditsSource([this]() -> const std::vector<jp::office::sheet::StructEdit> & {
        static const std::vector<jp::office::sheet::StructEdit> none;
        return m_session ? m_session->structureEdits() : none;
    });
    m_objects->setCopySource([this](int sheet) { return m_session ? m_session->copiedFrom(sheet) : -1; });
    m_objects->setSheetOpsSource([this]() -> const std::vector<jp::office::sheet::SheetOp> & {
        static const std::vector<jp::office::sheet::SheetOp> none;
        return m_session ? m_session->sheetOperations() : none;
    });
}

// The sheet is in the grid: a chart sheet has no cells to see (no headings or gridlines), and its objects are made a moment later, between events, so that the first screen is not held
// up by a drawing.
void CrunchWindow::prepareObjects(int sheet)
{
    if (!m_objects || !m_loaded || !m_loaded->book) return;
    const bool chartSheet = m_objects->isChartSheet(sheet);
    if (chartSheet) {
        // (a chart sheet is a chart: no cells, no cursor, no typing, no formula bar)
        m_view->setShowHeadings(false);
        m_view->setShowGridlines(false);
    }
    m_chartSheetShown = chartSheet;
    updateChartState();   // (the object that was picked is let go of with the sheet)
    updateEditActions();
    m_view->setCellsEnabled(!chartSheet);
    m_formulaBar->setReadOnly(chartSheet);
    m_nameBox->setEnabled(!chartSheet);
    if (chartSheet) {
        m_formulaBar->clear();
        m_nameBox->clear();
    }
    if (m_objects->shownSheet() == sheet) {
        // the objects of the sheet are in the layer (the sheet was made again, by an edit that moved cells or by being read whole): they stay, with their pictures and the one picked, and are
        // placed again on the rows and columns it has now
        m_objects->layer()->layoutChanged();
        if (m_haveCalc) m_objects->geometryKnown(sheet);
        return;
    }
    const quint64 token = ++m_objectsToken;
    QMetaObject::invokeMethod(
        this,
        [this, sheet, token] {
            if (token != m_objectsToken || !m_objects || sheet != m_sheet) return;
            m_objects->show(sheet);
            updateChartState();
            if (m_objects->isChartSheet(sheet) && m_objects->layer()->count() == 0 && !m_calculating && !m_loading)
                setStatus(tr("This chart sheet's chart can't be shown here."));
        },
        Qt::QueuedConnection);
}

void CrunchWindow::connectObjects()
{
    if (!m_objects || !m_session) return;
    connectControls();
    connectSlicers();
    connect(m_session.get(), &crunch::EditSession::cellsMoved, this, [this] {
        if (m_objects) m_objects->cellsMoved();
    });
    connect(m_session.get(), &crunch::EditSession::sheetsChanged, this, [this] {
        if (m_objects) m_objects->sheetsChanged();
    });
    connect(m_session.get(), &crunch::EditSession::sizesChanged, this, [this](int sheet) {
        if (m_objects) m_objects->sizesChanged(sheet);
    });
    m_objects->setLinkTextSource([this](int sheet, quint32 row, quint32 col, QString *text) { return m_session && m_session->linkShownText(sheet, row, col, text); });
    m_objects->setCellTextSource([this](int sheet, quint32 row, quint32 col) { return m_session ? m_session->linkText(sheet, row, col) : QString(); });
    m_session->setObjectForgetHook([this](int sheet, int id) {
        if (m_objects) m_objects->releaseDead(sheet, id);
    });
    // (a delete takes the objects' places, the embedded objects' too, and the charts' data ranges: the kind is not proven to come back exactly into a saved file: see kCutKinds)
    m_session->setCutHook([this](const jp::office::sheet::StructEdit &) -> unsigned { return m_objects && (m_objects->hasObjects() || m_objects->embeds()->liveCount() > 0) ? unsigned(crunch::CutObjects) : 0u; });
    m_session->setObjectHook([this](const crunch::ObjectEdit &edit, bool forward) {
        if (m_objects) m_objects->applyState(edit.sheet, edit.id, forward ? edit.after : edit.before);
        updateChartState();
    });
}

// The formula bar for a picked shape or text box shows what it is linked to, and takes a link.
void CrunchWindow::showObjectLink()
{
    const int id = pickedObject();
    const bool shape = id >= 0 && m_session && m_objects && !m_chartSheetShown && m_objects->kindOf(m_sheet, id) == jp::office::sheet::ObjectKind::Shape && !pickedIsTextArt();
    if (shape && !m_edit.active) {
        m_linkBarId = id;
        m_linkTyping = false;
        const QString ref = m_objects->textLinkOf(m_sheet, id);
        m_formulaFull = ref.isEmpty() ? QString() : QLatin1Char('=') + ref;
        m_formulaBar->setText(m_formulaFull);
        m_formulaBar->setCursorPosition(0);
        return;
    }
    if (m_linkBarId >= 0) {
        m_linkBarId = -1;
        m_linkTyping = false;
        if (!m_edit.active) updateBars();
    }
}

bool CrunchWindow::linkBarKey(QKeyEvent *k)
{
    if (m_linkBarId < 0 || m_linkBarId != pickedObject()) return false;
    if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
        const QString entry = m_formulaBar->text();
        const bool typed = m_linkTyping;
        m_linkTyping = false;
        m_view->setFocus(Qt::OtherFocusReason);
        if (typed) linkPickedShape(entry);
        return true;
    }
    if (k->key() == Qt::Key_Escape) {
        m_linkTyping = false;
        showObjectLink();
        m_view->setFocus(Qt::OtherFocusReason);
        return true;
    }
    return false;
}

bool CrunchWindow::linkPickedShape(const QString &entry)
{
    const int id = pickedObject();
    if (id < 0 || !m_session || !m_objects || m_chartSheetShown || m_objects->kindOf(m_sheet, id) != jp::office::sheet::ObjectKind::Shape || pickedIsTextArt()) return false;
    const QString title = tr("Link to Cell");
    const QString typed = entry.trimmed();
    QString ref;
    if (!typed.isEmpty()) {
        if (!typed.startsWith(QLatin1Char('='))) {
            notice(title, tr("A link starts with =, as in =A1. Clear the box to take the link off."));
            showObjectLink();
            return false;
        }
        QString why;
        if (!m_objects->resolveTextLink(m_sheet, typed, &ref, &why)) {
            notice(title, why);
            showObjectLink();
            return false;
        }
    }
    if (ref == m_objects->textLinkOf(m_sheet, id)) {
        showObjectLink();
        return true;
    }
    const bool done = restyleObject(ref.isEmpty() ? tr("Remove Shape Link") : tr("Link Shape to Cell"), [&](QDomElement &el, grid::ObjectBox *) {
        if (el.localName() != QLatin1String("sp")) return false;
        if (ref.isEmpty()) el.removeAttribute(QStringLiteral("textlink"));
        else el.setAttribute(QStringLiteral("textlink"), ref);
        return true;
    });
    showObjectLink();
    return done;
}

// Delete with an object picked: it is taken away, as a step Undo gives back. True when it was; Cut gives its own name for a notice of refusal.
bool CrunchWindow::deleteObject(int id, const QString &noticeTitle)
{
    const QString title = noticeTitle.isEmpty() ? tr("Delete") : noticeTitle;   // (Cut says its own name when it is refused)
    if (!m_session || m_edit.active || m_saving) return false;
    if (crunch::isSlicerId(id)) {
        // (a slicer is taken away as one step; the saved file has neither its frame, nor its part, nor the cache nobody else reads. The filter it put on the table stays, as when the Slicers pane is closed)
        if (!m_objects || !m_objects->slicers()->owns(m_sheet, id) || m_objects->slicers()->isGone(m_sheet, id) || !editingAllowed()) return false;
        const crunch::ObjectState before = m_objects->stateOf(m_sheet, id);
        crunch::ObjectState after = before;
        after.deleted = true;
        const crunch::EditSession::Outcome o = m_session->deleteObject(m_sheet, id, tr("Delete Slicer"), before, after);
        if (!o.ok) notice(title, o.problem);
        else m_objects->layer()->select(-1);
        return o.ok;
    }
    if (crunch::isControlId(id)) {
        // (a form control is taken away as one step; the saved file has neither its shape nor its entry)
        if (!m_objects || !m_objects->controls()->owns(m_sheet, id) || m_objects->controls()->isGone(m_sheet, id)) return false;
        const crunch::ObjectState before = m_objects->stateOf(m_sheet, id);
        crunch::ObjectState after = before;
        after.deleted = true;
        const crunch::EditSession::Outcome o = m_session->deleteObject(m_sheet, id, tr("Delete Form Control"), before, after);
        if (!o.ok) notice(title, o.problem);
        else m_objects->layer()->select(-1);
        return o.ok;
    }
    if (crunch::isEmbedId(id)) {
        // (an embedded object is taken away as one step; the saved file has neither its element nor its parts)
        if (!m_objects || !m_objects->embeds()->owns(m_sheet, id) || m_objects->embeds()->isGone(m_sheet, id)) return false;
        const crunch::ObjectState before = m_objects->stateOf(m_sheet, id);
        crunch::ObjectState after = before;
        after.deleted = true;
        const crunch::EditSession::Outcome o = m_session->deleteObject(m_sheet, id, tr("Delete Object"), before, after);
        if (!o.ok) notice(title, o.problem);
        else m_objects->layer()->select(-1);
        return o.ok;
    }
    QString why;
    if (m_objects && !m_objects->canDelete(m_sheet, id, &why)) {
        notice(title, why);
        return false;
    }
    const crunch::ObjectState before = m_objects->stateOf(m_sheet, id);
    crunch::ObjectState after = before;
    after.deleted = true;
    // (what writes it back if Undo is used after a save has dropped it: kept with the step)
    after.revive = m_objects->captureRevive(m_sheet, id);
    crunch::ObjectState keep = before;
    keep.revive = after.revive;
    // (a chart sheet with no chart is of no use: it goes with its chart, as one step)
    const bool chartSheet = m_objects && m_objects->isChartSheet(m_sheet);
    if (chartSheet && (!m_session->canChangeSheetList(false, &why) || !m_session->allows(m_sheet, crunch::EditSession::Allow::Objects, &why))) {
        notice(title, why);
        return false;
    }
    QUndoStack *stack = m_session->undoStack();
    if (chartSheet) stack->beginMacro(tr("Delete Chart Sheet"));
    const int sheet = m_sheet;
    const crunch::EditSession::Outcome o = m_session->deleteObject(m_sheet, id, tr("Delete Object"), keep, after);
    if (!o.ok) notice(title, o.problem);
    if (chartSheet) {
        const crunch::EditSession::Outcome gone = o.ok ? m_session->deleteSheet(sheet) : o;
        stack->endMacro();
        if (!gone.ok) notice(title, gone.problem);
    }
    return o.ok;
}

// Inspect's Remove All, for the hidden objects the sheets list: every one that can be taken away goes in one step of Undo (one a protected sheet keeps, or that a chart sheet needs, stays and is
// still counted). Returns how many went.
int CrunchWindow::removeListedHiddenObjects()
{
    if (!m_objects || !m_session || m_edit.active || m_saving) return 0;
    std::vector<crunch::ObjectEdit> edits;
    for (const auto &[sheet, id] : m_objects->hiddenObjects()) {
        QString why;
        if (!m_objects->canDelete(sheet, id, &why) || m_objects->isChartSheet(sheet)) continue;
        if (m_objects->lockedOf(sheet, id) && !m_session->allows(sheet, crunch::EditSession::Allow::Objects, &why)) continue;
        crunch::ObjectEdit e;
        e.sheet = sheet;
        e.id = id;
        e.before = m_objects->stateOf(sheet, id);
        e.after = e.before;
        e.after.deleted = true;
        e.after.revive = m_objects->captureRevive(sheet, id);
        e.before.revive = e.after.revive;
        edits.push_back(std::move(e));
    }
    if (edits.empty()) return 0;
    if (m_shapeEditor) endShapeTextEdit(true);
    const int n = int(edits.size());
    const crunch::EditSession::Outcome o = m_session->changeObjects(std::move(edits), tr("Remove Hidden Objects"));
    if (!o.ok) {
        notice(tr("Inspect"), o.problem);
        return 0;
    }
    m_objects->layer()->select(-1);
    return n;
}

} // namespace jp
