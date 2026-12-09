// JeffWrite's pictures held to the shared limits (libs/base/render/pictureguard.h): a picture a file claims is too big to decode is shown as a picture that cannot be, and the
// file's bytes of it are kept; pictures within the limits are shown whole.
#include "tst_write.h"
#include "render/pictureguard.h"
#include "app/picturetools.h"
#include "app/compresspictures.h"
#include <QClipboard>
#include <QImageWriter>
#include <QMimeData>
#include <QSignalSpy>
#include "app/shapetextedit.h"
#include "core/blipeffects.h"
#include "core/picturefx.h"
#include "core/wrapfit.h"
#include "io/zip.h"

#include <QProcess>
#include <QTemporaryDir>

namespace {

// A PNG of `side` pixels each way, one bit a pixel: a few kilobytes in the file, and the toolkit alone would decode it (side 24,000: 72 MB), though its header claims 576 million pixels.
QByteArray monoPng(int side)
{
    QImage image(side, side, QImage::Format_Mono);
    image.fill(0);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return png;
}

// A PNG of `side` pixels each way, 16 bits a pixel (side 14,000: 196 million pixels, under the limit on pixels, 392 MB when decoded and 1.2 GB at the peak of a decode, past the limit on bytes).
QByteArray grayPng(int side)
{
    QImage image(side, side, QImage::Format_Grayscale16);
    image.fill(0);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return png;
}

// A color picture of `width` by `height` pixels with a stripe in it.
QByteArray colorPng(int width, int height)
{
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(qRgb(200, 30, 30));
    for (int x = 0; x < width; ++x) image.setPixel(x, height / 2, qRgb(10, 10, 200));
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return png;
}


// The checksum PNG chunks carry.
quint32 crc32Of(const QByteArray &bytes)
{
    quint32 crc = 0xFFFFFFFFu;
    for (const char c : bytes) {
        crc ^= quint8(c);
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

// A PNG of a few dozen bytes whose header claims `side` pixels each way at 16 bits a color and four colors, and whose picture is cut short: a header is all the reader needs to say what a
// decode would take (side 9,000: 81 million pixels, 648 MB held, 1.3 GB at the peak), and nothing real is made of it.
QByteArray claimingPng(int side)
{
    auto chunk = [](const char *type, const QByteArray &data) {
        QByteArray out;
        QDataStream s(&out, QIODevice::WriteOnly);
        s << quint32(data.size());
        out.append(type, 4);
        out.append(data);
        QByteArray tail = QByteArray(type, 4) + data;
        QDataStream t(&out, QIODevice::Append);
        t << crc32Of(tail);
        return out;
    };
    QByteArray header;
    QDataStream h(&header, QIODevice::WriteOnly);
    h << quint32(side) << quint32(side);
    header.append(char(16)).append(char(6)).append(char(0)).append(char(0)).append(char(0));
    QByteArray zlib = qCompress(QByteArray(1, '\0'));
    zlib.remove(0, 4);   // (the toolkit's own length is not part of the stream)
    return QByteArray("\x89PNG\r\n\x1a\n", 8) + chunk("IHDR", header) + chunk("IDAT", zlib) + chunk("IEND", QByteArray());
}

// A small picture with some see-through pixels.
QByteArray smallPng(int side)
{
    QImage image(side, side, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    for (int i = 0; i < side; ++i) image.setPixel(i, i, qRgba(200, 20, 20, 255));
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return png;
}

// A package with every picture part of it (/word/media/) swapped for `with`.
QByteArray withPicturesSwapped(const QByteArray &zip, const QByteArray &with)
{
    QMap<QString, QByteArray> items;
    if (!readZip(zip, items)) return QByteArray();
    ZipWriter z;
    for (auto it = items.cbegin(); it != items.cend(); ++it) z.add(it.key(), it.key().startsWith(QLatin1String("word/media/")) ? with : it.value(), true);
    return z.finish();
}

// A document of "Before", a picture of 100 by 50 points (the bytes given), and "After".
QByteArray docxOfPicture(const QByteArray &picture)
{
    using namespace detail_tst_write;
    const QByteArray body = "<w:p><w:r><w:t>Before</w:t></w:r></w:p><w:p><w:r><w:pict " + QByteArray(kVml) +
                            "><v:shape id=\"p0\" type=\"#_x0000_t75\" style=\"width:100pt;height:50pt\"><v:imagedata r:id=\"rIdPic\"/></v:shape></w:pict></w:r></w:p><w:p><w:r><w:t>After</w:t></w:r></w:p>";
    return makeDocxWithPicture(body, false, picture);
}

bool putFile(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    const bool ok = f.write(bytes) == bytes.size();
    f.close();
    return ok;
}

#ifdef Q_OS_LINUX
// The kilobytes the kernel reports for this process under `name` (VmRSS: held now, VmHWM: the most held).
qint64 statusKb(const char *name)
{
    QFile f(QStringLiteral("/proc/self/status"));
    if (!f.open(QIODevice::ReadOnly)) return 0;
    for (const QByteArray &line : f.readAll().split('\n'))
        if (line.startsWith(name)) return line.mid(int(strlen(name))).trimmed().split(' ').value(0).toLongLong();
    return 0;
}
#endif

// In the memory-checker build the checker's own bookkeeping inflates a process's peak, so a memory size means nothing there.
#if defined(__SANITIZE_ADDRESS__) || (defined(__has_feature) && __has_feature(address_sanitizer))
constexpr bool kMemoryChecked = true;
#else
constexpr bool kMemoryChecked = false;
#endif

} // namespace

// A picture whose header claims more than a decode may take (here 576 million one-bit pixels, which the toolkit's own limit lets through) is not decoded: the document opens through
// the window with its text, the picture's frame at its stored size shows the mark of a picture that cannot be shown, and a save writes the picture's bytes as they were.
// A freed picture's place is reused by another picture of the same size: the new one is drawn, never the old one's decode.
void WriteTests::aPictureInTheOldOnesPlaceIsNotDrawnAsTheOldOne()
{
    auto bmp = [](const QColor &c) {
        QImage image(37, 23, QImage::Format_RGB32);
        image.fill(c);
        QByteArray out;
        QBuffer b(&out);
        b.open(QIODevice::WriteOnly);
        image.save(&b, "BMP");
        return out;
    };
    const QByteArray red = bmp(Qt::red), blue = bmp(Qt::blue);
    QCOMPARE(red.size(), blue.size());
    // (bytes that borrow a buffer: the buffer is another picture's after it is written over, at the same place and size)
    QByteArray buffer(red.constData(), red.size());
    ImageData a;
    a.format = QStringLiteral("bmp");
    a.bytes = QByteArray::fromRawData(buffer.constData(), buffer.size());
    QCOMPARE(a.image().pixelColor(5, 5), QColor(Qt::red));
    memcpy(buffer.data(), blue.constData(), size_t(blue.size()));
    a.cache = QImage();
    QCOMPARE(a.image().pixelColor(5, 5), QColor(Qt::blue));
}

void WriteTests::aPictureTooBigToDecodeIsShownAsMissingAndItsBytesAreKept()
{
    using namespace detail_tst_write;
    // (The toolkit alone would decode either: its limit counts the bytes, 72 and 392 MB, and the limit is 2,048.)
    for (const QByteArray &hostile : {monoPng(24000), grayPng(14000)}) {
        QVERIFY(hostile.size() < (8 << 20));
        QVERIFY(jp::pictureHeaderOf(hostile).tooBig());
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("big.docx"));
        QVERIFY(putFile(path, docxOfPicture(hostile)));
        const qint64 bytes = jp::pictureDecodedBytesForTest();
        WriteWindow win;
        QVERIFY(win.openFile(path));
        WriteDoc *doc = win.document();
        QVERIFY(doc);
        QVERIFY(doc->story()->toPlainText().contains(QLatin1String("Before")) && doc->story()->toPlainText().contains(QLatin1String("After")));
        auto pic = std::dynamic_pointer_cast<PictureItem>(inlineObjectOf(*doc));
        QVERIFY(pic);
        QVERIFY(std::abs(pic->rect.width() - 100) < 0.01 && std::abs(pic->rect.height() - 50) < 0.01);
        // The picture that cannot be shown: the mark, in a white frame with an outline.
        QCOMPARE(int(doc->flow().images.size()), 1);
        QCOMPARE(doc->flow().images[0].bytes, missingPictureMarkPng());
        QVERIFY2(pic->fill.type == Fill::Solid && !pic->stroke.isNone(), "a white frame with an outline");
        // Laid out and drawn: nothing the size of the claim is made.
        const auto page = doc->pager().materialize(0);
        QVERIFY(page);
        for (auto it = page->doc->images.cbegin(); it != page->doc->images.cend(); ++it) QVERIFY(!page->doc->image(it.key()).isNull() && page->doc->image(it.key()).width() <= 128);
        QVERIFY2(jp::pictureDecodedBytesForTest() - bytes < (1 << 20), qPrintable(QString::number(jp::pictureDecodedBytesForTest() - bytes)));
        if (const QString shots = qEnvironmentVariable("JW_SHOT_DIR"); !shots.isEmpty()) {   // (a picture of the page, for looking at)
        QDir().mkpath(shots);
        PageView view;
        view.resize(1000, 700);
        view.setDocument(doc);
        view.show();
        view.pageImage(0, 816).save(QDir(shots).filePath(QStringLiteral("too-big-picture-%1.png").arg(hostile.size())));
    }
    // Saved from the window: the part is the file's bytes.
        const QString saved = dir.filePath(QStringLiteral("saved.docx"));
        QVERIFY(win.saveTo(saved));
        QFile f(saved);
        QVERIFY(f.open(QIODevice::ReadOnly));
        office::Package p;
        QVERIFY(p.read(f.readAll()));
        int found = 0;
        for (const QString &name : p.partNames())
            if (name.startsWith(QLatin1String("/word/media/"))) {
                QCOMPARE(p.part(name), hostile);
                ++found;
            }
        QCOMPARE(found, 1);
    }
}

// A header that repeats one picture 10,000 times: the part is cut at the limit when the file opens, the notes say how many were left out, the document says it left something out, and
// the saved file has no more than the limit (counts, not time).
namespace {
// A document whose default header holds `inner` (runs), with the picture the runs name as rIdPic.
QByteArray docxWithHeader(const QByteArray &inner)
{
    using namespace detail_tst_write;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QByteArray header = QByteArray("<w:hdr ") + kNs + " " + kVml + "><w:p>" + inner + "</w:p></w:hdr>";
    office::PackageWriter w;
    const QByteArray png = colorPng(20, 10);
    w.addPart(QStringLiteral("/word/document.xml"),
              xml(QByteArray("<w:document ") + kNs + "><w:body><w:p><w:r><w:t>Body</w:t></w:r></w:p><w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdHdr\"/></w:sectPr></w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addPart(QStringLiteral("/word/header1.xml"), xml(header), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"));
    w.addPart(QStringLiteral("/word/media/image1.png"), png, QStringLiteral("image/png"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdHdr"), rel + QStringLiteral("header"), QStringLiteral("/word/header1.xml"));
    w.addRelationshipWithId(QStringLiteral("/word/header1.xml"), QStringLiteral("rIdPic"), rel + QStringLiteral("image"), QStringLiteral("/word/media/image1.png"));
    return w.finish();
}
} // namespace

void WriteTests::aHeaderOfTenThousandPicturesOpensWithTheFirstOnesAndSaysSo()
{
    const QByteArray one = "<w:r><w:pict><v:shape id=\"p\" type=\"#_x0000_t75\" style=\"width:10pt;height:5pt\"><v:imagedata r:id=\"rIdPic\"/></v:shape></w:pict></w:r>";
    QByteArray inner;
    for (int i = 0; i < 10000; ++i) inner += one;
    QString error;
    QStringList notes;
    std::unique_ptr<WriteDoc> doc = WriteDoc::fromDocx(docxWithHeader(inner), &error, &notes);
    QVERIFY2(doc, qPrintable(error));
    const QTextDocument *story = doc->flow().section(0).header.odd.get();
    QVERIFY(story);
    const int shown = story->toPlainText().count(QChar::ObjectReplacementCharacter);
    QVERIFY2(shown > 0 && shown <= 200, qPrintable(QString::number(shown)));
    QVERIFY2(notes.join(QLatin1Char('|')).contains(QStringLiteral("after the first 200")), qPrintable(notes.join(QLatin1Char('|'))));
    QVERIFY(doc->leftSomethingOut());
    const QByteArray saved = doc->toDocx(&error);
    QVERIFY2(!saved.isEmpty(), qPrintable(error));
    office::Package p;
    QVERIFY(p.read(saved));
    int inHeaders = 0;
    for (const QString &name : p.partNames())
        if (name.contains(QLatin1String("/header"))) inHeaders += p.part(name).count("<w:drawing") + p.part(name).count("<w:pict");
    QVERIFY2(inHeaders > 0 && inHeaders <= 200, qPrintable(QString::number(inHeaders)));
}

// A picture of a header that floats or sits behind the text is written to an .rtf in line with the words, and the notice says so.
void WriteTests::aFloatingHeaderPictureIsToldWhenAnRtfWritesItInLine()
{
    const QByteArray floating = "<w:r><w:drawing><wp:anchor xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                                "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\" distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" simplePos=\"0\" relativeHeight=\"1\" behindDoc=\"1\" locked=\"0\" "
                                "layoutInCell=\"1\" allowOverlap=\"1\"><wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"page\"><wp:posOffset>900000</wp:posOffset></wp:positionH>"
                                "<wp:positionV relativeFrom=\"page\"><wp:posOffset>0</wp:posOffset></wp:positionV><wp:extent cx=\"1270000\" cy=\"635000\"/><wp:wrapNone/><wp:docPr id=\"1\" name=\"p\"/>"
                                "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:pic><pic:nvPicPr><pic:cNvPr id=\"0\" name=\"p\"/><pic:cNvPicPr/></pic:nvPicPr>"
                                "<pic:blipFill><a:blip r:embed=\"rIdPic\"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"635000\"/></a:xfrm>"
                                "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:anchor></w:drawing></w:r>";
    QString error;
    std::unique_ptr<WriteDoc> doc = WriteDoc::fromDocx(docxWithHeader(floating), &error);
    QVERIFY2(doc, qPrintable(error));
    QStringList notes;
    const QByteArray rtf = doc->toRtf(&error, &notes);
    QVERIFY2(!rtf.isEmpty(), qPrintable(error));
    QVERIFY2(rtf.contains("\\pngblip"), "the picture is written");
    QVERIFY2(notes.join(QLatin1Char('|')).contains(QStringLiteral("float or sit behind")), qPrintable(notes.join(QLatin1Char('|'))));
}

// Pictures that are large and real are shown whole: a 600 dpi letter page photo (5,100 by 6,600, in color) and a 101-megapixel one (a book cover at 300 dpi), opened through the window.
void WriteTests::bigPicturesThatFitTheLimitsAreShownWhole()
{
    using namespace detail_tst_write;
    struct Size { int w, h; };
    for (const Size s : {Size{5100, 6600}, Size{10000, 10100}}) {
        const QString label = QStringLiteral("%1 by %2").arg(s.w).arg(s.h);
        const QByteArray png = colorPng(s.w, s.h);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("photo.docx"));
        QVERIFY(putFile(path, docxOfPicture(png)));
        const qint64 refused = jp::pictureRefusalsForTest(), bytes = jp::pictureDecodedBytesForTest();
        WriteWindow win;
        QVERIFY2(win.openFile(path), qPrintable(label));
        WriteDoc *doc = win.document();
        QVERIFY(doc);
        QCOMPARE(int(doc->flow().images.size()), 1);
        QVERIFY2(doc->flow().images[0].bytes == png, qPrintable(label + ": the picture is kept as it is"));
        const auto page = doc->pager().materialize(0);
        QVERIFY(page);
        QCOMPARE(int(page->doc->images.size()), 1);
        const QImage shown = page->doc->image(page->doc->images.cbegin().key());
        QVERIFY2(shown.size() == QSize(s.w, s.h), qPrintable(label));
        QCOMPARE(jp::pictureRefusalsForTest() - refused, qint64(0));
        QVERIFY2(jp::pictureDecodedBytesForTest() - bytes >= qint64(s.w) * s.h * 3, qPrintable(label));
    }
}


// The readers that decode the pictures of a file, each held to the limits: the header is judged before a pixel is made. The picture here is a header that claims 648 MB held, which the
// toolkit alone would start to make. Counted: the refusals the shared guard makes, and the bytes it lets be decoded (none).
namespace {

QByteArray theClaim()
{
    static const QByteArray lie = claimingPng(9000);
    return lie;
}

// A document with a picture of 64 pixels after "Before " (position 7), changed by `change`, whose pictures are then all swapped for the claim.
std::unique_ptr<WriteDoc> claimDoc(const std::function<bool(WriteDoc &)> &change)
{
    using namespace detail_tst_write;
    auto doc = textDoc({"Before after"});
    QTextCursor c(doc->story());
    c.setPosition(7);
    if (insertPicture(*doc, c, smallPng(64)) != PictureResult::Ok) return nullptr;
    setPictureCorrections(*doc, 7, 0.1, 0);
    setPictureCorrections(*doc, 7, 0, 0);
    if (!change(*doc)) return nullptr;
    return open(withPicturesSwapped(doc->toDocx(), theClaim()));
}

} // namespace

// The picture chosen as the cover of a book is not decoded.
void WriteTests::aBooksCoverPictureIsJudgedBeforeItIsDecoded()
{
    QVERIFY(jp::pictureHeaderOf(theClaim()).tooBig());
    QVERIFY(qint64(9000) * 9000 < jp::kMaxPicturePixels);   // (past the limit on bytes only, which is what the pictures of a document were held to before)
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("claim.docx"));
    QVERIFY(putFile(path, docxOfPicture(theClaim())));
    WriteWindow win;
    QVERIFY(win.openFile(path));
    const qint64 r = jp::pictureRefusalsForTest(), b = jp::pictureDecodedBytesForTest();
    QVERIFY(win.exportEpub(dir.filePath(QStringLiteral("book.epub")), QStringLiteral("T"), QString(), true));
    QVERIFY2(jp::pictureRefusalsForTest() - r >= 1, "the cover's picture is judged");
    QCOMPARE(jp::pictureDecodedBytesForTest() - b, qint64(0));
}

// A picture bullet is read through the guard: one that claims too much is refused, one that is small is decoded (counted).
void WriteTests::aPictureBulletIsJudgedBeforeItIsDecoded()
{
    auto doc = detail_tst_write::textDoc({"Bullet"});
    const qint64 r = jp::pictureRefusalsForTest(), b = jp::pictureDecodedBytesForTest();
    QCOMPARE(doc->addPictureBullet(theClaim()), -1);
    QCOMPARE(jp::pictureRefusalsForTest() - r, qint64(1));
    QCOMPARE(jp::pictureDecodedBytesForTest() - b, qint64(0));
    QVERIFY(doc->addPictureBullet(smallPng(16)) >= 0);
    QCOMPARE(jp::pictureDecodedBytesForTest() - b, qint64(16 * 16 * 4));   // (what a decode that is let through adds to the count)
}

// A picture read for its transparency, and one put in the text, are read through the guard (counted: one decode each).
void WriteTests::aPictureReadForItsTransparencyOrInsertedIsDecodedThroughTheGuard()
{
    const qint64 d = jp::pictureDecodesForTest();
    QVERIFY(!wrapSeedImage(smallPng(32)).isNull());
    QCOMPARE(jp::pictureDecodesForTest() - d, qint64(1));
    auto doc = detail_tst_write::textDoc({"Before after"});
    QTextCursor c(doc->story());
    c.setPosition(7);
    QCOMPARE(insertPicture(*doc, c, smallPng(48)), PictureResult::Ok);
    QCOMPARE(jp::pictureDecodesForTest() - d, qint64(2));
}

// Remove Cropped Areas on a file whose picture claims too much: the picture is judged and left as it is.
void WriteTests::theCroppedAreasOfAPictureThatClaimsTooMuchAreJudgedFirst()
{
    auto doc = claimDoc([](WriteDoc &d) { return setPictureCrop(d, 7, 0.25, 0.25, 0.25, 0.25); });
    QVERIFY(doc);
    const qint64 r = jp::pictureRefusalsForTest(), b = jp::pictureDecodedBytesForTest();
    keptPictureParts(*doc, jp::PictureKept::CroppedAreas);
    QCOMPARE(removeKeptPictureParts(*doc, jp::PictureKept::CroppedAreas), 0);
    QVERIFY2(jp::pictureRefusalsForTest() - r >= 1, "the cropped picture is judged");
    QCOMPARE(jp::pictureDecodedBytesForTest() - b, qint64(0));
}

// The original kept under a picture effect, on a file whose picture claims too much: judged, not decoded.
void WriteTests::theOriginalUnderAPictureEffectThatClaimsTooMuchIsJudgedFirst()
{
    auto doc = claimDoc([](WriteDoc &d) {
        PictureItem probe;
        probe.setArtistic(int(ArtisticStyle::Blur), 0.3);
        return setPictureFilters(d, 7, blipFilters(probe.blipEffects));
    });
    QVERIFY(doc);
    const qint64 r = jp::pictureRefusalsForTest(), b = jp::pictureDecodedBytesForTest();
    QString key;
    QVERIFY(pictureOriginalAt(*doc, 7, &key).isNull());
    QVERIFY2(jp::pictureRefusalsForTest() - r >= 1, "the original is judged");
    QCOMPARE(jp::pictureDecodedBytesForTest() - b, qint64(0));
}

namespace {

// What another program's clipboard data looks like to the program: a class of the platform's own that offers a PNG.
struct OtherProgramsData : QMimeData {
    QByteArray png;
    QStringList formats() const override { return {QStringLiteral("image/png"), QStringLiteral("application/x-qt-image")}; }
    bool hasFormat(const QString &name) const override { return formats().contains(name); }
    QVariant retrieveData(const QString &name, QMetaType) const override { return name == QLatin1String("image/png") ? QVariant(png) : QVariant(); }
};

} // namespace

// Compress Pictures: a picture whose header claims too much is left as it is, judged and not decoded.
void WriteTests::aPictureThatClaimsTooMuchIsNotMadeSmaller()
{
    const qint64 r = jp::pictureRefusalsForTest(), b = jp::pictureDecodedBytesForTest();
    QByteArray out, format;
    QVERIFY(!compressedPictureFile(theClaim(), 100, 96, QRectF(0, 0, 1, 1), &out, &format));
    QCOMPARE(jp::pictureRefusalsForTest() - r, qint64(1));
    QCOMPARE(jp::pictureDecodedBytesForTest() - b, qint64(0));
}

// A template's picture in the Open box is read through the guard: one that claims too much is not decoded.
void WriteTests::aTemplatesPictureThatClaimsTooMuchIsNotDecoded()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(putFile(dir.filePath(QStringLiteral("claim.png")), theClaim()));
    QVERIFY(putFile(dir.filePath(QStringLiteral("small.png")), smallPng(40)));
    const qint64 r = jp::pictureRefusalsForTest(), b = jp::pictureDecodedBytesForTest();
    QVERIFY(templateThumbnail(dir.filePath(QStringLiteral("claim.dotx"))).isNull());
    QCOMPARE(jp::pictureRefusalsForTest() - r, qint64(1));
    QCOMPARE(jp::pictureDecodedBytesForTest() - b, qint64(0));
    QCOMPARE(templateThumbnail(dir.filePath(QStringLiteral("small.dotx"))).size(), QSize(40, 40));
}

// A picture on the clipboard that another program put there is judged as bytes before it is decoded; a picture of our own, already decoded, is taken as it is.
void WriteTests::aPictureOnTheClipboardIsJudgedBeforeItIsDecoded()
{
    OtherProgramsData theirs;
    theirs.png = theClaim();
    const qint64 r = jp::pictureRefusalsForTest(), b = jp::pictureDecodedBytesForTest();
    QVERIFY(jp::pictureFromMimeWithinLimits(&theirs).isNull());
    QCOMPARE(jp::pictureRefusalsForTest() - r, qint64(1));
    QCOMPARE(jp::pictureDecodedBytesForTest() - b, qint64(0));
    theirs.png = smallPng(24);
    QCOMPARE(jp::pictureFromMimeWithinLimits(&theirs).size(), QSize(24, 24));
    QCOMPARE(jp::pictureDecodedBytesForTest() - b, qint64(24 * 24 * 4));
    QMimeData ours;
    ours.setImageData(QImage(10, 12, QImage::Format_ARGB32));
    QCOMPARE(jp::pictureFromMimeWithinLimits(&ours).size(), QSize(10, 12));
    QCOMPARE(jp::pictureDecodedBytesForTest() - b, qint64(24 * 24 * 4));   // (nothing decoded for it)
    QVERIFY(jp::pictureFromMimeWithinLimits(nullptr).isNull());
}

namespace {

// Another program's data the way the platform hands it over: a PNG, and the toolkit's own decode of it when asked for the picture (counted).
struct ToolkitData : QMimeData {
    QByteArray png;
    QString text;
    mutable int toolkitDecodes = 0;
    QStringList formats() const override
    {
        QStringList out{QStringLiteral("image/png"), QStringLiteral("application/x-qt-image")};
        if (!text.isEmpty()) out << QStringLiteral("text/plain");
        return out;
    }
    bool hasFormat(const QString &name) const override { return formats().contains(name); }
    QVariant retrieveData(const QString &name, QMetaType) const override
    {
        if (name == QLatin1String("image/png")) return png;
        if (name == QLatin1String("text/plain")) return text;
        if (name != QLatin1String("application/x-qt-image")) return QVariant();
        ++toolkitDecodes;
        return QImage::fromData(png);
    }
};

// Puts a ToolkitData on the clipboard (which owns it) and hands back a pointer to read its count by; the test clears the clipboard at its end.
ToolkitData *putOnClipboard(const QByteArray &png, const QString &text)
{
    auto *data = new ToolkitData;
    data->png = png;
    data->text = text;
    QApplication::clipboard()->setMimeData(data);
    return data;
}

} // namespace

// A paste whose clipboard carries text and a picture that is too big: the note kept of the paste (for the Paste Options button) does not decode the picture with the toolkit.
void WriteTests::aPastesNoteOfAClipboardPictureIsJudgedBeforeItIsDecoded()
{
    using namespace detail_tst_write;
    jp::initCore();
    WriteWindow w;
    w.setNotifier([](const QString &, const QString &) {});
    w.show();
    w.setDocument(textDoc({""}), QString());
    ToolkitData *data = putOnClipboard(monoPng(20000), QStringLiteral("words"));
    const qint64 r = jp::pictureRefusalsForTest();
    w.view()->paste();
    QVERIFY(w.document()->story()->toPlainText().startsWith(QStringLiteral("words")));
    QCOMPARE(data->toolkitDecodes, 0);
    QCOMPARE(jp::pictureRefusalsForTest() - r, qint64(1));
    QApplication::clipboard()->clear();
}

// A clipboard picture that is refused is told to the person, whichever way it is pasted.
void WriteTests::aClipboardPictureThatIsRefusedIsToldWhenPasted()
{
    using namespace detail_tst_write;
    jp::initCore();
    WriteWindow w;
    w.setNotifier([](const QString &, const QString &) {});
    w.show();
    w.setDocument(textDoc({""}), QString());
    const QString told = QStringLiteral("The picture on the clipboard is too large to use.");
    QSignalSpy notices(w.view(), &write::PageView::notice);
    ToolkitData *data = putOnClipboard(monoPng(20000), QString());
    w.view()->paste();
    QCOMPARE(notices.size(), 1);
    QCOMPARE(notices.at(0).at(0).toString(), told);
    w.view()->pasteAs(write::PageView::PasteKind::Picture);
    QCOMPARE(notices.size(), 2);
    QCOMPARE(notices.at(1).at(0).toString(), told);
    QCOMPARE(data->toolkitDecodes, 0);
    QCOMPARE(w.document()->flow().images.size(), size_t(0));
    QApplication::clipboard()->clear();
}

namespace {
// What a screenshot is on Windows and macOS: only the toolkit's own picture form, no image/* bytes.
struct PlatformBitmapOnly : QMimeData {
    QImage picture;
    mutable int toolkitDecodes = 0;
    QStringList formats() const override { return {QStringLiteral("application/x-qt-image")}; }
    bool hasFormat(const QString &name) const override { return name == QLatin1String("application/x-qt-image"); }
    QVariant retrieveData(const QString &, QMetaType) const override
    {
        ++toolkitDecodes;
        return picture;
    }
};
} // namespace

// A screenshot as the platform gives it (only the toolkit's picture form) is pasted as a picture; one over the pixel limit is refused and told.
void WriteTests::aPictureThatIsOnlyThePlatformsBitmapIsPasted()
{
    jp::initCore();
    WriteWindow w;
    w.setNotifier([](const QString &, const QString &) {});
    w.show();
    w.setDocument(textDoc({""}), QString());
    QSignalSpy notices(w.view(), &write::PageView::notice);
    auto *shot = new PlatformBitmapOnly;
    shot->picture = QImage(40, 30, QImage::Format_RGB32);
    shot->picture.fill(Qt::red);
    QApplication::clipboard()->setMimeData(shot);
    w.view()->paste();
    QCOMPARE(notices.size(), 0);
    QCOMPARE(w.document()->flow().images.size(), size_t(1));
    const qint64 r = jp::pictureRefusalsForTest();
    auto *over = new PlatformBitmapOnly;
    over->picture = QImage(17000, 17000, QImage::Format_Mono);   // 289 million pixels in 36 MB
    QApplication::clipboard()->setMimeData(over);
    w.view()->paste();
    QCOMPARE(notices.size(), 1);
    QCOMPARE(notices.at(0).at(0).toString(), QStringLiteral("The picture on the clipboard is too large to use."));
    QCOMPARE(jp::pictureRefusalsForTest() - r, qint64(1));
    QCOMPARE(w.document()->flow().images.size(), size_t(1));
    QApplication::clipboard()->clear();
}

namespace {
// A text box with the paste exposed, as a drop or a paste of a picture alone reaches it.
struct OpenTextEdit : jp::ShapeTextEdit {
    void take(const QMimeData *data) { insertFromMimeData(data); }
};
} // namespace

// A text box given another program's data with a picture too big to decode: the toolkit's own decode is not run (a regression guard: the toolkit of this build does not decode it there either).
void WriteTests::aTextBoxPasteJudgesTheClipboardPicture()
{
    jp::initCore();
    OpenTextEdit edit;
    edit.show();
    auto pictures = [&edit] {
        int n = 0;
        for (QTextBlock b = edit.document()->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it) n += it.fragment().charFormat().isImageFormat();
        return n;
    };
    ToolkitData big;
    big.png = monoPng(20000);
    big.text = QStringLiteral("words");
    edit.take(&big);
    QCOMPARE(edit.toPlainText(), QStringLiteral("words"));
    QCOMPARE(big.toolkitDecodes, 0);
    ToolkitData bigAlone;
    bigAlone.png = big.png;
    edit.take(&bigAlone);
    QCOMPARE(bigAlone.toolkitDecodes, 0);
    QCOMPARE(pictures(), 0);   // (a refused picture is not put in)
    ToolkitData small;
    small.png = smallPng(24);
    edit.take(&small);
    QCOMPARE(small.toolkitDecodes, 0);
}

namespace {
// A JPEG that repeats its scans until decoding it would take more work than a picture may (the limit is read from the header and counted from the file, never timed). It is a progressive picture, which
// the toolkit decodes however often its scans repeat, so a door that lets it through would decode it (and the test sees that).
QByteArray scanBombJpeg()
{
    QImage flat(1000, 1000, QImage::Format_RGB32);
    flat.fill(QColor(120, 130, 140));
    QByteArray one;
    QBuffer out(&one);
    out.open(QIODevice::WriteOnly);
    QImageWriter writer(&out, "JPEG");
    writer.setQuality(50);
    writer.setProgressiveScanWrite(true);
    if (!writer.write(flat)) return QByteArray();
    const qsizetype sos = one.indexOf(QByteArray("\xFF\xDA", 2)), eoi = one.lastIndexOf(QByteArray("\xFF\xD9", 2));
    const QByteArray scans = one.mid(sos, eoi - sos);
    const int each = int(scans.count(QByteArray("\xFF\xDA", 2)));
    QByteArray bytes = one.left(sos);
    for (qint64 i = 0; i < jp::kMaxPictureWork / (1000 * 1000) / each + 2; ++i) bytes += scans;
    return bytes + QByteArray("\xFF\xD9", 2);
}
} // namespace

// The doors of JeffWrite for a picture from another program or a file: one with too many scans is not decoded (counted) at the clipboard, the paste, a text box, and Insert Picture.
void WriteTests::aPictureWithTooManyScansIsRefusedAtEveryWriteDoor()
{
    using namespace detail_tst_write;
    jp::initCore();
    const QByteArray slow = scanBombJpeg();
    QVERIFY(!slow.isEmpty());
    const qint64 b = jp::pictureDecodedBytesForTest();
    ToolkitData theirs;
    theirs.png = slow;
    QVERIFY(jp::pictureFromMimeWithinLimits(&theirs).isNull());
    QCOMPARE(theirs.toolkitDecodes, 0);
    WriteWindow w;
    w.setNotifier([](const QString &, const QString &) {});
    w.show();
    w.setDocument(textDoc({""}), QString());
    QSignalSpy notices(w.view(), &write::PageView::notice);
    ToolkitData *data = putOnClipboard(slow, QString());
    w.view()->paste();
    QCOMPARE(notices.size(), 1);
    QCOMPARE(notices.at(0).at(0).toString(), QStringLiteral("The picture on the clipboard is too large to use."));
    QCOMPARE(data->toolkitDecodes, 0);
    QCOMPARE(w.document()->flow().images.size(), size_t(0));
    QApplication::clipboard()->clear();
    OpenTextEdit edit;
    edit.show();
    ToolkitData box;
    box.png = slow;
    edit.take(&box);
    int pictures = 0;
    for (QTextBlock block = edit.document()->begin(); block.isValid(); block = block.next())
        for (auto it = block.begin(); !it.atEnd(); ++it) pictures += it.fragment().charFormat().isImageFormat();
    QCOMPARE(pictures, 0);
    QCOMPARE(box.toolkitDecodes, 0);
    auto doc = textDoc({"Before after"});
    QTextCursor c(doc->story());
    c.setPosition(7);
    QVERIFY(insertPicture(*doc, c, slow) != PictureResult::Ok);
    QCOMPARE(jp::pictureDecodedBytesForTest(), b);   // (nothing was decoded at any door)
}

// The memory a document with such a picture takes to open and lay out is measured in a process of its own (this program, run for this one test): a process's high-water mark
// only grows, so in this one an earlier test that peaked higher would hide it. Decoding the picture takes 392 MB; opening the file takes under 30.
void WriteTests::aHostilePictureOpensWithinTheMemoryBound()
{
#ifndef Q_OS_LINUX
    QSKIP("The peak of the process is read from /proc.");
#else
    using namespace detail_tst_write;
    const QByteArray file = qgetenv("JW_PICTURE_CHILD");
    if (file.isEmpty()) {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("big.docx"));
        QVERIFY(putFile(path, docxOfPicture(grayPng(14000))));
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("JW_PICTURE_CHILD"), path);
        QProcess run;
        run.setProcessEnvironment(env);
        run.start(QCoreApplication::applicationFilePath(), {QStringLiteral("aHostilePictureOpensWithinTheMemoryBound")});
        QVERIFY(run.waitForFinished(600000));
        const QByteArray out = run.readAllStandardOutput();
        QVERIFY2(run.exitStatus() == QProcess::NormalExit && run.exitCode() == 0, out.right(2000).constData());
        const int at = out.indexOf("PICTURE_GROWTH_KB=");
        QVERIFY2(at >= 0, out.right(2000).constData());
        const qint64 growth = out.mid(at + 18).split('\n').value(0).trimmed().toLongLong();
        // (A regression guard only: the page library already bounds the drawing, so this size holds with the new check off; only the "shown as the missing-picture mark" assertion below fails then.)
        if (kMemoryChecked)
            qInfo("The memory bound is not checked in the memory-checker build.");
        else
            QVERIFY2(growth < 30 * 1024, qPrintable(QStringLiteral("opening the picture took %1 KB").arg(growth)));
        QVERIFY2(out.contains("PICTURE_SHOWN_AS_MARK=1"), out.right(2000).constData());
        qInfo("opening the picture took %lld KB", static_cast<long long>(growth));
        return;
    }
    {
        // (Warmed up on a small document, so that what the program sets up once is not counted.)
        WriteWindow warm;
        auto small = open(makeDocxWithPicture("<w:p><w:r><w:t>Warm</w:t></w:r></w:p>"));
        QVERIFY(small);
        QVERIFY(small->pager().materialize(0));
    }
    const qint64 held = [] { QFile r(QStringLiteral("/proc/self/clear_refs")); if (r.open(QIODevice::WriteOnly)) r.write("5"); return statusKb("VmRSS:"); }();
    WriteWindow win;
    QVERIFY(win.openFile(QString::fromLocal8Bit(file)));
    const auto page = win.document()->pager().materialize(0);
    QVERIFY(page);
    for (auto it = page->doc->images.cbegin(); it != page->doc->images.cend(); ++it) QVERIFY(!page->doc->image(it.key()).isNull());   // (drawn: the pictures are decoded)
    printf("PICTURE_GROWTH_KB=%lld\n", static_cast<long long>(statusKb("VmHWM:") - held));
    printf("PICTURE_SHOWN_AS_MARK=%d\n", int(win.document()->flow().images.size() == 1 && win.document()->flow().images[0].bytes == missingPictureMarkPng()));
    fflush(stdout);
#endif
}
