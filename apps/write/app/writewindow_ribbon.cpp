// JeffWrite's ribbon (its layout is resources/ribbon.json, built by ribbonbuilder.cpp): the controls and menus the file names, and the
// status bar.

#include "app/shapetextedit.h"
#include "app/writedialogs.h"
#include "core/pagesetup.h"
#include "app/writewindow.h"

#include "app/highlightmenu.h"
#include "app/icons.h"
#include "app/pageview.h"
#include "app/printerpapers.h"
#include "app/ribbon.h"
#include "app/ribbonbuilder.h"
#include "app/widgets.h"
#include "app/zoombox.h"
#include "core/editops.h"
#include "core/themeops.h"
#include "core/wordformat.h"
#include "text/textprops.h"

#include <QAction>
#include <QFile>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QSlider>
#include <QHBoxLayout>
#include <QStatusBar>
#include <QToolButton>
#include <cmath>
#include "app/plaintext.h"

namespace jp {

namespace {

// The picture of a style in the gallery: the look of its text, and its name.
QIcon styleIcon(write::WriteDoc *doc, const write::StyleEntry &e, const QSize &size, qreal dpr)
{
    QPixmap pm(size * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    const QRectF box = QRectF(QPointF(0, 0), QSizeF(size)).adjusted(1, 1, -1, -1);
    p.setPen(QPen(QColor(0, 0, 0, 40), 1));
    p.setBrush(Qt::white);
    p.drawRoundedRect(box, 4, 4);
    const QString paraStyle = e.character ? doc->defaultParagraphStyle() : e.id;
    const QTextCharFormat cf = doc->styleCharFormat(paraStyle, e.character ? e.id : QString());
    const FontScheme &fonts = doc->flow().env.fonts;
    QString family = cf.hasProperty(QTextFormat::FontFamilies) && !cf.fontFamilies().toStringList().isEmpty()
                         ? cf.fontFamilies().toStringList().first()
                         : (cf.stringProperty(tp::ThemeFont) == QLatin1String("major") ? fonts.heading : fonts.body);
    QFont f(family);
    f.setPixelSize(std::clamp(int(std::lround(cf.fontPointSize() * 1.1)) + 3, 11, 20));
    f.setBold(cf.fontWeight() >= QFont::DemiBold);
    f.setItalic(cf.fontItalic());
    f.setUnderline(cf.underlineStyle() != QTextCharFormat::NoUnderline);
    p.setFont(f);
    QColor ink = cf.hasProperty(QTextFormat::ForegroundBrush) ? cf.foreground().color() : QColor(0, 0, 0);
    p.setPen(ink);
    p.drawText(QRectF(box.left() + 4, box.top() + 2, box.width() - 8, box.height() * 0.6), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("AaBbCc"));
    QFont small;
    small.setPixelSize(10);
    p.setFont(small);
    p.setPen(QColor(0x55, 0x55, 0x55));
    p.drawText(QRectF(box.left() + 4, box.top() + box.height() * 0.62, box.width() - 8, box.height() * 0.34), Qt::AlignLeft | Qt::AlignVCenter,
               QFontMetrics(small).elidedText(e.name, Qt::ElideRight, int(box.width()) - 8));
    return QIcon(pm);
}

} // namespace

void WriteWindow::buildRibbon()
{
    RibbonParts parts;
    parts.action = [this](const QString &id) { return m_actions.value(id); };
    parts.beforeCommand = [this](const QString &id) { return numbersLetGoBefore(id); };   // (a ribbon-only command lets picked list numbers go like the rest)
    ribbonParts(parts);
    parts.colors[QStringLiteral("headerFooter")] = QColor(0x2E, 0x8B, 0x57);
    parts.colors[QStringLiteral("table")] = QColor(0x9B, 0x59, 0xB6);
    QFile f(QStringLiteral(":/write/ribbon.json"));
    QByteArray json;
    if (f.open(QIODevice::ReadOnly)) json = f.readAll();
    parts.launchers[QStringLiteral("font")] = [this] { act("fmt.fontDialog")->trigger(); };
    parts.launchers[QStringLiteral("clipboard")] = [this] { act("edit.clipboardPane")->trigger(); };
    parts.launchers[QStringLiteral("paragraph")] = [this] { act("para.dialog")->trigger(); };
    parts.launchers[QStringLiteral("styles")] = [this] { act("style.pane")->trigger(); };
    parts.launchers[QStringLiteral("pageSetup")] = [this] { act("layout.pageSetup")->trigger(); };
    parts.launchers[QStringLiteral("notes")] = [this] { act("refs.notesOptions")->trigger(); };
    jp::buildRibbon(m_ribbon, json, parts, this, &m_ribbonErrors);
    // The Copy Formatting button is double-clicked to keep it on, and Esc in the text turns it off (see eventFilter).
    watchCopyFormatting(m_ribbon);
    m_view->installEventFilter(this);
    // A tab is made when first shown: what shows the window's state in its controls (the font box, the page fields) is brought up to date then.
    connect(m_ribbon, &Ribbon::tabBuilt, this, [this](RibbonTab *page) {
        watchCopyFormatting(page);
        ribbonTabMade(page);
    });
    connect(m_ribbon, &Ribbon::tabsBuilt, this, [this] {
        if (m_doc) refreshUi();
        keepRibbonReadOnly();
    });
}

void WriteWindow::watchCopyFormatting(QWidget *root)
{
    for (QToolButton *b : root->findChildren<QToolButton *>())
        if (b->defaultAction() && b->defaultAction() == act(QStringLiteral("edit.formatPainter"))) b->installEventFilter(this);
}

void WriteWindow::ribbonParts(RibbonParts &parts)
{
    tableRibbonParts(parts);
    pictureRibbonParts(parts);
    shapeRibbonParts(parts);
    headerRibbonParts(parts);
    insertRibbonParts(parts);
    layoutRibbonParts(parts);
    themeRibbonParts(parts);
    mailRibbonParts(parts);
    listRibbonParts(parts);
    parts.widgets[QStringLiteral("fontCombo")] = [this]() -> QWidget * {
        auto *font = new FontCombo();
        connect(font, &FontCombo::familyChosen, this, [this](const QString &f) {
            changeAndRepeat(tr("Font"), [this, f] {
                if (auto *typing = m_view->typingEditor()) typing->setFontFamilyName(f);
                else if (m_doc) m_view->forEachRange([&](QTextCursor &c) { write::setFontFamily(*m_doc, c, f); });
                m_view->focusText();
            }, true);
        });
        m_fontCombos << font;
        return font;
    };
    parts.widgets[QStringLiteral("sizeCombo")] = [this]() -> QWidget * {
        auto *size = new SizeCombo();
        connect(size, &SizeCombo::sizeChosen, this, [this](double s) {
            changeAndRepeat(tr("Font Size"), [this, s] {
                if (auto *typing = m_view->typingEditor()) typing->setFontSizePt(s);
                else if (m_doc) m_view->forEachRange([&](QTextCursor &c) { write::setFontSize(*m_doc, c, s); });
                m_view->focusText();
            }, true);
        });
        m_sizeCombos << size;
        return size;
    };
    parts.widgets[QStringLiteral("textColor")] = [this]() -> QWidget * {
        auto *b = new ColorButton(QStringLiteral("baseline"), tr("Font Color"), true, tr("Automatic"));
        b->setCurrent(ColorRef::rgb(QColor(0xC0, 0, 0)));
        connect(b, &ColorButton::colorPicked, this, [this](const ColorRef &c) {
            if (!m_doc) return;
            changeAndRepeat(tr("Font Color"), [this, c] {
                const QColor color = c.isNone() ? QColor() : c.resolve(fontColorScheme());
                if (auto *typing = m_view->typingEditor()) typing->setColor(color.isValid() ? color : QColor(Qt::black));
                else m_view->forEachRange([&](QTextCursor &r) { write::setTextColorRef(*m_doc, r, c); });
                m_view->focusText();
            }, true);
        });
        m_colorButtons << b;
        m_fontColorButtons << b;
        return b;
    };
    // Shading of the paragraphs selected: a color of the palette, or none.
    parts.widgets[QStringLiteral("paraShading")] = [this]() -> QWidget * {
        auto *b = new ColorButton(QStringLiteral("paint-bucket"), tr("Shading"), true, tr("No Color"));
        b->setCurrent(ColorRef::rgb(QColor(0xFF, 0xF2, 0x99)));
        connect(b, &ColorButton::colorPicked, this, [this](const ColorRef &c) {
            if (!m_doc) return;
            changeAndRepeat(tr("Shading"), [this, c] {
                tp::ParaBox box;
                box.fill = c.isNone() ? QColor() : c.resolve(m_doc->flow().env.colors);
                m_view->forEachRange([&](QTextCursor &r) { write::setParagraphBox(*m_doc, r, box, write::boxpart::Fill); }, true);
                m_view->focusText();
            });
        });
        m_colorButtons << b;
        return b;
    };
    parts.menus[QStringLiteral("highlightColors")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        addHighlightColors(m, this, [this](const QString &name, const QColor &) {
            if (refuseIfReadOnly()) return;
            if (!m_doc) return;
            // With text selected the color goes on at once; with none, the pointer highlights what is selected next.
            if (m_view->cursor().hasSelection()) changeAndRepeat(tr("Highlight"), [this, name] { m_view->forEachRange([&](QTextCursor &c) { write::setHighlight(*m_doc, c, name); }); });
            else startHighlighting(name);
            m_view->setFocus();
        });
        m->addSeparator();
        connect(m->addAction(icon(QStringLiteral("circle-slash")), tr("No Color")), &QAction::triggered, this, [this] {
            changeAndRepeat(tr("Highlight"), [this] { m_view->forEachRange([&](QTextCursor &c) { write::setHighlight(*m_doc, c, QString()); }); });
            m_view->setFocus();
        });
        m->addAction(act(QStringLiteral("fmt.stopHighlighting")));
        return m;
    };
    parts.menus[QStringLiteral("shadingColors")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        addHighlightColors(m, this, [this](const QString &, const QColor &color) {
            changeAndRepeat(tr("Text Shading"), [this, color] { write::setCharShading(*m_doc, m_view->cursor(), color); });
            m_view->setFocus();
        });
        m->addSeparator();
        connect(m->addAction(icon(QStringLiteral("circle-slash")), tr("No Shading")), &QAction::triggered, this, [this] {
            changeAndRepeat(tr("Text Shading"), [this] { write::setCharShading(*m_doc, m_view->cursor(), QColor()); });
            m_view->setFocus();
        });
        return m;
    };
    parts.menus[QStringLiteral("undoHistory")] = [this](QWidget *owner) { return buildHistoryMenu(owner, false); };
    parts.menus[QStringLiteral("redoHistory")] = [this](QWidget *owner) { return buildHistoryMenu(owner, true); };
    parts.menus[QStringLiteral("switchWindowsMenu")] = [](QWidget *owner) { return AppWindow::switchWindowsMenu(owner, WriteWindow::staticMetaObject); };
    parts.menus[QStringLiteral("paperSizes")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        for (const char *id : {"letter", "legal", "executive", "a3", "a4", "a5", "b5"}) m->addAction(act(QStringLiteral("layout.size.") + QLatin1String(id)));
        m->addSeparator();
        for (const char *id : {"envelope10", "envelopeMonarch", "envelopeDL", "envelopeC5"}) m->addAction(act(QStringLiteral("layout.size.") + QLatin1String(id)));
        m->addSeparator();
        m->addAction(act("layout.moreSizes"));
        // The selected printer's own sizes, put in each time the menu opens (the menu is as it was when the printer has none).
        followPrinterPapers(m, act("layout.moreSizes"), [] { return jp::write::standardPaperSizes(); },
                            [this](const PrinterPaper &p) { changeSection([size = p.points](flow::Section &s) { s.paper = size; }); },
                            [this](const PrinterPaper &p) { return m_doc && samePaper(m_doc->flow().section(m_view->cursorSection()).paper, p.points); }, jp::write::kMostPaper);
        return m;
    };
    parts.widgets[QStringLiteral("styleGallery")] = [this]() -> QWidget * {
        auto *g = new Gallery(QSize(70, 46), 5);
        g->setTitle(tr("Styles"));
        g->setItemsProvider([this]() {
            QVector<GalleryItem> items;
            if (!m_doc) return items;
            const qreal dpr = devicePixelRatioF();
            for (const write::StyleEntry &e : m_doc->styleEntries()) {
                if (!e.quick) continue;
                items << GalleryItem{(e.character ? QStringLiteral("c:") : QStringLiteral("p:")) + e.id, e.name, styleIcon(m_doc.get(), e, QSize(70, 46), dpr), QString()};
            }
            return items;
        });
        g->reload();
        connect(g, &Gallery::activated, this, [this](const QString &id) {
            changeAndRepeat(tr("Style"), [this, id] {
                const bool character = id.startsWith(QLatin1String("c:"));
                m_view->forEachRange([&](QTextCursor &c) {
                    if (character) write::applyCharacterStyle(*m_doc, c, id.mid(2));
                    else write::applyParagraphStyle(*m_doc, c, id.mid(2));
                }, !character);
                m_view->setFocus();
            });
            refreshStyleGallery();   // (the click picked its tile out, and the text may not have taken the style)
        });
        m_styleGallery = g;
        return g;
    };
    // The indents and spacing of Layout > Paragraph: in the person's units, a field each.
    for (int which = 0; which < 4; ++which) {
        static const char *const names[] = {"indentLeft", "indentRight", "spaceBefore", "spaceAfter"};
        parts.widgets[QString::fromLatin1(names[which])] = [this, which]() -> QWidget * {
            auto *spin = new MeasureSpin();
            spin->setObjectName(QStringLiteral("paragraphField%1").arg(which));
            if (which >= 2) spin->setPointsOnly(true);   // (the spacing of paragraphs is in points, the indents in the person's unit)
            spin->setAccessibleName(which == 0 ? tr("Indent left") : which == 1 ? tr("Indent right") : which == 2 ? tr("Spacing before") : tr("Spacing after"));
            m_indentFields << spin;
            connect(spin, &QDoubleSpinBox::editingFinished, this, [this, spin, which] {
                if (m_updatingFields || !m_doc) return;
                const double v = spin->value();
                changeAndRepeat(which < 2 ? tr("Indent") : tr("Spacing"), [this, which, v] {
                    m_view->forEachRange([&](QTextCursor &c) {
                        write::changeBlockFormat(*m_doc, c, [which, v](QTextBlockFormat &bf) {
                            if (which == 0) bf.setLeftMargin(v);
                            else if (which == 1) bf.setRightMargin(v);
                            else if (which == 2) write::setSpaceBefore(bf, v);
                            else write::setSpaceAfter(bf, v);
                        });
                    }, true);
                    m_view->setFocus();
                });
            });
            return spin;
        };
    }
}

// "Page 2 of 5" and the words, then at the right the view, and the zoom.
namespace {
// A status-bar item that shows and hides itself goes in a holder: a message on the status bar hides its items and shows them all
// again after, which made such an item stand over the message (Nov 16: "Track Changes: Off" over a chart's message). The bar hides
// and shows the holder; the item's own showing stays its own.
QWidget *statusHolder(QWidget *item)
{
    auto *holder = new QWidget;
    auto *l = new QHBoxLayout(holder);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(0);
    l->addWidget(item);
    holder->setObjectName(item->objectName() + QStringLiteral("Holder"));
    return holder;
}
} // namespace

void WriteWindow::buildStatusBar()
{
    QStatusBar *sb = statusBar();
    m_pageLabel = plainLabel(new QLabel(this));
    m_pageLabel->setObjectName(QStringLiteral("pageNumber"));
    m_pageLabel->setMinimumWidth(110);
    sb->addWidget(m_pageLabel);
    // The caret's line and column on its page.
    m_placeLabel = plainLabel(new QLabel(this));
    m_placeLabel->setObjectName(QStringLiteral("caretPlace"));
    m_placeLabel->setToolTip(tr("The caret's line on the page and its place in the line"));
    m_placeLabel->setMinimumWidth(110);
    sb->addWidget(statusHolder(m_placeLabel));
    // The section the caret is in, shown where the document has more than one.
    m_sectionLabel = plainLabel(new QLabel(this));
    m_sectionLabel->setObjectName(QStringLiteral("sectionNumber"));
    m_sectionLabel->setToolTip(tr("The section the caret is in"));
    m_sectionLabel->hide();
    sb->addWidget(statusHolder(m_sectionLabel));
    // Extend mode (F8), shown while it is on.
    m_extendLabel = plainLabel(new QLabel(tr("Extend Selection"), this));
    m_extendLabel->setObjectName(QStringLiteral("extendStatus"));
    m_extendLabel->setToolTip(tr("Extend mode: the arrow keys and a click select text. F8 selects more, Shift+F8 selects less, and Esc stops."));
    m_extendLabel->hide();
    sb->addWidget(statusHolder(m_extendLabel));
    m_wordLabel = new QLabel(this);
    m_wordLabel->setObjectName(QStringLiteral("wordCount"));
    m_wordLabel->setTextFormat(Qt::PlainText);
    m_wordLabel->setMinimumWidth(90);
    sb->addWidget(m_wordLabel);
    // How many spelling and grammar errors there are, which a click goes to the next of.
    m_proofLabel = new QToolButton();
    m_proofLabel->setObjectName(QStringLiteral("proofingStatus"));
    m_proofLabel->setAutoRaise(true);
    m_proofLabel->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_proofLabel->setToolTip(tr("Spelling and grammar errors. Click to go to the next one."));
    m_proofLabel->setAccessibleName(tr("Spelling and grammar errors"));
    m_proofLabel->hide();
    connect(m_proofLabel, &QToolButton::clicked, this, [this] { goToNextProofingError(); });
    sb->addWidget(statusHolder(m_proofLabel));
    // Track Changes, on or off, which a click turns the other way.
    m_trackLabel = new QToolButton();
    m_trackLabel->setObjectName(QStringLiteral("trackStatus"));
    m_trackLabel->setAutoRaise(true);
    m_trackLabel->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_trackLabel->setText(tr("Track Changes: Off"));
    m_trackLabel->setToolTip(tr("Track Changes (Ctrl+Shift+E)"));
    m_trackLabel->setAccessibleName(tr("Track Changes"));
    connect(m_trackLabel, &QToolButton::clicked, this, [this] { act(QStringLiteral("review.trackChanges"))->trigger(); });
    sb->addWidget(statusHolder(m_trackLabel));
    // The language the text at the caret is checked in, which a click changes.
    m_langLabel = new QToolButton();
    m_langLabel->setObjectName(QStringLiteral("languageStatus"));
    m_langLabel->setAutoRaise(true);
    m_langLabel->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_langLabel->setToolTip(tr("Proofing language"));
    m_langLabel->setAccessibleName(tr("Proofing language"));
    connect(m_langLabel, &QToolButton::clicked, this, [this] { act(QStringLiteral("review.language"))->trigger(); });
    sb->addWidget(m_langLabel);

    auto button = [&](const char *id) {
        auto *b = new QToolButton();
        b->setDefaultAction(act(QString::fromLatin1(id)));
        b->setAutoRaise(true);
        b->setIconSize(QSize(16, 16));
        b->setToolButtonStyle(Qt::ToolButtonIconOnly);
        sb->addPermanentWidget(b);
        return b;
    };
    button("view.printLayout");
    button("zoom.out");
    m_zoomSlider = new QSlider(Qt::Horizontal);
    m_zoomSlider->setObjectName(QStringLiteral("zoomSlider"));
    m_zoomSlider->setRange(-47, 33);   // 1.05^n: 10% .. 500%
    m_zoomSlider->setFixedWidth(140);
    m_zoomSlider->setAccessibleName(tr("Zoom"));
    m_zoomSlider->setAccessibleDescription(tr("Left and Right arrows zoom out and in."));
    connect(m_zoomSlider, &QSlider::valueChanged, this, [this](int v) { m_view->setZoom(std::pow(1.05, v)); });
    sb->addPermanentWidget(m_zoomSlider);
    button("zoom.in");
    m_zoomLabel = plainLabel(new jp::PercentLabel(QStringLiteral("100%"), act("zoom.custom")));
    m_zoomLabel->setMinimumWidth(44);
    m_zoomLabel->setObjectName(QStringLiteral("zoomPercent"));
    sb->addPermanentWidget(m_zoomLabel);
}

} // namespace jp
