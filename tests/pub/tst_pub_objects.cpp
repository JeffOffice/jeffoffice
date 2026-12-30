// JeffPub's tests of objects on the page: wrapping, inline objects, shapes, connectors, footnotes, and editing text.
#include "pubhelpers.h"
#include "core/wrapoutline.h"
#include "office/connectionsites.h"
#include <QAbstractItemModel>
#include <QAbstractButton>
#include <QListWidget>
#include <QElapsedTimer>
#include <QMessageBox>
#include <QTimer>
#include "canvas/canvasaccessible.h"
#include "app/lossywarning.h"
#include "app/findreplace.h"
#include "MSPUBCollector.h"
#include <librevenge/librevenge.h>

// A painter that ignores everything (the tests below watch only some calls).
struct QuietPainter : librevenge::RVNGDrawingInterface {
    void startDocument(const librevenge::RVNGPropertyList &propList) override {}
    void endDocument() override {}
    void setDocumentMetaData(const librevenge::RVNGPropertyList &propList) override {}
    void defineEmbeddedFont(const librevenge::RVNGPropertyList &propList) override {}
    void startPage(const librevenge::RVNGPropertyList &propList) override {}
    void endPage() override {}
    void startMasterPage(const librevenge::RVNGPropertyList &propList) override {}
    void endMasterPage() override {}
    void setStyle(const librevenge::RVNGPropertyList &propList) override {}
    void startLayer(const librevenge::RVNGPropertyList &propList) override {}
    void endLayer() override {}
    void startEmbeddedGraphics(const librevenge::RVNGPropertyList &propList) override {}
    void endEmbeddedGraphics() override {}
    void openGroup(const librevenge::RVNGPropertyList &propList) override {}
    void closeGroup() override {}
    void drawRectangle(const librevenge::RVNGPropertyList &propList) override {}
    void drawEllipse(const librevenge::RVNGPropertyList &propList) override {}
    void drawPolygon(const librevenge::RVNGPropertyList &propList) override {}
    void drawPath(const librevenge::RVNGPropertyList &) override {}
    void drawPolyline(const librevenge::RVNGPropertyList &propList) override {}
    void drawGraphicObject(const librevenge::RVNGPropertyList &propList) override {}
    void drawConnector(const librevenge::RVNGPropertyList &propList) override {}
    void endTextObject() override {}
    void startTableObject(const librevenge::RVNGPropertyList &propList) override {}
    void openTableRow(const librevenge::RVNGPropertyList &propList) override {}
    void closeTableRow() override {}
    void openTableCell(const librevenge::RVNGPropertyList &propList) override {}
    void closeTableCell() override {}
    void insertCoveredTableCell(const librevenge::RVNGPropertyList &propList) override {}
    void endTableObject() override {}
    void insertTab() override {}
    void insertSpace() override {}
    void insertText(const librevenge::RVNGString &text) override {}
    void insertLineBreak() override {}
    void insertField(const librevenge::RVNGPropertyList &propList) override {}
    void openOrderedListLevel(const librevenge::RVNGPropertyList &propList) override {}
    void openUnorderedListLevel(const librevenge::RVNGPropertyList &propList) override {}
    void closeOrderedListLevel() override {}
    void closeUnorderedListLevel() override {}
    void openListElement(const librevenge::RVNGPropertyList &propList) override {}
    void closeListElement() override {}
    void defineParagraphStyle(const librevenge::RVNGPropertyList &propList) override {}
    void openParagraph(const librevenge::RVNGPropertyList &propList) override {}
    void closeParagraph() override {}
    void defineCharacterStyle(const librevenge::RVNGPropertyList &propList) override {}
    void openSpan(const librevenge::RVNGPropertyList &propList) override {}
    void closeSpan() override {}
    void openLink(const librevenge::RVNGPropertyList &propList) override {}
    void closeLink() override {}
    void startTextObject(const librevenge::RVNGPropertyList &) override {}
};

class PubObjectsTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initPubTestCase(); }

    // Text Art's Word Justify widens the spaces and Letter Justify the gaps
    // between letters (Word Justify was left-aligned, and Letter Justify
    // stretched the letters, which is Stretch Justify).
    void textArtJustify()
    {
        jp::TextArtItem w;
        w.text = QStringLiteral("ab cd\nabcdefghijklmnopqrstuv");
        w.font = QStringLiteral("DejaVu Sans");
        // The top line's ink: how much there is, and how far it reaches.
        auto topLine = [&](int align) {
            w.align = align;
            const QPainterPath path = jp::textArtPath(w, QSizeF(600, 200));
            QImage img(600, 100, QImage::Format_Grayscale8);
            img.fill(255);
            QPainter p(&img);
            p.setRenderHint(QPainter::Antialiasing);
            p.fillPath(path, Qt::black);
            p.end();
            int ink = 0, right = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x)
                    if (img.pixelColor(x, y).value() < 128) { ++ink; right = std::max(right, x); }
            return std::make_pair(ink, right);
        };
        const auto left = topLine(0), word = topLine(3), letter = topLine(4), stretch = topLine(5);
        QVERIFY2(left.second < 300, qPrintable(QString::number(left.second)));
        for (const auto &j : {word, letter, stretch}) QVERIFY2(j.second > 540, qPrintable(QString::number(j.second)));
        // Moved, not widened: as much ink as left-aligned; stretched letters have far more.
        QVERIFY2(std::abs(word.first - left.first) < left.first / 20, qPrintable(QStringLiteral("%1 %2").arg(word.first).arg(left.first)));
        QVERIFY2(std::abs(letter.first - left.first) < left.first / 20, qPrintable(QStringLiteral("%1 %2").arg(letter.first).arg(left.first)));
        QVERIFY2(stretch.first > left.first * 1.5, qPrintable(QStringLiteral("%1 %2").arg(stretch.first).arg(left.first)));
    }

    // A line with nothing in it but objects set in the text is as tall as
    // the tallest of them inside its wrap distances: no text above or below
    // it, so the paragraph's font size and line spacing (1.0 or more) don't
    // change it. Publisher (Oct 11), a box 100 pt tall alone in a paragraph
    // of 12, 36, or 72 pt Arial, single, 1.5, or double spaced: the next
    // paragraph 2.88 + 100 + 2.88 lower; a box 20 pt tall gave 25.76, less
    // than the text's own line. With text in the line the descent stays.
    void inlineObjectAloneInLine()
    {
        using namespace jp;
        for (double size : {12.0, 36.0})
            for (double spacing : {100.0, 150.0})
                for (double h : {20.0, 100.0}) {
                    auto doc = Document::blank(QSizeF(612, 792));
                    auto t = std::make_shared<TextItem>();
                    t->rect = QRectF(72, 72, 200, 500);
                    t->insets = QMarginsF(0, 0, 0, 0);
                    t->storyId = doc->createStory(QStringLiteral("HH\n\nHH"));
                    QTextCursor c(doc->storyDoc(t->storyId));
                    c.select(QTextCursor::Document);
                    QTextCharFormat cf;
                    cf.setFontFamilies({QStringLiteral("Arial")});
                    cf.setFontPointSize(size);
                    c.mergeCharFormat(cf);
                    QTextBlockFormat bf;
                    bf.setTopMargin(0);
                    bf.setBottomMargin(0);
                    bf.setLineHeight(spacing, QTextBlockFormat::ProportionalHeight);
                    c.mergeBlockFormat(bf);
                    ShapeItem box;
                    box.rect = QRectF(400, 600, 24, h);
                    c.setPosition(3);   // the empty second paragraph
                    QTextCharFormat of = c.charFormat();
                    of.setProperty(tp::InlineObject, QString::fromUtf8(QJsonDocument(box.toJson()).toJson(QJsonDocument::Compact)));
                    c.insertText(QString(QChar::ObjectReplacementCharacter), of);
                    doc->pages[0]->items = {t};
                    LayoutCache cache;
                    const auto fl = cache.textFrame(*doc, *t, 1, RenderOptions());
                    const auto info = fl.layout->lineInfo(0);
                    const QString what = QStringLiteral("size %1 spacing %2 h %3").arg(size).arg(spacing).arg(h);
                    QCOMPARE(int(info.size()), 3);
                    const double line = 2.88 + h + 2.88;
                    QVERIFY2(std::abs(info[2].rect.top() - info[1].rect.top() - line) < 0.05, qPrintable(what + QStringLiteral(": the next line starts %1 below").arg(info[2].rect.top() - info[1].rect.top())));
                    QVERIFY2(std::abs(info[1].baseline - (info[1].rect.top() + line)) < 0.05, qPrintable(what + QStringLiteral(": baseline %1").arg(info[1].baseline - info[1].rect.top())));
                    const auto objects = fl.layout->inlineObjects();
                    QCOMPARE(int(objects.size()), 1);
                    QVERIFY2(std::abs(objects[0].rect.top() - (info[1].rect.top() + 2.88)) < 0.05, qPrintable(what));
                }
    }

    // A line of weight 0 is no line in Publisher: its picture and its PDF
    // (Oct 11, a text box, a rectangle, and a straight line of weight 0,
    // 0.25, and 0.75) show nothing for the 0, and the text sits where a box
    // with no line has it. JeffPub read it as a hairline, so a box whose line
    // was 0 had a border it never had, and saved it as a visible 0.25.
    void aLineOfWeightZeroIsNoLine()
    {
        using namespace jp;
        auto doc = Document::blank(QSizeF(300, 200));
        auto box = std::make_shared<TextItem>();
        box->rect = QRectF(20, 20, 100, 60);
        box->insets = QMarginsF(3, 3, 3, 3);
        box->storyId = doc->createStory(QStringLiteral("Hi"));
        box->stroke = Stroke::line(ColorRef::rgb(Qt::black), 0.00001);   // written as 0 EMU
        auto rect = std::make_shared<ShapeItem>();
        rect->shape = QStringLiteral("rect");
        rect->rect = QRectF(150, 20, 100, 60);
        rect->fill = Fill::none();
        rect->stroke = Stroke::line(ColorRef::rgb(Qt::black), 0.00001);
        doc->pages[0]->items.push_back(box);
        doc->pages[0]->items.push_back(rect);
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("zero-line.pub"));
        QString err;
        QVERIFY2(exportPublisher(*doc, path, &err), qPrintable(err));
        auto back = importPublisherFile(path, &err);
        QVERIFY2(back, qPrintable(err));
        int seen = 0;
        std::function<void(const Item &)> visit = [&](const Item &it) {
            if (it.type() == ItemType::Group) {
                for (const auto &c : static_cast<const GroupItem &>(it).children) visit(*c);
                return;
            }
            if (it.type() == ItemType::Text) {
                ++seen;
                const auto &t = static_cast<const TextItem &>(it);
                QVERIFY2(t.stroke.isNone(), qPrintable(QStringLiteral("text box line %1").arg(t.stroke.width)));
            } else if (it.type() == ItemType::Shape) {
                ++seen;
                const auto &sh = static_cast<const ShapeItem &>(it);
                QVERIFY2(sh.stroke.isNone(), qPrintable(QStringLiteral("shape line %1").arg(sh.stroke.width)));
            }
        };
        for (const auto &it : back->pages[0]->items) visit(*it);
        QVERIFY(seen >= 1);   // the text box (the rectangle, with no fill and no line, draws nothing)
    }

    // Publisher refuses ("cannot open the file") a publication with a shape
    // holding text whose shape chunk carries the text direction field (34) at
    // 0: every build saved one so since shapes could hold text (Oct 5), and
    // the saves of a rectangle, a star, and a callout with text all failed
    // alone (Oct 11). Without the field the file opens and the text sits
    // where JeffPub puts it. A text box leaves the field out unless its text
    // runs top to bottom, and so does a shape holding text.
    void aShapeHoldingTextHasNoTextDirectionField()
    {
        using namespace jp;
        auto doc = Document::blank(QSizeF(300, 200));
        auto sh = std::make_shared<ShapeItem>();
        sh->shape = QStringLiteral("rect");
        sh->rect = QRectF(20, 20, 200, 100);
        sh->fill = Fill::solid(ColorRef::rgb(QColor(250, 220, 120)));
        sh->stroke = Stroke::line(ColorRef::rgb(Qt::black), 1);
        sh->storyId = doc->createStory(QStringLiteral("Text in a rectangle"));
        doc->pages[0]->items.push_back(sh);
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("shape-text.pub"));
        QString err;
        QVERIFY2(exportPublisher(*doc, path, &err), qPrintable(err));
        const QByteArray c = cfb::readStream(path, QStringLiteral("Contents"));
        // The shape chunk's text id block (27:20) with the field after it (34:20).
        int ids = 0, withDirection = 0;
        for (qsizetype at = c.indexOf(QByteArray::fromHex("2720")); at >= 0; at = c.indexOf(QByteArray::fromHex("2720"), at + 1)) {
            if (c.size() < at + 8) break;
            ++ids;
            if (c.mid(at + 6, 2) == QByteArray::fromHex("3420")) ++withDirection;
        }
        QVERIFY2(ids >= 1, "the shape's text id");
        QVERIFY2(withDirection == 0, qPrintable(QStringLiteral("%1 of %2 text ids are followed by a 34:20 field").arg(withDirection).arg(ids)));
        // A box whose text runs top to bottom keeps it.
        auto doc2 = Document::blank(QSizeF(300, 200));
        auto tb = std::make_shared<TextItem>();
        tb->rect = QRectF(20, 20, 40, 150);
        tb->storyId = doc2->createStory(QStringLiteral("Spine"));
        tb->vertical = true;
        doc2->pages[0]->items.push_back(tb);
        const QString path2 = dir.filePath(QStringLiteral("spine.pub"));
        QVERIFY2(exportPublisher(*doc2, path2, &err), qPrintable(err));
        const QByteArray c2 = cfb::readStream(path2, QStringLiteral("Contents"));
        QVERIFY(c2.contains(QByteArray::fromHex("342002000000")));
    }

    // Publisher's freeforms hold no text, and
    // it refuses a file with a freeform that has a text id, as JeffPub saved
    // a star, a callout, or any shape other than a rectangle that held text
    // (Oct 11: "cannot open the file"). Such a shape is saved as the shape and
    // a text box over it, set where JeffPub sets the shape's text.
    void aShapeOtherThanARectangleHoldingTextIsSavedWithATextBox()
    {
        using namespace jp;
        for (const QString kind : {QStringLiteral("star5"), QStringLiteral("wedgeRoundRectCallout"), QStringLiteral("ellipse")}) {
            for (double angle : {0.0, 30.0}) {
                auto doc = Document::blank(QSizeF(400, 300));
                auto sh = std::make_shared<ShapeItem>();
                sh->shape = kind;
                sh->rect = QRectF(60, 40, 250, 150);
                sh->rotation = angle;
                sh->fill = Fill::solid(ColorRef::rgb(QColor(250, 220, 120)));
                sh->stroke = Stroke::line(ColorRef::rgb(Qt::black), 2);
                sh->valign = VAlign::Top;
                sh->storyId = doc->createStory(QStringLiteral("Words in the shape"));
                doc->pages[0]->items.push_back(sh);
                // Where JeffPub sets the first line: its left edge's page position.
                LayoutCache cache;
                PaintContext ctx;
                ctx.doc = doc.get();
                ctx.cache = &cache;
                QPointF origin;
                const auto lay = Renderer::shapeTextLayout(ctx, *sh, &origin);
                QVERIFY(lay);
                const QPointF want = sh->rect.topLeft() + origin + lay->lineInfo(0)[0].rect.topLeft();   // origin is in the shape's frame
                QTemporaryDir dir;
                const QString path = dir.filePath(QStringLiteral("shape-text.pub"));
                QString err;
                QVERIFY2(exportPublisher(*doc, path, &err), qPrintable(err));
                auto back = importPublisherFile(path, &err);
                QVERIFY2(back, qPrintable(err));
                int shapes = 0, boxes = 0;
                const TextItem *box = nullptr;
                walkItems(back->pages[0]->items, [&](const ItemPtr &it) {
                    if (it->type() == ItemType::Shape) {
                        ++shapes;
                        QVERIFY2(static_cast<const ShapeItem *>(it.get())->storyId.isEmpty(), "the shape holds no text");
                    }
                    if (it->type() == ItemType::Text) {
                        ++boxes;
                        box = static_cast<const TextItem *>(it.get());
                    }
                });
                QVERIFY2(shapes == 1 && boxes == 1, qPrintable(QStringLiteral("%1 angle %2: %3 shapes, %4 text boxes").arg(kind).arg(angle).arg(shapes).arg(boxes)));
                QCOMPARE(back->storyDoc(box->storyId)->toPlainText(), QStringLiteral("Words in the shape"));
                QVERIFY2(std::abs(box->rotation - angle) < 0.5, qPrintable(QString::number(box->rotation)));
                if (angle == 0) {
                    LayoutCache cache2;
                    const auto frame = cache2.textFrame(*back, *box, 1, RenderOptions());
                    const QPointF got = box->rect.topLeft() + frame.layout->lineInfo(0)[0].rect.topLeft();
                    QVERIFY2(std::abs(got.x() - want.x()) < 0.3 && std::abs(got.y() - want.y()) < 0.3,
                             qPrintable(QStringLiteral("%1: first line at %2,%3, JeffPub sets it at %4,%5").arg(kind).arg(got.x()).arg(got.y()).arg(want.x()).arg(want.y())));
                }
            }
        }
    }

    // A text box whose frame reaches into another's text area pushes that
    // text aside, even by less than a point: in Publisher's picture of a
    // newsletter's columns, a box 0.72 points into the next one had the
    // lines beside it start at its edge plus its wrap distance. Half a point
    // pushed nothing.
    void textBoxReachingIntoTheTextAreaWraps()
    {
        auto doc = Document::blank(QSizeF(612, 792));
        auto box = [&](const QRectF &r, const QString &text) {
            auto t = std::make_shared<TextItem>();
            t->rect = r;
            t->insets = QMarginsF(2.88, 2.88, 2.88, 2.88);
            t->storyId = doc->createStory(text);
            QTextCursor c(doc->storyDoc(t->storyId));
            c.select(QTextCursor::Document);
            QTextCharFormat f;
            f.setFontPointSize(8);
            c.mergeCharFormat(f);
            doc->pages[0]->items.push_back(t);
            return t;
        };
        auto column = box(QRectF(100, 100, 200, 100), QStringLiteral("The quick brown fox jumps over the lazy dog."));
        auto beside = box(QRectF(40, 100, 63.6, 100), QStringLiteral("Beside"));   // its edge at 103.6, 0.72 into the text area
        LayoutCache cache;
        RenderOptions opt;
        auto firstX = [&] { return cache.textFrame(*doc, *column, 1, opt).layout->lineInfo(0).value(0).rect.x(); };
        // The box's edge, 103.6, and its wrap distance, 2.88, from the column's left edge: 6.48.
        QVERIFY2(std::abs(firstX() - 6.48) < 0.01, qPrintable(QString::number(firstX())));
        beside->rect.setWidth(63.38);   // 0.5 in
        QVERIFY2(std::abs(firstX() - 2.88) < 0.01, qPrintable(QString::number(firstX())));
    }

    // The margins and vertical alignment set for a shape in Format Shape are kept through a save, with no text in it: they were written only
    // for a shape that held text, so an empty shape came back with a new shape's.
    void emptyShapeKeepsItsMarginsAndAnchorWhenSaved()
    {
        Editor ed;
        ed.setDocument(Document::blank(QSizeF(612, 792)));
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(72, 72, 200, 100);
        ed.addItem(s);
        QVERIFY(s->storyId.isEmpty());
        // As the dialog sets them.
        ed.change(QStringLiteral("Format Shape"), [&] {
            s->insets = QMarginsF(1, 2, 3, 4);
            s->valign = VAlign::Bottom;
        });
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("shape.jpub"));
        QString err;
        QVERIFY2(savePublication(*ed.doc(), path, QImage(), &err), qPrintable(err));
        auto back = loadPublication(path, &err);
        QVERIFY2(back, qPrintable(err));
        const ShapeItem *again = nullptr;
        for (const auto &it : back->pages[0]->items)
            if (it->type() == ItemType::Shape) again = static_cast<const ShapeItem *>(it.get());
        QVERIFY(again);
        QVERIFY(again->storyId.isEmpty());
        QCOMPARE(again->insets, QMarginsF(1, 2, 3, 4));
        QCOMPARE(int(again->valign), int(VAlign::Bottom));
    }

    // Insert > Text > Text Art lists every style, each drawn as "Aa". Chosen, a style makes a Text Art in that style, in the middle of the
    // page a third of the way down, and asks for its words with the old ones selected.
    void textArtFromTheRibbonIsPlacedAndAsksForItsWords()
    {
        jp::MainWindow w;
        jp::GalleryButton *gallery = nullptr;
        for (auto *g : w.findChildren<jp::GalleryButton *>())
            if (g->text() == QStringLiteral("Text Art")) gallery = g;
        QVERIFY(gallery);
        const auto &styles = jp::textArtStyles();
        const QVector<jp::GalleryItem> items = gallery->items();
        QCOMPARE(items.size(), styles.size());
        QCOMPARE(items[3].id, styles[3].id);
        QCOMPARE(items[3].tip, styles[3].name);
        QVERIFY(!items[3].icon.pixmap(QSize(64, 40)).toImage().isNull());
        QString asked, selected;
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d) return;
            asked = d->windowTitle();
            if (auto *edit = d->findChild<QPlainTextEdit *>()) selected = edit->textCursor().selectedText();
            d->reject();
        });
        Q_EMIT gallery->activated(styles[3].id);
        QCOMPARE(asked, QStringLiteral("Edit Text Art Text"));
        auto *art = dynamic_cast<jp::TextArtItem *>(w.editor()->single());
        QVERIFY(art);
        QCOMPARE(art->styleId, styles[3].id);
        QCOMPARE(art->font, styles[3].font);
        const QSizeF ps = w.editor()->doc()->pageSize();
        QCOMPARE(art->rect, QRectF(ps.width() / 2 - 144, ps.height() / 3, 288, 72));
        QCOMPARE(selected, art->text);
        QVERIFY(!art->text.isEmpty());
        w.editor()->undo();
        QVERIFY(!w.editor()->doc()->item(art->id));
    }

    // The Text Art gallery every app with pages shares: an item for each style, drawn as "Aa" in the document's colors, and a new
    // Text Art in the style an item names (the plain style for a name no style has).
    void textArtGalleryItemsAndNewTextArt()
    {
        jp::Editor ed;
        ed.setDocument(jp::Document::blank(QSizeF(612, 792)));
        const auto &styles = jp::textArtStyles();
        const QVector<jp::GalleryItem> items = jp::textArtGalleryItems(&ed);
        QCOMPARE(items.size(), styles.size());
        QSet<QString> seen;
        for (int i = 0; i < items.size(); ++i) {
            QCOMPARE(items[i].id, styles[i].id);
            QCOMPARE(items[i].tip, styles[i].name);
            QVERIFY(!seen.contains(items[i].id));
            seen.insert(items[i].id);
            QImage shown = items[i].icon.pixmap(QSize(64, 40)).toImage().convertToFormat(QImage::Format_ARGB32);
            bool drawn = false;
            for (int y = 0; y < shown.height() && !drawn; ++y)
                for (int x = 0; x < shown.width() && !drawn; ++x) drawn = qAlpha(shown.pixel(x, y)) > 0;
            QVERIFY2(drawn, qPrintable(items[i].id));
        }
        for (const auto &style : styles) {
            const std::shared_ptr<jp::TextArtItem> art = jp::newTextArt(style.id);
            QVERIFY(art);
            QCOMPARE(art->styleId, style.id);
            QCOMPARE(art->font, style.font);
            QCOMPARE(art->bold, style.bold);
            QCOMPARE(art->transform_, style.transform);
            QCOMPARE(int(art->fill.type), int(style.fill.type));
        }
        const std::shared_ptr<jp::TextArtItem> plain = jp::newTextArt(QStringLiteral("no such style"));
        QVERIFY(plain);
        QVERIFY(plain->styleId.isEmpty());
        QCOMPARE(plain->transform_, QStringLiteral("plain"));
        QVERIFY(!plain->text.isEmpty());
    }

    // Typing: AutoCorrect fixes a word when it ends, capitalizes sentences,
    // and smart quotes curl; each can be turned off in Options.
    void typingAutoCorrect()
    {
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        jp::Editor *ed = w.editor();
        auto box = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 72, 400, 200)));
        ed->addItem(box);
        ed->beginTextEdit(box->id);
        auto type = [&](const QString &s) { for (QChar c : s) ed->typeText(QString(c)); };
        type(QStringLiteral("teh cat said \"hi\" and i didnt mind. it's THursday (c) "));
        const QString got = ed->doc()->storyDoc(box->storyId)->toPlainText();
        QCOMPARE(got, QStringLiteral("The cat said “hi” and I didn’t mind. It’s Thursday © "));
        ed->endTextEdit();
        jp::Settings::get().setValue("proof/autocorrect", false);
        jp::Settings::get().setValue("proof/smartQuotes", false);
        auto plain = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 300, 400, 200)));
        ed->addItem(plain);
        ed->beginTextEdit(plain->id);
        type(QStringLiteral("teh \"x\" "));
        QCOMPARE(ed->doc()->storyDoc(plain->storyId)->toPlainText(), QStringLiteral("teh \"x\" "));
        ed->endTextEdit();
        jp::Settings::get().setValue("proof/autocorrect", true);
        jp::Settings::get().setValue("proof/smartQuotes", true);
        // New text boxes follow "hyphenate automatically in new text boxes".
        jp::Settings::get().setValue("edit/hyphenate", false);
        QVERIFY(!std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(0, 0, 50, 50)))->hyphenate);
        jp::Settings::get().setValue("edit/hyphenate", true);
        QVERIFY(std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(0, 0, 50, 50)))->hyphenate);
    }

    // The same lists as JeffWrite: the person's own entries, and the arrows and dots.
    void typingFollowsTheAutoCorrectLists()
    {
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        jp::Editor *ed = w.editor();
        auto box = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 72, 400, 200)));
        ed->addItem(box);
        ed->beginTextEdit(box->id);
        auto type = [&](const QString &s) { for (QChar c : s) ed->typeText(QString(c)); };
        type(QStringLiteral("go -> there... "));
        QCOMPARE(ed->doc()->storyDoc(box->storyId)->toPlainText(), QStringLiteral("Go → there… "));
        jp::Settings::get().setValue("proof/ac/replace/en", QStringList{QStringLiteral("brb\tbe right back")});
        type(QStringLiteral("brb teh "));
        const QString got = ed->doc()->storyDoc(box->storyId)->toPlainText();
        jp::Settings::get().setValue("proof/ac/replace/en", QStringList());
        QCOMPARE(got, QStringLiteral("Go → there… be right back teh "));
        ed->endTextEdit();
    }

    // Dragging across words selects whole words; dragging selected text
    // moves it (Options > Advanced).
    void textMouseSelectAndDrag()
    {
        jp::MainWindow w;
        w.resize(1200, 900);
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        auto box = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 72, 400, 100), QStringLiteral("alpha beta gamma delta")));
        box->hyphenate = false;
        ed->addItem(box);
        ed->beginTextEdit(box->id);
        jp::Canvas *cv = w.canvas();
        QTest::qWait(50);
        auto at = [&](int pos) {
            QTextCursor c = ed->cursor();
            c.setPosition(pos);
            ed->setCursor(c);
            return cv->caretViewRect().center().toPoint();
        };
        auto drag = [&](const QPoint &a, const QPoint &b) {
            QTest::mousePress(cv->viewport(), Qt::LeftButton, Qt::NoModifier, a);
            QMouseEvent mv(QEvent::MouseMove, QPointF(b), cv->viewport()->mapToGlobal(QPointF(b)), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(cv->viewport(), &mv);
            QTest::mouseRelease(cv->viewport(), Qt::LeftButton, Qt::NoModifier, b);
        };
        // Press in "beta", drag into "gamma": both words, whole.
        const QPoint from = at(8), to = at(13);
        drag(from, to);
        QCOMPARE(ed->cursor().selectedText(), QStringLiteral("beta gamma"));
        // Drag the selection to the end: it moves there.
        QTest::qWait(QApplication::doubleClickInterval() + 100);   // not a double click
        const QPoint grab = at(9), drop = at(22);
        QTextCursor c = ed->cursor();
        c.setPosition(6);
        c.setPosition(16, QTextCursor::KeepAnchor);
        ed->setCursor(c);
        drag(grab, drop);
        QCOMPARE(ed->doc()->storyDoc(box->storyId)->toPlainText(), QStringLiteral("alpha  deltabeta gamma"));
        QVERIFY(ed->undoStack()->canUndo());
    }

    // Autoflow: a long story continues on new pages in linked boxes.
    void autoflowNewPages()
    {
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        jp::Editor *ed = w.editor();
        QString text;
        for (int i = 0; i < 120; ++i) text += QStringLiteral("This is paragraph %1 of a long story that will not fit on one page at all.\n").arg(i + 1);
        auto box = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 72, 468, 300), text));
        ed->addItem(box);
        const int added = jp::autoflowText(ed, box->id);
        QVERIFY(added >= 2);
        QCOMPARE(int(ed->doc()->pages.size()), 1 + added);
        const auto chain = ed->doc()->chainOf(box->id);
        QCOMPARE(int(chain.size()), 1 + added);
        for (int i = 1; i < chain.size(); ++i) {
            QCOMPARE(ed->doc()->find(chain[i]->id).page, i);
            QCOMPARE(chain[i]->rect, box->rect);
        }
        jp::LayoutCache cache;
        jp::RenderOptions opt;
        QVERIFY(!cache.textFrame(*ed->doc(), *chain.last(), int(chain.size()), opt).layout->overflow());
        QCOMPARE(jp::autoflowText(ed, box->id), 0);   // nothing more to do
    }

    // A story through many linked boxes keeps its lines where they belong in
    // the last boxes too (line positions once overflowed Qt's fixed-point
    // range past the 33rd box).
    void manyLinkedFrames()
    {
        QTextDocument doc;
        QTextCursor c(&doc);
        QTextCharFormat cf;
        cf.setFontFamilies(QStringList{QStringLiteral("Arial")});
        cf.setFontPointSize(11);
        for (int i = 0; i < 40; ++i) {
            if (i) c.insertBlock();
            c.insertText(QStringLiteral("Box %1").arg(i + 1), cf);
        }
        QVector<jp::FrameSpec> frames;
        for (int i = 0; i < 40; ++i) {
            jp::FrameSpec fs;
            fs.size = QSizeF(200, 20);
            fs.insets = QMarginsF(0, 0, 0, 0);
            frames << fs;
        }
        jp::StoryLayout lay;
        lay.build(&doc, frames, jp::LayoutEnv());
        QVERIFY(!lay.overflow());
        for (int f : {0, 33, 39}) {
            const auto lines = lay.lineInfo(f);
            QCOMPARE(lines.size(), 1);
            QVERIFY2(lines[0].baseline > 5 && lines[0].baseline < 20, qPrintable(QStringLiteral("box %1: %2").arg(f).arg(lines[0].baseline)));
            QCOMPARE(lines[0].text, QStringLiteral("Box %1").arg(f + 1));
        }
    }

    // Circle Text Art follows Publisher's path: clockwise from just above
    // 9 o'clock, the whole text (trailing spaces too) filling it, letters
    // straddling the frame's ellipse.
    void textArtCircle()
    {
        jp::TextArtItem w;
        w.transform_ = QStringLiteral("circle");
        w.font = QStringLiteral("Arimo");
        w.text = QStringLiteral("A") + QString(30, QLatin1Char(' '));
        const QPainterPath p = jp::textArtPath(w, QSizeF(200, 200));
        QVERIFY(!p.isEmpty());
        const QPointF c = p.boundingRect().center() - QPointF(100, 100);
        const double ang = std::fmod(qRadiansToDegrees(std::atan2(c.y(), c.x())) + 360, 360);   // clockwise from 3 o'clock
        QVERIFY2(ang > 181 && ang < 215, qPrintable(QString::number(ang)));
        const double r = std::hypot(c.x(), c.y());
        QVERIFY2(r > 96 && r < 112, qPrintable(QString::number(r)));
        // A long text goes all the way round.
        w.text = QStringLiteral("UNITED STATES SENTENCING COMMISSION");
        const QRectF all = jp::textArtPath(w, QSizeF(200, 200)).boundingRect();
        QVERIFY2(all.left() < 0 && all.top() < 0 && all.right() > 200, qPrintable(QStringLiteral("%1 %2 %3").arg(all.left()).arg(all.top()).arg(all.right())));
        // A missing AG_Futura's wide spaces leave its letters less of the circle.
        if (!QFontDatabase::hasFamily(QStringLiteral("AG_Futura"))) {
            auto span = [&](const QString &font) {
                w.font = font;
                w.text = QStringLiteral("AB") + QString(10, QLatin1Char(' '));
                const QPainterPath q = jp::textArtPath(w, QSizeF(200, 200));
                double lo = 360, hi = 0;
                for (const QPolygonF &poly : q.toSubpathPolygons())
                    for (const QPointF &pt : poly) {
                        const double a = std::fmod(qRadiansToDegrees(std::atan2(pt.y() - 100, pt.x() - 100)) + 360 - 170, 360);
                        lo = std::min(lo, a);
                        hi = std::max(hi, a);
                    }
                return hi - lo;
            };
            QVERIFY(span(QStringLiteral("AG_Futura")) < span(QStringLiteral("Jost")) * 0.85);
        }
    }

    // AutoFormat as you type: dashes, fractions, ordinals and lists.
    void typingAutoFormat()
    {
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        jp::Editor *ed = w.editor();
        auto box = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 72, 400, 300)));
        ed->addItem(box);
        ed->beginTextEdit(box->id);
        auto type = [&](const QString &s) { for (QChar c : s) ed->typeText(QString(c)); };
        type(QStringLiteral("It was 1/2 done--almost the 1st try - really "));
        QTextDocument *doc = ed->doc()->storyDoc(box->storyId);
        QCOMPARE(doc->toPlainText(), QString::fromUtf8("It was \u00BD done\u2014almost the 1st try \u2013 really "));
        // The ordinal's letters are raised.
        const int st = int(doc->toPlainText().indexOf(QStringLiteral("1st"))) + 1;
        QTextCursor c(doc);
        c.setPosition(st + 1);
        QCOMPARE(c.charFormat().verticalAlignment(), QTextCharFormat::AlignSuperScript);
        // Lists.
        auto list = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 400, 400, 200)));
        ed->endTextEdit();
        ed->addItem(list);
        ed->beginTextEdit(list->id);
        type(QStringLiteral("* apples "));
        QTextDocument *ld = ed->doc()->storyDoc(list->storyId);
        QVERIFY(ld->begin().textList());
        QVERIFY(jp::isBulletList(ld->begin().textList()->format().style()));
        QCOMPARE(ld->begin().text(), QStringLiteral("Apples "));   // and AutoCorrect capitalizes the item
        ed->endTextEdit();
        auto nums = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 600, 400, 100)));
        ed->addItem(nums);
        ed->beginTextEdit(nums->id);
        type(QStringLiteral("3) third"));
        QTextBlock nb = ed->doc()->storyDoc(nums->storyId)->begin();
        QVERIFY(nb.textList());
        QVERIFY(!jp::isBulletList(nb.textList()->format().style()));
        QCOMPARE(nb.textList()->format().numberSuffix(), QStringLiteral(")"));
        QCOMPARE(nb.textList()->format().start(), 3);
    }

    // A web or email address followed by a space becomes a link (its own box in Options > Proofing), as one step of its own.
    void typingWebAddressesBecomesLinks()
    {
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        jp::Editor *ed = w.editor();
        auto box = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 72, 400, 300)));
        ed->addItem(box);
        ed->beginTextEdit(box->id);
        auto type = [&](const QString &s) { for (QChar c : s) ed->typeText(QString(c)); };
        type(QStringLiteral("See www.example.com now, or write to me@example.org. Thanks"));
        QTextDocument *doc = ed->doc()->storyDoc(box->storyId);
        const QString text = doc->toPlainText();
        auto href = [&](const QString &at) {
            QTextCursor c(doc);
            c.setPosition(int(text.indexOf(at)) + 2);
            return c.charFormat().isAnchor() ? c.charFormat().anchorHref() : QString();
        };
        QCOMPARE(href(QStringLiteral("www")), QStringLiteral("https://www.example.com"));
        QCOMPARE(href(QStringLiteral("now")), QString());
        QCOMPARE(href(QStringLiteral("Thanks")), QString());
        QCOMPARE(href(QStringLiteral("me@")), QStringLiteral("mailto:me@example.org"));
        // The space after the address is not in the link.
        QTextCursor sp(doc);
        sp.setPosition(int(text.indexOf(QStringLiteral(" now"))) + 1);
        QVERIFY(!sp.charFormat().isAnchor());
        // One Undo for the link: the words stay.
        ed->endTextEdit();
        auto second = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 400, 400, 100)));
        ed->addItem(second);
        ed->beginTextEdit(second->id);
        type(QStringLiteral("Go to www.example.com"));
        type(QStringLiteral(" "));
        QTextDocument *d2 = ed->doc()->storyDoc(second->storyId);
        QTextCursor c2(d2);
        c2.setPosition(8);
        QVERIFY(c2.charFormat().isAnchor());
        ed->flushTyping();
        QCOMPARE(ed->undoStack()->undoText(), QStringLiteral("Typing"));   // the space typed after the link
        ed->undo();
        QCOMPARE(ed->undoStack()->undoText(), QStringLiteral("Insert Hyperlink"));   // the link, a step of its own
        ed->undo();
        QTextDocument *back = ed->doc()->storyDoc(second->storyId);
        QVERIFY(back);
        QCOMPARE(back->toPlainText(), QStringLiteral("Go to www.example.com"));
        QTextCursor c4(back);
        c4.setPosition(8);
        QVERIFY(!c4.charFormat().isAnchor());
        ed->endTextEdit();
        // Off: no link.
        jp::Settings::get().setValue("proof/autolink", false);
        auto third = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 520, 400, 100)));
        ed->addItem(third);
        ed->beginTextEdit(third->id);
        type(QStringLiteral("Go to www.example.com now"));
        QTextCursor c3(ed->doc()->storyDoc(third->storyId));
        c3.setPosition(8);
        const bool linked = c3.charFormat().isAnchor();
        jp::Settings::get().setValue("proof/autolink", true);
        QVERIFY(!linked);
    }

    // A long publication keeps all its text: .pub text past 64 KB of the
    // text stream used to wrap libmspub's 16-bit run positions, so every
    // story after the first ~32,000 characters opened empty.
    void longTextSurvivesPubRoundTrip()
    {
        using namespace jp;
        auto doc = Document::blank(QSizeF(612, 792));
        QStringList expected;
        for (int i = 0; i < 4; ++i) {
            if (i) doc->pages.push_back(std::make_shared<Page>());
            auto t = std::make_shared<TextItem>();
            t->rect = QRectF(36, 36, 540, 720);
            QString text;
            while (text.size() < 12000) text += QStringLiteral("Story %1 keeps every word of its text. ").arg(i + 1);
            text += QStringLiteral("End of story %1.").arg(i + 1);
            t->storyId = doc->createStory(text);
            expected << text;
            doc->pages[i]->items.push_back(t);
        }
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("long.pub"));
        QString err;
        QVERIFY2(exportPublisher(*doc, path, &err), qPrintable(err));
        auto back = importPublisherFile(path, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(back->pages.size(), 4);
        for (int i = 0; i < 4; ++i) {
            auto *t = dynamic_cast<TextItem *>(back->pages[i]->items.empty() ? nullptr : back->pages[i]->items[0].get());
            QVERIFY(t);
            const QString got = back->storyDoc(t->storyId)->toPlainText().remove(QChar(0x00AD));
            QVERIFY2(got.endsWith(QStringLiteral("End of story %1.").arg(i + 1)), qPrintable(QStringLiteral("story %1: %2 characters").arg(i + 1).arg(got.size())));
            QCOMPARE(got.size(), expected[i].size());
        }
    }

    // A vertical text box (a book's spine) saves as one: text flow 1 (top
    // to bottom), as Publisher writes it, not letters stacked in a tall box.
    void verticalTextBoxSavesToPub()
    {
        using namespace jp;
        auto doc = Document::blank(QSizeF(612, 792));
        auto spine = std::make_shared<TextItem>();
        spine->rect = QRectF(290, 36, 32, 700);
        spine->vertical = true;
        spine->storyId = doc->createStory(QStringLiteral("UNITED STATES BANKRUPTCY CODE"));
        doc->pages[0]->items.push_back(spine);
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("spine.pub"));
        QString err;
        QVERIFY2(exportPublisher(*doc, path, &err), qPrintable(err));
        auto back = importPublisherFile(path, &err);
        QVERIFY2(back, qPrintable(err));
        auto *t = dynamic_cast<TextItem *>(back->pages[0]->items[0].get());
        QVERIFY(t);
        QVERIFY(t->vertical);
        QCOMPARE(t->rotation, 0.0);
        QVERIFY(std::abs(t->rect.width() - 32) < 0.5 && std::abs(t->rect.height() - 700) < 0.5);
        // Its frame layout record is turned: width 700 points, height 32.
        const QByteArray q = cfb::readStream(path, QStringLiteral("Quill/QuillSub/CONTENTS"));
        auto field = [](int id, quint32 v) {
            QByteArray b;
            b.append(char(id)).append(char(0x22));
            for (int k = 0; k < 4; ++k) b.append(char((v >> (8 * k)) & 0xff));
            return b;
        };
        QVERIFY(q.contains(field(0x04, 700 * 12700) + field(0x05, 32 * 12700)));
        // And its shape chunk says so (34 = 2), or Publisher stacks the letters.
        QVERIFY(cfb::readStream(path, QStringLiteral("Contents")).contains(QByteArray("\x34\x20\x02\x00\x00\x00", 6)));
    }

    // Connectors: a line's ends attach to connection sites (the middle of
    // each side: 0 top, 1 left, 2 bottom, 3 right) and follow the objects;
    // an elbow runs level or upright from each end as the site faces.
    void connectorsFollowObjects()
    {
        using namespace jp;
        auto doc = Document::blank(QSizeF(612, 792));
        auto a = std::make_shared<ShapeItem>(), b = std::make_shared<ShapeItem>();
        a->rect = QRectF(72, 72, 100, 60);
        b->rect = QRectF(300, 250, 100, 60);
        auto l = std::make_shared<LineItem>();
        l->route = LineItem::Elbow;
        l->start = LineItem::Glue{a->id, 3};
        l->end = LineItem::Glue{b->id, 0};
        doc->pages[0]->items = {a, b, l};
        QVERIFY(doc->routeConnectors());
        QCOMPARE(l->p1, QPointF(172, 102));
        QCOMPARE(l->p2, QPointF(350, 250));
        QVERIFY(!l->startVertical && l->endVertical);
        // Right side to top: out level, one corner, down into the top.
        QCOMPARE(l->routePoints(), (QVector<QPointF>{{172, 102}, {350, 102}, {350, 250}}));
        // The objects move and turn; the ends go with them.
        b->moveBy(40, 100);
        a->rotation = 90;
        QVERIFY(doc->routeConnectors());
        QCOMPARE(l->p2, QPointF(390, 350));
        QVERIFY(std::abs(l->p1.x() - 122) < 1e-9 && std::abs(l->p1.y() - 152) < 1e-9);
        QVERIFY(l->startVertical);   // the right side now faces down
        QVERIFY(!doc->routeConnectors());
        // Saved and opened again.
        LineItem back;
        back.fromJson(l->toJson());
        QCOMPARE(back.route, LineItem::Elbow);
        QVERIFY(back.start == l->start && back.end == l->end);
        // Copies of both objects and the line stay attached to each other; a
        // copy of the line alone comes loose.
        const ItemList copies = doc->cloneItems(doc->pages[0]->items);
        auto *cl = static_cast<LineItem *>(copies[2].get());
        QCOMPARE(cl->start.id, copies[0]->id);
        QCOMPARE(cl->end.id, copies[1]->id);
        QVERIFY(static_cast<LineItem *>(doc->cloneItem(*l).get())->start.id.isEmpty());
        // An object deleted: its end comes loose and stays where it was.
        doc->pages[0]->items = {a, l};
        QVERIFY(doc->routeConnectors());
        QVERIFY(l->end.id.isEmpty());
        QCOMPARE(l->p2, QPointF(390, 350));
    }

    // Drawing a connector from one shape's side to another's attaches it;
    // moving a shape takes the connector's end along; dragging the connector
    // away on its own detaches it.
    void connectorDrawnBetweenShapes()
    {
        jp::MainWindow w;
        w.resize(1200, 900);
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        auto a = std::make_shared<jp::ShapeItem>(), b = std::make_shared<jp::ShapeItem>();
        a->rect = QRectF(72, 72, 100, 60);
        b->rect = QRectF(300, 250, 100, 60);
        ed->addItem(a);
        ed->addItem(b);
        jp::Canvas *c = w.canvas();
        QWidget *vp = c->viewport();
        auto view = [&](QPointF page) { return c->pageToView(page).toPoint(); };
        auto move = [&](QPointF page) {
            const QPointF v = view(page);
            QMouseEvent mv(QEvent::MouseMove, v, vp->mapToGlobal(v), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(vp, &mv);
        };
        auto drag = [&](QPointF from, QPointF to) {
            QTest::qWait(QApplication::doubleClickInterval() + 50);
            QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, view(from));
            move((from + to) / 2);
            move(to);
            QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, view(to));
        };
        // Drawn from near A's right side to near B's left: the ends snap there.
        ed->setTool(jp::Tool::Arrow, QStringLiteral("elbow"));
        drag(QPointF(174, 104), QPointF(298, 278));
        const auto &items = ed->doc()->pages[0]->items;
        QCOMPARE(int(items.size()), 3);
        auto line = std::dynamic_pointer_cast<jp::LineItem>(items[2]);
        QVERIFY(line);
        QCOMPARE(line->route, jp::LineItem::Elbow);
        QCOMPARE(line->start, (jp::LineItem::Glue{a->id, 3}));
        QCOMPARE(line->end, (jp::LineItem::Glue{b->id, 1}));
        QCOMPARE(line->p1, QPointF(172, 102));
        QCOMPARE(line->p2, QPointF(300, 280));
        QCOMPARE(line->stroke.endArrow, jp::Arrow::Triangle);
        // B dragged down: the line's end goes with it.
        ed->setTool(jp::Tool::Select);
        drag(QPointF(370, 290), QPointF(370, 326));
        jp::Item *bNow = ed->doc()->item(b->id);
        QVERIFY(bNow && bNow->rect.top() > 270);
        line = std::dynamic_pointer_cast<jp::LineItem>(ed->doc()->itemPtr(line->id));
        QCOMPARE(line->p2, jp::connectionSite(*bNow, 1));
        QCOMPARE(line->p1, QPointF(172, 102));
        // The line dragged by its middle on its own: it comes loose.
        const QVector<QPointF> rp = line->routePoints();
        const QPointF mid = (rp[1] + rp[2]) / 2 + QPointF(0, 10);
        drag(mid, mid + QPointF(30, 0));
        line = std::dynamic_pointer_cast<jp::LineItem>(ed->doc()->itemPtr(line->id));
        QVERIFY(line->start.id.isEmpty() && line->end.id.isEmpty());
        QVERIFY(std::abs(line->p1.x() - 202) < 1.5 && std::abs(line->p1.y() - 102) < 1e-9);
        // Undo puts it back, attached.
        ed->undo();
        line = std::dynamic_pointer_cast<jp::LineItem>(ed->doc()->itemPtr(line->id));
        QCOMPARE(line->start.id, a->id);
    }

    // Regroup puts the objects of the group last ungrouped back together.
    // Deleting an object keeps the stories text refers to: a footnote's (the
    // field "footnote:<story>") and the text of a text box set in text.
    // Both counted as unused and were dropped with any deletion.
    void deleteKeepsStoriesTextRefersTo()
    {
        using namespace jp;
        Editor ed;
        ed.setDocument(Document::blank(QSizeF(612, 792)));
        Document *d = ed.doc();
        auto t = std::make_shared<TextItem>();
        t->rect = QRectF(72, 72, 300, 200);
        t->storyId = d->createStory(QStringLiteral("Text"));
        const QString note = d->createStory(QStringLiteral("A note."));
        const QString inner = d->createStory(QStringLiteral("Inner."));
        QTextCursor c(d->storyDoc(t->storyId));
        c.movePosition(QTextCursor::End);
        QTextCharFormat ff;
        ff.setProperty(tp::Field, QStringLiteral("footnote:") + note);
        c.insertText(QString(QChar::ObjectReplacementCharacter), ff);
        TextItem box;
        box.rect = QRectF(0, 0, 50, 20);
        box.storyId = inner;
        QTextCharFormat of;
        of.setProperty(tp::InlineObject, QString::fromUtf8(QJsonDocument(box.toJson()).toJson(QJsonDocument::Compact)));
        c.insertText(QString(QChar::ObjectReplacementCharacter), of);
        ed.addItem(t, false);
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(400, 400, 50, 50);
        ed.addItem(s);
        ed.deleteItems({s->id});
        QVERIFY(d->storyDoc(t->storyId));
        QVERIFY2(d->storyDoc(note), "the footnote's text was dropped");
        QVERIFY2(d->storyDoc(inner), "the text of the box set in text was dropped");
    }

    // Wrap Text > In Line with Text: a shape over a text box goes into its
    // text where its top left is (the start, here). Selected in the text,
    // Square brings it back onto the page where the text showed it. Both
    // undo.
    void moveObjectIntoAndOutOfText()
    {
        using namespace jp;
        Editor ed;
        ed.setDocument(Document::blank(QSizeF(612, 792)));
        ItemPtr t = ed.newTextBox(QRectF(72, 72, 300, 200), QStringLiteral("Hello world"));
        ed.addItem(t, false);
        const QString sid = static_cast<TextItem *>(t.get())->storyId;
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(70, 70, 30, 20);
        ed.addItem(s);
        QVERIFY(ed.canMoveIntoText());
        QVERIFY(ed.moveIntoText());
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 1);
        const QString inText = QString(QChar::ObjectReplacementCharacter) + QStringLiteral("Hello world");
        QCOMPARE(ed.doc()->storyDoc(sid)->toPlainText(), inText);
        ed.beginTextEdit(t->id, 0);
        QTextCursor c = ed.cursor();
        c.setPosition(0);
        c.setPosition(1, QTextCursor::KeepAnchor);
        ed.setCursor(c);
        QVERIFY(ed.selectionIsInlineObject());
        QVERIFY(ed.moveOutOfText(Wrap::Square));
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 2);
        QCOMPARE(ed.doc()->storyDoc(sid)->toPlainText(), QStringLiteral("Hello world"));
        const Item *out = ed.doc()->pages[0]->items[1].get();
        QVERIFY(out->type() == ItemType::Shape && out->wrap.mode == Wrap::Square);
        QVERIFY(std::abs(out->rect.width() - 30) < 0.01 && std::abs(out->rect.height() - 20) < 0.01);
        // At the start of the first line: the box's inset, then the object's left wrap distance.
        QVERIFY2(std::abs(out->rect.left() - (72 + 2.88 + 2.88)) < 0.5, qPrintable(QString::number(out->rect.left())));
        ed.undo();
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 1);
        QCOMPARE(ed.doc()->storyDoc(sid)->toPlainText(), inText);
        ed.undo();
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 2);
        QCOMPARE(ed.doc()->storyDoc(sid)->toPlainText(), QStringLiteral("Hello world"));
    }

    void regroupAfterUngroup()
    {
        using namespace jp;
        Editor ed;
        ed.setDocument(Document::blank(QSizeF(612, 792)));
        QStringList ids;
        for (int i = 0; i < 3; ++i) {
            auto s = std::make_shared<ShapeItem>();
            s->rect = QRectF(72 + 100 * i, 72, 72, 72);
            ed.addItem(s);
            ids << s->id;
        }
        QVERIFY(!ed.canRegroup());
        ed.select(ids);
        ed.groupSelection();
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 1);
        ed.ungroupSelection();
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 3);
        ed.clearSelection();
        QVERIFY(ed.canRegroup());
        ed.regroup();
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 1);
        auto *g = dynamic_cast<GroupItem *>(ed.doc()->pages[0]->items[0].get());
        QVERIFY(g && g->children.size() == 3);
        QCOMPARE(ed.selection(), QStringList{g->id});
        ed.undo();
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 3);
    }

    // The publishing app shares the editor's Regroup: several groups taken apart at once are all put back, with their names, in one step; with an object gone it does nothing and says why.
    void regroupPutsBackEveryGroupOrRefuses()
    {
        using namespace jp;
        Editor ed;
        ed.setDocument(Document::blank(QSizeF(612, 792)));
        QList<QStringList> sets;
        QStringList groups;
        for (int g = 0; g < 2; ++g) {
            QStringList ids;
            for (int i = 0; i < 2; ++i) {
                auto s = std::make_shared<ShapeItem>();
                s->rect = QRectF(72 + 100 * i, 72 + 100 * g, 72, 72);
                ids << ed.addItem(s);
            }
            sets << ids;
            ed.select(ids);
            ed.groupSelection();
            groups << ed.selection().first();
            ed.doc()->item(groups.last())->name = QStringLiteral("Group %1").arg(g);
        }
        QStringList said;
        QObject::connect(&ed, &Editor::status, &ed, [&](const QString &text) { said << text; });
        ed.select(groups);
        ed.ungroupSelection();   // (both: the first one's remembering is not cleared by the second)
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 4);
        const int steps = ed.undoStack()->count();
        ed.regroup();
        QCOMPARE(ed.undoStack()->count(), steps + 1);
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 2);
        QStringList names;
        for (const ItemPtr &it : ed.doc()->pages[0]->items) names << it->name;
        names.sort();
        QCOMPARE(names, (QStringList{QStringLiteral("Group 0"), QStringLiteral("Group 1")}));
        ed.undo();
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 4);
        ed.select(sets[0][0]);
        ed.deleteSelection();
        const int after = ed.undoStack()->count();
        QVERIFY(!ed.canRegroup());
        ed.regroup();
        QCOMPARE(ed.undoStack()->count(), after);
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 3);   // (not even the other group went back)
        QCOMPARE(said.size(), 1);
    }

    // Effect sizes a file gives stay in the ranges the Format pane offers, so a damaged value cannot make
    // a blur that takes minutes.
    void effectSizesFromAFileAreBounded()
    {
        using namespace jp;
        const QJsonObject fx = QJsonDocument::fromJson(
            "{\"shadow\":{\"blur\":1e7,\"dist\":1e7},\"glow\":{\"size\":1e7},\"softEdge\":1e7,"
            "\"reflection\":{\"blur\":1e7,\"dist\":1e7,\"size\":1e7}}").object();
        const Effects e = Effects::fromJson(fx);
        QCOMPARE(e.shadow.blur, 100.0);
        QCOMPARE(e.shadow.distance, 200.0);
        QCOMPARE(e.glow.size, 150.0);
        QCOMPARE(e.softEdge, 100.0);
        QCOMPARE(e.reflection.blur, 100.0);
        QCOMPARE(e.reflection.distance, 200.0);
        QCOMPARE(e.reflection.size, 1.0);
        QCOMPARE(Effects::fromJson(QJsonDocument::fromJson("{\"glow\":{\"size\":-5},\"shadow\":{\"blur\":-1,\"dist\":-1}}").object()).glow.size, 0.0);
        // Drawn: the page is made at once (it took minutes at a radius of 1e7).
        for (const char *key : {"glow", "shadow", "softEdge", "reflection"}) {
            auto doc = Document::blank(QSizeF(200, 200));
            auto box = std::make_shared<ShapeItem>();
            box->shape = QStringLiteral("rect");
            box->rect = QRectF(40, 40, 120, 120);
            QJsonObject big;
            if (QLatin1String(key) == QLatin1String("softEdge")) big["softEdge"] = 1e7;
            else if (QLatin1String(key) == QLatin1String("glow")) big["glow"] = QJsonObject{{"size", 1e7}};
            else big[key] = QJsonObject{{"blur", 1e7}, {"dist", 1e7}};
            box->fx = Effects::fromJson(big);
            doc->pages[0]->items.push_back(box);
            PaintContext ctx;
            ctx.doc = doc.get();
            ctx.opt.output = true;
            QVERIFY(!Renderer::renderToImage(ctx, 0, 1.0).isNull());
        }
    }

    // Resizing a selection that has no width (two vertical lines) scales by one, not by nothing over
    // nothing, so no point becomes infinite.
    void resizingASelectionWithNoWidthStaysFinite()
    {
        jp::MainWindow w;
        w.resize(1200, 900);
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        for (const char *json : {"{\"type\":\"line\",\"id\":\"la\",\"p1\":[200,100],\"p2\":[200,300],\"stroke\":{\"color\":\"#000000\",\"width\":2}}",
                                 "{\"type\":\"line\",\"id\":\"lb\",\"p1\":[200,150],\"p2\":[200,250],\"stroke\":{\"color\":\"#000000\",\"width\":2}}"})
            ed->addItem(jp::Item::fromJsonAny(QJsonDocument::fromJson(json).object()));
        ed->select(QStringList{"la", "lb"});
        jp::Canvas *c = w.canvas();
        QWidget *vp = c->viewport();
        auto view = [&](QPointF page) { return c->pageToView(page).toPoint(); };
        auto move = [&](QPointF page) {
            const QPointF v = view(page);
            QMouseEvent mv(QEvent::MouseMove, v, vp->mapToGlobal(v), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(vp, &mv);
        };
        QTest::qWait(QApplication::doubleClickInterval() + 50);
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, view(QPointF(200, 300)));
        move(QPointF(215, 315));
        move(QPointF(230, 330));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, view(QPointF(230, 330)));
        for (const char *id : {"la", "lb"}) {
            auto *l = dynamic_cast<jp::LineItem *>(ed->doc()->item(id));
            QVERIFY(l);
            QVERIFY(std::isfinite(l->p1.x()) && std::isfinite(l->p1.y()) && std::isfinite(l->p2.x()) && std::isfinite(l->p2.y()));
        }
    }

    // Items of one id in a file: the later ones get ids of their own, so deleting one deletes only that one.
    void itemsOfOneIdInAFileGetOwnIds()
    {
        using namespace jp;
        jp::Editor ed;
        auto d = Document::blank(QSizeF(612, 792));
        for (const char *json : {"{\"type\":\"shape\",\"id\":\"x\",\"rect\":[10,10,50,50],\"name\":\"first\"}",
                                 "{\"type\":\"shape\",\"id\":\"x\",\"rect\":[100,10,50,50],\"name\":\"second\"}"})
            d->pages[0]->items.push_back(Item::fromJsonAny(QJsonDocument::fromJson(json).object()));
        auto loaded = std::make_unique<Document>();
        loaded->fromJson(d->toJson());
        ed.setDocument(std::move(loaded));
        const auto &items = ed.doc()->pages[0]->items;
        QCOMPARE(int(items.size()), 2);
        QCOMPARE(items[0]->id, QStringLiteral("x"));
        QVERIFY(items[1]->id != items[0]->id);
        ed.deleteItems(QStringList{items[1]->id});
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 1);
        QCOMPARE(ed.doc()->pages[0]->items[0]->name, QStringLiteral("first"));
    }

    // A group a file gives with one child is gone, not left empty, when that child is deleted.
    void deletingTheOnlyChildOfAFileGroupLeavesNoEmptyGroup()
    {
        using namespace jp;
        jp::Editor ed;
        auto d = Document::blank(QSizeF(612, 792));
        d->pages[0]->items.push_back(Item::fromJsonAny(QJsonDocument::fromJson(
            "{\"type\":\"group\",\"id\":\"g\",\"rect\":[0,0,0,0],\"children\":[{\"type\":\"shape\",\"id\":\"c\",\"rect\":[10,10,50,50]}]}").object()));
        ed.setDocument(std::move(d));
        ed.deleteItems(QStringList{"c"});
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 0);
        ed.undo();
        QCOMPARE(int(ed.doc()->pages[0]->items.size()), 1);
    }

    // Deleting a page takes the chained boxes inside its groups out of their chains, and its stories go.
    void deletingAPageUnlinksChainedBoxesInGroups()
    {
        using namespace jp;
        jp::Editor ed;
        auto mk = [](const char *json) { return Item::fromJsonAny(QJsonDocument::fromJson(json).object()); };
        auto d = Document::blank(QSizeF(612, 792));
        d->pages[0]->items.push_back(mk("{\"type\":\"text\",\"id\":\"a\",\"rect\":[10,10,50,50],\"next\":\"b\",\"story\":\"s1\"}"));
        d->pages.push_back(std::make_shared<Page>());
        d->pages[1]->items.push_back(mk("{\"type\":\"group\",\"id\":\"g\",\"rect\":[0,0,0,0],\"children\":[{\"type\":\"text\",\"id\":\"b\",\"rect\":[10,10,50,50],\"story\":\"s1\"},{\"type\":\"shape\",\"id\":\"z\",\"rect\":[1,1,5,5]}]}"));
        ed.setDocument(std::move(d));
        ed.deletePage(1);
        auto *a = dynamic_cast<TextItem *>(ed.doc()->item("a"));
        QVERIFY(a);
        QVERIFY(a->nextId.isEmpty());
        ed.undo();
        QCOMPARE(int(ed.doc()->pages.size()), 2);
    }

    // Shapes > Lines: Curve (clicks, a smooth line through them, double-click
    // to end), Freeform (clicks joined straight; clicking the first point
    // closes it) and Scribble (one stroke by hand).
    void freehandDrawingTools()
    {
        jp::MainWindow w;
        w.resize(1200, 900);
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        jp::Canvas *c = w.canvas();
        QWidget *vp = c->viewport();
        auto view = [&](QPointF page) { return c->pageToView(page).toPoint(); };
        auto click = [&](QPointF page) {
            QTest::qWait(QApplication::doubleClickInterval() + 50);
            QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, view(page));
        };
        auto move = [&](QPointF page, Qt::MouseButtons held) {
            const QPointF v = view(page);
            QMouseEvent mv(QEvent::MouseMove, v, vp->mapToGlobal(v), Qt::NoButton, held, Qt::NoModifier);
            QApplication::sendEvent(vp, &mv);
        };
        const auto &items = ed->doc()->pages[0]->items;
        auto last = [&] { return std::dynamic_pointer_cast<jp::ShapeItem>(items.back()); };
        auto passesNear = [](const QPainterPath &path, QPointF pt) {
            for (double t = 0; t <= 1.0; t += 0.002)
                if (QLineF(path.pointAtPercent(t), pt).length() < 1.5) return true;
            return false;
        };
        // A curve through three points, ended with a double click on the third.
        ed->setTool(jp::Tool::Freeform, QStringLiteral("curve"));
        click(QPointF(100, 100));
        click(QPointF(200, 160));
        click(QPointF(300, 100));
        QTest::mouseDClick(vp, Qt::LeftButton, Qt::NoModifier, view(QPointF(300, 100)));
        QCOMPARE(int(items.size()), 1);
        auto curve = last();
        QVERIFY(curve && curve->fill.isNone());
        QCOMPARE(ed->tool(), jp::Tool::Select);
        const QPainterPath cp = curve->customPath.translated(curve->rect.topLeft());
        QVERIFY(cp.elementAt(1).type == QPainterPath::CurveToElement);
        for (QPointF pt : {QPointF(100, 100), QPointF(200, 160), QPointF(300, 100)}) QVERIFY(passesNear(cp, pt));
        // A freeform triangle closed on its first point: filled.
        ed->setTool(jp::Tool::Freeform, QStringLiteral("freeform"));
        click(QPointF(100, 300));
        click(QPointF(250, 300));
        click(QPointF(175, 400));
        click(QPointF(100.5, 300.5));
        QCOMPARE(int(items.size()), 2);
        auto tri = last();
        QVERIFY(!tri->fill.isNone());
        QVERIFY(std::abs(tri->rect.width() - 150) < 1.5 && std::abs(tri->rect.height() - 100) < 1.5);
        // A scribble: one stroke.
        ed->setTool(jp::Tool::Freeform, QStringLiteral("scribble"));
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, view(QPointF(100, 500)));
        for (int i = 1; i <= 20; ++i) move(QPointF(100 + i * 10, 500 + (i % 2 ? 15 : -15)), Qt::LeftButton);
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, view(QPointF(300, 485)));
        QCOMPARE(int(items.size()), 3);
        auto scribble = last();
        QVERIFY(scribble->fill.isNone());
        QVERIFY(scribble->customPath.elementCount() >= 15);
        // Saved to .pub and opened again: the open lines stay open and unfilled.
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("free.pub"));
        QString err;
        QVERIFY2(jp::exportPublisher(*ed->doc(), path, &err), qPrintable(err));
        auto back = jp::importPublisherFile(path, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(back->pages[0]->items.size()), 3);
        auto *bc = dynamic_cast<jp::ShapeItem *>(back->pages[0]->items[0].get());
        QVERIFY(bc && bc->fill.isNone());
        QVERIFY(passesNear(bc->customPath.translated(bc->rect.topLeft()), QPointF(200, 160)));
        QVERIFY(!static_cast<jp::ShapeItem *>(back->pages[0]->items[1].get())->fill.isNone());
    }

    // Connectors in .pub: elbow and curved routes are Publisher's connector
    // shapes, turned and flipped so they start at the line's start, and the
    // drawing's connector rules keep them attached (checked by opening the
    // file in Publisher and moving a shape: the connectors followed it).
    void connectorsSaveToPub()
    {
        using namespace jp;
        auto doc = Document::blank(QSizeF(612, 792));
        auto a = std::make_shared<ShapeItem>(), b = std::make_shared<ShapeItem>();
        a->rect = QRectF(72, 72, 100, 60);
        b->rect = QRectF(300, 250, 100, 60);
        doc->pages[0]->items = {a, b};
        const struct { LineItem::Route route; int from, to; } specs[] = {
            {LineItem::Elbow, 3, 1}, {LineItem::Elbow, 2, 0}, {LineItem::Curved, 3, 1}, {LineItem::Curved, 2, 1}, {LineItem::Straight, 3, 1}};
        for (const auto &sp : specs) {
            auto l = std::make_shared<LineItem>();
            l->route = sp.route;
            l->start = LineItem::Glue{a->id, sp.from};
            l->end = LineItem::Glue{b->id, sp.to};
            l->stroke.endArrow = Arrow::Triangle;
            doc->pages[0]->items.push_back(l);
        }
        static_cast<LineItem *>(doc->pages[0]->items[2].get())->bend = 0.25;
        doc->routeConnectors();
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("conn.pub"));
        QString err;
        QVERIFY2(exportPublisher(*doc, path, &err), qPrintable(err));
        const QByteArray escher = cfb::readStream(path, QStringLiteral("Escher/EscherStm"));
        // Five rules in a solver container; the bend as 5400 of 21600.
        QVERIFY(escher.contains(QByteArray("\x5f\x00\x05\xf0", 4)));
        QVERIFY(escher.contains(QByteArray("\x47\x01\x18\x15\x00\x00", 6)));
        auto back = importPublisherFile(path, &err);
        QVERIFY2(back, qPrintable(err));
        QVector<LineItem *> lines;
        QString aId, bId;
        for (const auto &it : back->pages[0]->items) {
            if (auto *l = dynamic_cast<LineItem *>(it.get())) lines << l;
            else if (it->rect.left() < 100) aId = it->id;
            else bId = it->id;
        }
        QCOMPARE(lines.size(), 5);
        for (int i = 0; i < 5; ++i) {
            QCOMPARE(lines[i]->route, specs[i].route);
            QCOMPARE(lines[i]->start, (LineItem::Glue{aId, specs[i].from}));
            QCOMPARE(lines[i]->end, (LineItem::Glue{bId, specs[i].to}));
            QCOMPARE(lines[i]->stroke.endArrow, Arrow::Triangle);
        }
        QCOMPARE(lines[0]->bend, 0.25);
        QVERIFY(lines[1]->startVertical && lines[1]->endVertical);
        QVERIFY(lines[3]->startVertical && !lines[3]->endVertical);
    }

    // Text wrapping in .pub: the shape record's field 04 low byte (0 none, 2
    // tight, 3 through, 4 top and bottom; left out for square), and the
    // distances in the drawing. Agrees with the wrapping Publisher reports for
    // 1,330 of the 1,342 objects in 284 publications.
    void pubWrapSetting()
    {
        using namespace jp;
        auto doc = Document::blank(QSizeF(612, 792));
        const Wrap::Mode modes[] = {Wrap::None, Wrap::Square, Wrap::Tight, Wrap::Through, Wrap::TopBottom};
        for (int i = 0; i < 5; ++i) {
            auto s = std::make_shared<ShapeItem>();
            s->rect = QRectF(72 + 90 * i, 72, 72, 72);
            s->wrap.mode = modes[i];
            s->wrap.left = 9 + i;
            doc->pages[0]->items.push_back(s);
        }
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("wrap.pub"));
        QString err;
        QVERIFY2(exportPublisher(*doc, path, &err), qPrintable(err));
        auto back = importPublisherFile(path, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(back->pages[0]->items.size()), 5);
        for (int i = 0; i < 5; ++i) {
            const Item *it = back->pages[0]->items[i].get();
            QCOMPARE(int(it->wrap.mode), int(modes[i]));
            QVERIFY(std::abs(it->wrap.left - (9 + i)) < 0.01);
            QVERIFY(std::abs(it->wrap.top - 2.88) < 0.01);
        }
    }

    // Wrapping counts a line's text (ascent and descent), not the spacing
    // below it: in Publisher a 48-point line keeps its full width while an
    // object starts below the bottom of its text, even inside the line's
    // spacing. And centered text wraps where it ends up: a line centered
    // below a picture stays whole.
    void wrapAroundObjectsLikePublisher()
    {
        using namespace jp;
        auto doc = Document::blank(QSizeF(612, 792));
        auto t = std::make_shared<TextItem>();
        t->rect = QRectF(72, 72, 400, 300);
        t->insets = QMarginsF(0, 0, 0, 0);
        t->storyId = doc->createStory(QStringLiteral("Wide words here and more words follow on and on and on."));
        QTextCursor c(doc->storyDoc(t->storyId));
        c.select(QTextCursor::Document);
        QTextCharFormat cf;
        cf.setFontFamilies({QStringLiteral("Tinos")});
        cf.setFontPointSize(48);
        c.mergeCharFormat(cf);
        QTextBlockFormat bf;
        bf.setLineHeight(130, QTextBlockFormat::ProportionalHeight);
        c.mergeBlockFormat(bf);
        auto pic = std::make_shared<ShapeItem>();
        doc->pages[0]->items = {t, pic};
        auto firstLineWidth = [&](double objectTop) {
            pic->rect = QRectF(300, objectTop + 2.88, 100, 40);
            LayoutCache cache;
            const auto fl = cache.textFrame(*doc, *t, 1, RenderOptions());
            return fl.layout->lineInfo(0).value(0).rect.width();
        };
        const double whole = firstLineWidth(400);
        // The text's bottom is about 53 points (1.107 em) below the top; the
        // line, with its spacing, about 62.
        QVERIFY(firstLineWidth(72 + 56) >= whole - 0.5);
        QVERIFY(firstLineWidth(72 + 40) < whole - 50);
        // Centered text below an object it would meet at the top of the box.
        t->valign = VAlign::Middle;
        doc->storyDoc(t->storyId)->setPlainText(QStringLiteral("CENTERED"));
        QTextCursor c2(doc->storyDoc(t->storyId));
        c2.select(QTextCursor::Document);
        cf.setFontPointSize(20);
        c2.mergeCharFormat(cf);
        pic->rect = QRectF(150, 72, 100, 60);
        LayoutCache cache;
        const auto fl = cache.textFrame(*doc, *t, 1, RenderOptions());
        const auto info = fl.layout->lineInfo(0);
        QCOMPARE(int(info.size()), 1);
        QVERIFY2(info[0].rect.left() < 10, qPrintable(QString::number(info[0].rect.left())));   // not pushed right of the object
    }

    // An object set in the text sits on the baseline inside its wrap
    // distances (2.88 pt), and one taller than the text's ascent lowers its
    // line by the difference; the next line keeps its usual distance.
    // Publisher (Oct 7), 24 pt wide boxes 6, 18 and 72 pt tall in 12 pt Times
    // New Roman, single spaced: line 2's baseline 2.64 + 2.88 + h + 2.88
    // below line 1's, the box 2.88 above it, line 3 12.72 below.
    void inlineObjectInLine()
    {
        using namespace jp;
        for (double h : {6.0, 18.0, 72.0}) {
            auto doc = Document::blank(QSizeF(612, 792));
            auto t = std::make_shared<TextItem>();
            t->rect = QRectF(72, 72, 120, 220);
            t->insets = QMarginsF(0, 0, 0, 0);
            t->storyId = doc->createStory(QStringLiteral("HxH\nHxH\nHxH"));
            QTextCursor c(doc->storyDoc(t->storyId));
            c.select(QTextCursor::Document);
            QTextCharFormat cf;
            cf.setFontFamilies({QStringLiteral("Times New Roman")});
            cf.setFontPointSize(12);
            c.mergeCharFormat(cf);
            QTextBlockFormat bf;
            bf.setTopMargin(0);
            bf.setBottomMargin(0);
            bf.setLineHeight(100, QTextBlockFormat::ProportionalHeight);
            c.mergeBlockFormat(bf);
            ShapeItem box;
            box.rect = QRectF(400, 600, 24, h);
            c.setPosition(5);   // after line 2's "H"
            QTextCharFormat of = c.charFormat();
            of.setProperty(tp::InlineObject, QString::fromUtf8(QJsonDocument(box.toJson()).toJson(QJsonDocument::Compact)));
            c.insertText(QString(QChar::ObjectReplacementCharacter), of);
            doc->pages[0]->items = {t};
            LayoutCache cache;
            const auto fl = cache.textFrame(*doc, *t, 1, RenderOptions());
            const auto info = fl.layout->lineInfo(0);
            QCOMPARE(int(info.size()), 3);
            const auto objects = fl.layout->inlineObjects();
            QCOMPARE(int(objects.size()), 1);
            const QRectF r = objects[0].rect;
            const double b1 = info[0].baseline, b2 = info[1].baseline, b3 = info[2].baseline;
            const double normal = b3 - b2, descent = normal - b1;
            QVERIFY2(std::abs(r.height() - h) < 0.01 && std::abs(r.width() - 24) < 0.01, qPrintable(QStringLiteral("%1x%2").arg(r.width()).arg(r.height())));
            QVERIFY2(std::abs(r.bottom() - (b2 - 2.88)) < 0.05, qPrintable(QStringLiteral("h %1: bottom %2 baseline %3").arg(h).arg(r.bottom()).arg(b2)));
            QVERIFY2(std::abs((b2 - b1) - (descent + 2.88 + h + 2.88)) < 0.05,
                     qPrintable(QStringLiteral("h %1: b1 %2 b2 %3 b3 %4").arg(h).arg(b1).arg(b2).arg(b3)));
            QVERIFY(normal > 10 && normal < 16);
            // Across: after line 2's "H" (document position 4), inside the
            // side distances.
            const QVector<QRectF> hRects = fl.layout->rangeRects(0, 4, 5);
            QVERIFY(!hRects.isEmpty());
            QVERIFY2(std::abs(r.left() - (hRects.first().right() + 2.88)) < 0.05, qPrintable(QStringLiteral("%1 after %2").arg(r.left()).arg(hRects.first().right())));
            QCOMPARE(objects[0].docPos, 5);
            // The display text keeps one character for it, which isn't drawn.
            QCOMPARE(info[1].text.size(), 4);
        }
    }

    // A table set in text stays in the box where its line starts when its rows are taller than the room left there: they run on below the
    // box (the reference shows no more of them, and the text goes on in the next box after them). Any other object that does not fit goes
    // to the next box.
    void tableSetInTextStaysInItsBox()
    {
        using namespace jp;
        for (const bool table : {true, false}) {
            auto doc = Document::blank(QSizeF(612, 792));
            auto a = std::make_shared<TextItem>();
            a->rect = QRectF(72, 72, 200, 100);
            a->insets = QMarginsF(0, 0, 0, 0);
            auto b = std::make_shared<TextItem>();
            b->rect = QRectF(72, 300, 200, 200);
            b->insets = QMarginsF(0, 0, 0, 0);
            a->storyId = b->storyId = doc->createStory(QStringLiteral("Intro\nBefore\nAfter"));
            a->nextId = b->id;
            ItemPtr object;
            if (table) {
                auto t = std::make_shared<TableItem>();
                t->rows = 3;
                t->cols = 1;
                t->colW = {100};
                t->rowH = {40, 40, 40};
                t->rect = QRectF(0, 0, 0, 0);
                t->syncRect();
                t->cells.resize(3);
                for (auto &c : t->cells) c.storyId = doc->createStory(QStringLiteral("Cell"));
                object = t;
            } else {
                auto s = std::make_shared<ShapeItem>();
                s->rect = QRectF(0, 0, 100, 120);
                object = s;
            }
            QTextCursor c(doc->storyDoc(a->storyId));
            c.setPosition(12);
            QTextCharFormat of = c.charFormat();
            of.setProperty(tp::InlineObject, QString::fromUtf8(QJsonDocument(object->toJson()).toJson(QJsonDocument::Compact)));
            c.insertText(QString(QChar::ObjectReplacementCharacter), of);
            doc->pages[0]->items = {a, b};
            LayoutCache cache;
            const auto fl = cache.textFrame(*doc, *a, 1, RenderOptions());
            QVERIFY(fl.layout);
            const auto objects = fl.layout->inlineObjects();
            QCOMPARE(int(objects.size()), 1);
            QCOMPARE(objects[0].frame, table ? 0 : 1);
            if (table) QVERIFY(objects[0].rect.bottom() > a->rect.height());
        }
    }

    // A box that cuts off the rows of a table set in its text shows the overflow mark, as for text left over, whether the story goes on in a
    // linked box or ends with the table. A table that fits shows none.
    void tableCutOffByItsBoxIsFlagged()
    {
        using namespace jp;
        for (int c = 0; c < 3; ++c) {
            const bool linked = c == 0, fits = c == 2;
            auto doc = Document::blank(QSizeF(612, 792));
            auto a = std::make_shared<TextItem>();
            a->rect = QRectF(72, 72, 200, 100);
            a->insets = QMarginsF(0, 0, 0, 0);
            auto b = std::make_shared<TextItem>();
            b->rect = QRectF(72, 300, 200, 200);
            b->insets = QMarginsF(0, 0, 0, 0);
            a->storyId = b->storyId = doc->createStory(linked ? QStringLiteral("Intro\nBefore\nAfter") : QStringLiteral("Intro\nBefore"));
            if (linked) a->nextId = b->id;
            auto t = std::make_shared<TableItem>();
            t->rows = 3;
            t->cols = 1;
            t->colW = {100};
            const double rowH = fits ? 12 : 40;
            t->rowH = {rowH, rowH, rowH};
            t->rect = QRectF(0, 0, 0, 0);
            t->syncRect();
            t->cells.resize(3);
            for (auto &cell : t->cells) cell.storyId = doc->createStory(QStringLiteral("Cell"));
            QTextCursor cur(doc->storyDoc(a->storyId));
            cur.setPosition(12);
            QTextCharFormat of = cur.charFormat();
            of.setProperty(tp::InlineObject, QString::fromUtf8(QJsonDocument(t->toJson()).toJson(QJsonDocument::Compact)));
            cur.insertText(QString(QChar::ObjectReplacementCharacter), of);
            doc->pages[0]->items = linked ? ItemList{a, b} : ItemList{a};
            LayoutCache cache;
            const auto fl = cache.textFrame(*doc, *a, 1, RenderOptions());
            QVERIFY(fl.layout);
            QCOMPARE(fl.layout->overflow(), !fits);
            QCOMPARE(fl.layout->tableCutOff(0), !fits);
            QCOMPARE(fl.layout->tableCutOff(1), false);
            QCOMPARE(fl.layout->textLeftOver(), false);
        }
    }

    // An object set in text, saved as Publisher saves one: its U+FFFC's run
    // has 00 = 2, the story's EOBJ section gives its position and number,
    // the object sits on the last special page with that number (0f), and
    // an index (0x70, field 05 of the text index) ties number, story and
    // object together. Publisher showed such a copy exactly as its own file
    // (Oct 7); the object comes back with its size and wrap distances.
    void pubInlineObjectRoundTrip()
    {
        using namespace jp;
        auto doc = Document::blank(QSizeF(612, 792));
        auto t = std::make_shared<TextItem>();
        t->rect = QRectF(72, 72, 200, 200);
        t->storyId = doc->createStory(QStringLiteral("Logo: here"));
        ShapeItem box;
        box.rect = QRectF(300, 500, 36, 24);
        box.fill = Fill::solid(ColorRef::rgb(Qt::red));
        box.wrap.left = 5;
        QTextCursor c(doc->storyDoc(t->storyId));
        c.setPosition(6);
        QTextCharFormat of = c.charFormat();
        of.setProperty(tp::InlineObject, QString::fromUtf8(QJsonDocument(box.toJson()).toJson(QJsonDocument::Compact)));
        c.insertText(QString(QChar::ObjectReplacementCharacter), of);
        doc->pages[0]->items = {t};
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("inline.pub"));
        QString err;
        QVERIFY2(exportPublisher(*doc, path, &err), qPrintable(err));
        const QByteArray q = cfb::readStream(path, QStringLiteral("Quill/QuillSub/CONTENTS"));
        // EOBJ 0 (the first story): one object at 6, the story 12 long (with
        // its paragraph mark), number 1.
        QByteArray eobj;
        for (quint32 v : {1u, 4u, 0xff00u, 6u, 12u, 1u}) eobj.append(reinterpret_cast<const char *>(&v), 4);
        QVERIFY(q.contains(eobj));
        // The object's run: 00 (type 0x12) = 2.
        QVERIFY(q.contains(QByteArray::fromHex("001202000c22")));
        auto back = importPublisherFile(path, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(back->pages[0]->items.size()), 1);   // the object isn't on the page
        auto *bt = dynamic_cast<TextItem *>(back->pages[0]->items[0].get());
        QVERIFY(bt);
        QTextDocument *sd = back->storyDoc(bt->storyId);
        QCOMPARE(sd->toPlainText(), QStringLiteral("Logo: ") + QChar(QChar::ObjectReplacementCharacter) + QStringLiteral("here"));
        QTextCursor bc(sd);
        bc.setPosition(7);
        const ItemPtr obj = Item::fromJsonAny(QJsonDocument::fromJson(bc.charFormat().stringProperty(tp::InlineObject).toUtf8()).object());
        QVERIFY(obj && obj->type() == ItemType::Shape);
        QVERIFY(std::abs(obj->rect.width() - 36) < 0.01 && std::abs(obj->rect.height() - 24) < 0.01);
        QVERIFY(std::abs(obj->wrap.left - 5) < 0.01);
        QCOMPARE(static_cast<const ShapeItem *>(obj.get())->fill.color.resolve(back->colors), QColor(Qt::red));
        // JeffPub's own files keep it too.
        const QString jpath = dir.filePath(QStringLiteral("inline.jpub"));
        QVERIFY2(savePublication(*doc, jpath, QImage(), &err), qPrintable(err));
        auto again = loadPublication(jpath, &err);
        QVERIFY2(again, qPrintable(err));
        auto *jt = dynamic_cast<TextItem *>(again->pages[0]->items[0].get());
        QVERIFY(jt);
        QTextCursor jc(again->storyDoc(jt->storyId));
        jc.setPosition(7);
        QCOMPARE(jc.charFormat().stringProperty(tp::InlineObject), of.stringProperty(tp::InlineObject));

        // A damaged EOBJ section (its index entry and count claim more than
        // the stream holds) loses the object, never the publication's text.
        QFile in(path);
        QVERIFY(in.open(QIODevice::ReadOnly));
        cfb::File file;
        QVERIFY(cfb::read(in.readAll(), &file));
        in.close();
        QByteArray quill = file.stream(QStringLiteral("Quill/QuillSub/CONTENTS"));
        const qsizetype entry = quill.indexOf("EOBJ") - 2;   // the section's index entry
        QVERIFY(entry > 0 && entry < 512);
        const quint32 eobjAt = qFromLittleEndian<quint32>(quill.constData() + entry + 16);
        qToLittleEndian<quint32>(0x00ffffff, quill.data() + entry + 20);   // its length
        qToLittleEndian<quint32>(100000, quill.data() + eobjAt);            // its count
        QVERIFY(file.setStream(QStringLiteral("Quill/QuillSub/CONTENTS"), quill));
        const QString damaged = dir.filePath(QStringLiteral("damaged.pub"));
        QFile out(damaged);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(cfb::write(file));
        out.close();
        auto rescued = importPublisherFile(damaged, &err);
        QVERIFY2(rescued, qPrintable(err));
        QVERIFY(!rescued->pages[0]->items.empty());
        auto *rt = dynamic_cast<TextItem *>(rescued->pages[0]->items.front().get());
        QVERIFY(rt);
        QCOMPARE(rescued->storyDoc(rt->storyId)->toPlainText(), QStringLiteral("Logo: here"));
    }

    // A text box set in text shows its own text (it's on no page, so it had
    // no chain of boxes, and its text was never laid out).
    void textBoxInTextShowsItsText()
    {
        using namespace jp;
        auto doc = Document::blank(QSizeF(612, 792));
        auto host = std::make_shared<TextItem>();
        host->rect = QRectF(72, 72, 300, 300);
        host->storyId = doc->createStory(QStringLiteral("Before "));
        TextItem inner;
        inner.rect = QRectF(0, 0, 150, 40);
        inner.storyId = doc->createStory(QStringLiteral("Inner words"));
        QTextCursor c(doc->storyDoc(host->storyId));
        c.movePosition(QTextCursor::End);
        QTextCharFormat of;
        of.setProperty(tp::InlineObject, QString::fromUtf8(QJsonDocument(inner.toJson()).toJson(QJsonDocument::Compact)));
        c.insertText(QString(QChar::ObjectReplacementCharacter), of);
        doc->pages[0]->items = {host};
        LayoutCache cache;
        const auto fl = cache.textFrame(*doc, inner, 1, RenderOptions());
        QVERIFY(fl.layout && fl.frame == 0);
        const auto lines = fl.layout->lineInfo(0);
        QVERIFY(!lines.isEmpty());
        QCOMPARE(QString(lines.first().text).remove(QChar(0x00AD)).trimmed(), QStringLiteral("Inner words"));
    }

    // Objects in text from a damaged or crafted file: a text box set in its
    // own story (drawing it drew it again, without end, and saving it kept
    // adding it), and sizes that aren't numbers or are absurd (they reached
    // Qt's fixed-point line positions).
    void inlineObjectsFromBadFilesStaySafe()
    {
        using namespace jp;
        auto doc = Document::blank(QSizeF(612, 792));
        auto t = std::make_shared<TextItem>();
        t->rect = QRectF(72, 72, 300, 300);
        t->storyId = doc->createStory(QStringLiteral("Self: "));
        // First in its story, with no insets or wrap distances, so the box
        // fits in itself at every level.
        TextItem self;
        self.rect = QRectF(0, 0, 100, 40);
        self.insets = QMarginsF();
        self.wrap.left = self.wrap.top = self.wrap.right = self.wrap.bottom = 0;
        self.storyId = t->storyId;
        QTextCursor c(doc->storyDoc(t->storyId));
        QTextCharFormat of;
        of.setProperty(tp::InlineObject, QString::fromUtf8(QJsonDocument(self.toJson()).toJson(QJsonDocument::Compact)));
        c.insertText(QString(QChar::ObjectReplacementCharacter), of);
        c.movePosition(QTextCursor::End);
        // Absurd and not-a-number sizes.
        for (const char *json : {"{\"type\":\"shape\",\"rect\":[0,0,1e300,1e300]}", "{\"type\":\"shape\",\"rect\":[0,0,-50,-50]}",
                                 "{\"type\":\"shape\",\"rect\":[0,0,100,100],\"wrap\":{\"t\":1e300,\"b\":-1e300,\"l\":1e300,\"r\":0}}"}) {
            QTextCharFormat bad;
            bad.setProperty(tp::InlineObject, QString::fromLatin1(json));
            c.insertText(QString(QChar::ObjectReplacementCharacter), bad);
        }
        doc->pages[0]->items = {t};
        LayoutCache cache;
        const auto fl = cache.textFrame(*doc, *t, 1, RenderOptions());
        QVERIFY(fl.layout);
        for (const auto &ob : fl.layout->inlineObjects()) {
            QVERIFY(std::isfinite(ob.rect.left()) && std::isfinite(ob.rect.top()) && std::isfinite(ob.rect.width()) && std::isfinite(ob.rect.height()));
            QVERIFY(std::abs(ob.rect.top()) < 1e6 && ob.rect.width() >= 0 && ob.rect.height() >= 0);
        }
        for (const auto &li : fl.layout->lineInfo(0)) QVERIFY(std::isfinite(li.baseline) && std::abs(li.baseline) < 1e6);
        // Drawing ends (the box in its own text is drawn, but not inside itself).
        QImage img(612, 792, QImage::Format_ARGB32);
        img.fill(Qt::white);
        QPainter p(&img);
        PaintContext ctx;
        ctx.doc = doc.get();
        ctx.cache = &cache;
        Renderer::paintItem(&p, ctx, *t);
        p.end();
        // Saving ends too.
        QTemporaryDir dir;
        QString err;
        QVERIFY2(exportPublisher(*doc, dir.filePath(QStringLiteral("self.pub")), &err), qPrintable(err));
    }

    // A .pub story marks an object set in its text with U+FFFC. Publisher
    // shows nothing there when the object doesn't come through; JeffPub
    // drew the font's "OBJ" box.
    void pubInlineObjectMarks()
    {
        using namespace jp;
        auto doc = Document::blank(QSizeF(612, 792));
        auto t = std::make_shared<TextItem>();
        t->rect = QRectF(72, 72, 300, 100);
        t->storyId = doc->createStory(QStringLiteral("Before") + QChar(QChar::ObjectReplacementCharacter) + QStringLiteral("after"));
        doc->pages[0]->items.push_back(t);
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("obj.pub"));
        QString err;
        QVERIFY2(exportPublisher(*doc, path, &err), qPrintable(err));
        auto back = importPublisherFile(path, &err);
        QVERIFY2(back, qPrintable(err));
        auto *bt = dynamic_cast<TextItem *>(back->pages[0]->items[0].get());
        QVERIFY(bt);
        QCOMPARE(back->storyDoc(bt->storyId)->toPlainText(), QStringLiteral("Beforeafter"));
    }

    // Footnotes at the bottom of the column their reference lands in (under
    // a rule, numbered in order, the text kept above them); a line whose
    // note won't fit moves on with it; endnotes under "Notes" after the
    // story; editing, undo, numbers outside layout, and saving.
    void footnotesAndEndnotes()
    {
        jp::MainWindow w;
        auto doc = jp::Document::blank(QSizeF(612, 792));
        auto a = std::make_shared<jp::TextItem>();
        a->rect = QRectF(72, 72, 300, 200);
        a->storyId = doc->createStory();
        auto b2 = std::make_shared<jp::TextItem>();
        b2->rect = QRectF(72, 400, 300, 300);
        b2->storyId = a->storyId;
        a->nextId = b2->id;
        doc->pages[0]->items.push_back(a);
        doc->pages[0]->items.push_back(b2);
        QTextDocument *sd = doc->storyDoc(a->storyId);
        {
            QTextCursor c(sd);
            for (int i = 0; i < 12; ++i) {
                if (i) c.insertBlock();
                c.insertText(QStringLiteral("Paragraph %1 with enough words to fill a line of the box.").arg(i + 1));
            }
        }
        w.editor()->setDocument(std::move(doc));
        jp::Editor *ed = w.editor();
        auto at = [&](int block, bool end) {
            ed->beginTextEdit(a->id);
            QTextCursor c(sd->findBlockByNumber(block));
            c.movePosition(QTextCursor::EndOfBlock);
            ed->setCursor(c);
            return end;
        };
        at(0, false);
        const QString n1 = jp::addNote(ed, false, QStringLiteral("The first note."));
        at(1, false);
        const QString n2 = jp::addNote(ed, false, QStringLiteral("The second note, long enough to take two lines in a box of this width."));
        at(11, true);
        const QString e1 = jp::addNote(ed, true, QStringLiteral("An endnote."));
        QVERIFY(!n1.isEmpty() && !n2.isEmpty() && !e1.isEmpty());
        // The reference is the number, superscript.
        QCOMPARE(sd->findBlockByNumber(0).text().right(1), QString(QChar::ObjectReplacementCharacter));
        jp::LayoutCache cache;
        jp::RenderOptions opt;
        auto lay = [&] { return cache.textFrame(*ed->doc(), *a, 1, opt); };
        auto fl = lay();
        QVERIFY(fl.layout);
        const auto &notes = fl.layout->notes();
        QCOMPARE(notes.size(), 3);
        QCOMPARE(notes[0].number, 1);
        QCOMPARE(notes[1].number, 2);
        QVERIFY(!notes[0].endnote && notes[2].endnote && notes[2].number == 1);
        // Both footnotes at the bottom of the first box, in order; no line
        // of text runs into them.
        QCOMPARE(notes[0].frame, 0);
        QCOMPARE(notes[1].frame, 0);
        QVERIFY(notes[0].rect.bottom() <= notes[1].rect.top() + 0.01);
        QVERIFY2(std::abs(notes[1].rect.bottom() + 2 - (200 - a->insets.bottom())) < 1.5, qPrintable(QString::number(notes[1].rect.bottom())));
        for (const QRectF &r : fl.layout->lineRects(0)) QVERIFY(r.bottom() <= notes[0].rect.top());
        QVERIFY(fl.layout->lineInfo(0).first().text.contains(QLatin1Char('1')));
        // The endnote after the story, in the second box.
        QCOMPARE(notes[2].frame, 1);
        double lastLine = 0;
        for (const QRectF &r : fl.layout->lineRects(1)) lastLine = std::max(lastLine, r.bottom());
        QVERIFY(notes[2].rect.top() > lastLine);
        // Numbers outside layout (exports).
        jp::FieldContext ctx;
        ctx.doc = ed->doc();
        QCOMPARE(ctx.resolve(QStringLiteral("footnote:") + n2), QStringLiteral("2"));
        QCOMPARE(ctx.resolve(QStringLiteral("endnote:") + e1), QStringLiteral("1"));
        // A long note that can't fit with its line: both move to the next box.
        at(5, false);
        const QString big = jp::addNote(ed, false, QStringLiteral("A very long note. ").repeated(30));
        fl = lay();
        int bigIdx = -1;
        for (int i = 0; i < fl.layout->notes().size(); ++i)
            if (fl.layout->notes()[i].storyId == big) bigIdx = i;
        QVERIFY(bigIdx >= 0);
        QCOMPARE(fl.layout->notes()[bigIdx].frame, 1);

        // The line with its number went too (the paragraph's earlier lines stay).
        bool refInSecond = false;
        const int para6 = sd->findBlockByNumber(5).position();
        for (const auto &li : fl.layout->lineInfo(1)) refInSecond |= li.docStart == para6 && li.text.contains(QLatin1Char('3'));
        QVERIFY(refInSecond);
        // Editing: at the reference, the note's own text.
        at(0, false);
        bool isEnd = true;
        QCOMPARE(jp::noteAtCursor(ed, &isEnd), n1);
        QVERIFY(!isEnd);
        jp::setNoteText(ed, n1, QStringLiteral("Changed."));
        QCOMPARE(ed->doc()->storyDoc(n1)->toPlainText(), QStringLiteral("Changed."));
        ed->undo();
        QCOMPARE(ed->doc()->storyDoc(n1)->toPlainText(), QStringLiteral("The first note."));
        // Saved and opened again: the same notes.
        QString err;
        auto back = jp::publicationFromBytes(jp::publicationBytes(*ed->doc(), QImage()), &err);
        QVERIFY2(back, qPrintable(err));
        jp::TextItem *ba = nullptr;
        for (const auto &it : back->pages[0]->items)
            if (it->id == a->id) ba = static_cast<jp::TextItem *>(it.get());
        QVERIFY(ba);
        jp::LayoutCache cache2;
        const auto fl2 = cache2.textFrame(*back, *ba, 1, opt);
        QCOMPARE(fl2.layout->notes().size(), 4);
        if (!qEnvironmentVariableIsEmpty("JP_SHOT_DIR")) {
            ed->endTextEdit();
            w.resize(1200, 900);
            w.show();
            QTest::qWait(100);
            w.grab().save(qEnvironmentVariable("JP_SHOT_DIR") + "/notes.png");
        }
    }

    // A footnote too tall for a whole column is cut where its column ends and
    // goes on at the bottom of the next column, above that column's own
    // notes, under a rule as wide as the column. The line with the number
    // stays where the note starts, no line of the note is hidden, and they
    // keep their order.
    void footnoteTallerThanColumnGoesOnInNextColumn()
    {
        jp::MainWindow w;
        auto doc = jp::Document::blank(QSizeF(612, 792));
        auto a = std::make_shared<jp::TextItem>();
        a->rect = QRectF(72, 72, 300, 200);
        a->columns = 2;
        a->storyId = doc->createStory();
        doc->pages[0]->items.push_back(a);
        QTextDocument *sd = doc->storyDoc(a->storyId);
        {
            QTextCursor c(sd);
            for (int i = 0; i < 4; ++i) {
                if (i) c.insertBlock();
                c.insertText(QStringLiteral("Paragraph %1.").arg(i + 1));
            }
        }
        w.editor()->setDocument(std::move(doc));
        jp::Editor *ed = w.editor();
        auto at = [&](int block) {
            ed->beginTextEdit(a->id);
            QTextCursor c(sd->findBlockByNumber(block));
            c.movePosition(QTextCursor::EndOfBlock);
            ed->setCursor(c);
        };
        auto words = [](int n) {
            QStringList l;
            for (int i = 1; i <= n; ++i) l << QStringLiteral("word%1").arg(i);
            return l.join(QLatin1Char(' '));
        };
        at(0);
        const QString big = jp::addNote(ed, false, words(10));
        at(3);
        const QString small = jp::addNote(ed, false, QStringLiteral("The second note."));
        QVERIFY(!big.isEmpty() && !small.isEmpty());
        jp::LayoutCache cache;
        jp::RenderOptions opt;
        auto lay = [&] {
            cache.clear();
            return cache.textFrame(*ed->doc(), *a, 1, opt);
        };
        // Words are added to the first note until it no longer fits a column
        // with its line (whatever the fonts), then a few lines more.
        auto fl = lay();
        int count = 10;
        while (fl.layout->notes()[0].more.isEmpty() && count < 1000) {
            count += 5;
            jp::setNoteText(ed, big, words(count));
            fl = lay();
        }
        QVERIFY(count < 1000);
        count += 15;
        jp::setNoteText(ed, big, words(count));
        fl = lay();
        const auto &notes = fl.layout->notes();
        QCOMPARE(notes.size(), 2);
        const auto &n = notes[0];
        QCOMPARE(n.frame, 0);
        QCOMPARE(n.column, 0);
        QCOMPARE(n.more.size(), 1);
        QCOMPARE(n.more[0].frame, 0);
        QCOMPARE(n.more[0].column, 1);
        QVERIFY(!fl.layout->overflow());
        // Each part is at the bottom of its own column; the second note
        // follows the rest of the first in the second column.
        const double colW = (300 - a->insets.left() - a->insets.right() - a->columnGap) / 2;
        const double col1Left = a->insets.left() + colW + a->columnGap;
        const double bottom = 200 - a->insets.bottom();
        QVERIFY(std::abs(n.rect.left() - a->insets.left()) < 0.01);
        QVERIFY(std::abs(n.more[0].rect.left() - col1Left) < 0.01);
        QVERIFY2(std::abs(n.rect.bottom() + 2 - bottom) < 1.5, qPrintable(QString::number(n.rect.bottom())));
        QCOMPARE(notes[1].frame, 0);
        QCOMPARE(notes[1].column, 1);
        QVERIFY(n.more[0].rect.bottom() <= notes[1].rect.top() + 0.01);
        QVERIFY(std::abs(notes[1].rect.bottom() + 2 - bottom) < 1.5);
        QVERIFY(n.rect.top() >= a->insets.top());
        // The line with the number is the first in the first column, above its note;
        // no line of text runs into a note.
        const auto info = fl.layout->lineInfo(0);
        QVERIFY(info.first().rect.left() < col1Left - 1);
        QVERIFY(info.first().text.contains(QStringLiteral(".1")));
        for (const QRectF &r : fl.layout->lineRects(0))
            QVERIFY(r.bottom() <= (r.left() < col1Left - 1 ? n.rect.top() : n.more[0].rect.top()) + 0.01);
        // The note's lines, in order, none hidden.
        auto shown = [](const jp::StoryLayout *l) {
            QString s;
            for (const auto &li : l->lineInfo(0)) s += li.text;
            return s;
        };
        QVERIFY(!shown(n.layout.get()).isEmpty());
        QVERIFY(!shown(n.more[0].layout.get()).isEmpty());
        QString all = shown(n.layout.get()) + shown(n.more[0].layout.get());
        all.remove(QChar(0x00AD));
        QCOMPARE(all.simplified(), words(count));
        // A short rule over the first column's notes, one as wide as the column over the second's.
        QVector<QLineF> rules;
        for (const auto &r : fl.layout->noteRules())
            if (r.frame == 0) rules << r.line;
        QCOMPARE(rules.size(), 2);
        std::sort(rules.begin(), rules.end(), [](const QLineF &x, const QLineF &y) { return x.x1() < y.x1(); });
        QVERIFY(std::abs(rules[0].length() - colW / 3) < 0.01);
        QVERIFY(std::abs(rules[1].x1() - col1Left) < 0.01);
        QVERIFY2(std::abs(rules[1].length() - colW) < 0.01, qPrintable(QString::number(rules[1].length())));
        QVERIFY(rules[0].y1() < n.rect.top() && rules[1].y1() < n.more[0].rect.top());
        // Drawn: ink where the rest of the note is, none above the box.
        const QRectF firstRect = n.rect, restRect = n.more[0].rect;
        jp::PaintContext pc;
        pc.doc = ed->doc();
        pc.cache = &cache;
        pc.opt.output = true;
        const QImage img = jp::Renderer::renderToImage(pc, 0, 1.0);
        auto ink = [&](const QRectF &r) {
            int dark = 0;
            for (int y = std::max(0, int(r.top())); y < std::min(img.height(), int(std::ceil(r.bottom()))); ++y)
                for (int x = std::max(0, int(r.left())); x < std::min(img.width(), int(std::ceil(r.right()))); ++x) dark += qGray(img.pixel(x, y)) < 128;
            return dark;
        };
        QVERIFY(ink(restRect.translated(a->rect.topLeft())) > 20);
        QVERIFY(ink(firstRect.translated(a->rect.topLeft())) > 20);
        QCOMPARE(ink(QRectF(0, 0, 612, a->rect.top())), 0);
    }

    // The rest of a footnote goes on in the next linked text box, on whatever
    // page it is and however wide its columns are.
    void footnoteTallerThanBoxGoesOnInNextBox()
    {
        jp::MainWindow w;
        auto doc = jp::Document::blank(QSizeF(612, 792));
        auto a = std::make_shared<jp::TextItem>();
        a->rect = QRectF(72, 72, 300, 200);
        a->storyId = doc->createStory();
        auto b2 = std::make_shared<jp::TextItem>();
        b2->rect = QRectF(100, 72, 240, 200);
        b2->storyId = a->storyId;
        a->nextId = b2->id;
        doc->pages[0]->items.push_back(a);
        doc->addPage()->items.push_back(b2);
        QTextDocument *sd = doc->storyDoc(a->storyId);
        {
            QTextCursor c(sd);
            for (int i = 0; i < 6; ++i) {
                if (i) c.insertBlock();
                c.insertText(QStringLiteral("Paragraph %1.").arg(i + 1));
            }
        }
        w.editor()->setDocument(std::move(doc));
        jp::Editor *ed = w.editor();
        ed->beginTextEdit(a->id);
        QTextCursor cur(sd->findBlockByNumber(0));
        cur.movePosition(QTextCursor::EndOfBlock);
        ed->setCursor(cur);
        auto words = [](int n) {
            QStringList l;
            for (int i = 1; i <= n; ++i) l << QStringLiteral("word%1").arg(i);
            return l.join(QLatin1Char(' '));
        };
        const QString big = jp::addNote(ed, false, words(10));
        QVERIFY(!big.isEmpty());
        jp::LayoutCache cache;
        jp::RenderOptions opt;
        auto lay = [&] {
            cache.clear();
            return cache.textFrame(*ed->doc(), *a, 1, opt);
        };
        auto fl = lay();
        int count = 10;
        while (fl.layout->notes()[0].more.isEmpty() && count < 1000) {
            count += 5;
            jp::setNoteText(ed, big, words(count));
            fl = lay();
        }
        QVERIFY(count < 1000);
        count += 25;
        jp::setNoteText(ed, big, words(count));
        fl = lay();
        QCOMPARE(fl.layout->frameCount(), 2);
        const auto &n = fl.layout->notes()[0];
        QCOMPARE(n.frame, 0);
        QCOMPARE(n.more.size(), 1);
        QCOMPARE(n.more[0].frame, 1);
        QCOMPARE(n.more[0].column, 0);
        QVERIFY(!fl.layout->overflow());
        // The rest is laid out for the second box's column and sits at its bottom.
        const double colW2 = 240 - b2->insets.left() - b2->insets.right();
        QVERIFY(std::abs(n.more[0].rect.width() - colW2) < 0.01);
        QVERIFY(std::abs(n.more[0].rect.left() - b2->insets.left()) < 0.01);
        QVERIFY2(std::abs(n.more[0].rect.bottom() + 2 - (200 - b2->insets.bottom())) < 1.5, qPrintable(QString::number(n.more[0].rect.bottom())));
        // The text of the story goes on above it in the second box.
        const auto second = fl.layout->lineInfo(1);
        QVERIFY(!second.isEmpty());
        for (const QRectF &r : fl.layout->lineRects(1)) QVERIFY(r.bottom() <= n.more[0].rect.top() + 0.01);
        for (const QRectF &r : fl.layout->lineRects(0)) QVERIFY(r.bottom() <= n.rect.top() + 0.01);
        QVERIFY(fl.layout->lineInfo(0).first().text.contains(QStringLiteral(".1")));
        // Every line of the note, in order.
        auto shown = [](const jp::StoryLayout *l) {
            QString s;
            for (const auto &li : l->lineInfo(0)) s += li.text;
            return s;
        };
        QString all = shown(n.layout.get()) + shown(n.more[0].layout.get());
        all.remove(QChar(0x00AD));
        QCOMPARE(all.simplified(), words(count));
        // A short rule in the first box, one as wide as the column in the second.
        QLineF first, rest;
        for (const auto &r : fl.layout->noteRules()) (r.frame == 0 ? first : rest) = r.line;
        QVERIFY(std::abs(first.length() - (300 - a->insets.left() - a->insets.right()) / 3) < 0.01);
        QVERIFY2(std::abs(rest.length() - colW2) < 0.01, qPrintable(QString::number(rest.length())));
        // Drawn on the second box's page.
        const QRectF restRect = n.more[0].rect;
        jp::PaintContext pc;
        pc.doc = ed->doc();
        pc.cache = &cache;
        pc.opt.output = true;
        const QImage img = jp::Renderer::renderToImage(pc, 1, 1.0);
        int dark = 0;
        const QRectF r = restRect.translated(b2->rect.topLeft());
        for (int y = int(r.top()); y < int(std::ceil(r.bottom())); ++y)
            for (int x = int(r.left()); x < int(std::ceil(r.right())); ++x) dark += qGray(img.pixel(x, y)) < 128;
        QVERIFY(dark > 20);
    }

    // A very long footnote (of several paragraphs) goes on through as many
    // text boxes as it needs, a whole box where it takes one; with no box
    // left, the story overflows as for any other text.
    void footnoteGoesOnThroughManyBoxes()
    {
        jp::MainWindow w;
        auto doc = jp::Document::blank(QSizeF(612, 792));
        std::shared_ptr<jp::TextItem> boxes[3];
        for (int i = 0; i < 3; ++i) {
            boxes[i] = std::make_shared<jp::TextItem>();
            boxes[i]->rect = QRectF(72, 72 + 230 * i, 300, 200);
            doc->pages[0]->items.push_back(boxes[i]);
        }
        auto a = boxes[0];
        a->storyId = doc->createStory();
        for (int i = 1; i < 3; ++i) {
            boxes[i]->storyId = a->storyId;
            boxes[i - 1]->nextId = boxes[i]->id;
        }
        QTextDocument *sd = doc->storyDoc(a->storyId);
        QTextCursor(sd).insertText(QStringLiteral("Paragraph 1."));
        w.editor()->setDocument(std::move(doc));
        jp::Editor *ed = w.editor();
        ed->beginTextEdit(a->id);
        QTextCursor cur(sd->findBlockByNumber(0));
        cur.movePosition(QTextCursor::EndOfBlock);
        ed->setCursor(cur);
        // Paragraphs of twelve words each, the last shorter.
        auto words = [](int n) {
            QStringList paragraphs, l;
            for (int i = 1; i <= n; ++i) {
                l << QStringLiteral("word%1").arg(i);
                if (l.size() == 12 || i == n) {
                    paragraphs << l.join(QLatin1Char(' '));
                    l.clear();
                }
            }
            return paragraphs.join(QLatin1Char('\n'));
        };
        const QString big = jp::addNote(ed, false, words(10));
        QVERIFY(!big.isEmpty());
        jp::LayoutCache cache;
        jp::RenderOptions opt;
        auto lay = [&] {
            cache.clear();
            return cache.textFrame(*ed->doc(), *a, 1, opt);
        };
        auto fl = lay();
        int count = 10;
        while (fl.layout->notes()[0].more.size() < 2 && count < 2000) {
            count += 10;
            jp::setNoteText(ed, big, words(count));
            fl = lay();
        }
        QVERIFY(count < 2000);
        const auto &n = fl.layout->notes()[0];
        QCOMPARE(n.more.size(), 2);
        QVERIFY(!fl.layout->overflow());
        QCOMPARE(n.frame, 0);
        QCOMPARE(n.more[0].frame, 1);
        QCOMPARE(n.more[1].frame, 2);
        // The second box holds nothing but the note, from its rule to its
        // bottom, though the text ended in the first.
        QVERIFY(fl.layout->lineRects(1).isEmpty());
        QVERIFY(n.more[0].rect.top() < 40);
        QVERIFY(std::abs(n.more[0].rect.bottom() + 2 - (200 - a->insets.bottom())) < 1.5);
        QVERIFY(std::abs(n.more[1].rect.bottom() + 2 - (200 - a->insets.bottom())) < 1.5);
        QVector<QLineF> rules(3);
        for (const auto &r : fl.layout->noteRules()) rules[r.frame] = r.line;
        QVERIFY(std::abs(rules[0].length() - (300 - a->insets.left() - a->insets.right()) / 3) < 0.01);
        QVERIFY(std::abs(rules[1].length() - (300 - a->insets.left() - a->insets.right())) < 0.01);
        QVERIFY(std::abs(rules[2].length() - (300 - a->insets.left() - a->insets.right())) < 0.01);
        auto shown = [](const jp::StoryLayout *l) {
            QString s;
            for (const auto &li : l->lineInfo(0)) s += li.text + QLatin1Char(' ');
            return s;
        };
        QString all = shown(n.layout.get()) + shown(n.more[0].layout.get()) + shown(n.more[1].layout.get());
        all.remove(QChar(0x00AD));
        QCOMPARE(all.simplified(), words(count).simplified());
        // The last box taken away: the rest of the note has nowhere to go.
        boxes[1]->nextId.clear();
        fl = lay();
        QVERIFY(fl.layout->overflow());
        QCOMPARE(fl.layout->notes()[0].more.size(), 1);
        QCOMPARE(fl.layout->notes()[0].more[0].frame, 1);
    }

    // A note that fits a column is never cut: at the bottom of the column
    // under the short rule, or, when it doesn't fit under its line, on with
    // the line in the next column.
    void shortFootnoteIsNotCut()
    {
        jp::MainWindow w;
        auto doc = jp::Document::blank(QSizeF(612, 792));
        auto a = std::make_shared<jp::TextItem>();
        a->rect = QRectF(72, 72, 300, 200);
        a->columns = 2;
        a->storyId = doc->createStory();
        doc->pages[0]->items.push_back(a);
        QTextDocument *sd = doc->storyDoc(a->storyId);
        {
            QTextCursor c(sd);
            for (int i = 0; i < 9; ++i) {
                if (i) c.insertBlock();
                c.insertText(QStringLiteral("Paragraph %1.").arg(i + 1));
            }
        }
        w.editor()->setDocument(std::move(doc));
        jp::Editor *ed = w.editor();
        auto at = [&](int block) {
            ed->beginTextEdit(a->id);
            QTextCursor c(sd->findBlockByNumber(block));
            c.movePosition(QTextCursor::EndOfBlock);
            ed->setCursor(c);
        };
        at(0);
        QVERIFY(!jp::addNote(ed, false, QStringLiteral("The first note.")).isEmpty());
        jp::LayoutCache cache;
        jp::RenderOptions opt;
        auto fl = cache.textFrame(*ed->doc(), *a, 1, opt);
        const double colW = (300 - a->insets.left() - a->insets.right() - a->columnGap) / 2;
        const double col1Left = a->insets.left() + colW + a->columnGap;
        auto n = fl.layout->notes()[0];
        QCOMPARE(n.frame, 0);
        QCOMPARE(n.column, 0);
        QVERIFY(n.more.isEmpty());
        QVERIFY(std::abs(n.rect.bottom() + 2 - (200 - a->insets.bottom())) < 1.5);
        QVERIFY(std::abs(n.rect.width() - colW) < 0.01);
        QCOMPARE(fl.layout->noteRules().size(), 1);
        QVERIFY(std::abs(fl.layout->noteRules()[0].line.length() - colW / 3) < 0.01);
        QVERIFY(!fl.layout->overflow());
        for (const QRectF &r : fl.layout->lineRects(0)) QVERIFY(r.left() > col1Left - 1 || r.bottom() <= n.rect.top() + 0.01);
        // A note that fits an empty column but not the room left under its
        // line: lines are added to it until it no longer fits the first
        // column; both go to the next column, the note whole.
        at(6);
        const QString mid = jp::addNote(ed, false, QStringLiteral("Note line 1"));
        QVERIFY(!mid.isEmpty());
        QStringList lines{QStringLiteral("Note line 1")};
        cache.clear();
        fl = cache.textFrame(*ed->doc(), *a, 1, opt);
        QCOMPARE(fl.layout->notes().size(), 2);
        QCOMPARE(fl.layout->notes()[1].column, 0);
        while (fl.layout->notes()[1].column == 0 && lines.size() < 40) {
            lines << QStringLiteral("Note line %1").arg(lines.size() + 1);
            jp::setNoteText(ed, mid, lines.join(QLatin1Char('\n')));
            cache.clear();
            fl = cache.textFrame(*ed->doc(), *a, 1, opt);
        }
        n = fl.layout->notes()[1];
        QCOMPARE(n.frame, 0);
        QCOMPARE(n.column, 1);
        QVERIFY(n.more.isEmpty());
        QVERIFY(!fl.layout->overflow());
        bool refInSecond = false;
        for (const auto &li : fl.layout->lineInfo(0)) refInSecond |= li.rect.left() > col1Left - 1 && li.text.contains(QStringLiteral("7.2"));
        QVERIFY(refInSecond);
    }

    // Inserting a symbol puts it in the text and at the front of the recently used list.
    void recentSymbols()
    {
        const QVariant before = jp::Settings::get().value(QStringLiteral("symbols/recent"));
        jp::Settings::get().setValue(QStringLiteral("symbols/recent"), QStringList());
        jp::MainWindow w;
        auto doc = jp::Document::blank(QSizeF(612, 792));
        auto t = std::make_shared<jp::TextItem>();
        t->rect = QRectF(72, 72, 300, 100);
        t->storyId = doc->createStory(QStringLiteral("x"));
        doc->pages[0]->items.push_back(t);
        w.editor()->setDocument(std::move(doc));
        jp::Editor *ed = w.editor();
        const QString id = ed->doc()->pages[0]->items[0]->id;
        ed->select(id);
        ed->beginTextEdit(id, 1);
        QVERIFY(jp::insertSymbol(&w, ed, QString(QChar(0x00A7)), QString()));
        QVERIFY(jp::insertSymbol(&w, ed, QString(QChar(0x2122)), QStringLiteral("Symbol")));
        const QString sid = static_cast<const jp::TextItem *>(ed->doc()->pages[0]->items[0].get())->storyId;
        QCOMPARE(ed->doc()->storyDoc(sid)->toPlainText(), QString(QChar('x')) + QChar(0x00A7) + QChar(0x2122));
        const QStringList r = jp::recentSymbols();
        QCOMPARE(r.size(), 2);
        QCOMPARE(r[0], QString(QChar(0x2122)) + QStringLiteral("\tSymbol"));
        QCOMPARE(r[1], QString(QChar(0x00A7)));
        jp::Settings::get().setValue(QStringLiteral("symbols/recent"), before);
    }

    // An outline set inside its shape (Publisher's text box borders and many
    // design frames, the inset-pen flag in a .pub) draws nothing outside the
    // shape's edge, and keeps the setting through a .pub.
    void insetOutlineStaysInside()
    {
        auto doc = Document::blank(QSizeF(200, 200));
        auto box = std::make_shared<ShapeItem>();
        box->shape = QStringLiteral("rect");
        box->rect = QRectF(40, 40, 120, 120);
        box->fill = Fill::none();
        box->stroke = Stroke::line(ColorRef::rgb(Qt::black), 16);
        box->stroke.inset = true;
        doc->pages[0]->items.push_back(box);
        auto draw = [&](Document &d) {
            PaintContext ctx;
            ctx.doc = &d;
            ctx.opt.output = true;
            return Renderer::renderToImage(ctx, 0, 1.0).convertToFormat(QImage::Format_RGB32);
        };
        auto dark = [](const QImage &img, int x, int y) { return qGray(img.pixel(x, y)) < 128; };
        QImage img = draw(*doc);
        QVERIFY(!dark(img, 36, 100) && !dark(img, 100, 36));   // nothing outside the edge
        QVERIFY(dark(img, 42, 100) && dark(img, 54, 100));      // the full width inside it
        QVERIFY(!dark(img, 60, 100));
        // Through a .pub: Publisher's inset-pen flag.
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("inset.pub"));
        QString err;
        QVERIFY2(exportPublisher(*doc, path, &err), qPrintable(err));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        auto back = importPublisher(f.readAll(), nullptr);
        QVERIFY(back);
        const ShapeItem *got = nullptr;
        for (const auto &it : back->pages[0]->items)
            if (auto *s = dynamic_cast<const ShapeItem *>(it.get()); s && !s->stroke.isNone()) got = s;
        QVERIFY(got);
        QVERIFY(got->stroke.inset);
        QVERIFY(!dark(draw(*back), 36, 100));
    }

    // A text box that only touches another pushes none of its text aside
    // (Publisher's designs butt boxes together, their wrap distances
    // reaching past each other's insets): a name in a short box lost its
    // only line. One that overlaps still does.
    void touchingTextBoxesDontWrap()
    {
        auto doc = Document::blank(QSizeF(612, 792));
        auto box = [&](const QRectF &r, const QString &text) {
            auto t = std::make_shared<TextItem>();
            t->rect = r;
            t->insets = QMarginsF(2.85, 2.85, 2.85, 2.85);
            t->storyId = doc->createStory(text);
            QTextCursor c(doc->storyDoc(t->storyId));
            c.select(QTextCursor::Document);
            QTextCharFormat f;
            f.setFontPointSize(8);
            c.mergeCharFormat(f);
            doc->pages[0]->items.push_back(t);
            return t;
        };
        auto name = box(QRectF(72, 100, 150, 12.7), QStringLiteral("Jeff"));
        auto above = box(QRectF(72, 80, 150, 20), QStringLiteral("Title"));   // touches the name's top
        LayoutCache cache;
        RenderOptions opt;
        QCOMPARE(cache.textFrame(*doc, *name, 1, opt).layout->lineInfo(0).size(), 1);
        // A taller box: 4 points into its text area the line goes down (one pushed out of a box altogether is drawn, see aBoxWhoseTextWrapPushedOutIsDrawn).
        name->rect.setHeight(60);
        const double touching = cache.textFrame(*doc, *name, 1, opt).layout->lineInfo(0).first().rect.y();
        above->rect.moveTop(84);   // now 4 points into the name's text area
        const auto pushed = cache.textFrame(*doc, *name, 1, opt).layout->lineInfo(0);
        QCOMPARE(pushed.size(), 1);
        QVERIFY(pushed.first().rect.y() > touching + 1);
    }

    // A box set under a text box and overlapping its last line by a fraction of a point (a design's two boxes overlap slightly) leaves the line where it
    // is; compared by the number of lines the box shows. The wrap gap's reach into the line that is let go is up to 0.5 point; one more than that pushes the line out.
    void aWrapGapThatBarelyReachesALineLeavesIt()
    {
        auto lines = [](double overlap) {
            auto doc = Document::blank(QSizeF(612, 792));
            auto make = [&](const QRectF &r, const QString &text, double size) {
                auto t = std::make_shared<TextItem>();
                t->rect = r;
                t->insets = QMarginsF(2.85, 2.85, 2.85, 2.85);
                t->storyId = doc->createStory(text);
                QTextCursor c(doc->storyDoc(t->storyId));
                c.select(QTextCursor::Document);
                QTextCharFormat f;
                f.setFontPointSize(size);
                c.mergeCharFormat(f);
                doc->pages[0]->items.push_back(t);
                return t;
            };
            RenderOptions opt;
            LayoutCache cache;
            auto head = make(QRectF(72, 37, 468, 400), QStringLiteral("Line one\nLine two\nLine three"), 28);
            const auto tall = cache.textFrame(*doc, *head, 1, opt).layout->lineInfo(0);
            if (tall.size() != 3) return -1;
            // the box is a few points higher than its three lines (as in the report), the other box's wrap gap (2.88 point) reaches `overlap` into the third
            const double bottom3 = head->rect.top() + tall[2].rect.bottom();
            head->rect.setHeight(tall[2].rect.bottom() + 2.85 + 9);
            make(QRectF(30, bottom3 + 2.88 - overlap, 500, 100), QStringLiteral("Body"), 12);
            LayoutCache fresh;
            return int(fresh.textFrame(*doc, *head, 1, opt).layout->lineInfo(0).size());
        };
        QCOMPARE(lines(-1.0), 3);   // clear of the line
        QCOMPARE(lines(0.43), 3);   // the reported case
        QCOMPARE(lines(0.5), 3);   // the tolerance itself
        QCOMPARE(lines(0.6), 2);
        QVERIFY(lines(1.5) < 3);   // a real overlap still takes the line
        QCOMPARE(lines(2.88 + 0.43), 2);   // the box itself reaching 0.43 point into the line takes it
    }

    // A text box all of whose lines the objects in front push out is set as if nothing were in front: Publisher's pictures draw the text (a big word in
    // a box whose foot a frame is set over). A box with a line that fits above the object keeps the wrap, and a word processor's box is left as it was.
    void aBoxWhoseTextWrapPushedOutIsDrawn()
    {
        auto make = [](bool word, double frameTop) {
            auto doc = Document::blank(QSizeF(612, 792));
            doc->wordText = word;
            auto t = std::make_shared<TextItem>();
            t->id = QStringLiteral("box");
            t->rect = QRectF(92, 92, 140, 80);
            t->storyId = doc->createStory(QStringLiteral("Hi"));
            QTextCursor c(doc->storyDoc(t->storyId));
            c.select(QTextCursor::Document);
            QTextCharFormat f;
            f.setFontPointSize(30);
            c.mergeCharFormat(f);
            doc->pages[0]->items.push_back(t);
            auto frame = std::make_shared<ShapeItem>();
            frame->id = QStringLiteral("frame");
            frame->shape = QStringLiteral("rect");
            frame->fill = Fill::none();
            frame->rect = QRectF(72, 92 + frameTop, 180, 300);   // over the box's foot, not all of it
            doc->pages[0]->items.push_back(frame);
            return doc;
        };
        RenderOptions opt;
        {   // the frame starts 10 points down: no line of 30-point text fits above it (top-aligned, so this block cannot see the bottom-alignment rule; the bottom block below carries that)
            auto doc = make(false, 10);
            auto *t = static_cast<TextItem *>(doc->pages[0]->items[0].get());
            QCOMPARE(jp::Renderer::wrapObstacles(*doc, *t).size(), 1);
            LayoutCache cache;
            QCOMPARE(cache.textFrame(*doc, *t, 1, opt).layout->lineInfo(0).size(), 1);
        }
        {   // 70 points down: a line fits above it, the wrap stays (the line is where it was)
            auto doc = make(false, 70);
            auto *t = static_cast<TextItem *>(doc->pages[0]->items[0].get());
            LayoutCache cache;
            const auto lines = cache.textFrame(*doc, *t, 1, opt).layout->lineInfo(0);
            QCOMPARE(lines.size(), 1);
            QVERIFY(lines.first().rect.bottom() <= 70);   // above the frame, where wrap puts it, not at the middle or foot
            QCOMPARE(jp::Renderer::wrapObstacles(*doc, *t).size(), 1);
        }
        {   // a word processor's box keeps its text pushed out
            auto doc = make(true, 10);
            auto *t = static_cast<TextItem *>(doc->pages[0]->items[0].get());
            LayoutCache cache;
            QCOMPARE(cache.textFrame(*doc, *t, 1, opt).layout->lineInfo(0).size(), 0);
        }
        {   // a vertically centered box keeps its centering: its text is where it is with nothing in front (not moved to the top)
            auto line = [&](double frameTop) {
                auto doc = make(false, frameTop);
                auto *t = static_cast<TextItem *>(doc->pages[0]->items[0].get());
                t->valign = VAlign::Middle;
                t->rect.setHeight(70);
                LayoutCache cache;
                const auto lines = cache.textFrame(*doc, *t, 1, opt).layout->lineInfo(0);
                return lines.isEmpty() ? -1.0 : lines.first().rect.top();
            };
            const double covered = line(50), free = line(5000);
            QVERIFY(free > 10);
            QVERIFY(covered >= 0);
            QCOMPARE(covered, free);
        }
        {   // a bottom-aligned box likewise: its text is at the top, not at the foot
            auto doc = make(false, 10);
            auto *t = static_cast<TextItem *>(doc->pages[0]->items[0].get());
            t->valign = VAlign::Bottom;
            LayoutCache cache;
            const auto lines = cache.textFrame(*doc, *t, 1, opt).layout->lineInfo(0);
            QCOMPARE(lines.size(), 1);
            QVERIFY(lines.first().rect.top() < 10);
        }
        {   // an autofit box keeps the wrap: with no room at any size it stays empty (the same box without autofit is drawn)
            auto doc = make(false, 2);
            auto *t = static_cast<TextItem *>(doc->pages[0]->items[0].get());
            doc->pages[0]->items[1]->rect = QRectF(72, 80, 180, 88);   // over all of the box but its last point and a half: no room at any size
            LayoutCache plain;
            QCOMPARE(plain.textFrame(*doc, *t, 1, opt).layout->lineInfo(0).size(), 1);
            t->autofit = TextItem::BestFit;
            LayoutCache fitted;
            const auto fl = fitted.textFrame(*doc, *t, 1, opt);
            QCOMPARE(fl.layout->lineInfo(0).size(), 0);
        }
        {   // a linked box keeps the wrap: the first box of a chain stays empty and its text goes on in the next
            auto doc = make(false, 10);
            auto *t = static_cast<TextItem *>(doc->pages[0]->items[0].get());
            auto next = std::make_shared<TextItem>();
            next->id = QStringLiteral("next");
            next->rect = QRectF(300, 92, 140, 80);
            next->storyId = t->storyId;
            t->nextId = next->id;
            doc->pages[0]->items.push_back(next);
            LayoutCache cache;
            const auto fl = cache.textFrame(*doc, *t, 1, opt);
            QCOMPARE(fl.layout->lineInfo(0).size(), 0);
            QCOMPARE(fl.layout->lineInfo(1).size(), 1);
        }
    }

    // An object over a whole text box never pushes its text aside, whatever
    // its wrap or fill (Publisher's pictures of a box under rectangles with
    // each wrap); one over part of it does. Sign and newsletter designs
    // frame their text boxes with an empty rectangle set to wrap Through,
    // and JeffPub emptied the boxes.
    void coveringObjectDoesntWrap()
    {
        auto doc = Document::blank(QSizeF(612, 792));
        auto t = std::make_shared<TextItem>();
        t->id = QStringLiteral("box");
        t->rect = QRectF(92, 92, 140, 150);
        t->storyId = doc->createStory(QStringLiteral("The quick brown fox jumps over the lazy dog again and again."));
        doc->pages[0]->items.push_back(t);
        auto frame = std::make_shared<ShapeItem>();
        frame->id = QStringLiteral("frame");
        frame->shape = QStringLiteral("rect");
        frame->fill = Fill::none();
        frame->stroke.color = ColorRef::rgb(Qt::red);
        doc->pages[0]->items.push_back(frame);
        // Its text then sits at the top, whatever its vertical alignment
        // (Publisher's pictures of middle-aligned boxes under each wrap).
        t->valign = VAlign::Middle;
        RenderOptions opt;
        for (Wrap::Mode mode : {Wrap::Square, Wrap::Tight, Wrap::Through, Wrap::TopBottom}) {
            frame->wrap.mode = mode;
            frame->rect = QRectF(72, 72, 180, 190);   // all around the box
            QVERIFY2(jp::Renderer::wrapObstacles(*doc, *t).isEmpty(), qPrintable(QString::number(int(mode))));
            QCOMPARE(jp::Renderer::frameSpec(*doc, *t, 1, opt).valign, VAlign::Top);
            frame->rect = QRectF(162, 82, 90, 170);   // over its right half
            QCOMPARE(jp::Renderer::wrapObstacles(*doc, *t).size(), 1);
            QCOMPARE(jp::Renderer::frameSpec(*doc, *t, 1, opt).valign, VAlign::Middle);
        }
        frame->wrap.mode = Wrap::None;
        frame->rect = QRectF(72, 72, 180, 190);
        QCOMPARE(jp::Renderer::frameSpec(*doc, *t, 1, opt).valign, VAlign::Middle);
    }

    // Pictures with a traced outline of thousands of elements and wrap Through (no stored polygon) cost the page counted work, not the outline's size: the room round each is made
    // from segments (never by the path clipper), once for all the boxes in a pass, only for a box it can reach, and no more work than kMostWrapWorkPerPage in a pass (the objects
    // after that are rectangles). Take any of the four away and the count rises (the cache: 1 room becomes 10; the cap: 5000 points a room; the budget: every room, not the
    // few the work allows; the reach: every box makes every room).
    static std::shared_ptr<ShapeItem> tracedPicture(const QString &id, const QRectF &rect, int elements)
    {
        auto pic = std::make_shared<ShapeItem>();
        pic->id = id;
        pic->shape = QStringLiteral("rect");
        pic->rect = rect;
        pic->wrap.mode = Wrap::Through;
        pic->wrap.left = pic->wrap.right = pic->wrap.top = pic->wrap.bottom = 3;
        QPainterPath zig;
        zig.moveTo(0, 0);
        for (int i = 1; i < elements; ++i) zig.lineTo(rect.width() * ((i * 7) % 11) / 10.0, rect.height() * ((i * 5) % 13) / 12.0);
        zig.closeSubpath();
        pic->customPath = zig;
        return pic;
    }
    static std::shared_ptr<TextItem> textBoxAt(Document &doc, const QString &id, const QRectF &rect)
    {
        auto t = std::make_shared<TextItem>();
        t->id = id;
        t->rect = rect;
        t->storyId = doc.createStory(QStringLiteral("The quick brown fox jumps over the lazy dog again and again."));
        doc.pages[0]->items.push_back(t);
        return t;
    }
    void aTracedOutlineOfThousandsOfElementsCostsBoundedWork()
    {
        RenderOptions opt;
        // One picture, ten boxes, one pass: one room is made, from at most the cap's segments, and the text still goes round the picture's bounds.
        {
            auto doc = Document::blank(QSizeF(612, 792));
            QVector<std::shared_ptr<TextItem>> boxes;
            for (int i = 0; i < 10; ++i) boxes << textBoxAt(*doc, QStringLiteral("b%1").arg(i), QRectF(92, 92, 140, 150));
            auto pic = tracedPicture(QStringLiteral("pic"), QRectF(120, 120, 26, 8), 5000);
            doc->pages[0]->items.push_back(pic);
            LayoutCache cache;
            const qint64 made0 = Renderer::wrapRoomsMadeForTest(), work0 = jp::WrapRoom::workForTest();
            {
                LayoutCache::Pass pass(&cache);
                for (const auto &b : boxes) {
                    const auto spec = Renderer::frameSpec(*doc, *b, 1, opt, &cache);
                    QCOMPARE(spec.obstacles.size(), 1);
                    QVERIFY(spec.obstacles.first().boundingRect().translated(b->rect.topLeft()).contains(pic->rect.adjusted(-2, -2, 2, 2)));
                    QVERIFY(spec.obstacles.first().room);
                    QVERIFY2(spec.obstacles.first().room->segments() <= 8 * jp::kMostWrapOutlineSegments, qPrintable(QString::number(spec.obstacles.first().room->segments())));
                    double l = 0, r = 0;   // (a line through the middle of the picture is blocked from its left to its right, and the distance)
                    QVERIFY(spec.obstacles.first().spans(pic->rect.center().y() - b->rect.top() - 0.5, pic->rect.center().y() - b->rect.top() + 0.5, &l, &r));
                    QVERIFY2(l <= pic->rect.left() - b->rect.left() + 0.5 && r >= pic->rect.right() - b->rect.left() - 0.5, qPrintable(QString::number(l) + " " + QString::number(r)));
                }
            }
            QCOMPARE(Renderer::wrapRoomsMadeForTest() - made0, qint64(1));
            QVERIFY2(jp::WrapRoom::workForTest() - work0 <= 5000 + 5 * jp::kMostWrapOutlineSegments + jp::kWrapRoomRowWork, qPrintable(QString::number(jp::WrapRoom::workForTest() - work0)));
        }
        // A picture away from the box is no work at all: no room, no work charged (and with a path of 100,000 elements, one not even read).
        {
            auto doc = Document::blank(QSizeF(612, 792));
            auto b = textBoxAt(*doc, QStringLiteral("b"), QRectF(92, 92, 140, 150));
            doc->pages[0]->items.push_back(tracedPicture(QStringLiteral("far"), QRectF(400, 600, 26, 8), 5000));
            doc->pages[0]->items.push_back(tracedPicture(QStringLiteral("farther"), QRectF(450, 650, 26, 8), 100000));
            const qint64 made0 = Renderer::wrapRoomsMadeForTest(), work0 = jp::WrapRoom::workForTest();
            QVERIFY(Renderer::frameSpec(*doc, *b, 1, opt).obstacles.isEmpty());
            QCOMPARE(Renderer::wrapRoomsMadeForTest() - made0, qint64(0));
            QCOMPARE(jp::WrapRoom::workForTest() - work0, qint64(0));
        }
        // 600 far pictures of 100,000 elements and 50 boxes, in a pass and out of it: none is read.
        {
            auto doc = Document::blank(QSizeF(612, 792));
            QVector<std::shared_ptr<TextItem>> boxes;
            for (int i = 0; i < 50; ++i) {
                boxes << textBoxAt(*doc, QStringLiteral("b%1").arg(i), QRectF(10 + (i % 10) * 12, 10 + (i / 10) * 12, 40, 30));
                boxes.last()->wrap.mode = Wrap::None;   // (the boxes are no obstacles to each other here)
            }
            for (int j = 0; j < 600; ++j) doc->pages[0]->items.push_back(tracedPicture(QStringLiteral("p%1").arg(j), QRectF(300 + (j % 20) * 12, 300 + (j / 20) * 12, 10, 10), 100000));
            LayoutCache cache;
            const qint64 made0 = Renderer::wrapRoomsMadeForTest(), work0 = jp::WrapRoom::workForTest(), walked0 = Renderer::wrapWorkForTest();
            int obstacles = 0;
            {
                LayoutCache::Pass pass(&cache);
                for (const auto &b : boxes) obstacles += Renderer::frameSpec(*doc, *b, 1, opt, &cache).obstacles.size();
            }
            for (const auto &b : boxes) obstacles += Renderer::frameSpec(*doc, *b, 1, opt, &cache).obstacles.size();
            QCOMPARE(obstacles, 0);
            QCOMPARE(Renderer::wrapRoomsMadeForTest() - made0, qint64(0));
            QCOMPARE(jp::WrapRoom::workForTest() - work0, qint64(0));
            QVERIFY2(Renderer::wrapWorkForTest() - walked0 <= qint64(2) * 2 * 50 * jp::kMaxWrapCandidates, qPrintable(QString::number(Renderer::wrapWorkForTest() - walked0)));
        }
        // Many pictures, many boxes, one pass: the work stays within the budget of a page, and outside a pass within each call's.
        {
            auto doc = Document::blank(QSizeF(612, 792));
            QVector<std::shared_ptr<TextItem>> boxes;
            // (Each box has its own 32 pictures, after it in the list.)
            for (int i = 0; i < 20; ++i) {
                boxes << textBoxAt(*doc, QStringLiteral("b%1").arg(i), QRectF(10, 10 + i * 38, 580, 36));
                for (int j = 0; j < 32; ++j)
                    doc->pages[0]->items.push_back(tracedPicture(QStringLiteral("p%1_%2").arg(i).arg(j), QRectF(20 + j * 17, 24 + i * 38, 12, 8), 5000));
            }
            LayoutCache cache;
            const qint64 work0 = jp::WrapRoom::workForTest();
            int obstacles = 0;
            {
                LayoutCache::Pass pass(&cache);
                for (const auto &b : boxes) obstacles += Renderer::frameSpec(*doc, *b, 1, opt, &cache).obstacles.size();
            }
            // (Every box is still set round 32 of them: the rest, once the budget has run out, are rectangles.)
            QCOMPARE(obstacles, 20 * jp::kMaxWrapObstacles);
            QVERIFY2(jp::WrapRoom::workForTest() - work0 > 0 && jp::WrapRoom::workForTest() - work0 <= jp::kMostWrapWorkPerPage, qPrintable(QString::number(jp::WrapRoom::workForTest() - work0)));
            // Outside a pass: each call has the small budget of its own.
            const qint64 call0 = jp::WrapRoom::workForTest();
            for (const auto &b : boxes) QCOMPARE(Renderer::frameSpec(*doc, *b, 1, opt, &cache).obstacles.size(), jp::kMaxWrapObstacles);
            QVERIFY2(jp::WrapRoom::workForTest() - call0 <= qint64(boxes.size()) * jp::kMostWrapWorkPerCall, qPrintable(QString::number(jp::WrapRoom::workForTest() - call0)));
        }
    }

    // A pass on one cache inside a pass on another leaves the first one's budget as it was (the budget is the pass's, not the thread's: the old state went back to unlimited when the inner pass
    // ended, and the rest of the outer pass then made rooms without any limit).
    void aPassInsideAPassOnAnotherCacheKeepsEachBudget()
    {
        LayoutCache outer, inner;
        LayoutCache::Pass a(&outer);
        outer.wrapBudget().work -= 1234;
        const qint64 left = outer.wrapBudget().work;
        QCOMPARE(left, jp::kMostWrapWorkPerPage - 1234);
        {
            LayoutCache::Pass b(&inner);
            inner.wrapBudget().work = 7;
        }
        QCOMPARE(outer.wrapBudget().work, left);
        QVERIFY(outer.inPass() && !inner.inPass());
        // (and a new pass on the inner one starts with a whole page's.)
        LayoutCache::Pass c(&inner);
        QCOMPARE(inner.wrapBudget().work, jp::kMostWrapWorkPerPage);
    }

    // A wrap distance that is not a number is 0 (the room is the outline, as it was before), one that is huge is held to the most, and one side that is not a number is 0 beside the others.
    void aWrapDistanceThatIsNotANumberWrapsAtZero()
    {
        auto doc = Document::blank(QSizeF(612, 792));
        auto b = textBoxAt(*doc, QStringLiteral("b"), QRectF(92, 92, 140, 150));
        auto pic = tracedPicture(QStringLiteral("p"), QRectF(120, 120, 40, 40), 20);
        doc->pages[0]->items.push_back(pic);
        auto spanAt = [&](double *l, double *r) {
            const auto obstacles = Renderer::wrapObstacles(*doc, *b);
            if (obstacles.size() != 1) return false;
            return obstacles.first().spans(120 - 92 + 20, 120 - 92 + 21, l, r);
        };
        double l = 0, r = 0, l0 = 0, r0 = 0;
        pic->wrap.left = pic->wrap.right = pic->wrap.top = pic->wrap.bottom = 0;
        QVERIFY(spanAt(&l0, &r0));
        pic->wrap.left = pic->wrap.right = pic->wrap.top = pic->wrap.bottom = std::nan("");
        QVERIFY(spanAt(&l, &r));
        QCOMPARE(l, l0);
        QCOMPARE(r, r0);
        pic->wrap.left = std::nan("");
        pic->wrap.right = pic->wrap.top = pic->wrap.bottom = 3;
        QVERIFY(spanAt(&l, &r));
        QVERIFY2(l < l0 && l > l0 - 4 && r > r0, qPrintable(QString::number(l) + " " + QString::number(r)));   // (a side that is not a number is 0 beside the 3s: the widest holds)
        // (A distance of 1e300 is held to the most, 1584 points: the room then holds the whole box, as a picture over the box does, and nothing is wrapped round it.)
        pic->wrap.left = pic->wrap.right = pic->wrap.top = pic->wrap.bottom = 1e300;
        bool covered = false;
        QVERIFY(Renderer::wrapObstacles(*doc, *b, &covered).isEmpty());
        QVERIFY(covered);
    }


    // A wrap that keeps the text to one side of a rectangle is one rectangle to that side's edge (the text box's frame is 400 wide here, the object reaches past its left
    // edge): never the sliver that joining the room with a second rectangle gave for some places. Left, right, and largest.
    void aOneSidedWrapIsOneRectangleWholeFromTheObjectsEdgeOn()
    {
        auto areaOf = [](const QPolygonF &p) {
            double a = 0;
            for (int i = 0; i < p.size(); ++i) {
                const QPointF &u = p[i], &v = p[(i + 1) % p.size()];
                a += u.x() * v.y() - v.x() * u.y();
            }
            return std::abs(a) / 2;
        };
        int checked = 0;
        for (const Wrap::Side side : {Wrap::LeftOnly, Wrap::RightOnly, Wrap::Largest})
            for (const Wrap::Mode mode : {Wrap::Square})
                for (int step = 0; step < 40; ++step) {
                    auto doc = Document::blank(QSizeF(612, 792));
                    auto t = std::make_shared<TextItem>();
                    t->id = QStringLiteral("box");
                    t->rect = QRectF(72, 72, 400, 300);
                    t->storyId = doc->createStory(QString("Text flows around the picture. ").repeated(60));
                    doc->pages[0]->items.push_back(t);
                    auto pic = std::make_shared<ShapeItem>();
                    pic->id = QStringLiteral("pic");
                    pic->shape = QStringLiteral("rect");
                    pic->fill = Fill::none();
                    // Places a hundredth of a point apart, 271.1 wide, past the box's left edge for the right side and the larger side, past its right for the left side.
                    const double dx = (side == Wrap::LeftOnly ? 400 - 271.1 + 3.45 : -3.45) + step * 0.013, dy = 25.05 + step * 0.0371;
                    pic->rect = QRectF(72 + dx, 72 + dy, 271.1, 200);
                    pic->wrap.mode = mode;
                    pic->wrap.side = side;
                    pic->wrap.left = pic->wrap.right = 9;
                    pic->wrap.top = pic->wrap.bottom = 0;
                    doc->pages[0]->items.push_back(pic);
                    const auto walls = jp::Renderer::wrapObstacles(*doc, *t);
                    QCOMPARE(walls.size(), 1);
                    const QRectF room = pic->bounds().adjusted(-9, 0, 9, 0).translated(-t->rect.topLeft());
                    const bool textLeft = side == Wrap::LeftOnly || (side == Wrap::Largest && room.left() >= 400 - room.right());
                    const QRectF want = textLeft ? QRectF(QPointF(room.left(), room.top()), QPointF(1e5, room.bottom())) : QRectF(QPointF(-1e5 - t->rect.left(), room.top()), QPointF(room.right(), room.bottom()));
                    const QRectF got = walls[0].boundingRect();
                    const QString what = QStringLiteral("side %1 mode %2 step %3: %4").arg(int(side)).arg(int(mode)).arg(step).arg(walls[0].poly.size());
                    QVERIFY2(std::abs(got.top() - want.top()) < 0.01 && std::abs(got.bottom() - want.bottom()) < 0.01, qPrintable(what + QStringLiteral(" got %1,%2 want %3,%4").arg(got.top()).arg(got.bottom()).arg(want.top()).arg(want.bottom())));
                    QVERIFY2(textLeft ? std::abs(got.left() - want.left()) < 0.01 && got.right() > 1e4 : std::abs(got.right() - want.right()) < 0.01 && got.left() < -1e4, qPrintable(what));
                    QVERIFY2(std::abs(areaOf(walls[0].poly) - got.width() * got.height()) < 1e-3 * got.width() * got.height(), qPrintable(what));
                    ++checked;
                }
        QCOMPARE(checked, 3 * 40);
    }

    // The same in a text frame laid out: a line beside an object that reaches the frame's left edge, with the text asked for on its right, begins at the object's right edge
    // and not under it.
    void textBesideAnObjectAtAFrameEdgeKeepsOffItOnTheSideAsked()
    {
        for (const Wrap::Side side : {Wrap::RightOnly, Wrap::Largest}) {
            auto doc = Document::blank(QSizeF(612, 792));
            auto t = std::make_shared<TextItem>();
            t->id = QStringLiteral("box");
            t->rect = QRectF(72, 72, 400, 300);
            t->storyId = doc->createStory(QString("Text flows around the picture. ").repeated(60));
            doc->pages[0]->items.push_back(t);
            auto pic = std::make_shared<ShapeItem>();
            pic->id = QStringLiteral("pic");
            pic->shape = QStringLiteral("rect");
            pic->fill = Fill::none();
            pic->rect = QRectF(72 - 3.45, 72 + 25.05, 271.1, 200);
            pic->wrap.mode = Wrap::Square;
            pic->wrap.side = side;
            pic->wrap.left = pic->wrap.right = 9;
                    pic->wrap.top = pic->wrap.bottom = 0;
            doc->pages[0]->items.push_back(pic);
            LayoutCache cache;
            RenderOptions opt;
            const auto lines = cache.textFrame(*doc, *t, 1, opt).layout->lineInfo(0);
            const double wallLeft = pic->rect.left() - 9 - t->rect.left(), wallRight = pic->rect.right() + 9 - t->rect.left(), wallTop = pic->rect.top() - t->rect.top(), wallBottom = pic->rect.bottom() - t->rect.top();
            int beside = 0;
            for (const auto &l : lines) {
                if (!(l.rect.top() < wallBottom - 0.05 && l.rect.bottom() > wallTop + 0.05)) continue;
                QVERIFY2(l.rect.left() >= wallRight - 0.05, qPrintable(QStringLiteral("side %1: a line at %2 to %3 is over the wall %4 to %5").arg(int(side)).arg(l.rect.left()).arg(l.rect.right()).arg(wallLeft).arg(wallRight)));
                ++beside;
            }
            QVERIFY2(beside > 3, qPrintable(QStringLiteral("side %1: %2 lines beside the object").arg(int(side)).arg(beside)));
        }
    }

    void editWrapPoints()
    {
        jp::MainWindow w;
        w.resize(1200, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto doc = jp::Document::blank(QSizeF(612, 792));
        auto t = std::make_shared<jp::TextItem>();
        t->rect = QRectF(72, 72, 400, 300);
        t->storyId = doc->createStory(QString("Text flows around the shape. ").repeated(60));
        doc->pages[0]->items.push_back(t);
        auto sh = std::make_shared<jp::ShapeItem>();
        sh->shape = QStringLiteral("ellipse");
        sh->rect = QRectF(150, 150, 100, 100);
        sh->fill = jp::Fill::solid(jp::ColorRef::rgb(Qt::red));
        doc->pages[0]->items.push_back(sh);
        w.editor()->setDocument(std::move(doc));
        jp::Document *d = w.editor()->doc();
        auto *tb = static_cast<jp::TextItem *>(d->pages[0]->items[0].get());
        jp::Item *s = d->pages[0]->items[1].get();
        w.editor()->select(s->id);
        QTest::qWait(50);
        w.act(QStringLiteral("wrap.edit"))->trigger();
        QCOMPARE(w.editor()->wrapItem, s->id);
        QCOMPARE(int(s->wrap.mode), int(jp::Wrap::Tight));
        const int n = s->wrap.points.size();
        QVERIFY2(n >= 8 && n <= 24, qPrintable(QString::number(n)));
        // The starting outline follows the ellipse.
        const QRectF wb = s->transform().map(s->wrap.points).boundingRect();
        QVERIFY(std::abs(wb.left() - 150) < 2 && std::abs(wb.right() - 250) < 2);
        jp::Canvas *c = w.canvas();
        QWidget *vp = c->viewport();
        auto view = [&](QPointF page) { return c->pageToView(page).toPoint(); };
        // Drag the rightmost point 100 pt further right.
        int ri = 0;
        for (int i = 1; i < n; ++i)
            if (s->wrap.points[i].x() > s->wrap.points[ri].x()) ri = i;
        const QPointF from = s->transform().map(s->wrap.points[ri]), to = from + QPointF(100, 0);
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, view(from));
        QTest::mouseMove(vp, view(from + QPointF(50, 0)));
        QTest::mouseMove(vp, view(to));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, view(to));
        QCOMPARE(s->wrap.points.size(), n);
        QVERIFY(std::abs(s->transform().map(s->wrap.points[ri]).x() - to.x()) < 2);
        double right = 0;
        for (const auto &o : jp::Renderer::wrapObstacles(*d, *tb)) right = std::max(right, o.boundingRect().right());
        // Obstacles are in the text box's own coordinates.
        QVERIFY2(right > to.x() - tb->rect.left() - 1, qPrintable(QString::number(right)));
        if (!qEnvironmentVariableIsEmpty("JP_SHOT_DIR")) { QTest::qWait(100); c->grab().save(qEnvironmentVariable("JP_SHOT_DIR") + "/wrappoints.png"); }
        // Dragging the middle of an edge adds a point.
        const QPointF a = s->transform().map(s->wrap.points[0]), b = s->transform().map(s->wrap.points[1]);
        const QPointF mid = (a + b) / 2;
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, view(mid));
        QTest::mouseMove(vp, view(mid + QPointF(0, -10)));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, view(mid + QPointF(0, -10)));
        QCOMPARE(s->wrap.points.size(), n + 1);
        // Ctrl+click deletes it again.
        QTest::mouseClick(vp, Qt::LeftButton, Qt::ControlModifier, view(mid + QPointF(0, -10)));
        QCOMPARE(s->wrap.points.size(), n);
        // Undo walks back to the starting outline.
        w.editor()->undo();
        w.editor()->undo();
        w.editor()->undo();
        jp::Item *s2 = w.editor()->doc()->pages[0]->items[1].get();
        QCOMPARE(s2->wrap.points.size(), n);
        QVERIFY(std::abs(s2->transform().map(s2->wrap.points).boundingRect().right() - 250) < 2);
        // Esc finishes.
        w.editor()->select(s2->id);
        w.editor()->setWrapItem(s2->id);
        QTest::keyClick(vp, Qt::Key_Escape);
        QVERIFY(w.editor()->wrapItem.isEmpty());
    }

    // Edit Points: drag a corner, Ctrl+click a point to delete it, Ctrl+click an
    // edge to add one, all with real mouse events on the canvas.
    void editPoints()
    {
        jp::MainWindow w;
        w.resize(1200, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto doc = jp::Document::blank(QSizeF(612, 792));
        auto sh = std::make_shared<jp::ShapeItem>();
        sh->shape = QStringLiteral("rect");
        sh->rect = QRectF(200, 200, 100, 100);
        sh->fill = jp::Fill::solid(jp::ColorRef::rgb(Qt::red));
        doc->pages[0]->items.push_back(sh);
        w.editor()->setDocument(std::move(doc));
        jp::ShapeItem *s = static_cast<jp::ShapeItem *>(w.editor()->doc()->pages[0]->items[0].get());
        w.editor()->select(s->id);
        QTest::qWait(50);
        w.act(QStringLiteral("shape.editPoints"))->trigger();
        QCOMPARE(w.editor()->pointsItem, s->id);
        QVERIFY(!s->customPath.isEmpty());
        jp::Canvas *c = w.canvas();
        QWidget *vp = c->viewport();
        auto view = [&](QPointF page) { return c->pageToView(page).toPoint(); };
        // Drag the bottom-right corner (300,300) to (340,330).
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, view(QPointF(300, 300)));
        QTest::mouseMove(vp, view(QPointF(320, 315)));
        QTest::mouseMove(vp, view(QPointF(340, 330)));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, view(QPointF(340, 330)));
        QRectF b = s->transform().map(s->customPath).boundingRect();
        QVERIFY2(std::abs(b.right() - 340) < 2 && std::abs(b.bottom() - 330) < 2, qPrintable(QStringLiteral("bounds %1,%2 %3x%4").arg(b.x()).arg(b.y()).arg(b.width()).arg(b.height())));
        // The frame follows the outline.
        QVERIFY(std::abs(s->rect.right() - 340) < 2);
        const int before = s->customPath.elementCount();
        // Ctrl+click the middle of the top edge adds a point.
        QTest::mousePress(vp, Qt::LeftButton, Qt::ControlModifier, view(QPointF(250, 200)));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::ControlModifier, view(QPointF(250, 200)));
        QCOMPARE(s->customPath.elementCount(), before + 1);
        // Ctrl+click that new point deletes it again.
        QTest::mousePress(vp, Qt::LeftButton, Qt::ControlModifier, view(QPointF(250, 200)));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::ControlModifier, view(QPointF(250, 200)));
        QCOMPARE(s->customPath.elementCount(), before);
        // Undo restores the drag's starting outline step by step.
        w.editor()->undo();
        w.editor()->undo();
        w.editor()->undo();
        b = w.editor()->doc()->pages[0]->items[0]->transform().map(static_cast<jp::ShapeItem *>(w.editor()->doc()->pages[0]->items[0].get())->customPath).boundingRect();
        QVERIFY2(std::abs(b.right() - 300) < 1, "undo did not restore the corner");
    }

    // A run that doesn't say it's bold isn't, whatever the paragraph's first
    // run is: after a bold lead-in, the rest of a .pub paragraph (its runs
    // state only what they turn on) came out bold and underlined.
    void runsDontInheritFirstRun()
    {
        auto doc = Document::blank(QSizeF(612, 792));
        const QString text = QStringLiteral("and the rest of this paragraph is plain text that wraps across several lines of a narrow box");
        auto box = [&](bool explicitPlain, double y) {
            auto t = std::make_shared<TextItem>();
            t->rect = QRectF(72, y, 220, 200);
            t->storyId = doc->createStory();
            QTextCursor c(doc->storyDoc(t->storyId));
            QTextCharFormat lead;
            lead.setFontFamilies({QStringLiteral("Carlito")});
            lead.setFontPointSize(12);
            lead.setFontWeight(QFont::Bold);
            lead.setFontUnderline(true);
            c.insertText(QStringLiteral("NOTE: "), lead);
            QTextCharFormat rest;
            rest.setFontFamilies({QStringLiteral("Carlito")});
            rest.setFontPointSize(12);
            if (explicitPlain) {
                rest.setFontWeight(QFont::Normal);
                rest.setFontUnderline(false);
            }
            c.insertText(text, rest);
            doc->pages[0]->items.push_back(t);
            return t;
        };
        auto unsaid = box(false, 72), said = box(true, 400);
        LayoutCache cache;
        RenderOptions opt;
        auto lines = [&](const std::shared_ptr<TextItem> &t) {
            QStringList out;
            for (const auto &li : cache.textFrame(*doc, *t, 1, opt).layout->lineInfo(0)) out << li.text;
            return out;
        };
        const QStringList a = lines(unsaid), b = lines(said);
        QVERIFY(b.size() >= 3);
        QCOMPARE(a, b);
    }

    // The Selection Pane lists the page's objects by name, the one in front first. A row picks the object; a name typed in a row names it; a box hides or shows it (a hidden object is not
    // drawn, and Show All and Hide All set every box); the buttons and a drag move it in the order. Each change is one step of Undo, and the names and the hidden marks are kept in a
    // saved .jpub file.
    void selectionPaneListsNamesHidesAndOrdersObjects()
    {
        jp::MainWindow w;
        w.resize(1200, 900);
        w.show();
        jp::Editor *ed = w.editor();
        ed->setDocument(jp::Document::blank(QSizeF(612, 792)));
        auto add = [&](const QString &name, const QColor &color, double x) {
            auto s = std::make_shared<jp::ShapeItem>();
            s->name = name;
            s->rect = QRectF(x, 100, 100, 100);
            s->fill = jp::Fill::solid(jp::ColorRef::rgb(color));
            s->stroke = jp::Stroke::none();
            ed->doc()->pages[0]->items.push_back(s);
            return s->id;
        };
        const QString back = add(QStringLiteral("Back"), Qt::red, 50), middle = add(QString(), Qt::blue, 150), front = add(QStringLiteral("Front"), Qt::green, 250);
        auto item = [&](const QString &id) { return ed->doc()->item(id); };
        auto order = [&] {
            QStringList ids;
            for (const auto &it : ed->surfaceItems()) ids << it->id;
            return ids;
        };
        auto greenShown = [&] {
            jp::PaintContext ctx;
            ctx.doc = ed->doc();
            ctx.cache = &ed->cache();
            return jp::Renderer::renderToImage(ctx, 0, 1.0).pixelColor(300, 150) == QColor(Qt::green);
        };
        QAction *open = w.act(QStringLiteral("arr.selectionPane"));
        QVERIFY(open);
        QVERIFY(open->isEnabled());
        open->trigger();
        auto *list = w.findChild<QListWidget *>(QStringLiteral("selectionList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 3);
        QCOMPARE(list->item(0)->text(), QStringLiteral("Front"));
        QCOMPARE(list->item(2)->text(), QStringLiteral("Back"));
        QVERIFY(!list->item(1)->text().isEmpty());   // (an object with no name of its own shows its kind and its number)
        QCOMPARE(list->item(0)->checkState(), Qt::Checked);
        // A row picks the object.
        list->setCurrentRow(2);
        QCOMPARE(ed->selection(), QStringList{back});
        // A name typed in a row names the object, as one step of Undo.
        list->item(2)->setText(QStringLiteral("Logo"));
        QTRY_COMPARE(item(back)->name, QStringLiteral("Logo"));
        ed->undo();
        QCOMPARE(item(back)->name, QStringLiteral("Back"));
        ed->redo();
        QCOMPARE(item(back)->name, QStringLiteral("Logo"));
        // A box hides the object: it is not drawn, and Undo shows it again.
        QVERIFY(greenShown());
        QTRY_COMPARE(list->item(0)->text(), QStringLiteral("Front"));
        list->item(0)->setCheckState(Qt::Unchecked);
        QTRY_VERIFY(item(front)->hidden);
        QVERIFY(!greenShown());
        QTRY_COMPARE(list->item(0)->checkState(), Qt::Unchecked);
        ed->undo();
        QVERIFY(!item(front)->hidden);
        QVERIFY(greenShown());
        // Hide All and Show All.
        auto *hideAll = w.findChild<QAbstractButton *>(QStringLiteral("selectionHideAll"));
        auto *showAll = w.findChild<QAbstractButton *>(QStringLiteral("selectionShowAll"));
        QVERIFY(hideAll && showAll);
        hideAll->click();
        QTRY_VERIFY(item(back)->hidden && item(middle)->hidden && item(front)->hidden);
        showAll->click();
        QTRY_VERIFY(!item(back)->hidden && !item(middle)->hidden && !item(front)->hidden);
        // The buttons and a drag move the object in the order (the list is front first).
        QCOMPARE(order(), (QStringList{back, middle, front}));
        QTRY_COMPARE(list->count(), 3);
        list->setCurrentRow(0);
        auto *backward = w.findChild<QAbstractButton *>(QStringLiteral("selectionBackward"));
        QVERIFY(backward);
        backward->click();
        QCOMPARE(order(), (QStringList{back, front, middle}));
        ed->undo();
        QCOMPARE(order(), (QStringList{back, middle, front}));
        QTRY_COMPARE(list->count(), 3);
        QVERIFY(list->model()->moveRow(QModelIndex(), 0, QModelIndex(), 3));
        QTRY_COMPARE(order(), (QStringList{front, back, middle}));
        ed->undo();
        QCOMPARE(order(), (QStringList{back, middle, front}));
        // Names and hidden marks are kept in the saved file.
        QTRY_COMPARE(list->count(), 3);
        list->item(1)->setText(QStringLiteral("Photo"));
        QTRY_COMPARE(item(middle)->name, QStringLiteral("Photo"));
        QTRY_COMPARE(list->item(2)->checkState(), Qt::Checked);
        list->item(2)->setCheckState(Qt::Unchecked);
        QTRY_VERIFY(item(back)->hidden);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString err;
        QVERIFY2(jp::savePublication(*ed->doc(), dir.filePath(QStringLiteral("a.jpub")), QImage(), &err), qPrintable(err));
        auto again = jp::loadPublication(dir.filePath(QStringLiteral("a.jpub")), &err);
        QVERIFY2(again, qPrintable(err));
        QCOMPARE(again->item(middle)->name, QStringLiteral("Photo"));
        QCOMPARE(again->item(front)->name, QStringLiteral("Front"));
        QVERIFY(again->item(back)->hidden);
        QVERIFY(!again->item(front)->hidden);
    }

    // An arrow key moves the selected object by the program's step, Alt by one pixel, and each press is its own step of Undo.
    void anArrowKeyMovesTheSelectedObjectByTheNudgeStepAndAltByOnePixel()
    {
        jp::MainWindow w;
        w.resize(1200, 900);
        w.show();
        jp::Editor *ed = w.editor();
        ed->setDocument(jp::Document::blank(QSizeF(612, 792)));
        auto a = ed->newTextBox(QRectF(50, 50, 100, 40), QStringLiteral("alpha"));
        ed->addItem(a);
        const QString id = a->id;
        ed->select(id);
        w.canvas()->setFocus();
        const double step = jp::Settings::get().nudge();
        QTest::keyClick(w.canvas(), Qt::Key_Right);
        QVERIFY(std::abs(ed->doc()->item(id)->rect.x() - (50 + step)) < 0.001);
        QTest::keyClick(w.canvas(), Qt::Key_Down);
        QVERIFY(std::abs(ed->doc()->item(id)->rect.y() - (50 + step)) < 0.001);
        const double x = ed->doc()->item(id)->rect.x();
        QTest::keyClick(w.canvas(), Qt::Key_Left, Qt::AltModifier);
        QVERIFY(std::abs(ed->doc()->item(id)->rect.x() - (x - 1.0 / w.canvas()->ppp())) < 0.001);
        QTest::keyClick(w.canvas(), Qt::Key_Up);
        QVERIFY(std::abs(ed->doc()->item(id)->rect.y() - 50) < 0.001);
    }

    // A hidden object is left out of Select All, Tab, Find, and what a screen reader is told; the Selection Pane can still pick it, and then it can be moved and deleted; a copy of it is hidden too.
    void hiddenObjectsAreLeftOutOfSelectAllTabFindAndTheObjectList()
    {
        jp::MainWindow w;
        w.resize(1200, 900);
        w.show();
        jp::Editor *ed = w.editor();
        ed->setDocument(jp::Document::blank(QSizeF(612, 792)));
        auto a = ed->newTextBox(QRectF(50, 50, 100, 40), QStringLiteral("alpha"));
        auto h = ed->newTextBox(QRectF(50, 150, 100, 40), QStringLiteral("needle"));
        auto b = ed->newTextBox(QRectF(50, 250, 100, 40), QStringLiteral("beta"));
        for (const auto &it : {a, h, b}) ed->addItem(it);
        const QString ida = a->id, idh = h->id, idb = b->id;
        ed->doc()->item(idh)->hidden = true;
        w.act(QStringLiteral("edit.selectAll"))->trigger();
        QCOMPARE(ed->selection(), (QStringList{ida, idb}));
        ed->clearSelection();
        w.canvas()->setFocus();
        QTest::keyClick(w.canvas(), Qt::Key_Tab);
        QCOMPARE(ed->selection(), QStringList{ida});
        QTest::keyClick(w.canvas(), Qt::Key_Tab);
        QCOMPARE(ed->selection(), QStringList{idb});
        QTest::keyClick(w.canvas(), Qt::Key_Tab, Qt::ShiftModifier);
        QCOMPARE(ed->selection(), QStringList{ida});
        bool found = false;
        for (const jp::FindStory &s : jp::findStories(*ed->doc())) found = found || s.itemId == idh;
        QVERIFY(!found);
        auto *access = static_cast<jp::CanvasAccessible *>(QAccessible::queryAccessibleInterface(w.canvas()));
        QVERIFY(access);
        QStringList told;
        for (int i = 0; i < access->childCount(); ++i)
            if (QAccessibleInterface *child = access->child(i)) told << child->text(QAccessible::Name);
        QVERIFY2(told.join(QLatin1Char('|')).contains(QStringLiteral("alpha")), qPrintable(told.join(QLatin1Char('|'))));
        QVERIFY2(!told.join(QLatin1Char('|')).contains(QStringLiteral("needle")), qPrintable(told.join(QLatin1Char('|'))));
        // The Selection Pane picks it; it moves, and a copy of it is hidden too.
        ed->select(idh);
        const QRectF was = ed->doc()->item(idh)->rect;
        ed->moveSelectionBy(10, 0);
        QCOMPARE(ed->doc()->item(idh)->rect.x(), was.x() + 10);
        ed->duplicateSelection();
        QCOMPARE(int(ed->selection().size()), 1);
        QVERIFY(ed->selection().first() != idh);
        QVERIFY(ed->doc()->item(ed->selection().first())->hidden);
        ed->deleteSelection();
        ed->select(idh);
        ed->deleteSelection();
        QVERIFY(!ed->doc()->item(idh));
    }

    // A name given in the Selection Pane holds no control character and is at most 255 characters.
    void selectionPaneNamesAreCleaned()
    {
        jp::MainWindow w;
        w.show();
        jp::Editor *ed = w.editor();
        ed->setDocument(jp::Document::blank(QSizeF(612, 792)));
        auto s = std::make_shared<jp::ShapeItem>();
        ed->addItem(s);
        const QString id = s->id;
        w.act(QStringLiteral("arr.selectionPane"))->trigger();
        auto *list = w.findChild<QListWidget *>(QStringLiteral("selectionList"));
        QVERIFY(list && list->count() == 1);
        list->item(0)->setText(QStringLiteral("A\x01" "B\x0b") + QString(400, QLatin1Char('x')));
        QTRY_VERIFY(ed->doc()->item(id)->name.startsWith(QStringLiteral("ABxx")));
        QCOMPARE(ed->doc()->item(id)->name.size(), 255);
        QVERIFY(!ed->doc()->item(id)->name.contains(QChar(1)));
    }

    // A .pub file can't keep an object hidden: the person is asked before it is written, and a No leaves nothing written.
    void savingAsPubAsksAboutHiddenObjects()
    {
        jp::MainWindow w;
        w.show();
        jp::Editor *ed = w.editor();
        ed->setDocument(jp::Document::blank(QSizeF(612, 792)));
        auto s = std::make_shared<jp::ShapeItem>();
        s->hidden = true;
        ed->addItem(s);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString said;
        QMessageBox::ButtonRole answer = QMessageBox::RejectRole;
        QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, [&] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                said = box->text();
                for (QAbstractButton *b : box->buttons())
                    if (box->buttonRole(b) == answer) b->click();
            }
        });
        timer.start(20);
        const QString path = dir.filePath(QStringLiteral("a.pub"));
        QVERIFY(!w.saveTo(path));
        QVERIFY(said.contains(QStringLiteral("Hidden objects (the .pub format can't keep them hidden, so they are visible the next time it opens)")));
        QVERIFY(!QFileInfo::exists(path));
        // A .jpub keeps it hidden, so nothing is asked.
        said.clear();
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("a.jpub"))));
        QVERIFY(said.isEmpty());
        answer = QMessageBox::AcceptRole;
        QVERIFY(w.saveTo(path));
        QVERIFY(QFileInfo::exists(path));
    }

    // The warning before a .pub save is the shared one: it shows the list (the writer's own, here a hidden object, and the password and the final mark), each choice does what it says, a
    // publication that loses nothing shows nothing, and Check Compatibility lists the same without saving.
    void aLossyPubSaveShowsTheListAndEachChoiceDoesWhatItSays()
    {
        jp::lossyForgetAll();
        const auto reset = qScopeGuard([] {
            jp::setLossyStandIn(nullptr);
            jp::lossyForgetAll();
        });
        jp::MainWindow w;
        w.show();
        jp::Editor *ed = w.editor();
        ed->setDocument(jp::Document::blank(QSizeF(612, 792)));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        int asked = 0;
        QString seen, own;
        jp::LossyChoice answer = jp::LossyChoice::SaveAnyway;
        bool tick = false;
        jp::setLossyStandIn([&](const jp::LossyAsk &a, bool *dontAsk) {
            ++asked;
            seen = a.lost.join(QLatin1Char('\n'));
            own = a.ownFormat;
            *dontAsk = tick;
            return answer;
        });
        // Nothing lost: nothing is shown, twice (the second save uses what was found).
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("plain.pub"))));
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("plain.pub"))));
        QCOMPARE(asked, 0);
        // A .jpub shows nothing either.
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("plain.jpub"))));
        QCOMPARE(asked, 0);
        // A change that loses something is seen at the next save.
        auto s = std::make_shared<jp::ShapeItem>();
        s->hidden = true;
        ed->addItem(s);
        const QString pub = dir.filePath(QStringLiteral("a.pub")), jpub = dir.filePath(QStringLiteral("a.jpub"));
        QVERIFY(w.saveTo(pub));
        QCOMPARE(asked, 1);
        QVERIFY2(seen.contains(QStringLiteral("Hidden objects")), qPrintable(seen));
        QCOMPARE(own, QStringLiteral(".jpub"));
        QVERIFY(QFileInfo::exists(pub));
        QFile written(pub);
        QVERIFY(written.open(QIODevice::ReadOnly));
        const QByteArray pubBytes = written.readAll();
        written.close();
        // Cancel: nothing written, still unsaved.
        ed->change(QStringLiteral("Add"), [&] { ed->addItem(std::make_shared<jp::ShapeItem>()); });
        QVERIFY(ed->isModified());
        answer = jp::LossyChoice::Cancel;
        QVERIFY(!w.saveTo(pub));
        QVERIFY(ed->isModified());
        QCOMPARE(ed->filePath(), pub);
        QFile again(pub);
        QVERIFY(again.open(QIODevice::ReadOnly));
        QCOMPARE(again.readAll(), pubBytes);
        again.close();
        // Save as the own format: a .jpub beside it, the window is that file and saved, and the .pub is as it was.
        answer = jp::LossyChoice::SaveOwnFormat;
        QVERIFY(w.saveTo(pub));
        QVERIFY(QFileInfo::exists(jpub));
        QCOMPARE(ed->filePath(), jpub);
        QVERIFY(!ed->isModified());
        QVERIFY2(w.windowTitle().startsWith(QStringLiteral("a - ")), qPrintable(w.windowTitle()));   // (the name, without its ending)
        QFile last(pub);
        QVERIFY(last.open(QIODevice::ReadOnly));
        QCOMPARE(last.readAll(), pubBytes);
        last.close();
        // Don't ask again: the next save of that file is not asked, and the status bar names what was left out.
        answer = jp::LossyChoice::SaveAnyway;
        tick = true;
        asked = 0;
        QVERIFY(w.saveTo(pub));
        QCOMPARE(asked, 1);
        QVERIFY(w.saveTo(pub));
        QCOMPARE(asked, 1);
        // (the box is off for this file, and the status bar says what was left out)
        QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("Hidden objects")), qPrintable(w.statusBar()->currentMessage()));
        // The final mark and a password are in the same list.
        jp::lossyForgetAll();
        tick = false;
        QStringList told;
        w.setNotifier([&](const QString &, const QString &text) { told << text; });
        QVERIFY(w.saveTo(jpub));
        w.setMarkedFinal(true);   // (a .pub file can't hold the mark, so it is a .jpub that is marked)
        asked = 0;
        QVERIFY(w.saveTo(pub));
        QCOMPARE(asked, 1);
        QVERIFY2(seen.contains(QStringLiteral("final")), qPrintable(seen));
        asked = 0;
        w.checkCompatibility();
        QVERIFY(!told.isEmpty() && told.last().contains(QStringLiteral("Hidden objects")));
        QCOMPARE(asked, 0);
        // A notifier and no stand-in: nothing is asked, the save goes on.
        jp::setLossyStandIn(nullptr);
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("quiet.pub"))));
        QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral("quiet.pub"))));
        // (a picture of the real box, when asked for with JO_LOSSY_SHOT: the folder to put it in)
        w.setNotifier(nullptr);
        if (!qEnvironmentVariableIsEmpty("JO_LOSSY_SHOT")) {
            jp::lossyForgetAll();
            QTimer finder;
            QObject::connect(&finder, &QTimer::timeout, [&] {
                auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (!box) return;
                box->grab().save(qEnvironmentVariable("JO_LOSSY_SHOT") + QStringLiteral("/pub.png"));
                for (QAbstractButton *b : box->buttons())
                    if (box->buttonRole(b) == QMessageBox::RejectRole) b->click();
            });
            finder.start(20);
            QVERIFY(!w.saveTo(pub));
        }
    }

    // A page of 20,000 objects: the pane lists them, Select All, a nudge, and a drag of a row 1,000 places each do work that grows with the number of objects, not with its square
    // (a list copied for each row, a search of the selection for each id, or a list built again for each change takes minutes). The work is counted (rows the pane reads and makes,
    // objects the document walks, the index of where objects are made again), not timed; the time is only a very loose check that nothing is stuck.
    void aPageOfTwentyThousandObjectsIsHandledQuickly()
    {
        const int n = 20000;
        jp::MainWindow w;
        w.resize(1200, 900);
        w.show();
        jp::Editor *ed = w.editor();
        ed->setDocument(jp::Document::blank(QSizeF(612, 792)));
        for (int i = 0; i < n; ++i) {
            auto s = std::make_shared<jp::ShapeItem>();
            s->rect = QRectF(i % 500, i / 500, 5, 5);
            ed->doc()->pages[0]->items.push_back(s);
        }
        QElapsedTimer clock;
        clock.start();
        auto stuck = [&](const char *what) {
            const qint64 ms = clock.elapsed();
            clock.restart();
            QVERIFY2(ms < 60000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")), qPrintable(QStringLiteral("%1 took %2 ms").arg(QLatin1String(what)).arg(ms)));
        };
        const qint64 rows0 = jp::SelectionPane::rowsTouchedForTest();
        w.act(QStringLiteral("arr.selectionPane"))->trigger();
        auto *list = w.findChild<QListWidget *>(QStringLiteral("selectionList"));
        QVERIFY(list);
        QCOMPARE(list->count(), n);
        // Opening: each object is read once and made one row.
        QCOMPARE(jp::SelectionPane::rowsTouchedForTest() - rows0, qint64(2 * n));
        stuck("opening the pane");

        const qint64 rows1 = jp::SelectionPane::rowsTouchedForTest(), refreshes1 = jp::SelectionPane::refreshesForTest();
        const qint64 walked1 = jp::Document::itemsWalkedForTest();
        const int indexed1 = ed->doc()->findIndexingsForTest();
        w.act(QStringLiteral("edit.selectAll"))->trigger();
        QCOMPARE(int(ed->selection().size()), n);
        w.findChild<jp::SelectionPane *>(QStringLiteral("selectionPane"))->refresh();   // (the pane follows the selection)
        QCOMPARE(list->currentRow(), 0);
        // Select All: one pass over the objects, and the pane read again once or twice (its own refresh, and the one the change queued), its rows read and none made again.
        QVERIFY2(jp::SelectionPane::refreshesForTest() - refreshes1 <= 2, qPrintable(QString::number(jp::SelectionPane::refreshesForTest() - refreshes1)));
        QVERIFY2(jp::SelectionPane::rowsTouchedForTest() - rows1 <= 2 * n, qPrintable(QString::number(jp::SelectionPane::rowsTouchedForTest() - rows1)));
        QVERIFY2(jp::Document::itemsWalkedForTest() - walked1 <= 2 * n, qPrintable(QString::number(jp::Document::itemsWalkedForTest() - walked1)));
        QVERIFY(ed->doc()->findIndexingsForTest() - indexed1 <= 2);
        stuck("Select All");

        const qint64 walked2 = jp::Document::itemsWalkedForTest();
        const int indexed2 = ed->doc()->findIndexingsForTest();
        ed->moveSelectionBy(3, 3);
        // A nudge: each selected object is looked up in the index once, and the objects are walked once (more would be a search of the selection for each id).
        QVERIFY2(jp::Document::itemsWalkedForTest() - walked2 <= 2 * n, qPrintable(QString::number(jp::Document::itemsWalkedForTest() - walked2)));
        QVERIFY(ed->doc()->findIndexingsForTest() - indexed2 <= 2);
        stuck("a nudge");

        const QString moved = ed->surfaceItems()[19999]->id;
        const qint64 rows3 = jp::SelectionPane::rowsTouchedForTest(), refreshes3 = jp::SelectionPane::refreshesForTest(), moves3 = jp::SelectionPane::movesForTest();
        const qint64 walked3 = jp::Document::itemsWalkedForTest();
        QVERIFY(list->model()->moveRow(QModelIndex(), 0, QModelIndex(), 1000));
        QCOMPARE(ed->surfaceItems()[19999 - 999]->id, moved);
        // A drag of one row 1,000 places is one move handed to the app (not one for each place it passes), and the list is read at most twice.
        QCOMPARE(jp::SelectionPane::movesForTest() - moves3, qint64(1));
        QVERIFY2(jp::SelectionPane::refreshesForTest() - refreshes3 <= 2, qPrintable(QString::number(jp::SelectionPane::refreshesForTest() - refreshes3)));
        QVERIFY2(jp::SelectionPane::rowsTouchedForTest() - rows3 <= 2 * n, qPrintable(QString::number(jp::SelectionPane::rowsTouchedForTest() - rows3)));
        QVERIFY2(jp::Document::itemsWalkedForTest() - walked3 <= 2 * n, qPrintable(QString::number(jp::Document::itemsWalkedForTest() - walked3)));
        stuck("a drag of 1,000 places");
    }

    // A text frame in a turned group turns and moves with its group, as a drawn shape does
    // (the frame kept its own place and angle, and the text stood flat beside its turned box).
    void textInTurnedGroupFollowsGroup()
    {
        struct Seen : QuietPainter {
            QRectF text;
            double textTurn = 0;
            int texts = 0;
            void startTextObject(const librevenge::RVNGPropertyList &p) override
            {
                text = QRectF(p["svg:x"]->getDouble(), p["svg:y"]->getDouble(), p["svg:width"]->getDouble(), p["svg:height"]->getDouble());
                textTurn = p["librevenge:rotate"] ? p["librevenge:rotate"]->getDouble() : 0;
                ++texts;
            }
        };
        const auto emu = [](double inches) { return int(inches * 914400); };
        const auto run = [&](Seen &seen, double groupTurn, bool inGroup, double ownTurn = 0) {
            libmspub::MSPUBCollector c(&seen);
            c.setWidthInEmu(emu(8.5));
            c.setHeightInEmu(emu(11));
            c.addPage(1);
            c.setNextPage(1);
            if (inGroup) {
                c.beginGroup();
                c.setCurrentGroupSeqNum(10);
                c.setShapeCoordinatesInEmu(10, emu(1), emu(1), emu(5), emu(3));
                c.setShapeRotation(10, groupTurn);
            }
            c.setShapeOrder(11);
            c.setShapeType(11, libmspub::RECTANGLE);
            c.setShapeCoordinatesInEmu(11, emu(1), emu(1), emu(2), emu(2));
            if (ownTurn != 0)
                c.setShapeRotation(11, ownTurn);
            {
                std::vector<unsigned char> chars{'H', 'i'};
                std::vector<libmspub::TextSpan> spans{libmspub::TextSpan(chars, libmspub::CharacterStyle())};
                c.addTextString(std::vector<libmspub::TextParagraph>{libmspub::TextParagraph(spans, libmspub::ParagraphStyle())}, 7);
                c.addTextShape(7, 11);
            }
            if (inGroup) {
                c.endGroup();
                c.setShapePage(10, 1);
            } else {
                c.setShapePage(11, 1);
            }
            c.go();
        };
        // A group turned a quarter turn: the frame takes the group's turn, and its middle swings about the group's middle.
        Seen flat, ownTurned, turned, same;
        run(flat, 0, false);
        run(ownTurned, 0, false, 90);
        run(turned, 90, true);
        QCOMPARE(flat.texts, 1);
        QCOMPARE(turned.texts, 1);
        QCOMPARE(flat.textTurn, 0.0);
        QVERIFY2(qAbs(ownTurned.textTurn) > 89, qPrintable(QString::number(ownTurned.textTurn)));
        QCOMPARE(turned.textTurn, ownTurned.textTurn);
        // The frame's middle is 1.5 inches left of and half an inch above the group's middle: a clockwise quarter turn
        // about the group's middle takes that offset (-1.5, -0.5) to (0.5, -1.5), a move of (2, -1).
        QVERIFY2(qAbs(turned.text.center().x() - (flat.text.center().x() + 2.0)) < 0.01 && qAbs(turned.text.center().y() - (flat.text.center().y() - 1.0)) < 0.01,
                 qPrintable(QStringLiteral("%1,%2 from %3,%4").arg(turned.text.center().x()).arg(turned.text.center().y()).arg(flat.text.center().x()).arg(flat.text.center().y())));
        QCOMPARE(turned.text.size(), flat.text.size());
        // A group that is not turned leaves its frames where they were.
        run(same, 0, true);
        QCOMPARE(same.text, flat.text);
        QCOMPARE(same.textTurn, 0.0);
    }
};

JP_TEST_CLASS(PubObjectsTests)
#include "tst_pub_objects.moc"
