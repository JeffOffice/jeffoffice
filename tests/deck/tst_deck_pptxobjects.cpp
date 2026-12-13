// JeffDeck's tests of diagrams, equations, and charts in a presentation file.
#include "deckhelpers.h"
#include "../localepin.h"

#include <iterator>

namespace {

// A package of the shape the object checks read (a zip's signature, a body, an empty central directory): what an object of ours holds, built here from plain bytes.
QByteArray objectPackage(const QByteArray &body)
{
    QByteArray end(22, '\0');
    end[0] = 'P';
    end[1] = 'K';
    end[2] = 5;
    end[3] = 6;
    return QByteArray("PK\x03\x04", 4) + body + end;
}

// Slide 1 with an object frame for each of `bytes`, each linked as a package part of its own (the first is rId4); `progIds` names their programs. `target` of the first can be another part.
Parts objectPptx(const QStringList &progIds, const QList<QByteArray> &bytes, const QString &firstTarget = QString(), const QString &relType = QStringLiteral("oleObject"))
{
    Parts p = samplePptx();
    QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml), frames;
    for (int i = 0; i < bytes.size(); ++i) {
        const int id = 20 + i * 2;
        frames += QStringLiteral("<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=\"%1\" name=\"Object %1\"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr>"
                                 "<p:xfrm><a:off x=\"%2\" y=\"914400\"/><a:ext cx=\"914400\" cy=\"914400\"/></p:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/presentationml/2006/ole\">"
                                 "<p:oleObj name=\"Object\" r:id=\"rId%3\" imgW=\"914400\" imgH=\"914400\" progId=\"%4\"><p:embed/>%5</p:oleObj></a:graphicData></a:graphic></p:graphicFrame>")
                      .arg(id).arg(914400 + i * 1000000).arg(4 + i).arg(progIds.value(i), pictureShape(id + 1, 914400 + i * 1000000, 914400));
        const QString name = QStringLiteral("/ppt/embeddings/object%1.bin").arg(i + 1);
        p.rels << Rel{"/ppt/slides/slide1.xml", relType, i == 0 && !firstTarget.isEmpty() ? firstTarget : name};
        if (i > 0 || firstTarget.isEmpty()) p.data[name] = {QStringLiteral("application/vnd.openxmlformats-officedocument.oleObject"), bytes[i]};
    }
    xml.replace(QStringLiteral("</p:spTree>"), frames + QStringLiteral("</p:spTree>"));
    p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
    return p;
}

// The kept objects of a slide: how many, and the package bytes of each.
QList<QByteArray> keptObjects(const Page &page)
{
    QList<QByteArray> out;
    for (const QJsonValue &v : page.props.value(QStringLiteral("charts")).toArray())
        if (v.toObject().value(QStringLiteral("kind")).toString() == QLatin1String("object")) out << QByteArray::fromBase64(v.toObject().value(QStringLiteral("data")).toString().toLatin1());
    return out;
}

QStringList embeddingParts(const Exported &e)
{
    QStringList out;
    for (const QString &name : e.pkg.partNames())
        if (name.startsWith(QLatin1String("/ppt/embeddings/"), Qt::CaseInsensitive)) out << name;
    return out;
}

// Puts the caps back however a check ends.
struct LimitsGuard {
    ~LimitsGuard() { office::ole::resetLimits(); }
};

// The pictures of a slide: how many.
int picturesOf(const Page &page)
{
    int n = 0;
    walkItems(page.items, [&](const ItemPtr &it) { n += it->type() == ItemType::Picture ? 1 : 0; });
    return n;
}

// The id of the picture of the first kept object of a slide.
QString firstObjectId(const Page &page)
{
    for (const QJsonValue &v : page.props.value(QStringLiteral("charts")).toArray())
        if (v.toObject().value(QStringLiteral("kind")).toString() == QLatin1String("object")) return v.toObject().value(QStringLiteral("item")).toString();
    return QString();
}

// The same file with every object frame linked to the first one's package (so they name one part), the others' parts dropped.
Parts sharingOnePackage(Parts p, int count)
{
    for (Rel &r : p.rels)
        if (r.type == QLatin1String("oleObject")) r.target = QStringLiteral("/ppt/embeddings/object1.bin");
    for (int i = 2; i <= count; ++i) p.data.remove(QStringLiteral("/ppt/embeddings/object%1.bin").arg(i));
    return p;
}

} // namespace

class DeckPptxObjectsTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }

    // What can't be read yet is kept to write back, with its place.
    void importKeepsUnreadFrames()
    {
        QString err;
        auto d = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(d, qPrintable(err));
        const QJsonArray unread = d->pages[0]->props.value(QStringLiteral("unread")).toArray();
        QCOMPARE(int(unread.size()), 1);
        const QJsonObject frame = unread[0].toObject();
        QCOMPARE(frame.value(QStringLiteral("x")).toDouble(), 72.0);
        QCOMPARE(frame.value(QStringLiteral("y")).toDouble(), 144.0);
        QCOMPARE(frame.value(QStringLiteral("w")).toDouble(), 288.0);
        QCOMPARE(frame.value(QStringLiteral("h")).toDouble(), 108.0);
        // The XML stands alone: it parses by itself, with the prefixes it uses declared.
        QDomDocument dom;
        QString why;
        QVERIFY2(office::parseXml(frame.value(QStringLiteral("xml")).toString().toUtf8(), &dom, &why), qPrintable(why));
        QVERIFY(office::isElement(dom.documentElement(), office::ns::P, QStringLiteral("graphicFrame")));
        QVERIFY(frame.value(QStringLiteral("xml")).toString().contains(QStringLiteral("Cell &amp; &lt;1&gt;")));
        QCOMPARE(dom.documentElement().elementsByTagNameNS(QString::fromLatin1(office::ns::A.data()), QStringLiteral("t")).at(0).toElement().text(), QStringLiteral("Cell & <1>"));
        // The chart and the object on the second slide have pictures of themselves to read in their
        // place; where the reader can't read pictures yet, they are kept like that frame.
        const QJsonArray second = d->pages[1]->props.value(QStringLiteral("unread")).toArray();
        QCOMPARE(int(second.size()), readerReadsPictures() ? 0 : 2);
        if (!second.isEmpty()) {
            const QString xml = second[0].toObject().value(QStringLiteral("xml")).toString();
            QVERIFY(xml.contains(QStringLiteral("AlternateContent")));
            QVERIFY(office::parseXml(xml.toUtf8(), &dom, &why));
            QCOMPARE(second[0].toObject().value(QStringLiteral("x")).toDouble(), 96.0);
            QCOMPARE(second[0].toObject().value(QStringLiteral("w")).toDouble(), 480.0);
            const QString object = second[1].toObject().value(QStringLiteral("xml")).toString();
            QVERIFY(object.contains(QStringLiteral("oleObj")));
            QVERIFY(office::parseXml(object.toUtf8(), &dom, &why));
            QCOMPARE(second[1].toObject().value(QStringLiteral("x")).toDouble(), 576.0);
        }
        // Nothing else is added for them.
        QCOMPARE(int(d->pages[0]->items.size()), readerReadsPictures() ? 6 : 5);
    }

private:
    static QJsonObject keptFrameOf(const Page &page, const QString &kind)
    {
        for (const QJsonValue &v : page.props.value(QStringLiteral("charts")).toArray())
            if (v.toObject().value(QStringLiteral("kind")).toString() == kind) return v.toObject();
        return QJsonObject();
    }
    // Every element called `name` (by local name) in `e` and below it, in document order.
    static void collectNamed(const QDomElement &e, const QString &name, QVector<QDomElement> *out)
    {
        if (e.localName() == name) out->append(e);
        for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) collectNamed(c, name, out);
    }
    // The graphic frame called `name` in the XML of a slide.
    static QDomElement frameNamed(const QDomElement &root, const QString &name)
    {
        QVector<QDomElement> all;
        collectNamed(root, QStringLiteral("graphicFrame"), &all);
        for (const QDomElement &f : std::as_const(all))
            if (office::child(office::child(f, office::ns::P, QStringLiteral("nvGraphicFramePr")), office::ns::P, QStringLiteral("cNvPr")).attribute(QStringLiteral("name")) == name) return f;
        return QDomElement();
    }
    static QByteArray keptBytes(const QJsonObject &frame, const QString &part)
    {
        return QByteArray::fromBase64(frame.value(QStringLiteral("parts")).toObject().value(part).toObject().value(QStringLiteral("data")).toString().toLatin1());
    }
    // The SVG a picture is, drawn into pixels `size` big on a clear ground.
    static QImage svgPixels(const Document &d, const PictureItem &pic, const QSize &size)
    {
        QSvgRenderer svg(d.images.value(pic.imageId).bytes);
        QImage img(size, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter painter(&img);
        svg.render(&painter);
        return img;
    }

private Q_SLOTS:
    // A diagram on a slide is a picture of its drawing (an SVG, drawn from the shapes the drawing part holds, in the frame's place), and
    // what it is made of (the data, layout, style, and colors, the drawing, and the pictures in it) is kept with the slide to be written back.
    void importReadsDiagramsAsPictures()
    {
        QString err;
        auto d = deck::importPresentation(pack(diagramPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        const Page &page = *d->pages[0];
        const PictureItem *pic = keptPicture(*d, page, QStringLiteral("diagram"));
        QVERIFY(pic);
        QCOMPARE(pic->name, QStringLiteral("Diagram 8"));
        QCOMPARE(pic->altText, QStringLiteral("A process"));
        QCOMPARE(pic->rect, QRectF(72, 72, 288, 144));
        QCOMPARE(pic->imgRect, QRectF(0, 0, 288, 144));
        QCOMPARE(d->images.value(pic->imageId).format, QStringLiteral("svg"));
        // Drawn as the shapes are: in the theme's accent, in the color the shape names, with the white of the line and the text.
        const QByteArray svg = d->images.value(pic->imageId).bytes;
        QVERIFY(svg.contains("#b6420f"));
        QVERIFY(svg.contains("#336699"));
        QVERIFY(svg.contains("#fefefe"));   // the theme's lt1: the text, by the style's font reference
        QVERIFY(!svg.contains("JeffPub"));
        // The drawing is in points, and asks to be drawn three pixels to the point: a screen draws it at that size however far it is zoomed in.
        QSvgRenderer drawing(svg);
        QCOMPARE(drawing.viewBoxF(), QRectF(0, 0, 288, 144));
        QCOMPARE(drawing.defaultSize(), QSize(864, 432));
        QCOMPARE(d->images.value(pic->imageId).image().size(), QSize(1200, 600));   // and a picture of it is as large as a screen needs: 1200 across at least
        const QImage img = svgPixels(*d, *pic, QSize(288, 144));
        QCOMPARE(img.pixelColor(10, 45), QColor(0xB6, 0x42, 0x0F));    // the first shape, at 0 to 84 across and 36 to 108 down
        QCOMPARE(img.pixelColor(110, 45), QColor(0x33, 0x66, 0x99));   // the second, from 102 across
        QCOMPARE(img.pixelColor(210, 45), QColor(0x20, 0x90, 0x40));   // the third is filled with its picture
        QCOMPARE(img.pixelColor(100, 10).alpha(), 0);                   // nothing in between, or around
        QCOMPARE(img.pixelColor(10, 130).alpha(), 0);
        // The text is in the rectangle the drawing gives it: light letters in the middle of the first shape, none at its corner.
        bool light = false;
        for (int y = 56; y < 88 && !light; ++y)
            for (int x = 20; x < 64 && !light; ++x) light = img.pixelColor(x, y).red() > 0xE0 && img.pixelColor(x, y).green() > 0xE0;
        QVERIFY(light);
        // Only the unknown frame of the sample is left unread, and the diagram's frame is kept apart from it.
        QCOMPARE(int(page.props.value(QStringLiteral("unread")).toArray().size()), 1);
        const QJsonObject kept = keptFrameOf(page, QStringLiteral("diagram"));
        QCOMPARE(kept.value(QStringLiteral("item")).toString(), pic->id);
        QDomDocument dom;
        QString why;
        QVERIFY2(office::parseXml(kept.value(QStringLiteral("frameXml")).toString().toUtf8(), &dom, &why), qPrintable(why));
        QVERIFY(office::isElement(dom.documentElement(), office::ns::P, QStringLiteral("graphicFrame")));
        const Parts source = diagramPptx();
        const QJsonObject parts = kept.value(QStringLiteral("parts")).toObject();
        QCOMPARE(parts.keys(), (QStringList{"/ppt/diagrams/colors1.xml", "/ppt/diagrams/data1.xml", "/ppt/diagrams/drawing1.xml", "/ppt/diagrams/layout1.xml", "/ppt/diagrams/quickStyle1.xml", "/ppt/media/diagram1.png"}));
        for (const QString &name : parts.keys()) {
            QCOMPARE(keptBytes(kept, name), source.data.value(name).xml);
            QCOMPARE(parts.value(name).toObject().value(QStringLiteral("type")).toString(), source.data.value(name).type);
        }
        // The slide's links to them, as the file has them.
        const QJsonArray links = kept.value(QStringLiteral("links")).toArray();
        QCOMPARE(int(links.size()), 5);
        QStringList types;
        for (const QJsonValue &l : links) types << l.toObject().value(QStringLiteral("type")).toString().section(QLatin1Char('/'), -1);
        types.sort();
        QCOMPARE(types, (QStringList{"diagramColors", "diagramData", "diagramDrawing", "diagramLayout", "diagramQuickStyle"}));
    }

    // A diagram that has no drawing part (an older file) is kept as the frame it is, as before: nothing is shown for it.
    void importLeavesADiagramWithoutADrawingUnread()
    {
        QString err;
        auto d = deck::importPresentation(pack(diagramPptx(false, false)), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(!keptPicture(*d, *d->pages[0], QStringLiteral("diagram")));
        QCOMPARE(int(d->pages[0]->props.value(QStringLiteral("unread")).toArray().size()), 2);
        QCOMPARE(int(d->pages[0]->items.size()), readerReadsPictures() ? 6 : 5);
        // A drawing that isn't a drawing, or has no shapes to draw from, is the same.
        Parts p = diagramPptx();
        p.data["/ppt/diagrams/drawing1.xml"].xml = "<dsp:other xmlns:dsp=\"http://schemas.microsoft.com/office/drawing/2008/diagram\"/>";
        d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(!keptPicture(*d, *d->pages[0], QStringLiteral("diagram")));
        QCOMPARE(int(d->pages[0]->props.value(QStringLiteral("unread")).toArray().size()), 2);
        // A diagram whose data part is gone from the file is the same.
        p = diagramPptx();
        p.data.remove(QStringLiteral("/ppt/diagrams/data1.xml"));
        d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(!keptPicture(*d, *d->pages[0], QStringLiteral("diagram")));
    }

    // A diagram that many frames show is read and drawn once for each size and look, and its parts are kept once.
    void importDrawsADiagramOnceForTheFramesThatShowIt()
    {
        QMap<QString, QByteArray> zip;
        QString err;
        QVERIFY2(readZip(pack(diagramPptx()), zip, &err), qPrintable(err));
        QString slide = QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/slide1.xml")));
        const int at = int(slide.indexOf(QStringLiteral("<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=\"9\"")));
        const int end = int(slide.indexOf(QStringLiteral("</p:graphicFrame>"), at)) + 17;
        const QString frame = slide.mid(at, end - at);
        QString more;
        for (int i = 0; i < 60; ++i)
            more += QString(frame).replace(QStringLiteral("id=\"9\""), QStringLiteral("id=\"%1\"").arg(100 + i)).replace(QStringLiteral("Diagram 8"), QStringLiteral("Diagram %1").arg(100 + i))
                        .replace(QStringLiteral("x=\"914400\""), QStringLiteral("x=\"%1\"").arg(914400 + i * 1000));
        slide.insert(end, more);
        zip[QStringLiteral("ppt/slides/slide1.xml")] = slide.toUtf8();
        ZipWriter z;
        for (auto it = zip.cbegin(); it != zip.cend(); ++it) z.add(it.key(), it.value(), true);
        auto d = deck::importPresentation(z.finish(), &err);
        QVERIFY2(d, qPrintable(err));
        const QJsonArray kept = d->pages[0]->props.value(QStringLiteral("charts")).toArray();
        QCOMPARE(int(kept.size()), 61);
        QSet<QString> images;
        for (const QJsonValue &v : kept) {
            const Document::Loc at = d->find(v.toObject().value(QStringLiteral("item")).toString());
            QVERIFY(at.item && at.item->type() == ItemType::Picture);
            images << static_cast<const PictureItem *>(at.item)->imageId;
        }
        QCOMPARE(int(images.size()), 1);
        int svgs = 0;
        for (const ImageData &image : std::as_const(d->images)) svgs += image.format == QLatin1String("svg");
        QCOMPARE(svgs, 1);
    }

    // A save is held to what the reader of its format takes, and says what it left out: the objects of a slide and of the whole file, the cells of its tables, and the parts of
    // the package (limits lowered here; the real ones are asserted to be the reader's own). What the save wrote is read again whole, with no note at the reopen.
    void aSaveKeepsToWhatItsReaderTakesAndSaysWhatItLeftOut()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        QCOMPARE(deck::PptxLimits().parts, office::kMostPartsRead);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto shapesOn = [](Page &page, int n) {
            for (int i = 0; i < n; ++i) {
                auto sh = std::make_shared<ShapeItem>();
                sh->rect = QRectF(10 + i, 10 + i, 30, 20);
                page.items.push_back(sh);
            }
        };
        auto tableOn = [](Page &page, int rows, int cols) {
            auto t = std::make_shared<TableItem>();
            t->rows = rows;
            t->cols = cols;
            t->colW = QVector<double>(cols, 2.0);
            t->rowH = QVector<double>(rows, 2.0);
            t->cells.resize(rows * cols);
            t->rect = QRectF(20, 200, 2.0 * cols, 2.0 * rows);
            page.items.push_back(t);
        };
        // (the shapes a slide of the saved file holds, counted in its part: what the save wrote, whatever the reader makes of a shape with nothing in it)
        auto shapesWritten = [&](const QString &name, int slide) {
            QFile f(dir.filePath(name));
            if (!f.open(QIODevice::ReadOnly)) return -1;
            office::Package pkg;
            if (!pkg.read(f.readAll())) return -1;
            return int(pkg.part(QStringLiteral("/ppt/slides/slide%1.xml").arg(slide)).count("<p:sp>"));
        };
        // (a new presentation has a slide of its own: `n` slides in all, each empty)
        auto slides = [](Document &d, int n) {
            while (int(d.pages.size()) < n) deck::addSlide(d, *deck::layoutOfType(d, QStringLiteral("blank")));
            for (auto &page : d.pages) page->items.clear();
        };
        auto tablesOf = [](const Page &page) {
            int n = 0;
            for (const ItemPtr &it : page.items) n += it->type() == ItemType::Table ? 1 : 0;
            return n;
        };
        auto savedAndTold = [&](Document &d, const QString &name, QStringList *told, std::unique_ptr<Document> *again, QString *notes) {
            QString err;
            const QString path = dir.filePath(name);
            if (!deck::savePresentationFile(d, path, &err, told)) return false;
            *again = deck::importPresentationFile(path, notes);
            return bool(*again);
        };
        auto joined = [](const QStringList &l, const char *word) {
            QString out;
            for (const QString &t : l)
                if (t.contains(QLatin1String(word))) out += t + QLatin1Char('|');
            return out;
        };
        // Objects: 80 on a slide of 50, then a slide of 10 and a table, then a slide of 25 that has 10 of the file's 70 left.
        deck::PptxLimits lim;
        lim.pageObjects = 50;
        lim.pageCells = 20;
        lim.cells = 40;
        // (the file's objects are the layouts' and masters' too: 70 are left for the slides)
        auto withMastersAnd = [](Document &d, qint64 slides) {
            qint64 n = slides;
            for (const auto &m : d.masters) n += qint64(m->items.size());
            return n;
        };
        QStringList told;
        QString err;
        std::unique_ptr<Document> again;
        {
            auto d = deck::newPresentation();
            slides(*d, 3);
            lim.objects = withMastersAnd(*d, 70);
            deck::setPptxLimits(lim);
            shapesOn(*d->pages[0], 80);
            tableOn(*d->pages[1], 5, 5);   // (25 cells: past the 20 of a slide)
            shapesOn(*d->pages[1], 10);
            shapesOn(*d->pages[2], 25);
            QVERIFY(savedAndTold(*d, QStringLiteral("objects.pptx"), &told, &again, &err));
            const QString objects = joined(told, "more objects"), tables = joined(told, "more table cells");
            QVERIFY2(objects.contains(QLatin1String("Slide 1 ")) && objects.contains(QLatin1String("Objects left out of it: 30.")), qPrintable(told.join(QLatin1Char('|'))));
            QVERIFY2(objects.contains(QLatin1String("Slide 3 ")) && objects.contains(QLatin1String("Objects left out of it: 15.")) && !objects.contains(QLatin1String("Slide 2 ")), qPrintable(objects));
            QVERIFY2(tables.contains(QLatin1String("Slide 2 ")) && tables.contains(QLatin1String("Tables left out of it: 1.")), qPrintable(tables));
            QCOMPARE(int(again->pages.size()), 3);
            QCOMPARE(shapesWritten(QStringLiteral("objects.pptx"), 1), 50);
            QCOMPARE(shapesWritten(QStringLiteral("objects.pptx"), 2), 10);
            QCOMPARE(shapesWritten(QStringLiteral("objects.pptx"), 3), 10);
            QCOMPARE(tablesOf(*again->pages[1]), 0);
            QVERIFY2(!err.contains(QLatin1String("left out")) && !err.contains(QLatin1String("read to")), qPrintable(err));   // (the reader had nothing to cut)
        }
        // Cells (each table costs its cells and 2): a slide of 20 and the file's 40.
        {
            told.clear();
            auto d = deck::newPresentation();
            slides(*d, 3);
            tableOn(*d->pages[0], 5, 5);
            tableOn(*d->pages[0], 4, 4);
            tableOn(*d->pages[1], 3, 3);
            tableOn(*d->pages[2], 4, 4);   // (18 with its cost, and 11 are left)
            QVERIFY(savedAndTold(*d, QStringLiteral("cells.pptx"), &told, &again, &err));
            const QString tables = joined(told, "more table cells");
            QVERIFY2(tables.contains(QLatin1String("Slide 1 ")) && tables.contains(QLatin1String("Slide 3 ")) && !tables.contains(QLatin1String("Slide 2 ")), qPrintable(tables));
            QCOMPARE(tablesOf(*again->pages[0]), 1);
            QVERIFY2(tablesOf(*again->pages[1]) == 1, qPrintable(QStringLiteral("items %1; told %2; notes %3").arg(again->pages[1]->items.size()).arg(told.join(QLatin1Char('|')), err)));
            QCOMPARE(tablesOf(*again->pages[2]), 0);
            QVERIFY2(!err.contains(QLatin1String("left out")) && !err.contains(QLatin1String("read to")) && !err.contains(QLatin1String("table cells")), qPrintable(err));
        }

        // The largest table the other open format's reader gives a slide (100 by 100) is written and read whole, with no note at the reopen.
        {
            deck::resetPptxLimits();
            told.clear();
            auto d = deck::newPresentation();
            slides(*d, 1);
            tableOn(*d->pages[0], 100, 100);
            // (9 letters in each cell: 90,000 on the slide, as many as a table of the other open format's reader keeps and the slide is read to, within 100,000)
            for (const ItemPtr &it : d->pages[0]->items)
                if (it->type() == ItemType::Table)
                    for (TableCell &cell : static_cast<TableItem &>(*it).cells) cell.storyId = d->createStory(QStringLiteral("abcdefghi"));
            QVERIFY(savedAndTold(*d, QStringLiteral("big.pptx"), &told, &again, &err));
            for (const QString &t : told) QVERIFY2(!t.contains(QLatin1String("more table cells")), qPrintable(t));
            QCOMPARE(tablesOf(*again->pages[0]), 1);
            QVERIFY2(err.isEmpty(), qPrintable(err));
        }
        // The parts of the package: 40 slides with a note each, written to a package of at most 60 parts.
        deck::resetPptxLimits();
        lim = deck::PptxLimits();
        lim.parts = 60;
        deck::setPptxLimits(lim);
        auto many = deck::newPresentation();
        slides(*many, 40);
        for (int i = 0; i < 40; ++i) {
            many->storyDoc(many->pages[i]->notesStoryId)->setPlainText(QStringLiteral("Note %1").arg(i));
        }
        told.clear();
        const QString manyPath = dir.filePath(QStringLiteral("many.pptx"));
        QVERIFY2(deck::savePresentationFile(*many, manyPath, &err, &told), qPrintable(err));
        QString partsTold;
        for (const QString &t : told)
            if (t.contains(QLatin1String("keeps up to 60 parts"))) partsTold = t;
        QVERIFY2(!partsTold.isEmpty(), qPrintable(told.join(QLatin1Char('|'))));
        office::Package pkg;
        QString why;
        QFile packed(manyPath);
        QVERIFY(packed.open(QIODevice::ReadOnly));
        const QByteArray packedBytes = packed.readAll();
        packed.close();
        QVERIFY2(pkg.read(packedBytes, &why), qPrintable(why));
        QVERIFY2(pkg.partNames().size() <= 60, qPrintable(QString::number(pkg.partNames().size())));
        const auto back = deck::importPresentationFile(manyPath, &err);
        QVERIFY(back);
        QVERIFY2(int(back->pages.size()) > 1 && int(back->pages.size()) < 40, qPrintable(QString::number(back->pages.size())));
        QVERIFY2(partsTold.contains(QStringLiteral("after slide %1 are left out").arg(back->pages.size())), qPrintable(partsTold));
        // A deck that fits is not cut and says nothing.
        deck::resetPptxLimits();
        told.clear();
        QVERIFY2(deck::savePresentationFile(*many, manyPath, &err, &told), qPrintable(err));
        for (const QString &t : told) QVERIFY2(!t.contains(QLatin1String("more objects")) && !t.contains(QLatin1String("keeps up to")), qPrintable(t));
    }

    // The slides a save cuts to keep the package within what its reader takes were in custom shows: a show that lost every slide is not saved, and the save says so; a show that lost
    // some is saved shorter, and the save says so; a show set to play one that is gone plays every slide, and the save says that too; a range of slides to play past the last saved
    // slide is told. (parts limited here; 40 slides with a note each)
    void aSaveSaysWhichCustomShowsItsCutTook()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::PptxLimits lim;
        lim.parts = 60;
        deck::setPptxLimits(lim);
        auto build = [&] {
            auto d = deck::newPresentation();
            while (int(d->pages.size()) < 40) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
            for (int i = 0; i < 40; ++i) d->storyDoc(d->pages[i]->notesStoryId)->setPlainText(QStringLiteral("Note %1").arg(i));
            return d;
        };
        auto idOf = [](const Document &d, int page) { return d.pages[page]->id; };
        auto toldAbout = [](const QStringList &told, const char *word) {
            QString out;
            for (const QString &t : told)
                if (t.contains(QLatin1String(word))) out += t + QLatin1Char('|');
            return out;
        };
        QString err;
        auto d = build();
        QVector<deck::CustomShow> shows;
        shows << deck::CustomShow{0, QStringLiteral("Late"), {idOf(*d, 38), idOf(*d, 39)}} << deck::CustomShow{1, QStringLiteral("Both ends"), {idOf(*d, 0), idOf(*d, 39)}}
              << deck::CustomShow{2, QStringLiteral("Early"), {idOf(*d, 0), idOf(*d, 1)}};
        deck::setCustomShows(*d, shows);
        deck::ShowSettings settings;
        settings.slides = deck::ShowSettings::Slides::Custom;
        settings.customShow = 0;
        deck::setShowSettings(*d, settings);
        QStringList told;
        const QString path = dir.filePath(QStringLiteral("shows.pptx"));
        QVERIFY2(deck::savePresentationFile(*d, path, &err, &told), qPrintable(err));
        const QString gone = toldAbout(told, "Custom shows left out"), shorter = toldAbout(told, "fewer slides"), plays = toldAbout(told, "plays every slide");
        QVERIFY2(gone.contains(QLatin1String(": 1.")), qPrintable(told.join(QLatin1Char('|'))));
        QVERIFY2(shorter.contains(QLatin1String(": 1.")), qPrintable(told.join(QLatin1Char('|'))));
        QVERIFY2(!plays.isEmpty(), qPrintable(told.join(QLatin1Char('|'))));
        const auto back = deck::importPresentationFile(path, &err);
        QVERIFY(back);
        const QVector<deck::CustomShow> kept = deck::customShowsOf(*back);
        QCOMPARE(int(kept.size()), 2);
        QVERIFY(int(back->pages.size()) < 40);
        // A show that lost nothing, and a range inside the saved slides, are not told.
        auto few = deck::newPresentation();
        while (int(few->pages.size()) < 3) deck::addSlide(*few, *deck::layoutOfType(*few, QStringLiteral("blank")));
        deck::setCustomShows(*few, {deck::CustomShow{0, QStringLiteral("All"), {idOf(*few, 0), idOf(*few, 2)}}});
        told.clear();
        QVERIFY2(deck::savePresentationFile(*few, dir.filePath(QStringLiteral("few.pptx")), &err, &told), qPrintable(err));
        QVERIFY2(toldAbout(told, "ustom show").isEmpty() && toldAbout(told, "The show was set").isEmpty(), qPrintable(told.join(QLatin1Char('|'))));
        // A range to play that goes past the last saved slide.
        auto ranged = build();
        deck::ShowSettings range;
        range.slides = deck::ShowSettings::Slides::Range;
        range.from = 2;
        range.to = 40;
        deck::setShowSettings(*ranged, range);
        told.clear();
        QVERIFY2(deck::savePresentationFile(*ranged, dir.filePath(QStringLiteral("range.pptx")), &err, &told), qPrintable(err));
        QVERIFY2(toldAbout(told, "The show was set to play slides 2 to 40").contains(QLatin1String("are left out")), qPrintable(told.join(QLatin1Char('|'))));
    }

    // A save that has to make a cut copy says how many equations past the most a presentation keeps were left out (the cut copy reads them with the limit a file is read with).
    void aSaveTellsOfEquationsPastTheLimit()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto d = deck::newPresentation();
        while (int(d->pages.size()) < 2) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        for (int i = 0; i < Document::kMaxEquations + 1; ++i) {
            auto e = std::make_shared<EquationItem>();
            e->markup = QByteArray(20, 'm');
            e->rect = QRectF(10, 10, 20, 20);
            d->masters[0]->items.push_back(e);
        }
        // (one slide with more objects than a slide is allowed here makes the copy)
        deck::PptxLimits lim;
        lim.pageObjects = 30;
        deck::setPptxLimits(lim);
        d->pages[1]->items.clear();
        for (int i = 0; i < 31; ++i) {
            auto s = std::make_shared<ShapeItem>();
            s->rect = QRectF(10 + i, 10 + i, 30, 20);
            d->pages[1]->items.push_back(s);
        }
        QStringList told;
        QString err;
        QVERIFY2(deck::savePresentationFile(*d, dir.filePath(QStringLiteral("equations.pptx")), &err, &told), qPrintable(err));
        QString said;
        for (const QString &t : told)
            if (t.contains(QLatin1String("more equations"))) said = t;
        QCOMPARE(said, QStringLiteral("This presentation holds more equations than a saved presentation keeps (2,000, or 16 MB of them in all). Equations left out: 1."));
    }

    // A section whose slides were all left out, a range that begins past the last saved slide, and the numbers of the list, as the save tells and writes them.
    void aCutSaveTellsOfEmptySectionsAndClampsItsRange()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::PptxLimits lim;
        lim.parts = 60;
        deck::setPptxLimits(lim);
        auto d = deck::newPresentation();
        while (int(d->pages.size()) < 40) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        for (int i = 0; i < 40; ++i) d->storyDoc(d->pages[i]->notesStoryId)->setPlainText(QStringLiteral("Note %1").arg(i));
        deck::setSections(*d, {deck::Section{deck::newSectionId(), QStringLiteral("One"), 1}, deck::Section{deck::newSectionId(), QStringLiteral("Two"), 29}, deck::Section{deck::newSectionId(), QStringLiteral("Last"), 10}});
        deck::ShowSettings range;
        range.slides = deck::ShowSettings::Slides::Range;
        range.from = 40;
        range.to = 40;
        deck::setShowSettings(*d, range);
        QStringList told;
        QString err;
        const QString path = dir.filePath(QStringLiteral("cut.pptx"));
        QVERIFY2(deck::savePresentationFile(*d, path, &err, &told), qPrintable(err));
        const QString all = told.join(QLatin1Char('|'));
        const auto back = deck::importPresentationFile(path, &err);
        QVERIFY(back);
        const int saved = int(back->pages.size());
        QVERIFY2(saved >= 2 && saved < 30, qPrintable(all));
        QVERIFY2(all.contains(QStringLiteral("Sections saved with no slides, as all of their slides were left out: 1.")), qPrintable(all));
        QVERIFY2(all.contains(QStringLiteral("The show was set to play slide 40, which is left out, so it plays every slide.")), qPrintable(all));
        QVERIFY2(!all.contains(QLatin1String("slides 40 to 40")) && !all.contains(QLatin1String("play slide 40, and")), qPrintable(all));
        // (a range wholly past the last saved slide plays every slide; one that ends past it is cut to the last slide)
        const deck::ShowSettings kept = deck::showSettingsOf(*back);
        QCOMPARE(kept.slides, deck::ShowSettings::Slides::All);
        range.from = 2;
        range.to = 40;
        deck::setShowSettings(*d, range);
        told.clear();
        QVERIFY2(deck::savePresentationFile(*d, path, &err, &told), qPrintable(err));
        const auto cut = deck::importPresentationFile(path, &err);
        QVERIFY(cut);
        QVERIFY2(told.join(QLatin1Char('|')).contains(QStringLiteral("The show was set to play slides 2 to 40, and the slides after slide %1 are left out.").arg(int(cut->pages.size()))), qPrintable(told.join(QLatin1Char('|'))));
        const deck::ShowSettings clamped = deck::showSettingsOf(*cut);
        QCOMPARE(clamped.slides, deck::ShowSettings::Slides::Range);
        QCOMPARE(clamped.from, 2);
        QCOMPARE(clamped.to, int(cut->pages.size()));
    }

    // Only counts are grouped by the person's locale; the numbers of slides are written plainly.
    void theNumbersOfSlidesAreNotGrouped()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        PinnedLocale german(QLocale(QLocale::German, QLocale::Germany));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::PptxLimits lim;
        lim.parts = 60;
        deck::setPptxLimits(lim);
        auto d = deck::newPresentation();
        while (int(d->pages.size()) < 40) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        for (int i = 0; i < 40; ++i) d->storyDoc(d->pages[i]->notesStoryId)->setPlainText(QStringLiteral("Note %1").arg(i));
        deck::ShowSettings range;
        range.slides = deck::ShowSettings::Slides::Range;
        range.from = 2;
        range.to = 1234;
        deck::setShowSettings(*d, range);
        QStringList told;
        QString err;
        QVERIFY2(deck::savePresentationFile(*d, dir.filePath(QStringLiteral("numbers.pptx")), &err, &told), qPrintable(err));
        const QString all = told.join(QLatin1Char('|'));
        QVERIFY2(all.contains(QLatin1String("slides 2 to 1234, and")), qPrintable(all));
        QVERIFY2(!all.contains(QLatin1String("1.234")), qPrintable(all));
        range.from = 1234;
        range.to = 1300;
        deck::setShowSettings(*d, range);
        told.clear();
        QVERIFY2(deck::savePresentationFile(*d, dir.filePath(QStringLiteral("numbers.pptx")), &err, &told), qPrintable(err));
        const QString whole = told.join(QLatin1Char('|'));
        QVERIFY2(whole.contains(QLatin1String("slides 1234 to 1300, which are left out")), qPrintable(whole));
        QVERIFY2(!whole.contains(QLatin1String("1.234")) && !whole.contains(QLatin1String("1.300")), qPrintable(whole));
    }

    // The numbers in the save's sentences are written the way the person's computer writes numbers.
    void theNumbersOfTheSavesListAreWrittenInThePersonsLocale()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QStringList told;
        QString err;
        deck::PptxLimits lim;
        {
            PinnedLocale german(QLocale(QLocale::German, QLocale::Germany));
            lim = deck::PptxLimits();
            lim.pageObjects = 30;
            deck::setPptxLimits(lim);
            auto big = deck::newPresentation();
            while (int(big->pages.size()) < 2) deck::addSlide(*big, *deck::layoutOfType(*big, QStringLiteral("blank")));
            for (auto &page : big->pages) page->items.clear();
            for (int i = 0; i < 31; ++i) {
                auto s = std::make_shared<ShapeItem>();
                s->rect = QRectF(10 + i, 10 + i, 30, 20);
                big->pages[1]->items.push_back(s);
            }
            told.clear();
            QVERIFY2(deck::savePresentationFile(*big, dir.filePath(QStringLiteral("german.pptx")), &err, &told), qPrintable(err));
            QVERIFY2(told.value(0).contains(QStringLiteral("200.000 in all")), qPrintable(told.join(QLatin1Char('|'))));
        }
    }

    // The reader counts each object it draws: an equation is two (the shape of its math and its picture), a group is itself and each child. A slide that fills what the reader takes
    // to the last object is written whole, and read whole with no note; one more equation takes it past, and the save leaves it out and says so (limit lowered here).
    void aSaveCountsWhatItsReaderCountsOfEachKindOfObject()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto d = deck::newPresentation();
        while (int(d->pages.size()) < 2) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        for (auto &page : d->pages) page->items.clear();
        // (the first slide stays empty: it is the one a thumbnail is drawn from)
        Page &page = *d->pages[1];
        const QRectF r(10, 10, 60, 30);
        auto equation = [&] {
            auto e = std::make_shared<EquationItem>();
            e->rect = r;
            e->linear = QStringLiteral("x");
            e->markup = "<m:oMath xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\"><m:r><m:t>x</m:t></m:r></m:oMath>";
            return e;
        };
        auto shape = [&] {
            auto s = std::make_shared<ShapeItem>();
            s->rect = r;
            return s;
        };
        for (int i = 0; i < 4; ++i) page.items.push_back(equation());
        for (int i = 0; i < 8; ++i) page.items.push_back(shape());
        auto text = std::make_shared<TextItem>();
        text->rect = r;
        text->storyId = d->createStory(QStringLiteral("words"));
        page.items.push_back(text);
        auto picture = std::make_shared<PictureItem>();
        picture->rect = r;
        picture->imgRect = QRectF(0, 0, 60, 30);
        picture->imageId = d->addImage(tinyPng(), QStringLiteral("png"));
        page.items.push_back(picture);
        auto line = std::make_shared<LineItem>();
        line->rect = r;
        page.items.push_back(line);
        auto group = std::make_shared<GroupItem>();
        group->rect = r;
        group->children.push_back(shape());
        group->children.push_back(shape());
        page.items.push_back(group);
        auto table = std::make_shared<TableItem>();
        table->rows = 5;
        table->cols = 5;
        table->cells.resize(25);
        table->colW.fill(40, 5);
        table->rowH.fill(8, 5);
        table->syncRect();
        table->rect.moveTo(20, 200);
        page.items.push_back(table);
        auto read = [&](int *nodes, int *equations) {
            *nodes = *equations = 0;
            walkItems(page.items, [&](const ItemPtr &it) {
                ++*nodes;
                *equations += it->type() == ItemType::Equation;
            });
        };
        int nodes = 0, equations = 0;
        read(&nodes, &equations);
        const int cost = nodes + equations;
        QVERIFY2(cost >= 20, qPrintable(QString::number(cost)));   // (more than a layout holds, which the reader counts on its own)
        deck::PptxLimits lim;
        lim.pageObjects = cost;
        deck::setPptxLimits(lim);
        auto leftOutOf = [](const QStringList &told) {
            QString out;
            for (const QString &t : told)
                if (t.contains(QLatin1String("Objects left out of it"))) out += t;
            return out;
        };
        QString kindsSeen;
        auto nodesOf = [&kindsSeen](const Document &doc) {
            int n = 0;
            kindsSeen.clear();
            walkItems(doc.pages[1]->items, [&](const ItemPtr &it) {
                ++n;
                kindsSeen += itemTypeName(it->type()) + QLatin1Char(' ');
            });
            return n;
        };
        QStringList told;
        QString err;
        const QString path = dir.filePath(QStringLiteral("kinds.pptx"));
        QVERIFY2(deck::savePresentationFile(*d, path, &err, &told), qPrintable(err));
        QVERIFY2(leftOutOf(told).isEmpty(), qPrintable(told.join(QLatin1Char('|'))));
        auto back = deck::importPresentationFile(path, &err);
        QVERIFY(back);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QVERIFY2(nodesOf(*back) == nodes, qPrintable(kindsSeen + QLatin1String("| told: ") + told.join(QLatin1Char('|'))));
        // One more equation is two more objects than the slide may have: left out, and said.
        page.items.push_back(equation());
        told.clear();
        QVERIFY2(deck::savePresentationFile(*d, path, &err, &told), qPrintable(err));
        QVERIFY2(leftOutOf(told).contains(QLatin1String("Objects left out of it: 1.")), qPrintable(told.join(QLatin1Char('|'))));
        back = deck::importPresentationFile(path, &err);
        QVERIFY(back);
        QVERIFY2(err.isEmpty(), qPrintable(err));   // (the reader had nothing to cut)
        QCOMPARE(nodesOf(*back), nodes);
    }

    // A table with more rows or columns than the reader takes is read as nothing: the save leaves it out and says so, and keeps the largest the reader takes (256 each way).
    void aSaveLeavesOutATableItsReaderWouldRefuse()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto d = deck::newPresentation();
        while (int(d->pages.size()) < 2) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        for (auto &page : d->pages) page->items.clear();
        auto table = [&](int rows, int cols, double y) {
            auto t = std::make_shared<TableItem>();
            t->rows = rows;
            t->cols = cols;
            t->rect = QRectF(20, y, 200, 40);
            d->pages[1]->items.push_back(t);
        };
        table(257, 2, 20);     // (one row too many)
        table(2, 5000, 100);   // (20 times the columns, and 10,000 cells, which is within the cells)
        table(256, 2, 200);    // (the most the reader takes)
        QStringList told;
        QString err;
        const QString path = dir.filePath(QStringLiteral("tables.pptx"));
        QVERIFY2(deck::savePresentationFile(*d, path, &err, &told), qPrintable(err));
        QString said;
        for (const QString &t : told)
            if (t.contains(QLatin1String("rows or columns"))) said += t;
        QVERIFY2(said.contains(QLatin1String("Tables left out of it: 2.")) && said.contains(QLatin1String("Slide 2 ")), qPrintable(told.join(QLatin1Char('|'))));
        const auto back = deck::importPresentationFile(path, &err);
        QVERIFY(back);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        int tables = 0, rows = 0;
        for (const ItemPtr &it : back->pages[1]->items)
            if (it->type() == ItemType::Table) {
                ++tables;
                rows = static_cast<const TableItem &>(*it).rows;
            }
        QCOMPARE(tables, 1);
        QCOMPARE(rows, 256);
    }

    // The sentences of a cut read right for one and for more (none of them has a number that the words after it have to agree with).
    void theSentencesOfACutReadRightAtOneAndAtMore()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::PptxLimits lim;
        lim.pageObjects = 30;
        deck::setPptxLimits(lim);
        for (const int over : {1, 2}) {
            auto d = deck::newPresentation();
            while (int(d->pages.size()) < 2) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
            for (auto &page : d->pages) page->items.clear();
            for (int i = 0; i < 30 + over; ++i) {
                auto s = std::make_shared<ShapeItem>();
                s->rect = QRectF(10 + i, 10 + i, 30, 20);
                d->pages[1]->items.push_back(s);
            }
            QStringList told;
            QString err;
            QVERIFY2(deck::savePresentationFile(*d, dir.filePath(QStringLiteral("over.pptx")), &err, &told), qPrintable(err));
            QCOMPARE(int(told.size()), 1);
            QCOMPARE(told[0], QStringLiteral("Slide 2 holds more objects than this kind of file keeps (30 on a slide, 200,000 in all). Objects left out of it: %1.").arg(over));
        }
        // The parts: one slide saved, and more.
        deck::resetPptxLimits();
        auto partsOf = [&](int slides) {
            auto d = deck::newPresentation();
            while (int(d->pages.size()) < slides) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
            for (int i = 0; i < slides; ++i) d->storyDoc(d->pages[i]->notesStoryId)->setPlainText(QStringLiteral("Note %1").arg(i));
            return d;
        };
        auto packageParts = [&](const QString &path) {
            QFile f(path);
            office::Package pkg;
            return f.open(QIODevice::ReadOnly) && pkg.read(f.readAll()) ? int(pkg.partNames().size()) : -1;
        };
        QString err;
        QVERIFY2(deck::savePresentationFile(*partsOf(1), dir.filePath(QStringLiteral("one.pptx")), &err), qPrintable(err));
        const int oneSlide = packageParts(dir.filePath(QStringLiteral("one.pptx")));
        QVERIFY(oneSlide > 0);
        for (const int most : {oneSlide + 8, oneSlide + 8 + 6}) {
            lim = deck::PptxLimits();
            lim.parts = most;
            deck::setPptxLimits(lim);
            QStringList told;
            const QString path = dir.filePath(QStringLiteral("cut.pptx"));
            QVERIFY2(deck::savePresentationFile(*partsOf(12), path, &err, &told), qPrintable(err));
            const auto back = deck::importPresentationFile(path, &err);
            QVERIFY(back);
            QString parts;
            for (const QString &t : told)
                if (t.contains(QLatin1String("parts"))) parts = t;
            QCOMPARE(parts, QStringLiteral("This kind of file keeps up to %1 parts (slides, notes, pictures, and the like), so the slides after slide %2 are left out.").arg(most).arg(back->pages.size()));
            if (most == oneSlide + 8) QCOMPARE(int(back->pages.size()), 1);
            else QVERIFY(int(back->pages.size()) >= 2);
        }
    }

    // The text of a slide and of a file is held to what the reader takes, for each limit of it (a table of them: a limit added to PptxLimits without a line here fails the size check). For each,
    // the reader itself says where its limit is (the lowest it reads the whole deck under: the layouts' and masters' text counts too), and a save at that limit says nothing and is read whole,
    // while one a step under it says what it leaves out, and the file read again has exactly what was said.
    void aSaveHoldsTheTextOfASlideAndTheFileToWhatItsReaderTakes()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        PinnedLocale us;
        struct Kind {
            const char *name;
            qint64 deck::PptxLimits::*limit;
            int words;   // 0: five one-letter boxes; 1: boxes of two paragraphs; 2: boxes of two runs and a break; 3: boxes of four letters
        };
        const Kind kinds[] = {{"stories", &deck::PptxLimits::stories, 0},         {"paragraphs", &deck::PptxLimits::paragraphs, 1},
                              {"runs", &deck::PptxLimits::runs, 2},               {"letters", &deck::PptxLimits::letters, 3},
                              {"pageStories", &deck::PptxLimits::pageStories, 0}, {"pageParagraphs", &deck::PptxLimits::pageParagraphs, 1},
                              {"pageRuns", &deck::PptxLimits::pageRuns, 2},       {"pageLetters", &deck::PptxLimits::pageLetters, 3}};
        // (the four counts of objects, cells, and parts are held and tested elsewhere: a field more than these 8 and the 4 counts and the parts is a limit with no line here)
        static_assert(sizeof(deck::PptxLimits) == (std::size(kinds) + 5) * sizeof(qint64), "every limit of PptxLimits has a line in this test");
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const int boxes = 5;
        auto make = [&](int words) {
            auto d = deck::newPresentation();
            while (int(d->pages.size()) < 1) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
            d->pages[0]->items.clear();
            for (int i = 0; i < boxes; ++i) {
                auto t = std::make_shared<TextItem>();
                t->rect = QRectF(10, 10 + 30 * i, 200, 20);
                const QString text[] = {QStringLiteral("x"), QStringLiteral("x\ny"), QStringLiteral("a") + QChar(QChar::LineSeparator) + QStringLiteral("b"), QStringLiteral("xxxx")};
                t->storyId = d->createStory(text[words]);
                d->pages[0]->items.push_back(t);
            }
            return d;
        };
        // (the boxes the file has again, and the text they have: a reader past its limit of paragraphs, runs, or letters keeps the box and cuts its text)
        auto boxesOf = [&](const QString &path, QString *err, qint64 *letters = nullptr) {
            const auto back = deck::importPresentationFile(path, err);
            int n = -1;
            if (letters) *letters = 0;
            if (back) {
                n = 0;
                for (const ItemPtr &it : back->pages[0]->items)
                    if (it->type() == ItemType::Text) {
                        ++n;
                        if (letters) *letters += back->storyDoc(static_cast<const TextItem &>(*it).storyId)->toPlainText().size();
                    }
            }
            return n;
        };
        for (const Kind &kind : kinds) {
            const auto d = make(kind.words);
            const QString path = dir.filePath(QStringLiteral("text.pptx"));
            QString err;
            {
                // (under the usual limits it is whole, and says nothing)
                deck::resetPptxLimits();
                QStringList told;
                QVERIFY2(deck::savePresentationFile(*d, path, &err, &told), qPrintable(err));
                QVERIFY2(told.isEmpty(), kind.name);
            }
            qint64 whole = 0;
            for (const ItemPtr &it : d->pages[0]->items) whole += d->storyDoc(static_cast<const TextItem &>(*it).storyId)->toPlainText().size();
            // The lowest the reader reads the whole under.
            auto readsWhole = [&](qint64 value) {
                deck::PptxLimits lim;
                lim.*kind.limit = value;
                deck::setPptxLimits(lim);
                QString e;
                qint64 letters = 0;
                // (a layout or master that is past a slide's limit is cut and noted, and is not what is asked here: the slide's own boxes are)
                return boxesOf(path, &e, &letters) == boxes && letters == whole;
            };
            qint64 low = 0, high = 100000;
            QVERIFY2(readsWhole(high), kind.name);
            while (high - low > 1) {
                const qint64 mid = (low + high) / 2;
                (readsWhole(mid) ? high : low) = mid;
            }
            const qint64 limit = high;
            QVERIFY2(limit > 1 && limit < 100000, qPrintable(QStringLiteral("%1 %2").arg(QLatin1String(kind.name)).arg(limit)));
            for (const qint64 value : {limit, limit - 1}) {
                deck::PptxLimits lim;
                lim.*kind.limit = value;
                deck::setPptxLimits(lim);
                QStringList told;
                QVERIFY2(deck::savePresentationFile(*d, path, &err, &told), qPrintable(err));
                QString readErr;
                const int back = boxesOf(path, &readErr);
                const QString said = told.join(QLatin1Char('|'));
                if (value == limit) {
                    QVERIFY2(told.isEmpty(), qPrintable(QStringLiteral("%1 at its limit %2: %3").arg(QLatin1String(kind.name)).arg(value).arg(said)));
                    QCOMPARE(back, boxes);
                } else {
                    QVERIFY2(told.size() == 1, qPrintable(QStringLiteral("%1 under its limit %2 told %3, the reader read %4 of %5").arg(QLatin1String(kind.name)).arg(value).arg(told.size()).arg(back).arg(boxes)));
                    QVERIFY2(said.contains(QLatin1String("more text than this kind of file keeps")), qPrintable(said));
                    // (the number it says it left out is the number that is not there, and the reader has nothing of its own to cut)
                    QVERIFY2(back > 0 && back < boxes, kind.name);
                    const int gone = boxes - back;
                    QVERIFY2(said.contains(QStringLiteral("Objects left out of it: %1.").arg(gone)) || said.contains(QStringLiteral("Objects left out of slide 1: %1.").arg(gone)), qPrintable(said));
                }
            }
        }
    }

    // Text art and equations are read with no shape with text, paragraph, run, or letter of the reader's budget, so a save takes none of it for them either: past the limits of the text boxes
    // they stand with, none is left out, and every one is read again.
    void aSaveCountsNothingForTextArtAndEquations()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto make = [&](int boxes, int arts, int equations, const QString &artText) {
            auto d = deck::newPresentation();
            while (int(d->pages.size()) < 2) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
            for (auto &page : d->pages) page->items.clear();
            Page &page = *d->pages[1];
            for (int i = 0; i < boxes; ++i) {
                auto t = std::make_shared<TextItem>();
                t->rect = QRectF(10, 10 + 30 * i, 200, 20);
                t->storyId = d->createStory(QStringLiteral("x"));
                page.items.push_back(t);
            }
            for (int i = 0; i < arts; ++i) {
                auto a = std::make_shared<TextArtItem>();
                a->rect = QRectF(250, 10 + 30 * i, 200, 20);
                a->text = artText;
                page.items.push_back(a);
            }
            for (int i = 0; i < equations; ++i) {
                auto e = std::make_shared<EquationItem>();
                e->rect = QRectF(500, 10 + 30 * i, 60, 30);
                e->linear = QStringLiteral("x");
                e->markup = "<m:oMath xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\"><m:r><m:t>x</m:t></m:r></m:oMath>";
                page.items.push_back(e);
            }
            return d;
        };
        struct Case {
            const char *name;
            qint64 deck::PptxLimits::*limit;
            qint64 value;
            QString artText;
        };
        // (text boxes at the limit of their own kind, with text art and equations beside them that the reader takes nothing for)
        const Case cases[] = {{"pageStories", &deck::PptxLimits::pageStories, 3, QStringLiteral("ab")},
                              {"stories", &deck::PptxLimits::stories, 60, QStringLiteral("ab")},
                              {"pageParagraphs", &deck::PptxLimits::pageParagraphs, 5, QStringLiteral("a\nb\nc\nd")},
                              {"pageRuns", &deck::PptxLimits::pageRuns, 5, QStringLiteral("a\nb\nc\nd")},
                              {"pageLetters", &deck::PptxLimits::pageLetters, 5, QString(5000, QLatin1Char('w'))}};
        for (const Case &c : cases) {
            // (the file-wide limits also take what the layouts and the masters hold: the box count is the slide's own, found from what the reader reads of a save with no text art at all)
            const auto d = make(3, 2, 2, c.artText);
            deck::PptxLimits lim;
            lim.*c.limit = c.value;
            if (QLatin1String(c.name) == QLatin1String("stories")) {
                // (the lowest the reader reads three boxes of the slide under, found by the reader)
                lim.stories = 1;
                QString err;
                const QString probe = dir.filePath(QStringLiteral("probe.pptx"));
                deck::resetPptxLimits();
                QVERIFY2(deck::savePresentationFile(*make(3, 0, 0, QString()), probe, &err), qPrintable(err));
                for (qint64 v = 1; v < 1000; ++v) {
                    lim.stories = v;
                    deck::setPptxLimits(lim);
                    const auto back = deck::importPresentationFile(probe, &err);
                    int n = 0;
                    if (back) for (const ItemPtr &it : back->pages[1]->items) n += it->type() == ItemType::Text;
                    if (n == 3) break;
                }
            }
            deck::setPptxLimits(lim);
            const QString path = dir.filePath(QStringLiteral("art.pptx"));
            QString err;
            QStringList told;
            QVERIFY2(deck::savePresentationFile(*d, path, &err, &told), qPrintable(err));
            QVERIFY2(told.isEmpty(), qPrintable(QLatin1String(c.name) + QLatin1String(": ") + told.join(QLatin1Char('|'))));
            const auto back = deck::importPresentationFile(path, &err);
            QVERIFY2(back, qPrintable(err));
            int texts = 0, arts = 0, others = 0;
            qint64 artLetters = 0;
            for (const ItemPtr &it : back->pages[1]->items) {
                texts += it->type() == ItemType::Text;
                arts += it->type() == ItemType::TextArt;
                if (it->type() == ItemType::TextArt) artLetters += static_cast<const TextArtItem &>(*it).text.size();
                others += it->type() != ItemType::Text && it->type() != ItemType::TextArt;
            }
            QVERIFY2(texts == 3 && arts == 2 && others == 2, qPrintable(QStringLiteral("%1: %2 boxes, %3 text art, %4 others").arg(QLatin1String(c.name)).arg(texts).arg(arts).arg(others)));
            QCOMPARE(artLetters, qint64(2 * c.artText.size()));
        }
    }

    // The notes of a slide are read from the file's budget after the slide's own text, before the next slide's: a save counts them so, and notes that would take the text of a later slide
    // with them are left out (and told) rather than cutting it. The lowest the reader reads everything whole is the limit; at it, nothing is said; under it, what is said is what is missing.
    void aSaveCountsTheNotesOfASlideAgainstTheFile()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto make = [&] {
            auto d = deck::newPresentation();
            while (int(d->pages.size()) < 2) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
            for (int i = 0; i < 2; ++i) {
                d->pages[i]->items.clear();
                auto t = std::make_shared<TextItem>();
                t->rect = QRectF(10, 10, 200, 20);
                t->storyId = d->createStory(QStringLiteral("xxxx"));
                d->pages[i]->items.push_back(t);
            }
            d->storyDoc(d->pages[0]->notesStoryId)->setPlainText(QStringLiteral("yyyyyyyy"));
            return d;
        };
        // (the letters of the boxes of both slides and of the notes, as the file read again has them)
        auto lettersOf = [&](const QString &path, qint64 *notes, int *boxes) {
            QString err;
            const auto back = deck::importPresentationFile(path, &err);
            qint64 n = -1;
            *boxes = -1;
            *notes = -1;
            if (back && back->pages.size() == 2) {
                n = 0;
                *boxes = 0;
                for (int i = 0; i < 2; ++i)
                    for (const ItemPtr &it : back->pages[i]->items)
                        if (it->type() == ItemType::Text) {
                            ++*boxes;
                            n += back->storyDoc(static_cast<const TextItem &>(*it).storyId)->toPlainText().size();
                        }
                *notes = back->storyDoc(back->pages[0]->notesStoryId)->toPlainText().size();
            }
            return n;
        };
        const auto d = make();
        const QString path = dir.filePath(QStringLiteral("notes.pptx"));
        QString err;
        deck::resetPptxLimits();
        QStringList told;
        QVERIFY2(deck::savePresentationFile(*d, path, &err, &told), qPrintable(err));
        QVERIFY2(told.isEmpty(), qPrintable(told.join(QLatin1Char('|'))));
        auto readsWhole = [&](qint64 value) {
            deck::PptxLimits lim;
            lim.letters = value;
            deck::setPptxLimits(lim);
            qint64 notes = 0;
            int boxes = 0;
            return lettersOf(path, &notes, &boxes) == 8 && notes == 8 && boxes == 2;
        };
        qint64 low = 0, high = 100000;
        QVERIFY(readsWhole(high));
        while (high - low > 1) {
            const qint64 mid = (low + high) / 2;
            (readsWhole(mid) ? high : low) = mid;
        }
        const qint64 limit = high;
        QVERIFY2(limit > 16 && limit < 100000, qPrintable(QString::number(limit)));
        bool notesLeftOut = false;
        for (qint64 value = limit; value >= limit - 12; --value) {
            deck::PptxLimits lim;
            lim.letters = value;
            deck::setPptxLimits(lim);
            QStringList said;
            QVERIFY2(deck::savePresentationFile(*d, path, &err, &said), qPrintable(err));
            qint64 notes = 0;
            int boxes = 0;
            const qint64 letters = lettersOf(path, &notes, &boxes);
            const QString all = said.join(QLatin1Char('|'));
            if (value == limit) {
                QVERIFY2(said.isEmpty(), qPrintable(all));
                QCOMPARE(letters, qint64(8));
                QCOMPARE(notes, qint64(8));
                continue;
            }
            QVERIFY2(!said.isEmpty(), qPrintable(QStringLiteral("limit %1 said nothing, the reader read %2 letters and %3 of the notes").arg(value).arg(letters).arg(notes)));
            if (all.contains(QLatin1String("The notes of slide 1 are saved without their text"))) {
                // (the notes are out, and what they would have taken is left to the text after them, which is read whole)
                notesLeftOut = true;
                QCOMPARE(notes, qint64(0));
                if (!all.contains(QLatin1String("Objects left out"))) QCOMPARE(letters, qint64(8));
            } else {
                // (what is said is what is missing: a box)
                QVERIFY2(all.contains(QLatin1String("Objects left out")), qPrintable(all));
                QCOMPARE(int(boxes), 1);
            }
        }
        QVERIFY(notesLeftOut);
    }

    // A shape the reader keeps whatever its text (it cuts only the text) is kept by the save, written without its text, and the save says so; a save at the limit says nothing.
    void aSaveKeepsAShapeWhoseTextIsPastTheLimit()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto make = [&](int shapes) {
            auto d = deck::newPresentation();
            while (int(d->pages.size()) < 2) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
            for (auto &page : d->pages) page->items.clear();
            for (int i = 0; i < shapes; ++i) {
                auto sh = std::make_shared<ShapeItem>();
                sh->shape = QStringLiteral("ellipse");
                sh->rect = QRectF(10, 10 + 30 * i, 100, 20);
                sh->fill = Fill::solid(ColorRef::rgb(QColor(200, 30, 30)));
                sh->storyId = d->createStory(QStringLiteral("xy"));
                d->pages[1]->items.push_back(sh);
            }
            return d;
        };
        for (const qint64 value : {qint64(4), qint64(3)}) {
            deck::PptxLimits lim;
            lim.pageStories = value;
            deck::setPptxLimits(lim);
            const auto d = make(4);
            const QString path = dir.filePath(QStringLiteral("shapes.pptx"));
            QString err;
            QStringList told;
            QVERIFY2(deck::savePresentationFile(*d, path, &err, &told), qPrintable(err));
            const auto back = deck::importPresentationFile(path, &err);
            QVERIFY2(back, qPrintable(err));
            int shapes = 0, texted = 0;
            for (const ItemPtr &it : back->pages[1]->items)
                if (it->type() == ItemType::Shape) {
                    ++shapes;
                    const auto &sh = static_cast<const ShapeItem &>(*it);
                    texted += !sh.storyId.isEmpty() && !back->storyDoc(sh.storyId)->toPlainText().isEmpty();
                }
            QCOMPARE(shapes, 4);
            if (value == 4) {
                QVERIFY2(told.isEmpty(), qPrintable(told.join(QLatin1Char('|'))));
                QCOMPARE(texted, 4);
            } else {
                QCOMPARE(told.size(), 1);
                QVERIFY2(told.first().contains(QLatin1String("Slide 2 holds more text")) && told.first().contains(QLatin1String("Shapes saved without their text: 1.")), qPrintable(told.first()));
                QCOMPARE(texted, 3);
                // (the presentation in memory is as it was)
                QCOMPARE(d->storyDoc(static_cast<const ShapeItem &>(*d->pages[1]->items[3]).storyId)->toPlainText(), QStringLiteral("xy"));
            }
        }
    }

    // A file may have a thousand diagrams drawn: past that the frames are kept as they are, and the notes say so (each drawing is read, set, and
    // kept as an SVG, and a package may name thousands of parts that each hold one).
    void importLimitsTheDiagramsItDraws()
    {
        const Parts base = diagramPptx(true);
        QMap<QString, QByteArray> zip;
        QString err;
        QVERIFY2(readZip(pack(base), zip, &err), qPrintable(err));
        // 1001 frames on the slide, each with a data part of its own that names a drawing part of its own (the layout, style, and colors are shared).
        const int count = 1001;
        QString frames, slideRels = QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/_rels/slide1.xml.rels")));
        slideRels.remove(QStringLiteral("</Relationships>"));
        QString rels;
        const QByteArray dataXml = zip.value(QStringLiteral("ppt/diagrams/data1.xml"));
        const QByteArray drawingXml = (QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><dsp:drawing xmlns:dsp=\"%1\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"><dsp:spTree>"
                                                      "<dsp:nvGrpSpPr><dsp:cNvPr id=\"0\" name=\"\"/><dsp:cNvGrpSpPr/></dsp:nvGrpSpPr><dsp:grpSpPr/>").arg(dspNamespace())
                                       + diagramShape(diagramPlace(0, 0, 914400, 914400), QStringLiteral("rect"), QStringLiteral("<a:solidFill><a:srgbClr val=\"336699\"/></a:solidFill>"), QString(), diagramPlace(0, 0, 914400, 914400))
                                             .replace(QRegularExpression(QStringLiteral("<dsp:txBody>.*</dsp:txBody>")), QString())
                                       + QStringLiteral("</dsp:spTree></dsp:drawing>")).toUtf8();
        for (int i = 0; i < count; ++i) {
            const int dm = 100 + 2 * i, dr = 101 + 2 * i;
            frames += QStringLiteral("<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=\"%1\" name=\"Diagram %1\"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr><p:xfrm><a:off x=\"%2\" y=\"914400\"/><a:ext cx=\"3657600\" cy=\"1828800\"/></p:xfrm>"
                                    "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/diagram\"><dgm:relIds xmlns:dgm=\"http://schemas.openxmlformats.org/drawingml/2006/diagram\" r:dm=\"rId%3\" r:lo=\"rId3\" r:qs=\"rId4\" r:cs=\"rId5\"/></a:graphicData></a:graphic></p:graphicFrame>")
                          .arg(10 + i).arg(914400 + i).arg(dm);
            rels += QStringLiteral("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/diagramData\" Target=\"../diagrams/d%2.xml\"/>"
                                   "<Relationship Id=\"rId%3\" Type=\"%4\" Target=\"../diagrams/w%2.xml\"/>").arg(dm).arg(i).arg(dr).arg(diagramDrawingType());
            zip[QStringLiteral("ppt/diagrams/d%1.xml").arg(i)] = QByteArray(dataXml).replace("relId=\"rId6\"", QStringLiteral("relId=\"rId%1\"").arg(dr).toUtf8());
            zip[QStringLiteral("ppt/diagrams/w%1.xml").arg(i)] = drawingXml;
        }
        zip[QStringLiteral("ppt/slides/_rels/slide1.xml.rels")] = (slideRels + rels + QStringLiteral("</Relationships>")).toUtf8();
        QString slide = QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/slide1.xml")));
        slide.replace(QRegularExpression(QStringLiteral("<p:graphicFrame>.*</p:graphicFrame>")), frames);
        zip[QStringLiteral("ppt/slides/slide1.xml")] = slide.toUtf8();
        QString types = QString::fromUtf8(zip.value(QStringLiteral("[Content_Types].xml")));
        QString more;
        for (int i = 0; i < count; ++i)
            more += QStringLiteral("<Override PartName=\"/ppt/diagrams/d%1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.drawingml.diagramData+xml\"/>"
                                   "<Override PartName=\"/ppt/diagrams/w%1.xml\" ContentType=\"application/vnd.ms-office.drawingml.diagramDrawing+xml\"/>").arg(i);
        types.replace(QStringLiteral("</Types>"), more + QStringLiteral("</Types>"));
        zip[QStringLiteral("[Content_Types].xml")] = types.toUtf8();
        ZipWriter z;
        for (auto it = zip.cbegin(); it != zip.cend(); ++it) z.add(it.key(), it.value(), true);
        auto d = deck::importPresentation(z.finish(), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(d->pages[0]->props.value(QStringLiteral("charts")).toArray().size()), 1000);
        QCOMPARE(int(d->pages[0]->props.value(QStringLiteral("unread")).toArray().size()), 1);
        QVERIFY2(err.contains(QStringLiteral("more than 1000 diagrams")), qPrintable(err));
    }

    // Saved, the diagram is a frame again, with its parts and links in the package as they were: the same names, the same bytes, the links
    // under the ids the file gave them (so what names them, the frame and the data part, is as it was).
    void exportWritesTheKeptDiagramParts()
    {
        const Parts source = diagramPptx(true);
        QString err;
        auto d = deck::importPresentation(pack(source), &err);
        QVERIFY2(d, qPrintable(err));
        QStringList skipped;
        const QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QVERIFY2(skipped.filter(QStringLiteral("Slide 1")).isEmpty(), qPrintable(skipped.join('\n')));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        const QString slidePart = QStringLiteral("/ppt/slides/slide1.xml");
        // The parts, byte for byte, with their content types.
        for (const QString &name : {QStringLiteral("/ppt/diagrams/data1.xml"), QStringLiteral("/ppt/diagrams/layout1.xml"), QStringLiteral("/ppt/diagrams/quickStyle1.xml"),
                                    QStringLiteral("/ppt/diagrams/colors1.xml"), QStringLiteral("/ppt/diagrams/drawing1.xml"), QStringLiteral("/ppt/media/diagram1.png")}) {
            QVERIFY2(e.pkg.hasPart(name) || e.pkg.hasPart(QStringLiteral("/ppt/diagrams/") + name.section(QLatin1Char('/'), -1)), qPrintable(name));
            const QString at = e.pkg.hasPart(name) ? name : QStringLiteral("/ppt/diagrams/") + name.section(QLatin1Char('/'), -1);
            QCOMPARE(e.pkg.part(at), source.data.value(name).xml);
            QCOMPARE(e.pkg.contentType(at), source.data.value(name).type);
        }
        // The slide's links, under the ids the file had: the layout is rId1, then the data (rId2) and on, to the drawing's rId6.
        const QStringList ids = {QStringLiteral("rId2"), QStringLiteral("rId3"), QStringLiteral("rId4"), QStringLiteral("rId5"), QStringLiteral("rId6")};
        const QStringList targets = {QStringLiteral("/ppt/diagrams/data1.xml"), QStringLiteral("/ppt/diagrams/layout1.xml"), QStringLiteral("/ppt/diagrams/quickStyle1.xml"),
                                     QStringLiteral("/ppt/diagrams/colors1.xml"), QStringLiteral("/ppt/diagrams/drawing1.xml")};
        const QStringList types = {QStringLiteral("/diagramData"), QStringLiteral("/diagramLayout"), QStringLiteral("/diagramQuickStyle"), QStringLiteral("/diagramColors"), QStringLiteral("/diagramDrawing")};
        for (int i = 0; i < 5; ++i) {
            const office::Relationship r = e.pkg.relationship(slidePart, ids[i]);
            QCOMPARE(r.target, targets[i]);
            QVERIFY2(r.type.endsWith(types[i]), qPrintable(r.type));
        }
        QCOMPARE(e.pkg.relationship(slidePart, QStringLiteral("rId6")).type, diagramDrawingType());
        // The drawing's own link, to its picture.
        QCOMPARE(int(relationshipTargets(e, QStringLiteral("/ppt/diagrams/drawing1.xml"), QStringLiteral("/image")).size()), 1);
        // The frame as it was: its shape number, its name, its place, and its links to the data, layout, style, and colors.
        QDomDocument dom;
        const QDomElement root = rootOf(e.zip.value(slidePart.mid(1)), &dom);
        const QDomElement frame = frameNamed(root, QStringLiteral("Diagram 8"));
        QVERIFY(!frame.isNull());
        const QDomElement cNvPr = office::child(office::child(frame, office::ns::P, QStringLiteral("nvGraphicFramePr")), office::ns::P, QStringLiteral("cNvPr"));
        QCOMPARE(cNvPr.attribute(QStringLiteral("id")), QStringLiteral("9"));
        QCOMPARE(cNvPr.attribute(QStringLiteral("descr")), QStringLiteral("A process"));
        QCOMPARE(placeOf(office::child(frame, office::ns::P, QStringLiteral("xfrm"))), (QVector<qint64>{914400, 914400, 3657600, 1828800}));
        QVector<QDomElement> relIds;
        collectNamed(frame, QStringLiteral("relIds"), &relIds);
        QCOMPARE(int(relIds.size()), 1);
        QCOMPARE(office::attrNs(relIds[0], office::ns::R, QStringLiteral("dm")), QStringLiteral("rId2"));
        QCOMPARE(office::attrNs(relIds[0], office::ns::R, QStringLiteral("lo")), QStringLiteral("rId3"));
        QCOMPARE(office::attrNs(relIds[0], office::ns::R, QStringLiteral("qs")), QStringLiteral("rId4"));
        QCOMPARE(office::attrNs(relIds[0], office::ns::R, QStringLiteral("cs")), QStringLiteral("rId5"));
        const QString slide = part(e, slidePart);
        // Nothing is left in place of it: no picture, no empty box.
        QVERIFY(!slide.contains(QStringLiteral("<p:pic><p:nvPicPr><p:cNvPr id=\"9\"")));
    }

    // When the slide's other links come first, the diagram's are numbered after them: the frame and the data part name the parts by the new ids, and
    // nothing else in the data part changes.
    void exportKeepsDiagramLinksWorkingWhenTheirIdsChange()
    {
        const Parts source = diagramPptx();
        QString err;
        auto d = deck::importPresentation(pack(source), &err);
        QVERIFY2(d, qPrintable(err));
        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        const QString slidePart = QStringLiteral("/ppt/slides/slide1.xml");
        const QStringList data = relationshipTargets(e, slidePart, QStringLiteral("/diagramData")), drawing = relationshipTargets(e, slidePart, QStringLiteral("/diagramDrawing"));
        QCOMPARE(int(data.size()), 1);
        QCOMPARE(int(drawing.size()), 1);
        // The data part names the drawing by the link it has now.
        const QString dataXml = QString::fromUtf8(e.pkg.part(data[0]));
        const QRegularExpression named(QStringLiteral("<dsp:dataModelExt\\b[^>]*\\brelId=\"([^\"]*)\""));
        QVERIFY2(named.match(dataXml).hasMatch(), qPrintable(dataXml));
        QCOMPARE(e.pkg.relationship(slidePart, named.match(dataXml).captured(1)).target, drawing[0]);
        QVERIFY(named.match(dataXml).captured(1) != QStringLiteral("rId8"));   // it was rId8 when the slide had its notes and picture linked first
        // And is what it was but for that.
        QString was = QString::fromUtf8(source.data.value(QStringLiteral("/ppt/diagrams/data1.xml")).xml);
        was.replace(QStringLiteral("relId=\"rId8\""), QStringLiteral("relId=\"%1\"").arg(named.match(dataXml).captured(1)));
        QCOMPARE(dataXml, was);
        // The frame names the other three by their new ids.
        const QString slide = part(e, slidePart);
        for (const QString &kind : {QStringLiteral("lo"), QStringLiteral("qs"), QStringLiteral("cs")}) {
            const QRegularExpression ref(QStringLiteral("r:%1=\"([^\"]*)\"").arg(kind));
            QVERIFY2(ref.match(slide).hasMatch(), qPrintable(kind));
            const office::Relationship r = e.pkg.relationship(slidePart, ref.match(slide).captured(1));
            QVERIFY2(r.target.contains(kind == QLatin1String("lo") ? QStringLiteral("layout") : kind == QLatin1String("qs") ? QStringLiteral("quickStyle") : QStringLiteral("colors")), qPrintable(r.target));
        }
        QVERIFY(e.pkg.relationship(slidePart, QRegularExpression(QStringLiteral("r:dm=\"([^\"]*)\"")).match(slide).captured(1)).target == data[0]);
    }

    // A diagram that was moved or resized: its frame goes where the picture is, and only its place changes. One that wasn't is written with the
    // place it had (even a size the reader holds to a slide's).
    void exportPlacesAndDropsDiagrams()
    {
        QString err;
        auto d = deck::importPresentation(pack(diagramPptx(true)), &err);
        QVERIFY2(d, qPrintable(err));
        auto *pic = const_cast<PictureItem *>(keptPicture(*d, *d->pages[0], QStringLiteral("diagram")));
        QVERIFY(pic);
        pic->rect = QRectF(100, 50, 200, 150);
        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        QString slide = part(e, QStringLiteral("/ppt/slides/slide1.xml"));
        QVERIFY2(slide.contains(QStringLiteral("<p:xfrm><a:off x=\"1270000\" y=\"635000\"/><a:ext cx=\"2540000\" cy=\"1905000\"/></p:xfrm>")), qPrintable(slide));
        // The data, layout, and drawing are as they were: the picture was moved, not the diagram's parts.
        QCOMPARE(e.pkg.part(QStringLiteral("/ppt/diagrams/drawing1.xml")), diagramDrawing());
        // Named again: the name and the alternative text of the picture are the frame's.
        pic->name = QStringLiteral("Process");
        pic->altText = QStringLiteral("Three steps");
        Exported named;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &named, &err), qPrintable(err));
        slide = part(named, QStringLiteral("/ppt/slides/slide1.xml"));
        QVERIFY2(slide.contains(QStringLiteral("<p:cNvPr id=\"9\" name=\"Process\" descr=\"Three steps\"/>")), qPrintable(slide));
        // Taken off the slide, its parts are not written, and nothing points at them.
        auto &items = d->pages[0]->items;
        for (size_t i = 0; i < items.size(); ++i)
            if (items[i].get() == pic) {
                items.erase(items.begin() + i);
                break;
            }
        Exported gone;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &gone, &err), qPrintable(err));
        QVERIFY2(packageProblem(gone).isEmpty(), qPrintable(packageProblem(gone)));
        QVERIFY(!part(gone, QStringLiteral("/ppt/slides/slide1.xml")).contains(QStringLiteral("drawingml/2006/diagram")));
        for (const QString &name : gone.pkg.partNames()) QVERIFY2(!name.contains(QStringLiteral("/diagrams/")), qPrintable(name));
    }

    // The links a frame has to addresses outside the file (a click that opens a page) are not kept, and what they were on stays: none is left pointing
    // at a link the slide no longer has.
    void exportDropsTheHyperlinksOfADiagramFrame()
    {
        QString err;
        Parts p = diagramPptx(true);
        QString slide = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        slide.replace(QStringLiteral("<p:cNvPr id=\"9\" name=\"Diagram 8\" descr=\"A process\"/>"), QStringLiteral("<p:cNvPr id=\"9\" name=\"Diagram 8\" descr=\"A process\"><a:hlinkClick r:id=\"rId7\"/></p:cNvPr>"));
        p.data["/ppt/slides/slide1.xml"].xml = slide.toUtf8();
        p.rels << Rel{QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("hyperlink"), QStringLiteral("https://example.com/x"), true};
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(keptPicture(*d, *d->pages[0], QStringLiteral("diagram")));
        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        QVERIFY(!part(e, QStringLiteral("/ppt/slides/slide1.xml")).contains(QStringLiteral("hlinkClick")));
        QDomDocument dom;
        QVERIFY(!frameNamed(rootOf(e.zip.value(QStringLiteral("ppt/slides/slide1.xml")), &dom), QStringLiteral("Diagram 8")).isNull());
    }

    void exportKeepsTheFrameOfAnUnmovedDiagramAsItWas()
    {
        QString err;
        Parts p = diagramPptx(true);
        // A frame larger than a slide can be is drawn at the largest size, and written as it was while it isn't moved or resized.
        QString slide = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        slide.replace(QStringLiteral("<a:off x=\"914400\" y=\"914400\"/><a:ext cx=\"3657600\" cy=\"1828800\"/>"), QStringLiteral("<a:off x=\"-914400\" y=\"914400\"/><a:ext cx=\"60000000\" cy=\"1828800\"/>"));
        p.data["/ppt/slides/slide1.xml"].xml = slide.toUtf8();
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        auto *pic = const_cast<PictureItem *>(keptPicture(*d, *d->pages[0], QStringLiteral("diagram")));
        QVERIFY(pic);
        QCOMPARE(pic->rect, QRectF(-72, 72, office::kChartMaxSide, 144));
        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
        QDomDocument dom;
        QCOMPARE(placeOf(office::child(frameNamed(rootOf(e.zip.value(QStringLiteral("ppt/slides/slide1.xml")), &dom), QStringLiteral("Diagram 8")), office::ns::P, QStringLiteral("xfrm"))),
                 (QVector<qint64>{-914400, 914400, 60000000, 1828800}));
        // Moved, it is written where it is.
        pic->rect.moveTo(10, 20);
        Exported moved;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &moved, &err), qPrintable(err));
        QVERIFY2(part(moved, QStringLiteral("/ppt/slides/slide1.xml")).contains(QStringLiteral("<p:xfrm><a:off x=\"127000\" y=\"254000\"/><a:ext cx=\"51206400\" cy=\"1828800\"/></p:xfrm>")),
                 qPrintable(part(moved, QStringLiteral("/ppt/slides/slide1.xml"))));
    }

    // A duplicated slide keeps its diagram (the copy of the diagram's picture is written as the diagram, once more).
    void duplicatedSlideKeepsItsDiagram()
    {
        QString err;
        auto d = deck::importPresentation(pack(diagramPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(deck::duplicateSlide(*d, 0), 1);
        QVERIFY(keptPicture(*d, *d->pages[1], QStringLiteral("diagram")));
        QVERIFY(keptPicture(*d, *d->pages[1], QStringLiteral("diagram"))->id != keptPicture(*d, *d->pages[0], QStringLiteral("diagram"))->id);
        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        for (const QString &slide : {QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/ppt/slides/slide2.xml")}) {
            QCOMPARE(int(relationshipTargets(e, slide, QStringLiteral("/diagramData")).size()), 1);
            QCOMPARE(int(relationshipTargets(e, slide, QStringLiteral("/diagramDrawing")).size()), 1);
        }
        // Each frame has parts of its own.
        QVERIFY(relationshipTargets(e, QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/diagramData")) != relationshipTargets(e, QStringLiteral("/ppt/slides/slide2.xml"), QStringLiteral("/diagramData")));
    }

    // What was saved reads again as it did: the picture of the diagram, and its parts, for the next save.
    void diagramsSurviveAnotherRoundTrip()
    {
        QString err;
        auto d = deck::importPresentation(pack(diagramPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const PictureItem *pic = keptPicture(*back, *back->pages[0], QStringLiteral("diagram"));
        QVERIFY(pic);
        QCOMPARE(pic->rect, QRectF(72, 72, 288, 144));
        // The drawing is drawn as it was (but for the number the writer gives a picture fill).
        QString svgWas = QString::fromUtf8(d->images.value(keptPicture(*d, *d->pages[0], QStringLiteral("diagram"))->imageId).bytes), svgNow = QString::fromUtf8(back->images.value(pic->imageId).bytes);
        svgWas.replace(QRegularExpression(QStringLiteral("texpattern_[0-9a-f]+")), QStringLiteral("texpattern"));
        svgNow.replace(QRegularExpression(QStringLiteral("texpattern_[0-9a-f]+")), QStringLiteral("texpattern"));
        QVERIFY(svgWas == svgNow);
        const QJsonObject was = keptFrameOf(*d->pages[0], QStringLiteral("diagram")), now = keptFrameOf(*back->pages[0], QStringLiteral("diagram"));
        QCOMPARE(now.value(QStringLiteral("parts")).toObject().keys(), was.value(QStringLiteral("parts")).toObject().keys());   // the picture in the drawing keeps its name too
        QCOMPARE(keptBytes(now, QStringLiteral("/ppt/diagrams/drawing1.xml")), diagramDrawing());
        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*back, &err), &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        QCOMPARE(e.pkg.part(QStringLiteral("/ppt/diagrams/drawing1.xml")), diagramDrawing());
    }

private:
    // The pair of alternatives in the XML of a slide.
    static QString equationIn(const QString &slide)
    {
        const int at = int(slide.indexOf(QStringLiteral("<mc:AlternateContent")));
        if (at < 0) return QString();
        return slide.mid(at, slide.indexOf(QStringLiteral("</mc:AlternateContent>"), at) + 22 - at);
    }

private Q_SLOTS:
    // An equation is a shape whose text holds math this reader can't draw. The shape beside it, for the programs that don't know math, is
    // a picture of it: that picture is what the equation looks like here, and the whole pair is kept to write back.
    void importReadsAnEquationAsItsPicture()
    {
        for (const QString &form : {QStringLiteral("pic"), QStringLiteral("shape")}) {
            QString err;
            auto d = deck::importPresentation(pack(equationPptx(form)), &err);
            QVERIFY2(d, qPrintable(err));
            const Page &page = *d->pages[0];
            const PictureItem *pic = keptPicture(*d, page, QStringLiteral("equation"));
            QVERIFY2(pic, qPrintable(form));
            QCOMPARE(pic->name, QStringLiteral("TextBox 8"));
            QCOMPARE(pic->rect, QRectF(120, 174, 150, 40));
            QCOMPARE(pic->imgRect, QRectF(0, 0, 150, 40));
            QCOMPARE(d->images.value(pic->imageId).bytes, equationPicture());
            // The picture, and not the shape with the math: no text box is left empty in its place.
            for (const ItemPtr &it : page.items) QVERIFY2(it->name != QStringLiteral("TextBox 8") || it->type() == ItemType::Picture, qPrintable(form));
            QCOMPARE(int(page.items.size()), readerReadsPictures() ? 7 : 6);
            QCOMPARE(int(page.props.value(QStringLiteral("unread")).toArray().size()), 1);
            const QJsonObject kept = keptFrameOf(page, QStringLiteral("equation"));
            QCOMPARE(kept.value(QStringLiteral("item")).toString(), pic->id);
            QVERIFY(kept.value(QStringLiteral("xml")).toString().contains(QStringLiteral("<m:t>E=mc</m:t>")));
            QDomDocument dom;
            QString why;
            QVERIFY2(office::parseXml(kept.value(QStringLiteral("xml")).toString().toUtf8(), &dom, &why), qPrintable(why));
            QCOMPARE(dom.documentElement().localName(), QStringLiteral("AlternateContent"));
        }
    }

    // A text box with other text around the equation is the same pair, and its picture is of the whole box.
    void importReadsATextBoxWithAnEquationAsItsPicture()
    {
        QString err;
        auto d = deck::importPresentation(pack(equationPptx(QStringLiteral("pic"), true)), &err);
        QVERIFY2(d, qPrintable(err));
        const PictureItem *pic = keptPicture(*d, *d->pages[0], QStringLiteral("equation"));
        QVERIFY(pic);
        QCOMPARE(pic->rect, QRectF(120, 174, 150, 40));
        QVERIFY(keptFrameOf(*d->pages[0], QStringLiteral("equation")).value(QStringLiteral("xml")).toString().contains(QStringLiteral("Energy ")));
    }

    // A pair with no picture of the shape to show is read as it was before: the shape of the first alternative that can be read.
    void importReadsAnEquationWithoutAPictureAsAShape()
    {
        QString err;
        Parts p = equationPptx(QStringLiteral("pic"), false, false);
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        xml.replace(QRegularExpression(QStringLiteral("<mc:Fallback>.*?</mc:Fallback>")), QStringLiteral("<mc:Fallback/>"));
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(!keptPicture(*d, *d->pages[0], QStringLiteral("equation")));
        QVERIFY(d->pages[0]->props.value(QStringLiteral("charts")).toArray().isEmpty());
        bool box = false;
        for (const ItemPtr &it : d->pages[0]->items) box = box || (it->name == QStringLiteral("TextBox 8") && it->type() == ItemType::Text);
        QVERIFY(box);
        // And so is a picture that can't be read.
        p = equationPptx();
        p.data["/ppt/media/equation1.png"].xml = "not a picture";
        d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(!keptPicture(*d, *d->pages[0], QStringLiteral("equation")));
    }

    // Saved, the pair is written whole: the shape with its math as it was, and the picture beside it, with its link.
    void exportWritesTheWholeEquation()
    {
        for (const QString &form : {QStringLiteral("pic"), QStringLiteral("shape")}) {
            QString err;
            auto d = deck::importPresentation(pack(equationPptx(form, form == QLatin1String("pic"))), &err);
            QVERIFY2(d, qPrintable(err));
            QStringList skipped;
            Exported e;
            QVERIFY2(unpack(deck::exportPresentation(*d, &err, &skipped), &e, &err), qPrintable(err));
            QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
            QVERIFY2(skipped.filter(QStringLiteral("Slide 1")).isEmpty(), qPrintable(skipped.join('\n')));
            const QString pair = equationIn(part(e, QStringLiteral("/ppt/slides/slide1.xml")));
            QVERIFY2(!pair.isEmpty(), qPrintable(form));
            QCOMPARE(int(part(e, QStringLiteral("/ppt/slides/slide1.xml")).count(QStringLiteral("<mc:AlternateContent"))), 1);
            // The first alternative: asks for a14, and holds the shape with its math.
            QVERIFY2(pair.contains(QStringLiteral("Requires=\"a14\"")), qPrintable(pair));
            QVERIFY(pair.contains(QStringLiteral("xmlns:a14=\"http://schemas.microsoft.com/office/drawing/2010/main\"")));
            QVERIFY(pair.contains(QStringLiteral("<a14:m>")));
            QVERIFY(pair.contains(QStringLiteral("<m:t>E=mc</m:t>")));
            QVERIFY(pair.contains(QStringLiteral("<m:sSup>")));
            QVERIFY(pair.contains(QStringLiteral("typeface=\"Cambria Math\"")));
            QVERIFY(pair.indexOf(QStringLiteral("<mc:Choice")) < pair.indexOf(QStringLiteral("<mc:Fallback")));
            if (form == QLatin1String("pic")) QVERIFY(pair.contains(QStringLiteral("<a:t>Energy </a:t>")) && pair.contains(QStringLiteral("<a:t> is mass</a:t>")));
            // The second: the picture, which the shape's link leads to, written as it was.
            QVERIFY(pair.mid(pair.indexOf(QStringLiteral("<mc:Fallback"))).contains(form == QLatin1String("pic") ? QStringLiteral("<p:pic ") : QStringLiteral("<p:sp ")));
            const QRegularExpression embed(QStringLiteral("r:embed=\"([^\"]*)\""));
            QVERIFY(embed.match(pair).hasMatch());
            const office::Relationship picture = e.pkg.relationship(QStringLiteral("/ppt/slides/slide1.xml"), embed.match(pair).captured(1));
            QVERIFY(picture.type.endsWith(QStringLiteral("/image")));
            QCOMPARE(e.pkg.part(picture.target), equationPicture());
            // Its places in both are the ones it had, with its number and name.
            QDomDocument dom;
            QVERIFY(office::parseXml(pair.toUtf8(), &dom));
            QVector<QDomElement> places, names;
            collectNamed(dom.documentElement(), QStringLiteral("xfrm"), &places);
            collectNamed(dom.documentElement(), QStringLiteral("cNvPr"), &names);
            QCOMPARE(int(places.size()), 2);
            for (const QDomElement &x : std::as_const(places)) QCOMPARE(placeOf(x), (QVector<qint64>{1524000, 2209800, 1905000, 508000}));
            QCOMPARE(int(names.size()), 2);
            for (const QDomElement &n : std::as_const(names)) QVERIFY(n.attribute(QStringLiteral("id")) == QLatin1String("9") && n.attribute(QStringLiteral("name")) == QLatin1String("TextBox 8"));
            // No empty text box stands in for it: the pair is the only thing named so.
            QCOMPARE(int(part(e, QStringLiteral("/ppt/slides/slide1.xml")).count(QStringLiteral("name=\"TextBox 8\""))), 2);
        }
    }

    // Moved or resized, the equation is written where it is, in both alternatives, and nothing else of it changes.
    void exportPlacesBothAlternativesOfAnEquation()
    {
        QString err;
        auto d = deck::importPresentation(pack(equationPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        Exported before;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &before, &err), qPrintable(err));
        auto *pic = const_cast<PictureItem *>(keptPicture(*d, *d->pages[0], QStringLiteral("equation")));
        QVERIFY(pic);
        pic->rect = QRectF(100, 50, 200, 60);
        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        const QString pair = equationIn(part(e, QStringLiteral("/ppt/slides/slide1.xml")));
        // Its places in both alternatives (the pair is part of the slide's XML, which declares the prefixes).
        auto places = [](const QString &slide) {
            QDomDocument dom;
            office::parseXml(slide.toUtf8(), &dom);
            QVector<QDomElement> pairs, xfrms;
            collectNamed(dom.documentElement(), QStringLiteral("AlternateContent"), &pairs);
            if (!pairs.isEmpty()) collectNamed(pairs[0], QStringLiteral("xfrm"), &xfrms);
            QVector<QVector<qint64>> out;
            for (const QDomElement &x : std::as_const(xfrms)) out << placeOf(x);
            return out;
        };
        QCOMPARE(places(part(e, QStringLiteral("/ppt/slides/slide1.xml"))), (QVector<QVector<qint64>>{{1270000, 635000, 2540000, 762000}, {1270000, 635000, 2540000, 762000}}));
        // The same but for the places (the XML of the shapes is kept, in the order it has).
        auto withoutPlaces = [](QString xml) { return xml.replace(QRegularExpression(QStringLiteral("<a:xfrm\\b[^>]*>.*?</a:xfrm>")), QStringLiteral("<a:xfrm/>")); };
        QCOMPARE(withoutPlaces(pair), withoutPlaces(equationIn(part(before, QStringLiteral("/ppt/slides/slide1.xml")))));
        QVERIFY(pair.contains(QStringLiteral("<m:t>E=mc</m:t>")));
        // Turned and flipped, it is written so.
        pic->rotation = 30;
        pic->flipH = true;
        Exported turned;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &turned, &err), qPrintable(err));
        const QString turnedPair = equationIn(part(turned, QStringLiteral("/ppt/slides/slide1.xml")));
        QCOMPARE(int(turnedPair.count(QStringLiteral("<a:xfrm rot=\"1800000\" flipH=\"1\"><a:off x=\"1270000\" y=\"635000\"/>"))), 2);
        // Taken off the slide, none of it is written.
        auto &items = d->pages[0]->items;
        for (size_t i = 0; i < items.size(); ++i)
            if (items[i].get() == pic) {
                items.erase(items.begin() + i);
                break;
            }
        Exported gone;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &gone, &err), qPrintable(err));
        QVERIFY2(packageProblem(gone).isEmpty(), qPrintable(packageProblem(gone)));
        QVERIFY(equationIn(part(gone, QStringLiteral("/ppt/slides/slide1.xml"))).isEmpty());
        QVERIFY(!part(gone, QStringLiteral("/ppt/slides/slide1.xml")).contains(QStringLiteral("TextBox 8")));
    }

    // A duplicated slide keeps its equation, and what was saved reads again as it did.
    void equationsSurviveDuplicatingAndAnotherRoundTrip()
    {
        QString err;
        auto d = deck::importPresentation(pack(equationPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(deck::duplicateSlide(*d, 0), 1);
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        for (const QString &slide : {QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/ppt/slides/slide2.xml")}) QVERIFY2(part(e, slide).contains(QStringLiteral("<m:t>E=mc</m:t>")), qPrintable(slide));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        for (int i = 0; i < 2; ++i) {
            const PictureItem *pic = keptPicture(*back, *back->pages[i], QStringLiteral("equation"));
            QVERIFY(pic);
            QCOMPARE(pic->rect, QRectF(120, 174, 150, 40));
            QCOMPARE(back->images.value(pic->imageId).bytes, equationPicture());
        }
    }

    void importReadsNotes()
    {
        QString err;
        auto d = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(deck::notesText(*d, *d->pages[0]), QStringLiteral("Say hello first\nThen the numbers"));
        // A slide without notes has an empty story to type in.
        QVERIFY(!d->pages[1]->notesStoryId.isEmpty());
        QVERIFY(d->storyDoc(d->pages[1]->notesStoryId));
        QVERIFY(deck::notesText(*d, *d->pages[1]).isEmpty());
        QVERIFY(d->pages[0]->notesStoryId != d->pages[1]->notesStoryId);
    }

    // A chart that many frames show is read and drawn once for each size and
    // look: 120 frames of one chart of 8,000 points take the time of one.
    void importDrawsAChartOnceForTheFramesThatShowIt()
    {
        Parts p = chartPptx();
        QString points;
        for (int i = 0; i < 8000; ++i) points += QStringLiteral("<c:pt idx=\"%1\"><c:v>%2</c:v></c:pt>").arg(i).arg(i % 97);
        QString chart = QString::fromUtf8(p.data["/ppt/charts/chart1.xml"].xml);
        chart.replace(QRegularExpression(QStringLiteral("<c:ptCount val=\"3\"/><c:pt idx=\"0\"><c:v>10</c:v>.*?</c:numCache>")),
                      QStringLiteral("<c:ptCount val=\"8000\"/>") + points + QStringLiteral("</c:numCache>"));
        QVERIFY(chart.contains(QStringLiteral("val=\"8000\"")));
        p.data["/ppt/charts/chart1.xml"].xml = chart.toUtf8();
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        const qsizetype named = xml.indexOf(QStringLiteral("name=\"Chart 8\""));
        const qsizetype from = xml.lastIndexOf(QStringLiteral("<p:graphicFrame>"), named), to = xml.indexOf(QStringLiteral("</p:graphicFrame>"), named) + 17;
        const QString frame = xml.mid(from, to - from);
        QString frames;
        for (int i = 0; i < 120; ++i) frames += QString(frame).replace(QStringLiteral("id=\"9\""), QStringLiteral("id=\"%1\"").arg(100 + i));
        xml.replace(frame, frames);
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        QString err;
        std::unique_ptr<Document> d;
        const qint64 drawn = office::chartSvgsMadeForTest();
        d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        QSet<QString> ids;
        int charts = 0;
        for (const auto &it : d->pages[0]->items)
            if (it->type() == ItemType::Picture && it->name == QLatin1String("Chart 8")) {
                ++charts;
                ids.insert(static_cast<const PictureItem *>(it.get())->imageId);
            }
        QCOMPARE(charts, 120);
        QCOMPARE(int(ids.size()), 1);
        // Counted: the chart of 120 frames is drawn once, not once for each frame.
        QVERIFY2(office::chartSvgsMadeForTest() - drawn <= 1, qPrintable(QString::number(office::chartSvgsMadeForTest() - drawn)));
    }

    // One chart in frames of many different sizes is read once and drawn for only a few sizes (the other frames take the nearest drawing), and a
    // file's charts are drawn only so many times in all, the rest of the frames being kept as written.
    void importBoundsTheChartWorkAFileCanAsk()
    {
        Parts p = chartPptx();
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        const qsizetype named = xml.indexOf(QStringLiteral("name=\"Chart 8\""));
        const qsizetype from = xml.lastIndexOf(QStringLiteral("<p:graphicFrame>"), named), to = xml.indexOf(QStringLiteral("</p:graphicFrame>"), named) + 17;
        const QString frame = xml.mid(from, to - from);
        static const QRegularExpression ext(QStringLiteral("<a:ext cx=\"\\d+\""));
        QVERIFY(frame.contains(ext));
        QString frames;
        for (int i = 0; i < 120; ++i) {
            QString f = frame;
            f.replace(QStringLiteral("id=\"9\""), QStringLiteral("id=\"%1\"").arg(100 + i));
            f.replace(ext, QStringLiteral("<a:ext cx=\"%1\"").arg(2000000 + i * 40000));
            frames += f;
        }
        xml.replace(frame, frames);
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        QString err;
        const qint64 drawn = office::chartSvgsMadeForTest();
        const qint64 read = deck::pptxImportWorkForTest().chartPartsParsed;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        int charts = 0;
        for (const auto &it : d->pages[0]->items)
            if (it->type() == ItemType::Picture && it->name == QLatin1String("Chart 8")) ++charts;
        QCOMPARE(charts, 120);
        QVERIFY2(office::chartSvgsMadeForTest() - drawn <= 4, qPrintable(QString::number(office::chartSvgsMadeForTest() - drawn)));
        QCOMPARE(deck::pptxImportWorkForTest().chartPartsParsed - read, qint64(1));
        // Charts of many parts: they are drawn up to the limit, and the rest of the frames stay as the file wrote them.
        Parts q = chartPptx();
        QString slide = QString::fromUtf8(q.data["/ppt/slides/slide1.xml"].xml);
        QString chartXml = QString::fromUtf8(q.data["/ppt/charts/chart1.xml"].xml);
        chartXml.remove(QStringLiteral("<c:externalData r:id=\"rId1\"><c:autoUpdate val=\"0\"/></c:externalData><c:userShapes r:id=\"rId2\"/>"));
        QString many;
        for (int i = 0; i < 400; ++i) {
            const QString target = QStringLiteral("/ppt/charts/chart%1.xml").arg(i + 10);
            q.data[target] = {q.data["/ppt/charts/chart1.xml"].type, chartXml.toUtf8()};
            q.rels << Rel{"/ppt/slides/slide1.xml", "chart", target};
            QString f = frame;
            f.replace(QStringLiteral("id=\"9\""), QStringLiteral("id=\"%1\"").arg(100 + i));
            f.replace(QStringLiteral("r:id=\"rId4\""), QStringLiteral("r:id=\"rId%1\"").arg(5 + i));
            many += f;
        }
        slide.replace(frame, many);
        q.data["/ppt/slides/slide1.xml"].xml = slide.toUtf8();
        const qint64 drawn2 = office::chartSvgsMadeForTest();
        err.clear();
        d = deck::importPresentation(pack(q), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY2(office::chartSvgsMadeForTest() - drawn2 > 0, "the charts are drawn at all");
        QVERIFY2(office::chartSvgsMadeForTest() - drawn2 <= 300, qPrintable(QString::number(office::chartSvgsMadeForTest() - drawn2)));
        QVERIFY2(err.contains(QStringLiteral("charts")), qPrintable(err));
    }

    // The animation and transition XML a file keeps as written is held to a total for the whole file, not only to a limit for each slide, and a file
    // that passes it is told what was left out.
    void importHoldsTheKeptXmlToATotalForTheFile()
    {
        Parts p = samplePptx();
        const QString junk = QStringLiteral("<p:timing><p:tnLst><p:par><p:cTn id=\"1\"><p:childTnLst>") + QByteArray("<p:par><p:cTn id=\"2\"/></p:par>").repeated(40000) +
                             QStringLiteral("</p:childTnLst></p:cTn></p:par></p:tnLst></p:timing>");
        for (const QString &name : {QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/ppt/slides/slide2.xml")}) {
            QString xml = QString::fromUtf8(p.data[name].xml);
            xml.remove(QRegularExpression(QStringLiteral("<p:timing.*?</p:timing>"), QRegularExpression::DotMatchesEverythingOption));
            xml.replace(QStringLiteral("</p:sld>"), junk + QStringLiteral("</p:sld>"));
            p.data[name].xml = xml.toUtf8();
        }
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        int kept = 0;
        for (const auto &page : d->pages) kept += page->props.contains(QStringLiteral("timingXml"));
        QVERIFY2(kept >= 1 && kept < 2, qPrintable(QString::number(kept)));
        QVERIFY2(err.contains(QStringLiteral("animation, transition")), qPrintable(err));
    }

    // A chart on a slide is a picture of it (an SVG drawn from the values the file stores), in the frame's place, and its parts
    // (the chart, the workbook behind it, and what they link to) are kept with the slide to be written back.
    void importReadsChartsAsPictures()
    {
        QString err;
        auto d = deck::importPresentation(pack(chartPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        const Page &page = *d->pages[0];
        const auto *pic = chartPicture(*d, page);
        QVERIFY(pic);
        QCOMPARE(pic->name, QStringLiteral("Chart 8"));
        QCOMPARE(pic->altText, QStringLiteral("Sales by region"));
        QCOMPARE(pic->rect, QRectF(72, 72, 288, 216));
        QCOMPARE(pic->imgRect, QRectF(0, 0, 288, 216));
        QVERIFY(d->images.contains(pic->imageId));
        QCOMPARE(d->images.value(pic->imageId).format, QStringLiteral("svg"));
        QVERIFY(d->images.value(pic->imageId).bytes.contains("<text"));
        QVERIFY(d->images.value(pic->imageId).bytes.contains(">East<"));
        QVERIFY(!d->images.value(pic->imageId).image().isNull());
        // The frame the unknown kind of frame was kept as is still the only one left unread.
        QCOMPARE(int(page.props.value(QStringLiteral("unread")).toArray().size()), 1);
        // What is kept for the picture.
        const QJsonArray charts = page.props.value(QStringLiteral("charts")).toArray();
        QCOMPARE(int(charts.size()), 1);
        const QJsonObject kept = charts[0].toObject();
        QCOMPARE(kept.value(QStringLiteral("item")).toString(), pic->id);
        QCOMPARE(kept.value(QStringLiteral("main")).toString(), QStringLiteral("/ppt/charts/chart1.xml"));
        QDomDocument dom;
        QString why;
        QVERIFY2(office::parseXml(kept.value(QStringLiteral("frameXml")).toString().toUtf8(), &dom, &why), qPrintable(why));
        QVERIFY(office::isElement(dom.documentElement(), office::ns::P, QStringLiteral("graphicFrame")));
        QVERIFY(office::isChartFrame(dom.documentElement()));
        const QJsonObject parts = kept.value(QStringLiteral("parts")).toObject();
        QCOMPARE(parts.keys(), (QStringList{"/ppt/charts/chart1.xml", "/ppt/drawings/drawing1.xml", "/ppt/embeddings/Sheet1.xlsx", "/ppt/media/image1.png", "/ppt/theme/themeOverride1.xml"}));
        const Parts source = chartPptx();
        for (auto it = source.data.cbegin(); it != source.data.cend(); ++it) {
            if (!parts.contains(it.key())) continue;
            const QJsonObject one = parts.value(it.key()).toObject();
            QCOMPARE(QByteArray::fromBase64(one.value(QStringLiteral("data")).toString().toLatin1()), it.value().xml);
            QCOMPARE(one.value(QStringLiteral("type")).toString(), it.value().type);
        }
        const QJsonArray rels = parts.value(QStringLiteral("/ppt/charts/chart1.xml")).toObject().value(QStringLiteral("rels")).toArray();
        QCOMPARE(int(rels.size()), 3);
        QCOMPARE(rels[0].toObject().value(QStringLiteral("id")).toString(), QStringLiteral("rId1"));
        QVERIFY(rels[0].toObject().value(QStringLiteral("type")).toString().endsWith(QStringLiteral("/package")));
        QCOMPARE(rels[0].toObject().value(QStringLiteral("target")).toString(), QStringLiteral("/ppt/embeddings/Sheet1.xlsx"));
    }

    // A chart that can't be read is kept as the frame it is, like any other frame the reader can't read.
    void importLeavesACorruptChartUnread()
    {
        Parts p = chartPptx();
        p.data["/ppt/charts/chart1.xml"].xml = "<c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"/>";
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(!chartPicture(*d, *d->pages[0]));
        QCOMPARE(int(d->pages[0]->props.value(QStringLiteral("unread")).toArray().size()), 2);
        QVERIFY(!d->pages[0]->props.contains(QStringLiteral("charts")));
    }

    // Saved, the chart is a frame again, with its parts and links in the package: the chart, its workbook, and what they relate to.
    void exportWritesTheKeptChartParts()
    {
        QString err;
        auto d = deck::importPresentation(pack(chartPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        QStringList skipped;
        const QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        QVERIFY(!skipped.contains(chartPicture(*d, *d->pages[0])->id));   // the chart is written, not skipped
        const QString slidePart = QStringLiteral("/ppt/slides/slide1.xml");
        const QStringList chartParts = relationshipTargets(e, slidePart, QStringLiteral("/chart"));
        QCOMPARE(int(chartParts.size()), 1);
        // The frame's r:id is that link.
        QDomDocument dom;
        const QDomElement root = rootOf(e.zip.value(slidePart.mid(1)), &dom);
        QDomElement chart;
        for (QDomElement frame : office::children(office::child(office::child(root, office::ns::P, QStringLiteral("cSld")), office::ns::P, QStringLiteral("spTree")), office::ns::P, QStringLiteral("graphicFrame")))
            if (office::isChartFrame(frame)) chart = frame;
        QVERIFY(!chart.isNull());
        const office::Relationship link = e.pkg.relationship(slidePart, office::chartFrameRelId(chart));
        QCOMPARE(link.target, chartParts[0]);
        QCOMPARE(e.pkg.contentType(chartParts[0]), QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"));
        // The chart as it was, its workbook and drawing and theme beside it, each reached from the chart as before.
        const Parts source = chartPptx();
        QCOMPARE(e.pkg.part(chartParts[0]), source.data.value(QStringLiteral("/ppt/charts/chart1.xml")).xml);
        const QStringList workbook = relationshipTargets(e, chartParts[0], QStringLiteral("/package"));
        QCOMPARE(int(workbook.size()), 1);
        QCOMPARE(e.pkg.part(workbook[0]), source.data.value(QStringLiteral("/ppt/embeddings/Sheet1.xlsx")).xml);
        QCOMPARE(e.pkg.contentType(workbook[0]), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"));
        const QStringList shapes = relationshipTargets(e, chartParts[0], QStringLiteral("/chartUserShapes"));
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(e.pkg.part(shapes[0]), source.data.value(QStringLiteral("/ppt/drawings/drawing1.xml")).xml);
        const QStringList pictures = relationshipTargets(e, shapes[0], QStringLiteral("/image"));
        QCOMPARE(int(pictures.size()), 1);
        QCOMPARE(e.pkg.part(pictures[0]), tinyPng());
        QCOMPARE(int(relationshipTargets(e, chartParts[0], QStringLiteral("/themeOverride")).size()), 1);
        // The chart's own links keep the ids its XML names (externalData r:id="rId1", userShapes r:id="rId2").
        QCOMPARE(e.pkg.relationship(chartParts[0], QStringLiteral("rId1")).target, workbook[0]);
        QCOMPARE(e.pkg.relationship(chartParts[0], QStringLiteral("rId2")).target, shapes[0]);
        // Its place: the frame keeps its shape number, and no other shape on the slide takes it. It stands where the picture does among the shapes.
        QCOMPARE(chart.firstChildElement().firstChildElement().attribute(QStringLiteral("id")), QStringLiteral("9"));
        QSet<QString> ids;
        QStringList all;
        QVector<QDomElement> stack{root};
        while (!stack.isEmpty()) {
            const QDomElement el = stack.takeLast();
            if (el.localName() == QLatin1String("cNvPr")) {
                QVERIFY2(!ids.contains(el.attribute(QStringLiteral("id"))), qPrintable(el.attribute(QStringLiteral("id"))));
                ids << el.attribute(QStringLiteral("id"));
            }
            for (QDomElement c = el.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) stack << c;
        }
        const QString slide = part(e, slidePart);
        QVERIFY(slide.indexOf(QStringLiteral("name=\"Rectangle 5\"")) < slide.indexOf(QStringLiteral("name=\"Chart 8\"")));
        // Every part of the package is reached, and the first slide's other frames are as before.
        QVERIFY(slide.contains(QStringLiteral("Cell &amp; &lt;1&gt;")));
    }

    // A chart that was moved, resized, or deleted: its frame goes where the picture is, or is not written at all.
    // A duplicated slide keeps its chart (the copy of the chart's picture is
    // written as the chart, once more) and the animations that aim at its
    // shapes by number.
    void duplicatedSlideKeepsItsChartAndAnimations()
    {
        QString err;
        auto d = deck::importPresentation(pack(chartPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        const Item *chart = chartPicture(*d, *d->pages[0]);
        QVERIFY(chart);
        // The chart's frame keeps its number from the file; an animation aims at that.
        const QString frame = d->pages[0]->props.value(QStringLiteral("charts")).toArray().at(0).toObject().value(QStringLiteral("frameXml")).toString();
        const int number = QRegularExpression(QStringLiteral("cNvPr\\b[^>]*\\bid=\"(\\d+)\"")).match(frame).captured(1).toInt();
        QVERIFY(number >= 2);
        d->pages[0]->props[QStringLiteral("timingXml")] =
            QStringLiteral("<p:timing xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"><p:tnLst><p:par><p:cTn id=\"1\" dur=\"indefinite\" nodeType=\"tmRoot\"><p:childTnLst>"
                           "<p:set><p:cBhvr><p:cTn id=\"2\"/><p:tgtEl><p:spTgt spid=\"%1\"/></p:tgtEl></p:cBhvr></p:set></p:childTnLst></p:cTn></p:par></p:tnLst></p:timing>").arg(number);
        QCOMPARE(deck::duplicateSlide(*d, 0), 1);
        const Item *copy = chartPicture(*d, *d->pages[1]);
        QVERIFY(copy && copy->id != chart->id);
        QStringList skipped;
        const QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        for (const QString &slide : {QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/ppt/slides/slide2.xml")}) {
            QCOMPARE(int(relationshipTargets(e, slide, QStringLiteral("/chart")).size()), 1);
            QVERIFY2(part(e, slide).contains(QStringLiteral("<p:spTgt spid=\"%1\"/>").arg(number)), qPrintable(slide));
        }
        // Two charts, each with parts of its own.
        QVERIFY(relationshipTargets(e, QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/chart"))
                != relationshipTargets(e, QStringLiteral("/ppt/slides/slide2.xml"), QStringLiteral("/chart")));
        QVERIFY2(skipped.filter(QStringLiteral("Slide 2")).isEmpty(), qPrintable(skipped.join('\n')));
    }

    void exportPlacesAndDropsCharts()
    {
        QString err;
        auto d = deck::importPresentation(pack(chartPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        auto *pic = const_cast<PictureItem *>(chartPicture(*d, *d->pages[0]));
        QVERIFY(pic);
        pic->rect = QRectF(100, 50, 200, 150);
        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        const QString slide = part(e, QStringLiteral("/ppt/slides/slide1.xml"));
        QVERIFY2(slide.contains(QStringLiteral("<a:off x=\"1270000\" y=\"635000\"/><a:ext cx=\"2540000\" cy=\"1905000\"/>")), qPrintable(slide.mid(slide.indexOf(QStringLiteral("Chart 8")), 600)));
        QCOMPARE(int(relationshipTargets(e, QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/chart")).size()), 1);
        // Taken off the slide, its kept parts are not written, and nothing points at them.
        auto &items = d->pages[0]->items;
        for (size_t i = 0; i < items.size(); ++i)
            if (items[i].get() == pic) {
                items.erase(items.begin() + i);
                break;
            }
        Exported gone;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &gone, &err), qPrintable(err));
        QVERIFY2(packageProblem(gone).isEmpty(), qPrintable(packageProblem(gone)));
        QVERIFY(!part(gone, QStringLiteral("/ppt/slides/slide1.xml")).contains(QStringLiteral("drawingml/2006/chart")));
        for (const QString &name : gone.pkg.partNames()) {
            QVERIFY2(!name.contains(QStringLiteral("/charts/")), qPrintable(name));
            QVERIFY2(!name.contains(QStringLiteral("/embeddings/")), qPrintable(name));
        }
    }

    // What was saved reads again as it did: the picture of the chart, and its parts, for the next save.
    void chartsSurviveAnotherRoundTrip()
    {
        QString err;
        auto d = deck::importPresentation(pack(chartPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const auto *pic = chartPicture(*back, *back->pages[0]);
        QVERIFY(pic);
        QCOMPARE(pic->rect, QRectF(72, 72, 288, 216));
        QCOMPARE(back->images.value(pic->imageId).format, QStringLiteral("svg"));
        const QJsonObject was = d->pages[0]->props.value(QStringLiteral("charts")).toArray()[0].toObject().value(QStringLiteral("parts")).toObject();
        const QJsonObject now = back->pages[0]->props.value(QStringLiteral("charts")).toArray()[0].toObject().value(QStringLiteral("parts")).toObject();
        QCOMPARE(int(now.size()), int(was.size()));
        // The workbook's bytes come back whole.
        QByteArray workbook;
        for (auto it = now.begin(); it != now.end(); ++it)
            if (it.key().endsWith(QStringLiteral(".xlsx"))) workbook = QByteArray::fromBase64(it.value().toObject().value(QStringLiteral("data")).toString().toLatin1());
        QCOMPARE(workbook, chartPptx().data.value(QStringLiteral("/ppt/embeddings/Sheet1.xlsx")).xml);
        // And once more.
        const QByteArray again = deck::exportPresentation(*back, &err);
        QVERIFY2(!again.isEmpty(), qPrintable(err));
        Exported e;
        QVERIFY2(unpack(again, &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
    }

    // The parts a chart keeps are written under names no other part has, and its links keep working whatever their ids were.
    void exportRenamesChartPartsAndKeepsLinksWorking()
    {
        // The chart's links are called R9 and x7 in the file; and a second frame on the slide shows the same chart (its parts are kept for each).
        QMap<QString, QByteArray> zip;
        QString err;
        QVERIFY2(readZip(pack(chartPptx()), zip, &err), qPrintable(err));
        auto swap = [&](const QString &name, const QString &from, const QString &to) {
            QString text = QString::fromUtf8(zip.value(name));
            QVERIFY2(text.contains(from), qPrintable(name + " " + from));
            zip[name] = text.replace(from, to).toUtf8();
        };
        swap(QStringLiteral("ppt/charts/chart1.xml"), QStringLiteral("r:id=\"rId1\""), QStringLiteral("r:id=\"R9\""));
        swap(QStringLiteral("ppt/charts/chart1.xml"), QStringLiteral("r:id=\"rId2\""), QStringLiteral("r:id=\"x7\""));
        QString rels = QString::fromUtf8(zip.value(QStringLiteral("ppt/charts/_rels/chart1.xml.rels")));
        rels.replace(QStringLiteral("Id=\"rId1\""), QStringLiteral("Id=\"R9\"")).replace(QStringLiteral("Id=\"rId2\""), QStringLiteral("Id=\"x7\"")).replace(QStringLiteral("Id=\"rId3\""), QStringLiteral("Id=\"a1\""));
        zip[QStringLiteral("ppt/charts/_rels/chart1.xml.rels")] = rels.toUtf8();
        QString slide = QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/slide1.xml")));
        const int at = int(slide.indexOf(QStringLiteral("<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=\"9\"")));
        const int end = int(slide.indexOf(QStringLiteral("</p:graphicFrame>"), at)) + 17;
        slide.insert(end, QString(slide.mid(at, end - at)).replace(QStringLiteral("id=\"9\""), QStringLiteral("id=\"10\"")).replace(QStringLiteral("Chart 8"), QStringLiteral("Chart 9")));
        zip[QStringLiteral("ppt/slides/slide1.xml")] = slide.toUtf8();
        ZipWriter z;
        for (auto it = zip.cbegin(); it != zip.cend(); ++it) z.add(it.key(), it.value(), true);
        auto d = deck::importPresentation(z.finish(), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(d->pages[0]->props.value(QStringLiteral("charts")).toArray().size()), 2);

        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        const QStringList charts = relationshipTargets(e, QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/chart"));
        QCOMPARE(int(charts.size()), 2);
        QVERIFY(charts[0].compare(charts[1], Qt::CaseInsensitive) != 0);
        for (const QString &chart : charts) {
            // Its XML names its workbook and its drawing by the ids it has now.
            const QString xml = QString::fromUtf8(e.pkg.part(chart));
            const QRegularExpression ext(QStringLiteral("<c:externalData r:id=\"([^\"]*)\""));
            const QRegularExpression shapes(QStringLiteral("<c:userShapes r:id=\"([^\"]*)\""));
            QVERIFY2(ext.match(xml).hasMatch(), qPrintable(xml));
            QVERIFY(shapes.match(xml).hasMatch());
            const office::Relationship workbook = e.pkg.relationship(chart, ext.match(xml).captured(1)), drawing = e.pkg.relationship(chart, shapes.match(xml).captured(1));
            QVERIFY(workbook.type.endsWith(QStringLiteral("/package")));
            QVERIFY(drawing.type.endsWith(QStringLiteral("/chartUserShapes")));
            QCOMPARE(e.pkg.part(workbook.target), chartPptx().data.value(QStringLiteral("/ppt/embeddings/Sheet1.xlsx")).xml);
        }
        // Each frame has its own link, and every part is written once under its own name.
        QStringList names = e.pkg.partNames();
        for (QString &n : names) n = n.toLower();
        QCOMPARE(int(QSet<QString>(names.begin(), names.end()).size()), int(names.size()));
    }

    // An object of ours put on a slide, saved, and opened again: the same package bytes and the same picture; its frame is an object frame linked to a part of its own.
    void ourObjectRoundTrips()
    {
        QString err;
        auto d = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray package = objectPackage("a range of cells"), picture = odptest::png(30, 20, Qt::blue);
        office::ole::ObjectBudget budget;
        const auto made = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Sheet), package, picture, 4572000, 3048000, budget);
        QVERIFY(made && made->isOurs);
        const ItemPtr item = deck::addPageObject(*d, *d->pages[0], *made, QRectF(100, 100, 360, 240));
        QVERIFY(item);
        const auto first = deck::pageObjectOf(*d, *d->pages[0], item->id);
        QVERIFY(first);
        QCOMPARE(first->partBytes, package);

        const QByteArray saved = deck::exportPresentation(*d, &err);
        Exported e;
        QVERIFY2(unpack(saved, &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        QVERIFY(part(e, QStringLiteral("/ppt/slides/slide1.xml")).contains(QStringLiteral("uri=\"http://schemas.openxmlformats.org/presentationml/2006/ole\"")));
        QCOMPARE(int(embeddingParts(e).size()), 1);

        auto again = deck::importPresentation(saved, &err);
        QVERIFY2(again, qPrintable(err));
        QCOMPARE(keptObjects(*again->pages[0]), QList<QByteArray>{package});
        const QJsonArray charts = again->pages[0]->props.value(QStringLiteral("charts")).toArray();
        QString id;
        for (const QJsonValue &v : charts)
            if (v.toObject().value(QStringLiteral("kind")).toString() == QLatin1String("object")) id = v.toObject().value(QStringLiteral("item")).toString();
        const auto second = deck::pageObjectOf(*again, *again->pages[0], id);
        QVERIFY(second);
        QVERIFY(second->isOurs);
        QCOMPARE(second->kind(), office::ole::Kind::Sheet);
        QCOMPARE(second->partBytes, package);
        QCOMPARE(second->previewPng, picture);
    }

    // An object of another program is read and written back with its package bytes exactly as they were; its picture is still the slide's.
    void foreignObjectKeepsItsBytes()
    {
        QString err;
        const QByteArray foreign = QByteArray("not a package, however long ") + QByteArray(5000, 'q');
        auto d = deck::importPresentation(pack(objectPptx({QStringLiteral("Foo.Widget.1")}, {foreign})), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(keptObjects(*d->pages[0]), QList<QByteArray>{foreign});
        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        const QStringList kept = embeddingParts(e);
        QCOMPARE(int(kept.size()), 1);
        QCOMPARE(e.pkg.part(kept[0]), foreign);
        QCOMPARE(relationshipTargets(e, QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/oleObject")), kept);
        QVERIFY(part(e, QStringLiteral("/ppt/slides/slide1.xml")).contains(QStringLiteral("progId=\"Foo.Widget.1\"")));
        // Written again, it is the same once more.
        auto twice = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
        QVERIFY2(twice, qPrintable(err));
        QCOMPARE(keptObjects(*twice->pages[0]), QList<QByteArray>{foreign});
    }

    // Replacing an object's package leaves one package in the file, the new one.
    void replacingAnObjectLeavesNoOrphan()
    {
        QString err;
        auto d = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(d, qPrintable(err));
        office::ole::ObjectBudget budget;
        const auto one = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage("first"), odptest::png(10, 10, Qt::red), 1270000, 1270000, budget);
        const auto two = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage("second, and longer"), odptest::png(12, 12, Qt::green), 1270000, 1270000, budget);
        QVERIFY(one && two);
        const ItemPtr item = deck::addPageObject(*d, *d->pages[0], *one, QRectF(50, 50, 100, 100));
        QVERIFY(item);
        QVERIFY(deck::setPageObject(*d, *d->pages[0], item->id, *two));
        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
        const QStringList kept = embeddingParts(e);
        QCOMPARE(int(kept.size()), 1);
        QCOMPARE(e.pkg.part(kept[0]), two->partBytes);
        const auto now = deck::pageObjectOf(*d, *d->pages[0], item->id);
        QVERIFY(now);
        QCOMPARE(now->previewPng, two->previewPng);
        // An object that is not ours takes no place of one that is.
        const auto other = office::ole::keepObject(QStringLiteral("Foo.Widget.1"), QByteArray("x"), odptest::png(2, 2, Qt::red), 1, 1, budget);
        QVERIFY(other && !other->isOurs);
        QVERIFY(!deck::setPageObject(*d, *d->pages[0], item->id, *other));
    }

    // The caps: at most so many objects in a file, and their packages and pictures together at most so many bytes; one over a cap, or whose package is missing or leaves the file, is read as its picture.
    // Each cap is checked alone: the size of one object, the count, and the total (the picture of an object is counted in it).
    void hostileObjectsAreKeptAsPictures()
    {
        QString err;
        const QByteArray big(300, 'b'), small(50, 's');
        const QStringList programs{QStringLiteral("Foo.A"), QStringLiteral("Foo.B"), QStringLiteral("Foo.C"), QStringLiteral("Foo.D")};
        const QByteArray file = pack(objectPptx(programs, {big, small, small, small}));
        const qint64 unit = small.size() + tinyPng().size();
        // The size of one: the first is over it, the other three are kept, and the picture of each is read all the same.
        {
            LimitsGuard guard;
            office::ole::Limits l;
            l.objectBytes = 200;
            office::ole::setLimits(l);
            auto d = deck::importPresentation(file, &err);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(int(keptObjects(*d->pages[0]).size()), 3);
            QVERIFY(picturesOf(*d->pages[0]) >= 4);
        }
        // The count: two of the four small ones (the first is over the size of one).
        {
            LimitsGuard guard;
            office::ole::Limits l;
            l.objects = 2;
            office::ole::setLimits(l);
            auto d = deck::importPresentation(file, &err);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(int(keptObjects(*d->pages[0]).size()), 2);
            QVERIFY(picturesOf(*d->pages[0]) >= 4);
        }
        // The total: room for two small ones with their pictures, and the third is over it (the first is over the total alone).
        {
            LimitsGuard guard;
            office::ole::Limits l;
            l.totalBytes = unit * 2 + 10;
            office::ole::setLimits(l);
            auto d = deck::importPresentation(file, &err);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(int(keptObjects(*d->pages[0]).size()), 2);
        }
        // The picture counts in the total: room for the package alone is none.
        {
            LimitsGuard guard;
            office::ole::Limits l;
            l.totalBytes = small.size() + tinyPng().size() - 1;
            office::ole::setLimits(l);
            auto d = deck::importPresentation(pack(objectPptx({QStringLiteral("Foo.A")}, {small})), &err);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(int(keptObjects(*d->pages[0]).size()), 0);
        }
        // The same file with the real caps keeps all four.
        auto all = deck::importPresentation(file, &err);
        QVERIFY2(all, qPrintable(err));
        QCOMPARE(int(keptObjects(*all->pages[0]).size()), 4);
        // A link to a part the file does not hold is no object; the picture is still there.
        auto missing = deck::importPresentation(pack(objectPptx({QStringLiteral("Foo.A")}, {small}, QStringLiteral("/ppt/embeddings/none.bin"))), &err);
        QVERIFY2(missing, qPrintable(err));
        QCOMPARE(int(keptObjects(*missing->pages[0]).size()), 0);
        // A link that goes out of the package is refused the same way.
        auto outside = deck::importPresentation(pack(objectPptx({QStringLiteral("Foo.A")}, {small}, QStringLiteral("/../../outside.bin"))), &err);
        QVERIFY2(outside, qPrintable(err));
        QCOMPARE(int(keptObjects(*outside->pages[0]).size()), 0);
    }

    // A frame's link is an object's only if it is of an object's kind and names a part under the embeddings: a link to the slide's layout, or to the presentation itself, is no object.
    void anObjectLinkIsOfAnObjectsKindAndPlace()
    {
        QString err;
        auto plain = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(plain, qPrintable(err));
        Exported base;
        QVERIFY2(unpack(deck::exportPresentation(*plain, &err), &base, &err), qPrintable(err));
        struct Case {
            QString relType, target;
        };
        for (const Case &c : {Case{QStringLiteral("slideLayout"), QStringLiteral("/ppt/slideLayouts/slideLayout1.xml")}, Case{QStringLiteral("oleObject"), QStringLiteral("/ppt/presentation.xml")},
                              Case{QStringLiteral("oleObject"), QStringLiteral("/ppt/slides/slide2.xml")}}) {
            auto d = deck::importPresentation(pack(objectPptx({QStringLiteral("Foo.A")}, {QByteArray("x")}, c.target, c.relType)), &err);
            QVERIFY2(d, qPrintable(err));
            QVERIFY2(keptObjects(*d->pages[0]).isEmpty(), qPrintable(c.target));
            QVERIFY(picturesOf(*d->pages[0]) >= 1);
            Exported e;
            QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
            QVERIFY2(embeddingParts(e).isEmpty(), qPrintable(c.target));
            QCOMPARE(e.pkg.partNames().size(), base.pkg.partNames().size());
        }
        // The same links under the embeddings, of an object's kind, are objects (the kinds a file says are the package's and the object's).
        for (const QString &type : {QStringLiteral("oleObject"), QStringLiteral("package")}) {
            auto d = deck::importPresentation(pack(objectPptx({QStringLiteral("Foo.A")}, {QByteArray("x")}, QString(), type)), &err);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(int(keptObjects(*d->pages[0]).size()), 1);
        }
    }

    // A replaced object is the new one in every field: its program, the kind of its package, and its name in the file; and an object of another program is not replaced.
    void aReplacedObjectIsTheNewOne()
    {
        QString err;
        auto d = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(d, qPrintable(err));
        office::ole::ObjectBudget budget;
        const auto sheet = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Sheet), objectPackage("cells"), odptest::png(10, 10, Qt::red), 1270000, 1270000, budget);
        const auto page = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage("a page of text"), odptest::png(12, 12, Qt::green), 1270000, 1270000, budget);
        QVERIFY(sheet && page);
        const ItemPtr item = deck::addPageObject(*d, *d->pages[0], *sheet, QRectF(50, 50, 100, 100));
        QVERIFY(item);
        QVERIFY(deck::setPageObject(*d, *d->pages[0], item->id, *page));
        // Saved and read again, it is replaced once more: an object that came from a file has the name the file gave it.
        const QByteArray saved = deck::exportPresentation(*d, &err);
        auto again = deck::importPresentation(saved, &err);
        QVERIFY2(again, qPrintable(err));
        const QString id = firstObjectId(*again->pages[0]);
        QVERIFY(!id.isEmpty());
        QVERIFY(deck::setPageObject(*again, *again->pages[0], id, *sheet));
        for (const auto &deckAndObject : {qMakePair(d.get(), page), qMakePair(again.get(), sheet)}) {
            Exported e;
            QVERIFY2(unpack(deck::exportPresentation(*deckAndObject.first, &err), &e, &err), qPrintable(err));
            const QStringList kept = embeddingParts(e);
            QCOMPARE(int(kept.size()), 1);
            const bool isSheet = deckAndObject.second->kind() == office::ole::Kind::Sheet;
            QVERIFY2(kept[0].endsWith(isSheet ? QLatin1String(".xlsx") : QLatin1String(".docx")), qPrintable(kept[0]));
            QCOMPARE(e.pkg.contentType(kept[0]), QStringLiteral("application/vnd.openxmlformats-officedocument.%1").arg(isSheet ? QStringLiteral("spreadsheetml.sheet") : QStringLiteral("wordprocessingml.document")));
            const QString slide = part(e, QStringLiteral("/ppt/slides/slide1.xml"));
            QVERIFY(slide.contains(QStringLiteral("progId=\"%1\"").arg(deckAndObject.second->progId)));
            QVERIFY(!slide.contains(QStringLiteral("progId=\"%1\"").arg(isSheet ? page->progId : sheet->progId)));
        }
        // An object of another program is kept as it is: ours does not take its place.
        auto foreign = deck::importPresentation(pack(objectPptx({QStringLiteral("Foo.Widget.1")}, {QByteArray("not ours")})), &err);
        QVERIFY2(foreign, qPrintable(err));
        const QString foreignId = firstObjectId(*foreign->pages[0]);
        QVERIFY(!foreignId.isEmpty());
        QVERIFY(!deck::setPageObject(*foreign, *foreign->pages[0], foreignId, *page));
        QCOMPARE(keptObjects(*foreign->pages[0]), QList<QByteArray>{QByteArray("not ours")});
    }

    // Copies are held to the caps too: a duplicate of a slide, and a slide taken from another presentation, keep an object only where the caps have room (else its picture).
    void copiesOfObjectsAreHeldToTheCaps()
    {
        QString err;
        const QByteArray small(50, 's');
        auto d = deck::importPresentation(pack(objectPptx({QStringLiteral("Foo.A")}, {small})), &err);
        QVERIFY2(d, qPrintable(err));
        auto other = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(other, qPrintable(err));
        const int pictures = picturesOf(*d->pages[0]);
        const qint64 unit = small.size() + tinyPng().size();
        {
            LimitsGuard guard;
            office::ole::Limits l;
            l.totalBytes = unit + 10;   // room for the one object, not two
            office::ole::setLimits(l);
            const int copy = deck::duplicateSlide(*d, 0);
            QVERIFY(copy >= 1);
            QCOMPARE(int(keptObjects(*d->pages[copy]).size()), 0);
            QCOMPARE(picturesOf(*d->pages[copy]), pictures);
            QCOMPARE(int(keptObjects(*d->pages[0]).size()), 1);
        }
        // With the real caps the copies keep it.
        const int again = deck::duplicateSlide(*d, 0);
        QCOMPARE(int(keptObjects(*d->pages[again]).size()), 1);
        // From another presentation, with room for no object at all.
        auto source = deck::importPresentation(pack(objectPptx({QStringLiteral("Foo.A")}, {small})), &err);
        QVERIFY2(source, qPrintable(err));
        {
            LimitsGuard guard;
            office::ole::Limits l;
            l.objects = 0;
            office::ole::setLimits(l);
            const int at = deck::insertSlideFrom(*other, 1, *source, 0, true);
            QVERIFY(at >= 0);
            QCOMPARE(int(keptObjects(*other->pages[at]).size()), 0);
            QVERIFY(picturesOf(*other->pages[at]) >= 1);
        }
        const int at = deck::insertSlideFrom(*other, 1, *source, 0, true);
        QCOMPARE(int(keptObjects(*other->pages[at]).size()), 1);
    }

    // A copy checks every object against what is left, not only up to the first refusal: a large object that does not fit leaves room for a smaller one after it.
    void aCopyKeepsALaterObjectThatFitsAfterARefusedOne()
    {
        QString err;
        const QByteArray big(200, 'b'), small(50, 's');
        auto d = deck::importPresentation(pack(objectPptx({QStringLiteral("Foo.A"), QStringLiteral("Foo.B")}, {big, small})), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(keptObjects(*d->pages[0]).size()), 2);
        const qint64 held = big.size() + small.size() + 2 * tinyPng().size();
        LimitsGuard guard;
        office::ole::Limits l;
        l.totalBytes = held + small.size() + tinyPng().size() + 10;   // room for the small one again, not the large one
        office::ole::setLimits(l);
        const int copy = deck::duplicateSlide(*d, 0);
        QVERIFY(copy >= 1);
        QCOMPARE(keptObjects(*d->pages[copy]), QList<QByteArray>{small});
    }

    // Saving holds the objects of the whole presentation to the caps: what is past them is written as its picture, with a note.
    void saveHoldsTheObjectsToTheCaps()
    {
        QString err;
        const QByteArray small(50, 's');
        auto d = deck::importPresentation(pack(objectPptx({QStringLiteral("Foo.A"), QStringLiteral("Foo.B"), QStringLiteral("Foo.C")}, {small, small, small})), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(keptObjects(*d->pages[0]).size()), 3);
        const qint64 unit = small.size() + tinyPng().size();
        QByteArray saved;
        QStringList said;
        {
            LimitsGuard guard;
            office::ole::Limits l;
            l.totalBytes = unit * 2 + 10;
            office::ole::setLimits(l);
            saved = deck::exportPresentation(*d, &err, &said);
        }
        QVERIFY(!saved.isEmpty());
        QVERIFY2(said.join(QLatin1Char(' ')).contains(QStringLiteral("more embedded objects than a file can keep")), qPrintable(said.join(';')));
        Exported e;
        QVERIFY2(unpack(saved, &e, &err), qPrintable(err));
        QCOMPARE(int(embeddingParts(e).size()), 2);
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        auto back = deck::importPresentation(saved, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(keptObjects(*back->pages[0]).size()), 2);
        QVERIFY(picturesOf(*back->pages[0]) >= picturesOf(*d->pages[0]));
        // Under the real caps all three are written.
        Exported all;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &all, &err), qPrintable(err));
        QCOMPARE(int(embeddingParts(all).size()), 3);
    }

    // A package many frames name is inflated once, not once for each frame; and the size of a part is asked before it is inflated.
    void aPackageManyFramesNameIsInflatedOnce()
    {
        QString err;
        const int frames = 20;
        const QByteArray body(200 * 1024, 'a');
        QStringList programs;
        QList<QByteArray> bytes;
        for (int i = 0; i < frames; ++i) {
            programs << QStringLiteral("Foo.W");
            bytes << body;
        }
        const QByteArray file = pack(sharingOnePackage(objectPptx(programs, bytes), frames));
        office::Package pkg;
        QVERIFY(pkg.readLazy(file));
        const qint64 before = pkg.inflatedBytes();
        auto d = deck::importPresentationPackage(pkg, &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(keptObjects(*d->pages[0]).size()), frames);
        QVERIFY2(pkg.inflatedBytes() - before < qint64(body.size()) * 3, qPrintable(QString::number(pkg.inflatedBytes() - before)));
        // Over the size of one, the part is not inflated at all.
        LimitsGuard guard;
        office::ole::Limits l;
        l.objectBytes = 1024;
        office::ole::setLimits(l);
        office::Package second;
        QVERIFY(second.readLazy(file));
        const qint64 start = second.inflatedBytes();
        auto none = deck::importPresentationPackage(second, &err);
        QVERIFY2(none, qPrintable(err));
        QCOMPARE(int(keptObjects(*none->pages[0]).size()), 0);
        QVERIFY2(second.inflatedBytes() - start < qint64(body.size()), qPrintable(QString::number(second.inflatedBytes() - start)));
    }

    // Two frames that name one package, and two that name one link, are two objects each, written as two parts that open.
    void framesThatShareAPackageOrALink()
    {
        QString err;
        const QByteArray bytes("shared package bytes");
        Parts same = sharingOnePackage(objectPptx({QStringLiteral("Foo.A"), QStringLiteral("Foo.B")}, {bytes, bytes}), 2);
        Parts link = objectPptx({QStringLiteral("Foo.A"), QStringLiteral("Foo.B")}, {bytes, bytes});
        // (the second frame names the first's link: the file has one relationship for both)
        QString xml = QString::fromUtf8(link.data["/ppt/slides/slide1.xml"].xml);
        xml.replace(QStringLiteral("r:id=\"rId5\""), QStringLiteral("r:id=\"rId4\""));
        link.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        for (const Parts &p : {same, link}) {
            auto d = deck::importPresentation(pack(p), &err);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(int(keptObjects(*d->pages[0]).size()), 2);
            Exported e;
            QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
            QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
            QCOMPARE(int(embeddingParts(e).size()), 2);
            for (const QString &name : embeddingParts(e)) QCOMPARE(e.pkg.part(name), bytes);
            auto back = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
            QVERIFY2(back, qPrintable(err));
            QCOMPARE(keptObjects(*back->pages[0]), (QList<QByteArray>{bytes, bytes}));
        }
    }

    // An object of another program keeps how its frame shows it: an icon, the element's other attributes and children, and its picture's crop.
    void aForeignObjectKeepsItsLook()
    {
        QString err;
        Parts p = objectPptx({QStringLiteral("Foo.Widget.1")}, {QByteArray("foreign bytes")});
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        const int at = xml.indexOf(QStringLiteral("<p:oleObj"));
        QVERIFY(at > 0);
        QString ole = xml.mid(at);
        ole.replace(QStringLiteral("progId=\"Foo.Widget.1\"><p:embed/>"), QStringLiteral("progId=\"Foo.Widget.1\" showAsIcon=\"1\" spid=\"_x0000_s1026\"><p:embed followColorScheme=\"full\"/>"));
        ole.replace(QStringLiteral("<a:blip r:embed=\"rId2\"/>"), QStringLiteral("<a:blip r:embed=\"rId2\"/><a:srcRect l=\"10000\" t=\"20000\"/>"));
        xml = xml.left(at) + ole;
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(keptObjects(*d->pages[0]).size()), 1);
        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        const QString slide = part(e, QStringLiteral("/ppt/slides/slide1.xml"));
        QVERIFY(slide.contains(QStringLiteral("showAsIcon=\"1\"")));
        QVERIFY(slide.contains(QStringLiteral("spid=\"_x0000_s1026\"")));
        QVERIFY(slide.contains(QStringLiteral("followColorScheme=\"full\"")));
        QVERIFY(slide.contains(QRegularExpression(QStringLiteral("<a:srcRect\\b[^>]* l=\"10000\"[^>]* t=\"20000\""))));
        QCOMPARE(slide.count(QStringLiteral("<p:oleObj")), 1);
        // The links are the file's new ones: the package is there, and the picture's link names the picture.
        QCOMPARE(int(embeddingParts(e).size()), 1);
        QCOMPARE(relationshipTargets(e, QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/oleObject")), embeddingParts(e));
        // Written and read again, it is the same once more.
        auto twice = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
        QVERIFY2(twice, qPrintable(err));
        QCOMPARE(keptObjects(*twice->pages[0]), QList<QByteArray>{QByteArray("foreign bytes")});
        QVERIFY(part(e, QStringLiteral("/ppt/slides/slide1.xml")) == slide);
    }

    // A shape flipped top to bottom has its words turned 180 degrees, unless its text body says upright="1" (then they stay readable); flipped left to right alone they are readable; both flips turn
    // them. The marked word is where the picture shows it: left of the shape's middle when readable, right of it when turned. The attribute is kept through a save and a reopen.
    void aFlippedShapesWordsStayReadableWhenItsBodySaysUpright()
    {
        auto slideWith = [](const QString &flips, const QString &body) {
            Parts p = samplePptx();
            const QString run = QStringLiteral("<a:p><a:r><a:rPr lang=\"en-US\" sz=\"4000\"><a:solidFill><a:srgbClr val=\"000000\"/></a:solidFill></a:rPr><a:t>Lp Lp go</a:t></a:r></a:p>");
            const QString shape = QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"5\" name=\"Flipped\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm %1><a:off x=\"2000000\" y=\"2000000\"/><a:ext cx=\"8000000\" cy=\"2000000\"/></a:xfrm>"
                                                 "<a:prstGeom prst=\"roundRect\"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill></p:spPr><p:txBody><a:bodyPr anchor=\"ctr\" %2/><a:lstStyle/>%3</p:txBody></p:sp>").arg(flips, body, run);
            p.data["/ppt/slides/slide1.xml"].xml = slideXml(QString(), QString(), shape).toUtf8();
            return pack(p);
        };
        // (the ink of the words, in the picture of the first slide: the shape's middle is 472 pt across, 236 pixels in the picture at half size)
        auto inkLeft = [](Document &d, int *right) {
            const QImage img = slideImage(d);
            int left = img.width(), most = -1, dark = 0;
            for (int y = 80; y < 156; ++y)   // (inside the shape, 157 to 315 pt down: the picture is half size)
                for (int x = 80; x < 392; ++x)
                    if (qGray(img.pixel(x, y)) < 100) {
                        left = std::min(left, x);
                        most = std::max(most, x);
                        ++dark;
                    }
            *right = most;
            return dark > 100 ? left : -1;
        };
        const int middle = 236;
        struct Case { QString flips, body; bool readable; };
        QStringList wrong;
        for (const Case &c : {Case{QString(), QString(), true}, Case{QStringLiteral("flipH=\"1\""), QString(), true}, Case{QStringLiteral("flipV=\"1\""), QString(), false},
                              Case{QStringLiteral("flipH=\"1\" flipV=\"1\""), QString(), false}, Case{QStringLiteral("flipV=\"1\""), QStringLiteral("upright=\"1\""), true},
                              Case{QStringLiteral("flipH=\"1\" flipV=\"1\""), QStringLiteral("upright=\"1\""), true}, Case{QStringLiteral("flipH=\"1\""), QStringLiteral("upright=\"1\""), true}}) {
            QString err;
            auto d = deck::importPresentation(slideWith(c.flips, c.body), &err);
            QVERIFY2(d, qPrintable(err));
            int right = 0;
            const int left = inkLeft(*d, &right);
            const QString where = QStringLiteral("flips \"%1\" body \"%2\": words from %3 to %4").arg(c.flips, c.body).arg(left).arg(right);
            QVERIFY2(left >= 0, qPrintable(where));
            if (c.readable ? right >= middle : left <= middle) wrong << where;
        }
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(QLatin1Char('\n'))));
        // kept through a save and a reopen: the file says upright again, and the words are where they were
        QString err;
        auto d = deck::importPresentation(slideWith(QStringLiteral("flipV=\"1\""), QStringLiteral("upright=\"1\"")), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray saved = deck::exportPresentation(*d, &err);
        Exported e;
        QVERIFY2(unpack(saved, &e, &err), qPrintable(err));
        QVERIFY2(part(e, QStringLiteral("/ppt/slides/slide1.xml")).contains(QStringLiteral("upright=\"1\"")), qPrintable(part(e, QStringLiteral("/ppt/slides/slide1.xml"))));
        auto again = deck::importPresentation(saved, &err);
        QVERIFY2(again, qPrintable(err));
        int before = 0, after = 0;
        QCOMPARE(inkLeft(*again, &after), inkLeft(*d, &before));
        QCOMPARE(after, before);
        QVERIFY(after < middle);
        // (and as an .odp: the words are still readable where they were)
        const QByteArray odp = deck::exportOdp(*d, false, &err);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        auto viaOdp = deck::importOdp(odp, &err);
        QVERIFY2(viaOdp, qPrintable(err));
        int odpRight = 0;
        QVERIFY(inkLeft(*viaOdp, &odpRight) >= 0);
        QVERIFY2(odpRight < middle, qPrintable(QString::number(odpRight)));
    }

    // A .odp keeps an object of another program whole (as an OpenDocument object with its picture), and says nothing of a chart.
    void anOdpKeepsAnObjectOfAnotherProgram()
    {
        QString err;
        auto d = deck::importPresentation(pack(objectPptx({QStringLiteral("Foo.Widget.1")}, {QByteArray("foreign bytes")})), &err);
        QVERIFY2(d, qPrintable(err));
        QStringList said;
        const QByteArray odp = deck::exportOdp(*d, false, &err, &said);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        const QString all = said.join(QLatin1Char(' '));
        QMap<QString, QByteArray> zip;
        QVERIFY(jp::readZip(odp, zip));
        // (an object of another program is kept whole as an OpenDocument object, with its picture: nothing is said about pictures)
        QVERIFY2(!zip.value(QStringLiteral("Object 1")).isEmpty(), qPrintable(QStringList(zip.keys()).join('|')));
        QVERIFY2(!all.contains(QStringLiteral("Embedded objects are saved as their pictures")), qPrintable(said.join(';')));
        QVERIFY2(!all.contains(QStringLiteral("Charts are saved as pictures")), qPrintable(said.join(';')));
    }
};

JP_TEST_CLASS(DeckPptxObjectsTests)
#include "tst_deck_pptxobjects.moc"
