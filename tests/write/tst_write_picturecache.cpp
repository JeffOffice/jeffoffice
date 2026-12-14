// Many big pictures (libs/page's picture cache, used by every app): a document of 200 photos of 4,000 by 3,000 pixels opens without decoding any, shows a page by decoding that page's
// pictures only, and holds no more decoded pixels than the budget while it is scrolled to the end. Counted: decodes and the bytes they made, never time.
#include "tst_write.h"
#include "render/pictureguard.h"
#include "app/pageview.h"

#include <QBuffer>
#include <QImageWriter>
#include <QTemporaryDir>

namespace {

// A photo-like picture of 4,000 by 3,000 pixels (smooth, with a pattern that depends on `seed`), as a JPEG.
QByteArray photoJpeg(int seed)
{
    QImage image(4000, 3000, QImage::Format_RGB32);
    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) line[x] = qRgb((x / 16 + seed * 60) & 255, (y / 12 + seed * 30) & 255, ((x + y) / 24 + seed * 90) & 255);
    }
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    QImageWriter writer(&buffer, "JPEG");
    writer.setQuality(80);
    writer.write(image);
    return bytes;
}

// The same picture with a comment segment after its start, so that its bytes are its own (a document keeps one copy of equal bytes).
QByteArray withComment(const QByteArray &jpeg, int n)
{
    const QByteArray text = "picture " + QByteArray::number(n);
    QByteArray out = jpeg.left(2);
    const quint16 length = quint16(text.size() + 2);
    out.append(char(0xFF)).append(char(0xFE)).append(char(length >> 8)).append(char(length & 255)).append(text);
    return out + jpeg.mid(2);
}

// A picture of `side` by `side` pixels as a JPEG (smooth, the pattern depends on `seed`): over half of the shared budget when `side` is 9,000 (324 MB).
QByteArray squareJpeg(int side, int seed)
{
    QImage image(side, side, QImage::Format_RGB32);
    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) line[x] = qRgb((x / 64 + seed * 70) & 255, (y / 48 + seed * 40) & 255, ((x + y) / 96 + seed * 90) & 255);
    }
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    QImageWriter writer(&buffer, "JPEG");
    writer.setQuality(50);
    writer.write(image);
    return bytes;
}

// The CRC-32 of a PNG chunk.
quint32 pngCrc(const char *data, int size)
{
    quint32 crc = 0xFFFFFFFFu;
    for (int i = 0; i < size; ++i) {
        crc ^= quint8(data[i]);
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

// A cut-short PNG whose header says it is `side` by `side` pixels (a real picture of 64 by 64 with its size changed, and the end of its pixels gone): its header reads, its pixels do not.
QByteArray cutShortPngClaiming(int side)
{
    QImage small(64, 64, QImage::Format_RGB32);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) small.setPixel(x, y, qRgb(x * 4, y * 4, (x + y) * 2));
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    small.save(&buffer, "PNG");
    // (the header chunk starts at byte 8: length, name, then width and height, and its CRC after the 13 bytes of data)
    for (int i = 0; i < 4; ++i) {
        bytes[16 + i] = char(side >> (24 - 8 * i));
        bytes[20 + i] = char(side >> (24 - 8 * i));
    }
    const quint32 crc = pngCrc(bytes.constData() + 12, 17);
    for (int i = 0; i < 4; ++i) bytes[29 + i] = char(crc >> (24 - 8 * i));
    return bytes.left(bytes.size() - 40);
}

// A document of `count` pictures, each 400 by 300 points in a paragraph of its own (two to a page).
QByteArray docxOfPhotos(int count)
{
    using namespace detail_tst_write;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    QByteArray body;
    for (int i = 0; i < count; ++i)
        body += "<w:p><w:r><w:pict " + QByteArray(kVml) + "><v:shape id=\"p" + QByteArray::number(i) + "\" type=\"#_x0000_t75\" style=\"width:400pt;height:300pt\"><v:imagedata r:id=\"rIdP" +
                QByteArray::number(i) + "\"/></v:shape></w:pict></w:r></w:p>";
    office::PackageWriter w;
    w.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    const QByteArray base[4] = {photoJpeg(0), photoJpeg(1), photoJpeg(2), photoJpeg(3)};
    for (int i = 0; i < count; ++i) {
        const QString part = QStringLiteral("/word/media/image%1.jpg").arg(i);
        w.addPart(part, withComment(base[i % 4], i), QStringLiteral("image/jpeg"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdP%1").arg(i), rel + QStringLiteral("image"), part);
    }
    return w.finish();
}

qint64 statusKb(const char *name)
{
    QFile f(QStringLiteral("/proc/self/status"));
    if (!f.open(QIODevice::ReadOnly)) return 0;
    for (const QByteArray &line : f.readAll().split('\n'))
        if (line.startsWith(name)) return line.mid(int(strlen(name))).trimmed().split(' ').value(0).toLongLong();
    return 0;
}

// Empties what the picture caches hold from other tests when it is made and again when it goes (a test that counts decodes starts with none of its bytes held, and leaves none).
struct PictureCachesEmpty {
    PictureCachesEmpty() { clear(); }
    ~PictureCachesEmpty() { clear(); }
    static void clear()
    {
        Document::clearSharedDecodesForTest();
        Renderer::clearScaledCopiesForTest();
    }
};

// Starts the process's peak resident memory (VmHWM) again from what it holds now, so that an earlier test's peak is not this one's (what an earlier test still holds counts in the peak, so the test reads the rise over the size it started at). False where this cannot be done (not Linux).
bool startPeakMemoryAgain()
{
    QFile f(QStringLiteral("/proc/self/clear_refs"));
    return f.open(QIODevice::WriteOnly) && f.write("5") == 1 && f.flush() && statusKb("VmHWM:") > 0;
}

} // namespace

void WriteTests::manyBigPicturesAreDecodedAsNeededAndHeldWithinTheBudget()
{
    PictureCachesEmpty emptyCaches;
    const int count = qEnvironmentVariableIntValue("JW_PHOTOS") > 0 ? qEnvironmentVariableIntValue("JW_PHOTOS") : 200;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("photos.docx"));
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(docxOfPhotos(count));
    }
    const bool peakMeasured = startPeakMemoryAgain();
    // (what the process already holds when this test begins, from the tests that ran before it in the same process, is not this test's: the peak is measured as the rise over it)
    const qint64 residentAtStartKb = statusKb("VmRSS:");
    const qint64 d0 = jp::pictureDecodesForTest();
    WriteWindow win;
    QVERIFY(win.openFile(path));
    WriteDoc *doc = win.document();
    QVERIFY(doc);
    QCOMPARE(int(doc->flow().images.size()), count);
    // Opened: no picture is decoded, and the file's bytes are as found.
    QCOMPARE(jp::pictureDecodesForTest() - d0, qint64(0));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc);
    view.show();
    QCOMPARE(jp::pictureDecodesForTest() - d0, qint64(0));
    // Page 1 shows two pictures: those two are decoded, and no others.
    const QImage first = view.pageImage(0, 816);
    QVERIFY(!first.isNull());
    QCOMPARE(jp::pictureDecodesForTest() - d0, qint64(2));
    // The same page again takes nothing more.
    QCOMPARE(view.pageImage(0, 816), first);
    QCOMPARE(jp::pictureDecodesForTest() - d0, qint64(2));
    // To the end: what is held stays within the budget at every page (200 decodes of 48 MB are 9 GB).
    qint64 most = 0;
    int pages = 1;
    for (int i = 1; i < 1000; ++i) {
        if (view.pageImage(i, 816).isNull()) break;
        pages = i + 1;
        most = std::max(most, Document::sharedDecodeBytesForTest());
    }
    QVERIFY2(pages >= count / 2, qPrintable(QString::number(pages)));
    QVERIFY2(most > 0 && most <= (512LL << 20), qPrintable(QString::number(most)));   // (512 MB, written out: raising the constant does not raise this)
    QCOMPARE(jp::pictureDecodesForTest() - d0, qint64(count));   // (each decoded once on the way)
    // The last page again: its pictures are still held, nothing is decoded for it.
    const qint64 before = jp::pictureDecodesForTest();
    QVERIFY(!view.pageImage(pages - 1, 816).isNull());
    QCOMPARE(jp::pictureDecodesForTest(), before);
    // Back at the first: its pictures were let go and are decoded again, and the page is the same, pixel for pixel.
    QCOMPARE(view.pageImage(0, 816), first);
    QCOMPARE(jp::pictureDecodesForTest() - before, qint64(2));
    // (Where the system tells it, the peak of the whole process since this test began stays far under what the decodes come to: 200 of 48 MB are 9 GB. The counted checks above are the proof on every system.)
    if (peakMeasured) {
        const qint64 riseKb = statusKb("VmHWM:") - residentAtStartKb;
        qInfo("Peak memory rose %lld MB over the %lld MB held at the start", riseKb >> 10, residentAtStartKb >> 10);
        QVERIFY2(riseKb < (3LL << 20), qPrintable(QStringLiteral("the peak rose %1 KB over the %2 KB held at the start").arg(riseKb).arg(residentAtStartKb)));
    }
    else
        qInfo("Peak memory not measured here: this system gives no way to read or restart it.");
}

// A picture that cannot be decoded lets go of nothing that is held and is not tried again: a cut-short PNG whose header claims 100 megapixels (400 MB at four bytes a pixel) must not push
// the pictures held out of the shared decodes, once or at every repaint.
void WriteTests::aFailedBigDecodeLetsGoOfNothingAndIsNotTriedAgain()
{
    PictureCachesEmpty emptyCaches;
    Document doc;
    QStringList held;
    for (int i = 0; i < 4; ++i) held << doc.addImage(withComment(photoJpeg(i), i), QStringLiteral("jpeg"));
    for (const QString &id : held) QVERIFY(!doc.image(id).isNull());
    const qint64 heldBytes = Document::sharedDecodeBytesForTest();
    QVERIFY2(heldBytes >= 4 * 48'000'000LL, qPrintable(QString::number(heldBytes)));
    const QString broken = doc.addImage(cutShortPngClaiming(10000), QStringLiteral("png"));
    QVERIFY(!broken.isEmpty());
    const qint64 d0 = jp::pictureDecodesForTest();
    for (int repaint = 0; repaint < 6; ++repaint) {
        QVERIFY(doc.image(broken).isNull());
        QCOMPARE(Document::sharedDecodeBytesForTest(), heldBytes);
    }
    QCOMPARE(jp::pictureDecodesForTest() - d0, qint64(1));   // (tried once, then known)
    // The pictures that were held are still held: showing them decodes nothing.
    for (const QString &id : held) QVERIFY(!doc.image(id).isNull());
    QCOMPARE(jp::pictureDecodesForTest() - d0, qint64(1));
    QCOMPARE(Document::sharedDecodeBytesForTest(), heldBytes);
}

// Two pictures that cannot be held together (324 MB each, 512 MB for all) drawn in turn: the one held first stays, and the other is the only one decoded again. Ten rounds of both are
// 2 decodes in the first round and one a round after: 11, not the 20 of each letting the other go.
void WriteTests::twoPicturesTooBigToHoldTogetherAreNotLetGoOfByEachOther()
{
    PictureCachesEmpty emptyCaches;
    Document doc;
    const QString a = doc.addImage(squareJpeg(9000, 0), QStringLiteral("jpeg"));
    const QString b = doc.addImage(squareJpeg(9000, 1), QStringLiteral("jpeg"));
    QVERIFY(!a.isEmpty() && !b.isEmpty());
    const qint64 d0 = jp::pictureDecodesForTest();
    for (int round = 0; round < 10; ++round) {
        QVERIFY(!doc.image(a).isNull());
        QVERIFY(!doc.image(b).isNull());
        QVERIFY(Document::sharedDecodeBytesForTest() <= (512LL << 20));
    }
    const qint64 decodes = jp::pictureDecodesForTest() - d0;
    QVERIFY2(decodes >= 2 && decodes <= 11, qPrintable(QString::number(decodes)));
    QVERIFY(Document::sharedDecodeBytesForTest() > 0);
}
