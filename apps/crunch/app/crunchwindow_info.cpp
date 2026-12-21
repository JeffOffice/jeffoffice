// JeffCrunch's Info page: the workbook's properties, Mark as Final, the password, and Inspect Workbook. The page itself is libs/shell/app/infopage.cpp; this gives it the workbook's facts and
// does what its cards ask. The properties a person edits are kept until the workbook is saved, and written then (libs/office/sheet/xlsxsave.cpp).
#include "app/crunchwindow.h"

#include "core/appinfo.h"
#include "sheetedit/outline.h"
#include "core/sheetobjects.h"
#include "app/compatdialog.h"
#include "app/keptpartsrow.h"
#include "app/lossywarning.h"
#include "app/settings.h"

#include <QDateTime>
#include "app/otherformats.h"
#include <QRegularExpression>
#include <QStatusBar>
#include <QUndoCommand>
#include <QUndoStack>

namespace jp {

namespace {

// Remove All's part that works on the file's own bytes (the hidden objects the list does not hold): Undo puts them back in the next save, Redo leaves them out again. It sits inside the macro with the
// step that takes away the listed ones, and has already been done when it is made.
class DropHiddenInBytes : public QUndoCommand {
public:
    DropHiddenInBytes(CrunchWindow *window, std::vector<int> sheets) : QUndoCommand(QCoreApplication::translate("jp::CrunchWindow", "Remove Hidden Objects")), m_window(window), m_sheets(std::move(sheets)) {}
    void undo() override
    {
        if (m_window->objects()) m_window->objects()->restoreHidden(m_sheets);
    }
    void redo() override
    {
        if (m_first) m_first = false;
        else if (m_window->objects()) m_window->objects()->dropHiddenAgain(m_sheets);
    }

private:
    CrunchWindow *m_window;
    std::vector<int> m_sheets;
    bool m_first = true;
};

} // namespace

office::PackageProps CrunchWindow::properties() const
{
    if (m_editedProps) return *m_editedProps;
    if (m_loaded && m_loaded->book) return office::readPackageProps(m_loaded->book->package());
    return {};
}

void CrunchWindow::applyProperties(const office::PackageProps &edited)
{
    if (!m_session) return;
    office::PackageProps p = edited;
    p.modified = QDateTime::currentDateTimeUtc();
    if (m_personalInfoRemoved) {
        // (the names stay out until the workbook is closed)
        p.creator.clear();
        p.lastModifiedBy.clear();
        p.company.clear();
        p.manager.clear();
    } else if (!Settings::get().userName().isEmpty()) {
        p.lastModifiedBy = Settings::get().userName();
    }
    if (!p.created.isValid()) p.created = p.modified;
    m_editedProps = p;
    // (a change of the file's properties is a change to save, as a password is)
    m_protectionChanged = true; invalidateRecovery();
    setWindowModified(true);
    updateEditActions();
}

QWidget *CrunchWindow::buildInfoPage(QWidget *parent)
{
    InfoHost h;
    h.kind = InfoHost::Kind::Workbook;
    h.path = [this] { return m_path; };
    h.props = [this] { return properties(); };
    h.setProps = [this](const office::PackageProps &p) { applyProperties(p); };
    h.statistics = [this] { return statisticsRows(); };
    h.markFinalBlocked = [this] { return markFinalBlocked(); };
    h.markedFinal = [this] { return markedAsFinal(); };
    h.setMarkedFinal = [this](bool on) { setMarkedFinal(on); };
    h.alwaysReadOnly = [this] { return alwaysOpensReadOnly(); };
    h.setAlwaysReadOnly = [this](bool on) { setAlwaysOpenReadOnly(on); };
    h.alwaysReadOnlyBlocked = [this] { return alwaysReadOnlyBlocked(); };
    h.hasPassword = [this] { return hasUserPassword(); };
    h.encrypt = [this] { protectWithPassword(); };
    h.inspect = [this] { inspectWorkbook(); };
    h.protectSheet = [this] { protectSheet(); };
    h.protectStructure = [this] { protectWorkbook(); };
    h.checkCompatibility = [this] { checkCompatibility(); };
    h.versionHistory = [this] { versionHistory(); };
    h.extraCards.push_back({QStringLiteral("objectsCard"), QStringLiteral("boxes"), tr("Objects"), tr("The objects in the workbook: what each is, and opening, turning into a picture, or deleting it."), [this] {
        hideFileScreen();
        showObjects();
    }});
    return jp::buildInfoPage(parent, h);
}

QString CrunchWindow::markFinalBlocked() const
{
    if (properties().truncated) return tr("This file has more properties than %1 reads, so the mark can't be added.").arg(appInfo().name);
    // (a workbook read from a text file, or from an .xls or .ods, is saved as .xlsx: the first save asks for that name, and the workbook whose file is a text file can't keep the mark)
    if (!m_path.isEmpty() && (crunch::isCsvName(m_path) || crunch::isCopyName(m_path)))
        return tr("A text file, an .xls file, and an .ods file can't hold the mark. Save the workbook as an .xlsx file first.");
    return {};
}

QString CrunchWindow::alwaysReadOnlyBlocked() const
{
    if (properties().truncated) return tr("This file has more properties than %1 reads, so this choice can't be kept.").arg(appInfo().name);
    if (!m_path.isEmpty() && (crunch::isCsvName(m_path) || crunch::isCopyName(m_path)))
        return tr("A text file, an .xls file, and an .ods file can't hold this choice. Save the workbook as an .xlsx file first.");
    return {};
}

void CrunchWindow::setAlwaysOpenReadOnly(bool on)
{
    if (!m_session || m_saving) return;
    if (on && !alwaysReadOnlyBlocked().isEmpty()) {
        notice(tr("Always Open Read-Only"), alwaysReadOnlyBlocked());
        return;
    }
    office::PackageProps p = properties();
    p.custom = office::withAlwaysOpenReadOnly(p.custom, on);
    applyProperties(p);
    // (a window that is read-only for another reason, opened so or marked final, stays so)
    if (!on && m_readOnlyByChoice) setReadOnly(false);
    if (!on) m_readOnlyByChoice = false;
    setStatus(on ? tr("This workbook will open for reading only. Save it to keep this choice.") : tr("This workbook will open for editing again. Save it to keep this choice."));
    if (m_fileScreen) showFileScreen(QStringLiteral("info"));
}

// A .csv file is plain text: a workbook protected with a password is written to it in the clear. The save question and the list in Check Compatibility both say so, in these words.
QStringList CrunchWindow::csvPasswordNote() const
{
    if (!hasUserPassword()) return {};
    return {tr("The password: the .csv file is written without it, so anyone can read it.")};
}

// What a .csv file leaves out, for the sheet in view: the list the save question gives (the other sheets, the formulas, the pictures and charts, and the rest the workbook has).
QStringList CrunchWindow::csvFound() const
{
    QStringList lost;
    if (!m_loaded || !m_loaded->book) return lost;
    lost = crunch::leftOutOfCsv(*m_loaded->book, m_loaded->calc ? m_loaded->calc->formulaCount() : 0);
    lost << csvPasswordNote();
    if (m_loaded->calc && m_loaded->calc->notWhole().contains(m_loaded->book->info().sheets.value(m_sheet).name))
        lost << tr("The rest of the sheet: it was read only in part, so the file has only the part that was read.");
    return lost;
}

// The same with the choices kept in the file's properties.
QStringList CrunchWindow::csvLosses() const
{
    return csvFound() + compatFileChoices(tr("workbook"), markedAsFinal(), alwaysOpensReadOnly());
}

void CrunchWindow::updateFinalNote()
{
    if (!m_finalNote) {
        m_finalNote = new QLabel(this);
        m_finalNote->setObjectName(QStringLiteral("finalNote"));
        m_finalNote->setTextFormat(Qt::PlainText);
        statusBar()->addPermanentWidget(m_finalNote);
    }
    const bool show = isReadOnly() && markedAsFinal();
    m_finalNote->setText(tr("Marked as final: open for reading only"));
    m_finalNote->setVisible(show);
}

int CrunchWindow::removePersonalInformation()
{
    office::PackageProps p = properties();
    int n = 0;
    for (QString *s : {&p.creator, &p.lastModifiedBy, &p.company, &p.manager})
        if (!s->isEmpty()) {
            s->clear();
            ++n;
        }
    m_personalInfoRemoved = true;
    if (n > 0) applyProperties(p);
    return n;
}

void CrunchWindow::setMarkedFinal(bool on)
{
    if (!m_session || m_saving) return;
    if (on) {
        const QString why = markFinalBlocked();
        if (!why.isEmpty()) {
            notice(tr("Mark as Final"), why);
            return;
        }
    }
    office::PackageProps p = properties();
    const office::PackageProps before = p;
    p.custom = office::withMarkAsFinal(p.custom, on);
    if (!on) {
        applyProperties(p);
        setReadOnly(false);
        setStatus(tr("This workbook can be edited again. Save it to keep the mark off."));
        if (m_fileScreen) showFileScreen(QStringLiteral("info"));
        return;
    }
    // Marked, then saved (it is the saved file that is final), then held for reading only.
    if (isReadOnly()) setReadOnly(false);
    applyProperties(p);
    auto link = std::make_shared<QMetaObject::Connection>();
    *link = connect(this, &CrunchWindow::saved, this, [this, link, before](const QString &path, bool ok) {
        disconnect(*link);
        // (saved as a kind of file that can't hold the mark: it is not final)
        if (ok && (crunch::isCsvName(path) || crunch::isCopyName(path))) {
            notice(tr("Mark as Final"), markFinalBlocked().isEmpty() ? tr("The file that was saved can't hold the mark, so the workbook is not marked as final.") : markFinalBlocked());
            applyProperties(before);
            return;
        }
        if (ok) {
            setReadOnlyWhy(ReadOnlyWhy::Final);
            setReadOnly(true);
            setStatus(tr("Marked as final and saved. It opens for reading only."));
            if (m_fileScreen) showFileScreen(QStringLiteral("info"));
        } else {
            applyProperties(before);   // (not saved: it is not final)
        }
    });
    if (!save()) {
        disconnect(*link);
        applyProperties(before);
    }
}

QVector<InspectItem> CrunchWindow::inspectItems()
{
    QVector<InspectItem> items;
    if (!m_session || !m_loaded || !m_loaded->book) return items;
    auto book = m_loaded->book;
    crunch::EditSession *session = m_session.get();
    // Notes
    auto noteCount = [this, session, book] {
        int n = 0;
        for (int i = 0; i < book->info().sheets.size(); ++i) {
            if (book->info().sheets[i].deleted) continue;
            if (const auto notes = session->notesOf(i)) n += int(notes->size());
        }
        return n;
    };
    auto removeNotes = [this, session, book] {
        int n = 0;
        for (int i = 0; i < book->info().sheets.size(); ++i) {
            if (book->info().sheets[i].deleted || !session->canEditNotes(i)) continue;
            const auto notes = session->notesOf(i);
            if (!notes || notes->empty()) continue;
            std::vector<std::pair<quint32, quint32>> cells;
            for (const auto &note : *notes) cells.push_back({quint32(note.first >> 32), quint32(note.first & 0xFFFFFFFFu)});
            if (session->deleteNotes(i, cells, tr("Remove Notes")).ok) n += int(cells.size());
        }
        updateEditActions();
        return n;
    };
    items.push_back({tr("Notes"), tr("Notes that people left on cells, with their names."), noteCount, removeNotes, true, QString()});
    items.push_back({tr("Document properties and personal information"), tr("The author, the person who last saved it, the company, and the manager."),
                     [this] {
                         const office::PackageProps p = properties();
                         int n = 0;
                         for (const QString &s : {p.creator, p.lastModifiedBy, p.company, p.manager})
                             if (!s.isEmpty()) ++n;
                         return n;
                     },
                     [this] { return removePersonalInformation(); },
                     true, QString()});
    items.push_back({tr("Hidden sheets"), tr("Sheets that are set to be hidden: they do not show as tabs, but they are in the file. Show them to see what they hold."),
                     [session, book] {
                         int n = 0;
                         for (const auto &s : book->info().sheets)
                             if (!s.deleted && s.state != office::sheet::SheetState::Visible) ++n;
                         return n;
                     },
                     [this, session, book] {
                         int n = 0;
                         for (int i = 0; i < book->info().sheets.size(); ++i) {
                             const auto &s = book->info().sheets[i];
                             if (s.deleted || s.state == office::sheet::SheetState::Visible) continue;
                             if (session->setSheetHidden(i, false).ok) ++n;
                         }
                         fillTabs();
                         return n;
                     },
                     true, tr("Show All")});
    // Hidden rows and columns: the lines a person hid (those a filter hides are the filter's, and stay).
    auto hiddenLines = [session](int sheet, bool columns) {
        std::vector<crunch::OutlineChange> changes;
        const crunch::Outline outline = session->outlineOf(sheet, columns);
        for (const crunch::OutlineLine &l : outline.lines())
            if (l.hidden && (columns || !session->rowFilteredOut(sheet, l.index))) changes.push_back({l.index, -1, 0, l.collapsed ? 0 : -1});
        return changes;
    };
    items.push_back({tr("Hidden rows and columns"), tr("Rows and columns that are set to be hidden: they do not show on the sheet, but they are in the file. Show them to see what they hold."),
                     [session, book, hiddenLines] {
                         int n = 0;
                         for (int i = 0; i < book->info().sheets.size(); ++i)
                             if (!book->info().sheets[i].deleted)
                                 n += int(hiddenLines(i, false).size() + hiddenLines(i, true).size());
                         return n;
                     },
                     [this, session, book, hiddenLines] {
                         int n = 0;
                         for (int i = 0; i < book->info().sheets.size(); ++i) {
                             if (book->info().sheets[i].deleted) continue;
                             for (const bool columns : {false, true}) {
                                 const auto changes = hiddenLines(i, columns);
                                 if (!changes.empty() && session->changeOutline(i, columns, changes, tr("Show Hidden Rows and Columns")).ok) n += int(changes.size());
                             }
                         }
                         updateEditActions();
                         return n;
                     },
                     true, tr("Show All")});
    // Rows a filter hides: they are in the file and show on no sheet until the filter is cleared. Show All clears the conditions of the sheet's filter and of its tables' (the buttons stay), as one step
    // of Undo for each, so that the rows show; the rows a person hid are the item above's, and stay.
    const auto filteredRows = [session](int sheet) { return int(session->hiddenRowsIn(sheet, 0, jp::office::sheet::kMaxRows - 1, false).size()); };
    // (a sheet that Show All could not change, with the reason: the row says so while the rows are still hidden, so that a button that did nothing is not left unexplained)
    const auto refused = std::make_shared<QMap<int, QString>>();
    items.push_back({tr("Rows hidden by a filter"), tr("Rows that a filter hides: they do not show on the sheet, but they are in the file. Show them to see what they hold. The filter stays, with no conditions."),
                     [session, book, filteredRows] {
                         int n = 0;
                         for (int i = 0; i < book->info().sheets.size(); ++i)
                             if (!book->info().sheets[i].deleted) n += filteredRows(i);
                         return n;
                     },
                     [this, session, book, filteredRows, refused] {
                         int n = 0;
                         refused->clear();
                         QUndoStack *stack = session->undoStack();
                         bool open = false;
                         // (one step of Undo for all of them, however many sheets and tables have a filter on)
                         const QString step = tr("Show Rows Hidden by a Filter");
                         for (int i = 0; i < book->info().sheets.size(); ++i) {
                             if (book->info().sheets[i].deleted) continue;
                             const int before = filteredRows(i);
                             if (before == 0) continue;
                             QString why;
                             if (!session->canEdit(&why) || !session->canEditSheet(i, &why) || !session->allows(i, crunch::EditSession::Allow::Filter, &why)) {
                                 refused->insert(i, why);
                                 continue;
                             }
                             if (!open) {
                                 stack->beginMacro(step);
                                 open = true;
                             }
                             for (int t = 0; t < book->tables().size(); ++t)
                                 if (book->tables()[t].sheet == i && session->tableFilter(t).ref.valid) {
                                     const auto done = session->setFilter(i, session->filterCleared(i, t), step, t);
                                     if (!done.ok) refused->insert(i, done.problem);
                                 }
                             if (session->filterCleared(i).ref.valid) {
                                 const auto done = session->setFilter(i, session->filterCleared(i), step);
                                 if (!done.ok) refused->insert(i, done.problem);
                             }
                             n += before - filteredRows(i);
                         }
                         if (open) endEditStep(stack);
                         updateEditActions();
                         return n;
                     },
                     true, tr("Show All"),
                     [this, book, filteredRows, refused] {
                         constexpr int kNamed = 3;   // the most sheets told of (a workbook rarely has more than one that is protected)
                         QStringList lines;
                         int more = 0;
                         for (auto it = refused->cbegin(); it != refused->cend(); ++it) {
                             if (it.key() >= book->info().sheets.size() || book->info().sheets[it.key()].deleted || filteredRows(it.key()) == 0) continue;
                             if (lines.size() < kNamed) lines << tr("Show All can't change the sheet %1. %2").arg(book->info().sheets[it.key()].name, it.value());
                             else ++more;
                         }
                         if (more > 0) lines << tr("Other sheets could not be changed either.");
                         return lines.join(QLatin1Char('\n'));
                     }});
    // Hidden names: names that are set to be hidden (they are not in the Names list of other programs, and a formula may read one). They are shown, not taken out: a formula that reads one would break.
    items.push_back({tr("Hidden names"), tr("Names that are set to be hidden: they are not offered in lists of names, but they are in the file. Show them to see what they stand for."),
                     [session] {
                         int n = 0;
                         for (int i = 0; i < session->names().slots(); ++i)
                             if (session->nameListed(i) && session->names().at(i).hidden) ++n;
                         return n;
                     },
                     [this, session] {
                         int n = 0;
                         session->showHiddenNames(&n);
                         updateEditActions();
                         return n;
                     },
                     true, tr("Show All")});
    // Hidden objects: the charts, pictures, shapes, and text boxes the file hides (none is on the sheet, so none can be picked and deleted); Remove All leaves them out of the next save.
    items.push_back({tr("Hidden objects"), tr("Charts, pictures, shapes, and text boxes that are set to be hidden: they do not show or print, but they are in the file. Taking them out is one step that Undo can bring back, until the file is saved."),
                     [this] { return m_objects ? m_objects->hiddenCount() : 0; },
                     [this] {
                         // (one step of Undo for all of them: the ones kept in the file's own bytes come back too, until a save has written the file without them)
                         QUndoStack *stack = m_session ? m_session->undoStack() : nullptr;
                         std::vector<int> bytes;
                         int n = m_objects ? m_objects->dropHidden(&bytes) : 0;
                         if (stack && !bytes.empty()) {
                             stack->beginMacro(tr("Remove Hidden Objects"));
                             stack->push(new DropHiddenInBytes(this, bytes));
                         }
                         n += removeListedHiddenObjects();
                         if (stack && !bytes.empty()) endEditStep(stack);
                         if (n == 0) return 0;
                         m_protectionChanged = true; invalidateRecovery();
                         setWindowModified(true);
                         updateEditActions();
                         return n;
                     },
                     true, QString(),
                     [this] {
                         if (!m_objects) return QString();
                         const crunch::SheetObjects::HiddenUnread u = m_objects->hiddenUnread();
                         QStringList said;
                         if (u.longDrawings > 0) said << tr("%n drawing(s) are too big to check all the way through, so hidden objects past the part checked are not counted.", nullptr, u.longDrawings);
                         if (u.oldStyleShapes > 0) said << tr("%n shape(s) of an older kind can't be read by this check, so it can't say whether any are hidden.", nullptr, u.oldStyleShapes);
                         return said.join(QLatin1Char(' '));
                     }});
    // Headers and footers
    items.push_back({tr("Headers and footers"), tr("Text printed at the top and the bottom of every page, which can hold names and file paths."),
                     [session, book] {
                         int n = 0;
                         for (int i = 0; i < book->info().sheets.size(); ++i)
                             if (!book->info().sheets[i].deleted && !session->pages().sheet(i).headerFooter.isEmpty()) ++n;
                         return n;
                     },
                     [this, session, book] {
                         int n = 0;
                         for (int i = 0; i < book->info().sheets.size(); ++i) {
                             if (book->info().sheets[i].deleted || session->pages().sheet(i).headerFooter.isEmpty()) continue;
                             jp::office::sheet::PageSetup setup = session->pages().sheet(i);
                             setup.headerFooter = jp::office::sheet::HeaderFooter();
                             if (session->setPageSetup(i, setup, tr("Remove Headers and Footers")).ok) ++n;
                         }
                         updateEditActions();
                         return n;
                     },
                     true, QString()});
    const auto partsMatching = [book](const QString &pattern) {
        const QRegularExpression re(pattern, QRegularExpression::CaseInsensitiveOption);
        int n = 0;
        for (const QString &name : book->package().partNames())
            if (re.match(name).hasMatch()) ++n;
        return n;
    };
    const QString linkParts = QStringLiteral("^/xl/externalLinks/externalLink[0-9]*\\.xml$");
    items.push_back({tr("External links"), tr("Links to values in other workbooks. Removing them turns each cell that reads one into the value it shows. This can't be undone."),
                     [this, session, partsMatching, linkParts] { return session->externalLinksDropped() ? 0 : partsMatching(linkParts); },
                     [this, session, partsMatching, linkParts] {
                         const int parts = partsMatching(linkParts);
                         if (session->externalLinksDropped() || parts == 0) return 0;
                         const crunch::EditSession::Outcome o = session->breakExternalLinks();
                         if (!o.ok) {
                             notice(tr("Remove External Links"), o.problem);
                             return 0;
                         }
                         m_protectionChanged = true; invalidateRecovery();
                         setWindowModified(true);
                         updateEditActions();
                         return parts;
                     },
                     true, QString()});
    items.push_back({tr("Links to data files"), tr("Tables made by Get Data remember the file they were loaded from, with its path on this computer, and the name and steps of their query. Removing the links removes that path, name, and steps. It keeps the tables and their cells, and Refresh no longer reads the files."),
                     [session] { return session->dataLinkCount(); },
                     [this, session] {
                         int removed = 0;
                         const crunch::EditSession::Outcome o = session->removeDataLinks(&removed);
                         if (!o.ok) {
                             notice(tr("Remove Links to Data Files"), o.problem);
                             return 0;
                         }
                         updateEditActions();
                         return removed;
                     },
                     true, QString()});
    const QString customParts = QStringLiteral("^/customXml/item[0-9]*\\.xml$");
    items.push_back({tr("Custom XML data"), tr("Data that other programs added to the file, which you can't see on a sheet. It is left out when you save."),
                     [session, partsMatching, customParts] { return session->customXmlDropped() ? 0 : partsMatching(customParts); },
                     [this, session, partsMatching, customParts] {
                         const int parts = partsMatching(customParts);
                         if (session->customXmlDropped() || parts == 0) return 0;
                         session->dropCustomXml();
                         m_protectionChanged = true; invalidateRecovery();
                         setWindowModified(true);
                         updateEditActions();
                         return parts;
                     },
                     true, QString()});
    // The parts of the file the workbook keeps without using (the macro project of an older workbook too).
    for (const InspectItem &kept : keptPartsInspectRows([book] { return book->keptPartInfos(); })) items.push_back(kept);
    return items;
}

void CrunchWindow::inspectWorkbook()
{
    if (!m_session) return;
    InspectDialog dialog(tr("Inspect Workbook"), inspectItems(), this);
    dialog.exec();
}

} // namespace jp
