#pragma once
// A worksheet object of a page (JeffDeck's slide, JeffPub's page) edited in place: the picture item that shows it gets the grid over its frame (libs/shell/app/pagesheetedit.h), and what the visit
// did goes back as ONE step of the page's undo (the new bytes and the new picture together; a visit that did nothing makes no step and leaves the document as it was). The window gives the two calls
// that read and write the object of a picture (they keep an object their file's way), and shows `said`.
// Refused, in words and with nothing changed: a document that is read-only, a picture that is rotated, flipped, or cropped, one on a master or layout, in a group, or on the scratch area, a second
// visit while one is open. Not a worksheet of ours (a chart, a page of a document, another program's object), or a workbook over the page's limits: `Start::OtherWay`, for the window to open it in its
// own program as before.
#include "core/export.h"
#include "ole/embedobj.h"

#include <QObject>
#include <QPointer>
#include <QString>

#include <functional>
#include <optional>

namespace jp {

class Canvas;
class Editor;
class Document;
struct PageBase;
class PageSheetEdit;

class JO_COMMON_EXPORT PageSheetVisit : public QObject {
    Q_OBJECT
public:
    struct Hooks {
        std::function<std::optional<office::ole::EmbeddedObject>(const Document &, const PageBase &, const QString &)> read;
        std::function<bool(Document &, PageBase &, const QString &, const office::ole::EmbeddedObject &)> write;
    };
    enum class Start { Began, OtherWay, Refused };

    PageSheetVisit(Canvas *canvas, Editor *editor, Hooks hooks, QObject *parent = nullptr);
    ~PageSheetVisit() override;

    // Begins the visit on the picture `itemId` of the page in view. `Refused`: the words are in `why` (and nothing is shown). `OtherWay`: `tooLarge` says whether it is a worksheet over the page's limits.
    Start start(const QString &itemId, QString *why, bool *tooLarge = nullptr);
    bool isOpen() const;
    PageSheetEdit *edit() const { return m_edit; }
    // Ends the visit now, keeping what was done (the window does this before it saves, prints, exports, or closes). When the changes cannot be put on the page the person is told why and they are let go
    // (a visit the person ends is asked about instead: see PageSheetEdit::setFailureAsker).
    void end();

Q_SIGNALS:
    void said(const QString &words);

private:
    QString keep(const QString &itemId, const QByteArray &bytes, const QByteArray &png);

    QPointer<Canvas> m_canvas;
    QPointer<Editor> m_ed;
    Hooks m_hooks;
    PageSheetEdit *m_edit = nullptr;
    QString m_item;
};

} // namespace jp
