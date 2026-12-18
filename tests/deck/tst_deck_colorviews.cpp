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
#include "io/qtpdf.h"
#include "app/slideshow.h"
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

// What the standard's meaning gives for ink of gray `g` in the Grayscale view (kind 0 a fill, 1 a line, 2 text), written out by hand; a page that shows nothing is white (255).
int expectedGray(BwMode mode, int kind, int g)
{
    switch (mode) {
    case BwMode::Auto: case BwMode::Gray: case BwMode::Color: return g;
    case BwMode::LightGray: return 255 - (255 - g) / 2;
    case BwMode::InverseGray: return 255 - g;
    case BwMode::GrayWhite: return kind == 0 ? 255 : g;
    case BwMode::BlackGray: return kind == 0 ? g : 0;
    case BwMode::BlackWhite: return kind == 0 ? 255 : 0;
    case BwMode::Black: return 0;
    case BwMode::White: return 255;
    case BwMode::Hidden: return 255;
    }
    return -1;
}

// The Black and White view, the table the meanings and the rules come to, written out: for each of the ten choices (in the order of kModes) the tone (0 black, 255 white) of a fill, a
// line, and text, for a dark red fill, a dark blue line, and dark red text (all three darker than the middle gray) on a white page with no fill of the object's own under the line and
// the text. Rules: a fill is black below the middle gray and white from it (Inverse Gray swaps that; the three that name a white fill make it white; Black and White name their tone);
// a line and text are the tone opposite to what is behind them unless the choice names a tone (black for Gray with White Fill, Black with Gray Fill, Black with White Fill, and
// Black; white for White).
struct Tones { int fill, line, text; };
const Tones kBwTable[10] = {
    {0, 0, 0},       // Automatic
    {0, 0, 0},       // Gray
    {0, 0, 0},       // Light Gray (no lighter than the middle, so as Automatic)
    {255, 0, 0},     // Inverse Gray
    {255, 0, 0},     // Gray with White Fill
    {255, 0, 0},     // Black with Gray Fill (no gray: white, so black text can be read)
    {255, 0, 0},     // Black with White Fill
    {0, 0, 0},       // Black
    {255, 255, 255}, // White
    {255, 255, 255}, // Do Not Show (the page)
};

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


// A shape with text in it (one story, `pt` points, `color`).
ItemPtr shapeWithText(const QRectF &r, const Fill &fill, const Stroke &stroke, Document &d, const QString &text, double pt, const QColor &color)
{
    auto s = std::static_pointer_cast<ShapeItem>(shape(r, fill, stroke));
    s->storyId = d.createStory(text);
    QTextCursor cur(d.storyDoc(s->storyId));
    cur.select(QTextCursor::Document);
    QTextCharFormat f;
    f.setForeground(color);
    f.setFontPointSize(pt);
    cur.mergeCharFormat(f);
    return s;
}

ItemPtr textBox(const QRectF &r, Document &d, const QString &text, double pt, const QColor &color)
{
    auto t = std::make_shared<TextItem>();
    t->rect = r;
    t->insets = QMarginsF(0, 0, 0, 0);
    t->storyId = d.createStory(text);
    QTextCursor cur(d.storyDoc(t->storyId));
    cur.select(QTextCursor::Document);
    QTextCharFormat f;
    f.setForeground(color);
    f.setFontPointSize(pt);
    cur.mergeCharFormat(f);
    return t;
}

// Whether an area holds both a black and a white point (text can be read in it), and nothing but black and white.
bool readable(const QImage &img, const QRect &area)
{
    bool black = false, white = false;
    for (int y = area.top(); y <= area.bottom(); ++y)
        for (int x = area.left(); x <= area.right(); ++x) {
            const QRgb c = img.pixel(x, y);
            black = black || c == qRgb(0, 0, 0);
            white = white || c == qRgb(255, 255, 255);
        }
    return black && white;
}

// A page of a PDF as pixels on white.
QImage pdfPage(const QByteArray &bytes)
{
    const PdfDocument pdf(bytes);
    const QSize px = pdf.pageSize(0).toSize();
    QImage page(px, QImage::Format_RGB32);
    page.fill(Qt::white);
    QPainter on(&page);
    on.drawImage(0, 0, pdf.render(0, px));
    return page;
}

// The darkest gray in an area.
int darkest(const QImage &img, const QRect &area)
{
    int least = 255;
    for (int y = area.top(); y <= area.bottom(); ++y)
        for (int x = area.left(); x <= area.right(); ++x) least = std::min(least, qGray(img.pixel(x, y)));
    return least;
}

QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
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
        QVERIFY(gFill > 0 && gFill < 128 && gLine > 0 && gLine < 128 && gFill != gLine);
        int row = 0;
        for (BwMode mode : kModes) {
            for (auto &it : page.items) it->bwMode = mode;
            for (ColorView view : {ColorView::Gray, ColorView::BlackWhite}) {
                const QImage img = render(*d, view);
                const QString what = QStringLiteral("%1 in view %2").arg(bwModeName(mode)).arg(int(view));
                const int fill = flatGray(img, kFillBox), line = flatGray(img, QRect(333, 60, 4, 80));
                const bool gray = view == ColorView::Gray;
                QVERIFY2(fill == (gray ? expectedGray(mode, 0, gFill) : kBwTable[row].fill), qPrintable(what + QStringLiteral(": fill %1").arg(fill)));
                QVERIFY2(line == (gray ? expectedGray(mode, 1, gLine) : kBwTable[row].line), qPrintable(what + QStringLiteral(": line %1").arg(line)));
                QVERIFY2(textShows(img, kTextBox, gray ? expectedGray(mode, 2, gText) : kBwTable[row].text), qPrintable(what + QStringLiteral(": text")));
                if (view == ColorView::BlackWhite) QVERIFY2(onlyBlackAndWhite(img, QRect(0, 0, 960, 240)), qPrintable(what + QStringLiteral(": a gray in black and white")));
            }
            ++row;
        }
    }

    // Gray view, the choices Black and White, for an object WITH a fill (the cells written out): the fill is the named tone, and its text and the part of its outline over the fill are the
    // opposite tone (they would match the fill and cannot be seen; printing to a PDF flips the text only); the part of the outline off the fill, over the page, keeps the named tone. With no fill (the test above) they keep it.
    //   Black: fill 0, text 255, outline over the fill 255, outline over the page 0.   White: fill 255, text 0, outline over the fill 0, outline over the page 255 (the page is white).
    void blackAndWhiteInGrayKeepTheirTextAndOutlineVisibleOnTheirFill()
    {
        struct Cells { BwMode mode; int fill, text, lineOnFill, lineOnPage; };
        const Cells table[] = {{BwMode::Black, 0, 255, 255, 0}, {BwMode::White, 255, 0, 0, 255}};
        for (bool vector : {false, true})
            for (const Cells &c : table) {
                auto d = showDeck(1);
                Page &page = *d->pages[0];
                page.items.clear();
                deck::setSlideBackground(page, Qt::white);
                page.showMasterItems = false;
                auto s = shapeWithText(QRectF(100, 60, 300, 200), Fill::solid(ColorRef::rgb(kRed)), Stroke::line(ColorRef::rgb(kBlue), 24), *d, QStringLiteral("Ab"), 70, kRed);
                s->bwMode = c.mode;
                page.items.push_back(s);
                LayoutCache cache;
                PaintContext ctx;
                ctx.doc = d.get();
                ctx.cache = &cache;
                ctx.opt.output = true;
                ctx.opt.colorView = ColorView::Gray;
                ctx.opt.viewVector = vector;
                const QImage img = Renderer::renderToImage(ctx, 0, 1.0, false);
                const QString what = QStringLiteral("%1, vector %2").arg(bwModeName(c.mode)).arg(vector);
                QVERIFY2(flatGray(img, QRect(350, 80, 10, 10)) == c.fill, qPrintable(what + QStringLiteral(": fill")));
                QVERIFY2(flatGray(img, QRect(106, 140, 4, 40)) == (vector ? c.fill : c.lineOnFill), qPrintable(what + QStringLiteral(": outline over the fill")));
                QVERIFY2(flatGray(img, QRect(90, 140, 4, 40)) == c.lineOnPage, qPrintable(what + QStringLiteral(": outline over the page")));
                bool textFound = false;   // (the text's tone is on the page where the fill is the other one)
                for (int y = 90; y < 230; ++y)
                    for (int x = 130; x < 370; ++x) textFound = textFound || qGray(img.pixel(x, y)) == c.text;
                QVERIFY2(textFound, qPrintable(what + QStringLiteral(": text")));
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
        // (the standard's mode of a background is White unless the file says another: a dark slide is a white page in black and white; Automatic cuts it at the middle gray)
        QCOMPARE(page.bgBwMode, BwMode::White);
        QCOMPARE(flatGray(render(*d, ColorView::BlackWhite), QRect(700, 400, 20, 20)), 255);
        page.bgBwMode = BwMode::Auto;
        QCOMPARE(flatGray(render(*d, ColorView::BlackWhite), QRect(700, 400, 20, 20)), 0);
        page.bgBwMode = BwMode::Black;
        QCOMPARE(flatGray(render(*d, ColorView::Gray), QRect(700, 400, 20, 20)), 0);
        page.bgBwMode = BwMode::White;
        QCOMPARE(flatGray(render(*d, ColorView::Gray), QRect(700, 400, 20, 20)), grayOf(QColor(40, 40, 200)));   // (in grays, the default is no change)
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

    // Printing in gray or black and white is the same drawing: a deck with no modes prints as before (the page drawn in color, then turned to grays or thresholded).
    void printWithNoModeIsAsBefore()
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

    // The gray PDF the app makes keeps its page as vectors and its text as text when an object has a mode: the words can be copied out of it, the fonts are in it, no picture covers the
    // page, an object's mode changes that object's ink in it and nothing else's, and a deck with no mode makes the same PDF it always did.
    void printUsesTheModes()
    {
        auto build = [](bool modes) {
            auto d = showDeck(2);
            Page &page = *d->pages[0];
            page.items.clear();
            deck::setSlideBackground(page, Qt::white);
            page.showMasterItems = false;
            page.items.push_back(shape(QRectF(40, 40, 200, 120), Fill::solid(ColorRef::rgb(kRed)), Stroke::none()));
            page.items.push_back(shape(QRectF(300, 40, 200, 120), Fill::solid(ColorRef::rgb(kRed)), Stroke::none()));
            page.items.push_back(textBox(QRectF(40, 250, 420, 100), *d, QStringLiteral("Probe words stay text"), 40, kRed));
            page.items.push_back(textBox(QRectF(40, 380, 420, 100), *d, QStringLiteral("Second line stays too"), 40, kRed));
            if (modes) {
                page.items[0]->bwMode = BwMode::White;   // (a white fill)
                page.items[2]->bwMode = BwMode::Black;   // (black text)
            }
            return d;
        };
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto printTo = [&](const Document &d, const QString &name, bool gray) {
            deck::OutputOptions o;
            o.grayscale = gray;
            QString err;
            const QString path = dir.filePath(name);
            return deck::exportPdf(d, path, o, &err) ? readFile(path) : QByteArray();
        };
        auto with = build(true), without = build(false);
        const QByteArray modes = printTo(*with, QStringLiteral("modes.pdf"), true), none = printTo(*without, QStringLiteral("none.pdf"), true);
        QVERIFY(!modes.isEmpty() && !none.isEmpty());
        // (a) text as text, with its fonts; (c) no picture on the page, with a mode set or not
        QVERIFY2(PdfDocument(modes).text(0).simplified().contains(QStringLiteral("Probe words stay text")), "the words are not in the PDF as text");
        QVERIFY2(PdfDocument(modes).text(0).simplified().contains(QStringLiteral("Second line stays too")), "the words of an object with no mode are not in the PDF as text");
        QVERIFY2(modes.contains("/FontFile"), "no fonts in the PDF");
        QVERIFY2(!modes.contains("/Subtype /Image"), "a picture in the PDF");
        QVERIFY2(!none.contains("/Subtype /Image"), "a picture in the PDF of a deck with no mode");
        QCOMPARE(PdfDocument(modes).text(0).simplified(), PdfDocument(none).text(0).simplified());
        // (b) the mode changes that object's ink: a white fill and black text; the objects with no mode stay the gray of their color
        const QImage m = pdfPage(modes), n = pdfPage(none);
        const int gray = grayOf(kRed);
        QVERIFY2(qAbs(qGray(n.pixel(140, 100)) - gray) <= 12, qPrintable(QStringLiteral("%1 for %2").arg(qGray(n.pixel(140, 100))).arg(gray)));
        QVERIFY2(qGray(m.pixel(140, 100)) >= 250, "the fill of the object with a mode is not white");
        QVERIFY2(qAbs(qGray(m.pixel(400, 100)) - gray) <= 12, "the fill of an object with no mode changed");
        QVERIFY2(darkest(m, QRect(40, 250, 420, 100)) <= 12, "the text of the object with a mode is not black");
        QVERIFY(darkest(n, QRect(40, 250, 420, 100)) >= 50);
        QVERIFY2(darkest(m, QRect(40, 380, 420, 100)) >= 50, "the text of an object with no mode changed");
        // a deck with no mode in a gray PDF makes what it always made: no color, vector text, and the same content as the color deck's page without its colors
        QCOMPARE(PdfDocument(none).text(0).simplified(), PdfDocument(printTo(*without, QStringLiteral("color.pdf"), false)).text(0).simplified());
        // a page of a deck with a mode on a layout's object or the background is vector too
        with->pages[1]->bgBwMode = BwMode::Gray;
        const QByteArray other = printTo(*with, QStringLiteral("other.pdf"), true);
        QVERIFY(!other.contains("/Subtype /Image"));
    }

    // The mapping device keeps what the painter had: its clip, its transform, and what it paints on top of; and turns every kind of color to the mode's.
    void theMappingDeviceKeepsClipsAndTransforms()
    {
        QImage img(100, 100, QImage::Format_RGB32);
        img.fill(Qt::white);
        QPainter t(&img);
        t.setClipRect(QRect(0, 0, 50, 100));
        t.translate(10, 0);
        {
            InkMapDevice dev(&t, ColorView::Gray, BwMode::Black, InkKind::Fill, nullptr);
            QPainter ip(&dev);
            ip.setWorldTransform(t.worldTransform());
            ip.save();
            ip.setClipRect(QRect(0, 0, 30, 40));   // (in the painter's own coordinates, which start 10 in)
            ip.fillRect(QRect(-10, 0, 200, 100), kRed);
            ip.restore();
            QLinearGradient g(0, 0, 20, 0);
            g.setColorAt(0, kRed);
            g.setColorAt(1, kBlue);
            ip.fillRect(QRect(0, 60, 20, 20), QBrush(g));
        }
        t.end();
        QCOMPARE(QColor(img.pixel(20, 20)), QColor(Qt::black));   // (inside both clips)
        QCOMPARE(QColor(img.pixel(45, 20)), QColor(Qt::white));   // (outside the inner clip: 10 + 30 = 40)
        QCOMPARE(QColor(img.pixel(5, 20)), QColor(Qt::white));    // (the transform moved the inner clip, which starts at x = 10)
        QCOMPARE(QColor(img.pixel(20, 50)), QColor(Qt::white));   // (below the inner clip, which ends at y = 40)
        QCOMPARE(QColor(img.pixel(20, 70)), QColor(Qt::black));   // (the clip of the inner painter was put back: the gradient is black, with the outer clip held)
        QCOMPARE(QColor(img.pixel(60, 70)), QColor(Qt::white));   // (outside the outer clip)
    }

    // In Black and White nothing a person drew vanishes into what is behind it: light lines and light text, dark text on a dark fill, a gradient, the text of the choices that name a fill,
    // the cells of a table, and white text on a dark slide all stay readable.
    void blackAndWhiteLosesNothing()
    {
        auto d = showDeck(1);
        Page &page = *d->pages[0];
        page.items.clear();
        deck::setSlideBackground(page, Qt::white);
        page.showMasterItems = false;
        const QColor orange(240, 150, 50), yellow(255, 225, 0), dark(20, 20, 60), darkText(30, 30, 30);
        page.items.push_back(shape(QRectF(40, 40, 200, 100), Fill::none(), Stroke::line(ColorRef::rgb(orange), 12)));                       // 0: a light line
        page.items.push_back(textBox(QRectF(300, 30, 300, 100), *d, QStringLiteral("Aa"), 60, yellow));                                    // 1: light text on the page
        page.items.push_back(shapeWithText(QRectF(640, 30, 200, 120), Fill::gradient(ColorRef::rgb(QColor(245, 245, 245)), ColorRef::rgb(QColor(15, 15, 15))), Stroke::none(), *d, QStringLiteral("Hi"), 60, Qt::white));   // 2: a gradient
        page.items.push_back(shape(QRectF(40, 200, 200, 100), Fill::solid(ColorRef::rgb(dark)), Stroke::none()));                           // 3: a dark fill ...
        page.items.push_back(textBox(QRectF(50, 210, 180, 80), *d, QStringLiteral("Ab"), 50, darkText));                                  // 4: ... with dark text over it
        page.items.push_back(shapeWithText(QRectF(340, 200, 200, 100), Fill::solid(ColorRef::rgb(QColor(200, 100, 50))), Stroke::line(ColorRef::rgb(orange), 6), *d, QStringLiteral("Ab"), 50, Qt::white));   // 5: Black with Gray Fill
        page.items.push_back(shapeWithText(QRectF(640, 200, 200, 100), Fill::solid(ColorRef::rgb(QColor(200, 100, 50))), Stroke::line(ColorRef::rgb(orange), 6), *d, QStringLiteral("Ab"), 50, Qt::white));   // 6: Gray with White Fill
        page.items[5]->bwMode = BwMode::BlackGray;
        page.items[6]->bwMode = BwMode::GrayWhite;
        auto table = std::make_shared<TableItem>();
        table->rows = 1;
        table->cols = 2;
        table->colW = {150, 150};
        table->rowH = {80};
        table->cells.resize(2);
        table->cells[0].storyId = d->createStory(QStringLiteral("One"));
        table->cells[1].storyId = d->createStory(QStringLiteral("Two"));
        table->cells[0].fill = Fill::solid(ColorRef::rgb(QColor(200, 40, 40)));    // (dark in gray)
        table->cells[1].fill = Fill::solid(ColorRef::rgb(QColor(240, 200, 60)));   // (light in gray)
        for (auto &cell : table->cells) {
            QTextCursor cur(d->storyDoc(cell.storyId));
            cur.select(QTextCursor::Document);
            QTextCharFormat f;
            f.setForeground(QColor(60, 60, 60));
            f.setFontPointSize(40);
            cur.mergeCharFormat(f);
        }
        table->rect = QRectF(40, 340, 300, 80);
        table->syncRect();
        page.items.push_back(table);                                                                                                         // 7: a table
        for (ColorView view : {ColorView::Color}) Q_UNUSED(view);
        const QImage color = render(*d, ColorView::Color);
        QCOMPARE(QColor(color.pixel(36, 80)).red(), orange.red());   // (the line is the light orange there)
        const QImage bw = render(*d, ColorView::BlackWhite);
        QVERIFY2(onlyBlackAndWhite(bw, QRect(0, 0, 960, 540)), "a gray in black and white");
        QCOMPARE(flatGray(bw, QRect(36, 70, 8, 40)), 0);                                       // a light line is black on the page
        QVERIFY2(textShows(bw, QRect(300, 30, 300, 100), 0), "light text on the page vanished");
        // the gradient is one tone, and its text can be read
        const int tone = qGray(bw.pixel(650, 40));
        for (QPoint pt : {QPoint(830, 140), QPoint(845 - 15, 40), QPoint(650, 140)}) QCOMPARE(qGray(bw.pixel(pt)), tone);
        QVERIFY2(readable(bw, QRect(650, 40, 180, 100)), "the text of the gradient");
        QVERIFY2(readable(bw, QRect(50, 210, 180, 80)), "dark text on a dark fill");
        QVERIFY2(readable(bw, QRect(350, 210, 180, 80)), "Black with Gray Fill");
        QVERIFY2(readable(bw, QRect(650, 210, 180, 80)), "Gray with White Fill");
        QVERIFY2(readable(bw, QRect(40, 340, 150, 80)), "the first cell");
        QVERIFY2(readable(bw, QRect(190, 340, 150, 80)), "the second cell");
        // the same objects in the grays keep their grays (nothing here is changed by the rules of black and white)
        QVERIFY(!onlyBlackAndWhite(render(*d, ColorView::Gray), QRect(0, 0, 960, 540)));
        // white text on a dark slide, whose background is the standard's default (white in black and white): the text is black
        page.items.clear();
        deck::setSlideBackground(page, QColor(10, 10, 40));
        page.items.push_back(textBox(QRectF(100, 100, 400, 100), *d, QStringLiteral("Light on dark"), 50, Qt::white));
        const QImage slide = render(*d, ColorView::BlackWhite);
        QCOMPARE(flatGray(slide, QRect(700, 400, 20, 20)), 255);
        QVERIFY2(textShows(slide, QRect(100, 100, 400, 100), 0), "white text on a dark slide");
        page.bgBwMode = BwMode::Auto;   // (a dark page cut at the middle gray: white text on black)
        const QImage dark2 = render(*d, ColorView::BlackWhite);
        QCOMPARE(flatGray(dark2, QRect(700, 400, 20, 20)), 0);
        QVERIFY2(readable(dark2, QRect(100, 100, 400, 100)), "white text on a black page");
    }

    // A chart is a picture of flat areas, lines, and text: in Black and White its light series show as dot patterns where a cut at the middle gray would lose them.
    void aChartKeepsItsLightSeries()
    {
        auto d = showDeck(1);
        Page &page = *d->pages[0];
        page.items.clear();
        deck::setSlideBackground(page, Qt::white);
        page.showMasterItems = false;
        page.items.push_back(jp::makeChartObject(*d, office::sheet::ChartForm::Pie, office::sheet::sampleChartData(), QRectF(100, 50, 600, 400)));
        const QRect area(100, 50, 600, 400);
        const QImage color = render(*d, ColorView::Color), bw = render(*d, ColorView::BlackWhite);
        QVERIFY(onlyBlackAndWhite(bw, area));
        int cutBlack = 0, black = 0;
        for (int y = area.top(); y < area.bottom(); ++y)
            for (int x = area.left(); x < area.right(); ++x) {
                cutBlack += qGray(color.pixel(x, y)) < 128;
                black += bw.pixel(x, y) == qRgb(0, 0, 0);
            }
        QVERIFY2(cutBlack > 1000, "the chart is not drawn");
        QVERIFY2(black > cutBlack + cutBlack / 20, qPrintable(QStringLiteral("%1 black points, %2 where cut at the middle").arg(black).arg(cutBlack)));
    }

    // A picture that leaves the window is in color, whatever view the window is in: Save as Picture, the slides saved as pictures, the slide show, and the Presenter view (which draws
    // the show's own pictures). Only what the window itself draws (the slide, the slide list, the Slide Sorter) follows the view.
    void whatLeavesTheWindowIsInColor()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        Editor *ed = w.editor();
        ed->doc()->pages[0]->items.clear();
        deck::setSlideBackground(*ed->doc()->pages[0], Qt::white);
        ed->doc()->pages[0]->showMasterItems = false;
        auto box = shape(QRectF(100, 100, 300, 200), Fill::solid(ColorRef::rgb(kRed)), Stroke::none());
        ed->addItem(box, false);
        ed->markSaved();
        QString saveTo;
        w.setSavePathChooser([&](const QString &, const QString &) { return saveTo; });
        for (ColorView view : {ColorView::Gray, ColorView::BlackWhite}) {
            w.act(view == ColorView::Gray ? "view.gray" : "view.blackWhite")->trigger();
            ed->select(box->id);
            // Save as Picture, through the window's own command, and the editor's picture of the selection
            saveTo = dir.filePath(QStringLiteral("saved-%1.png").arg(int(view)));
            w.act("shape.saveAsPicture")->trigger();
            const QImage saved(saveTo);
            QVERIFY2(!saved.isNull(), "no picture saved");
            QCOMPARE(QColor(saved.pixel(saved.width() / 2, saved.height() / 2)), kRed);
            bool reduced = false;
            const QImage sel = ed->selectionPicture(1.0, &reduced);
            QCOMPARE(QColor(sel.pixel(sel.width() / 2, sel.height() / 2)), kRed);
            // the slides saved as pictures, the slide show, and the Presenter view's pictures
            const QImage slide = deck::slideImage(*ed->doc(), &ed->cache(), 0, 480);
            QCOMPARE(QColor(slide.pixel(slide.width() / 4, slide.height() / 3)), kRed);
            const QImage shown = renderSlideImage(ed->doc(), &ed->cache(), 0, QSize(480, 270), 1.0);
            QCOMPARE(QColor(shown.pixel(shown.width() / 4, shown.height() / 3)), kRed);
            // what the window itself draws follows the view
            QCOMPARE(ed->renderOptions().colorView, view);
        }
        w.act("view.color")->trigger();
        QVERIFY(!ed->isModified());
    }

    // The text of an object never goes under its outline unless it does in color (the order of a shape's drawing is fill, outline, text; a text box's is fill, text, outline): a page drawn
    // in the grays, each kind of ink on its own, differs from the color one turned to grays only at soft edges.
    void theDrawingOrderIsKept()
    {
        auto d = showDeck(1);
        Page &page = *d->pages[0];
        page.items.clear();
        deck::setSlideBackground(page, Qt::white);
        page.showMasterItems = false;
        // (a thick outline, and text so big it crosses it)
        page.items.push_back(shapeWithText(QRectF(60, 60, 220, 130), Fill::none(), Stroke::line(ColorRef::rgb(kBlue), 36), *d, QStringLiteral("II"), 170, kRed));
        auto tb = textBox(QRectF(400, 60, 220, 130), *d, QStringLiteral("II"), 170, kRed);
        static_cast<TextItem &>(*tb).stroke = Stroke::line(ColorRef::rgb(kBlue), 36);
        page.items.push_back(tb);
        // (a choice that leaves each gray as it is, but draws each kind of ink on its own: the picture is the one in color)
        for (auto &it : page.items) it->bwMode = BwMode::GrayWhite;
        const QImage color = render(*d, ColorView::Color).convertToFormat(QImage::Format_Grayscale8);
        const QImage gray = render(*d, ColorView::Gray).convertToFormat(QImage::Format_Grayscale8);
        int off = 0, overlap = 0;
        for (int y = 0; y < color.height(); ++y)
            for (int x = 0; x < color.width(); ++x) {
                off += std::abs(qGray(color.pixel(x, y)) - qGray(gray.pixel(x, y))) > 12;
                overlap += qGray(color.pixel(x, y)) == grayOf(kRed) && x > 42 && x < 298 && y > 42 && y < 208 && (x < 78 || x > 262 || y < 78 || y > 172);
            }
        QVERIFY2(overlap > 500, "the text does not cross the outline");
        QVERIFY2(off < 150, qPrintable(QStringLiteral("%1 points differ").arg(off)));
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

    // The mode of a slide's background is read and written (the standard says white when the file says nothing, so that is not written), through the window's own save and open, whether
    // or not the background was changed since the file was read.
    void aBackgroundsModeSurvivesSavingAndOpening()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (int i = 0; i < kBwModeCount; ++i) {
            const BwMode mode = BwMode(i);
            const QString path = dir.filePath(QStringLiteral("bg%1.pptx").arg(i));
            {
                DeckWindow w;
                deck::setSlideBackground(*w.editor()->doc()->pages[0], QColor(10, 10, 40));
                w.editor()->doc()->pages[0]->bgBwMode = mode;
                QVERIFY(w.saveTo(path));
            }
            DeckWindow again;
            QVERIFY(again.openFile(path));
            QCOMPARE(again.editor()->doc()->pages[0]->bgBwMode, mode);
            // (saved again with the background as it was read, then changed after reading)
            const QString second = dir.filePath(QStringLiteral("bg%1-again.pptx").arg(i));
            QVERIFY(again.saveTo(second));
            DeckWindow third;
            QVERIFY(third.openFile(second));
            QCOMPARE(third.editor()->doc()->pages[0]->bgBwMode, mode);
            third.editor()->doc()->pages[0]->bgBwMode = i == 0 ? BwMode::Black : BwMode::Auto;
            const QString changed = dir.filePath(QStringLiteral("bg%1-changed.pptx").arg(i));
            QVERIFY(third.saveTo(changed));
            DeckWindow last;
            QVERIFY(last.openFile(changed));
            QCOMPARE(last.editor()->doc()->pages[0]->bgBwMode, i == 0 ? BwMode::Black : BwMode::Auto);
        }
    }

    // A placeholder set to Automatic on purpose stays Automatic through saving and opening, where one that was never set takes its layout's mode again.
    void anExplicitAutomaticIsKept()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("auto.pptx"));
        QString setAuto, never;
        {
            DeckWindow w;
            Editor *ed = w.editor();
            for (const auto &m : ed->doc()->masters)
                for (const ItemPtr &it : m->items)
                    if (!deck::placeholderType(*it).isEmpty()) it->bwMode = BwMode::Gray;
            QStringList ph;
            for (const ItemPtr &it : ed->doc()->pages[0]->items)
                if (!deck::placeholderType(*it).isEmpty()) ph << it->id;
            QVERIFY2(ph.size() >= 2, "the first slide has two placeholders");
            setAuto = ph[0];
            never = ph[1];
            ed->select(setAuto);
            w.act("view.gray")->trigger();
            w.act("view.bw.auto")->trigger();   // (the person chose Automatic)
            QVERIFY(w.saveTo(path));
        }
        DeckWindow again;
        QVERIFY(again.openFile(path));
        BwMode a = BwMode::Hidden, n = BwMode::Hidden;
        bool aSet = false;
        QStringList names;
        again.editor()->doc()->forEachItem([&](Item *it, int page, const QString &) {
            if (page != 0 || deck::placeholderType(*it).isEmpty()) return;
            names << it->id;
        });
        // (ids are kept by the file: the first two placeholders are the ones set and not)
        QVERIFY(names.size() >= 2);
        again.editor()->doc()->forEachItem([&](Item *it, int page, const QString &) {
            if (page != 0 || deck::placeholderType(*it).isEmpty()) return;
            if (it->id == names[0]) { a = it->bwMode; aSet = it->bwModeSet; }
            if (it->id == names[1]) n = it->bwMode;
        });
        QCOMPARE(a, BwMode::Auto);
        QVERIFY(aSet);
        QCOMPARE(n, BwMode::Gray);
    }

    // At the window's least width the tab of the view's choices does not come up as the current tab, where it would cover the Help button (it waits among the other tabs, as the other
    // contextual tabs do); where there is room it comes up, whole, and clear of Help.
    void theContextualTabNeverCoversHelp()
    {
        for (int width : {1, 1200}) {
            for (const char *view : {"view.gray", "view.blackWhite"}) {
                DeckWindow w;
                w.show();
                w.resize(width, 700);
                QCoreApplication::processEvents();
                const QString group = QLatin1String(view) == QLatin1String("view.gray") ? QStringLiteral("Grayscale") : QStringLiteral("Black and White");
                w.act(view)->trigger();
                QCoreApplication::processEvents();
                QWidget *help = nullptr, *tab = nullptr;
                for (QWidget *child : w.ribbon()->findChildren<QWidget *>()) {
                    if (!child->isVisibleTo(w.ribbon())) continue;
                    if (child->objectName() == QLatin1String("jpRibbonHelp")) help = child;
                    if (child->accessibleName() == group) tab = child;
                }
                QVERIFY(help);
                const QString what = QStringLiteral("%1 in a window %2 wide").arg(group).arg(w.width());
                if (width == 1) {
                    QVERIFY2(w.width() < 480, qPrintable(what));
                    QVERIFY2(w.ribbon()->current() == nullptr || w.ribbon()->current() != w.ribbon()->tab(group), qPrintable(what + QStringLiteral(": the tab is the current one")));
                    QVERIFY2(!tab, qPrintable(what + QStringLiteral(": the tab is in the row")));
                } else {
                    QVERIFY2(tab && w.ribbon()->current() == w.ribbon()->tab(group), qPrintable(what + QStringLiteral(": the tab is not the current one")));
                    const QRect h(help->mapTo(w.ribbon(), QPoint(0, 0)), help->size()), t(tab->mapTo(w.ribbon(), QPoint(0, 0)), tab->size());
                    QVERIFY2(!h.intersects(t), qPrintable(what + QStringLiteral(": the tab covers Help")));
                    QVERIFY2(tab->width() >= tab->fontMetrics().horizontalAdvance(group), qPrintable(what + QStringLiteral(": the name is cut")));
                }
            }
        }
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
            // the gray PDF of the whole deck against the color one: pages, fonts, words, and pictures
            deck::OutputOptions colorOpt, grayOpt;
            grayOpt.grayscale = true;
            QVERIFY2(deck::exportPdf(*d, dir + QStringLiteral("/c.pdf"), colorOpt, &err), qPrintable(err));
            QVERIFY2(deck::exportPdf(*d, dir + QStringLiteral("/g.pdf"), grayOpt, &err), qPrintable(err));
            const QByteArray cp = readFile(dir + QStringLiteral("/c.pdf")), gp = readFile(dir + QStringLiteral("/g.pdf"));
            bool sameText = true;
            const int pages = PdfDocument(cp).pageCount();
            for (int i = 0; i < pages; ++i) sameText = sameText && PdfDocument(cp).text(i).simplified() == PdfDocument(gp).text(i).simplified();
            qWarning().noquote() << "PDFPROOF pages" << pages << PdfDocument(gp).pageCount() << "fonts color/gray" << cp.count("/FontFile") << gp.count("/FontFile") << "images color/gray" << cp.count("/Subtype /Image") << gp.count("/Subtype /Image") << "same text" << sameText;
        }
        {
            // ten objects, one for each choice, in the three views
            auto d = showDeck(1);
            Page &page = *d->pages[0];
            page.items.clear();
            deck::setSlideBackground(page, QColor(255, 255, 255));
            page.showMasterItems = false;
            int n = 0;
            for (BwMode m : kModes) {
                const double x = 30 + 180 * (n % 5), y = 30 + 250 * (n / 5);
                auto s = shapeWithText(QRectF(x, y, 160, 160), Fill::solid(ColorRef::rgb(QColor(60, 90, 160))), Stroke::line(ColorRef::rgb(QColor(240, 170, 60)), 10), *d, QStringLiteral("Ab"), 60, QColor(250, 240, 150));
                s->bwMode = m;
                page.items.push_back(s);
                page.items.push_back(textBox(QRectF(x, y + 170, 160, 24), *d, tr("%1").arg(bwModeName(m)), 14, Qt::black));
                ++n;
            }
            for (auto [view, name] : {std::pair{ColorView::Color, "color"}, std::pair{ColorView::Gray, "gray"}, std::pair{ColorView::BlackWhite, "blackwhite"}}) {
                LayoutCache cache;
                PaintContext ctx;
                ctx.doc = d.get();
                ctx.cache = &cache;
                ctx.opt.output = true;
                ctx.opt.colorView = view;
                QVERIFY(Renderer::renderToImage(ctx, 0, 1.0, false).save(dir + QStringLiteral("/ten-%1.png").arg(QLatin1String(name))));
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
        {
            // the window at its least width, in Black and White: the tab waits among the others and Help is clear
            jp::applyUiTheme(1);
            DeckWindow w;
            w.show();
            w.resize(1, 700);
            QCoreApplication::processEvents();
            auto a = shape(QRectF(40, 40, 200, 120), Fill::solid(ColorRef::rgb(kRed)), Stroke::none());
            w.editor()->addItem(a, false);
            w.act("view.blackWhite")->trigger();
            w.editor()->select(a->id);
            QCoreApplication::processEvents();
            shotOf(&w, QStringLiteral("bwtab-least-width"));
        }
        jp::applyUiTheme(1);
    }
};

JP_TEST_CLASS(DeckColorViewTests)
#include "tst_deck_colorviews.moc"
