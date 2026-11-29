// JeffWrite's pictures held to the shared limits (libs/base/render/pictureguard.h): a picture a file claims is too big to decode is shown as a picture that cannot be, and the
// file's bytes of it are kept; pictures within the limits are shown whole.
#include "tst_write.h"
#include "render/pictureguard.h"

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
