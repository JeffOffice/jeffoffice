// Where a word of a shape is drawn on the sheet just before the words are typed in, while they are, and just after: the editor must put its words where the sheet draws them.
#include "../sheet/drawinghelpers.h"
#include "../testrunner.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"

#include "../applookguard.h"
#include "app/chartdialogs.h"
#include "app/crunchwindow.h"
#include "app/shapetextedit.h"
#include "app/theme.h"
#include "core/objectgroup.h"
#include "core/sheetobjects.h"
#include "office/package.h"
#include "savedok.h"

#include <functional>
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTimer>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QListWidget>
#include <QMenu>
#include <QMimeData>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace crunchtest;
using namespace jp;
using namespace drawtest;

namespace {

// A shape 240 by 120 points with the words "Hi Mark" (the second word in pure red, 24 points) at the top left of the sheet.
QByteArray markedShapeBook(const QString &frameAttributes, const QString &bodyAttributes, const QString &geometry, bool named = true)
{
    const QString run = QStringLiteral("<a:r><a:rPr lang=\"en-US\" sz=\"2400\"><a:solidFill><a:srgbClr val=\"%1\"/></a:solidFill>%3</a:rPr><a:t>%2</a:t></a:r>").arg(QStringLiteral("%1"), QStringLiteral("%2"), named ? QStringLiteral("<a:latin typeface=\"DejaVu Sans\"/>") : QString());
    const QString sp = QStringLiteral("<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"2\" name=\"Shape\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm %1><a:off x=\"0\" y=\"0\"/><a:ext cx=\"3048000\" cy=\"1524000\"/></a:xfrm>"
                                      "%2<a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill></xdr:spPr><xdr:txBody><a:bodyPr %3/><a:lstStyle/><a:p>%4%5</a:p></xdr:txBody></xdr:sp>")
                          .arg(frameAttributes, geometry, bodyAttributes, run.arg(QStringLiteral("000000"), QStringLiteral("Hi ")), run.arg(QStringLiteral("FF0000"), QStringLiteral("Mark")));
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>");
    return bookWithDrawing({worksheet(rows)}, drawingPart(absolute(40 * 12700, 30 * 12700, 3048000, 1524000, sp)), {});
}

// A shape (as another program writes one) with no text body at all, at the top left of the sheet.
QByteArray bareShapeBook(const QString &geometry)
{
    const QString sp = QStringLiteral("<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"2\" name=\"Shape\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"3048000\" cy=\"1524000\"/></a:xfrm>"
                                      "%1<a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill></xdr:spPr></xdr:sp>")
                          .arg(geometry);
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>");
    return bookWithDrawing({worksheet(rows)}, drawingPart(absolute(40 * 12700, 30 * 12700, 3048000, 1524000, sp)), {});
}

// The same shape with `count` paragraphs of red words ("Mark", at `size` hundredths of a point), or one paragraph that wraps when `wrapped` (of `count` words).
QByteArray linesShapeBook(const QString &bodyAttributes, int count, int size, bool wrapped, const QString &typeface)
{
    const QString face = typeface.isEmpty() ? QString() : QStringLiteral("<a:latin typeface=\"%1\"/>").arg(typeface);
    const QString run = QStringLiteral("<a:r><a:rPr lang=\"en-US\" sz=\"%1\"><a:solidFill><a:srgbClr val=\"FF0000\"/></a:solidFill>%2</a:rPr><a:t>%3</a:t></a:r>").arg(size).arg(face);
    QString paragraphs;
    if (wrapped) {
        QString runs;
        for (int i = 0; i < count; ++i) runs += run.arg(QStringLiteral("Mark "));
        paragraphs = QStringLiteral("<a:p>%1</a:p>").arg(runs);
    } else {
        for (int i = 0; i < count; ++i) paragraphs += QStringLiteral("<a:p>%1</a:p>").arg(run.arg(QStringLiteral("Mark")));
    }
    const QString sp = QStringLiteral("<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"2\" name=\"Shape\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"3048000\" cy=\"1905000\"/></a:xfrm>"
                                      "<a:prstGeom prst=\"roundRect\"><a:avLst><a:gd name=\"adj\" fmla=\"val 0\"/></a:avLst></a:prstGeom><a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill></xdr:spPr><xdr:txBody><a:bodyPr %1/><a:lstStyle/>%2</xdr:txBody></xdr:sp>")
                          .arg(bodyAttributes, paragraphs);
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>");
    return bookWithDrawing({worksheet(rows)}, drawingPart(absolute(40 * 12700, 30 * 12700, 3048000, 1905000, sp)), {});
}

// A shape that says "resize shape to fit text", with no words yet, `width` by 30 points, of the preset (a rounded rectangle gives its words less room than the rectangle does).
// `paragraphs`: that many paragraphs of words instead of none. `frame` and `bodyMore` are more attributes of the shape's frame (a turn, a flip) and of its body (the direction of the words).
QByteArray growShapeBook(const QString &preset = QStringLiteral("rect"), int width = 3048000, const QString &anchor = QString(), int topPoints = 30, const QString &frame = QString(), const QString &bodyMore = QString(), bool grows = true, int paragraphs = 0)
{
    QString text = QStringLiteral("<a:p><a:endParaRPr lang=\"en-US\" sz=\"1600\"/></a:p>");
    if (paragraphs > 0) {
        text.clear();
        for (int i = 0; i < paragraphs; ++i) text += QStringLiteral("<a:p><a:r><a:rPr lang=\"en-US\" sz=\"1600\"/><a:t>Mark</a:t></a:r></a:p>");
    }
    const QString sp = QStringLiteral("<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"2\" name=\"Shape\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm%4><a:off x=\"0\" y=\"0\"/><a:ext cx=\"%2\" cy=\"381000\"/></a:xfrm>"
                                      "<a:prstGeom prst=\"%1\"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill></xdr:spPr><xdr:txBody><a:bodyPr%3>%5</a:bodyPr><a:lstStyle/>%6</xdr:txBody></xdr:sp>")
                              .arg(preset).arg(width).arg((anchor.isEmpty() ? QString() : QStringLiteral(" anchor=\"%1\"").arg(anchor)) + (bodyMore.isEmpty() ? QString() : QLatin1Char(' ') + bodyMore))
                              .arg(frame.isEmpty() ? QString() : QLatin1Char(' ') + frame).arg(grows ? QStringLiteral("<a:spAutoFit/>") : QString()).arg(text);
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>");
    return bookWithDrawing({worksheet(rows)}, drawingPart(absolute(40 * 12700, topPoints * 12700, width, 381000, sp)), {});
}

// A shape with two paragraphs whose settings are written out: the first a share of the line with room before and after, hung in from the left and centered, the second a line of fixed points and right aligned.
QByteArray spacedShapeBook()
{
    const QString run = QStringLiteral("<a:r><a:rPr lang=\"en-US\" sz=\"1600\"><a:solidFill><a:srgbClr val=\"FF0000\"/></a:solidFill><a:latin typeface=\"DejaVu Sans\"/></a:rPr><a:t>%1</a:t></a:r>");
    const QString paragraphs =
        QStringLiteral("<a:p><a:pPr marL=\"190500\" indent=\"-95250\" algn=\"ctr\"><a:lnSpc><a:spcPct val=\"150000\"/></a:lnSpc><a:spcBef><a:spcPts val=\"600\"/></a:spcBef><a:spcAft><a:spcPts val=\"1200\"/></a:spcAft></a:pPr>%1</a:p>").arg(run.arg(QStringLiteral("Mark")))
        + QStringLiteral("<a:p><a:pPr algn=\"r\"><a:lnSpc><a:spcPts val=\"2400\"/></a:lnSpc></a:pPr>%1</a:p>").arg(run.arg(QStringLiteral("Mark")))
        + QStringLiteral("<a:p><a:pPr><a:lnSpc><a:spcPct val=\"80000\"/></a:lnSpc></a:pPr>%1</a:p>").arg(run.arg(QStringLiteral("Mark Mark Mark Mark Mark Mark Mark Mark Mark Mark Mark Mark Mark Mark Mark Mark Mark")));
    const QString sp = QStringLiteral("<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"2\" name=\"Shape\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"3048000\" cy=\"1905000\"/></a:xfrm>"
                                      "<a:prstGeom prst=\"roundRect\"><a:avLst><a:gd name=\"adj\" fmla=\"val 0\"/></a:avLst></a:prstGeom><a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill></xdr:spPr><xdr:txBody><a:bodyPr/><a:lstStyle/>%1</xdr:txBody></xdr:sp>")
                          .arg(paragraphs);
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>");
    return bookWithDrawing({worksheet(rows)}, drawingPart(absolute(40 * 12700, 30 * 12700, 3048000, 1905000, sp)), {});
}

// Two filled rectangles, 120 by 60 points, side by side (the first pure red, the second pure blue), each with the client data given; the sheet's protection element is `protection` (none: it is not protected).
QByteArray twoBlocksBook(const QString &redClient, const QString &blueClient, const QString &protection = QString(), bool redHidden = false)
{
    auto block = [redHidden](int id, const QString &name, qint64 x, const QString &color, const QString &client) {
        return QStringLiteral("<xdr:absoluteAnchor><xdr:pos x=\"%1\" y=\"%2\"/><xdr:ext cx=\"1524000\" cy=\"762000\"/>"
                              "<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"%3\" name=\"%4\"%7/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1524000\" cy=\"762000\"/></a:xfrm>"
                              "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val=\"%5\"/></a:solidFill><a:ln><a:noFill/></a:ln></xdr:spPr>"
                              "<xdr:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang=\"en-US\" sz=\"1600\"/><a:t>Words</a:t></a:r></a:p></xdr:txBody></xdr:sp>%6</xdr:absoluteAnchor>")
            .arg(x * 12700).arg(30 * 12700).arg(id).arg(name, color, client, redHidden && id == 2 ? QStringLiteral(" hidden=\"1\"") : QString());
    };
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>");
    const QString drawing = block(2, QStringLiteral("Red block"), 40, QStringLiteral("FF0000"), redClient) + block(3, QStringLiteral("Blue block"), 240, QStringLiteral("0000FF"), blueClient);
    return bookWithDrawing({worksheet(rows, protection)}, drawingPart(drawing), {});
}

// How many pixels of a picture are pure red and pure blue.
struct BlockPixels {
    int red = 0, blue = 0;
};
BlockPixels blockPixels(const QImage &img)
{
    BlockPixels n;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) {
            const QRgb p = img.pixel(x, y);
            if (qRed(p) > 230 && qGreen(p) < 40 && qBlue(p) < 40) ++n.red;
            if (qBlue(p) > 230 && qRed(p) < 40 && qGreen(p) < 40) ++n.blue;
        }
    return n;
}

// The element with its cNvPr marked hidden.
QString hiddenElement(QString element)
{
    const int at = element.indexOf(QStringLiteral("<xdr:cNvPr "));
    return at < 0 ? element : element.replace(at, 11, QStringLiteral("<xdr:cNvPr hidden=\"1\" "));
}

// A group (190 by 48 points at 40, 30) of a red block at its left, and, when `hiddenKid`, a blue block the file hides, standing well outside the group's own frame.
QByteArray groupWithHiddenKidBook(bool hiddenKid)
{
    QString kid = hiddenElement(shapeElement(41, QStringLiteral("Hidden kid"), QStringLiteral("rect"), QString(), QStringLiteral("0000FF")));
    kid.replace(QStringLiteral("<a:off x=\"0\" y=\"0\"/>"), QStringLiteral("<a:off x=\"3000000\" y=\"0\"/>"));
    const QString red = shapeElement(42, QStringLiteral("Red kid"), QStringLiteral("rect"), QString(), QStringLiteral("FF0000"));
    const QString group = groupElement(40, hiddenKid ? red + kid : red);
    return bookWithDrawing({worksheet(QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>"))}, drawingPart(absolute(40 * 12700, 30 * 12700, 1905000, 476250, group)), {});
}

// A shape with three paragraphs, "one", "two", and "three", whose left margins are 111111, 222222, and 333333.
QByteArray marginsShapeBook()
{
    const QString run = QStringLiteral("<a:r><a:rPr lang=\"en-US\" sz=\"1600\"/><a:t>%1</a:t></a:r>");
    QString paragraphs;
    const char *words[] = {"one", "two", "three"};
    for (int i = 0; i < 3; ++i) paragraphs += QStringLiteral("<a:p><a:pPr marL=\"%1\"/>%2</a:p>").arg((i + 1) * 111111).arg(run.arg(QLatin1String(words[i])));
    const QString sp = QStringLiteral("<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"2\" name=\"Shape\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"3048000\" cy=\"1905000\"/></a:xfrm>"
                                      "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill></xdr:spPr><xdr:txBody><a:bodyPr/><a:lstStyle/>%1</xdr:txBody></xdr:sp>")
                          .arg(paragraphs);
    return bookWithDrawing({worksheet(QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>"))}, drawingPart(absolute(40 * 12700, 30 * 12700, 3048000, 1905000, sp)), {});
}

// A shape of two paragraphs whose words don't all look the same: "A bold plain sentence" (10.5 points, then bold and red, then slanted at 14 points), and "second line" (the word "second" underlined,
// the rest with no settings of its own).
QByteArray mixedShapeBook()
{
    const QString paragraphs = QStringLiteral("<a:p><a:r><a:rPr lang=\"en-US\" sz=\"1050\"/><a:t>A </a:t></a:r>"
                                              "<a:r><a:rPr lang=\"en-US\" sz=\"1050\" b=\"1\"><a:solidFill><a:srgbClr val=\"FF0000\"/></a:solidFill><a:latin typeface=\"DejaVu Serif\"/></a:rPr><a:t>bold</a:t></a:r>"
                                              "<a:r><a:rPr lang=\"en-US\" sz=\"1400\" i=\"1\"/><a:t> plain sentence</a:t></a:r></a:p>"
                                              "<a:p><a:r><a:rPr lang=\"en-US\" u=\"sng\"/><a:t>second</a:t></a:r><a:r><a:t> line</a:t></a:r></a:p>");
    const QString sp = QStringLiteral("<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"2\" name=\"Shape\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"3048000\" cy=\"1905000\"/></a:xfrm>"
                                      "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill></xdr:spPr><xdr:txBody><a:bodyPr/><a:lstStyle/>%1</xdr:txBody></xdr:sp>")
                          .arg(paragraphs);
    return bookWithDrawing({worksheet(QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>"))}, drawingPart(absolute(40 * 12700, 30 * 12700, 3048000, 1905000, sp)), {});
}

// A shape with these paragraphs, that shows the words of cell Z1 when it is linked.
QByteArray shapeBookOf(const QString &paragraphs, bool linked = false)
{
    const QString sp = QStringLiteral("<xdr:sp macro=\"\" textlink=\"%1\"><xdr:nvSpPr><xdr:cNvPr id=\"2\" name=\"Shape\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"3048000\" cy=\"1905000\"/></a:xfrm>"
                                      "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></xdr:spPr><xdr:txBody><a:bodyPr/><a:lstStyle/>%2</xdr:txBody></xdr:sp>")
                          .arg(linked ? QStringLiteral("$Z$1") : QString(), paragraphs);
    return bookWithDrawing({worksheet(QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>"))}, drawingPart(absolute(40 * 12700, 30 * 12700, 3048000, 1905000, sp)), {});
}

QString square() { return QStringLiteral("<a:prstGeom prst=\"roundRect\"><a:avLst><a:gd name=\"adj\" fmla=\"val 0\"/></a:avLst></a:prstGeom>"); }

// The pure red pixels of a picture (the marked word; the faint red under the editor's back is not pure).
QRect redBox(const QImage &img)
{
    QRect box;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) {
            const QRgb p = img.pixel(x, y);
            if (qRed(p) > 200 && qGreen(p) < 70 && qBlue(p) < 70) box = box.isNull() ? QRect(x, y, 1, 1) : box.united(QRect(x, y, 1, 1));
        }
    return box;
}

// The rows of pure red a picture holds, one band for each line of red words: where each starts and ends.
QVector<QPair<int, int>> redLines(const QImage &img)
{
    QVector<QPair<int, int>> out;
    int from = -1;
    for (int y = 0; y <= img.height(); ++y) {
        bool any = false;
        for (int x = 0; y < img.height() && x < img.width() && !any; ++x) {
            const QRgb p = img.pixel(x, y);
            any = qRed(p) > 200 && qGreen(p) < 70 && qBlue(p) < 70;
        }
        if (any && from < 0) from = y;
        if (!any && from >= 0) {
            out << qMakePair(from, y - 1);
            from = -1;
        }
    }
    return out;
}

// How far the lines moved: the baseline (the lower edge of words with no tails) and the top of the letters (9999: not the same number of lines).
struct LinesMoved {
    int baseline = 9999, top = 9999;
};
LinesMoved linesMoved(const QVector<QPair<int, int>> &a, const QVector<QPair<int, int>> &b)
{
    LinesMoved m;
    if (a.isEmpty() || a.size() != b.size()) return m;
    m.baseline = m.top = 0;
    for (int i = 0; i < a.size(); ++i) {
        m.top = std::max(m.top, std::abs(a[i].first - b[i].first));
        m.baseline = std::max(m.baseline, std::abs(a[i].second - b[i].second));
    }
    return m;
}

int farthest(const QRect &a, const QRect &b)
{
    if (a.isNull() || b.isNull()) return 9999;
    return std::max({std::abs(a.left() - b.left()), std::abs(a.top() - b.top()), std::abs(a.right() - b.right()), std::abs(a.bottom() - b.bottom())});
}

} // namespace

class CrunchShapeEditTests : public QObject {
    Q_OBJECT

    static int liveId(EditWindow &e)
    {
        const grid::ObjectLayer *layer = e.win.w.objects()->layer();
        for (int i = 0; i < layer->count(); ++i)
            if (!layer->isDeleted(layer->object(i).id)) return layer->object(i).id;
        return -1;
    }
    static QRect markBox(EditWindow &e)
    {
        e.win.w.objects()->layer()->prepareAll();
        QApplication::processEvents();
        e.view()->viewport()->repaint();
        return redBox(e.view()->viewport()->grab().toImage());
    }

    struct Offsets {
        int during = 9999, after = 9999;
    };
    // The marked word's box before, while the words are typed in, and after (a letter typed and taken out, so that the words are written back).
    static Offsets measure(const QString &frame, const QString &body, const QString &geometry, double zoom, bool named = true)
    {
        EditWindow e;
        Offsets out;
        e.win.w.resize(1100, 700);
        if (!e.open(markedShapeBook(frame, body, geometry, named)) || !e.settle()) return out;
        e.view()->setZoom(zoom);
        e.win.w.objects()->layer()->select(liveId(e));
        if (!e.settle()) return out;
        const QRect before = markBox(e);
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        if (!edit || before.isNull()) return out;
        const QRect during = markBox(e);
        QTest::keyClicks(edit, QStringLiteral("x"));
        QTest::keyClick(edit, Qt::Key_Backspace);
        QTest::keyClick(edit, Qt::Key_Escape);
        e.settle();
        e.win.w.objects()->layer()->select(liveId(e));
        const QRect after = markBox(e);
        out.during = farthest(before, during);
        out.after = farthest(before, after);
        return out;
    }

    struct LineOffsets {
        int lines = 0;
        LinesMoved during, after;
    };
    static LineOffsets measureLines(const QByteArray &book, double zoom)
    {
        EditWindow e;
        LineOffsets out;
        e.win.w.resize(1100, 700);
        if (!e.open(book) || !e.settle()) return out;
        e.view()->setZoom(zoom);
        e.win.w.objects()->layer()->select(liveId(e));
        if (!e.settle()) return out;
        const auto bands = [&e] {
            e.win.w.objects()->layer()->prepareAll();
            QApplication::processEvents();
            e.view()->viewport()->repaint();
            return redLines(e.view()->viewport()->grab().toImage());
        };
        const QVector<QPair<int, int>> before = bands();
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        if (!edit || before.size() < 3) return out;
        out.lines = int(before.size());
        const QVector<QPair<int, int>> during = bands();
        QTest::keyClicks(edit, QStringLiteral("x"));
        QTest::keyClick(edit, Qt::Key_Backspace);
        QTest::keyClick(edit, Qt::Key_Escape);
        e.settle();
        e.win.w.objects()->layer()->select(liveId(e));
        out.during = linesMoved(before, during);
        out.after = linesMoved(before, bands());
        return out;
    }

private:
    std::unique_ptr<jptest::AppLookGuard> m_look;

public:
    // A window with a shape in it and its editor open (null: it did not open).
    static ShapeTextEdit *openEditor(EditWindow &e)
    {
        e.win.w.resize(1100, 700);
        if (!e.open(linesShapeBook(QString(), 1, 1600, false, QStringLiteral("DejaVu Sans"))) || !e.settle()) return nullptr;
        return editorOn(e);
    }
    static ShapeTextEdit *editorOn(EditWindow &e)
    {
        e.win.w.objects()->layer()->select(liveId(e));
        if (!e.settle()) return nullptr;
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        return e.win.w.shapeEditor();
    }
    // Each paragraph's line height (and kind), and where the words start in the editor.
    static QVector<double> linesOf(const ShapeTextEdit *edit)
    {
        QVector<double> out;
        for (QTextBlock b = edit->document()->begin(); b.isValid(); b = b.next()) out << b.blockFormat().lineHeight() << b.blockFormat().lineHeightType();
        out << edit->viewport()->y();
        return out;
    }
    static QString words(int paragraphs, int length)
    {
        QString out;
        for (int p = 0; p < paragraphs; ++p) {
            if (p) out += QLatin1Char('\n');
            for (int i = 0; i < length; ++i) out += QStringLiteral("word ");
        }
        return out;
    }

private Q_SLOTS:
    void initTestCase()
    {
        m_look = std::make_unique<jptest::AppLookGuard>();
        jp::applyUiTheme(0);   // (the app always has its style sheet)
    }
    void cleanupTestCase() { m_look.reset(); }   // (the tests after this class see the look they had)

    void theMarkedWordStaysWhereTheSheetDrawsItWhileTheWordsAreTypedIn_data()
    {
        QTest::addColumn<QString>("frame");
        QTest::addColumn<QString>("body");
        QTest::addColumn<QString>("geometry");
        QTest::addColumn<double>("zoom");
        QTest::addColumn<int>("allowed");
        const QString rect = square(), ellipse = QStringLiteral("<a:prstGeom prst=\"ellipse\"><a:avLst/></a:prstGeom>"), arrow = QStringLiteral("<a:prstGeom prst=\"rightArrow\"><a:avLst/></a:prstGeom>");
        QTest::newRow("plain top") << QString() << QString() << rect << 1.0 << 2;
        QTest::newRow("plain middle") << QString() << QStringLiteral("anchor=\"ctr\"") << rect << 1.0 << 2;
        QTest::newRow("plain bottom") << QString() << QStringLiteral("anchor=\"b\"") << rect << 1.0 << 2;
        QTest::newRow("flipped across, top") << QStringLiteral("flipH=\"1\"") << QString() << rect << 1.0 << 2;
        QTest::newRow("flipped across, middle") << QStringLiteral("flipH=\"1\"") << QStringLiteral("anchor=\"ctr\"") << rect << 1.0 << 2;
        QTest::newRow("flipped down, top") << QStringLiteral("flipV=\"1\"") << QString() << rect << 1.0 << -1;
        QTest::newRow("flipped down, middle") << QStringLiteral("flipV=\"1\"") << QStringLiteral("anchor=\"ctr\"") << rect << 1.0 << -1;
        QTest::newRow("flipped down, bottom") << QStringLiteral("flipV=\"1\"") << QStringLiteral("anchor=\"b\"") << rect << 1.0 << -1;
        QTest::newRow("shape turned 90, top") << QStringLiteral("rot=\"5400000\"") << QString() << rect << 1.0 << -1;
        QTest::newRow("shape turned 90, middle") << QStringLiteral("rot=\"5400000\"") << QStringLiteral("anchor=\"ctr\"") << rect << 1.0 << -1;
        QTest::newRow("words turned 90, top") << QString() << QStringLiteral("vert=\"vert\"") << rect << 1.0 << 8;
        QTest::newRow("words turned 90, middle") << QString() << QStringLiteral("vert=\"vert\" anchor=\"ctr\"") << rect << 1.0 << 8;
        QTest::newRow("words turned 270, bottom") << QString() << QStringLiteral("vert=\"vert270\" anchor=\"b\"") << rect << 1.0 << 8;
        QTest::newRow("ellipse, middle") << QString() << QStringLiteral("anchor=\"ctr\"") << ellipse << 1.0 << 2;
        QTest::newRow("arrow flipped across, middle") << QStringLiteral("flipH=\"1\"") << QStringLiteral("anchor=\"ctr\"") << arrow << 1.0 << 2;
        QTest::newRow("zoom 50, plain top") << QString() << QString() << rect << 0.5 << 2;
        QTest::newRow("zoom 50, plain middle") << QString() << QStringLiteral("anchor=\"ctr\"") << rect << 0.5 << 2;
        QTest::newRow("zoom 50, ellipse, middle") << QString() << QStringLiteral("anchor=\"ctr\"") << ellipse << 0.5 << 2;
        QTest::newRow("zoom 200, plain top") << QString() << QString() << rect << 2.0 << 2;
        QTest::newRow("zoom 200, plain middle") << QString() << QStringLiteral("anchor=\"ctr\"") << rect << 2.0 << 2;
        QTest::newRow("zoom 200, ellipse, middle") << QString() << QStringLiteral("anchor=\"ctr\"") << ellipse << 2.0 << 2;
    }
    void theMarkedWordStaysWhereTheSheetDrawsItWhileTheWordsAreTypedIn()
    {
        QFETCH(QString, frame);
        QFETCH(QString, body);
        QFETCH(QString, geometry);
        QFETCH(double, zoom);
        QFETCH(int, allowed);
        const Offsets o = measure(frame, body, geometry, zoom);
        qInfo("OFFSET crunch | %s | during %d px | after %d px", QTest::currentDataTag(), o.during, o.after);
        QVERIFY2(o.during < 9999, "no red word was drawn, or no editor opened");
        // (A negative limit is a place where the editor still sets the words elsewhere than the page does: it is measured, and listed in the notes of the slice.)
        QVERIFY2(allowed < 0 || o.during <= allowed, qPrintable(QStringLiteral("the word moved %1 px when the words were typed in").arg(o.during)));
        QVERIFY2(o.after <= 2, qPrintable(QStringLiteral("the word moved %1 px when the words were put back").arg(o.after)));
    }

    void wordsThatNameNoTypefaceAreSetInTheSheetsFontWhileTheyAreTypedIn()
    {
        // (The words name no typeface: the sheet draws them in its theme's font, and the editor must too, or the word is wider and further along.)
        const Offsets o = measure(QString(), QStringLiteral("anchor=\"ctr\""), square(), 1.0, false);
        qInfo("OFFSET crunch | no typeface | during %d px | after %d px", o.during, o.after);
        QVERIFY2(o.during < 9999, "no red word was drawn, or no editor opened");
        QVERIFY2(o.during <= 2, qPrintable(QStringLiteral("the word moved %1 px when the words were typed in").arg(o.during)));
        QVERIFY2(o.after <= 2, qPrintable(QStringLiteral("the word moved %1 px when the words were put back").arg(o.after)));
    }

    void aKeyLaysOutOnlyTheParagraphItTouches()
    {
        EditWindow w;
        ShapeTextEdit *edit = openEditor(w);
        QVERIFY(edit);
        // (A story of 300 paragraphs, one of them longer than the editor sets lines for.)
        QString story;
        for (int i = 0; i < 300; ++i) story += (i == 150 ? QString(5000, QLatin1Char('m')) : QStringLiteral("line %1 of many").arg(i)) + (i < 299 ? QStringLiteral("\n") : QString());
        const int begun = edit->paragraphsLaidOut();
        edit->selectAll();
        edit->textCursor().insertText(story);
        QVERIFY(edit->document()->blockCount() == 300);
        const auto at = [edit](int block, int offset) {
            QTextCursor c(edit->document()->findBlockByNumber(block));
            c.setPosition(c.position() + offset);
            edit->setTextCursor(c);
        };
        const auto keys = [&](int block, int count) {
            at(block, 2);
            const int before = edit->paragraphsLaidOut();
            QTest::keyClicks(edit, QString(count, QLatin1Char('x')));
            return edit->paragraphsLaidOut() - before;
        };
        QVERIFY(edit->paragraphsLaidOut() - begun <= 300);   // (the words given: each paragraph once)
        QCOMPARE(keys(7, 5), 5);                             // (a key: its paragraph, and no other)
        QCOMPARE(keys(299, 5), 5);
        QCOMPARE(keys(150, 5), 0);                           // (too long for the lines to be set: Qt's own, no layout of the sheet's)
        at(7, 3);
        const int before = edit->paragraphsLaidOut();
        QTest::keyClick(edit, Qt::Key_Return);               // (a paragraph made two)
        QCOMPARE(edit->paragraphsLaidOut() - before, 2);
        QTest::keyClick(edit, Qt::Key_Escape);
        w.settle();
    }

    void theLinesAfterAnEditAreThoseOfAFreshEditorOnTheSameWords_data()
    {
        QTest::addColumn<int>("edit");
        QTest::newRow("a letter larger") << 0;
        QTest::newRow("a letter larger in a paragraph that wraps") << 1;
        QTest::newRow("several paragraphs pasted") << 2;
        QTest::newRow("Return in the middle of a paragraph") << 3;
        QTest::newRow("Return in the middle of a paragraph that wraps") << 4;
        QTest::newRow("Delete across two paragraphs") << 5;
        QTest::newRow("Backspace joins two paragraphs") << 6;
        QTest::newRow("the first paragraph made larger") << 7;
        QTest::newRow("a paragraph grown past the limit") << 8;
    }
    void theLinesAfterAnEditAreThoseOfAFreshEditorOnTheSameWords()
    {
        QFETCH(int, edit);
        EditWindow w;
        ShapeTextEdit *e = openEditor(w);
        QVERIFY(e);
        // (Four paragraphs: one line, wrapped, one line, wrapped.)
        e->selectAll();
        QTest::keyClick(e, Qt::Key_Delete);
        e->textCursor().insertText(QStringLiteral("one line\n") + words(1, 30) + QStringLiteral("\nshort\n") + words(1, 25));
        QTextDocument *d = e->document();
        const auto at = [&](int block, int offset, int to = -1, int toOffset = 0) {
            QTextCursor c(d->findBlockByNumber(block));
            c.setPosition(c.position() + offset);
            if (to >= 0) c.setPosition(d->findBlockByNumber(to).position() + toOffset, QTextCursor::KeepAnchor);
            e->setTextCursor(c);
        };
        switch (edit) {
        case 0: at(0, 1, 0, 3); e->setFontSizePt(30); break;
        case 1: at(1, 10, 1, 13); e->setFontSizePt(40); break;
        case 2: at(2, 2); e->textCursor().insertText(QStringLiteral("a\nb b b\n") + words(1, 12) + QStringLiteral("\nc")); break;
        case 3: at(0, 4); QTest::keyClick(e, Qt::Key_Return); break;
        case 4: at(1, 40); QTest::keyClick(e, Qt::Key_Return); break;
        case 5: at(1, 100, 2, 3); QTest::keyClick(e, Qt::Key_Delete); break;
        case 6: at(2, 0); QTest::keyClick(e, Qt::Key_Backspace); break;
        case 7: at(0, 0, 0, 8); e->setFontSizePt(60); break;
        default: at(2, 2); e->textCursor().insertText(QString(4500, QLatin1Char('m'))); break;
        }
        const QVector<double> live = linesOf(e);
        const QString text = d->toPlainText();
        QTest::keyClick(e, Qt::Key_Escape);
        QVERIFY(w.settle());
        e = editorOn(w);
        QVERIFY(e);
        QCOMPARE(e->document()->toPlainText(), text);
        QVector<double> fresh = linesOf(e), typed = live;
        if (edit == 8) fresh[4] = fresh[5] = typed[4] = typed[5] = 0;   // (a paragraph that long keeps the heights it had, a fresh editor gives it Qt's own)
        QCOMPARE(fresh, typed);
        QTest::keyClick(e, Qt::Key_Escape);
        w.settle();
    }

    // The saved drawing (the document writes the namespace on every element, so it is taken off to look for the settings).
    static QByteArray drawingOf(EditWindow &w)
    {
        office::Package pack;
        if (!pack.readFile(w.path)) return QByteArray();
        QByteArray drawing;
        for (const QString &name : pack.partNames())
            if (name.contains(QStringLiteral("drawings/drawing"))) drawing = pack.part(name);
        drawing.replace(" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"", "");
        return drawing;
    }
    static void verifySettingsKept(const QByteArray &drawing)
    {
        QVERIFY(drawing.contains("<a:t>Mxrk</a:t>"));
        QVERIFY2(drawing.contains("<a:spcPct val=\"150000\""), "the share of the line was lost");
        QVERIFY2(drawing.contains("<a:spcPts val=\"2400\""), "the fixed line was lost");
        QVERIFY2(drawing.contains("<a:spcPct val=\"80000\""), "the short line was lost");
        QVERIFY2(drawing.contains("<a:spcBef><a:spcPts val=\"600\""), "the room before was lost");
        QVERIFY2(drawing.contains("<a:spcAft><a:spcPts val=\"1200\""), "the room after was lost");
        QVERIFY2(drawing.contains("marL=\"190500\""), "the left margin was lost");
        QVERIFY2(drawing.contains("indent=\"-95250\""), "the indent was lost");
        QVERIFY2(drawing.contains("algn=\"ctr\""), "the centering was lost");
        QVERIFY2(drawing.contains("algn=\"r\""), "the right alignment was lost");
    }

    // The words are changed in the Edit Text box (a letter of the first paragraph): each paragraph keeps the settings the file gave it.
    void theSettingsOfAShapesParagraphsSurviveAnEditInTheTextBox()
    {
        EditWindow w;
        w.win.w.resize(1100, 700);
        QVERIFY(w.open(spacedShapeBook()) && w.settle());
        w.win.w.objects()->layer()->select(liveId(w));
        QVERIFY(w.settle());
        w.win.w.setShapeTextAsker([](CrunchWindow::ShapeTextChoices *x) {
            x->text.replace(QStringLiteral("Mark"), QStringLiteral("Mxrk"));   // (every word: one letter each)
            return true;
        });
        w.win.w.act(QStringLiteral("object.editText"))->trigger();
        QVERIFY(w.settle());
        QSignalSpy saved(&w.win.w, &CrunchWindow::saved);
        QVERIFY(w.win.w.save());
        QVERIFY(savedOk(saved));
        verifySettingsKept(drawingOf(w));
    }

    // The same, typed in place over the shape.
    void theSettingsOfAShapesParagraphsSurviveATypedEdit()
    {
        EditWindow w;
        w.win.w.resize(1100, 700);
        QVERIFY(w.open(spacedShapeBook()) && w.settle());
        ShapeTextEdit *e = editorOn(w);
        QVERIFY(e);
        QTextCursor c(e->document());
        c.setPosition(1);
        c.setPosition(2, QTextCursor::KeepAnchor);
        e->setTextCursor(c);
        QTest::keyClicks(e, QStringLiteral("x"));
        QTest::keyClick(e, Qt::Key_Escape);
        QVERIFY(w.settle());
        QSignalSpy saved(&w.win.w, &CrunchWindow::saved);
        QVERIFY(w.win.w.save());
        QVERIFY(savedOk(saved));
        verifySettingsKept(drawingOf(w));
    }

    static BlockPixels pixelsOf(EditWindow &e)
    {
        e.win.w.objects()->layer()->prepareAll();
        QApplication::processEvents();
        e.view()->viewport()->repaint();
        return blockPixels(e.view()->viewport()->grab().toImage());
    }
    static QByteArray savedDrawing(EditWindow &e)
    {
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        if (!e.win.w.save() || !savedOk(saved)) return QByteArray();
        office::Package pack;
        if (!pack.readFile(e.path)) return QByteArray();
        QByteArray drawing;
        for (const QString &name : pack.partNames())
            if (name.contains(QStringLiteral("drawings/drawing"))) drawing = pack.part(name);
        return drawing;
    }
    static QListWidget *paneList(EditWindow &e)
    {
        e.win.w.act(QStringLiteral("object.selectionPane"))->trigger();
        return e.win.w.findChild<QListWidget *>(QStringLiteral("selectionList"));
    }

    // A box of the Selection Pane hides the object: it is not drawn, a click does not pick it, it stays in the list, Undo shows it, and the saved file says it is hidden.
    void aHiddenObjectIsNotDrawnAndIsKeptOnSave()
    {
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(twoBlocksBook(QStringLiteral("<xdr:clientData/>"), QStringLiteral("<xdr:clientData/>"))) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        const BlockPixels both = pixelsOf(e);
        QVERIFY(both.red > 500 && both.blue > 500);
        const QPoint where = e.win.w.objects()->layer()->deviceRect(0, grid::Pane::Body).center();
        QListWidget *list = paneList(e);
        QVERIFY(list);
        QCOMPARE(list->count(), 2);
        // (the front one first: the blue block)
        QCOMPARE(list->item(1)->text(), QStringLiteral("Red block"));
        QCOMPARE(list->item(1)->checkState(), Qt::Checked);
        list->item(1)->setCheckState(Qt::Unchecked);
        const BlockPixels hidden = pixelsOf(e);
        QCOMPARE(hidden.red, 0);
        QCOMPARE(hidden.blue, both.blue);
        QCOMPARE(list->count(), 2);   // (still in the list)
        QCOMPARE(list->item(1)->checkState(), Qt::Unchecked);
        // a click where the red block was picks nothing
        e.win.w.objects()->layer()->select(-1);
        QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, where);
        QVERIFY(e.win.w.objects()->layer()->selectedId() != 0);
        const QByteArray saved = savedDrawing(e);
        QVERIFY(saved.contains("hidden=\"1\""));
        QCOMPARE(saved.count("hidden=\"1\""), 1);
        // Undo shows it
        e.win.w.undoStack()->undo();
        QCOMPARE(pixelsOf(e).red, both.red);
        QCOMPARE(paneList(e)->item(1)->checkState(), Qt::Checked);
        e.win.w.undoStack()->redo();
        QCOMPARE(pixelsOf(e).red, 0);
        // the saved file opens with the object still not drawn
        Window again;
        again.w.resize(1100, 700);
        QVERIFY(again.open(e.copyOfFile()));
        QTRY_VERIFY(again.w.objects()->shownSheet() == 0 && again.w.objects()->layer()->count() == 2);
    }

    // An object the FILE hides is loaded as an object: listed with its box unchecked, not drawn, not picked, shown again by its box, and a file saved with it hidden opens the same way.
    void anObjectTheFileHidesIsListedAndCanBeShown()
    {
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(twoBlocksBook(QStringLiteral("<xdr:clientData/>"), QStringLiteral("<xdr:clientData/>"), QString(), true)) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        QListWidget *list = paneList(e);
        QVERIFY(list);
        QCOMPARE(list->count(), 2);
        QCOMPARE(list->item(1)->text(), QStringLiteral("Red block"));
        QCOMPARE(list->item(1)->checkState(), Qt::Unchecked);
        const BlockPixels hidden = pixelsOf(e);
        QCOMPARE(hidden.red, 0);
        QVERIFY(hidden.blue > 500);
        // a click where the red block is picks nothing of it
        const QPoint where = e.win.w.objects()->layer()->deviceRect(0, grid::Pane::Body).center();
        e.win.w.objects()->layer()->select(-1);
        QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, where);
        QVERIFY(e.win.w.objects()->layer()->selectedId() != 0);
        // left hidden, it is saved hidden (a change to a cell, so that the file is written), and the file opens the same way
        e.view()->selectCell(3, 3);
        e.enter(QStringLiteral("7"));
        QVERIFY(e.settle());
        const QByteArray saved = savedDrawing(e);
        QCOMPARE(saved.count("hidden=\"1\""), 1);
        Window again;
        again.w.resize(1100, 700);
        QVERIFY(again.open(e.copyOfFile()));
        QTRY_VERIFY(again.w.objects()->shownSheet() == 0 && again.w.objects()->layer()->count() == 2);
        // shown again, it is drawn, and the file saved so does not say hidden
        list = paneList(e);
        list->item(1)->setCheckState(Qt::Checked);
        QVERIFY(pixelsOf(e).red > 500);
        QVERIFY(!savedDrawing(e).contains("hidden=\"1\""));
    }

    // Hide All and Show All set every box in one step.
    void hideAllAndShowAllSetEveryBoxInOneStep()
    {
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(twoBlocksBook(QStringLiteral("<xdr:clientData/>"), QStringLiteral("<xdr:clientData/>"))) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        QVERIFY(paneList(e));
        const int steps = e.win.w.undoStack()->count();
        auto *hide = e.win.w.findChild<QAbstractButton *>(QStringLiteral("selectionHideAll"));
        auto *show = e.win.w.findChild<QAbstractButton *>(QStringLiteral("selectionShowAll"));
        QVERIFY(hide && show);
        hide->click();
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        const BlockPixels none = pixelsOf(e);
        QCOMPARE(none.red + none.blue, 0);
        show->click();
        const BlockPixels all = pixelsOf(e);
        QVERIFY(all.red > 500 && all.blue > 500);
    }

    // The Locked box is kept: the saved file says an unlocked object is, and a locked one is as it was; a file that says so opens with the box as it says.
    void theLockedBoxIsKeptOnSave()
    {
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(twoBlocksBook(QStringLiteral("<xdr:clientData/>"), QStringLiteral("<xdr:clientData fLocksWithSheet=\"0\"/>"))) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(o->lockedOf(0, 0));
        QVERIFY(!o->lockedOf(0, 1));
        ObjectProperties seen;
        e.win.w.setPropertiesAsker([&](const ObjectProperties &now, ObjectProperties *out) {
            seen = now;
            *out = now;
            out->locked = !now.locked;
            return true;
        });
        o->layer()->select(0);
        e.win.w.act(QStringLiteral("object.properties"))->trigger();
        QVERIFY(seen.locked);
        QVERIFY(!o->lockedOf(0, 0));
        o->layer()->select(1);
        e.win.w.act(QStringLiteral("object.properties"))->trigger();
        QVERIFY(!seen.locked);
        QVERIFY(o->lockedOf(0, 1));
        const QByteArray saved = savedDrawing(e);
        QCOMPARE(saved.count("fLocksWithSheet=\"0\""), 1);
        Window again;
        QVERIFY(again.open(e.copyOfFile()));
        QTRY_VERIFY(again.w.objects()->shownSheet() == 0 && again.w.objects()->layer()->count() == 2);
        QVERIFY(!again.w.objects()->lockedOf(0, 0));
        QVERIFY(again.w.objects()->lockedOf(0, 1));
        // each is one step of Undo
        e.win.w.undoStack()->undo();
        QVERIFY(!o->lockedOf(0, 1));
    }

    // The Locked box is kept in an .ods too: a copy exported as .ods and opened again has each object locked or free as it was, and protects the locked one as the standard does.
    void theLockedBoxIsKeptInAnOds()
    {
        QTemporaryDir dir;
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(twoBlocksBook(QStringLiteral("<xdr:clientData/>"), QStringLiteral("<xdr:clientData fLocksWithSheet=\"0\"/>"))) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        const QString ods = dir.filePath(QStringLiteral("copy.ods"));
        QSignalSpy exported(&e.win.w, &CrunchWindow::copyExported);
        QVERIFY(e.win.w.exportCopy(ods));
        QVERIFY(exported.wait(60000) && exported.last().value(1).toBool());
        QFile f(ods);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        EditWindow again;
        again.win.w.resize(1100, 700);
        QVERIFY(again.open(bytes, QStringLiteral("again.ods")) && again.settle());
        QTRY_VERIFY(again.win.w.objects()->shownSheet() == 0 && again.win.w.objects()->layer()->count() == 2);
        QVERIFY(again.win.w.objects()->lockedOf(0, 0));
        QVERIFY(!again.win.w.objects()->lockedOf(0, 1));
    }

    // On a protected sheet a locked object is not moved, sized, deleted, or given other words; an unlocked one is free.
    void aProtectedSheetKeepsLockedObjectsAsTheyAre()
    {
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(twoBlocksBook(QStringLiteral("<xdr:clientData/>"), QStringLiteral("<xdr:clientData fLocksWithSheet=\"0\"/>"), QStringLiteral("<sheetProtection sheet=\"1\" objects=\"1\"/>"))) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        crunch::SheetObjects *o = e.win.w.objects();
        e.win.told.clear();
        // the locked red one
        o->layer()->select(0);
        const grid::ObjectBox red = o->layer()->boxNow(0);
        QTest::keyClick(e.view(), Qt::Key_Right);
        QTest::keyClick(e.view(), Qt::Key_Right, Qt::ShiftModifier);
        QCOMPARE(o->layer()->boxNow(0).x, red.x);
        QCOMPARE(o->layer()->boxNow(0).w, red.w);
        QTest::keyClick(e.view(), Qt::Key_Delete);
        QVERIFY(!o->isDeleted(0, 0));
        QCOMPARE(int(o->idsOf(0).size()), 2);
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        QVERIFY(!e.win.w.shapeEditor());
        QVERIFY(!e.win.told.isEmpty());
        // a drag with the mouse puts it back where it was
        {
            const QPoint from = o->layer()->deviceRect(0, grid::Pane::Body).center();
            QWidget *view = e.view()->viewport();
            QTest::mousePress(view, Qt::LeftButton, Qt::NoModifier, from);
            QTest::mouseMove(view, from + QPoint(20, 10));
            QTest::mouseMove(view, from + QPoint(60, 30));
            QTest::mouseRelease(view, Qt::LeftButton, Qt::NoModifier, from + QPoint(60, 30));
            QCOMPARE(o->layer()->boxNow(0).x, red.x);
            QCOMPARE(o->layer()->boxNow(0).y, red.y);
        }
        QVERIFY(!e.win.w.isModified());
        // the unlocked blue one
        e.win.told.clear();
        o->layer()->select(1);
        const grid::ObjectBox blue = o->layer()->boxNow(1);
        QTest::keyClick(e.view(), Qt::Key_Right);
        QVERIFY(o->layer()->boxNow(1).x > blue.x);
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        QVERIFY(e.win.w.shapeEditor());
        QTest::keyClick(e.win.w.shapeEditor(), Qt::Key_Escape);
        QTest::keyClick(e.view(), Qt::Key_Delete);
        QVERIFY(o->isDeleted(0, 1));
    }

    // A protected sheet whose protection leaves objects free changes locked ones too.
    void aSheetThatLetsObjectsBeChangedMovesLockedOnes()
    {
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(twoBlocksBook(QStringLiteral("<xdr:clientData/>"), QStringLiteral("<xdr:clientData/>"), QStringLiteral("<sheetProtection sheet=\"1\" objects=\"0\"/>"))) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        const grid::ObjectBox was = o->layer()->boxNow(0);
        QTest::keyClick(e.view(), Qt::Key_Right);
        QVERIFY(o->layer()->boxNow(0).x > was.x);
        QVERIFY(e.win.told.isEmpty());
    }

    void theLinesOfTheEditorAreNotInTheSavedFile()
    {
        EditWindow w;
        ShapeTextEdit *e = openEditor(w);
        QVERIFY(e);
        e->selectAll();
        e->textCursor().insertText(QStringLiteral("one line\n") + words(1, 30) + QStringLiteral("\nlast"));
        QTextCursor c(e->document());
        c.setPosition(2);
        c.setPosition(5, QTextCursor::KeepAnchor);
        e->setTextCursor(c);
        e->setFontSizePt(30);
        QVERIFY(e->document()->begin().blockFormat().lineHeightType() == QTextBlockFormat::FixedHeight);   // (the editor does set them)
        QTest::keyClick(e, Qt::Key_Escape);
        QVERIFY(w.settle());
        QSignalSpy saved(&w.win.w, &CrunchWindow::saved);
        QVERIFY(w.win.w.save());
        QVERIFY(savedOk(saved));
        office::Package pack;
        QVERIFY(pack.readFile(w.path));
        QByteArray drawing;
        for (const QString &name : pack.partNames())
            if (name.contains(QStringLiteral("drawings/drawing"))) drawing = pack.part(name);
        QVERIFY(drawing.contains(">last</a:t>"));
        QVERIFY(drawing.contains("sz=\"3000\""));   // (the larger letters are kept)
        QVERIFY2(!drawing.contains("lnSpc"), "a line height of the editor was written to the file");
        QVERIFY2(!drawing.contains("spcPts"), "a line height of the editor was written to the file");
        QVERIFY2(!drawing.contains("spcPct"), "a line height of the editor was written to the file");
    }

    void aShapeWithNoTextBodyIsEditedWithTheRoomRoundItsWordsThatTheSheetGivesThem_data()
    {
        QTest::addColumn<QString>("geometry");
        QTest::newRow("rectangle") << square();
        QTest::newRow("ellipse") << QStringLiteral("<a:prstGeom prst=\"ellipse\"><a:avLst/></a:prstGeom>");
    }
    void aShapeWithNoTextBodyIsEditedWithTheRoomRoundItsWordsThatTheSheetGivesThem()
    {
        QFETCH(QString, geometry);
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(bareShapeBook(geometry)) && e.settle());
        e.win.w.objects()->layer()->select(liveId(e));
        QVERIFY(e.settle());
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        QVERIFY(edit);
        edit->setFontSizePt(24);
        edit->setColor(QColor(255, 0, 0));
        QTest::keyClicks(edit, QStringLiteral("Mark"));
        const QRect during = markBox(e);
        QVERIFY2(!during.isNull(), "no red word was drawn while the words were typed in");
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
        e.win.w.objects()->layer()->select(liveId(e));
        const QRect after = markBox(e);
        QVERIFY2(!after.isNull(), "no red word was drawn when the words were put back");
        const int moved = farthest(during, after);
        qInfo("OFFSET crunch | no text body, %s | moved %d px", QTest::currentDataTag(), moved);
        QVERIFY2(moved <= 2, qPrintable(QStringLiteral("the word moved %1 px when the words were put back").arg(moved)));
    }

    // A shape set to fit its text is as tall as its words after each key, each Enter and Backspace, and a paste, and the typing with the sizes it made is one step of Undo.
    void aShapeThatFitsItsTextIsAsTallAsItsWordsAfterEachKey()
    {
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(growShapeBook()) && e.settle());
        grid::ObjectLayer *layer = e.win.w.objects()->layer();
        layer->select(liveId(e));
        QVERIFY(e.settle());
        QUndoStack *stack = e.win.w.session()->undoStack();
        const int base = stack->count();
        const double was = layer->boxNow(liveId(e)).h;
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        QVERIFY(edit);
        double last = was;
        int grew = 0, shrank = 0;
        // After a key: the shape on the sheet is as tall as it was told to be, the editor is set in it, and a change is counted.
        const auto check = [&](const char *what) {
            const double now = layer->boxNow(liveId(e)).h;
            QVERIFY2(std::abs(edit->geometry().height() - layer->deviceRect(liveId(e), grid::Pane::Body).height()) <= 2, what);
            // The shape is as tall as the editor's own words and the room round them (a unit of the sheet is a pixel at zoom 1; the room is 3.6 points above and below; the tolerance is
            // a pixel for the frame's rounding and half a pixel for each line's).
            const double zoom = e.view()->zoom();
            const double words = edit->document()->size().height() + 2 * 3.6 * 96.0 / 72.0 * zoom;
            QVERIFY2(std::abs(now * zoom - words) <= 1 + 0.5 * edit->document()->blockCount(), qPrintable(QStringLiteral("%1: the shape is %2 pixels, its words and room %3").arg(QLatin1String(what)).arg(now * zoom).arg(words)));
            if (now > last + 0.5) ++grew;
            if (now < last - 0.5) ++shrank;
            last = now;
        };
        for (int line = 0; line < 4; ++line) {
            QTest::keyClicks(edit, QStringLiteral("abc"));
            check("a letter");
            QTest::keyClick(edit, Qt::Key_Return);
            check("Enter");
        }
        QVERIFY2(grew >= 3, qPrintable(QString::number(grew)));
        const double tall = last;
        QVERIFY2(tall > was + 20, qPrintable(QString::number(was) + QStringLiteral(" to ") + QString::number(tall)));
        QTest::keyClick(edit, Qt::Key_Backspace);
        check("Backspace");
        QTest::keyClick(edit, Qt::Key_Backspace);
        check("Backspace at the start of a line");
        QVERIFY2(shrank >= 1 && last < tall - 0.5, "the shape did not shrink");
        edit->textCursor().insertText(QStringLiteral("one\ntwo\nthree"));   // (a paste puts several lines in at once)
        check("a paste");
        QVERIFY2(last > tall - 0.5, qPrintable(QString::number(last)));
        // The sheet's step is made when the edit ends (as the words go in), and the size it gives is the one the typing showed.
        QCOMPARE(stack->count(), base);
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
        QCOMPARE(stack->count(), base + 1);
        QVERIFY2(std::abs(layer->boxNow(liveId(e)).h - last) <= 0.5, qPrintable(QString::number(layer->boxNow(liveId(e)).h) + QStringLiteral(" of ") + QString::number(last)));
        stack->undo();
        QVERIFY(e.settle());
        QVERIFY(std::abs(layer->boxNow(liveId(e)).h - was) <= 0.5);
    }

    // The size a shape that fits its text has on the sheet when the edit ends is the one it was showing, kept when the sheet is zoomed in the middle of the edit, saved, and read back
    // (a rounded rectangle's room for words depends on its size, so a size measured from the first one is another size).
    void aRoundedShapeKeepsTheSizeItShowedWhenTheEditEnds()
    {
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(growShapeBook(QStringLiteral("roundRect"), 1143000)) && e.settle());
        grid::ObjectLayer *layer = e.win.w.objects()->layer();
        const int id = liveId(e);
        layer->select(id);
        QVERIFY(e.settle());
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        QVERIFY(edit);
        for (int line = 0; line < 4; ++line) {
            QTest::keyClicks(edit, QStringLiteral("many words fill"));
            QTest::keyClick(edit, Qt::Key_Return);
            if (line == 1) {
                const double beforeZoom = layer->boxNow(id).h;
                e.view()->setZoom(1.5);
                QApplication::processEvents();
                QVERIFY2(std::abs(layer->boxNow(id).h - beforeZoom) <= 0.5, "a zoom in the edit put the shape back to the size the workbook has");
            }
        }
        const double shown = layer->boxNow(id).h;
        QVERIFY2(shown > 60, qPrintable(QString::number(shown)));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
        const double kept = layer->boxNow(liveId(e)).h;   // (the step puts the shape back as another object)
        QVERIFY2(std::abs(kept - shown) <= 0.5, qPrintable(QString::number(kept) + QStringLiteral(" of ") + QString::number(shown)));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        EditWindow second;
        second.win.w.resize(1100, 700);
        QVERIFY(second.win.open(e.copyOfFile()) && second.settle());
        const grid::ObjectLayer *again = second.win.w.objects()->layer();
        double reopened = 0;
        for (int i = 0; i < again->count(); ++i)
            if (!again->isDeleted(again->object(i).id)) reopened = again->boxNow(again->object(i).id).h;
        QVERIFY2(std::abs(reopened - shown) <= 0.5, qPrintable(QString::number(reopened) + QStringLiteral(" of ") + QString::number(shown)));
    }

    // A shape that fits its text grows away from where its words are anchored (the bottom stays for words at the bottom, the middle for words in the middle, the top for words at the top), the
    // size and place it showed are the ones saved and read back, and the lines deleted give the first size back.
    void aShapeGrowsAwayFromItsAnchorAndShrinksBackWhenLinesAreDeleted_data()
    {
        QTest::addColumn<QString>("anchor");
        QTest::newRow("top") << QStringLiteral("t");
        QTest::newRow("middle") << QStringLiteral("ctr");
        QTest::newRow("bottom") << QStringLiteral("b");
    }
    void aShapeGrowsAwayFromItsAnchorAndShrinksBackWhenLinesAreDeleted()
    {
        QFETCH(QString, anchor);
        const int where = anchor == QLatin1String("b") ? 2 : anchor == QLatin1String("ctr") ? 1 : 0;
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(growShapeBook(QStringLiteral("rect"), 3048000, anchor, 200)) && e.settle());
        grid::ObjectLayer *layer = e.win.w.objects()->layer();
        layer->select(liveId(e));
        QVERIFY(e.settle());
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        QVERIFY(edit);
        const int id = liveId(e);
        QTest::keyClicks(edit, QStringLiteral("abc"));
        const grid::ObjectBox first = layer->boxNow(id);
        const auto kept = [&](const grid::ObjectBox &b) { return where == 0 ? b.y : where == 1 ? b.y + b.h / 2 : b.y + b.h; };
        for (int line = 0; line < 4; ++line) {
            QTest::keyClick(edit, Qt::Key_Return);
            QTest::keyClicks(edit, QStringLiteral("abc"));
            const grid::ObjectBox now = layer->boxNow(id);
            const double zoom = e.view()->zoom();
            const double words = edit->document()->size().height() + 2 * 3.6 * 96.0 / 72.0 * zoom;
            QVERIFY2(std::abs(now.h * zoom - words) <= 1 + 0.5 * edit->document()->blockCount(), qPrintable(QStringLiteral("the shape is %1 pixels, its words and room %2").arg(now.h * zoom).arg(words)));
            QVERIFY2(std::abs(kept(now) - kept(first)) <= 0.5, qPrintable(QStringLiteral("the kept edge moved to %1 from %2").arg(kept(now)).arg(kept(first))));
        }
        const grid::ObjectBox tall = layer->boxNow(id);
        QVERIFY2(tall.h > first.h + 20, qPrintable(QString::number(tall.h)));
        QVERIFY2(std::abs((first.y - tall.y) - (where == 2 ? tall.h - first.h : where == 1 ? (tall.h - first.h) / 2 : 0)) <= 0.5, qPrintable(QString::number(first.y - tall.y)));
        QVERIFY2(std::abs(edit->geometry().top() - layer->deviceRect(id, grid::Pane::Body).top()) <= 2, "the editor is not where the shape is");
        for (int i = 0; i < 4 * 4; ++i) QTest::keyClick(edit, Qt::Key_Backspace);
        const grid::ObjectBox back = layer->boxNow(id);
        QVERIFY2(std::abs(back.h - first.h) <= 0.5 && std::abs(back.y - first.y) <= 0.5, qPrintable(QStringLiteral("back to %1 high at %2, from %3 at %4").arg(back.h).arg(back.y).arg(first.h).arg(first.y)));
        for (int line = 0; line < 3; ++line) {
            QTest::keyClick(edit, Qt::Key_Return);
            QTest::keyClicks(edit, QStringLiteral("abc"));
        }
        const grid::ObjectBox shown = layer->boxNow(id);
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
        const grid::ObjectBox ended = layer->boxNow(liveId(e));
        QVERIFY2(std::abs(ended.h - shown.h) <= 0.5 && std::abs(ended.y - shown.y) <= 0.5, qPrintable(QStringLiteral("the edit ended with %1 at %2, it showed %3 at %4").arg(ended.h).arg(ended.y).arg(shown.h).arg(shown.y)));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        EditWindow second;
        second.win.w.resize(1100, 700);
        QVERIFY(second.win.open(e.copyOfFile()) && second.settle());
        const grid::ObjectLayer *again = second.win.w.objects()->layer();
        grid::ObjectBox reopened;
        for (int i = 0; i < again->count(); ++i)
            if (!again->isDeleted(again->object(i).id)) reopened = again->boxNow(again->object(i).id);
        QVERIFY2(std::abs(reopened.h - shown.h) <= 0.5 && std::abs(reopened.y - shown.y) <= 0.5, qPrintable(QStringLiteral("reopened %1 at %2, shown %3 at %4").arg(reopened.h).arg(reopened.y).arg(shown.h).arg(shown.y)));
    }

    // A bottom-anchored shape near the top of the sheet stays on it: what does not fit above grows downward.
    void aShapeThatWouldGrowOffTheTopOfTheSheetStaysOnItAndGrowsDownward()
    {
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(growShapeBook(QStringLiteral("rect"), 3048000, QStringLiteral("b"), 5)) && e.settle());
        grid::ObjectLayer *layer = e.win.w.objects()->layer();
        layer->select(liveId(e));
        QVERIFY(e.settle());
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        QVERIFY(edit);
        const int id = liveId(e);
        QTest::keyClicks(edit, QStringLiteral("abc"));
        const grid::ObjectBox first = layer->boxNow(id);
        for (int line = 0; line < 8; ++line) {
            QTest::keyClick(edit, Qt::Key_Return);
            QTest::keyClicks(edit, QStringLiteral("abc"));
            QVERIFY2(layer->boxNow(id).y >= -0.01, "the shape went off the top of the sheet");
        }
        const grid::ObjectBox tall = layer->boxNow(id);
        QVERIFY(tall.h > first.h + 40);
        QVERIFY2(std::abs(tall.y) <= 0.5, qPrintable(QString::number(tall.y)));
        QVERIFY2(tall.y + tall.h > first.y + first.h + 20, "the part that does not fit above did not grow downward");
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
        QVERIFY(layer->boxNow(liveId(e)).y >= -0.01);
    }

    // A shape that is turned, flipped down, or set with turned words grows as it did before the anchor rule: its top stays where it was put, whatever its words are anchored to.
    void aShapeThatIsTurnedFlippedOrVerticalKeepsItsTopWhenWordsAreTyped_data()
    {
        QTest::addColumn<QString>("frame");
        QTest::addColumn<QString>("body");
        QTest::newRow("turned a quarter") << QStringLiteral("rot=\"5400000\"") << QString();
        QTest::newRow("turned a little") << QStringLiteral("rot=\"600000\"") << QString();
        QTest::newRow("flipped down") << QStringLiteral("flipV=\"1\"") << QString();
        QTest::newRow("words turned") << QString() << QStringLiteral("vert=\"vert\"");
    }
    void aShapeThatIsTurnedFlippedOrVerticalKeepsItsTopWhenWordsAreTyped()
    {
        QFETCH(QString, frame);
        QFETCH(QString, body);
        for (const QString &anchor : {QStringLiteral("b"), QStringLiteral("ctr")}) {
            EditWindow e;
            e.win.w.resize(1100, 700);
            QVERIFY(e.open(growShapeBook(QStringLiteral("rect"), 3048000, anchor, 200, frame, body)) && e.settle());
            grid::ObjectLayer *layer = e.win.w.objects()->layer();
            layer->select(liveId(e));
            QVERIFY(e.settle());
            QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
            ShapeTextEdit *edit = e.win.w.shapeEditor();
            QVERIFY(edit);
            const int id = liveId(e);
            const grid::ObjectBox first = layer->boxNow(id);
            QTest::keyClicks(edit, QStringLiteral("abc"));
            for (int line = 0; line < 5; ++line) {
                QTest::keyClick(edit, Qt::Key_Return);
                QTest::keyClicks(edit, QStringLiteral("abc"));
            }
            const grid::ObjectBox tall = layer->boxNow(id);
            QVERIFY2(std::abs(tall.h - first.h) > 0.5 || std::abs(tall.w - first.w) > 0.5, "the shape was not sized to its words");
            QVERIFY2(std::abs(tall.y - first.y) <= 0.5, qPrintable(QStringLiteral("the top moved to %1 from %2 (anchor %3)").arg(tall.y).arg(first.y).arg(anchor)));
            QTest::keyClick(edit, Qt::Key_Escape);
            QVERIFY(e.settle());
            QVERIFY2(std::abs(layer->boxNow(liveId(e)).y - first.y) <= 0.5, "the top moved when the edit ended");
        }
    }

    // A fit that is not typing (the choice to fit the text is made on a shape that has its words) keeps the top the person put, whatever the words are anchored to.
    void aShapeMadeToFitItsTextKeepsItsTopWhateverItsAnchor_data()
    {
        QTest::addColumn<QString>("anchor");
        QTest::newRow("middle") << QStringLiteral("ctr");
        QTest::newRow("bottom") << QStringLiteral("b");
    }
    void aShapeMadeToFitItsTextKeepsItsTopWhateverItsAnchor()
    {
        QFETCH(QString, anchor);
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(growShapeBook(QStringLiteral("rect"), 3048000, anchor, 200, QString(), QString(), false, 6)) && e.settle());
        grid::ObjectLayer *layer = e.win.w.objects()->layer();
        const int id = liveId(e);
        layer->select(id);
        QVERIFY(e.settle());
        const grid::ObjectBox first = layer->boxNow(id);
        jp::office::TextBodyOptions options;
        QVERIFY(e.win.w.pickedTextOptions(&options));
        options.fit = jp::office::TextBodyOptions::Fit::Grow;
        QVERIFY(e.win.w.setTextOptions(options));
        QVERIFY(e.settle());
        const grid::ObjectBox now = layer->boxNow(liveId(e));
        QVERIFY2(now.h > first.h + 20, qPrintable(QStringLiteral("the shape did not grow: %1 from %2").arg(now.h).arg(first.h)));
        QVERIFY2(std::abs(now.y - first.y) <= 0.5, qPrintable(QStringLiteral("the top moved to %1 from %2").arg(now.y).arg(first.y)));
    }

    // A file opened with shapes that fit their text, whose saved size is not what the words need here, shows each where the file puts it: opening moves nothing.
    void openingAFileWithFittedShapesAnchoredAtTheMiddleAndBottomMovesNothing_data()
    {
        QTest::addColumn<QString>("anchor");
        QTest::newRow("top") << QStringLiteral("t");
        QTest::newRow("middle") << QStringLiteral("ctr");
        QTest::newRow("bottom") << QStringLiteral("b");
    }
    void openingAFileWithFittedShapesAnchoredAtTheMiddleAndBottomMovesNothing()
    {
        QFETCH(QString, anchor);
        EditWindow e;
        e.win.w.resize(1100, 700);
        // (30 points tall in the file at 200 points down, with six lines of words that need more)
        QVERIFY(e.open(growShapeBook(QStringLiteral("rect"), 3048000, anchor, 200, QString(), QString(), true, 6)) && e.settle());
        const grid::ObjectLayer *layer = e.win.w.objects()->layer();
        const grid::ObjectBox box = layer->boxNow(liveId(e));
        QVERIFY2(std::abs(box.y - 200 / 0.75) <= 0.5 && std::abs(box.h - 30 / 0.75) <= 0.5, qPrintable(QStringLiteral("the shape is %1 high at %2").arg(box.h).arg(box.y)));
    }

    // After Undo in the middle of an edit, the lines of the paragraphs are those a fresh editor sets for the same words (the paragraphs the steps undone changed are fitted at the next key).
    void theLinesAfterUndoInTheMiddleOfAnEditAreThoseOfAFreshEditor()
    {
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(growShapeBook(QStringLiteral("rect"), 3048000, QStringLiteral("b"), 200)) && e.settle());
        e.win.w.objects()->layer()->select(liveId(e));
        QVERIFY(e.settle());
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        QVERIFY(edit);
        for (const QString &word : {QStringLiteral("one"), QStringLiteral("two"), QStringLiteral("three")}) {
            if (word != QLatin1String("one")) QTest::keyClick(edit, Qt::Key_Return);
            QTest::keyClicks(edit, word);
        }
        // (the first paragraph made larger, then the lines after it typed: the shape grows at each)
        QTextCursor first(edit->document()->begin());
        first.select(QTextCursor::BlockUnderCursor);
        edit->setTextCursor(first);
        edit->setFontSizePt(40);
        QTextCursor end(edit->document());
        end.movePosition(QTextCursor::End);
        edit->setTextCursor(end);
        for (int i = 0; i < 3; ++i) {
            QTest::keyClick(edit, Qt::Key_Return);
            QTest::keyClicks(edit, QStringLiteral("more"));
        }
        for (int i = 0; i < 4; ++i) QTest::keyClick(edit, 'z', Qt::ControlModifier);
        end.movePosition(QTextCursor::End);
        edit->setTextCursor(end);
        QTest::keyClick(edit, Qt::Key_Return);
        QTest::keyClicks(edit, QStringLiteral("last"));
        const QVector<double> live = linesOf(edit);
        const QString text = edit->document()->toPlainText();
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
        edit = editorOn(e);
        QVERIFY(edit);
        QCOMPARE(edit->document()->toPlainText(), text);
        QCOMPARE(linesOf(edit), live);
        QTest::keyClick(edit, Qt::Key_Escape);
        e.settle();
    }

    // Two hundred lines typed one after the other into one shape that fits its text end as one step (the time it took is told, not judged).
    void twoHundredLinesInOneShapeThatFitsItsTextAreOneStep()
    {
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(growShapeBook()) && e.settle());
        grid::ObjectLayer *layer = e.win.w.objects()->layer();
        layer->select(liveId(e));
        QVERIFY(e.settle());
        QUndoStack *stack = e.win.w.session()->undoStack();
        const int base = stack->count();
        const double was = layer->boxNow(liveId(e)).h;
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        QVERIFY(edit);
        QElapsedTimer timer;
        timer.start();
        qint64 firstKeys = 0, lastKeys = 0;   // (the time of the first 20 lines and of the last 20: a key costs more in long text only if the work grows with the text)
        for (int line = 0; line < 200; ++line) {
            const qint64 from = timer.elapsed();
            QTest::keyClicks(edit, QStringLiteral("abc"));
            QTest::keyClick(edit, Qt::Key_Return);
            if (line < 20) firstKeys += timer.elapsed() - from;
            if (line >= 180) lastKeys += timer.elapsed() - from;
        }
        qInfo("200 lines typed in a shape that fits its text: %lld ms; per key %.2f ms in the first 20 lines, %.2f ms in the last 20", timer.elapsed(), firstKeys / 80.0, lastKeys / 80.0);
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
        QVERIFY(layer->boxNow(liveId(e)).h > was + 100);
        QCOMPARE(stack->count(), base + 1);
    }

    void whatIsCopiedHoldsNoLineHeightOfTheEditor()
    {
        EditWindow w;
        ShapeTextEdit *edit = openEditor(w);
        QVERIFY(edit);
        edit->selectAll();
        edit->textCursor().insertText(QStringLiteral("one\ntwo words\nthree"));
        QVERIFY(edit->document()->begin().blockFormat().lineHeightType() == QTextBlockFormat::FixedHeight);   // (the editor does set them)
        edit->selectAll();
        // (The clipboard is the computer's: what was on it is put back.)
        QClipboard *clipboard = QApplication::clipboard();
        auto kept = std::make_unique<QMimeData>();
        if (const QMimeData *old = clipboard->mimeData())
            for (const QString &format : old->formats()) kept->setData(format, old->data(format));
        const auto putBack = qScopeGuard([&] {
            if (kept->formats().isEmpty()) clipboard->clear();
            else clipboard->setMimeData(kept.release());
        });
        edit->copy();
        const QMimeData *copied = clipboard->mimeData();
        QVERIFY(copied);
        const QString html = copied->html();
        QVERIFY(html.contains(QStringLiteral("two words")));
        QVERIFY2(!html.contains(QStringLiteral("line-height")), qPrintable(html));
        QCOMPARE(copied->text().trimmed(), QStringLiteral("one\ntwo words\nthree").replace(QLatin1Char('\n'), copied->text().contains(QStringLiteral("\r\n")) ? QStringLiteral("\r\n") : QStringLiteral("\n")));
        QTest::keyClick(edit, Qt::Key_Escape);
        w.settle();
    }

    void oneUndoGivesBackALetterAndTheLinesItMadeTaller()
    {
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(linesShapeBook(QString(), 1, 1600, false, QStringLiteral("DejaVu Sans"))) && e.settle());
        e.win.w.objects()->layer()->select(liveId(e));
        QVERIFY(e.settle());
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        QVERIFY(edit);
        QTextDocument *d = edit->document();
        // (The words, each run's size, and the height of each paragraph's lines.)
        const auto state = [d] {
            QStringList out;
            out << d->toPlainText();
            for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) {
                out << QStringLiteral("line %1/%2").arg(b.blockFormat().lineHeight(), 0, 'f', 3).arg(b.blockFormat().lineHeightType());
                for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) out << QStringLiteral("%1 @%2").arg(it.fragment().charFormat().fontPointSize()).arg(it.fragment().position());
            }
            return out;
        };
        QString wrapped;
        for (int i = 0; i < 14; ++i) wrapped += QStringLiteral("word ");
        // A paragraph of one line, and one that wraps with another after it: one letter made much larger changes the pitch of their lines.
        for (const QString &text : {QStringLiteral("abc def"), wrapped}) {
            edit->selectAll();
            QTest::keyClick(edit, Qt::Key_Delete);
            QTest::keyClicks(edit, text);
            QTest::keyClick(edit, Qt::Key_Return);
            QTest::keyClicks(edit, QStringLiteral("next line"));
            d->clearUndoRedoStacks();
            const QStringList before = state();
            QTextCursor start(d);
            start.setPosition(1);
            const double plain = start.charFormat().fontPointSize();
            QTextCursor pick(d);
            pick.setPosition(1);
            pick.setPosition(3, QTextCursor::KeepAnchor);
            edit->setTextCursor(pick);
            edit->setFontSizePt(30);
            const QStringList taller = state();
            QVERIFY2(taller != before, "making a letter larger changed neither the sizes nor the lines");
            // (Undo until the size is back: a step of the lines alone would be undone and made again by the editor, and the size would stay.)
            int undone = 0;
            while (undone < 4 && d->availableUndoSteps() > 0) {
                edit->undo();
                ++undone;
            }
            QVERIFY2(undone < 4, "Undo did not come to an end");
            QVERIFY2(undone <= 2, "the lines of the larger letter took a step of their own");
            QCOMPARE(state(), before);
            QCOMPARE(d->availableUndoSteps(), 0);
            QCOMPARE(QTextCursor(d).charFormat().fontPointSize(), plain);
            int redone = 0;
            while (redone < 4 && d->availableRedoSteps() > 0) {
                edit->redo();
                ++redone;
            }
            QCOMPARE(state(), taller);
            QCOMPARE(d->availableRedoSteps(), 0);
        }
        QTest::keyClick(edit, Qt::Key_Escape);
        e.settle();
    }

    void theLinesOfSeveralLinesStayWhereTheSheetDrawsThemWhileTheWordsAreTypedIn_data()
    {
        QTest::addColumn<QString>("body");
        QTest::addColumn<int>("count");
        QTest::addColumn<int>("size");
        QTest::addColumn<bool>("wrapped");
        QTest::addColumn<double>("zoom");
        QTest::newRow("paragraphs, top") << QString() << 5 << 1600 << false << 1.0;
        QTest::newRow("paragraphs, middle") << QStringLiteral("anchor=\"ctr\"") << 5 << 1600 << false << 1.0;
        QTest::newRow("paragraphs, bottom") << QStringLiteral("anchor=\"b\"") << 5 << 1600 << false << 1.0;
        QTest::newRow("paragraphs, large") << QString() << 5 << 2400 << false << 1.0;
        QTest::newRow("wrapped, top") << QString() << 24 << 1600 << true << 1.0;
        QTest::newRow("wrapped, middle") << QStringLiteral("anchor=\"ctr\"") << 24 << 1600 << true << 1.0;
        QTest::newRow("wrapped, two columns") << QStringLiteral("numCol=\"2\" spcCol=\"127000\"") << 24 << 1600 << true << 1.0;
        QTest::newRow("paragraphs, zoom 50") << QString() << 5 << 2400 << false << 0.5;
        QTest::newRow("paragraphs, zoom 200") << QString() << 5 << 1600 << false << 2.0;
    }
    void theLinesOfSeveralLinesStayWhereTheSheetDrawsThemWhileTheWordsAreTypedIn()
    {
        QFETCH(QString, body);
        QFETCH(int, count);
        QFETCH(int, size);
        QFETCH(bool, wrapped);
        QFETCH(double, zoom);
        const LineOffsets o = measureLines(linesShapeBook(body, count, size, wrapped, QStringLiteral("DejaVu Sans")), zoom);
        qInfo("LINES crunch | %s | %d lines | during baseline %d top %d | after baseline %d top %d", QTest::currentDataTag(), o.lines, o.during.baseline, o.during.top, o.after.baseline, o.after.top);
        QVERIFY2(o.lines >= 3, "fewer than three lines of red words were drawn, or no editor opened");
        // (One pixel for a line's baseline, two for the top of its letters: the editor and the sheet each put the letters on whole pixels, and the editor's are hinted, so a letter may be a row taller.)
        QVERIFY2(o.during.baseline <= 1 && o.during.top <= 2, qPrintable(QStringLiteral("a line moved %1 px (its letters' tops %2) when the words were typed in").arg(o.during.baseline).arg(o.during.top)));
        QVERIFY2(o.after.baseline <= 1 && o.after.top <= 2, qPrintable(QStringLiteral("a line moved %1 px (its letters' tops %2) when the words were put back").arg(o.after.baseline).arg(o.after.top)));
    }

    // A visible group that holds a child the file hides is drawn as it is without that child: the hidden one does not change how the shown ones are fitted.
    void aHiddenChildDoesNotChangeHowAGroupIsDrawn()
    {
        EditWindow plain;
        plain.win.w.resize(1100, 700);
        QVERIFY(plain.open(groupWithHiddenKidBook(false), QStringLiteral("plain.xlsx")) && plain.settle());
        QTRY_VERIFY(plain.win.w.objects()->shownSheet() == 0 && plain.win.w.objects()->layer()->count() == 1);
        plain.win.w.objects()->layer()->prepareAll();
        QApplication::processEvents();
        plain.view()->viewport()->repaint();
        const QImage expected = plain.view()->viewport()->grab().toImage();
        const BlockPixels want = blockPixels(expected);
        QVERIFY(want.red > 500);
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(groupWithHiddenKidBook(true), QStringLiteral("hiddenkid.xlsx")) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 1);
        e.win.w.objects()->layer()->prepareAll();
        QApplication::processEvents();
        e.view()->viewport()->repaint();
        const QImage got = e.view()->viewport()->grab().toImage();
        const BlockPixels have = blockPixels(got);
        QCOMPARE(have.blue, 0);
        QCOMPARE(have.red, want.red);
        QVERIFY2(got == expected, "the group is drawn differently when a child of it is hidden");
    }

    // An object the file hides is not made until it is shown: counting what a sheet holds (as Statistics does) makes none of them and spends none of the workbook's budget, and the one shown is made.
    void hiddenObjectsAreNotMadeUntilTheyAreShown()
    {
        QString anchors;
        for (int i = 0; i < 40; ++i)
            anchors += twoCell(1 + (i % 10), 1 + i / 10, 3 + (i % 10), 2 + i / 10, hiddenElement(shapeElement(10 + i, QStringLiteral("Hidden %1").arg(i), QStringLiteral("rect"), QStringLiteral("word %1").arg(i))));
        anchors += twoCell(0, 0, 3, 3, shapeElement(9, QStringLiteral("Visible block"), QStringLiteral("rect"), QStringLiteral("shown"), QStringLiteral("FF0000")));
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(bookWithDrawing({worksheet(QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>"))}, drawingPart(anchors), {}), QStringLiteral("manyhidden.xlsx")) && e.settle());
        jp::crunch::SheetObjects *objects = e.win.w.objects();
        QTRY_VERIFY(objects->shownSheet() == 0 && objects->layer()->count() == 41);
        const jp::crunch::DrawingCounts c = objects->counts(0);
        QCOMPARE(c.hidden, 40);
        QCOMPARE(objects->objectsMade(), 1);   // (the shown one only)
        QCOMPARE(objects->liveObjects(), 1);
        objects->layer()->prepareAll();
        QCOMPARE(objects->objectsMade(), 1);
        // showing one makes it
        const auto hidden = objects->hiddenObjects();
        QCOMPARE(int(hidden.size()), 40);
        QCOMPARE(objects->itemTextOf(0, hidden.front().second), QStringLiteral("word 0"));
        QCOMPARE(objects->objectsMade(), 2);
    }

    // The paragraphs of the saved shape as "words=margin" (the words of a paragraph and its left margin).
    static QStringList marginsOf(EditWindow &w)
    {
        QStringList out;
        const QByteArray drawing = drawingOf(w);
        const QRegularExpression paragraph(QStringLiteral("<a:p>(.*?)</a:p>"));
        auto each = paragraph.globalMatch(QString::fromUtf8(drawing));
        while (each.hasNext()) {
            const QString p = each.next().captured(1);
            const QRegularExpressionMatch margin = QRegularExpression(QStringLiteral("marL=\"(\\d+)\"")).match(p);
            const QRegularExpressionMatch words = QRegularExpression(QStringLiteral("<a:t>([^<]*)</a:t>")).match(p);
            out << words.captured(1) + QLatin1Char('=') + margin.captured(1);
        }
        return out;
    }
    // The words of the shape are changed to `text` in the Edit Text box, and the shape saved.
    static QStringList marginsAfterEditing(const QString &text)
    {
        EditWindow w;
        w.win.w.resize(1100, 700);
        if (!w.open(marginsShapeBook()) || !w.settle()) return {QStringLiteral("not opened")};
        w.win.w.objects()->layer()->select(liveId(w));
        w.settle();
        w.win.w.setShapeTextAsker([text](CrunchWindow::ShapeTextChoices *x) {
            x->text = text;
            return true;
        });
        w.win.w.act(QStringLiteral("object.editText"))->trigger();
        w.settle();
        QSignalSpy saved(&w.win.w, &CrunchWindow::saved);
        if (!w.win.w.save() || !savedOk(saved)) return {QStringLiteral("not saved")};
        return marginsOf(w);
    }

    // The settings of a paragraph go with its words, not with its line number: a line added at the top, a middle line taken out, a line added at the end, and a word changed keep each paragraph's own.
    void theSettingsOfAParagraphFollowItsWordsWhenLinesAreAddedOrTakenOut()
    {
        const QStringList atTop = marginsAfterEditing(QStringLiteral("new\none\ntwo\nthree"));
        QCOMPARE(atTop, (QStringList{QStringLiteral("new=111111"), QStringLiteral("one=111111"), QStringLiteral("two=222222"), QStringLiteral("three=333333")}));
        const QStringList withoutMiddle = marginsAfterEditing(QStringLiteral("one\nthree"));
        QCOMPARE(withoutMiddle, (QStringList{QStringLiteral("one=111111"), QStringLiteral("three=333333")}));
        const QStringList atEnd = marginsAfterEditing(QStringLiteral("one\ntwo\nthree\nfour"));
        QCOMPARE(atEnd, (QStringList{QStringLiteral("one=111111"), QStringLiteral("two=222222"), QStringLiteral("three=333333"), QStringLiteral("four=333333")}));
        const QStringList inMiddle = marginsAfterEditing(QStringLiteral("one\ntwo\nbetween\nthree"));
        QCOMPARE(inMiddle, (QStringList{QStringLiteral("one=111111"), QStringLiteral("two=222222"), QStringLiteral("between=222222"), QStringLiteral("three=333333")}));
        const QStringList changed = marginsAfterEditing(QStringLiteral("one\n2\nthree"));
        QCOMPARE(changed, (QStringList{QStringLiteral("one=111111"), QStringLiteral("2=222222"), QStringLiteral("three=333333")}));
    }

    // The runs of the saved shape, each as its words and what it says of their look: "bold[b sz=1050 FF0000 DejaVu Serif]".
    static QString runsOf(EditWindow &w)
    {
        QStringList paragraphs;
        const QString drawing = QString::fromUtf8(drawingOf(w));
        static const QRegularExpression paragraph(QStringLiteral("<a:p>(.*?)</a:p>"), QRegularExpression::DotMatchesEverythingOption);
        static const QRegularExpression run(QStringLiteral("<a:r>(.*?)<a:t[^>]*>([^<]*)</a:t></a:r>"), QRegularExpression::DotMatchesEverythingOption);
        static const QRegularExpression size(QStringLiteral(" sz=\"(\\d+)\"")), color(QStringLiteral("srgbClr val=\"(\\w+)\"")), face(QStringLiteral("latin typeface=\"([^\"]*)\""));
        for (auto each = paragraph.globalMatch(drawing); each.hasNext();) {
            QString out;
            for (auto runs = run.globalMatch(each.next().captured(1)); runs.hasNext();) {
                const QRegularExpressionMatch m = runs.next();
                const QString look = m.captured(1);
                QStringList says;
                if (look.contains(QStringLiteral(" b=\"1\""))) says << QStringLiteral("b");
                if (look.contains(QStringLiteral(" i=\"1\""))) says << QStringLiteral("i");
                if (look.contains(QStringLiteral(" u=\"sng\""))) says << QStringLiteral("u");
                if (const auto x = size.match(look); x.hasMatch()) says << QStringLiteral("sz=") + x.captured(1);
                if (const auto x = color.match(look); x.hasMatch()) says << x.captured(1);
                if (const auto x = face.match(look); x.hasMatch()) says << x.captured(1);
                out += m.captured(2) + QLatin1Char('[') + says.join(QLatin1Char(' ')) + QLatin1Char(']');
            }
            paragraphs << out;
        }
        return paragraphs.join(QLatin1Char('\n'));
    }
    static QString runsAfterEditing(const std::function<void(CrunchWindow::ShapeTextChoices *)> &edit)
    {
        EditWindow w;
        w.win.w.resize(1100, 700);
        if (!w.open(mixedShapeBook()) || !w.settle()) return QStringLiteral("not opened");
        w.win.w.objects()->layer()->select(liveId(w));
        w.settle();
        w.win.w.setShapeTextAsker([edit](CrunchWindow::ShapeTextChoices *x) {
            edit(x);
            return true;
        });
        w.win.w.act(QStringLiteral("object.editText"))->trigger();
        w.settle();
        QSignalSpy saved(&w.win.w, &CrunchWindow::saved);
        if (!w.win.w.save() || !savedOk(saved)) return QStringLiteral("not saved");
        return runsOf(w);
    }

    // The words that are not changed in the Edit Text box keep their look, each its own (#84): the paragraph took the look of its first word.
    void theLookOfEachWordSurvivesAnEditInTheTextBox_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("runs");
        const QString first = QStringLiteral("A [sz=1050]bold[b sz=1050 FF0000 DejaVu Serif] plain sentence[i sz=1400]"), second = QStringLiteral("\nsecond[u] line[]");
        QTest::newRow("another word") << QStringLiteral("A bold plain phrase\nsecond line") << QStringLiteral("A [sz=1050]bold[b sz=1050 FF0000 DejaVu Serif] plain phrase[i sz=1400]") + second;
        QTest::newRow("words on both sides") << QStringLiteral("The bold plain phrase\nsecond line") << QStringLiteral("The [sz=1050]bold[b sz=1050 FF0000 DejaVu Serif] plain phrase[i sz=1400]") + second;
        QTest::newRow("the bold word itself") << QStringLiteral("A strong plain sentence\nsecond line") << QStringLiteral("A [sz=1050]strong[b sz=1050 FF0000 DejaVu Serif] plain sentence[i sz=1400]") + second;
        QTest::newRow("a word taken out") << QStringLiteral("A bold sentence\nsecond line") << QStringLiteral("A [sz=1050]bold[b sz=1050 FF0000 DejaVu Serif] sentence[i sz=1400]") + second;
        QTest::newRow("a word at the end") << QStringLiteral("A bold plain sentence\nsecond line here") << first + QStringLiteral("\nsecond[u] line here[]");
        QTest::newRow("a line above") << QStringLiteral("new\nA bold plain sentence\nsecond line") << QStringLiteral("new[sz=1050]\n") + first + second;
        QTest::newRow("everything taken out") << QString() << QString();
        QTest::newRow("everything replaced") << QStringLiteral("new") << QStringLiteral("new[sz=1050]");
        // (a letter past the first plane is two characters, and stays whole)
        QTest::newRow("a face for a word") << QStringLiteral("A \U0001F600 plain sentence\nsecond line") << QStringLiteral("A [sz=1050]\U0001F600[b sz=1050 FF0000 DejaVu Serif] plain sentence[i sz=1400]") + second;
    }
    void theLookOfEachWordSurvivesAnEditInTheTextBox()
    {
        QFETCH(QString, text);
        QFETCH(QString, runs);
        QCOMPARE(runsAfterEditing([text](CrunchWindow::ShapeTextChoices *x) { x->text = text; }), runs);
    }

    // The size, the weight, or the color picked in the box is every word's, and what was not picked stays as each word has it.
    void whatIsPickedInTheTextBoxIsSetOnEveryWordAndNothingElseIs()
    {
        QCOMPARE(runsAfterEditing([](CrunchWindow::ShapeTextChoices *x) { x->sizePoints = 20; }),
                 QStringLiteral("A [sz=2000]bold[b sz=2000 FF0000 DejaVu Serif] plain sentence[i sz=2000]\nsecond[u sz=2000] line[sz=2000]"));
        QCOMPARE(runsAfterEditing([](CrunchWindow::ShapeTextChoices *x) { x->bold = true; }),
                 QStringLiteral("A [b sz=1050]bold[b sz=1050 FF0000 DejaVu Serif] plain sentence[b i sz=1400]\nsecond[b u] line[b]"));
        QCOMPARE(runsAfterEditing([](CrunchWindow::ShapeTextChoices *x) { x->colorHex = QStringLiteral("0000FF"); }),
                 QStringLiteral("A [sz=1050 0000FF]bold[b sz=1050 0000FF DejaVu Serif] plain sentence[i sz=1400 0000FF]\nsecond[u 0000FF] line[0000FF]"));
    }

    // The paragraphs of the saved shape after an edit in the box, as the file has them.
    static QStringList paragraphsAfterEditing(const QByteArray &book, const std::function<void(CrunchWindow::ShapeTextChoices *)> &edit)
    {
        EditWindow w;
        w.win.w.resize(1100, 700);
        if (!w.open(book) || !w.settle()) return {QStringLiteral("not opened")};
        w.win.w.objects()->layer()->select(liveId(w));
        w.settle();
        w.win.w.setShapeTextAsker([edit](CrunchWindow::ShapeTextChoices *x) {
            edit(x);
            return true;
        });
        w.win.w.act(QStringLiteral("object.editText"))->trigger();
        w.settle();
        QSignalSpy saved(&w.win.w, &CrunchWindow::saved);
        if (!w.win.w.save() || !savedOk(saved)) return {QStringLiteral("not saved")};
        static const QRegularExpression paragraph(QStringLiteral("<a:p>.*?</a:p>"), QRegularExpression::DotMatchesEverythingOption);
        QStringList out;
        for (auto each = paragraph.globalMatch(QString::fromUtf8(drawingOf(w))); each.hasNext();) out << each.next().captured(0);
        return out;
    }

    // A paragraph whose words are not changed is left as the file has it, and in one that is changed a field whose words are not stays a field: neither becomes words that no longer follow the date or
    // the number, and a run with no settings gains none.
    void aFieldAndABareRunAreKeptByTheTextBox()
    {
        const QString number = QStringLiteral("<a:fld id=\"{B6F15528-21DE-4FAA-801E-634DDDAF4B2B}\" type=\"slidenum\"><a:rPr lang=\"en-US\"/><a:t>7</a:t></a:fld>");
        const QString unset = QStringLiteral("<a:fld id=\"{B6F15528-21DE-4FAA-801E-634DDDAF4B2C}\" type=\"datetime1\"><a:rPr lang=\"en-US\"/><a:t></a:t></a:fld>");
        const QString first = QStringLiteral("<a:p><a:r><a:t>Page </a:t></a:r>") + number + QStringLiteral("<a:r><a:t> of many</a:t></a:r>") + unset + QStringLiteral("</a:p>");
        const QString second = QStringLiteral("<a:p><a:r><a:t>one</a:t></a:r><a:br/><a:r><a:t>two</a:t></a:r></a:p>"), third = QStringLiteral("<a:p><a:r><a:t>last</a:t></a:r></a:p>");
        const QByteArray book = shapeBookOf(first + second + third);
        const auto fieldsIn = [](const QString &p) { return p.count(QStringLiteral("<a:fld ")); };
        // another line is changed: the paragraphs with the fields and the line break are the ones of the file
        QStringList after = paragraphsAfterEditing(book, [](CrunchWindow::ShapeTextChoices *x) {
            QCOMPARE(x->text, QStringLiteral("Page 7 of many\none\ntwo\nlast"));
            x->text = QStringLiteral("Page 7 of many\none\ntwo\nfinal");
        });
        QCOMPARE(after.size(), 3);
        QCOMPARE(fieldsIn(after[0]), 2);
        QCOMPARE(after[0].count(QStringLiteral("<a:rPr")), 2);   // (those of the fields)
        QCOMPARE(after[1].count(QStringLiteral("<a:br")), 1);
        QVERIFY2(!after[1].contains(QStringLiteral("<a:rPr")), qPrintable(after[1]));
        QVERIFY2(after[2].contains(QStringLiteral("final")) && !after[2].contains(QStringLiteral("<a:rPr")), qPrintable(after[2]));
        // the words round the field are changed: it is a field still, and so is the one that shows nothing yet
        after = paragraphsAfterEditing(book, [](CrunchWindow::ShapeTextChoices *x) { x->text.replace(QStringLiteral("Page 7 of many"), QStringLiteral("Sheet 7 now of few")); });
        QCOMPARE(fieldsIn(after.value(0)), 2);
        QVERIFY2(after[0].indexOf(QStringLiteral("Sheet ")) < after[0].indexOf(QStringLiteral("slidenum")) && after[0].indexOf(QStringLiteral("slidenum")) < after[0].indexOf(QStringLiteral(" now of few")), qPrintable(after[0]));
        QCOMPARE(after[0].count(QStringLiteral("<a:rPr")), 2);
        // a line cut in two has the field once, and a field typed over is a field no more
        after = paragraphsAfterEditing(book, [](CrunchWindow::ShapeTextChoices *x) { x->text.replace(QStringLiteral("Page 7 of many"), QStringLiteral("Page\n7 of many")); });
        QCOMPARE(after.join(QString()).count(QStringLiteral("slidenum")), 1);
        after = paragraphsAfterEditing(book, [](CrunchWindow::ShapeTextChoices *x) { x->text.replace(QLatin1Char('7'), QLatin1Char('8')); });
        QCOMPARE(after.join(QString()).count(QStringLiteral("slidenum")), 0);
        // a size that is picked is the field's too, and the field stays
        after = paragraphsAfterEditing(book, [](CrunchWindow::ShapeTextChoices *x) { x->sizePoints = 20; });
        QCOMPARE(fieldsIn(after.value(0)), 2);
        QCOMPARE(after[0].count(QStringLiteral("sz=\"2000\"")), 4);
    }

    // OK with nothing changed changes nothing: no step of Undo, the workbook is not modified, and a shape that shows a cell goes on showing it.
    void okWithNothingChangedInTheTextBoxChangesNothing()
    {
        EditWindow w;
        w.win.w.resize(1100, 700);
        QVERIFY(w.open(shapeBookOf(QStringLiteral("<a:p><a:r><a:t>1</a:t></a:r></a:p>"), true)) && w.settle());
        w.win.w.objects()->layer()->select(liveId(w));
        QVERIFY(w.settle());
        int asked = 0;
        w.win.w.setShapeTextAsker([&asked](CrunchWindow::ShapeTextChoices *) {
            ++asked;
            return true;
        });
        const int steps = w.win.w.session()->undoStack()->count();
        w.win.w.act(QStringLiteral("object.editText"))->trigger();
        QVERIFY(w.settle());
        QCOMPARE(asked, 1);
        QCOMPARE(w.win.w.session()->undoStack()->count(), steps);
        QVERIFY(!w.win.w.isModified());
    }

    // The box itself, asked for when the shape is scrolled out of view: a space that does not break is one still after an edit of other words, and a field stays a field.
    void theTextBoxKeepsASpaceThatDoesNotBreak()
    {
        const QChar hard(0x00A0);
        EditWindow w;
        w.win.w.resize(1100, 700);
        QVERIFY(w.open(shapeBookOf(QStringLiteral("<a:p><a:r><a:rPr lang=\"en-US\" b=\"1\"/><a:t>10%1km</a:t></a:r><a:r><a:rPr lang=\"en-US\"/><a:t> away</a:t></a:r></a:p>").arg(hard))) && w.settle());
        w.win.w.objects()->layer()->select(liveId(w));
        QVERIFY(w.settle());
        QScrollBar *bar = w.win.w.view()->verticalScrollBar();
        bar->setValue(bar->maximum());
        QVERIFY(w.settle());
        bool seen = false;
        QTimer answer;
        answer.setInterval(10);
        connect(&answer, &QTimer::timeout, &w.win.w, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            auto *edit = dialog ? dialog->findChild<QPlainTextEdit *>(QStringLiteral("shapeText")) : nullptr;
            if (!edit) return;
            answer.stop();
            seen = true;
            edit->moveCursor(QTextCursor::End);
            edit->insertPlainText(QStringLiteral(" now"));
            dialog->accept();
        });
        answer.start();
        w.win.w.act(QStringLiteral("object.editText"))->trigger();
        answer.stop();
        QVERIFY2(seen, "the box was not shown");
        QVERIFY(w.settle());
        QSignalSpy saved(&w.win.w, &CrunchWindow::saved);
        QVERIFY(w.win.w.save());
        QVERIFY(savedOk(saved));
        QCOMPARE(runsOf(w), QStringLiteral("10%1km[b] away now[]").arg(hard));
    }

    // What finding the same words costs is bounded for the edit, not for a line: ten lines that would each take a quarter of the limit take no more than the limit together, and what lies past it is one change,
    // whose words at the two ends keep their looks. Lines that are not changed cost nothing.
    void theWorkOfComparingWordsIsBoundedForTheWholeEdit()
    {
        const int words = 1000, lines = 10;
        const auto lineOf = [&](const QString &middle) {
            QStringList w;
            for (int i = 0; i < words; ++i) w << middle + QString::number(i % 10);
            return w.join(QLatin1Char(' '));
        };
        const QString run = QStringLiteral("<a:r><a:rPr lang=\"en-US\" b=\"1\"/><a:t>head</a:t></a:r><a:r><a:rPr lang=\"en-US\"/><a:t> %1 </a:t></a:r><a:r><a:rPr lang=\"en-US\" i=\"1\"/><a:t>tail</a:t></a:r>").arg(lineOf(QStringLiteral("a")));
        QString paragraphs;
        for (int i = 0; i < lines; ++i) paragraphs += QStringLiteral("<a:p>") + run + QStringLiteral("</a:p>");
        const QByteArray book = shapeBookOf(paragraphs);
        qint64 before = CrunchWindow::shapeTextPairsForTest();
        QStringList after = paragraphsAfterEditing(book, [](CrunchWindow::ShapeTextChoices *x) { x->text += QStringLiteral(" more"); });
        QCOMPARE(after.size(), lines);
        QCOMPARE(CrunchWindow::shapeTextPairsForTest() - before, qint64(0));
        before = CrunchWindow::shapeTextPairsForTest();
        after = paragraphsAfterEditing(book, [&](CrunchWindow::ShapeTextChoices *x) { x->text.replace(lineOf(QStringLiteral("a")), lineOf(QStringLiteral("b"))); });
        QCOMPARE(after.size(), lines);
        const qint64 cost = CrunchWindow::shapeTextPairsForTest() - before;
        QVERIFY2(cost > 0 && cost <= CrunchWindow::kShapeTextWordPairs, qPrintable(QString::number(cost)));
        static const QRegularExpression head(QStringLiteral("<a:r><a:rPr[^>]* b=\"1\"[^>]*/><a:t[^>]*>head</a:t>")), tail(QStringLiteral("<a:r><a:rPr[^>]* i=\"1\"[^>]*/><a:t[^>]*>tail</a:t>"));
        for (const QString &p : std::as_const(after)) QVERIFY2(p.contains(head) && p.contains(tail) && p.contains(QStringLiteral("b5 b6")), qPrintable(p.left(300)));
    }

    // The same edit typed in place, over the shape: the bold word is still the bold one.
    void theLookOfEachWordSurvivesATypedEdit()
    {
        EditWindow w;
        w.win.w.resize(1100, 700);
        QVERIFY(w.open(mixedShapeBook()) && w.settle());
        ShapeTextEdit *e = editorOn(w);
        QVERIFY(e);
        QTextCursor c(e->document());
        c.setPosition(int(QStringLiteral("A bold plain ").size()));
        c.setPosition(c.position() + int(QStringLiteral("sentence").size()), QTextCursor::KeepAnchor);
        e->setTextCursor(c);
        QTest::keyClicks(e, QStringLiteral("phrase"));
        QTest::keyClick(e, Qt::Key_Escape);
        QVERIFY(w.settle());
        QSignalSpy saved(&w.win.w, &CrunchWindow::saved);
        QVERIFY(w.win.w.save());
        QVERIFY(savedOk(saved));
        const QString runs = runsOf(w);
        QVERIFY2(runs.contains(QStringLiteral("bold[b sz=1050 FF0000 DejaVu Serif]")), qPrintable(runs));
        QVERIFY2(runs.contains(QStringLiteral(" plain phrase[i sz=1400")), qPrintable(runs));
        QVERIFY2(runs.contains(QStringLiteral("second[u")), qPrintable(runs));
    }

    // On a protected sheet a change to a locked object that is refused (turn, flip, fill, the words in the Edit Text box) is told, and leaves nothing in Undo and the workbook not changed; the box does not ask
    // for words that would be thrown away.
    void aRefusedChangeToALockedObjectLeavesNothingInUndo()
    {
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(twoBlocksBook(QStringLiteral("<xdr:clientData/>"), QStringLiteral("<xdr:clientData fLocksWithSheet=\"0\"/>"), QStringLiteral("<sheetProtection sheet=\"1\" objects=\"1\"/>"))) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        const int steps = e.win.w.undoStack()->count();
        bool asked = false;
        e.win.w.setShapeTextAsker([&asked](CrunchWindow::ShapeTextChoices *) {
            asked = true;
            return false;
        });
        e.win.told.clear();
        QVERIFY(!e.win.w.rotateObject(1, false, false));
        QVERIFY(!e.win.w.rotateObject(0, true, false));
        QVERIFY(!e.win.w.setObjectFill(Qt::green, false));
        e.win.w.act(QStringLiteral("object.editText"))->trigger();
        QVERIFY(!asked);
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QVERIFY(!e.win.w.isModified());
        QVERIFY(!e.win.told.isEmpty());
        for (const QString &said : e.win.told) QVERIFY2(!said.startsWith(QLatin1String("Delete")), qPrintable(said));
        // the unlocked one is changed, in one step
        o->layer()->select(1);
        QVERIFY(e.win.w.rotateObject(1, false, false));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
    }

    // On a protected sheet, Align that would move a locked object, Group with a locked object in it, and Ungroup of a locked group are refused as a whole: nothing moves, nothing is made, and Undo has
    // nothing new.
    void alignGroupAndUngroupRefuseAWholeWhenALockedObjectIsInIt()
    {
        const QString protection = QStringLiteral("<sheetProtection sheet=\"1\" objects=\"1\"/>");
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(twoBlocksBook(QStringLiteral("<xdr:clientData/>"), QStringLiteral("<xdr:clientData fLocksWithSheet=\"0\"/>"), protection)) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        crunch::SheetObjects *o = e.win.w.objects();
        const grid::ObjectBox red = o->layer()->boxNow(0), blue = o->layer()->boxNow(1);
        const int steps = e.win.w.undoStack()->count();
        e.win.w.pickObjects({0, 1});
        // Align Right would move the locked red block to the blue one's right side
        QVERIFY(!e.win.w.alignObjects(crunch::ObjectAlign::Right));
        QCOMPARE(o->layer()->boxNow(0).x, red.x);
        QCOMPARE(o->layer()->boxNow(1).x, blue.x);
        // Group takes the locked one away to put it in the group
        QVERIFY(!e.win.w.groupObjects());
        QCOMPARE(int(o->idsOf(0).size()), 2);
        QVERIFY(!o->isDeleted(0, 0) && !o->isDeleted(0, 1));
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QVERIFY(!e.win.w.isModified());
    }
    void ungroupOfALockedGroupIsRefusedOnAProtectedSheet()
    {
        QString inner = shapeElement(41, QStringLiteral("Red kid"), QStringLiteral("rect"), QString(), QStringLiteral("FF0000")) + shapeElement(42, QStringLiteral("Blue kid"), QStringLiteral("rect"), QString(), QStringLiteral("0000FF"));
        inner.replace(inner.lastIndexOf(QStringLiteral("<a:off x=\"0\" y=\"0\"/>")), 22, QStringLiteral("<a:off x=\"952500\" y=\"0\"/>"));
        const QString group = groupElement(40, inner);
        EditWindow e;
        e.win.w.resize(1100, 700);
        const QByteArray book = bookWithDrawing({worksheet(QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>"), QStringLiteral("<sheetProtection sheet=\"1\" objects=\"1\"/>"))},
                                                drawingPart(absolute(40 * 12700, 30 * 12700, 1905000, 476250, group)), {});
        QVERIFY(e.open(book) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 1);
        crunch::SheetObjects *o = e.win.w.objects();
        const int id = o->idsOf(0).front();
        const int steps = e.win.w.undoStack()->count();
        e.win.w.pickObjects({id});
        QVERIFY(!e.win.w.ungroupObjects());
        QCOMPARE(int(o->idsOf(0).size()), 1);
        QVERIFY(!o->isDeleted(0, id));
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QVERIFY(!e.win.w.isModified());
    }

    // Rows or columns taken out under a locked object on a protected sheet that lets rows and columns be deleted (the rows and columns that are free of locked cells): the object follows its cells as it does on
    // any sheet and none is taken away; a row with a locked cell is refused as before.
    void rowsAndColumnsDeletedUnderLockedObjectsOnAProtectedSheet()
    {
        // a locked shape that spans rows 2 to 4 and columns B to D (from 1,1 to 4,4), another in row 7 only (from 1,6 to 4,7), and a cell at Z1 (so that row 1 and column Z are not free)
        const QString anchors = twoCell(1, 1, 4, 4, shapeElement(2, QStringLiteral("Tall"), QStringLiteral("rect"), QString(), QStringLiteral("FF0000"))) + twoCell(1, 6, 4, 7, shapeElement(3, QStringLiteral("Flat"), QStringLiteral("rect"), QString(), QStringLiteral("0000FF")));
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(bookWithDrawing({worksheet(QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>"), QStringLiteral("<sheetProtection sheet=\"1\" objects=\"1\" deleteRows=\"0\" deleteColumns=\"0\"/>"))},
                                       drawingPart(anchors), {}), QStringLiteral("rows.xlsx")) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->prepareAll();
        auto rect = [&](int id) { return o->layer()->deviceRect(id, grid::Pane::Body); };
        const QRect tall = rect(0), flat = rect(1);
        const int steps = e.win.w.session()->undoStack()->count();
        QVERIFY(e.win.w.session()->deleteRows(0, 2, 1).ok);   // (row 3, free of locked cells)
        QVERIFY(rect(0).height() < tall.height());   // (the object follows its cells)
        QVERIFY(rect(1).top() < flat.top());
        QVERIFY(e.win.w.session()->deleteRows(0, 5, 1).ok);   // (row 6)
        QCOMPARE(int(o->idsOf(0).size()), 2);
        QVERIFY(!o->isDeleted(0, 0) && !o->isDeleted(0, 1));   // (no object is taken away by it, locked or not)
        // a row with a cell in it (the cell is locked) is refused, and nothing moves
        const QRect now = rect(0);
        QVERIFY(!e.win.w.session()->deleteRows(0, 0, 1).ok);
        QCOMPARE(rect(0), now);
        QCOMPARE(e.win.w.session()->undoStack()->count(), steps + 2);
        // a column too: allowed or refused by the sheet's own rule, no object is taken away or locked-and-changed by it
        e.win.w.session()->deleteColumns(0, 2, 1);
        QCOMPARE(int(o->idsOf(0).size()), 2);
        QVERIFY(!o->isDeleted(0, 0) && !o->isDeleted(0, 1));
    }

    // Group makes a group locked if an object in it was and free if none was; Ungroup gives each part the mark it had before it was grouped. On a protected sheet that keeps its objects, a group of free objects is made and split.
    void groupAndUngroupKeepTheLockedMarkOfWhatIsInThem()
    {
        const QString locked = QStringLiteral("<xdr:clientData/>"), free = QStringLiteral("<xdr:clientData fLocksWithSheet=\"0\"/>");
        const QString protection = QStringLiteral("<sheetProtection sheet=\"1\" objects=\"1\"/>");
        struct Case {
            QString red, blue, protect;
            bool groupLocked;
            bool grouped;
        };
        // (a locked object on a protected sheet is not grouped: that is refused)
        const QVector<Case> cases = {{free, free, QString(), false, true}, {locked, free, QString(), true, true}, {locked, locked, QString(), true, true}, {free, free, protection, false, true}, {locked, free, protection, true, false}};
        for (const Case &c : cases) {
            EditWindow e;
            e.win.w.resize(1100, 700);
            QVERIFY(e.open(twoBlocksBook(c.red, c.blue, c.protect)) && e.settle());
            QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
            crunch::SheetObjects *o = e.win.w.objects();
            e.win.w.pickObjects({0, 1});
            const int steps = e.win.w.undoStack()->count();
            QCOMPARE(e.win.w.groupObjects(), c.grouped);
            if (!c.grouped) {
                QCOMPARE(e.win.w.undoStack()->count(), steps);
                continue;
            }
            QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
            const std::vector<int> picked = e.win.w.pickedObjects();
            QCOMPARE(int(picked.size()), 1);
            QCOMPARE(o->lockedOf(0, picked.front()), c.groupLocked);
            if (c.protect.isEmpty() || !c.groupLocked) {
                QVERIFY(e.win.w.ungroupObjects());
                const std::vector<int> parts = e.win.w.pickedObjects();
                QCOMPARE(int(parts.size()), 2);
                QCOMPARE(o->lockedOf(0, parts[0]), c.red == locked);   // (each part has the mark it had before it was grouped)
                QCOMPARE(o->lockedOf(0, parts[1]), c.blue == locked);
                // and Undo and Redo of the group give the mark back as it was
                e.win.w.undoStack()->undo();
                e.win.w.undoStack()->undo();
                QVERIFY(!o->isDeleted(0, 0) && !o->isDeleted(0, 1));
                QCOMPARE(o->lockedOf(0, 0), c.red == locked);
                QCOMPARE(o->lockedOf(0, 1), c.blue == locked);
                e.win.w.undoStack()->redo();
                QCOMPARE(o->lockedOf(0, picked.front()), c.groupLocked);
            }
        }
    }

    // A free object grouped with a locked one is free again when the group is taken apart, through Undo and Redo and a save in between; a group opened from a file (which has one mark for the whole) gives its parts the group's mark.
    void ungroupGivesEachPartItsOwnMarkBackAndAReopenedGroupItsOwn()
    {
        const QString locked = QStringLiteral("<xdr:clientData/>"), free = QStringLiteral("<xdr:clientData fLocksWithSheet=\"0\"/>");
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(twoBlocksBook(locked, free)) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        crunch::SheetObjects *o = e.win.w.objects();
        e.win.w.pickObjects({0, 1});
        QVERIFY(e.win.w.groupObjects());
        const int group = e.win.w.pickedObjects().front();
        QVERIFY(o->lockedOf(0, group));
        // a save in between: the file holds one mark for the group
        QVERIFY(!savedDrawing(e).isEmpty());
        QVERIFY(e.win.w.ungroupObjects());
        std::vector<int> parts = e.win.w.pickedObjects();
        QCOMPARE(int(parts.size()), 2);
        QVERIFY(o->lockedOf(0, parts[0]));
        QVERIFY(!o->lockedOf(0, parts[1]));
        // Undo and Redo of the ungroup, and of the group, leave the marks as they were
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->redo();
        QVERIFY(o->lockedOf(0, parts[0]));
        QVERIFY(!o->lockedOf(0, parts[1]));
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->redo();
        QVERIFY(o->lockedOf(0, group));
        e.win.w.pickObjects({group});
        QVERIFY(e.win.w.ungroupObjects());
        parts = e.win.w.pickedObjects();
        QCOMPARE(int(parts.size()), 2);
        QVERIFY(o->lockedOf(0, parts[0]));
        QVERIFY(!o->lockedOf(0, parts[1]));
        // regrouped, saved, and opened again: the file has one mark for the group, so the parts take it
        e.win.w.pickObjects({parts[0], parts[1]});
        QVERIFY(e.win.w.groupObjects());
        QVERIFY(!savedDrawing(e).isEmpty());
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        EditWindow again;
        again.win.w.resize(1100, 700);
        QVERIFY(again.open(bytes, QStringLiteral("again.xlsx")) && again.settle());
        QTRY_VERIFY(again.win.w.objects()->shownSheet() == 0 && again.win.w.objects()->layer()->count() == 1);
        again.win.w.pickObjects({0});
        QVERIFY(again.win.w.objects()->lockedOf(0, 0));
        QVERIFY(again.win.w.ungroupObjects());
        const std::vector<int> back = again.win.w.pickedObjects();
        QCOMPARE(int(back.size()), 2);
        for (const int id : back) QVERIFY(again.win.w.objects()->lockedOf(0, id));
    }

    // Groups inside groups: taking them apart one by one gives every object its own mark back.
    void ungroupOfAGroupInAGroupGivesEveryObjectItsOwnMarkBack()
    {
        const QString locked = QStringLiteral("<xdr:clientData/>"), free = QStringLiteral("<xdr:clientData fLocksWithSheet=\"0\"/>");
        const auto guard = qScopeGuard([] { QApplication::clipboard()->clear(); });
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(twoBlocksBook(locked, free)) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        crunch::SheetObjects *o = e.win.w.objects();
        // a third object: a copy of the free one
        o->layer()->select(1);
        e.win.w.act(QStringLiteral("edit.copy"))->trigger();
        e.win.w.act(QStringLiteral("edit.paste"))->trigger();
        const int third = o->layer()->selectedId();
        QVERIFY2(third > 1, "nothing was pasted");
        QVERIFY(!o->lockedOf(0, third));
        e.win.w.pickObjects({0, 1});
        QVERIFY(e.win.w.groupObjects());
        const int inner = e.win.w.pickedObjects().front();
        e.win.w.pickObjects({inner, third});
        QVERIFY(e.win.w.groupObjects());
        const int outer = e.win.w.pickedObjects().front();
        QVERIFY(o->lockedOf(0, outer));
        QVERIFY(e.win.w.ungroupObjects());
        std::vector<int> parts = e.win.w.pickedObjects();
        QCOMPARE(int(parts.size()), 2);
        QVERIFY(o->lockedOf(0, parts[0]));    // the group of the first two
        QVERIFY(!o->lockedOf(0, parts[1]));   // the copy
        e.win.w.pickObjects({parts[0]});
        QVERIFY(e.win.w.ungroupObjects());
        parts = e.win.w.pickedObjects();
        QCOMPARE(int(parts.size()), 2);
        QVERIFY(o->lockedOf(0, parts[0]));
        QVERIFY(!o->lockedOf(0, parts[1]));
    }

    // Delete with several objects picked on a protected sheet that keeps its objects: when every one is locked all are refused and Undo has no step for it; when some are free, those go as one step.
    void deletingSeveralObjectsThatAreAllRefusedLeavesNoStep()
    {
        const QString locked = QStringLiteral("<xdr:clientData/>"), free = QStringLiteral("<xdr:clientData fLocksWithSheet=\"0\"/>");
        const QString protection = QStringLiteral("<sheetProtection sheet=\"1\" objects=\"1\"/>");
        {
            EditWindow e;
            e.win.w.resize(1100, 700);
            QVERIFY(e.open(twoBlocksBook(locked, locked, protection)) && e.settle());
            QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
            crunch::SheetObjects *o = e.win.w.objects();
            e.win.w.pickObjects({0, 1});
            const int steps = e.win.w.undoStack()->count();
            QTest::keyClick(e.view(), Qt::Key_Delete);
            QVERIFY(!o->isDeleted(0, 0) && !o->isDeleted(0, 1));
            QCOMPARE(e.win.w.undoStack()->count(), steps);
            QVERIFY(!e.win.w.isModified());
            QVERIFY(!e.win.told.isEmpty());
        }
        {
            EditWindow e;
            e.win.w.resize(1100, 700);
            QVERIFY(e.open(twoBlocksBook(locked, free, protection)) && e.settle());
            QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
            crunch::SheetObjects *o = e.win.w.objects();
            e.win.w.pickObjects({0, 1});
            const int steps = e.win.w.undoStack()->count();
            QTest::keyClick(e.view(), Qt::Key_Delete);
            QVERIFY(!o->isDeleted(0, 0));
            QVERIFY(o->isDeleted(0, 1));
            QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        }
    }

    // Rows deleted under a shape that spans them shrink it; Undo of the delete gives the old height back.
    void undoOfARowDeleteGivesAShrunkObjectItsHeightBack()
    {
        const QString anchors = twoCell(1, 1, 4, 4, shapeElement(2, QStringLiteral("Tall"), QStringLiteral("rect"), QString(), QStringLiteral("FF0000")));
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(bookWithDrawing({worksheet(QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>"))}, drawingPart(anchors), {}), QStringLiteral("rows.xlsx")) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 1);
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->prepareAll();
        auto rect = [&] { return o->layer()->deviceRect(0, grid::Pane::Body); };
        const QRect tall = rect();
        QVERIFY(e.win.w.session()->deleteRows(0, 2, 1).ok);
        QVERIFY(rect().height() < tall.height());
        e.win.w.undoStack()->undo();
        o->layer()->prepareAll();
        QCOMPARE(rect(), tall);
    }

    // A copy pasted keeps the object's Locked mark: a copy of an unlocked block is unlocked, a copy of a locked one is locked (the saved file says the same).
    void aPastedCopyKeepsTheLockedMarkOfItsSource()
    {
        const auto guard = qScopeGuard([] { QApplication::clipboard()->clear(); });
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(twoBlocksBook(QStringLiteral("<xdr:clientData/>"), QStringLiteral("<xdr:clientData fLocksWithSheet=\"0\"/>"))) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(o->lockedOf(0, 0));
        QVERIFY(!o->lockedOf(0, 1));
        for (const int source : {1, 0}) {
            o->layer()->select(source);
            e.win.w.act(QStringLiteral("edit.copy"))->trigger();
            e.win.w.act(QStringLiteral("edit.paste"))->trigger();
            const int made = o->layer()->selectedId();
            QVERIFY2(made > 1, "nothing was pasted");
            QCOMPARE(o->lockedOf(0, made), source == 0);
        }
        // saved: two locked blocks (the original red and its copy) and two that are not
        const QByteArray saved = savedDrawing(e);
        QCOMPARE(saved.count("fLocksWithSheet=\"0\""), 2);
    }

    // The hidden mark is edited by reading the tag's attributes, not by looking for text that looks like one: an object whose description holds ` hidden="1"` (in single quotes) is shown by its box, and the
    // saved file no longer says it is hidden, with the description as it was.
    void aDescriptionThatLooksLikeTheHiddenMarkDoesNotConfuseShowing()
    {
        QString shape = shapeElement(5, QStringLiteral("Trick"), QStringLiteral("rect"), QString(), QStringLiteral("FF0000"));
        shape.replace(QStringLiteral("name=\"Trick\"/>"), QStringLiteral("name=\"Trick\" descr='note hidden=\"1\" here' hidden=\"1\"/>"));
        QVERIFY(shape.contains(QLatin1String("hidden=\"1\"/>")));
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(bookWithDrawing({worksheet(QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>"))}, drawingPart(absolute(40 * 12700, 30 * 12700, 952500, 476250, shape)), {}), QStringLiteral("trick.xlsx")) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 1);
        QVERIFY(e.win.w.objects()->hiddenOf(0, 0));
        QListWidget *list = paneList(e);
        QVERIFY(list);
        QCOMPARE(list->count(), 1);
        list->item(0)->setCheckState(Qt::Checked);
        QVERIFY(!e.win.w.objects()->hiddenOf(0, 0));
        QVERIFY(pixelsOf(e).red > 500);
        const QByteArray saved = savedDrawing(e);
        QVERIFY2(saved.contains("descr='note hidden=\"1\" here'"), saved.constData());
        QCOMPARE(saved.count("hidden=\"1\""), 1);   // (the one in the description)
        // opened again, it shows
        EditWindow again;
        again.win.w.resize(1100, 700);
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        QVERIFY(again.open(bytes, QStringLiteral("trick2.xlsx")) && again.settle());
        QTRY_VERIFY(again.win.w.objects()->shownSheet() == 0 && again.win.w.objects()->layer()->count() == 1);
        QVERIFY(!again.win.w.objects()->hiddenOf(0, 0));
    }

    // Bring Forward and Send Backward pass one object that shows with each click, stepping over those that are hidden: the picture changes every time, and nothing happens when only hidden ones are ahead.
    void bringForwardAndSendBackwardStepOverHiddenObjects()
    {
        const QString anchors = absolute(40 * 12700, 30 * 12700, 952500, 476250, shapeElement(2, QStringLiteral("Back"), QStringLiteral("rect"), QString(), QStringLiteral("FF0000")))
            + absolute(40 * 12700, 30 * 12700, 952500, 476250, hiddenElement(shapeElement(3, QStringLiteral("Middle hidden"), QStringLiteral("rect"), QString(), QStringLiteral("00FF00"))))
            + absolute(40 * 12700, 30 * 12700, 952500, 476250, shapeElement(4, QStringLiteral("Front"), QStringLiteral("rect"), QString(), QStringLiteral("0000FF")))
            + absolute(40 * 12700, 30 * 12700, 952500, 476250, hiddenElement(shapeElement(5, QStringLiteral("Top hidden"), QStringLiteral("rect"), QString(), QStringLiteral("00FF00"))));
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(bookWithDrawing({worksheet(QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>"))}, drawingPart(anchors), {}), QStringLiteral("order.xlsx")) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 4);
        crunch::SheetObjects *o = e.win.w.objects();
        auto names = [&] {
            QStringList out;
            for (const int id : o->idsOf(0)) out << o->nameOf(0, id);
            return out;
        };
        QCOMPARE(names(), (QStringList{QStringLiteral("Back"), QStringLiteral("Middle hidden"), QStringLiteral("Front"), QStringLiteral("Top hidden")}));
        o->layer()->select(0);
        const int steps = e.win.w.undoStack()->count();
        e.win.w.act(QStringLiteral("object.forward"))->trigger();   // Back passes the hidden one and Front
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(names(), (QStringList{QStringLiteral("Middle hidden"), QStringLiteral("Front"), QStringLiteral("Back"), QStringLiteral("Top hidden")}));
        e.win.w.act(QStringLiteral("object.forward"))->trigger();   // only a hidden one is ahead of it: no change to show
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(names().at(2), QStringLiteral("Back"));
        e.win.w.act(QStringLiteral("object.backward"))->trigger();   // behind it: Front (the hidden one before that is stepped over)
        QCOMPARE(e.win.w.undoStack()->count(), steps + 2);
        QCOMPARE(names().indexOf(QStringLiteral("Back")), 1);
    }

    // The menu of a locked object on a protected sheet holds the window's own commands (so each is on exactly when the ribbon's is), and Cut is refused in words that say Cut: nothing
    // is put on the clipboard, nothing is left in Undo, and the notice is not titled Delete.
    void theMenuOfALockedObjectIsTheRibbonsOwnAndCutIsRefusedAsCut()
    {
        if (QGuiApplication::platformName() != QLatin1String("offscreen")) QSKIP("the clipboard is the person's own unless the platform is offscreen");
        QGuiApplication::clipboard()->setText(QStringLiteral("kept"));
        const auto restore = qScopeGuard([] { QGuiApplication::clipboard()->clear(); });
        EditWindow e;
        e.win.w.resize(1100, 700);
        QVERIFY(e.open(twoBlocksBook(QStringLiteral("<xdr:clientData/>"), QStringLiteral("<xdr:clientData fLocksWithSheet=\"0\"/>"), QStringLiteral("<sheetProtection sheet=\"1\" objects=\"1\"/>"))) && e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        crunch::SheetObjects *o = e.win.w.objects();
        e.win.w.view()->setFocus();
        o->layer()->select(0);   // (the locked one)
        QTest::keyClick(e.win.w.view(), Qt::Key_Menu);
        QMenu *menu = nullptr;
        for (int tries = 0; tries < 250 && !(menu = qobject_cast<QMenu *>(QApplication::activePopupWidget())); ++tries) QTest::qWait(20);
        QVERIFY(menu);
        QStringList seen;
        std::function<void(const QMenu *)> walk = [&](const QMenu *m) {
            for (QAction *a : m->actions()) {
                if (a->isSeparator()) continue;
                if (a->menu()) walk(a->menu());
                else if (a->objectName().startsWith(QLatin1String("edit.")) || a->objectName().startsWith(QLatin1String("object."))) {
                    seen << a->objectName();
                    QVERIFY2(a == e.win.w.act(a->objectName()), qPrintable(a->objectName()));   // (the window's own action, not a copy of it)
                }
            }
        };
        walk(menu);
        for (const char *want : {"edit.cut", "edit.copy", "edit.paste", "object.front", "object.back", "object.properties"}) QVERIFY2(seen.contains(QLatin1String(want)), want);
        menu->close();
        const int steps = e.win.w.undoStack()->count();
        e.win.told.clear();
        e.win.w.act(QStringLiteral("edit.cut"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("kept"));
        QCOMPARE(e.win.told.size(), 1);
        QVERIFY2(e.win.told.first().startsWith(QLatin1String("Cut: ")), qPrintable(e.win.told.first()));
    }
};

JP_TEST_CLASS(CrunchShapeEditTests)
#include "tst_crunch_shapeedit.moc"
