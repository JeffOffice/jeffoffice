// The Color, Grayscale, and Black and White views, and how each object is shown in the last two.
#include "deckhelpers.h"
#include "app/deckwindow.h"
#include "app/ribbon.h"
#include "app/theme.h"
#include "../withdialog.h"
#include "core/bwmode.h"
#include "core/chartobject.h"
#include "sheet/chartedit.h"
#include "io/deckoutput.h"
#include "io/presentationfile.h"
#include "render/renderer.h"
#include <QPainter>
#include <QTemporaryDir>
#include <QTextCursor>

using namespace jp;

namespace {

const QColor kRed(200, 40, 40);
const QColor kBlue(40, 40, 200);

// The gray of a color as Qt's own conversion to grays gives it (what printing in gray has always used: the weights are Qt's, so the table below is written from this).
int grayOf(const QColor &c)
{
    QImage one(1, 1, QImage::Format_RGB32);
    one.fill(c);
    return qGray(one.convertToFormat(QImage::Format_Grayscale8).pixel(0, 0));
}

// What the standard's meaning gives for ink of gray `g` (kind 0 a fill, 1 a line, 2 text), written out by hand: the gray in Gray view; in Black and White view that gray is then black below the middle,
// else white. A page that shows nothing is white (255).
int expectedGray(BwMode mode, ColorView view, int kind, int g)
{
    int v = g;
    switch (mode) {
    case BwMode::Auto: case BwMode::Gray: case BwMode::Color: break;
    case BwMode::LightGray: v = 255 - (255 - g) / 2; break;
    case BwMode::InverseGray: v = 255 - g; break;
    case BwMode::GrayWhite: v = kind == 0 ? 255 : g; break;
    case BwMode::BlackGray: v = kind == 0 ? g : 0; break;
    case BwMode::BlackWhite: v = kind == 0 ? 255 : 0; break;
    case BwMode::Black: v = 0; break;
    case BwMode::White: v = 255; break;
    case BwMode::Hidden: return 255;
    }
    return view == ColorView::BlackWhite ? (v < 128 ? 0 : 255) : v;
}

const BwMode kModes[] = {BwMode::Auto, BwMode::Gray, BwMode::LightGray, BwMode::InverseGray, BwMode::GrayWhite, BwMode::BlackGray, BwMode::BlackWhite, BwMode::Black, BwMode::White, BwMode::Hidden};

ItemPtr shape(const QRectF &r, const Fill &fill, const Stroke &stroke)
{
    auto s = std::make_shared<ShapeItem>();
    s->shape = QStringLiteral("rect");
    s->rect = r;
    s->fill = fill;
    s->stroke = stroke;
    return s;
}

// A page with three objects far apart: a red flat fill, a thick blue outline, and a box of one big red letter. (Each probe looks at its own object only.)
std::unique_ptr<Document> inkDeck(const QStringList &modes = {})
{
    auto d = showDeck(1);
    Page &page = *d->pages[0];
    page.items.clear();
    deck::setSlideBackground(page, Qt::white);
    page.showMasterItems = false;
    page.items.push_back(shape(QRectF(40, 40, 200, 120), Fill::solid(ColorRef::rgb(kRed)), Stroke::none()));
    page.items.push_back(shape(QRectF(340, 40, 200, 120), Fill::none(), Stroke::line(ColorRef::rgb(kBlue), 24)));
    auto t = std::make_shared<TextItem>();
    t->rect = QRectF(640, 20, 280, 200);
    t->insets = QMarginsF(0, 0, 0, 0);
    t->storyId = d->createStory(QStringLiteral("I"));
    QTextCursor c(d->storyDoc(t->storyId));
    c.select(QTextCursor::Document);
    QTextCharFormat f;
    f.setForeground(kRed);
    f.setFontPointSize(180);
    c.mergeCharFormat(f);
    page.items.push_back(t);
    Q_UNUSED(modes);
    return d;
}

QImage render(Document &d, ColorView view)
{
    LayoutCache cache;
    PaintContext ctx;
    ctx.doc = &d;
    ctx.cache = &cache;
    ctx.opt.output = true;
    ctx.opt.colorView = view;
    return Renderer::renderToImage(ctx, 0, 1.0, false);
}

bool isGray(QRgb c) { return qRed(c) == qGreen(c) && qGreen(c) == qBlue(c); }

// The gray the page shows in `area`: the value of the single flat color there (-1: not one flat color).
int flatGray(const QImage &img, const QRect &area)
{
    const QRgb first = img.pixel(area.center());
    return isGray(first) && img.pixel(area.topLeft()) == first && img.pixel(area.bottomRight()) == first ? qGray(first) : -1;
}

// What the text box shows: every pixel in it is a gray, and `want` is among them (white: nothing is drawn but the page).
bool textShows(const QImage &img, const QRect &area, int want)
{
    bool found = false, allGray = true, anyInk = false;
    for (int y = area.top(); y <= area.bottom(); ++y)
        for (int x = area.left(); x <= area.right(); ++x) {
            const QRgb c = img.pixel(x, y);
            allGray = allGray && isGray(c);
            anyInk = anyInk || qGray(c) != 255;
            found = found || (isGray(c) && qGray(c) == want);
        }
    return allGray && (want == 255 ? !anyInk : found);
}

bool onlyBlackAndWhite(const QImage &img, const QRect &area)
{
    for (int y = area.top(); y <= area.bottom(); ++y)
        for (int x = area.left(); x <= area.right(); ++x) {
            const QRgb c = img.pixel(x, y);
            if (c != qRgb(0, 0, 0) && c != qRgb(255, 255, 255)) return false;
        }
    return true;
}

// The mode of the object with this id as the presentation has it now (Undo and Redo put back objects of their own, so the ones that were added are no longer the ones there).
BwMode modeOf(Editor *ed, const QString &id)
{
    BwMode found = BwMode::Hidden;
    int seen = 0;
    ed->doc()->forEachItem([&](Item *it, int, const QString &) { if (it->id == id) { found = it->bwMode; ++seen; } });
    return seen == 1 ? found : BwMode(-1);
}

const QRect kFillBox(60, 60, 160, 80), kLineBox(330, 30, 30, 140), kTextBox(640, 20, 280, 200);

} // namespace

class DeckColorViewTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }

    // Every mode on every kind of ink, in both views, equals what the standard's meaning gives; color view leaves the page as it is.
    void eachModeDrawsEachInkAsTheStandardSays()
    {
        auto d = inkDeck();
        Page &page = *d->pages[0];
        const QImage color = render(*d, ColorView::Color);
        QCOMPARE(QColor(color.pixel(kFillBox.center())), kRed);
        QCOMPARE(QColor(color.pixel(QPoint(335, 100))), kBlue);
        const int gFill = grayOf(kRed), gLine = grayOf(kBlue), gText = grayOf(kRed);
        QVERIFY(gFill > 0 && gFill < 255 && gLine > 0 && gLine < 255 && gFill != gLine);
        for (BwMode mode : kModes) {
            for (auto &it : page.items) it->bwMode = mode;
            for (ColorView view : {ColorView::Gray, ColorView::BlackWhite}) {
                const QImage img = render(*d, view);
                const QString what = QStringLiteral("%1 in view %2").arg(bwModeName(mode)).arg(int(view));
                const int fill = flatGray(img, kFillBox), line = flatGray(img, QRect(333, 60, 4, 80));
                QVERIFY2(fill == expectedGray(mode, view, 0, gFill), qPrintable(what + QStringLiteral(": fill %1").arg(fill)));
                QVERIFY2(line == expectedGray(mode, view, 1, gLine), qPrintable(what + QStringLiteral(": line %1").arg(line)));
                QVERIFY2(textShows(img, kTextBox, expectedGray(mode, view, 2, gText)), qPrintable(what + QStringLiteral(": text")));
                if (view == ColorView::BlackWhite) QVERIFY2(onlyBlackAndWhite(img, QRect(0, 0, 960, 240)), qPrintable(what + QStringLiteral(": a gray in black and white")));
            }
        }
    }

    // The color view makes no conversion at all (an object with a mode is drawn as it is), and a mode of Color keeps color in the other views.
    void colorViewConvertsNothing()
    {
        auto d = inkDeck();
        for (auto &it : d->pages[0]->items) it->bwMode = BwMode::Black;
        const qint64 before = convertedInkImages();
        const QImage color = render(*d, ColorView::Color);
        QCOMPARE(convertedInkImages(), before);
        QCOMPARE(QColor(color.pixel(kFillBox.center())), kRed);
        render(*d, ColorView::Gray);
        QVERIFY(convertedInkImages() > before);
        for (auto &it : d->pages[0]->items) it->bwMode = BwMode::Color;
        const qint64 mid = convertedInkImages();
        const QImage kept = render(*d, ColorView::BlackWhite);
        QCOMPARE(convertedInkImages(), mid + 1);   // (the background alone: objects with the mode Color are drawn as they are)
        QCOMPARE(QColor(kept.pixel(kFillBox.center())), kRed);
    }

    // A group's choice shows in what is in it that has none of its own; the slide's background is made gray too.
    void aGroupAndTheBackgroundFollowTheView()
    {
        auto d = inkDeck();
        Page &page = *d->pages[0];
        auto group = std::make_shared<GroupItem>();
        group->children = {page.items[0]};
        group->syncRect();
        page.items[0] = group;
        group->bwMode = BwMode::White;
        QCOMPARE(flatGray(render(*d, ColorView::Gray), kFillBox), 255);
        group->children[0]->bwMode = BwMode::Black;
        QCOMPARE(flatGray(render(*d, ColorView::Gray), kFillBox), 0);
        group->bwMode = BwMode::Hidden;
        QCOMPARE(flatGray(render(*d, ColorView::Gray), kFillBox), 255);
        deck::setSlideBackground(page, QColor(40, 40, 200));   // gray 65
        const QImage dark = render(*d, ColorView::Gray);
        QCOMPARE(flatGray(dark, QRect(700, 400, 20, 20)), grayOf(QColor(40, 40, 200)));
        QCOMPARE(flatGray(render(*d, ColorView::BlackWhite), QRect(700, 400, 20, 20)), 0);
        QCOMPARE(QColor(render(*d, ColorView::Color).pixel(710, 410)), QColor(40, 40, 200));
    }

    // The slide list and the Slide Sorter follow the view: their thumbnails of a red slide are red in color and gray in the others, with no change to the presentation.
    void theThumbnailsFollowTheView()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        Editor *ed = w.editor();
        auto &items = ed->doc()->pages[0]->items;
        items.clear();
        deck::setSlideBackground(*ed->doc()->pages[0], Qt::white);
        ed->doc()->pages[0]->showMasterItems = false;
        const QSizeF page = ed->doc()->pageSize();
        ed->addItem(shape(QRectF(0, 0, page.width(), page.height()), Fill::solid(ColorRef::rgb(kRed)), Stroke::none()), false);
        ed->markSaved();
        auto listColor = [&] {
            const QImage thumb = w.slidesPane()->item(0)->icon().pixmap(w.slidesPane()->iconSize()).toImage();
            return QColor(thumb.pixel(thumb.width() / 2, thumb.height() / 2));
        };
        auto sorterColor = [&] {
            const QRect r = w.slideSorter()->thumbnailRect(0);
            return QColor(w.slideSorter()->viewport()->grab().toImage().pixel(r.center()));
        };
        QTRY_COMPARE(listColor(), kRed);
        w.act("view.gray")->trigger();
        QTRY_COMPARE(listColor().red(), grayOf(kRed));
        QCOMPARE(listColor().blue(), grayOf(kRed));
        w.act("view.color")->trigger();
        QTRY_COMPARE(listColor(), kRed);
        w.act("view.sorter")->trigger();
        QTRY_VERIFY(w.slideSorter()->renderedCount() >= 1);
        QTRY_COMPARE(sorterColor(), kRed);
        w.act("view.gray")->trigger();
        QTRY_COMPARE(sorterColor().red(), grayOf(kRed));
        QCOMPARE(sorterColor().green(), grayOf(kRed));
        w.act("view.blackWhite")->trigger();
        QTRY_COMPARE(sorterColor().red(), 0);
        w.act("view.color")->trigger();
        QTRY_COMPARE(sorterColor(), kRed);
        QVERIFY(!ed->isModified());
    }

    // A value in a file that is none of the standard's is automatic; the names are the standard's.
    void aValueThatIsNotKnownIsAutomatic()
    {
        for (const char *bad : {"", "bogus", "GRAY", "gray ", "0", "ltgray"}) QCOMPARE(bwModeFromName(QString::fromLatin1(bad)), BwMode::Auto);
        for (int i = 0; i < kBwModeCount; ++i) QCOMPARE(bwModeFromName(bwModeName(BwMode(i))), BwMode(i));
        QCOMPARE(bwModeName(BwMode::Auto), QStringLiteral("auto"));
        QCOMPARE(bwModeName(BwMode::LightGray), QStringLiteral("ltGray"));
        QCOMPARE(bwModeName(BwMode::Hidden), QStringLiteral("hidden"));
    }

    // Printing in gray or black and white is the same drawing: a deck with no modes prints as before (the page drawn in color, then turned to grays or thresholded), and the
    // modes are honored in print.
    void printUsesTheModes()
    {
        auto d = inkDeck();
        LayoutCache cache;
        const QSizeF paper(960, 540);
        auto printed = [&](bool bw) {
            deck::OutputOptions o;
            o.grayscale = true;
            o.blackAndWhite = bw;
            QImage img(paper.toSize(), QImage::Format_RGB32);
            img.fill(Qt::white);
            QPainter p(&img);
            deck::paintOutputPage(&p, *d, &cache, o, 0, paper);
            p.end();
            return img;
        };
        // (before: the whole page in color, converted)
        deck::OutputOptions plain;
        QImage was(paper.toSize(), QImage::Format_RGB32);
        was.fill(Qt::white);
        {
            QPainter p(&was);
            p.setRenderHint(QPainter::Antialiasing);
            deck::paintOutputPage(&p, *d, &cache, plain, 0, paper);
        }
        const QImage wasGray = was.convertToFormat(QImage::Format_Grayscale8).convertToFormat(QImage::Format_RGB32);
        const QImage wasBw = was.convertToFormat(QImage::Format_Grayscale8).convertToFormat(QImage::Format_Mono, Qt::ThresholdDither | Qt::AvoidDither).convertToFormat(QImage::Format_RGB32);
        for (bool bw : {false, true}) {
            const QImage now = printed(bw), &then = bw ? wasBw : wasGray;
            int off = 0, worst = 0;
            for (int y = 0; y < now.height(); ++y)
                for (int x = 0; x < now.width(); ++x) {
                    const int diff = std::abs(qGray(now.pixel(x, y)) - qGray(then.pixel(x, y)));
                    worst = std::max(worst, diff);
                    off += diff > 4;
                }
            // (only the soft edge of a letter may differ, by a few levels; flat areas are the same)
            QVERIFY2(off < 400, qPrintable(QStringLiteral("%1 points differ (black and white %2)").arg(off).arg(bw)));
            if (!bw) QVERIFY2(worst <= 24, qPrintable(QString::number(worst)));   // (the soft edge of a letter: drawn on its own and then turned to gray, it is not the same few levels)
        }
        for (auto &it : d->pages[0]->items) it->bwMode = BwMode::BlackWhite;
        const QImage black = printed(false);
        QCOMPARE(flatGray(black, kFillBox), 255);
        QVERIFY(textShows(black, kTextBox, 0));
        d->pages[0]->items[0]->bwMode = BwMode::Hidden;
        QCOMPARE(flatGray(printed(true), kFillBox), 255);
    }

    // The view belongs to the window and is no change to the presentation; the choices for the selected objects are one step of Undo, checked when all agree.
    void theViewIsTheWindowsAndTheChoiceIsOneStep()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        auto a = shape(QRectF(40, 40, 100, 60), Fill::solid(ColorRef::rgb(kRed)), Stroke::none());
        auto b = shape(QRectF(200, 40, 100, 60), Fill::solid(ColorRef::rgb(kBlue)), Stroke::none());
        ed->addItem(a, false);
        ed->addItem(b, false);
        ed->markSaved();
        DeckWindow other;
        QVERIFY(!ed->isModified());
        QVERIFY(w.act("view.color")->isChecked());
        w.act("view.gray")->trigger();
        QCOMPARE(ed->view.colorView, ColorView::Gray);
        QVERIFY(w.act("view.gray")->isChecked() && !w.act("view.color")->isChecked());
        QCOMPARE(other.editor()->view.colorView, ColorView::Color);
        QVERIFY2(!ed->isModified(), "the view marked the presentation changed");
        w.act("view.blackWhite")->trigger();
        QVERIFY(w.act("view.blackWhite")->isChecked() && !w.act("view.gray")->isChecked());
        QVERIFY(!ed->isModified());

        ed->select(QStringList{a->id, b->id});
        QVERIFY(w.act("view.bw.auto")->isChecked());
        w.act("view.bw.black")->trigger();
        QCOMPARE(modeOf(ed, a->id), BwMode::Black);
        QCOMPARE(modeOf(ed, b->id), BwMode::Black);
        QVERIFY(w.act("view.bw.black")->isChecked() && !w.act("view.bw.auto")->isChecked());
        QVERIFY(ed->isModified());
        ed->undo();
        QCOMPARE(modeOf(ed, a->id), BwMode::Auto);   // (one step for both objects)
        QCOMPARE(modeOf(ed, b->id), BwMode::Auto);
        QVERIFY(w.act("view.bw.auto")->isChecked());
        ed->redo();
        QCOMPARE(modeOf(ed, a->id), BwMode::Black);
        QCOMPARE(modeOf(ed, b->id), BwMode::Black);
        // Mixed: nothing is checked.
        ed->select(a->id);
        w.act("view.bw.white")->trigger();
        ed->select(QStringList{a->id, b->id});
        for (const char *id : {"view.bw.auto", "view.bw.black", "view.bw.white", "view.bw.gray"}) QVERIFY2(!w.act(id)->isChecked(), id);
        // Nothing selected: the choices are off.
        ed->select(QStringList());
        QVERIFY(!w.act("view.bw.black")->isEnabled());
        w.act("view.colorBack")->trigger();
        QCOMPARE(ed->view.colorView, ColorView::Color);
        QVERIFY(w.act("view.color")->isChecked());
    }

    // Saved in the presentation format and opened again through the window's own paths, the modes are kept; the other format says it does not keep them.
    void theModesSurviveSavingAndOpening()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("modes.pptx"));
        QStringList ids;
        {
            DeckWindow w;
            Editor *ed = w.editor();
            int n = 0;
            for (BwMode m : {BwMode::Gray, BwMode::LightGray, BwMode::InverseGray, BwMode::GrayWhite, BwMode::BlackGray, BwMode::BlackWhite, BwMode::Black, BwMode::White, BwMode::Hidden, BwMode::Color}) {
                auto s = shape(QRectF(20 + 30 * n, 40, 25, 25), Fill::solid(ColorRef::rgb(kRed)), Stroke::none());
                s->bwMode = m;
                s->name = QStringLiteral("shape %1").arg(n++);
                ed->addItem(s, false);
            }
            auto plain = shape(QRectF(20, 200, 25, 25), Fill::solid(ColorRef::rgb(kBlue)), Stroke::none());
            plain->name = QStringLiteral("plain");
            ed->addItem(plain, false);
            // (a table has its mode on the frame, a group on its properties)
            auto table = std::make_shared<TableItem>();
            table->rows = table->cols = 1;
            table->colW = {60};
            table->rowH = {30};
            table->cells.resize(1);
            table->rect = QRectF(20, 300, 60, 30);
            table->syncRect();
            table->name = QStringLiteral("table");
            table->bwMode = BwMode::Black;
            ed->addItem(table, false);
            auto kid = shape(QRectF(120, 300, 25, 25), Fill::solid(ColorRef::rgb(kBlue)), Stroke::none());
            kid->name = QStringLiteral("kid");
            auto group = std::make_shared<GroupItem>();
            group->children = {kid};
            group->name = QStringLiteral("group");
            group->bwMode = BwMode::InverseGray;
            group->syncRect();
            ed->addItem(group, false);
            QVERIFY(w.saveTo(path));
        }
        DeckWindow again;
        QVERIFY(again.openFile(path));
        QMap<QString, BwMode> got;
        again.editor()->doc()->forEachItem([&](Item *it, int page, const QString &) { if (page == 0 && (it->name.startsWith(QLatin1String("shape")) || it->name == QLatin1String("plain") || it->name == QLatin1String("table") || it->name == QLatin1String("group") || it->name == QLatin1String("kid"))) got.insert(it->name, it->bwMode); });
        const BwMode want[] = {BwMode::Gray, BwMode::LightGray, BwMode::InverseGray, BwMode::GrayWhite, BwMode::BlackGray, BwMode::BlackWhite, BwMode::Black, BwMode::White, BwMode::Hidden, BwMode::Color};
        QCOMPARE(int(got.size()), 14);
        QCOMPARE(got.value(QStringLiteral("table")), BwMode::Black);
        QCOMPARE(got.value(QStringLiteral("group")), BwMode::InverseGray);
        QCOMPARE(got.value(QStringLiteral("kid")), BwMode::Auto);
        for (int i = 0; i < 10; ++i) QCOMPARE(got.value(QStringLiteral("shape %1").arg(i)), want[i]);
        QCOMPARE(got.value(QStringLiteral("plain")), BwMode::Auto);
        QVERIFY(!again.editor()->isModified());

        // The open-document format has no place for them: a save says so, once, and only when a deck has one; and the deck's own file says so in no other case.
        QStringList told;
        QString err;
        QVERIFY2(deck::saveAnyPresentationFile(*again.editor()->doc(), dir.filePath(QStringLiteral("modes.odp")), &err, &told), qPrintable(err));
        int notes = 0;
        for (const QString &s : told) notes += s.contains(QLatin1String("Grayscale and Black and White views"));
        QCOMPARE(notes, 1);
        auto none = showDeck(1);
        told.clear();
        QVERIFY2(deck::saveAnyPresentationFile(*none, dir.filePath(QStringLiteral("none.odp")), &err, &told), qPrintable(err));
        for (const QString &s : told) QVERIFY2(!s.contains(QLatin1String("Grayscale and Black and White views")), qPrintable(s));

        // A chart's mode has no place in the saved chart: the presentation format says so, once for each chart that has one, and says nothing for one that has none.
        auto withChart = showDeck(1);
        withChart->pages[0]->items.push_back(jp::makeChartObject(*withChart, office::sheet::ChartForm::Pie, office::sheet::sampleChartData(), QRectF(10, 10, 120, 80)));
        auto chartNotes = [&](const QString &name) {
            QStringList list;
            QString e;
            if (!deck::saveAnyPresentationFile(*withChart, dir.filePath(name), &e, &list)) return -1;
            int n = 0;
            for (const QString &s : list) n += s.contains(QLatin1String("Grayscale and Black and White views"));
            return n;
        };
        QCOMPARE(chartNotes(QStringLiteral("chart0.pptx")), 0);
        withChart->pages[0]->items.back()->bwMode = BwMode::Gray;
        QCOMPARE(chartNotes(QStringLiteral("chart1.pptx")), 1);
    }

    // Pictures for looking at, when JO_SHOT_DIR names a folder: a slide of the file JO_SHOT_FILE (outside the repo) in color, gray, and black and white, and the window with the tab shown
    // in the light and the dark look.
    void picturesToLookAt()
    {
        if (qEnvironmentVariableIsEmpty("JO_SHOT_DIR")) QSKIP("JO_SHOT_DIR is not set");
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (!qEnvironmentVariableIsEmpty("JO_SHOT_FILE")) {
            QString err;
            auto d = deck::importAnyPresentationFile(qEnvironmentVariable("JO_SHOT_FILE"), &err);
            QVERIFY2(d, qPrintable(err));
            const int slide = qEnvironmentVariableIntValue("JO_SHOT_SLIDE");
            int own = 0;
            d->forEachItem([&](Item *it, int, const QString &) { own += it->bwMode != BwMode::Auto; });
            qWarning() << "items with a mode of their own in the file:" << own;
            for (auto [view, name] : {std::pair{ColorView::Color, "color"}, std::pair{ColorView::Gray, "gray"}, std::pair{ColorView::BlackWhite, "blackwhite"}}) {
                LayoutCache cache;
                PaintContext ctx;
                ctx.doc = d.get();
                ctx.cache = &cache;
                ctx.opt.output = true;
                ctx.opt.colorView = view;
                QVERIFY(Renderer::renderToImage(ctx, slide, 1000.0 / d->pageSize().width(), false).save(dir + QStringLiteral("/slide-%1.png").arg(QLatin1String(name))));
            }
        }
        for (int look : {1, 2}) {
            jp::applyUiTheme(look);
            DeckWindow w;
            w.resize(1440, 700);
            w.show();
            Editor *ed = w.editor();
            auto a = shape(QRectF(40, 40, 200, 120), Fill::solid(ColorRef::rgb(kRed)), Stroke::line(ColorRef::rgb(kBlue), 6));
            ed->addItem(a, false);
            w.act("view.gray")->trigger();
            ed->select(a->id);
            w.act("view.bw.light")->trigger();
            w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Grayscale")));
            QCoreApplication::processEvents();
            shotOf(&w, QStringLiteral("grayscale-tab-%1").arg(look == 1 ? QLatin1String("light") : QLatin1String("dark")));
        }
        jp::applyUiTheme(1);
    }
};

JP_TEST_CLASS(DeckColorViewTests)
#include "tst_deck_colorviews.moc"
