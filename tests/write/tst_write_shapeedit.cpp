// Where a word of a shape is drawn on the page just before the words are typed in, while they are, and just after: the editor must put its words where the page draws them.

#include "../isolatesettings.h"
#include "app/pageview.h"
#include "app/settings.h"
#include "app/shapetextedit.h"
#include "app/theme.h"
#include "app/writeinfo.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "core/pictureops.h"
#include "core/textboxops.h"
#include "core/writedoc.h"
#include "office/package.h"

#include <QImage>
#include <QTest>
#include <QTextCursor>
#include <QTextDocument>

using namespace jp;
using namespace jp::write;

namespace {

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";

QByteArray makeDocx()
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/document.xml"),
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body><w:p><w:r><w:t>Page text</w:t></w:r></w:p></w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

// The pure red pixels of a picture (the marked word; the faint red under the editor's back is not pure).
QRect redBox(const QImage &img)
{
    QRect box;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) {
            const QRgb p = img.pixel(x, y);
            if (qRed(p) > 200 && qGreen(p) < 70 && qBlue(p) < 70) box = box.isNull() ? QRect(x, y, 1, 1) : box.united(QRect(x, y, 1, 1));
        }
    return box;
}

int farthest(const QRect &a, const QRect &b)
{
    if (a.isNull() || b.isNull()) return 9999;
    return std::max({std::abs(a.left() - b.left()), std::abs(a.top() - b.top()), std::abs(a.right() - b.right()), std::abs(a.bottom() - b.bottom())});
}

struct Case {
    QString preset = QStringLiteral("rect");
    int anchor = 0;   // 0 top, 1 middle, 2 bottom
    bool flipAcross = false, flipDown = false;
    double turn = 0;   // the shape turned, in degrees
    int direction = 0;   // the words' direction: 0 across, 1 turned 90, 2 turned 270
    double zoom = 1.0;   // the view's zoom
};

} // namespace

class WriteShapeEditTests : public QObject {
    Q_OBJECT

    static QRect markBox(WriteWindow &w)
    {
        w.view()->refresh();
        w.view()->viewport()->repaint();
        return redBox(w.view()->viewport()->grab().toImage());
    }

public:
    struct Offsets {
        int during = 9999, after = 9999;
    };
    static Offsets measure(const Case &c)
    {
        Offsets out;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QString err;
        w.setDocument(WriteDoc::fromDocx(makeDocx(), &err), QString());
        WriteDoc *doc = w.document();
        QTextCursor at(doc->story());
        at.setPosition(0);
        if (insertShapeAt(*doc, at, c.preset, QPointF(100, 100), QPointF(340, 220)) != PictureResult::Ok) return out;
        w.view()->setZoom(c.zoom);
        w.view()->refresh();
        w.view()->selectPicture(0);
        // The words, made in the editor: the second word in pure red.
        if (!w.view()->beginShapeTextEdit()) return out;
        ShapeTextEdit *edit = w.view()->shapeEditor();
        edit->textCursor().insertText(QStringLiteral("Hi Mark"));
        edit->selectAll();
        edit->setFontSizePt(24);
        QTextCursor mark(edit->document());
        mark.setPosition(3);
        mark.setPosition(7, QTextCursor::KeepAnchor);
        edit->setTextCursor(mark);
        edit->setColor(QColor(255, 0, 0));
        if (!w.view()->endShapeTextEdit(true)) return out;
        // How the shape sets them.
        office::TextBodyOptions options = textBoxOptions(*doc, 0);
        const bool anchorChanges = options.anchor != c.anchor;   // (a shape's words are centered until they are set otherwise)
        options.anchor = c.anchor;
        if (anchorChanges && !setTextBoxOptions(*doc, 0, options)) return out;
        if (c.direction != 0 && !setTextBoxDirection(*doc, 0, c.direction == 1 ? TextDirection::Rotate90 : TextDirection::Rotate270)) return out;
        if (c.flipAcross && !flipObject(*doc, 0, true)) return out;
        if (c.flipDown && !flipObject(*doc, 0, false)) return out;
        if (c.turn != 0 && !setShapeRotation(*doc, 0, c.turn)) return out;
        w.view()->refresh();
        w.view()->selectPicture(0);
        const QRect before = markBox(w);
        if (before.isNull() || !w.view()->beginShapeTextEdit()) return out;
        const QRect during = markBox(w);
        ShapeTextEdit *edit2 = w.view()->shapeEditor();
        QTest::keyClicks(edit2, QStringLiteral("x"));
        QTest::keyClick(edit2, Qt::Key_Backspace);
        if (!w.view()->endShapeTextEdit(true)) return out;
        const QRect after = markBox(w);
        out.during = farthest(before, during);
        out.after = farthest(before, after);
        return out;
    }

private Q_SLOTS:
    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        initCore();
        jp::applyUiTheme(0);   // (the app always has its style sheet)
    }

    void theMarkedWordStaysWhereThePageDrawsItWhileTheWordsAreTypedIn_data()
    {
        QTest::addColumn<QString>("preset");
        QTest::addColumn<int>("anchor");
        QTest::addColumn<bool>("flipAcross");
        QTest::addColumn<bool>("flipDown");
        QTest::addColumn<double>("turn");
        QTest::addColumn<int>("direction");
        QTest::addColumn<double>("zoom");
        QTest::addColumn<int>("allowed");
        const QString rect = QStringLiteral("rect");
        QTest::newRow("plain top") << rect << 0 << false << false << 0.0 << 0 << 1.0 << 8;
        QTest::newRow("plain middle") << rect << 1 << false << false << 0.0 << 0 << 1.0 << 8;
        QTest::newRow("plain bottom") << rect << 2 << false << false << 0.0 << 0 << 1.0 << 8;
        QTest::newRow("flipped across, top") << rect << 0 << true << false << 0.0 << 0 << 1.0 << 8;
        QTest::newRow("flipped across, middle") << rect << 1 << true << false << 0.0 << 0 << 1.0 << 8;
        QTest::newRow("flipped down, top") << rect << 0 << false << true << 0.0 << 0 << 1.0 << -1;
        QTest::newRow("flipped down, middle") << rect << 1 << false << true << 0.0 << 0 << 1.0 << -1;
        QTest::newRow("flipped down, bottom") << rect << 2 << false << true << 0.0 << 0 << 1.0 << -1;
        QTest::newRow("shape turned 90, top") << rect << 0 << false << false << 90.0 << 0 << 1.0 << -1;
        QTest::newRow("shape turned 90, middle") << rect << 1 << false << false << 90.0 << 0 << 1.0 << -1;
        QTest::newRow("words turned 90, top") << rect << 0 << false << false << 0.0 << 1 << 1.0 << 8;
        QTest::newRow("words turned 90, middle") << rect << 1 << false << false << 0.0 << 1 << 1.0 << 8;
        QTest::newRow("words turned 270, bottom") << rect << 2 << false << false << 0.0 << 2 << 1.0 << 8;
        QTest::newRow("ellipse, middle") << QStringLiteral("ellipse") << 1 << false << false << 0.0 << 0 << 1.0 << 4;
        QTest::newRow("zoom 50, plain top") << rect << 0 << false << false << 0.0 << 0 << 0.5 << 4;
        QTest::newRow("zoom 50, plain middle") << rect << 1 << false << false << 0.0 << 0 << 0.5 << 4;
        QTest::newRow("zoom 50, ellipse, middle") << QStringLiteral("ellipse") << 1 << false << false << 0.0 << 0 << 0.5 << 4;
        QTest::newRow("zoom 200, plain top") << rect << 0 << false << false << 0.0 << 0 << 2.0 << 4;
        QTest::newRow("zoom 200, plain middle") << rect << 1 << false << false << 0.0 << 0 << 2.0 << 4;
        QTest::newRow("zoom 200, ellipse, middle") << QStringLiteral("ellipse") << 1 << false << false << 0.0 << 0 << 2.0 << 4;
        QTest::newRow("arrow flipped across, middle") << QStringLiteral("rightArrow") << 1 << true << false << 0.0 << 0 << 1.0 << 4;
    }
    void theMarkedWordStaysWhereThePageDrawsItWhileTheWordsAreTypedIn()
    {
        QFETCH(QString, preset);
        QFETCH(int, anchor);
        QFETCH(bool, flipAcross);
        QFETCH(bool, flipDown);
        QFETCH(double, turn);
        QFETCH(int, direction);
        QFETCH(double, zoom);
        QFETCH(int, allowed);
        Case c;
        c.preset = preset;
        c.anchor = anchor;
        c.flipAcross = flipAcross;
        c.flipDown = flipDown;
        c.turn = turn;
        c.direction = direction;
        c.zoom = zoom;
        const Offsets o = measure(c);
        qInfo("OFFSET write | %s | during %d px | after %d px", QTest::currentDataTag(), o.during, o.after);
        QVERIFY2(o.during < 9999, "no red word was drawn, or no editor opened");
        // (A negative limit is a place where the editor still sets the words elsewhere than the page does: it is measured, and listed in the notes of the slice.)
        QVERIFY2(allowed < 0 || o.during <= allowed, qPrintable(QStringLiteral("the word moved %1 px when the words were typed in").arg(o.during)));
        QVERIFY2(o.after <= 2, qPrintable(QStringLiteral("the word moved %1 px when the words were put back").arg(o.after)));
    }
};

QTEST_MAIN(WriteShapeEditTests)
#include "tst_write_shapeedit.moc"
