#include "app/printerpapers.h"
#include "app/settings.h"
#include "core/papersnap.h"

#include <QAction>
#include <QComboBox>
#include <QCoreApplication>
#include <QMenu>
#include <QPageSize>
#include <QPointer>
#include <QPrinterInfo>
#include <algorithm>
#include <cmath>

namespace jp {

namespace {

class SystemSource : public PrinterPaperSource {
public:
    QList<PrinterPaper> papers(const QString &printer) const override
    {
        QList<PrinterPaper> out;
        if (printer.isEmpty()) return out;
        const QPrinterInfo info = QPrinterInfo::printerInfo(printer);
        if (info.isNull()) return out;
        const QList<QPageSize> sizes = info.supportedPageSizes();
        for (const QPageSize &s : sizes) {
            if (out.size() >= kMaxPrinterPapersRead) break;
            if (!s.isValid()) continue;
            out.push_back({s.name(), s.size(QPageSize::Point)});
        }
        return out;
    }
    QString defaultPrinter() const override
    {
        const QPrinterInfo info = QPrinterInfo::defaultPrinter();
        return info.isNull() ? QString() : info.printerName();
    }
};

PrinterPaperSource *g_source = nullptr;   // null: the system's
QString g_selected;

const PrinterPaperSource &source()
{
    static const SystemSource system;
    const PrinterPaperSource &own = system;
    return g_source ? static_cast<const PrinterPaperSource &>(*g_source) : own;
}

QString plainName(const QString &raw)
{
    QString out;
    out.reserve(std::min<qsizetype>(raw.size(), 256));
    bool space = false;
    // (only the front of a very long name is looked at: the rest is cut anyway)
    const QString head = raw.left(512);
    for (const QChar c : head) {
        const QChar::Category cat = c.category();
        // controls, line and paragraph breaks, and the invisible direction and joining marks are not part of a name
        if (cat == QChar::Other_Format || cat == QChar::Other_NotAssigned || cat == QChar::Other_PrivateUse) continue;   // (invisible: no part of a name, and no break in it)
        if (cat == QChar::Other_Control || cat == QChar::Separator_Line || cat == QChar::Separator_Paragraph || c.isSpace()) {
            space = !out.isEmpty();
            continue;
        }
        if (space) out += QLatin1Char(' ');
        space = false;
        out += c;
    }
    if (out.size() > kMaxPaperNameChars) {
        out.truncate(kMaxPaperNameChars - 1);
        if (!out.isEmpty() && out.back().isHighSurrogate()) out.chop(1);
        out = out.trimmed() + QChar(0x2026);
    }
    return out;
}

bool sizeIsSane(const QSizeF &s, double most)
{
    const double lo = std::min(s.width(), s.height()), hi = std::max(s.width(), s.height());
    return std::isfinite(lo) && std::isfinite(hi) && lo >= kLeastPaperSide && hi <= most;
}

double quarter(double v) { return std::round(v / kPaperQuantum) * kPaperQuantum; }

// The actions of one menu that were put by followPrinterPapers.
class Follower : public QObject {
public:
    Follower(QMenu *menu, QAction *before) : QObject(menu), m_menu(menu), m_before(before) {}
    void clear()
    {
        for (const QPointer<QAction> &a : std::as_const(m_mine))
            if (a) {
                m_menu->removeAction(a);
                delete a.data();
            }
        m_mine.clear();
    }
    int fill(const QList<QSizeF> &standard, const std::function<void(const PrinterPaper &)> &choose, const std::function<bool(const PrinterPaper &)> &isCurrent, double mostSide)
    {
        clear();
        const QList<PrinterPaper> extra = extraPrinterPapers(standard, mostSide);
        if (extra.isEmpty()) return 0;
        QAction *before = m_before.data();
        const QList<QAction *> all = m_menu->actions();
        const qsizetype at = before ? all.indexOf(before) : all.size();
        const QAction *previous = at > 0 ? all.at(at - 1) : nullptr;
        auto put = [&](QAction *a) {
            m_menu->insertAction(before, a);
            m_mine << a;
        };
        auto separator = [&] {
            auto *sep = new QAction(m_menu);
            sep->setSeparator(true);
            put(sep);
        };
        if (previous && !previous->isSeparator()) separator();
        for (const PrinterPaper &p : extra) {
            QString text = printerPaperLabel(p);
            text.replace(QLatin1Char('&'), QStringLiteral("&&"));
            auto *a = new QAction(text, m_menu);
            a->setObjectName(QStringLiteral("printerPaper"));
            a->setCheckable(true);
            a->setChecked(isCurrent && isCurrent(p));
            a->setData(p.points);
            QObject::connect(a, &QAction::triggered, m_menu, [choose, p] { if (choose) choose(p); });
            put(a);
        }
        if (before) separator();
        return int(extra.size());
    }
private:
    QMenu *m_menu;
    QPointer<QAction> m_before;
    QList<QPointer<QAction>> m_mine;
};

} // namespace

void setSelectedPrinter(const QString &name) { g_selected = name; }
QString selectedPrinter() { return g_selected.isEmpty() ? source().defaultPrinter() : g_selected; }

ScopedPrinterPaperSource::ScopedPrinterPaperSource(PrinterPaperSource *s) : m_before(g_source), m_selectedBefore(g_selected)
{
    g_source = s;
    g_selected.clear();
}

ScopedPrinterPaperSource::~ScopedPrinterPaperSource()
{
    g_source = m_before;
    g_selected = m_selectedBefore;
}

bool samePaper(const QSizeF &a, const QSizeF &b)
{
    const double alo = std::min(a.width(), a.height()), ahi = std::max(a.width(), a.height());
    const double blo = std::min(b.width(), b.height()), bhi = std::max(b.width(), b.height());
    return std::abs(alo - blo) <= kSamePaperPoints && std::abs(ahi - bhi) <= kSamePaperPoints;
}

QList<PrinterPaper> extraPrinterPapers(const QList<QSizeF> &standard, double mostSide)
{
    QList<PrinterPaper> out;
    const QString printer = selectedPrinter();
    if (printer.isEmpty()) return out;
    const QList<PrinterPaper> raw = source().papers(printer);
    int looked = 0;
    for (const PrinterPaper &r : raw) {
        if (++looked > kMaxPrinterPapersRead || out.size() >= kMaxPrinterPapers) break;
        if (!sizeIsSane(r.points, mostSide)) continue;
        const QSizeF upright(quarter(std::min(r.points.width(), r.points.height())), quarter(std::max(r.points.width(), r.points.height())));
        bool known = false;
        for (const QSizeF &s : standard)
            if (samePaper(s, upright)) {
                known = true;
                break;
            }
        if (!known)
            for (const PrinterPaper &o : std::as_const(out))
                if (samePaper(o.points, upright)) {
                    known = true;
                    break;
                }
        if (!known) out.push_back({plainName(r.name), upright});
    }
    return out;
}

QString printerPaperLabel(const PrinterPaper &paper)
{
    const Settings &st = Settings::get();
    const QString w = st.format(paper.points.width(), 2), h = st.format(paper.points.height(), 2);
    if (paper.name.isEmpty()) return QCoreApplication::translate("PrinterPaper", "%1 × %2").arg(w, h);
    return QCoreApplication::translate("PrinterPaper", "%1 (%2 × %3)").arg(paper.name, w, h);
}

void followPrinterPapers(QMenu *menu, QAction *before, const std::function<QList<QSizeF>()> &standard, const std::function<void(const PrinterPaper &)> &choose,
                         const std::function<bool(const PrinterPaper &)> &isCurrent, double mostSide)
{
    auto *f = new Follower(menu, before);
    QObject::connect(menu, &QMenu::aboutToShow, f, [f, standard, choose, isCurrent, mostSide] { f->fill(standard ? standard() : QList<QSizeF>(), choose, isCurrent, mostSide); });
}

int addPrinterPaperActions(QMenu *menu, QAction *before, const QList<QSizeF> &standard, const std::function<void(const PrinterPaper &)> &choose,
                           const std::function<bool(const PrinterPaper &)> &isCurrent, double mostSide)
{
    Follower f(menu, before);
    f.setParent(nullptr);
    const int n = f.fill(standard, choose, isCurrent, mostSide);
    // (the actions stay in the menu: the follower that put them is not kept)
    return n;
}

int addPrinterPaperItems(QComboBox *box, const QList<QSizeF> &standard, double mostSide)
{
    const QList<PrinterPaper> extra = extraPrinterPapers(standard, mostSide);
    if (extra.isEmpty()) return 0;
    box->insertSeparator(box->count());
    for (const PrinterPaper &p : extra) {
        box->addItem(printerPaperLabel(p));
        box->setItemData(box->count() - 1, p.points, kPrinterPaperRole);
    }
    return int(extra.size());
}

bool printerPaperOfItem(const QComboBox *box, int index, QSizeF *points)
{
    if (index < 0 || index >= box->count()) return false;
    const QVariant v = box->itemData(index, kPrinterPaperRole);
    if (!v.isValid() || !v.canConvert<QSizeF>()) return false;
    *points = v.toSizeF();
    return true;
}

} // namespace jp
