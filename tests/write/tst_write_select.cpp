// Tests of three JeffWrite features: several selections at once with F8 extend mode (apps/write/app/pageview_input.cpp), the edges and header and footer distances dragged on the vertical
// ruler (apps/write/app/ruler.cpp), and "Fit text" in a table cell (libs/flow/flow/tableflow.cpp, apps/write/core/tableops.cpp). Every file is made here in code.

#include "app/pageview.h"
#include "app/ruler.h"
#include "app/settings.h"
#include "app/theme.h"
#include "app/writewindow.h"
#include "core/pagesetup.h"
#include "core/tableops.h"
#include "core/writedoc.h"
#include "flow/paginator.h"
#include "app/pagepaint.h"
#include "../isolatesettings.h"
#include "office/package.h"
#include "wml/wml.h"

#include "app/ribbon.h"
#include "app/widgets.h"
#include "core/editops.h"
#include "core/fieldops.h"
#include "core/homeops.h"
#include "core/rulerops.h"
#include "core/similarops.h"
#include <QAction>
#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <functional>
#include <QApplication>
#include <QFontDatabase>
#include <QClipboard>
#include <QImage>
#include <QMimeData>
#include <QPainter>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

using namespace jp;
using namespace jp::write;

namespace {

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
const QString kRel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");

QByteArray xml(const QByteArray &body) { return QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n") + body; }

// A document of `body` (and `sect`, the last section's properties); `parts` are more parts of the package (name to XML), related to the document by the Id "rId" and the file's name
// without its extension.
QByteArray makeDocx(const QByteArray &body, const QByteArray &sect = QByteArray(), const QMap<QString, QByteArray> &parts = {})
{
    office::PackageWriter w;
    w.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + body + sect + "</w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), kRel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    for (auto it = parts.cbegin(); it != parts.cend(); ++it) {
        const bool footer = it.key().contains(QLatin1String("footer"));
        w.addPart(it.key(), xml(it.value()), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.") + (footer ? "footer" : "header") + "+xml");
        const QString id = QStringLiteral("rId") + it.key().mid(it.key().lastIndexOf(QLatin1Char('/')) + 1).section(QLatin1Char('.'), 0, 0);
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), id, kRel + (footer ? "footer" : "header"), it.key());
    }
    return w.finish();
}

std::unique_ptr<WriteDoc> open(const QByteArray &zip)
{
    QString err;
    auto doc = WriteDoc::fromDocx(zip, &err);
    if (!doc) qWarning("open: %s", qPrintable(err));
    return doc;
}

// Leaves the system clipboard empty when a test is over, whether it passed or not.
struct ClipboardGuard {
    ~ClipboardGuard() { QApplication::clipboard()->clear(); }
};

// Keeps what the system clipboard held when a test began, and puts it back when the test is over.
struct ClipboardKeeper {
    QMimeData *kept = new QMimeData;
    ClipboardKeeper()
    {
        if (const QMimeData *now = QApplication::clipboard()->mimeData())
            for (const QString &format : now->formats()) kept->setData(format, now->data(format));
    }
    ~ClipboardKeeper()
    {
        if (kept->formats().isEmpty()) {
            delete kept;
            QApplication::clipboard()->clear();
        } else {
            QApplication::clipboard()->setMimeData(kept);
        }
    }
};

// Runs `open`, and when the box named `name` is the one on top, `fill` and then OK (or Cancel). The event loop's turns are counted, never the time.
void onDialog(const std::function<void()> &open, const QString &name, const std::function<void(QDialog *)> &fill, bool accept = true)
{
    constexpr int kMostTurns = 100000;
    bool done = false;
    int turns = 0;
    QTimer t;
    t.setInterval(0);
    QObject::connect(&t, &QTimer::timeout, [&] {
        auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (d && d->objectName() == name) {
            done = true;
            t.stop();
            fill(d);
            if (accept) d->accept();
            else d->reject();
        } else if (++turns > kMostTurns) {
            t.stop();
            if (d) d->reject();
        }
    });
    t.start();
    open();
    QVERIFY2(done, qPrintable(name));
}

QByteArray para(const QByteArray &text) { return "<w:p><w:r><w:t xml:space=\"preserve\">" + text + "</w:t></w:r></w:p>"; }

// A run of text with the run properties `rpr` (what goes inside w:rPr), and a paragraph of runs with the paragraph style `style` (none when empty).
QByteArray runOf(const QByteArray &text, const QByteArray &rpr = QByteArray())
{
    return "<w:r>" + (rpr.isEmpty() ? QByteArray() : "<w:rPr>" + rpr + "</w:rPr>") + "<w:t xml:space=\"preserve\">" + text + "</w:t></w:r>";
}
QByteArray paraOfRuns(const QByteArray &runs, const QByteArray &style = QByteArray())
{
    return "<w:p>" + (style.isEmpty() ? QByteArray() : "<w:pPr><w:pStyle w:val=\"" + style + "\"/></w:pPr>") + runs + "</w:p>";
}
const QByteArray kBoldRed = "<w:b/><w:color w:val=\"C00000\"/>";

QByteArray partOf(const QByteArray &zip, const QString &name)
{
    office::Package p;
    p.read(zip);
    return p.part(name);
}

// Where pictures for the person looking at the work go (JP_SHOT_DIR; the dark theme is not used).
void saveLook(const QImage &image, const QString &name)
{
    const QString dir = qEnvironmentVariable("JP_SHOT_DIR");
    if (!dir.isEmpty()) image.save(dir + QLatin1Char('/') + name);
}

// Page `index` of the document painted as the view paints it, `scale` pixels to the point.
QImage pagePicture(WriteDoc &doc, int index, double scale)
{
    const auto page = doc.pager().materialize(index);
    if (!page) return QImage();
    const QSizeF paper = doc.flow().section(0).pageSize();
    QImage img(QSize(int(paper.width() * scale), int(paper.height() * scale)), QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    p.scale(scale, scale);
    LayoutCache cache;
    paintPage(&p, *page, &cache, PageDrawing());
    return img;
}

// Whether the rows [from, to) of `a` are not the rows `dy` lower in `b`, at some pixel (a page whose text moved rigidly by `dy` rows has none: nothing here is a threshold of gray or color).
bool rowsDiffer(const QImage &a, const QImage &b, int from, int to, int dy)
{
    for (int y = from; y < to && y + dy < b.height(); ++y)
        for (int x = 0; x < a.width() && x < b.width(); ++x)
            if (a.pixel(x, y) != b.pixel(x, y + dy)) return true;
    return false;
}

void send(QWidget *w, QEvent::Type type, const QPointF &where, Qt::MouseButtons held, Qt::MouseButton changed, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    QMouseEvent ev(type, where, w->mapToGlobal(where), changed, held, mods);
    QCoreApplication::sendEvent(w, &ev);
}

// Answers the modal dialog with this object name that opens while the test goes on: fills it in and accepts it. Looks every 20 ms for a few seconds.
struct DialogAnswer {
    QString name;
    std::function<void(QDialog *)> fill;
    QTimer timer;
    int tries = 0;
    bool answered = false;
    DialogAnswer(const QString &objectName, std::function<void(QDialog *)> fillIn) : name(objectName), fill(std::move(fillIn))
    {
        QObject::connect(&timer, &QTimer::timeout, &timer, [this] {
            if (++tries > 400) timer.stop();
            for (QWidget *top : QApplication::topLevelWidgets())
                if (auto *d = qobject_cast<QDialog *>(top); d && d->isVisible() && d->objectName() == name) {
                    timer.stop();
                    fill(d);
                    answered = true;
                    d->accept();
                    return;
                }
        });
        timer.start(20);
    }
};

// The boxes of the cells the first page draws, left to right (page points).
QVector<QRectF> cellBoxes(WriteDoc &doc)
{
    QVector<QRectF> boxes;
    const auto page = doc.pager().materialize(0);
    if (!page) return boxes;
    for (const auto &fragment : page->tables) fragment->forCellBoxes([&](const QRectF &box, int, int, int) { boxes << box; });
    std::sort(boxes.begin(), boxes.end(), [](const QRectF &a, const QRectF &b) { return a.left() < b.left(); });
    return boxes;
}

// The first and last column of the picture, in the rows between `top` and `bottom` and the columns between `from` and `to`, where it is not as `blank` is, the same page drawn without the
// text (-1 for none): what the text drew, whatever its color and the weight of its strokes.
QPair<int, int> inkColumns(const QImage &img, const QImage &blank, int from, int to, int top, int bottom)
{
    int first = -1, last = -1;
    for (int x = std::max(0, from); x < std::min(to, img.width()); ++x)
        for (int y = std::max(0, top); y < std::min(bottom, img.height()); ++y)
            if (img.pixel(x, y) != blank.pixel(x, y)) {
                if (first < 0) first = x;
                last = x;
                break;
            }
    return {first, last};
}

// A machine with no fonts at all (the reference Windows machine under the offscreen platform has none) draws every letter as an empty box whose ink is its left and top sides only, so the
// ink of a line ends at the left of its last box and not at the end of the line the layout made: what a test of where a line's ink ends cannot tell there.
bool machineHasNoFonts()
{
    return QFontDatabase::families().isEmpty();
}

// A row of three cells 150 points wide with 5 points of room at the sides of the text, in the order given: `fit` says which are fitted; each has its text.
QByteArray fitTable(const QList<QPair<bool, QByteArray>> &cells)
{
    QByteArray out = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/><w:tblLayout w:type=\"fixed\"/><w:tblCellMar><w:left w:w=\"100\" w:type=\"dxa\"/><w:right w:w=\"100\" w:type=\"dxa\"/></w:tblCellMar></w:tblPr><w:tblGrid>";
    for (int i = 0; i < cells.size(); ++i) out += "<w:gridCol w:w=\"3000\"/>";
    out += "</w:tblGrid><w:tr>";
    for (const auto &c : cells) out += QByteArray("<w:tc><w:tcPr><w:tcW w:w=\"3000\" w:type=\"dxa\"/>") + (c.first ? "<w:tcFitText/>" : "") + "</w:tcPr>" + para(c.second) + "</w:tc>";
    return out + "</w:tr></w:tbl>";
}

} // namespace

// A point of the view's viewport a third of the way into the character at `position`.
QPoint pointOf(write::PageView *view, int position)
{
    QRect r, next;
    if (!view->positionRect(position, &r) || !view->positionRect(position + 1, &next)) return QPoint();
    return QPoint(r.x() + (next.x() - r.x()) / 3, r.center().y());
}

class SelectTests : public QObject {
    Q_OBJECT

private:
    // A window with many short paragraphs, the vertical ruler on, and a header and a footer.
    struct Win {
        WriteWindow w;
        write::VerticalRuler *ruler = nullptr;
        explicit Win(bool furniture = true, int lines = 80)
        {
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1100, 900);
            w.show();
            QByteArray body;
            for (int i = 0; i < lines; ++i) body += para("Line number " + QByteArray::number(i) + " of the page");
            const QByteArray hdr = "<w:hdr " + QByteArray(kNs) + "><w:p><w:r><w:t>Header words</w:t></w:r></w:p></w:hdr>";
            const QByteArray ftr = "<w:ftr " + QByteArray(kNs) + "><w:p><w:r><w:t>Footer words</w:t></w:r></w:p></w:ftr>";
            const QByteArray sect = furniture ? "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader1\"/><w:footerReference w:type=\"default\" r:id=\"rIdfooter1\"/>"
                                                "<w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>"
                                              : "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
            QMap<QString, QByteArray> parts;
            if (furniture) parts = {{QStringLiteral("/word/header1.xml"), hdr}, {QStringLiteral("/word/footer1.xml"), ftr}};
            w.setDocument(open(makeDocx(body, sect, parts)), QString());
            w.view()->paginateAll();
            w.act(QStringLiteral("view.verticalRuler"))->trigger();
            ruler = w.findChild<write::VerticalRuler *>(QStringLiteral("verticalRuler"));
        }
        double scale() const { return w.view()->zoom() * 96.0 / 72.0; }
        office::wml::SectionProps props() const { return w.document()->sectionProps(0); }
        // Presses the marker, moves to `by` points down (up when negative) from where it is, and leaves the button down.
        double press(write::VerticalRuler::Marker marker, double *row = nullptr)
        {
            double r = 0;
            if (!ruler->markerRow(marker, 0, &r)) return -1;
            if (row) *row = r;
            send(ruler, QEvent::MouseButtonPress, QPointF(write::VerticalRuler::kWidth / 2.0, r), Qt::LeftButton, Qt::LeftButton);
            return r;
        }
        void moveBy(double row, double points)
        {
            send(ruler, QEvent::MouseMove, QPointF(write::VerticalRuler::kWidth / 2.0, row + points * scale()), Qt::LeftButton, Qt::NoButton);
        }
        void release(double row, double points)
        {
            send(ruler, QEvent::MouseButtonRelease, QPointF(write::VerticalRuler::kWidth / 2.0, row + points * scale()), Qt::NoButton, Qt::LeftButton);
        }
    };

    // A window with three paragraphs of three words, shown, and the position of each word.
    struct Words {
        WriteWindow w;
        QString text;
        explicit Words(const QByteArray &body = para("alpha bravo charlie") + para("delta echo foxtrot") + para("golf hotel india"))
        {
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1100, 800);
            w.show();
            w.setDocument(open(makeDocx(body)), QString());
            w.view()->paginateAll();
            w.activateWindow();
            w.view()->setFocus();
            text = w.document()->story()->toPlainText();
        }
        // The pages as the view paints them, without the small tool bar that floats over a selection.
        QImage viewPicture() const
        {
            QWidget *vp = w.view()->viewport();
            QImage img(vp->size(), QImage::Format_ARGB32_Premultiplied);
            img.fill(Qt::transparent);
            vp->render(&img, QPoint(), QRegion(), QWidget::DrawWindowBackground);
            return img;
        }
        // The picture of the view as it is, once it stops changing (the pages are drawn a little after the window shows): what every word looks like before any is selected.
        void takePlain()
        {
            QImage last;
            QTRY_VERIFY2(([&] { const QImage now = viewPicture(); const bool same = !last.isNull() && now == last; last = now; return same; })(), "the view is drawn");
            plain = last;
        }
        int at(const char *word) const { return text.indexOf(QLatin1String(word)); }
        QTextCursor range(const char *word) const
        {
            QTextCursor c(w.document()->story());
            c.setPosition(at(word));
            c.setPosition(at(word) + int(strlen(word)), QTextCursor::KeepAnchor);
            return c;
        }
        // A drag across the word with the keys held (the first press of a drag is on the first letter, the release past its last).
        void drag(const char *word, Qt::KeyboardModifiers mods) { dragPositions(at(word), at(word) + int(strlen(word)), mods); }
        void dragPositions(int from, int to, Qt::KeyboardModifiers mods)
        {
            QWidget *vp = w.view()->viewport();
            const QPoint a = pointOf(w.view(), from), b = pointOf(w.view(), to);
            send(vp, QEvent::MouseButtonPress, a, Qt::LeftButton, Qt::LeftButton, mods);
            send(vp, QEvent::MouseMove, QPointF((a.x() + b.x()) / 2.0, a.y()), Qt::LeftButton, Qt::NoButton, mods);
            send(vp, QEvent::MouseMove, b, Qt::LeftButton, Qt::NoButton, mods);
            send(vp, QEvent::MouseButtonRelease, b, Qt::NoButton, Qt::LeftButton, mods);
        }
        QStringList selectedWords() const
        {
            QStringList out;
            for (const auto &r : w.view()->selectedRanges()) out << text.mid(r.first, r.second - r.first);
            return out;
        }
        bool bold(const char *word) const
        {
            QTextCursor c(w.document()->story());
            c.setPosition(at(word) + 1);
            return c.charFormat().fontWeight() >= QFont::DemiBold;
        }
        // The view's picture before anything was selected: what each word's box looks like not selected, whatever the platform paints a selection in.
        QImage plain;
        // Whether the view's picture of the word's box is not what it was before (most of it is another color: it is painted selected). A word that is not selected is the same to the pixel.
        bool paintedSelected(const char *word)
        {
            QRect a, b;
            const int n = int(strlen(word));
            if (!w.view()->positionRect(at(word), &a) || !w.view()->positionRect(at(word) + n, &b)) return false;
            const QImage img = viewPicture();
            const QRect box(a.x() + 1, a.top() + 1, std::max(2, b.x() - a.x() - 2), std::max(2, a.height() - 2));
            int differing = 0, total = 0;
            for (int y = box.top(); y < box.bottom() && y < img.height(); ++y)
                for (int x = box.left(); x < box.right() && x < img.width(); ++x, ++total)
                    if (img.pixel(x, y) != plain.pixel(x, y)) ++differing;
            return total > 0 && differing * 2 > total;
        }
    };

    // Five paragraphs: the three of words, with one between each.
    static QByteArray gapped() { return para("alpha bravo charlie") + para("first gap") + para("delta echo foxtrot") + para("second gap") + para("golf hotel india"); }
    // A range in each of the three paragraphs of words.
    static void selectThree(Words &x)
    {
        x.drag("alpha", Qt::NoModifier);
        x.drag("echo", Qt::ControlModifier);
        x.drag("india", Qt::ControlModifier);
        QCOMPARE(x.selectedWords().size(), 3);
    }
    static QTextBlock blockOf(Words &x, const char *word) { return x.w.document()->story()->findBlock(x.at(word)); }
    // How every paragraph and its first letters look: what one Undo must give back.
    static QVector<QTextFormat> lookOf(Words &x)
    {
        QVector<QTextFormat> out;
        for (QTextBlock b = x.w.document()->story()->begin(); b.isValid(); b = b.next()) {
            QTextCursor c(b);
            c.setPosition(b.position() + 1);
            out << b.blockFormat() << c.charFormat();
        }
        return out;
    }
    static QString levelText(Words &x, const char *word)
    {
        const QTextBlockFormat bf = blockOf(x, word).blockFormat();
        const office::wml::Level *l = x.w.document()->numbering().levelOf(bf.intProperty(prop::NumId), bf.intProperty(prop::NumLevel));
        return l ? l->text : QString();
    }

    struct Case {
        const char *name;
        std::function<void(Words &)> setup;
        std::function<void(Words &)> run;
        std::function<bool(Words &, const char *)> changed;
    };
    // The commands of paragraphs (lists, styles, indents, spacing, borders, shading, and the boxes of the Paragraph, Tabs, Font, and Borders and Shading commands), each with what it changes.
    static QVector<Case> paragraphCases()
    {
        static const auto trigger = [](Words &x, const char *id) { x.w.act(QString::fromLatin1(id))->trigger(); };
        static const auto numberEach = [](Words &x) {
            for (const char *word : {"alpha", "echo", "india"}) {
                QTextCursor c = x.range(word);
                write::setList(*x.w.document(), c, true, true);
            }
        };
        static const auto styleOf = [](Words &x, const char *word) { QTextCursor c(blockOf(x, word)); return write::paragraphStyleAt(*x.w.document(), c); };
        static const auto boxOf = [](Words &x, const char *word) { return write::paragraphBoxAt(QTextCursor(blockOf(x, word))); };
        return {
            {"Numbering", {}, [&](Words &x) { trigger(x, "para.numbers"); }, [](Words &x, const char *w) { return write::listKindOf(*x.w.document(), blockOf(x, w)) == write::ListKind::Numbers; }},
            {"Bullets", {}, [&](Words &x) { trigger(x, "para.bullets"); }, [](Words &x, const char *w) { return write::listKindOf(*x.w.document(), blockOf(x, w)) == write::ListKind::Bullets; }},
            {"Level 3", numberEach, [&](Words &x) { trigger(x, "list.level.3"); }, [](Words &x, const char *w) { return blockOf(x, w).blockFormat().intProperty(prop::NumLevel) == 2; }},
            {"None", numberEach, [&](Words &x) { trigger(x, "list.numberNone"); }, [](Words &x, const char *w) { return write::listKindOf(*x.w.document(), blockOf(x, w)) == write::ListKind::None; }},
            {"Define New Bullet", {}, [&](Words &x) {
                 onDialog([&] { trigger(x, "list.defineBullet"); }, QStringLiteral("defineBulletDialog"), [](QDialog *d) { d->findChild<QLineEdit *>(QStringLiteral("bulletCharacter"))->setText(QStringLiteral("+")); });
             }, [](Words &x, const char *w) { return levelText(x, w) == QStringLiteral("+"); }},
            {"Define New Number Format", {}, [&](Words &x) {
                 onDialog([&] { trigger(x, "list.defineNumber"); }, QStringLiteral("defineNumberFormatDialog"), [](QDialog *d) { d->findChild<QLineEdit *>(QStringLiteral("numberFormat"))->setText(QStringLiteral("Step %1:")); });
             }, [](Words &x, const char *w) { return levelText(x, w) == QStringLiteral("Step %1:"); }},
            {"Multilevel List", {}, [&](Words &x) {
                 onDialog([&] { trigger(x, "list.defineMultilevel"); }, QStringLiteral("multilevelListDialog"), [](QDialog *d) { d->findChild<QLineEdit *>(QStringLiteral("numberFormat"))->setText(QStringLiteral("Article %1")); });
             }, [](Words &x, const char *w) { return levelText(x, w) == QStringLiteral("Article %1"); }},
            {"Set Numbering Value", numberEach, [&](Words &x) {
                 x.w.refreshNow();
                 QTRY_VERIFY(x.w.act(QStringLiteral("list.setValue"))->isEnabled());
                 onDialog([&] { trigger(x, "list.setValue"); }, QStringLiteral("setNumberingValueDialog"), [](QDialog *d) { d->findChild<QSpinBox *>(QStringLiteral("numberValue"))->setValue(9); });
             }, [](Words &x, const char *w) { return write::paragraphNumberOf(blockOf(x, w)) == QStringLiteral("9"); }},
            {"Indent left", {}, [](Words &x) {
                 auto *field = x.w.findChild<MeasureSpin *>(QStringLiteral("paragraphField0"));
                 QVERIFY(field);
                 field->setValue(36);
                 Q_EMIT field->editingFinished();
             }, [](Words &x, const char *w) { return qFuzzyCompare(blockOf(x, w).blockFormat().leftMargin(), 36.0); }},
            {"Spacing after", {}, [](Words &x) {
                 auto *field = x.w.findChild<MeasureSpin *>(QStringLiteral("paragraphField3"));
                 QVERIFY(field);
                 field->setValue(30);
                 Q_EMIT field->editingFinished();
             }, [](Words &x, const char *w) { return qFuzzyCompare(blockOf(x, w).blockFormat().bottomMargin(), 30.0); }},
            {"Shading", {}, [](Words &x) {
                 int found = 0;
                 for (ColorButton *b : x.w.findChildren<ColorButton *>())
                     if (b->accessibleName() == QCoreApplication::translate("jp::WriteWindow", "Shading")) {
                         Q_EMIT b->colorPicked(ColorRef::rgb(QColor(200, 0, 0)));
                         ++found;
                     }
                 QVERIFY(found > 0);
             }, [&](Words &x, const char *w) { return boxOf(x, w).fill == QColor(200, 0, 0); }},
            {"Bottom Border", {}, [&](Words &x) { trigger(x, "para.border.bottom"); }, [&](Words &x, const char *w) { return !boxOf(x, w).bottom.style.isEmpty(); }},
            {"Borders and Shading", {}, [&](Words &x) {
                 onDialog([&] { trigger(x, "para.bordersShading"); }, QStringLiteral("paragraphBordersDialog"), [](QDialog *d) { d->findChild<QCheckBox *>(QStringLiteral("top"))->setChecked(true); });
             }, [&](Words &x, const char *w) { return !boxOf(x, w).top.style.isEmpty(); }},
            {"Heading 1", {}, [&](Words &x) { trigger(x, "style.heading1"); }, [&](Words &x, const char *w) { return styleOf(x, w) == QStringLiteral("Heading1"); }},
            {"Normal", [](Words &x) {
                 for (const char *word : {"alpha", "echo", "india"}) {
                     QTextCursor c = x.range(word);
                     write::applyParagraphStyle(*x.w.document(), c, QStringLiteral("Heading2"));
                 }
             }, [&](Words &x) { trigger(x, "style.normal"); }, [&](Words &x, const char *w) { return styleOf(x, w) == x.w.document()->defaultParagraphStyle(); }},
            {"Style gallery", {}, [](Words &x) {
                 int found = 0;
                 for (Gallery *g : x.w.ribbon()->findChildren<Gallery *>())
                     if (g->accessibleName() == QCoreApplication::translate("jp::WriteWindow", "Styles")) {
                         g->activate(QStringLiteral("p:Heading2"));
                         ++found;
                     }
                 QCOMPARE(found, 1);
             }, [&](Words &x, const char *w) { return styleOf(x, w) == QStringLiteral("Heading2"); }},
            {"Paragraph", {}, [&](Words &x) {
                 onDialog([&] { trigger(x, "para.dialog"); }, QStringLiteral("paragraphDialog"), [](QDialog *d) { d->findChild<QDoubleSpinBox *>(QStringLiteral("left"))->setValue(36); });
             }, [](Words &x, const char *w) { return qFuzzyCompare(blockOf(x, w).blockFormat().leftMargin(), 36.0); }},
            {"Tabs", {}, [&](Words &x) {
                 // (Tabs is a box of the Paragraph box's own: its stops are kept until the Paragraph box is closed with OK.)
                 onDialog([&] { trigger(x, "para.dialog"); }, QStringLiteral("paragraphDialog"), [](QDialog *d) {
                     onDialog([d] { d->findChild<QPushButton *>(QStringLiteral("tabsButton"))->click(); }, QStringLiteral("tabsDialog"), [](QDialog *t) {
                         t->findChild<QDoubleSpinBox *>(QStringLiteral("tabPosition"))->setValue(72.0);
                         t->findChild<QPushButton *>(QStringLiteral("tabSet"))->click();
                     });
                 });
             }, [](Words &x, const char *w) { return write::tabStopsOf(blockOf(x, w).blockFormat()).size() == 1; }},
            {"Font", {}, [&](Words &x) {
                 onDialog([&] { trigger(x, "fmt.fontDialog"); }, QStringLiteral("fontDialog"), [](QDialog *d) { d->findChild<QCheckBox *>(QStringLiteral("strikethrough"))->setChecked(true); });
             }, [](Words &x, const char *w) { QTextCursor c(x.w.document()->story()); c.setPosition(x.at(w) + 1); return c.charFormat().fontStrikeOut(); }},
        };
    }

private Q_SLOTS:
    void initTestCase()
    {
        Q_INIT_RESOURCE(write);   // (the ribbon's file)
        QApplication::setAttribute(Qt::AA_DontUseNativeMenuBar);
    }

    // The top edge of the text area is dragged down on the vertical ruler: a guide line shows across the page while it moves, nothing in the file changes until the button is let go, the
    // top margin is then 36 points more, the first line of the page is drawn that much lower, and one Undo takes it all back.
    void theTopMarginIsDraggedOnTheVerticalRulerWithOneUndoStep()
    {
        Win win(false);
        QVERIFY(win.ruler && win.ruler->isVisible());
        QCOMPARE(win.props().top, 1440);
        const QImage before = pagePicture(*win.w.document(), 0, 2);
        double row = 0;
        QVERIFY(win.press(write::VerticalRuler::Marker::TopMargin, &row) >= 0);
        QVERIFY(win.ruler->dragging());
        QCOMPARE(win.w.view()->guideRow(), -1);
        win.moveBy(row, 36);
        QVERIFY(win.w.view()->guideRow() >= 0);
        QVERIFY2(std::abs(win.ruler->dragValue() - 108) < 0.5, qPrintable(QString::number(win.ruler->dragValue())));
        QCOMPARE(win.props().top, 1440);   // (the document is not changed until the button is let go)
        saveLook(win.w.grab().toImage(), QStringLiteral("vertical-ruler-dragging.png"));
        win.release(row, 36);
        QVERIFY(!win.ruler->dragging());
        QCOMPARE(win.w.view()->guideRow(), -1);
        QCOMPARE(win.props().top, 2160);
        QCOMPARE(win.props().bottom, 1440);
        win.w.view()->paginateAll();
        const QImage after = pagePicture(*win.w.document(), 0, 2);
        saveLook(before, QStringLiteral("top-margin-before.png"));
        saveLook(after, QStringLiteral("top-margin-dragged.png"));
        // The text is the same page drawn 36 points (72 pixels) lower: its rows are those of the page before, moved down, to the pixel; and the page is not the one before.
        const int upTo = before.height() / 2;
        QVERIFY(rowsDiffer(before, after, 100, upTo, 0));
        QVERIFY2(!rowsDiffer(before, after, 100, upTo, 72), "the text moved down by the 36 points the margin grew");
        QVERIFY(win.w.document()->canUndo());
        win.w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(win.props().top, 1440);
        QVERIFY(!win.w.document()->canUndo() || win.w.document()->canRedo());
    }

    // The bottom edge dragged up, the header distance dragged down, and the footer distance dragged up: each changes only its own number, to the section the caret is in.
    void theBottomMarginAndTheHeaderAndFooterDistancesAreDraggedToo()
    {
        Win win(true, 151);
        const int pagesBefore = win.w.view()->pageCount();
        const QImage beforeDrags = pagePicture(*win.w.document(), 0, 2);
        double row = 0;
        QVERIFY(win.press(write::VerticalRuler::Marker::BottomMargin, &row) >= 0);
        win.moveBy(row, -36);
        win.release(row, -36);
        QCOMPARE(win.props().bottom, 2160);
        QCOMPARE(win.props().top, 1440);
        win.w.view()->paginateAll();
        QVERIFY2(win.w.view()->pageCount() > pagesBefore, qPrintable(QString::number(pagesBefore)));   // (a taller margin leaves less room for the lines)
        QVERIFY(win.press(write::VerticalRuler::Marker::HeaderDistance, &row) >= 0);
        win.moveBy(row, 18);
        win.release(row, 18);
        QCOMPARE(win.props().header, 720 + 360);
        QCOMPARE(win.props().footer, 720);
        QVERIFY(win.press(write::VerticalRuler::Marker::FooterDistance, &row) >= 0);
        win.moveBy(row, -18);
        win.release(row, -18);
        QCOMPARE(win.props().footer, 720 + 360);
        QCOMPARE(win.props().header, 1080);
        // The header's own words are drawn lower by the header distance now.
        const QImage img = pagePicture(*win.w.document(), 0, 2);
        // (the band of the page the header is drawn in: the words of before, 18 points (36 pixels) lower, and not where they were)
        QVERIFY(rowsDiffer(beforeDrags, img, 60, 104, 0));
        QVERIFY2(!rowsDiffer(beforeDrags, img, 60, 104, 36), "the header's words are 18 points lower");
        saveLook(img, QStringLiteral("header-footer-dragged.png"));
        // Three drags, three steps.
        int undone = 0;
        while (win.w.document()->canUndo() && undone < 10) {
            win.w.act(QStringLiteral("edit.undo"))->trigger();
            ++undone;
            if (win.props().top == 1440 && win.props().bottom == 1440 && win.props().header == 720 && win.props().footer == 720) break;
        }
        QCOMPARE(undone, 3);
    }

    // A margin is never dragged past the room the text needs (36 points are left), and a drag with Esc, or with a move that has no button held, changes nothing.
    void aMarginIsRefusedPastTheRoomTheTextNeedsAndADragCanBeGivenUp()
    {
        Win win(false);
        double row = 0;
        QVERIFY(win.press(write::VerticalRuler::Marker::TopMargin, &row) >= 0);
        win.moveBy(row, 2000);   // (far below the page)
        QVERIFY2(win.ruler->dragValue() <= 792 - 72 - 36 + 0.01, qPrintable(QString::number(win.ruler->dragValue())));
        win.release(row, 2000);
        QVERIFY(win.props().top <= (792 - 72 - 36) * 20);
        QVERIFY(win.props().top > 1440);
        // The drag is given up with Esc.
        const int top = win.props().top;
        QVERIFY(win.press(write::VerticalRuler::Marker::TopMargin, &row) >= 0);
        win.moveBy(row, -20);
        QTest::keyClick(win.ruler, Qt::Key_Escape);
        QVERIFY(!win.ruler->dragging());
        win.release(row, -20);
        QCOMPARE(win.props().top, top);
        // The release was lost: a move with no button held gives the drag up.
        QVERIFY(win.press(write::VerticalRuler::Marker::BottomMargin, &row) >= 0);
        win.moveBy(row, -20);
        send(win.ruler, QEvent::MouseMove, QPointF(win.ruler->width() / 2.0, row), Qt::NoButton, Qt::NoButton);
        QVERIFY(!win.ruler->dragging());
        win.release(row, -20);
        QCOMPARE(win.props().bottom, 1440);
    }

    // INVENTORY (before Fit text was built): a file's cell with fit text, opened and saved, with and without a change in the table.
    void aCellWithFitTextKeepsItInTheSavedFileWhetherOrNotTheTableWasChanged()
    {
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2880\"/><w:gridCol w:w=\"2880\"/></w:tblGrid>"
                                 "<w:tr><w:tc><w:tcPr><w:tcW w:w=\"2880\" w:type=\"dxa\"/><w:tcFitText/></w:tcPr><w:p><w:r><w:t>Squeezed words</w:t></w:r></w:p></w:tc>"
                                 "<w:tc><w:tcPr><w:tcW w:w=\"2880\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>Plain</w:t></w:r></w:p></w:tc></w:tr></w:tbl>";
        auto doc = open(makeDocx(table + para("After")));
        QVERIFY(doc);
        QVERIFY2(partOf(doc->toDocx(), QStringLiteral("/word/document.xml")).contains("<w:tcFitText"), "unchanged table");
        // A change in the other cell's words: the table is written from what is read.
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("Plain")));
        c.insertText(QStringLiteral("More "));
        const QByteArray saved = partOf(doc->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(saved.contains("<w:tcFitText"), "changed table");
        QCOMPARE(saved.count("<w:tcFitText"), 1);
    }

    // A cell with fit text is drawn with each line spaced to fill the width the cell leaves it: a short line is stretched to the cell's two sides, a long one is squeezed into them and is
    // not wrapped (its row is as tall as a row of one line), and a cell without fit text is drawn as it was. The page is painted and its pixels are looked at.
    void aCellWithFitTextIsDrawnWithItsLineFillingTheCellAndNeverWrapping()
    {
        const QByteArray longText = "A very long line of words that would wrap";
        if (machineHasNoFonts()) QSKIP("this machine has no fonts: the ink of a line does not reach the end of the line it is laid out to");
        auto doc = open(makeDocx(fitTable({{true, "Fit me"}, {true, longText}, {false, "Fit me"}, {false, longText}}) + para("After")));
        QVERIFY(doc);
        const double scale = 4;
        const QImage img = pagePicture(*doc, 0, scale);
        auto blankDoc = open(makeDocx(fitTable({{true, ""}, {true, ""}, {false, ""}, {false, ""}}) + para("After")));
        QVERIFY(blankDoc);
        const QImage blank = pagePicture(*blankDoc, 0, scale);
        saveLook(img, QStringLiteral("fit-text-cells.png"));
        const QVector<QRectF> boxes = cellBoxes(*doc);
        QCOMPARE(boxes.size(), 4);
        const double room = 5;   // the cell's side margin, in points
        struct Ink { int left, right, top, bottom; };
        auto inkOf = [&](const QRectF &box) {
            const int l = int((box.left() + 1) * scale), r = int((box.right() - 1) * scale), t = int(box.top() * scale), b = int(box.bottom() * scale);
            const QPair<int, int> cols = inkColumns(img, blank, l, r, t, b);
            int top = -1, bottom = -1;
            for (int y = t; y < std::min(b, img.height()); ++y)
                for (int x = l; x < r; ++x)
                    if (img.pixel(x, y) != blank.pixel(x, y)) {
                        if (top < 0) top = y;
                        bottom = y;
                        break;
                    }
            return Ink{cols.first, cols.second, top, bottom};
        };
        const Ink shortFit = inkOf(boxes[0]), longFit = inkOf(boxes[1]), shortPlain = inkOf(boxes[2]), longPlain = inkOf(boxes[3]);
        const double slack = 2.5 * scale;   // (the side room of a letter, and the width of a stroke)
        // The short line is stretched from one side of the cell's text to the other.
        QVERIFY2(std::abs(shortFit.left - (boxes[0].left() + room) * scale) <= slack, qPrintable(QString::number(shortFit.left)));
        QVERIFY2(std::abs(shortFit.right - (boxes[0].right() - room) * scale) <= slack, qPrintable(QStringLiteral("right %1 of %2").arg(shortFit.right).arg((boxes[0].right() - room) * scale)));
        // The same words with no fit text take a third of that.
        QVERIFY(shortPlain.right < (boxes[2].left() + room + 60) * scale);
        // The long line is squeezed into the cell: one line high, between the two sides.
        QVERIFY2(std::abs(longFit.right - (boxes[1].right() - room) * scale) <= slack, qPrintable(QStringLiteral("right %1 of %2").arg(longFit.right).arg((boxes[1].right() - room) * scale)));
        QVERIFY(longFit.left >= (boxes[1].left() + room) * scale - slack);
        QVERIFY2(longFit.bottom - longFit.top < 20 * scale, "one line");
        QCOMPARE_GE(longPlain.bottom - longPlain.top, int(longFit.bottom - longFit.top) + int(8 * scale));   // (the plain cell wraps to more lines)
        // The row is as tall as the cell that wraps makes it, and the fitted cells' text stands at the top.
        QVERIFY(std::abs(shortFit.top - shortPlain.top) <= 2 * scale);
    }

    // The letters of a fitted line are counted as a person sees them: a letter with a mark on it is one, and a line of them fills the cell as a line of plain letters does. A line in a script
    // whose letters join is stretched between its words alone, and fills the cell as well.
    void aFittedLineOfMarkedLettersOrOfJoinedLettersFillsTheCell()
    {
        const QByteArray marked = "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81";   // eight letters, each with an acute mark
        const QByteArray joined = QString::fromUtf16(u"\u0645\u0631\u062D\u0628\u0627 \u0628\u0627\u0644\u0639\u0627\u0644\u0645").toUtf8();
        if (machineHasNoFonts()) QSKIP("this machine has no fonts: the ink of a line does not reach the end of the line it is laid out to");
        auto doc = open(makeDocx(fitTable({{true, "Plain"}, {true, marked}, {true, joined}}) + para("After")));
        QVERIFY(doc);
        const double scale = 4;
        const QImage img = pagePicture(*doc, 0, scale);
        auto blankDoc = open(makeDocx(fitTable({{true, ""}, {true, ""}, {true, ""}}) + para("After")));
        QVERIFY(blankDoc);
        const QImage blank = pagePicture(*blankDoc, 0, scale);
        saveLook(img, QStringLiteral("fit-text-marked-and-joined.png"));
        const QVector<QRectF> boxes = cellBoxes(*doc);
        QCOMPARE(boxes.size(), 3);
        const double room = 5, slack = 3.5 * scale;
        for (int i = 0; i < 3; ++i) {
            const QRectF &box = boxes[i];
            const QPair<int, int> cols = inkColumns(img, blank, int((box.left() + 1) * scale), int((box.right() - 1) * scale), int(box.top() * scale), int(box.bottom() * scale));
            QVERIFY2(cols.first >= 0, "there is ink");
            QVERIFY2(std::abs(cols.second - (box.right() - room) * scale) <= slack, qPrintable(QStringLiteral("cell %1: ink ends at %2 of %3").arg(i).arg(cols.second).arg((box.right() - room) * scale)));
        }
    }

    // Fit text is set in Table Properties (Cell), saved in the file as the one cell's, opened again with the box checked, and taken off again; each is one step that Undo takes back.
    void fitTextIsSetInTheCellTabSavedAndOpenedAgainAndTakenOff()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 900);
        w.show();
        w.setDocument(open(makeDocx(fitTable({{false, "One"}, {false, "Two"}}) + para("After"))), QString());
        QTextCursor c(w.document()->story());
        c.setPosition(w.document()->story()->toPlainText().indexOf(QLatin1String("One")) + 1);
        w.view()->setCursor(c);
        QVERIFY(!tablePropsAt(*w.document(), w.view()->cursor()).fitText);
        {
            DialogAnswer answer(QStringLiteral("tablePropertiesDialog"), [](QDialog *d) {
                auto *box = d->findChild<QCheckBox *>(QStringLiteral("fitText"));
                QVERIFY(box);
                QVERIFY(!box->isChecked());
                box->setChecked(true);
                if (auto *tabs = d->findChild<QTabWidget *>()) tabs->setCurrentIndex(3);   // (the Cell tab)
                saveLook(d->grab().toImage(), QStringLiteral("table-properties-fit-text.png"));
            });
            w.act(QStringLiteral("table.properties"))->trigger();
            QVERIFY(answer.answered);
        }
        QVERIFY(tablePropsAt(*w.document(), w.view()->cursor()).fitText);
        QByteArray saved = partOf(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QCOMPARE(saved.count("<w:tcFitText"), 1);
        QVERIFY(saved.indexOf("<w:tcFitText") < saved.indexOf("Two"));   // (the first cell's)
        // Opened again: the box is checked in the first cell and not in the second.
        {
            auto again = open(w.document()->toDocx());
            QVERIFY(again);
            QTextCursor a(again->story()), b(again->story());
            a.setPosition(again->story()->toPlainText().indexOf(QLatin1String("One")) + 1);
            b.setPosition(again->story()->toPlainText().indexOf(QLatin1String("Two")) + 1);
            QVERIFY(tablePropsAt(*again, a).fitText);
            QVERIFY(!tablePropsAt(*again, b).fitText);
        }
        // Taken off in the dialog: the file has none.
        {
            DialogAnswer answer(QStringLiteral("tablePropertiesDialog"), [](QDialog *d) {
                auto *box = d->findChild<QCheckBox *>(QStringLiteral("fitText"));
                QVERIFY(box && box->isChecked());
                box->setChecked(false);
            });
            w.act(QStringLiteral("table.properties"))->trigger();
            QVERIFY(answer.answered);
        }
        QVERIFY(!tablePropsAt(*w.document(), w.view()->cursor()).fitText);
        QCOMPARE(partOf(w.document()->toDocx(), QStringLiteral("/word/document.xml")).count("<w:tcFitText"), 0);
        // One step each.
        w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(tablePropsAt(*w.document(), w.view()->cursor()).fitText);
        w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(!tablePropsAt(*w.document(), w.view()->cursor()).fitText);
    }

    // Ctrl+drag keeps the selection there is and adds another; Ctrl+double-click adds a word; each range is painted selected; a click with Ctrl and no drag adds nothing; a plain click, or a key
    // that moves the caret, leaves all but the caret.
    void aPressWithCtrlAddsARangeAndEveryRangeIsPaintedSelected()
    {
        Words x;
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.takePlain();
        x.drag("alpha", Qt::NoModifier);
        QCOMPARE(x.selectedWords(), QStringList{QStringLiteral("alpha")});
        QVERIFY(!x.w.view()->hasMoreRanges());
        x.drag("delta", Qt::ControlModifier);
        QCOMPARE(x.selectedWords(), (QStringList{QStringLiteral("alpha"), QStringLiteral("delta")}));
        QVERIFY(x.w.view()->hasMoreRanges());
        QCOMPARE(x.w.view()->cursor().selectedText(), QStringLiteral("delta"));   // (the range made last is the cursor's)
        QTest::mouseDClick(x.w.view()->viewport(), Qt::LeftButton, Qt::ControlModifier, pointOf(x.w.view(), x.at("hotel") + 1));
        QCOMPARE(x.selectedWords(), (QStringList{QStringLiteral("alpha"), QStringLiteral("delta"), QStringLiteral("hotel")}));
        // A click with Ctrl and no drag, on a word, adds nothing and takes nothing.
        QTest::mouseClick(x.w.view()->viewport(), Qt::LeftButton, Qt::ControlModifier, pointOf(x.w.view(), x.at("bravo") + 1));
        QCOMPARE(x.selectedWords().size(), 3);
        // Every range is painted selected, and a word that is not selected is not.
        for (const char *word : {"alpha", "delta", "hotel"}) QVERIFY2(x.paintedSelected(word), word);
        QVERIFY(!x.paintedSelected("bravo"));
        QVERIFY(!x.paintedSelected("golf"));
        saveLook(x.w.view()->viewport()->grab().toImage(), QStringLiteral("three-ranges-selected.png"));
        // A range made over another is one with it.
        x.drag("alpha", Qt::ControlModifier);
        QCOMPARE(x.selectedWords().size(), 3);
        // A plain click leaves all but the caret.
        QTest::mouseClick(x.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, pointOf(x.w.view(), x.at("echo") + 1));
        QVERIFY(!x.w.view()->hasMoreRanges());
        QVERIFY(x.selectedWords().isEmpty());
        QVERIFY(!x.paintedSelected("alpha"));
        // A key that moves the caret does too.
        x.drag("alpha", Qt::NoModifier);
        x.drag("delta", Qt::ControlModifier);
        QTest::keyClick(x.w.view(), Qt::Key_Right);
        QVERIFY(!x.w.view()->hasMoreRanges());
    }

    // Bold, a bigger size, the font, and the color of the characters, and a highlight, are given to every range, as one step; Bold takes the look off all when all have it.
    void theLookOfCharactersIsGivenToEveryRangeAsOneStep()
    {
        Words x;
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.drag("alpha", Qt::NoModifier);
        x.drag("delta", Qt::ControlModifier);
        x.drag("hotel", Qt::ControlModifier);
        QCOMPARE(x.selectedWords().size(), 3);
        x.w.act(QStringLiteral("fmt.bold"))->trigger();
        for (const char *word : {"alpha", "delta", "hotel"}) QVERIFY2(x.bold(word), word);
        for (const char *word : {"bravo", "echo", "golf"}) QVERIFY2(!x.bold(word), word);
        QCOMPARE(x.selectedWords().size(), 3);   // (a command of the look leaves the ranges selected)
        x.w.act(QStringLiteral("edit.undo"))->trigger();
        for (const char *word : {"alpha", "delta", "hotel"}) QVERIFY2(!x.bold(word), word);
        QVERIFY(!x.w.document()->canUndo() || !x.bold("alpha"));
        // Some of the ranges bold already: Bold makes all of them bold (it does not turn each one over).
        x.w.act(QStringLiteral("edit.redo"))->trigger();
        QTextCursor one = x.range("alpha");
        write::setCharToggle(*x.w.document(), one, write::CharToggle::Bold, false);
        QVERIFY(!x.bold("alpha"));
        x.drag("alpha", Qt::NoModifier);
        x.drag("delta", Qt::ControlModifier);
        x.w.act(QStringLiteral("fmt.bold"))->trigger();
        QVERIFY(x.bold("alpha") && x.bold("delta"));
        x.w.act(QStringLiteral("fmt.bold"))->trigger();
        QVERIFY(!x.bold("alpha") && !x.bold("delta"));
        // The size, the font, and the color: from the ribbon's own boxes.
        auto sizeOf = [&](const char *word) { QTextCursor c(x.w.document()->story()); c.setPosition(x.at(word) + 1); return c.charFormat().fontPointSize(); };
        auto familyOf = [&](const char *word) { QTextCursor c(x.w.document()->story()); c.setPosition(x.at(word) + 1); return c.charFormat().fontFamilies().toStringList().value(0); };
        auto colorOf = [&](const char *word) { QTextCursor c(x.w.document()->story()); c.setPosition(x.at(word) + 1); return c.charFormat().foreground().color(); };
        const double was = sizeOf("alpha");
        x.w.act(QStringLiteral("fmt.grow"))->trigger();
        QVERIFY(sizeOf("alpha") > was && sizeOf("delta") > was);
        QCOMPARE(sizeOf("echo"), was);
        QVERIFY(!x.w.findChildren<FontCombo *>().isEmpty());
        for (FontCombo *f : x.w.findChildren<FontCombo *>()) Q_EMIT f->familyChosen(QStringLiteral("Courier New"));
        QCOMPARE(familyOf("alpha"), QStringLiteral("Courier New"));
        QCOMPARE(familyOf("delta"), QStringLiteral("Courier New"));
        QVERIFY(familyOf("echo") != QStringLiteral("Courier New"));
        QVERIFY(!x.w.findChildren<ColorButton *>().isEmpty());
        for (ColorButton *b : x.w.findChildren<ColorButton *>())
            if (b->accessibleName() == QCoreApplication::translate("jp::WriteWindow", "Font Color")) Q_EMIT b->colorPicked(ColorRef::rgb(QColor(200, 0, 0)));
        QCOMPARE(colorOf("alpha"), QColor(200, 0, 0));
        QCOMPARE(colorOf("delta"), QColor(200, 0, 0));
        QVERIFY(colorOf("echo") != QColor(200, 0, 0));
        // A highlight, through the view's one door for acting on every range.
        x.w.view()->forEachRange([&](QTextCursor &c) { write::setHighlight(*x.w.document(), c, QStringLiteral("yellow")); });
        auto highlighted = [&](const char *word) { QTextCursor c(x.w.document()->story()); c.setPosition(x.at(word) + 1); return !c.charFormat().stringProperty(tp::HighlightRefP).isEmpty(); };
        QVERIFY(highlighted("alpha") && highlighted("delta") && !highlighted("echo"));
        x.w.act(QStringLiteral("edit.undo"))->trigger();   // the highlight is one step
        QVERIFY(!highlighted("alpha") && !highlighted("delta"));
        QCOMPARE(colorOf("alpha"), QColor(200, 0, 0));
    }

    // A bigger size (Increase Font Size) is made to every range and is one step: one Undo takes it off all of them.
    void theSizeOfSeveralRangesIsOneStep()
    {
        Words x;
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.drag("alpha", Qt::NoModifier);
        x.drag("delta", Qt::ControlModifier);
        auto sizeOf = [&](const char *word) { QTextCursor c(x.w.document()->story()); c.setPosition(x.at(word) + 1); return c.charFormat().fontPointSize(); };
        const double was = sizeOf("alpha");
        x.w.act(QStringLiteral("fmt.grow"))->trigger();
        QVERIFY(sizeOf("alpha") > was);
        QVERIFY(sizeOf("delta") > was);
        QCOMPARE(sizeOf("echo"), was);
        x.w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(sizeOf("alpha"), was);
        QCOMPARE(sizeOf("delta"), was);
    }

    void theCommandsOfParagraphsAreMadeToEveryRangeAsOneStep_data()
    {
        QTest::addColumn<int>("which");
        const QVector<Case> cases = paragraphCases();
        for (int i = 0; i < cases.size(); ++i) QTest::newRow(cases[i].name) << i;
    }

    // Each is made to every one of several ranges, as one step: one Undo puts all of them back.
    void theCommandsOfParagraphsAreMadeToEveryRangeAsOneStep()
    {
        QFETCH(int, which);
        const Case k = paragraphCases().at(which);
        Words x(gapped());
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.w.ribbon()->buildAllTabs();   // (the fields and buttons of the other tabs are made when first shown)
        if (k.setup) k.setup(x);
        selectThree(x);
        const QVector<QTextFormat> before = lookOf(x);
        const QTextBlockFormat between = blockOf(x, "first").blockFormat();
        k.run(x);
        for (const char *word : {"alpha", "echo", "india"}) QVERIFY2(k.changed(x, word), qPrintable(QStringLiteral("%1: %2").arg(QLatin1String(k.name), QLatin1String(word))));
        QVERIFY2(blockOf(x, "first").blockFormat() == between, k.name);   // (a paragraph between the ranges is left as it was)
        const QVector<QTextFormat> after = lookOf(x);
        x.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY2(lookOf(x) == before, k.name);
        x.w.act(QStringLiteral("edit.redo"))->trigger();
        QVERIFY2(lookOf(x) == after, k.name);
    }

    // The Tabs box of the Paragraph box changes nothing by itself: Cancel in the Paragraph box leaves no stop, no new default distance, and no Undo step; with OK the stops go in with the rest of
    // the Paragraph box as one step, and the Tabs box opened again shows the stops chosen so far.
    void theTabsOfTheParagraphBoxAreSetOnlyWithItsOk()
    {
        Words x(gapped());
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.drag("alpha", Qt::NoModifier);
        WriteDoc &doc = *x.w.document();
        const QStringList stepsBefore = doc.undoNames(20);
        const int defaultBefore = doc.defaultTabStop();
        const auto setStop = [](QDialog *d, bool alsoDefault) {
            onDialog([d] { d->findChild<QPushButton *>(QStringLiteral("tabsButton"))->click(); }, QStringLiteral("tabsDialog"), [alsoDefault](QDialog *t) {
                t->findChild<QDoubleSpinBox *>(QStringLiteral("tabPosition"))->setValue(72.0);
                t->findChild<QPushButton *>(QStringLiteral("tabSet"))->click();
                if (alsoDefault) t->findChild<QDoubleSpinBox *>(QStringLiteral("defaultTabStop"))->setValue(18.0);
            });
        };
        onDialog([&] { x.w.act(QStringLiteral("para.dialog"))->trigger(); }, QStringLiteral("paragraphDialog"), [&](QDialog *d) {
            setStop(d, true);
            QVERIFY(write::tabStopsOf(blockOf(x, "alpha").blockFormat()).isEmpty());   // (nothing yet while the Paragraph box is open)
        }, false);
        QVERIFY(write::tabStopsOf(blockOf(x, "alpha").blockFormat()).isEmpty());
        QCOMPARE(doc.defaultTabStop(), defaultBefore);
        QCOMPARE(doc.undoNames(20), stepsBefore);

        // With OK: the stop and the indent go in together, and one Undo takes both back.
        int listed = -1;
        onDialog([&] { x.w.act(QStringLiteral("para.dialog"))->trigger(); }, QStringLiteral("paragraphDialog"), [&](QDialog *d) {
            setStop(d, true);
            onDialog([d] { d->findChild<QPushButton *>(QStringLiteral("tabsButton"))->click(); }, QStringLiteral("tabsDialog"), [&](QDialog *t) { listed = t->findChild<QListWidget *>(QStringLiteral("tabList"))->count(); });
            d->findChild<QDoubleSpinBox *>(QStringLiteral("left"))->setValue(36);
        });
        QCOMPARE(listed, 1);
        const QTextBlockFormat after = blockOf(x, "alpha").blockFormat();
        QCOMPARE(write::tabStopsOf(after).size(), 1);
        QVERIFY(qFuzzyCompare(after.leftMargin(), 36.0));
        QCOMPARE(doc.defaultTabStop(), 18 * 20);
        QCOMPARE(doc.undoNames(20).size(), stepsBefore.size() + 1);
        x.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(write::tabStopsOf(blockOf(x, "alpha").blockFormat()).isEmpty());
        QVERIFY(qFuzzyIsNull(blockOf(x, "alpha").blockFormat().leftMargin()));
        QCOMPARE(doc.defaultTabStop(), defaultBefore);
    }

    // Bullets and Numbering decide once for all the ranges: separate paragraphs become one list, numbered through; when some have the list already, all get it; when all have it, all lose it.
    void bulletsAndNumberingMakeOneListOfSeveralRanges()
    {
        Words x(gapped());
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        selectThree(x);
        x.w.act(QStringLiteral("para.numbers"))->trigger();
        QCOMPARE(write::paragraphNumberOf(blockOf(x, "alpha")), QStringLiteral("1"));
        QCOMPARE(write::paragraphNumberOf(blockOf(x, "echo")), QStringLiteral("2"));
        QCOMPARE(write::paragraphNumberOf(blockOf(x, "india")), QStringLiteral("3"));
        QVERIFY(write::listKindOf(*x.w.document(), blockOf(x, "first")) == write::ListKind::None);
        QVERIFY(write::listKindOf(*x.w.document(), blockOf(x, "second")) == write::ListKind::None);
        QCOMPARE(x.selectedWords().size(), 3);   // (the ranges stay selected)
        x.w.act(QStringLiteral("edit.undo"))->trigger();
        QTextCursor one = x.range("echo");
        write::setList(*x.w.document(), one, false, true);
        selectThree(x);
        x.w.act(QStringLiteral("para.bullets"))->trigger();
        for (const char *word : {"alpha", "echo", "india"}) QVERIFY2(write::listKindOf(*x.w.document(), blockOf(x, word)) == write::ListKind::Bullets, word);
        x.w.act(QStringLiteral("para.bullets"))->trigger();
        for (const char *word : {"alpha", "echo", "india"}) QVERIFY2(write::listKindOf(*x.w.document(), blockOf(x, word)) == write::ListKind::None, word);
    }

    // A paragraph that holds two of the ranges (or ranges that touch or overlap) is changed once: Increase Indent moves it 36 points, and a list item one level, as with one range.
    void aParagraphWithTwoRangesIsChangedOnce()
    {
        struct Pick {
            const char *name;
            std::function<void(Words &)> select;
        };
        const QVector<Pick> picks = {
            {"two words", [](Words &x) { x.drag("alpha", Qt::NoModifier); x.drag("bravo", Qt::ControlModifier); x.drag("india", Qt::ControlModifier); }},
            {"touching", [](Words &x) {
                 x.dragPositions(x.at("alpha"), x.at("bravo"), Qt::NoModifier);
                 x.dragPositions(x.at("bravo"), x.at("charlie"), Qt::ControlModifier);
                 x.drag("india", Qt::ControlModifier);
             }},
            {"overlapping", [](Words &x) {
                 x.dragPositions(x.at("alpha"), x.at("bravo") + 3, Qt::NoModifier);
                 x.dragPositions(x.at("bravo"), x.at("charlie"), Qt::ControlModifier);
                 x.drag("india", Qt::ControlModifier);
             }},
        };
        for (const Pick &p : picks)
            for (const bool listed : {false, true}) {
                const QString what = QStringLiteral("%1%2").arg(QLatin1String(p.name), listed ? QStringLiteral(", list items") : QString());
                Words x(gapped());
                QVERIFY(QTest::qWaitForWindowActive(&x.w));
                if (listed)
                    for (const char *word : {"alpha", "india"}) {
                        QTextCursor c = x.range(word);
                        write::setList(*x.w.document(), c, true, true);
                    }
                x.w.view()->paginateAll();
                p.select(x);
                QVERIFY2(x.w.view()->hasMoreRanges(), qPrintable(what));
                x.w.act(QStringLiteral("para.indentInc"))->trigger();
                for (const char *word : {"alpha", "india"}) {
                    const QTextBlockFormat bf = blockOf(x, word).blockFormat();
                    if (listed) QVERIFY2(bf.intProperty(prop::NumLevel) == 1, qPrintable(what + QLatin1String(": ") + QLatin1String(word)));
                    else QVERIFY2(qFuzzyCompare(bf.leftMargin(), 36.0), qPrintable(what + QLatin1String(": ") + QLatin1String(word)));
                }
            }
    }

    // A box opened on ranges that differ shows the value they do not share as blank (or partly checked): OK with nothing changed changes nothing, and a value chosen goes to every range,
    // the one made last too, though it had that value already.
    void theBoxesShowWhatTheRangesDoNotShareAsMixed()
    {
        const auto selectTwo = [](Words &x) {
            x.w.view()->paginateAll();   // (the words are where the change put them)
            x.drag("alpha", Qt::NoModifier);
            x.drag("india", Qt::ControlModifier);
            QCOMPARE(x.selectedWords().size(), 2);
        };
        const auto open = [](Words &x, const char *id, const char *box, const std::function<void(QDialog *)> &fill) {
            onDialog([&] { x.w.act(QString::fromLatin1(id))->trigger(); }, QString::fromLatin1(box), fill);
        };
        {   // Paragraph: the first is centered and indented, the last is not.
            Words x(gapped());
            QVERIFY(QTest::qWaitForWindowActive(&x.w));
            QTextCursor c = x.range("alpha");
            write::setAlignment(*x.w.document(), c, Qt::AlignHCenter);
            write::changeBlockFormat(*x.w.document(), c, [](QTextBlockFormat &bf) { bf.setLeftMargin(36); });
            selectTwo(x);
            const quint64 steps = x.w.document()->nextStepSerial();
            open(x, "para.dialog", "paragraphDialog", [](QDialog *d) {
                QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("alignment"))->currentIndex(), -1);
                QCOMPARE(d->findChild<QDoubleSpinBox *>(QStringLiteral("left"))->text().trimmed(), QString());
            });
            QCOMPARE(x.w.document()->nextStepSerial(), steps);
            QCOMPARE(blockOf(x, "alpha").blockFormat().alignment() & Qt::AlignHorizontal_Mask, Qt::AlignHCenter);
            open(x, "para.dialog", "paragraphDialog", [](QDialog *d) { d->findChild<QComboBox *>(QStringLiteral("alignment"))->setCurrentIndex(0); });
            for (const char *word : {"alpha", "india"}) QVERIFY2((blockOf(x, word).blockFormat().alignment() & Qt::AlignHorizontal_Mask) == Qt::AlignLeft, word);
            QCOMPARE(blockOf(x, "alpha").blockFormat().leftMargin(), 36.0);   // (a box left blank changes nothing)
            QCOMPARE(blockOf(x, "india").blockFormat().leftMargin(), 0.0);
        }
        {   // Font: the first is bold, the last is not.
            Words x(gapped());
            QVERIFY(QTest::qWaitForWindowActive(&x.w));
            QTextCursor c = x.range("alpha");
            write::setCharToggle(*x.w.document(), c, write::CharToggle::Bold, true);
            selectTwo(x);
            open(x, "fmt.fontDialog", "fontDialog", [](QDialog *d) { QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("fontStyle"))->currentIndex(), -1); });
            QVERIFY(x.bold("alpha"));
            open(x, "fmt.fontDialog", "fontDialog", [](QDialog *d) { d->findChild<QComboBox *>(QStringLiteral("fontStyle"))->setCurrentIndex(0); });
            QVERIFY(!x.bold("alpha"));
            QVERIFY(!x.bold("india"));
        }
        {   // Borders and Shading: the first has a top border, the last has none.
            Words x(gapped());
            QVERIFY(QTest::qWaitForWindowActive(&x.w));
            QTextCursor c = x.range("alpha");
            tp::ParaBox box;
            box.top = tp::BoxSide{QStringLiteral("single"), 4, 1, QColor()};
            write::setParagraphBox(*x.w.document(), c, box, write::boxpart::Top);
            selectTwo(x);
            open(x, "para.bordersShading", "paragraphBordersDialog", [](QDialog *d) { QCOMPARE(d->findChild<QCheckBox *>(QStringLiteral("top"))->checkState(), Qt::PartiallyChecked); });
            QVERIFY(write::paragraphBoxAt(QTextCursor(blockOf(x, "alpha"))).top.visible());
            open(x, "para.bordersShading", "paragraphBordersDialog", [](QDialog *d) { d->findChild<QCheckBox *>(QStringLiteral("top"))->setCheckState(Qt::Unchecked); });
            QVERIFY(!write::paragraphBoxAt(QTextCursor(blockOf(x, "alpha"))).top.visible());
        }
        {   // Tabs: the first has a stop, the last has none. The box lists the stops they share (none); Clear All, then OK in the Paragraph box, takes the first one's away.
            Words x(gapped());
            QVERIFY(QTest::qWaitForWindowActive(&x.w));
            QTextCursor c = x.range("alpha");
            write::TabStopEntry stop;
            stop.position = 72;
            write::setTabStops(*x.w.document(), c, {stop});
            selectTwo(x);
            const auto tabs = [&](const std::function<void(QDialog *)> &fill, bool ok) {
                onDialog([&] { x.w.act(QStringLiteral("para.dialog"))->trigger(); }, QStringLiteral("paragraphDialog"), [&](QDialog *d) {
                    onDialog([d] { d->findChild<QPushButton *>(QStringLiteral("tabsButton"))->click(); }, QStringLiteral("tabsDialog"), fill);
                }, ok);
            };
            tabs([](QDialog *t) { QCOMPARE(t->findChild<QListWidget *>(QStringLiteral("tabList"))->count(), 0); }, false);
            QCOMPARE(write::tabStopsOf(blockOf(x, "alpha").blockFormat()).size(), 1);
            tabs([](QDialog *t) { t->findChild<QPushButton *>(QStringLiteral("tabClearAll"))->click(); }, true);
            QCOMPARE(write::tabStopsOf(blockOf(x, "alpha").blockFormat()).size(), 0);
        }
    }

    // One selection over two paragraphs that differ is read the same way: the Paragraph box shows the alignment and indent they do not share as blank, OK with nothing changed
    // changes nothing, and a value chosen goes to both. A selection in one paragraph shows that paragraph's own values, as before.
    void oneSelectionOverParagraphsThatDifferShowsThemMixed()
    {
        Words x(gapped());
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        QTextCursor c = x.range("alpha");
        write::setAlignment(*x.w.document(), c, Qt::AlignHCenter);
        write::changeBlockFormat(*x.w.document(), c, [](QTextBlockFormat &bf) { bf.setLeftMargin(36); });
        x.w.view()->paginateAll();
        const auto open = [&](const std::function<void(QDialog *)> &fill) {
            onDialog([&] { x.w.act(QStringLiteral("para.dialog"))->trigger(); }, QStringLiteral("paragraphDialog"), fill);
        };
        x.drag("bravo", Qt::NoModifier);   // (one paragraph)
        QVERIFY(!x.w.view()->hasMoreRanges());
        open([](QDialog *d) {
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("alignment"))->currentIndex(), 1);
            QCOMPARE(d->findChild<QDoubleSpinBox *>(QStringLiteral("left"))->value(), 36.0);
            QVERIFY(!d->findChild<QDoubleSpinBox *>(QStringLiteral("left"))->text().trimmed().isEmpty());
        });
        x.dragPositions(x.at("bravo"), x.at("first") + 5, Qt::NoModifier);   // (one selection, two paragraphs)
        QVERIFY(!x.w.view()->hasMoreRanges());
        const quint64 steps = x.w.document()->nextStepSerial();
        open([](QDialog *d) {
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("alignment"))->currentIndex(), -1);
            QCOMPARE(d->findChild<QDoubleSpinBox *>(QStringLiteral("left"))->text().trimmed(), QString());
        });
        QCOMPARE(x.w.document()->nextStepSerial(), steps);
        QCOMPARE(blockOf(x, "alpha").blockFormat().alignment() & Qt::AlignHorizontal_Mask, Qt::AlignHCenter);
        QCOMPARE(blockOf(x, "first").blockFormat().leftMargin(), 0.0);
        open([](QDialog *d) {
            d->findChild<QComboBox *>(QStringLiteral("alignment"))->setCurrentIndex(2);
            d->findChild<QDoubleSpinBox *>(QStringLiteral("left"))->setValue(18);
        });
        for (const char *word : {"alpha", "first"}) {
            QVERIFY2((blockOf(x, word).blockFormat().alignment() & Qt::AlignHorizontal_Mask) == Qt::AlignRight, word);
            QVERIFY2(qFuzzyCompare(blockOf(x, word).blockFormat().leftMargin(), 18.0), word);
        }
        QVERIFY(blockOf(x, "delta").blockFormat().leftMargin() < 1);   // (a paragraph outside the selection is left alone)
    }

    // A range in a table's cell is changed with the others, and a paragraph whose look a locked content control keeps is not; with Track Changes on, each paragraph changed has
    // one record of its change; the step has the name the command has with one range.
    void severalRangesReachACellPassALockedParagraphAndAreRecordedOnce()
    {
        QString name;
        {
            Words one(gapped());
            QVERIFY(QTest::qWaitForWindowActive(&one.w));
            one.drag("alpha", Qt::NoModifier);
            one.w.act(QStringLiteral("fmt.alignCenter"))->trigger();
            name = one.w.document()->undoNames(1).value(0);
            QVERIFY(!name.isEmpty());
        }
        const QByteArray locked = "<w:p><w:r><w:t xml:space=\"preserve\">delta </w:t></w:r><w:sdt><w:sdtPr><w:lock w:val=\"contentLocked\"/><w:text/></w:sdtPr><w:sdtContent><w:r><w:t>echo</w:t></w:r></w:sdtContent></w:sdt>"
                                  "<w:r><w:t xml:space=\"preserve\"> foxtrot</w:t></w:r></w:p>";
        const QByteArray cell = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"4000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"4000\" w:type=\"dxa\"/></w:tcPr>"
                                + para("golf hotel india") + "</w:tc></w:tr></w:tbl>" + para("after");
        Words x(para("alpha bravo charlie") + locked + cell);
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.w.document()->setTrackChanges(true);
        x.drag("alpha", Qt::NoModifier);
        x.drag("bravo", Qt::ControlModifier);
        x.drag("echo", Qt::ControlModifier);
        x.drag("hotel", Qt::ControlModifier);
        QCOMPARE(x.selectedWords().size(), 4);
        const int steps = int(x.w.document()->undoNames(100000).size());
        x.w.act(QStringLiteral("fmt.alignCenter"))->trigger();
        QCOMPARE(int(x.w.document()->undoNames(100000).size()), steps + 1);
        QCOMPARE(x.w.document()->undoNames(1).value(0), name);
        const auto alignOf = [&](const char *word) { return blockOf(x, word).blockFormat().alignment() & Qt::AlignHorizontal_Mask; };
        QCOMPARE(alignOf("alpha"), Qt::AlignHCenter);
        QCOMPARE(alignOf("hotel"), Qt::AlignHCenter);
        QVERIFY(alignOf("echo") != Qt::AlignHCenter);
        const QByteArray xml = partOf(x.w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(xml.count("<w:pPrChange") == 2, xml.constData());
        x.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(alignOf("alpha") != Qt::AlignHCenter && alignOf("hotel") != Qt::AlignHCenter);
    }

    // Numbering with several ranges numbers them through when the first is a list item already, at the level the first one has.
    void numberingRunsThroughRangesThatAreListedAlready()
    {
        {
            Words x(gapped());
            QVERIFY(QTest::qWaitForWindowActive(&x.w));
            QTextCursor c = x.range("alpha");
            write::setList(*x.w.document(), c, true, true);
            x.w.view()->paginateAll();
            selectThree(x);
            x.w.act(QStringLiteral("para.numbers"))->trigger();
            QCOMPARE(write::paragraphNumberOf(blockOf(x, "alpha")), QStringLiteral("1"));
            QCOMPARE(write::paragraphNumberOf(blockOf(x, "echo")), QStringLiteral("2"));
            QCOMPARE(write::paragraphNumberOf(blockOf(x, "india")), QStringLiteral("3"));
        }
        {   // The first range joins the list just before it, at its level: the others join it there too.
            Words x(gapped());
            QVERIFY(QTest::qWaitForWindowActive(&x.w));
            QTextCursor c = x.range("first");
            write::setList(*x.w.document(), c, true, true);
            write::setListLevel(*x.w.document(), c, 1);
            x.w.view()->paginateAll();
            x.drag("echo", Qt::NoModifier);
            x.drag("india", Qt::ControlModifier);
            x.w.act(QStringLiteral("para.numbers"))->trigger();
            const QTextBlockFormat gap = blockOf(x, "first").blockFormat(), echo = blockOf(x, "echo").blockFormat(), india = blockOf(x, "india").blockFormat();
            QCOMPARE(echo.intProperty(prop::NumId), gap.intProperty(prop::NumId));
            QCOMPARE(india.intProperty(prop::NumId), gap.intProperty(prop::NumId));
            QCOMPARE(echo.intProperty(prop::NumLevel), 1);
            QCOMPARE(india.intProperty(prop::NumLevel), 1);
        }
    }

    // A later range whose paragraph is a list item already keeps its own level when Numbering joins it to the first range's list; its other paragraphs take that list's level.
    void numberingKeepsTheLevelOfAParagraphListedAlready()
    {
        Words x(gapped());
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        QTextCursor c = x.range("echo");
        write::setList(*x.w.document(), c, true, true);
        write::setListLevel(*x.w.document(), c, 2);
        x.w.view()->paginateAll();
        x.drag("alpha", Qt::NoModifier);
        x.dragPositions(x.at("echo"), x.at("second") + 6, Qt::ControlModifier);   // (a list item and the paragraph after it)
        QCOMPARE(x.selectedWords().size(), 2);
        x.w.act(QStringLiteral("para.numbers"))->trigger();
        const QTextBlockFormat alpha = blockOf(x, "alpha").blockFormat(), echo = blockOf(x, "echo").blockFormat(), gap = blockOf(x, "second").blockFormat();
        QCOMPARE(echo.intProperty(prop::NumId), alpha.intProperty(prop::NumId));
        QCOMPARE(gap.intProperty(prop::NumId), alpha.intProperty(prop::NumId));
        QCOMPARE(alpha.intProperty(prop::NumLevel), 0);
        QCOMPARE(echo.intProperty(prop::NumLevel), 2);
        QCOMPARE(gap.intProperty(prop::NumLevel), 0);
    }

    // Set Numbering Value acts on the ranges that are numbered, whichever was made last, and offers to continue the list before when it can for one of them.
    void setNumberingValueActsOnTheNumberedRanges()
    {
        {
            Words x(gapped());
            QVERIFY(QTest::qWaitForWindowActive(&x.w));
            QTextCursor c = x.range("alpha");
            write::setList(*x.w.document(), c, true, true);
            x.w.view()->paginateAll();
            x.drag("alpha", Qt::NoModifier);
            x.drag("india", Qt::ControlModifier);   // (the range made last is not numbered)
            x.w.refreshNow();
            QTRY_VERIFY(x.w.act(QStringLiteral("list.setValue"))->isEnabled());
            onDialog([&] { x.w.act(QStringLiteral("list.setValue"))->trigger(); }, QStringLiteral("setNumberingValueDialog"), [](QDialog *d) {
                d->findChild<QCheckBox *>(QStringLiteral("setValue"))->setChecked(true);
                d->findChild<QSpinBox *>(QStringLiteral("numberValue"))->setValue(9);
            });
            QCOMPARE(write::paragraphNumberOf(blockOf(x, "alpha")), QStringLiteral("9"));
            QVERIFY(write::listKindOf(*x.w.document(), blockOf(x, "india")) == write::ListKind::None);
        }
        {   // Two lists of one kind: the second can continue the first, though the range made last (in the first) cannot.
            Words x(gapped());
            QVERIFY(QTest::qWaitForWindowActive(&x.w));
            for (const char *word : {"alpha", "echo"}) {
                QTextCursor c = x.range(word);
                write::setList(*x.w.document(), c, true, true);
            }
            QCOMPARE(write::paragraphNumberOf(blockOf(x, "echo")), QStringLiteral("1"));
            x.w.view()->paginateAll();
            x.drag("echo", Qt::NoModifier);
            x.drag("alpha", Qt::ControlModifier);
            x.w.refreshNow();
            QTRY_VERIFY(x.w.act(QStringLiteral("list.setValue"))->isEnabled());
            bool offered = false;
            onDialog([&] { x.w.act(QStringLiteral("list.setValue"))->trigger(); }, QStringLiteral("setNumberingValueDialog"), [&](QDialog *d) {
                auto *again = d->findChild<QRadioButton *>(QStringLiteral("continuePreviousList"));
                offered = again->isEnabled();
                again->setChecked(true);
                d->findChild<QCheckBox *>(QStringLiteral("setValue"))->setChecked(false);
            });
            QVERIFY(offered);
            QCOMPARE(write::paragraphNumberOf(blockOf(x, "alpha")), QStringLiteral("1"));
            QCOMPARE(write::paragraphNumberOf(blockOf(x, "echo")), QStringLiteral("2"));
        }
    }

    // A picture bullet is kept in the document's numbering, not its text: making it leaves the ranges selected, so a picture chosen in Define New Bullet goes to all of them.
    void aPictureBulletLeavesTheRangesSelected()
    {
        Words x(gapped());
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        selectThree(x);
        QImage dot(8, 8, QImage::Format_ARGB32);
        dot.fill(Qt::red);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        dot.save(&buffer, "PNG");
        QVERIFY(x.w.document()->addPictureBullet(png) >= 0);
        QVERIFY(x.w.view()->hasMoreRanges());
        QCOMPARE(x.selectedWords().size(), 3);
    }

    // With several ranges selected, every way of pasting is refused: nothing changes, no step is made, and the person is told to select one place. With one range, Paste works as before.
    void pasteIsRefusedWithSeveralRanges()
    {
        const ClipboardKeeper keeper;
        Words x;
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        QApplication::clipboard()->setText(QStringLiteral("pasted"));
        const QString message = QCoreApplication::translate("jp::write::PageView", "Select one place to paste into.");
        for (const char *id : {"edit.paste", "edit.pasteText", "edit.pasteListContinue", "edit.pasteSpecial"}) {
            x.drag("alpha", Qt::NoModifier);
            x.drag("echo", Qt::ControlModifier);
            x.drag("india", Qt::ControlModifier);
            QCOMPARE(x.selectedWords().size(), 3);
            x.w.statusBar()->clearMessage();
            const quint64 steps = x.w.document()->nextStepSerial();
            QSignalSpy told(x.w.view(), &write::PageView::notice);
            // (Paste Special asks first: a box that opens is closed again, and must not have opened.)
            bool boxOpened = false;
            QTimer closer;
            closer.setInterval(0);
            QObject::connect(&closer, &QTimer::timeout, [&] {
                if (auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                    boxOpened = true;
                    d->reject();
                }
            });
            closer.start();
            x.w.act(QString::fromLatin1(id))->trigger();
            closer.stop();
            QVERIFY2(!boxOpened, id);
            QCOMPARE(x.w.document()->story()->toPlainText(), x.text);
            QCOMPARE(x.w.document()->nextStepSerial(), steps);
            QVERIFY(!x.w.document()->canUndo());
            QVERIFY2(told.count() == 1, id);
            QCOMPARE(told.at(0).at(0).toString(), message);
            QCOMPARE(x.w.statusBar()->currentMessage(), message);
            QCOMPARE(x.selectedWords().size(), 3);
        }
        x.drag("alpha", Qt::NoModifier);
        x.w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(x.w.document()->story()->toPlainText(), QStringLiteral("pasted bravo charlie\ndelta echo foxtrot\ngolf hotel india"));
    }

    // Copy takes the ranges in the order of the document, with a paragraph break between them, whichever was selected first; Cut takes them all out as one step.
    void copyTakesTheRangesInDocumentOrderAndCutTakesThemAllOutAsOneStep()
    {
        const ClipboardGuard clipboardGuard;
        Words x;
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        QApplication::clipboard()->clear();
        x.drag("hotel", Qt::NoModifier);   // (selected first, last in the document)
        x.drag("bravo", Qt::ControlModifier);
        x.drag("delta", Qt::ControlModifier);
        QCOMPARE(x.selectedWords(), (QStringList{QStringLiteral("bravo"), QStringLiteral("delta"), QStringLiteral("hotel")}));
        x.w.refreshNow();
        QVERIFY(x.w.act(QStringLiteral("edit.copy"))->isEnabled());
        x.w.act(QStringLiteral("edit.copy"))->trigger();
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("bravo\ndelta\nhotel"));
        QVERIFY(x.w.view()->hasMoreRanges());   // (copy leaves the selection)
        x.w.act(QStringLiteral("edit.cut"))->trigger();
        QCOMPARE(x.w.document()->story()->toPlainText(), QStringLiteral("alpha  charlie\n echo foxtrot\ngolf  india"));
        QVERIFY(!x.w.view()->hasMoreRanges());
        x.w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(x.w.document()->story()->toPlainText(), x.text);
        QApplication::clipboard()->clear();
    }

    // Delete and Backspace take out every range, and a letter typed takes the place of every range, each as one step; the caret is then one place, after the last.
    void deleteBackspaceAndTypingActOnEveryRangeAsOneStep()
    {
        for (int how = 0; how < 3; ++how) {   // 0 Delete, 1 Backspace, 2 a letter
            Words x;
            QVERIFY(QTest::qWaitForWindowActive(&x.w));
            x.drag("alpha", Qt::NoModifier);
            x.drag("echo", Qt::ControlModifier);
            x.drag("india", Qt::ControlModifier);
            QCOMPARE(x.selectedWords().size(), 3);
            QTest::keyClick(x.w.view(), how == 0 ? Qt::Key_Delete : how == 1 ? Qt::Key_Backspace : Qt::Key_Z);
            const QString expect = how == 2 ? QStringLiteral("z bravo charlie\ndelta z foxtrot\ngolf hotel z") : QStringLiteral(" bravo charlie\ndelta  foxtrot\ngolf hotel ");
            QCOMPARE(x.w.document()->story()->toPlainText(), expect);
            QVERIFY(!x.w.view()->hasMoreRanges());
            QVERIFY(!x.w.view()->cursor().hasSelection());
            QCOMPARE(x.w.view()->cursor().position(), int(expect.size()) - (how == 2 ? 0 : 0));   // (after the last range's place: the end of the text)
            x.w.act(QStringLiteral("edit.undo"))->trigger();
            QCOMPARE(x.w.document()->story()->toPlainText(), x.text);
            x.w.act(QStringLiteral("edit.redo"))->trigger();
            QCOMPARE(x.w.document()->story()->toPlainText(), expect);
        }
    }

    // A range that holds a whole table keeps it as a table through Copy, Cut, and Paste (it is not made its words, silently or otherwise); undo puts the cut back whole.
    void aTableInOneOfSeveralRangesStaysATableThroughCopyAndCut()
    {
        const ClipboardGuard clipboardGuard;
        const QByteArray body = para("alpha bravo") + fitTable({{false, "red"}, {false, "blue"}}) + para("tail words");
        for (int cut = 0; cut < 2; ++cut) {
            Words x(body);
            QVERIFY(QTest::qWaitForWindowActive(&x.w));
            QApplication::clipboard()->clear();
            auto tables = [&] { return partOf(x.w.document()->toDocx(), QStringLiteral("/word/document.xml")).count("<w:tbl>"); };
            QCOMPARE(tables(), 1);
            x.drag("alpha", Qt::NoModifier);
            x.dragPositions(x.at("red"), x.at("tail"), Qt::ControlModifier);
            QCOMPARE(x.selectedWords().size(), 2);
            x.w.refreshNow();
            x.w.act(cut ? QStringLiteral("edit.cut") : QStringLiteral("edit.copy"))->trigger();
            QCOMPARE(tables(), cut ? 0 : 1);
            const QString after = x.w.document()->story()->toPlainText();
            QCOMPARE(after.contains(QLatin1String("alpha")), !cut);
            QTest::mouseClick(x.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, pointOf(x.w.view(), after.indexOf(QLatin1String("tail")) + 2));
            x.w.act(QStringLiteral("edit.paste"))->trigger();
            QCOMPARE(tables(), 1 + (cut ? 0 : 1));
            const QString pasted = x.w.document()->story()->toPlainText();
            QVERIFY(pasted.contains(QLatin1String("red")) && pasted.contains(QLatin1String("blue")) && pasted.contains(QLatin1String("alpha")));
            x.w.act(QStringLiteral("edit.undo"))->trigger();
            QCOMPARE(x.w.document()->story()->toPlainText(), after);
            if (cut) {
                x.w.act(QStringLiteral("edit.undo"))->trigger();
                QCOMPARE(x.w.document()->story()->toPlainText(), x.text);
                QCOMPARE(tables(), 1);
            }
            QApplication::clipboard()->clear();
        }
    }

    // A document swapped under the view takes the ranges with it: they were cursors of the story that went, and a Delete would reach the new one.
    void theRangesAreGoneWhenTheViewIsGivenAnotherDocument()
    {
        Words x;
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.drag("alpha", Qt::NoModifier);
        x.drag("hotel", Qt::ControlModifier);
        QVERIFY(x.w.view()->hasMoreRanges());
        x.w.setDocument(open(makeDocx(para("fresh words here"))), QString());
        x.w.view()->paginateAll();
        QVERIFY(!x.w.view()->hasMoreRanges());
        QVERIFY(x.w.view()->selectedRanges().isEmpty());
        QVERIFY(!x.w.view()->cursor().hasSelection());
        QTest::keyClick(x.w.view(), Qt::Key_Z);
        QCOMPARE(x.w.document()->story()->toPlainText(), QStringLiteral("zfresh words here"));
    }

    // A command that does not act on every range leaves none of the others to be taken out by a later Delete: Center is made to every paragraph the ranges are in (one step) and they stay
    // selected; a change of case is not, and the ranges are gone, so that Delete takes out only what is still painted selected.
    void aCommandThatIsNotMadeToEveryRangeLeavesNoneOfTheOthersToBeDeleted()
    {
        auto alignOf = [](Words &x, const char *word) {
            QTextCursor c(x.w.document()->story());
            c.setPosition(x.at(word) + 1);
            return c.blockFormat().alignment();
        };
        {   // Center: every range's paragraph, one step, ranges kept.
            Words x;
            QVERIFY(QTest::qWaitForWindowActive(&x.w));
            x.drag("alpha", Qt::NoModifier);
            x.drag("hotel", Qt::ControlModifier);
            const Qt::Alignment was = alignOf(x, "echo");
            x.w.act(QStringLiteral("fmt.alignCenter"))->trigger();
            QVERIFY(alignOf(x, "alpha") & Qt::AlignHCenter);
            QVERIFY(alignOf(x, "hotel") & Qt::AlignHCenter);
            QCOMPARE(alignOf(x, "echo"), was);
            QCOMPARE(x.selectedWords().size(), 2);
            x.w.act(QStringLiteral("edit.undo"))->trigger();
            QVERIFY(!(alignOf(x, "alpha") & Qt::AlignHCenter) && !(alignOf(x, "hotel") & Qt::AlignHCenter));
        }
        {   // A change of case: not made to every range, so the others are let go first.
            Words x;
            QVERIFY(QTest::qWaitForWindowActive(&x.w));
            x.takePlain();
            x.drag("alpha", Qt::NoModifier);
            x.drag("hotel", Qt::ControlModifier);
            x.w.act(QStringLiteral("fmt.case.upper"))->trigger();
            QVERIFY(!x.w.view()->hasMoreRanges());
            QVERIFY(!x.paintedSelected("alpha"));
            QTest::keyClick(x.w.view(), Qt::Key_Delete);
            QVERIFY2(x.w.document()->story()->toPlainText().contains(QLatin1String("alpha")), "alpha was not selected");
        }
    }

    // A press with Ctrl whose release never comes (the window loses the keyboard, or the pointer leaves with no button down) is over: the ranges are not kept by it for ever.
    void aLostReleaseOfACtrlPressDoesNotKeepTheRangesForEver()
    {
        for (int how = 0; how < 2; ++how) {   // 0 the window loses focus, 1 the pointer leaves
            Words x;
            QVERIFY(QTest::qWaitForWindowActive(&x.w));
            x.drag("alpha", Qt::NoModifier);
            QWidget *vp = x.w.view()->viewport();
            const QPoint a = pointOf(x.w.view(), x.at("delta"));
            send(vp, QEvent::MouseButtonPress, a, Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
            send(vp, QEvent::MouseMove, pointOf(x.w.view(), x.at("delta") + 3), Qt::LeftButton, Qt::NoButton, Qt::ControlModifier);
            QVERIFY(x.w.view()->hasMoreRanges());
            if (how == 0) {
                QFocusEvent out(QEvent::FocusOut, Qt::ActiveWindowFocusReason);
                QCoreApplication::sendEvent(x.w.view(), &out);
            } else {
                QEvent leave(QEvent::Leave);
                QCoreApplication::sendEvent(vp, &leave);
            }
            QTest::keyClick(x.w.view(), Qt::Key_Right);
            QVERIFY2(!x.w.view()->hasMoreRanges(), how == 0 ? "focus out" : "leave");
        }
    }

    // Typed over several ranges, a quote is made a smart quote as at one caret (and a letter typed with AltGr, Ctrl and Alt held together, goes in every range, not in one).
    void typingOverSeveralRangesIsAutoCorrectedAndAltGrTypesInEveryRange()
    {
        Words x;
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.drag("alpha", Qt::NoModifier);
        x.drag("hotel", Qt::ControlModifier);
        QTest::keyClick(x.w.view(), Qt::Key_QuoteDbl, Qt::ShiftModifier, 0);
        const QString quoted = x.w.document()->story()->toPlainText();
        QVERIFY2(!quoted.contains(QLatin1Char('"')), qPrintable(quoted));
        QCOMPARE(quoted.count(QChar(0x201C)), 2);
        QCOMPARE(quoted.count(QChar(0x201C)) + quoted.count(QChar(0x201D)), 2);
        x.w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(x.w.document()->story()->toPlainText(), x.text);
        // AltGr.
        x.drag("alpha", Qt::NoModifier);
        x.drag("hotel", Qt::ControlModifier);
        QKeyEvent press(QEvent::KeyPress, Qt::Key_Q, Qt::ControlModifier | Qt::AltModifier, QStringLiteral("@"));
        QCoreApplication::sendEvent(x.w.view(), &press);
        QCOMPARE(x.w.document()->story()->toPlainText(), QStringLiteral("@ bravo charlie\ndelta echo foxtrot\ngolf @ india"));
        QVERIFY(!x.w.view()->hasMoreRanges());
    }

    // Two sections with different top margins: the edge dragged on a page of the second is that section's, drawn where its text begins, and the first section is left as it was (the caret
    // stays in the first).
    void theVerticalRulerActsOnTheSectionOfThePageThatIsDragged()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 900);
        w.show();
        QByteArray body;
        for (int i = 0; i < 70; ++i) body += para("First part line " + QByteArray::number(i));
        body += "<w:p><w:pPr><w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr></w:pPr></w:p>";
        for (int i = 0; i < 30; ++i) body += para("Second part line " + QByteArray::number(i));
        w.setDocument(open(makeDocx(body, "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"2160\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>")), QString());
        w.view()->paginateAll();
        w.act(QStringLiteral("view.verticalRuler"))->trigger();
        auto *ruler = w.findChild<write::VerticalRuler *>(QStringLiteral("verticalRuler"));
        QVERIFY(ruler);
        QCOMPARE(w.document()->sectionProps(0).top, 1440);
        QCOMPARE(w.document()->sectionProps(1).top, 2160);
        QCOMPARE(w.view()->cursorSection(), 0);
        int second = -1;
        for (int i = 0; i < w.view()->pageCount() && second < 0; ++i)
            if (w.document()->pager().page(i).start.section == 1) second = i;
        QVERIFY(second > 0);
        w.view()->goToPage(second);
        QTRY_VERIFY(!w.view()->pageRect(second).isNull());
        const double scale = w.view()->zoom() * 96.0 / 72.0;
        double topRow = 0, headerRow = 0;
        QVERIFY(ruler->markerRow(write::VerticalRuler::Marker::TopMargin, second, &topRow));
        QVERIFY(ruler->markerRow(write::VerticalRuler::Marker::HeaderDistance, second, &headerRow));
        QVERIFY2(std::abs((topRow - headerRow) - (108 - 36) * scale) < 1.5, "the edge is drawn where the second section's text begins");
        double textTop = 0, textBottom = 0;
        QVERIFY(ruler->textAreaOf(second, &textTop, &textBottom));
        QVERIFY(std::abs(textTop - topRow) < 1.5);
        // Dragged 18 points down: the second section's margin is the one that changes.
        send(ruler, QEvent::MouseButtonPress, QPointF(write::VerticalRuler::kWidth / 2.0, topRow), Qt::LeftButton, Qt::LeftButton);
        QVERIFY(ruler->dragging());
        send(ruler, QEvent::MouseMove, QPointF(write::VerticalRuler::kWidth / 2.0, topRow + 18 * scale), Qt::LeftButton, Qt::NoButton);
        send(ruler, QEvent::MouseButtonRelease, QPointF(write::VerticalRuler::kWidth / 2.0, topRow + 18 * scale), Qt::NoButton, Qt::LeftButton);
        QCOMPARE(w.document()->sectionProps(0).top, 1440);
        QCOMPARE(w.document()->sectionProps(1).top, 2160 + 360);
        w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(w.document()->sectionProps(1).top, 2160);
    }

    // The ruler looks for the marker under the pointer from the first page on show, not from the first page of the document: the first page on show follows the scroll, and a marker on
    // a page far down is found. (A guard: the cost itself is not timed.)
    void theVerticalRulerLooksForAMarkerFromTheFirstPageOnShow()
    {
        Win win(false, 700);
        write::PageView *view = win.w.view();
        QVERIFY(view->pageCount() >= 6);
        QCOMPARE(view->firstPageOnShow(), 0);
        const int last = view->pageCount() - 1;
        view->goToPage(last);
        QTRY_VERIFY(!view->pageRect(last).isNull() && view->firstPageOnShow() >= last - 2);
        QVERIFY(view->firstPageOnShow() <= last);
        double row = 0;
        QVERIFY(win.ruler->markerRow(write::VerticalRuler::Marker::TopMargin, last, &row));
        int page = -1;
        QCOMPARE(win.ruler->markerAt(QPointF(write::VerticalRuler::kWidth / 2.0, row), &page), write::VerticalRuler::Marker::TopMargin);
        QCOMPARE(page, last);
        view->verticalScrollBar()->setValue(0);
        QTRY_COMPARE(view->firstPageOnShow(), 0);
    }

    // F8 extend mode (built before this round): the same keys and clicks still work, and a Ctrl+drag during it is the ordinary extend-with-a-click, not a new range.
    void extendModeAndSeveralRangesDoNotMixUp()
    {
        Words x;
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.drag("alpha", Qt::NoModifier);
        x.drag("delta", Qt::ControlModifier);
        QTest::keyClick(x.w.view(), Qt::Key_F8);
        QVERIFY(x.w.view()->extendMode());
        QVERIFY(!x.w.view()->hasMoreRanges());   // (a key that is not a move of the ranges leaves the others)
        QTest::keyClick(x.w.view(), Qt::Key_Escape);
        QVERIFY(!x.w.view()->extendMode());
    }

    // ---- Select Text with Similar Formatting

    // Three bold red words among plain text are all selected from one of them (the same paragraph style, character style, and direct look); the plain words and a bold word of another color are not.
    void similarFormattingSelectsEveryWordWithTheSameLook()
    {
        Words x(paraOfRuns(runOf("plain ") + runOf("apple", kBoldRed) + runOf(" text ") + runOf("berry", "<w:b/>")) + paraOfRuns(runOf("mild ") + runOf("cherry", kBoldRed)) +
                paraOfRuns(runOf("dull ") + runOf("damson", kBoldRed) + runOf(" end")));
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.w.view()->setCursor(x.range("cherry"));
        QVERIFY(x.w.act(QStringLiteral("edit.selectSimilar"))->isEnabled());
        x.w.act(QStringLiteral("edit.selectSimilar"))->trigger();
        QCOMPARE(x.selectedWords(), (QStringList{QStringLiteral("apple"), QStringLiteral("cherry"), QStringLiteral("damson")}));
        QVERIFY(x.w.view()->hasMoreRanges());
        // The first match at or after the caret is the cursor's own (the caret was on "cherry", so that one; from before it, "apple").
        QCOMPARE(x.w.view()->cursor().selectedText(), QStringLiteral("cherry"));
        // A caret in plain text selects the plain stretches, not the red ones.
        x.w.view()->setCursor(x.range("plain"));
        x.w.act(QStringLiteral("edit.selectSimilar"))->trigger();
        const QStringList plain = x.selectedWords();
        QVERIFY(plain.contains(QStringLiteral("plain ")));
        QVERIFY(!plain.join(QString()).contains(QLatin1String("apple")));
        QVERIFY(!plain.join(QString()).contains(QLatin1String("berry")));
    }

    // A word with the same direct look in a paragraph of another style is not the same look.
    void similarFormattingNeedsTheSameParagraphStyle()
    {
        Words x(paraOfRuns(runOf("apple", kBoldRed)) + paraOfRuns(runOf("grape", kBoldRed), "Heading2") + paraOfRuns(runOf("berry", kBoldRed)));
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.w.view()->setCursor(x.range("apple"));
        x.w.act(QStringLiteral("edit.selectSimilar"))->trigger();
        QCOMPARE(x.selectedWords(), (QStringList{QStringLiteral("apple"), QStringLiteral("berry")}));
    }

    // Two runs that touch and look the same are one range (here they differ only in the language they are marked with, which is not part of the look); a range stops at the end of a paragraph.
    void similarFormattingJoinsRunsThatTouchAndStopsAtTheParagraphEnd()
    {
        Words x(paraOfRuns(runOf("ab", kBoldRed + "<w:lang w:val=\"en-US\"/>") + runOf("cd", kBoldRed + "<w:lang w:val=\"fr-FR\"/>")) + paraOfRuns(runOf("ef", kBoldRed)));
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        int fragments = 0;
        for (QTextBlock::iterator it = x.w.document()->story()->begin().begin(); !it.atEnd(); ++it) ++fragments;
        QVERIFY2(fragments == 2, "the two runs are two pieces of the paragraph");
        // (The view's list joins ranges that touch, so the matcher's own list is looked at.)
        const SimilarText found = similarFormatting(*x.w.document(), x.range("ab"));
        const int ab = x.at("ab"), ef = x.at("ef");
        QCOMPARE(found.ranges, (QVector<QPair<int, int>>{{ab, ab + 4}, {ef, ef + 2}}));
        QVERIFY(!found.tooMany && !found.tooLong);
        x.w.view()->setCursor(x.range("ab"));
        x.w.act(QStringLiteral("edit.selectSimilar"))->trigger();
        QCOMPARE(x.selectedWords(), (QStringList{QStringLiteral("abcd"), QStringLiteral("ef")}));
    }

    // At most kMostSelectedRanges places are selected, and the person is told that there are more.
    void similarFormattingStopsAtTheRangeCap()
    {
        QByteArray runs;
        const int count = kMostSelectedRanges + 5;
        for (int i = 0; i < count; ++i) runs += runOf("x", kBoldRed) + runOf(" ");
        Words x(paraOfRuns(runs));
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.w.statusBar()->clearMessage();
        QSignalSpy told(x.w.view(), &write::PageView::notice);
        x.w.view()->setCursor(x.range("x"));
        x.w.act(QStringLiteral("edit.selectSimilar"))->trigger();
        QCOMPARE(x.selectedWords().size(), int(kMostSelectedRanges));
        QCOMPARE(told.count(), 1);
        QCOMPARE(told.at(0).at(0).toString(), QCoreApplication::translate("jp::write::PageView", "Selected the first %1 places with this look. There are more.").arg(int(kMostSelectedRanges)));
        QCOMPARE(x.w.statusBar()->currentMessage(), told.at(0).at(0).toString());
    }

    // A command of the look that follows acts on every selected range, as one step: Clear All Formatting takes the red off all of them, one Undo gives it back to all.
    void aCommandAfterSelectSimilarChangesEveryRangeInOneStep()
    {
        Words x(paraOfRuns(runOf("apple", kBoldRed) + runOf(" plain ") + runOf("berry", kBoldRed)) + paraOfRuns(runOf("cherry", kBoldRed)));
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.w.view()->setCursor(x.range("apple"));
        x.w.act(QStringLiteral("edit.selectSimilar"))->trigger();
        QCOMPARE(x.selectedWords().size(), 3);
        auto red = [&](const char *word) {
            QTextCursor c(x.w.document()->story());
            c.setPosition(x.at(word) + 1);
            return c.charFormat().foreground().color() == QColor(0xC0, 0, 0);
        };
        for (const char *word : {"apple", "berry", "cherry"}) QVERIFY2(red(word) && x.bold(word), word);
        x.w.act(QStringLiteral("fmt.clear"))->trigger();
        for (const char *word : {"apple", "berry", "cherry"}) QVERIFY2(!red(word) && !x.bold(word), word);
        x.w.act(QStringLiteral("edit.undo"))->trigger();
        for (const char *word : {"apple", "berry", "cherry"}) QVERIFY2(red(word) && x.bold(word), word);
        // Bold, with all of them bold, takes it off all of them, in one step too (an Undo leaves the ranges, so they are selected again).
        x.w.act(QStringLiteral("edit.selectSimilar"))->trigger();
        QCOMPARE(x.selectedWords().size(), 3);
        x.w.act(QStringLiteral("fmt.bold"))->trigger();
        for (const char *word : {"apple", "berry", "cherry"}) QVERIFY2(!x.bold(word), word);
        x.w.act(QStringLiteral("edit.undo"))->trigger();
        for (const char *word : {"apple", "berry", "cherry"}) QVERIFY2(x.bold(word), word);
    }

    // The command only selects: the document is not marked changed and no step is made, also in a document protected against changes (where the selection is made all the same). With no text, it is dimmed.
    void selectSimilarChangesNothingAndIsDimmedWithoutText()
    {
        Words x(paraOfRuns(runOf("apple", kBoldRed) + runOf(" plain ") + runOf("berry", kBoldRed)));
        QVERIFY(QTest::qWaitForWindowActive(&x.w));
        x.w.document()->setModified(false);   // (as the file was just saved)
        const bool modified = false;
        const quint64 steps = x.w.document()->nextStepSerial();
        x.w.view()->setCursor(x.range("apple"));
        x.w.act(QStringLiteral("edit.selectSimilar"))->trigger();
        QCOMPARE(x.selectedWords().size(), 2);
        QCOMPARE(x.w.document()->isModified(), modified);
        QCOMPARE(x.w.document()->nextStepSerial(), steps);
        QVERIFY(!x.w.document()->canUndo());
        QCOMPARE(x.w.document()->story()->toPlainText(), x.text);
        // Protected: nothing may be changed, and the selection is made.
        office::wml::DocumentProtection protection;
        protection.edit = QStringLiteral("readOnly");
        protection.enforced = true;
        x.w.document()->setProtection(protection);
        x.w.document()->setModified(false);
        x.w.view()->setCursor(x.range("berry"));
        x.w.act(QStringLiteral("edit.selectSimilar"))->trigger();
        QCOMPARE(x.selectedWords().size(), 2);
        QCOMPARE(x.w.document()->isModified(), modified);
        QCOMPARE(x.w.document()->nextStepSerial(), steps);
        QVERIFY(!x.w.document()->canUndo());
        // No text: dimmed.
        Words empty(QByteArray("<w:p/>"));
        QVERIFY(QTest::qWaitForWindowActive(&empty.w));
        QVERIFY(!empty.w.act(QStringLiteral("edit.selectSimilar"))->isEnabled());
    }
};

QTEST_MAIN(SelectTests)
#include "tst_write_select.moc"
