// JeffDeck's tests of tables and picture cropping.
#include <QRandomGenerator>
#include <QMessageBox>
#include <QBuffer>
#include <QSignalSpy>
#include "deckhelpers.h"
#include "../withdialog.h"
#include "app/theme.h"
#include <QClipboard>
#include <QMimeData>
#include "app/picturetools.h"
#include "app/formatpresets.h"
#include "core/picturestyles.h"
#include <QDomDocument>
#include <QLabel>
#include <QScopeGuard>
#include <functional>
#include "app/lossywarning.h"

class DeckTableTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }

    // Showing the Format pane is kept as a setting that every later window opens with, in this program too (the next test class opens its windows with a pane taking room from the slide
    // area): each test starts with the setting off, and puts it back off, however the test ends.
    void init()
    {
        QVERIFY2(!Settings::get().value(QStringLiteral("view/formatPane"), false).toBool(), "an earlier test left the Format pane to open with every new window");
    }
    void cleanup() { Settings::get().setValue(QStringLiteral("view/formatPane"), false); }

private:
    // The colors of the presentation's theme, as a table style takes them.
    static office::Theme tableThemeOf(const Document &d)
    {
        office::Theme theme;
        const deck::DeckTheme t = deck::themeOf(d);
        for (int i = 0; i < office::Theme::ColorCount; ++i) theme.colors[i] = t.colors[i];
        return theme;
    }

    // The whole document as an undo step keeps it: equal before and after an undo when the undo took everything back.
    // (a paragraph's list is numbered by the order the lists were made in, which a document read again has not kept: the same list, so the number is not told)
    static QByteArray documentJson(const Editor *ed)
    {
        QString json = QString::fromUtf8(QJsonDocument(ed->doc()->toJson()).toJson(QJsonDocument::Compact));
        json.replace(QRegularExpression(QStringLiteral(R"("f":\{"0":\["i",[0-9]+\])")), QStringLiteral(R"("f":{"0":["i",0])"));
        return json.toUtf8();
    }

    static PictureItem *thePicture(Editor *ed)
    {
        const auto &items = ed->doc()->pages[ed->currentPage()]->items;
        for (auto it = items.rbegin(); it != items.rend(); ++it)
            if ((*it)->type() == ItemType::Picture) return static_cast<PictureItem *>(it->get());
        return nullptr;
    }

    // A table on the window's slide, a letter and a number in each cell (A1, A2, ... B1), selected as an object.
    static void tableOnSlide(DeckWindow &w, int rows, int cols)
    {
        w.insertTable(rows, cols);
        TableItem *t = theTable(w.editor());
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c)
                QTextCursor(w.editor()->doc()->storyDoc(t->cell(r, c).storyId)).insertText(QStringLiteral("%1%2").arg(QChar('A' + r)).arg(c + 1));   // in the cell's own look
        w.editor()->endTextEdit();
        w.editor()->select(t->id);
    }

    static QString cellText(Editor *ed, int r, int c) { return ed->doc()->storyDoc(theTable(ed)->cell(r, c).storyId)->toPlainText(); }

    static bool cellIsBold(Editor *ed, int r, int c)
    {
        QTextCursor cur(ed->doc()->storyDoc(theTable(ed)->cell(r, c).storyId));
        cur.select(QTextCursor::Document);
        return cur.charFormat().fontWeight() >= QFont::DemiBold;
    }

    // The presentation as a saved .pptx (or .odp) gives it back; null when it isn't written.
    static std::unique_ptr<Document> savedAndRead(const Document &d, bool odp)
    {
        QString err;
        const QByteArray bytes = odp ? deck::exportOdp(d, false, &err) : deck::exportPresentation(d, &err);
        return bytes.isEmpty() ? nullptr : odp ? deck::importOdp(bytes, &err) : deck::importPresentation(bytes, &err);
    }

    static const TableItem *firstTable(const Document &d)
    {
        for (const auto &p : d.pages)
            for (const auto &it : p->items)
                if (it->type() == ItemType::Table) return static_cast<const TableItem *>(it.get());
        return nullptr;
    }

    static QString savedSlideXml(const Document &d)
    {
        QMap<QString, QByteArray> zip;
        QString err;
        if (!readZip(deck::exportPresentation(d, &err), zip, &err)) return QString();
        return QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/slide1.xml")));
    }

private Q_SLOTS:
    // Insert Above, Below, Left, and Right put a row or column beside the one the cursor is in; Delete takes the rows or columns of the
    // selected cells away, keeps one of each, and Delete Table removes the table. Each is one step that undoes.
    void tableToolsInsertAndDeleteRowsAndColumns()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 3, 4);
        const QString id = theTable(ed)->id;
        ed->selectCells(id, 1, 1, 1, 1);
        QVERIFY(command(w, "tbl.insAbove"));
        QCOMPARE(theTable(ed)->rows, 4);
        QCOMPARE(cellText(ed, 1, 0), QString());   // the new row is row 1; B moved down
        QCOMPARE(cellText(ed, 2, 0), QStringLiteral("B1"));
        ed->undo();
        QCOMPARE(theTable(ed)->rows, 3);
        ed->selectCells(id, 1, 1, 1, 1);
        QVERIFY(command(w, "tbl.insBelow"));
        QCOMPARE(theTable(ed)->rows, 4);
        QCOMPARE(cellText(ed, 1, 0), QStringLiteral("B1"));
        QCOMPARE(cellText(ed, 2, 0), QString());
        ed->undo();
        ed->selectCells(id, 1, 1, 1, 1);
        QVERIFY(command(w, "tbl.insLeft"));
        QCOMPARE(theTable(ed)->cols, 5);
        QCOMPARE(cellText(ed, 0, 1), QString());
        QCOMPARE(cellText(ed, 0, 2), QStringLiteral("A2"));
        ed->undo();
        ed->selectCells(id, 1, 1, 1, 1);
        QVERIFY(command(w, "tbl.insRight"));
        QCOMPARE(theTable(ed)->cols, 5);
        QCOMPARE(cellText(ed, 0, 1), QStringLiteral("A2"));
        QCOMPARE(cellText(ed, 0, 2), QString());
        ed->undo();
        QCOMPARE(theTable(ed)->cols, 4);
        ed->selectCells(id, 1, 1, 1, 2);
        QVERIFY(command(w, "tbl.delRow"));
        QCOMPARE(theTable(ed)->rows, 2);
        QCOMPARE(cellText(ed, 1, 0), QStringLiteral("C1"));
        ed->undo();
        QCOMPARE(theTable(ed)->rows, 3);
        ed->selectCells(id, 0, 1, 2, 2);
        QVERIFY(command(w, "tbl.delCol"));
        QCOMPARE(theTable(ed)->cols, 2);
        QCOMPARE(cellText(ed, 0, 1), QStringLiteral("A4"));
        ed->undo();
        QCOMPARE(theTable(ed)->cols, 4);
        // A table keeps a row and a column: all the rows can't go.
        ed->selectCells(id, 0, 0, 2, 0);
        QVERIFY(command(w, "tbl.delRow"));
        QCOMPARE(theTable(ed)->rows, 3);
        const int items = int(ed->doc()->pages[0]->items.size());
        ed->select(id);
        QVERIFY(command(w, "tbl.delTable"));
        QCOMPARE(int(ed->doc()->pages[0]->items.size()), items - 1);
        ed->undo();
        QCOMPARE(int(ed->doc()->pages[0]->items.size()), items);
    }

    // Merge Cells joins the selected cells into one with all their words, Split Cells makes them cells again, each as one step; the merged
    // cell is saved as the formats write one and read back as it was.
    void tableToolsMergeAndSplitCells()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 3, 4);
        const QString id = theTable(ed)->id;
        ed->selectCells(id, 0, 0, 1, 1);
        QVERIFY(command(w, "tbl.merge"));
        {
            const TableItem *t = theTable(ed);
            QCOMPARE(t->cell(0, 0).rowSpan, 2);
            QCOMPARE(t->cell(0, 0).colSpan, 2);
            QVERIFY(t->cell(0, 1).covered && t->cell(1, 0).covered && t->cell(1, 1).covered);
            QVERIFY(!t->cell(0, 2).covered && !t->cell(2, 0).covered);
            QCOMPARE(cellText(ed, 0, 0).split(QLatin1Char('\n')), (QStringList{QStringLiteral("A1"), QStringLiteral("A2"), QStringLiteral("B1"), QStringLiteral("B2")}));
        }
        for (bool odp : {false, true}) {
            auto back = savedAndRead(*ed->doc(), odp);
            QVERIFY(back);
            const TableItem *bt = firstTable(*back);
            QVERIFY(bt);
            QCOMPARE(bt->cell(0, 0).rowSpan, 2);
            QCOMPARE(bt->cell(0, 0).colSpan, 2);
            QVERIFY(bt->cell(0, 1).covered && bt->cell(1, 0).covered && bt->cell(1, 1).covered);
            QVERIFY(!bt->cell(0, 2).covered && !bt->cell(2, 0).covered);
            QVERIFY(back->storyDoc(bt->cell(0, 0).storyId)->toPlainText().contains(QStringLiteral("B2")));
        }
        const QString slide = savedSlideXml(*ed->doc());
        QVERIFY(slide.contains(QStringLiteral("gridSpan=\"2\"")));
        QVERIFY(slide.contains(QStringLiteral("rowSpan=\"2\"")));
        QVERIFY(slide.contains(QStringLiteral("hMerge=\"1\"")));
        QVERIFY(slide.contains(QStringLiteral("vMerge=\"1\"")));
        ed->undo();
        QCOMPARE(theTable(ed)->cell(0, 0).rowSpan, 1);
        QVERIFY(!theTable(ed)->cell(1, 1).covered);
        ed->redo();
        QVERIFY(theTable(ed)->cell(1, 1).covered);
        ed->selectCells(id, 0, 0, 0, 0);
        QVERIFY(command(w, "tbl.split"));
        QCOMPARE(theTable(ed)->cell(0, 0).rowSpan, 1);
        QCOMPARE(theTable(ed)->cell(0, 0).colSpan, 1);
        QVERIFY(!theTable(ed)->cell(0, 1).covered && !theTable(ed)->cell(1, 1).covered);
        // The words stay in the first cell, the others are empty; and every cell is as the table's style has it.
        QCOMPARE(cellText(ed, 0, 0).split(QLatin1Char('\n')).size(), 4);
        QCOMPARE(cellText(ed, 0, 1), QString());
        QCOMPARE(cellText(ed, 1, 1), QString());
        {
            office::TableStyleEffect fx;
            QVERIFY(office::tableStyleEffect(theTable(ed)->format, *theTable(ed), tableThemeOf(*ed->doc()), &fx));
            for (int r = 0; r < theTable(ed)->rows; ++r)
                for (int c = 0; c < theTable(ed)->cols; ++c)
                    QVERIFY2(theTable(ed)->cell(r, c).fill == fx.fill[size_t(r) * theTable(ed)->cols + c], qPrintable(QStringLiteral("%1,%2").arg(r).arg(c)));
        }
        ed->undo();
        QCOMPARE(theTable(ed)->cell(0, 0).colSpan, 2);
        // One cell on its own joins the cell on its right.
        ed->selectCells(id, 2, 0, 2, 0);
        QVERIFY(command(w, "tbl.merge"));
        QCOMPARE(theTable(ed)->cell(2, 0).colSpan, 2);
    }

    // Draw Table's pen: a stroke along the edge between two cells draws a border there, with the pen's line, on both sides of it; a stroke across a cell divides
    // it, one more row or column for the table that the other cells run across; one step that undoes, and saved and read again.
    void tablePenDrawsBordersAndDividesCells()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 2, 2);
        ed->selectCells(theTable(ed)->id, 0, 0, 1, 1);
        setTableRowHeight(ed, 80);   // (rows tall enough that the halves of a divided one still hold the words)
        setTableColumnWidth(ed, 150);
        ed->select(theTable(ed)->id);
        setTableBorders(ed, BorderSides::None, Stroke::none());
        const Stroke pen = Stroke::line(ColorRef::rgb(QColor(200, 0, 0)), 3);
        TableItem *t = theTable(ed);
        const double x1 = t->colW[0], y1 = t->rowH[0];
        QVERIFY(t->cell(0, 0).border.right.isNone() && t->cell(0, 1).border.left.isNone());
        // Along the edge between the columns, down the first row.
        QCOMPARE(drawTableLine(ed, t, QPointF(x1 + 1, 2), QPointF(x1 - 1, y1 - 2), pen), TableStroke::Border);
        t = theTable(ed);
        QVERIFY(t->cell(0, 0).border.right == pen && t->cell(0, 1).border.left == pen);
        QVERIFY(t->cell(1, 0).border.right.isNone() && t->cell(1, 1).border.left.isNone());
        ed->undo();
        QVERIFY(theTable(ed)->cell(0, 0).border.right.isNone());
        // A stroke too short, or not straight, draws nothing and is no step.
        const QByteArray before = documentJson(ed);
        QCOMPARE(drawTableLine(ed, theTable(ed), QPointF(x1, 2), QPointF(x1, 5), pen), TableStroke::Nothing);
        QCOMPARE(drawTableLine(ed, theTable(ed), QPointF(5, 5), QPointF(x1 + 20, y1 + 20), pen), TableStroke::Nothing);
        QCOMPARE(documentJson(ed), before);
        // Across the cell in the second row and second column, from side to side: a new row, the cell above it keeps its text, the one beside it runs across both rows.
        t = theTable(ed);
        const double height = t->rect.height(), top = t->rowH[0], mid = top + t->rowH[1] / 2;
        QCOMPARE(drawTableLine(ed, t, QPointF(x1 + 2, mid), QPointF(t->rect.width() - 2, mid), pen), TableStroke::Split);
        t = theTable(ed);
        QCOMPARE(t->rows, 3);
        QCOMPARE(t->cols, 2);
        QVERIFY(std::abs(t->rect.height() - height) < 0.01);
        QVERIFY(std::abs(t->rowH[1] - (mid - top)) < 0.01);
        QCOMPARE(t->cell(1, 0).rowSpan, 2);
        QVERIFY(t->cell(2, 0).covered && !t->cell(2, 1).covered && !t->cell(1, 1).covered);
        QCOMPARE(cellText(ed, 1, 1), QStringLiteral("B2"));
        QCOMPARE(cellText(ed, 2, 1), QString());
        QVERIFY(t->cell(1, 1).border.bottom == pen && t->cell(2, 1).border.top == pen);
        for (bool odp : {false, true}) {
            auto back = savedAndRead(*ed->doc(), odp);
            QVERIFY(back);
            const TableItem *bt = firstTable(*back);
            QVERIFY(bt);
            QCOMPARE(bt->rows, 3);
            QCOMPARE(bt->cell(1, 0).rowSpan, 2);
            QVERIFY(bt->cell(2, 0).covered && !bt->cell(2, 1).covered);
        }
        ed->undo();
        QCOMPARE(theTable(ed)->rows, 2);
        QVERIFY(theTable(ed)->cell(1, 1).border.bottom.isNone());
        ed->redo();
        QCOMPARE(theTable(ed)->rows, 3);
        ed->undo();
        // Down the first cell: a new column, the cell below runs across both.
        t = theTable(ed);
        const double width = t->rect.width(), across = t->colW[0] / 2;
        QCOMPARE(drawTableLine(ed, t, QPointF(across, 2), QPointF(across, t->rowH[0] - 2), pen), TableStroke::Split);
        t = theTable(ed);
        QCOMPARE(t->cols, 3);
        QVERIFY(std::abs(t->rect.width() - width) < 0.01);
        QVERIFY(std::abs(t->colW[0] - across) < 0.01 && std::abs(t->colW[1] - across) < 0.01);
        QCOMPARE(t->cell(1, 0).colSpan, 2);
        QVERIFY(t->cell(1, 1).covered && !t->cell(0, 1).covered);
        QCOMPARE(cellText(ed, 0, 0), QStringLiteral("A1"));
        // A merged cell is divided at the edge inside it that is nearest: the merge ends there.
        ed->undo();
        ed->selectCells(theTable(ed)->id, 0, 0, 1, 1);
        QVERIFY(command(w, "tbl.merge"));
        t = theTable(ed);
        const double cut = t->rowH[0] + 1;
        QCOMPARE(drawTableLine(ed, t, QPointF(2, cut), QPointF(t->rect.width() - 2, cut), pen), TableStroke::Split);
        t = theTable(ed);
        QCOMPARE(t->rows, 2);
        QCOMPARE(t->cell(0, 0).rowSpan, 1);
        QCOMPARE(t->cell(0, 0).colSpan, 2);
        QVERIFY(!t->cell(1, 0).covered);
        QCOMPARE(t->cell(1, 0).colSpan, 2);
        QVERIFY(t->cell(0, 0).border.bottom == pen && t->cell(1, 0).border.top == pen);
    }

    // The Eraser joins cells: dragged from one to another, or along the edge between them (each pair on its sides); along the table's outside edge it takes the border away.
    void tableEraserJoinsCellsAndTakesBordersAway()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 3, 3);
        TableItem *t = theTable(ed);
        const double x1 = t->colW[0], x2 = x1 + t->colW[1], y1 = t->rowH[0], y2 = y1 + t->rowH[1];
        // From the first cell to the one beside it.
        QCOMPARE(eraseTableLine(ed, t, QPointF(x1 / 2, y1 / 2), QPointF(x1 + t->colW[1] / 2, y1 / 2)), TableStroke::Joined);
        t = theTable(ed);
        QCOMPARE(t->cell(0, 0).colSpan, 2);
        QVERIFY(t->cell(0, 1).covered);
        QCOMPARE(cellText(ed, 0, 0).split(QLatin1Char('\n')), (QStringList{QStringLiteral("A1"), QStringLiteral("A2")}));
        ed->undo();
        QVERIFY(!theTable(ed)->cell(0, 1).covered);
        // Along the edge between the first and second rows, from the left across two columns: both pairs are joined.
        t = theTable(ed);
        QCOMPARE(eraseTableLine(ed, t, QPointF(3, y1 + 1), QPointF(x2 - 3, y1 - 1)), TableStroke::Joined);
        t = theTable(ed);
        QCOMPARE(t->cell(0, 0).rowSpan, 2);
        QCOMPARE(t->cell(0, 1).rowSpan, 2);
        QVERIFY(t->cell(1, 0).covered && t->cell(1, 1).covered && !t->cell(0, 2).covered && !t->cell(1, 2).covered);
        QVERIFY(t->cell(2, 0).rowSpan == 1);
        for (bool odp : {false, true}) {
            auto back = savedAndRead(*ed->doc(), odp);
            QVERIFY(back);
            const TableItem *bt = firstTable(*back);
            QVERIFY(bt);
            QCOMPARE(bt->cell(0, 0).rowSpan, 2);
            QCOMPARE(bt->cell(0, 1).rowSpan, 2);
        }
        ed->undo();
        // Along the outside edge there is nothing to join: the border goes.
        t = theTable(ed);
        const Stroke line = Stroke::line(ColorRef::rgb(Qt::black), 2);
        setTableBorders(ed, BorderSides::All, line);
        t = theTable(ed);
        QVERIFY(t->cell(0, 0).border.top == line && t->cell(0, 1).border.top == line);
        QCOMPARE(eraseTableLine(ed, t, QPointF(2, 1), QPointF(x2 - 2, -1)), TableStroke::Border);
        t = theTable(ed);
        QVERIFY(t->cell(0, 0).border.top.isNone() && t->cell(0, 1).border.top.isNone() && t->cell(0, 2).border.top == line);
        QVERIFY(t->cell(0, 0).border.bottom == line);
        // One cell, or nowhere: nothing changes.
        const QByteArray before = documentJson(ed);
        QCOMPARE(eraseTableLine(ed, theTable(ed), QPointF(5, 5), QPointF(x1 - 5, y1 - 5)), TableStroke::Nothing);
        QCOMPARE(documentJson(ed), before);
        Q_UNUSED(y2);
    }

    // Draw Table and the Eraser are modes of the mouse: switched on from the Table Design tab, a drag on the slide's table does the stroke when the button is let go and the
    // mode stays; Esc, or the button again, switches it off.
    void tablePenAndEraserAreModesOfTheMouse()
    {
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        tableOnSlide(w, 2, 2);
        QVERIFY(w.act(QStringLiteral("tbl.drawTable"))->isEnabled() && w.act(QStringLiteral("tbl.eraser"))->isEnabled());
        QVERIFY(command(w, "tbl.drawTable"));
        QCOMPARE(ed->tool(), Tool::TablePen);
        QVERIFY(w.act(QStringLiteral("tbl.drawTable"))->isChecked() && !w.act(QStringLiteral("tbl.eraser"))->isChecked());
        const TableItem *t = theTable(ed);
        const QRectF r = t->rect;
        const double midX = r.left() + t->colW[0] * 1.5;
        auto drag = [&](QPointF from, QPointF to) {
            const QPoint a = w.canvas()->pageToView(from).toPoint(), b = w.canvas()->pageToView(to).toPoint();
            QWidget *vp = w.canvas()->viewport();
            QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, a);
            QTest::mouseMove(vp, (a + b) / 2);
            QTest::mouseMove(vp, b);
            QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, b);
        };
        // Across the first row's second cell, down: one more column.
        drag(QPointF(midX, r.top() + 3), QPointF(midX, r.top() + t->rowH[0] - 3));
        QCOMPARE(theTable(ed)->cols, 3);
        QCOMPARE(ed->tool(), Tool::TablePen);
        // The pen's line is the one the Draw Borders pen says (its color and weight).
        QVERIFY(!theTable(ed)->cell(0, 1).border.right.isNone());
        // A press off the table does nothing.
        drag(QPointF(r.left() - 30, r.top() - 30), QPointF(r.left() - 30, r.top() - 10));
        QCOMPARE(theTable(ed)->cols, 3);
        ed->undo();
        QCOMPARE(theTable(ed)->cols, 2);
        // The eraser: from the first cell to the next.
        QVERIFY(command(w, "tbl.eraser"));
        QCOMPARE(ed->tool(), Tool::TableEraser);
        QVERIFY(!w.act(QStringLiteral("tbl.drawTable"))->isChecked() && w.act(QStringLiteral("tbl.eraser"))->isChecked());
        t = theTable(ed);
        drag(QPointF(r.left() + t->colW[0] / 2, r.top() + t->rowH[0] / 2), QPointF(r.left() + t->colW[0] * 1.5, r.top() + t->rowH[0] / 2));
        QCOMPARE(theTable(ed)->cell(0, 0).colSpan, 2);
        QTest::keyClick(w.canvas(), Qt::Key_Escape);
        QCOMPARE(ed->tool(), Tool::Select);
        QVERIFY(!w.act(QStringLiteral("tbl.eraser"))->isChecked());
    }

    // View Gridlines draws the edges of the cells that have no line, dashed, on the screen only: with it on, the picture of a table of cells with no lines has marks along the
    // edge between two columns, and none with it off; a picture made for output (a printout, a PDF, the saved file) has none either way.
    void viewGridlinesShowsTheEdgesOfCellsWithNoLineOnTheScreenOnly()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 2, 2);
        setTableBorders(ed, BorderSides::None, Stroke::none());
        const TableItem *t = theTable(ed);
        QVERIFY(w.act(QStringLiteral("tbl.gridlines"))->isChecked() == ed->view.gridlines);
        const bool was = ed->view.gridlines;
        auto picture = [&](bool gridlines, bool output) {
            PaintContext ctx;
            ctx.doc = ed->doc();
            ctx.cache = &ed->cache();
            ctx.opt = ed->renderOptions();
            ctx.opt.tableGridlines = gridlines;
            ctx.opt.output = output;
            return Renderer::renderItemsToImage(ctx, {ed->doc()->itemPtr(t->id)}, 4.0);
        };
        const QImage on = picture(true, false), off = picture(false, false);
        QVERIFY(on != off);
        // The dashes lie along the edge between the columns: the column of pixels that differs most is a dash pattern (runs of marked pixels with gaps between), not a solid line.
        int bestX = 0, bestMarks = 0;
        for (int x = 0; x < on.width(); ++x) {
            int marks = 0;
            for (int y = 0; y < on.height(); ++y)
                if (on.pixel(x, y) != off.pixel(x, y)) ++marks;
            if (marks > bestMarks) {
                bestMarks = marks;
                bestX = x;
            }
        }
        int runs = 0, gaps = 0;
        bool inRun = false;
        for (int y = 0; y < on.height(); ++y) {
            const bool marked = on.pixel(bestX, y) != off.pixel(bestX, y);
            if (marked && !inRun) ++runs;
            if (!marked && inRun) ++gaps;
            inRun = marked;
        }
        QVERIFY2(runs >= 4 && gaps >= 3, qPrintable(QStringLiteral("%1 runs, %2 gaps").arg(runs).arg(gaps)));
        QVERIFY(picture(true, true) == off && picture(false, true) == off);
        // The command shows and hides them, and the saved file is the same either way.
        const QString saved = savedSlideXml(*ed->doc());
        QVERIFY(command(w, "tbl.gridlines"));
        QCOMPARE(ed->view.gridlines, !was);
        QCOMPARE(w.act(QStringLiteral("tbl.gridlines"))->isChecked(), !was);
        QCOMPARE(savedSlideXml(*ed->doc()), saved);
        QVERIFY(command(w, "tbl.gridlines"));
        QCOMPARE(ed->view.gridlines, was);
    }

    // Only the editing view draws the gridlines (and only with View Gridlines on): the slide thumbnails and the slide show's frames of a table with no lines have none.
    void gridlinesAreNotInThumbnailsOrTheSlideShow()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        tableOnSlide(w, 2, 2);
        ed->selectCells(theTable(ed)->id, 0, 0, 1, 1);
        setTableRowHeight(ed, 80);
        setTableColumnWidth(ed, 150);
        ed->select(theTable(ed)->id);
        setTableShading(ed, ColorRef());   // (no fill: only the table's lines and words are on the white slide)
        setTableBorders(ed, BorderSides::None, Stroke::none());
        QVERIFY(ed->view.gridlines);
        const TableItem *t = theTable(ed);
        const QSizeF page = ed->doc()->pageSize();
        // The edge between the columns, as a strip of pixels (no word is near it) in a picture of the slide `width` pixels wide.
        auto dashesAt = [&](const QImage &img) {
            const double k = img.width() / img.devicePixelRatio() / page.width();
            const int x = int(std::lround((t->rect.left() + t->colW[0]) * k * img.devicePixelRatio()));
            int marks = 0;
            for (int y = int(t->rect.top() * k * img.devicePixelRatio()); y < int((t->rect.top() + t->rect.height()) * k * img.devicePixelRatio()); ++y)
                for (int dx = -1; dx <= 1; ++dx)
                    if (qGray(img.pixel(x + dx, y)) < 235) ++marks;
            return marks;
        };
        // The show's frame, drawn at the size of the slide's own pixels.
        const QImage frame = renderSlideImage(ed->doc(), &ed->cache(), 0, QSize(int(page.width()), int(page.height())), 1.0, Qt::white);
        QCOMPARE(dashesAt(frame), 0);
        // The thumbnail in the slides pane.
        QTRY_VERIFY(!w.slidesPane()->thumbnailRect(0).isEmpty());
        const QImage pane = w.slidesPane()->viewport()->grab(w.slidesPane()->thumbnailRect(0)).toImage();
        QVERIFY(!pane.isNull());
        // (the thumbnail is the slide at the width of the pane's icons: the edge is where the slide's scale puts it)
        const double k = pane.width() / page.width();
        const int x = int(std::lround((t->rect.left() + t->colW[0]) * k));
        int marks = 0;
        for (int y = int(t->rect.top() * k) + 1; y < int((t->rect.top() + t->rect.height()) * k) - 1; ++y)
            if (qGray(pane.pixel(x, y)) < 235) ++marks;
        QCOMPARE(marks, 0);
        // The editing picture does have them, with the view's option on.
        PaintContext ctx;
        ctx.doc = ed->doc();
        ctx.cache = &ed->cache();
        ctx.opt = ed->renderOptions();
        QVERIFY(ctx.opt.tableGridlines);
        QImage edit(int(page.width()), int(page.height()), QImage::Format_ARGB32_Premultiplied);
        edit.fill(Qt::white);
        QPainter p(&edit);
        Renderer::paintPage(&p, ctx, 0);
        p.end();
        QVERIFY(dashesAt(edit) > 4);
        QVERIFY(!RenderOptions().tableGridlines);
    }

    // A table whose cells all claim the whole table (a damaged file) is held to the work of a few looks at each position: the pen and the eraser do not multiply it. The work is
    // counted, and a table read back has its spans clamped to its grid.
    void hostileSpansDoNotMultiplyTheWorkOfThePenAndTheEraser()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        auto t = std::make_shared<TableItem>();
        t->rows = t->cols = 256;
        t->colW.fill(10, 256);
        t->rowH.fill(10, 256);
        t->cells.resize(256 * 256);
        for (TableCell &c : t->cells) {
            c.rowSpan = c.colSpan = 100000;
            c.storyId = ed->doc()->createStory();
        }
        t->syncRect();
        t->rect.moveTo(10, 10);
        ed->surfaceItems().push_back(t);
        ed->select(t->id);
        const QByteArray before = documentJson(ed);
        tableEditWork(true);
        TableItem *table = theTable(ed);
        eraseTableLine(ed, table, QPointF(5, 5), QPointF(2400, 2400));
        const Stroke pen = Stroke::line(ColorRef::rgb(Qt::black), 1);
        drawTableLine(ed, table, QPointF(10, 12), QPointF(2000, 12), pen);
        drawTableLine(ed, table, QPointF(1000, 2), QPointF(1000, 2000), pen);
        eraseTableLine(ed, table, QPointF(10, 1000), QPointF(2000, 1000));
        // (each call looks at each of the 65536 positions a few times at most: without the hold, one call is 4 thousand million looks)
        QVERIFY2(tableEditWork() <= qint64(65536) * 2 * 16, qPrintable(QString::number(tableEditWork())));
        Q_UNUSED(before);
        // A table written with such spans is read back with spans no larger than its grid.
        QJsonObject json = table->toJson();
        TableItem back;
        back.fromJson(json);
        for (int r = 0; r < back.rows; r += 37)
            for (int c = 0; c < back.cols; c += 41) {
                QVERIFY(back.cell(r, c).rowSpan <= back.rows - r);
                QVERIFY(back.cell(r, c).colSpan <= back.cols - c);
            }
    }

    // A stroke of the pen along an edge that runs through a merged cell divides that cell at the edge (the cells that end there get the border); the eraser says why when there is
    // nothing to join.
    void penAlongAnEdgeThroughAMergedCellDividesItAndTheEraserSaysWhy()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 3, 3);
        ed->selectCells(theTable(ed)->id, 0, 0, 1,1);
        setTableRowHeight(ed, 60);
        setTableColumnWidth(ed, 120);
        ed->selectCells(theTable(ed)->id, 0, 0, 1, 0);   // the first column's two top cells
        QVERIFY(command(w, "tbl.merge"));
        const Stroke pen = Stroke::line(ColorRef::rgb(QColor(0, 0, 200)), 2);
        TableItem *t = theTable(ed);
        QCOMPARE(t->cell(0, 0).rowSpan, 2);
        // Along the edge between the first and second row across the whole table: the merged cell at the left is divided, the cells at its right get a border.
        const double y = t->rowH[0];
        QCOMPARE(drawTableLine(ed, t, QPointF(3, y), QPointF(t->rect.width() - 3, y), pen), TableStroke::Split);
        t = theTable(ed);
        QCOMPARE(t->cell(0, 0).rowSpan, 1);
        QVERIFY(!t->cell(1, 0).covered);
        QVERIFY(t->cell(0, 1).border.bottom == pen && t->cell(1, 1).border.top == pen);
        QVERIFY(t->cell(0, 0).border.bottom == pen);
        // The eraser, along an edge inside a merged cell, or on cells already one: a message, and no step.
        ed->undo();
        t = theTable(ed);
        QString said;
        const QMetaObject::Connection c = connect(ed, &Editor::status, this, [&](const QString &m) { said = m; });
        const QByteArray before = documentJson(ed);
        QCOMPARE(eraseTableLine(ed, t, QPointF(3, t->rowH[0] + 0.5), QPointF(100, t->rowH[0] - 0.5)), TableStroke::Nothing);
        QVERIFY2(!said.isEmpty(), "says why");
        said.clear();
        QCOMPARE(eraseTableLine(ed, t, QPointF(5, 5), QPointF(6, t->rowH[0] + 20)), TableStroke::Nothing);
        QVERIFY2(!said.isEmpty(), "says why for cells already one");
        QCOMPARE(documentJson(ed), before);
        disconnect(c);
    }

    // Select Row, Column, and Table choose cells; Distribute makes the rows or columns the same size, and Row Height and Column Width set
    // the size of those of the selected cells.
    void tableToolsSelectAndSizeCells()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 3, 4);
        TableItem *t = theTable(ed);
        const QString id = t->id;
        ed->beginChange(QStringLiteral("Size"));
        const double first = t->rowH[0];   // as tall as its words need (the font here or on any machine)
        t->rowH = {first, first + 30, first + 10};
        t->colW = {50, 100, 150, 200};
        t->syncRect();
        ed->endChange();
        ed->selectCells(id, 1, 2, 1, 2);
        QVERIFY(command(w, "tbl.selectRow"));
        QCOMPARE(ed->cellBlock().range, (CellRange{1, 0, 1, 3}));
        ed->selectCells(id, 1, 2, 1, 2);
        QVERIFY(command(w, "tbl.selectCol"));
        QCOMPARE(ed->cellBlock().range, (CellRange{0, 2, 2, 2}));
        QVERIFY(command(w, "tbl.selectTable"));
        QVERIFY(!ed->hasCellBlock());
        QCOMPARE(ed->selection(), QStringList{id});
        t = theTable(ed);
        const double height = t->rect.height(), width = t->rect.width();
        QVERIFY(command(w, "tbl.distributeRows"));
        QVERIFY(std::abs(theTable(ed)->rowH[0] - height / 3) < 0.01 && std::abs(theTable(ed)->rowH[2] - height / 3) < 0.01);
        QVERIFY(command(w, "tbl.distributeCols"));
        QVERIFY(std::abs(theTable(ed)->colW[0] - width / 4) < 0.01 && std::abs(theTable(ed)->colW[3] - width / 4) < 0.01);
        ed->undo();
        QCOMPARE(theTable(ed)->colW[0], 50.0);
        ed->undo();
        QCOMPARE(theTable(ed)->rowH[1], first + 30);
        // Typed sizes: the height of the rows, and the width of the columns, of the selected cells.
        ed->selectCells(id, 1, 1, 2, 2);
        setTableRowHeight(ed, first + 40);
        QCOMPARE(theTable(ed)->rowH[1], first + 40);
        QCOMPARE(theTable(ed)->rowH[2], first + 40);
        QCOMPARE(theTable(ed)->rowH[0], first);
        setTableColumnWidth(ed, 90);
        QCOMPARE(theTable(ed)->colW[1], 90.0);
        QCOMPARE(theTable(ed)->colW[2], 90.0);
        QCOMPARE(theTable(ed)->colW[3], 200.0);
        QCOMPARE(theTable(ed)->rect.width(), 50.0 + 90 + 90 + 200);
        ed->undo();
        QCOMPARE(theTable(ed)->colW[2], 150.0);
    }

    // Shading, Borders, alignment, text direction, and cell margins act on the selected cells; saved, each is written as the formats have it.
    void tableToolsBordersShadingAndAlignment()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 3, 3);
        const QString id = theTable(ed)->id;
        ed->beginChange(QStringLiteral("Plain"));
        for (auto &cell : theTable(ed)->cells) {
            cell.fill = Fill();
            cell.border = CellBorder();
        }
        ed->endChange();
        ed->selectCells(id, 0, 0, 1, 1);
        QVERIFY(command(w, "border.outside"));
        const TableItem *t = theTable(ed);
        QVERIFY(!t->cell(0, 0).border.top.isNone() && !t->cell(0, 0).border.left.isNone());
        QVERIFY(t->cell(0, 0).border.bottom.isNone() && t->cell(0, 0).border.right.isNone());
        QVERIFY(!t->cell(1, 1).border.bottom.isNone() && !t->cell(1, 1).border.right.isNone());
        QVERIFY(t->cell(2, 2).border.top.isNone());
        QVERIFY(command(w, "border.insideH"));
        QVERIFY(!theTable(ed)->cell(0, 0).border.bottom.isNone() && !theTable(ed)->cell(1, 0).border.top.isNone());
        QVERIFY(theTable(ed)->cell(0, 0).border.right.isNone());
        QVERIFY(command(w, "border.insideV"));
        QVERIFY(!theTable(ed)->cell(0, 0).border.right.isNone());
        QVERIFY(command(w, "border.none"));
        QVERIFY(theTable(ed)->cell(0, 0).border.top.isNone() && theTable(ed)->cell(1, 1).border.right.isNone());
        ed->undo();
        QVERIFY(!theTable(ed)->cell(0, 0).border.right.isNone());
        ed->selectCells(id, 0, 0, 1, 1);
        QVERIFY(command(w, "border.all"));
        QVERIFY(!theTable(ed)->cell(1, 1).border.left.isNone());
        QVERIFY(theTable(ed)->cell(2, 2).border.left.isNone());
        // Shading: a color for the cells chosen.
        ed->selectCells(id, 2, 0, 2, 2);
        w.setCellShading(ColorRef::rgb(QColor(0x12, 0x34, 0x56)));
        QCOMPARE(theTable(ed)->cell(2, 1).fill.color.rgbValue(), QColor(0x12, 0x34, 0x56));
        QVERIFY(theTable(ed)->cell(1, 1).fill.isNone());
        // Alignment (up, middle, down), text direction, and margins, for the same cells.
        QVERIFY(command(w, "tbl.alignMiddle"));
        QCOMPARE(int(theTable(ed)->cell(2, 0).valign), int(VAlign::Middle));
        QCOMPARE(int(theTable(ed)->cell(0, 0).valign), int(VAlign::Top));
        QVERIFY(command(w, "tbl.alignBottom"));
        QCOMPARE(int(theTable(ed)->cell(2, 2).valign), int(VAlign::Bottom));
        QVERIFY(command(w, "tbl.direction"));
        QVERIFY(theTable(ed)->cell(2, 1).vertical && !theTable(ed)->cell(1, 1).vertical);
        QVERIFY(command(w, "tbl.marginWide"));
        QCOMPARE(theTable(ed)->cell(2, 1).margins, QMarginsF(14.4, 7.2, 14.4, 7.2));
        QVERIFY(theTable(ed)->cell(0, 1).margins != QMarginsF(14.4, 7.2, 14.4, 7.2));
        for (bool odp : {false, true}) {
            auto back = savedAndRead(*ed->doc(), odp);
            QVERIFY(back);
            const TableItem *bt = firstTable(*back);
            QVERIFY(bt);
            const char *format = odp ? "odp" : "pptx";
            QVERIFY2(!bt->cell(0, 0).border.top.isNone(), format);
            QVERIFY2(!bt->cell(1, 1).border.left.isNone(), format);
            QVERIFY2(bt->cell(2, 2).border.bottom.isNone() && bt->cell(2, 2).border.right.isNone(), format);   // a cell outside the ones that were lined
            QCOMPARE(bt->cell(2, 1).fill.color.rgbValue(), QColor(0x12, 0x34, 0x56));
            QCOMPARE(int(bt->cell(2, 2).valign), int(VAlign::Bottom));
            QVERIFY2(bt->cell(2, 1).vertical, format);
        }
        const QString slide = savedSlideXml(*ed->doc());
        QVERIFY(QRegularExpression(QStringLiteral("<a:tcPr[^>]*anchor=\"b\"")).match(slide).hasMatch());
        QVERIFY(QRegularExpression(QStringLiteral("<a:tcPr[^>]*vert=\"vert\"")).match(slide).hasMatch());
        QVERIFY(slide.contains(QStringLiteral("marL=\"182880\"")));   // 14.4 points
        QVERIFY(slide.contains(QStringLiteral("<a:lnL")) && slide.contains(QStringLiteral("123456")));
    }

    // A new table has the program's usual style (Medium Style 2, Accent 1), and the Table Design tab's boxes turn its parts on and off:
    // each is one step that undoes, what the person shaded by hand stays, and the saved file names the style and the parts.
    void tableStyleOptionsAndTheStylesGallery()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 4, 3);
        const QString id = theTable(ed)->id;
        const QString medium = QStringLiteral("{5C22544A-7EE6-4342-B048-85BDC9FD1C3A}");
        QCOMPARE(theTable(ed)->format, medium);
        QVERIFY(theTable(ed)->header && theTable(ed)->banded);
        QVERIFY(!theTable(ed)->cell(0, 0).fill.isNone());
        QVERIFY(!theTable(ed)->cell(1, 0).fill.isNone());
        QVERIFY(!theTable(ed)->cell(2, 0).fill.isNone());
        // The header row's words are bold, the others' plain; the bands alternate.
        QVERIFY(cellIsBold(ed, 0, 1));
        QVERIFY(!cellIsBold(ed, 1, 1));
        const Fill band1 = theTable(ed)->cell(1, 0).fill, band2 = theTable(ed)->cell(2, 0).fill;
        QVERIFY(!(band1 == band2));
        // Banded Rows off: the rows below the header are all one fill.
        QVERIFY(command(w, "tbl.optBanded"));
        QVERIFY(!theTable(ed)->banded);
        QVERIFY(theTable(ed)->cell(1, 0).fill == theTable(ed)->cell(2, 0).fill);
        ed->undo();
        QVERIFY(theTable(ed)->banded);
        QVERIFY(theTable(ed)->cell(1, 0).fill == band1 && theTable(ed)->cell(2, 0).fill == band2);
        // Total Row on: the last row is like the header. First Column, Last Column, Banded Columns, and Header Row likewise.
        QVERIFY(command(w, "tbl.optTotal"));
        QVERIFY(theTable(ed)->totalRow);
        QVERIFY(theTable(ed)->cell(3, 1).fill == theTable(ed)->cell(0, 1).fill);
        QVERIFY(cellIsBold(ed, 3, 1));
        QVERIFY(command(w, "tbl.optFirstCol"));
        QVERIFY(theTable(ed)->firstCol && theTable(ed)->cell(1, 0).fill == theTable(ed)->cell(0, 1).fill);
        QVERIFY(command(w, "tbl.optLastCol"));
        QVERIFY(theTable(ed)->lastCol && theTable(ed)->cell(1, 2).fill == theTable(ed)->cell(0, 1).fill);
        QVERIFY(command(w, "tbl.optBandedCols"));
        QVERIFY(theTable(ed)->bandedCols);
        QVERIFY(command(w, "tbl.optHeader"));
        QVERIFY(!theTable(ed)->header);
        QVERIFY(!cellIsBold(ed, 0, 1));
        QVERIFY(!(theTable(ed)->cell(0, 1).fill == theTable(ed)->cell(3, 1).fill));
        QVERIFY(command(w, "tbl.optHeader"));
        QVERIFY(theTable(ed)->header && cellIsBold(ed, 0, 1));
        // A cell shaded by hand keeps its shade when a part is turned off.
        ed->selectCells(id, 2, 1, 2, 1);
        w.setCellShading(ColorRef::rgb(QColor(250, 200, 0)));
        ed->select(id);
        QVERIFY(command(w, "tbl.optBandedCols"));
        QVERIFY(!theTable(ed)->bandedCols);
        QCOMPARE(theTable(ed)->cell(2, 1).fill.color.rgbValue(), QColor(250, 200, 0));
        QVERIFY(command(w, "tbl.optBandedCols"));
        // The gallery: a style gives every cell its look (the shading by hand too), and is saved by its id with the parts that show.
        const QString light1 = QStringLiteral("{9D7B26C5-4107-4FEC-AEDC-1716B250A1EF}");
        w.applyTableStyle(light1);
        QCOMPARE(theTable(ed)->format, light1);
        QVERIFY(theTable(ed)->cell(2, 1).fill.color.rgbValue() != QColor(250, 200, 0));
        QVERIFY(theTable(ed)->cell(0, 0).fill.isNone() || theTable(ed)->cell(0, 0).fill.transparency > 0);
        ed->undo();
        QCOMPARE(theTable(ed)->format, medium);
        QCOMPARE(theTable(ed)->cell(2, 1).fill.color.rgbValue(), QColor(250, 200, 0));
        w.applyTableStyle(QStringLiteral("{93296810-A885-4BE3-A3E7-6D5BEEA58F35}"));   // Medium Style 2, Accent 6
        QCOMPARE(theTable(ed)->cell(0, 0).fill.color.rgbValue(), deck::themeOf(*ed->doc()).colors[9]);
        const QString slide = savedSlideXml(*ed->doc());
        QVERIFY(slide.contains(QStringLiteral("<a:tableStyleId>{93296810-A885-4BE3-A3E7-6D5BEEA58F35}</a:tableStyleId>")));
        for (const char *attribute : {"firstRow", "lastRow", "firstCol", "lastCol", "bandRow", "bandCol"})
            QVERIFY2(slide.contains(QStringLiteral("%1=\"1\"").arg(QLatin1String(attribute))), attribute);
        auto back = savedAndRead(*ed->doc(), false);
        QVERIFY(back);
        const TableItem *bt = firstTable(*back);
        QVERIFY(bt);
        QCOMPARE(bt->format, theTable(ed)->format);
        QVERIFY(bt->header && bt->totalRow && bt->firstCol && bt->lastCol && bt->banded && bt->bandedCols);
        QVERIFY(bt->cell(0, 0).fill == theTable(ed)->cell(0, 0).fill);
        // A style the program doesn't have by this id is kept as it was named.
        const QString unknown = QStringLiteral("{11111111-2222-3333-4444-555555555555}");
        ed->beginChange(QStringLiteral("Rename"));
        theTable(ed)->format = unknown;
        ed->endChange();
        back = savedAndRead(*ed->doc(), false);
        QVERIFY(back);
        QCOMPARE(firstTable(*back)->format, unknown);
    }

    // The style goes on through rows and columns that come and go: the bands still alternate, a new row has the look its place gives it, the
    // header row stays the first row, and the words of a dark style stay light in the new cells.
    void tableStyleGoesOnThroughNewAndDeletedRowsAndColumns()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 4, 3);
        const QString id = theTable(ed)->id;
        const Fill head = theTable(ed)->cell(0, 1).fill, band1 = theTable(ed)->cell(1, 0).fill, band2 = theTable(ed)->cell(2, 0).fill;
        QVERIFY(!(band1 == band2) && !(head == band1));
        // A row below the last: the bands go on (rows 1 and 3 are one band, row 2 the other, so row 4 is the second).
        ed->selectCells(id, 3, 0, 3, 0);
        QVERIFY(command(w, "tbl.insBelow"));
        QCOMPARE(theTable(ed)->rows, 5);
        QVERIFY(theTable(ed)->cell(4, 1).fill == band2);
        QVERIFY(theTable(ed)->cell(3, 1).fill == band1);
        // A row in the middle: every row below it takes the band its place now gives it.
        ed->selectCells(id, 1, 0, 1, 0);
        QVERIFY(command(w, "tbl.insAbove"));
        QCOMPARE(theTable(ed)->rows, 6);
        for (int r = 1; r < 6; ++r) QVERIFY2(theTable(ed)->cell(r, 2).fill == (r % 2 ? band1 : band2), qPrintable(QString::number(r)));
        QVERIFY(theTable(ed)->cell(0, 1).fill == head);
        // Taking a row away does the same; and a row above the first is the header, the old one a row of the bands.
        ed->selectCells(id, 2, 0, 2, 0);
        QVERIFY(command(w, "tbl.delRow"));
        for (int r = 1; r < 5; ++r) QVERIFY2(theTable(ed)->cell(r, 2).fill == (r % 2 ? band1 : band2), qPrintable(QString::number(r)));
        ed->selectCells(id, 0, 0, 0, 0);
        QVERIFY(command(w, "tbl.insAbove"));
        QVERIFY(theTable(ed)->cell(0, 1).fill == head && cellIsBold(ed, 0, 1));
        QVERIFY(theTable(ed)->cell(1, 1).fill == band1);
        QVERIFY(!cellIsBold(ed, 1, 1));   // "A2", the old header's words, are a body row's now
        QCOMPARE(cellText(ed, 1, 1), QStringLiteral("A2"));
        // Tab in the last cell adds a row, with the band its place gives it.
        const int rows = theTable(ed)->rows;
        ed->beginTextEdit(id, 0, rows - 1, theTable(ed)->cols - 1);
        QTest::keyClick(w.canvas(), Qt::Key_Tab);
        QCOMPARE(theTable(ed)->rows, rows + 1);
        QVERIFY(theTable(ed)->cell(rows, 0).fill == ((rows) % 2 ? band1 : band2));
        // A dark style: the words of a new row and column are light, whatever the table copied from its neighbors.
        ed->endTextEdit();
        ed->select(id);
        w.applyTableStyle(QStringLiteral("{E8034E78-7F5D-4C2E-B375-FC64B27BC917}"));   // Dark Style 1
        ed->selectCells(id, 1, 1, 1, 1);
        QVERIFY(command(w, "tbl.insRight"));
        QTextCursor cur(ed->doc()->storyDoc(theTable(ed)->cell(2, 2).storyId));
        QVERIFY(cur.charFormat().stringProperty(tp::ColorRefP).size() > 0);
        QVERIFY(QColor(cur.charFormat().stringProperty(tp::ColorRefP)).lightness() > 128);
        // And undo takes the new column and its look back in one step.
        ed->undo();
        QCOMPARE(theTable(ed)->cols, 3);
    }

    // Typing in a cell grows its row to hold the words (and the table with it); a row never shrinks by typing, and a table that does not grow to fit stays as it is.
    void aRowGrowsAsWordsAreTypedInItsCell()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        Editor *ed = w.editor();
        tableOnSlide(w, 2, 2);
        const QString id = theTable(ed)->id;
        const double row0 = theTable(ed)->rowH[0], row1 = theTable(ed)->rowH[1], height = theTable(ed)->rect.height();
        ed->beginTextEdit(id, 0, 0, 0);
        QTest::keyClicks(w.canvas(), QStringLiteral(" the quick brown fox jumps over the lazy dog and keeps on running through the field").repeated(3));
        QVERIFY2(theTable(ed)->rowH[0] > row0 + 20, qPrintable(QString::number(theTable(ed)->rowH[0])));
        QCOMPARE(theTable(ed)->rowH[1], row1);
        QCOMPARE(theTable(ed)->rect.height(), theTable(ed)->rowH[0] + theTable(ed)->rowH[1]);
        QVERIFY(theTable(ed)->rect.height() > height + 20);
        // Deleting the words does not shrink the row.
        const double grown = theTable(ed)->rowH[0];
        QTest::keyClick(w.canvas(), Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(w.canvas(), Qt::Key_Delete);
        QCOMPARE(theTable(ed)->rowH[0], grown);
        ed->endTextEdit();
        // A table that is not to grow to fit keeps its rows.
        theTable(ed)->growToFit = false;
        theTable(ed)->rowH[0] = row0;
        theTable(ed)->syncRect();
        ed->beginTextEdit(id, 0, 1, 0);
        QTest::keyClicks(w.canvas(), QStringLiteral(" the quick brown fox jumps over the lazy dog and keeps on running through the field").repeated(3));
        QCOMPARE(theTable(ed)->rowH[1], row1);
        ed->endTextEdit();
    }

    // Dragging the line between two columns of a table moves it: the column on its left widens, and the table's width stays.
    void tableColumnBorderDragResizesTheColumns()
    {
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        tableOnSlide(w, 3, 3);
        const TableItem *t = theTable(ed);
        const QRectF r = t->rect;
        const double x = r.left() + t->colW[0];
        const QPoint a = w.canvas()->pageToView(QPointF(x, r.center().y())).toPoint(), b = w.canvas()->pageToView(QPointF(x + 40, r.center().y())).toPoint();
        const double before = theTable(ed)->colW[0], width = theTable(ed)->rect.width();
        QWidget *vp = w.canvas()->viewport();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, a);
        QTest::mouseMove(vp, a + QPoint(5, 0));
        QTest::mouseMove(vp, b);
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, b);
        QVERIFY(theTable(ed)->colW[0] > before + 20);
        QVERIFY(std::abs(theTable(ed)->rect.width() - width) < 0.01);
        ed->undo();
        QCOMPARE(theTable(ed)->colW[0], before);
    }

    // The Picture Format tab's Picture Styles gallery, Picture Border, and Picture Effects: a click gives the picture a style as one step (its frame and crop stay), the menus set
    // a border and an effect, and the picture keeps them when the presentation is saved and read again.
    void pictureStylesBorderAndEffectsAreSetFromTheTab()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        PictureItem *pic = pictureOnSlide(w, dir);
        QVERIFY(pic);
        const QString id = pic->id;
        const QRectF frame = pic->rect;
        w.ribbon()->buildAllTabs();
        auto *gallery = w.ribbon()->findChild<Gallery *>(QStringLiteral("pictureStyleGallery"));
        QVERIFY(gallery);
        const QVector<GalleryItem> items = gallery->items();
        QVERIFY(items.size() >= 20 && items.size() <= 28);
        for (const GalleryItem &item : items) QVERIFY2(!item.tip.isEmpty() && !item.icon.isNull(), qPrintable(item.id));
        const int snapshot = pictureStyleIndex(QStringLiteral("snapshot"));
        QVERIFY(snapshot > 0);
        const int steps = ed->undoStack()->count();
        gallery->activate(QString::number(snapshot));
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        auto picture = [&] { return static_cast<PictureItem *>(ed->doc()->item(id)); };
        QVERIFY(picture()->fx.shadow.on);
        QVERIFY(!picture()->stroke.isNone());
        QCOMPARE(picture()->rect, frame);
        ed->undo();
        QVERIFY(picture()->stroke.isNone() && !picture()->fx.shadow.on);
        ed->redo();
        // Picture Effects: a bevel and a reflection from the menu; each is a step.
        QMenu effects;
        fillPictureEffectsMenu(&effects, ed);
        for (const QString &want : {QStringLiteral("Bevel"), QStringLiteral("Reflection")})
            for (QAction *a : effects.actions())
                if (a->menu() && a->text() == want) {
                    const QList<QAction *> entries = a->menu()->actions();
                    QVERIFY(entries.size() > 2);
                    entries[2]->trigger();
                }
        QVERIFY(picture()->fx.bevel.type > 0);
        QVERIFY(picture()->fx.reflection.on);
        // The frame, the shadow, and the bevel are in the saved file.
        QString err;
        auto back = deck::importPresentation(deck::exportPresentation(*ed->doc(), &err), &err);
        QVERIFY2(back, qPrintable(err));
        const PictureItem *saved = nullptr;
        for (const ItemPtr &it : back->pages[0]->items)
            if (it->type() == ItemType::Picture) saved = static_cast<const PictureItem *>(it.get());
        QVERIFY(saved);
        // The shots of the gallery and the tab, for looking at (when the folder is named).
        if (const QString shots = qEnvironmentVariable("JO_PICSTYLES_SHOTS"); !shots.isEmpty()) {
            QDir().mkpath(shots);
            QFrame *popup = galleryPopup(items, QSize(60, 46), 6, {}, [](const QString &) {}, &w);
            popup->show();
            popup->grab().save(shots + QStringLiteral("/jeffdeck-picture-styles-gallery.png"));
            delete popup;
            w.resize(1440, 900);
            w.show();
            w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Picture Format")));
            w.grab().save(shots + QStringLiteral("/jeffdeck-picture-format-tab.png"));
        }
        QCOMPARE(saved->fx.bevel.type, picture()->fx.bevel.type);
        QVERIFY(saved->fx.reflection.on && saved->fx.shadow.on);
        QCOMPARE(saved->stroke.width, picture()->stroke.width);
    }

    // Change Picture puts a picture from a file in the frame, keeping the frame and the formatting, as one step; Reset Picture and Reset Picture & Size take the look off.
    void changePictureAndResetPictureFromTheTab()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        PictureItem *pic = pictureOnSlide(w, dir);
        QVERIFY(pic);
        const QString id = pic->id, old = pic->imageId;
        auto picture = [&] { return static_cast<PictureItem *>(ed->doc()->item(id)); };
        ed->beginChange(QStringLiteral("Dress"));
        pic->maskShape = QStringLiteral("ellipse");
        pic->fx.glow.on = true;
        pic->stroke = Stroke::line(ColorRef::rgb(Qt::blue), 4);
        ed->endChange();
        const QRectF frame = picture()->rect;
        QImage other(400, 200, QImage::Format_RGB32);
        other.fill(Qt::green);
        const QString path = dir.filePath(QStringLiteral("green.png"));
        QVERIFY(other.save(path));
        const int steps = ed->undoStack()->count();
        QVERIFY(w.changePictureFromFile(path));
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QVERIFY(picture()->imageId != old);
        QCOMPARE(picture()->rect, frame);
        QCOMPARE(picture()->maskShape, QStringLiteral("ellipse"));
        QVERIFY(picture()->fx.glow.on);
        QCOMPARE(picture()->stroke.width, 4.0);
        QVERIFY(!w.changePictureFromFile(dir.filePath(QStringLiteral("none.png"))));
        QVERIFY(command(w, "pic.reset"));
        QCOMPARE(picture()->maskShape, QStringLiteral("rect"));
        QVERIFY(!picture()->fx.any() && picture()->stroke.isNone());
        ed->undo();
        QVERIFY(picture()->fx.glow.on);
        QVERIFY(command(w, "pic.resetSize"));
        QCOMPARE(picture()->rect.size(), QSizeF(300, 150));   // the 400 by 200 pixels at 96 to the inch
        QVERIFY(!picture()->fx.any());
    }

    // Crop to Shape offers closed shapes only, and only those a presentation file has by name (a shape without one would be saved as a rectangle).
    void everyCropShapeIsSavedByItsName()
    {
        DeckWindow w;
        auto *button = w.ribbon()->findChild<GalleryButton *>(QStringLiteral("cropToShapeButton"));
        QVERIFY(button);
        const QVector<GalleryItem> items = button->items();
        QVERIFY(items.size() > 50);
        QStringList ids;
        for (const GalleryItem &item : items) {
            QVERIFY2(!office::presetForShape(item.id).isEmpty(), qPrintable(item.id));
            const ShapeDef *shape = shapeDef(item.id);
            QVERIFY2(shape && !shape->open, qPrintable(item.id));
            ids << item.id;
        }
        QVERIFY(ids.contains(QStringLiteral("ellipse")) && ids.contains(QStringLiteral("rect")) && ids.contains(QStringLiteral("roundRect")));
    }

    // A web address typed in a slide's text and followed by a space becomes a link.
    void aTypedWebAddressBecomesALinkInASlide()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        const QString title = ed->doc()->pages[0]->items.front()->id;
        ed->beginTextEdit(title);
        for (const QChar ch : QStringLiteral("Go to www.example.com now")) ed->typeText(QString(ch));
        QTextDocument *story = ed->doc()->storyDoc(static_cast<TextItem *>(ed->doc()->item(title))->storyId);
        QTextCursor c(story);
        c.setPosition(story->toPlainText().indexOf(QStringLiteral("www")) + 2);
        QVERIFY(c.charFormat().isAnchor());
        QCOMPARE(c.charFormat().anchorHref(), QStringLiteral("https://www.example.com"));
        c.setPosition(story->toPlainText().indexOf(QStringLiteral("now")) + 2);
        QVERIFY(!c.charFormat().isAnchor());
        ed->endTextEdit();
    }

    // Typing, or choosing another object, while a crop is going on is not part of the crop: the crop ends as a step of its own, then the other
    // thing is a step, and Undo takes back the last of them only.
    void editsDuringACropAreSeparateSteps()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        PictureItem *pic = pictureOnSlide(w, dir);
        QVERIFY(pic);
        const QString id = pic->id;
        const QString title = ed->doc()->pages[0]->items.front()->id;
        const QRectF frame = pic->rect;
        const int steps = ed->undoStack()->index();
        // Typing in a text box.
        ed->select(id);
        QVERIFY(command(w, "pic.crop"));
        ed->beginCropChange(QStringLiteral("Crop"));
        thePicture(ed)->rect.setRight(thePicture(ed)->rect.right() - 30);
        ed->endChange();
        ed->beginTextEdit(title);
        QVERIFY(ed->cropItem.isEmpty());
        ed->typeText(QStringLiteral("ZQ"));
        ed->flushTyping();
        QCOMPARE(ed->undoStack()->index(), steps + 2);
        QCOMPARE(ed->undoStack()->undoText(), QStringLiteral("Typing"));
        ed->endTextEdit();
        ed->undo();   // takes back the typing only
        QCOMPARE(thePicture(ed)->rect.width(), frame.width() - 30);
        QVERIFY(ed->doc()->storyDoc(static_cast<TextItem *>(ed->doc()->item(title))->storyId)->toPlainText().isEmpty());
        ed->undo();   // and then the crop
        QCOMPARE(thePicture(ed)->rect, frame);
        // Shift+click on another object.
        ed->select(id);
        QVERIFY(command(w, "pic.crop"));
        ed->beginCropChange(QStringLiteral("Crop"));
        thePicture(ed)->rect.setRight(thePicture(ed)->rect.right() - 30);
        ed->endChange();
        const int before = ed->undoStack()->index();
        ed->toggleSelect(title);
        QVERIFY(ed->cropItem.isEmpty());
        QCOMPARE(ed->undoStack()->index(), before + 1);
        QCOMPARE(thePicture(ed)->rect.width(), frame.width() - 30);
    }

    // The slides pane's moving a slide while a crop is going on is a step of its own, labeled for what it is, and the crop is a step before it.
    void aSlideMoveDuringACropIsItsOwnStep()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        PictureItem *pic = pictureOnSlide(w, dir);
        QVERIFY(pic);
        const QString id = pic->id;
        w.newSlide();
        ed->setCurrentPage(0);
        ed->select(id);
        QVERIFY(command(w, "pic.crop"));
        ed->beginCropChange(QStringLiteral("Crop"));
        thePicture(ed)->rect.setRight(thePicture(ed)->rect.right() - 30);
        ed->endChange();
        const int beforeMove = ed->undoStack()->index();
        ed->movePage(0, 1);
        QVERIFY(ed->cropItem.isEmpty());
        QCOMPARE(ed->undoStack()->index(), beforeMove + 2);
        QCOMPARE(ed->undoStack()->undoText(), QStringLiteral("Move Page"));
        ed->undo();
        QCOMPARE(ed->undoStack()->undoText(), QStringLiteral("Crop"));
    }

    // Going to another slide while cropping ends the crop on the slide it was made on: redone, it is on that slide with the picture selected.
    void aCropRedoesOnItsOwnSlide()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        w.newSlide();
        ed->setCurrentPage(0);
        PictureItem *pic = pictureOnSlide(w, dir);
        QVERIFY(pic);
        const QString id = pic->id;
        const QRectF frame = pic->rect;
        QVERIFY(command(w, "pic.crop"));
        ed->beginCropChange(QStringLiteral("Crop"));
        thePicture(ed)->rect.setRight(thePicture(ed)->rect.right() - 30);
        ed->endChange();
        ed->setCurrentPage(1);
        QVERIFY(ed->cropItem.isEmpty());
        ed->undo();
        QCOMPARE(ed->currentPage(), 0);
        QCOMPARE(thePicture(ed)->rect, frame);
        ed->redo();
        QCOMPARE(ed->currentPage(), 0);
        QCOMPARE(ed->selection(), QStringList{id});
        QCOMPARE(thePicture(ed)->rect.width(), frame.width() - 30);
    }

    // A crop still going on when the window closes (or saves) is a change: it is asked about, and what is written has it.
    void aCropInProgressIsAChangeToSave()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        PictureItem *pic = pictureOnSlide(w, dir);
        QVERIFY(pic);
        const double width = pic->rect.width();
        ed->markSaved();
        QVERIFY(!ed->isModified());
        QVERIFY(command(w, "pic.crop"));
        ed->beginCropChange(QStringLiteral("Crop"));
        thePicture(ed)->rect.setRight(thePicture(ed)->rect.right() - 30);
        ed->endChange();
        QVERIFY(ed->isModified());
        bool asked = false;
        QTimer::singleShot(0, &w, [&] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                asked = true;
                box->button(QMessageBox::Cancel)->click();
            }
        });
        w.show();
        QVERIFY(!w.close());   // asked, and told to keep the window
        QVERIFY(asked);
        QVERIFY(ed->cropItem.isEmpty());   // the crop is over, and kept
        QCOMPARE(thePicture(ed)->rect.width(), width - 30);
        QVERIFY(ed->isModified());
        // Saved in the middle of a crop, the file has the crop and the window is no longer modified.
        QVERIFY(command(w, "pic.crop"));
        ed->beginCropChange(QStringLiteral("Crop"));
        thePicture(ed)->rect.setRight(thePicture(ed)->rect.right() - 10);
        ed->endChange();
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("cropped.pptx"))));
        Settings::get().removeRecentFile(dir.filePath(QStringLiteral("cropped.pptx")));   // the file goes with the folder, and the list of recent ones doesn't keep it
        QVERIFY(!ed->isModified());
        QString err;
        auto back = deck::importPresentationFile(dir.filePath(QStringLiteral("cropped.pptx")), &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY(std::abs(firstPicture(*back)->rect.width() - (width - 40)) < 0.1);
    }

    // A style the file defines is the one a table is drawn and edited with, and is written back: a first column the file makes orange goes when
    // First Column is turned off, and the file's version of the style stays in the saved file.
    void tableStylesTheFileDefinesAreKeptAndUsed()
    {
        const QString id = QStringLiteral("{85BE263C-DBD7-4A20-BB59-AAB30ACAA65A}");   // a style this suite also has (Medium Style 3, Accent 2), but not like this
        const QString definition = QStringLiteral(
            "<a:tblStyleLst xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" def=\"%1\"><a:tblStyle styleId=\"%1\" styleName=\"The file's own\">"
            "<a:wholeTbl><a:tcTxStyle><a:fontRef idx=\"minor\"/><a:srgbClr val=\"000000\"/></a:tcTxStyle><a:tcStyle><a:tcBdr/><a:fill><a:solidFill><a:srgbClr val=\"FFEEDD\"/></a:solidFill></a:fill></a:tcStyle></a:wholeTbl>"
            "<a:firstCol><a:tcTxStyle b=\"on\"><a:fontRef idx=\"minor\"/><a:srgbClr val=\"000000\"/></a:tcTxStyle><a:tcStyle><a:tcBdr/><a:fill><a:solidFill><a:srgbClr val=\"FF8800\"/></a:solidFill></a:fill></a:tcStyle></a:firstCol>"
            "<a:firstRow><a:tcTxStyle b=\"on\"><a:fontRef idx=\"minor\"/><a:srgbClr val=\"FFFFFF\"/></a:tcTxStyle><a:tcStyle><a:tcBdr/><a:fill><a:solidFill><a:srgbClr val=\"112233\"/></a:solidFill></a:fill></a:tcStyle></a:firstRow>"
            "</a:tblStyle></a:tblStyleLst>").arg(id);
        // A file as the other program writes one: the cells say nothing of their own, and the style is defined in the file.
        QString err;
        std::unique_ptr<Document> d;
        {
            DeckWindow maker;
            tableOnSlide(maker, 3, 3);
            maker.applyTableStyle(id);
            d = deck::importPresentation(deck::exportPresentation(*maker.editor()->doc(), &err), &err);
            QVERIFY(d);
        }
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(deck::exportPresentation(*d, &err), zip, &err));
        QString slide = QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/slide1.xml")));
        slide.replace(QRegularExpression(QStringLiteral("<a:tcPr[^>]*>.*?</a:tcPr>")), QStringLiteral("<a:tcPr/>"));
        slide.replace(QStringLiteral("<a:tableStyleId>%1</a:tableStyleId>").arg(QStringLiteral("{85BE263C-DBD7-4A20-BB59-AAB30ACAA65A}")), QStringLiteral("<a:tableStyleId>%1</a:tableStyleId>").arg(id));
        if (!slide.contains(QStringLiteral("firstCol=\"1\""))) slide.replace(QStringLiteral("<a:tblPr "), QStringLiteral("<a:tblPr firstCol=\"1\" "));
        zip[QStringLiteral("ppt/slides/slide1.xml")] = slide.toUtf8();
        zip[QStringLiteral("ppt/tableStyles.xml")] = definition.toUtf8();
        ZipWriter z;
        for (auto it = zip.cbegin(); it != zip.cend(); ++it) z.add(it.key(), it.value(), true);
        const QByteArray file = z.finish();
        auto opened = deck::importPresentation(file, &err);
        QVERIFY2(opened, qPrintable(err));
        QCOMPARE(firstTable(*opened)->cell(1, 0).fill.color.rgbValue(), QColor(0xFF, 0x88, 0x00));   // the file's, read
        QCOMPARE(firstTable(*opened)->cell(1, 1).fill.color.rgbValue(), QColor(0xFF, 0xEE, 0xDD));
        // The window opens it, and First Column off makes the column what the file's style says the whole table is.
        DeckWindow w;
        Editor *ed = w.editor();
        ed->setDocument(std::move(opened));
        ed->select(theTable(ed)->id);
        QVERIFY(command(w, "tbl.optFirstCol"));
        QVERIFY(!theTable(ed)->firstCol);
        QCOMPARE(theTable(ed)->cell(1, 0).fill.color.rgbValue(), QColor(0xFF, 0xEE, 0xDD));
        QCOMPARE(theTable(ed)->cell(1, 1).fill.color.rgbValue(), QColor(0xFF, 0xEE, 0xDD));
        QCOMPARE(theTable(ed)->cell(0, 1).fill.color.rgbValue(), QColor(0x11, 0x22, 0x33));
        QVERIFY(command(w, "tbl.optFirstCol"));
        QCOMPARE(theTable(ed)->cell(1, 0).fill.color.rgbValue(), QColor(0xFF, 0x88, 0x00));
        // Saved, the file's definition goes back, and the file reads the same again.
        QMap<QString, QByteArray> out;
        QVERIFY(readZip(deck::exportPresentation(*ed->doc(), &err), out, &err));
        const QString styles = QString::fromUtf8(out.value(QStringLiteral("ppt/tableStyles.xml")));
        QVERIFY(styles.contains(QStringLiteral("FF8800")) && styles.contains(QStringLiteral("FFEEDD")) && styles.contains(id));
        QVERIFY(styles.contains(QStringLiteral("The file's own")));
        auto again = savedAndRead(*ed->doc(), false);
        QVERIFY(again);
        QCOMPARE(firstTable(*again)->cell(1, 0).fill.color.rgbValue(), QColor(0xFF, 0x88, 0x00));
        // A table of a presentation with no styles of its own is written as before: the default, and none defined.
        QVERIFY(readZip(deck::exportPresentation(*deck::newPresentation(), &err), out, &err));
        QVERIFY(!QString::fromUtf8(out.value(QStringLiteral("ppt/tableStyles.xml"))).contains(QStringLiteral("tblStyle ")));
    }

    // Every table command is one step that takes everything back: after Undo the document is what it was, and after Redo what it was after the
    // command (the table here has a style, merged cells, text, and a block of cells selected).
    void tableCommandsUndoAndRedoExactly()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 4, 4);
        const QString id = theTable(ed)->id;
        ed->selectCells(id, 0, 0, 1, 1);
        QVERIFY(command(w, "tbl.merge"));
        struct Case { const char *command; int r0, c0, r1, c1; };
        const Case cases[] = {{"tbl.insAbove", 2, 2, 2, 2}, {"tbl.insBelow", 3, 1, 3, 1}, {"tbl.insLeft", 2, 2, 2, 2}, {"tbl.insRight", 1, 3, 1, 3},
                              {"tbl.delRow", 3, 0, 3, 3}, {"tbl.delCol", 0, 3, 3, 3}, {"tbl.split", 0, 0, 0, 0}, {"tbl.merge", 2, 0, 3, 1},
                              {"tbl.distributeRows", 2, 2, 2, 2}, {"tbl.distributeCols", 2, 2, 2, 2}, {"border.all", 2, 2, 3, 3}, {"border.none", 2, 2, 3, 3},
                              {"tbl.alignMiddle", 2, 2, 3, 3}, {"tbl.direction", 2, 2, 3, 3}, {"tbl.marginWide", 2, 2, 3, 3}, {"tbl.optBanded", 2, 2, 2, 2},
                              {"tbl.optTotal", 2, 2, 2, 2}, {"tbl.optFirstCol", 2, 2, 2, 2}, {"tbl.optHeader", 2, 2, 2, 2}};
        for (const Case &c : cases) {
            if (QLatin1String(c.command).startsWith(QLatin1String("tbl.distribute"))) {   // made unequal first, as there is something to distribute
                ed->change(QStringLiteral("Size"), [&] {
                    theTable(ed)->colW[0] += 10;
                    theTable(ed)->rowH[0] += 10;
                    theTable(ed)->syncRect();
                });
            }
            ed->selectCells(id, c.r0, c.c0, c.r1, c.c1);
            const QByteArray before = documentJson(ed);
            const int steps = ed->undoStack()->index();
            QVERIFY(command(w, c.command));
            QVERIFY2(ed->undoStack()->index() == steps + 1, c.command);
            const QByteArray after = documentJson(ed);
            QVERIFY2(after != before, c.command);
            ed->undo();
            QVERIFY2(documentJson(ed) == before, c.command);
            ed->redo();
            QVERIFY2(documentJson(ed) == after, c.command);
        }
        w.applyTableStyle(QStringLiteral("{E8034E78-7F5D-4C2E-B375-FC64B27BC917}"));
        const QByteArray styled = documentJson(ed);
        ed->undo();
        QVERIFY(documentJson(ed) != styled);
        ed->redo();
        QVERIFY(documentJson(ed) == styled);
    }

    // A table a file damages (spans far larger than the table, every flag on) is read, styled, and edited without harm: the
    // spans stop at the table's edge, and no command reaches past a row or a column.
    void hostileTablesAreHeldToTheirGrid()
    {
        DeckWindow maker;
        tableOnSlide(maker, 3, 3);
        QString err;
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(deck::exportPresentation(*maker.editor()->doc(), &err), zip, &err));
        QString slide = QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/slide1.xml")));
        slide.replace(QRegularExpression(QStringLiteral("<a:tc>")), QStringLiteral("<a:tc gridSpan=\"1000000000\" rowSpan=\"2000000000\">"));
        slide.replace(QStringLiteral("<a:tblPr "), QStringLiteral("<a:tblPr lastRow=\"1\" firstCol=\"1\" lastCol=\"1\" bandCol=\"1\" "));
        zip[QStringLiteral("ppt/slides/slide1.xml")] = slide.toUtf8();
        ZipWriter z;
        for (auto it = zip.cbegin(); it != zip.cend(); ++it) z.add(it.key(), it.value(), true);
        auto d = deck::importPresentation(z.finish(), &err);
        QVERIFY2(d, qPrintable(err));
        const TableItem *read = firstTable(*d);
        QVERIFY(read);
        for (int r = 0; r < read->rows; ++r)
            for (int c = 0; c < read->cols; ++c) {
                QVERIFY(r + read->cell(r, c).rowSpan <= read->rows);
                QVERIFY(c + read->cell(r, c).colSpan <= read->cols);
            }
        DeckWindow w;
        Editor *ed = w.editor();
        ed->setDocument(std::move(d));
        ed->select(theTable(ed)->id);
        w.applyTableStyle(QStringLiteral("{9D7B26C5-4107-4FEC-AEDC-1716B250A1EF}"));
        for (const char *name : {"tbl.optBanded", "tbl.optTotal", "tbl.insBelow", "tbl.insRight", "tbl.split", "tbl.distributeRows", "border.all"}) {
            ed->select(theTable(ed)->id);
            QVERIFY(command(w, name));
        }
        QVERIFY(theTable(ed)->rows >= 3 && theTable(ed)->cols >= 3);
        QVERIFY(!savedSlideXml(*ed->doc()).isEmpty());
        auto saved = savedAndRead(*ed->doc(), true);
        QVERIFY(saved);
    }

    // A crop of a picture that is turned and flipped keeps the picture where it is on the slide, and is saved with its turn and flips; a picture
    // that is fitted (room round it, a negative a:srcRect) is saved and read back the same.
    void pictureCropOfATurnedPictureAndANegativeSrcRect()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        PictureItem *pic = pictureOnSlide(w, dir);
        QVERIFY(pic);
        ed->beginChange(QStringLiteral("Turn"));
        pic->rotation = 30;
        pic->flipH = true;
        ed->endChange();
        const QPointF whereTheTopLeftIs = thePicture(ed)->transform().map(thePicture(ed)->imgRect.topLeft());
        const QPointF whereTheBottomRightIs = thePicture(ed)->transform().map(thePicture(ed)->imgRect.bottomRight());
        QVERIFY(command(w, "pic.aspect.1x1"));
        QCOMPARE(thePicture(ed)->rect.size(), QSizeF(75, 75));
        QVERIFY((thePicture(ed)->transform().map(thePicture(ed)->imgRect.topLeft()) - whereTheTopLeftIs).manhattanLength() < 0.001);
        QVERIFY((thePicture(ed)->transform().map(thePicture(ed)->imgRect.bottomRight()) - whereTheBottomRightIs).manhattanLength() < 0.001);
        QString slide = savedSlideXml(*ed->doc());
        QVERIFY(slide.contains(QStringLiteral("rot=\"1800000\"")));
        QVERIFY(slide.contains(QStringLiteral("flipH=\"1\"")));
        QVERIFY(slide.contains(QStringLiteral("<a:srcRect")));
        auto back = savedAndRead(*ed->doc(), false);
        QVERIFY(back);
        const PictureItem *p = firstPicture(*back);
        QVERIFY(p);
        QVERIFY(p->flipH);
        QVERIFY(std::abs(p->rotation - 30) < 0.01);
        QVERIFY((p->transform().map(p->imgRect.topLeft()) - whereTheTopLeftIs).manhattanLength() < 0.05);
        QVERIFY((p->transform().map(p->imgRect.bottomRight()) - whereTheBottomRightIs).manhattanLength() < 0.05);
        // Fit: a picture 150 by 75 in a frame 100 by 100 has room above and below, which the file says with negative cuts.
        ed->beginChange(QStringLiteral("Frame"));
        thePicture(ed)->rotation = 0;
        thePicture(ed)->flipH = false;
        thePicture(ed)->rect = QRectF(thePicture(ed)->rect.topLeft(), QSizeF(100, 100));
        thePicture(ed)->imgRect = QRectF(0, 0, 100, 100);
        ed->endChange();
        QVERIFY(command(w, "pic.fit"));
        const QRectF fitted = thePicture(ed)->imgRect;
        QCOMPARE(fitted.size(), QSizeF(100, 50));
        slide = savedSlideXml(*ed->doc());
        QVERIFY(slide.contains(QStringLiteral("t=\"-50000\"")) && slide.contains(QStringLiteral("b=\"-50000\"")));   // each is half the height of the picture
        for (bool odp : {false, true}) {
            back = savedAndRead(*ed->doc(), odp);
            QVERIFY(back);
            p = firstPicture(*back);
            QVERIFY(p);
            QVERIFY2(std::abs(p->imgRect.height() - fitted.height()) < 0.5 && std::abs(p->imgRect.width() - fitted.width()) < 0.5, odp ? "odp" : "pptx");
            QVERIFY2(std::abs(p->imgRect.top() - fitted.top()) < 0.5, odp ? "odp" : "pptx");
        }
    }

    // A style is given to every cell, the ones a merged cell covers too: what a split uncovers is as the style has it, whether the style was
    // chosen, or a row came, while the cells were merged.
    void aStyleReachesTheCellsAMergeCovers()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 4, 4);
        const QString id = theTable(ed)->id;
        auto allAsTheStyleHasThem = [&](const char *what) {
            office::TableStyleEffect fx;
            if (!office::tableStyleEffect(theTable(ed)->format, *theTable(ed), tableThemeOf(*ed->doc()), &fx)) return false;
            for (int r = 0; r < theTable(ed)->rows; ++r)
                for (int c = 0; c < theTable(ed)->cols; ++c)
                    if (!(theTable(ed)->cell(r, c).fill == fx.fill[size_t(r) * theTable(ed)->cols + c])) {
                        qWarning("%s: cell %d,%d", what, r, c);
                        return false;
                    }
            return true;
        };
        ed->selectCells(id, 0, 0, 1, 1);
        QVERIFY(command(w, "tbl.merge"));
        w.applyTableStyle(QStringLiteral("{E8034E78-7F5D-4C2E-B375-FC64B27BC917}"));   // Dark Style 1
        ed->selectCells(id, 0, 0, 0, 0);
        QVERIFY(command(w, "tbl.split"));
        QVERIFY(allAsTheStyleHasThem("chosen while merged"));
        // A row that comes while cells are merged, and an option turned off.
        ed->selectCells(id, 2, 2, 3, 3);
        QVERIFY(command(w, "tbl.merge"));
        ed->selectCells(id, 0, 0, 0, 0);
        QVERIFY(command(w, "tbl.insAbove"));
        ed->select(id);
        QVERIFY(command(w, "tbl.optBanded"));
        ed->selectCells(id, 3, 2, 3, 2);
        QVERIFY(command(w, "tbl.split"));
        QVERIFY(allAsTheStyleHasThem("row and option while merged"));
    }

    // Every style in the gallery is one the reader and the tab know: Light, Medium, and Dark, plain and in the six accent colors, with the
    // theme's colors in them.
    void tableStylesAreDrawnFromTheTheme()
    {
        const QVector<office::TableStyleInfo> &styles = office::tableStyleList();
        QVERIFY(styles.size() >= 60);
        QSet<QString> ids;
        office::Theme theme;
        for (int i = 0; i < office::Theme::ColorCount; ++i) theme.colors[i] = QColor::fromHsv(i * 30, 200, 200);
        TableItem t;
        t.rows = 4;
        t.cols = 3;
        t.header = t.banded = true;
        for (const auto &s : styles) {
            QVERIFY2(!ids.contains(s.id), qPrintable(s.id));
            ids.insert(s.id);
            QVERIFY2(!office::tableStyleXml(s.id).isEmpty(), qPrintable(s.name));
            office::TableStyleEffect fx;
            QVERIFY2(office::tableStyleEffect(s.id, t, theme, &fx), qPrintable(s.name));
            QCOMPARE(int(fx.fill.size()), 12);
        }
        // Medium Style 2 - Accent 3 has the third accent in its header row and tints of it in the bands.
        office::TableStyleEffect fx;
        QVERIFY(office::tableStyleEffect(QStringLiteral("{F5AB1C69-6EDB-4FF4-983F-18BD219EF322}"), t, theme, &fx));
        QCOMPARE(fx.fill[0].color.rgbValue().rgb(), theme.colors[office::Theme::Accent3].rgb());
        QVERIFY(fx.fill[3].color.rgbValue().rgb() != theme.colors[office::Theme::Accent3].rgb());   // a band
        QVERIFY(!(fx.fill[3] == fx.fill[6]));
        QVERIFY(!office::tableStyleEffect(QStringLiteral("{11111111-2222-3333-4444-555555555555}"), t, theme, &fx));
    }

private:
    // A red picture 200 by 100, put on the slide of a window.
    static PictureItem *pictureOnSlide(DeckWindow &w, const QTemporaryDir &dir)
    {
        QImage image(200, 100, QImage::Format_RGB32);
        image.fill(Qt::red);
        const QString path = dir.filePath(QStringLiteral("red.png"));
        if (!image.save(path) || !w.insertPicture(path)) return nullptr;
        return thePicture(w.editor());
    }

    // The bottom edge and the right edge of what a slide draws in a column and a row through the middle of the table (the lowest and the rightmost pixel that is not the
    // slide's white), in slide points: the table as it is painted.
    static QSizeF paintedExtent(DeckWindow &w, const TableItem &t)
    {
        LayoutCache cache;
        const int width = 960;
        const QImage shot = deck::slideImage(*w.editor()->doc(), &cache, 0, width);
        const double k = width / w.editor()->doc()->pageSize().width();
        const int cx = int(t.rect.center().x() * k), cy = int(t.rect.center().y() * k);
        int bottom = 0, right = 0;
        for (int y = 0; y < shot.height(); ++y)
            if (QColor(shot.pixel(cx, y)) != QColor(Qt::white)) bottom = y;
        for (int x = 0; x < shot.width(); ++x)
            if (QColor(shot.pixel(x, cy)) != QColor(Qt::white)) right = x;
        return QSizeF((right + 1) / k, (bottom + 1) / k);
    }

private Q_SLOTS:
    // Table Layout > Table Size: Height and Width resize the whole table, the rows and columns in proportion, as one step that undoes; what is painted follows.
    void tableSizeBoxesResizeTheWholeTable()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 3, 3);
        const TableItem before = *theTable(ed);
        auto *height = w.ribbon()->findChild<MeasureSpin *>(QStringLiteral("tableHeight"));
        auto *width = w.ribbon()->findChild<MeasureSpin *>(QStringLiteral("tableWidth"));
        QVERIFY(height && width);
        QVERIFY(std::abs(height->value() - before.rect.height()) < 0.5 && std::abs(width->value() - before.rect.width()) < 0.5);
        const QSizeF paintedBefore = paintedExtent(w, before);
        QVERIFY2(std::abs(paintedBefore.height() - before.rect.bottom()) < 3 && std::abs(paintedBefore.width() - before.rect.right()) < 3, qPrintable(QString::number(paintedBefore.height())));

        const int steps = ed->undoStack()->count();
        const double wanted = before.rect.height() * 1.5;
        height->setValue(wanted);
        const TableItem *t = theTable(ed);
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QVERIFY(std::abs(t->rect.height() - wanted) < 0.01);
        QCOMPARE(t->rect.width(), before.rect.width());
        for (int r = 0; r < t->rows; ++r) QVERIFY(std::abs(t->rowH[r] - before.rowH[r] * 1.5) < 0.01);
        for (int c = 0; c < t->cols; ++c) QCOMPARE(t->colW[c], before.colW[c]);
        QCOMPARE(t->rect.topLeft(), before.rect.topLeft());
        // What is painted: the table is that much taller (a row's height is what its text needs at least, so the rows are at least what was asked).
        const QSizeF paintedAfter = paintedExtent(w, *t);
        QVERIFY2(std::abs(paintedAfter.height() - t->rect.bottom()) < 3 && paintedAfter.height() > paintedBefore.height(), qPrintable(QString::number(paintedAfter.height())));
        QVERIFY(std::abs(paintedAfter.width() - paintedBefore.width()) < 3);
        QVERIFY(std::abs(height->value() - t->rect.height()) < 0.5);

        // The width, typed.
        width->setValue(before.rect.width() * 0.5);
        QCOMPARE(ed->undoStack()->count(), steps + 2);
        QVERIFY(std::abs(theTable(ed)->rect.width() - before.rect.width() * 0.5) < 0.01);
        for (int c = 0; c < theTable(ed)->cols; ++c) QVERIFY(std::abs(theTable(ed)->colW[c] - before.colW[c] * 0.5) < 0.01);
        QVERIFY(std::abs(paintedExtent(w, *theTable(ed)).width() - theTable(ed)->rect.right()) < 3);

        // Each is one step of Undo.
        ed->undoStack()->undo();
        QVERIFY(std::abs(theTable(ed)->rect.width() - before.rect.width()) < 0.01);
        QVERIFY(std::abs(theTable(ed)->rect.height() - wanted) < 0.01);
        ed->undoStack()->undo();
        QCOMPARE(theTable(ed)->rect, before.rect);
        QCOMPARE(theTable(ed)->rowH, before.rowH);
        QCOMPARE(theTable(ed)->colW, before.colW);
        QCOMPARE(ed->undoStack()->count(), steps + 2);
    }

    // Lock Aspect Ratio: with it on a typed height changes the width in proportion (every row and column by the same part), and it is kept in the file.
    void tableLockAspectRatioKeepsTheProportions()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 3, 3);
        const TableItem before = *theTable(ed);
        auto *height = w.ribbon()->findChild<MeasureSpin *>(QStringLiteral("tableHeight"));
        auto *width = w.ribbon()->findChild<MeasureSpin *>(QStringLiteral("tableWidth"));
        auto *lock = w.ribbon()->findChild<QCheckBox *>(QStringLiteral("tableLockAspect"));
        QVERIFY(height && width && lock);
        QVERIFY(!lock->isChecked());
        const int steps = ed->undoStack()->count();
        lock->click();
        QVERIFY(theTable(ed)->lockSize);
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        // Every number below is measured in this run: the least a row can be is what its text needs on this machine, so a height typed may stop short of what was typed.
        const double ratio = before.rect.width() / before.rect.height();
        const double k = 0.95;
        height->setValue(before.rect.height() * k);
        const TableItem *t = theTable(ed);
        QCOMPARE(ed->undoStack()->count(), steps + 2);
        QVERIFY(std::abs(t->rect.width() / t->rect.height() - ratio) < ratio * 0.002);
        QVERIFY(t->rect.height() <= before.rect.height() && t->rect.width() <= before.rect.width());
        double sum = 0;
        for (int r = 0; r < t->rows; ++r) sum += t->rowH[r];
        QVERIFY(std::abs(sum - t->rect.height()) < 0.01);
        sum = 0;
        for (int c = 0; c < t->cols; ++c) sum += t->colW[c];
        QVERIFY(std::abs(sum - t->rect.width()) < 0.01);
        QVERIFY(std::abs(width->value() - t->rect.width()) < 0.5);
        const QSizeF painted = paintedExtent(w, *t);
        const double pixel = 3.0;   // (a few pixels of the slide's picture: the edge lines)
        QVERIFY2(std::abs(painted.width() - t->rect.right()) < pixel && std::abs(painted.height() - t->rect.bottom()) < pixel, qPrintable(QString::number(painted.width())));
        // A height far below what the words need stops at the least the table can be, and the width follows the height that was reached, so the proportions hold.
        height->setValue(before.rect.height() * 0.05);
        QCOMPARE(ed->undoStack()->count(), steps + 3);
        t = theTable(ed);
        QVERIFY2(t->rect.height() > before.rect.height() * 0.05 + 0.01, "the words stop the height");
        QVERIFY2(std::abs(t->rect.width() / t->rect.height() - ratio) < ratio * 0.002, qPrintable(QString::number(t->rect.width() / t->rect.height()) + QLatin1Char(' ') + QString::number(ratio)));
        // The lock is saved and read back.
        const QString path = dir.filePath(QStringLiteral("locked.pptx"));
        w.setSavePathChooser([&](const QString &, const QString &) { return path; });
        QVERIFY(w.save());
        DeckWindow again;
        QVERIFY(again.openFile(path));
        TableItem *back = nullptr;
        for (const ItemPtr &it : again.editor()->doc()->pages[0]->items)
            if (it->type() == ItemType::Table) back = static_cast<TableItem *>(it.get());
        QVERIFY(back && back->lockSize);
        // And with it off again, a typed width changes only the width.
        lock->click();
        QVERIFY(!theTable(ed)->lockSize);
        const double tall = theTable(ed)->rect.height();
        width->setValue(theTable(ed)->rect.width() * 0.8);
        QCOMPARE(theTable(ed)->rect.height(), tall);
    }

    // A number typed in Table Size that changes nothing (the table is already as small, or as large, as it can be) is no step of Undo.
    void tableSizeThatChangesNothingAddsNoUndoStep()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        tableOnSlide(w, 3, 3);
        auto *height = w.ribbon()->findChild<MeasureSpin *>(QStringLiteral("tableHeight"));
        auto *width = w.ribbon()->findChild<MeasureSpin *>(QStringLiteral("tableWidth"));
        QVERIFY(height && width);
        // Smallest first: a height of 1 point is brought up to what the words need, and so is one of 0.5.
        height->setValue(1);
        const int small = ed->undoStack()->count();
        const TableItem least = *theTable(ed);
        height->setValue(0.5);
        QCOMPARE(ed->undoStack()->count(), small);
        QCOMPARE(theTable(ed)->rect, least.rect);
        QCOMPARE(theTable(ed)->rowH, least.rowH);
        // Largest: two numbers that are both past the most a table can be.
        width->setValue(100000);
        height->setValue(100000);
        const int large = ed->undoStack()->count();
        const TableItem most = *theTable(ed);
        width->setValue(99999);
        height->setValue(99999);
        QCOMPARE(ed->undoStack()->count(), large);
        QCOMPARE(theTable(ed)->rect, most.rect);
        QCOMPARE(theTable(ed)->colW, most.colW);
        // A number that does change something is still a step.
        width->setValue(most.rect.width() / 2);
        QCOMPARE(ed->undoStack()->count(), large + 1);
    }

    // Lock Aspect Ratio is kept in an .odp: the format has no place of its own for it, so it is in an attribute of ours.
    void tableLockAspectRatioIsKeptInAnOdp()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("locked.odp"));
        {
            DeckWindow w;
            tableOnSlide(w, 2, 2);
            auto *lock = w.ribbon()->findChild<QCheckBox *>(QStringLiteral("tableLockAspect"));
            QVERIFY(lock);
            lock->click();
            QVERIFY(theTable(w.editor())->lockSize);
            w.setSavePathChooser([&](const QString &, const QString &) { return path; });
            QVERIFY(w.save());
        }
        DeckWindow again;
        QVERIFY(again.openFile(path));
        const TableItem *back = theTable(again.editor());
        QVERIFY(back);
        QVERIFY2(back->lockSize, "the lock was lost in the .odp");
        // One that was never locked comes back unlocked.
        const QString plain = dir.filePath(QStringLiteral("plain.odp"));
        {
            DeckWindow w;
            tableOnSlide(w, 2, 2);
            w.setSavePathChooser([&](const QString &, const QString &) { return plain; });
            QVERIFY(w.save());
        }
        DeckWindow other;
        QVERIFY(other.openFile(plain));
        QVERIFY(theTable(other.editor()) && !theTable(other.editor())->lockSize);
    }

    // Table Layout > Arrange: Bring Forward, Send Backward, Selection Pane, and Align are on the tab, and a selected table obeys them.
    void tableArrangeButtonsActOnTheSelectedTable()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        auto tableIds = [&] {
            QStringList ids;
            for (const ItemPtr &it : ed->doc()->pages[0]->items)
                if (it->type() == ItemType::Table) ids << it->id;
            return ids;
        };
        tableOnSlide(w, 2, 2);
        const QString first = tableIds().value(0);
        w.insertTable(2, 2);
        const QString second = tableIds().value(1);
        ed->select(second);
        QVERIFY(first != second);
        auto order = [&] {
            QStringList ids;
            for (const ItemPtr &it : ed->doc()->pages[0]->items) ids << it->id;
            return ids;
        };
        QCOMPARE(order().indexOf(first) < order().indexOf(second), true);
        // The buttons of the tab are the commands'.
        QStringList found;
        for (const QToolButton *b : w.ribbon()->tab(QStringLiteral("Table Layout"))->findChildren<QToolButton *>())
            if (b->defaultAction()) found << b->defaultAction()->objectName();
        for (const QString &id : {QStringLiteral("arr.forward"), QStringLiteral("arr.backward"), QStringLiteral("arr.selectionPane")}) {
            QVERIFY2(found.contains(id), qPrintable(id));
            QTRY_VERIFY2(w.act(id)->isEnabled(), qPrintable(id));
        }
        bool align = false;
        for (const QToolButton *b : w.ribbon()->tab(QStringLiteral("Table Layout"))->findChildren<QToolButton *>()) align = align || (b->text() == QLatin1String("Align") && b->menu());
        QVERIFY(align);
        // Send Backward on the upper table, then Bring Forward again.
        const int steps = ed->undoStack()->count();
        ed->select(second);
        QVERIFY(command(w, "arr.backward"));
        QCOMPARE(order().indexOf(second) < order().indexOf(first), true);
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QVERIFY(command(w, "arr.forward"));
        QCOMPARE(order().indexOf(first) < order().indexOf(second), true);
        // Align: Align Left puts the selected table's left edge on the slide's.
        QVERIFY(command(w, "arr.alignToSlide"));
        ed->select(second);
        QVERIFY(ed->doc()->item(second)->rect.left() > 1);
        QVERIFY(command(w, "arr.alignLeft"));
        QCOMPARE(ed->doc()->item(second)->rect.left(), 0.0);
    }

    // A table's own effect (a shadow on its frame) and a cell's bevel are not drawn, and a file that holds them keeps them: they are in the slide again after an open
    // and a save, in the table and the cell they were on.
    void tableEffectsAndCellBevelsOfAPptxAreKeptOnSave()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Parts p = samplePptx();
        const QString frame = QStringLiteral(
            "<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=\"40\" name=\"Table 40\"/><p:cNvGraphicFramePr><a:graphicFrameLocks noGrp=\"1\"/></p:cNvGraphicFramePr><p:nvPr/></p:nvGraphicFramePr>"
            "<p:xfrm><a:off x=\"914400\" y=\"1828800\"/><a:ext cx=\"3657600\" cy=\"741680\"/></p:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/table\">"
            "<a:tbl><a:tblPr firstRow=\"1\"><a:effectLst><a:outerShdw blurRad=\"63500\" dist=\"38100\" dir=\"2700000\" algn=\"tl\"><a:srgbClr val=\"123456\"><a:alpha val=\"40000\"/></a:srgbClr></a:outerShdw></a:effectLst></a:tblPr>"
            "<a:tblGrid><a:gridCol w=\"1828800\"/><a:gridCol w=\"1828800\"/></a:tblGrid>"
            "<a:tr h=\"370840\"><a:tc><a:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>One</a:t></a:r></a:p></a:txBody><a:tcPr><a:cell3D prstMaterial=\"plastic\"><a:bevel w=\"76200\" h=\"76200\" prst=\"circle\"/></a:cell3D></a:tcPr></a:tc>"
            "<a:tc><a:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>Two</a:t></a:r></a:p></a:txBody><a:tcPr/></a:tc></a:tr>"
            "<a:tr h=\"370840\"><a:tc><a:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>Three</a:t></a:r></a:p></a:txBody><a:tcPr/></a:tc>"
            "<a:tc><a:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>Four</a:t></a:r></a:p></a:txBody><a:tcPr/></a:tc></a:tr></a:tbl></a:graphicData></a:graphic></p:graphicFrame>");
        QString slide = QString::fromUtf8(p.data[QStringLiteral("/ppt/slides/slide1.xml")].xml);
        QVERIFY(slide.contains(QStringLiteral("</p:spTree>")));
        slide.replace(QStringLiteral("</p:spTree>"), frame + QStringLiteral("</p:spTree>"));
        p.data[QStringLiteral("/ppt/slides/slide1.xml")].xml = slide.toUtf8();
        const QString in = dir.filePath(QStringLiteral("effects.pptx")), &out = in;   // (Save writes the file that was opened)
        {
            QFile f(in);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(pack(p));
        }
        {
            DeckWindow w;
            QVERIFY(w.openFile(in));
            w.editor()->markUnsaved();
            QVERIFY(w.save());
        }
        office::Package pkg;
        QVERIFY(pkg.readFile(out));
        QString xml;
        for (const QString &name : pkg.partNames())
            if (name.startsWith(QLatin1String("/ppt/slides/slide"))) xml += QString::fromUtf8(pkg.part(name));
        QVERIFY(xml.contains(QStringLiteral("One")));   // (the table is there)
        QVERIFY2(xml.contains(QStringLiteral("outerShdw")) && xml.contains(QStringLiteral("123456")), "the table's shadow was lost");
        QVERIFY2(xml.contains(QStringLiteral("cell3D")) && xml.contains(QStringLiteral("circle")), "the cell's bevel was lost");
    }

    // The bytes of a presentation with one table whose properties (a:tblPr) hold `pr`.
    static QByteArray pptxWithTableProperties(const QString &pr)
    {
        Parts p = samplePptx();
        const QString frame = QStringLiteral(
                                  "<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=\"40\" name=\"Table 40\"/><p:cNvGraphicFramePr><a:graphicFrameLocks noGrp=\"1\"/></p:cNvGraphicFramePr><p:nvPr/></p:nvGraphicFramePr>"
                                  "<p:xfrm><a:off x=\"914400\" y=\"1828800\"/><a:ext cx=\"1828800\" cy=\"370840\"/></p:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/table\">"
                                  "<a:tbl><a:tblPr firstRow=\"1\">%1</a:tblPr><a:tblGrid><a:gridCol w=\"1828800\"/></a:tblGrid>"
                                  "<a:tr h=\"370840\"><a:tc><a:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>One</a:t></a:r></a:p></a:txBody><a:tcPr/></a:tc></a:tr></a:tbl></a:graphicData></a:graphic></p:graphicFrame>")
                                  .arg(pr);
        QString slide = QString::fromUtf8(p.data[QStringLiteral("/ppt/slides/slide1.xml")].xml);
        slide.replace(QStringLiteral("</p:spTree>"), frame + QStringLiteral("</p:spTree>"));
        p.data[QStringLiteral("/ppt/slides/slide1.xml")].xml = slide.toUtf8();
        return pack(p);
    }

    // The slide of a presentation with one table whose properties (a:tblPr) hold `pr`.
    static std::unique_ptr<Document> deckWithTableProperties(const QString &pr, QString *err = nullptr)
    {
        QString local;
        return deck::importPresentation(pptxWithTableProperties(pr), err ? err : &local);
    }

    // A table's shadow in a .pptx is the shadow shapes have (color, transparency, blur, distance, angle), and saving writes it back, so that
    // a file read again has the same one; a reflection beside it is the shared reflection and is written after the shadow, as the file had it.
    void tableShadowOfAPptxIsTheSharedShadowAndRoundTrips()
    {
        auto d = deckWithTableProperties(QStringLiteral(
            "<a:effectLst><a:outerShdw blurRad=\"63500\" dist=\"38100\" dir=\"2700000\" algn=\"ctr\" rotWithShape=\"0\"><a:srgbClr val=\"123456\"><a:alpha val=\"40000\"/></a:srgbClr></a:outerShdw>"
            "<a:reflection blurRad=\"6350\" stA=\"50000\" endA=\"300\" endPos=\"35000\" dist=\"0\" dir=\"5400000\" sy=\"-100000\" algn=\"bl\" rotWithShape=\"0\"/></a:effectLst>"));
        QVERIFY(d);
        const TableItem *t = firstTable(*d);
        QVERIFY(t);
        auto check = [&](const TableItem *x) {
            QVERIFY(x->fx.shadow.on);
            QVERIFY(!x->fx.shadow.inner);
            QCOMPARE(x->fx.shadow.color.resolve(d->colors), QColor(0x12, 0x34, 0x56));
            QVERIFY(std::abs(x->fx.shadow.transparency - 0.6) < 0.01);
            QVERIFY(std::abs(x->fx.shadow.blur - 5) < 0.01);
            QVERIFY(std::abs(x->fx.shadow.distance - 3) < 0.01);
            QVERIFY(std::abs(x->fx.shadow.angle - 45) < 0.01);
            QCOMPARE(x->fx.shadow.size, 100.0);
            QVERIFY(x->fx.reflection.on);
            QVERIFY(!x->keptEffects.contains(QStringLiteral("reflection")));
            QVERIFY(!x->keptEffects.contains(QStringLiteral("outerShdw")));
        };
        check(t);
        auto back = savedAndRead(*d, false);
        QVERIFY(back);
        const TableItem *bt = firstTable(*back);
        QVERIFY(bt);
        d = std::move(back);
        check(bt);
        const QString slide = savedSlideXml(*d);
        QCOMPARE(slide.count(QStringLiteral("<a:outerShdw")), 1);
        QCOMPARE(slide.count(QStringLiteral("<a:reflection")), 1);
        QVERIFY(slide.indexOf(QStringLiteral("<a:outerShdw")) < slide.indexOf(QStringLiteral("<a:reflection")));   // (the standard's order)
        QVERIFY(slide.contains(QStringLiteral("endA=\"300\"")));   // (as the file had it: the value is written with none)
        // The native format keeps it too.
        TableItem copy;
        copy.fromJson(bt->toJson());
        QVERIFY(copy.fx.shadow.on);
        QVERIFY(std::abs(copy.fx.shadow.blur - 5) < 0.01);
        QVERIFY(copy.fx.reflection.on);
        QCOMPARE(copy.keptHeld, bt->keptHeld);
    }

    // An inner shadow, and a shadow of another size, come back as they were.
    void tableInnerAndSizedShadowsRoundTrip()
    {
        auto d = deckWithTableProperties(QStringLiteral("<a:effectLst><a:innerShdw blurRad=\"127000\" dist=\"50800\" dir=\"5400000\"><a:schemeClr val=\"accent2\"/></a:innerShdw></a:effectLst>"));
        QVERIFY(d);
        const TableItem *t = firstTable(*d);
        QVERIFY(t && t->fx.shadow.on && t->fx.shadow.inner);
        auto back = savedAndRead(*d, false);
        QVERIFY(back);
        const TableItem *bt = firstTable(*back);
        QVERIFY(bt && bt->fx.shadow.on && bt->fx.shadow.inner);
        QVERIFY(std::abs(bt->fx.shadow.blur - 10) < 0.01);
        QVERIFY(std::abs(bt->fx.shadow.distance - 4) < 0.01);
        QVERIFY(std::abs(bt->fx.shadow.angle - 90) < 0.01);
        QCOMPARE(bt->fx.shadow.color.resolve(back->colors), t->fx.shadow.color.resolve(d->colors));
        auto sized = deckWithTableProperties(QStringLiteral("<a:effectLst><a:outerShdw blurRad=\"0\" dist=\"0\" sx=\"150000\" sy=\"150000\" algn=\"ctr\"><a:srgbClr val=\"000000\"/></a:outerShdw></a:effectLst>"));
        QVERIFY(sized);
        auto sizedBack = savedAndRead(*sized, false);
        QVERIFY(sizedBack);
        QVERIFY(firstTable(*sizedBack)->fx.shadow.on);
        QCOMPARE(firstTable(*sizedBack)->fx.shadow.size, 150.0);
    }

    // A shadow the shared value cannot hold (a preset shadow, a skewed one, one beside another, and an effect graph) stays kept as the file had it, and is written back;
    // the table has no shadow of its own then.
    void tableShadowsTheSharedValueCannotHoldStayKept()
    {
        const QStringList lists = {
            QStringLiteral("<a:effectLst><a:prstShdw prst=\"shdw5\" dist=\"38100\" dir=\"2700000\"><a:srgbClr val=\"123456\"/></a:prstShdw></a:effectLst>"),
            QStringLiteral("<a:effectLst><a:outerShdw blurRad=\"63500\" dist=\"38100\" dir=\"2700000\" kx=\"100000\"><a:srgbClr val=\"123456\"/></a:outerShdw></a:effectLst>"),
            QStringLiteral("<a:effectLst><a:outerShdw blurRad=\"63500\"><a:srgbClr val=\"123456\"/></a:outerShdw><a:innerShdw blurRad=\"63500\"><a:srgbClr val=\"654321\"/></a:innerShdw></a:effectLst>"),
            QStringLiteral("<a:effectDag><a:outerShdw blurRad=\"63500\"><a:srgbClr val=\"123456\"/></a:outerShdw></a:effectDag>")};
        for (const QString &pr : lists) {
            auto d = deckWithTableProperties(pr);
            QVERIFY(d);
            const TableItem *t = firstTable(*d);
            QVERIFY2(t && !t->fx.shadow.on, qPrintable(pr));
            QVERIFY2(!t->keptEffects.isEmpty(), qPrintable(pr));
            const QString slide = savedSlideXml(*d);
            for (const QString &word : {QStringLiteral("123456"), QStringLiteral("Shdw")}) QVERIFY2(slide.contains(word), qPrintable(pr));
            QCOMPARE(slide.count(QStringLiteral("123456")), 1);
            auto back = savedAndRead(*d, false);
            QVERIFY(back);
            QVERIFY2(firstTable(*back) && !firstTable(*back)->fx.shadow.on && firstTable(*back)->keptEffects == t->keptEffects, qPrintable(pr));
        }
    }

    // A table with no shadow in the file has none, and a table with a reflection only keeps it and has no shadow.
    void tableWithNoShadowWritesNoShadow()
    {
        auto d = deckWithTableProperties(QStringLiteral("<a:effectLst><a:reflection blurRad=\"6350\" stA=\"50000\" endPos=\"35000\"/></a:effectLst>"));
        QVERIFY(d);
        QVERIFY(!firstTable(*d)->fx.shadow.on);
        const QString slide = savedSlideXml(*d);
        QVERIFY(slide.contains(QStringLiteral("<a:reflection")));
        QVERIFY(!slide.contains(QStringLiteral("Shdw")));
        auto plain = deckWithTableProperties(QString());
        QVERIFY(plain);
        QVERIFY(!firstTable(*plain)->fx.any());
        QVERIFY(!savedSlideXml(*plain).contains(QStringLiteral("effectLst")));
    }

    // A shadow set on a table (the shared value) is written, replaces what the file had, and the effects beside it stay.
    void tableShadowSetInTheEditorIsSavedAndReplacesAKeptOne()
    {
        auto d = deckWithTableProperties(QStringLiteral("<a:effectLst><a:prstShdw prst=\"shdw5\" dist=\"38100\" dir=\"2700000\"><a:srgbClr val=\"123456\"/></a:prstShdw><a:reflection blurRad=\"6350\" stA=\"50000\" endPos=\"35000\"/></a:effectLst>"));
        QVERIFY(d);
        TableItem *t = const_cast<TableItem *>(firstTable(*d));
        t->fx.shadow.on = true;
        t->fx.shadow.color = ColorRef::rgb(QColor(0x65, 0x43, 0x21));
        t->fx.shadow.transparency = 0.25;
        t->fx.shadow.blur = 8;
        t->fx.shadow.distance = 6;
        t->fx.shadow.angle = 135;
        const QString slide = savedSlideXml(*d);
        QCOMPARE(slide.count(QStringLiteral("Shdw")), 2);   // (the one start tag and its end tag: the preset one is gone)
        QVERIFY(slide.contains(QStringLiteral("<a:outerShdw")));
        QVERIFY(!slide.contains(QStringLiteral("prstShdw")));
        QVERIFY(slide.contains(QStringLiteral("<a:reflection")));
        auto back = savedAndRead(*d, false);
        QVERIFY(back);
        const TableItem *bt = firstTable(*back);
        QVERIFY(bt && bt->fx.shadow.on);
        QCOMPARE(bt->fx.shadow.color.resolve(back->colors), QColor(0x65, 0x43, 0x21));
        QVERIFY(std::abs(bt->fx.shadow.transparency - 0.25) < 0.01);
        QVERIFY(std::abs(bt->fx.shadow.blur - 8) < 0.01);
        QVERIFY(std::abs(bt->fx.shadow.distance - 6) < 0.01);
        QVERIFY(std::abs(bt->fx.shadow.angle - 135) < 0.01);
    }

    // An effect a table can't keep (past the 1 MB of one table, or naming a part of the file) or a file's tables past 16 MB in all are left out, and the open message says so;
    // the table itself is read, and an effect that is kept raises no message.
    void effectsOfTablesThatAreLeftOutAreToldOnOpen()
    {
        const QString told = QStringLiteral("Some effects of tables are left out");
        auto tableWith = [](int id, const QString &pr) {
            return QStringLiteral(
                       "<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=\"%1\" name=\"Table %1\"/><p:cNvGraphicFramePr><a:graphicFrameLocks noGrp=\"1\"/></p:cNvGraphicFramePr><p:nvPr/></p:nvGraphicFramePr>"
                       "<p:xfrm><a:off x=\"914400\" y=\"1828800\"/><a:ext cx=\"1828800\" cy=\"370840\"/></p:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/table\">"
                       "<a:tbl><a:tblPr firstRow=\"1\">%2</a:tblPr><a:tblGrid><a:gridCol w=\"1828800\"/></a:tblGrid>"
                       "<a:tr h=\"370840\"><a:tc><a:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>One</a:t></a:r></a:p></a:txBody><a:tcPr/></a:tc></a:tr></a:tbl></a:graphicData></a:graphic></p:graphicFrame>")
                .arg(id)
                .arg(pr);
        };
        auto open = [&](const QStringList &frames, QString *err, int *tables) {
            Parts p = samplePptx();
            QString slide = QString::fromUtf8(p.data[QStringLiteral("/ppt/slides/slide1.xml")].xml);
            slide.replace(QStringLiteral("</p:spTree>"), frames.join(QString()) + QStringLiteral("</p:spTree>"));
            p.data[QStringLiteral("/ppt/slides/slide1.xml")].xml = slide.toUtf8();
            auto d = deck::importPresentation(pack(p), err);
            *tables = 0;
            if (d)
                for (const ItemPtr &it : d->pages[0]->items)
                    if (it->type() == ItemType::Table) ++*tables;
            return d;
        };
        const QString small = QStringLiteral("<a:effectLst><a:outerShdw blurRad=\"63500\"><a:srgbClr val=\"123456\"/></a:outerShdw></a:effectLst>");
        auto big = [](int bytes) { return QStringLiteral("<a:effectLst><a:outerShdw blurRad=\"63500\" descr=\"") + QString(bytes, QLatin1Char('x')) + QStringLiteral("\"><a:srgbClr val=\"123456\"/></a:outerShdw></a:effectLst>"); };
        QString err;
        int tables = 0;
        // One that is kept says nothing.
        QVERIFY(open({tableWith(40, small)}, &err, &tables));
        QCOMPARE(tables, 1);
        QVERIFY2(!err.contains(told), qPrintable(err));
        // One of more than a table may keep is left out, with the message, and the table is still there.
        QVERIFY(open({tableWith(40, big(1200000))}, &err, &tables));
        QCOMPARE(tables, 1);
        QVERIFY2(err.count(told) == 1, qPrintable(err.left(300)));
        // One that names a part of the file, under the usual prefix or another.
        for (const QString &prefix : {QStringLiteral("r"), QStringLiteral("q")}) {
            err.clear();
            const QString named = QStringLiteral("<a:effectLst xmlns:%1=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><a:outerShdw blurRad=\"63500\"><a:blip %1:embed=\"rId9\"/></a:outerShdw></a:effectLst>").arg(prefix);
            QVERIFY(open({tableWith(40, named)}, &err, &tables));
            QCOMPARE(tables, 1);
            QVERIFY2(err.count(told) == 1, qPrintable(prefix + err.left(300)));
        }
        // Tables that are each within their own part but past 16 MB in all: the ones past it are left out, and the message comes once.
        QStringList many;
        for (int i = 0; i < 18; ++i) many << tableWith(40 + i, big(1000000));
        err.clear();
        QVERIFY(open(many, &err, &tables));
        QCOMPARE(tables, 18);
        QVERIFY2(err.count(told) == 1, qPrintable(err.left(300)));
        QStringList fewer;
        for (int i = 0; i < 16; ++i) fewer << tableWith(40 + i, big(1000000));
        err.clear();
        QVERIFY(open(fewer, &err, &tables));
        QVERIFY2(!err.contains(told), qPrintable(err.left(300)));
    }

    // A table with a black shadow, 8 points down and across, with no blur: the table's right edge and the slide's white are 3 points from it.
    static void giveShadow(TableItem *t, bool on = true)
    {
        t->fx.shadow.on = on;
        t->fx.shadow.color = ColorRef::rgb(Qt::black);
        t->fx.shadow.transparency = 0.2;
        t->fx.shadow.blur = 0;
        t->fx.shadow.distance = 8;
        t->fx.shadow.angle = 45;
    }

    // The gray of the pixel `dx` points right of the table's right edge, halfway down it, in a picture of the slide that is `k` pixels to the point.
    static int grayBeside(const QImage &img, const TableItem &t, double k, double dx = 3)
    {
        return qGray(img.pixel(int((t.rect.right() + dx) * k), int(t.rect.center().y() * k)));
    }

    // The slide as each way of drawing it gives it, as (name, picture, pixels to the point).
    static QVector<std::tuple<QString, QImage, double>> slidePictures(DeckWindow &w)
    {
        Editor *ed = w.editor();
        const QSizeF page = ed->doc()->pageSize();
        QVector<std::tuple<QString, QImage, double>> out;
        LayoutCache cache;
        out << std::make_tuple(QStringLiteral("slide picture, thumbnails, and PDF export pictures"), deck::slideImage(*ed->doc(), &cache, 0, 960), 960 / page.width());
        out << std::make_tuple(QStringLiteral("slide show"), renderSlideImage(ed->doc(), &ed->cache(), 0, QSize(int(page.width()), int(page.height())), 1.0, Qt::white), 1.0);
        deck::OutputOptions o;
        const QSizeF paper = deck::outputPageSize(*ed->doc(), o);
        QImage printed(paper.toSize(), QImage::Format_RGB32);
        printed.fill(Qt::white);
        {
            QPainter p(&printed);
            p.setRenderHint(QPainter::Antialiasing);
            deck::paintOutputPage(&p, *ed->doc(), &ed->cache(), o, 0, paper);
        }
        out << std::make_tuple(QStringLiteral("print and PDF"), printed, paper.width() / page.width());
        PaintContext ctx;
        ctx.doc = ed->doc();
        ctx.cache = &ed->cache();
        ctx.opt = ed->renderOptions();
        QImage edit(int(page.width()), int(page.height()), QImage::Format_ARGB32_Premultiplied);
        edit.fill(Qt::white);
        {
            QPainter p(&edit);
            Renderer::paintPage(&p, ctx, 0);
        }
        out << std::make_tuple(QStringLiteral("editing view"), edit, 1.0);
        return out;
    }

    // A table's shadow is drawn beside it with the shapes' shadow drawing: on the slide as it is edited, in the slide show, in the thumbnails and the pictures made of slides,
    // and in print and the PDF (one drawing path); a table with no shadow is drawn as it was, and a shadow turned on and off again leaves the same picture.
    void tableShadowIsDrawnEverywhereASlideIsDrawn()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        tableOnSlide(w, 2, 2);
        TableItem *t = theTable(ed);
        const auto before = slidePictures(w);
        for (const auto &[name, img, k] : before) QVERIFY2(grayBeside(img, *t, k) > 235, qPrintable(name + QStringLiteral(": something is beside a table with no shadow")));
        giveShadow(t);
        const auto shadowed = slidePictures(w);
        for (const auto &[name, img, k] : shadowed) {
            const int gray = grayBeside(img, *t, k);
            QVERIFY2(gray < 100, qPrintable(name + QStringLiteral(": the shadow is not beside the table (gray %1)").arg(gray)));
            QVERIFY2(grayBeside(img, *t, k, 14) > 235, qPrintable(name + QStringLiteral(": the shadow reaches too far")));
        }
        giveShadow(t, false);
        const auto after = slidePictures(w);
        for (int i = 0; i < before.size(); ++i) QVERIFY2(std::get<1>(before[i]) == std::get<1>(after[i]), qPrintable(std::get<0>(before[i]) + QStringLiteral(": the picture changed")));
        // A table that only keeps a reflection is drawn as it was.
        t->keptEffects = QStringLiteral("<a:effectLst><a:reflection blurRad=\"6350\" stA=\"50000\" endPos=\"35000\"/></a:effectLst>");
        const auto kept = slidePictures(w);
        for (int i = 0; i < before.size(); ++i) QVERIFY2(std::get<1>(before[i]) == std::get<1>(kept[i]), qPrintable(std::get<0>(before[i]) + QStringLiteral(": a kept effect was drawn")));
    }

    // The shadow of a table with more cells than a table the program draws from its cells is cast by its outline as a rectangle, so that drawing it stays quick; a table under
    // that is cast by what it draws (here nothing, so there is none).
    void tableShadowOfAVeryLargeTableIsCastByItsOutline()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        const QSizeF page = ed->doc()->pageSize();
        auto make = [&](int rows, int cols) {
            const QRectF where(page.width() * 0.1, page.height() * 0.1, page.width() * 0.5, page.height() * 0.5);
            ItemPtr table = ed->newTable(where, rows, cols, QStringLiteral("None"));
            ed->addItem(table);
            ed->select(table->id);
            setTableShading(ed, ColorRef());
            setTableBorders(ed, BorderSides::None, Stroke::none());
            TableItem *t = static_cast<TableItem *>(ed->doc()->item(table->id));
            giveShadow(t);
            return t;
        };
        auto insideGray = [&](const TableItem &t) {
            LayoutCache cache;
            const QImage img = deck::slideImage(*ed->doc(), &cache, 0, 960);
            const double k = 960 / page.width();
            return qGray(img.pixel(int(t.rect.center().x() * k), int((t.rect.top() + 12) * k)));   // (inside the table, under its first row, where the shadow is: 12 points down, the shadow's edge at 5.7)
        };
        TableItem *small = make(4, 4);
        QVERIFY2(insideGray(*small) > 235, "a table with nothing to draw cast a shadow");
        TableItem *large = make(80, 51);   // 4,080 cells
        giveShadow(large, false);
        QVERIFY2(insideGray(*large) > 235, "a large table with no shadow has something inside it");
        giveShadow(large);
        const int gray = insideGray(*large);
        QVERIFY2(gray < 100, qPrintable(QStringLiteral("the shadow of a table past the cells limit was not cast (gray %1)").arg(gray)));
    }

    // The Shadow menu of the Table Design tab, made ready as it is when it opens; null if the tab has no such control.
    static QMenu *tableShadowMenu(DeckWindow &w)
    {
        for (QToolButton *b : w.ribbon()->tab(QStringLiteral("Table Design"))->findChildren<QToolButton *>())
            if (b->text() == QLatin1String("Shadow") && b->menu()) {
                Q_EMIT b->menu()->aboutToShow();
                return b->menu();
            }
        return nullptr;
    }

    static QAction *entryNamed(QMenu *m, const QString &text)
    {
        for (QAction *a : m->actions())
            if (a->text() == text) return a;
        return nullptr;
    }

    // Table Design has a Shadow control with the shapes' shadow presets and No Shadow, and no Reflection or Bevel; choosing one sets the selected table's shadow as one step of
    // Undo, No Shadow takes it off as one, and the shadow is in the saved file.
    void tableDesignShadowControlSetsAndRemovesTheShadow()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        tableOnSlide(w, 2, 2);
        const QString id = theTable(ed)->id;
        QMenu *menu = tableShadowMenu(w);
        QVERIFY(menu);
        // The entries are the shapes' presets and No Shadow; nothing about a reflection or a bevel.
        QStringList texts;
        for (QAction *a : menu->actions()) texts << a->text();
        QVERIFY(texts.contains(QStringLiteral("No Shadow")));
        QVERIFY(formatpresets::shadowCount() > 1);
        for (int i = 0; i < formatpresets::shadowCount(); ++i) QVERIFY2(texts.contains(formatpresets::shadowName(i)), qPrintable(formatpresets::shadowName(i)));
        for (const QString &t : texts) QVERIFY2(!t.contains(QStringLiteral("Reflection")) && !t.contains(QStringLiteral("Bevel")) && !t.contains(QStringLiteral("Glow")), qPrintable(t));
        QVERIFY(!entryNamed(menu, QStringLiteral("No Shadow"))->isEnabled());   // (there is none to take off)
        QVERIFY(!theTable(ed)->fx.shadow.on);
        // A preset.
        const int steps = ed->undoStack()->count();
        const QString second = formatpresets::shadowName(1);
        QAction *preset = entryNamed(menu, second);
        QVERIFY(preset);
        preset->trigger();
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        Effects expected;
        formatpresets::applyShadow(expected, 1);
        QVERIFY(theTable(ed)->fx.shadow.on);
        QCOMPARE(QJsonDocument(theTable(ed)->fx.toJson()).toJson(), QJsonDocument(expected.toJson()).toJson());
        auto back = savedAndRead(*ed->doc(), false);
        QVERIFY(back && firstTable(*back) && firstTable(*back)->fx.shadow.on);
        QVERIFY(std::abs(firstTable(*back)->fx.shadow.blur - expected.shadow.blur) < 0.01);
        QVERIFY(std::abs(firstTable(*back)->fx.shadow.distance - expected.shadow.distance) < 0.01);
        QVERIFY(std::abs(firstTable(*back)->fx.shadow.angle - expected.shadow.angle) < 0.01);
        // Undo takes it away in one step, Redo gives it back.
        ed->undo();
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QVERIFY(!theTable(ed)->fx.shadow.on);
        ed->redo();
        QVERIFY(theTable(ed)->fx.shadow.on);
        // No Shadow (enabled now that there is one) takes it off, as one step.
        menu = tableShadowMenu(w);
        QAction *none = entryNamed(menu, QStringLiteral("No Shadow"));
        QVERIFY(none && none->isEnabled());
        none->trigger();
        QCOMPARE(ed->undoStack()->count(), steps + 2);
        QVERIFY(!theTable(ed)->fx.shadow.on);
        ed->undo();
        QVERIFY(theTable(ed)->fx.shadow.on);
        QCOMPARE(theTable(ed)->id, id);
        // Nothing else of the table's effects is set: a reflection or a bevel is not on it.
        QVERIFY(!theTable(ed)->fx.reflection.on && theTable(ed)->fx.bevel.type == 0 && !theTable(ed)->fx.glow.on);
    }

    // The control follows the selection: it works on the selected table only (off with nothing, or only a shape, selected), and a text box selected beside it is not given a shadow.
    void tableDesignShadowControlFollowsTheSelection()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        tableOnSlide(w, 2, 2);
        const QString tableId = theTable(ed)->id;
        QMenu *menu = tableShadowMenu(w);
        QVERIFY(menu);
        QVERIFY(menu->isEnabled());
        ed->select(QString());
        menu = tableShadowMenu(w);
        QVERIFY(!menu->isEnabled());
        // A text box alone selected: the control is off, and choosing a preset anyway changes nothing.
        const ItemPtr shape = ed->newTextBox(QRectF(40, 40, 100, 60), QStringLiteral("Words"));
        ed->addItem(shape);
        ed->select(shape->id);
        menu = tableShadowMenu(w);
        QVERIFY(!menu->isEnabled());
        const int steps = ed->undoStack()->count();
        const bool had = ed->doc()->item(shape->id)->fx.shadow.on;
        QAction *preset = entryNamed(menu, formatpresets::shadowName(1));
        QVERIFY(preset);
        preset->trigger();
        QCOMPARE(ed->doc()->item(shape->id)->fx.shadow.on, had);
        QVERIFY(!theTable(ed)->fx.shadow.on);
        Q_UNUSED(steps);
        // The table selected again: on, and "No Shadow" follows whether it has a shadow.
        ed->select(tableId);
        menu = tableShadowMenu(w);
        QVERIFY(menu->isEnabled());
        QVERIFY(!entryNamed(menu, QStringLiteral("No Shadow"))->isEnabled());
        theTable(ed)->fx.shadow.on = true;
        menu = tableShadowMenu(w);
        QVERIFY(entryNamed(menu, QStringLiteral("No Shadow"))->isEnabled());
    }

    // Every shadow (outer, inner) in some markup, each as its name, its attributes in order, and what is inside it, so that two writings of one markup compare equal.
    static QString shadowsIn(const QString &xml)
    {
        QDomDocument dom;
        const QString whole = xml.contains(QStringLiteral("xmlns:a=")) ? xml : QStringLiteral("<w xmlns:a=\"urn:a\">") + xml + QStringLiteral("</w>");
        if (!dom.setContent(whole)) return QStringLiteral("(not xml)");
        std::function<QString(const QDomElement &)> canon = [&](const QDomElement &e) {
            QStringList attrs;
            const QDomNamedNodeMap map = e.attributes();
            for (int i = 0; i < map.size(); ++i)
                if (!map.item(i).nodeName().startsWith(QLatin1String("xmlns"))) attrs << map.item(i).nodeName() + QLatin1Char('=') + map.item(i).nodeValue();
            attrs.sort();
            QString out = e.tagName() + QLatin1Char('[') + attrs.join(QLatin1Char(',')) + QLatin1Char(']') + QLatin1Char('{');
            for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) out += canon(c);
            return out + QLatin1Char('}');
        };
        QString out;
        for (const char *name : {"a:outerShdw", "a:innerShdw", "a:prstShdw"}) {
            const QDomNodeList list = dom.elementsByTagName(QString::fromLatin1(name));
            for (int i = 0; i < list.size(); ++i) out += canon(list.at(i).toElement());
        }
        return out;
    }

    // The slide XML of a .pptx file on disk.
    static QString slideXmlOfFile(const QString &path)
    {
        office::Package pkg;
        if (!pkg.readFile(path)) return QString();
        QString xml;
        for (const QString &name : pkg.partNames())
            if (name.startsWith(QLatin1String("/ppt/slides/slide")) && pkg.part(name).contains("Table 40")) xml += QString::fromUtf8(pkg.part(name));
        return xml;
    }

    // The shadows that real files hold, and the odd ones: each is written back as it was read when the person has not touched it (its transparency numbers, a theme color with its
    // changes, rotWithShape, algn, sx and sy, an inner shadow's fields), through the file's save and open, a second save, Undo and Redo, and copy and paste.
    static QStringList heldShadowsOfFiles()
    {
        return {QStringLiteral("<a:outerShdw blurRad=\"63500\" dist=\"38100\" dir=\"2700000\" algn=\"ctr\" rotWithShape=\"0\"><a:srgbClr val=\"123456\"><a:alpha val=\"50000\"/></a:srgbClr></a:outerShdw>"),
                QStringLiteral("<a:outerShdw blurRad=\"50800\" dist=\"25400\" dir=\"5400000\"><a:schemeClr val=\"accent1\"><a:lumMod val=\"75000\"/><a:alpha val=\"35000\"/></a:schemeClr></a:outerShdw>"),
                QStringLiteral("<a:outerShdw blurRad=\"63500\" dist=\"38100\" dir=\"2700000\" algn=\"tl\" rotWithShape=\"1\"><a:srgbClr val=\"000000\"><a:alpha val=\"40000\"/></a:srgbClr></a:outerShdw>"),
                QStringLiteral("<a:outerShdw blurRad=\"0\" dist=\"0\" sx=\"0\" sy=\"0\" algn=\"ctr\"><a:srgbClr val=\"000000\"/></a:outerShdw>"),
                QStringLiteral("<a:outerShdw blurRad=\"50800000\" dist=\"30000000\" dir=\"2700000\" algn=\"ctr\"><a:srgbClr val=\"000000\"/></a:outerShdw>"),
                QStringLiteral("<a:innerShdw blurRad=\"127000\" dist=\"50800\" dir=\"5400000\" sx=\"200000\" sy=\"200000\" algn=\"tl\"><a:srgbClr val=\"123456\"><a:alpha val=\"35000\"/></a:srgbClr></a:innerShdw>")};
    }

    void tableShadowThatIsNotChangedIsWrittenBackAsRead()
    {
        const QStringList shadows = heldShadowsOfFiles();
        for (const QString &shadow : shadows) {
            const QString what = shadow.left(80);
            const QString pr = QStringLiteral("<a:effectLst>") + shadow + QStringLiteral("<a:reflection blurRad=\"6350\" stA=\"50000\" endPos=\"35000\"/></a:effectLst>");
            const QString expected = shadowsIn(shadow);
            QVERIFY2(!expected.isEmpty(), qPrintable(what));
            // The file's own save and open: open it, save it, open it again, save it again.
            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            const QString path = dir.filePath(QStringLiteral("t.pptx"));
            {
                QFile f(path);
                QVERIFY(f.open(QIODevice::WriteOnly));
                f.write(pptxWithTableProperties(pr));
            }
            for (int round = 0; round < 2; ++round) {
                DeckWindow w;
                QVERIFY2(w.openFile(path), qPrintable(what));
                QVERIFY2(firstTable(*w.editor()->doc())->fx.shadow.on, qPrintable(what));
                w.editor()->markUnsaved();
                QVERIFY(w.save());
                const QString xml = slideXmlOfFile(path);
                QCOMPARE(shadowsIn(xml), expected);
                QVERIFY2(xml.contains(QStringLiteral("<a:reflection")), qPrintable(what));
            }
            // The shared value the editor holds goes through the native form (what Undo, Redo, and copy and paste carry), and the markup travels with it.
            auto d = deckWithTableProperties(pr);
            QVERIFY(d);
            {
                auto copy = std::make_shared<TableItem>();
                copy->fromJson(firstTable(*d)->toJson());
                for (ItemPtr &it : d->pages[0]->items)
                    if (it->type() == ItemType::Table) it = copy;
                QCOMPARE(shadowsIn(savedSlideXml(*d)), expected);
            }
            // A shadow the person changed is written from the shared value: its new blur is there, and the file's own numbers are not.
            TableItem *t = const_cast<TableItem *>(firstTable(*d));
            t->fx.shadow.blur = 3.3;
            t->fx.shadow.distance = 4.4;
            const QString changed = shadowsIn(savedSlideXml(*d));
            QVERIFY2(changed != expected, qPrintable(what));
            QVERIFY2(!changed.isEmpty(), qPrintable(what));
        }
    }

    // Undo and Redo of a change to the shadow, and copy and paste of the table, bring back a shadow that is written as the file had it.
    void tableShadowAsReadSurvivesUndoRedoAndCopyPaste()
    {
        const QString shadow = heldShadowsOfFiles()[1];
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("t.pptx"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(pptxWithTableProperties(QStringLiteral("<a:effectLst>") + shadow + QStringLiteral("</a:effectLst>")));
        }
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QVERIFY(w.openFile(path));
        Editor *ed = w.editor();
        const QString expected = shadowsIn(shadow);
        ed->select(theTable(ed)->id);
        QMenu *menu = tableShadowMenu(w);
        QVERIFY(menu);
        entryNamed(menu, formatpresets::shadowName(2))->trigger();
        QVERIFY(shadowsIn(savedSlideXml(*ed->doc())) != expected);
        ed->undo();
        QCOMPARE(shadowsIn(savedSlideXml(*ed->doc())), expected);
        ed->redo();
        QVERIFY(shadowsIn(savedSlideXml(*ed->doc())) != expected);
        ed->undo();
        QCOMPARE(shadowsIn(savedSlideXml(*ed->doc())), expected);
        // Copy and paste: the pasted table writes the same shadow.
        ed->select(theTable(ed)->id);
        ed->copy();
        ed->paste();
        const QString xml = savedSlideXml(*ed->doc());
        QCOMPARE(xml.count(QStringLiteral("<a:outerShdw")), 2);
        QCOMPARE(shadowsIn(xml), expected + expected);
    }

    // The window with `pr` as the table properties of the presentation it opened, the table selected.
private:
    struct OpenedTable {
        QTemporaryDir dir;
        std::unique_ptr<DeckWindow> w;
        QString path;
        TableItem *table() { return theTable(w->editor()); }
    };
    static bool openTableWith(OpenedTable &o, const QString &pr)
    {
        if (!o.dir.isValid()) return false;
        o.path = o.dir.filePath(QStringLiteral("t.pptx"));
        QFile f(o.path);
        if (!f.open(QIODevice::WriteOnly)) return false;
        f.write(pptxWithTableProperties(pr));
        f.close();
        o.w = std::make_unique<DeckWindow>();
        o.w->resize(1200, 800);
        o.w->show();
        if (!QTest::qWaitForWindowExposed(o.w.get()) || !o.w->openFile(o.path)) return false;
        o.w->editor()->select(o.table()->id);
        return true;
    }

private Q_SLOTS:
    // No Shadow is on for a table that has a shadow of any kind, a kept one too (a preset, a slanted one, two of them, a graph that holds only a shadow); it takes that shadow off
    // and nothing else (a reflection beside it stays), as one step, and Undo brings it back exactly.
    void tableDesignNoShadowTakesOffAKeptShadowAndNothingElse()
    {
        const QString reflection = QStringLiteral("<a:reflection blurRad=\"6350\" stA=\"50000\" endPos=\"35000\"/>");
        const QStringList shadows = {QStringLiteral("<a:prstShdw prst=\"shdw5\" dist=\"38100\" dir=\"2700000\"><a:srgbClr val=\"123456\"/></a:prstShdw>"),
                                     QStringLiteral("<a:outerShdw blurRad=\"63500\" dir=\"2700000\" kx=\"100000\"><a:srgbClr val=\"123456\"/></a:outerShdw>"),
                                     QStringLiteral("<a:outerShdw blurRad=\"63500\"><a:srgbClr val=\"123456\"/></a:outerShdw><a:innerShdw blurRad=\"63500\"><a:srgbClr val=\"654321\"/></a:innerShdw>"),
                                     QStringLiteral("<a:outerShdw blurRad=\"63500\" dir=\"2700000\"><a:schemeClr val=\"accent2\"><a:alpha val=\"35000\"/></a:schemeClr></a:outerShdw>")};
        for (const QString &shadow : shadows) {
            OpenedTable o;
            QVERIFY(openTableWith(o, QStringLiteral("<a:effectLst>") + shadow + reflection + QStringLiteral("</a:effectLst>")));
            Editor *ed = o.w->editor();
            const QString before = QString::fromUtf8(QJsonDocument(o.table()->toJson()).toJson());
            QMenu *menu = tableShadowMenu(*o.w);
            QVERIFY(menu);
            QAction *none = entryNamed(menu, QStringLiteral("No Shadow"));
            QVERIFY2(none && none->isEnabled(), qPrintable(shadow));
            const int steps = ed->undoStack()->count();
            none->trigger();
            QCOMPARE(ed->undoStack()->count(), steps + 1);
            const QString xml = savedSlideXml(*ed->doc());
            QVERIFY2(!xml.contains(QStringLiteral("Shdw")), qPrintable(shadow));
            QVERIFY2(xml.contains(QStringLiteral("<a:reflection")), qPrintable(shadow));
            QVERIFY2(!tableShadowMenu(*o.w)->actions().isEmpty() && !entryNamed(tableShadowMenu(*o.w), QStringLiteral("No Shadow"))->isEnabled(), qPrintable(shadow));
            ed->undo();
            QCOMPARE(QString::fromUtf8(QJsonDocument(o.table()->toJson()).toJson()), before);
            QVERIFY2(savedSlideXml(*ed->doc()).contains(QStringLiteral("Shdw")), qPrintable(shadow));
            ed->redo();
            QVERIFY(!savedSlideXml(*ed->doc()).contains(QStringLiteral("Shdw")));
        }
    }

    // A preset for a table that holds a shadow of the file's replaces that shadow and keeps every other effect; Undo restores it exactly.
    void tableDesignPresetReplacesAKeptShadowAndKeepsTheOtherEffects()
    {
        OpenedTable o;
        QVERIFY(openTableWith(o, QStringLiteral("<a:effectLst><a:blur rad=\"12700\"/><a:prstShdw prst=\"shdw5\" dist=\"38100\" dir=\"2700000\"><a:srgbClr val=\"123456\"/></a:prstShdw>"
                                                "<a:reflection blurRad=\"6350\" stA=\"50000\" endPos=\"35000\"/><a:softEdge rad=\"25400\"/></a:effectLst>")));
        Editor *ed = o.w->editor();
        const QString before = QString::fromUtf8(QJsonDocument(o.table()->toJson()).toJson());
        QMenu *menu = tableShadowMenu(*o.w);
        entryNamed(menu, formatpresets::shadowName(1))->trigger();
        QVERIFY(o.table()->fx.shadow.on);
        const QString xml = savedSlideXml(*ed->doc());
        QVERIFY(!xml.contains(QStringLiteral("prstShdw")));
        QCOMPARE(xml.count(QStringLiteral("<a:outerShdw")), 1);
        for (const char *kept : {"<a:blur", "<a:reflection", "<a:softEdge"}) QVERIFY2(xml.contains(QString::fromLatin1(kept)), kept);
        QVERIFY(xml.indexOf(QStringLiteral("<a:blur")) < xml.indexOf(QStringLiteral("<a:outerShdw")) && xml.indexOf(QStringLiteral("<a:outerShdw")) < xml.indexOf(QStringLiteral("<a:reflection")));
        ed->undo();
        QCOMPARE(QString::fromUtf8(QJsonDocument(o.table()->toJson()).toJson()), before);
    }

    // A table whose effects are a graph: a graph that holds only a shadow gives way to a preset and to No Shadow; one that holds anything else is not replaced: the entries are off and
    // each says why, and nothing changes.
    void tableDesignShadowNeverReplacesAnEffectGraphSilently()
    {
        {
            OpenedTable o;
            QVERIFY(openTableWith(o, QStringLiteral("<a:effectDag><a:outerShdw blurRad=\"63500\"><a:srgbClr val=\"123456\"/></a:outerShdw></a:effectDag>")));
            QMenu *menu = tableShadowMenu(*o.w);
            QVERIFY(entryNamed(menu, QStringLiteral("No Shadow"))->isEnabled());
            QVERIFY(entryNamed(menu, formatpresets::shadowName(1))->isEnabled());
            entryNamed(menu, formatpresets::shadowName(1))->trigger();
            const QString xml = savedSlideXml(*o.w->editor()->doc());
            QVERIFY(xml.contains(QStringLiteral("<a:outerShdw")) && !xml.contains(QStringLiteral("effectDag")));
            o.w->editor()->undo();
            QVERIFY(savedSlideXml(*o.w->editor()->doc()).contains(QStringLiteral("effectDag")));
            entryNamed(tableShadowMenu(*o.w), QStringLiteral("No Shadow"))->trigger();
            const QString none = savedSlideXml(*o.w->editor()->doc());
            QVERIFY(!none.contains(QStringLiteral("effectDag")) && !none.contains(QStringLiteral("Shdw")));
        }
        OpenedTable o;
        const QString graph = QStringLiteral("<a:effectDag><a:outerShdw blurRad=\"63500\"><a:srgbClr val=\"123456\"/></a:outerShdw><a:glow rad=\"63500\"><a:srgbClr val=\"FF0000\"/></a:glow></a:effectDag>");
        QVERIFY(openTableWith(o, graph));
        const int steps = o.w->editor()->undoStack()->count();
        QMenu *menu = tableShadowMenu(*o.w);
        int shown = 0;
        for (QAction *a : menu->actions()) {
            if (a->isSeparator() || a->text().contains(QStringLiteral("More Effects Options"))) continue;
            ++shown;
            QVERIFY2(!a->isEnabled(), qPrintable(a->text()));
            QVERIFY2(!a->toolTip().isEmpty() && a->toolTip() != a->text(), qPrintable(a->text()));
            a->trigger();
        }
        QVERIFY(shown > 2);
        QVERIFY(menu->toolTipsVisible());
        QCOMPARE(o.w->editor()->undoStack()->count(), steps);
        const QString xml = savedSlideXml(*o.w->editor()->doc());
        QVERIFY(xml.contains(QStringLiteral("effectDag")) && xml.contains(QStringLiteral("<a:glow")) && xml.contains(QStringLiteral("<a:outerShdw")));
    }

    // A table of more cells than the limit that has a reflection, a glow, a soft edge, or a turn and no shadow is drawn from its cells, as any table is (here it has nothing to draw,
    // so nothing is under it); with a shadow, only the shadow is cast by the outline.
    void largeTableWithOtherEffectsIsDrawnFromItsCellsAndOnlyTheShadowIsSimplified()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        const QSizeF page = ed->doc()->pageSize();
        const QRectF where(page.width() * 0.1, page.height() * 0.1, page.width() * 0.5, page.height() * 0.5);
        ItemPtr table = ed->newTable(where, 16, 256, QStringLiteral("None"));   // 4,096 cells
        ed->addItem(table);
        ed->select(table->id);
        setTableShading(ed, ColorRef());
        setTableBorders(ed, BorderSides::None, Stroke::none());
        TableItem *t = static_cast<TableItem *>(ed->doc()->item(table->id));
        const double k = 960 / page.width();
        auto grayAt = [&](double x, double y) {
            LayoutCache cache;
            return qGray(deck::slideImage(*ed->doc(), &cache, 0, 960).pixel(int(x * k), int(y * k)));
        };
        const double cx = t->rect.center().x();
        auto below = [&] { return grayAt(cx, t->rect.bottom() + 3); };
        auto inside = [&] { return grayAt(cx, t->rect.top() + 12); };
        QVERIFY(below() > 235 && inside() > 235);
        // A reflection: not a black rectangle under the table.
        t->fx.reflection.on = true;
        t->fx.reflection.transparency = 0;
        QVERIFY2(below() > 235, "the reflection of a table with many cells is not made from the cells");
        // A soft edge: the table's body is what it draws, not a black rectangle.
        t->fx.reflection.on = false;
        t->fx.softEdge = 2;
        QVERIFY2(inside() > 235, "a table with many cells and a soft edge is a black rectangle");
        t->fx.softEdge = 0;
        t->fx.rot3d.x = 20;
        QVERIFY2(inside() > 235, "a table with many cells and a turn is a black rectangle");
        t->fx.rot3d.x = 0;
        // With a shadow: the shadow is the outline's, and the reflection and the soft edge are still the cells'.
        giveShadow(t);
        t->fx.reflection.on = true;
        t->fx.reflection.transparency = 0;
        QVERIFY2(inside() < 100, "the shadow of a table with many cells is not cast");
        giveShadow(t, false);
        QVERIFY2(below() > 235, "the reflection of a table with many cells and a shadow is not made from the cells");
        giveShadow(t);
        t->fx.reflection.on = false;
        t->fx.softEdge = 2;
        QVERIFY2(inside() < 100, "the shadow under a soft edge is not cast");
    }

    // A table's shadow in an .odp: the shared shadow is written in the table's style and read back, through the app's own save and open (an .odp is asked about first, and the
    // stand-in for that question answers); a table shadow that has no place there (a preset, slanted, or double one) is in the list of what the format leaves out, and a plain one is not.
    void tableShadowInAnOdpIsSavedAndTheOnesItCannotHoldAreToldToThePerson()
    {
        QStringList told;
        jp::setLossyStandIn([&told](const jp::LossyAsk &ask, bool *) {
            told = ask.lost;
            return jp::LossyChoice::SaveAnyway;
        });
        const auto reset = qScopeGuard([] { jp::setLossyStandIn({}); });
        const QString note = QStringLiteral("A table's shadow that is a preset, slanted, or double one can't be saved in this kind of file.");
        {
            OpenedTable o;
            QVERIFY(openTableWith(o, QStringLiteral("<a:effectLst><a:outerShdw blurRad=\"63500\" dist=\"38100\" dir=\"2700000\" algn=\"ctr\"><a:srgbClr val=\"123456\"><a:alpha val=\"40000\"/></a:srgbClr></a:outerShdw></a:effectLst>")));
            const QString odp = o.dir.filePath(QStringLiteral("t.odp"));
            QVERIFY(o.w->saveTo(odp, true));
            QVERIFY2(!told.contains(note), qPrintable(told.join(QLatin1Char('|'))));
            DeckWindow back;
            QVERIFY(back.openFile(odp));
            const TableItem *bt = theTable(back.editor());
            QVERIFY(bt && bt->fx.shadow.on && !bt->fx.shadow.inner);
            QCOMPARE(bt->fx.shadow.color.resolve(back.editor()->doc()->colors), QColor(0x12, 0x34, 0x56));
            QVERIFY(std::abs(bt->fx.shadow.distance - 3) < 0.05);
            QVERIFY(std::abs(bt->fx.shadow.angle - 45) < 0.5);
            QVERIFY(std::abs(bt->fx.shadow.transparency - 0.6) < 0.02);
        }
        for (const QString &shadow : {QStringLiteral("<a:prstShdw prst=\"shdw5\" dist=\"38100\" dir=\"2700000\"><a:srgbClr val=\"123456\"/></a:prstShdw>"),
                                      QStringLiteral("<a:outerShdw blurRad=\"63500\" kx=\"100000\"><a:srgbClr val=\"123456\"/></a:outerShdw>")}) {
            told.clear();
            OpenedTable o;
            QVERIFY(openTableWith(o, QStringLiteral("<a:effectLst>") + shadow + QStringLiteral("</a:effectLst>")));
            QVERIFY(o.w->saveTo(o.dir.filePath(QStringLiteral("k.odp")), true));
            QVERIFY2(told.contains(note), qPrintable(shadow + QStringLiteral(": ") + told.join(QLatin1Char('|'))));
        }
    }

    // The window with the Table Layout tab shown, for looking at, when JO_SHOT_DIR names a folder.
    void theTableLayoutTabForLooking()
    {
        if (qEnvironmentVariableIsEmpty("JO_SHOT_DIR")) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        DeckWindow w;
        w.resize(1600, 900);
        w.show();
        tableOnSlide(w, 3, 3);
        auto *tab = w.ribbon()->tab(QStringLiteral("Table Layout"));
        QVERIFY(tab);
        w.ribbon()->showTab(tab);
        QTRY_VERIFY(tab->isVisible() && tab->width() > 800);
        QTRY_VERIFY(w.act(QStringLiteral("arr.forward"))->isEnabled());
        QVERIFY(w.grab().save(qEnvironmentVariable("JO_SHOT_DIR") + QStringLiteral("/table-layout-tab.png")));
        QVERIFY(tab->grab().save(qEnvironmentVariable("JO_SHOT_DIR") + QStringLiteral("/table-layout-ribbon.png")));
    }

    // The Table Design and Table Layout tabs show while a table or a cell of one is selected, the Picture Format tab while a picture is; their
    // boxes, gallery, and sizes act on the table.
    void tableAndPictureTabsFollowTheSelection()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        auto shown = [&](const QString &name) {
            for (int i = 0; i < w.ribbon()->tabCount(); ++i)
                if (w.ribbon()->tabName(i) == name) return w.ribbon()->tabVisible(i);
            return false;
        };
        QVERIFY(!shown(QStringLiteral("Table Design")) && !shown(QStringLiteral("Table Layout")) && !shown(QStringLiteral("Picture Format")));
        tableOnSlide(w, 3, 3);
        const QString id = theTable(ed)->id;
        QVERIFY(shown(QStringLiteral("Table Design")) && shown(QStringLiteral("Table Layout")));
        QVERIFY(!shown(QStringLiteral("Picture Format")));
        ed->clearSelection();
        QVERIFY(!shown(QStringLiteral("Table Design")));
        ed->beginTextEdit(id, 0, 1, 1);   // typing in a cell is enough
        QVERIFY(shown(QStringLiteral("Table Layout")));
        ed->endTextEdit();
        ed->select(id);
        // The boxes are the commands'.
        auto *banded = w.ribbon()->findChild<QCheckBox *>(QStringLiteral("tbl.optBanded"));
        QVERIFY(banded);
        QVERIFY(banded->isChecked());
        banded->click();
        QVERIFY(!theTable(ed)->banded);
        QVERIFY(!banded->isChecked());
        // The gallery lists the styles and applies one.
        auto *gallery = w.ribbon()->findChild<Gallery *>(QStringLiteral("tableStyles"));
        QVERIFY(gallery);
        Q_EMIT gallery->activated(QStringLiteral("{3B4B98B0-60AC-42C2-AFA5-B58CD77FA1E5}"));
        QCOMPARE(theTable(ed)->format, QStringLiteral("{3B4B98B0-60AC-42C2-AFA5-B58CD77FA1E5}"));
        // The row height and column width show those of the cell chosen, and typing one changes the rows or columns chosen.
        ed->selectCells(id, 2, 1, 2, 1);
        auto *height = w.ribbon()->findChild<MeasureSpin *>(QStringLiteral("tableRowHeight"));
        auto *width = w.ribbon()->findChild<MeasureSpin *>(QStringLiteral("tableColumnWidth"));
        QVERIFY(height && width);
        QVERIFY(std::abs(height->value() - theTable(ed)->rowH[2]) < 0.5);
        QVERIFY(std::abs(width->value() - theTable(ed)->colW[1]) < 0.5);
        height->setValue(90);
        width->setValue(120);
        QCOMPARE(theTable(ed)->rowH[2], 90.0);
        QCOMPARE(theTable(ed)->rowH[1] == 90.0, false);
        QCOMPARE(theTable(ed)->colW[1], 120.0);
        ed->clearSelection();
        PictureItem *pic = pictureOnSlide(w, dir);
        QVERIFY(pic);
        QVERIFY(shown(QStringLiteral("Picture Format")));
        QVERIFY(!shown(QStringLiteral("Table Design")));
        ed->clearSelection();
        QVERIFY(!shown(QStringLiteral("Picture Format")));
    }

    // A picture is cropped by its handles: the crop starts with the Crop button, the hidden part of the picture is kept, and the whole crop
    // is one step that undoes. Enter ends it, or a click away; Esc takes it back.
    void pictureCropIsOneStepWithEnterAndEsc()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        PictureItem *pic = pictureOnSlide(w, dir);
        QVERIFY(pic);
        const QString id = pic->id;
        const QRectF frame = pic->rect, whole = pic->imgRect;
        const int steps = ed->undoStack()->count();
        QVERIFY(command(w, "pic.crop"));
        QCOMPARE(ed->cropItem, id);
        // Two drags of two handles, as the canvas makes them.
        for (int drag = 0; drag < 2; ++drag) {
            PictureItem *p = thePicture(ed);
            ed->beginCropChange(QStringLiteral("Crop"));
            if (drag == 0) {
                p->rect.setLeft(p->rect.left() + 30);
                p->imgRect.translate(-30, 0);
            } else {
                p->rect.setBottom(p->rect.bottom() - 10);
            }
            ed->endChange();
        }
        QCOMPARE(ed->undoStack()->count(), steps);   // nothing is a step until the crop is done
        QTest::keyClick(w.canvas(), Qt::Key_Return);
        QVERIFY(ed->cropItem.isEmpty());
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QCOMPARE(ed->undoStack()->undoText(), QStringLiteral("Crop"));
        QCOMPARE(thePicture(ed)->rect.width(), frame.width() - 30);
        QCOMPARE(thePicture(ed)->rect.height(), frame.height() - 10);
        QCOMPARE(thePicture(ed)->imgRect.size(), whole.size());   // the picture itself keeps its size
        ed->undo();
        QCOMPARE(thePicture(ed)->rect, frame);
        QCOMPARE(thePicture(ed)->imgRect, whole);
        ed->redo();
        QCOMPARE(thePicture(ed)->rect.width(), frame.width() - 30);
        // Esc: the crop that was begun is taken back whole, and leaves no step.
        const QRectF cropped = thePicture(ed)->rect;
        const int stepsNow = ed->undoStack()->count();
        ed->select(id);
        QVERIFY(command(w, "pic.crop"));
        ed->beginCropChange(QStringLiteral("Crop"));
        thePicture(ed)->rect.setRight(thePicture(ed)->rect.right() - 40);
        ed->endChange();
        QTest::keyClick(w.canvas(), Qt::Key_Escape);
        QVERIFY(ed->cropItem.isEmpty());
        QCOMPARE(thePicture(ed)->rect, cropped);
        QCOMPARE(ed->undoStack()->count(), stepsNow);
        QCOMPARE(ed->selection(), QStringList{id});
        // Choosing something else ends it too, keeping the crop.
        QVERIFY(command(w, "pic.crop"));
        ed->beginCropChange(QStringLiteral("Crop"));
        thePicture(ed)->rect.setRight(thePicture(ed)->rect.right() - 20);
        ed->endChange();
        ed->clearSelection();
        QVERIFY(ed->cropItem.isEmpty());
        QCOMPARE(thePicture(ed)->rect.width(), cropped.width() - 20);
        QCOMPARE(ed->undoStack()->count(), stepsNow + 1);
        ed->undo();   // the crop is one step; undo is not stuck inside it
        QCOMPARE(thePicture(ed)->rect, cropped);
        // Undo while cropping takes the crop back; another command ends the crop, keeping it, and then does its own work.
        ed->select(id);
        QVERIFY(command(w, "pic.crop"));
        ed->beginCropChange(QStringLiteral("Crop"));
        thePicture(ed)->rect.setRight(thePicture(ed)->rect.right() - 25);
        ed->endChange();
        QTRY_VERIFY(w.act(QStringLiteral("edit.undo"))->isEnabled());   // the window's commands follow the editor a moment later
        QVERIFY(command(w, "edit.undo"));
        QVERIFY(ed->cropItem.isEmpty());
        QCOMPARE(thePicture(ed)->rect, cropped);
        const int before = ed->undoStack()->index();   // steps taken (a step that was undone is in the way of the next one, and is dropped)
        QVERIFY(command(w, "pic.crop"));
        ed->beginCropChange(QStringLiteral("Crop"));
        thePicture(ed)->rect.setRight(thePicture(ed)->rect.right() - 25);
        ed->endChange();
        QVERIFY(command(w, "arr.flipH"));
        QVERIFY(ed->cropItem.isEmpty());
        QVERIFY(thePicture(ed)->flipH);
        QCOMPARE(ed->undoStack()->index(), before + 2);
        ed->undo();
        QVERIFY(!thePicture(ed)->flipH);
        QCOMPARE(thePicture(ed)->rect.width(), cropped.width() - 25);
    }

    // The same with the mouse: a handle of the frame is dragged in, and a drag inside moves the picture in its frame; Enter ends the crop, which
    // is one step.
    void pictureCropByDraggingTheHandles()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        PictureItem *pic = pictureOnSlide(w, dir);
        QVERIFY(pic);
        const QRectF frame = pic->rect, whole = pic->imgRect;
        const QPointF whereTheTopLeftIs = pic->transform().map(whole.topLeft());
        Canvas *canvas = w.canvas();
        QWidget *vp = canvas->viewport();
        const int steps = ed->undoStack()->count();
        QVERIFY(command(w, "pic.crop"));
        auto drag = [&](const QPointF &from, const QPointF &to) {
            const QPoint a = canvas->pageToView(from).toPoint(), b = canvas->pageToView(to).toPoint();
            QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, a);
            QTest::mouseMove(vp, a + (b - a) / 3);
            QTest::mouseMove(vp, a + (b - a) * 2 / 3);
            QTest::mouseMove(vp, b);
            QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, b);
        };
        // The right edge in by 30 points, then the top edge down by 15.
        drag(QPointF(frame.right(), frame.center().y()), QPointF(frame.right() - 30, frame.center().y()));
        QVERIFY(std::abs(thePicture(ed)->rect.width() - (frame.width() - 30)) < 2);
        drag(QPointF(thePicture(ed)->rect.center().x(), frame.top()), QPointF(thePicture(ed)->rect.center().x(), frame.top() + 15));
        QVERIFY(std::abs(thePicture(ed)->rect.height() - (frame.height() - 15)) < 2);
        // The picture stayed where it was on the slide while the frame closed in.
        QVERIFY((thePicture(ed)->transform().map(thePicture(ed)->imgRect.topLeft()) - whereTheTopLeftIs).manhattanLength() < 0.01);
        QCOMPARE(thePicture(ed)->imgRect.size(), whole.size());
        // A drag inside the frame moves the picture in it.
        const QPointF inside = thePicture(ed)->rect.center();
        drag(inside, inside + QPointF(-6, 0));
        QVERIFY(thePicture(ed)->transform().map(thePicture(ed)->imgRect.topLeft()).x() < whereTheTopLeftIs.x() - 3);
        QCOMPARE(ed->cropItem, thePicture(ed)->id);
        QCOMPARE(ed->undoStack()->count(), steps);   // still one crop in progress
        QTest::keyClick(canvas, Qt::Key_Enter);
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QVERIFY(ed->cropItem.isEmpty());
        ed->undo();
        QCOMPARE(thePicture(ed)->rect, frame);
        QCOMPARE(thePicture(ed)->imgRect, whole);
        // A click on the empty slide ends a crop too.
        ed->select(thePicture(ed)->id);
        QVERIFY(command(w, "pic.crop"));
        drag(QPointF(frame.right(), frame.center().y()), QPointF(frame.right() - 20, frame.center().y()));
        const QPoint away = canvas->pageToView(QPointF(8, 8)).toPoint();
        QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, away);
        QVERIFY(ed->cropItem.isEmpty());
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QVERIFY(std::abs(thePicture(ed)->rect.width() - (frame.width() - 20)) < 2);
    }

    // Aspect Ratio crops the frame to the ratio around its middle, the picture staying where it is on the slide; Fill and Fit make the
    // picture cover or fit in the frame; Clear Crop shows all of it; Crop to Shape trims it to a shape. Each is one step.
    void pictureCropAspectRatioFillFitAndShape()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        PictureItem *pic = pictureOnSlide(w, dir);
        QVERIFY(pic);
        const QRectF frame = pic->rect;   // 150 by 75: the 200 by 100 pixels at the screen's 96 to the inch
        QCOMPARE(frame.size(), QSizeF(150, 75));
        const QPointF middle = frame.center();
        const QPointF whereTheTopLeftIs = pic->transform().map(pic->imgRect.topLeft());
        QVERIFY(command(w, "pic.aspect.1x1"));
        QCOMPARE(thePicture(ed)->rect.size(), QSizeF(75, 75));
        QCOMPARE(thePicture(ed)->rect.center(), middle);
        QCOMPARE(thePicture(ed)->transform().map(thePicture(ed)->imgRect.topLeft()), whereTheTopLeftIs);
        QCOMPARE(thePicture(ed)->imgRect.size(), QSizeF(150, 75));
        ed->undo();
        QCOMPARE(thePicture(ed)->rect, frame);
        QVERIFY(command(w, "pic.aspect.16x9"));
        QVERIFY(std::abs(thePicture(ed)->rect.width() / thePicture(ed)->rect.height() - 16.0 / 9) < 1e-6);
        QCOMPARE(thePicture(ed)->rect.height(), 75.0);   // the frame is wider than 16:9: its height stays and the width goes down
        ed->undo();
        QVERIFY(command(w, "pic.aspect.9x16"));
        QVERIFY(std::abs(thePicture(ed)->rect.width() / thePicture(ed)->rect.height() - 9.0 / 16) < 1e-6);
        QCOMPARE(thePicture(ed)->rect.height(), 75.0);
        // Fill: the picture covers the frame (a crop from the middle); Fit: it is all in the frame.
        ed->undo();
        ed->beginChange(QStringLiteral("Frame"));
        thePicture(ed)->rect = QRectF(frame.topLeft(), QSizeF(100, 100));
        thePicture(ed)->imgRect = QRectF(0, 0, 100, 100);
        ed->endChange();
        QVERIFY(command(w, "pic.fill"));
        QCOMPARE(thePicture(ed)->imgRect.height(), 100.0);
        QCOMPARE(thePicture(ed)->imgRect.width(), 200.0);
        QCOMPARE(thePicture(ed)->imgRect.center(), QPointF(50, 50));
        QVERIFY(command(w, "pic.fit"));
        QCOMPARE(thePicture(ed)->imgRect.width(), 100.0);
        QCOMPARE(thePicture(ed)->imgRect.height(), 50.0);
        QVERIFY(command(w, "pic.fill"));
        QVERIFY(command(w, "pic.clearCrop"));
        QCOMPARE(thePicture(ed)->rect.size(), QSizeF(200, 100));
        QCOMPARE(thePicture(ed)->imgRect, QRectF(0, 0, 200, 100));
        // Crop to Shape.
        w.cropPictureToShape(QStringLiteral("ellipse"));
        QCOMPARE(thePicture(ed)->maskShape, QStringLiteral("ellipse"));
        ed->undo();
        QCOMPARE(thePicture(ed)->maskShape, QStringLiteral("rect"));
        w.cropPictureToShape(QStringLiteral("ellipse"));
        QCOMPARE(ed->undoStack()->undoText(), QStringLiteral("Crop to Shape"));
    }

    // Compress Pictures (as in JeffPub): the box asks for a target; a large picture shown small is made smaller, in the picture and in the file saved, and Undo gives it back.
    void compressPicturesMakesALargePictureSmallerInTheSavedFile()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        QImage noise(600, 600, QImage::Format_RGB32);
        QRandomGenerator rng(7);
        for (int y = 0; y < noise.height(); ++y)
            for (int x = 0; x < noise.width(); ++x) noise.setPixel(x, y, rng.generate() | 0xFF000000u);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        noise.save(&buf, "PNG");
        auto pic = std::make_shared<PictureItem>();
        pic->imageId = ed->doc()->addImage(png, "png");
        pic->rect = QRectF(100, 100, 100, 100);
        pic->imgRect = QRectF(0, 0, 100, 100);
        ed->addItem(pic, true);
        const QString original = pic->imageId;
        const qsizetype before = deck::exportPresentation(*ed->doc()).size();
        // The box is answered as it appears (Web), and the note of how much was saved is closed.
        bool boxSeen = false;
        auto answer = std::make_shared<std::function<void(int)>>();
        *answer = [&boxSeen, answer](int tries) {
            QTimer::singleShot(20, [&boxSeen, answer, tries] {
                QWidget *top = QApplication::activeModalWidget();
                if (top && top->objectName() == QLatin1String("compressPicturesDialog")) {
                    boxSeen = true;
                    top->findChild<QComboBox *>(QStringLiteral("compressTarget"))->setCurrentIndex(2);
                    static_cast<QDialog *>(top)->accept();
                } else if (auto *note = qobject_cast<QMessageBox *>(top)) {
                    note->accept();
                    return;
                }
                if (tries > 0) (*answer)(tries - 1);
            });
        };
        (*answer)(500);
        QVERIFY(command(w, "pic.compress"));
        QVERIFY(boxSeen);
        QVERIFY(ed->doc()->item(pic->id) != nullptr);
        QVERIFY(static_cast<PictureItem *>(ed->doc()->item(pic->id))->imageId != original);
        QVERIFY(ed->doc()->image(static_cast<PictureItem *>(ed->doc()->item(pic->id))->imageId).width() <= 140);
        const qsizetype after = deck::exportPresentation(*ed->doc()).size();
        QVERIFY2(after < before / 4, qPrintable(QStringLiteral("%1 bytes before, %2 after").arg(before).arg(after)));
        ed->undo();
        QCOMPARE(static_cast<PictureItem *>(ed->doc()->item(pic->id))->imageId, original);
    }

    // A crop is saved as the formats have it and read back the same: a:srcRect on the picture's blip and the shape's geometry in a .pptx,
    // fo:clip in an .odp (which draws a picture cropped to a shape into the picture itself).
    void pictureCropIsSavedAndReadBack()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        PictureItem *pic = pictureOnSlide(w, dir);
        QVERIFY(pic);
        // Trimmed 40 off the left, 10 off the top, and 20 off the bottom of a picture 200 by 100, and to an ellipse.
        ed->beginChange(QStringLiteral("Crop"));
        pic->rect = QRectF(pic->rect.left() + 40, pic->rect.top() + 10, 160, 70);
        pic->imgRect = QRectF(-40, -10, 200, 100);
        ed->endChange();
        w.cropPictureToShape(QStringLiteral("ellipse"));
        const QRectF frame = thePicture(ed)->rect, whole = thePicture(ed)->imgRect;
        const QString slide = savedSlideXml(*ed->doc());
        QVERIFY(slide.contains(QStringLiteral("<a:srcRect l=\"20000\" t=\"10000\" b=\"20000\"/>")));
        QVERIFY(slide.contains(QStringLiteral("<a:prstGeom prst=\"ellipse\">")));
        auto back = savedAndRead(*ed->doc(), false);
        QVERIFY(back);
        const PictureItem *p = firstPicture(*back);
        QVERIFY(p);
        QCOMPARE(p->maskShape, QStringLiteral("ellipse"));
        QCOMPARE(p->rect.size(), frame.size());
        QVERIFY(std::abs(p->imgRect.left() - whole.left()) < 0.01 && std::abs(p->imgRect.top() - whole.top()) < 0.01);
        QVERIFY(std::abs(p->imgRect.width() - whole.width()) < 0.01 && std::abs(p->imgRect.height() - whole.height()) < 0.01);
        // The .odp: the crop of a picture with the usual shape.
        ed->beginChange(QStringLiteral("Square"));
        thePicture(ed)->maskShape = QStringLiteral("rect");
        ed->endChange();
        back = savedAndRead(*ed->doc(), true);
        QVERIFY(back);
        p = firstPicture(*back);
        QVERIFY(p);
        QVERIFY(std::abs(p->rect.width() - frame.width()) < 0.1 && std::abs(p->rect.height() - frame.height()) < 0.1);
        QVERIFY(std::abs(p->imgRect.left() - whole.left()) < 0.2 && std::abs(p->imgRect.top() - whole.top()) < 0.2);
        QVERIFY(std::abs(p->imgRect.width() - whole.width()) < 0.2 && std::abs(p->imgRect.height() - whole.height()) < 0.2);
        // Cropped to a shape, an .odp keeps what the slide shows: a picture that is round at the corners shows nothing there.
        ed->beginChange(QStringLiteral("Round"));
        thePicture(ed)->maskShape = QStringLiteral("ellipse");
        ed->endChange();
        back = savedAndRead(*ed->doc(), true);
        QVERIFY(back);
        QVERIFY(firstPicture(*back));
    }
    // The HTML a JeffCrunch copy puts on the clipboard (the same styles as CrunchWindow::htmlOfClip writes; the Crunch test pastes a real copy), with a merged cell as another program's page has it.
    static QString cellsHtml()
    {
        return QStringLiteral("<html><body><table><tr>"
                              "<td style=\"font-weight:bold;background:#ffff00;color:#ff0000;font-family:'Courier New';font-size:14pt;text-align:center;border-left:1px solid #000000;border-bottom:3px double #0000ff;\">Total</td>"
                              "<td style=\"text-align:right;\">1,234.50</td><td rowspan=\"2\" style=\"background:#00ff00;\">tall</td></tr>"
                              "<tr><td colspan=\"2\">wide</td></tr></table></body></html>");
    }
    static void putCells(const QString &html = cellsHtml())
    {
        auto *mime = new QMimeData;
        mime->setHtml(html);
        mime->setText(QStringLiteral("Total\t1,234.50\ttall\nwide\t\t\n"));
        QApplication::clipboard()->setMimeData(mime);
    }

    // Cells copied from JeffCrunch (or a table from a document) pasted on a slide are a table with their fonts, fills, borders, and merges, as one step; the table saves and opens with them.
    void pastedCellsLandOnTheSlideAsATable()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        QVERIFY(!theTable(ed));
        putCells();
        QVERIFY(command(w, "edit.paste"));
        TableItem *t = theTable(ed);
        QVERIFY(t);
        QCOMPARE(t->rows, 2);
        QCOMPARE(t->cols, 3);
        QCOMPARE(cellText(ed, 0, 1), QStringLiteral("1,234.50"));
        QCOMPARE(t->cell(0, 0).fill.color, ColorRef::rgb(QColor("#ffff00")));
        QCOMPARE(t->cell(0, 0).border.bottom.compound, Stroke::Double);
        QCOMPARE(t->cell(0, 0).border.left.width, 0.75);
        QCOMPARE(t->cell(0, 2).rowSpan, 2);
        QVERIFY(t->cell(1, 2).covered);
        QCOMPARE(t->cell(1, 0).colSpan, 2);
        QVERIFY(cellIsBold(ed, 0, 0));
        QTextCursor cur(ed->doc()->storyDoc(t->cell(0, 0).storyId));
        cur.setPosition(1);
        QCOMPARE(cur.charFormat().fontFamilies().toStringList().value(0), QStringLiteral("Courier New"));
        QCOMPARE(cur.charFormat().fontPointSize(), 14.0);
        const QSizeF page = ed->doc()->pageSize();
        QVERIFY(t->rect.left() >= 0 && t->rect.right() <= page.width() && t->rect.width() <= page.width() * 0.8 + 0.01);
        QCOMPARE(ed->selection(), QStringList{t->id});
        // The saved presentation keeps the fills, the merges, the borders, the fonts, the widths, and the text.
        const auto back = savedAndRead(*ed->doc(), false);
        QVERIFY(back);
        const TableItem *bt = firstTable(*back);
        QVERIFY(bt);
        QCOMPARE(bt->rows, 2);
        QCOMPARE(bt->cols, 3);
        QCOMPARE(bt->cell(0, 2).rowSpan, 2);
        QCOMPARE(bt->cell(1, 0).colSpan, 2);
        QCOMPARE(bt->cell(0, 0).fill.color, ColorRef::rgb(QColor("#ffff00")));
        QCOMPARE(bt->cell(0, 2).fill.color, ColorRef::rgb(QColor("#00ff00")));
        QVERIFY(std::abs(bt->cell(0, 0).border.left.width - 0.75) < 0.05);
        QCOMPARE(bt->cell(0, 0).border.left.color, ColorRef::rgb(QColor("#000000")));
        QVERIFY(std::abs(bt->cell(0, 0).border.bottom.width - 2.25) < 0.05);
        QCOMPARE(bt->cell(0, 0).border.bottom.color, ColorRef::rgb(QColor("#0000ff")));
        for (int c = 0; c < 3; ++c) QVERIFY(std::abs(bt->colW[c] - t->colW[c]) < 0.5);
        QCOMPARE(back->storyDoc(bt->cell(0, 0).storyId)->toPlainText(), QStringLiteral("Total"));
        QCOMPARE(back->storyDoc(bt->cell(0, 1).storyId)->toPlainText(), QStringLiteral("1,234.50"));
        QCOMPARE(back->storyDoc(bt->cell(1, 0).storyId)->toPlainText(), QStringLiteral("wide"));
        QTextCursor bc(back->storyDoc(bt->cell(0, 0).storyId));
        bc.setPosition(1);
        QCOMPARE(bc.charFormat().fontFamilies().toStringList().value(0), QStringLiteral("Courier New"));
        QCOMPARE(bc.charFormat().fontPointSize(), 14.0);
        QVERIFY(bc.charFormat().fontWeight() >= QFont::Bold);
        // One step.
        ed->undo();
        QVERIFY(!theTable(ed));
        ed->redo();
        QVERIFY(theTable(ed));
    }

    // Cells pasted while a table cell is being typed in fill the cells from that one on, with their look; what is past the table's edge is left out, and said.
    void pastedCellsFillTheTableBeingEdited()
    {
        DeckWindow w;
        tableOnSlide(w, 2, 2);
        Editor *ed = w.editor();
        TableItem *t = theTable(ed);
        const QString id = t->id;
        QString said;
        QObject::connect(ed, &Editor::status, &w, [&said](const QString &m) { said = m; });
        ed->beginTextEdit(id, -1, 1, 0);
        putCells();
        QVERIFY(command(w, "edit.paste"));
        t = theTable(ed);
        QCOMPARE(t->id, id);
        QCOMPARE(cellText(ed, 1, 0), QStringLiteral("Total"));
        QCOMPARE(cellText(ed, 1, 1), QStringLiteral("1,234.50"));
        QCOMPARE(cellText(ed, 0, 0), QStringLiteral("A1"));   // (above the cell: as it was)
        QCOMPARE(t->cell(1, 0).fill.color, ColorRef::rgb(QColor("#ffff00")));
        QVERIFY(said.contains(QStringLiteral("did not fit")));
        ed->undo();
        QCOMPARE(cellText(ed, 1, 0), QStringLiteral("B1"));
        QVERIFY(theTable(ed)->cell(1, 0).fill.color != ColorRef::rgb(QColor("#ffff00")));
    }

    static QString slideWords(Editor *ed)
    {
        QString out;
        for (const auto &it : ed->doc()->pages[ed->currentPage()]->items)
            if (it->type() == ItemType::Text)
                if (QTextDocument *d = ed->doc()->storyDoc(static_cast<TextItem *>(it.get())->storyId)) out += d->toPlainText() + QLatin1Char('\n');
        return out;
    }

    // Paste Special lists the table among the forms of the clipboard and still offers its words as text only; choosing that pastes the words and makes no table. A table too big for the bounds
    // pastes as its words, and Paste Special's table choice then says nothing was pasted and does not try again.
    void pasteSpecialStillOffersPlainTextForCells()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        putCells();
        withDialog([&w] { w.act(QStringLiteral("edit.pasteSpecial"))->trigger(); }, QStringLiteral("pasteSpecialDialog"), [](QDialog *d) {
            auto *list = d->findChild<QListWidget *>(QStringLiteral("pasteSpecialList"));
            QVERIFY(list);
            QVERIFY(list->count() >= 4);
            QVERIFY(list->item(0)->text().contains(QStringLiteral("source formatting")));
            QVERIFY(list->item(1)->text().contains(QStringLiteral("text only")));
            QVERIFY(list->item(3)->text().contains(QStringLiteral("table")));
            list->setCurrentRow(1);
        });
        QVERIFY(!theTable(ed));
        QVERIFY2(slideWords(ed).contains(QStringLiteral("Total")) && slideWords(ed).contains(QStringLiteral("1,234.50")), qPrintable(slideWords(ed)));
        ed->undo();
        QVERIFY(command(w, "edit.pasteText"));
        QVERIFY(!theTable(ed));
        QVERIFY(slideWords(ed).contains(QStringLiteral("Total")));
        ed->undo();
        // A table too big for the bounds is its words.
        QString big = QStringLiteral("<table>");
        for (int r = 0; r < 1001; ++r) big += QStringLiteral("<tr><td>x</td><td>y</td></tr>");
        big += QStringLiteral("</table>");
        putCells(big);
        QString said;
        QObject::connect(ed, &Editor::status, &w, [&said](const QString &m) { said = m; });
        QVERIFY(command(w, "edit.paste"));
        QVERIFY(!theTable(ed));
        QVERIFY(said.contains(QStringLiteral("too big")));
        QVERIFY(slideWords(ed).contains(QStringLiteral("Total")));   // (the clipboard's words)
        ed->undo();
        // Paste Special's table choice, with more rows than a table holds: one message, nothing pasted.
        QString rows = QStringLiteral("<table>");
        for (int r = 0; r < 300; ++r) rows += QStringLiteral("<tr><td>x</td><td>y</td></tr>");
        putCells(rows + QStringLiteral("</table>"));
        said.clear();
        const QString before = slideWords(ed);
        withDialog([&w] { w.act(QStringLiteral("edit.pasteSpecial"))->trigger(); }, QStringLiteral("pasteSpecialDialog"), [](QDialog *d) {
            d->findChild<QListWidget *>(QStringLiteral("pasteSpecialList"))->setCurrentRow(3);
        });
        QVERIFY(!theTable(ed));
        QVERIFY2(said.contains(QStringLiteral("nothing was pasted")), qPrintable(said));
        QCOMPARE(slideWords(ed), before);
    }

    // The most a paste makes (256 rows of 64 cells, with bold and a fill in each) is a few steps, not one for each cell; 1,000 rows of 64 are past what a table holds and paste as words at once.
    void aBigPasteIsFast()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        auto cellsOf = [](int rows) {
            QString html = QStringLiteral("<table>");
            for (int r = 0; r < rows; ++r) {
                html += QStringLiteral("<tr>");
                for (int c = 0; c < 64; ++c) html += QStringLiteral("<td style=\"font-weight:bold;background:#ffff00;\">%1</td>").arg(r * 64 + c);
                html += QStringLiteral("</tr>");
            }
            return html + QStringLiteral("</table>");
        };
        // (Counted work, not time: the editor says "changed" once for each step of the paste, and a paste that did its work cell by cell would say it for every one of the 16,384 cells.)
        putCells(cellsOf(256));
        QSignalSpy changes(ed, &Editor::changed);
        QVERIFY(command(w, "edit.paste"));
        qInfo("paste of 256 x 64 cells with bold and a fill: %d changes", int(changes.count()));
        QVERIFY(theTable(ed));
        QCOMPARE(theTable(ed)->rows, 256);
        QVERIFY2(changes.count() <= 8, qPrintable(QString::number(changes.count())));
        ed->undo();
        QVERIFY(!theTable(ed));
        putCells(cellsOf(1000));
        changes.clear();
        QVERIFY(command(w, "edit.paste"));
        qInfo("paste of 1000 x 64 cells (as words): %d changes", int(changes.count()));
        QVERIFY(!theTable(ed));
        QVERIFY2(changes.count() <= 8, qPrintable(QString::number(changes.count())));
    }

    // A picture of a JeffCrunch range pasted on a slide, when JO_SHOT_DIR names a folder.
    void pictureOfCellsPastedOnASlide()
    {
        if (qEnvironmentVariableIsEmpty("JO_SHOT_DIR")) return;
        jp::applyUiTheme(1);
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        w.editor()->doc()->pages[0]->items.clear();
        putCells(QStringLiteral("<html><body><table>"
                                "<tr><td style=\"font-weight:bold;background:#1f4e79;color:#ffffff;text-align:center;\">Region</td><td style=\"font-weight:bold;background:#1f4e79;color:#ffffff;text-align:center;\">Q1</td><td style=\"font-weight:bold;background:#1f4e79;color:#ffffff;text-align:center;\">Q2</td></tr>"
                                "<tr><td style=\"border-bottom:1px solid #808080;\">North</td><td style=\"text-align:right;border-bottom:1px solid #808080;\">$12,400.00</td><td style=\"text-align:right;color:#c00000;border-bottom:1px solid #808080;\">($1,250.50)</td></tr>"
                                "<tr><td style=\"background:#fff2cc;font-style:italic;\">South</td><td style=\"text-align:right;background:#fff2cc;\">$9,870.25</td><td style=\"text-align:right;background:#fff2cc;font-weight:bold;\">$15.5K</td></tr>"
                                "<tr><td style=\"font-family:'Courier New';border-top:3px double #000000;\">Total</td><td style=\"text-align:right;border-top:3px double #000000;\">$22,270.25</td><td style=\"text-align:right;border-top:3px double #000000;\">$14,249.50</td></tr>"
                                "</table></body></html>"));
        QVERIFY(command(w, "edit.paste"));
        QCoreApplication::processEvents();
        shotOf(&w, QStringLiteral("deck-pasted-cells"));
    }

private:
    // ---- what the Format pane's Effects page sets on a table, and whether a save keeps it

    // The Effects page, open on the window's selected table; its box or button by name.
    template<class T> static T *effectsControl(DeckWindow &w, const char *name)
    {
        w.formatSelection(FormatPane::Tab::Effects);
        return w.formatPane()->findChild<T *>(QString::fromLatin1(name));
    }

    // Sets one effect of the page the way a person does (its switch, or a preset): "shadow", "glow", "reflection", or "softEdge".
    static bool setEffectInPane(DeckWindow &w, const QString &which)
    {
        if (which == QLatin1String("softEdge")) {
            auto *box = effectsControl<QComboBox>(w, "softEdgePreset");
            if (!box) return false;
            box->setCurrentIndex(2);
            return true;
        }
        auto *on = effectsControl<QCheckBox>(w, which == QLatin1String("shadow") ? "shadowOn" : which == QLatin1String("glow") ? "glowOn" : "reflectionOn");
        if (!on) return false;
        on->click();
        return true;
    }

    static bool tableHasEffect(const TableItem &t, const QString &which)
    {
        return which == QLatin1String("shadow") ? t.fx.shadow.on : which == QLatin1String("glow") ? t.fx.glow.on : which == QLatin1String("reflection") ? t.fx.reflection.on : t.fx.softEdge > 0;
    }

    // Saves the window's file as .pptx or .odp (the program's own save, telling what an .odp leaves out), reads it again, and says what became of the effect:
    // "kept", "lost silently" (nothing in the reopened table, and no note), or "lost with a note".
    static QString whatBecameOf(OpenedTable &o, const QString &which, bool odp, QString *xmlOut = nullptr)
    {
        QStringList told;
        jp::setLossyStandIn([&told](const jp::LossyAsk &ask, bool *) {
            told = ask.lost;
            return jp::LossyChoice::SaveAnyway;
        });
        const auto reset = qScopeGuard([] { jp::setLossyStandIn({}); });
        const QString path = o.dir.filePath(odp ? QStringLiteral("e.odp") : QStringLiteral("e.pptx"));
        if (!o.w->saveTo(path, odp)) return QStringLiteral("save failed");
        if (xmlOut && !odp) *xmlOut = savedSlideXml(*o.w->editor()->doc());
        DeckWindow back;
        if (!back.openFile(path)) return QStringLiteral("open failed");
        const TableItem *bt = theTable(back.editor());
        if (!bt) return QStringLiteral("table gone");
        if (tableHasEffect(*bt, which)) return QStringLiteral("kept");
        QString mentioned;
        for (const QString &t : told)
            if (t.contains(which == QLatin1String("softEdge") ? QStringLiteral("soft") : which, Qt::CaseInsensitive)) mentioned = t;
        return mentioned.isEmpty() ? QStringLiteral("lost silently") : QStringLiteral("lost with a note");
    }

private Q_SLOTS:
    // Item 1 of the table-effects issue: each effect the Effects page offers, set on a table through the page, saved as .pptx and .odp, and read again.
    void tableEffectsSetInTheFormatPaneAreKeptOrToldWhenSaved()
    {
        QStringList table;
        for (const QString &which : {QStringLiteral("shadow"), QStringLiteral("glow"), QStringLiteral("reflection"), QStringLiteral("softEdge")}) {
            for (bool odp : {false, true}) {
                OpenedTable o;
                QVERIFY(openTableWith(o, QString()));
                QVERIFY2(setEffectInPane(*o.w, which), qPrintable(which));
                QVERIFY2(tableHasEffect(*o.table(), which), qPrintable(which + QStringLiteral(": the page did not set it")));
                const QString became = whatBecameOf(o, which, odp);
                QVERIFY2(became == QLatin1String("kept"), qPrintable(which + (odp ? QStringLiteral(" in .odp: ") : QStringLiteral(" in .pptx: ")) + became));
                table << which + (odp ? QStringLiteral(" in .odp: ") : QStringLiteral(" in .pptx: ")) + became;
            }
        }
        qInfo().noquote() << "TABLE EFFECTS\n" + table.join(QLatin1Char('\n'));
    }

    // The bytes of a saved slide's table properties: the effect list.
    static QString effectListOf(const QString &slide)
    {
        const int a = slide.indexOf(QStringLiteral("<a:effectLst")), b = slide.indexOf(QStringLiteral("</a:effectLst>"));
        // (kept markup comes with its namespace declaration)
        return a < 0 || b < a ? QString() : slide.mid(a, b - a).remove(QStringLiteral(" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\""));
    }

    // A glow, a reflection, and soft edges in a file's table are the shared values shapes have (drawn, set on the Effects page), and saving writes an effect the person has not
    // changed as the file had it (its theme color and every attribute), in the standard's order beside the shadow and the effects the values cannot hold (a blur).
    void tableGlowReflectionAndSoftEdgesOfAPptxAreHeldAndWrittenBack()
    {
        const QString glow = QStringLiteral("<a:glow rad=\"63500\"><a:schemeClr val=\"accent2\"><a:lumMod val=\"75000\"/><a:alpha val=\"60000\"/></a:schemeClr></a:glow>");
        const QString reflection = QStringLiteral("<a:reflection algn=\"bl\" blurRad=\"6350\" dir=\"5400000\" dist=\"12700\" endA=\"300\" endPos=\"35000\" rotWithShape=\"0\" stA=\"50000\" sy=\"-100000\"/>");
        const QString soft = QStringLiteral("<a:softEdge rad=\"38100\"/>");
        const QString blur = QStringLiteral("<a:blur rad=\"12700\"/>");
        auto d = deckWithTableProperties(QStringLiteral("<a:effectLst>") + blur + glow + QStringLiteral("<a:outerShdw blurRad=\"63500\" dist=\"38100\" dir=\"2700000\"><a:srgbClr val=\"123456\"/></a:outerShdw>") +
                                         reflection + soft + QStringLiteral("</a:effectLst>"));
        QVERIFY(d);
        const TableItem *t = firstTable(*d);
        QVERIFY(t);
        QVERIFY(t->fx.glow.on && std::abs(t->fx.glow.size - 5) < 0.01);
        QVERIFY(t->fx.reflection.on && std::abs(t->fx.reflection.size - 0.35) < 0.01 && std::abs(t->fx.reflection.distance - 1) < 0.01);
        QVERIFY(std::abs(t->fx.softEdge - 3) < 0.01);
        QVERIFY(t->fx.shadow.on);
        QVERIFY(t->keptEffects.contains(QStringLiteral("blur")) && !t->keptEffects.contains(QStringLiteral("glow")) && !t->keptEffects.contains(QStringLiteral("softEdge")));
        for (int pass = 0; pass < 2; ++pass) {   // (as read, and read again from what was saved)
            const QString list = effectListOf(savedSlideXml(*d));
            for (const QString &as : {blur, glow, reflection, soft}) QVERIFY2(list.contains(as), qPrintable(as + QStringLiteral(" IN ") + list));
            const QStringList order = {QStringLiteral("<a:blur"), QStringLiteral("<a:glow"), QStringLiteral("<a:outerShdw"), QStringLiteral("<a:reflection"), QStringLiteral("<a:softEdge")};
            for (qsizetype i = 1; i < order.size(); ++i) QVERIFY2(list.indexOf(order[i - 1]) < list.indexOf(order[i]), qPrintable(order[i]));
            auto back = savedAndRead(*d, false);
            QVERIFY(back);
            d = std::move(back);
        }
        // An effect the person changes is written from its value, the others as they were.
        auto edited = deckWithTableProperties(QStringLiteral("<a:effectLst>") + glow + reflection + QStringLiteral("</a:effectLst>"));
        QVERIFY(edited);
        TableItem *et = const_cast<TableItem *>(firstTable(*edited));
        et->fx.glow.size = 9;
        const QString list = effectListOf(savedSlideXml(*edited));
        QVERIFY(!list.contains(glow) && list.contains(QStringLiteral("rad=\"114300\"")) && list.contains(reflection));
        // Turned off, an effect is not written; two of one kind (which the value cannot hold) stay as the file had them.
        et->fx.glow.on = false;
        QVERIFY(!effectListOf(savedSlideXml(*edited)).contains(QStringLiteral("<a:glow")));
        auto twice = deckWithTableProperties(QStringLiteral("<a:effectLst>") + glow + glow + QStringLiteral("</a:effectLst>"));
        QVERIFY(twice);
        QVERIFY(!firstTable(*twice)->fx.glow.on);
        QCOMPARE(savedSlideXml(*twice).count(QStringLiteral("<a:glow")), 2);
        // The native form keeps what was read.
        TableItem copy;
        copy.fromJson(firstTable(*d)->toJson());
        QCOMPARE(copy.keptHeld, firstTable(*d)->keptHeld);
        QVERIFY(copy.fx.glow.on && copy.fx.reflection.on && copy.fx.softEdge > 0);
    }

    // The Format pane's Effects page sets a shadow on a table that has a preset shadow beside a reflection: the preset is replaced by the shadow set, and the reflection stays.
    void formatPaneShadowOnATableWithAPresetShadowAndAReflectionKeepsTheReflection()
    {
        OpenedTable o;
        QVERIFY(openTableWith(o, QStringLiteral("<a:effectLst><a:prstShdw prst=\"shdw5\" dist=\"38100\" dir=\"2700000\"><a:srgbClr val=\"123456\"/></a:prstShdw>"
                                                "<a:reflection blurRad=\"6350\" stA=\"50000\" endPos=\"35000\"/></a:effectLst>")));
        QVERIFY(setEffectInPane(*o.w, QStringLiteral("shadow")));
        QVERIFY(o.table()->fx.shadow.on);
        const QString xml = savedSlideXml(*o.w->editor()->doc());
        QVERIFY(!xml.contains(QStringLiteral("prstShdw")));
        QCOMPARE(xml.count(QStringLiteral("<a:outerShdw")), 1);
        QCOMPARE(xml.count(QStringLiteral("<a:reflection")), 1);
        // The same through a preset of the page.
        OpenedTable p;
        QVERIFY(openTableWith(p, QStringLiteral("<a:effectLst><a:prstShdw prst=\"shdw5\" dist=\"38100\" dir=\"2700000\"><a:srgbClr val=\"123456\"/></a:prstShdw></a:effectLst>")));
        effectsControl<QComboBox>(*p.w, "shadowPreset")->setCurrentIndex(1);
        const QString preset = savedSlideXml(*p.w->editor()->doc());
        QVERIFY(!preset.contains(QStringLiteral("prstShdw")) && preset.count(QStringLiteral("Shdw")) == 2);   // (the start and end of one)
    }

    // The Format pane's Effects page on a table whose file has a set of linked effects (a graph) that holds more than a shadow: the boxes that would replace it are off and say why, a
    // click changes nothing, and a save writes the graph as it was. A graph that holds only a shadow gives way to a shadow set there, as it does to Table Design's Shadow button, and
    // is not replaced by a glow, a reflection, or soft edges, which are off.
    void formatPaneLeavesATablesEffectGraphAloneAndSaysWhy()
    {
        const QString graph = QStringLiteral("<a:effectDag><a:outerShdw blurRad=\"63500\"><a:srgbClr val=\"123456\"/></a:outerShdw><a:blur rad=\"12700\"/></a:effectDag>");
        {
            OpenedTable o;
            QVERIFY(openTableWith(o, graph));
            QVERIFY(setEffectInPane(*o.w, QStringLiteral("shadow")));   // (the page is open)
            for (const char *name : {"shadowPreset", "glowPreset", "reflectionPreset", "softEdgePreset"}) QVERIFY2(!effectsControl<QComboBox>(*o.w, name)->isEnabled(), name);
            for (const char *name : {"shadowOn", "glowOn", "reflectionOn"}) QVERIFY2(!effectsControl<QCheckBox>(*o.w, name)->isEnabled(), name);
            auto *note = effectsControl<QLabel>(*o.w, "tableEffectsNote");
            QVERIFY(note && note->isVisibleTo(o.w->formatPane()) && note->text().contains(QStringLiteral("linked effects")));
            QVERIFY(!o.table()->fx.any());
            const QString xml = savedSlideXml(*o.w->editor()->doc());
            QCOMPARE(xml.count(QStringLiteral("effectDag")), 2);
            QVERIFY(xml.contains(QStringLiteral("<a:blur")) && xml.contains(QStringLiteral("123456")));
        }
        {
            OpenedTable o;
            QVERIFY(openTableWith(o, QStringLiteral("<a:effectDag><a:outerShdw blurRad=\"63500\"><a:srgbClr val=\"123456\"/></a:outerShdw></a:effectDag>")));
            effectsControl<QCheckBox>(*o.w, "shadowOn");
            QVERIFY(effectsControl<QComboBox>(*o.w, "shadowPreset")->isEnabled());
            QVERIFY(!effectsControl<QComboBox>(*o.w, "glowPreset")->isEnabled() && !effectsControl<QCheckBox>(*o.w, "glowOn")->isEnabled());
            QVERIFY(!effectsControl<QComboBox>(*o.w, "softEdgePreset")->isEnabled() && !effectsControl<QComboBox>(*o.w, "reflectionPreset")->isEnabled());
            QVERIFY(effectsControl<QLabel>(*o.w, "tableEffectsNote")->isVisibleTo(o.w->formatPane()));
            effectsControl<QComboBox>(*o.w, "shadowPreset")->setCurrentIndex(1);
            QVERIFY(o.table()->fx.shadow.on);
            const QString xml = savedSlideXml(*o.w->editor()->doc());
            QVERIFY(!xml.contains(QStringLiteral("effectDag")) && !xml.contains(QStringLiteral("123456")) && xml.count(QStringLiteral("<a:outerShdw")) == 1);
        }
        // A table with no graph has the boxes on and no note.
        OpenedTable plain;
        QVERIFY(openTableWith(plain, QString()));
        QVERIFY(effectsControl<QComboBox>(*plain.w, "glowPreset")->isEnabled());
        QVERIFY(!effectsControl<QLabel>(*plain.w, "tableEffectsNote")->isVisibleTo(plain.w->formatPane()));
    }

private:
    // A table with a set of linked effects (a graph) that holds a blur, and a shape beside it on the slide.
    static std::shared_ptr<ShapeItem> addShapeBesideTable(OpenedTable &o)
    {
        auto shape = std::make_shared<ShapeItem>();
        shape->name = QStringLiteral("Shape 1");
        shape->rect = QRectF(400, 60, 120, 80);
        o.w->editor()->addItem(shape);
        return shape;
    }
    static QString graphWithBlur() { return QStringLiteral("<a:effectDag><a:outerShdw blurRad=\"63500\"><a:srgbClr val=\"123456\"/></a:outerShdw><a:blur rad=\"12700\"/></a:effectDag>"); }
    static bool graphIsAsRead(const QString &xml) { return xml.count(QStringLiteral("effectDag")) == 2 && xml.contains(QStringLiteral("<a:blur")) && xml.contains(QStringLiteral("123456")); }

private Q_SLOTS:
    // A group that holds a table reaches the Shape Effects menu of the Shape Format tab: a glow from it changes the shape in the group, and a table whose effects are a graph is left as
    // read (saved with its graph), not given a glow that would replace it.
    void shapeEffectsMenuOnAGroupLeavesATableWithAGraphAlone()
    {
        OpenedTable o;
        QVERIFY(openTableWith(o, graphWithBlur()));
        auto shape = addShapeBesideTable(o);
        Editor *ed = o.w->editor();
        auto &items = ed->surfaceItems();
        ItemPtr table;
        for (const ItemPtr &it : items)
            if (it->type() == ItemType::Table) table = it;
        QVERIFY(table);
        auto g = std::make_shared<GroupItem>();
        g->name = QStringLiteral("Group 1");
        g->children = {table, shape};
        items.erase(std::remove_if(items.begin(), items.end(), [&](const ItemPtr &it) { return it == table || it == shape; }), items.end());
        g->syncRect();
        items.push_back(g);
        ed->select(g->id);
        QMenu *menu = nullptr;
        for (QToolButton *b : o.w->ribbon()->tab(QStringLiteral("Shape Format"))->findChildren<QToolButton *>())
            if (b->text() == QLatin1String("Shape Effects") && b->menu()) menu = b->menu();
        QVERIFY(menu);
        Q_EMIT menu->aboutToShow();
        QMenu *glow = nullptr;
        for (QAction *a : menu->actions())
            if (a->menu() && a->text() == QLatin1String("Glow")) glow = a->menu();
        QVERIFY(glow && glow->actions().size() > 2);
        QVERIFY2(graphIsAsRead(savedSlideXml(*ed->doc())), "the group with the table does not save its graph before the change");
        glow->actions()[2]->trigger();
        QVERIFY(shape->fx.glow.on);
        QVERIFY(!static_cast<TableItem *>(table.get())->fx.glow.on);
        const QString xml = savedSlideXml(*ed->doc());
        QVERIFY2(graphIsAsRead(xml), "the table's graph was not saved as read");
        QCOMPARE(xml.count(QStringLiteral("<a:glow")), 1);   // (the shape's)
    }

    // Taking an effect off a table gives one saved result whichever way it is done: the Shape Effects menu's "No Glow", the Effects page's box, and (for a shadow) Table Design's No
    // Shadow all take what the file had of that kind (an inner shadow beside the outer one), leave the other kinds, and Undo brings it back.
    void everyWayOfTakingAnEffectOffATableTakesTheKeptMarkupOfItsKind_data()
    {
        QTest::addColumn<QString>("route");
        QTest::addColumn<QString>("kind");
        // (a table's shadows from its file are kept whole, so its Shadow box is never checked to be unchecked)
        QTest::newRow("menu Glow") << QStringLiteral("menu") << QStringLiteral("Glow");
        QTest::newRow("pane Glow") << QStringLiteral("pane") << QStringLiteral("Glow");
        QTest::newRow("menu Shadow") << QStringLiteral("menu") << QStringLiteral("Shadow");
        QTest::newRow("table design Shadow") << QStringLiteral("design") << QStringLiteral("Shadow");
    }
    void everyWayOfTakingAnEffectOffATableTakesTheKeptMarkupOfItsKind()
    {
        QFETCH(QString, route);
        QFETCH(QString, kind);
        OpenedTable o;
        QVERIFY(openTableWith(o, QStringLiteral("<a:effectLst><a:blur rad=\"12700\"/><a:glow rad=\"63500\"><a:srgbClr val=\"112233\"/></a:glow>"
                                                "<a:innerShdw blurRad=\"63500\" dist=\"25400\" dir=\"5400000\"><a:srgbClr val=\"778899\"/></a:innerShdw>"
                                                "<a:outerShdw blurRad=\"50800\" dist=\"38100\" dir=\"2700000\"><a:srgbClr val=\"123456\"/></a:outerShdw></a:effectLst>")));
        Editor *ed = o.w->editor();
        const QString before = QString::fromUtf8(QJsonDocument(o.table()->toJson()).toJson());
        const QString glowTag = QStringLiteral("<a:glow"), shadowTag = QStringLiteral("Shdw");
        QVERIFY(savedSlideXml(*ed->doc()).count(glowTag) == 1 && savedSlideXml(*ed->doc()).count(shadowTag) == 4);
        if (route == QLatin1String("design")) {
            QAction *none = entryNamed(tableShadowMenu(*o.w), QStringLiteral("No Shadow"));
            QVERIFY(none && none->isEnabled());
            none->trigger();
        } else if (route == QLatin1String("menu")) {
            QMenu *menu = nullptr;
            for (QToolButton *b : o.w->ribbon()->tab(QStringLiteral("Shape Format"))->findChildren<QToolButton *>())
                if (b->text() == QLatin1String("Shape Effects") && b->menu()) menu = b->menu();
            QVERIFY(menu);
            Q_EMIT menu->aboutToShow();
            QAction *none = nullptr;
            for (QAction *top : menu->actions())
                if (top->menu() && top->text() == kind)
                    for (QAction *a : top->menu()->actions())
                        if (a->text() == QStringLiteral("No ") + kind) none = a;
            QVERIFY(none);
            none->trigger();
        } else {
            auto *on = effectsControl<QCheckBox>(*o.w, kind == QLatin1String("Glow") ? "glowOn" : "shadowOn");
            QVERIFY(on);
            QTRY_VERIFY(on->isChecked());
            on->click();
        }
        const QString xml = savedSlideXml(*ed->doc());
        if (kind == QLatin1String("Glow")) {
            QVERIFY2(!xml.contains(glowTag) && xml.count(shadowTag) == 4 && xml.contains(QStringLiteral("<a:blur")), qPrintable(xml));
        } else {
            QVERIFY2(!xml.contains(shadowTag) && xml.count(glowTag) == 1 && xml.contains(QStringLiteral("<a:blur")), qPrintable(xml));
        }
        // (what the file had of the kind is not held any more: a glow set again later is written from its value)
        if (kind == QLatin1String("Glow")) QVERIFY(!o.table()->keptHeld.contains(QStringLiteral("glow")));
        ed->undo();
        QCOMPARE(QString::fromUtf8(QJsonDocument(o.table()->toJson()).toJson()), before);
        QCOMPARE(savedSlideXml(*ed->doc()).count(glowTag), 1);
    }

    // The Effects page with a table that cannot take an effect and a shape selected together: what is set changes the shape, the table is left as read, and the preset boxes stay on for
    // the shape. The note shows with the text for what the table keeps, and hides when the selection moves to the shape.
    void formatPaneEffectsOnATableWithAGraphAndAShapeChangeOnlyTheShape()
    {
        OpenedTable o;
        QVERIFY(openTableWith(o, graphWithBlur()));
        auto shape = addShapeBesideTable(o);
        Editor *ed = o.w->editor();
        const QString tableId = o.table()->id;
        ed->select(QStringList{tableId, shape->id});
        auto *note = effectsControl<QLabel>(*o.w, "tableEffectsNote");
        QVERIFY(note && note->isVisibleTo(o.w->formatPane()));
        QVERIFY(note->text().contains(QStringLiteral("an effect set here would replace them")));
        QVERIFY(effectsControl<QComboBox>(*o.w, "glowPreset")->isEnabled() && effectsControl<QComboBox>(*o.w, "shadowPreset")->isEnabled());
        effectsControl<QComboBox>(*o.w, "glowPreset")->setCurrentIndex(0);
        effectsControl<QComboBox>(*o.w, "shadowPreset")->setCurrentIndex(1);
        QVERIFY(shape->fx.glow.on && shape->fx.shadow.on);
        QVERIFY(!o.table()->fx.any());
        QVERIFY2(graphIsAsRead(savedSlideXml(*ed->doc())), "the table's graph was not saved as read");
        ed->select(shape->id);
        QVERIFY(!note->isVisibleTo(o.w->formatPane()));
        ed->select(tableId);
        QVERIFY(note->isVisibleTo(o.w->formatPane()));
        // A graph that holds only a shadow: the note for that.
        OpenedTable p;
        QVERIFY(openTableWith(p, QStringLiteral("<a:effectDag><a:outerShdw blurRad=\"63500\"><a:srgbClr val=\"123456\"/></a:outerShdw></a:effectDag>")));
        auto *shadowNote = effectsControl<QLabel>(*p.w, "tableEffectsNote");
        QVERIFY(shadowNote->isVisibleTo(p.w->formatPane()) && shadowNote->text().contains(QStringLiteral("has a shadow in a set of linked effects")));
        // Folded, the Shadow section does not hide the note.
        p.w->formatPane()->frame()->page(int(FormatPane::Tab::Effects))->section(QStringLiteral("Shadow"))->setExpanded(false);
        QVERIFY(shadowNote->isVisibleTo(p.w->formatPane()));
    }

    // Nothing is made of what a file does not have: a table with no effects is saved with none, and the effects of shapes and pictures are saved as they were (one list each).
    void tablesWithNoEffectsAndShapesAreSavedAsBefore()
    {
        auto plain = deckWithTableProperties(QString());
        QVERIFY(plain);
        QVERIFY(!firstTable(*plain)->fx.any() && firstTable(*plain)->keptHeld.isEmpty());
        QVERIFY(!savedSlideXml(*plain).contains(QStringLiteral("effectLst")));
        QCOMPARE(savedSlideXml(*plain), savedSlideXml(*savedAndRead(*plain, false)));
        DeckWindow w;
        Editor *ed = w.editor();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(40, 40, 120, 80);
        shape->fx.glow.on = true;
        shape->fx.glow.size = 8;
        shape->fx.softEdge = 3;
        ed->addItem(shape);
        const QString xml = savedSlideXml(*ed->doc());
        QCOMPARE(xml.count(QStringLiteral("<a:effectLst>")), 1);
        QCOMPARE(xml.count(QStringLiteral("<a:glow")), 1);
        QCOMPARE(xml.count(QStringLiteral("<a:softEdge")), 1);
        QVERIFY(xml.indexOf(QStringLiteral("<a:glow")) < xml.indexOf(QStringLiteral("<a:softEdge")));
        auto back = savedAndRead(*ed->doc(), false);
        QVERIFY(back);
        QCOMPARE(effectListOf(savedSlideXml(*back)), effectListOf(xml));
    }

    // A file's effects that are huge, or many, are bounded where they are read: a radius past what a shape has is the most a shape has; the markup kept of one effect is counted in the
    // table's kept markup, and past it the effect is written from its value.
    void tableEffectsOfAHostileFileAreBounded()
    {
        auto d = deckWithTableProperties(QStringLiteral("<a:effectLst><a:glow rad=\"9999999999999\"><a:srgbClr val=\"123456\"/></a:glow><a:softEdge rad=\"9999999999999\"/>"
                                                        "<a:reflection blurRad=\"9999999999999\" dist=\"9999999999999\" stA=\"99999999\" endPos=\"99999999\"/></a:effectLst>"));
        QVERIFY(d);
        const TableItem *t = firstTable(*d);
        QVERIFY(t && t->fx.glow.on);
        QVERIFY(t->fx.glow.size <= 1584 && t->fx.softEdge <= 1584 && t->fx.reflection.blur <= 1584 && t->fx.reflection.distance <= 1584 && t->fx.reflection.size <= 1);
        // A glow carrying a huge amount of markup is read as a glow, and its markup is not kept.
        const QString big = QStringLiteral("<a:effectLst><a:glow rad=\"63500\"><a:srgbClr val=\"123456\"><a:alpha val=\"50000\" x=\"") + QString(2 * 1024 * 1024, QLatin1Char('x')) +
                            QStringLiteral("\"/></a:srgbClr></a:glow></a:effectLst>");
        auto large = deckWithTableProperties(big);
        QVERIFY(large);
        const TableItem *lt = firstTable(*large);
        QVERIFY(lt && lt->fx.glow.on);
        QVERIFY(lt->keptHeld.isEmpty());
        QVERIFY(savedSlideXml(*large).size() < 200 * 1024);
        // Very many effects of one kind are kept, within the table's kept markup.
        QString many = QStringLiteral("<a:effectLst>");
        for (int i = 0; i < 150000; ++i) many += QStringLiteral("<a:glow rad=\"1\"/>");
        many += QStringLiteral("</a:effectLst>");
        auto crowd = deckWithTableProperties(many);
        QVERIFY(crowd);
        QVERIFY(firstTable(*crowd)->keptEffects.size() <= (1 << 20));
        QVERIFY(!firstTable(*crowd)->fx.glow.on);
    }
};

JP_TEST_CLASS(DeckTableTests)
#include "tst_deck_tables.moc"
