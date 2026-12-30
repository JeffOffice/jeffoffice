#include "app/printerpapers.h"
#include "app/settings.h"
#include "core/papersnap.h"
#include "core/workthread.h"

#include <QAction>
#include <QComboBox>
#include <QHash>
#include <QLibrary>
#include <QSignalBlocker>
#include <QCoreApplication>
#include <QMenu>
#include <QPageSize>
#include <QMutex>
#include <QPointer>
#include <QWaitCondition>
#include <QElapsedTimer>
#include <QPrinter>
#include <QPrinterInfo>
#include <algorithm>
#include <cmath>

namespace jp {

namespace {

// A test's look inside the gate (set and cleared while no question is on its way). Kept to the end of the program, like the gate: a thread that is still asking then finds it.
std::function<void()> &probe()
{
    static auto *f = new std::function<void()>;
    return *f;
}

QMutex &queryGate()
{
    static QMutex *m = new QMutex;   // (kept to the end of the program: a thread that is still asking then finds it)
    return *m;
}

class SystemSource : public PrinterPaperSource {
public:
    QList<PrinterPaper> papers(const QString &printer) const override
    {
        QList<PrinterPaper> out;
        if (printer.isEmpty()) return out;
        const PrinterQuery gate;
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
        return systemDefaultPrinterName();
    }
    QStringList printers() const override
    {
        const PrinterQuery gate;
        return QPrinterInfo::availablePrinterNames();
    }
};

PrinterPaperSource *g_source = nullptr;   // null: the system's
QString g_selected;

// What the printer last said, kept on the main thread; asked for on a thread of its own (a network printer that is off can take seconds, and the menus and dialogs are made on the
// thread the person's clicks come on).
struct Subscriber {
    QPointer<QObject> context;
    std::function<void()> call;
};

class Hub : public QObject {
public:
    QString defaultPrinter;
    QStringList printers;                         // the printers the computer had when last asked (empty: not told)
    QHash<QString, QList<PrinterPaper>> papers;   // by printer
    bool asking = false;                          // an answer is on its way (asked, and not yet taken in)
    bool again = false;                           // asked once more while one was on its way
    quint64 generation = 0;                       // changes when a test changes the source: an answer of an older one is dropped
    QList<Subscriber> subscribers;

    void ask();
    void deliver(quint64 generation, const QString &defaultName, const QStringList &names, const QString &printer, const QList<PrinterPaper> &list);
    void tell()
    {
        const QList<Subscriber> now = subscribers;   // (a call may add or take away subscribers)
        for (const Subscriber &s : now)
            if (s.context && s.call) s.call();
        subscribers.erase(std::remove_if(subscribers.begin(), subscribers.end(), [](const Subscriber &s) { return s.context.isNull(); }), subscribers.end());
    }
};

// The one thing the thread of an answer shares with the rest: whether it still runs (a test that gives its own source waits for it to end before the source goes).
QMutex &running() { static QMutex *m = new QMutex; return *m; }   // (kept to the end of the program, as the thread of an answer may end after it)
QWaitCondition &ended() { static QWaitCondition *c = new QWaitCondition; return *c; }
int g_threads = 0;

Hub &hub()
{
    static Hub *h = new Hub;   // (kept to the end of the program: an answer that comes as the program ends finds it)
    return *h;
}

const PrinterPaperSource &source()
{
    static const SystemSource *system = new SystemSource;   // (kept to the end of the program: a lookup that is still on its way then finds it)
    const PrinterPaperSource &own = *system;
    return g_source ? static_cast<const PrinterPaperSource &>(*g_source) : own;
}

void Hub::ask()
{
    if (asking) {
        again = true;
        return;
    }
    asking = true;
    const PrinterPaperSource *src = &source();
    const QString chosen = g_selected;
    const quint64 gen = generation;
    {
        const QMutexLocker lock(&running());
        ++g_threads;
    }
    jp::runDetached([this, src, chosen, gen] {
        const QString def = src->defaultPrinter();
        const QStringList names = src->printers();
        const bool gone = !chosen.isEmpty() && !names.isEmpty() && !names.contains(chosen);   // (a printer chosen once that the computer no longer has)
        const QString printer = chosen.isEmpty() || gone ? def : chosen;
        const QList<PrinterPaper> list = printer.isEmpty() ? QList<PrinterPaper>() : src->papers(printer);
        QMetaObject::invokeMethod(this, [this, gen, def, names, printer, list] { deliver(gen, def, names, printer, list); }, Qt::QueuedConnection);
        const QMutexLocker lock(&running());
        --g_threads;
        ended().wakeAll();
    });
}

void Hub::deliver(quint64 gen, const QString &defaultName, const QStringList &names, const QString &printer, const QList<PrinterPaper> &list)
{
    if (gen != generation) return;   // (the source it came from is gone)
    asking = false;
    defaultPrinter = defaultName;
    printers = names;
    if (!printer.isEmpty()) papers.insert(printer, list);
    tell();
    if (again) {
        again = false;
        ask();
    }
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
    Follower(QMenu *menu, QAction *before, bool wideFirst) : QObject(menu), m_menu(menu), m_before(before), m_wideFirst(wideFirst) {}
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
            QString text = printerPaperLabel(p, m_wideFirst);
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
    bool m_wideFirst;
    QList<QPointer<QAction>> m_mine;
};

// Windows answers some printer questions through its component library (COM), which it sets up on the asking thread and takes down again with the answer. When no other thread has it set up,
// that takes it down for the whole program and unloads what it had loaded, while the main thread may be in the middle of a call to it (a file dialog is): the call then goes on in code that
// is gone (issue 473). So the program holds it set up from its first printer question to its end.
void keepComponentsLoaded()
{
#ifdef Q_OS_WIN
    static const bool held = [] {
        using Hold = long(__stdcall *)(void **);
        const auto hold = reinterpret_cast<Hold>(QLibrary::resolve(QStringLiteral("ole32"), "CoIncrementMTAUsage"));
        void *cookie = nullptr;   // (never given back)
        return hold && hold(&cookie) >= 0;
    }();
    Q_UNUSED(held);
#endif
}

} // namespace

PrinterQuery::PrinterQuery()
{
    keepComponentsLoaded();
    queryGate().lock();
    if (probe()) probe()();
}

PrinterQuery::~PrinterQuery() { queryGate().unlock(); }

QString systemDefaultPrinterName()
{
    const PrinterQuery gate;
    const QPrinterInfo info = QPrinterInfo::defaultPrinter();
    return info.isNull() ? QString() : info.printerName();
}

ScopedPrinterQueryProbe::ScopedPrinterQueryProbe(const std::function<void()> &f) { probe() = f; }
ScopedPrinterQueryProbe::~ScopedPrinterQueryProbe() { probe() = nullptr; }

void useNamedPrinter(QPrinter &printer, const QString &name)
{
    if (name.isEmpty() || printer.printerName() == name) return;
    const PrinterQuery gate;
    printer.setPrinterName(name);
}

void useNativeOutput(QPrinter &printer)
{
    waitForPrinterLookup();   // (before the job's first call to the system; the gate is not held across the job itself)
    const PrinterQuery gate;
    printer.setOutputFormat(QPrinter::NativeFormat);
}

bool printerMakesCopies(const QPrinter &printer)
{
    const PrinterQuery gate;
    return printer.supportsMultipleCopies();
}

bool waitForPrinterLookup(int ms)
{
    // (the end of the lookup's thread is told through the lock, not through the main thread's events: nothing else runs while this waits, and no window is closed under the caller)
    QElapsedTimer clock;
    clock.start();
    QMutexLocker lock(&running());
    while (g_threads > 0) {
        const qint64 left = ms - clock.elapsed();
        if (left <= 0) return false;
        ended().wait(&running(), left);
    }
    return true;
}

void askPrinterPapers() { hub().ask(); }
bool printerPapersSettled() { return !hub().asking; }

void onPrinterPapersChanged(QObject *context, const std::function<void()> &f) { hub().subscribers.push_back({context, f}); }

void setSelectedPrinter(const QString &name, bool askAgain)
{
    if (name != g_selected) {
        g_selected = name;
        hub().tell();   // (what is known of this printer is shown at once)
    }
    if (askAgain) hub().ask();
}

QString selectedPrinter()
{
    const Hub &h = hub();
    if (g_selected.isEmpty()) return h.defaultPrinter;
    // (a printer that was chosen and is gone: the default one)
    if (!h.printers.isEmpty() && !h.printers.contains(g_selected)) return h.defaultPrinter;
    return g_selected;
}

namespace {
// Waits for the threads that ask the source to end, and forgets every answer: the source, or the one before, is the only one that is known.
void forgetAnswers()
{
    {
        QMutexLocker lock(&running());
        while (g_threads > 0) ended().wait(&running());
    }
    Hub &h = hub();
    ++h.generation;
    h.asking = h.again = false;
    h.defaultPrinter.clear();
    h.printers.clear();
    h.papers.clear();
}
} // namespace

ScopedPrinterPaperSource::ScopedPrinterPaperSource(PrinterPaperSource *s) : m_before(g_source), m_selectedBefore(g_selected)
{
    forgetAnswers();
    g_source = s;
    g_selected.clear();
}

ScopedPrinterPaperSource::~ScopedPrinterPaperSource()
{
    forgetAnswers();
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
    const QList<PrinterPaper> raw = hub().papers.value(printer);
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

QString printerPaperLabel(const PrinterPaper &paper, bool wideFirst)
{
    const Settings &st = Settings::get();
    const double a = wideFirst ? std::max(paper.points.width(), paper.points.height()) : paper.points.width();
    const double b = wideFirst ? std::min(paper.points.width(), paper.points.height()) : paper.points.height();
    const QString w = st.format(a, 2), h = st.format(b, 2);
    if (paper.name.isEmpty()) return QCoreApplication::translate("PrinterPaper", "%1 × %2").arg(w, h);
    return QCoreApplication::translate("PrinterPaper", "%1 (%2 × %3)").arg(paper.name, w, h);
}

void followPrinterPapers(QMenu *menu, QAction *before, const std::function<QList<QSizeF>()> &standard, const std::function<void(const PrinterPaper &)> &choose,
                         const std::function<bool(const PrinterPaper &)> &isCurrent, double mostSide, bool wideFirst)
{
    auto *f = new Follower(menu, before, wideFirst);
    auto fill = [f, standard, choose, isCurrent, mostSide] { f->fill(standard ? standard() : QList<QSizeF>(), choose, isCurrent, mostSide); };
    QObject::connect(menu, &QMenu::aboutToShow, f, [fill] {
        fill();
        askPrinterPapers();
    });
    onPrinterPapersChanged(f, fill);   // (the printer is asked when the menu shows, not when it is made)
}

int addPrinterPaperActions(QMenu *menu, QAction *before, const QList<QSizeF> &standard, const std::function<void(const PrinterPaper &)> &choose,
                           const std::function<bool(const PrinterPaper &)> &isCurrent, double mostSide)
{
    Follower f(menu, before, false);
    f.setParent(nullptr);
    const int n = f.fill(standard, choose, isCurrent, mostSide);
    // (the actions stay in the menu: the follower that put them is not kept)
    return n;
}

namespace {

// The items of one box that were put by followPrinterPaperItems: where they start and how many (the separators included).
class ItemsFollower : public QObject {
public:
    ItemsFollower(QComboBox *box, std::function<QList<QSizeF>()> standard, double mostSide, bool separatorAfter, const QVariant &data, int at, bool wideFirst)
        : QObject(box), m_box(box), m_standard(std::move(standard)), m_mostSide(mostSide), m_separatorAfter(separatorAfter), m_data(data), m_start(at < 0 ? box->count() : at), m_wideFirst(wideFirst)
    {
    }
    void fill()
    {
        const QSignalBlocker block(m_box);
        // what is chosen now: a printer's size (found again by its size), or an item outside the ones put here (kept as it is, its place shifted)
        int current = m_box->currentIndex();
        QSizeF chosen;
        const bool inside = current >= m_start && current < m_start + m_length;
        const bool chosenIsPrinter = inside && printerPaperOfItem(m_box, current, &chosen);
        for (int i = 0; i < m_length; ++i) m_box->removeItem(m_start);
        if (current >= m_start + m_length) current -= m_length;
        const QList<PrinterPaper> extra = extraPrinterPapers(m_standard ? m_standard() : QList<QSizeF>(), m_mostSide);
        m_length = 0;
        if (!extra.isEmpty()) {
            int at = m_start;
            m_box->insertSeparator(at++);
            for (const PrinterPaper &p : extra) {
                m_box->insertItem(at, printerPaperLabel(p, m_wideFirst));
                m_box->setItemData(at, p.points, kPrinterPaperRole);
                if (m_data.isValid()) m_box->setItemData(at, m_data);
                ++at;
            }
            if (m_separatorAfter) m_box->insertSeparator(at++);
            m_length = at - m_start;
        }
        if (inside) {
            current = std::max(0, m_start - 1);
            if (chosenIsPrinter)
                for (int i = m_start; i < m_start + m_length; ++i) {
                    QSizeF own;
                    if (printerPaperOfItem(m_box, i, &own) && own == chosen) current = i;
                }
        } else if (current >= m_start) {
            current += m_length;
        }
        m_box->setCurrentIndex(current);
    }
private:
    QComboBox *m_box;
    std::function<QList<QSizeF>()> m_standard;
    double m_mostSide;
    bool m_separatorAfter;
    QVariant m_data;
    int m_start;
    bool m_wideFirst;
    int m_length = 0;
};

} // namespace

void followPrinterPaperItems(QComboBox *box, const std::function<QList<QSizeF>()> &standard, double mostSide, bool separatorAfter, const QVariant &data, int at, bool wideFirst)
{
    auto *f = new ItemsFollower(box, standard, mostSide, separatorAfter, data, at, wideFirst);
    f->fill();
    onPrinterPapersChanged(f, [f] { f->fill(); });
    askPrinterPapers();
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
