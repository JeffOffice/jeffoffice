// JeffWrite's menu of a picture, shape, or text box, its Size and Position window (the Position tab), and Change Picture > From Clipboard. Each document is built here from a few lines
// of XML and a picture made in code; the places are read off the pages drawn in the same run.

#include "../isolatesettings.h"
#include "app/objectmenu.h"
#include "app/pageview.h"
#include "app/writewindow.h"
#include "core/pictureops.h"
#include "core/writedoc.h"
#include "office/package.h"

#include "app/theme.h"
#include <QAction>
#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QGuiApplication>
#include <QRandomGenerator>
#include <QStatusBar>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMenu>
#include <QMimeData>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTextCursor>
#include <QTimer>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QRadioButton>
#include <memory>

using namespace jp;
using namespace jp::write;

// The clipboard belongs to the person where the platform is a real one: these tests run on the offscreen platform, whose clipboard is the program's own.
#define SKIP_UNLESS_OFFSCREEN() \
    if (QGuiApplication::platformName() != QLatin1String("offscreen")) QSKIP("the clipboard is the person's own unless the platform is offscreen")

namespace {

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";

QByteArray makeDocx(const QByteArray &body)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/document.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

QByteArray pngOf(int w, int h, QColor color)
{
    QImage image(w, h, QImage::Format_RGB32);
    image.fill(color);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

const QColor kRed(220, 20, 20), kBlue(20, 20, 220);

// A document of three short paragraphs with a picture of one color, 60 by 40 points, set at a place (square wrap) in the second; `at` is the picture's place in the text.
std::unique_ptr<WriteDoc> pictureDoc(int *at, PictureWrap wrap = PictureWrap::Square, QColor color = kRed)
{
    QString err;
    auto doc = WriteDoc::fromDocx(makeDocx("<w:p><w:r><w:t>First paragraph</w:t></w:r></w:p><w:p><w:r><w:t>Second paragraph</w:t></w:r></w:p><w:p><w:r><w:t>Third paragraph</w:t></w:r></w:p>"), &err);
    if (!doc) return nullptr;
    QTextCursor c(doc->story());
    c.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("Second")));
    *at = c.position();
    if (insertPicture(*doc, c, pngOf(80, 80, color), QStringLiteral("test.png"), wrap) != PictureResult::Ok) return nullptr;
    setPictureSize(*doc, *at, 60, 40);
    return doc;
}

// A document of one paragraph and a floating picture (60 by 40 points) after it, whose place is worded as the test says (the inner words of positionH and positionV) and whose anchor
// carries the flags the test says; made by hand, as a file from elsewhere would be, so that the app's own open reads it.
QByteArray anchorRun(const QByteArray &posH, const QByteArray &posV, const QByteArray &flags, bool linked = false)
{
    return "<w:r><w:drawing><wp:anchor xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
           "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\" distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" "
           "simplePos=\"0\" relativeHeight=\"251658240\" behindDoc=\"0\" " + flags + "><wp:simplePos x=\"0\" y=\"0\"/>" + posH + posV +
           "<wp:extent cx=\"762000\" cy=\"508000\"/><wp:effectExtent l=\"0\" t=\"0\" r=\"0\" b=\"0\"/><wp:wrapSquare wrapText=\"bothSides\"/><wp:docPr id=\"1\" name=\"Picture 1\"/><wp:cNvGraphicFramePr/>"
           "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:pic><pic:nvPicPr><pic:cNvPr id=\"0\" name=\"p.png\"/><pic:cNvPicPr/></pic:nvPicPr>"
           "<pic:blipFill><a:blip r:embed=\"rId2\"" + QByteArray(linked ? " r:link=\"rId9\"" : "") + "/><a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"762000\" cy=\"508000\"/></a:xfrm>"
           "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:anchor></w:drawing></w:r>";
}

// `where`: the picture is in the body, in the page's header, or in its first footnote.
enum class Where { Body, Header, Cell };

QByteArray anchoredDocx(const QByteArray &posH, const QByteArray &posV, const QByteArray &flags = "locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\"", Where where = Where::Body, bool linked = false, bool rtl = false)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QByteArray run = anchorRun(posH, posV, flags, linked);
    const QByteArray ppr = rtl ? "<w:pPr><w:bidi/></w:pPr>" : "";
    QByteArray body = "<w:p>" + ppr + "<w:r><w:t>Text before </w:t></w:r>";
    if (where == Where::Body) body += run;
    body += "</w:p>";
    if (where == Where::Cell)
        body = "<w:tbl><w:tblPr><w:tblW w:w=\"5000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"5000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"5000\" w:type=\"dxa\"/></w:tcPr><w:p>" + ppr +
               "<w:r><w:t>Text in a cell </w:t></w:r>" + run + "</w:p></w:tc></w:tr></w:tbl><w:p><w:r><w:t>After the table</w:t></w:r></w:p>";
    if (where == Where::Header) body += "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rId3\"/></w:sectPr>";
    w.addPart(QStringLiteral("/word/document.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addPart(QStringLiteral("/word/media/image1.png"), pngOf(80, 80, QColor(220, 20, 20)), QStringLiteral("image/png"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    if (where == Where::Header) {
        w.addPart(QStringLiteral("/word/header1.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:hdr ") + kNs + "><w:p>" + run + "</w:p></w:hdr>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rId3"), rel + QStringLiteral("header"), QStringLiteral("/word/header1.xml"));
        w.addRelationshipWithId(QStringLiteral("/word/header1.xml"), QStringLiteral("rId2"), rel + QStringLiteral("image"), QStringLiteral("/word/media/image1.png"));
    } else {
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rId2"), rel + QStringLiteral("image"), QStringLiteral("/word/media/image1.png"));
    }
    if (linked) w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rId9"), rel + QStringLiteral("image"), QStringLiteral("file:///old/picture.png"), true);
    return w.finish();
}

bool writeFile(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
}

int firstPictureIn(const QTextDocument *story)
{
    for (int i = 0; i < story->characterCount(); ++i)
        if (isPictureAt(story, i)) return i;
    return -1;
}

// The words of a part of a saved file.
QString partOf(const QString &path, const QString &part)
{
    office::Package pkg;
    return pkg.readFile(path) ? QString::fromUtf8(pkg.part(part)) : QString();
}

// The box of the pixels of one color on a page; empty when there are none.
QRect boxOf(const QImage &page, QColor color)
{
    int x0 = page.width(), y0 = page.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < page.height(); ++y)
        for (int x = 0; x < page.width(); ++x) {
            const QColor c = page.pixelColor(x, y);
            if (std::abs(c.red() - color.red()) < 30 && std::abs(c.green() - color.green()) < 30 && std::abs(c.blue() - color.blue()) < 30) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = std::max(y1, y);
            }
        }
    return x1 < 0 ? QRect() : QRect(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
}


struct Seen {
    bool opened = false;
    QStringList texts;
    QList<QAction *> actions;
};

void gather(const QMenu *menu, Seen *seen)
{
    for (QAction *a : menu->actions()) {
        if (a->isSeparator()) continue;
        seen->texts << a->text();
        seen->actions << a;
        if (a->menu()) gather(a->menu(), seen);
    }
}

// Runs `open`, which makes a menu come up (and waits in it), looks at the menu as it is up, and closes it.
template <class F>
Seen menuSeenWhile(F open, const QString &shot = QString())
{
    Seen seen;
    int tries = 0;
    QTimer timer;
    timer.setInterval(20);
    QObject::connect(&timer, &QTimer::timeout, &timer, [&] {
        if (auto *m = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
            seen.opened = true;
            gather(m, &seen);
            if (!shot.isEmpty()) m->grab().save(shot);
            m->close();
            timer.stop();
        } else if (++tries > 250) {
            timer.stop();
        }
    });
    timer.start();
    open();
    return seen;
}

// A right click as a person makes it: the press, the platform's request for the menu, and the release.
void rightClick(QWidget *viewport, const QPoint &at)
{
    QTest::mousePress(viewport, Qt::RightButton, Qt::NoModifier, at);
    QContextMenuEvent ask(QContextMenuEvent::Mouse, at, viewport->mapToGlobal(at));
    QApplication::sendEvent(viewport, &ask);
    QTest::mouseRelease(viewport, Qt::RightButton, Qt::NoModifier, at);
}

// The window of Size and Position, once it is up: `fill` sets what the test sets, and the window is accepted (or rejected).
void answerPositionWindow(const std::function<void(QDialog *)> &fill, bool accept = true)
{
    auto tries = std::make_shared<int>(0);
    auto *timer = new QTimer(qApp);
    timer->setInterval(20);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, tries, fill, accept] {
        if (auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget()); d && d->objectName() == QLatin1String("sizePositionDialog")) {
            fill(d);
            timer->stop();
            timer->deleteLater();
            accept ? d->accept() : d->reject();
        } else if (++*tries > 250) {
            timer->stop();
            timer->deleteLater();
        }
    });
    timer->start();
}

// The clipboard as the test found it, put back at the end.
struct ClipboardGuard {
    QMimeData *saved = new QMimeData;
    ClipboardGuard()
    {
        const QMimeData *now = QApplication::clipboard()->mimeData();
        if (now)
            for (const QString &f : now->formats()) saved->setData(f, now->data(f));
    }
    ~ClipboardGuard() { QApplication::clipboard()->setMimeData(saved); }
};

QAction *actionOf(WriteWindow &w, const char *id) { return w.findChild<QAction *>(QString::fromLatin1(id)); }

}

class ObjectMenuTests : public QObject {
    Q_OBJECT

    // The page of a window as a picture, and how many pixels a point is.
    static QImage pageOf(WriteWindow &w, double *scale)
    {
        const QImage page = w.view()->pageImage(0, 816);
        *scale = page.width() / w.document()->pager().materialize(0)->doc->setup.size.width();
        return page;
    }

private Q_SLOTS:
    // A right click on a picture that is not picked picks it, and the menu has Cut, Copy, Paste, Bring to Front, Send to Back, and Size and Position, each the window's own command.
    void aRightClickOnAnUnpickedPictureOffersTheObjectMenu()
    {
        int at = 0;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        w.setDocument(pictureDoc(&at), QString());
        QTextCursor home(w.document()->story());
        w.view()->setCursor(home);
        QVERIFY(w.view()->selectedPicture() < 0);
        QRectF box;
        QTRY_VERIFY(w.view()->pictureRect(at, &box));
        const Seen seen = menuSeenWhile([&] { rightClick(w.view()->viewport(), box.center().toPoint()); });
        QVERIFY(seen.opened);
        QCOMPARE(w.view()->selectedPicture(), at);
        // (The four order entries are in a submenu named Order, as in the other programs; Change Picture is a submenu of its two ways.)
        QVERIFY(seen.texts.contains(QStringLiteral("Order")));
        QVERIFY(!seen.texts.contains(QStringLiteral("Arrange")));
        QVERIFY(seen.texts.contains(QStringLiteral("Change Picture")));
        for (const char *id : {"edit.cut", "edit.copy", "edit.paste", "picture.order.front", "picture.order.back", "picture.order.forward", "picture.order.backward", "picture.sizePosition", "picture.change", "picture.changeClipboard"}) {
            QAction *want = actionOf(w, id);
            QVERIFY(want);
            QVERIFY2(seen.actions.contains(want), id);
        }
        // (the entries are the window's own commands, so each is off exactly when the ribbon's is)
        QVERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
        // Format Picture opens the Format pane: the window's own command.
        QVERIFY(seen.texts.contains(QStringLiteral("Format Picture…")));
        QVERIFY(seen.actions.contains(actionOf(w, "object.format")));
    }

    // The menu key opens the same menu where the picture is.
    void theMenuKeyOpensTheSameMenu()
    {
        int at = 0;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        w.setDocument(pictureDoc(&at), QString());
        w.view()->selectPicture(at);
        w.view()->setFocus();
        QTRY_VERIFY(w.view()->hasFocus());
        QSignalSpy asked(w.view(), &PageView::contextMenuWanted);
        const Seen byKey = menuSeenWhile([&] { QTest::keyClick(w.view(), Qt::Key_Menu); });
        QVERIFY(byKey.opened);
        QVERIFY(byKey.actions.contains(actionOf(w, "picture.sizePosition")));
        QRectF box;
        QTRY_VERIFY(w.view()->pictureRect(at, &box));
        // It is asked for on the picture (the point the menu opens at; where the menu's own corner lands is the screen's to say), by Shift+F10 as well.
        const QRect onScreen(w.view()->viewport()->mapToGlobal(box.topLeft().toPoint()), box.size().toSize());
        QCOMPARE(asked.count(), 1);
        QPoint P = asked.last().first().toPoint();
        QVERIFY2(onScreen.adjusted(-1, -1, 1, 1).contains(P), qPrintable(QStringLiteral("%1,%2 not in %3,%4 %5x%6").arg(P.x()).arg(P.y()).arg(onScreen.x()).arg(onScreen.y()).arg(onScreen.width()).arg(onScreen.height())));
        const Seen byShiftF10 = menuSeenWhile([&] { QTest::keyClick(w.view(), Qt::Key_F10, Qt::ShiftModifier); });
        QVERIFY(byShiftF10.opened);
        QCOMPARE(asked.count(), 2);
        QVERIFY(onScreen.adjusted(-1, -1, 1, 1).contains(asked.last().first().toPoint()));
        const Seen byMouse = menuSeenWhile([&] { rightClick(w.view()->viewport(), box.center().toPoint()); });
        QVERIFY(byMouse.opened);
        QVERIFY2(byKey.texts == byMouse.texts, qPrintable(byKey.texts.join(QLatin1Char('|')) + QStringLiteral("\n--\n") + byMouse.texts.join(QLatin1Char('|'))));
    }

    // The window offers its entry only for an object that is set at a place, as the ribbon's command is.
    void sizeAndPositionIsOffForAPictureInLine()
    {
        int at = 0;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        w.setDocument(pictureDoc(&at, PictureWrap::Inline), QString());
        w.view()->selectPicture(at);
        QTRY_VERIFY(!actionOf(w, "picture.sizePosition")->isEnabled());
        // The entry says why it is off, and what to do; for a picture at a place it has no such words.
        QTRY_VERIFY2(actionOf(w, "picture.sizePosition")->toolTip().contains(QStringLiteral("set at a place on the page")), qPrintable(actionOf(w, "picture.sizePosition")->toolTip()));
        {
            int placed = 0;
            w.setDocument(pictureDoc(&placed), QString());
            w.view()->selectPicture(placed);
            QTRY_VERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
            QVERIFY(!actionOf(w, "picture.sizePosition")->toolTip().contains(QStringLiteral("set at a place on the page")));
            w.setDocument(pictureDoc(&at, PictureWrap::Inline), QString());
            w.view()->selectPicture(at);
            QTRY_VERIFY(!actionOf(w, "picture.sizePosition")->isEnabled());
        }
        QRectF box;
        QTRY_VERIFY(w.view()->pictureRect(at, &box));
        const Seen seen = menuSeenWhile([&] { rightClick(w.view()->viewport(), box.center().toPoint()); });
        QVERIFY(seen.opened);
        const int k = seen.actions.indexOf(actionOf(w, "picture.sizePosition"));
        QVERIFY(k >= 0);
        QVERIFY(!seen.actions[k]->isEnabled());
    }

    // Horizontal, vertical, and the options: each set in the window shows in the drawn page, and one undo takes the whole OK back.
    void thePositionWindowPlacesThePictureOnThePage()
    {
        int at = 0;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        w.setDocument(pictureDoc(&at), QString());
        double scale = 0;
        const QRect start = boxOf(pageOf(w, &scale), kRed);
        QVERIFY(!start.isEmpty());
        QVERIFY(scale > 0);
        w.view()->selectPicture(at);
        QTRY_VERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
        // Aligned to the right of the page, and 100 points down the page.
        answerPositionWindow([](QDialog *d) {
            d->findChild<QComboBox *>(QStringLiteral("hFrom"))->setCurrentIndex(d->findChild<QComboBox *>(QStringLiteral("hFrom"))->findData(QStringLiteral("page")));
            d->findChild<QRadioButton *>(QStringLiteral("hByWord"))->setChecked(true);
            QComboBox *word = d->findChild<QComboBox *>(QStringLiteral("hAlignList"));
            word->setCurrentIndex(word->findData(QStringLiteral("right")));
            d->findChild<QComboBox *>(QStringLiteral("vFrom"))->setCurrentIndex(d->findChild<QComboBox *>(QStringLiteral("vFrom"))->findData(QStringLiteral("page")));
            d->findChild<QRadioButton *>(QStringLiteral("vByOffset"))->setChecked(true);
            d->findChild<QDoubleSpinBox *>(QStringLiteral("vOffset"))->setValue(100);
        });
        actionOf(w, "picture.sizePosition")->trigger();
        QRect now;
        QTRY_VERIFY((now = boxOf(pageOf(w, &scale), kRed)) != start);
        const QImage page = w.view()->pageImage(0, 816);
        QVERIFY2(std::abs(now.right() + 1 - page.width()) <= 2, qPrintable(QStringLiteral("%1 of %2").arg(now.right() + 1).arg(page.width())));
        QVERIFY2(std::abs(now.top() - 100 * scale) <= 2, qPrintable(QString::number(now.top())));
        QCOMPARE(now.size(), start.size());
        // Centered across the margins, 150 points from the top of the page.
        w.view()->selectPicture(at);
        QTRY_VERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
        answerPositionWindow([](QDialog *d) {
            d->findChild<QComboBox *>(QStringLiteral("hFrom"))->setCurrentIndex(d->findChild<QComboBox *>(QStringLiteral("hFrom"))->findData(QStringLiteral("margin")));
            QComboBox *word = d->findChild<QComboBox *>(QStringLiteral("hAlignList"));
            word->setCurrentIndex(word->findData(QStringLiteral("center")));
            d->findChild<QDoubleSpinBox *>(QStringLiteral("vOffset"))->setValue(150);
        });
        actionOf(w, "picture.sizePosition")->trigger();
        QTRY_VERIFY(boxOf(pageOf(w, &scale), kRed).top() != now.top());
        const QRect centered = boxOf(pageOf(w, &scale), kRed);
        const auto &margins = w.document()->flow().section(0).margins;
        const double pageWidth = page.width() / scale;
        const double middle = (margins.left() + (pageWidth - margins.right())) / 2 * scale;
        QVERIFY2(std::abs(centered.center().x() + 0.5 - middle) <= 2, qPrintable(QStringLiteral("%1 vs %2").arg(centered.center().x()).arg(middle)));
        QVERIFY2(std::abs(centered.top() - 150 * scale) <= 2, qPrintable(QString::number(centered.top())));
        // An absolute place across: 50 points further along moves the picture 50 points.
        w.view()->selectPicture(at);
        QTRY_VERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
        answerPositionWindow([](QDialog *d) {
            d->findChild<QRadioButton *>(QStringLiteral("hByOffset"))->setChecked(true);
            d->findChild<QDoubleSpinBox *>(QStringLiteral("hOffset"))->setValue(30);
        });
        actionOf(w, "picture.sizePosition")->trigger();
        QTRY_VERIFY(boxOf(pageOf(w, &scale), kRed).left() != centered.left());
        const QRect first = boxOf(pageOf(w, &scale), kRed);
        QVERIFY2(std::abs(first.left() - (margins.left() + 30) * scale) <= 2, qPrintable(QString::number(first.left())));
        w.view()->selectPicture(at);
        QTRY_VERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
        answerPositionWindow([](QDialog *d) { d->findChild<QDoubleSpinBox *>(QStringLiteral("hOffset"))->setValue(80); });
        actionOf(w, "picture.sizePosition")->trigger();
        QTRY_VERIFY(boxOf(pageOf(w, &scale), kRed).left() != first.left());
        QVERIFY2(std::abs(boxOf(pageOf(w, &scale), kRed).left() - first.left() - 50 * scale) <= 2, "50 points further");
        // One undo takes the whole of the last OK back.
        w.document()->undo();
        QTRY_COMPARE(boxOf(pageOf(w, &scale), kRed).left(), first.left());
    }

    // Move object with text: measured from the paragraph, the picture goes down when a line is put in above it; measured from the page, it stays.
    void moveObjectWithTextFollowsTheParagraph()
    {
        for (const bool moves : {true, false}) {
            int at = 0;
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1000, 700);
            w.show();
            w.setDocument(pictureDoc(&at), QString());
            w.view()->selectPicture(at);
            QTRY_VERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
            answerPositionWindow([moves](QDialog *d) {
                QCheckBox *box = d->findChild<QCheckBox *>(QStringLiteral("moveWithText"));
                QVERIFY(box->isChecked());   // (a picture measured from its paragraph moves with the text)
                if (!moves) box->setChecked(false);
                d->findChild<QDoubleSpinBox *>(QStringLiteral("vOffset"))->setValue(20);
            });
            actionOf(w, "picture.sizePosition")->trigger();
            double scale = 0;
            QTRY_VERIFY(boxOf(pageOf(w, &scale), kRed).top() > 0);
            const QRect before = boxOf(pageOf(w, &scale), kRed);
            PicturePosition place;
            QVERIFY(picturePositionAt(*w.document(), w.document()->story(), at, &place));
            QCOMPARE(place.movesWithText(), moves);
            QTextCursor c(w.document()->story());
            c.setPosition(0);
            c.insertText(QStringLiteral("A line put in above the picture.\n\nAnd another one.\n\n"));
            const int moved = at + int(QStringLiteral("A line put in above the picture.\n\nAnd another one.\n\n").size());
            QVERIFY(isPictureAt(w.document()->story(), moved));
            const QRect after = boxOf(pageOf(w, &scale), kRed);
            if (moves) QVERIFY2(after.top() > before.top() + 10 * scale, "the picture went down with the text");
            else QCOMPARE(after.top(), before.top());
        }
    }

    // OK with nothing edited changes nothing: the boxes show tenths of a point, the file holds more, and the document stays unmodified with the file's own number kept.
    void anUntouchedOkChangesNothing()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("exact.docx"));
        // 1 cm across and 2.5 cm down, both from the page (28.3464... and 70.8661... points).
        QVERIFY(writeFile(path, anchoredDocx("<wp:positionH relativeFrom=\"page\"><wp:posOffset>360000</wp:posOffset></wp:positionH>", "<wp:positionV relativeFrom=\"page\"><wp:posOffset>900000</wp:posOffset></wp:positionV>")));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        QVERIFY(w.openFile(path));
        QTRY_VERIFY(w.document());
        const int at = firstPictureIn(w.document()->story());
        QVERIFY(at >= 0);
        QVERIFY(!w.isModified());
        w.view()->selectPicture(at);
        QTRY_VERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
        answerPositionWindow([](QDialog *) {});
        actionOf(w, "picture.sizePosition")->trigger();
        QVERIFY(!w.isModified());
        QVERIFY(!w.document()->canUndo());
        PicturePosition got;
        QVERIFY(picturePositionAt(*w.document(), w.document()->story(), at, &got));
        QCOMPARE(got.hOffset, 360000.0 / 12700.0);
        QCOMPARE(got.vOffset, 900000.0 / 12700.0);
        // Typing a number in the box does set it.
        w.view()->selectPicture(at);
        answerPositionWindow([](QDialog *d) { d->findChild<QDoubleSpinBox *>(QStringLiteral("hOffset"))->setValue(40); });
        actionOf(w, "picture.sizePosition")->trigger();
        QVERIFY(w.isModified());
        QVERIFY(picturePositionAt(*w.document(), w.document()->story(), at, &got));
        QCOMPARE(got.hOffset, 40.0);
        QCOMPARE(got.vOffset, 900000.0 / 12700.0);
    }

    // An axis the window cannot show (an offset as a share of the page) says "as in the file", is not rewritten by a change elsewhere in the window, and is written once the person picks an offset.
    void anAxisTheWindowCannotShowStaysAsInTheFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("percent.docx"));
        QVERIFY(writeFile(path, anchoredDocx("<wp:positionH relativeFrom=\"page\"><wp:pctPosHOffset>25000</wp:pctPosHOffset></wp:positionH>", "<wp:positionV relativeFrom=\"page\"><wp:posOffset>254000</wp:posOffset></wp:positionV>")));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        QVERIFY(w.openFile(path));
        QTRY_VERIFY(w.document());
        const int at = firstPictureIn(w.document()->story());
        QVERIFY(at >= 0);
        w.view()->selectPicture(at);
        QTRY_VERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
        // Only "Relative to" of the other axis, and Lock anchor, are changed: the share of the page stays, with the way it is measured.
        answerPositionWindow([](QDialog *d) {
            QRadioButton *file = d->findChild<QRadioButton *>(QStringLiteral("hByFile"));
            QVERIFY(file && file->isChecked());
            QVERIFY(!d->findChild<QComboBox *>(QStringLiteral("hFrom"))->isEnabled());
            QVERIFY(!d->findChild<QDoubleSpinBox *>(QStringLiteral("hOffset"))->isEnabled());
            QVERIFY(!d->findChild<QRadioButton *>(QStringLiteral("vByFile"))->isVisibleTo(d));
            d->findChild<QCheckBox *>(QStringLiteral("lockAnchor"))->setChecked(true);
            // (A choice made behind the disabled box, as a stray signal would, is not taken either.)
            QComboBox *from = d->findChild<QComboBox *>(QStringLiteral("hFrom"));
            from->setCurrentIndex(from->findData(QStringLiteral("margin")));
        });
        actionOf(w, "picture.sizePosition")->trigger();
        const QString out = dir.filePath(QStringLiteral("percent-out.docx"));
        QVERIFY(w.saveTo(out));
        QString xml = partOf(out, QStringLiteral("/word/document.xml"));
        QVERIFY2(xml.contains(QStringLiteral("pctPosHOffset>25000<")), qPrintable(xml.mid(xml.indexOf(QStringLiteral("positionH")), 300)));
        QVERIFY(xml.contains(QStringLiteral("locked=\"1\"")));
        // The change of what it is measured from, asked of the core on an axis read as "as in the file", leaves the axis as the file has it.
        PicturePosition place;
        QVERIFY(picturePositionAt(*w.document(), w.document()->story(), at, &place));
        QVERIFY(place.hAsInFile && !place.vAsInFile);
        place.hFrom = QStringLiteral("margin");
        QVERIFY(!setPicturePosition(*w.document(), at, place));
        QVERIFY(w.saveTo(out));
        QVERIFY(partOf(out, QStringLiteral("/word/document.xml")).contains(QStringLiteral("relativeFrom=\"page\"><wp:pctPosHOffset>25000<")));
        // Picking an offset for it writes the offset.
        w.view()->selectPicture(at);
        answerPositionWindow([](QDialog *d) {
            d->findChild<QRadioButton *>(QStringLiteral("hByOffset"))->setChecked(true);
            QVERIFY(d->findChild<QComboBox *>(QStringLiteral("hFrom"))->isEnabled());
            d->findChild<QDoubleSpinBox *>(QStringLiteral("hOffset"))->setValue(10);
        });
        actionOf(w, "picture.sizePosition")->trigger();
        QVERIFY(w.saveTo(out));
        xml = partOf(out, QStringLiteral("/word/document.xml"));
        QVERIFY(!xml.contains(QStringLiteral("pctPosHOffset")));
        QVERIFY(xml.contains(QStringLiteral("<wp:posOffset>127000<")));
    }

    // Move object with text ticked off (or on) keeps the picture where it is on the page: the offset is made again for the new base.
    void moveObjectWithTextKeepsThePictureWhereItIs()
    {
        for (const bool start : {true, false}) {
            int at = 0;
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1000, 700);
            w.show();
            w.setDocument(pictureDoc(&at), QString());
            PicturePosition place;
            QVERIFY(picturePositionAt(*w.document(), w.document()->story(), at, &place));
            place.vOffset = 30;
            if (!start) place.vFrom = QStringLiteral("page");
            QVERIFY(setPicturePosition(*w.document(), at, place));
            w.view()->selectPicture(at);
            QTRY_VERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
            QRectF was;
            QTRY_VERIFY(w.view()->pictureOnPage(at, &was));
            answerPositionWindow([start](QDialog *d) { d->findChild<QCheckBox *>(QStringLiteral("moveWithText"))->setChecked(!start); });
            actionOf(w, "picture.sizePosition")->trigger();
            QVERIFY(picturePositionAt(*w.document(), w.document()->story(), at, &place));
            QCOMPARE(place.movesWithText(), !start);
            QRectF now;
            QVERIFY(w.view()->pictureOnPage(at, &now));
            QVERIFY2(std::abs(now.top() - was.top()) < 0.01 && std::abs(now.left() - was.left()) < 0.01, qPrintable(QStringLiteral("%1 vs %2").arg(now.top()).arg(was.top())));
            // One undo takes all of it back.
            w.document()->undo();
            QVERIFY(picturePositionAt(*w.document(), w.document()->story(), at, &place));
            QCOMPARE(place.movesWithText(), start);
            QCOMPARE(place.vOffset, 30.0);
        }
    }

    // Allow overlap and Layout in table cell are not in the window (the layout does not act on them); what a file says of them stays through an OK, here with another switch changed.
    void allowOverlapAndLayoutInCellStayInTheFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("flags.docx"));
        QVERIFY(writeFile(path, anchoredDocx("<wp:positionH relativeFrom=\"page\"><wp:posOffset>254000</wp:posOffset></wp:positionH>", "<wp:positionV relativeFrom=\"page\"><wp:posOffset>254000</wp:posOffset></wp:positionV>",
                                              "locked=\"0\" layoutInCell=\"0\" allowOverlap=\"0\"")));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        QVERIFY(w.openFile(path));
        QTRY_VERIFY(w.document());
        const int at = firstPictureIn(w.document()->story());
        QVERIFY(at >= 0);
        w.view()->selectPicture(at);
        QTRY_VERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
        answerPositionWindow([](QDialog *d) {
            QVERIFY(!d->findChild<QCheckBox *>(QStringLiteral("allowOverlap")));
            QVERIFY(!d->findChild<QCheckBox *>(QStringLiteral("layoutInCell")));
            d->findChild<QCheckBox *>(QStringLiteral("lockAnchor"))->setChecked(true);
        });
        actionOf(w, "picture.sizePosition")->trigger();
        const QString out = dir.filePath(QStringLiteral("flags-out.docx"));
        QVERIFY(w.saveTo(out));
        const QString xml = partOf(out, QStringLiteral("/word/document.xml"));
        QVERIFY(xml.contains(QStringLiteral("locked=\"1\"")));
        QVERIFY(xml.contains(QStringLiteral("allowOverlap=\"0\"")));
        QVERIFY(xml.contains(QStringLiteral("layoutInCell=\"0\"")));
    }

    // A picture set at a place in a header, a footer, or a note: the window opens for it, and the right-click menu and the Menu key give the object menu there as they do in the text.
    void theWindowAndTheMenuWorkForAPictureInTheHeader()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("header.docx"));
        QVERIFY(writeFile(path, anchoredDocx("<wp:positionH relativeFrom=\"page\"><wp:posOffset>254000</wp:posOffset></wp:positionH>", "<wp:positionV relativeFrom=\"page\"><wp:posOffset>254000</wp:posOffset></wp:positionV>",
                                              "locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\"", Where::Header)));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        QVERIFY(w.openFile(path));
        QTRY_VERIFY(w.document());
        w.view()->paginateAll();
        QVERIFY(w.view()->enterHeaderFooter(0, false, true));
        w.refreshNow();
        QTextDocument *story = w.view()->headerFooterEdit().story;
        QVERIFY(story);
        const int at = firstPictureIn(story);
        QVERIFY(at >= 0);
        w.view()->selectSidePicture(at);
        QCOMPARE(w.view()->selectedPictureForCommands(), at);
        w.refreshNow();
        QVERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
        // The window: opens, and what it sets is set on the picture of the header.
        const QRect red0 = boxOf(w.view()->pageImage(0, 816), kRed);
        QVERIFY(!red0.isEmpty());
        bool opened = false;
        answerPositionWindow([&opened](QDialog *d) {
            opened = true;
            d->findChild<QRadioButton *>(QStringLiteral("hByOffset"))->setChecked(true);
            d->findChild<QDoubleSpinBox *>(QStringLiteral("hOffset"))->setValue(50);
        });
        actionOf(w, "picture.sizePosition")->trigger();
        QVERIFY2(opened, "the window came up");
        PicturePosition got;
        QVERIFY(picturePositionAt(*w.document(), story, at, &got));
        QCOMPARE(got.hOffset, 50.0);
        const QRect red1 = boxOf(w.view()->pageImage(0, 816), kRed);
        // (The header draws it at its place: 30 points further along, at 816 pixels for 612 points.)
        QVERIFY2(std::abs((red1.left() - red0.left()) - 30 * 816.0 / 612.0) <= 2, qPrintable(QString::number(red1.left() - red0.left())));
        QCOMPARE(red1.top(), red0.top());
        // The Menu key and a right click on the picture.
        w.view()->selectSidePicture(at);
        w.view()->setFocus();
        const Seen byKey = menuSeenWhile([&] { QTest::keyClick(w.view(), Qt::Key_Menu); });
        QVERIFY(byKey.opened);
        QVERIFY(byKey.actions.contains(actionOf(w, "picture.sizePosition")));
        // (The request a right click makes, with the picture picked.)
        const Seen byMouse = menuSeenWhile([&] {
            const QPoint at(100, 100);
            QContextMenuEvent ask(QContextMenuEvent::Mouse, at, w.view()->viewport()->mapToGlobal(at));
            QApplication::sendEvent(w.view()->viewport(), &ask);
        });
        QVERIFY(byMouse.opened);
        QVERIFY(byMouse.actions.contains(actionOf(w, "picture.sizePosition")));
        QVERIFY(byMouse.actions.contains(actionOf(w, "picture.order.front")));
    }

    // Lock anchor: set in the window, kept through Save and Open, and a place measured from something the window does not name is kept as it was.
    void theOptionsAndAnUnknownPlaceSurviveSaveAndOpen()
    {
        int at = 0;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        w.setDocument(pictureDoc(&at), QString());
        // A place the window has no entry for (a made-up measuring place the file may hold) is kept when only an option changes.
        PicturePosition odd;
        odd.hFrom = QStringLiteral("rightMargin");
        odd.hOffset = 12.5;
        QVERIFY(setPicturePosition(*w.document(), at, odd));
        w.view()->selectPicture(at);
        QTRY_VERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
        answerPositionWindow([](QDialog *d) {
            d->findChild<QCheckBox *>(QStringLiteral("lockAnchor"))->setChecked(true);
        });
        actionOf(w, "picture.sizePosition")->trigger();
        PicturePosition got;
        QTRY_VERIFY(picturePositionAt(*w.document(), w.document()->story(), at, &got) && got.lockAnchor);
        QCOMPARE(got.hFrom, QStringLiteral("rightMargin"));
        QCOMPARE(got.hOffset, 12.5);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("placed.docx"));
        QVERIFY(w.saveTo(path));
        WriteWindow back;
        back.setNotifier([](const QString &, const QString &) {});
        back.resize(1000, 700);
        back.show();
        QVERIFY(back.openFile(path));
        QTRY_VERIFY(back.document());
        int again = -1;
        for (int i = 0; i < back.document()->story()->characterCount(); ++i)
            if (isPictureAt(back.document()->story(), i)) again = i;
        QVERIFY(again >= 0);
        PicturePosition kept;
        QVERIFY(picturePositionAt(*back.document(), back.document()->story(), again, &kept));
        QCOMPARE(kept.hFrom, got.hFrom);
        QCOMPARE(kept.hOffset, got.hOffset);
        QCOMPARE(kept.vFrom, got.vFrom);
        QCOMPARE(kept.lockAnchor, true);
    }

    // Change Picture > From Clipboard: off while the clipboard holds no picture; with one, the picture is replaced where it is (the same box, the same wrap, the same alt text) in one step.
    void changePictureFromTheClipboard()
    {
        SKIP_UNLESS_OFFSCREEN();
        ClipboardGuard guard;
        int at = 0;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        w.setDocument(pictureDoc(&at), QString());
        QVERIFY(setPictureAltText(*w.document(), at, QStringLiteral("A red square")));
        double scale = 0;
        const QRect red = boxOf(pageOf(w, &scale), kRed);
        QVERIFY(!red.isEmpty());
        w.view()->selectPicture(at);
        QRectF wasOnPage;
        QVERIFY(w.view()->pictureOnPage(at, &wasOnPage));
        QApplication::clipboard()->setText(QStringLiteral("only words"));
        QTRY_VERIFY(actionOf(w, "picture.change")->isEnabled());
        QTRY_VERIFY(!actionOf(w, "picture.changeClipboard")->isEnabled());
        QImage blue(120, 80, QImage::Format_RGB32);   // (the shape the picture has: it keeps its size)
        blue.fill(kBlue);
        QApplication::clipboard()->setImage(blue);
        QTRY_VERIFY(actionOf(w, "picture.changeClipboard")->isEnabled());
        actionOf(w, "picture.changeClipboard")->trigger();
        QTRY_VERIFY(!boxOf(pageOf(w, &scale), kBlue).isEmpty());
        QVERIFY(boxOf(pageOf(w, &scale), kRed).isEmpty());
        // (the same box: its rectangle on the page, in points)
        QRectF nowOnPage;
        QVERIFY(w.view()->pictureOnPage(at, &nowOnPage));
        QVERIFY2(std::abs(nowOnPage.left() - wasOnPage.left()) < 0.5 && std::abs(nowOnPage.top() - wasOnPage.top()) < 0.5 && std::abs(nowOnPage.width() - wasOnPage.width()) < 0.5 && std::abs(nowOnPage.height() - wasOnPage.height()) < 0.5, "the same box");
        const PictureInfo info = pictureAt(*w.document(), w.document()->story(), at);
        QVERIFY(info.valid);
        QCOMPARE(info.wrap, PictureWrap::Square);
        QCOMPARE(info.alt, QStringLiteral("A red square"));
        QCOMPARE(info.width, 60.0);
        // One undo brings the first picture back.
        w.document()->undo();
        QTRY_VERIFY(!boxOf(pageOf(w, &scale), kRed).isEmpty());
        QVERIFY(boxOf(pageOf(w, &scale), kBlue).isEmpty());
    }

    // A picture on the clipboard that would be longer than a document takes (as a PNG) is refused with the words the picture file's route gives, and nothing changes.
    void aLargeClipboardPictureIsRefusedAsAFileIs()
    {
        SKIP_UNLESS_OFFSCREEN();
        ClipboardGuard guard;
        int at = 0;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        w.setDocument(pictureDoc(&at), QString());
        w.view()->selectPicture(at);
        QImage noise(4400, 4400, QImage::Format_RGB32);   // (noise does not pack: its PNG is about 58 MB, the limit 48)
        QRandomGenerator rng(7);
        rng.fillRange(reinterpret_cast<quint32 *>(noise.bits()), noise.sizeInBytes() / 4);
        QApplication::clipboard()->setImage(noise);
        QTRY_VERIFY(actionOf(w, "picture.changeClipboard")->isEnabled());
        actionOf(w, "picture.changeClipboard")->trigger();
        QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("That picture is too large to put in a document."));
        double scale = 0;
        QVERIFY(!boxOf(pageOf(w, &scale), kRed).isEmpty());   // (the picture is the one it was)
    }

    // A picture that was linked to a file and is changed (from the clipboard or from a file) is in the document and names no old link.
    void aChangedPictureNamesNoOldLink()
    {
        SKIP_UNLESS_OFFSCREEN();
        ClipboardGuard guard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("linked.docx"));
        QByteArray bytes = anchoredDocx("<wp:positionH relativeFrom=\"page\"><wp:posOffset>254000</wp:posOffset></wp:positionH>", "<wp:positionV relativeFrom=\"page\"><wp:posOffset>254000</wp:posOffset></wp:positionV>",
                                        "locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\"", Where::Body, true);
        QVERIFY(writeFile(path, bytes));
        QImage blue(80, 80, QImage::Format_RGB32);
        blue.fill(kBlue);
        QVERIFY(blue.save(dir.filePath(QStringLiteral("blue.png"))));
        for (const bool fromClipboard : {true, false}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1000, 700);
            w.show();
            QVERIFY(w.openFile(path));
            QTRY_VERIFY(w.document());
            QVERIFY(partOf(path, QStringLiteral("/word/document.xml")).contains(QStringLiteral("r:link=")));
            const int at = firstPictureIn(w.document()->story());
            QVERIFY(at >= 0);
            w.view()->selectPicture(at);
            if (fromClipboard) {
                QApplication::clipboard()->setImage(blue);
                QTRY_VERIFY(actionOf(w, "picture.changeClipboard")->isEnabled());
                actionOf(w, "picture.changeClipboard")->trigger();
            } else {
                const QString bluePath = dir.filePath(QStringLiteral("blue.png"));
                w.setPictureChooser([bluePath] { return bluePath; });
                QTRY_VERIFY(actionOf(w, "picture.change")->isEnabled());
                actionOf(w, "picture.change")->trigger();
            }
            QVERIFY(w.isModified());
            const QString out = dir.filePath(QStringLiteral("changed.docx"));
            QVERIFY(w.saveTo(out));
            const QString xml = partOf(out, QStringLiteral("/word/document.xml"));
            QVERIFY2(xml.contains(QStringLiteral("r:embed=")) && !xml.contains(QStringLiteral("r:link=")), qPrintable(xml.mid(xml.indexOf(QStringLiteral("<a:blip")), 200)));
        }
    }

    // The shared builder adds the entries a menu lacks (each once, in the program's own commands), leaves out what has no action, and says which entries those were.
    void theSharedBuilderAddsWhatAMenuLacks()
    {
        QMenu menu;
        QAction cut(QStringLiteral("Cut")), copy(QStringLiteral("Copy")), paste(QStringLiteral("Paste")), front(QStringLiteral("Front")), back(QStringLiteral("Back")), size(QStringLiteral("Size"));
        menu.addAction(&cut);
        QMenu *sub = menu.addMenu(QStringLiteral("Order"));
        sub->addAction(&front);   // (an entry under a submenu is there)
        ObjectMenuActions entries;
        entries.cut = &cut;
        entries.copy = &copy;
        entries.paste = &paste;
        entries.front = &front;
        entries.back = &back;
        entries.sizePosition = &size;
        const QStringList left = completeObjectMenu(&menu, entries);
        QCOMPARE(left, QStringList{QStringLiteral("format")});   // (no Bring Forward or Send Backward: not reported)
        const QList<QAction *> now = menu.actions();
        QCOMPARE(now.count(&cut), 1);
        QVERIFY(menuHasAction(&menu, &copy) && menuHasAction(&menu, &paste) && menuHasAction(&menu, &back) && menuHasAction(&menu, &size));
        QCOMPARE(sub->actions().size(), 1);   // (the front entry was not added a second time)
        QCOMPARE(completeObjectMenu(&menu, entries), QStringList{QStringLiteral("format")});
        QCOMPARE(menu.actions().size(), now.size());   // (a second call adds nothing)
    }

    // With JO_K_DIR set: files of the Position window's results (a picture in the text, in a right-to-left paragraph, and in a table cell), saved as .docx and .odt for another program to read; skipped otherwise.
    void positionResultsForAnotherProgram()
    {
        const QString out = qEnvironmentVariable("JO_K_DIR");
        if (out.isEmpty()) QSKIP("JO_K_DIR is not set");
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        struct Case {
            const char *name;
            Where where;
            bool rtl;
        };
        for (const Case &c : {Case{"plain", Where::Body, false}, Case{"rtl", Where::Body, true}, Case{"cell", Where::Cell, false}}) {
            const QString path = dir.filePath(QStringLiteral("in-%1.docx").arg(QLatin1String(c.name)));
            QVERIFY(writeFile(path, anchoredDocx("<wp:positionH relativeFrom=\"column\"><wp:posOffset>0</wp:posOffset></wp:positionH>", "<wp:positionV relativeFrom=\"paragraph\"><wp:posOffset>0</wp:posOffset></wp:positionV>",
                                                  "locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\"", c.where, false, c.rtl)));
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1000, 700);
            w.show();
            QVERIFY(w.openFile(path));
            QTRY_VERIFY(w.document());
            const int at = firstPictureIn(w.document()->story());
            QVERIFY(at >= 0);
            w.view()->selectPicture(at);
            QTRY_VERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
            // 100 points from the page's left edge, and 150 from its top.
            answerPositionWindow([](QDialog *d) {
                d->findChild<QComboBox *>(QStringLiteral("hFrom"))->setCurrentIndex(d->findChild<QComboBox *>(QStringLiteral("hFrom"))->findData(QStringLiteral("page")));
                d->findChild<QRadioButton *>(QStringLiteral("hByOffset"))->setChecked(true);
                d->findChild<QDoubleSpinBox *>(QStringLiteral("hOffset"))->setValue(100);
                d->findChild<QComboBox *>(QStringLiteral("vFrom"))->setCurrentIndex(d->findChild<QComboBox *>(QStringLiteral("vFrom"))->findData(QStringLiteral("page")));
                d->findChild<QDoubleSpinBox *>(QStringLiteral("vOffset"))->setValue(150);
            });
            actionOf(w, "picture.sizePosition")->trigger();
            QRectF ours;
            QTRY_VERIFY(w.view()->pictureOnPage(at, &ours));
            qInfo("K %s ours left=%.2f top=%.2f", c.name, ours.left(), ours.top());
            QVERIFY(w.saveTo(QDir(out).filePath(QStringLiteral("%1.docx").arg(QLatin1String(c.name)))));
            QVERIFY(w.saveTo(QDir(out).filePath(QStringLiteral("%1.odt").arg(QLatin1String(c.name)))));
        }
    }

    // With JO_SHOT_DIR set: the menu of a picture and the Size and Position window, for looking at; skipped otherwise.
    void pictureOfTheMenuAndTheWindow()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });   // (the theme the run started with)
        int at = 0;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        w.setDocument(pictureDoc(&at), QString());
        QRectF box;
        QTRY_VERIFY(w.view()->pictureRect(at, &box));
        const Seen seen = menuSeenWhile([&] { rightClick(w.view()->viewport(), box.center().toPoint()); }, dir + QStringLiteral("/write-object-menu.png"));
        QVERIFY(seen.opened);
        QTRY_VERIFY(actionOf(w, "picture.sizePosition")->isEnabled());
        answerPositionWindow([dir](QDialog *d) { d->grab().save(dir + QStringLiteral("/write-size-and-position.png")); }, false);
        actionOf(w, "picture.sizePosition")->trigger();
        QTRY_VERIFY(QFileInfo::exists(dir + QStringLiteral("/write-size-and-position.png")));
    }
};

QTEST_MAIN(ObjectMenuTests)
#include "tst_write_objmenu.moc"
