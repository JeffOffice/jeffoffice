#include "app/writefilescreen.h"
#include "core/version.h"

#include "app/aboutpage.h"
#include "app/filescreenparts.h"
#include "app/icons.h"
#include "app/pageoutput.h"
#include "app/pagepaint.h"
#include "app/printpage.h"
#include "app/pageview.h"
#include "app/printsides.h"
#include "app/settings.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/printing.h"
#include "core/normaltemplate.h"
#include "core/templates.h"

#include <QCoreApplication>
#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QFileInfo>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPrinterInfo>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStyleHints>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <cmath>
#include <memory>
#include "app/plaintext.h"

namespace jp {

namespace {

// A way to start a document: its first page over its name, a rounded highlight under the pointer, and an accent edge with the keyboard.
class StartTile : public QAbstractButton {
public:
    StartTile(const QString &name, const QPixmap &picture, QWidget *parent) : QAbstractButton(parent), m_picture(picture)
    {
        setText(name);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        setFocusPolicy(Qt::StrongFocus);
        const QSize pic = picture.deviceIndependentSize().toSize();
        setFixedSize(pic.width() + 24, pic.height() + 52);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        const QColor accent = uiAccent();
        if (hasFocus()) {
            QColor bg = accent;
            bg.setAlphaF(dark() ? 0.22f : 0.08f);
            p.setPen(QPen(accent, 2));
            p.setBrush(bg);
            p.drawRoundedRect(r, 10, 10);
        } else if (underMouse()) {
            p.setPen(Qt::NoPen);
            p.setBrush(dark() ? QColor(255, 255, 255, 16) : QColor(0, 0, 0, 10));
            p.drawRoundedRect(r, 10, 10);
        }
        const QSizeF pic = m_picture.deviceIndependentSize();
        p.drawPixmap(QPointF((width() - pic.width()) / 2.0, 8), m_picture);
        QFont f = font();
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        p.setPen(uiText());
        p.drawText(QRectF(8, 8 + pic.height() + 4, width() - 16, height() - pic.height() - 20), Qt::AlignHCenter | Qt::AlignTop, text());
    }
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) click();
        else QAbstractButton::keyPressEvent(e);
    }
    bool event(QEvent *e) override
    {
        if (e->type() == QEvent::HoverEnter || e->type() == QEvent::HoverLeave) update();
        return QAbstractButton::event(e);
    }

private:
    QPixmap m_picture;
};

} // namespace

WriteFileScreen::WriteFileScreen(WriteWindow *win) : FileScreen(win), m_win(win)
{
    setBackButton(tr("Back to document"), tr("Return to your document (Esc)"));
    setPageBuilder([this](const QString &key) { return buildPage(key); });
    addSection(tr("Start"));
    addPage(QStringLiteral("new"), QStringLiteral("file-plus"), tr("New"));
    addPage(QStringLiteral("open"), QStringLiteral("folder-open"), tr("Open"));
    addSection(tr("This document"));
    addPage(QStringLiteral("info"), QStringLiteral("file-text"), tr("Info"));
    addCommand(QStringLiteral("save"), QStringLiteral("save"), tr("Save"), [this] { if (m_win->save()) Q_EMIT closeRequested(); });
    addCommand(QStringLiteral("saveas"), QStringLiteral("copy"), tr("Save As"), [this] { if (m_win->saveAs()) Q_EMIT closeRequested(); });
    addCommand(QStringLiteral("savecopy"), QStringLiteral("files"), tr("Save a Copy"), [this] { if (m_win->saveCopy()) Q_EMIT closeRequested(); });
    addCommand(QStringLiteral("savetemplate"), QStringLiteral("layout-template"), tr("Save as Template"), [this] { if (m_win->saveAsTemplate()) Q_EMIT closeRequested(); });
    addPage(QStringLiteral("print"), QStringLiteral("printer"), tr("Print"));
    addPage(QStringLiteral("export"), QStringLiteral("file-output"), tr("Export"));
    addCommand(QStringLiteral("close"), QStringLiteral("circle-x"), tr("Close"), [this] { m_win->act("file.close")->trigger(); Q_EMIT closeRequested(); });
    addSection(appInfo().name);
    addCommand(QStringLiteral("options"), QStringLiteral("settings"), tr("Options"), [this] { m_win->act("file.options")->trigger(); });
    addPage(QStringLiteral("about"), QStringLiteral("info"), tr("About"));
}

// The pages are built when they are shown, so they show what is now.
QWidget *WriteFileScreen::buildPage(const QString &key)
{
    if (key == "info") return m_win->buildInfoPage(nullptr);
    if (key == "new") return buildNew();
    if (key == "open") return buildOpen();
    if (key == "print") return buildPrint();
    if (key == "export") return buildExport();
    if (key == "about") return buildAbout();
    return nullptr;
}

// ---------------- New ----------------
void WriteFileScreen::startBlank()
{
    // A new document nobody has touched gives way; any other stays, and the new one opens in a window of its own (as Open does).
    if (m_win->isModified() || !m_win->filePath().isEmpty()) m_win->act("file.new")->trigger();
    else {
        QString note;
        m_win->setDocument(write::newBlankDocument(&note), QString());
        m_win->authorNewDocument();
        if (!note.isEmpty()) m_win->statusBar()->showMessage(note, 15000);
    }
    Q_EMIT closeRequested();
}

QWidget *WriteFileScreen::buildNew()
{
    auto *w = new QWidget();
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(40, 30, 40, 30);
    v->addWidget(heading(tr("New Document"), w));
    // The tile shows the blank document's first page.
    const qreal dpr = devicePixelRatioF();
    const QSize box(144, 188);
    auto blank = write::newBlankDocument();
    QImage first(QSize(qRound((box.width() - 16) * dpr), qRound((box.width() - 16) * dpr * 11 / 8.5)), QImage::Format_RGB32);
    first.fill(Qt::white);
    first.setDevicePixelRatio(dpr);
    if (const auto page = blank->pager().materialize(0)) {
        QPainter p(&first);
        p.scale((box.width() - 16) / page->size.width(), (box.width() - 16) / page->size.width());
        LayoutCache cache;
        write::paintPage(&p, *page, &cache, write::PageDrawing());
    }
    // The blank document, then each kind of template under its heading, one kind below the other; each tile shows the first page of the document it makes.
    auto *row = new QVBoxLayout();
    row->setSpacing(10);
    auto addColumn = [&](const QString &headingText, QHBoxLayout **tiles) {
        auto *column = new QVBoxLayout();
        auto *label = new QLabel(headingText, w);
        label->setTextFormat(Qt::PlainText);
        QFont f = label->font();
        f.setBold(true);
        label->setFont(f);
        label->setContentsMargins(2, 6, 0, 2);
        column->addWidget(label);
        *tiles = new QHBoxLayout();
        (*tiles)->setSpacing(4);
        column->addLayout(*tiles);
        column->setAlignment(*tiles, Qt::AlignLeft);
        row->addLayout(column);
    };
    QHBoxLayout *tiles = nullptr;
    addColumn(tr("Start"), &tiles);
    auto *tile = new StartTile(tr("Blank Document"), paperPixmap(first, box, dpr), w);
    connect(tile, &QAbstractButton::clicked, this, [this] { startBlank(); });
    tiles->addWidget(tile);
    QString category;
    for (const write::BuiltInTemplate &tmpl : write::builtInTemplates()) {
        auto doc = write::builtInTemplateDocument(tmpl.id);
        if (!doc) continue;
        if (tmpl.category != category) {
            category = tmpl.category;
            addColumn(category, &tiles);
        }
        QImage page(QSize(qRound((box.width() - 16) * dpr), qRound((box.width() - 16) * dpr * 11 / 8.5)), QImage::Format_RGB32);
        page.fill(Qt::white);
        page.setDevicePixelRatio(dpr);
        if (const auto laid = doc->pager().materialize(0)) {
            QPainter p(&page);
            p.scale((box.width() - 16) / laid->size.width(), (box.width() - 16) / laid->size.width());
            LayoutCache pageCache;
            write::paintPage(&p, *laid, &pageCache, write::PageDrawing());
        }
        auto *card = new StartTile(tmpl.name, paperPixmap(page, box, dpr), w);
        card->setObjectName(QStringLiteral("template_") + tmpl.id);
        card->setToolTip(plainToolTip(tmpl.description));
        const QString id = tmpl.id;
        connect(card, &QAbstractButton::clicked, this, [this, id] {
            m_win->newFromBuiltInTemplate(id);
            Q_EMIT closeRequested();
        });
        tiles->addWidget(card);
    }
    row->addStretch(1);
    v->addLayout(row);
    // The templates a person saved: a document made from one starts as the template is.
    v->addWidget(myTemplatesPanel(w, {QStringLiteral("*.dotx"), QStringLiteral("*.ott")}, QStringLiteral("file-text"), [this](const QString &path) {
        m_win->openFile(path);
        Q_EMIT closeRequested();
    }));
    v->addStretch(1);
    return w;
}

// ---------------- Open ----------------
QWidget *WriteFileScreen::buildOpen()
{
    auto *w = new QWidget();
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(40, 30, 40, 30);
    v->addWidget(heading(tr("Open"), w));
    auto *cards = new CardRow(12);
    auto *browse = new ActionCard(QStringLiteral("folder-open"), tr("Browse"), tr("Open a document from your computer."), w);
    connect(browse, &QAbstractButton::clicked, this, [this] { m_win->act("file.open")->trigger(); });
    auto *recover = new ActionCard(QStringLiteral("life-buoy"), tr("Recover Unsaved Work"), tr("Open copies of unsaved work %1 kept when it closed unexpectedly.").arg(appInfo().name), w);
    connect(recover, &QAbstractButton::clicked, this, [this] { m_win->offerRecovery(true); });
    cards->addWidget(browse);
    cards->addWidget(recover);
    v->addLayout(cards);
    v->addWidget(moreWaysToOpenCard(w, [this](OpenHow how) { m_win->browseAndOpen(how); }));
    v->addSpacing(14);
    auto section = [&](const QString &t) {
        QLabel *l = sectionLabel(t, w);
        l->setContentsMargins(2, 12, 0, 2);
        v->addWidget(l);
    };
    const QStringList pinned = Settings::get().pinnedFiles();
    auto addList = [&](const QStringList &files, bool isPinned) {
        auto *list = new QListWidget(w);
        list->setIconSize(QSize(32, 32));
        list->setContextMenuPolicy(Qt::CustomContextMenu);
        list->setMouseTracking(true);
        list->setMaximumWidth(820);
        list->setStyleSheet(QStringLiteral("QListWidget{background:%1; border:1px solid %2; border-radius:10px; padding:6px; outline:0;}"
                                           "QListWidget::item{padding:6px 8px; border-radius:7px; color:%4;}"
                                           "QListWidget::item:hover{background:%3;}"
                                           "QListWidget::item:selected{background:%3; color:%4;}")
                                .arg(uiCard().name(), uiLine().name(), uiCardPressed().name(), uiText().name()));
        for (const QString &f : files) {
            if (!isPinned && pinned.contains(f)) continue;
            const QFileInfo fi(f);
            auto *it = new QListWidgetItem(icon(QStringLiteral("file-text")), recentEntryText(f));
            it->setData(Qt::UserRole, f);
            if (!fi.exists()) it->setForeground(QColor(150, 150, 150));
            list->addItem(it);
        }
        if (list->count() == 0) {
            delete list;
            auto *empty = mutedLabel(tr("Documents you open or save will appear here."), w, 0.6);
            empty->setContentsMargins(2, 4, 0, 0);
            v->addWidget(empty);
            return;
        }
        // As tall as its rows, so a short list leaves no empty space; the page scrolls.
        list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setFixedHeight(list->sizeHintForRow(0) * list->count() + 2 * list->frameWidth() + 12);
        auto open = [this](QListWidgetItem *it) { m_win->openFile(it->data(Qt::UserRole).toString()); };
        connect(list, &QListWidget::itemActivated, this, open);
        if (!QGuiApplication::styleHints()->singleClickActivation()) connect(list, &QListWidget::itemClicked, this, open);
        connect(list, &QListWidget::customContextMenuRequested, this, [this, list, isPinned](const QPoint &pos) {
            QListWidgetItem *it = list->itemAt(pos);
            if (!it) return;
            const QString f = it->data(Qt::UserRole).toString();
            QMenu m;
            m.addAction(isPinned ? tr("Unpin from list") : tr("Pin to list"), [this, f, isPinned] {
                Settings::get().setPinned(f, !isPinned);
                showPage(QStringLiteral("open"));
            });
            m.addAction(tr("Remove from list"), [this, f] {
                Settings::get().removeRecentFile(f);
                showPage(QStringLiteral("open"));
            });
            m.addSeparator();
            addOpenWays(&m, [this, f](OpenHow how) { m_win->openFile(f, how); });
            m.exec(list->viewport()->mapToGlobal(pos));
        });
        v->addWidget(list);
    };
    if (!pinned.isEmpty()) {
        section(tr("Pinned"));
        addList(pinned, true);
    }
    section(tr("Recent Documents"));
    addList(Settings::get().recentFiles(), false);
    v->addStretch(1);
    return w;
}

// ---------------- Print ----------------
// What to print on the left, and the pages that will come out on the right, one at a time.
QWidget *WriteFileScreen::buildPrint()
{
    write::PageView *view = m_win->view();
    view->paginateAll();
    m_win->forgetPrintedView();
    auto *w = new QWidget();
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(40, 30, 40, 30);
    h->setSpacing(24);
    auto *left = new QVBoxLayout();
    left->addWidget(heading(tr("Print"), w));
    auto *printBtn = new QPushButton(tr("Print"), w);
    printBtn->setObjectName(QStringLiteral("printButton"));
    QSpinBox *copies = makeCopiesBox(w);
    PrintColumn column(w);
    column.top(printBtn, copies);
    // The printer (a PDF file is one more), whether the copies come out a set at a time, and the paper the document's sections set.
    QComboBox *printer = makePrinterBox(w);
    QPushButton *properties = makePrinterPropertiesButton(w);
    auto *printerRow = new QWidget(w);
    auto *printerLine = new QHBoxLayout(printerRow);
    printerLine->setContentsMargins(0, 0, 0, 0);
    printerLine->addWidget(printer, 1);
    printerLine->addWidget(properties);
    QCheckBox *openPdf = makeOpenPdfBox(w, QStringLiteral("printOpenPdf"));
    QCheckBox *collate = makeCollateBox(w, tr("Print each copy of the whole document in turn (1, 2, 3, 1, 2, 3), not each page's copies together (1, 1, 2, 2, 3, 3)."));
    // One side, or both sides by the printer or by hand (the odd pages, the stack turned over, then the even pages).
    auto *duplex = new QComboBox(w);
    duplex->setObjectName(QStringLiteral("printDuplex"));
    fillSidesBox(duplex, true, Settings::get().value(QStringLiteral("print/sides"), int(SidesChoice::OneSide)).toInt());
    QComboBox *orientation = makeOrientationBox(w, tr("As each section says"));
    // The document's margins, the same setting as Page Setup (a choice changes the document).
    auto *margins = new QComboBox(w);
    margins->setObjectName(QStringLiteral("printMargins"));
    margins->setAccessibleName(tr("Margins"));
    margins->setToolTip(tr("The margins of the document's pages, as Page Setup has them. A choice changes the document."));
    for (const char *id : {"normal", "narrow", "moderate", "wide", "mirrored"}) margins->addItem(jp::withoutMnemonic(m_win->act(QStringLiteral("layout.margins.") + QLatin1String(id))->text()), QString::fromLatin1(id));
    margins->addItem(tr("Custom…"), QStringLiteral("custom"));
    margins->addItem(tr("Different in parts of the document"), QStringLiteral("different"));
    // (shows the margins the document has now: the preset they are in every section, the numbers they share in the user's units, or that the sections differ; the last is shown, not chosen)
    auto showMargins = [=] {
        const QString now = m_win->marginsPreset();
        const QSignalBlocker block(margins);
        const int different = margins->count() - 1, custom = different - 1;
        const QMarginsF m = m_win->pageMargins();
        auto in = [](double points) { return Settings::get().format(points, 2); };
        const bool differ = now == QLatin1String("different");
        const bool isCustom = now.isEmpty();
        margins->setItemText(custom, isCustom ? tr("Custom (top %1, bottom %2, left %3, right %4)").arg(in(m.top()), in(m.bottom()), in(m.left()), in(m.right())) : tr("Custom…"));
        if (auto *model = qobject_cast<QStandardItemModel *>(margins->model())) model->item(different)->setEnabled(differ);
        margins->setCurrentIndex(differ ? different : isCustom ? custom : std::max(0, int(margins->findData(now))));
    };
    auto *paper = new QLabel(w);
    paper->setObjectName(QStringLiteral("printPaper"));
    // (what the document has, shown in a box the height of the boxes beside it; what differs between sections is said under the pair, not squeezed into the box)
    paper->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    paper->setIndent(6);
    paper->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    paper->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);   // (the row is as tall as the Turned box, and this box fills it)
    auto *paperNote = noteLabel(QString(), w);
    paperNote->setObjectName(QStringLiteral("printPaperNote"));
    paperNote->hide();
    auto *envelopeNote = new QLabel(tr("Because of the sheet choices here (pages per sheet, scale to paper, turned, or a book fold), the envelope prints as it is laid out, not turned for the way it is fed."), w);
    envelopeNote->setObjectName(QStringLiteral("printEnvelopeNote"));
    envelopeNote->setWordWrap(true);
    envelopeNote->hide();
    QCheckBox *gray = makeGrayscaleBox(w);
    // What prints besides the text, as the person last chose it (kept in the settings).
    QComboBox *markup = makeMarkupBox(w);
    markup->setCurrentIndex(std::max(0, markup->findData(write::printMarkupChoice(Settings::get().value(write::printMarkupKey(), true)))));
    QCheckBox *hiddenText = makeHiddenTextBox(w);
    hiddenText->setChecked(Settings::get().value(write::printHiddenKey(), false).toBool());
    QCheckBox *background = makeBackgroundBox(w);
    background->setChecked(Settings::get().value(write::printBackgroundKey(), false).toBool());
    QCheckBox *fieldCodes = makeFieldCodesBox(w);
    fieldCodes->setChecked(Settings::get().value(write::printFieldCodesKey(), false).toBool());
    QCheckBox *drawings = makeDrawingsBox(w);
    drawings->setChecked(Settings::get().value(write::printDrawingsKey(), true).toBool());
    QCheckBox *docProperties = makeDocPropertiesBox(w);
    docProperties->setChecked(Settings::get().value(write::printDocPropertiesKey(), false).toBool());
    auto *all = new QRadioButton(tr("All pages"), w);
    all->setObjectName(QStringLiteral("printRangeAll"));
    auto *current = new QRadioButton(tr("Current page"), w);
    current->setObjectName(QStringLiteral("printRangeCurrent"));
    auto *selection = new QRadioButton(tr("Selection"), w);
    selection->setObjectName(QStringLiteral("printRangeSelection"));
    selection->setToolTip(tr("Print only what is selected in the document."));
    auto *some = new QRadioButton(tr("Pages:"), w);
    some->setObjectName(QStringLiteral("printRangePages"));
    auto *text = new QLineEdit(w);
    text->setObjectName(QStringLiteral("printRangeText"));
    text->setAccessibleName(tr("Pages to print"));
    text->setPlaceholderText(tr("1-3, 5, p2s3"));
    text->setToolTip(tr("Page numbers and ranges, separated by commas. p2s3 is the second page of section 3, and s3 is all of section 3."));
    auto *group = new QButtonGroup(w);
    for (QRadioButton *r : {all, current, selection, some}) group->addButton(r);
    // Only the odd or the even pages, and last page first: for printing a sheet's two sides by hand, turning the stack over between.
    auto *sides = new QComboBox(w);
    sides->setObjectName(QStringLiteral("printSides"));
    sides->setAccessibleName(tr("Pages to print"));
    sides->addItem(tr("All pages in the range"), int(WriteOutputOptions::Sides::All));
    sides->addItem(tr("Only odd pages"), int(WriteOutputOptions::Sides::Odd));
    sides->addItem(tr("Only even pages"), int(WriteOutputOptions::Sides::Even));
    QCheckBox *reverse = makeReverseBox(w);
    // Several pages on a sheet, and each page scaled to a paper size.
    auto *perSheet = new QComboBox(w);
    perSheet->setObjectName(QStringLiteral("printPerSheet"));
    perSheet->setAccessibleName(tr("Pages per sheet"));
    for (int n : {1, 2, 4, 6, 9, 16}) perSheet->addItem(n == 1 ? tr("1 page per sheet") : tr("%1 pages per sheet").arg(n), n);
    perSheet->setToolTip(tr("Print several pages on one sheet, each made smaller to fit."));
    auto *scaleTo = new QComboBox(w);
    scaleTo->setObjectName(QStringLiteral("printScaleTo"));
    scaleTo->setAccessibleName(tr("Scale to paper size"));
    scaleTo->addItem(tr("No scaling"), QSizeF());
    scaleTo->addItem(tr("Scale to Letter"), QSizeF(612, 792));
    scaleTo->addItem(tr("Scale to Legal"), QSizeF(612, 1008));
    scaleTo->addItem(tr("Scale to A4"), QSizeF(595.276, 841.89));
    scaleTo->addItem(tr("Scale to A5"), QSizeF(419.528, 595.276));
    scaleTo->addItem(tr("Scale to A3"), QSizeF(841.89, 1190.551));
    scaleTo->setToolTip(tr("Make each page fit the paper in the printer, whatever size the page is."));
    // the groups of the Print page (docs/design/STYLE.md)
    column.group(PrintColumn::printerHeading());
    column.wide(printerRow);
    column.checks(openPdf);
    column.group(PrintColumn::pagesHeading());
    for (QRadioButton *r : {all, current, selection, some}) column.wide(r);
    column.wide(text);
    column.pair(tr("Which pages"), sides, tr("Sides"), duplex);
    column.checks(collate, reverse);
    column.group(PrintColumn::layoutHeading());
    column.pair(tr("Pages on a sheet"), perSheet, tr("Scale to paper"), scaleTo);
    auto *shrink = new QPushButton(tr("Shrink by One Page"), w);
    shrink->setObjectName(QStringLiteral("printShrink"));
    shrink->setToolTip(tr("Makes the text a little smaller so that the document is one page shorter."));
    column.link(shrink);
    column.group(PrintColumn::paperHeading(), tr("(as each section says unless changed)"));
    column.pair(tr("Turned"), orientation, tr("Paper"), paper);
    column.wide(paperNote);
    column.wide(envelopeNote);
    column.field(tr("Margins"), margins);
    column.checks(gray);
    column.group(PrintColumn::whatPrintsHeading());
    column.field(tr("Markup"), markup);
    column.checks(hiddenText, background);
    column.checks(fieldCodes, drawings);
    column.checks(docProperties);
    left->addLayout(column.layout());
    left->addStretch(1);
    h->addLayout(left, 1);

    auto *right = new QVBoxLayout();
    auto *preview = new PreviewLabel(w);
    preview->setObjectName(QStringLiteral("printPreview"));
    preview->setMinimumSize(280, 280);
    preview->setAlignment(Qt::AlignCenter);
    preview->setAccessibleName(tr("Preview of the printed page"));
    auto *nav = new QHBoxLayout();
    auto *previous = new QToolButton(w);
    previous->setObjectName(QStringLiteral("printPrevious"));
    previous->setIcon(icon(QStringLiteral("chevron-left")));
    previous->setToolTip(tr("Previous page"));
    previous->setAccessibleName(previous->toolTip());
    auto *next = new QToolButton(w);
    next->setObjectName(QStringLiteral("printNext"));
    next->setIcon(icon(QStringLiteral("chevron-right")));
    next->setToolTip(tr("Next page"));
    next->setAccessibleName(next->toolTip());
    auto *pageLabel = new QLabel(w);
    pageLabel->setObjectName(QStringLiteral("printPage"));
    nav->addStretch(1);
    nav->addWidget(previous);
    nav->addWidget(pageLabel);
    nav->addWidget(next);
    nav->addStretch(1);
    // How many pages the preview shows at once, and how large: the page that fits the window, or larger (the preview scrolls then).
    auto *across = new QComboBox(w);
    across->setObjectName(QStringLiteral("printAcross"));
    across->setAccessibleName(tr("Pages shown"));
    across->addItem(tr("One page"), 1);
    across->addItem(tr("Two pages"), 2);
    across->addItem(tr("Four pages"), 4);
    QComboBox *zoom = makeZoomBox(w);
    auto *look = new QHBoxLayout();
    look->addStretch(1);
    look->addWidget(new QLabel(tr("Show"), w));
    look->addWidget(across);
    look->addWidget(new QLabel(tr("Zoom"), w));
    look->addWidget(zoom);
    auto *scroll = new QScrollArea(w);
    scroll->setObjectName(QStringLiteral("printPreviewScroll"));
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setWidget(preview);
    right->addLayout(look);
    right->addWidget(scroll, 1);
    right->addLayout(nav);
    h->addLayout(right, 2);
    all->setChecked(true);

    auto options = [=]() {
        WriteOutputOptions o;
        if (current->isChecked()) o.range = WriteOutputOptions::Range::Current;
        else if (selection->isChecked()) o.range = WriteOutputOptions::Range::Selection;
        else if (some->isChecked()) {
            o.range = WriteOutputOptions::Range::Pages;
            o.pages = text->text();
        }
        const PrinterChoice choice = printerChoice(printer);
        o.toFile = choice.toFile;
        o.printer = choice.printer;
        o.copies = copies->value();
        o.collate = collate->isChecked();
        o.sides = static_cast<WriteOutputOptions::Sides>(sides->currentData().toInt());
        o.reverse = reverse->isChecked();
        o.duplex = sidesDuplex(duplex);
        o.byHand = sidesByHand(duplex);
        o.perSheet = perSheet->currentData().toInt();
        o.scaleTo = scaleTo->currentData().toSizeF();
        o.grayscale = gray->isChecked();
        o.turn = PrintTurn(orientation->currentData().toInt());
        o.openAfter = openPdf->isChecked();
        o.markup = markup->currentData().toInt() != 0;
        o.markupList = markup->currentData().toInt() == write::kMarkupList;
        o.hidden = hiddenText->isChecked();
        o.background = background->isChecked();
        o.fieldCodes = fieldCodes->isChecked();
        o.drawings = drawings->isChecked();
        o.docProperties = docProperties->isChecked();
        return o;
    };
    auto page = std::make_shared<int>(0);
    // The words, the arrows, and the Print button for what is chosen; the pages it covers.
    auto covered = [=]() {
        showMargins();
        // (the selection can be printed only while there is one)
        const bool hasSelection = view->cursor().hasSelection() && view->cursor().document() == m_win->document()->story();
        selection->setEnabled(hasSelection);
        if (!hasSelection && selection->isChecked()) all->setChecked(true);
        const QVector<int> pages = m_win->outputPages(options());
        text->setEnabled(some->isChecked());
        const bool bad = some->isChecked() && pages.isEmpty();
        text->setStyleSheet(bad && !text->text().isEmpty() ? QStringLiteral("QLineEdit { border: 1px solid #c42b1c; }") : QString());
        *page = std::clamp(*page, 0, std::max(0, int(pages.size()) - 1));
        const int shownAtOnce = across->currentData().toInt();
        *page -= *page % shownAtOnce;   // (the pages shown together start on a multiple of how many there are)
        const int total = selection->isChecked() ? int(pages.size()) : m_win->outputPageCount(options());
        const int lastShown = std::min(int(pages.size()) - 1, *page + shownAtOnce - 1);
        pageLabel->setText(bad ? tr("Enter page numbers, such as 1-3, 5.") : pages.isEmpty() ? tr("There are no pages to print.")
                           : lastShown > *page ? tr("Pages %1-%2 of %3").arg(pages[*page] + 1).arg(pages[lastShown] + 1).arg(total) : tr("Page %1 of %2").arg(pages[*page] + 1).arg(total));
        previous->setEnabled(*page > 0);
        next->setEnabled(*page + shownAtOnce < pages.size());
        printBtn->setEnabled(!pages.isEmpty());
        collate->setEnabled(copies->value() > 1);
        // (a file has no sides; by hand, the pages of each side are chosen by the program)
        const PrinterChoice chosen = printerChoice(printer);
        const bool toFile = chosen.toFile;
        updateSidesBox(duplex, chosen.printer, toFile);
        updatePrinterPropertiesButton(properties, printer);
        openPdf->setVisible(toFile);
        const bool hand = sidesByHand(duplex);
        sides->setEnabled(!hand);
        reverse->setEnabled(!hand);
        envelopeNote->setVisible(m_win->outputLeavesEnvelopeUnturned(options()));
        // The paper of the page shown; where the sections of the document set others for the pages to print, that is said.
        if (pages.isEmpty()) {
            paper->clear();
            paperNote->hide();
        } else {
            const QSizeF shown = m_win->outputPageSize(options(), pages[*page]);
            bool differ = false;
            for (int index : pages) {
                const QSizeF size = m_win->outputPageSize(options(), index);
                differ |= std::abs(size.width() - shown.width()) > 1 || std::abs(size.height() - shown.height()) > 1;
            }
            paper->setText(write::paperDescription(shown));
            paperNote->setText(differ ? tr(" (the document's sections set other paper for some pages)").trimmed() : QString());
            paperNote->setVisible(differ);
        }
        return pages;
    };
    auto paint = [=]() {
        const QVector<int> pages = covered();
        if (pages.isEmpty()) {
            preview->clear();
            return;
        }
        const qreal dpr = preview->devicePixelRatioF();
        const int shownAtOnce = across->currentData().toInt();
        const int cols = shownAtOnce == 1 ? 1 : 2, rows = shownAtOnce == 4 ? 2 : 1;
        const double zoomBy = zoomFactor(zoom);
        // (what fits is worked out from the scroll area's window, which the picture never changes)
        const int availWidth = std::max(280, scroll->viewport()->width() - 4);
        const int availHeight = std::max(280, scroll->viewport()->height() - 4);
        const QSizeF first = m_win->outputPageSize(options(), pages[*page]);
        const double scale = std::min((availWidth / cols - 16) / first.width(), (availHeight / rows - 18) / first.height()) * zoomBy;
        if (scale <= 0) return;
        QVector<QPixmap> tiles;
        QSize cell;
        for (int k = 0; k < shownAtOnce && *page + k < pages.size(); ++k) {
            const QSizeF paper = m_win->outputPageSize(options(), pages[*page + k]);
            const int widthPx = std::max(1, int(std::lround(paper.width() * scale * dpr)));
            QImage img = m_win->outputPageImage(options(), pages[*page + k], widthPx);
            if (img.isNull()) continue;
            img.setDevicePixelRatio(dpr);
            tiles << paperPixmap(img, QSize(int(std::ceil(paper.width() * scale)) + 16, int(std::ceil(paper.height() * scale)) + 18), dpr);
            cell = cell.expandedTo(tiles.last().deviceIndependentSize().toSize());
        }
        if (tiles.isEmpty()) {
            preview->clear();
            return;
        }
        if (tiles.size() == 1) {
            preview->setPixmap(tiles.first());
            return;
        }
        QPixmap sheet(QSize(cell.width() * cols, cell.height() * rows) * dpr);
        sheet.setDevicePixelRatio(dpr);
        sheet.fill(Qt::transparent);
        QPainter painter(&sheet);
        for (int k = 0; k < tiles.size(); ++k) {
            const QSizeF size = tiles[k].deviceIndependentSize();
            painter.drawPixmap(QPointF((k % cols) * cell.width() + (cell.width() - size.width()) / 2, (k / cols) * cell.height() + (cell.height() - size.height()) / 2), tiles[k]);
        }
        painter.end();
        preview->setPixmap(sheet);
    };
    auto restart = [=]() {
        *page = 0;
        paint();
    };
    connect(group, &QButtonGroup::buttonToggled, w, [=] { restart(); });
    connect(text, &QLineEdit::textChanged, w, [=] {
        // Typing a range is choosing one.
        if (!some->isChecked()) some->setChecked(true);
        restart();
    });
    connect(copies, &QSpinBox::valueChanged, w, [=] { covered(); });
    connect(printer, &QComboBox::currentIndexChanged, w, [=] { restart(); });
    connect(sides, &QComboBox::currentIndexChanged, w, [=] { restart(); });
    connect(reverse, &QCheckBox::toggled, w, [=] { restart(); });
    connect(gray, &QCheckBox::toggled, w, [=] { paint(); });
    connect(markup, &QComboBox::currentIndexChanged, w, [=] {
        if (markup->currentData().toInt() == write::kMarkupList) Settings::get().setValue(write::printMarkupKey(), write::kMarkupList);
        else Settings::get().setValue(write::printMarkupKey(), markup->currentData().toInt() != 0);
        paint();
    });
    connect(hiddenText, &QCheckBox::toggled, w, [=] {
        Settings::get().setValue(write::printHiddenKey(), hiddenText->isChecked());
        paint();
    });
    connect(background, &QCheckBox::toggled, w, [=] {
        Settings::get().setValue(write::printBackgroundKey(), background->isChecked());
        paint();
    });
    connect(fieldCodes, &QCheckBox::toggled, w, [=] {
        Settings::get().setValue(write::printFieldCodesKey(), fieldCodes->isChecked());
        restart();   // (the pages are counted again: the codes lay out longer than the results)
    });
    connect(drawings, &QCheckBox::toggled, w, [=] {
        Settings::get().setValue(write::printDrawingsKey(), drawings->isChecked());
        paint();
    });
    connect(docProperties, &QCheckBox::toggled, w, [=] {
        Settings::get().setValue(write::printDocPropertiesKey(), docProperties->isChecked());
        restart();   // (the pages are counted again: one more comes after the last)
    });
    connect(orientation, &QComboBox::currentIndexChanged, w, [=] { paint(); });
    // (the sheet's layout decides whether an envelope is turned for its feed: the preview and the note follow it)
    connect(perSheet, &QComboBox::currentIndexChanged, w, [=] { paint(); });
    connect(scaleTo, &QComboBox::currentIndexChanged, w, [=] { paint(); });
    connect(shrink, &QPushButton::clicked, w, [=] {
        m_win->shrinkByOnePage();
        restart();
    });
    // The margins are the document's own, the same setting as Page Setup: a choice is made through the window's command for it (one step of the history), and the page is counted
    // and drawn again with the text laid out afresh. Custom opens Page Setup itself.
    connect(margins, &QComboBox::activated, w, [=](int at) {
        const QString what = margins->itemData(at).toString();
        if (what.isEmpty()) return;
        if (what == QLatin1String("different")) {   // (the state the sections are in, not a choice)
            showMargins();
            return;
        }
        m_win->setMargins(what);
        showMargins();
        restart();
    });
    // The system's print window, on the printer the job is printed on, so that what is chosen there is kept; what the page also has comes back to it.
    connect(properties, &QPushButton::clicked, this, [=] {
        PrinterControls controls;
        controls.printer = printer;
        controls.copies = copies;
        controls.collate = collate;
        controls.gray = gray;
        controls.scaleTo = scaleTo;
        controls.turn = orientation;
        showPrinterProperties(this, m_win->printer(), controls);
    });
    connect(duplex, &QComboBox::currentIndexChanged, w, [=] {
        Settings::get().setValue(QStringLiteral("print/sides"), sidesWanted(duplex));
        restart();
    });
    connect(previous, &QToolButton::clicked, w, [=] { *page -= across->currentData().toInt(); paint(); });
    connect(next, &QToolButton::clicked, w, [=] { *page += across->currentData().toInt(); paint(); });
    connect(across, &QComboBox::currentIndexChanged, w, [=] { paint(); });
    connect(zoom, &QComboBox::currentIndexChanged, w, [=] { paint(); });
    connect(printBtn, &QPushButton::clicked, this, [=] {
        if (m_win->printOutput(options())) Q_EMIT closeRequested();
    });
    covered();
    // The preview is drawn once the page has its size, and again when that changes.
    auto *redraw = new QTimer(w);
    redraw->setSingleShot(true);
    redraw->setInterval(30);
    connect(redraw, &QTimer::timeout, w, paint);
    preview->resized = [redraw] { redraw->start(); };
    QTimer::singleShot(0, w, paint);
    return w;
}

// ---------------- Export ----------------
QWidget *WriteFileScreen::buildExport()
{
    auto *w = new QWidget();
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(40, 30, 40, 30);
    v->addWidget(heading(tr("Export"), w));
    v->setSpacing(10);
    auto *b = new ActionCard(QStringLiteral("file-output"), tr("Export to PDF"), tr("The pages, or the ones you choose, as a PDF that looks the same everywhere."), w);
    connect(b, &QAbstractButton::clicked, this, [this] {
        if (m_win->exportPdfAsk()) Q_EMIT closeRequested();
    });
    v->addWidget(b);
    auto *t = new ActionCard(QStringLiteral("file-text"), tr("Save as Plain Text"), tr("Only the words, in a .txt file. You choose how the characters and line ends are written."), w);
    t->setObjectName(QStringLiteral("exportText"));
    connect(t, &QAbstractButton::clicked, this, [this] {
        if (m_win->exportTextAsk()) Q_EMIT closeRequested();
    });
    v->addWidget(t);
    auto *web = new ActionCard(QStringLiteral("file-text"), tr("Save as Web Page"), tr("One .html file with the words, the looks, and the pictures in it, to open in any web browser."), w);
    web->setObjectName(QStringLiteral("exportWeb"));
    connect(web, &QAbstractButton::clicked, this, [this] {
        if (m_win->exportWebAsk(true)) Q_EMIT closeRequested();
    });
    v->addWidget(web);
    auto *filtered = new ActionCard(QStringLiteral("file-text"), tr("Save as Filtered Web Page"), tr("A small .html file with only the structure: headings, lists, tables, links, and pictures. You choose the looks later."), w);
    filtered->setObjectName(QStringLiteral("exportWebFiltered"));
    connect(filtered, &QAbstractButton::clicked, this, [this] {
        if (m_win->exportWebAsk(false)) Q_EMIT closeRequested();
    });
    v->addWidget(filtered);
    auto *book = new ActionCard(QStringLiteral("book-open"), tr("Save as E-book (EPUB)"), tr("A book for e-readers and stores, with a chapter at each Heading 1, the contents, and the notes at the end of each chapter."), w);
    book->setObjectName(QStringLiteral("exportEpub"));
    connect(book, &QAbstractButton::clicked, this, [this] {
        if (m_win->exportEpubAsk()) Q_EMIT closeRequested();
    });
    v->addWidget(book);
    // A message as a file, for an email program: nothing is sent through an account.
    auto *mail = new ActionCard(QStringLiteral("mail"), tr("Make an Email"), tr("A message file with the document, a PDF, or the pages in it. Open it in your email program, add who it is for, and send it."), w);
    mail->setObjectName(QStringLiteral("exportEmail"));
    connect(mail, &QAbstractButton::clicked, this, [this] {
        if (m_win->exportEmailAsk()) Q_EMIT closeRequested();
    });
    v->addWidget(mail);
    // Pack and Go: the file with its fonts and linked files (libs/shell/app/packandgo.h).
    addPackAndGoCards(v, w, [this](bool toFolder) {
        if (m_win->packAndGo(toFolder)) Q_EMIT closeRequested();
    });
    v->addStretch(1);
    return w;
}

// ---------------- About ----------------
QWidget *WriteFileScreen::buildAbout()
{
    AboutHost host;
    host.tagline = tr("Free, open-source documents for Windows, macOS, and Linux. This is a Preview.");
    host.nameNote = tr("Saved as the name on your comments and tracked changes, and as who last changed a document.");
    // The translation service JeffWrite's Translate opens.
    host.extras = {{QStringLiteral("LibreTranslate"), QStringLiteral("https://libretranslate.com/"),
                    QCoreApplication::translate("jp::Backstage", "Translate (opens in your browser)"), QStringLiteral("AGPL-3.0"),
                    QStringLiteral("https://www.gnu.org/licenses/agpl-3.0.html")}};
    return buildAboutPage(nullptr, this, host);
}

} // namespace jp
