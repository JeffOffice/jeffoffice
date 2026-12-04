#include "app/pagesheetvisit.h"

#include "app/editor.h"
#include "app/objects.h"
#include "app/pagesheetedit.h"
#include "canvas/canvas.h"
#include "core/document.h"
#include "core/items.h"

#include <QCoreApplication>
#include <QRectF>

namespace jp {

PageSheetVisit::PageSheetVisit(Canvas *canvas, Editor *editor, Hooks hooks, QObject *parent)
    : QObject(parent)
    , m_canvas(canvas)
    , m_ed(editor)
    , m_hooks(std::move(hooks))
{
    m_edit = new PageSheetEdit(this);
    connect(m_edit, &PageSheetEdit::said, this, &PageSheetVisit::said);
    m_edit->setKeeper([this](const PageSheetEdit::Result &r) { return keep(m_item, r.bytes, r.png); });
    if (m_canvas) connect(m_canvas, &Canvas::zoomChanged, m_edit, [this] { m_edit->relocate(); });
    if (m_ed) m_ed->visitEnds = [this] { end(); };
}

PageSheetVisit::~PageSheetVisit()
{
    if (m_ed) m_ed->visitEnds = nullptr;
}

bool PageSheetVisit::isOpen() const
{
    return m_edit && m_edit->isOpen();
}

void PageSheetVisit::end()
{
    if (m_edit) m_edit->endNow();
}

PageSheetVisit::Start PageSheetVisit::start(const QString &itemId, QString *why, bool *tooLarge)
{
    if (tooLarge) *tooLarge = false;
    auto refuse = [&](const QString &words) {
        if (why) *why = words;
        return Start::Refused;
    };
    if (!m_canvas || !m_ed || !m_ed->doc()) return refuse(QCoreApplication::translate("jp::PageSheetVisit", "This worksheet can't be edited here."));
    if (isOpen()) return refuse(QCoreApplication::translate("jp::PageSheetVisit", "A worksheet is already being edited. Press Esc to finish with it first."));
    Document &doc = *m_ed->doc();
    const Document::Loc loc = doc.find(itemId);
    const PageBase *surface = m_ed->surface();
    if (!surface || !loc.item || loc.item->type() != ItemType::Picture) return Start::OtherWay;
    const auto object = m_hooks.read ? m_hooks.read(doc, *surface, itemId) : std::nullopt;
    if (!object || !object->isOurs || object->kind() != office::ole::Kind::Sheet || objects::packageHasChart(object->partBytes)) return Start::OtherWay;
    if (m_ed->readOnly()) return refuse(QCoreApplication::translate("jp::PageSheetVisit", "This document is read-only, so the worksheet can't be edited. Save a copy of the document to edit it."));
    const auto &pic = static_cast<const PictureItem &>(*loc.item);
    if (!loc.masterId.isEmpty()) return refuse(QCoreApplication::translate("jp::PageSheetVisit", "A worksheet on a master can't be edited here. Copy it out of the master, and edit the copy."));
    if (loc.parent) return refuse(QCoreApplication::translate("jp::PageSheetVisit", "A worksheet in a group can't be edited here. Ungroup it first."));
    if (loc.scratch) return refuse(QCoreApplication::translate("jp::PageSheetVisit", "A worksheet off the edge of the page can't be edited here. Drag it onto the page first."));
    if (loc.page < 0 || loc.page >= doc.pages.size() || doc.pages[loc.page].get() != surface)
        return refuse(QCoreApplication::translate("jp::PageSheetVisit", "This worksheet is not on the page in view, so it can't be edited here. Go to its page first."));
    if (loc.item->rotation != 0 || loc.item->flipH || loc.item->flipV)
        return refuse(QCoreApplication::translate("jp::PageSheetVisit", "A turned or flipped worksheet can't be edited here. Set it upright first."));
    if (pic.imgRect != QRectF(QPointF(0, 0), loc.item->rect.size()))
        return refuse(QCoreApplication::translate("jp::PageSheetVisit", "A cropped worksheet can't be edited here. Remove the crop first."));
    PageSheetEdit::Frame frame;
    auto locate = [this, itemId](PageSheetEdit::Frame *f) {
        if (!m_ed || !m_canvas || !m_ed->doc()) return false;
        const Document::Loc now = m_ed->doc()->find(itemId);
        if (!now.item || m_ed->surface() != (now.page >= 0 && now.page < m_ed->doc()->pages.size() ? m_ed->doc()->pages[now.page].get() : nullptr)) return false;
        const QPointF a = m_canvas->pageToView(now.item->rect.topLeft()), b = m_canvas->pageToView(now.item->rect.bottomRight());
        f->rect = QRectF(a, b).toRect();
        f->zoom = m_canvas->ppp();
        return true;
    };
    if (!locate(&frame)) return refuse(QCoreApplication::translate("jp::PageSheetVisit", "This worksheet can't be edited here."));
    m_edit->setLocator(locate);
    QString words;
    m_item = itemId;
    if (!m_edit->begin(m_canvas->viewport(), object->partBytes, object->widthEmu, object->heightEmu, frame, &words)) {
        if (m_edit->workbookRefused()) {
            if (tooLarge) *tooLarge = true;
            if (why) *why = words;
            return Start::OtherWay;
        }
        return refuse(words);
    }
    return Start::Began;
}

QString PageSheetVisit::keep(const QString &itemId, const QByteArray &bytes, const QByteArray &png)
{
    const QString gone = QCoreApplication::translate("jp::PageSheetVisit", "The worksheet is no longer on the page, so the changes to it could not be kept.");
    if (!m_ed || !m_ed->doc()) return gone;
    Document &doc = *m_ed->doc();
    const Document::Loc loc = doc.find(itemId);
    if (!loc.item || loc.page < 0 || loc.page >= doc.pages.size()) return gone;
    PageBase &page = *doc.pages[loc.page];
    auto now = m_hooks.read ? m_hooks.read(doc, page, itemId) : std::nullopt;
    if (!now) return gone;
    office::ole::SavedObject saved;
    saved.partBytes = bytes;
    saved.previewPng = png;
    office::ole::applySave(*now, saved);
    // (one step for the visit; the words being typed, if any, are put in first)
    m_ed->endTextEdit();
    m_ed->beginChange(QCoreApplication::translate("jp::PageSheetVisit", "Edit Worksheet"));
    const bool put = m_hooks.write && m_hooks.write(doc, page, itemId, *now);
    if (put) m_ed->endChange();
    else m_ed->cancelChange();
    return put ? QString() : QCoreApplication::translate("jp::PageSheetVisit", "The worksheet, with the changes, is too large for this file to hold along with everything else in it.");
}

} // namespace jp
