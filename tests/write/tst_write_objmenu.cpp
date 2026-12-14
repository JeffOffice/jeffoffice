// JeffWrite's menu of a picture, shape, or text box, its Size and Position window (the Position tab), and Change Picture > From Clipboard. Each document is built here from a few lines
// of XML and a picture made in code; the places are read off the pages drawn in the same run.

#include "../isolatesettings.h"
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
#include <QContextMenuEvent>
#include <QDialog>
#include <QFileInfo>
#include <QMenu>
#include <QMimeData>
#include <QScopeGuard>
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
            QComboBox *word = d->findChild<QComboBox *>(QStringLiteral("hWord"));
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
            QComboBox *word = d->findChild<QComboBox *>(QStringLiteral("hWord"));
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

    // Lock anchor, Allow overlap, and Layout in table cell: each set in the window, kept through Save and Open, and a place measured from something the window does not name is kept as it was.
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
            d->findChild<QCheckBox *>(QStringLiteral("allowOverlap"))->setChecked(false);
            d->findChild<QCheckBox *>(QStringLiteral("layoutInCell"))->setChecked(false);
        });
        actionOf(w, "picture.sizePosition")->trigger();
        PicturePosition got;
        QTRY_VERIFY(picturePositionAt(*w.document(), w.document()->story(), at, &got) && got.lockAnchor);
        QVERIFY(!got.allowOverlap);
        QVERIFY(!got.layoutInCell);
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
        QCOMPARE(kept.allowOverlap, false);
        QCOMPARE(kept.layoutInCell, false);
    }
};

QTEST_MAIN(ObjectMenuTests)
#include "tst_write_objmenu.moc"
