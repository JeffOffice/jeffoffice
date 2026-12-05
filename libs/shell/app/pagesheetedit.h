#pragma once
// Editing a worksheet that is an object on a page, in place: the grid is shown over the object's frame (the cells at the size the object's picture shows them, so nothing moves when the visit
// starts or ends), with the name box and formula bar above the frame (below it when there is no room above, over its top rows when there is none either) and the sheet tabs below it. The
// host (a page view of any app) gives the workbook's bytes and the frame's rectangle in the pixels of its viewport, and is told where the frame is again when the page scrolls or zooms
// (setLocator, relocate). The visit ends, keeping what was done, on Esc (when no entry is being typed), on a click on anything outside the grid, or when the keyboard goes to another part of the
// window; `finished` then carries the new workbook bytes and the picture that shows them, or says nothing changed. Undo and Redo inside the visit are the session's own; the page's undo is the host's
// one step per visit. Keeping what was done can fail (the new workbook or its picture cannot be made, or the host cannot take it in): the visit then stays open and says why, asking whether to keep
// editing or to end without keeping (`setFailureAsker`); a visit that must end (the window is closing, the page is leaving) says the same and goes. The session works in the calling thread within the small limits of the in-thread mode, never follows a link to another file, and takes no function that fetches.
#include "core/export.h"
#include "sheetedit/sheetpane.h"

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QString>

#include <functional>

class QWidget;

namespace jp {

class SheetVisitRibbon;

class JO_COMMON_EXPORT PageSheetEdit : public QObject {
    Q_OBJECT
public:
    // Where the object's frame is, in the pixels of the host's viewport, and how large the page shows a point (pixels to a point of the page).
    struct Frame {
        QRect rect;
        double zoom = 1;
    };
    // What a visit gives back. `changed` is false when nothing was done (or what was done was undone), or when the new bytes could not be made (`why` then says so); the old ones stand.
    struct Result {
        bool changed = false;
        QByteArray bytes;
        QByteArray png;
        QString why;
        bool failed = false;   // the changes could not be kept (`why` says why), and the visit ended without them
    };
    // The host's own keep: takes the result in (the new bytes and picture into the document) and returns "" when it did, or the words for why it could not. The visit ends only when it returns "".
    using Keeper = std::function<QString(const Result &)>;
    // What is asked when keeping failed: `why` is the sentence; false answers "keep editing" (the visit stays open), true "end without keeping". `mustEnd`: the visit ends whatever is answered (it is only said).
    using FailureAsker = std::function<bool(const QString &why, bool mustEnd)>;

    explicit PageSheetEdit(QObject *parent = nullptr);
    ~PageSheetEdit() override;

    // Starts the visit over `frame` in `host` (the viewport of the page view). False, with the words in `why`, when the workbook is refused (it is over the small limits, or is not a workbook) or
    // the frame cannot show a grid (empty, or entirely out of the view); nothing is shown then. `widthEmu` and `heightEmu` are the object's size, which the new picture is drawn for.
    bool begin(QWidget *host, const QByteArray &workbook, qint64 widthEmu, qint64 heightEmu, const Frame &frame, QString *why = nullptr);
    bool isOpen() const { return m_open; }
    // Whether the last begin() was refused for the workbook (over the small limits, or not a workbook) and not for the place or the moment.
    bool workbookRefused() const { return m_workbookRefused; }
    // Where the host says the frame is now (after the page scrolled, zoomed, or the window was resized). False: the object is gone or out of sight, and the visit ends.
    void setLocator(std::function<bool(Frame *)> locator) { m_locator = std::move(locator); }
    void relocate();
    // The same, once the event loop has turned (what a scroll bar's change and a resize call: the page is settled by then).
    void scheduleRelocate();
    void setFrame(const Frame &frame);
    // Ends the visit now, as the person does (Esc, a click outside, the keyboard going elsewhere): when keeping the changes fails, the visit stays open and the person is asked. `finished` is sent once, when it ends.
    void end();
    // Ends it as the host must (before a save, a page change, a print, a close): when keeping fails, the words are said and the visit ends without the changes.
    void endNow();
    void setKeeper(Keeper keeper) { m_keeper = std::move(keeper); }
    void setFailureAsker(FailureAsker asker) { m_asker = std::move(asker); }
    // Whether anything was done since the visit began.
    bool changed() const;

    // The parts, for the host's own checks and the tests: the grid's cell area, the line of the name box and formula bar, and the row of sheet tabs, in the host's pixels (empty when not shown).
    crunch::SheetPane *pane() const { return m_pane; }
    QRect gridRect() const;
    QRect barRect() const;
    QRect tabsRect() const;
    // Whether a widget is a part of the visit (the grid, its line, bar, or tabs).
    bool owns(const QWidget *w) const;

Q_SIGNALS:
    void finished(const jp::PageSheetEdit::Result &result);
    // Words for the person (a refusal of an entry, a calculation that did not work out every formula): the host shows them where it shows its own.
    void said(const QString &words);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    class Outline;
    void place();
    void applyLook();
    Result make();
    void tearDown();
    void finish(bool must);
    void ensureVisible();

    QPointer<QWidget> m_host;
    QPointer<crunch::SheetPane> m_pane;
    QPointer<QWidget> m_bar, m_tabRow;
    QPointer<Outline> m_outline;
    QPointer<SheetVisitRibbon> m_ribbon;   // (the window's ribbon while the worksheet's tabs are in it)
    Frame m_frame;
    qint64 m_widthEmu = 0, m_heightEmu = 0;
    double m_fit = 1;   // the zoom the picture is drawn at (1: natural size)
    bool m_open = false, m_ending = false, m_workbookRefused = false, m_relocatePending = false;
    std::function<bool(Frame *)> m_locator;
    Keeper m_keeper;
    FailureAsker m_asker;
};

} // namespace jp
