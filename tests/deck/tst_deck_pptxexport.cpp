// JeffDeck's tests of writing a presentation file.
#include "deckhelpers.h"
#include "text/storyio.h"
#include "text/textprops.h"
#include <QTextBlock>
#include <QTextCursor>
#include "office/connectionsites.h"
#include "core/gridview.h"
#include "app/guidesdialog.h"
#include "core/notesmaster.h"
#include "core/printheaderfooter.h"
#include "io/zip.h"
#include "app/listmenus.h"
#include "core/picturestyles.h"

namespace {
// A presentation whose first slide's notes page holds `count` pictures, each its own image part (the bytes of the n-th end with n), and the notes words "Say hello first".
Parts notesPicturesPptx(int count)
{
    Parts parts = samplePptx();
    QString notes = QString::fromUtf8(parts.data[QStringLiteral("/ppt/notesSlides/notesSlide1.xml")].xml);
    QString shapes;
    for (int n = 0; n < count; ++n) {
        const QString name = QStringLiteral("/ppt/media/notes%1.png").arg(n);
        shapes += pictureShape(20 + n, 914400, 914400).replace(QStringLiteral("rId2"), QStringLiteral("rId%1").arg(3 + n));
        parts.data[name] = {QStringLiteral("image/png"), tinyPng() + QByteArray::number(n)};
        parts.rels << Rel{"/ppt/notesSlides/notesSlide1.xml", "image", name};
    }
    notes.replace(QStringLiteral("</p:spTree>"), shapes + QStringLiteral("</p:spTree>"));
    parts.data[QStringLiteral("/ppt/notesSlides/notesSlide1.xml")].xml = notes.toUtf8();
    return parts;
}


// A notes picture shape of `name` (a number of its own) that links its picture by `embed` and holds `inside` in its properties.
QString notesPic(int id, const QString &name, const QString &embed, const QString &inside = QString(), const QString &blipExtra = QString())
{
    return QStringLiteral("<p:pic><p:nvPicPr><p:cNvPr id=\"%1\" name=\"%2\">%3</p:cNvPr><p:cNvPicPr/><p:nvPr/></p:nvPicPr><p:blipFill><a:blip r:embed=\"%4\"%5/><a:stretch><a:fillRect/></a:stretch></p:blipFill>"
                          "<p:spPr>%6</p:spPr></p:pic>")
        .arg(id).arg(name, inside, embed, blipExtra, xfrm(914400, 914400, 914400, 914400));
}

// The sample with `shapes` put on its first notes page, and `rels` after the page's own (rId3 and on; the picture of "image" is /ppt/media/notes0.png, rId3).
Parts notesShapesPptx(const QString &shapes, const QVector<Rel> &rels = {})
{
    Parts parts = samplePptx();
    QString notes = QString::fromUtf8(parts.data[QStringLiteral("/ppt/notesSlides/notesSlide1.xml")].xml);
    notes.replace(QStringLiteral("</p:spTree>"), shapes + QStringLiteral("</p:spTree>"));
    parts.data[QStringLiteral("/ppt/notesSlides/notesSlide1.xml")].xml = notes.toUtf8();
    parts.data[QStringLiteral("/ppt/media/notes0.png")] = {QStringLiteral("image/png"), tinyPng() + QByteArray::number(0)};
    parts.rels << Rel{"/ppt/notesSlides/notesSlide1.xml", "image", "/ppt/media/notes0.png"};
    for (const Rel &r : rels) parts.rels << r;
    return parts;
}

int partsOfType(const Exported &e, const QString &contains)
{
    int n = 0;
    for (const QString &name : e.pkg.partNames()) n += e.pkg.contentType(name).contains(contains, Qt::CaseInsensitive);
    return n;
}

// The image bytes the first slide's notes page of a saved file links to.
QList<QByteArray> notesImages(const QByteArray &bytes, Exported *e)
{
    QList<QByteArray> out;
    QString why;
    if (!unpack(bytes, e, &why)) return out;
    for (const QString &notes : relationshipTargets(*e, QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/notesSlide")))
        for (const QString &image : relationshipTargets(*e, notes, QStringLiteral("/image"))) out << e->pkg.part(image);
    return out;
}
}

// A file with one part changed.
static QByteArray withPart(const QByteArray &file, const QString &name, const std::function<QByteArray(const QByteArray &)> &change)
{
    QMap<QString, QByteArray> parts;
    if (!readZip(file, parts) || !parts.contains(name)) return {};
    ZipWriter zip;
    for (auto it = parts.cbegin(); it != parts.cend(); ++it) zip.add(it.key(), it.key() == name ? change(it.value()) : it.value(), true);
    return zip.finish();
}

class DeckPptxExportTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // A table's header row is written as firstRow on its properties, and comes back on or off as it was.
    void pptxKeepsAHeaderRowOfATable()
    {
        for (bool header : {true, false}) {
            auto d = deck::newPresentation();
            auto table = std::make_shared<jp::TableItem>();
            table->rect = QRectF(50, 100, 200, 60);
            table->rows = table->cols = 2;
            table->colW = {100, 100};
            table->rowH = {30, 30};
            table->cells.resize(4);
            for (jp::TableCell &cell : table->cells) cell.storyId = d->createStory(QStringLiteral("x"));
            table->header = header;
            d->pages[0]->items.push_back(table);
            QString err;
            const QByteArray bytes = deck::exportPresentation(*d, &err);
            QVERIFY2(!bytes.isEmpty(), qPrintable(err));
            auto back = deck::importPresentation(bytes, &err);
            QVERIFY2(back, qPrintable(err));
            const jp::TableItem *found = nullptr;
            for (const auto &it : back->pages[0]->items)
                if (it->type() == ItemType::Table) found = static_cast<const jp::TableItem *>(it.get());
            QVERIFY(found);
            QCOMPARE(found->header, header);
        }
    }

    // A macro-enabled presentation (.pptm, .ppsm, .potm) is opened with its macro project untouched and never run, and saved as the same kind it is written back to the
    // byte, with the types and links other programs need; saved as a plain kind the project is left out whole.
    void aMacroPresentationKeepsItsProjectInItsOwnKind()
    {
        // (the lengths from the literals themselves: they hold zero bytes, so strlen would stop short; a count typed by hand read past one's end)
        static const char kProject[] = "\xD0\xCF\x11\xE0 our own bytes, not a project \x00\x01\x02\xFF", kSignature[] = "\xD0\xCF\x11\xE0 signature bytes \x00\x10\x20";
        const QByteArray project(kProject, sizeof kProject - 1), signature(kSignature, sizeof kSignature - 1);
        struct Case { const char *ending, *mainType; } cases[] = {
            {"pptm", "application/vnd.ms-powerpoint.presentation.macroEnabled.main+xml"},
            {"ppsm", "application/vnd.ms-powerpoint.slideshow.macroEnabled.main+xml"},
            {"potm", "application/vnd.ms-powerpoint.template.macroEnabled.main+xml"}};
        for (const Case &c : cases) {
            const QString ending = QString::fromLatin1(c.ending);
            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            const QString source = dir.filePath(QStringLiteral("macros.") + ending);
            {
                QFile f(source);
                QVERIFY(f.open(QIODevice::WriteOnly));
                const QByteArray made = macroPptx(QString::fromLatin1(c.mainType), project, signature);
                QVERIFY(!made.isEmpty());
                f.write(made);
            }
            QString err;
            auto doc = deck::importAnyPresentationFile(source, &err);
            QVERIFY2(doc, qPrintable(err));
            QVERIFY(!deck::presentationMacros(*doc).isEmpty());
            QVERIFY(deck::isWrittenEnding(source));

            // the same kind: the project and its signature come back to the byte
            const QString same = dir.filePath(QStringLiteral("again.") + ending);
            QVERIFY2(deck::saveAnyPresentationFile(*doc, same, &err), qPrintable(err));
            QFile sameFile(same);
            QVERIFY(sameFile.open(QIODevice::ReadOnly));
            Exported kept;
            QString why;
            QVERIFY2(unpack(sameFile.readAll(), &kept, &why), qPrintable(why));
            QVERIFY2(packageProblem(kept).isEmpty(), qPrintable(packageProblem(kept)));
            QCOMPARE(kept.zip.value(QStringLiteral("ppt/vbaProject.bin")), project);
            QCOMPARE(kept.zip.value(QStringLiteral("ppt/vbaProjectSignature.bin")), signature);
            QCOMPARE(kept.pkg.contentType(QStringLiteral("/ppt/presentation.xml")), QString::fromLatin1(c.mainType));
            QCOMPARE(kept.pkg.contentType(QStringLiteral("/ppt/vbaProject.bin")), QStringLiteral("application/vnd.ms-office.vbaProject"));
            QCOMPARE(kept.pkg.contentType(QStringLiteral("/ppt/vbaProjectSignature.bin")), QStringLiteral("application/vnd.ms-office.vbaProjectSignature"));
            QCOMPARE(relationshipTargets(kept, QStringLiteral("/ppt/presentation.xml"), QStringLiteral("/vbaProject")), QStringList{QStringLiteral("/ppt/vbaProject.bin")});
            QCOMPARE(relationshipTargets(kept, QStringLiteral("/ppt/vbaProject.bin"), QStringLiteral("/vbaProjectSignature")), QStringList{QStringLiteral("/ppt/vbaProjectSignature.bin")});
            // (and it opens again, as the same kind, with the project still there)
            auto again = deck::importAnyPresentationFile(same, &err);
            QVERIFY2(again, qPrintable(err));
            QVERIFY(deck::presentationMacros(*again).parts.size() == 2);

            // a plain kind: no project, no signature, no link, no macro type
            const QString plainEnding = ending == QLatin1String("ppsm") ? QStringLiteral("ppsx") : ending == QLatin1String("potm") ? QStringLiteral("potx") : QStringLiteral("pptx");
            const QString plain = dir.filePath(QStringLiteral("plain.") + plainEnding);
            QVERIFY2(deck::saveAnyPresentationFile(*doc, plain, &err), qPrintable(err));
            QFile plainFile(plain);
            QVERIFY(plainFile.open(QIODevice::ReadOnly));
            Exported gone;
            QVERIFY2(unpack(plainFile.readAll(), &gone, &why), qPrintable(why));
            QVERIFY2(packageProblem(gone).isEmpty(), qPrintable(packageProblem(gone)));
            for (const QString &name : gone.zip.keys()) QVERIFY2(!name.contains(QLatin1String("vba")), qPrintable(name));
            const QString types = QString::fromUtf8(gone.zip.value(QStringLiteral("[Content_Types].xml")));
            QVERIFY2(!types.contains(QLatin1String("macroEnabled")) && !types.contains(QLatin1String("vba")), qPrintable(types));
            QVERIFY(!QString::fromUtf8(gone.zip.value(QStringLiteral("ppt/_rels/presentation.xml.rels"))).contains(QLatin1String("vba")));
            QVERIFY(!gone.pkg.contentType(QStringLiteral("/ppt/presentation.xml")).contains(QLatin1String("macroEnabled")));
        }
    }

    // A macro project over a bound (a part of 32 MiB, or more than 8 parts, or 64 MiB together) is not kept, the file is then the plain kind, and the person is told.
    void aMacroProjectOverTheBoundIsLeftOut()
    {
        QByteArray big(int(office::kMaxMacroPartBytes) + 1, 'x');
        big.replace(0, 4, QByteArray::fromHex("D0CF11E0"));
        QString err;
        const QByteArray made = macroPptx(QStringLiteral("application/vnd.ms-powerpoint.presentation.macroEnabled.main+xml"), big, QByteArray());
        QVERIFY(!made.isEmpty());
        auto doc = deck::importPresentation(made, &err);
        QVERIFY2(doc, qPrintable(err));
        QVERIFY(deck::presentationMacros(*doc).isEmpty());
        QVERIFY2(err.contains(QLatin1String("too large")), qPrintable(err));
        // the bytes in a document's own data are held to the same bounds
        office::MacroProject p;
        p.parts.push_back(office::MacroPart{QStringLiteral("/ppt/vbaProject.bin"), QStringLiteral("application/vnd.ms-office.vbaProject"), big, -1, false});
        QVERIFY(office::macroProjectFromJson(office::macroProjectToJson(p)).isEmpty());
        office::MacroProject many;
        for (int i = 0; i <= office::kMaxMacroParts; ++i) many.parts.push_back(office::MacroPart{QStringLiteral("/ppt/p%1.bin").arg(i), QStringLiteral("application/vnd.ms-office.vbaProject"), QByteArray("x"), -1, false});
        QVERIFY(office::macroProjectFromJson(office::macroProjectToJson(many)).isEmpty());
    }

    // The macro link of a file names a project only if the part is one: of the project type and a compound file by its first bytes; a link to a slide, a picture, a part of
    // another type, a place outside the file, or an address is not taken.
    void aMacroLinkToAnythingButAProjectIsNotTaken()
    {
        const QByteArray project("\xD0\xCF\x11\xE0 our own bytes");   // (no length: 20 read past its 18 bytes, memory checker Nov 17)
        const QString macroType = QStringLiteral("application/vnd.ms-powerpoint.presentation.macroEnabled.main+xml");
        struct Case { const char *target; bool external; } cases[] = {{"slides/slide1.xml", false}, {"../docProps/app.xml", false}, {"../../vbaProject.bin", false}, {"http://example.com/vbaProject.bin", true}};
        for (const Case &c : cases) {
            const QByteArray bytes = macroPptx(macroType, project, QByteArray(), c.target, c.external);
            QVERIFY(!bytes.isEmpty());
            QString err;
            auto doc = deck::importPresentation(bytes, &err);
            QVERIFY2(doc, qPrintable(err));
            QVERIFY2(deck::presentationMacros(*doc).isEmpty(), c.target);
        }
        // a project that is not a compound file is not one
        auto notOne = deck::importPresentation(macroPptx(macroType, QByteArray("<p:sld/> not a project"), QByteArray()));
        QVERIFY(notOne);
        QVERIFY(deck::presentationMacros(*notOne).isEmpty());
        // the right link is taken
        auto good = deck::importPresentation(macroPptx(macroType, project, QByteArray()));
        QVERIFY(good && deck::presentationMacros(*good).parts.size() == 1);
    }

    // A plain file with a link to a macro project does not carry the project into a macro-enabled kind when it is saved as one.
    void aPlainFileCarriesNoMacroProject()
    {
        const QByteArray project("\xD0\xCF\x11\xE0 our own bytes");   // (no length: 20 read past its 18 bytes, memory checker Nov 17)
        const QByteArray bytes = macroPptx(QStringLiteral("application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"), project, QByteArray());
        QVERIFY(!bytes.isEmpty());
        QString err;
        auto doc = deck::importPresentation(bytes, &err);
        QVERIFY2(doc, qPrintable(err));
        QVERIFY(deck::presentationMacros(*doc).isEmpty());
        Exported out;
        QString why;
        QVERIFY2(unpack(deck::exportPresentation(*doc, &err, nullptr, deck::PresentationKind::Presentation, false, true), &out, &why), qPrintable(why));
        for (const QString &name : out.zip.keys()) QVERIFY2(!name.contains(QLatin1String("vba")), qPrintable(name));
    }

    // The bounds hold on the package as well as on a document's data: more than 8 parts, or more than 64 MiB together, is left out whole; the size a part claims is read
    // from the package's directory, and a part that claims more than the bound is never inflated.
    void theMacroBoundsHoldOnAPackage()
    {
        auto packageOf = [&](int projects, qsizetype each) {
            office::PackageWriter w;
            w.addPart(QStringLiteral("/ppt/presentation.xml"), QByteArray("<x/>"), QStringLiteral("application/vnd.ms-powerpoint.presentation.macroEnabled.main+xml"));
            w.addRelationship(QStringLiteral("/"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"), QStringLiteral("/ppt/presentation.xml"));
            QByteArray bytes(each, '\0');
            bytes.replace(0, 4, QByteArray::fromHex("D0CF11E0"));
            for (int i = 0; i < projects; ++i) {
                const QString name = QStringLiteral("/ppt/vba%1.bin").arg(i);
                w.addPart(name, bytes, QStringLiteral("application/vnd.ms-office.vbaProject"));
                w.addRelationship(QStringLiteral("/ppt/presentation.xml"), QStringLiteral("http://schemas.microsoft.com/office/2006/relationships/vbaProject"), name);
            }
            return w.finish();
        };
        office::Package p8, p9, big;
        QVERIFY(p8.read(packageOf(office::kMaxMacroParts, 100)));
        QVERIFY(p9.read(packageOf(office::kMaxMacroParts + 1, 100)));
        QVERIFY(big.read(packageOf(3, 24 << 20)));
        const office::MacroProject eight = office::readMacroProject(p8, QStringLiteral("/ppt/presentation.xml"));
        QCOMPARE(int(eight.parts.size()), office::kMaxMacroParts);
        QVERIFY(!eight.leftOut);
        QVERIFY(office::readMacroProject(p9, QStringLiteral("/ppt/presentation.xml")).leftOut);
        const office::MacroProject together = office::readMacroProject(big, QStringLiteral("/ppt/presentation.xml"));
        QVERIFY(together.leftOut && together.isEmpty());
        // a part whose entry claims 1.9 GiB (and holds four bytes): refused by its size, before anything is inflated
        QMap<QString, QByteArray> zipParts;
        const QByteArray good = packageOf(1, 100);
        QString why;
        QVERIFY2(readZip(good, zipParts, &why), qPrintable(why));
        ZipWriter zip;
        for (auto it = zipParts.cbegin(); it != zipParts.cend(); ++it) {
            if (it.key() == QLatin1String("ppt/vba0.bin")) zip.addRaw(it.key(), 8, 0, 4, quint64(1900) << 20, "abcd");
            else zip.add(it.key(), it.value(), true);
        }
        office::Package lazy;
        QVERIFY(lazy.readLazy(zip.finish()));
        QVERIFY(lazy.partSize(QStringLiteral("/ppt/vba0.bin")) > office::kMaxMacroPartBytes);
        QVERIFY(office::readMacroProject(lazy, QStringLiteral("/ppt/presentation.xml")).leftOut);
    }

    // The grid and the guides are in the file's view properties: the spacing, the snap and show attributes, and the guide list (positions in eighths of a point), and
    // they read back as they were. A presentation with none writes the part it always has.
    void theGridAndGuidesRoundTripInThePptx()
    {
        auto d = deck::newPresentation();
        QString err, why;
        Exported plain;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &plain, &why), qPrintable(why));
        QVERIFY(part(plain, QStringLiteral("/ppt/viewProps.xml")).contains(QStringLiteral("<p:guideLst/>")));
        QVERIFY(!part(plain, QStringLiteral("/ppt/viewProps.xml")).contains(QStringLiteral("gridSpacing")));
        deck::GridView g;
        g.spacing = 18;
        g.snapGrid = true;
        g.snapObjects = false;
        g.showGuides = true;
        deck::setGridView(*d, g);
        d->viewGuides.h = {270};
        d->viewGuides.v = {100.5, 480};
        Exported out;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &out, &why), qPrintable(why));
        const QString xml = part(out, QStringLiteral("/ppt/viewProps.xml"));
        QVERIFY(xml.contains(QStringLiteral("<p:guide orient=\"horz\" pos=\"2160\"/><p:guide pos=\"804\"/><p:guide pos=\"3840\"/>")));
        QVERIFY(xml.contains(QStringLiteral("<p:gridSpacing cx=\"228600\" cy=\"228600\"/>")));
        QVERIFY(xml.contains(QStringLiteral("showGuides=\"1\"")) && xml.contains(QStringLiteral("snapToGrid=\"1\"")) && xml.contains(QStringLiteral("snapToObjects=\"0\"")));
        auto back = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(deck::gridViewOf(*back), g);
        QCOMPARE(back->viewGuides.h, QVector<double>({270}));
        QCOMPARE(back->viewGuides.v, QVector<double>({100.5, 480}));
        // (the package is still sound, and the part is in it once)
        QVERIFY2(packageProblem(out).isEmpty(), qPrintable(packageProblem(out)));
    }

    // A spacing of 6 points set on purpose is kept through the file (it is the program's own too, but a presentation that sets it is told apart from one that does not).
    void anExplicitSixPointGridSurvivesThePptx()
    {
        QString err;
        auto d = deck::newPresentation();
        deck::GridView g;
        g.spacing = 6;
        deck::setGridView(*d, g);
        auto back = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY(deck::gridViewOf(*back).spacing.has_value());
        QCOMPARE(deck::gridViewOf(*back).spacing.value_or(0), 6.0);
        // (and one with no spacing set has none after)
        auto none = deck::importPresentation(deck::exportPresentation(*deck::newPresentation(), &err), &err);
        QVERIFY2(none, qPrintable(err));
        QVERIFY(!deck::gridViewOf(*none).spacing.has_value());
    }

    // A guide may sit off the slide (on the pasteboard, within a slide's size of its edge): it is saved where it is and read back there.
    void guidesOffTheSlideSurviveThePptx()
    {
        QString err;
        auto d = deck::newPresentation();
        const QSizeF size = d->pageSize();
        d->viewGuides.v = {-100, size.width() * 1.5};
        d->viewGuides.h = {size.height() + 40.5, -size.height() / 2};
        auto back = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(back->viewGuides.v, d->viewGuides.v);
        QCOMPARE(back->viewGuides.h, d->viewGuides.h);
    }

    // What a file says about its guides is read within bounds: at most kMaxGuidesPerAxis of a kind, each within a slide's size of the slide, a position that is not a
    // number left out, and only the first 4096 elements of the list looked at.
    void theGuidesOfAFileAreBounded()
    {
        auto d = deck::newPresentation();
        QString err, why;
        Exported base;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &base, &why), qPrintable(why));
        QString list = QStringLiteral("<p:guide pos=\"1e12\"/><p:guide pos=\"-5000\"/><p:guide pos=\"abc\"/>");
        list += QStringLiteral("<p:guide pos=\"-50000\"/>");
        for (int i = 0; i < 1200; ++i) list += QStringLiteral("<p:guide orient=\"horz\" pos=\"%1\"/>").arg(i * 4);   // (a half point apart: all on and near the slide)
        for (int i = 0; i < 4000; ++i) list += QStringLiteral("<p:guide pos=\"nope\"/>");
        list += QStringLiteral("<p:guide pos=\"1600\"/>");   // (past the 4096th element)
        ZipWriter zip;
        for (auto it = base.zip.cbegin(); it != base.zip.cend(); ++it) {
            QByteArray data = it.value();
            if (it.key() == QLatin1String("ppt/viewProps.xml")) {
                QVERIFY(data.contains("<p:guideLst/>"));
                data.replace("<p:guideLst/>", ("<p:guideLst>" + list + "</p:guideLst>").toUtf8());
                data.replace("<p:gridSpacing cx=\"76200\"", "<p:gridSpacing cx=\"9999999999\"");
            }
            zip.add(it.key(), data, true);
        }
        auto doc = deck::importPresentation(zip.finish(), &err);
        QVERIFY2(doc, qPrintable(err));
        const QSizeF size = doc->pageSize();
        QCOMPARE(doc->viewGuides.h.size(), 1000);                    // (1,200 in the file)
        QCOMPARE(doc->viewGuides.v.size(), 3);                       // (the far ones at the limits, the near one where it is; the word is not read)
        for (double v : doc->viewGuides.v) QVERIFY(v >= -size.width() && v <= 2 * size.width());
        for (double v : doc->viewGuides.h) QVERIFY(v >= -size.height() && v <= 2 * size.height());
        QVERIFY(doc->viewGuides.v.contains(2 * size.width()) && doc->viewGuides.v.contains(-size.width()) && doc->viewGuides.v.contains(-5000 / 8.0));
        // The spacing too is bounded.
        QVERIFY(deck::gridViewOf(*doc).spacing.value_or(0) <= 720);
    }

    // A project survives the path that settles live text fits first (a shape that shrinks its text), and a name the writer already holds is not written twice.
    void aMacroProjectSurvivesTheLiveFitPathAndTakenNames()
    {
        const QByteArray project("\xD0\xCF\x11\xE0 our own bytes");   // (no length: 20 read past its 18 bytes, memory checker Nov 17)
        auto doc = deck::importPresentation(macroPptx(QStringLiteral("application/vnd.ms-powerpoint.presentation.macroEnabled.main+xml"), project, QByteArray()));
        QVERIFY(doc);
        auto s = std::make_shared<ShapeItem>();
        s->shape = QStringLiteral("roundRect");
        s->rect = QRectF(100, 100, 150, 60);
        s->storyId = doc->createStory(QStringLiteral("alpha beta gamma delta epsilon zeta eta theta"));
        s->shrinks = true;
        doc->pages[0]->items.push_back(s);
        QString err, why;
        Exported out;
        QVERIFY2(unpack(deck::exportPresentation(*doc, &err, nullptr, deck::PresentationKind::Presentation, false, true), &out, &why), qPrintable(why));
        QCOMPARE(out.zip.value(QStringLiteral("ppt/vbaProject.bin")), project);
        // a project whose name an empty part of the package already has goes under another, and nothing is written twice
        office::PackageWriter w;
        w.addPart(QStringLiteral("/ppt/vbaProject.bin"), QByteArray(), QStringLiteral("application/xml"));
        office::MacroProject mp;
        mp.parts.push_back(office::MacroPart{QStringLiteral("/ppt/vbaProject.bin"), QStringLiteral("application/vnd.ms-office.vbaProject"), project, -1, false});
        office::writeMacroProject(&w, QStringLiteral("/ppt/presentation.xml"), mp, QStringLiteral("/ppt/"));
        QCOMPARE(w.partData(QStringLiteral("/ppt/vbaProject.bin")), QByteArray());
        QCOMPARE(w.partData(QStringLiteral("/ppt/vbaProject2.bin")), project);
    }

    void initTestCase() { initDeckTestCase(); }

private:

    // A presentation made here with a macro project of our own bytes in it, as the file of that kind has one: the main part of the type given, the project and its
    // signature as parts of the types that name them, and the links to them.
    static QByteArray macroPptx(const QString &mainType, const QByteArray &project, const QByteArray &signature, const QByteArray &linkTarget = "vbaProject.bin", bool externalLink = false)
    {
        auto d = deck::newPresentation();
        QString err, why;
        Exported base;
        if (!unpack(deck::exportPresentation(*d, &err), &base, &why)) return QByteArray();
        ZipWriter zip;
        for (auto it = base.zip.cbegin(); it != base.zip.cend(); ++it) {
            QByteArray data = it.value();
            if (it.key() == QLatin1String("[Content_Types].xml")) {
                if (!data.contains("application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml")) return QByteArray();   // (the caller checks: a test that changed nothing would test nothing)
                data.replace("application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml", mainType.toUtf8());
                data.replace("</Types>", QByteArray("<Override PartName=\"/ppt/vbaProject.bin\" ContentType=\"application/vnd.ms-office.vbaProject\"/>") +
                                             (signature.isEmpty() ? QByteArray() : QByteArray("<Override PartName=\"/ppt/vbaProjectSignature.bin\" ContentType=\"application/vnd.ms-office.vbaProjectSignature\"/>")) + "</Types>");
            } else if (it.key() == QLatin1String("ppt/_rels/presentation.xml.rels")) {
                data.replace("</Relationships>", "<Relationship Id=\"rIdVba\" Type=\"http://schemas.microsoft.com/office/2006/relationships/vbaProject\" Target=\"" + linkTarget + (externalLink ? "\" TargetMode=\"External\"/></Relationships>" : "\"/></Relationships>"));
            }
            zip.add(it.key(), data, true);
        }
        zip.add(QStringLiteral("ppt/vbaProject.bin"), project, true);
        if (!signature.isEmpty()) {
            zip.add(QStringLiteral("ppt/vbaProjectSignature.bin"), signature, true);
            zip.add(QStringLiteral("ppt/_rels/vbaProject.bin.rels"),
                    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                    "<Relationship Id=\"rId1\" Type=\"http://schemas.microsoft.com/office/2006/relationships/vbaProjectSignature\" Target=\"vbaProjectSignature.bin\"/></Relationships>", true);
        }
        return zip.finish();
    }

    // The local names of an element's children, in order.
    static QStringList childNames(const QByteArray &xml)
    {
        QDomDocument dom;
        QString why;
        if (!office::parseXml(xml, &dom, &why)) return {QStringLiteral("unreadable: ") + why};
        QStringList out;
        for (const QDomElement &c : office::children(dom.documentElement())) out << c.localName();
        return out;
    }
    // Whether names come in the order of the schema's sequence (each at or after the one before).
    static bool inSequence(const QStringList &names, const QStringList &sequence)
    {
        int at = 0;
        for (const QString &n : names) {
            const int i = int(sequence.indexOf(n));
            if (i < at) return false;
            at = i;
        }
        return true;
    }

private Q_SLOTS:
    // The arc-based presets, with adjustments of their own, are saved as their presets and opened as the same presets, with
    // the same places and adjustments (an arc is its curve, named for it, and its sector).
    void arcPresetsSaveAndOpenAsThemselves()
    {
        const QStringList names = {QStringLiteral("arc"), QStringLiteral("chord"), QStringLiteral("pie"), QStringLiteral("blockArc")};
        const QVector<QVector<double>> adj = {{0.25, 0.5}, {0.0625, 0.25}, {0.25, 0.5}, {0.25, 0.75, 0.1}};
        auto d = deck::newPresentation();
        for (int i = 0; i < names.size(); ++i) {
            auto s = std::make_shared<jp::ShapeItem>();
            s->rect = QRectF(20 + 150 * i, 30, 136.6, 90);
            s->shape = names[i];
            s->adj = adj[i];
            s->fill = jp::Fill::solid(jp::ColorRef::rgb(QColor(0x20, 0x40, 0x80)));
            s->stroke = jp::Stroke::line(jp::ColorRef::rgb(QColor(0x80, 0x40, 0x20)), 1.5);
            d->pages[0]->items.push_back(s);
        }
        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join('\n')));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        // Every preset is found by its name, with its place and its adjustments.
        std::function<const jp::ShapeItem *(const jp::ItemPtr &, const QString &)> find = [&](const jp::ItemPtr &it, const QString &name) -> const jp::ShapeItem * {
            if (it->type() == jp::ItemType::Shape) return static_cast<const jp::ShapeItem *>(it.get())->shape == name ? static_cast<const jp::ShapeItem *>(it.get()) : nullptr;
            if (it->type() == jp::ItemType::Group)
                for (const jp::ItemPtr &c : static_cast<const jp::GroupItem *>(it.get())->children)
                    if (const jp::ShapeItem *s = find(c, name)) return s;
            return nullptr;
        };
        for (int i = 0; i < names.size(); ++i) {
            const jp::ShapeItem *s = nullptr;
            for (const jp::ItemPtr &it : back->pages[0]->items)
                if (!s) s = find(it, names[i]);
            QVERIFY2(s, qPrintable(names[i]));
            QVERIFY2(qAbs(s->rect.width() - 136.6) < 0.01 && qAbs(s->rect.height() - 90) < 0.01, qPrintable(names[i]));
            QCOMPARE(int(s->adj.size()), int(adj[i].size()));
            for (int k = 0; k < adj[i].size(); ++k) QVERIFY2(qAbs(s->adj[k] - adj[i][k]) < 1e-6, qPrintable(names[i]));
        }
    }

    // The header and footer of notes pages and handouts are the hf element of the notes master and of the handout master, with their text in the master's own places; they come back.
    void printHeaderFooterIsKeptInTheNotesMasterAndTheHandoutMaster()
    {
        auto d = deck::newPresentation();
        deck::PrintHeaderFooter notes, handouts;
        notes.header = true;
        notes.headerText = QStringLiteral("Notes header");
        notes.footer = true;
        notes.footerText = QStringLiteral("Notes footer");
        notes.pageNumber = false;
        handouts.date = true;
        handouts.dateText = QStringLiteral("3 March");
        handouts.footer = true;
        handouts.footerText = QStringLiteral("Handout footer");
        deck::setPrintHeaderFooter(*d, deck::PrintedPages::Notes, notes);
        deck::setPrintHeaderFooter(*d, deck::PrintedPages::Handouts, handouts);
        QString err;
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QString why;
        QVERIFY2(unpack(bytes, &e, &why), qPrintable(why));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        const QString notesXml = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")));
        QVERIFY2(notesXml.contains(QLatin1String("<p:hf")) && notesXml.contains(QLatin1String("dt=\"0\"")) && notesXml.contains(QLatin1String("sldNum=\"0\"")), qPrintable(notesXml));
        QVERIFY(notesXml.contains(QLatin1String("Notes header")) && notesXml.contains(QLatin1String("Notes footer")));
        QCOMPARE(e.pkg.relationshipsOfType(QStringLiteral("/ppt/presentation.xml"), QStringLiteral("/handoutMaster")).size(), 1);
        const QString handoutXml = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/handoutMasters/handoutMaster1.xml")));
        QVERIFY2(handoutXml.contains(QLatin1String("<p:hf")) && handoutXml.contains(QLatin1String("hdr=\"0\"")) && handoutXml.contains(QLatin1String("3 March")) && handoutXml.contains(QLatin1String("Handout footer")), qPrintable(handoutXml));
        QVERIFY(part(e, QStringLiteral("/ppt/presentation.xml")).contains(QStringLiteral("<p:handoutMasterIdLst>")));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY(deck::hasPrintHeaderFooter(*back, deck::PrintedPages::Notes));
        QVERIFY(deck::printHeaderFooter(*back, deck::PrintedPages::Notes) == notes);
        QVERIFY(deck::printHeaderFooter(*back, deck::PrintedPages::Handouts) == handouts);
        // A presentation that never chose has no handout master, and none is made up for it on reading.
        auto plain = deck::newPresentation();
        Exported p;
        QVERIFY(unpack(deck::exportPresentation(*plain, &err), &p, &why));
        QVERIFY(!p.zip.contains(QStringLiteral("ppt/handoutMasters/handoutMaster1.xml")));
        QVERIFY(!QString::fromUtf8(p.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml"))).contains(QLatin1String("<p:hf")));
        auto plainBack = deck::importPresentation(deck::exportPresentation(*plain, &err), &err);
        QVERIFY(plainBack && !deck::hasPrintHeaderFooter(*plainBack, deck::PrintedPages::Notes) && !deck::hasPrintHeaderFooter(*plainBack, deck::PrintedPages::Handouts));
    }

    // The words typed in the header, footer, and date places of a notes master are kept whether or not it has the hf element that says which are printed; a save adds no hf element, and
    // the date stays a field when it was one.
    void theWordsTypedInTheNotesMasterAreKept_data()
    {
        QTest::addColumn<QString>("hf");
        QTest::newRow("no hf element") << QString();
        QTest::newRow("an hf element") << QStringLiteral("<p:hf hdr=\"0\" ftr=\"1\" dt=\"1\" sldNum=\"0\"/>");
    }
    void theWordsTypedInTheNotesMasterAreKept()
    {
        QFETCH(QString, hf);
        const QString notesPart = QStringLiteral("ppt/notesMasters/notesMaster1.xml");
        const QStringList words{QStringLiteral("Header words"), QStringLiteral("Footer & words"), QStringLiteral("March 3, 2020")};
        QString err;
        Exported e;
        const QByteArray plain = deck::exportPresentation(*deck::newPresentation(), &err);
        QVERIFY2(unpack(plain, &e, &err), qPrintable(err));
        QMap<QString, QByteArray> parts = e.zip;
        QString xml = QString::fromUtf8(parts.value(notesPart));
        QVERIFY(!xml.contains(QLatin1String("<p:hf")));
        const char *const places[] = {"type=\"hdr\"", "type=\"ftr\"", "type=\"dt\""};
        for (int i = 0; i < 3; ++i) {
            const int from = int(xml.indexOf(QLatin1String("<a:p>"), xml.indexOf(QLatin1String(places[i])))), to = int(xml.indexOf(QLatin1String("</a:p>"), from)) + 6;
            QVERIFY(xml.contains(QLatin1String(places[i])) && from > 0 && to > from);
            xml.replace(from, to - from, QStringLiteral("<a:p><a:r><a:rPr lang=\"en-US\"/><a:t>%1</a:t></a:r></a:p>").arg(words[i].toHtmlEscaped()));
        }
        const int map = int(xml.indexOf(QLatin1String("<p:notesStyle>")));
        QVERIFY(map > 0);
        xml.insert(map, hf);
        parts[notesPart] = xml.toUtf8();
        ZipWriter zip;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) zip.add(it.key(), it.value());
        QByteArray file = zip.finish();
        // opened and saved, twice
        for (int turn = 0; turn < 2; ++turn) {
            auto d = deck::importPresentation(file, &err);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(deck::hasPrintHeaderFooter(*d, deck::PrintedPages::Notes), !hf.isEmpty());
            const deck::PrintHeaderFooter shown = deck::printHeaderFooter(*d, deck::PrintedPages::Notes);
            QCOMPARE((QStringList{shown.headerText, shown.footerText, shown.dateText}), words);
            QCOMPARE(shown.footer, !hf.isEmpty());   // (with no hf element nothing more is printed than before)
            QCOMPARE(shown.date, !hf.isEmpty());
            QVERIFY(!shown.header);
            file = deck::exportPresentation(*d, &err);
            Exported saved;
            QVERIFY2(unpack(file, &saved, &err), qPrintable(err));
            const QString now = QString::fromUtf8(saved.zip.value(notesPart));
            for (const QString &w : words) QVERIFY2(now.contains(QLatin1String("<a:t>") + w.toHtmlEscaped() + QLatin1String("</a:t>")), qPrintable(w));
            QVERIFY(!now.contains(QLatin1String("datetimeFigureOut")));
            QCOMPARE(now.contains(QLatin1String("<p:hf")), !hf.isEmpty());
        }
        // One turned on later has its words, and the others keep theirs.
        auto d = deck::importPresentation(file, &err);
        QVERIFY2(d, qPrintable(err));
        deck::PrintHeaderFooter choice = deck::printHeaderFooter(*d, deck::PrintedPages::Notes);
        choice.header = true;
        deck::setPrintHeaderFooter(*d, deck::PrintedPages::Notes, choice);
        auto back = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY(deck::printHeaderFooter(*back, deck::PrintedPages::Notes) == choice);
        // A date that updates stays one.
        auto field = deck::importPresentation(plain, &err);
        QVERIFY2(field, qPrintable(err));
        Exported again;
        QVERIFY(unpack(deck::exportPresentation(*field, &err), &again, &err));
        QVERIFY(again.zip.value(notesPart).contains("datetimeFigureOut"));
    }

    // A presentation whose notes master was changed by hand: a header of two lines, one bold with a space of its own between two runs, no date place, a text box, a picture, a gradient
    // behind the page, a shape another program alone knows, larger notes text, and a theme of its own that has a picture of its own.
    static QByteArray withAChangedNotesMaster(QByteArray *master, QByteArray *theme, QByteArray *png, QString *err)
    {
        Exported e;
        if (!unpack(deck::exportPresentation(*deck::newPresentation(), err), &e, err)) return {};
        const QString name = QStringLiteral("ppt/notesMasters/notesMaster1.xml"), rels = QStringLiteral("ppt/notesMasters/_rels/notesMaster1.xml.rels");
        const QString themeName = relationshipTargets(e, QLatin1Char('/') + name, QStringLiteral("/theme")).value(0).mid(1);
        QMap<QString, QByteArray> parts = e.zip;
        QString xml = QString::fromUtf8(parts.value(name));
        const int from = int(xml.indexOf(QLatin1String("<a:p>"), xml.indexOf(QLatin1String("type=\"hdr\"")))), to = int(xml.indexOf(QLatin1String("</a:p>"), from)) + 6;
        xml.replace(from, to - from, QStringLiteral("<a:p><a:r><a:rPr lang=\"en-US\" b=\"1\"/><a:t>First</a:t></a:r><a:r><a:rPr lang=\"en-US\"/><a:t> </a:t></a:r><a:r><a:rPr lang=\"en-US\"/><a:t>line</a:t></a:r></a:p>"
                                                    "<a:p><a:r><a:rPr lang=\"en-US\"/><a:t>Second line</a:t></a:r></a:p>"));
        const int date = int(xml.lastIndexOf(QLatin1String("<p:sp>"), xml.indexOf(QLatin1String("type=\"dt\"")))), dateEnd = int(xml.indexOf(QLatin1String("</p:sp>"), date)) + 7;
        xml.remove(date, dateEnd - date);
        xml.replace(QRegularExpression(QStringLiteral("<p:bg>.*</p:bg>")), QStringLiteral("<p:bg><p:bgPr><a:gradFill><a:gsLst><a:gs pos=\"0\"><a:srgbClr val=\"FFEEDD\"/></a:gs><a:gs pos=\"100000\"><a:srgbClr val=\"DDEEFF\"/></a:gs></a:gsLst>"
                                                                                          "<a:lin ang=\"5400000\" scaled=\"0\"/></a:gradFill><a:effectLst/></p:bgPr></p:bg>"));
        const QString box = QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"%1\" name=\"%2\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x=\"100\" y=\"100\"/><a:ext cx=\"500000\" cy=\"500000\"/></a:xfrm>"
                                           "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang=\"en-US\"/><a:t>%2</a:t></a:r></a:p></p:txBody></p:sp>");
        xml.replace(QStringLiteral("</p:spTree>"), box.arg(90).arg(QStringLiteral("OurOwnBox"))
            + QStringLiteral("<p:pic><p:nvPicPr><p:cNvPr id=\"91\" name=\"OurPicture\"/><p:cNvPicPr/><p:nvPr/></p:nvPicPr><p:blipFill><a:blip r:embed=\"rId9\"/><a:stretch><a:fillRect/></a:stretch></p:blipFill>"
                             "<p:spPr><a:xfrm><a:off x=\"200\" y=\"200\"/><a:ext cx=\"300000\" cy=\"300000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></p:spPr></p:pic>"
                             "<mc:AlternateContent><mc:Choice Requires=\"x\">") + box.arg(92).arg(QStringLiteral("ChoiceShape")) + QStringLiteral("</mc:Choice></mc:AlternateContent></p:spTree>"));
        xml.replace(QStringLiteral("<p:notesMaster "), QStringLiteral("<p:notesMaster xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" xmlns:x=\"urn:example:unknown\" mc:Ignorable=\"x\" "));
        xml.replace(QStringLiteral("<a:defRPr sz=\"1200\" kern=\"1200\">"), QStringLiteral("<a:defRPr sz=\"1700\" kern=\"1200\">"));
        parts[name] = xml.toUtf8();
        QImage picture(3, 2, QImage::Format_RGB32);
        picture.fill(QColor(12, 200, 99));
        QBuffer buffer(png);
        buffer.open(QIODevice::WriteOnly);
        picture.save(&buffer, "PNG");
        parts[themeName].replace("</a:theme>", "<!--NOTES-OWN-THEME--></a:theme>");
        const QByteArray image = "<Relationship Id=\"rId9\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"../media/notesmasterpic.png\"/></Relationships>";
        parts[rels].replace("</Relationships>", image);
        parts[QStringLiteral("ppt/theme/_rels/") + themeName.section(QLatin1Char('/'), -1) + QStringLiteral(".rels")] =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">" + image;
        parts[QStringLiteral("ppt/media/notesmasterpic.png")] = *png;
        QByteArray &types = parts[QStringLiteral("[Content_Types].xml")];
        if (!types.contains("Extension=\"png\"")) types.replace("</Types>", "<Default Extension=\"png\" ContentType=\"image/png\"/></Types>");
        *master = parts.value(name);
        *theme = parts.value(themeName);
        ZipWriter zip;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) zip.add(it.key(), it.value(), true);
        return zip.finish();
    }

    // The text between a place's type and the end of its shape, in a master.
    static QString placeXml(const QString &master, const char *type)
    {
        const qsizetype at = master.indexOf(QStringLiteral("type=\"%1\"").arg(QLatin1String(type)));
        return at < 0 ? QString() : master.mid(at, master.indexOf(QLatin1String("</p:sp>"), at) - at);
    }

    // A notes master the file had is kept as it was, with its theme and pictures, and a change made here changes only that in it.
    void aNotesMasterOfTheFileIsKeptAndOnlyWhatWasChangedChanges()
    {
        QString err, why;
        QByteArray master, theme, png;
        const QByteArray file = withAChangedNotesMaster(&master, &theme, &png, &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        const QString part = QStringLiteral("/ppt/notesMasters/notesMaster1.xml");
        auto opened = [&] { return deck::importPresentation(file, &err); };
        // Saves, and says what the notes master is then; every link must lead to a part, and the theme and pictures must be the file's own.
        auto saved = [&](const Document &d) {
            Exported e;
            why.clear();
            if (!unpack(deck::exportPresentation(d, &err), &e, &why)) return QString();
            why = packageProblem(e);
            const QString themePart = relationshipTargets(e, part, QStringLiteral("/theme")).value(0);
            if (why.isEmpty() && e.zip.value(themePart.mid(1)) != theme) why = QStringLiteral("the theme is not the file's");
            for (const QString &from : {part, themePart})
                if (why.isEmpty() && e.zip.value(relationshipTargets(e, from, QStringLiteral("/image")).value(0).mid(1)) != png) why = QStringLiteral("no picture of ") + from;
            const QString xml = QString::fromUtf8(e.zip.value(part.mid(1)));
            for (const char *kept : {"OurOwnBox", "OurPicture", "ChoiceShape", "xmlns:x=\"urn:example:unknown\"", "sz=\"1700\"", "<a:t> </a:t>", "Second line"})
                if (why.isEmpty() && !xml.contains(QLatin1String(kept))) why = QStringLiteral("lost: ") + QLatin1String(kept);
            return xml;
        };

        // Nothing changed: the same bytes.
        auto d = opened();
        QVERIFY2(d, qPrintable(err));
        QString out = saved(*d);
        QVERIFY2(why.isEmpty(), qPrintable(why));
        QCOMPARE(out, QString::fromUtf8(master));

        // A footer typed and turned on: the header keeps its two lines and its bold.
        deck::PrintHeaderFooter hf = deck::printHeaderFooter(*d, deck::PrintedPages::Notes);
        hf.footer = true;
        hf.footerText = QStringLiteral("New footer");
        deck::setPrintHeaderFooter(*d, deck::PrintedPages::Notes, hf);
        out = saved(*d);
        QVERIFY2(why.isEmpty(), qPrintable(why));
        QVERIFY(placeXml(out, "ftr").contains(QLatin1String("New footer")));
        QVERIFY2(placeXml(out, "hdr").contains(QLatin1String("b=\"1\"")) && placeXml(out, "hdr").count(QRegularExpression(QStringLiteral("<a:p[ >]"))) == 2, qPrintable(placeXml(out, "hdr")));
        QVERIFY(out.contains(QRegularExpression(QStringLiteral("<p:hf[^>]*ftr=\"1\""))) && out.contains(QLatin1String("gradFill")));
        QVERIFY(!out.contains(QLatin1String("type=\"dt\"")));   // (a place the file has not is not made when nothing asks for it)

        // The date turned on, which this master has no place for: it gets one.
        hf.date = true;
        hf.dateText = QStringLiteral("March 3, 2020");
        deck::setPrintHeaderFooter(*d, deck::PrintedPages::Notes, hf);
        out = saved(*d);
        QVERIFY2(why.isEmpty(), qPrintable(why));
        QVERIFY(placeXml(out, "dt").contains(QLatin1String("March 3, 2020")));
        QStringList ids;
        static const QRegularExpression shapeId(QStringLiteral("<p:cNvPr[^>]* id=\"(\\d+)\"|<p:cNvPr id=\"(\\d+)\""));
        for (auto it = shapeId.globalMatch(out); it.hasNext();) {
            const auto m = it.next();
            ids << (m.captured(1).isEmpty() ? m.captured(2) : m.captured(1));
        }
        QCOMPARE(QSet<QString>(ids.cbegin(), ids.cend()).size(), ids.size());
        auto back = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
        QVERIFY(back && deck::printHeaderFooter(*back, deck::PrintedPages::Notes) == hf);

        // The header typed new: it keeps the look the first words had.
        hf.headerText = QStringLiteral("Other header");
        deck::setPrintHeaderFooter(*d, deck::PrintedPages::Notes, hf);
        Exported typed;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &typed, &why), qPrintable(why));
        const QString header = placeXml(QString::fromUtf8(typed.zip.value(part.mid(1))), "hdr");
        QVERIFY2(header.contains(QLatin1String("Other header")) && !header.contains(QLatin1String("Second line")) && header.contains(QLatin1String("b=\"1\"")), qPrintable(header));

        // The background colored: the rest stays.
        d = opened();
        deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        m.background = QColor(0x11, 0x22, 0x33);
        deck::setNotesMaster(*d, m);
        out = saved(*d);
        QVERIFY2(why.isEmpty(), qPrintable(why));
        QVERIFY(out.contains(QLatin1String("112233")) && !out.contains(QLatin1String("gradFill")));

        // Reset: the standard's master again, with the words typed in it.
        deck::clearNotesMaster(*d);
        Exported reset;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &reset, &why), qPrintable(why));
        QVERIFY2(packageProblem(reset).isEmpty(), qPrintable(packageProblem(reset)));
        out = QString::fromUtf8(reset.zip.value(part.mid(1)));
        QVERIFY(!out.contains(QLatin1String("OurOwnBox")) && out.contains(QLatin1String("Second line")));
    }

    static QVector<deck::NotesLevel> threeNoteLevels()
    {
        deck::NotesLevel a, b, c;
        a.size = 18;
        a.family = QStringLiteral("Georgia");
        a.color = QColor(0x12, 0x34, 0x56);
        b.size = 14;
        b.indent = 40;
        c.color = QColor(0x65, 0x43, 0x21);
        c.indent = 90;
        return {a, b, c};
    }

    // The text styles of the notes master (size, font, color, and indent of each level) are saved in the notes style of the notes master and read back.
    void theNotesMasterTextStylesOfThreeLevelsSurviveASave()
    {
        auto d = deck::newPresentation();
        deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        m.levels = threeNoteLevels();
        deck::setNotesMaster(*d, m);
        QString err, why;
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &why), qPrintable(why));
        const QString xml = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")));
        QVERIFY2(xml.contains(QLatin1String("sz=\"1800\"")) && xml.contains(QLatin1String("typeface=\"Georgia\"")) && xml.contains(QLatin1String("123456")), qPrintable(xml));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY(deck::hasNotesMaster(*back));
        QVERIFY(deck::notesMasterOf(*back, QSizeF(540, 720)).levels == threeNoteLevels());
        // Saved again with nothing changed, they are as they were; then changed, the new ones are written.
        const QByteArray again = deck::exportPresentation(*back, &err);
        auto twice = deck::importPresentation(again, &err);
        QVERIFY2(twice, qPrintable(err));
        QVERIFY(deck::notesMasterOf(*twice, QSizeF(540, 720)).levels == threeNoteLevels());
        deck::NotesMaster changed = deck::notesMasterOf(*back, QSizeF(540, 720));
        changed.levels[1].size = 20;
        deck::setNotesMaster(*back, changed);
        auto third = deck::importPresentation(deck::exportPresentation(*back, &err), &err);
        QVERIFY2(third, qPrintable(err));
        QCOMPARE(deck::notesMasterOf(*third, QSizeF(540, 720)).levels[1].size, 20.0);
        QCOMPARE(deck::notesMasterOf(*third, QSizeF(540, 720)).levels[0].family, QStringLiteral("Georgia"));
    }

    // A presentation with no text styles on its notes master writes the standard's notes style, and reads back with no notes master of its own.
    void aPresentationWithoutNotesMasterTextStylesWritesTheStandardOnes()
    {
        auto d = deck::newPresentation();
        QString err, why;
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        Exported e;
        QVERIFY2(unpack(bytes, &e, &why), qPrintable(why));
        const QString xml = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")));
        // (the notes style as it was written before levels were held, typed out here)
        QString standard = QStringLiteral("<p:notesStyle>");
        for (int i = 0; i < 9; ++i)
            standard += QStringLiteral("<a:lvl%1pPr marL=\"%2\" algn=\"l\" defTabSz=\"914400\" rtl=\"0\" eaLnBrk=\"1\" latinLnBrk=\"0\" hangingPunct=\"1\"><a:defRPr sz=\"1200\" kern=\"1200\">"
                                       "<a:solidFill><a:schemeClr val=\"tx1\"/></a:solidFill><a:latin typeface=\"+mn-lt\"/><a:ea typeface=\"+mn-ea\"/><a:cs typeface=\"+mn-cs\"/></a:defRPr></a:lvl%1pPr>")
                            .arg(i + 1).arg(457200 * i);
        standard += QStringLiteral("</p:notesStyle>");
        const int from = int(xml.indexOf(QLatin1String("<p:notesStyle>"))), to = int(xml.indexOf(QLatin1String("</p:notesStyle>"))) + 15;
        QVERIFY(from > 0 && to > from);
        QCOMPARE(xml.mid(from, to - from), standard);
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY(!deck::hasNotesMaster(*back));
    }

    static QTextDocument *noteWithTwoLevels(jp::Document &d, const QString &first, const QString &second)
    {
        auto &page = *d.pages[0];
        if (page.notesStoryId.isEmpty()) page.notesStoryId = d.createStory();
        QTextDocument *story = d.storyDoc(page.notesStoryId);
        story->clear();
        QTextCursor c(story);
        c.insertText(first);
        c.insertBlock();
        QTextBlockFormat bf;
        bf.setProperty(jp::tp::ListLevel, 1);
        c.setBlockFormat(bf);
        c.insertText(second);
        return story;
    }

    // A notes style as another program writes it: on every level a bullet, spacing, alignment, a language, a scheme color with a tint, and a theme font.
    static QByteArray richNotesStyle(bool extras)
    {
        QByteArray out = "<p:notesStyle>";
        for (int i = 0; i < 9; ++i) {
            const QByteArray n = QByteArray::number(i + 1);
            out += "<a:lvl" + n + "pPr marL=\"" + QByteArray::number(100000 + 50000 * i) + "\" algn=\"ctr\" defTabSz=\"914400\"><a:lnSpc><a:spcPct val=\"110000\"/></a:lnSpc><a:spcBef><a:spcPts val=\"600\"/></a:spcBef>"
                   "<a:buClr><a:schemeClr val=\"accent2\"/></a:buClr><a:buFont typeface=\"Arial\"/><a:buChar char=\"-\"/><a:defRPr sz=\"" + QByteArray::number(1000 + 100 * i) + "\" lang=\"de-DE\" kern=\"1200\">"
                   "<a:solidFill><a:schemeClr val=\"accent1\"><a:tint val=\"75000\"/></a:schemeClr></a:solidFill><a:latin typeface=\"+mj-lt\"/><a:ea typeface=\"+mj-ea\"/><a:cs typeface=\"+mj-cs\"/></a:defRPr></a:lvl" + n + "pPr>";
        }
        if (extras) out += "<a:lvl10pPr marL=\"123456\"><a:defRPr sz=\"900\"/></a:lvl10pPr>";
        return out + "</p:notesStyle>";
    }
    static QStringList flattened(const QDomElement &e, const QString &path = QString())
    {
        QStringList out;
        const QString here = path + QLatin1Char('/') + e.localName();
        QStringList attrs;
        for (int i = 0; i < e.attributes().size(); ++i) attrs << e.attributes().item(i).nodeName() + QLatin1Char('=') + e.attributes().item(i).nodeValue();
        attrs.sort();
        out << here + QLatin1Char('@') + attrs.join(QLatin1Char(' '));
        int n = 0;
        for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) out << flattened(c, here + QLatin1Char('[') + QString::number(n++) + QLatin1Char(']'));
        return out;
    }
    // A presentation file whose notes master has `style` for its notes style.
    static QByteArray fileWithNotesStyle(const QByteArray &style, QString *err, const QByteArray &base = QByteArray())
    {
        const QByteArray plain = base.isEmpty() ? deck::exportPresentation(*deck::newPresentation(), err) : base;
        return withPart(plain, QStringLiteral("ppt/notesMasters/notesMaster1.xml"), [&](const QByteArray &xml) {
            const int from = int(xml.indexOf("<p:notesStyle>")), to = int(xml.indexOf("</p:notesStyle>")) + 15;
            return xml.left(from) + style + xml.mid(to);
        });
    }
    // The notes master a file is saved with after `edit` has changed the notes master it opened with, as the list of its elements and attributes.
    static QStringList savedNotesMaster(const QByteArray &file, const std::function<void(deck::NotesMaster *)> &edit, QString *err, QVector<deck::NotesLevel> *levels = nullptr)
    {
        auto d = deck::importPresentation(file, err);
        if (!d) return {};
        if (levels) *levels = deck::notesMasterOf(*d, QSizeF(540, 720)).levels;
        deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        if (edit) edit(&m);
        deck::setNotesMaster(*d, m);
        Exported e;
        QString why;
        if (!unpack(deck::exportPresentation(*d, err), &e, &why)) return {};
        QDomDocument dom;
        office::parseXml(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")), &dom, &why);
        return flattened(dom.documentElement());
    }

    // Changing one thing about one level changes only that in the file's own notes style: the bullets, spacing, alignment, language, scheme colors, and theme fonts of every level stay.
    void changingOneLevelsSizeChangesOnlyItInTheFilesNotesStyle()
    {
        QString err;
        const QByteArray file = fileWithNotesStyle(richNotesStyle(false), &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        const QStringList same = savedNotesMaster(file, nullptr, &err);
        QVERIFY2(!same.isEmpty(), qPrintable(err));
        QVERIFY(same.join(QLatin1Char('\n')).contains(QLatin1String("buChar")));
        QVector<deck::NotesLevel> levels;
        const QStringList edited = savedNotesMaster(file, [](deck::NotesMaster *m) { m->levels[1].size = 20; }, &err, &levels);
        QVERIFY2(levels.size() == 9 && levels[1].size == 11, qPrintable(err));
        QStringList want = same;
        int changes = 0;
        for (QString &line : want)
            if (line.contains(QLatin1String("/lvl2pPr")) && line.contains(QLatin1String("sz=1100"))) {
                line.replace(QLatin1String("sz=1100"), QLatin1String("sz=2000"));
                ++changes;
            }
        QCOMPARE(changes, 1);
        QCOMPARE(edited, want);
    }

    // The bullet of a level is read from the file's notes style, and set or taken off in place: only that level's bullet elements change, all else of the file's style stays.
    void aLevelsBulletIsChangedInPlaceInTheFilesNotesStyle()
    {
        QString err;
        const QByteArray file = fileWithNotesStyle(richNotesStyle(false), &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        const QStringList same = savedNotesMaster(file, nullptr, &err);
        QVector<deck::NotesLevel> levels;
        const QStringList newBullet = savedNotesMaster(file, [](deck::NotesMaster *m) { m->levels[1].bullet = QString::fromUtf8("\u2022"); }, &err, &levels);
        QVERIFY2(levels.size() == 9 && levels[1].bullet == QLatin1String("-") && levels[8].bullet == QLatin1String("-"), qPrintable(err));
        QStringList want = same;
        int changes = 0;
        for (QString &line : want)
            if (line.contains(QLatin1String("/lvl2pPr")) && line.contains(QLatin1String("/buChar@char=-"))) {
                line.replace(QLatin1String("char=-"), QStringLiteral("char=\u2022"));
                ++changes;
            }
        QCOMPARE(changes, 1);
        QCOMPARE(newBullet, want);
        // taken off: the character's element goes and one that says none stands in its place
        const QStringList none = savedNotesMaster(file, [](deck::NotesMaster *m) { m->levels[1].bullet.clear(); }, &err);
        want = same;
        changes = 0;
        for (QString &line : want)
            if (line.contains(QLatin1String("/lvl2pPr")) && line.contains(QLatin1String("/buChar@char=-"))) {
                line.replace(QLatin1String("buChar@char=-"), QStringLiteral("buNone@"));
                ++changes;
            }
        QCOMPARE(changes, 1);
        QCOMPARE(none, want);
    }

    // A file whose notes style has no bullet gets one on a level, in place: nothing outside that level changes, and it is read back.
    void aBulletIsAddedToALevelOfAFileWithNoneAndReadBack()
    {
        QString err;
        const QByteArray file = deck::exportPresentation(*deck::newPresentation(), &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        const QStringList same = savedNotesMaster(file, [](deck::NotesMaster *m) { m->levels.resize(3); m->levels[0].size = 20; }, &err);
        QVERIFY2(!same.isEmpty(), qPrintable(err));
        const QStringList edited = savedNotesMaster(file, [](deck::NotesMaster *m) { m->levels.resize(3); m->levels[0].size = 20; m->levels[2].bullet = QString::fromUtf8("\u25E6"); }, &err);
        QVERIFY2(edited.join(QLatin1Char('\n')).contains(QStringLiteral("/buChar@char=\u25E6")), qPrintable(edited.join(QLatin1Char('\n'))));
        QCOMPARE(edited.filter(QLatin1String("buChar")).size(), 1);
        for (const QString &line : edited)
            if (!same.contains(line)) QVERIFY2(line.contains(QLatin1String("/lvl3pPr")), qPrintable(line));
        for (const QString &line : same)
            if (!edited.contains(line)) QVERIFY2(line.contains(QLatin1String("/lvl3pPr")), qPrintable(line));
        // and through a whole save of a presentation that has it from the start, then changed once more
        auto d = deck::newPresentation();
        deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        m.levels.resize(2);
        m.levels[1].bullet = QString::fromUtf8("\u25A0");
        deck::setNotesMaster(*d, m);
        auto back = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(deck::notesMasterOf(*back, QSizeF(540, 720)).levels.value(1).bullet, QString::fromUtf8("\u25A0"));
        m = deck::notesMasterOf(*back, QSizeF(540, 720));
        m.levels[1].bullet = QString::fromUtf8("\u2713");
        deck::setNotesMaster(*back, m);
        auto third = deck::importPresentation(deck::exportPresentation(*back, &err), &err);
        QVERIFY2(third, qPrintable(err));
        QCOMPARE(deck::notesMasterOf(*third, QSizeF(540, 720)).levels.value(1).bullet, QString::fromUtf8("\u2713"));
    }

    // A change of a level's bullet reaches the notes that had the old one (a note read from a file too); a numbered paragraph and a level the change is not for stay.
    void aChangedLevelBulletReachesTheNotesThatHadTheOldOne()
    {
        QString err;
        auto made = deck::newPresentation();
        noteWithTwoLevels(*made, QStringLiteral("top"), QStringLiteral("below"));
        QByteArray file = fileWithNotesStyle(richNotesStyle(false), &err, deck::exportPresentation(*made, &err));
        auto d = deck::importPresentation(file, &err);
        QVERIFY2(d, qPrintable(err));
        QTextDocument *story = d->storyDoc(d->pages[0]->notesStoryId);
        QVERIFY(story && story->blockCount() == 2);
        auto bulletOfBlock = [&](int n) { return story->findBlockByNumber(n).textList() ? deck::bulletCharOf(story->findBlockByNumber(n).textList()->format()) : QString(); };
        const deck::NotesMaster was = deck::notesMasterOf(*d, QSizeF(540, 720));
        QCOMPARE(was.levels.value(0).bullet, QStringLiteral("-"));
        deck::NotesMaster now = was;
        now.levels[0].bullet = QString::fromUtf8("\u2022");
        QVERIFY(deck::carryNotesStyles(*d, was, now));
        QCOMPARE(bulletOfBlock(0), QString::fromUtf8("\u2022"));
        QCOMPARE(bulletOfBlock(1), QStringLiteral("-"));   // (level 2 was not changed)
        const deck::NotesMaster after = now;
        now.levels[0].bullet.clear();
        QVERIFY(deck::carryNotesStyles(*d, after, now));
        QVERIFY(!story->findBlockByNumber(0).textList());
    }

    // A level's bullet set to a character of a symbol font keeps both the character and the font through a save and open: written as a new notes style and in place in a file's own, and a plain
    // bullet after it takes the font off again.
    void aLevelsSymbolFontBulletKeepsItsCharacterAndFontThroughSaveAndOpen()
    {
        QString err;
        const QString star = QString(QChar(0x00FC)), arrow = QString(QChar(0x00E8));
        auto d = deck::newPresentation();
        deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        m.levels.resize(2);
        m.levels[1].bullet = star;
        m.levels[1].bulletFont = QStringLiteral("Wingdings");
        deck::setNotesMaster(*d, m);
        const QByteArray first = deck::exportPresentation(*d, &err);
        auto back = deck::importPresentation(first, &err);
        QVERIFY2(back, qPrintable(err));
        deck::NotesLevel got = deck::notesMasterOf(*back, QSizeF(540, 720)).levels.value(1);
        QCOMPARE(got.bullet, star);
        QCOMPARE(got.bulletFont, QStringLiteral("Wingdings"));
        // in place, in the file that has it: another symbol font, then a plain bullet
        d = deck::importPresentation(first, &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(deck::notesMasterOf(*d, QSizeF(540, 720)).levels.value(1).bulletFont, QStringLiteral("Wingdings"));
        m = deck::notesMasterOf(*d, QSizeF(540, 720));
        m.levels[1].bullet = arrow;
        m.levels[1].bulletFont = QStringLiteral("Wingdings 3");
        deck::setNotesMaster(*d, m);
        const QByteArray second = deck::exportPresentation(*d, &err);
        Exported e;
        QString why;
        QVERIFY2(unpack(second, &e, &why), qPrintable(why));
        const QByteArray master = e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml"));
        QVERIFY2(master.contains("typeface=\"Wingdings 3\"") && master.contains("charset=\"2\"") && !master.contains("typeface=\"Wingdings\""), master.mid(master.indexOf("lvl2pPr"), 500).constData());
        back = deck::importPresentation(second, &err);
        QVERIFY2(back, qPrintable(err));
        got = deck::notesMasterOf(*back, QSizeF(540, 720)).levels.value(1);
        QCOMPARE(got.bullet, arrow);
        QCOMPARE(got.bulletFont, QStringLiteral("Wingdings 3"));
        m = deck::notesMasterOf(*back, QSizeF(540, 720));
        m.levels[1].bullet = QString::fromUtf8("\u2022");
        m.levels[1].bulletFont.clear();
        deck::setNotesMaster(*back, m);
        auto plain = deck::importPresentation(deck::exportPresentation(*back, &err), &err);
        QVERIFY2(plain, qPrintable(err));
        got = deck::notesMasterOf(*plain, QSizeF(540, 720)).levels.value(1);
        QCOMPARE(got.bullet, QString::fromUtf8("\u2022"));
        QVERIFY(got.bulletFont.isEmpty());
        // a file's own style with a symbol font bullet is read with its font
        const QByteArray wing = fileWithNotesStyle(richNotesStyle(false).replace("<a:buFont typeface=\"Arial\"/><a:buChar char=\"-\"/>", "<a:buFont typeface=\"Wingdings\" pitchFamily=\"2\" charset=\"2\"/><a:buChar char=\"&#252;\"/>"), &err);
        auto read = deck::importPresentation(wing, &err);
        QVERIFY2(read, qPrintable(err));
        got = deck::notesMasterOf(*read, QSizeF(540, 720)).levels.value(2);
        QCOMPARE(got.bullet, star);
        QCOMPARE(got.bulletFont, QStringLiteral("Wingdings"));
    }

    // A level that has its bullet font follow the text (or has no bullet, or a numbered one) and is given a symbol bullet is saved with one bullet font and one bullet, in the schema's order, and
    // reads back the same.
    void aSymbolBulletOnALevelWithABulletFontFollowingTheTextIsSavedWithOneOfEach_data()
    {
        QTest::addColumn<QByteArray>("mark");
        QTest::newRow("a character") << QByteArray("<a:buChar char=\"-\"/>");
        QTest::newRow("no bullet") << QByteArray("<a:buNone/>");
        QTest::newRow("numbers") << QByteArray("<a:buAutoNum type=\"arabicPeriod\"/>");
    }
    void aSymbolBulletOnALevelWithABulletFontFollowingTheTextIsSavedWithOneOfEach()
    {
        QFETCH(QByteArray, mark);
        QString err;
        QByteArray style = "<p:notesStyle>";
        for (int i = 0; i < 9; ++i) {
            const QByteArray n = QByteArray::number(i + 1);
            style += "<a:lvl" + n + "pPr marL=\"" + QByteArray::number(100000 * i) + "\">" + (i == 1 ? "<a:buClr><a:srgbClr val=\"112233\"/></a:buClr><a:buFontTx/>" + mark : QByteArray()) + "<a:defRPr sz=\"1200\"/></a:lvl" + n + "pPr>";
        }
        const QByteArray file = fileWithNotesStyle(style + "</p:notesStyle>", &err);
        auto d = deck::importPresentation(file, &err);
        QVERIFY2(d, qPrintable(err));
        const QString star = QString(QChar(0x00FC));
        deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        while (m.levels.size() < 2) m.levels.append(deck::NotesLevel());
        m.levels[1].bullet = star;
        m.levels[1].bulletFont = QStringLiteral("Wingdings");
        deck::setNotesMaster(*d, m);
        const QByteArray saved = deck::exportPresentation(*d, &err);
        Exported e;
        QString why;
        QVERIFY2(unpack(saved, &e, &why), qPrintable(why));
        QDomDocument dom;
        office::parseXml(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")), &dom, &why);
        QStringList names;
        const QDomNodeList levels = dom.documentElement().elementsByTagNameNS(QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/main"), QStringLiteral("lvl2pPr"));
        QCOMPARE(levels.size(), 1);
        for (QDomElement c = levels.at(0).toElement().firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) names << c.localName();
        QCOMPARE(names, (QStringList{QStringLiteral("buClr"), QStringLiteral("buFont"), QStringLiteral("buChar"), QStringLiteral("defRPr")}));
        auto back = deck::importPresentation(saved, &err);
        QVERIFY2(back, qPrintable(err));
        const deck::NotesLevel got = deck::notesMasterOf(*back, QSizeF(540, 720)).levels.value(1);
        QCOMPARE(got.bullet, star);
        QCOMPARE(got.bulletFont, QStringLiteral("Wingdings"));
    }

    // A level's bullet is cut between whole characters (one past the basic plane takes two UTF-16 units), and has none of what a file's text cannot hold; a line feed or tab is kept as a slide's bullet
    // keeps it.
    void aLevelsBulletIsCutBetweenWholeCharactersAndKeepsWhatAFileHolds()
    {
        const QString face = QString::fromUtf8("\U0001F600");
        QCOMPARE(deck::cleanBullet(QString(4, QChar('a')) + face + face), QString(4, QChar('a')) + face + face);   // (4 + 2 + 2 fits)
        QCOMPARE(deck::cleanBullet(QString(5, QChar('a')) + face + face), QString(5, QChar('a')) + face);   // (the second pair would be cut: it is left off)
        QCOMPARE(deck::cleanBullet(QString(7, QChar('a')) + face), QString(7, QChar('a')));                   // (the pair would be cut: it is left off, not halved)
        QCOMPARE(deck::cleanBullet(face + face + face + face + face), face + face + face + face);
        QCOMPARE(deck::cleanBullet(QString(QChar(0xD83D)) + QChar('x')), QString(QChar('x')));               // (a lone half of a pair)
        QCOMPARE(deck::cleanBullet(QString(QChar(0x01)) + QString::fromUtf8("\u2022") + QChar(0x1F)), QString::fromUtf8("\u2022"));
        QVERIFY(deck::cleanBullet(QString(QChar(0x01))).isEmpty());
        QCOMPARE(deck::cleanBullet(QStringLiteral("\t")), QStringLiteral("\t"));
        QString err;
        // from a file: a bullet of 7 letters and a character past the basic plane, and a line feed
        for (const QString &c : {QString(7, QChar('a')) + face, QStringLiteral("&#10;")}) {
            QByteArray style = "<p:notesStyle>";
            for (int i = 0; i < 9; ++i) {
                const QByteArray n = QByteArray::number(i + 1);
                style += "<a:lvl" + n + "pPr>" + (i == 2 ? "<a:buChar char=\"" + c.toUtf8() + "\"/>" : QByteArray()) + "<a:defRPr sz=\"1200\"/></a:lvl" + n + "pPr>";
            }
            auto d = deck::importPresentation(fileWithNotesStyle(style + "</p:notesStyle>", &err), &err);
            QVERIFY2(d, qPrintable(err));
            const QString got = deck::notesMasterOf(*d, QSizeF(540, 720)).levels.value(2).bullet;
            QCOMPARE(got, c.startsWith(QLatin1Char('&')) ? QStringLiteral("\n") : QString(7, QChar('a')));
            auto back = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
            QVERIFY2(back, qPrintable(err));
            QCOMPARE(deck::notesMasterOf(*back, QSizeF(540, 720)).levels.value(2).bullet, got);
        }
    }

    // The line round the slide's picture on the notes master is on or off: saved, read back, and changed in place in a file's own master (only that line changes).
    void theFrameOfTheNotesMastersSlideImageIsSavedAndChangedInPlace()
    {
        QString err;
        auto d = deck::newPresentation();
        deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        QVERIFY(m.frame);
        m.frame = false;
        m.custom = true;
        deck::setNotesMaster(*d, m);
        const QByteArray off = deck::exportPresentation(*d, &err);
        QVERIFY2(!off.isEmpty(), qPrintable(err));
        auto back = deck::importPresentation(off, &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY(deck::hasNotesMaster(*back) && !deck::notesMasterOf(*back, QSizeF(540, 720)).frame);
        // a file whose master has the standard's line reads as framed, and with no master of its own
        const QByteArray plain = deck::exportPresentation(*deck::newPresentation(), &err);
        auto framed = deck::importPresentation(plain, &err);
        QVERIFY2(framed, qPrintable(err));
        QVERIFY(deck::notesMasterOf(*framed, QSizeF(540, 720)).frame && !deck::hasNotesMaster(*framed));
        // turned off in place: the line goes, and no other element or attribute of the master changes
        const QStringList same = savedNotesMaster(plain, [](deck::NotesMaster *x) { x->custom = true; }, &err);
        QVERIFY2(!same.isEmpty(), qPrintable(err));
        const QStringList now = savedNotesMaster(plain, [](deck::NotesMaster *x) { x->frame = false; }, &err);
        QVERIFY2(!now.isEmpty(), qPrintable(err));
        QVERIFY(same.join(QLatin1Char('\n')).contains(QLatin1String("/ln@w=12700")) && now.join(QLatin1Char('\n')).contains(QLatin1String("/ln@w=12700")));   // (off: the width stays, the fill is none)
        QVERIFY(now.join(QLatin1Char('\n')).contains(QLatin1String("/noFill@")));
        for (const QString &line : now)
            if (!same.contains(line)) QVERIFY2(line.contains(QLatin1String("/ln")) || line.contains(QLatin1String("/ln[")), qPrintable(line));
        for (const QString &line : same)
            if (!now.contains(line)) QVERIFY2(line.contains(QLatin1String("/ln")), qPrintable(line));
        // and turned on again in the file that has it off
        const QStringList again = savedNotesMaster(off, [](deck::NotesMaster *x) { x->frame = true; }, &err);
        QVERIFY2(again.join(QLatin1Char('\n')).contains(QLatin1String("/ln@w=12700")), qPrintable(again.join(QLatin1Char('\n'))));
        auto third = deck::importPresentation(deck::exportPresentation(*back, &err), &err);   // (saved again with nothing changed: still off)
        QVERIFY2(third, qPrintable(err));
        QVERIFY(!deck::notesMasterOf(*third, QSizeF(540, 720)).frame);
    }

    // The slide picture's frame turned off keeps its line's width and dash (only the fill becomes none) and the color too, in the line's own extension; a file saved with it off, opened, and turned on
    // again has them back. A line another program wrote with no fill and no kept color comes on as the standard's black with the width and dash it has.
    void theSlideImageFrameTurnedOnAgainComesBackWithItsEarlierLine_data()
    {
        QTest::addColumn<bool>("savedOff");   // false: off and on in one session; true: saved off, opened, then on
        QTest::addColumn<bool>("noFillFile"); // the file's own line has no fill
        QTest::newRow("same session") << false << false;
        QTest::newRow("saved off, opened, on") << true << false;
        QTest::newRow("a file's line with no fill") << true << true;
    }
    void theSlideImageFrameTurnedOnAgainComesBackWithItsEarlierLine()
    {
        QFETCH(bool, savedOff);
        QFETCH(bool, noFillFile);
        QString err;
        const QByteArray plain = deck::exportPresentation(*deck::newPresentation(), &err);
        const QByteArray file = withPart(plain, QStringLiteral("ppt/notesMasters/notesMaster1.xml"), [&](const QByteArray &xml) {
            QByteArray out = xml;
            const QByteArray standard = "<a:ln w=\"12700\"><a:solidFill><a:prstClr val=\"black\"/></a:solidFill></a:ln>";
            if (out.count(standard) != 1) return QByteArray();
            return out.replace(standard, noFillFile ? QByteArray("<a:ln w=\"25400\"><a:noFill/><a:prstDash val=\"dash\"/></a:ln>")
                                                    : QByteArray("<a:ln w=\"25400\"><a:solidFill><a:srgbClr val=\"AA0000\"/></a:solidFill><a:prstDash val=\"dash\"/></a:ln>"));
        });
        QVERIFY2(!file.isEmpty(), "the standard's line is not in the notes master as the test expects");
        auto d = deck::importPresentation(file, &err);
        QVERIFY2(d, qPrintable(err));
        auto savedMaster = [&](jp::Document &doc) {
            Exported e;
            QString why;
            return unpack(deck::exportPresentation(doc, &err), &e, &why) ? e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")) : QByteArray();
        };
        // (the picture's line as written: from its start tag to its end)
        auto lineOf = [](const QByteArray &xml) { const int from = int(xml.indexOf("<a:ln")); return from < 0 ? QByteArray() : xml.mid(from, int(xml.indexOf("</a:ln>", from)) + 7 - from); };
        auto fillFirst = [](const QByteArray &line, const char *name) { const int open = int(line.indexOf('>')); return open > 0 && line.mid(open + 1).startsWith(name); };
        deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        QCOMPARE(m.frame, !noFillFile);
        if (!noFillFile) {
            m.custom = true;
            m.frame = false;
            deck::setNotesMaster(*d, m);
            const QByteArray off = savedMaster(*d);
            const QByteArray line = lineOf(off);
            QVERIFY2(fillFirst(line, "<a:noFill"), line.constData());   // (the line's own fill is none)
            QVERIFY2(line.contains("w=\"25400\"") && line.contains("<a:prstDash val=\"dash\"/>"), line.constData());
            QVERIFY2(line.contains("AA0000") && line.contains("extLst"), line.constData());   // (the color is kept where other programs pass over it)
            auto reopened = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
            QVERIFY2(reopened, qPrintable(err));
            QVERIFY(!deck::notesMasterOf(*reopened, QSizeF(540, 720)).frame);
            if (savedOff) {
                d = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
                QVERIFY2(d, qPrintable(err));
            }
        }
        m = deck::notesMasterOf(*d, QSizeF(540, 720));
        QVERIFY(!m.frame || !savedOff);
        m.custom = true;
        m.frame = true;
        deck::setNotesMaster(*d, m);
        const QByteArray on = savedMaster(*d);
        const QByteArray line = lineOf(on);
        QVERIFY2(line.contains("w=\"25400\"") && line.contains("<a:prstDash val=\"dash\"/>"), line.constData());
        QVERIFY2(!line.contains("noFill") && !line.contains("extLst"), line.constData());
        QVERIFY2(fillFirst(line, noFillFile ? "<a:solidFill><a:prstClr val=\"black\"" : "<a:solidFill><a:srgbClr val=\"AA0000\""), line.constData());
        auto back = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY(deck::notesMasterOf(*back, QSizeF(540, 720)).frame);
    }

    // What the model cannot hold is kept as the file has it: a size or indent past what a page can hold is bounded where it is used and is not rewritten, a scheme color and a theme font stay, and a
    // level past the ninth stays, when another level is changed.
    void whatTheNotesMasterCannotHoldIsKeptWhenAnotherLevelChanges()
    {
        QString err;
        QByteArray style = richNotesStyle(true);
        style.replace("sz=\"1000\"", "sz=\"50000\"").replace("marL=\"100000\"", "marL=\"900000000\"").replace("sz=\"1300\"", "sz=\"50\"");
        const QByteArray file = fileWithNotesStyle(style, &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        const QStringList same = savedNotesMaster(file, nullptr, &err);
        QVector<deck::NotesLevel> levels;
        const QStringList edited = savedNotesMaster(file, [](deck::NotesMaster *m) { m->levels[4].family = QStringLiteral("Georgia"); m->levels[5].size = 25; }, &err, &levels);
        QVERIFY2(levels.size() == 9, qPrintable(err));
        QCOMPARE(levels[0].size, 400.0);   // (bounded for use)
        QCOMPARE(levels[0].indent, 2000.0);
        QCOMPARE(levels[3].size, 1.0);
        QVERIFY(levels[1].color.isValid() == false && levels[1].family.isEmpty());   // (a scheme color and a theme font: the file's own)
        const QString all = edited.join(QLatin1Char('\n'));
        QVERIFY(all.contains(QLatin1String("sz=50000")) && all.contains(QLatin1String("marL=900000000")) && all.contains(QLatin1String("sz=50")) && all.contains(QLatin1String("lvl10pPr")));
        QCOMPARE(same.size(), edited.size());
        int differ = 0;
        for (int i = 0; i < same.size(); ++i) differ += same[i] != edited[i];
        QVERIFY2(differ == 2, qPrintable(all));   // (the font of level 5 and the size of level 6, no other)
    }

    // A file with three one-level notes whose runs say nothing of their look (as another program writes them), and `style` as its notes style.
    static QByteArray fileWithPlainNotes(const QByteArray &style, QString *err)
    {
        auto made = deck::newPresentation();
        made->addPage();
        for (int i = 0; i < 2; ++i) {
            auto &page = *made->pages[i];
            page.notesStoryId = made->createStory();
            QTextCursor c(made->storyDoc(page.notesStoryId));
            c.insertText(QStringLiteral("one"));
            c.insertBlock();
            c.insertText(QStringLiteral("two"));
        }
        QByteArray file = deck::exportPresentation(*made, err);
        for (int i = 1; i <= 2; ++i)
            file = withPart(file, QStringLiteral("ppt/notesSlides/notesSlide%1.xml").arg(i), [](const QByteArray &xml) {
                QString t = QString::fromUtf8(xml);
                t.remove(QRegularExpression(QStringLiteral("<a:rPr[^>]*/>|<a:rPr[^>]*>.*?</a:rPr>")));
                return t.toUtf8();
            });
        return fileWithNotesStyle(style, err, file);
    }
    static QByteArray styleOfLevelOne(const QByteArray &level)
    {
        return "<p:notesStyle><a:lvl1pPr marL=\"0\">" + level + "</a:lvl1pPr></p:notesStyle>";
    }
    // The theme the file's notes master has.
    static office::Theme notesMasterThemeOf(const QByteArray &file)
    {
        Exported e;
        QString why;
        office::Theme theme;
        if (!unpack(file, &e, &why)) return theme;
        const QStringList themes = relationshipTargets(e, QStringLiteral("/ppt/notesMasters/notesMaster1.xml"), QStringLiteral("/theme"));
        if (themes.isEmpty()) return theme;
        office::readTheme(e.pkg.part(themes[0]), &theme, &why);
        return theme;
    }

    // A level that names a color of the theme and the theme's heading font has them shown (in the level, and in the words typed into a new note), what the file said stays when it is saved, and
    // a level left alone is written as the file had it.
    void aLevelsThemeColorAndFontAreShownAndKeptAsTheFileNamedThem()
    {
        QString err;
        const QByteArray file = fileWithPlainNotes(styleOfLevelOne("<a:defRPr sz=\"1400\"><a:solidFill><a:schemeClr val=\"accent2\"/></a:solidFill><a:latin typeface=\"+mj-lt\"/></a:defRPr>"), &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        const QColor accent = notesMasterThemeOf(file).colors[office::Theme::Accent2];
        QVERIFY(accent.isValid());
        auto d = deck::importPresentation(file, &err);
        QVERIFY2(d, qPrintable(err));
        d->fonts.heading = QStringLiteral("Georgia");
        const deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        QVERIFY(!m.levels.isEmpty());
        const deck::NotesLevel &level = m.levels[0];
        QVERIFY(!level.color.isValid() && level.family.isEmpty());   // (it names no color or font of its own)
        QCOMPARE(level.themeColor.rgb(), accent.rgb());
        QCOMPARE(deck::shownColor(level).rgb(), accent.rgb());
        QCOMPARE(deck::shownFamily(level, *d), QStringLiteral("Georgia"));
        // the words typed into a new note have them
        auto &page = *d->pages[0];
        page.notesStoryId = d->createStory();
        QTextDocument *story = d->storyDoc(page.notesStoryId);
        QTextCursor c(story);
        deck::giveNotesTypedLook(*d, c);
        c.insertText(QStringLiteral("typed"));
        const QTextCharFormat typed = story->begin().begin().fragment().charFormat();
        QCOMPARE(typed.foreground().color().rgb(), accent.rgb());
        QCOMPARE(typed.stringProperty(jp::tp::ThemeFont), QStringLiteral("major"));
        // saved with the level left alone: the file's own references, and the same when read again
        QByteArray saved = deck::exportPresentation(*d, &err);
        Exported e;
        QString why;
        QVERIFY2(unpack(saved, &e, &why), qPrintable(why));
        const QString master = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")));
        QVERIFY2(master.contains(QLatin1String("<a:schemeClr val=\"accent2\"/>")) && master.contains(QLatin1String("typeface=\"+mj-lt\"")), qPrintable(master.left(1500)));
        QVERIFY(!master.contains(accent.name(QColor::HexRgb).mid(1), Qt::CaseInsensitive));
        auto back = deck::importPresentation(saved, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(deck::notesMasterOf(*back, QSizeF(540, 720)).levels.value(0).themeColor.rgb(), accent.rgb());
        QCOMPARE(deck::notesMasterOf(*back, QSizeF(540, 720)).levels.value(0).themeFont, QStringLiteral("major"));
        // a color of the level's own replaces the theme's, in the level and the file
        deck::NotesMaster now = m;
        now.custom = true;
        now.levels[0].color = QColor(0x44, 0x55, 0x66);
        now.levels[0].themeColor = QColor();
        deck::setNotesMaster(*d, now);
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &why), qPrintable(why));
        const QString changed = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")));
        QVERIFY2(changed.contains(QLatin1String("<a:srgbClr val=\"445566\"/>")) && changed.contains(QLatin1String("typeface=\"+mj-lt\"")), qPrintable(changed.left(1500)));
    }

    // A change of a level that has a theme color of its own and no RGB color reaches the notes read from the file, in color and font.
    void aChangeOfALevelWithAThemeColorReachesTheNotesReadFromAFile()
    {
        QString err;
        const QByteArray file = fileWithPlainNotes(styleOfLevelOne("<a:defRPr sz=\"1400\"><a:solidFill><a:schemeClr val=\"accent2\"/></a:solidFill><a:latin typeface=\"+mj-lt\"/></a:defRPr>"), &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        auto d = deck::importPresentation(file, &err);
        QVERIFY2(d, qPrintable(err));
        auto runOf = [&](int page) { return d->storyDoc(d->pages[page]->notesStoryId)->begin().begin().fragment().charFormat(); };
        QVERIFY(runOf(0).foreground().color() != QColor(0x44, 0x55, 0x66));
        QCOMPARE(runOf(0).stringProperty(jp::tp::ThemeFont), QStringLiteral("major"));
        const deck::NotesMaster was = deck::notesMasterOf(*d, QSizeF(540, 720));
        deck::NotesMaster now = was;
        now.levels[0].color = QColor(0x44, 0x55, 0x66);
        now.levels[0].themeColor = QColor();
        now.levels[0].family = QStringLiteral("Courier New");
        now.levels[0].themeFont.clear();
        deck::setNotesLevel(*d, 0, now.levels[0]);
        for (int page = 0; page < 2; ++page) {
            QCOMPARE(runOf(page).foreground().color(), QColor(0x44, 0x55, 0x66));
            QCOMPARE(runOf(page).fontFamilies().toStringList(), QStringList{QStringLiteral("Courier New")});
            QVERIFY(!runOf(page).hasProperty(jp::tp::ThemeFont));
        }
    }

    // A level that is numbered in the file has its scheme and first number read, shown (the first number of its paragraphs, counted per run of paragraphs of the level), and kept in the file; a
    // bullet character set on it replaces the number, and a level with a picture bullet is kept as it is.
    void aNumberedLevelIsReadShownAndKeptAndABulletReplacesIt()
    {
        QString err;
        const QByteArray file = fileWithPlainNotes(styleOfLevelOne("<a:buFont typeface=\"+mj-lt\"/><a:buAutoNum type=\"romanLcPeriod\" startAt=\"3\"/><a:defRPr sz=\"1400\"/>"), &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        auto d = deck::importPresentation(file, &err);
        QVERIFY2(d, qPrintable(err));
        const deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        QVERIFY(!m.levels.isEmpty());
        QCOMPARE(m.levels[0].numbering, QStringLiteral("romanLcPeriod"));
        QCOMPARE(m.levels[0].numberStart, 3);
        QVERIFY(m.levels[0].bullet.isEmpty());
        QCOMPARE(deck::shownMarker(m.levels[0]), QStringLiteral("iii."));
        // notes made here at the level, counted on past a deeper paragraph: two, a paragraph of the next level, then another of the first
        auto &page = *d->pages[0];
        page.notesStoryId = d->createStory();
        QTextDocument *story = d->storyDoc(page.notesStoryId);
        QTextCursor c(story);
        c.insertText(QStringLiteral("a"));
        for (int level : {0, 1, 0}) {
            c.insertBlock();
            QTextBlockFormat bf;
            bf.setProperty(jp::tp::ListLevel, level);
            c.setBlockFormat(bf);
            c.insertText(QStringLiteral("b"));
        }
        deck::NotesMaster none = m;
        none.levels.clear();
        deck::setNotesMaster(*d, none);
        deck::carryNotesStyles(*d, none, m);
        QVector<QString> marks;
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) marks << (b.textList() ? jp::listMarkerText(b) : QString());
        QCOMPARE(marks.size(), 4);
        QCOMPARE(marks[0], QStringLiteral("iii."));
        QCOMPARE(marks[1], QStringLiteral("iv."));
        QVERIFY(marks[2].isEmpty());
        QCOMPARE(marks[3], QStringLiteral("v."));   // (the count goes on past the deeper paragraph, as the file format has it)
        QVERIFY(story->findBlockByNumber(0).textList() == story->findBlockByNumber(1).textList());
        QVERIFY(story->findBlockByNumber(1).textList() == story->findBlockByNumber(3).textList());
        // kept in the file as it was, with the level left alone
        deck::setNotesMaster(*d, m);
        Exported e;
        QString why;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &why), qPrintable(why));
        const QString same = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")));
        QVERIFY2(same.contains(QLatin1String("<a:buAutoNum type=\"romanLcPeriod\" startAt=\"3\"/>")), qPrintable(same.left(1500)));
        // a bullet character replaces the number in the level and in the file
        deck::NotesMaster bulleted = m;
        bulleted.levels[0].numbering.clear();
        bulleted.levels[0].numberStart = 1;
        bulleted.levels[0].bullet = QString::fromUtf8("✓");
        deck::setNotesMaster(*d, bulleted);
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &why), qPrintable(why));
        const QString replaced = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")));
        QVERIFY2(replaced.contains(QString::fromUtf8("<a:buChar char=\"✓\"/>")) && !replaced.contains(QLatin1String("buAutoNum")), qPrintable(replaced.left(1500)));
        // a level numbered in a deck of our own (no file kept) is written with its number
        auto own = deck::newPresentation();
        deck::NotesMaster ownMaster = deck::notesMasterOf(*own, QSizeF(540, 720));
        ownMaster.custom = true;
        ownMaster.levels = {m.levels[0]};
        deck::setNotesMaster(*own, ownMaster);
        auto ownBack = deck::importPresentation(deck::exportPresentation(*own, &err), &err);
        QVERIFY2(ownBack, qPrintable(err));
        QCOMPARE(deck::notesMasterOf(*ownBack, QSizeF(540, 720)).levels.value(0).numbering, QStringLiteral("romanLcPeriod"));
        QCOMPARE(deck::notesMasterOf(*ownBack, QSizeF(540, 720)).levels.value(0).numberStart, 3);
    }

    // The marks the paragraphs of a note have, in order ("" for none).
    static QStringList marksOf(QTextDocument *story)
    {
        QStringList marks;
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) marks << (b.textList() ? jp::listMarkerText(b) : QString());
        return marks;
    }

    // The file format counts a numbered level's paragraphs on past a deeper paragraph (1, then one of the next level, then 2): in notes read from a file, and the same in notes typed here
    // from a numbered level; a paragraph of a shallower level, or one of the level with no number, starts the count again.
    void numbersCountOnPastADeeperParagraphInNotesReadAndNotesTyped()
    {
        QString err;
        // read: a file's notes of levels 0, 1, 0, 0 (the first, second, and fourth numbered), then 1, 0 (a shallower paragraph in between)
        auto made = deck::newPresentation();
        auto &page0 = *made->pages[0];
        page0.notesStoryId = made->createStory();
        QTextCursor mc(made->storyDoc(page0.notesStoryId));
        mc.insertText(QStringLiteral("x"));
        QByteArray file = deck::exportPresentation(*made, &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        auto paragraph = [](int level, bool numbered, const char *text) {
            return QByteArray("<a:p><a:pPr lvl=\"") + QByteArray::number(level) + "\"" + (numbered ? "><a:buAutoNum type=\"arabicPeriod\"/></a:pPr>" : "><a:buNone/></a:pPr>") + "<a:r><a:rPr lang=\"en-US\"/><a:t>" + text + "</a:t></a:r></a:p>";
        };
        const QByteArray body = paragraph(0, true, "a") + paragraph(1, false, "b") + paragraph(0, true, "c") + paragraph(0, false, "d") + paragraph(0, true, "e");
        file = withPart(file, QStringLiteral("ppt/notesSlides/notesSlide1.xml"), [&](const QByteArray &xml) {
            QString t = QString::fromUtf8(xml);
            t.replace(QRegularExpression(QStringLiteral("(<p:ph type=\"body\"[^>]*/>.*?<a:lstStyle/>).*?(</p:txBody>)"), QRegularExpression::DotMatchesEverythingOption), QStringLiteral("\\1") + QString::fromUtf8(body) + QStringLiteral("\\2"));
            return t.toUtf8();
        });
        auto read = deck::importPresentation(file, &err);
        QVERIFY2(read, qPrintable(err));
        QTextDocument *readStory = read->storyDoc(read->pages[0]->notesStoryId);
        QVERIFY(readStory);
        const QStringList fromFile = marksOf(readStory);
        QCOMPARE(fromFile, (QStringList{QStringLiteral("1."), QString(), QStringLiteral("2."), QString(), QStringLiteral("1.")}));
        // typed: the same paragraphs in a presentation whose notes master numbers level 1 and has no mark on level 2
        auto typed = deck::newPresentation();
        deck::NotesMaster m = deck::notesMasterOf(*typed, QSizeF(540, 720));
        m.custom = true;
        m.levels.resize(2);
        m.levels[0].numbering = QStringLiteral("arabicPeriod");
        deck::setNotesMaster(*typed, m);
        auto &page = *typed->pages[0];
        page.notesStoryId = typed->createStory();
        QTextDocument *story = typed->storyDoc(page.notesStoryId);
        QTextCursor c(story);
        bool first = true;
        for (const auto &[level, numbered] : {std::pair{0, true}, {1, false}, {0, true}, {0, false}, {0, true}}) {
            if (!first) c.insertBlock();
            first = false;
            QTextBlockFormat bf;
            bf.setProperty(jp::tp::ListLevel, level);
            c.setBlockFormat(bf);
            if (numbered) deck::giveNotesTypedLook(*typed, c);
            c.insertText(QStringLiteral("t"));
        }
        // (the paragraph with no number: the person takes the number off it)
        QTextBlock plain = story->findBlockByNumber(3);
        if (QTextList *list = plain.textList()) list->remove(plain);
        QCOMPARE(marksOf(story), fromFile);
    }

    // A numbering scheme's name a file has is written back as it was where the file's own style is kept, and as a name of the standard (a number and a period) where a style is written anew.
    void aNumberingSchemeNameIsCheckedWhereTheStyleIsWrittenAnew()
    {
        QString err;
        const QByteArray file = fileWithPlainNotes(styleOfLevelOne("<a:buAutoNum type=\"strange&amp;name\"/><a:defRPr sz=\"1400\"/>"), &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        auto d = deck::importPresentation(file, &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(deck::notesMasterOf(*d, QSizeF(540, 720)).levels.value(0).numbering, QStringLiteral("strange&name"));
        Exported e;
        QString why;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &why), qPrintable(why));
        QVERIFY(QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml"))).contains(QLatin1String("type=\"strange&amp;name\"")));
        deck::forgetMaster(*d, deck::PrintedPages::Notes);
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &why), qPrintable(why));
        const QString anew = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")));
        QVERIFY2(anew.contains(QLatin1String("<a:buAutoNum type=\"arabicPeriod\"/>")) && !anew.contains(QLatin1String("strange")), qPrintable(anew.left(2500)));
        // (a scheme of the standard that is drawn here as plain numbers is still written as the file has it)
        QCOMPARE(jp::deck::knownNumberingScheme(QStringLiteral("circleNumDbPlain")), QStringLiteral("circleNumDbPlain"));
        QCOMPARE(jp::deck::knownNumberingScheme(QStringLiteral("alphaLcPlain")), QStringLiteral("arabicPeriod"));
    }

    // A picture bullet of a level is known to be there and stays in the file as it is when another level changes (the picture is not drawn).
    void aPictureBulletOfALevelStaysInTheFile()
    {
        QString err;
        auto base = deck::newPresentation();
        const QByteArray plain = deck::exportPresentation(*base, &err);
        QByteArray style = "<p:notesStyle>";
        for (int i = 0; i < 2; ++i)
            style += "<a:lvl" + QByteArray::number(i + 1) + "pPr marL=\"" + QByteArray::number(342900 * i) + "\"><a:buFont typeface=\"Arial\"/>" + (i == 0 ? QByteArray("<a:buBlip><a:blip r:embed=\"rId9\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"/></a:buBlip>") : QByteArray("<a:buNone/>")) + "<a:defRPr sz=\"1200\"/></a:lvl" + QByteArray::number(i + 1) + "pPr>";
        // (the picture is a part the notes master links to, as a file has it)
        QMap<QString, QByteArray> parts;
        QVERIFY(readZip(fileWithNotesStyle(style + "</p:notesStyle>", &err, plain), parts));
        QImage image(4, 4, QImage::Format_ARGB32);
        image.fill(Qt::red);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        QVERIFY(image.save(&buffer, "PNG"));
        const QString relsName = QStringLiteral("ppt/notesMasters/_rels/notesMaster1.xml.rels");
        QVERIFY(parts.contains(relsName));
        parts[relsName].replace("</Relationships>", "<Relationship Id=\"rId9\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"../media/bullet1.png\"/></Relationships>");
        parts[QStringLiteral("ppt/media/bullet1.png")] = png;
        if (!parts[QStringLiteral("[Content_Types].xml")].contains("Extension=\"png\""))
            parts[QStringLiteral("[Content_Types].xml")].replace("</Types>", "<Default Extension=\"png\" ContentType=\"image/png\"/></Types>");
        ZipWriter zip;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) zip.add(it.key(), it.value(), true);
        const QByteArray file = zip.finish();
        QVector<deck::NotesLevel> levels;
        const QStringList same = savedNotesMaster(file, nullptr, &err, &levels);
        QVERIFY2(!levels.isEmpty() && levels[0].pictureBullet && levels[0].numbering.isEmpty() && levels[0].bullet.isEmpty(), qPrintable(err));
        const QStringList edited = savedNotesMaster(file, [](deck::NotesMaster *m) { m->levels.resize(2); m->levels[1].size = 22; }, &err);
        QVERIFY(!same.isEmpty() && same.size() == edited.size());
        int differ = 0;
        for (int i = 0; i < same.size(); ++i) differ += same[i] != edited[i];
        QCOMPARE(differ, 1);   // (the size of level 2 only)
        QVERIFY(edited.join(QLatin1Char('\n')).contains(QLatin1String("buBlip")));
        // (and the picture is still the file's: it is saved with the master)
        auto d = deck::importPresentation(file, &err);
        QVERIFY2(d, qPrintable(err));
        Exported e;
        QString why;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &why), qPrintable(why));
        const QStringList pictures = relationshipTargets(e, QStringLiteral("/ppt/notesMasters/notesMaster1.xml"), QStringLiteral("/image"));
        QCOMPARE(pictures.size(), 1);
        QCOMPARE(e.pkg.part(pictures[0]), png);
    }

    // A notes master that has to be written anew (the file's own is not kept) keeps a level's color of the theme with what is done to it (a tint, a shade, and the like) as a reference, and
    // names a picture bullet it cannot carry in the notice of the save.
    void aNotesMasterWrittenAnewKeepsAThemeColorWithItsChangeAndNamesALostPictureBullet()
    {
        QString err;
        const QByteArray file = fileWithPlainNotes(styleOfLevelOne("<a:defRPr sz=\"1400\"><a:solidFill><a:schemeClr val=\"accent2\"><a:lumMod val=\"75000\"/><a:lumOff val=\"10000\"/></a:schemeClr></a:solidFill></a:defRPr>")
                                                       .replace("</a:lvl1pPr>", "</a:lvl1pPr><a:lvl2pPr marL=\"342900\"><a:buBlip><a:blip r:embed=\"rId9\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"/></a:buBlip>"
                                                                              "<a:defRPr sz=\"1200\"/></a:lvl2pPr>"),
                                                   &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        auto d = deck::importPresentation(file, &err);
        QVERIFY2(d, qPrintable(err));
        const deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        QVERIFY(m.levels.size() >= 2 && m.levels[0].themeColor.isValid() && m.levels[1].pictureBullet);
        deck::forgetMaster(*d, deck::PrintedPages::Notes);   // (what the file's master is kept as is gone: the style is written new)
        QStringList skipped;
        Exported e;
        QString why;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err, &skipped), &e, &why), qPrintable(why));
        const QString master = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")));
        QVERIFY2(master.contains(QLatin1String("<a:schemeClr val=\"accent2\"><a:lumMod val=\"75000\"/><a:lumOff val=\"10000\"/></a:schemeClr>")), qPrintable(master.left(2500)));
        QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QLatin1String("picture bullet")), qPrintable(skipped.join(QLatin1Char('\n'))));
        // read again, the level has the same theme color; a level of its own color is written as that color
        auto back = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(deck::notesMasterOf(*back, QSizeF(540, 720)).levels.value(0).themeColor.rgb(), m.levels[0].themeColor.rgb());
        deck::NotesMaster own = m;
        own.levels[0].color = QColor(0x44, 0x55, 0x66);
        own.levels[0].themeColor = QColor();
        deck::setNotesMaster(*d, own);
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &why), qPrintable(why));
        const QString replaced = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")));
        QVERIFY2(replaced.contains(QLatin1String("<a:srgbClr val=\"445566\"/>")) && !replaced.contains(QLatin1String("lumMod")), qPrintable(replaced.left(2500)));
    }

    // A note read from a file takes the notes master's new style where its look came from the master: the file's own style is in the note's runs, and a change of a level reaches them.
    void aNoteReadFromAFileTakesAChangedNotesMasterStyle_data()
    {
        QTest::addColumn<int>("styled");   // 0 the standard's, 1 a style with colors in RGB, 2 a style with a color of the theme
        QTest::newRow("the standard's style") << 0;
        QTest::newRow("a style of the file's own") << 1;
        QTest::newRow("a style with a theme color") << 2;
    }
    void aNoteReadFromAFileTakesAChangedNotesMasterStyle()
    {
        QFETCH(int, styled);
        QString err;
        auto made = deck::newPresentation();
        noteWithTwoLevels(*made, QStringLiteral("top"), QStringLiteral("below"));
        QByteArray file = deck::exportPresentation(*made, &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        // (as another program writes the runs of a note: no size of their own, so the notes master's gives it)
        file = withPart(file, QStringLiteral("ppt/notesSlides/notesSlide1.xml"), [](const QByteArray &xml) { return QByteArray(xml).replace(" sz=\"1100\"", "").replace(" marL=\"0\" ", " ").replace(" indent=\"0\"", ""); });
        if (styled) {
            QByteArray style = "<p:notesStyle>";
            const QByteArray fill = styled == 1 ? "<a:srgbClr val=\"112233\"/>" : "<a:schemeClr val=\"accent2\"/>";
            for (int i = 0; i < 9; ++i)
                style += "<a:lvl" + QByteArray::number(i + 1) + "pPr marL=\"" + QByteArray::number(150000 * i) + "\"><a:defRPr sz=\"1800\"><a:solidFill>" + fill + "</a:solidFill><a:latin typeface=\"Georgia\"/></a:defRPr></a:lvl" + QByteArray::number(i + 1) + "pPr>";
            file = fileWithNotesStyle(style + "</p:notesStyle>", &err, file);
        }
        auto d = deck::importPresentation(file, &err);
        QVERIFY2(d, qPrintable(err));
        QTextDocument *story = d->storyDoc(d->pages[0]->notesStoryId);
        QVERIFY2(story && story->blockCount() == 2, qPrintable(story ? story->toPlainText() : QString(QStringLiteral("no story"))));
        auto runOf = [&](int block) { return story->findBlockByNumber(block).begin().fragment().charFormat(); };
        const deck::NotesMaster was = deck::notesMasterOf(*d, QSizeF(540, 720));
        QCOMPARE(runOf(0).fontPointSize(), styled ? 18.0 : 12.0);
        if (styled == 2) QVERIFY(runOf(0).foreground().color() != QColor(0x11, 0x22, 0x33));
        deck::NotesMaster now = was;
        while (now.levels.size() < 2) now.levels.append(deck::NotesLevel());
        now.levels[0].size = 30;
        now.levels[0].family = QStringLiteral("Courier New");
        now.levels[0].color = QColor(0x44, 0x55, 0x66);
        now.levels[1].indent = 120;
        now.levels[1].size = 25;
        QVERIFY(deck::carryNotesStyles(*d, was, now));
        QCOMPARE(runOf(0).fontPointSize(), 30.0);
        QCOMPARE(runOf(0).fontFamilies().toStringList(), QStringList{QStringLiteral("Courier New")});
        QCOMPARE(runOf(0).foreground().color(), QColor(0x44, 0x55, 0x66));
        QCOMPARE(runOf(1).fontPointSize(), 25.0);
        QCOMPARE(story->findBlockByNumber(1).blockFormat().leftMargin(), 120.0);
    }

    // Taking a level's color off (back to the automatic one) reaches the notes of every slide, in a presentation made here and in a file opened from disk, and stays through a save and open.
    void takingALevelsColorOffReachesTheNotesOfEverySlideAndSurvivesASave_data()
    {
        QTest::addColumn<bool>("fromFile");
        QTest::newRow("made here") << false;
        QTest::newRow("opened from a file") << true;
    }
    void takingALevelsColorOffReachesTheNotesOfEverySlideAndSurvivesASave()
    {
        QFETCH(bool, fromFile);
        QString err;
        auto made = deck::newPresentation();
        made->addPage();
        made->addPage();
        for (int i = 0; i < 3; ++i) {
            auto &page = *made->pages[i];
            page.notesStoryId = made->createStory();
            QTextCursor(made->storyDoc(page.notesStoryId)).insertText(QStringLiteral("note %1").arg(i));
        }
        if (fromFile) {
            QByteArray style = "<p:notesStyle>";
            for (int i = 0; i < 9; ++i)
                style += "<a:lvl" + QByteArray::number(i + 1) + "pPr><a:defRPr sz=\"1200\"><a:solidFill><a:srgbClr val=\"112233\"/></a:solidFill></a:defRPr></a:lvl" + QByteArray::number(i + 1) + "pPr>";
            const QByteArray file = fileWithNotesStyle(style + "</p:notesStyle>", &err, deck::exportPresentation(*made, &err));
            made = deck::importPresentation(file, &err);
            QVERIFY2(made, qPrintable(err));
            QCOMPARE(made->pages.size(), size_t(3));
            QCOMPARE(deck::notesMasterOf(*made, QSizeF(540, 720)).levels.value(0).color, QColor(0x11, 0x22, 0x33));
        } else {
            deck::NotesMaster m = deck::notesMasterOf(*made, QSizeF(540, 720));
            m.levels.resize(1);
            m.levels[0].color = QColor(0x11, 0x22, 0x33);
            deck::setNotesMaster(*made, m);
        }
        auto colorOf = [](jp::Document &d, int page) {
            const QTextCharFormat cf = d.storyDoc(d.pages[page]->notesStoryId)->begin().begin().fragment().charFormat();
            return cf.hasProperty(QTextFormat::ForegroundBrush) ? cf.foreground().color() : QColor();
        };
        // (the automatic color: the text has no color of its own, neither a brush nor a color reference, so it is drawn in the color the page gives text)
        auto automatic = [](jp::Document &d, int page) {
            const QTextCharFormat cf = d.storyDoc(d.pages[page]->notesStoryId)->begin().begin().fragment().charFormat();
            return !cf.hasProperty(QTextFormat::ForegroundBrush) && !cf.hasProperty(jp::tp::ColorRefP);
        };
        const deck::NotesMaster was = deck::notesMasterOf(*made, QSizeF(540, 720));
        if (!fromFile) {
            for (int i = 0; i < 3; ++i) {
                QTextCursor c(made->storyDoc(made->pages[i]->notesStoryId));
                c.select(QTextCursor::Document);
                QTextCharFormat cf;
                cf.setForeground(QBrush(QColor(0x11, 0x22, 0x33)));
                cf.setProperty(jp::tp::ColorRefP, jp::ColorRef::rgb(QColor(0x11, 0x22, 0x33)).toString());
                c.mergeCharFormat(cf);
            }
        }
        for (int i = 0; i < 3; ++i) QCOMPARE(colorOf(*made, i), QColor(0x11, 0x22, 0x33));
        deck::NotesMaster now = was;
        now.levels[0].color = QColor();
        QVERIFY(deck::carryNotesStyles(*made, was, now));
        deck::setNotesMaster(*made, now);
        for (int i = 0; i < 3; ++i) QVERIFY2(automatic(*made, i), qPrintable(QStringLiteral("page %1 keeps a color of its own").arg(i)));
        auto back = deck::importPresentation(deck::exportPresentation(*made, &err), &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY(!deck::notesMasterOf(*back, QSizeF(540, 720)).levels.value(0).color.isValid());
        // (a note read from a file is given the color its file's text has: the same as that of a presentation in which no level ever had a color)
        auto plainMade = deck::newPresentation();
        plainMade->addPage();
        plainMade->addPage();
        for (int i = 0; i < 3; ++i) {
            plainMade->pages[i]->notesStoryId = plainMade->createStory();
            QTextCursor(plainMade->storyDoc(plainMade->pages[i]->notesStoryId)).insertText(QStringLiteral("note %1").arg(i));
        }
        auto plain = deck::importPresentation(deck::exportPresentation(*plainMade, &err), &err);
        QVERIFY2(plain, qPrintable(err));
        auto lookOf = [](jp::Document &d, int page) {
            const QTextCharFormat cf = d.storyDoc(d.pages[page]->notesStoryId)->begin().begin().fragment().charFormat();
            return QStringList{QString::number(cf.hasProperty(QTextFormat::ForegroundBrush)), cf.hasProperty(QTextFormat::ForegroundBrush) ? cf.foreground().color().name() : QString(), cf.stringProperty(jp::tp::ColorRefP)};
        };
        for (int i = 0; i < 3; ++i) {
            QVERIFY2(lookOf(*back, i) == lookOf(*plain, i), qPrintable(QStringLiteral("page %1 comes back as %2, not as a note whose level never had a color (%3)").arg(i).arg(lookOf(*back, i).join(QLatin1Char('|')), lookOf(*plain, i).join(QLatin1Char('|')))));
            QVERIFY(colorOf(*back, i) != QColor(0x11, 0x22, 0x33));
        }
    }

    // A change of the notes master's styles reaches the notes by level, and what a note set by hand stays.
    void theNotesTakeTheNotesMasterStylesByLevelAndDirectFormattingWins()
    {
        auto d = deck::newPresentation();
        QTextDocument *story = noteWithTwoLevels(*d, QStringLiteral("top"), QStringLiteral("below"));
        // The word "below" is set by hand in 30 points.
        QTextCursor hand(story);
        hand.setPosition(story->findBlockByNumber(1).position());
        hand.setPosition(story->findBlockByNumber(1).position() + 2, QTextCursor::KeepAnchor);
        QTextCharFormat set;
        set.setFontPointSize(30);
        hand.mergeCharFormat(set);
        const deck::NotesMaster was = deck::notesMasterOf(*d, QSizeF(540, 720));
        deck::NotesMaster now = was;
        now.levels = threeNoteLevels();
        QVERIFY(deck::carryNotesStyles(*d, was, now));
        QCOMPARE(story->findBlockByNumber(0).begin().fragment().charFormat().fontPointSize(), 18.0);
        QCOMPARE(story->findBlockByNumber(0).begin().fragment().charFormat().fontFamilies().toStringList(), QStringList{QStringLiteral("Georgia")});
        QCOMPARE(story->findBlockByNumber(0).begin().fragment().charFormat().foreground().color(), QColor(0x12, 0x34, 0x56));
        QCOMPARE(story->findBlockByNumber(1).blockFormat().leftMargin(), 40.0);
        const QTextBlock second = story->findBlockByNumber(1);
        QCOMPARE(second.begin().fragment().charFormat().fontPointSize(), 30.0);   // (by hand)
        QTextBlock::iterator it = second.begin();
        ++it;
        QVERIFY(!it.atEnd());
        QCOMPARE(it.fragment().charFormat().fontPointSize(), 14.0);
        // Nothing changed: nothing is carried; and going back to the standard's styles puts the looks back.
        QVERIFY(!deck::carryNotesStyles(*d, now, now));
        QVERIFY(deck::carryNotesStyles(*d, now, was));
        QVERIFY(!story->findBlockByNumber(0).begin().fragment().charFormat().hasProperty(QTextFormat::FontPointSize));
        QCOMPARE(second.begin().fragment().charFormat().fontPointSize(), 30.0);
    }

    // The places of a kept notes master: one moved here moves alone; a new slide size gives the slide's place its new shape; and a notes page turned on its side has them all on the page.
    void thePlacesOfAKeptNotesMasterFollowTheChanges()
    {
        QString err, why;
        QByteArray master, theme, png;
        const QByteArray file = withAChangedNotesMaster(&master, &theme, &png, &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        // (the place a master's shape has, in fractions of a page)
        auto place = [&](const Document &d, const char *type, const QSizeF &page) {
            Exported e;
            if (!unpack(deck::exportPresentation(d, &err), &e, &why) || !packageProblem(e).isEmpty()) return QRectF();
            const QString xml = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")));
            if (!xml.contains(QLatin1String("OurOwnBox"))) return QRectF();
            static const QRegularExpression at(QStringLiteral("<a:off x=\"(\\d+)\" y=\"(\\d+)\"/>\\s*<a:ext cx=\"(\\d+)\" cy=\"(\\d+)\"/>|<a:off y=\"(\\d+)\" x=\"(\\d+)\"/>\\s*<a:ext cy=\"(\\d+)\" cx=\"(\\d+)\"/>"));
            const auto f = at.match(placeXml(xml, type));
            if (!f.hasMatch()) return QRectF();
            const bool first = !f.captured(1).isEmpty();
            const double x = f.captured(first ? 1 : 6).toDouble(), y = f.captured(first ? 2 : 5).toDouble(), w = f.captured(first ? 3 : 8).toDouble(), h = f.captured(first ? 4 : 7).toDouble();
            return QRectF(x / 12700 / page.width(), y / 12700 / page.height(), w / 12700 / page.width(), h / 12700 / page.height());
        };
        const QSizeF upright(540, 720), across(720, 540);
        auto d = deck::importPresentation(file, &err);
        QVERIFY2(d, qPrintable(err));
        const QRectF footer = place(*d, "ftr", upright), slide = place(*d, "sldImg", upright), body = place(*d, "body", upright);
        QVERIFY(!footer.isEmpty() && !slide.isEmpty() && !body.isEmpty());
        // The notes moved.
        deck::NotesMaster m = deck::standardNotesMaster(d->pageSize());
        m.body = QRectF(0.2, 0.6, 0.5, 0.25);
        deck::setNotesMaster(*d, m);
        QVERIFY(deck::nearly(place(*d, "body", upright), m.body, 1e-4));
        QVERIFY(deck::nearly(place(*d, "ftr", upright), footer, 1e-4));
        // Slides of another shape.
        d = deck::importPresentation(file, &err);
        d->setup.size = d->setup.sheet = QSizeF(720, 540);
        const QRectF now = place(*d, "sldImg", upright);
        QVERIFY2(std::abs(now.width() * 540 / (now.height() * 720) - 720.0 / 540.0) < 0.01, "the slide's place has the slide's shape");
        QVERIFY(deck::nearly(place(*d, "body", upright), body, 1e-4));
        // The page on its side.
        d = deck::importPresentation(file, &err);
        deck::setNotesPortrait(*d, false);
        for (const char *type : {"hdr", "ftr", "sldNum", "sldImg", "body"}) {
            const QRectF r = place(*d, type, across);
            QVERIFY2(!r.isEmpty() && r.right() < 1.001 && r.bottom() < 1.001, type);
        }
        QVERIFY(deck::nearly(place(*d, "ftr", across), footer, 1e-4));
    }

    // A notes master that can't be kept whole is said to be so when the file is opened, and the file saved is sound: one with a link that leads nowhere, and one a byte over the size that is kept.
    void aNotesMasterThatIsNotKeptIsSaid()
    {
        QString err, why;
        QByteArray master, theme, png;
        const QByteArray file = withAChangedNotesMaster(&master, &theme, &png, &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        const QString name = QStringLiteral("ppt/notesMasters/notesMaster1.xml");
        const qsizetype most = qsizetype(4) << 20;
        auto padded = [&](qsizetype size) {
            return withPart(file, name, [&](const QByteArray &xml) { return QByteArray(xml).replace("</p:notesMaster>", "<!--" + QByteArray(size - xml.size() - 7, 'x') + "--></p:notesMaster>"); });
        };
        struct Case {
            const char *what;
            QByteArray file;
            bool kept;
        };
        const Case cases[] = {{"as it is", file, true},
                              {"at the limit", padded(most), true},
                              {"over the limit", padded(most + 1), false},
                              {"a link that leads nowhere", withPart(file, name, [](const QByteArray &xml) { return QByteArray(xml).replace("r:embed=\"rId9\"", "r:embed=\"rId99\""); }), false}};
        for (const Case &c : cases) {
            QVERIFY2(!c.file.isEmpty(), c.what);
            err.clear();
            auto d = deck::importPresentation(c.file, &err);
            QVERIFY2(d, c.what);
            QVERIFY2(err.contains(QLatin1String("notes master")) != c.kept, qPrintable(QLatin1String(c.what) + QStringLiteral(": ") + err));
            Exported e;
            QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &why), qPrintable(why));
            QVERIFY2(packageProblem(e).isEmpty(), qPrintable(QLatin1String(c.what) + QStringLiteral(": ") + packageProblem(e)));
            QVERIFY2(e.zip.value(name).contains("OurOwnBox") == c.kept, c.what);
        }
    }

    // A kept master and its theme are written with the font names they had, and give the same master when the file is saved, opened, and saved again.
    void aKeptNotesMasterIsTheSameHoweverOftenItIsSaved()
    {
        QString err, why;
        QByteArray master, theme, png;
        QByteArray file = withAChangedNotesMaster(&master, &theme, &png, &err);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        // (a font this program otherwise writes under another name)
        const QString name = QStringLiteral("ppt/notesMasters/notesMaster1.xml");
        Exported e;
        QVERIFY(unpack(file, &e, &why));
        const QString themeName = relationshipTargets(e, QLatin1Char('/') + name, QStringLiteral("/theme")).value(0).mid(1);
        auto named = [](const QByteArray &xml) { return QByteArray(xml).replace("typeface=\"+mn-lt\"", "typeface=\"Carlito\"").replace("<a:minorFont><a:latin typeface=\"", "<a:minorFont><a:latin panose=\"020F0502020204030204\" typeface=\"Carlito\"/><a:font script=\"Zzzz\" typeface=\""); };
        file = withPart(withPart(file, name, named), themeName, named);
        QVERIFY(unpack(file, &e, &why));
        const QByteArray masterThen = e.zip.value(name), themeThen = e.zip.value(themeName);
        QVERIFY(masterThen.contains("Carlito") && themeThen.contains("Carlito"));
        for (int round = 0; round < 3; ++round) {
            auto d = deck::importPresentation(file, &err);
            QVERIFY2(d, qPrintable(err));
            file = deck::exportPresentation(*d, &err);
            QVERIFY2(unpack(file, &e, &why), qPrintable(why));
            QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
            QCOMPARE(e.zip.value(name), masterThen);
            QCOMPARE(e.zip.value(relationshipTargets(e, QLatin1Char('/') + name, QStringLiteral("/theme")).value(0).mid(1)), themeThen);
        }
    }

    // A presentation made here writes the standard notes master, and goes on doing so when it is opened again; its notes master has the presentation's theme, which it follows when that is changed. A theme
    // of the notes master's own stays.
    void theNotesMasterOfAPresentationMadeHereFollowsItsTheme()
    {
        const QString name = QStringLiteral("ppt/notesMasters/notesMaster1.xml");
        QString err, why;
        auto themes = [&](const Document &d) {
            Exported e;
            if (!unpack(deck::exportPresentation(d, &err), &e, &why) || !packageProblem(e).isEmpty()) return QList<QByteArray>();
            QList<QByteArray> out;
            for (const QString &from : {QLatin1Char('/') + name, QStringLiteral("/ppt/slideMasters/slideMaster1.xml")}) out << e.zip.value(relationshipTargets(e, from, QStringLiteral("/theme")).value(0).mid(1));
            return out;
        };
        auto d = deck::newPresentation();
        d->props.modified = QDateTime(QDate(2020, 3, 3), QTime(12, 0), QTimeZone::utc());
        const QByteArray file = deck::exportPresentation(*d, &err);
        Exported first, second;
        QVERIFY2(unpack(file, &first, &why), qPrintable(why));
        QCOMPARE(QString::fromLatin1(QCryptographicHash::hash(first.zip.value(name), QCryptographicHash::Sha256).toHex()), QStringLiteral("e3720205f5b6a3a9d418c9a26b498729d162a732397388d19260e600e505cdb6"));   // (the standard notes master, to the byte)
        auto back = deck::importPresentation(file, &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY2(unpack(deck::exportPresentation(*back, &err), &second, &why), qPrintable(why));
        QCOMPARE(second.zip.value(name), first.zip.value(name));

        const auto ember = deck::themePresentation(deck::builtinThemeIndex(QStringLiteral("Ember")));
        const QList<QByteArray> before = themes(*back);
        QVERIFY2(before.size() == 2, qPrintable(why));
        QVERIFY(deck::applyThemeToAll(*back, *ember));
        const QList<QByteArray> after = themes(*back);
        QVERIFY2(after.size() == 2, qPrintable(why));
        QVERIFY(after[0] != before[0]);
        QCOMPARE(after[0], after[1]);

        QByteArray master, own, png;
        auto withOwn = deck::importPresentation(withAChangedNotesMaster(&master, &own, &png, &err), &err);
        QVERIFY(withOwn && deck::applyThemeToAll(*withOwn, *ember));
        QCOMPARE(themes(*withOwn).value(0), own);
    }

    // A place in a group of the notes master is written in the group's own space, and one that is not moved stays as it was when the page is turned.
    void aPlaceInAGroupOfAKeptNotesMasterIsWrittenInTheGroupsSpace()
    {
        QString err, why;
        QByteArray master, theme, png;
        const QString name = QStringLiteral("ppt/notesMasters/notesMaster1.xml");
        // (the group stands at 1,000,000 and is half the size of its space, which begins at 200,000)
        const QByteArray file = withPart(withAChangedNotesMaster(&master, &theme, &png, &err), name, [](const QByteArray &xml) {
            QString s = QString::fromUtf8(xml);
            const int from = int(s.lastIndexOf(QLatin1String("<p:sp>"), s.indexOf(QLatin1String("type=\"ftr\"")))), to = int(s.indexOf(QLatin1String("</p:sp>"), from)) + 7;
            const QString footer = s.mid(from, to - from);
            s.replace(from, to - from, QStringLiteral("<p:grpSp><p:nvGrpSpPr><p:cNvPr id=\"95\" name=\"Group\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr><a:xfrm><a:off x=\"1000000\" y=\"1000000\"/>"
                                                       "<a:ext cx=\"2000000\" cy=\"2000000\"/><a:chOff x=\"200000\" y=\"200000\"/><a:chExt cx=\"4000000\" cy=\"4000000\"/></a:xfrm></p:grpSpPr>") + footer + QStringLiteral("</p:grpSp>"));
            return s.toUtf8();
        });
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        auto footerOf = [&](const Document &d) {
            Exported e;
            if (!unpack(deck::exportPresentation(d, &err), &e, &why) || !(why = packageProblem(e)).isEmpty()) return QString();
            return placeXml(QString::fromUtf8(e.zip.value(name)), "ftr");
        };
        auto number = [](const QString &xml, const char *attribute) { return QRegularExpression(QStringLiteral("\\b%1=\"(-?\\d+)\"").arg(QLatin1String(attribute))).match(xml.mid(xml.indexOf(QLatin1String("<a:off")))).captured(1).toLongLong(); };
        auto d = deck::importPresentation(file, &err);
        QVERIFY2(d, qPrintable(err));
        const QString before = footerOf(*d);
        QVERIFY2(!before.isEmpty(), qPrintable(why));
        deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        m.footer = QRectF(0.5, 0.5, 0.25, 0.1);
        deck::setNotesMaster(*d, m);
        const QString moved = footerOf(*d);
        QVERIFY2(!moved.isEmpty(), qPrintable(why));
        // (270 and 360 points across and down are 3,429,000 and 4,572,000 units on the page)
        QCOMPARE(number(moved, "x"), 200000 + (3429000 - 1000000) * 2);
        QCOMPARE(number(moved, "y"), 200000 + (4572000 - 1000000) * 2);
        QCOMPARE(number(moved, "cx"), 1714500 * 2);
        QCOMPARE(number(moved, "cy"), 914400 * 2);
        d = deck::importPresentation(file, &err);
        deck::setNotesPortrait(*d, false);
        const QString turned = footerOf(*d);
        QVERIFY2(!turned.isEmpty(), qPrintable(why));
        for (const char *a : {"x", "y", "cx", "cy"}) QCOMPARE(number(turned, a), number(before, a));
    }

    // A handout master the file had is kept as it was: its places, background, and other shapes stay, and only the hf element and the texts the person changed are written new. One
    // is made only when the file had none and the person chose a header and footer.
    void aHandoutMasterOfTheFileIsKeptAndOnlyItsHeaderAndFooterChange()
    {
        // A file with a customized handout master: made from an export, with a shape of its own and a background color put in.
        auto d = deck::newPresentation();
        deck::PrintHeaderFooter hf;
        hf.header = true;
        hf.headerText = QStringLiteral("Original header");
        hf.footer = true;
        hf.footerText = QStringLiteral("Original footer");
        deck::setPrintHeaderFooter(*d, deck::PrintedPages::Handouts, hf);
        QString err;
        Exported first;
        QString why;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &first, &why), qPrintable(why));
        const QString name = QStringLiteral("ppt/handoutMasters/handoutMaster1.xml");
        QString custom = QString::fromUtf8(first.zip.value(name));
        QVERIFY(custom.contains(QLatin1String("<p:bgRef idx=\"1001\">")));
        custom.replace(QRegularExpression(QStringLiteral("<p:bg>.*</p:bg>")), QStringLiteral("<p:bg><p:bgPr><a:solidFill><a:srgbClr val=\"FFEEDD\"/></a:solidFill><a:effectLst/></p:bgPr></p:bg>"));
        custom.replace(QStringLiteral("</p:spTree>"), QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"99\" name=\"OurOwnShape\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x=\"100\" y=\"100\"/><a:ext cx=\"500000\" cy=\"500000\"/></a:xfrm>"
                                                                  "<a:prstGeom prst=\"ellipse\"><a:avLst/></a:prstGeom></p:spPr></p:sp></p:spTree>"));
        // It has a theme of its own and a picture of its own.
        const QString themeName = relationshipTargets(first, QStringLiteral("/ppt/handoutMasters/handoutMaster1.xml"), QStringLiteral("/theme")).value(0).mid(1);
        QVERIFY(!themeName.isEmpty());
        QByteArray ownTheme = first.zip.value(themeName);
        ownTheme.replace("</a:theme>", "<!--HANDOUT-OWN-THEME--></a:theme>");
        QImage picture(3, 2, QImage::Format_RGB32);
        picture.fill(QColor(12, 200, 99));
        QByteArray png;
        QBuffer pngBuffer(&png);
        pngBuffer.open(QIODevice::WriteOnly);
        picture.save(&pngBuffer, "PNG");
        const QString relsName = QStringLiteral("ppt/handoutMasters/_rels/handoutMaster1.xml.rels");
        QString rels = QString::fromUtf8(first.zip.value(relsName));
        rels.replace(QStringLiteral("</Relationships>"), QStringLiteral("<Relationship Id=\"rId9\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"../media/handoutpic.png\"/></Relationships>"));
        custom.replace(QStringLiteral("</p:spTree>"), QStringLiteral("<p:pic><p:nvPicPr><p:cNvPr id=\"98\" name=\"OurPicture\"/><p:cNvPicPr/><p:nvPr/></p:nvPicPr><p:blipFill><a:blip r:embed=\"rId9\"/><a:stretch><a:fillRect/></a:stretch></p:blipFill>"
                                                                  "<p:spPr><a:xfrm><a:off x=\"200\" y=\"200\"/><a:ext cx=\"300000\" cy=\"300000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></p:spPr></p:pic></p:spTree>"));
        QString types = QString::fromUtf8(first.zip.value(QStringLiteral("[Content_Types].xml")));
        if (!types.contains(QLatin1String("Extension=\"png\"")))
            types.replace(QStringLiteral("</Types>"), QStringLiteral("<Default Extension=\"png\" ContentType=\"image/png\"/></Types>"));
        ZipWriter zip;
        for (auto it = first.zip.cbegin(); it != first.zip.cend(); ++it) {
            const QString key = it.key();
            zip.add(key, key == name ? custom.toUtf8() : key == themeName ? ownTheme : key == relsName ? rels.toUtf8() : key == QLatin1String("[Content_Types].xml") ? types.toUtf8() : it.value(), true);
        }
        zip.add(QStringLiteral("ppt/media/handoutpic.png"), png, true);
        const QByteArray file = zip.finish();

        // Read and written again with no change: the master is as it was, to the byte.
        auto read = deck::importPresentation(file, &err);
        QVERIFY2(read, qPrintable(err));
        Exported same;
        QVERIFY2(unpack(deck::exportPresentation(*read, &err), &same, &why), qPrintable(why));
        QVERIFY2(packageProblem(same).isEmpty(), qPrintable(packageProblem(same)));
        QCOMPARE(QString::fromUtf8(same.zip.value(name)), custom);
        // Its theme and its picture are still its own, and identical.
        auto ownedBy = [&](const Exported &e) {
            QStringList out;
            for (const QString &type : {QStringLiteral("/theme"), QStringLiteral("/image")})
                for (const QString &target : relationshipTargets(e, QStringLiteral("/ppt/handoutMasters/handoutMaster1.xml"), type)) out << QString::fromLatin1(e.zip.value(target.mid(1)).toBase64());
            return out;
        };
        QCOMPARE(ownedBy(same), (QStringList{QString::fromLatin1(ownTheme.toBase64()), QString::fromLatin1(png.toBase64())}));

        // The person changes the header and turns the footer off: the shape and the background stay.
        deck::PrintHeaderFooter now = deck::printHeaderFooter(*read, deck::PrintedPages::Handouts);
        QVERIFY(now.header && now.footer);
        now.headerText = QStringLiteral("New header");
        now.footer = false;
        deck::setPrintHeaderFooter(*read, deck::PrintedPages::Handouts, now);
        Exported edited;
        QVERIFY2(unpack(deck::exportPresentation(*read, &err), &edited, &why), qPrintable(why));
        QVERIFY2(packageProblem(edited).isEmpty(), qPrintable(packageProblem(edited)));
        const QString out = QString::fromUtf8(edited.zip.value(name));
        QVERIFY2(out.contains(QLatin1String("OurOwnShape")) && out.contains(QLatin1String("FFEEDD")), qPrintable(out));
        QVERIFY(out.contains(QLatin1String("New header")) && !out.contains(QLatin1String("Original header")));
        QCOMPARE(ownedBy(edited), ownedBy(same));
        QVERIFY(out.contains(QLatin1String("OurPicture")));
        QVERIFY(out.contains(QLatin1String("Original footer")));   // (its text was not touched: only the footer's switch)
        QVERIFY2(out.contains(QRegularExpression(QStringLiteral("<p:hf[^>]*ftr=\"0\""))), qPrintable(out));
        auto back = deck::importPresentation(deck::exportPresentation(*read, &err), &err);
        QVERIFY(back);
        QVERIFY(deck::printHeaderFooter(*back, deck::PrintedPages::Handouts) == now);

        // A presentation saved by version 0.61 holds the links with their parts in them, and a theme without the pictures it names: every link of the .pptx leads to a part, and the picture is there.
        auto old = [&](bool themeNamesPictures) {
            auto read = deck::importPresentation(file, &err);
            const QJsonObject kept = read->appData.take(QStringLiteral("handoutMasterParts")).toObject(), parts = kept.value(QStringLiteral("parts")).toObject();
            QJsonArray rels;
            for (const QJsonValue &v : kept.value(QStringLiteral("links")).toArray()) {
                QJsonObject link = v.toObject();
                const QJsonObject part = parts.value(link.value(QStringLiteral("target")).toString()).toObject();
                QByteArray data = QByteArray::fromBase64(part.value(QStringLiteral("data")).toString().toLatin1());
                if (themeNamesPictures && link.value(QStringLiteral("type")).toString().endsWith(QLatin1String("/theme")))
                    data.replace("</a:theme>", "<a:extLst><a:ext uri=\"{1}\"><a:blip xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:embed=\"rId1\"/></a:ext></a:extLst></a:theme>");
                link[QStringLiteral("contentType")] = part.value(QStringLiteral("type"));
                link[QStringLiteral("data")] = QString::fromLatin1(data.toBase64());
                rels.append(link);
            }
            read->appData[QStringLiteral("handoutMasterRels")] = rels;
            auto opened = std::make_unique<Document>();
            opened->fromJson(read->toJson());
            return opened;
        };
        Exported fromOld;
        QVERIFY2(unpack(deck::exportPresentation(*old(false), &err), &fromOld, &why), qPrintable(why));
        QVERIFY2(packageProblem(fromOld).isEmpty(), qPrintable(packageProblem(fromOld)));
        QCOMPARE(QString::fromUtf8(fromOld.zip.value(name)), custom);
        QCOMPARE(ownedBy(fromOld), ownedBy(same));
        Exported fromBroken;
        QVERIFY2(unpack(deck::exportPresentation(*old(true), &err), &fromBroken, &why), qPrintable(why));
        QVERIFY2(packageProblem(fromBroken).isEmpty(), qPrintable(packageProblem(fromBroken)));
        QCOMPARE(QString::fromUtf8(fromBroken.zip.value(name)), custom);
        QCOMPARE(ownedBy(fromBroken).value(1), ownedBy(same).value(1));   // (the picture)
        const QStringList newTheme = relationshipTargets(fromBroken, QStringLiteral("/ppt/handoutMasters/handoutMaster1.xml"), QStringLiteral("/theme"));
        QCOMPARE(int(newTheme.size()), 1);
        QVERIFY(!fromBroken.zip.value(newTheme[0].mid(1)).contains("r:embed"));

        // A file with no handout master gets none made until a choice is.
        auto none = deck::newPresentation();
        Exported plain;
        QVERIFY(unpack(deck::exportPresentation(*none, &err), &plain, &why));
        QVERIFY(!plain.zip.contains(name));
    }

    // A new presentation is written as a whole package: every part has its
    // type, every link leads to a part, and the main part, its master, the
    // layouts, the slides, and the notes are chained as the presentation
    // program chains them.
    void exportWritesACompletePackage()
    {
        auto d = deck::newPresentation();
        d->props.title = QStringLiteral("Quarterly results");
        d->storyDoc(d->pages[0]->notesStoryId)->setPlainText(QStringLiteral("Say hello first"));
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("twoObj")));
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
        d->pages[2]->hidden = true;
        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QString why;
        QVERIFY2(unpack(bytes, &e, &why), qPrintable(why));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));

        QCOMPARE(e.pkg.mainPart(), QStringLiteral("/ppt/presentation.xml"));
        QCOMPARE(e.pkg.contentType(QStringLiteral("/ppt/presentation.xml")), QStringLiteral("application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"));
        const QStringList names = e.pkg.partNames();
        for (const char *n : {"/ppt/presProps.xml", "/ppt/viewProps.xml", "/ppt/tableStyles.xml", "/ppt/theme/theme1.xml", "/ppt/slideMasters/slideMaster1.xml",
                              "/ppt/notesMasters/notesMaster1.xml", "/ppt/slides/slide3.xml", "/ppt/slideLayouts/slideLayout9.xml", "/ppt/notesSlides/notesSlide1.xml",
                              "/docProps/core.xml", "/docProps/app.xml", "/docProps/thumbnail.jpeg"})
            QVERIFY2(names.contains(QLatin1String(n)), n);
        QCOMPARE(int(names.filter(QRegularExpression(QStringLiteral("^/ppt/slides/slide\\d+\\.xml$"))).size()), 3);
        QCOMPARE(int(names.filter(QRegularExpression(QStringLiteral("^/ppt/slideLayouts/slideLayout\\d+\\.xml$"))).size()), 9);
        QCOMPARE(int(names.filter(QRegularExpression(QStringLiteral("^/ppt/notesSlides/"))).size()), 1);   // only the first slide has notes
        QCOMPARE(e.pkg.contentType(QStringLiteral("/ppt/slides/slide1.xml")), QStringLiteral("application/vnd.openxmlformats-officedocument.presentationml.slide+xml"));
        QCOMPARE(e.pkg.contentType(QStringLiteral("/ppt/slideLayouts/slideLayout1.xml")), QStringLiteral("application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"));
        QCOMPARE(e.pkg.contentType(QStringLiteral("/ppt/slideMasters/slideMaster1.xml")), QStringLiteral("application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"));
        QCOMPARE(e.pkg.contentType(QStringLiteral("/ppt/theme/theme1.xml")), QStringLiteral("application/vnd.openxmlformats-officedocument.theme+xml"));
        QCOMPARE(e.pkg.contentType(QStringLiteral("/docProps/thumbnail.jpeg")), QStringLiteral("image/jpeg"));

        // The chains: presentation to master, slides in order, notes master; master to layouts and theme.
        const QString pres = QStringLiteral("/ppt/presentation.xml");
        QCOMPARE(relationshipTargets(e, pres, QStringLiteral("/slideMaster")), QStringList{QStringLiteral("/ppt/slideMasters/slideMaster1.xml")});
        QCOMPARE(relationshipTargets(e, pres, QStringLiteral("/slide")),
                 (QStringList{QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/ppt/slides/slide2.xml"), QStringLiteral("/ppt/slides/slide3.xml")}));
        QCOMPARE(relationshipTargets(e, pres, QStringLiteral("/notesMaster")), QStringList{QStringLiteral("/ppt/notesMasters/notesMaster1.xml")});
        for (const char *type : {"/presProps", "/viewProps", "/theme", "/tableStyles"}) QCOMPARE(int(e.pkg.relationshipsOfType(pres, QLatin1String(type)).size()), 1);
        const QString master = QStringLiteral("/ppt/slideMasters/slideMaster1.xml");
        const QStringList layoutParts = relationshipTargets(e, master, QStringLiteral("/slideLayout"));
        QCOMPARE(int(layoutParts.size()), 9);
        QCOMPARE(int(e.pkg.relationshipsOfType(master, QStringLiteral("/theme")).size()), 1);
        for (const QString &l : layoutParts) QCOMPARE(relationshipTargets(e, l, QStringLiteral("/slideMaster")), QStringList{master});
        // Each slide stands on the layout of its type, in the order the master lists them.
        const QVector<MasterPage *> layouts = deck::layouts(*d);
        for (int i = 0; i < 3; ++i) {
            const QStringList on = relationshipTargets(e, QStringLiteral("/ppt/slides/slide%1.xml").arg(i + 1), QStringLiteral("/slideLayout"));
            QCOMPARE(int(on.size()), 1);
            QCOMPARE(on[0], layoutParts.value(int(layouts.indexOf(d->masterFor(*d->pages[i])))));
        }
        QCOMPARE(relationshipTargets(e, QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/notesSlide")), QStringList{QStringLiteral("/ppt/notesSlides/notesSlide1.xml")});
        QVERIFY(relationshipTargets(e, QStringLiteral("/ppt/slides/slide2.xml"), QStringLiteral("/notesSlide")).isEmpty());
        QCOMPARE(relationshipTargets(e, QStringLiteral("/ppt/notesSlides/notesSlide1.xml"), QStringLiteral("/notesMaster")), QStringList{QStringLiteral("/ppt/notesMasters/notesMaster1.xml")});
        QCOMPARE(relationshipTargets(e, QStringLiteral("/ppt/notesSlides/notesSlide1.xml"), QStringLiteral("/slide")), QStringList{QStringLiteral("/ppt/slides/slide1.xml")});
        QCOMPARE(int(e.pkg.relationshipsOfType(QStringLiteral("/ppt/notesMasters/notesMaster1.xml"), QStringLiteral("/theme")).size()), 1);
        // Master and notes master do not share a theme part.
        QVERIFY(relationshipTargets(e, QStringLiteral("/ppt/notesMasters/notesMaster1.xml"), QStringLiteral("/theme")) != relationshipTargets(e, master, QStringLiteral("/theme")));
        // The package's own links.
        QCOMPARE(int(e.pkg.relationshipsOfType(QStringLiteral("/"), QStringLiteral("/officeDocument")).size()), 1);
        QCOMPARE(int(e.pkg.relationshipsOfType(QStringLiteral("/"), QStringLiteral("/metadata/core-properties")).size()), 1);
        QCOMPARE(int(e.pkg.relationshipsOfType(QStringLiteral("/"), QStringLiteral("/extended-properties")).size()), 1);
        QCOMPARE(int(e.pkg.relationshipsOfType(QStringLiteral("/"), QStringLiteral("/metadata/thumbnail")).size()), 1);

        // What the properties say.
        const QString core = part(e, QStringLiteral("/docProps/core.xml")), app = part(e, QStringLiteral("/docProps/app.xml"));
        QVERIFY(core.contains(QStringLiteral("<dc:title>Quarterly results</dc:title>")));
        QVERIFY2(core.contains(QRegularExpression(QStringLiteral("<dcterms:created xsi:type=\"dcterms:W3CDTF\">\\d{4}-\\d\\d-\\d\\dT\\d\\d:\\d\\d:\\d\\dZ</dcterms:created>"))), qPrintable(core));
        QVERIFY(core.contains(QStringLiteral("<dcterms:modified xsi:type=\"dcterms:W3CDTF\">")));
        QVERIFY(app.contains(QStringLiteral("<Application>JeffOffice</Application>")));
        QVERIFY(app.contains(QStringLiteral("<Slides>3</Slides>")));
        QVERIFY(app.contains(QStringLiteral("<Notes>1</Notes>")));
        QVERIFY(app.contains(QStringLiteral("<HiddenSlides>1</HiddenSlides>")));
        // The thumbnail is the first slide, 256 pixels across.
        const QImage thumb = QImage::fromData(e.zip.value(QStringLiteral("docProps/thumbnail.jpeg")));
        QCOMPARE(thumb.width(), 256);
        QVERIFY(std::abs(thumb.height() - 144) <= 1);
    }

    // The comment parts a deck with comments saves are exactly what they were before the comments moved to the shared library: the same parts, byte for byte.
    void commentPartsAreAsTheyWere()
    {
        auto d = deck::newPresentation();
        const comments::CommentAuthor pat{QStringLiteral("Pat Doe"), QStringLiteral("PD")}, lee{QStringLiteral("Lee Roy"), QStringLiteral("LR")};
        const QDateTime noon(QDate(2026, 10, 12), QTime(12, 0, 5, 125), QTimeZone::UTC);
        const QString first = comments::addComment(*d->pages[0], pat, QStringLiteral("Check the numbers"), QPointF(100.5, 40.25), noon);
        comments::addReply(*d->pages[0], first, lee, QStringLiteral("Agreed"), noon.addSecs(90));
        comments::resolveComment(*d->pages[0], first);
        comments::addComment(*d->pages[0], lee, QStringLiteral("Second"), QPointF(300, 200), noon.addSecs(120));
        QString err;
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        QString got;
        for (auto it = e.zip.cbegin(); it != e.zip.cend(); ++it)
            if (it.key().contains(QLatin1String("omment"))) got += it.key() + QLatin1Char('\n') + QString::fromUtf8(it.value()) + QLatin1Char('\n');
        QVERIFY(!got.isEmpty());
        // (the dates and the zone are the computer's: left out of the comparison)
        got.replace(QRegularExpression(QStringLiteral(" dt=\"[^\"]*\"")), QStringLiteral(" dt=\"T\""));
        got.replace(QRegularExpression(QStringLiteral("timeZoneBias=\"[^\"]*\"")), QStringLiteral("timeZoneBias=\"Z\""));
        // As the parts were written before the comments moved to libs/page (captured then, with the same deck).
        const QString before = QString::fromUtf8(
            "ppt/commentAuthors.xml\n"
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<p:cmAuthorLst xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"><p:cmAuthor id=\"0\" name=\"Pat Doe\" initials=\"PD\" lastIdx=\"1\" clrIdx=\"0\"/><p:cmAuthor id=\"1\" name=\"Lee Roy\" initials=\"LR\" lastIdx=\"2\" clrIdx=\"1\"/></p:cmAuthorLst>\n"
            "ppt/comments/comment1.xml\n"
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<p:cmLst xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"><p:cm authorId=\"0\" dt=\"T\" idx=\"1\"><p:pos x=\"804\" y=\"322\"/><p:text>Check the numbers</p:text><p:extLst><p:ext uri=\"{C676402C-5697-4E1C-873F-D02D1690AC5C}\"><p15:threadingInfo xmlns:p15=\"http://schemas.microsoft.com/office/powerpoint/2012/main\" timeZoneBias=\"Z\"/></p:ext><p:ext uri=\"{7C0E3E5B-5A0B-4B52-9D6E-2F1A8E4C9B21}\"><jo:done xmlns:jo=\"http://jeffoffice.com/ns/deck/comments\" val=\"1\"/></p:ext></p:extLst></p:cm><p:cm authorId=\"1\" dt=\"T\" idx=\"1\"><p:pos x=\"804\" y=\"322\"/><p:text>Agreed</p:text><p:extLst><p:ext uri=\"{C676402C-5697-4E1C-873F-D02D1690AC5C}\"><p15:threadingInfo xmlns:p15=\"http://schemas.microsoft.com/office/powerpoint/2012/main\" timeZoneBias=\"Z\"><p15:parentCm authorId=\"0\" idx=\"1\"/></p15:threadingInfo></p:ext></p:extLst></p:cm><p:cm authorId=\"1\" dt=\"T\" idx=\"2\"><p:pos x=\"2400\" y=\"1600\"/><p:text>Second</p:text><p:extLst><p:ext uri=\"{C676402C-5697-4E1C-873F-D02D1690AC5C}\"><p15:threadingInfo xmlns:p15=\"http://schemas.microsoft.com/office/powerpoint/2012/main\" timeZoneBias=\"Z\"/></p:ext></p:extLst></p:cm></p:cmLst>\n");
        QCOMPARE(got, before);
    }

    // Each part's elements follow the schema's sequence, the ids that must be
    // unique are, and the slide size says what it is.
    void exportWritesElementsInSchemaOrder()
    {
        QString err;
        auto d = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));

        const QByteArray pres = e.zip.value(QStringLiteral("ppt/presentation.xml"));
        QStringList names = childNames(pres);
        QVERIFY2(inSequence(names, {"sldMasterIdLst", "notesMasterIdLst", "handoutMasterIdLst", "sldIdLst", "sldSz", "notesSz", "smartTags", "embeddedFontLst", "custShowLst",
                                    "photoAlbum", "custDataLst", "kinsoku", "defaultTextStyle", "modifyVerifier", "extLst"}), qPrintable(names.join(' ')));
        for (const char *required : {"sldMasterIdLst", "sldIdLst", "sldSz", "notesSz", "defaultTextStyle"}) QVERIFY2(names.contains(QLatin1String(required)), required);
        QVERIFY2(inSequence(childNames(e.zip.value(QStringLiteral("ppt/slideMasters/slideMaster1.xml"))), {"cSld", "clrMap", "sldLayoutIdLst", "transition", "timing", "hf", "txStyles", "extLst"}), "master");
        QCOMPARE(childNames(e.zip.value(QStringLiteral("ppt/slideMasters/slideMaster1.xml"))).mid(0, 2), (QStringList{"cSld", "clrMap"}));
        for (const QString &l : {QStringLiteral("ppt/slideLayouts/slideLayout1.xml"), QStringLiteral("ppt/slideLayouts/slideLayout2.xml")}) {
            names = childNames(e.zip.value(l));
            QVERIFY2(inSequence(names, {"cSld", "clrMapOvr", "transition", "timing", "hf", "extLst"}), qPrintable(l + ": " + names.join(' ')));
            QCOMPARE(names, (QStringList{"cSld", "clrMapOvr"}));
        }
        for (const QString &s : {QStringLiteral("ppt/slides/slide1.xml"), QStringLiteral("ppt/slides/slide2.xml")}) {
            names = childNames(e.zip.value(s));
            QVERIFY2(inSequence(names, {"cSld", "clrMapOvr", "transition", "timing", "extLst"}), qPrintable(s + ": " + names.join(' ')));
        }
        // The first slide's transition and timing follow its color mapping.
        QCOMPARE(childNames(e.zip.value(QStringLiteral("ppt/slides/slide1.xml"))), (QStringList{"cSld", "clrMapOvr", "transition", "timing"}));
        QCOMPARE(childNames(e.zip.value(QStringLiteral("ppt/slides/slide2.xml"))), (QStringList{"cSld", "clrMapOvr"}));
        QVERIFY(inSequence(childNames(e.zip.value(QStringLiteral("ppt/notesSlides/notesSlide1.xml"))), {"cSld", "clrMapOvr", "extLst"}));
        QVERIFY(inSequence(childNames(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml"))), {"cSld", "clrMap", "hf", "notesStyle", "extLst"}));
        // A shape tree starts with its group's properties, after the background.
        for (const QString &s : {QStringLiteral("ppt/slides/slide1.xml"), QStringLiteral("ppt/slides/slide2.xml"), QStringLiteral("ppt/slideMasters/slideMaster1.xml"), QStringLiteral("ppt/slideLayouts/slideLayout1.xml")}) {
            QDomDocument dom;
            const QDomElement cSld = office::child(rootOf(e.zip.value(s), &dom), office::ns::P, QStringLiteral("cSld"));
            QStringList inside;
            for (const QDomElement &c : office::children(cSld)) inside << c.localName();
            QVERIFY2(inSequence(inside, {"bg", "spTree", "custDataLst", "controls", "extLst"}) && inside.contains(QStringLiteral("spTree")), qPrintable(s + ": " + inside.join(' ')));
            const QDomElement tree = office::child(cSld, office::ns::P, QStringLiteral("spTree"));
            const QVector<QDomElement> kids = office::children(tree);
            QVERIFY(kids.size() >= 2);
            QCOMPARE(kids[0].localName(), QStringLiteral("nvGrpSpPr"));
            QCOMPARE(kids[1].localName(), QStringLiteral("grpSpPr"));
        }

        // The ids: masters and layouts share one range from 2147483648 and none repeats; slides count from 256.
        QDomDocument dom;
        const QDomElement root = rootOf(pres, &dom);
        QSet<qint64> ids;
        for (const QDomElement &m : office::children(office::child(root, office::ns::P, QStringLiteral("sldMasterIdLst")))) ids << office::attr(m, QStringLiteral("id")).toLongLong();
        QDomDocument masterDom;
        const QDomElement master = rootOf(e.zip.value(QStringLiteral("ppt/slideMasters/slideMaster1.xml")), &masterDom);
        const QVector<QDomElement> layoutIds = office::children(office::child(master, office::ns::P, QStringLiteral("sldLayoutIdLst")));
        QCOMPARE(int(layoutIds.size()), 2);
        for (const QDomElement &l : layoutIds) ids << office::attr(l, QStringLiteral("id")).toLongLong();
        QCOMPARE(int(ids.size()), 3);
        for (qint64 id : std::as_const(ids)) QVERIFY(id >= 2147483648LL && id <= 4294967295LL);
        QStringList slideIds;
        for (const QDomElement &s : office::children(office::child(root, office::ns::P, QStringLiteral("sldIdLst")))) slideIds << office::attr(s, QStringLiteral("id"));
        QCOMPARE(slideIds, (QStringList{"256", "257"}));
        // The master's layouts are the ones the layout parts are, in order.
        QCOMPARE(layoutIds[0].attributeNS(QString::fromLatin1(office::ns::R.data()), QStringLiteral("id")), e.pkg.relationshipsOfType(QStringLiteral("/ppt/slideMasters/slideMaster1.xml"), QStringLiteral("/slideLayout"))[0].id);

        // The size: widescreen says no type; the standard 4:3 slide says screen4x3.
        QDomElement sz = office::child(root, office::ns::P, QStringLiteral("sldSz"));
        QCOMPARE(sz.attribute(QStringLiteral("cx")), QStringLiteral("12192000"));
        QCOMPARE(sz.attribute(QStringLiteral("cy")), QStringLiteral("6858000"));
        QVERIFY(!sz.hasAttribute(QStringLiteral("type")));
        const QDomElement notesSz = office::child(root, office::ns::P, QStringLiteral("notesSz"));
        QCOMPARE(notesSz.attribute(QStringLiteral("cx")), QStringLiteral("6858000"));
        QCOMPARE(notesSz.attribute(QStringLiteral("cy")), QStringLiteral("9144000"));
        deck::setSlideSize(*d, QSizeF(deck::kStandardWidth, deck::kStandardHeight));
        Exported small;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &small, &err), qPrintable(err));
        QDomDocument smallDom;
        sz = office::child(rootOf(small.zip.value(QStringLiteral("ppt/presentation.xml")), &smallDom), office::ns::P, QStringLiteral("sldSz"));
        QCOMPARE(sz.attribute(QStringLiteral("cx")), QStringLiteral("9144000"));
        QCOMPARE(sz.attribute(QStringLiteral("cy")), QStringLiteral("6858000"));
        QCOMPARE(sz.attribute(QStringLiteral("type")), QStringLiteral("screen4x3"));
        QVERIFY2(packageProblem(small).isEmpty(), qPrintable(packageProblem(small)));
    }

    // Exported and read back, the slides are the same slides: their order,
    // layouts, hidden flags, and backgrounds, the notes, and what the reader
    // keeps (transition, timing, frames) as it was, and the shapes and the text in them.
    void exportRoundTripKeepsTheSlides()
    {
        QString err;
        auto d = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY2(err.isEmpty(), qPrintable(err));

        QCOMPARE(back->pageSize(), d->pageSize());
        QCOMPARE(back->setup.sizeName, d->setup.sizeName);
        QCOMPARE(int(back->pages.size()), 2);
        QCOMPARE(deck::layouts(*back).size(), deck::layouts(*d).size());
        for (int i = 0; i < 2; ++i) {
            QCOMPARE(back->masterFor(*back->pages[i])->name, d->masterFor(*d->pages[i])->name);
            QCOMPARE(deck::layoutType(*back->masterFor(*back->pages[i])), deck::layoutType(*d->masterFor(*d->pages[i])));
            QCOMPARE(back->pages[i]->hidden, d->pages[i]->hidden);
            QCOMPARE(back->pages[i]->showMasterItems, d->pages[i]->showMasterItems);
        }
        QVERIFY(!back->pages[0]->hidden);
        QVERIFY(back->pages[1]->hidden);
        QVERIFY(!back->pages[1]->showMasterItems);
        QCOMPARE(back->pages[1]->background.type, Fill::Solid);
        QCOMPARE(back->pages[1]->background.color.rgbValue(), QColor(0x11, 0x22, 0x33));
        QCOMPARE(back->pages[0]->background.type, Fill::NoFill);
        // The layouts keep their names, and the Title Slide layout hides the master's graphics.
        QCOMPARE(back->masters[1]->name, QStringLiteral("Title Slide"));
        QVERIFY(!back->masters[1]->showMasterItems);
        QCOMPARE(back->masters[2]->name, QStringLiteral("Title and Content"));
        QVERIFY(back->masters[2]->showMasterItems);
        QCOMPARE(back->masters[0]->name, d->masters[0]->name);

        // What the reader keeps comes back as it was kept.
        QCOMPARE(back->pages[0]->props.value(QStringLiteral("transitionXml")).toString(), d->pages[0]->props.value(QStringLiteral("transitionXml")).toString());
        QVERIFY(!back->pages[0]->props.value(QStringLiteral("transitionXml")).toString().isEmpty());
        QCOMPARE(back->pages[0]->props.value(QStringLiteral("timingXml")).toString(), d->pages[0]->props.value(QStringLiteral("timingXml")).toString());
        QVERIFY(!back->pages[0]->props.value(QStringLiteral("timingXml")).toString().isEmpty());
        QVERIFY(!back->pages[1]->props.contains(QStringLiteral("transitionXml")));
        const QJsonArray was = d->pages[0]->props.value(QStringLiteral("unread")).toArray(), now = back->pages[0]->props.value(QStringLiteral("unread")).toArray();
        QCOMPARE(int(was.size()), 1);
        QCOMPARE(now, was);
        QCOMPARE(back->appData.value(QStringLiteral("themeXml")), d->appData.value(QStringLiteral("themeXml")));
        QCOMPARE(back->appData.value(QStringLiteral("notesSize")), d->appData.value(QStringLiteral("notesSize")));
        QCOMPARE(deck::themeOf(*back).colors[4], deck::themeOf(*d).colors[4]);

        // The notes: a page for the first slide, none for the second.
        QCOMPARE(int(back->pages[0]->notesStoryId.isEmpty()), 0);
        QCOMPARE(deck::notesText(*back, *back->pages[0]), QStringLiteral("Say hello first\nThen the numbers"));
        QVERIFY(deck::notesText(*back, *back->pages[1]).isEmpty());
        // The shapes: the placeholders with their roles, the text, the picture.
        QCOMPARE(int(back->pages[0]->items.size()), int(d->pages[0]->items.size()));
        {
            QStringList roles, backRoles;
            for (const auto &it : d->pages[0]->items) roles << it->role;
            for (const auto &it : back->pages[0]->items) backRoles << it->role;
            QCOMPARE(backRoles, roles);
        }
        QCOMPARE(back->pages[0]->title, QStringLiteral("Quarterly results"));
    }

    // A new presentation, saved and opened again, is the presentation it was.
    void exportRoundTripOfANewPresentation()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("secHead")));
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("picTx")));
        d->pages[1]->hidden = true;
        deck::setSlideBackground(*d->pages[2], QColor(0x20, 0x40, 0x60));
        d->storyDoc(d->pages[2]->notesStoryId)->setPlainText(QStringLiteral("Third slide"));
        QString err;
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(back->pageSize(), QSizeF(960, 540));
        QCOMPARE(back->setup.sizeName, QStringLiteral("Widescreen"));
        QCOMPARE(int(back->pages.size()), 3);
        QStringList types, backTypes;
        for (int i = 0; i < 3; ++i) {
            types << deck::layoutType(*d->masterFor(*d->pages[i]));
            backTypes << deck::layoutType(*back->masterFor(*back->pages[i]));
        }
        QCOMPARE(backTypes, (QStringList{"title", "secHead", "picTx"}));
        QCOMPARE(backTypes, types);
        QCOMPARE(back->pages[1]->hidden, true);
        QCOMPARE(back->pages[2]->background.color.rgbValue(), QColor(0x20, 0x40, 0x60));
        // The nine layouts, over the one master, in their order, with the theme.
        QCOMPARE(int(deck::layouts(*back).size()), 9);
        QStringList layoutTypes, backLayoutTypes;
        for (MasterPage *l : deck::layouts(*d)) layoutTypes << deck::layoutType(*l);
        for (MasterPage *l : deck::layouts(*back)) backLayoutTypes << deck::layoutType(*l);
        QCOMPARE(backLayoutTypes, layoutTypes);
        QCOMPARE(deck::themeOf(*back).name, QStringLiteral("JeffOffice"));
        for (int i = 0; i < 12; ++i) QCOMPARE(deck::themeOf(*back).colors[i], deck::themeOf(*d).colors[i]);
        // The theme's font is the standard font a new presentation is drawn to (Calibri).
        QCOMPARE(deck::themeOf(*back).headingFont, QStringLiteral("Calibri"));
        QCOMPARE(deck::themeOf(*back).bodyFont, QStringLiteral("Calibri"));
        QCOMPARE(int(back->pages[0]->items.size()), 2);
        QCOMPARE(deck::notesText(*back, *back->pages[2]), QStringLiteral("Third slide"));
    }

    // What the reader kept that points at parts it did not keep, or at shapes
    // whose numbers it did not keep, is left out with a note, never written
    // as a link that leads nowhere.
    void exportLeavesOutWhatWouldPointNowhere()
    {
        Parts p = samplePptx();
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        const QString chart = QStringLiteral("<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=\"9\" name=\"Chart 8\"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr>"
                                             "<p:xfrm><a:off x=\"914400\" y=\"914400\"/><a:ext cx=\"3657600\" cy=\"1371600\"/></p:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\">"
                                             "<c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"rId9\"/></a:graphicData></a:graphic></p:graphicFrame>");
        xml.replace(QStringLiteral("</p:spTree>"), chart + QStringLiteral("</p:spTree>"));
        // An animation that aims at a shape that is not there, and a transition with a sound.
        xml.replace(QRegularExpression(QStringLiteral("<p:timing>.*</p:timing>")),
                    QStringLiteral("<p:timing><p:tnLst><p:par><p:cTn id=\"1\" dur=\"indefinite\" restart=\"never\" nodeType=\"tmRoot\"><p:childLst><p:set><p:cBhvr><p:cTn id=\"2\"/><p:tgtEl><p:spTgt spid=\"99\"/></p:tgtEl></p:cBhvr></p:set></p:childLst></p:cTn></p:par></p:tnLst></p:timing>"));
        xml.replace(QStringLiteral("<p:transition spd=\"med\"><p:fade/></p:transition>"),
                    QStringLiteral("<p:transition spd=\"med\"><p:fade/><p:sndAc><p:stSnd><p:snd r:embed=\"rId8\" name=\"chime.wav\"/></p:stSnd></p:sndAc></p:transition>"));
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(d->pages[0]->props.value(QStringLiteral("unread")).toArray().size()), 2);   // the unknown frame, and the chart

        QStringList skipped;
        const QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        const QString slide = part(e, QStringLiteral("/ppt/slides/slide1.xml"));
        QVERIFY(slide.contains(QStringLiteral("Cell &amp; &lt;1&gt;")));   // the frame has nothing to point at, and stays
        QVERIFY(!slide.contains(QStringLiteral("c:chart")));
        QVERIFY(!slide.contains(QStringLiteral("rId9")));
        QVERIFY(!slide.contains(QStringLiteral("<p:timing")));
        QVERIFY(!slide.contains(QStringLiteral("chime.wav")));
        // The transition stays, without its sound.
        QVERIFY(slide.contains(QStringLiteral("<p:fade/>")) && !slide.contains(QStringLiteral("sndAc")));
        int notes = 0;
        for (const QString &s : std::as_const(skipped))
            if (s.startsWith(QLatin1String("Slide 1"))) ++notes;
        QVERIFY2(notes >= 3, qPrintable(skipped.join('\n')));   // the chart, the animation, the transition
        // The shape number of the frame is not given to anything else on the slide.
        QDomDocument dom;
        QVERIFY(office::parseXml(slide.toUtf8(), &dom));
        QStringList ids;
        QVector<QDomElement> stack{dom.documentElement()};
        while (!stack.isEmpty()) {
            const QDomElement el = stack.takeLast();
            if (el.localName() == QLatin1String("cNvPr")) ids << el.attribute(QStringLiteral("id"));
            for (QDomElement c = el.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) stack << c;
        }
        QVERIFY(ids.contains(QStringLiteral("8")));
        QCOMPARE(int(QSet<QString>(ids.cbegin(), ids.cend()).size()), int(ids.size()));

        // An animation that aims at a frame that is kept, by the number the frame keeps, stays.
        QJsonObject props = d->pages[0]->props;
        props[QStringLiteral("timingXml")] = QStringLiteral("<p:timing xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"><p:tnLst><p:par><p:cTn id=\"1\" dur=\"indefinite\" nodeType=\"tmRoot\"><p:childTnLst>"
                                                           "<p:set><p:cBhvr><p:cTn id=\"2\"/><p:tgtEl><p:spTgt spid=\"8\"/></p:tgtEl></p:cBhvr></p:set></p:childTnLst></p:cTn></p:par></p:tnLst></p:timing>");
        props.remove(QStringLiteral("transitionXml"));
        d->pages[0]->props = props;
        const QByteArray kept = deck::exportPresentation(*d, &err);
        QVERIFY2(!kept.isEmpty(), qPrintable(err));
        Exported k;
        QVERIFY2(unpack(kept, &k, &err), qPrintable(err));
        QVERIFY(part(k, QStringLiteral("/ppt/slides/slide1.xml")).contains(QStringLiteral("<p:spTgt spid=\"8\"/>")));
    }

    // A trigger (effects that wait for a click on an object) goes through a save and an open as it was: the same object, the same effect.
    void exportKeepsTriggers()
    {
        auto d = deck::newPresentation();
        Page &slide = *d->pages[0];
        auto shape = [&](const char *name, double x) {
            auto s = std::make_shared<ShapeItem>();
            s->name = QString::fromLatin1(name);
            s->rect = QRectF(x, 400, 60, 40);
            s->fill = Fill::solid(ColorRef::rgb(Qt::red));
            slide.items.push_back(s);
            return deck::shapeNumber(slide, s->id);
        };
        const int a = shape("Clicked", 20), b = shape("Shown", 100);
        slide.props[QStringLiteral("timingXml")] = animTriggerTiming(animSteps({}), {{a, animFadeIn(b, 500)}});
        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const deck::Timeline tl = deck::timelineOf(*back->pages[0]);
        QCOMPARE(int(tl.triggers.size()), 1);
        int clicked = 0, shown = 0;
        for (const ItemPtr &it : back->pages[0]->items) {
            if (it->name == QLatin1String("Clicked")) clicked = it->sourceId;
            if (it->name == QLatin1String("Shown")) shown = it->sourceId;
        }
        QVERIFY(clicked > 0 && shown > 0);
        QCOMPARE(tl.triggers[0].shape, clicked);
        QCOMPARE(int(tl.triggers[0].effects.size()), 1);
        QCOMPARE(tl.triggers[0].effects[0].behaviors[0].target.shape, shown);
    }

    // A shape read from a file is written with the number it had, so an animation
    // that aims at it stays; one that is gone, and the new and copied ones, take
    // no number an animation could still aim at.
    void exportKeepsAnimationsOnShapesThatKeptTheirNumbers()
    {
        QString err;
        auto d = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(d, qPrintable(err));
        QMap<QString, int> numbers;
        for (const auto &it : d->pages[0]->items) numbers.insert(it->name, it->sourceId);
        QCOMPARE(numbers.value(QStringLiteral("TextBox 4")), 5);
        QCOMPARE(numbers.value(QStringLiteral("Rectangle 5")), 6);
        auto timingAt = [](const QStringList &targets) {
            QString sets;
            for (const QString &t : targets)
                sets += QStringLiteral("<p:set><p:cBhvr><p:cTn id=\"%1\"/><p:tgtEl><p:spTgt spid=\"%1\"/></p:tgtEl></p:cBhvr></p:set>").arg(t);
            return QStringLiteral("<p:timing xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"><p:tnLst><p:par><p:cTn id=\"1\" dur=\"indefinite\" nodeType=\"tmRoot\"><p:childTnLst>")
                + sets + QStringLiteral("</p:childTnLst></p:cTn></p:par></p:tnLst></p:timing>");
        };
        auto numbersIn = [](const QString &slide) {
            QMap<QString, QString> byName;
            QDomDocument dom;
            if (!office::parseXml(slide.toUtf8(), &dom)) return byName;
            QVector<QDomElement> stack{dom.documentElement()};
            while (!stack.isEmpty()) {
                const QDomElement el = stack.takeLast();
                if (el.localName() == QLatin1String("cNvPr")) byName.insert(el.attribute(QStringLiteral("name")), el.attribute(QStringLiteral("id")));
                for (QDomElement c = el.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) stack << c;
            }
            return byName;
        };
        d->pages[0]->props[QStringLiteral("timingXml")] = timingAt({QStringLiteral("5"), QStringLiteral("6")});
        d->pages[0]->props.remove(QStringLiteral("transitionXml"));
        QStringList skipped;
        QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        QString slide = part(e, QStringLiteral("/ppt/slides/slide1.xml"));
        QVERIFY(slide.contains(QStringLiteral("<p:spTgt spid=\"5\"/>")) && slide.contains(QStringLiteral("<p:spTgt spid=\"6\"/>")));
        QCOMPARE(numbersIn(slide).value(QStringLiteral("TextBox 4")), QStringLiteral("5"));
        QCOMPARE(numbersIn(slide).value(QStringLiteral("Rectangle 5")), QStringLiteral("6"));
        // And once read again they still have them.
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        QMap<QString, int> backNumbers;
        for (const auto &it : back->pages[0]->items) backNumbers.insert(it->name, it->sourceId);
        QCOMPARE(backNumbers.value(QStringLiteral("TextBox 4")), 5);
        QCOMPARE(backNumbers.value(QStringLiteral("Rectangle 5")), 6);

        // A shape added, and a copy of one, are written with numbers of their own.
        auto copy = d->pages[0]->items[3]->clone();
        copy->name = QStringLiteral("Copy");
        auto added = std::make_shared<ShapeItem>();
        added->name = QStringLiteral("Added");
        added->rect = QRectF(10, 10, 20, 20);
        d->pages[0]->items.push_back(copy);
        d->pages[0]->items.push_back(added);
        QVERIFY2(!(bytes = deck::exportPresentation(*d, &err)).isEmpty(), qPrintable(err));
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        slide = part(e, QStringLiteral("/ppt/slides/slide1.xml"));
        QVERIFY(slide.contains(QStringLiteral("<p:spTgt spid=\"5\"/>")));
        const QMap<QString, QString> ids = numbersIn(slide);
        QVERIFY(ids.value(QStringLiteral("Copy")) != QStringLiteral("5") && ids.value(QStringLiteral("Copy")) != QStringLiteral("6"));
        QVERIFY(!ids.value(QStringLiteral("Added")).isEmpty());
        QCOMPARE(int(QSet<QString>(ids.cbegin(), ids.cend()).size()), int(ids.size()));

        // With the shape an animation aims at gone, it goes with a note.
        for (auto it = d->pages[0]->items.begin(); it != d->pages[0]->items.end(); ++it)
            if ((*it)->name == QLatin1String("Rectangle 5")) {
                d->pages[0]->items.erase(it);
                break;
            }
        QVERIFY2(!(bytes = deck::exportPresentation(*d, &err, &skipped)).isEmpty(), qPrintable(err));
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        QVERIFY(!part(e, QStringLiteral("/ppt/slides/slide1.xml")).contains(QStringLiteral("<p:timing")));
        bool noted = false;
        for (const QString &s : std::as_const(skipped)) noted |= s.startsWith(QLatin1String("Slide 1")) && s.contains(QStringLiteral("animation"));
        QVERIFY2(noted, qPrintable(skipped.join('\n')));
    }

    // A movie and a sound a slide plays are kept: the copy the file holds is
    // written back byte for byte with its relationships, one outside stays a
    // link, and the timing that plays them stays with them. Timing that plays
    // a movie or sound on a shape that has none is left out with a note: the
    // presentation program refuses such a file.
    void exportKeepsMoviesAndSounds()
    {
        Parts p = samplePptx();
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        auto media = [](int id, const QString &name, const QString &nvPr) {
            return QStringLiteral("<p:pic><p:nvPicPr><p:cNvPr id=\"%1\" name=\"%2\"><a:hlinkClick r:id=\"\" action=\"ppaction://media\"/></p:cNvPr><p:cNvPicPr/><p:nvPr>%3</p:nvPr></p:nvPicPr>"
                                  "<p:blipFill><a:blip r:embed=\"rId2\"/><a:stretch><a:fillRect/></a:stretch></p:blipFill><p:spPr>").arg(id).arg(name, nvPr)
                + xfrm(0, 0, 1828800, 1371600) + QStringLiteral("<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></p:spPr></p:pic>");
        };
        xml.replace(QStringLiteral("</p:spTree>"),
                    media(20, QStringLiteral("Movie"), QStringLiteral("<a:videoFile r:link=\"rId4\"/><p:extLst><p:ext uri=\"{DAA4B4D4-6D71-4841-9C94-3DE7FCFB9230}\">"
                                                                      "<p14:media xmlns:p14=\"http://schemas.microsoft.com/office/powerpoint/2010/main\" r:embed=\"rId5\"/></p:ext></p:extLst>"))
                        + media(21, QStringLiteral("Sound"), QStringLiteral("<a:audioFile r:link=\"rId6\"/>")) + QStringLiteral("</p:spTree>"));
        auto plays = [](const char *kind, int id, int spid) {
            return QStringLiteral("<p:%1><p:cMediaNode vol=\"80000\"><p:cTn id=\"%2\" fill=\"hold\" display=\"0\"><p:stCondLst><p:cond delay=\"indefinite\"/></p:stCondLst></p:cTn>"
                                  "<p:tgtEl><p:spTgt spid=\"%3\"/></p:tgtEl></p:cMediaNode></p:%1>").arg(QLatin1String(kind)).arg(id).arg(spid);
        };
        xml.replace(QRegularExpression(QStringLiteral("<p:timing>.*</p:timing>")),
                    QStringLiteral("<p:timing><p:tnLst><p:par><p:cTn id=\"1\" dur=\"indefinite\" restart=\"never\" nodeType=\"tmRoot\"><p:childTnLst>")
                        + plays("video", 2, 20) + plays("audio", 3, 21) + QStringLiteral("</p:childTnLst></p:cTn></p:par></p:tnLst></p:timing>"));
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        const QByteArray movie("not really a movie, but kept byte for byte");
        p.data["/ppt/media/media1.mp4"] = {QStringLiteral("video/mp4"), movie};
        p.rels << Rel{"/ppt/slides/slide1.xml", "video", "/ppt/media/media1.mp4"}
               << Rel{"/ppt/slides/slide1.xml", "http://schemas.microsoft.com/office/2007/relationships/media", "/ppt/media/media1.mp4"}
               << Rel{"/ppt/slides/slide1.xml", "audio", "file:///C:/Sounds/applause.wav", true};

        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        auto named = [](const Document &doc, const QString &name) -> const PictureItem * {
            for (const auto &it : doc.pages[0]->items)
                if (it->name == name && it->type() == ItemType::Picture) return static_cast<const PictureItem *>(it.get());
            return nullptr;
        };
        const PictureItem *mv = named(*d, QStringLiteral("Movie")), *snd = named(*d, QStringLiteral("Sound"));
        QVERIFY(mv && snd);
        QCOMPARE(mv->mediaKind, QStringLiteral("video"));
        QVERIFY(d->media.contains(mv->mediaId));
        QCOMPARE(d->media.value(mv->mediaId).bytes, movie);
        QCOMPARE(d->media.value(mv->mediaId).contentType, QStringLiteral("video/mp4"));
        QCOMPARE(d->media.value(mv->mediaId).extension, QStringLiteral("mp4"));
        QCOMPARE(snd->mediaKind, QStringLiteral("audio"));
        QVERIFY(snd->mediaId.isEmpty());
        QCOMPARE(snd->mediaLink, QStringLiteral("file:///C:/Sounds/applause.wav"));

        QStringList skipped;
        QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        QString slide = part(e, QStringLiteral("/ppt/slides/slide1.xml"));
        QVERIFY(slide.contains(QStringLiteral("<a:videoFile r:link=")));
        QVERIFY(slide.contains(QStringLiteral("<p14:media xmlns:p14=\"http://schemas.microsoft.com/office/powerpoint/2010/main\" r:embed=")));
        QVERIFY(slide.contains(QStringLiteral("<a:audioFile r:link=")));
        QCOMPARE(int(slide.count(QStringLiteral("action=\"ppaction://media\""))), 2);
        QVERIFY(slide.contains(QStringLiteral("<p:video>")) && slide.contains(QStringLiteral("<p:spTgt spid=\"20\"/>")));
        QVERIFY(slide.contains(QStringLiteral("<p:audio>")) && slide.contains(QStringLiteral("<p:spTgt spid=\"21\"/>")));
        QString moviePart;
        bool linked = false, copied = false;
        for (const office::Relationship &r : e.pkg.relationships(QStringLiteral("/ppt/slides/slide1.xml"))) {
            if (r.type.endsWith(QLatin1String("/relationships/video")) && !r.external) moviePart = r.target;
            if (r.type == QLatin1String("http://schemas.microsoft.com/office/2007/relationships/media")) copied = !r.external;
            if (r.type.endsWith(QLatin1String("/relationships/audio"))) linked = r.external && r.target == QLatin1String("file:///C:/Sounds/applause.wav");
        }
        QVERIFY(copied && linked);
        QVERIFY(moviePart.endsWith(QLatin1String(".mp4")));
        QCOMPARE(e.pkg.part(moviePart), movie);
        QCOMPARE(e.pkg.contentType(moviePart), QStringLiteral("video/mp4"));

        // Read again, it is the same movie.
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const PictureItem *again = named(*back, QStringLiteral("Movie"));
        QVERIFY(again && back->media.contains(again->mediaId));
        QCOMPARE(back->media.value(again->mediaId).bytes, movie);

        // A movie's picture that plays nothing any more takes the timing that plays it with it.
        for (const auto &it : d->pages[0]->items)
            if (it->name == QLatin1String("Movie")) static_cast<PictureItem &>(*it).mediaKind.clear();
        skipped.clear();
        QVERIFY2(!(bytes = deck::exportPresentation(*d, &err, &skipped)).isEmpty(), qPrintable(err));
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        slide = part(e, QStringLiteral("/ppt/slides/slide1.xml"));
        QVERIFY(!slide.contains(QStringLiteral("<p:timing")));
        QVERIFY(!slide.contains(QStringLiteral("<a:videoFile")));
        bool noted = false;
        for (const QString &n : std::as_const(skipped)) noted |= n.startsWith(QLatin1String("Slide 1")) && n.contains(QStringLiteral("movie or sound"));
        QVERIFY2(noted, qPrintable(skipped.join('\n')));
    }

    // What a person makes in the editor is written as it looks: scheme colors as
    // the presentation's own, shapes as the standard's presets, a picture used
    // twice once, lines with their ends and what they are attached to, and
    // groups with what is in them.
    void exportWritesWhatTheEditorMakes()
    {
        auto d = deck::newPresentation();
        d->colors.c[jp::Accent1] = QColor(0x12, 0x34, 0x56);
        const int at = deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("titleOnly")));
        Page &slide = *d->pages[at];
        const size_t placeholders = slide.items.size();
        auto box = std::make_shared<TextItem>();
        box->rect = QRectF(50, 150, 300, 60);
        box->storyId = d->createStory(QStringLiteral("Hello\nWorld"));
        {
            QTextCursor c(d->storyDoc(box->storyId));
            c.select(QTextCursor::Document);
            QTextCharFormat cf;
            cf.setFontPointSize(20);
            cf.setProperty(tp::ColorRefP, ColorRef::scheme(jp::Accent1).toString());
            c.mergeCharFormat(cf);
        }
        auto arrow = std::make_shared<ShapeItem>();
        arrow->rect = QRectF(400, 150, 200, 80);
        arrow->shape = QStringLiteral("rightArrow");
        arrow->adj = {0.4, 0.6};
        arrow->fill = Fill::solid(ColorRef::scheme(jp::Accent1));
        arrow->stroke = Stroke::none();
        auto circle = std::make_shared<ShapeItem>();
        circle->rect = QRectF(550, 300, 60, 60);
        circle->shape = QStringLiteral("ellipse");
        auto star = std::make_shared<ShapeItem>();
        star->rect = QRectF(400, 300, 100, 100);
        star->shape = QStringLiteral("star5");
        QImage image(4, 4, QImage::Format_RGB32);
        image.fill(Qt::green);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        const QString imageId = d->addImage(png, QStringLiteral("png"), QString());
        auto first = std::make_shared<PictureItem>(), second = std::make_shared<PictureItem>();
        for (const auto &p : {first, second}) {
            p->imageId = imageId;
            p->imgRect = QRectF(0, 0, 100, 50);
            p->rect = QRectF(50, 300, 100, 50);
        }
        second->rect.moveTo(200, 300);
        auto line = std::make_shared<LineItem>();
        line->p1 = QPointF(350, 180);
        line->p2 = QPointF(400, 190);
        line->start = LineItem::Glue{box->id, 3};
        line->end = LineItem::Glue{circle->id, 4};   // (the bottom of an ellipse is its fifth site)
        line->stroke.endArrow = Arrow::Triangle;
        line->syncRect();
        auto group = std::make_shared<GroupItem>();
        group->children = {star, first};
        group->syncRect();
        auto table = std::make_shared<jp::TableItem>();
        table->rect = QRectF(50, 400, 200, 60);
        table->rows = 2;
        table->cols = 2;
        table->colW = {100, 100};
        table->rowH = {30, 30};
        table->cells.resize(4);
        for (jp::TableCell &cell : table->cells) {
            cell.storyId = d->createStory(QStringLiteral("cell"));
            cell.fill = Fill::solid(ColorRef::scheme(jp::Accent1, 60));
            cell.border.top = cell.border.bottom = cell.border.left = cell.border.right = Stroke::line(ColorRef::scheme(jp::Main), 1);
        }
        slide.items.push_back(table);
        slide.items.push_back(box);
        slide.items.push_back(arrow);
        slide.items.push_back(circle);
        slide.items.push_back(second);
        slide.items.push_back(line);
        slide.items.push_back(group);

        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join('\n')));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        int media = 0;
        for (const QString &name : e.pkg.partNames()) media += name.startsWith(QLatin1String("/ppt/media/"));
        QCOMPARE(media, 1);

        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const Page &page = *back->pages[at];
        QCOMPARE(page.items.size(), placeholders + 7);
        // The table comes back as a table, first, as it was written.
        QCOMPARE(page.items[placeholders]->type(), ItemType::Table);
        QVERIFY(page.props.value(QStringLiteral("unread")).toArray().isEmpty());
        const auto *text = static_cast<TextItem *>(page.items[placeholders + 1].get());
        QCOMPARE(text->storyId.isEmpty(), false);
        QCOMPARE(back->storyDoc(text->storyId)->toPlainText(), QStringLiteral("Hello\nWorld"));
        QCOMPARE(back->storyDoc(text->storyId)->begin().begin().fragment().charFormat().stringProperty(tp::ColorRefP), QStringLiteral("#123456"));
        const auto *shape = static_cast<ShapeItem *>(page.items[placeholders + 2].get());
        QCOMPARE(shape->shape, QStringLiteral("rightArrow"));
        QCOMPARE(shape->fill.color.rgbValue(), QColor(0x12, 0x34, 0x56));
        QVERIFY(shape->stroke.isNone());
        QCOMPARE(shape->adj.size(), 2);
        QVERIFY(std::abs(shape->adj[0] - 0.4) < 1e-4 && std::abs(shape->adj[1] - 0.6) < 1e-4);
        QCOMPARE(page.items[placeholders + 4]->type(), ItemType::Picture);
        const auto *connector = static_cast<LineItem *>(page.items[placeholders + 5].get());
        QVERIFY(connector->stroke.endArrow == Arrow::Triangle);
        // The connector names the numbers of the two shapes it is attached to (the importer reads each shape alone, so what it joins is not read back).
        QDomDocument dom;
        QVERIFY(office::parseXml(part(e, QStringLiteral("/ppt/slides/slide%1.xml").arg(at + 1)).toUtf8(), &dom));
        QStringList numbers;
        for (QDomElement el = office::child(office::child(office::child(dom.documentElement(), office::ns::P, QStringLiteral("cSld")), office::ns::P, QStringLiteral("spTree")),
                                            office::ns::P, QStringLiteral("sp"));
             !el.isNull(); el = el.nextSiblingElement(QStringLiteral("sp")))
            numbers << office::child(office::child(el, office::ns::P, QStringLiteral("nvSpPr")), office::ns::P, QStringLiteral("cNvPr")).attribute(QStringLiteral("id"));
        const QDomElement cxn = office::child(office::child(office::child(office::child(dom.documentElement(), office::ns::P, QStringLiteral("cSld")), office::ns::P, QStringLiteral("spTree")),
                                                            office::ns::P, QStringLiteral("cxnSp")), office::ns::P, QStringLiteral("nvCxnSpPr"));
        const QDomElement props = office::child(cxn, office::ns::P, QStringLiteral("cNvCxnSpPr"));
        const QDomElement start = office::child(props, office::ns::A, QStringLiteral("stCxn")), end = office::child(props, office::ns::A, QStringLiteral("endCxn"));
        QCOMPARE(int(numbers.size()), int(placeholders) + 3);
        QCOMPARE(start.attribute(QStringLiteral("id")), numbers[placeholders]);
        QCOMPARE(start.attribute(QStringLiteral("idx")), QStringLiteral("3"));
        QCOMPARE(end.attribute(QStringLiteral("id")), numbers[placeholders + 2]);
        QCOMPARE(end.attribute(QStringLiteral("idx")), QStringLiteral("4"));   // the bottom of an ellipse is its fifth point
        const auto *grouped = static_cast<GroupItem *>(page.items[placeholders + 6].get());
        QCOMPARE(grouped->children.size(), size_t(2));
        QCOMPARE(static_cast<ShapeItem *>(grouped->children[0].get())->shape, QStringLiteral("star5"));
        QCOMPARE(static_cast<PictureItem *>(grouped->children[1].get())->imageId, static_cast<PictureItem *>(page.items[placeholders + 4].get())->imageId);
    }

    // A connector glued to a triangle's left side and an ellipse's left is written with the standard's numbers for those sites (the triangle's second, the ellipse's third), with its ends
    // on the sites the table gives.
    void aGluedConnectorKeepsTheStandardsSiteNumbers()
    {
        auto d = deck::newPresentation();
        const int at = deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("titleOnly")));
        Page &slide = *d->pages[at];
        auto triangle = std::make_shared<ShapeItem>(), circle = std::make_shared<ShapeItem>();
        triangle->rect = QRectF(50, 150, 100, 100);
        triangle->shape = QStringLiteral("triangle");
        circle->rect = QRectF(350, 300, 80, 80);
        circle->shape = QStringLiteral("ellipse");
        auto line = std::make_shared<LineItem>();
        line->start = LineItem::Glue{triangle->id, 1};
        line->end = LineItem::Glue{circle->id, 2};   // (an ellipse's third site is the middle of its left side)
        slide.items.push_back(triangle);
        slide.items.push_back(circle);
        slide.items.push_back(line);
        d->routeConnectors();
        // The triangle's left site is the middle of its slope, (25, 50) in its box; the ellipse's is the middle of its left side.
        QVERIFY(std::abs(line->p1.x() - 75) < 1e-6 && std::abs(line->p1.y() - 200) < 1e-6);
        QVERIFY(std::abs(line->p2.x() - 350) < 1e-6 && std::abs(line->p2.y() - 340) < 1e-6);
        QString err;
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        const QString xml = part(e, QStringLiteral("/ppt/slides/slide%1.xml").arg(at + 1));
        QVERIFY2(xml.contains(QRegularExpression(QStringLiteral("<a:stCxn id=\"[0-9]+\" idx=\"1\"/><a:endCxn id=\"[0-9]+\" idx=\"2\"/>"))), qPrintable(xml.mid(xml.indexOf(QStringLiteral("cNvCxnSpPr")), 200)));
    }

    // A connector end keeps the standard's number of the site it is glued to, whatever the shape: an octagon's sixth, a wide triangle's second (the middle of its slope, which is on no side),
    // and a heart's two. Saved and opened again, the numbers and the places are the same.
    void gluedEndsKeepTheirSiteNumbersThroughASaveAndAnOpen()
    {
        auto d = deck::newPresentation();
        const int at = deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("titleOnly")));
        Page &slide = *d->pages[at];
        const auto shapeOf = [&](const char *preset, const QRectF &r) {
            auto s = std::make_shared<ShapeItem>();
            s->shape = QString::fromLatin1(preset);
            s->rect = r;
            slide.items.push_back(s);
            return s;
        };
        auto triangle = shapeOf("triangle", QRectF(20, 20, 400, 100)), octagon = shapeOf("octagon", QRectF(20, 200, 100, 100)), heart = shapeOf("heart", QRectF(300, 200, 100, 100));
        auto target = shapeOf("rect", QRectF(600, 100, 100, 100));
        const auto lineBetween = [&](const std::shared_ptr<ShapeItem> &a, int from, int to) {
            auto l = std::make_shared<LineItem>();
            l->start = LineItem::Glue{a->id, from};
            l->end = LineItem::Glue{target->id, to};
            slide.items.push_back(l);
            return l;
        };
        auto l1 = lineBetween(triangle, 1, 1), l2 = lineBetween(octagon, 5, 3), l3 = lineBetween(heart, 0, 2), l4 = lineBetween(heart, 1, 0);
        d->routeConnectors();
        // The places: a wide triangle's second site is the middle of its left slope, (100, 70); the octagon's sixth is on its left side a corner's depth down: (20, 229.289).
        QVERIFY(std::abs(l1->p1.x() - 120) < 1e-6 && std::abs(l1->p1.y() - 70) < 1e-6);
        QVERIFY(std::abs(l2->p1.x() - 20) < 1e-6 && std::abs(l2->p1.y() - (200 + 29.289)) < 0.01);
        QVERIFY(l1->start.site == 1 && l2->start.site == 5 && l3->start.site == 0 && l4->start.site == 1);
        QString err;
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        const QString xml = part(e, QStringLiteral("/ppt/slides/slide%1.xml").arg(at + 1));
        QVERIFY2(xml.contains(QStringLiteral("idx=\"5\"")) && xml.count(QStringLiteral("<a:stCxn id=")) == 4, qPrintable(xml.mid(xml.indexOf(QStringLiteral("cNvCxnSpPr")), 300)));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        std::vector<const LineItem *> lines;
        std::map<QString, QString> presetOf;
        for (const auto &it : back->pages[at]->items) {
            if (it->type() == ItemType::Line) lines.push_back(static_cast<const LineItem *>(it.get()));
            if (it->type() == ItemType::Shape) presetOf[it->id] = static_cast<const ShapeItem *>(it.get())->shape;
        }
        QCOMPARE(int(lines.size()), 4);
        int found = 0;
        for (const LineItem *l : lines) {
            const QString preset = presetOf[l->start.id];
            if (preset == QLatin1String("triangle")) QCOMPARE(l->start.site, 1);
            else if (preset == QLatin1String("octagon")) QCOMPARE(l->start.site, 5);
            else if (preset == QLatin1String("heart")) QVERIFY(l->start.site == 0 || l->start.site == 1);
            else QFAIL(qPrintable(QStringLiteral("a start that is unglued: ") + preset + QStringLiteral(" id ") + l->start.id + QStringLiteral(" site %1").arg(l->start.site)));
            QCOMPARE(presetOf[l->end.id], QStringLiteral("rect"));
            ++found;
        }
        QCOMPARE(found, 4);
        // The heart's two sites are its own, and the connectors on them stay where the standard puts them.
        QCOMPARE(connectionSite(*heart, 0), QPointF(350, 200 + 25));
        QCOMPARE(connectionSite(*heart, 1), QPointF(350, 300));
    }

    // A connector end saved before the sites were counted the standard's way names a side (0 top, 1 left, 2 bottom, 3 right): it is the site on that side of the shape it is glued to.
    void aSideNumberFromAnOlderSaveBecomesTheSiteOnThatSide()
    {
        auto d = deck::newPresentation();
        const int at = deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("titleOnly")));
        Page &slide = *d->pages[at];
        auto triangle = std::make_shared<ShapeItem>();
        triangle->shape = QStringLiteral("triangle");
        triangle->rect = QRectF(20, 20, 400, 100);
        auto rect = std::make_shared<ShapeItem>();
        rect->rect = QRectF(600, 100, 100, 100);
        auto line = std::make_shared<LineItem>();
        line->start = LineItem::Glue{triangle->id, 2};   // the bottom, as a side
        line->end = LineItem::Glue{rect->id, 1};
        slide.items = {triangle, rect, line};
        // (what an older save has: just the number, no "model"; the side is turned into a site when the file is read)
        QJsonObject json = d->toJson();
        QJsonArray pages = json[QLatin1String("pages")].toArray();
        QJsonObject page = pages[at].toObject();
        QJsonArray items = page[QLatin1String("items")].toArray();
        QJsonObject l = items[2].toObject();
        for (const char *key : {"startGlue", "endGlue"}) {
            QJsonObject g = l[QLatin1String(key)].toObject();
            QVERIFY(g.contains(QStringLiteral("model")));
            g.remove(QStringLiteral("model"));
            l[QLatin1String(key)] = g;
        }
        items[2] = l;
        page[QLatin1String("items")] = items;
        pages[at] = page;
        json[QLatin1String("pages")] = pages;
        Document opened;
        opened.fromJson(json);
        opened.routeConnectors();
        const auto &read = static_cast<const LineItem &>(*opened.pages[at]->items[2]);
        // The triangle's bottom is its fourth site (the middle of its foot), not its third (a corner).
        QCOMPARE(read.start.site, 3);
        QVERIFY(std::abs(read.p1.x() - 220) < 1e-6 && std::abs(read.p1.y() - 120) < 1e-6);
        QCOMPARE(read.end.site, 1);
        // Saved again it is a number of the new kind, and stays.
        Document again;
        again.fromJson(opened.toJson());
        again.routeConnectors();
        QCOMPARE(static_cast<const LineItem &>(*again.pages[at]->items[2]).start.site, 3);
    }

    // Slide masters beyond the first keep their own themes, and every master and
    // layout has an id of its own.
    void exportWritesEachMastersTheme()
    {
        QString err;
        auto d = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(d, qPrintable(err));
        auto second = std::make_shared<MasterPage>(*d->masters[0]);
        second->id = QStringLiteral("SM2");
        second->items.clear();
        second->props[QStringLiteral("themeXml")] = QString::fromLatin1(QByteArray(themeXml()).replace("Test Theme", "Second Theme").toBase64());
        auto layout = std::make_shared<MasterPage>();
        layout->id = QStringLiteral("L3");
        layout->name = QStringLiteral("Only Title");
        layout->baseId = second->id;
        layout->props[QStringLiteral("kind")] = QStringLiteral("layout");
        layout->props[QStringLiteral("type")] = QStringLiteral("cust");
        d->masters << second << layout;
        auto slide = std::make_shared<Page>();
        slide->masterId = layout->id;
        slide->notesStoryId = d->createStory();
        d->pages << slide;

        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        QCOMPARE(e.pkg.relationshipsOfType(QStringLiteral("/ppt/presentation.xml"), QStringLiteral("/slideMaster")).size(), 2);
        // The first master's theme is the kept part as it was; the second's is its own; the notes master has a third.
        QCOMPARE(e.zip.value(QStringLiteral("ppt/theme/theme1.xml")), themeXml());
        QVERIFY(part(e, QStringLiteral("/ppt/theme/theme2.xml")).contains(QStringLiteral("Second Theme")));
        QCOMPARE(relationshipTargets(e, QStringLiteral("/ppt/slideMasters/slideMaster2.xml"), QStringLiteral("/theme")), QStringList{QStringLiteral("/ppt/theme/theme2.xml")});
        QCOMPARE(relationshipTargets(e, QStringLiteral("/ppt/slideMasters/slideMaster1.xml"), QStringLiteral("/theme")), QStringList{QStringLiteral("/ppt/theme/theme1.xml")});
        QCOMPARE(relationshipTargets(e, QStringLiteral("/ppt/notesMasters/notesMaster1.xml"), QStringLiteral("/theme")), QStringList{QStringLiteral("/ppt/theme/theme3.xml")});
        // The layouts: two on the first master, one on the second, numbered across.
        QCOMPARE(relationshipTargets(e, QStringLiteral("/ppt/slideMasters/slideMaster2.xml"), QStringLiteral("/slideLayout")), QStringList{QStringLiteral("/ppt/slideLayouts/slideLayout3.xml")});
        QCOMPARE(relationshipTargets(e, QStringLiteral("/ppt/slides/slide3.xml"), QStringLiteral("/slideLayout")), QStringList{QStringLiteral("/ppt/slideLayouts/slideLayout3.xml")});
        // A custom layout says no type; the master's ids and the layouts' ids do not repeat.
        QDomDocument layoutDom;
        QVERIFY(!rootOf(e.zip.value(QStringLiteral("ppt/slideLayouts/slideLayout3.xml")), &layoutDom).hasAttribute(QStringLiteral("type")));
        QDomDocument presDom;
        const QDomElement pres = rootOf(e.zip.value(QStringLiteral("ppt/presentation.xml")), &presDom);
        QSet<QString> ids;
        int count = 0;
        for (const QDomElement &m : office::children(office::child(pres, office::ns::P, QStringLiteral("sldMasterIdLst")))) ids << office::attr(m, QStringLiteral("id")), ++count;
        for (const QString &m : {QStringLiteral("ppt/slideMasters/slideMaster1.xml"), QStringLiteral("ppt/slideMasters/slideMaster2.xml")}) {
            QDomDocument md;
            for (const QDomElement &l : office::children(office::child(rootOf(e.zip.value(m), &md), office::ns::P, QStringLiteral("sldLayoutIdLst")))) ids << office::attr(l, QStringLiteral("id")), ++count;
        }
        QCOMPARE(count, 5);
        QCOMPARE(int(ids.size()), 5);
        // Read back: two masters, the second with its theme.
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(back->pages.size()), 3);
        int masters = 0;
        for (const auto &m : back->masters) masters += deck::isSlideMaster(*m);
        QCOMPARE(masters, 2);
        QCOMPARE(back->masterFor(*back->pages[2])->name, QStringLiteral("Only Title"));
        QVERIFY(back->masters[3]->props.contains(QStringLiteral("themeXml")));
    }

    // The master's text styles say what its title and text placeholders look
    // like: sizes, the theme's fonts, bullets, and indents, level by level.
    void exportWritesTheMastersTextStyles()
    {
        QString err;
        auto d = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(d, qPrintable(err));
        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
        QDomDocument dom;
        const QDomElement styles = office::child(rootOf(e.zip.value(QStringLiteral("ppt/slideMasters/slideMaster1.xml")), &dom), office::ns::P, QStringLiteral("txStyles"));
        QStringList kinds;
        for (const QDomElement &c : office::children(styles)) kinds << c.localName();
        QCOMPARE(kinds, (QStringList{"titleStyle", "bodyStyle", "otherStyle"}));
        const QDomElement title = office::child(office::child(styles, office::ns::P, QStringLiteral("titleStyle")), office::ns::A, QStringLiteral("lvl1pPr"));
        QCOMPARE(office::attr(title, QStringLiteral("algn")), QStringLiteral("l"));
        const QDomElement titleRun = office::child(title, office::ns::A, QStringLiteral("defRPr"));
        QCOMPARE(office::attr(titleRun, QStringLiteral("sz")), QStringLiteral("4400"));
        QCOMPARE(office::attr(office::child(titleRun, office::ns::A, QStringLiteral("latin")), QStringLiteral("typeface")), QStringLiteral("+mj-lt"));
        QVERIFY(!office::child(title, office::ns::A, QStringLiteral("buNone")).isNull());
        // The text style has nine levels, none larger than the one before; the first is bulleted as the master's text is.
        const QDomElement body = office::child(styles, office::ns::P, QStringLiteral("bodyStyle"));
        QCOMPARE(int(office::children(body).size()), 9);
        const QDomElement first = office::child(body, office::ns::A, QStringLiteral("lvl1pPr"));
        QCOMPARE(office::attr(first, QStringLiteral("marL")), QStringLiteral("228600"));
        QCOMPARE(office::attr(first, QStringLiteral("indent")), QStringLiteral("-228600"));
        QCOMPARE(office::attr(office::child(first, office::ns::A, QStringLiteral("buChar")), QStringLiteral("char")), QStringLiteral("\u2022"));
        QCOMPARE(office::attr(office::child(first, office::ns::A, QStringLiteral("defRPr")), QStringLiteral("sz")), QStringLiteral("2800"));
        QStringList inLevel;
        for (const QDomElement &c : office::children(first)) inLevel << c.localName();
        QVERIFY2(inSequence(inLevel, {"lnSpc", "spcBef", "spcAft", "buClrTx", "buClr", "buSzTx", "buSzPct", "buSzPts", "buFontTx", "buFont", "buNone", "buAutoNum", "buChar", "buBlip", "tabLst", "defRPr", "extLst"}),
                 qPrintable(inLevel.join(' ')));
        int previous = 100000;
        for (const QDomElement &level : office::children(body)) {
            const int size = office::attr(office::child(level, office::ns::A, QStringLiteral("defRPr")), QStringLiteral("sz")).toInt();
            QVERIFY(size > 0 && size <= previous);
            previous = size;
        }
        // A presentation made here has bullets in its text, and its master says so at every level.
        auto fresh = deck::newPresentation();
        Exported n;
        QVERIFY2(unpack(deck::exportPresentation(*fresh, &err), &n, &err), qPrintable(err));
        QDomDocument freshDom;
        const QDomElement freshStyles = office::child(rootOf(n.zip.value(QStringLiteral("ppt/slideMasters/slideMaster1.xml")), &freshDom), office::ns::P, QStringLiteral("txStyles"));
        for (const QDomElement &level : office::children(office::child(freshStyles, office::ns::P, QStringLiteral("bodyStyle")))) {
            QVERIFY(office::child(level, office::ns::A, QStringLiteral("buNone")).isNull());
            QVERIFY(!office::child(level, office::ns::A, QStringLiteral("buChar")).isNull());
        }
    }

    // The theme: kept as the file had it, made from the presentation's colors
    // and fonts when it came from none, and as the presentation says when the
    // colors changed after the file was read.
    void exportWritesTheTheme()
    {
        QString err;
        auto d = deck::newPresentation();
        Exported e;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &err), qPrintable(err));
        office::Theme theme;
        QVERIFY2(office::readTheme(e.zip.value(QStringLiteral("ppt/theme/theme1.xml")), &theme, &err), qPrintable(err));
        const deck::DeckTheme was = deck::themeOf(*d);
        for (int i = 0; i < 12; ++i) QCOMPARE(theme.colors[i], was.colors[i]);
        QCOMPARE(theme.majorLatin, was.headingFont);
        QCOMPARE(theme.minorLatin, was.bodyFont);
        QCOMPARE(theme.name, was.name);

        auto imported = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(imported, qPrintable(err));
        Exported kept;
        QVERIFY2(unpack(deck::exportPresentation(*imported, &err), &kept, &err), qPrintable(err));
        QCOMPARE(kept.zip.value(QStringLiteral("ppt/theme/theme1.xml")), themeXml());
        // A color changed since the file was read is written, not the part kept from before.
        deck::DeckTheme changed = deck::themeOf(*imported);
        changed.colors[4] = QColor(0x00, 0x99, 0x66);
        changed.bodyFont = QStringLiteral("Calibri");
        deck::setTheme(*imported, changed);
        Exported fresh;
        QVERIFY2(unpack(deck::exportPresentation(*imported, &err), &fresh, &err), qPrintable(err));
        QVERIFY2(office::readTheme(fresh.zip.value(QStringLiteral("ppt/theme/theme1.xml")), &theme, &err), qPrintable(err));
        QCOMPARE(theme.colors[4], QColor(0x00, 0x99, 0x66));
        QCOMPARE(theme.minorLatin, QStringLiteral("Calibri"));
        QCOMPARE(theme.majorLatin, QStringLiteral("Georgia"));
        QVERIFY2(packageProblem(fresh).isEmpty(), qPrintable(packageProblem(fresh)));
    }

    // An object's name and its hidden mark are kept in the file, and a hidden object stays in it (it was left out when the file was opened).
    void pptxKeepsObjectNamesAndHiddenMarks()
    {
        auto d = deck::newPresentation();
        auto shape = [&](const QString &name, double x, bool hidden) {
            auto s = std::make_shared<jp::ShapeItem>();
            s->name = name;
            s->hidden = hidden;
            s->rect = QRectF(x, 200, 80, 60);
            s->fill = jp::Fill::solid(jp::ColorRef::rgb(QColor(0x20, 0x40, 0x80)));
            d->pages[0]->items.push_back(s);
        };
        shape(QStringLiteral("Seen box"), 20, false);
        shape(QStringLiteral("Secret <box> & more"), 140, true);
        QString err;
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const jp::Item *seen = nullptr, *secret = nullptr;
        for (const jp::ItemPtr &it : back->pages[0]->items) {
            if (it->name == QLatin1String("Seen box")) seen = it.get();
            if (it->name == QLatin1String("Secret <box> & more")) secret = it.get();
        }
        QVERIFY(seen);
        QVERIFY(secret);
        QVERIFY(!seen->hidden);
        QVERIFY(secret->hidden);
        // (Saved again, the same.)
        auto third = deck::importPresentation(deck::exportPresentation(*back, &err), &err);
        QVERIFY2(third, qPrintable(err));
        int hiddenCount = 0;
        for (const jp::ItemPtr &it : third->pages[0]->items) hiddenCount += it->hidden;
        QCOMPARE(hiddenCount, 1);
    }

    // Picture Styles are kept in .pptx: each style of the gallery (its shape, border, shadow, reflection, glow, soft edges, bevel, and turn in space) reads back as it was, and read
    // and written again it is the same. In .odp the border, shadow, glow, soft edges, reflection, bevel, and turn come back too.
    void everyPictureStyleIsKeptInPptxAndOdp()
    {
        QImage image(60, 40, QImage::Format_RGB32);
        image.fill(Qt::darkCyan);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        image.save(&buf, "PNG");
        auto picOf = [](const jp::Document &d) -> const jp::PictureItem * {
            for (const jp::ItemPtr &it : d.pages[0]->items)
                if (it->type() == jp::ItemType::Picture) return static_cast<const jp::PictureItem *>(it.get());
            return nullptr;
        };
        for (const bool odp : {false, true}) {
            for (int k = 0; k < jp::pictureStyleCount(); ++k) {
                auto d = deck::newPresentation();
                d->pages[0]->items.clear();
                auto pic = std::make_shared<jp::PictureItem>();
                pic->imageId = d->addImage(png, QStringLiteral("png"));
                pic->rect = QRectF(100, 100, 240, 160);
                pic->imgRect = QRectF(0, 0, 240, 160);
                jp::applyPictureStyle(pic.get(), k);
                d->pages[0]->items.push_back(pic);
                QString err;
                const QByteArray bytes = odp ? deck::exportOdp(*d, false, &err) : deck::exportPresentation(*d, &err);
                QVERIFY2(!bytes.isEmpty(), qPrintable(err));
                auto back = odp ? deck::importOdp(bytes, &err) : deck::importPresentation(bytes, &err);
                QVERIFY2(back, qPrintable(err));
                const jp::PictureItem *got = picOf(*back);
                const QByteArray what = (odp ? "odp " : "pptx ") + jp::pictureStyleId(k).toLatin1();
                QVERIFY2(got, what.constData());
                if (!odp) QCOMPARE(got->maskShape, pic->maskShape);
                // (A picture cut to a shape is saved in .odp as the picture it shows, effects and all: its look is in its pixels.)
                if (odp && pic->maskShape != QLatin1String("rect")) continue;
                QCOMPARE(got->stroke.isNone(), pic->stroke.isNone());
                if (!pic->stroke.isNone()) {
                    QVERIFY2(std::abs(got->stroke.width - pic->stroke.width) < 0.01, what.constData());
                    if (!odp) QCOMPARE(int(got->stroke.compound), int(pic->stroke.compound));
                }
                QCOMPARE(got->fx.shadow.on, pic->fx.shadow.on);
                QCOMPARE(got->fx.glow.on, pic->fx.glow.on);
                QVERIFY2(std::abs(got->fx.softEdge - pic->fx.softEdge) < 0.01, what.constData());
                QCOMPARE(got->fx.reflection.on, pic->fx.reflection.on);
                QCOMPARE(got->fx.bevel.type, pic->fx.bevel.type);
                QVERIFY2(std::abs(got->fx.bevel.width - pic->fx.bevel.width) < 0.01, what.constData());
                QVERIFY2(std::abs(got->fx.rot3d.y - pic->fx.rot3d.y) < 0.01 && std::abs(got->fx.rot3d.x - pic->fx.rot3d.x) < 0.01, what.constData());
                QVERIFY2(std::abs(got->fx.rot3d.perspective - pic->fx.rot3d.perspective) < 0.01, what.constData());
                // Written again, the same.
                const QByteArray again = odp ? deck::exportOdp(*back, false, &err) : deck::exportPresentation(*back, &err);
                auto third = odp ? deck::importOdp(again, &err) : deck::importPresentation(again, &err);
                QVERIFY2(third, qPrintable(err));
                QCOMPARE(picOf(*third)->fx.toJson(), got->fx.toJson());
            }
        }
    }

    // A bevel and a turn in space read from an .odp that holds a number that is none (nan, inf) or too large are not taken as they are: a value that is no number leaves the effect off, and a large
    // one is held to what the effects may have.
    void odpBevelAndTurnNumbersAreCheckedWhenRead()
    {
        QImage image(60, 40, QImage::Format_RGB32);
        image.fill(Qt::darkCyan);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        image.save(&buf, "PNG");
        auto d = deck::newPresentation();
        d->pages[0]->items.clear();
        auto pic = std::make_shared<jp::PictureItem>();
        pic->imageId = d->addImage(png, QStringLiteral("png"));
        pic->rect = QRectF(100, 100, 240, 160);
        pic->imgRect = QRectF(0, 0, 240, 160);
        pic->fx.bevel.type = 3;
        pic->fx.bevel.width = pic->fx.bevel.height = 6;
        pic->fx.rot3d.y = 20;
        pic->fx.rot3d.perspective = 30;
        d->pages[0]->items.push_back(pic);
        QString err;
        const QByteArray odp = deck::exportOdp(*d, false, &err);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(odp, parts));
        QVERIFY(parts.value(QStringLiteral("content.xml")).contains("jo:bevel=\"3 6 6\""));
        auto read = [&](const QByteArray &bevel, const QByteArray &turn) {
            jp::ZipWriter out;
            for (auto it = parts.cbegin(); it != parts.cend(); ++it) {
                QByteArray data = it.value();
                if (it.key() == QLatin1String("content.xml")) {
                    data.replace("jo:bevel=\"3 6 6\"", "jo:bevel=\"" + bevel + "\"");
                    data.replace(QByteArray("jo:rot3d=\"0 20 30\""), "jo:rot3d=\"" + turn + "\"");
                }
                // (The first entry is the type's, stored as it was.)
                out.add(it.key(), data, it.key() != QLatin1String("mimetype"));
            }
            QString e;
            auto back = deck::importOdp(out.finish(), &e);
            if (!back) return QPair<jp::Effects, bool>{jp::Effects(), false};
            for (const jp::ItemPtr &it : back->pages[0]->items)
                if (it->type() == jp::ItemType::Picture) return QPair<jp::Effects, bool>{it->fx, true};
            return QPair<jp::Effects, bool>{jp::Effects(), false};
        };
        const auto good = read("3 6 6", "0 20 30");
        QVERIFY(good.second && good.first.bevel.type == 3 && good.first.rot3d.y == 20);
        for (const char *bad : {"nan 6 6", "3 nan 6", "3 6 inf", "inf 6 6"}) {
            const auto r = read(bad, "0 20 30");
            QVERIFY2(r.second && r.first.bevel.type == 0 && r.first.bevel.width == 6 + 0 * 1 && std::isfinite(r.first.bevel.width), bad);
        }
        for (const char *bad : {"nan 20 30", "0 inf 30", "0 20 nan", "-inf 0 0"}) {
            const auto r = read("3 6 6", bad);
            QVERIFY2(r.second && r.first.rot3d.x == 0 && r.first.rot3d.y == 0 && std::isfinite(r.first.rot3d.perspective), bad);
        }
        const auto huge = read("99 1e30 -1e30", "1e30 -1e30 1e30");
        QVERIFY(huge.second);
        QVERIFY(huge.first.bevel.type == 0 || (huge.first.bevel.type <= 12 && huge.first.bevel.width <= 100 && huge.first.bevel.height >= 0));
        QVERIFY(std::abs(huge.first.rot3d.x) <= 180 && std::abs(huge.first.rot3d.y) <= 180 && huge.first.rot3d.perspective <= 100);
    }

    // A name with control characters (and a very long one) is written as XML a file can hold: the characters are left out, for a shape, a table, and in .odp too.
    void objectNamesWithControlCharactersAreWrittenAsValidXml()
    {
        auto d = deck::newPresentation();
        d->pages[0]->items.clear();
        auto shape = std::make_shared<jp::ShapeItem>();
        shape->name = QStringLiteral("Sh\x01\x0b" "ape");
        shape->altText = QStringLiteral("al\x02t");
        shape->rect = QRectF(10, 10, 80, 40);
        d->pages[0]->items.push_back(shape);
        auto table = std::make_shared<jp::TableItem>();
        table->rows = 1;
        table->cols = 1;
        table->colW = {100};
        table->rowH = {30};
        table->cells.resize(1);
        table->cells[0].storyId = d->createStory();
        table->name = QStringLiteral("Ta\x03" "ble");
        table->altText = QStringLiteral("ta\x04" "ble alt");
        table->rect = QRectF(10, 100, 100, 30);
        d->pages[0]->items.push_back(table);
        for (const bool odp : {false, true}) {
            QString err;
            const QByteArray bytes = odp ? deck::exportOdp(*d, false, &err) : deck::exportPresentation(*d, &err);
            QVERIFY2(!bytes.isEmpty(), qPrintable(err));
            auto back = odp ? deck::importOdp(bytes, &err) : deck::importPresentation(bytes, &err);
            QVERIFY2(back, qPrintable(err));
            QStringList names;
            for (const jp::ItemPtr &it : back->pages[0]->items) names << it->name;
            QVERIFY2(names.contains(QStringLiteral("Shape")), qPrintable(names.join(QLatin1Char('|'))));
            QVERIFY2(names.contains(QStringLiteral("Table")) || odp, qPrintable(names.join(QLatin1Char('|'))));
        }
    }

    // The lists the Bullets, Numbering, and Multilevel List menus make are kept in .pptx and .odp: a bullet with its character, font, and color; a counting style with its punctuation and start; and a level for each item.
    void listsOfTheMenusAreKeptInPptxAndOdp()
    {
        using jp::ListLevelLook;
        struct Case {
            ListLevelLook look;
            int level;
        };
        ListLevelLook bullet;
        bullet.text = QStringLiteral("◆");
        bullet.font = QStringLiteral("Arial");
        bullet.color = QColor(0xC0, 0, 0);
        ListLevelLook number;
        number.bullet = false;
        number.numFmt = QStringLiteral("upperRoman");
        number.text = QStringLiteral("(%1)");
        number.start = 3;
        ListLevelLook letters;
        letters.bullet = false;
        letters.numFmt = QStringLiteral("lowerLetter");
        letters.text = QStringLiteral("%1)");
        const QVector<Case> cases = {{bullet, 0}, {number, 0}, {letters, 1}};
        for (const bool odp : {false, true}) {
            auto d = deck::newPresentation();
            auto box = std::make_shared<jp::TextItem>();
            box->rect = QRectF(50, 100, 400, 300);
            box->storyId = d->createStory(QStringLiteral("one\ntwo\nthree"));
            d->pages[0]->items.push_back(box);
            QTextDocument *story = d->storyDoc(box->storyId);
            QVERIFY(story);
            for (int i = 0; i < cases.size(); ++i) {
                QTextCursor c(story->findBlockByNumber(i));
                QTextListFormat lf = jp::listFormatOf(cases[i].look);
                lf.setProperty(jp::tp::ListLevel, cases[i].level);
                c.createList(lf);
            }
            QString err;
            const QByteArray bytes = odp ? deck::exportOdp(*d, false, &err) : deck::exportPresentation(*d, &err);
            QVERIFY2(!bytes.isEmpty(), qPrintable(err));
            auto back = odp ? deck::importOdp(bytes, &err) : deck::importPresentation(bytes, &err);
            QVERIFY2(back, qPrintable(err));
            const QTextDocument *after = nullptr;
            for (const auto &it : back->pages[0]->items)
                if (it->type() == ItemType::Text && back->storyDoc(static_cast<const jp::TextItem *>(it.get())->storyId)->toPlainText().contains(QStringLiteral("one"))) after = back->storyDoc(static_cast<const jp::TextItem *>(it.get())->storyId);
            QVERIFY(after);
            const QByteArray name = odp ? "odp" : "pptx";
            for (int i = 0; i < cases.size(); ++i) {
                const QTextList *list = after->findBlockByNumber(i).textList();
                QVERIFY2(list, name.constData());
                const ListLevelLook got = jp::listLookOf(list->format());
                QCOMPARE(got.bullet, cases[i].look.bullet);
                if (cases[i].look.bullet) {
                    QCOMPARE(got.text, cases[i].look.text);
                    QCOMPARE(got.font, cases[i].look.font);
                    QCOMPARE(list->format().stringProperty(jp::tp::BulletColor).toUpper(), jp::ColorRef::rgb(cases[i].look.color).toString().toUpper());
                } else {
                    QCOMPARE(got.numFmt, cases[i].look.numFmt);
                    QCOMPARE(got.text, cases[i].look.text);
                    QCOMPARE(got.start, cases[i].look.start);
                }
                QCOMPARE(list->format().intProperty(jp::tp::ListLevel), cases[i].level);
            }
        }
    }

    // ---- Notes Master and Handout Master layouts (November 15, 2026)

    // The places of the notes master and handout master, the page's background, how many slides a handout holds, and whether it lies across are in the file and come back; a file with
    // none has the layout printing always had.
    void notesMasterAndHandoutMasterLayoutsAreKeptInTheFile()
    {
        auto d = deck::newPresentation();
        const QSizeF page(540, 720);
        deck::NotesMaster nm = deck::notesMasterOf(*d, page);
        nm.custom = true;
        nm.slideImage = QRectF(0.05, 0.1, 0.5, 0.25);
        nm.body = QRectF(0.05, 0.5, 0.9, 0.4);
        nm.header = QRectF(0.0, 0.0, 0.3, 0.05);
        nm.date = QRectF(0.6, 0.0, 0.3, 0.05);
        nm.footer = QRectF(0.0, 0.93, 0.3, 0.05);
        nm.number = QRectF(0.6, 0.93, 0.3, 0.05);
        nm.background = QColor(0xDD, 0xEE, 0xFF);
        deck::setNotesMaster(*d, nm);
        deck::HandoutMaster hm = deck::handoutMasterOf(*d, page);
        hm.custom = true;
        hm.landscape = true;
        hm.area = QRectF(0.1, 0.12, 0.8, 0.76);
        hm.header = QRectF(0.02, 0.02, 0.4, 0.05);
        hm.background = QColor(0xFF, 0xEE, 0xDD);
        hm.perPage = 4;
        deck::setHandoutMaster(*d, hm);
        QString err;
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QString why;
        QVERIFY2(unpack(bytes, &e, &why), qPrintable(why));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        const QString notesXml = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")));
        QVERIFY2(notesXml.contains(QLatin1String("<a:srgbClr val=\"DDEEFF\"/>")), qPrintable(notesXml.left(600)));
        QVERIFY2(notesXml.contains(QStringLiteral("<a:off x=\"%1\" y=\"%2\"/>").arg(qRound64(0.05 * 6858000)).arg(qRound64(0.5 * 9144000))), "the notes' place");
        const QString handoutXml = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/handoutMasters/handoutMaster1.xml")));
        QVERIFY2(handoutXml.contains(QLatin1String("FFEEDD")) && handoutXml.contains(QLatin1String("landscape=\"1\"")), qPrintable(handoutXml.left(600)));
        QVERIFY2(part(e, QStringLiteral("/ppt/presProps.xml")).contains(QLatin1String("prnWhat=\"handouts4\"")), qPrintable(part(e, QStringLiteral("/ppt/presProps.xml"))));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY(deck::hasNotesMaster(*back) && deck::hasHandoutMaster(*back));
        const deck::NotesMaster nb = deck::notesMasterOf(*back, page);
        for (deck::NotesPart part : {deck::NotesPart::Body, deck::NotesPart::Header, deck::NotesPart::Date, deck::NotesPart::Footer, deck::NotesPart::Number})
            QVERIFY2(deck::nearly(nb.part(part), nm.part(part), 0.002), qPrintable(QString::number(int(part))));
        // (the slide's picture is in the slide's shape inside its place: it is the picture that comes back)
        const QRectF imageWas = deck::notesPageGeometry(nm, page, d->pageSize()).slideImage, imageBack = deck::notesPageGeometry(nb, page, back->pageSize()).slideImage;
        QVERIFY2(qAbs(imageWas.left() - imageBack.left()) < 0.5 && qAbs(imageWas.top() - imageBack.top()) < 0.5 && qAbs(imageWas.width() - imageBack.width()) < 0.5, "the slide picture");
        QCOMPARE(nb.background, nm.background);
        const deck::HandoutMaster hb = deck::handoutMasterOf(*back, page);
        QVERIFY(hb.landscape && hb.perPage == 4);
        QCOMPARE(hb.background, hm.background);
        QVERIFY(deck::nearly(hb.area, hm.area, 0.0001) && deck::nearly(hb.header, hm.header, 0.002));
        // Written again, the same file's layout: nothing drifts.
        Exported again;
        QVERIFY2(unpack(deck::exportPresentation(*back, &err), &again, &why), qPrintable(why));
        QCOMPARE(part(again, QStringLiteral("/ppt/handoutMasters/handoutMaster1.xml")), part(e, QStringLiteral("/ppt/handoutMasters/handoutMaster1.xml")));

        // A presentation with no layout of its own has none after, and one that only chose its header and footer has the standard's places, which are the same as none.
        auto plain = deck::newPresentation();
        deck::PrintHeaderFooter hf;
        hf.header = true;
        hf.headerText = QStringLiteral("Head");
        deck::setPrintHeaderFooter(*plain, deck::PrintedPages::Handouts, hf);
        deck::setPrintHeaderFooter(*plain, deck::PrintedPages::Notes, hf);
        auto plainBack = deck::importPresentation(deck::exportPresentation(*plain, &err), &err);
        QVERIFY2(plainBack, qPrintable(err));
        QVERIFY(!deck::hasNotesMaster(*plainBack) && !deck::hasHandoutMaster(*plainBack) && !deck::hasHandoutPerPage(*plainBack));
        QVERIFY(!deck::notesMasterOf(*plainBack, QSizeF(612, 792)).custom);

        // A master the file had keeps all it had; the place of the header moves when the person moves it, and the shape of its own stays.
        QString custom = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/handoutMasters/handoutMaster1.xml")));
        custom.replace(QStringLiteral("</p:spTree>"), QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"99\" name=\"OurOwnShape\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x=\"100\" y=\"100\"/><a:ext cx=\"500000\" cy=\"500000\"/></a:xfrm>"
                                                                  "<a:prstGeom prst=\"ellipse\"><a:avLst/></a:prstGeom></p:spPr></p:sp></p:spTree>"));
        ZipWriter zip;
        for (auto it = e.zip.cbegin(); it != e.zip.cend(); ++it) zip.add(it.key(), it.key() == QLatin1String("ppt/handoutMasters/handoutMaster1.xml") ? custom.toUtf8() : it.value(), true);
        auto read = deck::importPresentation(zip.finish(), &err);
        QVERIFY2(read, qPrintable(err));
        Exported same;
        QVERIFY2(unpack(deck::exportPresentation(*read, &err), &same, &why), qPrintable(why));
        QCOMPARE(part(same, QStringLiteral("/ppt/handoutMasters/handoutMaster1.xml")).contains(QLatin1String("OurOwnShape")), true);
        deck::HandoutMaster moved = deck::handoutMasterOf(*read, page);
        moved.header = QRectF(0.3, 0.3, 0.2, 0.05);
        moved.background = QColor(1, 2, 3);
        deck::setHandoutMaster(*read, moved);
        Exported changed;
        QVERIFY2(unpack(deck::exportPresentation(*read, &err), &changed, &why), qPrintable(why));
        QVERIFY2(packageProblem(changed).isEmpty(), qPrintable(packageProblem(changed)));
        const QString changedXml = part(changed, QStringLiteral("/ppt/handoutMasters/handoutMaster1.xml"));
        QVERIFY(changedXml.contains(QLatin1String("OurOwnShape")) && changedXml.contains(QLatin1String("010203")) && !changedXml.contains(QLatin1String("FFEEDD")));
        QVERIFY(changedXml.contains(QStringLiteral("x=\"%1\"").arg(qRound64(0.3 * 6858000))));
        auto movedBack = deck::importPresentation(deck::exportPresentation(*read, &err), &err);
        QVERIFY(movedBack && deck::nearly(deck::handoutMasterOf(*movedBack, page).header, moved.header, 0.002));
    }

    // A master that lies about its places, its size, or its count is read within limits: places inside the page, no more than 64 shapes looked at, no count but the six.
    void hostileNotesAndHandoutMastersAreBounded()
    {
        auto d = deck::newPresentation();
        deck::PrintHeaderFooter hf;
        hf.header = true;
        deck::setPrintHeaderFooter(*d, deck::PrintedPages::Notes, hf);
        deck::setPrintHeaderFooter(*d, deck::PrintedPages::Handouts, hf);
        QString err;
        Exported e;
        QString why;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &why), qPrintable(why));
        QString notes = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/notesMasters/notesMaster1.xml")));
        QString handout = QString::fromUtf8(e.zip.value(QStringLiteral("ppt/handoutMasters/handoutMaster1.xml")));
        // Places far outside the page, negative, and too big for any number; and thousands of shapes before the places that count.
        QString crowd;
        for (int i = 0; i < 3000; ++i) crowd += QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"%1\" name=\"x\"/><p:cNvSpPr/><p:nvPr><p:ph type=\"hdr\" idx=\"%1\"/></p:nvPr></p:nvSpPr><p:spPr><a:xfrm><a:off x=\"5\" y=\"5\"/><a:ext cx=\"100\" cy=\"100\"/></a:xfrm></p:spPr></p:sp>").arg(1000 + i);
        const QRegularExpression offs(QStringLiteral("<a:off x=\"\\d+\" y=\"\\d+\"/><a:ext cx=\"\\d+\" cy=\"\\d+\"/>"));
        QString wild = notes;
        wild.replace(QStringLiteral("<p:spTree>"), QStringLiteral("<p:spTree>") + crowd);
        wild.replace(offs, QStringLiteral("<a:off x=\"-9000000000000\" y=\"99999999999999999999\"/><a:ext cx=\"9223372036854775807\" cy=\"-5\"/>"));
        QString wildHandout = handout;
        wildHandout.replace(offs, QStringLiteral("<a:off x=\"1e9\" y=\"NaN\"/><a:ext cx=\"0\" cy=\"0\"/>"));
        wildHandout.replace(QStringLiteral("<p:spTree>"), QStringLiteral("<p:spTree>") + crowd);
        wildHandout.replace(QStringLiteral("</p:handoutMaster>"), QStringLiteral("<p:extLst><p:ext uri=\"{7B0F4F1E-5E7A-4C55-9D3B-2F6E1A9C0D11}\"><jo:handout xmlns:jo=\"http://jeffoffice.com/ns/deck\" landscape=\"1\" area=\"nan inf -1 1e300\"/></p:ext></p:extLst></p:handoutMaster>"));
        QString props = part(e, QStringLiteral("/ppt/presProps.xml"));
        props.replace(QRegularExpression(QStringLiteral("<p:presentationPr([^>]*)/>")), QStringLiteral("<p:presentationPr\\1><p:prnPr prnWhat=\"handouts99999\"/></p:presentationPr>"));
        ZipWriter zip;
        for (auto it = e.zip.cbegin(); it != e.zip.cend(); ++it) {
            const QString key = it.key();
            const QByteArray data = key == QLatin1String("ppt/notesMasters/notesMaster1.xml") ? wild.toUtf8() : key == QLatin1String("ppt/handoutMasters/handoutMaster1.xml") ? wildHandout.toUtf8()
                                    : key == QLatin1String("ppt/presProps.xml") ? props.toUtf8() : it.value();
            zip.add(key, data, true);
        }
        QElapsedTimer timer;
        timer.start();
        auto read = deck::importPresentation(zip.finish(), &err);
        QVERIFY2(read, qPrintable(err));
        QVERIFY2(timer.elapsed() < 20000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")), "the crowd of shapes costs bounded work");
        // The cap is what bounds it: of 3,000 shapes in each master, no more than kMaxMasterShapes are looked at (and that many were, so the cap was reached).
        QCOMPARE(deck::pptxImportWorkForTest().masterShapesRead, qint64(deck::kMaxMasterShapes));
        const QSizeF page(540, 720);
        for (const QRectF &r : {deck::notesMasterOf(*read, page).header, deck::notesMasterOf(*read, page).body, deck::notesMasterOf(*read, page).slideImage, deck::handoutMasterOf(*read, page).area,
                                deck::handoutMasterOf(*read, page).header}) {
            QVERIFY2(r.left() >= 0 && r.top() >= 0 && r.right() <= 1.0000001 && r.bottom() <= 1.0000001 && r.width() >= 0.0049 && r.height() >= 0.0049, qPrintable(QStringLiteral("%1,%2 %3x%4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height())));
        }
        QVERIFY(deck::isHandoutCount(deck::handoutMasterOf(*read, page).perPage));
        QVERIFY(!deck::hasHandoutPerPage(*read));
    }

    // Speaker notes with bold, italic, bullets, numbers, and a link are kept as the story they are: read from a file, saved, and read again they are the same story, a
    // second save is the same bytes, and everything that wants plain text gets the words alone.
    void formattedNotesSurviveReadingAndSavingAgain()
    {
        auto richNotes = []() {
            Parts p = samplePptx();
            const QString bullet = QStringLiteral("<a:pPr marL=\"342900\" indent=\"-342900\"><a:buFont typeface=\"Arial\"/><a:buChar char=\"&#8226;\"/></a:pPr>");
            const QString number = QStringLiteral("<a:pPr marL=\"342900\" indent=\"-342900\"><a:buFont typeface=\"+mj-lt\"/><a:buAutoNum type=\"arabicPeriod\"/></a:pPr>");
            auto run = [](const QString &props, const QString &text) { return QStringLiteral("<a:r><a:rPr lang=\"en-US\"%1</a:rPr><a:t>%2</a:t></a:r>").arg(props, text); };
            const QString body = QStringLiteral("<a:p>") + run(QStringLiteral(" b=\"1\">"), QStringLiteral("Bold")) + run(QStringLiteral(" i=\"1\">"), QStringLiteral(" italic "))
                                 + run(QStringLiteral("><a:hlinkClick r:id=\"rId3\"/>"), QStringLiteral("link")) + QStringLiteral("</a:p>")
                                 + QStringLiteral("<a:p>") + bullet + run(QStringLiteral(">"), QStringLiteral("First point")) + QStringLiteral("</a:p>")
                                 + QStringLiteral("<a:p>") + number + run(QStringLiteral(">"), QStringLiteral("One")) + QStringLiteral("</a:p>")
                                 + QStringLiteral("<a:p>") + number + run(QStringLiteral(">"), QStringLiteral("Two")) + QStringLiteral("</a:p>");
            QString xml = QString::fromUtf8(p.data["/ppt/notesSlides/notesSlide1.xml"].xml);
            const qsizetype from = xml.indexOf(QStringLiteral("<a:p>")), to = xml.lastIndexOf(QStringLiteral("</a:p>")) + 6;
            xml.replace(from, to - from, body);
            p.data["/ppt/notesSlides/notesSlide1.xml"].xml = xml.toUtf8();
            p.rels << Rel{"/ppt/notesSlides/notesSlide1.xml", "hyperlink", "https://example.com/talk", true};
            return p;
        };
        QString err;
        auto d = deck::importPresentation(pack(richNotes()), &err);
        QVERIFY2(d, qPrintable(err));
        const QString words = QStringLiteral("Bold italic link\nFirst point\nOne\nTwo");
        QCOMPARE(deck::notesText(*d, *d->pages[0]), words);
        auto kinds = [&](const Document &doc) {
            const QTextDocument *sd = doc.storyDoc(doc.pages[0]->notesStoryId);
            QStringList out;
            for (QTextBlock b = sd->begin(); b.isValid(); b = b.next())
                for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                    const QTextCharFormat cf = it.fragment().charFormat();
                    out << QStringLiteral("%1|%2|%3|%4").arg(it.fragment().text()).arg(cf.fontWeight() > QFont::Normal).arg(cf.fontItalic()).arg(cf.isAnchor() ? cf.anchorHref() : QString());
                }
            return out;
        };
        const QStringList read = kinds(*d);
        QVERIFY(read.contains(QStringLiteral("Bold|1|0|")));
        QVERIFY(read.contains(QStringLiteral(" italic |0|1|")));
        QVERIFY(read.contains(QStringLiteral("link|0|0|https://example.com/talk")));
        // It is a story with formatting, not the words made plain.
        QTextDocument plain;
        jp::setStoryText(&plain, words);
        QVERIFY(jp::storyToJson(d->storyDoc(d->pages[0]->notesStoryId)) != jp::storyToJson(&plain));

        const QByteArray first = deck::exportPresentation(*d, &err);
        QVERIFY2(!first.isEmpty(), qPrintable(err));
        Exported e;
        QString why;
        QVERIFY2(unpack(first, &e, &why), qPrintable(why));
        const QString notesPart = part(e, QStringLiteral("/ppt/notesSlides/notesSlide1.xml"));
        for (const char *kept : {"b=\"1\"", "i=\"1\"", "<a:buChar", "<a:buAutoNum", "<a:hlinkClick"}) QVERIFY2(notesPart.contains(QLatin1String(kept)), kept);
        auto back = deck::importPresentation(first, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(kinds(*back), read);
        QCOMPARE(deck::notesText(*back, *back->pages[0]), words);
        // Saved again, the notes part is the same bytes, and reading it gives the same story.
        const QByteArray second = deck::exportPresentation(*back, &err);
        Exported e2;
        QVERIFY2(unpack(second, &e2, &why), qPrintable(why));
        auto again = deck::importPresentation(second, &err);
        QVERIFY2(again, qPrintable(err));
        QCOMPARE(jp::storyToJson(again->storyDoc(again->pages[0]->notesStoryId)), jp::storyToJson(back->storyDoc(back->pages[0]->notesStoryId)));
        QCOMPARE(e2.zip.value(QStringLiteral("ppt/notesSlides/notesSlide1.xml")), e.zip.value(QStringLiteral("ppt/notesSlides/notesSlide1.xml")));
    }

    // A note that lies about its size is read within the limits of any text: no more than 20,000 runs, 10,000 paragraphs, and 2,000,000 characters, and the words
    // that are kept are what notesText gives.
    void hostileFormattedNotesAreReadWithinLimits()
    {
        auto notesOf = [](const QString &body, QString *message = nullptr) {
            Parts p = samplePptx();
            QString xml = QString::fromUtf8(p.data["/ppt/notesSlides/notesSlide1.xml"].xml);
            const qsizetype from = xml.indexOf(QStringLiteral("<a:p>")), to = xml.lastIndexOf(QStringLiteral("</a:p>")) + 6;
            xml.replace(from, to - from, body);
            p.data["/ppt/notesSlides/notesSlide1.xml"].xml = xml.toUtf8();
            QString err;
            auto d = deck::importPresentation(pack(p), &err);
            if (message) *message = err;
            return d ? deck::notesText(*d, *d->pages[0]) : QStringLiteral("NO PRESENTATION: ") + err;
        };
        const QString cutMessage = QStringLiteral("Some text is longer than a text box is read to, so the rest of it is left out.");
        QString said;
        QString runs = QStringLiteral("<a:p>");
        for (int i = 0; i < 30000; ++i) runs += QStringLiteral("<a:r><a:rPr lang=\"en-US\"%1/><a:t>a</a:t></a:r>").arg(i % 2 ? QStringLiteral(" b=\"1\"") : QString());
        runs += QStringLiteral("</a:p>");
        QCOMPARE(notesOf(runs, &said).size(), 20000);
        QVERIFY2(said.contains(cutMessage), qPrintable(said));
        QString paragraphs;
        for (int i = 0; i < 15000; ++i) paragraphs += QStringLiteral("<a:p><a:r><a:rPr lang=\"en-US\" b=\"1\"/><a:t>x</a:t></a:r></a:p>");
        QCOMPARE(notesOf(paragraphs, &said).count(QLatin1Char('\n')), 9999);
        QVERIFY2(said.contains(cutMessage), qPrintable(said));
        const QString big = QStringLiteral("<a:p><a:r><a:rPr lang=\"en-US\" i=\"1\"/><a:t>") + QString(3000000, QLatin1Char('m')) + QStringLiteral("</a:t></a:r></a:p>");
        QCOMPARE(notesOf(big, &said).size(), 2000000);
        QVERIFY2(said.contains(cutMessage), qPrintable(said));
        QVERIFY2(notesOf(QStringLiteral("<a:p><a:r><a:t>short</a:t></a:r></a:p>"), &said) == QStringLiteral("short") && !said.contains(cutMessage), "a short note says nothing");
    }

    // Reset Layout on a handout master a file had puts the standard's places back for good: what the file had is let go, so saving and opening again reads the standard's places.
    void resettingAForeignHandoutMasterSticks()
    {
        auto d = deck::newPresentation();
        deck::PrintHeaderFooter hf;
        hf.header = true;
        hf.headerText = QStringLiteral("Head");
        deck::setPrintHeaderFooter(*d, deck::PrintedPages::Handouts, hf);
        QString err;
        Exported first;
        QString why;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &first, &why), qPrintable(why));
        const QString name = QStringLiteral("ppt/handoutMasters/handoutMaster1.xml");
        QString foreign = QString::fromUtf8(first.zip.value(name));
        foreign.replace(QRegularExpression(QStringLiteral("<p:bg>.*</p:bg>")), QStringLiteral("<p:bg><p:bgPr><a:solidFill><a:srgbClr val=\"112233\"/></a:solidFill><a:effectLst/></p:bgPr></p:bg>"));
        foreign.replace(QStringLiteral("<a:off x=\"0\" y=\"0\"/><a:ext cx=\"2971800\""), QStringLiteral("<a:off x=\"1000000\" y=\"2000000\"/><a:ext cx=\"1500000\""));
        ZipWriter zip;
        for (auto it = first.zip.cbegin(); it != first.zip.cend(); ++it) zip.add(it.key(), it.key() == name ? foreign.toUtf8() : it.value(), true);
        auto read = deck::importPresentation(zip.finish(), &err);
        QVERIFY2(read, qPrintable(err));
        QVERIFY(deck::hasHandoutMaster(*read));
        QVERIFY(!deck::keptMaster(*read, deck::PrintedPages::Handouts).isEmpty());
        deck::clearHandoutMaster(*read);
        QVERIFY(!deck::hasHandoutMaster(*read) && deck::keptMaster(*read, deck::PrintedPages::Handouts).isEmpty());
        QVERIFY(!read->appData.contains(QStringLiteral("handoutMasterReadLayout")));
        auto again = deck::importPresentation(deck::exportPresentation(*read, &err), &err);
        QVERIFY2(again, qPrintable(err));
        QVERIFY2(!deck::hasHandoutMaster(*again), "the standard's places");
        Exported out;
        QVERIFY2(unpack(deck::exportPresentation(*read, &err), &out, &why), qPrintable(why));
        QVERIFY(!part(out, QStringLiteral("/") + name).contains(QLatin1String("112233")));
        // (the header text the person chose is still there)
        QCOMPARE(deck::printHeaderFooter(*again, deck::PrintedPages::Handouts).headerText, QStringLiteral("Head"));
    }

    // A handout master written by hand, as another program may write one (an alternate-content block, an extension list with more than ours, and an extension nobody here knows):
    // read and written with no change it is the same bytes; changed once, everything it had that we do not know is still there.
    void aForeignHandoutMasterKeepsWhatItHas()
    {
        const QString xml = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<p:handoutMaster xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
            "xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\" xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" xmlns:x=\"urn:example:unknown\">"
            "<p:cSld><p:bg><p:bgPr><a:solidFill><a:srgbClr val=\"EEEEEE\"/></a:solidFill><a:effectLst/></p:bgPr></p:bg><p:spTree>"
            "<p:nvGrpSpPr><p:cNvPr id=\"1\" name=\"\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>"
            "<p:sp><p:nvSpPr><p:cNvPr id=\"2\" name=\"Header Placeholder 1\"/><p:cNvSpPr/><p:nvPr><p:ph type=\"hdr\" sz=\"quarter\"/></p:nvPr></p:nvSpPr>"
            "<p:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2971800\" cy=\"458788\"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:endParaRPr lang=\"en-US\"/></a:p></p:txBody></p:sp>"
            "<mc:AlternateContent><mc:Choice Requires=\"x\"><p:sp><p:nvSpPr><p:cNvPr id=\"50\" name=\"ChoiceShape\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr/></p:sp></mc:Choice>"
            "<mc:Fallback><p:sp><p:nvSpPr><p:cNvPr id=\"51\" name=\"FallbackShape\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr/></p:sp></mc:Fallback></mc:AlternateContent>"
            "</p:spTree><p:extLst><p:ext uri=\"{AAAAAAAA-0000-4000-8000-000000000001}\"><x:thing x:keep=\"yes\"/></p:ext>"
            "<p:ext uri=\"{AAAAAAAA-0000-4000-8000-000000000002}\"><x:other/></p:ext></p:extLst></p:cSld>"
            "<p:clrMap bg1=\"lt1\" tx1=\"dk1\" bg2=\"lt2\" tx2=\"dk2\" accent1=\"accent1\" accent2=\"accent2\" accent3=\"accent3\" accent4=\"accent4\" accent5=\"accent5\" accent6=\"accent6\" hlink=\"hlink\" folHlink=\"folHlink\"/>"
            "<p:hf hdr=\"1\" ftr=\"0\" dt=\"0\" sldNum=\"1\"/>"
            "<p:extLst><p:ext uri=\"{BBBBBBBB-0000-4000-8000-000000000003}\"><x:handoutOnly/></p:ext></p:extLst></p:handoutMaster>");
        auto d = deck::newPresentation();
        deck::PrintHeaderFooter hf;
        hf.header = true;
        deck::setPrintHeaderFooter(*d, deck::PrintedPages::Handouts, hf);
        QString err, why;
        Exported base;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &base, &why), qPrintable(why));
        const QString name = QStringLiteral("ppt/handoutMasters/handoutMaster1.xml");
        ZipWriter zip;
        for (auto it = base.zip.cbegin(); it != base.zip.cend(); ++it) zip.add(it.key(), it.key() == name ? xml.toUtf8() : it.value(), true);
        const QByteArray file = zip.finish();
        auto read = deck::importPresentation(file, &err);
        QVERIFY2(read, qPrintable(err));
        Exported same;
        QVERIFY2(unpack(deck::exportPresentation(*read, &err), &same, &why), qPrintable(why));
        QCOMPARE(same.zip.value(name), xml.toUtf8());
        // Edited once: the header moves, and the handouts lie across.
        deck::HandoutMaster m = deck::handoutMasterOf(*read, QSizeF(540, 720));
        m.custom = true;
        m.header = QRectF(0.2, 0.2, 0.3, 0.05);
        m.landscape = true;
        deck::setHandoutMaster(*read, m);
        Exported changed;
        QVERIFY2(unpack(deck::exportPresentation(*read, &err), &changed, &why), qPrintable(why));
        QVERIFY2(packageProblem(changed).isEmpty(), qPrintable(packageProblem(changed)));
        const QString out = part(changed, QStringLiteral("/") + name);
        for (const char *kept : {"mc:AlternateContent", "mc:Fallback", "ChoiceShape", "FallbackShape", "AAAAAAAA-0000-4000-8000-000000000001", "x:keep", "AAAAAAAA-0000-4000-8000-000000000002", "BBBBBBBB-0000-4000-8000-000000000003", "x:handoutOnly", "EEEEEE"})
            QVERIFY2(out.contains(QLatin1String(kept)), kept);
        QVERIFY2(out.contains(QStringLiteral("x=\"%1\"").arg(qRound64(0.2 * 6858000))), "the header moved");
        QVERIFY2(out.contains(QLatin1String("landscape=\"1\"")), "the orientation is kept in our extension");
        auto back = deck::importPresentation(deck::exportPresentation(*read, &err), &err);
        QVERIFY(back && deck::handoutMasterOf(*back, QSizeF(540, 720)).landscape);
    }

    // A shape taken away that a trigger names (as its object, or as an effect's target) takes only what names it: the main sequence, the other
    // triggers, and the rest of a trigger's effects go through a save and an open (the whole timing was dropped before), and the person is told.
    void exportTakesOnlyWhatNamesAShapeThatIsGone()
    {
        for (const char *which : {"object", "target", "both"}) {
            const QString mode = QString::fromLatin1(which);
            auto d = deck::newPresentation();
            Page &slide = *d->pages[0];
            QHash<QString, std::shared_ptr<ShapeItem>> shapes;
            auto shape = [&](const char *name, double x) {
                auto s = std::make_shared<ShapeItem>();
                s->name = QString::fromLatin1(name);
                s->rect = QRectF(x, 400, 60, 40);
                s->fill = Fill::solid(ColorRef::rgb(Qt::red));
                slide.items.push_back(s);
                shapes.insert(s->name, s);
                return deck::shapeNumber(slide, s->id);
            };
            const int a = shape("A", 20), b = shape("B", 100), c = shape("C", 180), dd = shape("D", 260), e = shape("E", 340), f = shape("F", 420);
            QVector<QPair<int, QString>> waits;
            if (mode == QLatin1String("object")) waits = {{b, animFadeIn(dd, 500)}, {e, animFadeIn(f, 500)}};
            else if (mode == QLatin1String("target")) waits = {{e, animFadeIn(b, 500)}, {e, animFadeIn(f, 500)}, {dd, animFadeIn(b, 500) + animFadeIn(f, 500, "withEffect")}};
            else waits = {{b, animFadeIn(b, 500)}, {e, animFadeIn(f, 500)}};
            QString after;
            int id = 100;
            for (const auto &w : waits)
                after += animXml(QStringLiteral("<p:seq concurrent='1' nextAc='seek'><p:cTn id='%1' restart='whenNotActive' fill='hold' evtFilter='cancelBubble' nodeType='interactiveSeq'><p:stCondLst><p:cond evt='onClick' delay='0'><p:tgtEl><p:spTgt spid='%2'/></p:tgtEl></p:cond></p:stCondLst><p:endSync evt='end' delay='0'><p:rtn val='all'/></p:endSync><p:childTnLst>").arg(++id).arg(w.first).toLatin1().constData())
                    + animGroup(0, {w.second}) + animXml("</p:childTnLst></p:cTn></p:seq>");
            slide.props[QStringLiteral("timingXml")] = animTiming(animSteps({animFadeIn(a, 500), animFadeIn(c, 500)}), after);
            const QString before = slide.props.value(QStringLiteral("timingXml")).toString();
            // Plain delete: the shape leaves the slide, and nothing else is touched.
            ItemPtr gone = shapes.value(QStringLiteral("B"));
            slide.items.erase(std::remove(slide.items.begin(), slide.items.end(), gone), slide.items.end());
            QString err;
            QStringList skipped;
            const QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
            QVERIFY2(!bytes.isEmpty(), qPrintable(err));
            QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("gone")), qPrintable(mode + QLatin1String(": ") + skipped.join(QLatin1Char('\n'))));
            auto back = deck::importPresentation(bytes, &err);
            QVERIFY2(back, qPrintable(err));
            QHash<QString, int> numbers;
            for (const ItemPtr &it : back->pages[0]->items) numbers.insert(it->name, it->sourceId);
            QSet<int> mainShapes;
            for (const deck::Anim &an : deck::readAnimations(*back->pages[0]).effects) mainShapes.insert(an.shape);
            QVERIFY2(mainShapes == QSet<int>({numbers.value(QStringLiteral("A")), numbers.value(QStringLiteral("C"))}), qPrintable(mode + QLatin1String(": main sequence")));
            const deck::Timeline tl = deck::timelineOf(*back->pages[0]);
            QHash<int, QSet<int>> triggers;
            for (const deck::Trigger &t : tl.triggers)
                for (const deck::Effect &ef : t.effects)
                    for (const deck::Behavior &bh : ef.behaviors) triggers[t.shape].insert(bh.target.shape);
            QHash<int, QSet<int>> want;
            const int nd = numbers.value(QStringLiteral("D")), ne = numbers.value(QStringLiteral("E")), nf = numbers.value(QStringLiteral("F"));
            if (mode == QLatin1String("object")) want = {{ne, {nf}}};
            else if (mode == QLatin1String("target")) want = {{ne, {nf}}, {nd, {nf}}};
            else want = {{ne, {nf}}};
            QVERIFY2(triggers == want, qPrintable(mode + QLatin1String(": triggers")));
            QCOMPARE(slide.props.value(QStringLiteral("timingXml")).toString(), before);   // the document itself is as it was
        }
    }

    // Pictures on a notes page are carried through open and save untouched, with their parts and links.
    void picturesOnANotesPageSurviveASavedPptx()
    {
        QString err;
        auto d = deck::importPresentation(pack(notesPicturesPptx(2)), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        const QList<QByteArray> images = notesImages(bytes, &e);
        QCOMPARE(images.size(), 2);
        QVERIFY(images.contains(tinyPng() + QByteArray::number(0)) && images.contains(tinyPng() + QByteArray::number(1)));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        // and the next save of that file still has them, with the words
        auto again = deck::importPresentation(bytes, &err);
        QVERIFY2(again, qPrintable(err));
        QVERIFY(deck::notesText(*again, *again->pages[0]).contains(QStringLiteral("Say hello first")));
        Exported e2;
        QCOMPARE(notesImages(deck::exportPresentation(*again, &err), &e2).size(), 2);
    }

    // Changing the notes' words leaves the pictures; a slide that is deleted takes its notes pictures with it, and no part is left behind.
    void editedNotesKeepTheirPicturesAndADeletedSlideTakesThem()
    {
        QString err;
        auto d = deck::importPresentation(pack(notesPicturesPptx(1)), &err);
        QVERIFY2(d, qPrintable(err));
        d->storyDoc(d->pages[0]->notesStoryId)->setPlainText(QStringLiteral("New words"));
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        Exported e;
        QCOMPARE(notesImages(bytes, &e).size(), 1);
        QVERIFY(part(e, relationshipTargets(e, QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/notesSlide")).value(0)).contains(QStringLiteral("New words")));
        const QByteArray picture = tinyPng() + QByteArray::number(0);
        auto holdsPicture = [&](const Exported &x) {
            int n = 0;
            for (const QString &name : x.pkg.partNames()) n += x.pkg.part(name) == picture;
            return n;
        };
        QCOMPARE(holdsPicture(e), 1);   // (before the delete the part is there: this is what the next half is measured against)
        d->pages.erase(d->pages.begin());
        const QByteArray without = deck::exportPresentation(*d, &err);
        Exported gone;
        QString why;
        QVERIFY2(unpack(without, &gone, &why), qPrintable(why));
        QCOMPARE(holdsPicture(gone), 0);
        QVERIFY2(packageProblem(gone).isEmpty(), qPrintable(packageProblem(gone)));
    }

    // An .odp has no place the notes' pictures are written to here, so its save names them (and the open notice says they are kept, not shown).
    void anOdpSaveNamesThePicturesOnANotesPage()
    {
        QString err;
        auto d = deck::importPresentation(pack(notesPicturesPptx(1)), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY2(err.contains(QStringLiteral("they are kept when you save as .pptx.")), qPrintable(err));
        QStringList skipped;
        QVERIFY(!deck::exportOdp(*d, false, &err, &skipped).isEmpty());
        QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("pictures and other shapes on notes pages are left out")), qPrintable(skipped.join(QLatin1Char('\n'))));
        QStringList clean;
        auto plain = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY(plain);
        QVERIFY(!err.contains(QStringLiteral("kept when you save")));
        QVERIFY(!deck::exportOdp(*plain, false, &err, &clean).isEmpty());
        QVERIFY2(!clean.join(QLatin1Char('\n')).contains(QStringLiteral("notes pages")), qPrintable(clean.join(QLatin1Char('\n'))));
    }

    // A file with more pictures on its notes pages than are kept keeps the first ones and says the rest are left out; the save is still a sound file.
    void hostileNotesPicturesStayWithinTheBoundsAndSayAMore()
    {
        const int count = 5000 + 40;
        QString err;
        auto d = deck::importPresentation(pack(notesPicturesPptx(count)), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY2(err.contains(QStringLiteral("40 pictures and shapes on notes pages are left out: the file holds more of them")), qPrintable(err));
        QVERIFY2(err.contains(QStringLiteral("keeps 5000 of them and leaves out 40")), qPrintable(err));
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        Exported e;
        QCOMPARE(notesImages(bytes, &e).size(), 5000);
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
    }

    // A link on a notes shape to a slide, the presentation, or the properties is taken off (the picture stays): no part is written twice, and the package is sound.
    void aNotesShapeBringsNoPartButItsPicturesAndCharts()
    {
        Parts parts = notesShapesPptx(notesPic(20, "A", "rId3", "<a:hlinkClick r:id=\"rId4\" action=\"ppaction://hlinksldjump\"/>") + notesPic(21, "B", "rId3", "<a:hlinkClick r:id=\"rId5\"/>")
                                          + notesPic(22, "C", "rId3", "<a:hlinkClick r:id=\"rId6\"/>"),
                                      {Rel{"/ppt/notesSlides/notesSlide1.xml", "slide", "/ppt/slides/slide2.xml"}, Rel{"/ppt/notesSlides/notesSlide1.xml", "officeDocument", "/ppt/presentation.xml"},
                                       Rel{"/ppt/notesSlides/notesSlide1.xml", "http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties", "/docProps/core.xml"}});
        parts.data["/docProps/core.xml"] = {QStringLiteral("application/vnd.openxmlformats-package.core-properties+xml"),
                                            "<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\"><dc:title>T</dc:title></cp:coreProperties>"};
        QString err;
        auto base = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY(base);
        Exported plain;
        QVERIFY(unpack(deck::exportPresentation(*base, &err), &plain, &err));
        auto d = deck::importPresentation(pack(parts), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY2(err.contains(QStringLiteral("3 links on notes pages are left out")), qPrintable(err));
        Exported e;
        QCOMPARE(notesImages(deck::exportPresentation(*d, &err), &e).size(), 1);
        for (const QString &kind : {QStringLiteral("slide+xml"), QStringLiteral("presentation.main+xml"), QStringLiteral("core-properties+xml")})
            QCOMPARE(partsOfType(e, kind), partsOfType(plain, kind));
        const QString notes = part(e, relationshipTargets(e, QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/notesSlide")).value(0));
        QVERIFY2(!notes.contains(QStringLiteral("hlinkClick")), qPrintable(notes));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
    }

    // Many shapes that are left out, all naming one large part, read it no more than once: if each read it, the package's whole allowance of inflated bytes would be spent and later slides would not open.
    void shapesLeftOutNeverReadTheirPartMoreThanOnce()
    {
        QString shapes;
        for (int n = 0; n < 500; ++n) shapes += notesPic(20 + n, "S", "rId3", QString(), QString()).replace(QStringLiteral("</p:pic>"), QStringLiteral("<p:style><a:fillRef r:id=\"rId99\"/></p:style></p:pic>"));
        Parts parts = notesShapesPptx(shapes);
        parts.data["/ppt/media/notes0.png"] = {QStringLiteral("image/png"), QByteArray(8 << 20, '\0')};
        QString err;
        auto d = deck::importPresentation(pack(parts), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY2(err.contains(QStringLiteral("500 pictures and shapes on notes pages are left out: a part they need is missing")), qPrintable(err));
        QCOMPARE(int(d->pages.size()), 2);
        QVERIFY(deck::notesText(*d, *d->pages[0]).contains(QStringLiteral("Say hello first")));
        QVERIFY2(!err.contains(QStringLiteral("can't be read")), qPrintable(err));
        QVERIFY(!d->pages[0]->props.contains(deck::notesKeptKey()));
    }

    // The addresses of a linked picture and of a hyperlink are not kept (nor fetched), and the notice says so.
    void externalAddressesOnANotesShapeAreNotKept()
    {
        Parts parts = notesShapesPptx(notesPic(20, "A", "rId3", "<a:hlinkClick r:id=\"rId5\"/>", " r:link=\"rId4\""),
                                      {Rel{"/ppt/notesSlides/notesSlide1.xml", "image", "file://host/share/x.png", true}, Rel{"/ppt/notesSlides/notesSlide1.xml", "hyperlink", "https://example.com/page", true}});
        QString err;
        auto d = deck::importPresentation(pack(parts), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY2(err.contains(QStringLiteral("2 links on notes pages are left out")), qPrintable(err));
        Exported e;
        QCOMPARE(notesImages(deck::exportPresentation(*d, &err), &e).size(), 1);
        for (auto it = e.zip.cbegin(); it != e.zip.cend(); ++it) QVERIFY2(!it.value().contains("host/share") && !it.value().contains("example.com"), qPrintable(it.key()));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
    }

    // Carried shapes are numbered again so that no number repeats on the page (the page's own places are 1, 2, and 3), and a connector in a group follows its shape.
    void carriedShapesGetNumbersThatDoNotRepeat()
    {
        const QString group = QStringLiteral("<p:grpSp><p:nvGrpSpPr><p:cNvPr id=\"2\" name=\"G\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>") + notesPic(3, "Pic3", "rId3")
                              + QStringLiteral("<p:cxnSp><p:nvCxnSpPr><p:cNvPr id=\"1\" name=\"Join\"/><p:cNvCxnSpPr><a:stCxn id=\"3\" idx=\"0\"/></p:cNvCxnSpPr><p:nvPr/></p:nvCxnSpPr><p:spPr/></p:cxnSp></p:grpSp>");
        QString err;
        auto d = deck::importPresentation(pack(notesShapesPptx(group + notesPic(2, "Other", "rId3"))), &err);
        QVERIFY2(d, qPrintable(err));
        Exported e;
        QCOMPARE(notesImages(deck::exportPresentation(*d, &err), &e).size(), 1);
        const QString notes = part(e, relationshipTargets(e, QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/notesSlide")).value(0));
        static const QRegularExpression ids(QStringLiteral("<p:cNvPr id=\"(\\d+)\" name=\"([^\"]*)\""));
        QSet<QString> seen;
        QHash<QString, QString> byName;
        int count = 0;
        for (auto it = ids.globalMatch(notes); it.hasNext();) {
            const auto m = it.next();
            seen.insert(m.captured(1));
            byName.insert(m.captured(2), m.captured(1));
            ++count;
        }
        QVERIFY2(count >= 6 && seen.size() == count, qPrintable(notes));
        static const QRegularExpression joined(QStringLiteral("<a:stCxn[^>]*\\bid=\"(\\d+)\""));
        const auto join = joined.match(notes);
        QVERIFY2(join.hasMatch() && join.captured(1) == byName.value(QStringLiteral("Pic3")), qPrintable(notes));
    }

    // The notes shapes' own budget: a file whose notes shapes fill it does not use up what the slides' tables and frames are kept with.
    void notesShapesDoNotUseUpTheSlidesKeptSettings()
    {
        QString kids;
        kids.reserve(1700000);
        for (int n = 0; n < 149980; ++n) kids += QStringLiteral("<a:ext/>");
        const QString big = QStringLiteral("<p:grpSp><p:nvGrpSpPr><p:cNvPr id=\"50\" name=\"Big\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>") + kids + QStringLiteral("</p:grpSp>");
        Parts parts = notesShapesPptx(big);
        // (the second slide is read after the first one's notes: its table frame is kept as written only while the slides' own settings have room)
        QString slide2 = QString::fromUtf8(parts.data["/ppt/slides/slide2.xml"].xml);
        slide2.replace(QStringLiteral("</p:spTree>"), unknownFrame(30) + QStringLiteral("</p:spTree>"));
        parts.data["/ppt/slides/slide2.xml"].xml = slide2.toUtf8();
        QString err;
        auto d = deck::importPresentation(pack(parts), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(d->pages[0]->props.contains(deck::notesKeptKey()));
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        Exported e;
        QString why;
        QVERIFY2(unpack(bytes, &e, &why), qPrintable(why));
        QVERIFY2(part(e, QStringLiteral("/ppt/slides/slide2.xml")).contains(QStringLiteral("urn:test:unknown-kind")), "the table frame of the slide is still kept as written");
    }

    // A copy of a slide, or a slide from another presentation, carries no notes shapes past the presentation's budget, and says so then.
    void copiesPastTheNotesBudgetCarryNoNotesShapesAndSayIt()
    {
        Parts parts = notesShapesPptx(notesPic(20, "A", "rId3"));
        parts.data["/ppt/media/notes0.png"] = {QStringLiteral("image/png"), QByteArray(40 << 20, '\0')};
        QString err;
        auto d = deck::importPresentation(pack(parts), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(d->pages[0]->props.contains(deck::notesKeptKey()));
        int workbooks = 0, notes = 0;
        QCOMPARE(deck::duplicateSlide(*d, 0, &workbooks, &notes), 1);
        QCOMPARE(notes, 1);
        QVERIFY(!d->pages[1]->props.contains(deck::notesKeptKey()));
        QVERIFY(d->pages[0]->props.contains(deck::notesKeptKey()));
        // a slide of another presentation that holds as much
        auto other = deck::importPresentation(pack(parts), &err);
        QVERIFY(other);
        QStringList told;
        const int at = deck::insertSlideFrom(*d, 1, *other, 0, true, &told);
        QVERIFY(at >= 0);
        QVERIFY2(told.join(QLatin1Char('\n')).contains(deck::notesShapesNotCopiedSentence()), qPrintable(told.join(QLatin1Char('\n'))));
        QVERIFY(!d->pages[at]->props.contains(deck::notesKeptKey()));
        // within the budget a copy keeps them, and saves them as its own
        auto small = deck::importPresentation(pack(notesPicturesPptx(1)), &err);
        QVERIFY(small);
        QCOMPARE(deck::duplicateSlide(*small, 0, &workbooks, &notes), 1);
        QVERIFY(small->pages[1]->props.contains(deck::notesKeptKey()));
        Exported e;
        QString why;
        QVERIFY2(unpack(deck::exportPresentation(*small, &err), &e, &why), qPrintable(why));
        const QStringList first = relationshipTargets(e, relationshipTargets(e, QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("/notesSlide")).value(0), QStringLiteral("/image"));
        const QStringList second = relationshipTargets(e, relationshipTargets(e, QStringLiteral("/ppt/slides/slide2.xml"), QStringLiteral("/notesSlide")).value(0), QStringLiteral("/image"));
        QVERIFY(first.size() == 1 && second.size() == 1 && first != second);
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
    }

    // Slides that each have a notes picture with the same file name keep their own, under names that do not meet.
    void severalSlidesWithNotesPicturesKeepEachOwn()
    {
        Parts parts = samplePptx();
        const QString notes1 = QString::fromUtf8(parts.data["/ppt/notesSlides/notesSlide1.xml"].xml);
        QString first = notes1, second = notes1;
        first.replace(QStringLiteral("</p:spTree>"), notesPic(20, "One", "rId3") + QStringLiteral("</p:spTree>"));
        second.replace(QStringLiteral("</p:spTree>"), notesPic(20, "Two", "rId3") + QStringLiteral("</p:spTree>")).replace(QStringLiteral("Say hello first"), QStringLiteral("Slide two words"));
        parts.data["/ppt/notesSlides/notesSlide1.xml"].xml = first.toUtf8();
        parts.data["/ppt/notesSlides/notesSlide2.xml"] = {parts.data["/ppt/notesSlides/notesSlide1.xml"].type, second.toUtf8()};
        parts.data["/ppt/media/a/img.png"] = {QStringLiteral("image/png"), tinyPng() + "A"};
        parts.data["/ppt/media/b/img.png"] = {QStringLiteral("image/png"), tinyPng() + "B"};
        parts.rels << Rel{"/ppt/notesSlides/notesSlide1.xml", "image", "/ppt/media/a/img.png"} << Rel{"/ppt/slides/slide2.xml", "notesSlide", "/ppt/notesSlides/notesSlide2.xml"}
                   << Rel{"/ppt/notesSlides/notesSlide2.xml", "notesMaster", "/ppt/notesMasters/notesMaster1.xml"} << Rel{"/ppt/notesSlides/notesSlide2.xml", "slide", "/ppt/slides/slide2.xml"}
                   << Rel{"/ppt/notesSlides/notesSlide2.xml", "image", "/ppt/media/b/img.png"};
        QString err;
        auto d = deck::importPresentation(pack(parts), &err);
        QVERIFY2(d, qPrintable(err));
        Exported e;
        QString why;
        QVERIFY2(unpack(deck::exportPresentation(*d, &err), &e, &why), qPrintable(why));
        QStringList names;
        for (int slide = 1; slide <= 2; ++slide) {
            const QString notesPart = relationshipTargets(e, QStringLiteral("/ppt/slides/slide%1.xml").arg(slide), QStringLiteral("/notesSlide")).value(0);
            const QStringList images = relationshipTargets(e, notesPart, QStringLiteral("/image"));
            QCOMPARE(images.size(), 1);
            QCOMPARE(e.pkg.part(images[0]), tinyPng() + (slide == 1 ? "A" : "B"));
            names << images[0];
        }
        QVERIFY(names[0] != names[1]);
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
    }

    // Groups inside groups far past any depth a person draws, and a picture's link id that is one the writer gives to something else, are carried whole and linked right.
    void deepGroupsAndLinkIdsTheWriterUsesAreCarried()
    {
        for (const int depth : {240, 300}) {
        QString shape;
        for (int n = 0; n < depth; ++n) shape += QStringLiteral("<p:grpSp><p:nvGrpSpPr><p:cNvPr id=\"%1\" name=\"G\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>").arg(30 + n);
        shape += notesPic(900, "Deep", "rId1");
        for (int n = 0; n < depth; ++n) shape += QStringLiteral("</p:grpSp>");
        Parts parts = samplePptx();
        QString notes = QString::fromUtf8(parts.data["/ppt/notesSlides/notesSlide1.xml"].xml);
        notes.replace(QStringLiteral("</p:spTree>"), shape + QStringLiteral("</p:spTree>"));
        parts.data["/ppt/notesSlides/notesSlide1.xml"].xml = notes.toUtf8();
        parts.data["/ppt/media/notes0.png"] = {QStringLiteral("image/png"), tinyPng() + QByteArray::number(0)};
        // (the picture is the first link of the notes part, rId1: the id the writer gives its notes master)
        parts.rels.erase(std::remove_if(parts.rels.begin(), parts.rels.end(), [](const Rel &r) { return r.source == QLatin1String("/ppt/notesSlides/notesSlide1.xml"); }), parts.rels.end());
        parts.rels << Rel{"/ppt/notesSlides/notesSlide1.xml", "image", "/ppt/media/notes0.png"} << Rel{"/ppt/notesSlides/notesSlide1.xml", "notesMaster", "/ppt/notesMasters/notesMaster1.xml"}
                   << Rel{"/ppt/notesSlides/notesSlide1.xml", "slide", "/ppt/slides/slide1.xml"};
        QString err;
        auto d = deck::importPresentation(pack(parts), &err);
        QVERIFY2(d, qPrintable(err));
        // (a notes part nested past the XML reader's depth of 256 is not read at all, words and all: that is as it was)
        QVERIFY(deck::notesText(*d, *d->pages[0]).contains(QStringLiteral("Say hello first")) == (depth == 240));
        Exported e;
        QCOMPARE(notesImages(deck::exportPresentation(*d, &err), &e).size(), depth == 240 ? 1 : 0);
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        }
    }

    // When every notes shape is left out the notice says none are kept (not that they are).
    void theOpenNoticeSaysNoneAreKeptWhenAllAreLeftOut()
    {
        QString err;
        auto d = deck::importPresentation(pack(notesShapesPptx(notesPic(20, "A", "rId99"))), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY2(err.contains(QStringLiteral("Saved as .pptx, the file keeps none of them (1 left out).")), qPrintable(err));
        QVERIFY2(!err.contains(QStringLiteral("they are kept when you save")), qPrintable(err));
    }
};

JP_TEST_CLASS(DeckPptxExportTests)
#include "tst_deck_pptxexport.moc"
