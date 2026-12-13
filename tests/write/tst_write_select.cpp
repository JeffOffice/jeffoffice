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

#include <QAction>
#include <QApplication>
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

QByteArray para(const QByteArray &text) { return "<w:p><w:r><w:t xml:space=\"preserve\">" + text + "</w:t></w:r></w:p>"; }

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

// The first and the last row of the picture that have a dark pixel in them (-1 for none).
QPair<int, int> inkRows(const QImage &img)
{
    int first = -1, last = -1;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            if (qGray(img.pixel(x, y)) < 100) {
                if (first < 0) first = y;
                last = y;
                break;
            }
    return {first, last};
}

void send(QWidget *w, QEvent::Type type, const QPointF &where, Qt::MouseButtons held, Qt::MouseButton changed, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    QMouseEvent ev(type, where, w->mapToGlobal(where), changed, held, mods);
    QCoreApplication::sendEvent(w, &ev);
}

} // namespace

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

private Q_SLOTS:
    void initTestCase() { QApplication::setAttribute(Qt::AA_DontUseNativeMenuBar); }

    // The top edge of the text area is dragged down on the vertical ruler: a guide line shows across the page while it moves, nothing in the file changes until the button is let go, the
    // top margin is then 36 points more, the first line of the page is drawn that much lower, and one Undo takes it all back.
    void theTopMarginIsDraggedOnTheVerticalRulerWithOneUndoStep()
    {
        Win win(false);
        QVERIFY(win.ruler && win.ruler->isVisible());
        QCOMPARE(win.props().top, 1440);
        const QImage before = pagePicture(*win.w.document(), 0, 2);
        const int inkBefore = inkRows(before).first;
        QVERIFY(inkBefore >= 0);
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
        const int inkAfter = inkRows(after).first;
        QVERIFY2(std::abs((inkAfter - inkBefore) - 72) <= 3, qPrintable(QStringLiteral("ink moved %1 pixels at 2 pixels to the point").arg(inkAfter - inkBefore)));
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
        QVERIFY2(inkRows(img).first >= int((54 - 4) * 2), qPrintable(QString::number(inkRows(img).first)));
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
};

QTEST_MAIN(SelectTests)
#include "tst_write_select.moc"
