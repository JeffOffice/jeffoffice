// JeffWrite's border painter, the table's move handle, and Show Notes (apps/write/app/writewindow_tables.cpp, pageview_input.cpp, writewindow_fields.cpp;
// the geometry of the painter is libs/flow/flow/borderpaint.h).
#include "tst_write.h"
#include "flow/borderpaint.h"
#include "app/theme.h"

#include <limits>
#include <set>
#include <QAction>
#include <QMenu>
#include <QTimer>
#include <QTemporaryDir>

namespace {

QByteArray cellXml(const char *text)
{
    return QByteArray("<w:tc><w:p><w:r><w:t>") + text + "</w:t></w:r></w:p></w:tc>";
}

// "Before", a table of 2 by 2 cells (a b / c d, 100 points each), and two paragraphs after it.
QByteArray tableBody()
{
    return "<w:p><w:r><w:t>Before</w:t></w:r></w:p><w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid>"
           "<w:tr>" + cellXml("a") + cellXml("b") + "</w:tr><w:tr>" + cellXml("c") + cellXml("d") + "</w:tr></w:tbl>"
           "<w:p><w:r><w:t>After one</w:t></w:r></w:p><w:p><w:r><w:t>After two</w:t></w:r></w:p>";
}

int positionOf(WriteDoc &doc, const QString &text)
{
    return doc.story()->toPlainText().indexOf(text);
}

// The borders the cell with this text has, as written (empty: none).
QByteArray bordersOf(QByteArray docxXml, const char *text)
{
    docxXml.replace(" xml:space=\"preserve\"", "");
    const int at = docxXml.indexOf(QByteArray("<w:t>") + text + "</w:t>");
    if (at < 0) return "(no such cell)";
    const int start = docxXml.lastIndexOf("<w:tc>", at);
    const QByteArray head = docxXml.mid(start, at - start);
    const int b = head.indexOf("<w:tcBorders>");
    return b < 0 ? QByteArray() : head.mid(b, head.indexOf("</w:tcBorders>", b) - b);
}

// The order the paragraph and cell words come in the document's file.
QStringList wordsInOrder(QByteArray docxXml)
{
    docxXml.replace(" xml:space=\"preserve\"", "");
    QStringList out;
    int at = 0;
    while ((at = docxXml.indexOf("<w:t>", at)) >= 0) {
        const int end = docxXml.indexOf("</w:t>", at);
        out << QString::fromUtf8(docxXml.mid(at + 5, end - at - 5));
        at = end;
    }
    return out;
}

struct TailWin {
    WriteWindow w;
    explicit TailWin(const QByteArray &body = tableBody())
    {
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        QTextCursor c(w.document()->story());
        c.setPosition(positionOf(*w.document(), QStringLiteral("a")) );
        w.view()->setCursor(c);
        w.refreshForTest();
    }
    struct FromDocx {};
    TailWin(const QByteArray &docx, FromDocx)
    {
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(docx), QString());
        QTextCursor c(w.document()->story());
        c.setPosition(positionOf(*w.document(), QStringLiteral("a")));
        w.view()->setCursor(c);
        w.refreshForTest();
    }
    QByteArray xml() { return documentXml(w.document()->toDocx()); }
    // The cells' boxes in the view (waits for the page to be laid out).
    QHash<int, QRect> cells()
    {
        QVector<QPair<int, QRect>> found;
        for (int i = 0; i < 200 && found.isEmpty(); ++i) {
            w.view()->cellBoxesInView(&found);
            if (found.isEmpty()) QCoreApplication::processEvents();
        }
        QHash<int, QRect> out;
        for (const auto &c : std::as_const(found)) out.insert(c.first, c.second);
        return out;
    }
};

void drag(QWidget *vp, const QPoint &from, const QPoint &to, int steps = 8)
{
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
    for (int i = 1; i <= steps; ++i) QTest::mouseMove(vp, from + (to - from) * i / steps);
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, to);
}

} // namespace

void WriteTests::thePathOfABorderPainterPaintsTheSidesItRunsAlong()
{
    using namespace jp::flow;
    std::vector<PaintCell> cells = {{QRectF(0, 0, 100, 50), 1}, {QRectF(100, 0, 100, 50), 2}, {QRectF(0, 50, 100, 50), 3}, {QRectF(100, 50, 100, 50), 4}};
    auto has = [](const std::vector<PaintedSide> &v, int key, CellSide side) {
        return std::any_of(v.begin(), v.end(), [&](const PaintedSide &s) { return s.key == key && s.side == side; });
    };
    // Down the line between the two upper cells, over most of it: the side of each that touches it.
    auto down = sidesUnderPath(cells, {{100, 4}, {100, 25}, {100, 46}}, 3);
    QCOMPARE(int(down.size()), 2);
    QVERIFY(has(down, 1, CellSide::Right));
    QVERIFY(has(down, 2, CellSide::Left));
    // Over less than half of it, nothing.
    QCOMPARE(int(sidesUnderPath(cells, {{100, 4}, {100, 20}}, 3).size()), 0);
    // Across it, a stroke that crosses the line paints nothing.
    QCOMPARE(int(sidesUnderPath(cells, {{80, 25}, {120, 25}}, 3).size()), 0);
    // A stroke through the middle of a cell, along neither of its lines, paints nothing.
    QCOMPARE(int(sidesUnderPath(cells, {{20, 25}, {80, 25}}, 3).size()), 0);
    // The outside edge of the table, and the line that is between two rows, over the width of both columns: the sides above and below it.
    auto across = sidesUnderPath(cells, {{2, 50}, {100, 50}, {198, 50}}, 3);
    QCOMPARE(int(across.size()), 4);
    QVERIFY(has(across, 1, CellSide::Bottom));
    QVERIFY(has(across, 3, CellSide::Top));
    QVERIFY(has(across, 2, CellSide::Bottom));
    QVERIFY(has(across, 4, CellSide::Top));
    auto outside = sidesUnderPath(cells, {{2, 0}, {198, 0}}, 3);
    QCOMPARE(int(outside.size()), 2);
    QVERIFY(has(outside, 1, CellSide::Top));
    QVERIFY(has(outside, 2, CellSide::Top));
}

void WriteTests::aBorderPainterPathIsCutAtTheMostPiecesItLooksAt()
{
    using namespace jp::flow;
    // A path of many points, one point apart, along a line; the only cell is far along it, past where the path is cut.
    std::vector<PaintCell> cells = {{QRectF(5000, 0, 100, 50), 1}};
    std::vector<QPointF> path;
    for (int x = 0; x <= 5200; ++x) path.push_back({double(x), 0});
    qint64 work = 0;
    QCOMPARE(int(sidesUnderPath(cells, path, 3, &work).size()), 0);
    QVERIFY(work <= qint64(kMostPaintPieces) * 4);   // (the pieces looked at, for each side of the cell)
    // The same path, short enough, does paint it.
    path.assign(5120 - 4096 > 0 ? 0 : 0, QPointF());
    for (int x = 4990; x <= 5200; ++x) path.push_back({double(x), 0});
    QCOMPARE(int(sidesUnderPath(cells, path, 3).size()), 1);
}

void WriteTests::aBorderPainterFindsTheSameSidesAnywhereOnThePage()
{
    using namespace jp::flow;
    constexpr double reach = 3;
    // The answer worked out side by side against every piece, for paths made only of horizontal and vertical pieces: a side is painted when the pieces
    // within the reach of its line cover at least half of its length.
    auto brute = [&](const std::vector<PaintCell> &cells, const std::vector<QPointF> &path) {
        std::set<std::pair<int, int>> out;
        for (const PaintCell &c : cells)
            for (const CellSide side : {CellSide::Top, CellSide::Left, CellSide::Bottom, CellSide::Right}) {
                const bool horizontal = side == CellSide::Top || side == CellSide::Bottom;
                const double at = side == CellSide::Top ? c.box.top() : side == CellSide::Bottom ? c.box.bottom() : side == CellSide::Left ? c.box.left() : c.box.right();
                const double from = horizontal ? c.box.left() : c.box.top(), to = horizontal ? c.box.right() : c.box.bottom();
                std::vector<std::pair<double, double>> spans;
                for (size_t i = 1; i < path.size(); ++i) {
                    const double pa = horizontal ? path[i - 1].y() : path[i - 1].x(), qa = horizontal ? path[i].y() : path[i].x();
                    const double pb = horizontal ? path[i - 1].x() : path[i - 1].y(), qb = horizontal ? path[i].x() : path[i].y();
                    if (pa != qa || std::abs(pa - at) > reach) continue;   // (only pieces along the line count here)
                    spans.push_back({std::max(std::min(pb, qb), from), std::min(std::max(pb, qb), to)});
                }
                std::sort(spans.begin(), spans.end());
                double covered = 0, end = from;
                for (const auto &sp : spans)
                    if (sp.second > std::max(sp.first, end)) {
                        covered += sp.second - std::max(sp.first, end);
                        end = sp.second;
                    }
                if (covered * 2 >= to - from) out.insert({c.key, int(side)});
            }
        return out;
    };
    auto found = [](const std::vector<PaintedSide> &v) {
        std::set<std::pair<int, int>> out;
        for (const PaintedSide &s : v) out.insert({s.key, int(s.side)});
        return out;
    };
    // Four columns by three rows of cells 40 by 20, the table's corner at each place: below and left of the page (negative squares of the grid), at the
    // start, across the zero lines, and very far away (past the range where squares of the grid are told apart, where they only share candidates).
    const QPointF corners[] = {{-1, -1}, {0, 0}, {-33, -5}, {-1000.5, -777}, {-31.5, 12}, {1e9, -1e9}, {-3e10, 3e10}, {-1e12, -1e12}, {1e15, 1e15}};
    for (const QPointF &o : corners) {
        std::vector<PaintCell> cells;
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 4; ++c) cells.push_back({QRectF(o.x() + 40 * c, o.y() + 20 * r, 40, 20), r * 4 + c});
        const std::vector<std::vector<QPointF>> paths = {
            {{o.x() + 40, o.y() - 2}, {o.x() + 40, o.y() + 30}, {o.x() + 40, o.y() + 60}},   // down a line between columns, past the table's top
            {{o.x() - 5, o.y() + 20}, {o.x() + 80, o.y() + 20}, {o.x() + 160, o.y() + 20}},   // along a line between rows, past the left edge
            {{o.x() + 160, o.y()}, {o.x() + 160, o.y() + 60}, {o.x() + 100, o.y() + 60}},   // down the right edge, then along the foot
            {{o.x(), o.y()}, {o.x(), o.y() + 60}},   // the left edge
            {{o.x() + 10, o.y() + 10}, {o.x() + 20, o.y() + 10}},   // through the middle of a cell: nothing
            {{o.x() - 500, o.y() - 500}, {o.x() - 500, o.y() - 400}},   // far from the table: nothing
        };
        for (size_t i = 0; i < paths.size(); ++i) {
            const auto want = brute(cells, paths[i]);
            const auto got = found(sidesUnderPath(cells, paths[i], reach));
            QVERIFY2(got == want, qPrintable(QStringLiteral("corner %1,%2 path %3: %4 sides, want %5").arg(o.x()).arg(o.y()).arg(i).arg(got.size()).arg(want.size())));
            if (i < 4) QVERIFY(!want.empty());
        }
    }
    // One cell as large as the page's numbers allow is found by a path along its edge, and the looking stays counted.
    std::vector<PaintCell> big = {{QRectF(-1e12, -1e12, 2e12, 2e12), 7}, {QRectF(-40, -20, 40, 20), 8}};
    qint64 work = 0;
    const auto onBig = found(sidesUnderPath(big, {{-1e12, -5e11}, {-1e12, 5e11}}, reach, &work));
    QVERIFY(onBig.count({7, int(CellSide::Left)}));
    QVERIFY(work > 0 && work <= kMostPaintComparisons);
    // A point that is not a number, or at infinity, does no harm.
    const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
    sidesUnderPath(big, {{nan, 0}, {0, nan}}, reach, &work);
    QVERIFY(work <= kMostPaintComparisons);
    sidesUnderPath(big, {{-inf, 0}, {inf, 0}}, reach, &work);
    QVERIFY(work <= kMostPaintComparisons);
}

void WriteTests::aScribbleOverAHugeTableIsBoundedByACountedNumberOfLooks()
{
    using namespace jp::flow;
    // 200 columns by 252 rows of cells ten points square: 50,400 cells, and a path of 4,096 points that crosses the whole table again and again.
    std::vector<PaintCell> cells;
    for (int r = 0; r < 252; ++r)
        for (int c = 0; c < 200; ++c) cells.push_back({QRectF(c * 10, r * 10, 10, 10), r * 200 + c});
    std::vector<QPointF> scribble;
    for (int i = 0; i <= kMostPaintPieces; ++i) scribble.push_back({double((i * 37) % 2000), double((i * 53) % 2520)});
    qint64 work = 0;
    sidesUnderPath(cells, scribble, 3, &work);
    QVERIFY2(work <= kMostPaintComparisons && work > kMostPaintComparisons - 8, qPrintable(QString::number(work)));   // (the path is cut where the looking is spent)
    // A line of the size of a drag along a few cells takes a few steps, and finds the sides.
    qint64 small = 0;
    const auto sides = sidesUnderPath(cells, {{100, 4}, {100, 26}, {100, 36}}, 3, &small);
    QVERIFY(small > 0 && small < 500);
    QVERIFY(std::any_of(sides.begin(), sides.end(), [](const PaintedSide &s) { return s.key == 10 && s.side == CellSide::Left; }));
}

void WriteTests::aBorderPainterDragThatStartsOutsideATableSaysSoOnce()
{
    TailWin win;
    win.w.view()->paginateAll();
    WriteDoc *doc = win.w.document();
    QWidget *vp = win.w.view()->viewport();
    win.w.act(QStringLiteral("table.paintBorder"))->trigger();
    QRect before;
    QVERIFY(win.w.view()->positionRect(positionOf(*doc, QStringLiteral("Before")), &before));
    QSignalSpy said(win.w.view(), &PageView::notice);
    const quint64 serial = doc->nextStepSerial();
    drag(vp, before.center(), before.center() + QPoint(60, 0));
    QCOMPARE(said.size(), 1);
    QVERIFY2(said.first().first().toString().contains(QStringLiteral("Drag along the lines of a table")), qPrintable(said.first().first().toString()));
    QCOMPARE(doc->nextStepSerial(), serial);
}

void WriteTests::paintingBordersPutsALineOnBothCellsInOneStepAndTheFileKeepsIt()
{
    auto doc = open(makeDocx(tableBody()));
    const int a = positionOf(*doc, QStringLiteral("a")), b = positionOf(*doc, QStringLiteral("b"));
    flow::TableLine line{flow::TableLine::Style::Double, 1.5, QColor(0xC0, 0x39, 0x2B)};
    const QString before = plain(*doc);
    QVERIFY(paintBorderEdges(*doc, {{a, BorderSide::Right}, {b, BorderSide::Left}}, line));
    QByteArray xml = documentXml(doc->toDocx());
    QVERIFY2(bordersOf(xml, "a").contains("<w:right w:val=\"double\" w:sz=\"12\""), bordersOf(xml, "a").constData());
    QVERIFY(bordersOf(xml, "a").contains("C0392B"));
    QVERIFY(bordersOf(xml, "b").contains("<w:left w:val=\"double\""));
    QVERIFY(bordersOf(xml, "c").isEmpty());
    QVERIFY(bordersOf(xml, "d").isEmpty());
    QCOMPARE(plain(*doc), before);
    // One undo takes the whole painting back.
    doc->story()->undo();
    xml = documentXml(doc->toDocx());
    QVERIFY(bordersOf(xml, "a").isEmpty());
    QVERIFY(bordersOf(xml, "b").isEmpty());
    // A line that is not visible takes a border off: the cell says none for the side.
    QVERIFY(paintBorderEdges(*doc, {{a, BorderSide::Right}}, line));
    QVERIFY(paintBorderEdges(*doc, {{a, BorderSide::Right}}, flow::TableLine()));
    QVERIFY2(bordersOf(documentXml(doc->toDocx()), "a").contains("<w:right w:val=\"nil\"/>"), bordersOf(documentXml(doc->toDocx()), "a").constData());
    // Edges of no table, or none at all, change nothing.
    const quint64 serial = doc->nextStepSerial();
    QVERIFY(!paintBorderEdges(*doc, {}, line));
    QCOMPARE(doc->nextStepSerial(), serial);
}

void WriteTests::draggingTheBorderPainterAlongALinePutsTheBorderOnBothSides()
{
    TailWin win;
    win.w.view()->paginateAll();
    const QHash<int, QRect> cells = win.cells();
    QCOMPARE(cells.size(), 4);
    const int a = positionOf(*win.w.document(), QStringLiteral("a")), b = positionOf(*win.w.document(), QStringLiteral("b"));
    QVERIFY(cells.contains(a) && cells.contains(b));
    QWidget *vp = win.w.view()->viewport();
    win.w.act(QStringLiteral("table.paintBorder"))->trigger();
    QCOMPARE(int(win.w.view()->tableTool()), int(PageView::TableTool::PaintBorder));
    QVERIFY(win.w.act(QStringLiteral("table.paintBorder"))->isChecked());
    // Down the line between a and b, from near the top of the row to near its bottom.
    const QRect ra = cells.value(a);
    const int x = ra.right() + 1;
    const QString before = plain(*win.w.document());
    drag(vp, QPoint(x, ra.top() + ra.height() / 10), QPoint(x, ra.bottom() - ra.height() / 10));
    QByteArray xml = win.xml();
    QVERIFY2(bordersOf(xml, "a").contains("<w:right w:val=\"single\""), bordersOf(xml, "a").constData());
    QVERIFY(bordersOf(xml, "b").contains("<w:left w:val=\"single\""));
    QVERIFY(bordersOf(xml, "c").isEmpty());
    QVERIFY(bordersOf(xml, "d").isEmpty());
    QCOMPARE(plain(*win.w.document()), before);
    // The tool stays on for the next drag; Esc puts it down.
    QCOMPARE(int(win.w.view()->tableTool()), int(PageView::TableTool::PaintBorder));
    // One undo.
    win.w.document()->story()->undo();
    QVERIFY(bordersOf(win.xml(), "a").isEmpty());
    // A drag across a cell's middle paints nothing.
    const quint64 serial = win.w.document()->nextStepSerial();
    drag(vp, QPoint(ra.left() + 8, ra.center().y()), QPoint(ra.right() - 8, ra.center().y()));
    QCOMPARE(win.w.document()->nextStepSerial(), serial);
    QTest::keyClick(vp, Qt::Key_Escape);
    QCOMPARE(int(win.w.view()->tableTool()), int(PageView::TableTool::None));
    QVERIFY(!win.w.act(QStringLiteral("table.paintBorder"))->isChecked());
}

void WriteTests::theBorderPainterWithNoBorderAsItsStyleErasesTheLinesItIsDraggedAlong()
{
    TailWin win;
    win.w.view()->paginateAll();
    QTextCursor c = win.w.view()->cursor();
    setBorders(*win.w.document(), c, BorderSide::All, flow::TableLine{flow::TableLine::Style::Single, 1, QColor()});
    win.w.view()->refresh();
    QVERIFY(bordersOf(win.xml(), "b").contains("<w:left w:val=\"single\""));
    const QHash<int, QRect> cells = win.cells();
    const int a = positionOf(*win.w.document(), QStringLiteral("a"));
    const QRect ra = cells.value(a);
    // The pen's style menu has No Border; the command takes it as the style.
    win.w.act(QStringLiteral("table.paintBorder"))->trigger();
    win.w.view()->setBorderPen(flow::TableLine());
    drag(win.w.view()->viewport(), QPoint(ra.left() + 8, ra.bottom()), QPoint(ra.right() - 8, ra.bottom()));
    const QByteArray xml = win.xml();
    QVERIFY2(bordersOf(xml, "a").contains("<w:bottom w:val=\"nil\"/>"), bordersOf(xml, "a").constData());
    QVERIFY(bordersOf(xml, "c").contains("<w:top w:val=\"nil\"/>"));
    QVERIFY(bordersOf(xml, "a").contains("<w:top w:val=\"single\""));   // (the other sides stay)
}

void WriteTests::paintedBordersSurviveSaveAndOpenInEveryFormat()
{
    TailWin win;
    win.w.view()->paginateAll();
    QTextCursor c = win.w.view()->cursor();
    const int a = positionOf(*win.w.document(), QStringLiteral("a")), b = positionOf(*win.w.document(), QStringLiteral("b"));
    QVERIFY(paintBorderEdges(*win.w.document(), {{a, BorderSide::Right}, {b, BorderSide::Left}}, flow::TableLine{flow::TableLine::Style::Dashed, 2, QColor(0x2B, 0x57, 0xB5)}));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    for (const QString &name : {QStringLiteral("painted.docx"), QStringLiteral("painted.odt"), QStringLiteral("painted.rtf")}) {
        const QString path = dir.filePath(name);
        QVERIFY2(win.w.saveTo(path, true), qPrintable(name));
        WriteWindow back;
        back.resize(900, 700);
        QVERIFY2(back.openFile(path), qPrintable(name));
        QVERIFY(back.document());
        const QByteArray xml = documentXml(back.document()->toDocx());
        const QByteArray left = bordersOf(xml, "a"), right = bordersOf(xml, "b");
        // (each format keeps the side, the dashes, and the color; what the file cannot say is stated in the Help topic for tables)
        QVERIFY2(left.contains("<w:right w:val=\"dashed\"") && left.contains("2B57B5"), qPrintable(name + QStringLiteral(": ") + QString::fromLatin1(left)));
        QVERIFY2(right.contains("<w:left w:val=\"dashed\""), qPrintable(name + QStringLiteral(": ") + QString::fromLatin1(right)));
        QVERIFY2(!bordersOf(xml, "d").contains("dashed"), qPrintable(name));
    }
}

void WriteTests::paintingBordersWithTrackChangesOnIsRecordedAsTheOtherBorderCommandsAre()
{
    auto viaCommand = open(makeDocx(tableBody()));
    auto viaPainter = open(makeDocx(tableBody()));
    viaCommand->setTrackChanges(true);
    viaPainter->setTrackChanges(true);
    QTextCursor c(viaCommand->story());
    c.setPosition(positionOf(*viaCommand, QStringLiteral("a")));
    setBorders(*viaCommand, c, BorderSide::Right, flow::TableLine{flow::TableLine::Style::Single, 0.5, QColor()});
    QVERIFY(paintBorderEdges(*viaPainter, {{positionOf(*viaPainter, QStringLiteral("a")), BorderSide::Right}}, flow::TableLine{flow::TableLine::Style::Single, 0.5, QColor()}));
    const QByteArray one = documentXml(viaCommand->toDocx()), two = documentXml(viaPainter->toDocx());
    // Both record the change as a change of the cell's properties (the same as each other), and the painted one has its line.
    QVERIFY(one.contains("<w:tcPrChange") && two.contains("<w:tcPrChange"));
    QVERIFY(!two.contains("<w:ins ") && !two.contains("<w:del "));
    QVERIFY(bordersOf(two, "a").contains("<w:right w:val=\"single\""));
    // Neither says it was not recorded.
    QVERIFY(viaCommand->trackNotice.isEmpty());
    QVERIFY(viaPainter->trackNotice.isEmpty());
}

void WriteTests::theBorderPainterIsInTheTableDesignTabAndTheCellMenu()
{
    TailWin win;
    QVERIFY(win.w.act(QStringLiteral("table.paintBorder")));
    QCOMPARE(win.w.act(QStringLiteral("table.paintBorder"))->text(), QStringLiteral("Border Painter"));
    QVERIFY(win.w.ribbon()->tab(QStringLiteral("Table Design")));
    win.w.view()->paginateAll();
    QStringList ids;
    QTimer::singleShot(150, [&] {
        if (auto *m = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
            std::function<void(QMenu *)> collect = [&](QMenu *menu) {
                for (QAction *action : menu->actions()) {
                    if (action->menu()) collect(action->menu());
                    ids << action->objectName();
                }
            };
            collect(m);
            m->close();
        }
    });
    Q_EMIT win.w.view()->contextMenuWanted(win.w.view()->mapToGlobal(QPoint(300, 300)));
    QVERIFY2(ids.contains(QStringLiteral("table.paintBorder")), qPrintable(ids.join(QLatin1Char('|'))));
    QVERIFY(ids.contains(QStringLiteral("table.moveUp")) && ids.contains(QStringLiteral("table.moveDown")));
}

// The Borders menu draws the line set by Pen Style, Pen Weight, and Pen Color (it always drew a thin black one), and records it with Track Changes on; before a pen is set, the line is thin and automatic.
void WriteTests::theBordersMenuDrawsThePensLine()
{
    TailWin win;
    WriteDoc *doc = win.w.document();
    win.w.ribbon()->buildAllTabs();
    const auto pen = [&](const char *button, const QString &choice) {
        for (QToolButton *b : win.w.ribbon()->findChildren<QToolButton *>())
            if (b->text() == QLatin1String(button) && b->menu())
                for (QAction *a : b->menu()->actions())
                    if (a->text() == choice) {
                        a->trigger();
                        return true;
                    }
        return false;
    };
    const auto cellOf = [&](const char *text) { return doc->flow().tables.get(cellKeyOf(doc->story()->findBlock(positionOf(*doc, QLatin1String(text)))))->cell; };
    const auto put = [&](const char *command, const char *from, const char *to) {
        QTextCursor c(doc->story());
        c.setPosition(positionOf(*doc, QLatin1String(from)));
        c.setPosition(positionOf(*doc, QLatin1String(to)) + 1, QTextCursor::KeepAnchor);   // (past its letter: a selection that ends where a cell begins is not in it)
        win.w.view()->setCursor(c);
        win.w.act(QLatin1String(command))->trigger();
    };
    using Line = flow::TableLine;
    put("table.border.bottom", "a", "a");
    QVERIFY(cellOf("a").bottom);
    QVERIFY(*cellOf("a").bottom == (Line{Line::Style::Single, 0.5, QColor()}));

    const QColor red(0xE0, 0x10, 0x20);
    ColorButton *color = nullptr;
    for (ColorButton *b : win.w.ribbon()->findChildren<ColorButton *>())
        if (b->text() == QStringLiteral("Pen Color")) color = b;
    QVERIFY(color);
    Q_EMIT color->colorPicked(ColorRef::rgb(red));
    QVERIFY(pen("Pen Weight", QStringLiteral("3 pt")));
    QVERIFY(pen("Pen Style", QStringLiteral("Dashed")));
    const Line line{Line::Style::Dashed, 3, red};
    doc->setTrackChanges(true);
    put("table.border.all", "a", "d");
    for (const char *cell : {"a", "b", "c", "d"}) {
        const auto now = cellOf(cell);
        for (const auto &side : {now.left, now.top, now.right, now.bottom}) QVERIFY2(side && *side == line, cell);
    }
    QVERIFY(documentXml(doc->toDocx()).contains("<w:tcPrChange"));
    QVERIFY(doc->trackNotice.isEmpty());
    doc->undo();
    QVERIFY(*cellOf("a").bottom == (Line{Line::Style::Single, 0.5, QColor()}));
    doc->setTrackChanges(false);
    // The pen style No Border is the border painter's eraser: a command that names a border still draws one, and No Border takes it off.
    QVERIFY(pen("Pen Style", QStringLiteral("No Border")));
    put("table.border.right", "d", "d");
    QVERIFY(cellOf("d").right && *cellOf("d").right == line);
    put("table.border.none", "d", "d");
    QVERIFY(!cellOf("d").right || !cellOf("d").right->visible());
}

void WriteTests::aTableHandleAtTheCornerMovesTheTableWhenPulledAndSelectsItWhenClicked()
{
    TailWin win;
    win.w.view()->paginateAll();
    QRect handle;
    for (int i = 0; i < 200 && !win.w.view()->moveHandleInView(&handle); ++i) QCoreApplication::processEvents();
    QVERIFY(win.w.view()->moveHandleInView(&handle));
    const QHash<int, QRect> cells = win.cells();
    const int a = positionOf(*win.w.document(), QStringLiteral("a"));
    QVERIFY(handle.right() <= cells.value(a).left() + 1 && handle.bottom() <= cells.value(a).top() + 1);   // (at the upper left corner, outside the cells)
    QWidget *vp = win.w.view()->viewport();
    // A click selects the whole table.
    QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, handle.center());
    QTextCursor sel = win.w.view()->cursor();
    QVERIFY(sel.hasSelection());
    QVERIFY(sel.selectionStart() <= a);
    QVERIFY(sel.selectionEnd() > positionOf(*win.w.document(), QStringLiteral("d")));
    QCOMPARE(wordsInOrder(win.xml()), (QStringList{"Before", "a", "b", "c", "d", "After one", "After two"}));
    // Pulled to the paragraph "After two": the table goes before it, as one step.
    QTextCursor c(win.w.document()->story());
    c.setPosition(positionOf(*win.w.document(), QStringLiteral("After two")) + 3);
    QRect where;
    QVERIFY(win.w.view()->positionRect(c.position(), &where));
    win.w.view()->setCursor(QTextCursor(win.w.document()->story()));
    QTextCursor inA(win.w.document()->story());
    inA.setPosition(a);
    win.w.view()->setCursor(inA);
    QVERIFY(win.w.view()->moveHandleInView(&handle));
    drag(vp, handle.center(), where.center());
    QCOMPARE(wordsInOrder(win.xml()), (QStringList{"Before", "After one", "a", "b", "c", "d", "After two"}));
    QVERIFY(win.w.view()->cursor().hasSelection());
    win.w.document()->story()->undo();
    QCOMPARE(wordsInOrder(win.xml()), (QStringList{"Before", "a", "b", "c", "d", "After one", "After two"}));
    // Let go inside the table: nothing moves.
    inA.setPosition(a);
    win.w.view()->setCursor(inA);
    QVERIFY(win.w.view()->moveHandleInView(&handle));
    const QRect rd = win.cells().value(positionOf(*win.w.document(), QStringLiteral("d")));
    drag(vp, handle.center(), rd.center());
    QCOMPARE(wordsInOrder(win.xml()), (QStringList{"Before", "a", "b", "c", "d", "After one", "After two"}));
    // Esc during a pull lets it go.
    QVERIFY(win.w.view()->moveHandleInView(&handle));
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, handle.center());
    QTest::mouseMove(vp, where.center());
    QTest::mouseMove(vp, where.center() + QPoint(0, 2));
    QTest::keyClick(vp, Qt::Key_Escape);
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, where.center());
    QCOMPARE(wordsInOrder(win.xml()), (QStringList{"Before", "a", "b", "c", "d", "After one", "After two"}));
}

void WriteTests::movingATableKeepsItsCellsAndBordersThroughEveryFormat()
{
    TailWin win;
    win.w.view()->paginateAll();
    WriteDoc *doc = win.w.document();
    const int a = positionOf(*doc, QStringLiteral("a")), b = positionOf(*doc, QStringLiteral("b"));
    QVERIFY(paintBorderEdges(*doc, {{a, BorderSide::Right}, {b, BorderSide::Left}}, flow::TableLine{flow::TableLine::Style::Double, 1.5, QColor()}));
    QTextCursor c = win.w.view()->cursor();
    QVERIFY(moveTable(*doc, c, positionOf(*doc, QStringLiteral("a")), positionOf(*doc, QStringLiteral("After two"))));
    QCOMPARE(wordsInOrder(win.xml()), (QStringList{"Before", "After one", "a", "b", "c", "d", "After two"}));
    QVERIFY(bordersOf(win.xml(), "a").contains("<w:right w:val=\"double\""));
    QTemporaryDir dir;
    for (const QString &name : {QStringLiteral("moved.docx"), QStringLiteral("moved.odt"), QStringLiteral("moved.rtf")}) {
        const QString path = dir.filePath(name);
        QVERIFY2(win.w.saveTo(path, true), qPrintable(name));
        WriteWindow back;
        QVERIFY2(back.openFile(path), qPrintable(name));
        const QByteArray xml = documentXml(back.document()->toDocx());
        QCOMPARE(wordsInOrder(xml), (QStringList{"Before", "After one", "a", "b", "c", "d", "After two"}));
        QVERIFY2(bordersOf(xml, "a").contains("<w:right w:val=\"double\""), qPrintable(name));
    }
}

void WriteTests::moveTableUpAndDownGoPastOneParagraphEach()
{
    auto doc = open(makeDocx(tableBody()));
    QTextCursor c(doc->story());
    c.setPosition(positionOf(*doc, QStringLiteral("a")));
    QVERIFY(moveTableByParagraph(*doc, c, true));
    QCOMPARE(wordsInOrder(documentXml(doc->toDocx())), (QStringList{"a", "b", "c", "d", "Before", "After one", "After two"}));
    c.setPosition(positionOf(*doc, QStringLiteral("a")));
    QVERIFY(!moveTableByParagraph(*doc, c, true));   // (nothing above it)
    QVERIFY(!doc->tableNotice.isEmpty());
    QVERIFY(moveTableByParagraph(*doc, c, false));
    QCOMPARE(wordsInOrder(documentXml(doc->toDocx())), (QStringList{"Before", "a", "b", "c", "d", "After one", "After two"}));
    c.setPosition(positionOf(*doc, QStringLiteral("a")));
    QVERIFY(moveTableByParagraph(*doc, c, false));
    QCOMPARE(wordsInOrder(documentXml(doc->toDocx())), (QStringList{"Before", "After one", "a", "b", "c", "d", "After two"}));
    doc->story()->undo();
    QCOMPARE(wordsInOrder(documentXml(doc->toDocx())), (QStringList{"Before", "a", "b", "c", "d", "After one", "After two"}));
    // The window's commands are the same, in the table's tab and menu.
    TailWin win;
    win.w.act(QStringLiteral("table.moveDown"))->trigger();
    QCOMPARE(wordsInOrder(win.xml()), (QStringList{"Before", "After one", "a", "b", "c", "d", "After two"}));
    win.w.act(QStringLiteral("table.moveUp"))->trigger();
    QCOMPARE(wordsInOrder(win.xml()), (QStringList{"Before", "a", "b", "c", "d", "After one", "After two"}));
}

namespace {

// The paragraphs that are not in a table, each as the file writes it (the tables of these fixtures are not nested).
QList<QByteArray> paragraphsOutsideTables(QByteArray x)
{
    int at = 0;
    while ((at = x.indexOf("<w:tbl>")) >= 0) x.remove(at, x.indexOf("</w:tbl>", at) + 8 - at);
    QList<QByteArray> out;
    for (at = 0; (at = x.indexOf("<w:p", at)) >= 0;) {
        if (x[at + 4] != '>' && x[at + 4] != ' ') {
            ++at;
            continue;
        }
        const int end = x.indexOf("</w:p>", at) + 6;
        out << x.mid(at, end - at);
        at = end;
    }
    return out;
}

// Paragraphs whose marks carry run formatting and more, around a table: what a move must not touch.
QByteArray markedBody()
{
    return "<w:p><w:pPr><w:jc w:val=\"center\"/><w:rPr><w:b/></w:rPr></w:pPr><w:r><w:t>Before</w:t></w:r></w:p>"
           "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid>"
           "<w:tr>" + cellXml("a") + cellXml("b") + "</w:tr></w:tbl>"
           "<w:p><w:pPr><w:keepNext/><w:spacing w:after=\"240\"/><w:rPr><w:b/><w:i/><w:color w:val=\"FF0000\"/></w:rPr></w:pPr><w:r><w:t>After one</w:t></w:r></w:p>"
           "<w:p><w:pPr><w:rPr><w:b/></w:rPr></w:pPr><w:r><w:t>After two</w:t></w:r></w:p>";
}

QByteArray oneCellTable(const char *text)
{
    return "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr>" + cellXml(text) + "</w:tr></w:tbl>";
}

QByteArray para(const char *text)
{
    return QByteArray("<w:p><w:r><w:t>") + text + "</w:t></w:r></w:p>";
}

// What a move up or down does for the table with this text: whether the window would offer it, whether it was done, and what it said.
struct Step {
    bool offered = false, done = false;
    QString said;
};

Step stepOf(const QByteArray &body, const char *inTableWith, bool up)
{
    auto doc = open(makeDocx(body));
    QTextCursor c(doc->story());
    c.setPosition(positionOf(*doc, QString::fromLatin1(inTableWith)));
    Step s;
    s.offered = canMoveTableByParagraph(*doc, c, up);
    s.done = moveTableByParagraph(*doc, c, up);
    s.said = doc->tableNotice;
    return s;
}

QByteArray savedAndReopened(WriteWindow &w, const QString &path)
{
    if (!w.saveTo(path, true)) return "(not saved)";
    WriteWindow back;
    if (!back.openFile(path)) return "(not opened)";
    return documentXml(back.document()->toDocx());
}

} // namespace

void WriteTests::movingATableLeavesEveryOtherParagraphAsItWasSavedUpAndDown()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    for (const bool up : {true, false}) {
        for (const QString &ext : {QStringLiteral("docx"), QStringLiteral("odt"), QStringLiteral("rtf")}) {
            const QString tag = QStringLiteral("%1 %2").arg(up ? QStringLiteral("up") : QStringLiteral("down"), ext);
            TailWin still(markedBody());
            const QList<QByteArray> before = paragraphsOutsideTables(savedAndReopened(still.w, dir.filePath(QStringLiteral("still.") + ext)));
            TailWin moved(markedBody());
            QTextCursor c = moved.w.view()->cursor();
            QVERIFY2(moveTableByParagraph(*moved.w.document(), c, up), qPrintable(tag));
            const QList<QByteArray> after = paragraphsOutsideTables(savedAndReopened(moved.w, dir.filePath(QStringLiteral("moved.") + ext)));
            QCOMPARE(after.size(), before.size());
            for (int i = 0; i < before.size(); ++i) QVERIFY2(after[i] == before[i], qPrintable(tag + QStringLiteral(": ") + QString::fromLatin1(before[i]) + QStringLiteral(" became ") + QString::fromLatin1(after[i])));
            if (ext == QLatin1String("docx")) QVERIFY2(before[1].contains("<w:b/>") && before[1].contains("<w:i/>") && before[1].contains("FF0000"), before[1].constData());   // (the file keeps the marks at all)
        }
    }
}

void WriteTests::aTableIsOfferedAMoveOnlyWhereTheMoveIsDoneAndAFailedMoveSaysWhy()
{
    // (body, text in the table, direction, offered, said when it is not)
    struct Case {
        QByteArray body;
        const char *table;
        bool up, offered;
        const char *said;   // a part of the notice when the move is refused
    };
    const Case cases[] = {
        {oneCellTable("t") + para("p") + para("q"), "t", true, false, "no paragraph above"},
        {oneCellTable("t") + para("p") + para("q"), "t", false, true, ""},
        {para("p") + oneCellTable("t") + para("q"), "t", true, true, ""},
        {para("p") + oneCellTable("t") + para("q"), "t", false, false, "last paragraph"},
        {para("p") + oneCellTable("t") + para("q") + para("r"), "t", false, true, ""},
        // table, one paragraph, table: the first cannot go down and the second cannot go up, and each says what is true
        {oneCellTable("t") + para("p") + oneCellTable("u") + para("q"), "t", false, false, "against another table"},
        {oneCellTable("t") + para("p") + oneCellTable("u") + para("q"), "u", true, false, "against another table"},
        {oneCellTable("t") + para("p") + oneCellTable("u") + para("q") + para("r"), "u", false, true, ""},
        {para("o") + oneCellTable("t") + para("p") + oneCellTable("u") + para("q"), "t", true, true, ""},
    };
    int n = 0;
    for (const Case &c : cases) {
        const Step s = stepOf(c.body, c.table, c.up);
        const QString why = QStringLiteral("case %1").arg(n++);
        QVERIFY2(s.offered == c.offered, qPrintable(why + QStringLiteral(" offered")));
        QVERIFY2(s.done == c.offered, qPrintable(why + QStringLiteral(" done: ") + s.said));
        if (!c.offered) QVERIFY2(s.said.contains(QString::fromLatin1(c.said)), qPrintable(why + QStringLiteral(": ") + s.said));
    }
    // The window's command is off in the same places.
    TailWin win(oneCellTable("t") + para("p") + oneCellTable("u") + para("q"));
    QTextCursor in(win.w.document()->story());
    in.setPosition(positionOf(*win.w.document(), QStringLiteral("t")));
    win.w.view()->setCursor(in);
    win.w.refreshForTest();
    QVERIFY(!win.w.act(QStringLiteral("table.moveDown"))->isEnabled());
    QVERIFY(!win.w.act(QStringLiteral("table.moveUp"))->isEnabled());
}

void WriteTests::aTableIsNotPutRightAgainstAnotherTable()
{
    auto doc = open(makeDocx(oneCellTable("t") + para("p") + oneCellTable("u") + para("q") + para("r")));
    const QStringList was = wordsInOrder(documentXml(doc->toDocx()));
    const quint64 serial = doc->nextStepSerial();
    QTextCursor c(doc->story());
    // Dropped where the paragraph after the other table is: the two would meet.
    QVERIFY(!moveTable(*doc, c, positionOf(*doc, QStringLiteral("t")), positionOf(*doc, QStringLiteral("q"))));
    QVERIFY2(doc->tableNotice.contains(QStringLiteral("against another table")), qPrintable(doc->tableNotice));
    // The second table dropped where the paragraph after the first one is: the same.
    QVERIFY(!moveTable(*doc, c, positionOf(*doc, QStringLiteral("u")), positionOf(*doc, QStringLiteral("p"))));
    QVERIFY(doc->tableNotice.contains(QStringLiteral("against another table")));
    QCOMPARE(wordsInOrder(documentXml(doc->toDocx())), was);
    QCOMPARE(doc->nextStepSerial(), serial);
    // Dropped where a paragraph is between them, it goes.
    QVERIFY(moveTable(*doc, c, positionOf(*doc, QStringLiteral("t")), positionOf(*doc, QStringLiteral("r"))));
    QCOMPARE(wordsInOrder(documentXml(doc->toDocx())), (QStringList{"p", "u", "q", "t", "r"}));
}

void WriteTests::aTablePulledAndLetGoInAnotherTableMovesNothingAndSaysSo()
{
    TailWin win(oneCellTable("t") + para("p") + oneCellTable("u") + para("q"));
    win.w.view()->paginateAll();
    WriteDoc *doc = win.w.document();
    const QStringList was = wordsInOrder(win.xml());
    QRect handle;
    for (int i = 0; i < 200 && !win.w.view()->moveHandleInView(&handle); ++i) QCoreApplication::processEvents();
    QVERIFY(win.w.view()->moveHandleInView(&handle));
    QRect inU;
    QVERIFY(win.w.view()->positionRect(positionOf(*doc, QStringLiteral("u")), &inU));
    QSignalSpy said(win.w.view(), &PageView::notice);
    const quint64 serial = doc->nextStepSerial();
    drag(win.w.view()->viewport(), handle.center(), inU.center() + QPoint(2, 0));
    QCOMPARE(wordsInOrder(win.xml()), was);
    QCOMPARE(doc->nextStepSerial(), serial);
    QCOMPARE(said.size(), 1);
    QVERIFY2(said.first().first().toString().contains(QStringLiteral("between paragraphs")), qPrintable(said.first().first().toString()));
}

void WriteTests::movingATableWithTrackChangesOnRecordsNothingAsDeleteTableDoesNot()
{
    auto moved = open(makeDocx(tableBody()));
    auto deleted = open(makeDocx(tableBody()));
    moved->setTrackChanges(true);
    deleted->setTrackChanges(true);
    QTextCursor c(moved->story());
    QVERIFY(moveTable(*moved, c, positionOf(*moved, QStringLiteral("a")), positionOf(*moved, QStringLiteral("After two"))));
    QTextCursor d(deleted->story());
    d.setPosition(positionOf(*deleted, QStringLiteral("a")));
    deleteTable(*deleted, d);
    const QByteArray x = documentXml(moved->toDocx()), y = documentXml(deleted->toDocx());
    // The move records nothing (nothing is marked as moved, and it says so), and the table is whole: each cell once, in the new place, with its row and cells. Delete Table is recorded.
    QVERIFY(!x.contains("<w:ins ") && !x.contains("<w:del "));
    QVERIFY(y.contains("<w:del "));
    QCOMPARE(x.contains("<w:moveFrom"), false);
    QCOMPARE(moved->trackNotice, untrackedNoticeText());
    QCOMPARE(wordsInOrder(x), (QStringList{"Before", "After one", "a", "b", "c", "d", "After two"}));
    QCOMPARE(x.count("<w:tc>"), 4);
    QCOMPARE(x.count("<w:tr>") + x.count("<w:tr "), 2);
    QVERIFY(!y.contains("<w:t>a</w:t>") || y.contains("<w:del "));
}

void WriteTests::aTableMoveIsOneLookAtItsNeighborsNotAWalkOfTheTable()
{
    QByteArray rows;
    for (int i = 0; i < 3000; ++i) rows += "<w:tr>" + cellXml("cell") + "</w:tr>";
    const QByteArray body = para("Before") + "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/></w:tblGrid>" + rows + "</w:tbl>" + para("After one") + para("After two");
    auto doc = open(makeDocx(body));
    QTextCursor c(doc->story());
    c.setPosition(positionOf(*doc, QStringLiteral("cell")) + 5000);
    QVERIFY(inTable(doc->story()->findBlock(c.position())));
    QVERIFY(canMoveTableByParagraph(*doc, c, true));   // (the first look finds the table; the rest are what is counted)
    const qint64 looks = tableMoveLooksForTest(), blocks = tableMoveBlocksLookedAtForTest();
    QVERIFY(canMoveTableByParagraph(*doc, c, false));
    QCOMPARE(tableMoveLooksForTest() - looks, qint64(1));
    QVERIFY2(tableMoveBlocksLookedAtForTest() - blocks <= 8, qPrintable(QString::number(tableMoveBlocksLookedAtForTest() - blocks)));
    // The window asks once for both commands.
    TailWin win(body);
    QTextCursor in(win.w.document()->story());
    in.setPosition(positionOf(*win.w.document(), QStringLiteral("cell")) + 5000);
    win.w.view()->setCursor(in);
    win.w.refreshForTest();
    const qint64 looksBefore = tableMoveLooksForTest(), blocksBefore = tableMoveBlocksLookedAtForTest();
    win.w.refreshForTest();
    QCOMPARE(tableMoveLooksForTest() - looksBefore, qint64(1));
    QVERIFY2(tableMoveBlocksLookedAtForTest() - blocksBefore <= 8, qPrintable(QString::number(tableMoveBlocksLookedAtForTest() - blocksBefore)));
    QVERIFY(win.w.act(QStringLiteral("table.moveUp"))->isEnabled() && win.w.act(QStringLiteral("table.moveDown"))->isEnabled());
}

void WriteTests::lettingGoOfAPullOnLosingTheFocusDoesNotMoveTheTableOrPaintBorders()
{
    TailWin win;
    win.w.view()->paginateAll();
    WriteDoc *doc = win.w.document();
    QWidget *vp = win.w.view()->viewport();
    QRect handle, where;
    for (int i = 0; i < 200 && !win.w.view()->moveHandleInView(&handle); ++i) QCoreApplication::processEvents();
    QVERIFY(win.w.view()->moveHandleInView(&handle));
    QVERIFY(win.w.view()->positionRect(positionOf(*doc, QStringLiteral("After two")), &where));
    const QStringList was = wordsInOrder(win.xml());
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, handle.center());
    for (int i = 1; i <= 6; ++i) QTest::mouseMove(vp, handle.center() + (where.center() - handle.center()) * i / 6);
    QFocusEvent out(QEvent::FocusOut, Qt::ActiveWindowFocusReason);
    QApplication::sendEvent(win.w.view(), &out);
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, where.center());
    QCOMPARE(wordsInOrder(win.xml()), was);
    // The border painter's drag the same.
    const QRect ra = win.cells().value(positionOf(*doc, QStringLiteral("a")));
    win.w.act(QStringLiteral("table.paintBorder"))->trigger();
    const quint64 serial = doc->nextStepSerial();
    const int x = ra.right() + 1;
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, QPoint(x, ra.top() + 4));
    for (int i = 1; i <= 8; ++i) QTest::mouseMove(vp, QPoint(x, ra.top() + 4 + (ra.height() - 8) * i / 8));
    QApplication::sendEvent(win.w.view(), &out);
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, QPoint(x, ra.bottom() - 4));
    QCOMPARE(doc->nextStepSerial(), serial);
}

void WriteTests::theMoveHandleIsNotShownWhereTheDocumentCannotBeChanged()
{
    TailWin win;
    win.w.view()->paginateAll();
    QRect handle;
    for (int i = 0; i < 200 && !win.w.view()->moveHandleInView(&handle); ++i) QCoreApplication::processEvents();
    QVERIFY(win.w.view()->moveHandleInView(&handle));
    // (read-only, and protected: both are the view held for reading)
    win.w.setReadOnly(true);
    QVERIFY(!win.w.view()->moveHandleInView(&handle));
    const QStringList was = wordsInOrder(win.xml());
    QTest::mousePress(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(40, 40));
    QTest::mouseRelease(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(40, 40));
    QCOMPARE(wordsInOrder(win.xml()), was);
    win.w.setReadOnly(false);
    QTextCursor inA(win.w.document()->story());
    inA.setPosition(positionOf(*win.w.document(), QStringLiteral("a")));
    win.w.view()->setCursor(inA);
    QVERIFY(win.w.view()->moveHandleInView(&handle));
}

void WriteTests::aTableMovesInAColumnSectionAndNotInAHeaderWithNothingLost()
{
    // A section of two columns that ends at "After two", and one after it: the table goes down past a paragraph, then past the one that ends the section.
    const QByteArray cols = "<w:p><w:pPr><w:sectPr><w:type w:val=\"continuous\"/><w:cols w:num=\"2\" w:space=\"720\"/></w:sectPr></w:pPr><w:r><w:t>After two</w:t></w:r></w:p>";
    auto doc = open(makeDocx(para("Before") + oneCellTable("t") + para("After one") + cols + para("After three")));
    QTextCursor c(doc->story());
    c.setPosition(positionOf(*doc, QStringLiteral("t")));
    QVERIFY(moveTableByParagraph(*doc, c, false));
    QVERIFY(moveTableByParagraph(*doc, c, false));
    QByteArray x = documentXml(doc->toDocx());
    QCOMPARE(wordsInOrder(x), (QStringList{"Before", "After one", "After two", "t", "After three"}));
    QCOMPARE(x.count("<w:sectPr"), 2);
    const QList<QByteArray> ps = paragraphsOutsideTables(x);
    QVERIFY2(ps[2].contains("<w:cols w:num=\"2\"") && ps[2].contains("After two"), ps[2].constData());   // (the end of the section is still on its paragraph)
    doc->story()->undo();
    doc->story()->undo();
    QCOMPARE(wordsInOrder(documentXml(doc->toDocx())), (QStringList{"Before", "t", "After one", "After two", "After three"}));
    // A table in a header: the commands are off, and nothing of the text is touched, even by a call with the header's caret.
    const QByteArray header = "<w:hdr " + QByteArray(detail_tst_write::kNs) + ">" + oneCellTable("hcell") + "<w:p><w:r><w:t>hend</w:t></w:r></w:p></w:hdr>";
    WriteWindow w;
    w.resize(1100, 800);
    w.show();
    w.setDocument(open(makeDocxWithParts(para("x") + oneCellTable("t") + para("y") + para("z"), sectionNaming({{"default", "rIdheader1"}}), {{QStringLiteral("/word/header1.xml"), header}})), QString());
    w.view()->paginateAll();
    QVERIFY(w.view()->enterHeaderFooter(0, false, true));
    QTextCursor hc(w.document()->headerFooterStory(0, false, 0));
    hc.setPosition(1);
    w.view()->setCursor(hc);
    w.refreshForTest();
    QVERIFY(!w.act(QStringLiteral("table.moveUp"))->isEnabled());
    QVERIFY(!w.act(QStringLiteral("table.moveDown"))->isEnabled());
    const QByteArray bodyBefore = documentXml(w.document()->toDocx());
    QTextCursor viaCall = w.view()->cursor();
    QVERIFY(!canMoveTableByParagraph(*w.document(), viaCall, false));
    QVERIFY(!moveTableByParagraph(*w.document(), viaCall, false));
    QVERIFY(!w.document()->tableNotice.isEmpty());
    QCOMPARE(documentXml(w.document()->toDocx()), bodyBefore);
}

void WriteTests::showNotesGoesFromAMarkToItsNoteAndBackAndFromTheTextToTheNearestMark()
{
    WriteWindow w;
    w.resize(1300, 1000);
    w.show();
    w.setDocument(open(threeNotesDocx()), QString());
    WriteDoc *doc = w.document();
    w.view()->paginateAll();
    QAction *show = w.act(QStringLiteral("refs.showNotes"));
    QVERIFY(show);
    QCOMPARE(show->text(), QStringLiteral("Show Notes"));
    const QVector<int> refs = doc->footnoteReferences(3);
    QVERIFY(!refs.isEmpty());
    QTextCursor c(doc->story());
    c.setPosition(refs.first() + 1);
    w.view()->setCursor(c);
    w.refreshForTest();
    QVERIFY(show->isEnabled());
    show->trigger();
    QVERIFY(w.view()->inNote());
    QCOMPARE(w.view()->noteEdit().id, 3);
    show->trigger();
    QVERIFY(!w.view()->inNote());
    QCOMPARE(w.view()->cursor().position(), refs.first() + 1);
    // The caret in the words before the first mark: the nearest mark after it.
    c.setPosition(1);
    w.view()->setCursor(c);
    show->trigger();
    QVERIFY(w.view()->inNote());
    QCOMPARE(w.view()->noteEdit().id, 2);
    w.view()->leaveNote(true);
    // A document with no footnotes: the command is off.
    TailWin none;
    none.w.refreshForTest();
    QVERIFY(!none.w.act(QStringLiteral("refs.showNotes"))->isEnabled());
}

// A document with both kinds of note: the first paragraph cites footnote 2, the second endnote 7, and the third footnote 3.
void WriteTests::showNotesGoesFromAnEndnoteMarkToItsEndnoteAndBackWithTheCaretReadyToEdit()
{
    const QByteArray body = citing("First paragraph", 2) + "<w:p><w:r><w:t>Second paragraph</w:t></w:r>" + endRef(7) + "</w:p>" + citing("Third paragraph", 3);
    WriteWindow w;
    w.resize(1300, 1000);
    w.show();
    w.setDocument(open(makeDocxWithParts(body, pageSection(), {{QStringLiteral("/word/footnotes.xml"), footnotesPart({{2, plainRun(" note two text")}, {3, plainRun(" note three text")}})},
                                                                  {QStringLiteral("/word/endnotes.xml"), endnotesOf({{7, "Endnote seven text"}})}},
                                         "<w:endnotePr><w:numFmt w:val=\"decimal\"/></w:endnotePr>", noteStyles())),
                  QString());
    WriteDoc *doc = w.document();
    w.view()->paginateAll();
    QAction *show = w.act(QStringLiteral("refs.showNotes"));
    QVERIFY(show);
    const QVector<int> refs = doc->endnoteReferences(7);
    QVERIFY(!refs.isEmpty());
    int from = 0, to = 0;
    QVERIFY(doc->endnoteWords(7, &from, &to));
    QTextCursor c(doc->story());
    // From the endnote's mark: into the endnote, the caret at the start of its words, and typing goes in the endnote.
    c.setPosition(refs.first() + 1);
    w.view()->setCursor(c);
    w.refreshForTest();
    QVERIFY(show->isEnabled());
    show->trigger();
    QVERIFY(!w.view()->inNote());
    QVERIFY(w.view()->inEndnote());
    QCOMPARE(w.view()->cursor().position(), from);
    QTest::keyClicks(w.view(), QStringLiteral("Zed"));
    QCOMPARE(doc->story()->toPlainText().mid(from, 3), QStringLiteral("Zed"));
    QVERIFY(w.view()->inEndnote());
    // Back: just after the mark, and the command works again from there.
    show->trigger();
    QVERIFY(!w.view()->inEndnote());
    QCOMPARE(w.view()->cursor().position(), refs.first() + 1);
    // A footnote's mark of the same document still goes to its footnote and back.
    c.setPosition(doc->footnoteReferences(2).first() + 1);
    w.view()->setCursor(c);
    show->trigger();
    QVERIFY(w.view()->inNote());
    QCOMPARE(w.view()->noteEdit().id, 2);
    show->trigger();
    QVERIFY(!w.view()->inNote());
    // From the text, the nearest mark after the caret, whichever kind: after the first paragraph's mark it is the endnote's.
    c.setPosition(doc->footnoteReferences(2).first() + 2);
    w.view()->setCursor(c);
    show->trigger();
    QVERIFY(w.view()->inEndnote());
    show->trigger();
    QVERIFY(!w.view()->inEndnote());
}

namespace {

// A window with three paragraphs, the first of three sentences, shown and active, and its text.
struct ExtendWin {
    WriteWindow w;
    QString first = QStringLiteral("One two three. Four five six. Seven eight.");
    ExtendWin()
    {
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx("<w:p><w:r><w:t>" + first.toUtf8() + "</w:t></w:r></w:p><w:p><w:r><w:t>Second paragraph here.</w:t></w:r></w:p><w:p><w:r><w:t>Third</w:t></w:r></w:p>")), QString());
        w.view()->paginateAll();
        w.activateWindow();
        w.view()->setFocus();
    }
    QTextCursor put(int position, int anchor = -1)
    {
        QTextCursor c(w.document()->story());
        c.setPosition(anchor < 0 ? position : anchor);
        c.setPosition(position, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        return c;
    }
    void key(int k, Qt::KeyboardModifiers m = Qt::NoModifier) { QTest::keyClick(w.view(), Qt::Key(k), m); }
    int at(int a) const { return w.view()->cursor().anchor() == a ? a : -1; }
    QString selected() const { return w.view()->cursor().selectedText(); }
    QLabel *label() const { return w.findChild<QLabel *>(QStringLiteral("extendStatus")); }
};

} // namespace

// F8 turns on extend mode, shown in the status bar; then the arrow keys, Home, End, Page Down, and a click extend the selection from where it began, with no Shift.
void WriteTests::f8TurnsOnExtendModeWhereTheKeysAndAClickExtendTheSelectionWithoutShift()
{
    ExtendWin e;
    QVERIFY(QTest::qWaitForWindowActive(&e.w));
    QVERIFY(e.label());
    QVERIFY(!e.label()->isVisible());
    const int two = e.first.indexOf(QLatin1String("two"));
    e.put(two);
    QVERIFY(!e.w.view()->extendMode());
    e.key(Qt::Key_F8);
    QVERIFY(e.w.view()->extendMode());
    QVERIFY(e.label()->isVisible());
    QVERIFY(!e.w.view()->cursor().hasSelection());
    for (int i = 0; i < 3; ++i) e.key(Qt::Key_Right);
    QCOMPARE(e.selected(), QStringLiteral("two"));
    e.key(Qt::Key_Home);   // (back past where it began: the selection is from the start of the line to where it began)
    QCOMPARE(e.w.view()->cursor().position(), 0);
    QCOMPARE(e.w.view()->cursor().anchor(), two);
    e.key(Qt::Key_End);
    QCOMPARE(e.w.view()->cursor().anchor(), two);
    QCOMPARE(e.w.view()->cursor().position(), int(e.first.size()));
    // A click goes on from the anchor.
    const int five = e.first.indexOf(QLatin1String("five"));
    QRect r, next;
    QVERIFY(e.w.view()->positionRect(five, &r));
    QVERIFY(e.w.view()->positionRect(five + 1, &next));
    QTest::mouseClick(e.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(r.x() + (next.x() - r.x()) / 3, r.center().y()));
    QCOMPARE(e.w.view()->cursor().anchor(), two);
    QCOMPARE(e.w.view()->cursor().position(), five);
    // Page Down goes on down, and the anchor stays.
    e.key(Qt::Key_PageDown);
    QCOMPARE(e.w.view()->cursor().anchor(), two);
    QVERIFY(e.w.view()->cursor().position() > e.first.size());
    QVERIFY(e.w.view()->extendMode());
    // With the mode off, the same keys only move the caret.
    e.key(Qt::Key_Escape);
    QVERIFY(!e.label()->isVisible());
    e.put(two);
    e.key(Qt::Key_Right);
    QVERIFY(!e.w.view()->cursor().hasSelection());
}

// Pressed again, F8 selects the word where the mode began, then its sentence, its paragraph, and the document; Shift+F8 goes one step back, down to no selection with the mode still on.
void WriteTests::f8AgainSelectsTheWordSentenceParagraphAndDocumentAndShiftF8GoesBack()
{
    ExtendWin e;
    QVERIFY(QTest::qWaitForWindowActive(&e.w));
    const int five = e.first.indexOf(QLatin1String("five")) + 2;   // (inside the word)
    e.put(five);
    e.key(Qt::Key_F8);
    QVERIFY(!e.w.view()->cursor().hasSelection());
    e.key(Qt::Key_F8);
    QCOMPARE(e.selected(), QStringLiteral("five"));
    e.key(Qt::Key_F8);
    QCOMPARE(e.selected(), QStringLiteral("Four five six. "));
    e.key(Qt::Key_F8);
    QCOMPARE(e.selected(), e.first + QChar(0x2029));
    e.key(Qt::Key_F8);
    QCOMPARE(e.w.view()->cursor().selectionStart(), 0);
    QCOMPARE(e.w.view()->cursor().selectionEnd(), e.w.document()->story()->characterCount() - 1);
    e.key(Qt::Key_F8);   // (nothing is more than the document)
    QCOMPARE(e.w.view()->cursor().selectionEnd(), e.w.document()->story()->characterCount() - 1);
    e.key(Qt::Key_F8, Qt::ShiftModifier);
    QCOMPARE(e.selected(), e.first + QChar(0x2029));
    e.key(Qt::Key_F8, Qt::ShiftModifier);
    QCOMPARE(e.selected(), QStringLiteral("Four five six. "));
    e.key(Qt::Key_F8, Qt::ShiftModifier);
    QCOMPARE(e.selected(), QStringLiteral("five"));
    e.key(Qt::Key_F8, Qt::ShiftModifier);
    QVERIFY(!e.w.view()->cursor().hasSelection());
    QCOMPARE(e.w.view()->cursor().position(), five);
    QVERIFY(e.w.view()->extendMode());
    // The first sentence of a paragraph.
    e.key(Qt::Key_Escape);
    e.put(2);
    e.key(Qt::Key_F8);
    e.key(Qt::Key_F8);
    e.key(Qt::Key_F8);
    QCOMPARE(e.selected(), QStringLiteral("One two three. "));
}

// Esc leaves extend mode and the selection stays; the keys then move the caret as ever.
void WriteTests::escapeLeavesExtendModeAndKeepsTheSelection()
{
    ExtendWin e;
    QVERIFY(QTest::qWaitForWindowActive(&e.w));
    e.put(4);
    e.key(Qt::Key_F8);
    e.key(Qt::Key_F8);
    QCOMPARE(e.selected(), QStringLiteral("two"));
    e.key(Qt::Key_Escape);
    QVERIFY(!e.w.view()->extendMode());
    QVERIFY(!e.label()->isVisible());
    QCOMPARE(e.selected(), QStringLiteral("two"));
    e.key(Qt::Key_Right);   // (an arrow key with a selection and no mode: the caret goes to its end and the selection goes)
    QVERIFY(!e.w.view()->cursor().hasSelection());
}

// Typing, Cut, and a look of the characters act on the selection that extend mode made, and leave the mode.
void WriteTests::anEditLeavesExtendModeAndActsOnTheSelection()
{
    for (int how = 0; how < 3; ++how) {
        ExtendWin e;
        QVERIFY(QTest::qWaitForWindowActive(&e.w));
        e.put(4);
        e.key(Qt::Key_F8);
        e.key(Qt::Key_F8);
        QCOMPARE(e.selected(), QStringLiteral("two"));
        if (how == 0) QTest::keyClicks(e.w.view(), QStringLiteral("2"));
        else if (how == 1) {
            e.w.refreshForTest();
            QVERIFY(e.w.act(QStringLiteral("edit.cut"))->isEnabled());
            e.w.act(QStringLiteral("edit.cut"))->trigger();
            QVERIFY2(e.w.document()->story()->toPlainText().startsWith(QLatin1String("One three.")), qPrintable(e.w.document()->story()->toPlainText().left(30)));
        }
        else e.w.act(QStringLiteral("fmt.bold"))->trigger();
        QVERIFY2(!e.w.view()->extendMode(), qPrintable(QString::number(how)));
        QVERIFY2(!e.label()->isVisible(), qPrintable(QString::number(how)));
        const QString text = e.w.document()->story()->toPlainText();
        if (how == 0) QCOMPARE(text.left(13), QStringLiteral("One 2 three. "));
        else if (how == 1) QCOMPARE(text.left(11), QStringLiteral("One three. "));   // (smart cut and paste takes the space with the word)
        else {
            QCOMPARE(text.left(14), QStringLiteral("One two three."));
            QTextCursor c(e.w.document()->story());
            c.setPosition(5);
            QVERIFY(c.charFormat().fontWeight() > QFont::Normal);   // (the character before position 5 is the "w" of the word)
        }
        // The mode is off: an arrow key moves the caret and selects nothing.
        e.key(Qt::Key_Right);
        QVERIFY(!e.w.view()->cursor().hasSelection());
    }
}

// A developer's hook, not a test: JW_TAIL_SHOTS names a folder for pictures of the border painter, the move handle, and Show Notes at work.
namespace {

// The pen the painted-border tests use: red, thick enough to be found in a picture of the page.
flow::TableLine redPen() { return flow::TableLine{flow::TableLine::Style::Single, 4.5, QColor(255, 0, 0)}; }

// The columns of a picture where red is drawn between two rows, as the first and the last (-1: none).
struct RedColumns {
    int first = -1, last = -1;
    double middle() const { return (first + last) / 2.0; }
};

RedColumns redColumns(const QImage &img, int y0, int y1, int x0 = 0, int x1 = 1 << 20)
{
    RedColumns out;
    for (int y = std::max(0, y0); y < std::min(img.height(), y1); ++y)
        for (int x = std::max(0, x0); x < std::min(img.width(), x1); ++x) {
            const QColor c = img.pixelColor(x, y);
            if (c.red() < 200 || c.green() > 90 || c.blue() > 90) continue;
            if (out.first < 0 || x < out.first) out.first = x;
            out.last = std::max(out.last, x);
        }
    return out;
}

// The page's first picture, as large as the page is in the view (so that a point of the view is a point of the picture, less the page's corner).
QImage pageAsInView(PageView *view) { return view->pageImage(0, view->pageRect(0).width()); }

// A table of two columns, "WWWWWWWW" and "i", marked right to left (the file format's visual-order property) or not.
QByteArray twoCellTable(bool rtl)
{
    return QByteArray("<w:tbl><w:tblPr>") + (rtl ? "<w:bidiVisual/>" : "") + "<w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid>"
           "<w:tr>" + cellXml("WWWWWWWW") + cellXml("i") + "</w:tr></w:tbl><w:p><w:r><w:t>End</w:t></w:r></w:p>";
}

} // namespace

// Measured on Nov 22: our layout does not read the table's right-to-left mark (it is read and written, never used): the cells are in the same places as in the same table without it,
// and a "left" border is drawn at the physical left of its cell, a "right" one at the physical right. The painter stores the side that is drawn where the pointer went, and this holds that
// down by the picture: if the layout ever mirrors a table, the sides would have to be swapped, and this fails first.
void WriteTests::aBorderPaintedInARightToLeftTableIsStoredOnTheSideThatIsDrawnWhereTheDragWent()
{
    jp::initCore();
    QList<double> leftDrawn, rightDrawn;
    for (const bool rtl : {false, true}) {
        const QString why = rtl ? QStringLiteral("right to left") : QStringLiteral("left to right");
        TailWin win(twoCellTable(rtl));
        win.w.view()->paginateAll();
        const QHash<int, QRect> cells = win.cells();
        QCOMPARE(cells.size(), 2);
        const int a = positionOf(*win.w.document(), QStringLiteral("W")), b = positionOf(*win.w.document(), QStringLiteral("i"));
        const QRect ra = cells.value(a), rb = cells.value(b);
        QVERIFY2(ra.right() <= rb.left() + 1, qPrintable(why + QStringLiteral(": the first cell is not at the left")));   // (cells are not mirrored)
        win.w.act(QStringLiteral("table.paintBorder"))->trigger();
        win.w.view()->setBorderPen(redPen());
        QWidget *vp = win.w.view()->viewport();
        const QPoint corner = win.w.view()->pageRect(0).topLeft();
        // Down the table's left edge, from the first cell's top to its bottom: the first cell's left side.
        drag(vp, QPoint(ra.left(), ra.top() + 2), QPoint(ra.left(), ra.bottom() - 2));
        QByteArray xml = win.xml();
        QVERIFY2(bordersOf(xml, "WWWWWWWW").contains("<w:left w:val=\"single\""), qPrintable(why + QStringLiteral(": ") + bordersOf(xml, "WWWWWWWW")));
        QVERIFY2(!bordersOf(xml, "WWWWWWWW").contains("<w:right"), qPrintable(why));
        QVERIFY2(bordersOf(xml, "i").isEmpty(), qPrintable(why));
        win.w.view()->refresh();
        RedColumns red = redColumns(pageAsInView(win.w.view()), ra.top() + 2 - corner.y(), ra.bottom() - 2 - corner.y());
        QVERIFY2(red.first >= 0, qPrintable(why + QStringLiteral(": no line drawn")));
        QVERIFY2(std::abs(red.middle() - (ra.left() - corner.x())) <= 4, qPrintable(why + QStringLiteral(": drawn at ") + QString::number(red.middle()) + QStringLiteral(", dragged at ") + QString::number(ra.left() - corner.x())));
        leftDrawn << red.middle() - (ra.left() - corner.x());
        // Down the line between the two cells: the first cell's right side and the second's left side, drawn where the line between them is.
        win.w.document()->story()->undo();
        const int between = ra.right() + 1;
        drag(vp, QPoint(between, ra.top() + 2), QPoint(between, ra.bottom() - 2));
        xml = win.xml();
        QVERIFY2(bordersOf(xml, "WWWWWWWW").contains("<w:right w:val=\"single\""), qPrintable(why + QStringLiteral(": ") + bordersOf(xml, "WWWWWWWW")));
        QVERIFY2(bordersOf(xml, "i").contains("<w:left w:val=\"single\""), qPrintable(why));
        QVERIFY2(!bordersOf(xml, "WWWWWWWW").contains("<w:left"), qPrintable(why));
        win.w.view()->refresh();
        red = redColumns(pageAsInView(win.w.view()), ra.top() + 2 - corner.y(), ra.bottom() - 2 - corner.y());
        QVERIFY2(red.first >= 0 && std::abs(red.middle() - (between - corner.x())) <= 4, qPrintable(why + QStringLiteral(": drawn at ") + QString::number(red.middle()) + QStringLiteral(", dragged at ") + QString::number(between - corner.x())));
        rightDrawn << red.middle() - (between - corner.x());
    }
    // The same table with and without the mark is drawn the same.
    QVERIFY(std::abs(leftDrawn[0] - leftDrawn[1]) < 1.5);
    QVERIFY(std::abs(rightDrawn[0] - rightDrawn[1]) < 1.5);
}

namespace {

// An outer table of two cells; the first holds a table of two cells ("n1", "n2"), then a paragraph ("tail"); the second is "o2".
QByteArray nestedTableBody()
{
    return "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"4000\"/><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc>"
           "<w:tbl><w:tblPr><w:tblW w:w=\"3600\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1800\"/><w:gridCol w:w=\"1800\"/></w:tblGrid><w:tr>" + cellXml("n1") + cellXml("n2") + "</w:tr></w:tbl>"
           "<w:p><w:r><w:t>tail</w:t></w:r></w:p></w:tc>" + cellXml("o2") + "</w:tr></w:tbl><w:p><w:r><w:t>End</w:t></w:r></w:p>";
}

} // namespace

// A table inside a cell is not a fragment of its own among the page's tables (the page lists the outermost tables, and each has its nested ones whole in its cells' contents):
// the drag looks for the innermost table that has the start of the drag in it, and so finds the nested one.
void WriteTests::aDragInsideANestedTablePaintsTheNestedTablesCellsAndNotTheOuterOnes()
{
    TailWin win(nestedTableBody());
    win.w.view()->paginateAll();
    PageView *view = win.w.view();
    const int n1 = positionOf(*win.w.document(), QStringLiteral("n1")), n2 = positionOf(*win.w.document(), QStringLiteral("n2"));
    QTextCursor c(win.w.document()->story());
    c.setPosition(n1);
    view->setCursor(c);
    win.w.refreshForTest();
    QRect first, second;
    QVERIFY(view->positionRect(n1, &first));
    QVERIFY(view->positionRect(n2, &second));
    // The line between the two nested cells is a cell margin (5.4 points, 7.2 pixels at the view's scale) before the second one's text, as tall as the text's line.
    const int x = second.left() - 7;
    win.w.act(QStringLiteral("table.paintBorder"))->trigger();
    QWidget *vp = view->viewport();
    const quint64 serial = win.w.document()->nextStepSerial();
    drag(vp, QPoint(x, first.top() - 1), QPoint(x, first.bottom() + 1));
    QVERIFY2(win.w.document()->nextStepSerial() != serial, "nothing was painted");
    const QByteArray xml = win.xml();
    QVERIFY2(bordersOf(xml, "n1").contains("<w:right w:val=\"single\""), qPrintable(bordersOf(xml, "n1")));
    QVERIFY2(bordersOf(xml, "n2").contains("<w:left w:val=\"single\""), qPrintable(bordersOf(xml, "n2")));
    QVERIFY(!bordersOf(xml, "n1").contains("<w:left") && !bordersOf(xml, "n2").contains("<w:right"));
    QCOMPARE(int(xml.count("<w:tcBorders>")), 2);   // (no outer cell has any)
    // A drag along the outer table's line between its cells (right of the nested table's cells) goes to the outer table.
    win.w.document()->story()->undo();
    QCOMPARE(int(win.xml().count("<w:tcBorders>")), 0);
    QRect tail, outerRight;
    QVERIFY(view->positionRect(positionOf(*win.w.document(), QStringLiteral("tail")), &tail));
    QVERIFY(view->positionRect(positionOf(*win.w.document(), QStringLiteral("o2")), &outerRight));
    const int between = outerRight.left() - 7;   // (the outer line: before the outer second cell's text, the same margin)
    drag(vp, QPoint(between, first.top()), QPoint(between, tail.bottom()));
    const QByteArray outer = win.xml();
    QVERIFY2(outer.count("<w:tcBorders>") >= 1, "nothing was painted on the outer table");
    QVERIFY2(bordersOf(outer, "o2").contains("<w:left w:val=\"single\""), qPrintable(bordersOf(outer, "o2")));
    QVERIFY(bordersOf(outer, "n1").isEmpty() && bordersOf(outer, "n2").isEmpty());
}

namespace {

// A column of one cell joined down over three rows ("M") beside three cells ("x1", "x2", "x3"), each row 30 points tall.
QByteArray mergedTableBody()
{
    auto row = [](const char *joined, const char *text) {
        return QByteArray("<w:tr><w:trPr><w:trHeight w:val=\"600\"/></w:trPr><w:tc><w:tcPr>") + joined + "</w:tcPr><w:p/></w:tc>" + cellXml(text) + "</w:tr>";
    };
    return "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid>" +
           QByteArray("<w:tr><w:trPr><w:trHeight w:val=\"600\"/></w:trPr><w:tc><w:tcPr><w:vMerge w:val=\"restart\"/></w:tcPr><w:p><w:r><w:t>M</w:t></w:r></w:p></w:tc>") + cellXml("x1") + "</w:tr>" +
           row("<w:vMerge/>", "x2") + row("<w:vMerge/>", "x3") + "</w:tbl><w:p><w:r><w:t>End</w:t></w:r></w:p>";
}

} // namespace

// What a drag along a joined cell's side does today (pinned, not designed): the joined cell's side is one side, so a drag that runs along at least half of its height puts the line on all of
// it, and one that runs along less puts it on none of it, while each unjoined cell beside it is painted by what the drag covers of its own side. Erasing along part of it therefore
// takes the line off the cells beside the part, and leaves the joined cell's own line, which is drawn there still.
void WriteTests::paintingAlongAPartOfAMergedCellsSideIsAllOrNothingByHalfAndErasingPartLeavesTheLine()
{
    jp::initCore();
    auto setup = [](TailWin &win, QHash<int, QRect> *cells, int *m, int *x1, int *x2, int *x3) {
        win.w.view()->paginateAll();
        *cells = win.cells();
        *m = positionOf(*win.w.document(), QStringLiteral("M"));
        *x1 = positionOf(*win.w.document(), QStringLiteral("x1"));
        *x2 = positionOf(*win.w.document(), QStringLiteral("x2"));
        *x3 = positionOf(*win.w.document(), QStringLiteral("x3"));
    };
    QHash<int, QRect> cells;
    int m = 0, p1 = 0, p2 = 0, p3 = 0;
    {
        // Two rows of three (more than half): the joined cell has its whole right side painted, the third cell beside it has none.
        TailWin win(mergedTableBody());
        setup(win, &cells, &m, &p1, &p2, &p3);
        QCOMPARE(cells.size(), 4);
        const QRect rm = cells.value(m), r1 = cells.value(p1), r2 = cells.value(p2);
        QVERIFY(rm.height() >= 2 * r1.height());
        win.w.act(QStringLiteral("table.paintBorder"))->trigger();
        drag(win.w.view()->viewport(), QPoint(rm.right() + 1, r1.top() + 2), QPoint(rm.right() + 1, r2.bottom() - 2));
        const QByteArray xml = win.xml();
        QVERIFY2(bordersOf(xml, "M").contains("<w:right w:val=\"single\""), qPrintable(bordersOf(xml, "M")));
        QVERIFY2(bordersOf(xml, "x1").contains("<w:left w:val=\"single\""), qPrintable(bordersOf(xml, "x1")));
        QVERIFY(bordersOf(xml, "x2").contains("<w:left w:val=\"single\""));
        QVERIFY(bordersOf(xml, "x3").isEmpty());
        QCOMPARE(int(xml.count("<w:tcBorders>")), 3);
    }
    {
        // One row of three (less than half): the joined cell has nothing, the cell beside the row has its left.
        TailWin win(mergedTableBody());
        setup(win, &cells, &m, &p1, &p2, &p3);
        const QRect rm = cells.value(m), r1 = cells.value(p1);
        win.w.act(QStringLiteral("table.paintBorder"))->trigger();
        drag(win.w.view()->viewport(), QPoint(rm.right() + 1, r1.top() + 2), QPoint(rm.right() + 1, r1.bottom() - 2));
        const QByteArray xml = win.xml();
        QVERIFY2(bordersOf(xml, "M").isEmpty(), qPrintable(bordersOf(xml, "M")));
        QVERIFY2(bordersOf(xml, "x1").contains("<w:left w:val=\"single\""), qPrintable(bordersOf(xml, "x1")));
        QCOMPARE(int(xml.count("<w:tcBorders>")), 1);
    }
    {
        // Every side is red, then the first row's part of the line between the columns is erased: the line comes off the cell beside it and stays on the joined cell, and is still drawn there.
        TailWin win(mergedTableBody());
        QTextCursor all = win.w.view()->cursor();
        selectInTable(*win.w.document(), all, TableUnit::Table);
        setBorders(*win.w.document(), all, BorderSide::All, redPen());
        win.w.view()->refresh();
        setup(win, &cells, &m, &p1, &p2, &p3);
        const QRect rm = cells.value(m), r1 = cells.value(p1), r3 = cells.value(p3);
        const QPoint corner = win.w.view()->pageRect(0).topLeft();
        const int x = rm.right() + 1;
        // Whether red is drawn at the line between the columns, at the height of the row.
        auto lineAt = [&](const QRect &row) {
            win.w.view()->refresh();
            const int y = row.center().y() - corner.y();
            return redColumns(pageAsInView(win.w.view()), y - 2, y + 2, x - corner.x() - 5, x - corner.x() + 6).first >= 0;
        };
        QVERIFY(lineAt(r1) && lineAt(r3));
        win.w.act(QStringLiteral("table.paintBorder"))->trigger();
        win.w.view()->setBorderPen(flow::TableLine());
        drag(win.w.view()->viewport(), QPoint(x, r1.top() + 2), QPoint(x, r1.bottom() - 2));
        const QByteArray xml = win.xml();
        QVERIFY2(bordersOf(xml, "x1").contains("<w:left w:val=\"nil\"/>"), qPrintable(bordersOf(xml, "x1")));
        QVERIFY2(bordersOf(xml, "M").contains("<w:right w:val=\"single\""), qPrintable(bordersOf(xml, "M")));   // (the joined cell keeps its right side)
        QVERIFY2(bordersOf(xml, "x2").contains("<w:left w:val=\"single\""), qPrintable(bordersOf(xml, "x2")));
        QVERIFY2(lineAt(r1), "the line the joined cell keeps is drawn in the first row still");
        // Erased along all of it, every one of them comes off.
        drag(win.w.view()->viewport(), QPoint(x, rm.top() + 2), QPoint(x, rm.bottom() - 2));
        const QByteArray gone = win.xml();
        QVERIFY2(bordersOf(gone, "M").contains("<w:right w:val=\"nil\"/>") && bordersOf(gone, "x2").contains("<w:left w:val=\"nil\"/>") && bordersOf(gone, "x3").contains("<w:left w:val=\"nil\"/>"), qPrintable(bordersOf(gone, "M")));
        QVERIFY(!lineAt(r1) && !lineAt(r3));
    }
}

// The cell that is split across pages: its end on a page that it goes on from is where the page ends, not a side of the cell; the top of a part that goes on from the page before is not its top.
void WriteTests::aCellSplitAcrossAPageGetsNoSideAtTheFootAndNoneAtTheTopOfTheNextPart()
{
    QByteArray lines;
    for (int i = 0; i < 130; ++i) lines += "<w:p><w:r><w:t>line</w:t></w:r></w:p>";
    TailWin tall("<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"4000\"/></w:tblGrid><w:tr><w:tc>" + lines + "</w:tc></w:tr></w:tbl><w:p><w:r><w:t>End</w:t></w:r></w:p>");
    tall.w.view()->paginateAll();
    PageView *view = tall.w.view();
    QWidget *vp = view->viewport();
    const QString story = tall.w.document()->story()->toPlainText();
    // The cell's box on the page that has the paragraph `nth` (0 based) of the lines.
    auto boxAt = [&](int nth) {
        int at = -1;
        for (int i = 0; i <= nth; ++i) at = story.indexOf(QStringLiteral("line"), at + 1);
        QTextCursor c(tall.w.document()->story());
        c.setPosition(at);
        view->setCursor(c);
        tall.w.refreshForTest();
        const QHash<int, QRect> cells = tall.cells();
        return cells.size() == 1 ? cells.constBegin().value() : QRect();
    };
    tall.w.act(QStringLiteral("table.paintBorder"))->trigger();
    QSignalSpy said(view, &PageView::notice);
    // `side` of the box (0 top, 1 bottom) dragged along; what it painted ("top", "bottom", or "" for nothing), then taken back.
    auto along = [&](const QRect &box, int side) {
        const quint64 serial = tall.w.document()->nextStepSerial();
        const int y = side == 0 ? box.top() : box.bottom();
        drag(vp, QPoint(box.left() + 10, y), QPoint(box.right() - 10, y));
        const bool painted = tall.w.document()->nextStepSerial() != serial;
        if (painted) tall.w.document()->story()->undo();
        return painted ? (side == 0 ? QByteArray("top") : QByteArray("bottom")) : QByteArray();
    };
    // The first part: its top is the cell's, its bottom is the page's foot.
    const QRect first = boxAt(2);
    QVERIFY(!first.isNull());
    QCOMPARE(along(first, 0), QByteArray("top"));
    said.clear();
    QCOMPARE(along(first, 1), QByteArray());
    QCOMPARE(said.size(), 1);   // (it is a drag along no line)
    // A part in the middle has neither.
    const QRect middle = boxAt(60);
    QVERIFY(!middle.isNull());
    QCOMPARE(along(middle, 0), QByteArray());
    QCOMPARE(along(middle, 1), QByteArray());
    // The last part: not its top, but its bottom is the cell's own.
    const QRect last = boxAt(125);
    QVERIFY(!last.isNull());
    QCOMPARE(along(last, 0), QByteArray());
    QCOMPARE(along(last, 1), QByteArray("bottom"));
    QVERIFY(!tall.xml().contains("<w:tcBorders>"));
}

// The geometry alone: a cell that goes on below the page's foot has no bottom, one that goes on from the page above has no top; the other sides are found.
void WriteTests::theGeometryGivesNoSideToTheEndOfACellThatContinues()
{
    using namespace jp::flow;
    auto sides = [](bool continued, bool continues, const std::vector<QPointF> &path) {
        PaintCell cell{QRectF(0, 0, 100, 50), 7, continued, continues};
        return sidesUnderPath({cell}, path, 3);
    };
    const std::vector<QPointF> bottom = {{2, 50}, {98, 50}}, top = {{2, 0}, {98, 0}};
    QCOMPARE(int(sides(false, false, bottom).size()), 1);
    QCOMPARE(int(sides(false, true, bottom).size()), 0);
    QCOMPARE(int(sides(true, false, bottom).size()), 1);
    QCOMPARE(int(sides(false, false, top).size()), 1);
    QCOMPARE(int(sides(true, false, top).size()), 0);
    QCOMPARE(int(sides(false, true, top).size()), 1);
    // A part that has both (a middle part) has neither, and still has its left.
    QCOMPARE(int(sides(true, true, top).size() + sides(true, true, bottom).size()), 0);
    QCOMPARE(int(sides(true, true, {{0, 2}, {0, 48}}).size()), 1);
}

void WriteTests::picturesOfTheBorderPainterTheMoveHandleAndShowNotes()
{
    const QString dir = qEnvironmentVariable("JW_TAIL_SHOTS");
    if (dir.isEmpty()) QSKIP("JW_TAIL_SHOTS is not set");
    QDir().mkpath(dir);
    jp::applyUiTheme(1);
    // (a table of three rows by three columns, each row 45 points tall, so that a drag along a line has some length to be seen)
    QByteArray rows;
    for (const char *row : {"abc", "def", "ghi"}) {
        rows += "<w:tr><w:trPr><w:trHeight w:val=\"900\"/></w:trPr>";
        for (const char *ch = row; *ch; ++ch) rows += cellXml(QByteArray(1, *ch).constData());
        rows += "</w:tr>";
    }
    TailWin win("<w:p><w:r><w:t>Before</w:t></w:r></w:p><w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2400\"/><w:gridCol w:w=\"2400\"/><w:gridCol w:w=\"2400\"/></w:tblGrid>" + rows +
                "</w:tbl><w:p><w:r><w:t>After one</w:t></w:r></w:p><w:p><w:r><w:t>After two</w:t></w:r></w:p>");
    win.w.resize(1200, 820);
    {
        // (the table has visible borders, so that the painting and the move can be seen against them)
        QTextCursor all = win.w.view()->cursor();
        selectInTable(*win.w.document(), all, TableUnit::Table);
        setBorders(*win.w.document(), all, BorderSide::All, flow::TableLine{flow::TableLine::Style::Single, 0.75, QColor(0x55, 0x55, 0x55)});
        win.w.view()->refresh();
    }
    win.w.view()->paginateAll();
    win.w.view()->setCaretWithoutFocus(true);
    win.w.ribbon()->showTab(win.w.ribbon()->tab(QStringLiteral("Table Design")));
    const QHash<int, QRect> cells = win.cells();
    const QRect ra = cells.value(positionOf(*win.w.document(), QStringLiteral("a")));
    win.w.act(QStringLiteral("table.paintBorder"))->trigger();
    win.w.view()->setBorderPen(flow::TableLine{flow::TableLine::Style::Double, 2.25, QColor(0xC0, 0x39, 0x2B)});
    QWidget *vp = win.w.view()->viewport();
    const int x = ra.right() + 1;
    const QRect rg = cells.value(positionOf(*win.w.document(), QStringLiteral("g")));
    const int top = ra.top() + 4, bottom = rg.bottom() - 4;   // (the line between the first and the second column, down the table's three rows)
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, QPoint(x, top));
    for (int i = 1; i <= 6; ++i) QTest::mouseMove(vp, QPoint(x, top + (bottom - top) * i / 10));
    win.w.grab().save(QDir(dir).filePath(QStringLiteral("border-painter-dragging.png")));
    for (int i = 7; i <= 10; ++i) QTest::mouseMove(vp, QPoint(x, top + (bottom - top) * i / 10));
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, QPoint(x, bottom));
    QTest::keyClick(vp, Qt::Key_Escape);
    win.w.view()->refresh();
    win.w.grab().save(QDir(dir).filePath(QStringLiteral("border-painter-done.png")));
    // The table pulled by its handle, with the line where it would go.
    QRect handle;
    QVERIFY(win.w.view()->moveHandleInView(&handle));
    QRect where;
    QVERIFY(win.w.view()->positionRect(positionOf(*win.w.document(), QStringLiteral("After two")), &where));
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, handle.center());
    for (int i = 1; i <= 6; ++i) QTest::mouseMove(vp, handle.center() + (where.center() - handle.center()) * i / 6);
    win.w.grab().save(QDir(dir).filePath(QStringLiteral("move-handle-pulling.png")));
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, where.center());
    win.w.grab().save(QDir(dir).filePath(QStringLiteral("move-handle-done.png")));
    // Show Notes: from a mark into its note.
    WriteWindow notes;
    notes.resize(1200, 820);
    notes.show();
    notes.setDocument(open(threeNotesDocx()), QString());
    notes.view()->paginateAll();
    notes.view()->setCaretWithoutFocus(true);
    notes.ribbon()->showTab(notes.ribbon()->tab(QStringLiteral("References")));
    QTextCursor c(notes.document()->story());
    c.setPosition(notes.document()->footnoteReferences(3).first() + 1);
    notes.view()->setCursor(c);
    notes.refreshForTest();
    notes.act(QStringLiteral("refs.showNotes"))->trigger();
    notes.grab().save(QDir(dir).filePath(QStringLiteral("show-notes.png")));
}

// ---------------------------------------------------------------- Pulling a table that has text around it by its move handle
namespace {

// "Before", a table set at a place from the margin (36 points across, 72 down, 100 points wide, with text going round it), and two paragraphs after it.
QByteArray floatingTableBody(const char *placeXml = "w:horzAnchor=\"margin\" w:vertAnchor=\"margin\" w:tblpX=\"720\" w:tblpY=\"1440\"")
{
    return "<w:p><w:r><w:t>Before</w:t></w:r></w:p><w:tbl><w:tblPr><w:tblpPr w:leftFromText=\"180\" w:rightFromText=\"180\" " + QByteArray(placeXml) +
           "/><w:tblW w:w=\"2000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr>" + cellXml("a") + "</w:tr></w:tbl>"
           "<w:p><w:r><w:t>After one</w:t></w:r></w:p><w:p><w:r><w:t>After two</w:t></w:r></w:p>";
}

// A page 612 by 792 points with margins of 72 points (36 at the top), that has the header given (a header of many lines pushes the text area down past the top margin), and the columns.
constexpr double kMarginLeft = 72, kMarginTop = 36;
QByteArray floatingDocx(const QByteArray &body, int headerLines = 0, const QByteArray &cols = QByteArray())
{
    QMap<QString, QByteArray> parts;
    QByteArray refs;
    if (headerLines > 0) {
        QList<QByteArray> lines;
        for (int i = 0; i < headerLines; ++i) lines << "<w:r><w:t>Header line</w:t></w:r>";
        parts.insert(QStringLiteral("/word/header1.xml"), headerPart("hdr", lines));
        refs = "<w:headerReference w:type=\"default\" r:id=\"rIdheader1\"/>";
    }
    const QByteArray sect = "<w:sectPr>" + refs + "<w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"720\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"360\" w:footer=\"360\" w:gutter=\"0\"/>" + cols + "</w:sectPr>";
    return makeDocxWithParts(body, sect, parts);
}

flow::TableData::Place placeOf(WriteDoc &doc)
{
    QTextCursor c(doc.story());
    c.setPosition(positionOf(doc, QStringLiteral("a")));
    return tablePropsAt(doc, c).place;
}

// Where the layout draws the table that has text around it on the first page (the rectangle, or an invalid one when none is there).
QRectF drawnTable(WriteDoc &doc)
{
    const auto page = doc.pager().materialize(0);
    if (page)
        for (const auto &t : page->tables)
            if (t->floating) return t->rect();
    return QRectF();
}

// The value of an attribute of the table's place in the file, for instance "tblpX" ("" when the file has none).
QByteArray placeAttribute(const QByteArray &docxXml, const char *name)
{
    const QByteArray key = QByteArray("w:") + name + "=\"";
    const int at = docxXml.indexOf(key);
    return at < 0 ? QByteArray() : docxXml.mid(at + key.size(), docxXml.indexOf('"', at + key.size()) - at - key.size());
}

// The handle of the table in the view, waiting for the page to be laid out.
bool handleOf(TailWin &win, QRect *handle)
{
    for (int i = 0; i < 200 && !win.w.view()->moveHandleInView(handle); ++i) QCoreApplication::processEvents();
    return win.w.view()->moveHandleInView(handle);
}

// What a pull by `by` (view pixels) of the table leaves: where it was drawn, where it is drawn once let go, and where it is drawn in the file saved and opened again.
struct Pulled {
    bool ok = false;
    QRectF before, live, reopened, expected;
    QByteArray xml;
};

Pulled pullByHandle(TailWin &win, const QPoint &by)
{
    Pulled r;
    WriteDoc *doc = win.w.document();
    win.w.view()->paginateAll();
    QRect handle;
    if (!handleOf(win, &handle)) return r;
    r.before = drawnTable(*doc);
    const double s = win.w.view()->pixelsPerPoint();
    r.expected = r.before.translated(QPointF(by) / s);
    drag(win.w.view()->viewport(), handle.center(), handle.center() + by);
    r.live = drawnTable(*doc);
    r.xml = win.xml();
    const auto back = open(doc->toDocx());
    r.reopened = back ? drawnTable(*back) : QRectF();
    r.ok = r.before.isValid() && r.live.isValid() && r.reopened.isValid();
    return r;
}

bool near(const QRectF &a, const QRectF &b, double within = 0.08)
{
    return a.isValid() && b.isValid() && std::abs(a.left() - b.left()) <= within && std::abs(a.top() - b.top()) <= within && std::abs(a.width() - b.width()) <= within && std::abs(a.height() - b.height()) <= within;
}

QString shown(const QRectF &r)
{
    return QStringLiteral("(%1, %2, %3 x %4)").arg(r.left()).arg(r.top()).arg(r.width()).arg(r.height());
}

}   // namespace

// Pulled by its handle, a table that has text around it keeps its paragraph and changes its offsets from the margin by what the pointer moved, as one step that Undo takes back.
void WriteTests::aTableWithTextAroundItPulledByItsHandleChangesItsOffsetsAsOneStep()
{
    TailWin win(floatingTableBody());
    win.w.view()->paginateAll();
    WriteDoc *doc = win.w.document();
    using Place = flow::TableData::Place;
    const Place was = placeOf(*doc);
    QVERIFY(was.down == Place::From::Margin && was.x == 36 && was.y == 72);
    QRect handle;
    QVERIFY(handleOf(win, &handle));
    const QStringList words = wordsInOrder(win.xml());
    const double s = win.w.view()->pixelsPerPoint();   // (pixels to a point)
    const QPoint by(80, 48);
    const quint64 serial = doc->nextStepSerial();
    drag(win.w.view()->viewport(), handle.center(), handle.center() + by);
    const Place now = placeOf(*doc);
    QVERIFY2(std::abs(now.x - (was.x + by.x() / s)) < 0.1 && std::abs(now.y - (was.y + by.y() / s)) < 0.1, qPrintable(QStringLiteral("%1, %2 (was %3, %4; scale %5)").arg(now.x).arg(now.y).arg(was.x).arg(was.y).arg(s)));
    QVERIFY(now.across == Place::From::Margin && now.down == Place::From::Margin && now.acrossSpec == Place::Spec::None && now.downSpec == Place::Spec::None);
    QCOMPARE(wordsInOrder(win.xml()), words);   // (it did not jump between paragraphs)
    QVERIFY(doc->nextStepSerial() > serial);
    // The table is drawn there: its handle has moved with it.
    QRect moved;
    for (int i = 0; i < 200; ++i) {
        QVERIFY(handleOf(win, &moved));
        if (std::abs(moved.center().x() - (handle.center().x() + by.x())) <= 2 && std::abs(moved.center().y() - (handle.center().y() + by.y())) <= 2) break;
        QCoreApplication::processEvents();
    }
    QVERIFY2(std::abs(moved.center().x() - (handle.center().x() + by.x())) <= 2 && std::abs(moved.center().y() - (handle.center().y() + by.y())) <= 2, "drawn where it was put");
    // One Undo step takes it all back.
    QVERIFY(doc->undo());
    QVERIFY(sameTablePlace(placeOf(*doc), was));
    QVERIFY(!doc->canUndo());
    QVERIFY(doc->redo());
    QVERIFY(sameTablePlace(placeOf(*doc), now));
}

// A table set at an alignment is a distance from its anchors once pulled: it is where the pointer left it, drawn so at rest, and the file says the anchors and the distances (from a
// column, the page, and a paragraph).
void WriteTests::aTableSetAtAnAlignmentPulledByItsHandleIsWhereItWasLetGo()
{
    struct Case {
        const char *place, *horzAnchor, *vertAnchor;
        double originX, originY;   // (where the anchors are measured from; the paragraph's is not known here)
        QPoint by;
    };
    const Case cases[] = {
        {"w:horzAnchor=\"text\" w:vertAnchor=\"margin\" w:tblpXSpec=\"center\" w:tblpYSpec=\"center\"", "text", "margin", kMarginLeft, kMarginTop, QPoint(-30, 20)},
        {"w:horzAnchor=\"page\" w:vertAnchor=\"page\" w:tblpXSpec=\"right\" w:tblpYSpec=\"bottom\"", "page", "page", 0, 0, QPoint(-30, -20)},
        {"w:horzAnchor=\"margin\" w:vertAnchor=\"text\" w:tblpXSpec=\"center\" w:tblpYSpec=\"bottom\"", "margin", "text", kMarginLeft, -1, QPoint(-30, 20)},
    };
    for (const Case &k : cases) {
        TailWin win(floatingDocx(floatingTableBody(k.place)), TailWin::FromDocx());
        const Pulled r = pullByHandle(win, k.by);
        const QString what = QString::fromLatin1(k.place);
        QVERIFY2(r.ok, qPrintable(what));
        QVERIFY2(near(r.live, r.expected), qPrintable(what + QStringLiteral(": drawn %1, expected %2").arg(shown(r.live), shown(r.expected))));
        QVERIFY2(near(r.reopened, r.expected), qPrintable(what + QStringLiteral(": reopened %1, expected %2").arg(shown(r.reopened), shown(r.expected))));
        QCOMPARE(placeAttribute(r.xml, "horzAnchor"), QByteArray(k.horzAnchor));
        QCOMPARE(placeAttribute(r.xml, "vertAnchor"), QByteArray(k.vertAnchor));
        QVERIFY2(placeAttribute(r.xml, "tblpXSpec").isEmpty() && placeAttribute(r.xml, "tblpYSpec").isEmpty(), qPrintable(what));
        QVERIFY2(std::abs(placeAttribute(r.xml, "tblpX").toDouble() / 20 + k.originX - r.expected.left()) <= 0.08, qPrintable(what + QStringLiteral(": tblpX ") + placeAttribute(r.xml, "tblpX")));
        if (k.originY >= 0) QVERIFY2(std::abs(placeAttribute(r.xml, "tblpY").toDouble() / 20 + k.originY - r.expected.top()) <= 0.08, qPrintable(what + QStringLiteral(": tblpY ") + placeAttribute(r.xml, "tblpY")));
        else QVERIFY2(!placeAttribute(r.xml, "tblpY").isEmpty(), qPrintable(what));
    }
}

// The margin is where the page's top margin is, not where the text area begins: with a header taller than the margin, a table set by an alignment from the margin and pulled is where it was
// let go, and the same once the file is saved and opened again.
void WriteTests::aTableSetFromTheMarginOnAPageWithATallHeaderIsWhereItWasLetGo()
{
    TailWin win(floatingDocx(floatingTableBody("w:horzAnchor=\"margin\" w:vertAnchor=\"margin\" w:tblpX=\"720\" w:tblpYSpec=\"center\""), 12), TailWin::FromDocx());
    QVERIFY2(win.w.document()->pager().page(0).content.top() > kMarginTop + 40, "the header pushes the text area down past the margin");
    const Pulled r = pullByHandle(win, QPoint(40, 30));
    QVERIFY(r.ok);
    QVERIFY2(near(r.live, r.expected), qPrintable(QStringLiteral("drawn %1, expected %2").arg(shown(r.live), shown(r.expected))));
    QVERIFY2(near(r.reopened, r.expected), qPrintable(QStringLiteral("reopened %1, expected %2").arg(shown(r.reopened), shown(r.expected))));
    QVERIFY2(std::abs(placeAttribute(r.xml, "tblpY").toDouble() / 20 + kMarginTop - r.expected.top()) <= 0.08, qPrintable(placeAttribute(r.xml, "tblpY")));
}

// Set from the column, in the second of two columns, a pulled table is where it was let go: the distance is from that column's left edge.
void WriteTests::aTableSetFromTheColumnInTheSecondColumnIsWhereItWasLetGo()
{
    const QByteArray body = "<w:p><w:r><w:t>One</w:t></w:r></w:p><w:p><w:r><w:br w:type=\"column\"/></w:r><w:r><w:t>Before</w:t></w:r></w:p><w:tbl><w:tblPr><w:tblpPr w:leftFromText=\"180\" w:rightFromText=\"180\" "
                            "w:horzAnchor=\"text\" w:vertAnchor=\"margin\" w:tblpXSpec=\"center\" w:tblpY=\"1440\"/><w:tblW w:w=\"2000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr>" +
                            cellXml("a") + "</w:tr></w:tbl><w:p><w:r><w:t>After one</w:t></w:r></w:p>";
    TailWin win(floatingDocx(body, 0, "<w:cols w:num=\"2\" w:space=\"720\"/>"), TailWin::FromDocx());
    win.w.view()->paginateAll();
    QVERIFY2(drawnTable(*win.w.document()).left() > 306, "the table is in the second column");
    const Pulled r = pullByHandle(win, QPoint(-20, 25));
    QVERIFY(r.ok);
    QVERIFY2(near(r.live, r.expected), qPrintable(QStringLiteral("drawn %1, expected %2").arg(shown(r.live), shown(r.expected))));
    QVERIFY2(near(r.reopened, r.expected), qPrintable(QStringLiteral("reopened %1, expected %2").arg(shown(r.reopened), shown(r.expected))));
}

// A table set from its paragraph that the layout has moved up off the foot of the page is pulled from where it is drawn, not from where its offset would put it.
void WriteTests::aTableThatTheLayoutMovedUpOffTheFootIsPulledFromWhereItIsDrawn()
{
    TailWin win(floatingDocx(floatingTableBody("w:horzAnchor=\"margin\" w:vertAnchor=\"text\" w:tblpX=\"720\" w:tblpY=\"14500\"")), TailWin::FromDocx());
    win.w.view()->paginateAll();
    WriteDoc *doc = win.w.document();
    const QRectF drawn = drawnTable(*doc);
    QVERIFY2(drawn.isValid() && drawn.bottom() <= doc->pager().page(0).content.bottom() + 0.5 && drawn.top() < kMarginTop + 725 - 1, "the layout put it up off its offset");
    const Pulled r = pullByHandle(win, QPoint(10, -50));
    QVERIFY(r.ok);
    QVERIFY2(near(r.live, r.expected), qPrintable(QStringLiteral("drawn %1, expected %2").arg(shown(r.live), shown(r.expected))));
    QVERIFY2(near(r.reopened, r.expected), qPrintable(QStringLiteral("reopened %1, expected %2").arg(shown(r.reopened), shown(r.expected))));
}

// A table set from its paragraph is kept above the foot of the text area while it is pulled: let go below it, it is where the outline stopped (the layout would take it, with its
// paragraph, to the next page).
void WriteTests::aTableSetFromItsParagraphPulledBelowTheTextAreaStopsAtItsFoot()
{
    // (A tall table, set above a paragraph that is low on the page: a table that reached the page's foot would have no room above the paragraph.)
    QByteArray cell = "<w:tc>";
    for (int i = 0; i < 6; ++i) cell += "<w:p><w:r><w:t>" + QByteArray(i == 0 ? "a" : "x") + "</w:t></w:r></w:p>";
    cell += "</w:tc>";
    const QByteArray body = "<w:p><w:pPr><w:spacing w:after=\"12400\"/></w:pPr><w:r><w:t>Before</w:t></w:r></w:p><w:tbl><w:tblPr><w:tblpPr w:leftFromText=\"180\" w:rightFromText=\"180\" w:horzAnchor=\"margin\" w:vertAnchor=\"text\" w:tblpX=\"720\" w:tblpY=\"-1900\"/>"
                            "<w:tblW w:w=\"2000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr>" + cell + "</w:tr></w:tbl>"
                            "<w:p><w:r><w:t>After one</w:t></w:r></w:p>";
    TailWin win(floatingDocx(body), TailWin::FromDocx());
    win.w.view()->paginateAll();
    WriteDoc *doc = win.w.document();
    const double foot = doc->pager().page(0).content.bottom();
    QVERIFY2(drawnTable(*doc).isValid() && doc->pager().pageCount() == 1 && drawnTable(*doc).bottom() < foot - 5, "the table is on the first page, above the foot");
    QRect handle;
    QVERIFY(handleOf(win, &handle));
    drag(win.w.view()->viewport(), handle.center(), handle.center() + QPoint(0, 3000));
    const QRectF live = drawnTable(*doc);
    QVERIFY2(live.isValid(), "still on the first page");
    QVERIFY2(live.bottom() <= foot + 0.5 && live.bottom() > foot - 3, qPrintable(QStringLiteral("bottom %1, foot %2").arg(live.bottom()).arg(foot)));
    QCOMPARE(doc->pager().pageCount(), 1);
}

// Pulled past the page's edges, the whole table stops at them.
void WriteTests::aTableWithTextAroundItPulledOffThePageStopsAtThePageEdges()
{
    TailWin win(floatingDocx(floatingTableBody()), TailWin::FromDocx());
    win.w.view()->paginateAll();
    WriteDoc *doc = win.w.document();
    QRect handle;
    QVERIFY(handleOf(win, &handle));
    const QSizeF page = doc->pager().page(0).size;
    const int far = 3000;
    QWidget *vp = win.w.view()->viewport();
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, handle.center());
    for (int i = 1; i <= 4; ++i) QTest::mouseMove(vp, handle.center() + QPoint(far, far) * i / 4);
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, handle.center() + QPoint(far, far));
    QRectF t = drawnTable(*doc);
    QVERIFY2(t.isValid() && std::abs(t.right() - page.width()) < 0.5 && t.left() > 0 && t.top() > 0 && t.bottom() <= page.height() + 0.5, qPrintable(shown(t)));
    QVERIFY(handleOf(win, &handle));
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, handle.center());
    for (int i = 1; i <= 4; ++i) QTest::mouseMove(vp, handle.center() - QPoint(far, far) * i / 4);
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, handle.center() - QPoint(far, far));
    t = drawnTable(*doc);
    QVERIFY2(t.isValid() && std::abs(t.left()) < 0.5 && std::abs(t.top()) < 0.5 && t.right() <= page.width() && t.bottom() <= page.height(), qPrintable(shown(t)));
}

// Esc during the pull lets it go; a document held for reading has no handle; and a change made to the table by another window of the document during the pull ends the pull, and keeps
// that change.
void WriteTests::aPullOfATableWithTextAroundItIsLetGoByEscAndByAChangeFromAnotherWindow()
{
    TailWin win(floatingTableBody());
    win.w.view()->paginateAll();
    WriteDoc *doc = win.w.document();
    using Place = flow::TableData::Place;
    const Place was = placeOf(*doc);
    QRect handle;
    QVERIFY(handleOf(win, &handle));
    QWidget *vp = win.w.view()->viewport();
    const quint64 serial = doc->nextStepSerial();
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, handle.center());
    QTest::mouseMove(vp, handle.center() + QPoint(30, 30));
    QTest::mouseMove(vp, handle.center() + QPoint(60, 60));
    QTest::keyClick(vp, Qt::Key_Escape);
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, handle.center() + QPoint(60, 60));
    QVERIFY(sameTablePlace(placeOf(*doc), was));
    QCOMPARE(doc->nextStepSerial(), serial);
    // Another window changes the table during the pull.
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, handle.center());
    QTest::mouseMove(vp, handle.center() + QPoint(30, 30));
    QTest::mouseMove(vp, handle.center() + QPoint(60, 60));
    QTextCursor c(doc->story());
    c.setPosition(positionOf(*doc, QStringLiteral("a")));
    TableProps before = tablePropsAt(*doc, c), other = before;
    other.place.x = 200;
    setTableProps(*doc, c, before, other);
    QTest::mouseMove(vp, handle.center() + QPoint(90, 90));
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, handle.center() + QPoint(90, 90));
    QCOMPARE(placeOf(*doc).x, 200.0);
    QCOMPARE(placeOf(*doc).y, was.y);
    // Held for reading: no handle.
    win.w.setReadOnly(true);
    QRect none;
    QVERIFY(!win.w.view()->moveHandleInView(&none));
    win.w.setReadOnly(false);
}

// Setting a place is refused when the table's place is no longer the one the pull began with (another window changed it), whatever the pull knows.
void WriteTests::settingATablesPlaceFromAStalePlaceIsRefusedAndWritesNothing()
{
    TailWin win(floatingTableBody());
    WriteDoc *doc = win.w.document();
    const flow::TableData::Place was = placeOf(*doc);
    QTextCursor c(doc->story());
    c.setPosition(positionOf(*doc, QStringLiteral("a")));
    TableProps before = tablePropsAt(*doc, c), other = before;
    other.place.x = 200;
    setTableProps(*doc, c, before, other);
    flow::TableData::Place now = was;
    now.x += 10;
    const quint64 serial = doc->nextStepSerial();
    QTextCursor cursor(doc->story());
    QVERIFY(!setTablePlace(*doc, cursor, c.position(), was, now));
    QCOMPARE(placeOf(*doc).x, 200.0);
    QCOMPARE(doc->nextStepSerial(), serial);
    // (With the place it has, it is set.)
    now = placeOf(*doc);
    now.x += 10;
    QVERIFY(setTablePlace(*doc, cursor, c.position(), placeOf(*doc), now));
    QCOMPARE(placeOf(*doc).x, 210.0);
}

// A table wider than the page that begins left of it is kept where it is when it is pulled by nothing, and goes no farther out.
void WriteTests::aPullKeepsATableThatIsWiderThanThePageWhereItIs()
{
    const QRectF table(-10, 50, 700, 40);
    const QRectF bound(0, 0, 612, 792);
    QCOMPARE(keptTablePull(QPointF(0, 0), table, bound), QPointF(0, 0));
    QCOMPARE(keptTablePull(QPointF(50, 0), table, bound), QPointF(0, 0));
    QCOMPARE(keptTablePull(QPointF(-50, 0), table, bound), QPointF(0, 0));
    QCOMPARE(keptTablePull(QPointF(0, 30), table, bound), QPointF(0, 30));
    QCOMPARE(keptTablePull(QPointF(std::numeric_limits<double>::quiet_NaN(), 0), table, bound), QPointF(0, 0));
}

// Read Mode (or protection) turned on during the pull writes nothing when the table is let go.
void WriteTests::aTablePulledAndLetGoAfterEditsWereBlockedWritesNothing()
{
    TailWin win(floatingTableBody());
    win.w.view()->paginateAll();
    WriteDoc *doc = win.w.document();
    const flow::TableData::Place was = placeOf(*doc);
    QRect handle;
    QVERIFY(handleOf(win, &handle));
    QWidget *vp = win.w.view()->viewport();
    const quint64 serial = doc->nextStepSerial();
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, handle.center());
    QTest::mouseMove(vp, handle.center() + QPoint(30, 30));
    QTest::mouseMove(vp, handle.center() + QPoint(60, 60));
    win.w.setReadOnly(true);
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, handle.center() + QPoint(60, 60));
    QVERIFY(sameTablePlace(placeOf(*doc), was));
    QCOMPARE(doc->nextStepSerial(), serial);
    win.w.setReadOnly(false);
}

// A scroll during the pull does not spoil it: the table goes by what the pointer moved on the page, which includes the page having moved under it.
void WriteTests::aScrollDuringThePullOfATableWithTextAroundItIsKeptInThePull()
{
    TailWin win(floatingTableBody());
    win.w.view()->paginateAll();
    WriteDoc *doc = win.w.document();
    const flow::TableData::Place was = placeOf(*doc);
    QRect handle;
    QVERIFY(handleOf(win, &handle));
    QScrollBar *bar = win.w.view()->verticalScrollBar();
    QVERIFY2(bar->maximum() > 60, "the page can be scrolled");
    QWidget *vp = win.w.view()->viewport();
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, handle.center());
    QTest::mouseMove(vp, handle.center() + QPoint(0, 10));
    const int was0 = bar->value();
    bar->setValue(was0 + 40);
    const int scrolled = bar->value() - was0;
    QVERIFY(scrolled > 0);
    QTest::mouseMove(vp, handle.center() + QPoint(0, 12));
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, handle.center() + QPoint(0, 12));
    const double s = win.w.view()->pixelsPerPoint();
    QVERIFY2(std::abs(placeOf(*doc).y - (was.y + (12 + scrolled) / s)) < 0.1, qPrintable(QStringLiteral("%1 (was %2, scrolled %3, scale %4)").arg(placeOf(*doc).y).arg(was.y).arg(scrolled).arg(s)));
}

// A table that the layout sets at a place but that a pull cannot set (its paragraphs' frames place it, or the caret is in a table inside it) has no move handle, so pulling there never
// moves the table between paragraphs.
void WriteTests::aTableSetAtAPlaceByFramesOrWithTheCaretInATableInsideItHasNoMoveHandle()
{
    const QByteArray framed = "<w:p><w:r><w:t>Before</w:t></w:r></w:p><w:tbl><w:tblPr><w:tblW w:w=\"2000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr><w:tc><w:p><w:pPr>"
                              "<w:framePr w:w=\"2000\" w:hSpace=\"180\" w:wrap=\"notBeside\" w:vAnchor=\"margin\" w:hAnchor=\"margin\" w:x=\"720\" w:y=\"1440\"/></w:pPr><w:r><w:t>a</w:t></w:r></w:p></w:tc></w:tr></w:tbl>"
                              "<w:p><w:r><w:t>After one</w:t></w:r></w:p>";
    {
        TailWin win(floatingDocx(framed), TailWin::FromDocx());
        win.w.view()->paginateAll();
        WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(positionOf(*doc, QStringLiteral("a")));
        const TableProps props = tablePropsAt(*doc, c);
        QVERIFY2(props.placedByFrames && drawnTable(*doc).isValid(), "the table is one the layout sets at a place by its paragraphs' frames");
        for (int i = 0; i < 20; ++i) QCoreApplication::processEvents();
        QRect none;
        QVERIFY(!win.w.view()->moveHandleInView(&none));
    }
    const QByteArray nested = "<w:p><w:r><w:t>Before</w:t></w:r></w:p><w:tbl><w:tblPr><w:tblpPr w:leftFromText=\"180\" w:rightFromText=\"180\" w:horzAnchor=\"margin\" w:vertAnchor=\"margin\" w:tblpX=\"720\" w:tblpY=\"1440\"/>"
                              "<w:tblW w:w=\"4000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr>" + cellXml("a") +
                              "<w:tc><w:tbl><w:tblPr><w:tblW w:w=\"1500\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1500\"/></w:tblGrid><w:tr>" + cellXml("inner") + "</w:tr></w:tbl><w:p/></w:tc></w:tr></w:tbl>"
                              "<w:p><w:r><w:t>After one</w:t></w:r></w:p>";
    TailWin win(floatingDocx(nested), TailWin::FromDocx());
    win.w.view()->paginateAll();
    WriteDoc *doc = win.w.document();
    QRect handle;
    QVERIFY2(handleOf(win, &handle), "the table itself has the handle");
    QTextCursor c(doc->story());
    c.setPosition(positionOf(*doc, QStringLiteral("inner")));
    win.w.view()->setCursor(c);
    win.w.refreshForTest();
    for (int i = 0; i < 20; ++i) QCoreApplication::processEvents();
    QRect none;
    QVERIFY(!win.w.view()->moveHandleInView(&none));
}
