#pragma once
// The everyday worksheet commands, by id, for any session a SheetController hosts. A host asks for a QAction by id (`action`), or runs one (`run`); nothing here knows a window, a ribbon, or a
// page app. The text, icon name, shortcut, and checkable state of each are JeffCrunch's own (its window takes them from `spec`), and what each does is worked out here once: JeffCrunch's window
// calls `perform`, `formatPlan`, and `borders` for the same commands, and keeps what only a window does (the refusal for a workbook open for reading only, for several ranges, the counting of
// use, the status line, the busy cursor, the words said to the person). A command that needs a dialog, a pane, or the window itself is not offered (`action` gives nothing for it).
// The ids of the first group: lines and sizes (cells.insert.*, cells.delete.*, format.fit*, format.hide*, format.unhide*), fill (fill.*), clear (edit.clear*), the format of the cells (fmt.*), and
// the sheets (sheet.insert, sheet.insertEnd), Undo and Redo, and Select All.
#include "core/export.h"
#include "sheetedit/editsession.h"
#include "sheetedit/sheetcontroller.h"

#include <QHash>
#include <QKeySequence>
#include <QObject>
#include <QPointer>
#include <QStringList>

#include <functional>
#include <optional>

class QAction;

namespace jp::crunch {

class JO_COMMON_EXPORT SheetCommands : public QObject {
    Q_OBJECT
public:
    // What a window or ribbon needs to make the command's own action.
    struct Spec {
        QString id;
        QString text;
        QString icon;   // the name of the icon (the host makes the picture)
        QKeySequence key;
        bool checkable = false;
    };
    // What a command did: the session's answer, and the title for the sentence of a refusal (as JeffCrunch's window shows it).
    struct Result {
        EditSession::Outcome outcome;
        QString title;
        bool done = false;   // the session was asked (false: there was nothing to do)
        int made = -1;       // the sheet a command made (Insert Sheet), else -1
    };
    // The change of format a format command makes for the cell with the cursor and the selection, and the name of the step of Undo.
    struct FormatPlan {
        jp::office::sheet::FormatChange change;
        QString text;
    };

    explicit SheetCommands(SheetController *controller);

    // The ids offered, in the order of the table; whether an id is offered; the details of one (an empty `id` for one that is not).
    QStringList ids() const { return m_order; }
    bool has(const QString &id) const { return m_entries.contains(id); }
    Spec spec(const QString &id) const;
    // The action of a command (made when first asked for, owned here; null for an id that is not offered). Triggering it runs the command; its enabled and checked state follow the session and
    // the selection (`refresh`).
    QAction *action(const QString &id);
    // The command is done as a hosted session does it: an entry being typed is finished, the cells must be changeable, and a refusal is said through the controller's `refused` once. The
    // session's answer is returned (ok, with nothing said, when there was nothing to do).
    EditSession::Outcome run(const QString &id);
    // The command's work with none of the checks of a host (the caller has made them): what the session was asked and what it said.
    Result perform(const QString &id);
    // Whether a command of the table does its work on every range of a selection of several (Undo, Redo, Select All, Clear Contents, and the sheets); the others are refused for several.
    static bool worksOnSeveralRanges(const QString &id);
    // The enabled and checked state of every action made follows the session and the selection (called after each command, and when the selection changes).
    void refresh();

    // Where the sheet in view is told, when the host keeps it itself (the window); by default the controller's.
    void setSheetSource(const std::function<int()> &source) { m_sheetSource = source; }
    // What runs an edit that moves cells for a host with a busy cursor and a question about a step Undo cannot hold (the window's); by default the edit is run as it is.
    void setStructural(const SheetController::Structural &structural) { m_structural = structural; }
    // What asks a question that has a yes and a no (Merge Cells that would drop values); by default the answer is no.
    void setAsker(const std::function<bool(const QString &, const QString &)> &asker) { m_asker = asker; }
    // The line the border commands draw (the window's menu chooses it).
    void setLine(jp::office::sheet::BorderStyle style, const jp::office::sheet::ColorSpec &color)
    {
        m_lineStyle = style;
        m_lineColor = color;
    }
    int lastBorder() const { return m_lastBorder; }

    // ---- pieces the window uses for its own commands (the same work, so that the two do not differ)
    int sheet() const;
    jp::office::sheet::CellRange selectedRange() const;
    // The first and last column (row) of the selection.
    void selectedLines(bool column, quint32 *first, quint32 *last) const;
    // The look of the cell with the cursor, as far as the commands need it.
    struct Look {
        bool bold = false, italic = false, strike = false, wrap = false, merged = false;
        jp::office::sheet::Underline underline = jp::office::sheet::Underline::None;
        jp::office::sheet::HAlign horizontal = jp::office::sheet::HAlign::General;
        jp::office::sheet::VAlign vertical = jp::office::sheet::VAlign::Bottom;
        double fontSize = 11;
        int indent = 0;
        QString numberFormat = QStringLiteral("General");
    };
    Look lookOfActiveCell() const;
    // The change a format command (an id of `fmt.*` other than the merge and border ones) makes; none for another id, or when there is nothing to change (an indent at its limit).
    std::optional<FormatPlan> formatPlan(const QString &id) const;
    // The change given to the selected cells (one step of Undo called `text`).
    Result formatCells(const FormatPlan &plan);
    // A border command (0 to 15, in the order of the Borders menu) with the line given.
    Result borders(int kind, jp::office::sheet::BorderStyle style, const jp::office::sheet::ColorSpec &color);
    // Merge, merge and center, across, or unmerge (the session's MergeKind).
    Result merge(EditSession::MergeKind kind);

private:
    struct Entry {
        Spec spec;
        const char *source = nullptr;   // the text as written, translated when asked for
        std::function<Result()> run;
        std::function<bool()> checked;   // none: not a command that shows a state
        bool undo = false, redo = false;
    };
    void add(const char *id, const char *text, const char *icon, const QKeySequence &key, const std::function<Result()> &run, bool checkable = false, const std::function<bool()> &checked = nullptr);
    void build();
    void connectSignals();
    EditSession *session() const;
    Result lines(bool rows, bool insert);
    Result fit(bool column);
    Result hide(bool column, bool hidden);
    Result fill(EditSession::FillDirection direction);
    Result clear(int what);
    Result insertSheet(bool atEnd);
    Result undoRedo(bool redo);
    Result selectAll();
    Result structural(const std::function<EditSession::Outcome()> &edit) const;
    Result plan(const QString &id);

    SheetController *m_ctl;
    QHash<QString, Entry> m_entries;
    QHash<QString, QPointer<QAction>> m_actions;
    QStringList m_order;
    std::function<int()> m_sheetSource;
    SheetController::Structural m_structural;
    std::function<bool(const QString &, const QString &)> m_asker;
    jp::office::sheet::BorderStyle m_lineStyle = jp::office::sheet::BorderStyle::Thin;
    jp::office::sheet::ColorSpec m_lineColor;
    int m_lastBorder = 0;
    bool m_connected = false, m_refreshing = false;
};

} // namespace jp::crunch
