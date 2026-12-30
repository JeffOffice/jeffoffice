// JeffPub's tests of pictures: linked, online, dropped, and the building blocks.
#include <QtEndian>
#include <QPushButton>
#include "../heldtext.h"
#include "../withdialog.h"
#include "core/svg.h"
#include "render/pdfpage.h"
#include "render/pictureguard.h"
#include "render/diagramdrawing.h"
#include "app/picturecompress.h"
#include "io/importers.h"
#include "office/package.h"
#include "office/theme.h"
#include "../office/diagramsample.h"
#include "app/grayboxes.h"
#include "app/filedialogs.h"
#include "app/printpage.h"
#include <QComboBox>
#include <QPrinter>
#include <QPrintDialog>
#include "render/renderer.h"
#include "pubhelpers.h"
#include "core/pictureinsert.h"
#include "core/version.h"
#include "../isolatesettings.h"

// In the memory-checker build the checker's own bookkeeping inflates a process's peak, so a memory size means nothing there.
#if defined(__SANITIZE_ADDRESS__) || (defined(__has_feature) && __has_feature(address_sanitizer))
#define JP_MEMORY_CHECKED 1
#else
#define JP_MEMORY_CHECKED 0
#endif
#include "io/jpubfile.h"
#include "app/trust.h"
#include "../readonlybarchecks.h"
#ifdef Q_OS_LINUX
#include <sys/xattr.h>
#endif
#include "app/picturetools.h"
#include "core/picturestyles.h"
#include <QBuffer>
#include <QClipboard>
#include <QDataStream>
#include <QImageReader>
#include <QImageWriter>
#include "app/listdialogs.h"
#include <QColorSpace>
#include <QPainter>
#include <QScopeGuard>
#include <QSvgRenderer>
#include <QTemporaryDir>
#include "app/shapestyletools.h"
#include "../shapestylepopup.h"
#include "../gallerytiles.h"
#include "core/presets.h"
#include "app/lossywarning.h"
#include "core/removebg.h"
#include "app/picturetools.h"
#include "core/blipeffects.h"
#include "core/picturefx.h"
#include "app/theme.h"
#include "io/zip.h"
#include "render/renderer.h"
#include <QMessageBox>
#include <QThread>
#include <atomic>
#include <QRandomGenerator>
#include <QHostAddress>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTcpServer>
#include <QTcpSocket>

// A loopback server that stands for "outside", with the control that proves it sees a request made on purpose.
struct Outside {
    QTcpServer server;
    int requests = 0;
    QString base;
    // what each connection sent, first line and headers (at most 20 connections, 2,000 characters each; a connection that sent nothing says so, and still counts)
    QStringList seen;
    int fromControl = 0;   // (what the control request made is in seen before this)
    static void settle()
    {
        for (int i = 0; i < 40; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }
    QString evidence() const
    {
        settle();
        return QStringLiteral("%1 connection(s): ").arg(requests) + seen.mid(fromControl).join(QStringLiteral(" || "));
    }
    void start()
    {
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QObject::connect(&server, &QTcpServer::newConnection, &server, [this] {
            while (QTcpSocket *s = server.nextPendingConnection()) {
                ++requests;
                const int slot = seen.size() < 20 + fromControl ? int(seen.size()) : -1;
                if (slot >= 0) seen.push_back(QStringLiteral("#%1 (no bytes)").arg(slot + 1 - fromControl));
                // (answered once the request has come, and closed when the other side has gone)
                QObject::connect(s, &QTcpSocket::readyRead, s, [this, s, slot] {
                    const QByteArray got = s->readAll();
                    if (slot >= 0 && seen[slot].endsWith(QStringLiteral("(no bytes)")))
                        seen[slot] = QStringLiteral("#%1 ").arg(slot + 1 - fromControl) + QString::fromLatin1(got.left(2000)).replace(QStringLiteral("\r\n"), QStringLiteral(" | "));
                    // (answered, so the client has nothing to send again: a client that sees the connection close without an answer connects once more, and that one arrives late)
                    s->write("HTTP/1.1 200 OK\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                    s->disconnectFromHost();
                });
                QObject::connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            }
        });
        base = QStringLiteral("http://127.0.0.1:%1/").arg(server.serverPort());
        QNetworkAccessManager net;
        net.setProxy(QNetworkProxy::NoProxy);
        QNetworkReply *reply = net.get(QNetworkRequest(QUrl(base + QStringLiteral("control"))));
        QTRY_VERIFY2(requests >= 1, qPrintable(reply->errorString()));
        delete reply;
        settle();
        requests = 0;
        fromControl = int(seen.size());
    }
};

// The pieces of a small flat picture: everything up to its scan, the scan, and its frame header.
struct JpegParts {
    QByteArray head, scan, frame;
    int scans = 0;       // in `scan`
};

// The toolkit's one form for a picture that is another program's: it names the kinds it holds and converts to its own form (counted) when asked for that.
struct OtherProgramsForms : QMimeData {
    QMap<QString, QByteArray> forms;
    mutable int toolkitDecodes = 0;
    QStringList formats() const override { return forms.keys() + QStringList{QStringLiteral("application/x-qt-image")}; }
    bool hasFormat(const QString &name) const override { return formats().contains(name); }
    QVariant retrieveData(const QString &name, QMetaType) const override
    {
        if (name != QLatin1String("application/x-qt-image")) return forms.value(name);
        ++toolkitDecodes;
        QImage big(3000, 3000, QImage::Format_RGB32);
        return big;
    }
};

// What a screenshot is on Windows and macOS: only the toolkit's own picture form (no image/* bytes), and, when `dib` is set, the platform bitmap's raw form as the toolkit names it.
struct PlatformBitmapOnly : QMimeData {
    QImage picture;
    QByteArray dib;
    QString dibName = QStringLiteral("application/x-qt-windows-mime;value=\"CF_DIB\"");
    mutable int toolkitDecodes = 0;
    QStringList formats() const override
    {
        QStringList out{QStringLiteral("application/x-qt-image")};
        if (!dib.isEmpty()) out << dibName;
        return out;
    }
    bool hasFormat(const QString &name) const override { return formats().contains(name); }
    QVariant retrieveData(const QString &name, QMetaType) const override
    {
        if (name == QLatin1String("application/x-qt-image")) {
            ++toolkitDecodes;
            return picture;
        }
        return name == dibName ? QVariant(dib) : QVariant();
    }
};

// A device that says its size is more than it holds (the size of a file the test does not make), and one that can't be read back and forth.
struct StatedSizeBuffer : QBuffer {
    qint64 stated = 0;
    qint64 size() const override { return stated; }
};
struct SequentialBuffer : QBuffer {
    bool isSequential() const override { return true; }
};

class PubPictureTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initPubTestCase(); }
    // (the filters' kept pictures are the program's: each test starts with none, and no job of the one before)
    void init() { jp::resetBlipFiltersForTest(); }

    // A picture dragged onto another swaps with it, as the scratch area's
    // message says (nothing did): the dragged frame goes back, and the two
    // pictures trade frames.
    void pictureDroppedOnPictureSwaps()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        auto picture = [&](const QColor &c, const QRectF &r) {
            QImage img(40, 40, QImage::Format_RGB32);
            img.fill(c);
            QByteArray png;
            QBuffer buf(&png);
            buf.open(QIODevice::WriteOnly);
            img.save(&buf, "PNG");
            auto p = std::make_shared<jp::PictureItem>();
            p->imageId = ed->doc()->addImage(png, "png");
            p->rect = r;
            p->imgRect = QRectF(QPointF(0, 0), r.size());
            ed->addItem(p);
            return p;
        };
        auto red = picture(Qt::red, QRectF(72, 72, 144, 144));
        auto blue = picture(Qt::blue, QRectF(300, 300, 144, 144));
        const QString redImage = red->imageId, blueImage = blue->imageId;
        jp::Canvas *cv = w.canvas();
        QTest::qWait(50);
        const QPoint a = cv->pageToView(red->rect.center()).toPoint(), b = cv->pageToView(blue->rect.center()).toPoint();
        QTest::mousePress(cv->viewport(), Qt::LeftButton, Qt::NoModifier, a);
        for (int k = 1; k <= 4; ++k) {
            const QPoint at = a + (b - a) * k / 4;
            QMouseEvent mv(QEvent::MouseMove, QPointF(at), cv->viewport()->mapToGlobal(QPointF(at)), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(cv->viewport(), &mv);
        }
        QTest::mouseRelease(cv->viewport(), Qt::LeftButton, Qt::NoModifier, b);
        QCOMPARE(red->rect, QRectF(72, 72, 144, 144));   // back where it was
        QCOMPARE(red->imageId, blueImage);
        QCOMPARE(blue->imageId, redImage);
        ed->undo();   // undo makes the objects afresh
        QCOMPARE(static_cast<jp::PictureItem *>(ed->doc()->item(red->id))->imageId, redImage);
    }

    // Compress Pictures: the box asks for a target; a large picture shown small is made smaller, in the picture and in the file saved, and Undo gives it back.
    void compressPicturesMakesALargePictureSmallerInTheSavedFile()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        QImage noise(600, 600, QImage::Format_RGB32);
        QRandomGenerator rng(7);
        for (int y = 0; y < noise.height(); ++y)
            for (int x = 0; x < noise.width(); ++x) noise.setPixel(x, y, rng.generate() | 0xFF000000u);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        noise.save(&buf, "PNG");
        auto pic = std::make_shared<jp::PictureItem>();
        pic->imageId = ed->doc()->addImage(png, "png");
        pic->rect = QRectF(100, 100, 100, 100);
        pic->imgRect = QRectF(0, 0, 100, 100);
        ed->addItem(pic, true);
        const QString original = pic->imageId;
        const qsizetype before = jp::publicationBytes(*ed->doc(), QImage()).size();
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
        w.act(QStringLiteral("pic.compress"))->trigger();
        QVERIFY(boxSeen);
        auto *now = static_cast<jp::PictureItem *>(ed->doc()->item(pic->id));
        QVERIFY(now->imageId != original);
        QVERIFY(ed->doc()->image(now->imageId).width() <= 140);
        const qsizetype after = jp::publicationBytes(*ed->doc(), QImage()).size();
        QVERIFY2(after < before / 4, qPrintable(QStringLiteral("%1 bytes before, %2 after").arg(before).arg(after)));
        ed->undo();
        QCOMPARE(static_cast<jp::PictureItem *>(ed->doc()->item(pic->id))->imageId, original);
    }

    static bool nearColor(const QColor &a, const QColor &b, int tolerance)
    {
        return std::abs(a.red() - b.red()) <= tolerance && std::abs(a.green() - b.green()) <= tolerance && std::abs(a.blue() - b.blue()) <= tolerance;
    }

    // The pictures the Picture Format tab's tests use: a 160 by 80 picture of a colored bar, 80 wide at 100,100 on the page.
    static std::shared_ptr<jp::PictureItem> pictureForStyles(jp::Editor *ed, const QColor &c = Qt::red, int px = 160, int py = 80)
    {
        QImage img(px, py, QImage::Format_RGB32);
        img.fill(c);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        img.save(&buf, "PNG");
        auto pic = std::make_shared<jp::PictureItem>();
        pic->imageId = ed->doc()->addImage(png, "png");
        pic->rect = QRectF(100, 100, 160, 80);
        pic->imgRect = QRectF(0, 0, 160, 80);
        ed->addItem(pic, true);
        return pic;
    }

    // Picture Styles: the gallery offers a score of looks of our own, each with a name and a tile of its own, and a click gives the picture the style's shape, border, and
    // effects as one step of Undo (its size, place, and crop stay). The saved publication reads back with the style.
    void pictureStylesGalleryAppliesAStyleAsOneStepAndTheFileKeepsIt()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto pic = pictureForStyles(ed);
        w.ribbon()->buildAllTabs();
        auto *gallery = w.ribbon()->findChild<jp::Gallery *>(QStringLiteral("pictureStyles"));
        QVERIFY(gallery);
        const QVector<jp::GalleryItem> items = gallery->items();
        QVERIFY(items.size() >= 20 && items.size() <= 28);
        QCOMPARE(items.size(), jp::pictureStyleCount());
        QCOMPARE(items.size(), 26);
        QSet<QString> names;
        QVector<QImage> tiles;
        for (const jp::GalleryItem &item : items) {
            QVERIFY2(!item.tip.isEmpty() && !names.contains(item.tip), qPrintable(item.tip));
            names << item.tip;
            tiles << item.icon.pixmap(QSize(60, 46)).toImage();
            QVERIFY(!tiles.last().isNull());
        }
        // The tiles are drawn with the effects (a picture styled with a shadow has pixels a plain one has not), and no two of them are alike.
        for (int i = 1; i < tiles.size(); ++i) QVERIFY2(tiles[i] != tiles[0], qPrintable(items[i].tip));
        // The effects themselves are drawn in the tiles: a shadow, a glow, and a reflection put pixels outside the picture that the plain tile has not.
        auto covered = [&](const QString &id) {
            const QImage t = items[jp::pictureStyleIndex(id)].icon.pixmap(QSize(60, 46)).toImage().convertToFormat(QImage::Format_ARGB32);
            int n = 0;
            for (int y = 0; y < t.height(); ++y)
                for (int x = 0; x < t.width(); ++x) n += qAlpha(t.pixel(x, y)) > 8;
            return n;
        };
        const int plainCovered = covered(QStringLiteral("plain"));
        for (const char *id : {"hard-shadow", "soft-shadow", "glow", "reflected"})
            QVERIFY2(covered(QString::fromLatin1(id)) > plainCovered + 20, id);
        const int glow = jp::pictureStyleIndex(QStringLiteral("glow")), oval = jp::pictureStyleIndex(QStringLiteral("oval-frame")), bevel = jp::pictureStyleIndex(QStringLiteral("bevel"));
        QVERIFY(glow > 0 && oval > 0 && bevel > 0);
        const QRectF frame = pic->rect;
        const int steps = ed->undoStack()->count();
        gallery->activate(QString::number(oval));
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        auto *now = static_cast<jp::PictureItem *>(ed->doc()->item(pic->id));
        QCOMPARE(now->maskShape, QStringLiteral("ellipse"));
        QVERIFY(!now->stroke.isNone());
        QVERIFY(now->fx.shadow.on);
        QCOMPARE(now->rect, frame);
        // Another style takes the first one's look off; a bevel and a glow are the engine's own.
        gallery->activate(QString::number(bevel));
        now = static_cast<jp::PictureItem *>(ed->doc()->item(pic->id));
        QCOMPARE(now->maskShape, QStringLiteral("rect"));
        QVERIFY(now->stroke.isNone() && !now->fx.shadow.on);
        QVERIFY(now->fx.bevel.type > 0);
        gallery->activate(QString::number(glow));
        QVERIFY(static_cast<jp::PictureItem *>(ed->doc()->item(pic->id))->fx.glow.on);
        ed->undo();
        QVERIFY(static_cast<jp::PictureItem *>(ed->doc()->item(pic->id))->fx.bevel.type > 0);
        gallery->activate(QString::number(oval));
        QString err;
        auto back = jp::publicationFromBytes(jp::publicationBytes(*ed->doc(), QImage()), &err);
        QVERIFY2(back, qPrintable(err));
        const jp::PictureItem *saved = nullptr;
        for (const auto &page : back->pages)
            for (const auto &it : page->items)
                if (it->type() == jp::ItemType::Picture) saved = static_cast<const jp::PictureItem *>(it.get());
        QVERIFY(saved);
        QCOMPARE(saved->maskShape, QStringLiteral("ellipse"));
        QVERIFY(saved->fx.shadow.on);
        QCOMPARE(saved->stroke.width, 5.0);
    }

    // Shape Styles (the gallery the apps share, libs/page/app/shapestyletools.h): a click gives the picked shape the look's fill, outline, and shadow as one step of Undo, drawn on the page,
    // and the saved and reopened publication has it.
    // The tiles of the Shape Styles gallery say what each one is (the kind of look, then the color of the scheme), and every tile is seen on the light and the dark background of a list: a look
    // whose colors are close to the background has a neutral edge.
    void shapeStyleTilesAreNamedAndSeenOnALightAndADarkBackground()
    {
        QSet<QString> names;
        for (int row = 0; row < jp::kShapeStyleRows; ++row)
            for (int slot = 0; slot < jp::kShapeStyleSlots; ++slot) names << jp::shapeStyleName(row, slot);
        QCOMPARE(names.size(), jp::kShapeStyleRows * jp::kShapeStyleSlots);
        QCOMPARE(jp::shapeStyleName(3, 2), QStringLiteral("Outline Only, Accent 2"));
        QCOMPARE(jp::shapeStyleName(2, 0), QStringLiteral("Solid Fill With Shadow, Main"));
        for (const QColor &background : {QColor(Qt::white), QColor(0x20, 0x21, 0x24)})
            for (const jp::ColorScheme &scheme : jp::builtinColorSchemes())
                for (int row = 0; row < jp::kShapeStyleRows; ++row)
                    for (int slot = 0; slot < jp::kShapeStyleSlots; ++slot) {
                        QImage shown(40, 28, QImage::Format_ARGB32_Premultiplied);
                        shown.fill(background);
                        {
                            QPainter p(&shown);
                            p.drawPixmap(0, 0, jp::shapeStylePixmap(row, slot, scheme, QSize(40, 28), background));
                        }
                        int seen = 0;
                        for (int y = 0; y < shown.height(); ++y)
                            for (int x = 0; x < shown.width(); ++x) {
                                const QColor c = shown.pixelColor(x, y);
                                seen += std::hypot(std::hypot(c.red() - background.red(), c.green() - background.green()), c.blue() - background.blue()) >= 45 ? 1 : 0;
                            }
                        QVERIFY2(seen >= 40, qPrintable(QStringLiteral("%1 on %2, scheme %3: %4 pixels seen").arg(jp::shapeStyleName(row, slot), background.name(), scheme.name).arg(seen)));
                    }
    }

    // A change of the document's colors shows in the ribbon's row of styles at once, and on coming back to it from another tab.
    void theRowsOfStylesFollowThePublicationsColors()
    {
        jp::MainWindow w;
        w.resize(1900, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto box = std::make_shared<jp::ShapeItem>();
        box->shape = QStringLiteral("rect");
        box->rect = QRectF(100, 100, 200, 120);
        ed->addItem(box, true);
        const QString id = box->id;
        ed->select(id);
        w.ribbon()->buildAllTabs();
        w.refreshForTest();
        const QString wrong = gallerytiles::follows(
            w.ribbon(), w.ribbon()->findChild<jp::Gallery *>(QStringLiteral("shapeStyles")),
            [&] {
                ed->change(QStringLiteral("Color Scheme"), [&] { ed->doc()->colors = jp::builtinColorSchemes().at(5); });
                ed->select(id);
            },
            [&] {
                ed->undoStack()->undo();
                ed->select(id);
            });
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
    }

    void shapeStylesGalleryChangesTheDrawnShapeAsOneStepAndTheFileKeepsIt()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto box = std::make_shared<jp::ShapeItem>();
        box->shape = QStringLiteral("rect");
        box->rect = QRectF(100, 100, 200, 120);
        box->fill = jp::Fill::solid(jp::ColorRef::rgb(Qt::white));
        box->stroke = jp::Stroke::none();
        ed->addItem(box, true);
        const QString id = box->id;
        ed->select(id);
        w.ribbon()->buildAllTabs();
        auto *gallery = w.ribbon()->findChild<jp::Gallery *>(QStringLiteral("shapeStyles"));
        QVERIFY(gallery);
        QCOMPARE(gallery->items().size(), jp::kShapeStyleRows * jp::kShapeStyleSlots);
        for (const jp::GalleryItem &item : gallery->items()) QVERIFY2(!item.tip.isEmpty() && !item.icon.isNull(), qPrintable(item.id));
        auto draw = [&](jp::Document &d) {
            jp::PaintContext ctx;
            ctx.doc = &d;
            ctx.opt.output = true;
            return jp::Renderer::renderToImage(ctx, 0, 1.0).convertToFormat(QImage::Format_RGB32);
        };
        const QImage before = draw(*ed->doc());
        const QColor white(Qt::white);
        QCOMPARE(QColor(before.pixel(200, 160)), white);
        const int steps = ed->undoStack()->count();
        // Row 1, the second color: the fill is the color of the scheme itself.
        gallery->activate(QStringLiteral("1.1"));
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        const QImage solid = draw(*ed->doc());
        QCOMPARE(QColor(solid.pixel(200, 160)), jp::ColorRef::scheme(1).resolve(ed->doc()->colors).toRgb());
        QVERIFY(solid != before);
        // Row 2 has a shadow (the look's color, offset down and to the right): in the bands just outside the right and bottom edges the page is that color, as dark as the look makes it at
        // most (and no darker), and further out it is blank again.
        gallery->activate(QStringLiteral("2.1"));
        const QImage shadowed = draw(*ed->doc());
        const jp::ShapeStyleEdit shadowLook = jp::shapeStyleEdit(2, 1, jp::StyledItem::Shape);
        QVERIFY(shadowLook.shadow);
        const QColor shadowColor = shadowLook.shadowValue.color.resolve(ed->doc()->colors);
        const double darkest = 255 - (255 - shadowColor.red()) * (1 - shadowLook.shadowValue.transparency);
        for (const QPoint &at : {QPoint(302, 215), QPoint(200, 222)}) {
            const QColor c = QColor(shadowed.pixel(at.x(), at.y()));
            QVERIFY2(c.red() >= darkest - 6 && c.red() < 250, qPrintable(c.name()));
            QVERIFY2(std::abs(c.red() - c.green()) <= 6 && std::abs(c.green() - c.blue()) <= 6, qPrintable(c.name()));   // (black's shadow is gray)
            QVERIFY(QColor(solid.pixel(at.x(), at.y())) == white);
        }
        QVERIFY(QColor(shadowed.pixel(330, 215)) == white);
        QVERIFY(nearColor(QColor(shadowed.pixel(200, 160)), shadowLook.fillValue.color.resolve(ed->doc()->colors), 6));
        // The gradient row: the top of the shape has the look's first color and the bottom its second.
        gallery->activate(QStringLiteral("4.2"));
        const QImage graded = draw(*ed->doc());
        const jp::Fill gradient = jp::shapeStyleEdit(4, 2, jp::StyledItem::Shape).fillValue;
        QVERIFY(nearColor(QColor(graded.pixel(200, 103)), gradient.color.resolve(ed->doc()->colors), 14));
        QVERIFY(nearColor(QColor(graded.pixel(200, 217)), gradient.color2.resolve(ed->doc()->colors), 14));
        gallery->activate(QStringLiteral("2.1"));
        // Undo takes the last look off, one step each.
        ed->undo();
        QCOMPARE(draw(*ed->doc()), graded);
        ed->undo();
        QCOMPARE(draw(*ed->doc()), shadowed);
        // Saved through the window and opened in another.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("styled.jpub"));
        QVERIFY(w.saveTo(path));
        jp::MainWindow back;
        QVERIFY(back.openFile(path));
        QCOMPARE(draw(*back.editor()->doc()), shadowed);
        // "Show all": six columns, six whole rows, nothing cut off (and a picture of it, for looking at, when the folder is named; the window theme is set only then).
        const QString shots = qEnvironmentVariable("JO_SHAPESTYLES_SHOTS");
        if (!shots.isEmpty()) {
            jp::applyUiTheme(1);
            QDir().mkpath(shots);
        }
        shapestylepopup::checkShowAll(gallery, shots.isEmpty() ? QString() : shots + QStringLiteral("/jeffpub-shape-styles-gallery.png"));
        if (!shots.isEmpty()) {   // (and in the dark look)
            jp::applyUiTheme(2);
            shapestylepopup::checkShowAll(gallery, shots + QStringLiteral("/jeffpub-shape-styles-gallery-dark.png"));
            jp::applyUiTheme(1);
        }
        if (!shots.isEmpty()) {
            w.resize(1500, 800);
            w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Shape Format")));
            w.grab().save(shots + QStringLiteral("/jeffpub-shape-format-tab.png"));
        }
    }

    // What a look may change: a shape keeps its dash and, when the look has none, its shadow; a line in the pick takes only the look's color and stays seen, with its arrowhead, dash, and weight; a
    // picture, and anything else that is no shape, is left as it was; and all of it is one step of Undo.
    void aLookKeepsDashAndShadowColorsALineAndLeavesAPictureAlone()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto box = std::make_shared<jp::ShapeItem>();
        box->shape = QStringLiteral("rect");
        box->rect = QRectF(100, 300, 240, 100);
        box->fill = jp::Fill::none();
        box->stroke = jp::Stroke::line(jp::ColorRef::rgb(QColor(200, 0, 0)), 4.5);
        box->stroke.dash = jp::Stroke::DashLine;
        box->stroke.cap = Qt::RoundCap;
        box->stroke.startArrow = jp::Arrow::Triangle;
        box->fx.shadow.on = true;
        ed->addItem(box, true);
        auto line = std::make_shared<jp::LineItem>();
        line->p1 = QPointF(100, 500);
        line->p2 = QPointF(300, 500);
        line->stroke = jp::Stroke::line(jp::ColorRef::rgb(QColor(0, 0, 255)), 4);
        line->stroke.dash = jp::Stroke::DashLine;
        line->stroke.endArrow = jp::Arrow::Triangle;
        line->syncRect();
        ed->addItem(line, true);
        auto pic = pictureForStyles(ed, QColor(200, 30, 30));
        pic->rect = QRectF(400, 100, 160, 80);
        pic->stroke = jp::Stroke::line(jp::ColorRef::rgb(QColor(0, 120, 0)), 3);
        const QJsonObject pictureBefore = pic->toJson();
        ed->select(QStringList{box->id, line->id, pic->id});
        w.ribbon()->buildAllTabs();
        auto *gallery = w.ribbon()->findChild<jp::Gallery *>(QStringLiteral("shapeStyles"));
        QVERIFY(gallery);
        auto draw = [&] {
            jp::PaintContext ctx;
            ctx.doc = ed->doc();
            ctx.opt.output = true;
            return jp::Renderer::renderToImage(ctx, 0, 1.0).convertToFormat(QImage::Format_RGB32);
        };
        const QImage before = draw();
        const int steps = ed->undoStack()->count();
        const ColorScheme &colors = ed->doc()->colors;
        gallery->activate(QStringLiteral("3.2"));   // an outline look: no shadow of its own
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        const QImage styled = draw();
        auto boxNow = static_cast<jp::ShapeItem *>(ed->doc()->item(box->id));
        QCOMPARE(int(boxNow->stroke.dash), int(jp::Stroke::DashLine));
        QCOMPARE(int(boxNow->stroke.cap), int(Qt::RoundCap));
        QCOMPARE(int(boxNow->stroke.startArrow), int(jp::Arrow::Triangle));
        QVERIFY(boxNow->fx.shadow.on);
        const QColor outline = jp::shapeStyleEdit(3, 2, jp::StyledItem::Shape).outlineColor.resolve(colors);
        int inked = 0, blank = 0;
        for (int x = 110; x < 330; ++x) {
            inked += nearColor(QColor(styled.pixel(x, 300)), outline, 14);
            blank += !nearColor(QColor(styled.pixel(x, 300)), outline, 40);
        }
        QVERIFY2(inked > 20 && blank > 20, qPrintable(QStringLiteral("%1 inked, %2 blank").arg(inked).arg(blank)));   // (a dashed outline: both show)
        QVERIFY(!nearColor(QColor(styled.pixel(200, 403)), Qt::white, 8));   // (the shadow it had, below its bottom edge)
        QVERIFY(nearColor(QColor(before.pixel(200, 420)), Qt::white, 3));
        // The line: the look's color, its own weight (the band across it is 4 high, not the look's 1), dash, and arrowhead.
        auto lineNow = static_cast<jp::LineItem *>(ed->doc()->item(line->id));
        QCOMPARE(lineNow->stroke.width, 4.0);
        QCOMPARE(int(lineNow->stroke.dash), int(jp::Stroke::DashLine));
        QCOMPARE(int(lineNow->stroke.endArrow), int(jp::Arrow::Triangle));
        const QColor lineColor = jp::shapeStyleEdit(3, 2, jp::StyledItem::Line).outlineColor.resolve(colors);
        int band = 0;
        for (int y = 495; y < 506; ++y) band += nearColor(QColor(styled.pixel(110, y)), lineColor, 12);
        QVERIFY2(band >= 3, qPrintable(QString::number(band)));
        // The picture is as it was, drawn and kept.
        QCOMPARE(static_cast<jp::PictureItem *>(ed->doc()->item(pic->id))->toJson(), pictureBefore);
        QCOMPARE(styled.copy(400, 100, 160, 80), before.copy(400, 100, 160, 80));
        // A look with no outline (row 2) never takes the line's outline away.
        gallery->activate(QStringLiteral("2.2"));
        const QImage shadowed = draw();
        lineNow = static_cast<jp::LineItem *>(ed->doc()->item(line->id));
        QVERIFY(!lineNow->stroke.isNone());
        const QColor lineColor2 = jp::shapeStyleEdit(2, 2, jp::StyledItem::Line).outlineColor.resolve(colors);
        band = 0;
        for (int y = 495; y < 506; ++y) band += nearColor(QColor(shadowed.pixel(110, y)), lineColor2, 12);
        QVERIFY2(band >= 3, qPrintable(QString::number(band)));
        QCOMPARE(static_cast<jp::PictureItem *>(ed->doc()->item(pic->id))->toJson(), pictureBefore);
        // All the picked shapes took each look in one step: Undo takes the second off, then the first.
        ed->undo();
        QCOMPARE(draw(), styled);
        ed->undo();
        QCOMPARE(draw(), before);
        QCOMPARE(ed->undoStack()->count(), steps + 2);
        // The transparency of an outline stays: half of the look's color over the page's white.
        auto faint = std::make_shared<jp::ShapeItem>();
        faint->shape = QStringLiteral("rect");
        faint->rect = QRectF(400, 300, 100, 100);
        faint->fill = jp::Fill::none();
        faint->stroke = jp::Stroke::line(jp::ColorRef::rgb(QColor(200, 0, 0)), 4);
        faint->stroke.transparency = 0.5;
        ed->addItem(faint, true);
        ed->select(faint->id);
        gallery->activate(QStringLiteral("3.2"));
        QCOMPARE(static_cast<jp::ShapeItem *>(ed->doc()->item(faint->id))->stroke.transparency, 0.5);
        const QColor full = jp::ColorRef::scheme(2).resolve(colors);
        const QColor half((full.red() + 255) / 2, (full.green() + 255) / 2, (full.blue() + 255) / 2);
        QVERIFY(nearColor(QColor(draw().pixel(400, 350)), half, 12));
    }

    // Picture Border and Picture Effects: the menus the Picture Format tab opens set the border's color, weight, and dashes, and a bevel, a turn in space, and the rest, each one step.
    void pictureBorderAndEffectsMenusSetTheLook()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto pic = pictureForStyles(ed);
        QMenu effects;
        jp::fillPictureEffectsMenu(&effects, ed);
        QStringList titles;
        for (QAction *a : effects.actions())
            if (a->menu()) titles << a->text();
        QCOMPARE(titles, (QStringList{QStringLiteral("Shadow"), QStringLiteral("Reflection"), QStringLiteral("Glow"), QStringLiteral("Soft Edges"), QStringLiteral("Bevel"), QStringLiteral("3-D Rotation")}));
        auto pick = [&](const QString &menu, const QString &entry) {
            for (QAction *a : effects.actions())
                if (a->menu() && a->text() == menu)
                    for (QAction *e : a->menu()->actions())
                        if (e->text() == entry) {
                            e->trigger();
                            return true;
                        }
            return false;
        };
        auto picture = [&] { return static_cast<jp::PictureItem *>(ed->doc()->item(pic->id)); };
        const int steps = ed->undoStack()->count();
        QVERIFY(pick(QStringLiteral("Bevel"), QStringLiteral("Soft Round")));
        QCOMPARE(picture()->fx.bevel.type, 5);
        QVERIFY(pick(QStringLiteral("3-D Rotation"), QStringLiteral("Perspective Left")));
        QVERIFY(picture()->fx.rot3d.y != 0);
        QVERIFY(pick(QStringLiteral("Shadow"), QStringLiteral("Offset Bottom")));
        QVERIFY(picture()->fx.shadow.on);
        QVERIFY(pick(QStringLiteral("Reflection"), QStringLiteral("Half Reflection")));
        QVERIFY(pick(QStringLiteral("Glow"), QStringLiteral("10 Point Glow")));
        QVERIFY(pick(QStringLiteral("Soft Edges"), QStringLiteral("5 Point")));
        QCOMPARE(picture()->fx.softEdge, 5.0);
        QCOMPARE(ed->undoStack()->count(), steps + 6);
        QVERIFY(pick(QStringLiteral("Bevel"), QStringLiteral("No Bevel")));
        QCOMPARE(picture()->fx.bevel.type, 0);
        ed->undo();
        QCOMPARE(picture()->fx.bevel.type, 5);
        // The border: a weight and a dash on a picture that has none give it a line.
        QMenu border;
        jp::fillPictureBorderMenu(&border, ed, &w);
        QMenu *weight = nullptr, *dashes = nullptr;
        for (QAction *a : border.actions())
            if (a->menu() && a->text() == QStringLiteral("Weight")) weight = a->menu();
            else if (a->menu() && a->text() == QStringLiteral("Dashes")) dashes = a->menu();
        QVERIFY(weight && dashes);
        QVERIFY(picture()->stroke.isNone());
        for (QAction *a : weight->actions())
            if (a->text() == QStringLiteral("4.5 pt")) a->trigger();
        QCOMPARE(picture()->stroke.width, 4.5);
        QVERIFY(!picture()->stroke.isNone());
        for (QAction *a : dashes->actions())
            if (a->text() == jp::dashName(jp::Stroke::DashLine)) a->trigger();
        QCOMPARE(int(picture()->stroke.dash), int(jp::Stroke::DashLine));
    }

    // The border menu's More Outline Colors… opens the colors window at the border color of the picture selected (black when it has none).
    void theBorderMenuOpensMoreColorsAtTheBordersColor()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto pic = pictureForStyles(ed, Qt::red, 160, 80);
        ed->select(QStringList{pic->id});
        auto hexOf = [&]() {
            QMenu border;
            jp::fillPictureBorderMenu(&border, ed, &w);
            QString hex;
            for (QAction *a : border.actions())
                if (a->text() == QStringLiteral("More Outline Colors…"))
                    withDialog([a] { a->trigger(); }, QString(), [&hex](QDialog *dlg) {
                        for (auto *l : dlg->findChildren<QLineEdit *>())
                            if (l->maxLength() == 7) hex = l->text();
                    }, false);
            return hex.toUpper();
        };
        QCOMPARE(hexOf(), QStringLiteral("#000000"));   // (no border yet)
        ed->doc()->item(pic->id)->stroke = jp::Stroke::line(jp::ColorRef::rgb(QColor(10, 120, 200)), 2);
        QCOMPARE(hexOf(), QStringLiteral("#0A78C8"));
    }

    // Change Picture keeps the frame, the crop of a picture of the same proportions, and the formatting; Reset Picture takes the formatting and the crop off; Reset Picture & Size
    // also gives the picture the size it has in its file. Each is one step.
    void changePictureKeepsTheLookAndResetPictureTakesItOff()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto pic = pictureForStyles(ed, Qt::red, 160, 80);
        auto picture = [&] { return static_cast<jp::PictureItem *>(ed->doc()->item(pic->id)); };
        ed->beginChange(QStringLiteral("Dress"));
        pic->maskShape = QStringLiteral("roundRect");
        pic->stroke = jp::Stroke::line(jp::ColorRef::rgb(Qt::blue), 3);
        pic->fx.shadow.on = true;
        pic->fx.bevel.type = 2;
        pic->brightness = 20;
        pic->imgRect = QRectF(-10, -5, 180, 90);   // cropped by 10 and 5 points on the left and top
        ed->endChange();
        const QRectF frame = pic->rect;
        const QString oldImage = pic->imageId;
        // The same proportions: the picture is put in, and everything else stays.
        QImage same(320, 160, QImage::Format_RGB32);
        same.fill(Qt::green);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        same.save(&buf, "PNG");
        const QString newImage = ed->doc()->addImage(png, "png");
        int steps = ed->undoStack()->index();
        QVERIFY(jp::changePictureTo(ed, pic->id, newImage));
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        QCOMPARE(picture()->imageId, newImage);
        QCOMPARE(picture()->rect, frame);
        QCOMPARE(picture()->imgRect, QRectF(-10, -5, 180, 90));
        QCOMPARE(picture()->maskShape, QStringLiteral("roundRect"));
        QCOMPARE(picture()->stroke.width, 3.0);
        QVERIFY(picture()->fx.shadow.on && picture()->fx.bevel.type == 2 && picture()->brightness == 20);
        ed->undo();
        QCOMPARE(picture()->imageId, oldImage);
        // Other proportions: the frame stays and the picture fills it.
        QImage square(100, 100, QImage::Format_RGB32);
        square.fill(Qt::yellow);
        png.clear();
        QBuffer buf2(&png);
        buf2.open(QIODevice::WriteOnly);
        square.save(&buf2, "PNG");
        QVERIFY(jp::changePictureTo(ed, pic->id, ed->doc()->addImage(png, "png")));
        QCOMPARE(picture()->rect, frame);
        QVERIFY(picture()->imgRect.width() >= frame.width() - 0.01 && picture()->imgRect.height() >= frame.height() - 0.01);
        QVERIFY(picture()->fx.shadow.on && picture()->maskShape == QStringLiteral("roundRect"));
        ed->undo();
        // Reset Picture: the look and the crop go; the picture is all there is in the frame, around the same middle.
        steps = ed->undoStack()->index();
        ed->select(pic->id);
        QTRY_VERIFY(w.act(QStringLiteral("pic.reset"))->isEnabled());
        w.act(QStringLiteral("pic.reset"))->trigger();
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        QCOMPARE(picture()->maskShape, QStringLiteral("rect"));
        QVERIFY(picture()->stroke.isNone() && !picture()->fx.any() && picture()->brightness == 0);
        QCOMPARE(picture()->imgRect, QRectF(QPointF(0, 0), picture()->rect.size()));
        QCOMPARE(picture()->rect.center(), QPointF(frame.center().x() + 0, frame.center().y() + 0));
        ed->undo();
        QVERIFY(picture()->fx.shadow.on);
        // Reset Picture & Size: the size the picture has in its file (96 pixels to the inch): 160 by 80 pixels is 120 by 60 points.
        QTRY_VERIFY(w.act(QStringLiteral("pic.resetSize"))->isEnabled());
        w.act(QStringLiteral("pic.resetSize"))->trigger();
        QCOMPARE(picture()->rect.size(), QSizeF(120, 60));
        QCOMPARE(picture()->rect.center(), frame.center());
        QVERIFY(!picture()->fx.any());
    }

    // ---- Remove Background, as in JeffDeck: the same button, tab, and names ----
    static QByteArray discPng()
    {
        QImage im(240, 200, QImage::Format_ARGB32);
        im.fill(Qt::white);
        QPainter p(&im);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::red);
        p.drawEllipse(QPointF(120, 100), 60, 60);
        p.end();
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        im.save(&buf, "PNG");
        return png;
    }
    static jp::PictureItem *thePicture(jp::Editor *ed)
    {
        for (const auto &it : ed->doc()->pages[0]->items)
            if (it->type() == jp::ItemType::Picture) return static_cast<jp::PictureItem *>(it.get());
        return nullptr;
    }
    void removeBackgroundHasItsTabAndWorksInOneStep()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto p = std::make_shared<jp::PictureItem>();
        p->imageId = ed->doc()->addImage(discPng(), "png");
        p->rect = QRectF(100, 100, 240, 200);
        p->imgRect = QRectF(QPointF(0, 0), p->rect.size());
        ed->addItem(p);
        ed->select(p->id);
        QCOMPARE(w.act(QStringLiteral("pic.removeBackground"))->text(), QStringLiteral("Remove Background"));
        QCOMPARE(w.act(QStringLiteral("pic.markKeep"))->text(), QStringLiteral("Mark Areas to Keep"));
        QCOMPARE(w.act(QStringLiteral("pic.markRemove"))->text(), QStringLiteral("Mark Areas to Remove"));
        QCOMPARE(w.act(QStringLiteral("pic.discardRemoval"))->text(), QStringLiteral("Discard All Changes"));
        QCOMPARE(w.act(QStringLiteral("pic.keepRemoval"))->text(), QStringLiteral("Keep Changes"));
        const int steps = ed->undoStack()->index();
        w.act(QStringLiteral("pic.removeBackground"))->trigger();
        QCOMPARE(ed->removeBgItem, p->id);
        QTRY_VERIFY(!ed->removeBackgroundBusy());
        QVERIFY(thePicture(ed)->removal.isValid());
        QVERIFY(w.ribbon()->tab(QStringLiteral("Background Removal")));
        QCOMPARE(w.ribbon()->current(), w.ribbon()->tab(QStringLiteral("Background Removal")));   // the tab opens
        w.act(QStringLiteral("pic.markRemove"))->trigger();
        QVERIFY(w.act(QStringLiteral("pic.markRemove"))->isChecked());
        w.act(QStringLiteral("pic.keepRemoval"))->trigger();
        QVERIFY(ed->removeBgItem.isEmpty());
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        QVERIFY(w.ribbon()->current() != w.ribbon()->tab(QStringLiteral("Background Removal")));   // and goes when the mode ends
        QVERIFY(thePicture(ed)->removal.isValid());
        // Esc takes a session back.
        w.act(QStringLiteral("pic.removeBackground"))->trigger();
        QTRY_VERIFY(!ed->removeBackgroundBusy());
        w.act(QStringLiteral("pic.discardRemoval"))->trigger();
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        // Reset Picture brings the whole picture back.
        ed->select(p->id);
        w.act(QStringLiteral("pic.reset"))->trigger();
        QVERIFY(!thePicture(ed)->removal.isValid());
    }
    // ---- the fixes of the review (Nov 24), as in JeffDeck ----
    static jp::PictureItem *addDisc(jp::MainWindow &w)
    {
        jp::Editor *ed = w.editor();
        auto p = std::make_shared<jp::PictureItem>();
        p->imageId = ed->doc()->addImage(discPng(), "png");
        p->rect = QRectF(100, 100, 240, 200);
        p->imgRect = QRectF(QPointF(0, 0), p->rect.size());
        ed->addItem(p);
        ed->select(p->id);
        return thePicture(ed);
    }
    static int pinkOf(const QImage &im)
    {
        int n = 0;
        for (int y = 0; y < im.height(); ++y)
            for (int x = 0; x < im.width(); ++x) {
                const QColor c = im.pixelColor(x, y);
                n += c.red() > 200 && c.green() < 150 && c.blue() > 150 && c.blue() > c.green() + 40;
            }
        return n;
    }
    static void realStroke(jp::MainWindow &w, const QPointF &from, const QPointF &to)
    {
        QWidget *view = w.canvas()->viewport();
        const QPoint a = w.canvas()->pageToView(from).toPoint(), b = w.canvas()->pageToView(to).toPoint();
        QTest::mousePress(view, Qt::LeftButton, Qt::NoModifier, a);
        for (int s = 1; s <= 4; ++s) {
            const QPoint cur = a + (b - a) * s / 4;
            QMouseEvent move(QEvent::MouseMove, QPointF(cur), view->mapToGlobal(QPointF(cur)), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(view, &move);
        }
        QTest::mouseRelease(view, Qt::LeftButton, Qt::NoModifier, b);
    }
    void removeBackgroundStrokesKeysAndClicksEndTheModeCleanlyInPub()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        addDisc(w);
        const int steps = ed->undoStack()->index();
        w.act(QStringLiteral("pic.removeBackground"))->trigger();
        QTRY_VERIFY(!ed->removeBackgroundBusy());
        w.act(QStringLiteral("pic.markKeep"))->trigger();
        realStroke(w, QPointF(200, 200), QPointF(230, 200));
        QTRY_VERIFY(!ed->removeBackgroundBusy());
        w.act(QStringLiteral("pic.markRemove"))->trigger();
        realStroke(w, QPointF(110, 110), QPointF(135, 110));
        QTRY_VERIFY(!ed->removeBackgroundBusy());
        QCOMPARE(thePicture(ed)->removal.marks.size(), 2);
        QVERIFY(thePicture(ed)->removal.marks[0].keep);
        QVERIFY(!thePicture(ed)->removal.marks[1].keep);
        QCOMPARE(QGuiApplication::mouseButtons(), Qt::NoButton);
        // Change Picture is dimmed while the mode is open.
        QTRY_VERIFY(!w.act(QStringLiteral("pic.change"))->isEnabled());
        QTest::keyClick(w.canvas(), Qt::Key_Escape);
        QVERIFY(ed->removeBgItem.isEmpty());
        QVERIFY(!thePicture(ed)->removal.isValid());
        QCOMPARE(ed->undoStack()->index(), steps);
        ed->select(thePicture(ed)->id);
        w.act(QStringLiteral("pic.removeBackground"))->trigger();
        QTRY_VERIFY(!ed->removeBackgroundBusy());
        realStroke(w, QPointF(200, 200), QPointF(230, 200));
        QTRY_VERIFY(!ed->removeBackgroundBusy());
        QTest::keyClick(w.canvas(), Qt::Key_Return);
        QVERIFY(ed->removeBgItem.isEmpty());
        QVERIFY(thePicture(ed)->removal.isValid());
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        // A click outside keeps it too.
        ed->undo();
        ed->select(thePicture(ed)->id);
        w.act(QStringLiteral("pic.removeBackground"))->trigger();
        QTRY_VERIFY(!ed->removeBackgroundBusy());
        realStroke(w, QPointF(200, 200), QPointF(230, 200));
        QTRY_VERIFY(!ed->removeBackgroundBusy());
        QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, w.canvas()->pageToView(QPointF(450, 600)).toPoint());
        QVERIFY(ed->removeBgItem.isEmpty());
        QVERIFY(thePicture(ed)->removal.isValid());
        QCOMPARE(QGuiApplication::mouseButtons(), Qt::NoButton);
    }
    void removeBackgroundEndsWhenThePageChangesThePictureIsDeletedOrTheFileIsSavedInPub()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        addDisc(w);
        ed->insertPages(0, 1, false, false);
        ed->setCurrentPage(0);
        ed->select(thePicture(ed)->id);
        int steps = ed->undoStack()->index();
        w.act(QStringLiteral("pic.removeBackground"))->trigger();
        QTRY_VERIFY(!ed->removeBackgroundBusy());
        ed->setCurrentPage(1);
        QVERIFY(ed->removeBgItem.isEmpty());
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        ed->setCurrentPage(0);
        QVERIFY(thePicture(ed)->removal.isValid());
        // A delete is a step of its own.
        const QString id = thePicture(ed)->id;
        ed->undo();
        ed->select(id);
        steps = ed->undoStack()->index();
        w.act(QStringLiteral("pic.removeBackground"))->trigger();
        QTRY_VERIFY(!ed->removeBackgroundBusy());
        ed->deleteItems({id});
        QVERIFY(ed->removeBgItem.isEmpty());
        QCOMPARE(ed->undoStack()->index(), steps + 2);
        ed->undo();
        QVERIFY(ed->doc()->item(id));
        QVERIFY(thePicture(ed)->removal.isValid());
        // A save ends the mode, and nothing it writes or draws has the tint.
        ed->select(id);
        w.act(QStringLiteral("pic.removeBackground"))->trigger();
        QTRY_VERIFY(!ed->removeBackgroundBusy());
        QCoreApplication::processEvents();
        QVERIFY(pinkOf(w.canvas()->viewport()->grab().toImage()) > 500);   // (the window shows it)
        jp::PaintContext ctx;
        ctx.doc = ed->doc();
        ctx.cache = &ed->cache();
        ctx.opt = ed->renderOptions();
        QCOMPARE(pinkOf(jp::Renderer::renderToImage(ctx, 0, 1.0)), 0);
        ctx.opt.output = true;
        QCOMPARE(pinkOf(jp::Renderer::renderToImage(ctx, 0, 1.0)), 0);
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("a.jpub"))));
        QVERIFY(ed->removeBgItem.isEmpty());
        QVERIFY(thePicture(ed)->removal.isValid());
        jp::MainWindow v;
        QVERIFY(v.openFile(dir.filePath(QStringLiteral("a.jpub"))));
        QVERIFY(thePicture(v.editor())->removal.isValid());
        QVERIFY(v.editor()->removeBgItem.isEmpty());
    }
    void removeBackgroundWorkIsDroppedWhenThePictureIsChangedOrResetInPub()
    {
        struct Hold {
            std::atomic<int> held{0}, byCancel{0}, byBound{0};
        } hold;
        jp::Editor::removeBgWorkerHook = [&hold](const std::atomic<bool> &cancel) {
            ++hold.held;
            for (int i = 0; i < 20'000'000; ++i) {
                if (cancel) { ++hold.byCancel; return; }
                QThread::yieldCurrentThread();
            }
            ++hold.byBound;
        };
        const auto clear = qScopeGuard([] { jp::Editor::removeBgWorkerHook = nullptr; });
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        addDisc(w);
        w.act(QStringLiteral("pic.removeBackground"))->trigger();
        QTRY_COMPARE(hold.held.load(), 1);
        QVERIFY(ed->removeBackgroundBusy());
        w.act(QStringLiteral("pic.reset"))->trigger();
        QVERIFY(ed->removeBgItem.isEmpty());
        QCOMPARE(hold.byCancel.load(), 1);
        QCOMPARE(hold.byBound.load(), 0);
        QVERIFY(!thePicture(ed)->removal.isValid());
        // Change Picture, through its library function.
        hold.held = 0;
        hold.byCancel = 0;
        ed->select(thePicture(ed)->id);
        const QString other = ed->doc()->addImage(discPng() + QByteArray(1, '\0'), "png");
        w.act(QStringLiteral("pic.removeBackground"))->trigger();
        QTRY_COMPARE(hold.held.load(), 1);
        QVERIFY(jp::changePictureTo(ed, thePicture(ed)->id, other));
        QCOMPARE(hold.byCancel.load(), 1);
        QVERIFY(ed->removeBgItem.isEmpty());
        QVERIFY(!thePicture(ed)->removal.isValid());
    }

    void removeBackgroundIsKeptInOurFileAndTheOtherFormatsKeepTheResult()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::BackgroundRemoval made;
        {
            jp::MainWindow w;
            w.resize(1400, 900);
            w.show();
            jp::Editor *ed = w.editor();
            auto p = std::make_shared<jp::PictureItem>();
            p->imageId = ed->doc()->addImage(discPng(), "png");
            p->rect = QRectF(100, 100, 240, 200);
            p->imgRect = QRectF(QPointF(0, 0), p->rect.size());
            ed->addItem(p);
            ed->select(p->id);
            w.act(QStringLiteral("pic.removeBackground"))->trigger();
            QTRY_VERIFY(!ed->removeBackgroundBusy());
            ed->endRemoveBackground(true);
            made = thePicture(ed)->removal;
            QVERIFY(made.isValid());
            QVERIFY(w.saveTo(dir.filePath(QStringLiteral("a.jpub"))));
            QString said;
            jp::setLossyStandIn([&](const jp::LossyAsk &a, bool *) {
                said = a.lost.join(QLatin1Char('|'));
                return jp::LossyChoice::SaveAnyway;
            });
            const auto reset = qScopeGuard([] { jp::setLossyStandIn(nullptr); });
            QVERIFY(w.saveTo(dir.filePath(QStringLiteral("a.pub"))));
            QVERIFY2(said.contains(QStringLiteral("background was removed")), qPrintable(said));
        }
        {
            jp::MainWindow w;
            QVERIFY(w.openFile(dir.filePath(QStringLiteral("a.jpub"))));
            const jp::PictureItem *pic = thePicture(w.editor());
            QVERIFY(pic && pic->removal.isValid());
            QCOMPARE(pic->removal.mask, made.mask);
            QCOMPARE(qAlpha(w.editor()->doc()->image(pic->imageId).pixel(2, 2)), 255);   // the original, so the removal can be edited again
        }
        {
            jp::MainWindow w;
            QVERIFY(w.openFile(dir.filePath(QStringLiteral("a.pub"))));
            const jp::PictureItem *pic = thePicture(w.editor());
            QVERIFY(pic);
            QVERIFY(!pic->removal.isValid());
            QCOMPARE(qAlpha(w.editor()->doc()->image(pic->imageId).pixel(2, 2)), 0);   // the finished picture
        }
    }

    // The edit works the finished picture out, and the first draw finds it (the edit names the picture as the renderer does): one computation for an edit followed by a draw.
    void anEffectFollowedByTheFirstDrawIsWorkedOutOnce()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        addDisc(w);
        jp::Editor *ed = w.editor();
        const int made = jp::blipAdjustedMade();
        jp::applyArtisticEffect(ed, &w, int(jp::ArtisticStyle::Blur));
        QCOMPARE(jp::blipAdjustedMade(), made + 1);
        jp::Renderer::processedImage(*ed->doc(), *thePicture(ed), QSizeF(), QSizeF(240, 200), QColor(), true);
        QCOMPARE(jp::blipAdjustedMade(), made + 1);
    }

    // Sharpen and soften, color temperature, and the artistic effects in JeffPub: one step each, kept exactly in .jpub, saved as the finished picture in .pub (and said so), and taken off by Reset Picture.
    void pictureFiltersAreOneStepSavedExactlyAndToldForOtherFormats()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QByteArray original;
        QVector<jp::BlipEffect> mine;
        {
            jp::MainWindow w;
            w.resize(1400, 900);
            w.show();
            jp::PictureItem *p = addDisc(w);
            jp::Editor *ed = w.editor();
            original = ed->doc()->images.value(p->imageId).bytes;
            for (const char *id : {"pic.sharpen.-25", "pic.sharpen.50", "pic.temperature.-50", "pic.temperature.100"})
                QVERIFY2(w.act(QString::fromLatin1(id))->isEnabled(), id);
            const int steps = ed->undoStack()->index();
            w.act(QStringLiteral("pic.sharpen.50"))->trigger();
            QCOMPARE(ed->undoStack()->index(), steps + 1);
            QCOMPARE(thePicture(ed)->sharpenMove(), 50.0);
            w.act(QStringLiteral("pic.temperature.-50"))->trigger();
            jp::applyArtisticEffect(ed, &w, int(jp::ArtisticStyle::Mosaic));
            QCOMPARE(ed->undoStack()->index(), steps + 3);
            ed->undoStack()->undo();
            QCOMPARE(thePicture(ed)->artisticStyle(), -1);
            ed->undoStack()->redo();
            mine = thePicture(ed)->blipEffects;
            QCOMPARE(int(mine.size()), 3);
            QCOMPARE(ed->doc()->images.value(thePicture(ed)->imageId).bytes, original);   // the picture's own bytes are never changed
            QVERIFY(w.saveTo(dir.filePath(QStringLiteral("a.jpub"))));
            QString said;
            jp::setLossyStandIn([&](const jp::LossyAsk &a, bool *) {
                said = a.lost.join(QLatin1Char('|'));
                return jp::LossyChoice::SaveAnyway;
            });
            const auto reset = qScopeGuard([] { jp::setLossyStandIn(nullptr); });
            QVERIFY(w.saveTo(dir.filePath(QStringLiteral("a.pub"))));
            QVERIFY2(said.contains(QStringLiteral("artistic effect")), qPrintable(said));
        }
        {
            jp::MainWindow w;
            QVERIFY(w.openFile(dir.filePath(QStringLiteral("a.jpub"))));
            jp::PictureItem *pic = thePicture(w.editor());
            QVERIFY(pic);
            QVERIFY(pic->blipEffects == mine);   // the settings, exactly
            QCOMPARE(w.editor()->doc()->images.value(pic->imageId).bytes, original);
            w.editor()->select(pic->id);
            w.act(QStringLiteral("pic.reset"))->trigger();
            QVERIFY(thePicture(w.editor())->blipEffects.isEmpty());
        }
        jp::MainWindow w;
        QVERIFY(w.openFile(dir.filePath(QStringLiteral("a.pub"))));
        QVERIFY(jp::blipFilters(thePicture(w.editor())->blipEffects).isEmpty());
    }

    // Inspect in JeffPub lists the original that stays under a picture effect and takes it out: the saved file no longer holds the original, and the picture looks the same.
    void inspectListsAndRemovesTheOriginalUnderAPictureEffect()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::PictureItem *p = addDisc(w);
        jp::Editor *ed = w.editor();
        const QByteArray original = ed->doc()->images.value(p->imageId).bytes;
        jp::applyArtisticEffect(ed, &w, int(jp::ArtisticStyle::Mosaic));
        const QVector<jp::InspectItem> rows = w.inspectItems();
        const jp::InspectItem *row = nullptr;
        for (const jp::InspectItem &r : rows)
            if (r.title == QStringLiteral("Original pictures kept under picture effects")) row = &r;
        QVERIFY(row);
        QCOMPARE(row->count(), 1);
        auto holdsOriginal = [&](const QString &path) {
            QFile f(path);
            QMap<QString, QByteArray> parts;
            if (!f.open(QIODevice::ReadOnly) || !jp::readZip(f.readAll(), parts)) return false;
            for (const QByteArray &part : parts)
                if (part == original) return true;
            return false;
        };
        const QImage looked = jp::Renderer::processedImage(*ed->doc(), *thePicture(ed), QSizeF(), QSizeF());
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("a.jpub"))));
        QVERIFY(holdsOriginal(dir.filePath(QStringLiteral("a.jpub"))));
        const int steps = ed->undoStack()->index();
        QCOMPARE(row->remove(), 1);
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        QCOMPARE(row->count(), 0);
        QVERIFY(jp::blipFilters(thePicture(ed)->blipEffects).isEmpty());
        QCOMPARE(jp::Renderer::processedImage(*ed->doc(), *thePicture(ed), QSizeF(), QSizeF()), looked);
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("b.jpub"))));
        QVERIFY(!holdsOriginal(dir.filePath(QStringLiteral("b.jpub"))));
        ed->undoStack()->undo();
        QCOMPARE(row->count(), 1);
    }

    // The cropped-parts row of Inspect in JeffPub clears what is cropped away and changes no pixel of the page (at one and at three times), with a mosaic and a removed background on the
    // picture too, and the saved file no longer holds the picture whole.
    void inspectClearsTheCroppedPartsAndChangesNoPixelOfThePage()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        QImage im(120, 90, QImage::Format_ARGB32);
        im.fill(qRgb(235, 235, 235));
        for (int y = 15; y < 75; ++y)
            for (int x = 20; x < 100; ++x) im.setPixel(x, y, qRgb((x * 37 + y * 11) % 256, (x * y + x) % 256, (y * 53 + x * 3) % 256));
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        im.save(&buffer, "PNG");
        auto p = std::make_shared<jp::PictureItem>();
        p->imageId = ed->doc()->addImage(png, "png");
        p->rect = QRectF(100, 100, 100, 70);
        p->imgRect = QRectF(-30.3, -20.7, 160, 120);
        ed->addItem(p);
        ed->select(p->id);
        jp::PictureItem *pic = thePicture(ed);
        pic->removal = jp::findBackground(im, {});
        QVERIFY(pic->removal.isValid());
        jp::applyArtisticEffect(ed, &w, int(jp::ArtisticStyle::Mosaic));
        auto page = [&](double scale) {
            jp::PaintContext ctx;
            ctx.doc = ed->doc();
            ctx.cache = &ed->cache();
            return jp::Renderer::renderToImage(ctx, 0, scale);
        };
        const QImage one = page(1), three = page(3);
        const jp::InspectItem *crop = nullptr;
        const QVector<jp::InspectItem> rows = w.inspectItems();
        for (const jp::InspectItem &r : rows)
            if (r.title == QStringLiteral("Cropped-away parts of pictures")) crop = &r;
        QVERIFY(crop);
        QCOMPARE(crop->count(), 1);
        const int steps = ed->undoStack()->index();
        QCOMPARE(crop->remove(), 1);
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        QCOMPARE(crop->count(), 0);
        QVERIFY(page(1) == one);
        QVERIFY(page(3) == three);
        const QImage after = ed->doc()->image(thePicture(ed)->imageId);
        QCOMPARE(after.size(), im.size());
        QCOMPARE(qAlpha(after.pixel(2, 45)), 0);
        ed->undoStack()->undo();
        QCOMPARE(crop->count(), 1);
        QVERIFY(page(1) == one);
    }

    // A picture with no transparency (a photograph) keeps its own kind when its cropped parts are cleared: the outside is one opaque color, there is no alpha channel, and the kept
    // pixels decode to the very same colors, so the page is the same at every scale (a clear outside moved 54,022 pixels of a photograph's page by up to 3 levels). A second run finds nothing.
    void inspectKeepsAPictureWithoutTransparencyOpaque()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        QImage im(400, 300, QImage::Format_RGB32);
        for (int y = 0; y < im.height(); ++y)
            for (int x = 0; x < im.width(); ++x) im.setPixel(x, y, qRgb((x * 3 + y) % 256, (x + y * 2) % 256, (x * y / 50) % 256));
        QByteArray jpeg;
        QBuffer buffer(&jpeg);
        buffer.open(QIODevice::WriteOnly);
        QVERIFY(im.save(&buffer, "JPEG", 90));
        const QImage decoded = QImage::fromData(jpeg);
        QVERIFY(!decoded.hasAlphaChannel());
        auto p = std::make_shared<jp::PictureItem>();
        p->imageId = ed->doc()->addImage(jpeg, "jpeg");
        p->rect = QRectF(100, 100, 100, 75);
        p->imgRect = QRectF(-50, -37.5, 200, 150);
        ed->addItem(p);
        auto page = [&](double scale) {
            jp::PaintContext ctx;
            ctx.doc = ed->doc();
            ctx.cache = &ed->cache();
            return jp::Renderer::renderToImage(ctx, 0, scale);
        };
        const QImage one = page(1), three = page(3);
        const jp::InspectItem *crop = nullptr;
        const QVector<jp::InspectItem> rows = w.inspectItems();
        for (const jp::InspectItem &r : rows)
            if (r.title == QStringLiteral("Cropped-away parts of pictures")) crop = &r;
        QVERIFY(crop);
        QCOMPARE(crop->count(), 1);
        QCOMPARE(crop->remove(), 1);
        QVERIFY(page(1) == one);
        QVERIFY(page(3) == three);
        const QImage after = ed->doc()->image(p->imageId);
        QVERIFY(!after.hasAlphaChannel());
        QCOMPARE(after.size(), decoded.size());
        QCOMPARE(after.pixel(1, 1), after.pixel(after.width() - 2, after.height() - 2));
        QCOMPARE(qAlpha(after.pixel(1, 1)), 255);
        // (the middle, where the picture shows, is exactly what it was)
        for (int y = 100; y < 200; ++y)
            for (int x = 100; x < 300; ++x)
                if (after.pixel(x, y) != decoded.pixel(x, y)) QFAIL(qPrintable(QStringLiteral("pixel %1,%2").arg(x).arg(y)));
        QCOMPARE(crop->count(), 0);
    }

    // The Background Removal tab, for the docs, when JO_SHOT_DIR names a folder.
    void theBackgroundRemovalTabPicture()
    {
        if (qEnvironmentVariableIsEmpty("JO_SHOT_DIR")) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        jp::MainWindow w;
        w.resize(1440, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto p = std::make_shared<jp::PictureItem>();
        p->imageId = ed->doc()->addImage(discPng(), "png");
        p->rect = QRectF(150, 150, 240, 200);
        p->imgRect = QRectF(QPointF(0, 0), p->rect.size());
        ed->addItem(p);
        ed->select(p->id);
        w.act(QStringLiteral("pic.removeBackground"))->trigger();
        QTRY_VERIFY(!ed->removeBackgroundBusy());
        QCoreApplication::processEvents();
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        w.grab().save(dir + QStringLiteral("/pub-removebg-tab.png"));
    }

    // Aspect Ratio is on the Picture Format tab as it is in JeffDeck: the frame is cut to the shape around its middle, the picture stays where it is on the page, and it is one step.
    void aspectRatioCutsTheFrameInOneStep()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto pic = pictureForStyles(ed, Qt::red, 160, 80);
        auto picture = [&] { return static_cast<jp::PictureItem *>(ed->doc()->item(pic->id)); };
        const QRectF frame = picture()->rect;
        ed->select(pic->id);
        QAction *square = w.act(QStringLiteral("pic.aspect.1x1"));
        QVERIFY(square);
        QTRY_VERIFY(square->isEnabled());
        const int steps = ed->undoStack()->index();
        square->trigger();
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        QVERIFY(std::abs(picture()->rect.width() - picture()->rect.height()) < 0.001);
        QVERIFY(std::abs(picture()->rect.height() - frame.height()) < 0.001);
        QCOMPARE(picture()->rect.center(), frame.center());
        // (The picture stays where it was on the page: its place in the frame moves by what the frame lost.)
        QVERIFY(std::abs(picture()->imgRect.x() + (frame.width() - frame.height()) / 2) < 0.001);
        ed->undo();
        QCOMPARE(picture()->rect, frame);
    }

    // Ctrl+drag copies a picture, and a copy let go over another picture stays
    // where it was dropped (it swapped, which put the copy back over the
    // original, and gave the other picture the same image).
    void pictureCopiedOntoPictureDoesNotSwap()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        auto picture = [&](const QColor &c, const QRectF &r) {
            QImage img(40, 40, QImage::Format_RGB32);
            img.fill(c);
            QByteArray png;
            QBuffer buf(&png);
            buf.open(QIODevice::WriteOnly);
            img.save(&buf, "PNG");
            auto p = std::make_shared<jp::PictureItem>();
            p->imageId = ed->doc()->addImage(png, "png");
            p->rect = r;
            p->imgRect = QRectF(QPointF(0, 0), r.size());
            ed->addItem(p);
            return p;
        };
        auto red = picture(Qt::red, QRectF(72, 72, 144, 144));
        auto blue = picture(Qt::blue, QRectF(300, 300, 144, 144));
        const QString redImage = red->imageId, blueImage = blue->imageId;
        jp::Canvas *cv = w.canvas();
        ed->select(red->id);
        QTest::qWait(50);
        const QPoint a = cv->pageToView(red->rect.center()).toPoint(), b = cv->pageToView(blue->rect.center()).toPoint();
        QTest::mousePress(cv->viewport(), Qt::LeftButton, Qt::ControlModifier, a);
        for (int k = 1; k <= 4; ++k) {
            const QPoint at = a + (b - a) * k / 4;
            QMouseEvent mv(QEvent::MouseMove, QPointF(at), cv->viewport()->mapToGlobal(QPointF(at)), Qt::NoButton, Qt::LeftButton, Qt::ControlModifier);
            QApplication::sendEvent(cv->viewport(), &mv);
        }
        QTest::mouseRelease(cv->viewport(), Qt::LeftButton, Qt::ControlModifier, b);
        QCOMPARE(red->rect, QRectF(72, 72, 144, 144));   // the original has not moved
        QCOMPARE(red->imageId, redImage);
        QCOMPARE(blue->imageId, blueImage);              // and the other picture is as it was
        QCOMPARE(int(ed->surfaceItems().size()), 3);
        auto *copy = dynamic_cast<jp::PictureItem *>(ed->single());
        QVERIFY(copy && copy != red.get() && copy != blue.get());
        QCOMPARE(copy->imageId, redImage);
        QVERIFY(copy->rect.center().x() > 250 && copy->rect.center().y() > 250);   // where it was let go
        ed->undo();   // one step takes the copy back out
        QCOMPARE(int(ed->surfaceItems().size()), 2);
    }

    // Text and files dropped on the page land at the pointer, as Extra Content
    // does (they landed about 27 points up and to the left of it, by the
    // width of the ruler).
    void textAndFileDropsLandAtThePointer()
    {
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        jp::Canvas *cv = w.canvas();
        const QPoint at = cv->pageToView(QPointF(300, 250)).toPoint();
        const QPointF want = cv->toPage(QPointF(at));
        auto dropOn = [&](QMimeData &md) {
            QDragEnterEvent enter(at, Qt::CopyAction, &md, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(cv->viewport(), &enter);
            QVERIFY(enter.isAccepted());
            QDropEvent drop(QPointF(at), Qt::CopyAction, &md, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(cv->viewport(), &drop);
            QVERIFY(drop.isAccepted());
        };
        QMimeData text;
        text.setText(QStringLiteral("dropped words"));
        dropOn(text);
        auto *box = dynamic_cast<jp::TextItem *>(ed->surfaceItems().back().get());
        QVERIFY(box);
        QCOMPARE(box->rect.topLeft(), want);
        QSignalSpy wanted(cv, &jp::Canvas::insertFilesWanted);
        QMimeData files;
        files.setUrls({QUrl::fromLocalFile(QStringLiteral("/nowhere/a picture.png"))});
        dropOn(files);
        QCOMPARE(wanted.count(), 1);
        QCOMPARE(wanted.at(0).at(1).toPointF(), want);
    }

    // Online Pictures searches Openverse and Wikimedia Commons (it was a list
    // of links), shows each picture's author and license, and inserts the one
    // chosen with its title as alt text and a credit under it. Offline: the
    // libraries' answers are canned, in the form their documentation gives.
    void onlinePicturesSearchAndInsert()
    {
        // (Built here rather than written out: moc misreads raw string literals.)
        auto ovResult = [](const char *id, const char *title, const char *creator, const char *lic, const char *ver, const char *url) {
            return QJsonObject{{"id", id}, {"title", title}, {"creator", creator}, {"license", lic}, {"license_version", ver},
                               {"license_url", QStringLiteral("https://creativecommons.org/licenses/%1/%2/").arg(QLatin1String(lic), QLatin1String(ver))},
                               {"foreign_landing_url", QStringLiteral("https://example.org/page/%1").arg(QLatin1String(id))}, {"url", url},
                               {"thumbnail", QStringLiteral("https://api.openverse.org/v1/images/%1/thumb/").arg(QLatin1String(id))}};
        };
        const QByteArray openverse = QJsonDocument(QJsonObject{{"result_count", 2}, {"results", QJsonArray{
            ovResult("a1", "Red barn", "Pat Lee", "by", "2.0", "https://example.org/barn.png"),
            ovResult("a2", "Blue sky", "", "cc0", "1.0", "https://example.org/sky.png")}}}).toJson();
        const QList<jp::online::Picture> ov = jp::online::parseOpenverse(openverse);
        QCOMPARE(ov.size(), 2);
        QCOMPARE(ov[0].license, QStringLiteral("CC BY 2.0"));
        QVERIFY(ov[0].needsCredit);
        QCOMPARE(ov[1].license, QStringLiteral("CC0 1.0"));
        QVERIFY(!ov[1].needsCredit);
        QCOMPARE(jp::online::credit(ov[0]), QStringLiteral("“Red barn” by Pat Lee, CC BY 2.0"));
        auto meta = [](const QJsonObject &fields) {
            QJsonObject o;
            for (auto it = fields.begin(); it != fields.end(); ++it) o[it.key()] = QJsonObject{{"value", it.value()}};
            return o;
        };
        auto page = [](int index, const char *title, const char *url, const QJsonObject &ext) {
            return QJsonObject{{"pageid", index * 10}, {"index", index}, {"title", title},
                               {"imageinfo", QJsonArray{QJsonObject{{"url", url}, {"descriptionurl", QStringLiteral("https://commons.wikimedia.org/wiki/%1").arg(QLatin1String(title))},
                                                                    {"thumburl", QStringLiteral("%1.thumb").arg(QLatin1String(url))}, {"extmetadata", ext}}}}};
        };
        const QByteArray commons = QJsonDocument(QJsonObject{{"query", QJsonObject{{"pages", QJsonObject{
            {"20", page(2, "File:Second.jpg", "https://upload.wikimedia.org/2.jpg", meta({{"LicenseShortName", "Public domain"}, {"AttributionRequired", "false"}}))},
            {"10", page(1, "File:First photo.jpg", "https://upload.wikimedia.org/1.jpg",
                        meta({{"LicenseShortName", "CC BY-SA 4.0"}, {"Artist", "<a href=\"//x\">Sam <b>Rivera</b></a>"}, {"AttributionRequired", "true"}}))}}}}}}).toJson();
        const QList<jp::online::Picture> wc = jp::online::parseCommons(commons);
        QCOMPARE(wc.size(), 2);
        QCOMPARE(wc[0].title, QStringLiteral("First photo"));   // the search's order, the name without "File:"
        QCOMPARE(wc[0].creator, QStringLiteral("Sam Rivera"));
        QVERIFY(wc[0].needsCredit);
        QVERIFY(!wc[1].needsCredit);
        QVERIFY(jp::online::searchUrl(jp::online::Openverse, QStringLiteral("red barn")).toString(QUrl::FullyEncoded).contains(QStringLiteral("q=red%20barn")));
        // The pane, with the libraries answered from here.
        QImage red(30, 20, QImage::Format_RGB32);
        red.fill(Qt::red);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        red.save(&buf, "PNG");
        QStringList asked;
        const auto keep = jp::online::fetch;
        jp::online::fetch = [&](const QUrl &u, QObject *, const jp::online::Done &done, qint64) {
            asked << u.toString();
            done(u.host() == QLatin1String("api.openverse.org") && u.path() == QLatin1String("/v1/images/") ? openverse : png, QString());
        };
        jp::MainWindow w;
        w.showTaskPane(QStringLiteral("online"));
        auto *pane = w.findChild<jp::OnlinePicturesPane *>();
        QVERIFY(pane);
        pane->search(QStringLiteral("barn"));
        QCOMPARE(pane->results()->count(), 2);
        QVERIFY(!pane->results()->item(0)->icon().isNull());   // its small copy came
        QVERIFY(pane->creditBox()->isChecked());
        pane->insertButton()->click();
        jp::online::fetch = keep;
        QVERIFY(asked.contains(QStringLiteral("https://example.org/barn.png")));
        auto *pic = dynamic_cast<jp::PictureItem *>(w.editor()->single());
        QVERIFY(pic);
        QCOMPARE(pic->altText, QStringLiteral("Red barn"));
        auto *cap = dynamic_cast<jp::TextItem *>(w.editor()->doc()->item(pic->caption));
        QVERIFY(cap);
        QCOMPARE(w.editor()->doc()->storyDoc(cap->storyId)->toPlainText(), QStringLiteral("“Red barn” by Pat Lee, CC BY 2.0"));
        QCOMPARE(w.editor()->doc()->imageSize(pic->imageId), QSize(30, 20));
    }

    // Clearing the search box and pressing Enter left the old search's small
    // copies on their way, and they were set on list items that had gone (a
    // crash). A new search, with words or without, now ends the old one's
    // requests and drops any answer that still comes.
    void onlinePicturesNewSearchEndsPendingAnswers()
    {
        QJsonArray found;
        for (int i = 0; i < 3; ++i)
            found.append(QJsonObject{{"title", QStringLiteral("Pic %1").arg(i)}, {"license", "by"}, {"license_version", "2.0"},
                                     {"url", QStringLiteral("https://example.org/%1.png").arg(i)}, {"thumbnail", QStringLiteral("https://example.org/%1.thumb").arg(i)}});
        const QByteArray openverse = QJsonDocument(QJsonObject{{"results", found}}).toJson();
        QImage red(30, 20, QImage::Format_RGB32);
        red.fill(Qt::red);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        red.save(&buf, "PNG");
        std::vector<jp::online::Done> waiting;   // small copies, not yet arrived
        QList<QPointer<QObject>> asking;         // who asked for them
        const auto keep = jp::online::fetch;
        const auto restore = qScopeGuard([&] { jp::online::fetch = keep; });
        jp::online::fetch = [&](const QUrl &u, QObject *context, const jp::online::Done &done, qint64) {
            if (u.host() == QLatin1String("api.openverse.org")) {
                done(openverse, QString());
                return;
            }
            waiting.push_back(done);
            asking << context;
        };
        jp::MainWindow w;
        w.showTaskPane(QStringLiteral("online"));
        auto *pane = w.findChild<jp::OnlinePicturesPane *>();
        QVERIFY(pane);
        pane->search(QStringLiteral("barn"));
        QCOMPARE(pane->results()->count(), 3);
        QCOMPARE(int(waiting.size()), 3);
        pane->search(QString());   // the box cleared, and Enter pressed
        QCOMPARE(pane->results()->count(), 0);
        for (const auto &who : asking) QVERIFY(who.isNull());   // their requests are ended
        for (const auto &done : waiting) done(png, QString());   // and any that still come are dropped
        QCOMPARE(pane->results()->count(), 0);
        // A new search with words does the same for the one before it.
        waiting.clear();
        asking.clear();
        pane->search(QStringLiteral("barn"));
        pane->search(QStringLiteral("sky"));
        QCOMPARE(pane->results()->count(), 3);
        QCOMPARE(int(waiting.size()), 6);
        for (int i = 0; i < 3; ++i) QVERIFY(asking[i].isNull());
        for (int i = 0; i < 3; ++i) waiting[i](png, QString());   // the first search's
        for (int i = 0; i < 3; ++i) QVERIFY(pane->results()->item(i)->icon().isNull());
        for (int i = 3; i < 6; ++i) waiting[i](png, QString());   // the second's
        for (int i = 0; i < 3; ++i) QVERIFY(!pane->results()->item(i)->icon().isNull());
    }

    // The small copies of the online results are decoded by the same guard as every picture (Dec 1, 2026): one that declares more pixels than a picture may have, and one that
    // holds more scans than a picture may, are not decoded (counted), and the result shows without a picture; a small one is shown.
    void onlinePictureCopiesAreHeldToTheLimits()
    {
        QJsonArray found;
        for (int i = 0; i < 3; ++i)
            found.append(QJsonObject{{"title", QStringLiteral("Pic %1").arg(i)}, {"license", "by"}, {"license_version", "2.0"},
                                     {"url", QStringLiteral("https://example.org/%1.png").arg(i)}, {"thumbnail", QStringLiteral("https://example.org/%1.thumb").arg(i)}});
        const QByteArray openverse = QJsonDocument(QJsonObject{{"results", found}}).toJson();
        auto crc = [](const QByteArray &data) {
            quint32 c = 0xFFFFFFFFu;
            for (const char b : data) {
                c ^= quint8(b);
                for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            }
            return ~c;
        };
        auto chunk = [&](const char *kind, const QByteArray &body) {
            QByteArray out;
            QDataStream s(&out, QIODevice::WriteOnly);
            s << quint32(body.size());
            out.append(kind, 4).append(body);
            QByteArray sum;
            QDataStream t(&sum, QIODevice::WriteOnly);
            t << crc(QByteArray(kind, 4) + body);
            return out + sum;
        };
        QByteArray header;
        QDataStream h(&header, QIODevice::WriteOnly);
        h << quint32(30000) << quint32(30000);   // 900 million pixels
        header.append(char(8)).append(char(0)).append(char(0)).append(char(0)).append(char(0));
        const QByteArray huge = QByteArray("\x89PNG\r\n\x1a\n", 8) + chunk("IHDR", header) + chunk("IDAT", QByteArray(8, char(0))) + chunk("IEND", QByteArray());
        const QByteArray slow = scanBombJpeg(1000, int(jp::kMaxPictureWork / (1000 * 1000)) + 2);
        QImage red(30, 20, QImage::Format_RGB32);
        red.fill(Qt::red);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        red.save(&buf, "PNG");
        std::vector<jp::online::Done> waiting;
        const auto keep = jp::online::fetch;
        const auto restore = qScopeGuard([&] { jp::online::fetch = keep; });
        jp::online::fetch = [&](const QUrl &u, QObject *, const jp::online::Done &done, qint64) {
            if (u.host() == QLatin1String("api.openverse.org")) {
                done(openverse, QString());
                return;
            }
            waiting.push_back(done);
        };
        jp::MainWindow w;
        w.showTaskPane(QStringLiteral("online"));
        auto *pane = w.findChild<jp::OnlinePicturesPane *>();
        QVERIFY(pane);
        pane->search(QStringLiteral("barn"));
        QCOMPARE(int(waiting.size()), 3);
        const qint64 refused = jp::pictureRefusalsForTest(), slowRefused = jp::pictureSlowRefusalsForTest(), decodedBytes = jp::pictureDecodedBytesForTest();
        waiting[0](huge, QString());
        waiting[1](slow, QString());
        QCOMPARE(jp::pictureRefusalsForTest(), refused + 1);
        QCOMPARE(jp::pictureSlowRefusalsForTest(), slowRefused + 1);
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);   // (nothing was decoded for either)
        QVERIFY(pane->results()->item(0)->icon().isNull());
        QVERIFY(pane->results()->item(1)->icon().isNull());
        waiting[2](png, QString());
        QVERIFY(!pane->results()->item(2)->icon().isNull());
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes + 30 * 20 * 4);
    }

    // The header of a picture that declares 900 million pixels, with nothing behind it (a PNG: signature, header, a stub of data, end).
    static QByteArray hugeHeaderPng()
    {
        auto crc = [](const QByteArray &data) {
            quint32 c = 0xFFFFFFFFu;
            for (const char b : data) {
                c ^= quint8(b);
                for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            }
            return ~c;
        };
        auto chunk = [&](const char *kind, const QByteArray &body) {
            QByteArray out, sum;
            QDataStream s(&out, QIODevice::WriteOnly);
            s << quint32(body.size());
            out.append(kind, 4).append(body);
            QDataStream t(&sum, QIODevice::WriteOnly);
            t << crc(QByteArray(kind, 4) + body);
            return out + sum;
        };
        QByteArray header;
        QDataStream h(&header, QIODevice::WriteOnly);
        h << quint32(30000) << quint32(30000);
        header.append(char(8)).append(char(0)).append(char(0)).append(char(0)).append(char(0));
        return QByteArray("\x89PNG\r\n\x1a\n", 8) + chunk("IHDR", header) + chunk("IDAT", QByteArray(8, char(0))) + chunk("IEND", QByteArray());
    }

    // The icon formats declare the size of their entries (or none) and decode a PNG inside at the size that PNG holds: the header of the PNG inside is judged too (Dec 1, 2026).
    void aPictureInsideAnIconIsJudgedByItsOwnHeader()
    {
        const QByteArray inner = hugeHeaderPng();
        QByteArray ico;
        QDataStream i(&ico, QIODevice::WriteOnly);
        i.setByteOrder(QDataStream::LittleEndian);
        i << quint16(0) << quint16(1) << quint16(1) << quint8(0) << quint8(0) << quint8(0) << quint8(0) << quint16(1) << quint16(32) << quint32(inner.size()) << quint32(22);
        ico += inner;
        QByteArray icns("icns", 4), entry("ic10", 4);
        QDataStream e(&entry, QIODevice::Append);
        e << quint32(8 + inner.size());
        entry += inner;
        QDataStream n(&icns, QIODevice::Append);
        n << quint32(8 + entry.size());
        icns += entry;
        for (const QByteArray &file : {ico, icns}) {
            QVERIFY(jp::pictureHeaderOf(file).tooBig());
            const qint64 refused = jp::pictureRefusalsForTest(), decodedBytes = jp::pictureDecodedBytesForTest();
            QVERIFY(jp::decodePictureWithinLimits(file).isNull());
            QCOMPARE(jp::pictureRefusalsForTest(), refused + 1);
            QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);
        }
        QImage small(16, 16, QImage::Format_ARGB32);
        small.fill(Qt::red);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        QVERIFY(small.save(&buf, "PNG"));
        QByteArray okIco;
        QDataStream o(&okIco, QIODevice::WriteOnly);
        o.setByteOrder(QDataStream::LittleEndian);
        o << quint16(0) << quint16(1) << quint16(1) << quint8(16) << quint8(16) << quint8(0) << quint8(0) << quint16(1) << quint16(32) << quint32(png.size()) << quint32(22);
        okIco += png;
        QVERIFY(!jp::pictureHeaderOf(okIco).tooBig());
        QCOMPARE(jp::decodePictureWithinLimits(okIco).size(), QSize(16, 16));
    }

    // A picture pasted from another program is judged by its header before the toolkit decodes it (Dec 1, 2026): one that declares too much and one with too many scans are not pasted.
    void aPastedPictureFromAnotherProgramIsJudgedBeforeItIsDecoded()
    {
        struct Toolkit : QMimeData {
            QByteArray bytes;
            mutable int decodes = 0;
            QStringList formats() const override { return {QStringLiteral("image/png"), QStringLiteral("application/x-qt-image")}; }
            bool hasFormat(const QString &name) const override { return formats().contains(name); }
            QVariant retrieveData(const QString &name, QMetaType) const override
            {
                if (name == QLatin1String("image/png")) return bytes;
                ++decodes;
                return QImage::fromData(bytes);
            }
        };
        jp::initCore();
        jp::MainWindow w;
        w.show();
        jp::Editor *ed = w.editor();
        const auto clear = qScopeGuard([] { QApplication::clipboard()->clear(); });
        QImage small(24, 24, QImage::Format_RGB32);
        small.fill(Qt::blue);
        QByteArray fine;
        QBuffer buf(&fine);
        buf.open(QIODevice::WriteOnly);
        QVERIFY(small.save(&buf, "PNG"));
        for (const QByteArray &hostile : {hugeHeaderPng(), scanBombJpeg(1000, int(jp::kMaxPictureWork / (1000 * 1000)) + 2)}) {
            auto *data = new Toolkit;
            data->bytes = hostile;
            QApplication::clipboard()->setMimeData(data);
            const size_t before = ed->surfaceItems().size();
            const qint64 decodedBytes = jp::pictureDecodedBytesForTest();
            ed->paste(false);
            QCOMPARE(ed->surfaceItems().size(), before);                // (nothing was pasted)
            QCOMPARE(data->decodes, 0);                                 // (the toolkit decoded nothing)
            QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);
        }
        auto *data = new Toolkit;
        data->bytes = fine;
        QApplication::clipboard()->setMimeData(data);
        const size_t before = ed->surfaceItems().size();
        ed->paste(false);
        QCOMPARE(ed->surfaceItems().size(), before + 1);
    }

    // A library's answer can name a file on this computer, a program, or data
    // in the address, and the pane would fetch it or show a link to it. Only
    // https addresses are used: results with another kind are left out, and the
    // download itself refuses them.
    void onlinePicturesTrustOnlySecureAddresses()
    {
        const QString pic = QStringLiteral("https://example.org/a.png"), thumb = QStringLiteral("https://example.org/a.thumb");
        const QString license = QStringLiteral("https://creativecommons.org/licenses/by/2.0/"), landing = QStringLiteral("https://example.org/p");
        auto result = [](const char *title, const QString &url, const QString &thumbnail, const QString &licenseUrl, const QString &page) {
            return QJsonObject{{"title", title}, {"license", "by"}, {"license_version", "2.0"}, {"license_url", licenseUrl}, {"foreign_landing_url", page}, {"url", url}, {"thumbnail", thumbnail}};
        };
        const QByteArray openverse = QJsonDocument(QJsonObject{{"results", QJsonArray{
            result("good", pic, thumb, license, landing),
            result("file picture", QStringLiteral("file:///etc/hostname"), thumb, license, landing),
            result("data picture", QStringLiteral("data:text/plain;base64,SEVMTE8="), thumb, license, landing),
            result("plain http picture", QStringLiteral("http://example.org/b.png"), thumb, license, landing),
            result("file thumbnail", pic, QStringLiteral("file:///etc/hostname"), license, landing),
            result("program link", pic, thumb, QStringLiteral("file:///C:/Windows/System32/calc.exe"), landing),
            result("script link", pic, thumb, license, QStringLiteral("javascript:alert(1)")),
            result("no thumbnail", pic, QString(), license, landing)}}}).toJson();
        const QList<jp::online::Picture> list = jp::online::parseOpenverse(openverse);
        QStringList titles;
        for (const auto &p : list) titles << p.title;
        QCOMPARE(titles, (QStringList{QStringLiteral("good"), QStringLiteral("no thumbnail")}));
        QVERIFY(list[1].thumb.isEmpty());
        for (const auto &p : list) {
            QCOMPARE(p.full.scheme(), QStringLiteral("https"));
            QVERIFY(p.licenseUrl.startsWith(QStringLiteral("https://")));
        }
        // Commons: the same for each of its addresses.
        auto meta = [](const QString &licenseUrl) {
            return QJsonObject{{"LicenseShortName", QJsonObject{{"value", "CC BY 2.0"}}}, {"LicenseUrl", QJsonObject{{"value", licenseUrl}}}};
        };
        auto entry = [&](int index, const char *title, const QString &url, const QString &licenseUrl) {
            return QJsonObject{{"index", index}, {"title", title}, {"imageinfo", QJsonArray{QJsonObject{{"url", url}, {"thumburl", thumb}, {"descriptionurl", landing}, {"extmetadata", meta(licenseUrl)}}}}};
        };
        const QByteArray commons = QJsonDocument(QJsonObject{{"query", QJsonObject{{"pages", QJsonObject{
            {"1", entry(1, "File:Good.png", pic, license)}, {"2", entry(2, "File:Local.png", QStringLiteral("file:///etc/hostname"), license)},
            {"3", entry(3, "File:Program.png", pic, QStringLiteral("file:///C:/Windows/System32/calc.exe"))}, {"4", entry(4, "File:Plain.png", QStringLiteral("http://example.org/c.png"), license)}}}}}}).toJson();
        const QList<jp::online::Picture> fromCommons = jp::online::parseCommons(commons);
        QCOMPARE(fromCommons.size(), 1);
        QCOMPARE(fromCommons[0].title, QStringLiteral("Good"));
        // The pane shows no link to them either.
        {
            const auto keep = jp::online::fetch;
            const auto restore = qScopeGuard([&] { jp::online::fetch = keep; });
            jp::online::fetch = [&](const QUrl &, QObject *, const jp::online::Done &done, qint64) { done(openverse, QString()); };
            jp::MainWindow w;
            w.showTaskPane(QStringLiteral("online"));
            auto *pane = w.findChild<jp::OnlinePicturesPane *>();
            QVERIFY(pane);
            pane->search(QStringLiteral("x"));
            QCOMPARE(pane->results()->count(), 2);
            for (auto *l : pane->findChildren<QLabel *>()) QVERIFY(!l->text().contains(QStringLiteral("file:")) && !l->text().contains(QStringLiteral("javascript:")));
        }
        // The download refuses a file, data, and a plain web address without reading them.
        QTemporaryDir dir;
        QFile secret(dir.filePath(QStringLiteral("secret.txt")));
        QVERIFY(secret.open(QIODevice::WriteOnly));
        secret.write("SECRET-LOCAL-FILE");
        secret.close();
        QObject context;
        for (const QUrl &u : {QUrl::fromLocalFile(secret.fileName()), QUrl(QStringLiteral("data:text/plain;base64,SEVMTE8=")), QUrl(QStringLiteral("http://127.0.0.1:9/never"))}) {
            bool answered = false;
            QByteArray body;
            QString error;
            jp::online::fetch(u, &context, [&](const QByteArray &b, const QString &e) { body = b; error = e; answered = true; }, jp::online::kMaxSmallBytes);
            QTRY_VERIFY_WITH_TIMEOUT(answered, 5000);
            QVERIFY2(body.isEmpty() && !error.isEmpty(), qPrintable(u.toString()));
        }
    }

    // A library's answer is held to a size: no more results than were asked
    // for, no more bytes than a picture or a small copy should be (the download
    // stops when they pass it, and when it takes too long overall, not only when
    // it goes quiet), and a Commons picture wider than 1,920 pixels comes as a
    // copy that wide, not the original upload. (The downloads are from a server
    // in this program, on this computer; nothing goes online.)
    void onlinePicturesLimitWhatALibraryCanSend()
    {
        QCOMPARE(jp::online::kMaxResults, 24);
        QVERIFY(jp::online::searchUrl(jp::online::Openverse, QStringLiteral("x")).query().contains(QStringLiteral("page_size=20")));   // (Openverse refuses more to a program that has not signed in)
        QVERIFY(jp::online::searchUrl(jp::online::Commons, QStringLiteral("x")).query().contains(QStringLiteral("gsrlimit=24")));
        QJsonArray many;
        QJsonObject pages;
        for (int i = 0; i < 100; ++i) {
            many.append(QJsonObject{{"title", QStringLiteral("Pic %1").arg(i)}, {"license", "by"}, {"license_version", "2.0"}, {"url", QStringLiteral("https://example.org/%1.png").arg(i)}});
            pages[QString::number(i)] = QJsonObject{{"index", i}, {"title", QStringLiteral("File:Pic %1.png").arg(i)},
                                                    {"imageinfo", QJsonArray{QJsonObject{{"url", QStringLiteral("https://example.org/%1.png").arg(i)}}}}};
        }
        const QList<jp::online::Picture> ov = jp::online::parseOpenverse(QJsonDocument(QJsonObject{{"results", many}}).toJson());
        QCOMPARE(ov.size(), 24);
        QCOMPARE(ov.last().title, QStringLiteral("Pic 23"));
        const QList<jp::online::Picture> wc = jp::online::parseCommons(QJsonDocument(QJsonObject{{"query", QJsonObject{{"pages", pages}}}}).toJson());
        QCOMPARE(wc.size(), 24);
        QCOMPARE(wc.last().title, QStringLiteral("Pic 23"));   // the first 24 in the search's order
        // A big original comes as a sized copy; a small one, or one of unknown width, as itself.
        auto commons = [](const char *file, int width) {
            const QString original = QStringLiteral("https://upload.wikimedia.org/wikipedia/commons/a/ab/%1").arg(QLatin1String(file));
            QJsonObject info{{"url", original}, {"thumburl", QStringLiteral("https://upload.wikimedia.org/wikipedia/commons/thumb/a/ab/%1/240px-%1").arg(QLatin1String(file))}};
            if (width > 0) info["width"] = width;
            return jp::online::parseCommons(QJsonDocument(QJsonObject{{"query", QJsonObject{{"pages", QJsonObject{{"1", QJsonObject{{"index", 1}, {"title", "File:x"}, {"imageinfo", QJsonArray{info}}}}}}}}}).toJson());
        };
        QCOMPARE(commons("Big.jpg", 6000).value(0).full.toString(), QStringLiteral("https://upload.wikimedia.org/wikipedia/commons/thumb/a/ab/Big.jpg/1920px-Big.jpg"));
        QCOMPARE(commons("Big.jpg", 1920).value(0).full.toString(), QStringLiteral("https://upload.wikimedia.org/wikipedia/commons/a/ab/Big.jpg"));
        QCOMPARE(commons("Big.jpg", 0).value(0).full.toString(), QStringLiteral("https://upload.wikimedia.org/wikipedia/commons/a/ab/Big.jpg"));
        QVERIFY(jp::online::searchUrl(jp::online::Commons, QStringLiteral("x")).query().contains(QStringLiteral("size")));   // the width is asked for
        // The download.
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        enum Reply { Small, Declared, Endless, Stalled, Elsewhere } reply = Small;
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            QTcpSocket *s = server.nextPendingConnection();
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            connect(s, &QTcpSocket::readyRead, s, [&reply, s] {
                s->readAll();
                switch (reply) {
                case Small: s->write("HTTP/1.1 200 OK\r\nContent-Length: 5\r\nConnection: close\r\n\r\nhello"); break;
                case Declared: s->write("HTTP/1.1 200 OK\r\nContent-Length: 3000000\r\nConnection: close\r\n\r\n" + QByteArray(10000, 'x')); break;
                case Stalled: s->write("HTTP/1.1 200 OK\r\nContent-Length: 1000\r\nConnection: close\r\n\r\nhello"); break;
                case Elsewhere: s->write("HTTP/1.1 302 Found\r\nLocation: file:///etc/hostname\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"); break;
                case Endless: {
                    s->write("HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n");
                    auto pump = [s] {
                        while (s->state() == QAbstractSocket::ConnectedState && s->bytesToWrite() < 200000) s->write(QByteArray(65536, 'x'));
                    };
                    connect(s, &QTcpSocket::bytesWritten, s, pump);
                    pump();
                    break;
                }
                }
            });
        });
        QNetworkAccessManager nam;
        auto get = [&](Reply r, qint64 most, int totalMs, QByteArray *body, QString *error) {
            reply = r;
            bool answered = false;
            QObject context;
            jp::online::download(&nam, QUrl(QStringLiteral("http://127.0.0.1:%1/p").arg(server.serverPort())), &context, [&](const QByteArray &b, const QString &e) { *body = b; *error = e; answered = true; }, most, totalMs);
            QTRY_VERIFY_WITH_TIMEOUT(answered, 10000);
        };
        QByteArray body;
        QString error;
        get(Small, 100000, 5000, &body, &error);
        QCOMPARE(body, QByteArray("hello"));
        QVERIFY(error.isEmpty());
        get(Declared, 100000, 5000, &body, &error);   // says it is 3 MB: stopped as soon as it says so
        QVERIFY(body.isEmpty());
        QVERIFY2(error.contains(QStringLiteral("too large")), qPrintable(error));
        get(Endless, 100000, 5000, &body, &error);    // never says, never ends: stopped when it passes the limit
        QVERIFY(body.isEmpty());
        QVERIFY2(error.contains(QStringLiteral("too large")), qPrintable(error));
        get(Stalled, 100000, 300, &body, &error);     // sends a little and waits: stopped by the overall time
        QVERIFY(body.isEmpty());
        QVERIFY2(error.contains(QStringLiteral("too long")), qPrintable(error));
        get(Elsewhere, 100000, 5000, &body, &error);  // sends the download to a file on this computer: not followed
        QVERIFY(body.isEmpty());
        QVERIFY(!error.isEmpty());
    }

    // A library that refuses or does not answer is told in plain words, not as "host requires authentication".
    void onlinePicturesSayPlainlyWhenALibraryDoesNotAnswer()
    {
        const QUrl ov = jp::online::searchUrl(jp::online::Openverse, QStringLiteral("x"));
        QVERIFY(ov.query().contains(QStringLiteral("page_size=20")));
        for (int status : {401, 403, 500, 504}) {
            const QString said = jp::online::plainProblem(ov, status, false);
            QVERIFY2(said.startsWith(QStringLiteral("Openverse didn't answer.")) && said.contains(QStringLiteral("Wikimedia Commons")), qPrintable(said));
        }
        QVERIFY(jp::online::plainProblem(ov, 0, true).startsWith(QStringLiteral("Openverse didn't answer.")));
        QVERIFY(jp::online::plainProblem(jp::online::searchUrl(jp::online::Commons, QStringLiteral("x")), 503, false).startsWith(QStringLiteral("Wikimedia Commons didn't answer.")));
        QVERIFY(jp::online::plainProblem(ov, 404, false).isEmpty());
        QVERIFY(jp::online::plainProblem(ov, 200, false).isEmpty());
        // through the download itself, from a server on this computer
        for (const QByteArray &status : {QByteArray("401 Unauthorized"), QByteArray("504 Gateway Timeout")}) {
            QTcpServer server;
            QVERIFY(server.listen(QHostAddress::LocalHost));
            connect(&server, &QTcpServer::newConnection, &server, [&] {
                QTcpSocket *s = server.nextPendingConnection();
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                connect(s, &QTcpSocket::readyRead, s, [&status, s] {
                    s->readAll();
                    s->write("HTTP/1.1 " + status + "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                });
            });
            QNetworkAccessManager nam;
            bool answered = false;
            QString error;
            QObject context;
            jp::online::download(&nam, QUrl(QStringLiteral("http://127.0.0.1:%1/p").arg(server.serverPort())), &context, [&](const QByteArray &, const QString &e) { error = e; answered = true; }, 1000, 5000);
            QTRY_VERIFY_WITH_TIMEOUT(answered, 10000);
            QVERIFY2(error.contains(QStringLiteral("didn't answer")) && !error.contains(QStringLiteral("authentication")), qPrintable(error));
        }
    }

    // "C++" searched for "C" (a plus sign was sent as it is, and a server reads
    // it as a space); and a literal "%20" was read as a space.
    void onlinePicturesSearchWordsAreEncoded()
    {
        // What a server reads back from the address: "+" is a space, and %XX a byte.
        auto serverReads = [](const QUrl &u, const QString &key) {
            for (const QString &pair : QString::fromLatin1(u.toEncoded()).section(QLatin1Char('?'), 1).split(QLatin1Char('&')))
                if (pair.startsWith(key + QLatin1Char('='))) return QUrl::fromPercentEncoding(pair.mid(key.size() + 1).replace(QLatin1Char('+'), QLatin1Char(' ')).toLatin1());
            return QString();
        };
        for (const QString &words : {QStringLiteral("C++"), QStringLiteral("a&b=c#d+e%20f"), QStringLiteral("100% fun"), QStringLiteral("caf\u00e9 \"red barn\""), QStringLiteral("red barn")}) {
            QCOMPARE(serverReads(jp::online::searchUrl(jp::online::Openverse, words), QStringLiteral("q")), words);
            QCOMPARE(serverReads(jp::online::searchUrl(jp::online::Commons, words), QStringLiteral("gsrsearch")), words + QStringLiteral(" filetype:bitmap"));
        }
        QVERIFY(jp::online::searchUrl(jp::online::Openverse, QStringLiteral("red barn")).toString(QUrl::FullyEncoded).contains(QStringLiteral("q=red%20barn")));
    }

    // A picture that cannot be loaded (too large, too slow, cut short, or not a
    // picture) says so in the pane; it stayed at "Downloading...", and the
    // chosen picture of the person's own was not touched.
    void onlinePicturesSayWhenAPictureFails()
    {
        const QByteArray openverse = QJsonDocument(QJsonObject{{"results", QJsonArray{QJsonObject{{"title", "Red barn"}, {"creator", "Pat"}, {"license", "by"}, {"license_version", "2.0"},
                                                                                                   {"url", "https://example.org/barn.bmp"}, {"thumbnail", "https://example.org/barn.thumb"}}}}}).toJson();
        QByteArray cut("\x89PNG\r\n\x1a\n", 8);   // sniffs as a PNG, but is cut short
        QString pictureError;
        const auto keep = jp::online::fetch;
        const auto restore = qScopeGuard([&] { jp::online::fetch = keep; });
        jp::online::fetch = [&](const QUrl &u, QObject *, const jp::online::Done &done, qint64) {
            if (u.host() == QLatin1String("api.openverse.org")) done(openverse, QString());
            else if (u.path().endsWith(QLatin1String(".bmp"))) done(pictureError.isEmpty() ? cut : QByteArray(), pictureError);
            else done(QByteArray(), QStringLiteral("no thumbnail"));
        };
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        QImage green(40, 40, QImage::Format_RGB32);
        green.fill(Qt::green);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        green.save(&buf, "PNG");
        auto mine = std::make_shared<jp::PictureItem>();
        mine->imageId = ed->doc()->addImage(png, "png");
        mine->rect = QRectF(72, 72, 100, 100);
        mine->imgRect = QRectF(0, 0, 100, 100);
        mine->altText = QStringLiteral("My family photo");
        ed->addItem(mine);
        w.showTaskPane(QStringLiteral("online"));
        auto *pane = w.findChild<jp::OnlinePicturesPane *>();
        QVERIFY(pane);
        auto shown = [&] {
            QStringList s;
            for (auto *l : pane->findChildren<QLabel *>()) s << l->text();
            return s.join(QLatin1Char('\n'));
        };
        pane->search(QStringLiteral("barn"));
        QCOMPARE(pane->results()->count(), 1);
        const size_t before = ed->surfaceItems().size();
        pane->insertButton()->click();   // cut short
        QVERIFY2(shown().contains(QStringLiteral("couldn't be loaded")), qPrintable(shown()));
        QVERIFY(!shown().contains(QStringLiteral("Downloading")));
        QCOMPARE(ed->surfaceItems().size(), before);
        QCOMPARE(mine->altText, QStringLiteral("My family photo"));
        QVERIFY(mine->caption.isEmpty());
        QVERIFY(pane->insertButton()->isEnabled());
        pictureError = QStringLiteral("It is too large.");
        pane->insertButton()->click();
        QVERIFY2(shown().contains(QStringLiteral("couldn't be downloaded: It is too large.")), qPrintable(shown()));
        QVERIFY(!shown().contains(QStringLiteral("Downloading")));
    }

    // Save as Building Block's blocks show in Insert > Page Parts, under My
    // Building Blocks, and insert from there (they were saved where no
    // gallery looked).
    void savedBuildingBlocksInsert()
    {
        jptest::TestModeGuard testMode;   // a test folder, not the real one
        QDir(jp::userBlocksDir()).removeRecursively();
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        auto box = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 72, 200, 60), QStringLiteral("Block text")));
        ed->addItem(box);
        QTimer::singleShot(0, [] {
            if (auto *d = qobject_cast<QInputDialog *>(QApplication::activeModalWidget())) {
                d->setTextValue(QStringLiteral("Pull quote"));
                d->accept();
            }
        });
        w.act(QStringLiteral("obj.saveBlock"))->trigger();
        QVERIFY(QFile::exists(QDir(jp::userBlocksDir()).filePath(QStringLiteral("Pull quote.json"))));
        jp::GalleryButton *pageParts = nullptr;
        for (auto *g : w.findChildren<jp::GalleryButton *>())
            if (g->text() == QLatin1String("Page Parts")) pageParts = g;
        QVERIFY(pageParts);
        QString id;
        for (const auto &it : pageParts->items())
            if (it.tip == QLatin1String("Pull quote") && it.group == QLatin1String("My Building Blocks")) id = it.id;
        QVERIFY(!id.isEmpty());
        const int before = int(ed->surfaceItems().size());
        Q_EMIT pageParts->activated(id);
        QCOMPARE(int(ed->surfaceItems().size()), before + 1);
        auto *made = dynamic_cast<jp::TextItem *>(ed->single());
        QVERIFY(made && made->id != box->id);
        QCOMPARE(ed->doc()->storyDoc(made->storyId)->toPlainText(), QStringLiteral("Block text"));
        QDir(jp::userBlocksDir()).removeRecursively();
    }

    // A saved building block (a file in the blocks folder, and the objects the clipboard holds) is held to counted limits: the size of the file is checked before a byte is read, and
    // the objects (with those in groups), the depth of groups, the pictures, and the stories are counted before anything is made. A block past one is refused whole, with a status
    // that says so; one within them is inserted.
    void buildingBlocksAreHeldToLimits()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::Editor ed;
        ed.setDocument(jp::Document::blank(QSizeF(612, 792)));
        QSignalSpy said(&ed, &jp::Editor::status);
        auto shapeJson = [] {
            auto shape = std::make_shared<jp::ShapeItem>();
            shape->rect = QRectF(10, 10, 20, 20);
            return shape->toJson();
        };
        auto block = [&](const QJsonArray &items, const QJsonObject &images = QJsonObject(), const QJsonObject &stories = QJsonObject()) {
            return QJsonDocument(QJsonObject{{QStringLiteral("items"), items}, {QStringLiteral("images"), images}, {QStringLiteral("stories"), stories}}).toJson(QJsonDocument::Compact);
        };
        auto inserted = [&](const QByteArray &bytes) {
            const int before = int(ed.surfaceItems().size()), told = int(said.size());
            ed.insertItemsJson(bytes, QStringLiteral("Insert Building Block"));
            return QPair<int, int>(int(ed.surfaceItems().size()) - before, int(said.size()) - told);
        };
        // A few objects: inserted, and nothing said.
        QCOMPARE(inserted(block(QJsonArray{shapeJson(), shapeJson(), shapeJson()})), (QPair<int, int>(3, 0)));
        // One object past the most, with them inside groups too.
        QJsonArray many;
        for (int i = 0; i <= jp::Editor::kMaxBlockItems; ++i) many.append(shapeJson());
        QCOMPARE(inserted(block(many)), (QPair<int, int>(0, 1)));
        QVERIFY(said.last().first().toString().contains(QStringLiteral("nothing was inserted")));
        QJsonObject group = shapeJson();
        group[QStringLiteral("type")] = QStringLiteral("group");
        QJsonArray inside;
        for (int i = 0; i < jp::Editor::kMaxBlockItems / 2 + 1; ++i) inside.append(shapeJson());
        group[QStringLiteral("children")] = inside;
        QCOMPARE(inserted(block(QJsonArray{group, group})), (QPair<int, int>(0, 1)));
        // Groups inside groups: the most deep is inserted (as one object), one deeper is refused.
        auto nested = [&](int depth) {
            QJsonObject leaf = shapeJson();
            for (int d = 1; d < depth; ++d) {
                QJsonObject g = shapeJson();
                g[QStringLiteral("type")] = QStringLiteral("group");
                g[QStringLiteral("children")] = QJsonArray{leaf};
                leaf = g;
            }
            return block(QJsonArray{leaf});
        };
        QCOMPARE(inserted(nested(jp::Editor::kMaxBlockDepth)), (QPair<int, int>(1, 0)));
        QCOMPARE(inserted(nested(jp::Editor::kMaxBlockDepth + 1)), (QPair<int, int>(0, 1)));
        // Pictures and stories, counted by their entries (empty ones: the count alone is refused).
        QJsonObject pictures, stories;
        for (int i = 0; i <= jp::Editor::kMaxBlockPictures; ++i) pictures[QString::number(i)] = QJsonObject();
        QCOMPARE(inserted(block(QJsonArray{shapeJson()}, pictures)), (QPair<int, int>(0, 1)));
        for (int i = 0; i <= jp::Editor::kMaxBlockStories; ++i) stories[QString::number(i)] = QJsonObject();
        QCOMPARE(inserted(block(QJsonArray{shapeJson()}, QJsonObject(), stories)), (QPair<int, int>(0, 1)));
        // Bytes past the most are refused without a look; damaged ones insert nothing.
        QCOMPARE(inserted(QByteArray(int(jp::Editor::kMaxBlockStructureBytes + 1), ' ')), (QPair<int, int>(0, 1)));
        QCOMPARE(inserted(QByteArray("{\"items\": [{\"type\": \"shape\"")), (QPair<int, int>(0, 0)));
        QCOMPARE(inserted(QByteArray("[1, 2, 3]")), (QPair<int, int>(0, 0)));
        // The file: one a byte past the most is not read (none of its bytes counted), one within is read whole.
        const QString small = dir.filePath(QStringLiteral("small.json")), big = dir.filePath(QStringLiteral("big.json"));
        QFile f(small);
        QVERIFY(f.open(QIODevice::WriteOnly));
        const QByteArray one = block(QJsonArray{shapeJson()});
        QCOMPARE(f.write(one), qint64(one.size()));
        f.close();
        QFile g(big);
        QVERIFY(g.open(QIODevice::WriteOnly));
        QVERIFY(g.resize(jp::Editor::kMaxBlockBytes + 1));
        g.close();
        const qint64 readBefore = jp::Editor::blockBytesReadForTest();
        const int told = int(said.size()), before = int(ed.surfaceItems().size());
        QVERIFY(ed.insertBlockFile(big, QStringLiteral("Insert Building Block")).isEmpty());
        QCOMPARE(jp::Editor::blockBytesReadForTest(), readBefore);
        QCOMPARE(int(said.size()), told + 1);
        QCOMPARE(ed.insertBlockFile(small, QStringLiteral("Insert Building Block")).size(), 1);
        QCOMPARE(jp::Editor::blockBytesReadForTest(), readBefore + one.size());
        QCOMPARE(int(ed.surfaceItems().size()), before + 1);
        QCOMPARE(int(said.size()), told + 1);
        QVERIFY(ed.insertBlockFile(dir.filePath(QStringLiteral("none.json")), QStringLiteral("Insert Building Block")).isEmpty());
        QCOMPARE(int(said.size()), told + 2);
    }

    // A 24-bit bitmap of `side` pixels square, padded with zeros to `size` bytes (its pixels are black, and what follows them is ignored): a picture of any size, made without
    // any work.
    static QByteArray bitmapOfSize(int side, qint64 size)
    {
        QByteArray b(qsizetype(size), '\0');
        const quint32 stride = quint32((side * 3 + 3) / 4 * 4);
        auto put32 = [&](int at, quint32 v) { qToLittleEndian<quint32>(v, b.data() + at); };
        b[0] = 'B';
        b[1] = 'M';
        put32(2, quint32(size));
        put32(10, 54);
        put32(14, 40);
        put32(18, quint32(side));
        put32(22, quint32(side));
        qToLittleEndian<quint16>(1, b.data() + 26);
        qToLittleEndian<quint16>(24, b.data() + 28);
        put32(34, stride * quint32(side));
        return b;
    }

    // A block of the objects `ed` has, as copied: one picture, its bytes kept apart for the tests to compare.
    static QByteArray blockOfPictures(const QVector<QByteArray> &pictures, const QStringList &formats = {})
    {
        QJsonObject images;
        QJsonArray items;
        for (int i = 0; i < pictures.size(); ++i) {
            const QString id = QStringLiteral("img%1").arg(i);
            images[id] = QJsonObject{{QStringLiteral("format"), formats.value(i, QStringLiteral("bmp"))}, {QStringLiteral("data"), QString::fromLatin1(pictures[i].toBase64())}};
            auto pic = std::make_shared<jp::PictureItem>();
            pic->rect = QRectF(10 + i, 10, 50, 50);
            pic->imageId = id;
            items.append(pic->toJson());
        }
        return QJsonDocument(QJsonObject{{QStringLiteral("items"), items}, {QStringLiteral("images"), images}, {QStringLiteral("stories"), QJsonObject()}}).toJson(QJsonDocument::Compact);
    }

    // A picture copied and pasted inside one publication: Copy writes the picture's bytes as text into the clipboard's data, so a picture up to the picture limit (kMaxPictureFile,
    // 256 MB) has to pass the block limits too. 50 MB, and a byte under the limit, are pasted whole (the same bytes); a byte over the limit is refused in words, with the document and
    // the undo steps as they were.
    void aPictureUpToThePictureLimitCopiesAndPastes()
    {
        jp::initCore();
        for (const qint64 size : {qint64(50) << 20, jp::kMaxPictureFile - 1}) {
            const QByteArray bitmap = bitmapOfSize(size > (qint64(100) << 20) ? 9000 : 3600, size);
            auto doc = jp::Document::blank(QSizeF(612, 792));
            const QString id = doc->addImage(bitmap, QStringLiteral("bmp"));
            QVERIFY2(!id.isEmpty(), qPrintable(QString::number(size)));
            auto pic = std::make_shared<jp::PictureItem>();
            pic->rect = QRectF(100, 100, 100, 100);
            pic->imageId = id;
            doc->pages[0]->items.push_back(pic);
            jp::Editor ed;
            ed.setDocument(std::move(doc));
            QSignalSpy said(&ed, &jp::Editor::status);
            ed.select(pic->id);
            ed.copy();
            ed.select(QStringList());
            const int steps = ed.undoStack()->count(), items = int(ed.surfaceItems().size());
            ed.paste();
            QVERIFY2(said.isEmpty(), qPrintable(QString::number(size)));
            QCOMPARE(int(ed.surfaceItems().size()), items + 1);
            QCOMPARE(ed.undoStack()->count(), steps + 1);
            const auto *pasted = dynamic_cast<jp::PictureItem *>(ed.surfaceItems().back().get());
            QVERIFY(pasted);
            // The same picture (one copy of its bytes: a picture already in the publication is not added twice).
            QCOMPARE(ed.doc()->images.size(), 1);
            QCOMPARE(pasted->imageId, id);
            QVERIFY(ed.doc()->images[id].bytes == bitmap);
        }
        // One byte over the limit: refused before it is decoded or added, in words, and nothing is made.
        jp::Editor ed;
        ed.setDocument(jp::Document::blank(QSizeF(612, 792)));
        QSignalSpy said(&ed, &jp::Editor::status);
        const QByteArray over = blockOfPictures({bitmapOfSize(100, jp::kMaxPictureFile + 1)});
        const int steps = ed.undoStack()->count(), items = int(ed.surfaceItems().size());
        const qint64 refused = jp::pictureRefusalsForTest();
        QVERIFY(ed.insertItemsJson(over, QStringLiteral("Paste")).isEmpty());
        QCOMPARE(said.size(), 1);
        QVERIFY(said.last().first().toString().contains(QStringLiteral("picture in that is too large")));
        QCOMPARE(int(ed.surfaceItems().size()), items);
        QCOMPARE(ed.undoStack()->count(), steps);
        QVERIFY(ed.doc()->images.isEmpty());
        QCOMPARE(jp::pictureRefusalsForTest(), refused);   // (counted from the size alone: nothing was decoded to learn it)
    }

    // The pictures of a block are held to the picture limits through the guard every picture goes through, and to a total a real page can meet: the pictures' header is judged before one
    // is added (a picture that declares more than the limits is refused, not left out of a pasted group half-made), and a catalog spread of 60 print photos copied as one group pastes.
    void pastedPicturesAreHeldToThePictureLimitsAndATotal()
    {
        jp::initCore();
        jp::Editor ed;
        ed.setDocument(jp::Document::blank(QSizeF(612, 792)));
        QSignalSpy said(&ed, &jp::Editor::status);
        auto outcome = [&](const QByteArray &block) {
            const int told = int(said.size()), items = int(ed.surfaceItems().size()), steps = ed.undoStack()->count();
            const QStringList made = ed.insertItemsJson(block, QStringLiteral("Paste"));
            return QVector<int>{int(made.size()), int(said.size()) - told, int(ed.surfaceItems().size()) - items, ed.undoStack()->count() - steps};
        };
        // A picture whose header declares more than the limits: one real picture the toolkit would decode (400 million pixels at one bit), and a header-only one of 11,586 square.
        const qint64 images = ed.doc()->images.size();
        for (const QByteArray &hostile : {monoPng(20000), headerOnlyPng(11586, 11586)}) {
            const qint64 refused = jp::pictureRefusalsForTest();
            QCOMPARE(outcome(blockOfPictures({hostile}, {QStringLiteral("png")})), (QVector<int>{0, 1, 0, 0}));
            QVERIFY(said.last().first().toString().contains(QStringLiteral("too large")));
            QCOMPARE(jp::pictureRefusalsForTest(), refused + 1);
            QCOMPARE(ed.doc()->images.size(), images);
        }
        // The same picture, refused among good ones: nothing at all is made (one of them is not half pasted).
        const QByteArray good = linkPictureBytes(QSize(30, 20), Qt::red);
        QCOMPARE(outcome(blockOfPictures({good, monoPng(20000)}, {QStringLiteral("png"), QStringLiteral("png")})), (QVector<int>{0, 1, 0, 0}));
        QCOMPARE(ed.doc()->images.size(), images);
        QCOMPARE(outcome(blockOfPictures({good}, {QStringLiteral("png")})), (QVector<int>{1, 0, 1, 1}));
        // A catalog spread: 60 photos of 8 MB each (a print photo of 5,100 by 6,600 pixels is a JPEG of 8 to 17 MB): 480 MB in all, within the total of 1 GiB, is pasted whole, each one
        // added from its header, as one step that undoes.
        QVector<QByteArray> photos;
        for (int i = 0; i < 60; ++i) photos << bitmapOfSize(1600, (qint64(8) << 20) + i);   // (a distinct picture each: the bytes after the picture differ)
        const qint64 before = ed.doc()->images.size();
        QCOMPARE(outcome(blockOfPictures(photos)), (QVector<int>{60, 0, 60, 1}));
        QCOMPARE(ed.doc()->images.size(), before + 60);
        // One more than the total allows is refused as a whole, in words.
        QVector<QByteArray> tooMany;
        for (int i = 0; i < 5; ++i) tooMany << bitmapOfSize(2000, (qint64(210) << 20) + i);   // 5 x 210 MB: 1.03 GB (the text of it is within the block's limit), each within the picture limit
        QCOMPARE(outcome(blockOfPictures(tooMany)), (QVector<int>{0, 1, 0, 0}));
        QVERIFY(said.last().first().toString().contains(QStringLiteral("add up")));
        QCOMPARE(ed.doc()->images.size(), before + 60);
    }

#ifdef Q_OS_LINUX
    // The kilobytes the kernel reports for this process under `name` (VmRSS: held now, VmHWM: the most held).
    static qint64 statusKb(const char *name)
    {
        QFile f(QStringLiteral("/proc/self/status"));
        if (!f.open(QIODevice::ReadOnly)) return 0;
        for (const QByteArray &line : f.readAll().split('\n'))
            if (line.startsWith(name)) return line.mid(int(strlen(name))).trimmed().split(' ').value(0).toLongLong();
        return 0;
    }

    // The text of a block of `count` bitmaps of `each` bytes (told apart by their last bytes), as the clipboard carries it, made one picture at a time.
    static QByteArray hugeBlock(int count, qint64 each, int side)
    {
        QJsonArray items;
        for (int i = 0; i < count; ++i) {
            auto pic = std::make_shared<jp::PictureItem>();
            pic->rect = QRectF(10 + i, 10, 50, 50);
            pic->imageId = QStringLiteral("img%1").arg(i);
            items.append(pic->toJson());
        }
        QByteArray out = "{\"items\":" + QJsonDocument(items).toJson(QJsonDocument::Compact) + ",\"images\":{";
        out.reserve(out.size() + qsizetype(count * ((each + 2) / 3 * 4 + 64)));
        for (int i = 0; i < count; ++i) {
            if (i) out += ',';
            out += "\"img" + QByteArray::number(i) + "\":{\"format\":\"bmp\",\"data\":\"";
            out += bitmapOfSize(side, each + i).toBase64();
            out += "\"}";
        }
        out += "},\"stories\":{}}";
        return out;
    }
#endif

    // The memory of a big block pasted, and of one opened from a file. Pasting a block whose pictures total 0.9 GiB (four pictures, and a catalog spread of 60 of 15 MB) must peak under
    // 3 GB, the text of it (the clipboard's own copy: 1.2 GB) and the pictures kept in the publication (0.9 GiB) included; the text is not parsed whole, each picture's text is read in
    // place and decoded to its bytes. A file whose one string under a key "data" outside the pictures is 1.4 GB is refused from its structure's size before it is parsed: its peak is
    // its own text plus 200 MB. Each is measured in a process of its own (this program, run for this one test), because a process's high-water mark only grows: it is restarted after
    // the text is made, so the figure is of the work (and the text, which the work always has beside it).
    void bigBlocksPasteAndOpenWithinTheMemoryBound()
    {
#ifndef Q_OS_LINUX
        QSKIP("The peak of the process is read from /proc.");
#else
        jp::initCore();
        const qint64 fourEach = (qint64(966367641) + 3) / 4;   // 0.9 GiB in four pictures
        const qint64 sixtyEach = qint64(15) << 20;
        const qint64 hostileBytes = qint64(1400) << 20;
        const QByteArray what = qgetenv("JP_BLOCK_CHILD");
        if (what.isEmpty()) {
            struct Run { const char *name; int made; };
            if (JP_MEMORY_CHECKED)
                qInfo("The memory bounds are not checked in the memory-checker build.");
            for (const Run &r : {Run{"paste-four", 4}, Run{"paste-sixty", 60}, Run{"open-four", 4}, Run{"open-sixty", 60}, Run{"open-hostile", 0}, Run{"copy-four", 4}, Run{"copy-sixty", 60}}) {
                QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
                env.insert(QStringLiteral("JP_BLOCK_CHILD"), QString::fromLatin1(r.name));
                QProcess run;
                run.setProcessEnvironment(env);
                run.start(QCoreApplication::applicationFilePath(), {QStringLiteral("bigBlocksPasteAndOpenWithinTheMemoryBound")});
                QVERIFY(run.waitForFinished(900000));
                const QByteArray out = run.readAllStandardOutput();
                QVERIFY2(run.exitStatus() == QProcess::NormalExit && run.exitCode() == 0, out.right(2000).constData());
                auto field = [&](const char *key) {
                    const int at = out.indexOf(key);
                    return at < 0 ? qint64(-1) : out.mid(at + int(strlen(key))).split('\n').value(0).trimmed().toLongLong();
                };
                QVERIFY2(field("BLOCK_PEAK_KB=") > 0, out.right(2000).constData());
                QCOMPARE(field("BLOCK_MADE="), qint64(r.made));
                const QString line = QStringLiteral("%1: peak %2 KB, growth %3 KB").arg(QLatin1String(r.name)).arg(field("BLOCK_PEAK_KB=")).arg(field("BLOCK_GROWTH_KB="));
                if (qstrcmp(r.name, "open-hostile") == 0) {
                    QCOMPARE(field("BLOCK_SAID="), qint64(1));
                    if (!JP_MEMORY_CHECKED)
                        QVERIFY2(field("BLOCK_GROWTH_KB=") < (hostileBytes + (qint64(200) << 20)) / 1024, qPrintable(line));
                } else {
                    QCOMPARE(field("BLOCK_SAID="), qint64(0));
                    if (!JP_MEMORY_CHECKED)
                        QVERIFY2(field("BLOCK_PEAK_KB=") < qint64(3000) * 1000 * 1000 / 1024, qPrintable(line));
                }
            }
            return;
        }
        if (what.startsWith("copy-")) {
            // Copy: the pictures (0.9 GiB) are in the publication, and the clipboard's text of them is made from them (the peak holds both, and nothing else of that size).
            const bool four = what.endsWith("-four");
            auto doc = jp::Document::blank(QSizeF(612, 792));
            QStringList ids;
            for (int i = 0; i < (four ? 4 : 60); ++i) {
                const QString id = doc->addImage(four ? bitmapOfSize(8000, fourEach + i) : bitmapOfSize(2000, sixtyEach + i), QStringLiteral("bmp"));
                QVERIFY(!id.isEmpty());
                auto pic = std::make_shared<jp::PictureItem>();
                pic->rect = QRectF(10 + i, 10, 50, 50);
                pic->imageId = id;
                doc->pages[0]->items.push_back(pic);
                ids << pic->id;
            }
            jp::Editor ed;
            ed.setDocument(std::move(doc));
            ed.select(ids);
            const qint64 held = [] { QFile r(QStringLiteral("/proc/self/clear_refs")); if (r.open(QIODevice::WriteOnly)) r.write("5"); return statusKb("VmRSS:"); }();
            ed.copy();
            printf("BLOCK_GROWTH_KB=%lld\n", static_cast<long long>(statusKb("VmHWM:") - held));
            const QMimeData *md = QApplication::clipboard()->mimeData();
            QVERIFY(md && md->hasFormat(QStringLiteral("application/x-jeffpub-items")));
            printf("BLOCK_PEAK_KB=%lld\nBLOCK_MADE=%d\nBLOCK_SAID=0\n", static_cast<long long>(statusKb("VmHWM:")), int(ids.size()));
            fflush(stdout);
            return;
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("block.json"));
        const bool open = what.startsWith("open-");
        QByteArray text;
        if (what.endsWith("-hostile")) {
            // One string of 1.4 GB under a key "data" in an object, which is not a picture.
            text = "{\"items\":[{\"data\":\"";
            text.reserve(qsizetype(hostileBytes) + 100);
            text.append(QByteArray(qsizetype(hostileBytes), 'A'));
            text += "\"}],\"images\":{},\"stories\":{}}";
        } else {
            text = what.endsWith("-four") ? hugeBlock(4, fourEach, 8000) : hugeBlock(60, sixtyEach, 2000);
        }
        if (open) {
            QFile f(file);
            QVERIFY(f.open(QIODevice::WriteOnly));
            QCOMPARE(f.write(text), qint64(text.size()));
            f.close();
            text = QByteArray();
        }
        jp::Editor ed;
        ed.setDocument(jp::Document::blank(QSizeF(612, 792)));
        QSignalSpy said(&ed, &jp::Editor::status);
        QStringList made;
        if (open) {
            const qint64 held = [] { QFile r(QStringLiteral("/proc/self/clear_refs")); if (r.open(QIODevice::WriteOnly)) r.write("5"); return statusKb("VmRSS:"); }();
            made = ed.insertBlockFile(file, QStringLiteral("Insert Building Block"));
            printf("BLOCK_GROWTH_KB=%lld\n", static_cast<long long>(statusKb("VmHWM:") - held));
        } else {
            auto *md = new QMimeData;
            md->setData(QStringLiteral("application/x-jeffpub-items"), text);
            text = QByteArray();   // (the clipboard's data is the one copy)
            QApplication::clipboard()->setMimeData(md);
            const qint64 held = [] { QFile r(QStringLiteral("/proc/self/clear_refs")); if (r.open(QIODevice::WriteOnly)) r.write("5"); return statusKb("VmRSS:"); }();
            ed.paste();
            made = ed.selection();
            printf("BLOCK_GROWTH_KB=%lld\n", static_cast<long long>(statusKb("VmHWM:") - held));
        }
        if (!what.endsWith("-hostile")) QCOMPARE(int(ed.doc()->images.size()), made.size());
        printf("BLOCK_PEAK_KB=%lld\nBLOCK_MADE=%d\nBLOCK_SAID=%d\n", static_cast<long long>(statusKb("VmHWM:")), int(made.size()), int(said.size()));
        fflush(stdout);
#endif
    }

    // Copy writes the structure and then each picture's text into one array: 60 photos and a linked picture, copied and pasted into another publication, come back with the same bytes
    // (the same pictures, the link of a linked one kept, a fill picture without a link), and the text is the form the paste reads.
    void aCopiedSelectionPastesBackWithTheSamePictures()
    {
        jp::initCore();
        auto doc = jp::Document::blank(QSizeF(612, 792));
        QStringList ids;
        QVector<QByteArray> sent;
        QTemporaryDir linkDir;
        QVERIFY(linkDir.isValid());
        const QString linkFile = linkDir.filePath(QStringLiteral("linked.bmp"));
        for (int i = 0; i < 60; ++i) {
            sent << bitmapOfSize(300, (qint64(60) << 10) + i);
            const QString id = doc->addImage(sent.last(), QStringLiteral("bmp"));
            QVERIFY(!id.isEmpty());
            if (i == 59) {
                // The last of them is linked to a file that is there.
                QFile f(linkFile);
                QVERIFY(f.open(QIODevice::WriteOnly));
                f.write(sent.last());
                f.close();
                jp::ImageData &data = doc->images[id];
                data.linked = true;
                data.sourcePath = linkFile;
                data.keepsCopy = true;
            }
            auto pic = std::make_shared<jp::PictureItem>();
            pic->rect = QRectF(10 + i, 10, 50, 50);
            pic->imageId = id;
            doc->pages[0]->items.push_back(pic);
            ids << pic->id;
        }
        // A picture used as a fill, and a picture that is linked.
        const QByteArray fillBytes = bitmapOfSize(100, 40000);
        const QString fillId = doc->addImage(fillBytes, QStringLiteral("bmp"));
        auto shape = std::make_shared<jp::ShapeItem>();
        shape->rect = QRectF(100, 300, 80, 40);
        shape->fill.imageId = fillId;
        doc->pages[0]->items.push_back(shape);
        ids << shape->id;
        jp::Editor from;
        from.setDocument(std::move(doc));
        from.select(ids);
        from.copy();
        jp::Editor to;
        to.setDocument(jp::Document::blank(QSizeF(612, 792)));
        QSignalSpy said(&to, &jp::Editor::status);
        to.paste();
        QVERIFY(said.isEmpty());
        QCOMPARE(int(to.surfaceItems().size()), 61);
        QCOMPARE(int(to.doc()->images.size()), 61);
        int found = 0;
        for (const auto &item : to.surfaceItems())
            if (const auto *pic = dynamic_cast<const jp::PictureItem *>(item.get()))
                for (const QByteArray &bytes : sent) found += to.doc()->images[pic->imageId].bytes == bytes ? 1 : 0;
        QCOMPARE(found, 60);
        bool linkKept = false;
        for (const auto &image : std::as_const(to.doc()->images)) linkKept = linkKept || (image.linked && image.sourcePath == linkFile && image.bytes == sent.last());
        QVERIFY(linkKept);
        bool fillFound = false;
        for (const auto &image : std::as_const(to.doc()->images)) fillFound = fillFound || image.bytes == fillBytes;
        QVERIFY(fillFound);
        // The text is one JSON document whose pictures are in "images".
        const QJsonObject copied = QJsonDocument::fromJson(QApplication::clipboard()->mimeData()->data(QStringLiteral("application/x-jeffpub-items"))).object();
        QCOMPARE(int(copied.value(QStringLiteral("images")).toObject().size()), 61);
        QCOMPARE(int(copied.value(QStringLiteral("items")).toArray().size()), 61);
    }

    // ---- What drawing takes (the drawing budget) ----
    // A drawing's work is counted from its parts, not by drawing it, and a filter is counted by the pixels of the part's box wherever the filter is named: on the part, in a style
    // sheet's class, in the part's style, or on a group a <use> repeats.
    static QByteArray svgOf(const QByteArray &parts, const QByteArray &defs = QByteArray())
    {
        return QByteArray("<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" width=\"100\" height=\"100\" viewBox=\"0 0 100 100\"><defs>") + defs + "</defs>" + parts + "</svg>";
    }
    static QByteArray blurFilter() { return "<filter id=\"f\"><feColorMatrix type=\"matrix\" values=\"0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 0 0 0 1 0\"/></filter>"; }
    static qint64 workOf(const QByteArray &svg, const QSize &raster = QSize(1200, 1200)) { return jp::svg::drawingWork(svg, raster, qint64(1) << 60); }

    void anSvgsDrawingWorkIsCountedWithoutDrawingIt()
    {
        jp::svg::clearDrawnImagesForTest();
        const qint64 made = jp::svg::drawnImagesMadeForTest();
        const qint64 plain = workOf(svgOf("<rect width=\"100\" height=\"100\" fill=\"#00f\"/>"));
        QVERIFY(plain >= qint64(1200) * 1200 && plain < qint64(1200) * 1200 * 11 / 10);   // (the pixels it covers)
        const qint64 seen = workOf(svgOf("<rect width=\"100\" height=\"100\" fill=\"#00f\" fill-opacity=\".5\"/>"));
        QVERIFY(seen >= qint64(1200) * 1200 * 4 && seen < qint64(1200) * 1200 * 41 / 10);   // (shows through: four times)
        // Parts outside the picture cost what they take to be passed over.
        QVERIFY(workOf(svgOf("<rect x=\"500\" width=\"100\" height=\"100\"/>")) < 10000);
        // Text counts by its letters and their size (a letter at 96 pixels: 24 microseconds and 25 nanoseconds a pixel of its size squared).
        const qint64 text = workOf(svgOf("<text x=\"0\" y=\"30\" font-size=\"8\">abcdefghij</text>"));
        QVERIFY(text >= qint64(10) * (24000 + 25 * 96 * 96) && text < qint64(10) * (24000 + 25 * 96 * 96) + 400000);
        // A count ends as soon as the limit is passed.
        QByteArray many;
        for (int i = 0; i < 3000; ++i) many += "<rect width=\"100\" height=\"100\"/>";
        const qint64 stopped = jp::svg::drawingWork(svgOf(many), QSize(1200, 1200), 5 * plain);
        QVERIFY(stopped > 5 * plain && stopped < 8 * plain);
        QCOMPARE(jp::svg::drawnImagesMadeForTest(), made);   // (nothing was drawn for any of this)
    }

    void aFilterIsCountedWhereverItIsNamed()
    {
        const qint64 one = workOf(svgOf("<rect width=\"100\" height=\"100\" filter=\"url(#f)\"/>", blurFilter()));
        QVERIFY(one > qint64(1200) * 1200 * 80);   // (the part's box and a tenth of it round, at 80 nanoseconds a pixel)
        auto near = [&](qint64 w, int times) { return w > one * times * 9 / 10 && w < one * times * 12 / 10; };
        QByteArray uses, classed, styled, grouped;
        for (int i = 0; i < 40; ++i) {
            uses += "<use xlink:href=\"#g\"/>";
            classed += "<rect class=\"f\" width=\"100\" height=\"100\"/>";
            styled += "<rect style=\"fill:red;filter:url(#f)\" width=\"100\" height=\"100\"/>";
            grouped += "<rect width=\"100\" height=\"100\" filter=\"url(#f)\"/>";
        }
        const QByteArray sheet = "<style>.f { filter: url(#f); }</style>";
        QVERIFY(near(workOf(svgOf("<rect class=\"f\" width=\"100\" height=\"100\"/>", blurFilter() + sheet)), 1));
        QVERIFY(near(workOf(svgOf("<rect style=\"filter:url(#f)\" width=\"100\" height=\"100\"/>", blurFilter())), 1));
        QVERIFY(near(workOf(svgOf("<use xlink:href=\"#g\"/>", blurFilter() + "<g id=\"g\" filter=\"url(#f)\"><rect width=\"100\" height=\"100\"/></g>")), 1));
        // Forty of each are more than a drawing may take, however they are named.
        const QByteArray group = blurFilter() + "<g id=\"g\" filter=\"url(#f)\"><rect width=\"100\" height=\"100\"/></g>";
        QVERIFY(workOf(svgOf(grouped, blurFilter())) > jp::svg::kMostDrawingWork);
        QVERIFY(workOf(svgOf(classed, blurFilter() + sheet)) > jp::svg::kMostDrawingWork);
        QVERIFY(workOf(svgOf(styled, blurFilter())) > jp::svg::kMostDrawingWork);
        QVERIFY(workOf(svgOf(uses, group)) > jp::svg::kMostDrawingWork);
        QVERIFY(!jp::svg::drawsWithin(svgOf(uses, group), QSize(1200, 1200)));
        // A filter over a small part costs for that part: an icon with 14 small ones is drawn (nothing is counted for how many).
        QByteArray small;
        for (int i = 0; i < 14; ++i) small += "<rect x=\"" + QByteArray::number(i * 6) + "\" y=\"2\" width=\"5\" height=\"5\" filter=\"url(#f)\"/>";
        QVERIFY(workOf(svgOf(small, blurFilter())) < qint64(1200) * 1200 * 80 / 4);
        QVERIFY(jp::svg::drawsWithin(svgOf(small, blurFilter()), QSize(1200, 1200)));
        bool refused = true;
        QVERIFY(!jp::svg::drawnImage(svgOf(small, blurFilter()), QSize(1200, 1200), &refused).isNull());
        QVERIFY(!refused);
        // A filter or a mask over more pixels than the renderer makes is left out by it, and costs nothing.
        QVERIFY(workOf(svgOf("<rect x=\"-950\" y=\"-950\" width=\"2000\" height=\"2000\" filter=\"url(#f)\"/>", blurFilter())) < 10000000);   // (the part is in view: only its own pixels)
    }

    // A drawing past the budget is not drawn, and is not lost: its bytes are the publication's as they were, through save and open, and a placeholder with words stands in its place.
    void aDrawingPastItsBudgetKeepsItsBytesAndShowsAPlaceholder()
    {
        jp::initCore();
        QByteArray grouped;
        for (int i = 0; i < 40; ++i) grouped += "<rect width=\"100\" height=\"100\" filter=\"url(#f)\"/>";
        const QByteArray svg = svgOf(grouped, blurFilter());
        QVERIFY(jp::svgIsSafe(svg));   // (it is safe: only too much to draw)
        {
            // Drawn straight to a painter (print, PDF, a graphic in a text document): nothing is drawn, and the caller is told so.
            QSvgRenderer renderer(svg);
            QImage image(1200, 1200, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            QVERIFY(!jp::svg::paint(renderer, svg, &painter, QRectF(0, 0, 1200, 1200)));
            painter.end();
            QCOMPARE(image.pixelColor(600, 600).alpha(), 0);
        }
        auto doc = jp::Document::blank(QSizeF(612, 792));
        const QString id = doc->addImage(svg, QStringLiteral("svg"));
        QVERIFY(!id.isEmpty());
        QCOMPARE(doc->images.value(id).bytes, svg);
        auto pic = std::make_shared<jp::PictureItem>();
        pic->rect = QRectF(50, 50, 200, 200);
        pic->imgRect = QRectF(QPointF(0, 0), pic->rect.size());
        pic->imageId = id;
        doc->pages[0]->items.push_back(pic);
        QVERIFY(!doc->pictureTooComplex(id));   // (not found so until it is drawn)
        QVERIFY(doc->image(id).isNull());
        QVERIFY(doc->pictureTooComplex(id));
        QVERIFY(doc->takeTooComplexNotice());
        QVERIFY(!doc->takeTooComplexNotice());   // (said once)
        QVERIFY(doc->image(id).isNull());
        QVERIFY(!doc->takeTooComplexNotice());
        for (const bool output : {false, true}) {
            jp::LayoutCache cache;
            jp::PaintContext ctx;
            ctx.doc = doc.get();
            ctx.cache = &cache;
            ctx.opt.output = output;
            QImage page(612, 792, QImage::Format_RGB32);
            page.fill(Qt::white);
            QPainter p(&page);
            jp::Renderer::paintPage(&p, ctx, 0);
            p.end();
            QCOMPARE(page.pixelColor(54, 54), QColor(236, 236, 236));   // (the placeholder's gray, in its frame)
            QCOMPARE(page.pixelColor(300, 300), QColor(Qt::white));
            int dark = 0;
            for (int y = 150; y < 250; ++y)
                for (int x = 50; x < 250; ++x) dark += qGray(page.pixel(x, y)) < 200 ? 1 : 0;
            QVERIFY(dark > 30);   // (its mark and its words)
        }
        // Save and open (through the program's own path): the bytes come back as they were, and the picture is still not drawn.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("big.jpub"));
        QString error;
        QVERIFY2(jp::savePublication(*doc, file, QImage(), &error), qPrintable(error));
        const auto again = jp::loadPublication(file, &error);
        QVERIFY2(again, qPrintable(error));
        QCOMPARE(again->images.size(), qsizetype(1));
        QCOMPARE(again->images.cbegin()->bytes, svg);
        QVERIFY(again->image(again->images.cbegin().key()).isNull());
        QVERIFY(again->pictureTooComplex(again->images.cbegin().key()));
    }

    // Decode work (Dec 1, 2026): a JPEG's scans each pass over every pixel, so a picture of moderate size that repeats its scan thousands of times takes minutes to decode while its memory is small.
    // The test makes one from a flat picture's scan, with the scan repeated, and an EXIF-like segment that holds a scan marker of its own (not counted).
    static QByteArray scanBombJpeg(int side, int copies)
    {
        QImage flat(side, side, QImage::Format_RGB32);
        flat.fill(QColor(120, 130, 140));
        QByteArray one;
        QBuffer out(&one);
        out.open(QIODevice::WriteOnly);
        if (!flat.save(&out, "JPEG", 50)) return QByteArray();
        const qsizetype sos = one.indexOf(QByteArray("\xFF\xDA", 2));
        const qsizetype eoi = one.lastIndexOf(QByteArray("\xFF\xD9", 2));
        if (sos < 0 || eoi < sos) return QByteArray();
        QByteArray exif = QByteArray("Exif\0\0", 6) + QByteArray("\xFF\xD8\xFF\xDA\x00\x02\xFF\xD9", 8);
        QByteArray segment("\xFF\xE1", 2);
        segment.append(char((exif.size() + 2) >> 8)).append(char((exif.size() + 2) & 0xFF)).append(exif);
        QByteArray bytes = one.left(2) + segment + one.mid(2, sos - 2);
        const QByteArray scan = one.mid(sos, eoi - sos);
        for (int i = 0; i < copies; ++i) bytes += scan;
        return bytes + QByteArray("\xFF\xD9", 2);
    }

    // A progressive JPEG of a flat picture whose set of scans is repeated `repeats` times (the work counted from the header is then the scans times the pixels, and the toolkit really decodes
    // each one, as a baseline picture's repeats are not). The count of scans of one set is given back in `each`.
    static QByteArray progressiveScanBombJpeg(int side, qint64 repeats, int *each = nullptr)
    {
        QImage flat(side, side, QImage::Format_RGB32);
        flat.fill(QColor(120, 130, 140));
        QByteArray one;
        QBuffer out(&one);
        out.open(QIODevice::WriteOnly);
        QImageWriter writer(&out, "JPEG");
        writer.setQuality(50);
        writer.setProgressiveScanWrite(true);
        if (!writer.write(flat)) return QByteArray();
        const qsizetype sos = one.indexOf(QByteArray("\xFF\xDA", 2)), eoi = one.lastIndexOf(QByteArray("\xFF\xD9", 2));
        if (sos < 0 || eoi < sos) return QByteArray();
        const QByteArray scans = one.mid(sos, eoi - sos);
        if (each) *each = int(scans.count(QByteArray("\xFF\xDA", 2)));
        QByteArray bytes = one.left(sos);
        for (qint64 i = 0; i < repeats; ++i) bytes += scans;
        return bytes + QByteArray("\xFF\xD9", 2);
    }

    void aPictureThatTakesTooMuchWorkToDecodeIsKeptAndShownAsAGrayBox()
    {
        jp::initCore();
        const int side = 1000;
        const int limitCopies = int(jp::kMaxPictureWork / (qint64(side) * side));   // 2,500 scans of a 1,000-pixel square
        const QByteArray fine = scanBombJpeg(side, 3);
        const QByteArray slow = scanBombJpeg(side, limitCopies + 2);
        QVERIFY(!fine.isEmpty() && !slow.isEmpty());
        QBuffer fineBuffer, slowBuffer;
        fineBuffer.setData(fine);
        slowBuffer.setData(slow);
        fineBuffer.open(QIODevice::ReadOnly);
        slowBuffer.open(QIODevice::ReadOnly);
        QCOMPARE(jp::pictureScanCount(&fineBuffer), 3);                 // (the scan marker inside the EXIF-like segment is not one)
        QCOMPARE(jp::pictureScanCount(&slowBuffer), limitCopies + 2);
        QCOMPARE(fineBuffer.pos(), qint64(0));                         // (left where it was)
        QVERIFY(!jp::pictureHeaderOf(fine).tooSlow());
        QVERIFY(jp::pictureHeaderOf(slow).tooSlow());
        QCOMPARE(jp::pictureHeaderOf(slow).scanWork, qint64(side) * side * (limitCopies + 2));
        QVERIFY(!jp::pictureHeaderOf(slow).tooBig());                   // (a size the limits allow: memory is not what it takes)
        // Every door that decodes: nothing is decoded for it, and it is counted.
        qint64 slowRefused = jp::pictureSlowRefusalsForTest(), decodedBytes = jp::pictureDecodedBytesForTest();
        QVERIFY(jp::decodePictureWithinLimits(slow).isNull());
        QVERIFY(jp::decodePictureWithinLimits(slow, nullptr, QSize(100, 100)).isNull());
        QCOMPARE(jp::pictureSlowRefusalsForTest(), slowRefused + 2);
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);
        QCOMPARE(jp::checkPictureBytes(slow), jp::PictureRefusal::None);   // (kept: its bytes are the person's)
        // In a publication: kept as it is, a gray box with words stands in, once told, the same through save and open.
        auto doc = jp::Document::blank(QSizeF(612, 792));
        const QString id = doc->addImage(slow, QStringLiteral("jpg"));
        QVERIFY(!id.isEmpty());
        QCOMPARE(doc->images.value(id).bytes, slow);
        auto pic = std::make_shared<jp::PictureItem>();
        pic->rect = QRectF(50, 50, 200, 200);
        pic->imgRect = QRectF(QPointF(0, 0), pic->rect.size());
        pic->imageId = id;
        doc->pages[0]->items.push_back(pic);
        decodedBytes = jp::pictureDecodedBytesForTest();
        const qint64 decodes = jp::pictureDecodesForTest();
        QVERIFY(doc->image(id).isNull());
        QVERIFY(doc->pictureTooComplex(id));
        QCOMPARE(doc->tooComplexPictureCount(), 1);
        QVERIFY(doc->takeTooComplexNotice());
        QVERIFY(!doc->takeTooComplexNotice());                          // (said once)
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);       // (nothing was decoded to learn it)
        QCOMPARE(jp::pictureDecodesForTest(), decodes);
        for (const bool output : {false, true}) {
            jp::LayoutCache cache;
            jp::PaintContext ctx;
            ctx.doc = doc.get();
            ctx.cache = &cache;
            ctx.opt.output = output;
            QImage page(612, 792, QImage::Format_RGB32);
            page.fill(Qt::white);
            QPainter p(&page);
            jp::Renderer::paintPage(&p, ctx, 0);
            p.end();
            QCOMPARE(page.pixelColor(54, 54), QColor(236, 236, 236));   // (the placeholder's gray, in its frame)
            QCOMPARE(page.pixelColor(300, 300), QColor(Qt::white));
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("slow.jpub"));
        QString error;
        QVERIFY2(jp::savePublication(*doc, file, QImage(), &error), qPrintable(error));
        const auto again = jp::loadPublication(file, &error);
        QVERIFY2(again, qPrintable(error));
        QCOMPARE(again->images.size(), qsizetype(1));
        QCOMPARE(again->images.cbegin()->bytes, slow);
        QCOMPARE(again->tooComplexPictureCount(), 1);                   // (counted from the header: the print and export question names it)
        QVERIFY(again->image(again->images.cbegin().key()).isNull());
        QVERIFY(again->pictureTooComplex(again->images.cbegin().key()));
        // The same picture with its one scan is decoded and shown.
        const QString fineId = doc->addImage(scanBombJpeg(side, 1), QStringLiteral("jpg"));
        QVERIFY(!fineId.isEmpty());
        QVERIFY(!doc->image(fineId).isNull());
        QVERIFY(!doc->pictureTooComplex(fineId));
    }

    // ---- Dec 1, 2026 (fix round): the scan counter follows the decoder's own marker reading ----
    static int scansIn(QIODevice *device)
    {
        device->open(QIODevice::ReadOnly);
        return jp::pictureScanCount(device);
    }
    static int scansIn(const QByteArray &bytes)
    {
        QBuffer in;
        in.setData(bytes);
        return scansIn(&in);
    }

    static JpegParts jpegParts(int side)
    {
        // (a progressive picture: it may hold several scans, and repeating them still decodes)
        QImage grain(side, side, QImage::Format_RGB32);
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x) grain.setPixel(x, y, qRgb(x * 4 & 255, y * 4 & 255, (x * y) & 255));
        QByteArray one;
        QBuffer out(&one);
        out.open(QIODevice::WriteOnly);
        QImageWriter writer(&out, "JPEG");
        writer.setQuality(60);
        writer.setProgressiveScanWrite(true);
        JpegParts p;
        if (!writer.write(grain)) return p;
        const qsizetype sos = one.indexOf(QByteArray("\xFF\xDA", 2));
        const qsizetype eoi = one.lastIndexOf(QByteArray("\xFF\xD9", 2));
        p.head = one.left(sos);
        p.scan = one.mid(sos, eoi - sos);
        p.scans = int(p.scan.count(QByteArray("\xFF\xDA", 2)));
        p.frame = p.head.mid(p.head.indexOf(QByteArray("\xFF\xC2", 2)), 19);
        return p;
    }

    // The counter's answer beside what the decoder does with the same bytes (read from its source and measured with the decoder library on made files, Dec 1, 2026): where the decoder skips, the count
    // goes on; where it gives up, the count stops; where it cannot be followed, the answer is "too many". Each row is one made file; the rows that fail are listed together.
    void theScanCountFollowsTheDecodersOwnMarkerReading()
    {
        jp::initCore();
        const JpegParts p = jpegParts(64);
        QCOMPARE(p.frame.size(), 19);
        QCOMPARE(int(uchar(p.frame.at(3))), 17);
        QVERIFY(p.scans >= 3);
        const int k = p.scans, n = 3;
        auto made = [&](const QByteArray &afterStart, const QByteArray &beforeScans, const QByteArray &between, int copies) {
            QByteArray b = p.head.left(2) + afterStart + p.head.mid(2) + beforeScans;
            for (int i = 0; i < copies; ++i) b += p.scan + between;
            return b + QByteArray("\xFF\xD9", 2);
        };
        const QByteArray end("\xFF\xD9", 2);
        QStringList wrong;
        auto row = [&](const char *name, const QByteArray &file, int want) {
            const int got = scansIn(file);
            if (got != want) wrong << QStringLiteral("%1: %2 (wanted %3)").arg(QLatin1String(name)).arg(got).arg(want);
        };
        row("plain", made({}, {}, {}, n), n * k);
        // A segment length of 0 or 1 holds no body: the decoder goes on right after the length (and the file still decodes).
        const QByteArray zero = made(QByteArray("\xFF\xE0\x00\x00", 4), {}, {}, n), one = made(QByteArray("\xFF\xFE\x00\x01", 4), {}, {}, n);
        QVERIFY(!QImage::fromData(zero).isNull());
        QVERIFY(!QImage::fromData(one).isNull());
        row("length 0 after the start", zero, n * k);
        row("length 1 after the start", one, n * k);
        row("length 1 between scans", made({}, {}, QByteArray("\xFF\xFE\x00\x01", 4), n), n * k);
        // Parameterless markers and fill bytes are passed over; so is data that is not a marker.
        row("restart and 0x01 markers between scans", made({}, {}, QByteArray("\xFF\x01\xFF\xD3", 4), n), n * k);
        row("fill bytes before the scans", made({}, QByteArray(300, char(0xFF)), {}, n), n * k);
        row("stuffed zeros before the scans", made({}, QByteArray("\xFF\x00\xFF\x00", 4), {}, n), n * k);
        row("garbage between segments", made({}, QByteArray("\x12\x34\x56", 3), {}, n), n * k);
        // More markers than the counter will follow: too many, never 0.
        QByteArray padded(2 * ((1 << 22) + 10), char(0xFF));
        for (qsizetype i = 1; i < padded.size(); i += 2) padded[i] = char(0xD0);
        row("4.2 million padding markers", made(padded, {}, {}, n), jp::kPictureScansTooMany);
        // The decoder gives up here, and so does the count.
        QByteArray second = p.frame;
        second[5] = char(0x23);                                   // a frame header of another size
        row("a second frame header after 3 scans", p.head + p.scan + second + p.scan.repeated(2) + end, k);
        row("a second start after 3 scans", p.head + p.scan + QByteArray("\xFF\xD8", 2) + p.scan.repeated(2) + end, k);
        row("an unknown marker after 3 scans", p.head + p.scan + QByteArray("\xFF\xF0\x00\x04xx", 6) + p.scan.repeated(2) + end, k);
        row("an end marker after 3 scans", p.head + p.scan + end + p.scan.repeated(2) + end, k);
        row("a scan before any frame header", QByteArray("\xFF\xD8", 2) + p.scan.repeated(2) + p.head.mid(2) + end, 0);
        // A stray marker inside the data of a scan, with a restart interval: the decoder passes over it, and the scans after it are decoded.
        QByteArray stray = p.scan;
        stray.insert(14, QByteArray("\xFF\x05", 2));
        row("a stray marker in scan data with a restart interval", p.head + QByteArray("\xFF\xDD\x00\x04\x00\x01", 6) + stray + p.scan.repeated(n - 1) + end, n * k);
        if (!wrong.isEmpty()) QFAIL(qPrintable(wrong.join(QStringLiteral("; "))));
    }

    // A file of fill bytes is read in blocks, not a byte at a time with a seek for each (12.9 seconds for 8 MB before): counted by the reads the device is asked for, never by a clock.
    void aFileOfFillBytesIsReadInBlocks()
    {
        struct Counting : QBuffer {
            qint64 reads = 0;
            qint64 readData(char *data, qint64 max) override
            {
                ++reads;
                return QBuffer::readData(data, max);
            }
        };
        const JpegParts p = jpegParts(64);
        auto filled = [&](qsizetype fill) { return p.head + QByteArray(fill, char(0xFF)) + p.scan.repeated(3) + QByteArray("\xFF\xD9", 2); };
        for (const qsizetype fill : {qsizetype(3) << 20, qsizetype(8) << 20}) {
            Counting in;
            in.setData(filled(fill));
            const int scans = scansIn(&in);
            QCOMPARE(scans, fill > jp::kMaxPictureSkippedBytes ? jp::kPictureScansTooMany : 3 * p.scans);   // (fill past what a file may have is answered "too many")
            QVERIFY2(in.reads <= in.size() / 32768 + 100, qPrintable(QString::number(in.reads)));
        }
    }

    // A picture of a few pixels that repeats its scan costs the decoder about the work of 65,536 pixels for each scan (its tables and markers), so millions of scans of a tiny picture are not cheap.
    void aTinyPictureWithThousandsOfScansIsTooSlow()
    {
        jp::initCore();
        const int scans = int(jp::kMaxPictureWork / jp::kMinScanWork) + 2;   // 38,148
        const QByteArray tiny = scanBombJpeg(16, scans);
        QVERIFY(!tiny.isEmpty());
        QVERIFY(tiny.size() < (4 << 20));
        const jp::PictureHeader h = jp::pictureHeaderOf(tiny);
        QCOMPARE(h.scanWork, jp::kMinScanWork * scans);
        QVERIFY(h.work >= h.scanWork && h.work - h.scanWork <= jp::kPictureBytePasses * tiny.size());
        QVERIFY(h.tooSlow());
        QVERIFY(!jp::pictureHeaderOf(scanBombJpeg(16, 50)).tooSlow());
    }

    // ---- Dec 1, 2026 (fix round 3): the work holds decode time and memory, not just passes over the pixels ----
    // A JPEG that is a frame header and its scan headers only (nothing to decode, which no decode is asked of here): a frame of `w` by `h` with `components` components, the first sampled `sampling`
    // (high nibble across, low down; the others 1 by 1), and `scans` scans of one byte each.
    static QByteArray syntheticProgressiveJpeg(int w, int h, int components, int sampling, int scans)
    {
        QByteArray b("\xFF\xD8", 2);
        b.append("\xFF\xC2", 2).append(char(0)).append(char(8 + 3 * components)).append(char(8)).append(char(h >> 8)).append(char(h & 255)).append(char(w >> 8)).append(char(w & 255)).append(char(components));
        for (int c = 0; c < components; ++c) b.append(char(c + 1)).append(char(c == 0 ? sampling : 0x11)).append(char(0));
        const QByteArray scan("\xFF\xDA\x00\x08\x01\x01\x00\x01\x3F\x00\x00", 11);
        for (int i = 0; i < scans; ++i) b += scan;
        return b + QByteArray("\xFF\xD9", 2);
    }
    // The header's account of `bytes` as if the file were `stated` bytes long.
    static jp::PictureHeader headerWithFileSize(const QByteArray &bytes, qint64 stated)
    {
        StatedSizeBuffer device;
        device.setData(bytes);
        device.stated = stated;
        device.open(QIODevice::ReadOnly);
        QImageReader reader(&device);
        reader.setAutoTransform(true);
        return jp::pictureHeaderOf(reader);
    }

    // The five files that each held every limit of the round before and still took 5.6 to 9.8 seconds of one processor and up to 1.5 GB (measured on made files): the pictures' size, the scans, and
    // the bytes of the file, as the header judgement sees them. Each is refused as too slow; with the file's bytes not counted, none is.
    void aJpegWhoseBytesAreMostOfItsDecodeWorkIsRefusedFromItsHeader()
    {
        jp::initCore();
        struct Case { const char *what; int w, h, components, scans; qint64 bytes; };
        const Case cases[] = {{"11,500 square color, 14 scans, 217 MB", 11500, 11500, 3, 14, 217000000},
                              {"11,500 square color, 16 scans, 98 MB", 11500, 11500, 3, 16, 98000000},
                              {"14,142 square gray, 12 scans, 79 MB", 14142, 14142, 1, 12, 79000000},
                              {"256 square color, 38,000 scans, 205 MB", 256, 256, 3, 38000, 205000000},
                              {"512 square color, 6,870 scans, 255 MB", 512, 512, 3, 6870, 255000000}};
        for (const Case &c : cases) {
            const QByteArray bytes = syntheticProgressiveJpeg(c.w, c.h, c.components, 0x11, c.scans);
            const jp::PictureHeader h = headerWithFileSize(bytes, c.bytes);
            QVERIFY2(h.size == QSize(c.w, c.h), c.what);
            QCOMPARE(h.work, jp::jpegDecodeWork(qint64(c.w) * c.h, c.scans, c.bytes - bytes.size() + c.scans));   // (the scans' data: the file less its segments, one byte of data in each scan here)
            QVERIFY2(h.scanWork <= 2500LL * 1000 * 1000, c.what);   // (the passes alone were under the limit of the round before)
            QVERIFY2(h.tooSlow(), c.what);
            QVERIFY2(headerWithFileSize(bytes, 0).work < jp::kMaxPictureWork, c.what);   // (the work with no bytes is under it)
        }
        // The same sizes at the bytes and scans of a real photograph are taken: a made progressive header of 24, 50, and 100 megapixels (and 100 megapixels of full-size color) at the scans and bytes of a
        // quality 90 photo, 4:2:0 sampling except the last, neither too slow nor too big.
        struct Photo { int w, h, sampling; qint64 bytes; };
        for (const Photo &p : {Photo{6005, 3996, 0x22, 6000000}, Photo{8668, 5767, 0x22, 12000000}, Photo{12259, 8156, 0x22, 40000000}, Photo{10000, 10000, 0x11, 42000000}}) {
            const jp::PictureHeader h = headerWithFileSize(syntheticProgressiveJpeg(p.w, p.h, 3, p.sampling, 10), p.bytes);
            QVERIFY2(h.size == QSize(p.w, p.h), "size");
            QVERIFY2(!h.tooSlow(), qPrintable(QString::number(h.work)));
            QVERIFY2(!h.tooBig(), qPrintable(QString::number(h.peakBytes)));
        }
        // The bytes alone: a one-scan picture of a million pixels whose scan holds 61 MB (made in memory) is kept and drawn as a gray box, never decoded.
        QByteArray heavy = syntheticProgressiveJpeg(1000, 1000, 3, 0x11, 1);
        heavy.insert(heavy.size() - 2, QByteArray(61 * 1000 * 1000, '\x55'));
        const jp::PictureHeader h = jp::pictureHeaderOf(heavy);
        QCOMPARE(h.scanWork, qint64(1000) * 1000);
        QCOMPARE(h.work, jp::jpegDecodeWork(1000 * 1000, 1, 61 * 1000 * 1000 + 1));
        QVERIFY(h.tooSlow());
        const qint64 decodes = jp::pictureDecodesForTest(), slow = jp::pictureSlowRefusalsForTest();
        QVERIFY(jp::decodePictureWithinLimits(heavy).isNull());
        QCOMPARE(jp::pictureDecodesForTest(), decodes);
        QCOMPARE(jp::pictureSlowRefusalsForTest(), slow + 1);
        heavy.truncate(heavy.size() - 61 * 1000 * 1000 + 3000000);   // (a 3 MB scan of the same: taken)
        QVERIFY(!jp::pictureHeaderOf(heavy).tooSlow());
        // Bytes that are not a scan's data are not decode work: a color profile of 65 MB in segments (a made file) leaves the work what its pixels and scans make it.
        QByteArray profiled = syntheticProgressiveJpeg(1000, 1000, 3, 0x11, 1);
        QByteArray segments;
        for (int i = 0; i < 1000; ++i) segments += QByteArray("\xFF\xE2\xFF\xFF", 4) + QByteArray(65533, '\x01');
        profiled.insert(2, segments);
        QVERIFY(profiled.size() > 65 * 1000 * 1000);
        const jp::PictureHeader p = jp::pictureHeaderOf(profiled);
        QCOMPARE(p.size, QSize(1000, 1000));
        QVERIFY(p.work - p.scanWork <= 100 * jp::kPictureBytePasses);
        QVERIFY(!p.tooSlow());
    }

    // A JPEG with more than one scan keeps its coefficients (two bytes each) beside the picture until the last scan: 6 bytes a pixel for three full-size components, 3 for the usual sampling, 2 for gray
    // (measured 5.5, 2.7, and 1.9). The peak the limit holds to is the larger of that with the picture, and the copies a document makes: full-size color is the one that this changes.
    void aJpegWithSeveralScansHoldsItsCoefficientsInThePeak()
    {
        jp::initCore();
        const QByteArray manyScans = syntheticProgressiveJpeg(11000, 11000, 3, 0x11, 3), oneScan = syntheticProgressiveJpeg(11000, 11000, 3, 0x11, 1);
        const jp::PictureHeader several = headerWithFileSize(manyScans, 1000000), single = headerWithFileSize(oneScan, 1000000);
        QCOMPARE(several.heldBytes, qint64(11000) * 11000 * 4);
        QCOMPARE(single.peakBytes, several.heldBytes * 2);   // (one scan keeps no coefficients: the picture and its second copy)
        QCOMPARE(several.peakBytes, several.heldBytes + 3 * 1375LL * 1375 * 128);   // (1,375 blocks of 64 coefficients across and down in each of three components, two bytes each)
        QVERIFY(several.tooBig());      // 484 MB and 726 MB: 1.2 GB
        QVERIFY(!single.tooBig());      // 968 MB
        // At 10,000 pixels square the same file (400 MB and 600 MB) is within the limit, and the usual sampling and gray never pass the second copy.
        QVERIFY(!headerWithFileSize(syntheticProgressiveJpeg(10000, 10000, 3, 0x11, 3), 1000000).tooBig());
        QCOMPARE(headerWithFileSize(syntheticProgressiveJpeg(10000, 10000, 3, 0x11, 3), 1000000).peakBytes, qint64(1000000000));
        QCOMPARE(headerWithFileSize(syntheticProgressiveJpeg(12000, 9000, 3, 0x22, 3), 1000000).peakBytes, qint64(12000) * 9000 * 8);
        QCOMPARE(headerWithFileSize(syntheticProgressiveJpeg(14000, 9000, 1, 0x11, 3), 1000000).peakBytes, qint64(14000) * 9000 * 5);
    }

    // A source that can't be read back and forth can't have its scans counted: it counts as too many, so a picture read from one is refused as too slow, never taken for one pass.
    void aSourceThatCannotBeCountedFromIsTooSlow()
    {
        jp::initCore();
        const QByteArray bytes = syntheticProgressiveJpeg(100, 100, 3, 0x11, 3);
        SequentialBuffer sequential;
        sequential.setData(bytes);
        sequential.open(QIODevice::ReadOnly);
        QCOMPARE(jp::pictureScanCount(&sequential), jp::kPictureScansTooMany);
        QBuffer closed;
        closed.setData(bytes);
        QCOMPARE(jp::pictureScanCount(&closed), jp::kPictureScansTooMany);
        QCOMPARE(jp::pictureScanCount(nullptr), jp::kPictureScansTooMany);
        QBuffer open;
        open.setData(bytes);
        open.open(QIODevice::ReadOnly);
        QCOMPARE(jp::pictureScanCount(&open), 3);
    }

    // A page with one picture stored as a JPEG stream of `jpeg`, drawn over the page (`filter` is the stream's filter entry, `many` more copies of the picture beside it).
    static QByteArray pictureOnPagePdf(const QByteArray &jpeg, const QByteArray &filter = "/DCTDecode", int draws = 1)
    {
        QByteArray content;
        for (int i = 0; i < draws; ++i) content += "q 200 0 0 100 0 0 cm /Im Do Q\n";
        return pdfOf({"<< /Type /Catalog /Pages 2 0 R >>", "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
                      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Resources << /XObject << /Im 5 0 R >> >> /Contents 4 0 R >>", streamOf("", content),
                      streamOf("/Type /XObject /Subtype /Image /Width 16 /Height 16 /ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter " + filter, jpeg)});
    }

    // The PDF library decodes a picture stored as JPEG with its own decoder, which never meets the picture counter: a page's drawing work holds the picture's scans and bytes by the same formula
    // (a 3,000-pixel gray square of 480 scans took 1.75 seconds to draw against 0.06), so a page of a picture past what it may take is not drawn.
    void aPdfPageWithAPictureOfManyScansIsCountedAndNotDrawn()
    {
        jp::initCore();
        const QSize px(1200, 600);
        const QByteArray slow = scanBombJpeg(16, 150000), fine = scanBombJpeg(16, 1);   // 9,800 million pixel-passes, and one
        QVERIFY(!slow.isEmpty() && !fine.isEmpty());
        const jp::PdfDocument heavy(pictureOnPagePdf(slow)), light(pictureOnPagePdf(fine));
        QVERIFY(heavy.isValid() && light.isValid());
        const jp::PdfPageCost cost = heavy.pageCost(0, px);
        QCOMPARE(cost.jpegBytes, double(slow.size()));
        QCOMPARE(cost.jpegWork, double(jp::pictureHeaderOf(slow).work) * 0.5);
        QVERIFY(heavy.drawingWork(0, px) > jp::kMostPageWork);
        QVERIFY(heavy.render(0, px).isNull());                 // (nothing drawn)
        QCOMPARE(light.pageCost(0, px).jpegBytes, double(fine.size()));
        QVERIFY(light.drawingWork(0, px) < jp::kMostPageWork / 100);
        QVERIFY(!light.render(0, px).isNull());
        // Behind another filter (the stream as hex text) it is the same picture.
        const jp::PdfDocument hexed(pictureOnPagePdf(slow.toHex() + ">", "[/ASCIIHexDecode /DCTDecode]"));
        QVERIFY(hexed.isValid());
        QCOMPARE(hexed.pageCost(0, px).jpegWork, cost.jpegWork);
        QVERIFY(hexed.render(0, px).isNull());
        // A picture that is not a JPEG adds nothing.
        const jp::PdfDocument flate(pictureOnPagePdf(qCompress(QByteArray(16 * 16 * 3, 'x')).mid(4), "/FlateDecode"));
        QCOMPARE(flate.pageCost(0, px).jpegBytes, 0.0);
        // The same picture drawn again and again is read each time, to the page's limit of bytes read, and a page that passes it is counted as past what a page may take.
        const QByteArray megabyte = scanBombJpeg(16, 100000);
        QVERIFY(megabyte.size() > 500000 && megabyte.size() < 2000000);
        const int draws = int(jp::kMostPageJpegBytes / megabyte.size()) + 2;
        const jp::PdfDocument many(pictureOnPagePdf(megabyte, "/DCTDecode", draws));
        const jp::PdfPageCost counted = many.pageCost(0, px);
        QVERIFY(counted.capped);
        QVERIFY(counted.jpegBytes <= double(jp::kMostPageJpegBytes) && counted.jpegBytes > double(jp::kMostPageJpegBytes) - megabyte.size());
        QVERIFY(many.drawingWork(0, px) > jp::kMostPageWork);
    }

    // The platform's bitmap forms as the toolkit names them, in any case, in the plain and the version 5 header: a header that states a size under the smallest real one (not the old 12-byte core
    // header) is refused, and the core header's 16-bit width and height are judged against the pixel limit.
    void everyNameOfThePlatformBitmapHasItsHeaderJudged()
    {
        jp::initCore();
        auto header = [](quint32 size, qint32 w, qint32 h, quint16 bits, quint32 compression) {
            QByteArray b(qMax<quint32>(size, 40), '\0');
            qToLittleEndian<quint32>(size, b.data());
            qToLittleEndian<qint32>(w, b.data() + 4);
            qToLittleEndian<qint32>(h, b.data() + 8);
            qToLittleEndian<quint16>(1, b.data() + 12);
            qToLittleEndian<quint16>(bits, b.data() + 14);
            qToLittleEndian<quint32>(compression, b.data() + 16);
            return b;
        };
        auto core = [](quint16 w, quint16 h, quint16 bits) {
            QByteArray b(12, '\0');
            qToLittleEndian<quint32>(12, b.data());
            qToLittleEndian<quint16>(w, b.data() + 4);
            qToLittleEndian<quint16>(h, b.data() + 6);
            qToLittleEndian<quint16>(1, b.data() + 8);
            qToLittleEndian<quint16>(bits, b.data() + 10);
            return b;
        };
        auto taken = [](const QString &name, const QByteArray &dib) {
            PlatformBitmapOnly data;
            data.picture = QImage(40, 30, QImage::Format_RGB32);
            data.dib = dib;
            data.dibName = name;
            const bool fine = !jp::pictureFromMimeWithinLimits(&data).isNull();
            return std::make_pair(fine, data.toolkitDecodes);
        };
        // Every spelling the toolkit gives the bitmap forms: refused from the header, with no decode, when it is 20,000 pixels square; and the same name with a small bitmap is taken.
        for (const char *name : {"application/x-qt-windows-mime;value=\"DIB\"", "application/x-qt-windows-mime;value=\"dib\"", "application/x-qt-windows-mime;value=\"DIBV5\"",
                                 "application/x-qt-windows-mime;value=\"dibv5\"", "application/x-qt-windows-mime;value=\"CF_DIB\"", "application/x-qt-windows-mime;value=\"CF_DIBV5\"",
                                 "application/x-qt-windows-mime;value=\"Format8\"", "application/x-qt-windows-mime;value=\"Format17\"", "application/x-qt-windows-mime;value=\"CF_BITMAP\"",
                                 "APPLICATION/X-QT-WINDOWS-MIME;VALUE=\"cf_dibv5\""}) {
            const QString n = QString::fromLatin1(name);
            QCOMPARE(taken(n, header(124, 20000, -20000, 32, 0)), std::make_pair(false, 0));
            QCOMPARE(taken(n, header(40, 40, -30, 32, 0)), std::make_pair(true, 1));
        }
        // A header that states a size under 40 bytes is refused unless it is the core header; a core header is judged by its own fields (65,535 pixels square is 4 billion pixels).
        for (const quint32 size : {0u, 4u, 11u, 13u, 24u, 39u}) QCOMPARE(taken(QStringLiteral("application/x-qt-windows-mime;value=\"DIB\""), header(size, 40, -30, 32, 0)), std::make_pair(false, 0));
        const QString dib = QStringLiteral("application/x-qt-windows-mime;value=\"DIB\"");
        QCOMPARE(taken(dib, core(65535, 65535, 24)), std::make_pair(false, 0));
        QCOMPARE(taken(dib, core(20000, 20000, 32)), std::make_pair(false, 0));
        QCOMPARE(taken(dib, core(40, 30, 24)), std::make_pair(true, 1));
        // A name that is not a bitmap form, with a header that would be refused, is not looked at (the picture itself is judged after the toolkit's decode).
        QCOMPARE(taken(QStringLiteral("application/x-qt-windows-mime;value=\"Rich Text Format\""), header(124, 20000, -20000, 32, 0)), std::make_pair(true, 1));
    }

    // ---- other forms of a picture from another program ----
    // A TIFF that declares a 30,000-pixel square (a few bytes of the header of a small one, changed).
    static QByteArray hugeHeaderTiff()
    {
        QImage small(4, 4, QImage::Format_RGB32);
        small.fill(Qt::red);
        QByteArray tiff;
        QBuffer buf(&tiff);
        buf.open(QIODevice::WriteOnly);
        if (!small.save(&buf, "TIFF") || tiff.size() < 16 || tiff.left(2) != "II") return QByteArray();
        const quint32 ifd = qFromLittleEndian<quint32>(tiff.constData() + 4);
        const quint16 entries = qFromLittleEndian<quint16>(tiff.constData() + ifd);
        for (int i = 0; i < entries; ++i) {
            char *e = tiff.data() + ifd + 2 + 12 * i;
            const quint16 tag = qFromLittleEndian<quint16>(e);
            if (tag != 256 && tag != 257) continue;
            qToLittleEndian<quint16>(4, e + 2);              // a LONG
            qToLittleEndian<quint32>(1, e + 4);
            qToLittleEndian<quint32>(30000, e + 8);
        }
        return tiff;
    }

    // A picture another program offers in a kind other than png, jpeg, gif, or bmp (tiff, an icon, and the rest the toolkit reads) is judged by its bytes before anything decodes it, and the toolkit's own form,
    // which has no bytes to judge, is not taken (Dec 1, 2026).
    void aPictureOfAnyOtherKindFromAnotherProgramIsJudgedBeforeItIsDecoded()
    {
        jp::initCore();
        const QByteArray hugeTiff = hugeHeaderTiff(), hugeIcon = [&] {
            const QByteArray inner = hugeHeaderPng();
            QByteArray ico;
            QDataStream i(&ico, QIODevice::WriteOnly);
            i.setByteOrder(QDataStream::LittleEndian);
            i << quint16(0) << quint16(1) << quint16(1) << quint8(0) << quint8(0) << quint8(0) << quint8(0) << quint16(1) << quint16(32) << quint32(inner.size()) << quint32(22);
            return ico + inner;
        }();
        QVERIFY(!hugeTiff.isEmpty());
        QVERIFY(jp::pictureHeaderOf(hugeTiff).tooBig());
        QVERIFY(jp::pictureHeaderOf(hugeIcon).tooBig());
        QImage small(24, 24, QImage::Format_RGB32);
        small.fill(Qt::blue);
        QByteArray smallTiff, smallWebp;
        QBuffer a(&smallTiff), b(&smallWebp);
        a.open(QIODevice::WriteOnly);
        b.open(QIODevice::WriteOnly);
        QVERIFY(small.save(&a, "TIFF"));
        QVERIFY(small.save(&b, "WEBP"));
        const qint64 decodedBytes = jp::pictureDecodedBytesForTest(), refused = jp::pictureRefusalsForTest();
        int row = 0;
        for (const auto &hostile : {std::make_pair(QStringLiteral("image/tiff"), hugeTiff), std::make_pair(QStringLiteral("image/x-icon"), hugeIcon)}) {
            OtherProgramsForms data;
            data.forms.insert(hostile.first, hostile.second);
            QVERIFY(jp::pictureFromMimeWithinLimits(&data).isNull());
            QCOMPARE(data.toolkitDecodes, 0);
            QCOMPARE(jp::pictureRefusalsForTest(), refused + ++row);
        }
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);
        // The toolkit's own form alone (a platform's bitmap, no bytes of any kind): taken, and the picture held to the limits afterward.
        {
            PlatformBitmapOnly shot;
            shot.picture = QImage(40, 30, QImage::Format_RGB32);
            QCOMPARE(jp::pictureFromMimeWithinLimits(&shot).size(), QSize(40, 30));
            QCOMPARE(shot.toolkitDecodes, 1);
            const qint64 refusedBefore = jp::pictureRefusalsForTest();
            PlatformBitmapOnly over;
            over.picture = QImage(17000, 17000, QImage::Format_Mono);   // 289 million pixels in 36 MB
            QVERIFY(jp::pictureFromMimeWithinLimits(&over).isNull());
            QCOMPARE(jp::pictureRefusalsForTest(), refusedBefore + 1);
            // Its raw header, when named, is judged before the toolkit decodes: 20,000 by 20,000 at 32 bits is refused with no decode; a compressed one too; a small one is taken.
            auto dibOf = [](qint32 w, qint32 h, quint16 bits, quint32 compression) {
                QByteArray b(40, '\0');
                qToLittleEndian<quint32>(40, b.data());
                qToLittleEndian<qint32>(w, b.data() + 4);
                qToLittleEndian<qint32>(h, b.data() + 8);
                qToLittleEndian<quint16>(1, b.data() + 12);
                qToLittleEndian<quint16>(bits, b.data() + 14);
                qToLittleEndian<quint32>(compression, b.data() + 16);
                return b;
            };
            for (const QByteArray &claim : {dibOf(20000, 20000, 32, 0), dibOf(100, -100, 32, 5), dibOf(70000, -70000, 1, 0)}) {
                PlatformBitmapOnly raw;
                raw.picture = QImage(40, 30, QImage::Format_RGB32);
                raw.dib = claim;
                QVERIFY(jp::pictureFromMimeWithinLimits(&raw).isNull());
                QCOMPARE(raw.toolkitDecodes, 0);
            }
            PlatformBitmapOnly fineRaw;
            fineRaw.picture = QImage(40, 30, QImage::Format_RGB32);
            fineRaw.dib = dibOf(40, -30, 32, 0);
            QCOMPARE(jp::pictureFromMimeWithinLimits(&fineRaw).size(), QSize(40, 30));
        }
        // Small ones of the same kinds are taken.
        for (const auto &fine : {std::make_pair(QStringLiteral("image/tiff"), smallTiff), std::make_pair(QStringLiteral("image/webp"), smallWebp)}) {
            OtherProgramsForms data;
            data.forms.insert(fine.first, fine.second);
            QCOMPARE(jp::pictureFromMimeWithinLimits(&data).size(), QSize(24, 24));
            QCOMPARE(data.toolkitDecodes, 0);
        }
        // And through JeffPub's paste: nothing is put on the page for the hostile ones, and the toolkit decodes nothing.
        jp::MainWindow w;
        w.show();
        jp::Editor *ed = w.editor();
        const auto clear = qScopeGuard([] { QApplication::clipboard()->clear(); });
        auto *data = new OtherProgramsForms;
        data->forms.insert(QStringLiteral("image/tiff"), hugeTiff);
        QApplication::clipboard()->setMimeData(data);
        const size_t before = ed->surfaceItems().size();
        ed->paste(false);
        QCOMPARE(ed->surfaceItems().size(), before);
        QCOMPARE(data->toolkitDecodes, 0);
        auto *fine = new OtherProgramsForms;
        fine->forms.insert(QStringLiteral("image/webp"), smallWebp);
        QApplication::clipboard()->setMimeData(fine);
        ed->paste(false);
        QCOMPARE(ed->surfaceItems().size(), before + 1);
        // A screenshot as the platform gives it (only the toolkit's picture form) is pasted; one over the pixel limit is refused with the words.
        auto *shot = new PlatformBitmapOnly;
        shot->picture = QImage(40, 30, QImage::Format_RGB32);
        QApplication::clipboard()->setMimeData(shot);
        ed->paste(false);
        QCOMPARE(ed->surfaceItems().size(), before + 2);
        auto *over = new PlatformBitmapOnly;
        over->picture = QImage(17000, 17000, QImage::Format_Mono);
        QApplication::clipboard()->setMimeData(over);
        QString said;
        const QMetaObject::Connection c = connect(ed, &jp::Editor::status, this, [&said](const QString &t) { said = t; });
        ed->paste(false);
        disconnect(c);
        QCOMPARE(ed->surfaceItems().size(), before + 2);
        QVERIFY2(said.contains(QLatin1String("too large")), qPrintable(said));
    }

    // ---- the doors that came without a test of their own (Dec 1, 2026) ----
    static int limitCopies(int side) { return int(jp::kMaxPictureWork / (qint64(side) * side)) + 2; }

    // What was found of a picture's old bytes (too slow to decode, or fine) is not said of the bytes it is given next, though they sit at the same place and have the same size. Here both are in one buffer.
    void whatWasFoundOfOldBytesIsNotSaidOfNewOnes()
    {
        QImage small(24, 24, QImage::Format_RGB32);
        small.fill(Qt::green);
        QByteArray fine;
        QBuffer out(&fine);
        QVERIFY(out.open(QIODevice::WriteOnly) && small.save(&out, "PNG"));
        out.close();
        const QByteArray slow = scanBombJpeg(1000, limitCopies(1000));
        QVERIFY(slow.size() > fine.size());
        fine.append(QByteArray(slow.size() - fine.size(), '\0'));   // (what follows the end of a PNG is not read)
        std::vector<char> place(slow.cbegin(), slow.cend());
        const auto give = [&](jp::ImageData *d, const QByteArray &bytes, const QString &format) {
            std::copy(bytes.cbegin(), bytes.cend(), place.begin());
            d->replaceBytes(QByteArray::fromRawData(place.data(), qsizetype(place.size())), format);
        };
        jp::ImageData d;
        give(&d, slow, QStringLiteral("jpg"));
        QVERIFY(d.tooSlowToDecode());
        QVERIFY(d.image().isNull());
        d.tooComplexSaid = true;   // (as the document does when it tells the person)
        give(&d, fine, QStringLiteral("png"));
        QVERIFY2(!d.tooSlowToDecode(), "the new picture is taken for the old one, which was too slow");
        QCOMPARE(d.image().pixelColor(5, 5), QColor(Qt::green));
        give(&d, slow, QStringLiteral("jpg"));
        QVERIFY2(d.tooSlowToDecode(), "the new picture is taken for the old one, which was fine");
        QVERIFY(!d.tooComplexSaid);
    }

    // A file dropped on the page goes through the app's own insertion: a picture that would take too long to decode is kept as a gray box and not decoded, one that declares too much is refused, and a fine one
    // is shown. A pasted list of files is not a door: the paste takes pictures and text, and a list of files puts neither on the page.
    void aPictureFileDroppedOnThePageIsHeldToTheLimits()
    {
        jp::initCore();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto put = [&](const QString &name, const QByteArray &bytes) {
            QFile f(dir.filePath(name));
            if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size()) return QString();
            return f.fileName();
        };
        QImage small(24, 24, QImage::Format_RGB32);
        small.fill(Qt::green);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        QVERIFY(small.save(&buf, "PNG"));
        const QString slow = put(QStringLiteral("slow.jpg"), scanBombJpeg(1000, limitCopies(1000))), huge = put(QStringLiteral("huge.png"), hugeHeaderPng()), fine = put(QStringLiteral("fine.png"), png);
        QVERIFY(!slow.isEmpty() && !huge.isEmpty() && !fine.isEmpty());
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        jp::Canvas *cv = w.canvas();
        const QPoint at = cv->pageToView(QPointF(300, 250)).toPoint();
        auto drop = [&](const QString &path) {
            QMimeData md;
            md.setUrls({QUrl::fromLocalFile(path)});
            QDragEnterEvent enter(at, Qt::CopyAction, &md, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(cv->viewport(), &enter);
            QDropEvent dropped(QPointF(at), Qt::CopyAction, &md, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(cv->viewport(), &dropped);
        };
        const qint64 decodedBytes = jp::pictureDecodedBytesForTest(), decodes = jp::pictureDecodesForTest(), refused = jp::pictureRefusalsForTest();
        size_t items = ed->surfaceItems().size();
        // The huge header: refused whole, nothing put on the page, nothing decoded.
        drop(huge);
        QCOMPARE(ed->surfaceItems().size(), items);
        QCOMPARE(jp::pictureRefusalsForTest(), refused + 1);
        // The slow decode: on the page, kept, a gray box (the status bar says so once), and still nothing decoded.
        QSignalSpy said(ed, &jp::Editor::status);
        drop(slow);
        QCOMPARE(ed->surfaceItems().size(), items + 1);
        cv->viewport()->repaint();
        QTRY_VERIFY(!said.isEmpty());
        QVERIFY(said.last().at(0).toString().contains(QLatin1String("too complex")));
        const qsizetype toldOnce = said.size();
        cv->viewport()->repaint();
        for (int turn = 0; turn < 5; ++turn) QCoreApplication::processEvents();
        QCOMPARE(said.size(), toldOnce);
        auto *pic = dynamic_cast<jp::PictureItem *>(ed->surfaceItems().back().get());
        QVERIFY(pic);
        QVERIFY(ed->doc()->pictureTooComplexToDraw(pic->imageId));
        QVERIFY(ed->doc()->image(pic->imageId).isNull());
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);
        QCOMPARE(jp::pictureDecodesForTest(), decodes);
        // A fine one is shown.
        ++items;
        drop(fine);
        QCOMPARE(ed->surfaceItems().size(), items + 1);
        auto *shown = dynamic_cast<jp::PictureItem *>(ed->surfaceItems().back().get());
        QVERIFY(shown);
        QVERIFY(!ed->doc()->image(shown->imageId).isNull());
        // A pasted list of files puts nothing on the page.
        const auto clear = qScopeGuard([] { QApplication::clipboard()->clear(); });
        auto *list = new QMimeData;
        list->setUrls({QUrl::fromLocalFile(slow), QUrl::fromLocalFile(huge)});
        QApplication::clipboard()->setMimeData(list);
        auto pictures = [&] {
            int n = 0;
            for (const auto &it : ed->surfaceItems()) n += dynamic_cast<jp::PictureItem *>(it.get()) != nullptr;
            return n;
        };
        const int before = pictures();
        ed->paste(false);
        QCOMPARE(pictures(), before);
    }

    // A picture in a diagram's drawing is read for the drawing through the same guard: one that would take too long to decode, and one that declares too much, are left out (counted), nothing is decoded for them, and a
    // fine picture larger than the drawing keeps is read, scaled down.
    void aPictureInADiagramDrawingIsHeldToTheLimits()
    {
        jp::initCore();
        const QString part = QStringLiteral("/xl/drawings/drawing1.xml");
        auto drawn = [&](const QByteArray &media, const char *type, const char *name, int *left) {
            const QByteArray xml = diagramtest::diagramDrawingXml(diagramtest::diagramShapeXml(0, 0, 3657600, 1371600, QStringLiteral("rect"),
                                                                                              QStringLiteral("<a:blipFill><a:blip r:embed=\"rId1\"/><a:stretch><a:fillRect/></a:stretch></a:blipFill>"), QString()));
            office::PackageWriter writer;
            writer.addPart(part, xml, QStringLiteral("application/vnd.ms-office.drawingml.diagramDrawing+xml"));
            const QString mediaPart = QStringLiteral("/xl/media/%1").arg(QLatin1String(name));
            writer.addPart(mediaPart, media, QLatin1String(type));
            writer.addRelationship(part, diagramtest::relBase() + QStringLiteral("image"), mediaPart);
            office::Package package;
            if (!package.read(writer.finish())) return QByteArray();
            return jp::diagramDrawingSvg(xml, part, &package, office::Theme(), QSizeF(288, 216), QSizeF(288, 216), left, nullptr);
        };
        const qint64 decodedBytes = jp::pictureDecodedBytesForTest(), refused = jp::pictureRefusalsForTest(), slowRefused = jp::pictureSlowRefusalsForTest();
        int left = 0;
        QVERIFY(!drawn(hugeHeaderPng(), "image/png", "huge.png", &left).isEmpty());
        QCOMPARE(left, 1);
        QCOMPARE(jp::pictureRefusalsForTest(), refused + 1);
        left = 0;
        QVERIFY(!drawn(scanBombJpeg(1290, limitCopies(1290)), "image/jpeg", "slow.jpg", &left).isEmpty());
        QCOMPARE(left, 1);
        QCOMPARE(jp::pictureSlowRefusalsForTest(), slowRefused + 1);
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);
        left = 0;
        QVERIFY(!drawn(scanBombJpeg(1290, 1), "image/jpeg", "fine.jpg", &left).isEmpty());
        QCOMPARE(left, 0);
        QVERIFY(jp::pictureDecodedBytesForTest() > decodedBytes);
    }

    // A picture bullet's picture goes through the same guard: one that would take too long to decode is not decoded, by the drawing of a bullet and by the file chosen for one; one that declares too much is refused
    // by the bullet's own size limit first.
    void aBulletPictureIsHeldToTheLimits()
    {
        jp::initCore();
        const QByteArray slow = scanBombJpeg(16, int(jp::kMaxPictureWork / jp::kMinScanWork) + 2);
        QVERIFY(!slow.isEmpty() && slow.size() < 2000000);
        QVERIFY(jp::bulletPictureFits(slow));                       // (small: the bullet's own limits let it through to the guard)
        const qint64 decodedBytes = jp::pictureDecodedBytesForTest(), slowRefused = jp::pictureSlowRefusalsForTest();
        QVERIFY(jp::bulletPictureImage(slow).isNull());
        QCOMPARE(jp::pictureSlowRefusalsForTest(), slowRefused + 1);
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile f(dir.filePath(QStringLiteral("slow.jpg")));
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(slow) == slow.size());
        f.close();
        QVERIFY(jp::readBulletPictureFile(f.fileName()).isEmpty());
        QCOMPARE(jp::pictureSlowRefusalsForTest(), slowRefused + 2);
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);
        const QByteArray huge = hugeHeaderPng();
        const qint64 pixels2 = jp::bulletPicturePixelsDecoded();
        QVERIFY(!jp::bulletPictureFits(huge));
        QVERIFY(jp::bulletPictureImage(huge).isNull());
        QCOMPARE(jp::bulletPicturePixelsDecoded(), pixels2);                                          // (the huge one's pixels were not even counted)
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);
    }

    // The small copies of online results are decoded on the window's thread, so they are held to the far smaller work of a thumbnail (64 million pixel-passes): one far under the limit for a whole picture is not decoded for the list.
    void aSlowOnlineThumbnailIsNotDecodedForTheList()
    {
        QJsonArray found;
        for (int i = 0; i < 2; ++i)
            found.append(QJsonObject{{"title", QStringLiteral("Pic %1").arg(i)}, {"license", "by"}, {"license_version", "2.0"},
                                     {"url", QStringLiteral("https://example.org/%1.png").arg(i)}, {"thumbnail", QStringLiteral("https://example.org/%1.thumb").arg(i)}});
        const QByteArray openverse = QJsonDocument(QJsonObject{{"results", found}}).toJson();
        const QByteArray slowForAList = scanBombJpeg(1000, int(jp::kMaxSmallCopyWork / (1000 * 1000)) + 2);    // 66 scans of a megapixel: 66 million
        const QByteArray fine = scanBombJpeg(1000, 1);
        QVERIFY(!jp::pictureHeaderOf(slowForAList).tooSlow());                                             // (a whole picture may be this slow)
        std::vector<jp::online::Done> waiting;
        const auto keep = jp::online::fetch;
        const auto restore = qScopeGuard([&] { jp::online::fetch = keep; });
        jp::online::fetch = [&](const QUrl &u, QObject *, const jp::online::Done &done, qint64) {
            if (u.host() == QLatin1String("api.openverse.org")) {
                done(openverse, QString());
                return;
            }
            waiting.push_back(done);
        };
        jp::MainWindow w;
        w.showTaskPane(QStringLiteral("online"));
        auto *pane = w.findChild<jp::OnlinePicturesPane *>();
        QVERIFY(pane);
        pane->search(QStringLiteral("barn"));
        QCOMPARE(int(waiting.size()), 2);
        const qint64 slowRefused = jp::pictureSlowRefusalsForTest(), decodedBytes = jp::pictureDecodedBytesForTest();
        waiting[0](slowForAList, QString());
        QCOMPARE(jp::pictureSlowRefusalsForTest(), slowRefused + 1);
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);
        QVERIFY(pane->results()->item(0)->icon().isNull());
        waiting[1](fine, QString());
        QVERIFY(!pane->results()->item(1)->icon().isNull());
    }

    // A picture kept as a gray box is kept byte for byte through save and open in both of JeffPub's formats, and Compress Pictures, Crop, a recolor, Remove Background, and copy neither decode it another way nor change
    // its bytes. (Every command a picture has that reads its pixels is listed here; a command that does not exist in JeffPub is not.)
    void aGrayedPictureIsKeptByteForByteThroughSaveOpenAndPictureCommands()
    {
        jp::initCore();
        const QByteArray slow = scanBombJpeg(1000, limitCopies(1000));
        jp::MainWindow w;
        w.show();
        jp::Editor *ed = w.editor();
        const QString id = ed->doc()->addImage(slow, QStringLiteral("jpg"));
        QVERIFY(!id.isEmpty());
        auto pic = std::make_shared<jp::PictureItem>();
        pic->rect = QRectF(50, 50, 200, 200);
        pic->imgRect = QRectF(QPointF(0, 0), pic->rect.size());
        pic->imageId = id;
        ed->surfaceItems().push_back(pic);
        qint64 decodedBytes = jp::pictureDecodedBytesForTest(), decodes = jp::pictureDecodesForTest();
        auto untouched = [&](const char *what) {
            jp::ImageData &data = ed->doc()->images[pic->imageId];
            const bool same = pic->imageId == id && data.bytes == slow && data.cache.isNull() && jp::pictureDecodedBytesForTest() == decodedBytes && jp::pictureDecodesForTest() == decodes;
            data.cache = QImage();                                          // (what one command did is not counted against the next)
            decodedBytes = jp::pictureDecodedBytesForTest();
            decodes = jp::pictureDecodesForTest();
            QVERIFY2(same, what);
        };
        QCOMPARE(jp::compressPictures(ed, 96, true, true), qint64(0));
        untouched("Compress Pictures");
        ed->setCropItem(pic->id);
        ed->setCropItem(QString());
        untouched("Crop");
        pic->recolor = jp::PictureItem::Sepia;
        for (const bool output : {false, true}) {
            jp::LayoutCache cache;
            jp::PaintContext ctx;
            ctx.doc = ed->doc();
            ctx.cache = &cache;
            ctx.opt.output = output;
            QImage page(612, 792, QImage::Format_RGB32);
            QPainter p(&page);
            jp::Renderer::paintPage(&p, ctx, 0);
        }
        pic->recolor = jp::PictureItem::NoRecolor;
        untouched("Recolor");
        QString why;
        QVERIFY(!ed->beginRemoveBackground(pic->id, &why));
        QVERIFY(!why.isEmpty());
        untouched("Remove Background");
        ed->select({pic->id});
        const auto clear = qScopeGuard([] { QApplication::clipboard()->clear(); });
        ed->copy();
        untouched("copy");
        // Save and open: both formats.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString error;
        const QString jpub = dir.filePath(QStringLiteral("slow.jpub"));
        QVERIFY2(jp::savePublication(*ed->doc(), jpub, QImage(), &error), qPrintable(error));
        auto kept = [&](const jp::Document &doc) {
            for (const jp::ImageData &data : doc.images)
                if (data.bytes == slow) return true;
            return false;
        };
        const auto again = jp::loadPublication(jpub, &error);
        QVERIFY2(again, qPrintable(error));
        QVERIFY2(kept(*again), ".jpub");
        const QString pub = dir.filePath(QStringLiteral("slow.pub"));
        QVERIFY2(jp::exportPublisher(*ed->doc(), pub, &error), qPrintable(error));
        const auto opened = jp::importPublisherFile(pub, &error);
        QVERIFY2(opened, qPrintable(error));
        QVERIFY2(kept(*opened), ".pub");
        QCOMPARE(opened->tooComplexPictureCount(), 1);
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);
    }

    // A drawing that takes a while but is within the budget is drawn once: the next ask (a repaint, another publication opened in the same session) gets what was drawn.
    void aSlowDrawingIsDrawnOnce()
    {
        QByteArray parts;
        for (int i = 0; i < 12; ++i) parts += "<rect width=\"50\" height=\"50\" filter=\"url(#f)\"/>";
        const QByteArray svg = svgOf(parts, blurFilter());
        QVERIFY(workOf(svg) > jp::svg::kKeepDrawnWork && workOf(svg) < jp::svg::kMostDrawingWork);
        jp::svg::clearDrawnImagesForTest();
        const qint64 made = jp::svg::drawnImagesMadeForTest();
        auto doc = jp::Document::blank(QSizeF(612, 792));
        const QString id = doc->addImage(svg, QStringLiteral("svg"));
        QVERIFY(!id.isEmpty());
        const QImage first = doc->image(id);
        QVERIFY(!first.isNull());
        QCOMPARE(jp::svg::drawnImagesMadeForTest(), made + 1);
        doc->dropDecodesExcept({});   // (the picture cache lets it go, as it does when the publication holds many)
        QCOMPARE(doc->image(id), first);
        QCOMPARE(jp::svg::drawnImagesMadeForTest(), made + 1);
        auto other = jp::Document::blank(QSizeF(612, 792));   // (another publication, the same picture)
        const QString otherId = other->addImage(svg, QStringLiteral("svg"));
        QCOMPARE(other->image(otherId), first);
        QCOMPARE(jp::svg::drawnImagesMadeForTest(), made + 1);
        // A quick one is not kept: drawing it again is as cheap as looking it up.
        const QByteArray quick = svgOf("<rect width=\"10\" height=\"10\"/>");
        QCOMPARE(jp::svg::drawnImage(quick, QSize(100, 100)).size(), QSize(100, 100));
        QCOMPARE(jp::svg::drawnImage(quick, QSize(100, 100)).size(), QSize(100, 100));
        QCOMPARE(jp::svg::drawnImagesMadeForTest(), made + 3);
    }

    // Strokes, text, and groups that show through, counted from what they were measured to take (they were counted as plain fills of their boxes, and a drawing of 2,300 of them took 18 seconds).
    void aStrokeIsCountedForEachPartThatIsNotAlongTheRows()
    {
        const QByteArray cross = "<path d=\"M0 0 L100 100 M100 0 L0 100\" stroke=\"red\" stroke-width=\"2\"/>";
        const QByteArray crossSeen = "<path d=\"M0 0 L100 100 M100 0 L0 100\" stroke=\"red\" stroke-opacity=\".5\" stroke-width=\"2\"/>";
        const qint64 plain = workOf(svgOf(cross)), seen = workOf(svgOf(crossSeen));
        // (two lines across the picture: each 2 or 3 nanoseconds a pixel of its box, and 25 microseconds for the shape; the fill of an open shape is counted as its box)
        QVERIFY(plain > 7000000 && plain < 8000000);
        QVERIFY(seen > 10000000 && seen < 11000000);
        QVERIFY(!jp::svg::drawsWithin(svgOf(crossSeen.repeated(700)), QSize(1200, 1200)));
        QVERIFY(jp::svg::drawsWithin(svgOf(cross.repeated(300)), QSize(1200, 1200)));
        // How wide the line is does not change what it takes, and a line along the rows is cheap whatever its length.
        QVERIFY(std::llabs(workOf(svgOf("<path d=\"M0 0 L100 100 M100 0 L0 100\" stroke=\"red\" stroke-width=\"40\"/>")) - plain) < plain / 50);
        QVERIFY(workOf(svgOf(QByteArray("<path d=\"M0 50 L100 50\" stroke=\"red\" stroke-width=\"2\"/>").repeated(1000))) < 100000000);
    }

    // An outline whose edges cross the same rows again and again (a zigzag) is counted by the rows its edges cross, filled or stroked: 50 of 200 points, stroked, took 14.6 seconds and were counted 0.5.
    void anOutlineThatCrossesItselfAgainAndAgainIsCountedByTheRowsItsEdgesCross()
    {
        auto zigzag = [](int points, const char *paint) {
            QByteArray pts;
            for (int i = 0; i < points; ++i) pts += QByteArray::number(i * 37 % 100) + "," + QByteArray::number(i * 91 % 100) + " ";
            return "<polyline points=\"" + pts + "\" " + paint + "/>";
        };
        const char *line = "fill=\"none\" stroke=\"red\" stroke-width=\"2\"";
        // (each edge crosses most of the rows: the count grows as the square of the points)
        const qint64 few = workOf(svgOf(zigzag(100, line))), many = workOf(svgOf(zigzag(400, line)));
        QVERIFY(many > 10 * few);
        QVERIFY(!jp::svg::drawsWithin(svgOf(zigzag(200, line).repeated(50)), QSize(1200, 1200)));
        QVERIFY(!jp::svg::drawsWithin(svgOf(zigzag(3000, "")), QSize(1200, 1200)));   // (filled)
        QVERIFY(workOf(svgOf(zigzag(400, ""))) > 5 * workOf(svgOf(zigzag(100, ""))));
        // A long outline whose edges are short (a coast) is counted by its box, as before.
        QByteArray coast = "<polyline points=\"";
        for (int i = 0; i <= 20000; ++i) coast += QByteArray::number(50 + 40 * std::cos(i * 0.0003141592653589793), 'f', 3) + "," + QByteArray::number(50 + 40 * std::sin(i * 0.0003141592653589793), 'f', 3) + " ";
        coast += "\" fill=\"none\" stroke=\"red\"/>";
        QVERIFY(workOf(svgOf(coast)) < 100000000);
        QVERIFY(jp::svg::drawsWithin(svgOf(coast), QSize(1200, 1200)));
    }

    void aLetterIsCountedByItsSize()
    {
        const QByteArray big = "<text x=\"0\" y=\"50\" font-size=\"30\" opacity=\".5\">WWWWWWWWWW</text>", small = "<text x=\"0\" y=\"50\" font-size=\"3\" opacity=\".5\">WWWWWWWWWW</text>";
        QVERIFY(!jp::svg::drawsWithin(svgOf(big.repeated(200)), QSize(1200, 1200)));
        QVERIFY(jp::svg::drawsWithin(svgOf(small.repeated(200)), QSize(1200, 1200)));
        // Twice the size is four times what the shape of the letter takes.
        const qint64 twice = workOf(svgOf("<text x=\"0\" y=\"50\" font-size=\"20\">WWWWWWWWWW</text>")), one = workOf(svgOf("<text x=\"0\" y=\"50\" font-size=\"10\">WWWWWWWWWW</text>"));
        QVERIFY(twice > 3 * one && twice < 4.5 * one);
    }

    void aGroupThatShowsThroughIsCountedForItsOwnPicture()
    {
        const QByteArray group = "<g opacity=\".5\"><rect width=\"100\" height=\"100\" fill=\"red\"/><rect width=\"100\" height=\"100\" fill=\"blue\"/></g>";
        const QByteArray bare = "<g><rect width=\"100\" height=\"100\" fill=\"red\"/><rect width=\"100\" height=\"100\" fill=\"blue\"/></g>";
        // (a picture of the group's box, 1.8 nanoseconds a pixel)
        QVERIFY(workOf(svgOf(group)) > workOf(svgOf(bare)) + qint64(1200) * 1200 * 17 / 10);
        QVERIFY(!jp::svg::drawsWithin(svgOf(group.repeated(1500)), QSize(1200, 1200)));
        QVERIFY(jp::svg::drawsWithin(svgOf(group.repeated(100)), QSize(1200, 1200)));
        // Groups inside groups are each one.
        QByteArray nested;
        for (int i = 0; i < 30; ++i) nested += "<g opacity=\".9\">";
        nested += "<rect width=\"100\" height=\"100\"/>" + QByteArray("</g>").repeated(30);
        QVERIFY(workOf(svgOf(nested)) > 30 * qint64(1200) * 1200 * 17 / 10);
    }

    void aPolygonIsCountedByItsBox()
    {
        // (a box made of points was left empty, and a polygon the size of the picture counted as nothing)
        QVERIFY(workOf(svgOf("<polygon points=\"0,0 100,0 100,100 0,100\" fill=\"blue\"/>")) >= qint64(1200) * 1200);
        QVERIFY(workOf(svgOf("<polyline points=\"0,0 100,0 100,100 0,100\" fill=\"blue\"/>")) >= qint64(1200) * 1200);
        QVERIFY(!jp::svg::drawsWithin(svgOf(QByteArray("<polygon points=\"0,0 100,0 100,100 0,100\" fill=\"blue\" opacity=\".5\"/>").repeated(2000)), QSize(1200, 1200)));
    }

    // A drawing over the limits of jp::svg::withinParseLimits is refused from a scan of its bytes, before the renderer reads it (it spent 32 seconds on 90,000 stops, and 22 on the shapes
    // below that walked round the first scan). Each shape is made here, and none opens a renderer.
    static QByteArray stopsOf(int n) { return svgOf("<rect width=\"100\" height=\"60\" fill=\"url(#g)\"/>", "<linearGradient id=\"g\">" + QByteArray("<stop offset=\".5\" stop-color=\"#f00\"/>").repeated(n) + "</linearGradient>"); }
    static QByteArray utf16Of(const QByteArray &text, bool little, bool mark)
    {
        QByteArray out = mark ? (little ? QByteArray("\xff\xfe", 2) : QByteArray("\xfe\xff", 2)) : QByteArray();
        for (char c : text) out += little ? QByteArray(1, c) + '\0' : '\0' + QByteArray(1, c);
        return out;
    }
    static QByteArray utf32LittleOf(const QByteArray &text)
    {
        QByteArray out("\xff\xfe\0\0", 4);
        for (char c : text) out += QByteArray(1, c) + QByteArray(3, '\0');
        return out;
    }
    static QByteArray gzipOf(const QByteArray &text)
    {
        QByteArray out("\x1f\x8b\x08\x00\x00\x00\x00\x00\x00\xff", 10);
        quint32 crc = 0xffffffffu;
        for (uchar c : text) {
            crc ^= c;
            for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
        }
        crc = ~crc;
        for (qsizetype at = 0; at < text.size(); at += 65535) {
            const quint16 len = quint16(std::min<qsizetype>(65535, text.size() - at));
            out += at + len >= text.size() ? '\1' : '\0';
            out += char(len & 255);
            out += char(len >> 8);
            out += char(~len & 255);
            out += char((~len >> 8) & 255);
            out += text.mid(at, len);
        }
        for (int i = 0; i < 4; ++i) out += char((crc >> (8 * i)) & 255);
        for (int i = 0; i < 4; ++i) out += char((quint32(text.size()) >> (8 * i)) & 255);
        return out;
    }
    static QByteArray linkedGradients(int n) { QByteArray out; for (int i = 0; i < n; ++i) out += "<linearGradient id=\"g" + QByteArray::number(i) + "\" xlink:href=\"#g0\"/>"; return out; }
    static QByteArray styleOf(qsizetype bytes) { return svgOf("<rect class=\"a\" width=\"1\" height=\"1\"/>", "<style>" + QByteArray(".a{fill:red}\n").repeated(int(bytes / 13)) + "</style>"); }

    void everyShapeThatWalksRoundTheScanIsRefusedAndNothingIsRead()
    {
        const QByteArray bomb = stopsOf(5000);
        const QByteArray small = svgOf("<rect width=\"100\" height=\"60\" fill=\"#00f\"/>");
        const QList<QPair<QString, QByteArray>> refused = {
            {"UTF-16 little with a mark", utf16Of(bomb, true, true)},
            {"UTF-16 big with a mark", utf16Of(bomb, false, true)},
            {"UTF-16 little, none", utf16Of(bomb, true, false)},
            {"UTF-16 big, none", utf16Of(bomb, false, false)},
            {"UTF-32 little with a mark", utf32LittleOf(bomb)},
            {"gzip", gzipOf(bomb)},
            {"a declared encoding that is not read", "<?xml version=\"1.0\" encoding=\"shift_jis\"?>" + small},
            {"names that start with an underscore", svgOf(QByteArray("<_a/>").repeated(jp::svg::kMostParsedElements + 1))},
            {"names that start with a space or a digit", svgOf(QByteArray("< a/><1/>").repeated(jp::svg::kMostParsedElements))},
            {"prefixed stops", "<s:svg xmlns:s=\"http://www.w3.org/2000/svg\"><s:linearGradient id=\"g\">" + QByteArray("<s:stop offset=\".5\"/>").repeated(jp::svg::kMostGradientStops + 1) + "</s:linearGradient></s:svg>"},
            {"stops in capitals", svgOf("", "<linearGradient id=\"g\">" + QByteArray("<STOP offset=\".5\"/>").repeated(jp::svg::kMostGradientStops + 1) + "</linearGradient>")},
            {"stops in many gradients (the file's total)", svgOf("", "<linearGradient id=\"a\">" + QByteArray("<stop/>").repeated(600) + "</linearGradient><linearGradient id=\"b\">" + QByteArray("<stop/>").repeated(600) + "</linearGradient>")},
            {"gradients that take another's stops by a link", svgOf("", linkedGradients(jp::svg::kMostLinkedGradients + 1))},
            {"a style sheet of too many bytes", styleOf(jp::svg::kMostStyleBytes + 1000)},
            {"a style sheet in a section of character data", svgOf("", "<style><![CDATA[" + QByteArray(".a{fill:red}\n").repeated(int(jp::svg::kMostStyleBytes / 13) + 100) + "]]></style>")},
            {"a prefixed style sheet", "<s:svg xmlns:s=\"http://www.w3.org/2000/svg\"><s:style>" + QByteArray(".a{fill:red}\n").repeated(int(jp::svg::kMostStyleBytes / 13) + 100) + "</s:style></s:svg>"},
            {"a comment that is never closed", "<svg xmlns=\"http://www.w3.org/2000/svg\"><!-- " + QByteArray("<rect/>").repeated(10)},
            {"a section of character data that is never closed", "<svg xmlns=\"http://www.w3.org/2000/svg\"><![CDATA[ " + QByteArray("<rect/>").repeated(10)},
            {"an instruction that is never closed", "<svg xmlns=\"http://www.w3.org/2000/svg\"><?x " + QByteArray("<rect/>").repeated(10)},
        };
        for (const auto &shape : refused) {
            const qint64 opened = jp::svg::renderersOpenedForTest();
            qint64 steps = 0;
            QVERIFY2(!jp::svg::withinParseLimits(shape.second, &steps), qPrintable(shape.first));
            QVERIFY2(!jp::svg::openRenderer(shape.second), qPrintable(shape.first));
            QVERIFY2(!jp::svg::drawsWithin(shape.second, QSize(1200, 1200)), qPrintable(shape.first));
            QVERIFY2(!jp::svg::pictureReadable(shape.second) || jp::svg::imageSizeOf(shape.second).isValid() == false, qPrintable(shape.first));
            QCOMPARE(jp::svg::renderersOpenedForTest(), opened);
            QVERIFY2(steps <= jp::svg::kMostParsedElements + 1, qPrintable(shape.first));   // (counting stopped at the limit, the file's length notwithstanding)
        }
        // The same drawings that are small, and the encodings that are read, are read: nothing here is refused for its form.
        const QList<QPair<QString, QByteArray>> shown = {
            {"UTF-16 with a mark", utf16Of(small, true, true)},
            {"UTF-16 big, none", utf16Of(small, false, false)},
            {"gzip", gzipOf(small)},
            {"UTF-8 with a mark", "\xef\xbb\xbf" + small},
            {"declared UTF-8", "<?xml version=\"1.0\" encoding=\"UTF-8\"?>" + small},
            {"declared Latin-1", "<?xml version='1.0' encoding='ISO-8859-1'?>" + small},
            {"parts and stops hidden in a comment and character data", svgOf("<!--" + QByteArray("<rect/>").repeated(40000) + "--><![CDATA[" + QByteArray("<stop/>").repeated(5000) + "]]><?x " + QByteArray("<a/>").repeated(40000) + "?>")},
            {"a gradient of the most stops", stopsOf(jp::svg::kMostGradientStops - 2)},
            {"the most gradients linked", svgOf("", linkedGradients(jp::svg::kMostLinkedGradients))},
            {"the most bytes of style", styleOf(jp::svg::kMostStyleBytes - 1000)},
            {"prefixed stops at the limit", "<s:svg xmlns:s=\"http://www.w3.org/2000/svg\"><s:linearGradient id=\"g\">" + QByteArray("<s:stop offset=\".5\"/>").repeated(jp::svg::kMostGradientStops) + "</s:linearGradient></s:svg>"},
        };
        for (const auto &shape : shown) QVERIFY2(jp::svg::withinParseLimits(shape.second), qPrintable(shape.first));
    }

    // Shapes that made the scan see less than the reader (Nov 30, second check: a gzip of two members, entity text that opened a comment for the scan, a ">" in a quoted value that ended a tag
    // early, a style sheet that went on under another). Each is made here from 5,000 stops or more bytes of style than are allowed; a failure names every shape that got through.
    void shapesThatHidePartsFromTheScanAreRefusedAndTheOthersShown()
    {
        const QByteArray small = svgOf("<rect width=\"100\" height=\"60\" fill=\"#00f\"/>");
        const QByteArray bomb = stopsOf(5000);
        const QByteArray stop = "<stop offset=\".5\"/>";
        const auto afterDoctype = [&](const QByteArray &doctype, const QByteArray &closer = "<!-- -->") { return doctype + bomb + closer; };   // (the closer ends what the entity text opened)
        const auto css = [](qsizetype bytes) { return QByteArray(".a{fill:red}\n").repeated(int(bytes / 13)); };
        const auto within = [](const QByteArray &svgText) { return QByteArray("<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\">") + svgText + "</svg>"; };
        QByteArray manyEntities;
        for (int i = 0; i <= jp::svg::kMostEntityDeclarations; ++i) manyEntities += "<!ENTITY e" + QByteArray::number(i) + " \"a\">";
        QByteArray quotedLinks;
        for (int i = 0; i <= jp::svg::kMostLinkedGradients; ++i) quotedLinks += "<linearGradient id=\"g" + QByteArray::number(i) + "\" title=\">\" xlink:href=\"#g0\"/>";
        const QByteArray fortyStops = "<!ENTITY a \"<stop/>\"><!ENTITY b \"" + QByteArray("&a;").repeated(40) + "\"><!ENTITY c \"" + QByteArray("&b;").repeated(40) + "\">";
        const QList<QPair<QString, QByteArray>> refused = {
            {"gzip of two members", gzipOf(small) + gzipOf(bomb)},
            {"gzip with bytes after the member", gzipOf(small) + QByteArray(8, '\0')},
            {"entity text that opens a comment", afterDoctype("<!DOCTYPE svg [<!ENTITY x \"<!--\">]>")},
            {"entity text, single quotes, that opens a comment", afterDoctype("<!DOCTYPE svg [<!ENTITY x '<!--'>]>")},
            {"entity text that opens character data", afterDoctype("<!DOCTYPE svg [<!ENTITY x \"<![CDATA[\">]>", "]]>")},
            {"entity text that opens an instruction", afterDoctype("<!DOCTYPE svg [<!ENTITY x \"<?x\">]>", "?>")},
            {"a doctype in small letters", afterDoctype("<!doctype svg [<!ENTITY x \"<!--\">]>")},
            {"a doctype that is never closed", "<!DOCTYPE svg [<!ENTITY x \"a\">" + small},
            {"a literal in a doctype that is never closed", "<!DOCTYPE svg [<!ENTITY x \"a>]>" + small},
            {"a subset that is never closed", "<!DOCTYPE svg [" + small},
            {"too many entities", "<!DOCTYPE svg [" + manyEntities + "]>" + small},
            {"entity text with stops, used over the limit", "<!DOCTYPE svg [<!ENTITY s \"<stop offset='.5'/>\">]>" + svgOf("", "<linearGradient id=\"g\">" + QByteArray("&s;").repeated(jp::svg::kMostGradientStops + 1) + "</linearGradient>")},
            {"entity text made by a character reference", "<!DOCTYPE svg [<!ENTITY s \"&#60;stop offset='.5'/>\">]>" + svgOf("", "<linearGradient id=\"g\">" + QByteArray("&s;").repeated(jp::svg::kMostGradientStops + 1) + "</linearGradient>")},
            {"entity text made by a character reference in hexadecimal", "<!DOCTYPE svg [<!ENTITY s \"&#x3C;stop offset='.5'/>\">]>" + svgOf("", "<linearGradient id=\"g\">" + QByteArray("&s;").repeated(jp::svg::kMostGradientStops + 1) + "</linearGradient>")},
            {"entities that hold entities", "<!DOCTYPE svg [" + fortyStops + "]>" + svgOf("", "<linearGradient id=\"g\">" + QByteArray("&c;").repeated(jp::svg::kMostGradientStops / 1600 + 1) + "</linearGradient>")},
            {"a style sheet after a slash and a bracket in a quoted value", svgOf("", "<style a=\"/>\">" + css(jp::svg::kMostStyleBytes + 1000) + "</style>")},
            {"the same in single quotes", svgOf("", "<style a='/>'>" + css(jp::svg::kMostStyleBytes + 1000) + "</style>")},
            {"links after a bracket in a quoted value", svgOf("", quotedLinks)},
            {"a quote that is never closed", within("<rect title=\"x/>" + stop.repeated(10))},
            {"a quote that is never closed, single", within("<rect title='x/>" + stop.repeated(10))},
            {"style sheets inside a style sheet", svgOf("", "<style>" + css(80000) + "<style>" + css(80000) + "</style>" + css(80000) + "</style>")},
            {"an encoding in single quotes with spaces", "<?xml version=\"1.0\" encoding = 'UTF-16' ?>" + small},
            {"an encoding far into the declaration", "<?xml version=\"1.0\"" + QByteArray(300, ' ') + " encoding=\"shift_jis\"?>" + small},
            {"an encoding that is not a quoted name", "<?xml version=\"1.0\" encoding=utf-16?>" + small},
            {"a declaration with leading space", " \n<?xml version=\"1.0\" encoding=\"shift_jis\"?>" + small},
            {"a style sheet to read from a file", "<?xml-stylesheet type=\"text/css\" href=\"x.css\"?>" + small},
            {"a style sheet to read from a file, in a doctype", "<!DOCTYPE svg [<?XML-STYLESHEET href=\"x.css\"?>]>" + small},
            {"a picture to read from a file", svgOf("<image width=\"1\" height=\"1\" href=\"/some/file.png\"/>")},
            {"a picture to read from a file, linked", svgOf("<image width=\"1\" height=\"1\" xlink:href='x.png'/>")},
            {"a filter picture to read from a file", svgOf("", "<filter id=\"f\"><feImage href = \"x.png\"/></filter>")},
            {"stops with another prefix", "<a:svg xmlns:a=\"http://www.w3.org/2000/svg\"><a:linearGradient id=\"g\">" + QByteArray("<a:stop/>").repeated(jp::svg::kMostGradientStops + 1) + "</a:linearGradient></a:svg>"},
            {"stops in a long prefix", "<s:svg xmlns:s=\"http://www.w3.org/2000/svg\"><s:linearGradient id=\"g\">" + (QByteArray("<") + QByteArray(100, 'a') + ":stop/>").repeated(jp::svg::kMostGradientStops + 1) + "</s:linearGradient></s:svg>"},
            {"a gradient with a bracket in a quoted value", within("<linearGradient id=\"g\" title=\"a>b\">" + stop.repeated(jp::svg::kMostGradientStops + 1) + "</linearGradient>")},
        };
        QStringList failures;
        for (const auto &shape : refused) {
            const qint64 opened = jp::svg::renderersOpenedForTest();
            if (jp::svg::withinParseLimits(shape.second)) failures << shape.first + " (scan)";
            if (jp::svg::openRenderer(shape.second)) failures << shape.first + " (renderer)";
            if (jp::svg::renderersOpenedForTest() != opened) failures << shape.first + " (opened one)";
        }
        // Drawings that are real in shape are shown: a doctype that declares addresses (with a comment that has a quote in it), a bracket in a quoted value, one gzip member, and the rest.
        const QByteArray namespaces =
            "<!DOCTYPE svg PUBLIC \"-//W3C//DTD SVG 1.1//EN\" \"http://www.w3.org/Graphics/SVG/1.1/DTD/svg11.dtd\" [\n"
            "\t<!ENTITY ns_extend \"http://example.com/ns/extend/1.0/\">\n"
            "\t<!-- it's a comment with a \" and a ] in it -->\n"
            "\t<!ENTITY ns_graphs \"http://example.com/ns/graphs/1.0/\">\n"
            "]>\n";
        const QList<QPair<QString, QByteArray>> shown = {
            {"a doctype that declares addresses", "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n" + namespaces + "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:x=\"&ns_extend;\" width=\"100\" height=\"60\">" +
                                                      QByteArray("<rect width=\"1\" height=\"1\" x=\"1\" fill=\"#00f\"/>").repeated(100) + "</svg>"},
            {"addresses used many times", "<!DOCTYPE svg [<!ENTITY ns \"http://example.com/\">]>" + svgOf(QByteArray("<rect xmlns:a=\"&ns;a\" width=\"1\" height=\"1\"/>").repeated(1000))},
            {"a doctype with entities at the limit", "<!DOCTYPE svg [" + manyEntities.left(manyEntities.lastIndexOf("<!ENTITY")) + "]>" + small},
            {"a bracket in a quoted value", svgOf(QByteArray("<rect width=\"1\" height=\"1\" data-note=\"a > b /> c\" data-more='d > e' fill=\"#00f\"/>").repeated(200))},
            {"a bracket in a quoted value of a gradient and a style", svgOf("<rect class=\"a\" width=\"1\" height=\"1\"/>", "<linearGradient id=\"g\" title=\">\"><stop offset=\"0\"/></linearGradient><style title=\"/>\">.a{fill:red}</style>")},
            {"a picture carried in the drawing", svgOf("<image width=\"1\" height=\"1\" xlink:href=\"data:image/png;base64,AAAA\"/>")},
            {"one gzip member", gzipOf(small)},
            {"a style sheet in a style sheet under the limit", svgOf("", "<style>" + css(30000) + "<style>" + css(30000) + "</style>" + css(30000) + "</style>")},
            {"a declaration with a quoted encoding and spaces", "<?xml version=\"1.0\"  encoding = \"UTF-8\"  standalone=\"no\" ?>" + small},
        };
        for (const auto &shape : shown)
            if (!jp::svg::withinParseLimits(shape.second)) failures << shape.first + " (refused)";
        QVERIFY2(failures.isEmpty(), qPrintable(failures.join(", ")));
    }

    void aDrawingOfTooManyPartsOrStopsIsRefusedBeforeItIsRead()
    {
        const QByteArray tooManyStops = stopsOf(jp::svg::kMostGradientStops + 1);
        const QByteArray tooManyParts = svgOf(QByteArray("<rect width=\"1\" height=\"1\" fill=\"#00f\" fill-opacity=\".5\"/>").repeated(jp::svg::kMostParsedElements));   // (and the svg itself)
        qint64 steps = 0;
        QVERIFY(!jp::svg::withinParseLimits(tooManyStops, &steps));
        QVERIFY(steps <= jp::svg::kMostParsedElements);
        steps = 0;
        QVERIFY(!jp::svg::withinParseLimits(tooManyParts, &steps));
        QCOMPARE(steps, qint64(jp::svg::kMostParsedElements) + 1);   // (counting stopped at the first part past the limit, and read no further)
        QVERIFY(!jp::svg::drawsWithin(tooManyStops, QSize(1200, 1200)));
        QVERIFY(!jp::svg::drawsWithin(tooManyParts, QSize(1200, 1200)));
        // Real-shaped files just under each limit are drawn.
        const QByteArray stopsAtLimit = stopsOf(jp::svg::kMostGradientStops - 2);
        const QByteArray partsAtLimit = svgOf(QByteArray("<rect width=\"1\" height=\"1\" fill=\"#00f\"/>").repeated(jp::svg::kMostParsedElements - 2));   // (the svg and its defs are two more)
        steps = 0;
        QVERIFY(jp::svg::withinParseLimits(stopsAtLimit));
        QVERIFY(jp::svg::withinParseLimits(partsAtLimit, &steps));
        QCOMPARE(steps, qint64(jp::svg::kMostParsedElements));
        QVERIFY(jp::svg::drawsWithin(stopsAtLimit, QSize(1200, 1200)));
        QVERIFY(jp::svg::drawsWithin(partsAtLimit, QSize(1200, 1200)));
        // In a document the picture keeps its bytes and shows the gray box: its file was not read by the renderer, and nothing was drawn.
        auto doc = jp::Document::blank(QSizeF(612, 792));
        const qint64 loads = doc->svgLoadsForTest(), made = jp::svg::drawnImagesMadeForTest(), opened = jp::svg::renderersOpenedForTest();
        const QString refused = doc->addImage(tooManyStops, "svg");
        QVERIFY(!refused.isEmpty());
        QCOMPARE(jp::svg::renderersOpenedForTest(), opened);   // (the guard in addImage, alone)
        QVERIFY(doc->image(refused).isNull());
        QVERIFY(doc->pictureTooComplex(refused));
        QCOMPARE(doc->images.value(refused).bytes, tooManyStops);
        QCOMPARE(doc->svgLoadsForTest(), loads);
        QCOMPARE(jp::svg::drawnImagesMadeForTest(), made);
        QCOMPARE(jp::svg::renderersOpenedForTest(), opened);
        QCOMPARE(doc->images.value(refused).pixelSize, QSize(1200, 1200));   // (the file's own shape, as the renderer would have said)
        const QString shown = doc->addImage(stopsAtLimit, "svg");
        QVERIFY(!doc->image(shown).isNull());
        QVERIFY(!doc->pictureTooComplex(shown));
    }

    // Each place the picture path would have read a drawing, on its own: a picture that is not in the document through addImage (ImageData::image), the picture drawn into a window or an
    // export (the renderer's cache), and the drawing made into pixels.
    void eachPlaceThatReadsADrawingRefusesOnItsOwn()
    {
        const QByteArray bomb = stopsOf(5000);
        {
            const qint64 opened = jp::svg::renderersOpenedForTest();
            jp::ImageData data;
            data.format = QStringLiteral("svg");
            data.bytes = bomb;
            QVERIFY(data.image().isNull());   // (ImageData::image, with no addImage before it)
            QVERIFY(data.tooComplexToDraw());
            QCOMPARE(jp::svg::renderersOpenedForTest(), opened);
        }
        {
            const qint64 opened = jp::svg::renderersOpenedForTest(), made = jp::svg::drawnImagesMadeForTest();
            bool refused = false;
            QVERIFY(jp::svg::drawnImage(bomb, QSize(1200, 1200), &refused).isNull());
            QVERIFY(refused);
            QCOMPARE(jp::svg::drawnImagesMadeForTest(), made);
            QCOMPARE(jp::svg::renderersOpenedForTest(), opened);
        }
        {
            auto doc = jp::Document::blank(QSizeF(200, 200));
            auto pic = std::make_shared<jp::PictureItem>();
            // (a picture that came with its picture of pixels: it is not asked for by image(), and goes to the renderer's own cache when it is drawn)
            QImage given(40, 40, QImage::Format_ARGB32);
            given.fill(Qt::white);
            pic->imageId = doc->addImage(bomb, QStringLiteral("svg"), QString(), given);
            QVERIFY(!pic->imageId.isEmpty());
            doc->images[pic->imageId].graphic = true;
            pic->rect = QRectF(20, 20, 100, 100);
            pic->imgRect = QRectF(0, 0, 100, 100);
            doc->pages[0]->items.push_back(pic);
            jp::clearSvgCache();
            const qint64 opened = jp::svg::renderersOpenedForTest();
            jp::LayoutCache cache;
            jp::PaintContext ctx;
            ctx.doc = doc.get();
            ctx.cache = &cache;
            QVERIFY(!jp::Renderer::renderToImage(ctx, 0, 1.0).isNull());
            QCOMPARE(jp::svgCacheStats().parses, 0);   // (the renderer's cache: the guard in cachedSvg, alone, is what keeps this at nothing opened)
            QCOMPARE(jp::svg::renderersOpenedForTest(), opened);
        }
    }

    // ---- The same for a page of a PDF: counted from its objects (those inside forms to any depth), cut to the page, and held ----
    static QByteArray pdfOf(const QList<QByteArray> &objects)
    {
        QByteArray pdf = "%PDF-1.4\n";
        QList<qsizetype> at;
        for (int i = 0; i < objects.size(); ++i) {
            at << pdf.size();
            pdf += QByteArray::number(i + 1) + " 0 obj\n" + objects[i] + "\nendobj\n";
        }
        const qsizetype xref = pdf.size();
        pdf += "xref\n0 " + QByteArray::number(objects.size() + 1) + "\n0000000000 65535 f \n";
        for (qsizetype a : at) pdf += QByteArray::number(a).rightJustified(10, '0') + " 00000 n \n";
        return pdf + "trailer << /Size " + QByteArray::number(objects.size() + 1) + " /Root 1 0 R >>\nstartxref\n" + QByteArray::number(xref) + "\n%%EOF\n";
    }
    static QByteArray streamOf(const QByteArray &dict, const QByteArray &data) { return "<< " + dict + " /Length " + QByteArray::number(data.size()) + " >>\nstream\n" + data + "\nendstream"; }
    // A page 200 by 100 points with `content`, and what it needs in /Resources.
    static QByteArray pagePdf(const QByteArray &content, const QByteArray &resources = "/ExtGState << /G << /ca 0.5 >> >> /Font << /F1 << /Type /Font /Subtype /Type1 /BaseFont /Helvetica >> >>")
    {
        return pdfOf({"<< /Type /Catalog /Pages 2 0 R >>", "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
                      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Resources << " + resources + " >> /Contents 4 0 R >>", streamOf("", content)});
    }
    // The same page with its fills in `depth` forms inside one another.
    static QByteArray nestedPdf(int depth, int fills)
    {
        QList<QByteArray> objects = {"<< /Type /Catalog /Pages 2 0 R >>", "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
                                     "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Resources << /XObject << /F0 5 0 R >> >> /Contents 4 0 R >>", streamOf("", "/F0 Do")};
        for (int i = 0; i < depth; ++i) {
            const bool inner = i == depth - 1;
            const QByteArray resources = inner ? "/Resources << /ExtGState << /G << /ca 0.5 >> >> >>" : "/Resources << /XObject << /F0 " + QByteArray::number(6 + i) + " 0 R >> >>";
            objects << streamOf("/Type /XObject /Subtype /Form /BBox [0 0 200 100] " + resources, inner ? QByteArray("/G gs 0 0 1 rg 0 0 200 100 re f\n").repeated(fills) : QByteArray("/F0 Do"));
        }
        return pdfOf(objects);
    }

    void aPdfPagesDrawingWorkIsCountedFromItsObjectsToAnyDepth()
    {
        jp::initCore();
        const QSize px(1200, 600);
        // The page's own fills: a full-page see-through fill is 9 nanoseconds a pixel, and a plain one a fraction of that.
        const jp::PdfDocument one(pagePdf("/G gs 0 0 1 rg 0 0 200 100 re f\n")), plain(pagePdf("0 0 1 rg 0 0 200 100 re f\n"));
        QVERIFY(one.isValid() && plain.isValid());
        const jp::PdfPageCost cost = one.pageCost(0, px);
        QCOMPARE(cost.objects, 1.0);
        QCOMPARE(cost.alphaPx, 1200.0 * 600);
        QCOMPARE(plain.pageCost(0, px).opaquePx, 1200.0 * 600);
        QVERIFY(jp::PdfDocument::weigh(cost) > 10 * jp::PdfDocument::weigh(plain.pageCost(0, px)));
        // Forms to any depth (they were counted to 8, and the rest drawn): 12 forms inside one another, with the fills in the innermost.
        const jp::PdfDocument deep(nestedPdf(12, 1500)), shallow(nestedPdf(3, 1500));
        QVERIFY(deep.isValid() && shallow.isValid());
        QCOMPARE(deep.pageCost(0, px).forms, 12.0);
        QCOMPARE(deep.pageCost(0, px).alphaPx, 1500.0 * 1200 * 600);
        QCOMPARE(deep.pageCost(0, px).alphaPx, shallow.pageCost(0, px).alphaPx);
        QVERIFY(deep.drawingWork(0, px) > jp::kMostPageWork);
        QVERIFY(deep.tooComplex(0));
        QVERIFY(deep.render(0, px).isNull());
        QVERIFY(!deep.play(nullptr, 0, QRectF(0, 0, 200, 100)));
        // A form's work is its parts', and an empty form is a form: counted as one object, and as its own cost (the form's own box is a clip, not a fill).
        const jp::PdfDocument empty(nestedPdf(2, 0));
        QVERIFY(empty.drawingWork(0, px) < 100000000);
        QVERIFY(!empty.render(0, px).isNull());
    }

    void aPdfPageIsCountedCutToThePageAndInWholeNumbers()
    {
        jp::initCore();
        const QSize px(1200, 600);
        // A hairline with a length of a billion points counts what is on the page, and is drawn.
        const jp::PdfDocument line(pagePdf("0 0 1 RG 1 w -1000000000 40 m 700 40 l S\n", "/ExtGState << >>"));
        QVERIFY(line.isValid());
        QVERIFY(line.pageCost(0, px).opaquePx <= 1200.0 * 600);
        QVERIFY(line.drawingWork(0, px) < 100000000);
        QVERIFY(!line.render(0, px).isNull());
        // Shapes billions of points wide, many of them: the counts are the page's, never past it (they went past 9e18 and came out below nothing).
        QByteArray huge = QByteArray("0 0 1 rg -2000000000 -2000000000 m 2000000000 -2000000000 l 2000000000 2000000000 l f\n").repeated(2000);
        const jp::PdfDocument wide(pagePdf(huge, "/ExtGState << >>"));
        QVERIFY(wide.isValid());
        QCOMPARE(wide.pageCost(0, px).opaquePx, 2000.0 * 1200 * 600);
        const qint64 work = wide.drawingWork(0, px);
        QVERIFY(work > 0 && work < (qint64(1) << 60));
        QCOMPARE(jp::PdfDocument::weigh(jp::PdfPageCost()) , qint64(0));
        jp::PdfPageCost enormous;
        enormous.alphaPx = 1e300;
        QCOMPARE(jp::PdfDocument::weigh(enormous), qint64(9000000000000000000LL));   // (saturates, never wraps)
        // A page of 13,000 one-letter text objects (a table, as they come) is drawn.
        QByteArray table;
        for (int i = 0; i < 13000; ++i) table += "BT /F1 6 Tf 1 0 0 1 " + QByteArray::number(2 + (i % 100) * 1.9) + " " + QByteArray::number(2 + (i / 100) * 0.7) + " Tm (a) Tj ET\n";
        const jp::PdfDocument letters(pagePdf(table));
        QVERIFY(letters.isValid());
        QCOMPARE(letters.pageCost(0, px).textObjects, 13000.0);
        QVERIFY(letters.pageCost(0, px).textLetters < 13000.0 * 6);
        QVERIFY(letters.drawingWork(0, px) < jp::kMostPageWork / 10);
        QVERIFY(!letters.render(0, px).isNull());
    }

    // A PDF that is too much to draw is the publication's all the same: bytes kept as they were, the page shown as a placeholder, and the person told.
    void aPdfPastItsBudgetKeepsItsBytes()
    {
        jp::initCore();
        const QByteArray pdf = nestedPdf(10, 6000);   // (a page 200 by 100 points is drawn at 2,400 pixels: 6,000 see-through fills of it)
        auto doc = jp::Document::blank(QSizeF(612, 792));
        const QString id = doc->addImage(pdf, QStringLiteral("pdf"));
        QVERIFY(!id.isEmpty());
        QCOMPARE(doc->images.value(id).bytes, pdf);
        QVERIFY(doc->image(id).isNull());
        QVERIFY(doc->pictureTooComplex(id));
        QVERIFY(doc->takeTooComplexNotice());
        QVERIFY(!doc->takeTooComplexNotice());
        // One that is fine is drawn.
        const QString fine = doc->addImage(pagePdf("0 0 1 rg 0 0 200 100 re f\n"), QStringLiteral("pdf"));
        QVERIFY(!fine.isEmpty());
        QVERIFY(!doc->image(fine).isNull());
        QVERIFY(!doc->pictureTooComplex(fine));
    }

    // ---- What a PDF page's objects hide: the cells of a tiling pattern, and the glyph procedures of a Type 3 font, counted from their own content ----
    // A page 200 by 100 points whose one fill is painted with pattern P1 (object 5); `patterns` are objects 5, 6...
    static QByteArray tilingPdf(const QList<QByteArray> &patterns)
    {
        QList<QByteArray> objects = {"<< /Type /Catalog /Pages 2 0 R >>", "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
                                     "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Resources << /Pattern << /P1 5 0 R >> >> /Contents 4 0 R >>",
                                     streamOf("", "/Pattern cs /P1 scn 0 0 200 100 re f\n")};
        return pdfOf(objects + patterns);
    }
    // A cell `cell` units across that is repeated every `step`, painted with `content`, and the patterns it names (`uses`, as "/P2 6 0 R").
    static QByteArray tile(double cell, double step, const QByteArray &content, const QByteArray &uses = QByteArray())
    {
        return streamOf("/PatternType 1 /PaintType 1 /TilingType 1 /BBox [0 0 " + QByteArray::number(cell) + " " + QByteArray::number(cell) + "] /XStep " + QByteArray::number(step) + " /YStep " +
                            QByteArray::number(step) + " /Resources << " + (uses.isEmpty() ? QByteArray() : "/Pattern << " + uses + " >>") + " >>",
                        content);
    }
    static QSize pagePx() { return QSize(1200, 600); }
    static double workOfPdf(const QByteArray &pdf) { return double(jp::PdfDocument(pdf).drawingWork(0, pagePx())); }

    void aTilingPatternIsCountedByTheCellsItFillsAndWhatIsInEach()
    {
        jp::initCore();
        const QByteArray cell = "1 0 0 rg 0 0 1 1 re f\n";
        // A cell of 0.01 point repeated over the page (4.8 billion cells, which took over two minutes) is more than a page may take; one of 10 points is not.
        const jp::PdfDocument tiny(tilingPdf({tile(1, 0.01, cell)})), plain(tilingPdf({tile(10, 10, cell)}));
        QVERIFY(tiny.isValid() && plain.isValid());
        QVERIFY(tiny.drawingWork(0, pagePx()) > jp::kMostPageWork);
        QVERIFY(tiny.tooComplex(0));
        QVERIFY(tiny.render(0, pagePx()).isNull());
        QVERIFY(plain.drawingWork(0, pagePx()) < jp::kMostPageWork / 100);
        QVERIFY(!plain.render(0, pagePx()).isNull());
        // The count follows the number of cells: a step half as long is four times the cells.
        const double coarse = workOfPdf(tilingPdf({tile(2, 0.2, cell)})), fine = workOfPdf(tilingPdf({tile(2, 0.1, cell)}));
        QVERIFY(fine > 3.5 * coarse && fine < 4.5 * coarse);
        // What is in each cell counts for each cell: a cell of a hundred fills costs more than a cell of one.
        QByteArray many;
        for (int i = 0; i < 100; ++i) many += "/G gs 0 0 1 rg 0 0 1 1 re f\n";
        QVERIFY(workOfPdf(tilingPdf({tile(2, 0.2, many)})) > 20 * coarse);
        // A pattern inside a pattern multiplies: cells of 10 points each holding 100 cells of its own are as many small cells as the page holds, as a pattern on the page itself would be.
        const double flat = workOfPdf(tilingPdf({tile(1, 1, cell)}));
        const double nested = workOfPdf(tilingPdf({tile(10, 10, "/Pattern cs /P2 scn 0 0 10 10 re f\n", "/P2 6 0 R"), tile(1, 1, cell)}));
        QVERIFY(nested >= flat);
        QVERIFY(nested < 3 * flat);
        QVERIFY(workOfPdf(tilingPdf({tile(10, 0.05, "/Pattern cs /P2 scn 0 0 10 10 re f\n", "/P2 6 0 R"), tile(10, 0.05, cell)})) > jp::kMostPageWork);
        // A pattern that uses itself is more than a page may take, and is not followed for ever.
        QVERIFY(workOfPdf(tilingPdf({tile(10, 10, "/Pattern cs /P1 scn 0 0 10 10 re f\n", "/P1 5 0 R")})) > double(jp::kMostPageWork));
    }

    // A page of text in a Type 3 font whose glyph (`proc`) is drawn for each letter.
    static QByteArray type3Pdf(const QByteArray &proc, int lines, int letters)
    {
        QByteArray text = "BT /F1 2 Tf 4 90 Td 2 TL\n";
        for (int i = 0; i < lines; ++i) text += "(" + QByteArray(letters, 'a') + ") Tj T*\n";
        text += "ET";
        return pdfOf({"<< /Type /Catalog /Pages 2 0 R >>", "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
                      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Resources << /Font << /F1 5 0 R >> >> /Contents 4 0 R >>", streamOf("", text),
                      "<< /Type /Font /Subtype /Type3 /FontBBox [0 0 600 600] /FontMatrix [0.001 0 0 0.001 0 0] /CharProcs << /a 6 0 R >> /Encoding << /Type /Encoding /Differences [97 /a] >> "
                      "/FirstChar 97 /LastChar 97 /Widths [600] /Resources << /ExtGState << /G << /ca 0.5 >> >> >> >>",
                      streamOf("", proc)});
    }

    void aType3GlyphIsCountedFromItsProcedureForEachLetter()
    {
        jp::initCore();
        // A glyph that paints a see-through square a hundred thousand units across, for the 600 letters (it took 32 seconds), is more than a page may take; a glyph that is a small square is not.
        const QByteArray heavy = "600 0 d0 /G gs 0 0 1 rg -50000 -50000 100000 100000 re f", light = "600 0 d0 0 0 500 500 re f";
        const jp::PdfDocument big(type3Pdf(heavy, 4, 150)), small(type3Pdf(light, 4, 150));
        QVERIFY(big.isValid() && small.isValid());
        QVERIFY(big.drawingWork(0, pagePx()) > jp::kMostPageWork);
        QVERIFY(big.tooComplex(0));
        QVERIFY(big.render(0, pagePx()).isNull());
        QVERIFY(small.drawingWork(0, pagePx()) < jp::kMostPageWork / 100);
        QVERIFY(!small.render(0, pagePx()).isNull());
        // The procedure is counted once and charged for each letter: twice the letters, twice what the glyphs add.
        const double one = double(jp::PdfDocument(type3Pdf(heavy, 2, 50)).pageCost(0, pagePx()).viaWork), two = double(jp::PdfDocument(type3Pdf(heavy, 4, 50)).pageCost(0, pagePx()).viaWork);
        QVERIFY(one > 0);
        QVERIFY(two > 1.8 * one && two < 2.2 * one);
        // A glyph that is one picture is made once, and placed for each letter after: each letter adds a placing, not a drawing.
        const QByteArray picture = "600 0 0 0 500 500 d1 q 500 0 0 500 0 0 cm BI /W 40 /H 40 /BPC 8 /CS /G ID " + QByteArray(1600, 'x') + "\nEI Q";
        const jp::PdfPageCost few = jp::PdfDocument(type3Pdf(picture, 1, 20)).pageCost(0, pagePx()), lots = jp::PdfDocument(type3Pdf(picture, 10, 20)).pageCost(0, pagePx());
        QVERIFY(few.viaWork > 0);
        QVERIFY(lots.textLetters > 5 * few.textLetters);
        QVERIFY((lots.viaWork - few.viaWork) / (lots.textLetters - few.textLetters) < 3000);
    }

    // A page that draws form 1, which draws form 2 `calls` times, and so on for `levels` forms (the last draws a fill); the contents of the forms may be compressed.
    static QByteArray formsPdf(int levels, int calls, bool deflate = false)
    {
        QList<QByteArray> objects = {"<< /Type /Catalog /Pages 2 0 R >>", "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
                                     "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Resources << /XObject << /F 5 0 R >> >> /Contents 4 0 R >>", streamOf("", "/F Do")};
        for (int i = 0; i < levels; ++i) {
            const bool last = i == levels - 1;
            const QByteArray content = last ? QByteArray("0 0 100 100 re f") : QByteArray("0 0 5 5 re f ") + QByteArray("/F Do ").repeated(calls);
            const QByteArray dict = "/Type /XObject /Subtype /Form /BBox [0 0 200 100] /Resources << " + (last ? QByteArray() : "/XObject << /F " + QByteArray::number(6 + i) + " 0 R >>") + " >>";
            objects << (deflate ? streamOf(dict + " /Filter /FlateDecode", qCompress(content).mid(4)) : streamOf(dict, content));
        }
        return pdfOf(objects);
    }

    // Forms that draw forms: a reader makes an object of each time one is drawn, so the count multiplies the uses (it was the page's objects only, and a page where each form drew the next
    // twice was read by the reader first: 16 GB in 40 seconds).
    void formsThatDrawFormsAreCountedByTheirUsesBeforeThePageIsRead()
    {
        jp::initCore();
        // Eight forms, each drawing the next twice, make 255 forms: drawn.
        const jp::PdfDocument few(formsPdf(8, 2));
        QVERIFY(few.isValid());
        QCOMPARE(few.pageCost(0, pagePx()).forms, 255.0);
        QVERIFY(!few.render(0, pagePx()).isNull());
        // Forty, as a form may be inside forty others: 2^40 uses. Not read at all (no object is walked), and over its budget, in the plain and in the compressed form.
        for (bool deflate : {false, true}) {
            const jp::PdfDocument many(formsPdf(40, 2, deflate));
            QVERIFY(many.isValid());
            const jp::PdfPageCost cost = many.pageCost(0, pagePx());
            QVERIFY(cost.capped);
            QCOMPARE(cost.objects, 0.0);
            QVERIFY(many.drawingWork(0, pagePx()) > jp::kMostPageWork);
            QVERIFY(many.tooComplex(0));
            QVERIFY(many.render(0, pagePx()).isNull());
        }
        // A thousand uses in each of forty forms is more than a number can say: counted as over its budget, not past it.
        const jp::PdfDocument wide(formsPdf(40, 1000));
        QVERIFY(wide.isValid());
        QVERIFY(wide.drawingWork(0, pagePx()) > jp::kMostPageWork);
        QVERIFY(wide.render(0, pagePx()).isNull());
        // Each form drawn once, as deep as forms go, is what a page of nested forms is: drawn.
        QVERIFY(!jp::PdfDocument(formsPdf(30, 1)).render(0, pagePx()).isNull());
    }

    // ---- Print and export: a picture that is too complex to draw is a gray box there, and the person is told before, once ----
    static QByteArray heavySvg()
    {
        QByteArray parts;
        for (int i = 0; i < 1000; ++i) parts += "<rect width=\"100\" height=\"100\" fill=\"#0a0\" fill-opacity=\".5\"/>";
        return "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"100\" height=\"100\" viewBox=\"0 0 100 100\">" + parts + "</svg>";
    }
    static std::unique_ptr<jp::Document> documentWithPictures(const QList<QByteArray> &svgs)
    {
        auto doc = jp::Document::blank(QSizeF(612, 792));
        for (int i = 0; i < svgs.size(); ++i) {
            const QString id = doc->addImage(svgs[i], QStringLiteral("svg"));
            auto pic = std::make_shared<jp::PictureItem>();
            pic->rect = QRectF(50, 50 + 120 * i, 100, 100);
            pic->imgRect = QRectF(0, 0, 100, 100);
            pic->imageId = id;
            doc->pages[0]->items.push_back(pic);
        }
        return doc;
    }
    static QByteArray lightSvg() { return "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"100\" height=\"100\" viewBox=\"0 0 100 100\"><rect width=\"60\" height=\"60\" fill=\"#00f\"/></svg>"; }

    void theDesignCheckerNamesAPictureThatPrintsAsAGrayBox()
    {
        jp::initCore();
        jp::MainWindow w;
        w.show();
        w.editor()->setDocument(documentWithPictures({heavySvg(), lightSvg(), heavySvg()}));
        QCOMPARE(w.editor()->doc()->tooComplexPictureCount(), 2);
        w.showTaskPane(QStringLiteral("designchecker"));
        w.refreshUi();
        QStringList found;
        for (auto *l : w.findChildren<QListWidget *>())
            for (int i = 0; i < l->count(); ++i) found << l->item(i)->text();
        QCOMPARE(found.count(QStringLiteral("A picture is too complex to draw and will print as a gray box. (Page 1)")), 2);
    }

    void aPictureTooComplexToDrawIsAskedAboutOnceBeforeAnExport()
    {
        jp::initCore();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::MainWindow w;
        w.show();
        w.editor()->setDocument(documentWithPictures({heavySvg(), heavySvg()}));
        int asked = 0, count = 0;
        bool goOn = false;
        jp::setGrayBoxStandIn([&](int n, jp::GrayBoxJob job) {
            ++asked;
            count = n;
            return goOn && job == jp::GrayBoxJob::Export;
        });
        const QString pdf = dir.filePath(QStringLiteral("a.pdf"));
        w.exportPdf(pdf, false, false);
        QCOMPARE(asked, 1);
        QCOMPARE(count, 2);   // (one question, naming both)
        QVERIFY(!QFileInfo::exists(pdf));
        goOn = true;
        w.exportPdf(pdf, false, false);
        QCOMPARE(asked, 2);
        QVERIFY(QFileInfo(pdf).size() > 0);
        // A document with none is not asked.
        w.editor()->setDocument(documentWithPictures({lightSvg()}));
        w.exportPdf(dir.filePath(QStringLiteral("b.pdf")), false, false);
        QCOMPARE(asked, 2);
        jp::setGrayBoxStandIn({});
    }

    // The words under the mark of a picture too complex to draw are drawn only where they lie whole in the frame (a small frame cut them off at its edge): the box they go in is inside the frame
    // and as high as the words need, and a frame too small for them has the mark alone.
    void theWordsUnderThePlaceholderMarkAreLeftOutOfAFrameTooSmallForThem()
    {
        jp::initCore();
        QFont font;
        font.setPixelSize(12);
        const QFontMetricsF fm(font);
        const QString text = QStringLiteral("This picture is too complex to draw.");
        QRectF where;
        QVERIFY(jp::tooComplexNoteFits(QRectF(10, 20, 400, 300), fm, 1, text, &where));
        QVERIFY(QRectF(10, 20, 400, 300).contains(where));
        QVERIFY(where.height() >= fm.height());
        // A frame that is too small has none, for each size of a range; and where they are drawn they lie in the frame, however it is shaped.
        int drawn = 0, left = 0;
        for (double w : {20.0, 30.0, 40.0, 60.0, 90.0, 140.0, 220.0, 400.0})
            for (double h : {20.0, 30.0, 40.0, 60.0, 90.0, 140.0, 220.0}) {
                const QRectF frame(5, 7, w, h);
                if (jp::tooComplexNoteFits(frame, fm, 1, text, &where)) {
                    ++drawn;
                    QVERIFY2(frame.contains(where), qPrintable(QStringLiteral("%1 by %2").arg(w).arg(h)));
                    QVERIFY(where.height() >= fm.height() - 0.01);
                    const QRectF need = fm.boundingRect(QRectF(0, 0, where.width(), 1e6), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, text);
                    QVERIFY(frame.bottom() - where.top() >= need.height());   // (the last line is not cut off at the frame's bottom)
                } else ++left;
            }
        QVERIFY(drawn > 0 && left > 0);
        QVERIFY(!jp::tooComplexNoteFits(QRectF(0, 0, 30, 30), fm, 1, text, &where));
        // A frame whose unit is only a twentieth of a pixel is a frame the words do not fit in, whatever its size in units says.
        QVERIFY(jp::tooComplexNoteFits(QRectF(0, 0, 400, 300), fm, 1, text, &where));
        QVERIFY(!jp::tooComplexNoteFits(QRectF(0, 0, 400, 300), fm, 0.05, text, &where));
    }

    // The question itself, the same in the four programs: its words count the pictures, and nothing is asked for none.
    void theGrayBoxQuestionNamesHowManyAndAsksOnlyWhenThereAreSome()
    {
        QVERIFY(jp::askGrayBoxes(nullptr, 0, jp::GrayBoxJob::Print));
        QVERIFY(jp::grayBoxQuestion(1, jp::GrayBoxJob::Print).contains(QLatin1String("1 picture is too complex")));
        QVERIFY(jp::grayBoxQuestion(3, jp::GrayBoxJob::Print).contains(QLatin1String("3 ")));
        QVERIFY(jp::grayBoxQuestion(2, jp::GrayBoxJob::Export).contains(QLatin1String("exported")));
        QVERIFY(jp::grayBoxQuestion(2, jp::GrayBoxJob::Print).contains(QLatin1String("print")));
        const int before = jp::grayBoxQuestionsAsked();
        jp::setGrayBoxStandIn([](int, jp::GrayBoxJob) { return true; });
        QVERIFY(jp::askGrayBoxes(nullptr, 0, jp::GrayBoxJob::Export));
        QCOMPARE(jp::grayBoxQuestionsAsked(), before);
        QVERIFY(jp::askGrayBoxes(nullptr, 2, jp::GrayBoxJob::Export));
        QCOMPARE(jp::grayBoxQuestionsAsked(), before + 1);
        jp::setGrayBoxStandIn({});
    }

    // The Print page asks before it prints (to a printer and to a PDF file, naming how many) and a gray box is what the printed page holds in the drawing's place: a light picture beside it is drawn.
    void thePrintPageAsksAboutGrayBoxesAndPrintsOneInTheDrawingsPlace()
    {
        jp::initCore();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QList<QPair<int, jp::GrayBoxJob>> asked;
        bool goOn = false;
        jp::setGrayBoxStandIn([&](int n, jp::GrayBoxJob job) {
            asked << qMakePair(n, job);
            return goOn;
        });
        jp::setPrinterNamesStandIn([] { return QStringList{QStringLiteral("Front Desk")}; });
        jp::setPrintNoticeStandIn([](const QString &, const QString &) {});
        const QString target = dir.filePath(QStringLiteral("gray.pdf"));
        jp::setSavePathStandIn([&](const QString &, const QString &, const QString &, QString *) { return target; });
        int sent = 0;
        jp::setPrintObserver([&](const QJsonObject &, const jp::PrintReport &, const QPrinter *) { ++sent; });
        const auto done = qScopeGuard([] {
            jp::setGrayBoxStandIn({});
            jp::setPrinterNamesStandIn(nullptr);
            jp::setPrintNoticeStandIn(nullptr);
            jp::setSavePathStandIn(nullptr);
            jp::setPrintObserver(nullptr);
        });
        jp::MainWindow w;
        w.resize(1400, 900);
        w.editor()->setDocument(documentWithPictures({heavySvg(), lightSvg()}));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto printButton = [&] {
            for (QPushButton *b : w.findChildren<QPushButton *>())
                if (b->text() == QStringLiteral("Print") && b->property("primary").toBool()) return b;
            return static_cast<QPushButton *>(nullptr);
        };
        w.showBackstage(QStringLiteral("print"));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        auto *printer = w.findChild<QComboBox *>(QStringLiteral("printPrinter"));
        QVERIFY(printer);
        QVERIFY(printer->count() >= 2);
        w.findChild<QComboBox *>(QStringLiteral("printPaper"))->setCurrentIndex(5);   // (the publication's own size)
        // A printer: asked once, one picture, to print; Cancel sends nothing.
        printer->setCurrentIndex(0);
        QVERIFY(printButton());
        printButton()->click();
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked[0].first, 1);
        QVERIFY(asked[0].second == jp::GrayBoxJob::Print);
        QCOMPARE(sent, 0);
        // A PDF file from the same page: asked as an export, and Cancel makes no file.
        asked.clear();
        printer->setCurrentIndex(printer->count() - 1);
        printButton()->click();
        QCOMPARE(asked.size(), 1);
        QVERIFY(asked[0].second == jp::GrayBoxJob::Export);
        QCOMPARE(sent, 0);
        QVERIFY(!QFileInfo::exists(target));
        // Going on prints the page: a gray box where the heavy drawing is, the light one drawn.
        goOn = true;
        printButton()->click();
        QCOMPARE(asked.size(), 2);
        QCOMPARE(sent, 1);
        QFile f(target);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        const jp::PdfDocument pdf(bytes);
        QVERIFY(pdf.isValid());
        const QImage page = pdf.render(0, QSize(612, 792)).convertToFormat(QImage::Format_RGB32);
        QVERIFY(!page.isNull());
        int gray = 0, green = 0, blue = 0;
        for (int y = 50; y < 150; ++y)
            for (int x = 50; x < 150; ++x) {
                const QColor c = page.pixelColor(x, y);
                if (qAbs(c.red() - 236) < 12 && qAbs(c.green() - 236) < 12 && qAbs(c.blue() - 236) < 12) ++gray;
                if (c.green() > c.red() + 40 && c.green() > c.blue() + 40) ++green;
            }
        for (int y = 170; y < 270; ++y)
            for (int x = 50; x < 150; ++x) {
                const QColor c = page.pixelColor(x, y);
                if (c.blue() > c.red() + 100 && c.blue() > c.green() + 100) ++blue;
            }
        QVERIFY2(gray > 3000, qPrintable(QString::number(gray)));   // (the placeholder fills its frame)
        QCOMPARE(green, 0);   // (the drawing is not there)
        QVERIFY2(blue > 1000, qPrintable(QString::number(blue)));   // (the light picture is)
        w.hideBackstage();
        // The Print command (the system's print window, which a test answers): asked after the window is accepted, and Cancel prints nothing.
        const QString direct = dir.filePath(QStringLiteral("direct.pdf"));
        int shown = 0;
        jp::setPrintDialogStandIn([&](QPrintDialog &dialog) {
            ++shown;
            dialog.printer()->setOutputFormat(QPrinter::PdfFormat);
            dialog.printer()->setOutputFileName(direct);
            return int(QDialog::Accepted);
        });
        const auto windowDone = qScopeGuard([] { jp::setPrintDialogStandIn(nullptr); });
        asked.clear();
        goOn = false;
        w.act(QStringLiteral("file.printNow"))->trigger();
        QCOMPARE(shown, 1);
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked[0].first, 1);
        QVERIFY(asked[0].second == jp::GrayBoxJob::Print);
        QVERIFY(!QFileInfo::exists(direct));
        goOn = true;
        w.act(QStringLiteral("file.printNow"))->trigger();
        QCOMPARE(asked.size(), 2);
        QVERIFY(QFileInfo(direct).size() > 0);
    }

    // The pictures of a block are found in its text as it is written, however: indented, with its picture names and base64 written with escapes ("\/" for a slash, b for b), and
    // beside strings of the same key "data" that are not pictures (they stay in the structure).
    void aBlocksPicturesAreFoundWhereTheyAreWritten()
    {
        jp::initCore();
        QByteArray bitmap = bitmapOfSize(100, 4000);
        bitmap.replace(3000, 900, QByteArray(900, '\xFF'));   // (base64 of it has many slashes)
        auto plain = QJsonDocument::fromJson(blockOfPictures({bitmap}));
        QJsonObject o = plain.object();
        QJsonArray items = o[QStringLiteral("items")].toArray();
        QJsonObject extra = items.first().toObject();
        extra[QStringLiteral("data")] = QStringLiteral("not a picture");
        items.append(extra);
        o[QStringLiteral("items")] = items;
        QByteArray text = QJsonDocument(o).toJson(QJsonDocument::Indented);
        QVERIFY(text.contains("  \"data\": \"") && text.contains("/"));
        QByteArray escaped = text;
        const int at = escaped.indexOf("\"img0\": {");
        QVERIFY(at > 0);
        escaped.replace(at, 6, "\"img\\u0030\"");
        escaped.replace(escaped.indexOf("\"data\": \"", at) , 0, QByteArray());
        QByteArray slashes = escaped.mid(escaped.indexOf("\"data\": \"", at));
        slashes.replace("/", "\\/");
        escaped = escaped.left(escaped.indexOf("\"data\": \"", at)) + slashes;
        for (const QByteArray &block : {text, escaped}) {
            jp::Editor ed;
            ed.setDocument(jp::Document::blank(QSizeF(612, 792)));
            QSignalSpy said(&ed, &jp::Editor::status);
            const QStringList made = ed.insertItemsJson(block, QStringLiteral("Paste"));
            QCOMPARE(made.size(), 2);
            QVERIFY(said.isEmpty());
            QCOMPARE(ed.doc()->images.size(), 1);
            QVERIFY(ed.doc()->images.first().bytes == bitmap);
        }
    }

    // A picture file's resolution is read from its header (PNG, JPEG, and BMP say it in a few bytes) and is what a decode of it gives: at several resolutions, and none (the file
    // then has what a picture read without one has). A kind that keeps it elsewhere (TIFF) says so, and the caller reads it from the picture it decodes anyway.
    void aPicturesResolutionIsReadFromItsHeader()
    {
        jp::initCore();
        const int none = QImage(1, 1, QImage::Format_Mono).dotsPerMeterX();
        for (const char *format : {"PNG", "JPG", "BMP"}) {
            for (const int dpi : {0, 72, 96, 150, 300, 600}) {
                QImage img(40, 30, QImage::Format_RGB32);
                img.fill(Qt::red);
                img.setDotsPerMeterX(int(dpi / 0.0254));
                img.setDotsPerMeterY(int(dpi / 0.0254));
                QByteArray bytes;
                QBuffer out(&bytes);
                out.open(QIODevice::WriteOnly);
                QVERIFY(img.save(&out, format));
                int dpm = -1;
                QVERIFY2(jp::pictureHeaderResolution(bytes, &dpm), format);
                const int decoded = QImage::fromData(bytes).dotsPerMeterX();
                QVERIFY2(dpm >= 0, qPrintable(QStringLiteral("%1 at %2 dpi").arg(QLatin1String(format)).arg(dpi)));
                QCOMPARE(dpm > 0 ? dpm : none, decoded);
            }
        }
        // Not a picture, and a header cut short, give none, and read nothing past what is there.
        int dpm = -1;
        QVERIFY(!jp::pictureHeaderResolution(QByteArray("not a picture at all"), &dpm));
        QCOMPARE(dpm, 0);
        for (const QByteArray &whole : {headerOnlyPng(40, 30, 8, 2, 11811), QByteArray("\xFF\xD8\xFF\xE0\x00\x10JFIF\0\x01\x01\x01\x00\x48\x00\x48", 18), QByteArray("BM") + QByteArray(60, '\0')})
            for (int cut = 0; cut <= whole.size(); ++cut) {
                dpm = -1;
                jp::pictureHeaderResolution(whole.left(cut), &dpm);
                QVERIFY(dpm >= 0);
            }
        // A PNG's chunks are read until the pixels begin (11,811 dots a meter is 300 dpi).
        QVERIFY(jp::pictureHeaderResolution(headerOnlyPng(40, 30, 8, 2, 11811), &dpm));
        QCOMPARE(dpm, 11811);
        if (QImageWriter::supportedImageFormats().contains("tiff")) {
            QImage img(40, 30, QImage::Format_RGB32);
            img.fill(Qt::red);
            QByteArray bytes;
            QBuffer out(&bytes);
            out.open(QIODevice::WriteOnly);
            QVERIFY(img.save(&out, "TIFF"));
            QVERIFY(!jp::pictureHeaderResolution(bytes, &dpm));
        }
    }

    // Insert Picture takes the picture's resolution from its header and decodes nothing for it: a picture of 1,200 by 600 pixels at 300 dpi comes in 288 by 144 points. The file here is
    // only its header (no pixels), so a decode made to read the resolution would find nothing and give the 96 dpi default; and decodes are counted (none at insert, one when the picture
    // is drawn, for a kind whose header has the resolution; one in all for a kind that keeps it in the picture: it is read from the decode the publication keeps).
    void insertPictureReadsTheResolutionWithoutADecode()
    {
        jp::initCore();
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const jp::Document *d = w.editor()->doc();
        auto near = [](const QSizeF &a, const QSizeF &b) { return std::abs(a.width() - b.width()) < 0.01 && std::abs(a.height() - b.height()) < 0.01; };   // (11,811 dots a meter is 299.9994 dpi)
        // The header alone.
        const QString bare = writeFile(dir.filePath(QStringLiteral("bare.png")), headerOnlyPng(1200, 600, 8, 2, 11811));
        qint64 decodes = jp::Document::imageDecodesForTest(), guarded = jp::pictureDecodesForTest();
        w.insertFiles({bare}, QPointF(-1, -1));
        QCOMPARE(int(d->pages[0]->items.size()), 1);
        QVERIFY(near(d->pages[0]->items.back()->rect.size(), QSizeF(288, 144)));
        QCOMPARE(jp::Document::imageDecodesForTest(), decodes);
        QCOMPARE(jp::pictureDecodesForTest(), guarded);
        // A real picture: one decode in all, made when it is drawn.
        QImage img(1200, 600, QImage::Format_RGB32);
        img.fill(QColor(30, 120, 60));
        img.setDotsPerMeterX(11811);
        img.setDotsPerMeterY(11811);
        const QString real = dir.filePath(QStringLiteral("real.png"));
        QVERIFY(img.save(real));
        decodes = jp::Document::imageDecodesForTest();
        guarded = jp::pictureDecodesForTest();
        w.insertFiles({real}, QPointF(-1, -1));
        QCOMPARE(int(d->pages[0]->items.size()), 2);
        const auto *pic = dynamic_cast<const jp::PictureItem *>(d->pages[0]->items.back().get());
        QVERIFY(pic);
        QVERIFY(near(pic->rect.size(), QSizeF(288, 144)));
        QCOMPARE(jp::Document::imageDecodesForTest(), decodes);
        QCOMPARE(jp::pictureDecodesForTest(), guarded);
        QVERIFY(!d->image(pic->imageId).isNull());
        QCOMPARE(jp::Document::imageDecodesForTest(), decodes + 1);
        QCOMPARE(jp::pictureDecodesForTest(), guarded + 1);
        // A kind that keeps its resolution outside its header (TIFF): read from the picture the publication draws, which is decoded once and kept.
        if (QImageWriter::supportedImageFormats().contains("tiff")) {
            const QString tiff = dir.filePath(QStringLiteral("real.tif"));
            QVERIFY(img.save(tiff, "TIFF"));
            decodes = jp::Document::imageDecodesForTest();
            w.insertFiles({tiff}, QPointF(-1, -1));
            const auto *made = dynamic_cast<const jp::PictureItem *>(d->pages[0]->items.back().get());
            QVERIFY(made);
            QVERIFY(near(made->rect.size(), QSizeF(288, 144)));
            QVERIFY(!d->image(made->imageId).isNull());
            QCOMPARE(jp::Document::imageDecodesForTest(), decodes + 1);
        }
    }

    // A publication's stored thumbnail, the preview picture of a .pub file (a bitmap in its summary information), a picture chosen for a bullet, and a bitmap inside a metafile are
    // judged from the header, by the guard every picture goes through, before a pixel is made: a file of 2 MB can declare 16,384 pixels square (2.1 GB), and each is refused (counted),
    // where the toolkit alone would decode them. A thumbnail within the limits is read at the size it is shown, so what a list of 200 recent files keeps is small.
    void picturesFromHostileFilesAreRefusedFromTheirHeaders()
    {
        jp::initCore();
        // (Judging a picture for a bullet once lowered the toolkit's limit for every decode after it, to 64 MB: a process-wide setting.)
        const int allocationLimit = QImageReader::allocationLimit();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray huge = monoPng(20000);
        // The stored thumbnail.
        auto publication = [&](const QString &name, const QByteArray &png) {
            jp::ZipWriter z;
            z.add(QStringLiteral("thumbnail.png"), png);
            return writeFile(dir.filePath(name), z.finish());
        };
        qint64 refused = jp::pictureRefusalsForTest(), decodedBytes = jp::pictureDecodedBytesForTest();
        QVERIFY(jp::publicationThumbnail(publication(QStringLiteral("huge.jpub"), huge)).isNull());
        QCOMPARE(jp::pictureRefusalsForTest(), ++refused);
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes);
        QImage fine(600, 400, QImage::Format_RGB32);
        fine.fill(Qt::blue);
        QByteArray finePng;
        QBuffer out(&finePng);
        out.open(QIODevice::WriteOnly);
        QVERIFY(fine.save(&out, "PNG"));
        const QImage thumbnail = jp::publicationThumbnail(publication(QStringLiteral("fine.jpub"), finePng));
        QCOMPARE(thumbnail.size(), QSize(256, 170));   // (read at its shown size: 600 by 400 pixels were not kept)
        QCOMPARE(jp::pictureRefusalsForTest(), refused);
        QCOMPARE(jp::pictureDecodedBytesForTest(), decodedBytes + 256 * 170 * 4);
        // The preview of a .pub file: property 17 of its summary information, a bitmap (CF_DIB) that declares 16,384 pixels square at one bit. And a small one, which is read.
        auto summary = [&](const QByteArray &dib) {
            QByteArray value;
            auto put32 = [](QByteArray &b, quint32 v) { QByteArray x(4, '\0'); qToLittleEndian<quint32>(v, x.data()); b.append(x); };
            QByteArray cf;
            put32(cf, 0xFFFFFFFFu);
            put32(cf, 8);
            cf.append(dib);
            put32(value, 0x47);
            put32(value, quint32(cf.size()));
            value.append(cf);
            QByteArray si(2, '\0');
            si[0] = char(0xFE);
            si[1] = char(0xFF);
            si.append(QByteArray(42, '\0'));
            put32(si, 48);                     // the section's place
            put32(si, quint32(8 + 8 + value.size()));   // its size
            put32(si, 1);                      // one property
            put32(si, 17);
            put32(si, 16);                     // its place, from the section's start
            si.append(value);
            return si;
        };
        auto dibOf = [](quint32 width, quint32 height, int bits, int bitsBytes) {
            QByteArray dib(40, '\0');
            qToLittleEndian<quint32>(40, dib.data());
            qToLittleEndian<quint32>(width, dib.data() + 4);
            qToLittleEndian<quint32>(height, dib.data() + 8);
            qToLittleEndian<quint16>(1, dib.data() + 12);
            qToLittleEndian<quint16>(quint16(bits), dib.data() + 14);
            if (bits <= 8) dib.append(QByteArray(4 << bits, '\0'));
            return dib + QByteArray(bitsBytes, '\xff');
        };
        const int hugeBits = 2048 * 16384;   // 16,384 pixels square at one bit (the toolkit gives no size for a bitmap whose pixels are not all there, or wider than that)
        QVERIFY(jp::pubPreviewFromSummary(summary(dibOf(16384, 16384, 1, hugeBits)), 256).isNull());
        QCOMPARE(jp::pictureRefusalsForTest(), ++refused);
        QVERIFY(!jp::pubPreviewFromSummary(summary(dibOf(8, 8, 24, 8 * 24)), 256).isNull());
        QCOMPARE(jp::pictureRefusalsForTest(), refused);
        // The picture chosen for a bullet: a file the toolkit decodes (50 MB) is not decoded, and not taken.
        const qint64 beforeBullet = jp::pictureDecodedBytesForTest();
        QCOMPARE(jp::readBulletPictureFile(writeFile(dir.filePath(QStringLiteral("bullet.png")), huge)), QByteArray());
        QCOMPARE(jp::pictureDecodedBytesForTest(), beforeBullet);
        QVERIFY(!jp::readBulletPictureFile(writeFile(dir.filePath(QStringLiteral("small.png")), linkPictureBytes(QSize(16, 16), Qt::red))).isEmpty());
        QCOMPARE(QImageReader::allocationLimit(), allocationLimit);
        // A bitmap inside a metafile: an EMF that stretches a 16,384 square bitmap (one bit a pixel) onto its page.
        QByteArray emf;
        auto le32 = [&](quint32 v) { QByteArray x(4, '\0'); qToLittleEndian<quint32>(v, x.data()); emf.append(x); };
        le32(1);
        le32(88);
        for (int v : {0, 0, 100, 100, 0, 0, 2540, 2540}) le32(quint32(v));
        le32(0x464D4520u);
        le32(0x10000);
        le32(quint32(88 + 128 + hugeBits));
        le32(2);
        le32(1);
        for (int i = 0; i < 3; ++i) le32(0);
        for (int v : {1024, 768, 320, 240}) le32(quint32(v));
        QCOMPARE(emf.size(), 88);
        le32(81);   // EMR_STRETCHDIBITS
        le32(quint32(128 + hugeBits));
        for (int i = 0; i < 4; ++i) le32(0);   // bounds
        for (int v : {0, 0, 0, 0, 16384, 16384}) le32(quint32(v));   // destination, source, source size
        le32(80);   // the header of the bitmap, 80 bytes into the record
        le32(48);
        le32(128);
        le32(quint32(hugeBits));
        le32(0);
        le32(0x00CC0020);
        le32(100);
        le32(100);
        QCOMPARE(emf.size(), 88 + 80);
        emf.append(dibOf(16384, 16384, 1, hugeBits));
        QCOMPARE(emf.size(), 88 + 128 + hugeBits);
        jp::Metafile m;
        QVERIFY(m.load(emf));
        m.toImage(100);
        QCOMPARE(jp::pictureRefusalsForTest(), ++refused);
        // The merged picture of a picture field (the renderer's own decode) is not drawn either.
        QVERIFY(jp::decodePictureWithinLimits(huge).isNull());
        QCOMPARE(jp::pictureRefusalsForTest(), ++refused);
        auto doc = jp::Document::blank(QSizeF(200, 200));
        const QString file = writeFile(dir.filePath(QStringLiteral("big.png")), huge);
        QVERIFY(!file.isEmpty());
        doc->merge.path = dir.filePath(QStringLiteral("list.csv"));
        doc->merge.fields = {QStringLiteral("Photo")};
        doc->merge.rows = {{QStringLiteral("big.png")}};
        doc->merge.include = {true};
        auto pic = std::make_shared<jp::PictureItem>();
        pic->name = QStringLiteral("merge:Photo");
        pic->rect = QRectF(50, 50, 100, 100);
        doc->pages[0]->items.push_back(pic);
        jp::LayoutCache cache;
        jp::PaintContext ctx;
        ctx.doc = doc.get();
        ctx.cache = &cache;
        ctx.opt.output = true;
        ctx.opt.mergeRecord = 0;
        QImage page(200, 200, QImage::Format_RGB32);
        page.fill(Qt::white);
        QPainter p(&page);
        jp::Renderer::paintPage(&p, ctx, 0);
        p.end();
        QCOMPARE(jp::pictureRefusalsForTest(), ++refused);
        QCOMPARE(page.pixelColor(100, 100), QColor(Qt::white));   // (drawn black when the toolkit's own decode is used)
    }

    // A picture field shows each record's picture in the preview, printing,
    // PDF, and email (only merging to a new publication did).
    void pictureFieldsShowEachRecord()
    {
        QTemporaryDir dir;
        auto save = [&](const QString &name, const QColor &c) {
            QImage img(20, 20, QImage::Format_RGB32);
            img.fill(c);
            img.save(dir.filePath(name));
        };
        save(QStringLiteral("a.png"), Qt::red);
        save(QStringLiteral("b.png"), Qt::blue);
        auto doc = jp::Document::blank(QSizeF(200, 200));
        doc->merge.path = dir.filePath(QStringLiteral("list.csv"));
        doc->merge.fields = {QStringLiteral("Name"), QStringLiteral("Photo")};
        doc->merge.rows = {{QStringLiteral("Ann"), QStringLiteral("a.png")}, {QStringLiteral("Bo"), QStringLiteral("b.png")}};
        doc->merge.include = {true, true};
        auto pic = std::make_shared<jp::PictureItem>();
        pic->name = QStringLiteral("merge:Photo");
        pic->rect = QRectF(50, 50, 100, 100);
        doc->pages[0]->items.push_back(pic);
        auto centre = [&](int record) {
            jp::LayoutCache cache;
            jp::PaintContext ctx;
            ctx.doc = doc.get();
            ctx.cache = &cache;
            ctx.opt.output = true;
            ctx.opt.mergeRecord = record;
            QImage img(200, 200, QImage::Format_RGB32);
            img.fill(Qt::white);
            QPainter p(&img);
            jp::Renderer::paintPage(&p, ctx, 0);
            p.end();
            return img.pixelColor(100, 100);
        };
        QCOMPARE(centre(0), QColor(Qt::red));
        QCOMPARE(centre(1), QColor(Qt::blue));
        QCOMPARE(centre(-1), QColor(Qt::white));   // field codes shown: no record's picture
    }

    // A picture saved as a shape filled with it (see-through, or cut to a
    // shape) is drawn by Publisher 2.5 points past the shape on every side,
    // as it draws any picture fill (measured Oct 11 on rectangles of 200 to
    // 600 points: 2.5 points each side, from a picture with a red edge 5%
    // wide). The picture saved is the part showing and 2.5 points of it
    // around, so what shows in the frame stays as JeffPub draws it; the edge
    // pixels go on over the part of the margin the picture doesn't reach.
    void seeThroughPictureIsSavedWithTheFillBleed()
    {
        using namespace jp;
        QImage src(200, 150, QImage::Format_RGB32);   // 2 pixels to the point in a frame 100 x 75
        src.fill(Qt::white);
        {
            QPainter p(&src);
            p.fillRect(QRect(0, 0, 200, 150), Qt::red);
            p.fillRect(QRect(20, 20, 160, 110), Qt::white);
        }
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        src.save(&buf, "PNG");
        auto saved = [&](const QRectF &imgRect, QImage *out, QRectF *placed = nullptr) {
            auto doc = Document::blank(QSizeF(300, 200));
            auto pic = std::make_shared<PictureItem>();
            pic->imageId = doc->addImage(png, QStringLiteral("png"));
            pic->rect = QRectF(50, 50, 100, 75);
            pic->imgRect = imgRect;
            pic->transparency = 0.3;
            doc->pages[0]->items.push_back(pic);
            QTemporaryDir dir;
            const QString path = dir.filePath(QStringLiteral("see-through.pub"));
            QString err;
            if (!exportPublisher(*doc, path, &err)) return false;
            auto back = importPublisherFile(path, &err);
            if (!back) return false;
            for (const auto &it : back->pages[0]->items)
                if (it->type() == ItemType::Picture) {
                    *out = back->image(static_cast<const PictureItem &>(*it).imageId);
                    if (placed) *placed = static_cast<const PictureItem &>(*it).imgRect;
                }
            return !out->isNull();
        };
        // The whole picture in its frame: 2.5 points more on each side, 5 pixels.
        QImage whole, bigger;
        QRectF placed;
        QVERIFY(saved(QRectF(0, 0, 100, 75), &whole, &placed));
        QVERIFY2(std::abs(whole.width() - 210) <= 2 && std::abs(whole.height() - 160) <= 2, qPrintable(QStringLiteral("%1 x %2").arg(whole.width()).arg(whole.height())));
        // The red edge, 20 pixels wide, is 25 with the margin, which goes on in the edge's color.
        QVERIFY(QColor(whole.pixel(2, 80)) == QColor(Qt::red) && QColor(whole.pixel(22, 80)) == QColor(Qt::red) && QColor(whole.pixel(30, 80)) == QColor(Qt::white));
        QVERIFY(QColor(whole.pixel(100, 2)) == QColor(Qt::red) && QColor(whole.pixel(100, 80)) == QColor(Qt::white));
        // Read back, the picture is drawn as Publisher draws it: past its frame by those 2.5 points (so it shows what it did).
        QVERIFY2(std::abs(placed.left() + 2.5) < 0.01 && std::abs(placed.top() + 2.5) < 0.01 && std::abs(placed.width() - 105) < 0.01 && std::abs(placed.height() - 80) < 0.01,
                 qPrintable(QStringLiteral("%1,%2 %3x%4").arg(placed.left()).arg(placed.top()).arg(placed.width()).arg(placed.height())));
        // A picture reaching beyond its frame (as a background does): only 2.5 points of it past the frame are kept, as it is.
        QVERIFY(saved(QRectF(-10, -10, 120, 95), &bigger));   // 200 pixels over 120 points
        const double perPt = 200.0 / 120, perPtY = 150.0 / 95;
        QVERIFY2(std::abs(bigger.width() - 105 * perPt) <= 2 && std::abs(bigger.height() - 80 * perPtY) <= 2, qPrintable(QStringLiteral("%1 x %2").arg(bigger.width()).arg(bigger.height())));
    }

    // A page's background picture is drawn past the page's edge, 2.5 points
    // on every side, and the picture's crops (fractions of the picture) then
    // trim that larger picture. Publisher (Oct 11), a background made from a
    // picture 2000 x 1500 with a red edge 5% wide: on a page 600 x 450 the
    // edge showed 17 pixels, not 20, at 96 dpi, at each side, at 300, 600,
    // and 1200 points wide alike; the corpus's crop-fitted covers (crops of
    // 29%, 7%, and 0.4% on the left and right) fit to 0.5 point. A picture
    // in a frame of its own is drawn to the frame and its crops.
    void backgroundPictureReachesPastThePage()
    {
        using namespace jp;
        const QSizeF page(981.144, 681.12);
        // No crops: the page and 2.5 points all round.
        QCOMPARE(pubPictureRect(page, 0, 0, 0, 0, true), QRectF(-2.5, -2.5, page.width() + 5, page.height() + 5));
        QCOMPARE(pubPictureRect(page, 0, 0, 0, 0, false), QRectF(QPointF(0, 0), page));
        // Crops of 29.4% each side, left and right: the larger page is what they leave.
        const double l = 19270.0 / 65536;
        const QRectF r = pubPictureRect(page, 0, 0, l, l, true);
        const double w = (page.width() + 5) / (1 - 2 * l);
        QVERIFY2(std::abs(r.width() - w) < 0.001, qPrintable(QString::number(r.width())));
        QVERIFY2(std::abs(r.left() - (-2.5 - l * w)) < 0.001, qPrintable(QString::number(r.left())));
        QVERIFY2(std::abs(r.top() + 2.5) < 0.001 && std::abs(r.height() - (page.height() + 5)) < 0.001, qPrintable(QString::number(r.height())));
        // In a frame, only the crops.
        const QRectF f = pubPictureRect(page, 0, 0, l, l, false);
        QVERIFY2(std::abs(f.width() - page.width() / (1 - 2 * l)) < 0.001 && std::abs(f.left() + l * f.width()) < 0.001, qPrintable(QString::number(f.width())));
    }

    // A picture much bigger than its frame is drawn as the average of the
    // pixels each screen pixel covers, as Publisher draws it: sampling it
    // dropped thin strokes and left a scanned table's digits broken. Noise
    // averages out to nearly flat gray (a sixth of its spread at 6 pixels
    // to one); a few samples of it stay rough.
    void bigPicturesAreAveragedWhenShrunk()
    {
        using namespace jp;
        QImage noise(1000, 1000, QImage::Format_RGB32);
        QRandomGenerator rng(11);
        for (int y = 0; y < noise.height(); ++y)
            for (int x = 0; x < noise.width(); ++x) {
                const int g = int(rng.bounded(256));
                noise.setPixel(x, y, qRgb(g, g, g));
            }
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        noise.save(&buf, "PNG");
        for (double shown : {100.0, 150.0, 200.0, 340.0}) {
            auto doc = Document::blank(QSizeF(612, 792));
            auto pic = std::make_shared<PictureItem>();
            pic->imageId = doc->addImage(png, QStringLiteral("png"));
            pic->rect = QRectF(50, 50, shown, shown);
            pic->imgRect = QRectF(0, 0, shown, shown);
            doc->pages[0]->items.push_back(pic);
            LayoutCache cache;
            PaintContext ctx;
            ctx.doc = doc.get();
            ctx.cache = &cache;
            const QImage out = Renderer::renderToImage(ctx, 0, 1.0);
            double sum = 0, sumSq = 0;
            int n = 0;
            for (int y = 55; y < 45 + shown; ++y)
                for (int x = 55; x < 45 + shown; ++x) {
                    const double g = qGray(out.pixel(x, y));
                    sum += g;
                    sumSq += g * g;
                    ++n;
                }
            const double mean = sum / n, spread = std::sqrt(std::max(0.0, sumSq / n - mean * mean));
            // 1000 / shown source pixels to one: 10, 6.7, 5, and 2.9.
            const double expected = 74 * shown / 1000;
            QVERIFY2(spread < expected * 1.6, qPrintable(QStringLiteral("shown %1: spread %2, averaged would be about %3").arg(shown).arg(spread).arg(expected)));
        }
    }
    // The Open page's thumbnails read only the thumbnail out of each file.
    void thumbnailWithoutLoadingFile()
    {
        auto doc = jp::Document::blank(QSizeF(612, 792));
        QImage thumb(40, 52, QImage::Format_RGB32);
        thumb.fill(QColor(10, 120, 200));
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("t.jpub"));
        QString err;
        QVERIFY2(jp::savePublication(*doc, path, thumb, &err), qPrintable(err));
        const QImage got = jp::publicationThumbnail(path);
        QCOMPARE(got.size(), thumb.size());
        QCOMPARE(got.pixelColor(5, 5), QColor(10, 120, 200));
        QFile junk(dir.filePath(QStringLiteral("junk.jpub")));
        QVERIFY(junk.open(QIODevice::WriteOnly));
        junk.write(QByteArray(100, 'x'));
        junk.close();
        QVERIFY(jp::publicationThumbnail(junk.fileName()).isNull());
    }

    // Mail-merge sources from elsewhere: a vCard with fields outside any card
    // (once written into an empty list), and a spreadsheet cell at column
    // "ZZZZZZZZZZ" (once padded with billions of empty cells).
    void mergeSourcesHostile()
    {
        QTemporaryDir dir;
        {
            QFile f(dir.filePath(QStringLiteral("contacts.vcf")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("N:Stray;Field\nTEL:555\nBEGIN:VCARD\nN:Doe;Jane\nEND:VCARD\nEMAIL:after@example.com\n");
        }
        jp::MergeSource m;
        QString err;
        QVERIFY2(jp::loadMergeSource(dir.filePath(QStringLiteral("contacts.vcf")), &m, &err), qPrintable(err));
        QCOMPARE(m.rows.size(), 1);
        QCOMPARE(m.rows[0].value(1), QStringLiteral("Doe"));

        jp::ZipWriter z;
        z.add(QStringLiteral("xl/worksheets/sheet1.xml"),
              "<worksheet><sheetData><row><c r=\"A1\" t=\"inlineStr\"><is><t>Name</t></is></c></row>"
              "<row><c r=\"ZZZZZZZZZZ2\" t=\"inlineStr\"><is><t>far</t></is></c><c r=\"A2\" t=\"inlineStr\"><is><t>Jane</t></is></c></row></sheetData></worksheet>");
        {
            QFile f(dir.filePath(QStringLiteral("list.xlsx")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(z.finish());
        }
        jp::MergeSource x;
        QVERIFY2(jp::loadMergeSource(dir.filePath(QStringLiteral("list.xlsx")), &x, &err), qPrintable(err));
        for (const QStringList &r : x.rows) QVERIFY(r.size() <= 16384);
        QCOMPARE(x.fields, (QStringList{"Name"}));
        QCOMPARE(x.rows.size(), 1);
        QCOMPARE(x.rows[0].value(0), QStringLiteral("Jane"));
        // (the same bare package under the macro-enabled name)
        QVERIFY(QFile::copy(dir.filePath(QStringLiteral("list.xlsx")), dir.filePath(QStringLiteral("list.xlsm"))));
        jp::MergeSource y;
        QVERIFY2(jp::loadMergeSource(dir.filePath(QStringLiteral("list.xlsm")), &y, &err), qPrintable(err));
        QCOMPARE(y.rows.size(), 1);
    }

    // Online Pictures tells a library which program asks, as Wikimedia asks programs to: the running app's name and version, and
    // where it lives (JeffPub's is as it always was).
    void onlinePicturesNameTheProgramThatAsks()
    {
        struct Restore {
            ~Restore() { jp::setAppInfo(jp::pubAppInfo()); }
        } restore;
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QByteArray request;
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            QTcpSocket *s = server.nextPendingConnection();
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            connect(s, &QTcpSocket::readyRead, s, [&request, s] {
                request += s->readAll();
                if (request.contains("\r\n\r\n")) s->write("HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok");
            });
        });
        QNetworkAccessManager nam;
        auto agent = [&] {
            request.clear();
            bool answered = false;
            QObject context;
            jp::online::download(&nam, QUrl(QStringLiteral("http://127.0.0.1:%1/p").arg(server.serverPort())), &context, [&](const QByteArray &, const QString &) { answered = true; }, 1000, 5000);
            [&] { QTRY_VERIFY_WITH_TIMEOUT(answered, 10000); }();
            for (const QByteArray &line : request.split('\n'))
                if (line.toLower().startsWith("user-agent:")) return QString::fromLatin1(line.mid(11)).trimmed();
            return QString();
        };
        QCOMPARE(agent(), QStringLiteral("JeffPub/") + jp::versionText() + QStringLiteral(" (https://github.com/JeffOffice/jeffoffice)"));
        jp::setAppInfo({QStringLiteral("JeffDeck"), QStringLiteral("jeffdeck"), QStringLiteral("JeffOffice"), QStringLiteral("JeffOffice/jeffoffice")});
        QCOMPARE(agent(), QStringLiteral("JeffDeck/") + jp::versionText() + QStringLiteral(" (https://github.com/JeffOffice/jeffoffice)"));
    }

    // An icon as an SVG picture (what JeffDeck inserts): the bundled icon's own file, drawn in the color asked for instead of the
    // color of the text around it, and safe to keep in a presentation. A name that is no icon gives nothing.
    void iconSvgIsTheIconInOneColor()
    {
        const QByteArray svg = jp::iconSvg(QStringLiteral("heart"), QColor(0x22, 0x66, 0xCC));
        QVERIFY(!svg.isEmpty());
        QVERIFY(!svg.contains("currentColor"));
        QVERIFY(svg.contains("#2266cc"));
        QVERIFY(jp::svgIsSafe(svg));
        QSvgRenderer renderer(svg);
        QVERIFY(renderer.isValid());
        QCOMPARE(renderer.defaultSize(), QSize(24, 24));
        QImage shown(48, 48, QImage::Format_ARGB32);
        shown.fill(Qt::transparent);
        QPainter painter(&shown);
        renderer.render(&painter);
        painter.end();
        QSet<QRgb> colors;
        for (int y = 0; y < shown.height(); ++y)
            for (int x = 0; x < shown.width(); ++x)
                if (qAlpha(shown.pixel(x, y)) == 255) colors.insert(shown.pixel(x, y));
        QVERIFY(colors.contains(qRgb(0x22, 0x66, 0xCC)));
        QVERIFY(jp::iconSvg(QStringLiteral("no-such-icon"), Qt::black).isEmpty());
    }

    // Inserting several pictures at once puts them in the picture tray: the
    // scratch area beside the page, as thumbnails in a column.
    void pictureTray()
    {
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        QTemporaryDir dir;
        QStringList paths;
        for (int i = 0; i < 3; ++i) {
            QImage img(600, 400 + i * 100, QImage::Format_RGB32);
            img.fill(QColor::fromHsv(i * 100, 200, 220));
            const QString f = dir.filePath(QStringLiteral("p%1.png").arg(i));
            QVERIFY(img.save(f));
            paths << f;
        }
        w.insertFiles(paths, QPointF(-1, -1));
        const jp::Document *d = w.editor()->doc();
        QCOMPARE(int(d->pages[0]->items.size()), 0);
        QCOMPARE(int(d->scratch.size()), 3);
        double y = -1;
        for (const auto &it : d->scratch) {
            QVERIFY(it->rect.left() >= 612 + 30);
            QVERIFY(std::max(it->rect.width(), it->rect.height()) <= 108.01);
            QVERIFY(it->rect.top() > y);
            y = it->rect.top();
        }
        // One picture still goes on the page.
        w.insertFiles({paths.first()}, QPointF(-1, -1));
        QCOMPARE(int(d->pages[0]->items.size()), 1);
    }

    // ---- Pictures linked to their files ----

    // A picture file for the linked-picture tests: its left half is `color`
    // and its right half the opposite color; `noisy` makes it large to store.
    static QString linkPicture(const QString &path, const QSize &size, const QColor &color, bool noisy = false)
    {
        QImage img(size, QImage::Format_RGB32);
        img.fill(color);
        QPainter p(&img);
        p.fillRect(QRect(size.width() / 2, 0, size.width() - size.width() / 2, size.height()), QColor(255 - color.red(), 255 - color.green(), 255 - color.blue()));
        p.end();
        if (noisy) {
            QRandomGenerator rng(7);
            for (int y = 0; y < size.height(); ++y)
                for (int x = 0; x < size.width(); ++x) img.setPixel(x, y, rng.generate() | 0xff000000);
        }
        img.save(path);
        return path;
    }

    // The page as it prints, picture and all.
    static QImage linkRender(jp::Document *doc)
    {
        jp::LayoutCache cache;
        jp::PaintContext ctx;
        ctx.doc = doc;
        ctx.cache = &cache;
        ctx.opt.output = true;
        return jp::Renderer::renderToImage(ctx, 0, 1.0);
    }

    static bool linkColorsClose(const QColor &a, const QColor &b)
    {
        return std::abs(a.red() - b.red()) < 14 && std::abs(a.green() - b.green()) < 14 && std::abs(a.blue() - b.blue()) < 14;
    }

    static jp::PictureItem *linkFirstPicture(jp::Document *doc)
    {
        for (const auto &it : doc->pages[0]->items)
            if (auto *p = dynamic_cast<jp::PictureItem *>(it.get())) return p;
        return nullptr;
    }

    static QByteArray linkFileBytes(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

    // Link to File keeps the file's path and a preview of at most 512 pixels,
    // not the picture; the picture draws from the file, whole, when the
    // publication opens again.
    void linkedPictureDrawsFromFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = linkPicture(dir.filePath(QStringLiteral("photo.png")), QSize(1000, 800), QColor(200, 30, 30), true);
        const QByteArray fileBytes = linkFileBytes(file);
        QVERIFY(!fileBytes.isEmpty());
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.insertFiles({file}, QPointF(-1, -1), jp::PictureInsert::Link);
        jp::Document *doc = w.editor()->doc();
        jp::PictureItem *pic = linkFirstPicture(doc);
        QVERIFY(pic);
        const QString id = pic->imageId;
        const jp::ImageData &img = doc->images[id];
        QVERIFY(img.linked);
        QVERIFY(!img.keepsCopy);
        QCOMPARE(doc->linkStatus(id), jp::LinkStatus::Linked);
        QCOMPARE(img.sourcePath, QFileInfo(file).absoluteFilePath());
        const QImage preview = QImage::fromData(img.preview);
        QVERIFY(!preview.isNull());
        QCOMPARE(std::max(preview.width(), preview.height()), 512);

        const QString path = dir.filePath(QStringLiteral("book.jpub"));
        QVERIFY(w.saveTo(path));
        QMap<QString, QByteArray> entries;
        QVERIFY(jp::readZip(linkFileBytes(path), entries));
        QStringList stored;
        for (auto it = entries.cbegin(); it != entries.cend(); ++it) stored << it.key();
        QVERIFY2(std::none_of(stored.cbegin(), stored.cend(), [](const QString &k) { return k.startsWith(QLatin1String("images/")); }), qPrintable(stored.join(' ')));
        QVERIFY2(std::any_of(stored.cbegin(), stored.cend(), [&](const QString &k) { return k.startsWith(QLatin1String("previews/") + id + QLatin1Char('.')); }), qPrintable(stored.join(' ')));
        QVERIFY(QFileInfo(path).size() < QFileInfo(file).size() / 4);   // the picture itself isn't in it

        QString err;
        auto back = jp::loadPublication(path, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(back->linkStatus(id), jp::LinkStatus::Linked);
        QCOMPARE(back->images[id].sourcePath, QFileInfo(file).absoluteFilePath());
        QCOMPARE(back->images[id].bytes, fileBytes);   // read from the file, not the preview
        QCOMPARE(back->image(id).size(), QSize(1000, 800));
        QCOMPARE(back->imageSize(id), QSize(1000, 800));

        // Drawn from the file: left half red, right half the opposite.
        auto flat = jp::Document::blank(QSizeF(612, 792));
        const QString flatFile = linkPicture(dir.filePath(QStringLiteral("flat.png")), QSize(400, 200), QColor(200, 30, 30));
        auto item = std::make_shared<jp::PictureItem>();
        item->rect = QRectF(100, 100, 400, 200);
        item->imgRect = QRectF(0, 0, 400, 200);
        item->imageId = flat->addLinkedImage(linkFileBytes(flatFile), QStringLiteral("png"), flatFile, false);
        flat->pages[0]->items.push_back(item);
        const QString flatPath = dir.filePath(QStringLiteral("flat.jpub"));
        QVERIFY(jp::savePublication(*flat, flatPath, QImage(), &err));
        auto flatBack = jp::loadPublication(flatPath, &err);
        QVERIFY2(flatBack, qPrintable(err));
        const QImage page = linkRender(flatBack.get());
        QVERIFY(linkColorsClose(QColor(page.pixel(200, 200)), QColor(200, 30, 30)));
        QVERIFY(linkColorsClose(QColor(page.pixel(400, 200)), QColor(55, 225, 225)));
    }

    // Insert and Link keeps the full picture and the link: the picture stays
    // when the file goes, and a changed file replaces the stored copy when
    // the publication opens.
    void insertAndLinkRefreshesStoredCopy()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = linkPicture(dir.filePath(QStringLiteral("photo.png")), QSize(800, 600), QColor(20, 120, 200));
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.insertFiles({file}, QPointF(-1, -1), jp::PictureInsert::EmbedAndLink);
        const QString id = linkFirstPicture(w.editor()->doc())->imageId;
        QVERIFY(w.editor()->doc()->images[id].linked);
        QVERIFY(w.editor()->doc()->images[id].keepsCopy);
        const QString path = dir.filePath(QStringLiteral("book.jpub"));
        QVERIFY(w.saveTo(path));
        QMap<QString, QByteArray> entries;
        QVERIFY(jp::readZip(linkFileBytes(path), entries));
        QStringList keys = entries.keys();
        QVERIFY2(keys.filter(QRegularExpression(QStringLiteral("^images/"))).size() == 1, qPrintable(keys.join(' ')));
        QVERIFY2(keys.filter(QRegularExpression(QStringLiteral("^previews/"))).isEmpty(), qPrintable(keys.join(' ')));

        // The file changes: the stored copy follows when the publication opens.
        const QString oldId = id;
        linkPicture(file, QSize(500, 500), QColor(20, 200, 60));
        QString err;
        auto changed = jp::loadPublication(path, &err);
        QVERIFY2(changed, qPrintable(err));
        QCOMPARE(changed->linkStatus(oldId), jp::LinkStatus::Linked);   // refreshed, so no longer Modified
        QCOMPARE(changed->images[oldId].bytes, linkFileBytes(file));
        QCOMPARE(changed->image(oldId).size(), QSize(500, 500));
        const jp::PictureItem *pic = linkFirstPicture(changed.get());
        QVERIFY(std::abs(pic->imgRect.width() - pic->imgRect.height()) < 0.5);   // not stretched to the old shape

        // The file goes: the stored picture is all there is, and all that's needed.
        QVERIFY(w.saveTo(path));
        QVERIFY(QFile::remove(file));
        auto gone = jp::loadPublication(path, &err);
        QVERIFY2(gone, qPrintable(err));
        QCOMPARE(gone->linkStatus(oldId), jp::LinkStatus::Missing);
        QCOMPARE(gone->image(oldId).size(), QSize(800, 600));
        jp::MainWindow w2;
        w2.show();
        w2.editor()->setDocument(std::move(gone), path);
        w2.showTaskPane(QStringLiteral("designchecker"));
        w2.refreshUi();
        QStringList found;
        for (auto *l : w2.findChildren<QListWidget *>())
            for (int i = 0; i < l->count(); ++i) found << l->item(i)->text();
        QVERIFY2(!found.filter(QStringLiteral("(Page 1)")).isEmpty(), qPrintable(found.join('|')));   // the checker did list things
        QVERIFY2(!found.join('|').contains(QStringLiteral("Linked picture is missing")), qPrintable(found.join('|')));
        QVERIFY2(!found.join('|').contains(QStringLiteral("linked, not embedded")), qPrintable(found.join('|')));
    }

    // What a publication does with its linked pictures when it opens is Options > Security's choice: "Update them" (the default, as it always was) reads the files in the publication's own
    // folder with no question, and "Never" leaves every picture as it was saved. A file outside the folder is never read, and nothing is asked on any way of opening.
    void linkedPicturesFollowTheSecurityChoice()
    {
        QTemporaryDir dir, other;
        QVERIFY(dir.isValid() && other.isValid());
        const QString near = linkPicture(dir.filePath(QStringLiteral("near.png")), QSize(800, 600), QColor(20, 120, 200));
        const QString far = linkPicture(other.filePath(QStringLiteral("far.png")), QSize(800, 600), QColor(200, 120, 20));
        const QString path = dir.filePath(QStringLiteral("book.jpub"));
        QByteArray nearOld = linkFileBytes(near), farOld = linkFileBytes(far);
        {
            jp::MainWindow w;
            w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
            w.insertFiles({near, far}, QPointF(-1, -1), jp::PictureInsert::EmbedAndLink);
            QVERIFY(w.saveTo(path));
        }
        linkPicture(near, QSize(500, 500), QColor(20, 200, 60));
        linkPicture(far, QSize(500, 500), QColor(60, 20, 200));
        const QByteArray nearNew = linkFileBytes(near), farNew = linkFileBytes(far);
        QVERIFY(nearNew != nearOld && farNew != farOld);
        int asked = 0;
        jp::trust::setAskStandIn([&](const QString &) {
            ++asked;
            return true;
        });
        struct Reset {
            ~Reset()
            {
                jp::trust::setAskStandIn({});
                jp::trust::setLinkedFiles(jp::trust::Choice::Yes);
            }
        } reset;
        // The ids are by the file each picture is linked to.
        auto state = [&](jp::MainWindow &w, const QString &file, QByteArray *bytes) {
            const jp::Document *d = w.editor()->doc();
            for (auto it = d->images.cbegin(); it != d->images.cend(); ++it)
                if (it->linked && it->sourcePath == QDir::cleanPath(QFileInfo(file).absoluteFilePath())) {
                    *bytes = it->bytes;
                    return d->linkStatus(it.key());
                }
            return jp::LinkStatus::Embedded;
        };
        QByteArray b;
        // the default: today's behavior (the choice was never made, so it is not "ask")
        QCOMPARE(jp::trust::linkedFiles(QStringLiteral("jeffpub")), jp::trust::Choice::Yes);
        for (jp::OpenHow how : {jp::OpenHow::Normal, jp::OpenHow::ReadOnly, jp::OpenHow::Copy, jp::OpenHow::NewWindow}) {
            jp::MainWindow w;
            QVERIFY(w.openFile(path, how));
            if (how == jp::OpenHow::NewWindow) continue;   // (the picture is in the window that was made for it)
            QCOMPARE(state(w, near, &b), jp::LinkStatus::Linked);
            QCOMPARE(b, nearNew);
            QCOMPARE(state(w, far, &b), jp::LinkStatus::NotUpdated);   // (outside the folder: never read)
            QCOMPARE(b, farOld);
            QVERIFY(!w.editor()->doc()->mayFollow(QStringLiteral("\\\\host\\share\\a.png")));
            QVERIFY(!w.editor()->doc()->mayFollow(QStringLiteral("//host/share/a.png")));
        }
        QCOMPARE(asked, 0);
        {
            jp::trust::setLinkedFiles(jp::trust::Choice::Never, QStringLiteral("jeffpub"));
            jp::MainWindow w;
            QVERIFY(w.openFile(path));
            QCOMPARE(state(w, near, &b), jp::LinkStatus::NotUpdated);
            QCOMPARE(b, nearOld);
            QCOMPARE(asked, 0);
            // (Update Link is still the person's own way to the file)
            QVERIFY(w.editor()->doc()->mayFollow(near));
        }
    }

    // Nothing else in a publication reaches out when it opens, is drawn, or is exported: a picture linked to a web address, links on objects and on a mouse-over, and a text box whose words are
    // an address make no request (a loopback server stands for "outside", and a request of its own proves it would see one). A link is followed only when the person clicks it.
    void aPublicationWithWebAddressesFetchesNothing()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        int requests = 0;
        QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
            while (QTcpSocket *s = server.nextPendingConnection()) {
                ++requests;
                s->close();
                s->deleteLater();
            }
        });
        const QString base = QStringLiteral("http://127.0.0.1:%1/").arg(server.serverPort());
        auto settle = [] {
            for (int i = 0; i < 40; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        };
        // (the control: a request made on purpose is seen)
        {
            QNetworkAccessManager net;
            net.setProxy(QNetworkProxy::NoProxy);
            QNetworkReply *reply = net.get(QNetworkRequest(QUrl(base + QStringLiteral("control"))));
            QTRY_VERIFY2(requests >= 1, qPrintable(reply->errorString()));
            delete reply;
            settle();
        }
        requests = 0;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = linkPicture(dir.filePath(QStringLiteral("photo.png")), QSize(200, 100), QColor(20, 120, 200));
        const QString path = dir.filePath(QStringLiteral("web.jpub"));
        {
            jp::MainWindow w;
            w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
            w.insertFiles({file}, QPointF(-1, -1), jp::PictureInsert::EmbedAndLink);
            jp::Document *d = w.editor()->doc();
            for (auto it = d->images.begin(); it != d->images.end(); ++it)
                if (it->linked) it->sourcePath = base + QStringLiteral("picture.png");
            auto box = std::static_pointer_cast<jp::TextItem>(w.editor()->newTextBox(QRectF(72, 400, 300, 60), base + QStringLiteral("words")));
            box->hyperlink = base + QStringLiteral("click");
            box->hoverLink = base + QStringLiteral("hover");
            w.editor()->addItem(box);
            for (const auto &it : d->pages[0]->items) {
                if (it->hyperlink.isEmpty()) it->hyperlink = base + QStringLiteral("object");
                if (it->hoverLink.isEmpty()) it->hoverLink = base + QStringLiteral("over");
            }
            QVERIFY(w.saveTo(path));
        }
        struct Reset {
            ~Reset() { jp::trust::setLinkedFiles(jp::trust::Choice::Yes); }
        } reset;
        for (const jp::trust::Choice choice : {jp::trust::Choice::Yes, jp::trust::Choice::Never}) {
            jp::trust::setLinkedFiles(choice, QStringLiteral("jeffpub"));
            for (jp::OpenHow how : {jp::OpenHow::Normal, jp::OpenHow::ReadOnly, jp::OpenHow::Copy}) {
                jp::MainWindow w;
                QVERIFY(w.openFile(path, how));
                w.show();
                settle();
                const jp::Document *d = w.editor()->doc();
                bool linked = false;
                for (auto it = d->images.cbegin(); it != d->images.cend(); ++it) linked = linked || (it->linked && it->sourcePath.contains(QStringLiteral("picture.png")));
                QVERIFY(linked);   // (the address is kept as it was, and not read)
                bool links = false;
                for (const auto &it : d->pages[0]->items) links = links || it->hyperlink == base + QStringLiteral("click");
                QVERIFY(links);
                QVERIFY(w.exportPdfTo(dir.filePath(QStringLiteral("out.pdf")), jp::MainWindow::PdfSettings()));
                settle();
            }
        }
        QCOMPARE(requests, 0);
    }

    // The same for a Publisher file: the links in its words (and an address as its words) are read and kept, and opening it, drawing it, and exporting it make no request.
    void aPubFileWithWebAddressesFetchesNothing()
    {
        Outside out;
        out.start();
        if (QTest::currentTestFailed()) return;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("web.pub"));
        {
            jp::MainWindow w;
            auto doc = jp::Document::blank(QSizeF(612, 792));
            auto box = std::make_shared<jp::TextItem>();
            box->rect = QRectF(72, 72, 400, 120);
            box->storyId = doc->createStory();
            QTextCursor c(doc->storyDoc(box->storyId));
            QTextCharFormat link;
            link.setAnchor(true);
            link.setAnchorHref(out.base + QStringLiteral("click"));
            c.insertText(QStringLiteral("a link "), link);
            c.insertText(out.base + QStringLiteral("words"), QTextCharFormat());
            doc->pages[0]->items.push_back(box);
            w.editor()->setDocument(std::move(doc));
            QVERIFY(w.saveTo(path));
        }
        for (jp::OpenHow how : {jp::OpenHow::Normal, jp::OpenHow::ReadOnly, jp::OpenHow::Copy}) {
            jp::MainWindow w;
            QVERIFY(w.openFile(path, how));
            w.show();
            Outside::settle();
            const jp::Document *d = w.editor()->doc();
            QString hrefs;
            for (const auto &it : d->pages[0]->items)
                if (auto *t = dynamic_cast<jp::TextItem *>(it.get()))
                    for (QTextBlock b = d->storyDoc(t->storyId)->begin(); b.isValid(); b = b.next())
                        for (auto f = b.begin(); !f.atEnd(); ++f) hrefs += f.fragment().charFormat().anchorHref();
            QVERIFY2(hrefs.contains(out.base + QStringLiteral("click")), qPrintable(hrefs));   // (the link is kept, and not followed)
            QVERIFY(w.exportPdfTo(dir.filePath(QStringLiteral("out.pdf")), jp::MainWindow::PdfSettings()));
            Outside::settle();
        }
        QVERIFY2(out.requests == 0, qPrintable(out.evidence()));
    }

    // The source of a mail merge is a path and the list's rows, which are only data: a list whose path and picture column hold web addresses is opened, shown record by record, exported, and
    // merged into a new publication with no request, and the list is not read from the address.
    void aMailMergeSourceWithWebAddressesFetchesNothing()
    {
        Outside out;
        out.start();
        if (QTest::currentTestFailed()) return;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("merge.jpub"));
        {
            jp::MainWindow w;
            auto doc = jp::Document::blank(QSizeF(612, 792));
            auto frame = std::make_shared<jp::PictureItem>();
            frame->rect = QRectF(100, 100, 200, 160);
            frame->imgRect = QRectF(0, 0, 200, 160);
            frame->name = QStringLiteral("merge:Photo");
            doc->pages[0]->items.push_back(frame);
            doc->merge.path = out.base + QStringLiteral("list.csv");
            doc->merge.fields = {QStringLiteral("Photo")};
            doc->merge.rows = {{out.base + QStringLiteral("face.png")}, {QStringLiteral("//127.0.0.1:%1/other.png").arg(out.server.serverPort())}, {QStringLiteral("file:///127.0.0.1/x.png")}};
            doc->merge.include = {true, true, true};
            doc->merge.pictureField = QStringLiteral("Photo");
            w.editor()->setDocument(std::move(doc));
            QVERIFY(w.saveTo(path));
        }
        for (jp::OpenHow how : {jp::OpenHow::Normal, jp::OpenHow::ReadOnly, jp::OpenHow::Copy}) {
            jp::MainWindow w;
            QVERIFY(w.openFile(path, how));
            w.show();
            Outside::settle();
            jp::Document *d = w.editor()->doc();
            QCOMPARE(d->merge.rows.size(), 3);   // (the list is kept as it was, and not read again)
            QCOMPARE(d->merge.path, out.base + QStringLiteral("list.csv"));
            for (int record = 0; record < 3; ++record) QVERIFY(linkColorsClose(mergeShows(d, record), QColor(255, 255, 255)));
            QVERIFY(jp::mergeToNewPublication(*d));
            QVERIFY(w.exportPdfTo(dir.filePath(QStringLiteral("out.pdf")), jp::MainWindow::PdfSettings()));
            Outside::settle();
        }
        QVERIFY2(out.requests == 0, qPrintable(out.evidence()));
    }

    // An object another program made (kept on its page as the package it came in, with the picture that shows it) is drawn from its picture: whatever links its package holds, and the
    // address on its picture, are kept as they were, and opening, drawing, exporting, and saving a copy make no request.
    void anEmbeddedObjectWithLinksFetchesNothing()
    {
        Outside out;
        out.start();
        if (QTest::currentTestFailed()) return;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("object.jpub"));
        const QByteArray package = QByteArray("PK\x03\x04", 4) + "<Relationship Target=\"" + out.base.toUtf8() + "external\" TargetMode=\"External\"/>" + QByteArray(22, '\0');
        {
            auto doc = jp::Document::blank(QSizeF(612, 792));
            QImage img(40, 30, QImage::Format_RGB32);
            img.fill(Qt::red);
            QByteArray png;
            QBuffer buf(&png);
            QVERIFY(buf.open(QIODevice::WriteOnly) && img.save(&buf, "PNG"));
            auto pic = std::make_shared<jp::PictureItem>();
            pic->rect = QRectF(100, 100, 200, 150);
            pic->imageId = doc->addImage(png, QStringLiteral("png"));
            pic->hyperlink = out.base + QStringLiteral("object");
            pic->hoverLink = out.base + QStringLiteral("over");
            doc->pages[0]->items.push_back(pic);
            QJsonObject entry{{QStringLiteral("item"), pic->id}, {QStringLiteral("kind"), QStringLiteral("object")}, {QStringLiteral("name"), QStringLiteral("Object 1")},
                              {QStringLiteral("data"), QString::fromLatin1(package.toBase64())}};
            doc->pages[0]->props[QStringLiteral("charts")] = QJsonArray{entry};
            QString err;
            QVERIFY2(jp::savePublication(*doc, path, QImage(), &err), qPrintable(err));
        }
        for (jp::OpenHow how : {jp::OpenHow::Normal, jp::OpenHow::ReadOnly, jp::OpenHow::Copy}) {
            jp::MainWindow w;
            QVERIFY(w.openFile(path, how));
            w.show();
            Outside::settle();
            const jp::Document *d = w.editor()->doc();
            const QJsonArray kept = d->pages[0]->props.value(QStringLiteral("charts")).toArray();
            QCOMPARE(kept.size(), 1);
            QVERIFY(QByteArray::fromBase64(kept[0].toObject().value(QStringLiteral("data")).toString().toLatin1()).contains(out.base.toUtf8() + "external"));
            QCOMPARE(d->pages[0]->items[0]->hyperlink, out.base + QStringLiteral("object"));
            QVERIFY(w.exportPdfTo(dir.filePath(QStringLiteral("out.pdf")), jp::MainWindow::PdfSettings()));
            QVERIFY(w.saveTo(dir.filePath(QStringLiteral("copy.jpub")), true));
            Outside::settle();
        }
        QVERIFY2(out.requests == 0, qPrintable(out.evidence()));
    }

    // With "Never", a linked picture that keeps no copy is drawn from its preview, and PDF export and printing say so in the status bar.
    void exportAndPrintSayWhenLinkedPicturesUsePreviews()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = linkPicture(dir.filePath(QStringLiteral("photo.png")), QSize(800, 600), QColor(20, 120, 200));
        const QString path = dir.filePath(QStringLiteral("book.jpub"));
        {
            jp::MainWindow w;
            w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
            w.insertFiles({file}, QPointF(-1, -1), jp::PictureInsert::Link);
            QVERIFY(w.saveTo(path));
        }
        struct Reset {
            ~Reset() { jp::trust::setLinkedFiles(jp::trust::Choice::Yes); }
        } reset;
        jp::trust::setLinkedFiles(jp::trust::Choice::Never, QStringLiteral("jeffpub"));
        jp::MainWindow w;
        QVERIFY(w.openFile(path));
        QCOMPARE(w.editor()->doc()->previewLinkCount(), 1);
        QVERIFY(w.exportPdfTo(dir.filePath(QStringLiteral("out.pdf")), jp::MainWindow::PdfSettings()));
        QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("previews")), qPrintable(w.statusBar()->currentMessage()));
        // the default reads the file, so there is nothing to say
        jp::trust::setLinkedFiles(jp::trust::Choice::Yes, QStringLiteral("jeffpub"));
        jp::MainWindow again;
        QVERIFY(again.openFile(path));
        QCOMPARE(again.editor()->doc()->previewLinkCount(), 0);
    }

    // JeffPub has no reader of plain text: a downloaded file named .csv, .tsv, or .txt is held back whatever is inside (a package behind a text beginning, a mark, or blank space too).
    void aDownloadedFileNamedAsTextIsHeldWhateverIsInside()
    {
        struct Reset {
            ~Reset() { jp::trust::setOutsideStandIn({}); }
        } reset;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QByteArray package;
        {
            jp::MainWindow w;
            w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
            const QString made = dir.filePath(QStringLiteral("made.jpub"));
            QVERIFY(w.saveTo(made));
            QFile f(made);
            QVERIFY(f.open(QIODevice::ReadOnly));
            package = f.readAll();
        }
        QVERIFY(!package.isEmpty());
        jp::trust::setOutsideStandIn([](const QString &) { return true; });
        QList<heldtext::Case> all = heldtext::notPlainText(package);
        all += heldtext::plainTexts();
        for (const heldtext::Case &c : all)
            for (const QString &name : heldtext::names()) {
                const QByteArray label = (c.what + QStringLiteral(" named ") + name).toUtf8();
                jp::MainWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                const bool did = w.openFile(heldtext::write(dir.path(), name, c.bytes));
                QVERIFY2(!did || w.isReadOnly(), label.constData());
            }
    }

    // A file from the internet or another computer opens for reading first, unless Options > Security says to open it as any other.
    void aFileFromOutsideOpensForReadingFirst()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("book.jpub")), mine = dir.filePath(QStringLiteral("mine.jpub"));
        {
            jp::MainWindow w;
            w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
            QVERIFY(w.saveTo(path));
            QVERIFY(w.saveTo(mine));
        }
        jp::trust::setOutsideStandIn([&](const QString &p) { return p == path; });
        struct Reset {
            ~Reset()
            {
                jp::trust::setOutsideStandIn({});
                jp::trust::setOutsideFilesReadOnly(true);
            }
        } reset;
        {
            jp::MainWindow w;
            QVERIFY(w.openFile(path));
            QVERIFY(w.isReadOnly());
        }
        {
            jp::MainWindow w;
            QVERIFY(w.openFile(mine));
            QVERIFY(!w.isReadOnly());
        }
        {
            jp::MainWindow w;
            QVERIFY(w.openFile(path, jp::OpenHow::Copy));   // (a copy the person asked for is a document of their own)
            QVERIFY(!w.isReadOnly());
        }
        jp::trust::setOutsideFilesReadOnly(false);
        jp::MainWindow w;
        QVERIFY(w.openFile(path));
        QVERIFY(!w.isReadOnly());
    }

    // The bar of a file held back has Enable Editing: that file only, for the session. Saved in place afterwards, a file with a download mark loses it.
    void enableEditingOpensThatFileForChangesAndOnlyThatFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString a = dir.filePath(QStringLiteral("a.jpub")), b = dir.filePath(QStringLiteral("b.jpub"));
        {
            jp::MainWindow w;
            w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
            QVERIFY(w.saveTo(a));
            QVERIFY(w.saveTo(b));
        }
        jp::trust::setOutsideStandIn([&](const QString &p) { return p == a || p == b; });
        struct Reset {
            ~Reset() { jp::trust::setOutsideStandIn({}); }
        } reset;
        jp::MainWindow w;
        w.show();
        QVERIFY(w.openFile(a));
        QVERIFY(w.isReadOnly());
        auto *enable = w.findChild<QPushButton *>(QStringLiteral("enableEditing"));
        QVERIFY2(enable, "the held-back bar has no Enable Editing button");
        QVERIFY(w.findChild<QWidget *>(QStringLiteral("heldBackBar")));
        enable->click();
        QVERIFY(!w.isReadOnly());
        QTRY_VERIFY(!w.findChild<QWidget *>(QStringLiteral("heldBackBar")));
        jp::MainWindow again;
        QVERIFY(again.openFile(a));
        QVERIFY(!again.isReadOnly());   // (this file, now)
        jp::MainWindow other;
        QVERIFY(other.openFile(b));
        QVERIFY(other.isReadOnly());   // (and not the other one)
    }

    // A publication open for reading only has a bar across the top that says why, with Save a Copy; one that is not has none; the bar goes when it can be changed.
    void aPublicationOpenForReadingOnlyHasABarThatSaysWhy()
    {
        using Why = jp::AppWindow::ReadOnlyWhy;
        readonlybar::checkSentencesAreOwn();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString a = dir.filePath(QStringLiteral("a.jpub")), b = dir.filePath(QStringLiteral("b.jpub"));
        {
            jp::MainWindow w;
            w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
            QVERIFY(w.saveTo(a));
            QVERIFY(w.saveTo(b));
        }
        struct Reset {
            ~Reset() { jp::trust::setOutsideStandIn({}); }
        } reset;
        jp::MainWindow plain;
        plain.show();
        QVERIFY(plain.openFile(a));
        QVERIFY(!plain.isReadOnly());
        QVERIFY(!readonlybar::barOf(&plain));
        jp::MainWindow chosen;
        chosen.show();
        {
            readonlybar::AlertCount opened;
            QVERIFY(chosen.openFile(b, jp::OpenHow::ReadOnly));
            QCOMPARE(opened.alerts, 1);   // (said once when the document opens)
        }
        readonlybar::checkBarSays(&chosen, Why::Chosen, false);
        readonlybar::checkBarLook(&chosen);
        readonlybar::checkAnnouncedOnce(&chosen, Why::Chosen);
        chosen.setReadOnlyWhy(Why::Final);
        readonlybar::checkBarSays(&chosen, Why::Final, false);
        chosen.setReadOnlyWhy(Why::ByChoice);
        readonlybar::checkBarSays(&chosen, Why::ByChoice, false);
        chosen.setReadOnly(false);
        readonlybar::checkBarGone(&chosen);
        jp::trust::setOutsideStandIn([&](const QString &p) { return p == a; });
        jp::MainWindow held;
        held.show();
        QVERIFY(held.openFile(a));
        readonlybar::checkBarSays(&held, Why::Outside, true);
    }

    // Pictures of the bar, light and dark (a developer tool: nothing is checked without JO_SHOT_DIR).
    void grabTheReadOnlyBar()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString a = dir.filePath(QStringLiteral("shot.jpub"));
        {
            jp::MainWindow w;
            w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
            QVERIFY(w.saveTo(a));
        }
        jp::MainWindow w;
        w.resize(1100, 700);
        w.show();
        QVERIFY(w.openFile(a, jp::OpenHow::ReadOnly));
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        const QString shots = qEnvironmentVariable("JO_SHOT_DIR");
        if (shots.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        readonlybar::shootAll(&w, shots, QStringLiteral("pub"), jp::AppWindow::ReadOnlyWhy::ByChoice);
    }

    // A file with the system's real download mark is held back, and a save in place after Enable Editing leaves it without the mark.
    void aSaveInPlaceAfterEnableEditingTakesTheDownloadMarkOff()
    {
#ifdef Q_OS_LINUX
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("down.jpub"));
        {
            jp::MainWindow w;
            w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
            QVERIFY(w.saveTo(path));
        }
        const QByteArray url = "https://example.com/down.jpub";
        if (setxattr(QFile::encodeName(path).constData(), "user.xdg.origin.url", url.constData(), size_t(url.size()), 0) != 0) QSKIP("this file system keeps no extended attributes, so a download mark can not be set");
        QVERIFY(jp::trust::fromOutside(path));
        jp::MainWindow w;
        w.show();
        QVERIFY(w.openFile(path));
        QVERIFY(w.isReadOnly());
        w.findChild<QPushButton *>(QStringLiteral("enableEditing"))->click();
        QVERIFY(!w.isReadOnly());
        QVERIFY(w.saveTo(path));
        QVERIFY(!jp::trust::fromOutside(path));
#else
        QSKIP("this checks the Linux mark; the Windows and Mac marks are checked in the shell tests");
#endif
    }

    // The path relative to the publication wins when the publication was
    // moved together with its pictures, even where the old path still exists.
    void linkedPictureMovedWithPublication()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QDir root(dir.path());
        QVERIFY(root.mkpath(QStringLiteral("a/pictures")));
        const QString file = linkPicture(root.filePath(QStringLiteral("a/pictures/p.png")), QSize(400, 300), QColor(200, 30, 30));
        auto doc = jp::Document::blank(QSizeF(612, 792));
        auto item = std::make_shared<jp::PictureItem>();
        item->rect = QRectF(100, 100, 400, 300);
        item->imgRect = QRectF(0, 0, 400, 300);
        item->imageId = doc->addLinkedImage(linkFileBytes(file), QStringLiteral("png"), file, false);
        const QString id = item->imageId;
        doc->pages[0]->items.push_back(item);
        QString err;
        QVERIFY(jp::savePublication(*doc, root.filePath(QStringLiteral("a/book.jpub")), QImage(), &err));

        // Moved together: the copy in b has other contents, and is the one found.
        QVERIFY(root.mkpath(QStringLiteral("b/pictures")));
        QVERIFY(QFile::copy(root.filePath(QStringLiteral("a/book.jpub")), root.filePath(QStringLiteral("b/book.jpub"))));
        const QString moved = linkPicture(root.filePath(QStringLiteral("b/pictures/p.png")), QSize(400, 300), QColor(30, 30, 200));
        auto back = jp::loadPublication(root.filePath(QStringLiteral("b/book.jpub")), &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(back->images[id].sourcePath, QFileInfo(moved).absoluteFilePath());
        QCOMPARE(back->images[id].bytes, linkFileBytes(moved));
        QCOMPARE(back->linkStatus(id), jp::LinkStatus::Modified);   // not the file it was made from

        // Not moved: the full path is still the link, but the file is outside the folder
        // the publication is in now, so it is not looked at (see linksOutsideTheFolderAreNotFollowed).
        QVERIFY(root.mkpath(QStringLiteral("c")));
        QVERIFY(QFile::copy(root.filePath(QStringLiteral("a/book.jpub")), root.filePath(QStringLiteral("c/book.jpub"))));
        auto stayed = jp::loadPublication(root.filePath(QStringLiteral("c/book.jpub")), &err);
        QVERIFY2(stayed, qPrintable(err));
        QCOMPARE(stayed->images[id].sourcePath, QFileInfo(file).absoluteFilePath());
        QCOMPARE(stayed->linkStatus(id), jp::LinkStatus::NotUpdated);

        // Saved somewhere else, the link is kept relative to the new place.
        QVERIFY(jp::savePublication(*stayed, root.filePath(QStringLiteral("c/again.jpub")), QImage(), &err));
        QMap<QString, QByteArray> entries;
        QVERIFY(jp::readZip(linkFileBytes(root.filePath(QStringLiteral("c/again.jpub"))), entries));
        const QJsonObject json = QJsonDocument::fromJson(entries["document.json"]).object();
        QCOMPARE(json["images"].toArray()[0].toObject()["relative"].toString(), QStringLiteral("../a/pictures/p.png"));
    }

    // A file that has gone leaves the preview on the page; the picture is
    // Missing, its size is still the file's, and the Design Checker says so.
    void linkedPictureMissingShowsPreview()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = linkPicture(dir.filePath(QStringLiteral("photo.png")), QSize(1200, 900), QColor(200, 30, 30));
        jp::MainWindow w;
        w.show();
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.insertFiles({file}, QPointF(-1, -1), jp::PictureInsert::Link);
        const QString path = dir.filePath(QStringLiteral("book.jpub"));
        QVERIFY(w.saveTo(path));
        const QString id = linkFirstPicture(w.editor()->doc())->imageId;
        QVERIFY(QFile::remove(file));
        QCOMPARE(w.editor()->doc()->linkStatus(id), jp::LinkStatus::Missing);   // gone while the publication is open

        QString err;
        auto back = jp::loadPublication(path, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(back->linkStatus(id), jp::LinkStatus::Missing);
        QCOMPARE(back->imageSize(id), QSize(1200, 900));
        const QImage shown = back->image(id);
        QVERIFY(!shown.isNull());
        QCOMPARE(std::max(shown.width(), shown.height()), 512);   // the preview
        // ... and it is what the page shows.
        jp::PictureItem *pic = linkFirstPicture(back.get());
        const QImage page = linkRender(back.get());
        const QPoint left = (pic->rect.topLeft() + QPointF(pic->rect.width() * 0.25, pic->rect.height() * 0.5)).toPoint();
        const QPoint right = (pic->rect.topLeft() + QPointF(pic->rect.width() * 0.75, pic->rect.height() * 0.5)).toPoint();
        QVERIFY(linkColorsClose(QColor(page.pixel(left)), QColor(200, 30, 30)));
        QVERIFY(linkColorsClose(QColor(page.pixel(right)), QColor(55, 225, 225)));

        // The Design Checker names both problems.
        w.editor()->setDocument(std::move(back), path);
        w.showTaskPane(QStringLiteral("designchecker"));
        w.refreshUi();
        QStringList found;
        for (auto *l : w.findChildren<QListWidget *>())
            for (int i = 0; i < l->count(); ++i) found << l->item(i)->text();
        QVERIFY2(found.contains(QStringLiteral("Linked picture is missing (Page 1)")), qPrintable(found.join('|')));
        QVERIFY2(found.contains(QStringLiteral("Picture is linked, not embedded (Page 1)")), qPrintable(found.join('|')));
    }

    // A changed file shows as Modified, in the Graphics Manager too, until
    // Update Link reads it again; Update Link can be undone.
    void linkedPictureModifiedUpdates()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = linkPicture(dir.filePath(QStringLiteral("photo.png")), QSize(800, 600), QColor(200, 30, 30));
        jp::MainWindow w;
        w.show();
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.insertFiles({file}, QPointF(-1, -1), jp::PictureInsert::Link);
        jp::Document *doc = w.editor()->doc();
        jp::PictureItem *pic = linkFirstPicture(doc);
        const QString oldId = pic->imageId;
        QCOMPARE(doc->linkStatus(oldId), jp::LinkStatus::Linked);

        // Changed while open: Modified, still drawn as it was, then updated.
        linkPicture(file, QSize(600, 300), QColor(30, 200, 30));
        QCOMPARE(doc->linkStatus(oldId), jp::LinkStatus::Modified);
        QCOMPARE(doc->image(oldId).size(), QSize(800, 600));
        w.editor()->select(pic->id);
        w.showTaskPane(QStringLiteral("graphics"));
        w.refreshUi();
        QListWidget *list = nullptr;
        for (auto *l : w.findChildren<QListWidget *>())
            if (l->accessibleName() == QLatin1String("Pictures")) list = l;
        QVERIFY(list);
        QCOMPARE(list->count(), 1);
        QVERIFY2(list->item(0)->text().contains(QStringLiteral("Modified")), qPrintable(list->item(0)->text()));
        list->setCurrentRow(0);
        QPushButton *update = nullptr;
        for (auto *b : w.findChildren<QPushButton *>())
            if (b->text() == QLatin1String("Update Link")) update = b;
        QVERIFY(update);
        QVERIFY(update->isEnabled());
        update->click();
        w.refreshUi();
        pic = linkFirstPicture(doc);
        QVERIFY(pic->imageId != oldId);
        QCOMPARE(doc->linkStatus(pic->imageId), jp::LinkStatus::Linked);
        QCOMPARE(doc->image(pic->imageId).size(), QSize(600, 300));
        QVERIFY(std::abs(pic->imgRect.width() / pic->imgRect.height() - 2.0) < 0.02);   // the new shape, not the old one
        QVERIFY2(list->item(0)->text().contains(QStringLiteral("Linked")), qPrintable(list->item(0)->text()));
        QCOMPARE(doc->images[pic->imageId].preview.isEmpty(), false);
        QCOMPARE(QImage::fromData(doc->images[pic->imageId].preview).size(), QSize(512, 256));   // the preview follows the file

        w.editor()->undo();
        QCOMPARE(linkFirstPicture(doc)->imageId, oldId);
        QCOMPARE(doc->linkStatus(oldId), jp::LinkStatus::Modified);

        // Changed while closed: the picture draws from the file, Modified until updated.
        const QString path = dir.filePath(QStringLiteral("book.jpub"));
        QVERIFY(w.saveTo(path));
        linkPicture(file, QSize(300, 600), QColor(30, 30, 200));
        QString err;
        auto back = jp::loadPublication(path, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(back->linkStatus(oldId), jp::LinkStatus::Modified);
        QCOMPARE(back->image(oldId).size(), QSize(300, 600));
    }

    // Embed Picture turns a link into a stored copy that outlives the file;
    // Change Link points the picture at another file.
    void embedAndChangeLinkedPicture()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = linkPicture(dir.filePath(QStringLiteral("photo.png")), QSize(800, 600), QColor(200, 30, 30), true);
        const QString other = linkPicture(dir.filePath(QStringLiteral("other.png")), QSize(400, 400), QColor(30, 30, 200));
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.insertFiles({file}, QPointF(-1, -1), jp::PictureInsert::Link);
        jp::Document *doc = w.editor()->doc();
        const QString picId = linkFirstPicture(doc)->id;
        const QString linkedId = linkFirstPicture(doc)->imageId;

        QVERIFY(w.editor()->changeLink(picId, other));
        QCOMPARE(doc->images[linkFirstPicture(doc)->imageId].sourcePath, QFileInfo(other).absoluteFilePath());
        QCOMPARE(doc->image(linkFirstPicture(doc)->imageId).size(), QSize(400, 400));
        QVERIFY(!w.editor()->changeLink(picId, dir.filePath(QStringLiteral("nothing.png"))));   // no such file: nothing changes
        QCOMPARE(doc->images[linkFirstPicture(doc)->imageId].sourcePath, QFileInfo(other).absoluteFilePath());
        w.editor()->undo();
        QCOMPARE(linkFirstPicture(doc)->imageId, linkedId);

        QVERIFY(w.editor()->embedPicture(picId));
        const QString embeddedId = linkFirstPicture(doc)->imageId;
        QVERIFY(embeddedId != linkedId);
        QVERIFY(!doc->images[embeddedId].linked);
        QCOMPARE(doc->linkStatus(embeddedId), jp::LinkStatus::Embedded);
        QCOMPARE(doc->images[embeddedId].bytes, linkFileBytes(file));
        QVERIFY(!w.editor()->embedPicture(picId));   // nothing left to embed

        const QString path = dir.filePath(QStringLiteral("book.jpub"));
        QVERIFY(w.saveTo(path));
        QVERIFY(QFile::remove(file));
        QString err;
        auto back = jp::loadPublication(path, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(back->linkStatus(embeddedId), jp::LinkStatus::Embedded);
        QCOMPARE(back->image(embeddedId).size(), QSize(800, 600));

        w.editor()->undo();   // back to the link
        QCOMPARE(linkFirstPicture(doc)->imageId, linkedId);
        QCOMPARE(doc->linkStatus(linkedId), jp::LinkStatus::Missing);
    }

    // Saving to .pub embeds the full picture from the file; when the file is
    // gone, the preview.
    void pubExportEmbedsLinkedPictures()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = linkPicture(dir.filePath(QStringLiteral("photo.png")), QSize(1000, 800), QColor(200, 30, 30), true);
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.insertFiles({file}, QPointF(-1, -1), jp::PictureInsert::Link);
        const QString path = dir.filePath(QStringLiteral("book.jpub"));
        QVERIFY(w.saveTo(path));

        QString err;
        auto exportedSize = [&](jp::Document *doc, const QString &name) {
            const QString pub = dir.filePath(name);
            if (!jp::exportPublisher(*doc, pub, &err)) return QSize();
            auto back = jp::importPublisherFile(pub, &err);
            if (!back) return QSize();
            for (const auto &it : back->pages[0]->items)
                if (auto *p = dynamic_cast<jp::PictureItem *>(it.get())) return back->image(p->imageId).size();
            return QSize();
        };
        auto present = jp::loadPublication(path, &err);
        QVERIFY2(present, qPrintable(err));
        QCOMPARE(exportedSize(present.get(), QStringLiteral("full.pub")), QSize(1000, 800));

        QVERIFY(QFile::remove(file));
        auto gone = jp::loadPublication(path, &err);
        QVERIFY2(gone, qPrintable(err));
        const QSize small = exportedSize(gone.get(), QStringLiteral("preview.pub"));
        QVERIFY2(!small.isEmpty() && std::max(small.width(), small.height()) == 512, qPrintable(err));
    }

    // Pack and Go and e-mail send the pictures themselves, not links to files
    // the other computer doesn't have.
    void sharedPublicationsEmbedLinkedPictures()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = linkPicture(dir.filePath(QStringLiteral("photo.png")), QSize(900, 700), QColor(200, 30, 30));
        auto doc = jp::Document::blank(QSizeF(612, 792));
        auto item = std::make_shared<jp::PictureItem>();
        item->rect = QRectF(100, 100, 400, 300);
        item->imgRect = QRectF(0, 0, 400, 300);
        item->imageId = doc->addLinkedImage(linkFileBytes(file), QStringLiteral("png"), file, false);
        const QString id = item->imageId;
        doc->pages[0]->items.push_back(item);
        QString err;
        const QByteArray sent = jp::publicationBytes(*doc, QImage(), QString(), true);
        QVERIFY(QFile::remove(file));
        auto there = jp::publicationFromBytes(sent, &err);
        QVERIFY2(there, qPrintable(err));
        QCOMPARE(there->linkStatus(id), jp::LinkStatus::NotUpdated);   // opened with no folder of its own: no file is looked at
        QCOMPARE(there->image(id).size(), QSize(900, 700));   // whole, not the preview
    }

    // Files from before pictures could be linked have the same pictures,
    // embedded, and a picture that isn't linked writes nothing about links.
    void embeddedPicturesWriteNoLinkFields()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = linkPicture(dir.filePath(QStringLiteral("photo.png")), QSize(300, 200), QColor(200, 30, 30));
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.insertFiles({file}, QPointF(-1, -1));
        const QString id = linkFirstPicture(w.editor()->doc())->imageId;
        const QJsonObject io = w.editor()->doc()->toJson()["images"].toArray()[0].toObject();
        QStringList keys = io.keys();
        keys.sort();
        QCOMPARE(keys, (QStringList{"format", "h", "id", "linked", "source", "w"}));
        QString err;
        auto back = jp::publicationFromBytes(jp::publicationBytes(*w.editor()->doc(), QImage()), &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(back->linkStatus(id), jp::LinkStatus::Embedded);
        QVERIFY(!back->images[id].linked);
        QCOMPARE(back->images[id].bytes, linkFileBytes(file));
        // An embedded copy of a file that is also linked stays a separate picture.
        w.insertFiles({file}, QPointF(-1, -1), jp::PictureInsert::Link);
        w.insertFiles({file}, QPointF(-1, -1));
        QSet<QString> ids;
        for (const auto &it : w.editor()->doc()->pages[0]->items)
            if (auto *p = dynamic_cast<jp::PictureItem *>(it.get())) ids.insert(p->imageId);
        QCOMPARE(ids.size(), 2);
    }

    // Insert Picture's file dialog has an "Insert as" choice with a name, and
    // the choice decides how the picture joins the publication.
    void insertPictureDialogOffersLinking()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = linkPicture(dir.filePath(QStringLiteral("photo.png")), QSize(300, 200), QColor(200, 30, 30));
        jp::Settings::get().setValue(QStringLiteral("dirs/pictures"), dir.path());
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        QString name;
        QStringList choices;
        QTimer poll;
        poll.setInterval(20);
        QObject::connect(&poll, &QTimer::timeout, [&] {
            auto *dlg = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
            if (!dlg) return;
            poll.stop();
            if (auto *how = dlg->findChild<QComboBox *>(QStringLiteral("insertAs"))) {
                name = how->accessibleName();
                for (int i = 0; i < how->count(); ++i) choices << how->itemText(i);
                how->setCurrentIndex(2);
            }
            if (auto *typed = dlg->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"))) typed->setText(file);
            QMetaObject::invokeMethod(dlg, "accept");
        });
        poll.start();
        w.insertPictureFromFile();
        poll.stop();
        QCOMPARE(name, QStringLiteral("Insert as"));
        QCOMPARE(choices, (QStringList{"Insert", "Link to File", "Insert and Link"}));
        jp::PictureItem *pic = linkFirstPicture(w.editor()->doc());
        QVERIFY(pic);
        const jp::ImageData &img = w.editor()->doc()->images[pic->imageId];
        QVERIFY(img.linked);
        QVERIFY(img.keepsCopy);
    }

    // A linked picture that is copied and pasted stays linked to its file.
    void copiedLinkedPictureStaysLinked()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = linkPicture(dir.filePath(QStringLiteral("photo.png")), QSize(300, 200), QColor(200, 30, 30));
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.insertFiles({file}, QPointF(-1, -1), jp::PictureInsert::Link);
        jp::Document *doc = w.editor()->doc();
        const QString id = linkFirstPicture(doc)->imageId;
        w.editor()->select(linkFirstPicture(doc)->id);
        w.editor()->copy();
        w.editor()->paste();
        QCOMPARE(int(doc->pages[0]->items.size()), 2);
        for (const auto &it : doc->pages[0]->items) {
            auto *p = dynamic_cast<jp::PictureItem *>(it.get());
            QVERIFY(p);
            QVERIFY(doc->images[p->imageId].linked);
            QCOMPARE(p->imageId, id);
        }
    }

    // A picture file is read only when it is a regular file of at most
    // kMaxPictureFile bytes: not a pipe or a device, not an empty file, not a
    // huge one. Every way in (open, Insert, Update Link, Change Link) uses it.
    void pictureFilesAreReadSafely()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString good = linkPicture(dir.filePath(QStringLiteral("good.png")), QSize(40, 30), QColor(200, 30, 30));
        auto read = [](const QString &path) {
            QByteArray bytes;
            QString format;
            QSize px;
            return jp::readPictureFile(path, 0, &bytes, &format, &px);
        };
        QVERIFY(read(good));
        QVERIFY(!read(dir.filePath(QStringLiteral("nothing.png"))));
        QVERIFY(!read(dir.path()));   // a folder
        QFile empty(dir.filePath(QStringLiteral("empty.png")));
        QVERIFY(empty.open(QIODevice::WriteOnly));
        empty.close();
        QVERIFY(!read(empty.fileName()));
        // A real picture followed by zeros, one byte past the limit: too big, though it would decode.
        QByteArray padded = linkFileBytes(good);
        QFile big(dir.filePath(QStringLiteral("big.png")));
        QVERIFY(big.open(QIODevice::WriteOnly));
        QVERIFY(big.write(padded) == padded.size());
        QVERIFY(big.resize(jp::kMaxPictureFile + 1));
        big.close();
        QVERIFY(!read(big.fileName()));
        QVERIFY(big.resize(jp::kMaxPictureFile));   // exactly the limit is still fine
        QVERIFY(read(big.fileName()));
        QVERIFY(big.remove());
#ifdef Q_OS_UNIX
        // A named pipe would block the first open of it forever, and a file the
        // system reports as empty can be endless.
        const QString fifo = dir.filePath(QStringLiteral("pipe.png"));
        QVERIFY(::mkfifo(QFile::encodeName(fifo).constData(), 0600) == 0);
        QVERIFY(!read(fifo));
        QVERIFY(!read(QStringLiteral("/dev/zero")));
        QVERIFY(!read(QStringLiteral("/dev/null")));
        if (QFileInfo::exists(QStringLiteral("/proc/self/maps"))) QVERIFY(!read(QStringLiteral("/proc/self/maps")));   // a file of size 0

        // Insert, Change Link, and Update Link on it do nothing, and don't wait.
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.insertFiles({fifo}, QPointF(-1, -1), jp::PictureInsert::Embed);
        QVERIFY(!linkFirstPicture(w.editor()->doc()));
        w.insertFiles({good}, QPointF(-1, -1), jp::PictureInsert::Link);
        jp::PictureItem *pic = linkFirstPicture(w.editor()->doc());
        QVERIFY(pic);
        const QString picId = pic->id, imageId = pic->imageId;
        QVERIFY(!w.editor()->changeLink(picId, fifo));
        QVERIFY(QFile::remove(good));
        QVERIFY(::mkfifo(QFile::encodeName(good).constData(), 0600) == 0);   // the linked file becomes a pipe
        QCOMPARE(w.editor()->doc()->linkStatus(imageId), jp::LinkStatus::Missing);
        QVERIFY(!w.editor()->updateLink(picId));
        QCOMPARE(linkFirstPicture(w.editor()->doc())->imageId, imageId);
#endif
    }

    // Answers the dialogs a picker opens: when `button` is given, presses the button of that name on the dialog found first, and the file dialog it opens (or the one `open` opens) is
    // given `file`; then the first dialog is closed. Looks every 20 ms, for as long as 10 seconds.
    static void pickFile(const std::function<void()> &open, const QString &button, const QString &file)
    {
        QTimer poll;
        poll.setInterval(20);
        int looks = 0;
        bool pressed = button.isEmpty(), chosen = false;
        QObject::connect(&poll, &QTimer::timeout, [&] {
            QWidget *top = QApplication::activeModalWidget();
            if (++looks > 500) {
                poll.stop();
                if (top) top->close();
                return;
            }
            if (!top) return;
            if (auto *chooser = qobject_cast<QFileDialog *>(top)) {
                if (chosen) return;
                chosen = true;
                if (auto *typed = chooser->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"))) typed->setText(file);
                QMetaObject::invokeMethod(chooser, "accept", Qt::QueuedConnection);
                return;
            }
            if (!pressed) {
                pressed = true;
                // (pressed from the event loop, not here: a timer's own slot is not entered again while it waits in a dialog)
                for (auto *b : top->findChildren<QPushButton *>())
                    if (b->text() == button) {
                        QTimer::singleShot(0, b, [b] { b->click(); });
                        break;
                    }
                return;
            }
            if (chosen || looks > 400) {
                poll.stop();
                top->close();
            }
        });
        poll.start();
        open();
        poll.stop();
        QVERIFY2(looks <= 500, "the picker's dialog was not found");
    }

    // A picture file one byte over the limit, and one under it, for the pickers: a real picture followed by zeros (sparse on disk).
    static QString pickerFile(const QString &path, bool tooBig)
    {
        const QString made = linkPicture(path, QSize(40, 30), QColor(200, 30, 30));
        if (tooBig) {
            QFile f(made);
            if (!f.open(QIODevice::ReadWrite) || !f.resize(jp::kMaxPictureFile + 1)) return QString();
        }
        return made;
    }

    // Each picker that takes a picture for a fill, a texture, or a logo reads it as every picture is read: the file's size is checked before any byte is read, so a file past
    // kMaxPictureFile adds nothing and none of its bytes were read (counted), and a small one is read whole and added.
    void pickersCheckTheFileSizeBeforeReading_data()
    {
        QTest::addColumn<int>("which");
        QTest::newRow("picture fill command") << 0;
        QTest::newRow("fill effects picture") << 1;
        QTest::newRow("fill effects texture") << 2;
        QTest::newRow("business logo") << 3;
    }

    void pickersCheckTheFileSizeBeforeReading()
    {
        QFETCH(int, which);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        jp::Document *doc = w.editor()->doc();
        auto pick = [&](const QString &file) {
            if (which == 0) {
                auto shape = std::make_shared<jp::ShapeItem>();
                shape->rect = QRectF(50, 50, 100, 100);
                w.editor()->addItem(shape);
                pickFile([&] { w.act(QStringLiteral("fill.picture"))->trigger(); }, QString(), file);
            } else if (which == 3) {
                pickFile([&] { jp::businessInfoDialog(&w, w.editor()); }, QStringLiteral("Add Logo…"), file);
            } else {
                jp::Fill fill;
                pickFile([&] { jp::fillEffectsDialog(&w, w.editor(), fill); }, which == 1 ? QStringLiteral("Select Picture…") : QStringLiteral("Other Texture…"), file);
            }
        };
        const QString small = pickerFile(dir.filePath(QStringLiteral("small.png")), false);
        const QString big = pickerFile(dir.filePath(QStringLiteral("big.png")), true);
        QVERIFY(!small.isEmpty() && !big.isEmpty());
        QCOMPARE(QFileInfo(big).size(), jp::kMaxPictureFile + 1);
        const qint64 imagesBefore = doc->images.size(), readBefore = jp::pictureFileBytesReadForTest();
        pick(big);
        QCOMPARE(jp::pictureFileBytesReadForTest(), readBefore);
        QCOMPARE(qint64(doc->images.size()), imagesBefore);
        pick(small);
        QCOMPARE(jp::pictureFileBytesReadForTest(), readBefore + QFileInfo(small).size());
        QCOMPARE(qint64(doc->images.size()), imagesBefore + 1);
    }

    // A hostile picture (a tiny JPEG of thousands of scans, which takes minutes to decode, and a PNG that declares 20,000 pixels square) used as a shape's picture fill and as a page's background,
    // each chosen through the Picture Fill command and stored in a .jpub that is opened again: neither is decoded, the page shows no picture (a gray box or nothing, never the picture), and a good one still fills.
    void aHostilePictureAsAFillOrABackgroundIsNeverDecoded()
    {
        jp::initCore();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // (progressive pictures: the toolkit decodes every scan of one, so a fill that is not guarded really decodes this one and draws it)
        int each = 0;
        const QByteArray lighter = progressiveScanBombJpeg(1000, 1, &each);   // (one set of scans: it decodes, and fills)
        QVERIFY(each > 0);
        const QByteArray slow = progressiveScanBombJpeg(1000, jp::kMaxPictureWork / (1000 * 1000) / each + 2);
        QVERIFY(!slow.isEmpty() && !lighter.isEmpty());
        QVERIFY(jp::pictureHeaderOf(slow).tooSlow() && !jp::pictureHeaderOf(lighter).tooSlow());
        QByteArray good;
        {
            QImage flat(64, 64, QImage::Format_RGB32);
            flat.fill(QColor(10, 200, 30));
            QBuffer out(&good);
            out.open(QIODevice::WriteOnly);
            QVERIFY(flat.save(&out, "PNG"));
        }
        struct Case { const char *name; QByteArray bytes; QString suffix; bool hostile; };
        const QList<Case> cases = {{"slow", slow, QStringLiteral("jpg"), true}, {"huge", monoPng(20000), QStringLiteral("png"), true}, {"good", good, QStringLiteral("png"), false}, {"lighter", lighter, QStringLiteral("jpg"), false}};
        // The page's colors at a point inside the shape and at one on the bare background.
        auto painted = [](jp::Document &doc) {
            jp::LayoutCache cache;
            jp::PaintContext ctx;
            ctx.doc = &doc;
            ctx.cache = &cache;
            ctx.opt.output = true;
            QImage page(612, 792, QImage::Format_RGB32);
            page.fill(Qt::white);
            QPainter p(&page);
            jp::Renderer::paintPage(&p, ctx, 0);
            p.end();
            return page;
        };
        for (const Case &c : cases) {
            const QString file = writeFile(dir.filePath(QStringLiteral("%1.%2").arg(QLatin1String(c.name), c.suffix)), c.bytes);
            QVERIFY(!file.isEmpty());
            // The Picture Fill command, on a shape.
            jp::MainWindow w;
            w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
            auto shape = std::make_shared<jp::ShapeItem>();
            shape->rect = QRectF(300, 300, 200, 200);
            w.editor()->addItem(shape);
            const qint64 decoded = jp::pictureDecodedBytesForTest();
            pickFile([&] { w.act(QStringLiteral("fill.picture"))->trigger(); }, QString(), file);
            QCOMPARE(jp::pictureDecodedBytesForTest(), decoded);   // (the choice decodes nothing)
            jp::Document *doc = w.editor()->doc();
            QString id;
            for (const auto &it : doc->pages[0]->items)
                if (it->fill.type == jp::Fill::Picture) id = it->fill.imageId;
            if (!c.hostile) QVERIFY(!id.isEmpty());
            // The same picture as a page background, and as a shape's fill, saved and opened again.
            auto stored = jp::Document::blank(QSizeF(612, 792));
            const QString key = stored->addImage(c.bytes, c.suffix);
            if (!key.isEmpty()) {
                jp::Fill fill;
                fill.type = jp::Fill::Picture;
                fill.imageId = key;
                stored->pages[0]->background = fill;
                auto filled = std::make_shared<jp::ShapeItem>();
                filled->rect = QRectF(300, 300, 200, 200);
                filled->fill = fill;
                filled->stroke.color = jp::ColorRef::none();
                stored->pages[0]->items.push_back(filled);
            }
            QString error;
            const QString jpub = dir.filePath(QStringLiteral("%1.jpub").arg(QLatin1String(c.name)));
            QVERIFY2(jp::savePublication(*stored, jpub, QImage(), &error), qPrintable(error));
            const auto again = jp::loadPublication(jpub, &error);
            QVERIFY2(again, qPrintable(error));
            const qint64 before = jp::pictureDecodedBytesForTest(), slowBefore = jp::pictureSlowRefusalsForTest();
            const QImage page = painted(*again);
            const QColor bare = page.pixelColor(20, 20), inside = page.pixelColor(400, 400);
            if (c.hostile) {
                QCOMPARE(jp::pictureDecodedBytesForTest(), before);   // (nothing was decoded to paint the page)
                QCOMPARE(jp::pictureSlowRefusalsForTest(), slowBefore);   // (and the reader was not even asked: the picture's own check stopped it before)
                QVERIFY2(bare.red() > 200 && bare.green() > 200 && bare.blue() > 200, qPrintable(QLatin1String(c.name) + QStringLiteral(" background ") + bare.name()));
                QVERIFY2(inside.red() > 200 && inside.green() > 200 && inside.blue() > 200, qPrintable(QLatin1String(c.name) + QStringLiteral(" fill ") + inside.name()));
            } else {
                QVERIFY2(bare.red() < 200 && inside.red() < 200, qPrintable(bare.name() + QLatin1Char(' ') + inside.name()));   // (a good one is still drawn, as the background and as the fill)
            }
        }
    }

    // A PNG that is only its header: the size, depth, and color type it declares, a physical-size chunk when `dpm` is more than 0, and no pixels at all (a few dozen bytes).
    static QByteArray headerOnlyPng(quint32 width, quint32 height, int depth = 8, int colorType = 2, quint32 dpm = 0)
    {
        auto be = [](quint32 v) { QByteArray b(4, '\0'); for (int i = 0; i < 4; ++i) b[i] = char((v >> (8 * (3 - i))) & 255); return b; };
        auto chunk = [&](const char *type, const QByteArray &data) { return be(quint32(data.size())) + QByteArray(type, 4) + data + be(jp::crc32(QByteArray(type, 4) + data)); };
        QByteArray header;
        for (quint32 v : {width, height})
            for (int i = 3; i >= 0; --i) header.append(char((v >> (8 * i)) & 255));
        header.append(char(depth)).append(char(colorType)).append(char(0)).append(char(0)).append(char(0));
        const QByteArray physical = dpm ? chunk("pHYs", be(dpm) + be(dpm) + QByteArray(1, '\1')) : QByteArray();
        return QByteArray("\x89PNG\r\n\x1a\n", 8) + chunk("IHDR", header) + physical + chunk("IDAT", QByteArray()) + chunk("IEND", QByteArray());
    }

    // A real picture of one bit a pixel, all black, `side` pixels square: 20,000 of them is 400 million pixels (past the limit), which the toolkit decodes in 50 MB, and the file is
    // a few dozen kilobytes. Made once.
    static const QByteArray &monoPng(int side)
    {
        static QHash<int, QByteArray> made;
        QByteArray &png = made[side];
        if (png.isEmpty()) {
            QImage img(side, side, QImage::Format_Mono);
            img.setColorTable({qRgb(0, 0, 0), qRgb(0, 0, 0)});
            img.fill(0);
            QBuffer out(&png);
            out.open(QIODevice::WriteOnly);
            img.save(&out, "PNG");
        }
        return png;
    }

    // A picture's file bytes written to `path`.
    static QString writeFile(const QString &path, const QByteArray &bytes)
    {
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size()) return QString();
        return path;
    }

    // A picture's header says what a decode takes, and a picture that would take more than kMaxPicturePeakBytes (or has more than kMaxPicturePixels) is refused from the header, before
    // any pixel is made, by every path that decodes one: a stored picture, the preview's merged picture, Insert Picture, and a picture added to a publication. The picture is a real one
    // the toolkit WOULD decode (20,000 square, one bit a pixel, 50 MB), so a guard that is off shows as a picture that appears; each refusal is counted.
    void hugePictureHeadersAreRefusedBeforeDecoding()
    {
        jp::initCore();
        QCOMPARE(QImageReader::allocationLimit(), 2048);   // megabytes: one decode never allocates more (print covers carry 600 dpi photos)
        const QByteArray huge = monoPng(20000);
        QVERIFY(huge.size() < 200 * 1024);
        QCOMPARE(jp::pictureHeaderSize(huge), QSize(20000, 20000));
        QVERIFY(jp::pictureHeaderTooBig(huge));
        QVERIFY(!jp::pictureHeaderTooBig(linkPictureBytes(QSize(30, 20), Qt::red)));
        // Insert, Change Link and the rest: the file is not a picture that can be read.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = writeFile(dir.filePath(QStringLiteral("huge.png")), huge);
        QVERIFY(!file.isEmpty());
        qint64 refused = jp::pictureRefusalsForTest();
        const qint64 decoded = jp::pictureDecodedBytesForTest(), decodes = jp::pictureDecodesForTest();
        QByteArray bytes;
        QString format;
        QSize px;
        QVERIFY(!jp::readPictureFile(file, 0, &bytes, &format, &px));
        QCOMPARE(jp::pictureRefusalsForTest(), ++refused);
        // Added to a publication: left out, and counted as left out.
        auto doc = jp::Document::blank(QSizeF(612, 792));
        const int leftOut = doc->imagesLeftOut;
        QVERIFY(doc->addImage(huge, QStringLiteral("png")).isEmpty());
        QCOMPARE(doc->imagesLeftOut, leftOut + 1);
        QCOMPARE(jp::pictureRefusalsForTest(), ++refused);
        // The renderer's merged picture (a picture field's file) and every other decode by bytes.
        QVERIFY(jp::decodePictureWithinLimits(huge).isNull());
        QCOMPARE(jp::pictureRefusalsForTest(), ++refused);
        // A picture stored in a publication with no size of its own, and one a link's file holds, are not decoded either.
        jp::ImageData stored;
        stored.bytes = huge;
        stored.format = QStringLiteral("png");
        const qint64 imageDecodes = jp::Document::imageDecodesForTest();
        QVERIFY(stored.image().isNull());
        QCOMPARE(jp::Document::imageDecodesForTest(), imageDecodes + 1);   // (asked for once; the header ended it)
        QCOMPARE(jp::pictureRefusalsForTest(), ++refused);
        QVERIFY(stored.cache.isNull());
        // Nothing was decoded by any of them: not one pixel got past the guard.
        QCOMPARE(jp::pictureDecodedBytesForTest(), decoded);
        QCOMPARE(jp::pictureDecodesForTest(), decodes);
        // The toolkit alone decodes it (so a path that skips the guard shows the picture): 400 million pixels, 50 MB.
        QCOMPARE(QImage::fromData(huge).size(), QSize(20000, 20000));
    }

    // What a decode takes is judged in bytes, not pixels: the same pixels take 1 byte, 4, or 8, and the toolkit makes a second copy for some formats and drawing makes one at 4 bytes a
    // pixel. The most a decode may take at its peak is 1 GiB (kMaxPicturePeakBytes, the budget of a publication's decoded pictures): here are the numbers at the edges, the print
    // photos and the book cover that must go in whole, and the 16,384-pixel squares that took 1.6 to 4.2 GB.
    void aPicturesDecodeIsJudgedInBytes()
    {
        jp::initCore();
        auto header = [](quint32 w, quint32 h, int depth, int type) { return jp::pictureHeaderOf(headerOnlyPng(w, h, depth, type)); };
        // 32 bits a pixel (8-bit color): held 4 bytes a pixel, the peak twice that.
        const jp::PictureHeader photo = header(5100, 6600, 8, 2);   // a 600 dpi letter page
        QCOMPARE(photo.size, QSize(5100, 6600));
        QCOMPARE(photo.heldBytes, qint64(5100) * 6600 * 4);
        QCOMPARE(photo.peakBytes, qint64(5100) * 6600 * 8);
        QVERIFY(!photo.tooBig());
        QVERIFY(!header(10000, 10100, 8, 2).tooBig());     // a book cover at 300 dpi: 101 million pixels, 808 MB at its peak
        QVERIFY(!header(11585, 11585, 8, 2).tooBig());     // the last square whose peak is under 1 GiB
        QVERIFY(header(11586, 11586, 8, 2).tooBig());
        // The same pixels at other depths: 64 bits (16-bit color with see-through) take twice as much, so a square that is fine at 32 bits is refused at 64.
        QVERIFY(!header(8200, 8200, 8, 6).tooBig());
        QCOMPARE(header(8200, 8200, 16, 6).heldBytes, qint64(8200) * 8200 * 8);
        QVERIFY(header(8200, 8200, 16, 6).tooBig());
        QVERIFY(!header(5100, 6600, 16, 6).tooBig());      // (a print photo at 16 bits: 539 MB at its peak)
        // 16,384 square: 268 million pixels, which is the pixel limit and no more; as gray, color, and 16-bit color it took 1.6, 2.1, and 4.2 GB, and is refused in all three.
        for (const QPair<int, int> &kind : {QPair<int, int>(8, 0), QPair<int, int>(8, 2), QPair<int, int>(16, 6)}) {
            const jp::PictureHeader big = header(16384, 16384, kind.first, kind.second);
            QVERIFY2(big.tooBig(), qPrintable(QStringLiteral("depth %1, type %2").arg(kind.first).arg(kind.second)));
            QVERIFY(big.peakBytes > jp::kMaxPicturePeakBytes);
        }
        // One bit a pixel holds 32 times as many pixels in a file, but drawing copies it to 4 bytes: 16,000 square is within, 16,384 is not, and the pixel limit holds besides.
        QVERIFY(!header(16000, 16000, 1, 0).tooBig());
        QVERIFY(header(16384, 16384, 1, 0).tooBig());
        QVERIFY(header(20000, 20000, 1, 0).tooBig());
        // A header that declares a size no picture has is judged without overflowing.
        QVERIFY(header(999999, 999999, 8, 2).tooBig());
        // A picture that is turned (a camera's) has a third copy.
        QVERIFY(!jp::pictureHeaderOf(linkPictureBytes(QSize(30, 20), Qt::red)).tooBig());
        // The numbers are in the limit's constants.
        QCOMPARE(jp::kMaxPicturePeakBytes, qint64(1) << 30);
        QCOMPARE(jp::kMaxPicturePixels, qint64(256) << 20);
    }

    // A 600 dpi letter-size page photo (5,100 by 6,600 pixels, color) goes in at its full size, through the same path Insert Picture uses (readPictureFile, then the publication), and
    // is decoded whole when drawn.
    void aPrintSizePhotoInsertsAtFullSize()
    {
        jp::initCore();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage photo(5100, 6600, QImage::Format_RGB32);
        photo.fill(QColor(40, 90, 160));
        const QString file = dir.filePath(QStringLiteral("photo.png"));
        QVERIFY(photo.save(file));
        QByteArray bytes;
        QString format;
        QSize px;
        QVERIFY(jp::readPictureFile(file, 0, &bytes, &format, &px));
        QCOMPARE(px, QSize(5100, 6600));
        auto doc = jp::Document::blank(QSizeF(612, 792));
        const int leftOut = doc->imagesLeftOut;
        const QString id = doc->addImage(bytes, format);
        QVERIFY(!id.isEmpty());
        QCOMPARE(doc->imagesLeftOut, leftOut);
        QCOMPARE(doc->images[id].pixelSize, QSize(5100, 6600));
        const qint64 refused = jp::pictureRefusalsForTest();
        QCOMPARE(doc->image(id).size(), QSize(5100, 6600));
        QCOMPARE(jp::pictureRefusalsForTest(), refused);
        QCOMPARE(jp::Document::imageDecodesForTest() > 0, true);
    }

    // A publication that holds 200 large pictures keeps their decodes within the budget: room is made before each decode (the pictures used longest ago go), so the decodes held never
    // pass the budget, whatever the pictures come to in all. The numbers are scaled to a small budget (200 pictures of 4 MB each, 800 MB in all, in a 64 MB budget); at the real one
    // (1 GiB) 200 print photos of 135 MB each (27 GB in all) keep 7 or 8 decoded at once, and the peak of the decode being made, 269 MB, is made after room is.
    void twoHundredLargePicturesStayWithinTheCacheBudget()
    {
        jp::initCore();
        auto doc = jp::Document::blank(QSizeF(612, 792));
        doc->imageCacheBudget = qint64(64) << 20;
        QStringList ids;
        for (int i = 0; i < 200; ++i) {
            QImage img(1000, 1000, QImage::Format_RGB32);
            img.fill(QColor::fromRgb(i, (i * 7) % 256, (i * 13) % 256));
            QBuffer out;
            out.open(QIODevice::WriteOnly);
            QVERIFY(img.save(&out, "PNG"));
            const QString id = doc->addImage(out.data(), QStringLiteral("png"));
            QVERIFY(!id.isEmpty());
            ids << id;
        }
        QCOMPARE(ids.size(), 200);
        const qint64 decodes = jp::Document::imageDecodesForTest();
        qint64 most = 0, all = 0;
        for (const QString &id : ids) {
            QVERIFY(!doc->image(id).isNull());
            qint64 held = 0;
            for (auto it = doc->images.cbegin(); it != doc->images.cend(); ++it) held += it->cache.sizeInBytes();
            most = std::max(most, held);
            all += 1000 * 1000 * 4;
        }
        QCOMPARE(jp::Document::imageDecodesForTest(), decodes + 200);
        QCOMPARE(all, qint64(800000000));
        QVERIFY2(most <= doc->imageCacheBudget, qPrintable(QString::number(most)));
        QVERIFY(most >= 8 * 4000000);   // (the cache did keep decodes: it is not empty after each)
    }

    // A publication whose pictures have no size of their own is opened from their headers, with no picture decoded (counted), none kept decoded, and a picture whose header declares
    // more than the limit is left out (its bytes dropped), the rest of the publication opening.
    void openingAPublicationReadsPictureHeadersNotPixels()
    {
        auto source = jp::Document::blank(QSizeF(612, 792));
        const QByteArray good = linkPictureBytes(QSize(48, 32), QColor(30, 160, 60));
        const QString goodId = source->addImage(good, QStringLiteral("png"));
        QVERIFY(!goodId.isEmpty());
        auto pic = std::make_shared<jp::PictureItem>();
        pic->rect = QRectF(40, 40, 96, 64);
        pic->imageId = goodId;
        source->pages[0]->items.push_back(pic);
        const QByteArray saved = jp::publicationBytes(*source, QImage());
        QMap<QString, QByteArray> entries;
        QVERIFY(jp::readZip(saved, entries));
        QJsonObject json = QJsonDocument::fromJson(entries[QStringLiteral("document.json")]).object();
        QJsonArray list = json[QStringLiteral("images")].toArray();
        const QString hugeId = QStringLiteral("hugehuge");
        QVERIFY(!list.isEmpty());
        list = QJsonArray();   // (the pictures are in the package only, with no record of their size)
        json[QStringLiteral("images")] = list;
        entries[QStringLiteral("document.json")] = QJsonDocument(json).toJson(QJsonDocument::Compact);
        entries[QStringLiteral("images/") + hugeId + QStringLiteral(".png")] = headerOnlyPng(60000, 60000);
        jp::ZipWriter z;
        z.add(QStringLiteral("mimetype"), entries.take(QStringLiteral("mimetype")));
        for (auto it = entries.cbegin(); it != entries.cend(); ++it) z.add(it.key(), it.value());
        const qint64 decodes = jp::Document::imageDecodesForTest();
        QString error;
        auto opened = jp::publicationFromBytes(z.finish(), &error);
        QVERIFY2(opened, qPrintable(error));
        QCOMPARE(jp::Document::imageDecodesForTest(), decodes);
        QCOMPARE(opened->images[goodId].pixelSize, QSize(48, 32));
        QVERIFY(opened->images[goodId].cache.isNull());
        QVERIFY(opened->images.contains(hugeId));
        QVERIFY(opened->images[hugeId].bytes.isEmpty());
    }

    // What a picture may take when it is a page of a PDF, or a drawing, is bounded by the kind: a PDF page of ten million points square is drawn 2,400 pixels across at most,
    // and a drawing that asks for a billion pixels is 4,096 across at most (the PDF library and the vector reader do the rest of the reading).
    void pdfPagesAndDrawingsArePlacedWithinBounds()
    {
        auto doc = jp::Document::blank(QSizeF(612, 792));
        const QByteArray pdf = "%PDF-1.4\n1 0 obj << /Type /Catalog /Pages 2 0 R >> endobj\n2 0 obj << /Type /Pages /Kids [3 0 R] /Count 1 >> endobj\n"
                               "3 0 obj << /Type /Page /Parent 2 0 R /MediaBox [0 0 10000000 5000000] >> endobj\ntrailer << /Size 4 /Root 1 0 R >>\n%%EOF\n";
        const QString pdfId = doc->addImage(pdf, QStringLiteral("pdf"));
        if (!pdfId.isEmpty()) {
            const QSize s = doc->images[pdfId].pixelSize;
            QVERIFY(std::max(s.width(), s.height()) <= 2400);
        }
        const QString svgId = doc->addImage("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1000000000\" height=\"500000000\"><rect width=\"10\" height=\"10\"/></svg>", QStringLiteral("svg"));
        QVERIFY(!svgId.isEmpty());
        const QSize s = doc->images[svgId].pixelSize;
        QVERIFY(std::max(s.width(), s.height()) <= jp::kMaxSvgRasterSide);
        QVERIFY(!doc->image(svgId).isNull());
        QVERIFY(std::max(doc->image(svgId).width(), doc->image(svgId).height()) <= jp::kMaxSvgRasterSide);
    }

    // A picture (JPEG) that carries `profile` as its color profile, the way a camera or an editor writes one: in APP2 segments of at most 65,519 bytes.
    static QByteArray jpegWithProfile(const QByteArray &profile)
    {
        QByteArray jpeg;
        QBuffer buf(&jpeg);
        buf.open(QIODevice::WriteOnly);
        QImage img(24, 16, QImage::Format_RGB32);
        img.fill(QColor(200, 30, 30));
        img.save(&buf, "JPG");
        const int chunk = 65519, count = std::max(1, int((profile.size() + chunk - 1) / chunk));
        QByteArray out = jpeg.left(2);
        for (int i = 0; i < count; ++i) {
            const QByteArray part = profile.mid(i * chunk, chunk);
            const int length = 2 + 14 + int(part.size());
            out.append("\xFF\xE2", 2).append(char(length >> 8)).append(char(length & 255)).append("ICC_PROFILE", 11).append('\0').append(char(i + 1)).append(char(count)).append(part);
        }
        return out + jpeg.mid(2);
    }

    // A color profile made hostile in each way a profile can be: sizes and counts that declare absurd numbers, tables that point past the end or into the header, tags that
    // overlap, curves and tables that declare billions of entries, one cut short at many places, and one of 64 MB.
    static QVector<QByteArray> hostileProfiles()
    {
        const QByteArray good = QColorSpace(QColorSpace::SRgb).iccProfile();
        auto be32 = [](QByteArray &b, qsizetype at, quint32 v) {
            if (at < 0 || at + 4 > b.size()) return;
            for (int i = 0; i < 4; ++i) b[at + i] = char((v >> (8 * (3 - i))) & 255);
        };
        auto readBe32 = [](const QByteArray &b, qsizetype at) {
            return at + 4 <= b.size() ? (quint32(uchar(b[at])) << 24) | (quint32(uchar(b[at + 1])) << 16) | (quint32(uchar(b[at + 2])) << 8) | uchar(b[at + 3]) : 0u;
        };
        QVector<QByteArray> out{good};
        QByteArray p = good;
        be32(p, 0, 0xFFFFFFFFu);
        out << p;
        p = good;
        be32(p, 0, 0);
        out << p;
        p = good;
        be32(p, 128, 0xFFFFFFFFu);   // the number of tags
        out << p;
        p = good;
        be32(p, 128, 0x7FFFFFFFu);
        out << p;
        const quint32 tags = std::min<quint32>(readBe32(good, 128), 64);
        for (quint32 t = 0; t < tags; ++t) {
            const qsizetype entry = 132 + 12 * qsizetype(t);
            const quint32 at = readBe32(good, entry + 4);
            for (const auto &edit : std::vector<std::pair<qsizetype, quint32>>{{4, 0xFFFFFFF0u}, {4, 0}, {4, 0x7FFFFFFFu}, {8, 0xFFFFFFFFu}, {8, 0}, {8, 0x7FFFFFFFu}}) {
                p = good;
                be32(p, entry + edit.first, edit.second);
                out << p;
            }
            p = good;   // two tags in the same place, as large as the whole profile
            be32(p, entry + 4, 0);
            be32(p, entry + 8, quint32(good.size()));
            out << p;
            // The count a curve, a parametric curve, or a table starts with.
            const QByteArray type = good.mid(at, 4);
            if (type == "curv" || type == "para" || type == "mft1" || type == "mft2" || type == "mAB " || type == "mBA " || type == "XYZ ") {
                for (quint32 v : {0xFFFFFFFFu, 0x40000000u, 0x00FFFFFFu, 0x00010000u}) {
                    for (qsizetype where : {8, 12, 16, 20}) {
                        p = good;
                        be32(p, at + where, v);
                        out << p;
                    }
                }
            }
        }
        for (qsizetype cut : {0, 3, 4, 100, 127, 128, 131, 132, 140, 200, int(good.size() / 2), int(good.size() - 1)}) out << good.left(cut);
        p = good;   // a profile of 64 MB: a valid beginning, and the rest zeros
        p.resize(qsizetype(64) << 20);
        be32(p, 0, quint32(p.size()));
        out << p;
        return out;
    }

#ifdef Q_OS_LINUX
    // The most memory this process has held, in kilobytes (VmHWM).
    static qint64 peakMemoryKb()
    {
        QFile f(QStringLiteral("/proc/self/status"));
        if (!f.open(QIODevice::ReadOnly)) return 0;
        for (const QByteArray &line : f.readAll().split('\n'))
            if (line.startsWith("VmHWM:")) return line.mid(6).trimmed().split(' ').value(0).toLongLong();
        return 0;
    }
#endif

    // A color profile that is huge, cut short, contradicts its own tag table, or declares absurd table sizes is refused or ignored, and the picture that carries it is still
    // shown: every profile of hostileProfiles(), alone and in a JPEG added to a publication. The bytes the guard let through are counted (a few hundred bytes a picture), and on Linux
    // the memory the profiles took is measured in a process of its own (this program, run for this one test): a process's high-water mark only grows, so in this one an earlier
    // test that peaked higher would hide what the profiles took.
    void hostileColorProfilesAreIgnoredAndThePictureStillShows()
    {
        jp::initCore();
        const QVector<QByteArray> profiles = hostileProfiles();
        QVERIFY(profiles.size() > 100);
#ifdef Q_OS_LINUX
        if (!qEnvironmentVariableIsSet("JP_PROFILE_CHILD")) {
            QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
            env.insert(QStringLiteral("JP_PROFILE_CHILD"), QStringLiteral("1"));
            QProcess run;
            run.setProcessEnvironment(env);
            run.start(QCoreApplication::applicationFilePath(), {QStringLiteral("hostileColorProfilesAreIgnoredAndThePictureStillShows")});
            QVERIFY(run.waitForFinished(600000));
            const QByteArray out = run.readAllStandardOutput();
            QVERIFY2(run.exitStatus() == QProcess::NormalExit && run.exitCode() == 0, out.right(2000).constData());
            const int at = out.indexOf("PROFILE_GROWTH_KB=");
            QVERIFY2(at >= 0, out.right(2000).constData());
            const qint64 growth = out.mid(at + 18).split('\n').value(0).trimmed().toLongLong();
            if (JP_MEMORY_CHECKED)
                qInfo("The memory bound is not checked in the memory-checker build.");
            else
                QVERIFY2(growth < 1024 * 1024, qPrintable(QStringLiteral("hostile color profiles took %1 KB").arg(growth)));
            return;
        }
        const qint64 before = peakMemoryKb();
#endif
        const qint64 decoded = jp::pictureDecodedBytesForTest();
        int shown = 0;
        for (int i = 0; i < profiles.size(); ++i) {
            const QColorSpace alone = QColorSpace::fromIccProfile(profiles[i]);
            Q_UNUSED(alone);
            auto doc = jp::Document::blank(QSizeF(612, 792));
            const QString id = doc->addImage(jpegWithProfile(profiles[i]), QStringLiteral("jpg"));
            QVERIFY2(!id.isEmpty(), qPrintable(QStringLiteral("profile %1: the picture was left out").arg(i)));
            QVERIFY2(!doc->image(id).isNull(), qPrintable(QStringLiteral("profile %1: the picture is not shown").arg(i)));
            ++shown;
        }
        QCOMPARE(shown, int(profiles.size()));
        // Each picture is 24 by 16 pixels: a decode the guard let through is at most 8 bytes a pixel, and there is one per profile.
        QVERIFY(jp::pictureDecodedBytesForTest() - decoded >= qint64(profiles.size()) * 24 * 16);
        QVERIFY(jp::pictureDecodedBytesForTest() - decoded <= qint64(profiles.size()) * 24 * 16 * 8);
#ifdef Q_OS_LINUX
        printf("PROFILE_GROWTH_KB=%lld\n", static_cast<long long>(peakMemoryKb() - before));
        fflush(stdout);
#endif
    }

    // A .jpub with its image entries changed by `edit` (a crafted file).
    static QByteArray rewriteImageEntries(const QByteArray &jpub, const std::function<void(QJsonArray &)> &edit)
    {
        QMap<QString, QByteArray> entries;
        if (!jp::readZip(jpub, entries)) return QByteArray();
        QJsonObject json = QJsonDocument::fromJson(entries["document.json"]).object();
        QJsonArray images = json["images"].toArray();
        edit(images);
        json["images"] = images;
        entries["document.json"] = QJsonDocument(json).toJson(QJsonDocument::Compact);
        jp::ZipWriter z;
        z.add(QStringLiteral("mimetype"), entries.take(QStringLiteral("mimetype")));
        for (auto it = entries.cbegin(); it != entries.cend(); ++it) z.add(it.key(), it.value());
        return z.finish();
    }

    // A picture as file bytes: the left half `color`, the right half the opposite.
    static QByteArray linkPictureBytes(const QSize &size, const QColor &color)
    {
        QTemporaryDir tmp;
        const QString path = linkPicture(tmp.filePath(QStringLiteral("p.png")), size, color);
        return linkFileBytes(path);
    }

    static void linkWrite(const QString &path, const QByteArray &bytes, qint64 msecs)
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QVERIFY(f.write(bytes) == bytes.size());
        QVERIFY(f.flush());   // closing the file later must not touch its date again
        QVERIFY(f.setFileTime(QDateTime::fromMSecsSinceEpoch(msecs), QFileDevice::FileModificationTime));
    }

    // A linked picture is Modified when the file's contents differ, not when
    // its size and date do: two different files can share both (written in
    // one clock tick), and a file saved again unchanged differs in neither
    // way that matters.
    void linkedPictureModifiedByContent()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QByteArray red = linkPictureBytes(QSize(100, 80), QColor(200, 30, 30));
        QByteArray blue = linkPictureBytes(QSize(100, 80), QColor(30, 30, 200));
        // Zeros after the picture's end change nothing in it: the two files get one size.
        const qsizetype size = std::max(red.size(), blue.size());
        red.append(QByteArray(size - red.size(), '\0'));
        blue.append(QByteArray(size - blue.size(), '\0'));
        QVERIFY(red != blue && red.size() == blue.size());
        const qint64 then = 1700000000000;
        const QString file = dir.filePath(QStringLiteral("photo.png"));
        linkWrite(file, red, then);

        auto doc = jp::Document::blank(QSizeF(612, 792));
        auto item = std::make_shared<jp::PictureItem>();
        item->rect = QRectF(100, 100, 200, 160);
        item->imgRect = QRectF(0, 0, 200, 160);
        item->imageId = doc->addLinkedImage(red, QStringLiteral("png"), file, false);
        const QString id = item->imageId;
        doc->pages[0]->items.push_back(item);
        QCOMPARE(doc->images[id].fileHash, QCryptographicHash::hash(red, QCryptographicHash::Sha1).toHex());
        QString err;
        const QString path = dir.filePath(QStringLiteral("book.jpub"));
        QVERIFY(jp::savePublication(*doc, path, QImage(), &err));
        QMap<QString, QByteArray> entries;
        QVERIFY(jp::readZip(linkFileBytes(path), entries));
        QCOMPARE(QJsonDocument::fromJson(entries["document.json"]).object()["images"].toArray()[0].toObject()["fileHash"].toString().toLatin1(),
                 QCryptographicHash::hash(red, QCryptographicHash::Sha1).toHex());

        auto same = jp::loadPublication(path, &err);
        QVERIFY2(same, qPrintable(err));
        QCOMPARE(same->linkStatus(id), jp::LinkStatus::Linked);

        // Another picture, the same size, the same date.
        linkWrite(file, blue, then);
        QCOMPARE(QFileInfo(file).size(), qint64(size));
        auto other = jp::loadPublication(path, &err);
        QVERIFY2(other, qPrintable(err));
        QCOMPARE(other->linkStatus(id), jp::LinkStatus::Modified);
        QCOMPARE(other->images[id].bytes, blue);   // drawn from the file until updated
        const jp::PictureItem *shown = linkFirstPicture(other.get());
        const QImage page = linkRender(other.get());
        const QPoint left = (shown->rect.topLeft() + QPointF(shown->rect.width() * 0.25, shown->rect.height() * 0.5)).toPoint();
        QVERIFY(linkColorsClose(QColor(page.pixel(left)), QColor(30, 30, 200)));

        // The same picture, saved again a minute later: still the one that was linked.
        linkWrite(file, red, then + 60000);
        auto touched = jp::loadPublication(path, &err);
        QVERIFY2(touched, qPrintable(err));
        QCOMPARE(touched->linkStatus(id), jp::LinkStatus::Linked);

        // A file from before links had a hash has only the size and date to go by.
        const QByteArray old = rewriteImageEntries(linkFileBytes(path), [](QJsonArray &images) {
            QJsonObject io = images[0].toObject();
            io.remove(QStringLiteral("fileHash"));
            images[0] = io;
        });
        QVERIFY(!old.isEmpty());
        linkWrite(file, blue, then);
        auto before = jp::publicationFromBytes(old, &err, dir.path());
        QVERIFY2(before, qPrintable(err));
        QCOMPARE(before->linkStatus(id), jp::LinkStatus::Linked);   // the same size and date: no way to tell
        linkWrite(file, blue + QByteArray(10, '\0'), then);
        auto longer = jp::publicationFromBytes(old, &err, dir.path());
        QVERIFY2(longer, qPrintable(err));
        QCOMPARE(longer->linkStatus(id), jp::LinkStatus::Modified);

        // Update Link keeps the hash of what it read.
        jp::MainWindow w;
        w.editor()->setDocument(std::move(other), path);
        const QString picId = linkFirstPicture(w.editor()->doc())->id;
        linkWrite(file, blue, then);
        QVERIFY(w.editor()->updateLink(picId));
        const jp::ImageData &updated = w.editor()->doc()->images[linkFirstPicture(w.editor()->doc())->imageId];
        QCOMPARE(updated.fileHash, QCryptographicHash::hash(blue, QCryptographicHash::Sha1).toHex());
    }

    // A publication that arrives from someone else must not make JeffPub
    // reach for files of the computer it opens on. A link to a file in the
    // publication's own folder or below is followed when it opens; any other
    // (elsewhere, up a `..`, over a symbolic link, a network or device path)
    // is not touched at all, not even to ask if it is there: the page shows
    // the stored copy or preview, and the status is Not updated.
    void linksOutsideTheFolderAreNotFollowed()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QDir root(dir.path());
        QVERIFY(root.mkpath(QStringLiteral("pub/sub")) && root.mkpath(QStringLiteral("pub2")) && root.mkpath(QStringLiteral("outside")));
        const QString pub = root.filePath(QStringLiteral("pub"));
        const QSize big(1000, 800);
        const QString inside = linkPicture(pub + QStringLiteral("/sub/inside.png"), big, QColor(200, 30, 30));
        const QString secret = linkPicture(root.filePath(QStringLiteral("outside/secret.png")), big, QColor(30, 30, 200));
        const QString sibling = linkPicture(root.filePath(QStringLiteral("pub2/near.png")), big, QColor(30, 200, 30));   // "pub" is the start of "pub2"
        auto doc = jp::Document::blank(QSizeF(612, 792));
        int row = 0;
        auto link = [&](const QString &file) {
            auto item = std::make_shared<jp::PictureItem>();
            item->rect = QRectF(50, 50 + 100 * row++, 100, 80);
            item->imgRect = QRectF(0, 0, 100, 80);
            item->imageId = doc->addLinkedImage(linkFileBytes(file), QStringLiteral("png"), file, false);
            doc->pages[0]->items.push_back(item);
            return item->imageId;
        };
        const QString idInside = link(inside), idSecret = link(secret), idSibling = link(sibling);
        QString err;
        const QString path = pub + QStringLiteral("/book.jpub");
        QVERIFY(jp::savePublication(*doc, path, QImage(), &err));
        const QByteArray saved = linkFileBytes(path);

        // Each file changes after the link was made, so that a file that is read shows.
        for (const QString &f : {inside, secret, sibling}) linkPicture(f, big, QColor(250, 250, 10));
        auto isStored = [&](const jp::Document &d, const QString &id) {   // the preview, not the file
            return d.images[id].bytes != linkFileBytes(inside) && d.images[id].bytes != linkFileBytes(secret) && d.images[id].bytes != linkFileBytes(sibling) &&
                   std::max(d.image(id).width(), d.image(id).height()) == 512;
        };
        auto loaded = jp::publicationFromBytes(saved, &err, pub);
        QVERIFY2(loaded, qPrintable(err));
        QCOMPARE(loaded->linkStatus(idInside), jp::LinkStatus::Modified);   // in the folder: read, and found changed
        QCOMPARE(loaded->images[idInside].bytes, linkFileBytes(inside));
        QCOMPARE(loaded->linkStatus(idSecret), jp::LinkStatus::NotUpdated);
        QVERIFY(isStored(*loaded, idSecret));
        QCOMPARE(loaded->linkStatus(idSibling), jp::LinkStatus::NotUpdated);
        QVERIFY(isStored(*loaded, idSibling));
        QCOMPARE(loaded->imageSize(idSecret), big);   // the file's size is still known
        // The page shows the preview of the outside picture (the second): its left half is blue, not the yellow of the file.
        const QImage page = linkRender(loaded.get());
        QVERIFY(linkColorsClose(QColor(page.pixel(75, 190)), QColor(30, 30, 200)));

        // Without a folder to be in (a publication from a message, say), no link is followed.
        auto nowhere = jp::publicationFromBytes(saved, &err);
        QVERIFY2(nowhere, qPrintable(err));
        QCOMPARE(nowhere->linkStatus(idInside), jp::LinkStatus::NotUpdated);
        QVERIFY(isStored(*nowhere, idInside));

        // Paths a file can name that reach other computers and devices, and
        // `..`, absolute, and bad relative ones. None of them is there, and
        // none is looked for: Not updated, never Missing.
        const QStringList sources{QStringLiteral("\\\\server\\share\\x.png"), QStringLiteral("//server/share/x.png"), QStringLiteral("\\\\?\\C:\\x.png"),
                                  QStringLiteral("\\\\?\\UNC\\server\\share\\x.png"), QStringLiteral("\\\\.\\pipe\\x"), QStringLiteral("\\\\.\\C:"),
                                  pub + QStringLiteral("/../outside/secret.png"), pub + QStringLiteral("/sub/../../outside/nothing.png"),
                                  QStringLiteral("pictures/x.png"), QStringLiteral("/nonexistent-folder/x.png"), QStringLiteral("/dev/zero"),
                                  QStringLiteral("/proc/self/pagemap"), QString()};
        for (const QString &source : sources) {
            const QByteArray crafted = rewriteImageEntries(saved, [&](QJsonArray &images) {
                for (int i = 0; i < images.size(); ++i) {
                    QJsonObject io = images[i].toObject();
                    if (io["id"].toString() != idSecret) continue;
                    io["source"] = source;
                    io.remove(QStringLiteral("relative"));
                    images[i] = io;
                }
            });
            auto d = jp::publicationFromBytes(crafted, &err, pub);
            QVERIFY2(d, qPrintable(err));
            QVERIFY2(d->linkStatus(idSecret) == jp::LinkStatus::NotUpdated, qPrintable(source));
            QVERIFY2(isStored(*d, idSecret), qPrintable(source));
        }
        // A `relative` that leaves the folder, or is absolute, is not followed either.
        for (const QString &relative : {QStringLiteral("../outside/secret.png"), root.filePath(QStringLiteral("outside/secret.png")), QStringLiteral("\\\\server\\share\\x.png"),
                                        QStringLiteral("//server/share/x.png"), QStringLiteral("sub/../../outside/secret.png"), QStringLiteral("C:\\x.png")}) {
            const QByteArray crafted = rewriteImageEntries(saved, [&](QJsonArray &images) {
                for (int i = 0; i < images.size(); ++i) {
                    QJsonObject io = images[i].toObject();
                    if (io["id"].toString() != idSecret) continue;
                    io["source"] = QString();
                    io["relative"] = relative;
                    images[i] = io;
                }
            });
            auto d = jp::publicationFromBytes(crafted, &err, pub);
            QVERIFY2(d, qPrintable(err));
            QVERIFY2(d->linkStatus(idSecret) == jp::LinkStatus::NotUpdated, qPrintable(relative));
            QVERIFY2(isStored(*d, idSecret), qPrintable(relative));
        }
        // A relative path inside the folder still finds the file when the full path is stale.
        const QByteArray moved = rewriteImageEntries(saved, [&](QJsonArray &images) {
            for (int i = 0; i < images.size(); ++i) {
                QJsonObject io = images[i].toObject();
                if (io["id"].toString() != idInside) continue;
                io["source"] = QStringLiteral("/somewhere/else/inside.png");
                io["relative"] = QStringLiteral("sub/inside.png");
                images[i] = io;
            }
        });
        auto found = jp::publicationFromBytes(moved, &err, pub);
        QVERIFY2(found, qPrintable(err));
        QCOMPARE(found->images[idInside].sourcePath, QFileInfo(inside).absoluteFilePath());
        QCOMPARE(found->linkStatus(idInside), jp::LinkStatus::Modified);
        // A `..` that comes back down stays inside.
        const QByteArray round = rewriteImageEntries(saved, [&](QJsonArray &images) {
            for (int i = 0; i < images.size(); ++i) {
                QJsonObject io = images[i].toObject();
                if (io["id"].toString() != idInside) continue;
                io["source"] = pub + QStringLiteral("/sub/../sub/inside.png");
                io.remove(QStringLiteral("relative"));
                images[i] = io;
            }
        });
        auto roundDown = jp::publicationFromBytes(round, &err, pub);
        QVERIFY2(roundDown, qPrintable(err));
        QCOMPARE(roundDown->linkStatus(idInside), jp::LinkStatus::Modified);
        QCOMPARE(roundDown->images[idInside].bytes, linkFileBytes(inside));

#ifndef Q_OS_WIN
        // A symbolic link in the folder that leads out of it is outside; one that stays in is not.
        QVERIFY(QFile::link(secret, pub + QStringLiteral("/escape.png")));
        QVERIFY(QFile::link(root.filePath(QStringLiteral("outside")), pub + QStringLiteral("/escapedir")));
        QVERIFY(QFile::link(inside, pub + QStringLiteral("/alias.png")));
        QVERIFY(QFile::link(pub + QStringLiteral("/sub"), pub + QStringLiteral("/aliasdir")));
        struct Case { QString source; jp::LinkStatus status; };
        for (const Case &c : {Case{pub + QStringLiteral("/escape.png"), jp::LinkStatus::NotUpdated}, Case{pub + QStringLiteral("/escapedir/secret.png"), jp::LinkStatus::NotUpdated},
                              Case{pub + QStringLiteral("/alias.png"), jp::LinkStatus::Modified}, Case{pub + QStringLiteral("/aliasdir/inside.png"), jp::LinkStatus::Modified}}) {
            const QByteArray crafted = rewriteImageEntries(saved, [&](QJsonArray &images) {
                for (int i = 0; i < images.size(); ++i) {
                    QJsonObject io = images[i].toObject();
                    if (io["id"].toString() != idSecret) continue;
                    io["source"] = c.source;
                    io.remove(QStringLiteral("relative"));
                    images[i] = io;
                }
            });
            auto d = jp::publicationFromBytes(crafted, &err, pub);
            QVERIFY2(d, qPrintable(err));
            QVERIFY2(d->linkStatus(idSecret) == c.status, qPrintable(c.source));
            QCOMPARE(d->images[idSecret].bytes == linkFileBytes(inside), c.status == jp::LinkStatus::Modified);
            QVERIFY2(c.status == jp::LinkStatus::Modified || isStored(*d, idSecret), qPrintable(c.source));
        }
#endif
    }

    // The one way to follow a link to a file outside the folder is Update
    // Link (or Change Link) on that picture in the Graphics Manager; it holds
    // for the session, and saving keeps the path as it was.
    void outsideLinkIsFollowedByUpdateLinkOnly()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QDir root(dir.path());
        QVERIFY(root.mkpath(QStringLiteral("pub")) && root.mkpath(QStringLiteral("outside")));
        const QString one = linkPicture(root.filePath(QStringLiteral("outside/one.png")), QSize(800, 600), QColor(200, 30, 30));
        const QString two = linkPicture(root.filePath(QStringLiteral("outside/two.png")), QSize(800, 600), QColor(30, 200, 30));
        const QString other = linkPicture(root.filePath(QStringLiteral("outside/other.png")), QSize(400, 400), QColor(30, 30, 200));
        auto doc = jp::Document::blank(QSizeF(612, 792));
        QStringList imageIds, pictureIds;
        for (const QString &file : {one, two}) {
            auto item = std::make_shared<jp::PictureItem>();
            item->rect = QRectF(50, 50 + 200 * imageIds.size(), 160, 120);
            item->imgRect = QRectF(0, 0, 160, 120);
            item->imageId = doc->addLinkedImage(linkFileBytes(file), QStringLiteral("png"), file, false);
            imageIds << item->imageId;
            pictureIds << item->id;
            doc->pages[0]->items.push_back(item);
        }
        QString err;
        const QString path = root.filePath(QStringLiteral("pub/book.jpub"));
        QVERIFY(jp::savePublication(*doc, path, QImage(), &err));
        const QByteArray fileOne = linkFileBytes(one);
        linkPicture(one, QSize(800, 600), QColor(250, 250, 10));   // changed since
        linkPicture(two, QSize(800, 600), QColor(250, 250, 10));

        auto loaded = jp::loadPublication(path, &err);
        QVERIFY2(loaded, qPrintable(err));
        QCOMPARE(loaded->linkStatus(imageIds[0]), jp::LinkStatus::NotUpdated);
        QCOMPARE(loaded->linkStatus(imageIds[1]), jp::LinkStatus::NotUpdated);
        jp::MainWindow w;
        w.show();
        w.editor()->setDocument(std::move(loaded), path);
        jp::Document *d = w.editor()->doc();
        w.editor()->select(pictureIds[0]);
        w.showTaskPane(QStringLiteral("graphics"));
        w.refreshUi();
        QListWidget *list = nullptr;
        for (auto *l : w.findChildren<QListWidget *>())
            if (l->accessibleName() == QLatin1String("Pictures")) list = l;
        QVERIFY(list);
        QCOMPARE(list->count(), 2);
        for (int i = 0; i < 2; ++i) QVERIFY2(list->item(i)->text().contains(QStringLiteral("Not updated")), qPrintable(list->item(i)->text()));
        list->setCurrentRow(0);
        QString details;
        for (auto *l : w.findChildren<QLabel *>())
            if (l->text().startsWith(QLatin1String("Status:"))) details = l->text();
        QVERIFY2(details.contains(QStringLiteral("Not updated")) && details.contains(QStringLiteral("outside the publication's folder")), qPrintable(details));

        QPushButton *update = nullptr;
        for (auto *b : w.findChildren<QPushButton *>())
            if (b->text() == QLatin1String("Update Link")) update = b;
        QVERIFY(update && update->isEnabled());
        update->click();
        w.refreshUi();
        jp::PictureItem *first = dynamic_cast<jp::PictureItem *>(d->item(pictureIds[0]));
        jp::PictureItem *second = dynamic_cast<jp::PictureItem *>(d->item(pictureIds[1]));
        QVERIFY(first && second);
        QCOMPARE(d->linkStatus(first->imageId), jp::LinkStatus::Linked);
        QCOMPARE(d->images[first->imageId].bytes, linkFileBytes(one));
        QVERIFY(d->images[first->imageId].bytes != fileOne);
        QCOMPARE(d->linkStatus(second->imageId), jp::LinkStatus::NotUpdated);   // not followed with it
        QVERIFY(d->images[second->imageId].bytes != linkFileBytes(two));

        // Saved, the link is the one it was; opened again, it is outside again.
        QVERIFY(w.saveTo(path));
        QMap<QString, QByteArray> entries;
        QVERIFY(jp::readZip(linkFileBytes(path), entries));
        QJsonObject io;
        for (const auto &v : QJsonDocument::fromJson(entries["document.json"]).object()["images"].toArray())
            if (v.toObject()["source"].toString() == QFileInfo(one).absoluteFilePath()) io = v.toObject();
        QVERIFY(!io.isEmpty());
        QCOMPARE(io["relative"].toString(), QStringLiteral("../outside/one.png"));
        auto again = jp::loadPublication(path, &err);
        QVERIFY2(again, qPrintable(err));
        QCOMPARE(again->linkStatus(first->imageId), jp::LinkStatus::NotUpdated);

        w.editor()->undo();   // Update Link can be undone
        QCOMPARE(d->linkStatus(dynamic_cast<jp::PictureItem *>(d->item(pictureIds[0]))->imageId), jp::LinkStatus::NotUpdated);

        // Change Link points the other picture at a file, and follows it.
        QVERIFY(w.editor()->changeLink(pictureIds[1], other));
        const QString changed = dynamic_cast<jp::PictureItem *>(d->item(pictureIds[1]))->imageId;
        QCOMPARE(d->linkStatus(changed), jp::LinkStatus::Linked);
        QCOMPARE(d->image(changed).size(), QSize(400, 400));
    }

    // The mail merge's picture files follow the same rule: those in the
    // publication's folder (or below) show, others are not looked for. A file
    // that is not there is not asked after at every repaint.
    void mergePicturesStayInTheFolder()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QDir root(dir.path());
        QVERIFY(root.mkpath(QStringLiteral("pub/faces")) && root.mkpath(QStringLiteral("outside")));
        linkPicture(root.filePath(QStringLiteral("pub/faces/in.png")), QSize(200, 160), QColor(200, 30, 30));
        linkPicture(root.filePath(QStringLiteral("outside/out.png")), QSize(200, 160), QColor(30, 30, 200));
        auto doc = jp::Document::blank(QSizeF(612, 792));
        auto frame = std::make_shared<jp::PictureItem>();
        frame->rect = QRectF(100, 100, 200, 160);
        frame->imgRect = QRectF(0, 0, 200, 160);
        frame->name = QStringLiteral("merge:Photo");
        doc->pages[0]->items.push_back(frame);
        doc->merge.path = root.filePath(QStringLiteral("pub/list.csv"));
        doc->merge.fields = {QStringLiteral("Photo")};
        doc->merge.rows = {{QStringLiteral("faces/in.png")}, {QStringLiteral("../outside/out.png")}, {root.filePath(QStringLiteral("outside/out.png"))},
                           {QStringLiteral("\\\\server\\share\\x.png")}, {QStringLiteral("later.png")}};
        doc->merge.include = {true, true, true, true, true};
        auto shows = [&](jp::Document *d, int record) {
            jp::LayoutCache cache;
            jp::PaintContext ctx;
            ctx.doc = d;
            ctx.cache = &cache;
            ctx.opt.output = true;
            ctx.opt.mergeRecord = record;
            const QImage page = jp::Renderer::renderToImage(ctx, 0, 1.0);
            return QColor(page.pixel(150, 180));   // the left half of the frame
        };
        // A publication made in this session has no folder it must keep to.
        QVERIFY(linkColorsClose(shows(doc.get(), 0), QColor(200, 30, 30)));
        QVERIFY(linkColorsClose(shows(doc.get(), 1), QColor(30, 30, 200)));

        QString err;
        const QString path = root.filePath(QStringLiteral("pub/book.jpub"));
        QVERIFY(jp::savePublication(*doc, path, QImage(), &err));
        auto loaded = jp::loadPublication(path, &err);
        QVERIFY2(loaded, qPrintable(err));
        QVERIFY(linkColorsClose(shows(loaded.get(), 0), QColor(200, 30, 30)));
        for (int record : {1, 2, 3}) QVERIFY2(linkColorsClose(shows(loaded.get(), record), QColor(255, 255, 255)), qPrintable(QString::number(record)));

        // A picture that is not there yet: not there at the next repaint either, though it has come.
        QVERIFY(linkColorsClose(shows(loaded.get(), 4), QColor(255, 255, 255)));
        linkPicture(root.filePath(QStringLiteral("pub/later.png")), QSize(200, 160), QColor(30, 200, 30));
        QVERIFY(linkColorsClose(shows(loaded.get(), 4), QColor(255, 255, 255)));
    }

    // What a mail merge picture frame shows for a record, at the frame's left half.
    static QColor mergeShows(jp::Document *d, int record)
    {
        jp::LayoutCache cache;
        jp::PaintContext ctx;
        ctx.doc = d;
        ctx.cache = &cache;
        ctx.opt.output = true;
        ctx.opt.mergeRecord = record;
        return QColor(jp::Renderer::renderToImage(ctx, 0, 1.0).pixel(150, 180));
    }

    // Merge pictures outside the publication's folder wait for the user: a
    // publication that is opened again shows none of them until the recipient
    // list is chosen again (Use an Existing List, Select from Contacts), and
    // then those in the list's folder and below, for that session only. What
    // the user chose is never saved, and a file cannot say it.
    void mergePicturesFollowTheListChosenThisSession()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QDir root(dir.path());
        QVERIFY(root.mkpath(QStringLiteral("pub")) && root.mkpath(QStringLiteral("lists/faces")) && root.mkpath(QStringLiteral("elsewhere")));
        linkPicture(root.filePath(QStringLiteral("lists/faces/ann.png")), QSize(200, 160), QColor(200, 30, 30));
        linkPicture(root.filePath(QStringLiteral("elsewhere/bob.png")), QSize(200, 160), QColor(30, 30, 200));
        const QString list = root.filePath(QStringLiteral("lists/people.csv"));
        {
            QFile f(list);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("Name,Photo\nAnn,faces/ann.png\nBob,../../elsewhere/bob.png\n");
        }
        auto doc = jp::Document::blank(QSizeF(612, 792));
        auto frame = std::make_shared<jp::PictureItem>();
        frame->rect = QRectF(100, 100, 200, 160);
        frame->imgRect = QRectF(0, 0, 200, 160);
        frame->name = QStringLiteral("merge:Photo");
        doc->pages[0]->items.push_back(frame);
        QString err;
        QVERIFY2(jp::loadMergeSource(list, &doc->merge, &err), qPrintable(err));
        QVERIFY(linkColorsClose(mergeShows(doc.get(), 0), QColor(200, 30, 30)));   // made in this session: shows
        const QString path = root.filePath(QStringLiteral("pub/book.jpub"));
        QVERIFY(jp::savePublication(*doc, path, QImage(), &err));

        auto loaded = jp::loadPublication(path, &err);
        QVERIFY2(loaded, qPrintable(err));
        QCOMPARE(loaded->merge.rows.size(), 2);
        QVERIFY(loaded->allowedFolders.isEmpty());
        QVERIFY(linkColorsClose(mergeShows(loaded.get(), 0), QColor(255, 255, 255)));
        QVERIFY(linkColorsClose(mergeShows(loaded.get(), 1), QColor(255, 255, 255)));

        // A file that says which folders to allow doesn't get them.
        QMap<QString, QByteArray> entries;
        QVERIFY(jp::readZip(linkFileBytes(path), entries));
        QJsonObject json = QJsonDocument::fromJson(entries["document.json"]).object();
        json["allowedFolders"] = QJsonArray{root.filePath(QStringLiteral("lists")), root.path(), QStringLiteral("/")};
        json["merge"] = [&] { QJsonObject m = json["merge"].toObject(); m["allowedFolders"] = QJsonArray{root.path()}; return m; }();
        entries["document.json"] = QJsonDocument(json).toJson(QJsonDocument::Compact);
        jp::ZipWriter crafted;
        crafted.add(QStringLiteral("mimetype"), entries.take(QStringLiteral("mimetype")));
        for (auto it = entries.cbegin(); it != entries.cend(); ++it) crafted.add(it.key(), it.value());
        auto sneaky = jp::publicationFromBytes(crafted.finish(), &err, root.filePath(QStringLiteral("pub")));
        QVERIFY2(sneaky, qPrintable(err));
        QVERIFY(sneaky->allowedFolders.isEmpty());
        QVERIFY(linkColorsClose(mergeShows(sneaky.get(), 0), QColor(255, 255, 255)));

        // Opened in a window, still nothing; the list chosen again brings its folder's pictures.
        jp::MainWindow w;
        w.editor()->setDocument(std::move(loaded), path);
        QVERIFY(linkColorsClose(mergeShows(w.editor()->doc(), 0), QColor(255, 255, 255)));
        jp::MergeSource again;
        QVERIFY2(jp::loadMergeSource(list, &again, &err), qPrintable(err));
        w.editor()->selectRecipients(again);
        jp::Document *d = w.editor()->doc();
        QCOMPARE(d->allowedFolders, QStringList{QFileInfo(list).absolutePath()});
        QVERIFY(linkColorsClose(mergeShows(d, 0), QColor(200, 30, 30)));
        QVERIFY(linkColorsClose(mergeShows(d, 1), QColor(255, 255, 255)));   // outside the list's folder too
        w.editor()->undo();   // the list goes back, the folder stays allowed for the session
        QVERIFY(linkColorsClose(mergeShows(d, 0), QColor(200, 30, 30)));

        // Saved, nothing of it is in the file; opened again, it is asked again.
        QVERIFY(w.saveTo(path));
        QMap<QString, QByteArray> saved;
        QVERIFY(jp::readZip(linkFileBytes(path), saved));
        QVERIFY(!saved["document.json"].contains("allowed"));
        QVERIFY(!saved["document.json"].contains(QFileInfo(list).absolutePath().toUtf8() + "\"]"));
        auto reopened = jp::loadPublication(path, &err);
        QVERIFY2(reopened, qPrintable(err));
        QVERIFY(reopened->allowedFolders.isEmpty());
        QVERIFY(linkColorsClose(mergeShows(reopened.get(), 0), QColor(255, 255, 255)));
        // A copy made in memory (Merge to a new publication) keeps what this session allowed.
        auto copy = jp::mergeToNewPublication(*d);
        QVERIFY(copy);
        QCOMPARE(copy->allowedFolders, d->allowedFolders);
    }

    // A recovered copy is opened as if in the folder of the file it was made
    // from: linked pictures in that folder load as usual; the others do not.
    void recoveredPublicationFollowsLinksInItsOriginalFolder()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QDir root(dir.path());
        QVERIFY(root.mkpath(QStringLiteral("pub/sub")) && root.mkpath(QStringLiteral("outside")));
        jp::recovery::setRoot(root.filePath(QStringLiteral("Recovery")));
        const QSize size(900, 700);
        const QString inside = linkPicture(root.filePath(QStringLiteral("pub/sub/in.png")), size, QColor(200, 30, 30));
        const QString outside = linkPicture(root.filePath(QStringLiteral("outside/out.png")), size, QColor(30, 30, 200));
        auto doc = jp::Document::blank(QSizeF(612, 792));
        QStringList ids;
        for (const QString &file : {inside, outside}) {
            auto item = std::make_shared<jp::PictureItem>();
            item->rect = QRectF(50, 50 + 200 * ids.size(), 160, 120);
            item->imgRect = QRectF(0, 0, 160, 120);
            item->imageId = doc->addLinkedImage(linkFileBytes(file), QStringLiteral("png"), file, false);
            ids << item->imageId;
            doc->pages[0]->items.push_back(item);
        }
        const QString original = root.filePath(QStringLiteral("pub/book.jpub"));
        const QString lost = root.filePath(QStringLiteral("Recovery/lost"));
        QVERIFY(root.mkpath(QStringLiteral("Recovery/lost")));
        const QString copy = lost + QStringLiteral("/Book 0123abcd.jpub");
        QVERIFY(jp::saveRecoveryCopy(*doc, copy, original, QStringLiteral("Book")));
        for (const QString &f : {inside, outside}) linkPicture(f, size, QColor(250, 250, 10));   // changed since: what is read shows

        // The copy keeps the links relative to the original folder, as the file does
        // (opening it discards the copy, so it is read first).
        QMap<QString, QByteArray> entries;
        QVERIFY(jp::readZip(linkFileBytes(copy), entries));
        QString relative;
        for (const auto &v : QJsonDocument::fromJson(entries["document.json"]).object()["images"].toArray())
            if (v.toObject()["id"].toString() == ids[0]) relative = v.toObject()["relative"].toString();
        QCOMPARE(relative, QStringLiteral("sub/in.png"));

        jp::MainWindow w;
        const jp::recovery::Recovered found{copy, original, QStringLiteral("Book"), QDateTime::currentDateTime()};
        QCOMPARE(w.openRecovered(found), &w);
        jp::Document *d = w.editor()->doc();
        QCOMPARE(d->linkStatus(ids[0]), jp::LinkStatus::Modified);   // in the original folder: read, found changed
        QCOMPARE(d->images[ids[0]].bytes, linkFileBytes(inside));
        QCOMPARE(d->images[ids[0]].sourcePath, QFileInfo(inside).absoluteFilePath());
        QCOMPARE(d->linkStatus(ids[1]), jp::LinkStatus::NotUpdated);
        QVERIFY(d->images[ids[1]].bytes != linkFileBytes(outside));
        QCOMPARE(d->folder, QFileInfo(original).absolutePath());

        // Work that was never saved has no original folder: no link is followed.
        auto fresh = jp::Document::blank(QSizeF(612, 792));
        auto item = std::make_shared<jp::PictureItem>();
        item->rect = QRectF(50, 50, 160, 120);
        item->imgRect = QRectF(0, 0, 160, 120);
        item->imageId = fresh->addLinkedImage(linkFileBytes(inside), QStringLiteral("png"), inside, false);
        fresh->pages[0]->items.push_back(item);
        QVERIFY(root.mkpath(QStringLiteral("Recovery/lost2")));
        const QString copy2 = root.filePath(QStringLiteral("Recovery/lost2/Publication2 4567abcd.jpub"));
        QVERIFY(jp::saveRecoveryCopy(*fresh, copy2, QString(), QStringLiteral("Publication2")));
        jp::MainWindow v;
        QCOMPARE(v.openRecovered(jp::recovery::Recovered{copy2, QString(), QStringLiteral("Publication2"), QDateTime::currentDateTime()}), &v);
        QCOMPARE(v.editor()->doc()->linkStatus(item->imageId), jp::LinkStatus::NotUpdated);
        jp::recovery::endSession();
        jp::recovery::setRoot(QString());
    }

    // Pack and Go for another computer says so when the ZIP can't be saved,
    // instead of reporting that it did.
    void packToZipReportsAFailedSave()
    {
        jp::MainWindow w;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString err;
        int fonts = -1;
        QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("taken.zip")));   // a folder where the file must go
        QVERIFY(!jp::packToZip(&w, dir.filePath(QStringLiteral("taken.zip")), &fonts, &err));
        QVERIFY2(err.contains(QStringLiteral("taken.zip")), qPrintable(err));
        err.clear();
        QVERIFY(!jp::packToZip(&w, dir.filePath(QStringLiteral("no/such/folder/pack.zip")), nullptr, &err));
        QVERIFY2(!err.isEmpty(), qPrintable(err));
        QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("no"))));
        err.clear();
        const QString good = dir.filePath(QStringLiteral("pack.zip"));
        QVERIFY(jp::packToZip(&w, good, &fonts, &err));
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QVERIFY(fonts >= 0);
        QMap<QString, QByteArray> entries;
        QVERIFY(jp::readZip(linkFileBytes(good), entries));
        QVERIFY(entries.contains(w.editor()->displayName() + QStringLiteral(".jpub")));
    }

    // A linked picture copied from one publication into one that came from a
    // file, whose file is outside that publication's folder, arrives without
    // the link: the file is not looked at.
    void pastedOutsideLinkComesWithoutTheLink()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QDir root(dir.path());
        QVERIFY(root.mkpath(QStringLiteral("pub")) && root.mkpath(QStringLiteral("outside")));
        const QString file = linkPicture(root.filePath(QStringLiteral("outside/photo.png")), QSize(300, 200), QColor(200, 30, 30));
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.insertFiles({file}, QPointF(-1, -1), jp::PictureInsert::Link);
        w.editor()->select(linkFirstPicture(w.editor()->doc())->id);
        w.editor()->copy();

        QString err;
        const QString path = root.filePath(QStringLiteral("pub/book.jpub"));
        QVERIFY(jp::savePublication(*jp::Document::blank(QSizeF(612, 792)), path, QImage(), &err));
        auto opened = jp::loadPublication(path, &err);
        QVERIFY2(opened, qPrintable(err));
        jp::MainWindow v;
        v.editor()->setDocument(std::move(opened), path);
        v.editor()->paste();
        jp::PictureItem *pic = linkFirstPicture(v.editor()->doc());
        QVERIFY(pic);
        QVERIFY(!v.editor()->doc()->images[pic->imageId].linked);
        QCOMPARE(v.editor()->doc()->image(pic->imageId).size(), QSize(300, 200));

        // In the publication that has the file in its folder, it stays a link.
        w.editor()->paste();
        int linked = 0;
        for (const auto &it : w.editor()->doc()->pages[0]->items)
            if (auto *p = dynamic_cast<jp::PictureItem *>(it.get())) linked += w.editor()->doc()->images[p->imageId].linked;
        QCOMPARE(linked, 2);
    }

    // Embedding for e-mail, Pack and Go, Save as Template, and .pub files
    // writes what the publication holds: a link not followed brings its
    // preview, and the outside file is not read for it.
    void embeddingNeverReadsAnOutsideLink()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QDir root(dir.path());
        QVERIFY(root.mkpath(QStringLiteral("pub")) && root.mkpath(QStringLiteral("outside")));
        const QString file = linkPicture(root.filePath(QStringLiteral("outside/photo.png")), QSize(1000, 800), QColor(200, 30, 30));
        auto doc = jp::Document::blank(QSizeF(612, 792));
        auto item = std::make_shared<jp::PictureItem>();
        item->rect = QRectF(100, 100, 250, 200);
        item->imgRect = QRectF(0, 0, 250, 200);
        item->imageId = doc->addLinkedImage(linkFileBytes(file), QStringLiteral("png"), file, false);
        const QString id = item->imageId;
        doc->pages[0]->items.push_back(item);
        QString err;
        const QString path = root.filePath(QStringLiteral("pub/book.jpub"));
        QVERIFY(jp::savePublication(*doc, path, QImage(), &err));
        linkPicture(file, QSize(1000, 800), QColor(250, 250, 10));
        auto loaded = jp::loadPublication(path, &err);
        QVERIFY2(loaded, qPrintable(err));
        QCOMPARE(loaded->linkStatus(id), jp::LinkStatus::NotUpdated);

        auto there = jp::publicationFromBytes(jp::publicationBytes(*loaded, QImage(), QString(), true), &err);
        QVERIFY2(there, qPrintable(err));
        QCOMPARE(std::max(there->image(id).width(), there->image(id).height()), 512);   // the preview, not the 1000-pixel file
        QCOMPARE(there->imageSize(id), QSize(1000, 800));
        const QString pub = root.filePath(QStringLiteral("embedded.pub"));
        QVERIFY2(jp::exportPublisher(*loaded, pub, &err), qPrintable(err));
        auto back = jp::importPublisherFile(pub, &err);
        QVERIFY2(back, qPrintable(err));
        for (const auto &it : back->pages[0]->items)
            if (auto *p = dynamic_cast<jp::PictureItem *>(it.get())) QCOMPARE(std::max(back->image(p->imageId).width(), back->image(p->imageId).height()), 512);
    }

    // Extra Content in a damaged file: a text box with no story to hold its
    // text, a table whose cell has none, are dropped when the file loads; a
    // shape without text stays. (Found by a crafted file.)
    void danglingExtraContentIsDroppedOnLoad()
    {
        QJsonObject json = jp::Document::blank(QSizeF(612, 792))->toJson();
        json["extra"] = QJsonArray{
            QJsonObject{{"id", "x1"}, {"type", "text"}, {"rect", QJsonArray{0, 0, 100, 50}}, {"story", "no-such-story"}},
            QJsonObject{{"id", "x2"}, {"type", "shape"}, {"rect", QJsonArray{0, 0, 100, 50}}, {"shape", "rect"}},
            QJsonObject{{"id", "x3"}, {"type", "table"}, {"rect", QJsonArray{0, 0, 100, 50}}, {"rows", 1}, {"cols", 1}, {"colW", QJsonArray{100}},
                        {"rowH", QJsonArray{50}}, {"cells", QJsonArray{QJsonObject{{"story", "nope"}}}}},
            QJsonObject{{"id", "x4"}, {"type", "shape"}, {"rect", QJsonArray{0, 0, 100, 50}}, {"shape", "rect"}, {"story", "gone"}}};
        jp::Document doc;
        doc.fromJson(json);
        QCOMPARE(int(doc.extra.size()), 1);
        QCOMPARE(doc.extra[0]->id, QStringLiteral("x2"));

        // One that has its story is kept.
        auto good = jp::Document::blank(QSizeF(612, 792));
        auto box = std::make_shared<jp::TextItem>();
        box->rect = QRectF(0, 0, 100, 50);
        box->storyId = good->createStory(QStringLiteral("Kept"));
        good->extra.push_back(box);
        jp::Document back;
        back.fromJson(good->toJson());
        QCOMPARE(int(back.extra.size()), 1);
    }

    // The Extra Content pane lists whatever is there, with words from the
    // story when it has one: an object whose story is missing (it can't come
    // from a file, but nothing may crash on it) is listed by its kind.
    void extraContentPaneSurvivesMissingStories()
    {
        jp::MainWindow w;
        w.show();
        jp::Document *d = w.editor()->doc();
        auto box = std::make_shared<jp::TextItem>();
        box->rect = QRectF(0, 0, 100, 50);
        box->storyId = QStringLiteral("ghost");
        auto shape = std::make_shared<jp::ShapeItem>();
        shape->rect = QRectF(0, 0, 100, 50);
        shape->storyId = QStringLiteral("ghost");
        auto table = std::make_shared<jp::TableItem>();
        table->rows = table->cols = 1;
        table->colW = {100};
        table->rowH = {50};
        table->cells.resize(1);
        table->cells[0].storyId = QStringLiteral("ghost");
        auto plain = std::make_shared<jp::ShapeItem>();
        plain->rect = QRectF(0, 0, 100, 50);
        d->extra = {box, shape, table, plain};
        w.showTaskPane(QStringLiteral("extra"));
        auto *list = w.findChild<jp::TaskPane *>()->findChild<QListWidget *>(QStringLiteral("extraContentList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 4);
    }

    // A pane that is not showing does nothing when the publication changes:
    // the Extra Content pane rescales every picture in it each time it
    // refreshes, so hidden it must not refresh at all.
    void hiddenExtraContentPaneDoesNotRefresh()
    {
        jp::MainWindow w;
        w.show();
        jp::Editor *ed = w.editor();
        QImage big(1600, 1200, QImage::Format_RGB32);
        big.fill(Qt::blue);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        big.save(&buffer, "PNG");
        for (int i = 0; i < 3; ++i) {
            auto pic = std::make_shared<jp::PictureItem>();
            pic->rect = QRectF(0, 0, 100, 80);
            pic->imageId = ed->doc()->addImage(png, QStringLiteral("png"));
            ed->doc()->extra.push_back(pic);
        }
        w.showTaskPane(QStringLiteral("extra"));
        auto *list = w.findChild<jp::TaskPane *>()->findChild<QListWidget *>(QStringLiteral("extraContentList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 3);
        w.showTaskPane(QStringLiteral("graphics"));   // another pane in front: this one is hidden
        QVERIFY(!list->isVisible());
        QSignalSpy rebuilt(list->model(), &QAbstractItemModel::rowsInserted);
        for (int i = 0; i < 4; ++i) {
            ed->change(QStringLiteral("Test"), [&] {
                auto box = ed->newTextBox(QRectF(50, 50 + 20 * i, 100, 40));
                ed->surfaceItems().push_back(box);
            });
            w.refreshUi();
        }
        QCOMPARE(rebuilt.count(), 0);
        // Showing it brings it up to date again, and a change while it shows refreshes it.
        ed->doc()->extra.pop_back();
        w.showTaskPane(QStringLiteral("extra"));
        QCOMPARE(list->count(), 2);
        ed->doc()->extra.pop_back();
        ed->change(QStringLiteral("Test"), [&] {});
        w.refreshUi();
        QCOMPARE(list->count(), 1);
    }

    // The year calendar's twelve pictures: made in parallel, compressed (they
    // were stored unpacked, 27 MB a calendar), and the same each time.
    void calendarPictures()
    {
        const jp::TemplateInfo *info = jp::findTemplate(QStringLiteral("calendar-year"));
        QVERIFY(info);
        jp::TemplateOptions o;
        o.colorScheme = QStringLiteral("Harbor");   // not the calendar's own colors, so likely made fresh here
        auto first = info->build(o);
        auto again = info->build(o);   // from the session's cache
        qint64 total = 0;
        QStringList a, b;
        for (const auto &img : first->images) {
            total += img.bytes.size();
            a << QString::fromLatin1(QCryptographicHash::hash(img.bytes, QCryptographicHash::Sha1).toHex());
            QVERIFY(!img.cache.isNull() && img.cache.size() == img.pixelSize);
            QCOMPARE(img.cache, img.image());   // as decoded from the file
        }
        for (const auto &img : again->images) b << QString::fromLatin1(QCryptographicHash::hash(img.bytes, QCryptographicHash::Sha1).toHex());
        QCOMPARE(int(first->images.size()), 12);
        QVERIFY2(total < 4 * 1024 * 1024, qPrintable(QString::number(total)));
        a.sort();
        b.sort();
        QCOMPARE(a, b);
        QImage decoded;
        {
            jp::ImageData copy = first->images.first();
            copy.cache = QImage();
            decoded = copy.image();
        }
        QCOMPARE(decoded, first->images.first().cache);
    }

    // A story through three linked boxes of the same height is drawn in
    // all three (paint clipped each paragraph in frame-local units while its
    // lines sit below the earlier boxes: the third box drew nothing).
    void linkedBoxesAllDrawn()
    {
        jp::MainWindow w;
        auto doc = jp::Document::blank(QSizeF(612, 792));
        QVector<std::shared_ptr<jp::TextItem>> boxes;
        const QString story = doc->createStory(QStringLiteral("A line of text to fill the boxes.\n").repeated(24).trimmed());
        for (int i = 0; i < 3; ++i) {
            auto t = std::make_shared<jp::TextItem>();
            t->rect = QRectF(72, 72 + i * 220, 300, 160);
            t->storyId = story;
            if (i) boxes.last()->nextId = t->id;
            boxes << t;
            doc->pages[0]->items.push_back(t);
        }
        w.editor()->setDocument(std::move(doc));
        const QImage img = w.pageThumbnail(0, 792);
        jp::LayoutCache cache;
        for (int i = 0; i < 3; ++i) {
            const auto fl = cache.textFrame(*w.editor()->doc(), *boxes[i], 1, jp::RenderOptions());
            const auto lines = fl.layout->lineRects(i);
            QVERIFY(lines.size() >= 5);
            for (const QRectF &r : lines) {
                int ink = 0;
                for (int y = int(boxes[i]->rect.top() + r.top()); y < int(boxes[i]->rect.top() + r.bottom()); ++y)
                    for (int x = 75; x < 372; ++x) ink += qGray(img.pixel(x, y)) < 128;
                QVERIFY2(ink > 50, qPrintable(QStringLiteral("box %1, line at %2: no text drawn").arg(i + 1).arg(r.top())));
            }
        }
    }

    // Insert > Icons: the picker searches names and tags; an icon becomes
    // one editable artwork shape in the scheme's main color whose line
    // weight scales with it; an icon with filled parts is a group; inserting
    // several is one undo step; edited points follow any shape's resize; and
    // icons survive saving as .jpub and as .pub.
    void iconsInsert()
    {
        using namespace jp;
        QVERIFY(iconCatalog().size() > 1500);

        ItemPtr it = iconItem(QStringLiteral("heart"), QPointF(100, 100), 72, ColorRef::scheme(Main));
        QVERIFY(it && it->type() == ItemType::Shape);
        auto *heart = static_cast<ShapeItem *>(it.get());
        QVERIFY(heart->isArt());
        QCOMPARE(heart->rect, QRectF(64, 64, 72, 72));
        QCOMPARE(heart->stroke.width, 6.0);                       // 2 of 24 units, at an inch
        QCOMPARE(heart->stroke.color, ColorRef::scheme(Main));
        QCOMPARE(heart->stroke.cap, Qt::RoundCap);
        QCOMPARE(heart->stroke.join, Qt::RoundJoin);
        QVERIFY(heart->fill.type == Fill::NoFill);
        QCOMPARE(heart->altText, QStringLiteral("heart"));
        const QRectF pathBox = heart->customPath.boundingRect();
        QVERIFY(QRectF(0, 0, 72, 72).contains(pathBox) && pathBox.width() > 55);
        heart->scaleInto(heart->rect, QRectF(64, 64, 144, 144));
        QCOMPARE(heart->stroke.width, 12.0);
        QVERIFY(std::abs(heart->customPath.boundingRect().width() - 2 * pathBox.width()) < 1e-6);

        // A shape with edited points stretches with its frame, its line kept.
        ShapeItem edited;
        edited.rect = QRectF(0, 0, 100, 50);
        edited.customPath.addRect(QRectF(0, 0, 100, 50));
        edited.scaleInto(edited.rect, QRectF(0, 0, 200, 100));
        QCOMPARE(edited.customPath.boundingRect(), QRectF(0, 0, 200, 100));
        QCOMPARE(edited.stroke.width, 1.0);

        ItemPtr tag = iconItem(QStringLiteral("tag"), QPointF(300, 300), 72, ColorRef::scheme(Main));
        QVERIFY(tag && tag->type() == ItemType::Group);
        const auto &parts = static_cast<GroupItem *>(tag.get())->children;
        QCOMPARE(parts.size(), size_t(2));
        QVERIFY(static_cast<ShapeItem *>(parts[1].get())->fill.type == Fill::Solid);   // the dot is filled
        QCOMPARE(static_cast<ShapeItem *>(parts[1].get())->fill.color, ColorRef::scheme(Main));

        // The picker: words match the starts of names and tags.
        MainWindow w;
        w.editor()->setDocument(Document::blank(QSizeF(612, 792)));
        Editor *ed = w.editor();
        QStringList picked, love, arrows;
        QTimer::singleShot(0, &w, [&] {
            // Checked after the dialog closes, so a failure can't leave it open.
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dlg) return;
            auto *search = dlg->findChild<QLineEdit *>();
            auto *list = dlg->findChild<QListWidget *>(QStringLiteral("iconList"));
            auto shown = [&] {
                QStringList v;
                for (int i = 0; i < list->count(); ++i)
                    if (!list->item(i)->isHidden()) v << list->item(i)->data(Qt::UserRole).toString();
                return v;
            };
            if (search && list) {
                search->setText(QStringLiteral("love"));             // a tag of "heart"
                love = shown();
                search->setText(QStringLiteral("arrow-big-down"));   // hyphens count as spaces
                arrows = shown();
                for (int i = 0, n = 0; i < list->count() && n < 2; ++i)
                    if (!list->item(i)->isHidden()) { list->item(i)->setSelected(true); ++n; }
            }
            dlg->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        });
        picked = pickIcons(&w);
        QVERIFY(love.contains(QStringLiteral("heart")));
        QVERIFY(love.size() < 60);
        QVERIFY(arrows.contains(QStringLiteral("arrow-big-down")) && arrows.contains(QStringLiteral("arrow-big-down-dash")));
        QVERIFY(!arrows.contains(QStringLiteral("arrow-big-up")));
        QCOMPARE(picked, arrows.mid(0, 2));
        insertIcons(ed, picked);
        QCOMPARE(ed->doc()->pages[0]->items.size(), size_t(2));
        QCOMPARE(ed->selectedItems().size(), 2);
        const QRectF r0 = ed->doc()->pages[0]->items[0]->rect, r1 = ed->doc()->pages[0]->items[1]->rect;
        QCOMPARE(r0.size(), QSizeF(72, 72));
        QCOMPARE(r0.center().y(), 396.0);
        QCOMPARE(r0.center().x() + r1.center().x(), 612.0);         // side by side across the middle
        ed->undo();
        QCOMPARE(ed->doc()->pages[0]->items.size(), size_t(0));
        ed->redo();
        QCOMPARE(ed->doc()->pages[0]->items.size(), size_t(2));

        // Saving: .jpub keeps the artwork exactly; .pub keeps a drawn shape.
        ed->doc()->pages[0]->items.push_back(it);
        QTemporaryDir dir;
        QString err;
        const QString jpub = dir.filePath(QStringLiteral("icons.jpub"));
        QVERIFY2(savePublication(*ed->doc(), jpub, QImage(), &err), qPrintable(err));
        auto back = loadPublication(jpub, &err);
        QVERIFY2(back, qPrintable(err));
        auto *again = static_cast<ShapeItem *>(back->pages[0]->items[2].get());
        QVERIFY(again->isArt());
        QCOMPARE(again->stroke.width, 12.0);
        QCOMPARE(again->customPath.elementCount(), heart->customPath.elementCount());
        QCOMPARE(again->customPath.fillRule(), Qt::WindingFill);
        const QString pub = dir.filePath(QStringLiteral("icons.pub"));
        QVERIFY2(exportPublisher(*ed->doc(), pub, &err), qPrintable(err));
        auto fromPub = importPublisherFile(pub, &err);
        QVERIFY2(fromPub, qPrintable(err));
        QCOMPARE(fromPub->pages[0]->items.size(), size_t(3));
        auto *pubHeart = dynamic_cast<ShapeItem *>(fromPub->pages[0]->items[2].get());
        QVERIFY(pubHeart && !pubHeart->customPath.isEmpty());
        QVERIFY(std::abs(pubHeart->stroke.width - 12) < 0.1);
        QVERIFY(std::abs(pubHeart->customPath.boundingRect().width() - heart->customPath.boundingRect().width()) < 0.5);
    }

    // Linked boxes keep their order when the file lists them in another
    // (here the second box is in front of the first): the chain follows each
    // box's place in it (0x28), not the order the boxes are drawn.
    void linkedBoxOrderFromPub()
    {
        using namespace jp;
        auto doc = Document::blank(QSizeF(612, 792));
        auto first = std::make_shared<TextItem>(), second = std::make_shared<TextItem>(), third = std::make_shared<TextItem>();
        first->rect = QRectF(36, 72, 160, 300);
        second->rect = QRectF(216, 72, 160, 300);
        third->rect = QRectF(396, 72, 160, 300);
        QString text;
        for (int i = 1; i <= 120; ++i) text += QStringLiteral("Sentence %1 of a story that runs through three boxes. ").arg(i);
        first->storyId = doc->createStory(QStringLiteral("START ") + text);
        second->storyId = third->storyId = first->storyId;
        first->nextId = second->id;
        second->nextId = third->id;
        // Drawn back to front: third, first, second.
        doc->pages[0]->items = {third, first, second};
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("order.pub"));
        QString err;
        QVERIFY2(exportPublisher(*doc, path, &err), qPrintable(err));
        auto back = importPublisherFile(path, &err);
        QVERIFY2(back, qPrintable(err));
        QVector<TextItem *> boxes;
        for (const auto &it : back->pages[0]->items)
            if (auto *t = dynamic_cast<TextItem *>(it.get())) boxes << t;
        QCOMPARE(boxes.size(), 3);
        auto at = [&](double x) { for (TextItem *t : boxes) if (std::abs(t->rect.x() - x) < 1) return t; return static_cast<TextItem *>(nullptr); };
        TextItem *a = at(36), *b = at(216), *c = at(396);
        QVERIFY(a && b && c);
        QVERIFY(!back->prevFrame(a->id));          // the left box starts the story
        QCOMPARE(a->nextId, b->id);
        QCOMPARE(b->nextId, c->id);
        QVERIFY(c->nextId.isEmpty());
        LayoutCache cache;
        RenderOptions opt;
        const auto fl = cache.textFrame(*back, *a, 1, opt);
        QVERIFY(fl.layout);
        const auto lines = fl.layout->lineInfo(fl.frame);
        QVERIFY(!lines.isEmpty());
        QVERIFY(lines.first().text.startsWith(QStringLiteral("START")));
    }

    // The eyedropper picks the color under the click from the window.
    void eyedropperPicks()
    {
        QWidget win;
        win.resize(200, 100);
        win.setAutoFillBackground(true);
        QPalette pal = win.palette();
        pal.setColor(QPalette::Window, QColor(200, 30, 40));
        win.setPalette(pal);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        QColor got;
        jp::pickColorFromWindow(&win, [&](const QColor &c) { got = c; });
        QWidget *overlay = nullptr;
        for (QWidget *c : win.findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) overlay = c;
        QVERIFY(overlay);
        QTest::mouseClick(overlay, Qt::LeftButton, {}, QPoint(50, 50));
        QCOMPARE(got, QColor(200, 30, 40));
    }

    // Catalog merge: the first cell of the catalog area repeats for each
    // record, a pageful at a time; objects outside the area stay on every page.
    void catalogMerge()
    {
        auto doc = jp::Document::blank(QSizeF(612, 792));
        doc->merge.fields = {QStringLiteral("Name"), QStringLiteral("Price")};
        const QStringList names = {"Apples", "Bread", "Cheese", "Dates", "Eggs"};
        for (int i = 0; i < names.size(); ++i) doc->merge.rows << QStringList{names[i], QString::number(i + 1)};
        doc->catalog.pageId = doc->pages[0]->id;
        doc->catalog.rect = QRectF(36, 72, 540, 684);
        doc->catalog.rows = 2;
        doc->catalog.cols = 2;
        QCOMPARE(doc->catalog.perPage(), 4);
        QCOMPARE(doc->catalog.cell(3), QRectF(306, 414, 270, 342));
        auto title = std::make_shared<jp::TextItem>();
        title->rect = QRectF(36, 20, 540, 40);
        title->storyId = doc->createStory(QStringLiteral("Our catalog"));
        doc->pages[0]->items.push_back(title);
        auto box = std::make_shared<jp::TextItem>();
        box->rect = QRectF(48, 84, 200, 30);
        box->storyId = doc->createStory();
        {
            QTextCursor c(doc->storyDoc(box->storyId));
            QTextCharFormat cf;
            cf.setProperty(jp::tp::Field, QStringLiteral("merge:Name"));
            c.insertText(QString(QChar::ObjectReplacementCharacter), cf);
            c.insertText(QStringLiteral(" $"), QTextCharFormat());
            cf.setProperty(jp::tp::Field, QStringLiteral("merge:Price"));
            c.insertText(QString(QChar::ObjectReplacementCharacter), cf);
        }
        doc->pages[0]->items.push_back(box);
        QVERIFY(doc->catalog.inTemplate(box->bounds()));
        QVERIFY(!doc->catalog.inTemplate(title->bounds()));

        // The area survives saving.
        QString err;
        auto again = jp::publicationFromBytes(jp::publicationBytes(*doc, QImage()), &err);
        QVERIFY2(again, qPrintable(err));
        QCOMPARE(again->catalog.pageId, doc->catalog.pageId);
        QCOMPARE(again->catalog.rect, doc->catalog.rect);
        QCOMPARE(again->catalog.cols, 2);

        auto merged = jp::mergeToNewPublication(*doc);
        QCOMPARE(merged->pages.size(), 2);
        QVERIFY(!merged->catalog.isActive());
        auto texts = [&](int page) {
            QMap<QString, QPointF> out;
            for (const auto &it : merged->pages[page]->items)
                if (it->type() == jp::ItemType::Text)
                    out.insert(merged->storyDoc(static_cast<const jp::TextItem *>(it.get())->storyId)->toPlainText(), it->rect.topLeft());
            return out;
        };
        const auto p1 = texts(0), p2 = texts(1);
        QCOMPARE(p1.size(), 5);
        QCOMPARE(p2.size(), 2);
        QVERIFY(p1.contains("Our catalog") && p2.contains("Our catalog"));
        QCOMPARE(p1.value("Apples $1"), QPointF(48, 84));
        QCOMPARE(p1.value("Bread $2"), QPointF(318, 84));
        QCOMPARE(p1.value("Cheese $3"), QPointF(48, 426));
        QCOMPARE(p1.value("Dates $4"), QPointF(318, 426));
        QCOMPARE(p2.value("Eggs $5"), QPointF(48, 84));

        // Previewing a record paints the next records in the other cells.
        jp::PaintContext ctx;
        ctx.doc = doc.get();
        jp::LayoutCache cache;
        ctx.cache = &cache;
        ctx.opt.output = true;
        auto inkIn = [&](int record, const QRectF &r) {
            ctx.opt.mergeRecord = record;
            QImage img(612, 792, QImage::Format_RGB32);
            img.fill(Qt::white);
            QPainter p(&img);
            jp::Renderer::paintPage(&p, ctx, 0);
            p.end();
            int dark = 0;
            for (int y = int(r.top()); y < int(r.bottom()); ++y)
                for (int x = int(r.left()); x < int(r.right()); ++x) dark += qGray(img.pixel(x, y)) < 128;
            return dark;
        };
        const QRectF cell4(306, 414, 270, 60);
        QVERIFY(inkIn(0, cell4) > 20);      // Dates in the fourth cell
        QCOMPARE(inkIn(-1, cell4), 0);       // unmerged output prints only the template
        QCOMPARE(inkIn(4, QRectF(306, 72, 270, 60)), 0);   // Eggs is the last: nothing after it

        if (!qEnvironmentVariableIsEmpty("JP_SHOT_DIR")) {
            jp::MainWindow w;
            w.resize(1400, 900);
            w.editor()->setDocument(std::move(doc));
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            w.showTaskPane(QStringLiteral("catalog"));
            QTest::qWait(200);
            w.grab().save(qEnvironmentVariable("JP_SHOT_DIR") + "/catalog-design.png");
            w.editor()->setMergeRecord(0);
            QTest::qWait(200);
            w.grab().save(qEnvironmentVariable("JP_SHOT_DIR") + "/catalog-preview.png");
        }
    }
};

JP_TEST_CLASS(PubPictureTests)
#include "tst_pub_pictures.moc"
