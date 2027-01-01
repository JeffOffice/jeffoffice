// Tests of what the Layout, References, Review, and View tabs, the outline, and the right-click menus add.

#include "../isolatesettings.h"
#include "../withdialog.h"
#include "io/blocklibrary.h"
#include "app/help.h"
#include "core/version.h"
#include "app/writeoutlineview.h"
#include "app/pagepaint.h"
#include "app/pageview.h"
#include "app/settings.h"
#include "app/stylearea.h"
#include "app/theme.h"
#include "app/ribbon.h"
#include "app/writeinfo.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/editops.h"
#include "core/fieldops.h"
#include "core/fonts.h"
#include "core/insertops.h"
#include "core/linkops.h"
#include "core/headerops.h"
#include "core/outlineops.h"
#include "core/pictureops.h"
#include "core/pagesetup.h"
#include "app/tabledialogs.h"
#include "app/framedialog.h"
#include "core/drawnitems.h"
#include "core/items.h"
#include "core/frameops.h"
#include "core/commentops.h"
#include "app/reviewpane.h"
#include "core/writeprops.h"
#include "core/trackpolicy.h"
#include "app/writedialogs.h"
#include "core/proofops.h"
#include "core/tableops.h"
#include "core/textexport.h"
#include "core/writedoc.h"
#include "app/widgets.h"

#include "office/package.h"
#include "io/zip.h"
#include <QAction>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QTextBrowser>
#include <QToolButton>
#include <QUrlQuery>
#include <QApplication>
#include <QFrame>
#include <QMouseEvent>
#include <QInputMethodEvent>
#include <QBuffer>
#include <QImage>
#include <QRegularExpression>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QTimer>
#include <QDockWidget>
#include <QDir>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QSignalSpy>
#include <QMenu>
#include <QPair>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QTest>
#include <QTextCursor>
#include <QSpinBox>
#include <QTreeWidget>

using namespace jp;
using namespace jp::write;

namespace {

// The ids (object names) of the commands in a menu and its submenus.
QStringList idsIn(const QMenu &menu)
{
    QStringList ids;
    for (QAction *a : menu.actions()) {
        if (a->menu()) ids += idsIn(*a->menu());
        else if (!a->isSeparator()) ids << a->objectName();
    }
    return ids;
}

QStringList titlesOf(const QMenu &menu)
{
    QStringList titles;
    for (QAction *a : menu.actions())
        if (a->menu()) titles << a->text();
    return titles;
}

QAction *find(const QMenu &menu, const QString &id)
{
    for (QAction *a : menu.actions()) {
        if (a->menu()) {
            if (QAction *in = find(*a->menu(), id)) return in;
        } else if (a->objectName() == id) {
            return a;
        }
    }
    return nullptr;
}

// A document of paragraphs: each text, with the heading level it is given (kBodyLevel for body text).
std::unique_ptr<WriteDoc> outlineDoc(const QList<QPair<QString, int>> &paragraphs)
{
    auto doc = WriteDoc::blank();
    QTextCursor c(doc->story());
    bool first = true;
    for (const auto &p : paragraphs) {
        if (!first) insertParagraph(*doc, c);
        first = false;
        insertText(*doc, c, p.first);
        if (p.second != kBodyLevel) applyParagraphStyle(*doc, c, QStringLiteral("Heading%1").arg(p.second + 1));
    }
    return doc;
}

// A picture file: a PNG of the size and color.
bool headerPictureFile(const QString &path, int width, int height, const QColor &color)
{
    QImage image(width, height, QImage::Format_ARGB32);
    image.fill(color);
    return image.save(path, "PNG");
}

QStringList texts(WriteDoc &doc)
{
    QStringList out;
    for (const OutlineRow &r : outlineRows(doc)) out << r.text;
    return out;
}

QList<int> levels(WriteDoc &doc)
{
    QList<int> out;
    for (const OutlineRow &r : outlineRows(doc)) out << r.level;
    return out;
}

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";

// A package of a document whose body is `body`, with `settings` (the inside of w:settings) in its settings part.
QByteArray makeDocx(const QByteArray &body, const QByteArray &settings)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QByteArray head("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n");
    w.addPart(QStringLiteral("/word/document.xml"), head + "<w:document " + kNs + "><w:body>" + body + "</w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    if (!settings.isEmpty()) {
        w.addPart(QStringLiteral("/word/settings.xml"), head + "<w:settings " + kNs + ">" + settings + "</w:settings>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("settings"), QStringLiteral("/word/settings.xml"));
    }
    return w.finish();
}

// A document whose header, or whose only endnote, holds the picture `side` under an Id that the document's own part uses for the picture `body` (none, when that is empty). The header's is set at a
// place on the page, and the endnote's is in line with the words.
QByteArray notePictureDocx(const QByteArray &body, const QByteArray &side, bool header)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/"), type = QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.");
    const QByteArray head("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n");
    const QByteArray ns = QByteArray(kNs) + " xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\""
                                            " xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"";
    auto drawing = [](bool placed) {
        const QByteArray size = "cx=\"1270000\" cy=\"635000\"", open = "distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"";
        const QByteArray graphic = "<wp:docPr id=\"1\" name=\"P\"/><wp:cNvGraphicFramePr/><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:pic><pic:nvPicPr>"
                                   "<pic:cNvPr id=\"1\" name=\"P\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:embed=\"rId1\"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr>"
                                   "<a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext " + size + "/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic>";
        if (!placed) return "<w:r><w:drawing><wp:inline " + open + "><wp:extent " + size + "/>" + graphic + "</wp:inline></w:drawing></w:r>";
        return "<w:r><w:drawing><wp:anchor " + open + " simplePos=\"0\" relativeHeight=\"1\" behindDoc=\"0\" locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\"><wp:simplePos x=\"0\" y=\"0\"/>"
               "<wp:positionH relativeFrom=\"page\"><wp:posOffset>1270000</wp:posOffset></wp:positionH><wp:positionV relativeFrom=\"page\"><wp:posOffset>317500</wp:posOffset></wp:positionV><wp:extent " + size +
               "/><wp:wrapNone/>" + graphic + "</wp:anchor></w:drawing></w:r>";
    };
    const QString document = QStringLiteral("/word/document.xml"), part = header ? QStringLiteral("/word/header1.xml") : QStringLiteral("/word/endnotes.xml");
    const QByteArray text = "<w:p><w:r><w:t>Words</w:t></w:r>" + (body.isEmpty() ? QByteArray() : drawing(false)) + (header ? QByteArray() : QByteArray("<w:r><w:endnoteReference w:id=\"2\"/></w:r>")) + "</w:p>";
    w.addPart(document, head + "<w:document " + ns + "><w:body>" + text + (header ? "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdSide\"/></w:sectPr>" : "") + "</w:body></w:document>", type + QStringLiteral("document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), document);
    w.addPart(part,
              header ? head + "<w:hdr " + ns + "><w:p>" + drawing(true) + "<w:r><w:t>Head</w:t></w:r></w:p></w:hdr>"
                     : head + "<w:endnotes " + ns + "><w:endnote w:id=\"2\"><w:p><w:r><w:endnoteRef/></w:r>" + drawing(false) + "</w:p></w:endnote></w:endnotes>",
              type + (header ? QStringLiteral("header+xml") : QStringLiteral("endnotes+xml")));
    w.addRelationshipWithId(document, QStringLiteral("rIdSide"), rel + (header ? QStringLiteral("header") : QStringLiteral("endnotes")), part);
    if (!body.isEmpty()) {
        w.addPart(QStringLiteral("/word/media/image1.png"), body, QStringLiteral("image/png"));
        w.addRelationshipWithId(document, QStringLiteral("rId1"), rel + QStringLiteral("image"), QStringLiteral("/word/media/image1.png"));
    }
    w.addPart(QStringLiteral("/word/media/image2.png"), side, QStringLiteral("image/png"));
    w.addRelationshipWithId(part, QStringLiteral("rId1"), rel + QStringLiteral("image"), QStringLiteral("/word/media/image2.png"));
    return w.finish();
}

QByteArray settingsXml(const QByteArray &zip)
{
    office::Package p;
    p.read(zip);
    return p.part(QStringLiteral("/word/settings.xml"));
}

// A narrow page of long words (so that many lines break inside a word when hyphenation is on).
std::unique_ptr<WriteDoc> narrowDoc(const QByteArray &settings)
{
    QByteArray text;
    for (int i = 0; i < 30; ++i) text += i % 3 == 0 ? "extraordinarily " : i % 3 == 1 ? "indistinguishable " : "unquestionably ";
    const QByteArray sect = "<w:sectPr><w:pgSz w:w=\"2400\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"720\" w:bottom=\"1440\" w:left=\"720\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    QString err;
    return WriteDoc::fromDocx(makeDocx("<w:p><w:r><w:t xml:space=\"preserve\">" + text + "</w:t></w:r></w:p>" + sect, settings), &err);
}

// A page wide enough for each word of a line, its words in capitals (so that a line ends inside a word only where the word is hyphenated).
std::unique_ptr<WriteDoc> capsDoc(const QByteArray &settings)
{
    QByteArray text;
    for (int i = 0; i < 30; ++i) text += i % 3 == 0 ? "EXTRAORDINARILY " : i % 3 == 1 ? "INDISTINGUISHABLE " : "UNQUESTIONABLY ";
    const QByteArray sect = "<w:sectPr><w:pgSz w:w=\"6000\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"720\" w:bottom=\"1440\" w:left=\"720\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    QString err;
    return WriteDoc::fromDocx(makeDocx("<w:p><w:r><w:t xml:space=\"preserve\">" + text + "</w:t></w:r></w:p>" + sect, settings), &err);
}

QByteArray bluePng()
{
    QImage image(40, 20, QImage::Format_ARGB32);
    image.fill(Qt::blue);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return png;
}

// The positions of the pictures of the story, in order.
QList<int> picturePositions(WriteDoc &doc)
{
    QList<int> out;
    for (int p = 0; p + 1 < doc.story()->characterCount(); ++p)
        if (isPictureAt(doc.story(), p)) out << p;
    return out;
}

// The heights (w:relativeHeight) of the pictures the file holds, in the order of the text.
QList<qint64> pictureHeights(const QByteArray &docx)
{
    office::Package p;
    p.read(docx);
    const QString xml = QString::fromUtf8(p.part(QStringLiteral("/word/document.xml")));
    QList<qint64> out;
    auto it = QRegularExpression(QStringLiteral("relativeHeight=\"([0-9]+)\"")).globalMatch(xml);
    while (it.hasNext()) out << it.next().captured(1).toLongLong();
    return out;
}

// The longest run of lines in a row that end inside a word (a hyphenated break), and how many lines there are.
QPair<int, int> hyphenRun(WriteDoc &doc)
{
    int run = 0, most = 0;
    const auto lines = doc.pager().lines(0);
    for (const auto &l : lines) {
        const QChar last = l.end > 0 ? doc.story()->characterAt(l.end - 1) : QChar(), next = doc.story()->characterAt(l.end);
        if (last.isLetter() && next.isLetter()) most = std::max(most, ++run);
        else run = 0;
    }
    return {most, int(lines.size())};
}

} // namespace

// ---- the style area (Draft and Outline views)
namespace {
const QByteArray kAreaStyles =
    "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Quote1\"><w:name w:val=\"Quote Style\"/><w:basedOn w:val=\"Normal\"/></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Long1\"><w:name w:val=\"An unusually long style name that cannot fit in a narrow strip\"/><w:basedOn w:val=\"Normal\"/></w:style>";

QByteArray areaPara(const char *style, const QString &text, const QByteArray &more = QByteArray())
{
    return "<w:p><w:pPr><w:pStyle w:val=\"" + QByteArray(style) + "\"/>" + more + "</w:pPr><w:r><w:t>" + text.toUtf8() + "</w:t></w:r></w:p>";
}

QByteArray areaCell(const QByteArray &paragraphs) { return "<w:tc><w:tcPr><w:tcW w:w=\"3000\" w:type=\"dxa\"/></w:tcPr>" + paragraphs + "</w:tc>"; }

std::unique_ptr<WriteDoc> areaDoc(const QByteArray &body)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QString main = QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.");
    w.addPart(QStringLiteral("/word/document.xml"), QByteArray("<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>", main + QStringLiteral("document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addPart(QStringLiteral("/word/styles.xml"), QByteArray("<w:styles ") + kNs + ">" + kAreaStyles + "</w:styles>", main + QStringLiteral("styles+xml"));
    w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("styles"), QStringLiteral("/word/styles.xml"));
    QString err;
    return WriteDoc::fromDocx(w.finish(), &err);
}

// The window with the document, in Draft view, with the style area `width` wide.
void draftWithStyleArea(WriteWindow &w, std::unique_ptr<WriteDoc> doc, int width)
{
    w.setNotifier([](const QString &, const QString &) {});
    w.resize(900, 700);
    w.setDocument(std::move(doc), QString());
    w.show();
    w.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&w));
    w.view()->setStyleAreaWidth(width);
    w.act(QStringLiteral("view.draft"))->trigger();
}

// Answers the dialog that opens (a modal one), looking every 20 ms for up to 400 tries: its title, and the name its box has, are noted, and it is closed.
struct DialogSeen {
    QString title, name;
    int tries = 0;
    bool seen = false;
};
void closeNextDialog(QObject *owner, DialogSeen *seen)
{
    auto *timer = new QTimer(owner);
    timer->setInterval(20);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, seen] {
        if (auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
            seen->seen = true;
            seen->title = dlg->windowTitle();
            if (auto *name = dlg->findChild<QLineEdit *>(QStringLiteral("styleName"))) seen->name = name->text();
            timer->stop();
            dlg->reject();
            timer->deleteLater();
        } else if (++seen->tries > 400) {
            timer->stop();
            timer->deleteLater();
        }
    });
    timer->start();
}

// A row of the strip as a click on it would reach it (the middle of its first line).
QPoint areaRowPoint(const StyleRow &row) { return QPoint(8, row.top + std::max(1, row.height / 2)); }

// Settles the event loop for a counted number of turns (what the strip schedules for later is done).
// Puts the style area's width setting back to hidden when a test ends, whichever way it ends.
struct StyleWidthReset {
    ~StyleWidthReset() { Settings::get().setValue(QStringLiteral("view/styleAreaWidth"), 0); }
};

void settleTurns(int turns = 12)
{
    for (int i = 0; i < turns; ++i) QCoreApplication::processEvents();
}
// ---------------------------------------------------------------- Frame window
// Answers the Frame window when it opens (looking every 20 ms for up to 400 tries): `inner` works in it, then OK (or Cancel) is pressed.
struct FrameAnswer {
    std::function<void(QDialog *)> inner;
    bool accept = true, seen = false;
    int tries = 0;
    QTimer timer;
    FrameAnswer(std::function<void(QDialog *)> work, bool ok = true) : inner(std::move(work)), accept(ok)
    {
        timer.setInterval(20);
        QObject::connect(&timer, &QTimer::timeout, &timer, [this] {
            if (auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                timer.stop();
                if (dlg->objectName() != QLatin1String("frameDialog")) {
                    dlg->reject();
                    return;
                }
                seen = true;
                inner(dlg);
                if (accept) dlg->accept();
                else dlg->reject();
            } else if (++tries > 400) {
                timer.stop();
            }
        });
        timer.start();
    }
};

QByteArray framedParagraph(const char *text, const QByteArray &attributes)
{
    return "<w:p><w:pPr><w:framePr " + attributes + "/></w:pPr><w:r><w:t>" + QByteArray(text) + "</w:t></w:r></w:p>";
}
QByteArray plainParagraph(const QByteArray &text) { return "<w:p><w:r><w:t xml:space=\"preserve\">" + text + "</w:t></w:r></w:p>"; }

std::unique_ptr<WriteDoc> frameDoc(const QByteArray &body)
{
    QString err;
    return WriteDoc::fromDocx(makeDocx(body, QByteArray()), &err);
}

QTextCursor paragraphsOf(WriteDoc &doc, int from, int to)
{
    QTextCursor c(doc.story());
    c.setPosition(doc.story()->findBlockByNumber(from).position());
    c.setPosition(doc.story()->findBlockByNumber(to).position() + 1, QTextCursor::KeepAnchor);
    return c;
}

office::wml::FrameProps frameAt(WriteDoc &doc, int n) { return frameOf(doc, doc.story()->findBlockByNumber(n)); }

QDoubleSpinBox *spinOf(QDialog *d, const char *name)
{
    auto *spin = d->findChild<QDoubleSpinBox *>(QLatin1String(name));
    if (!spin) QTest::qFail(name, __FILE__, __LINE__);
    return spin;
}
QComboBox *comboOf(QDialog *d, const char *name)
{
    auto *box = d->findChild<QComboBox *>(QLatin1String(name));
    if (!box) QTest::qFail(name, __FILE__, __LINE__);
    return box;
}
// Picks the entry whose data is `data`.
void choose(QDialog *d, const char *name, int data)
{
    QComboBox *box = comboOf(d, name);
    if (!box) return;
    const int at = box->findData(data);
    QVERIFY2(at >= 0, name);
    box->setCurrentIndex(at);
}
// Types a measure the way a person does: the text, then the end of the edit.
void typeMeasure(QDialog *d, const char *name, const QString &text)
{
    QDoubleSpinBox *spin = spinOf(d, name);
    if (!spin) return;
    spin->findChild<QLineEdit *>()->setText(text);
    spin->interpretText();
    QMetaObject::invokeMethod(spin, "editingFinished", Qt::DirectConnection);
}



// ---------------------------------------------------------------- What the page shows of a frame made in the window
// The box of the frame whose words are `words` on the first page (in the page's own coordinates), with the page's size and its margins.
struct FrameBox {
    bool found = false;
    QRectF rect;
    QSizeF page;
    QMarginsF margins;
    QVector<QRectF> lineRects;   // the lines of the text that is not in the frame, as the page lays them
};
FrameBox frameBoxOn(WriteDoc &doc, const QString &words)
{
    FrameBox out;
    const auto page = doc.pager().materialize(0);
    if (!page) return out;
    for (const auto &it : page->doc->pages[0]->items)
        if (const auto *t = dynamic_cast<const TextItem *>(it.get()))
            if (const Story *st = page->doc->story(t->storyId))
                if (st->doc->toPlainText().contains(words) && t->id.startsWith(QLatin1String("flow-object-"))) {
                    out.found = true;
                    out.rect = t->rect;
                }
    const flow::Section &sec = doc.flow().section(0);
    out.page = sec.pageSize();
    out.margins = sec.margins;
    const auto lines = doc.pager().lines(0);
    for (const auto &l : lines) out.lineRects.push_back(l.rect);
    return out;
}

QByteArray longText(const char *start) { return plainParagraph(QByteArray(start) + QByteArray(" words that go on and on").repeated(60)); }

// The lines of the text after the frame, as the page lays them: how many lie beside the frame (their rows overlap its rows), how many of those are shorter than the column (the text goes
// round the frame), and how many are as wide as the column and below it.
struct LinesBeside {
    int beside = 0, besideNarrow = 0, fullBelow = 0;
};
LinesBeside linesBesideFrame(WriteDoc &doc, const FrameBox &box)
{
    LinesBeside out;
    const double column = box.page.width() - box.margins.left() - box.margins.right();
    for (const auto &l : doc.pager().lines(0)) {
        if (l.block == 0) continue;   // (the frame's own paragraph is the first)
        const double top = l.rect.top() + box.margins.top(), bottom = l.rect.bottom() + box.margins.top();
        const bool narrow = l.rect.width() < column - 1;
        if (top < box.rect.bottom() - 1 && bottom > box.rect.top() + 1) {
            ++out.beside;
            if (narrow) ++out.besideNarrow;
        } else if (top >= box.rect.bottom() - 1 && !narrow) {
            ++out.fullBelow;
        }
    }
    return out;
}

QAction *actionIn(const QMenu &menu, const QString &id)
{
    for (QAction *a : menu.actions()) {
        if (a->menu()) {
            if (QAction *inner = actionIn(*a->menu(), id)) return inner;
        } else if (a->objectName() == id) {
            return a;
        }
    }
    return nullptr;
}

const QByteArray kBoxedStyle = "<w:style w:type=\"paragraph\" w:styleId=\"Boxed\"><w:name w:val=\"Boxed\"/><w:basedOn w:val=\"Normal\"/><w:pPr><w:framePr w:w=\"3000\" w:wrap=\"around\" w:hAnchor=\"margin\" w:vAnchor=\"text\" w:xAlign=\"left\"/></w:pPr></w:style>";
QByteArray boxedParagraph(const char *text) { return "<w:p><w:pPr><w:pStyle w:val=\"Boxed\"/></w:pPr><w:r><w:t>" + QByteArray(text) + "</w:t></w:r></w:p>"; }
std::unique_ptr<WriteDoc> styledFrameDoc(const QByteArray &body)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QByteArray head("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n");
    w.addPart(QStringLiteral("/word/document.xml"), head + "<w:document " + kNs + "><w:body>" + body + "</w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    const QByteArray styles = "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/></w:style>" + kBoxedStyle;
    w.addPart(QStringLiteral("/word/styles.xml"), head + "<w:styles " + kNs + ">" + styles + "</w:styles>", QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
    w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("styles"), QStringLiteral("/word/styles.xml"));
    QString err;
    return WriteDoc::fromDocx(w.finish(), &err);
}
// A paragraph that is a drop cap, as a file says it.
QByteArray dropCapParagraph(const char *text) { return framedParagraph(text, "w:dropCap=\"drop\" w:lines=\"3\" w:wrap=\"around\" w:vAnchor=\"text\" w:hAnchor=\"text\""); }


} // namespace

namespace {
// The place and whether the table wraps, as a document has them (by value).
struct PlaceSeen {
    bool found = false, wraps = false;
    flow::TableData::Place place;
};
} // namespace

class Tabs2Tests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void cleanupTestCase() { QVERIFY(jptest::settingsStayInTheRunsFolder()); }

    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        initCore();
    }

    void theMenuOnTextHasPasteOptionsAndLists()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QTextCursor c = w.view()->cursor();
        insertText(*w.document(), c, QStringLiteral("plain words"));
        w.view()->setCursor(c);
        w.refreshNow();
        QMenu menu;
        w.fillContextMenu(menu);
        const QStringList ids = idsIn(menu);
        QVERIFY(titlesOf(menu).contains(QStringLiteral("Paste Options")));
        for (const char *id : {"edit.paste", "edit.pasteMerge", "edit.pasteText", "para.bullets", "para.numbers", "insert.hyperlink"}) QVERIFY2(ids.contains(QString::fromLatin1(id)), id);
        // Away from a link, a field, and a note, the menu has nothing for them.
        for (const char *id : {"ctx.openLink", "ctx.editLink", "insert.removeHyperlink", "fields.update", "fields.toggleCode", "ctx.goToNote"}) QVERIFY2(!ids.contains(QString::fromLatin1(id)), id);
    }

    void theMenuOnALinkOpensEditsAndRemovesIt()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QStringList opened;
        w.setLinkOpener([&](const QString &address) { opened << address; });
        w.setLinkAsker([](const QString &) { return true; });
        QTextCursor c = w.view()->cursor();
        QVERIFY(insertHyperlink(*w.document(), c, QStringLiteral("https://example.com/a"), QString(), QString(), QStringLiteral("the site")));
        QTextCursor in(w.document()->story());
        in.setPosition(3);
        w.view()->setCursor(in);
        w.refreshNow();
        QMenu menu;
        w.fillContextMenu(menu);
        for (const char *id : {"ctx.openLink", "ctx.editLink", "insert.removeHyperlink"}) QVERIFY2(find(menu, QString::fromLatin1(id)), id);
        QVERIFY(!find(menu, QStringLiteral("insert.hyperlink")));
        find(menu, QStringLiteral("ctx.openLink"))->trigger();
        QCOMPARE(opened, QStringList{QStringLiteral("https://example.com/a")});
        find(menu, QStringLiteral("insert.removeHyperlink"))->trigger();
        QVERIFY(!hyperlinkAt(*w.document(), 3).valid());
    }

    void theMenuOnAFieldUpdatesAndShowsItsCode()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QTextCursor c = w.view()->cursor();
        QVERIFY(insertField(*w.document(), c, QStringLiteral("= 2 + 3")));
        QTextCursor in(w.document()->story());
        in.setPosition(1);
        w.view()->setCursor(in);
        w.refreshNow();
        QMenu menu;
        w.fillContextMenu(menu);
        for (const char *id : {"fields.update", "fields.toggleCode", "fields.lock", "fields.unlink"}) QVERIFY2(find(menu, QString::fromLatin1(id)), id);
        QVERIFY(find(menu, QStringLiteral("fields.update"))->isEnabled());
    }

    void theMenuOnAFootnoteMarkGoesToItsNote()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QTextCursor c = w.view()->cursor();
        insertText(*w.document(), c, QStringLiteral("body"));
        QVERIFY(insertFootnote(*w.document(), c));
        QTextCursor on(w.document()->story());
        on.setPosition(4);
        w.view()->setCursor(on);
        w.refreshNow();
        QMenu menu;
        w.fillContextMenu(menu);
        QAction *go = find(menu, QStringLiteral("ctx.goToNote"));
        QVERIFY(go);
        go->trigger();
        QTRY_VERIFY(w.view()->inNote());
    }

    // ---------------------------------------------------------------- Outline view
    void outlineRowsListEachParagraphWithItsLevel()
    {
        auto doc = outlineDoc({{"One", 0}, {"body", kBodyLevel}, {"Two", 1}});
        const QVector<OutlineRow> rows = outlineRows(*doc);
        QCOMPARE(rows.size(), 3);
        QCOMPARE(levels(*doc), (QList<int>{0, kBodyLevel, 1}));
        QCOMPARE(texts(*doc), (QStringList{"One", "body", "Two"}));
        QCOMPARE(outlineSubtreeEnd(rows, 0), 3);
        QCOMPARE(outlineSubtreeEnd(rows, 1), 2);
        QCOMPARE(outlineSubtreeEnd(rows, 2), 3);
    }

    void promotingAndDemotingMovesAHeadingAndWhatIsUnderIt()
    {
        auto doc = outlineDoc({{"A", 0}, {"B", 1}, {"C", 2}, {"body", kBodyLevel}, {"D", 1}});
        const QVector<OutlineRow> rows = outlineRows(*doc);
        // Demote B with its subtree: C goes down too, body text stays body text, D (a sibling) is not touched.
        QVERIFY(outlineShift(*doc, rows[1].position, rows[1].position, 1, true));
        QCOMPARE(levels(*doc), (QList<int>{0, 2, 3, kBodyLevel, 1}));
        doc->undo();
        QCOMPARE(levels(*doc), (QList<int>{0, 1, 2, kBodyLevel, 1}));
        // Without the subtree only B moves.
        QVERIFY(outlineShift(*doc, rows[1].position, rows[1].position, 1, false));
        QCOMPARE(levels(*doc), (QList<int>{0, 2, 2, kBodyLevel, 1}));
        // Promote Heading 1: nothing changes; Heading 9 demoted is body text; body text promoted takes the heading above's level.
        QVERIFY(!outlineShift(*doc, rows[0].position, rows[0].position, -1, false));
        QVERIFY(outlineShift(*doc, rows[3].position, rows[3].position, -1, false));
        QCOMPARE(levels(*doc).at(3), 2);
        QVERIFY(outlineSetLevel(*doc, rows[2].position, rows[2].position, 8));
        QVERIFY(outlineShift(*doc, rows[2].position, rows[2].position, 1, false));
        QCOMPARE(levels(*doc).at(2), kBodyLevel);
        QVERIFY(outlineSetLevel(*doc, rows[0].position, rows[1].position, kBodyLevel));
        QCOMPARE(levels(*doc).mid(0, 2), (QList<int>{kBodyLevel, kBodyLevel}));
    }

    void movingASectionUpAndDownKeepsItsWholeText()
    {
        auto doc = outlineDoc({{"A", 0}, {"a body", kBodyLevel}, {"B", 0}, {"b sub", 1}, {"b body", kBodyLevel}, {"C", 0}});
        QVector<OutlineRow> rows = outlineRows(*doc);
        QVERIFY(outlineMove(*doc, rows[2].position, true, true));   // B above A
        QCOMPARE(texts(*doc), (QStringList{"B", "b sub", "b body", "A", "a body", "C"}));
        QCOMPARE(levels(*doc), (QList<int>{0, 1, kBodyLevel, 0, kBodyLevel, 0}));
        doc->undo();
        QCOMPARE(texts(*doc), (QStringList{"A", "a body", "B", "b sub", "b body", "C"}));
        rows = outlineRows(*doc);
        QVERIFY(outlineMove(*doc, rows[2].position, false, true));  // B below C, the last paragraph
        QCOMPARE(texts(*doc), (QStringList{"A", "a body", "C", "B", "b sub", "b body"}));
        QCOMPARE(levels(*doc), (QList<int>{0, kBodyLevel, 0, 0, 1, kBodyLevel}));
        rows = outlineRows(*doc);
        QVERIFY(!outlineMove(*doc, rows[5].position, false, true));  // (nothing below the last)
        QVERIFY(!outlineMove(*doc, rows[0].position, true, true));
        // The last section to the top.
        {
            auto d2 = outlineDoc({{"One", 0}, {"text under one", kBodyLevel}, {"Two", 1}, {"Three", 0}});
            QVERIFY(outlineMove(*d2, outlineRows(*d2).at(3).position, true, true));
            QCOMPARE(texts(*d2), (QStringList{"Three", "One", "text under one", "Two"}));
            QCOMPARE(levels(*d2), (QList<int>{0, 0, kBodyLevel, 1}));
        }
        // A paragraph alone moves one place.
        QVERIFY(outlineMove(*doc, rows[1].position, false, false));
        QCOMPARE(texts(*doc).mid(0, 3), (QStringList{"A", "C", "a body"}));
    }

    void theOutlineViewReplacesThePagesAndTheOutliningTabComesWithIt()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        QVERIFY(w.act("view.outline") && w.act("outline.promote") && w.act("outline.moveUp"));
        QVERIFY(!w.act("outline.promote")->isEnabled());
        QVERIFY(w.act("view.printLayout")->isChecked());
        w.setDocument(outlineDoc({{"One", 0}, {"text under one", kBodyLevel}, {"Two", 1}, {"Three", 0}}), QString());
        w.act(QStringLiteral("view.outline"))->trigger();
        QVERIFY(w.outlineMode());
        QVERIFY(w.outlineView()->isVisible());
        QVERIFY(!w.view()->isVisible());
        QVERIFY(w.act("outline.promote")->isEnabled());
        QVERIFY(!w.act("view.printLayout")->isChecked());
        QVERIFY(w.ribbon()->tab(QStringLiteral("Outlining")));
        QCOMPARE(w.outlineView()->shownRows(), (QStringList{"One", "text under one", "Two", "Three"}));
        // Show Level 1: the headings of the first level only; a heading that has more under it is collapsed.
        w.act(QStringLiteral("outline.level.1"))->trigger();
        QCOMPARE(w.outlineView()->shownRows(), (QStringList{"One", "Three"}));
        w.act(QStringLiteral("outline.level.2"))->trigger();
        QCOMPARE(w.outlineView()->shownRows(), (QStringList{"One", "Two", "Three"}));
        w.act(QStringLiteral("outline.level.all"))->trigger();
        // Demote "Two" and move "Three" up past "One" ("One" holds the text and "Two").
        w.outlineView()->selectParagraphAt(outlineRows(*w.document()).at(3).position);
        w.act(QStringLiteral("outline.moveUp"))->trigger();
        QCOMPARE(texts(*w.document()), (QStringList{"Three", "One", "text under one", "Two"}));
        QCOMPARE(w.outlineView()->shownRows(), texts(*w.document()));
        w.document()->undo();
        QCOMPARE(w.outlineView()->shownRows(), (QStringList{"One", "text under one", "Two", "Three"}));
        w.outlineView()->selectParagraphAt(outlineRows(*w.document()).at(2).position);
        w.act(QStringLiteral("outline.demote"))->trigger();
        QCOMPARE(levels(*w.document()), (QList<int>{0, kBodyLevel, 2, 0}));
        w.act(QStringLiteral("outline.toHeading1"))->trigger();
        QCOMPARE(levels(*w.document()).at(2), 0);
        // Back to the pages: the caret is at the paragraph that was selected.
        w.act(QStringLiteral("view.printLayout"))->trigger();
        QVERIFY(!w.outlineMode());
        QVERIFY(w.view()->isVisible() && !w.outlineView()->isVisible());
        QVERIFY(!w.act("outline.promote")->isEnabled());
        QCOMPARE(w.view()->cursor().position(), outlineRows(*w.document()).at(2).position);
    }

    void theOutlineViewFillsTheWindowWhereThePagesWere()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(outlineDoc({{"One", 0}, {"text under one", kBodyLevel}, {"Two", 1}, {"Three", 0}}), QString());
        w.act(QStringLiteral("view.outline"))->trigger();
        QVERIFY(w.outlineMode());
        QCoreApplication::processEvents();
        // (The outline takes all the room below the ribbon, not half of it with an empty half above it.)
        QWidget *central = w.centralWidget();
        QVERIFY2(w.outlineView()->geometry().top() < 20, qPrintable(QStringLiteral("the outline starts %1 pixels down").arg(w.outlineView()->geometry().top())));
        QVERIFY(w.outlineView()->geometry().height() > central->height() - 20);
        // And back: the pages have all of it again.
        w.act(QStringLiteral("view.printLayout"))->trigger();
        QCoreApplication::processEvents();
        QVERIFY(w.view()->height() > central->height() - w.view()->geometry().top() - 40);
    }


    // ---------------------------------------------------------------- View
    void pagesCanBeSetSideToSideInOneRow()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        QVERIFY(w.act("view.pageMovement.vertical")->isChecked() && !w.act("view.pageMovement.sideToSide")->isChecked());
        QTextCursor c = w.view()->cursor();
        insertBlankPage(*w.document(), c);
        insertBlankPage(*w.document(), c);
        w.view()->paginateAll();
        QVERIFY(w.view()->pageCount() >= 3);
        w.view()->setZoom(0.5);
        // In a column, each page is below the one before.
        QVERIFY(w.view()->pageRect(1).top() > w.view()->pageRect(0).bottom() - 1);
        w.act(QStringLiteral("view.pageMovement.sideToSide"))->trigger();
        QVERIFY(w.view()->sideToSide());
        QCOMPARE(w.view()->pageRect(1).top(), w.view()->pageRect(0).top());
        QCOMPARE(w.view()->pageRect(2).top(), w.view()->pageRect(0).top());
        QVERIFY(w.view()->pageRect(1).left() > w.view()->pageRect(0).right());
        QVERIFY(w.view()->pageRect(2).left() > w.view()->pageRect(1).right());
        // Going to a page scrolls across to it.
        w.view()->goToPage(2);
        QVERIFY(w.view()->horizontalScrollBar()->value() > 0);
        QCOMPARE(w.view()->topPage(), 2);
        w.act(QStringLiteral("view.pageMovement.vertical"))->trigger();
        QVERIFY(!w.view()->sideToSide());
        QVERIFY(w.view()->pageRect(1).top() > w.view()->pageRect(0).bottom() - 1);
        QCOMPARE(w.view()->horizontalScrollBar()->value(), 0);
    }

    // ---------------------------------------------------------------- Help
    void theHelpTabHasHelpShortcutsWhatsNewAndFeedback()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        QVERIFY(w.ribbon()->tab(QStringLiteral("Help")));
        const auto saved = help::openUrl;
        QList<QUrl> opened;
        help::openUrl = [&](const QUrl &u) {
            opened << u;
            return true;
        };
        w.act(QStringLiteral("help.feedback"))->trigger();
        w.act(QStringLiteral("help.whatsNew"))->trigger();
        help::openUrl = saved;
        QCOMPARE(opened, (QList<QUrl>{help::feedbackUrl(), help::whatsNewUrl()}));
        QDockWidget *dock = w.findChild<QDockWidget *>(QStringLiteral("helpDock"));
        QVERIFY(!dock || !dock->isVisible());
        w.act(QStringLiteral("help.shortcuts"))->trigger();
        dock = w.findChild<QDockWidget *>(QStringLiteral("helpDock"));
        QVERIFY(dock && dock->isVisible());
    }

    void theHelpPaneSearchesFollowsLinksAndGoesBackAndForward()
    {
        WriteWindow w;
        w.resize(1300, 800);
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.act(QStringLiteral("help.show"))->trigger();
        jp::HelpView *v = w.helpView();
        QVERIFY(v && v->isVisible());
        QCOMPARE(v->currentTopic(), QStringLiteral("index"));
        auto texts = [v] {
            QStringList t;
            for (int i = 0; i < v->results()->count(); ++i) t << v->results()->item(i)->text();
            return t;
        };
        auto button = [v](const QString &name) {
            for (auto *b : v->findChildren<QToolButton *>())
                if (b->accessibleName() == name) return b;
            return static_cast<QToolButton *>(nullptr);
        };
        // The search finds topics and commands, and says so when it finds nothing.
        v->search(QStringLiteral("mail merge"));
        QVERIFY(v->results()->isVisible() && !v->browser()->isVisible());
        const QStringList found = texts();
        QVERIFY2(found.contains(QStringLiteral("Help topics")) && found.contains(QStringLiteral("Commands")), qPrintable(found.join(QStringLiteral(" / "))));
        v->search(QStringLiteral("zzqxv"));
        QCOMPARE(texts(), QStringList{QStringLiteral("Nothing found. Try other words, or open the contents.")});
        // Enter opens the first topic found, and the topic shows in place of the results.
        v->search(QStringLiteral("mail merge"));
        QTest::keyClick(v->searchBox(), Qt::Key_Return);
        QCOMPARE(v->currentTopic(), QStringLiteral("mail-merge"));
        QVERIFY(v->browser()->isVisible() && v->searchBox()->text().isEmpty());
        // A link goes to its topic; Back and Forward go between the topics; Contents goes home.
        QVERIFY(!button(QStringLiteral("Forward"))->isEnabled());
        Q_EMIT v->browser()->anchorClicked(QUrl(QStringLiteral("fields.md")));
        QCOMPARE(v->currentTopic(), QStringLiteral("fields"));
        QVERIFY(button(QStringLiteral("Back"))->isEnabled());
        button(QStringLiteral("Back"))->click();
        QCOMPARE(v->currentTopic(), QStringLiteral("mail-merge"));
        QVERIFY(button(QStringLiteral("Forward"))->isEnabled());
        button(QStringLiteral("Forward"))->click();
        QCOMPARE(v->currentTopic(), QStringLiteral("fields"));
        button(QStringLiteral("Contents"))->click();
        QCOMPARE(v->currentTopic(), QStringLiteral("index"));
        // A web link goes to the browser, not to a topic. Feedback carries the program's name and version.
        const auto saved = help::openUrl;
        QList<QUrl> opened;
        help::openUrl = [&](const QUrl &u) {
            opened << u;
            return true;
        };
        Q_EMIT v->browser()->anchorClicked(QUrl(QStringLiteral("https://example.com/page")));
        w.act(QStringLiteral("help.feedback"))->trigger();
        help::openUrl = saved;
        QCOMPARE(v->currentTopic(), QStringLiteral("index"));
        QCOMPARE(opened.size(), 2);
        QCOMPARE(opened[0], QUrl(QStringLiteral("https://example.com/page")));
        QCOMPARE(opened[1].scheme(), QStringLiteral("https"));
        QCOMPARE(opened[1].host(), QStringLiteral("github.com"));
        QVERIFY2(opened[1].path().endsWith(QStringLiteral("/issues/new")), qPrintable(opened[1].path()));
        QVERIFY(QUrlQuery(opened[1]).queryItemValue(QStringLiteral("body"), QUrl::FullyDecoded).contains(QStringLiteral("JeffWrite ") + jp::versionText() + QStringLiteral(" on ")));
    }

    // The Keyboard Shortcuts topic holds a table made from the commands: each row is a real command with the keys it really has.
    void theKeyboardShortcutsTableIsMadeFromTheCommands()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QSet<QString> real;
        for (const QString &id : w.actionIds())
            if (QAction *a = w.act(id); a && !a->shortcuts().isEmpty()) {
                QStringList keys;
                for (const QKeySequence &k : a->shortcuts()) keys << k.toString(QKeySequence::NativeText);
                QString name = a->text();
                name.remove(QLatin1Char('&'));
                if (name.endsWith(QStringLiteral("..."))) name.chop(3);
                real.insert(name.simplified() + QLatin1Char('|') + keys.join(QStringLiteral(", ")));
            }
        const QString md = help::displayMarkdown(help::topic(QStringLiteral("keyboard")), &w);
        QVERIFY(md.contains(QStringLiteral("|---|---|---|")));
        static const QRegularExpression bar(QStringLiteral("(?<!\\\\)\\|"));
        int rows = 0;
        QStringList wrong;
        bool inTable = false;
        for (const QString &line : md.split(QLatin1Char('\n'))) {
            if (line.startsWith(QStringLiteral("|---"))) {
                inTable = true;
                continue;
            }
            if (!inTable) continue;
            if (!line.startsWith(QLatin1Char('|'))) break;
            const QStringList cells = line.split(bar);
            QVERIFY2(cells.size() >= 4, qPrintable(line));
            ++rows;
            const QString name = QString(cells[1]).replace(QStringLiteral("\\|"), QStringLiteral("|")).trimmed(), keys = QString(cells[2]).replace(QStringLiteral("\\|"), QStringLiteral("|")).trimmed();
            if (keys.isEmpty() || !real.contains(name + QLatin1Char('|') + keys)) wrong << line;
        }
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(QLatin1Char('\n'))));
        QVERIFY(rows >= 20);
        QVERIFY(md.contains(QStringLiteral("| Bold | ") + w.act(QStringLiteral("fmt.bold"))->shortcut().toString(QKeySequence::NativeText) + QStringLiteral(" |")));
    }

    void aFieldsCodeCanBeReadAndChanged()
    {
        auto doc = WriteDoc::blank();
        QTextCursor c(doc->story());
        insertText(*doc, c, QStringLiteral("before "));
        QVERIFY(insertField(*doc, c, QStringLiteral("= 2 + 3")));
        insertText(*doc, c, QStringLiteral(" after"));
        const int at = 8;
        QCOMPARE(fieldCodeAt(*doc, at).trimmed(), QStringLiteral("= 2 + 3"));
        QCOMPARE(fieldCodeAt(*doc, 2), QString());   // (no field there)
        QVERIFY(replaceFieldCode(*doc, at, QStringLiteral("= 4 * 5")));
        QCOMPARE(fieldCodeAt(*doc, at).trimmed(), QStringLiteral("= 4 * 5"));
        QCOMPARE(doc->story()->toPlainText().remove(QChar(0xFFFC)).left(7), QStringLiteral("before "));
        QVERIFY(doc->story()->toPlainText().contains(QStringLiteral(" after")));
        // One step undoes it.
        doc->undo();
        QCOMPARE(fieldCodeAt(*doc, at).trimmed(), QStringLiteral("= 2 + 3"));
        // A locked field is left as it is.
        QTextCursor all(doc->story());
        all.select(QTextCursor::Document);
        lockFields(*doc, all, true);
        QVERIFY(!replaceFieldCode(*doc, at, QStringLiteral("= 1")));
        QVERIFY(!replaceFieldCode(*doc, 2, QStringLiteral("= 1")));
    }

    void theMenuOnAFieldEditsItsCode()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QTextCursor c = w.view()->cursor();
        QVERIFY(insertField(*w.document(), c, QStringLiteral("= 2 + 3")));
        QTextCursor in(w.document()->story());
        in.setPosition(1);
        w.view()->setCursor(in);
        w.refreshNow();
        QMenu menu;
        w.fillContextMenu(menu);
        QVERIFY(find(menu, QStringLiteral("ctx.editField")));
        QString shown;
        w.setFieldCodeAsker([&](const QString &now) {
            shown = now;
            return QStringLiteral("= 7 * 6");
        });
        find(menu, QStringLiteral("ctx.editField"))->trigger();
        QCOMPARE(shown.trimmed(), QStringLiteral("= 2 + 3"));
        QCOMPARE(fieldCodeAt(*w.document(), 1).trimmed(), QStringLiteral("= 7 * 6"));
    }

    void readModeFitsTheCommandsOfFocusAndLeavesTheTextAsItWas()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        QTextCursor c = w.view()->cursor();
        insertText(*w.document(), c, QStringLiteral("some words"));
        const QString before = w.document()->story()->toPlainText();
        QVERIFY(!w.readMode() && !w.act("view.readMode")->isChecked());
        w.act(QStringLiteral("view.readMode"))->trigger();
        QVERIFY(w.readMode() && w.focusMode());
        QVERIFY(w.view()->readOnly() && w.view()->sideToSide());
        QCOMPARE(w.view()->zoomMode(), PageView::ZoomMode::OnePage);
        QTest::keyClick(w.view(), Qt::Key_X);
        QCOMPARE(w.document()->story()->toPlainText(), before);
        // Focus's own command ends it, and the window is as it was.
        w.act(QStringLiteral("view.focus"))->trigger();
        QVERIFY(!w.readMode() && !w.focusMode());
        QVERIFY(!w.view()->readOnly() && !w.view()->sideToSide());
        QVERIFY(!w.act("view.readMode")->isChecked());
        QCOMPARE(w.view()->zoomMode(), PageView::ZoomMode::Percent);
        QCOMPARE(w.view()->zoom(), 1.0);
        // Again, and ended by the command itself.
        w.act(QStringLiteral("view.readMode"))->trigger();
        QVERIFY(w.readMode());
        w.act(QStringLiteral("view.readMode"))->trigger();
        QVERIFY(!w.readMode() && !w.focusMode());
    }

    // Read Mode's own bar (at the foot of the window while it is on): where you are, previous and next, zoom, and the way out.
    static void makePages(WriteWindow &w, int pages)
    {
        QTextCursor c = w.view()->cursor();
        for (int i = 1; i < pages; ++i) {
            insertText(*w.document(), c, QStringLiteral("page text"));
            insertPageBreak(*w.document(), c);
        }
        insertText(*w.document(), c, QStringLiteral("last"));
        w.view()->setCursor(c);
        QTRY_VERIFY(w.view()->pageCount() >= pages);
    }

    void readModeHasABarThatIsThereOnlyWhileItIsOn()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        makePages(w, 4);
        QWidget *bar = w.findChild<QWidget *>(QStringLiteral("readBar"));
        QVERIFY(!bar || !bar->isVisible());
        w.act(QStringLiteral("view.readMode"))->trigger();
        bar = w.findChild<QWidget *>(QStringLiteral("readBar"));
        QVERIFY(bar);
        QTRY_VERIFY(bar->isVisible());
        QVERIFY(!bar->accessibleName().isEmpty());
        // It sits below the pages and does not cover them.
        QVERIFY(bar->mapTo(&w, QPoint()).y() >= w.view()->mapTo(&w, QPoint(0, w.view()->height() - 1)).y());
        w.act(QStringLiteral("view.readMode"))->trigger();
        QVERIFY(!bar->isVisible());
    }

    void theBarsExitLeavesReadModeAndGivesBackTheWindowAsItWas()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.showMaximized();
        QTRY_VERIFY(w.isMaximized());
        w.act(QStringLiteral("view.readMode"))->trigger();
        auto *exit = w.findChild<QAbstractButton *>(QStringLiteral("readExit"));
        QVERIFY(exit);
        QCOMPARE(exit->text(), QStringLiteral("Edit Document"));
        QTRY_VERIFY(w.isFullScreen());
        exit->click();
        QVERIFY(!w.readMode() && !w.focusMode());
        QTRY_VERIFY(w.isMaximized() && !w.isFullScreen());
        QVERIFY(!w.findChild<QWidget *>(QStringLiteral("readBar"))->isVisible());
    }

    void theBarsNextAndPreviousChangeThePageAndTheWordsSayWhere()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        makePages(w, 4);
        w.act(QStringLiteral("view.readMode"))->trigger();
        auto *label = w.findChild<QLabel *>(QStringLiteral("readPosition"));
        auto *next = w.findChild<QAbstractButton *>(QStringLiteral("readNext"));
        auto *prev = w.findChild<QAbstractButton *>(QStringLiteral("readPrevious"));
        QVERIFY(label && next && prev);
        const int total = w.view()->pageCount();
        QTRY_COMPARE(label->text(), QStringLiteral("Page 1 of %1").arg(total));
        QVERIFY(!prev->isEnabled());
        auto framed = [&](int page) {
            const QRect r = w.view()->pageRect(page);
            return w.view()->viewport()->rect().contains(r);
        };
        QVERIFY(framed(0));
        next->click();
        QTRY_COMPARE(w.view()->topPage(), 1);
        QVERIFY(framed(1));
        QTRY_COMPARE(label->text(), QStringLiteral("Page 2 of %1").arg(total));
        QVERIFY(prev->isEnabled());
        // The keys do the same: Right and Page Down go on, Left and Page Up go back (and type nothing).
        const QString before = w.document()->story()->toPlainText();
        QTest::keyClick(w.view(), Qt::Key_PageDown);
        QTRY_COMPARE(label->text(), QStringLiteral("Page 3 of %1").arg(total));
        QTest::keyClick(w.view(), Qt::Key_Right);
        QTRY_COMPARE(label->text(), QStringLiteral("Page 4 of %1").arg(total));
        QVERIFY(framed(3));
        QTest::keyClick(w.view(), Qt::Key_Left);
        QTRY_COMPARE(label->text(), QStringLiteral("Page 3 of %1").arg(total));
        QTest::keyClick(w.view(), Qt::Key_PageUp);
        QTRY_COMPARE(label->text(), QStringLiteral("Page 2 of %1").arg(total));
        prev->click();
        QTRY_COMPARE(label->text(), QStringLiteral("Page 1 of %1").arg(total));
        QCOMPARE(w.document()->story()->toPlainText(), before);
        // Zoom: larger text, and Fit Page back.
        auto *in = w.findChild<QAbstractButton *>(QStringLiteral("readZoomIn"));
        auto *fit = w.findChild<QAbstractButton *>(QStringLiteral("readFitPage"));
        QVERIFY(in && fit);
        const double was = w.view()->zoom();
        in->click();
        QVERIFY(w.view()->zoom() > was);
        fit->click();
        QCOMPARE(w.view()->zoomMode(), PageView::ZoomMode::OnePage);
    }

    void theBarIsReachedByTheKeyboardAndEveryControlHasAName()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        makePages(w, 3);
        w.act(QStringLiteral("view.readMode"))->trigger();
        QWidget *bar = w.findChild<QWidget *>(QStringLiteral("readBar"));
        QVERIFY(bar);
        QTRY_VERIFY(bar->isVisible());
        const QList<QAbstractButton *> buttons = bar->findChildren<QAbstractButton *>();
        QVERIFY(buttons.size() >= 5);
        for (QAbstractButton *b : buttons) {
            QVERIFY2(b->focusPolicy() & Qt::TabFocus, qPrintable(b->objectName()));
            QVERIFY2(!b->accessibleName().isEmpty() || !b->text().isEmpty(), qPrintable(b->objectName()));
        }
        QVERIFY(!w.findChild<QLabel *>(QStringLiteral("readPosition"))->accessibleName().isEmpty());
        // Tab from the pages lands on the bar, and Space on a focused button presses it.
        w.view()->setFocus();
        QTest::keyClick(&w, Qt::Key_Tab);
        QTRY_VERIFY(QApplication::focusWidget() && bar->isAncestorOf(QApplication::focusWidget()));
        w.findChild<QAbstractButton *>(QStringLiteral("readNext"))->setFocus();
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Space);
        QTRY_COMPARE(w.view()->topPage(), 1);
        w.findChild<QAbstractButton *>(QStringLiteral("readExit"))->setFocus();
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Space);
        QVERIFY(!w.readMode());
    }

    void readModeWithItsBarPicture()
    {
        if (qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1600, 900);
        w.show();
        makePages(w, 6);
        w.act(QStringLiteral("view.readMode"))->trigger();
        shotOf(&w, QStringLiteral("write-read-mode-entered"));
        w.findChild<QAbstractButton *>(QStringLiteral("readNext"))->click();
        QTRY_VERIFY(w.findChild<QWidget *>(QStringLiteral("readBar"))->isVisible());
        QTRY_COMPARE(w.view()->topPage(), 1);
        shotOf(&w, QStringLiteral("write-read-mode-bar-after"));
    }

    void theStatusBarShowsTheSectionWhereThereAreSeveral()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QLabel *label = w.findChild<QLabel *>(QStringLiteral("sectionNumber"));
        QVERIFY(label);
        w.refreshNow();
        QVERIFY(!label->isVisible());   // (one section: nothing to tell)
        QTextCursor c = w.view()->cursor();
        insertText(*w.document(), c, QStringLiteral("first"));
        insertSectionBreak(*w.document(), c);
        insertText(*w.document(), c, QStringLiteral("second"));
        w.view()->setCursor(c);
        w.refreshNow();
        QVERIFY(label->isVisible());
        QCOMPARE(label->text(), QStringLiteral("Section 2"));
        QTextCursor top(w.document()->story());
        top.setPosition(1);
        w.view()->setCursor(top);
        w.refreshNow();
        QCOMPARE(label->text(), QStringLiteral("Section 1"));
    }

    void movingASectionKeepsItsListAndItsTable()
    {
        auto doc = outlineDoc({{"A", 0}, {"x1", kBodyLevel}, {"x2", kBodyLevel}, {"after list", kBodyLevel}, {"B", 0}, {"b text", kBodyLevel}});
        QVector<OutlineRow> rows = outlineRows(*doc);
        QTextCursor c(doc->story());
        c.setPosition(rows[1].position);
        c.setPosition(rows[2].position, QTextCursor::KeepAnchor);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        toggleList(*doc, c, false);
        QTextCursor t(doc->story());
        t.setPosition(rows[3].position);
        QVERIFY(insertTable(*doc, t, NewTable()));
        auto look = [&] {
            QStringList out;
            int cells = 0;
            for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next()) {
                if (inTable(b)) ++cells;
                out << QStringLiteral("%1:%2").arg(b.text().remove(QChar(0xFFFC))).arg(int(listKindOf(*doc, b)));
            }
            return QStringList{out.join('|'), QString::number(cells)};
        };
        const QStringList before = look();
        const QByteArray bytes = doc->toDocx();
        QVERIFY(before[1].toInt() >= 4);
        rows = outlineRows(*doc);
        QVERIFY(outlineMove(*doc, rows[0].position, false, true));   // A, with its list and table, below B
        QStringList after = look();
        QCOMPARE(after[1], before[1]);
        QVERIFY(after[0].startsWith(QStringLiteral("B:0")));
        QVERIFY(after[0].contains(QStringLiteral("x1:1|x2:1")));
        QVERIFY(after[0].contains(QStringLiteral("A:0")));
        QCOMPARE(outlineRows(*doc).first().text, QStringLiteral("B"));
        doc->undo();
        QCOMPARE(look(), before);
        QCOMPARE(doc->toDocx(), bytes);
        // Up as well: B above everything.
        rows = outlineRows(*doc);
        QVERIFY(outlineMove(*doc, rows.at(rows.size() - 2).position, true, true));
        QCOMPARE(look()[1], before[1]);
        QVERIFY(look()[0].contains(QStringLiteral("x1:1|x2:1")));
        doc->undo();
        QCOMPARE(doc->toDocx(), bytes);
    }

    void aParagraphsWordsCanBeChangedFromTheOutline()
    {
        auto doc = outlineDoc({{"One", 0}, {"some body", kBodyLevel}, {"Two", 1}});
        QVector<OutlineRow> rows = outlineRows(*doc);
        QVERIFY(rows[0].editable && rows[1].editable);
        QVERIFY(outlineSetText(*doc, rows[0].position, QStringLiteral("First")));
        QCOMPARE(texts(*doc), (QStringList{"First", "some body", "Two"}));
        QCOMPARE(levels(*doc), (QList<int>{0, kBodyLevel, 1}));   // (the heading stays a heading)
        QVERIFY(outlineSetText(*doc, outlineRows(*doc)[1].position, QStringLiteral("")));
        QCOMPARE(texts(*doc), (QStringList{"First", "", "Two"}));
        QVERIFY(outlineSetText(*doc, outlineRows(*doc)[2].position, QStringLiteral("Second\nline")));   // (a line break is a space)
        QCOMPARE(texts(*doc).last(), QStringLiteral("Second line"));
        doc->undo();
        QCOMPARE(texts(*doc).last(), QStringLiteral("Two"));
        // A paragraph that holds a field is left as it is.
        QTextCursor c(doc->story());
        c.setPosition(outlineRows(*doc)[1].position);
        QVERIFY(insertField(*doc, c, QStringLiteral("= 2 + 3")));
        rows = outlineRows(*doc);
        QVERIFY(!rows[1].editable);
        QVERIFY(!outlineSetText(*doc, rows[1].position, QStringLiteral("x")));
    }

    void theOutlineViewTakesTypedWordsIntoTheDocument()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(outlineDoc({{"One", 0}, {"body", kBodyLevel}}), QString());
        w.setOutlineMode(true);
        QTreeWidgetItem *item = w.outlineView()->topLevelItem(0);
        QVERIFY(item && (item->flags() & Qt::ItemIsEditable));
        item->setText(0, QStringLiteral("Renamed"));   // (what the editing box does when it is accepted)
        QCOMPARE(texts(*w.document()).first(), QStringLiteral("Renamed"));
        QCOMPARE(levels(*w.document()).first(), 0);
        w.document()->undo();
        QCOMPARE(w.outlineView()->topLevelItem(0)->text(0), QStringLiteral("One"));
    }

    void aNewParagraphInTheOutlineHasTheLevelOfTheOneBefore()
    {
        auto doc = outlineDoc({{"One", 1}, {"body", kBodyLevel}, {"Two", 0}});
        QVector<OutlineRow> rows = outlineRows(*doc);
        int at = -1;
        QVERIFY(outlineInsertAfter(*doc, rows[0].position, &at));
        QCOMPARE(texts(*doc), (QStringList{"One", "", "body", "Two"}));
        QCOMPARE(levels(*doc), (QList<int>{1, 1, kBodyLevel, 0}));
        QCOMPARE(at, outlineRows(*doc)[1].position);
        QVERIFY(outlineInsertAfter(*doc, outlineRows(*doc)[2].position, &at));
        QCOMPARE(levels(*doc), (QList<int>{1, 1, kBodyLevel, kBodyLevel, 0}));
        doc->undo();
        QCOMPARE(texts(*doc).size(), 4);
        QCOMPARE(levels(*doc), (QList<int>{1, 1, kBodyLevel, 0}));
    }

    void enterTabAndShiftTabWorkInTheOutline()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(outlineDoc({{"One", 0}, {"Sub", 1}, {"body", kBodyLevel}}), QString());
        w.setOutlineMode(true);
        w.outlineView()->selectParagraphAt(outlineRows(*w.document())[1].position);
        QTest::keyClick(w.outlineView(), Qt::Key_Tab);   // demote Sub (it has body text under it, which stays body text)
        QCOMPARE(levels(*w.document()), (QList<int>{0, 2, kBodyLevel}));
        QTest::keyClick(w.outlineView(), Qt::Key_Backtab, Qt::ShiftModifier);
        QCOMPARE(levels(*w.document()), (QList<int>{0, 1, kBodyLevel}));
        QTest::keyClick(w.outlineView(), Qt::Key_Return);
        QCOMPARE(texts(*w.document()), (QStringList{"One", "Sub", "", "body"}));
        QCOMPARE(levels(*w.document()).at(2), 1);
        QCOMPARE(w.outlineView()->selectedRange().first, outlineRows(*w.document())[2].position);
    }

    // Dragging the symbol of a heading moves its section (with real press, move, and release events): a line shows where it will go, and one step of Undo puts it back. A press on the words only
    // selects, and a drag that ends where it began, or inside the section itself, moves nothing.
    void draggingAHeadingSymbolMovesItsSection()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(outlineDoc({{"One", 0}, {"body", kBodyLevel}, {"Two", 0}, {"Three", 0}}), QString());
        w.setOutlineMode(true);
        WriteOutlineView *view = w.outlineView();
        QWidget *port = view->viewport();
        auto item = [&](int row) {
            QTreeWidgetItem *it = view->topLevelItem(0);
            for (int i = 0; i < row && it; ++i) it = view->itemBelow(it);
            return it;
        };
        auto send = [&](QEvent::Type type, QPoint at, Qt::MouseButton button, Qt::MouseButtons held) {
            QMouseEvent e(type, at, port->mapToGlobal(at), button, held, Qt::NoModifier);
            QApplication::sendEvent(port, &e);
        };
        auto drag = [&](int fromRow, int toRow, bool below, bool onSymbol = true) {
            const QRect from = view->visualItemRect(item(fromRow));
            const QRect to = view->visualItemRect(item(toRow));
            const QPoint start(from.left() + (onSymbol ? 4 : from.width() / 2), from.center().y());
            const QPoint end(to.left() + 30, below ? to.bottom() - 2 : to.top() + 2);
            send(QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton);
            send(QEvent::MouseMove, QPoint(start.x(), start.y() + 1), Qt::NoButton, Qt::LeftButton);
            send(QEvent::MouseMove, end, Qt::NoButton, Qt::LeftButton);
            const QFrame *line = port->findChild<QFrame *>(QStringLiteral("outlineDropLine"));
            const bool shown = line && line->isVisible();
            send(QEvent::MouseButtonRelease, end, Qt::LeftButton, Qt::NoButton);
            return shown;
        };
        // "Three" to the top: before "One".
        QVERIFY2(drag(3, 0, false), "a line shows where it will go");
        QCOMPARE(texts(*w.document()), (QStringList{"Three", "One", "body", "Two"}));
        QVERIFY(!port->findChild<QFrame *>(QStringLiteral("outlineDropLine"))->isVisible());
        w.document()->undo();
        QCOMPARE(texts(*w.document()), (QStringList{"One", "body", "Two", "Three"}));
        // "One" with its body, to the end.
        QVERIFY(drag(0, 3, true));
        QCOMPARE(texts(*w.document()), (QStringList{"Two", "Three", "One", "body"}));
        w.document()->undo();
        // Dragged by its words, and let go where it began, nothing moves.
        QVERIFY2(!drag(2, 0, false, false), "no line is drawn for a drag by the words");
        QCOMPARE(texts(*w.document()), (QStringList{"One", "body", "Two", "Three"}));
        drag(0, 1, false);   // (inside its own section)
        QCOMPARE(texts(*w.document()), (QStringList{"One", "body", "Two", "Three"}));
    }

    void draftViewJoinsThePagesAndDrawsNoEdgesOrHeaders()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        QTextCursor c = w.view()->cursor();
        insertBlankPage(*w.document(), c);
        insertBlankPage(*w.document(), c);
        w.view()->paginateAll();
        w.view()->setZoom(0.5);
        const int gap = w.view()->pageRect(1).top() - w.view()->pageRect(0).bottom();
        QVERIFY(gap > 2);
        QVERIFY(w.act("view.draft") && !w.act("view.draft")->isChecked() && w.act("view.printLayout")->isChecked());
        bool drafted = false;
        setPaintObserver([&](const flow::MaterializedPage &, const PageDrawing &d) { drafted = d.draft; });
        w.act(QStringLiteral("view.draft"))->trigger();
        QVERIFY(w.view()->draft());
        QVERIFY(!w.act("view.printLayout")->isChecked() && w.act("view.draft")->isChecked());
        QVERIFY(std::abs(w.view()->pageRect(1).top() - w.view()->pageRect(0).bottom()) <= 1);   // (rounded to whole pixels)
        w.view()->grab();
        setPaintObserver(nullptr);
        QVERIFY(drafted);
        // Print Layout, and Outline, take it away again.
        w.act(QStringLiteral("view.printLayout"))->trigger();
        QVERIFY(!w.view()->draft());
        QVERIFY(std::abs(w.view()->pageRect(1).top() - w.view()->pageRect(0).bottom() - gap) <= 1);
        w.act(QStringLiteral("view.draft"))->trigger();
        w.act(QStringLiteral("view.outline"))->trigger();
        QVERIFY(w.outlineMode() && !w.view()->draft() && !w.act("view.draft")->isChecked());
    }

    // ---------------------------------------------------------------- the style area
    void theStyleAreaIsHiddenByDefaultAndCostsNothing()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.setDocument(areaDoc(areaPara("Quote1", "one") + areaPara("Normal", "two")), QString());
        w.show();
        w.act(QStringLiteral("view.draft"))->trigger();
        QVERIFY(w.view()->draft());
        QCOMPARE(w.view()->styleAreaWidth(), 0);
        QVERIFY(!w.view()->styleArea());   // (not even made)
        QCOMPARE(w.view()->viewport()->x(), 0);
        const qint64 before = w.view()->styleParagraphsLooked();
        for (int i = 0; i < 5; ++i) w.view()->verticalScrollBar()->setValue(i);
        w.view()->setZoom(0.8);
        settleTurns();
        QCOMPARE(w.view()->styleParagraphsLooked(), before);
        QCOMPARE(w.view()->styleParagraphsLooked(), qint64(0));
        QVERIFY(!w.outlineView()->styleArea());
    }

    void theStyleAreaNamesEachParagraphBesideItsFirstLineAtAnyZoom()
    {
        WriteWindow w;
        draftWithStyleArea(w, areaDoc(areaPara("Quote1", "one") + areaPara("Normal", "two") + areaPara("Long1", "three")), 120);
        StyleArea *sa = w.view()->styleArea();
        QVERIFY(sa && sa->isVisible());
        QTRY_VERIFY(sa->shownNames().size() >= 3);
        QCOMPARE(sa->shownNames().mid(0, 3), (QStringList{"Quote Style", "Normal", "An unusually long style name that cannot fit in a narrow strip"}));
        QCOMPARE(sa->width(), 120);
        QCOMPARE(w.view()->viewport()->x(), 120);   // (the text begins where the strip ends)
        for (const double zoom : {1.0, 0.5, 2.0}) {
            w.view()->setZoom(zoom);
            w.view()->verticalScrollBar()->setValue(0);
            QTRY_VERIFY2(sa->rows().size() >= 3 && sa->rows().at(1).top != sa->rows().at(0).top, qPrintable(QStringLiteral("zoom %1: %2 rows, scroll %3, page0 %4,%5 view h %6, looked %7").arg(zoom).arg(sa->rows().size()).arg(w.view()->verticalScrollBar()->value()).arg(w.view()->pageRect(0).top()).arg(w.view()->pageRect(0).bottom()).arg(w.view()->viewport()->height()).arg(w.view()->styleParagraphsLooked())));
            settleTurns();
            const QVector<StyleRow> rows = sa->rows();
            QVERIFY(rows.size() >= 3);
            for (int i = 0; i < 3; ++i) {
                QTextCursor c(w.document()->story());
                c.setPosition(rows.at(i).position);
                w.view()->setCursor(c);
                QRect r;
                QVERIFY(w.view()->caretRect(&r));
                QVERIFY2(std::abs(r.top() - rows.at(i).top) <= 2, qPrintable(QStringLiteral("zoom %1 row %2: caret %3, name %4").arg(zoom).arg(i).arg(r.top()).arg(rows.at(i).top)));
            }
        }
    }

    void aLongNameIsCutAndKeepsItsFullNameForScreenReaders()
    {
        WriteWindow w;
        draftWithStyleArea(w, areaDoc(areaPara("Quote1", "one") + areaPara("Long1", "two")), 100);
        StyleArea *sa = w.view()->styleArea();
        QVERIFY(sa);
        QTRY_VERIFY(sa->rows().size() >= 2);
        QVERIFY(!sa->nameCut(0));   // ("Quote Style" fits)
        QVERIFY(sa->nameCut(1));
        QStringList accessible;
        for (QLabel *l : sa->findChildren<QLabel *>(QStringLiteral("styleAreaName")))
            if (l->isVisible()) accessible << l->accessibleName();
        QVERIFY(accessible.contains(QStringLiteral("An unusually long style name that cannot fit in a narrow strip")));
        QVERIFY(accessible.contains(QStringLiteral("Quote Style")));
        QVERIFY(!sa->accessibleName().isEmpty());
        QCOMPARE(sa->width(), 100);
        // a wider strip does not cut it
        sa->setAreaWidth(StyleArea::kMostWidth);
        QTRY_VERIFY(!sa->nameCut(1));
    }

    void aParagraphInATableCellShowsItsOwnStyle()
    {
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/><w:gridCol w:w=\"3000\"/></w:tblGrid>"
                                 "<w:tr>" + areaCell(areaPara("Quote1", "a")) + areaCell(areaPara("Long1", "b")) + "</w:tr>"
                                 "<w:tr>" + areaCell(areaPara("Long1", "c")) + areaCell(areaPara("Normal", "d")) + "</w:tr></w:tbl>";
        WriteWindow w;
        draftWithStyleArea(w, areaDoc(areaPara("Normal", "before") + table + areaPara("Quote1", "after")), 120);
        StyleArea *sa = w.view()->styleArea();
        QVERIFY(sa);
        QTRY_VERIFY(sa->rows().size() >= 4);
        // (Side by side, the cells' first lines are at one place: the first cell's name is the one shown for the row.)
        QCOMPARE(sa->shownNames().mid(0, 4), (QStringList{"Normal", "Quote Style", "An unusually long style name that cannot fit in a narrow strip", "Quote Style"}));
    }

    void aTrackedStyleChangeShowsTheNewName()
    {
        const QByteArray changed = "<w:p><w:pPr><w:pStyle w:val=\"Quote1\"/><w:pPrChange w:id=\"1\" w:author=\"A\" w:date=\"2026-01-01T00:00:00Z\"><w:pPr><w:pStyle w:val=\"Long1\"/></w:pPr></w:pPrChange></w:pPr>"
                                   "<w:r><w:t>words</w:t></w:r></w:p>";
        WriteWindow w;
        draftWithStyleArea(w, areaDoc(changed + areaPara("Normal", "plain")), 120);
        StyleArea *sa = w.view()->styleArea();
        QVERIFY(sa);
        QTRY_VERIFY(sa->rows().size() >= 2);
        QCOMPARE(sa->shownNames().mid(0, 2), (QStringList{"Quote Style", "Normal"}));
    }

    void aClickOnANameSelectsTheParagraphAndADoubleClickOpensItsStylesBox()
    {
        WriteWindow w;
        draftWithStyleArea(w, areaDoc(areaPara("Normal", "first words") + areaPara("Quote1", "second paragraph") + areaPara("Normal", "third")), 120);
        StyleArea *sa = w.view()->styleArea();
        QVERIFY(sa);
        QTRY_VERIFY(sa->rows().size() >= 3);
        const StyleRow second = sa->rows().at(1);
        QTest::mouseClick(sa, Qt::LeftButton, Qt::NoModifier, areaRowPoint(second));
        const QTextCursor sel = w.view()->cursor();
        QVERIFY(sel.hasSelection());
        QCOMPARE(sel.selectionStart(), second.position);
        QCOMPARE(sel.selectedText(), QStringLiteral("second paragraph"));
        QVERIFY(w.view()->hasFocus());
        // (the Styles pane's own choice does not decide which style is changed)
        DialogSeen seen;
        closeNextDialog(&w, &seen);
        QTest::mouseDClick(sa, Qt::LeftButton, Qt::NoModifier, areaRowPoint(second));
        QVERIFY(seen.seen);
        QCOMPARE(seen.title, QStringLiteral("Modify Style"));
        QCOMPARE(seen.name, QStringLiteral("Quote Style"));
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("second paragraph"));
        // a click between the names, or past the last, selects nothing new
        QTextCursor none(w.document()->story());
        w.view()->setCursor(none);
        QTest::mouseClick(sa, Qt::LeftButton, Qt::NoModifier, QPoint(8, sa->height() - 2));
        QVERIFY(!w.view()->cursor().hasSelection());
    }

    void theStyleAreaFollowsScrollingAndWorksOnlyForTheParagraphsOnShow()
    {
        QByteArray body;
        for (int i = 0; i < 3000; ++i) body += areaPara(i % 3 == 0 ? "Quote1" : "Normal", QStringLiteral("Paragraph %1").arg(i));
        WriteWindow w;
        draftWithStyleArea(w, areaDoc(body), 100);
        StyleArea *sa = w.view()->styleArea();
        QVERIFY(sa);
        w.view()->paginateAll();
        QTRY_VERIFY(sa->rows().size() >= 10);
        settleTurns();
        QCOMPARE(w.view()->pageCount() >= 40, true);   // (the document is many pages: a pass over all of it would look at all 3,000)
        qint64 looked = w.view()->styleParagraphsLooked();
        // Scrolling: every name moves with its paragraph, exactly, and a step looks at the paragraphs of the pages on show only.
        for (int step = 0; step < 20; ++step) {
            const QVector<StyleRow> was = sa->rows();
            QVERIFY(!was.isEmpty());
            const qint64 lookedBefore = w.view()->styleParagraphsLooked();
            const int at = w.view()->verticalScrollBar()->value();
            w.view()->verticalScrollBar()->setValue(at + 37);
            const int moved = w.view()->verticalScrollBar()->value() - at;
            QCOMPARE(moved, 37);
            const QVector<StyleRow> now = sa->rows();
            QVERIFY(w.view()->styleParagraphsLooked() - lookedBefore <= 250);
            QVERIFY(w.view()->styleParagraphsLooked() - lookedBefore > 0);
            int matched = 0;
            for (const StyleRow &a : was)
                for (const StyleRow &b : now)
                    if (a.position == b.position) {
                        QCOMPARE(b.top, a.top - moved);
                        ++matched;
                    }
            QVERIFY(matched >= 3);
        }
        QVERIFY(w.view()->styleParagraphsLooked() - looked <= 20 * 250);
        // A caret move that scrolls nothing makes no rows at all.
        w.view()->verticalScrollBar()->setValue(0);
        settleTurns();
        QTextCursor c(w.document()->story());
        w.view()->setCursor(c);
        looked = w.view()->styleParagraphsLooked();
        const qint64 made = sa->refreshes();
        for (int i = 0; i < 10; ++i) QTest::keyClick(w.view(), Qt::Key_Down);
        settleTurns();
        QCOMPARE(w.view()->verticalScrollBar()->value(), 0);
        QCOMPARE(w.view()->styleParagraphsLooked(), looked);
        QCOMPARE(sa->refreshes(), made);
        // Far down the document it is the same: the names there are the paragraphs there.
        w.view()->verticalScrollBar()->setValue(w.view()->verticalScrollBar()->maximum() / 2);
        QVERIFY(!sa->rows().isEmpty());
        QVERIFY(sa->rows().first().position > 10000);
    }

    void theStyleAreaIsOnlyInDraftAndOutlineViews()
    {
        WriteWindow w;
        draftWithStyleArea(w, areaDoc(areaPara("Quote1", "one") + areaPara("Normal", "two")), 100);
        StyleArea *sa = w.view()->styleArea();
        QVERIFY(sa);
        QTRY_VERIFY(sa->isVisible() && sa->rows().size() >= 2);
        // Print Layout
        w.act(QStringLiteral("view.printLayout"))->trigger();
        QVERIFY(!sa->isVisible());
        QCOMPARE(w.view()->viewport()->x(), 0);
        // Web Layout
        w.act(QStringLiteral("view.webLayout"))->trigger();
        QVERIFY(!sa->isVisible());
        // Read Mode
        w.act(QStringLiteral("view.draft"))->trigger();
        QVERIFY(sa->isVisible());
        w.act(QStringLiteral("view.readMode"))->trigger();
        QVERIFY(w.view()->draft());
        QVERIFY(!sa->isVisible());
        QCOMPARE(w.view()->viewport()->x(), 0);
        w.act(QStringLiteral("view.readMode"))->trigger();
        QTRY_VERIFY(sa->isVisible());
        // Outline: its own strip (the pages' is away with the pages)
        w.act(QStringLiteral("view.outline"))->trigger();
        QVERIFY(w.outlineMode());
        QVERIFY(!sa->isVisible());
        w.outlineView()->setStyleAreaWidth(100);
        StyleArea *os = w.outlineView()->styleArea();
        QVERIFY(os && os->isVisible());
        QTRY_VERIFY(os->rows().size() >= 2);
        QCOMPARE(os->shownNames().mid(0, 2), (QStringList{"Quote Style", "Normal"}));
        QCOMPARE(w.outlineView()->viewport()->x(), 100);
        // a double click on a name in the outline opens that style's box
        DialogSeen seen;
        closeNextDialog(&w, &seen);
        QTest::mouseDClick(os, Qt::LeftButton, Qt::NoModifier, areaRowPoint(os->rows().at(0)));
        QVERIFY(seen.seen);
        QCOMPARE(seen.name, QStringLiteral("Quote Style"));
    }

    void theStyleAreaIsNotPrintedAndChangesNoSavedByte()
    {
        QTemporaryDir dir;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.setDocument(areaDoc(areaPara("Quote1", "one") + areaPara("Normal", "two") + areaPara("Long1", "three")), QString());
        w.show();
        const QString plain = dir.filePath(QStringLiteral("plain.docx"));
        QVERIFY(w.saveTo(plain, true));
        w.view()->setStyleAreaWidth(150);
        w.act(QStringLiteral("view.draft"))->trigger();
        StyleArea *sa = w.view()->styleArea();
        QVERIFY(sa);
        QTRY_VERIFY(sa->rows().size() >= 3);
        w.view()->verticalScrollBar()->setValue(5);
        QTest::mouseClick(sa, Qt::LeftButton, Qt::NoModifier, areaRowPoint(sa->rows().at(1)));
        const QString shown = dir.filePath(QStringLiteral("shown.docx"));
        QVERIFY(w.saveTo(shown, true));
        QFile a(plain), b(shown);
        QVERIFY(a.open(QIODevice::ReadOnly) && b.open(QIODevice::ReadOnly));
        const QByteArray plainBytes = a.readAll(), shownBytes = b.readAll();
        a.close();
        b.close();
        QVERIFY(!plainBytes.isEmpty());
        QCOMPARE(shownBytes, plainBytes);
        // The pages as printed carry no strip: a page drawn for the printer is the same with it shown and hidden.
        const QImage withStrip = w.view()->pageImage(0, 400);
        w.view()->setStyleAreaWidth(0);
        QVERIFY(!sa->isVisible());
        const QImage without = w.view()->pageImage(0, 400);
        QVERIFY(!withStrip.isNull());
        QCOMPARE(withStrip, without);
    }

    void theStyleAreaWidthIsAnOptionAndTheEdgeIsDragged()
    {
        const StyleWidthReset reset;
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            QVector<OptionsPage> pages = w.optionsPages();
            QList<QWidget *> built;
            for (const OptionsPage &p : pages) built << p.build();
            MeasureSpin *box = nullptr;
            for (QWidget *page : built)
                if (auto *f = page->findChild<MeasureSpin *>(QStringLiteral("styleAreaWidth"))) box = f;
            QVERIFY(box);
            QCOMPARE(box->value(), 0);   // (hidden unless the person chose)
            // (in the person's units: a pixel is 3/4 of a point; nothing lies between hidden and the least width the strip takes)
            box->setValue(0.5 * StyleArea::kLeastWidth * 0.75);
            QCOMPARE(box->value(), StyleArea::kLeastWidth * 0.75);
            box->setValue(0);
            box->setValue(90 * 0.75);
            QCOMPARE(box->value(), 90 * 0.75);
            box->setValue(StyleArea::kLeastWidth * 0.75 - 1);
            QCOMPARE(box->value(), 0.0);
            QCOMPARE(box->maximum(), StyleArea::kMostWidth * 0.75);
            box->setValue(90 * 0.75);
            for (const OptionsPage &p : pages)
                if (p.apply) p.apply();
            qDeleteAll(built);
            QCOMPARE(w.view()->styleAreaWidth(), 90);
            QCOMPARE(w.outlineView()->styleAreaWidth(), 90);
            QCOMPARE(Settings::get().value(QStringLiteral("view/styleAreaWidth"), 0).toInt(), 90);
        }
        // a new window starts with it, and the edge is dragged with the mouse (real press, move, and release)
        WriteWindow w;
        draftWithStyleArea(w, areaDoc(areaPara("Quote1", "one") + areaPara("Normal", "two")), 90);
        StyleArea *sa = w.view()->styleArea();
        QVERIFY(sa && sa->areaWidth() == 90);
        QTRY_VERIFY(sa->rows().size() >= 2);
        QTest::mousePress(sa, Qt::LeftButton, Qt::NoModifier, QPoint(sa->width() - 2, 30));
        QTest::mouseMove(sa, QPoint(sa->width() + 38, 30));
        QTest::mouseRelease(sa, Qt::LeftButton, Qt::NoModifier, QPoint(sa->width() + 38, 30));
        QCOMPARE(sa->areaWidth(), 130);
        QCOMPARE(w.view()->styleAreaWidth(), 130);
        QCOMPARE(w.view()->viewport()->x(), 130);
        QCOMPARE(w.outlineView()->styleAreaWidth(), 130);
        QCOMPARE(Settings::get().value(QStringLiteral("view/styleAreaWidth"), 0).toInt(), 130);
        // (the drag has ended: a move now changes nothing)
        QTest::mouseMove(sa, QPoint(10, 30));
        QCOMPARE(sa->areaWidth(), 130);
    }

    void theStyleAreaIsReachedByTheKeyboardAndFollowsAMirroredWindow()
    {
        {
            WriteWindow w;
            draftWithStyleArea(w, areaDoc(areaPara("Normal", "one") + areaPara("Quote1", "two")), 110);
            StyleArea *sa = w.view()->styleArea();
            QVERIFY(sa);
            QTRY_VERIFY(sa->rows().size() >= 2);
            // The strip takes the keyboard's Tab focus; Down goes to the next name and Enter opens that paragraph's style box.
            QVERIFY(sa->focusPolicy() & Qt::TabFocus);
            sa->setFocus(Qt::TabFocusReason);
            QTRY_VERIFY(sa->hasFocus());
            QTest::keyClick(sa, Qt::Key_Down);
            QCOMPARE(sa->currentRow(), 1);
            QSignalSpy spy(w.view(), &PageView::styleNameActivated);
            DialogSeen seen;
            closeNextDialog(&w, &seen);
            QTest::keyClick(sa, Qt::Key_Return);
            QCOMPARE(spy.count(), 1);
            QCOMPARE(spy.first().first().toInt(), sa->rows().at(1).position);
            QVERIFY(seen.seen);
            QCOMPARE(seen.name, QStringLiteral("Quote Style"));
            w.activateWindow();
            QVERIFY(QTest::qWaitForWindowActive(&w));
            sa->setFocus(Qt::TabFocusReason);
            QTRY_VERIFY(sa->hasFocus());
            QTest::keyClick(sa, Qt::Key_Escape);
            QTRY_VERIFY(w.view()->hasFocus());
            // The strip is on the left of the pages, for a paragraph that runs right to left too.
        }
        {
            WriteWindow w;
            draftWithStyleArea(w, areaDoc(areaPara("Normal", "one", "<w:bidi/>") + areaPara("Quote1", "two", "<w:bidi/>")), 110);
            StyleArea *sa = w.view()->styleArea();
            QVERIFY(sa);
            QTRY_VERIFY(sa->rows().size() >= 2);
            QVERIFY(sa->x() < w.view()->viewport()->x());
        }
        {
            // A mirrored window puts the strip on the other side of the pages, as it does its scroll bar.
            WriteWindow w;
            w.setLayoutDirection(Qt::RightToLeft);
            draftWithStyleArea(w, areaDoc(areaPara("Normal", "one") + areaPara("Quote1", "two")), 110);
            StyleArea *sa = w.view()->styleArea();
            QVERIFY(sa);
            QTRY_VERIFY(sa->rows().size() >= 2);
            QVERIFY2(sa->x() > w.view()->viewport()->x(), qPrintable(QStringLiteral("strip %1, viewport %2").arg(sa->x()).arg(w.view()->viewport()->x())));
            QCOMPARE(sa->width(), 110);
        }
    }

    void typingAndPastingWhileTheStripHasTheFocusDoNotChangeTheText()
    {
        WriteWindow w;
        draftWithStyleArea(w, areaDoc(areaPara("Normal", "one") + areaPara("Quote1", "two")), 110);
        StyleArea *sa = w.view()->styleArea();
        QVERIFY(sa);
        QTRY_VERIFY(sa->rows().size() >= 2);
        const QString before = w.document()->story()->toPlainText();
        QTextCursor c(w.document()->story());
        c.setPosition(2);
        w.view()->setCursor(c);
        sa->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(sa->hasFocus());
        for (Qt::Key key : {Qt::Key_Z, Qt::Key_Space, Qt::Key_Backspace, Qt::Key_Delete, Qt::Key_Left, Qt::Key_Right, Qt::Key_Home, Qt::Key_End, Qt::Key_PageDown, Qt::Key_A}) QTest::keyClick(sa, key);
        QTest::keyClicks(sa, QStringLiteral("zzz"));
        QCOMPARE(w.document()->story()->toPlainText(), before);
        QCOMPARE(w.view()->cursor().position(), 2);
        // typing by input method
        QInputMethodEvent im(QString(), {});
        im.setCommitString(QStringLiteral("yyy"));
        QCoreApplication::sendEvent(sa, &im);
        QCOMPARE(w.document()->story()->toPlainText(), before);
        // Tab leaves the strip and Escape returns to the text, as before
        QTest::keyClick(sa, Qt::Key_Escape);
        QTRY_VERIFY(w.view()->hasFocus());
    }

    void windowShortcutsStillWorkWhileTheStripHasTheFocus()
    {
        WriteWindow w;
        draftWithStyleArea(w, areaDoc(areaPara("Normal", "one") + areaPara("Quote1", "two")), 110);
        StyleArea *sa = w.view()->styleArea();
        QVERIFY(sa);
        QTRY_VERIFY(sa->rows().size() >= 2);
        QTextCursor c(w.document()->story());
        c.setPosition(2);
        insertText(*w.document(), c, QStringLiteral("XY"));
        w.view()->setCursor(c);
        w.refreshNow();
        QCOMPARE(w.document()->story()->toPlainText().left(5), QStringLiteral("onXYe"));
        QAction *undo = w.act(QStringLiteral("edit.undo"));
        QVERIFY(undo->isEnabled());
        QSignalSpy spy(undo, &QAction::triggered);
        sa->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(sa->hasFocus());
        const QKeyCombination key = QKeySequence(QKeySequence::Undo)[0];
        QTest::keyClick(sa, key.key(), key.keyboardModifiers());
        QCOMPARE(spy.count(), 1);   // (the shortcut path: the strip does not claim the key)
    }

    void leavingDraftMidDragEndsTheDragAndAMoveWithNoButtonNeverResizes()
    {
        const StyleWidthReset reset;
        WriteWindow w;
        draftWithStyleArea(w, areaDoc(areaPara("Quote1", "one") + areaPara("Normal", "two")), 90);
        StyleArea *sa = w.view()->styleArea();
        QVERIFY(sa);
        QTRY_VERIFY(sa->rows().size() >= 2);
        auto move = [sa](int x, Qt::MouseButtons buttons) {
            const QPoint p(x, 30);
            QMouseEvent e(QEvent::MouseMove, p, sa->mapToGlobal(p), Qt::NoButton, buttons, Qt::NoModifier);
            QCoreApplication::sendEvent(sa, &e);
        };
        auto release = [sa](int x) {
            const QPoint p(x, 30);
            QMouseEvent e(QEvent::MouseButtonRelease, p, sa->mapToGlobal(p), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(sa, &e);
        };
        auto press = [sa](int x) {
            const QPoint p(x, 30);
            QMouseEvent e(QEvent::MouseButtonPress, p, sa->mapToGlobal(p), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(sa, &e);
        };
        // A: the pointer leaves with the button still down; the strip is hidden, then shown again.
        press(sa->width() - 2);
        move(sa->width() + 8, Qt::LeftButton);
        QCOMPARE(sa->areaWidth(), 100);
        w.act(QStringLiteral("view.printLayout"))->trigger();
        QVERIFY(!sa->isVisible());
        w.act(QStringLiteral("view.draft"))->trigger();
        QTRY_VERIFY(sa->isVisible());
        move(sa->width() + 40, Qt::LeftButton);
        QCOMPARE(sa->areaWidth(), 100);
        release(sa->width());
        // B: a move that arrives with no button down ends a drag.
        press(sa->width() - 2);
        move(sa->width() + 8, Qt::LeftButton);
        QCOMPARE(sa->areaWidth(), 110);
        move(sa->width() + 40, Qt::NoButton);
        QCOMPARE(sa->areaWidth(), 110);
        release(sa->width());
    }

    void aStyleChangeShowsInTheNamesOfBothViewsOfTheDocument()
    {
        const StyleWidthReset reset;
        WriteWindow w;
        draftWithStyleArea(w, areaDoc(areaPara("Normal", "one") + areaPara("Normal", "two")), 110);
        w.outlineView()->setStyleAreaWidth(110);
        StyleArea *draft = w.view()->styleArea();
        QVERIFY(draft);
        QTRY_COMPARE(draft->shownNames().mid(0, 2), (QStringList{"Normal", "Normal"}));
        QTextCursor c(w.document()->story());
        c.setPosition(w.document()->story()->findBlockByNumber(1).position());
        applyParagraphStyle(*w.document(), c, QStringLiteral("Quote1"));
        w.view()->setCursor(c);
        w.refreshNow();
        QTRY_COMPARE(draft->shownNames().mid(0, 2), (QStringList{"Normal", "Quote Style"}));
        w.act(QStringLiteral("view.outline"))->trigger();
        QVERIFY(w.outlineMode());
        StyleArea *outline = w.outlineView()->styleArea();
        QVERIFY(outline);
        QTRY_COMPARE(outline->shownNames().mid(0, 2), (QStringList{"Normal", "Quote Style"}));
        QTextCursor d(w.document()->story());
        d.setPosition(0);
        applyParagraphStyle(*w.document(), d, QStringLiteral("Long1"));
        w.outlineView()->rebuild();
        QTRY_COMPARE(outline->shownNames().mid(0, 2), (QStringList{"An unusually long style name that cannot fit in a narrow strip", "Quote Style"}));
        w.act(QStringLiteral("view.draft"))->trigger();
        QTRY_COMPARE(draft->shownNames().mid(0, 2), (QStringList{"An unusually long style name that cannot fit in a narrow strip", "Quote Style"}));
    }

    // Pictures of the strip for the person who asked for it (only where JW_SHOT_DIR names a folder).
    void theStyleAreaScreenshots()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/><w:tblBorders><w:top w:val=\"single\" w:sz=\"4\"/><w:left w:val=\"single\" w:sz=\"4\"/><w:bottom w:val=\"single\" w:sz=\"4\"/><w:right w:val=\"single\" w:sz=\"4\"/><w:insideH w:val=\"single\" w:sz=\"4\"/><w:insideV w:val=\"single\" w:sz=\"4\"/></w:tblBorders></w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/><w:gridCol w:w=\"3000\"/></w:tblGrid>"
                                 "<w:tr>" + areaCell(areaPara("Quote1", "Cell one")) + areaCell(areaPara("Long1", "Cell two")) + "</w:tr>"
                                 "<w:tr>" + areaCell(areaPara("Long1", "Cell three")) + areaCell(areaPara("Normal", "Cell four")) + "</w:tr></w:tbl>";
        const QByteArray body = areaPara("Quote1", "A paragraph in the quote style.") + areaPara("Normal", "Plain text in the normal style, long enough to wrap onto a second line so that the name stays level with the first line only.") + areaPara("Long1", "A paragraph with a very long style name.") + table + areaPara("Normal", "After the table.");
        const int widths[] = {140, 60};
        const char *names[] = {"stylearea-shown.png", "stylearea-narrow.png"};
        for (int i = 0; i < 2; ++i) {
            WriteWindow w;
            draftWithStyleArea(w, areaDoc(body), widths[i]);
            QTRY_VERIFY(w.view()->styleArea() && w.view()->styleArea()->rows().size() >= 6);
            settleTurns();
            QVERIFY(w.grab().save(QDir(dir).filePath(QString::fromLatin1(names[i]))));
        }
    }

    // ---------------------------------------------------------------- Layout
    void theHyphenationZoneAndLimitAreReadSetAndSaved()
    {
        QString err;
        auto doc = WriteDoc::fromDocx(makeDocx("<w:p><w:r><w:t>x</w:t></w:r></w:p>", "<w:autoHyphenation/><w:consecutiveHyphenLimit w:val=\"2\"/><w:hyphenationZone w:val=\"720\"/>"), &err);
        QVERIFY(doc);
        QCOMPARE(doc->hyphenationZone(), 36.0);
        QCOMPARE(doc->hyphenLimit(), 2);
        doc->setHyphenation(10.0, 3);
        QCOMPARE(doc->hyphenationZone(), 10.0);
        QCOMPARE(doc->hyphenLimit(), 3);
        const QByteArray settings = settingsXml(doc->toDocx());
        QVERIFY2(settings.contains("<w:consecutiveHyphenLimit w:val=\"3\"/>"), settings.constData());
        QVERIFY2(settings.contains("<w:hyphenationZone w:val=\"200\"/>"), settings.constData());
        // (The schema's order: auto, limit, zone.)
        QVERIFY(settings.indexOf("autoHyphenation") < settings.indexOf("consecutiveHyphenLimit"));
        QVERIFY(settings.indexOf("consecutiveHyphenLimit") < settings.indexOf("hyphenationZone"));
        auto again = WriteDoc::fromDocx(doc->toDocx(), &err);
        QVERIFY(again);
        QCOMPARE(again->hyphenationZone(), 10.0);
        QCOMPARE(again->hyphenLimit(), 3);
        // Put back to the usual, the settings say nothing of them.
        doc->setHyphenation(18.0, 0);
        const QByteArray plain = settingsXml(doc->toDocx());
        QVERIFY(!plain.contains("consecutiveHyphenLimit") && !plain.contains("hyphenationZone"));
    }

    void wordsInCapitalsAreHyphenatedUnlessTheSettingsSayNot()
    {
        auto on = capsDoc("<w:autoHyphenation/>");
        QVERIFY(on);
        QVERIFY(on->hyphenateCaps());
        QVERIFY2(hyphenRun(*on).first >= 1, qPrintable(QString::number(hyphenRun(*on).first)));
        auto off = capsDoc("<w:autoHyphenation/><w:doNotHyphenateCaps/>");
        QVERIFY(off);
        QVERIFY(!off->hyphenateCaps());
        QCOMPARE(hyphenRun(*off).first, 0);
        // The choice is the document's: set, it lays the lines out again, undoes, and is saved in the schema's place (after the zone, before the compatibility part).
        off->setHyphenateCaps(true);
        QVERIFY(hyphenRun(*off).first >= 1);
        const QByteArray plain = settingsXml(off->toDocx());
        QVERIFY2(!plain.contains("doNotHyphenateCaps"), plain.constData());
        on->setHyphenateCaps(false);
        QCOMPARE(hyphenRun(*on).first, 0);
        const QByteArray settings = settingsXml(on->toDocx());
        QVERIFY2(settings.contains("<w:doNotHyphenateCaps/>"), settings.constData());
        QVERIFY(settings.indexOf("autoHyphenation") < settings.indexOf("doNotHyphenateCaps"));
        QString err;
        auto again = WriteDoc::fromDocx(on->toDocx(), &err);
        QVERIFY(again);
        QVERIFY(!again->hyphenateCaps());
        on->undo();
        QVERIFY(on->hyphenateCaps());
    }

    void hyphenateCapsOnTheLayoutTabFollowsAutomaticHyphenation()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        QVERIFY(w.act("layout.hyphenation.caps"));
        QVERIFY(!w.act("layout.hyphenation.caps")->isEnabled());   // (nothing is hyphenated, so there is nothing to choose)
        w.act(QStringLiteral("layout.hyphenation.auto"))->trigger();
        QTRY_VERIFY(w.act("layout.hyphenation.caps")->isEnabled());
        QVERIFY(w.act("layout.hyphenation.caps")->isChecked());
        w.act(QStringLiteral("layout.hyphenation.caps"))->trigger();
        QVERIFY(!w.document()->hyphenateCaps());
        QVERIFY(!w.act("layout.hyphenation.caps")->isChecked());
    }

    void theLimitKeepsLinesFromEndingInAHyphenTooManyTimesInARow()
    {
        auto none = narrowDoc("<w:autoHyphenation/>");
        QVERIFY(none);
        const QPair<int, int> free = hyphenRun(*none);
        QVERIFY2(free.first >= 3, qPrintable(QString::number(free.first)));   // (there are long runs without a limit)
        auto one = narrowDoc("<w:autoHyphenation/><w:consecutiveHyphenLimit w:val=\"1\"/>");
        QVERIFY(one);
        const QPair<int, int> limited = hyphenRun(*one);
        QCOMPARE(limited.first, 1);
        QVERIFY(limited.second >= free.second);   // (words moved down whole take no fewer lines)
        auto two = narrowDoc("<w:autoHyphenation/><w:consecutiveHyphenLimit w:val=\"2\"/>");
        QVERIFY(hyphenRun(*two).first <= free.first);
        QVERIFY(hyphenRun(*two).first >= limited.first);
    }

    void hyphenationOptionsOnTheLayoutTabSetTheZoneAndLimit()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        double seenZone = 0;
        int seenLimit = -1;
        w.setHyphenationAsker([&](double &zone, int &limit) {
            seenZone = zone;
            seenLimit = limit;
            zone = 24;
            limit = 2;
            return true;
        });
        w.act(QStringLiteral("layout.hyphenation.options"))->trigger();
        QCOMPARE(seenZone, 18.0);
        QCOMPARE(seenLimit, 0);
        QCOMPARE(w.document()->hyphenationZone(), 24.0);
        QCOMPARE(w.document()->hyphenLimit(), 2);
        w.setHyphenationAsker([](double &, int &) { return false; });
        w.act(QStringLiteral("layout.hyphenation.options"))->trigger();
        QCOMPARE(w.document()->hyphenLimit(), 2);
    }

    // ---------------------------------------------------------------- Arrange
    void floatingPicturesMoveForwardAndBackwardInTheLayers()
    {
        auto doc = WriteDoc::blank();
        QTextCursor c(doc->story());
        for (int i = 0; i < 3; ++i) {
            QCOMPARE(insertPicture(*doc, c, bluePng(), QStringLiteral("p%1").arg(i), PictureWrap::Square), PictureResult::Ok);
            insertText(*doc, c, QStringLiteral(" "));
        }
        QCOMPARE(insertPicture(*doc, c, bluePng(), QStringLiteral("flat")), PictureResult::Ok);   // (in line with the text: no layer)
        const QList<int> at = picturePositions(*doc);
        QCOMPARE(at.size(), 4);
        QVERIFY(!canOrderPicture(*doc, at[3], PictureOrder::BringToFront));
        QVERIFY(!setPictureOrder(*doc, at[3], PictureOrder::BringToFront));
        // Level to begin with (a new picture is at the usual height), the last of them is the one in front: none to bring to the front, a place to send to the back.
        QVERIFY(canOrderPicture(*doc, at[2], PictureOrder::SendToBack));
        QVERIFY(setPictureOrder(*doc, at[2], PictureOrder::SendToBack));
        QList<qint64> z = pictureHeights(doc->toDocx());
        QCOMPARE(z.size(), 3);
        QVERIFY2(z[2] < z[0] && z[2] < z[1], qPrintable(QString::number(z[2])));
        // The first to the front: above both.
        QVERIFY(setPictureOrder(*doc, at[0], PictureOrder::BringToFront));
        z = pictureHeights(doc->toDocx());
        QVERIFY(z[0] > z[1] && z[0] > z[2] && z[1] > z[2]);
        QVERIFY(!canOrderPicture(*doc, at[0], PictureOrder::BringToFront));
        // The one at the back goes one forward: above the middle one, below the front one.
        QVERIFY(setPictureOrder(*doc, at[2], PictureOrder::BringForward));
        z = pictureHeights(doc->toDocx());
        QVERIFY2(z[2] > z[1] && z[2] < z[0], qPrintable(QString::number(z[0]) + "," + QString::number(z[1]) + "," + QString::number(z[2])));
        // And one backward again, which is one step of the history each time.
        QVERIFY(setPictureOrder(*doc, at[2], PictureOrder::SendBackward));
        z = pictureHeights(doc->toDocx());
        QVERIFY(z[2] < z[1]);
        QVERIFY(doc->undo());
        z = pictureHeights(doc->toDocx());
        QVERIFY(z[2] > z[1] && z[2] < z[0]);
        // The lowest one sent backward goes behind the text; one more step forward brings it out in front of it again.
        QVERIFY(setPictureOrder(*doc, at[1], PictureOrder::SendBackward));
        QCOMPARE(pictureAt(*doc, doc->story(), at[1]).wrap, PictureWrap::BehindText);
        QVERIFY(!canOrderPicture(*doc, at[1], PictureOrder::SendBackward));
        QVERIFY(setPictureOrder(*doc, at[1], PictureOrder::BringForward));
        QCOMPARE(pictureAt(*doc, doc->story(), at[1]).wrap, PictureWrap::InFrontOfText);
        // The file reads back with the same layers.
        QString err;
        auto again = WriteDoc::fromDocx(doc->toDocx(), &err);
        QVERIFY(again);
        QCOMPARE(pictureHeights(again->toDocx()), pictureHeights(doc->toDocx()));
    }

    // ---------------------------------------------------------------- Insert Alignment Tab
    void anAlignmentTabInAHeaderIsSavedAsAnAbsolutePositionTab()
    {
        auto doc = WriteDoc::blank();
        QVERIFY(doc->createHeaderFooter(0, false, WriteDoc::kDefaultSlot));
        QTextDocument *header = doc->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot);
        QVERIFY(header);
        QTextCursor c(header);
        insertText(*doc, c, QStringLiteral("Left"));
        QVERIFY(insertAlignmentTab(*doc, c, QStringLiteral("center"), QStringLiteral("margin"), QStringLiteral("dot")));
        insertText(*doc, c, QStringLiteral("Middle"));
        QVERIFY(insertAlignmentTab(*doc, c, QStringLiteral("right"), QStringLiteral("indent"), QStringLiteral("none")));
        insertText(*doc, c, QStringLiteral("Right"));
        QVERIFY(!insertAlignmentTab(*doc, c, QStringLiteral("sideways"), QStringLiteral("margin"), QStringLiteral("none")));   // (not one of the three)
        // Each is a step, and the tab is one character that the layout sets as a tab at the place it says.
        QCOMPARE(header->toPlainText().count(QChar::ObjectReplacementCharacter), 2);
        QVERIFY(header->toPlainText().startsWith(QStringLiteral("Left")));
        const QByteArray saved = doc->toDocx();
        office::Package p;
        p.read(saved);
        QByteArray headerXml;
        for (const QString &name : p.partNames())
            if (name.contains(QStringLiteral("header"), Qt::CaseInsensitive) && name.endsWith(QStringLiteral(".xml")) && !name.contains(QStringLiteral("_rels"))) headerXml = p.part(name);
        QVERIFY(!headerXml.isEmpty());
        QVERIFY2(headerXml.contains("w:relativeTo=\"margin\"") && headerXml.contains("w:alignment=\"center\"") && headerXml.contains("w:leader=\"dot\""), headerXml.constData());
        QVERIFY2(headerXml.contains("w:relativeTo=\"indent\"") && headerXml.contains("w:alignment=\"right\""), headerXml.constData());
        QCOMPARE(headerXml.count("<w:ptab "), 2);
        // Opened again, the tabs are still there, still in their place.
        QString err;
        auto again = WriteDoc::fromDocx(saved, &err);
        QVERIFY(again);
        QTextDocument *story = again->headerFooterStory(0, false, WriteDoc::kDefaultSlot);
        QVERIFY(story);
        QCOMPARE(story->toPlainText().count(QLatin1Char('\t')), 2);   // (read back, an absolute position tab is a tab that goes where it says)
        QStringList aligned;
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it)
                if (it.fragment().charFormat().hasProperty(tp::AlignTab)) aligned << it.fragment().charFormat().stringProperty(tp::AlignTab);
        QCOMPARE(aligned, (QStringList{QStringLiteral("center:margin:dot"), QStringLiteral("right:indent:none")}));
        QVERIFY(doc->undo());
        QCOMPARE(header->toPlainText().count(QChar::ObjectReplacementCharacter), 2);   // (the last text typed is the step undone, not a tab)
    }

    void insertAlignmentTabOnTheHeaderAndFooterTabAsksForItsPlace()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        QVERIFY(w.act("hf.alignmentTab"));
        QVERIFY(!w.act("hf.alignmentTab")->isEnabled());
        w.view()->paginateAll();
        QVERIFY(w.view()->enterHeaderFooter(0, false, true));
        w.refreshNow();
        QVERIFY(w.act("hf.alignmentTab")->isEnabled());
        QStringList asked;
        w.setAlignmentTabAsker([&](QString &alignment, QString &relativeTo, QString &leader) {
            asked << alignment << relativeTo << leader;
            alignment = QStringLiteral("right");
            leader = QStringLiteral("hyphen");
            return true;
        });
        w.act(QStringLiteral("hf.alignmentTab"))->trigger();
        QCOMPARE(asked, (QStringList{QStringLiteral("center"), QStringLiteral("margin"), QStringLiteral("none")}));   // (what a page number usually sits at: the middle, then offered again)
        QTextDocument *story = w.view()->headerFooterEdit().story;
        QVERIFY(story);
        QCOMPARE(story->toPlainText().count(QChar::ObjectReplacementCharacter), 1);
        w.setAlignmentTabAsker([](QString &, QString &, QString &) { return false; });
        w.act(QStringLiteral("hf.alignmentTab"))->trigger();
        QCOMPARE(story->toPlainText().count(QChar::ObjectReplacementCharacter), 1);
    }

    // The Header & Footer tab inserts fields (Field…) and saved blocks at the caret in the header, as the text has them; a block set on a page of its own goes in as a paragraph.
    void theHeaderTabInsertsAFieldAndASavedBlock()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        QVERIFY(w.act("hf.field"));
        QVERIFY(!w.act("hf.field")->isEnabled());
        w.view()->paginateAll();
        QVERIFY(w.view()->enterHeaderFooter(0, false, true));
        w.refreshNow();
        QVERIFY(w.act("hf.field")->isEnabled());
        QTextDocument *story = w.view()->headerFooterEdit().story;
        QVERIFY(story);
        // Field…: a field of the list, in the header
        withDialog([&] { w.act("hf.field")->trigger(); }, QStringLiteral("fieldDialog"), [&](QDialog *d) { d->findChild<QLineEdit *>(QStringLiteral("fieldCode"))->setText(QStringLiteral("NUMWORDS")); });
        QVERIFY(w.document()->toDocx().size() > 0);
        office::Package pkg;
        pkg.read(w.document()->toDocx());
        bool inHeader = false;
        for (const QString &name : pkg.partNames())
            if (name.contains(QLatin1String("header")) && pkg.part(name).contains("NUMWORDS")) inHeader = true;
        QVERIFY2(inHeader, "the field is in the header part of the saved file");
        // A saved block: its words in the header; "on a page of its own" is a paragraph of its own there
        std::unique_ptr<WriteDoc> blank = WriteDoc::blank();
        QTextCursor in(blank->story());
        insertText(*blank, in, QStringLiteral("Block words"));
        jp::BlockInfo info;
        info.name = QStringLiteral("B");
        info.format = QStringLiteral("docx");
        info.insertAs = jp::BlockInsert::Page;
        QVERIFY(w.insertSavedBlock(info, blank->toDocx()));
        QVERIFY2(story->toPlainText().contains(QStringLiteral("Block words")), qPrintable(story->toPlainText()));
        QVERIFY(!story->toPlainText().contains(QChar(0x000C)));
        // (what keeps the break out is the page break command itself: a header has no pages to break)
        QTextCursor at(story);
        at.setPosition(1);
        insertPageBreak(*w.document(), at);
        QVERIFY(!story->toPlainText().contains(QChar(0x000C)));
    }

    // ---------------------------------------------------------------- Pictures in headers and footers
    // Insert > Picture works while a header or a footer is edited: the picture is in line with the words there, kept by the header's own part, and saved and opened again in every format.
    void aPictureGoesInAHeaderAndAFooterAndIsKeptInEveryFormat()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("logo.png"));
        QVERIFY(headerPictureFile(file, 60, 30, QColor(20, 120, 220)));
        auto objectsIn = [](const QTextDocument *story) { return story ? story->toPlainText().count(QChar::ObjectReplacementCharacter) : -1; };
        QString docxPath = dir.filePath(QStringLiteral("hp.docx")), odtPath = dir.filePath(QStringLiteral("hp.odt")), rtfPath = dir.filePath(QStringLiteral("hp.rtf"));
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1100, 800);
            w.show();
            QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
            w.setPictureChooser([file] { return file; });
            w.view()->paginateAll();
            for (const bool footer : {false, true}) {
                QVERIFY(w.view()->enterHeaderFooter(0, footer, true));
                w.refreshNow();
                QVERIFY(w.act("insert.picture")->isEnabled());
                QVERIFY(w.act("insert.pictureClipboard")->isEnabled());
                QTextDocument *story = w.view()->headerFooterEdit().story;
                QVERIFY(story);
                w.act("insert.picture")->trigger();
                QCOMPARE(objectsIn(story), 1);
                QVERIFY(story->toPlainText().contains(QChar::ObjectReplacementCharacter));
                // (the body has none of it)
                QCOMPARE(objectsIn(w.document()->story()), 0);
            }
            // Undo takes the footer's picture out and Redo puts it back, as for the body's
            QTextDocument *footerStory = w.view()->headerFooterEdit().story;
            w.act("edit.undo")->trigger();
            QCOMPARE(objectsIn(footerStory), 0);
            w.act("edit.redo")->trigger();
            QCOMPARE(objectsIn(footerStory), 1);
            w.view()->leaveHeaderFooter();
            QVERIFY(w.document()->mediaBytes() > 0);
            // the body's own Picture command still goes to the body
            w.act("insert.picture")->trigger();
            QCOMPARE(objectsIn(w.document()->story()), 1);
            w.setSavePathChooser([&](const QString &, const QString &) { return docxPath; });
            QVERIFY(w.saveAs());
            w.setSavePathChooser([&](const QString &, const QString &) { return odtPath; });
            QVERIFY(w.saveAs());
            w.setSavePathChooser([&](const QString &, const QString &) { return rtfPath; });
            QVERIFY(w.saveAs());
        }
        // The .docx: each header part has the drawing and a relationship of its own to a picture part that is there
        {
            QFile f(docxPath);
            QVERIFY(f.open(QIODevice::ReadOnly));
            office::Package pkg;
            QVERIFY(pkg.read(f.readAll()));
            int withDrawing = 0;
            for (const QString &name : pkg.partNames()) {
                const QString lower = name.toLower();
                if (!(lower.contains(QLatin1String("/header")) || lower.contains(QLatin1String("/footer"))) || !lower.endsWith(QLatin1String(".xml"))) continue;
                const QByteArray xml = pkg.part(name);
                if (!xml.contains("<w:drawing")) continue;
                ++withDrawing;
                const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("r:embed=\"([^\"]+)\"")).match(QString::fromUtf8(xml));
                QVERIFY2(m.hasMatch(), qPrintable(name));
                bool found = false;
                for (const office::Relationship &r : pkg.relationships(name))
                    if (r.id == m.captured(1)) {
                        found = true;
                        QVERIFY2(!pkg.part(r.target).isEmpty(), qPrintable(r.target));
                        QCOMPARE(pkg.contentType(r.target), QStringLiteral("image/png"));
                    }
                QVERIFY2(found, qPrintable(name));
            }
            QCOMPARE(withDrawing, 2);
        }
        for (const QString &path : {docxPath, odtPath, rtfPath}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1100, 800);
            w.show();
            QVERIFY2(w.openFile(path), qPrintable(path));
            QCOMPARE(objectsIn(w.document()->story()), 1);
            w.view()->paginateAll();
            for (const bool footer : {false, true}) {
                QVERIFY(w.view()->enterHeaderFooter(0, footer));
                QVERIFY2(w.view()->headerFooterEdit().story, qPrintable(path));
                QCOMPARE(objectsIn(w.view()->headerFooterEdit().story), 1);
                w.view()->leaveHeaderFooter();
            }
        }
    }

    // A picture in a header is selected by the click that lands on it and by Insert; the Picture Format tab's size and alt text change it, as one step each, and Delete takes it out.
    void aPictureInAHeaderIsSelectedSizedDescribedAndDeleted()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("logo.png"));
        QVERIFY(headerPictureFile(file, 80, 40, QColor(200, 60, 20)));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        w.setPictureChooser([file] { return file; });
        w.view()->paginateAll();
        QVERIFY(w.view()->enterHeaderFooter(0, false, true));
        w.refreshNow();
        QTextDocument *story = w.view()->headerFooterEdit().story;
        QVERIFY(story);
        w.act("insert.picture")->trigger();
        // selected as it goes in: its commands are the tab's, and only those that hold for a picture there
        const int at = w.view()->selectedSidePicture();
        QVERIFY(at >= 0);
        QCOMPARE(w.view()->selectedPicture(), -1);   // (the text's selection is the text's)
        w.refreshNow();
        QVERIFY(w.act("picture.altText")->isEnabled());
        QVERIFY(w.act("picture.decorative")->isEnabled());
        QVERIFY(!w.act("picture.wrap.square")->isEnabled());
        QVERIFY(!w.act("picture.order.front")->isEnabled());
        auto *height = w.findChild<MeasureSpin *>(QStringLiteral("pictureHeightField"));
        auto *width = w.findChild<MeasureSpin *>(QStringLiteral("pictureWidthField"));
        QVERIFY(height && width);
        const double was = width->value();
        QVERIFY(was > 0);
        // size: the width field, the proportions kept
        width->setValue(was / 2);
        Q_EMIT width->editingFinished();
        QVERIFY(std::abs(pictureAt(*w.document(), story, w.view()->selectedSidePicture()).width - was / 2) < 0.01);
        QVERIFY(std::abs(pictureAt(*w.document(), story, w.view()->selectedSidePicture()).height * 2 - pictureAt(*w.document(), story, w.view()->selectedSidePicture()).width) < 0.01);
        w.act("edit.undo")->trigger();
        QVERIFY(std::abs(pictureAt(*w.document(), story, at).width - was) < 0.01);
        w.act("edit.redo")->trigger();
        QVERIFY(std::abs(pictureAt(*w.document(), story, at).width - was / 2) < 0.01);
        // alt text (the selection is put back first: Undo and Redo moved the caret)
        w.view()->selectSidePicture(at);
        withDialog([&] { w.act("picture.altText")->trigger(); }, QStringLiteral("altTextDialog"), [&](QDialog *d) { d->findChild<QPlainTextEdit *>(QStringLiteral("altText"))->setPlainText(QStringLiteral("The company logo")); });
        QCOMPARE(pictureAt(*w.document(), story, at).alt, QStringLiteral("The company logo"));
        // the text has none of it
        QCOMPARE(w.document()->story()->toPlainText().count(QChar::ObjectReplacementCharacter), 0);
        // saved: the size and the words are in the header part
        office::Package pkg;
        QVERIFY(pkg.read(w.document()->toDocx()));
        bool described = false;
        for (const QString &name : pkg.partNames())
            if (name.toLower().contains(QLatin1String("header")) && pkg.part(name).contains("The company logo")) described = true;
        QVERIFY(described);
        // a click on the picture selects it again, after the caret has moved off it
        w.view()->headerFooterEdit();
        QTextCursor &cursor = w.view()->cursor();
        cursor.setPosition(0);
        w.view()->viewport()->update();
        QVERIFY(w.view()->selectedSidePicture() < 0);
        QRectF rect;
        QVERIFY(w.view()->sidePictureRect(at, &rect));
        const QPoint centre = rect.center().toPoint();
        QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, centre);
        QCOMPARE(w.view()->selectedSidePicture(), at);
        // Delete takes it out, as one step
        w.view()->typeKey(Qt::Key_Delete, Qt::NoModifier);
        QCOMPARE(story->toPlainText().count(QChar::ObjectReplacementCharacter), 0);
        w.act("edit.undo")->trigger();
        QCOMPARE(story->toPlainText().count(QChar::ObjectReplacementCharacter), 1);
    }

    // A picture copied or cut from the text, a header, or a footer and pasted into another of them is saved with its own image part, in .docx and .odt, and opens again.
    void aPictureCopiedBetweenTheTextAndAHeaderOrFooterIsSavedWhole_data()
    {
        QTest::addColumn<int>("from");   // 0 the text, 1 a header, 2 a footer
        QTest::addColumn<int>("to");
        QTest::addColumn<bool>("cut");
        const char *names[] = {"text", "header", "footer"};
        for (int from = 0; from < 3; ++from)
            for (int to = 0; to < 3; ++to)
                for (const bool cut : {false, true})
                    if (from != to) QTest::addRow("%s to %s, %s", names[from], names[to], cut ? "cut" : "copy") << from << to << cut;
    }

    void aPictureCopiedBetweenTheTextAndAHeaderOrFooterIsSavedWhole()
    {
        QFETCH(int, from);
        QFETCH(int, to);
        QFETCH(bool, cut);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("logo.png"));
        QVERIFY(headerPictureFile(file, 60, 30, QColor(20, 120, 220)));
        auto objectsIn = [](const QTextDocument *story) { return story ? story->toPlainText().count(QChar::ObjectReplacementCharacter) : -1; };
        const QString docxPath = dir.filePath(QStringLiteral("pc.docx")), odtPath = dir.filePath(QStringLiteral("pc.odt"));
        auto enter = [](WriteWindow &w, int place) {
            if (place == 0) w.view()->leaveHeaderFooter();
            else QVERIFY(w.view()->enterHeaderFooter(0, place == 2, true));
            w.refreshNow();
        };
        auto storyOf = [](WriteWindow &w, int place) { return place == 0 ? w.document()->story() : w.view()->headerFooterEdit().story; };
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1100, 800);
            w.show();
            w.setPictureChooser([file] { return file; });
            w.view()->insertText(QStringLiteral("Some words."));
            w.view()->paginateAll();
            enter(w, from);
            w.act("insert.picture")->trigger();
            if (from == 0) {
                QTextCursor &c = w.view()->cursor();
                const int at = int(w.document()->story()->toPlainText().indexOf(QChar::ObjectReplacementCharacter));
                QVERIFY(at >= 0);
                c.setPosition(at);
                c.setPosition(at + 1, QTextCursor::KeepAnchor);
            } else {
                const int at = w.view()->selectedSidePicture();
                QVERIFY(at >= 0);
                w.view()->selectSidePicture(at);
            }
            w.refreshNow();
            QVERIFY(w.act(cut ? "edit.cut" : "edit.copy")->isEnabled());
            w.act(cut ? "edit.cut" : "edit.copy")->trigger();
            QCOMPARE(objectsIn(storyOf(w, from)), cut ? 0 : 1);
            enter(w, to);
            if (to == 0) w.view()->cursor().movePosition(QTextCursor::End);
            w.refreshNow();
            QVERIFY(w.act("edit.paste")->isEnabled());
            w.act("edit.paste")->trigger();
            QCOMPARE(objectsIn(storyOf(w, to)), 1);
            for (const QString &path : {docxPath, odtPath}) {
                w.setSavePathChooser([&](const QString &, const QString &) { return path; });
                QVERIFY(w.saveAs());
            }
        }
        {
            QFile f(docxPath);
            QVERIFY(f.open(QIODevice::ReadOnly));
            office::Package pkg;
            QVERIFY(pkg.read(f.readAll()));
            int drawings = 0;
            for (const QString &name : pkg.partNames()) {
                const QString lower = name.toLower();
                if (!lower.endsWith(QLatin1String(".xml")) || !(lower.endsWith(QLatin1String("/document.xml")) || lower.contains(QLatin1String("/header")) || lower.contains(QLatin1String("/footer")))) continue;
                const QString xml = QString::fromUtf8(pkg.part(name));
                drawings += int(xml.count(QLatin1String("<w:drawing")));
                QRegularExpressionMatchIterator it = QRegularExpression(QStringLiteral("r:embed=\"([^\"]+)\"")).globalMatch(xml);
                while (it.hasNext()) {
                    const QString id = it.next().captured(1);
                    bool found = false;
                    for (const office::Relationship &r : pkg.relationships(name))
                        if (r.id == id) {
                            found = true;
                            QVERIFY2(r.type.endsWith(QLatin1String("/image")), qPrintable(name + QLatin1Char(' ') + id + QLatin1Char(' ') + r.type));
                            QVERIFY2(!pkg.part(r.target).isEmpty(), qPrintable(r.target));
                        }
                    QVERIFY2(found, qPrintable(name + QLatin1Char(' ') + id));
                }
            }
            QCOMPARE(drawings, cut ? 1 : 2);
        }
        for (const QString &path : {docxPath, odtPath}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1100, 800);
            w.show();
            QVERIFY2(w.openFile(path), qPrintable(path));
            w.view()->paginateAll();
            for (int place = 0; place < 3; ++place) {
                enter(w, place);
                const int expected = (place == to ? 1 : 0) + (place == from && !cut ? 1 : 0);
                QCOMPARE(objectsIn(storyOf(w, place)), expected);
            }
        }
    }

    // A picture in a header or footer is stored once in a PDF, however many pages show it.
    void aHeaderPictureIsStoredOnceInAPdfHoweverManyPagesShowIt()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("logo.png"));
        QVERIFY(headerPictureFile(file, 60, 30, QColor(20, 120, 220)));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setPictureChooser([file] { return file; });
        QString text;
        for (int i = 0; i < 400; ++i) text += QStringLiteral("A line of words for the page.\n");
        w.view()->insertText(text);
        w.view()->paginateAll();
        for (const bool footer : {false, true}) {
            QVERIFY(w.view()->enterHeaderFooter(0, footer, true));
            w.refreshNow();
            w.act("insert.picture")->trigger();
        }
        w.view()->leaveHeaderFooter();
        w.view()->paginateAll();
        const int pages = w.view()->pageCount();
        QVERIFY(pages >= 6);
        QVector<int> all;
        for (int i = 0; i < pages; ++i) all.push_back(i);
        QString error;
        const QByteArray pdf = w.pdfBytes(all, &error);
        QVERIFY2(!pdf.isEmpty(), qPrintable(error));
        // (the header's picture and the footer's are the same picture: one image object for the whole file)
        int images = 0;
        for (qsizetype at = pdf.indexOf("/Subtype /Image"); at >= 0; at = pdf.indexOf("/Subtype /Image", at + 1)) ++images;
        QVERIFY2(images <= 2, qPrintable(QStringLiteral("%1 image objects on %2 pages").arg(images).arg(pages)));
    }

    // A header or footer picture is not made larger than its page has room for: no wider than the page, no taller than a quarter of the text height, its proportions kept.
    void aHeaderPictureCannotBeSizedPastThePage()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("logo.png"));
        QVERIFY(headerPictureFile(file, 60, 30, QColor(20, 120, 220)));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setPictureChooser([file] { return file; });
        w.view()->paginateAll();
        QVERIFY(w.view()->enterHeaderFooter(0, false, true));
        w.refreshNow();
        QTextDocument *story = w.view()->headerFooterEdit().story;
        QVERIFY(story);
        w.act("insert.picture")->trigger();
        const int at = w.view()->selectedSidePicture();
        QVERIFY(at >= 0);
        auto *width = w.findChild<MeasureSpin *>(QStringLiteral("pictureWidthField"));
        QVERIFY(width);
        width->setValue(width->maximum());
        Q_EMIT width->editingFinished();
        const PictureInfo now = pictureAt(*w.document(), story, w.view()->selectedSidePicture());
        const auto &sec = w.document()->flow().section(0);
        const double textHeight = sec.pageSize().height() - sec.margins.top() - sec.margins.bottom();
        QVERIFY2(now.width <= sec.pageSize().width() + 0.01 && now.height <= textHeight / 4 + 0.01, qPrintable(QStringLiteral("%1 by %2").arg(now.width).arg(now.height)));
        QVERIFY(std::abs(now.width / now.height - 2.0) < 0.01);
        // (the body's own pictures are not held to the header's share)
        QVERIFY(setPictureSize(*w.document(), w.view()->selectedSidePicture(), 100, 50));
        QVERIFY(std::abs(pictureAt(*w.document(), story, w.view()->selectedSidePicture()).width - 100) < 0.01);
    }

    // The handles drawn on a selected header picture pull its size: one Undo step, the picture stays selected, and a press on a handle without a pull changes nothing.
    void theHandlesOfAHeaderPictureResizeIt()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("logo.png"));
        QVERIFY(headerPictureFile(file, 60, 30, QColor(20, 120, 220)));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setPictureChooser([file] { return file; });
        w.view()->paginateAll();
        QVERIFY(w.view()->enterHeaderFooter(0, false, true));
        w.refreshNow();
        QTextDocument *story = w.view()->headerFooterEdit().story;
        w.act("insert.picture")->trigger();
        const int at = w.view()->selectedSidePicture();
        QVERIFY(at >= 0);
        QWidget *vp = w.view()->viewport();
        auto corner = [&] {
            QRectF r;
            if (!w.view()->sidePictureRect(w.view()->selectedSidePicture(), &r)) return QPoint();
            return r.bottomRight().toPoint();
        };
        const double was = pictureAt(*w.document(), story, at).width;
        // a press and release on the handle: nothing changes, the picture stays selected
        QPoint from = corner();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, from);
        QCOMPARE(w.view()->selectedSidePicture(), at);
        QCOMPARE(pictureAt(*w.document(), story, at).width, was);
        // the pull: the corner keeps the proportions
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(vp, from + QPoint(10, 5));
        QTest::mouseMove(vp, from + QPoint(30, 10));
        if (const QString shots = qEnvironmentVariable("JO_SHOT_DIR"); !shots.isEmpty()) {
            jp::applyUiTheme(1);
            QVERIFY(w.grab().save(QDir(shots).filePath(QStringLiteral("header-picture-mid-resize.png"))));
        }
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, from + QPoint(30, 10));
        QVERIFY(w.view()->selectedSidePicture() >= 0);
        const PictureInfo now = pictureAt(*w.document(), story, w.view()->selectedSidePicture());
        QVERIFY2(now.width > was + 10, qPrintable(QString::number(now.width)));
        QVERIFY(std::abs(now.width / now.height - 2.0) < 0.02);
        w.act("edit.undo")->trigger();
        QVERIFY(std::abs(pictureAt(*w.document(), story, w.view()->selectedSidePicture() >= 0 ? w.view()->selectedSidePicture() : at).width - was) < 0.01);
    }

    // Crop (by its handles and by percent), Fill, Fit, Aspect Ratio, Change Picture, Reset Picture, the colors, and Compress Pictures work for a picture in a header: they change that picture, not
    // one in the text, and a new file is kept by the header's own part, so that it is there when the document is opened again.
    void aHeaderPictureIsCroppedChangedResetAndCompressed()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString first = dir.filePath(QStringLiteral("first.png")), body = dir.filePath(QStringLiteral("body.png")), second = dir.filePath(QStringLiteral("second.png")),
                      tall = dir.filePath(QStringLiteral("tall.png"));
        QVERIFY(headerPictureFile(first, 400, 100, QColor(200, 60, 20)));
        QVERIFY(headerPictureFile(body, 90, 90, QColor(10, 150, 40)));
        QVERIFY(headerPictureFile(second, 800, 200, QColor(20, 30, 210)));
        QVERIFY(headerPictureFile(tall, 100, 900, QColor(120, 30, 110)));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QString file = body;
        w.setPictureChooser([&file] { return file; });
        w.act("insert.picture")->trigger();
        w.view()->paginateAll();
        const int inText = w.view()->selectedPicture();
        QVERIFY(inText >= 0);
        WriteDoc *doc = w.document();
        const double textWidth = pictureAt(*doc, doc->story(), inText).width;
        QVERIFY(w.view()->enterHeaderFooter(0, false, true));
        w.refreshNow();
        QTextDocument *story = w.view()->headerFooterEdit().story;
        file = first;
        w.act("insert.picture")->trigger();
        const int at = w.view()->selectedSidePicture();
        QVERIFY(at >= 0);
        w.refreshNow();
        for (const char *id : {"picture.crop", "picture.cropHandles", "picture.fill", "picture.fit", "picture.aspect.1x1", "picture.change", "picture.compress", "picture.recolor.gray"}) {
            QVERIFY2(w.act(id)->isEnabled(), id);
            QVERIFY2(!w.act(id)->toolTip().contains(QStringLiteral("is off for")), id);
        }
        auto info = [&] { return pictureAt(*doc, story, at); };
        const double whole = info().width, high = info().height;
        QCOMPARE(whole, 300.0);
        // By its handles: the right one in by 60 points.
        w.act("picture.cropHandles")->trigger();
        QVERIFY(w.view()->cropMode());
        QRectF r;
        QVERIFY(w.view()->sidePictureRect(at, &r));
        const double s = w.view()->zoom() * 96.0 / 72.0;
        const QPoint from = QPointF(r.right(), r.center().y()).toPoint(), to = QPointF(r.right() - 60 * s, r.center().y()).toPoint();
        QWidget *vp = w.view()->viewport();
        const qsizetype uncropped = doc->undoNames(100).size();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(vp, from + (to - from) / 2);
        QTest::mouseMove(vp, to);
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, to);
        QVERIFY2(std::abs(info().cropRight - 60 / whole) < 0.01, qPrintable(QString::number(info().cropRight)));
        QVERIFY(std::abs(info().width - (whole - 60)) < 1.0);
        QCOMPARE(info().height, high);
        QVERIFY(w.view()->cropMode());
        QTest::keyClick(vp, Qt::Key_Escape);
        QVERIFY(!w.view()->cropMode());
        QVERIFY(w.view()->headerFooterEdit().active);
        QCOMPARE(doc->undoNames(100).size(), uncropped + 1);
        w.act("edit.undo")->trigger();
        QCOMPARE(info().cropRight, 0.0);
        QCOMPARE(w.view()->selectedSidePicture(), at);
        w.act("edit.redo")->trigger();
        QVERIFY(std::abs(info().cropRight - 60 / whole) < 0.01);
        QCOMPARE(w.view()->selectedSidePicture(), at);
        // Reset gives the whole picture back.
        w.refreshNow();
        QVERIFY(w.act("picture.reset")->isEnabled());
        w.act("picture.reset")->trigger();
        QCOMPARE(info().cropRight, 0.0);
        QVERIFY(std::abs(info().width - whole) < 0.1);
        // By percent, in the box, which begins with what the header's picture has.
        withDialog([&] { w.act("picture.crop")->trigger(); }, QStringLiteral("cropDialog"), [&](QDialog *d) {
            QCOMPARE(d->findChild<QDoubleSpinBox *>(QStringLiteral("cropRight"))->value(), 0.0);
            d->findChild<QDoubleSpinBox *>(QStringLiteral("cropLeft"))->setValue(25);
        });
        QVERIFY(std::abs(info().cropLeft - 0.25) < 0.0001);
        // Aspect Ratio cuts what shows to a square, off the middle of the picture now; Fill takes the middle, and Fit gives the whole picture again, in its own shape. (Both need the size of the
        // header's file.)
        w.act("picture.aspect.1x1")->trigger();
        QVERIFY(std::abs(info().width - info().height) < 0.1);
        QVERIFY(std::abs(info().cropLeft - 0.5) < 0.001);
        w.act("picture.fill")->trigger();
        QVERIFY2(std::abs(info().cropLeft - 0.375) < 0.001 && std::abs(info().cropRight - 0.375) < 0.001, qPrintable(QString::number(info().cropLeft)));
        w.act("picture.fit")->trigger();
        QVERIFY(std::abs(info().cropLeft) < 0.001 && std::abs(info().width / info().height - 4) < 0.05);
        w.act("picture.reset")->trigger();
        // Its colors.
        w.act("picture.recolor.gray")->trigger();
        QVERIFY(info().grayscale);
        w.act("picture.recolor.none")->trigger();
        QVERIFY(!info().grayscale);
        // Another file: a tall one is made to fit the header.
        file = tall;
        const qsizetype steps = doc->undoNames(100).size();
        const double highBefore = info().height;
        w.act("picture.change")->trigger();
        const flow::Section &sec = doc->flow().section(0);
        QVERIFY2(info().height <= (sec.pageSize().height() - sec.margins.top() - sec.margins.bottom()) / 4 + 0.1, qPrintable(QString::number(info().height)));
        QVERIFY(std::abs(info().height / info().width - 9) < 0.1);
        // One step, which Undo takes back and Redo does again: the header stays the one being edited, with the picture selected.
        QCOMPARE(doc->undoNames(100).size(), steps + 1);
        const double tallHigh = info().height;
        for (int round = 0; round < 2; ++round) {
            w.act("edit.undo")->trigger();
            QVERIFY(w.view()->headerFooterEdit().active);
            QCOMPARE(w.view()->headerFooterEdit().story, story);
            QCOMPARE(w.view()->selectedSidePicture(), at);
            QCOMPARE(doc->undoNames(100).size(), steps);
            QCOMPARE(info().height, highBefore);
            QCOMPARE(pictureWholeImageAt(*doc, at).size(), QSize(400, 100));
            if (round == 1) break;
            w.act("edit.redo")->trigger();
            QVERIFY(w.view()->headerFooterEdit().active);
            QCOMPARE(w.view()->selectedSidePicture(), at);
            QCOMPARE(doc->undoNames(100).size(), steps + 1);
            QCOMPARE(info().height, tallHigh);
            QCOMPARE(pictureWholeImageAt(*doc, at).size(), QSize(100, 900));
        }
        file = second;
        w.act("picture.change")->trigger();
        // Compress Pictures, for the selected one: it is the header's that is made smaller.
        QCOMPARE(w.view()->selectedSidePicture(), at);
        QVERIFY(w.compressPictures(30, false, false) > 0);
        QCOMPARE(pictureAt(*doc, doc->story(), inText).width, textWidth);
        // Saved and opened again: each picture is its own, and none of the files that were let go of is left.
        auto back = WriteDoc::fromDocx(doc->toDocx());
        QVERIFY(back);
        QTextDocument *header = back->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot);
        QVERIFY(header);
        back->setPictureStory(header);
        const QImage kept = pictureWholeImageAt(*back, at);
        QVERIFY(!kept.isNull());
        QVERIFY2(kept.width() < 800, qPrintable(QString::number(kept.width())));
        const QColor color = kept.pixelColor(kept.width() / 2, kept.height() / 2);
        QVERIFY2(color.blue() > 150 && color.red() < 80, qPrintable(color.name()));
        back->setPictureStory(nullptr);
        QCOMPARE(pictureWholeImageAt(*back, inText).size(), QSize(90, 90));
    }

    void whatIsDoneToAPictureOfAHeaderOrFooterIsSaved_data()
    {
        QTest::addColumn<bool>("footer");
        QTest::addColumn<int>("slot");
        QTest::newRow("header") << false << int(WriteDoc::kDefaultSlot);
        QTest::newRow("footer") << true << int(WriteDoc::kDefaultSlot);
        QTest::newRow("first page's header") << false << int(WriteDoc::kFirstSlot);
        QTest::newRow("first page's footer") << true << int(WriteDoc::kFirstSlot);
    }
    // The crop, the shape Aspect Ratio gives, a reset picture, another file, the colors, and the filters are in the file when it is opened again, for a header, a footer, and those of a first page.
    void whatIsDoneToAPictureOfAHeaderOrFooterIsSaved()
    {
        QFETCH(bool, footer);
        QFETCH(int, slot);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString first = dir.filePath(QStringLiteral("first.png")), second = dir.filePath(QStringLiteral("second.png"));
        QVERIFY(headerPictureFile(first, 96, 48, QColor(200, 60, 20)));
        QVERIFY(headerPictureFile(second, 120, 30, QColor(20, 30, 210)));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QString file;
        w.setPictureChooser([&file] { return file; });
        w.view()->paginateAll();
        WriteDoc *doc = w.document();
        if (slot == WriteDoc::kFirstSlot) doc->setDifferentFirstPage(0, true);
        QVERIFY(w.view()->enterHeaderFooterFor(0, footer, slot, 0, true));
        w.refreshNow();
        QTextDocument *story = w.view()->headerFooterEdit().story;
        // seven pictures, and what is done to each
        const QVector<QByteArrayList> done{{"crop"}, {"picture.aspect.1x1"}, {"crop", "picture.reset"}, {"change"}, {"picture.correct.brightness.20", "picture.correct.contrast.-20"}, {"picture.recolor.bw"}, {"pic.sharpen.50", "pic.temperature.50"}};
        for (int i = 0; i < done.size(); ++i) {
            QTextCursor end(story);
            end.movePosition(QTextCursor::End);
            w.view()->setCursor(end);
            file = first;
            w.act("insert.picture")->trigger();
            QCOMPARE(w.view()->selectedSidePicture(), i);
            w.refreshNow();
            for (const QByteArray &id : done[i]) {
                if (id == "crop") {
                    withDialog([&] { w.act("picture.crop")->trigger(); }, QStringLiteral("cropDialog"), [&](QDialog *d) { d->findChild<QDoubleSpinBox *>(QStringLiteral("cropLeft"))->setValue(25); });
                } else if (id == "change") {
                    file = second;
                    w.act("picture.change")->trigger();
                } else {
                    QVERIFY2(w.act(id.constData())->isEnabled(), id.constData());
                    w.act(id.constData())->trigger();
                }
                QCOMPARE(w.view()->selectedSidePicture(), i);
                w.refreshNow();
            }
        }
        QVector<PictureInfo> were;
        for (int i = 0; i < done.size(); ++i) were << pictureAt(*doc, story, i);
        auto back = WriteDoc::fromDocx(doc->toDocx());
        QVERIFY(back);
        QTextDocument *side = back->editableHeaderFooter(0, footer, slot);
        QVERIFY(side);
        back->setPictureStory(side);
        for (int i = 0; i < done.size(); ++i) {
            const PictureInfo now = pictureAt(*back, side, i);
            QVERIFY2(now.valid, qPrintable(QString::number(i)));
            QVERIFY2(std::abs(now.width - were[i].width) < 0.1 && std::abs(now.height - were[i].height) < 0.1, qPrintable(QString::number(i)));
            QVERIFY(std::abs(now.cropLeft - were[i].cropLeft) < 0.0001 && std::abs(now.cropRight - were[i].cropRight) < 0.0001);
            QCOMPARE(pictureWholeImageAt(*back, i).size(), i == 3 ? QSize(120, 30) : QSize(96, 48));
        }
        auto of = [&](int i) { return pictureAt(*back, side, i); };
        QVERIFY(std::abs(of(0).cropLeft - 0.25) < 0.0001 && std::abs(of(0).width - 54) < 0.1 && std::abs(of(0).height - 36) < 0.1);
        QVERIFY(std::abs(of(1).width - of(1).height) < 0.1 && std::abs(of(1).cropLeft - 0.25) < 0.001 && std::abs(of(1).cropRight - 0.25) < 0.001);
        QVERIFY(of(2).cropLeft == 0 && std::abs(of(2).width - 72) < 0.1 && std::abs(of(2).height - 36) < 0.1);
        QVERIFY(std::abs(of(3).width / of(3).height - 4) < 0.02);   // (the new file's own shape)
        QVERIFY(std::abs(of(4).brightness - 0.2) < 0.001 && std::abs(of(4).contrast + 0.2) < 0.001);
        QVERIFY(of(5).blackWhite && !of(4).blackWhite);
        QVERIFY(of(6).filters.size() == 2 && of(5).filters.isEmpty());
        QCOMPARE(pictureOriginalAt(*back, 6, nullptr).size(), QSize(96, 48));
    }

    // A picture set at a place in a header has no handles to pull: Crop is off for it and its tip says why, and the crop by percent works.
    void cropWithHandlesIsOffForAPictureSetAtAPlaceInAHeader()
    {
        QImage image(40, 20, QImage::Format_ARGB32);
        image.fill(QColor(200, 60, 20));
        QByteArray png;
        QBuffer buffer(&png);
        QVERIFY(buffer.open(QIODevice::WriteOnly) && image.save(&buffer, "PNG"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        auto doc = WriteDoc::fromDocx(notePictureDocx({}, png, true));
        QVERIFY(doc);
        w.setDocument(std::move(doc), QString());
        w.view()->paginateAll();
        const QString own = w.act("picture.cropHandles")->toolTip();
        QVERIFY(w.view()->enterHeaderFooter(0, false, true));
        QTextDocument *story = w.view()->headerFooterEdit().story;
        int at = -1;
        for (int i = 0; i < story->characterCount() - 1 && at < 0; ++i)
            if (isPictureAt(story, i)) at = i;
        QVERIFY(at >= 0);
        QVERIFY(pictureAt(*w.document(), story, at).floating);
        w.view()->selectSidePicture(at);
        QCOMPARE(w.view()->selectedSidePicture(), at);
        w.refreshNow();
        QVERIFY(!w.act("picture.cropHandles")->isEnabled());
        QVERIFY2(w.act("picture.cropHandles")->toolTip().contains(QStringLiteral("Crop by Percent")), qPrintable(w.act("picture.cropHandles")->toolTip()));
        QVERIFY(w.act("picture.crop")->isEnabled());
        withDialog([&] { w.act("picture.crop")->trigger(); }, QStringLiteral("cropDialog"), [&](QDialog *d) { d->findChild<QDoubleSpinBox *>(QStringLiteral("cropLeft"))->setValue(25); });
        QVERIFY(std::abs(pictureAt(*w.document(), story, at).cropLeft - 0.25) < 0.0001);
        w.view()->leaveHeaderFooter();
        w.refreshNow();
        QCOMPARE(w.act("picture.cropHandles")->toolTip(), own);
    }

    // A picture in an endnote is found by the endnotes part's own Ids, which the document's part can use for another picture.
    void thePictureOfAnEndnoteIsTheNotesPartsOwn()
    {
        auto pngOf = [](int width, int height, const QColor &color) {
            QImage image(width, height, QImage::Format_ARGB32);
            image.fill(color);
            QByteArray png;
            QBuffer buffer(&png);
            buffer.open(QIODevice::WriteOnly);
            image.save(&buffer, "PNG");
            return png;
        };
        auto doc = WriteDoc::fromDocx(notePictureDocx(pngOf(40, 20, QColor(200, 60, 20)), pngOf(30, 60, QColor(20, 30, 210)), false));
        QVERIFY(doc);
        auto places = [](WriteDoc &d) {
            QVector<int> at;
            for (int i = 0; i < d.story()->characterCount() - 1; ++i)
                if (isPictureAt(d.story(), i)) at << i;
            return at;
        };
        const QVector<int> at = places(*doc);
        QCOMPARE(at.size(), 2);   // (the text's, then the note's)
        QCOMPARE(pictureWholeImageAt(*doc, at[0]).size(), QSize(40, 20));
        QCOMPARE(pictureWholeImageAt(*doc, at[1]).size(), QSize(30, 60));
        QCOMPARE(pictureOriginalAt(*doc, at[1], nullptr).size(), QSize(30, 60));
        // A picture of the notes is not changed by the picture commands: one that is refused leaves both pictures, and no new file, behind.
        const qint64 bytes = doc->mediaBytes();
        QCOMPARE(changePictureFile(*doc, at[1], pngOf(50, 25, QColor(10, 150, 40))), PictureResult::Refused);
        QCOMPARE(doc->mediaBytes(), bytes);
        auto back = WriteDoc::fromDocx(doc->toDocx());
        QVERIFY(back);
        const QVector<int> now = places(*back);
        QCOMPARE(now.size(), 2);
        QCOMPARE(pictureWholeImageAt(*back, now[0]).size(), QSize(40, 20));
        QCOMPARE(pictureWholeImageAt(*back, now[1]).size(), QSize(30, 60));
    }

    // A Picture Format command that stays off for a header picture says why in its tip, and has its own tip again once the selection is elsewhere.
    void aCommandOffForAHeaderPictureSaysWhy()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("logo.png"));
        QVERIFY(headerPictureFile(file, 60, 30, QColor(20, 120, 220)));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setPictureChooser([file] { return file; });
        w.view()->paginateAll();
        const QString own = w.act("picture.wrap.square")->toolTip();
        QVERIFY(w.view()->enterHeaderFooter(0, false, true));
        w.refreshNow();
        w.act("insert.picture")->trigger();
        QVERIFY(w.view()->selectedSidePicture() >= 0);
        w.refreshNow();
        for (const char *id : {"picture.wrap.square", "picture.order.front", "picture.wrap.distance"}) {
            QVERIFY2(!w.act(id)->isEnabled(), id);
            QVERIFY2(w.act(id)->toolTip().contains(QStringLiteral("header or footer")), id);
        }
        QVERIFY(w.act("picture.altText")->isEnabled());
        QVERIFY(!w.act("picture.altText")->toolTip().contains(QStringLiteral("is off for")));
        w.view()->leaveHeaderFooter();
        w.refreshNow();
        QCOMPARE(w.act("picture.wrap.square")->toolTip(), own);
    }

    // Pictures of a picture in a header for a person to look at (JO_SHOT_DIR names the folder; nothing is made without it).
    void aPictureInAHeaderScreenshots()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        QTemporaryDir files;
        QVERIFY(files.isValid());
        const QString file = files.filePath(QStringLiteral("logo.png"));
        QImage logo(240, 96, QImage::Format_ARGB32);
        logo.fill(QColor(30, 90, 170));
        for (int y = 0; y < 96; ++y)
            for (int x = 120; x < 240; ++x) logo.setPixelColor(x, y, QColor(240, 170 - y, 40));
        QVERIFY(logo.save(file, "PNG"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setPictureChooser([file] { return file; });
        w.view()->insertText(QStringLiteral("Quarterly report\n\nThe numbers for the quarter are in the table below."));
        w.view()->paginateAll();
        QVERIFY(w.view()->enterHeaderFooter(0, false, true));
        w.refreshNow();
        w.view()->insertText(QStringLiteral("Acme Corporation  "));
        w.act("insert.picture")->trigger();
        QTRY_VERIFY(w.view()->selectedSidePicture() >= 0);
        w.refreshNow();
        QCoreApplication::processEvents();
        QVERIFY(w.grab().save(QDir(dir).filePath(QStringLiteral("header-picture-selected.png"))));
        QVERIFY(w.view()->enterHeaderFooter(0, true, true));
        w.refreshNow();
        w.act("insert.picture")->trigger();
        QCoreApplication::processEvents();
        QVERIFY(w.grab().save(QDir(dir).filePath(QStringLiteral("footer-picture.png"))));
        w.view()->leaveHeaderFooter();
        w.view()->goToPage(0);
        QCoreApplication::processEvents();
        QVERIFY(w.grab().save(QDir(dir).filePath(QStringLiteral("header-footer-pictures-on-the-page.png"))));
    }

    // ---------------------------------------------------------------- Tables
    void textWrapsRoundATableThatTheTablePropertiesSetAtAPlace()
    {
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"3000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1500\"/><w:gridCol w:w=\"1500\"/></w:tblGrid>"
                                 "<w:tr><w:tc><w:p><w:r><w:t>a1</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>b1</w:t></w:r></w:p></w:tc></w:tr></w:tbl>";
        QString err;
        auto doc = WriteDoc::fromDocx(makeDocx(table + "<w:p><w:r><w:t>After the table, words that go round it.</w:t></w:r></w:p>", QByteArray()), &err);
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("a1")) + 1);
        const TableProps was = tablePropsAt(*doc, c);
        QVERIFY(!was.wrapAround);
        TableProps now = was;
        now.wrapAround = true;
        setTableProps(*doc, c, was, now);
        QVERIFY(tablePropsAt(*doc, c).wrapAround);
        QVERIFY(doc->flow().tables.get(cellKeyOf(c.block()))->table->place.has_value());
        // The file says it, in the schema's place (after the style, before the width), and reads back the same.
        office::Package p;
        p.read(doc->toDocx());
        const QByteArray xml = p.part(QStringLiteral("/word/document.xml"));
        QVERIFY2(xml.contains("<w:tblpPr "), xml.constData());
        QVERIFY(xml.indexOf("<w:tblpPr ") < xml.indexOf("<w:tblW "));
        auto again = WriteDoc::fromDocx(doc->toDocx(), &err);
        QVERIFY(again);
        QTextCursor d(again->story());
        d.setPosition(again->story()->toPlainText().indexOf(QLatin1String("a1")) + 1);
        QVERIFY(tablePropsAt(*again, d).wrapAround);
        // Off again takes the element away; one step each.
        TableProps off = tablePropsAt(*doc, c);
        off.wrapAround = false;
        setTableProps(*doc, c, tablePropsAt(*doc, c), off);
        QVERIFY(!tablePropsAt(*doc, c).wrapAround);
        office::Package q;
        q.read(doc->toDocx());
        QVERIFY(!q.part(QStringLiteral("/word/document.xml")).contains("tblpPr"));
        QVERIFY(doc->undo());
        QVERIFY(tablePropsAt(*doc, c).wrapAround);
    }

    // Delete Cells, Shift Up works with Track Changes on as it does with it off, and the status bar says the change was not recorded; Shift Left is recorded.
    void deletingCellsAndShiftingWorksWhileTrackChangesIsOnAndSaysItWasNotRecorded()
    {
        auto cell = [](const char *t) { return QByteArray("<w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>") + t + "</w:t></w:r></w:p></w:tc>"; };
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"3000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1000\"/><w:gridCol w:w=\"1000\"/><w:gridCol w:w=\"1000\"/></w:tblGrid>"
                                 "<w:tr>" + cell("a1") + cell("b1") + cell("c1") + "</w:tr><w:tr>" + cell("a2") + cell("b2") + cell("c2") + "</w:tr><w:tr>" + cell("a3") + cell("b3") + cell("c3") + "</w:tr></w:tbl>";
        for (const char *command : {"table.deleteCells", "table.deleteCellsUp"})
            for (const bool tracking : {true, false}) {
                WriteWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                w.resize(1100, 800);
                w.show();
                QString err;
                auto doc = WriteDoc::fromDocx(makeDocx(table + "<w:p><w:r><w:t>After</w:t></w:r></w:p>", QByteArray()), &err);
                QVERIFY(doc);
                w.setDocument(std::move(doc), QString());
                QTextCursor c(w.document()->story());
                c.setPosition(w.document()->story()->toPlainText().indexOf(QLatin1String("a2")) + 1);
                w.view()->setCursor(c);
                w.document()->setTrackChanges(tracking);
                w.refreshNow();
                QTRY_VERIFY(w.act(QString::fromLatin1(command))->isEnabled());
                const QString before = w.document()->story()->toPlainText();
                w.act(QString::fromLatin1(command))->trigger();
                // (With Track Changes on, Shift Left leaves the cell in place as a recorded deleted cell; only Shift Up is made unrecorded.)
                const bool recorded = tracking && QByteArray(command) == "table.deleteCells";
                QCOMPARE(w.document()->story()->toPlainText() != before, !recorded);
                if (tracking) QCOMPARE(w.statusBar()->currentMessage().contains(QLatin1String("not recorded")), !recorded);
            }
    }

    void deletingACellCanShiftTheCellsAfterItLeft()
    {
        auto cell = [](const char *t) { return QByteArray("<w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>") + t + "</w:t></w:r></w:p></w:tc>"; };
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"3000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1000\"/><w:gridCol w:w=\"1000\"/><w:gridCol w:w=\"1000\"/></w:tblGrid>"
                                 "<w:tr>" + cell("a1") + cell("b1") + cell("c1") + "</w:tr><w:tr>" + cell("a2") + cell("b2") + cell("c2") + "</w:tr></w:tbl><w:p/>";
        QString err;
        auto doc = WriteDoc::fromDocx(makeDocx(table, QByteArray()), &err);
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("b1")) + 1);
        QVERIFY(deleteTableCellsShiftLeft(*doc, c));
        const QString text = doc->story()->toPlainText();
        QVERIFY2(!text.contains(QLatin1String("b1")) && text.contains(QLatin1String("c1")) && text.contains(QLatin1String("b2")), qPrintable(text));
        office::Package p;
        p.read(doc->toDocx());
        const QByteArray xml = p.part(QStringLiteral("/word/document.xml"));
        const qsizetype secondRow = xml.indexOf("</w:tr>") + 7;
        const QByteArray firstRow = xml.left(secondRow);
        QVERIFY2(firstRow.count("<w:tc>") == 2, firstRow.constData());   // (the cells have no attributes in the file)
        QVERIFY2(firstRow.contains("<w:gridAfter w:val=\"1\"/>"), firstRow.constData());
        QCOMPARE(xml.mid(secondRow).count("<w:tc>"), 3);   // (the other row is as it was)
        auto again = WriteDoc::fromDocx(doc->toDocx(), &err);
        QVERIFY(again);
        QVERIFY(!again->story()->toPlainText().contains(QLatin1String("b1")));
        QVERIFY(doc->undo());
        QVERIFY(doc->story()->toPlainText().contains(QLatin1String("b1")));
        QVERIFY(!doc->canUndo());
    }

    // Delete Cells, Shift Up: the words of the cells under the ones that go move up in their columns and the last cells are empty; one step; refused where a cell down the column is joined with others.
    void deleteCellsShiftUpMovesTheWordsOfTheColumnUpAndLeavesTheLastCellsEmpty()
    {
        auto cell = [](const char *t, const char *extra = "") { return QByteArray("<w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/>") + extra + "</w:tcPr><w:p><w:r><w:t>" + t + "</w:t></w:r></w:p></w:tc>"; };
        auto grid = [](const QByteArray &rows) {
            return "<w:tbl><w:tblPr><w:tblW w:w=\"2000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1000\"/><w:gridCol w:w=\"1000\"/></w:tblGrid>" + rows + "</w:tbl><w:p/>";
        };
        auto words = [](WriteDoc &doc) {
            QStringList out;
            for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next())
                if (inTable(b)) out << b.text();
            return out.join(QLatin1Char('|'));
        };
        QString err;
        auto doc = WriteDoc::fromDocx(makeDocx(grid("<w:tr>" + cell("a1") + cell("b1") + "</w:tr><w:tr>" + cell("a2") + cell("b2") + "</w:tr><w:tr>" + cell("a3") + cell("b3") + "</w:tr>"), QByteArray()), &err);
        QVERIFY(doc);
        auto caretIn = [&](const char *word) {
            QTextCursor c(doc->story());
            c.setPosition(doc->story()->toPlainText().indexOf(QLatin1String(word)) + 1);
            return c;
        };
        QCOMPARE(words(*doc), QStringLiteral("a1|b1|a2|b2|a3|b3"));
        // one cell: its column moves up by one
        QTextCursor c = caretIn("b1");
        QVERIFY(deleteTableCellsShiftUp(*doc, c, false));   // (only asked)
        QCOMPARE(words(*doc), QStringLiteral("a1|b1|a2|b2|a3|b3"));
        QVERIFY(deleteTableCellsShiftUp(*doc, c));
        QCOMPARE(words(*doc), QStringLiteral("a1|b2|a2|b3|a3|"));
        // the file keeps three rows of two cells, and says the same on reading it
        auto again = WriteDoc::fromDocx(doc->toDocx(), &err);
        QVERIFY(again);
        QCOMPARE(words(*again), QStringLiteral("a1|b2|a2|b3|a3|"));
        office::Package pkg;
        pkg.read(doc->toDocx());
        const QByteArray xml = pkg.part(QStringLiteral("/word/document.xml"));
        QCOMPARE(xml.count("<w:tr>") + xml.count("<w:tr "), 3);
        QCOMPARE(xml.count("<w:tc>"), 6);
        QVERIFY(doc->undo());
        QCOMPARE(words(*doc), QStringLiteral("a1|b1|a2|b2|a3|b3"));
        QVERIFY(!doc->canUndo());
        // two cells selected in a column: the third moves up by two
        QTextCursor two = caretIn("a1");
        two.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("a2")) + 1, QTextCursor::KeepAnchor);
        QVERIFY(deleteTableCellsShiftUp(*doc, two));
        QCOMPARE(words(*doc), QStringLiteral("a3|b1||b2||b3"));
        QVERIFY(doc->undo());
        // the last cell of a column: its words go and nothing moves
        QTextCursor lastCell = caretIn("b3");
        QVERIFY(deleteTableCellsShiftUp(*doc, lastCell));
        QCOMPARE(words(*doc), QStringLiteral("a1|b1|a2|b2|a3|"));
        QVERIFY(doc->undo());
        // a cell below joined with others down is in the way, and nothing changes
        auto joined = WriteDoc::fromDocx(makeDocx(grid("<w:tr>" + cell("a1") + cell("b1") + "</w:tr><w:tr>" + cell("a2", "<w:vMerge w:val=\"restart\"/>") + cell("b2") + "</w:tr><w:tr>" + cell("", "<w:vMerge/>") + cell("b3") + "</w:tr>"), QByteArray()), &err);
        QVERIFY(joined);
        QTextCursor j(joined->story());
        j.setPosition(joined->story()->toPlainText().indexOf(QLatin1String("a1")) + 1);
        QVERIFY(!deleteTableCellsShiftUp(*joined, j, false));
        QVERIFY(!deleteTableCellsShiftUp(*joined, j));
        QVERIFY(!joined->canUndo());
    }

    void theTablePropertiesDialogHasAWrapTextAroundChoice()
    {
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"3000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>a1</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p/>";
        QString err;
        auto doc = WriteDoc::fromDocx(makeDocx(table, QByteArray()), &err);
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("a1")) + 1);
        bool found = false;
        QTimer::singleShot(0, [&found] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dlg) return;
            if (auto *around = dlg->findChild<QComboBox *>(QStringLiteral("textWrapping"))) {
                found = true;
                around->setCurrentIndex(around->findText(QStringLiteral("Around")));
            }
            dlg->accept();
        });
        tablePropertiesDialog(nullptr, doc.get(), &c);
        QVERIFY(found);
        QVERIFY(tablePropsAt(*doc, c).wrapAround);
    }

    // ---------------------------------------------------------------- Table positioning
    static std::unique_ptr<WriteDoc> positioningDoc(QTextCursor *c, const QByteArray &extra = QByteArray())
    {
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"3000\" w:type=\"dxa\"/>" + extra + "</w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>a1</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p/>";
        QString err;
        auto doc = WriteDoc::fromDocx(makeDocx(table, QByteArray()), &err);
        if (doc) {
            *c = QTextCursor(doc->story());
            c->setPosition(doc->story()->toPlainText().indexOf(QLatin1String("a1")) + 1);
        }
        return doc;
    }

    // Opens Table Properties, sets Text wrapping to Around, opens Positioning, lets `inner` set it and answers OK in both; false when a window was not there.
    static bool positionTable(WriteDoc *doc, QTextCursor *c, const std::function<void(QDialog *)> &inner)
    {
        bool ok = false;
        QTimer::singleShot(0, [&ok, &inner] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dlg) return;
            auto *wrapping = dlg->findChild<QComboBox *>(QStringLiteral("textWrapping"));
            auto *button = dlg->findChild<QPushButton *>(QStringLiteral("positioningButton"));
            if (!wrapping || !button) {
                dlg->reject();
                return;
            }
            wrapping->setCurrentIndex(wrapping->findText(QStringLiteral("Around")));
            if (!button->isEnabled()) {
                dlg->reject();
                return;
            }
            QTimer::singleShot(0, [&ok, &inner] {
                auto *positioning = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!positioning || positioning->objectName() != QLatin1String("tablePositioningDialog")) return;
                ok = true;
                inner(positioning);
                positioning->accept();
            });
            button->click();
            dlg->accept();
        });
        tablePropertiesDialog(nullptr, doc, c);
        return ok;
    }

    static void pick(QDialog *d, const char *combo, const QString &text)
    {
        auto *box = d->findChild<QComboBox *>(QLatin1String(combo));
        QVERIFY2(box, combo);
        const int at = box->findText(text);
        QVERIFY2(at >= 0, qPrintable(text));
        box->setCurrentIndex(at);
    }

    static void typeDistance(QDialog *d, const char *name, double value)
    {
        auto *spin = d->findChild<QDoubleSpinBox *>(QLatin1String(name));
        QVERIFY2(spin, name);
        spin->setValue(value);
        QMetaObject::invokeMethod(spin, "editingFinished", Qt::DirectConnection);
    }

    void thePositioningWindowSetsEveryControlAsOneStepAndTheFileKeepsIt()
    {
        QTextCursor c;
        auto doc = positioningDoc(&c);
        QVERIFY(doc);
        QVERIFY(!doc->canUndo());
        using Place = flow::TableData::Place;
        QVERIFY(positionTable(doc.get(), &c, [](QDialog *d) {
            pick(d, "horizontalPosition", QStringLiteral("Distance"));
            typeDistance(d, "horizontalDistance", 36.5);
            pick(d, "horizontalRelativeTo", QStringLiteral("Page"));
            pick(d, "verticalPosition", QStringLiteral("Bottom"));
            pick(d, "verticalRelativeTo", QStringLiteral("Margin"));
            typeDistance(d, "textTop", 3);
            typeDistance(d, "textBottom", 4);
            typeDistance(d, "textLeft", 5);
            typeDistance(d, "textRight", 6);
            auto *overlap = d->findChild<QCheckBox *>(QStringLiteral("allowOverlap"));
            QVERIFY(overlap && overlap->isChecked());
            overlap->setChecked(false);
        }));
        TableProps now = tablePropsAt(*doc, c);
        QVERIFY(now.wrapAround);
        QVERIFY(now.place.acrossSpec == Place::Spec::None && now.place.across == Place::From::Page && now.place.x == 36.5);
        QVERIFY(now.place.downSpec == Place::Spec::End && now.place.down == Place::From::Margin);
        QCOMPARE(now.place.room, QMarginsF(5, 3, 6, 4));
        QVERIFY(!now.place.overlap);
        // (The model of the layout has it too.)
        QVERIFY(doc->flow().tables.get(cellKeyOf(c.block()))->table->place.has_value());
        QVERIFY(!doc->flow().tables.get(cellKeyOf(c.block()))->table->place->overlap);
        // One step: Undo puts the table back in the text, and there is no step before it.
        QVERIFY(doc->canUndo());
        doc->undo();
        QVERIFY(!tablePropsAt(*doc, c).wrapAround);
        QVERIFY(!doc->canUndo());
        doc->redo();
        QVERIFY(sameTablePlace(tablePropsAt(*doc, c).place, now.place));
        // Saved and opened again: the same.
        QString err;
        auto back = WriteDoc::fromDocx(doc->toDocx(), &err);
        QVERIFY(back);
        QTextCursor d(back->story());
        d.setPosition(back->story()->toPlainText().indexOf(QLatin1String("a1")) + 1);
        const TableProps again = tablePropsAt(*back, d);
        QVERIFY(again.wrapAround);
        QVERIFY2(sameTablePlace(again.place, now.place), "the place changed in the file");
        // The other choices, one pass each: the alignments across and down, and the column and the paragraph.
        const QStringList across = {QStringLiteral("Left"), QStringLiteral("Center"), QStringLiteral("Right"), QStringLiteral("Inside"), QStringLiteral("Outside")};
        const QStringList down = {QStringLiteral("Top"), QStringLiteral("Center"), QStringLiteral("Bottom"), QStringLiteral("Inside"), QStringLiteral("Outside")};
        for (int i = 0; i < across.size(); ++i) {
            QVERIFY(positionTable(doc.get(), &c, [&](QDialog *w) {
                pick(w, "horizontalPosition", across[i]);
                pick(w, "horizontalRelativeTo", i % 2 ? QStringLiteral("Margin") : QStringLiteral("Column"));
                pick(w, "verticalPosition", down[i]);
                pick(w, "verticalRelativeTo", i % 2 ? QStringLiteral("Page") : QStringLiteral("Paragraph"));
                w->findChild<QCheckBox *>(QStringLiteral("allowOverlap"))->setChecked(true);
            }));
            const TableProps got = tablePropsAt(*doc, c);
            auto again2 = WriteDoc::fromDocx(doc->toDocx(), &err);
            QVERIFY(again2);
            QTextCursor e(again2->story());
            e.setPosition(again2->story()->toPlainText().indexOf(QLatin1String("a1")) + 1);
            QVERIFY2(sameTablePlace(tablePropsAt(*again2, e).place, got.place), qPrintable(across[i]));
            QVERIFY(got.place.acrossSpec != Place::Spec::None && got.place.downSpec != Place::Spec::None);
            QVERIFY(got.place.overlap);
        }
    }

    void typedPositionDistancesAreKeptToWhatTheTableKeepsAndShown()
    {
        QTextCursor c;
        auto doc = positioningDoc(&c);
        QVERIFY(doc);
        double shownBig = 0, shownSmall = 0, shownRoom = 0, shownFine = 0;
        QVERIFY(positionTable(doc.get(), &c, [&](QDialog *d) {
            pick(d, "horizontalPosition", QStringLiteral("Distance"));
            pick(d, "verticalPosition", QStringLiteral("Distance"));
            typeDistance(d, "horizontalDistance", 99999);
            typeDistance(d, "verticalDistance", -99999);
            typeDistance(d, "textTop", -5);
            typeDistance(d, "textLeft", 12.337);
            shownBig = d->findChild<QDoubleSpinBox *>(QStringLiteral("horizontalDistance"))->value();
            shownSmall = d->findChild<QDoubleSpinBox *>(QStringLiteral("verticalDistance"))->value();
            shownRoom = d->findChild<QDoubleSpinBox *>(QStringLiteral("textTop"))->value();
            shownFine = d->findChild<QDoubleSpinBox *>(QStringLiteral("textLeft"))->value();
        }));
        const flow::TableData::Place p = tablePropsAt(*doc, c).place;
        QCOMPARE(shownBig, kMostTablePlaceDistance);
        QCOMPARE(shownSmall, -kMostTablePlaceDistance);
        QCOMPARE(shownRoom, 0.0);
        QCOMPARE(p.x, shownBig);
        QCOMPARE(p.y, shownSmall);
        QCOMPARE(p.room.top(), 0.0);
        QCOMPARE(p.room.left(), shownFine);
        QCOMPARE(shownFine, 12.35);
    }

    void aTableInAHeaderOrInsideATableCannotWrapAndSaysWhy()
    {
        auto offered = [](WriteDoc *doc, QTextCursor *c, bool *enabled, QString *tip) {
            bool seen = false;
            QTimer::singleShot(0, [&] {
                auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dlg) return;
                auto *wrapping = dlg->findChild<QComboBox *>(QStringLiteral("textWrapping"));
                auto *button = dlg->findChild<QPushButton *>(QStringLiteral("positioningButton"));
                if (wrapping && button) {
                    seen = true;
                    *enabled = wrapping->isEnabled() || button->isEnabled();
                    *tip = wrapping->toolTip();
                }
                dlg->reject();
            });
            tablePropertiesDialog(nullptr, doc, c);
            return seen;
        };
        bool enabled = true;
        QString tip;
        {   // (A table in the text of the page: it can.)
            QTextCursor c;
            auto doc = positioningDoc(&c);
            QVERIFY(doc);
            QVERIFY(offered(doc.get(), &c, &enabled, &tip));
            QVERIFY(enabled && tip.isEmpty());
        }
        {   // (A table in a header.)
            QTextCursor c0;
            auto doc = positioningDoc(&c0);
            QVERIFY(doc);
            QVERIFY(doc->createHeaderFooter(0, false, WriteDoc::kDefaultSlot));
            QTextCursor c(doc->headerFooterStory(0, false, WriteDoc::kDefaultSlot));
            NewTable table;
            table.rows = 1;
            table.columns = 2;
            QVERIFY(insertTable(*doc, c, table));
            QVERIFY(!tablePropsAt(*doc, c).canFloat);
            QVERIFY(offered(doc.get(), &c, &enabled, &tip));
            QVERIFY(!enabled && !tip.isEmpty());
            // (And a command that asks for it changes nothing.)
            const TableProps was = tablePropsAt(*doc, c);
            TableProps now = was;
            now.wrapAround = true;
            setTableProps(*doc, c, was, now);
            QVERIFY(!tablePropsAt(*doc, c).wrapAround);
        }
        {   // (A table inside a table's cell.)
            const QByteArray inner = "<w:tbl><w:tblPr><w:tblW w:w=\"1000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>in1</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p/>";
            const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"3000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>a1</w:t></w:r></w:p>" + inner + "</w:tc></w:tr></w:tbl><w:p/>";
            QString err;
            auto doc = WriteDoc::fromDocx(makeDocx(table, QByteArray()), &err);
            QVERIFY(doc);
            QTextCursor c(doc->story());
            c.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("in1")) + 1);
            QVERIFY(!tablePropsAt(*doc, c).canFloat);
            QVERIFY(offered(doc.get(), &c, &enabled, &tip));
            QVERIFY(!enabled && !tip.isEmpty());
            c.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("a1")) + 1);
            QVERIFY(tablePropsAt(*doc, c).canFloat);
        }
    }

    static QByteArray documentPartOf(WriteDoc &doc)
    {
        office::Package pkg;
        pkg.read(doc.toDocx());
        return pkg.part(QStringLiteral("/word/document.xml"));
    }

    // Opening Positioning or Table Properties and pressing OK with nothing touched leaves the table as the file had it: odd distances a unit cannot show, an anchor the file does not say.
    void positioningAndOkWithNothingTouchedChangesNothing()
    {
        const Unit oldUnit = Settings::get().unit();
        Settings::get().setUnit(Unit::Inch);
        QTextCursor c;
        auto doc = positioningDoc(&c, "<w:tblpPr w:leftFromText=\"333\" w:tblpX=\"1203\" w:tblpY=\"77\"/><w:tblOverlap w:val=\"never\"/>");
        QVERIFY(doc);
        QVERIFY(tablePropsAt(*doc, c).wrapAround);
        const QByteArray before = documentPartOf(*doc);
        QVERIFY(before.contains("w:tblpX=\"1203\""));
        // (Each box is gone through as a person's tabbing through them does it: the text is read back as the unit shows it, to the 3 places the box has.)
        QVERIFY(positionTable(doc.get(), &c, [](QDialog *d) {
            for (auto *spin : d->findChildren<QDoubleSpinBox *>()) {
                spin->interpretText();
                QMetaObject::invokeMethod(spin, "editingFinished", Qt::DirectConnection);
            }
        }));
        QVERIFY(!doc->canUndo());
        QCOMPARE(documentPartOf(*doc), before);
        // (Table Properties alone.)
        bool seen = false;
        QTimer::singleShot(0, [&seen] {
            if (auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                seen = true;
                dlg->accept();
            }
        });
        tablePropertiesDialog(nullptr, doc.get(), &c);
        QVERIFY(seen);
        QVERIFY(!doc->canUndo());
        QCOMPARE(documentPartOf(*doc), before);
        // (A distance that is typed is kept, though.)
        QVERIFY(positionTable(doc.get(), &c, [](QDialog *d) { typeDistance(d, "horizontalDistance", 40); }));
        QVERIFY(documentPartOf(*doc).contains("w:tblpX=\"800\""));
        Settings::get().setUnit(oldUnit);
    }

    // Table Properties opened, Text wrapping set to None, OK; false when the window was not there or the choice is not offered.
    static bool wrapNone(WriteDoc *doc, QTextCursor *c)
    {
        bool ok = false;
        QTimer::singleShot(0, [&ok] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dlg) return;
            auto *wrapping = dlg->findChild<QComboBox *>(QStringLiteral("textWrapping"));
            if (!wrapping || !wrapping->isEnabled()) {
                dlg->reject();
                return;
            }
            wrapping->setCurrentIndex(wrapping->findText(QStringLiteral("None")));
            ok = true;
            dlg->accept();
        });
        tablePropertiesDialog(nullptr, doc, c);
        return ok;
    }

    // Move with text is the vertical anchor being the paragraph: checking it sets that anchor, a typed distance is kept as it is from the paragraph, Undo gives the old anchor back
    // in one step, and the file says it as vertAnchor.
    void moveWithTextSetsTheVerticalAnchorToTheParagraphInOneStepAndTheFileKeepsIt()
    {
        QTextCursor c;
        auto doc = positioningDoc(&c, "<w:tblpPr w:leftFromText=\"180\" w:rightFromText=\"180\" w:vertAnchor=\"page\" w:horzAnchor=\"margin\" w:tblpX=\"720\" w:tblpY=\"1440\"/>");
        QVERIFY(doc);
        using Place = flow::TableData::Place;
        QVERIFY(tablePropsAt(*doc, c).place.down == Place::From::Page);
        const QByteArray before = documentPartOf(*doc);
        bool startedOff = false, boxShowsParagraph = false;
        QVERIFY(positionTable(doc.get(), &c, [&](QDialog *d) {
            auto *move = d->findChild<QCheckBox *>(QStringLiteral("moveWithText"));
            QVERIFY(move);
            startedOff = !move->isChecked();
            move->setChecked(true);
            auto *from = d->findChild<QComboBox *>(QStringLiteral("verticalRelativeTo"));
            boxShowsParagraph = from && from->currentData().toInt() == int(Place::From::Text);
        }));
        QVERIFY(startedOff);
        QVERIFY(boxShowsParagraph);
        const TableProps now = tablePropsAt(*doc, c);
        QVERIFY(now.place.down == Place::From::Text);
        QVERIFY(now.place.downSpec == Place::Spec::None);
        QCOMPARE(now.place.y, 72.0);
        QVERIFY(now.place.across == Place::From::Margin && now.place.x == 36);   // (the rest is as it was)
        QVERIFY(documentPartOf(*doc).contains("w:vertAnchor=\"text\""));
        QVERIFY(doc->canUndo());
        QVERIFY(doc->undo());
        QVERIFY2(!doc->canUndo(), "one step");
        QCOMPARE(documentPartOf(*doc), before);
        QVERIFY(doc->redo());
        QVERIFY(tablePropsAt(*doc, c).place.down == Place::From::Text);
        // Saved and opened again: it still moves with the text.
        QString err;
        auto back = WriteDoc::fromDocx(doc->toDocx(), &err);
        QVERIFY(back);
        QTextCursor d(back->story());
        d.setPosition(back->story()->toPlainText().indexOf(QLatin1String("a1")) + 1);
        QVERIFY(tablePropsAt(*back, d).place.down == Place::From::Text);
    }

    // A table that moves with the text shows the box checked; unchecking it sets the margin as the anchor; the box and the Relative to choice follow each other; and an alignment from the
    // page or the margin is kept when the table is made to move with the text.
    void theMoveWithTextBoxAndTheVerticalRelativeToChoiceFollowEachOther()
    {
        using Place = flow::TableData::Place;
        {
            QTextCursor c;
            auto doc = positioningDoc(&c, "<w:tblpPr w:vertAnchor=\"text\" w:horzAnchor=\"margin\" w:tblpX=\"720\" w:tblpY=\"300\"/>");
            QVERIFY(doc);
            bool startedOn = false, followed = false;
            QVERIFY(positionTable(doc.get(), &c, [&](QDialog *d) {
                auto *move = d->findChild<QCheckBox *>(QStringLiteral("moveWithText"));
                QVERIFY(move);
                startedOn = move->isChecked();
                pick(d, "verticalRelativeTo", QStringLiteral("Page"));
                followed = !move->isChecked();
                pick(d, "verticalRelativeTo", QStringLiteral("Paragraph"));
                followed = followed && move->isChecked();
                move->setChecked(false);
                auto *from = d->findChild<QComboBox *>(QStringLiteral("verticalRelativeTo"));
                followed = followed && from->currentData().toInt() == int(Place::From::Margin);
            }));
            QVERIFY(startedOn);
            QVERIFY(followed);
            const TableProps now = tablePropsAt(*doc, c);
            QVERIFY(now.place.down == Place::From::Margin);
            QCOMPARE(now.place.y, 15.0);
        }
        {
            QTextCursor c;
            auto doc = positioningDoc(&c, "<w:tblpPr w:vertAnchor=\"margin\" w:horzAnchor=\"margin\" w:tblpXSpec=\"left\" w:tblpYSpec=\"bottom\"/>");
            QVERIFY(doc);
            QVERIFY(positionTable(doc.get(), &c, [](QDialog *d) {
                auto *move = d->findChild<QCheckBox *>(QStringLiteral("moveWithText"));
                QVERIFY(move);
                QVERIFY(!move->isChecked());
                move->setChecked(true);
            }));
            const TableProps now = tablePropsAt(*doc, c);
            QVERIFY(now.place.down == Place::From::Text);
            QVERIFY(now.place.downSpec == Place::Spec::End);   // (from a paragraph, Bottom puts the table just above it: kept)
            QVERIFY(now.place.acrossSpec == Place::Spec::Start);   // (across is not touched)
        }
        {
            // (Top, Center, and Inside are not used by the layout from a paragraph, which sets the table at the paragraph's top: the choice becomes the distance that says so.)
            for (const char *spec : {"top", "center", "inside"}) {
                QTextCursor c;
                auto doc = positioningDoc(&c, QByteArray("<w:tblpPr w:vertAnchor=\"margin\" w:horzAnchor=\"margin\" w:tblpX=\"720\" w:tblpYSpec=\"") + spec + "\"/>");
                QVERIFY(doc);
                QVERIFY(positionTable(doc.get(), &c, [](QDialog *d) {
                    auto *move = d->findChild<QCheckBox *>(QStringLiteral("moveWithText"));
                    QVERIFY(move);
                    move->setChecked(true);
                }));
                const TableProps now = tablePropsAt(*doc, c);
                QVERIFY2(now.place.down == Place::From::Text && now.place.downSpec == Place::Spec::None && now.place.y == 0, spec);
                QVERIFY2(!documentPartOf(*doc).contains("tblpYSpec"), spec);
            }
        }
    }

    // Move with text is one of the window's settings when Track Changes is on: a change of the table's look is recorded, as for the others.
    void moveWithTextWithTrackChangesOnIsMarkedLikeTheOtherPositionSettings()
    {
        QTextCursor c;
        auto doc = positioningDoc(&c, "<w:tblpPr w:vertAnchor=\"margin\" w:horzAnchor=\"margin\" w:tblpX=\"720\" w:tblpY=\"300\"/>");
        QVERIFY(doc);
        doc->setTrackChanges(true);
        QVERIFY(positionTable(doc.get(), &c, [](QDialog *d) {
            auto *move = d->findChild<QCheckBox *>(QStringLiteral("moveWithText"));
            QVERIFY(move);
            move->setChecked(true);
        }));
        QVERIFY(tablePropsAt(*doc, c).place.down == flow::TableData::Place::From::Text);
        QVERIFY2(documentPartOf(*doc).contains("tblPrChange"), "recorded as the other settings are");
    }

    // None for a table with text around it takes away its place and its overlap setting in one Undo step, and Undo gives both back as they were.
    void noneTakesAwayPlaceAndOverlapAsOneStepAndUndoRestoresBoth()
    {
        QTextCursor c;
        auto doc = positioningDoc(&c, "<w:tblpPr w:leftFromText=\"180\" w:rightFromText=\"180\" w:vertAnchor=\"text\" w:horzAnchor=\"margin\" w:tblpX=\"720\" w:tblpY=\"300\"/><w:tblOverlap w:val=\"never\"/>");
        QVERIFY(doc);
        QVERIFY(tablePropsAt(*doc, c).wrapAround);
        const QByteArray before = documentPartOf(*doc);
        QVERIFY(before.contains("<w:tblpPr") && before.contains("w:tblOverlap"));
        QVERIFY(!doc->canUndo());
        QVERIFY(wrapNone(doc.get(), &c));
        const QByteArray after = documentPartOf(*doc);
        QVERIFY2(!after.contains("tblpPr") && !after.contains("tblOverlap"), after.constData());
        QVERIFY(!tablePropsAt(*doc, c).wrapAround);
        QVERIFY(doc->undo());
        QVERIFY2(!doc->canUndo(), "one step took away both");
        QCOMPARE(documentPartOf(*doc), before);
        QVERIFY(tablePropsAt(*doc, c).wrapAround);
        QVERIFY(!tablePropsAt(*doc, c).place.overlap);
    }

    // A table that had no place, set to Around in the window and saved: its properties hold the place and then the overlap setting in the schema's order among the others.
    void aTableSetAroundHasItsPlaceAndOverlapInSchemaOrderInTheSavedFile()
    {
        const QByteArray table = "<w:tbl><w:tblPr><w:tblStyle w:val=\"TableGrid\"/><w:bidiVisual/><w:tblW w:w=\"3000\" w:type=\"dxa\"/><w:jc w:val=\"center\"/><w:tblLayout w:type=\"fixed\"/></w:tblPr>"
                                 "<w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>a1</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p/>";
        QString err;
        auto doc = WriteDoc::fromDocx(makeDocx(table, QByteArray()), &err);
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("a1")) + 1);
        QVERIFY(!tablePropsAt(*doc, c).wrapAround);
        QVERIFY(positionTable(doc.get(), &c, [](QDialog *d) {
            auto *overlap = d->findChild<QCheckBox *>(QStringLiteral("allowOverlap"));
            QVERIFY(overlap);
            overlap->setChecked(false);
        }));
        QString text;
        {
            office::Package pkg;
            pkg.read(doc->toDocx());
            text = QString::fromUtf8(pkg.part(QStringLiteral("/word/document.xml")));
        }
        const int tblPr = text.indexOf(QLatin1String("<w:tblPr>"));
        QVERIFY(tblPr >= 0);
        const QString props = text.mid(tblPr, text.indexOf(QLatin1String("</w:tblPr>"), tblPr) - tblPr);
        int last = -1;
        for (const char *name : {"<w:tblStyle ", "<w:tblpPr ", "<w:tblOverlap ", "<w:bidiVisual", "<w:tblW ", "<w:jc ", "<w:tblLayout "}) {
            const int at = props.indexOf(QLatin1String(name));
            QVERIFY2(at >= 0, qPrintable(QLatin1String(name) + QLatin1String(" is missing in ") + props));
            QVERIFY2(at > last, qPrintable(QLatin1String(name) + QLatin1String(" is out of order in ") + props));
            last = at;
        }
        QCOMPARE(props.count(QLatin1String("<w:tblpPr ")), 1);
        QCOMPARE(props.count(QLatin1String("<w:tblOverlap ")), 1);
        QVERIFY(props.contains(QLatin1String("w:val=\"never\"")));
    }

    // With Track Changes on, a change of place is recorded as a change of alignment is, and says the same thing to the person.
    void aPlacementChangeWithTrackChangesOnIsMarkedAsAnAlignmentChangeIs()
    {
        auto run = [](bool place, QString *notice) {
            QTextCursor c;
            auto doc = positioningDoc(&c);
            if (!doc) return QByteArray();
            doc->setTrackChanges(true);
            if (place) {
                if (!positionTable(doc.get(), &c, [](QDialog *d) { typeDistance(d, "horizontalDistance", 40); })) return QByteArray();
            } else {
                const TableProps was = tablePropsAt(*doc, c);
                TableProps now = was;
                now.align = flow::TableData::Align::Center;
                setTableProps(*doc, c, was, now);
            }
            *notice = doc->tableNotice;
            return documentPartOf(*doc);
        };
        QString alignNotice, placeNotice;
        const QByteArray aligned = run(false, &alignNotice), placed = run(true, &placeNotice);
        QVERIFY(!aligned.isEmpty() && !placed.isEmpty());
        QVERIFY2(aligned.contains("tblPrChange") || !alignNotice.isEmpty(), "an alignment change is marked or told");
        QCOMPARE(placed.contains("tblPrChange"), aligned.contains("tblPrChange"));
        QCOMPARE(placeNotice, alignNotice);
    }

    // A table placed by its paragraphs' frame settings shows as Around, but Text wrapping and Positioning are not offered for it, and OK in Table Properties leaves its bytes alone.
    void aTablePlacedByItsParagraphsFramesCannotBeChangedHere()
    {
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"3000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:p><w:pPr>"
                                 "<w:framePr w:wrap=\"notBeside\" w:vAnchor=\"text\" w:hAnchor=\"margin\" w:x=\"1440\" w:y=\"200\" w:hSpace=\"180\"/></w:pPr><w:r><w:t>a1</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p/>";
        QString err;
        auto doc = WriteDoc::fromDocx(makeDocx(table, QByteArray()), &err);
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("a1")) + 1);
        const TableProps props = tablePropsAt(*doc, c);
        QVERIFY(props.wrapAround && props.placedByFrames && !props.canFloat);
        const QByteArray before = documentPartOf(*doc);
        bool seen = false, enabled = true;
        QString tipWrap, tipButton;
        QTimer::singleShot(0, [&] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dlg) return;
            auto *wrapping = dlg->findChild<QComboBox *>(QStringLiteral("textWrapping"));
            auto *button = dlg->findChild<QPushButton *>(QStringLiteral("positioningButton"));
            if (wrapping && button) {
                seen = true;
                enabled = wrapping->isEnabled() || button->isEnabled();
                tipWrap = wrapping->toolTip();
                tipButton = button->toolTip();
            }
            dlg->accept();
        });
        tablePropertiesDialog(nullptr, doc.get(), &c);
        QVERIFY(seen);
        QVERIFY(!enabled);
        const QString why = QStringLiteral("This table is placed by its paragraphs' frame settings, which cannot be changed here.");
        QCOMPARE(tipWrap, why);
        QCOMPARE(tipButton, why);
        QVERIFY(!doc->canUndo());
        QCOMPARE(documentPartOf(*doc), before);
        QVERIFY(!documentPartOf(*doc).contains("tblpPr"));
    }

    // A table that has text going round it by a place of its own is held in .odt as a frame round it and in .rtf by its positioning words, so neither save says the text around it is left out; a table in
    // the text, or none, says nothing either.
    void savingATableWithTextAroundItAsOdtOrRtfSaysNothingOfIt()
    {
        auto said = [](WriteDoc &doc, bool odt) {
            QStringList notes;
            QString err;
            const QByteArray bytes = odt ? doc.toOdt(&err, &notes) : doc.toRtf(&err, &notes);
            return bytes.isEmpty() ? QStringList{QStringLiteral("no file")} : notes.filter(QStringLiteral("text around tables"));
        };
        QTextCursor c;
        auto around = positioningDoc(&c, "<w:tblpPr w:leftFromText=\"180\" w:rightFromText=\"180\" w:vertAnchor=\"text\" w:horzAnchor=\"margin\" w:tblpXSpec=\"left\" w:tblpY=\"1\"/>");
        auto plain = positioningDoc(&c);
        QVERIFY(around && plain);
        QVERIFY(said(*around, true).isEmpty());
        QVERIFY(said(*around, false).isEmpty());
        QVERIFY(said(*plain, true).isEmpty());
        QVERIFY(said(*plain, false).isEmpty());
        // (A table made to have text around it in the window is told the same.)
        QVERIFY(positionTable(plain.get(), &c, [](QDialog *) {}));
        QVERIFY(said(*plain, true).isEmpty());
        QVERIFY(said(*plain, false).isEmpty());
    }

    // What the .odt cannot hold is still told, once: a table placed by its paragraphs' frame settings has no place of its own to write, and a table in a table has no frame.
    void savingATablePlacedByItsFramesOrInATableAsOdtSaysItIsLeftOut()
    {
        const QByteArray framed = "<w:tbl><w:tblPr><w:tblW w:w=\"3000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:p><w:pPr>"
                                  "<w:framePr w:wrap=\"notBeside\" w:vAnchor=\"text\" w:hAnchor=\"margin\" w:x=\"1440\" w:y=\"200\" w:hSpace=\"180\"/></w:pPr><w:r><w:t>a1</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p/>";
        const QByteArray inner = "<w:tbl><w:tblPr><w:tblpPr w:horzAnchor=\"margin\" w:vertAnchor=\"text\" w:tblpX=\"100\" w:tblpY=\"50\"/><w:tblW w:w=\"1000\" w:type=\"dxa\"/></w:tblPr>"
                                 "<w:tblGrid><w:gridCol w:w=\"1000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>in1</w:t></w:r></w:p></w:tc></w:tr></w:tbl>";
        const QByteArray nested = "<w:tbl><w:tblPr><w:tblW w:w=\"3000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>a1</w:t></w:r></w:p>" + inner + "<w:p/></w:tc></w:tr></w:tbl><w:p/>";
        for (const QByteArray &table : {framed, nested}) {
            QString err;
            auto doc = WriteDoc::fromDocx(makeDocx(table, QByteArray()), &err);
            QVERIFY(doc);
            QStringList notes;
            QVERIFY(!doc->toOdt(&err, &notes).isEmpty());
            QCOMPARE(notes.filter(QStringLiteral("text around tables")).size(), 1);
        }
    }

    static std::unique_ptr<WriteDoc> throughOdt(WriteDoc &doc, QByteArray *saved = nullptr)
    {
        QString err;
        const QByteArray odt = doc.toOdt(&err);
        if (saved) *saved = odt;
        return odt.isEmpty() ? nullptr : WriteDoc::fromOdt(odt, &err);
    }
    // The content.xml of an .odt (saved-at times are in meta.xml, which is left out).
    static QByteArray contentOfOdt(const QByteArray &odt)
    {
        QMap<QString, QByteArray> files;
        return jp::readZip(odt, files) ? files.value(QStringLiteral("content.xml")) : QByteArray();
    }

    // Every choice the Table Positioning window can make is the same after the table goes from a .docx through .odt and back to a .docx: each choice is held exactly (the vertical inside and outside
    // by our own attribute beside the standard's nearest position).
    void everyPlaceTheWindowCanMakeIsTheSameThroughOdtAndBackToDocx()
    {
        using Place = flow::TableData::Place;
        const Place::From froms[] = {Place::From::Text, Place::From::Margin, Place::From::Page};
        const Place::Spec specs[] = {Place::Spec::None, Place::Spec::Start, Place::Spec::Center, Place::Spec::End, Place::Spec::Inside, Place::Spec::Outside};
        int n = 0, checked = 0;
        for (Place::From af : froms)
            for (Place::Spec as : specs)
                for (Place::From df : froms)
                    for (Place::Spec ds : specs) {
                        Place place;
                        place.across = af;
                        place.down = df;
                        place.acrossSpec = as;
                        place.downSpec = ds;
                        place.x = as == Place::Spec::None ? (n % 3 == 0 ? -37.35 : 12.5 + n) : 0;
                        place.y = ds == Place::Spec::None ? (n % 4 == 0 ? -4.05 : 0.5 * n) : 0;
                        place.room = QMarginsF(n % 7 + 0.25, n % 5 + 1.5, n % 11 + 9.0, n % 13);
                        place.overlap = n % 2 == 0;
                        ++n;
                        QTextCursor c;
                        auto doc = tableSetAt(&c, &place);
                        QVERIFY(doc);
                        const Place kept = keptTablePlace(place);
                        QByteArray odt;
                        auto viaOdt = throughOdt(*doc, &odt);
                        QVERIFY(viaOdt);
                        QVERIFY2(contentOfOdt(odt).contains("<draw:text-box><table:table "), qPrintable(QString::number(n)));
                        const PlaceSeen inOdt = placeIn(*viaOdt);
                        QVERIFY2(inOdt.wraps, qPrintable(QStringLiteral("no place after odt, choice %1").arg(n)));
                        QVERIFY2(sameTablePlace(inOdt.place, kept), qPrintable(QStringLiteral("odt, choice %1").arg(n)));
                        auto viaDocx = throughDocx(*viaOdt);
                        QVERIFY(viaDocx);
                        const PlaceSeen back = placeIn(*viaDocx);
                        QVERIFY2(back.wraps && sameTablePlace(back.place, kept), qPrintable(QStringLiteral("docx, choice %1").arg(n)));
                        ++checked;
                    }
        QCOMPARE(checked, 3 * 6 * 3 * 6);
    }

    // An .odt opened and saved with nothing changed keeps what it had: the frame that holds a table is a table at its place and is that frame again, in the same bytes of content; a table in the text
    // stays in the text; a frame that holds a table and more stays the frame it was.
    void anOdtOpenedAndSavedUntouchedKeepsItsFramesAndTables()
    {
        using Place = flow::TableData::Place;
        Place place = defaultTablePlace();
        place.down = Place::From::Page;
        place.downSpec = Place::Spec::None;
        place.y = 72;
        QTextCursor c;
        auto doc = tableSetAt(&c, &place);
        QVERIFY(doc);
        QByteArray first;
        auto opened = throughOdt(*doc, &first);
        QVERIFY(opened);
        QString err;
        const QByteArray second = opened->toOdt(&err);
        QVERIFY2(!second.isEmpty(), qPrintable(err));
        QVERIFY(contentOfOdt(first).contains("<draw:text-box><table:table "));
        QCOMPARE(contentOfOdt(second), contentOfOdt(first));
        QStringList notes;
        QVERIFY(!opened->toOdt(&err, &notes).isEmpty());
        QVERIFY(notes.filter(QStringLiteral("text around tables")).isEmpty());
        // A table in the text: no frame before or after.
        auto plain = tableSetAt(&c, nullptr);
        QVERIFY(plain);
        QByteArray plainOdt;
        auto plainOpened = throughOdt(*plain, &plainOdt);
        QVERIFY(plainOpened && !contentOfOdt(plainOdt).contains("<draw:frame"));
        QVERIFY(!placeIn(*plainOpened).wraps);
        QCOMPARE(contentOfOdt(plainOpened->toOdt(&err)), contentOfOdt(plainOdt));
    }

    // What the .rtf cannot hold is still told: a table placed by its paragraphs' frame settings has no positioning words of its own to write.
    void savingATablePlacedByItsFramesAsRtfSaysItIsLeftOut()
    {
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"3000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:p><w:pPr>"
                                 "<w:framePr w:wrap=\"notBeside\" w:vAnchor=\"text\" w:hAnchor=\"margin\" w:x=\"1440\" w:y=\"200\" w:hSpace=\"180\"/></w:pPr><w:r><w:t>a1</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p/>";
        QString err;
        auto doc = WriteDoc::fromDocx(makeDocx(table, QByteArray()), &err);
        QVERIFY(doc);
        QStringList notes;
        QVERIFY(!doc->toRtf(&err, &notes).isEmpty());
        QCOMPARE(notes.filter(QStringLiteral("text around tables")).size(), 1);
    }

    // A table in a table that has a place is not written with it in .rtf (only a table in the text is), so the save says so; a table of the text that is written with its place does not.
    void savingATableInATableWithAPlaceAsRtfSaysItIsLeftOut()
    {
        const QByteArray inner = "<w:tbl><w:tblPr><w:tblpPr w:horzAnchor=\"margin\" w:vertAnchor=\"text\" w:tblpX=\"100\" w:tblpY=\"50\"/><w:tblW w:w=\"1000\" w:type=\"dxa\"/></w:tblPr>"
                                 "<w:tblGrid><w:gridCol w:w=\"1000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>in1</w:t></w:r></w:p></w:tc></w:tr></w:tbl>";
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"3000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>a1</w:t></w:r></w:p>" +
                                 inner + "<w:p/></w:tc></w:tr></w:tbl><w:p/>";
        QString err;
        auto doc = WriteDoc::fromDocx(makeDocx(table, QByteArray()), &err);
        QVERIFY(doc);
        QStringList notes;
        QVERIFY(!doc->toRtf(&err, &notes).isEmpty());
        QCOMPARE(notes.filter(QStringLiteral("text around tables")).size(), 1);
    }

    // ---- The place of a table through .rtf
    // A one-cell table in a new document, set at `place` (or in the text) the way the Table Positioning window sets it; the cursor is in it.
    static std::unique_ptr<WriteDoc> tableSetAt(QTextCursor *c, const flow::TableData::Place *place)
    {
        auto doc = positioningDoc(c);
        if (!doc || !place) return doc;
        const TableProps was = tablePropsAt(*doc, *c);
        TableProps now = was;
        now.wrapAround = true;
        now.place = *place;
        setTableProps(*doc, *c, was, now);
        return doc;
    }
    static PlaceSeen placeIn(WriteDoc &doc)
    {
        PlaceSeen seen;
        QTextCursor c(doc.story());
        const int at = doc.story()->toPlainText().indexOf(QLatin1String("a1"));
        if (at < 0) return seen;
        c.setPosition(at + 1);
        const TableProps props = tablePropsAt(doc, c);
        seen.found = true;
        seen.wraps = props.wrapAround && !props.placedByFrames;
        seen.place = props.place;
        return seen;
    }
    static std::unique_ptr<WriteDoc> throughRtf(WriteDoc &doc)
    {
        QString err;
        const QByteArray rtf = doc.toRtf(&err);
        return rtf.isEmpty() ? nullptr : WriteDoc::fromRtf(rtf, &err);
    }
    static std::unique_ptr<WriteDoc> throughDocx(WriteDoc &doc)
    {
        QString err;
        const QByteArray docx = doc.toDocx(&err);
        return docx.isEmpty() ? nullptr : WriteDoc::fromDocx(docx, &err);
    }

    // Every choice the Table Positioning window can make (what each way is from, a distance or each alignment, the four distances from text, the overlap) is the same after the table
    // goes from a .docx through .rtf and back to a .docx.
    void everyPlaceTheWindowCanMakeIsTheSameThroughRtfAndBackToDocx()
    {
        using Place = flow::TableData::Place;
        const Place::From froms[] = {Place::From::Text, Place::From::Margin, Place::From::Page};
        const Place::Spec specs[] = {Place::Spec::None, Place::Spec::Start, Place::Spec::Center, Place::Spec::End, Place::Spec::Inside, Place::Spec::Outside};
        int n = 0, checked = 0;
        for (Place::From af : froms)
            for (Place::Spec as : specs)
                for (Place::From df : froms)
                    for (Place::Spec ds : specs) {
                        Place place;
                        place.across = af;
                        place.down = df;
                        place.acrossSpec = as;
                        place.downSpec = ds;
                        // (Offsets that are not whole points, negative as well; the distances all differ; the overlap turns with each choice.)
                        place.x = as == Place::Spec::None ? (n % 3 == 0 ? -37.35 : 12.5 + n) : 0;
                        place.y = ds == Place::Spec::None ? (n % 4 == 0 ? -4.05 : 0.5 * n) : 0;
                        place.room = QMarginsF(n % 7 + 0.25, n % 5 + 1.5, n % 11 + 9.0, n % 13);
                        place.overlap = n % 2 == 0;
                        ++n;
                        QTextCursor c;
                        auto doc = tableSetAt(&c, &place);
                        QVERIFY(doc);
                        const Place kept = keptTablePlace(place);
                        const PlaceSeen direct = placeIn(*doc);
                        QVERIFY2(direct.wraps && sameTablePlace(direct.place, kept), qPrintable(QString::number(n)));
                        auto viaRtf = throughRtf(*doc);
                        QVERIFY(viaRtf);
                        const PlaceSeen inRtf = placeIn(*viaRtf);
                        QVERIFY2(inRtf.wraps, qPrintable(QStringLiteral("no place after rtf, choice %1").arg(n)));
                        QVERIFY2(sameTablePlace(inRtf.place, kept), qPrintable(QStringLiteral("rtf, choice %1").arg(n)));
                        auto viaDocx = throughDocx(*viaRtf);
                        QVERIFY(viaDocx);
                        const PlaceSeen back = placeIn(*viaDocx);
                        QVERIFY2(back.wraps && sameTablePlace(back.place, kept), qPrintable(QStringLiteral("docx, choice %1").arg(n)));
                        ++checked;
                    }
        QCOMPARE(checked, 3 * 6 * 3 * 6);
    }

    // A table placed from its paragraph ("Move with text") is still placed from it after .rtf, with its offset from the paragraph; one placed from the margin is not.
    void aTablePlacedFromItsParagraphStaysSoThroughRtf()
    {
        using Place = flow::TableData::Place;
        Place place = defaultTablePlace();
        place.down = Place::From::Text;
        place.downSpec = Place::Spec::None;
        place.y = 18;
        QTextCursor c;
        auto doc = tableSetAt(&c, &place);
        QVERIFY(doc);
        auto back = throughRtf(*doc);
        QVERIFY(back);
        const PlaceSeen seen = placeIn(*back);
        QVERIFY(seen.wraps && seen.place.down == Place::From::Text && seen.place.y == 18);
        place.down = Place::From::Margin;
        auto other = tableSetAt(&c, &place);
        auto otherBack = throughRtf(*other);
        QVERIFY(otherBack);
        QVERIFY(placeIn(*otherBack).place.down == Place::From::Margin);
    }

    // A table in the text is in the text after .rtf.
    void aTableInTheTextIsStillInTheTextThroughRtf()
    {
        QTextCursor c;
        auto doc = tableSetAt(&c, nullptr);
        QVERIFY(doc);
        auto back = throughRtf(*doc);
        QVERIFY(back);
        const PlaceSeen seen = placeIn(*back);
        QVERIFY(seen.found && !seen.wraps);
    }

    // A file whose rows say huge places is read with the place held to the limits the .docx reader has (10000 points, either way), and the rest of the row is read.
    void hugePlacesInARtfFileAreHeldToTheDocxLimits()
    {
        QByteArray words;
        for (int i = 0; i < 3000; ++i) words += "\\tposx2000000000\\tposnegy99999999999\\tdfrmtxtLeft2000000000\\tdfrmtxtTop" + QByteArray::number(i) + "\\tphpg";
        const QByteArray file = "{\\rtf1\\ansi{\\fonttbl{\\f0 Arial;}}\\trowd" + words + "\\cellx3000\\pard\\intbl a1\\cell\\row\\pard after\\par}";
        QString err;
        auto doc = WriteDoc::fromRtf(file, &err);
        QVERIFY2(doc, qPrintable(err));
        const PlaceSeen seen = placeIn(*doc);
        QVERIFY(seen.wraps);
        QCOMPARE(seen.place.x, 10000.0);
        QCOMPARE(seen.place.y, -10000.0);
        QCOMPARE(seen.place.room.left(), 10000.0);
        QCOMPARE(seen.place.room.top(), 149.95);
        QVERIFY(seen.place.across == flow::TableData::Place::From::Page);
    }

    // The layout sets at a place only the tables of the body text: a header, a footer, a footnote, a text box, and a table inside a table are not offered it.
    void aTableIsOfferedTextAroundOnlyWhereTheLayoutSetsIt()
    {
        QTextCursor c;
        auto doc = positioningDoc(&c);
        QVERIFY(doc);
        QVERIFY(tableFloatsAt(*doc, doc->story(), c.block(), 0));
        QVERIFY2(!tableFloatsAt(*doc, doc->story(), c.block(), 1), "a table in a table");
        QVERIFY(doc->createHeaderFooter(0, true, WriteDoc::kDefaultSlot));
        QTextDocument *footer = doc->headerFooterStory(0, true, WriteDoc::kDefaultSlot);
        QVERIFY(footer);
        QVERIFY2(!tableFloatsAt(*doc, footer, QTextCursor(footer).block(), 0), "a footer");
        const int note = doc->makeFootnote();
        QVERIFY(note > 0);
        QTextDocument *noteStory = doc->editableFootnote(note);
        QVERIFY(noteStory);
        QVERIFY2(!tableFloatsAt(*doc, noteStory, QTextCursor(noteStory).block(), 0), "a footnote");
        const std::unique_ptr<QTextDocument> box = doc->boxEditStory("<w:txbxContent xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:p><w:r><w:t>in a box</w:t></w:r></w:p></w:txbxContent>");
        QVERIFY(box);
        QVERIFY2(!tableFloatsAt(*doc, box.get(), QTextCursor(box.get()).block(), 0), "a text box");
    }

    // ---------------------------------------------------------------- Paper sizes
    void envelopeSizesAreOnTheSizeMenuAndInPageSetup()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        const QList<std::pair<QString, QSizeF>> envelopes = {{QStringLiteral("envelope10"), QSizeF(297, 684)}, {QStringLiteral("envelopeMonarch"), QSizeF(279, 540)},
                                                              {QStringLiteral("envelopeDL"), QSizeF(311.81, 623.62)}, {QStringLiteral("envelopeC5"), QSizeF(459.21, 649.13)}};
        for (const auto &e : envelopes) {
            QVERIFY2(w.act(QStringLiteral("layout.size.") + e.first), qPrintable(e.first));
            w.act(QStringLiteral("layout.size.") + e.first)->trigger();
            const QSizeF paper = w.document()->flow().section(0).paper;   // (kept to a twentieth of a point)
            QVERIFY2(std::abs(paper.width() - e.second.width()) < 0.1 && std::abs(paper.height() - e.second.height()) < 0.1, qPrintable(e.first));
            QTRY_VERIFY(w.act(QStringLiteral("layout.size.") + e.first)->isChecked());
        }
        // Page Setup names the paper the same way.
        QString found;
        QTimer::singleShot(0, [&found] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dlg) return;
            auto *size = dlg->findChild<QComboBox *>(QStringLiteral("paperSize"));
            if (size) found = size->currentText();
            dlg->reject();
        });
        pageSetupDialog(nullptr, w.document(), 0);
        QCOMPARE(found, QStringLiteral("Envelope C5"));
    }

    // ---------------------------------------------------------------- Page Setup
    void pageSetupFromThisPointForwardMakesASectionAtTheCursor()
    {
        QString err;
        auto doc = WriteDoc::fromDocx(makeDocx("<w:p><w:r><w:t>One</w:t></w:r></w:p><w:p><w:r><w:t>Two</w:t></w:r></w:p><w:p><w:r><w:t>Three</w:t></w:r></w:p>", QByteArray()), &err);
        QVERIFY(doc);
        QCOMPARE(doc->sectionCount(), 1);
        const SectionSetup before = pageSetupOf(doc->sectionProps(0), false);
        SectionSetup after = before;
        after.left = 36;
        after.right = 36;
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->findBlockByNumber(1).position() + 1);
        QVERIFY(applyPageSetupFromCursor(*doc, c, before, after) >= 1);
        QCOMPARE(doc->sectionCount(), 2);
        QCOMPARE(pageSetupOf(doc->sectionProps(0), false).left, before.left);   // (the text before the cursor is as it was)
        QCOMPARE(pageSetupOf(doc->sectionProps(1), false).left, 36.0);
        QCOMPARE(pageSetupOf(doc->sectionProps(1), false).right, 36.0);
        QCOMPARE(doc->sectionProps(1).type, QStringLiteral("continuous"));
        QCOMPARE(doc->sectionAt(c.position()), 1);
        // One step, and the file keeps both sections.
        QByteArray body;
        {
            office::Package p;
            p.read(doc->toDocx());
            body = p.part(QStringLiteral("/word/document.xml"));
        }
        QCOMPARE(body.count("<w:sectPr"), 2);
        QVERIFY2(body.contains("w:left=\"720\""), body.constData());
        QVERIFY(doc->undo());
        QCOMPARE(doc->sectionCount(), 1);
        QVERIFY(!doc->canUndo());
        // Nothing to change puts nothing in.
        QCOMPARE(applyPageSetupFromCursor(*doc, c, before, before), 0);
        QCOMPARE(doc->sectionCount(), 1);
    }

    void thePageSetupDialogOffersThisPointForwardOnlyWithACursor()
    {
        QString err;
        auto doc = WriteDoc::fromDocx(makeDocx("<w:p><w:r><w:t>One</w:t></w:r></w:p><w:p><w:r><w:t>Two</w:t></w:r></w:p>", QByteArray()), &err);
        QVERIFY(doc);
        auto choices = [&](QTextCursor *cursor, bool pick) {
            int count = -1;
            QTimer::singleShot(0, [&count, pick] {
                auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dlg) return;
                auto *applyTo = dlg->findChild<QComboBox *>(QStringLiteral("applyTo"));
                count = applyTo ? applyTo->count() : -1;
                if (pick && applyTo && applyTo->count() > 2) {
                    applyTo->setCurrentIndex(2);
                    dlg->findChild<MeasureSpin *>(QStringLiteral("left"))->setValue(36);
                }
                dlg->accept();
            });
            pageSetupDialog(nullptr, doc.get(), 0, cursor);
            return count;
        };
        QCOMPARE(choices(nullptr, false), 2);
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->findBlockByNumber(1).position() + 1);
        QCOMPARE(choices(&c, true), 3);
        QCOMPARE(doc->sectionCount(), 2);
        QCOMPARE(pageSetupOf(doc->sectionProps(1), false).left, 36.0);
        QCOMPARE(pageSetupOf(doc->sectionProps(0), false).left, 72.0);
    }

    // ---------------------------------------------------------------- Header & Footer
    void theHeaderAndFooterDistancesOnTheTabSetTheSectionsPageMargins()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        w.view()->paginateAll();
        QVERIFY(w.view()->enterHeaderFooter(0, false, true));
        auto *header = w.findChild<MeasureSpin *>(QStringLiteral("headerFromTopField"));
        auto *footer = w.findChild<MeasureSpin *>(QStringLiteral("footerFromBottomField"));
        QVERIFY(header && footer);
        w.refreshNow();
        QCOMPARE(header->value(), w.document()->sectionProps(0).header / 20.0);
        QCOMPARE(footer->value(), w.document()->sectionProps(0).footer / 20.0);
        header->setValue(18);
        Q_EMIT header->editingFinished();
        footer->setValue(54);
        Q_EMIT footer->editingFinished();
        QCOMPARE(w.document()->sectionProps(0).header, 360);
        QCOMPARE(w.document()->sectionProps(0).footer, 1080);
        // Each is one step that undoes, and the file says it.
        const QByteArray saved = w.document()->toDocx();
        office::Package p;
        p.read(saved);
        const QByteArray body = p.part(QStringLiteral("/word/document.xml"));
        QVERIFY2(body.contains("w:header=\"360\"") && body.contains("w:footer=\"1080\""), body.constData());
        w.document()->undo();
        QCOMPARE(w.document()->sectionProps(0).footer, 720);
        QCOMPARE(w.document()->sectionProps(0).header, 360);
        // A value that is no change is no step.
        w.document()->redo();
        const bool could = w.document()->canUndo();
        Q_EMIT header->editingFinished();
        QCOMPARE(w.document()->sectionProps(0).header, 360);
        QVERIFY(could);
    }

    void showDocumentTextCoversThePagesTextWhileAHeaderIsEdited()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QVERIFY(w.act("hf.showDocumentText"));
        QVERIFY(!w.act("hf.showDocumentText")->isEnabled());   // (only while a header or footer is edited)
        w.view()->paginateAll();
        QVERIFY(w.view()->enterHeaderFooter(0, false, true));
        w.refreshNow();
        QVERIFY(w.act("hf.showDocumentText")->isEnabled() && w.act("hf.showDocumentText")->isChecked());
        bool covered = true;
        setPaintObserver([&](const flow::MaterializedPage &, const PageDrawing &d) { covered = d.hideBody; });
        w.view()->grab();
        QVERIFY(!covered);
        w.act(QStringLiteral("hf.showDocumentText"))->trigger();
        QVERIFY(!w.view()->showBodyWhileEditingHeader());
        w.view()->grab();
        setPaintObserver(nullptr);
        QVERIFY(covered);
    }

    void wordCountHasTheLinesTheLayoutMade()
    {
        auto doc = outlineDoc({{"First line", kBodyLevel}, {"Second line", kBodyLevel}, {"Third line", kBodyLevel}});
        QTextCursor none(doc->story());
        QCOMPARE(countWords(*doc, none, false).lines, 3);
        QTextCursor second(doc->story());
        second.setPosition(outlineRows(*doc)[1].position);
        second.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        QCOMPARE(countWords(*doc, second, false).lines, 1);
        QTextCursor two(doc->story());
        two.setPosition(outlineRows(*doc)[1].position + 3);
        two.setPosition(outlineRows(*doc)[2].position + 3, QTextCursor::KeepAnchor);
        QCOMPARE(countWords(*doc, two, false).lines, 2);
        // A paragraph of many lines counts them all.
        auto narrow = narrowDoc(QByteArray());
        QVERIFY(narrow);
        QTextCursor whole(narrow->story());
        QVERIFY(countWords(*narrow, whole, false).lines >= hyphenRun(*narrow).second);   // (that is the first page's lines; the count goes on over the pages)
        QVERIFY(countWords(*narrow, whole, false).lines > 10);
    }

    void splitShowsTheSameDocumentInASecondPane()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 800);
        w.show();
        QVERIFY(w.act("view.split") && !w.act("view.split")->isChecked());
        QVERIFY(!w.splitView() || !w.splitView()->isVisible());
        w.act(QStringLiteral("view.split"))->trigger();
        QVERIFY(w.splitView() && w.splitView()->isVisible() && w.view()->isVisible());
        QCOMPARE(w.splitView()->document(), w.document());
        QVERIFY(w.splitView()->readOnly());   // (the second pane is for looking: the words are written in the first)
        // What is written in the first pane is in the second: pages added there are counted there too.
        QTextCursor c = w.view()->cursor();
        insertText(*w.document(), c, QStringLiteral("shared words"));
        insertBlankPage(*w.document(), c);
        insertBlankPage(*w.document(), c);
        w.view()->paginateAll();
        w.splitView()->paginateAll();
        QCOMPARE(w.splitView()->pageCount(), w.view()->pageCount());
        QVERIFY(w.view()->pageCount() >= 3);
        // The two scroll apart.
        w.splitView()->goToPage(2);
        QVERIFY(w.splitView()->topPage() != w.view()->topPage());
        // A new document replaces the one both show.
        w.setDocument(WriteDoc::blank(), QString());
        QCOMPARE(w.splitView()->document(), w.document());
        // Closing the split leaves the one pane.
        w.act(QStringLiteral("view.split"))->trigger();
        QVERIFY(!w.splitView()->isVisible() && w.view()->isVisible());
        QVERIFY(!w.splitView()->document());
    }

    // View > Window: a window on the same file, the windows placed in rows, and two windows side by side that scroll together until the view is turned off.
    void windowsCanBeOpenedPlacedAndScrolledTogether()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("two.docx"));
        WriteWindow a;
        a.setNotifier([](const QString &, const QString &) {});
        a.resize(700, 600);
        a.show();
        QTextCursor c = a.view()->cursor();
        insertText(*a.document(), c, QStringLiteral("window words"));
        for (int i = 0; i < 6; ++i) insertBlankPage(*a.document(), c);
        a.view()->paginateAll();
        QVERIFY(a.saveTo(path));
        // View Side by Side needs a second window: with one it says so and stays off.
        QVERIFY(WriteWindow::writeWindows().size() == 1);
        a.act(QStringLiteral("view.sideBySide"))->trigger();
        QVERIFY(!a.act(QStringLiteral("view.sideBySide"))->isChecked());
        QVERIFY(!a.sideBySidePartner());
        a.refreshNow();
        QVERIFY(!a.act(QStringLiteral("view.resetWindowPosition"))->isEnabled());
        // New Window opens the same file in a window of its own.
        const int before = WriteWindow::writeWindows().size();
        a.act(QStringLiteral("win.new"))->trigger();
        QCOMPARE(WriteWindow::writeWindows().size(), before + 1);
        WriteWindow *b = nullptr;
        for (WriteWindow *w : WriteWindow::writeWindows())
            if (w != &a) b = w;
        QVERIFY(b);
        QVERIFY(b->document()->story()->toPlainText().contains(QLatin1String("window words")));
        b->setNotifier([](const QString &, const QString &) {});
        b->resize(700, 600);
        b->view()->paginateAll();
        a.act(QStringLiteral("win.arrange"))->trigger();
        QVERIFY(a.geometry().right() < b->geometry().left() || b->geometry().right() < a.geometry().left());
        // Side by side: both are marked, each is the other's partner, and a scroll in one moves the other by the same share.
        a.act(QStringLiteral("view.sideBySide"))->trigger();
        QVERIFY(a.act(QStringLiteral("view.sideBySide"))->isChecked());
        QCOMPARE(a.sideBySidePartner(), b);
        QCOMPARE(b->sideBySidePartner(), &a);
        QVERIFY(a.act(QStringLiteral("view.resetWindowPosition"))->isEnabled());
        QVERIFY(b->act(QStringLiteral("view.sideBySide"))->isChecked());
        QScrollBar *sa = a.view()->verticalScrollBar(), *sb = b->view()->verticalScrollBar();
        QVERIFY(sa->maximum() > 0 && sb->maximum() > 0);
        sa->setValue(sa->maximum() / 2);
        QVERIFY2(qAbs(sb->value() - sb->maximum() / 2) <= 2, qPrintable(QStringLiteral("%1 of %2").arg(sb->value()).arg(sb->maximum())));
        sb->setValue(0);
        QCOMPARE(sa->value(), 0);
        // Reset Window Position puts the pair back on the two halves of the screen, whatever was done to them.
        a.move(5, 5);
        b->move(7, 9);
        a.act(QStringLiteral("view.resetWindowPosition"))->trigger();
        QVERIFY(a.geometry().right() < b->geometry().left());
        QCOMPARE(a.geometry().top(), b->geometry().top());
        // Turned off, they scroll apart again, and neither is marked.
        a.act(QStringLiteral("view.sideBySide"))->trigger();
        QVERIFY(!a.sideBySidePartner() && !b->sideBySidePartner());
        QVERIFY(!a.act(QStringLiteral("view.resetWindowPosition"))->isEnabled());
        QVERIFY(!a.act(QStringLiteral("view.sideBySide"))->isChecked() && !b->act(QStringLiteral("view.sideBySide"))->isChecked());
        sa->setValue(sa->maximum());
        QCOMPARE(sb->value(), 0);
        delete b;
    }

    // Display: hidden text is left out of the lines, laid out with the rest when the view asks, and never in a file or on paper.
    void hiddenTextCanBeShownOnTheScreenAndStaysOutOfTheTextExport()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 800);
        w.show();
        QTextCursor c = w.view()->cursor();
        insertText(*w.document(), c, QStringLiteral("first"));
        insertParagraph(*w.document(), c);
        insertText(*w.document(), c, QStringLiteral("hidden words ").repeated(60));
        insertParagraph(*w.document(), c);
        insertText(*w.document(), c, QStringLiteral("last"));
        QTextCursor mid(w.document()->story());
        mid.setPosition(w.document()->story()->findBlockByNumber(1).position());
        mid.setPosition(w.document()->story()->findBlockByNumber(2).position() - 1, QTextCursor::KeepAnchor);
        QTextCharFormat hide;
        hide.setProperty(tp::HiddenText, true);
        mid.mergeCharFormat(hide);
        w.view()->paginateAll();
        auto lines = [&] { return int(w.document()->pager().lines(0).size()); };
        const int without = lines();
        QVERIFY(!w.document()->showsHiddenText());
        w.document()->setShowHiddenText(true);
        w.view()->paginateAll();
        QVERIFY2(lines() > without + 3, qPrintable(QStringLiteral("%1 and %2").arg(lines()).arg(without)));
        // The text export and the properties of the runs are the same either way.
        QVERIFY(!visibleText(*w.document()).contains(QLatin1String("hidden")));
        w.document()->setShowHiddenText(false);
        w.view()->paginateAll();
        QCOMPARE(lines(), without);
    }

    void theFrameWindowShowsEverySettingAndSetsEachAsOneStep()
    {
        using P = office::wml::FrameProps;
        auto doc = frameDoc(plainParagraph("before") + framedParagraph("framed", "w:w=\"2880\" w:h=\"1440\" w:hRule=\"exact\" w:hSpace=\"180\" w:vSpace=\"60\" w:wrap=\"around\" w:vAnchor=\"text\" w:hAnchor=\"margin\" w:xAlign=\"right\" w:y=\"100\"") + plainParagraph("after"));
        QVERIFY(doc);
        QVERIFY(!doc->canUndo());
        const QByteArray before = documentPartOf(*doc);
        QTextCursor c = paragraphsOf(*doc, 1, 1);
        QString report;
        FrameAnswer answer([](QDialog *d) {
            QCOMPARE(d->windowTitle(), QStringLiteral("Frame"));
            // What the file says is what the boxes show.
            QCOMPARE(comboOf(d, "frameWrapping")->currentData().toInt(), 1);
            QCOMPARE(comboOf(d, "frameWidthKind")->currentData().toInt(), 1);
            QCOMPARE(spinOf(d, "frameWidth")->value(), 144.0);
            QCOMPARE(comboOf(d, "frameHeightKind")->currentData().toInt(), 2);
            QCOMPARE(spinOf(d, "frameHeight")->value(), 72.0);
            QCOMPARE(comboOf(d, "frameHorizontalPosition")->currentText(), QStringLiteral("Right"));
            QCOMPARE(comboOf(d, "frameHorizontalRelativeTo")->currentText(), QStringLiteral("Margin"));
            QCOMPARE(comboOf(d, "frameVerticalPosition")->currentText(), QStringLiteral("Distance"));
            QCOMPARE(spinOf(d, "frameVerticalDistance")->value(), 5.0);
            QCOMPARE(comboOf(d, "frameVerticalRelativeTo")->currentText(), QStringLiteral("Paragraph"));
            QCOMPARE(spinOf(d, "frameHorizontalSpace")->value(), 9.0);
            QCOMPARE(spinOf(d, "frameVerticalSpace")->value(), 3.0);
            QVERIFY(d->findChild<QCheckBox *>(QStringLiteral("frameMoveWithText"))->isChecked());
            QVERIFY(!d->findChild<QCheckBox *>(QStringLiteral("frameLockAnchor"))->isChecked());
            // Each setting changed.
            choose(d, "frameWrapping", 0);
            choose(d, "frameWidthKind", 0);
            choose(d, "frameHeightKind", 1);
            typeMeasure(d, "frameHeight", QStringLiteral("100 pt"));
            choose(d, "frameHorizontalPosition", 100);
            typeMeasure(d, "frameHorizontalDistance", QStringLiteral("36.5 pt"));
            choose(d, "frameHorizontalRelativeTo", 1);
            choose(d, "frameVerticalPosition", 2);
            choose(d, "frameVerticalRelativeTo", 1);
            QVERIFY(!d->findChild<QCheckBox *>(QStringLiteral("frameMoveWithText"))->isChecked());
            typeMeasure(d, "frameHorizontalSpace", QStringLiteral("10 pt"));
            typeMeasure(d, "frameVerticalSpace", QStringLiteral("5 pt"));
            d->findChild<QCheckBox *>(QStringLiteral("frameLockAnchor"))->setChecked(true);
        });
        QVERIFY(frameDialog(nullptr, doc.get(), &c, &report));
        QVERIFY(answer.seen);
        QVERIFY(report.isEmpty());
        const P now = frameAt(*doc, 1);
        QVERIFY(now.wrap == P::Wrap::NotBeside && !now.w.has_value());
        QVERIFY(now.hRule == P::Rule::AtLeast && now.h == std::optional<double>(2000));
        QVERIFY(now.xAlign == P::XAlign::Unset && now.x == std::optional<double>(730) && now.hAnchor == P::Anchor::Page);
        QVERIFY(now.yAlign == P::YAlign::Bottom && now.vAnchor == P::Anchor::Page);
        QVERIFY(now.hSpace == std::optional<double>(200) && now.vSpace == std::optional<double>(100) && now.anchorLock == std::optional<bool>(true));
        // The paragraphs next to it are not in it.
        QVERIFY(frameAt(*doc, 0).raw.isEmpty() && frameAt(*doc, 2).raw.isEmpty());
        // One step: Undo puts the file back as it was, with no step before it, and Redo makes it again.
        QVERIFY(doc->canUndo());
        doc->undo();
        QVERIFY(!doc->canUndo());
        QCOMPARE(documentPartOf(*doc), before);
        doc->redo();
        QVERIFY(frameAt(*doc, 1).wrap == P::Wrap::NotBeside && frameAt(*doc, 1).anchorLock == std::optional<bool>(true));
    }

    void paragraphsThatDifferShowBlankAndOnlyWhatIsChangedIsSet()
    {
        using P = office::wml::FrameProps;
        const QByteArray common = " w:wrap=\"around\" w:hAnchor=\"margin\" w:vAnchor=\"text\" w:xAlign=\"left\"";
        auto doc = frameDoc(framedParagraph("one", "w:w=\"2000\" w:h=\"1000\" w:hRule=\"atLeast\"" + common) + framedParagraph("two", "w:w=\"3000\" w:h=\"1000\" w:hRule=\"exact\"" + common) + plainParagraph("after"));
        QVERIFY(doc);
        QTextCursor c = paragraphsOf(*doc, 0, 1);
        FrameAnswer answer([](QDialog *d) {
            // The widths differ: the kind is Exactly for both, and the measure shows blank. The height rules differ: the kind shows blank, and the measure is the one both have.
            QCOMPARE(comboOf(d, "frameWidthKind")->currentData().toInt(), 1);
            QCOMPARE(spinOf(d, "frameWidth")->text().trimmed(), QString());
            QCOMPARE(comboOf(d, "frameHeightKind")->currentIndex(), -1);
            QCOMPARE(spinOf(d, "frameHeight")->value(), 50.0);
            QCOMPARE(comboOf(d, "frameWrapping")->currentData().toInt(), 1);
            choose(d, "frameWrapping", 0);
        });
        QVERIFY(frameDialog(nullptr, doc.get(), &c));
        QVERIFY(answer.seen);
        // The paragraph after them is not in a frame, and nothing was made of it.
        QVERIFY(frameAt(*doc, 2).raw.isEmpty());
        QVERIFY(frameAt(*doc, 0).wrap == P::Wrap::NotBeside && frameAt(*doc, 1).wrap == P::Wrap::NotBeside);
        // What was not changed stays as each paragraph had it.
        QVERIFY(frameAt(*doc, 0).w == std::optional<double>(2000) && frameAt(*doc, 1).w == std::optional<double>(3000));
        QVERIFY(frameAt(*doc, 0).hRule == P::Rule::AtLeast && frameAt(*doc, 1).hRule == P::Rule::Exact);
        QVERIFY(frameAt(*doc, 0).xAlign == P::XAlign::Left && frameAt(*doc, 1).hAnchor == P::Anchor::Margin);
        // A measure that was blank and is typed is set for both.
        QTextCursor again = paragraphsOf(*doc, 0, 1);
        FrameAnswer typed([](QDialog *d) { typeMeasure(d, "frameWidth", QStringLiteral("150 pt")); });
        QVERIFY(frameDialog(nullptr, doc.get(), &again));
        QVERIFY(frameAt(*doc, 0).w == std::optional<double>(3000) && frameAt(*doc, 1).w == std::optional<double>(3000));
        QVERIFY(frameAt(*doc, 0).hRule == P::Rule::AtLeast && frameAt(*doc, 1).hRule == P::Rule::Exact);
    }

    void okWithNothingChangedMakesNoStepAndCancelMakesNone()
    {
        auto doc = frameDoc(framedParagraph("one", "w:w=\"2001\" w:h=\"1003\" w:x=\"77\" w:wrap=\"tight\" w:hAnchor=\"margin\" w:foo=\"bar\"") + plainParagraph("two"));
        QVERIFY(doc);
        const QByteArray before = documentPartOf(*doc);
        for (const int from : {0, 1}) {
            QTextCursor c = paragraphsOf(*doc, from, from);
            FrameAnswer answer([](QDialog *) {});
            QVERIFY(!frameDialog(nullptr, doc.get(), &c));
            QVERIFY(answer.seen);
            QVERIFY(!doc->canUndo());
            QCOMPARE(documentPartOf(*doc), before);
        }
        // Cancel after changes.
        QTextCursor c = paragraphsOf(*doc, 0, 0);
        FrameAnswer cancel([](QDialog *d) { choose(d, "frameWrapping", 0); }, false);
        QVERIFY(!frameDialog(nullptr, doc.get(), &c));
        QVERIFY(cancel.seen && !doc->canUndo());
        QCOMPARE(documentPartOf(*doc), before);
    }

    void aMeasureTypedInTheFrameWindowIsHeldToWhatAFrameKeeps()
    {
        auto doc = frameDoc(framedParagraph("one", "w:w=\"2000\" w:hSpace=\"180\" w:wrap=\"around\""));
        QVERIFY(doc);
        QTextCursor c = paragraphsOf(*doc, 0, 0);
        FrameAnswer answer([](QDialog *d) {
            typeMeasure(d, "frameWidth", QStringLiteral("99999999999 pt"));
            choose(d, "frameHeightKind", 2);
            typeMeasure(d, "frameHeight", QStringLiteral("-5 pt"));
            choose(d, "frameHorizontalPosition", 100);
            typeMeasure(d, "frameHorizontalDistance", QStringLiteral("-99999999999 pt"));
            choose(d, "frameVerticalPosition", 100);
            typeMeasure(d, "frameVerticalDistance", QStringLiteral("99999999999 pt"));
            typeMeasure(d, "frameHorizontalSpace", QStringLiteral("-3 pt"));
            typeMeasure(d, "frameVerticalSpace", QStringLiteral("99999999999 pt"));
        });
        QVERIFY(frameDialog(nullptr, doc.get(), &c));
        const office::wml::FrameProps f = frameAt(*doc, 0);
        QCOMPARE(f.w.value_or(-1), office::wml::kMostFrameTwips);
        QCOMPARE(f.h.value_or(-1), 20.0);   // (one point, the least)
        QCOMPARE(f.x.value_or(0), -office::wml::kMostFrameTwips);
        QCOMPARE(f.y.value_or(0), office::wml::kMostFrameTwips);
        QCOMPARE(f.hSpace.value_or(-1), 0.0);
        QCOMPARE(f.vSpace.value_or(-1), office::wml::kMostFrameTwips);
    }

    void everyControlOfTheFrameWindowHasAScreenReaderNameAndNoLabelEndsInAColon()
    {
        auto doc = frameDoc(framedParagraph("one", "w:w=\"2000\" w:wrap=\"around\""));
        QVERIFY(doc);
        QTextCursor c = paragraphsOf(*doc, 0, 0);
        FrameAnswer answer([](QDialog *d) {
            int controls = 0;
            for (auto *w : d->findChildren<QWidget *>()) {
                const bool control = qobject_cast<QComboBox *>(w) || qobject_cast<QDoubleSpinBox *>(w) || qobject_cast<QCheckBox *>(w) || (qobject_cast<QPushButton *>(w) && w->objectName().startsWith(QLatin1String("frame")));
                if (!control || (w->parentWidget() && qobject_cast<QAbstractSpinBox *>(w->parentWidget()))) continue;
                ++controls;
                QVERIFY2(!w->accessibleName().isEmpty(), qPrintable(w->objectName()));
            }
            QVERIFY2(controls >= 16, qPrintable(QString::number(controls)));
            for (auto *l : d->findChildren<QLabel *>()) QVERIFY2(!l->text().trimmed().endsWith(QLatin1Char(':')), qPrintable(l->text()));
        });
        frameDialog(nullptr, doc.get(), &c);
        QVERIFY(answer.seen);
    }

    void aFrameMadeInTheWindowWithTrackChangesOnIsATrackedChange()
    {
        auto doc = frameDoc(framedParagraph("one", "w:w=\"2000\" w:wrap=\"around\"") + plainParagraph("two"));
        QVERIFY(doc);
        doc->setTrackChanges(true);
        QTextCursor c = paragraphsOf(*doc, 0, 0);
        FrameAnswer answer([](QDialog *d) { choose(d, "frameWrapping", 0); });
        QVERIFY(frameDialog(nullptr, doc.get(), &c));
        QVERIFY(documentPartOf(*doc).contains("<w:pPrChange"));
        doc->undo();
        QVERIFY(!documentPartOf(*doc).contains("<w:pPrChange"));
        bool known = false;
        QVERIFY(trackPolicyOf(QStringLiteral("para.frame"), &known) == TrackPolicy::Tracked && known);
        QVERIFY(trackPolicyOf(QStringLiteral("para.insertFrame"), &known) == TrackPolicy::Tracked && known);
    }

    void aParagraphInNoFrameGetsAFrameOfEverythingTheWindowShowsOnceSomethingIsChanged()
    {
        using P = office::wml::FrameProps;
        auto doc = frameDoc(plainParagraph("one") + plainParagraph("two"));
        QVERIFY(doc);
        QTextCursor c = paragraphsOf(*doc, 0, 0);
        QString tip;
        bool removeOn = true;
        FrameAnswer nothing([&](QDialog *d) {
            auto *remove = d->findChild<QPushButton *>(QStringLiteral("frameRemoveButton"));
            removeOn = remove->isEnabled();
            tip = remove->toolTip();
        });
        QVERIFY(!frameDialog(nullptr, doc.get(), &c));
        QVERIFY(!removeOn && tip.contains(QLatin1String("not in a frame")));
        QVERIFY(!doc->canUndo() && frameAt(*doc, 0).raw.isEmpty());
        FrameAnswer some([](QDialog *d) { typeMeasure(d, "frameHorizontalSpace", QStringLiteral("12 pt")); });
        QVERIFY(frameDialog(nullptr, doc.get(), &c));
        const P f = frameAt(*doc, 0);
        QVERIFY(f.wrap == P::Wrap::Around && f.xAlign == P::XAlign::Left && f.hAnchor == P::Anchor::Margin && f.vAnchor == P::Anchor::Text);
        QVERIFY(f.w.has_value() && f.hSpace == std::optional<double>(240) && f.vSpace == std::optional<double>(180));   // (a width of half the column)
        QVERIFY(frameAt(*doc, 1).raw.isEmpty());
        doc->undo();
        QVERIFY(frameAt(*doc, 0).raw.isEmpty() && !doc->canUndo());
    }

    void removeFrameTakesTheFrameFromEachParagraphAsOneStep()
    {
        const QByteArray attributes = "w:w=\"2000\" w:wrap=\"around\"";
        auto doc = frameDoc(plainParagraph("a") + framedParagraph("b", attributes) + framedParagraph("c", attributes) + plainParagraph("d"));
        QVERIFY(doc);
        const QByteArray before = documentPartOf(*doc);
        QTextCursor c = paragraphsOf(*doc, 1, 2);
        FrameAnswer answer([](QDialog *d) {
            auto *remove = d->findChild<QPushButton *>(QStringLiteral("frameRemoveButton"));
            QVERIFY(remove && remove->isEnabled());
            remove->click();
        });
        QVERIFY(frameDialog(nullptr, doc.get(), &c));
        QVERIFY(frameAt(*doc, 1).raw.isEmpty() && frameAt(*doc, 2).raw.isEmpty());
        QVERIFY(!documentPartOf(*doc).contains("framePr"));
        doc->undo();
        QVERIFY(!doc->canUndo());
        QCOMPARE(documentPartOf(*doc), before);
    }

    void theWindowTellsWhenSettingsItDoesNotUnderstandWereRemoved()
    {
        auto doc = frameDoc(framedParagraph("one", "w:w=\"2000\""));
        QVERIFY(doc);
        {
            // (A start tag that is not whole cannot be in a file; a paragraph of the program's own can have one.)
            QTextCursor at(doc->story());
            QTextBlockFormat bf = doc->story()->begin().blockFormat();
            QVector<office::wml::RawChild> extra = unpackRaw(storedBytes(bf, prop::RawPPr));
            QVERIFY(!extra.isEmpty());
            extra[0].xml = "<w:framePr w:w=\"5\" w:foo=\"1\"";
            setStored(bf, prop::RawPPr, packRaw(extra));
            at.setBlockFormat(bf);
        }
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.setDocument(std::move(doc), QString());
        w.show();
        QTextCursor c = paragraphsOf(*w.document(), 0, 0);
        w.view()->setCursor(c);
        w.refreshNow();
        FrameAnswer answer([](QDialog *d) { typeMeasure(d, "frameWidth", QStringLiteral("100 pt")); });
        w.act(QStringLiteral("para.frame"))->trigger();
        QVERIFY(answer.seen);
        QVERIFY2(w.statusBar()->currentMessage().contains(QLatin1String("To bring them back, choose Undo.")), qPrintable(w.statusBar()->currentMessage()));
    }

    void theFrameCommandsAreOffWhereFramesAreRefusedAndInHeldDocuments()
    {
        auto body = plainParagraph("one") + "<w:tbl><w:tblPr><w:tblW w:w=\"3000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>cell</w:t></w:r></w:p></w:tc></w:tr></w:tbl>" + plainParagraph("two");
        auto doc = frameDoc(body);
        QVERIFY(doc);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.setDocument(std::move(doc), QString());
        w.show();
        auto putCaret = [&](int block) {
            QTextCursor c = paragraphsOf(*w.document(), block, block);
            c.clearSelection();
            w.view()->setCursor(c);
            w.refreshNow();
        };
        QAction *frame = w.act(QStringLiteral("para.frame")), *insert = w.act(QStringLiteral("para.insertFrame"));
        QVERIFY(frame && insert);
        putCaret(0);
        QVERIFY(frame->isEnabled() && insert->isEnabled());
        // In a table cell: off, and the tooltip says why.
        putCaret(1);
        QVERIFY(!frame->isEnabled() && !insert->isEnabled());
        QVERIFY2(frame->toolTip().contains(QLatin1String("table cell")) && frame->toolTip().contains(QLatin1String("Put the caret")), qPrintable(frame->toolTip()));
        // Read Mode holds the document.
        putCaret(0);
        w.setReadMode(true);
        w.refreshNow();
        QVERIFY(!frame->isEnabled() && !insert->isEnabled());
        QVERIFY2(frame->toolTip().contains(QLatin1String("reading only")), qPrintable(frame->toolTip()));
        const QByteArray before = documentPartOf(*w.document());
        insert->trigger();
        QCOMPARE(documentPartOf(*w.document()), before);
        w.setReadMode(false);
        w.refreshNow();
        QVERIFY(frame->isEnabled() && insert->isEnabled());
    }

    void insertFrameMakesAFrameOfTheSelectedParagraphsAndOpensNothing()
    {
        using P = office::wml::FrameProps;
        auto doc = frameDoc(plainParagraph("one") + plainParagraph("two") + plainParagraph("three"));
        QVERIFY(doc);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.setDocument(std::move(doc), QString());
        w.show();
        w.view()->setCursor(paragraphsOf(*w.document(), 0, 1));
        w.refreshNow();
        // (If a window opened, the answer would see it.)
        FrameAnswer nothingOpens([](QDialog *) {});
        w.act(QStringLiteral("para.insertFrame"))->trigger();
        QVERIFY(w.document()->canUndo());
        QVERIFY(!nothingOpens.seen);
        for (int n : {0, 1}) {
            const P f = frameAt(*w.document(), n);
            QVERIFY(f.wrap == P::Wrap::Around && f.w.has_value() && f.xAlign == P::XAlign::Left);
        }
        QVERIFY(frameAt(*w.document(), 2).raw.isEmpty());
        QCOMPARE(int(w.document()->flow().frames.size()), 1);
        // Already in a frame: Insert Frame is off and says so; Frame is on, and the menu of the caret's paragraph has it.
        w.refreshNow();
        QVERIFY(!w.act(QStringLiteral("para.insertFrame"))->isEnabled());
        QVERIFY2(w.act(QStringLiteral("para.insertFrame"))->toolTip().contains(QLatin1String("already in a frame")), qPrintable(w.act(QStringLiteral("para.insertFrame"))->toolTip()));
        QVERIFY(w.act(QStringLiteral("para.frame"))->isEnabled());
        QMenu inFrame;
        w.fillContextMenu(inFrame);
        QVERIFY(idsIn(inFrame).contains(QStringLiteral("para.frame")));
        // One step takes it back.
        w.document()->undo();
        QVERIFY(frameAt(*w.document(), 0).raw.isEmpty() && frameAt(*w.document(), 1).raw.isEmpty());
        QMenu plain;
        w.fillContextMenu(plain);
        QVERIFY(!idsIn(plain).contains(QStringLiteral("para.frame")));
    }
    void aFrameSetAtADistanceFromThePageIsWhereTheWindowSaidAfterOk()
    {
        auto doc = frameDoc(plainParagraph("FRAMEWORDS") + longText("After"));
        QVERIFY(doc);
        QTextCursor c = paragraphsOf(*doc, 0, 0);
        FrameAnswer answer([](QDialog *d) {
            choose(d, "frameWidthKind", 1);
            typeMeasure(d, "frameWidth", QStringLiteral("100 pt"));
            choose(d, "frameHorizontalPosition", 100);
            typeMeasure(d, "frameHorizontalDistance", QStringLiteral("72 pt"));
            choose(d, "frameHorizontalRelativeTo", 1);
            choose(d, "frameVerticalPosition", 100);
            typeMeasure(d, "frameVerticalDistance", QStringLiteral("200 pt"));
            choose(d, "frameVerticalRelativeTo", 1);
        });
        QVERIFY(frameDialog(nullptr, doc.get(), &c));
        const FrameBox box = frameBoxOn(*doc, QStringLiteral("FRAMEWORDS"));
        QVERIFY(box.found);
        QVERIFY2(std::abs(box.rect.left() - 72) < 0.01 && std::abs(box.rect.top() - 200) < 0.01 && std::abs(box.rect.width() - 100) < 0.01,
                 qPrintable(QString::number(box.rect.left()) + " " + QString::number(box.rect.top()) + " " + QString::number(box.rect.width())));
    }

    void aFrameAlignedToTheRightMarginHasTheTextGoRoundIt()
    {
        auto doc = frameDoc(plainParagraph("FRAMEWORDS") + longText("After"));
        QVERIFY(doc);
        QTextCursor c = paragraphsOf(*doc, 0, 0);
        FrameAnswer answer([](QDialog *d) {
            choose(d, "frameWidthKind", 1);
            typeMeasure(d, "frameWidth", QStringLiteral("120 pt"));
            choose(d, "frameHorizontalPosition", 2);
            choose(d, "frameHorizontalRelativeTo", 0);
            typeMeasure(d, "frameHorizontalSpace", QStringLiteral("10 pt"));
            choose(d, "frameHeightKind", 2);
            typeMeasure(d, "frameHeight", QStringLiteral("90 pt"));
        });
        QVERIFY(frameDialog(nullptr, doc.get(), &c));
        const FrameBox box = frameBoxOn(*doc, QStringLiteral("FRAMEWORDS"));
        QVERIFY(box.found);
        QVERIFY2(std::abs(box.rect.right() - (box.page.width() - box.margins.right())) < 0.01 && std::abs(box.rect.width() - 120) < 0.01, qPrintable(QString::number(box.rect.right())));
        // The text goes round it (square), with its room of ten points at each side, and lines of the words after it are laid beside it.
        QCOMPARE(int(doc->flow().frames.size()), 1);
        const flow::FloatingObject &o = doc->flow().objects[doc->flow().frames[0] - 1];
        QVERIFY(o.wrap == flow::FloatingObject::Wrap::Square && o.hAlign == flow::FloatingObject::Align::End && o.gap.left() == 10 && o.gap.right() == 10);
        // Lines of the words after it are laid beside it, and each is shorter than the column (the page has a shorter line where the frame is), while the lines below it are as wide as the column.
        const LinesBeside lines = linesBesideFrame(*doc, box);
        QVERIFY2(lines.beside >= 2 && lines.besideNarrow == lines.beside && lines.fullBelow >= 1, qPrintable(QString("%1 %2 %3").arg(lines.beside).arg(lines.besideNarrow).arg(lines.fullBelow)));
    }

    void aFrameOfAnExactWidthAndHeightIsThatBigOnThePage()
    {
        auto doc = frameDoc(plainParagraph("FRAMEWORDS") + longText("After"));
        QVERIFY(doc);
        QTextCursor c = paragraphsOf(*doc, 0, 0);
        FrameAnswer answer([](QDialog *d) {
            choose(d, "frameWidthKind", 1);
            typeMeasure(d, "frameWidth", QStringLiteral("150 pt"));
            choose(d, "frameHeightKind", 2);
            typeMeasure(d, "frameHeight", QStringLiteral("90 pt"));
        });
        QVERIFY(frameDialog(nullptr, doc.get(), &c));
        const FrameBox box = frameBoxOn(*doc, QStringLiteral("FRAMEWORDS"));
        QVERIFY(box.found);
        QVERIFY2(std::abs(box.rect.width() - 150) < 0.01 && std::abs(box.rect.height() - 90) < 0.01, qPrintable(QString::number(box.rect.width()) + " x " + QString::number(box.rect.height())));
    }

    // ---------------------------------------------------------------- Review fixes
    // A selection that has a paragraph in no frame among ones that are in one: the paragraph in none gets the frame Insert Frame makes, with the changes over it (never a half-made or empty frame).
    void aParagraphInNoFrameAmongFramedOnesGetsAWholeFrameWithTheChanges()
    {
        using P = office::wml::FrameProps;
        struct Case {
            const char *name;
            std::function<void(QDialog *)> work;
            std::function<bool(const P &, double)> check;   // the frame the plain paragraph has, and the width Insert Frame makes there (points)
        };
        const QList<Case> cases = {
            {"wrap", [](QDialog *d) { choose(d, "frameWrapping", 0); }, [](const P &f, double w) { return f.wrap == P::Wrap::NotBeside && f.w == std::optional<double>(w); }},
            {"width auto", [](QDialog *d) { choose(d, "frameWidthKind", 0); }, [](const P &f, double) { return f.wrap == P::Wrap::Around && !f.w.has_value(); }},
            {"lock anchor", [](QDialog *d) { d->findChild<QCheckBox *>(QStringLiteral("frameLockAnchor"))->setChecked(true); },
             [](const P &f, double w) { return f.wrap == P::Wrap::Around && f.w == std::optional<double>(w) && f.anchorLock == std::optional<bool>(true); }},
        };
        for (const Case &k : cases) {
            auto doc = frameDoc(framedParagraph("one", "w:w=\"2880\" w:wrap=\"around\" w:hAnchor=\"margin\" w:vAnchor=\"text\" w:xAlign=\"left\"") + plainParagraph("two") + plainParagraph("three"));
            QVERIFY(doc);
            QTextCursor c = paragraphsOf(*doc, 0, 1);
            const double halfColumn = std::round(frameColumnPoints(*doc, c) / 2.0 * 20.0);
            FrameAnswer answer(k.work);
            QVERIFY2(frameDialog(nullptr, doc.get(), &c), k.name);
            QVERIFY2(answer.seen, k.name);
            const P made = frameAt(*doc, 1);
            QVERIFY2(!made.raw.isEmpty(), k.name);
            QVERIFY2(k.check(made, halfColumn), k.name);
            // A whole frame: where it is set, and the room round it.
            QVERIFY2(made.hAnchor == P::Anchor::Margin && made.vAnchor == P::Anchor::Text && made.xAlign == P::XAlign::Left && made.hSpace == std::optional<double>(180), k.name);
            QVERIFY2(!documentPartOf(*doc).contains("<w:framePr/>"), k.name);
            QVERIFY2(frameAt(*doc, 2).raw.isEmpty(), k.name);
            doc->undo();
            QVERIFY2(frameAt(*doc, 1).raw.isEmpty() && !doc->canUndo(), k.name);
        }
        // The core never writes an element that says nothing: a change of one setting on a paragraph in no frame writes nothing where no frame is given for it.
        auto plain = frameDoc(plainParagraph("one"));
        QVERIFY(plain);
        QTextCursor c = paragraphsOf(*plain, 0, 0);
        const QByteArray before = documentPartOf(*plain);
        office::wml::FrameProps none;
        QVERIFY(!setFrame(*plain, c, none, office::wml::FrameW));
        QVERIFY(!setFrame(*plain, c, none, office::wml::FrameAnchorLock));
        QCOMPARE(documentPartOf(*plain), before);
        QVERIFY(!plain->canUndo());
    }

    // Insert Frame frames only the paragraphs in no frame: one that is in a frame keeps every setting, wherever it is in a long selection.
    void insertFrameLeavesTheParagraphsThatAreInAFrameAsTheyAre()
    {
        QByteArray body;
        for (int i = 0; i < 500; ++i) body += i == 450 ? framedParagraph("odd", "w:w=\"2001\" w:h=\"1003\" w:x=\"77\" w:wrap=\"tight\" w:hAnchor=\"margin\" w:foo=\"bar\"") : plainParagraph(QByteArray("p") + QByteArray::number(i));
        auto doc = frameDoc(body);
        QVERIFY(doc);
        const QByteArray before = ownFrameOf(doc->story()->findBlockByNumber(450)).raw;
        QVERIFY(!before.isEmpty());
        QTextCursor c = paragraphsOf(*doc, 0, 499);
        QVERIFY(insertFrame(*doc, c));
        QCOMPARE(ownFrameOf(doc->story()->findBlockByNumber(450)).raw, before);
        QVERIFY(!frameAt(*doc, 449).raw.isEmpty() && !frameAt(*doc, 451).raw.isEmpty() && !frameAt(*doc, 0).raw.isEmpty());
        // All of them in a frame: nothing is done, and there is no step.
        QTextCursor all = paragraphsOf(*doc, 0, 499);
        const QByteArray framed = documentPartOf(*doc);
        QVERIFY(!insertFrame(*doc, all));
        QCOMPARE(documentPartOf(*doc), framed);
        doc->undo();
        QVERIFY(!doc->canUndo());   // (the one step that made them)
        QCOMPARE(ownFrameOf(doc->story()->findBlockByNumber(450)).raw, before);
        QVERIFY(frameAt(*doc, 449).raw.isEmpty());
    }

    // The window looks at the whole selection: a long run of framed paragraphs and one in no frame after them still lets Insert Frame be used; all of them framed does not.
    void theInsertFrameCommandLooksAtEveryParagraphOfALongSelection()
    {
        QByteArray body;
        for (int i = 0; i < 451; ++i) body += i < 450 ? framedParagraph("in", "w:w=\"2001\" w:wrap=\"around\" w:hAnchor=\"margin\"") : plainParagraph("out");
        auto doc = frameDoc(body);
        QVERIFY(doc);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.setDocument(std::move(doc), QString());
        w.show();
        w.view()->setCursor(paragraphsOf(*w.document(), 0, 449));
        w.refreshNow();
        QVERIFY(!w.act(QStringLiteral("para.insertFrame"))->isEnabled());
        QVERIFY2(w.act(QStringLiteral("para.insertFrame"))->toolTip().contains(QLatin1String("already in a frame")), qPrintable(w.act(QStringLiteral("para.insertFrame"))->toolTip()));
        w.view()->setCursor(paragraphsOf(*w.document(), 0, 450));
        w.refreshNow();
        QVERIFY(w.act(QStringLiteral("para.insertFrame"))->isEnabled());
        const QByteArray keep = ownFrameOf(w.document()->story()->findBlockByNumber(7)).raw;
        w.act(QStringLiteral("para.insertFrame"))->trigger();
        QCOMPARE(ownFrameOf(w.document()->story()->findBlockByNumber(7)).raw, keep);
        QVERIFY(!frameAt(*w.document(), 450).raw.isEmpty());
    }

    // A drop cap is set with the Drop Cap commands: the frame commands are off for it, in the ribbon and the menu, with the way to do it, and the core leaves it as it is.
    void theFrameCommandsAreOffForADropCapAndTheCoreLeavesItAlone()
    {
        auto doc = frameDoc(dropCapParagraph("Dropped") + plainParagraph("after"));
        QVERIFY(doc);
        QVERIFY(frameAt(*doc, 0).isDropCap());
        const QByteArray before = documentPartOf(*doc);
        for (const bool both : {false, true}) {
            QTextCursor c = paragraphsOf(*doc, 0, both ? 1 : 0);
            office::wml::FrameProps f;
            f.wrap = office::wml::FrameProps::Wrap::NotBeside;
            // (With the paragraph after it too, that one takes the setting given and the drop cap stays as it is.)
            QCOMPARE(setFrame(*doc, c, f, office::wml::FrameWrap), both);
            QCOMPARE(doc->canUndo(), both);
            QVERIFY(frameAt(*doc, 0).isDropCap());
            if (both) doc->undo();
        }
        QTextCursor only = paragraphsOf(*doc, 0, 0);
        QVERIFY(!insertFrame(*doc, only));
        QCOMPARE(documentPartOf(*doc), before);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.setDocument(std::move(doc), QString());
        w.show();
        for (const int last : {0, 1}) {
            w.view()->setCursor(paragraphsOf(*w.document(), 0, last));
            w.refreshNow();
            for (const char *id : {"para.frame", "para.insertFrame"}) {
                QAction *a = w.act(QString::fromLatin1(id));
                QVERIFY2(!a->isEnabled(), id);
                QVERIFY2(a->toolTip().contains(QLatin1String("Drop Cap Options")) && a->toolTip().contains(QLatin1String("Insert tab")), qPrintable(a->toolTip()));
            }
        }
        // The menu of the caret's paragraph has the command, and it is off there too.
        w.view()->setCursor(paragraphsOf(*w.document(), 0, 0));
        w.refreshNow();
        QMenu menu;
        w.fillContextMenu(menu);
        QAction *inMenu = actionIn(menu, QStringLiteral("para.frame"));
        QVERIFY(inMenu && !inMenu->isEnabled());
    }

    // Insert Frame makes a frame half as wide as the text column (a frame with no width is as wide as the column, which nothing can go beside), and the text goes beside it.
    void insertFrameMakesAFrameHalfAsWideAsTheColumnWithTheTextBesideIt()
    {
        auto doc = frameDoc(plainParagraph(QByteArray("FRAMEWORDS") + QByteArray(" words that go on and on").repeated(6)) + longText("After"));
        QVERIFY(doc);
        QTextCursor c = paragraphsOf(*doc, 0, 0);
        const double column = frameColumnPoints(*doc, c);
        QVERIFY(insertFrame(*doc, c));
        QCOMPARE(frameAt(*doc, 0).w, std::optional<double>(std::round(column / 2.0 * 20.0)));
        const FrameBox box = frameBoxOn(*doc, QStringLiteral("FRAMEWORDS"));
        QVERIFY(box.found);
        QVERIFY2(std::abs(box.rect.width() - column / 2.0) < 0.1 && std::abs(column - (box.page.width() - box.margins.left() - box.margins.right())) < 0.1,
                 qPrintable(QString::number(box.rect.width()) + " of " + QString::number(column)));
        const LinesBeside lines = linesBesideFrame(*doc, box);
        QVERIFY2(lines.beside >= 2 && lines.besideNarrow == lines.beside && lines.fullBelow >= 1, qPrintable(QString("%1 %2 %3").arg(lines.beside).arg(lines.besideNarrow).arg(lines.fullBelow)));
        // What the window shows for a paragraph in no frame is the same width.
        auto plain = frameDoc(plainParagraph("one"));
        QVERIFY(plain);
        QTextCursor p = paragraphsOf(*plain, 0, 0);
        double shown = 0;
        int kind = -1;
        FrameAnswer answer([&](QDialog *d) {
            kind = comboOf(d, "frameWidthKind")->currentData().toInt();
            shown = spinOf(d, "frameWidth")->value();
        });
        QVERIFY(!frameDialog(nullptr, plain.get(), &p));
        QCOMPARE(kind, 1);
        QVERIFY(std::abs(shown - std::round(frameColumnPoints(*plain, p) / 2.0 * 20.0) / 20.0) < 0.06);
        // A column far wider or narrower than any page is held to what a frame keeps.
        QCOMPARE(defaultFrame(1e9).w, std::optional<double>(office::wml::kMostFrameTwips));
        QVERIFY(defaultFrame(0).w.value_or(0) >= 20);
    }

    // What a frame with no width (Auto) is today: as wide as the text column. Making it as wide as its words is left for a later part; this pins the present.
    void aFrameWithNoWidthIsAsWideAsTheColumnToday()
    {
        auto doc = frameDoc(framedParagraph("FRAMEWORDS", "w:wrap=\"around\" w:hAnchor=\"margin\" w:vAnchor=\"text\" w:xAlign=\"left\"") + longText("After"));
        QVERIFY(doc);
        QVERIFY(!frameAt(*doc, 0).w.has_value());
        const FrameBox box = frameBoxOn(*doc, QStringLiteral("FRAMEWORDS"));
        QVERIFY(box.found);
        const double column = box.page.width() - box.margins.left() - box.margins.right();
        QVERIFY2(std::abs(box.rect.width() - column) < 0.1, qPrintable(QString::number(box.rect.width()) + " of " + QString::number(column)));
    }

    // A distance typed on an axis whose alignment the window shows as Distance (inline, or one this program does not know) takes that alignment away.
    void aDistanceTypedWhereTheAlignmentWasInlineOrUnknownClearsTheAlignment()
    {
        using P = office::wml::FrameProps;
        auto doc = frameDoc(framedParagraph("one", "w:w=\"2000\" w:wrap=\"around\" w:hAnchor=\"margin\" w:vAnchor=\"text\" w:xAlign=\"sideways\" w:yAlign=\"inline\" w:y=\"100\" w:x=\"40\""));
        QVERIFY(doc);
        QVERIFY(frameAt(*doc, 0).xAlign == P::XAlign::Other && frameAt(*doc, 0).yAlign == P::YAlign::Inline);
        QTextCursor c = paragraphsOf(*doc, 0, 0);
        FrameAnswer answer([](QDialog *d) {
            QCOMPARE(comboOf(d, "frameHorizontalPosition")->currentData().toInt(), 100);
            QCOMPARE(comboOf(d, "frameVerticalPosition")->currentData().toInt(), 100);
            typeMeasure(d, "frameHorizontalDistance", QStringLiteral("10 pt"));
            typeMeasure(d, "frameVerticalDistance", QStringLiteral("20 pt"));
        });
        QVERIFY(frameDialog(nullptr, doc.get(), &c));
        const P f = frameAt(*doc, 0);
        QVERIFY(f.xAlign == P::XAlign::Unset && f.x == std::optional<double>(200));
        QVERIFY(f.yAlign == P::YAlign::Unset && f.y == std::optional<double>(400));
        QVERIFY(!documentPartOf(*doc).contains("w:yAlign") && !documentPartOf(*doc).contains("w:xAlign"));
    }

    // Unchecking Move with text writes the margin (what the window starts with), not the page.
    void uncheckingMoveWithTextMeasuresFromTheMargin()
    {
        using P = office::wml::FrameProps;
        auto doc = frameDoc(framedParagraph("one", "w:w=\"2000\" w:wrap=\"around\" w:hAnchor=\"margin\" w:vAnchor=\"text\" w:y=\"100\""));
        QVERIFY(doc);
        QTextCursor c = paragraphsOf(*doc, 0, 0);
        FrameAnswer answer([](QDialog *d) {
            auto *moves = d->findChild<QCheckBox *>(QStringLiteral("frameMoveWithText"));
            QVERIFY(moves->isChecked());
            moves->setChecked(false);
            QCOMPARE(comboOf(d, "frameVerticalRelativeTo")->currentData().toInt(), 0);
        });
        QVERIFY(frameDialog(nullptr, doc.get(), &c));
        QVERIFY(frameAt(*doc, 0).vAnchor == P::Anchor::Margin);
    }

    // Where the frame commands are refused they are off with the reason: in each story that is not the text, in a held document of every kind, and in a table cell.
    void theFrameCommandsAreOffInEveryPlaceThatIsNotTheBodyAndInEveryHeldDocument()
    {
        auto check = [](WriteWindow &w, const QString &why, const char *mustSay) {
            w.refreshNow();
            for (const char *id : {"para.frame", "para.insertFrame"}) {
                QAction *a = w.act(QString::fromLatin1(id));
                QVERIFY2(!a->isEnabled(), qPrintable(why + QLatin1Char(' ') + QLatin1String(id)));
                QVERIFY2(a->toolTip().contains(QLatin1String(mustSay)), qPrintable(why + QLatin1Char(' ') + a->toolTip()));
            }
        };
        const char *notText = "Put the caret in a paragraph of the text.";
        // Stories.
        for (int story = 0; story < 6; ++story) {
            const QString which = QStringList{"header", "footer", "footnote", "endnote", "text box", "comment"}.at(story);
            QByteArray body = plainParagraph("Some words here");
            if (story == 5) body = "<w:p><w:commentRangeStart w:id=\"0\"/><w:r><w:t>Some words here</w:t></w:r><w:commentRangeEnd w:id=\"0\"/></w:p>";
            auto doc = frameDoc(body);
            QVERIFY(doc);
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1100, 800);
            w.setDocument(std::move(doc), QString());
            w.show();
            w.view()->paginateAll();
            QTextCursor c(w.document()->story());
            c.setPosition(4);
            w.view()->showCursor(c);
            w.refreshNow();
            QVERIFY2(w.act(QStringLiteral("para.frame"))->isEnabled() && w.act(QStringLiteral("para.insertFrame"))->isEnabled(), qPrintable(which));
            switch (story) {
            case 0: QVERIFY(w.view()->enterHeaderFooter(0, false, true)); break;
            case 1: QVERIFY(w.view()->enterHeaderFooter(0, true, true)); break;
            case 2: w.act(QStringLiteral("refs.footnote"))->trigger(); QVERIFY(w.view()->inNote()); break;
            case 3: w.act(QStringLiteral("refs.endnote"))->trigger(); break;
            case 4: {
                QTextCursor at(w.document()->story());
                at.setPosition(4);
                QCOMPARE(insertTextBox(*w.document(), at, textBoxDesigns().first()), PictureResult::Ok);
                const int box = w.document()->story()->toPlainText().indexOf(QChar(0xFFFC));
                QVERIFY(box >= 0);
                w.view()->selectPicture(box);
                QVERIFY(w.view()->beginShapeTextEdit());
                QVERIFY(w.view()->editingShapeText());
                break;
            }
            default: {
                QTextCursor range(w.document()->story());
                range.setPosition(0);
                range.setPosition(4, QTextCursor::KeepAnchor);
                w.view()->setCursor(range);
                QVERIFY(addComment(*w.document(), range, QStringLiteral("A question")) >= 0);
                w.showReviewPane(false);
                QTRY_VERIFY(w.reviewPane()->commentList()->topLevelItemCount() > 0);
                w.reviewPane()->commentList()->setCurrentItem(w.reviewPane()->commentList()->topLevelItem(0));
                QVERIFY(w.reviewPane()->replyField()->isEnabled());
                w.reviewPane()->replyField()->setFocus();
                QTRY_VERIFY(w.focusWidget() == w.reviewPane()->replyField());
                break;
            }
            }
            check(w, which, notText);
        }
        // Held documents.
        const QByteArray body = plainParagraph("one") + "<w:p><w:permStart w:id=\"1\" w:edGrp=\"everyone\"/><w:r><w:t>open part</w:t></w:r><w:permEnd w:id=\"1\"/></w:p>";
        for (int kind = 0; kind < 8; ++kind) {
            const QString which = QStringList{"read only file", "Read Mode", "protected read only", "protected for comments", "protected for forms", "read only with a part open", "forms with a part open", "comments with a part open"}.at(kind);
            auto doc = frameDoc(body);
            QVERIFY(doc);
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.setDocument(std::move(doc), QString());
            w.show();
            w.view()->setCursor(paragraphsOf(*w.document(), kind >= 5 ? 1 : 0, kind >= 5 ? 1 : 0));
            w.refreshNow();
            QVERIFY2(w.act(QStringLiteral("para.frame"))->isEnabled(), qPrintable(which));
            const QByteArray before = documentPartOf(*w.document());
            if (kind == 0) w.setReadOnly(true);
            if (kind == 1) w.setReadMode(true);
            if (kind == 2 || kind == 5) w.document()->setProtection(office::wml::makeDocumentProtection(QStringLiteral("readOnly"), QString()));
            if (kind == 3 || kind == 7) w.document()->setProtection(office::wml::makeDocumentProtection(QStringLiteral("comments"), QString()));
            if (kind == 4 || kind == 6) w.document()->setProtection(office::wml::makeDocumentProtection(QStringLiteral("forms"), QString()));
            QVERIFY2(w.isReadOnly() || w.view()->readOnly(), qPrintable(which));
            check(w, which, "reading only");
            w.act(QStringLiteral("para.insertFrame"))->trigger();
            QCOMPARE(documentPartOf(*w.document()), before);
        }
        // A document protected only to track its changes is not held: the commands are on, and the change is tracked.
        auto tracked = frameDoc(plainParagraph("one"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.setDocument(std::move(tracked), QString());
        w.show();
        w.document()->setProtection(office::wml::makeDocumentProtection(QStringLiteral("trackedChanges"), QString()));
        w.view()->setCursor(paragraphsOf(*w.document(), 0, 0));
        w.refreshNow();
        QVERIFY(w.act(QStringLiteral("para.frame"))->isEnabled() && w.act(QStringLiteral("para.insertFrame"))->isEnabled());
    }

    // Insert Frame with Track Changes on is a tracked change of the paragraph's properties, and Undo takes it back.
    void insertFrameWithTrackChangesOnIsATrackedChange()
    {
        auto doc = frameDoc(plainParagraph("one") + plainParagraph("two"));
        QVERIFY(doc);
        doc->setTrackChanges(true);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.setDocument(std::move(doc), QString());
        w.show();
        w.view()->setCursor(paragraphsOf(*w.document(), 0, 0));
        w.refreshNow();
        w.act(QStringLiteral("para.insertFrame"))->trigger();
        QVERIFY(!frameAt(*w.document(), 0).raw.isEmpty());
        QVERIFY(documentPartOf(*w.document()).contains("<w:pPrChange"));
        QVERIFY(w.document()->undo());
        QVERIFY(!documentPartOf(*w.document()).contains("<w:pPrChange") && frameAt(*w.document(), 0).raw.isEmpty());
    }

    // Remove Frame on a frame the paragraph style gives: the button is off with the reason; on a mix it takes the own frame away, and the window says the others stay.
    void removeFrameOnAStyleFrameAndOnAMix()
    {
        {
            auto doc = styledFrameDoc(boxedParagraph("styled") + plainParagraph("plain"));
            QVERIFY(doc);
            QVERIFY(!frameAt(*doc, 0).raw.isEmpty());
            const QByteArray before = documentPartOf(*doc);
            QTextCursor c = paragraphsOf(*doc, 0, 0);
            bool on = true;
            QString tip;
            FrameAnswer answer([&](QDialog *d) {
                auto *remove = d->findChild<QPushButton *>(QStringLiteral("frameRemoveButton"));
                on = remove->isEnabled();
                tip = remove->toolTip();
            });
            QVERIFY(!frameDialog(nullptr, doc.get(), &c));
            QVERIFY2(!on && tip.contains(QLatin1String("comes from the paragraph style")), qPrintable(tip));
            QCOMPARE(documentPartOf(*doc), before);
        }
        auto doc = styledFrameDoc(framedParagraph("own", "w:w=\"2000\" w:wrap=\"around\"") + boxedParagraph("styled") + plainParagraph("plain"));
        QVERIFY(doc);
        const QByteArray before = documentPartOf(*doc);
        QTextCursor c = paragraphsOf(*doc, 0, 1);
        QString report;
        FrameAnswer answer([](QDialog *d) {
            auto *remove = d->findChild<QPushButton *>(QStringLiteral("frameRemoveButton"));
            QVERIFY(remove && remove->isEnabled());
            remove->click();
        });
        QVERIFY(frameDialog(nullptr, doc.get(), &c, &report));
        QVERIFY(ownFrameOf(doc->story()->findBlockByNumber(0)).raw.isEmpty());
        QVERIFY(!frameAt(*doc, 1).raw.isEmpty());   // (the style's frame stays)
        QVERIFY2(report.contains(QLatin1String("their style gives")), qPrintable(report));
        doc->undo();
        QVERIFY(!doc->canUndo());
        QCOMPARE(documentPartOf(*doc), before);
    }

    // Cancel, then the main button, stay in the order of the other windows, and Remove Frame is not between them.
    void theRemoveFrameButtonIsNotBetweenCancelAndOk()
    {
        auto doc = frameDoc(framedParagraph("one", "w:w=\"2000\" w:wrap=\"around\""));
        QVERIFY(doc);
        QTextCursor c = paragraphsOf(*doc, 0, 0);
        int remove = -1, cancel = -1, ok = -1;
        FrameAnswer answer([&](QDialog *d) {
            d->layout()->activate();
            auto *box = d->findChild<QDialogButtonBox *>();
            QVERIFY(box);
            auto xOf = [&](QPushButton *b) { return b ? b->mapTo(d, QPoint(0, 0)).x() : -1; };
            remove = xOf(d->findChild<QPushButton *>(QStringLiteral("frameRemoveButton")));
            cancel = xOf(box->button(QDialogButtonBox::Cancel));
            ok = xOf(box->button(QDialogButtonBox::Ok));
        }, false);
        QVERIFY(!frameDialog(nullptr, doc.get(), &c));
        QVERIFY2(remove >= 0 && cancel >= 0 && ok >= 0, qPrintable(QString("%1 %2 %3").arg(remove).arg(cancel).arg(ok)));
        QVERIFY2(cancel < ok, qPrintable(QString("%1 %2 %3").arg(remove).arg(cancel).arg(ok)));
        QVERIFY2(remove < cancel || remove > ok, qPrintable(QString("%1 %2 %3").arg(remove).arg(cancel).arg(ok)));
    }
};

QTEST_MAIN(Tabs2Tests)
#include "tst_write_tabs2.moc"